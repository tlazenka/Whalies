// Milestone C: the full scene (chapter 12, C02–C06). C01's paired-view age test needs two reviewers;
// what can be checked in code is checked here.

import Foundation
#if canImport(simd)
import simd
#endif
import Testing
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame
@testable import StadiumKit

private let headHeight = Float(StandsParameters.stadium.headHeight.double)

private func length(_ v: SIMD3<Float>) -> Float { (v * v).sum().squareRoot() }

private func seated(_ v: PersonVariant, _ pose: FigurePoseKind, _ signal: FaceSignal = .pensive, accommodation: Accommodation = .seat,
                    targets: HandTargets = HandTargets()) -> PersonDepiction {
    PersonDepiction.seated(v, accommodation: accommodation, state: PersonState(pose: pose, signal: signal, gaze: .zero), headHeight: headHeight,
                           targets: targets)
}

// MARK: C02 · faces, gaze, held objects and contact

@Test
func facesGazeAndContactsHoldInEveryPoseInBothPackages() throws {
    for id in SkinLibrary.ids {
        let skin = try SkinLibrary.stage(id).get()
        for v in SkinRole.spectators.flatMap({ skin.people[$0] ?? [] }) {
            let rest = seated(v, .seated)
            // Eye direction moves the pupils without resizing them.
            let looking = PersonDepiction.seated(v, accommodation: .seat, state: PersonState(pose: .seated, signal: .pensive, gaze: SIMD2<Float>(1, 0.5)),
                                                 headHeight: headHeight)
            let still = rest.model.parts.filter { $0.name == "pupil" }, moved = looking.model.parts.filter { $0.name == "pupil" }
            #expect(still.count == 2 && moved.count == 2 && zip(still, moved).allSatisfy { $0.radii == $1.radii && $0.centre != $1.centre })
            for pose in FigurePoseKind.spectator {
                let d = seated(v, pose)
                // Planted feet stay where they were; only the arms, head and trunk take the action.
                if rest.skeleton.planted { #expect(d.skeleton.toes == rest.skeleton.toes && d.skeleton.ankles == rest.skeleton.ankles, "\(v.id) \(pose)") }
                // The support stays under the seated body in every pose.
                let support = SupportArt.parts(d, look: .field)
                let pan = try #require(support.first { $0.name == "seat-pan" })
                #expect(abs(pan.centre.y + pan.radii.y) < 1e-4 && d.skeleton.hip.y > 0, "\(v.id) sits on the pan")
                #expect(d.model.parts.allSatisfy { p in [p.centre.x, p.centre.y, p.centre.z].allSatisfy(\.isFinite) })
            }
            // A held collectible sits in the palm that holds it, wherever that hand can reach.
            let holding = seated(v, .seated, targets: HandTargets(left: PortraitContext.collectibleTarget(v.figure.build)))
            let frame = PersonFrame(origin: .zero, right: SIMD3<Float>(1, 0, 0), up: SIMD3<Float>(0, 1, 0), back: SIMD3<Float>(0, 0, 1))
            let pedestal = PortraitContext.collectibleBase(holding, frame: frame)
            #expect(length(pedestal - holding.anchors.leftGrip) < 0.05, "\(v.id) holds the collectible")
        }
        for role in SkinRole.fieldRoles {
            let v = try #require(skin.people[role]?.first)
            for pose in FigurePoseKind.field {
                let d = PersonDepiction.standing(v, state: PersonState(pose: pose, signal: .pensive, gaze: .zero), crouch: 0.2)
                let soles = d.model.parts.filter { $0.name == "foot" }.map { $0.centre.y - $0.radii.z }
                #expect(soles.allSatisfy { abs($0) < 0.06 }, "\(v.id) \(pose) stands on the ground: \(soles)")
            }
        }
    }
}

@Test
func fieldEquipmentStaysInTheGrip() throws {
    let skin = try SkinLibrary.stage("field").get()
    let field = FieldCast.cast(skin: skin, seed: StadiumParameters.stadium.seed)
    #expect(field.athletes.count == 14 && Set(field.athletes.map(\.role)) == Set(SkinRole.fieldRoles))
    for (i, a) in field.athletes.enumerated() {
        for pose in FigurePoseKind.field {
            let state = AthleteState(pose: pose, signal: .pensive, heading: 0, gaze: .zero)
            let d = field.depiction(i, state: state)
            let kit = field.equipment(i, d, skin: skin)
            if ConstructedStyle(skin).props {
                // Field r2 (chapter 18): both palms on the bat's axis 16 and 41 study units from the knob; the glove's
                // heel at the wrist with its fingers along the hand.
                switch a.role {
                case .fieldBatter:
                    let knob = try #require(kit.first { $0.name == "bat" })
                    let along = knob.ay
                    let base = knob.centre - along * knob.radii.y
                    for (grip, units) in [(d.anchors.leftGrip, Float(16)), (d.anchors.rightGrip, Float(41))] {
                        let t = simd_dot(grip - base, along)
                        #expect(length(grip - (base + along * t)) < 1e-3, "\(pose): the palm lies on the bat's axis")
                        #expect(abs(t / FieldCast.batUnit - units) < 7, "\(pose): a grip \(t / FieldCast.batUnit) units from the knob")
                    }
                case .fieldOfficial, .fieldRunner:
                    #expect(kit.isEmpty)
                default:
                    let wrist = d.skeleton.hands[0]
                    let heel = try #require(kit.first { $0.name == "glove" })
                    #expect(length(heel.centre - wrist) < 0.04, "\(a.name)'s glove heel at the wrist")
                    #expect(kit.contains { $0.name == "glove-pocket" } && kit.contains { $0.name == "glove-web" })
                }
                continue
            }
            switch a.role {
            case .fieldBatter:
                let bat = try #require(kit.first)
                let grip = (d.anchors.leftGrip + d.anchors.rightGrip) / 2
                #expect(length(bat.point(SIMD3<Float>(0, -bat.radii.y, 0)) - grip) < 0.05, "the bat starts in the hands")
            case .fieldOfficial, .fieldRunner:
                #expect(kit.isEmpty)
            default:
                let glove = try #require(kit.first)
                #expect(length(glove.centre - d.anchors.leftGrip) < 1e-4, "\(a.name)'s glove on the fielding hand")
            }
        }
    }
}

// MARK: C03 · family seating

@Test
func familySeatingIsStableReservedAndComplete() throws {
    let p = StadiumParameters.stadium
    for id in SkinLibrary.ids {
        let skin = try SkinLibrary.stage(id).get()
        let cast = CrowdCast.cast(skin: skin, seed: p.seed, stands: p.stands)
        let venue = VenueLayout.build(skin: skin, cast: cast, seed: p.seed, stands: p.stands)
        #expect(venue == VenueLayout.build(skin: skin, cast: cast, seed: p.seed, stands: p.stands), "the same seed seats the same groups")
        #expect(venue.groups.count == 192 && Set(venue.groups.map(\.member)) == Set(0..<192), "every interactive identity keeps its seat")
        let report = venue.report
        print("VENUE-REPORT \(id): \(report)")
        #expect(Set(report.configurations.keys) == Set(FamilyConfiguration.allCases), "every requested mix appears")
        #expect(report.oneSided > 0 && report.twoSided > 0 && report.aisles == 24 && report.bays == 2)
        #expect(venue.groups.allSatisfy { $0.size >= 1 && $0.size <= 5 })
        #expect(venue.groups.filter { $0.size >= 2 }.count + venue.groups.filter { $0.size < 2 && $0.skipped > 0 }.count == venue.groups.count,
                "a lone member only where space ran out")
        let rightward = VenueLayout.rightward(p.stands)
        for g in venue.groups {
            let row = g.member / p.stands.seats, seat = g.member % p.stands.seats
            let home = Float(seat) * VenueLayout.pitch(p.stands, row: row)
            for c in g.companions {
                let arc = home + rightward * c.offset
                let clash = venue.reservations.contains { $0.row == row && arc + VenueLayout.seatPitch / 2 > $0.from && arc - VenueLayout.seatPitch / 2 < $0.to }
                #expect(!clash, "neighbour \(c.id) sits in a reserved space")
                #expect(abs(c.offset) + VenueLayout.seatPitch / 2 <= VenueLayout.pitch(p.stands, row: row) / 2 - VenueLayout.groupGap)
            }
            let offsets = g.companions.map(\.offset).sorted()
            #expect(zip(offsets, offsets.dropFirst()).allSatisfy { $1 - $0 >= VenueLayout.seatPitch - 1e-4 } && !offsets.contains(0))
            if cast.member(g.member)?.accommodation == .wheelchair {
                #expect(g.companions.allSatisfy { $0.offset < 0 }, "the bay keeps its clear side")
            }
        }
        // Neighbours have their own namespace and are never assigned twice.
        let ids = venue.companions.map(\.id)
        #expect(Set(ids).count == ids.count)
        // No neighbour stands in for a target: every one sits clear of every interactive head.
        let figures = p.stands.figures()
        for c in venue.companions {
            let head = SceneMapping.scene(c.seat.head)
            #expect(figures.allSatisfy { length(SceneMapping.scene($0.head) - head) > 0.5 }, "neighbour \(c.id)")
        }
    }
}

