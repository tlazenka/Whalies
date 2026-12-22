import Foundation
#if canImport(simd)
import simd
#endif
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame

extension Look {
    static let teal = Paint(0.19, 0.69, 0.78)
    static let white = Paint(1, 1, 1)
    static let red = Paint(1, 0.231, 0.188)
    static let black = Paint(0.08, 0.08, 0.08)
    static let legs = Paint(0.75, 0.75, 0.75)
    static let field = Paint(0.24, 0.52, 0.24)
    static let dirt = Paint(0.62, 0.47, 0.33)

    // Enlarge the ball and its glow so they remain visible on the Jumbotron.
    static let baseball: Float = 0.2
    static let ballGlow: Float = 0.5
    static let dirtReach: Float = 5
}

extension RideRig {

    private struct Shot {
        let cam: PinholeCamera
        let size = RideRig.crewSize
        let tanHalf: Float
        var pieces: [CrewShot.Piece] = []

        init(_ cam: PinholeCamera) {
            self.cam = cam
            tanHalf = Float(tan(Double(cam.fieldOfViewDegrees) * Double.pi / 360))
        }

        static let level = (x: SIMD3<Float>(1, 0, 0), y: SIMD3<Float>(0, 1, 0), z: SIMD3<Float>(0, 0, 1))

        mutating func box(_ part: CrewShot.Part, at c: SIMD3<Float>, axes a: (x: SIMD3<Float>, y: SIMD3<Float>, z: SIMD3<Float>) = Shot.level,
                          half h: SIMD3<Float>, paint: Paint, bias: Float = 0) {
            let x = a.x * h.x, y = a.y * h.y, z = a.z * h.z
            for (out, u, v) in [(x, y, z), (-x, y, z), (y, x, z), (-y, x, z), (z, x, y), (-z, x, y)] {
                let mid = c + out, n = simd_normalize(out)
                guard simd_dot(n, cam.position - mid) > 0 else { continue }
                let onPicture = [mid + u + v, mid - u + v, mid - u - v, mid + u - v].compactMap { cam.project($0, viewSize: size) }
                guard onPicture.count == 4 else { continue }
                pieces.append(CrewShot.Piece(part: part, points: onPicture, radius: 0, paint: paint,
                                             light: Look.light(n, toward: cam.position - mid), depth: simd_length(mid - cam.position) - bias))
            }
        }

        mutating func ball(_ part: CrewShot.Part, at c: SIMD3<Float>, radius r: Float, paint: Paint, depth: Float? = nil) {
            let ahead = simd_dot(c - cam.position, cam.forward)
            guard ahead > 0.05, let q = cam.project(c, viewSize: size) else { return }
            pieces.append(CrewShot.Piece(part: part, points: [q], radius: r * size.y / 2 / (ahead * tanHalf), paint: paint, light: 1,
                                         depth: depth ?? simd_length(c - cam.position) - r))
        }

        mutating func fan(_ p: FanPose, figure: Int) {
            box(.torso, at: p.torso, axes: p.torsoAxes, half: Look.torso / 2, paint: Look.shirt(figure))
            ball(.head, at: p.head, radius: Look.head, paint: Look.skin)
            if let hand = p.hand { ball(.hand, at: hand, radius: Look.hand, paint: Look.skin) }
        }

        var sorted: [CrewShot.Piece] { pieces.sorted { $0.depth > $1.depth } }
    }

