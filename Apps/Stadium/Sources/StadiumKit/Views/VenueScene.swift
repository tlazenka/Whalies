#if canImport(UIKit)
// The venue from the active package: ground layers, the route resurfaced as wear-eligible turf with its
// rail edges kept, seating tiers, the boundary, the board housing and a fictional identity sign. Rebuilt
// only when the package changes; wear redraws only the tiles whose cells changed.

import UIKit
import RealityKit
import simd
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame

@MainActor
final class VenueEntities {
    let root = Entity()
    private var built: String?? = .none
    private var layout = Entity()
    private var wearRoot = Entity()
    private var wearTiles: [WearCell: ModelEntity] = [:]
    private var wearVersions: [WearCell: Int] = [:]
    private var materials: [Paint: SimpleMaterial] = [:]
    /// Field r2 and later build the venue, chairs and wear with the FieldConstruction library (DD-F2).
    private var constructed = ConstructedStyle.none
    private var seating: ModelEntity?
    private var seatedGeneration: Int?

    init() {
        root.name = "Venue"
        wearRoot.name = "Turf wear"
    }

    private func material(_ paint: Paint) -> SimpleMaterial {
        if let m = materials[paint] { return m }
        let m = SimpleMaterial(color: StadiumEntities.colour(paint), isMetallic: false)
        materials[paint] = m
        return m
    }

    private func box(_ w: Float, _ h: Float, _ d: Float, _ paint: Paint) -> ModelEntity {
        ModelEntity(mesh: .generateBox(width: w, height: h, depth: d), materials: [material(paint)])
    }

    private func lay(_ e: ModelEntity, from a: (Double, Double), to b: (Double, Double), y: Float, extra: Float = 0) {
        let pa = SceneMapping.scene(x: a.0, y: Double(y), z: a.1), pb = SceneMapping.scene(x: b.0, y: Double(y), z: b.1)
        let d: SIMD3<Float> = pb - pa
        let length = simd_length(d)
        guard length > 0.001 else { e.isEnabled = false; return }
        e.position = (pa + pb) / 2
        e.orientation = simd_quatf(from: SIMD3<Float>(0, 0, 1), to: d / length)
        e.scale = SIMD3<Float>(1, 1, length + extra)
    }

    private static func colour(_ skin: ResolvedSkin?, _ role: SkinRole, _ key: String, _ fallback: Paint) -> Paint {
        skin?.recipe(role)?.color(key, fallback) ?? fallback
    }

    func mirror(game: StadiumGame, context c: PortraitContext) {
        let digest = c.skin?.digest
        if built != .some(digest) {
            built = .some(digest)
            rebuild(game: game, context: c)
        }
        if constructed.venue { mirrorSeating(game: game, context: c) }
        mirrorWear(c.presenter.wear, context: c)
    }

    /// Chairs follow the session's seating layout, so they are rebuilt with each new session.
    private func mirrorSeating(game: StadiumGame, context c: PortraitContext) {
        let generation = c.presenter.generation
        guard seatedGeneration != generation else { return }
        seatedGeneration = generation
        seating?.removeFromParent()
        let chairs = ConstructedModels.entity(FieldGeometry.seating(c, kart: game.kartParameters), name: "Seating")
        layout.addChild(chairs)
        seating = chairs
    }

