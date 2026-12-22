import Foundation
#if canImport(simd)
import simd
#endif
import StadiumGame

/// The last delivery's flight, kept for the mascot's gaze. Pieces, waves and residue are drawn from
/// StadiumPresenter's deliveries; this only preserves the gaze's flight-end boundary.
enum CannonArtwork {
    typealias Flight = (tick: Int, from: SIMD3<Float>, to: SIMD3<Float>, item: Item)

    static let rankCount = DeliveryTiming.waves
    static let dogsPerRank = DeliveryTiming.perWave
    static let projectileCount = DeliveryTiming.pieces
    static let flightTicks = DeliveryTiming.travel
    static let rankDelay = DeliveryTiming.waveDelay
    static let durationTicks = flightTicks + (rankCount - 1) * rankDelay

    private static func finite(_ p: SIMD3<Float>) -> Bool {
        p.x.isFinite && p.y.isFinite && p.z.isFinite
    }

    // Keep the mascot's target hold until the final arrival of the last wave.
    static func activeAge(for flight: Flight, at tick: Int) -> Int? {
        let (age, overflow) = tick.subtractingReportingOverflow(flight.tick)
        guard !overflow, age >= 0, age < (flight.item == .hotDog ? durationTicks : DeliveryTiming.singleTravel),
              finite(flight.from), finite(flight.to) else { return nil }
        let distance = simd_length(flight.to - flight.from)
        return distance.isFinite && distance > 0.001 ? age : nil
    }
}
