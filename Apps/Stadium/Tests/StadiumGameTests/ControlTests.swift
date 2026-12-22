// Milestone A controls: version 6 recordings of accepted scenarios with pinned replay results.
// Records/Controls/make_controls.py assembles the files; these tests rebuild each one from
// StadiumScript, replay it and compare its events, tally and digest with Fixtures/controls.json.

import Foundation
import Testing
import StadiumCore
import WhaleKartCore
import CrowdCore
@testable import StadiumGame

enum ControlScenarios {
    static let names = ["ride", "hand-right", "hand-wrong", "hand-early", "hand-cancel", "hand-none", "fielding", "pitcher-hold",
                        "interlude-static", "phone-return", "native"]

    static let nativeSession = "control-native"
    static let nativeTap = (x: Fixed(330.0), y: Fixed(200.0))

    /// Parked on the Whaley stretch: plain observations every tenth tick, one contact and coin, a duplicate
    /// batch, a frame from another host, a goal, the bubble's native pop and a stale contact after it.
    static func nativeInputs() -> [StadiumInput] {
        func observation(_ sequence: Int) -> WhaleyObservation {
            WhaleyObservation(ready: true, number: 1, gameTime: Double(sequence) * 0.25, x: Fixed(100.0), y: Fixed(200.0),
                              width: Fixed(32.0), height: Fixed(32.0), layer: LevelSpot(Fixed(-30.0), Fixed(-120.0)))
        }
        func frame(_ sequence: Int, _ events: [WhaleyEvent] = [], session: String = nativeSession) -> JumbotronFrame {
            JumbotronFrame(sessionID: session, sequence: sequence, observation: observation(sequence), events: events)
        }
        let contact = WhaleyEvent.bubbleContact(id: 1, remainingUses: 1, popped: false, bounced: true)
        let pop = WhaleyEvent.bubbleContact(id: 1, remainingUses: 0, popped: true, bounced: true)
        let stale = WhaleyEvent.bubbleContact(id: 1, remainingUses: 2, popped: true, bounced: true)
        let batches: [Int: [WhaleyEvent]] = [121: [contact, .coin], 241: [.goal], 301: [pop], 302: [stale, .coin]]
        var inputs = Array(repeating: StadiumInput.none, count: 360)
        inputs[0] = StadiumInput(repeat: .whaley, parked: true)
        inputs[61] = .began(nativeTap.x, nativeTap.y)
        inputs[62] = .ended(nativeTap.x, nativeTap.y)
        var sequence = 0
        var previous: JumbotronFrame?
        for tick in 0..<inputs.count {
            var frames: [JumbotronFrame] = []
            if tick == 122, let previous { frames.append(previous) }
            if (tick % 10 == 0 && tick > 0) || batches[tick] != nil {
                sequence += 1
                let next = frame(sequence, batches[tick] ?? [])
                previous = next
                frames.append(next)
            }
            if tick == 181 { frames.append(frame(999, [.coin], session: "another-host")) }
            if !frames.isEmpty { inputs[tick].whaleyFrames = frames }
        }
        return inputs
    }

    /// Rebuild each control from the accepted scripts.
    static func scripted(_ name: String) -> StadiumRecording? {
        let p = StadiumParameters.stadium
        switch name {
        case "ride":
            return StadiumScript.recording(kind: .ride, parameters: p)
        case "fielding":
            let q = StadiumScript.balkParameters(p)
            return StadiumRecording(parameters: q, inputs: StadiumScript.pitcherInputs(kind: StadiumScript.balkStory.kind, parameters: q))
        case "pitcher-hold":
            let q = StadiumScript.balkParameters(p)
            return StadiumRecording(parameters: q, inputs: StadiumScript.pitcherInputs(kind: .hold, parameters: q))
        case "interlude-static":
            return StadiumRecording(parameters: StadiumScript.balkParameters(p),
                                    inputs: StadiumScript.repeatInputs(toggles: [0: .interlude], parks: [0: true], ticks: 600))
        case "phone-return":
            return StadiumRecording(parameters: p, inputs: StadiumScript.repeatInputs(toggles: [:], dones: [4415], ticks: 4700))
        case "native":
            return StadiumRecording(parameters: p, inputs: nativeInputs())
        default:
            guard let v = StadiumScript.variants.first(where: { "hand-" + $0.kind.rawValue == name }) else { return nil }
            let q = StadiumScript.parameters(v, p)
            return StadiumRecording(parameters: q, inputs: StadiumScript.inputs(kind: v.kind, parameters: q))
        }
    }

    static func load(_ name: String) throws -> StadiumRecording {
        let url = try #require(Bundle.module.url(forResource: name, withExtension: "json", subdirectory: "Fixtures/Controls"))
        return try JSONDecoder().decode(StadiumRecording.self, from: Data(contentsOf: url))
    }
}

/// Ordered native events are folded into the event digest; the replay digest already covers them once engaged.
struct ControlSummary: Codable, Equatable {
    var ticks: Int
    var events: Int
    var eventDigest: String
    var tally: [Int]
    var digest: String

