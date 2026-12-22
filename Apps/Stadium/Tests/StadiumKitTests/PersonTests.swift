// Milestone B: one person and one delivery, in both packages (chapter 12, B01–B07).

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

@MainActor
private func play(_ s: StadiumSession, _ hand: inout StadiumScript.Hand, most: Int = 3000, until done: (StadiumSession) -> Bool) {
    for _ in 0..<most {
        let f = hand.input(s.game, at: s.game.tick).finger
        let at = CGPoint(x: f.x.double, y: f.y.double)
        switch f.phase {
        case .began: s.fingerBegan(at: at)
        case .moved: s.fingerMoved(to: at)
        case .ended: s.fingerEnded(at: at)
        case .cancelled: s.fingerCancelled()
        case .none: break
        }
        s.advance()
        if done(s) { return }
    }
}

private func length(_ v: SIMD3<Float>) -> Float { (v * v).sum().squareRoot() }

/// Whether a figure-local point lies inside a part.
private func contains(_ part: FigurePart, _ p: SIMD3<Float>) -> Bool {
    let d = p - part.centre
    let u = SIMD3<Float>(FigureRig.dot(d, part.ax) / part.radii.x, FigureRig.dot(d, part.ay) / part.radii.y, FigureRig.dot(d, part.az) / part.radii.z)
    switch part.shape {
    case .ellipsoid: return (u * u).sum() <= 1
    case .box: return abs(u.x) <= 1 && abs(u.y) <= 1 && abs(u.z) <= 1
    }
}

private let trunkNames: Set<String> = ["head", "hair", "hair-back", "hair-bun", "ear", "cap", "cap-brim", "hat", "hat-brim", "headband",
                                       "glasses", "neck", "scarf", "chest", "belly", "stripe", "band", "pelvis"]

private func trunk(_ d: PersonDepiction) -> [FigurePart] { d.model.parts.filter { trunkNames.contains($0.name) } }

private func state(_ pose: FigurePoseKind, _ signal: FaceSignal = .pensive, gaze: SIMD2<Float> = .zero) -> PersonState {
    PersonState(pose: pose, signal: signal, gaze: gaze)
}

private func fired(_ s: StadiumSnapshot) -> [(item: Item, figure: Int)] {
    var out: [(item: Item, figure: Int)] = []
    for e in s.ride.events {
        if case .fired(let item, let figure, _, _) = e { out.append((item: item, figure: figure)) }
    }
    return out
}

private let headHeight = Float(StandsParameters.stadium.headHeight.double)

// MARK: B01 · one person fitted to a seat

@Test
func everyStudyFitsItsSeatItsRangeAndTheLogicalTargets() throws {
    let figures = StandsParameters.stadium.figures()
    for id in SkinLibrary.ids {
        let skin = try SkinLibrary.stage(id).get()
        for role in SkinRole.spectators {
            for v in try #require(skin.people[role]) {
                let b = v.figure.build
                let heads = b.standingHeads
                switch role {
                case .spectatorChild: #expect(heads >= 3.0 && heads <= 4.0 && b.shoulders >= 0.95 && b.shoulders <= 1.35, "\(v.id)")
                case .spectatorTeen: #expect(heads >= 4.1 && heads <= 4.7 && b.shoulders >= 1.15 && b.shoulders <= 1.45, "\(v.id)")
                default: #expect(heads >= 4.0 && heads <= 4.6 && b.shoulders >= 1.4 && b.shoulders <= 1.8, "\(v.id)")
                }
                // Adults plant both soles; children keep air below both soles on their fitted seat.
                let rest = FigureRig.seated(b, pose: .seated, headHeight: headHeight)
                if role == .spectatorChild { #expect(!rest.planted && rest.seatHeight > 0.6, "\(v.id)") }
                if role == .spectatorAdult || role == .spectatorOlderAdult { #expect(rest.planted, "\(v.id)") }
                for (i, f) in [(5, figures[5]), (100, figures[100]), (191, figures[191])] {
                    let frame = PersonFrame.seated(f, build: b, headHeight: headHeight)
                    for accommodation in [Accommodation.seat, .wheelchair] {
                        let d = PersonDepiction.seated(v, accommodation: accommodation, state: state(.seated), headHeight: headHeight)
                        // The bare head centre sits on the logical head; aiming at either canonical centre hits that body area.
                        #expect(length(frame.world(d.anchors.head) - SceneMapping.scene(f.head)) < 1e-3, "\(v.id) seat \(i)")
                        let head = frame.local(SceneMapping.scene(f.head)), torso = frame.local(SceneMapping.scene(f.torso))
                        #expect(d.model.parts.contains { $0.name == "head" && contains($0, head) }, "\(v.id)")
                        #expect(d.model.parts.contains { ["chest", "belly", "band", "pelvis"].contains($0.name) && contains($0, torso) },
                                "\(v.id) torso target \(torso)")
                        if accommodation == .wheelchair {
                            // A mobility device: wheels and casters stand on one surface and the feet rest on the footplate.
                            let support = SupportArt.parts(d, look: .field)
                            let contacts = SupportArt.contacts(support)
                            let surface = max(-d.skeleton.seatHeight, -SupportArt.wheelchairSeat)
                            #expect(contacts.count == 4 && contacts.allSatisfy { abs($0 - surface) < 1e-4 }, "\(v.id) \(contacts)")
                            #expect(d.skeleton.planted && d.footplate > surface && d.skeleton.toes.allSatisfy { $0.y >= d.footplate - 1e-4 })
                        }
                    }
                }
            }
        }
    }
}

