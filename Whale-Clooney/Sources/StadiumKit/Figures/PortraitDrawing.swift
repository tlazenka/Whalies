// Project a posed person, its marks, held and resting items and its thought cloud into the 480×270
// display picture, so the board draws the same appearance and state as the world.

import Foundation
#if canImport(simd)
import simd
#endif

struct Projector {
    let camera: PinholeCamera
    let size: SIMD2<Float>
    let tanHalf: Float

    init(_ camera: PinholeCamera, size: SIMD2<Float> = RideRig.crewSize) {
        self.camera = camera
        self.size = size
        tanHalf = Float(tan(Double(camera.fieldOfViewDegrees) * Double.pi / 360))
    }

    func point(_ p: SIMD3<Float>) -> SIMD2<Float>? { camera.project(p, viewSize: size) }

    func depth(_ p: SIMD3<Float>) -> Float { simd_length(p - camera.position) }

    /// The exact perspective outline of an ellipsoid: in unit-sphere space the tangency is the circle u·eye = 1.
    func ellipsoid(_ centre: SIMD3<Float>, _ ax: SIMD3<Float>, _ ay: SIMD3<Float>, _ az: SIMD3<Float>, _ radii: SIMD3<Float>,
                   segments: Int = 18) -> [SIMD2<Float>]? {
        let eye: SIMD3<Float> = camera.position - centre
        let local = SIMD3<Float>(simd_dot(eye, ax) / radii.x, simd_dot(eye, ay) / radii.y, simd_dot(eye, az) / radii.z)
        let squared: Float = simd_dot(local, local)
        guard squared.isFinite, squared > 1.0001 else { return nil }
        let normal: SIMD3<Float> = local / squared.squareRoot()
        let reference: SIMD3<Float> = abs(normal.y) < 0.95 ? SIMD3<Float>(0, 1, 0) : SIMD3<Float>(1, 0, 0)
        let s0: SIMD3<Float> = simd_normalize(simd_cross(reference, normal))
        let s1: SIMD3<Float> = simd_cross(normal, s0)
        let circle: SIMD3<Float> = local / squared
        let r: Float = (1 - 1 / squared).squareRoot()
        var out: [SIMD2<Float>] = []
        out.reserveCapacity(segments)
        for i in 0..<segments {
            let a: Float = Float(i) * 2 * .pi / Float(segments)
            let u: SIMD3<Float> = circle + (s0 * cos(a) + s1 * sin(a)) * r
            let world: SIMD3<Float> = centre + ax * (u.x * radii.x) + ay * (u.y * radii.y) + az * (u.z * radii.z)
            guard let q = point(world), q.x.isFinite, q.y.isFinite else { return nil }
            out.append(q)
        }
        return out
    }

    /// Visible faces of a box, each with its outward normal for lighting.
    func box(_ centre: SIMD3<Float>, _ ax: SIMD3<Float>, _ ay: SIMD3<Float>, _ az: SIMD3<Float>, _ radii: SIMD3<Float>)
        -> [(points: [SIMD2<Float>], normal: SIMD3<Float>, mid: SIMD3<Float>)] {
        let x: SIMD3<Float> = ax * radii.x, y: SIMD3<Float> = ay * radii.y, z: SIMD3<Float> = az * radii.z
        var faces: [(points: [SIMD2<Float>], normal: SIMD3<Float>, mid: SIMD3<Float>)] = []
        for (out, u, v) in [(x, y, z), (-x, y, z), (y, x, z), (-y, x, z), (z, x, y), (-z, x, y)] {
            let mid: SIMD3<Float> = centre + out
            let n: SIMD3<Float> = simd_normalize(out)
            guard simd_dot(n, camera.position - mid) > 0 else { continue }
            let corners: [SIMD3<Float>] = [mid + u + v, mid - u + v, mid - u - v, mid + u - v]
            let projected = corners.compactMap { point($0) }
            guard projected.count == 4 else { continue }
            faces.append((projected, n, mid))
        }
        return faces
    }
}

enum PortraitDrawing {
    /// Who a drawing shows: interactive spectators, decorative neighbours and field participants are
    /// told apart on the board, so coverage checks never confuse a neighbour with a target.
    enum Subject: Equatable, Sendable { case spectator, neighbour, athlete }

    static func part(_ name: String, as subject: Subject) -> RideRig.CrewShot.Part {
        switch subject {
        case .spectator:
            return part(name)
        case .neighbour:
            return name == "pupil" ? .neighbourFace : .neighbour
        case .athlete:
            switch name {
            case "head", "jaw": return .playerHead
            case "chest", "belly", "band", "stripe", "side-band", "numeral", "collar": return .player
            case "cap", "cap-band", "cap-brim", "cap-device": return .cap
            case "thigh", "shin", "foot", "pelvis", "hem", "sole": return .legs
            case "shoulder": return .trace
            case "pupil": return .pupil
            case "glove", "bat": return .accessory
            default: return part(name)
            }
        }
    }

