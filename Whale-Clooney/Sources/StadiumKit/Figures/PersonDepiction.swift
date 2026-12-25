// One logical person depicted the same way in the stands, on the field and in a close-up: the variant,
// pose, expression, marks and held items come from the person's identity and the current tick.

import Foundation
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame

/// A figure-local frame placed in the scene: x the person's right, y up, z backward.
struct PersonFrame: Equatable, Sendable {
    var origin: SIMD3<Float>
    var right: SIMD3<Float>
    var up: SIMD3<Float>
    var back: SIMD3<Float>

    func world(_ p: SIMD3<Float>) -> SIMD3<Float> { origin + right * p.x + up * p.y + back * p.z }
    func direction(_ v: SIMD3<Float>) -> SIMD3<Float> { right * v.x + up * v.y + back * v.z }

    func local(_ p: SIMD3<Float>) -> SIMD3<Float> {
        let d: SIMD3<Float> = p - origin
        return SIMD3<Float>(FigureRig.dot(d, right), FigureRig.dot(d, up), FigureRig.dot(d, back))
    }

    /// Seat a person facing the field so the bare head centre lands on the logical head target.
    static func seated(_ f: Figure, build: FigureBuild, headHeight: Float, yaw: Float = 0, style: SkinStyle = .stacked) -> PersonFrame {
        var forward: SIMD3<Float> = RideRig.facing(f)
        if yaw != 0 { forward = RideRig.turn(forward, about: SIMD3<Float>(0, 1, 0), by: yaw) }
        let up = SIMD3<Float>(0, 1, 0)
        let right: SIMD3<Float> = FigureRig.cross(forward, up)
        let back: SIMD3<Float> = -forward
        let rest = FigureRig.seated(build, pose: .seated, headHeight: headHeight, style: style)
        let head: SIMD3<Float> = SceneMapping.scene(f.head)
        let origin: SIMD3<Float> = head - right * rest.head.x - up * rest.head.y - back * rest.head.z
        return PersonFrame(origin: origin, right: right, up: up, back: back)
    }
}

/// Mobility support is an accommodation independent of age and appearance.
enum Accommodation: String, Equatable, Hashable, Sendable {
    case seat, wheelchair
}

struct PersonState: Equatable, Hashable, Sendable {
    var pose: FigurePoseKind
    var signal: FaceSignal
    /// Pupil offset in face space, -1...1 on each axis.
    var gaze: SIMD2<Float>
}

enum CrowdPerformance {
    /// One resolved activity per person and tick (chapter 22): the authoritative crowd state and its reaction timer
    /// first, then the action and signal it implies. Every view, the stands, the board and the miniature, reads this.
    ///
    /// | Activity | Signal | Action |
    /// | --- | --- | --- |
    /// | At rest | happy | sitting facing the field (companions keep their own turn toward the group) |
    /// | Reel spinning | pensive | head and torso still |
    /// | Food requested | whistling | the available arm reaches |
    /// | Other reveal | alarmed | body still, arm down |
    /// | Reading a phone | pensive | gaze to the live screen; an active catch comes first |
    /// | Catching | happy | hand free for receipt, even for an early or unintended delivery |
    /// | Struck | exasperated | the supported protective reaction |
    ///
    /// Tongue out stays for expression review only: nothing here triggers it. The verdict on a decision belongs to the
    /// board, so a catch that answers a failed decision is still the catch expression.
    static func state(of i: Int, snapshot s: StadiumSnapshot, presenter: StadiumPresenter?, seed: Int64) -> PersonState {
        guard i >= 0, i < s.crowd.states.count else { return PersonState(pose: .seated, signal: .happy, gaze: .zero) }
        let crowd = s.crowd.states[i]
        if crowd == .catching { return PersonState(pose: .receiving, signal: .happy, gaze: SIMD2<Float>(0, 0.4)) }
        if RideRig.onHisPhone(s, figure: i) { return PersonState(pose: .phone, signal: .pensive, gaze: SIMD2<Float>(0, -1)) }
        switch crowd {
        case .struck:
            return PersonState(pose: .struck, signal: .exasperated, gaze: .zero)
        case .wantingHotDog:
            return PersonState(pose: .request, signal: .whistling, gaze: .zero)
        case .thinking:
            return PersonState(pose: .seated, signal: .pensive, gaze: SIMD2<Float>(0, 0.3))
        case .watching:
            return PersonState(pose: .seated, signal: .alarmed, gaze: SIMD2<Float>(0, 0.3))
        case .seated, .catching:
            return PersonState(pose: .seated, signal: .happy, gaze: .zero)
        }
    }
}

/// A person's resolved depiction at one tick, in figure-local coordinates.
struct PersonDepiction: Equatable, Sendable {
    var variant: PersonVariant
    var accommodation: Accommodation
    var state: PersonState
    var skeleton: FigureSkeleton
    var model: FigureModel
    var anchors: FigureAnchors

    /// Build a seated depiction; hand targets are local and override the pose's own reach.
    static func seated(_ v: PersonVariant, accommodation: Accommodation, state: PersonState, headHeight: Float,
                       targets: HandTargets = HandTargets()) -> PersonDepiction {
        let b = v.figure.build
        let style = v.figure.style
        var sk = FigureRig.seated(b, pose: state.pose, headHeight: headHeight, targets: targets, style: style)
        if accommodation == .wheelchair { sk = style == .rounded ? FieldFigures.supportFeet(sk, build: b) : supportFeet(sk, build: b) }
        let model = FigureConstruction.build(v.figure, face: v.face, skeleton: sk, signal: state.signal, gaze: state.gaze)
        let anchors = FigureAnchoring.anchors(model, recipe: v.figure, face: v.face, skeleton: sk)
        return PersonDepiction(variant: v, accommodation: accommodation, state: state, skeleton: sk, model: model, anchors: anchors)
    }

    /// Wheelchair users rest their feet on the footplate, whatever their stature: shins hang nearly
    /// upright, swinging forward only as far as keeps the footplate clear of the chair's own deck.
    static func supportFeet(_ s: FigureSkeleton, build b: FigureBuild) -> FigureSkeleton {
        var out = s
        let h: Float = b.head
        let ground: Float = max(-s.seatHeight, -SupportArt.wheelchairSeat)
        let lowestAnkle: Float = ground + 0.05 + b.foot * h
        for side in 0..<2 {
            let knee: SIMD3<Float> = s.knees[side]
            let shin: Float = b.shin * h
            let drop: Float = min(shin * 0.94, max(shin * 0.05, knee.y - lowestAnkle))
            let forward: Float = (max(0, shin * shin - drop * drop)).squareRoot()
            let ankle: SIMD3<Float> = knee + SIMD3<Float>(0, -drop, -forward)
            out.ankles[side] = ankle
            out.toes[side] = ankle + SIMD3<Float>(0, -b.foot * h * 0.6, -0.62 * h)
        }
        out.planted = true
        return out
    }

    /// The footplate height under a wheelchair user's soles, in figure-local y.
    var footplate: Float {
        let soles: Float = min(skeleton.toes[0].y, skeleton.toes[1].y)
        return soles - variant.figure.build.foot * variant.figure.build.head * 0.4
    }
}
