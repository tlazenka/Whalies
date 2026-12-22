// Seated and standing skeletons for every person. Figure-local coordinates: x to the person's right,
// y up and z backward, so forward is -z as for every RealityKit model in the scene.

import Foundation

/// A posed skeleton. Arrays hold the left side first, then the right.
struct FigureSkeleton: Equatable, Sendable {
    var hip: SIMD3<Float>
    var neck: SIMD3<Float>
    var head: SIMD3<Float>
    /// Head pitch about local x; positive tips the chin down.
    var nod: Float
    var shoulders: [SIMD3<Float>]
    var elbows: [SIMD3<Float>]
    var hands: [SIMD3<Float>]
    var hips: [SIMD3<Float>]
    var knees: [SIMD3<Float>]
    var ankles: [SIMD3<Float>]
    var toes: [SIMD3<Float>]
    /// Seat surface above the floor; the floor is at y = -seatHeight. Zero for standing people.
    var seatHeight: Float
    /// Both soles rest on the floor.
    var planted: Bool
}

/// Hand targets in figure-local coordinates that override a pose's own reach.
struct HandTargets: Equatable, Sendable {
    var left: SIMD3<Float>?
    var right: SIMD3<Float>?
    init(left: SIMD3<Float>? = nil, right: SIMD3<Float>? = nil) { self.left = left; self.right = right }
}

enum FigureRig {
    static let up = SIMD3<Float>(0, 1, 0)

    static func length(_ v: SIMD3<Float>) -> Float { (v * v).sum().squareRoot() }

    static func unit(_ v: SIMD3<Float>) -> SIMD3<Float> {
        let n: Float = length(v)
        return n > 1e-6 ? v / n : SIMD3<Float>(0, 1, 0)
    }

    static func dot(_ a: SIMD3<Float>, _ b: SIMD3<Float>) -> Float { (a * b).sum() }

    static func cross(_ a: SIMD3<Float>, _ b: SIMD3<Float>) -> SIMD3<Float> {
        let x: Float = a.y * b.z - a.z * b.y
        let y: Float = a.z * b.x - a.x * b.z
        let z: Float = a.x * b.y - a.y * b.x
        return SIMD3<Float>(x, y, z)
    }

    /// The largest share of an arm's length a seated grip may use (chapter 21), as FC_GRIP_REACH in the library.
    static let gripReach: Float = 0.94

    /// Two-bone reach from a root toward a target, no further than `limit` of their length; the middle joint bends
    /// toward the hint.
    static func reach(from a: SIMD3<Float>, to target: SIMD3<Float>, _ l1: Float, _ l2: Float, hint: SIMD3<Float>,
                      limit: Float = 0.999) -> (middle: SIMD3<Float>, end: SIMD3<Float>) {
        let d: SIMD3<Float> = target - a
        let full: Float = length(d)
        let dist: Float = min(max(full, 1e-4), (l1 + l2) * limit)
        let u: SIMD3<Float> = unit(d)
        let cosine: Float = min(1, max(-1, (l1 * l1 + dist * dist - l2 * l2) / (2 * l1 * dist)))
        let along: Float = l1 * cosine
        let out: Float = (max(0, l1 * l1 - along * along)).squareRoot()
        let side: SIMD3<Float> = unit(hint - u * dot(hint, u))
        let middle: SIMD3<Float> = a + u * along + side * out
        let end: SIMD3<Float> = a + u * dist
        return (middle, end)
    }

    /// Fit the seat so the bare head centre lands on the logical head target above the row floor. Field (rounded)
    /// people come from the library (DD-R3-1); Shapes keeps this construction.
    static func seatHeight(_ b: FigureBuild, headHeight: Float, style: SkinStyle = .stacked) -> Float {
        if style == .rounded { return FieldFigures.seatHeight(b, headHeight: headHeight) }
        let rest = trunk(b, pose: .seated)
        return headHeight - rest.head.y
    }

    private static func trunk(_ b: FigureBuild, pose: FigurePoseKind) -> (hip: SIMD3<Float>, neck: SIMD3<Float>, head: SIMD3<Float>, nod: Float) {
        let h: Float = b.head
        let hip = SIMD3<Float>(0, 0.2 * h, 0)
        let lean: Float = b.lean + (pose == .struck ? 0.42 : 0)
        let trunkDir = SIMD3<Float>(0, cos(lean), -sin(lean))
        let neck: SIMD3<Float> = hip + trunkDir * (b.torso * h)
        var nod: Float = lean * 0.4
        if pose == .phone { nod += 0.38 }
        if pose == .struck { nod += 0.25 }
        let headDir = SIMD3<Float>(0, cos(nod), -sin(nod))
        let head: SIMD3<Float> = neck + up * (b.neck * h) + headDir * (0.5 * h)
        return (hip, neck, head, nod)
    }

