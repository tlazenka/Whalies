// Visible construction of a person from a skeleton: rounded volumes with clothing panels (Field) or
// stacked solids with hinged limbs and patterned bands (Shapes). Both share anchors, faces and slots.

import Foundation

/// One solid in figure-local coordinates: an ellipsoid or a box on a right-handed orthonormal frame.
struct FigurePart: Equatable, Sendable {
    enum Shape: Equatable, Sendable { case ellipsoid, box }

    var name: String
    var shape: Shape
    var centre: SIMD3<Float>
    var ax: SIMD3<Float>
    var ay: SIMD3<Float>
    var az: SIMD3<Float>
    /// Semi-axes of an ellipsoid, or half extents of a box, along ax, ay and az.
    var radii: SIMD3<Float>
    var paint: Paint

    func point(_ local: SIMD3<Float>) -> SIMD3<Float> { centre + ax * local.x + ay * local.y + az * local.z }
}

/// A flat face mark on the head as a triangle strip between two rows of points.
struct FaceStrip: Equatable, Sendable {
    var name: String
    var upper: [SIMD3<Float>]
    var lower: [SIMD3<Float>]
    var paint: Paint

    /// The closed outline, for projected drawing.
    var outline: [SIMD3<Float>] { upper + lower.reversed() }
}

struct FigureModel: Equatable, Sendable {
    var parts: [FigurePart]
    var face: [FaceStrip]
}

/// A mouth in face space: x across the face from -1 to 1, y from chin (-1) to crown (1).
struct MouthShape: Equatable, Sendable {
    var upper: [SIMD2<Float>]
    var lower: [SIMD2<Float>]
    var fill: Fill

    enum Fill: Equatable, Sendable { case ink, open, tongue }
}

enum FaceArt {
    /// Six distinct mouth signals per style. Whistling is small and fully black; alarmed is open and pale-lined.
    static func mouths(_ signal: FaceSignal, style: SkinStyle) -> [MouthShape] {
        typealias P = SIMD2<Float>
        switch (style, signal) {
        case (.rounded, .pensive):
            return [MouthShape(upper: [P(-0.22, -0.42), P(0, -0.43), P(0.22, -0.42)], lower: [P(-0.22, -0.48), P(0, -0.49), P(0.22, -0.48)], fill: .ink)]
        case (.rounded, .happy):
            return [MouthShape(upper: [P(-0.32, -0.34), P(-0.16, -0.46), P(0, -0.49), P(0.16, -0.46), P(0.32, -0.34)],
                               lower: [P(-0.3, -0.39), P(-0.16, -0.55), P(0, -0.59), P(0.16, -0.55), P(0.3, -0.39)], fill: .ink)]
        case (.rounded, .alarmed):
            return [MouthShape(upper: [P(-0.15, -0.44), P(-0.1, -0.36), P(0, -0.33), P(0.1, -0.36), P(0.15, -0.44)],
                               lower: [P(-0.15, -0.5), P(-0.1, -0.58), P(0, -0.62), P(0.1, -0.58), P(0.15, -0.5)], fill: .open)]
        case (.rounded, .whistling):
            return [MouthShape(upper: [P(-0.075, -0.46), P(-0.05, -0.41), P(0, -0.39), P(0.05, -0.41), P(0.075, -0.46)],
                               lower: [P(-0.075, -0.46), P(-0.05, -0.51), P(0, -0.53), P(0.05, -0.51), P(0.075, -0.46)], fill: .ink)]
        case (.rounded, .tongueOut):
            return [MouthShape(upper: [P(-0.24, -0.4), P(0, -0.41), P(0.24, -0.4)], lower: [P(-0.24, -0.46), P(0, -0.47), P(0.24, -0.46)], fill: .ink),
                    MouthShape(upper: [P(0.02, -0.46), P(0.09, -0.46), P(0.17, -0.46)], lower: [P(0.03, -0.56), P(0.1, -0.63), P(0.16, -0.56)], fill: .tongue)]
        case (.rounded, .exasperated):
            return [MouthShape(upper: [P(-0.27, -0.5), P(-0.14, -0.42), P(0, -0.39), P(0.14, -0.42), P(0.27, -0.5)],
                               lower: [P(-0.27, -0.56), P(-0.14, -0.48), P(0, -0.45), P(0.14, -0.48), P(0.27, -0.56)], fill: .ink)]
        case (.stacked, .pensive):
            return [MouthShape(upper: [P(-0.26, -0.42), P(0.26, -0.42)], lower: [P(-0.26, -0.48), P(0.26, -0.48)], fill: .ink)]
        case (.stacked, .happy):
            return [MouthShape(upper: [P(-0.32, -0.34), P(0, -0.5), P(0.32, -0.34)], lower: [P(-0.32, -0.42), P(0, -0.6), P(0.32, -0.42)], fill: .ink)]
        case (.stacked, .alarmed):
            return [MouthShape(upper: [P(-0.16, -0.34), P(0.16, -0.34)], lower: [P(-0.16, -0.6), P(0.16, -0.6)], fill: .open)]
        case (.stacked, .whistling):
            return [MouthShape(upper: [P(-0.07, -0.46), P(0, -0.39), P(0.07, -0.46)], lower: [P(-0.07, -0.46), P(0, -0.53), P(0.07, -0.46)], fill: .ink)]
        case (.stacked, .tongueOut):
            return [MouthShape(upper: [P(-0.26, -0.4), P(0.26, -0.4)], lower: [P(-0.26, -0.46), P(0.26, -0.46)], fill: .ink),
                    MouthShape(upper: [P(0.02, -0.46), P(0.18, -0.46)], lower: [P(0.02, -0.6), P(0.18, -0.6)], fill: .tongue)]
        case (.stacked, .exasperated):
            return [MouthShape(upper: [P(-0.3, -0.5), P(-0.1, -0.4), P(0.1, -0.5), P(0.3, -0.4)],
                               lower: [P(-0.3, -0.57), P(-0.1, -0.47), P(0.1, -0.57), P(0.3, -0.47)], fill: .ink)]
        }
    }
}

