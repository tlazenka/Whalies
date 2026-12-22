// One visual sequence per actual delivery event: four waves of four hot dogs, read from the `fired`
// event's recipient and never from the request it may or may not answer.

import Foundation
import CrowdCore
import StadiumGame

/// Session generation, simulation tick and position in that tick's event list.
struct DeliveryID: Hashable, Comparable, Sendable, CustomStringConvertible {
    var generation: Int
    var tick: Int
    var ordinal: Int

    static func < (a: DeliveryID, b: DeliveryID) -> Bool {
        (a.generation, a.tick, a.ordinal) < (b.generation, b.tick, b.ordinal)
    }

    var description: String { "\(generation)/\(tick)/\(ordinal)" }
}

/// A delivery's wave and position, numbered independently within it.
struct PieceID: Hashable, Sendable {
    var delivery: DeliveryID
    var wave: Int
    var position: Int
    var index: Int { wave * DeliveryTiming.perWave + position }
}

enum DeliveryTiming {
    static let waves = 4
    static let perWave = 4
    static let pieces = waves * perWave
    static let waveDelay = 6
    static let travel = 30
    /// The last wave arrives here; the mark set is committed on the same tick.
    static let markAge = (waves - 1) * waveDelay + travel
    /// Loose pieces have fallen away and cleared by this age.
    static let cleanupAge = 72
    static let singleTravel = 20

    static func start(wave: Int) -> Int { wave * waveDelay }
    static func arrival(wave: Int) -> Int { start(wave: wave) + travel }

    /// Pieces resting on the recipient, including the one in the grip, at a given age.
    static func accumulated(age: Int) -> Int {
        guard age <= markAge else { return 0 }
        return (0..<waves).filter { arrival(wave: $0) <= age }.count * perWave
    }
}

struct Delivery: Equatable, Sendable {
    var id: DeliveryID
    var item: Item
    /// The figure the item actually reached, or nil for a miss.
    var recipient: Int?
    /// 0 for the head and 1 for the torso, as the event reports it.
    var part: Int
    /// The incident's figure when the item was fired, if a request was live.
    var requester: Int?
    /// Fired by the phone interlude's departure rather than a player decision.
    var departure: Bool
    /// The delivery mount at the event tick, in scene coordinates.
    var from: SIMD3<Float>
    /// Where a miss travels out of view, in scene coordinates.
    var away: SIMD3<Float>
    /// Which of the first wave's pieces goes to the receiving hand.
    var gripPosition: Int

    var hotDogs: Bool { item == .hotDog }
    var marksRecipient: Bool { item == .hotDog && recipient != nil }

    func age(at tick: Int) -> Int { tick - id.tick }

    /// The last tick on which any piece of this delivery can be visible, before grip ownership.
    var lifetime: Int {
        if !hotDogs { return DeliveryTiming.singleTravel }
        return recipient == nil ? DeliveryTiming.markAge : DeliveryTiming.cleanupAge
    }
}

enum PieceState: Equatable, Sendable {
    /// Not launched yet.
    case waiting
    /// Along the path, 0 at launch; the last sample before arrival is 29/30.
    case travelling(Float)
    /// Resting at a recipient-relative slot.
    case attached(slot: Int)
    /// In the receiving hand.
    case held
    /// Falling away from its slot after the full accumulation was shown.
    case falling(slot: Int, progress: Float)
    case cleared

    var isOnRecipient: Bool {
        switch self {
        case .attached, .held: true
        default: false
        }
    }
}

struct PieceView: Equatable, Sendable {
    var id: PieceID
    var state: PieceState
}

extension Delivery {
    /// Every piece at a simulation tick; a pure function of the delivery, the tick and grip ownership.
    /// The grip piece goes to the hand while this delivery owns the grip. When it loses the hand, to a newer delivery
    /// or because the catch pose ended, it returns to its own loose group while that group is still settling and
    /// retires with it otherwise (chapter 27): it is never cleared early and never counted twice.
    func pieces(at tick: Int, holdsGrip: Bool) -> [PieceView] {
        let age = self.age(at: tick)
        if !hotDogs {
            let state: PieceState = age < 0 ? .waiting : (age < DeliveryTiming.singleTravel
                ? .travelling(Float(age) / Float(DeliveryTiming.singleTravel)) : .cleared)
            return [PieceView(id: PieceID(delivery: id, wave: 0, position: 0), state: state)]
        }
        var out: [PieceView] = []
        out.reserveCapacity(DeliveryTiming.pieces)
        for wave in 0..<DeliveryTiming.waves {
            let start = DeliveryTiming.start(wave: wave), arrival = DeliveryTiming.arrival(wave: wave)
            for position in 0..<DeliveryTiming.perWave {
                let pid = PieceID(delivery: id, wave: wave, position: position)
                let state: PieceState
                if age < start {
                    state = .waiting
                } else if age < arrival {
                    state = .travelling(Float(age - start) / Float(DeliveryTiming.travel))
                } else if recipient == nil {
                    state = .cleared
                } else if wave == 0 && position == gripPosition && holdsGrip {
                    state = .held
                } else if age <= DeliveryTiming.markAge {
                    state = .attached(slot: pid.index)
                } else if age < DeliveryTiming.cleanupAge {
                    let fall = Float(age - DeliveryTiming.markAge) / Float(DeliveryTiming.cleanupAge - DeliveryTiming.markAge)
                    state = .falling(slot: pid.index, progress: fall)
                } else {
                    state = .cleared
                }
                out.append(PieceView(id: pid, state: state))
            }
        }
        return out
    }

    /// Never more than sixteen visual pieces for one logical hot dog.
    static func make(event: RideEvent, ordinal: Int, snapshot s: StadiumSnapshot, generation: Int, seed: Int64,
                     parameters p: StadiumParameters, figures: [Figure]) -> Delivery? {
        guard case .fired(let item, let figure, let part, _) = event else { return nil }
        let recipient = figures.indices.contains(figure) ? figure : nil
        let flight = RideRig.itemFlight(s, parameters: p, figures: figures, figure: recipient ?? -1, part: part)
        let live = s.ride.incident.flatMap { $0.shot == s.tick || $0.isLive ? $0 : nil }
        let departure = s.ride.interlude.on?.shot == s.tick
        let grip = Variation.pick(DeliveryTiming.perWave, seed: seed, role: SkinRole.propHotDog.rawValue,
                                  index: s.tick &* 8 &+ ordinal, channel: "grip")
        return Delivery(id: DeliveryID(generation: generation, tick: s.tick, ordinal: ordinal), item: item, recipient: recipient,
                        part: recipient == nil ? -1 : part, requester: departure ? nil : live?.figure, departure: departure,
                        from: flight.from, away: flight.to, gripPosition: grip)
    }
}
