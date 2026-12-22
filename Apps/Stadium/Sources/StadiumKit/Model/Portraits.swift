// Close-ups for the stadium display, drawn from the same person, pose, expression, marks, items and
// cloud as the world. The frame scales back before it would crop the crown, cloud, hand or prop.

import Foundation
#if canImport(simd)
import simd
#endif
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame

/// Everything a view needs to depict people consistently at one tick.
struct PortraitContext {
    var parameters: StadiumParameters
    var figures: [Figure]
    var skin: ResolvedSkin?
    var cast: CrowdCast
    var presenter: StadiumPresenter
    var reducedMotion = false
    var venue = VenueLayout(groups: [], reservations: [])
    var field = FieldCast(athletes: [])
    /// The stadium display's detail switches, kept by the session between frames (nil: decide each frame alone).
    var feedDetail: FeedDetail?

    var headHeight: Float { Float(parameters.stands.headHeight.double) }

    var items: ItemArt {
        let r = skin?.recipe(.propHotDog)
        var art = ItemArt(style: r?.style ?? .rounded, bun: r?.color("bun", Paint(0.92, 0.67, 0.34)) ?? Paint(0.92, 0.67, 0.34),
                          filling: r?.color("filling", Paint(0.72, 0.22, 0.13)) ?? Paint(0.72, 0.22, 0.13),
                          stripe: r?.color("stripe", Paint(1, 0.84, 0.1)) ?? Paint(1, 0.84, 0.1))
        if ConstructedStyle(skin).props {
            art.constructed = [.hotDog: FieldGeometry.propParts(.hotDog, skin: skin), .bun: FieldGeometry.propParts(.bun, skin: skin),
                               .mustard: FieldGeometry.propParts(.mustard, skin: skin)]
        }
        return art
    }

    var markStyle: MarkStyle {
        let r = skin?.recipe(.effectResidue)
        return MarkStyle(style: r?.style ?? .rounded, ketchup: r?.color("ketchup", Paint(0.78, 0.1, 0.08)) ?? Paint(0.78, 0.1, 0.08),
                         mustard: r?.color("mustard", Paint(0.98, 0.78, 0.08)) ?? Paint(0.98, 0.78, 0.08),
                         streakAndDrops: r?.string("pattern", "") == "streak and drops")
    }

    var thoughtPalette: ThoughtPalette {
        let r = skin?.recipe(.signalThought)
        return ThoughtPalette(fill: r?.color("fill", ThoughtArtwork.paper) ?? ThoughtArtwork.paper,
                              ink: r?.color("ink", ThoughtArtwork.ink) ?? ThoughtArtwork.ink)
    }

    var thoughtStyle: SkinStyle { skin?.recipe(.signalThought)?.style ?? .rounded }

    func supportLook(_ a: Accommodation) -> SupportLook {
        guard let r = skin?.recipe(a == .wheelchair ? .supportWheelchair : .supportSeat) else { return .field }
        return SupportLook(style: r.style, frame: r.color("frame", SupportLook.field.frame), cushion: r.color("cushion", SupportLook.field.cushion),
                           tyre: r.color("tyre", SupportLook.field.tyre))
    }

    func support(_ d: PersonDepiction) -> [FigurePart] {
        if d.accommodation == .seat, ConstructedStyle(skin).venue { return SupportArt.constructedChair(d, look: supportLook(.seat)) }
        return SupportArt.parts(d, look: supportLook(d.accommodation))
    }

    /// The support drawn with a person in the world. With a constructed venue (Field r2) the chairs belong to the
    /// seating mesh, so only a wheelchair travels with its occupant.
    func worldSupport(_ d: PersonDepiction) -> [FigurePart] {
        if d.accommodation == .seat, ConstructedStyle(skin).venue { return [] }
        return support(d)
    }

    /// The close-up treatment's outline weight, bounded so a package cannot hide the drawing.
    var outline: Float { min(3, max(0.5, skin?.recipe(.displayPortrait)?.number("outline", 1) ?? 1)) }

    /// How far, in head heights, a Field phone visitor's wrists sit either side of the hold, so the palms take the phone's
    /// edges at every stature (chapter 23, L07).
    static let fieldPhoneSpread: Float = 0.2

    /// Where the left hand holds the collectible: in front of the chest, a little to the left, in figure space.
    static func collectibleTarget(_ b: FigureBuild) -> SIMD3<Float> {
        let h: Float = b.head
        return SIMD3<Float>(-0.25 * b.shoulders * b.headWidth, 0.2 * h + 0.55 * b.torso * h, -(0.35 * b.thigh * h + 0.55 * b.chest * h))
    }

