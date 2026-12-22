// Revision 3, milestone 2: people and seating (chapters 21, 23 and 24). The compact adult, seated grips that keep the
// elbow bent, the face, garments, hands and shoes refitted around the moving body, the phone on the palms, the distant
// version, and the seat plan against its record. Looks are reviewed in Records/Field/reviews/r3-people.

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

private let headHeight = Float(StandsParameters.stadium.headHeight.double)

private func field() throws -> ResolvedSkin { try SkinLibrary.stage("field").get() }

private func count(_ d: PersonDepiction, _ name: String) -> Int { d.model.parts.filter { $0.name == name }.count }

/// The angle at the elbow in degrees: 180 is a straight arm.
private func elbow(_ s: FigureSkeleton, _ k: Int) -> Float {
    let a = FigureRig.unit(s.shoulders[k] - s.elbows[k]), b = FigureRig.unit(s.hands[k] - s.elbows[k])
    return acos(max(-1, min(1, FigureRig.dot(a, b)))) * 180 / .pi
}

/// Points on an ellipsoid part's surface on the review study's grid (people_study.surface_points): n by n, poles included.
private func surface(_ p: FigurePart, _ n: Int) -> [SIMD3<Float>] {
    var out: [SIMD3<Float>] = []
    for j in 0..<n {
        for i in 0..<n {
            let u: Float = .pi * Float(i) / Float(n - 1), w: Float = 2 * .pi * Float(j) / Float(n - 1)
            out.append(p.point(SIMD3<Float>(sin(u) * cos(w) * p.radii.x, cos(u) * p.radii.y, sin(u) * sin(w) * p.radii.z)))
        }
    }
    return out
}

private func depiction(_ v: PersonVariant, _ pose: FigurePoseKind, accommodation: Accommodation = .seat) -> PersonDepiction {
    let state = PersonState(pose: pose, signal: .pensive, gaze: .zero)
    if SkinRole.spectators.contains(v.role) {
        return PersonDepiction.seated(v, accommodation: accommodation, state: state, headHeight: headHeight)
    }
    return PersonDepiction.standing(v, state: state, crouch: 0.2)
}

// MARK: DD-R3-9 · the compact adult (chapter 21)

@Test
func fieldAdultsStandFourHeadsTallAndEveryoneElseKeepsTheirStudy() throws {
    let skin = try field()
    for role in SkinRole.spectators {
        for v in try #require(skin.people[role]) {
            let b = v.figure.build
            switch role {
            case .spectatorAdult, .spectatorOlderAdult:
                #expect(b.standingHeads >= 4.0 && b.standingHeads < 4.001, "\(v.id) \(b.standingHeads)")
                #expect(FigureRig.seated(b, pose: .seated, headHeight: headHeight, style: .rounded).planted, "\(v.id) plants both soles")
            case .spectatorTeen:
                #expect(abs(b.standingHeads - 4.63) < 0.01, "\(v.id)")
            default:
                #expect(b.standingHeads < 3.9, "\(v.id)")
            }
        }
    }
    // Shapes keeps its accepted proportions.
    let shapes = try SkinLibrary.stage("shapes").get()
    for v in try #require(shapes.people[.spectatorAdult]) { #expect(v.figure.build.standingHeads > 4.5, "\(v.id)") }
}

// MARK: L04 · a seated grip keeps its elbow bent (chapter 21), in both packages

