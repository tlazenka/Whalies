// The seating as parts the runtime places (milestone 2c).
//
// fc_build_seating rebuilds every chair along the three rows for each session, from where its occupants sit. Here the
// same rows are five parts, each built once in one frame, and a list of where each goes. The library lists the pieces
// it draws the rows from, in its order (fc_seating_pieces), and builds each (fc_build_seat_piece); sc_seating_draw
// rebuilds the seating from them, and the tests require it to equal fc_build_seating bit for bit.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/places.h"

const char *const sc_seat_part_names[SC_SEAT_PARTS] = {"seat-chair", "seat-booster", "seat-step", "seat-bracket", "seat-end-plate"};

// MARK: Placements

void sc_place_point(const sc_glb_trs *t, const float p[3], double out[3]) {
    double s[3] = {(double)t->scale[0] * p[0], (double)t->scale[1] * p[1], (double)t->scale[2] * p[2]};
    double x = t->rotation[0], y = t->rotation[1], z = t->rotation[2], w = t->rotation[3];
    // v + 2w (u x v) + 2 u x (u x v), u = (x, y, z).
    double c1[3] = {y * s[2] - z * s[1], z * s[0] - x * s[2], x * s[1] - y * s[0]};
    double c2[3] = {y * c1[2] - z * c1[1], z * c1[0] - x * c1[2], x * c1[1] - y * c1[0]};
    for (int k = 0; k < 3; k++) {
        out[k] = t->translation[k] + s[k] + 2 * w * c1[k] + 2 * c2[k];
    }
}

void sc_place_normal(const sc_glb_trs *t, const float n[3], double out[3]) {
    sc_glb_trs r = *t;
    r.translation[0] = r.translation[1] = r.translation[2] = 0;
    r.scale[0] = r.scale[1] = r.scale[2] = 1;
    float g[3] = {n[0] / t->scale[0], n[1] / t->scale[1], n[2] / t->scale[2]};
    sc_place_point(&r, g, out);
    double l = sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
    for (int k = 0; k < 3; k++) {
        out[k] /= l;
    }
}

