// Chairs along the three occupied rows (chapter 15): fitted chairs under every seated occupant from the session's
// layout, and empty chairs filling the rest of each row at the accepted pitch. Aisles, accessible bays and wheelchair
// spaces stay clear of pans and brackets. Each chair has a shallow dished pan, a rounded back with a narrow opening
// above the pan, and shares its end brackets with its neighbours. Built in stadium coordinates, emitted in scene ones.

#include "fc_internal.h"
#include <stdio.h>
#include <stdlib.h>

typedef struct { float lo, hi; } span;
typedef struct { float arc, contact, radius; int occupied; } chair;

static int by_lo(const void *a, const void *b) {
    float x = ((const span *)a)->lo, y = ((const span *)b)->lo;
    return x < y ? -1 : x > y;
}
static int by_arc(const void *a, const void *b) {
    float x = ((const chair *)a)->arc, y = ((const chair *)b)->arc;
    return x < y ? -1 : x > y;
}

typedef struct {
    float cx, cz, start, r, floor, L;
    int seats;
} row_frame;

/// Seat frame on the row floor at an arc position and radius: origin at the seat point, local -z toward the field.
static frame3 seat_frame(const row_frame *w, float arc, float radius) {
    float t = w->start - arc / w->L;
    float a = t * (float)FC_TAU;
    frame3 fr;
    fr.o = V3(w->cx + radius * sinf(a), w->floor, w->cz + radius * cosf(a));
    v3 f = V3(-sinf(a), 0, -cosf(a));
    fr.y = V3(0, 1, 0);
    fr.z = scale(f, -1);                       // local +z points behind the occupant
    fr.x = cross(fr.y, f);                     // the occupant's right: up x forward
    return fr;
}

static v3 L(frame3 f, float x, float y, float z) { return frame_point(f, V3(x, y, z)); }

/// The standard chair's pan height (the accepted adult contact) and half width.
static const float seat_standard = 0.50f, seat_half = 0.275f;

static void plain_pan(fc_mesh *m, frame3 f, float hw, float c) {
    // Pan: a shallow dish spanning bracket to bracket, its front edge rolled down. Forward is local -z.
    float xs[4] = {-hw, -hw / 3, hw / 3, hw}, zs[3] = {0.17f, -0.03f, -0.25f};
    v3 g[4][3];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 3; j++) {
            float u = xs[i] / hw, dip = (i == 1 || i == 2) && j == 1 ? 0.02f : (j == 1 ? 0.008f : 0);
            g[i][j] = L(f, xs[i], c - dip * (1 - 0.3f * u * u), zs[j]);
        }
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 2; j++) quad(m, FC_SLOT_SEAT, g[i][j], g[i + 1][j], g[i + 1][j + 1], g[i][j + 1], f.y);
    for (int i = 0; i < 3; i++) {
        v3 a = g[i][2], b = g[i + 1][2];
        quad(m, FC_SLOT_SEAT, a, b, L(f, xs[i + 1], c - 0.05f, -0.28f), L(f, xs[i], c - 0.05f, -0.28f), scale(f.z, -1));
    }
    quad(m, FC_SLOT_SEAT_BRACKET, L(f, -hw, c - 0.05f, 0.17f), L(f, hw, c - 0.05f, 0.17f), L(f, hw, c - 0.05f, -0.28f), L(f, -hw, c - 0.05f, -0.28f), scale(f.y, -1));
}