    /// Field coverage: the same participants, teams, equipment, wear and ball as the world.
    /// `program` names the camera for the display's detail switches: a cut to another program starts them afresh.
    private static func field(_ s: StadiumSnapshot, context c: PortraitContext, through cam: PinholeCamera, program: Int) -> Shot {
        var shot = Shot(cam)
        let p = Projector(cam)
        c.feedDetail?.begin(program)
        // Sizes on the display's smaller rendition, in physical pixels (chapter 19, DD-K2).
        let display = RideRig.crewSize.y * DetailBands.feedScale
        let height = Float(FieldGeometry.adultHeight(c.skin))
        for i in c.field.athletes.indices where c.field.isVisible(i, snapshot: s) {
            let state = c.field.state(i, snapshot: s)
            let person = c.field.depiction(i, state: state)
            let frame = c.field.frame(i, state: state)
            // The same number and cap device as the world, from the same band, judged on the display.
            let size = DetailBands.pixels(length: height, distance: simd_length(frame.origin - cam.position),
                                          fieldOfViewDegrees: cam.fieldOfViewDegrees, displayPixels: display)
            let legible = c.feedDetail?.update(i, pixels: size) ?? (size >= DetailBands.fine)
            let kit = c.field.equipment(i, person, skin: c.skin) + (legible ? c.field.marks(i, person) : [])
            shot.pieces += PortraitDrawing.person(person, frame: frame, through: p, support: kit, as: .athlete).map { piece in
                var owned = piece
                owned.athlete = i
                return owned
            }
        }
        shot.pieces += wearPieces(c.presenter.wear, near: cam.target, context: c, through: p)
        // The world's ball: the core's, riding in the selected glove after a catch (chapter 25).
        let ball = c.field.ballPosition(s, skin: c.skin)
        let depth = simd_length(ball - cam.position) - Look.baseball
        shot.ball(.glow, at: ball, radius: Look.ballGlow, paint: c.ballPaint, depth: depth + 0.001)
        shot.ball(.ball, at: ball, radius: Look.baseball, paint: c.ballPaint, depth: depth)
        if ConstructedStyle(c.skin).props {
            // Broad seam arcs belong to the middle band; under it the ball keeps its silhouette alone.
            let size = DetailBands.pixels(length: 2 * Look.baseball, distance: simd_length(ball - cam.position),
                                          fieldOfViewDegrees: cam.fieldOfViewDegrees, displayPixels: display)
            let seams = c.feedDetail?.update(FeedDetail.ballSeams, pixels: size, cutoff: DetailBands.coarse) ?? (size >= DetailBands.coarse)
            if seams { shot.pieces += seamPieces(on: ball, context: c, through: p, depth: depth) }
        }
        return shot
    }

    /// Field r2's seams on the broadcast ball (chapter 18): the library's seam links scaled to the enlarged display ball,
    /// on the hemisphere facing the camera, as broad arcs without stitches (chapter 19's middle band).
    private static func seamPieces(on centre: SIMD3<Float>, context c: PortraitContext, through p: Projector, depth: Float) -> [CrewShot.Piece] {
        let toward: SIMD3<Float> = simd_normalize(p.camera.position - centre)
        var pieces: [CrewShot.Piece] = []
        for part in FieldGeometry.propParts(.ball, skin: c.skin, unit: Double(Look.baseball) / 11.5, detail: 1) where part.name.hasSuffix("~") {
            guard simd_dot(simd_normalize(part.centre), toward) > 0.2,
                  let outline = p.ellipsoid(centre + part.centre, part.ax, part.ay, part.az, part.radii, segments: 8) else { continue }
            pieces.append(CrewShot.Piece(part: .trace, points: outline, radius: 0, paint: part.paint, light: 1, depth: depth - 0.002))
        }
        return pieces
    }

    /// Worn turf near what the camera looks at, flat on the ground under everything standing on it.
    static func wearPieces(_ wear: TurfWear, near target: SIMD3<Float>, radius: Float = 14, context c: PortraitContext,
                           through p: Projector) -> [CrewShot.Piece] {
        let worn = c.skin?.recipe(.effectWear)?.color("worn", Paint(0.45, 0.4, 0.22)) ?? Paint(0.45, 0.4, 0.22)
        let centre = SceneMapping.stadium(target)
        var pieces: [CrewShot.Piece] = []
        let half = Float(TurfWear.cell / 2)
        for (cell, level) in wear.levels {
            let (x, z) = TurfWear.centre(cell)
            guard abs(x - centre.x) < Double(radius), abs(z - centre.z) < Double(radius), let stage = TurfWear.stage(level) else { continue }
            let mid = SceneMapping.scene(x: x, y: 0.012, z: z)
            let corners = [SIMD3<Float>(-half, 0, -half), SIMD3<Float>(half, 0, -half), SIMD3<Float>(half, 0, half), SIMD3<Float>(-half, 0, half)]
            let points = corners.compactMap { p.point(mid + $0) }
            guard points.count == 4 else { continue }
            pieces.append(CrewShot.Piece(part: .wear, points: points, radius: 0, paint: TurfWear.paint(stage, worn: worn), light: 1,
                                         depth: p.depth(mid) + 50))
        }
        return pieces
    }