    /// The pedestal sits in the holding palm, so the collectible can never float away from the hand.
    static func collectibleBase(_ person: PersonDepiction, frame: PersonFrame) -> SIMD3<Float> {
        frame.world(person.anchors.leftGrip + SIMD3<Float>(0, 0.025, 0))
    }

    /// The featured fan holds the collectible until a receiving pose frees the hand.
    func holdsCollectible(_ i: Int, snapshot s: StadiumSnapshot) -> Bool {
        guard let inc = RideRig.crewDoll(s), inc.figure == i, i < s.crowd.states.count else { return false }
        return s.crowd.states[i] != .catching && !RideRig.onHisPhone(s, figure: i)
    }

    /// Everything that decides a person's posed appearance; equal keys draw identical geometry.
    func key(_ i: Int, snapshot s: StadiumSnapshot) -> PersonKey? {
        guard let member = cast.member(i) else { return nil }
        let state = CrowdPerformance.state(of: i, snapshot: s, presenter: presenter, seed: parameters.seed)
        return PersonKey(variant: member.variant.id, accommodation: member.accommodation, state: state,
                         holding: state.pose == .seated && holdsCollectible(i, snapshot: s))
    }

    func frame(_ i: Int) -> PersonFrame? {
        guard figures.indices.contains(i), let member = cast.member(i) else { return nil }
        return PersonFrame.seated(figures[i], build: member.variant.figure.build, headHeight: headHeight, style: member.variant.figure.style)
    }

    /// One person as drawn for a key: the hands go to the phone or the collectible in figure-local space.
    func depiction(_ i: Int, key: PersonKey) -> PersonDepiction? {
        guard let member = cast.member(i), let frame = frame(i) else { return nil }
        let f = figures[i]
        var targets = HandTargets()
        if key.state.pose == .phone {
            let posed = RideRig.lookingDown(RideRig.pose(f, state: .seated))
            let held = RideRig.phoneInHand(posed)
            if member.variant.figure.style == .rounded {
                // Field's wrists go either side of the hold so the palms take the phone's edges; the phone then lies on
                // the palms wherever they arrive (FigureAnchoring.phoneHold, chapter 23).
                let spread: Float = Self.fieldPhoneSpread * member.variant.figure.build.head
                targets.right = frame.local(held.phone + posed.side * spread - SIMD3<Float>(0, 0.05, 0))
                targets.left = frame.local(held.phone - posed.side * spread - SIMD3<Float>(0, 0.05, 0))
            } else {
                targets.right = frame.local(held.hand)
                targets.left = frame.local(held.phone - posed.side * 0.06 - SIMD3<Float>(0, 0.05, 0))
            }
        } else if key.holding {
            targets.left = Self.collectibleTarget(member.variant.figure.build)
        }
        return PersonDepiction.seated(member.variant, accommodation: member.accommodation, state: key.state, headHeight: headHeight,
                                      targets: targets)
    }

    /// One person as drawn at this tick, with the frame that places it in the scene.
    func depiction(_ i: Int, snapshot s: StadiumSnapshot) -> (person: PersonDepiction, frame: PersonFrame)? {
        guard let key = key(i, snapshot: s), let person = depiction(i, key: key), let frame = frame(i) else { return nil }
        return (person, frame)
    }

    /// A decorative neighbour: seated at rest (happy, chapter 22), quiet and turned a little toward the group's member; a
    /// side-by-side repeat looks toward the member (chapter 24).
    func depiction(_ c: Companion) -> (person: PersonDepiction, frame: PersonFrame) {
        let person = PersonDepiction.seated(c.variant, accommodation: .seat, state: PersonState(pose: .seated, signal: .happy, gaze: c.gaze),
                                            headHeight: headHeight)
        let frame = PersonFrame.seated(c.seat, build: c.variant.figure.build, headHeight: headHeight, yaw: c.yaw, style: c.variant.figure.style)
        return (person, frame)
    }

    func group(of member: Int) -> SeatingGroup? { venue.groups.first { $0.member == member } }

    var ballPaint: Paint { skin?.recipe(.propBall)?.color("leather", Look.white) ?? Look.white }
}

struct PersonKey: Hashable, Sendable {
    var variant: String
    var accommodation: Accommodation
    var state: PersonState
    var holding: Bool
}

