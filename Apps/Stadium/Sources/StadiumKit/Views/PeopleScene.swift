#if canImport(UIKit)
// RealityKit binding for people, their marks and supports, the collectible, the thought cloud and
// delivery pieces. Geometry comes from the resolved skin through the same depiction the display
// draws; entities are created once and only changed instances are updated on refresh.

import RealityKit
import simd
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame

@MainActor
final class PeopleEntities {
    let root = Entity()
    private var people: [ModelEntity] = []
    private var keys: [PersonKey?] = []
    private var frames: [PersonFrame?] = []
    private var marks: [Int: ModelEntity] = [:]
    private var markKeys: [Int: MarkKey] = [:]
    private var bodies: [PersonKey: ModelComponent] = [:]
    /// The distant version of each Field body (chapter 19): its fine parts left out and the coarse sphere throughout. Other
    /// figures keep their one body at every distance.
    private var distantBodies: [PersonKey: ModelComponent] = [:]
    /// One fine-band switch per interactive person and per neighbour, so nobody alternates two versions frame to frame.
    private var personSwitches: [DetailSwitch] = []
    private var neighbourEntities: [ModelEntity] = []
    private var neighbourKeys: [PersonKey] = []
    private var neighbourSwitches: [DetailSwitch] = []
    private var depictions: [PersonKey: PersonDepiction] = [:]
    private var materials: [Paint: SimpleMaterial] = [:]
    private var collectible = ModelEntity()
    private var collectibleHead = ModelEntity()
    private var collectibleKey: CollectibleKey?
    private var collectibleHeads: [CollectibleKey: ModelComponent] = [:]
    /// The collectible's pedestal and body, unlit and lit: Field r2 carries the cue on the pedestal rim.
    private var collectibleBases: [Bool: ModelComponent] = [:]
    /// Where the collectible's head turns, for the bound skin.
    private var collectiblePivot: SIMD3<Float>?
    private var thought = ModelEntity()
    private var thoughtKey: ThoughtArtwork.Key?
    private var thoughtModels: [ThoughtArtwork.Key: ModelComponent] = [:]
    private var pieces: [ModelEntity] = []
    private var pieceItems: [ItemArt.ItemKind?] = []
    private var itemModels: [ItemArt.ItemKind: ModelComponent] = [:]
    private(set) var built = false
    private var bound: SessionBinding?
    private var neighbours = Entity()
    private var field = Entity()
    private var athletes: [ModelEntity] = []
    private var athleteKeys: [AthleteKey?] = []
    private var athleteBodies: [AthleteKey: ModelComponent] = [:]
    /// Back numbers and cap devices are separate children so they can drop out where they would be illegible (chapter 17).
    private var numerals: [ModelEntity] = []
    private var numeralSwitches: [DetailSwitch] = []
    /// The standing adult height the marks' projected size is judged by.
    private var figureHeight: Float = 1.832
    /// Field r2 holds cloth and skin nearly matte (chapter 19); other packages keep the Revision 1 material.
    private var matte = false
    private var numeralBodies: [NumeralKey: ModelComponent] = [:]

    struct NumeralKey: Hashable {
        var athlete: Int
        var key: AthleteKey
    }

    /// Equal keys draw identical athlete geometry; the heading only turns the entity.
    struct AthleteKey: Hashable {
        var variant: String
        var pose: FigurePoseKind
        var signal: FaceSignal
        var gaze: SIMD2<Float>
        /// The hands' part in the play (chapter 25); the step toward a catch is the frame's, not the mesh's.
        var action: AthleteAction = .none
    }

    /// A new session or package redraws every person; nothing from the previous one survives.
    struct SessionBinding: Equatable {
        var generation: Int
        var skin: String?
    }

    struct MarkKey: Equatable {
        var person: PersonKey
        var marks: [Mark]
    }

    struct CollectibleKey: Hashable {
        var signal: FaceSignal
        var lit: Bool
    }

    static let maximumPieces = StadiumPresenter.maximumDeliveries * DeliveryTiming.pieces

    private func material(_ paint: Paint) -> SimpleMaterial {
        if let m = materials[paint] { return m }
        let m = matte ? SimpleMaterial(color: StadiumEntities.colour(paint), roughness: 0.82, isMetallic: false)
            : SimpleMaterial(color: StadiumEntities.colour(paint), isMetallic: false)
        materials[paint] = m
        return m
    }

