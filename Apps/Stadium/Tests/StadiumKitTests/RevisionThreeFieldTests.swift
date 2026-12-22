// Revision 3, milestone 3: the field bound to the play (chapter 25) and the cart's articulation and surface contact
// (chapter 28). Looks are reviewed in Records/Field/reviews/r3-field; Records/Field/preview/field_study.py is the same
// rules in Python against the library the app links.

import Foundation
#if canImport(simd)
import simd
#endif
import Testing
import FieldConstruction
import StadiumCore
import WhaleKartCore
import CrowdCore
@testable import StadiumGame
@testable import StadiumKit

private func field() throws -> ResolvedSkin { try SkinLibrary.stage("field").get() }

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
private func playPitcher(_ s: StadiumSession, _ hand: inout StadiumScript.PitcherHand, most: Int = 4200, until done: (StadiumSession) -> Bool) {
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

/// A scene point as the core's position (scene z is the stadium's negated).
private func core(_ p: SIMD3<Float>) -> Vec3 { Vec3(Fixed(Double(p.x)), Fixed(Double(p.y)), Fixed(Double(-p.z))) }

/// One constructed tick of a fielded throw: the ball where the core ended it, named for `who` and `by`.
private func fielded(_ base: StadiumSnapshot, at point: SIMD3<Float>, who: Catcher, by: Int, ended: Int, tick: Int) -> StadiumSnapshot {
    var s = base
    s.tick = tick
    var th = Throw(captured: ended - 60, finger: PicturePoint(x: .zero, y: .zero))
    th.released = ended - 40
    th.how = .thrown
    th.ended = ended
    th.who = who
    th.by = by
    th.outcome = .pickoff
    th.call = ended + PitcherParameters.stadium.callDelay
    s.ride.pitcher.throwInPlay = th
    s.ride.pitcher.ball = Ball(state: tick >= th.call ? .dead : .settled, pos: core(point), since: ended)
    s.ride.lastThrow = nil
    return s
}

private func base(_ p: StadiumParameters = .stadium) -> StadiumSnapshot {
    var game = StadiumGame(parameters: p)
    var s = game.step(.none)
    s.ride.lastThrow = nil
    s.ride.pitcher.throwInPlay = nil
    return s
}

// MARK: M01 / C05, I03 · one ball, the same selected fielder, the core's runners and no extra play

@Test
func theSelectedGloveMeetsTheActualCatchPointAndHoldsTheBall() throws {
    let skin = try field()
    let p = StadiumParameters.stadium
    let cast = FieldCast.cast(skin: skin, seed: p.seed, parameters: p)
    func index(_ name: String) throws -> Int { try #require(cast.athletes.firstIndex { $0.name == name }) }
    func by(_ name: String) throws -> Int { try #require(Fielder.all.firstIndex { $0.name == name }) }
    let secondIndex = try index("second baseman"), centreIndex = try index("center fielder"), batterIndex = try index("batter")
    let secondBy = try by("second baseman"), centreBy = try by("center fielder"), catcherBy = try by("catcher"), batterBy = try by("batter")
    let second = cast.athletes[secondIndex].ground, centre = cast.athletes[centreIndex].ground
    // Catches the core can make (within four metres across and three up of a fielder), as field_study.catch_cases.
    let cases: [(String, Catcher, Int, String, SIMD3<Float>)] = [
        ("a chest-high ball to the second baseman's left", .atBase, secondBy, "second baseman", second + SIMD3<Float>(-2.4, 1.3, -0.8)),
        ("a high ball over the second baseman", .atBase, secondBy, "second baseman", second + SIMD3<Float>(1.5, 3.0, 2.6)),
        ("a ground ball to the second baseman's right", .atBase, secondBy, "second baseman", second + SIMD3<Float>(3.4, 0.04, 0.6)),
        ("a descending fly to the center fielder", .outfield, centreBy, "center fielder", centre + SIMD3<Float>(-1.0, 2.6, 3.6)),
        ("a throw to the plate", .atPlate, catcherBy, "catcher", SIMD3<Float>(0.6, 1.1, -0.8)),
        ("the pitcher's own dropped ball on the mound's slope", .pitcherHimself, -1, "pitcher", SIMD3<Float>(-0.9, 0.04, -16.84)),
    ]
    let start = base(p)
    for (title, who, k, name, point) in cases {
        let i = try index(name)
        // Before the game ends the throw, nobody has it and the ball is the core's, resting on what is drawn.
        var flying = fielded(start, at: point, who: who, by: k, ended: 2000, tick: 1999)
        flying.ride.pitcher.ball.state = .flying
        #expect(cast.selected(flying) == nil, "\(title): the game decides")
        #expect(simd_length(cast.ballPosition(flying, skin: skin) - FieldCast.onGround(point)) < 1e-3, "\(title): the core's ball")
        // On the catch tick the same fielder the core names steps to it with his glove.
        let s = fielded(start, at: point, who: who, by: k, ended: 2000, tick: 2000)
        let pick = try #require(cast.fielding(s), "\(title)")
        #expect(pick.athlete == i && pick.at == 2000, "\(title): the core's fielder")
        let state = cast.state(i, snapshot: s)
        let pocket = cast.frame(i, state: state).world(try #require(cast.gloveBall(i, cast.depiction(i, state: state))))
        let target = FieldCast.onGround(point)
        let height = target.y - FieldCast.groundHeight(target)
        if height <= cast.gloveTop(i) + FieldCast.leapMax {
            #expect(simd_length(pocket - target) < 0.25, "\(title): the glove at the catch point, \(simd_length(pocket - target)) m")
        }
        // Everyone else keeps his station: no extra play.
        for j in cast.athletes.indices where j != i { #expect(cast.state(j, snapshot: s).offset == .zero, "\(title): \(cast.athletes[j].name)") }
        // The ball joins the glove over the lunge and rides in it through the recovery and the hold.
        for age in [FieldCast.lungeTicks, 12, 24, 40, 120] {
            let later = fielded(start, at: point, who: who, by: k, ended: 2000, tick: 2000 + age)
            let st = cast.state(i, snapshot: later)
            let seat = cast.frame(i, state: st).world(try #require(cast.gloveBall(i, cast.depiction(i, state: st))))
            #expect(simd_length(cast.ballPosition(later, skin: skin) - seat) < 1e-4, "\(title): in the glove at \(age)")
            #expect(seat.y >= FieldCast.groundHeight(seat) + FieldCast.worldBall - 0.01, "\(title): above the ground at \(age)")
        }
    }
    // A ball that meets the batter or the official stays where the core leaves it: they carry no glove.
    let plate = fielded(start, at: SIMD3<Float>(-0.7, 1.0, -0.4), who: .atPlate, by: batterBy, ended: 2000, tick: 2010)
    #expect(cast.selected(plate)?.athlete == batterIndex && cast.fielding(plate) == nil)
    #expect(simd_length(cast.ballPosition(plate, skin: skin) - SIMD3<Float>(-0.7, 1.0, -0.4)) < 1e-3)
    #expect(cast.athletes.indices.allSatisfy { cast.state($0, snapshot: plate).offset == .zero })
}

@Test
func thePresentedBallRestsOnTheDrawnMound() throws {
    // The library's mound: its plateau at the accepted rubber, falling to the clay at 2.7 m, nothing beyond.
    let rubber = SceneMapping.scene(x: SceneMapping.mound.x, y: 0, z: SceneMapping.mound.z)
    #expect(abs(FieldCast.groundHeight(rubber) - Float(SceneMapping.mound.y)) < 1e-5, "the pitcher's feet stand on the clay")
    #expect(FieldCast.groundHeight(rubber + SIMD3<Float>(2.75, 0, 0)) == 0 && FieldCast.groundHeight(SIMD3<Float>(0, 0, 0)) == 0)
    #expect(FieldCast.groundHeight(rubber + SIMD3<Float>(1.5, 0, 0)) < FieldCast.groundHeight(rubber + SIMD3<Float>(0.9, 0, 0)))
    // The core's floor is flat, so a dropped ball under the mound is lifted onto the clay; elsewhere only below the radius.
    let dropped = FieldCast.onGround(rubber + SIMD3<Float>(-0.25, 0.037, 0))
    #expect(abs(dropped.y - (Float(SceneMapping.mound.y) + FieldCast.worldBall)) < 1e-5)
    #expect(FieldCast.onGround(SIMD3<Float>(5, 2, -30)) == SIMD3<Float>(5, 2, -30))
    #expect(FieldCast.onGround(SIMD3<Float>(5, 0.037, -30)).y == FieldCast.worldBall)
    // The venue the app builds agrees: its highest clay on the mound is the accepted rubber.
    let q = FieldGeometry.venueParameters(.stadium, kart: .stadium, skin: try field())
    #expect(q.value("field.moundY", -1) == SceneMapping.mound.y)
}

@Test
func thePitcherPresentsTheBallAndKeepsTheHandClearOfTheFace() throws {
    let skin = try field()
    let p = StadiumParameters.stadium
    let pz = p.ride.pitcher
    let cast = FieldCast.cast(skin: skin, seed: p.seed, parameters: p)
    let i = try #require(cast.athletes.firstIndex { $0.role == .fieldPitcher })
    let b = cast.athletes[i].variant.figure.build
    var s = base(p)
    s.ride.pitcher.tossStart = 1000
    let cycle = pz.tossAir + pz.tossHeld
    var raised: Float = 0, rest: Float = 0
    for k in 0..<cycle {
        s.tick = 1000 + k
        // The core's toss path (StadiumGame.tossPoint).
        let tau = Double(k) / Double(pz.tossAir)
        let rise = k < pz.tossAir ? 4 * pz.tossHeight.double * tau * (1 - tau) : 0
        let g = pz.glove
        s.ride.pitcher.ball = Ball(state: .tossing, pos: pz.point(Vec3(g.x, g.y + Fixed(rise), g.z)), since: 1000)
        let state = cast.state(i, snapshot: s)
        #expect(state.pose == .stance && state.signal == .pensive, "a toss alone is not live flight")
        let d = cast.depiction(i, state: state)
        let frame = cast.frame(i, state: state)
        let palm = frame.world(try #require(d.model.parts.last { $0.name == "hand" }).centre)
        let ball = cast.ballPosition(s, skin: skin)
        #expect(ball == SceneMapping.scene(s.ride.pitcher.ball.pos), "the toss is the core's")
        if k >= pz.tossAir {
            // Held: the ball rests on the palm, the palm on its surface.
            #expect(abs(simd_length(palm - ball) - FieldCast.worldBall) < 0.03, "the ball in the hand at \(k)")
            rest = palm.y
        }
        if k == pz.tossAir / 2 { raised = palm.y }
        // The hand stays clear of the face.
        let head = frame.world(d.skeleton.head)
        #expect(simd_length(palm - head) - b.head * b.headWidth / 2 > 0.05, "the hand clear of the face at \(k)")
    }
    #expect(raised > rest + 0.2, "the hand rises through the upper toss")
    // Captured by a bubble the hand is at the set; released it follows through; then attention follows the ball.
    s.ride.pitcher.ball.state = .captured
    #expect(cast.state(i, snapshot: s).action == .set)
    s.ride.pitcher.ball = Ball(state: .flying, pos: s.ride.pitcher.ball.pos, since: s.tick)
    #expect(cast.state(i, snapshot: s).action == .followThrough(0) && cast.state(i, snapshot: s).signal == .alarmed)
    // The follow-through swings over the throwing shoulder and across the body, the hand clear of the face throughout.
    for bin in 0..<(FieldCast.followTicks / FieldCast.followBin) {
        let state = AthleteState(pose: .stance, signal: .alarmed, heading: FieldCast.heading(cast.athletes[i].facing), gaze: .zero,
                                 action: .followThrough(bin))
        let d = cast.depiction(i, state: state)
        let frame = cast.frame(i, state: state)
        let palm = frame.world(try #require(d.model.parts.last { $0.name == "hand" }).centre)
        #expect(simd_length(palm - frame.world(d.skeleton.head)) - b.head * b.headWidth / 2 > 0.05, "the hand clear of the face, bin \(bin)")
    }
    s.tick += FieldCast.followTicks
    #expect(cast.state(i, snapshot: s).pose == .track)
}

@Test
func theCatcherAndOfficialReadSeparatelyWithAClearPocket() throws {
    let skin = try field()
    let p = StadiumParameters.stadium
    let cast = FieldCast.cast(skin: skin, seed: p.seed, parameters: p)
    let catcher = try #require(cast.athletes.firstIndex { $0.role == .fieldCatcher })
    let official = try #require(cast.athletes.firstIndex { $0.role == .fieldOfficial })
    let batter = try #require(cast.athletes.firstIndex { $0.role == .fieldBatter })
    var s = base(p)
    s.tick = 1010
    s.ride.pitcher.tossStart = 1000
    let mound = SceneMapping.scene(x: SceneMapping.mound.x, y: 1.0, z: SceneMapping.mound.z)
    for live in [BallState.tossing, .flying] {
        s.ride.pitcher.ball = Ball(state: live, pos: p.ride.pitcher.point(p.ride.pitcher.glove), since: 1000)
        // The catcher keeps his target and the official his offset stance while they follow the ball.
        let cs = cast.state(catcher, snapshot: s), os = cast.state(official, snapshot: s)
        #expect(cs.pose == .stance && os.pose == .stance)
        // The pocket opens toward the mound.
        let d = cast.depiction(catcher, state: cs)
        let frame = cast.frame(catcher, state: cs)
        let glove = FieldCast.gloveFrame(FigureConstruction.along(d.skeleton.elbows[0], d.skeleton.hands[0]))
        let opens = FigureRig.unit(frame.direction(glove.z)), wrist = frame.world(d.skeleton.hands[0])
        #expect(FigureRig.dot(opens, FigureRig.unit(mound - wrist)) > 0.5, "the catcher's pocket to the mound")
        // The pocket stays below the catcher's eyes, so his sight line to the mound is clear.
        let seat = frame.world(try #require(cast.gloveBall(catcher, d)))
        #expect(seat.y + FieldCast.worldBall < frame.world(d.skeleton.head).y)
        // Seen from the mound and from the ride in centre field, the official's head stands clear of the catcher's.
        let mine = frame.world(d.skeleton.head)
        let his = cast.frame(official, state: os).world(cast.depiction(official, state: os).skeleton.head)
        let b = cast.athletes[catcher].variant.figure.build
        for eye in [SceneMapping.scene(x: 0, y: 1.7, z: 17.5), SceneMapping.scene(x: 0, y: 6.0, z: 48.0)] {
            let apart = acos(max(-1, min(1, FigureRig.dot(FigureRig.unit(mine - eye), FigureRig.unit(his - eye)))))
            let radius = atan(b.head * b.headWidth / 2 / simd_length(mine - eye))
            #expect(apart > radius, "the official's head beside the catcher's from \(eye)")
        }
        // The batter keeps his lead shoulder to the mound; only his eyes follow.
        #expect(cast.state(batter, snapshot: s).heading == FieldCast.heading(cast.athletes[batter].facing))
    }
}

@Test
func runnersFaceTheMoundOnTheCoresOccupancy() throws {
    let skin = try field()
    let p = StadiumParameters.stadium
    let cast = FieldCast.cast(skin: skin, seed: p.seed, parameters: p)
    let mound = SceneMapping.scene(x: SceneMapping.mound.x, y: 0, z: SceneMapping.mound.z)
    var s = base(p)
    for runners in [[Base](), [.first], [.second], [.first, .third], [.first, .second, .third]] {
        s.ride.pitcher.runners = runners
        for i in cast.athletes.indices where cast.athletes[i].role == .fieldRunner {
            let a = cast.athletes[i]
            let at = try #require(a.base)
            #expect(cast.isVisible(i, snapshot: s) == runners.contains(at), "presence follows the core")
            let toward = FigureRig.unit(SIMD3<Float>(mound.x - a.ground.x, 0, mound.z - a.ground.z))
            #expect(FigureRig.dot(FieldCast.facing(cast.state(i, snapshot: s).heading), toward) > cos(Float.pi / 16 + 0.01))
        }
    }
}

@Test
@MainActor
func theScriptedPlaysShowOneBallAndTheSameFielderInBothViews() throws {
    for kind in [StadiumScript.PitcherKind.base, .pickoff, .drop, .own, .plate] {
        let s = session()
        var hand = StadiumScript.PitcherHand(kind)
        let context = s.portraitContext
        let cast = context.field
        let runners = cast.athletes.indices.filter { cast.athletes[$0].role == .fieldRunner }
        var states = Set<Int>()
        playPitcher(s, &hand) { s in
            let snap = s.snapshot
            let pz = snap.ride.pitcher
            states.insert(pz.ball.state.rawValue)
            let ball = cast.ballPosition(snap, skin: context.skin)
            // The same runners as the core's occupied bases.
            let shown = Set(runners.filter { cast.isVisible($0, snapshot: snap) }.compactMap { cast.athletes[$0].base })
            #expect(shown == Set(pz.runners), "\(kind): runners at \(snap.tick)")
            // Only the game decides who fields the ball, and the presentation names the core's fielder.
            let pick = cast.fielding(snap)
            if let pick, let th = pz.throwInPlay {
                let named = th.who == .pitcherHimself ? "pitcher" : Fielder.all[th.by].name
                #expect(cast.athletes[pick.athlete].name == named && pick.at == th.ended, "\(kind): the core's fielder at \(snap.tick)")
            } else {
                #expect(ball == FieldCast.onGround(SceneMapping.scene(pz.ball.pos)), "\(kind): the core's ball at \(snap.tick)")
            }
            // No extra play: nobody else leaves his station.
            for i in cast.athletes.indices where i != pick?.athlete {
                #expect(cast.state(i, snapshot: snap).offset == .zero, "\(kind): \(cast.athletes[i].name) at \(snap.tick)")
            }
            // One ball in the display's ball shot, drawn where the world draws it.
            if pz.inView || pz.throwInPlay != nil, snap.tick % 3 == 0 {
                let drawn = RideRig.ballShot(snap, context: context).parts(.ball)
                #expect(drawn.count == 1, "\(kind): one ball at \(snap.tick)")
                if let piece = drawn.first, let q = Cameras.crewBall(snap).project(ball, viewSize: RideRig.crewSize) {
                    #expect(simd_length(piece.points[0] - q) < 0.01, "\(kind): the display's ball is the world's at \(snap.tick)")
                }
            }
            return snap.ride.lastThrow != nil && snap.tick >= snap.ride.lastThrowTick + 150
        }
        #expect(s.snapshot.ride.lastThrow != nil, "\(kind) reaches a call")
        #expect(states.isSuperset(of: [BallState.tossing.rawValue, BallState.captured.rawValue, BallState.flying.rawValue]),
                "\(kind): toss, capture and release")
    }
}

// MARK: M02 / C05, D03 · the balk reaction under a fan, a phone and a result, and a legal call after it

@Test
func theBalkReactionRunsUnderEveryProgramAndALegalCallClearsIt() throws {
    let skin = try field()
    let p = StadiumParameters.stadium
    let cast = FieldCast.cast(skin: skin, seed: p.seed, parameters: p)
    let pitcher = try #require(cast.athletes.firstIndex { $0.role == .fieldPitcher })
    let second = try #require(cast.athletes.firstIndex { $0.name == "second baseman" })
    let shown = p.ride.alarm.resultShown, react = FieldCast.reactTicks, coverage = p.ride.pitcher.crewAfterCall
    var start = base(p)
    start.ride.pitcher.ball = Ball(state: .dead, pos: p.ride.pitcher.point(p.ride.pitcher.glove), since: 100)
    start.ride.lastThrow = ThrowStatus(captured: 70, released: 80, how: .thrown, who: .atPlate, by: 1, base: nil, outcome: .illegalPitch,
                                       points: 100, call: 100)
    start.ride.lastThrowTick = 100
    let covers: [(String, (inout StadiumSnapshot) -> Void)] = [
        ("the fan's reel", { $0.ride.pitcher.crew = .fan }),
        ("the phone visit", {
            $0.ride.interlude.on = Interlude(fan: 0, number: 1, phase: .browsing, k: 1, left: 0, shot: -1, yaw: .zero, pitch: .zero, zoom: .one)
        }),
        ("the result", {
            $0.ride.lastResult = AlarmResult(beep: 0, figure: 12, garden: false, symbol: .hotDog, item: .hotDog, result: .missedRequest,
                                             endTick: 120, shot: -1)
            $0.ride.lastResultTick = 120
        }),
    ]
    for (title, cover) in covers {
        for t in [99, 100, 150, 100 + react - 1, 100 + react, 250, 100 + shown - 1, 100 + shown, 400] {
            var during = start
            during.tick = t
            cover(&during)
            var back = start
            back.tick = t
            back.ride.pitcher.crew = .pitcher
            let world = cast.state(pitcher, snapshot: during)
            // The pitcher in the world under the cover is the pitcher on return: the state is read afresh, never held.
            #expect(world == cast.state(pitcher, snapshot: back), "\(title): the same pitcher on return at \(t)")
            #expect((world.signal == .exasperated) == (t >= 100 && t < 100 + shown), "\(title): exasperated through the balk interval at \(t)")
            #expect((world.pose == .react) == (t >= 100 && t < 100 + react), "\(title): the body's reaction at \(t)")
            #expect(cast.state(second, snapshot: during).signal == .pensive, "\(title): the fielders concentrate at \(t)")
        }
    }
    // A legal outcome follows: the balk reaction clears at once, and the coverage pleases the home side for its own clock.
    var legal = start
    legal.ride.lastThrow = ThrowStatus(captured: 220, released: 230, how: .thrown, who: .atBase, by: 3, base: .first, outcome: .pickoff,
                                       points: 0, call: 250)
    legal.ride.lastThrowTick = 250
    for t in [250, 280, 250 + coverage - 1, 250 + coverage, 330] {
        legal.tick = t
        let st = cast.state(pitcher, snapshot: legal)
        #expect(st.signal != .exasperated, "the balk clears at \(t)")
        #expect((st.signal == .happy) == (t < 250 + coverage) && (st.pose == .react) == (t < 250 + coverage), "the coverage at \(t)")
        #expect((cast.state(second, snapshot: legal).signal == .happy) == (t < 250 + coverage))
    }
}

// MARK: M09 / C06, H02 · the shell on four lifted wheels: clearance, connected supports, outlets and endpoints

/// A constructed tick of the ride with the hop countdowns and heading given.
private func hopped(_ start: StadiumSnapshot, hops: [Int], heading: Double, tick: Int) -> StadiumSnapshot {
    var s = start
    s.tick = tick
    s.ride.hops = hops
    s.car.heading = Fixed(heading)
    return s
}

@Test
func theShellFollowsEachWheelWhileTheDishAndFittingKeepTheirPlaces() throws {
    let p = StadiumParameters.stadium
    let skin = try field()
    let t = FieldGeometry.fitting(p, skin: skin)
    let h = p.ride.bullpenCart, n = p.ride.hop.ticks
    // The arch's measured travel (DD-H1, car.travel) bounds every wheel's motion against the shell.
    let travel: Float = 0.195
    let start = base(p)
    let origin = Float(h.wheelHeight.double) + StadiumRideFit.rideHeight
    func rest(_ k: Int) -> SIMD3<Float> {
        let rear = k < 2, left = k % 2 == 0
        return SIMD3<Float>(Float((left ? -h.wheelSide : h.wheelSide).double), Float(h.wheelHeight.double) - origin,
                            Float((rear ? h.wheelBack : -h.wheelFront).double))
    }
    // One front hop and one opposite rear hop through their frames, then both together, and every wheel at once.
    var shapes: [[Int]] = []
    for left in stride(from: n, through: 0, by: -2) {
        shapes += [[0, 0, left, 0], [0, left, 0, 0], [0, left, left, 0], [left, left, left, left]]
    }
    var resting: CartPose?
    for heading in [0.0, 0.25, 0.6, 0.85] {
        for hops in shapes {
            let s = hopped(start, hops: hops, heading: heading, tick: 500)
            let pose = RideRig.cartPose(s, parameters: p, fitting: t)
            // Each wheel stays inside its arch's travel: the shell follows the four lifts as one plane.
            for k in 0..<4 {
                let along = FigureRig.dot(pose.wheels[k] - pose.onBody(rest(k)), pose.up)
                #expect(abs(along) <= travel - 0.01, "wheel \(k) moves \(along) m in its arch, hops \(hops)")
            }
            // The driver's base stays where the cabin carries it.
            #expect(simd_length(pose.driver - pose.onBody(RideRig.driverSeat)) < 1e-5)
            // The serving dish, and so the barrel's pivot and the core's muzzle, never move with a hop.
            let c = s.car
            #expect(pose.turret == SceneMapping.scene(x: c.x.double, y: p.muzzleHeight.double - 0.15, z: c.z.double), "the dish stays put")
            #expect(Cameras.muzzle(c, parameters: p) == Cameras.muzzle(start.car, parameters: p), "the delivery's start ignores the hop")
            // Connected supports: the turntable sits on the shell's race and the strut's three stages keep both ends
            // attached, overlapping, with room under the bearing and over the lower ball.
            #expect(simd_length(pose.race - pose.onBody(SIMD3<Float>(0, t.race - origin, 0))) < 1e-5)
            let strut = pose.strut
            let starts = RideRig.strutStages(pose, fitting: t)
            #expect(t.stage.0 - starts[1] >= 0.05 && starts[1] + t.stage.1 - starts[2] >= 0.05, "the stages overlap, hops \(hops)")
            #expect(strut.length - max(t.stage.0, starts[1] + t.stage.1) >= 0.05, "room under the bearing, hops \(hops)")
            #expect(min(starts[2], starts[1]) - 0.062 >= 0.02, "the tube's foot over the lower ball, hops \(hops)")
            #expect(acos(min(1, max(-1, strut.axis.y))) < 0.15, "the strut stays near upright")
            if hops.allSatisfy({ $0 == 0 }) && heading == 0 { resting = pose }
        }
    }
    // At rest the drawn outlets are the core's emission points, whose projected origin no hop changes.
    let at = try #require(resting)
    for (k, side) in [-h.pipeSide, h.pipeSide].enumerated() {
        let core = SceneMapping.scene(kartPoint(start.car, right: side, forward: -h.pipeBack, up: h.pipeHeight))
        #expect(simd_length(at.outlets[k] - core) < 1e-4, "outlet \(k) at its emission point")
    }
    let cam = TurretCamera(car: start.car, parameters: p, zoom: start.ride.zoom, onHim: start.ride.pitcher.fade)
    let still = BullpenCartOnPicture(camera: cam, car: start.car, bullpenCart: h)
    let during = BullpenCartOnPicture(camera: cam, car: hopped(start, hops: [0, n / 2, 0, 0], heading: 0, tick: 500).car, bullpenCart: h)
    #expect(still.pipes == during.pipes, "the core's projected outlet origins ignore the hop")
    // The fade scrubs the same way in both directions: one opacity per fade value.
    var faded = start
    for f in [0.0, 0.3, 0.7, 1.0, 0.7, 0.3, 0.0] {
        faded.ride.pitcher.fade = Fixed(f)
        #expect(abs(RideRig.bullpenCartOpacity(faded) - (1 - (1 - RideRig.bullpenCartDimmed) * f)) < 1e-4)
    }
}

// MARK: M10 / C04, G04 · park, lift a wheel, resume and cross a field line during the fade

/// Snapshots along a path with per-tick hop countdowns and the pitcher's fade.
private func route(_ path: [(x: Double, z: Double, heading: Double)], hops: (Int) -> [Int], fade: (Int) -> Double) -> [StadiumSnapshot] {
    let start = base()
    return path.enumerated().map { k, at in
        var s = start
        s.tick = k + 1
        s.car.x = Fixed(at.x)
        s.car.z = Fixed(at.z)
        s.car.heading = Fixed(at.heading)
        s.ride.hops = hops(k)
        s.ride.pitcher.fade = Fixed(fade(k))
        s.ride.events = []
        return s
    }
}

private func worn(_ snapshots: [StadiumSnapshot]) -> TurfWear {
    let p = StadiumParameters.stadium
    let figures = StadiumGame(parameters: p).figures
    var presenter = StadiumPresenter(generation: 0, seed: p.seed, parameters: p)
    for s in snapshots { presenter.consume(s, parameters: p, figures: figures) }
    return presenter.wear
}

@Test
@MainActor
func wearTracesEachWheelAndBothViewsShowTheSameCells() throws {
    let p = StadiumParameters.stadium
    let h = p.ride.bullpenCart
    // Out on the left-field grass toward the third-base foul line (|x| = z), heading toward -x: drive, park, lift the
    // rear-left wheel while parked, resume, lift it again while driving, and cross the line with the cart faded.
    let z = 40.0
    var path: [(x: Double, z: Double, heading: Double)] = (0..<60).map { k in (x: -30 - Double(k) * 0.05, z: z, heading: 0.75) }
    path += Array(repeating: path.last!, count: 40)
    let resumed = path.last!.x
    path += (0..<300).map { k in (x: resumed - Double(k + 1) * 0.05, z: z, heading: 0.75) }
    let parkedHop = 60..<80, drivingHop = 160..<180
    let hops: (Int) -> [Int] = { k in parkedHop.contains(k) || drivingHop.contains(k) ? [8, 0, 0, 0] : [0, 0, 0, 0] }
    let fade: (Int) -> Double = { k in k >= 200 ? 0.6 : 0 }
    let snapshots = route(path, hops: hops, fade: fade)
    // Trace the wheels tick by tick on a clean surface, noting what each tick adds.
    var track = WheelTrack(), wear = TurfWear()
    var takeoff: SIMD2<Double>?, landing: SIMD2<Double>?
    var gapStamps = 0
    for (k, s) in snapshots.enumerated() {
        let before = wear.levels
        track.step(s, parameters: p, wear: &wear)
        let added = wear.levels.keys.filter { before[$0] != wear.levels[$0] }
        let wheel = WheelTrack.contact(s.car, wheel: .rearLeft, cart: h)
        if (60..<100).contains(k) { #expect(added.isEmpty, "parked at \(k): nothing added, lifted or not") }
        if drivingHop.contains(k) {
            if takeoff == nil { takeoff = wheel }
            // Nothing lands under the lifted wheel.
            #expect(!added.contains { cell in
                let c = TurfWear.centre(cell)
                return abs(c.x - wheel.x) < 0.3 && abs(c.z - wheel.y) < 0.3
            }, "the lifted wheel adds nothing at \(k)")
        }
        if k == drivingHop.upperBound { landing = wheel }
        // After the takeoff, no footprint ever falls between the takeoff and the landing on the lifted wheel's line.
        if let t = takeoff, let l = landing ?? (drivingHop.contains(k) ? wheel : nil), k >= drivingHop.lowerBound {
            let lo = min(t.x, l.x) + 0.15, hi = max(t.x, l.x) - 0.15
            gapStamps += added.filter { cell in
                let c = TurfWear.centre(cell)
                return abs(c.z - t.y) < 0.15 && c.x > lo && c.x < hi
            }.count
        }
    }
    #expect(takeoff != nil && landing != nil && gapStamps == 0, "no connecting streak across the lift")
    // The fade changes nothing on the ground, and the line stays clean while the turf on both sides wears.
    #expect(worn(route(path, hops: hops, fade: { _ in 0 })) == worn(snapshots), "the fade never touches the wear")
    for (cell, _) in wear.levels {
        let (x, cz) = TurfWear.centre(cell)
        #expect(Ground.at(x: x, z: cz) == .turf, "wear only on eligible turf at \(x), \(cz)")
    }
    #expect(wear.levels.keys.contains { TurfWear.centre($0).x > -z + 0.5 } && wear.levels.keys.contains { TurfWear.centre($0).x < -z - 1.5 })
    // Cut to the field after the fresh scuff: the display draws exactly the worn cells the world builds.
    let s = session()
    var context = s.portraitContext
    var presenter = StadiumPresenter(generation: 0, seed: p.seed, parameters: p)
    let figures = StadiumGame(parameters: p).figures
    for snap in snapshots { presenter.consume(snap, parameters: p, figures: figures) }
    context.presenter = presenter
    let target = SceneMapping.scene(x: -z, y: 0, z: z)
    let cam = Cameras.fromPressBox(on: target, pictureHeight: Cameras.ballPictureHeight)
    let pieces = RideRig.wearPieces(presenter.wear, near: target, context: context, through: Projector(cam))
    let near = presenter.wear.levels.filter { cell, level in
        let (x, cz) = TurfWear.centre(cell)
        return abs(x + z) < 14 && abs(cz - z) < 14 && TurfWear.stage(level) != nil
    }
    #expect(!near.isEmpty && pieces.count == near.count, "the same worn cells in both views")
    let world = FieldGeometry.wear(near.map { ($0.key, $0.value) }, all: presenter.wear.levels, skin: try field())
    #expect(!world.isEmpty && world.allSatisfy { $0.triangleCount > 0 })
}

// MARK: Chapter 28 · gaze and the handoff to flight

@Test
func theDeliveryOwnsWhaleysGazeUntilItsFinalArrivalThenTravel() {
    let p = StadiumParameters.stadium
    var s = base(p)
    let from = Cameras.muzzle(s.car, parameters: p), to = from + SIMD3<Float>(20, 6, -30)
    for (item, span) in [(Item.hotDog, CannonArtwork.durationTicks), (Item.bun, DeliveryTiming.singleTravel)] {
        let flight: CannonArtwork.Flight = (tick: 400, from: from, to: to, item: item)
        for t in [400, 400 + span / 2, 400 + span - 1] {
            s.tick = t
            // The current destination wins over everything until the last arrival, a phone visit or a board zoom included.
            #expect(RideRig.whaleyAimTarget(s, parameters: p, figures: [], flight: flight) == to, "\(item) at \(t)")
            var phone = s
            phone.ride.interlude.on = Interlude(fan: 0, number: 1, phase: .browsing, k: 1, left: 0, shot: -1, yaw: .zero, pitch: .zero, zoom: .one)
            #expect(RideRig.whaleyAimTarget(phone, parameters: p, figures: [], flight: flight) == to)
        }
        // After the final arrival, with no lock or reticle, the gaze returns to travel.
        s.tick = 400 + span
        #expect(RideRig.whaleyAimTarget(s, parameters: p, figures: [], flight: flight) == nil, "\(item) released")
    }
    // Travel is the cart's heading, nose first, so a reversal around the route is still forward travel.
    let ahead = WhaleyMotion.pose(origin: .zero, headingTurns: 0.2, target: nil, spray: nil, tick: 0)
    let reversed = WhaleyMotion.pose(origin: .zero, headingTurns: 0.7, target: nil, spray: nil, tick: 0)
    let turn = atan2(sin(reversed.yaw - ahead.yaw), cos(reversed.yaw - ahead.yaw))
    #expect(abs(abs(turn) - .pi) < 1e-3 && ahead.gaze == reversed.gaze, "a U-turn turns the body, the eyes stay forward")
}