enum FigureConstruction {
    /// The head frame: ay tips forward with the nod, az points backward, so the face looks along -az.
    static func headFrame(_ nod: Float) -> (x: SIMD3<Float>, y: SIMD3<Float>, z: SIMD3<Float>) {
        (SIMD3<Float>(1, 0, 0), SIMD3<Float>(0, cos(nod), -sin(nod)), SIMD3<Float>(0, sin(nod), cos(nod)))
    }

    /// A frame whose ay runs from a to b and whose ax stays near the person's right.
    static func along(_ a: SIMD3<Float>, _ b: SIMD3<Float>) -> (x: SIMD3<Float>, y: SIMD3<Float>, z: SIMD3<Float>) {
        let y: SIMD3<Float> = FigureRig.unit(b - a)
        let ref: SIMD3<Float> = abs(y.x) < 0.9 ? SIMD3<Float>(1, 0, 0) : SIMD3<Float>(0, 0, 1)
        let x: SIMD3<Float> = FigureRig.unit(ref - y * FigureRig.dot(ref, y))
        return (x, y, FigureRig.cross(x, y))
    }

    static func segment(_ name: String, _ a: SIMD3<Float>, _ b: SIMD3<Float>, radius r: Float, depth d: Float, overlap: Float, paint: Paint,
                        shape: FigurePart.Shape) -> FigurePart {
        let f = along(a, b)
        let half: Float = FigureRig.length(b - a) / 2 + min(r, d) * overlap
        return FigurePart(name: name, shape: shape, centre: (a + b) / 2, ax: f.x, ay: f.y, az: f.z, radii: SIMD3<Float>(r, half, d), paint: paint)
    }

