#if canImport(UIKit)
import SwiftUI
import RealityKit
import Combine
import simd
import FieldConstruction
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame

struct SceneMoments {
    var flight: (tick: Int, from: SIMD3<Float>, to: SIMD3<Float>, item: Item)? = nil
}

@MainActor
final class StadiumEntities {
    // Retain rest geometry so pose updates cannot accumulate transforms across frames.
    @MainActor
    private struct MascotModel {
        struct EyePart {
            var entity: ModelEntity
            var part: WhaleyMascot.Part
        }

        struct FinJoint {
            var entity: Entity
            var side: Float
        }

        var entity = ModelEntity()
        var scale: Float = 1
        var eyes: [EyePart] = []
        var fins: [FinJoint] = []
        var tail: Entity? = nil

        func apply(_ pose: WhaleyMotion.Pose) {
            entity.position = pose.position
            entity.orientation = simd_quatf(angle: pose.yaw, axis: SIMD3<Float>(0, 1, 0))
                               * simd_quatf(angle: pose.pitch, axis: SIMD3<Float>(1, 0, 0))
            for eye in eyes {
                let offset = WhaleyMascot.gazeOffset(for: eye.part, toward: pose.gaze)
                eye.entity.position = (eye.part.centre + offset) * scale
            }
            for fin in fins {
                fin.entity.orientation = simd_quatf(angle: fin.side * pose.finAngle, axis: SIMD3<Float>(0, 0, 1))
            }
            tail?.orientation = simd_quatf(angle: pose.tailAngle, axis: SIMD3<Float>(1, 0, 0))
        }
    }

    let root = Entity()
    let camera = PerspectiveCamera()
    private(set) var built = false
    // People, supports, marks, the collectible, the thought cloud and delivery pieces come from the skin.
    let people = PeopleEntities()
    let venue = VenueEntities()
    private var phone = ModelEntity()
    private var cartSkin: String?? = .none
    private var body = ModelEntity()
    private var wheels: [ModelEntity] = []
    private var turret = ModelEntity()
    private var barrel = ModelEntity()
    private var driverFlame = ModelEntity()
    private var whaley = MascotModel()
    private var waterDrops: [ModelEntity] = []
    private var bullpenCartOpacity = 1.0
    private var baseball = ModelEntity()
    /// Field r2 builds the cart's body, wheels and delivery mount with the FieldConstruction library (DD-F2);
    /// the Revision 1 models are kept for Shapes and the rollback revision.
    private var constructedRide = false
    private var sun = DirectionalLight()
    private var constructedLight: Bool?
    private var cartDetail = ModelEntity()
    private var r1Models: (body: ModelComponent?, wheels: [ModelComponent?], turret: ModelComponent?, barrel: ModelComponent?)?
    /// The Revision 1 ball and phone, restored for packages that do not build their props.
    private var r1Props: (ball: ModelComponent?, phone: ModelComponent?)?
    private var cartDetailSwitch = DetailSwitch()
    /// The constructed car's longest extent, the size its fine paint is judged by.
    private var cartLength: Float = 3.5
    /// Chapter 28: everything that fades with the pitcher's view, the shell, wheels, occupants, mount and fitting,
    /// under one parent so the fade applies once to the whole assembly.
    private let cartAssembly = Entity()
    /// The service fitting from the library (Field r2): the turntable on the deck's race and the strut's three stages.
    private var fitting: [ModelEntity] = []
    private var cartFitting = fc_fitting()

    static func colour(_ p: Paint) -> SimpleMaterial.Color { .init(red: CGFloat(p.r), green: CGFloat(p.g), blue: CGFloat(p.b), alpha: 1) }
    static let skin = StadiumEntities.colour(Look.skin)
    static let tierColors: [SimpleMaterial.Color] = Look.tiers.map { StadiumEntities.colour($0) }
    static let gardenSeat = StadiumEntities.colour(Look.gardenSeat)
    static let primer = SimpleMaterial.Color(red: 0.42, green: 0.43, blue: 0.4, alpha: 1)

    private static func box(_ w: Float, _ h: Float, _ d: Float, _ color: SimpleMaterial.Color, metal: Bool = false) -> ModelEntity {
        ModelEntity(mesh: .generateBox(width: w, height: h, depth: d), materials: [SimpleMaterial(color: color, isMetallic: metal)])
    }

