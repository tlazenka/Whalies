// Revision 2 (chapters 15 to 19): the constructed Field venue, chairs, wear and car from the FieldConstruction
// library. Geometry rules that can be checked in code are checked here; looks are reviewed in Records/Field/reviews.

import Foundation
#if canImport(simd)
import simd
#endif
import Testing
import FieldConstruction
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame
@testable import StadiumKit

private let p = StadiumParameters.stadium
private let headHeight = Float(StandsParameters.stadium.headHeight.double)

private func field() throws -> ResolvedSkin { try SkinLibrary.stage("field").get() }

private func part(_ parts: [ConstructedPart], _ name: String) -> ConstructedPart? { parts.first { $0.name == name } }

/// Stadium radius and height of a scene point about the field centre.
private func polar(_ v: SIMD3<Float>) -> (r: Double, y: Double) {
    let x = Double(v.x) - KartParameters.fieldCentre.x.double, z = -Double(v.z) - KartParameters.fieldCentre.z.double
    return ((x * x + z * z).squareRoot(), Double(v.y))
}

@Test
func fieldOptsIntoConstructionAndShapesDoesNot() throws {
    let skin = try field()
    // Revision 3 (milestone 2) refits the people and the terraces; the construction opt-in is Revision 2's.
    #expect(skin.revision == 3 && fc_revision() == 3)
    #expect(ConstructedStyle(skin).venue)
    let shapes = try SkinLibrary.stage("shapes").get()
    #expect(!ConstructedStyle(shapes).venue && !ConstructedStyle(shapes).ride)
    #expect(FieldGeometry.slotCount == Int(fc_slot_count()) && FieldGeometry.slotName(0) == "structure")
}

// MARK: G01, G02 · venue and seating

@Test
func theVenueKeepsThePlayingAreaClearAndTheRoofHigh() throws {
    let skin = try field()
    let parts = FieldGeometry.venue(p, kart: p.kart, skin: skin)
    #expect(parts.reduce(0) { $0 + $1.triangleCount } > 20_000)
    let ground: Set<String> = ["pile", "pileTurned", "pileJoint", "clay", "clayEdge", "line", "base", "boundary"]
    for part in parts {
        #expect(part.positions.allSatisfy { $0.x.isFinite && $0.y.isFinite && $0.z.isFinite }, "\(part.name)")
        #expect(part.normals.count == part.positions.count && part.indices.allSatisfy { Int($0) < part.positions.count }, "\(part.name)")
        guard !ground.contains(part.name) else { continue }
        for v in part.positions {
            let (r, y) = polar(v)
            // Inside the field edge only the roof passes, and only well above any ball (11.2 m at most).
            if r < Ground.fieldEdge - 0.5 { #expect(y > 12.5, "\(part.name) at r \(r), y \(y)") }
        }
    }
    // The ground and its markings stay at grade inside the bowl.
    for name in ["pile", "line", "clay"] {
        let g = try #require(part(parts, name))
        #expect(g.positions.allSatisfy { polar($0).r > Ground.fieldEdge + 1 || $0.y < 0.3 }, "\(name)")
    }
}

@Test
func chairsNeverCrossAnAisleOrABayAndSitUnderTheirOccupants() throws {
    let skin = try field()
    let stands = p.stands
    let cast = CrowdCast.cast(skin: skin, seed: p.seed, stands: stands)
    let layout = VenueLayout.build(skin: skin, cast: cast, seed: p.seed, stands: stands)
    let figures = StadiumGame(parameters: p).figures
    var c = PortraitContext(parameters: p, figures: figures, skin: skin, cast: cast,
                            presenter: StadiumPresenter(generation: 0, seed: p.seed, parameters: p))
    c.venue = layout
    let seats = FieldGeometry.occupiedSeats(c)
    #expect(seats.filter { $0.kind != 0 }.count == figures.count + layout.companions.count)
    let parts = FieldGeometry.seating(c, kart: p.kart)
    let chairs = try #require(part(parts, "seat"))
    #expect(chairs.triangleCount > 10_000)
    let reserved = VenueLayout.reservations(stands, accessible: CrowdCast.accessibleSeats)
    let centre = KartParameters.fieldCentre
    // Seat-end plates (the home mark on a light plate) stand at the aisle ends of every row, never in the aisle.
    let plates = try #require(part(parts, "homeAccent"))
    #expect(plates.triangleCount >= 2 * stands.rows.count * (stands.seats / VenueLayout.aisleEvery) * 2, "a plate and a stripe at each end")
    for name in ["seat", "seatBracket", "seatBand", "home", "homeAccent"] {
        guard let g = part(parts, name) else { continue }
        for v in g.positions {
            let x = Double(v.x) - centre.x.double, z = -Double(v.z) - centre.z.double
            let r = (x * x + z * z).squareRoot()
            guard let row = stands.rows.indices.min(by: { abs(stands.rows[$0].radius.double - r) < abs(stands.rows[$1].radius.double - r) }) else { continue }
            let bearing = atan2(x, z) / (2 * Double.pi)
            var arc = (stands.start.double - bearing) * 2 * Double.pi * stands.rows[row].radius.double
            let lap = 2 * Double.pi * stands.rows[row].radius.double
            arc -= (arc / lap).rounded(.down) * lap
            for res in reserved where res.row == row {
                // A small tolerance for the bracket plates' own thickness.
                let inside = arc > Double(res.from) + 0.05 && arc < Double(res.to) - 0.05
                #expect(!inside, "\(name) inside the \(res.kind.rawValue) on row \(row) at arc \(arc)")
            }
        }
    }
}

@Test
func everyCloseUpChairCarriesItsOccupantAndStandsOnTheFloor() throws {
    let skin = try field()
    for v in SkinRole.spectators.flatMap({ skin.people[$0] ?? [] }) {
        let d = PersonDepiction.seated(v, accommodation: .seat, state: PersonState(pose: .seated, signal: .pensive, gaze: .zero), headHeight: headHeight)
        let parts = SupportArt.constructedChair(d, look: .field)
        let tops = parts.filter { $0.name == "seat-pan" || $0.name == "seat-booster" }.map { $0.centre.y + $0.radii.y }
        #expect(abs((tops.max() ?? -1)) < 1e-4, "\(v.id) sits on the pan or its booster")
        let floor = -d.skeleton.seatHeight
        #expect(parts.filter { $0.name == "seat-bracket" || $0.name == "seat-step" }.allSatisfy { abs($0.centre.y - $0.radii.y - floor) < 1e-4 },
                "\(v.id) brackets stand on the row floor")
    }
}

