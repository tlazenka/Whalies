// Revision 3, milestone 6: verification and release (chapter 33). Both packages on the same recording and at the same
// ticks, a test catalog that keeps every assignment, the native batch in a fresh session, the worked control through
// tick 4999 with both packages, reconstruction and redraw, a staged package through suspension, resize and restart, ten
// resets and ten minutes on the route. See Records/R3/acceptance.csv for device, archive and release checks.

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

/// The worked control (chapter 33): the accepted interlude regression, with no input but Done at tick 4415, as
/// InterludeTests and WaterSprayTests record it. `each` sees the session after every tick.
@MainActor
private func control(_ s: StadiumSession, through last: Int, _ each: (StadiumSession) throws -> Void = { _ in }) rethrows {
    while s.tick < last {
        if s.tick == 4414 { s.phoneDone() }
        s.advance()
        try each(s)
    }
}

/// Players by team and role, never by shirt colour (chapter 33): defense is the home side, offense the visitor.
private func label(_ role: SkinRole) -> String {
    switch role {
    case .fieldBatter, .fieldRunner: "visitor \(role.rawValue)"
    case .fieldOfficial: "official \(role.rawValue)"
    default: "home \(role.rawValue)"
    }
}

/// The players a board picture shows on its face, each counted once however many of their parts are drawn.
private func players(_ shot: RideRig.CrewShot?, field: FieldCast) -> [String: Int] {
    guard let shot else { return [:] }
    var shown = Set<Int>()
    for piece in shot.pieces where piece.part == .player || piece.part == .playerHead {
        guard let i = piece.athlete, field.athletes.indices.contains(i),
              piece.points.contains(where: { $0.x >= 0 && $0.x <= 480 && $0.y >= 0 && $0.y <= 270 }) else { continue }
        shown.insert(i)
    }
    var out: [String: Int] = [:]
    for i in shown { out[label(field.athletes[i].role), default: 0] += 1 }
    return out
}

/// An athlete's activity and semantic expression, which both packages share. The reach and step of a catch follow each
/// package's own proportions (chapter 25), so a catch is compared by its phase alone.
private func activity(_ a: AthleteState) -> String {
    switch a.action {
    case .catching(_, let phase): "\(a.pose) \(a.signal) \(a.heading) catching \(phase)"
    default: "\(a.pose) \(a.signal) \(a.heading) \(a.action)"
    }
}

/// The players the board's field coverage frames well inside its face from their places on the field alone, never
/// their artwork, by team and role. Athletes stepping to a catch, by a package's own reach, are left to the drawing.
@MainActor
private func framed(_ s: StadiumSession, skipping stepping: Set<Int>) -> [String: Int] {
    let cam: PinholeCamera
    switch RideRig.jumbotron(s.snapshot, parameters: s.parameters) {
    case .ball, .pitcher:
        guard let live = s.crewLive else { return [:] }
        cam = live
    case .result, .board:
        cam = Cameras.crewInfield(RideRig.infieldCut(at: s.tick), parameters: s.parameters)
    default:
        return [:]
    }
    var out: [String: Int] = [:]
    for (i, a) in s.field.athletes.enumerated() where s.field.isVisible(i, snapshot: s.snapshot) && !stepping.contains(i) {
        let inside = [a.ground, a.ground + SIMD3<Float>(0, 1.2, 0)].allSatisfy { point in
            guard let q = cam.project(point, viewSize: RideRig.crewSize) else { return false }
            return q.x >= 20 && q.x <= 460 && q.y >= 20 && q.y <= 250
        }
        if inside { out[label(a.role), default: 0] += 1 }
    }
    return out
}

/// Whether a drawing shows at least the players framed, team by team and role by role.
private func covers(_ drawn: [String: Int], _ framed: [String: Int]) -> Bool {
    framed.allSatisfy { drawn[$0.key, default: 0] >= $0.value }
}

/// The picture the board shows now, as the face draws it.
@MainActor
private func boardPicture(_ s: StadiumSession) -> RideRig.CrewShot? {
    switch RideRig.jumbotron(s.snapshot, parameters: s.parameters) {
    case .crew: return s.crewShot()
    case .ball, .pitcher, .fan: return s.liveShot()
    case .result, .board: return RideRig.infieldShot(s.snapshot, context: s.portraitContext)
    case .whaley: return nil
    }
}

/// Food counted by identity across all of its drawn parts: every piece each delivery places now.
@MainActor
private func food(_ s: StadiumSession) -> [PieceID] {
    let context = s.portraitContext
    var out: [PieceID] = []
    for d in s.presenter.deliveries {
        let recipient = d.recipient.flatMap { context.depiction($0, snapshot: s.snapshot) }
        out += DeliveryArt.placements(d, pieces: s.presenter.pieces(d), recipient: recipient?.person, frame: recipient?.frame).map { $0.0 }
    }
    return out
}

