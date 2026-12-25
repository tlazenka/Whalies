// The two bundled packages, staged as a unit before a session starts. A failed candidate falls back
// to the validated Field package; if that fails too, the app stops at an accessible recovery screen.

import Foundation

enum SkinLibrary {
    static let defaultID = "field"

    /// Package identity: a bundled id and revision may only ever carry these exact contents.
    static let pinned: [String: (revision: Int, digest: String)] = [
        "field": (3, SkinPins.field),
        "shapes": (1, SkinPins.shapes),
    ]

    static var ids: [String] { pinned.keys.sorted() }

    /// The bundled packages: a resource directory copied whole into the module bundle.
    static var root: URL? {
        if let url = Bundle.module.url(forResource: "Skins", withExtension: nil) { return url }
        guard let base = Bundle.module.resourceURL else { return nil }
        let url = base.appendingPathComponent("Skins", isDirectory: true)
        return FileManager.default.fileExists(atPath: url.path) ? url : nil
    }

    static func source(_ id: String) -> SkinFileSource? {
        guard pinned[id] != nil, let root else { return nil }
        return SkinDirectory(root: root.appendingPathComponent(id, isDirectory: true))
    }

    static func displayName(_ id: String) -> String {
        switch id {
        case "field": "Field"
        case "shapes": "Shapes"
        default: id
        }
    }

    /// Validate one package and check its identity against the pin. A bundled package that passed once
    /// is immutable for the life of the process, so later sessions reuse it.
    static func stage(_ id: String, budget: SkinBudget = .phone, source: SkinFileSource? = nil) -> Result<ResolvedSkin, SkinRejection> {
        let bundled = source == nil
        if bundled, let skin = SkinCache.shared.skin(id, budget: budget) { return .success(skin) }
        guard let files = source ?? self.source(id) else {
            return .failure(SkinRejection(package: id, revision: 0, issues: [SkinIssue(package: id, revision: 0, role: nil, resource: nil,
                                                                                         reason: .unreadable("no bundled package \(id)"))]))
        }
        switch SkinValidator.validate(files, budget: budget) {
        case .failure(let rejection):
            return .failure(rejection)
        case .success(let skin):
            guard skin.id == id else {
                let issue = SkinIssue(package: skin.id, revision: skin.revision, role: nil, resource: nil,
                                      reason: .badIdentity("package \(skin.id) staged as \(id)"))
                return .failure(SkinRejection(package: skin.id, revision: skin.revision, issues: [issue]))
            }
            if let pin = pinned[skin.id], pin.revision == skin.revision, pin.digest != skin.digest {
                let issue = SkinIssue(package: skin.id, revision: skin.revision, role: nil, resource: nil,
                                      reason: .badDigest(expected: pin.digest, actual: skin.digest))
                return .failure(SkinRejection(package: skin.id, revision: skin.revision, issues: [issue]))
            }
            if bundled { SkinCache.shared.keep(skin, as: id, budget: budget) }
            return .success(skin)
        }
    }

    /// The chosen package, else Field, else nothing: never a partial mix. Without a source the bundled
    /// packages are read; a test source replaces them, for example one with no Field files at all.
    static func stageWithFallback(_ id: String, budget: SkinBudget = .phone,
                                  source: ((String) -> SkinFileSource?)? = nil) -> SkinStaging {
        var failures: [SkinRejection] = []
        func files(_ id: String) -> SkinFileSource? { source.flatMap { $0(id) } }
        func missing(_ id: String) -> SkinRejection {
            SkinRejection(package: id, revision: 0, issues: [SkinIssue(package: id, revision: 0, role: nil, resource: nil,
                                                                       reason: .unreadable("no package \(id)"))])
        }
        func attempt(_ id: String) -> Result<ResolvedSkin, SkinRejection> {
            if source == nil { return stage(id, budget: budget) }
            guard let package = files(id) else { return .failure(missing(id)) }
            return stage(id, budget: budget, source: package)
        }
        switch attempt(id) {
        case .success(let skin): return SkinStaging(skin: skin, requested: id, failures: failures)
        case .failure(let rejection): failures.append(rejection)
        }
        guard id != defaultID else { return SkinStaging(skin: nil, requested: id, failures: failures) }
        switch attempt(defaultID) {
        case .success(let skin): return SkinStaging(skin: skin, requested: id, failures: failures)
        case .failure(let rejection): failures.append(rejection)
        }
        return SkinStaging(skin: nil, requested: id, failures: failures)
    }
}

/// Validated bundled packages, by id and budget tier.
final class SkinCache: @unchecked Sendable {
    static let shared = SkinCache()
    private let lock = NSLock()
    private var staged: [String: ResolvedSkin] = [:]

    func skin(_ id: String, budget: SkinBudget) -> ResolvedSkin? {
        lock.lock()
        defer { lock.unlock() }
        return staged[id + "/" + budget.tier]
    }

    func keep(_ skin: ResolvedSkin, as id: String, budget: SkinBudget) {
        lock.lock()
        defer { lock.unlock() }
        staged[id + "/" + budget.tier] = skin
    }
}

struct SkinStaging: Equatable, Sendable {
    var skin: ResolvedSkin?
    var requested: String
    /// Every rejected candidate, reported locally with its package, revision, role and reason.
    var failures: [SkinRejection]

    var fellBack: Bool { skin != nil && skin?.id != requested }
}

/// Staging with a generation token: a load that finishes after a newer request or a reset is discarded.
@MainActor
final class SkinStager {
    private(set) var generation = 0
    private(set) var completed = 0

    func invalidate() { generation += 1 }

    /// Stage off the main actor; the completion runs only if no newer request or invalidation came first.
    /// The returned task lets a caller wait for the load to finish, current or not.
    @discardableResult
    func stage(_ id: String, source: (@Sendable (String) -> SkinFileSource?)? = nil,
               completion: @escaping @MainActor (SkinStaging) -> Void) -> Task<Void, Never> {
        generation += 1
        let token = generation
        return Task.detached(priority: .userInitiated) {
            let staged = SkinLibrary.stageWithFallback(id, source: source)
            await MainActor.run {
                guard token == self.generation else { return }
                self.completed += 1
                completion(staged)
            }
        }
    }
}

/// Where the next session's package is remembered, outside the game digest.
enum SkinPreference {
    static let key = "com.muttniks.stadium.skin"

    static func load(_ defaults: UserDefaults = .standard) -> String {
        let id = defaults.string(forKey: key) ?? SkinLibrary.defaultID
        return SkinLibrary.pinned[id] == nil ? SkinLibrary.defaultID : id
    }

    static func save(_ id: String, _ defaults: UserDefaults = .standard) {
        guard SkinLibrary.pinned[id] != nil else { return }
        defaults.set(id, forKey: key)
    }
}