/// Close both sides and the rear of the Field pan. Two spans across the dish leave
/// enough triangles for the returns without raising the per-chair triangle count.
static void field_pan(fc_mesh *m, frame3 f) {
    const float c = seat_standard;
    v3 g[3][3], heel[2], toe[2];
    for (int i = 0; i < 3; i++) {
        float x = (i - 1) * seat_half;
        g[i][0] = L(f, x, c, 0.17f);
        g[i][1] = L(f, x, c - (i == 1 ? 0.02f : 0.006f), -0.03f);
        g[i][2] = L(f, x, c, -0.25f);
    }
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) quad(m, FC_SLOT_SEAT, g[i][j], g[i + 1][j], g[i + 1][j + 1], g[i][j + 1], f.y);
        float side = i == 0 ? -1 : 1;
        v3 n = scale(f.x, side), *edge = g[2 * i];
        heel[i] = L(f, side * seat_half, c - 0.05f, 0.17f);
        toe[i] = L(f, side * seat_half, c - 0.05f, -0.28f);
        tri_n(m, FC_SLOT_SEAT_BAND, heel[i], edge[0], edge[1], n);
        tri_n(m, FC_SLOT_SEAT_BAND, edge[1], edge[2], toe[i], n);
        tri_n(m, FC_SLOT_SEAT_BAND, heel[i], edge[1], toe[i], n);
    }
    quad(m, FC_SLOT_SEAT_BAND, g[0][2], g[2][2], toe[1], toe[0], scale(f.z, -1));
    quad(m, FC_SLOT_SEAT_BAND, g[0][0], g[2][0], heel[1], heel[0], f.z);
    quad(m, FC_SLOT_SEAT_BRACKET, heel[0], heel[1], toe[1], toe[0], scale(f.y, -1));
}

/// The standard chair: pan 0.50 above the floor, the accepted adult contact. About 60 triangles: the stands hold some
/// two thousand of them.
static void build_chair(fc_mesh *m, frame3 f, int finish) {
    const float hw = seat_half;
    const float c = seat_standard;
    if (finish) field_pan(m, f);
    else plain_pan(m, f, hw, c);
    // Back: a rounded shell, reclined and concave toward the sitter; the narrow opening sits between it and the pan.
    float bx[4] = {-hw + 0.01f, -0.09f, 0.09f, hw - 0.01f};
    v3 fb[4][3], bb[4][3];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 3; j++) {
            float v = j / 2.0f, s2 = bx[i] / hw;
            float x = bx[i] * (1 - 0.08f * v * v);
            float y = c + 0.11f + 0.40f * v;
            float z = 0.21f + 0.10f * v - 0.04f * s2 * s2 - 0.025f * (j == 1);
            // Sweep the shoulders down into a curved crest. Reuse the middle course of the shell
            // for a shallow enamel cap so both rows together cost the same as the plain back.
            if (finish) {
                int edge = i == 0 || i == 3;
                if (j == 2) {
                    y -= edge ? 0.045f : 0;
                    x *= edge ? 0.94f : 1;
                } else if (j == 1) {
                    y += edge ? 0.092f : 0.135f;
                    z += 0.044f;
                }
            }
            fb[i][j] = L(f, x, y, z);
            bb[i][j] = L(f, x, y, z + 0.022f);
        }
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 2; j++) {
            int paint = finish && j == 1 ? FC_SLOT_HOME : FC_SLOT_SEAT;
            quad(m, paint, fb[i][j], fb[i + 1][j], fb[i + 1][j + 1], fb[i][j + 1], scale(f.z, -1));
            if (!finish) quad(m, FC_SLOT_SEAT_BAND, bb[i][j], bb[i][j + 1], bb[i + 1][j + 1], bb[i + 1][j], f.z);
        }
        if (finish) quad(m, FC_SLOT_SEAT_BAND, bb[i][0], bb[i][2], bb[i + 1][2], bb[i + 1][0], f.z);
        quad(m, finish ? FC_SLOT_HOME_ACCENT : FC_SLOT_SEAT, bb[i][2], fb[i][2], fb[i + 1][2], bb[i + 1][2], f.y);
        quad(m, FC_SLOT_SEAT, fb[i][0], bb[i][0], bb[i + 1][0], fb[i + 1][0], scale(f.y, -1));
    }
    // One continuous rear panel per span pays for closing the two exposed edges.
    if (finish) {
        for (int i = 0; i <= 3; i += 3) {
            v3 n = scale(f.x, i == 0 ? -1 : 1);
            tri_n(m, FC_SLOT_SEAT_BAND, bb[i][0], fb[i][0], fb[i][1], n);
            tri_n(m, FC_SLOT_SEAT_BAND, bb[i][0], fb[i][1], bb[i][2], n);
            tri_n(m, FC_SLOT_SEAT_BAND, bb[i][2], fb[i][1], fb[i][2], n);
        }
    }
}

/// The booster fitted to a higher contact: a cushion block on the pan, from `base` (the pan) and `h` tall.
static void build_booster(fc_mesh *m, frame3 f, float base, float h) {
    box(m, FC_SLOT_SEAT_BAND, L(f, 0, base + h / 2, -0.03f), f.x, f.y, f.z, seat_half - 0.06f, h / 2, 0.19f);
}