    private static func ball(_ r: Float, _ color: SimpleMaterial.Color) -> ModelEntity {
        ModelEntity(mesh: .generateSphere(radius: r), materials: [SimpleMaterial(color: color, isMetallic: false)])
    }

    static func tree(_ t: RideRig.Tree) -> ModelEntity {
        let trunk = ModelEntity(mesh: .generateCylinder(height: t.height, radius: t.trunkRadius), materials: [SimpleMaterial(color: bark, isMetallic: false)])
        trunk.position = t.foot + SIMD3(0, t.height / 2, 0)
        let green = leaves[t.green % leaves.count]
        for ball in t.crown {
            let lump = Self.ball(ball.radius, green)
            lump.position = ball.centre - trunk.position
            trunk.addChild(lump)
        }
        return trunk
    }
    static let bark = SimpleMaterial.Color(red: 0.36, green: 0.24, blue: 0.14, alpha: 1)
    static let leaves: [SimpleMaterial.Color] = [.init(red: 0.13, green: 0.4, blue: 0.17, alpha: 1),
                                                 .init(red: 0.18, green: 0.5, blue: 0.22, alpha: 1),
                                                 .init(red: 0.24, green: 0.58, blue: 0.27, alpha: 1)]

    private static func lay(_ e: ModelEntity, from a: (Double, Double), to b: (Double, Double), y: Float, extra: Float = 0) {
        let pa = SceneMapping.scene(x: a.0, y: Double(y), z: a.1), pb = SceneMapping.scene(x: b.0, y: Double(y), z: b.1)
        let d = pb - pa
        let length = simd_length(d)
        guard length > 0.001 else { e.isEnabled = false; return }
        e.position = (pa + pb) / 2
        e.orientation = simd_quatf(from: SIMD3(0, 0, 1), to: d / length)
        e.scale = SIMD3(1, 1, length + extra)
    }

    private static func whale(scale: Float = 1, bodyPaint: Paint = WhaleyMascot.grey) -> MascotModel {
        let model = ModelEntity()
        model.name = "Whaley"
        var eyes: [MascotModel.EyePart] = []
        var fins: [MascotModel.FinJoint] = []
        // Put tail and fin hinges inside the body so articulation cannot detach them.
        let tail = Entity()
        let tailRoot = SIMD3<Float>(0, -0.015, 0.28)
        tail.name = "Tail hinge"
        tail.position = tailRoot * scale
        model.addChild(tail)
        let geometry = WhaleyMascot.roundedUnitSphere
        var sphereDescriptor = MeshDescriptor(name: geometry.name)
        sphereDescriptor.positions = MeshBuffers.Positions(geometry.positions)
        sphereDescriptor.normals = MeshBuffers.Normals(geometry.normals)
        sphereDescriptor.primitives = .triangles(geometry.indices)
        sphereDescriptor.materials = .allFaces(0)
        let sphere = (try? MeshResource.generate(from: [sphereDescriptor])) ?? .generateSphere(radius: 1)
        for part in WhaleyMascot.parts {
            let paint = part.paint == WhaleyMascot.grey ? bodyPaint : part.paint
            let entity = ModelEntity(mesh: sphere, materials: [SimpleMaterial(color: colour(paint), isMetallic: false)])
            entity.name = part.name
            entity.scale = part.radii * scale
            entity.position = part.centre * scale
            if part.name == "fin" {
                let side: Float = part.centre.x < 0 ? -1 : 1
                let root = SIMD3<Float>(side * 0.24, part.centre.y, part.centre.z)
                let hinge = Entity()
                hinge.name = side < 0 ? "Left fin hinge" : "Right fin hinge"
                hinge.position = root * scale
                entity.position = (part.centre - root) * scale
                hinge.addChild(entity)
                model.addChild(hinge)
                fins.append(MascotModel.FinJoint(entity: hinge, side: side))
            } else if part.name == "tail" {
                entity.position = (part.centre - tailRoot) * scale
                tail.addChild(entity)
            } else {
                model.addChild(entity)
            }
            if part.name == "pupil" || part.name == "eye-glint" {
                eyes.append(MascotModel.EyePart(entity: entity, part: part))
            }
        }
        var descriptors: [MeshDescriptor] = []
        var materials: [any RealityKit.Material] = []
        for part in WhaleyMascot.hatParts {
            var descriptor = MeshDescriptor(name: part.name)
            descriptor.positions = MeshBuffers.Positions(part.positions.map { $0 * scale })
            descriptor.normals = MeshBuffers.Normals(part.normals)
            descriptor.primitives = .triangles(part.indices)
            descriptor.materials = .allFaces(UInt32(materials.count))
            descriptors.append(descriptor)
            materials.append(SimpleMaterial(color: colour(part.paint), isMetallic: false))
        }
        if let mesh = try? MeshResource.generate(from: descriptors) {
            let hat = ModelEntity(mesh: mesh, materials: materials)
            hat.name = "Murumuts"
            model.addChild(hat)
        }
        let grin = WhaleyMascot.mouth
        var mouthDescriptor = MeshDescriptor(name: grin.name)
        mouthDescriptor.positions = MeshBuffers.Positions(grin.positions.map { $0 * scale })
        mouthDescriptor.normals = MeshBuffers.Normals(grin.normals)
        mouthDescriptor.primitives = .triangles(grin.indices)
        mouthDescriptor.materials = .allFaces(0)
        if let mesh = try? MeshResource.generate(from: [mouthDescriptor]) {
            let mouth = ModelEntity(mesh: mesh, materials: [SimpleMaterial(color: colour(grin.paint), isMetallic: false)])
            mouth.name = "Original stepped grin"
            model.addChild(mouth)
        }
        return MascotModel(entity: model, scale: scale, eyes: eyes, fins: fins, tail: tail)
    }