    static func part(_ name: String) -> RideRig.CrewShot.Part {
        switch name {
        case "head", "jaw": .head
        case "chest", "belly", "band", "stripe", "side-band", "collar": .torso
        case "hand", "fingers", "thumb": .hand
        // The shoulder's crown joins sleeve and chest without a line between them (chapter 23).
        case "shoulder": .trace
        case "pupil": .pupil
        // The nose and ears are features of their own on the head's one contour (chapter 21).
        case "hair", "hair-back", "hair-bun", "hair-side", "hair-top", "cap", "cap-band", "cap-brim", "hat", "hat-brim", "headband",
             "glasses", "scarf", "ear", "nose": .accessory
        case "seat-pan", "seat-back", "seat-pedestal", "seat-foot", "seat-side", "seat-bracket", "seat-booster", "seat-step", "deck",
             "wheelchair-seat", "wheelchair-back", "wheel",
             "hand-rim", "caster", "frame", "footplate": .seat
        default: .limb
        }
    }

    /// Parts drawn as one form with the nearest earlier part they belong to: the jaw rounds out the head and the fingers
    /// taper from the palm, so the illustrated close-up keeps one contour round the face and the hand (chapters 21, 23).
    static let mergedForms: [String: String] = ["jaw": "head", "fingers": "hand"]

    /// The convex hull of a set of points (Andrew's monotone chain), counterclockwise.
    static func hull(_ points: [SIMD2<Float>]) -> [SIMD2<Float>] {
        let sorted = points.sorted { $0.x < $1.x || ($0.x == $1.x && $0.y < $1.y) }
        guard sorted.count > 2 else { return sorted }
        func turn(_ o: SIMD2<Float>, _ a: SIMD2<Float>, _ b: SIMD2<Float>) -> Float { (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x) }
        var lower: [SIMD2<Float>] = [], upper: [SIMD2<Float>] = []
        for q in sorted {
            while lower.count >= 2 && turn(lower[lower.count - 2], lower[lower.count - 1], q) <= 0 { lower.removeLast() }
            lower.append(q)
        }
        for q in sorted.reversed() {
            while upper.count >= 2 && turn(upper[upper.count - 2], upper[upper.count - 1], q) <= 0 { upper.removeLast() }
            upper.append(q)
        }
        return Array(lower.dropLast()) + Array(upper.dropLast())
    }

    /// Every visible part of a person placed in the scene, with the support or equipment that goes with them.
    static func person(_ d: PersonDepiction, frame: PersonFrame, through p: Projector, support: [FigurePart] = [],
                       as subject: Subject = .spectator) -> [RideRig.CrewShot.Piece] {
        var pieces: [RideRig.CrewShot.Piece] = []
        let all: [FigurePart] = d.model.parts + support
        var joined: [Int: [FigurePart]] = [:]
        var merged = Set<Int>()
        for (i, part) in all.enumerated() where part.shape == .ellipsoid {
            guard let owner = mergedForms[part.name],
                  let j = all[..<i].lastIndex(where: { $0.name == owner && $0.shape == .ellipsoid }) else { continue }
            joined[j, default: []].append(part)
            merged.insert(i)
        }
        for (i, part) in all.enumerated() where !merged.contains(i) {
            let c: SIMD3<Float> = frame.world(part.centre)
            let ax: SIMD3<Float> = frame.direction(part.ax), ay: SIMD3<Float> = frame.direction(part.ay), az: SIMD3<Float> = frame.direction(part.az)
            let kind = Self.part(part.name, as: subject)
            switch part.shape {
            case .ellipsoid:
                guard var outline = p.ellipsoid(c, ax, ay, az, part.radii) else { continue }
                for extra in joined[i] ?? [] {
                    guard let more = p.ellipsoid(frame.world(extra.centre), frame.direction(extra.ax), frame.direction(extra.ay),
                                                 frame.direction(extra.az), extra.radii) else { continue }
                    outline = Self.hull(outline + more)
                }
                let reach: Float = max(part.radii.x, max(part.radii.y, part.radii.z))
                let bias: Float = kind == .pupil || kind == .neighbourFace ? 0.02 : 0
                pieces.append(RideRig.CrewShot.Piece(part: kind, points: outline, radius: 0, paint: part.paint, light: 1,
                                                     depth: p.depth(c) - reach * 0.6 - bias))
            case .box:
                for face in p.box(c, ax, ay, az, part.radii) {
                    let bias: Float = kind == .pupil || kind == .neighbourFace ? 0.02 : 0
                    pieces.append(RideRig.CrewShot.Piece(part: kind, points: face.points, radius: 0, paint: part.paint,
                                                         light: Look.light(face.normal, toward: p.camera.position - face.mid),
                                                         depth: p.depth(face.mid) - bias))
                }
            }
        }
        for strip in d.model.face {
            let points = strip.outline.compactMap { p.point(frame.world($0)) }
            guard points.count == strip.outline.count, let first = strip.upper.first else { continue }
            pieces.append(RideRig.CrewShot.Piece(part: subject == .neighbour ? .neighbourFace : .mouth, points: points, radius: 0,
                                                 paint: strip.paint, light: 1, depth: p.depth(frame.world(first)) - 0.03))
        }
        return pieces
    }