/// The foot step in front of a booster, `step` tall from the floor.
static void build_step(fc_mesh *m, frame3 f, float step) {
    box(m, FC_SLOT_SEAT_BRACKET, L(f, 0, step / 2, -0.42f), f.x, f.y, f.z, seat_half - 0.04f, step / 2, 0.13f);
}

/// Top and bottom faces of the Field booster and tread. Clip the corners inside the plain
/// blocks' footprints. All trim is part of the surface, even on the shortest child support.
static void fitted_support(fc_mesh *m, frame3 f, float base, float height, int tread) {
    float x = seat_half - (tread ? 0.04f : 0.06f), z = tread ? 0.13f : 0.19f;
    float cut = tread ? 0.022f : 0.04f;
    v2 rim[] = {V2(-x + cut, -z), V2(x - cut, -z), V2(x, -z + cut), V2(x, z - cut),
                V2(x - cut, z), V2(-x + cut, z), V2(-x, z - cut), V2(-x, -z + cut)};
    frame3 cap = {L(f, 0, base, tread ? -0.42f : -0.03f), f.x, f.z, scale(f.y, -1)};
    polygon(m, FC_SLOT_SEAT_BRACKET, cap, rim, 8);
    cap.o = madd(cap.o, f.y, height);
    cap.z = f.y;
    polygon(m, tread ? FC_SLOT_HOME : FC_SLOT_SEAT, cap, rim, 8);
    // A pale tread edge or a darker welt under the cushion. Only use vertical sides so
    // scaling the GLB in height cannot tip their normals.
    for (int i = 0; i < 8; i++) {
        v2 a = rim[i], b = rim[(i + 1) % 8];
        v3 n = frame_dir(f, V3(b.y - a.y, 0, a.x - b.x));
        v3 u = frame_point(cap, V3(a.x, a.y, 0)), v = frame_point(cap, V3(b.x, b.y, 0));
        v3 s = madd(u, f.y, -height * 0.15f), t = madd(v, f.y, -height * 0.15f);
        quad(m, tread ? FC_SLOT_HOME_ACCENT : FC_SLOT_HOME, u, v, t, s, n);
        quad(m, tread ? FC_SLOT_SEAT_BRACKET : FC_SLOT_SEAT_BAND, s, t, madd(v, f.y, -height), madd(u, f.y, -height), n);
    }
}

/// A side bracket on the floor between two chairs (or at the end of a run): a plate whose top is the armrest and
/// which carries the pan and back on either side.
static void build_bracket(fc_mesh *m, frame3 f, int finish) {
    const float c = 0.50f;
    v2 side[6] = {V2(0.20f, 0.0f), V2(-0.12f, 0.0f), V2(-0.12f, c - 0.10f), V2(-0.22f, c + 0.17f), V2(0.30f, c + 0.22f), V2(0.27f, c - 0.04f)};
    if (finish) {
        // Two panels meet along the pan hinge. Use the six existing edges for the
        // armrest, its enamel return, and the pedestal, sharing one plate per gap.
        side[1].x = -0.115f;
        side[2].x = -0.105f;
        v3 v[2][6];
        for (int i = 0; i < 2; i++) {
            float hand = i ? 1 : -1;
            for (int j = 0; j < 6; j++) v[i][j] = L(f, hand * 0.014f, side[j].y, side[j].x);
            quad(m, FC_SLOT_SEAT_BRACKET, v[i][0], v[i][1], v[i][2], v[i][5], scale(f.x, hand));
            quad(m, FC_SLOT_SEAT_BAND, v[i][2], v[i][3], v[i][4], v[i][5], scale(f.x, hand));
        }
        for (int j = 0; j < 6; j++) {
            int k = (j + 1) % 6;
            v3 n = frame_dir(f, V3(0, side[k].x - side[j].x, side[j].y - side[k].y));
            int slot = j == 3 ? FC_SLOT_HOME : j == 2 ? FC_SLOT_SEAT_BAND : FC_SLOT_SEAT_BRACKET;
            quad(m, slot, v[0][j], v[0][k], v[1][k], v[1][j], n);
        }
        return;
    }
    frame3 g;
    g.o = add(f.o, scale(f.x, -0.014f));
    g.x = f.z; g.y = f.y; g.z = f.x;
    prism(m, FC_SLOT_SEAT_BRACKET, g, side, 6, 0.028f);
}