    private func rebuild(game: StadiumGame, context c: PortraitContext) {
        layout.removeFromParent()
        layout = Entity()
        layout.name = "Venue layout"
        root.addChild(layout)
        wearRoot.removeFromParent()
        wearRoot = Entity()
        wearRoot.name = "Turf wear"
        root.addChild(wearRoot)
        wearTiles = [:]
        wearVersions = [:]
        let skin = c.skin
        let p = game.parameters
        constructed = ConstructedStyle(skin)
        seating = nil
        seatedGeneration = nil
        if constructed.venue {
            // Ground, markings, terraces, shell, roof, outfield, planting and the distant layer in one build.
            layout.addChild(ConstructedModels.entity(FieldGeometry.venue(p, kart: game.kartParameters, skin: skin), name: "Constructed venue"))
            // The housing sits on the active plane (0.55 m in front of the board centre), its local +z toward the field.
            let housing = ConstructedModels.entity(FieldGeometry.board(p, kart: game.kartParameters, skin: skin), name: "Board housing")
            let corners = Cameras.jumbotronCorners(parameters: p)
            if corners.count == 4 {
                housing.position = corners.reduce(SIMD3<Float>.zero, +) / 4
                let facing = SceneMapping.orientation(headingTurns: Cameras.jumbotronHeading(parameters: p))
                housing.orientation = facing * simd_quatf(angle: .pi, axis: SIMD3<Float>(0, 1, 0))
            }
            layout.addChild(housing)
            return
        }
        let centre = KartParameters.fieldCentre
        let tiled = skin?.recipe(.surfaceTurf)?.string("pattern", "stripes") == "tiles"
        let grass = Self.colour(skin, .surfaceTurf, "grass", Paint(0.22, 0.5, 0.2))
        let infield = Self.colour(skin, .surfaceTurf, "infield", Paint(0.25, 0.55, 0.22))
        let dirtPaint = Self.colour(skin, .surfaceDirt, "dirt", Paint(0.6, 0.42, 0.28))
        let linePaint = Self.colour(skin, .surfaceLine, "line", Paint(1, 1, 1))
        let basePaint = Self.colour(skin, .surfaceBase, "base", Paint(1, 1, 1))
        // Ground: a field footprint with mowing stripes (Field) or a tiled plane (Shapes).
        let field = box(300, 0.02, 300, grass)
        field.position = SceneMapping.scene(x: centre.x.double, y: -0.02, z: centre.z.double)
        layout.addChild(field)
        let band = grass.lit(1.08)
        for n in -7...7 {
            if tiled {
                for m in -7...7 where (n + m) % 2 == 0 {
                    let tile = box(19.6, 0.004, 19.6, band)
                    tile.position = SceneMapping.scene(x: centre.x.double + Double(n) * 20, y: -0.008, z: centre.z.double + Double(m) * 20)
                    layout.addChild(tile)
                }
            } else if n % 2 == 0 {
                let stripe = box(10, 0.004, 300, band)
                stripe.position = SceneMapping.scene(x: centre.x.double + Double(n) * 20, y: -0.008, z: centre.z.double)
                layout.addChild(stripe)
            }
        }
        let dirt = box(30, 0.02, 30, dirtPaint)
        dirt.position = SceneMapping.scene(x: 0, y: -0.005, z: 19.4)
        dirt.orientation = simd_quatf(angle: .pi / 4, axis: SIMD3<Float>(0, 1, 0))
        layout.addChild(dirt)
        let inner = box(18, 0.02, 18, infield)
        inner.position = SceneMapping.scene(x: 0, y: 0, z: 19.4)
        inner.orientation = simd_quatf(angle: .pi / 4, axis: SIMD3<Float>(0, 1, 0))
        layout.addChild(inner)
        let mound = ModelEntity(mesh: .generateCylinder(height: 0.25, radius: 2.7), materials: [material(dirtPaint)])
        mound.position = SceneMapping.scene(x: SceneMapping.mound.x, y: 0.12, z: SceneMapping.mound.z)
        layout.addChild(mound)
        for (x, z) in [(19.4, 19.4), (0.0, 38.8), (-19.4, 19.4)] {
            let base = box(0.4, 0.08, 0.4, basePaint)
            base.position = SceneMapping.scene(x: x, y: 0.04, z: z)
            layout.addChild(base)
        }
        let plate = box(0.43, 0.03, 0.43, Self.colour(skin, .surfaceBase, "plate", Paint(1, 1, 1)))
        plate.position = SceneMapping.scene(x: 0, y: 0.015, z: 0)
        layout.addChild(plate)
        for side in [-1.0, 1.0] {
            let line = box(0.1, 0.02, 1, linePaint)
            lay(line, from: (0, 0), to: (side * 64, 64), y: 0.01)
            layout.addChild(line)
        }
        route(game.kartParameters, turf: infield, edge: linePaint)
        boundary(Self.colour(skin, .surfaceBoundary, "wall", Paint(0.2, 0.3, 0.22)))
        seating(p, skin: skin)
        board(p, skin: skin)
        identity(p, skin: skin)
    }

