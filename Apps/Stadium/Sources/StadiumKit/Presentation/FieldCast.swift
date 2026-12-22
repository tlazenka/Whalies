// The field population (chapter 05): a pitcher, batter, catcher, plate official, four infielders,
// three outfielders and the runners the core's occupied bases call for. Defense is the home side and
// offense the visitor. Every pose follows the core's ball and call; nothing here makes a decision.

import Foundation
import FieldConstruction
import StadiumCore
import CrowdCore
import StadiumGame

struct Athlete: Equatable, Sendable {
    var name: String
    var role: SkinRole
    var variant: PersonVariant
    /// The ground under the athlete, in scene coordinates.
    var ground: SIMD3<Float>
    /// Horizontal facing at rest, in scene coordinates.
    var facing: SIMD3<Float>
    var crouch: Float
    /// For runners, the base whose occupancy shows them.
    var base: Base?
}

struct AthleteState: Equatable, Hashable, Sendable {
    var pose: FigurePoseKind
    var signal: FaceSignal
    /// Facing quantized to a sixteenth of a turn, so equal states share geometry and transforms stay cheap.
    var heading: Int
    var gaze: SIMD2<Float>
    /// What the hands do beyond the pose (chapter 25), quantized so equal actions share geometry.
    var action: AthleteAction = .none
    /// The selected fielder's step and leap toward the catch point, scene metres; the others keep their stations.
    var offset: SIMD3<Float> = .zero
}

/// The hands' part in the play (chapter 25): the pitcher's toss, set and follow-through, and the selected fielder's
/// catch, recovery and hold. Indices are bins, so a state names a pose rather than a tick.
enum AthleteAction: Hashable, Sendable {
    case none
    /// The pitcher's throwing hand through the toss cycle: bins of FieldCast.tossBin ticks from the toss start.
    case toss(Int)
    /// The pitcher's empty hand at the set point while the ball is in a bubble.
    case set
    /// After the release, bins of FieldCast.followBin ticks.
    case followThrough(Int)
    /// The selected glove at the catch point (`reach` is the catch height bin above the athlete's feet) and the recovery
    /// after it (`phase` 0 at the catch, up to FieldCast.recoveryBins as the glove comes to the chest).
    case catching(reach: Int, phase: Int)
    /// The caught ball held in the glove before the chest until the next ball.
    case holding
}

struct FieldCast: Equatable, Sendable {
    /// Revision 2's call reaction; chapter 25 reads the call's own clocks instead (balkTicks, coverageTicks).
    static let reactTicks = 90
    static let headings = 16

    var athletes: [Athlete]
    /// Field r2's batter holds a constructed bat with both hands (chapter 18).
    var batGripped = false
    /// The pitcher's accepted rubber, toss and timing, which the presentation follows and never changes.
    var pitch = PitcherParameters.stadium
    /// Chapter 25's clocks: the balk interval is the caption's own (RideRig.balkCall, shown or not) and the completed
    /// non-balk coverage is the crew's hold on the ball after such a call.
    var balkTicks = StadiumParameters.stadium.ride.alarm.resultShown
    var coverageTicks = PitcherParameters.stadium.crewAfterCall

    private static func ground(_ x: Double, _ z: Double) -> SIMD3<Float> { SceneMapping.scene(x: x, y: 0, z: z) }

    private static func toward(_ from: SIMD3<Float>, _ to: SIMD3<Float>) -> SIMD3<Float> {
        var d: SIMD3<Float> = to - from
        d.y = 0
        return FigureRig.length(d) > 1e-4 ? FigureRig.unit(d) : SIMD3<Float>(0, 0, -1)
    }

    static func cast(skin: ResolvedSkin, seed: Int64, parameters: StadiumParameters = .stadium) -> FieldCast {
        var out: [Athlete] = []
        let plate = ground(0, 0)
        func add(_ name: String, _ role: SkinRole, _ at: SIMD3<Float>, facing: SIMD3<Float>, crouch: Float, base: Base? = nil) {
            guard let v = skin.variant(role, seed: seed, instance: out.count, namespace: "field") else { return }
            out.append(Athlete(name: name, role: role, variant: v, ground: at, facing: facing, crouch: crouch, base: base))
        }
        let mound = ground(SceneMapping.mound.x, SceneMapping.mound.z)
        add("pitcher", .fieldPitcher, mound + SIMD3<Float>(0, Float(SceneMapping.mound.y), 0), facing: toward(mound, plate), crouch: 0)
        for f in Fielder.all {
            let at = ground(f.x.double, f.z.double)
            switch f.name {
            case "catcher": add(f.name, .fieldCatcher, at, facing: toward(at, mound), crouch: 0.95)
            case "batter": add(f.name, .fieldBatter, at, facing: toward(at, ground(0, -0.4) + SIMD3<Float>(1, 0, 0)), crouch: 0.15)
            case "umpire": add(f.name, .fieldOfficial, at, facing: toward(at, mound), crouch: 0.35)
            default:
                let role: SkinRole = f.who == .outfield ? .fieldOutfielder : .fieldInfielder
                add(f.name, role, at, facing: toward(at, plate), crouch: f.who == .outfield ? 0.08 : 0.22)
            }
        }
        // Runners face the mound from their bases (chapter 25).
        for (k, spot) in Fielder.runnerSpots.enumerated() {
            let at = ground(spot.x.double, spot.z.double)
            add("runner on \(Base(rawValue: k)?.name ?? "base")", .fieldRunner, at, facing: toward(at, mound), crouch: 0.25, base: Base(rawValue: k))
        }
        return FieldCast(athletes: out, batGripped: ConstructedStyle(skin).props, pitch: parameters.ride.pitcher,
                         balkTicks: parameters.ride.alarm.resultShown, coverageTicks: parameters.ride.pitcher.crewAfterCall)
    }