    /// One mesh descriptor per paint, all in one resource; shared by every entity with the same key.
    private func component(_ batches: [MeshBatch]) -> ModelComponent? {
        var descriptors: [MeshDescriptor] = []
        var list: [any RealityKit.Material] = []
        for batch in batches where !batch.indices.isEmpty {
            var d = MeshDescriptor(name: "batch-\(list.count)")
            d.positions = MeshBuffers.Positions(batch.positions)
            d.normals = MeshBuffers.Normals(batch.normals)
            d.primitives = .triangles(batch.indices)
            d.materials = .allFaces(UInt32(list.count))
            descriptors.append(d)
            list.append(material(batch.paint))
        }
        guard !descriptors.isEmpty, let mesh = try? MeshResource.generate(from: descriptors) else { return nil }
        return ModelComponent(mesh: mesh, materials: list)
    }

    static func rotation(_ x: SIMD3<Float>, _ y: SIMD3<Float>, _ z: SIMD3<Float>) -> simd_quatf {
        simd_quatf(simd_float3x3(columns: (x, y, z)))
    }

    func build(figures: [Figure], context c: PortraitContext) {
        guard !built else { return }
        built = true
        root.name = "People"
        for i in figures.indices {
            let person = ModelEntity()
            person.name = "Spectator \(i)"
            root.addChild(person)
            people.append(person)
            keys.append(nil)
            frames.append(nil)
            personSwitches.append(DetailSwitch())
        }
        collectible.name = "Collectible"
        collectibleHead.name = "Collectible head"
        collectible.addChild(collectibleHead)
        collectible.isEnabled = false
        root.addChild(collectible)
        thought.name = "Fan thought cloud"
        thought.isEnabled = false
        root.addChild(thought)
        for n in 0..<Self.maximumPieces {
            let piece = ModelEntity()
            piece.name = "Delivery piece \(n)"
            piece.isEnabled = false
            root.addChild(piece)
            pieces.append(piece)
            pieceItems.append(nil)
        }
    }

    /// Everything above the collar turns with the head (chapter 26), the visible neck included.
    static let headParts: Set<String> = ["doll-head", "doll-cap", "doll-glow", "doll-jaw", "doll-hair", "doll-brim", "doll-neck"]

    /// The body for a key at a switch's choice; the near body wherever there is no distant one.
    private func body(_ key: PersonKey, near: Bool) -> ModelComponent? {
        near ? bodies[key] : (distantBodies[key] ?? bodies[key])
    }

    /// Build a key's bodies once: the near one, and for Field the distant one.
    private func prepare(_ key: PersonKey, _ d: PersonDepiction, context c: PortraitContext) {
        if bodies[key] == nil { bodies[key] = component(MeshBuilder.batches(d.model, extra: c.worldSupport(d))) }
        if d.variant.figure.style == .rounded, distantBodies[key] == nil {
            distantBodies[key] = component(MeshBuilder.batches(d.model, extra: c.worldSupport(d), coarse: true))
        }
    }

    private func depiction(_ i: Int, key: PersonKey, context c: PortraitContext) -> PersonDepiction? {
        if let d = depictions[key] { return d }
        guard let d = c.depiction(i, key: key) else { return nil }
        depictions[key] = d
        return d
    }

    /// Seat everyone for the current session and package, and drop every cached appearance and mark.
    private func rebind(_ c: PortraitContext) {
        bound = SessionBinding(generation: c.presenter.generation, skin: c.skin?.digest)
        matte = ConstructedStyle(c.skin).props
        figureHeight = Float(FieldGeometry.adultHeight(c.skin))
        materials = [:]
        bodies = [:]
        distantBodies = [:]
        depictions = [:]
        collectibleHeads = [:]
        collectibleBases = [:]
        collectiblePivot = nil
        collectibleKey = nil
        thoughtModels = [:]
        thoughtKey = nil
        itemModels = [:]
        for n in pieceItems.indices { pieceItems[n] = nil }
        for (_, e) in marks { e.removeFromParent() }
        marks = [:]
        markKeys = [:]
        // Decorative neighbours: static, seated beside their group's member, sharing cached bodies.
        neighbours.removeFromParent()
        neighbours = Entity()
        neighbours.name = "Neighbours"
        root.addChild(neighbours)
        neighbourEntities = []
        neighbourKeys = []
        for companion in c.venue.companions {
            let (person, frame) = c.depiction(companion)
            let key = PersonKey(variant: person.variant.id, accommodation: .seat, state: person.state, holding: false)
            prepare(key, person, context: c)
            let e = ModelEntity()
            e.name = "Neighbour \(companion.id.group).\(companion.id.position)"
            e.model = body(key, near: false)
            e.position = frame.origin
            e.orientation = Self.rotation(frame.right, frame.up, frame.back)
            neighbours.addChild(e)
            neighbourEntities.append(e)
            neighbourKeys.append(key)
        }
        neighbourSwitches = Array(repeating: DetailSwitch(), count: neighbourEntities.count)
        // The field population for this package.
        field.removeFromParent()
        field = Entity()
        field.name = "Field population"
        root.addChild(field)
        athletes = c.field.athletes.map { a in
            let e = ModelEntity()
            e.name = a.name
            return e
        }
        for e in athletes { field.addChild(e) }
        athleteKeys = Array(repeating: nil, count: athletes.count)
        athleteBodies = [:]
        numeralBodies = [:]
        numerals = athletes.map { athlete in
            let e = ModelEntity()
            e.name = "\(athlete.name) number"
            athlete.addChild(e)
            return e
        }
        numeralSwitches = Array(repeating: DetailSwitch(), count: numerals.count)
        for i in people.indices {
            keys[i] = nil
            people[i].model = nil
            if i < personSwitches.count { personSwitches[i] = DetailSwitch() }
            frames[i] = c.frame(i)
            if let frame = frames[i] {
                people[i].position = frame.origin
                people[i].orientation = Self.rotation(frame.right, frame.up, frame.back)
                people[i].isEnabled = true
            } else {
                people[i].isEnabled = false
            }
        }
        collectible.model = collectibleBase(false, context: c)
    }

