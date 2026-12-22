// Attachment points, delivery slots and mark placement, all resolved from the posed construction.

import Foundation
import FieldConstruction

struct FigureAnchors: Equatable, Sendable {
    var seat: SIMD3<Float>
    /// Centre of the bare head.
    var head: SIMD3<Float>
    /// Highest visible point of head, hair or headwear in this pose.
    var crown: SIMD3<Float>
    var gaze: SIMD3<Float>
    var face: SIMD3<Float>
    var torso: SIMD3<Float>
    var leftGrip: SIMD3<Float>
    var rightGrip: SIMD3<Float>
    /// Origin of the thought trail, immediately above the visible crown.
    var thought: SIMD3<Float>
    var leftFoot: SIMD3<Float>
    var rightFoot: SIMD3<Float>

    subscript(kind: FigureAnchorKind) -> SIMD3<Float> {
        switch kind {
        case .seat: seat
        case .head: head
        case .crown: crown
        case .gaze: gaze
        case .face: face
        case .torso: torso
        case .leftGrip: leftGrip
        case .rightGrip: rightGrip
        case .thought: thought
        case .leftFoot: leftFoot
        case .rightFoot: rightFoot
        }
    }
}

/// A placed item: a centre and a right-handed frame whose ax runs along the item.
struct Placement: Equatable, Sendable {
    var centre: SIMD3<Float>
    var ax: SIMD3<Float>
    var ay: SIMD3<Float>
    var az: SIMD3<Float>
}

enum FigureAnchoring {
    static let thoughtGap: Float = 0.05
    static let headwear: Set<String> = ["head", "hair", "hair-back", "hair-bun", "hair-side", "hair-top", "cap", "cap-band", "cap-brim",
                                        "hat", "hat-brim", "headband"]

    /// Highest point of a part along +y.
    static func top(_ p: FigurePart) -> Float {
        let ex: Float = p.ax.y * p.radii.x, ey: Float = p.ay.y * p.radii.y, ez: Float = p.az.y * p.radii.z
        switch p.shape {
        case .ellipsoid: return p.centre.y + (ex * ex + ey * ey + ez * ez).squareRoot()
        case .box: return p.centre.y + abs(ex) + abs(ey) + abs(ez)
        }
    }

    static func anchors(_ model: FigureModel, recipe: FigureRecipe, face: FaceSheet, skeleton s: FigureSkeleton) -> FigureAnchors {
        let b = recipe.build
        var crownY: Float = s.head.y + b.head / 2
        for p in model.parts where headwear.contains(p.name) { crownY = max(crownY, top(p)) }
        let crown = SIMD3<Float>(s.head.x, crownY, s.head.z)
        let pupils = model.parts.filter { $0.name == "pupil" }.map(\.centre)
        let gaze: SIMD3<Float> = pupils.count == 2 ? (pupils[0] + pupils[1]) / 2 : s.head
        let faceFront: SIMD3<Float> = FigureConstruction.facePoint(b, s, style: recipe.style, u: 0, v: 0, lift: 0)
        let chest = model.parts.first { $0.name == "chest" || $0.name == "band" }
        let torso: SIMD3<Float> = chest.map { $0.centre - $0.az * $0.radii.z } ?? (s.hip + s.neck) / 2
        let hands = model.parts.filter { $0.name == "hand" }.map(\.centre)
        let feet = model.parts.filter { $0.name == "foot" }.map { $0.centre - SIMD3<Float>(0, $0.radii.z, 0) }
        return FigureAnchors(seat: SIMD3<Float>(0, 0, 0), head: s.head, crown: crown, gaze: gaze, face: faceFront, torso: torso,
                             leftGrip: hands.first ?? s.hands[0], rightGrip: hands.last ?? s.hands[1],
                             thought: crown + SIMD3<Float>(0, thoughtGap, 0), leftFoot: feet.first ?? s.ankles[0], rightFoot: feet.last ?? s.ankles[1])
    }