    /// Condiment marks lifted above the receiving surfaces.
    static func marks(_ marks: [Mark], on d: PersonDepiction, frame: PersonFrame, style: MarkStyle, through p: Projector) -> [RideRig.CrewShot.Piece] {
        var pieces: [RideRig.CrewShot.Piece] = []
        for m in style.arranged(marks) {
            guard let place = FigureAnchoring.mark(m, model: d.model, recipe: d.variant.figure, skeleton: d.skeleton) else { continue }
            let outline = style.outline(m)
            let points = outline.compactMap { q in p.point(frame.world(place.centre + place.ax * q.x + place.ay * q.y)) }
            guard points.count == outline.count else { continue }
            pieces.append(RideRig.CrewShot.Piece(part: .mark, points: points, radius: 0, paint: style.paint(m.condiment), light: 1,
                                                 depth: p.depth(frame.world(place.centre)) - 0.025))
        }
        return pieces
    }
}

/// How a package draws residue: illustrated blobs (Field) or patterned patches (Shapes).
struct MarkStyle: Equatable, Sendable {
    var style: SkinStyle
    var ketchup: Paint
    var mustard: Paint
    /// Field r2 (chapter 18): each hit leaves one red streak and a pair of yellow drops across the cheek and shirt.
    var streakAndDrops: Bool = false

    func paint(_ c: Condiment) -> Paint { c == .ketchup ? ketchup : mustard }

    /// The marks as drawn. The book commits each hit as four marks (cheek, chest, a second upper and a low one); the
    /// streak-and-drops style draws every set as a red streak on one of its first two surfaces and a pair of yellow
    /// drops on the other, which one taking the set's own condiment choice. A pure function of the committed marks, so
    /// every view and every rebuild draws the same patches on the same surfaces.
    func arranged(_ marks: [Mark]) -> [Mark] {
        guard streakAndDrops else { return marks }
        var out: [Mark] = []
        let per = ResidueBook.marksPerSet
        var start = 0
        while start + 2 <= marks.count {
            let face = marks[start], chest = marks[start + 1]
            let streakOnFace = face.condiment == .ketchup
            let streakAt = streakOnFace ? face : chest, dropsAt = streakOnFace ? chest : face
            // A cheek streak stays short and near vertical, clear of the eye above and the mouth beside it.
            let size: Float = streakAt.region.onFace ? streakAt.size * 0.7 : streakAt.size * 1.1
            let angle: Float = streakAt.region.onFace ? Float.pi / 2 + (streakAt.angle / Float.pi - 0.5) * Float.pi / 3 : streakAt.angle
            out.append(Mark(region: streakAt.region, condiment: .ketchup, u: streakAt.u, v: streakAt.v, size: size, angle: angle, streak: true))
            let spread: Float = dropsAt.region.onFace ? 0.12 : 0.2
            for k in [Float(-1), Float(1)] {
                out.append(Mark(region: dropsAt.region, condiment: .mustard, u: dropsAt.u + k * spread * cos(dropsAt.angle),
                                v: dropsAt.v + k * spread * sin(dropsAt.angle), size: dropsAt.size * (dropsAt.region.onFace ? 0.5 : 0.4),
                                angle: dropsAt.angle + k * 0.5, streak: false))
            }
            start += per
        }
        return out
    }

    /// The mark's outline in its own plane, metres.
    func outline(_ m: Mark) -> [SIMD2<Float>] {
        let along: Float = m.streak ? m.size * 1.6 : m.size
        let across: Float = m.streak ? m.size * 0.45 : m.size * 0.8
        if streakAndDrops && !m.streak && style == .rounded {
            // A drop: round on one side, drawn to a short tail on the other.
            return (0..<14).map { n in
                let a: Float = Float(n) * 2 * .pi / 14
                let c: Float = max(0, cos(a))
                let tail: Float = 1 + 0.75 * c * c * c * c
                return SIMD2<Float>(cos(a) * m.size * tail, sin(a) * m.size * 0.82)
            }
        }
        switch style {
        case .rounded:
            return (0..<12).map { n in
                let a: Float = Float(n) * 2 * .pi / 12
                let wobble: Float = 1 + 0.12 * sin(a * 3 + m.u * 5)
                return SIMD2<Float>(cos(a) * along * wobble, sin(a) * across * wobble)
            }
        case .stacked:
            return [SIMD2<Float>(-along, -across), SIMD2<Float>(along, -across), SIMD2<Float>(along, across), SIMD2<Float>(-along, across)]
        }
    }
}
