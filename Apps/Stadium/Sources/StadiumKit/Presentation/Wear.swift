// Surface wear (chapter 06). The accepted grey road becomes a strip of wear-eligible turf; each tick the
// grounded wheel contacts of the accepted cart pose stamp footprints spaced by travelled distance, clipped
// to turf. Wear lives in a bounded grid in field coordinates and changes nothing in the game.

import Foundation
import StadiumCore
import WhaleKartCore
import StadiumGame

/// What lies under a point of the field, in stadium coordinates (x, z in metres).
enum Ground: Equatable, Sendable {
    case turf, dirt, base, marking, outside

    static let fieldCentre = SIMD2<Double>(KartParameters.fieldCentre.x.double, KartParameters.fieldCentre.z.double)
    /// The accepted driving corridor: its centre line and the painted rail edges at the road's half width.
    static let routeRadius = StadiumParameters.stadium.ride.ringRadius.double
    static let routeHalf = KartParameters.stadium.roadHalf.double
    static let railHalfWidth = 0.08
    static let fieldEdge = 66.0

    static func at(x: Double, z: Double) -> Ground {
        let dx = x - fieldCentre.x, dz = z - fieldCentre.y
        let r = (dx * dx + dz * dz).squareRoot()
        guard r < fieldEdge else { return .outside }
        // The route's rail edges and the foul lines are markings and stay clean.
        if abs(abs(r - routeRadius) - routeHalf) < railHalfWidth { return .marking }
        if z >= 0 && abs(abs(x) - z) / 2.0.squareRoot() < 0.06 { return .marking }
        // Plate, bases and the mound sit on dirt; the infield grass inside the diamond is turf.
        for (bx, bz) in [(0.0, 0.0), (19.4, 19.4), (0.0, 38.8), (-19.4, 19.4)] where abs(x - bx) < 0.35 && abs(z - bz) < 0.35 { return .base }
        let mx = x - SceneMapping.mound.x, mz = z - SceneMapping.mound.z
        if mx * mx + mz * mz < 2.7 * 2.7 { return .dirt }
        let diamond = abs(x) + abs(z - 19.4)
        if diamond <= 15 * 2.0.squareRoot() && diamond > 9 * 2.0.squareRoot() { return .dirt }
        return .turf
    }
}

struct WearCell: Hashable, Comparable, Sendable {
    var x: Int32
    var z: Int32

    static func < (a: WearCell, b: WearCell) -> Bool { (a.x, a.z) < (b.x, b.z) }
}

struct TurfWear: Equatable, Sendable {
    static let cell = 0.2
    static let tile = 40
    static let maximumCells = 60_000
    static let sampleSpacing = 0.1
    static let footprint = 0.14
    static let perStamp: UInt8 = 18
    /// A contact that jumps farther than this in one tick was relocated, not driven.
    static let relocation = 2.5

    enum Stage: Equatable, Sendable { case scuff, worn, backing }

    /// Scuffs darken the turf, worn patches take the package's wear colour, and the backing shows through last.
    static func paint(_ stage: Stage, worn: Paint) -> Paint {
        switch stage {
        case .scuff: Paint(0.2, 0.42, 0.18)
        case .worn: worn
        case .backing: Paint(0.16, 0.15, 0.14)
        }
    }

    static func stage(_ level: UInt8) -> Stage? {
        switch level {
        case 0: nil
        case 1...80: .scuff
        case 81...180: .worn
        default: .backing
        }
    }

    private(set) var levels: [WearCell: UInt8] = [:]
    /// A counter per tile of cells, raised whenever a cell in it changes, so a view redraws only what changed.
    private(set) var versions: [WearCell: Int] = [:]
    /// Footprints that fell outside the bounded grid once it was full.
    private(set) var dropped = 0

    static func cellAt(x: Double, z: Double) -> WearCell { WearCell(x: Int32((x / cell).rounded(.down)), z: Int32((z / cell).rounded(.down))) }

    static func tile(of c: WearCell) -> WearCell {
        WearCell(x: Int32((Double(c.x) / Double(tile)).rounded(.down)), z: Int32((Double(c.z) / Double(tile)).rounded(.down)))
    }

    static func centre(_ c: WearCell) -> (x: Double, z: Double) { ((Double(c.x) + 0.5) * cell, (Double(c.z) + 0.5) * cell) }

    func level(x: Double, z: Double) -> UInt8 { levels[Self.cellAt(x: x, z: z)] ?? 0 }

    mutating func add(_ c: WearCell, _ amount: UInt8) {
        let (x, z) = Self.centre(c)
        guard Ground.at(x: x, z: z) == .turf else { return }
        let old = levels[c] ?? 0
        guard old < 255 else { return }
        if old == 0 && levels.count >= Self.maximumCells {
            dropped += 1
            return
        }
        levels[c] = UInt8(min(255, Int(old) + Int(amount)))
        versions[Self.tile(of: c), default: 0] += 1
    }

