// Field Revision 2 geometry from the portable FieldConstruction library (DD-F2). The library turns the accepted
// measurements and the package's study values into triangles grouped by material slot; this file gathers those
// inputs and copies the slots out. Nothing here touches the simulation: every input is a parameter value, a
// presentation layout or the presenter's wear grid.

import Foundation
import FieldConstruction
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame

/// How a constructed slot is lit; mirrors fc_finish.
enum ConstructedFinish: Int, Sendable {
    case matte = 0, satin, gloss, metal, glass, emissive, brushed
}

/// One material slot of a constructed mesh, in the builder's frame.
struct ConstructedPart: Equatable, Sendable {
    var slot: Int
    var name: String
    var finish: ConstructedFinish
    var paint: Paint
    var positions: [SIMD3<Float>] = []
    var normals: [SIMD3<Float>] = []
    var indices: [UInt32] = []

    var triangleCount: Int { indices.count / 3 }
}

/// Named numbers for one build: accepted measurements first, then the package's study values.
final class ConstructionParameters {
    fileprivate let raw: OpaquePointer?

    init() { raw = fc_params_create() }
    deinit { fc_params_destroy(raw) }

    func set(_ key: String, _ value: Double) {
        guard value.isFinite else { return }
        key.withCString { fc_params_set(raw, $0, value) }
    }

    func value(_ key: String, _ fallback: Double) -> Double {
        key.withCString { fc_params_get(raw, $0, fallback) }
    }

    /// Every number in a recipe's `size` object, keyed by the library's parameter names.
    func apply(_ recipe: SkinRecipe?) {
        guard let recipe else { return }
        for (key, value) in recipe.object("size") {
            if let n = value.number { set(key, n) }
        }
    }
}

/// Which packages are built by the library: a recipe opts in with the "constructed" pattern.
struct ConstructedStyle: Equatable, Sendable {
    var venue: Bool
    var ride: Bool
    /// Hand props, the ball, the phone shell and the collectible (chapter 18).
    var props: Bool

    init(_ skin: ResolvedSkin?) {
        venue = skin?.recipe(.venueShell)?.string("pattern", "") == "constructed"
        ride = skin?.recipe(.rideVehicle)?.string("pattern", "") == "constructed"
        props = skin?.recipe(.propHotDog)?.string("pattern", "") == "constructed"
    }

    static let none = ConstructedStyle(nil)
}

enum FieldGeometry {
    static var slotCount: Int { Int(fc_slot_count()) }

    static func slotName(_ slot: Int) -> String {
        guard let name = fc_slot_name(Int32(slot)) else { return "" }
        return String(cString: name)
    }

    static func defaultPaint(_ slot: Int) -> Paint {
        var rgb: [Float] = [0, 0, 0]
        rgb.withUnsafeMutableBufferPointer { fc_slot_default_color(Int32(slot), $0.baseAddress) }
        return Paint(Double(rgb[0]), Double(rgb[1]), Double(rgb[2]))
    }

    static func finish(_ slot: Int) -> ConstructedFinish {
        ConstructedFinish(rawValue: Int(fc_slot_finish(Int32(slot)).rawValue)) ?? .matte
    }

    /// Run one builder and copy every non-empty slot out, coloured from the given recipes by slot name.
    static func parts(colours: [SkinRecipe?], _ build: (OpaquePointer?) -> Void) -> [ConstructedPart] {
        let mesh = fc_mesh_create()
        defer { fc_mesh_destroy(mesh) }
        build(mesh)
        var out: [ConstructedPart] = []
        for slot in 0..<slotCount {
            let vertices = Int(fc_mesh_vertex_count(mesh, Int32(slot)))
            let count = Int(fc_mesh_index_count(mesh, Int32(slot)))
            guard vertices > 0, count > 0, let p = fc_mesh_positions(mesh, Int32(slot)), let n = fc_mesh_normals(mesh, Int32(slot)),
                  let i = fc_mesh_indices(mesh, Int32(slot)) else { continue }
            let name = slotName(slot)
            var paint = defaultPaint(slot)
            for recipe in colours {
                if let r = recipe, let chosen = SkinRecipe.paint(r.object("colors")[name]) { paint = chosen; break }
            }
            var part = ConstructedPart(slot: slot, name: name, finish: finish(slot), paint: paint)
            part.positions.reserveCapacity(vertices)
            part.normals.reserveCapacity(vertices)
            for v in 0..<vertices {
                part.positions.append(SIMD3<Float>(p[3 * v], p[3 * v + 1], p[3 * v + 2]))
                part.normals.append(SIMD3<Float>(n[3 * v], n[3 * v + 1], n[3 * v + 2]))
            }
            part.indices = Array(UnsafeBufferPointer(start: i, count: count))
            out.append(part)
        }
        return out
    }

