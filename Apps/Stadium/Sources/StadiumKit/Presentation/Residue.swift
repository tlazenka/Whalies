// Condiment marks belong to one interactive spectator for the rest of a session. They are stored by
// figure index and drawn on that person's face and clothing in every pose and view; shared meshes stay clean.

enum MarkRegion: String, CaseIterable, Sendable {
    /// Outside the eyes and mouth so the expression stays readable.
    case leftCheek, rightCheek
    case chestLeft, chestRight, belly
    case leftShoulder, rightShoulder, leftSleeve, rightSleeve
    case lapLeft, lapRight

    var onFace: Bool { self == .leftCheek || self == .rightCheek }
}

enum Condiment: String, CaseIterable, Sendable { case ketchup, mustard }

/// One mark: a region, a position inside it in -1...1, a size in metres and a rotation.
struct Mark: Equatable, Sendable {
    var region: MarkRegion
    var condiment: Condiment
    var u: Float
    var v: Float
    var size: Float
    var angle: Float
    /// Streaks are elongated; dabs are round.
    var streak: Bool
}

struct MarkSet: Equatable, Sendable {
    var delivery: DeliveryID
    var marks: [Mark]
}

struct ResidueBook: Equatable, Sendable {
    /// The first completed set persists without refresh (chapter 27, DD-R3-5): later hits count but add no marks.
    static let setsPerFigure = 1
    static let marksPerSet = 4
    static let maximumMarksPerFigure = setsPerFigure * marksPerSet

    private(set) var sets: [Int: [MarkSet]] = [:]
    private(set) var committed: Set<DeliveryID> = []
    /// Hits per figure, including those after the first, which leave no further marks.
    private(set) var hits: [Int: Int] = [:]

    func marks(for figure: Int) -> [Mark] { (sets[figure] ?? []).flatMap(\.marks) }
    var marked: [Int] { sets.keys.sorted() }

    /// Commit the mark set of a valid hot-dog recipient's first completed hit. Later hits on the same person count
    /// but never move, replace or postpone it, so the first marks keep their surfaces for the rest of the session.
    mutating func commit(_ d: Delivery, seed: Int64) {
        guard d.marksRecipient, let figure = d.recipient, !committed.contains(d.id) else { return }
        committed.insert(d.id)
        let hit = hits[figure] ?? 0
        hits[figure] = hit + 1
        var list = sets[figure] ?? []
        guard list.count < Self.setsPerFigure else { return }
        list.append(MarkSet(delivery: d.id, marks: Self.layout(seed: seed, figure: figure, hit: hit, delivery: d.id)))
        sets[figure] = list
    }

    /// A face mark, two clothing marks and one lap or sleeve mark, from the stable variation function.
    static func layout(seed: Int64, figure: Int, hit: Int, delivery: DeliveryID) -> [Mark] {
        let role = SkinRole.effectResidue.rawValue
        let index = figure &* 1024 &+ (delivery.tick % 1000)
        func u(_ channel: String) -> Float { Float(Variation.unit(seed: seed, role: role, index: index, channel: channel)) }
        func pick(_ list: [MarkRegion], _ channel: String) -> MarkRegion {
            list[Variation.pick(list.count, seed: seed, role: role, index: index, channel: channel)]
        }
        let cheeks: [MarkRegion] = [.leftCheek, .rightCheek]
        let fronts: [MarkRegion] = [.chestLeft, .chestRight, .belly]
        let uppers: [MarkRegion] = [.chestLeft, .chestRight, .belly, .leftShoulder, .rightShoulder]
        let lows: [MarkRegion] = [.lapLeft, .lapRight, .leftSleeve, .rightSleeve]
        let face = pick(cheeks, "face")
        let chest = pick(fronts, "chest")
        let second = pick(uppers.filter { $0 != chest }, "second")
        let low = pick(lows, "low")
        let first: Condiment = u("condiment") < 0.5 ? .ketchup : .mustard
        let other: Condiment = first == .ketchup ? .mustard : .ketchup
        return [
            Mark(region: face, condiment: first, u: u("fu") * 0.6 - 0.3, v: u("fv") * 0.6 - 0.3, size: 0.035 + 0.015 * u("fs"),
                 angle: u("fa") * .pi, streak: false),
            Mark(region: chest, condiment: .ketchup, u: u("cu") * 1.2 - 0.6, v: u("cv") * 1.2 - 0.6, size: 0.07 + 0.03 * u("cs"),
                 angle: u("ca") * .pi, streak: true),
            Mark(region: second, condiment: .mustard, u: u("su") * 1.2 - 0.6, v: u("sv") * 1.2 - 0.6, size: 0.05 + 0.025 * u("ss"),
                 angle: u("sa") * .pi, streak: u("sk") < 0.5),
            Mark(region: low, condiment: other, u: u("lu") * 1.2 - 0.6, v: u("lv") * 1.2 - 0.6, size: 0.05 + 0.02 * u("ls"),
                 angle: u("la") * .pi, streak: hit % 2 == 1),
        ]
    }
}