/// The collectible: an original miniature on a pedestal whose head turns on a collar joint, carrying its face, cap and
/// expression together. It wears its holder's resolved signal (chapter 26); the illumination cue lights the pedestal rim
/// (Field) or the head (Shapes).
enum CollectibleArt {
    /// The head's motion (chapter 26, DD-R3-3): the chapter 18 study, 0, 7, -3 and 0 degrees at 0, 4, 10 and 18 ticks
    /// after the hand lift, eased, then still. It replaces the Revision 1 bob, which slid the head off its collar, so
    /// there is one wobble source; it reads the simulation tick, so a cut never restarts it.
    static func tilt(ticksSinceLift t: Int) -> Float {
        let keys: [(tick: Int, degrees: Float)] = [(0, 0), (4, 7), (10, -3), (18, 0)]
        guard t > 0, t < 18 else { return 0 }
        for k in 0..<(keys.count - 1) where keys[k].tick <= t && t <= keys[k + 1].tick {
            var u = Float(t - keys[k].tick) / Float(keys[k + 1].tick - keys[k].tick)
            u = u * u * (3 - 2 * u)
            return (keys[k].degrees + (keys[k + 1].degrees - keys[k].degrees) * u) * .pi / 180
        }
        return 0
    }

    /// Where the head turns: the top of the collar for the constructed scorekeeper, the base of the neck otherwise.
    static func pivot(_ built: (body: [FigurePart], head: [FigurePart])?) -> SIMD3<Float> {
        if let built, let top = built.body.filter({ $0.name == "doll-collar" }).map({ $0.centre.y + $0.radii.y }).max() {
            return SIMD3<Float>(0, top, 0)
        }
        return SIMD3<Float>(0, 0.15, 0)
    }

    /// A point turned about the pivot by the tilt, about the back axis: the head leans toward a shoulder.
    static func turned(_ p: SIMD3<Float>, about pivot: SIMD3<Float>, by a: Float) -> SIMD3<Float> {
        let d: SIMD3<Float> = p - pivot
        let c: Float = cos(a), s: Float = sin(a)
        return pivot + SIMD3<Float>(d.x * c - d.y * s, d.x * s + d.y * c, d.z)
    }

    /// Field mouths sit on one face point whatever the signal (chapter 22); Shapes keeps its own.
    static func mouthShift(_ signal: FaceSignal, style: SkinStyle) -> Float {
        style == .rounded ? FieldFigures.mouthShift(signal) : 0
    }

    static func model(style: SkinStyle, body: Paint, head: Paint, cap: Paint, lit: Paint, signal: FaceSignal, tilt: Float,
                      isLit: Bool, built: (body: [FigurePart], head: [FigurePart])? = nil) -> FigureModel {
        if let built { return constructedModel(built, lit: lit, signal: signal, tilt: tilt, isLit: isLit) }
        let shape: FigurePart.Shape = style == .rounded ? .ellipsoid : .box
        let x = SIMD3<Float>(1, 0, 0), y = SIMD3<Float>(0, 1, 0), z = SIMD3<Float>(0, 0, 1)
        let pivot = Self.pivot(nil)
        let hx: SIMD3<Float> = turned(x, about: .zero, by: tilt), hy: SIMD3<Float> = turned(y, about: .zero, by: tilt)
        func p(_ name: String, _ c: SIMD3<Float>, _ r: SIMD3<Float>, _ paint: Paint, _ s: FigurePart.Shape) -> FigurePart {
            FigurePart(name: name, shape: s, centre: c, ax: x, ay: y, az: z, radii: r, paint: paint)
        }
        func q(_ name: String, _ c: SIMD3<Float>, _ r: SIMD3<Float>, _ paint: Paint, _ s: FigurePart.Shape) -> FigurePart {
            FigurePart(name: name, shape: s, centre: c, ax: hx, ay: hy, az: z, radii: r, paint: paint)
        }
        let headCentre: SIMD3<Float> = turned(SIMD3<Float>(0, 0.25, 0), about: pivot, by: tilt)
        let r: Float = 0.085
        var parts = [p("doll-base", SIMD3<Float>(0, 0.02, 0), SIMD3<Float>(0.07, 0.02, 0.07), cap, shape),
                     p("doll-body", SIMD3<Float>(0, 0.11, 0), SIMD3<Float>(0.05, 0.075, 0.04), body, shape),
                     q("doll-neck", turned(SIMD3<Float>(0, 0.18, 0), about: pivot, by: tilt), SIMD3<Float>(0.012, 0.03, 0.012), head, shape)]
        if isLit { parts.append(p("doll-glow", headCentre + SIMD3<Float>(0, 0, 0.02), SIMD3<Float>(repeating: r * 1.7), lit, .ellipsoid)) }
        parts.append(q("doll-head", headCentre, SIMD3<Float>(repeating: r), isLit ? lit : head, shape))
        parts.append(q("doll-cap", headCentre + hy * (r * 0.55) + z * (r * 0.1), SIMD3<Float>(r * 1.02, r * 0.5, r * 1.02), cap, shape))
        func face(_ u: Float, _ v: Float, _ lift: Float) -> SIMD3<Float> {
            let depth: Float = style == .rounded ? (max(0, 1 - u * u - v * v)).squareRoot() : 1
            return headCentre + hx * (u * r) + hy * (v * r) - z * (depth * r + lift)
        }
        let ink = Paint(0.06, 0.06, 0.08)
        for sx in [Float(-1), Float(1)] {
            parts.append(q("pupil", face(sx * 0.36, 0.12, 0), SIMD3<Float>(0.075 * r * 2, 0.094 * r * 2, 0.03 * r * 2), ink, shape))
        }
        let shift: Float = mouthShift(signal, style: style)
        var strips: [FaceStrip] = []
        for m in FaceArt.mouths(signal, style: style) {
            let lift: Float = m.fill == .tongue ? 0.003 : 0.002
            let paint: Paint = m.fill == .tongue ? Paint(0.88, 0.38, 0.48) : (m.fill == .open ? Paint(0.36, 0.1, 0.1) : ink)
            strips.append(FaceStrip(name: m.fill == .tongue ? "tongue" : "mouth", upper: m.upper.map { face($0.x, $0.y + shift, lift) },
                                    lower: m.lower.map { face($0.x, $0.y + shift, lift) }, paint: paint))
        }
        return FigureModel(parts: parts, face: strips)
    }

