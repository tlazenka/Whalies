// Person construction data read from figure recipes. Lengths are in bare-head heights unless noted.

/// Standing height divided by bare head height is the main construction variable (chapter 04).
struct FigureBuild: Equatable, Hashable, Sendable {
    /// Bare head height, chin to crown, in metres.
    var head: Float
    /// Head width and depth as fractions of its height.
    var width: Float
    var depth: Float
    var neck: Float
    /// Hip joint to the base of the neck.
    var torso: Float
    var thigh: Float
    /// Knee to ankle.
    var shin: Float
    /// Ankle to sole.
    var foot: Float
    var upperArm: Float
    var forearm: Float
    /// Breadth across the two arm attachment points, in head widths.
    var shoulders: Float
    /// Spacing of the hip joints, in head widths.
    var hips: Float
    /// Chest depth.
    var chest: Float
    /// Limb radius.
    var limb: Float
    /// Forward lean of the trunk at rest, in radians.
    var lean: Float

    var standingHeads: Float { foot + shin + thigh + torso + neck + 1 }
    var headWidth: Float { width * head }

    static let keys = ["head", "width", "depth", "neck", "torso", "thigh", "shin", "foot", "upperArm", "forearm", "shoulders", "hips",
                       "chest", "limb", "lean"]

    /// Bounds keep every derived transform finite and every limb visible.
    static let ranges: [String: ClosedRange<Double>] = [
        "head": 0.15...0.7, "width": 0.5...1.2, "depth": 0.5...1.3, "neck": 0.02...0.5, "torso": 0.5...2.2, "thigh": 0.3...1.6,
        "shin": 0.3...1.6, "foot": 0.05...0.4, "upperArm": 0.3...1.4, "forearm": 0.3...1.3, "shoulders": 0.6...2.4, "hips": 0.3...1.4,
        "chest": 0.3...1.2, "limb": 0.05...0.3, "lean": -0.3...0.5,
    ]

    init(head: Float, width: Float, depth: Float, neck: Float, torso: Float, thigh: Float, shin: Float, foot: Float, upperArm: Float,
         forearm: Float, shoulders: Float, hips: Float, chest: Float, limb: Float, lean: Float) {
        self.head = head; self.width = width; self.depth = depth; self.neck = neck; self.torso = torso; self.thigh = thigh; self.shin = shin
        self.foot = foot; self.upperArm = upperArm; self.forearm = forearm; self.shoulders = shoulders; self.hips = hips; self.chest = chest
        self.limb = limb; self.lean = lean
    }

    init?(_ json: [String: JSONValue]) {
        var v: [String: Float] = [:]
        for key in Self.keys {
            guard let n = json[key]?.number, let range = Self.ranges[key], range.contains(n) else { return nil }
            v[key] = Float(n)
        }
        guard Set(json.keys) == Set(Self.keys) else { return nil }
        self.init(head: v["head"]!, width: v["width"]!, depth: v["depth"]!, neck: v["neck"]!, torso: v["torso"]!, thigh: v["thigh"]!,
                  shin: v["shin"]!, foot: v["foot"]!, upperArm: v["upperArm"]!, forearm: v["forearm"]!, shoulders: v["shoulders"]!,
                  hips: v["hips"]!, chest: v["chest"]!, limb: v["limb"]!, lean: v["lean"]!)
    }
}

enum HairStyle: String, CaseIterable, Sendable { case crop, short, long, bun, curly, bald }
enum Sleeves: String, CaseIterable, Sendable { case short, long }
enum Legwear: String, CaseIterable, Sendable { case trousers, shorts, skirt }
enum Accessory: String, CaseIterable, Sendable { case none, cap, glasses, sunhat, headband, scarf }
/// band: one broad chest band with dark sleeve ends (Field r2 home); sides: paired light side bands (Field r2 visitors).
enum TorsoPattern: String, CaseIterable, Sendable { case plain, bands, stripe, panel, band, sides }

/// Independently drawn colour regions and separate accessories.
struct FigureLook: Equatable, Hashable, Sendable {
    var skin: Paint
    var shirt: Paint
    var lower: Paint
    var shoes: Paint
    var hair: Paint
    var accent: Paint
    var hairStyle: HairStyle
    var sleeves: Sleeves
    var legwear: Legwear
    var accessory: Accessory
    var pattern: TorsoPattern

    static let colourKeys = ["skin", "shirt", "lower", "shoes", "hair", "accent"]

