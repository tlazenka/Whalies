// Merge a constructed model into one triangle batch per colour, so a whole person is a single model
// in the scene. Portable: the RealityKit layer only wraps these buffers in mesh descriptors.

import Foundation

struct MeshBatch: Equatable, Sendable {
    var paint: Paint
    var positions: [SIMD3<Float>] = []
    var normals: [SIMD3<Float>] = []
    var indices: [UInt32] = []

    var triangleCount: Int { indices.count / 3 }
}

struct UnitShape: Sendable {
    var positions: [SIMD3<Float>]
    var normals: [SIMD3<Float>]
    var indices: [UInt32]
}

enum MeshBuilder {
    /// A low-detail unit sphere for crowd parts.
    static let sphere: UnitShape = makeSphere(slices: 14, bands: 9)
    /// The distant crowd's sphere (chapter 19): under the fine band a person is a few dozen pixels tall, so its parts keep
    /// their silhouettes with under half the triangles.
    static let coarseSphere: UnitShape = makeSphere(slices: 10, bands: 6)
    static let box: UnitShape = makeBox()

    static func makeSphere(slices: Int, bands: Int) -> UnitShape {
        var points: [SIMD3<Float>] = [SIMD3<Float>(0, 1, 0)]
        for band in 1..<bands {
            let phi: Float = Float(band) / Float(bands) * .pi
            for slice in 0..<slices {
                let theta: Float = Float(slice) / Float(slices) * 2 * .pi
                points.append(SIMD3<Float>(sin(phi) * cos(theta), cos(phi), sin(phi) * sin(theta)))
            }
        }
        let bottom = UInt32(points.count)
        points.append(SIMD3<Float>(0, -1, 0))
        func at(_ band: Int, _ slice: Int) -> UInt32 { UInt32(1 + (band - 1) * slices + slice % slices) }
        var indices: [UInt32] = []
        for slice in 0..<slices {
            indices += [0, at(1, slice + 1), at(1, slice)]
            for band in 1..<(bands - 1) {
                let a = at(band, slice), b = at(band, slice + 1), c = at(band + 1, slice), d = at(band + 1, slice + 1)
                indices += [a, b, c, b, d, c]
            }
            indices += [at(bands - 1, slice), at(bands - 1, slice + 1), bottom]
        }
        return UnitShape(positions: points, normals: points, indices: indices)
    }

    static func makeBox() -> UnitShape {
        var positions: [SIMD3<Float>] = [], normals: [SIMD3<Float>] = [], indices: [UInt32] = []
        let axes: [(SIMD3<Float>, SIMD3<Float>, SIMD3<Float>)] = [
            (SIMD3<Float>(1, 0, 0), SIMD3<Float>(0, 1, 0), SIMD3<Float>(0, 0, 1)), (SIMD3<Float>(-1, 0, 0), SIMD3<Float>(0, 0, 1), SIMD3<Float>(0, 1, 0)),
            (SIMD3<Float>(0, 1, 0), SIMD3<Float>(0, 0, 1), SIMD3<Float>(1, 0, 0)), (SIMD3<Float>(0, -1, 0), SIMD3<Float>(1, 0, 0), SIMD3<Float>(0, 0, 1)),
            (SIMD3<Float>(0, 0, 1), SIMD3<Float>(1, 0, 0), SIMD3<Float>(0, 1, 0)), (SIMD3<Float>(0, 0, -1), SIMD3<Float>(0, 1, 0), SIMD3<Float>(1, 0, 0)),
        ]
        for (n, u, v) in axes {
            let first = UInt32(positions.count)
            for (a, b) in [(Float(-1), Float(-1)), (1, -1), (1, 1), (-1, 1)] {
                positions.append(n + u * a + v * b)
                normals.append(n)
            }
            // Counterclockwise seen from outside: u × v must equal n.
            let flip: Bool = FigureRig.dot(FigureRig.cross(u, v), n) < 0
            indices += flip ? [first, first + 2, first + 1, first, first + 3, first + 2] : [first, first + 1, first + 2, first, first + 2, first + 3]
        }
        return UnitShape(positions: positions, normals: normals, indices: indices)
    }