    /// Field r2 builds the scorekeeper from the library (chapter 18): its body (the pedestal rim lit or not) and head.
    static func constructed(_ skin: ResolvedSkin?, lit: Bool) -> (body: [FigurePart], head: [FigurePart])? {
        guard ConstructedStyle(skin).props else { return nil }
        return (FieldGeometry.propParts(.collectibleBody, skin: skin, lit: lit), FieldGeometry.propParts(.collectibleHead, skin: skin))
    }

    /// The constructed scorekeeper: the head, face, hair and cap turn together about the collar by the tilt, the eyes
    /// and mouth sit on its "doll-head" part, and the cue lights the pedestal rim (built lit) while the glow stays for
    /// close-ups. The head keeps its own colours when lit, so the expression stays readable.
    static func constructedModel(_ built: (body: [FigurePart], head: [FigurePart]), lit: Paint, signal: FaceSignal, tilt: Float,
                                 isLit: Bool) -> FigureModel {
        let pivot = Self.pivot(built)
        func turn(_ part: FigurePart) -> FigurePart {
            var moved = part
            moved.centre = turned(part.centre, about: pivot, by: tilt)
            moved.ax = turned(part.ax, about: .zero, by: tilt)
            moved.ay = turned(part.ay, about: .zero, by: tilt)
            moved.az = turned(part.az, about: .zero, by: tilt)
            return moved
        }
        // The body stays with the pedestal; the visible neck turns with the head.
        var parts: [FigurePart] = built.body.map { $0.name == "doll-neck" ? turn($0) : $0 }
        guard let skull = built.head.first(where: { $0.name == "doll-head" }) else { return FigureModel(parts: parts, face: []) }
        let x = SIMD3<Float>(1, 0, 0), y = SIMD3<Float>(0, 1, 0), z = SIMD3<Float>(0, 0, 1)
        let hx: SIMD3<Float> = turned(x, about: .zero, by: tilt), hy: SIMD3<Float> = turned(y, about: .zero, by: tilt)
        let centre: SIMD3<Float> = turned(skull.centre, about: pivot, by: tilt)
        let r: SIMD3<Float> = skull.radii
        if isLit {
            parts.append(FigurePart(name: "doll-glow", shape: .ellipsoid, centre: centre + SIMD3<Float>(0, 0, 0.02), ax: hx, ay: hy, az: z,
                                    radii: SIMD3<Float>(repeating: r.y * 1.7), paint: lit))
        }
        for part in built.head { parts.append(turn(part)) }
        func face(_ u: Float, _ v: Float, _ lift: Float) -> SIMD3<Float> {
            let depth: Float = (max(0, 1 - u * u - v * v)).squareRoot()
            return centre + hx * (u * r.x) + hy * (v * r.y) - z * (depth * r.z + lift)
        }
        let ink = Paint(0.06, 0.06, 0.08)
        for sx in [Float(-1), Float(1)] {
            parts.append(FigurePart(name: "pupil", shape: .ellipsoid, centre: face(sx * 0.36, 0.12, 0), ax: hx, ay: hy, az: z,
                                    radii: SIMD3<Float>(0.075 * r.x * 2, 0.094 * r.x * 2, 0.03 * r.x * 2), paint: ink))
        }
        let shift: Float = mouthShift(signal, style: .rounded)
        var strips: [FaceStrip] = []
        for m in FaceArt.mouths(signal, style: .rounded) {
            let lift: Float = m.fill == .tongue ? 0.003 : 0.002
            let paint: Paint = m.fill == .tongue ? Paint(0.88, 0.38, 0.48) : (m.fill == .open ? Paint(0.36, 0.1, 0.1) : ink)
            strips.append(FaceStrip(name: m.fill == .tongue ? "tongue" : "mouth", upper: m.upper.map { face($0.x, $0.y + shift, lift) },
                                    lower: m.lower.map { face($0.x, $0.y + shift, lift) }, paint: paint))
        }
        return FigureModel(parts: parts, face: strips)
    }

