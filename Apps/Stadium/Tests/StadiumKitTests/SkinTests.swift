// The skin contract (chapter 10): both bundled packages resolve every role on their own, and a package
// with any defect is rejected as a unit before a session can start.

import Foundation
import Testing
import StadiumCore
import CrowdCore
import StadiumGame
@testable import StadiumKit

extension JSONValue {
    /// Compact JSON with sorted keys, for building defective packages from the bundled ones.
    var text: String {
        switch self {
        case .null: return "null"
        case .bool(let b): return b ? "true" : "false"
        case .number(let n): return n == n.rounded() && abs(n) < 1e15 ? String(Int(n)) : String(n)
        case .string(let s): return "\"" + s.replacingOccurrences(of: "\\", with: "\\\\").replacingOccurrences(of: "\"", with: "\\\"") + "\""
        case .array(let a): return "[" + a.map(\.text).joined(separator: ",") + "]"
        case .object(let o): return "{" + o.keys.sorted().map { "\"\($0)\":" + o[$0]!.text }.joined(separator: ",") + "}"
        }
    }
}

/// A bundled package copied into memory: the manifest, its catalog and every catalog resource.
struct PackageCopy {
    var files: [String: [UInt8]]
    let catalogPath: String

    init(_ id: String) throws {
        let source = try #require(SkinLibrary.source(id))
        let manifest = try #require(source.read("manifest.json"))
        let catalogID = try #require(JSONValue.parse(manifest)?.object?["catalog"]?.string)
        catalogPath = catalogID + ".json"
        let catalog = try #require(source.read(catalogPath))
        files = ["manifest.json": manifest, catalogPath: catalog]
        for entry in try #require(JSONValue.parse(catalog)?.object?["resources"]?.array) {
            let path = try #require(entry.object?["path"]?.string)
            files[path] = try #require(source.read(path))
        }
    }

    var source: SkinMemory { SkinMemory(label: "copy", files: files) }

    func json(_ path: String) -> [String: JSONValue] { JSONValue.parse(files[path] ?? [])?.object ?? [:] }

    mutating func write(_ path: String, _ value: [String: JSONValue]) { files[path] = Array(JSONValue.object(value).text.utf8) }

    var manifest: [String: JSONValue] {
        get { json("manifest.json") }
        set { write("manifest.json", newValue) }
    }

    var catalogEntries: [JSONValue] {
        get { json(catalogPath)["resources"]?.array ?? [] }
        set {
            var c = json(catalogPath)
            c["resources"] = .array(newValue)
            write(catalogPath, c)
        }
    }

    func path(of resource: String) -> String? {
        catalogEntries.first { $0.object?["id"]?.string == resource }?.object?["path"]?.string
    }

    /// Replace a resource's bytes and record their digest, so only the intended defect remains.
    mutating func replace(_ resource: String, with bytes: [UInt8]) {
        guard let path = path(of: resource) else { return }
        files[path] = bytes
        catalogEntries = catalogEntries.map { entry in
            guard var o = entry.object, o["id"]?.string == resource else { return entry }
            o["sha256"] = .string(SkinSHA256.hex(bytes))
            return .object(o)
        }
    }

    mutating func editRecipe(_ resource: String, _ change: (inout [String: JSONValue]) -> Void) {
        guard let path = path(of: resource) else { return }
        var recipe = json(path)
        var parameters = recipe["parameters"]?.object ?? [:]
        change(&parameters)
        recipe["parameters"] = .object(parameters)
        replace(resource, with: Array(JSONValue.object(recipe).text.utf8))
    }

    mutating func editRoles(_ change: (inout [String: JSONValue]) -> Void) {
        var m = manifest
        var roles = m["roles"]?.object ?? [:]
        change(&roles)
        m["roles"] = .object(roles)
        manifest = m
    }
}

private func reasons(_ result: Result<ResolvedSkin, SkinRejection>) -> [SkinIssue.Reason] {
    if case .failure(let rejection) = result { return rejection.issues.map(\.reason) }
    return []
}

@Test
func sha256MatchesTheStandardVectors() {
    #expect(SkinSHA256.hex(Array("abc".utf8)) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
    #expect(SkinSHA256.hex([]) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")
    #expect(SkinSHA256.hex(Array("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq".utf8))
            == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1")
    #expect(SkinSHA256.hex([UInt8](repeating: UInt8(ascii: "a"), count: 1000)) == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3")
    let ramp = (0..<3).flatMap { _ in (0..<256).map { UInt8($0) } }
    #expect(SkinSHA256.hex(ramp) == "f3a25aa93aa2fbba28d79260535bbd6a5eb0fc1c24a8b0f04e12b484c1dfe363")
}