@Test
func theThoughtOriginFollowsTheVisibleCrownForEveryHairAndHeadwear() throws {
    let skin = try SkinLibrary.stage("field").get()
    var crowns: Set<Float> = []
    for role in SkinRole.spectators {
        let base = try #require(skin.people[role]?.first)
        for hair in HairStyle.allCases {
            for accessory in Accessory.allCases {
                var v = base
                v.figure.look.hairStyle = hair
                v.figure.look.accessory = accessory
                for pose in FigurePoseKind.spectator {
                    let d = PersonDepiction.seated(v, accommodation: .seat, state: state(pose), headHeight: headHeight)
                    let top = d.model.parts.filter { FigureAnchoring.headwear.contains($0.name) }.map(FigureAnchoring.top).max() ?? -9
                    // The crown is the top of every visible head, hair and headwear part in this pose.
                    #expect(abs(d.anchors.crown.y - top) < 1e-5, "\(role) \(hair) \(accessory) \(pose)")
                    #expect(abs(d.anchors.thought.y - d.anchors.crown.y - FigureAnchoring.thoughtGap) < 1e-5)
                    if pose == .seated { crowns.insert(d.anchors.crown.y) }
                }
            }
        }
    }
    #expect(crowns.count > 4, "hair and headwear change the visible crown")
    // One trail leads from the origin: its first element sits on the origin, directly above the crown.
    let first = try #require(ThoughtCloud.layout().trail.first)
    #expect(first.x == 0 && abs(first.y - first.z) < 1e-6)
}

// MARK: B02 · spin, settle and reveal

@Test
func headAndTorsoHoldStillThroughSpinSettleAndReveal() throws {
    for id in SkinLibrary.ids {
        let skin = try SkinLibrary.stage(id).get()
        for v in SkinRole.spectators.flatMap({ skin.people[$0] ?? [] }) {
            let rest = PersonDepiction.seated(v, accommodation: .seat, state: state(.seated), headHeight: headHeight)
            let restPupils = rest.model.parts.filter { $0.name == "pupil" }.map(\.radii)
            for pose in [FigurePoseKind.seated, .request] {
                for signal in FaceSignal.allCases {
                    let d = PersonDepiction.seated(v, accommodation: .seat, state: state(pose, signal, gaze: SIMD2<Float>(0, 0.3)),
                                                   headHeight: headHeight)
                    #expect(trunk(d) == trunk(rest), "\(v.id) \(pose) \(signal)")
                    // One pupil size whatever the expression; only the mouth carries it.
                    #expect(d.model.parts.filter { $0.name == "pupil" }.map(\.radii) == restPupils)
                }
            }
            let mouths = Set(FaceSignal.allCases.map { "\(FaceArt.mouths($0, style: v.figure.style))" })
            #expect(mouths.count == FaceSignal.allCases.count, "six distinct mouths for \(v.id)")
        }
    }
}

