// The billboard beside the Jumbotron: a film poster with Ada Lovelace and Countee Cullen, who have their desks behind it. A
// bubble that is carried onto it and let go there leads in.
//
// Only this version of the ride has it, and the core doesn't know of it. To the core that bubble is one like any other, so
// what is recorded and replayed is the same as before. While somebody is at the desks, the ride stands still.

#ifndef STADIUM_BILLBOARD_H
#define STADIUM_BILLBOARD_H

#include <stdbool.h>

#include "stadium/presentation.h"

#ifdef __cplusplus
extern "C" {
#endif

/// Its picture in metres: four to three, as British film posters are, and as high as the Jumbotron's.
#define SC_BILLBOARD_WIDTH 18.0f
#define SC_BILLBOARD_HEIGHT 13.5f

/// So many ticks after a bubble has come onto it, the green is all there.
#define SC_BILLBOARD_GLOW 6
/// A bubble's middle may be so far beside it, points.
#define SC_BILLBOARD_BESIDE 6.0f

typedef struct sc_billboard {
    /// There is something behind it. Otherwise it is a picture, and letting go of a bubble there means nothing. A new game keeps this.
    bool leads;
    /// How long somebody has held a bubble over it, 0...SC_BILLBOARD_GLOW ticks. Meanwhile it says whose the portraits are, and if
    /// it leads in it is green.
    int lit;
    /// Somebody has let go there, and is to be led in. Whoever does that takes it back.
    bool chosen;
} sc_billboard;

/// The corners of its picture in viewer order (top left, top right, bottom right, bottom left), as
/// sc_camera_jumbotron_corners has the board's.
void sc_billboard_corners(sc_v3f out[4]);
/// How far a point of the view is from this quadrilateral, given clockwise; 0 on it.
float sc_quad_distance(const float x[4], const float y[4], float px, float py);

#ifdef __cplusplus
}
#endif

#endif