// MARK: N09 · both packages on the same recording; a test catalog keeps every assignment

@Test
@MainActor
func bothPackagesPlayAndPresentTheSameRecordingAtTheSameTicks() throws {
    // A separate new session for each package, the same parameters, seed and ordered inputs.
    let field = session("field"), shapes = session("shapes")
    #expect(field.skin?.id == "field" && shapes.skin?.id == "shapes")
    #expect(field.parameters == shapes.parameters)
    // People: the same person, support, group and role in each package; only the artwork differs.
    func members(_ s: StadiumSession) -> [String] { s.cast.members.map { "\($0.index) \($0.role.rawValue) \($0.accommodation.rawValue)" } }
    #expect(members(field) == members(shapes) && members(field).count == 192)
    func groups(_ s: StadiumSession) -> [String] {
        s.venue.groups.map { g in
            let companions = g.companions.map { "\($0.id.position) \($0.role.rawValue) \($0.offset)" }.joined(separator: ", ")
            return "\(g.member) \(g.configuration.rawValue) skipped \(g.skipped): \(companions)"
        }
    }
    #expect(groups(field) == groups(shapes) && !groups(field).isEmpty)
    func athletes(_ s: StadiumSession) -> [String] {
        s.field.athletes.map { "\($0.name) \($0.role.rawValue) \($0.ground) \($0.facing) \($0.crouch) \(String(describing: $0.base))" }
    }
    #expect(athletes(field) == athletes(shapes) && !athletes(field).isEmpty)
    #expect(Set(field.cast.members.map(\.variant.id)).isDisjoint(with: shapes.cast.members.map(\.variant.id)), "each package draws its own")

    let checkpoints: Set<Int> = [3906, 3995, 4415, 4445, 4463, 4565, 4655]
    let view = CGSize(width: 390, height: 844)
    var compared = 0, pictured = 0, fed = 0
    while field.tick < 4999 {
        if field.tick == 4414 {
            field.phoneDone()
            shapes.phoneDone()
        }
        field.advance()
        shapes.advance()
        let t = field.tick
        // Game: the same ordered events, selected figures, ball and base state and tally.
        #expect(shapes.tick == t && field.snapshot == shapes.snapshot, "the game at \(t)")
        // Delivery: the same items, stages, grip owner and mark owners.
        #expect(field.presenter.deliveries == shapes.presenter.deliveries && field.presenter.residue == shapes.presenter.residue
                && field.presenter.catching == shapes.presenter.catching, "deliveries and marks at \(t)")
        // Presentation: the same selected picture, overlay eligibility and cues.
        #expect(RideRig.jumbotron(field.snapshot, parameters: field.parameters) == RideRig.jumbotron(shapes.snapshot, parameters: shapes.parameters),
                "the selected picture at \(t)")
        #expect(RideRig.overlays(field.snapshot, parameters: field.parameters) == RideRig.overlays(shapes.snapshot, parameters: shapes.parameters),
                "overlay eligibility at \(t)")
        #expect(StadiumAudio.cues(field.snapshot.ride.events, native: field.snapshot.ride.whaley.events)
                == StadiumAudio.cues(shapes.snapshot.ride.events, native: shapes.snapshot.ride.whaley.events), "cues at \(t)")
        guard t % 30 == 0 || checkpoints.contains(t) else { continue }
        compared += 1
        // Ground wear and the wheels, the camera, the board's mapped corners and the thought.
        #expect(field.presenter == shapes.presenter, "wear and wheels at \(t)")
        #expect(field.camera == shapes.camera, "the camera at \(t)")
        let corners = Cameras.jumbotronCorners(parameters: field.parameters)
        #expect(ScreenCorners.project(corners, camera: field.camera, viewSize: view) == ScreenCorners.project(corners, camera: shapes.camera, viewSize: view),
                "the board's corners at \(t)")
        #expect(field.snapshot.ride.incident?.thought(at: t) == shapes.snapshot.ride.incident?.thought(at: t), "the thought at \(t)")
        // Each person's activity and semantic expression.
        for i in [0, 6, 38, 85, 153, 191] {
            #expect(CrowdPerformance.state(of: i, snapshot: field.snapshot, presenter: field.presenter, seed: field.parameters.seed)
                    == CrowdPerformance.state(of: i, snapshot: shapes.snapshot, presenter: shapes.presenter, seed: shapes.parameters.seed),
                    "person \(i) at \(t)")
        }
        var stepping = Set<Int>()
        for i in field.field.athletes.indices {
            let a = field.field.state(i, snapshot: field.snapshot), b = shapes.field.state(i, snapshot: shapes.snapshot)
            #expect(activity(a) == activity(b), "athlete \(i) at \(t)")
            if a.offset != .zero || b.offset != .zero { stepping.insert(i) }
        }
        // Each package's own drawing shows the players its camera frames, counted by team and role, and the same food by
        // identity. Near the edge of the face a player can be in one package's drawing and not the other's: their
        // artwork differs in size, so only players framed well inside are compared.
        let fieldPicture = boardPicture(field), shapesPicture = boardPicture(shapes)
        #expect((fieldPicture == nil) == (shapesPicture == nil), "a picture in both or neither at \(t)")
        let framedPlayers = framed(field, skipping: stepping)
        #expect(framedPlayers == framed(shapes, skipping: stepping), "the players framed at \(t)")
        #expect(covers(players(fieldPicture, field: field.field), framedPlayers), "Field draws \(players(fieldPicture, field: field.field)) at \(t)")
        #expect(covers(players(shapesPicture, field: shapes.field), framedPlayers), "Shapes draws \(players(shapesPicture, field: shapes.field)) at \(t)")
        if !framedPlayers.isEmpty { pictured += 1 }
        let fieldFood = food(field)
        #expect(fieldFood == food(shapes), "food by identity at \(t)")
        if !fieldFood.isEmpty { fed += 1 }
    }
    #expect(field.game.digest.hex == shapes.game.digest.hex && field.recording.inputs == shapes.recording.inputs)
    #expect(compared > 150 && pictured > 0 && fed > 0, "compared \(compared), with players \(pictured), with food \(fed)")
}