    /// Runners show only on the bases the core reports occupied.
    func isVisible(_ i: Int, snapshot s: StadiumSnapshot) -> Bool {
        guard athletes.indices.contains(i) else { return false }
        guard let base = athletes[i].base else { return true }
        return s.ride.pitcher.runners.contains(base)
    }

    static func heading(_ v: SIMD3<Float>) -> Int {
        let a: Float = atan2(v.x, -v.z)
        let step: Float = 2 * .pi / Float(headings)
        return (Int((a / step).rounded()) % headings + headings) % headings
    }

    static func facing(_ heading: Int) -> SIMD3<Float> {
        let a: Float = Float(heading) * 2 * .pi / Float(headings)
        return SIMD3<Float>(sin(a), 0, -cos(a))
    }

    // MARK: Chapter 25: performance bound to the play

    static let tossBin = 4, followBin = 5, followTicks = 30
    static let lungeTicks = 6, recoveryBins = 6, recoveryBin = 3
    static let reachBin: Float = 0.1
    /// The plate official looks over the catcher's shoulder on the batter's side: his trunk tips this far to his left.
    static let officialLean: Float = -0.3

    /// Which athlete the core's fielding names, from the tick it ends the throw: at the plate, a base or the outfield the
    /// fielder it counts (at the plate that can be the batter or the official the ball met), or the pitcher taking his own
    /// ball; a fan or nobody names no one.
    func selected(_ s: StadiumSnapshot) -> (athlete: Int, at: Int)? {
        guard let th = s.ride.pitcher.throwInPlay, th.ended >= 0, s.tick >= th.ended,
              s.ride.pitcher.ball.state == .settled || s.ride.pitcher.ball.state == .dead else { return nil }
        let name: String
        switch th.who {
        case .atPlate, .atBase, .outfield:
            guard Fielder.all.indices.contains(th.by) else { return nil }
            name = Fielder.all[th.by].name
        case .pitcherHimself: name = "pitcher"
        case .fan, .nobody: return nil
        }
        guard let i = athletes.firstIndex(where: { $0.name == name }) else { return nil }
        return (i, th.ended)
    }

    /// The selected athlete when he carries a glove: he takes the ball at the catch point and holds it. The batter and
    /// the official carry none, so a ball that meets them stays where the core leaves it.
    func fielding(_ s: StadiumSnapshot) -> (athlete: Int, at: Int)? {
        guard let pick = selected(s), carriesGlove(pick.athlete) else { return nil }
        return pick
    }

    func carriesGlove(_ i: Int) -> Bool {
        switch athletes[i].role {
        case .fieldBatter, .fieldOfficial, .fieldRunner: false
        default: true
        }
    }

    /// The expression table (chapter 25), read afresh every tick so a cut always shows current state: the pitcher is
    /// exasperated through the balk interval whether or not its caption shows; otherwise a ball in live flight alarms
    /// everyone, the completed non-balk coverage pleases the home side, and the rest is concentration. A toss alone is not
    /// live flight.
    func signal(_ i: Int, snapshot s: StadiumSnapshot) -> FaceSignal {
        let a = athletes[i]
        let call = s.ride.lastThrow.flatMap { s.tick >= s.ride.lastThrowTick ? $0 : nil }
        let since = s.tick - s.ride.lastThrowTick
        if a.role == .fieldPitcher, let call, call.outcome.isBalk, since < balkTicks { return .exasperated }
        if s.ride.pitcher.ball.state == .flying { return .alarmed }
        if let call, !call.outcome.isBalk, since < coverageTicks, Self.homeSide(a.role) { return .happy }
        return .pensive
    }

    /// The defending club: the pitcher, catcher and fielders. The batter, runners and the official are not.
    static func homeSide(_ role: SkinRole) -> Bool {
        role == .fieldPitcher || role == .fieldCatcher || role == .fieldInfielder || role == .fieldOutfielder
    }

    /// One state per athlete and tick from the core's ball, bases and call; nothing here decides a play.
    func state(_ i: Int, snapshot s: StadiumSnapshot) -> AthleteState {
        let a = athletes[i]
        let pz = s.ride.pitcher
        let ball = SceneMapping.scene(pz.ball.pos)
        let rest = Self.heading(a.facing)
        let signal = self.signal(i, snapshot: s)
        let call = s.ride.lastThrow.flatMap { s.tick >= s.ride.lastThrowTick ? $0 : nil }
        let since = s.tick - s.ride.lastThrowTick
        // The selected glove at the actual catch point, then the ball held.
        let caught: AthleteState? = fielding(s).flatMap { $0.athlete == i ? catchState(i, snapshot: s, age: s.tick - $0.at, signal: signal) : nil }
        // The body reacts to a call for Revision 2's reaction time; the face keeps the table's signal for its whole clock.
        // A reaction outranks the catch: the fielder holding the ball keeps his step's place and facing, the ball in his glove.
        let balk = a.role == .fieldPitcher && call?.outcome.isBalk == true && since < min(balkTicks, Self.reactTicks)
        let covered = call.map { !$0.outcome.isBalk && since < min(coverageTicks, Self.reactTicks) } == true && Self.homeSide(a.role)
        if balk || covered {
            return AthleteState(pose: .react, signal: signal, heading: caught?.heading ?? rest, gaze: .zero, offset: caught?.offset ?? .zero)
        }
        if let caught { return caught }
        // The pitcher presents the ball, raises the hand in the upper toss and follows through after the release.
        if a.role == .fieldPitcher {
            switch pz.ball.state {
            case .tossing:
                let cycle = pitch.tossAir + pitch.tossHeld
                let k = ((s.tick - pz.tossStart) % cycle + cycle) % cycle
                return AthleteState(pose: .stance, signal: signal, heading: rest, gaze: SIMD2<Float>(0, -0.2), action: .toss(k / Self.tossBin))
            case .captured:
                return AthleteState(pose: .stance, signal: signal, heading: rest, gaze: .zero, action: .set)
            case .flying where s.tick - pz.ball.since < Self.followTicks:
                return AthleteState(pose: .stance, signal: signal, heading: rest, gaze: .zero,
                                    action: .followThrough(max(0, s.tick - pz.ball.since) / Self.followBin))
            default: break
            }
        }
        // Attention follows the live ball; the batter keeps his lead shoulder to the mound and turns only his eyes, and
        // runners face the mound.
        let live = pz.ball.state == .flying || pz.ball.state == .tossing || pz.ball.state == .captured
        if live && a.role != .fieldRunner {
            let gaze = Self.gaze(from: a.ground, facing: a.role == .fieldBatter ? a.facing : Self.toward(a.ground, ball), to: ball)
            if a.role == .fieldBatter { return AthleteState(pose: .stance, signal: signal, heading: rest, gaze: gaze) }
            let toward = Self.heading(Self.toward(a.ground, ball))
            // The catcher keeps his target and the official his offset stance while they follow the ball.
            if a.role == .fieldCatcher || a.role == .fieldOfficial {
                return AthleteState(pose: .stance, signal: signal, heading: toward, gaze: gaze)
            }
            return AthleteState(pose: .track, signal: signal, heading: toward, gaze: gaze)
        }
        return AthleteState(pose: .stance, signal: signal, heading: rest, gaze: .zero)
    }