    // MARK: Inputs from the accepted build

    /// A, the standing adult study height (chapter 15), from the package's first adult build.
    static func adultHeight(_ skin: ResolvedSkin?) -> Double {
        let adults = skin?.people[.spectatorAdult] ?? []
        guard let adult = adults.first(where: { $0.id.contains("adult-cap") }) ?? adults.first else { return 1.832 }
        let b = adult.figure.build
        return Double(b.standingHeads * b.head)
    }

    /// The accepted measurements every venue build starts from (Records/Field/survey.json).
    static func venueParameters(_ p: StadiumParameters, kart: KartParameters, skin: ResolvedSkin?) -> ConstructionParameters {
        let q = ConstructionParameters()
        q.set("field.cx", KartParameters.fieldCentre.x.double)
        q.set("field.cz", KartParameters.fieldCentre.z.double)
        q.set("field.edge", Ground.fieldEdge)
        q.set("field.moundZ", SceneMapping.mound.z)
        // The mound's plateau meets the accepted rubber, where the pitcher's feet are set (chapter 25).
        q.set("field.moundY", SceneMapping.mound.y)
        q.set("route.radius", p.ride.ringRadius.double)
        q.set("route.half", kart.roadHalf.double)
        let st = p.stands
        q.set("rows", Double(st.rows.count))
        for (i, row) in st.rows.enumerated() {
            q.set("row\(i).radius", row.radius.double)
            q.set("row\(i).floor", row.base.double)
        }
        q.set("seats", Double(st.seats))
        q.set("start", st.start.double)
        q.set("aisle.every", Double(VenueLayout.aisleEvery))
        q.set("aisle.half", Double(VenueLayout.aisleHalfWidth))
        q.set("seat.pitch", Double(VenueLayout.seatPitch))
        let bays = CrowdCast.accessibleSeats
        q.set("bay.count", Double(bays.count))
        for (i, seat) in bays.enumerated() { q.set("bay\(i).seat", Double(seat)) }
        q.set("bay.clear", Double(VenueLayout.bayClear))
        q.set("bay.rightward", Double(VenueLayout.rightward(st)))
        q.set("garden.first", Double(p.ride.garden.firstSeat))
        q.set("garden.seats", Double(p.ride.garden.seats))
        q.set("A", adultHeight(skin))
        q.set("board.x", p.jumbotron.x.double)
        q.set("board.y", p.jumbotron.y.double)
        q.set("board.z", p.jumbotron.z.double)
        q.set("board.width", p.jumbotronWidth.double)
        q.set("board.height", p.jumbotronHeight.double)
        q.set("board.facing", Cameras.jumbotronHeading(parameters: p))
        // The home club's name for the clubhouse lettering, as character codes (chapter 17's large treatment).
        let name = (skin?.recipe(.teamHome)?.string("name", "") ?? "").uppercased()
        let letters = Array(name.unicodeScalars.filter { $0.isASCII }.prefix(40))
        q.set("fascia.text.length", Double(letters.count))
        for (i, letter) in letters.enumerated() { q.set("fascia.text.\(i)", Double(letter.value)) }
        // Study values from the package last, so a package can refit any of them.
        for role in [SkinRole.venueShell, .venueTier, .venueSeat, .venueAisle, .venueAccessibleBay, .venueGarden, .surfaceTurf, .venueBoard] {
            q.apply(skin?.recipe(role))
        }
        return q
    }