/// Seat-end plate: on the outer face of a bracket at an aisle, a light plate carrying the home mark as one solid
/// colour with its stripe cut out (chapter 17's small treatment). `side` is +1 when the aisle is on the occupant's
/// right (increasing arc), -1 on the left; u runs to the right of someone in the aisle facing the plate.
typedef struct { frame3 f; float side; } plate_at;

static v3 plate_map(const void *ctx, float u, float v, float lift) {
    const plate_at *p = (const plate_at *)ctx;
    // Toward the field is local -z; a viewer on the right sees the field on their right, one on the left behind them.
    return L(p->f, p->side * (0.014f + lift), 0.24f + v, 0.04f - p->side * u);
}

static void build_end_plate(fc_mesh *m, frame3 f, float side, int finish) {
    plate_at at = {f, side};
    const float w = 0.13f, h = 0.10f;
    v2 a = V2(-w, -h), b = V2(w, -h), c = V2(w, h), d = V2(-w, h);
    v3 o = plate_map(&at, 0, 0, 0.002f), du = sub(plate_map(&at, 0.01f, 0, 0.002f), o), dv = sub(plate_map(&at, 0, 0.01f, 0.002f), o);
    v3 n = scale(norm(cross(du, dv)), FC_FACING_STADIUM);
    if (finish) {
        // Clip the aisle plaque to the pedestal and give it a pressed dark border.
        const float cut = 0.025f;
        v2 rim[] = {V2(-w + cut, -h), V2(w - cut, -h), V2(w, -h + cut), V2(w, h - cut),
                    V2(w - cut, h), V2(-w + cut, h), V2(-w, h - cut), V2(-w, -h + cut)};
        for (int i = 0; i < 8; i++) {
            v2 p = rim[i], q = rim[(i + 1) % 8];
            v3 u = plate_map(&at, p.x, p.y, 0.001f), v = plate_map(&at, q.x, q.y, 0.001f);
            v3 s = plate_map(&at, 0.92f * p.x, 0.92f * p.y, 0.002f);
            v3 t = plate_map(&at, 0.92f * q.x, 0.92f * q.y, 0.002f);
            quad(m, FC_SLOT_HOME, u, v, t, s, n);
            tri_n(m, FC_SLOT_HOME_ACCENT, o, s, t, n);
        }
    } else {
        quad(m, FC_SLOT_HOME_ACCENT, plate_map(&at, a.x, a.y, 0.002f), plate_map(&at, b.x, b.y, 0.002f), plate_map(&at, c.x, c.y, 0.002f),
             plate_map(&at, d.x, d.y, 0.002f), n);
    }
    mark_home_cut(m, plate_map, &at, 0.17f, FC_SLOT_HOME, FC_SLOT_HOME, FC_SLOT_HOME_ACCENT, 0.004f, FC_FACING_STADIUM);
}

static int read_rows(const fc_params *p, float *radius, float *floor) {
    int rows = (int)P(p, "rows", 3);
    if (rows < 1) rows = 1;
    if (rows > 3) rows = 3;
    const float r[3] = {70, 74, 78}, fl[3] = {2.0f, 4.5f, 7.0f};
    for (int i = 0; i < rows; i++) {
        char key[32];
        snprintf(key, sizeof key, "row%d.radius", i);
        radius[i] = (float)P(p, key, r[i]);
        snprintf(key, sizeof key, "row%d.floor", i);
        floor[i] = (float)P(p, key, fl[i]);
    }
    return rows;
}

/// Whether an aisle centre lies in the open arc (lo, hi) of a row, allowing for wrap-around.
static int aisle_between(float lo, float hi, float seatPitch, int every, int seats, float L) {
    if (every < 1) return 0;
    for (int k = every / 2 - 1; k < seats; k += every) {
        float mid = (k + 0.5f) * seatPitch;
        for (int wrap = -1; wrap <= 1; wrap++)
            if (mid + wrap * L > lo && mid + wrap * L < hi) return 1;
    }
    return 0;
}

