// The wheelchair as parts the runtime places (milestone 2c).
//
// The app draws a wheelchair user's chair with them, built in Swift from the occupant's skeleton (SupportArt.wheelchair):
// a deck when their seat stands higher than the chair's, the seat and back, the wheels on the deck, the frame tubes
// and the footplate under their soles. The placement model is unchanged. Field uses a separate finish below.
// Most of the model never changes with the occupant; the
// rest moves or stretches, so the chair is three assets: the fixed part, the wheels (which ride on the deck's top) and
// one frame box, placed as the deck, the footplate and each tube that runs to the deck or the footplate.

#include <math.h>
#include <string.h>

#include "stadium/art.h"
#include "stadium/people.h"
#include "stadium/places.h"

const char *const sc_wheelchair_part_names[SC_WHEELCHAIR_PARTS] = {"wheelchair", "wheelchair-wheels", "wheelchair-box"};
const char *const sc_support_paint_names[SC_SUPPORT_PAINTS] = {"frame", "cushion", "tyre"};
const float sc_support_field_colours[SC_SUPPORT_PAINTS][3] = {{0.32f, 0.36f, 0.42f}, {0.2f, 0.42f, 0.62f}, {0.1f, 0.1f, 0.11f}};

typedef struct {
    fc_part *out;
    int *asset_of;
    int cap, n;
} part_list;

static void add_part(part_list *l, int asset, const char *name, int shape, const float c[3], const float ax[3], const float ay[3],
                     const float az[3], const float r[3], int paint) {
    if (l->out && l->n < l->cap) {
        fc_part *p = &l->out[l->n];
        memset(p, 0, sizeof *p);
        strncpy(p->name, name, sizeof p->name - 1);
        p->shape = shape;
        p->slot = paint;
        memcpy(p->centre, c, sizeof p->centre);
        memcpy(p->ax, ax, sizeof p->ax);
        memcpy(p->ay, ay, sizeof p->ay);
        memcpy(p->az, az, sizeof p->az);
        memcpy(p->radii, r, sizeof p->radii);
        if (l->asset_of) {
            l->asset_of[l->n] = asset;
        }
    }
    l->n++;
}

enum { ELLIPSOID = 0, BOX = 1 };
static const float X[3] = {1, 0, 0}, Y[3] = {0, 1, 0}, Z[3] = {0, 0, 1};

/// SupportArt.block: an upright part.
static void block(part_list *l, int asset, const char *name, float cx, float cy, float cz, float rx, float ry, float rz, int paint, int shape) {
    float c[3] = {cx, cy, cz}, r[3] = {rx, ry, rz};
    add_part(l, asset, name, shape, c, X, Y, Z, r, paint);
}

// FigureRig's vector helpers.
static float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float length3(const float v[3]) { return sqrtf(dot3(v, v)); }

static void unit3(const float v[3], float out[3]) {
    float n = length3(v);
    if (n > 1e-6f) {
        out[0] = v[0] / n, out[1] = v[1] / n, out[2] = v[2] / n;
    } else {
        out[0] = 0, out[1] = 1, out[2] = 0;
    }
}

/// FigureConstruction.segment with no overlap: a box from a to b, its y along the segment and its x near the right.
static void segment(part_list *l, int asset, const char *name, const float a[3], const float b[3], float radius, float depth, int paint) {
    float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, y[3], x[3], z[3];
    // FigureConstruction.along.
    unit3(d, y);
    float ref[3] = {fabsf(y[0]) < 0.9f ? 1.0f : 0.0f, 0, fabsf(y[0]) < 0.9f ? 0.0f : 1.0f};
    float k = dot3(ref, y), off[3] = {ref[0] - y[0] * k, ref[1] - y[1] * k, ref[2] - y[2] * k};
    unit3(off, x);
    z[0] = x[1] * y[2] - x[2] * y[1];
    z[1] = x[2] * y[0] - x[0] * y[2];
    z[2] = x[0] * y[1] - x[1] * y[0];
    float half = length3(d) / 2;
    float c[3] = {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2}, r[3] = {radius, half, depth};
    add_part(l, asset, name, BOX, c, x, y, z, r, paint);
}

