// The support under a seated person, in figure-local coordinates: the seat surface is y = 0 and the
// row floor is y = -seatHeight. A chair is fitted to the occupant; a wheelchair keeps a standard seat
// height and stands on a level deck in its bay, so its wheels always touch a surface.

import Foundation

struct SupportLook: Equatable, Sendable {
    var style: SkinStyle
    var frame: Paint
    var cushion: Paint
    var tyre: Paint

    static let field = SupportLook(style: .rounded, frame: Paint(0.32, 0.36, 0.42), cushion: Paint(0.2, 0.42, 0.62), tyre: Paint(0.1, 0.1, 0.11))
}

enum SupportArt {
    /// Seat surface of a wheelchair above the surface its wheels stand on.
    static let wheelchairSeat: Float = 0.48
    static let wheelRadius: Float = 0.3

    static func parts(_ d: PersonDepiction, look: SupportLook) -> [FigurePart] {
        switch d.accommodation {
        case .seat: chair(d, look: look)
        case .wheelchair: wheelchair(d, look: look)
        }
    }

    private static func block(_ name: String, _ centre: SIMD3<Float>, _ radii: SIMD3<Float>, _ paint: Paint,
                              _ shape: FigurePart.Shape = .box) -> FigurePart {
        FigurePart(name: name, shape: shape, centre: centre, ax: SIMD3<Float>(1, 0, 0), ay: SIMD3<Float>(0, 1, 0),
                   az: SIMD3<Float>(0, 0, 1), radii: radii, paint: paint)
    }

    /// A pan under the pelvis and thighs, a back behind the trunk and a pedestal to the floor.
    static func chair(_ d: PersonDepiction, look: SupportLook) -> [FigurePart] {
        let s = d.skeleton
        let b = d.variant.figure.build
        let h: Float = b.head
        let floor: Float = -s.seatHeight
        let half: Float = max(0.2, b.hips * b.headWidth / 2 + b.limb * h * 2.2)
        let thigh: Float = b.thigh * h
        let rounded = look.style == .rounded
        let soft: FigurePart.Shape = rounded ? .ellipsoid : .box
        var parts: [FigurePart] = [
            block("seat-pan", SIMD3<Float>(0, -0.03, -thigh * 0.3 + 0.06), SIMD3<Float>(half, 0.03, thigh * 0.48 + 0.06), look.cushion, soft),
            block("seat-back", SIMD3<Float>(0, 0.24, 0.2 + b.chest * h * 0.3), SIMD3<Float>(half, 0.22, 0.025), look.cushion, soft),
        ]
        let stem: Float = max(0.02, (-0.06 - floor) / 2)
        if rounded {
            parts.append(block("seat-pedestal", SIMD3<Float>(0, floor + stem, 0.02), SIMD3<Float>(0.06, stem, 0.06), look.frame, .ellipsoid))
            parts.append(block("seat-foot", SIMD3<Float>(0, floor + 0.015, 0.02), SIMD3<Float>(0.2, 0.015, 0.2), look.frame, .ellipsoid))
        } else {
            for sx in [Float(-1), Float(1)] {
                parts.append(block("seat-side", SIMD3<Float>(sx * (half - 0.02), floor + stem, -thigh * 0.2 + 0.08),
                                   SIMD3<Float>(0.02, stem, thigh * 0.4), look.frame))
            }
        }
        return parts
    }

    /// The Field r2 chair for close-ups, matching the seating mesh: a dished pan at the standard 0.50 m, a back
    /// with an opening above the pan, side brackets, and a fitted booster with a foot step for a higher contact.
    static func constructedChair(_ d: PersonDepiction, look: SupportLook) -> [FigurePart] {
        let floor: Float = -d.skeleton.seatHeight
        let standard: Float = 0.5
        let panTop: Float = min(0, floor + standard)
        var parts: [FigurePart] = [
            block("seat-pan", SIMD3<Float>(0, panTop - 0.025, -0.04), SIMD3<Float>(0.275, 0.025, 0.22), look.cushion, .ellipsoid),
            block("seat-back", SIMD3<Float>(0, panTop + 0.31, 0.26), SIMD3<Float>(0.265, 0.2, 0.02), look.cushion, .ellipsoid),
        ]
        let bracketHalf: Float = (panTop + 0.2 - floor) / 2
        for sx in [Float(-1), Float(1)] {
            parts.append(block("seat-bracket", SIMD3<Float>(sx * 0.31, floor + bracketHalf, 0.02), SIMD3<Float>(0.014, bracketHalf, 0.2), look.frame))
        }
        if panTop < -0.02 {
            let lift: Float = -panTop
            parts.append(block("seat-booster", SIMD3<Float>(0, panTop + lift / 2, -0.02), SIMD3<Float>(0.18, lift / 2, 0.19), look.cushion))
            if d.skeleton.seatHeight > 0.56 {
                let step: Float = d.skeleton.seatHeight - 0.46
                parts.append(block("seat-step", SIMD3<Float>(0, floor + step / 2, -0.42), SIMD3<Float>(0.19, step / 2, 0.13), look.frame))
            }
        }
        return parts
    }