typedef struct {
    int rows, seatsPerRow, aisleEvery, bays;
    float radius[3], floorY[3], start, cx, cz, pitch, aisleHalf, bayClear, rightward;
} seating_plan;

static seating_plan read_plan(const fc_params *params) {
    seating_plan q;
    q.rows = read_rows(params, q.radius, q.floorY);
    q.seatsPerRow = (int)P(params, "seats", 64);
    q.start = (float)P(params, "start", 0.5);
    q.cx = (float)P(params, "field.cx", 0.0);
    q.cz = (float)P(params, "field.cz", 45.0);
    q.pitch = (float)P(params, "seat.pitch", 0.62);
    q.aisleEvery = (int)P(params, "aisle.every", 8);
    q.aisleHalf = (float)P(params, "aisle.half", 0.8);
    q.bays = (int)P(params, "bay.count", 2);
    q.bayClear = (float)P(params, "bay.clear", 1.6);
    q.rightward = (float)P(params, "bay.rightward", 1.0);
    return q;
}

/// One row's chairs in arc order: a fitted chair under every occupant and empty chairs filling each free stretch
/// between aisles, accessible bays, wheelchair spaces and occupied chairs at about the accepted pitch.
static int row_chairs(const fc_params *params, const seating_plan *q, int row, const fc_seat *occupied, int count, span *obstacles,
                      chair *chairs, int capacity) {
    row_frame w = {q->cx, q->cz, q->start, q->radius[row], q->floorY[row], (float)FC_TAU * q->radius[row], q->seatsPerRow};
    float seatPitch = w.L / q->seatsPerRow;
    int no = 0, nc = 0;
    for (int k = q->aisleEvery / 2 - 1; k < q->seatsPerRow; k += q->aisleEvery) {
        float mid = (k + 0.5f) * seatPitch;
        obstacles[no++] = (span){mid - q->aisleHalf - 0.05f, mid + q->aisleHalf + 0.05f};
    }
    if (row == 0)
        for (int b = 0; b < q->bays && b < 8; b++) {
            char key[32];
            snprintf(key, sizeof key, "bay%d.seat", b);
            int seat = (int)P(params, key, b == 0 ? 6 : 38);
            float centre = seat * seatPitch, edge = centre + q->rightward * (0.45f + q->bayClear);
            obstacles[no++] = (span){fminf(centre, edge) - 0.05f, fmaxf(centre, edge) + 0.05f};
        }
    for (int i = 0; i < count; i++) {
        const fc_seat *s = &occupied[i];
        float dx = s->x - q->cx, dz = s->z - q->cz, rr = sqrtf(dx * dx + dz * dz);
        int best = 0;
        for (int r = 1; r < q->rows; r++) if (fabsf(rr - q->radius[r]) < fabsf(rr - q->radius[best])) best = r;
        if (best != row || fabsf(s->floor - q->floorY[row]) > 0.5f) continue;
        float bearing = atan2f(dx, dz) / (float)FC_TAU;
        float arc = (q->start - bearing) * w.L;
        arc = arc - floorf(arc / w.L) * w.L;
        if (s->kind == 2) { obstacles[no++] = (span){arc - 0.45f, arc + 0.45f}; continue; }
        obstacles[no++] = (span){arc - q->pitch / 2, arc + q->pitch / 2};
        // An occupied chair sits exactly under its occupant's seat point.
        if (nc < capacity) chairs[nc++] = (chair){arc, s->contact > 0 ? s->contact : 0.50f, rr, s->kind == 1};
    }
    // Normalise the obstacles onto the circle, sort and merge.
    for (int i = 0; i < no; i++) {
        float sh = floorf(obstacles[i].lo / w.L) * w.L;
        obstacles[i].lo -= sh; obstacles[i].hi -= sh;
    }
    qsort(obstacles, (size_t)no, sizeof(span), by_lo);
    int nm = 0;
    for (int i = 0; i < no; i++) {
        if (nm && obstacles[i].lo <= obstacles[nm - 1].hi) obstacles[nm - 1].hi = fmaxf(obstacles[nm - 1].hi, obstacles[i].hi);
        else obstacles[nm++] = obstacles[i];
    }
    // Fill each free gap evenly at about the accepted pitch.
    for (int i = 0; i < nm; i++) {
        float lo = obstacles[i].hi, hi = (i + 1 < nm) ? obstacles[i + 1].lo : obstacles[0].lo + w.L;
        float gap = hi - lo;
        int n = (int)floorf(gap / q->pitch + 0.02f);
        if (n < 1) continue;
        float step = gap / n;
        for (int k = 0; k < n && nc < capacity; k++) {
            float arc = lo + step * (k + 0.5f);
            chairs[nc++] = (chair){arc - floorf(arc / w.L) * w.L, 0.50f, w.r, 0};
        }
    }
    qsort(chairs, (size_t)nc, sizeof(chair), by_arc);
    return nc;
}

