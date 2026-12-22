// Field's press-box background. Paint the ground once under the shot, so the live wear,
// subjects, ball, badge and result strip keep their existing order and timings.
#include "stadium/shots.h"
#include "stadium/diamond.h"

#include <math.h>

typedef struct field_painter {
    const sc_pinhole *camera;
    sc_canvas *canvas;
} field_painter;

static const sc_rgba grass = {0.26f, 0.51f, 0.37f, 1}, clay = {0.71f, 0.44f, 0.29f, 1};
static const sc_rgba ivory = {1, 0.97f, 0.87f, 1}, chalk = {0.99f, 0.94f, 0.82f, 0.94f};
static const sc_rgba scuff = {0.44f, 0.22f, 0.14f, 0.23f};

static void patch(field_painter p, const sc_v3f *points, int count, sc_rgba colour) {
    sc_v2f screen[32];
    if (count > (int)(sizeof screen / sizeof screen[0])) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        if (!sc_pinhole_project(p.camera, points[i], SC_CREW_W, SC_CREW_H, &screen[i].x, &screen[i].y)) {
            return;
        }
        screen[i].x *= (float)p.canvas->w / SC_CREW_W;
        screen[i].y *= (float)p.canvas->h / SC_CREW_H;
    }
    sc_canvas_paint ink = sc_canvas_solid(colour);
    sc_canvas_fill(p.canvas, screen, &count, 1, &ink);
}

static void marking(field_painter p, const sc_diamond_mark *mark, sc_rgba colour) {
    sc_v3f corners[4];
    for (int i = 0; i < 4; ++i) {
        const float *v = mark->corners[i];
        corners[i] = sc_v3f_make(v[0], v[1], v[2]);
    }
    patch(p, corners, 4, colour);
}

// Positive stadium z runs into the field. Negate it once to obtain scene coordinates.
static void diamond(field_painter p, float x, float z, float y, float r, sc_rgba colour) {
    sc_v3f corners[] = {{x, y, -z + r}, {x + r, y, -z}, {x, y, -z - r}, {x - r, y, -z}};
    patch(p, corners, 4, colour);
}

static void oval(field_painter p, float x, float z, float y, float rx, float rz, sc_rgba colour) {
    sc_v3f ring[32];
    for (int i = 0; i < 32; i++) {
        float a = i * (6.28318530718f / 32);
        ring[i] = sc_v3f_make(x + rx * cosf(a), y, -z + rz * sinf(a));
    }
    patch(p, ring, 32, colour);
}

static void bag(field_painter p, float x, float z) {
    // The 40 cm bag is rotated 45 degrees. Show the sides under the bevel at low viewing angles.
    const float r = SC_DIAMOND_BAG_HALF * 1.41421356f;
    diamond(p, x - 0.03f, z - 0.05f, 0.012f, r * 1.16f, scuff);
    sc_v3f edge[] = {{x - r, 0.01f, -z}, {x, 0.01f, -z + r}, {x + r, 0.01f, -z},
                    {x + r, 0.09f, -z}, {x, 0.09f, -z + r}, {x - r, 0.09f, -z}};
    patch(p, edge, 6, (sc_rgba){0.70f, 0.57f, 0.42f, 1});
    diamond(p, x, z, 0.09f, r, (sc_rgba){0.91f, 0.82f, 0.68f, 1});
    diamond(p, x, z, 0.09f, r * 0.86f, ivory);
}

