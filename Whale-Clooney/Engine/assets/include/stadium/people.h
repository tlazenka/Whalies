// Rigged people use stadium-glb-2 for Field and stadium-glb-5 for Shapes.
//
// Every person shares one skeleton of SC_PERSON_JOINTS joints; a stacked (Shapes) person adds four hinge joints, one
// at each elbow and knee, for the cubes that stay square to the figure there. FieldConstruction still poses a Field
// person (fc_figure_seated, fc_figure_standing_leaning, fc_figure_support_feet) and places every part from the posed
// skeleton (fc_figure_parts); a Shapes person is posed and built by the port of StadiumKit's stacked figures
// (stadium/stacked.h). Each part keeps a fixed place on one joint, so a baked body posed by these joints is the app's
// body in that pose. sc_person_pose reads the joints' transforms off the parts themselves, so it can never disagree
// with them. The neck, the thighs and the skirt also stretch along their length, as the figures lengthen them when a
// person nods or crouches. The one pose no rigid skeleton follows is a hand aimed within |upperArm - forearm| of its
// own shoulder, where the arm's reach shortens the forearm; the app never asks for one.

#ifndef STADIUM_PEOPLE_H
#define STADIUM_PEOPLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "FieldConstruction.h"
#include "stadium/bake.h"

#ifdef __cplusplus
extern "C" {
#endif

/// The skeleton's joints, in the order of the files' skins. A joint named for a part holds that part alone: the eyes
/// (the pupils, which move with the gaze), the shoulders' crowns, the thumbs, the soles, the scarf and the three that
/// stretch (neck, thighs, skirt).
typedef enum sc_person_joint {
    SC_JOINT_HIPS,
    SC_JOINT_SPINE,
    SC_JOINT_NECK,
    SC_JOINT_HEAD,
    SC_JOINT_EYE_L,
    SC_JOINT_EYE_R,
    SC_JOINT_SCARF,
    SC_JOINT_SHOULDER_L,
    SC_JOINT_SHOULDER_R,
    SC_JOINT_UPPERARM_L,
    SC_JOINT_UPPERARM_R,
    SC_JOINT_FOREARM_L,
    SC_JOINT_FOREARM_R,
    SC_JOINT_THUMB_L,
    SC_JOINT_THUMB_R,
    SC_JOINT_THIGH_L,
    SC_JOINT_THIGH_R,
    SC_JOINT_SHIN_L,
    SC_JOINT_SHIN_R,
    SC_JOINT_FOOT_L,
    SC_JOINT_FOOT_R,
    SC_JOINT_SOLE_L,
    SC_JOINT_SOLE_R,
    SC_JOINT_SKIRT,
    /// Every person's joints.
    SC_PERSON_JOINTS,
    /// A stacked person's hinges, which follow the elbows and knees without turning (children of the hips).
    SC_JOINT_HINGE_ELBOW_L = SC_PERSON_JOINTS,
    SC_JOINT_HINGE_ELBOW_R,
    SC_JOINT_HINGE_KNEE_L,
    SC_JOINT_HINGE_KNEE_R,
    SC_PERSON_MAX_JOINTS
} sc_person_joint;

/// Joint names ("hips", "upperarm.L", ..., "hinge.knee.R") and each joint's parent (-1 for the root, hips).
extern const char *const sc_person_joint_names[SC_PERSON_MAX_JOINTS];
extern const int sc_person_joint_parents[SC_PERSON_MAX_JOINTS];
/// Whether a joint stretches along its own y axis (neck, thighs, skirt). Stretching joints have no children.
bool sc_person_joint_stretches(int joint);

/// The figure paints, in fc_figure_paint order: skin, shirt, lower, shoes, hair, accent, ink, open, tongue, sole.
#define SC_PERSON_PAINTS 10
extern const char *const sc_person_paint_names[SC_PERSON_PAINTS];

/// A person variant as the app resolves it from a package: the figure recipe's build and look, the face sheet, the
/// colours (sRGB), and the rest pose the files bind to (seated at a 0.45 m seat for spectators, standing in the stance
/// for athletes).
typedef struct sc_person {
    char role[48], variant[48], world[64], expressions[64];
    bool standing;
    /// A stacked (Shapes) figure, built by stadium/stacked.h; else a rounded (Field) one, built by the library.
    bool stacked;
    fc_figure_build build;
    fc_figure_look look;
    fc_face_sheet face;
    float colours[SC_PERSON_PAINTS][3];
    fc_skeleton rest;
    /// The rest length (y radius) of each stretching joint's part; 0 for a joint that does not stretch or has no part.
    float rest_stretch[SC_PERSON_MAX_JOINTS];
} sc_person;

/// The person's joints: SC_PERSON_JOINTS, or SC_PERSON_MAX_JOINTS for a stacked person (with the hinges).
int sc_person_joint_count(const sc_person *p);

/// The number of people a role lists in the package manifest (0 for a role that is not a list of people).
int sc_person_count(const sc_package *p, const char *role);
/// Reads the index-th person of a role: its world recipe (generator "figure", style "rounded" or "stacked") and its
/// expressions (generator "faces"), with the app's defaults for absent face colours. Fills the rest pose.
bool sc_person_load(const sc_package *p, const char *role, int index, sc_person *out, char *error, size_t size);

/// Rebuilds a person from a baked file's asset extras ("person": role, variant, rest, style, build, look, face): what a
/// front end needs to pose the file. Colours stay unset; the file's materials carry them.
bool sc_person_from_extras(const sc_json *person, sc_person *out, char *error, size_t size);

/// The person's parts for a skeleton and gaze (the library's for Field, the stacked figure's for Shapes), and the joint
/// each part rides on; returns the part count, or -1 if a part is one the rig does not know (a change it must learn).
int sc_person_parts(const sc_person *p, const fc_skeleton *s, float gaze_x, float gaze_y, fc_part *parts, int cap, int *joint_of);

/// The person's mouth for a signal. Curved Field lips keep the original endpoints and centre.
int sc_person_mouth(const sc_person *p, const fc_skeleton *s, int signal, fc_face_strip *out, int cap);

/// The person's rest-pose builders: seated at a given seat or fitted to a head height, standing, a wheelchair user's
/// feet; the library's for Field and the stacked port's for Shapes. seat and targets may be NULL.
void sc_person_seated(const sc_person *p, int pose, float head_height, const float *seat, const fc_hand_targets *targets, fc_skeleton *out);
void sc_person_standing(const sc_person *p, int pose, float crouch, float side, const fc_hand_targets *targets, fc_skeleton *out);
void sc_person_support_feet(const sc_person *p, fc_skeleton *s);

/// A joint's transform in the model (figure-local) space: scale first, then rotation (x, y, z, w), then translation,
/// as raylib's model animation poses and glTF's TRS compose. Scale differs from 1 only on stretching joints, along y.
typedef struct sc_joint_pose {
    float translation[3], rotation[4], scale[3];
} sc_joint_pose;

/// Every joint's transform for a posed skeleton and gaze (gaze in face space, -1 to 1 each way, as fc_figure_parts
/// takes it), for sc_person_joint_count joints. false if the parts cannot be matched to the rig.
bool sc_person_pose(const sc_person *p, const fc_skeleton *s, float gaze_x, float gaze_y, sc_joint_pose out[SC_PERSON_MAX_JOINTS]);

/// Each joint's transform relative to its parent's, as glTF nodes hold them (the root's is its model transform), for
/// the first `count` joints. Exact for these skeletons: only leaves stretch, so no parent passes a scale on.
void sc_person_local_pose(const sc_joint_pose *world, sc_joint_pose *local, int count);

// MARK: Meshes, as StadiumKit's MeshBuilder builds them

/// One paint's triangles, with the joint each vertex rides on.
typedef struct sc_person_batch {
    int paint;
    uint32_t vertex_count, index_count, vertex_capacity, index_capacity;
    float *positions, *normals;
    uint32_t *indices;
    uint8_t *joints;
} sc_person_batch;

/// Batches in first-use order, one per paint.
typedef struct sc_person_batches {
    int count;
    sc_person_batch batch[SC_PERSON_PAINTS];
} sc_person_batches;

/// A dressed person from sc_person_parts. Field fits the face, hair, hands and shirt to the rig.
/// The generic primitive builder remains available for equipment, furniture and Shapes.
void sc_person_body(const sc_person *person, const fc_part *parts, int count, const int *joint_of, bool coarse, sc_person_batches *out);

/// MeshBuilder.batches: every part tessellated with the unit sphere (14 slices by 9 bands; coarse: 10 by 6, and the
/// fine parts left out, as the distant crowd is drawn) or the unit box, positions through the part's frame and
/// normals through its inverse transpose.
void sc_person_tessellate(const fc_part *parts, int count, const int *joint_of, bool coarse, sc_person_batches *out);
/// MeshBuilder.append(strip:): a face strip as two-sided triangles, every vertex on `joint`.
void sc_person_append_strips(const fc_face_strip *strips, int count, int joint, sc_person_batches *out);
void sc_person_batches_free(sc_person_batches *b);

#ifdef __cplusplus
}
#endif

#endif