@Test
func anUnusedResourceAndReorderedDeclarationsKeepEveryAssignment() throws {
    let p = StadiumParameters.stadium
    for id in ["field", "shapes"] {
        let base = try PackageCopy(id)
        let accepted = try SkinValidator.validate(base.source).get()
        var candidate = base
        // An unused decorative recipe: a second copy of the package's garden under its own identifier, bound to no role.
        let garden = try #require(base.manifest["roles"]?.object?["venue.garden"]?.string)
        let gardenPath = try #require(base.path(of: garden))
        let bytes = try #require(base.files[gardenPath])
        let spare = "\(id)-spare-garden"
        candidate.files["recipes/\(spare).json"] = bytes
        let entry = JSONValue.object(["id": .string(spare), "kind": .string("recipe"), "path": .string("recipes/\(spare).json"),
                                      "sha256": .string(SkinSHA256.hex(bytes)), "provenance": .string("CB-TEST-CATALOG"), "uses": .array([])])
        // Reorder every declaration; each role's variant list, the selection order, stays as it is.
        candidate.catalogEntries = (candidate.catalogEntries + [entry]).reversed()
        let resolved = try SkinValidator.validate(candidate.source).get()
        #expect(resolved.people == accepted.people, "\(id): the same variants in the same selection order")
        #expect(resolved.recipes == accepted.recipes, "\(id): the same recipe for every role")
        #expect(resolved.provenance[spare] == "CB-TEST-CATALOG" && resolved.digest != accepted.digest)
        // Existing assignments survive: the cast, the seating and the field population.
        let cast = CrowdCast.cast(skin: resolved, seed: p.seed, stands: p.stands)
        #expect(cast == CrowdCast.cast(skin: accepted, seed: p.seed, stands: p.stands), "\(id): the cast")
        #expect(VenueLayout.build(skin: resolved, cast: cast, seed: p.seed, stands: p.stands)
                == VenueLayout.build(skin: accepted, cast: cast, seed: p.seed, stands: p.stands), "\(id): the seating")
        #expect(FieldCast.cast(skin: resolved, seed: p.seed, parameters: p) == FieldCast.cast(skin: accepted, seed: p.seed, parameters: p),
                "\(id): the field")
        // The approved identifier still names the shipped bytes: the changed catalog cannot pass as that revision.
        let staged = SkinLibrary.stage(id, source: candidate.source)
        var digestRefused = false
        if case .failure(let rejection) = staged {
            digestRefused = rejection.issues.contains { if case .badDigest = $0.reason { true } else { false } }
        }
        #expect(digestRefused, "\(id): a changed package needs a revision of its own")
    }
}

// MARK: N10 · one ordered native batch in a fresh session