    // Unlit colours keep the flame's bright core readable from either side.
    private static func flame() -> ModelEntity {
        var descriptors: [MeshDescriptor] = []
        var materials: [any RealityKit.Material] = []
        for part in FlameMascot.parts {
            var descriptor = MeshDescriptor(name: part.name)
            descriptor.positions = MeshBuffers.Positions(part.positions)
            descriptor.normals = MeshBuffers.Normals(part.normals)
            descriptor.primitives = .triangles(part.indices)
            descriptor.materials = .allFaces(UInt32(materials.count))
            descriptors.append(descriptor)
            materials.append(UnlitMaterial(color: colour(part.paint)))
        }
        let mesh = (try? MeshResource.generate(from: descriptors)) ?? .generateSphere(radius: FlameMascot.radius)
        let model = ModelEntity(mesh: mesh, materials: materials)
        model.name = "Original flame driver"
        return model
    }

    static let ride: Float = 0.25

    private static func bullpenCart(_ h: BullpenCartParameters) -> ModelEntity {
        let w = Float(h.wheelSide.double) * 2 + 0.1, centre = Float(h.wheelHeight.double) + ride
        let length = Float((h.wheelBack + h.wheelFront).double) + 1.9
        let chassis = box(w, 0.5, length, primer)
        let cabin = box(w * 0.86, 0.48, length * 0.45, .init(red: 0.45, green: 0.12, blue: 0.12, alpha: 1))
        cabin.name = "Cabin"
        cabin.position = SIMD3(0, 0.49, 0.15)
        chassis.addChild(cabin)
        let glass = box(w * 0.88, 0.3, length * 0.4, .init(red: 0.2, green: 0.25, blue: 0.3, alpha: 1))
        glass.position = SIMD3(0, 0.52, 0.15)
        chassis.addChild(glass)
        let door = box(0.03, 0.42, 1.0, .systemTeal)
        door.position = SIMD3(w / 2 + 0.01, 0.02, 0.1)
        chassis.addChild(door)
        for z in [-length / 2 - 0.05, length / 2 + 0.05] {
            let bumper = box(w * 1.02, 0.12, 0.12, .lightGray, metal: true)
            bumper.position = SIMD3(0, -0.12, z)
            chassis.addChild(bumper)
        }
        for x in [-Float(h.pipeSide.double), Float(h.pipeSide.double)] {
            let pipe = ModelEntity(mesh: .generateCylinder(height: 0.4, radius: 0.06), materials: [SimpleMaterial(color: .darkGray, isMetallic: true)])
            pipe.orientation = simd_quatf(angle: .pi / 2, axis: SIMD3(1, 0, 0))
            pipe.position = SIMD3(x, Float(h.pipeHeight.double) - centre, Float(h.pipeBack.double) - 0.2)
            chassis.addChild(pipe)
        }
        let ring = ModelEntity(mesh: .generateCylinder(height: 0.3, radius: 0.4), materials: [SimpleMaterial(color: .darkGray, isMetallic: true)])
        ring.position = SIMD3(0, 0.88, 0)
        chassis.addChild(ring)
        return chassis
    }