    /// The sixteen recipient-relative resting places: lap and chest first, then shoulders, the head's
    /// top and sides, and last across the face, so the subject is briefly covered in close-up.
    static func slot(_ index: Int, recipe: FigureRecipe, skeleton s: FigureSkeleton) -> Placement {
        // Field's slots come from the library, each at its own angle (chapter 27).
        if recipe.style == .rounded { return FieldFigures.slot(index, build: recipe.build, skeleton: s) }
        let b = recipe.build
        let h: Float = b.head, w: Float = b.headWidth, d: Float = b.depth * b.head
        let hf = FigureConstruction.headFrame(s.nod)
        let across = SIMD3<Float>(1, 0, 0), up = SIMD3<Float>(0, 1, 0), back = SIMD3<Float>(0, 0, 1)
        let lap: SIMD3<Float> = (s.knees[0] + s.knees[1] + s.hips[0] + s.hips[1]) / 4 + up * (b.limb * h * 1.4)
        let chest: SIMD3<Float> = s.hip + (s.neck - s.hip) * 0.62 - back * (b.chest * h * 0.62)
        func onHead(_ x: Float, _ y: Float, _ z: Float) -> SIMD3<Float> { s.head + hf.x * x + hf.y * y + hf.z * z }
        let spots: [SIMD3<Float>] = [
            lap - across * (b.hips * w * 0.3), lap + across * (b.hips * w * 0.3), chest + up * (0.05 * h), lap - back * (b.thigh * h * 0.25),
            s.shoulders[0] + up * (b.limb * h * 1.2), s.shoulders[1] + up * (b.limb * h * 1.2),
            chest - across * (w * 0.32) + up * (0.25 * h), chest + across * (w * 0.32) + up * (0.25 * h),
            onHead(-w * 0.22, h * 0.56, 0), onHead(w * 0.22, h * 0.56, 0), onHead(-w * 0.62, h * 0.05, 0), onHead(w * 0.62, h * 0.05, 0),
            onHead(0, h * 0.12, -d * 0.62), onHead(0, -h * 0.2, -d * 0.6), onHead(0, h * 0.72, -d * 0.1), onHead(0, h * 0.62, d * 0.3),
        ]
        let i = max(0, min(spots.count - 1, index))
        let sideways: Bool = i == 10 || i == 11
        // The same turns as Field, so arrivals lie at varied angles in both packages (chapter 27).
        let turn: Float = fc_figure_slot_turn(Int32(i)) * .pi / 180
        let ax: SIMD3<Float> = sideways ? up : SIMD3<Float>(cos(turn), 0, sin(turn))
        let ay: SIMD3<Float> = sideways ? -across : up
        return Placement(centre: spots[i], ax: ax, ay: ay, az: FigureRig.cross(ax, ay))
    }

    /// The receiving hand's grip: the catch hand on the left, holding the item across the palm. A Field item rests on the
    /// palm's face turned forward and up, FC_GRIP_LIFT off it, so the hand never passes through it and the thumb stays
    /// beside it (chapter 23; fc_figure_grip).
    static func grip(_ model: FigureModel, skeleton s: FigureSkeleton, style: SkinStyle = .stacked) -> Placement {
        let hand = model.parts.first { $0.name == "hand" }
        var centre: SIMD3<Float> = hand.map { $0.point(SIMD3<Float>(0, 0.4 * $0.radii.y, 0)) } ?? s.hands[0]
        let f = FigureConstruction.along(s.elbows[0], s.hands[0])
        if style == .rounded, let hand {
            let d: SIMD3<Float> = FigureRig.dot(f.z, SIMD3<Float>(0, 0.6, -1)) >= 0 ? f.z : -f.z
            centre += d * (support(hand, d) + FC_GRIP_LIFT)
        }
        return Placement(centre: centre, ax: f.x, ay: f.y, az: f.z)
    }