    /// Pupil offset toward a point: across from the bearing relative to the facing, up from its elevation.
    static func gaze(from ground: SIMD3<Float>, facing: SIMD3<Float>, to point: SIMD3<Float>) -> SIMD2<Float> {
        let flat = SIMD3<Float>(point.x - ground.x, 0, point.z - ground.z)
        let far: Float = max(1, FigureRig.length(flat))
        let up: Float = point.y - (ground.y + 1.6)
        let right: SIMD3<Float> = FigureRig.cross(facing, SIMD3<Float>(0, 1, 0))
        let across: Float = atan2(FigureRig.dot(flat, right), FigureRig.dot(flat, facing))
        // Tenths, so a moving ball reuses a handful of faces rather than one per tick.
        func tenth(_ v: Float) -> Float { (max(-1, min(1, v)) * 10).rounded() / 10 }
        return SIMD2<Float>(tenth(across / (Float.pi / 4)), tenth(up / far * 2))
    }

    /// The selected athlete faces the catch point; on the catch tick he steps and, for a high ball, leaps so his glove is at
    /// it; then he comes back to his station with the ball held before his chest.
    func catchState(_ i: Int, snapshot s: StadiumSnapshot, age: Int, signal: FaceSignal) -> AthleteState {
        let a = athletes[i]
        let point = Self.onGround(SceneMapping.scene(s.ride.pitcher.ball.pos))
        let heading = Self.heading(Self.toward(a.ground, point))
        let recovered = Self.lungeTicks + Self.recoveryBins * Self.recoveryBin
        if age >= recovered { return AthleteState(pose: .stance, signal: signal, heading: heading, gaze: .zero, action: .holding) }
        let reach = catchReach(i, height: point.y - Self.groundHeight(point))
        let full = lungeOffset(i, heading: heading, reach: reach, point: point)
        if age < Self.lungeTicks {
            return AthleteState(pose: .track, signal: signal, heading: heading, gaze: SIMD2<Float>(0, 0.2),
                                action: .catching(reach: reach, phase: 0), offset: full)
        }
        let phase = min(Self.recoveryBins, 1 + (age - Self.lungeTicks) / Self.recoveryBin)
        let back = smoothstep(Double(phase) / Double(Self.recoveryBins))
        return AthleteState(pose: .track, signal: signal, heading: heading, gaze: .zero, action: .catching(reach: reach, phase: phase),
                            offset: full * (1 - back))
    }

    /// The catch height bin: the glove's height above the athlete's feet, capped at a raised glove (higher balls are met by
    /// a leap, at most leapMax).
    func catchReach(_ i: Int, height: Float) -> Int {
        let top: Float = gloveTop(i)
        return Int((min(top, max(Self.lowGlove, height)) / Self.reachBin).rounded(.down))
    }

    static let lowGlove: Float = 0.12, leapMax: Float = 0.6
    /// A low ball is met squatting and stooping (FigureRig.standing folds the trunk by a crouch's excess over 1).
    static let groundCrouch: Float = 1.7

    /// The highest a raised glove reaches standing, in metres above the feet: shoulder height and most of the arm.
    func gloveTop(_ i: Int) -> Float {
        let b = athletes[i].variant.figure.build
        return (b.foot + b.shin + b.thigh + b.torso * 0.9) * b.head + (b.upperArm + b.forearm) * b.head * 0.72
    }

    /// Where the glove reaches in figure space for a catch height bin: low balls are met crouching, forward and down;
    /// higher ones forward at the side; the top of the range over the head.
    func reachPoint(_ i: Int, reach: Int) -> (target: SIMD3<Float>, crouch: Float) {
        let a = athletes[i]
        let b = a.variant.figure.build
        // A seated ball's centre is never lower than the world ball's radius above the ground.
        let y: Float = max(Self.worldBall, Float(reach) * Self.reachBin)
        let side: Float = -(b.shoulders * b.headWidth / 2 + 0.06)
        if y < 0.9 { return (SIMD3<Float>(side * 0.8, y, -0.55), max(a.crouch, Self.groundCrouch)) }
        return (SIMD3<Float>(side, y, y > gloveTop(i) - 0.25 ? -0.25 : -0.45), min(a.crouch, 0.2))
    }