    func build(game: StadiumGame, context: PortraitContext) {
        guard !built else { return }
        built = true
        let p = game.parameters
        root.addChild(venue.root)
        people.build(figures: game.figures, context: context)
        root.addChild(people.root)
        phone = Self.box(Look.phoneBox.x, Look.phoneBox.y, Look.phoneBox.z, Self.colour(Look.phone))
        phone.isEnabled = false
        root.addChild(phone)
        let h = p.ride.bullpenCart
        root.addChild(cartAssembly)
        cartFitting = FieldGeometry.fitting(p, skin: nil)
        body = Self.bullpenCart(h)
        cartAssembly.addChild(body)
        for _ in Wheel.allCases {
            let wheel = ModelEntity(mesh: .generateCylinder(height: 0.26, radius: Float(h.wheelRadius.double)),
                                    materials: [SimpleMaterial(color: .init(white: 0.08, alpha: 1), isMetallic: false)])
            wheel.name = "Wheel"
            let hub = ModelEntity(mesh: .generateCylinder(height: 0.28, radius: Float(h.wheelRadius.double) * 0.45),
                                  materials: [SimpleMaterial(color: .lightGray, isMetallic: true)])
            hub.name = "Hub"
            wheel.addChild(hub)
            // A spoke across the hub makes the roll visible; the cylinder's own axis is the axle.
            let r = Float(h.wheelRadius.double)
            let spoke = ModelEntity(mesh: .generateBox(width: r * 1.7, height: 0.3, depth: r * 0.22),
                                    materials: [SimpleMaterial(color: .white, isMetallic: false)])
            spoke.name = "Spoke"
            hub.addChild(spoke)
            wheels.append(wheel)
            cartAssembly.addChild(wheel)
        }
        turret = Self.box(0.6, 0.4, 0.7, .darkGray, metal: true)
        cartAssembly.addChild(turret)
        for _ in 0..<4 {
            let part = ModelEntity()
            part.isEnabled = false
            fitting.append(part)
            cartAssembly.addChild(part)
        }
        barrel = Self.box(0.2, 0.2, 1.0, .systemYellow, metal: true)
        barrel.position = SIMD3(0, 0.1, -0.55)
        turret.addChild(barrel)
        driverFlame = Self.flame()
        cartAssembly.addChild(driverFlame)
        whaley = Self.whale()
        cartAssembly.addChild(whaley.entity)
        let sphere = MeshResource.generateSphere(radius: 1)
        let water = UnlitMaterial(color: .init(red: 0.08, green: 0.55, blue: 1, alpha: 1))
        for _ in 0..<WaterArtwork.dropCount {
            let drop = ModelEntity(mesh: sphere, materials: [water])
            drop.isEnabled = false
            root.addChild(drop)
            waterDrops.append(drop)
        }
        baseball = Self.ball(FieldCast.worldBall, .white)
        root.addChild(baseball)
        r1Models = (body.model, wheels.map { $0.model }, turret.model, barrel.model)
        r1Props = (baseball.model, phone.model)
        cartDetail.name = "Cart fine paint"
        cartDetail.isEnabled = false
        body.addChild(cartDetail)
        // Match PinholeCamera's vertical field of view.
        camera.camera.fieldOfViewOrientation = .vertical
        camera.camera.fieldOfViewInDegrees = 60
        root.addChild(camera)
        sun.light.intensity = 4000
        sun.look(at: SceneMapping.scene(x: 0, y: 0, z: 45), from: SceneMapping.scene(x: 40, y: 90, z: -30), relativeTo: nil)
        root.addChild(sun)
    }