@Test
@MainActor
func onlyACoinAfterTheFirstValidContactScoresInAFreshSession() throws {
    /// A fresh session with one bubble on the field for the native game to touch.
    func fresh() throws -> (session: StadiumSession, bubble: Int) {
        let s = session()
        s.fingerBegan(at: CGPoint(x: 40, y: 250))
        s.fingerEnded(at: CGPoint(x: 40, y: 250))
        ticks(s, 14)
        let id = try #require(s.snapshot.ride.bubbles.first?.id)
        #expect(!s.snapshot.ride.whaley.engaged && s.snapshot.ride.tally.coins == 0)
        return (s, id)
    }
    func frame(_ s: StadiumSession, _ sequence: Int, _ events: [WhaleyEvent], from host: String? = nil) -> JumbotronFrame {
        JumbotronFrame(sessionID: host ?? s.whaleySessionID, sequence: sequence, observation: WhaleyObservation(ready: true, number: 1),
                       events: events)
    }
    func contact(_ id: Int, popped: Bool = false) -> WhaleyEvent {
        .bubbleContact(id: id, remainingUses: popped ? 0 : 1, popped: popped, bounced: true)
    }

    // A coin, the first valid contact and another coin in one ordered batch: only the latter coin scores.
    let (a, bubble) = try fresh()
    a.receiveWhaley(frame(a, 1, [.coin, contact(bubble), .coin]))
    ticks(a, 1)
    #expect(a.snapshot.ride.whaley.events == [.coin, contact(bubble), .coin], "the batch in its order")
    #expect(a.snapshot.ride.whaley.engaged && a.snapshot.ride.tally.coins == 1 && a.snapshot.ride.tally.goals == 0)
    // Its bubble removed, a later contact is ignored and the valid events either side of it stand.
    a.receiveWhaley(frame(a, 2, [contact(bubble, popped: true)]))
    ticks(a, 1)
    #expect(!a.snapshot.ride.bubbles.contains { $0.id == bubble })
    a.receiveWhaley(frame(a, 3, [.coin, contact(bubble), .coin]))
    ticks(a, 1)
    #expect(a.snapshot.ride.whaley.events == [.coin, .coin] && a.snapshot.ride.tally.coins == 3)
    // The run replays to the same outcome: nothing is processed twice.
    #expect(a.recording.replay().last?.ride.tally == a.snapshot.ride.tally)

    // Duplicate callbacks: the same frame again, at once and on the next tick, adds nothing.
    let (b, bubbleB) = try fresh()
    let batch = frame(b, 1, [.coin, contact(bubbleB), .coin])
    b.receiveWhaley(batch)
    b.receiveWhaley(batch)
    ticks(b, 1)
    b.receiveWhaley(batch)
    ticks(b, 1)
    #expect(b.snapshot.ride.tally.coins == 1 && b.recording.inputs.flatMap(\.whaleyFrames) == [batch])

    // A removed bubble in a fresh session: the new game no longer has the previous game's bubble, so its contact is dropped,
    // the coins either side are kept, and with no valid contact neither scores.
    let (c, gone) = try fresh()
    c.reset(to: .stadium)
    c.stop()
    #expect(c.snapshot.ride.bubbles.isEmpty)
    c.receiveWhaley(frame(c, 1, [.coin, contact(gone), .coin]))
    ticks(c, 1)
    #expect(c.snapshot.ride.whaley.events == [.coin, .coin], "the invalid contact is dropped, its neighbours kept")
    #expect(!c.snapshot.ride.whaley.engaged && c.snapshot.ride.tally.coins == 0)

    // A stale session: the previous native session's batch is refused whole; the current session's still counts.
    let (d, _) = try fresh()
    let stale = d.whaleySessionID
    d.reset(to: .stadium)
    d.stop()
    d.fingerBegan(at: CGPoint(x: 40, y: 250))
    d.fingerEnded(at: CGPoint(x: 40, y: 250))
    ticks(d, 14)
    let bubbleD = try #require(d.snapshot.ride.bubbles.first?.id)
    d.receiveWhaley(frame(d, 1, [.coin, contact(bubbleD), .coin], from: stale))
    ticks(d, 1)
    #expect(d.snapshot.ride.whaley.events.isEmpty && !d.snapshot.ride.whaley.engaged && d.snapshot.ride.tally.coins == 0)
    #expect(d.recording.inputs.allSatisfy { $0.whaleyFrames.isEmpty }, "nothing stale is recorded")
    d.receiveWhaley(frame(d, 1, [.coin, contact(bubbleD), .coin]))
    ticks(d, 1)
    #expect(d.snapshot.ride.tally.coins == 1)
}

// MARK: N11 · one recording through six systems

/// One row of the worked control as chapter 33 tabulates it.
private struct ControlRow: Equatable, CustomStringConvertible {
    var tick: Int
    var phase: String
    var subject: Int?
    var arrived: Int
    var held: Int
    var flying: Int
    var marks: [String]
    var camera: String
    var board: String

    var description: String {
        let who = subject.map { "spectator \($0)" } ?? "nobody"
        let marked = marks.isEmpty ? "none" : marks.joined(separator: " ")
        return "\(tick): \(phase); \(who); arrived \(arrived) (in the hand \(held)), in flight \(flying); marks \(marked); "
            + "camera \(camera); board \(board)"
    }
}