    /// The accepted grey road, resurfaced as wear-eligible turf: same corridor, rail edges and panel joins.
    private func route(_ ring: KartParameters, turf: Paint, edge: Paint) {
        let points = ring.trackPoints
        let half = ring.roadHalf.double
        let joint = turf.lit(0.82)
        for i in points.indices {
            let a = points[i], b = points[(i + 1) % points.count]
            let strip = box(Float(half * 2), 0.03, 1, turf)
            lay(strip, from: (a.x.double, a.z.double), to: (b.x.double, b.z.double), y: 0, extra: 0.4)
            layout.addChild(strip)
            let ex = b.x.double - a.x.double, ez = b.z.double - a.z.double
            let l = (ex * ex + ez * ez).squareRoot()
            let nx = ez / l, nz = -ex / l
            for side in [-1.0, 1.0] {
                let line = box(0.12, 0.035, 1, edge)
                lay(line, from: (a.x.double + nx * side * half, a.z.double + nz * side * half),
                    to: (b.x.double + nx * side * half, b.z.double + nz * side * half), y: 0.005, extra: 0.4)
                layout.addChild(line)
            }
            // An authored panel join across the strip at every vertex.
            let join = box(0.05, 0.032, 1, joint)
            lay(join, from: (a.x.double - nx * half * 0.96, a.z.double - nz * half * 0.96),
                to: (a.x.double + nx * half * 0.96, a.z.double + nz * half * 0.96), y: 0.001)
            layout.addChild(join)
        }
    }

    /// A low boundary at the field's edge, below every sight line to the stands.
    private func boundary(_ paint: Paint) {
        let centre = KartParameters.fieldCentre
        let radius = Ground.fieldEdge
        let count = 96
        for k in 0..<count {
            let a0 = Double(k) / Double(count) * 2 * Double.pi, a1 = Double(k + 1) / Double(count) * 2 * Double.pi
            let fence = box(0.2, 1.0, 1, paint)
            lay(fence, from: (centre.x.double + radius * sin(a0), centre.z.double + radius * cos(a0)),
                to: (centre.x.double + radius * sin(a1), centre.z.double + radius * cos(a1)), y: 0.5)
            layout.addChild(fence)
        }
    }

    /// Tiers in the package's bands, the garden in its own colour, and the boundary wall behind the seating.
    private func seating(_ p: StadiumParameters, skin: ResolvedSkin?) {
        let st = p.stands, garden = p.ride.garden
        let centre = KartParameters.fieldCentre
        let tiers = [Self.colour(skin, .venueTier, "front", Look.tiers[0]), Self.colour(skin, .venueTier, "middle", Look.tiers[1]),
                     Self.colour(skin, .venueTier, "back", Look.tiers[2])]
        let gardenSeat = Self.colour(skin, .venueGarden, "seat", Look.gardenSeat)
        for (r, row) in st.rows.enumerated() {
            let radius = row.radius.double, base = row.base.double
            let length = Float(2 * Double.pi * radius / Double(st.seats)) + 0.15
            for k in 0..<st.seats {
                let a = st.bearing(seat: k).double * 2 * Double.pi
                let inGarden = garden.contains(figure: k, seatsARow: st.seats)
                let platform = box(length, Float(max(0.05, base)), 4.0, inGarden ? gardenSeat : tiers[r % tiers.count])
                platform.position = SceneMapping.scene(x: centre.x.double + radius * sin(a), y: base / 2, z: centre.z.double + radius * cos(a))
                platform.orientation = SceneMapping.orientation(headingTurns: st.bearing(seat: k).double)
                layout.addChild(platform)
            }
        }
        let wallPaint = Self.colour(skin, .venueShell, "wall", Look.wall)
        if let back = st.rows.last {
            let radius = back.radius.double + RideRig.wallBehind
            let length = Float(2 * Double.pi * radius / Double(st.seats)) + 0.2
            for k in 0..<st.seats {
                let a = st.bearing(seat: k).double * 2 * Double.pi
                let wall = box(length, Float(RideRig.wallHeight), Float(RideRig.wallThickness), wallPaint)
                wall.position = SceneMapping.scene(x: centre.x.double + radius * sin(a), y: RideRig.wallHeight / 2, z: centre.z.double + radius * cos(a))
                wall.orientation = SceneMapping.orientation(headingTurns: st.bearing(seat: k).double)
                layout.addChild(wall)
            }
        }
        for t in RideRig.gardenTrees(parameters: p) { layout.addChild(StadiumEntities.tree(t)) }
    }