float sc_wheelchair_footplate(const fc_figure_build *b, const fc_skeleton *s) {
    float soles = fminf(s->toes[0][1], s->toes[1][1]);
    return soles - b->foot * b->head * 0.4f;
}

/// SupportArt.wheelchair, in its order. The deck top is where the wheels stand; `wheels_on` is where the wheels' parts
/// are built (the deck top, or 0 for the wheels' own asset); `occupant` adds the parts that follow the occupant.
static void wheelchair(part_list *l, float seatHeight, float deckTop, float wheels_on, const fc_figure_build *b, const fc_skeleton *s,
                       bool rounded, bool fixed, bool wheels, bool occupant) {
    float floor = -seatHeight;
    const float r = SC_WHEELCHAIR_WHEEL_RADIUS;
    int soft = rounded ? ELLIPSOID : BOX;
    if (occupant && deckTop > floor + 0.005f) {
        float half = (deckTop - floor) / 2;
        block(l, SC_WHEELCHAIR_BOX, "deck", 0, floor + half, -0.05f, 0.55f, half, 0.62f, SC_SUPPORT_FRAME, BOX);
    }
    if (fixed) {
        block(l, SC_WHEELCHAIR_CHAIR, "wheelchair-seat", 0, -0.03f, -0.02f, 0.23f, 0.03f, 0.22f, SC_SUPPORT_CUSHION, soft);
        block(l, SC_WHEELCHAIR_CHAIR, "wheelchair-back", 0, 0.22f, 0.24f, 0.23f, 0.2f, 0.025f, SC_SUPPORT_CUSHION, soft);
    }
    float axle_y = wheels_on + r, axle_z = 0.12f;
    float footplate = occupant ? sc_wheelchair_footplate(b, s) : 0;
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        float x = sx * 0.3f;
        if (wheels) {
            float c[3] = {x, axle_y, axle_z}, rw[3] = {0.018f, r, r};
            add_part(l, SC_WHEELCHAIR_WHEELS, "wheel", ELLIPSOID, c, X, Y, Z, rw, SC_SUPPORT_TYRE);
            float cr[3] = {x + sx * 0.03f, axle_y, axle_z}, rr[3] = {0.008f, r * 0.86f, r * 0.86f};
            add_part(l, SC_WHEELCHAIR_WHEELS, "hand-rim", ELLIPSOID, cr, X, Y, Z, rr, SC_SUPPORT_FRAME);
            block(l, SC_WHEELCHAIR_WHEELS, "caster", sx * 0.2f, wheels_on + 0.05f, -0.32f, 0.02f, 0.05f, 0.05f, SC_SUPPORT_TYRE, ELLIPSOID);
        }
        if (occupant) {
            float a[3] = {sx * 0.22f, -0.05f, -0.2f}, e[3] = {sx * 0.2f, deckTop + 0.1f, -0.32f};
            segment(l, SC_WHEELCHAIR_BOX, "frame", a, e, 0.014f, 0.014f, SC_SUPPORT_FRAME);
        }
        if (fixed) {
            float a[3] = {sx * 0.22f, 0.4f, 0.26f}, e[3] = {sx * 0.22f, -0.05f, 0.2f};
            segment(l, SC_WHEELCHAIR_CHAIR, "frame", a, e, 0.014f, 0.014f, SC_SUPPORT_FRAME);
        }
        if (occupant) {
            const float *toe = s->toes[side];
            float a[3] = {sx * 0.2f, -0.05f, -0.2f}, e[3] = {sx * 0.16f, footplate, toe[2] + 0.1f};
            segment(l, SC_WHEELCHAIR_BOX, "frame", a, e, 0.012f, 0.012f, SC_SUPPORT_FRAME);
        }
    }
    if (occupant) {
        float toeZ = (s->toes[0][2] + s->toes[1][2]) / 2;
        block(l, SC_WHEELCHAIR_BOX, "footplate", 0, footplate - 0.01f, toeZ + 0.06f, 0.18f, 0.01f, 0.12f, SC_SUPPORT_FRAME, BOX);
    }
}