@MainActor
private func controlRow(_ s: StadiumSession) -> ControlRow {
    let snap = s.snapshot, p = s.parameters
    let visit = snap.ride.interlude.on
    let departure = s.presenter.deliveries.first { $0.departure }
    var arrived = 0, held = 0, flying = 0
    if let d = departure {
        for piece in s.presenter.pieces(d) {
            switch piece.state {
            case .held:
                arrived += 1
                held += 1
            case .attached: arrived += 1
            case .travelling: flying += 1
            default: break
            }
        }
    }
    let subject = departure?.recipient ?? visit?.fan
    let camera: String
    if s.camera == Cameras.rideView(snap, parameters: p) {
        camera = "ride"
    } else if let visit, s.game.figures.indices.contains(visit.fan) {
        let eyes = Cameras.eyes(on: s.game.figures[visit.fan], parameters: p)
        camera = s.camera == eyes ? "eyes" : (s.camera.position == eyes.position ? "eyes, toward the cannon" : "moving")
    } else {
        camera = "other"
    }
    return ControlRow(tick: snap.tick, phase: visit.map { "\($0.phase)" } ?? "ride", subject: subject, arrived: arrived, held: held,
                      flying: flying, marks: subject.map { s.presenter.residue.marks(for: $0).map(\.region.rawValue) } ?? [],
                      camera: camera, board: "\(RideRig.jumbotron(snap, parameters: p))")
}

/// Every limb joins, through the others, an arm that leaves the view (PhoneTests' rule for the hands).
private func handsJoined(_ limbs: [RideRig.Limb], view: CGSize) -> Bool {
    typealias V = SIMD2<Double>
    func gap(_ a: RideRig.Limb, _ b: RideRig.Limb) -> Double {
        let p = V(Double(a.from.x), Double(a.from.y)), q = V(Double(a.to.x), Double(a.to.y))
        let r = V(Double(b.from.x), Double(b.from.y)), s = V(Double(b.to.x), Double(b.to.y))
        func cross(_ u: V, _ v: V) -> Double { u.x * v.y - u.y * v.x }
        func toSegment(_ x: V, _ a: V, _ b: V) -> Double {
            let d = b - a, length = (d * d).sum()
            let t = length > 0 ? max(0, min(1, ((x - a) * d).sum() / length)) : 0
            let e = x - (a + d * t)
            return (e * e).sum().squareRoot()
        }
        let d1 = cross(q - p, r - p), d2 = cross(q - p, s - p), d3 = cross(s - r, p - r), d4 = cross(s - r, q - r)
        if d1 * d2 < 0 && d3 * d4 < 0 { return 0 }
        return min(toSegment(p, r, s), toSegment(q, r, s), toSegment(r, p, q), toSegment(s, p, q))
    }
    func off(_ p: CGPoint) -> Bool { p.x < 0 || p.y < 0 || p.x > view.width || p.y > view.height }
    var reached = Set(limbs.indices.filter { off(limbs[$0].from) || off(limbs[$0].to) })
    var grew = true
    while grew {
        grew = false
        for i in limbs.indices where !reached.contains(i) {
            let joined = reached.contains { j in
                gap(limbs[i], limbs[j]) <= max(limbs[i].fromRadius, limbs[i].toRadius) + max(limbs[j].fromRadius, limbs[j].toRadius)
            }
            if joined {
                reached.insert(i)
                grew = true
            }
        }
    }
    return !reached.isEmpty && reached.count == limbs.count
}