    /// The board's support and housing in the package's colours; its active surface is drawn elsewhere.
    private func board(_ p: StadiumParameters, skin: ResolvedSkin?, posts: Bool = true) {
        let housing = box(Float(p.jumbotronWidth.double) + 1, Float(p.jumbotronHeight.double) + 1, 1.0,
                          Self.colour(skin, .venueBoard, "housing", Paint(0.08, 0.08, 0.08)))
        housing.position = SceneMapping.scene(p.jumbotron)
        let facing = SceneMapping.orientation(headingTurns: Cameras.jumbotronHeading(parameters: p))
        housing.orientation = facing
        layout.addChild(housing)
        guard posts else { return }
        let postPaint = Self.colour(skin, .venueBoard, "post", Paint(0.25, 0.25, 0.25))
        for side in [Float(-9), Float(9)] {
            let post = box(0.8, 17, 0.8, postPaint)
            post.position = SceneMapping.scene(x: p.jumbotron.x.double, y: 8.5, z: p.jumbotron.z.double) + facing.act(SIMD3<Float>(side, 0, 0))
            layout.addChild(post)
        }
    }

    /// A fictional venue sign over the far seating with both sides' names, facing the field.
    private func identity(_ p: StadiumParameters, skin: ResolvedSkin?) {
        let banner = Self.colour(skin, .venueIdentity, "banner", Paint(0.16, 0.2, 0.36))
        let lettering = Self.colour(skin, .venueIdentity, "lettering", Paint(0.95, 0.92, 0.84))
        let name = skin?.recipe(.venueIdentity)?.string("text", "") ?? ""
        let home = skin?.recipe(.teamHome)?.string("name", "") ?? ""
        let visitor = skin?.recipe(.teamVisitor)?.string("name", "") ?? ""
        guard !name.isEmpty, let back = p.stands.rows.last else { return }
        let centre = KartParameters.fieldCentre
        let radius = back.radius.double + RideRig.wallBehind - 0.5
        // Hang the sign over the seats directly opposite the board's side of the field.
        let seat = p.stands.seats * 3 / 4
        let turns = p.stands.bearing(seat: seat).double
        let a = turns * 2 * Double.pi
        let sign = Entity()
        sign.name = "Venue sign"
        sign.position = SceneMapping.scene(x: centre.x.double + radius * sin(a), y: RideRig.wallHeight + 2.2, z: centre.z.double + radius * cos(a))
        sign.orientation = SceneMapping.orientation(headingTurns: turns)
        let board = box(22, 4.4, 0.3, banner)
        sign.addChild(board)
        for (line, text, size) in [(0, name, Float(1.6)), (1, home.isEmpty ? "" : "\(home.uppercased())  \u{00B7}  \(visitor.uppercased())", Float(0.8))]
            where !text.isEmpty {
            let mesh = MeshResource.generateText(text, extrusionDepth: 0.04, font: UIFont.boldSystemFont(ofSize: CGFloat(size)))
            let label = ModelEntity(mesh: mesh, materials: [UnlitMaterial(color: StadiumEntities.colour(lettering))])
            let width: Float = mesh.bounds.extents.x
            // Seat orientation puts local +z toward the field, which is where a text mesh faces.
            label.position = SIMD3<Float>(-width / 2, line == 0 ? 0.1 : -1.6, 0.17)
            sign.addChild(label)
        }
        layout.addChild(sign)
    }