    static func standsRow(_ point: Vec3, parameters p: StadiumParameters) -> Int? {
        let centre = p.stands.centre
        let dx = point.x.double - centre.x.double, dz = point.z.double - centre.z.double
        let radius = (dx * dx + dz * dz).squareRoot()
        guard radius >= p.ride.pitcher.wallRadius.double else { return nil }
        var row = 0
        for (k, r) in p.stands.rows.enumerated() where radius >= r.radius.double { row = k }
        return row
    }

    static func ballShot(_ s: StadiumSnapshot, context c: PortraitContext) -> CrewShot {
        let p = c.parameters
        let cam = Cameras.crewBall(s)
        var shot = field(s, context: c, through: cam, program: 0)
        let pos = s.ride.pitcher.ball.pos
        let ball = SceneMapping.scene(pos)
        var backdrop = Look.field
        if let row = standsRow(pos, parameters: p) {
            backdrop = Look.tiers[min(row, Look.tiers.count - 1)].lit(0.8)
            let projector = Projector(cam)
            for (k, f) in c.figures.enumerated() where k < s.crowd.states.count && simd_length(SceneMapping.scene(f.torso) - ball) < 4 {
                if let depicted = c.depiction(k, snapshot: s) {
                    shot.pieces += PortraitDrawing.person(depicted.person, frame: depicted.frame, through: projector,
                                                          support: c.support(depicted.person))
                } else {
                    shot.fan(pose(f, state: s.crowd.states[k]), figure: k)
                }
            }
        } else {
            let mound = SceneMapping.scene(x: SceneMapping.mound.x, y: 0, z: SceneMapping.mound.z), plate = SIMD3<Float>(0, 0, 0)
            let flat = SIMD3<Float>(ball.x, 0, ball.z)
            if simd_length(flat - mound) < Look.dirtReach || simd_length(flat - plate) < Look.dirtReach { backdrop = Look.dirt }
        }
        return CrewShot(backdrop: backdrop, pieces: shot.sorted, outline: c.outline)
    }

    static func pitcherShot(_ s: StadiumSnapshot, context c: PortraitContext) -> CrewShot {
        let shot = field(s, context: c, through: Cameras.crewPitcher(parameters: c.parameters), program: 1)
        return CrewShot(backdrop: Look.dirt, pieces: shot.sorted, outline: c.outline)
    }

    enum InfieldCut: Int, CaseIterable, Equatable {
        case mound, plate, first, second, third

        func target(parameters p: StadiumParameters) -> SIMD3<Float> {
            switch self {
            case .mound:
                let pz = p.ride.pitcher
                return SceneMapping.scene(pz.point(pz.middle))
            case .plate: return SceneMapping.scene(x: -0.3, y: 0.85, z: -0.3)
            case .first: return SceneMapping.scene(x: 18.45, y: 1.0, z: 19.7)
            case .second: return SceneMapping.scene(x: 0, y: 1.0, z: 35.0)
            case .third: return SceneMapping.scene(x: -18.4, y: 1.0, z: 18.3)
            }
        }

        var pictureHeight: Float {
            switch self {
            case .mound, .plate: 3.5
            case .first, .third: 4.5
            case .second: 8
            }
        }
    }

    static let infieldCutTicks = 240

    // Use the simulation tick so replay selects the same broadcast cutaways.
    static func infieldCut(at tick: Int) -> InfieldCut {
        InfieldCut.allCases[(max(0, tick) / infieldCutTicks) % InfieldCut.allCases.count]
    }

    static func infieldShot(_ s: StadiumSnapshot, context c: PortraitContext) -> CrewShot {
        let cut = infieldCut(at: s.tick)
        let shot = field(s, context: c, through: Cameras.crewInfield(cut, parameters: c.parameters), program: 2 + cut.rawValue)
        return CrewShot(backdrop: Look.dirt, pieces: shot.sorted, outline: c.outline)
    }

}