@Test
@MainActor
func theWorkedControlReadsTheSameWithEitherPackage() throws {
    let rows: Set<Int> = [3906, 3995, 4415, 4419, 4423, 4444, 4445, 4451, 4457, 4462, 4463, 4475, 4565, 4655]
    var recorded: [String: [ControlRow]] = [:]
    for id in ["field", "shapes"] {
        let s = session(id)
        let p = s.parameters
        let viewSize = SIMD2<Float>(390, 844)
        let frame = RideRig.phoneFrame(viewSize: viewSize)
        var table: [ControlRow] = []
        var firstMarks: [String] = []
        var resultsBefore = s.snapshot.ride.tally
        try control(s, through: 4999) { s in
            let snap = s.snapshot, t = snap.tick
            if t == 4414 { resultsBefore = snap.ride.tally }
            if rows.contains(t) { table.append(controlRow(s)) }
            switch t {
            case 3995:
                // Browsing at eye level; the board's view of him still shows the phone user with his phone.
                #expect(CrowdPerformance.state(of: 153, snapshot: snap, presenter: s.presenter, seed: p.seed).pose == .phone)
                #expect(s.liveShot().map { !$0.parts(.phone).isEmpty } == true, "\(id): the phone on the board")
            case 4415:
                // One Done begins departure; the delivery names spectator 153 and judges no request.
                let d = try #require(s.presenter.deliveries.first { $0.departure })
                #expect(d.recipient == 153 && d.requester == nil && d.id.tick == 4415)
                #expect(!snap.ride.events.contains { if case .result = $0 { true } else { false } })
                #expect(snap.ride.tally.served == resultsBefore.served && snap.ride.tally.wrong == resultsBefore.wrong)
            case 4419:
                // The first-person phone halfway down, the hands still joined at the wrist to arms that leave the view.
                let down = try #require(RideRig.phoneDown(snap, parameters: p))
                #expect(abs(down - 0.5) < 1e-9, "\(id): halfway at \(down)")
                let offset = down * (Double(viewSize.y) - frame.top + 40)
                let touch = s.phoneHand.tip(at: t, rest: RideRig.handRest(screen: frame.screen))
                let hands = RideRig.fanHands(frame: frame, offset: offset, viewSize: viewSize, tip: touch.point, pressed: touch.pressed)
                #expect(handsJoined(hands.behind + hands.over, view: CGSize(width: 390, height: 844)), "\(id): the wrist in contact")
            case 4423:
                // Hidden: the drawn phone is below the view and he holds no phone in the world, so the incoming view is clear.
                let down = try #require(RideRig.phoneDown(snap, parameters: p))
                #expect(down == 1 && frame.top + down * (Double(viewSize.y) - frame.top + 40) > Double(viewSize.y))
                #expect(CrowdPerformance.state(of: 153, snapshot: snap, presenter: s.presenter, seed: p.seed).pose == .receiving)
            case 4463:
                // The first marks, on the actual subject, as the board shows him.
                firstMarks = s.presenter.residue.marks(for: 153).map(\.region.rawValue)
                #expect(snap.ride.interlude.on?.fan == 153 && RideRig.jumbotron(snap, parameters: p) == .fan)
                #expect(s.liveShot().map { !$0.parts(.mark).isEmpty } == true, "\(id): his marks on the board")
            case 4565:
                // The ride view restored on the accepted schedule, the same person still marked.
                #expect(snap.ride.pitcher.crew == .free && snap.ride.nextAlarm == 4925)
                #expect(s.presenter.residue.marks(for: 153).map(\.region.rawValue) == firstMarks && !firstMarks.isEmpty)
            case 4655:
                // The first eligible spray, 90 ticks after the visit ends, eligible and shown in the captured state.
                #expect(snap.ride.waterSpray == WaterSpray(round: 2, startTick: 4655))
                #expect(RideRig.sprayShown(snap, firing: false) == snap.ride.waterSpray)
                // The first water leaves the blowhole.
                let rest = WhaleyMotion.pose(origin: SIMD3<Float>(0, 2, 0), headingTurns: 0, target: nil, spray: nil, tick: t)
                let hole = rest.worldPoint(WhaleyMascot.blowhole)
                let drops = WaterArtwork.drops(spray: WaterSpray(round: 2, startTick: 4655), tick: t, origin: hole, camera: s.camera)
                #expect(drops.count == 1 && drops.first.map { simd_length($0.position - hole) < 0.02 } == true)
            case 4656, 4699:
                // The first and last airborne poses: lifted and turned with the spray, the blowhole carried with the body.
                let spray = try #require(RideRig.sprayShown(snap, firing: false))
                let origin = SIMD3<Float>(0, 2, 0)
                let rest = WhaleyMotion.pose(origin: origin, headingTurns: 0, target: nil, spray: nil, tick: t)
                let airborne = WhaleyMotion.pose(origin: origin, headingTurns: 0, target: nil, spray: spray, tick: t)
                #expect(airborne.position.y > rest.position.y && airborne.yaw != rest.yaw, "\(id): airborne at \(t)")
                #expect(airborne.worldPoint(WhaleyMascot.blowhole) != rest.worldPoint(WhaleyMascot.blowhole))
                if t == 4699 {
                    #expect(WhaleyMotion.pose(origin: origin, headingTurns: 0, target: nil, spray: spray, tick: 4700) == rest,
                            "\(id): a clean landing")
                }
            case 4717:
                // The last airborne drop reaches the lens; nothing is left in the air after it.
                let spray = try #require(RideRig.sprayShown(snap, firing: false))
                let cam = s.camera
                let drops = WaterArtwork.drops(spray: spray, tick: t, origin: SIMD3<Float>(0, 2, 0), camera: cam)
                #expect(drops.count == 1 && drops.first.map { simd_length($0.position - (cam.position + cam.forward * 0.12)) < 0.05 } == true)
                #expect(WaterArtwork.drops(spray: spray, tick: t + 1, origin: SIMD3<Float>(0, 2, 0), camera: cam).isEmpty)
            default:
                break
            }
        }
        #expect(s.tick == 4999 && s.snapshot.ride.waterSpray?.isActive(at: 4999) == false)
        print("N11 \(id)")
        for row in table { print("  \(row)") }
        recorded[id] = table
    }
    let table = try #require(recorded["field"])
    #expect(table == recorded["shapes"], "the same subject, hand, marks and camera in both packages")
    func at(_ t: Int) throws -> ControlRow { try #require(table.first { $0.tick == t }) }
    #expect(try at(3906).subject == 153 && at(3906).camera == "ride" && at(3906).board == "fan")
    #expect(try at(3995).phase == "browsing" && at(3995).camera == "eyes")
    #expect(try at(4415).phase == "catchWatched" && at(4415).subject == 153)
    #expect(try at(4444).arrived == 0 && at(4444).flying == 16)
    #expect(try at(4445).arrived == 4 && at(4445).held == 1 && at(4445).flying == 12)
    #expect(try at(4451).arrived == 8 && at(4451).marks.isEmpty)
    #expect(try at(4457).arrived == 12 && at(4457).marks.isEmpty)
    #expect(try at(4462).arrived == 12 && at(4462).marks.isEmpty)
    let marked = try at(4463)
    #expect(marked.arrived == 16 && marked.marks.count == ResidueBook.marksPerSet)
    #expect(marked.marks.contains { $0.hasSuffix("Cheek") } && marked.marks.contains { ["chestLeft", "chestRight", "belly"].contains($0) },
            "the cheek and the shirt: \(marked.marks)")
    #expect(try at(4475).phase == "turningBack")
    #expect(try at(4565).phase == "ride" && at(4565).camera == "ride")
}