    init(_ snapshots: [StadiumSnapshot]) {
        var d = ReplayDigest()
        var count = 0
        for s in snapshots {
            for e in s.ride.events {
                count += 1
                d.mix(s.tick)
                for v in StadiumDigest.code(e) { d.mix(v) }
            }
            for e in s.ride.whaley.events {
                count += 1
                d.mix(s.tick)
                d.mix(100)
                for v in e.integers { d.mix(v) }
            }
        }
        let t = snapshots.last?.ride.tally ?? RideTally()
        ticks = snapshots.count
        events = count
        eventDigest = d.hex
        tally = [t.laps, t.alarms, t.served, t.tooSoon, t.wrong, t.heldFire, t.garden, t.bounces, t.onBeat, t.points, t.bestStreak,
                 t.balks, t.balkPoints, t.coins, t.goals]
        digest = StadiumDigest.digest(snapshots).hex
    }

    var json: String {
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.sortedKeys]
        return (try? encoder.encode(self)).map { String(decoding: $0, as: UTF8.self) } ?? "{}"
    }
}

struct ControlPins: Decodable {
    var baseline: String
    var controls: [String: ControlSummary]

    static func load() throws -> ControlPins {
        let url = try #require(Bundle.module.url(forResource: "controls", withExtension: "json", subdirectory: "Fixtures"))
        return try JSONDecoder().decode(ControlPins.self, from: Data(contentsOf: url))
    }
}

@Test
func everyControlIsAVersionSixRecordingOfItsScript() throws {
    for name in ControlScenarios.names {
        let file = try ControlScenarios.load(name)
        let script = try #require(ControlScenarios.scripted(name), "\(name) has a script")
        #expect(file.version == StadiumRecording.currentVersion && file.version == 6, "\(name) is a version 6 recording")
        #expect(file.parameters == script.parameters, "\(name) keeps the scripted parameters")
        #expect(file.inputs.count == script.inputs.count && file.inputs == script.inputs, "\(name) keeps the scripted inputs")
    }
}

@Test
func everyControlReplaysToItsPinnedEventsTallyAndDigest() throws {
    let pins = try ControlPins.load()
    #expect(pins.baseline == "e240de2b5b0bf5b1382dc289675dbba8c4e1c791")
    var unpinned: [String] = []
    for name in ControlScenarios.names {
        let file = try ControlScenarios.load(name)
        var game = file.makeGame()
        let stepped = file.inputs.map { game.step($0) }
        let replayed = file.replay()
        #expect(stepped == replayed, "\(name): stepping and replay agree")
        #expect(game.digest.hex == StadiumDigest.digest(replayed).hex, "\(name): the running digest is the replay's")
        // A JSON round trip of the decoded recording keeps every snapshot.
        let again = try JSONDecoder().decode(StadiumRecording.self, from: JSONEncoder().encode(file))
        #expect(again == file && again.replay() == replayed, "\(name): survives a second JSON round trip")
        let summary = ControlSummary(replayed)
        print("CONTROL-PIN \(name) \(summary.json)")
        if let pinned = pins.controls[name] {
            #expect(summary == pinned, "\(name): \(summary.json) differs from the pinned \(pinned.json)")
        } else {
            unpinned.append("\(name) \(summary.json)")
        }
    }
    #expect(unpinned.isEmpty, "unpinned controls: \(unpinned.joined(separator: "; "))")
}

@Test
func theDefaultRideKeepsTheChapterOneAssertions() throws {
    let snapshots = try ControlScenarios.load("ride").replay()
    let t = try #require(snapshots.last?.ride.tally)
    #expect(snapshots.count == 2400)
    #expect(t.alarms == 3 && t.bounces == 7 && t.onBeat == 4 && t.served == 1 && t.wrong == 1 && t.bestStreak == 3 && t.points == 70)
}

@Test
func otherRecordingVersionsAreRejectedWithoutMigration() throws {
    let url = try #require(Bundle.module.url(forResource: "ride", withExtension: "json", subdirectory: "Fixtures/Controls"))
    let data = try Data(contentsOf: url)
    let object = try #require(try JSONSerialization.jsonObject(with: data) as? [String: Any])
    let versions: [Int?] = [1, 5, 7, nil]
    for version in versions {
        var changed = object
        if let version { changed["version"] = version } else { changed.removeValue(forKey: "version") }
        let bytes = try JSONSerialization.data(withJSONObject: changed)
        #expect(throws: DecodingError.self, "version \(version.map(String.init) ?? "absent") is rejected") {
            _ = try JSONDecoder().decode(StadiumRecording.self, from: bytes)
        }
    }
}

@Test
func theNativeControlConsumesEachObservationOnce() throws {
    let snapshots = try ControlScenarios.load("native").replay()
    let native = snapshots.flatMap { s in s.ride.whaley.events.map { (s.tick, $0) } }
    // The duplicate batch at 122, the other host at 181 and the stale contact at 302 add nothing.
    #expect(native.map(\.0) == [121, 121, 241, 301, 302], "\(native)")
    #expect(native.last?.1 == .coin)
    let t = try #require(snapshots.last?.ride.tally)
    #expect(t.coins == 2 && t.goals == 1)
    #expect(snapshots[301].ride.events.contains(.popped(id: 1)) && !snapshots[302].ride.events.contains(.popped(id: 1)))
    #expect(snapshots.last?.ride.whaley.observation.gameTime == 39 * 0.25, "the last accepted frame is the 39th")
    #expect(snapshots.allSatisfy { $0.ride.incident == nil && $0.ride.interlude.on == nil }, "no fan or phone visit in the stretch")
}