    /// How far a part reaches from its centre along a unit direction.
    static func support(_ p: FigurePart, _ d: SIMD3<Float>) -> Float {
        let a: Float = p.radii.x * FigureRig.dot(p.ax, d), b: Float = p.radii.y * FigureRig.dot(p.ay, d)
        let c: Float = p.radii.z * FigureRig.dot(p.az, d)
        return p.shape == .box ? abs(a) + abs(b) + abs(c) : (a * a + b * b + c * c).squareRoot()
    }

    /// The phone visitor's phone on both palms (fc_figure_phone_hold): tilted toward the face by RideRig.phoneTilt, its
    /// back 6 mm behind its centre resting 3 mm into the higher palm inside the phone's 88 by 168 mm footprint, so the
    /// hands always hold it and neither comes through the screen (chapter 23, L07).
    static func phoneHold(_ model: FigureModel) -> Placement {
        let tilt: Float = RideRig.phoneTilt
        let back: Float = 0.006, into: Float = 0.003, hx: Float = 0.044, hy: Float = 0.084
        let x = SIMD3<Float>(1, 0, 0), y = SIMD3<Float>(0, cos(tilt), -sin(tilt)), z = SIMD3<Float>(0, sin(tilt), cos(tilt))
        let hands = model.parts.filter { $0.name == "hand" }
        guard let first = hands.first, let last = hands.last else { return Placement(centre: .zero, ax: x, ay: y, az: z) }
        let mid: SIMD3<Float> = (first.centre + last.centre) / 2
        func top(_ p: FigurePart) -> Float {
            var best: Float = -1e9, any: Float = -1e9
            for i in 0...12 {
                for j in 0..<24 {
                    let u: Float = Float.pi * Float(i) / 12, w: Float = 2 * Float.pi * Float(j) / 24
                    let local = SIMD3<Float>(sin(u) * cos(w) * p.radii.x, cos(u) * p.radii.y, sin(u) * sin(w) * p.radii.z)
                    let d: SIMD3<Float> = p.point(local) - mid
                    let height: Float = FigureRig.dot(d, z)
                    any = max(any, height)
                    if abs(FigureRig.dot(d, x)) <= hx && abs(FigureRig.dot(d, y)) <= hy { best = max(best, height) }
                }
            }
            return best > -1e8 ? best : any
        }
        let lift: Float = max(top(first), top(last)) + back - into
        return Placement(centre: mid + z * lift, ax: x, ay: y, az: z)
    }

    /// A mark on the receiving surface, lifted just above it, facing outward.
    static func mark(_ m: Mark, model: FigureModel, recipe: FigureRecipe, skeleton s: FigureSkeleton) -> Placement? {
        let b = recipe.build
        if m.region.onFace {
            let side: Float = m.region == .leftCheek ? -1 : 1
            let u: Float = side * (0.56 + 0.08 * m.u), v: Float = -0.22 + 0.12 * m.v
            let p: SIMD3<Float> = FigureConstruction.facePoint(b, s, style: recipe.style, u: u, v: v, lift: 0.003)
            let q: SIMD3<Float> = FigureConstruction.facePoint(b, s, style: recipe.style, u: u, v: v, lift: 0.02)
            return facing(p, normal: FigureRig.unit(q - p), angle: m.angle)
        }
        // Each region names a receiving part and the outward direction, in figure-local space, it faces.
        let name: String
        var index = 0
        var outward: SIMD3<Float>
        switch m.region {
        case .chestLeft: name = "chest"; outward = SIMD3<Float>(-0.38, 0.12, -1)
        case .chestRight: name = "chest"; outward = SIMD3<Float>(0.38, 0.12, -1)
        case .belly: name = "belly"; outward = SIMD3<Float>(0, -0.1, -1)
        case .leftShoulder: name = "upper-arm"; outward = SIMD3<Float>(-0.35, 1, -0.45)
        case .rightShoulder: name = "upper-arm"; outward = SIMD3<Float>(0.35, 1, -0.45); index = 1
        case .leftSleeve: name = "upper-arm"; outward = SIMD3<Float>(-1, 0.1, -0.6)
        case .rightSleeve: name = "upper-arm"; outward = SIMD3<Float>(1, 0.1, -0.6); index = 1
        case .lapLeft: name = "thigh"; outward = SIMD3<Float>(-0.1, 1, -0.3)
        case .lapRight: name = "thigh"; outward = SIMD3<Float>(0.1, 1, -0.3); index = 1
        case .leftCheek, .rightCheek: return nil
        }
        // Vary the spot within the region without turning it away from view.
        outward = FigureRig.unit(outward)
        let t0: SIMD3<Float> = FigureRig.unit(FigureRig.cross(SIMD3<Float>(0, 1, 0), outward) + SIMD3<Float>(0.0001, 0, 0))
        let t1: SIMD3<Float> = FigureRig.cross(outward, t0)
        let jitter: SIMD3<Float> = t0 * (0.22 * m.u) + t1 * (0.22 * m.v)
        let dir: SIMD3<Float> = FigureRig.unit(outward + jitter)
        var candidates = model.parts.filter { $0.name == name }
        if candidates.isEmpty { candidates = model.parts.filter { $0.name == "band" } }
        guard !candidates.isEmpty else { return nil }
        let part: FigurePart
        if name == "band" || candidates[0].name == "band" {
            // Stacked torsos: the upper band for the chest, the lower for the belly.
            part = m.region == .belly ? candidates[0] : candidates[candidates.count - 1]
        } else {
            part = candidates[min(index, candidates.count - 1)]
        }
        let hit = surface(part, toward: dir)
        return facing(hit.point + hit.normal * 0.004, normal: hit.normal, angle: m.angle)
    }