/// A proper rotation's unit quaternion (x, y, z, w) from its matrix's columns, with w >= 0.
static void rotation_of(double c[3][3], float q[4]) {
    // m[row][column] = c[column][row].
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

// MARK: The library's pieces

/// The library's pieces in fc_build_seating's order (fc_seating_pieces), allocated; *n receives the count.
static fc_seat_piece *seating_pieces(const fc_params *venue, const fc_seat *occupied, int count, int *n) {
    *n = fc_seating_pieces(venue, occupied, count, NULL, 0);
    fc_seat_piece *all = malloc(sizeof(fc_seat_piece) * (size_t)(*n > 0 ? *n : 1));
    if (all) {
        *n = fc_seating_pieces(venue, occupied, count, all, *n);
    } else {
        *n = 0;
    }
    return all;
}

/// The library's kinds are the parts, in the same order.
static int part_of(int kind) {
    switch (kind) {
        case FC_SEAT_PIECE_CHAIR:
            return SC_SEAT_CHAIR;
        case FC_SEAT_PIECE_BOOSTER:
            return SC_SEAT_BOOSTER;
        case FC_SEAT_PIECE_STEP:
            return SC_SEAT_STEP;
        case FC_SEAT_PIECE_BRACKET:
            return SC_SEAT_BRACKET;
        default:
            return SC_SEAT_END_PLATE;
    }
}

void sc_seating_draw(fc_mesh *mesh, const fc_params *venue, const fc_seat *occupied, int count) {
    if (!mesh) {
        return;
    }
    int n;
    fc_seat_piece *all = seating_pieces(venue, occupied, count, &n);
    for (int i = 0; all && i < n; i++) {
        fc_build_seat_piece(mesh, &all[i]);
    }
    free(all);
}

// MARK: The parts in their own frame, and where they go

/// A part at its own frame in stadium coordinates: the seat frame at arc angle 0 about an origin at 0. Every seat frame
/// is this one turned about y, so a part built here and turned is the part built there. The booster and the step are
/// one metre tall, the booster's base on the floor, so that a placement scales them to an occupant.
static fc_seat_piece part_piece(int part) {
    static const int kinds[SC_SEAT_PARTS] = {FC_SEAT_PIECE_CHAIR, FC_SEAT_PIECE_BOOSTER, FC_SEAT_PIECE_STEP, FC_SEAT_PIECE_BRACKET,
                                             FC_SEAT_PIECE_END_PLATE};
    fc_seat_piece p;
    memset(&p, 0, sizeof p);
    p.kind = kinds[part];
    p.x[0] = -1, p.y[1] = 1, p.z[2] = 1;
    p.height = 1;
    p.side = 1;
    p.field_finish = 1;
    return p;
}

void sc_seat_part_build(int part, fc_mesh *mesh) {
    if (!mesh || part < 0 || part >= SC_SEAT_PARTS) {
        return;
    }
    fc_seat_piece p = part_piece(part);
    fc_build_seat_piece(mesh, &p);
}

/// A piece's placement in the scene. A part point q sits at local (-q.x, q.y, -q.z) of its seat frame, which goes to
/// F (o + R local) in the scene (F negates z): the rotation's columns are F(-x), F(y) and F(-z) of the frame, a turn
/// about y.
static sc_placement placement(const fc_seat_piece *p) {
    sc_placement out;
    memset(&out, 0, sizeof out);
    out.part = part_of(p->kind);
    double c[3][3] = {{-p->x[0], -p->x[1], p->x[2]}, {p->y[0], p->y[1], -p->y[2]}, {-p->z[0], -p->z[1], p->z[2]}};
    double t[3] = {p->origin[0], p->origin[1], -(double)p->origin[2]};
    double s[3] = {1, 1, 1};
    if (out.part == SC_SEAT_BOOSTER) {
        // On its base (the standard pan), scaled to the occupant: local y = base + h * q.y.
        t[1] += p->base;
        s[1] = p->height;
    } else if (out.part == SC_SEAT_STEP) {
        s[1] = p->height;
    } else if (out.part == SC_SEAT_END_PLATE && p->side < 0) {
        // The left plate is the right one turned half round about the vertical through local z = 0.04 (part z = -0.04):
        // q -> (-q.x, q.y, -q.z - 0.08), so the rotation's x and z columns turn over and the origin moves 0.08 along -z.
        for (int k = 0; k < 3; k++) {
            t[k] -= 0.08 * c[2][k];
            c[0][k] = -c[0][k];
            c[2][k] = -c[2][k];
        }
    }
    rotation_of(c, out.trs.rotation);
    for (int k = 0; k < 3; k++) {
        out.trs.translation[k] = (float)t[k];
        out.trs.scale[k] = (float)s[k];
    }
    return out;
}

int sc_seating_place(const fc_params *venue, const fc_seat *occupied, int count, sc_placement *out, int cap) {
    if (!out) {
        return fc_seating_pieces(venue, occupied, count, NULL, 0);
    }
    int n;
    fc_seat_piece *all = seating_pieces(venue, occupied, count, &n);
    for (int i = 0; all && i < n && i < cap; i++) {
        out[i] = placement(&all[i]);
    }
    free(all);
    return n;
}

// MARK: The seating's parameters

/// Every key fc_build_seating reads (read_plan and row_chairs), with its default.
static int seating_keys(const fc_params *q, char keys[][32], double *values, int cap) {
    int n = 0;
#define KEY(name, fallback)                                      \
    do {                                                         \
        if (n < cap) {                                           \
            snprintf(keys[n], 32, "%s", name);                   \
            values[n] = fc_params_get(q, keys[n], (fallback));   \
        }                                                        \
        n++;                                                     \
    } while (0)
    int rows = (int)fc_params_get(q, "rows", 3);
    rows = rows < 1 ? 1 : rows > 3 ? 3 : rows;
    KEY("rows", 3);
    const float r[3] = {70, 74, 78}, fl[3] = {2.0f, 4.5f, 7.0f};
    char key[32];
    for (int i = 0; i < rows; i++) {
        snprintf(key, sizeof key, "row%d.radius", i);
        KEY(key, r[i]);
        snprintf(key, sizeof key, "row%d.floor", i);
        KEY(key, fl[i]);
    }
    KEY("seats", 64);
    KEY("start", 0.5);
    KEY("field.cx", 0.0);
    KEY("field.cz", 45.0);
    KEY("seat.pitch", 0.62);
    KEY("seat.fieldFinish", 0);
    KEY("aisle.every", 8);
    KEY("aisle.half", 0.8);
    KEY("bay.count", 2);
    KEY("bay.clear", 1.6);
    KEY("bay.rightward", 1.0);
    int bays = (int)fc_params_get(q, "bay.count", 2);
    for (int b = 0; b < bays && b < 8; b++) {
        snprintf(key, sizeof key, "bay%d.seat", b);
        KEY(key, b == 0 ? 6 : 38);
    }
#undef KEY
    return n;
}

sc_json *sc_seating_parameters_json(const fc_params *venue) {
    char keys[64][32];
    double values[64];
    int n = seating_keys(venue, keys, values, 64);
    sc_json *o = sc_json_object();
    for (int i = 0; i < n && i < 64; i++) {
        sc_json_set(o, keys[i], sc_json_double(values[i]));
    }
    return o;
}

fc_params *sc_seating_parameters(const sc_json *o) {
    if (!o || o->type != SC_JSON_OBJECT) {
        return NULL;
    }
    fc_params *q = fc_params_create();
    for (int i = 0; i < o->count; i++) {
        if (o->items[i]->type != SC_JSON_NUMBER) {
            fc_params_destroy(q);
            return NULL;
        }
        fc_params_set(q, o->keys[i], o->items[i]->number);
    }
    return q;
}