    static func venueColours(_ skin: ResolvedSkin?) -> [SkinRecipe?] {
        [SkinRole.venueShell, .venueTier, .venueSeat, .venueAisle, .venueAccessibleBay, .venueGarden, .venueIdentity, .venueBoard, .teamHome,
         .surfaceTurf, .surfaceDirt, .surfaceLine, .surfaceBase, .surfaceBoundary].map { skin?.recipe($0) }
    }

    /// The static venue in scene coordinates.
    static func venue(_ p: StadiumParameters, kart: KartParameters, skin: ResolvedSkin?) -> [ConstructedPart] {
        let q = venueParameters(p, kart: kart, skin: skin)
        return parts(colours: venueColours(skin)) { fc_build_venue($0, q.raw) }
    }

    /// The board housing in board-local coordinates: x along the active width, y up, z toward the viewer, origin at
    /// the centre of the active plane (which it never covers).
    static func board(_ p: StadiumParameters, kart: KartParameters, skin: ResolvedSkin?) -> [ConstructedPart] {
        let q = venueParameters(p, kart: kart, skin: skin)
        return parts(colours: venueColours(skin)) { fc_build_board($0, q.raw) }
    }

    /// Every occupied seat of this session: members and their neighbours on their fitted contacts.
    static func occupiedSeats(_ c: PortraitContext) -> [fc_seat] {
        var seats: [fc_seat] = []
        for i in c.figures.indices {
            guard let member = c.cast.member(i), let frame = c.frame(i) else { continue }
            let contact = FigureRig.seatHeight(member.variant.figure.build, headHeight: c.headHeight, style: member.variant.figure.style)
            let o = SceneMapping.stadium(frame.origin)
            let wheel = member.accommodation == .wheelchair
            seats.append(fc_seat(x: Float(o.x), floor: Float(o.y) - contact, z: Float(o.z), heading: 0, contact: contact, kind: wheel ? 2 : 1))
        }
        for companion in c.venue.companions {
            let (person, frame) = c.depiction(companion)
            let contact = person.skeleton.seatHeight
            let o = SceneMapping.stadium(frame.origin)
            seats.append(fc_seat(x: Float(o.x), floor: Float(o.y) - contact, z: Float(o.z), heading: 0, contact: contact, kind: 1))
        }
        return seats
    }

    /// Chairs along every row for this session's layout, in scene coordinates.
    static func seating(_ c: PortraitContext, kart: KartParameters) -> [ConstructedPart] {
        let q = venueParameters(c.parameters, kart: kart, skin: c.skin)
        let seats = occupiedSeats(c)
        // The seat-end plates carry the home club's colours.
        let colours = [c.skin?.recipe(.venueSeat), c.skin?.recipe(.supportSeat), c.skin?.recipe(.teamHome)]
        return parts(colours: colours) { mesh in
            seats.withUnsafeBufferPointer { fc_build_seating(mesh, q.raw, $0.baseAddress, Int32($0.count)) }
        }
    }

    /// One tile of worn turf: the accepted levels, staged by the accepted thresholds, with fringe sides.
    static func wear(_ cells: [(WearCell, UInt8)], all levels: [WearCell: UInt8], skin: ResolvedSkin?) -> [ConstructedPart] {
        func rank(_ level: UInt8) -> UInt8 {
            switch TurfWear.stage(level) {
            case .scuff: 1
            case .worn: 2
            case .backing: 3
            case nil: 0
            }
        }
        var input: [fc_wear_cell] = []
        input.reserveCapacity(cells.count)
        let half = Float(TurfWear.cell / 2)
        for (cell, level) in cells {
            let stage = rank(level)
            guard stage > 0 else { continue }
            var open: UInt8 = 0
            let sides: [(Int32, Int32, UInt8)] = [(-1, 0, 1), (1, 0, 2), (0, -1, 4), (0, 1, 8)]
            for (dx, dz, bit) in sides {
                let neighbour = WearCell(x: cell.x &+ dx, z: cell.z &+ dz)
                if rank(levels[neighbour] ?? 0) < stage { open |= bit }
            }
            let (x, z) = TurfWear.centre(cell)
            let seed = UInt32(truncatingIfNeeded: Int(cell.x) &* 73_856_093 ^ Int(cell.z) &* 19_349_663)
            input.append(fc_wear_cell(x: Float(x), z: Float(z), half: half, stage: stage, open: open, seed: seed))
        }
        let q = ConstructionParameters()
        q.apply(skin?.recipe(.effectWear))
        let cellsIn = input
        return parts(colours: [skin?.recipe(.effectWear), skin?.recipe(.surfaceTurf)]) { mesh in
            cellsIn.withUnsafeBufferPointer { fc_build_wear(mesh, q.raw, $0.baseAddress, Int32($0.count)) }
        }
    }