// MARK: C04 · wear

/// A synthetic drive: the accepted cart pose moved along a path, optional lifts per tick.
private func drive(_ path: [(x: Double, z: Double, heading: Double)], lifted: (Int) -> [Int] = { _ in [0, 0, 0, 0] }) -> [StadiumSnapshot] {
    let p = StadiumParameters.stadium
    var game = StadiumGame(parameters: p)
    let start = game.step(.none)
    return path.enumerated().map { n, at in
        var s = start
        s.tick = n + 1
        s.car.x = Fixed(at.x)
        s.car.z = Fixed(at.z)
        s.car.heading = Fixed(at.heading)
        s.ride.hops = lifted(n)
        s.ride.events = []
        return s
    }
}

private func wear(after snapshots: [StadiumSnapshot]) -> StadiumPresenter {
    let p = StadiumParameters.stadium
    let figures = StadiumGame(parameters: p).figures
    var presenter = StadiumPresenter(generation: 0, seed: p.seed, parameters: p)
    for s in snapshots { presenter.consume(s, parameters: p, figures: figures) }
    return presenter
}

@Test
func wearGrowsOnlyOnTraversedTurfAndRestartsClean() throws {
    let p = StadiumParameters.stadium
    let initial = TurfWear.initial(seed: p.seed)
    #expect(!initial.levels.isEmpty && initial.levels.values.contains { TurfWear.stage($0) == .backing }, "older wear and some backing")
    #expect(initial == TurfWear.initial(seed: p.seed), "reproducible")
    // Across the route and on over the infield: turf, a foul line and dirt, heading toward +x.
    let path = (0..<1200).map { n in (x: -30 + Double(n) * 0.05, z: 20.0, heading: 0.25) }
    let presenter = wear(after: drive(path))
    let added = presenter.wear.levels.filter { initial.levels[$0.key] != $0.value }
    #expect(!added.isEmpty)
    for (cell, _) in added {
        let (x, z) = TurfWear.centre(cell)
        #expect(Ground.at(x: x, z: z) == .turf, "wear only on turf at \(x), \(z)")
    }
    // Lines and dirt crossed by the path stay clean.
    #expect(presenter.wear.level(x: -19.98, z: 20) == initial.level(x: -19.98, z: 20))
    // A parked cart adds nothing.
    let parked = wear(after: drive(path + Array(repeating: path.last!, count: 300)))
    #expect(parked.wear == presenter.wear)
    // Restart restores the initial surface; replaying the same path rebuilds the same wear.
    #expect(StadiumPresenter(generation: 1, seed: p.seed, parameters: p).wear == initial)
    #expect(wear(after: drive(path)).wear == presenter.wear)
}