// MARK: N12 · reconstruction and redraw

@Test
@MainActor
func aRebuiltOrRedrawnTickMatchesUninterruptedPlayWithNoSecondMarkOrSound() throws {
    let s = session()
    var snapshots: [StadiumSnapshot] = [s.snapshot]
    var cues = 0
    var kept: [Int: StadiumPresenter] = [:]
    var redrawn = 0
    // Before the first mark, at the final arrival and after the return.
    let checkpoints: Set<Int> = [4462, 4463, 4566]
    control(s, through: 4566) { s in
        snapshots.append(s.snapshot)
        cues += StadiumAudio.cues(s.snapshot.ride.events, native: s.snapshot.ride.whaley.events).count
        guard checkpoints.contains(s.tick) else { return }
        kept[s.tick] = s.presenter
        // Redraw the same tick twice: the presentation does not move on, and no mark or cue is added.
        let voiced = s.cuesVoiced
        var again = s.presenter
        again.consume(s.snapshot, parameters: s.parameters, figures: s.game.figures)
        #expect(again == s.presenter, "a tick consumed again at \(s.tick)")
        // During the visit the board shows him; after it, whatever the ride's board shows then.
        let first = boardPicture(s), second = boardPicture(s)
        #expect(first == second && (s.tick > 4565 || first?.parts(.mark).isEmpty == (s.tick < 4463)), "the board drawn twice at \(s.tick)")
        #expect(s.cuesVoiced == voiced && s.presenter.residue.marks(for: 153).count <= ResidueBook.maximumMarksPerFigure)
        redrawn += 1
    }
    #expect(redrawn == 3 && s.cuesVoiced == cues, "each tick's cues voiced once")
    for t in checkpoints.sorted() {
        let live = try #require(kept[t])
        let rebuilt = StadiumPresenter.rebuild(snapshots, through: t, generation: s.playID, seed: s.parameters.seed,
                                               parameters: s.parameters, figures: s.game.figures)
        #expect(rebuilt == live, "rebuilt at \(t)")
        #expect(rebuilt.residue.marks(for: 153).count == (t >= 4463 ? ResidueBook.marksPerSet : 0), "marks at \(t)")
    }
    // A remounted view draws from the rebuilt state alone and shows what uninterrupted play shows.
    var remounted = s.portraitContext
    remounted.presenter = StadiumPresenter.rebuild(snapshots, through: s.tick, generation: s.playID, seed: s.parameters.seed,
                                                   parameters: s.parameters, figures: s.game.figures)
    let shot = RideRig.infieldShot(s.snapshot, context: remounted)
    #expect(shot == RideRig.infieldShot(s.snapshot, context: s.portraitContext))
}

// MARK: N13 · a staged package, suspension, resize and restart; ten resets; ten minutes of wear

