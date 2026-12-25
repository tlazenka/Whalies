// Validate and resolve a skin package as a unit: any issue rejects the whole candidate.

import Foundation

struct SkinIssue: Equatable, Sendable, CustomStringConvertible {
    enum Reason: Error, Equatable, Sendable {
        case unreadable(String)
        case unknownSchema(Int)
        case badIdentity(String)
        case unknownRole(String)
        case missingRole
        case emptyBinding
        case duplicateID(String)
        case unresolvedReference(String)
        case cyclicReference([String])
        case badDigest(expected: String, actual: String)
        case unsupportedResource(String)
        case pathOutsideBundle(String)
        case missingPose(String)
        case missingAnchor(String)
        case missingExpression(String)
        case outOfBounds(String)
        case overBudget(String)
        case wrongGenerator(String)
    }

    var package: String
    var revision: Int
    var role: SkinRole?
    var resource: String?
    var reason: Reason

    var description: String {
        var s = "\(package) r\(revision)"
        if let role { s += " \(role.rawValue)" }
        if let resource { s += " [\(resource)]" }
        return s + ": \(reason)"
    }
}

/// Resource budgets per device tier, enforced before activation.
struct SkinBudget: Equatable, Sendable {
    var tier: String
    var maxPackageBytes: Int
    var maxResourceBytes: Int
    /// Decoded texture memory. The bundled packages are procedural, so no tier admits textures yet.
    var maxTextureBytes: Int
    /// Simultaneous scene instances for a full crowd, deliveries and venue.
    var maxInstances: Int

    static let phone = SkinBudget(tier: "phone", maxPackageBytes: 1 << 20, maxResourceBytes: 64 << 10, maxTextureBytes: 0, maxInstances: 6000)
    static let tablet = SkinBudget(tier: "tablet", maxPackageBytes: 2 << 20, maxResourceBytes: 64 << 10, maxTextureBytes: 0, maxInstances: 9000)
    static let desktop = SkinBudget(tier: "desktop", maxPackageBytes: 4 << 20, maxResourceBytes: 64 << 10, maxTextureBytes: 0, maxInstances: 12000)
}

/// A person variant resolved against its recipes.
struct PersonVariant: Equatable, Hashable, Sendable {
    var id: String
    var role: SkinRole
    var figure: FigureRecipe
    var face: FaceSheet
    var portrait: SkinRecipe
    var poses: [FigurePoseKind: String]
    var anchors: [FigureAnchorKind: String]
}

extension SkinRecipe: Hashable {
    func hash(into hasher: inout Hasher) {
        hasher.combine(generator.rawValue)
        hasher.combine(style.rawValue)
        hasher.combine(parameters.count)
    }
}

/// A validated package: every role bound, every resource checked, nothing mutable shared.
struct ResolvedSkin: Equatable, Sendable {
    var id: String
    var revision: Int
    var name: String
    /// SHA-256 over the manifest and catalog bytes; the catalog carries every resource hash.
    var digest: String
    var people: [SkinRole: [PersonVariant]]
    var recipes: [SkinRole: SkinRecipe]
    var services: [SkinRole: SkinService]
    /// Resource identifier to its provenance record.
    var provenance: [String: String]
    /// Bytes read from the package, for the budget and the release inventory.
    var bytes: Int
    var estimatedInstances: Int

    func recipe(_ role: SkinRole) -> SkinRecipe? { recipes[role] }

    /// Select among eligible variants in a stable order from a documented function of the seed and instance.
    func variant(_ role: SkinRole, seed: Int64, instance: Int, namespace: String) -> PersonVariant? {
        guard let list = people[role], !list.isEmpty else { return nil }
        return list[Variation.pick(list.count, seed: seed, role: role.rawValue, index: instance, channel: "variant." + namespace)]
    }
}

enum SkinValidator {
    static let manifestFile = "manifest.json"

    static func validate(_ source: SkinFileSource, budget: SkinBudget = .phone) -> Result<ResolvedSkin, SkinRejection> {
        var v = Pass(source: source, budget: budget)
        let skin = v.run()
        if let skin, v.issues.isEmpty { return .success(skin) }
        return .failure(SkinRejection(package: v.id, revision: v.revision, issues: v.issues))
    }

    private struct Pass {
        let source: SkinFileSource
        let budget: SkinBudget
        var id = "unknown"
        var revision = 0
        var issues: [SkinIssue] = []
        var bytes = 0

        init(source: SkinFileSource, budget: SkinBudget) { self.source = source; self.budget = budget }

        mutating func issue(_ reason: SkinIssue.Reason, role: SkinRole? = nil, resource: String? = nil) {
            issues.append(SkinIssue(package: id, revision: revision, role: role, resource: resource, reason: reason))
        }