    private func collectibleBase(_ lit: Bool, context c: PortraitContext) -> ModelComponent? {
        if let m = collectibleBases[lit] { return m }
        let look = CollectibleArt.art(c.skin)
        let base = CollectibleArt.model(style: look.style, body: look.body, head: look.head, cap: look.cap, lit: look.lit, signal: .happy,
                                        tilt: 0, isLit: lit, built: CollectibleArt.constructed(c.skin, lit: lit))
        let m = component(MeshBuilder.batches(base.parts.filter { $0.name.hasPrefix("doll-") && !Self.headParts.contains($0.name) }))
        collectibleBases[lit] = m
        return m
    }

    func mirror(snapshot s: StadiumSnapshot, context c: PortraitContext) {
        let binding = SessionBinding(generation: c.presenter.generation, skin: c.skin?.digest)
        if bound != binding { rebind(c) }
        for i in people.indices where frames[i] != nil {
            guard let key = c.key(i, snapshot: s) else { continue }
            if keys[i] != key {
                keys[i] = key
                if bodies[key] == nil || distantBodies[key] == nil, let d = depiction(i, key: key, context: c) { prepare(key, d, context: c) }
                people[i].model = body(key, near: i < personSwitches.count && personSwitches[i].shown)
            }
            mirrorMarks(i, key: key, context: c)
        }
        mirrorCollectible(snapshot: s, context: c)
        mirrorThought(snapshot: s, context: c)
        mirrorDeliveries(snapshot: s, context: c)
        mirrorField(snapshot: s, context: c)
    }

    /// Athletes follow the core's ball and call; runners show only on occupied bases.
    private func mirrorField(snapshot s: StadiumSnapshot, context c: PortraitContext) {
        for i in athletes.indices where i < c.field.athletes.count {
            let visible = c.field.isVisible(i, snapshot: s)
            athletes[i].isEnabled = visible
            guard visible else { continue }
            let state = c.field.state(i, snapshot: s)
            let key = AthleteKey(variant: c.field.athletes[i].variant.id, pose: state.pose, signal: state.signal, gaze: state.gaze,
                                 action: state.action)
            if athleteKeys[i] != key {
                athleteKeys[i] = key
                if athleteBodies[key] == nil {
                    let d = c.field.depiction(i, state: state)
                    athleteBodies[key] = component(MeshBuilder.batches(d.model, extra: c.field.equipment(i, d, skin: c.skin)))
                }
                athletes[i].model = athleteBodies[key]
                if i < numerals.count, c.field.hasMarks(i) {
                    let nk = NumeralKey(athlete: i, key: key)
                    if numeralBodies[nk] == nil {
                        let d = c.field.depiction(i, state: state)
                        numeralBodies[nk] = component(MeshBuilder.batches(c.field.marks(i, d)))
                    }
                    numerals[i].model = numeralBodies[nk]
                }
            }
            let frame = c.field.frame(i, state: state)
            athletes[i].position = frame.origin
            athletes[i].orientation = Self.rotation(frame.right, frame.up, frame.back)
        }
    }