@Test
func bothBundledPackagesResolveEveryRoleOnTheirOwn() throws {
    for id in SkinLibrary.ids {
        let skin = try SkinLibrary.stage(id).get()
        #expect(skin.id == id && skin.revision == SkinLibrary.pinned[id]?.revision && skin.digest == SkinLibrary.pinned[id]?.digest)
        for role in SkinRole.allCases {
            let bound = skin.recipes[role] != nil || skin.services[role] != nil || !(skin.people[role] ?? []).isEmpty
            #expect(bound, "\(id) leaves \(role.rawValue) unbound")
        }
        #expect(Set(skin.services.keys) == [.performerMascot, .performerDriver, .displayNativeGame, .displayPhone, .effectLens])
        // Every person variant supports every required pose, anchor and expression.
        for role in SkinRole.spectators + SkinRole.fieldRoles {
            for v in skin.people[role] ?? [] {
                let poses = role.prefix == "spectator" ? FigurePoseKind.spectator : FigurePoseKind.field
                let anchors = role.prefix == "spectator" ? FigureAnchorKind.spectator : FigureAnchorKind.field
                #expect(Set(v.poses.keys) == Set(poses) && Set(v.anchors.keys) == Set(anchors), "\(v.id)")
                #expect(v.face.signals == Set(FaceSignal.allCases), "\(v.id)")
            }
        }
        // One pupil size per package, the same for every age study.
        let pupils = Set((skin.people.values.flatMap { $0 }).map(\.face.pupil))
        #expect(pupils.count == 1)
        #expect(skin.bytes <= SkinBudget.phone.maxPackageBytes && skin.estimatedInstances <= SkinBudget.phone.maxInstances)
        #expect(skin.provenance.values.allSatisfy { $0.hasPrefix("CB-") }, "every resource names its contribution record")
    }
    let field = try SkinLibrary.stage("field").get(), shapes = try SkinLibrary.stage("shapes").get()
    #expect(field.recipe(.signalThought)?.style == .rounded && shapes.recipe(.signalThought)?.style == .stacked)
    let fieldVariants = Set(field.people.values.flatMap { $0 }.map(\.id))
    let shapesVariants = Set(shapes.people.values.flatMap { $0 }.map(\.id))
    #expect(fieldVariants.isDisjoint(with: shapesVariants))
}

@Test
func shapesStartsWithFieldArtUnavailable() throws {
    // E01: a test bundle that holds only the Shapes package.
    let copy = try PackageCopy("shapes")
    var asked: [String] = []
    let staged = SkinLibrary.stageWithFallback("shapes", source: { id in
        asked.append(id)
        return id == "shapes" ? copy.source : nil
    })
    #expect(staged.skin?.id == "shapes" && staged.failures.isEmpty && !staged.fellBack)
    #expect(asked == ["shapes"], "Field was never consulted")
}

