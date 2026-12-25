// Presentation state derived once per simulation step from the snapshot and its ordered events.
// Consuming the same tick twice changes nothing; rebuilding from the start reproduces the same state.

import Foundation
import CrowdCore
import StadiumGame

struct StadiumPresenter: Equatable, Sendable {
    /// Concurrent deliveries kept at once; finished ones leave first.
    static let maximumDeliveries = 6

    let generation: Int
    let seed: Int64
    private(set) var tick = -1
    private(set) var deliveries: [Delivery] = []
    private(set) var residue = ResidueBook()
    /// Interactive figures in the core's catch pose at the current tick.
    private(set) var catching: Set<Int> = []
    /// Turf wear from the start of the session; Play Again restores the initial surface.
    private(set) var wear: TurfWear
    private(set) var wheels = WheelTrack()

    init(generation: Int, seed: Int64, parameters p: StadiumParameters) {
        self.generation = generation
        self.seed = seed
        wear = TurfWear.initial(seed: seed)
    }

    mutating func consume(_ s: StadiumSnapshot, parameters p: StadiumParameters, figures: [Figure]) {
        guard s.tick > tick else { return }
        wheels.step(s, parameters: p, wear: &wear)
        for (ordinal, event) in s.ride.events.enumerated() {
            if let d = Delivery.make(event: event, ordinal: ordinal, snapshot: s, generation: generation, seed: seed, parameters: p,
                                     figures: figures) {
                deliveries.append(d)
            }
        }
        tick = s.tick
        var held: Set<Int> = []
        for (i, state) in s.crowd.states.enumerated() where state == .catching { held.insert(i) }
        catching = held
        for d in deliveries where d.marksRecipient && d.age(at: tick) >= DeliveryTiming.markAge { residue.commit(d, seed: seed) }
        let finished = Set(deliveries.filter { isFinished($0) }.map(\.id))
        deliveries.removeAll { finished.contains($0.id) }
        if deliveries.count > Self.maximumDeliveries { deliveries.removeFirst(deliveries.count - Self.maximumDeliveries) }
    }

    /// The newest arrived delivery to a person in the catch pose owns the receiving hand.
    func holdsGrip(_ d: Delivery) -> Bool {
        guard let r = d.recipient, d.hotDogs, catching.contains(r), d.age(at: tick) >= DeliveryTiming.travel else { return false }
        var newest: DeliveryID?
        for other in deliveries where other.recipient == r && other.hotDogs && other.age(at: tick) >= DeliveryTiming.travel {
            if newest == nil || newest! < other.id { newest = other.id }
        }
        return newest == d.id
    }

    func isFinished(_ d: Delivery) -> Bool { d.age(at: tick) >= d.lifetime && !holdsGrip(d) }

    func pieces(_ d: Delivery) -> [PieceView] {
        d.pieces(at: tick, holdsGrip: holdsGrip(d))
    }

    /// Pieces resting on or held by one person now.
    func resting(on figure: Int) -> [PieceView] {
        deliveries.filter { $0.recipient == figure }.flatMap { pieces($0) }.filter { $0.state.isOnRecipient }
    }

    /// Fold every snapshot up to a tick; rewinding is a rebuild that omits later ticks.
    static func rebuild(_ snapshots: [StadiumSnapshot], through last: Int, generation: Int, seed: Int64, parameters p: StadiumParameters,
                        figures: [Figure]) -> StadiumPresenter {
        var presenter = StadiumPresenter(generation: generation, seed: seed, parameters: p)
        for s in snapshots where s.tick <= last { presenter.consume(s, parameters: p, figures: figures) }
        return presenter
    }
}