    /// The frame offset that puts the reach point on the catch point: a step along the facing and a leap for a ball above
    /// the raised glove, at most leapMax; a ball higher still drops into the glove (ballPosition).
    func lungeOffset(_ i: Int, heading: Int, reach: Int, point: SIMD3<Float>) -> SIMD3<Float> {
        let a = athletes[i]
        let local = reachPoint(i, reach: reach).target
        let forward = Self.facing(heading), up = SIMD3<Float>(0, 1, 0)
        let right = FigureRig.cross(forward, up)
        let at: SIMD3<Float> = a.ground + right * local.x + up * local.y - forward * local.z
        var offset: SIMD3<Float> = point - at
        // The step lands on the drawn ground (down the mound's slope for the pitcher); a high ball adds the leap.
        let drop: Float = Self.groundHeight(a.ground + SIMD3<Float>(offset.x, 0, offset.z)) - a.ground.y
        offset.y = max(0, min(Self.leapMax, offset.y - drop)) + drop
        return offset
    }

    /// The drawn field's ground under a scene point: the venue's mound (its plateau at the accepted rubber) and zero
    /// beyond it, from the library that draws them.
    static func groundHeight(_ p: SIMD3<Float>) -> Float {
        fc_field_ground(p.x, -p.z, Float(SceneMapping.mound.z), Float(SceneMapping.mound.y))
    }

    /// A ball as drawn rests on the drawn ground: the core's flat floor lies under the mound, so a ball there is lifted
    /// onto the clay, and the world ball never sinks below its own radius (chapter 25: visible through a drop).
    static func onGround(_ p: SIMD3<Float>) -> SIMD3<Float> {
        SIMD3<Float>(p.x, max(p.y, groundHeight(p) + worldBall), p.z)
    }

    /// The ball as both views draw it: the core's, except that after a catch it rides in the selected glove, joining it
    /// over the first few ticks from the actual catch point (chapter 25: one ball, never an extra play).
    func ballPosition(_ s: StadiumSnapshot, skin: ResolvedSkin?) -> SIMD3<Float> {
        let core = Self.onGround(SceneMapping.scene(s.ride.pitcher.ball.pos))
        guard let pick = fielding(s) else { return core }
        let age = s.tick - pick.at
        let state = self.state(pick.athlete, snapshot: s)
        let d = depiction(pick.athlete, state: state)
        guard let pocket = gloveBall(pick.athlete, d) else { return core }
        let world = frame(pick.athlete, state: state).world(pocket)
        let join: Float = min(1, Float(age) / Float(Self.lungeTicks))
        return core + (world - core) * join
    }

    /// The centre of a ball seated in the glove's pocket, in figure space.
    func gloveBall(_ i: Int, _ d: PersonDepiction) -> SIMD3<Float>? { pocket(i, d.skeleton) }

    /// The accepted world ball's radius (StadiumEntities' ball and the library's ball prop).
    static let worldBall: Float = 0.12

    /// The glove's pocket for a skeleton: the glove's heel is at the left wrist with its fingers along the hand
    /// (FieldCast.gloveFrame), and the world ball rests on the pocket, 18 glove units along the hand, its surface on the
    /// pocket's face 6.2 units out of the palm.
    func pocket(_ i: Int, _ s: FigureSkeleton) -> SIMD3<Float>? {
        guard s.hands.count == 2, s.elbows.count == 2 else { return nil }
        let unit: Float = 0.4 * athletes[i].variant.figure.build.head / 43
        let f = Self.gloveFrame(FigureConstruction.along(s.elbows[0], s.hands[0]))
        return s.hands[0] + f.y * (18 * unit) + f.z * (6.2 * unit + Self.worldBall)
    }

    /// The glove's frame on the fielding hand: the palm's, turned half a turn about the hand when its pocket would open
    /// toward the wearer (a raised forearm), so the pocket faces away from him and the thumb lies on the anatomical side.
    static func gloveFrame(_ f: (x: SIMD3<Float>, y: SIMD3<Float>, z: SIMD3<Float>)) -> (x: SIMD3<Float>, y: SIMD3<Float>, z: SIMD3<Float>) {
        f.z.z > 0 ? (-f.x, f.y, -f.z) : f
    }

    func frame(_ i: Int, heading: Int) -> PersonFrame {
        let a = athletes[i]
        let forward = Self.facing(heading)
        let up = SIMD3<Float>(0, 1, 0)
        return PersonFrame(origin: a.ground, right: FigureRig.cross(forward, up), up: up, back: -forward)
    }

    /// The frame for a state: its heading and, for the selected fielder, the step toward the catch.
    func frame(_ i: Int, state: AthleteState) -> PersonFrame {
        var f = frame(i, heading: state.heading)
        f.origin += state.offset
        return f
    }

    func depiction(_ i: Int, state: AthleteState) -> PersonDepiction {
        let a = athletes[i]
        let person = PersonState(pose: state.pose, signal: state.signal, gaze: state.gaze)
        var targets = batGrip(i, pose: state.pose)
        var crouch = a.crouch
        let b = a.variant.figure.build
        switch state.action {
        case .toss(let bin):
            targets.right = palmed(i, pose: state.pose, crouch: crouch, targets: targets, want: tossPalm(i, tick: bin * Self.tossBin + Self.tossBin / 2))
        case .set:
            targets.right = palmed(i, pose: state.pose, crouch: crouch, targets: targets, want: tossPalm(i, tick: pitch.tossAir))
        case .followThrough(let bin):
            let u: Float = min(1, (Float(bin) + 0.5) * Float(Self.followBin) / Float(Self.followTicks))
            targets.right = palmed(i, pose: state.pose, crouch: crouch, targets: targets, want: followPalm(i, u: u))
        case .catching(let reach, let phase):
            let meet = reachPoint(i, reach: reach)
            let hold = holdPoint(i)
            let k: Float = smoothstep(Double(phase) / Double(Self.recoveryBins))
            targets.left = meet.target + (hold - meet.target) * k
            crouch = meet.crouch + (a.crouch - meet.crouch) * k
            targets.left = pocketed(i, pose: state.pose, crouch: crouch, targets: targets)
        case .holding:
            targets.left = holdPoint(i)
            targets.left = pocketed(i, pose: state.pose, crouch: crouch, targets: targets)
        case .none:
            if a.role == .fieldCatcher && state.pose == .stance { targets.left = catcherTarget(i) }
        }
        let side: Float = a.role == .fieldOfficial ? Self.officialLean : 0
        let sk = FigureRig.standing(b, pose: state.pose, crouch: crouch, targets: targets, style: a.variant.figure.style, side: side)
        let model = FigureConstruction.build(a.variant.figure, face: a.variant.face, skeleton: sk, signal: person.signal, gaze: person.gaze)
        let anchors = FigureAnchoring.anchors(model, recipe: a.variant.figure, face: a.variant.face, skeleton: sk)
        return PersonDepiction(variant: a.variant, accommodation: .seat, state: person, skeleton: sk, model: model, anchors: anchors)
    }