    func mirror(game: StadiumGame, snapshot s: StadiumSnapshot, moments: SceneMoments, spray: WaterSpray?, context: PortraitContext) {
        let p = game.parameters
        venue.mirror(game: game, context: context)
        people.mirror(snapshot: s, context: context)
        mirrorPhone(game: game, snapshot: s, context: context)
        mirrorCartLook(context.skin, parameters: p)
        let c = s.car
        let heading = SceneMapping.orientation(headingTurns: c.heading.double)
        // Chapter 28: the shell on the plane through its four lifted hubs, the driver in its cabin, the dish and Whaley
        // where the core aims from, and the fitting's strut joining them.
        let pose = RideRig.cartPose(s, parameters: p, fitting: cartFitting)
        let shell = simd_quatf(simd_float3x3(columns: (pose.right, pose.up, pose.aft)))
        body.position = pose.body
        body.orientation = shell
        for (k, wheel) in Wheel.allCases.enumerated() where k < wheels.count && k < pose.wheels.count {
            wheels[k].position = pose.wheels[k]
            // Roll about the axle from signed travel along the heading, each wheel keeping its own lift.
            let roll: Float = k < context.presenter.wheels.roll.count ? context.presenter.wheels.roll[k] : 0
            let spin = simd_quatf(angle: roll, axis: SIMD3<Float>(1, 0, 0))
            if constructedRide {
                let outward = wheel.isLeft ? simd_quatf(angle: .pi, axis: SIMD3<Float>(0, 1, 0)) : simd_quatf(angle: 0, axis: SIMD3<Float>(0, 1, 0))
                wheels[k].orientation = heading * spin * outward
            } else {
                wheels[k].orientation = heading * spin * simd_quatf(angle: .pi / 2, axis: SIMD3<Float>(0, 0, 1))
            }
        }
        turret.position = pose.turret
        turret.orientation = SceneMapping.orientation(headingTurns: s.turret.double)
        barrel.orientation = simd_quatf(angle: RideRig.barrelPitch(s, parameters: p, figures: game.figures), axis: SIMD3(1, 0, 0))
        driverFlame.position = pose.driver
        driverFlame.orientation = shell * simd_quatf(angle: FlameMascot.roll(at: s.tick), axis: SIMD3<Float>(0, 0, -1))
        mirrorFitting(pose, turret: s.turret.double, car: c.heading.double)
        // Whaley sits in the dish's cradle, which keeps the logical place with the dish.
        let g = SceneMapping.forward(headingTurns: s.turret.double)
        let whaleyPosition = SceneMapping.scene(x: c.x.double - g.x * 0.6, y: p.muzzleHeight.double + 0.3, z: c.z.double - g.z * 0.6)
        let aim = RideRig.whaleyAimTarget(s, parameters: p, figures: game.figures, flight: moments.flight)
        whaley.apply(WhaleyMotion.pose(origin: whaleyPosition, headingTurns: c.heading.double,
                                      target: aim, spray: spray, tick: s.tick, beatPhase: s.ride.beatPhase))
        let opacity = RideRig.bullpenCartOpacity(s)
        if abs(opacity - bullpenCartOpacity) > 0.002 {
            bullpenCartOpacity = opacity
            // Once, on the assembly: the shell, its glazing and highlights, the wheels, both occupants and the mount.
            cartAssembly.components.set(OpacityComponent(opacity: Float(opacity)))
        }
        // One ball for both views: the core's, riding in the selected glove after a catch (chapter 25).
        baseball.position = context.field.ballPosition(s, skin: context.skin)
    }

    /// The service fitting: the turntable rides the deck's race and turns with the turret; the strut's stages lie
    /// along the line from the deck's pivot to the bearing's, the middle stage centred between the other two.
    private func mirrorFitting(_ pose: CartPose, turret: Double, car: Double) {
        guard fitting.count == 4, fitting[0].isEnabled else { return }
        let shell = simd_quatf(simd_float3x3(columns: (pose.right, pose.up, pose.aft)))
        fitting[0].position = pose.race
        fitting[0].orientation = shell * simd_quatf(angle: Float(-(turret - car) * 2 * Double.pi), axis: SIMD3<Float>(0, 1, 0))
        let strut = pose.strut
        let along = simd_quatf(from: SIMD3<Float>(0, 1, 0), to: strut.axis)
        let starts = RideRig.strutStages(pose, fitting: cartFitting)
        for k in 0..<3 {
            // The upper tube's frame sits at the upper pivot and extends down from it.
            fitting[k + 1].position = k == 2 ? pose.upper : pose.lower + strut.axis * starts[k]
            fitting[k + 1].orientation = along
        }
    }