/// SupportArt.wheelchair's deck top: the floor, or the chair's standard seat below a higher fitted seat.
static float deck_top(float seatHeight) {
    float floor = -seatHeight, ground = fminf(-SC_WHEELCHAIR_SEAT, -0.2f);
    return fmaxf(floor, ground);
}

int sc_wheelchair_parts(const fc_figure_build *b, const fc_skeleton *s, bool rounded, fc_part *out, int *asset_of, int cap) {
    part_list l = {out, asset_of, cap, 0};
    float top = deck_top(s->seatHeight);
    wheelchair(&l, s->seatHeight, top, top, b, s, rounded, true, true, true);
    return l.n;
}

int sc_wheelchair_asset_parts(int part, bool rounded, fc_part *out, int cap) {
    part_list l = {out, NULL, cap, 0};
    if (part == SC_WHEELCHAIR_BOX) {
        block(&l, SC_WHEELCHAIR_BOX, "frame-box", 0, 0, 0, 1, 1, 1, SC_SUPPORT_FRAME, BOX);
    } else if (part == SC_WHEELCHAIR_CHAIR || part == SC_WHEELCHAIR_WHEELS) {
        wheelchair(&l, 0, 0, 0, NULL, NULL, rounded, part == SC_WHEELCHAIR_CHAIR, part == SC_WHEELCHAIR_WHEELS, false);
    }
    return l.n;
}

/// A part's frame as a rotation's columns.
static void rotation_of_part(const fc_part *p, float q[4]) {
    // The columns are the part's axes, right-handed: z = x cross y.
    double c[3][3];
    for (int k = 0; k < 3; k++) {
        c[0][k] = p->ax[k], c[1][k] = p->ay[k], c[2][k] = p->az[k];
    }
    double trace = c[0][0] + c[1][1] + c[2][2], x, y, z, w;
    if (trace > 0) {
        double s = sqrt(trace + 1) * 2;
        w = s / 4, x = (c[1][2] - c[2][1]) / s, y = (c[2][0] - c[0][2]) / s, z = (c[0][1] - c[1][0]) / s;
    } else if (c[0][0] > c[1][1] && c[0][0] > c[2][2]) {
        double s = sqrt(1 + c[0][0] - c[1][1] - c[2][2]) * 2;
        w = (c[1][2] - c[2][1]) / s, x = s / 4, y = (c[1][0] + c[0][1]) / s, z = (c[2][0] + c[0][2]) / s;
    } else if (c[1][1] > c[2][2]) {
        double s = sqrt(1 + c[1][1] - c[0][0] - c[2][2]) * 2;
        w = (c[2][0] - c[0][2]) / s, x = (c[1][0] + c[0][1]) / s, y = s / 4, z = (c[2][1] + c[1][2]) / s;
    } else {
        double s = sqrt(1 + c[2][2] - c[0][0] - c[1][1]) * 2;
        w = (c[0][1] - c[1][0]) / s, x = (c[2][0] + c[0][2]) / s, y = (c[2][1] + c[1][2]) / s, z = s / 4;
    }
    double n = sqrt(x * x + y * y + z * z + w * w);
    if (w < 0) {
        n = -n;
    }
    q[0] = (float)(x / n), q[1] = (float)(y / n), q[2] = (float)(z / n), q[3] = (float)(w / n);
}