    /// A seated person. The seat is fitted unless given; thighs slope just enough to plant both soles
    /// when the legs can reach, between 8 and 24 degrees, otherwise the feet hang above the floor.
    static func seated(_ b: FigureBuild, pose: FigurePoseKind, headHeight: Float, seat: Float? = nil,
                       targets: HandTargets = HandTargets(), style: SkinStyle = .stacked) -> FigureSkeleton {
        if style == .rounded { return FieldFigures.seated(b, pose: pose, headHeight: headHeight, seat: seat, targets: targets) }
        let h: Float = b.head
        let w: Float = b.headWidth
        let t = trunk(b, pose: pose)
        let seatHeight: Float = seat ?? self.seatHeight(b, headHeight: headHeight)
        let reachDown: Float = (b.shin + b.foot) * h
        let need: Float = (t.hip.y + seatHeight - reachDown) / (b.thigh * h)
        let lowest: Float = 8 * .pi / 180, highest: Float = 24 * .pi / 180
        let drop: Float = min(highest, max(lowest, asin(min(1, max(-1, need))) + 0.004))
        var sk = FigureSkeleton(hip: t.hip, neck: t.neck, head: t.head, nod: t.nod, shoulders: [], elbows: [], hands: [], hips: [], knees: [],
                                ankles: [], toes: [], seatHeight: seatHeight, planted: true)
        let span: Float = b.shoulders * w, hipSpan: Float = b.hips * w
        for sx in [Float(-1), Float(1)] {
            let hj: SIMD3<Float> = t.hip + SIMD3<Float>(sx * hipSpan / 2, 0, 0)
            let knee: SIMD3<Float> = hj + SIMD3<Float>(0, -sin(drop), -cos(drop)) * (b.thigh * h)
            let shin: Float = b.shin * h
            let ankleY: Float = -seatHeight + b.foot * h
            let gap: Float = knee.y - ankleY
            var ankle: SIMD3<Float>
            if shin >= gap {
                let forward: Float = (max(0, shin * shin - gap * gap)).squareRoot()
                ankle = knee + SIMD3<Float>(0, -gap, -forward)
            } else {
                let a: Float = 10 * .pi / 180
                ankle = knee + SIMD3<Float>(0, -shin * cos(a), -shin * sin(a))
                sk.planted = false
            }
            let toe: SIMD3<Float> = ankle + SIMD3<Float>(0, -b.foot * h * 0.6, -0.62 * h)
            let shoulder: SIMD3<Float> = t.neck + SIMD3<Float>(sx * span / 2, -0.1 * h, 0.02 * h)
            let left = sx < 0
            var target: SIMD3<Float>
            var hint: SIMD3<Float>
            switch pose {
            case .request where !left:
                target = t.head + SIMD3<Float>(0.45 * h, 0.9 * h, -0.2 * h)
                hint = SIMD3<Float>(1, -0.2, 0.4)
            case .receiving where left:
                target = t.head + SIMD3<Float>(-0.62 * h, 0.75 * h, -0.45 * h)
                hint = SIMD3<Float>(-1, -0.3, 0.3)
            case .receiving:
                target = t.neck + SIMD3<Float>(0.2 * h, -0.1 * h, -0.75 * h)
                hint = SIMD3<Float>(1, -0.6, 0)
            case .struck:
                target = t.head + SIMD3<Float>(sx * 0.12 * h, 0.25 * h, -0.6 * h)
                hint = SIMD3<Float>(sx, -0.5, 0)
            case .phone:
                target = t.neck + SIMD3<Float>(sx * 0.12 * h, -0.45 * h, -0.95 * h)
                hint = SIMD3<Float>(sx, -0.8, 0.2)
            default:
                target = hj + SIMD3<Float>(-sx * 0.02 * h, 0.24 * h, -0.5 * b.thigh * h)
                hint = SIMD3<Float>(sx * 0.5, -0.2, 1)
            }
            let fixed = left ? targets.left : targets.right
            if let fixed { target = fixed }
            // Chapter 21: a grip at the lap, chest, phone or catch keeps the elbow bent; only the raised request arm
            // may straighten.
            let limit: Float = pose == .request && !left && fixed == nil ? 0.999 : gripReach
            let arm = reach(from: shoulder, to: target, b.upperArm * h, b.forearm * h, hint: hint, limit: limit)
            sk.shoulders.append(shoulder); sk.elbows.append(arm.middle); sk.hands.append(arm.end)
            sk.hips.append(hj); sk.knees.append(knee); sk.ankles.append(ankle); sk.toes.append(toe)
        }
        return sk
    }