    /// Seat, back, two large wheels with hand rims, front casters, frame tubes and the footplate that
    /// carries the occupant's feet, on a deck that lifts the chair so the occupant's head stays on target.
    static func wheelchair(_ d: PersonDepiction, look: SupportLook) -> [FigurePart] {
        let s = d.skeleton
        let floor: Float = -s.seatHeight
        let ground: Float = min(-wheelchairSeat, -0.2)
        let deckTop: Float = max(floor, ground)
        let r: Float = wheelRadius
        let soft: FigurePart.Shape = look.style == .rounded ? .ellipsoid : .box
        var parts: [FigurePart] = []
        if deckTop > floor + 0.005 {
            let half: Float = (deckTop - floor) / 2
            parts.append(block("deck", SIMD3<Float>(0, floor + half, -0.05), SIMD3<Float>(0.55, half, 0.62), look.frame))
        }
        parts.append(block("wheelchair-seat", SIMD3<Float>(0, -0.03, -0.02), SIMD3<Float>(0.23, 0.03, 0.22), look.cushion, soft))
        parts.append(block("wheelchair-back", SIMD3<Float>(0, 0.22, 0.24), SIMD3<Float>(0.23, 0.2, 0.025), look.cushion, soft))
        let axle = SIMD3<Float>(0, deckTop + r, 0.12)
        for sx in [Float(-1), Float(1)] {
            let x: Float = sx * 0.3
            parts.append(FigurePart(name: "wheel", shape: .ellipsoid, centre: SIMD3<Float>(x, axle.y, axle.z), ax: SIMD3<Float>(1, 0, 0),
                                    ay: SIMD3<Float>(0, 1, 0), az: SIMD3<Float>(0, 0, 1), radii: SIMD3<Float>(0.018, r, r), paint: look.tyre))
            parts.append(FigurePart(name: "hand-rim", shape: .ellipsoid, centre: SIMD3<Float>(x + sx * 0.03, axle.y, axle.z),
                                    ax: SIMD3<Float>(1, 0, 0), ay: SIMD3<Float>(0, 1, 0), az: SIMD3<Float>(0, 0, 1),
                                    radii: SIMD3<Float>(0.008, r * 0.86, r * 0.86), paint: look.frame))
            parts.append(block("caster", SIMD3<Float>(sx * 0.2, deckTop + 0.05, -0.32), SIMD3<Float>(0.02, 0.05, 0.05), look.tyre, .ellipsoid))
            parts.append(FigureConstruction.segment("frame", SIMD3<Float>(sx * 0.22, -0.05, -0.2), SIMD3<Float>(sx * 0.2, deckTop + 0.1, -0.32),
                                                    radius: 0.014, depth: 0.014, overlap: 0, paint: look.frame, shape: .box))
            parts.append(FigureConstruction.segment("frame", SIMD3<Float>(sx * 0.22, 0.4, 0.26), SIMD3<Float>(sx * 0.22, -0.05, 0.2),
                                                    radius: 0.014, depth: 0.014, overlap: 0, paint: look.frame, shape: .box))
            let toe: SIMD3<Float> = s.toes[sx < 0 ? 0 : 1]
            parts.append(FigureConstruction.segment("frame", SIMD3<Float>(sx * 0.2, -0.05, -0.2), SIMD3<Float>(sx * 0.16, d.footplate, toe.z + 0.1),
                                                    radius: 0.012, depth: 0.012, overlap: 0, paint: look.frame, shape: .box))
        }
        let toeZ: Float = (s.toes[0].z + s.toes[1].z) / 2
        parts.append(block("footplate", SIMD3<Float>(0, d.footplate - 0.01, toeZ + 0.06), SIMD3<Float>(0.18, 0.01, 0.12), look.frame))
        return parts
    }

    /// The lowest point of each wheel and caster, for contact checks.
    static func contacts(_ parts: [FigurePart]) -> [Float] {
        parts.filter { $0.name == "wheel" || $0.name == "caster" }.map { $0.centre.y - $0.radii.y }
    }
}