    // MARK: Ride

    /// The accepted cart measurements (BullpenCartParameters) plus the package's study values.
    static func rideParameters(_ p: StadiumParameters, skin: ResolvedSkin?) -> ConstructionParameters {
        let q = ConstructionParameters()
        let h = p.ride.bullpenCart
        q.set("car.wheelBack", h.wheelBack.double)
        q.set("car.wheelFront", h.wheelFront.double)
        q.set("car.wheelSide", h.wheelSide.double)
        q.set("car.wheelRadius", h.wheelRadius.double)
        q.set("car.wheelHeight", h.wheelHeight.double)
        q.set("car.rideHeight", Double(StadiumRideFit.rideHeight))
        q.set("car.pipeBack", h.pipeBack.double)
        q.set("car.pipeSide", h.pipeSide.double)
        q.set("car.pipeHeight", h.pipeHeight.double)
        q.set("car.driverRadius", Double(FlameMascot.radius))
        q.set("mount.height", p.muzzleHeight.double - 0.15)
        for role in [SkinRole.rideVehicle, .rideWheel, .rideOutlet, .rideDeliveryMount] { q.apply(skin?.recipe(role)) }
        return q
    }

    static func rideColours(_ skin: ResolvedSkin?) -> [SkinRecipe?] {
        [SkinRole.rideVehicle, .rideWheel, .rideOutlet, .rideDeliveryMount].map { skin?.recipe($0) }
    }

    static func car(_ p: StadiumParameters, skin: ResolvedSkin?) -> [ConstructedPart] {
        let q = rideParameters(p, skin: skin)
        return parts(colours: rideColours(skin)) { fc_build_car($0, q.raw) }
    }

    /// The fine paint detail shown only at close range: insignia crescents and the two detached drops.
    static func carDetail(_ p: StadiumParameters, skin: ResolvedSkin?) -> [ConstructedPart] {
        let q = rideParameters(p, skin: skin)
        q.set("car.part", 1)
        return parts(colours: rideColours(skin)) { fc_build_car($0, q.raw) }
    }

    static func wheel(_ p: StadiumParameters, skin: ResolvedSkin?) -> [ConstructedPart] {
        let q = rideParameters(p, skin: skin)
        return parts(colours: rideColours(skin)) { fc_build_wheel($0, q.raw) }
    }

    /// Part 0: housing, column and Whaley's cradle (turret-local); part 1: the barrel about its pivot.
    static func mount(_ p: StadiumParameters, skin: ResolvedSkin?, part: Int) -> [ConstructedPart] {
        let q = rideParameters(p, skin: skin)
        return parts(colours: rideColours(skin)) { fc_build_mount($0, q.raw, Int32(part)) }
    }

    /// The service fitting's measurements (chapter 28): the strut's pivots and stages, from the accepted mount height.
    static func fitting(_ p: StadiumParameters, skin: ResolvedSkin?) -> fc_fitting {
        let q = rideParameters(p, skin: skin)
        return fc_mount_fitting(q.raw, 0)
    }
}

/// The accepted ride height of the cart body above its wheel centres (StadiumScene places the body there).
enum StadiumRideFit {
    static let rideHeight: Float = 0.25
}

// MARK: Props (chapter 18)

extension FieldGeometry {
    /// The library's props, in fc_prop order.
    enum Prop: Int32, CaseIterable, Sendable {
        case hotDog = 0, bun, mustard, ball, glove, bat, collectibleBody, collectibleHead, phone
    }