    /// The left wrist target that seats the glove's pocket on `targets.left`: two corrections of the wrist by the pocket's
    /// miss, through the same rig.
    func pocketed(_ i: Int, pose: FigurePoseKind, crouch: Float, targets: HandTargets) -> SIMD3<Float>? {
        guard let want = targets.left else { return nil }
        let a = athletes[i]
        var t = targets
        for _ in 0..<2 {
            let sk = FigureRig.standing(a.variant.figure.build, pose: pose, crouch: crouch, targets: t, style: a.variant.figure.style)
            guard let at = pocket(i, sk), let wrist = t.left else { break }
            t.left = wrist + (want - at)
        }
        return t.left
    }

    /// The pitcher's throwing palm at a tick of the toss cycle, in figure space: cupping the held ball's lower outer side
    /// on its surface, rising a quarter metre through the upper toss and back to receive it. The ball's path is the core's.
    func tossPalm(_ i: Int, tick k: Int) -> SIMD3<Float> {
        let g = pitch.glove
        // The pitcher's local frame points toward third base (his right), up and toward the plate (his forward).
        let ball = SIMD3<Float>(Float(g.x.double), Float(g.y.double), -Float(g.z.double))
        let cup: SIMD3<Float> = ball + SIMD3<Float>(0.42, -0.91, 0) * Self.worldBall
        guard k < pitch.tossAir else { return cup }
        let tau: Float = Float(k) / Float(pitch.tossAir)
        return cup + SIMD3<Float>(0, 0.25 * sin(Float.pi * tau), -0.05 * sin(Float.pi * tau))
    }

    /// The throwing palm through the follow-through, `u` from the release (0) to its end (1): the arm swings from the set
    /// forward and up over the throwing shoulder, nearly straight, then down across the body toward the opposite knee.
    func followPalm(_ i: Int, u: Float) -> SIMD3<Float> {
        let a = athletes[i]
        let b = a.variant.figure.build
        let h: Float = b.head
        let shoulder: SIMD3<Float> = FigureRig.standing(b, pose: .stance, crouch: a.crouch, style: a.variant.figure.style).shoulders[1]
        let start: SIMD3<Float> = tossPalm(i, tick: pitch.tossAir) - shoulder
        // The wrist at 0.97 of the arm's length (the elbow near 150 degrees), the palm 0.08 head heights beyond it.
        let reach: Float = (0.97 * (b.upperArm + b.forearm) + 0.08) * h
        let over = FigureRig.unit(SIMD3<Float>(0, 0.7, -0.7))
        let across = FigureRig.unit(SIMD3<Float>(-0.3 * b.shoulders * b.headWidth, (b.foot + b.shin) * h * 1.4, -0.45) - shoulder)
        if u < 0.5 {
            let k: Float = u * 2
            let out: Float = FigureRig.length(start) + (reach - FigureRig.length(start)) * smoothstep(Double(k))
            return shoulder + FigureRig.unit(FigureRig.unit(start) * (1 - k) + over * k) * out
        }
        let k: Float = (u - 0.5) * 2
        return shoulder + FigureRig.unit(over * (1 - k) + across * k) * reach
    }

    /// The right wrist target that puts the palm's centre (the hand part, 0.08 head heights along the hand) on `want`:
    /// two corrections through the same rig.
    func palmed(_ i: Int, pose: FigurePoseKind, crouch: Float, targets: HandTargets, want: SIMD3<Float>) -> SIMD3<Float> {
        let a = athletes[i]
        let h: Float = a.variant.figure.build.head
        var t = targets
        t.right = want
        for _ in 0..<2 {
            let sk = FigureRig.standing(a.variant.figure.build, pose: pose, crouch: crouch, targets: t, style: a.variant.figure.style)
            guard sk.hands.count == 2, sk.elbows.count == 2, let wrist = t.right else { break }
            let palm: SIMD3<Float> = sk.hands[1] + FigureConstruction.along(sk.elbows[1], sk.hands[1]).y * (0.08 * h)
            t.right = wrist + (want - palm)
        }
        return t.right ?? want
    }

    /// Where a fielder holds a caught ball: the glove before the chest.
    func holdPoint(_ i: Int) -> SIMD3<Float> {
        let b = athletes[i].variant.figure.build
        let h: Float = b.head
        return SIMD3<Float>(-0.12, (b.foot + b.shin + b.thigh + b.torso * 0.55) * h, -0.42)
    }

    /// The catcher's target: the glove up before his chest with the pocket toward the mound, clear of his face.
    func catcherTarget(_ i: Int) -> SIMD3<Float> {
        let a = athletes[i]
        let sk = FigureRig.standing(a.variant.figure.build, pose: .stance, crouch: a.crouch, style: a.variant.figure.style)
        let chest: SIMD3<Float> = sk.hip + (sk.neck - sk.hip) * 0.55
        // The wrist a little above and before the chest, the fingers up and across, so the pocket opens to the mound.
        return chest + SIMD3<Float>(-0.05, 0.1, -0.3)
    }

