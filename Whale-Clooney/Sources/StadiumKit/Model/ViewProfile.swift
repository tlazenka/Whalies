// The proposed centered portrait view (chapter 07), kept as a measured candidate. New sessions use the
// accepted view: changing the recorded view would change who the camera can select, so enabling the
// candidate is a decision for review, not a presentation default.

import Foundation
#if canImport(simd)
import simd
#endif
import StadiumCore
import WhaleKartCore
import StadiumGame

enum ViewProfile: String, CaseIterable, Sendable {
    case accepted, centered

    /// The profile the new-session factory applies. The centered view stays disabled until it is reviewed: with the same
    /// seed it selects other spectators and changes the bubbles' geometry.
    static let newSessions: ViewProfile = .accepted

    /// Only existing recorded view fields change, and only for a newly started game. The candidate centres the
    /// board above the cart and widens the vertical lens a little so the board, its housing and the cart's wheels
    /// fit together at the nearest pass (Records/Views/measure_view.py has the measurements that chose these values).
    func apply(_ p: StadiumParameters) -> StadiumParameters {
        guard self == .centered else { return p }
        var q = p
        q.ride.view.yawOffset = .zero
        q.ride.view.pitchBelow = Fixed(17.0 / 360.0)
        q.ride.view.tanHalfV = Fixed(0.67)
        return q
    }

    /// The usable top of the standard 390 by 844 portrait picture: the system inset and the menu bar above it.
    static let usableTop: Float = 47 + 45

    /// The board housing's front corners: the active surface plus its half-metre frame.
    static func housingCorners(parameters p: StadiumParameters) -> [SIMD3<Float>] {
        let display = Cameras.jumbotronCorners(parameters: p)
        guard display.count == 4 else { return display }
        let centre: SIMD3<Float> = display.reduce(SIMD3<Float>.zero, +) / 4
        let across = simd_normalize(display[1] - display[0]), down = simd_normalize(display[3] - display[0])
        // Step each corner half a metre outward along the board's own axes and back to the frame's face.
        let back = simd_normalize(simd_cross(across, down)) * 0.05
        return display.map { c in
            let d = c - centre
            let sx: Float = simd_dot(d, across) < 0 ? -0.5 : 0.5, sy: Float = simd_dot(d, down) < 0 ? -0.5 : 0.5
            return c + across * sx + down * sy + back
        }
    }

    /// How the board sits in the ride's picture at one tick.
    struct Composition: Equatable, CustomStringConvertible {
        var tick: Int
        /// Horizontal distance of the board's midpoint from the picture's centre, as a fraction of the width.
        var offset: Double
        /// The highest projected corner of the active surface or its housing, in points from the top.
        var top: Double
        /// All four active corners and the housing inside the usable picture below the inset and menu.
        var inside: Bool
        /// The board's projected area as a fraction of the picture.
        var share: Double

        var description: String {
            String(format: "tick %d: midpoint %.3f of the width off centre, top corner at %.0f pt, %@, %.1f%% of the picture",
                   tick, offset, top, inside ? "all corners inside" : "corners cut", share * 100)
        }
    }

    static func measure(_ s: StadiumSnapshot, parameters p: StadiumParameters, size: SIMD2<Float>, topInset: Float = ViewProfile.usableTop) -> Composition? {
        let camera = Cameras.rideView(s, parameters: p)
        let corners = Cameras.jumbotronCorners(parameters: p).compactMap { camera.project($0, viewSize: size) }
        let frame = housingCorners(parameters: p).compactMap { camera.project($0, viewSize: size) }
        guard corners.count == 4, frame.count == 4 else { return nil }
        let mid: SIMD2<Float> = corners.reduce(SIMD2<Float>.zero, +) / 4
        var area: Float = 0
        for k in 0..<4 {
            let a = corners[k], b = corners[(k + 1) % 4]
            area += a.x * b.y - b.x * a.y
        }
        let top: Float = (corners + frame).map(\.y).min() ?? 0
        let inside = (corners + frame).allSatisfy { $0.x >= 0 && $0.x <= size.x && $0.y >= topInset && $0.y <= size.y }
        return Composition(tick: s.tick, offset: Double(abs(mid.x - size.x / 2) / size.x), top: Double(top), inside: inside,
                           share: Double(abs(area) / 2 / (size.x * size.y)))
    }

    /// An ordinary view: unzoomed, with no phone visit, board zoom, field cut or pitcher fade under way.
    static func isOrdinary(_ s: StadiumSnapshot) -> Bool {
        s.ride.zoom == .one && s.ride.interlude.on == nil && s.ride.jumbo.zoom == nil && s.ride.pitcher.crew == .free
            && s.ride.pitcher.fade == .zero
    }

    /// Ground distance from the cart to the board, for finding the nearest ordinary pass.
    static func boardDistance(_ s: StadiumSnapshot, parameters p: StadiumParameters) -> Double {
        let dx = p.jumbotron.x.double - s.car.x.double, dz = p.jumbotron.z.double - s.car.z.double
        return (dx * dx + dz * dz).squareRoot()
    }

    /// Picture centres of the cart's wheels the core reports for this tick, where they are available.
    static func wheelCentres(_ s: StadiumSnapshot) -> [SIMD2<Float>] {
        s.ride.bullpenCart.wheels.compactMap { r in
            r.map { SIMD2(Float(($0.x + $0.w / Fixed(2.0)).double), Float(($0.y + $0.h / Fixed(2.0)).double)) }
        }
    }
}
