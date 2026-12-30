// The billboard beside the Jumbotron (see stadium/billboard.h).

#include "stadium/billboard.h"

#include "internal.h"

/// Seen from the middle of the field it is to the right of the Jumbotron, on the last row of the stands and in front of the trees.
/// There its middle is in the picture on five sixths of the ring in an upright window, and all the way round in a wide one, and it
/// never is behind the Jumbotron.
#define BEARING 48.5
#define AWAY 80.0
#define FOOT 14.2

void sc_billboard_corners(sc_v3f out[4]) {
    double turn = BEARING * M_PI / 180, centre = sc_fixed_to_double(sc_field_centre().z);
    double x = AWAY * sin(turn), z = centre + AWAY * cos(turn);
    // To somebody in the middle of the field, right is this way.
    double rx = cos(turn) * SC_BILLBOARD_WIDTH / 2, rz = -sin(turn) * SC_BILLBOARD_WIDTH / 2;
    for (int k = 0; k < 4; k++) {
        double side = k == 1 || k == 2 ? 1 : -1;
        out[k] = sc_scene_xyz(x + side * rx, k < 2 ? FOOT + SC_BILLBOARD_HEIGHT : FOOT, z + side * rz);
    }
}

float sc_quad_distance(const float x[4], const float y[4], float px, float py) {
    bool inside = true;
    float nearest = INFINITY;
    for (int k = 0; k < 4; k++) {
        int next = (k + 1) % 4;
        float dx = x[next] - x[k], dy = y[next] - y[k], ax = px - x[k], ay = py - y[k];
        inside = inside && dx * ay >= dy * ax;
        float along = fminf(1, fmaxf(0, (dx * ax + dy * ay) / fmaxf(1e-4f, dx * dx + dy * dy)));
        nearest = fminf(nearest, hypotf(ax - along * dx, ay - along * dy));
    }
    return inside ? 0 : nearest;
}
