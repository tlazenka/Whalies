// Field's shirt in the spine frame. The bake, the portrait and clothing marks share this profile.
#ifndef STADIUM_SHIRT_H
#define STADIUM_SHIRT_H

#include <stdbool.h>
#include "FieldConstruction.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { SC_SHIRT_RINGS = 16, SC_SHIRT_SIDES = 16 };
typedef struct sc_shirt_ring {
    float y, width, depth; // Height above the hip and the two radii, in metres.
    float at; // Fraction of hip-to-neck height in the pattern.
} sc_shirt_ring;

typedef struct sc_shirt {
    int count;
    sc_shirt_ring ring[SC_SHIRT_RINGS];
} sc_shirt;

sc_shirt sc_shirt_make(const fc_figure_build *build, bool coarse);
/// Slices wrap from the front (-z) toward +x. The normal may be NULL.
void sc_shirt_vertex(const sc_shirt *shirt, int row, int slice, float point[3], float normal[3]);
/// Surface of the shirt at a mark in spine coordinates, with a signed depth and outward unit normal.
bool sc_shirt_surface(const sc_shirt *shirt, float x, float y, bool back, float *z, float normal[3]);
/// Whether a quad uses the accent paint.
bool sc_shirt_accent(const sc_shirt *shirt, int pattern, int row, int slice);
/// The construction volumes replaced by the continuous garment.
bool sc_shirt_part(const char *name);
/// Adjust a copy of an existing limb for display, leaving its joint and contact geometry alone.
void sc_fit_clothing(fc_part *part, int sleeves);

#ifdef __cplusplus
}
#endif
#endif