    /// The recipes a prop takes its colours from, by slot name: its own role, the food's, then the home club's.
    static func propColours(_ prop: Prop, skin: ResolvedSkin?) -> [SkinRecipe?] {
        let own: SkinRole
        switch prop {
        case .hotDog: own = .propHotDog
        case .bun: own = .propBun
        case .mustard: own = .propMustard
        case .ball: own = .propBall
        case .glove: own = .propGlove
        case .bat: own = .propBat
        case .collectibleBody, .collectibleHead: own = .propCollectible
        case .phone: own = .propPhone
        }
        return [skin?.recipe(own), skin?.recipe(.propHotDog), skin?.recipe(.teamHome)]
    }

    private static func propParameters(unit: Double?, detail: Int, lit: Bool, rings: Int, segments: Int) -> ConstructionParameters {
        let q = ConstructionParameters()
        if let unit { q.set("prop.unit", unit) }
        q.set("prop.detail", Double(detail))
        q.set("collectible.lit", lit ? 1 : 0)
        q.set("prop.rings", Double(rings))
        q.set("prop.segments", Double(segments))
        return q
    }

    static func partName(_ p: fc_part) -> String {
        var name = p.name
        return withUnsafeBytes(of: &name) { bytes in String(decoding: bytes.prefix(while: { $0 != 0 }), as: UTF8.self) }
    }

    /// A prop's primitives as figure parts in the prop's own frame, painted from the package by slot name. Close-ups
    /// project them; props carried by a figure join its mesh. Names ending in "~" are chain links drawn without outlines.
    static func propParts(_ prop: Prop, skin: ResolvedSkin?, unit: Double? = nil, detail: Int = 0, lit: Bool = false) -> [FigurePart] {
        let q = propParameters(unit: unit, detail: detail, lit: lit, rings: 8, segments: 14)
        let count = Int(fc_prop_parts(prop.rawValue, q.raw, nil, 0))
        guard count > 0 else { return [] }
        var raw = [fc_part](repeating: fc_part(), count: count)
        let written = raw.withUnsafeMutableBufferPointer { fc_prop_parts(prop.rawValue, q.raw, $0.baseAddress, Int32(count)) }
        let colours = propColours(prop, skin: skin)
        var paints: [Int32: Paint] = [:]
        var out: [FigurePart] = []
        for p in raw.prefix(min(count, Int(written))) {
            let paint: Paint
            if let known = paints[p.slot] {
                paint = known
            } else {
                let name = slotName(Int(p.slot))
                var chosen = defaultPaint(Int(p.slot))
                for recipe in colours {
                    if let r = recipe, let found = SkinRecipe.paint(r.object("colors")[name]) { chosen = found; break }
                }
                paints[p.slot] = chosen
                paint = chosen
            }
            out.append(FigurePart(name: partName(p), shape: p.shape == 1 ? .box : .ellipsoid,
                                  centre: SIMD3<Float>(p.centre.0, p.centre.1, p.centre.2),
                                  ax: SIMD3<Float>(p.ax.0, p.ax.1, p.ax.2), ay: SIMD3<Float>(p.ay.0, p.ay.1, p.ay.2),
                                  az: SIMD3<Float>(p.az.0, p.az.1, p.az.2), radii: SIMD3<Float>(p.radii.0, p.radii.1, p.radii.2), paint: paint))
        }
        return out
    }

    /// The same prop tessellated by the library, for RealityKit models that keep the slots' finishes. The world sees
    /// props small, so the defaults are the far detail and a coarse tessellation (chapter 19's bands).
    static func prop(_ prop: Prop, skin: ResolvedSkin?, unit: Double? = nil, detail: Int = 1, lit: Bool = false, rings: Int = 6,
                     segments: Int = 10) -> [ConstructedPart] {
        let q = propParameters(unit: unit, detail: detail, lit: lit, rings: rings, segments: segments)
        return parts(colours: propColours(prop, skin: skin)) { fc_build_prop($0, prop.rawValue, q.raw) }
    }
}

// MARK: Distance treatment (chapter 19, DD-K2)

