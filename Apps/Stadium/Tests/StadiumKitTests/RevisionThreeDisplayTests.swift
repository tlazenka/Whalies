// Revision 3, milestone 5: the complete display (chapters 30 to 32). Overlay priority over a running broadcast clock, the
// badge beside a call, one visible phone per view, Done once, a visit with no time limit, the final use in shape as well
// as colour, aim and lock without animation, a hidden spray's clock and the ride's pops apart from the native game's.
// What needs a device (VoiceOver, haptics, audio routes, gestures and rotation) is recorded in R3/acceptance.csv.

import Foundation
#if canImport(simd)
import simd
#endif
#if canImport(UIKit)
import UIKit
#elseif canImport(AppKit)
import AppKit
#endif
import Testing
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame
@testable import StadiumKit

@MainActor
private func session() -> StadiumSession {
    let s = StadiumSession(skin: SkinLibrary.defaultID)
    s.preferences = nil
    s.audioOutput = .off
    s.stop()
    s.reset(to: .stadium)
    s.stop()
    return s
}

@MainActor
private func ticks(_ s: StadiumSession, _ n: Int) { for _ in 0..<n { s.advance() } }

/// A call as the core would record it; the core keeps its initializer internal, so decode one (as ViewTests does).
private func call(_ outcome: ThrowOutcome, at tick: Int) throws -> ThrowStatus {
    let json = #"{"captured":\#(tick - 30),"released":\#(tick - 20),"who":0,"by":1,"outcome":\#(outcome.rawValue),"points":100,"call":\#(tick)}"#
    return try JSONDecoder().decode(ThrowStatus.self, from: Data(json.utf8))
}

private func result(_ shot: ShotResult, at tick: Int) -> AlarmResult {
    AlarmResult(beep: 0, figure: 12, garden: false, symbol: .hotDog, item: .hotDog, result: shot, endTick: tick, shot: -1)
}

