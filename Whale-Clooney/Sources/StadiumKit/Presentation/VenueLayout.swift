// Family seating (chapter 06): every interactive figure keeps its seat and index; decorative neighbours
// fill in beside them in groups of two to five people, built once per session from the recorded seed
// and a dedicated presentation channel. Aisles and accessible bays are reserved before anyone is seated.

import Foundation
import StadiumCore
import CrowdCore
import StadiumGame

/// A decorative neighbour's stable key, in its own namespace: the group and its place in the group.
struct CompanionID: Hashable, Comparable, Sendable {
    var group: Int
    var position: Int

    static func < (a: CompanionID, b: CompanionID) -> Bool { (a.group, a.position) < (b.group, b.position) }
}

struct Companion: Equatable, Sendable {
    var id: CompanionID
    var role: SkinRole
    var variant: PersonVariant
    /// A stand-in at the neighbour's own seat for the shared seated fit. It is never given to the game.
    var seat: Figure
    /// Distance along the row from the group's interactive member, metres; positive is the member's right.
    var offset: Float
    /// A small turn toward the member, radians; positive turns left.
    var yaw: Float
    /// Where the neighbour looks at rest, in face space. A side-by-side repeat of the artwork beside it looks toward the
    /// member (chapter 24); everyone else looks ahead.
    var gaze: SIMD2<Float> = .zero
}

/// The requested mixes of people (chapter 06).
enum FamilyConfiguration: String, CaseIterable, Sendable {
    case adultAndChild, siblingsWithCarer, adults, multigenerational, largeFamily

    /// The companions' roles for a member of a given role, or nil when the mix cannot include that member.
    func companions(for member: SkinRole, variety: Int) -> [SkinRole]? {
        switch (self, member) {
        case (.adultAndChild, .spectatorChild): [.spectatorAdult]
        case (.adultAndChild, .spectatorAdult): [.spectatorChild]
        case (.siblingsWithCarer, .spectatorChild): [variety % 2 == 0 ? .spectatorChild : .spectatorTeen, .spectatorAdult]
        case (.siblingsWithCarer, .spectatorTeen): [.spectatorChild, variety % 2 == 0 ? .spectatorAdult : .spectatorOlderAdult]
        case (.adults, .spectatorAdult): variety % 2 == 0 ? [.spectatorAdult] : [.spectatorAdult, .spectatorOlderAdult]
        case (.adults, .spectatorOlderAdult): variety % 2 == 0 ? [.spectatorOlderAdult] : [.spectatorAdult, .spectatorAdult]
        case (.multigenerational, .spectatorChild): [.spectatorAdult, .spectatorOlderAdult]
        case (.multigenerational, .spectatorTeen): [.spectatorAdult, .spectatorOlderAdult]
        case (.multigenerational, .spectatorAdult): variety % 2 == 0 ? [.spectatorOlderAdult, .spectatorChild]
            : [.spectatorOlderAdult, .spectatorChild, .spectatorChild]
        case (.multigenerational, .spectatorOlderAdult): [.spectatorAdult, .spectatorChild]
        case (.largeFamily, .spectatorChild): [.spectatorChild, .spectatorTeen, .spectatorAdult, .spectatorAdult]
        case (.largeFamily, .spectatorTeen): [.spectatorChild, .spectatorChild, .spectatorAdult, .spectatorAdult]
        case (.largeFamily, .spectatorAdult): [.spectatorAdult, .spectatorTeen, .spectatorChild, .spectatorChild]
        default: nil
        }
    }
}

struct SeatingGroup: Equatable, Sendable {
    var member: Int
    var configuration: FamilyConfiguration
    var twoSided: Bool
    var companions: [Companion]
    /// Companions the plan wanted but a reserved space or the next group's gap ruled out.
    var skipped: Int

    var size: Int { companions.count + 1 }
}

/// A reserved stretch of a row, as arc positions in metres from the row's seat 0.
struct Reservation: Equatable, Sendable {
    enum Kind: String, Sendable { case aisle, bay }
    var kind: Kind
    var row: Int
    var from: Float
    var to: Float
}

struct VenueReport: Equatable, Sendable, CustomStringConvertible {
    var interactive: Int
    var companions: Int
    var groupsBySize: [Int: Int]
    var configurations: [FamilyConfiguration: Int]
    var oneSided: Int
    var twoSided: Int
    var aisles: Int
    var bays: Int
    var skipped: Int

