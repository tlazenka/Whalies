// Meshes built as StadiumKit builds art without FieldConstruction (milestone 2d): RealityKit's primitives under
// entity transforms, MeshBuilder's parts and fans, and lettering, gathered in one batch per material.
//
// RealityKit does not publish how it tessellates its primitives. generateBox is the plain box (24 vertices, 12
// triangles), which this builds exactly; generateCylinder and generateSphere are built here with SC_ART_CYLINDER_SIDES
// sides and SC_ART_SPHERE_SLICES by SC_ART_SPHERE_BANDS, close to RealityKit's but not its own. MeshBuilder's parts
// (stadium/people.h) are the app's, vertex for vertex.

#ifndef STADIUM_ART_H
#define STADIUM_ART_H

#include <stdbool.h>
#include <stdint.h>

#include "FieldConstruction.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SC_ART_CYLINDER_SIDES 32
#define SC_ART_SPHERE_SLICES 32
#define SC_ART_SPHERE_BANDS 16

/// A material as RealityKit's SimpleMaterial (roughness 0 unless given, metallic 0 or 1) or UnlitMaterial makes it.
typedef struct sc_art_material {
    /// Named after where its colour comes from: "<role>.<key>" for a recipe's colour, else the app's own name for it.
    char name[64];
    /// The paint, sRGB, as the app passes it to RealityKit.
    double srgb[3];
    float roughness;
    bool metallic, unlit;
    /// Whether the colour came from the package (else it is the app's own).
    bool from_package;
} sc_art_material;

typedef struct sc_art_batch {
    sc_art_material material;
    float *positions, *normals;
    uint32_t *indices;
    uint32_t vertex_count, index_count, vertex_capacity, index_capacity;
} sc_art_batch;

/// Triangles in one batch per material, in the order the materials were first used.
typedef struct sc_art {
    int count, capacity;
    sc_art_batch *batch;
} sc_art;

void sc_art_free(sc_art *a);
/// The batch for a material, added when no batch has the same material yet; returns its index.
int sc_art_material_index(sc_art *a, const sc_art_material *m);
/// A SimpleMaterial of this name and paint (metallic or not, roughness 0); returns its batch.
int sc_art_simple(sc_art *a, const char *name, const double srgb[3], bool metallic, bool from_package);
/// An UnlitMaterial of this name and paint; returns its batch.
int sc_art_unlit(sc_art *a, const char *name, const double srgb[3], bool from_package);
uint32_t sc_art_triangles(const sc_art *a);

/// An entity's transform: p' = m p + t, m[row][column]. RealityKit's translation, rotation and scale compose as
/// translation * rotation * scale.
typedef struct sc_affine {
    double m[3][3], t[3];
} sc_affine;

sc_affine sc_affine_identity(void);
sc_affine sc_affine_translation(double x, double y, double z);
/// A turn about +y by an angle in radians (simd_quatf(angle:axis:) about +y).
sc_affine sc_affine_turn_y(double radians);
/// A turn about +x or +z by an angle in radians.
sc_affine sc_affine_turn_x(double radians);
sc_affine sc_affine_turn_z(double radians);
sc_affine sc_affine_scale(double x, double y, double z);
/// parent then child: a point in the child's frame, in the parent's parent frame.
sc_affine sc_affine_compose(const sc_affine *parent, const sc_affine *child);
void sc_affine_point(const sc_affine *a, const double p[3], double out[3]);

/// MeshResource.generateBox(width:height:depth:), centred, under a transform.
void sc_art_box(sc_art *a, int material, const sc_affine *at, double width, double height, double depth);
/// MeshResource.generateCylinder(height:radius:): about +y, centred, capped.
void sc_art_cylinder(sc_art *a, int material, const sc_affine *at, double height, double radius);
/// MeshResource.generateSphere(radius:).
void sc_art_sphere(sc_art *a, int material, const sc_affine *at, double radius);
/// MeshBuilder's tessellation of one part (stadium/people.h): the 14 by 9 unit sphere (10 by 6 coarse) or the unit
/// box, with the app's own arithmetic.
void sc_art_part(sc_art *a, int material, const fc_part *part, bool coarse);
/// A single-sided triangle wound toward the supplied unit normal.
void sc_art_triangle(sc_art *a, int material, const float points[3][3], const float normal[3]);
/// A single-sided quad. Wind both triangles toward the supplied unit normal.
void sc_art_quad(sc_art *a, int material, const float points[4][3], const float normal[3]);
/// MeshBuilder.append(polygon:normal:): a flat convex polygon as a two-sided fan about its centre.
void sc_art_polygon(sc_art *a, int material, const float (*points)[3], int count, const float normal[3]);

/// The lettering's alphabet: FieldConstruction's geometric alphabet (fc_marks.c, 4 by 6 unit cells, strokes 0.8 units)
/// with the letters it lacks drawn in its style, and a middle dot. Returns whether a character has a glyph.
bool sc_art_has_glyph(uint32_t codepoint);
/// The width of a line of lettering whose capitals are `cap` metres tall.
double sc_art_lettering_width(const char *utf8, double cap);
/// A line of lettering: capitals `cap` tall, the baseline's left end at the frame's origin, along +x, facing +z, flat.
void sc_art_lettering(sc_art *a, int material, const sc_affine *at, const char *utf8, double cap);
/// The same line's strokes as quads in its plane, x along the line from 0 and y up from the baseline, four corners
/// (x, y) each: what the board's face letters its badge and caption with (milestone 5a). Returns the count, which can
/// exceed max.
int sc_art_lettering_quads(const char *utf8, double cap, float (*out)[8], int max);

#ifdef __cplusplus
}
#endif

#endif