@Test
func liftsAndRelocationsNeverBridge() throws {
    let p = StadiumParameters.stadium
    let initial = TurfWear.initial(seed: p.seed)
    // Out on the outfield grass, clear of the route's older patches.
    let path = (0..<400).map { n in (x: -20 + Double(n) * 0.05, z: 80.0, heading: 0.25) }
    let all = wear(after: drive(path))
    // Every wheel in the air for the middle stretch: nothing is drawn there.
    let hopped = wear(after: drive(path) { n in (150..<250).contains(n) ? [5, 5, 5, 5] : [0, 0, 0, 0] })
    let gapX = -20 + 200 * 0.05
    #expect(all.wear.levels.count > initial.levels.count)
    // No wheel touches the ground between the front wheel's last contact and the rear wheel's first.
    let gapCells = hopped.wear.levels.filter { cell, _ in
        let (x, _) = TurfWear.centre(cell)
        return x > gapX - 1 && x < gapX + 1 && initial.levels[cell] == nil
    }
    #expect(gapCells.isEmpty, "no strip across the jump")
    // A relocation mid-path draws no connector between the two places.
    let jumped = (0..<100).map { n in (x: -20 + Double(n) * 0.05, z: 80.0, heading: 0.25) }
        + (0..<100).map { n in (x: 10 + Double(n) * 0.05, z: 80.0, heading: 0.25) }
    let relocated = wear(after: drive(jumped))
    let between = relocated.wear.levels.filter { cell, _ in
        let (x, _) = TurfWear.centre(cell)
        return x > -10 && x < 8 && initial.levels[cell] == nil
    }
    #expect(between.isEmpty, "no line across the relocation")
}