    var description: String {
        let sizes = groupsBySize.keys.sorted().map { "\($0): \(groupsBySize[$0] ?? 0)" }.joined(separator: ", ")
        let mixes = FamilyConfiguration.allCases.map { "\($0.rawValue) \(configurations[$0] ?? 0)" }.joined(separator: ", ")
        return "occupied \(interactive + companions) (\(interactive) interactive, \(companions) neighbours); groups by size {\(sizes)}; "
            + "\(mixes); \(oneSided) one-sided, \(twoSided) two-sided; reserved \(aisles) aisles and \(bays) bays; skipped \(skipped)"
    }
}

struct VenueLayout: Equatable, Sendable {
    static let seatPitch: Float = 0.62
    /// Clear space kept at the end of each group, so groups never run together.
    static let groupGap: Float = 0.9
    static let aisleHalfWidth: Float = 0.8
    static let bayClear: Float = 1.6
    /// An aisle follows every eighth interactive seat in each row.
    static let aisleEvery = 8

    var groups: [SeatingGroup]
    var reservations: [Reservation]

    var companions: [Companion] { groups.flatMap(\.companions) }

    var report: VenueReport {
        var sizes: [Int: Int] = [:], mixes: [FamilyConfiguration: Int] = [:]
        for g in groups {
            sizes[g.size, default: 0] += 1
            mixes[g.configuration, default: 0] += 1
        }
        return VenueReport(interactive: groups.count, companions: companions.count, groupsBySize: sizes, configurations: mixes,
                           oneSided: groups.filter { !$0.twoSided }.count, twoSided: groups.filter(\.twoSided).count,
                           aisles: reservations.filter { $0.kind == .aisle }.count, bays: reservations.filter { $0.kind == .bay }.count,
                           skipped: groups.map(\.skipped).reduce(0, +))
    }

    static func pitch(_ stands: StandsParameters, row: Int) -> Float {
        Float(2 * Double.pi * stands.rows[row].radius.double / Double(stands.seats))
    }

    /// A stand-in figure at an arc position of a row: the same base, head and torso heights as the seats.
    static func seat(_ stands: StandsParameters, row: Int, arc: Float) -> Figure {
        let r = stands.rows[row]
        let turns: Double = stands.start.double - Double(arc) / (2 * Double.pi * r.radius.double)
        let a: Double = turns * 2 * Double.pi
        let x: Double = stands.centre.x.double + r.radius.double * sin(a)
        let z: Double = stands.centre.z.double + r.radius.double * cos(a)
        return Figure(x: Fixed(x), base: r.base, z: Fixed(z), headY: r.base + stands.headHeight, torsoY: r.base + stands.torsoHeight,
                      headR: stands.headR, torsoR: stands.torsoR)
    }

    /// Whether a member's right runs toward increasing arc positions along the row.
    static func rightward(_ stands: StandsParameters) -> Float {
        let a = seat(stands, row: 0, arc: 0), b = seat(stands, row: 0, arc: 1)
        let forward: SIMD3<Float> = RideRig.facing(a)
        let right: SIMD3<Float> = FigureRig.cross(forward, SIMD3<Float>(0, 1, 0))
        let along: SIMD3<Float> = SceneMapping.scene(b.head) - SceneMapping.scene(a.head)
        return FigureRig.dot(along, right) >= 0 ? 1 : -1
    }

    static func reservations(_ stands: StandsParameters, accessible: [Int]) -> [Reservation] {
        var out: [Reservation] = []
        let rightward = rightward(stands)
        for row in stands.rows.indices {
            let pitch = pitch(stands, row: row)
            for k in stride(from: aisleEvery / 2 - 1, to: stands.seats, by: aisleEvery) {
                let mid: Float = (Float(k) + 0.5) * pitch
                out.append(Reservation(kind: .aisle, row: row, from: mid - aisleHalfWidth, to: mid + aisleHalfWidth))
            }
        }
        // Each bay keeps clear, seat-free space on its occupant's right.
        let pitch = pitch(stands, row: 0)
        for k in accessible where k < stands.seats {
            let centre: Float = Float(k) * pitch
            let edge: Float = centre + rightward * (0.45 + bayClear)
            out.append(Reservation(kind: .bay, row: 0, from: min(centre, edge), to: max(centre, edge)))
        }
        return out
    }