    static func art(_ skin: ResolvedSkin?) -> (style: SkinStyle, body: Paint, head: Paint, cap: Paint, lit: Paint) {
        let r = skin?.recipe(.propCollectible)
        return (r?.style ?? .rounded, r?.color("body", Paint(0.2, 0.45, 0.75)) ?? Paint(0.2, 0.45, 0.75),
                r?.color("head", Paint(0.96, 0.9, 0.82)) ?? Paint(0.96, 0.9, 0.82), r?.color("cap", Paint(0.85, 0.2, 0.2)) ?? Paint(0.85, 0.2, 0.2),
                r?.color("lit", Look.dollLit) ?? Look.dollLit)
    }
}

extension Cameras {
    /// Widen the field of view about the same target until every point fits inside the margin.
    static func portrait(_ base: PinholeCamera, keeping points: [SIMD3<Float>], margin: Float = 6) -> PinholeCamera {
        let size = RideRig.crewSize
        var worst: Float = 0
        for p in points {
            guard let q = base.project(p, viewSize: size) else { continue }
            let dx: Float = abs(q.x - size.x / 2) / (size.x / 2 - margin)
            let dy: Float = abs(q.y - size.y / 2) / (size.y / 2 - margin)
            worst = max(worst, max(dx, dy))
        }
        guard worst > 1 else { return base }
        var camera = base
        let half = Double(base.fieldOfViewDegrees) * Double.pi / 360
        camera.fieldOfViewDegrees = Float(2 * atan(tan(half) * Double(min(worst * 1.02, 3))) * 180 / Double.pi)
        return camera
    }
}

extension RideRig {
    /// A billboard in the camera-facing plane through an anchor.
    static func billboard(_ anchor: SIMD3<Float>, toward eye: SIMD3<Float>) -> (right: SIMD3<Float>, up: SIMD3<Float>) {
        let toward: SIMD3<Float> = simd_normalize(eye - anchor)
        let right: SIMD3<Float> = simd_normalize(simd_cross(SIMD3<Float>(0, 1, 0), toward))
        return (right, simd_cross(toward, right))
    }

    static func cloudPieces(_ frame: ThoughtFrame, anchor: SIMD3<Float>, context c: PortraitContext, through p: Projector) -> [CrewShot.Piece] {
        let key = ThoughtArtwork.Key(frame)
        let plane = billboard(anchor, toward: p.camera.position)
        func project(_ shapes: [ThoughtArtwork.Shape]) -> [CrewShot.Piece] {
            shapes.enumerated().compactMap { layer, shape in
                let corners = shape.points.compactMap { p.point(anchor + plane.right * $0.x + plane.up * $0.y) }
                guard corners.count == shape.points.count else { return nil }
                return CrewShot.Piece(part: shape.layer == .bubble ? .thoughtBubble : .thoughtSymbol, points: corners, radius: 0,
                                      paint: shape.paint, light: 1, depth: p.depth(anchor) - 0.3 - Float(layer) * 0.0001)
            }
        }
        var shapes = ThoughtCloud.shapes(for: key, style: c.thoughtStyle, palette: c.thoughtPalette)
        // Move the cloud inward, never its origin, when it would leave the picture sideways.
        let xs = project(shapes).filter { $0.part == .thoughtBubble }.flatMap(\.points).map(\.x)
        if let lo = xs.min(), let hi = xs.max() {
            let size = RideRig.crewSize
            let metresPerPoint: Float = 1 / max(1e-3, (p.point(anchor + plane.right) ?? .zero).x - (p.point(anchor) ?? .zero).x)
            var shift: Float = 0
            if hi > size.x - 4 { shift = -(hi - (size.x - 4)) * metresPerPoint }
            if lo < 4 { shift = (4 - lo) * metresPerPoint }
            if shift != 0 { shapes = ThoughtCloud.shapes(for: key, style: c.thoughtStyle, palette: c.thoughtPalette, shift: shift) }
        }
        return project(shapes)
    }

