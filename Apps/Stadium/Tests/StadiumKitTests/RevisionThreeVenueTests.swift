// Revision 3, milestone 4: the roof, the glass and the outfield opening (chapter 29). Geometry rules that can be
// checked in code are checked here against the venue the app builds; Records/Field/preview/roof_study.py and
// venue_check.c measure the same library (sight lines, seams, support, the long view and N02's subjects) and the looks
// are reviewed in Records/Field/reviews/r3-venue.

import Foundation
#if canImport(simd)
import simd
#endif
import Testing
import FieldConstruction
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame
@testable import StadiumKit

private let p = StadiumParameters.stadium

private func field() throws -> ResolvedSkin { try SkinLibrary.stage("field").get() }

private func part(_ parts: [ConstructedPart], _ name: String) -> ConstructedPart? { parts.first { $0.name == name } }

/// A scene point in stadium coordinates (x, y, z with z toward centre field).
private func stadium(_ v: SIMD3<Float>) -> SIMD3<Double> { SIMD3(Double(v.x), Double(v.y), -Double(v.z)) }

/// The shell's measured section (fc_venue.c read_venue): the wall's inner face, the bearing radius, the cap and the
/// glazing band, from the accepted rows and the package's ruler A.
private struct Shell {
    let A: Double, wallR: Double, thickness = 0.6, piers = 94, concourse: Double
    var bearingRadius: Double { wallR + thickness / 2 + 0.2 }
    var cap: Double { concourse + 2.8 * A }
    var lintel: Double { concourse + 1.6 * A }
    var glassTop: Double { concourse + 2.6 * A }
    var head: Double { concourse + 1.4 * A }
    let centreZ = KartParameters.fieldCentre.z.double

    init(_ skin: ResolvedSkin) {
        A = FieldGeometry.adultHeight(skin)
        let last = p.stands.rows[p.stands.rows.count - 1]
        concourse = last.base.double
        wallR = last.radius.double + 0.4 + 1.5 * A
    }

    func at(radius r: Double, turns t: Double) -> SIMD2<Double> {
        SIMD2(r * sin(t * 2 * .pi), centreZ + r * cos(t * 2 * .pi))
    }
}

// MARK: N01 · roof