    /// Marks are children of their person, rebuilt only when that person's pose or marks change.
    private func mirrorMarks(_ i: Int, key: PersonKey, context c: PortraitContext) {
        let list = c.presenter.residue.marks(for: i)
        if list.isEmpty {
            if let e = marks.removeValue(forKey: i) { e.removeFromParent() }
            markKeys[i] = nil
            return
        }
        let mk = MarkKey(person: key, marks: list)
        guard markKeys[i] != mk, let d = depiction(i, key: key, context: c) else { return }
        markKeys[i] = mk
        let style = c.markStyle
        var batches: [Condiment: MeshBatch] = [:]
        for m in style.arranged(list) {
            guard let place = FigureAnchoring.mark(m, model: d.model, recipe: d.variant.figure, skeleton: d.skeleton) else { continue }
            let outline = style.outline(m).map { place.centre + place.ax * $0.x + place.ay * $0.y }
            var batch = batches[m.condiment] ?? MeshBatch(paint: style.paint(m.condiment))
            MeshBuilder.append(polygon: outline, normal: place.az, into: &batch)
            batches[m.condiment] = batch
        }
        let entity = marks[i] ?? {
            let e = ModelEntity()
            e.name = "Marks \(i)"
            people[i].addChild(e)
            marks[i] = e
            return e
        }()
        entity.model = component(Condiment.allCases.compactMap { batches[$0] })
    }

    private func mirrorCollectible(snapshot s: StadiumSnapshot, context c: PortraitContext) {
        guard let inc = RideRig.crewDoll(s), c.holdsCollectible(inc.figure, snapshot: s), let personKey = c.key(inc.figure, snapshot: s),
              let person = depiction(inc.figure, key: personKey, context: c), let placed = c.frame(inc.figure) else {
            collectible.isEnabled = false
            return
        }
        collectible.isEnabled = true
        collectible.position = PortraitContext.collectibleBase(person, frame: placed)
        collectible.orientation = Self.rotation(placed.right, placed.up, placed.back)
        // Without flashes, the collectible keeps a steady lit cue while the request is live. The miniature carries
        // its holder's resolved signal (chapter 26), so it changes only when the holder's activity does.
        let lit = s.ride.lit || (c.reducedMotion && RideRig.live(s) != nil)
        let key = CollectibleKey(signal: personKey.state.signal, lit: lit)
        if collectibleKey != key {
            collectibleKey = key
            collectible.model = collectibleBase(key.lit, context: c)
            if collectibleHeads[key] == nil {
                let look = CollectibleArt.art(c.skin)
                let model = CollectibleArt.model(style: look.style, body: look.body, head: look.head, cap: look.cap, lit: look.lit,
                                                 signal: key.signal, tilt: 0, isLit: key.lit, built: CollectibleArt.constructed(c.skin, lit: key.lit))
                let head = FigureModel(parts: model.parts.filter { Self.headParts.contains($0.name) && $0.name != "doll-glow" || $0.name == "pupil" },
                                       face: model.face)
                collectibleHeads[key] = component(MeshBuilder.batches(head))
            }
            collectibleHead.model = collectibleHeads[key]
        }
        // The head, face, hair and cap turn together about the collar: the study's tilt from the hand lift, read
        // from the simulation tick so a cut never restarts it; upright under reduced motion.
        let pivot: SIMD3<Float> = collectiblePivot ?? CollectibleArt.pivot(CollectibleArt.constructed(c.skin, lit: false))
        collectiblePivot = pivot
        let tilt: Float = c.reducedMotion ? 0 : CollectibleArt.tilt(ticksSinceLift: s.tick - inc.beep)
        let q = simd_quatf(angle: tilt, axis: SIMD3<Float>(0, 0, 1))
        collectibleHead.orientation = q
        collectibleHead.position = pivot - q.act(pivot)
    }

    private func mirrorThought(snapshot s: StadiumSnapshot, context c: PortraitContext) {
        guard let inc = RideRig.crewDoll(s), let frame = inc.thought(at: s.tick), let key = c.key(inc.figure, snapshot: s),
              let d = depiction(inc.figure, key: key, context: c), let placed = c.frame(inc.figure) else {
            thought.isEnabled = false
            return
        }
        let k = ThoughtArtwork.Key(frame)
        if thoughtKey != k {
            thoughtKey = k
            if thoughtModels[k] == nil {
                var batches: [MeshBatch] = []
                for (layer, shape) in ThoughtCloud.shapes(for: k, style: c.thoughtStyle, palette: c.thoughtPalette).enumerated() {
                    var batch = MeshBatch(paint: shape.paint)
                    let z = Float(layer) * 0.002
                    MeshBuilder.append(polygon: shape.points.map { SIMD3<Float>($0.x, $0.y, z) }, normal: SIMD3<Float>(0, 0, 1), into: &batch)
                    batches.append(batch)
                }
                thoughtModels[k] = unlit(batches)
            }
            thought.model = thoughtModels[k]
        }
        thought.isEnabled = thought.model != nil
        thought.position = placed.world(d.anchors.thought)
    }