/// One constructed tick: a program, an optional result decided at `resultTick`, and whatever call is on the snapshot.
private func constructed(_ base: StadiumSnapshot, at t: Int, crew: CrewSubject = .free, native: Bool = false, featured: Incident? = nil,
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

// MARK: N03 · the broadcast clock runs under every interruption

@Test
@MainActor
func theInfieldCycleKeepsItsClockUnderEveryInterruption() throws {
    let s = session()
    let p = s.parameters
    var base = s.snapshot
    base.ride.lastThrow = nil
    base.ride.jumbo.zoom = nil
    base.ride.interlude.on = nil
    #expect(RideRig.infieldCut(at: 239) == .mound && RideRig.infieldCut(at: 240) == .plate && RideRig.infieldCut(at: 480) == .first)
    // Each interruption covers the 239 to 240 cut and ends inside the plate's interval: the plate follows, not the mound.
    let featured = Incident(beep: 0, figure: 12, garden: false, symbol: .hotDog, start: 220, end: 300)
    let covers: [(String, (Int) -> StadiumSnapshot, RideRig.JumbotronShows)] = [
        ("the ball", { constructed(base, at: $0, crew: .ball) }, .ball),
        ("the native game", { constructed(base, at: $0, native: true) }, .whaley(result: nil)),
        ("the phone", { constructed(base, at: $0, crew: .fan) }, .fan),
        ("a featured fan", { constructed(base, at: $0, featured: featured) }, .crew(result: nil)),
    ]
    for (name, cover, shows) in covers {
        #expect((230...300).allSatisfy { RideRig.jumbotron(cover($0), parameters: p) == shows }, "\(name) holds the picture")
        let back = constructed(base, at: 301)
        #expect(RideRig.jumbotron(back, parameters: p) == .board && RideRig.infieldCut(at: back.tick) == .plate, "after \(name)")
    }
    // The cycle reads the simulation tick alone: the cut at any tick is the same however the picture got there.
    #expect((0..<1200).allSatisfy { RideRig.infieldCut(at: $0) == RideRig.InfieldCut.allCases[($0 / 240) % 5] })
}

// MARK: N04 · the result alone, then the badge beside a current call

@Test
@MainActor
func theResultStandsAloneAndTheBadgeReturnsBesideACurrentCall() throws {
    let s = session()
    let p = s.parameters
    var base = s.snapshot
    base.ride.lastThrow = try call(.illegalPitch, at: 100)
    base.ride.lastThrowTick = 100
    base.ride.jumbo.zoom = nil
    base.ride.interlude.on = nil
    for crew in [CrewSubject.ball, .pitcher, .free] {
        // Any visible result: the mark alone.
        let covered = RideRig.overlays(constructed(base, at: 150, crew: crew, resultTick: 140), parameters: p)
        #expect(covered.result != nil && covered.caption == nil && !covered.badge, "\(crew)")
        // The obstruction ends early (a result from tick 0 clears at 240): the call returns for its remaining ticks, the
        // badge beside it, and the badge stays when the call expires at 340.
        let back = RideRig.overlays(constructed(base, at: 240, crew: crew, resultTick: 0), parameters: p)
        #expect(back == RideRig.BoardOverlays(result: nil, caption: "ILLEGAL PITCH", badge: true), "\(crew)")
        #expect((240...339).allSatisfy { RideRig.overlays(constructed(base, at: $0, crew: crew, resultTick: 0), parameters: p).caption != nil })
        let after = RideRig.overlays(constructed(base, at: 340, crew: crew, resultTick: 0), parameters: p)
        #expect(after == RideRig.BoardOverlays(result: nil, caption: nil, badge: true), "\(crew)")
    }
    // A featured fan or the phone: neither the caption nor the badge, with or without a result.
    let featured = Incident(beep: 0, figure: 12, garden: false, symbol: .hotDog, start: 120, end: 160)
    for t in [150, 200] {
        for o in [RideRig.overlays(constructed(base, at: t, featured: featured), parameters: p),
                  RideRig.overlays(constructed(base, at: t, crew: .fan), parameters: p)] {
            #expect(o.caption == nil && !o.badge)
        }
    }
    // The native game keeps the accepted eligibility for the call and never shows the badge.
    let native = RideRig.overlays(constructed(base, at: 150, native: true), parameters: p)
    #expect(native.caption == "ILLEGAL PITCH" && !native.badge)
}

#if canImport(UIKit) || canImport(AppKit)
/// A string's width in the board's rounded system face at the given size: black for the caption, heavy for the badge.
@MainActor
private func measured(_ text: String, size: CGFloat, black: Bool) -> CGFloat {
    #if canImport(UIKit)
    let base = UIFont.systemFont(ofSize: size, weight: black ? .black : .heavy)
    let font = base.fontDescriptor.withDesign(.rounded).map { UIFont(descriptor: $0, size: size) } ?? base
    #else
    let base = NSFont.systemFont(ofSize: size, weight: black ? .black : .heavy)
    let font = base.fontDescriptor.withDesign(.rounded).flatMap { NSFont(descriptor: $0, size: size) } ?? base
    #endif
    return ceil((text as NSString).size(withAttributes: [.font: font]).width)
}

@Test
@MainActor
func theLongestCallFitsBesideEitherPackagesBadge() throws {
    let layout = RideRig.BoardLayout.self
    for id in SkinLibrary.ids {
        let skin = try SkinLibrary.stage(id).get()
        let look = try #require(RideRig.BoardBadge(skin: skin))
        let reach = layout.margin + (look.foldedTab ? layout.badgeDevice.width + layout.badgeSpacing : 0)
            + measured(look.short, size: layout.badgeFont, black: false) + 2 * layout.badgePadding.horizontal
        #expect(reach <= layout.badgeReach, "\(id)'s badge reaches \(reach) of \(layout.badgeReach) points")
        print("N04 \(id): the badge reaches \(reach) points from the face's left edge")
    }
    // Every call's headline at full size, against the room the badge leaves; the text may scale down to half.
    let room = layout.captionWidth(besideBadge: true) - 2 * layout.captionPadding.horizontal
    for call in ThrowOutcome.allCases where call.isBalk {
        let width = measured(call.headline, size: layout.captionFont, black: true)
        let scale = min(1, room / width)
        #expect(scale >= layout.captionMinimumScale, "\(call.headline) needs \(scale)")
        print("N04 \(call.headline): \(width) points at full size, drawn at \(String(format: "%.2f", scale)) beside the badge")
    }
    #expect(layout.captionWidth(besideBadge: false) == layout.face.width - 2 * layout.margin)
}
#endif

@Test
@MainActor
func theBadgesCornerStaysClearOfEveryCoverageSubject() {
    let p = StadiumParameters.stadium
    let layout = RideRig.BoardLayout.self
    let corner = CGRect(x: 0, y: 0, width: layout.badgeReach, height: 2 * layout.margin + layout.badgeDevice.height)
    var subjects: [(String, PinholeCamera, SIMD3<Float>)] = []
    for cut in RideRig.InfieldCut.allCases {
        subjects.append(("\(cut)", Cameras.crewInfield(cut, parameters: p), cut.target(parameters: p)))
    }
    for (x, z) in [(0.0, 0.0), (0.0, 18.44), (18.45, 19.7), (-18.4, 18.3), (0.0, 60.0), (40.0, 90.0), (-70.0, 50.0)] {
        let ball = SceneMapping.scene(x: x, y: 1.0, z: z)
        subjects.append(("the ball at (\(x), \(z))", Cameras.fromPressBox(on: ball, pictureHeight: Cameras.ballPictureHeight), ball))
    }
    // Coverage aims at its subject, which lands mid-picture, never in the badge's corner (the badge needs no yield).
    for (name, camera, point) in subjects {
        let q = camera.project(point, viewSize: RideRig.crewSize)
        #expect(q.map { !corner.contains(CGPoint(x: CGFloat($0.x), y: CGFloat($0.y))) && abs(Double($0.x) - 240) < 1 } == true,
                "\(name): \(String(describing: q))")
    }
}