int sc_wheelchair_place(const fc_figure_build *b, const fc_skeleton *s, sc_placement *out, int cap) {
    fc_part parts[32];
    int asset_of[32];
    int n = sc_wheelchair_parts(b, s, true, parts, asset_of, 32);
    int count = 0;
    bool chair = false, wheels = false;
    float top = deck_top(s->seatHeight);
    for (int i = 0; i < n && i < 32; i++) {
        sc_placement p;
        memset(&p, 0, sizeof p);
        p.part = asset_of[i];
        p.trs.rotation[3] = 1;
        p.trs.scale[0] = p.trs.scale[1] = p.trs.scale[2] = 1;
        if (asset_of[i] == SC_WHEELCHAIR_CHAIR) {
            // Once, where its first part comes: it never moves in the figure frame.
            if (chair) {
                continue;
            }
            chair = true;
        } else if (asset_of[i] == SC_WHEELCHAIR_WHEELS) {
            if (wheels) {
                continue;
            }
            wheels = true;
            p.trs.translation[1] = top;
        } else {
            memcpy(p.trs.translation, parts[i].centre, sizeof p.trs.translation);
            rotation_of_part(&parts[i], p.trs.rotation);
            memcpy(p.trs.scale, parts[i].radii, sizeof p.trs.scale);
        }
        if (out && count < cap) {
            out[count] = p;
        }
        count++;
    }
    return count;
}

// MARK: Field finish

// An octagonal plan keeps the full contact plane and rounds the corners even when a deck
// or tube is scaled to an occupant. Caps are flat, with separate normals for the edges.
static void slab(sc_art *a, int paint, float x, float y, float z, float w, float h, float d, float cut) {
    float u = w * (1 - cut), v = d * (1 - cut);
    const float edge[][2] = {{-u, -d}, {u, -d}, {w, -v}, {w, v}, {u, d}, {-u, d}, {-w, v}, {-w, -v}};
    for (int i = 0; i < 8; i++) {
        float l = edge[i][0], f = edge[i][1], r = edge[(i + 1) % 8][0], b = edge[(i + 1) % 8][1];
        float len = hypotf(r - l, b - f);
        const float normal[] = {(b - f) / len, 0, (l - r) / len};
        const float wall[][3] = {{x + l, y - h, z + f}, {x + r, y - h, z + b}, {x + r, y + h, z + b}, {x + l, y + h, z + f}};
        sc_art_quad(a, paint, wall, normal);
        for (int sign = -1; sign <= 1; sign += 2) {
            float level = y + sign * h;
            const float n[] = {0, sign, 0};
            const float face[][3] = {{x, level, z}, {x + l, level, z + f}, {x + r, level, z + b}};
            sc_art_triangle(a, paint, face, n);
        }
    }
}

// One turn of a hollow rim about the axle. The outer diameter, track, and floor contacts
// are those of SupportArt. A sloped shoulder catches light along the near tyre.
static void hoop(sc_art *a, int paint, float x, float y, float z, float half, float outer, float inner, int sides, bool bevel) {
    float lip = bevel ? 0.007f : 0;
    const float profile[][2] = {{-half, inner}, {half, inner}, {half, outer - lip}, {half - lip, outer},
                                {lip - half, outer}, {-half, outer - lip}};
    const float tau = 6.28318530718f;
    for (int i = 0; i < sides; i++) {
        float l = tau * i / sides, r = tau * ((i + 1) % sides) / sides;
        float c = cosf(l), s = sinf(l), u = cosf(r), v = sinf(r);
        for (int j = 0; j < 6; j++) {
            const float *p = profile[j], *q = profile[(j + 1) % 6];
            float dx = q[0] - p[0], dr = q[1] - p[1], length = hypotf(dx, dr);
            if (length == 0) {
                continue;
            }
            float mid = (i + 0.5f) * tau / sides;
            const float n[] = {dr / length, -dx * cosf(mid) / length, -dx * sinf(mid) / length};
            const float quad[][3] = {{x + p[0], y + c * p[1], z + s * p[1]}, {x + p[0], y + u * p[1], z + v * p[1]},
                                     {x + q[0], y + u * q[1], z + v * q[1]}, {x + q[0], y + c * q[1], z + s * q[1]}};
            sc_art_quad(a, paint, quad, n);
        }
    }
}

