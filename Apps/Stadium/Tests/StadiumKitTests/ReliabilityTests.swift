// Milestone E: packaging and reliability (chapter 12, E01–E06). E02's defective packages are in SkinTests;
// device budgets (E04) and the archived build (E06) are measured on hardware and in the integration script.

import Foundation
import Testing
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame
@testable import StadiumKit

@MainActor
private func session(_ skin: String) -> StadiumSession {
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
private func press(_ s: StadiumSession, _ f: FingerInput) {
    let at = CGPoint(x: f.x.double, y: f.y.double)
    switch f.phase {
    case .began: s.fingerBegan(at: at)
    case .moved: s.fingerMoved(to: at)
    case .ended: s.fingerEnded(at: at)
    case .cancelled: s.fingerCancelled()
    case .none: break
    }
}

/// What a control run leaves behind that the packages must not change.
private struct Outcome: Equatable {
    var digest: String
    var inputs: [StadiumInput]
    var tally: RideTally
    var events: [String]
    var tick: Int
}

@MainActor
private func ride(_ skin: String, _ kind: StadiumScript.Kind, ticks n: Int) -> Outcome {
    let s = session(skin)
    var hand = StadiumScript.Hand(kind)
    var events: [String] = []
    for _ in 0..<n {
        press(s, hand.input(s.game, at: s.game.tick).finger)
        s.advance()
        events += s.snapshot.ride.events.map { "\(s.tick) \($0)" }
    }
    return Outcome(digest: s.game.digest.hex, inputs: s.recording.inputs, tally: s.snapshot.ride.tally, events: events, tick: s.tick)
}

@MainActor
private func pitch(_ skin: String, _ kind: StadiumScript.PitcherKind, ticks n: Int) -> Outcome {
    let s = session(skin)
    var hand = StadiumScript.PitcherHand(kind)
    var events: [String] = []
    for _ in 0..<n {
        press(s, hand.input(s.game, at: s.game.tick).finger)
        s.advance()
        events += s.snapshot.ride.events.map { "\(s.tick) \($0)" }
    }
    return Outcome(digest: s.game.digest.hex, inputs: s.recording.inputs, tally: s.snapshot.ride.tally, events: events, tick: s.tick)
}

// MARK: E01 · the same controls with Field and with Shapes

@Test
@MainActor
func theSameControlsPlayIdenticallyWithEitherPackage() {
    // Session-level runs of the control hands: the package reaches presentation only, never the game.
    for kind in [StadiumScript.Kind.ride, .right] {
        let field = ride("field", kind, ticks: 2400)
        let shapes = ride("shapes", kind, ticks: 2400)
        #expect(field == shapes, "\(kind): events, inputs, tally and digest")
        #expect(!field.events.isEmpty && field.tick == 2400)
    }
    let hold = pitch("field", .hold, ticks: 3700)
    #expect(hold == pitch("shapes", .hold, ticks: 3700), "the pitcher hold control")
    #expect(hold.events.contains { $0.contains("captured") || $0.contains("thrown") || $0.contains("fielded") }, "the play reached the pitcher")
    // The recording never names a package: a Shapes run replays to the Field run's digest.
    let shapes = ride("shapes", .right, ticks: 1200)
    let replayed = StadiumRecording(parameters: .stadium, inputs: shapes.inputs).replay()
    #expect(StadiumDigest.digest(replayed).hex == shapes.digest)
}

// MARK: E03 · suspension, restarts and late loads

/// A package source whose first background read of one package waits until it is opened, so that load can
/// finish after a reset or a newer choice. Reads on the main actor (a new game staging synchronously) never wait.
private final class SlowSource: @unchecked Sendable {
    private let lock = NSLock()
    private let gate = DispatchSemaphore(value: 0)
    private let slow: String
    private var held = false

    init(slow: String) { self.slow = slow }

    func open() { gate.signal() }

    func read(_ id: String) -> SkinFileSource? {
        lock.lock()
        let wait = id == slow && !held && !Thread.isMainThread
        if wait { held = true }
        lock.unlock()
        // Bounded, so a scheduling surprise fails the test instead of hanging it.
        if wait { _ = gate.wait(timeout: .now() + 10) }
        return SkinLibrary.source(id)
    }
}

@Test
@MainActor
func aLateLoadNeverReplacesTheCurrentPackageOrScene() async throws {
    // A choice staged in the background, then a new game, then the old load finishing.
    let s = session("field")
    let slow = SlowSource(slow: "shapes")
    s.skinSource = { slow.read($0) }
    let late = try #require(s.chooseSkin("shapes"))
    s.playAgain()
    s.stop()
    let play = s.playID
    #expect(s.skin?.id == "shapes" && s.pendingStaging == nil, "the new game staged its choice itself")
    slow.open()
    await late.value
    #expect(s.skin?.id == "shapes" && s.playID == play && s.pendingStaging == nil, "the late completion is discarded")

    // Two quick choices: the first finishes last and is discarded; the second waits for the next game.
    let t = session("field")
    let slower = SlowSource(slow: "shapes")
    t.skinSource = { slower.read($0) }
    let first = try #require(t.chooseSkin("shapes"))
    let second = try #require(t.chooseSkin("field"))
    await second.value
    #expect(t.pendingStaging?.requested == "field" && t.pendingStaging?.skin?.id == "field")
    slower.open()
    await first.value
    #expect(t.pendingStaging?.requested == "field", "the older choice cannot overwrite the newer one")
    #expect(t.skin?.id == "field", "and nothing replaces the active package mid-session")
}

@Test
@MainActor
func aStagedChoiceIsUsedByTheNextGameOnly() async throws {
    let s = session("field")
    let staging = try #require(s.chooseSkin("shapes"))
    await staging.value
    let ready = try #require(s.pendingStaging)
    #expect(ready.requested == "shapes" && ready.skin?.id == "shapes" && !ready.fellBack)
    ticks(s, 30)
    #expect(s.skin?.id == "field", "a menu choice made during play is pending")
    s.playAgain()
    s.stop()
    #expect(s.skin == ready.skin && s.pendingStaging == nil)
}

@Test
@MainActor
func suspendingDuringAHeldInputCancelsItOnceAndRestartsLeaveNothingBehind() {
    let s = session("field")
    ticks(s, 20)
    #expect(s.fingerBegan(at: CGPoint(x: 150, y: 600)))
    ticks(s, 3)
    // Backgrounding: cancel held input and stop ticking; a second release adds nothing.
    s.releaseEverything()
    s.stop()
    s.releaseEverything()
    ticks(s, 2)
    let phases = s.recording.inputs.map(\.finger.phase)
    #expect(phases.filter { $0 == .cancelled }.count == 1 && phases.last == TouchPhase.none)
    #expect(phases.filter { $0 == .began }.count == 1)
    // Repeated restarts: each new play clears deliveries, residue, wear and wheels, and the input history.
    var hand = StadiumScript.Hand(.right)
    for _ in 0..<1400 {
        press(s, hand.input(s.game, at: s.game.tick).finger)
        s.advance()
    }
    let before = s.playID
    for k in 1...4 {
        s.playAgain()
        s.stop()
        #expect(s.playID == before + k && s.presenter.generation == s.playID)
        #expect(s.presenter.deliveries.isEmpty && s.presenter.residue.marked.isEmpty)
        #expect(s.recording.inputs.count == 1 && s.tick == s.snapshot.tick)
    }
    #expect(s.presenter.wear == TurfWear.initial(seed: s.parameters.seed), "only the seeded wear of the new field")
}

// MARK: E05 · package inventory

@Test
func everyBundledFileIsInItsPackagesCatalogAndNothingElseShips() throws {
    let root = try #require(SkinLibrary.root)
    let entries = try FileManager.default.contentsOfDirectory(atPath: root.path).filter { !$0.hasPrefix(".") }
    #expect(Set(entries) == Set(SkinLibrary.ids), "only the approved packages are bundled")
    for id in SkinLibrary.ids {
        let package = root.appendingPathComponent(id)
        let enumerator = try #require(FileManager.default.enumerator(atPath: package.path))
        var shipped: Set<String> = []
        while let path = enumerator.nextObject() as? String {
            var isDirectory: ObjCBool = false
            _ = FileManager.default.fileExists(atPath: package.appendingPathComponent(path).path, isDirectory: &isDirectory)
            if !isDirectory.boolValue { shipped.insert(path) }
        }
        let copy = try PackageCopy(id)
        #expect(shipped == Set(copy.files.keys), "\(id): every file is the manifest, its catalog or a catalogued resource")
        #expect(shipped.allSatisfy { $0.hasSuffix(".json") }, "\(id): data only, no scripts or binaries")
    }
}