    /// The cart's panels and wheels in the package's colours; the occupants keep their own services.
    private func mirrorCartLook(_ skin: ResolvedSkin?, parameters p: StadiumParameters) {
        guard cartSkin != .some(skin?.digest) else { return }
        cartSkin = .some(skin?.digest)
        mirrorDaylight(ConstructedStyle(skin).venue)
        defer { mirrorPropLook(skin) }
        if ConstructedStyle(skin).ride {
            applyConstructedCart(skin, parameters: p)
            return
        }
        restoreRevisionOneCart()
        let bodyPaint = skin?.recipe(.rideVehicle)?.color("body", Paint(0.42, 0.43, 0.4)) ?? Paint(0.42, 0.43, 0.4)
        let cabinPaint = skin?.recipe(.rideVehicle)?.color("cabin", Paint(0.45, 0.12, 0.12)) ?? Paint(0.45, 0.12, 0.12)
        let tyre = skin?.recipe(.rideWheel)?.color("tyre", Paint(0.08, 0.08, 0.08)) ?? Paint(0.08, 0.08, 0.08)
        let hub = skin?.recipe(.rideWheel)?.color("hub", Paint(0.75, 0.75, 0.75)) ?? Paint(0.75, 0.75, 0.75)
        body.model?.materials = [SimpleMaterial(color: Self.colour(bodyPaint), isMetallic: false)]
        if let cabin = body.children.first(where: { $0.name == "Cabin" }) as? ModelEntity {
            cabin.model?.materials = [SimpleMaterial(color: Self.colour(cabinPaint), isMetallic: false)]
        }
        for wheel in wheels {
            wheel.model?.materials = [SimpleMaterial(color: Self.colour(tyre), isMetallic: false)]
            if let h = wheel.children.first(where: { $0.name == "Hub" }) as? ModelEntity {
                h.model?.materials = [SimpleMaterial(color: Self.colour(hub), isMetallic: true)]
            }
        }
    }

    /// The ball and the phone shell: the library's for Field r2 (chapter 18), the Revision 1 shapes otherwise.
    private func mirrorPropLook(_ skin: ResolvedSkin?) {
        if ConstructedStyle(skin).props {
            // One ball in the world, watched closely through a pitch: a smoother sphere than the small props.
            if let ball = ConstructedModels.component(FieldGeometry.prop(.ball, skin: skin, rings: 10, segments: 16), name: "Ball") {
                baseball.model = ball
            }
            if let shell = ConstructedModels.component(FieldGeometry.prop(.phone, skin: skin), name: "Phone") { phone.model = shell }
            return
        }
        if let r1 = r1Props {
            baseball.model = r1.ball
            phone.model = r1.phone
        }
        baseball.model?.materials = [SimpleMaterial(color: Self.colour(skin?.recipe(.propBall)?.color("leather", Look.white) ?? Look.white),
                                                    isMetallic: false)]
    }

    /// Field r2 daylight comes from high on the first-base side of the outfield and throws shadows toward the
    /// opposite stands (chapter 15); other packages keep the Revision 1 light.
    private func mirrorDaylight(_ constructed: Bool) {
        guard constructedLight != constructed else { return }
        constructedLight = constructed
        let centre = SceneMapping.scene(x: 0, y: 0, z: 45)
        if constructed {
            sun.light.intensity = 3600
            sun.look(at: centre, from: SceneMapping.scene(x: 62, y: 118, z: 112), relativeTo: nil)
            sun.shadow = DirectionalLightComponent.Shadow(maximumDistance: 180, depthBias: 3)
        } else {
            sun.light.intensity = 4000
            sun.look(at: centre, from: SceneMapping.scene(x: 40, y: 90, z: -30), relativeTo: nil)
            sun.shadow = nil
        }
    }

    /// Field r2: body, wheels, mount and barrel from the library; the Revision 1 parts under the body are hidden.
    private func applyConstructedCart(_ skin: ResolvedSkin?, parameters p: StadiumParameters) {
        constructedRide = true
        let car = FieldGeometry.car(p, skin: skin)
        cartLength = max(0.5, FieldGeometry.extent(car))
        if let model = ConstructedModels.component(car, name: "Cart") { body.model = model }
        for child in body.children where child !== cartDetail { child.isEnabled = false }
        cartDetail.model = ConstructedModels.component(FieldGeometry.carDetail(p, skin: skin), name: "Cart fine paint")
        let wheel = ConstructedModels.component(FieldGeometry.wheel(p, skin: skin), name: "Wheel")
        for w in wheels {
            if let wheel { w.model = wheel }
            for child in w.children { child.isEnabled = false }
        }
        if let mount = ConstructedModels.component(FieldGeometry.mount(p, skin: skin, part: 0), name: "Delivery mount") { turret.model = mount }
        if let tube = ConstructedModels.component(FieldGeometry.mount(p, skin: skin, part: 1), name: "Barrel") { barrel.model = tube }
        cartFitting = FieldGeometry.fitting(p, skin: skin)
        for (k, name) in ["Fitting turntable", "Fitting sleeve", "Fitting middle stage", "Fitting tube"].enumerated() where k < fitting.count {
            fitting[k].model = ConstructedModels.component(FieldGeometry.mount(p, skin: skin, part: k + 2), name: name)
            fitting[k].isEnabled = fitting[k].model != nil
        }
    }

