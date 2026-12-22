// Milestone D: camera, interface and sound (chapter 12, D01–D07). The device-only parts of D05–D07
// (rotation, VoiceOver, audio routes and interruptions) are recorded as manual checks; what can be
// checked in code is checked here.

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
private func session(_ skin: String = SkinLibrary.defaultID, parameters: StadiumParameters = .stadium) -> StadiumSession {
    let s = StadiumSession(skin: skin)
    s.preferences = nil
    s.audioOutput = .off
    s.stop()
    s.reset(to: parameters)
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

/// A call as the core would record it; the core keeps its initializer internal, so decode one.
private func call(_ outcome: ThrowOutcome, at tick: Int) throws -> ThrowStatus {
    let json = #"{"captured":\#(tick - 30),"released":\#(tick - 20),"who":0,"by":1,"outcome":\#(outcome.rawValue),"points":100,"call":\#(tick)}"#
    return try JSONDecoder().decode(ThrowStatus.self, from: Data(json.utf8))
}

private func result(_ shot: ShotResult, at tick: Int) -> AlarmResult {
    AlarmResult(beep: 0, figure: 12, garden: false, symbol: .hotDog, item: .hotDog, result: shot, endTick: tick, shot: -1)
}

/// One constructed tick: a program, an optional result decided at `resultTick`, and the call already on the snapshot.
private func constructed(_ base: StadiumSnapshot, at t: Int, crew: CrewSubject = .pitcher, native: Bool = false, featured: Incident? = nil,
                         resultTick: Int? = nil) -> StadiumSnapshot {
    var s = base
    s.tick = t
    s.ride.pitcher.crew = crew
    s.ride.whaley.shown = native
    s.ride.incident = featured
    if let resultTick {
        s.ride.lastResult = result(.missedRequest, at: resultTick)
        s.ride.lastResultTick = resultTick
    } else {
        s.ride.lastResult = nil
    }
    return s
}

// MARK: D01 · the proposed centered view, measured and left off for new games

@Test
@MainActor
func theCenteredViewIsMeasuredAndNewGamesKeepTheAcceptedView() throws {
    // Only the factory could apply a profile, and it applies the accepted view.
    #expect(ViewProfile.newSessions == .accepted)
    #expect(ViewProfile.accepted.apply(.stadium) == .stadium)
    #expect(StadiumSession.base(SIMD2(390, 844)) == StadiumParameters.stadium)
    var others = ViewProfile.centered.apply(.stadium)
    #expect(others.ride.view != StadiumParameters.stadium.ride.view)
    others.ride.view = StadiumParameters.stadium.ride.view
    #expect(others == .stadium, "the candidate changes recorded view fields only")
    // Resizing before play restarts with the accepted view; resizing during interaction changes nothing.
    let r = session()
    r.viewResized(SIMD2(393, 852))
    #expect(r.parameters.ride.view == StadiumParameters.stadium.ride.view && r.tick == 0)
    ticks(r, 10)
    #expect(r.fingerBegan(at: CGPoint(x: 120, y: 300)))
    ticks(r, 2)
    let during = r.parameters
    r.viewResized(SIMD2(430, 932))
    #expect(r.parameters == during && r.tick == 12)
    r.fingerEnded(at: CGPoint(x: 120, y: 300))

    let size = SIMD2<Float>(390, 844)
    var chosen: [ViewProfile: [String]] = [:]
    var finals: [ViewProfile: StadiumSnapshot] = [:]
    for profile in ViewProfile.allCases {
        let p = profile.apply(.stadium)
        let s = session(parameters: p)
        let first = s.snapshot
        let opening = try #require(ViewProfile.measure(first, parameters: p, size: size))
        var nearest: (distance: Double, snapshot: StadiumSnapshot)?
        var seen: [String] = []
        for _ in 0..<3200 {
            s.advance()
            let snap = s.snapshot
            if let inc = snap.ride.incident, !seen.contains("\(inc.start):\(inc.figure)") { seen.append("\(inc.start):\(inc.figure)") }
            guard ViewProfile.isOrdinary(snap) else { continue }
            let d = ViewProfile.boardDistance(snap, parameters: p)
            if nearest == nil || d < nearest!.distance { nearest = (d, snap) }
        }
        let pass = try #require(nearest)
        let close = try #require(ViewProfile.measure(pass.snapshot, parameters: p, size: size))
        // The archive: the measured composition of each profile on the standard portrait picture.
        print("D01 \(profile.rawValue) view, opening: \(opening)")
        print("D01 \(profile.rawValue) view, nearest ordinary pass at \(String(format: "%.1f", pass.distance)) m: \(close)")
        print("D01 \(profile.rawValue) view, incidents: \(seen.joined(separator: " "))")
        chosen[profile] = seen
        finals[profile] = s.snapshot
        if profile == .centered {
            #expect(opening.offset < 0.05 && close.offset < 0.05, "the board's midpoint in the central tenth")
            #expect(opening.inside && close.inside, "all four corners and the housing below the inset and menu")
            #expect(close.share > opening.share, "the board grows as the distance closes")
            for wheel in ViewProfile.wheelCentres(pass.snapshot) + ViewProfile.wheelCentres(first) {
                #expect(wheel.x >= 0 && wheel.x <= size.x && wheel.y >= ViewProfile.usableTop && wheel.y <= size.y, "wheel centre \(wheel)")
            }
        }
    }
    // A different view may choose different people with the same seed; the difference is recorded, not hidden.
    if chosen[.accepted] != chosen[.centered] { print("D01 the centered view changes the selected spectators with the same seed") }
    // Both skins agree with each other inside the centered profile.
    let shapes = session(SkinLibrary.ids.first { $0 != SkinLibrary.defaultID } ?? SkinLibrary.defaultID, parameters: ViewProfile.centered.apply(.stadium))
    ticks(shapes, 3200)
    #expect(shapes.snapshot == finals[.centered], "the package never reaches the simulation")
}

// MARK: D03 · overlays decided once over the chosen program

@Test
@MainActor
func aCallKeepsItsOwnClockThroughCutawaysAndResults() throws {
    let s = session()
    let p = s.parameters
    #expect(p.ride.alarm.resultShown == 240)
    var base = s.snapshot
    base.ride.lastThrow = try call(.illegalPitch, at: 100)
    base.ride.lastThrowTick = 100
    base.ride.jumbo.zoom = nil
    base.ride.interlude.on = nil
    // The call is eligible from tick 100 through 339 whether or not it is shown.
    #expect(RideRig.balkCall(constructed(base, at: 99), parameters: p) == nil)
    #expect(RideRig.balkCall(constructed(base, at: 100), parameters: p) == "ILLEGAL PITCH")
    #expect(RideRig.balkCall(constructed(base, at: 339, crew: .fan), parameters: p) == "ILLEGAL PITCH")
    #expect(RideRig.balkCall(constructed(base, at: 340), parameters: p) == nil)
    // A cutaway from 120 through 199 suppresses it; clear at 200 it returns for the remaining 140 ticks only.
    func caption(_ t: Int, resultTick: Int? = nil) -> String? {
        let crew: CrewSubject = (120...199).contains(t) ? .fan : .pitcher
        return RideRig.balkName(constructed(base, at: t, crew: crew, resultTick: resultTick), parameters: p)
    }
    let shown = (90..<460).filter { caption($0) != nil }
    #expect(shown == Array(100...119) + Array(200...339))
    #expect(shown.count - 20 == 140)
    // A result covering 200 through 339 means the call never reappears.
    #expect((200..<460).allSatisfy { caption($0, resultTick: 100) == nil })
    // A result expiring after tick 339 cannot revive it.
    #expect((200..<460).allSatisfy { caption($0, resultTick: 200) == nil })
    #expect(RideRig.resultOnJumbotron(constructed(base, at: 439, resultTick: 200), parameters: p) != nil)
    #expect(RideRig.resultOnJumbotron(constructed(base, at: 440, resultTick: 200), parameters: p) == nil)
    // No timer extension: the call's clock is the same with or without the suppression.
    #expect((90..<460).filter { RideRig.balkCall(constructed(base, at: $0), parameters: p) != nil } == Array(100...339))
}

@Test
@MainActor
func theOverlayTableHoldsForEveryProgram() throws {
    let s = session()
    let p = s.parameters
    var base = s.snapshot
    base.ride.lastThrow = try call(.illegalPitch, at: 100)
    base.ride.lastThrowTick = 100
    base.ride.jumbo.zoom = nil
    base.ride.interlude.on = nil
    func overlays(_ t: Int, crew: CrewSubject = .pitcher, native: Bool = false, featured: Incident? = nil, resultTick: Int? = nil) -> RideRig.BoardOverlays {
        RideRig.overlays(constructed(base, at: t, crew: crew, native: native, featured: featured, resultTick: resultTick), parameters: p)
    }
    // Live ball, pitcher or infield coverage: the caption only with no visible result; the badge whenever no result shows,
    // beside a call too (Revision 3, chapter 30).
    for crew in [CrewSubject.ball, .pitcher, .free] {
        let clear = overlays(150, crew: crew)
        #expect(clear.caption == "ILLEGAL PITCH" && clear.result == nil && clear.badge, "\(crew)")
        let covered = overlays(150, crew: crew, resultTick: 140)
        #expect(covered.caption == nil && covered.result?.result == .missedRequest && !covered.badge, "\(crew)")
        let quiet = overlays(400, crew: crew)
        #expect(quiet.caption == nil && quiet.result == nil && quiet.badge, "\(crew)")
    }
    // The phone spectator: the result on the board, never the caption or the badge.
    let phone = overlays(150, crew: .fan, resultTick: 140)
    #expect(phone.caption == nil && phone.result != nil && !phone.badge)
    #expect(overlays(150, crew: .fan).caption == nil && !overlays(400, crew: .fan).badge)
    // A featured request hides the caption and the badge, live or in its post-decision hold.
    let live = Incident(beep: 0, figure: 12, garden: false, symbol: .hotDog, start: 120, end: 160)
    let request = overlays(150, crew: .free, featured: live)
    #expect(RideRig.jumbotron(constructed(base, at: 150, crew: .free, featured: live), parameters: p) == .crew(result: nil))
    #expect(request.caption == nil && request.result == nil && !request.badge)
    var decided = live
    decided.ended = 160
    decided.result = .missedRequest
    let hold = overlays(180, crew: .pitcher, featured: decided, resultTick: 160)
    #expect(hold.result?.result == .missedRequest && hold.caption == nil && !hold.badge, "the reaction shows its result")
    // The native game keeps baseline eligibility only with no visible result, and never shows the badge.
    let native = overlays(150, crew: .free, native: true)
    #expect(native.caption == "ILLEGAL PITCH" && !native.badge)
    let nativeResult = overlays(150, crew: .free, native: true, resultTick: 140)
    #expect(nativeResult.caption == nil && nativeResult.result != nil && !nativeResult.badge)
    // A pickoff or a catch by the pitcher himself makes no caption; a dropped ball is still a balk call.
    for outcome in [ThrowOutcome.pickoff, .hisOwn] {
        var other = constructed(base, at: 150)
        other.ride.lastThrow = try call(outcome, at: 100)
        #expect(RideRig.balkCall(other, parameters: p) == nil && RideRig.overlays(other, parameters: p).caption == nil, "\(outcome)")
        #expect(RideRig.overlays(other, parameters: p).badge, "\(outcome) leaves the field picture clear")
    }
    var dropped = constructed(base, at: 150)
    dropped.ride.lastThrow = try call(.dropped, at: 100)
    #expect(RideRig.balkName(dropped, parameters: p) == ThrowOutcome.dropped.headline)
}

// MARK: D02 · the picture under the overlays is the first eligible row of chapter 07's table

@Test
@MainActor
func thePictureUnderTheOverlaysIsTheFirstEligibleRow() throws {
    let s = session()
    let p = s.parameters
    var base = s.snapshot
    base.ride.lastThrow = nil
    base.ride.jumbo.zoom = nil
    base.ride.interlude.on = nil
    let live = Incident(beep: 0, figure: 12, garden: false, symbol: .hotDog, start: 120, end: 160)
    func shows(crew: CrewSubject, native: Bool = false, featured: Incident? = nil, resultTick: Int? = nil) -> RideRig.JumbotronShows {
        RideRig.jumbotron(constructed(base, at: 150, crew: crew, native: native, featured: featured, resultTick: resultTick), parameters: p)
    }
    // The phone visit owns the crew even over a featured request.
    #expect(shows(crew: .fan, featured: live) == .fan)
    // A featured request comes before live baseball, the native game and infield coverage.
    for crew in [CrewSubject.ball, .pitcher, .free] {
        #expect(shows(crew: crew, native: true, featured: live) == .crew(result: nil), "\(crew)")
    }
    // Live baseball comes before the native game.
    #expect(shows(crew: .ball, native: true) == .ball && shows(crew: .pitcher, native: true) == .pitcher)
    #expect(shows(crew: .free, native: true) == .whaley(result: nil))
    // Otherwise infield coverage, with or without a result, and never a blank slate.
    let decided = result(.missedRequest, at: 140)
    #expect(shows(crew: .free, resultTick: 140) == .result(decided))
    #expect(shows(crew: .free) == .board)
}

@Test
@MainActor
func theHomeBadgeComesFromThePackageAndNeverStandsForAResult() throws {
    for id in SkinLibrary.ids {
        let skin = try SkinLibrary.stage(id).get()
        let badge = try #require(RideRig.BoardBadge(skin: skin), "\(id) names its fictional home side")
        #expect(!badge.short.isEmpty && badge.short.count <= 4)
        #expect(badge.primary != badge.secondary, "\(id): the badge reads against itself")
        #expect(badge.foldedTab == (id == "field"), "\(id): only Field r2 draws the club's device beside the short name")
    }
    #expect(RideRig.BoardBadge(skin: nil) == nil)
}

// MARK: D06 · reduced motion keeps every arrival, its phase and its target

@Test
@MainActor
func reducedMotionStillsTheLoosePiecesButKeepsEveryArrival() throws {
    let s = session()
    var hand = StadiumScript.Hand(.right)
    play(s, &hand) { $0.snapshot.ride.lastResult != nil }
    #expect(!s.presenter.deliveries.isEmpty, "the served request's delivery is under way")
    let t0 = s.tick
    var compared = 0, spun = 0, drawn = 0
    for _ in 0..<(DeliveryTiming.cleanupAge + 4) {
        let moving = s.portraitContext
        var still = moving
        still.reducedMotion = true
        for d in moving.presenter.deliveries {
            let views = moving.presenter.pieces(d)
            let recipient = d.recipient.flatMap { moving.depiction($0, snapshot: s.snapshot) }
            let a = DeliveryArt.placements(d, pieces: views, recipient: recipient?.person, frame: recipient?.frame)
            let b = DeliveryArt.placements(d, pieces: views, recipient: recipient?.person, frame: recipient?.frame, reducedMotion: true)
            #expect(a.map { $0.0 } == b.map { $0.0 }, "the same pieces in the same order at \(s.tick)")
            for (x, y) in zip(a, b) {
                #expect(simd_length(x.1.centre - y.1.centre) < 1e-5, "the same place and phase at \(s.tick)")
                if simd_length(x.1.ax - y.1.ax) > 1e-4 { spun += 1 }
            }
            compared += a.count
        }
        // The collectible keeps a clear, static signal when its flash is stilled.
        let reducedShot = RideRig.crewShot(s.snapshot, context: still, flight: s.lastFlight)
        let movingShot = RideRig.crewShot(s.snapshot, context: moving, flight: s.lastFlight)
        #expect((reducedShot == nil) == (movingShot == nil))
        if let reducedShot, let movingShot {
            #expect(reducedShot.parts(.hotDog).count == movingShot.parts(.hotDog).count, "every arrival is drawn at \(s.tick)")
            drawn += 1
        }
        ticks(s, 1)
    }
    #expect(compared > 0 && drawn > 0 && s.tick > t0)
    #expect(spun > 0, "only the falling pieces' spin differs")
}

// MARK: D07 · each package's sound palette over the same events

@Test
func fieldKeepsTheBaselineCuesAndShapesPlaysItsOwnVoices() throws {
    let field = try SkinLibrary.stage("field").get()
    let shapes = try SkinLibrary.stage("shapes").get()
    #expect(AudioPalette(skin: field).isBaseline, "Field's recipes restate the approved cues")
    #expect(AudioPalette(skin: nil).isBaseline)
    let palette = AudioPalette(skin: shapes)
    #expect(!palette.isBaseline)
    #expect(palette.wave(.audioBeat) == .square && palette.wave(.audioRequest) == .square && palette.wave(.audioDecision) == .square)
    #expect(palette.wave(.audioContact) == .triangle && palette.wave(.audioActivity) == .triangle)
    #expect(abs(palette.ratio(.audioBeat) - pow(2, -2.0 / 12)) < 1e-9 && abs(palette.ratio(.audioRequest) - pow(2, 3.0 / 12)) < 1e-9)
    #expect(palette.ratio(.audioCrowd) == 1, "the crowd bed is unpitched")
    #expect(abs(palette.level(.audioCrowd) - 0.25 / 0.3) < 1e-6)
    // Voices stay bounded and periodic, so a cue keeps its length and envelope in every palette.
    let sine: (Double) -> Double = { sin(2 * Double.pi * $0) }
    for role in AudioPalette.reference.keys {
        for i in 0..<60 {
            let k = 0.013 + 0.05 * Double(i)
            let v = palette.tone(k, role: role, baseline: sine)
            let next = palette.tone(k + 1, role: role, baseline: sine)
            #expect(abs(v) <= 1.2 + 1e-9 && abs(v - next) < 1e-6, "\(role) at \(k)")
        }
    }
}

@Test
@MainActor
func aPackageChangesHowCuesSoundNeverHowManyPlay() throws {
    // The cue schedule is the game's: both packages hear the same events at the same ticks.
    func cues(_ skin: String) -> [String] {
        let s = session(skin)
        var hand = StadiumScript.Hand(.right)
        var heard: [String] = []
        play(s, &hand, most: 1500) { s in
            for e in s.snapshot.ride.events { heard.append("\(s.tick):\(e)") }
            return false
        }
        return heard
    }
    #expect(cues("field") == cues("shapes"))
}