@Test
func everySeatedGripKeepsItsElbowBentAndOnlyTheRaisedArmStraightens() throws {
    for id in SkinLibrary.ids {
        let skin = try SkinLibrary.stage(id).get()
        for v in SkinRole.spectators.flatMap({ skin.people[$0] ?? [] }) {
            let b = v.figure.build
            for pose in [FigurePoseKind.seated, .phone, .receiving, .struck] {
                let s = FigureRig.seated(b, pose: pose, headHeight: headHeight, style: v.figure.style)
                for k in 0..<2 { #expect(elbow(s, k) < 145, "\(id) \(v.id) \(pose) arm \(k): \(elbow(s, k))") }
            }
            // The free raised arm of a request may straighten; the other stays bent.
            let ask = FigureRig.seated(b, pose: .request, headHeight: headHeight, style: v.figure.style)
            #expect(elbow(ask, 0) < 145, "\(id) \(v.id) request, resting arm")
        }
    }
}

// MARK: L04, L07 · dressed from the body outward (chapter 23)

@Test
func fieldPeopleAreDressedFromTheBodyOutwardInEveryPose() throws {
    let skin = try field()
    for (role, variants) in skin.people {
        let poses: [FigurePoseKind] = SkinRole.spectators.contains(role) ? FigurePoseKind.spectator : FigurePoseKind.field
        for v in variants where v.figure.style == .rounded {
            let look = v.figure.look
            for pose in poses {
                let d = depiction(v, pose)
                for name in ["jaw", "nose", "collar"] { #expect(count(d, name) == 1, "\(v.id) \(pose) \(name)") }
                for name in ["shoulder", "hand", "fingers", "thumb", "foot", "sole"] { #expect(count(d, name) == 2, "\(v.id) \(pose) \(name)") }
                #expect(count(d, "wrist") == (look.sleeves == .long ? 2 : 0) && count(d, "arm") == (look.sleeves == .long ? 0 : 2), "\(v.id)")
                #expect(count(d, "cuff") + count(d, "sleeve-end") == 2, "\(v.id) \(pose) sleeve openings")
                #expect(count(d, "hem") == (look.legwear == .trousers ? 2 : 0), "\(v.id) \(pose) hems")
                #expect(d.model.parts.allSatisfy { p in
                    [p.centre.x, p.centre.y, p.centre.z, p.radii.x, p.radii.y, p.radii.z].allSatisfy(\.isFinite) && p.radii.min() > 0
                }, "\(v.id) \(pose)")
                // The visible crown is recalculated over the new hair masses and cap band; the aim point stays the bare head.
                let worn = d.model.parts.filter { FigureAnchoring.headwear.contains($0.name) }.map(FigureAnchoring.top).max() ?? -9
                let crown: Float = max(d.skeleton.head.y + v.figure.build.head / 2, worn)
                #expect(abs(d.anchors.crown.y - crown) < 1e-5 && d.anchors.head == d.skeleton.head, "\(v.id) \(pose)")
            }
        }
    }
}

@Test
func plantedSolesLieFlatOnTheirSupportInEveryPose() throws {
    let skin = try field()
    for v in SkinRole.spectators.flatMap({ skin.people[$0] ?? [] }) where v.figure.style == .rounded {
        let b = v.figure.build
        for accommodation in [Accommodation.seat, .wheelchair] {
            var resting: [SIMD3<Float>] = []
            for pose in FigurePoseKind.spectator {
                let d = depiction(v, pose, accommodation: accommodation)
                guard d.skeleton.planted else { continue }
                // The floor, or for a wheelchair user the footplate: the plane the toe joints stand 0.4 foot lengths above.
                let plane: Float = min(d.skeleton.toes[0].y, d.skeleton.toes[1].y) - b.foot * b.head * 0.4
                let soles = d.model.parts.filter { $0.name == "sole" }
                #expect(soles.count == 2)
                for sole in soles {
                    #expect(abs(abs(sole.az.y) - 1) < 1e-4, "\(v.id) \(pose): a planted sole lies level")
                    #expect(abs(sole.centre.y - sole.radii.z - plane) < 5e-4, "\(v.id) \(accommodation) \(pose): on its support")
                }
                // A planted sole stays put while the arms, head and trunk take the action (L04).
                if resting.isEmpty { resting = soles.map(\.centre); continue }
                for (a, c) in zip(resting, soles.map(\.centre)) {
                    #expect(FigureRig.length(a - c) < 1e-5, "\(v.id) \(accommodation) \(pose): the sole slides")
                }
            }
        }
    }
}

@Test
func theSoleStaysDistinctFromItsShoe() throws {
    func luminance(_ p: Paint) -> Double { 0.2126 * p.r + 0.7152 * p.g + 0.0722 * p.b }
    // Luminance mixes linearly, so a sweep of greys covers every colour; the cast's own shoes are checked as worn.
    var shoes = (0...100).map { Paint(Double($0) / 100, Double($0) / 100, Double($0) / 100) }
    shoes += try field().people.values.joined().map(\.figure.look.shoes)
    for shoe in shoes {
        #expect(abs(luminance(FieldFigures.sole(shoe)) - luminance(shoe)) > 0.28, "\(shoe)")
    }
}

// MARK: L07 · the receiving palm, the thumb and the phone (chapter 23)

@Test
func theDeliveredItemRestsOnTheReceivingPalmWithTheThumbBesideIt() throws {
    let skin = try field()
    for v in SkinRole.spectators.flatMap({ skin.people[$0] ?? [] }) where v.figure.style == .rounded {
        let d = depiction(v, .receiving)
        let palm = try #require(d.model.parts.first { $0.name == "hand" })
        let g = FigureAnchoring.grip(d.model, skeleton: d.skeleton, style: .rounded)
        // The item's centre stands off the palm's face by FC_GRIP_LIFT, inside the palm's outline across it.
        let off: SIMD3<Float> = g.centre - palm.centre
        #expect(abs(abs(FigureRig.dot(off, palm.az)) - (palm.radii.z + FC_GRIP_LIFT)) < 1e-4, "\(v.id) on the palm's face")
        let u: Float = FigureRig.dot(off, palm.ax) / palm.radii.x, w: Float = FigureRig.dot(off, palm.ay) / palm.radii.y
        #expect((u * u + w * w).squareRoot() <= 1, "\(v.id) within the palm")
        // The thumb lies in the palm's plane, beyond the hot dog's 56 mm half depth from the item's centre.
        let thumb = try #require(d.model.parts.first { $0.name == "thumb" })
        #expect(abs(FigureRig.dot(thumb.centre - g.centre, g.az)) > 0.056, "\(v.id) thumb beside the item")
    }
    // Shapes keeps its grip across the palm.
    let shapes = try SkinLibrary.stage("shapes").get()
    for v in SkinRole.spectators.flatMap({ shapes.people[$0] ?? [] }) {
        let d = depiction(v, .receiving)
        let palm = try #require(d.model.parts.first { $0.name == "hand" })
        let g = FigureAnchoring.grip(d.model, skeleton: d.skeleton, style: v.figure.style)
        #expect(FigureRig.length(g.centre - palm.point(SIMD3<Float>(0, 0.4 * palm.radii.y, 0))) < 1e-6, "\(v.id)")
    }
}

@Test
func theFieldPhoneLiesOnBothPalmsAndNothingComesThroughTheScreen() throws {
    let skin = try field()
    let p = StadiumParameters.stadium
    let cast = CrowdCast.cast(skin: skin, seed: p.seed, stands: p.stands)
    let c = PortraitContext(parameters: p, figures: StadiumGame(parameters: p).figures, skin: skin, cast: cast,
                            presenter: StadiumPresenter(generation: 0, seed: p.seed, parameters: p))
    let shell = FieldGeometry.propParts(.phone, skin: skin)
    #expect(!shell.isEmpty)
    let state = PersonState(pose: .phone, signal: .pensive, gaze: SIMD2<Float>(0, -1))
    // The front row's ends and a wheelchair user, the garden, and the middle and upper rings.
    for i in [0, 6, 20, 63, 100, 150, 191] {
        let member = try #require(cast.member(i))
        let key = PersonKey(variant: member.variant.id, accommodation: member.accommodation, state: state, holding: false)
        let d = try #require(c.depiction(i, key: key))
        let hold = FigureAnchoring.phoneHold(d.model)
        func turn(_ v: SIMD3<Float>) -> SIMD3<Float> { hold.ax * v.x + hold.ay * v.y + hold.az * v.z }
        // Each hand's nearest point lies in the phone's shell (1 touches), measured as garment_study.py measures it.
        var nearest: [Float] = [.infinity, .infinity]
        var through: [String] = []
        for part in d.model.parts where ["hand", "fingers", "thumb"].contains(part.name) {
            let side = part.centre.x < 0 ? 0 : 1
            for q in shell {
                let centre: SIMD3<Float> = hold.centre + turn(q.centre)
                let ax = turn(q.ax), ay = turn(q.ay), az = turn(q.az)
                for point in surface(part, 24) {
                    let r: SIMD3<Float> = point - centre
                    let n = SIMD3<Float>(FigureRig.dot(r, ax) / max(q.radii.x, 1e-6), FigureRig.dot(r, ay) / max(q.radii.y, 1e-6),
                                         FigureRig.dot(r, az) / max(q.radii.z, 1e-6))
                    let m: Float = q.shape == .box ? max(abs(n.x), abs(n.y), abs(n.z)) : FigureRig.length(n)
                    nearest[side] = min(nearest[side], m)
                }
            }
            // Nothing of either hand comes through the live screen: 40 by 80 mm half sizes, its face 2.9 mm in front.
            for point in surface(part, 30) {
                let r: SIMD3<Float> = point - hold.centre
                if abs(FigureRig.dot(r, hold.ax)) < 0.04 && abs(FigureRig.dot(r, hold.ay)) < 0.08 && FigureRig.dot(r, hold.az) > 0.0029 {
                    through.append(part.name)
                    break
                }
            }
        }
        #expect(nearest.allSatisfy { $0 <= 1 }, "fan \(i): a hand misses the phone (\(nearest))")
        #expect(through.isEmpty, "fan \(i): \(through) through the screen")
    }
}

// MARK: Chapter 19 · the distant version

@Test
func theDistantVersionDropsOnlyFinePartsAndHalvesTheTriangles() throws {
    let skin = try field()
    let fine = ["nose", "thumb", "cuff", "hem", "sole", "collar", "cap-band", "hair-side", "hair-top"]
    #expect(fine.allSatisfy(FieldFigures.isFine))
    #expect(["head", "jaw", "hand", "fingers", "sleeve-end", "shoulder", "pupil", "foot", "chest"].allSatisfy { !FieldFigures.isFine($0) })
    for v in skin.people.values.joined() where v.figure.style == .rounded {
        let d = depiction(v, SkinRole.spectators.contains(v.role) ? .seated : .stance)
        let near = MeshBuilder.batches(d.model), far = MeshBuilder.batches(d.model, coarse: true)
        let n = near.reduce(0) { $0 + $1.triangleCount }, f = far.reduce(0) { $0 + $1.triangleCount }
        #expect(f * 2 < n, "\(v.id): \(f) of \(n) triangles")
        // Every colour of the near version survives except the sole's: silhouettes, bands and team colours stay.
        let dropped = near.filter { nb in !far.contains { $0.paint == nb.paint } }
        #expect(dropped.allSatisfy { $0.paint == FieldFigures.sole(v.figure.look.shoes) }, "\(v.id)")
    }
}

// MARK: Chapter 23 · one contour round the face and the hand in close-ups

@Test
func theIllustratedHeadAndHandAreOneContourEach() {
    let points: [SIMD2<Float>] = [SIMD2(0, 0), SIMD2(2, 0), SIMD2(2, 2), SIMD2(0, 2), SIMD2(1, 1), SIMD2(1, 0)]
    let hull = PortraitDrawing.hull(points)
    #expect(hull.count == 4 && hull.contains(SIMD2(0, 0)) && hull.contains(SIMD2(2, 2)) && !hull.contains(SIMD2(1, 1)))
    #expect(PortraitDrawing.mergedForms == ["jaw": "head", "fingers": "hand"])
}

// MARK: L09 · the seat plan and its record (chapter 24)

@Test
func theSeatPlanMatchesItsRecordAndKeepsAislesAndBaysClear() throws {
    let skin = try field()
    let p = StadiumParameters.stadium
    let stands = p.stands
    let cast = CrowdCast.cast(skin: skin, seed: p.seed, stands: stands)
    let a = VenueLayout.build(skin: skin, cast: cast, seed: p.seed, stands: stands)
    #expect(a == VenueLayout.build(skin: skin, cast: cast, seed: p.seed, stands: stands), "the same seed seats everyone the same way")
    #expect(cast.members.count == 192 && a.groups.count == 192 && Set(a.groups.map(\.member)) == Set(0..<192))
    // Records/R3/seats.csv comes from Records/Field/preview/venue_study.py; this pins that reading to the app.
    let stadium = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
    let text = try String(contentsOf: stadium.appendingPathComponent("Records/R3/seats.csv"), encoding: .utf8)
    let recorded = text.split(separator: "\n").dropFirst().map(String.init)
    let rightward = VenueLayout.rightward(stands)
    var lines: [String] = []
    for g in a.groups {
        let m = try #require(cast.member(g.member))
        let row = m.index / stands.seats, k = m.index % stands.seats
        lines.append("interactive,\(m.index),,\(row),\(k),\(m.role.rawValue),\(m.variant.id),\(m.accommodation.rawValue),\(g.configuration.rawValue),")
        let home: Float = Float(k) * VenueLayout.pitch(stands, row: row)
        for c in g.companions {
            let arc: Float = home + rightward * c.offset
            let varied = c.gaze != .zero ? "yes" : ""
            lines.append("companion,\(c.id.group),\(c.id.position),\(row),\(String(format: "%.4f", Double(arc))),\(c.role.rawValue),"
                         + "\(c.variant.id),seat,\(g.configuration.rawValue),\(varied)")
        }
    }
    #expect(lines.count == recorded.count, "\(lines.count) people seated, \(recorded.count) recorded")
    for (line, record) in zip(lines, recorded) where line != record { Issue.record("seat list: \(line) recorded as \(record)") }
    // No companion stands in an aisle or a bay.
    let reserved = VenueLayout.reservations(stands, accessible: CrowdCast.accessibleSeats)
    for g in a.groups {
        let row = g.member / stands.seats
        let home: Float = Float(g.member % stands.seats) * VenueLayout.pitch(stands, row: row)
        for c in g.companions {
            let arc: Float = home + rightward * c.offset
            let half: Float = VenueLayout.seatPitch / 2
            #expect(!reserved.contains { $0.row == row && arc + half > $0.from && arc - half < $0.to }, "companion \(c.id)")
        }
    }
}

@Test
func aSideBySideRepeatTurnsTowardItsMemberWithoutMoving() throws {
    let skin = try field()
    let p = StadiumParameters.stadium
    let cast = CrowdCast.cast(skin: skin, seed: p.seed, stands: p.stands)
    let layout = VenueLayout.build(skin: skin, cast: cast, seed: p.seed, stands: p.stands)
    var repeats = 0
    for g in layout.groups {
        let member = try #require(cast.member(g.member))
        for (n, c) in g.companions.enumerated() {
            // The artwork beside it: the companion before it on its side, or the member for the first on each side.
            let before = g.companions[..<n].last { ($0.offset > 0) == (c.offset > 0) }
            let repeated = c.variant.id == (before?.variant.id ?? member.variant.id)
            #expect((c.gaze != .zero) == repeated, "companion \(c.id)")
            guard repeated else { continue }
            repeats += 1
            // It turns twice as far toward the member (each turn is under 0.16 rad) and looks their way; its seat is the plan's.
            #expect((c.gaze.x < 0) == (c.offset > 0) && (c.yaw > 0) == (c.offset > 0) && abs(c.yaw) >= 0.16, "companion \(c.id)")
        }
    }
    #expect(repeats == 21, "the occupancy record counts 21 side-by-side repeats")
}