    /// A standing athlete or official, soles on the ground at y = 0. Crouch bends the knees for catchers.
    static func standing(_ b: FigureBuild, pose: FigurePoseKind, crouch: Float = 0, targets: HandTargets = HandTargets(),
                         style: SkinStyle = .stacked, side: Float = 0) -> FigureSkeleton {
        if style == .rounded { return FieldFigures.standing(b, pose: pose, crouch: crouch, targets: targets, side: side) }
        let h: Float = b.head
        let w: Float = b.headWidth
        let bend: Float = min(1.1, max(0, crouch + (pose == .stance ? 0.12 : 0.05)))
        let thigh: Float = b.thigh * h, shin: Float = b.shin * h, foot: Float = b.foot * h
        let hipSpan: Float = b.hips * w, span: Float = b.shoulders * w
        // Knees bend forward; the hip drops by the folded leg's lost height.
        let knee = SIMD3<Float>(0, foot + shin * cos(bend * 0.5), -shin * sin(bend * 0.5))
        let hipY: Float = knee.y + thigh * cos(bend * 0.9)
        let hip = SIMD3<Float>(0, hipY, thigh * sin(bend * 0.9) * 0.5)
        // A crouch past 1 also stoops (fc_figure_standing_leaning), so a glove can meet a ground ball.
        let lean: Float = b.lean + bend * 0.35 + max(0, crouch - 1)
        // A side lean (chapter 25) tips the trunk about the hip as fc_figure_standing_leaning does; the neck and head stay upright.
        let trunkDir = SIMD3<Float>(cos(lean) * sin(side), cos(lean) * cos(side), -sin(lean))
        let neck: SIMD3<Float> = hip + trunkDir * (b.torso * h)
        let nod: Float = lean * 0.3
        let headDir = SIMD3<Float>(0, cos(nod), -sin(nod))
        let head: SIMD3<Float> = neck + up * (b.neck * h) + headDir * (0.5 * h)
        var sk = FigureSkeleton(hip: hip, neck: neck, head: head, nod: nod, shoulders: [], elbows: [], hands: [], hips: [], knees: [],
                                ankles: [], toes: [], seatHeight: 0, planted: true)
        for sx in [Float(-1), Float(1)] {
            let hj: SIMD3<Float> = hip + SIMD3<Float>(sx * hipSpan / 2, 0, 0)
            let k: SIMD3<Float> = SIMD3<Float>(sx * hipSpan * 0.55, knee.y, knee.z)
            let ankle = SIMD3<Float>(sx * hipSpan * 0.6, foot, 0)
            let toe: SIMD3<Float> = ankle + SIMD3<Float>(0, -foot * 0.6, -0.62 * h)
            let shoulder: SIMD3<Float> = neck + SIMD3<Float>(sx * span / 2, -0.1 * h, 0.02 * h)
            let left = sx < 0
            var target: SIMD3<Float>
            var hint: SIMD3<Float>
            switch pose {
            case .react:
                target = head + SIMD3<Float>(sx * 0.55 * h, 0.8 * h, -0.15 * h)
                hint = SIMD3<Float>(sx, -0.3, 0.3)
            case .track:
                target = neck + SIMD3<Float>(sx * 0.35 * h, -0.55 * h, -0.65 * h)
                hint = SIMD3<Float>(sx, -0.5, 0.4)
            default:
                // The resting hands travel across with a side-leaning trunk, so the arms keep their shape.
                target = hj + SIMD3<Float>(sx * 0.35 * h + neck.x - hip.x, 0.15 * h, -0.45 * h)
                hint = SIMD3<Float>(sx, 0, 0.6)
            }
            if let fixed = left ? targets.left : targets.right { target = fixed }
            let arm = reach(from: shoulder, to: target, b.upperArm * h, b.forearm * h, hint: hint)
            sk.shoulders.append(shoulder); sk.elbows.append(arm.middle); sk.hands.append(arm.end)
            sk.hips.append(hj); sk.knees.append(k); sk.ankles.append(ankle); sk.toes.append(toe)
        }
        return sk
    }
}
