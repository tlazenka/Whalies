// The cart as drawn on its four independently lifted wheels (chapter 28). The shell rides the least-squares plane
// through the lifted hubs (fc_car_pose), pivoting at the hubs' centre, so it follows every wheel; the flame driver
// rides the shell; the serving dish, its barrel and Whaley's cradle keep the logical place the core aims and launches
// from, and the service fitting's telescoping strut joins the deck's race to the dish's bearing. Nothing here feeds
// the game.

import Foundation
#if canImport(simd)
import simd
#endif
import FieldConstruction
import StadiumCore
import WhaleKartCore
import StadiumGame

struct CartPose: Equatable {
    /// The shell's resting body point and its local axes in the scene: x right, y up, z aft.
    var body: SIMD3<Float>
    var right: SIMD3<Float>
    var up: SIMD3<Float>
    var aft: SIMD3<Float>
    /// The plane through the lifted hubs: rise at the car's centre, roll (left side up) and pitch (nose up), radians.
    var rise: Float
    var roll: Float
    var pitch: Float
    /// Hub centres, each at its own lift, in the core's wheel order.
    var wheels: [SIMD3<Float>]
    var driver: SIMD3<Float>
    /// The turret centre: the dish, barrel and cradle stay where the core aims and launches from.
    var turret: SIMD3<Float>
    /// The turntable's seat on the deck's race (follows the shell) and the strut's two pivots.
    var race: SIMD3<Float>
    var lower: SIMD3<Float>
    var upper: SIMD3<Float>
    /// Where the shell carries the two bubble outlets.
    var outlets: [SIMD3<Float>]

    /// A point given in the shell's frame.
    func onBody(_ local: SIMD3<Float>) -> SIMD3<Float> { body + direction(local) }

    func direction(_ local: SIMD3<Float>) -> SIMD3<Float> { right * local.x + up * local.y + aft * local.z }

    /// The strut from the deck to the bearing: its unit axis and length.
    var strut: (axis: SIMD3<Float>, length: Float) {
        let d: SIMD3<Float> = upper - lower
        let length: Float = FigureRig.length(d)
        return (length > 1e-6 ? d / length : SIMD3<Float>(0, 1, 0), length)
    }
}

extension RideRig {
    /// The flame driver's seat in the shell's frame: forward 0.2 m and left 0.35 m of the centre, 1.15 m above the
    /// ground at rest (Revision 2's place, now carried by the cabin).
    static let driverSeat = SIMD3<Float>(-0.35, 1.15 - (0.34 + StadiumRideFit.rideHeight), -0.2)

    /// Rotate `v` by `angle` about the unit `axis` (right-handed).
    static func rotate(_ v: SIMD3<Float>, about axis: SIMD3<Float>, by angle: Float) -> SIMD3<Float> {
        let c = cos(angle), s = sin(angle)
        return v * c + FigureRig.cross(axis, v) * s + axis * (FigureRig.dot(axis, v) * (1 - c))
    }

    static func cartPose(_ s: StadiumSnapshot, parameters p: StadiumParameters, fitting t: fc_fitting) -> CartPose {
        let c = s.car, h = p.ride.bullpenCart, n = p.ride.hop.ticks
        let lifts: [Float] = (0..<4).map { $0 < s.ride.hops.count ? hopLift(s.ride.hops[$0], ticks: n) : 0 }
        var plane: [Float] = [0, 0, 0]
        lifts.withUnsafeBufferPointer { l in
            plane.withUnsafeMutableBufferPointer { out in
                fc_car_pose(Float(h.wheelSide.double), Float(h.wheelFront.double), Float(h.wheelBack.double), l.baseAddress, out.baseAddress)
            }
        }
        let rise = plane[0], roll = plane[1], pitch = plane[2]
        // As the scene composes it: heading, then roll about the forward axis, then pitch about the right axis.
        let yaw = Float(-c.heading.double * 2 * Double.pi)
        func turn(_ v: SIMD3<Float>) -> SIMD3<Float> {
            let a = rotate(v, about: SIMD3<Float>(1, 0, 0), by: pitch)
            let b = rotate(a, about: SIMD3<Float>(0, 0, -1), by: roll)
            return rotate(b, about: SIMD3<Float>(0, 1, 0), by: yaw)
        }
        let right = turn(SIMD3<Float>(1, 0, 0)), up = turn(SIMD3<Float>(0, 1, 0)), aft = turn(SIMD3<Float>(0, 0, 1))
        let origin = Float(h.wheelHeight.double) + StadiumRideFit.rideHeight
        let hubs: SIMD3<Float> = SceneMapping.scene(x: c.x.double, y: h.wheelHeight.double, z: c.z.double) + SIMD3<Float>(0, rise, 0)
        var pose = CartPose(body: hubs + up * StadiumRideFit.rideHeight, right: right, up: up, aft: aft, rise: rise, roll: roll, pitch: pitch,
                            wheels: [], driver: .zero, turret: SceneMapping.scene(x: c.x.double, y: p.muzzleHeight.double - 0.15, z: c.z.double),
                            race: .zero, lower: .zero, upper: .zero, outlets: [])
        for wheel in Wheel.allCases {
            let rear = wheel == .rearLeft || wheel == .rearRight
            let centre = kartPoint(c, right: wheel.isLeft ? -h.wheelSide : h.wheelSide, forward: rear ? -h.wheelBack : h.wheelFront, up: h.wheelHeight)
            pose.wheels.append(SceneMapping.scene(centre) + SIMD3<Float>(0, wheel.rawValue < lifts.count ? lifts[wheel.rawValue] : 0, 0))
        }
        let shell = pose
        pose.driver = shell.onBody(driverSeat)
        pose.race = shell.onBody(SIMD3<Float>(0, t.race - origin, 0))
        pose.lower = pose.race + up * t.lower
        pose.upper = pose.turret - SIMD3<Float>(0, t.upper, 0)
        pose.outlets = [-h.pipeSide, h.pipeSide].map { x in
            shell.onBody(SIMD3<Float>(Float(x.double), Float(h.pipeHeight.double) - origin, Float(h.pipeBack.double)))
        }
        return pose
    }

    /// Where each of the strut's three stages starts along it from the lower pivot (the upper tube's start is its
    /// foot), for the stages fc_mount_fitting measures.
    static func strutStages(_ pose: CartPose, fitting t: fc_fitting) -> [Float] {
        let d = pose.strut.length
        return [0, (t.stage.0 + d - t.stage.2 - t.stage.1) / 2, d - t.stage.2]
    }
}