// Simplify the long rake passes on each base path into a few broken strokes. The pattern is fixed
// to the diamond in metres, with gaps around the chalk and bases as the camera follows a moving ball.
static void rake(field_painter p, float sx, float sz) {
    static const float cuts[][3] = {{13.45f, 3.10f, 2.90f}, {14.7f, 0.44f, 1.9f}, {16.40f, 1.15f, 3.1f},
                                    {17.85f, 0.16f, 1.3f}, {18.74f, 1.91f, 1.4f}, {20.45f, 0.54f, 2.3f}};
    for (int i = 0; i < 6; i++) {
        float r = cuts[i][0], t = cuts[i][1], len = cuts[i][2];
        for (int side = 0; side < 2; side++) {
            float x = side ? t : r - t, z = side ? r - t : t, d = side ? len : -len;
            sc_v3f a = sc_scene_xyz(sx * x, 0.012f, SC_DIAMOND_Z + sz * z);
            sc_v3f b = sc_scene_xyz(sx * (x + d), 0.012f, SC_DIAMOND_Z + sz * (z - d));
            sc_v3f stripe[] = {a, {a.x + sx * 0.055f, a.y, a.z - sz * 0.055f}, b};
            patch(p, stripe, 3, (i + side) % 2 ? (sc_rgba){1, 0.79f, 0.54f, 0.19f} : scuff);
        }
    }
}

static void base_paths(field_painter p) {
    const float z = SC_DIAMOND_Z;
    // Bands of turned pile beneath the diamond. The outer grass stays visible beyond the warm clay edge.
    sc_canvas_clear(p.canvas, grass);
    for (int i = -15; i <= 15; i += 2) {
        sc_diamond_mark band = sc_diamond_rect(i * 4.6f, (i + 1) * 4.6f, -16, 175, 0);
        marking(p, &band, (sc_rgba){0.30f, 0.55f, 0.40f, 1});
    }
    diamond(p, 0, z, 0.009f, SC_DIAMOND_EDGE, (sc_rgba){0.79f, 0.52f, 0.33f, 1});
    diamond(p, 0, z, 0.011f, SC_DIAMOND_CLAY, clay);
    diamond(p, 0, z, 0.014f, SC_DIAMOND_GRASS, grass);

    for (int side = -1; side <= 1; side += 2) {
        rake(p, (float)side, 1);
        rake(p, (float)side, -1);
        const float reach = SC_DIAMOND_FOUL_REACH, d = SC_DIAMOND_FOUL_OFFSET;
        sc_v3f line[] = {{-side * d, 0.031f, -d}, {side * d, 0.031f, d},
                         {side * (reach + d), 0.031f, -reach + d}, {side * (reach - d), 0.031f, -reach - d}};
        patch(p, line, 4, chalk);
        bag(p, side * z, z);
    }
    bag(p, 0, z * 2);
    const float y = 0.034f;
    const sc_v3f plate[] = {{-0.215f, y, 0}, {0.215f, y, 0}, {0.215f, y, -0.215f}, {0, y, -0.43f}, {-0.215f, y, -0.215f}};
    patch(p, plate, 5, ivory);
}

void sc_infield_draw(const sc_infield_view *view, sc_canvas *canvas) {
    field_painter p = {&view->camera, canvas};
    base_paths(p);
    // Heights and radii from the Field mound profile. Its top is level with the pitcher's feet.
    float z = -view->rubber.z, top = view->rubber.y;
    oval(p, 0, z, 0.012f, 2.7f, 2.7f, (sc_rgba){0.60f, 0.34f, 0.21f, 1});
    oval(p, 0, z, 0.172f, 2.2f, 2.2f, clay);
    oval(p, 0, z, top, 0.80f, 0.80f, (sc_rgba){0.78f, 0.51f, 0.33f, 1});
    oval(p, 0, z - 0.15f, top, 0.59f, 0.26f, scuff);

    sc_diamond_mark marks[SC_DIAMOND_MARKS];
    sc_diamond_marks(z, top, marks);
    for (int i = 0; i < SC_DIAMOND_MARKS; ++i) {
        marking(p, &marks[i], i == SC_DIAMOND_RUBBER ? ivory : chalk);
    }
    for (int i = 0; i < view->count; i++) {
        sc_v3f at = view->contacts[i];
        oval(p, at.x - 0.14f, -at.z - 0.13f, at.y, 0.48f, 0.28f, (sc_rgba){0.08f, 0.08f, 0.12f, 0.15f});
        oval(p, at.x, -at.z, at.y, 0.33f, 0.17f, (sc_rgba){0.08f, 0.08f, 0.12f, 0.18f});
    }
}