    init?(_ json: [String: JSONValue]) {
        var c: [String: Paint] = [:]
        for key in Self.colourKeys {
            guard let p = SkinRecipe.paint(json[key]) else { return nil }
            c[key] = p
        }
        guard let hairStyle = HairStyle(rawValue: json["hairStyle"]?.string ?? ""),
              let sleeves = Sleeves(rawValue: json["sleeves"]?.string ?? ""),
              let legwear = Legwear(rawValue: json["legwear"]?.string ?? ""),
              let accessory = Accessory(rawValue: json["accessory"]?.string ?? ""),
              let pattern = TorsoPattern(rawValue: json["pattern"]?.string ?? "") else { return nil }
        let allowed = Set(Self.colourKeys + ["hairStyle", "sleeves", "legwear", "accessory", "pattern"])
        guard Set(json.keys).isSubset(of: allowed) else { return nil }
        skin = c["skin"]!; shirt = c["shirt"]!; lower = c["lower"]!; shoes = c["shoes"]!; hair = c["hair"]!; accent = c["accent"]!
        self.hairStyle = hairStyle; self.sleeves = sleeves; self.legwear = legwear; self.accessory = accessory; self.pattern = pattern
    }

    init(skin: Paint, shirt: Paint, lower: Paint, shoes: Paint, hair: Paint, accent: Paint, hairStyle: HairStyle, sleeves: Sleeves,
         legwear: Legwear, accessory: Accessory, pattern: TorsoPattern) {
        self.skin = skin; self.shirt = shirt; self.lower = lower; self.shoes = shoes; self.hair = hair; self.accent = accent
        self.hairStyle = hairStyle; self.sleeves = sleeves; self.legwear = legwear; self.accessory = accessory; self.pattern = pattern
    }
}

extension Paint: Hashable {
    func hash(into hasher: inout Hasher) { hasher.combine(r); hasher.combine(g); hasher.combine(b) }
}

/// A figure recipe: construction, appearance, and the poses and anchors it publishes under its own names.
struct FigureRecipe: Equatable, Hashable, Sendable {
    var style: SkinStyle
    var build: FigureBuild
    var look: FigureLook
    /// Recipe pose identifier to the built-in pose it selects.
    var poses: [String: FigurePoseKind]
    /// Recipe anchor identifier to the built-in anchor it publishes.
    var anchors: [String: FigureAnchorKind]

    init(style: SkinStyle, build: FigureBuild, look: FigureLook, poses: [String: FigurePoseKind], anchors: [String: FigureAnchorKind]) {
        self.style = style; self.build = build; self.look = look; self.poses = poses; self.anchors = anchors
    }

    init?(_ recipe: SkinRecipe) {
        guard recipe.generator == .figure, let build = FigureBuild(recipe.object("build")), let look = FigureLook(recipe.object("look")) else { return nil }
        var poses: [String: FigurePoseKind] = [:]
        for (name, value) in recipe.object("poses") {
            guard let kind = value.string.flatMap(FigurePoseKind.init(rawValue:)) else { return nil }
            poses[name] = kind
        }
        var anchors: [String: FigureAnchorKind] = [:]
        for (name, value) in recipe.object("anchors") {
            guard let kind = value.string.flatMap(FigureAnchorKind.init(rawValue:)) else { return nil }
            anchors[name] = kind
        }
        self.init(style: recipe.style, build: build, look: look, poses: poses, anchors: anchors)
    }
}

/// An expression sheet: the six mouth signals, the fixed pupil size and the face ink.
struct FaceSheet: Equatable, Hashable, Sendable {
    var style: SkinStyle
    var signals: Set<FaceSignal>
    /// Pupil radius as a fraction of bare head height, the same for every age.
    var pupil: Float
    var eyeSpacing: Float
    var eyeHeight: Float
    var mouthHeight: Float
    var ink: Paint
    var open: Paint
    var tongue: Paint

    init?(_ recipe: SkinRecipe) {
        guard recipe.generator == .faces, let list = recipe.value("signals")?.array else { return nil }
        let signals = list.compactMap { $0.string.flatMap(FaceSignal.init(rawValue:)) }
        guard signals.count == list.count else { return nil }
        style = recipe.style
        self.signals = Set(signals)
        pupil = recipe.number("pupil", 0.075)
        eyeSpacing = recipe.number("eyeSpacing", 0.34)
        eyeHeight = recipe.number("eyeHeight", 0.1)
        mouthHeight = recipe.number("mouthHeight", -0.45)
        // A colour that is present must be valid; an absent optional one takes the default.
        for key in ["ink", "open", "tongue"] where recipe.value(key) != nil && SkinRecipe.paint(recipe.value(key)) == nil { return nil }
        ink = SkinRecipe.paint(recipe.value("ink")) ?? Paint(0.07, 0.07, 0.07)
        open = SkinRecipe.paint(recipe.value("open")) ?? Paint(0.36, 0.11, 0.11)
        tongue = SkinRecipe.paint(recipe.value("tongue")) ?? Paint(0.88, 0.38, 0.48)
        guard pupil > 0.02, pupil < 0.2, abs(eyeSpacing) < 0.9, abs(eyeHeight) < 0.6, mouthHeight > -0.85, mouthHeight < -0.1 else { return nil }
    }
}
