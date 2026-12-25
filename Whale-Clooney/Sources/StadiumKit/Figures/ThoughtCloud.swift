// A thought cloud attributable to one person: the trail starts at that person's thought anchor just
// above the visible crown, and the reel and final symbol are clipped to one continuous cloud interior.

import Foundation
import CrowdCore

struct ThoughtPalette: Equatable, Sendable {
    var fill: Paint
    var ink: Paint
}

enum ThoughtCloud {
    struct Layout: Equatable, Sendable {
        /// Cloud centre relative to the trail origin, metres in the camera-facing plane, y up.
        var centre: SIMD2<Float>
        var radii: SIMD2<Float>
        /// Trail elements from the origin outward; the first sits on the origin.
        var trail: [SIMD3<Float>]
    }

    static let radii = SIMD2<Float>(0.5, 0.3)
    static let lift: Float = 0.42
    static let symbolScale: Float = 0.27
    static let reelTravel: Float = 0.56

    /// A horizontal shift moves the cloud inward while the origin stays fixed; the trail bends to follow.
    static func layout(shift: Float = 0) -> Layout {
        let centre = SIMD2<Float>(0.12 + shift, lift)
        let bottom = SIMD2<Float>(centre.x * 0.55, centre.y - radii.y * 0.92)
        let first = SIMD3<Float>(0, 0.025, 0.025)
        let second = SIMD3<Float>(bottom.x * 0.45, bottom.y * 0.48 + 0.02, 0.038)
        return Layout(centre: centre, radii: radii, trail: [first, second])
    }

    static func ellipse(_ c: SIMD2<Float>, _ r: SIMD2<Float>, segments: Int = 32) -> [SIMD2<Float>] {
        (0..<segments).map { n in
            let a: Float = Float(n) * 2 * .pi / Float(segments)
            return c + SIMD2<Float>(cos(a) * r.x, sin(a) * r.y)
        }
    }

    static func octagon(_ c: SIMD2<Float>, _ r: SIMD2<Float>) -> [SIMD2<Float>] {
        (0..<8).map { n in
            let a: Float = (Float(n) + 0.5) * .pi / 4
            return c + SIMD2<Float>(cos(a) * r.x, sin(a) * r.y)
        }
    }

    /// The extent of the cloud and its trail, outline included, relative to the origin.
    static func bounds(style: SkinStyle, shift: Float = 0) -> (lower: SIMD2<Float>, upper: SIMD2<Float>) {
        let key = ThoughtArtwork.Key(symbol: .hotDog, next: .hotDog, step: 0)
        let points = shapes(for: key, style: style, palette: ThoughtPalette(fill: Paint(1, 1, 1), ink: Paint(0, 0, 0)), shift: shift)
            .filter { $0.layer == .bubble }.flatMap(\.points)
        var lower = SIMD2<Float>(repeating: .greatestFiniteMagnitude), upper = SIMD2<Float>(repeating: -.greatestFiniteMagnitude)
        for q in points {
            lower = SIMD2<Float>(min(lower.x, q.x), min(lower.y, q.y))
            upper = SIMD2<Float>(max(upper.x, q.x), max(upper.y, q.y))
        }
        return (lower, upper)
    }

    /// The convex region every symbol is clipped to.
    static func interior(_ layout: Layout, style: SkinStyle) -> [SIMD2<Float>] {
        let r: SIMD2<Float> = layout.radii * 0.86
        return style == .rounded ? ellipse(layout.centre, r, segments: 24) : octagon(layout.centre, r)
    }

    /// Puffs share the fill; their outlines lie beneath it, so the interior has no seam.
    static func shapes(for key: ThoughtArtwork.Key, style: SkinStyle, palette: ThoughtPalette, shift: Float = 0) -> [ThoughtArtwork.Shape] {
        let l = layout(shift: shift)
        let rim: Float = 0.03
        var fills: [[SIMD2<Float>]] = []
        switch style {
        case .rounded:
            let puffs: [SIMD3<Float>] = [SIMD3<Float>(-0.32, 0.12, 0.16), SIMD3<Float>(-0.1, 0.22, 0.17), SIMD3<Float>(0.15, 0.22, 0.17),
                                         SIMD3<Float>(0.36, 0.1, 0.15), SIMD3<Float>(-0.4, -0.08, 0.13), SIMD3<Float>(0.4, -0.1, 0.13)]
            fills.append(ellipse(l.centre, l.radii))
            for p in puffs { fills.append(ellipse(l.centre + SIMD2<Float>(p.x, p.y), SIMD2<Float>(repeating: p.z), segments: 20)) }
            for t in l.trail { fills.append(ellipse(SIMD2<Float>(t.x, t.y), SIMD2<Float>(repeating: t.z), segments: 16)) }
        case .stacked:
            fills.append(octagon(l.centre, l.radii))
            for t in l.trail {
                let c = SIMD2<Float>(t.x, t.y)
                fills.append([c + SIMD2<Float>(0, t.z), c + SIMD2<Float>(t.z, 0), c - SIMD2<Float>(0, t.z), c - SIMD2<Float>(t.z, 0)])
            }
        }
        var shapes: [ThoughtArtwork.Shape] = []
        for f in fills {
            let c: SIMD2<Float> = f.reduce(SIMD2<Float>.zero, +) / Float(f.count)
            let grown: [SIMD2<Float>] = f.map { p in
                let d: SIMD2<Float> = p - c
                let n: Float = (d * d).sum().squareRoot()
                return n > 1e-6 ? p + d / n * rim : p
            }
            shapes.append(ThoughtArtwork.Shape(layer: .bubble, points: grown, paint: palette.ink))
        }
        for f in fills { shapes.append(ThoughtArtwork.Shape(layer: .bubble, points: f, paint: palette.fill)) }
        let clipRegion = interior(l, style: style)
        let progress: Float = Float(key.step) / 12
        let slots: [(ThoughtSymbol, Float)]
        if key.step == 0 {
            slots = [(key.symbol, Float(0))]
        } else {
            slots = [(key.symbol, -progress * reelTravel), (key.next, (1 - progress) * reelTravel)]
        }
        for (symbol, offset) in slots {
            for var shape in glyph(symbol, style: style) {
                let moved: [SIMD2<Float>] = shape.points.map { p in l.centre + SIMD2<Float>(p.x * symbolScale, p.y * symbolScale + offset) }
                shape.points = clip(moved, to: clipRegion)
                if shape.points.count >= 3 { shapes.append(shape) }
            }
        }
        return shapes
    }