    /// One batch per distinct paint, in first-use order; every position and normal is finite. A `coarse` batch is the
    /// person drawn under the fine band: Field's fine parts left out, the coarse sphere throughout, the face kept.
    static func batches(_ model: FigureModel, extra: [FigurePart] = [], coarse: Bool = false) -> [MeshBatch] {
        var out: [MeshBatch] = []
        var slot: [Paint: Int] = [:]
        func batch(_ paint: Paint) -> Int {
            if let i = slot[paint] { return i }
            slot[paint] = out.count
            out.append(MeshBatch(paint: paint))
            return out.count - 1
        }
        for part in model.parts + extra {
            if coarse && FieldFigures.isFine(part.name) { continue }
            let unit = part.shape == .ellipsoid ? (coarse ? coarseSphere : sphere) : box
            let i = batch(part.paint)
            let first = UInt32(out[i].positions.count)
            for (p, n) in zip(unit.positions, unit.normals) {
                let local: SIMD3<Float> = p * part.radii
                out[i].positions.append(part.point(local))
                let g: SIMD3<Float> = part.shape == .ellipsoid ? n / part.radii : n
                out[i].normals.append(FigureRig.unit(part.ax * g.x + part.ay * g.y + part.az * g.z))
            }
            out[i].indices += unit.indices.map { $0 + first }
        }
        for strip in model.face { append(strip, into: &out[batch(strip.paint)]) }
        return out
    }

    /// A face strip as a two-sided decal, so back-face culling never hides it from either side.
    static func append(_ strip: FaceStrip, into b: inout MeshBatch) {
        let n = min(strip.upper.count, strip.lower.count)
        guard n >= 2 else { return }
        for k in 0..<(n - 1) {
            let triangles: [[SIMD3<Float>]] = [[strip.upper[k], strip.lower[k], strip.upper[k + 1]],
                                               [strip.upper[k + 1], strip.lower[k], strip.lower[k + 1]]]
            for tri in triangles {
                let a: SIMD3<Float> = tri[0], m: SIMD3<Float> = tri[1], c: SIMD3<Float> = tri[2]
                let raw: SIMD3<Float> = FigureRig.cross(m - a, c - a)
                guard FigureRig.length(raw) > 1e-10 else { continue }
                let normal: SIMD3<Float> = FigureRig.unit(raw)
                let first = UInt32(b.positions.count)
                b.positions += [a, m, c, a, c, m]
                b.normals += [normal, normal, normal, -normal, -normal, -normal]
                b.indices += [first, first + 1, first + 2, first + 3, first + 4, first + 5]
            }
        }
    }

    static func batches(_ parts: [FigurePart]) -> [MeshBatch] { batches(FigureModel(parts: parts, face: [])) }

    /// A flat convex polygon as a two-sided fan; the normal picks the lit side.
    static func append(polygon points: [SIMD3<Float>], normal: SIMD3<Float>, into b: inout MeshBatch) {
        guard points.count >= 3 else { return }
        let n: SIMD3<Float> = FigureRig.unit(normal)
        let centre: SIMD3<Float> = points.reduce(SIMD3<Float>.zero, +) / Float(points.count)
        let first = UInt32(b.positions.count)
        b.positions.append(centre)
        b.normals.append(n)
        for q in points {
            b.positions.append(q)
            b.normals.append(n)
        }
        let back = UInt32(b.positions.count)
        b.positions.append(centre)
        b.normals.append(-n)
        for q in points {
            b.positions.append(q)
            b.normals.append(-n)
        }
        let count = UInt32(points.count)
        for k in 0..<count {
            let a = k + 1, c = (k + 1) % count + 1
            let ab: SIMD3<Float> = points[Int(a - 1)] - centre
            let cb: SIMD3<Float> = points[Int(c - 1)] - centre
            let area: Float = FigureRig.dot(FigureRig.cross(ab, cb), n)
            guard abs(area) > 1e-12 else { continue }
            // Wind the front face counterclockwise about the normal and the back face the other way.
            if area > 0 {
                b.indices += [first, first + a, first + c, back, back + c, back + a]
            } else {
                b.indices += [first, first + c, first + a, back, back + a, back + c]
            }
        }
    }
}
