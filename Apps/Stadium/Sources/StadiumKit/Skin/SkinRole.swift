// The presentation roles of the skin contract. Raw values are the manifest keys, prefix.suffix.

enum SkinRole: String, CaseIterable, Codable, Sendable, Comparable {
    case venueShell = "venue.shell", venueTier = "venue.tier", venueSeat = "venue.seat", venueAisle = "venue.aisle"
    case venueAccessibleBay = "venue.accessibleBay", venueGarden = "venue.garden", venueBoard = "venue.board"
    case venueIdentity = "venue.identity"
    case surfaceTurf = "surface.turf", surfaceDirt = "surface.dirt", surfaceLine = "surface.line", surfaceBase = "surface.base"
    case surfaceBoundary = "surface.boundary"
    case rideVehicle = "ride.vehicle", rideWheel = "ride.wheel", rideOutlet = "ride.outlet"
    case rideDeliveryMount = "ride.deliveryMount", rideBubble = "ride.bubble"
    case performerMascot = "performer.mascot", performerDriver = "performer.driver"
    case spectatorChild = "spectator.child", spectatorTeen = "spectator.teen", spectatorAdult = "spectator.adult"
    case spectatorOlderAdult = "spectator.olderAdult"
    case supportSeat = "support.seat", supportWheelchair = "support.wheelchair"
    case fieldPitcher = "field.pitcher", fieldCatcher = "field.catcher", fieldBatter = "field.batter"
    case fieldInfielder = "field.infielder", fieldOutfielder = "field.outfielder", fieldRunner = "field.runner"
    case fieldOfficial = "field.official"
    case teamHome = "team.home", teamVisitor = "team.visitor"
    case propHotDog = "prop.hotDog", propBun = "prop.bun", propMustard = "prop.mustard", propBall = "prop.ball"
    case propPhone = "prop.phone", propCollectible = "prop.collectible", propGlove = "prop.glove", propBat = "prop.bat"
    case signalThought = "signal.thought", signalHotDog = "signal.hotDog", signalBaseball = "signal.baseball"
    case signalMusic = "signal.music", signalStar = "signal.star", signalCorrect = "signal.correct"
    case signalIncorrect = "signal.incorrect", signalBeat = "signal.beat", signalLock = "signal.lock", signalCall = "signal.call"
    case effectResidue = "effect.residue", effectWear = "effect.wear", effectSpray = "effect.spray", effectLens = "effect.lens"
    case displayField = "display.field", displayPortrait = "display.portrait", displayNativeGame = "display.nativeGame"
    case displayPhone = "display.phone", displayOverlay = "display.overlay"
    case audioBeat = "audio.beat", audioCrowd = "audio.crowd", audioRequest = "audio.request", audioContact = "audio.contact"
    case audioDecision = "audio.decision", audioActivity = "audio.activity"

    static func < (a: SkinRole, b: SkinRole) -> Bool { a.rawValue < b.rawValue }

    var prefix: String { String(rawValue.prefix { $0 != "." }) }

    /// People bind to a nonempty list of variants; every other role binds to one resource or service.
    var isActor: Bool { prefix == "spectator" || prefix == "field" }

    static let spectators: [SkinRole] = [.spectatorChild, .spectatorTeen, .spectatorAdult, .spectatorOlderAdult]
    static let fieldRoles: [SkinRole] = [.fieldPitcher, .fieldCatcher, .fieldBatter, .fieldInfielder, .fieldOutfielder, .fieldRunner, .fieldOfficial]
}

/// Poses the app asks of each person; a variant maps each to one of its recipe's declared poses.
enum FigurePoseKind: String, CaseIterable, Codable, Sendable {
    case seated, request, receiving, struck, phone
    case stance, track, react

    static let spectator: [FigurePoseKind] = [.seated, .request, .receiving, .struck, .phone]
    static let field: [FigurePoseKind] = [.stance, .track, .react]
}

/// Attachment points the app reads from every person.
enum FigureAnchorKind: String, CaseIterable, Codable, Sendable {
    case seat, head, crown, gaze, face, torso, leftGrip, rightGrip, thought, leftFoot, rightFoot

    static let spectator: [FigureAnchorKind] = FigureAnchorKind.allCases
    static let field: [FigureAnchorKind] = [.head, .crown, .gaze, .face, .torso, .leftGrip, .rightGrip, .leftFoot, .rightFoot]
}

/// The six mouth signals of chapter 05, shared by people and the collectible.
enum FaceSignal: String, CaseIterable, Codable, Sendable {
    case pensive, happy, alarmed, whistling, tongueOut, exasperated
}

/// App-owned services a package may bind explicitly instead of supplying a resource.
enum SkinService: String, CaseIterable, Codable, Sendable {
    /// The accepted 3D Whaley: body, cap, grin, gaze, fins and spray origin.
    case acceptedWhaley = "baseline.whaley"
    /// The accepted flame driver.
    case acceptedFlame = "baseline.flame"
    /// The embedded native Whaley host and its screen mapping.
    case nativeGame = "whaley.embedded"
    /// The interactive phone explorer.
    case phoneExplorer = "phone.explorer"
    /// The water lens shader shared with the spray clock.
    case waterLens = "baseline.waterLens"

    /// Roles each service may fill.
    var roles: Set<SkinRole> {
        switch self {
        case .acceptedWhaley: [.performerMascot]
        case .acceptedFlame: [.performerDriver]
        case .nativeGame: [.displayNativeGame]
        case .phoneExplorer: [.displayPhone]
        case .waterLens: [.effectLens]
        }
    }
}