// MARK: N05, N06 · one phone in view, Done once, no time limit

@Test
@MainActor
func eachViewShowsOnePhoneThroughTheVisit() throws {
    let s = session()
    let p = s.parameters
    let size = SIMD2<Float>(390, 844)
    ticks(s, 3906)
    let on = try #require(s.snapshot.ride.interlude.on)
    #expect(on.fan == 153 && on.phase == .turningIn)
    var raised = 0
    while s.snapshot.ride.interlude.on != nil {
        if s.tick == 4414 { s.phoneDone() }
        ticks(s, 1)
        let snap = s.snapshot
        guard snap.ride.interlude.on != nil, RideRig.onHisPhone(snap, figure: 153) else { continue }
        // The world's phone is on (StadiumScene.mirrorPhone): where the drawn phone is up, the world's is out of the view.
        guard let down = RideRig.phoneDown(snap, parameters: p), down < 1 else { continue }
        raised += 1
        let depicted = try #require(s.portraitContext.depiction(153, snapshot: snap))
        #expect(depicted.person.variant.figure.style == .rounded, "Field's phone on the palms")
        let hold = FigureAnchoring.phoneHold(depicted.person.model)
        let f = depicted.frame
        for (u, v) in [(-0.044, -0.084), (0.044, -0.084), (0.044, 0.084), (-0.044, 0.084)] as [(Float, Float)] {
            let corner = f.world(hold.centre + hold.ax * u + hold.ay * v)
            let q = s.camera.project(corner, viewSize: size)
            #expect(q.map { $0.y > 844 || $0.x < 0 || $0.x > 390 || $0.y < 0 } ?? true,
                    "the world's phone in view under the drawn one at \(s.tick): \(String(describing: q))")
        }
    }
    #expect(raised > 400, "the drawn phone was up \(raised) ticks")
}

@Test
@MainActor
func doneCountsOnceAndOnlyWhileBrowsing() throws {
    let s = session()
    s.setRepeat(.interlude)
    s.setParked(true)
    ticks(s, 1)
    #expect(s.snapshot.ride.interlude.on?.phase == .turningIn)
    let tally = s.snapshot.ride.tally
    // Before browsing: nothing.
    ticks(s, 50 - s.tick)
    s.phoneDone()
    ticks(s, 100 - s.tick)
    #expect(s.snapshot.ride.interlude.on?.isBrowsing == true && !s.moments.moments.contains { $0.kind == .done })
    #expect(s.recording.inputs.allSatisfy { !$0.done })
    // While browsing: once, however often it is pressed.
    s.phoneDone()
    s.phoneDone()
    ticks(s, 1)
    #expect(s.moments.moments.filter { $0.kind == .done }.count == 1 && s.recording.inputs.filter(\.done).count == 1)
    #expect(s.snapshot.ride.interlude.on?.phase == .catchWatched)
    // While leaving: nothing more.
    ticks(s, 5)
    s.phoneDone()
    ticks(s, 1)
    #expect(s.moments.moments.filter { $0.kind == .done }.count == 1 && s.recording.inputs.filter(\.done).count == 1)
    // The visit's delivery is the departure's, not a new request's: no result is judged.
    var judged = false
    while s.snapshot.ride.interlude.on != nil {
        ticks(s, 1)
        if s.snapshot.ride.events.contains(where: { if case .result = $0 { true } else { false } }) { judged = true }
    }
    #expect(!judged && s.snapshot.ride.tally.served == tally.served && s.snapshot.ride.tally.wrong == tally.wrong)
}