    /// The point on a part whose outward normal best matches a direction: exact for an ellipsoid,
    /// the most aligned face's centre region for a box.
    static func surface(_ part: FigurePart, toward dir: SIMD3<Float>) -> (point: SIMD3<Float>, normal: SIMD3<Float>) {
        let n = SIMD3<Float>(FigureRig.dot(dir, part.ax), FigureRig.dot(dir, part.ay), FigureRig.dot(dir, part.az))
        let r: SIMD3<Float> = part.radii
        switch part.shape {
        case .ellipsoid:
            let scaled = SIMD3<Float>(r.x * r.x * n.x, r.y * r.y * n.y, r.z * r.z * n.z)
            let k: Float = (r.x * r.x * n.x * n.x + r.y * r.y * n.y * n.y + r.z * r.z * n.z * n.z).squareRoot()
            let local: SIMD3<Float> = scaled / max(k, 1e-6)
            return (part.point(local), FigureRig.unit(dir))
        case .box:
            let a = SIMD3<Float>(abs(n.x), abs(n.y), abs(n.z))
            var local = SIMD3<Float>(n.x * r.x * 0.5, n.y * r.y * 0.5, n.z * r.z * 0.5)
            let normal: SIMD3<Float>
            if a.x >= a.y && a.x >= a.z {
                local.x = n.x < 0 ? -r.x : r.x
                normal = part.ax * (n.x < 0 ? -1 : 1)
            } else if a.y >= a.z {
                local.y = n.y < 0 ? -r.y : r.y
                normal = part.ay * (n.y < 0 ? -1 : 1)
            } else {
                local.z = n.z < 0 ? -r.z : r.z
                normal = part.az * (n.z < 0 ? -1 : 1)
            }
            return (part.point(local), normal)
        }
    }

    private static func facing(_ p: SIMD3<Float>, normal n: SIMD3<Float>, angle: Float) -> Placement {
        let ref: SIMD3<Float> = abs(n.y) < 0.9 ? SIMD3<Float>(0, 1, 0) : SIMD3<Float>(1, 0, 0)
        let t0: SIMD3<Float> = FigureRig.unit(FigureRig.cross(ref, n))
        let t1: SIMD3<Float> = FigureRig.cross(n, t0)
        let ax: SIMD3<Float> = t0 * cos(angle) + t1 * sin(angle)
        let ay: SIMD3<Float> = FigureRig.cross(n, ax)
        return Placement(centre: p, ax: ax, ay: ay, az: n)
    }
}