@Test
func theCloudIsOneContinuousFillWithoutARectangularBackdrop() {
    let palette = ThoughtPalette(fill: Paint(1, 1, 1), ink: Paint(0, 0, 0))
    for style in SkinStyle.allCases {
        let l = ThoughtCloud.layout()
        let shapes = ThoughtCloud.shapes(for: ThoughtArtwork.Key(symbol: .star, next: .star, step: 0), style: style, palette: palette)
        for shape in shapes where shape.layer == .bubble {
            let xs = Set(shape.points.map(\.x)), ys = Set(shape.points.map(\.y))
            #expect(!(shape.points.count == 4 && xs.count == 2 && ys.count == 2), "an axis-aligned backdrop in \(style)")
        }
        let fills = shapes.filter { $0.layer == .bubble && $0.paint == palette.fill }
        var body = 0
        for fill in fills {
            let c = fill.points.reduce(SIMD2<Float>.zero, +) / Float(fill.points.count)
            if l.trail.contains(where: { abs($0.x - c.x) < 1e-4 && abs($0.y - c.y) < 1e-4 }) { continue }
            let u = (c - l.centre) / l.radii
            #expect((u * u).sum() < 1, "every part of the cloud body overlaps one fill")
            body += 1
        }
        #expect(body >= 1 && fills.count == body + l.trail.count)
    }
}

@Test
@MainActor
func theRequestFollowsTheCoresRevisedReveal() throws {
    let s = session()
    while RideRig.live(s.snapshot) == nil && s.tick < 3000 { s.advance() }
    var snapshot = s.snapshot
    var inc = try #require(snapshot.ride.incident)
    // The core can defer a reveal while its subject cannot be shown: always use the revised ticks.
    inc.start += 45
    inc.end += 45
    snapshot.ride.incident = inc
    let context = s.portraitContext
    let identity = try #require(context.key(inc.figure, snapshot: snapshot)).variant
    for tick in [inc.start - 1, inc.start, inc.end - 1, inc.end] {
        snapshot.tick = tick
        let phase = FanThought(figure: inc.figure, start: inc.start, end: inc.end, spinTicks: inc.start - inc.beep, symbol: inc.symbol).phase(at: tick)
        snapshot.crowd.states[inc.figure] = phase.map { CrowdState($0) } ?? .seated
        let frame = try #require(inc.thought(at: tick))
        #expect(frame.isSpinning == (tick < inc.start) && (tick < inc.start || frame.symbol == inc.symbol))
        let key = try #require(context.key(inc.figure, snapshot: snapshot))
        let requesting = tick >= inc.start && tick < inc.end && inc.symbol.requiresHotDog
        #expect(key.variant == identity && (key.state.pose == .request) == requesting, "tick \(tick)")
    }
}

// MARK: B03–B04 · deliveries and residue

@Test
func oneServedHotDogArrivesInFourWavesOfFourAndMarksOnlyItsRecipient() throws {
    let p = StadiumParameters.stadium
    let snapshots = StadiumScript.recording(kind: .ride, parameters: p).replay()
    let figures = StadiumGame(parameters: p).figures
    let shot = try #require(snapshots.first { s in fired(s).contains { $0.item == .hotDog && $0.figure == 85 } })
    let t0 = shot.tick
    #expect(shot.ride.lastResult?.result == .served)
    var presenter = StadiumPresenter(generation: 0, seed: p.seed, parameters: p)
    var resting: [Int: Int] = [:], held: [Int: Int] = [:], marks: [Int: Int] = [:]
    for s in snapshots where s.tick <= t0 + 100 {
        presenter.consume(s, parameters: p, figures: figures)
        let age = s.tick - t0
        guard age >= 0 else { continue }
        let mine = presenter.deliveries.filter { $0.id.tick == t0 }
        #expect(mine.count <= 1)
        let pieces = mine.flatMap { presenter.pieces($0) }
        #expect(Set(pieces.map(\.id)).count == pieces.count && pieces.count <= DeliveryTiming.pieces)
        resting[age] = pieces.filter { $0.state.isOnRecipient }.count
        held[age] = pieces.filter { $0.state == .held }.count
        marks[age] = presenter.residue.marks(for: 85).count
    }
    #expect([29, 30, 36, 42, 47, 48].map { resting[$0] ?? -1 } == [0, 4, 8, 12, 12, 16])
    #expect((0..<30).allSatisfy { held[$0] == 0 } && (30...89).allSatisfy { held[$0] == 1 }, "one grip transfer, held through the catch pose")
    #expect(marks[47] == 0 && marks[48] == ResidueBook.marksPerSet && presenter.residue.marked == [85])
    #expect(snapshots.filter { s in fired(s).contains { $0.figure == 85 } }.count == 1, "one result")
}