    /// The bat's study unit in metres: grip midpoint to tip spans the accepted 0.84 m (DD-J1).
    static let batUnit: Float = 0.84 / 181.5
    /// The accepted bat direction in figure space: up, toward the rear shoulder and back.
    static let batDirection: SIMD3<Float> = FigureRig.unit(SIMD3<Float>(0.25, 0.9, 0.45))

    /// The batter's ready grip with a constructed bat: both palms on the handle 25 study units apart, in front of the
    /// rear shoulder, the bat rising over it. Targets are wrists; each palm sits 0.14 head heights along its hand.
    func batGrip(_ i: Int, pose: FigurePoseKind) -> HandTargets {
        guard batGripped, athletes.indices.contains(i), athletes[i].role == .fieldBatter else { return HandTargets() }
        let a = athletes[i]
        let b = a.variant.figure.build
        let h: Float = b.head
        let sk = FigureRig.standing(b, pose: pose, crouch: a.crouch, style: a.variant.figure.style)
        guard sk.shoulders.count == 2 else { return HandTargets() }
        let mid: SIMD3<Float> = sk.shoulders[1] + SIMD3<Float>(-0.16 * h, -0.32 * h, -0.58 * h)
        let lower: SIMD3<Float> = mid - Self.batDirection * (12.5 * Self.batUnit)
        let upper: SIMD3<Float> = mid + Self.batDirection * (12.5 * Self.batUnit)
        let left: SIMD3<Float> = lower - FigureRig.unit(lower - sk.shoulders[0]) * (0.14 * h)
        let right: SIMD3<Float> = upper - FigureRig.unit(upper - sk.shoulders[1]) * (0.14 * h)
        return HandTargets(left: left, right: right)
    }

    /// Equipment stays in the grip through every turn: a glove on the fielding hand, a bat in the batter's.
    func equipment(_ i: Int, _ d: PersonDepiction, skin: ResolvedSkin?) -> [FigurePart] {
        let a = athletes[i]
        let h: Float = a.variant.figure.build.head
        if ConstructedStyle(skin).props && a.variant.figure.style == .rounded {
            switch a.role {
            case .fieldBatter: return Self.bat(through: d, skin: skin)
            case .fieldOfficial, .fieldRunner: return []
            default: return Self.glove(on: d, h: h, skin: skin)
            }
        }
        switch a.role {
        case .fieldBatter:
            let wood = skin?.recipe(.propBat)?.color("wood", Paint(0.82, 0.66, 0.42)) ?? Paint(0.82, 0.66, 0.42)
            let grip: SIMD3<Float> = (d.anchors.leftGrip + d.anchors.rightGrip) / 2
            let tip: SIMD3<Float> = grip + FigureRig.unit(SIMD3<Float>(0.25, 0.9, 0.45)) * 0.84
            return [FigureConstruction.segment("bat", grip, tip, radius: 0.028, depth: 0.028, overlap: 0, paint: wood, shape: .ellipsoid)]
        case .fieldOfficial, .fieldRunner:
            return []
        default:
            let leather = skin?.recipe(.propGlove)?.color("leather", Paint(0.55, 0.32, 0.16)) ?? Paint(0.55, 0.32, 0.16)
            let hand = d.model.parts.first { $0.name == "hand" }
            let shape: FigurePart.Shape = a.variant.figure.style == .rounded ? .ellipsoid : .box
            return [FigurePart(name: "glove", shape: shape, centre: d.anchors.leftGrip, ax: hand?.ax ?? SIMD3<Float>(1, 0, 0),
                               ay: hand?.ay ?? SIMD3<Float>(0, 1, 0), az: hand?.az ?? SIMD3<Float>(0, 0, 1),
                               radii: SIMD3<Float>(0.2 * h, 0.27 * h, 0.12 * h), paint: leather)]
        }
    }
}

extension FieldCast {
    /// The constructed bat through both palms: its axis runs from the lower grip to the upper and the knob sits 28.5
    /// study units below their midpoint, so the palms fall 16 and 41 units from the knob with the dark wrap below them.
    static func bat(through d: PersonDepiction, skin: ResolvedSkin?) -> [FigurePart] {
        let lower = d.anchors.leftGrip, upper = d.anchors.rightGrip
        let span: SIMD3<Float> = upper - lower
        let along: SIMD3<Float> = FigureRig.length(span) > 0.02 ? FigureRig.unit(span) : batDirection
        let knob: SIMD3<Float> = (lower + upper) / 2 - along * (28.5 * batUnit)
        let ref: SIMD3<Float> = abs(along.z) < 0.9 ? SIMD3<Float>(0, 0, 1) : SIMD3<Float>(1, 0, 0)
        let x: SIMD3<Float> = FigureRig.unit(FigureRig.cross(along, ref))
        let z: SIMD3<Float> = FigureRig.cross(x, along)
        return FieldGeometry.propParts(.bat, skin: skin, unit: Double(batUnit)).map { placed($0, origin: knob, x: x, y: along, z: z) }
    }

    /// The constructed glove on the fielding hand: the heel at the wrist, the fingers along the hand and the pocket on
    /// the palm side, sized to the accepted glove (0.4 head heights across).
    static func glove(on d: PersonDepiction, h: Float, skin: ResolvedSkin?) -> [FigurePart] {
        guard let hand = d.model.parts.first(where: { $0.name == "hand" }), let wrist = d.skeleton.hands.first else { return [] }
        let f = gloveFrame((hand.ax, hand.ay, hand.az))
        return FieldGeometry.propParts(.glove, skin: skin, unit: Double(0.4 * h / 43)).map {
            placed($0, origin: wrist, x: f.x, y: f.y, z: f.z)
        }
    }