    private func restoreRevisionOneCart() {
        guard constructedRide, let r1 = r1Models else { return }
        constructedRide = false
        body.model = r1.body
        for child in body.children { child.isEnabled = child !== cartDetail }
        cartDetail.isEnabled = false
        for (k, w) in wheels.enumerated() {
            if k < r1.wheels.count { w.model = r1.wheels[k] }
            for child in w.children { child.isEnabled = true }
        }
        turret.model = r1.turret
        barrel.model = r1.barrel
        for part in fitting { part.isEnabled = false }
    }

    // The phone sits in the phone visitor's hands; the hands themselves are part of the person.
    private func mirrorPhone(game: StadiumGame, snapshot s: StadiumSnapshot, context: PortraitContext) {
        guard let on = s.ride.interlude.on, RideRig.onHisPhone(s, figure: on.fan), game.figures.indices.contains(on.fan) else {
            phone.isEnabled = false
            return
        }
        // Field's phone lies on the visitor's palms (chapter 23, L07); Shapes keeps the legacy hold.
        if let depicted = context.depiction(on.fan, snapshot: s), depicted.person.variant.figure.style == .rounded {
            let hold = FigureAnchoring.phoneHold(depicted.person.model)
            let f = depicted.frame
            phone.isEnabled = true
            phone.position = f.world(hold.centre)
            phone.orientation = simd_quatf(simd_float3x3(columns: (f.direction(hold.ax), f.direction(hold.ay), f.direction(hold.az))))
            return
        }
        let pose = RideRig.lookingDown(RideRig.pose(game.figures[on.fan], state: .seated))
        let held = RideRig.phoneInHand(pose)
        phone.isEnabled = true
        phone.position = held.phone
        phone.orientation = simd_quatf(angle: -RideRig.phoneTilt, axis: pose.side) * simd_quatf(from: SIMD3(0, 0, -1), to: pose.forward)
    }

    /// Point the camera and settle every distance treatment for a picture `displayPixels` physical pixels tall.
    func place(_ pinhole: PinholeCamera, displayPixels: Float = DetailBands.referenceDisplayPixels) {
        camera.camera.fieldOfViewInDegrees = pinhole.fieldOfViewDegrees
        camera.look(at: pinhole.target, from: pinhole.position, relativeTo: nil)
        people.place(pinhole, displayPixels: displayPixels)
        // The insignia crescents and detached drops are the first detail to go (chapter 16), from the fine band down.
        let size = DetailBands.pixels(length: cartLength, distance: simd_distance(pinhole.position, body.position(relativeTo: nil)),
                                      fieldOfViewDegrees: pinhole.fieldOfViewDegrees, displayPixels: displayPixels)
        let near = cartDetailSwitch.update(pixels: size)
        cartDetail.isEnabled = constructedRide && near
    }

    func mirrorWater(_ spray: WaterSpray?, tick: Int, camera pinhole: PinholeCamera) {
        for drop in waterDrops { drop.isEnabled = false }
        guard let spray else { return }
        let origin = whaley.entity.convert(position: WhaleyMascot.blowhole + SIMD3<Float>(0, 0.012, 0), to: nil)
        for pose in WaterArtwork.drops(spray: spray, tick: tick, origin: origin, camera: pinhole) {
            let drop = waterDrops[pose.slot]
            drop.position = pose.position
            drop.scale = pose.radii
            drop.orientation = simd_quatf(from: SIMD3<Float>(0, 1, 0), to: pose.direction)
            drop.isEnabled = true
        }
    }
}

// Read observation here so the UIKit scene and SwiftUI overlays receive the same snapshot.
struct RideSceneView: View {
    let session: StadiumSession
    let readiness: StadiumSceneReadiness
    let onSceneReady: () -> Void