// MARK: G04 · wear

@Test
func wearDrawsEachStageBelowTheMarkingsWithAFringeOnlyAtOpenEdges() throws {
    let skin = try field()
    let cells: [(WearCell, UInt8)] = [(WearCell(x: 10, z: 10), 40), (WearCell(x: 11, z: 10), 120), (WearCell(x: 12, z: 10), 220),
                                      (WearCell(x: 13, z: 10), 220)]
    var all: [WearCell: UInt8] = [:]
    for (c, l) in cells { all[c] = l }
    let parts = FieldGeometry.wear(cells, all: all, skin: skin)
    let names = Set(parts.map(\.name))
    #expect(names.isSuperset(of: ["wearBrushed", "wearFlat", "backing", "fringe"]))
    for part in parts { #expect(part.positions.allSatisfy { $0.y > 0.005 && $0.y < 0.03 }, "\(part.name) stays between pile and markings") }
    // A backing cell grows fringe only on sides that border less worn turf.
    let one: [(WearCell, UInt8)] = [(WearCell(x: 12, z: 10), 220)]
    let shared = try #require(part(FieldGeometry.wear(one, all: all, skin: skin), "fringe"))
    var open = all
    open[WearCell(x: 13, z: 10)] = nil
    let exposed = try #require(part(FieldGeometry.wear(one, all: open, skin: skin), "fringe"))
    #expect(exposed.triangleCount > shared.triangleCount)
    #expect(FieldGeometry.wear([], all: [:], skin: skin).isEmpty)
}

// MARK: I01, I03 · board housing and uniforms

@Test
func theBoardHousingNeverReachesInFrontOfTheActivePlane() throws {
    let skin = try field()
    let parts = FieldGeometry.board(p, kart: p.kart, skin: skin)
    #expect(parts.reduce(0) { $0 + $1.triangleCount } > 100)
    #expect(Set(parts.map(\.name)).isSuperset(of: ["bezel", "case", "caseShade", "home"]), "band, case, canopy and the header mark")
    let w = Float(p.jumbotronWidth.double) / 2, h = Float(p.jumbotronHeight.double) / 2
    for part in parts {
        for t in stride(from: 0, to: part.indices.count - 2, by: 3) {
            let v = (0..<3).map { part.positions[Int(part.indices[t + $0])] }
            // Board-local z points toward the viewer; anything behind the plane can never cover the picture.
            guard v.contains(where: { $0.z > 1e-3 }) else { continue }
            let lo = v.dropFirst().reduce(v[0]) { pointwiseMin($0, $1) }, hi = v.dropFirst().reduce(v[0]) { pointwiseMax($0, $1) }
            let covers = lo.x < w - 1e-3 && hi.x > -w + 1e-3 && lo.y < h - 1e-3 && hi.y > -h + 1e-3
            #expect(!covers, "\(part.name) in front of the active plane between \(lo) and \(hi)")
        }
    }
}

@Test
func everyPlayerKeepsOneBackNumberOnTheBackOfTheShirt() throws {
    let skin = try field()
    let field = FieldCast.cast(skin: skin, seed: p.seed)
    var home: [Int] = [], visitors: [Int] = []
    for (i, a) in field.athletes.enumerated() {
        guard a.role != .fieldOfficial else {
            #expect(field.number(i) == nil && !field.hasMarks(i), "officials carry no number and no team device")
            continue
        }
        let n = try #require(field.number(i), "\(a.name) has a number")
        #expect(field.hasMarks(i), "\(a.name) wears a numbered Field r2 garment")
        if a.role == .fieldBatter || a.role == .fieldRunner { visitors.append(n) } else { home.append(n) }
        for pose in FigurePoseKind.field {
            let d = field.depiction(i, state: AthleteState(pose: pose, signal: .pensive, heading: 0, gaze: .zero))
            let strokes = field.numeral(i, d)
            #expect(!strokes.isEmpty && strokes.allSatisfy { $0.name == "numeral" && $0.paint == a.variant.figure.look.accent })
            // Every stroke sits on the back half of the trunk, facing away from the figure's front (-z).
            let torso = FigureConstruction.along(d.skeleton.hip, d.skeleton.neck)
            let mid = (d.skeleton.hip + d.skeleton.neck) / 2
            #expect(strokes.allSatisfy { FigureRig.dot($0.centre - mid, torso.z) > 0 && FigureRig.dot($0.az, torso.z) > 0.5 }, "\(a.name) \(pose)")
            // The club device sits on the cap front in one solid colour: bone on the home cap, light on the visitors'.
            let cap = try #require(d.model.parts.first { $0.name == "cap" })
            let device = field.capDevice(i, d)
            let look = a.variant.figure.look
            #expect(!device.isEmpty && device.allSatisfy { $0.paint == (look.pattern == .band ? look.shirt : look.accent) })
            #expect(device.allSatisfy { FigureRig.dot($0.centre - cap.centre, -cap.az) > 0 && $0.centre.y > cap.centre.y }, "\(a.name) \(pose)")
            #expect(field.marks(i, d).count == strokes.count + device.count)
        }
    }
    #expect(Set(home).count == home.count && Set(visitors).count == visitors.count, "numbers are unique within each club")
    // The same athlete keeps the same number in another session.
    let other = FieldCast.cast(skin: skin, seed: p.seed &+ 1)
    #expect(other.athletes.indices.map { other.number($0) } == field.athletes.indices.map { field.number($0) })
}

// MARK: J01 to J04 · props, residue and the collectible

private func extent(_ parts: [FigurePart]) -> (lo: SIMD3<Float>, hi: SIMD3<Float>) {
    var lo = SIMD3<Float>(repeating: .greatestFiniteMagnitude), hi = SIMD3<Float>(repeating: -.greatestFiniteMagnitude)
    for p in parts {
        let reach = SIMD3<Float>(abs(p.ax.x) * p.radii.x + abs(p.ay.x) * p.radii.y + abs(p.az.x) * p.radii.z,
                                 abs(p.ax.y) * p.radii.x + abs(p.ay.y) * p.radii.y + abs(p.az.y) * p.radii.z,
                                 abs(p.ax.z) * p.radii.x + abs(p.ay.z) * p.radii.y + abs(p.az.z) * p.radii.z)
        lo = pointwiseMin(lo, p.centre - reach)
        hi = pointwiseMax(hi, p.centre + reach)
    }
    return (lo, hi)
}

@Test
func propsComeFromTheLibraryInsideTheirAcceptedEnvelopes() throws {
    let skin = try field()
    #expect(ConstructedStyle(skin).props && !ConstructedStyle(try SkinLibrary.stage("shapes").get()).props)
    #expect(FieldGeometry.Prop.allCases.map(\.rawValue) == Array(0..<Int32(FC_PROP_COUNT.rawValue)), "Swift and C agree on the props")
    for prop in FieldGeometry.Prop.allCases {
        let parts = FieldGeometry.propParts(prop, skin: skin)
        #expect(!parts.isEmpty && parts.allSatisfy { $0.radii.min() > 0 && $0.centre.x.isFinite }, "\(prop)")
        #expect(FieldGeometry.prop(prop, skin: skin).reduce(0) { $0 + $1.triangleCount } > 50, "\(prop) meshes")
    }
    // The hot dog: a 64-unit bun and a 76-unit sausage showing 6 units at each end, at the accepted 0.34 m filling.
    let unit: Float = 0.34 / 76
    let dog = FieldGeometry.propParts(.hotDog, skin: skin)
    let bun = extent(dog.filter { $0.name.hasPrefix("bun") }), sausage = extent(dog.filter { $0.name.hasPrefix("sausage") })
    #expect(abs((bun.hi.x - bun.lo.x) / unit - 64) < 1 && abs((sausage.hi.x - sausage.lo.x) / unit - 76) < 1)
    #expect(abs((sausage.hi.x - bun.hi.x) / unit - 6) < 1 && abs((bun.lo.x - sausage.lo.x) / unit - 6) < 1)
    #expect(dog.contains { $0.name == "ketchup" } && dog.filter { $0.name == "mustard~" }.count >= 4)
    // The ball keeps its accepted radius and carries seams; the far detail drops the stitches.
    let ball = FieldGeometry.propParts(.ball, skin: skin)
    #expect(abs((ball.first { $0.name == "ball" }?.radii.x ?? 0) - 0.12) < 1e-4)
    #expect(ball.contains { $0.name == "stitch~" } && !FieldGeometry.propParts(.ball, skin: skin, detail: 1).contains { $0.name == "stitch~" })
    // The bat: 210 units, knob at the origin; the phone face is the accepted screen plus a 2-unit border each side.
    let bat = extent(FieldGeometry.propParts(.bat, skin: skin))
    #expect(abs((bat.hi.y - bat.lo.y) / FieldCast.batUnit - 210) < 1 && abs(bat.lo.y) < 1e-4)
    let phone = extent(FieldGeometry.propParts(.phone, skin: skin))
    #expect(abs((phone.hi.x - phone.lo.x) - (Look.phoneBox.x * 34 / 30)) < 0.004)
}

@Test
func theDispenserIsACoveredDishOnTheAcceptedMount() throws {
    let skin = try field()
    let housing = FieldGeometry.mount(p, skin: skin, part: 0)
    #expect(Set(housing.map(\.name)).isSuperset(of: ["dishTop", "dishEdge", "dishPanel"]))
    // The dish keeps to the accepted envelope round the barrel's pivot (its rolled edge just proud of it).
    for name in ["dishTop", "dishEdge", "dishPanel"] {
        let part = try #require(housing.first { $0.name == name })
        #expect(part.positions.allSatisfy { abs($0.x) < 0.33 && $0.y < 0.25 && $0.y > -0.19 && abs($0.z) < 0.38 }, "\(name)")
    }
}

@Test
func residueIsOneRedStreakAndAPairOfYellowDropsPerHit() throws {
    let skin = try field()
    let style = PortraitContext(parameters: p, figures: [], skin: skin, cast: CrowdCast.cast(skin: skin, seed: p.seed, stands: p.stands),
                                presenter: StadiumPresenter(generation: 0, seed: p.seed, parameters: p)).markStyle
    #expect(style.streakAndDrops)
    for hit in 0..<6 {
        let marks = ResidueBook.layout(seed: p.seed, figure: 40 + hit, hit: hit, delivery: DeliveryID(generation: 0, tick: 300 + 37 * hit, ordinal: 0))
        let drawn = style.arranged(marks)
        #expect(drawn.count == 3)
        #expect(drawn.filter { $0.condiment == .ketchup && $0.streak }.count == 1)
        #expect(drawn.filter { $0.condiment == .mustard && !$0.streak }.count == 2)
        // Across the cheek and the shirt: one surface is the face, the other the committed chest region.
        #expect(Set(drawn.map(\.region)) == Set([marks[0].region, marks[1].region]))
        #expect(style.arranged(marks) == drawn, "the same committed set always draws the same patches")
    }
    var plain = style
    plain.streakAndDrops = false
    let marks = ResidueBook.layout(seed: p.seed, figure: 7, hit: 0, delivery: DeliveryID(generation: 0, tick: 99, ordinal: 1))
    #expect(plain.arranged(marks) == marks, "other packages draw the committed set as it is")
}

@Test
func theCollectibleRimCarriesTheCueAndTheHeadKeepsItsFace() throws {
    let skin = try field()
    let litPaint = try #require(skin.recipe(.propCollectible)?.color("lit", Paint(0, 0, 0)))
    let unlit = try #require(CollectibleArt.constructed(skin, lit: false)), lit = try #require(CollectibleArt.constructed(skin, lit: true))
    #expect(unlit.body.first { $0.name == "doll-rim" }?.paint != litPaint && lit.body.first { $0.name == "doll-rim" }?.paint == litPaint)
    #expect(unlit.head.first { $0.name == "doll-head" }?.paint == lit.head.first { $0.name == "doll-head" }?.paint)
    let pivot = CollectibleArt.pivot(lit)
    let rest = try #require(lit.head.first { $0.name == "doll-head" })
    for signal in FaceSignal.allCases {
        let model = CollectibleArt.constructedModel(lit, lit: litPaint, signal: signal, tilt: 7 * .pi / 180, isLit: true)
        #expect(model.parts.filter { $0.name == "pupil" }.count == 2 && !model.face.isEmpty && model.parts.contains { $0.name == "doll-glow" })
        // The head turns about the collar (chapter 26); the pedestal stays in the palm.
        let base = try #require(model.parts.first { $0.name == "doll-base" }), skull = try #require(model.parts.first { $0.name == "doll-head" })
        #expect(base.centre == lit.body.first { $0.name == "doll-base" }?.centre && skull.centre.x < -0.005)
        #expect(abs(FigureRig.length(skull.centre - pivot) - FigureRig.length(rest.centre - pivot)) < 1e-5)
    }
    #expect(CollectibleArt.constructed(try SkinLibrary.stage("shapes").get(), lit: false) == nil)
}

@Test
func detailSwitchesHoldTheirStateInsideTheBand() {
    var s = DetailSwitch()
    #expect(!s.update(pixels: 60))
    #expect(!s.update(pixels: 100), "growing, the detail waits for the far edge of the band")
    #expect(s.update(pixels: 102))
    // A view hovering about the cutoff never alternates the two versions (chapter 19).
    var flips = 0, last = true
    for k in 0..<240 {
        let shown = s.update(pixels: 96 + 5 * Float(sin(Double(k) * 0.7)))
        if shown != last { flips += 1 }
        last = shown
    }
    #expect(flips == 0)
    #expect(!s.update(pixels: 90))
    #expect(!s.update(pixels: 99), "shrinking, the detail stays off until the far edge again")
    // The display's switches keep one state per key, each with the cutoff it was first given; a key's first frame, and
    // every key after a cut to another program, decides by the cutoff alone.
    let feed = FeedDetail()
    feed.begin(0)
    #expect(feed.update(FeedDetail.ballSeams, pixels: 25, cutoff: DetailBands.coarse))
    #expect(!feed.update(3, pixels: 93))
    #expect(feed.update(FeedDetail.ballSeams, pixels: 23.5, cutoff: DetailBands.coarse), "inside the coarse band the seams hold")
    #expect(!feed.update(3, pixels: 99), "inside the fine band the marks hold")
    feed.begin(0)
    #expect(!feed.update(3, pixels: 99), "the same program keeps its switches")
    feed.begin(4)
    #expect(feed.update(3, pixels: 99), "a cut decides afresh")
    #expect(!feed.update(FeedDetail.ballSeams, pixels: 23.5, cutoff: DetailBands.coarse))
}

@Test
func distanceTreatmentsJudgeTheFinalPicture() throws {
    // Projected size: an adult at 41.8 m fills 96 physical pixels of the accepted ride view; half the lens, twice the size.
    let adult = DetailBands.pixels(length: 1.832, distance: 41.8, fieldOfViewDegrees: 60, displayPixels: DetailBands.referenceDisplayPixels)
    #expect(abs(adult - 96) < 0.5)
    let zoomed = DetailBands.pixels(length: 1.832, distance: 41.8, fieldOfViewDegrees: 2 * Float(atan(tan(Double.pi / 6) / 2)) * 180 / .pi,
                                    displayPixels: DetailBands.referenceDisplayPixels)
    #expect(abs(zoomed - 192) < 1)
    // The constructed car spans its accepted envelope, so its fine paint holds to about 80 m in the ride view.
    let skin = try field()
    let length = FieldGeometry.extent(FieldGeometry.car(p, skin: skin))
    #expect(length > 3.3 && length < 4.2)
    // On the display's smaller rendition, the pitcher framed by the press box shows marks and a base cut does not.
    let feed = RideRig.crewSize.y * DetailBands.feedScale
    let pitcherCut = DetailBands.pixels(length: 1.832, distance: 1, fieldOfViewDegrees: 2 * Float(atan(Double(3.5 / 2))) * 180 / .pi, displayPixels: feed)
    let secondCut = DetailBands.pixels(length: 1.832, distance: 1, fieldOfViewDegrees: 2 * Float(atan(Double(8 / 2))) * 180 / .pi, displayPixels: feed)
    #expect(pitcherCut > DetailBands.fine && secondCut < DetailBands.fine)
}