    /// Worn cells as flat quads with ragged edges, one mesh per changed tile, above the turf and under the lines.
    private func mirrorWear(_ wear: TurfWear, context c: PortraitContext) {
        if constructed.venue {
            mirrorConstructedWear(wear, context: c)
            return
        }
        let worn = c.skin?.recipe(.effectWear)?.color("worn", Paint(0.45, 0.4, 0.22)) ?? Paint(0.45, 0.4, 0.22)
        var changed: [WearCell] = []
        for (tile, version) in wear.versions where wearVersions[tile] != version { changed.append(tile) }
        guard !changed.isEmpty else { return }
        var cellsByTile: [WearCell: [(WearCell, UInt8)]] = [:]
        let wanted = Set(changed)
        for (cell, level) in wear.levels {
            let tile = TurfWear.tile(of: cell)
            if wanted.contains(tile) { cellsByTile[tile, default: []].append((cell, level)) }
        }
        let half = Float(TurfWear.cell / 2)
        for tile in changed {
            wearVersions[tile] = wear.versions[tile]
            var batches: [TurfWear.Stage: MeshBatch] = [:]
            for (cell, level) in cellsByTile[tile] ?? [] {
                guard let stage = TurfWear.stage(level) else { continue }
                let (x, z) = TurfWear.centre(cell)
                let mid = SceneMapping.scene(x: x, y: 0.021 + Double(level) * 0.00002, z: z)
                let jitter = Float(Int(cell.x &* 73_856_093 ^ cell.z &* 19_349_663) & 7) * 0.006
                let r = half + jitter
                let quad = [mid + SIMD3<Float>(-r, 0, -r), mid + SIMD3<Float>(r, 0, -r), mid + SIMD3<Float>(r, 0, r), mid + SIMD3<Float>(-r, 0, r)]
                var batch = batches[stage] ?? MeshBatch(paint: TurfWear.paint(stage, worn: worn))
                MeshBuilder.append(polygon: quad, normal: SIMD3<Float>(0, 1, 0), into: &batch)
                batches[stage] = batch
            }
            var descriptors: [MeshDescriptor] = []
            var list: [any RealityKit.Material] = []
            for stage in [TurfWear.Stage.scuff, .worn, .backing] {
                guard let batch = batches[stage], !batch.indices.isEmpty else { continue }
                var d = MeshDescriptor(name: "wear-\(list.count)")
                d.positions = MeshBuffers.Positions(batch.positions)
                d.normals = MeshBuffers.Normals(batch.normals)
                d.primitives = .triangles(batch.indices)
                d.materials = .allFaces(UInt32(list.count))
                descriptors.append(d)
                list.append(material(batch.paint))
            }
            let entity = wearTiles[tile] ?? {
                let e = ModelEntity()
                e.name = "Wear tile \(tile.x),\(tile.z)"
                wearRoot.addChild(e)
                wearTiles[tile] = e
                return e
            }()
            if let mesh = try? MeshResource.generate(from: descriptors) {
                entity.model = ModelComponent(mesh: mesh, materials: list)
            }
        }
    }

    /// Field r2 wear: brushed and flattened pile, then backing inside a broken fringe, one mesh per changed tile.
    private func mirrorConstructedWear(_ wear: TurfWear, context c: PortraitContext) {
        var changed: [WearCell] = []
        for (tile, version) in wear.versions where wearVersions[tile] != version { changed.append(tile) }
        guard !changed.isEmpty else { return }
        var cellsByTile: [WearCell: [(WearCell, UInt8)]] = [:]
        let wanted = Set(changed)
        for (cell, level) in wear.levels {
            let tile = TurfWear.tile(of: cell)
            if wanted.contains(tile) { cellsByTile[tile, default: []].append((cell, level)) }
        }
        for tile in changed {
            wearVersions[tile] = wear.versions[tile]
            let parts = FieldGeometry.wear(cellsByTile[tile] ?? [], all: wear.levels, skin: c.skin)
            let entity = wearTiles[tile] ?? {
                let e = ModelEntity()
                e.name = "Wear tile \(tile.x),\(tile.z)"
                wearRoot.addChild(e)
                wearTiles[tile] = e
                return e
            }()
            entity.model = ConstructedModels.component(parts, name: "Wear \(tile.x),\(tile.z)")
        }
    }
}
#endif
