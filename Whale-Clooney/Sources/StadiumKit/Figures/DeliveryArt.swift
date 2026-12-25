// Where each delivery piece is drawn: along its wave's path, then resting on the recipient's posed
// body, in the receiving hand, or falling away. Positions depend only on the tick and the pose.

import Foundation
import StadiumGame

struct ItemArt: Equatable, Sendable {
    var style: SkinStyle
    var bun: Paint
    var filling: Paint
    var stripe: Paint
    /// Field r2 builds each item from the library (chapter 18); empty for packages that do not opt in.
    var constructed: [ItemKind: [FigurePart]] = [:]

    /// One food unit in item-local coordinates, long axis along x; it stays together in transit.
    func parts(_ item: ItemKind) -> [FigurePart] {
        if let built = constructed[item], !built.isEmpty { return built }
        let shape: FigurePart.Shape = style == .rounded ? .ellipsoid : .box
        let x = SIMD3<Float>(1, 0, 0), y = SIMD3<Float>(0, 1, 0), z = SIMD3<Float>(0, 0, 1)
        func p(_ name: String, _ c: SIMD3<Float>, _ r: SIMD3<Float>, _ paint: Paint) -> FigurePart {
            FigurePart(name: name, shape: shape, centre: c, ax: x, ay: y, az: z, radii: r, paint: paint)
        }
        switch item {
        case .hotDog:
            return [p("bun", SIMD3<Float>(0, -0.012, 0.03), SIMD3<Float>(0.15, 0.04, 0.035), bun),
                    p("bun", SIMD3<Float>(0, -0.012, -0.03), SIMD3<Float>(0.15, 0.04, 0.035), bun),
                    p("filling", SIMD3<Float>(0, 0.02, 0), SIMD3<Float>(0.17, 0.028, 0.028), filling),
                    p("stripe", SIMD3<Float>(0, 0.047, 0), SIMD3<Float>(0.12, 0.006, 0.012), stripe)]
        case .bun:
            return [p("bun", .zero, SIMD3<Float>(0.15, 0.05, 0.07), bun)]
        case .mustard:
            return [p("bottle", .zero, SIMD3<Float>(0.04, 0.09, 0.04), stripe), p("cap", SIMD3<Float>(0, 0.11, 0), SIMD3<Float>(0.02, 0.03, 0.02), filling)]
        }
    }

    enum ItemKind: Hashable, Sendable {
        case hotDog, bun, mustard

        init(_ item: Item) {
            switch item {
            case .hotDog: self = .hotDog
            case .bun: self = .bun
            case .mustard: self = .mustard
            }
        }
    }
}

enum DeliveryArt {
    static let spread: Float = 0.42
    static let gravity: Float = 9.8

    /// The path from the mount: a lob with a lateral spread per wave and position, matching the waves' launch order.
    static func travel(from a: SIMD3<Float>, to b: SIMD3<Float>, wave: Int, position: Int, k: Float) -> Placement {
        let delta: SIMD3<Float> = b - a
        let distance: Float = max(0.001, FigureRig.length(delta))
        let forward: SIMD3<Float> = delta / distance
        let ref: SIMD3<Float> = abs(forward.y) < 0.95 ? SIMD3<Float>(0, 1, 0) : SIMD3<Float>(1, 0, 0)
        let side: SIMD3<Float> = FigureRig.unit(FigureRig.cross(ref, forward))
        let lift: SIMD3<Float> = FigureRig.cross(forward, side)
        let angle: Float = Float(position) * .pi / 2 + Float(wave) * .pi / 4
        let radial: SIMD3<Float> = (side * cos(angle) + lift * sin(angle)) * spread
        let arc = SIMD3<Float>(0, 2.5 * k * (1 - k), 0)
        let centre: SIMD3<Float> = a + delta * k + arc + radial * sin(.pi * k)
        let tangent: SIMD3<Float> = delta + SIMD3<Float>(0, 2.5 * (1 - 2 * k), 0) + radial * (.pi * cos(.pi * k))
        let along: SIMD3<Float> = FigureRig.unit(tangent)
        let across: SIMD3<Float> = FigureRig.unit(FigureRig.cross(SIMD3<Float>(0, 1, 0), along) + SIMD3<Float>(0, 0.001, 0))
        let up: SIMD3<Float> = FigureRig.cross(along, across)
        return Placement(centre: centre, ax: along, ay: up, az: FigureRig.cross(along, up))
    }