        mutating func read(_ path: String, resource: String? = nil) -> [UInt8]? {
            guard SkinPath.isConfined(path) else { issue(.pathOutsideBundle(path), resource: resource); return nil }
            guard let b = source.read(path) else { issue(.unreadable(path), resource: resource); return nil }
            bytes += b.count
            return b
        }

        mutating func run() -> ResolvedSkin? {
            guard let manifestBytes = read(SkinValidator.manifestFile), let manifest = JSONValue.parse(manifestBytes)?.object else {
                if issues.isEmpty { issue(.unreadable(SkinValidator.manifestFile)) }
                return nil
            }
            let schema = manifest["schema"]?.int ?? -1
            id = manifest["id"]?.string ?? "unknown"
            revision = manifest["revision"]?.int ?? 0
            guard schema == SkinManifest.schema else { issue(.unknownSchema(schema)); return nil }
            let extraKeys = Set(manifest.keys).subtracting(["schema", "id", "revision", "name", "catalog", "roles"])
            if !extraKeys.isEmpty { issue(.unsupportedResource("unknown manifest keys \(extraKeys.sorted())")) }
            if !Self.isIdentifier(id) { issue(.badIdentity("package id \(id)")) }
            if revision <= 0 { issue(.badIdentity("revision \(revision)")) }
            let name = manifest["name"]?.string ?? id
            guard let catalogID = manifest["catalog"]?.string, Self.isIdentifier(catalogID) else { issue(.badIdentity("catalog")); return nil }
            guard let catalogBytes = read(catalogID + ".json"), let catalogJSON = JSONValue.parse(catalogBytes)?.object else {
                if !issues.contains(where: { if case .unreadable = $0.reason { true } else { false } }) { issue(.unreadable(catalogID + ".json")) }
                return nil
            }
            guard catalogJSON["schema"]?.int == SkinCatalog.schema else { issue(.unknownSchema(catalogJSON["schema"]?.int ?? -1)); return nil }
            if catalogJSON["id"]?.string != catalogID { issue(.badIdentity("catalog id \(catalogJSON["id"]?.string ?? "none")")) }
            let entries = catalog(catalogJSON["resources"]?.array ?? [])
            var recipes: [String: SkinRecipe] = [:]
            for entry in entries.values.sorted(by: { $0.id < $1.id }) {
                guard let data = read(entry.path, resource: entry.id) else { continue }
                if data.count > budget.maxResourceBytes {
                    issue(.overBudget("\(data.count) bytes exceeds \(budget.maxResourceBytes)"), resource: entry.id)
                    continue
                }
                let actual = SkinSHA256.hex(data)
                guard actual == entry.sha256 else { issue(.badDigest(expected: entry.sha256, actual: actual), resource: entry.id); continue }
                guard let json = JSONValue.parse(data) else { issue(.unreadable(entry.path), resource: entry.id); continue }
                switch SkinRecipe.parse(json) {
                case .success(let r): recipes[entry.id] = r
                case .failure(let reason): issue(reason, resource: entry.id)
                }
            }
            references(entries)
            let roles = bindings(manifest["roles"]?.object ?? [:])
            let resolved = resolve(roles, entries: entries, recipes: recipes)
            if bytes > budget.maxPackageBytes { issue(.overBudget("package \(bytes) bytes exceeds \(budget.maxPackageBytes)")) }
            guard let resolved else { return nil }
            let estimate = SkinValidator.estimateInstances(resolved)
            if estimate > budget.maxInstances { issue(.overBudget("about \(estimate) instances exceeds \(budget.maxInstances)")) }
            var digestInput = manifestBytes
            digestInput.append(0)
            digestInput.append(contentsOf: catalogBytes)
            return ResolvedSkin(id: id, revision: revision, name: name, digest: SkinSHA256.hex(digestInput), people: resolved.people,
                                recipes: resolved.recipes, services: resolved.services,
                                provenance: entries.mapValues(\.provenance), bytes: bytes, estimatedInstances: estimate)
        }