@Test
func onlyAnActualHotDogRecipientIsMarkedInEveryScriptedRun() throws {
    var runs: [(String, StadiumRecording)] = [("ride", StadiumScript.recording(kind: .ride))]
    for v in StadiumScript.variants {
        runs.append((v.kind.rawValue, StadiumScript.recording(kind: v.kind, parameters: StadiumScript.parameters(v), ticks: StadiumScript.variantTicks)))
    }
    for (name, recording) in runs {
        let p = recording.parameters
        let snapshots = recording.replay()
        let figures = StadiumGame(parameters: p).figures
        let last = snapshots.last?.tick ?? 0
        var expected = Set<Int>()
        var hits = 0
        for s in snapshots {
            for f in fired(s) where f.item == .hotDog && f.figure >= 0 && s.tick + DeliveryTiming.markAge <= last {
                expected.insert(f.figure)
                hits += 1
            }
        }
        let presenter = StadiumPresenter.rebuild(snapshots, through: last, generation: 0, seed: p.seed, parameters: p, figures: figures)
        #expect(Set(presenter.residue.marked) == expected, "\(name)")
        #expect(presenter.residue.hits.values.reduce(0, +) == hits, "\(name)")
    }
}

/// A quiet stretch of the scripted ride with chosen events and catch states written in.
private func synthetic(_ events: [Int: [RideEvent]], catching: [Int: ClosedRange<Int>] = [:], incident: Incident? = nil,
                       from first: Int = 100, through last: Int = 400) -> (snapshots: [StadiumSnapshot], parameters: StadiumParameters, figures: [Figure]) {
    let p = StadiumParameters.stadium
    let base = StadiumScript.recording(kind: .ride, parameters: p, ticks: last + 1).replay()
    var out: [StadiumSnapshot] = []
    for var s in base where s.tick >= first && s.tick <= last {
        s.ride.events = events[s.tick] ?? []
        s.ride.incident = incident
        for (figure, range) in catching where range.contains(s.tick) { s.crowd.states[figure] = .catching }
        out.append(s)
    }
    return (out, p, StadiumGame(parameters: p).figures)
}