    /// Where a hot-dog piece comes to rest: its slot on the recipient, or the receiving hand for the grip piece while
    /// the recipient is catching, so the piece that lands at 30 arrives in the palm rather than jumping there.
    static func rest(_ d: Delivery, piece: PieceID, recipient r: PersonDepiction, frame f: PersonFrame) -> Placement {
        if piece.wave == 0 && piece.position == d.gripPosition && r.state.pose == .receiving {
            return grip(d, piece: piece, recipient: r, frame: f)
        }
        return slot(d, piece: piece, index: piece.index, recipient: r, frame: f)
    }

    /// A slot on the recipient, end for end as the piece arrived (chapter 27): the same frame before and after contact.
    static func slot(_ d: Delivery, piece: PieceID, index: Int, recipient r: PersonDepiction, frame f: PersonFrame) -> Placement {
        let place = world(FigureAnchoring.slot(index, recipe: r.variant.figure, skeleton: r.skeleton), f)
        return d.hotDogs ? FieldFigures.rest(from: d.from, resting: place, wave: piece.wave, position: piece.position) : place
    }

    /// The receiving hand's grip, end for end as the piece arrived.
    static func grip(_ d: Delivery, piece: PieceID, recipient r: PersonDepiction, frame f: PersonFrame) -> Placement {
        let place = world(FigureAnchoring.grip(r.model, skeleton: r.skeleton, style: r.variant.figure.style), f)
        return FieldFigures.rest(from: d.from, resting: place, wave: piece.wave, position: piece.position)
    }

    /// World placement of every visible piece of a delivery at this tick.
    /// Reduced motion drops the loose pieces' spin; the arrivals, their order and their count are unchanged.
    static func placements(_ d: Delivery, pieces: [PieceView], recipient: PersonDepiction?, frame: PersonFrame?,
                           reducedMotion: Bool = false) -> [(PieceID, Placement)] {
        var out: [(PieceID, Placement)] = []
        for piece in pieces {
            switch piece.state {
            case .waiting, .cleared:
                continue
            case .travelling(let k):
                guard let r = recipient, let f = frame else {
                    out.append((piece.id, travel(from: d.from, to: d.away, wave: piece.id.wave, position: piece.id.position, k: k)))
                    continue
                }
                let resting: Placement = d.hotDogs ? rest(d, piece: piece.id, recipient: r, frame: f)
                    : slot(d, piece: piece.id, index: piece.id.index, recipient: r, frame: f)
                let path = travel(from: d.from, to: resting.centre, wave: piece.id.wave, position: piece.id.position, k: k)
                // Over the last quarter of flight each hot dog turns into its resting frame, so nothing rolls on arrival
                // (chapter 27); the standalone items keep their 20-tick compatibility path unchanged.
                out.append((piece.id, d.hotDogs ? FieldFigures.settle(path, toward: resting, k: k) : path))
            case .attached(let index):
                guard let r = recipient, let f = frame else { continue }
                out.append((piece.id, slot(d, piece: piece.id, index: index, recipient: r, frame: f)))
            case .held:
                guard let r = recipient, let f = frame else { continue }
                out.append((piece.id, grip(d, piece: piece.id, recipient: r, frame: f)))
            case .falling(let index, let progress):
                guard let r = recipient, let f = frame else { continue }
                var place = slot(d, piece: piece.id, index: index, recipient: r, frame: f)
                let t: Float = progress * Float(DeliveryTiming.cleanupAge - DeliveryTiming.markAge) / 60
                place.centre.y -= min(1.6, 0.5 * gravity * t * t)
                let spin: Float = reducedMotion ? 0 : progress * .pi * 0.8
                let ax: SIMD3<Float> = place.ax * cos(spin) + place.ay * sin(spin)
                let ay: SIMD3<Float> = place.ay * cos(spin) - place.ax * sin(spin)
                place.ax = ax
                place.ay = ay
                out.append((piece.id, place))
            }
        }
        return out
    }

    static func world(_ p: Placement, _ f: PersonFrame) -> Placement {
        Placement(centre: f.world(p.centre), ax: f.direction(p.ax), ay: f.direction(p.ay), az: f.direction(p.az))
    }
}