/// Chapter 19's authoring bands, judged by an object's longest projected dimension in physical display pixels in the
/// final picture. The study cutoffs are kept.
enum DetailBands {
    /// Under this, stitching, tread grooves, isolated paint drops and small lettering merge into larger marks.
    static let coarse: Float = 24
    /// From this size: authored contour, fitted grips, recognizable emblems, readable expression, finish differences.
    static let fine: Float = 96
    /// The accepted ride view on iPhone in portrait, 844 points at 3x: the reference where a view's own size is unknown.
    static let referenceDisplayPixels: Float = 2532
    /// Physical pixels per feed pixel on the stadium display's smaller rendition: the board's active plane at its
    /// smallest in the accepted ride view, 75 points tall at 146 m (Records/Field/reviews/qualify/feed.txt). The feed
    /// keeps this one scale, so neither a board zoom nor the lap changes what it shows.
    static let feedScale: Float = 0.835

    /// The longest projected dimension, in physical pixels, of an object `length` metres across at `distance` metres,
    /// through a lens whose full vertical angle is `fieldOfViewDegrees`, in a picture `displayPixels` tall.
    static func pixels(length: Float, distance: Float, fieldOfViewDegrees: Float, displayPixels: Float) -> Float {
        let tanHalf = Float(tan(Double(fieldOfViewDegrees) * Double.pi / 360))
        guard distance > 0.001, tanHalf > 0 else { return .greatestFiniteMagnitude }
        return length * displayPixels / (2 * distance * tanHalf)
    }
}

/// A detail switch with a band either side of its cutoff, so a view hovering at the boundary never alternates two
/// versions frame to frame (chapter 19: delay a switch if consecutive frames would alternate). Every Field r2 detail
/// transition uses one: the car's fine paint, the athletes' numbers and cap devices, the display ball's seams.
struct DetailSwitch: Equatable, Sendable {
    /// The projected size, in physical pixels, from which the detail shows.
    let cutoff: Float
    /// The fraction either side of the cutoff where the previous choice holds.
    let band: Float
    private(set) var shown = false

    init(cutoff: Float = DetailBands.fine, band: Float = 0.06) {
        self.cutoff = cutoff
        self.band = band
    }

    /// A switch whose first frame decides by the cutoff alone, as after a camera cut.
    init(cutoff: Float, startingAt pixels: Float) {
        self.init(cutoff: cutoff)
        shown = pixels >= cutoff
    }

    /// Whether the detail shows at this projected size, given whether it showed on the previous frame.
    mutating func update(pixels: Float) -> Bool {
        if shown {
            if pixels < cutoff * (1 - band) { shown = false }
        } else if pixels > cutoff * (1 + band) {
            shown = true
        }
        return shown
    }
}

/// The stadium display's detail switches. The display draws its coverage from the snapshot every frame, so the session
/// keeps the previous frame's choices here: one per athlete for marks, one for the ball's seams. Drawing runs on the main
/// thread only.
final class FeedDetail: @unchecked Sendable {
    static let ballSeams = -1
    private var shot: Int?
    private var switches: [Int: DetailSwitch] = [:]

    /// Begin a frame of program `shot`. A cut to another program starts every switch afresh from its cutoff, so what a
    /// cut shows never depends on the program before it; within one program each switch holds inside its band.
    func begin(_ shot: Int) {
        guard shot != self.shot else { return }
        self.shot = shot
        switches = [:]
    }

    /// Whether detail `key` shows at this projected size; a key's first frame sets its cutoff and decides by it alone.
    func update(_ key: Int, pixels: Float, cutoff: Float = DetailBands.fine) -> Bool {
        var s = switches[key] ?? DetailSwitch(cutoff: cutoff, startingAt: pixels)
        let shown = s.update(pixels: pixels)
        switches[key] = s
        return shown
    }
}

extension FieldGeometry {
    /// The longest axis-aligned extent of a build, the size its distance treatment is judged by.
    static func extent(_ parts: [ConstructedPart]) -> Float {
        var lo = SIMD3<Float>(repeating: .greatestFiniteMagnitude), hi = SIMD3<Float>(repeating: -.greatestFiniteMagnitude)
        for part in parts {
            for v in part.positions {
                lo = pointwiseMin(lo, v)
                hi = pointwiseMax(hi, v)
            }
        }
        guard lo.x <= hi.x else { return 0 }
        return (hi - lo).max()
    }
}