@Test
func missesAndSingleItemsLeaveNoResidue() throws {
    let distance = Fixed(30.0)
    let run = synthetic([120: [.fired(item: .hotDog, figure: -1, part: -1, distance: .zero)],
                         140: [.fired(item: .bun, figure: 40, part: 1, distance: distance)],
                         160: [.fired(item: .mustard, figure: 41, part: 0, distance: distance)]])
    var presenter = StadiumPresenter(generation: 3, seed: run.parameters.seed, parameters: run.parameters)
    var missInFlight = 0
    for s in run.snapshots {
        presenter.consume(s, parameters: run.parameters, figures: run.figures)
        if let miss = presenter.deliveries.first(where: { $0.recipient == nil }) {
            let flying = presenter.pieces(miss).filter { if case .travelling = $0.state { true } else { false } }.count
            missInFlight = max(missInFlight, flying)
        }
        for d in presenter.deliveries where !d.hotDogs { #expect(presenter.pieces(d).count == 1) }
    }
    #expect(missInFlight == DeliveryTiming.pieces, "a miss keeps the visual flight count")
    #expect(presenter.residue.marked.isEmpty && presenter.residue.hits.isEmpty)
}

@Test
func aWrongRecipientOrEarlyCatchMarksWhoeverTheFoodReached() throws {
    // Fan 60 asked; the hot dog reached fan 61 first, then fan 60 before the reveal.
    var asked = Incident(beep: 50, figure: 60, garden: false, symbol: .hotDog, start: 350, end: 410)
    asked.locked = 1
    let distance = Fixed(30.0)
    let run = synthetic([150: [.fired(item: .hotDog, figure: 61, part: 0, distance: distance)],
                         200: [.fired(item: .hotDog, figure: 60, part: 1, distance: distance)]],
                        catching: [61: 150...239, 60: 200...289], incident: asked)
    var presenter = StadiumPresenter(generation: 0, seed: run.parameters.seed, parameters: run.parameters)
    var signals: [Int: FaceSignal] = [:]
    let skin = try SkinLibrary.stage("field").get()
    let cast = CrowdCast.cast(skin: skin, seed: run.parameters.seed, stands: run.parameters.stands)
    for s in run.snapshots {
        presenter.consume(s, parameters: run.parameters, figures: run.figures)
        let context = PortraitContext(parameters: run.parameters, figures: run.figures, skin: skin, cast: cast, presenter: presenter)
        if s.tick == 210 || s.tick == 230 { signals[s.tick] = context.key(60, snapshot: s)?.state.signal }
        if s.tick == 160 { #expect(presenter.deliveries.first?.requester == 60 && presenter.deliveries.first?.recipient == 61) }
    }
    #expect(Set(presenter.residue.marked) == [60, 61])
    // Revision 3 (chapter 22): a catch is happy from the first tick, even early or unintended; the verdict on the
    // decision stays the board's.
    #expect(signals[210] == .happy && signals[230] == .happy)
}

// MARK: B05–B06 · identity, rebuild and overlap

@Test
@MainActor
func marksFollowOneIndividualThroughEveryViewAndPlayAgainClearsThem() throws {
    let s = session()
    var hand = StadiumScript.Hand(.right)
    play(s, &hand) { $0.snapshot.ride.lastResult != nil }
    let recipient = try #require(fired(s.snapshot).first { $0.item == .hotDog && $0.figure >= 0 }).figure
    let member = try #require(s.cast.member(recipient))
    let twin = try #require(s.cast.members.first { $0.index != recipient && $0.variant.id == member.variant.id })
    ticks(s, DeliveryTiming.markAge)
    let marks = s.presenter.residue.marks(for: recipient)
    #expect(marks.count == ResidueBook.marksPerSet && s.presenter.residue.marks(for: twin.index).isEmpty)
    #expect(s.presenter.residue.marked == [recipient], "other instances of the same variant stay clean")
    // The same marks attach to the same individual in every pose a view can show.
    let context = s.portraitContext
    for pose in FigurePoseKind.spectator {
        let key = PersonKey(variant: member.variant.id, accommodation: member.accommodation, state: state(pose), holding: false)
        let d = try #require(context.depiction(recipient, key: key))
        for m in marks {
            let place = try #require(FigureAnchoring.mark(m, model: d.model, recipe: d.variant.figure, skeleton: d.skeleton))
            let nearest = d.model.parts.map { length($0.centre - place.centre) - max($0.radii.x, max($0.radii.y, $0.radii.z)) }.min() ?? 1
            #expect(nearest < 0.02, "\(m.region) floats off the body in \(pose)")
        }
    }
    let shot = try #require(s.crewShot())
    #expect(!shot.parts(.mark).isEmpty)
    ticks(s, 600)
    #expect(s.presenter.residue.marks(for: recipient) == marks || s.presenter.residue.hits[recipient, default: 0] > 1)
    let generation = s.presenter.generation
    s.playAgain()
    s.stop()
    #expect(s.presenter.residue.marked.isEmpty && s.presenter.deliveries.isEmpty && s.presenter.generation == generation + 1)
}

@Test
func presentationRebuildsTheSameFromAnyTickAndRewindsCleanly() throws {
    let p = StadiumParameters.stadium
    let snapshots = StadiumScript.recording(kind: .ride, parameters: p).replay()
    let figures = StadiumGame(parameters: p).figures
    let contact = try #require(snapshots.first { s in fired(s).contains { $0.figure >= 0 } }).tick
    var live = StadiumPresenter(generation: 0, seed: p.seed, parameters: p)
    for s in snapshots where s.tick <= contact + 51 {
        live.consume(s, parameters: p, figures: figures)
        var again = live
        again.consume(s, parameters: p, figures: figures)
        #expect(again == live, "revisiting tick \(s.tick)")
        if s.tick >= contact + 29 {
            let rebuilt = StadiumPresenter.rebuild(snapshots, through: s.tick, generation: 0, seed: p.seed, parameters: p, figures: figures)
            #expect(rebuilt == live, "rebuilt at \(s.tick)")
        }
    }
    let rewound = StadiumPresenter.rebuild(snapshots, through: contact - 1, generation: 0, seed: p.seed, parameters: p, figures: figures)
    #expect(rewound.residue.marked.isEmpty && rewound.deliveries.allSatisfy { $0.id.tick < contact })
}

@Test
func overlappingDeliveriesShareOneHandAndKeepBoundedMarks() throws {
    let distance = Fixed(30.0)
    let run = synthetic([110: [.fired(item: .hotDog, figure: 40, part: 0, distance: distance)],
                         120: [.fired(item: .hotDog, figure: 40, part: 1, distance: distance)],
                         130: [.fired(item: .hotDog, figure: 40, part: 0, distance: distance)]],
                        catching: [40: 110...219])
    var presenter = StadiumPresenter(generation: 0, seed: run.parameters.seed, parameters: run.parameters)
    var owners: [Int: Int] = [:]
    for s in run.snapshots {
        presenter.consume(s, parameters: run.parameters, figures: run.figures)
        let holding = presenter.deliveries.filter { presenter.holdsGrip($0) }
        #expect(holding.count <= 1, "one receiving hand at \(s.tick)")
        let held = presenter.deliveries.flatMap { presenter.pieces($0) }.filter { $0.state == .held }
        #expect(held.count == holding.count)
        if let d = holding.first { owners[s.tick] = d.id.tick }
        let ids = presenter.deliveries.flatMap { presenter.pieces($0) }.map(\.id)
        #expect(Set(ids).count == ids.count)
    }
    #expect(owners[140] == 110 && owners[150] == 120 && owners[160] == 130 && owners[219] == 130 && owners[220] == nil)
    #expect(presenter.residue.hits[40] == 3 && presenter.residue.marks(for: 40).count == ResidueBook.maximumMarksPerFigure)
}

// MARK: B07 · the phone visit's delivery

@Test
@MainActor
func thePhoneVisitDeliversOnceWithoutARequestResult() throws {
    let s = session()
    ticks(s, 4414)
    #expect(s.snapshot.ride.interlude.on?.isBrowsing == true && s.snapshot.ride.interlude.on?.fan == 153)
    let tally = s.snapshot.ride.tally, result = s.snapshot.ride.lastResult, completed = s.snapshot.ride.interlude.count
    s.phoneDone()
    ticks(s, 1)
    #expect(fired(s.snapshot).map(\.figure) == [153])
    let delivery = try #require(s.presenter.deliveries.last)
    #expect(s.presenter.deliveries.count == 1 && delivery.departure && delivery.recipient == 153 && delivery.requester == nil)
    ticks(s, DeliveryTiming.markAge)
    #expect(s.presenter.residue.marked == [153] && s.presenter.residue.marks(for: 153).count == ResidueBook.marksPerSet)
    ticks(s, 4565 - s.tick)
    #expect(s.snapshot.ride.interlude.on == nil && s.snapshot.ride.interlude.count == completed + 1)
    #expect(s.snapshot.ride.tally.served == tally.served && s.snapshot.ride.tally.points == tally.points)
    #expect(s.snapshot.ride.lastResult == result, "no new request result")
    #expect(s.presenter.residue.hits[153] == 1)
}
