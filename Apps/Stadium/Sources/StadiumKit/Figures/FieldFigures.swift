// Field (rounded) people from the FieldConstruction library (Revision 3, DD-R3-1). The rig, the parts, the mouths and
// the resting slots come from the same C the review renderer draws, so a reviewed figure is the figure the app shows.
// Shapes (stacked) keeps the Swift construction in FigureRig and FigureConstruction. Anchors, the grip and mark placement
// stay in Swift: they read the parts, whichever style built them.

import Foundation
import FieldConstruction

enum FieldFigures {
    // MARK: Conversions

    static func vector(_ t: (Float, Float, Float)) -> SIMD3<Float> { SIMD3<Float>(t.0, t.1, t.2) }
    static func tuple(_ v: SIMD3<Float>) -> (Float, Float, Float) { (v.x, v.y, v.z) }

    static func raw(_ b: FigureBuild) -> fc_figure_build {
        fc_figure_build(head: b.head, width: b.width, depth: b.depth, neck: b.neck, torso: b.torso, thigh: b.thigh, shin: b.shin, foot: b.foot,
                        upperArm: b.upperArm, forearm: b.forearm, shoulders: b.shoulders, hips: b.hips, chest: b.chest, limb: b.limb,
                        lean: b.lean)
    }

    static func raw(_ t: HandTargets) -> fc_hand_targets {
        var out = fc_hand_targets()
        if let left = t.left {
            out.set.0 = 1
            out.at.0 = tuple(left)
        }
        if let right = t.right {
            out.set.1 = 1
            out.at.1 = tuple(right)
        }
        return out
    }

    static func raw(_ s: FigureSkeleton) -> fc_skeleton {
        var out = fc_skeleton()
        out.hip = tuple(s.hip)
        out.neck = tuple(s.neck)
        out.head = tuple(s.head)
        out.nod = s.nod
        out.shoulders = (tuple(s.shoulders[0]), tuple(s.shoulders[1]))
        out.elbows = (tuple(s.elbows[0]), tuple(s.elbows[1]))
        out.hands = (tuple(s.hands[0]), tuple(s.hands[1]))
        out.hips = (tuple(s.hips[0]), tuple(s.hips[1]))
        out.knees = (tuple(s.knees[0]), tuple(s.knees[1]))
        out.ankles = (tuple(s.ankles[0]), tuple(s.ankles[1]))
        out.toes = (tuple(s.toes[0]), tuple(s.toes[1]))
        out.seatHeight = s.seatHeight
        out.planted = s.planted ? 1 : 0
        return out
    }

    static func skeleton(_ s: fc_skeleton) -> FigureSkeleton {
        FigureSkeleton(hip: vector(s.hip), neck: vector(s.neck), head: vector(s.head), nod: s.nod,
                       shoulders: [vector(s.shoulders.0), vector(s.shoulders.1)], elbows: [vector(s.elbows.0), vector(s.elbows.1)],
                       hands: [vector(s.hands.0), vector(s.hands.1)], hips: [vector(s.hips.0), vector(s.hips.1)],
                       knees: [vector(s.knees.0), vector(s.knees.1)], ankles: [vector(s.ankles.0), vector(s.ankles.1)],
                       toes: [vector(s.toes.0), vector(s.toes.1)], seatHeight: s.seatHeight, planted: s.planted != 0)
    }

    static func raw(_ p: Placement) -> fc_placement {
        fc_placement(centre: tuple(p.centre), ax: tuple(p.ax), ay: tuple(p.ay), az: tuple(p.az))
    }

    static func placement(_ p: fc_placement) -> Placement {
        Placement(centre: vector(p.centre), ax: vector(p.ax), ay: vector(p.ay), az: vector(p.az))
    }

    /// The library's enums follow the Swift declaration order.
    static func index<T: CaseIterable & Equatable>(_ value: T) -> Int32 {
        Int32(Array(T.allCases).firstIndex(of: value) ?? 0)
    }

    // MARK: Rig

    static func seatHeight(_ b: FigureBuild, headHeight: Float) -> Float {
        var build = raw(b)
        return fc_figure_seat_height(&build, headHeight)
    }

    static func seated(_ b: FigureBuild, pose: FigurePoseKind, headHeight: Float, seat: Float?, targets: HandTargets) -> FigureSkeleton {
        var build = raw(b)
        var hands = raw(targets)
        var out = fc_skeleton()
        if let seat {
            var fixed = seat
            fc_figure_seated(&build, index(pose), headHeight, &fixed, &hands, &out)
        } else {
            fc_figure_seated(&build, index(pose), headHeight, nil, &hands, &out)
        }
        return skeleton(out)
    }

    static func standing(_ b: FigureBuild, pose: FigurePoseKind, crouch: Float, targets: HandTargets, side: Float = 0) -> FigureSkeleton {
        var build = raw(b)
        var hands = raw(targets)
        var out = fc_skeleton()
        fc_figure_standing_leaning(&build, index(pose), crouch, side, &hands, &out)
        return skeleton(out)
    }

    static func supportFeet(_ s: FigureSkeleton, build b: FigureBuild) -> FigureSkeleton {
        var build = raw(b)
        var posed = raw(s)
        fc_figure_support_feet(&build, SupportArt.wheelchairSeat, &posed)
        return skeleton(posed)
    }

    // MARK: Construction