    var body: some View {
        StadiumSceneHost(game: session.game, snapshot: session.snapshot, camera: session.camera,
                         moments: SceneMoments(flight: session.lastFlight), portraits: session.portraitContext,
                         readiness: readiness, onSceneReady: onSceneReady)
    }
}

// Use the normal non-AR renderer. The launch cover is a separate SwiftUI shape,
// and no WaterLens postprocess callback is installed.
private struct StadiumSceneHost: UIViewRepresentable {
    let game: StadiumGame
    let snapshot: StadiumSnapshot
    let camera: PinholeCamera
    let moments: SceneMoments
    let portraits: PortraitContext
    let readiness: StadiumSceneReadiness
    let onSceneReady: () -> Void

    @MainActor
    final class Coordinator {
        let entities = StadiumEntities()
        private let readiness: StadiumSceneReadiness
        private var token: UUID?
        private var frames: Cancellable?
        private var sawFrame = false
        var onSceneReady: () -> Void

        init(readiness: StadiumSceneReadiness, onSceneReady: @escaping () -> Void) {
            self.readiness = readiness
            self.onSceneReady = onSceneReady
        }

        func awaitSceneFrames(in view: ARView) {
            cancelReadiness()
            let token = readiness.begin()
            self.token = token
            frames = view.scene.subscribe(to: SceneEvents.Update.self) { [weak self, weak view] _ in
                Task { @MainActor [weak self, weak view] in
                    guard let self, let view, self.token == token else { return }
                    guard self.entities.built, view.window != nil, view.bounds.width > 0, view.bounds.height > 0 else {
                        self.sawFrame = false
                        return
                    }
                    // These are real RealityKit frame updates after population and
                    // layout, not a timed launch delay. They do not certify that
                    // the GPU has presented a particular pixel on the display.
                    guard self.sawFrame else { self.sawFrame = true; return }
                    let current = self.readiness.finish(token)
                    self.cancelReadiness()
                    if current { self.onSceneReady() }
                }
            }
        }

        func cancelReadiness() {
            if let token { readiness.cancel(token) }
            token = nil
            frames?.cancel()
            frames = nil
            sawFrame = false
        }
    }

    func makeCoordinator() -> Coordinator { Coordinator(readiness: readiness, onSceneReady: onSceneReady) }

    func makeUIView(context: Context) -> ARView {
        let view = ARView(frame: .zero, cameraMode: .nonAR, automaticallyConfigureSession: false)
        view.environment.background = .color(.black)
        view.renderOptions.formUnion([.disableMotionBlur, .disableDepthOfField, .disableCameraGrain])
        // The overlay owns input and accessibility.
        view.isUserInteractionEnabled = false
        view.accessibilityElementsHidden = true
        let anchor = AnchorEntity(world: .zero)
        context.coordinator.entities.build(game: game, context: portraits)
        anchor.addChild(context.coordinator.entities.root)
        view.scene.addAnchor(anchor)
        refresh(view, coordinator: context.coordinator)
        context.coordinator.awaitSceneFrames(in: view)
        return view
    }

    func updateUIView(_ view: ARView, context: Context) {
        context.coordinator.onSceneReady = onSceneReady
        refresh(view, coordinator: context.coordinator)
    }

    private func refresh(_ view: ARView, coordinator: Coordinator) {
        // Activities and cannon fire hide the spray while its core clock continues, preventing a restart on return.
        let firing = moments.flight.map { CannonArtwork.activeAge(for: $0, at: snapshot.tick) != nil } ?? false
        let spray = RideRig.sprayShown(snapshot, firing: firing)
        // Update the mascot pose before converting its blowhole into the jet's world-space origin.
        coordinator.entities.mirror(game: game, snapshot: snapshot, moments: moments, spray: spray, context: portraits)
        // Distance treatments judge sizes in physical display pixels (chapter 19).
        let scale = view.traitCollection.displayScale > 0 ? view.traitCollection.displayScale : 3
        let pixels = Float(view.bounds.height * scale)
        coordinator.entities.place(camera, displayPixels: pixels > 0 ? pixels : DetailBands.referenceDisplayPixels)
        coordinator.entities.mirrorWater(spray, tick: snapshot.tick, camera: camera)
    }

    static func dismantleUIView(_ view: ARView, coordinator: Coordinator) {
        coordinator.cancelReadiness()
        view.scene.anchors.removeAll()
    }
}
#endif