    static func itemPieces(_ placement: Placement, item: ItemArt.ItemKind, art: ItemArt, through p: Projector) -> [CrewShot.Piece] {
        var pieces: [CrewShot.Piece] = []
        func turn(_ v: SIMD3<Float>) -> SIMD3<Float> { placement.ax * v.x + placement.ay * v.y + placement.az * v.z }
        for part in art.parts(item) {
            let c: SIMD3<Float> = placement.centre + turn(part.centre)
            let ax = turn(part.ax), ay = turn(part.ay), az = turn(part.az)
            // Chain links (the sausage, the mustard ribbon) read as one form, so they carry no outline of their own.
            let kind: CrewShot.Part = part.name.hasSuffix("~") ? .trace : .hotDog
            switch part.shape {
            case .ellipsoid:
                guard let outline = p.ellipsoid(c, ax, ay, az, part.radii, segments: 14) else { continue }
                pieces.append(CrewShot.Piece(part: kind, points: outline, radius: 0, paint: part.paint, light: 1, depth: p.depth(c) - 0.05))
            case .box:
                for face in p.box(c, ax, ay, az, part.radii) {
                    pieces.append(CrewShot.Piece(part: kind, points: face.points, radius: 0, paint: part.paint,
                                                 light: Look.light(face.normal, toward: p.camera.position - face.mid), depth: p.depth(face.mid)))
                }
            }
        }
        return pieces
    }

    /// Every visible delivery piece through a camera: in flight, resting, held or falling.
    static func deliveryPieces(_ s: StadiumSnapshot, context c: PortraitContext, through p: Projector) -> [CrewShot.Piece] {
        var pieces: [CrewShot.Piece] = []
        let art = c.items
        for d in c.presenter.deliveries {
            let views = c.presenter.pieces(d)
            let recipient = d.recipient.flatMap { c.depiction($0, snapshot: s) }
            let item = ItemArt.ItemKind(d.item)
            for (_, place) in DeliveryArt.placements(d, pieces: views, recipient: recipient?.person, frame: recipient?.frame,
                                                     reducedMotion: c.reducedMotion) {
                pieces += itemPieces(place, item: item, art: art, through: p)
            }
        }
        return pieces
    }

    static func collectiblePieces(_ person: PersonDepiction, frame placed: PersonFrame, snapshot s: StadiumSnapshot, context c: PortraitContext,
                                  through p: Projector) -> [CrewShot.Piece] {
        let base = PortraitContext.collectibleBase(person, frame: placed)
        let look = CollectibleArt.art(c.skin)
        // The same tilt and the holder's resolved signal as the world (chapter 26).
        let lift: Int = RideRig.crewDoll(s)?.beep ?? s.tick
        let tilt: Float = c.reducedMotion ? 0 : CollectibleArt.tilt(ticksSinceLift: s.tick - lift)
        let lit = s.ride.lit || (c.reducedMotion && RideRig.live(s) != nil)
        let model = CollectibleArt.model(style: look.style, body: look.body, head: look.head, cap: look.cap, lit: look.lit,
                                         signal: person.state.signal, tilt: tilt, isLit: lit,
                                         built: CollectibleArt.constructed(c.skin, lit: lit))
        let frame = PersonFrame(origin: base, right: placed.right, up: placed.up, back: placed.back)
        var pieces: [CrewShot.Piece] = []
        for part in model.parts {
            let world: SIMD3<Float> = frame.world(part.centre)
            let ax = frame.direction(part.ax), ay = frame.direction(part.ay), az = frame.direction(part.az)
            let kind: CrewShot.Part
            switch part.name {
            case "doll-glow": kind = .glow
            case "doll-head", "doll-cap", "doll-jaw", "doll-hair", "doll-brim": kind = .dollHead
            case "pupil": kind = .pupil
            default: kind = .doll
            }
            if part.name == "doll-glow" {
                guard let q = p.point(world) else { continue }
                let ahead: Float = simd_dot(world - p.camera.position, p.camera.forward)
                pieces.append(CrewShot.Piece(part: .glow, points: [q], radius: part.radii.x * RideRig.crewSize.y / 2 / max(0.05, ahead * p.tanHalf),
                                             paint: part.paint, light: 1, depth: p.depth(world) + 0.001))
                continue
            }
            switch part.shape {
            case .ellipsoid:
                guard let outline = p.ellipsoid(world, ax, ay, az, part.radii, segments: 14) else { continue }
                let reach: Float = max(part.radii.x, max(part.radii.y, part.radii.z))
                pieces.append(CrewShot.Piece(part: kind, points: outline, radius: 0, paint: part.paint, light: 1,
                                             depth: p.depth(world) - reach * 0.6 - (kind == .pupil ? 0.01 : 0)))
            case .box:
                for face in p.box(world, ax, ay, az, part.radii) {
                    pieces.append(CrewShot.Piece(part: kind, points: face.points, radius: 0, paint: part.paint,
                                                 light: Look.light(face.normal, toward: p.camera.position - face.mid),
                                                 depth: p.depth(face.mid) - (kind == .pupil ? 0.01 : 0)))
                }
            }
        }
        for strip in model.face {
            let points = strip.outline.compactMap { p.point(frame.world($0)) }
            guard points.count == strip.outline.count, let first = strip.upper.first else { continue }
            pieces.append(CrewShot.Piece(part: .mouth, points: points, radius: 0, paint: strip.paint, light: 1, depth: p.depth(frame.world(first)) - 0.015))
        }
        return pieces
    }