static void wheel_set(sc_art *a, bool distant) {
    const float r = SC_WHEELCHAIR_WHEEL_RADIUS;
    for (int side = -1; side <= 1; side += 2) {
        float x = side * 0.3f;
        int sides = distant ? 12 : 24, spokes = distant ? 3 : 6;
        hoop(a, SC_SUPPORT_TYRE, x, r, 0.12f, 0.018f, r, r - 0.032f, sides, !distant);
        hoop(a, SC_SUPPORT_FRAME, x + side * 0.03f, r, 0.12f, 0.008f, 0.86f * r, 0.86f * r - 0.014f, sides, false);
        // Diameters in the tyre plane, with three stand-offs joining the hand rim.
        for (int i = 0; i < spokes; i++) {
            double rad = 3.141592653589793 * i / spokes;
            sc_affine axis = sc_affine_translation(x, r, 0.12), turn = sc_affine_turn_x(rad);
            sc_affine spoke = sc_affine_compose(&axis, &turn);
            sc_art_box(a, SC_SUPPORT_FRAME, &spoke, 0.009, 2 * (r - 0.028), distant ? 0.016 : 0.010);
        }
        if (!distant) {
            for (int j = 0; j < 3; j++) {
                double t = j * 2.094395102393195;
                sc_affine peg = sc_affine_translation(x + side * 0.016, r + 0.25 * cos(t), 0.12 + 0.25 * sin(t));
                sc_art_box(a, SC_SUPPORT_FRAME, &peg, 0.03, 0.012, 0.012);
            }
        }
        sc_affine hub = sc_affine_translation(side * 0.27, r, 0.12);
        sc_art_box(a, SC_SUPPORT_FRAME, &hub, 0.11, 0.054, 0.054);
        // Split fork from the moving front frame to either side of the small caster.
        float cx = side * 0.2f;
        hoop(a, SC_SUPPORT_TYRE, cx, 0.05f, -0.32f, 0.015f, 0.05f, 0.018f, distant ? 8 : 12, false);
        for (int k = -1; k <= 1; k += 2) {
            sc_affine fork = sc_affine_translation(cx + k * 0.019, 0.08, -0.32);
            sc_art_box(a, SC_SUPPORT_FRAME, &fork, 0.008, 0.066, 0.018);
        }
        sc_affine crown = sc_affine_translation(cx, 0.108, -0.32);
        sc_art_box(a, SC_SUPPORT_FRAME, &crown, 0.046, 0.016, 0.020);
        sc_affine pin = sc_affine_translation(cx, 0.05, -0.32);
        sc_art_box(a, SC_SUPPORT_FRAME, &pin, 0.05, 0.028, 0.028);
    }
}

static void chair_frame(sc_art *a, bool distant) {
    slab(a, SC_SUPPORT_CUSHION, 0, -0.03f, -0.02f, 0.23f, 0.03f, 0.22f, 0.14f);
    slab(a, SC_SUPPORT_CUSHION, 0, 0.22f, 0.24f, 0.23f, 0.2f, 0.025f, 0.18f);
    for (int side = -1; side <= 1; side += 2) {
        float x = side * 0.22f;
        sc_affine rail = sc_affine_translation(x, -0.06, 0);
        sc_art_box(a, SC_SUPPORT_FRAME, &rail, 0.028, 0.028, 0.42);
        sc_affine post = sc_affine_translation(x, -0.124, 0.12);
        sc_art_box(a, SC_SUPPORT_FRAME, &post, 0.03, 0.152, 0.036);
        sc_affine upright = sc_affine_translation(x, 0.186, 0.23), tilt = sc_affine_turn_x(atan2(0.06, 0.45));
        sc_affine back = sc_affine_compose(&upright, &tilt);
        sc_art_box(a, SC_SUPPORT_FRAME, &back, 0.028, 0.5, 0.028);
        if (!distant) {
            slab(a, SC_SUPPORT_CUSHION, x, 0.425f, 0.308f, 0.019f, 0.019f, 0.069f, 0.35f);
        }
    }
}