    /// A point on the face, from face space; the lift raises marks just above the skin.
    static func facePoint(_ b: FigureBuild, _ s: FigureSkeleton, style: SkinStyle, u: Float, v: Float, lift: Float) -> SIMD3<Float> {
        let f = headFrame(s.nod)
        let w: Float = b.headWidth / 2, h: Float = b.head / 2, d: Float = b.depth * b.head / 2
        let depth: Float
        switch style {
        case .rounded: depth = d * (max(0, 1 - u * u - v * v)).squareRoot()
        case .stacked: depth = d
        }
        return s.head + f.x * (u * w) + f.y * (v * h) - f.z * (depth + lift)
    }

    static func build(_ recipe: FigureRecipe, face: FaceSheet, skeleton s: FigureSkeleton, signal: FaceSignal,
                      gaze: SIMD2<Float> = .zero) -> FigureModel {
        // Field people are built by the library (DD-R3-1); this construction remains for Shapes.
        if recipe.style == .rounded { return FieldFigures.model(recipe, face: face, skeleton: s, signal: signal, gaze: gaze) }
        return swiftModel(recipe, face: face, skeleton: s, signal: signal, gaze: gaze)
    }

    /// The Swift construction: Shapes' people, and for Field the Revision 2 reading that the library's untouched parts and
    /// part counts are tested against (Revision 3 milestone 2 refits the rest around the moving body).
    static func swiftModel(_ recipe: FigureRecipe, face: FaceSheet, skeleton s: FigureSkeleton, signal: FaceSignal,
                           gaze: SIMD2<Float> = .zero) -> FigureModel {
        var parts: [FigurePart] = []
        let b = recipe.build, look = recipe.look, style = recipe.style
        let h: Float = b.head, w: Float = b.headWidth, d: Float = b.depth * b.head
        let shape: FigurePart.Shape = style == .rounded ? .ellipsoid : .box
        let hf = headFrame(s.nod)
        func headPart(_ name: String, _ offset: SIMD3<Float>, _ radii: SIMD3<Float>, _ paint: Paint, _ part: FigurePart.Shape) {
            let c: SIMD3<Float> = s.head + hf.x * offset.x + hf.y * offset.y + hf.z * offset.z
            parts.append(FigurePart(name: name, shape: part, centre: c, ax: hf.x, ay: hf.y, az: hf.z, radii: radii, paint: paint))
        }
        // Head, hair and headwear.
        headPart("head", .zero, SIMD3<Float>(w / 2, h / 2, d / 2), look.skin, shape)
        switch look.hairStyle {
        case .bald:
            headPart("hair", SIMD3<Float>(0, -0.08 * h, 0.2 * h), SIMD3<Float>(w / 2 + 0.01 * h, 0.16 * h, d * 0.32), look.hair, shape)
        case .crop:
            headPart("hair", SIMD3<Float>(0, 0.17 * h, 0.06 * h), SIMD3<Float>(w / 2 + 0.02 * h, 0.36 * h, d / 2 + 0.01 * h), look.hair, shape)
        case .short, .long, .bun:
            headPart("hair", SIMD3<Float>(0, 0.13 * h, 0.08 * h), SIMD3<Float>(w / 2 + 0.035 * h, 0.43 * h, d / 2 + 0.02 * h), look.hair, shape)
        case .curly:
            headPart("hair", SIMD3<Float>(0, 0.16 * h, 0.1 * h), SIMD3<Float>(w / 2 + 0.07 * h, 0.46 * h, d / 2 + 0.03 * h), look.hair, shape)
        }
        if look.hairStyle == .long {
            headPart("hair-back", SIMD3<Float>(0, -0.3 * h, 0.3 * h), SIMD3<Float>(w * 0.47, 0.55 * h, 0.2 * h), look.hair, shape)
        }
        if look.hairStyle == .bun {
            headPart("hair-bun", SIMD3<Float>(0, 0.4 * h, 0.36 * h), SIMD3<Float>(repeating: 0.2 * h), look.hair, shape)
        }
        for sx in [Float(-1), Float(1)] {
            headPart("ear", SIMD3<Float>(sx * w / 2, -0.02 * h, 0.02 * h), SIMD3<Float>(0.06 * h, 0.11 * h, 0.08 * h), look.skin, shape)
        }
        switch look.accessory {
        case .cap:
            // Visitors' caps take the shirt colour with a contrasting bill (chapter 17).
            headPart("cap", SIMD3<Float>(0, 0.24 * h, 0.04 * h), SIMD3<Float>(w / 2 + 0.04 * h, 0.3 * h, d / 2 + 0.04 * h),
                     look.pattern == .sides ? look.shirt : look.accent, shape)
            headPart("cap-brim", SIMD3<Float>(0, 0.2 * h, -d / 2 - 0.08 * h), SIMD3<Float>(w * 0.36, 0.025 * h, 0.16 * h), look.accent, .box)
        case .sunhat:
            headPart("hat", SIMD3<Float>(0, 0.3 * h, 0.03 * h), SIMD3<Float>(w / 2 + 0.03 * h, 0.26 * h, d / 2 + 0.03 * h), look.accent, shape)
            headPart("hat-brim", SIMD3<Float>(0, 0.18 * h, 0.03 * h), SIMD3<Float>(w * 0.85, 0.03 * h, d * 0.82), look.accent, shape)
        case .headband:
            headPart("headband", SIMD3<Float>(0, 0.27 * h, 0), SIMD3<Float>(w / 2 + 0.012 * h, 0.06 * h, d / 2 + 0.012 * h), look.accent, shape)
        case .glasses:
            for sx in [Float(-1), Float(1)] {
                headPart("glasses", SIMD3<Float>(sx * face.eyeSpacing * w / 2, (face.eyeHeight + 0.17) * h / 2, -d / 2 - 0.02 * h),
                         SIMD3<Float>(0.13 * h, 0.025 * h, 0.02 * h), look.accent, .box)
            }
        case .scarf, .none:
            break
        }
        // Neck, trunk and pelvis.
        let neckFrom: SIMD3<Float> = s.neck - SIMD3<Float>(0, 0.05 * h, 0)
        let neckTo: SIMD3<Float> = s.head - hf.y * (0.35 * h)
        parts.append(segment("neck", neckFrom, neckTo, radius: 0.17 * h, depth: 0.17 * h, overlap: 0.2, paint: look.skin, shape: shape))
        if look.accessory == .scarf {
            parts.append(FigurePart(name: "scarf", shape: shape, centre: s.neck + SIMD3<Float>(0, 0.04 * h, 0), ax: SIMD3<Float>(1, 0, 0),
                                    ay: SIMD3<Float>(0, 1, 0), az: SIMD3<Float>(0, 0, 1), radii: SIMD3<Float>(0.3 * h, 0.1 * h, 0.27 * h), paint: look.accent))
        }
        let tf = along(s.hip, s.neck)
        let torsoLength: Float = FigureRig.length(s.neck - s.hip)
        let chestHalf: Float = b.shoulders * w / 2
        switch style {
        case .rounded:
            let chest: SIMD3<Float> = s.hip + (s.neck - s.hip) * 0.68
            let belly: SIMD3<Float> = s.hip + (s.neck - s.hip) * 0.36
            parts.append(FigurePart(name: "chest", shape: .ellipsoid, centre: chest, ax: tf.x, ay: tf.y, az: tf.z,
                                    radii: SIMD3<Float>(chestHalf * 0.92, torsoLength * 0.36, b.chest * h * 0.55), paint: look.shirt))
            parts.append(FigurePart(name: "belly", shape: .ellipsoid, centre: belly, ax: tf.x, ay: tf.y, az: tf.z,
                                    radii: SIMD3<Float>(chestHalf * 0.78, torsoLength * 0.32, b.chest * h * 0.56),
                                    paint: look.pattern == .panel ? look.accent : look.shirt))
            if look.pattern == .stripe {
                parts.append(FigurePart(name: "stripe", shape: .ellipsoid, centre: chest + tf.z * (-0.02 * h), ax: tf.x, ay: tf.y, az: tf.z,
                                        radii: SIMD3<Float>(chestHalf * 0.93, torsoLength * 0.07, b.chest * h * 0.56), paint: look.accent))
            }
            if look.pattern == .band {
                // One broad band across the chest and round the sides: a light centre with one break at distance. Set
                // forward of the trunk so it stops at the back, which keeps the panel between the shoulder blades
                // free for the number (chapter 17).
                let at: SIMD3<Float> = s.hip + (s.neck - s.hip) * 0.74 + tf.z * (-0.025 * h)
                parts.append(FigurePart(name: "stripe", shape: .ellipsoid, centre: at, ax: tf.x, ay: tf.y, az: tf.z,
                                        radii: SIMD3<Float>(chestHalf * 0.95, torsoLength * 0.12, b.chest * h * 0.565), paint: look.accent))
            }
            if look.pattern == .sides {
                // Paired light sides on a dark shirt: two vertical breaks at distance.
                for sx in [Float(-1), Float(1)] {
                    parts.append(FigurePart(name: "side-band", shape: .ellipsoid, centre: belly + (chest - belly) * 0.5 + tf.x * (sx * chestHalf * 0.78),
                                            ax: tf.x, ay: tf.y, az: tf.z, radii: SIMD3<Float>(chestHalf * 0.16, torsoLength * 0.5, b.chest * h * 0.5),
                                            paint: look.accent))
                }
            }
        case .stacked:
            let bands = 3
            for k in 0..<bands {
                let t0: Float = Float(k) / Float(bands), t1: Float = Float(k + 1) / Float(bands)
                let c: SIMD3<Float> = s.hip + (s.neck - s.hip) * ((t0 + t1) / 2)
                let widen: Float = 0.82 + 0.1 * Float(k)
                parts.append(FigurePart(name: "band", shape: .box, centre: c, ax: tf.x, ay: tf.y, az: tf.z,
                                        radii: SIMD3<Float>(chestHalf * widen, torsoLength / Float(bands) / 2 * 0.98, b.chest * h * 0.5),
                                        paint: k % 2 == 1 && look.pattern != .plain ? look.accent : look.shirt))
            }
        }
        let pelvisRadii = SIMD3<Float>(b.hips * w / 2 + b.limb * h * 1.15, 0.24 * h, b.chest * h * 0.5)
        parts.append(FigurePart(name: "pelvis", shape: shape, centre: s.hip + SIMD3<Float>(0, -0.02 * h, 0.04 * h), ax: SIMD3<Float>(1, 0, 0),
                                ay: SIMD3<Float>(0, 1, 0), az: SIMD3<Float>(0, 0, 1), radii: pelvisRadii, paint: look.lower))
        // Arms and legs.
        let r: Float = b.limb * h
        let overlap: Float = style == .rounded ? 0.65 : 0.1
        let foreArm: Paint = look.sleeves == .long ? look.shirt : look.skin
        let shinPaint: Paint = look.legwear == .trousers ? look.lower : look.skin
        for side in 0..<2 {
            parts.append(segment("upper-arm", s.shoulders[side], s.elbows[side], radius: r, depth: r, overlap: overlap, paint: look.shirt, shape: shape))
            parts.append(segment("forearm", s.elbows[side], s.hands[side], radius: r * 0.82, depth: r * 0.82, overlap: overlap, paint: foreArm,
                                 shape: shape))
            if look.pattern == .band && style == .rounded {
                // Dark sleeve ends: at the elbow for short sleeves, at the wrist for long ones.
                let from = look.sleeves == .long ? s.elbows[side] : s.shoulders[side], to = look.sleeves == .long ? s.hands[side] : s.elbows[side]
                let end: SIMD3<Float> = from + (to - from) * 0.86
                let cuff = along(from, to)
                parts.append(FigurePart(name: "sleeve-end", shape: .ellipsoid, centre: end, ax: cuff.x, ay: cuff.y, az: cuff.z,
                                        radii: SIMD3<Float>(r * 1.12, FigureRig.length(to - from) * 0.12, r * 1.12), paint: look.accent))
            }
            let hand = along(s.elbows[side], s.hands[side])
            parts.append(FigurePart(name: "hand", shape: shape, centre: s.hands[side] + hand.y * (0.08 * h), ax: hand.x, ay: hand.y, az: hand.z,
                                    radii: SIMD3<Float>(0.12 * h, 0.15 * h, 0.08 * h), paint: look.skin))
            parts.append(segment("thigh", s.hips[side], s.knees[side], radius: r * 1.3, depth: r * 1.3, overlap: overlap, paint: look.lower, shape: shape))
            parts.append(segment("shin", s.knees[side], s.ankles[side], radius: r * 1.05, depth: r * 1.05, overlap: overlap, paint: shinPaint,
                                 shape: shape))
            let foot = along(s.ankles[side] - SIMD3<Float>(0, 0.03 * h, 0), s.toes[side])
            parts.append(FigurePart(name: "foot", shape: shape, centre: (s.ankles[side] + s.toes[side]) / 2 - SIMD3<Float>(0, 0.02 * h, 0),
                                    ax: foot.x, ay: foot.y, az: foot.z, radii: SIMD3<Float>(0.13 * h, 0.34 * h, 0.09 * h), paint: look.shoes))
            if style == .stacked {
                for joint in [s.elbows[side], s.knees[side]] {
                    parts.append(FigurePart(name: "hinge", shape: .box, centre: joint, ax: SIMD3<Float>(1, 0, 0), ay: SIMD3<Float>(0, 1, 0),
                                            az: SIMD3<Float>(0, 0, 1), radii: SIMD3<Float>(repeating: r * 1.15), paint: look.accent))
                }
            }
        }
        if look.legwear == .skirt {
            let mid: SIMD3<Float> = (s.hips[0] + s.hips[1] + s.knees[0] + s.knees[1]) / 4
            let lap = along(s.hip, (s.knees[0] + s.knees[1]) / 2)
            parts.append(FigurePart(name: "skirt", shape: shape, centre: mid, ax: lap.x, ay: lap.y, az: lap.z,
                                    radii: SIMD3<Float>(b.hips * w / 2 + r * 1.7, FigureRig.length(s.knees[0] - s.hips[0]) * 0.55, r * 1.6),
                                    paint: look.lower))
        }
        // Pupils keep one size in normalized face space; only the mouth carries the expression.
        let pupil: Float = face.pupil * h
        let gx: Float = max(-1, min(1, gaze.x)) * 0.09, gy: Float = max(-1, min(1, gaze.y)) * 0.07
        for sx in [Float(-1), Float(1)] {
            let p: SIMD3<Float> = facePoint(b, s, style: style, u: sx * face.eyeSpacing + gx, v: face.eyeHeight + gy, lift: 0)
            parts.append(FigurePart(name: "pupil", shape: shape, centre: p, ax: hf.x, ay: hf.y, az: hf.z,
                                    radii: SIMD3<Float>(pupil, pupil * 1.25, pupil * 0.5), paint: face.ink))
        }
        var strips: [FaceStrip] = []
        let offset: Float = face.mouthHeight + 0.45
        for m in FaceArt.mouths(signal, style: style) {
            let lift: Float = m.fill == .tongue ? 0.006 : 0.004
            let upper = m.upper.map { facePoint(b, s, style: style, u: $0.x, v: $0.y + offset, lift: lift) }
            let lower = m.lower.map { facePoint(b, s, style: style, u: $0.x, v: $0.y + offset, lift: lift) }
            let paint: Paint
            switch m.fill {
            case .ink: paint = face.ink
            case .open: paint = face.open
            case .tongue: paint = face.tongue
            }
            strips.append(FaceStrip(name: m.fill == .tongue ? "tongue" : "mouth", upper: upper, lower: lower, paint: paint))
        }
        return FigureModel(parts: parts, face: strips)
    }
}