@Test
func aDefectivePackageIsRejectedAsAUnit() throws {
    let base = try PackageCopy("field")
    #expect(SkinValidator.validate(base.source).isSuccess)
    var cases: [(String, PackageCopy, (SkinIssue.Reason) -> Bool)] = []

    var schema = base
    schema.manifest = schema.manifest.merging(["schema": .number(2)]) { $1 }
    cases.append(("unknown schema", schema, { if case .unknownSchema(2) = $0 { true } else { false } }))

    var anchor = base
    anchor.editRoles { roles in
        guard var list = roles["spectator.adult"]?.array, var first = list[0].object, var anchors = first["anchors"]?.object else { return }
        anchors["leftGrip"] = nil
        first["anchors"] = .object(anchors)
        list[0] = .object(first)
        roles["spectator.adult"] = .array(list)
    }
    cases.append(("missing hand anchor", anchor, { if case .missingAnchor("leftGrip") = $0 { true } else { false } }))

    var expression = base
    expression.editRecipe("field-faces") { p in
        p["signals"] = .array(FaceSignal.allCases.filter { $0 != .tongueOut }.map { .string($0.rawValue) })
    }
    cases.append(("incomplete expression set", expression, { if case .missingExpression("tongueOut") = $0 { true } else { false } }))

    var digest = base
    if let path = digest.path(of: "field-hot-dog"), var bytes = digest.files[path] {
        bytes.append(UInt8(ascii: " "))
        digest.files[path] = bytes
    }
    cases.append(("corrupt digest", digest, { if case .badDigest = $0 { true } else { false } }))

    var duplicate = base
    duplicate.catalogEntries = duplicate.catalogEntries + [duplicate.catalogEntries[0]]
    cases.append(("duplicate ID", duplicate, { if case .duplicateID = $0 { true } else { false } }))

    var traversal = base
    traversal.catalogEntries = traversal.catalogEntries.map { entry in
        guard var o = entry.object, o["id"]?.string == "field-bun" else { return entry }
        o["path"] = .string("../shapes/manifest.json")
        return .object(o)
    }
    cases.append(("path traversal", traversal, { if case .pathOutsideBundle = $0 { true } else { false } }))

    var remote = base
    remote.catalogEntries = remote.catalogEntries.map { entry in
        guard var o = entry.object, o["id"]?.string == "field-bun" else { return entry }
        o["path"] = .string("https://example.invalid/bun.json")
        return .object(o)
    }
    cases.append(("remote location", remote, { if case .pathOutsideBundle = $0 { true } else { false } }))

    var cycle = base
    cycle.catalogEntries = cycle.catalogEntries.map { entry in
        guard var o = entry.object, let id = o["id"]?.string, id == "field-bun" || id == "field-mustard" else { return entry }
        o["uses"] = .array([.string(id == "field-bun" ? "field-mustard" : "field-bun")])
        return .object(o)
    }
    cases.append(("cyclic reference", cycle, { if case .cyclicReference = $0 { true } else { false } }))

    var oversized = base
    if let path = oversized.path(of: "field-bun"), let bytes = oversized.files[path] {
        oversized.replace("field-bun", with: bytes + [UInt8](repeating: UInt8(ascii: " "), count: 70_000))
    }
    cases.append(("oversized resource", oversized, { if case .overBudget = $0 { true } else { false } }))

    var missing = base
    missing.editRoles { $0["prop.glove"] = nil }
    cases.append(("missing mandatory role", missing, { if case .missingRole = $0 { true } else { false } }))

    var empty = base
    empty.editRoles { $0["spectator.teen"] = .array([]) }
    cases.append(("silently empty mapping", empty, { if case .emptyBinding = $0 { true } else { false } }))

    var script = base
    script.catalogEntries = script.catalogEntries.map { entry in
        guard var o = entry.object, o["id"]?.string == "field-bun" else { return entry }
        o["kind"] = .string("script")
        return .object(o)
    }
    cases.append(("script resource", script, { if case .unsupportedResource = $0 { true } else { false } }))

    var wrong = base
    wrong.editRoles { $0["prop.hotDog"] = .string("field-faces") }
    cases.append(("wrong generator", wrong, { if case .wrongGenerator = $0 { true } else { false } }))

    for (name, copy, expected) in cases {
        let result = SkinValidator.validate(copy.source)
        #expect(!result.isSuccess, "\(name) accepted")
        #expect(reasons(result).contains(where: expected), "\(name): \(reasons(result))")
    }
}

@Test
func aFailedChoiceFallsBackToFieldAndAFailedFieldStopsAtRecovery() throws {
    var broken = try PackageCopy("shapes")
    broken.editRecipe("shapes-faces") { $0["signals"] = .array([.string("happy")]) }
    let field = try PackageCopy("field")
    let staged = SkinLibrary.stageWithFallback("shapes", source: { $0 == "shapes" ? broken.source : field.source })
    #expect(staged.skin?.id == "field" && staged.fellBack && staged.failures.count == 1)
    let failure = try #require(staged.failures.first)
    #expect(failure.package == "shapes" && failure.revision == 1 && failure.issues.contains { $0.role == .spectatorChild })
    var brokenField = field
    brokenField.editRoles { $0["venue.board"] = nil }
    let none = SkinLibrary.stageWithFallback("shapes", source: { $0 == "shapes" ? broken.source : brokenField.source })
    #expect(none.skin == nil && none.failures.map(\.package) == ["shapes", "field"])
    // The same id and revision may never carry different contents, even when the contents are valid.
    var renamed = field
    renamed.editRecipe("field-bun") { $0["colors"] = .object(["bun": .array([.number(1), .number(1), .number(1)])]) }
    #expect(SkinValidator.validate(renamed.source).isSuccess)
    let pinned = SkinLibrary.stage("field", source: renamed.source)
    #expect(reasons(pinned).contains { if case .badDigest = $0 { true } else { false } })
}

@Test
@MainActor
func aSessionNeverStartsWithoutABoundPackage() {
    let s = StadiumSession(skin: "shapes")
    s.preferences = nil
    s.audioOutput = .off
    #expect(s.skin?.id == "shapes" && s.cast.members.count == 192 && s.cast.members.allSatisfy { $0.variant.id.hasPrefix("s-") })
    s.stop()
    // A choice made during play waits for the next new session.
    s.chooseSkin("field")
    s.reset(to: .stadium)
    s.stop()
    #expect(s.skin?.id == "shapes" && s.pendingSkin == "field")
    s.playAgain()
    s.stop()
    #expect(s.skin?.id == "field" && s.cast.members.allSatisfy { $0.variant.id.hasPrefix("f-") })
}

extension Result {
    var isSuccess: Bool { if case .success = self { true } else { false } }
}