@Test
@MainActor
func aVisitStaysOpenPastThirtySecondsAndTheNextOneRemembersIt() throws {
    let s = session()
    s.setRepeat(.interlude)
    s.setParked(true)
    ticks(s, 100)
    #expect(s.snapshot.ride.interlude.on?.isBrowsing == true && s.phone?.number == 1)
    s.phoneTouch(.began, at: CGPoint(x: 100, y: 200))
    ticks(s, 6)
    s.phoneTouch(.ended, at: CGPoint(x: 100, y: 200))
    // 33 seconds later the phone is still open: browsing has no timer.
    ticks(s, 1980)
    #expect(s.snapshot.ride.interlude.on?.isBrowsing == true && s.phone?.number == 1 && s.tick == 2086)
    s.phoneDone()
    while s.snapshot.ride.interlude.on?.number == 1 { ticks(s, 1) }
    while s.snapshot.ride.interlude.on == nil { ticks(s, 1) }
    #expect(s.snapshot.ride.interlude.on?.number == 2 && s.phone?.number == 2)
    let last = try #require(s.phone?.cards.first { $0.id == "round-phone" })
    #expect(last.value == "1 touch" && last.detail.contains("selected Done"), "\(last.value): \(last.detail)")
    // A restart keeps nothing of either visit.
    s.reset(to: .stadium)
    s.stop()
    #expect(s.moments.moments.isEmpty && s.phone == nil && s.snapshot.ride.interlude.on == nil)
}

// MARK: N07 · the final use, aim and lock without colour or animation

@Test
@MainActor
func theFinalUseReadsInShapeAndClearsTheLockedReticle() throws {
    let s = session()
    let p = s.parameters
    var snap = s.snapshot
    snap.ride.bubbles = [
        Bubble(id: 1, x: Fixed(100.0), y: Fixed(300.0), scale: p.ride.bubbles.normalScale, isFrozen: true, isBeingMoved: false, usesLeft: 2),
        Bubble(id: 2, x: Fixed(250.0), y: Fixed(300.0), scale: p.ride.bubbles.smallScale, isFrozen: true, isBeingMoved: false, usesLeft: 1),
    ]
    let marks = RideRig.bubbles(snap, parameters: p, map: s.map)
    #expect(marks.map(\.finalUse) == [false, true] && marks.map(\.tint) == [.purple, .red])
    // The broken ring sits between the lock's cross and the aiming ring's 6 point band on the smallest and largest bubble.
    for m in marks {
        let r = m.radius, line = min(3, max(1.5, r * 0.045)), half = (line + 1.5) / 2
        let ring = r * RideRig.finalUseRing
        #expect(ring + half < r - 6, "clear of the locked ring at radius \(r)")
        #expect(ring - half > r * 0.35 + 0.75, "clear of the lock's cross at radius \(r)")
        let points = RideRig.finalUsePoints(centre: m.centre, radius: ring)
        #expect(points.allSatisfy { abs(hypot(Double($0.x - m.centre.x), Double($0.y - m.centre.y)) - ring) < 1e-6 })
        // Its break: 34 degrees at the upper right, between the first and the last point.
        let first = try #require(points.first), last = try #require(points.last)
        let a = atan2(Double(first.y - m.centre.y), Double(first.x - m.centre.x)) * 180 / .pi
        let b = atan2(Double(last.y - m.centre.y), Double(last.x - m.centre.x)) * 180 / .pi
        #expect(abs(a - (-28)) < 1e-6 && abs(b - (-62)) < 1e-6, "\(a), \(b)")
    }
    // Without colour the two tints are nearly the same grey, which is why the final use needs its own shape.
    func grey(_ r: Double, _ g: Double, _ b: Double) -> Double { 0.2126 * r + 0.7152 * g + 0.0722 * b }
    #expect(abs(grey(1, 0.32, 0.36) - grey(0.72, 0.48, 1)) < 0.12)
}

@Test
func aimReadsFromAStillRingAndLockFromItsSteadyCross() {
    // Reduced motion: no pulse, no turn, and the width follows the aim alone, so a still picture shows its progress.
    let still = [0.0, 0.25, 0.5, 0.75, 1.0].map { RideRig.ringStyle(aim: $0, locked: false, glow: 0.3, reducedMotion: true) }
    #expect(zip(still, still.dropFirst()).allSatisfy { $1.width > $0.width } && still.allSatisfy { $0.turn == 0 && $0.level == 1 })
    #expect(abs(still[0].width - 3.6) < 1e-9 && abs(still[4].width - 6) < 1e-9)
    for glow in [0.0, 0.5, 1.0] {
        #expect(RideRig.ringStyle(aim: 0.5, locked: false, glow: glow, reducedMotion: true) == still[2], "the glow has no say")
    }
    // Lock is steady in both settings; the accepted ring still pulses and turns with full motion.
    for reduced in [false, true] {
        #expect(RideRig.ringStyle(aim: 1, locked: true, glow: 0.2, reducedMotion: reduced) == RideRig.RingStyle(width: 6, level: 1, turn: 0))
    }
    let moving = RideRig.ringStyle(aim: 0.5, locked: false, glow: 0.5, reducedMotion: false)
    #expect(abs(moving.width - 3.4) < 1e-12 && abs(moving.level - 0.675) < 1e-12 && moving.turn == 2)
    // The acquisition haptic: once as a lock begins; not on a redraw, a held lock, a hand-over or a release.
    #expect(RideRig.lockAcquired(from: -1, to: 3))
    #expect(!RideRig.lockAcquired(from: 3, to: 3) && !RideRig.lockAcquired(from: -1, to: -1))
    #expect(!RideRig.lockAcquired(from: 3, to: 4) && !RideRig.lockAcquired(from: 3, to: -1))
}

