// Who each interactive spectator is: an age role, an accommodation and a variant, chosen once per
// session from the recorded seed and the figure index. Logical identity stays the figure index.

import Foundation
import CrowdCore
import StadiumGame

struct CastMember: Equatable, Sendable {
    var index: Int
    var variant: PersonVariant
    var accommodation: Accommodation
    var role: SkinRole { variant.role }
}

struct CrowdCast: Equatable, Sendable {
    /// Front-row seats with a seat-free accessible bay; each holds one interactive wheelchair user.
    static let accessibleSeats = [6, 38]

    var members: [CastMember]

    func member(_ i: Int) -> CastMember? {
        if members.indices.contains(i), members[i].index == i { return members[i] }
        return members.first { $0.index == i }
    }

    /// Age roles in a stable mix, one per figure; accommodation is assigned by seat, independent of age.
    static func ageRole(seed: Int64, index: Int) -> SkinRole {
        let u: Double = Variation.unit(seed: seed, role: "spectator", index: index, channel: "age")
        if u < 0.2 { return .spectatorChild }
        if u < 0.34 { return .spectatorTeen }
        if u < 0.82 { return .spectatorAdult }
        return .spectatorOlderAdult
    }

    static func cast(skin: ResolvedSkin, seed: Int64, stands: StandsParameters) -> CrowdCast {
        let count = stands.rows.count * stands.seats
        var members: [CastMember] = []
        members.reserveCapacity(count)
        for i in 0..<count {
            let role = ageRole(seed: seed, index: i)
            let accommodation: Accommodation = i < stands.seats && accessibleSeats.contains(i) ? .wheelchair : .seat
            guard let v = skin.variant(role, seed: seed, instance: i, namespace: "interactive") ?? skin.people.values.first?.first else { continue }
            members.append(CastMember(index: i, variant: v, accommodation: accommodation))
        }
        return CrowdCast(members: members)
    }
}