int fc_seating_chairs(const fc_params *params, const fc_seat *occupied, int count, fc_chair *out, int cap) {
    if (count < 0) return 0;
    seating_plan q = read_plan(params);
    if (q.seatsPerRow < 1) return 0;
    span *obstacles = (span *)malloc(sizeof(span) * (size_t)(count + 64));
    chair *chairs = (chair *)malloc(sizeof(chair) * 4096);
    if (!obstacles || !chairs) { free(obstacles); free(chairs); return 0; }
    int total = 0;
    for (int row = 0; row < q.rows; row++) {
        int nc = row_chairs(params, &q, row, occupied, count, obstacles, chairs, 4096);
        for (int i = 0; i < nc; i++, total++)
            if (out && total < cap) out[total] = (fc_chair){row, chairs[i].arc, chairs[i].contact, chairs[i].radius, chairs[i].occupied};
    }
    free(obstacles);
    free(chairs);
    return total;
}

static frame3 piece_frame(const fc_seat_piece *p) {
    frame3 f;
    f.o = V3(p->origin[0], p->origin[1], p->origin[2]);
    f.x = V3(p->x[0], p->x[1], p->x[2]);
    f.y = V3(p->y[0], p->y[1], p->y[2]);
    f.z = V3(p->z[0], p->z[1], p->z[2]);
    return f;
}

static int put_piece(fc_seat_piece *out, int cap, int n, int kind, frame3 f, float base, float height, float side) {
    if (out && n < cap) {
        fc_seat_piece *p = &out[n];
        p->kind = kind;
        v3 axes[4] = {f.o, f.x, f.y, f.z};
        float *to[4] = {p->origin, p->x, p->y, p->z};
        for (int k = 0; k < 4; k++) { to[k][0] = axes[k].x; to[k][1] = axes[k].y; to[k][2] = axes[k].z; }
        p->base = base;
        p->height = height;
        p->side = side;
    }
    return n + 1;
}