    /// Seat every group once from the seed; a group that would cross an aisle, a bay or the next group's gap is shortened.
    static func build(skin: ResolvedSkin, cast: CrowdCast, seed: Int64, stands: StandsParameters) -> VenueLayout {
        let reserved = reservations(stands, accessible: CrowdCast.accessibleSeats)
        let rightward = rightward(stands)
        var groups: [SeatingGroup] = []
        let channel = "venue.group"
        // Choose each group's mix from the seed, then make sure every requested mix appears at least once.
        var chosen: [Int: FamilyConfiguration] = [:]
        for member in cast.members {
            let options = FamilyConfiguration.allCases.filter { $0.companions(for: member.role, variety: 0) != nil }
            guard !options.isEmpty else { continue }
            chosen[member.index] = options[Variation.pick(options.count, seed: seed, role: channel, index: member.index, channel: "configuration")]
        }
        for configuration in FamilyConfiguration.allCases where !chosen.values.contains(configuration) {
            var counts: [FamilyConfiguration: Int] = [:]
            for c in chosen.values { counts[c, default: 0] += 1 }
            let donor = cast.members.first { m in
                guard let current = chosen[m.index] else { return false }
                return m.accommodation == .seat && configuration.companions(for: m.role, variety: 0) != nil && (counts[current] ?? 0) > 1
            }
            if let donor { chosen[donor.index] = configuration }
        }
        // The package bounds how many neighbours it may add; past that, groups are shortened and logged.
        let budget = Int(skin.recipe(.venueSeat)?.number("count", 480) ?? 480)
        var seated = 0
        for member in cast.members {
            let row = member.index / stands.seats, k = member.index % stands.seats
            guard row < stands.rows.count, let configuration = chosen[member.index] else { continue }
            let pitch = pitch(stands, row: row)
            let home: Float = Float(k) * pitch
            let limit: Float = pitch / 2 - groupGap
            let variety = Variation.pick(2, seed: seed, role: channel, index: member.index, channel: "variety")
            let roles = configuration.companions(for: member.role, variety: variety) ?? []
            // A wheelchair user's companions sit on the side away from the bay.
            let bay = member.accommodation == .wheelchair
            let twoSided = !bay && Variation.pick(2, seed: seed, role: channel, index: member.index, channel: "sides") == 1
            let firstSide: Float = bay ? -1 : (Variation.pick(2, seed: seed, role: channel, index: member.index, channel: "side") == 0 ? 1 : -1)
            var companions: [Companion] = []
            var skipped = 0
            var depth: [Float: Int] = [1: 0, -1: 0]
            for (position, role) in roles.enumerated() {
                let side: Float = twoSided ? (position % 2 == 0 ? firstSide : -firstSide) : firstSide
                let step = (depth[side] ?? 0) + 1
                let offset: Float = side * Float(step) * seatPitch
                let arc: Float = home + rightward * offset
                let clashes = reserved.contains { $0.row == row && arc + seatPitch / 2 > $0.from && arc - seatPitch / 2 < $0.to }
                guard abs(offset) + seatPitch / 2 <= limit, !clashes, seated < budget else {
                    skipped += 1
                    continue
                }
                depth[side] = step
                let id = CompanionID(group: member.index, position: position)
                let instance = member.index * 8 + position
                guard let variant = skin.variant(role, seed: seed, instance: instance, namespace: "companion") else {
                    skipped += 1
                    continue
                }
                let turn: Float = 0.08 + 0.08 * Float(Variation.unit(seed: seed, role: channel, index: instance, channel: "yaw"))
                // A side-by-side repeat of the artwork beside it (the member, or the companion before it on this side) turns
                // twice as far toward the member and looks at them (chapter 24): the person stays in place.
                let beside: String = step == 1 ? member.variant.id : (companions.last { ($0.offset > 0) == (offset > 0) }?.variant.id ?? "")
                let repeats = variant.id == beside
                let gaze: SIMD2<Float> = repeats ? SIMD2<Float>(offset > 0 ? -0.7 : 0.7, 0.1) : .zero
                companions.append(Companion(id: id, role: role, variant: variant, seat: seat(stands, row: row, arc: arc), offset: offset,
                                            yaw: (offset > 0 ? turn : -turn) * (repeats ? 2 : 1), gaze: gaze))
                seated += 1
            }
            groups.append(SeatingGroup(member: member.index, configuration: configuration, twoSided: twoSided && Set(companions.map { $0.offset > 0 }).count == 2,
                                       companions: companions, skipped: skipped))
        }
        return VenueLayout(groups: groups, reservations: reserved)
    }
}