    /// Field keeps the drawn glyphs; Shapes draws matching geometric ones, distinct by outline alone.
    static func glyph(_ symbol: ThoughtSymbol, style: SkinStyle) -> [ThoughtArtwork.Shape] {
        guard style == .stacked else { return ThoughtArtwork.glyph(symbol) }
        let ink = Paint(0.1, 0.12, 0.2)
        func poly(_ points: [SIMD2<Float>], _ paint: Paint) -> ThoughtArtwork.Shape {
            ThoughtArtwork.Shape(layer: .symbol, points: points, paint: paint)
        }
        func rect(_ x0: Float, _ y0: Float, _ x1: Float, _ y1: Float, _ paint: Paint) -> ThoughtArtwork.Shape {
            poly([SIMD2<Float>(x0, y0), SIMD2<Float>(x1, y0), SIMD2<Float>(x1, y1), SIMD2<Float>(x0, y1)], paint)
        }
        switch symbol {
        case .hotDog:
            let bun = Paint(0.95, 0.68, 0.25), sausage = Paint(0.72, 0.18, 0.12)
            return [rect(-0.95, -0.42, 0.95, 0.42, ink), rect(-0.87, -0.34, 0.87, 0.34, bun), rect(-0.98, -0.13, 0.98, 0.13, ink),
                    rect(-0.92, -0.08, 0.92, 0.08, sausage)]
        case .baseball:
            return [poly(ellipse(.zero, SIMD2<Float>(repeating: 0.74), segments: 8), ink),
                    poly(ellipse(.zero, SIMD2<Float>(repeating: 0.64), segments: 8), Paint(1, 1, 1)),
                    rect(-0.64, -0.06, 0.64, 0.06, Paint(0.82, 0.16, 0.14))]
        case .music:
            return [rect(-0.6, -0.62, -0.18, -0.3, ink), rect(0.18, -0.48, 0.6, -0.16, ink), rect(-0.3, -0.4, -0.18, 0.6, ink),
                    rect(0.48, -0.26, 0.6, 0.74, ink), poly([SIMD2<Float>(-0.3, 0.45), SIMD2<Float>(0.6, 0.6), SIMD2<Float>(0.6, 0.78),
                                                             SIMD2<Float>(-0.3, 0.63)], ink)]
        case .star:
            var shapes: [ThoughtArtwork.Shape] = []
            for (radius, inner, paint) in [(Float(0.86), Float(0.36), ink), (Float(0.72), Float(0.3), Paint(1, 0.78, 0.1))] {
                let core: [SIMD2<Float>] = (0..<5).map { n in
                    let a: Float = .pi / 2 + Float(n) * 2 * .pi / 5 + .pi / 5
                    return SIMD2<Float>(cos(a), sin(a)) * inner
                }
                shapes.append(poly(core, paint))
                for n in 0..<5 {
                    let a: Float = .pi / 2 + Float(n) * 2 * .pi / 5
                    shapes.append(poly([core[(n + 4) % 5], SIMD2<Float>(cos(a), sin(a)) * radius, core[n]], paint))
                }
            }
            return shapes
        }
    }

    /// Sutherland–Hodgman clipping of any polygon against a convex, counterclockwise region.
    static func clip(_ subject: [SIMD2<Float>], to region: [SIMD2<Float>]) -> [SIMD2<Float>] {
        var points = subject
        guard region.count >= 3 else { return points }
        for i in region.indices {
            guard !points.isEmpty else { return [] }
            let a: SIMD2<Float> = region[i], b: SIMD2<Float> = region[(i + 1) % region.count]
            func side(_ p: SIMD2<Float>) -> Float { (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x) }
            var output: [SIMD2<Float>] = []
            var previous: SIMD2<Float> = points[points.count - 1]
            for current in points {
                let sp: Float = side(previous), sc: Float = side(current)
                if (sc >= 0) != (sp >= 0) {
                    let t: Float = sp / (sp - sc)
                    output.append(previous + (current - previous) * t)
                }
                if sc >= 0 { output.append(current) }
                previous = current
            }
            points = output
        }
        return points
    }
}