@Test
func wearStaysBoundedOverALongRepeatedRoute() throws {
    let p = StadiumParameters.stadium
    let ride = StadiumScript.recording(kind: .ride, parameters: p).replay()
    let presenter = StadiumPresenter.rebuild(ride, through: ride.last?.tick ?? 0, generation: 0, seed: p.seed, parameters: p,
                                             figures: StadiumGame(parameters: p).figures)
    #expect(presenter.wear.levels.count > TurfWear.initial(seed: p.seed).levels.count, "the default ride wears its route")
    #expect(presenter.wear.levels.count <= TurfWear.maximumCells && presenter.wear.levels.values.allSatisfy { $0 <= 255 })
    var saturated = TurfWear()
    for _ in 0..<40 { saturated.stamp(x: 0, z: 97) }
    #expect(!saturated.levels.isEmpty && saturated.levels.values.allSatisfy { $0 == 255 } && TurfWear.stage(255) == .backing, "local damage saturates")
}

// MARK: C05 · field participants

@Test
func theFieldFollowsTheCoresBallRunnersAndCall() throws {
    let p = StadiumScript.balkParameters()
    let snapshots = StadiumRecording(parameters: p, inputs: StadiumScript.pitcherInputs(kind: StadiumScript.balkStory.kind, parameters: p)).replay()
    let skin = try SkinLibrary.stage("field").get()
    let field = FieldCast.cast(skin: skin, seed: p.seed)
    let pitcher = try #require(field.athletes.firstIndex { $0.role == .fieldPitcher })
    let runners = field.athletes.indices.filter { field.athletes[$0].role == .fieldRunner }
    var reacted = false, tracked = false
    for s in snapshots {
        // The same runners as the core's occupied bases.
        let shown = Set(runners.filter { field.isVisible($0, snapshot: s) }.compactMap { field.athletes[$0].base })
        #expect(shown == Set(s.ride.pitcher.runners), "runners at \(s.tick)")
        let state = field.state(pitcher, snapshot: s)
        if let call = s.ride.lastThrow, call.outcome.isBalk, s.tick - s.ride.lastThrowTick < FieldCast.reactTicks, s.tick >= s.ride.lastThrowTick {
            // The balk reaction runs whether or not the caption shows.
            #expect(state.pose == .react && state.signal == .exasperated, "the pitcher's balk reaction at \(s.tick)")
            reacted = true
        }
        if s.ride.pitcher.ball.state == .flying && s.ride.lastThrow.map({ s.tick - s.ride.lastThrowTick >= FieldCast.reactTicks }) ?? true {
            tracked = tracked || field.state(pitcher, snapshot: s).pose == .track
        }
    }
    #expect(reacted && tracked)
    // Presentation never feeds the game: the same recording replays to the same digest.
    let again = StadiumRecording(parameters: p, inputs: StadiumScript.pitcherInputs(kind: StadiumScript.balkStory.kind, parameters: p)).replay()
    #expect(StadiumDigest.digest(snapshots).hex == StadiumDigest.digest(again).hex)
}

// MARK: C06 · wheels

@Test
func wheelsRollWithSignedTravelAlongTheHeading() throws {
    func rolls(_ path: [(x: Double, z: Double, heading: Double)], lifted: (Int) -> [Int] = { _ in [0, 0, 0, 0] }) -> [Float] {
        wear(after: drive(path, lifted: lifted)).wheels.roll
    }
    // Heading 0 faces +z: forward travel rolls every wheel one way, reversing rolls it back.
    let forward = (0..<60).map { n in (x: 0.0, z: 80 + Double(n) * 0.05, heading: 0.0) }
    let backward = (0..<60).map { n in (x: 0.0, z: 80 - Double(n) * 0.05, heading: 0.0) }
    let ahead = rolls(forward), behind = rolls(backward)
    #expect(ahead.allSatisfy { $0 < 0 } && behind.allSatisfy { $0 > 0 })
    #expect(zip(ahead, behind).allSatisfy { abs($0 + $1) < 1e-3 }, "equal and opposite")
    // After a U-turn the cart drives the other way round but still forward along its own heading.
    let turned = (0..<60).map { n in (x: 0.0, z: 80 - Double(n) * 0.05, heading: 0.5) }
    #expect(rolls(turned).allSatisfy { $0 < 0 })
    // A lifted wheel keeps turning with the cart's travel; a relocation adds no spin.
    let lifted = rolls(forward) { n in n > 20 ? [6, 0, 0, 0] : [0, 0, 0, 0] }
    #expect(abs(lifted[0] - ahead[0]) < 1e-4)
    let teleport = [(x: 0.0, z: 80.0, heading: 0.0), (x: 30.0, z: 10.0, heading: 0.0)]
    #expect(rolls(teleport).allSatisfy { $0 == 0 })
}
