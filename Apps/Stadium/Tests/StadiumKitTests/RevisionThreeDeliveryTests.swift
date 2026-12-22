// Revision 3, milestone 1: one delivery (chapters 21–22 and 26–27). Field people from the library, one resolved signal
// per activity, the miniature's tilt, the balanced waves and their settling, the grip exchange and the first lasting
// marks. Looks are reviewed in Records/Field/reviews/r3-delivery.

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

private func distance(_ a: SIMD3<Float>, _ b: SIMD3<Float>) -> Float { FigureRig.length(a - b) }

private func field() throws -> ResolvedSkin { try SkinLibrary.stage("field").get() }

@MainActor
private func session(_ skin: String = SkinLibrary.defaultID) -> StadiumSession {
    let s = StadiumSession(skin: skin)
    s.preferences = nil
    s.audioOutput = .off
    s.stop()
    s.reset(to: .stadium)
    s.stop()
    return s
}

@MainActor
private func ticks(_ s: StadiumSession, _ n: Int) { for _ in 0..<n { s.advance() } }

/// The recorded ride with its events, incident and catches replaced, as constructed cases (chapter 33).
private func synthetic(_ events: [Int: [RideEvent]], catching: [Int: ClosedRange<Int>] = [:], from first: Int = 100,
                       through last: Int = 400) -> (snapshots: [StadiumSnapshot], parameters: StadiumParameters, figures: [Figure]) {
    let p = StadiumParameters.stadium
    let base = StadiumScript.recording(kind: .ride, parameters: p, ticks: last + 1).replay()
    var out: [StadiumSnapshot] = []
    for var s in base where s.tick >= first && s.tick <= last {
        s.ride.events = events[s.tick] ?? []
        s.ride.incident = nil
        for (figure, range) in catching where range.contains(s.tick) { s.crowd.states[figure] = .catching }
        out.append(s)
    }
    return (out, p, StadiumGame(parameters: p).figures)
}

private func hit(_ figure: Int, _ part: Int = 0) -> RideEvent { .fired(item: .hotDog, figure: figure, part: part, distance: Fixed(30.0)) }

// MARK: DD-R3-1 · Field people come from the library

/// The Revision 2 parts milestone 2's refit leaves where they were (chapters 21 and 23): the refit adds the jaw, nose,
/// collar, shoulders, hands, cuffs, hems and soles, seats the headband, and reshapes the sleeves, palms and side bands.
private let untouchedByTheRefit: Set<String> = ["head", "hair", "hair-back", "hair-bun", "ear", "cap", "cap-brim", "hat", "hat-brim",
                                                "glasses", "scarf", "neck", "chest", "belly", "stripe", "pelvis", "thigh", "shin",
                                                "foot", "skirt", "pupil"]

@Test
func fieldPeopleFromTheLibraryKeepTheRevisionTwoRigAndThePartsTheRefitLeftAlone() throws {
    let skin = try field()
    var models = 0
    for (role, variants) in skin.people {
        let seated = SkinRole.spectators.contains(role)
        for v in variants where v.figure.style == .rounded {
            let b = v.figure.build
            let fitted = FigureRig.seatHeight(b, headHeight: headHeight, style: .rounded)
            #expect(abs(fitted - FigureRig.seatHeight(b, headHeight: headHeight)) < 1e-5, "\(v.id)")
            let poses: [FigurePoseKind] = seated ? FigurePoseKind.spectator : FigurePoseKind.field
            for pose in poses {
                let swift: FigureSkeleton
                let library: FigureSkeleton
                if seated {
                    swift = FigureRig.seated(b, pose: pose, headHeight: headHeight)
                    library = FigureRig.seated(b, pose: pose, headHeight: headHeight, style: .rounded)
                } else {
                    swift = FigureRig.standing(b, pose: pose, crouch: 0.2)
                    library = FigureRig.standing(b, pose: pose, crouch: 0.2, style: .rounded)
                }
                var joints: [Float] = [distance(swift.hip, library.hip), distance(swift.neck, library.neck), distance(swift.head, library.head)]
                for k in 0..<2 {
                    joints.append(distance(swift.shoulders[k], library.shoulders[k]))
                    joints.append(distance(swift.elbows[k], library.elbows[k]))
                    joints.append(distance(swift.hands[k], library.hands[k]))
                    joints.append(distance(swift.knees[k], library.knees[k]))
                    joints.append(distance(swift.ankles[k], library.ankles[k]))
                    joints.append(distance(swift.toes[k], library.toes[k]))
                }
                #expect((joints.max() ?? 0) < 1e-4 && abs(swift.nod - library.nod) < 1e-5 && swift.planted == library.planted, "\(v.id) \(pose)")
                // Every Revision 2 part is still built, as often as before; those the refit leaves alone keep their placement.
                let gaze = SIMD2<Float>(0.5, -0.5)
                let reading = FigureConstruction.swiftModel(v.figure, face: v.face, skeleton: library, signal: .happy, gaze: gaze)
                let built = FigureConstruction.build(v.figure, face: v.face, skeleton: library, signal: .happy, gaze: gaze)
                for name in Set(reading.parts.map(\.name)) {
                    let before = reading.parts.filter { $0.name == name }, after = built.parts.filter { $0.name == name }
                    #expect(after.count == before.count, "\(v.id) \(pose) \(name)")
                    guard untouchedByTheRefit.contains(name) else { continue }
                    for (a, c) in zip(before, after) {
                        #expect(a.shape == c.shape && a.paint == c.paint, "\(v.id) \(pose) \(a.name)")
                        #expect(distance(a.centre, c.centre) < 1e-4 && distance(a.radii, c.radii) < 1e-4, "\(v.id) \(pose) \(a.name)")
                        #expect(distance(a.ax, c.ax) < 1e-3 && distance(a.ay, c.ay) < 1e-3 && distance(a.az, c.az) < 1e-3, "\(v.id) \(pose) \(a.name)")
                    }
                }
                models += 1
            }
        }
    }
    #expect(models >= 60)
}

