// The cart's two occupants, ported from StadiumKit (milestone 3a): the flame driver (Model/FlameMascot.swift), Whaley
// (Model/WhaleyMascot.swift) and Whaley's motion (Model/WhaleyMotion.swift). Their meshes are baked into
// Whale-Clooney/Assets/mascots (stadium-glb-6); the motion is run by a front end every frame.
//
// The Swift builds the meshes in Float, in its order of operations, and so does this port: the same vertices, normals
// and indices, in the same order, on the same maths library.

#ifndef STADIUM_MASCOTS_H
#define STADIUM_MASCOTS_H

#include <stdbool.h>
#include <stdint.h>

#include "stadium/presentation.h"

#ifdef __cplusplus
extern "C" {
#endif

/// A mesh as StadiumKit hands it to RealityKit's MeshDescriptor: positions, normals, triangle indices and one paint
/// (sRGB, as the app passes it to RealityKit).
typedef struct sc_mascot_mesh {
    char name[32];
    double paint[3];
    int vertex_count, index_count, vertex_capacity, index_capacity;
    float *positions, *normals;
    uint32_t *indices;
} sc_mascot_mesh;

void sc_mascot_mesh_free(sc_mascot_mesh *m);

// MARK: The flame driver

#define SC_FLAME_RADIUS 0.30f
#define SC_FLAME_BANDS 4
/// FlameMascot.palette: red, orange, yellow and the white core.
extern const double sc_flame_palette[SC_FLAME_BANDS][3];
/// The flame's roll about the shell's -z at a tick: the legacy sprite's 30 degrees a half second, radians.
float sc_flame_roll(int tick);
/// FlameMascot.parts: one faceted orb in four colour bands (flame-band-0 to -3), each triangle with its own corners.
void sc_flame_parts(sc_mascot_mesh out[SC_FLAME_BANDS]);

// MARK: Whaley

/// An ellipsoid: the rounded unit sphere scaled by radii about a centre.
typedef struct sc_whaley_part {
    const char *name;
    sc_v3f centre, radii;
    double paint[3];
} sc_whaley_part;

#define SC_WHALEY_PARTS 13
/// WhaleyMascot.parts, in its order: body, blowhole, hat-button, then each side's fin, tail, eye, pupil and eye-glint,
/// left (-x) first. Local forward is -z.
void sc_whaley_parts(sc_whaley_part out[SC_WHALEY_PARTS]);
/// Where the spray leaves the body, in Whaley's frame.
extern const sc_v3f sc_whaley_blowhole;
/// The tail's hinge, and a fin's: rotations there keep the roots inside the body.
extern const sc_v3f sc_whaley_tail_root;
sc_v3f sc_whaley_fin_root(const sc_whaley_part *fin);

/// WhaleyMascot.roundedUnitSphere: 32 slices by 24 bands, radial normals.
void sc_whaley_unit_sphere(sc_mascot_mesh *out);
#define SC_WHALEY_HAT_PARTS 7
/// WhaleyMascot.hatParts: the murumüts' six panels, alternately red and blue, and its linen rim.
void sc_whaley_hat_parts(sc_mascot_mesh out[SC_WHALEY_HAT_PARTS]);
/// WhaleyMascot.mouth: the legacy sprite's stepped grin, clipped onto the body's triangles.
void sc_whaley_mouth(sc_mascot_mesh *out);
/// How far a pupil or its glint moves along the curved eye toward a gaze in Whaley's frame; zero for other parts and
/// for no usable direction.
sc_v3f sc_whaley_gaze_offset(const sc_whaley_part *part, sc_v3f direction);

// MARK: Whaley's motion

typedef struct sc_whaley_pose {
    sc_v3f position;
    /// A turn about world +y, then about local +x, radians.
    float yaw, pitch;
    /// The unit gaze in Whaley's frame; forward is -z.
    sc_v3f gaze;
    /// The fins turn oppositely about local +-z, the tail about local +x at its root.
    float fin_angle, tail_angle;
} sc_whaley_pose;

/// WhaleyMotion.pose: from the simulation's state alone (no state carried between frames): the road's heading, the
/// target (NULL for none), the spray (NULL for none), the tick and the beat's 16.16 phase.
sc_whaley_pose sc_whaley_motion(sc_v3f origin, double heading_turns, const sc_v3f *target, const sc_water_spray *spray, int tick, int64_t beat_phase);
sc_v3f sc_whaley_world_point(const sc_whaley_pose *p, sc_v3f local);
/// The pose's frame: a point of Whaley's frame in the scene.
sc_frame sc_whaley_frame(const sc_whaley_pose *p);

#ifdef __cplusplus
}
#endif

#endif