        mutating func catalog(_ list: [JSONValue]) -> [String: SkinCatalogEntry] {
            var out: [String: SkinCatalogEntry] = [:]
            for item in list {
                guard let o = item.object, let rid = o["id"]?.string, Self.isIdentifier(rid) else {
                    issue(.badIdentity("catalog entry without an identifier"))
                    continue
                }
                guard out[rid] == nil else { issue(.duplicateID(rid), resource: rid); continue }
                let extra = Set(o.keys).subtracting(["id", "kind", "path", "sha256", "provenance", "uses", "fallback"])
                if !extra.isEmpty { issue(.unsupportedResource("unknown entry keys \(extra.sorted())"), resource: rid) }
                let kind = o["kind"]?.string ?? ""
                guard kind == "recipe" else { issue(.unsupportedResource("kind \(kind)"), resource: rid); continue }
                guard let path = o["path"]?.string else { issue(.unreadable("no path"), resource: rid); continue }
                guard SkinPath.isConfined(path) else { issue(.pathOutsideBundle(path), resource: rid); continue }
                guard let sha = o["sha256"]?.string, sha.count == 64, sha.allSatisfy({ $0.isHexDigit && !$0.isUppercase }) else {
                    issue(.badDigest(expected: o["sha256"]?.string ?? "none", actual: "not computed"), resource: rid)
                    continue
                }
                guard let provenance = o["provenance"]?.string, !provenance.isEmpty else {
                    issue(.unsupportedResource("no provenance record"), resource: rid)
                    continue
                }
                let uses = (o["uses"]?.array ?? []).compactMap(\.string)
                let fallback = o["fallback"]?.string
                out[rid] = SkinCatalogEntry(id: rid, kind: kind, path: path, sha256: sha, provenance: provenance, uses: uses, fallback: fallback)
            }
            return out
        }

        mutating func references(_ entries: [String: SkinCatalogEntry]) {
            for e in entries.values.sorted(by: { $0.id < $1.id }) {
                for u in e.uses where entries[u] == nil { issue(.unresolvedReference(u), resource: e.id) }
                if let f = e.fallback, entries[f] == nil { issue(.unresolvedReference(f), resource: e.id) }
            }
            // Depth-first search over uses and fallbacks; report each cycle once by its smallest member.
            var state: [String: Int] = [:]
            var stack: [String] = []
            var reported = Set<String>()
            func visit(_ id: String, _ pass: inout Pass) {
                state[id] = 1
                stack.append(id)
                let next = (entries[id]?.uses ?? []) + (entries[id]?.fallback.map { [$0] } ?? [])
                for n in next where entries[n] != nil {
                    if state[n] == 1 {
                        let cycle = Array(stack[(stack.lastIndex(of: n) ?? 0)...])
                        let key = cycle.sorted().joined(separator: ",")
                        if reported.insert(key).inserted { pass.issue(.cyclicReference(cycle), resource: n) }
                    } else if state[n] == nil {
                        visit(n, &pass)
                    }
                }
                stack.removeLast()
                state[id] = 2
            }
            for id in entries.keys.sorted() where state[id] == nil { visit(id, &self) }
        }

        mutating func bindings(_ roles: [String: JSONValue]) -> [SkinRole: SkinBinding] {
            var out: [SkinRole: SkinBinding] = [:]
            for (key, value) in roles {
                guard let role = SkinRole(rawValue: key) else { issue(.unknownRole(key)); continue }
                switch value {
                case .string(let rid):
                    if rid.isEmpty { issue(.emptyBinding, role: role) } else { out[role] = .resource(rid) }
                case .object(let o):
                    guard let name = o["service"]?.string, let service = SkinService(rawValue: name), o.count == 1 else {
                        issue(.unsupportedResource("service binding \(o)"), role: role)
                        continue
                    }
                    out[role] = .service(service)
                case .array(let list):
                    if list.isEmpty { issue(.emptyBinding, role: role); continue }
                    var variants: [SkinVariant] = []
                    for item in list {
                        guard let o = item.object, let vid = o["variant"]?.string, let world = o["world"]?.string,
                              let closeUp = o["closeUp"]?.string, let faces = o["expressions"]?.string,
                              let poses = o["poses"]?.object, let anchors = o["anchors"]?.object else {
                            issue(.unsupportedResource("incomplete variant"), role: role)
                            continue
                        }
                        variants.append(SkinVariant(id: vid, world: world, closeUp: closeUp, poses: poses.compactMapValues(\.string),
                                                    anchors: anchors.compactMapValues(\.string), expressions: faces))
                    }
                    out[role] = .variants(variants)
                default:
                    issue(.emptyBinding, role: role)
                }
            }
            for role in SkinRole.allCases where out[role] == nil && !issues.contains(where: { $0.role == role }) {
                issue(.missingRole, role: role)
            }
            return out
        }

