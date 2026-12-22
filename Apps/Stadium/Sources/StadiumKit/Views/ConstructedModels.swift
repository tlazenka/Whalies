#if canImport(UIKit)
// RealityKit models for constructed Field parts (DD-F2): one mesh resource per build, one material per slot. Every
// material is double-sided, since the library builds thin plates (roof panels, chair backs, glass) as surfaces.

import UIKit
import RealityKit

@MainActor
enum ConstructedModels {
    static func entity(_ parts: [ConstructedPart], name: String) -> ModelEntity {
        let e = ModelEntity()
        e.name = name
        if let model = component(parts, name: name) { e.model = model }
        return e
    }

    static func component(_ parts: [ConstructedPart], name: String) -> ModelComponent? {
        var descriptors: [MeshDescriptor] = []
        var materials: [any RealityKit.Material] = []
        for part in parts where !part.indices.isEmpty {
            var d = MeshDescriptor(name: "\(name) \(part.name)")
            d.positions = MeshBuffers.Positions(part.positions)
            d.normals = MeshBuffers.Normals(part.normals)
            d.primitives = .triangles(part.indices)
            d.materials = .allFaces(UInt32(materials.count))
            descriptors.append(d)
            materials.append(material(part.finish, paint: part.paint))
        }
        guard !descriptors.isEmpty, let mesh = try? MeshResource.generate(from: descriptors) else { return nil }
        return ModelComponent(mesh: mesh, materials: materials)
    }

    static func material(_ finish: ConstructedFinish, paint: Paint) -> any RealityKit.Material {
        let colour = StadiumEntities.colour(paint)
        if finish == .emissive { return UnlitMaterial(color: colour) }
        var m = PhysicallyBasedMaterial()
        m.baseColor = PhysicallyBasedMaterial.BaseColor(tint: colour)
        m.faceCulling = .none
        switch finish {
        case .matte:
            m.roughness = 0.9
            m.metallic = 0.0
        case .satin:
            m.roughness = 0.55
            m.metallic = 0.0
        case .gloss:
            m.roughness = 0.22
            m.metallic = 0.0
        case .metal:
            m.roughness = 0.35
            m.metallic = 0.85
        case .brushed:
            // The wheel's spokes: a broader reflection than the ring's (chapter 19).
            m.roughness = 0.6
            m.metallic = 0.85
        case .glass:
            // One broad reflection rather than a sharp one (chapter 19), so the driver and the glazed bays stay legible.
            m.roughness = 0.18
            m.metallic = 0.0
            m.blending = .transparent(opacity: 0.42)
        case .emissive:
            break
        }
        return m
    }
}
#endif