    /// Cloud layers draw unlit so the fill reads the same from every side of the bowl.
    private func unlit(_ batches: [MeshBatch]) -> ModelComponent? {
        var descriptors: [MeshDescriptor] = []
        var list: [any RealityKit.Material] = []
        for batch in batches where !batch.indices.isEmpty {
            var d = MeshDescriptor(name: "layer-\(list.count)")
            d.positions = MeshBuffers.Positions(batch.positions)
            d.normals = MeshBuffers.Normals(batch.normals)
            d.primitives = .triangles(batch.indices)
            d.materials = .allFaces(UInt32(list.count))
            descriptors.append(d)
            list.append(UnlitMaterial(color: StadiumEntities.colour(batch.paint)))
        }
        guard !descriptors.isEmpty, let mesh = try? MeshResource.generate(from: descriptors) else { return nil }
        return ModelComponent(mesh: mesh, materials: list)
    }

    private func itemModel(_ kind: ItemArt.ItemKind, context c: PortraitContext) -> ModelComponent? {
        if let m = itemModels[kind] { return m }
        let m: ModelComponent?
        if ConstructedStyle(c.skin).props {
            // Field r2: the library's item with its finishes, at the world's far detail (chapters 18 and 19).
            let prop: FieldGeometry.Prop = kind == .hotDog ? .hotDog : (kind == .bun ? .bun : .mustard)
            m = ConstructedModels.component(FieldGeometry.prop(prop, skin: c.skin), name: "Item")
        } else {
            m = component(MeshBuilder.batches(c.items.parts(kind)))
        }
        itemModels[kind] = m
        return m
    }

    private func mirrorDeliveries(snapshot s: StadiumSnapshot, context c: PortraitContext) {
        var used = 0
        for d in c.presenter.deliveries {
            let views = c.presenter.pieces(d)
            var recipient: PersonDepiction?
            var frame: PersonFrame?
            if let r = d.recipient, let key = c.key(r, snapshot: s) {
                recipient = depiction(r, key: key, context: c)
                frame = c.frame(r)
            }
            let kind = ItemArt.ItemKind(d.item)
            for (_, place) in DeliveryArt.placements(d, pieces: views, recipient: recipient, frame: frame, reducedMotion: c.reducedMotion)
                where used < pieces.count {
                let piece = pieces[used]
                if pieceItems[used] != kind {
                    pieceItems[used] = kind
                    piece.model = itemModel(kind, context: c)
                }
                piece.position = place.centre
                piece.orientation = Self.rotation(place.ax, place.ay, place.az)
                piece.isEnabled = true
                used += 1
            }
        }
        for n in used..<pieces.count where pieces[n].isEnabled { pieces[n].isEnabled = false }
    }

    func place(_ pinhole: PinholeCamera, displayPixels: Float) {
        // Spectators and neighbours swap to their distant bodies below the fine band, each with its own hysteresis.
        func pixels(_ e: Entity) -> Float {
            DetailBands.pixels(length: figureHeight, distance: simd_distance(pinhole.position, e.position(relativeTo: nil)),
                               fieldOfViewDegrees: pinhole.fieldOfViewDegrees, displayPixels: displayPixels)
        }
        for i in people.indices where i < personSwitches.count && people[i].isEnabled {
            guard let key = keys[i] else { continue }
            let near = personSwitches[i].shown
            if personSwitches[i].update(pixels: pixels(people[i])) != near { people[i].model = body(key, near: !near) }
        }
        for (n, e) in neighbourEntities.enumerated() where n < neighbourSwitches.count && n < neighbourKeys.count {
            let near = neighbourSwitches[n].shown
            if neighbourSwitches[n].update(pixels: pixels(e)) != near { e.model = body(neighbourKeys[n], near: !near) }
        }
        for (i, numeral) in numerals.enumerated() where i < athletes.count && i < numeralSwitches.count {
            let distance = simd_distance(pinhole.position, athletes[i].position(relativeTo: nil))
            let size = DetailBands.pixels(length: figureHeight, distance: distance, fieldOfViewDegrees: pinhole.fieldOfViewDegrees,
                                          displayPixels: displayPixels)
            numeral.isEnabled = numeralSwitches[i].update(pixels: size)
        }
        guard thought.isEnabled else { return }
        let plane = RideRig.billboard(thought.position, toward: pinhole.position)
        let toward: SIMD3<Float> = simd_cross(plane.right, plane.up)
        thought.orientation = Self.rotation(plane.right, plane.up, toward)
    }
}
#endif