void sc_field_wheelchair_mesh(int part, bool distant, sc_person_batches *out) {
    *out = (sc_person_batches){0};
    sc_art a = {0};
    for (int i = 0; i < SC_SUPPORT_PAINTS; i++) {
        // Material slots only. The baker supplies the actual package colours.
        sc_art_simple(&a, sc_support_paint_names[i], (double[]){0, 0, 0}, false, false);
    }
    if (part == SC_WHEELCHAIR_CHAIR) {
        chair_frame(&a, distant);
    } else if (part == SC_WHEELCHAIR_WHEELS) {
        wheel_set(&a, distant);
    } else if (part == SC_WHEELCHAIR_BOX) {
        slab(&a, SC_SUPPORT_FRAME, 0, 0, 0, 1, 1, 1, 0.12f);
    }
    // Transfer the mesh arrays to the unskinned support batches.
    for (int i = 0; i < a.count; i++) {
        sc_art_batch *b = &a.batch[i];
        if (b->index_count) {
            out->batch[out->count++] = (sc_person_batch){.paint = i, .vertex_count = b->vertex_count, .index_count = b->index_count,
                .positions = b->positions, .normals = b->normals, .indices = b->indices};
            *b = (sc_art_batch){0};
        }
    }
    sc_art_free(&a);
}

// MARK: Chair

const char *const sc_chair_part_names[SC_CHAIR_PARTS] = {"chair-cushion", "chair-frame"};

int sc_chair_parts(const fc_figure_build *b, const fc_skeleton *s, bool rounded, fc_part *out, int *asset_of, int cap) {
    part_list l = {out, asset_of, cap, 0};
    float h = b->head, floor = -s->seatHeight;
    float half = fmaxf(0.2f, b->hips * (b->width * b->head) / 2 + b->limb * h * 2.2f);
    float thigh = b->thigh * h;
    int soft = rounded ? ELLIPSOID : BOX;
    block(&l, SC_CHAIR_CUSHION, "seat-pan", 0, -0.03f, -thigh * 0.3f + 0.06f, half, 0.03f, thigh * 0.48f + 0.06f, SC_SUPPORT_CUSHION, soft);
    block(&l, SC_CHAIR_CUSHION, "seat-back", 0, 0.24f, 0.2f + b->chest * h * 0.3f, half, 0.22f, 0.025f, SC_SUPPORT_CUSHION, soft);
    float stem = fmaxf(0.02f, (-0.06f - floor) / 2);
    if (rounded) {
        block(&l, SC_CHAIR_FRAME, "seat-pedestal", 0, floor + stem, 0.02f, 0.06f, stem, 0.06f, SC_SUPPORT_FRAME, ELLIPSOID);
        block(&l, SC_CHAIR_FRAME, "seat-foot", 0, floor + 0.015f, 0.02f, 0.2f, 0.015f, 0.2f, SC_SUPPORT_FRAME, ELLIPSOID);
    } else {
        for (int side = 0; side < 2; side++) {
            float sx = side == 0 ? -1.0f : 1.0f;
            block(&l, SC_CHAIR_FRAME, "seat-side", sx * (half - 0.02f), floor + stem, -thigh * 0.2f + 0.08f, 0.02f, stem, thigh * 0.4f,
                  SC_SUPPORT_FRAME, BOX);
        }
    }
    return l.n;
}

int sc_chair_place(const fc_figure_build *b, const fc_skeleton *s, bool rounded, sc_placement *out, int cap) {
    fc_part parts[8];
    int asset_of[8];
    int n = sc_chair_parts(b, s, rounded, parts, asset_of, 8);
    for (int i = 0; i < n && out && i < cap; i++) {
        memset(&out[i], 0, sizeof out[i]);
        out[i].part = asset_of[i];
        memcpy(out[i].trs.translation, parts[i].centre, sizeof out[i].trs.translation);
        out[i].trs.rotation[3] = 1;
        memcpy(out[i].trs.scale, parts[i].radii, sizeof out[i].trs.scale);
    }
    return n;
}