    /// One footprint: every turf cell whose centre lies within the contact patch.
    mutating func stamp(x: Double, z: Double, radius: Double = footprint, amount: UInt8 = perStamp) {
        let lo = Self.cellAt(x: x - radius, z: z - radius), hi = Self.cellAt(x: x + radius, z: z + radius)
        for ix in lo.x...hi.x {
            for iz in lo.z...hi.z {
                let c = WearCell(x: ix, z: iz)
                let (cx, cz) = Self.centre(c)
                guard (cx - x) * (cx - x) + (cz - z) * (cz - z) <= radius * radius else { continue }
                add(c, amount)
            }
        }
    }

    /// The reproducible starting surface: older patches along the route, a few already worn to the backing.
    static func initial(seed: Int64) -> TurfWear {
        var wear = TurfWear()
        let role = SkinRole.effectWear.rawValue
        for n in 0..<28 {
            let angle = 2 * Double.pi * Variation.unit(seed: seed, role: role, index: n, channel: "arc")
            let across = (Variation.unit(seed: seed, role: role, index: n, channel: "across") * 2 - 1) * (Ground.routeHalf - 0.8)
            let radius = 0.35 + 0.9 * Variation.unit(seed: seed, role: role, index: n, channel: "size")
            let deep = Variation.pick(4, seed: seed, role: role, index: n, channel: "depth")
            let r = Ground.routeRadius + across
            let x = Ground.fieldCentre.x + r * sin(angle), z = Ground.fieldCentre.y + r * cos(angle)
            wear.stamp(x: x, z: z, radius: radius, amount: deep == 0 ? 220 : UInt8(30 + 40 * deep))
        }
        return wear
    }
}

/// Wheel contacts and rolling for the four wheels of the accepted cart pose.
struct WheelTrack: Equatable, Sendable {
    /// Last sampled contact per wheel on a continuous ground path, in stadium x and z.
    private(set) var last: [SIMD2<Double>?] = [nil, nil, nil, nil]
    /// Distance travelled since the last footprint, per wheel.
    private(set) var pending: [Double] = [0, 0, 0, 0]
    /// Wheel roll in radians, from signed travel along the cart's heading.
    private(set) var roll: [Float] = [0, 0, 0, 0]
    private(set) var previous: [SIMD2<Double>?] = [nil, nil, nil, nil]

    static func contact(_ car: Car, wheel: Wheel, cart h: BullpenCartParameters) -> SIMD2<Double> {
        let rear = wheel == .rearLeft || wheel == .rearRight
        let p = kartPoint(car, right: wheel.isLeft ? -h.wheelSide : h.wheelSide, forward: rear ? -h.wheelBack : h.wheelFront, up: .zero)
        return SIMD2<Double>(p.x.double, p.z.double)
    }

    /// Advance one simulation step. A wheel in the air has no contact and breaks its path; so does a jump.
    mutating func step(_ s: StadiumSnapshot, parameters p: StadiumParameters, wear: inout TurfWear) {
        let h = p.ride.bullpenCart
        let forward = Trig.forward(s.car.heading)
        let heading = SIMD2<Double>(forward.x.double, forward.z.double)
        let radius = max(0.05, h.wheelRadius.double)
        for wheel in Wheel.allCases {
            let k = wheel.rawValue
            let point = Self.contact(s.car, wheel: wheel, cart: h)
            if let before = previous[k] {
                let moved = point - before
                let distance = (moved * moved).sum().squareRoot()
                if distance < WheelTrack.relocation {
                    let signed = (moved * heading).sum()
                    roll[k] -= Float(signed / radius)
                    roll[k] = roll[k].truncatingRemainder(dividingBy: 2 * .pi)
                }
            }
            previous[k] = point
            let grounded = k < s.ride.hops.count ? s.ride.hops[k] <= 0 : true
            guard grounded, let from = last[k] else {
                last[k] = grounded ? point : nil
                pending[k] = 0
                continue
            }
            let delta = point - from
            let distance = (delta * delta).sum().squareRoot()
            if distance >= WheelTrack.relocation {
                last[k] = point
                pending[k] = 0
                continue
            }
            // Footprints fall every sample spacing along the path, whatever the step length.
            var travelled = pending[k] + distance
            var along = TurfWear.sampleSpacing - pending[k]
            while travelled >= TurfWear.sampleSpacing && distance > 0 {
                let t = along / distance
                let at = from + delta * t
                wear.stamp(x: at.x, z: at.y)
                travelled -= TurfWear.sampleSpacing
                along += TurfWear.sampleSpacing
            }
            pending[k] = travelled
            last[k] = point
        }
    }

    static let relocation = TurfWear.relocation
}
