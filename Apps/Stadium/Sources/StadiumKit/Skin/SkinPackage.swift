// Skin packages: a UTF-8 manifest, a local catalog and recipe files read through a confined source.

import Foundation

/// Generic JSON, so manifests, catalogs and recipes can be checked key by key.
enum JSONValue: Equatable, Sendable {
    case null
    case bool(Bool)
    case number(Double)
    case string(String)
    case array([JSONValue])
    case object([String: JSONValue])

    var object: [String: JSONValue]? { if case .object(let o) = self { o } else { nil } }
    var array: [JSONValue]? { if case .array(let a) = self { a } else { nil } }
    var string: String? { if case .string(let s) = self { s } else { nil } }
    var number: Double? { if case .number(let n) = self { n } else { nil } }
    var int: Int? {
        guard case .number(let n) = self, n.isFinite, n == n.rounded(), abs(n) < 1e15 else { return nil }
        return Int(n)
    }

    static func parse(_ bytes: [UInt8]) -> JSONValue? {
        guard String(bytes: bytes, encoding: .utf8) != nil else { return nil }
        return try? JSONDecoder().decode(JSONValue.self, from: Data(bytes))
    }
}

extension JSONValue: Decodable {
    init(from decoder: Decoder) throws {
        let c = try decoder.singleValueContainer()
        if c.decodeNil() {
            self = .null
        } else if let b = try? c.decode(Bool.self) {
            self = .bool(b)
        } else if let n = try? c.decode(Double.self) {
            self = .number(n)
        } else if let s = try? c.decode(String.self) {
            self = .string(s)
        } else if let a = try? c.decode([JSONValue].self) {
            self = .array(a)
        } else {
            self = .object(try c.decode([String: JSONValue].self))
        }
    }
}

/// A person variant: one appearance bound to every depiction of an instance.
struct SkinVariant: Equatable, Sendable {
    var id: String
    var world: String
    var closeUp: String
    /// App pose kind to the recipe's pose identifier.
    var poses: [String: String]
    /// App anchor kind to the recipe's anchor identifier.
    var anchors: [String: String]
    var expressions: String
}

enum SkinBinding: Equatable, Sendable {
    case resource(String)
    case service(SkinService)
    case variants([SkinVariant])
}

struct SkinManifest: Equatable, Sendable {
    static let schema = 1
    var id: String
    var revision: Int
    var name: String
    var catalog: String
    var roles: [SkinRole: SkinBinding]
}

struct SkinCatalogEntry: Equatable, Sendable {
    var id: String
    var kind: String
    var path: String
    var sha256: String
    var provenance: String
    var uses: [String]
    var fallback: String?
}

struct SkinCatalog: Equatable, Sendable {
    static let schema = 1
    var id: String
    var entries: [String: SkinCatalogEntry]
}

/// Reads package files by relative path; every implementation confines reads to its package.
protocol SkinFileSource {
    var label: String { get }
    func read(_ path: String) -> [UInt8]?
}

/// Only plain relative paths inside the package: no scheme, no absolute path, no parent step.
enum SkinPath {
    static func isConfined(_ path: String) -> Bool {
        guard !path.isEmpty, path.count <= 160, !path.hasPrefix("/"), !path.contains("\\"), !path.contains("://"),
              !path.contains(":") else { return false }
        let allowed = Set("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_./")
        guard path.allSatisfy({ allowed.contains($0) }) else { return false }
        let parts = path.split(separator: "/", omittingEmptySubsequences: false)
        return parts.allSatisfy { !$0.isEmpty && $0 != "." && $0 != ".." }
    }
}

/// A package directory on disk, normally inside the app bundle.
struct SkinDirectory: SkinFileSource {
    let root: URL
    var label: String { root.lastPathComponent }

    func read(_ path: String) -> [UInt8]? {
        guard SkinPath.isConfined(path) else { return nil }
        let base = root.standardizedFileURL.resolvingSymlinksInPath().path
        let url = root.appendingPathComponent(path).standardizedFileURL.resolvingSymlinksInPath()
        guard url.path.hasPrefix(base + "/") else { return nil }
        guard let data = try? Data(contentsOf: url) else { return nil }
        return [UInt8](data)
    }
}

/// An in-memory package for tests and for staging copies.
struct SkinMemory: SkinFileSource {
    var label: String
    var files: [String: [UInt8]]

    func read(_ path: String) -> [UInt8]? {
        guard SkinPath.isConfined(path) else { return nil }
        return files[path]
    }
}