    /// A prop part carried into a figure-space frame (x, y, z right-handed).
    static func placed(_ part: FigurePart, origin: SIMD3<Float>, x: SIMD3<Float>, y: SIMD3<Float>, z: SIMD3<Float>) -> FigurePart {
        func turn(_ v: SIMD3<Float>) -> SIMD3<Float> { x * v.x + y * v.y + z * v.z }
        var p = part
        p.centre = origin + turn(part.centre)
        p.ax = turn(part.ax)
        p.ay = turn(part.ay)
        p.az = turn(part.az)
        return p
    }

    /// Original broad back numbers, fixed per athlete so they never change between the ride, cutaways and detail
    /// levels (chapter 17). Officials carry none.
    static let numbers: [String: Int] = [
        "pitcher": 21, "catcher": 8, "first baseman": 14, "second baseman": 4, "shortstop": 6, "third baseman": 12,
        "left fielder": 9, "center fielder": 3, "right fielder": 17, "batter": 25,
        "runner on first": 2, "runner on second": 11, "runner on third": 30,
    ]

    func number(_ i: Int) -> Int? { athletes.indices.contains(i) ? Self.numbers[athletes[i].name] : nil }

    /// Whether the athlete wears a constructed Field r2 club uniform (band or sides) with a number and a cap device;
    /// officials wear no team device.
    func hasMarks(_ i: Int) -> Bool {
        guard number(i) != nil, athletes[i].variant.figure.style == .rounded else { return false }
        let pattern = athletes[i].variant.figure.look.pattern
        return pattern == .band || pattern == .sides
    }

    /// The athlete's club marks: the back number and the device on the cap front. A separate model, so it can drop out
    /// where it would be illegible: small lettering and an emblem show from chapter 19's fine band, judged by the
    /// athlete's standing height in the final picture (DetailBands, DD-K2).
    func marks(_ i: Int, _ d: PersonDepiction) -> [FigurePart] { numeral(i, d) + capDevice(i, d) }

    typealias Segment = (x0: Float, y0: Float, x1: Float, y1: Float)

    /// A broad numeral on a 3 x 5 cell, stroke 0.9: squared bowls with open joints at the corners.
    static func segments(_ digit: Int) -> [Segment] {
        let a: Segment = (0.5, 4.1, 2.5, 5), b: Segment = (2.1, 2.5, 3, 4.5), c: Segment = (2.1, 0.5, 3, 2.5)
        let d: Segment = (0.5, 0, 2.5, 0.9), e: Segment = (0, 0.5, 0.9, 2.5), f: Segment = (0, 2.5, 0.9, 4.5), g: Segment = (0.5, 2.05, 2.5, 2.95)
        switch digit {
        case 0: return [a, b, c, d, e, f]
        case 1: return [(1.05, 0, 1.95, 5), (0.3, 3.8, 1.05, 4.6)]
        case 2: return [a, b, g, e, d]
        case 3: return [a, b, g, c, d]
        case 4: return [f, g, b, c]
        case 5: return [a, f, g, c, d]
        case 6: return [a, f, g, e, c, d]
        case 7: return [a, b, c]
        case 8: return [a, b, c, d, e, f, g]
        default: return [a, b, c, d, f, g]
        }
    }

    /// The athlete's number between the shoulder blades, a third of the back panel's height and clear of the visitor
    /// sides, reading correctly from behind. Each stroke sits on the garment surface and follows its curve.
    func numeral(_ i: Int, _ d: PersonDepiction) -> [FigurePart] {
        guard hasMarks(i), let n = number(i) else { return [] }
        let look = athletes[i].variant.figure.look
        let b = athletes[i].variant.figure.build
        let s = d.skeleton
        let torso = FigureConstruction.along(s.hip, s.neck)
        let length: Float = FigureRig.length(s.neck - s.hip)
        let centre: SIMD3<Float> = s.hip + (s.neck - s.hip) * 0.64
        let unit: Float = length / 3 / 5
        let digits: [Int] = String(n).compactMap { $0.wholeNumberValue }
        let advance: Float = 3.8 * unit
        let total: Float = Float(digits.count) * 3 * unit + Float(max(0, digits.count - 1)) * 0.8 * unit
        // Figures face -z with their left at -x (FigureRig), so a reader behind the athlete faces the same way and reads
        // along +x; each box frame (x, y, z) stays right-handed with z out of the back.
        let right: SIMD3<Float> = torso.x, up: SIMD3<Float> = torso.y, out: SIMD3<Float> = torso.z
        let plane: Float = b.chest * b.head * 0.56 + 0.006
        var parts: [FigurePart] = []
        for (k, digit) in digits.enumerated() {
            let x0: Float = -total / 2 + Float(k) * advance
            for seg in Self.segments(digit) {
                let cx: Float = x0 + (seg.x0 + seg.x1) / 2 * unit
                let cy: Float = ((seg.y0 + seg.y1) / 2 - 2.5) * unit
                let axis: SIMD3<Float> = centre + right * cx + up * cy
                var at: SIMD3<Float> = axis + out * plane
                var normal: SIMD3<Float> = out
                if let hit = Self.surface(d.model.parts, named: Self.shirt, from: axis + out * 2, along: -out) {
                    at = hit.point + hit.normal * 0.006
                    normal = hit.normal
                }
                let ax: SIMD3<Float> = FigureRig.unit(right - normal * FigureRig.dot(right, normal))
                let ay: SIMD3<Float> = FigureRig.cross(normal, ax)
                parts.append(FigurePart(name: "numeral", shape: .box, centre: at, ax: ax, ay: ay, az: normal,
                                        radii: SIMD3<Float>((seg.x1 - seg.x0) / 2 * unit, (seg.y1 - seg.y0) / 2 * unit, 0.004), paint: look.accent))
            }
        }
        return parts
    }

