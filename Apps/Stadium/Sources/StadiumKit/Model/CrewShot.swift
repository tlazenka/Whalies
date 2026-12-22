import Foundation
#if canImport(simd)
import simd
#endif
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame

/// Shared scene/Jumbotron RGB channels in 0...1.
struct Paint: Equatable {
    var r: Double
    var g: Double
    var b: Double

    init(_ r: Double, _ g: Double, _ b: Double) { self.r = r; self.g = g; self.b = b }

    func lit(_ k: Double) -> Paint { Paint(min(1, r * k), min(1, g * k), min(1, b * k)) }
}

enum Look {
    static let skin = Paint(0.9, 0.75, 0.6)
    static let shirts: [Paint] = [Paint(0.19, 0.69, 0.78), Paint(1, 0.584, 0), Paint(1, 1, 1), Paint(0, 0.478, 1),
                                  Paint(1, 0.176, 0.333), Paint(1, 0.8, 0), Paint(0.204, 0.78, 0.349), Paint(0.686, 0.322, 0.871)]
    static func shirt(_ figure: Int) -> Paint { shirts[(figure * 5 + figure / 7) % shirts.count] }
    static let tiers: [Paint] = [Paint(0.15, 0.35, 0.55), Paint(0.2, 0.42, 0.62), Paint(0.25, 0.5, 0.7)]
    static let gardenSeat = Paint(0.95, 0.55, 0.1)
    static let wall = Paint(0.35, 0.35, 0.35)
    static let doll = Paint(1, 1, 1)
    static let dollLit = Paint(1, 0.231, 0.188)
    static let hotDog = Paint(0.75, 0.25, 0.15)
    static let phone = Paint(0.1, 0.1, 0.12)

    // Dimensions are metres; torso axes are width, height, depth.
    static let torso = SIMD3<Float>(0.5, 0.9, 0.35)
    static let head: Float = 0.25
    static let hand: Float = 0.08
    static let dollBody = SIMD3<Float>(0.12, 0.18, 0.09)
    static let dollHead: Float = 0.12 * 1.4
    static let item: Float = 0.13
    static let phoneBox = SIMD3<Float>(0.08, 0.16, 0.012)

    // Camera-side fill keeps shirt colours legible when the scene sun hits them edge-on.
    static func light(_ normal: SIMD3<Float>, toward eye: SIMD3<Float>) -> Double {
        0.78 + 0.22 * Double(max(0, simd_dot(normal, simd_normalize(eye))))
    }
}

extension RideRig {

    struct FanPose: Equatable {
        var head: SIMD3<Float>
        var torso: SIMD3<Float>
        var hand: SIMD3<Float>?
        var forward: SIMD3<Float>
        var side: SIMD3<Float>

        var torsoAxes: (x: SIMD3<Float>, y: SIMD3<Float>, z: SIMD3<Float>) {
            (side, SIMD3(0, 1, 0), -forward)
        }
    }

    static func facing(_ f: Figure) -> SIMD3<Float> {
        let c = KartParameters.fieldCentre
        return simd_normalize(SIMD3<Float>(Float(c.x.double - f.x.double), 0, -Float(c.z.double - f.z.double)))
    }

    /// Rodrigues rotation about a unit axis, matching the scene's right-handed quaternion.
    static func turn(_ v: SIMD3<Float>, about k: SIMD3<Float>, by a: Float) -> SIMD3<Float> {
        v * cos(a) + simd_cross(k, v) * sin(a) + k * simd_dot(k, v) * (1 - cos(a))
    }

    // Keep thought poses still so the symbol alone cues the requested action.
    static func pose(_ f: Figure, state: CrowdState) -> FanPose {
        let fwd = facing(f), side = simd_cross(fwd, SIMD3<Float>(0, 1, 0))
        let rest = SceneMapping.scene(f.head)
        let drop: Float = state == .struck ? -0.25 : 0
        let head = rest + SIMD3(0, drop, 0)
        let torso = SceneMapping.scene(f.torso) + SIMD3(0, drop / 2, 0)
        let hand = state == .catching ? rest + fwd * 0.2 + side * -0.25 + SIMD3(0, 0.35, 0) : nil
        return FanPose(head: head, torso: torso, hand: hand, forward: fwd, side: side)
    }

    struct DollPose: Equatable {
        var body: SIMD3<Float>
        var head: SIMD3<Float>
        var bob: Float
        var lit: Bool
    }

    static func dollPose(_ p: FanPose, tick: Int, lit: Bool) -> DollPose {
        let bob = Float(0.05 * sin(Double(tick) * 0.9))
        let body = p.torso + p.forward * 0.38 + p.side * -0.2 + SIMD3(0, 0.08, 0)
        return DollPose(body: body, head: body + p.side * bob + SIMD3(0, 0.2 + abs(bob), 0), bob: bob, lit: lit)
    }

    static func onHisPhone(_ s: StadiumSnapshot, figure i: Int) -> Bool {
        guard let on = s.ride.interlude.on, on.fan == i, i < s.crowd.states.count else { return false }
        return s.crowd.states[i] != .catching
    }

    static func lookingDown(_ p: FanPose) -> FanPose {
        var q = p
        q.head = p.head + p.forward * 0.05 + SIMD3(0, -0.05, 0)
        return q
    }

    static func phoneInHand(_ p: FanPose) -> (phone: SIMD3<Float>, hand: SIMD3<Float>) {
        let phone = p.torso + p.forward * 0.32 + SIMD3(0, 0.16, 0)
        return (phone, phone + p.side * 0.06 + SIMD3(0, -0.05, 0))
    }

    static let phoneTilt: Float = 0.6

    static func dollFanPose(_ s: StadiumSnapshot, _ inc: Incident, figures: [Figure]) -> FanPose? {
        guard figures.indices.contains(inc.figure), inc.figure < s.crowd.states.count else { return nil }
        return pose(figures[inc.figure], state: s.crowd.states[inc.figure])
    }

    /// Projected pieces in painter's order, farthest first.
    struct CrewShot: Equatable {
        enum Part: Equatable {
            case torso, head, hand, doll, glow, dollHead, thoughtBubble, thoughtSymbol, hotDog, ball, player, playerHead, cap, legs, phone
            case pupil, mouth, accessory, limb, mark, seat, badge, neighbour, neighbourFace, wear
            /// A link of a constructed chain (a seam, a ribbon, a sausage): shaded like its neighbours, without an outline,
            /// so the chain reads as one form.
            case trace

            /// Flat parts draw without shading or an outline.
            var isFlat: Bool {
                switch self {
                case .thoughtBubble, .thoughtSymbol, .pupil, .mouth, .mark, .badge, .neighbourFace, .wear: true
                default: false
                }
            }
        }

        struct Piece: Equatable {
            var part: Part
            var points: [SIMD2<Float>]
            var radius: Float
            var paint: Paint
            var light: Double
            var depth: Float
            /// The field participant (a FieldCast index) a piece of field coverage belongs to. Drawing ignores it; checks
            /// count players by team and role with it, the same in either package, never by shirt colour (chapter 33).
            var athlete: Int? = nil
        }

        var backdrop: Paint
        var pieces: [Piece]
        /// Outline weight for shaded pieces, from the package's close-up treatment.
        var outline: Float = 1

        func parts(_ part: Part) -> [Piece] { pieces.filter { $0.part == part } }
    }

    static let crewSize = SIMD2<Float>(480, 270)
}