@Test
@MainActor
func aStagedPackageWaitsThroughSuspendResizeAndRestartForTheNextGame() async throws {
    let s = session("field")
    // Before play: the first layout is adopted as a fresh session, but that is not the next game a choice waits for.
    let staging = try #require(s.chooseSkin("shapes"))
    await staging.value
    let fresh = s.playID
    s.viewResized(SIMD2(820, 1180))
    s.stop()
    #expect(s.playID == fresh + 1 && s.parameters.picture.width == Fixed(820.0), "the first layout adopted as a fresh session")
    #expect(s.skin?.id == "field" && s.pendingSkin == "shapes")
    // During play: a held input, a suspension, a later resize and a resumed run all keep the current package.
    ticks(s, 150)
    let play = s.playID, picture = s.parameters.picture
    #expect(s.fingerBegan(at: CGPoint(x: 410, y: 700)))
    ticks(s, 3)
    s.releaseEverything()
    s.stop()
    s.releaseEverything()
    s.viewResized(SIMD2(1180, 820))
    #expect(s.parameters.picture == picture && s.playID == play, "a later resize keeps the recorded picture and the game")
    ticks(s, 30)
    let phases = s.recording.inputs.map(\.finger.phase)
    #expect(phases.filter { $0 == .cancelled }.count == 1, "the held input is cancelled once")
    #expect(s.skin?.id == "field" && s.playID == play && s.cast.members.allSatisfy { $0.variant.id.hasPrefix("f-") })
    // The restart: the next game takes the staged package, with its own cast, seating and field.
    s.playAgain()
    s.stop()
    let shapes = try #require(s.skin)
    #expect(shapes.id == "shapes" && s.playID == play + 1 && s.pendingStaging == nil)
    #expect(s.cast == CrowdCast.cast(skin: shapes, seed: s.parameters.seed, stands: s.parameters.stands))
    #expect(s.venue == VenueLayout.build(skin: shapes, cast: s.cast, seed: s.parameters.seed, stands: s.parameters.stands))
    #expect(s.field == FieldCast.cast(skin: shapes, seed: s.parameters.seed, parameters: s.parameters))
    // A choice whose load finishes after the next game began is ignored; that game staged the choice itself.
    let late = try #require(s.chooseSkin("field"))
    s.playAgain()
    s.stop()
    let restarted = s.playID
    await late.value
    #expect(s.skin?.id == "field" && s.playID == restarted && s.pendingStaging == nil, "the late completion is stale")
}

@Test
@MainActor
func tenResetsLeaveNothingOfTheGamesBefore() throws {
    let s = session("field")
    // A full first game: the visit, its delivery and marks, the moments on the phone.
    control(s, through: 4566)
    #expect(!s.presenter.residue.marked.isEmpty && !s.moments.moments.isEmpty && s.cuesVoiced > 0)
    var play = s.playID
    for k in 1...10 {
        s.playAgain()
        s.stop()
        let skin = try #require(s.skin)
        #expect(s.playID == play + 1 && s.presenter.generation == s.playID, "reset \(k)")
        #expect(s.presenter.deliveries.isEmpty && s.presenter.residue.marked.isEmpty && s.presenter.catching.isEmpty)
        #expect(s.presenter.wear == TurfWear.initial(seed: s.parameters.seed), "only the seeded wear of the new field")
        #expect(s.phone == nil && s.moments.moments.isEmpty && s.cuesVoiced == 0 && s.recording.inputs.count == 1 && s.tick == s.snapshot.tick)
        #expect(s.cast == CrowdCast.cast(skin: skin, seed: s.parameters.seed, stands: s.parameters.stands))
        #expect(s.venue == VenueLayout.build(skin: skin, cast: s.cast, seed: s.parameters.seed, stands: s.parameters.stands))
        #expect(s.field == FieldCast.cast(skin: skin, seed: s.parameters.seed, parameters: s.parameters))
        play = s.playID
        ticks(s, 240)
    }
}

@Test
func tenMinutesOnTheRouteSaturateTheWearWithoutGrowingIt() {
    // One lap of the route as the core drives it with no input (the lap ends at tick 3467), then the same lap again for
    // ten minutes of ticks. Events are left out: only the wheels and the wear are exercised.
    let p = StadiumParameters.stadium
    let lap = StadiumRecording(parameters: p, inputs: StadiumScript.repeatInputs(toggles: [:], ticks: 3467)).replay()
    let figures = StadiumGame(parameters: p).figures
    var presenter = StadiumPresenter(generation: 0, seed: p.seed, parameters: p)
    let initial = presenter.wear
    var afterFirstLap = presenter.wear
    var laps = 0
    while laps * lap.count < 36_000 {
        for var snapshot in lap {
            snapshot.tick += laps * lap.count
            snapshot.ride.events = []
            presenter.consume(snapshot, parameters: p, figures: figures)
        }
        laps += 1
        if laps == 1 { afterFirstLap = presenter.wear }
    }
    let wear = presenter.wear
    #expect(laps == 11 && presenter.tick >= 36_000)
    #expect(wear.levels.count <= TurfWear.maximumCells && wear.dropped == 0, "bounded: \(wear.levels.count) cells")
    // The route's cells: those its first lap wore. Repeating the lap adds only a thin edge where the footprints fall
    // differently, and wears the route itself to the backing.
    let route = afterFirstLap.levels.keys.filter { (afterFirstLap.levels[$0] ?? 0) > (initial.levels[$0] ?? 0) }
    let grown = wear.levels.count - afterFirstLap.levels.count
    #expect(!route.isEmpty && grown * 10 <= route.count, "\(grown) cells added after the first lap to \(route.count)")
    let backing = route.filter { TurfWear.stage(wear.levels[$0] ?? 0) == .backing }.count
    #expect(backing * 4 >= route.count * 3, "\(backing) of \(route.count) route cells worn to the backing")
}