        mutating func resolve(_ roles: [SkinRole: SkinBinding], entries: [String: SkinCatalogEntry],
                              recipes: [String: SkinRecipe]) -> SkinResolution? {
            var r = SkinResolution()
            var variantIDs = Set<String>()
            var pupils = Set<Float>()
            for role in SkinRole.allCases {
                guard let binding = roles[role] else { continue }
                switch binding {
                case .service(let service):
                    guard service.roles.contains(role) else { issue(.wrongGenerator("service \(service.rawValue)"), role: role); continue }
                    r.services[role] = service
                case .resource(let rid):
                    guard !role.isActor else { issue(.unsupportedResource("a person role needs variants"), role: role); continue }
                    guard entries[rid] != nil else { issue(.unresolvedReference(rid), role: role); continue }
                    guard let recipe = recipes[rid] else { continue }
                    guard recipe.generator.fills(role) else { issue(.wrongGenerator(recipe.generator.rawValue), role: role, resource: rid); continue }
                    r.recipes[role] = recipe
                case .variants(let variants):
                    guard role.isActor else { issue(.unsupportedResource("variants for a single role"), role: role); continue }
                    var list: [PersonVariant] = []
                    for v in variants {
                        guard Self.isIdentifier(v.id) else { issue(.badIdentity("variant \(v.id)"), role: role); continue }
                        guard variantIDs.insert(v.id).inserted else { issue(.duplicateID(v.id), role: role); continue }
                        if let p = person(v, role: role, entries: entries, recipes: recipes) {
                            pupils.insert(p.face.pupil)
                            list.append(p)
                        }
                    }
                    if !list.isEmpty { r.people[role] = list }
                }
            }
            if pupils.count > 1 { issue(.outOfBounds("face sheets use \(pupils.count) different pupil sizes")) }
            return issues.isEmpty ? r : nil
        }

        mutating func person(_ v: SkinVariant, role: SkinRole, entries: [String: SkinCatalogEntry],
                             recipes: [String: SkinRecipe]) -> PersonVariant? {
            var ok = true
            for rid in [v.world, v.closeUp, v.expressions] where entries[rid] == nil {
                issue(.unresolvedReference(rid), role: role, resource: v.id)
                ok = false
            }
            guard ok, let worldRecipe = recipes[v.world], let closeUp = recipes[v.closeUp], let facesRecipe = recipes[v.expressions] else { return nil }
            guard let figure = FigureRecipe(worldRecipe) else { issue(.wrongGenerator("world \(v.world)"), role: role, resource: v.id); return nil }
            guard closeUp.generator == .portrait else { issue(.wrongGenerator("close-up \(v.closeUp)"), role: role, resource: v.id); return nil }
            guard let face = FaceSheet(facesRecipe) else { issue(.wrongGenerator("expressions \(v.expressions)"), role: role, resource: v.id); return nil }
            for signal in FaceSignal.allCases where !face.signals.contains(signal) {
                issue(.missingExpression(signal.rawValue), role: role, resource: v.id)
                ok = false
            }
            let spectator = role.prefix == "spectator"
            var poses: [FigurePoseKind: String] = [:]
            for kind in spectator ? FigurePoseKind.spectator : FigurePoseKind.field {
                guard let name = v.poses[kind.rawValue], figure.poses[name] == kind else {
                    issue(.missingPose(kind.rawValue), role: role, resource: v.id)
                    ok = false
                    continue
                }
                poses[kind] = name
            }
            var anchors: [FigureAnchorKind: String] = [:]
            for kind in spectator ? FigureAnchorKind.spectator : FigureAnchorKind.field {
                guard let name = v.anchors[kind.rawValue], figure.anchors[name] == kind else {
                    issue(.missingAnchor(kind.rawValue), role: role, resource: v.id)
                    ok = false
                    continue
                }
                anchors[kind] = name
            }
            guard ok else { return nil }
            return PersonVariant(id: v.id, role: role, figure: figure, face: face, portrait: closeUp, poses: poses, anchors: anchors)
        }

        static func isIdentifier(_ s: String) -> Bool {
            let allowed = Set("abcdefghijklmnopqrstuvwxyz0123456789-")
            return !s.isEmpty && s.count <= 64 && s.allSatisfy { allowed.contains($0) }
        }
    }

    /// A conservative count of simultaneous scene instances for a full crowd: every person once, five
    /// articulated people, three deliveries, residue on every interactive figure and the venue pieces.
    static func estimateInstances(_ skin: SkinResolution) -> Int {
        let companions = skin.recipes[.venueSeat]?.parameters["count"]?.int ?? 0
        let venue = 1200
        let articulated = 5 * 40
        let deliveries = 3 * 16
        let residue = 192 * ResidueBook.maximumMarksPerFigure
        return 192 + companions + articulated + deliveries + residue + venue
    }
}

/// Bindings resolved during validation, before the package's identity digest is attached.
struct SkinResolution {
    var people: [SkinRole: [PersonVariant]] = [:]
    var recipes: [SkinRole: SkinRecipe] = [:]
    var services: [SkinRole: SkinService] = [:]
}

struct SkinRejection: Error, Equatable, Sendable, CustomStringConvertible {
    var package: String
    var revision: Int
    var issues: [SkinIssue]

    var description: String { "\(package) r\(revision) rejected: " + issues.map(\.description).joined(separator: "; ") }
}
