// A recipe selects one built-in generator with data parameters; a package carries no executable logic.

enum SkinStyle: String, CaseIterable, Sendable {
    /// Rounded volumes, clothing panels and drawn faces (Field).
    case rounded
    /// Stacked solids, hinged limbs, patterned bands and geometric faces (Shapes).
    case stacked
}

enum SkinGenerator: String, CaseIterable, Sendable {
    case figure, faces, portrait, prop, support, venue, surface, ride, team, signal, effect, display, audio, palette

    /// Whether a resource of this generator may fill a role directly.
    func fills(_ role: SkinRole) -> Bool {
        switch self {
        case .figure: role.isActor
        case .faces, .palette: false
        case .portrait: role == .displayPortrait
        case .prop: role.prefix == "prop"
        case .support: role.prefix == "support"
        case .venue: role.prefix == "venue"
        case .surface: role.prefix == "surface"
        case .ride: role.prefix == "ride" || role == .performerDriver || role == .performerMascot
        case .team: role.prefix == "team"
        case .signal: role.prefix == "signal"
        case .effect: role.prefix == "effect"
        case .display: role == .displayField || role == .displayOverlay
        case .audio: role.prefix == "audio"
        }
    }

    /// Parameter keys every recipe of this generator must supply.
    var required: [String] {
        switch self {
        case .figure: ["build", "look", "poses", "anchors"]
        case .faces: ["signals", "pupil", "ink"]
        case .portrait: ["outline"]
        case .prop, .support, .venue, .surface, .ride, .signal, .effect, .display: ["part", "colors"]
        case .team: ["side", "colors", "pattern"]
        case .audio: ["cue", "voice"]
        case .palette: ["colors"]
        }
    }

    /// Every key a recipe of this generator may use.
    var allowed: Set<String> {
        switch self {
        case .figure: ["build", "look", "poses", "anchors"]
        case .faces: ["signals", "pupil", "ink", "open", "tongue", "eyeSpacing", "eyeHeight", "mouthHeight"]
        case .portrait: ["outline", "backdrop", "light"]
        case .prop, .support, .venue, .surface, .ride, .signal, .effect, .display: ["part", "colors", "size", "count", "pattern", "text"]
        case .team: ["side", "colors", "pattern", "name", "short"]
        case .audio: ["cue", "voice", "pitch", "length", "level"]
        case .palette: ["colors"]
        }
    }
}

struct SkinRecipe: Equatable, Sendable {
    var generator: SkinGenerator
    var style: SkinStyle
    var parameters: [String: JSONValue]

    func value(_ key: String) -> JSONValue? { parameters[key] }

    func number(_ key: String, _ fallback: Float) -> Float {
        guard let n = parameters[key]?.number, n.isFinite else { return fallback }
        return Float(n)
    }

    func string(_ key: String, _ fallback: String) -> String { parameters[key]?.string ?? fallback }

    func object(_ key: String) -> [String: JSONValue] { parameters[key]?.object ?? [:] }

    func color(_ key: String, _ fallback: Paint) -> Paint { SkinRecipe.paint(object("colors")[key]) ?? fallback }

    static func paint(_ value: JSONValue?) -> Paint? {
        guard let a = value?.array, a.count == 3 else { return nil }
        let c = a.compactMap(\.number)
        guard c.count == 3, c.allSatisfy({ $0.isFinite && $0 >= 0 && $0 <= 1 }) else { return nil }
        return Paint(c[0], c[1], c[2])
    }

    /// Parse `{"generator": ..., "style": ..., "parameters": {...}}`, reporting the first problem.
    static func parse(_ json: JSONValue) -> Result<SkinRecipe, SkinIssue.Reason> {
        guard let top = json.object else { return .failure(.unsupportedResource("a recipe must be an object")) }
        let extra = Set(top.keys).subtracting(["generator", "style", "parameters"])
        guard extra.isEmpty else { return .failure(.unsupportedResource("unknown recipe keys \(extra.sorted())")) }
        guard let g = top["generator"]?.string, let generator = SkinGenerator(rawValue: g) else {
            return .failure(.unsupportedResource("unknown generator \(top["generator"]?.string ?? "none")"))
        }
        guard let s = top["style"]?.string, let style = SkinStyle(rawValue: s) else {
            return .failure(.unsupportedResource("unknown style \(top["style"]?.string ?? "none")"))
        }
        guard let parameters = top["parameters"]?.object else { return .failure(.unsupportedResource("missing parameters")) }
        for key in generator.required where parameters[key] == nil {
            return .failure(.unsupportedResource("\(generator.rawValue) recipe without \(key)"))
        }
        let unknown = Set(parameters.keys).subtracting(generator.allowed)
        guard unknown.isEmpty else { return .failure(.unsupportedResource("unknown \(generator.rawValue) parameters \(unknown.sorted())")) }
        if let c = parameters["colors"]?.object {
            for (name, value) in c where paint(value) == nil { return .failure(.outOfBounds("colour \(name) is not three channels in 0...1")) }
        }
        return .success(SkinRecipe(generator: generator, style: style, parameters: parameters))
    }
}