    /// The club's device on the cap front, above the bill, in one solid colour: the home folded tab with its stripe cut
    /// out (bone on the marine cap), or the visitors' paired panels (light on the violet cap). Chapter 17's small
    /// treatment: one legible solid or cutout, no lettering.
    func capDevice(_ i: Int, _ d: PersonDepiction) -> [FigurePart] {
        guard hasMarks(i), let cap = d.model.parts.first(where: { $0.name == "cap" && $0.shape == .ellipsoid }) else { return [] }
        let look = athletes[i].variant.figure.look
        let h: Float = athletes[i].variant.figure.build.head
        // Seen from in front of the figure (which faces -z) the reader's right is -x; the box frame stays right-handed.
        let right: SIMD3<Float> = -cap.ax, up: SIMD3<Float> = cap.ay, out: SIMD3<Float> = -cap.az
        let centre: SIMD3<Float> = cap.centre + up * (0.11 * h)
        typealias Box = (u0: Float, v0: Float, u1: Float, v1: Float)
        let boxes: [Box]
        let unit: Float
        let paint: Paint
        if look.pattern == .band {
            // Folded tab: upper block with a stepped clipped corner, the stripe left open, lower block and return.
            unit = 0.25 * h
            boxes = [(-0.5, 0.07, 0.31, 0.31), (0.31, 0.07, 0.405, 0.215), (0.405, 0.07, 0.5, 0.12), (-0.5, -0.31, 0.5, -0.06),
                     (-0.58, -0.45, 0.42, -0.31)]
            paint = look.shirt
        } else {
            unit = 0.19 * h
            boxes = [(-0.33, -0.5, -0.05, 0.5), (0.05, -0.5, 0.33, 0.5)]
            paint = look.accent
        }
        // Centre the device's own box on the cap point.
        let mu: Float = ((boxes.map { $0.u0 }.min() ?? 0) + (boxes.map { $0.u1 }.max() ?? 0)) / 2
        let mv: Float = ((boxes.map { $0.v0 }.min() ?? 0) + (boxes.map { $0.v1 }.max() ?? 0)) / 2
        var parts: [FigurePart] = []
        for b in boxes {
            let cu: Float = ((b.u0 + b.u1) / 2 - mu) * unit, cv: Float = ((b.v0 + b.v1) / 2 - mv) * unit
            let axis: SIMD3<Float> = centre + right * cu + up * cv
            guard let hit = Self.surface([cap], named: ["cap"], from: axis + out * 2, along: -out) else { continue }
            let ax: SIMD3<Float> = FigureRig.unit(right - hit.normal * FigureRig.dot(right, hit.normal))
            let ay: SIMD3<Float> = FigureRig.cross(hit.normal, ax)
            parts.append(FigurePart(name: "cap-device", shape: .box, centre: hit.point + hit.normal * 0.004, ax: ax, ay: ay, az: hit.normal,
                                    radii: SIMD3<Float>((b.u1 - b.u0) / 2 * unit, (b.v1 - b.v0) / 2 * unit, 0.003), paint: paint))
        }
        return parts
    }

    static let shirt: Set<String> = ["chest", "belly", "stripe", "side-band"]

    /// Where a ray first meets the named ellipsoid parts (the shirt's trunk and bands, or the cap), with the surface
    /// normal there.
    static func surface(_ body: [FigurePart], named names: Set<String>, from origin: SIMD3<Float>,
                        along dir: SIMD3<Float>) -> (point: SIMD3<Float>, normal: SIMD3<Float>)? {
        var best: (t: Float, point: SIMD3<Float>, normal: SIMD3<Float>)? = nil
        for p in body where p.shape == .ellipsoid && names.contains(p.name) {
            let o: SIMD3<Float> = origin - p.centre
            let lo = SIMD3<Float>(FigureRig.dot(o, p.ax) / p.radii.x, FigureRig.dot(o, p.ay) / p.radii.y, FigureRig.dot(o, p.az) / p.radii.z)
            let ld = SIMD3<Float>(FigureRig.dot(dir, p.ax) / p.radii.x, FigureRig.dot(dir, p.ay) / p.radii.y, FigureRig.dot(dir, p.az) / p.radii.z)
            let a: Float = FigureRig.dot(ld, ld), h: Float = FigureRig.dot(lo, ld), c: Float = FigureRig.dot(lo, lo) - 1
            let disc: Float = h * h - a * c
            guard a > 1e-12, disc >= 0 else { continue }
            let t: Float = (-h - disc.squareRoot()) / a
            guard t > 0 else { continue }
            if let current = best, current.t <= t { continue }
            let q: SIMD3<Float> = lo + ld * t
            let normal: SIMD3<Float> = FigureRig.unit(p.ax * (q.x / p.radii.x) + p.ay * (q.y / p.radii.y) + p.az * (q.z / p.radii.z))
            best = (t, origin + dir * t, normal)
        }
        guard let hit = best else { return nil }
        return (hit.point, hit.normal)
    }
}

extension PersonDepiction {
    /// A standing athlete or official, soles on the ground at y = 0.
    static func standing(_ v: PersonVariant, state: PersonState, crouch: Float, targets: HandTargets = HandTargets()) -> PersonDepiction {
        let sk = FigureRig.standing(v.figure.build, pose: state.pose, crouch: crouch, targets: targets, style: v.figure.style)
        let model = FigureConstruction.build(v.figure, face: v.face, skeleton: sk, signal: state.signal, gaze: state.gaze)
        let anchors = FigureAnchoring.anchors(model, recipe: v.figure, face: v.face, skeleton: sk)
        return PersonDepiction(variant: v, accommodation: .seat, state: state, skeleton: sk, model: model, anchors: anchors)
    }
}