@Test
func theRidgeRunsStraightAndLevelOnTheReferenceFold() throws {
    let skin = try field()
    let s = Shell(skin)
    let parts = FieldGeometry.venue(p, kart: p.kart, skin: skin)
    let deck = try #require(part(parts, "roof"))
    // The fold lies 0.40 W from the first-base bearing at the home-plate section (chapter 15 study, DD-G2).
    let dz = 0 - s.centreZ, W = 2 * (s.bearingRadius * s.bearingRadius - dz * dz).squareRoot()
    let fold = W / 2 - 0.40 * W
    // Every deck station between the end overhang and the last truss crests on the fold, at one height.
    let first = s.at(radius: s.bearingRadius, turns: 24.0 / 94), last = s.at(radius: s.bearingRadius, turns: 44.0 / 94)
    var stations: [Double: [SIMD3<Double>]] = [:]
    for v in deck.positions.map(stadium) {
        let r = ((v.x * v.x) + (v.z - s.centreZ) * (v.z - s.centreZ)).squareRoot()
        guard r < s.bearingRadius + 0.5, v.z <= first.y + 2.5, v.z >= last.y - 0.01 else { continue }
        stations[(v.z * 1000).rounded() / 1000, default: []].append(v)
    }
    let crests = stations.values.filter { $0.count >= 8 }.compactMap { $0.max { $0.y < $1.y } }
    #expect(crests.count > 30, "deck stations along the ridge")
    for c in crests { #expect(abs(c.x - fold) < 0.002, "crest at x \(c.x), fold \(fold)") }
    let heights = crests.map(\.y)
    #expect((heights.max() ?? 0) - (heights.min() ?? 0) < 0.002, "the ridge is level")
}

@Test
func everyTrussEndStandsOnASeatOverItsPier() throws {
    let skin = try field()
    let s = Shell(skin)
    let parts = FieldGeometry.venue(p, kart: p.kart, skin: skin)
    let pads = try #require(part(parts, "recess")).positions.map(stadium)
    let plates = try #require(part(parts, "steel")).positions.map(stadium)
    for k in stride(from: 24, through: 44, by: 2) {
        for t in [Double(k) / 94, -Double(k) / 94] {
            let b = s.at(radius: s.bearingRadius, turns: t)
            func near(_ v: SIMD3<Double>, _ lo: Double, _ hi: Double) -> Bool {
                ((v.x - b.x) * (v.x - b.x) + (v.z - b.y) * (v.z - b.y)).squareRoot() < 1.0 && v.y > lo && v.y < hi
            }
            // A dark pad on the concrete head, then the steel sole plate up to the chord line, 0.7 m over the cap.
            #expect(pads.contains { near($0, s.cap + 0.3, s.cap + 0.6) }, "pad at pier \(k), turns \(t)")
            #expect(plates.contains { near($0, s.cap + 0.69, s.cap + 0.71) }, "plate at pier \(k), turns \(t)")
        }
    }
}

@Test
func theCanopiesStandApartFromOneAnotherAndFromTheRoof() throws {
    let skin = try field()
    let s = Shell(skin)
    let parts = FieldGeometry.venue(p, kart: p.kart, skin: skin)
    var canopy: [SIMD3<Double>] = [], eave: [SIMD3<Double>] = []
    for name in ["roof", "roofUnder", "fascia"] {
        let piece = try #require(part(parts, name))
        for v in piece.positions.map(stadium) {
            let r = (v.x * v.x + (v.z - s.centreZ) * (v.z - s.centreZ)).squareRoot()
            if r > s.wallR + s.thickness + 2 { if name != "fascia" { canopy.append(v) } } else if r > s.wallR - 5 { eave.append(v) }
        }
    }
    #expect(!canopy.isEmpty)
    // Bearing by bearing, the canopy faces belong to one level slab (0.75 m deep); where two flights' canopies meet, their
    // lips stand at least a metre apart.
    var bins: [Int: [Double]] = [:]
    for v in canopy { bins[Int((atan2(v.x, v.z - s.centreZ) * 180 / .pi).rounded()), default: []].append(v.y) }
    for (bearing, ys) in bins {
        let h = ys.sorted()
        guard let lo = h.first, let hi = h.last, hi - lo > 0.8 else { continue }
        let gap = zip(h, h.dropFirst()).map { $1 - $0 }.max() ?? 0
        #expect(gap >= 1.0, "canopies meeting at \(bearing) degrees stand \(gap) m apart")
    }
    // The main roof's edge stays metres away from every canopy.
    var nearest = Double.infinity
    for c in canopy {
        for r in eave where abs(r.x - c.x) < 20 && abs(r.z - c.z) < 20 {
            let d = c - r
            nearest = min(nearest, (d * d).sum().squareRoot())
        }
    }
    #expect(nearest > 5, "canopies stand clear of the main roof (\(nearest) m)")
}

// MARK: Glazing and entrances

@Test
func aGlazedBayHasFourPanesThreeMullionsAndTwoJambs() throws {
    let skin = try field()
    let s = Shell(skin)
    let frames = try #require(part(FieldGeometry.venue(p, kart: p.kart, skin: skin), "mullion"))
    let pos = frames.positions.map(stadium)
    let tm = 30.5 / 94 * 2 * Double.pi
    let out = SIMD2(sin(tm), cos(tm)), along = SIMD2(cos(tm), -sin(tm))
    let half = s.wallR * sin(Double.pi / 94)
    // The upright members' side faces: faces centred inside the glass band of one bay; their corners give the widths.
    var sides: [Double] = []
    for i in stride(from: 0, to: frames.indices.count, by: 3) {
        let t = [pos[Int(frames.indices[i])], pos[Int(frames.indices[i + 1])], pos[Int(frames.indices[i + 2])]]
        let c = (t[0] + t[1] + t[2]) / 3
        let rel = SIMD2(c.x, c.z - s.centreZ)
        let r = (rel * out).sum(), a = (rel * along).sum()
        guard abs(a) < half, abs(r - s.wallR) < 0.5, c.y > s.lintel + 0.2, c.y < s.glassTop - 0.2 else { continue }
        for v in t { sides.append(((SIMD2(v.x, v.z - s.centreZ) * along).sum() * 10000).rounded() / 10000) }
    }
    let sorted = Array(Set(sides)).sorted()
    var members: [(Double, Double)] = []
    var start = try #require(sorted.first)
    for (a, b) in zip(sorted, sorted.dropFirst()) where b - a > 0.5 {
        members.append((start, a))
        start = b
    }
    members.append((start, sorted.last ?? start))
    #expect(members.count == 5, "two jambs and three mullions")
    guard members.count == 5 else { return }
    let widths = members.map { $0.1 - $0.0 }
    // Each jamb runs 2 cm into its pier; the study widths are 0.02 A and 0.04 A (chapter 29).
    #expect(abs(widths[0] - 0.02 - 0.02 * s.A) < 0.002 && abs(widths[4] - 0.02 - 0.02 * s.A) < 0.002, "jambs \(widths)")
    for w in widths[1...3] { #expect(abs(w - 0.04 * s.A) < 0.002, "mullion \(w)") }
    let panes = (0..<4).map { members[$0 + 1].0 - members[$0].1 }
    for pane in panes { #expect(abs(pane - panes[0]) < 0.002, "equal panes \(panes)") }
    #expect(abs(panes[0] / s.A - 0.65) < 0.01, "panes take the accepted opening's difference from the study's 0.66 A")
}

@Test
func entrancesOpenThroughToTheirLitConcourse() throws {
    let skin = try field()
    let s = Shell(skin)
    let parts = FieldGeometry.venue(p, kart: p.kart, skin: skin)
    let shade = try #require(part(parts, "structureShade"))
    let lit = try #require(part(parts, "lit")).positions.map(stadium)
    let back = s.wallR + s.thickness + 4.5
    // The lit rear edge stands in front of the dark rear wall rather than in its plane.
    for v in lit {
        let r = (v.x * v.x + (v.z - s.centreZ) * (v.z - s.centreZ)).squareRoot()
        #expect(abs(r - back) > 0.01, "lit edge at radius \(r), rear wall at \(back)")
    }
    // No outer-face panel closes an entrance: at each covered aisle bay, the middle of the opening at the wall's outer face
    // lies inside no face there.
    let aisles = stride(from: VenueLayout.aisleEvery / 2 - 1, to: p.stands.seats, by: VenueLayout.aisleEvery).map {
        p.stands.start.double - (Double($0) + 0.5) / Double(p.stands.seats)
    }
    let outer = s.wallR + s.thickness
    let pos = shade.positions.map(stadium)
    func arc(_ v: SIMD3<Double>) -> Double { atan2(v.x, v.z - s.centreZ) * outer }
    for aisle in aisles where !(aisle > -8.0 / 360 && aisle < 48.0 / 360) {
        // The bay that holds the aisle, and the middle of its opening.
        let k = (aisle * 94).rounded(.down), mid = (k + 0.5) / 94
        let q = SIMD2(remainder(mid, 1) * 2 * .pi * outer, (s.concourse + s.head) / 2)
        for i in stride(from: 0, to: shade.indices.count, by: 3) {
            let t = [pos[Int(shade.indices[i])], pos[Int(shade.indices[i + 1])], pos[Int(shade.indices[i + 2])]]
            guard t.allSatisfy({ abs(($0.x * $0.x + ($0.z - s.centreZ) * ($0.z - s.centreZ)).squareRoot() - outer) < 0.02 }) else { continue }
            let a = t.map { SIMD2(arc($0), $0.y) }
            guard a.allSatisfy({ abs($0.x - q.x) < 10 }) else { continue }
            func side(_ p0: SIMD2<Double>, _ p1: SIMD2<Double>) -> Double { (p1.x - p0.x) * (q.y - p0.y) - (p1.y - p0.y) * (q.x - p0.x) }
            let d = [side(a[0], a[1]), side(a[1], a[2]), side(a[2], a[0])]
            #expect(!(d.allSatisfy { $0 > 0 } || d.allSatisfy { $0 < 0 }), "the entrance at \(aisle * 360) degrees is closed")
        }
        // Its sides run on to the rear wall and up to the concourse ceiling, so no oblique view leaves the venue through it.
        for side in [k, k + 1] {
            let pier = s.at(radius: back, turns: side / 94)
            let closed = pos.contains {
                let d = SIMD2($0.x - pier.x, $0.z - pier.y)
                let r = ($0.x * $0.x + ($0.z - s.centreZ) * ($0.z - s.centreZ)).squareRoot()
                return (d * d).sum().squareRoot() < 0.5 && abs(r - back - 0.05) < 0.03 && abs($0.y - s.head - 0.4) < 0.01
            }
            #expect(closed, "the entrance at \(aisle * 360) degrees is open at its side by pier \(side)")
        }
    }
}

// MARK: The long view

@Test
func towersStayOutOfTheOpeningsMiddleThirdFromHomePlate() throws {
    let skin = try field()
    let s = Shell(skin)
    let distant = try #require(part(FieldGeometry.venue(p, kart: p.kart, skin: skin), "distant")).positions.map(stadium)
    let home = SIMD3<Double>(0, 1.7, 0)
    func azimuth(_ v: SIMD2<Double>) -> Double { atan2(v.x - home.x, v.y - home.z) * 180 / .pi }
    let a0 = azimuth(s.at(radius: s.wallR, turns: -8.0 / 360)), a1 = azimuth(s.at(radius: s.wallR, turns: 48.0 / 360))
    let m0 = a0 + (a1 - a0) / 3, m1 = a0 + 2 * (a1 - a0) / 3
    // Tower shafts are the only near forms over 20 m.
    let towers = distant.filter { $0.y > 20 }
    #expect(!towers.isEmpty)
    for v in towers {
        let a = azimuth(SIMD2(v.x, v.z))
        #expect(a < m0 || a > m1, "tower at \(a) degrees, middle third \(m0) to \(m1)")
        #expect(a > a0 - 2 && a < m0, "towers keep to the left third")
    }
}
