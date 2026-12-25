// Internal geometry helpers shared by the FieldConstruction builders.

#ifndef FC_INTERNAL_H
#define FC_INTERNAL_H

#include "FieldConstruction.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define FC_TAU (2.0 * M_PI)
#define FC_PI M_PI

typedef struct { float x, y, z; } v3;
typedef struct { float x, y; } v2;

static inline v3 V3(float x, float y, float z) { v3 r = {x, y, z}; return r; }
static inline v2 V2(float x, float y) { v2 r = {x, y}; return r; }
static inline v3 add(v3 a, v3 b) { return V3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline v3 sub(v3 a, v3 b) { return V3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline v3 scale(v3 a, float s) { return V3(a.x * s, a.y * s, a.z * s); }
static inline v3 madd(v3 a, v3 b, float s) { return V3(a.x + b.x * s, a.y + b.y * s, a.z + b.z * s); }
static inline float dot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline v3 cross(v3 a, v3 b) { return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float len(v3 a) { return sqrtf(dot(a, a)); }
static inline v3 norm(v3 a) { float l = len(a); return l > 1e-12f ? scale(a, 1.0f / l) : V3(0, 1, 0); }
static inline v3 lerp3(v3 a, v3 b, float t) { return V3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t); }
static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float smooth01(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }

/// A right-handed frame: origin and three unit axes.
typedef struct { v3 o, x, y, z; } frame3;

static inline frame3 frame_identity(void) { frame3 f = {V3(0, 0, 0), V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1)}; return f; }
static inline v3 frame_point(frame3 f, v3 p) { return add(f.o, add(scale(f.x, p.x), add(scale(f.y, p.y), scale(f.z, p.z)))); }
static inline v3 frame_dir(frame3 f, v3 d) { return add(scale(f.x, d.x), add(scale(f.y, d.y), scale(f.z, d.z))); }
/// A frame with y up whose z axis points along a horizontal heading in turns (0 faces +z).
frame3 frame_heading(v3 origin, float turns);

/// Deterministic hash noise in [0, 1) for decoration only; never gameplay randomness.
float fc_hash01(int a, int b, int c);

// MARK: Mesh and parameters

double P(const fc_params *p, const char *key, double fallback);
void mesh_flip_z(fc_mesh *m);
/// mesh_flip_z for what was added after each slot held `vertices[slot]` vertices and `indices[slot]` indices.
void mesh_flip_z_since(fc_mesh *m, const uint32_t *vertices, const uint32_t *indices);
/// Maps a mark's own 2D coordinates (u right, v up, metres) and a lift off the surface to the builder's frame.
typedef v3 (*mark_map)(const void *ctx, float u, float v, float lift);
void mark_home(fc_mesh *m, mark_map map, const void *ctx, float size, int slotMain, int slotReturn, float lift, float facing);
void mark_home_cut(fc_mesh *m, mark_map map, const void *ctx, float size, int slotMain, int slotReturn, int slotStripe, float lift,
                   float facing);
void mark_visitor(fc_mesh *m, mark_map map, const void *ctx, float size, int slotMain, int slotAccent, float lift, float facing);
float text_width(const char *text, float unit);
void text_strokes(fc_mesh *m, mark_map map, const void *ctx, const char *text, float unit, int slot, float lift, float facing);
/// Facing for marks drawn in stadium coordinates (left-handed until the venue flips to scene coordinates).
#define FC_FACING_STADIUM (-1.0f)
int param_text(const fc_params *p, const char *prefix, char *out, int cap);
void mesh_split_slot(fc_mesh *m, int slot, int inside, float (*field)(v3 p, const void *ctx), const void *ctx);

/// Emit one triangle; the winding is made counter-clockwise about the given normal (or the geometric one).
void tri(fc_mesh *m, int slot, v3 a, v3 b, v3 c);
void tri_n(fc_mesh *m, int slot, v3 a, v3 b, v3 c, v3 n);
void tri_smooth(fc_mesh *m, int slot, v3 a, v3 b, v3 c, v3 na, v3 nb, v3 nc);
/// A planar quad a-b-c-d facing n (or its geometric normal when n is zero).
void quad(fc_mesh *m, int slot, v3 a, v3 b, v3 c, v3 d, v3 n);
/// Both faces of a thin quad.
void quad2(fc_mesh *m, int slot, v3 a, v3 b, v3 c, v3 d);

// MARK: Solids

/// An oriented box: centre, three unit axes and half extents.
void box(fc_mesh *m, int slot, v3 c, v3 ax, v3 ay, v3 az, float hx, float hy, float hz);
void box_aa(fc_mesh *m, int slot, v3 lo, v3 hi);
/// A rectangular member from p0 to p1, width across and height along `up` (made perpendicular).
void beam(fc_mesh *m, int slot, v3 p0, v3 p1, float width, float height, v3 up);
/// A round member from p0 to p1 with optional end caps.
void tube(fc_mesh *m, int slot, v3 p0, v3 p1, float r0, float r1, int segments, int caps);
/// A flat polygon in the plane of a frame (points in frame x and y), facing frame z. Simple polygons only.
void polygon(fc_mesh *m, int slot, frame3 f, const v2 *pts, int n);
/// The polygon extruded from frame z = 0 to z = depth, with side walls.
void prism(fc_mesh *m, int slot, frame3 f, const v2 *pts, int n, float depth);
/// A surface of revolution about frame y: profile points are (radius, height), open at both ends.
void lathe(fc_mesh *m, int slot, frame3 f, const v2 *profile, int n, int segments, float a0, float a1);
/// An ellipsoid about a frame with per-axis radii.
void ellipsoid(fc_mesh *m, int slot, frame3 f, v3 radii, int rings, int segments);
/// A smooth skin through `nsec` sections of `n` points each (closed around each section when closed != 0).
void loft(fc_mesh *m, int slot, const v3 *sections, int nsec, int n, int closed);

/// Ear-clipping triangulation of a simple polygon; writes index triples into out (3 * (n - 2) entries).
int triangulate(const v2 *pts, int n, int *out);

#endif