@Test
func everyFieldMouthCentresOnOneFacePoint() throws {
    let skin = try field()
    for v in skin.people.values.joined() where v.figure.style == .rounded && SkinRole.spectators.contains(v.role) {
        let sk = FigureRig.seated(v.figure.build, pose: .seated, headHeight: headHeight, style: .rounded)
        // Measured up the face (the head frame's y): on a nodded rounded face a wide mouth's corners sit shallower than its
        // middle, which a height in figure space reads as a shift (0.5 mm on the compact older adults' 0.06 rad nod).
        let up: SIMD3<Float> = FigureConstruction.headFrame(sk.nod).y
        var centres: [Float] = []
        for signal in FaceSignal.allCases {
            let model = FigureConstruction.build(v.figure, face: v.face, skeleton: sk, signal: signal)
            let mouth = try #require(model.face.first)
            let ys: [Float] = (mouth.upper + mouth.lower).map { FigureRig.dot($0 - sk.head, up) }
            centres.append(((ys.max() ?? 0) + (ys.min() ?? 0)) / 2)
            if signal == .whistling {
                // A fully black pursed mark: no pale centre (L05).
                #expect(model.face.count == 1 && mouth.paint == v.face.ink, "\(v.id)")
            }
        }
        #expect((centres.max() ?? 0) - (centres.min() ?? 0) < 0.0005, "\(v.id) mouth centres \(centres)")
    }
}

// MARK: L06 · one resolved signal per activity (chapter 22)

