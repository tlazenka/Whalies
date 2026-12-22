// The checks a baked person file and a drawn file pass, shared by the Field and Shapes bake tests.

#ifndef STADIUM_BAKED_FILE_H
#define STADIUM_BAKED_FILE_H

#include "stadium/bake.h"
#include "stadium/people.h"

/// The file's skeleton, meshes, paints and extras against the person, at rest and posed by the rig.
void expect_person_file(const sc_package *pkg, const sc_person *person, const sc_baked *a);

/// What a drawn file (stadium-glb-3) should hold: its meshes' names and MeshBuilder's batches, each paint's name and
/// sRGB, the roughness the package's people are drawn with, and the head's pivot where it turns with the head.
typedef struct drawn_expectation {
    int mesh_count;
    const char *mesh_names[8];
    sc_person_batches meshes[8];
    const char *paint_names[96];
    double srgb[96][3];
    float roughness;
    bool library;
    const float *pivot;
} drawn_expectation;

/// No skin; the meshes in order, each on an untransformed root, bit for bit; the paints; the profile and extras.
/// Frees the expectation's batches.
void expect_drawn_file(const sc_package *pkg, const sc_baked *a, drawn_expectation *e);

/// The collectible's face file and the face itself (pupils on the head, mouths lifted off it, Field's centred).
void expect_collectible_face(const sc_package *pkg, const sc_baked *a, bool constructed, bool rounded, float roughness);

#endif