// MARK: N08 · a hidden spray keeps its clock; the native game's pops are its own

@Test
@MainActor
func aHiddenSprayKeepsItsClockAndNeverRestarts() throws {
    let s = session()
    var snap = s.snapshot
    snap.ride.interlude.on = nil
    snap.ride.jumbo.zoom = nil
    snap.ride.incident = nil
    let spray = WaterSpray(round: 2, startTick: 100)
    snap.ride.waterSpray = spray
    let camera = PinholeCamera(position: SIMD3(0, 3, 0), target: SIMD3(0, 3, -10), fieldOfViewDegrees: 60)
    let origin = SIMD3<Float>(0, 2, -4)
    func drawn(at t: Int, firing: Bool) -> [WaterArtwork.Drop] {
        var at = snap
        at.tick = t
        guard let shown = RideRig.sprayShown(at, firing: firing) else { return [] }
        return WaterArtwork.drops(spray: shown, tick: t, origin: origin, camera: camera)
    }
    // Cannon fire hides it from 110 to 129; back at 130 it is 30 ticks old, exactly as if it had never been hidden.
    #expect((110...129).allSatisfy { drawn(at: $0, firing: true).isEmpty })
    let back = drawn(at: 130, firing: false)
    #expect(!back.isEmpty && back == WaterArtwork.drops(spray: spray, tick: 130, origin: origin, camera: camera))
    #expect(RideRig.sprayShown(snap, firing: false)?.startTick == 100, "the same spray, not a new one")
    // Back after it has ended: nothing bursts, and the lens is dry.
    let late = 100 + WaterSpray.sprayTicks + WaterSpray.impactDelayTicks
    #expect(drawn(at: late, firing: false).isEmpty && spray.lensStrength(at: spray.endTick) == 0)
    // A featured fan on the board hides it too.
    var featured = snap
    featured.tick = 120
    featured.ride.incident = Incident(beep: 0, figure: 12, garden: false, symbol: .hotDog, start: 100, end: 160)
    if RideRig.crewDoll(featured) != nil { #expect(RideRig.sprayShown(featured, firing: false) == nil) }
    // So does the phone visit.
    let v = session()
    v.setRepeat(.interlude)
    v.setParked(true)
    ticks(v, 2)
    var visiting = v.snapshot
    #expect(visiting.ride.interlude.on != nil)
    visiting.ride.waterSpray = WaterSpray(round: 2, startTick: visiting.tick - 5)
    #expect(RideRig.sprayShown(visiting, firing: false) == nil)
}

@Test
func theNativeGamesPopsAreItsOwnAndEveryOtherPopIsTheRides() {
    let delivery = RideEvent.fired(item: .hotDog, figure: 3, part: 0, distance: Fixed(40.0))
    // Bubble 4 popped in the native game (its host plays that pop); bubble 7 popped on the ride.
    let events: [RideEvent] = [.popped(id: 4), .popped(id: 7), delivery]
    let native: [WhaleyEvent] = [.bubbleContact(id: 4, remainingUses: 0, popped: true, bounced: false)]
    #expect(StadiumAudio.cues(events, native: native) == [.pop, .hotDog])
    // A native contact that leaves the bubble whole takes nothing from the ride's own pop.
    let bounced: [WhaleyEvent] = [.bubbleContact(id: 4, remainingUses: 1, popped: false, bounced: true)]
    #expect(StadiumAudio.cues([.popped(id: 4)], native: bounced) == [.pop])
    // One item cue for one delivery, whatever its arrivals.
    #expect(StadiumAudio.cues([delivery], native: []) == [.hotDog])
    #expect(StadiumAudio.cues([], native: native).isEmpty)
}