@Test
func eachActivityResolvesOneSignalAndAction() throws {
    let p = StadiumParameters.stadium
    let base = StadiumScript.recording(kind: .ride, parameters: p, ticks: 201).replay()
    var s = try #require(base.last)
    s.ride.incident = nil
    let table: [(CrowdState, FigurePoseKind, FaceSignal)] = [(.seated, .seated, .happy), (.thinking, .seated, .pensive),
                                                              (.wantingHotDog, .request, .whistling), (.watching, .seated, .alarmed),
                                                              (.catching, .receiving, .happy), (.struck, .struck, .exasperated)]
    for (k, row) in table.enumerated() {
        let figure = 20 + k
        s.crowd.states[figure] = row.0
        let state = CrowdPerformance.state(of: figure, snapshot: s, presenter: nil, seed: p.seed)
        #expect(state.pose == row.1 && state.signal == row.2, "\(row.0)")
        if row.0 == .seated { #expect(state.gaze == .zero, "at rest the person sits facing the field") }
    }
    // No random trigger: across the recorded ride nobody at rest ever whistles, sticks out a tongue or looks away.
    for snapshot in StadiumScript.recording(kind: .ride, parameters: p, ticks: 2400).replay() where snapshot.tick % 7 == 0 {
        for i in snapshot.crowd.states.indices where snapshot.crowd.states[i] == .seated && !RideRig.onHisPhone(snapshot, figure: i) {
            let state = CrowdPerformance.state(of: i, snapshot: snapshot, presenter: nil, seed: p.seed)
            #expect(state.signal == .happy && state.gaze == .zero, "figure \(i) at \(snapshot.tick)")
        }
    }
}

@Test
@MainActor
func aPhoneReaderIsPensiveUntilACatchTakesPriority() throws {
    let s = session()
    ticks(s, 4414)
    let fan = try #require(s.snapshot.ride.interlude.on?.fan)
    let reading = CrowdPerformance.state(of: fan, snapshot: s.snapshot, presenter: s.presenter, seed: s.parameters.seed)
    #expect(reading.pose == .phone && reading.signal == .pensive)
    var catching = s.snapshot
    catching.crowd.states[fan] = .catching
    let caught = CrowdPerformance.state(of: fan, snapshot: catching, presenter: s.presenter, seed: s.parameters.seed)
    #expect(caught.pose == .receiving && caught.signal == .happy, "an active catch comes first")
}

// MARK: M03–M04 · the miniature (chapter 26)

@Test
func theMiniatureHeadFollowsTheStudyAboutTheCollar() throws {
    let degrees: (Int) -> Float = { CollectibleArt.tilt(ticksSinceLift: $0) * 180 / .pi }
    #expect(abs(degrees(0)) < 1e-4 && abs(degrees(4) - 7) < 1e-3 && abs(degrees(10) + 3) < 1e-3 && abs(degrees(18)) < 1e-4)
    #expect(abs(degrees(-5)) < 1e-4 && abs(degrees(400)) < 1e-4, "one wobble source, once, from the hand lift")
    // Eased between samples: monotonic within each segment.
    for t in 0..<4 { #expect(degrees(t + 1) >= degrees(t)) }
    for t in 4..<10 { #expect(degrees(t + 1) <= degrees(t)) }
    for t in 10..<18 { #expect(degrees(t + 1) >= degrees(t)) }
    // The chin clears the collar and the body at both extremes.
    let skin = try field()
    let built = try #require(CollectibleArt.constructed(skin, lit: false))
    let pivot = CollectibleArt.pivot(built)
    let body = built.body.filter { $0.name != "doll-neck" }.map { $0.centre.y + $0.radii.y }.max() ?? 0
    #expect(abs(pivot.y - body) < 1e-5, "the head turns at the top of the collar")
    for extreme in [Float(7), -3] {
        let model = CollectibleArt.constructedModel(built, lit: Paint(1, 1, 1), signal: .happy, tilt: extreme * .pi / 180, isLit: false)
        let jaw = try #require(model.parts.first { $0.name == "doll-jaw" })
        let reach: Float = ((jaw.ax.y * jaw.radii.x) * (jaw.ax.y * jaw.radii.x) + (jaw.ay.y * jaw.radii.y) * (jaw.ay.y * jaw.radii.y)
            + (jaw.az.y * jaw.radii.z) * (jaw.az.y * jaw.radii.z)).squareRoot()
        #expect(jaw.centre.y - reach > pivot.y + 0.005, "chin at \(extreme)°")
    }
}

// MARK: M05 · four waves of four, by identity (chapter 27)

@Test
func theDeliveryScheduleMatchesTheLibraryAndTheCountTable() throws {
    #expect(DeliveryTiming.waves == Int(FC_DELIVERY_WAVES) && DeliveryTiming.perWave == Int(FC_DELIVERY_PER_WAVE))
    #expect(DeliveryTiming.waveDelay == Int(FC_DELIVERY_WAVE_DELAY) && DeliveryTiming.travel == Int(FC_DELIVERY_TRAVEL))
    #expect(DeliveryTiming.markAge == Int(FC_DELIVERY_MARK_AGE) && DeliveryTiming.cleanupAge == Int(FC_DELIVERY_CLEANUP_AGE))
    #expect(DeliveryTiming.singleTravel == Int(FC_DELIVERY_SINGLE_TRAVEL))
    let d = Delivery(id: DeliveryID(generation: 0, tick: 0, ordinal: 0), item: .hotDog, recipient: 40, part: 0, requester: 40, departure: false,
                     from: .zero, away: .zero, gripPosition: 1)
    for age in -2...80 {
        for holds in [false, true] {
            let swift = d.pieces(at: age, holdsGrip: holds)
            var raw = [fc_piece_state](repeating: fc_piece_state(), count: 16)
            let n = raw.withUnsafeMutableBufferPointer { fc_delivery_pieces(Int32(age), 1, 1, 1, holds ? 1 : 0, $0.baseAddress, 16) }
            #expect(Int(n) == swift.count)
            for (view, c) in zip(swift, raw) {
                let kind: Int32
                switch view.state {
                case .waiting: kind = 0
                case .travelling(let k): kind = 1; #expect(abs(k - c.progress) < 1e-6)
                case .attached(let slot): kind = 2; #expect(Int32(slot) == c.slot)
                case .held: kind = 3
                case .falling(let slot, let k): kind = 4; #expect(Int32(slot) == c.slot && abs(k - c.progress) < 1e-6)
                case .cleared: kind = 5
                }
                #expect(c.kind == kind, "age \(age) holds \(holds) piece \(view.id.index)")
            }
        }
    }
    // The chapter 27 table for one uninterrupted hit with a free receiving hand: yet to start, in flight, arrived (the held
    // item included) and in grip, always sixteen.
    let rows: [(ClosedRange<Int>, Int, Int, Int, Int)] = [(0...5, 12, 4, 0, 0), (6...11, 8, 8, 0, 0), (12...17, 4, 12, 0, 0), (18...29, 0, 16, 0, 0),
                                                          (30...35, 0, 12, 4, 1), (36...41, 0, 8, 8, 1), (42...47, 0, 4, 12, 1), (48...48, 0, 0, 16, 1)]
    for row in rows {
        for age in row.0 {
            let views = d.pieces(at: age, holdsGrip: age >= DeliveryTiming.travel)
            let waiting = views.filter { $0.state == .waiting }.count
            let flying = views.filter { if case .travelling = $0.state { true } else { false } }.count
            let arrived = views.filter(\.state.isOnRecipient).count
            let held = views.filter { $0.state == .held }.count
            #expect(waiting == row.1 && flying == row.2 && arrived == row.3 && held == row.4, "age \(age)")
            #expect(waiting + flying + arrived == DeliveryTiming.pieces && Set(views.map(\.id)).count == DeliveryTiming.pieces)
        }
    }
}

@Test
func arrivalsLieAtVariedAnglesAndTurnIntoThemWithoutARoll() throws {
    let skin = try field()
    let shapes = try SkinLibrary.stage("shapes").get()
    let v = try #require(skin.people[.spectatorAdult]?.first)
    let s = FigureRig.seated(v.figure.build, pose: .receiving, headHeight: headHeight, style: .rounded)
    var stacked = v.figure
    stacked.style = .stacked
    var turns: Set<Int> = []
    for i in 0..<DeliveryTiming.pieces {
        let a = FigureAnchoring.slot(i, recipe: v.figure, skeleton: s), b = FigureAnchoring.slot(i, recipe: stacked, skeleton: s)
        // Shapes keeps its slot positions and shares the turns: the same frame from the same skeleton.
        #expect(distance(a.centre, b.centre) < 1e-4 && distance(a.ax, b.ax) < 1e-4 && distance(a.ay, b.ay) < 1e-4, "slot \(i)")
        #expect(abs(FigureRig.length(a.ax) - 1) < 1e-4 && abs(FigureRig.dot(a.ax, a.ay)) < 1e-4)
        turns.insert(Int((atan2(a.ax.z, a.ax.x) * 180 / .pi).rounded()))
    }
    #expect(turns.count >= 12, "the pile reads as loose food, not parallel units")
    #expect(shapes.people[.spectatorAdult]?.first?.figure.style == .stacked)
    // Each unit turns along its path into a resting frame chosen end for end once, so no tick turns it far and contact
    // never flips it.
    let from = SIMD3<Float>(4, 1.9, -6)
    for i in 0..<DeliveryTiming.pieces {
        let rest = FieldFigures.rest(from: from, resting: FigureAnchoring.slot(i, recipe: v.figure, skeleton: s), wave: i / 4, position: i % 4)
        var last: Placement?
        for tick in 0..<DeliveryTiming.travel {
            let k = Float(tick) / Float(DeliveryTiming.travel)
            let path = DeliveryArt.travel(from: from, to: rest.centre, wave: i / 4, position: i % 4, k: k)
            let placed = FieldFigures.settle(path, toward: rest, k: k)
            if k < 0.75 { #expect(distance(placed.ax, path.ax) < 1e-5 && distance(placed.centre, path.centre) < 1e-6) }
            if let last { #expect(FigureRig.dot(last.ax, placed.ax) > cos(Float.pi / 6), "piece \(i) at \(tick)") }
            last = placed
        }
        // Arrival: the last travelling sample is already within a few degrees of the resting frame, same end first.
        let landing = try #require(last)
        #expect(FigureRig.dot(landing.ax, rest.ax) > cos(Float.pi / 18), "piece \(i) lands without a roll")
    }
}

// MARK: M07 · one grip and separate histories (chapter 27)

@Test
func theSecondDeliveryTakesTheHandAtItsFirstArrivalAndTheFirstPieceRejoinsItsGroup() throws {
    let run = synthetic([110: [hit(40)], 122: [hit(40, 1)]], catching: [40: 110...250])
    var presenter = StadiumPresenter(generation: 0, seed: run.parameters.seed, parameters: run.parameters)
    var firstGrip: [Int: PieceState] = [:]
    var gripSlot = -1
    for s in run.snapshots {
        presenter.consume(s, parameters: run.parameters, figures: run.figures)
        let held = presenter.deliveries.flatMap { presenter.pieces($0) }.filter { $0.state == .held }
        #expect(held.count <= 1, "a hand never holds two items at \(s.tick)")
        guard let first = presenter.deliveries.first(where: { $0.id.tick == 110 }) else { continue }
        let views = presenter.pieces(first)
        gripSlot = first.gripPosition
        firstGrip[s.tick] = views.first { $0.id.wave == 0 && $0.id.position == first.gripPosition }?.state
        #expect(Set(views.map(\.id)).count == DeliveryTiming.pieces, "each delivery accounts for its own sixteen")
    }
    // Held from age 30 through 41; at 42 the second delivery's first arrival takes the hand and the displaced piece
    // returns to its own group, which is still settling.
    for tick in 140...151 { #expect(firstGrip[tick] == .held, "age \(tick - 110)") }
    for tick in 152...158 { #expect(firstGrip[tick] == .attached(slot: gripSlot), "age \(tick - 110)") }
    // It falls with its group and retires on the accepted cleanup interval, never early.
    for tick in 159...181 {
        if case .falling = try #require(firstGrip[tick]) {} else { Issue.record("age \(tick - 110) falls with its group") }
    }
    #expect(firstGrip.values.allSatisfy { $0 != .cleared } && firstGrip[182] == nil)
}

@Test
func theFirstCompletedMarksPersistThroughRepeatHits() throws {
    // A at 0 and A at 12, then A again after staining at 90; B at 14 beside them.
    let run = synthetic([110: [hit(40)], 122: [hit(40, 1)], 124: [hit(41)], 200: [hit(40)]],
                        catching: [40: 110...290, 41: 124...213])
    var presenter = StadiumPresenter(generation: 0, seed: run.parameters.seed, parameters: run.parameters)
    var marks: [Int: [Mark]] = [:]
    for s in run.snapshots {
        presenter.consume(s, parameters: run.parameters, figures: run.figures)
        marks[s.tick] = presenter.residue.marks(for: 40)
        if s.tick == 157 { #expect(presenter.residue.marks(for: 40).isEmpty, "not before age 48") }
        if s.tick == 171 { #expect(presenter.residue.marks(for: 41).isEmpty, "B's marks wait for B's own age 48") }
        if s.tick == 172 { #expect(presenter.residue.marks(for: 41).count == ResidueBook.marksPerSet) }
    }
    let first = try #require(marks[158])
    #expect(first.count == ResidueBook.marksPerSet)
    for tick in [170, 200, 248, 260, 400] {
        #expect(marks[tick] == first, "the first completed marks keep their placement at \(tick)")
    }
    #expect(presenter.residue.hits[40] == 3 && presenter.residue.marked == [40, 41])
    // Rebuilding from the events gives the same marks; a fresh generation begins clean.
    let rebuilt = StadiumPresenter.rebuild(run.snapshots, through: 400, generation: 0, seed: run.parameters.seed, parameters: run.parameters,
                                           figures: run.figures)
    #expect(rebuilt.residue == presenter.residue)
    #expect(StadiumPresenter(generation: 1, seed: run.parameters.seed, parameters: run.parameters).residue.marked.isEmpty)
}

@Test
func twoPeopleHitTwelveTicksApartAreMarkedAtTheirOwnAge48() throws {
    // A at 0, B at 12 (chapter 27): A at 48, B at 60, nobody else, whichever portrait is shown.
    let run = synthetic([110: [hit(40)], 122: [hit(41)]], catching: [40: 110...199, 41: 122...211])
    var presenter = StadiumPresenter(generation: 0, seed: run.parameters.seed, parameters: run.parameters)
    for s in run.snapshots {
        presenter.consume(s, parameters: run.parameters, figures: run.figures)
        let a = presenter.residue.marks(for: 40).count, b = presenter.residue.marks(for: 41).count
        #expect(a == (s.tick >= 158 ? ResidueBook.marksPerSet : 0), "A at \(s.tick)")
        #expect(b == (s.tick >= 170 ? ResidueBook.marksPerSet : 0), "B at \(s.tick)")
        #expect(presenter.residue.marked.allSatisfy { $0 == 40 || $0 == 41 }, "no one else is marked at \(s.tick)")
    }
}