    static func backdrop(_ i: Int, context c: PortraitContext) -> Paint {
        let seats = c.parameters.stands.seats
        let row = i / max(1, seats)
        let garden = c.parameters.ride.garden.contains(figure: i, seatsARow: seats)
        return (row + 1 < Look.tiers.count ? (garden ? Look.gardenSeat : Look.tiers[row + 1]) : Look.wall).lit(0.8)
    }

    /// What the close-up keeps in view. The raised request hand and the cloud top count from the first
    /// reel tick, so the framing, head and torso stay still through spin, settle and reveal.
    static func portraitBounds(_ inc: Incident, person: PersonDepiction, frame: PersonFrame, holds: Bool, context c: PortraitContext,
                               at tick: Int) -> [SIMD3<Float>] {
        var keep: [SIMD3<Float>] = [frame.world(person.anchors.crown + SIMD3<Float>(0, 0.03, 0))]
        let b = person.variant.figure.build
        let request = FigureRig.seated(b, pose: .request, headHeight: c.headHeight, style: person.variant.figure.style)
        keep.append(frame.world(request.hands[1] + SIMD3<Float>(0, b.head * 0.25, 0)))
        if person.state.pose == .receiving { keep.append(frame.world(person.anchors.leftGrip + SIMD3<Float>(0, b.head * 0.25, 0))) }
        if holds { keep.append(PortraitContext.collectibleBase(person, frame: frame) + SIMD3<Float>(0, 0.38, 0)) }
        if inc.thought(at: tick) != nil {
            let top: Float = ThoughtCloud.bounds(style: c.thoughtStyle).upper.y
            keep.append(frame.world(person.anchors.thought) + SIMD3<Float>(0, top + 0.02, 0))
        }
        return keep
    }

    /// The neighbours of one group, as the close-up's background shares the ride's seating.
    static func neighbourPieces(of member: Int, context c: PortraitContext, through p: Projector) -> [CrewShot.Piece] {
        guard let group = c.group(of: member) else { return [] }
        var pieces: [CrewShot.Piece] = []
        for companion in group.companions {
            let (person, frame) = c.depiction(companion)
            pieces += PortraitDrawing.person(person, frame: frame, through: p, support: c.support(person), as: .neighbour)
        }
        return pieces
    }

    /// The featured person, their thought, held collectible, marks and food, framed together.
    static func crewShot(_ s: StadiumSnapshot, context c: PortraitContext, flight: CannonArtwork.Flight?) -> CrewShot? {
        guard let inc = crewDoll(s), c.figures.indices.contains(inc.figure), inc.figure < s.crowd.states.count,
              let base = Cameras.crew(s, figures: c.figures) else { return nil }
        guard let depicted = c.depiction(inc.figure, snapshot: s) else { return nil }
        let holds = c.holdsCollectible(inc.figure, snapshot: s)
        let person = depicted.person, frame = depicted.frame
        let p = Projector(Cameras.portrait(base, keeping: portraitBounds(inc, person: person, frame: frame, holds: holds, context: c, at: s.tick)))
        let thought = inc.thought(at: s.tick)
        var pieces = neighbourPieces(of: inc.figure, context: c, through: p)
        pieces += PortraitDrawing.person(person, frame: frame, through: p, support: c.support(person))
        pieces += PortraitDrawing.marks(c.presenter.residue.marks(for: inc.figure), on: person, frame: frame, style: c.markStyle, through: p)
        if holds { pieces += collectiblePieces(person, frame: frame, snapshot: s, context: c, through: p) }
        pieces += deliveryPieces(s, context: c, through: p)
        if let thought { pieces += cloudPieces(thought, anchor: frame.world(person.anchors.thought), context: c, through: p) }
        return CrewShot(backdrop: backdrop(inc.figure, context: c), pieces: pieces.sorted { $0.depth > $1.depth }, outline: c.outline)
    }