/// The pieces in fc_build_seating's order; *ok is 0 when the plan could not be read or allocated.
static int list_pieces(const fc_params *params, const fc_seat *occupied, int count, fc_seat_piece *out, int cap, int *ok) {
    *ok = 0;
    seating_plan q = read_plan(params);
    if (q.seatsPerRow < 1 || count < 0) return 0;
    span *obstacles = (span *)malloc(sizeof(span) * (size_t)(count + 64));
    chair *chairs = (chair *)malloc(sizeof(chair) * 4096);
    if (!obstacles || !chairs) { free(obstacles); free(chairs); return 0; }
    int n = 0;
    for (int row = 0; row < q.rows; row++) {
        row_frame w = {q.cx, q.cz, q.start, q.radius[row], q.floorY[row], (float)FC_TAU * q.radius[row], q.seatsPerRow};
        float seatPitch = w.L / q.seatsPerRow;
        float pitch = q.pitch;
        int nc = row_chairs(params, &q, row, occupied, count, obstacles, chairs, 4096);
        for (int i = 0; i < nc; i++) {
            frame3 f = seat_frame(&w, chairs[i].arc, chairs[i].radius);
            n = put_piece(out, cap, n, FC_SEAT_PIECE_CHAIR, f, 0, 0, 0);
            // A booster fitted to a higher contact, and a foot step in front of it.
            float contact = chairs[i].contact;
            if (chairs[i].occupied && contact > seat_standard + 0.02f) {
                n = put_piece(out, cap, n, FC_SEAT_PIECE_BOOSTER, f, seat_standard, contact - seat_standard, 0);
                if (contact > 0.56f) n = put_piece(out, cap, n, FC_SEAT_PIECE_STEP, f, 0, contact - 0.46f, 0);
            }
        }
        // Brackets: shared between neighbours closer than a seat and a half, single at the ends of runs. An end bracket
        // facing an aisle carries a seat-end plate.
        for (int i = 0; i < nc; i++) {
            float a = chairs[i].arc;
            float next = (i + 1 < nc) ? chairs[i + 1].arc : chairs[0].arc + w.L;
            float prev = (i > 0) ? chairs[i - 1].arc : chairs[nc - 1].arc - w.L;
            if (next - a <= pitch * 1.45f) {
                n = put_piece(out, cap, n, FC_SEAT_PIECE_BRACKET, seat_frame(&w, (a + next) / 2, w.r), 0, 0, 0);
            } else {
                frame3 end = seat_frame(&w, a + pitch / 2 - 0.02f, w.r);
                n = put_piece(out, cap, n, FC_SEAT_PIECE_BRACKET, end, 0, 0, 0);
                if (aisle_between(a, next, seatPitch, q.aisleEvery, q.seatsPerRow, w.L))
                    n = put_piece(out, cap, n, FC_SEAT_PIECE_END_PLATE, end, 0, 0, 1);
            }
            if (a - prev > pitch * 1.45f) {
                frame3 end = seat_frame(&w, a - pitch / 2 + 0.02f, w.r);
                n = put_piece(out, cap, n, FC_SEAT_PIECE_BRACKET, end, 0, 0, 0);
                if (aisle_between(prev, a, seatPitch, q.aisleEvery, q.seatsPerRow, w.L))
                    n = put_piece(out, cap, n, FC_SEAT_PIECE_END_PLATE, end, 0, 0, -1);
            }
        }
    }
    free(obstacles);
    free(chairs);
    if (out) {
        int finish = P(params, "seat.fieldFinish", 0) > 0;
        for (int i = 0; i < n && i < cap; i++) out[i].field_finish = finish;
    }
    *ok = 1;
    return n;
}

int fc_seating_pieces(const fc_params *params, const fc_seat *occupied, int count, fc_seat_piece *out, int cap) {
    int ok;
    return list_pieces(params, occupied, count, out, cap, &ok);
}

/// One piece at its frame in stadium coordinates.
static void build_piece(fc_mesh *m, const fc_seat_piece *p) {
    frame3 f = piece_frame(p);
    switch (p->kind) {
        case FC_SEAT_PIECE_CHAIR: build_chair(m, f, p->field_finish); break;
        case FC_SEAT_PIECE_BOOSTER:
            if (p->field_finish) fitted_support(m, f, p->base, p->height, 0);
            else build_booster(m, f, p->base, p->height);
            break;
        case FC_SEAT_PIECE_STEP:
            if (p->field_finish) fitted_support(m, f, 0, p->height, 1);
            else build_step(m, f, p->height);
            break;
        case FC_SEAT_PIECE_BRACKET: build_bracket(m, f, p->field_finish); break;
        case FC_SEAT_PIECE_END_PLATE: build_end_plate(m, f, p->side, p->field_finish); break;
        default: break;
    }
}

void fc_build_seat_piece(fc_mesh *mesh, const fc_seat_piece *piece) {
    if (!mesh || !piece) return;
    uint32_t vertices[FC_SLOT_COUNT], indices[FC_SLOT_COUNT];
    for (int s = 0; s < FC_SLOT_COUNT; s++) {
        vertices[s] = fc_mesh_vertex_count(mesh, s);
        indices[s] = fc_mesh_index_count(mesh, s);
    }
    build_piece(mesh, piece);
    mesh_flip_z_since(mesh, vertices, indices);
}

void fc_build_seating(fc_mesh *mesh, const fc_params *params, const fc_seat *occupied, int count) {
    if (!mesh) return;
    int ok, n = list_pieces(params, occupied, count, NULL, 0, &ok);
    if (!ok) return;
    fc_seat_piece *pieces = (fc_seat_piece *)malloc(sizeof(fc_seat_piece) * (size_t)(n > 0 ? n : 1));
    if (!pieces) return;
    n = list_pieces(params, occupied, count, pieces, n, &ok);
    for (int i = 0; ok && i < n; i++) build_piece(mesh, &pieces[i]);
    free(pieces);
    if (ok) mesh_flip_z(mesh);
}