    /// The posed Field figure: parts in the Swift construction's order and names, and its registered mouth.
    static func model(_ recipe: FigureRecipe, face: FaceSheet, skeleton s: FigureSkeleton, signal: FaceSignal, gaze: SIMD2<Float>) -> FigureModel {
        var build = raw(recipe.build)
        let l = recipe.look
        var look = fc_figure_look(hair: index(l.hairStyle), sleeves: index(l.sleeves), legwear: index(l.legwear), accessory: index(l.accessory),
                                  pattern: index(l.pattern))
        var sheet = fc_face_sheet(pupil: face.pupil, eyeSpacing: face.eyeSpacing, eyeHeight: face.eyeHeight, mouthHeight: face.mouthHeight)
        var posed = raw(s)
        let count = Int(fc_figure_parts(&build, &look, &sheet, &posed, gaze.x, gaze.y, nil, 0))
        var buffer = [fc_part](repeating: fc_part(), count: max(count, 1))
        let written = buffer.withUnsafeMutableBufferPointer { fc_figure_parts(&build, &look, &sheet, &posed, gaze.x, gaze.y, $0.baseAddress, Int32(count)) }
        let sole = Self.sole(l.shoes)
        func paint(_ slot: Int32) -> Paint {
            switch slot {
            case 0: return l.skin
            case 1: return l.shirt
            case 2: return l.lower
            case 3: return l.shoes
            case 4: return l.hair
            case 5: return l.accent
            case 7: return face.open
            case 8: return face.tongue
            case 9: return sole
            default: return face.ink
            }
        }
        let parts: [FigurePart] = buffer.prefix(min(count, Int(written))).map { p in
            FigurePart(name: FieldGeometry.partName(p), shape: p.shape == 1 ? .box : .ellipsoid, centre: vector(p.centre), ax: vector(p.ax),
                       ay: vector(p.ay), az: vector(p.az), radii: vector(p.radii), paint: paint(p.slot))
        }
        var rawStrips = [fc_face_strip](repeating: fc_face_strip(), count: 2)
        let mouths = Int(rawStrips.withUnsafeMutableBufferPointer { fc_figure_mouth(&build, &sheet, &posed, index(signal), $0.baseAddress, 2) })
        var mouthStrips: [FaceStrip] = []
        for strip in rawStrips.prefix(max(0, min(2, mouths))) {
            var upper = strip.upper, lower = strip.lower
            let top: [SIMD3<Float>] = withUnsafeBytes(of: &upper) { bytes in
                let f = bytes.bindMemory(to: Float.self)
                return (0..<Int(strip.upperCount)).map { SIMD3<Float>(f[$0 * 3], f[$0 * 3 + 1], f[$0 * 3 + 2]) }
            }
            let bottom: [SIMD3<Float>] = withUnsafeBytes(of: &lower) { bytes in
                let f = bytes.bindMemory(to: Float.self)
                return (0..<Int(strip.lowerCount)).map { SIMD3<Float>(f[$0 * 3], f[$0 * 3 + 1], f[$0 * 3 + 2]) }
            }
            var name = strip.name
            let label: String = withUnsafeBytes(of: &name) { bytes in String(decoding: bytes.prefix(while: { $0 != 0 }), as: UTF8.self) }
            mouthStrips.append(FaceStrip(name: label, upper: top, lower: bottom, paint: paint(strip.paint)))
        }
        return FigureModel(parts: parts, face: mouthStrips)
    }

    /// The face-space shift that centres a signal's visible mouth on the mouth point (chapter 22).
    static func mouthShift(_ signal: FaceSignal) -> Float { fc_figure_mouth_shift(index(signal)) }

    /// The sole under a shoe of this colour: light under a dark shoe, dark under a light one (chapter 23).
    static func sole(_ shoes: Paint) -> Paint {
        let upper: [Float] = [Float(shoes.r), Float(shoes.g), Float(shoes.b)]
        var rgb: [Float] = [0, 0, 0]
        upper.withUnsafeBufferPointer { u in
            rgb.withUnsafeMutableBufferPointer { fc_figure_sole_colour(u.baseAddress, $0.baseAddress) }
        }
        return Paint(Double(rgb[0]), Double(rgb[1]), Double(rgb[2]))
    }

    /// Whether a Field part is fine detail, shown only while its person is in the fine distance band (chapter 19).
    static func isFine(_ name: String) -> Bool { fc_figure_fine_part(name) != 0 }

    // MARK: Deliveries

    /// One of the sixteen resting places, each at its own angle (chapter 27).
    static func slot(_ index: Int, build b: FigureBuild, skeleton s: FigureSkeleton) -> Placement {
        var build = raw(b)
        var posed = raw(s)
        var out = fc_placement()
        fc_figure_slot(Int32(index), &build, &posed, &out)
        return placement(out)
    }

    /// The resting frame end for end as a piece arrives from `from`, decided once from fixed endpoints (chapter 27).
    static func rest(from: SIMD3<Float>, resting: Placement, wave: Int, position: Int) -> Placement {
        let start: [Float] = [from.x, from.y, from.z]
        var place = raw(resting), out = fc_placement()
        fc_delivery_rest(start, &place, Int32(wave), Int32(position), &out)
        return placement(out)
    }

    /// Over the last quarter of a flight, turn a piece from its path frame into its resting frame (from `rest`).
    static func settle(_ flight: Placement, toward rest: Placement, k: Float) -> Placement {
        var a = raw(flight), b = raw(rest), out = fc_placement()
        fc_delivery_settle(&a, &b, k, &out)
        return placement(out)
    }
}