    /// The phone visitor, with the same hand, phone and marks as the world.
    static func fanShot(_ s: StadiumSnapshot, context c: PortraitContext, flight: CannonArtwork.Flight?) -> CrewShot? {
        guard let i = s.ride.interlude.on, c.figures.indices.contains(i.fan), i.fan < s.crowd.states.count,
              let cam = Cameras.crewFan(s, figures: c.figures, parameters: c.parameters),
              let depicted = c.depiction(i.fan, snapshot: s) else { return nil }
        let person = depicted.person, frame = depicted.frame
        let p = Projector(cam)
        var pieces = neighbourPieces(of: i.fan, context: c, through: p)
        pieces += PortraitDrawing.person(person, frame: frame, through: p, support: c.support(person))
        pieces += PortraitDrawing.marks(c.presenter.residue.marks(for: i.fan), on: person, frame: frame, style: c.markStyle, through: p)
        if person.state.pose == .phone {
            let posed = RideRig.pose(c.figures[i.fan], state: .seated)
            let fanPose = RideRig.lookingDown(posed)
            var at: SIMD3<Float> = RideRig.phoneInHand(fanPose).phone
            var tilted = (x: fanPose.side, y: RideRig.turn(SIMD3<Float>(0, 1, 0), about: fanPose.side, by: -RideRig.phoneTilt),
                          z: RideRig.turn(-fanPose.forward, about: fanPose.side, by: -RideRig.phoneTilt))
            if person.variant.figure.style == .rounded {
                // Field's phone lies on the visitor's palms, as in the world (chapter 23, L07).
                let hold = FigureAnchoring.phoneHold(person.model)
                at = frame.world(hold.centre)
                tilted = (x: frame.direction(hold.ax), y: frame.direction(hold.ay), z: frame.direction(hold.az))
            }
            let phone = c.skin?.recipe(.propPhone)
            let back = phone?.color("back", Look.phone) ?? Look.phone
            let screen = phone?.color("screen", Paint(0.3, 0.55, 0.85)) ?? Paint(0.3, 0.55, 0.85)
            if ConstructedStyle(c.skin).props {
                // Field r2's shell round the same screen rectangle (chapter 18): back, rib, bumper and the live screen.
                func turn(_ v: SIMD3<Float>) -> SIMD3<Float> { tilted.x * v.x + tilted.y * v.y + tilted.z * v.z }
                for part in FieldGeometry.propParts(.phone, skin: c.skin) {
                    let centre: SIMD3<Float> = at + turn(part.centre)
                    let kind: CrewShot.Part = part.name.hasSuffix("~") ? .trace : .phone
                    switch part.shape {
                    case .box:
                        for face in p.box(centre, turn(part.ax), turn(part.ay), turn(part.az), part.radii) {
                            pieces.append(CrewShot.Piece(part: kind, points: face.points, radius: 0, paint: part.paint,
                                                         light: Look.light(face.normal, toward: cam.position - face.mid), depth: p.depth(face.mid)))
                        }
                    case .ellipsoid:
                        guard let outline = p.ellipsoid(centre, turn(part.ax), turn(part.ay), turn(part.az), part.radii, segments: 10) else { continue }
                        pieces.append(CrewShot.Piece(part: kind, points: outline, radius: 0, paint: part.paint, light: 1, depth: p.depth(centre)))
                    }
                }
            } else {
                for face in p.box(at, tilted.x, tilted.y, tilted.z, Look.phoneBox / 2) {
                    // The front face carries the screen; the rest is the case.
                    let front = simd_dot(face.normal, tilted.z) > 0.9
                    pieces.append(CrewShot.Piece(part: .phone, points: face.points, radius: 0, paint: front ? screen : back,
                                                 light: Look.light(face.normal, toward: cam.position - face.mid), depth: p.depth(face.mid)))
                }
            }
        }
        pieces += deliveryPieces(s, context: c, through: p)
        return CrewShot(backdrop: backdrop(i.fan, context: c), pieces: pieces.sorted { $0.depth > $1.depth }, outline: c.outline)
    }

    static func liveShot(_ s: StadiumSnapshot, context c: PortraitContext, flight: CannonArtwork.Flight? = nil) -> CrewShot? {
        switch s.ride.pitcher.crew {
        case .ball: ballShot(s, context: c)
        case .pitcher: pitcherShot(s, context: c)
        case .fan: fanShot(s, context: c, flight: flight)
        case .free: nil
        }
    }
}
