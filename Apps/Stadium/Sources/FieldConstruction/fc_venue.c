// The Field venue (chapter 15): field surfaces, terraces, shell, glazed side bays, folded roof, outfield decks,
// overlooks, canopies, planting and the distant layer. Built in stadium coordinates, emitted in scene ones.
//
// Bearings are in turns about the field centre: 0 toward centre field (+z), 0.25 toward first base (+x).

#include "fc_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    fc_mesh *m;
    const fc_params *p;
    float cx, cz;
    float rr[3], fl[3];
    int rows, seats;
    float start, A;
    int piers;
    float wallR, wallT, pierW, concourse;
    float lintelLo, lintelHi, glassTop, capTop;
    float endTurns;
    float gapFrom, gapTo;
    int aisles;
    float aisleTurns[16];
    float aisleHalf;
    float boardX, boardY, boardZ, boardW, boardH, boardFacing;
} venue;

static v3 polar(const venue *v, float r, float turns, float y) {
    float a = turns * (float)FC_TAU;
    return V3(v->cx + r * sinf(a), y, v->cz + r * cosf(a));
}

static v3 radial(float turns) { float a = turns * (float)FC_TAU; return V3(sinf(a), 0, cosf(a)); }

/// Signed bearing in turns, in (-0.5, 0.5].
static float wrap(float t) { t = t - floorf(t); return t > 0.5f ? t - 1 : t; }

static float pier_turns(const venue *v, int k) { return (float)k / (float)v->piers; }

/// The aisle that crosses a bearing, or -1.
static int aisle_at(const venue *v, float turns, float r, float pad) {
    for (int i = 0; i < v->aisles; i++) {
        float d = fabsf(wrap(turns - v->aisleTurns[i])) * (float)FC_TAU * r;
        if (d < v->aisleHalf + pad) return i;
    }
    return -1;
}

/// The open end: sky above the continuous lower seating between the two overlooks (DD-G2).
static int in_gap(const venue *v, float turns) { float t = wrap(turns); return t > v->gapFrom + 1e-4f && t < v->gapTo - 1e-4f; }

// MARK: Field surfaces

/// Clip a convex polygon in the x-z plane to lo <= x <= hi (Sutherland-Hodgman); returns the new count.
static int clip_x(const v2 *in, int n, float lo, float hi, v2 *out) {
    v2 tmp[16];
    int m = 0;
    for (int i = 0; i < n && m < 16; i++) {
        v2 a = in[i], b = in[(i + 1) % n];
        int ia = a.x >= lo, ib = b.x >= lo;
        if (ia) tmp[m++] = a;
        if (ia != ib && m < 16) { float t = (lo - a.x) / (b.x - a.x); tmp[m++] = V2(lo, a.y + (b.y - a.y) * t); }
    }
    int k = 0;
    for (int i = 0; i < m && k < 16; i++) {
        v2 a = tmp[i], b = tmp[(i + 1) % m];
        int ia = a.x <= hi, ib = b.x <= hi;
        if (ia) out[k++] = a;
        if (ia != ib && k < 16) { float t = (hi - a.x) / (b.x - a.x); out[k++] = V2(hi, a.y + (b.y - a.y) * t); }
    }
    return k;
}

/// The mound's base sits 0.012 m up, on the clay.
#define MOUND_BASE 0.012f

/// The mound's turned profile, radius and height above its base, outermost first: a plateau at the accepted rubber
/// height within 0.8 m, so the pitcher's feet stand on the clay at the accepted mound position (chapter 25), falling
/// to the clay at 2.7 m.
static void mound_profile(float rubber, v2 prof[4]) {
    float top = rubber - MOUND_BASE;
    prof[0] = V2(2.7f, 0.0f);
    prof[1] = V2(2.2f, 0.16f);
    prof[2] = V2(0.8f, top);
    prof[3] = V2(0.0f, top);
}

float fc_field_ground(float x, float z, float mound_z, float rubber) {
    v2 prof[4];
    mound_profile(rubber, prof);
    float dz = z - mound_z, r = sqrtf(x * x + dz * dz);
    if (r >= prof[0].x) return 0;
    for (int i = 0; i < 3; i++) {
        if (r < prof[i + 1].x) continue;
        float t = (prof[i].x - r) / (prof[i].x - prof[i + 1].x);
        return MOUND_BASE + prof[i].y + (prof[i + 1].y - prof[i].y) * t;
    }
    return MOUND_BASE + prof[3].y;
}

static void ground(venue *v) {
    fc_mesh *m = v->m;
    float edge = (float)P(v->p, "field.edge", 66.0);
    float inner = v->rr[0] - 2.0f;
    float band = (float)P(v->p, "turf.band", 4.6);
    float routeR = (float)P(v->p, "route.radius", 50.0), routeHalf = (float)P(v->p, "route.half", 5.0);
    // Alternating pile bands along the home-to-second axis, clipped to the bowl floor, with the driving strip
    // in turned pile. Cells are small enough to follow the circles.
    float cell = 2.3f;
    int nx = (int)ceilf(inner / cell), nz = nx;
    for (int i = -nx; i < nx; i++)
        for (int j = -nz; j < nz; j++) {
            float x0 = i * cell, x1 = x0 + cell, z0 = v->cz + j * cell, z1 = z0 + cell;
            float mx = (x0 + x1) / 2, mz = (z0 + z1) / 2;
            float r = sqrtf(mx * mx + (mz - v->cz) * (mz - v->cz));
            if (r > inner + cell) continue;
            // Clip the cell corners to the bowl floor so the edge follows the circle.
            v3 q[4] = {V3(x0, 0, z0), V3(x1, 0, z0), V3(x1, 0, z1), V3(x0, 0, z1)};
            int outside = 0;
            for (int k = 0; k < 4; k++) {
                float dx = q[k].x, dz = q[k].z - v->cz, rr = sqrtf(dx * dx + dz * dz);
                if (rr > inner) { q[k].x = dx * inner / rr; q[k].z = v->cz + dz * inner / rr; outside++; }
            }
            if (outside == 4) continue;
            int b = (int)floorf((mx + 1000 * band) / band);
            int slot = (b & 1) ? FC_SLOT_PILE_TURNED : FC_SLOT_PILE;
            quad(m, slot, q[0], q[3], q[2], q[1], V3(0, 1, 0));
        }
    // The driving strip: the same bands with the pile turned (tones swapped), cut exactly at each band edge.
    {
        int segs = 360;
        for (int sgi = 0; sgi < segs; sgi++) {
            float t0 = (float)sgi / segs, t1 = (float)(sgi + 1) / segs;
            v3 a = polar(v, routeR - routeHalf, t0, 0), b = polar(v, routeR + routeHalf, t0, 0), c = polar(v, routeR + routeHalf, t1, 0), d = polar(v, routeR - routeHalf, t1, 0);
            v2 poly[4] = {V2(a.x, a.z), V2(b.x, b.z), V2(c.x, c.z), V2(d.x, d.z)};
            float lo = fminf(fminf(a.x, b.x), fminf(c.x, d.x)), hi = fmaxf(fmaxf(a.x, b.x), fmaxf(c.x, d.x));
            for (int k = (int)floorf(lo / band) - 1; k <= (int)floorf(hi / band) + 1; k++) {
                v2 piece[16];
                int n = clip_x(poly, 4, k * band, (k + 1) * band, piece);
                if (n < 3) continue;
                int slot = (k & 1) ? FC_SLOT_PILE : FC_SLOT_PILE_TURNED;
                for (int i = 1; i + 1 < n; i++)
                    tri_n(m, slot, V3(piece[0].x, 0.004f, piece[0].y), V3(piece[i].x, 0.004f, piece[i].y), V3(piece[i + 1].x, 0.004f, piece[i + 1].y), V3(0, 1, 0));
            }
        }
    }
    // Staggered panel joints across each band.
    for (int b = -(int)(inner / band) - 1; b <= (int)(inner / band) + 1; b++) {
        float x = b * band;
        for (int k = -14; k <= 14; k++) {
            float z = v->cz + k * 4.8f + ((b & 1) ? 2.4f : 0);
            float r = sqrtf(x * x + (z - v->cz) * (z - v->cz));
            if (r > inner - 1) continue;
            quad(m, FC_SLOT_PILE_JOINT, V3(x, 0.006f, z - 0.03f), V3(x, 0.006f, z + 0.03f), V3(x + band, 0.006f, z + 0.03f),
                 V3(x + band, 0.006f, z - 0.03f), V3(0, 1, 0));
        }
    }
    // Rail-edge markings of the driving strip, kept intact under wear.
    int segs = 256;
    for (int s = 0; s < segs; s++) {
        float t0 = (float)s / segs, t1 = (float)(s + 1) / segs;
        for (int side = -1; side <= 1; side += 2) {
            float r = routeR + side * routeHalf;
            v3 a = polar(v, r - 0.06f, t0, 0.03f), b = polar(v, r + 0.06f, t0, 0.03f), c = polar(v, r + 0.06f, t1, 0.03f), d = polar(v, r - 0.06f, t1, 0.03f);
            quad(m, FC_SLOT_LINE, a, b, c, d, V3(0, 1, 0));
        }
    }
    // Clay: the accepted diamond, a warm border, the mound and the plate circle.
    float dc = (float)P(v->p, "field.diamondZ", 19.4), half = (float)P(v->p, "field.dirtHalfDiagonal", 21.2132);
    float grassHalf = (float)P(v->p, "field.grassHalfDiagonal", 12.7279);
    v2 outer[4] = {V2(0, -half), V2(half, 0), V2(0, half), V2(-half, 0)};
    v2 border[4] = {V2(0, -half - 0.6f), V2(half + 0.6f, 0), V2(0, half + 0.6f), V2(-half - 0.6f, 0)};
    frame3 flat = {V3(0, 0.010f, dc), V3(1, 0, 0), V3(0, 0, 1), V3(0, -1, 0)};
    // Frame z points down here; flip to face up by swapping axes.
    flat.x = V3(1, 0, 0); flat.y = V3(0, 0, -1); flat.z = V3(0, 1, 0);
    frame3 b2 = flat; b2.o.y = 0.008f;
    polygon(m, FC_SLOT_CLAY_EDGE, b2, border, 4);
    polygon(m, FC_SLOT_CLAY, flat, outer, 4);
    v2 grass[4] = {V2(0, -grassHalf), V2(grassHalf, 0), V2(0, grassHalf), V2(-grassHalf, 0)};
    frame3 g = flat; g.o.y = 0.014f;
    polygon(m, FC_SLOT_PILE, g, grass, 4);
    // Mound and plate area.
    v2 prof[4];
    mound_profile((float)P(v->p, "field.moundY", 0.25), prof);
    frame3 mf = frame_identity();
    mf.o = V3(0, MOUND_BASE, (float)P(v->p, "field.moundZ", 18.44));
    lathe(m, FC_SLOT_CLAY, mf, prof, 4, 32, 0, (float)FC_TAU);
    // Bases and the plate.
    float bases[3][2] = {{19.4f, 19.4f}, {0.0f, 38.8f}, {-19.4f, 19.4f}};
    for (int i = 0; i < 3; i++) {
        v3 c = V3(bases[i][0], 0.05f, bases[i][1]);
        box(m, FC_SLOT_BASE, c, norm(V3(1, 0, 1)), V3(0, 1, 0), norm(V3(-1, 0, 1)), 0.2f, 0.04f, 0.2f);
    }
    v2 plate[5] = {V2(-0.215f, 0.0f), V2(0.215f, 0.0f), V2(0.215f, -0.215f), V2(0.0f, -0.43f), V2(-0.215f, -0.215f)};
    frame3 plf = flat; plf.o = V3(0, 0.034f, 0.0f);
    polygon(m, FC_SLOT_BASE, plf, plate, 5);
    // Foul lines to the boundary.
    for (int side = -1; side <= 1; side += 2) {
        v3 a = V3(0, 0.03f, 0), b = V3(side * edge * 0.7071f, 0.03f, edge * 0.7071f);
        v3 d = norm(sub(b, a)), across = cross(V3(0, 1, 0), d);
        quad(m, FC_SLOT_LINE, madd(a, across, -0.05f), madd(a, across, 0.05f), madd(b, across, 0.05f), madd(b, across, -0.05f), V3(0, 1, 0));
    }
    // The low padded boundary at the field edge.
    for (int s = 0; s < 192; s++) {
        float t0 = (float)s / 192, t1 = (float)(s + 1) / 192;
        v3 a = polar(v, edge, t0, 0), b = polar(v, edge, t1, 0);
        v3 a2 = polar(v, edge + 0.25f, t0, 0), b2b = polar(v, edge + 0.25f, t1, 0);
        v3 inw = scale(radial((t0 + t1) / 2), -1);
        quad(m, FC_SLOT_BOUNDARY, a, b, add(b, V3(0, 1.0f, 0)), add(a, V3(0, 1.0f, 0)), inw);
        quad(m, FC_SLOT_BOUNDARY, add(a, V3(0, 1.0f, 0)), add(b, V3(0, 1.0f, 0)), add(b2b, V3(0, 1.0f, 0)), add(a2, V3(0, 1.0f, 0)), V3(0, 1, 0));
    }
    // Ground between the boundary and the front wall.
    for (int s = 0; s < 192; s++) {
        float t0 = (float)s / 192, t1 = (float)(s + 1) / 192;
        quad(m, FC_SLOT_PILE_TURNED, polar(v, inner, t0, 0.001f), polar(v, inner, t1, 0.001f), polar(v, edge + 0.25f, t1, 0.001f),
             polar(v, edge + 0.25f, t0, 0.001f), V3(0, 1, 0));
    }
}

// MARK: Terraces, aisles and the accessible landing

/// One annular sector face between two radii at one height, split into straight pieces at each pier.
static void ring_flat(venue *v, int slot, float r0, float r1, float y, float t0, float t1) {
    int n = (int)ceilf(fabsf(t1 - t0) * v->piers * 2);
    if (n < 1) n = 1;
    for (int i = 0; i < n; i++) {
        float a = t0 + (t1 - t0) * i / n, b = t0 + (t1 - t0) * (i + 1) / n;
        quad(v->m, slot, polar(v, r0, a, y), polar(v, r0, b, y), polar(v, r1, b, y), polar(v, r1, a, y), V3(0, 1, 0));
    }
}

/// A vertical face along a radius between two heights, facing the field.
static void ring_wall(venue *v, int slot, float r, float y0, float y1, float t0, float t1) {
    int n = (int)ceilf(fabsf(t1 - t0) * v->piers * 2);
    if (n < 1) n = 1;
    for (int i = 0; i < n; i++) {
        float a = t0 + (t1 - t0) * i / n, b = t0 + (t1 - t0) * (i + 1) / n;
        v3 inw = scale(radial((a + b) / 2), -1);
        quad(v->m, slot, polar(v, r, a, y0), polar(v, r, b, y0), polar(v, r, b, y1), polar(v, r, a, y1), inw);
    }
}

/// Whether a bearing lies in the garden sector: its first seat to its last, half a pitch either side.
static int in_garden(const venue *v, float turns) {
    int first = (int)P(v->p, "garden.first", 20), count = (int)P(v->p, "garden.seats", 5);
    float ta = v->start - (first + count - 0.5f) / v->seats, tb = v->start - (first - 0.5f) / v->seats;
    float d = wrap(turns - ta), span = tb - ta;
    return d >= 0 && d <= span;
}

static void terraces(venue *v) {
    fc_mesh *m = v->m;
    float front = v->rr[0] - 2.0f;
    int N = v->piers * 2;
    for (int s = 0; s < N; s++) {
        float t0 = (float)s / N, t1 = (float)(s + 1) / N, tm = (t0 + t1) / 2;
        int garden = in_garden(v, tm);
        // Each piece is skipped where an aisle crosses it; the aisle stair replaces it. Chapter 24: the rings read apart
        // by value (the upper ring's risers and treads a step darker and warmer), the garden by its own paving.
        for (int row = 0; row < v->rows; row++) {
            float r0 = v->rr[row] - 2.0f, r1 = v->rr[row] + 2.0f;
            if (row == v->rows - 1) r1 = v->wallR;
            int cut = aisle_at(v, tm, v->rr[row], 0.05f) >= 0 && row > 0;
            int upper = row == v->rows - 1 && row > 0;
            int tread = garden ? FC_SLOT_GARDEN_PAVING : (upper ? FC_SLOT_TIER_UPPER : FC_SLOT_STRUCTURE);
            if (!cut) ring_flat(v, tread, r0, r1, v->fl[row], t0, t1);
            float lower = row == 0 ? 0.0f : v->fl[row - 1];
            int riser = row == 0 ? FC_SLOT_STRUCTURE_SHADE : (garden ? FC_SLOT_GARDEN_PAVING : (upper ? FC_SLOT_TIER_UPPER : FC_SLOT_STRUCTURE));
            if (!cut) ring_wall(v, riser, r0, lower, v->fl[row], t0, t1);
        }
        // A coping along the front wall.
        ring_flat(v, FC_SLOT_STRUCTURE_SHADE, front - 0.15f, front + 0.05f, v->fl[0] + 0.06f, t0, t1);
        ring_wall(v, FC_SLOT_STRUCTURE_SHADE, front - 0.15f, v->fl[0] - 0.2f, v->fl[0] + 0.06f, t0, t1);
    }
    // Chapter 24: a low padded face along the front boundary: jointed panels proud of the front wall below the coping,
    // each with a rolled top edge, so the edge of the seating reads as soft from the cart.
    {
        float padR = front - 0.12f, padLo = v->fl[0] - 1.45f, padHi = v->fl[0] - 0.32f, panel = 2.3f;
        int panels = (int)floorf((float)FC_TAU * padR / panel);
        for (int k = 0; k < panels; k++) {
            float a = ((float)k + 0.03f) / (float)panels, b = ((float)k + 0.97f) / (float)panels;
            ring_wall(v, FC_SLOT_PADDING, padR, padLo, padHi, a, b);
            v3 p0 = polar(v, padR + 0.06f, a, padHi), p1 = polar(v, padR + 0.06f, b, padHi);
            tube(m, FC_SLOT_PADDING, p0, p1, 0.06f, 0.06f, 8, 1);
        }
    }
    // Chapter 24: the garden sector's planted edge: a low trough along the front of each garden tread, clear of the
    // aisle mouths, its foliage kept below the seated knees.
    {
        int first = (int)P(v->p, "garden.first", 20), count = (int)P(v->p, "garden.seats", 5);
        float ta = v->start - (first + count - 0.5f) / v->seats, tb = v->start - (first - 0.5f) / v->seats;
        for (int row = 0; row < v->rows; row++) {
            float r = v->rr[row] - 1.72f, y = v->fl[row];
            int n = (int)((tb - ta) * (float)FC_TAU * r / 1.2f);
            for (int k = 0; k < n; k++) {
                float t = ta + (tb - ta) * ((float)k + 0.5f) / (float)n;
                if (aisle_at(v, t, r, 0.5f) >= 0) continue;
                v3 c = polar(v, r, t, y + 0.17f), out = radial(t), along = cross(V3(0, 1, 0), out);
                box(m, FC_SLOT_PLANTER, c, along, V3(0, 1, 0), out, 0.56f, 0.16f, 0.17f);
                frame3 lf;
                lf.o = add(c, V3(0, 0.2f, 0));
                lf.y = V3(0, 1, 0); lf.x = along; lf.z = out;
                ellipsoid(m, FC_SLOT_FOLIAGE, lf, V3(0.5f, 0.14f, 0.15f), 4, 8);
            }
        }
    }
    // Aisle stairs from the front row to the rear walk, with side walls and handrails.
    for (int i = 0; i < v->aisles; i++) {
        float t = v->aisleTurns[i];
        float rStart = v->rr[0] + 0.0f, rEnd = v->rr[v->rows - 1] - 2.0f;
        float y0 = v->fl[0], y1 = v->fl[v->rows - 1];
        int steps = (int)roundf((y1 - y0) / 0.25f);
        v3 dir = radial(t), across = cross(V3(0, 1, 0), dir);
        float hw = v->aisleHalf;
        for (int k = 0; k < steps; k++) {
            float ra = rStart + (rEnd - rStart) * k / steps, rb = rStart + (rEnd - rStart) * (k + 1) / steps;
            float y = y0 + (y1 - y0) * (k + 1) / steps + 0.002f;
            v3 ca = polar(v, ra, t, 0), cb = polar(v, rb, t, 0);
            v3 a = madd(ca, across, -hw), b = madd(ca, across, hw), c = madd(cb, across, hw), d = madd(cb, across, -hw);
            a.y = b.y = c.y = d.y = y;
            quad(m, FC_SLOT_STRUCTURE, a, b, c, d, V3(0, 1, 0));
            v3 a0 = a, b0 = b;
            a0.y = b0.y = y - (y1 - y0) / steps;
            quad(m, FC_SLOT_STRUCTURE_SHADE, a0, b0, b, a, scale(dir, -1));
            // Nosing line on each step.
            v3 n0 = madd(a, dir, 0.02f), n1 = madd(b, dir, 0.02f);
            quad(m, FC_SLOT_LINE, add(a, V3(0, 0.003f, 0)), add(b, V3(0, 0.003f, 0)), add(n1, V3(0, 0.003f, 0)), add(n0, V3(0, 0.003f, 0)), V3(0, 1, 0));
        }
        // Side walls of the cut and a rail on each side.
        for (int side = -1; side <= 1; side += 2) {
            v3 s0 = madd(polar(v, rStart, t, 0), across, side * hw), s1 = madd(polar(v, rEnd, t, 0), across, side * hw);
            v3 a = s0, b = s1, c = s1, d = s0;
            a.y = y0; b.y = y1; c.y = y1 + 0.1f; d.y = y0 + 0.1f;
            quad2(m, FC_SLOT_STRUCTURE_SHADE, a, b, c, d);
            v3 r0 = madd(s0, across, -side * 0.08f), r1 = madd(s1, across, -side * 0.08f);
            r0.y = y0 + 0.95f; r1.y = y1 + 0.95f;
            tube(m, FC_SLOT_RAIL, r0, r1, 0.025f, 0.025f, 6, 0);
            for (int post = 0; post <= 4; post++) {
                v3 q = lerp3(r0, r1, post / 4.0f), q0 = q;
                q0.y -= 0.95f;
                tube(m, FC_SLOT_RAIL, q0, q, 0.02f, 0.02f, 5, 0);
            }
        }
    }
    // The accessible landing: each bay keeps clear space on its occupant's right (increasing seat index); a level,
    // differently paved walk runs from that clear side along the front of the row to the nearest aisle mouth.
    int nb = (int)P(v->p, "bay.count", 2);
    float rightward = (float)P(v->p, "bay.rightward", 1.0), clear = (float)P(v->p, "bay.clear", 1.6);
    float L0 = (float)FC_TAU * v->rr[0];
    for (int b = 0; b < nb && b < 8; b++) {
        char key[32];
        snprintf(key, sizeof key, "bay%d.seat", b);
        int seat = (int)P(v->p, key, b == 0 ? 6 : 38);
        float st = v->start - (float)seat / v->seats;                 // the occupant
        float far = st - rightward * (0.45f + clear) / L0;            // the end of the clear space
        float near = st + rightward * 0.45f / L0;
        float p0 = fminf(near, far), p1 = fmaxf(near, far);
        // Bay pad under the wheelchair and its clear side, level with the landing.
        ring_flat(v, FC_SLOT_LANDING, v->rr[0] - 0.85f, v->rr[0] + 1.3f, v->fl[0] + 0.012f, p0, p1);
        // The nearest aisle mouth measured from the clear side.
        float best = 1, edge = far;
        for (int i = 0; i < v->aisles; i++) {
            float d = wrap(v->aisleTurns[i] - edge);
            if (fabsf(d) < fabsf(best)) best = d;
        }
        float a0 = fminf(edge, edge + best), a1 = fmaxf(edge, edge + best);
        a0 = fminf(a0, p0); a1 = fmaxf(a1, p1);
        ring_flat(v, FC_SLOT_LANDING, v->rr[0] - 1.85f, v->rr[0] - 0.85f, v->fl[0] + 0.012f, a0, a1);
    }
}

// MARK: Marks on curved walls

typedef struct { const venue *v; float r, y, t; } wall_at;

/// u runs along the wall to the right as seen from the field, v up; lift moves toward the field.
static v3 wall_map(const void *ctx, float u, float vv, float lift) {
    const wall_at *w = (const wall_at *)ctx;
    float t = w->t + u / (w->r * (float)FC_TAU);
    return polar(w->v, w->r - lift, t, w->y + vv);
}

// MARK: Shell, glazed side bays and the rear concourse

static void shell(venue *v) {
    fc_mesh *m = v->m;
    float R = v->wallR, T = v->wallT;
    float yF = v->concourse;
    for (int k = 0; k < v->piers; k++) {
        float t0 = pier_turns(v, k), t1 = pier_turns(v, k + 1), tm = (t0 + t1) / 2;
        int covered = !in_gap(v, tm);
        int opening = aisle_at(v, tm, R, 2.0f) >= 0;
        // Straight wall sections between piers: inner face, outer face and top.
        v3 a = polar(v, R, t0, 0), b = polar(v, R, t1, 0);
        v3 ao = polar(v, R + T, t0, 0), bo = polar(v, R + T, t1, 0);
        v3 in = scale(norm(add(radial(t0), radial(t1))), -1);
        float pw = v->pierW / 2 / R / (float)FC_TAU;  // half pier width in turns
        float ta = t0 + pw, tb = t1 - pw;
        v3 ai = polar(v, R, ta, 0), bi = polar(v, R, tb, 0), aoi = polar(v, R + T, ta, 0), boi = polar(v, R + T, tb, 0);
        (void)a; (void)b; (void)ao; (void)bo;
        float top = covered ? v->lintelHi : (float)P(v->p, "shell.parapet", 0.62) * v->A + yF;
        // Lower wall with the entrance opening at aisles.
        float head = opening ? yF + (float)P(v->p, "shell.headroom", 1.4) * v->A : yF;
        int gapBreak = opening && !covered;
        if (gapBreak) {
            // In the open end an aisle simply breaks the low parapet; rail posts mark both sides.
            for (int side = 0; side < 2; side++) {
                v3 post = polar(v, R - 0.1f, side ? tb : ta, yF - 0.02f);
                tube(m, FC_SLOT_RAIL, post, add(post, V3(0, 1.07f, 0)), 0.03f, 0.03f, 6, 1);
            }
        } else if (opening) {
            // Opening: reveals, soffit and a lit rear edge in the concourse behind.
            quad(m, FC_SLOT_STRUCTURE, add(ai, V3(0, head, 0)), add(bi, V3(0, head, 0)), add(bi, V3(0, top, 0)), add(ai, V3(0, top, 0)), in);
            quad(m, FC_SLOT_STRUCTURE_SHADE, add(ai, V3(0, head, 0)), add(aoi, V3(0, head, 0)), add(boi, V3(0, head, 0)), add(bi, V3(0, head, 0)), V3(0, -1, 0));
            float back = R + T + (float)P(v->p, "shell.concourseDepth", 4.5);
            v3 ab = polar(v, back, ta, 0), bb = polar(v, back, tb, 0);
            quad(m, FC_SLOT_RECESS, add(ab, V3(0, yF, 0)), add(bb, V3(0, yF, 0)), add(bb, V3(0, head + 0.4f, 0)), add(ab, V3(0, head + 0.4f, 0)), in);
            // The lit rear edge stands just proud of the dark rear wall (one plane would fight in the depth buffer).
            v3 la = polar(v, back - 0.02f, ta, 0), lb = polar(v, back - 0.02f, tb, 0);
            quad(m, FC_SLOT_LIT, add(la, V3(0, head + 0.05f, 0)), add(lb, V3(0, head + 0.05f, 0)), add(lb, V3(0, head + 0.35f, 0)), add(la, V3(0, head + 0.35f, 0)), in);
            quad(m, FC_SLOT_STRUCTURE_SHADE, add(aoi, V3(0, yF, 0)), add(boi, V3(0, yF, 0)), add(bb, V3(0, yF, 0)), add(ab, V3(0, yF, 0)), V3(0, 1, 0));
            quad(m, FC_SLOT_RECESS, add(aoi, V3(0, head + 0.4f, 0)), add(ab, V3(0, head + 0.4f, 0)), add(bb, V3(0, head + 0.4f, 0)), add(boi, V3(0, head + 0.4f, 0)), V3(0, -1, 0));
            // Reveal side faces of the opening, parallel to the pier faces and 2 cm inside the opening so they cover them.
            // They run on to the rear wall and rise to the concourse ceiling behind the wall, closing the entrance's
            // sides: with the outer face open, an oblique view through the entrance would otherwise see out of the venue.
            for (int side = 0; side < 2; side++) {
                float tp = side ? t1 : t0, sg = side ? -1.0f : 1.0f;
                v3 po = radial(tp), pa = cross(V3(0, 1, 0), po);
                v3 face = madd(polar(v, R + T / 2, tp, 0), pa, sg * (v->pierW / 2 + 0.02f));
                v3 f0 = madd(face, po, -(T / 2 + 0.25f)), f1 = madd(face, po, back + 0.05f - (R + T / 2)), fo = madd(face, po, T / 2);
                quad(m, FC_SLOT_STRUCTURE_SHADE, add(f0, V3(0, yF, 0)), add(f1, V3(0, yF, 0)), add(f1, V3(0, head, 0)), add(f0, V3(0, head, 0)), scale(pa, sg));
                quad(m, FC_SLOT_STRUCTURE_SHADE, add(fo, V3(0, head, 0)), add(f1, V3(0, head, 0)), add(f1, V3(0, head + 0.4f, 0)), add(fo, V3(0, head + 0.4f, 0)), scale(pa, sg));
            }
            // Rail returns along both sides of the opening, outside the clear walk.
            for (int side = 0; side < 2; side++) {
                float tt = side ? tb : ta;
                v3 r0 = polar(v, R - 0.15f, tt + (side ? -0.0004f : 0.0004f), yF + 1.0f), r1 = polar(v, R + T + 1.2f, tt + (side ? -0.0004f : 0.0004f), yF + 1.0f);
                tube(m, FC_SLOT_RAIL, r0, r1, 0.025f, 0.025f, 6, 0);
            }
            // The smaller environmental treatment: the home mark on the lintel over the entrance (chapter 17).
            // The lintel face is the chord between the piers, nearer the field than the arc at mid-span.
            wall_at plate = {v, R * cosf((tb - ta) * (float)FC_PI) - 0.01f, (head + top) / 2, tm};
            float size = fminf((top - head) * 0.92f / 0.76f, 0.9f);
            mark_home(m, wall_map, &plate, size, FC_SLOT_HOME, FC_SLOT_HOME_ACCENT, 0.01f, FC_FACING_STADIUM);
        } else {
            quad(m, FC_SLOT_STRUCTURE, add(ai, V3(0, yF, 0)), add(bi, V3(0, yF, 0)), add(bi, V3(0, top, 0)), add(ai, V3(0, top, 0)), in);
        }
        // The outer face, open where an entrance passes through to the concourse (chapter 29: the entrance keeps its depth).
        if (!gapBreak && !opening)
            quad(m, FC_SLOT_STRUCTURE_SHADE, add(aoi, V3(0, yF - 7, 0)), add(boi, V3(0, yF - 7, 0)), add(boi, V3(0, top, 0)), add(aoi, V3(0, top, 0)), scale(in, -1));
        if (opening && !gapBreak) {
            quad(m, FC_SLOT_STRUCTURE_SHADE, add(aoi, V3(0, yF - 7, 0)), add(boi, V3(0, yF - 7, 0)), add(boi, V3(0, yF, 0)), add(aoi, V3(0, yF, 0)), scale(in, -1));
            quad(m, FC_SLOT_STRUCTURE_SHADE, add(aoi, V3(0, head, 0)), add(boi, V3(0, head, 0)), add(boi, V3(0, top, 0)), add(aoi, V3(0, top, 0)), scale(in, -1));
        }
        if (covered) {
            // Lintel band, the recessed glazing of chapter 29's bay study, and the bearing cap. One sheet of glass per bay
            // stands behind its frames, so each bay keeps its own broad reflection and the piers break it.
            float gy0 = v->lintelHi, gy1 = v->glassTop, cy0 = v->glassTop, cy1 = v->capTop;
            float recess = (float)P(v->p, "glazing.recess", 0.12) * v->A;
            v3 ga = polar(v, R + recess, ta, 0), gb = polar(v, R + recess, tb, 0);
            quad(m, FC_SLOT_WALL_GLASS, add(ga, V3(0, gy0, 0)), add(gb, V3(0, gy0, 0)), add(gb, V3(0, gy1, 0)), add(ga, V3(0, gy1, 0)), in);
            // Exterior forms seen through the glass: the concourse roof edge and a far wall.
            v3 xa = polar(v, R + 7.0f, ta, 0), xb = polar(v, R + 7.0f, tb, 0);
            quad(m, FC_SLOT_STRUCTURE_SHADE, add(xa, V3(0, gy0 - 0.5f, 0)), add(xb, V3(0, gy0 - 0.5f, 0)), add(xb, V3(0, gy0 + 1.1f, 0)), add(xa, V3(0, gy0 + 1.1f, 0)), in);
            // Frames across the clear opening: a jamb against each pier, mullions between equal panes, a head and a sill,
            // all standing just in front of the glass and running into the piers at their ends.
            float jamb = (float)P(v->p, "glazing.jamb", 0.02) * v->A, mull = (float)P(v->p, "glazing.mullion", 0.04) * v->A;
            float frame = (float)P(v->p, "glazing.frameDepth", 0.06) * v->A;
            int panes = (int)P(v->p, "glazing.panes", 4);
            if (panes < 1) panes = 1;
            v3 run = sub(gb, ga);
            float w = len(run);
            run = scale(run, 1.0f / w);
            float pane = (w - 2 * jamb - (float)(panes - 1) * mull) / (float)panes;
            v3 face = scale(in, frame / 2 + 0.005f);
            for (int side = 0; side < 2; side++) {
                float x0 = side ? w - jamb : -0.02f, x1 = side ? w + 0.02f : jamb;
                v3 c = add(madd(ga, run, (x0 + x1) / 2), face);
                beam(m, FC_SLOT_MULLION, add(c, V3(0, gy0, 0)), add(c, V3(0, gy1, 0)), x1 - x0, frame, in);
            }
            for (int j = 1; j < panes; j++) {
                float x = jamb + j * pane + (j - 1) * mull + mull / 2;
                v3 c = add(madd(ga, run, x), face);
                beam(m, FC_SLOT_MULLION, add(c, V3(0, gy0 + mull, 0)), add(c, V3(0, gy1 - mull, 0)), mull, frame, in);
            }
            for (int rail = 0; rail < 2; rail++) {
                float y = rail ? gy1 - mull / 2 : gy0 + mull / 2;
                v3 ra = add(madd(ga, run, -0.02f), face), rb = add(madd(ga, run, w + 0.02f), face);
                beam(m, FC_SLOT_MULLION, add(ra, V3(0, y, 0)), add(rb, V3(0, y, 0)), frame, mull, V3(0, 1, 0));
            }
            // Glass reveals between lintel and cap.
            quad(m, FC_SLOT_STRUCTURE_SHADE, add(ai, V3(0, gy0, 0)), add(ga, V3(0, gy0, 0)), add(gb, V3(0, gy0, 0)), add(bi, V3(0, gy0, 0)), V3(0, 1, 0));
            quad(m, FC_SLOT_STRUCTURE_SHADE, add(ai, V3(0, gy1, 0)), add(bi, V3(0, gy1, 0)), add(gb, V3(0, gy1, 0)), add(ga, V3(0, gy1, 0)), V3(0, -1, 0));
            // Cap beam on the piers.
            quad(m, FC_SLOT_STRUCTURE, add(ai, V3(0, cy0, 0)), add(bi, V3(0, cy0, 0)), add(bi, V3(0, cy1, 0)), add(ai, V3(0, cy1, 0)), in);
            quad(m, FC_SLOT_STRUCTURE, add(ai, V3(0, cy1, 0)), add(bi, V3(0, cy1, 0)), add(boi, V3(0, cy1, 0)), add(aoi, V3(0, cy1, 0)), V3(0, 1, 0));
            quad(m, FC_SLOT_STRUCTURE_SHADE, add(aoi, V3(0, gy1, 0)), add(boi, V3(0, gy1, 0)), add(boi, V3(0, cy1, 0)), add(aoi, V3(0, cy1, 0)), scale(in, -1));
        } else {
            if (!gapBreak) quad(m, FC_SLOT_STRUCTURE, add(ai, V3(0, top, 0)), add(bi, V3(0, top, 0)), add(boi, V3(0, top, 0)), add(aoi, V3(0, top, 0)), V3(0, 1, 0));
        }
        // Rear walk handrail along the top of the seating, broken at aisles.
        if (aisle_at(v, tm, v->rr[v->rows - 1], 0.6f) < 0) {
            v3 r0 = polar(v, v->rr[v->rows - 1] + 2.0f + 0.05f, t0, v->fl[v->rows - 1] + 1.0f), r1 = polar(v, v->rr[v->rows - 1] + 2.0f + 0.05f, t1, v->fl[v->rows - 1] + 1.0f);
            tube(m, FC_SLOT_RAIL, r0, r1, 0.022f, 0.022f, 5, 0);
            v3 p0 = r0; p0.y -= 1.0f;
            tube(m, FC_SLOT_RAIL, p0, r0, 0.018f, 0.018f, 5, 0);
        }
    }
    // Piers. The roof's bearing seats stand on every second pier under the roof (built with the roof, chapter 29).
    for (int k = 0; k < v->piers; k++) {
        float t = pier_turns(v, k);
        int covered = !in_gap(v, t + 0.5f / v->piers) || !in_gap(v, t - 0.5f / v->piers);
        float top = covered ? v->capTop : (float)P(v->p, "shell.parapet", 0.62) * v->A + yF;
        v3 c = polar(v, R + T / 2, t, (yF - 7 + top) / 2);
        v3 out = radial(t), along = cross(V3(0, 1, 0), out);
        box(m, FC_SLOT_STRUCTURE, c, along, V3(0, 1, 0), out, v->pierW / 2, (top - (yF - 7)) / 2, T / 2 + 0.25f);
    }
    // The rear concourse slab and the shell's outer face under the walk.
    for (int k = 0; k < v->piers; k++) {
        float t0 = pier_turns(v, k), t1 = pier_turns(v, k + 1);
        ring_flat(v, FC_SLOT_STRUCTURE_SHADE, R + T, R + T + 4.5f, yF - 0.01f, t0, t1);
    }
}

// MARK: The folded roof

// Chapter 29. The trusses keep the chapter 15 study (DD-G2): the fold on one straight line 0.40 W from the first-base
// bearing at the home-plate section, the same rise and depth on every truss, bearings level on every second pier. The
// covering is built on that frame: purlins on straight lines parallel to the ridge, the deck over them in broad runs,
// edges that show the deck's thickness, and a seat at every bearing.

typedef struct {
    float fold, yb, rise, depth, deck, ze, step;
    int n, run;
    float z[32], x[2][32];   // bearing centres: x[0] on the third-base side (x < fold), x[1] on the first-base side
    int pier[32];
} roofplan;

/// The eave on one side, as x at z: straight between bearings, constant over the end overhang.
static float eave_x(const roofplan *r, int side, float z) {
    if (z >= r->z[0]) return r->x[side][0];
    for (int i = 0; i + 1 < r->n; i++)
        if (z >= r->z[i + 1]) return lerpf(r->x[side][i], r->x[side][i + 1], (r->z[i] - z) / (r->z[i] - r->z[i + 1]));
    return r->x[side][r->n - 1];
}

/// The lower chord line: level at the eaves, `rise` higher along the fold, straight from the fold to each eave.
/// At a truss this is the truss's own chord; between trusses it rules the surface by the fraction across the side.
static float chord_line(const roofplan *r, float x, float z) {
    int side = x >= r->fold;
    float xe = eave_x(r, side, z);
    float u = (x - r->fold) / (xe - r->fold);
    return r->yb + r->rise * (1 - clampf(u, 0, 1));
}

static float deck_under(const roofplan *r, float x, float z) { return chord_line(r, x, z) + r->depth; }

/// The deck's upward normal at a point on one side of the fold (central differences of the underside).
static v3 side_normal(const roofplan *r, int side, float x, float z) {
    float h = 0.25f;
    float x0 = side ? fmaxf(r->fold, x - h) : x - h, x1 = side ? x + h : fminf(r->fold, x + h);
    if (x1 - x0 < 1e-3f) { x0 = side ? r->fold : r->fold - h; x1 = side ? r->fold + h : r->fold; }
    float dx = (deck_under(r, x1, z) - deck_under(r, x0, z)) / (x1 - x0);
    float dz = (deck_under(r, x, z + h) - deck_under(r, x, z - h)) / (2 * h);
    return norm(V3(-dx, 1, -dz));
}

/// The deck's upward normal at a point, on the side of the fold the point lies on.
static v3 deck_normal(const roofplan *r, float x, float z) { return side_normal(r, x >= r->fold, x, z); }

/// Emit one convex plan polygon of the deck on one side of the fold: the top and the underside, each facing out of the
/// deck, shaded with the surface's own normals so the ruled surface reads smooth and only the fold creases.
static void deck_cell(fc_mesh *m, const roofplan *r, int side, const v2 *p, int n) {
    for (int k = 1; k + 1 < n; k++) {
        v2 q[3] = {p[0], p[k], p[k + 1]};
        v3 t[3], u[3], nt[3], nu[3];
        for (int i = 0; i < 3; i++) {
            float d = deck_under(r, q[i].x, q[i].y);
            u[i] = V3(q[i].x, d, q[i].y);
            t[i] = V3(q[i].x, d + r->deck, q[i].y);
            nt[i] = side_normal(r, side, q[i].x, q[i].y);
            nu[i] = scale(nt[i], -1);
        }
        v3 g = cross(sub(t[1], t[0]), sub(t[2], t[0]));
        if (len(g) < 1e-9f) continue;
        if (g.y < 0) { v3 s = t[1]; t[1] = t[2]; t[2] = s; s = u[1]; u[1] = u[2]; u[2] = s;
                       s = nt[1]; nt[1] = nt[2]; nt[2] = s; s = nu[1]; nu[1] = nu[2]; nu[2] = s; }
        tri_smooth(m, FC_SLOT_ROOF, t[0], t[1], t[2], nt[0], nt[1], nt[2]);
        tri_smooth(m, FC_SLOT_ROOF_UNDER, u[0], u[2], u[1], nu[0], nu[2], nu[1]);
    }
}

/// Clip a plan polygon to one side of the eave inside a span where the eave is straight (f = side ? x - xe : xe - x).
static int clip_eave(const roofplan *r, int side, const v2 *in, int n, v2 *out) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        v2 a = in[i], b = in[(i + 1) % n];
        float fa = side ? a.x - eave_x(r, side, a.y) : eave_x(r, side, a.y) - a.x;
        float fb = side ? b.x - eave_x(r, side, b.y) : eave_x(r, side, b.y) - b.x;
        if (fa <= 0) out[m++] = a;
        if ((fa < 0 && fb > 0) || (fa > 0 && fb < 0)) {
            float t = fa / (fa - fb);
            v2 c = V2(lerpf(a.x, b.x, t), lerpf(a.y, b.y, t));
            // Land exactly on the eave so the edge members meet the deck.
            c.x = eave_x(r, side, c.y);
            out[m++] = c;
        }
    }
    return m;
}

/// The z interval of [zb, za] where a purlin line at x lies inside the eave (the eave is straight across it).
static int inside_span(const roofplan *r, float x, float zb, float za, float *z0, float *z1) {
    int side = x >= r->fold;
    float fa = side ? x - eave_x(r, side, za) : eave_x(r, side, za) - x;
    float fb = side ? x - eave_x(r, side, zb) : eave_x(r, side, zb) - x;
    if (fa > 0 && fb > 0) return 0;
    float lo = zb, hi = za;
    if (fa > 0) hi = za + (zb - za) * fa / (fa - fb);
    if (fb > 0) lo = zb + (za - zb) * fb / (fb - fa);
    *z0 = lo; *z1 = hi;
    return hi - lo > 0.05f;
}

/// A member under the deck along a purlin line, its top against the underside, square to the deck.
static void under_member(fc_mesh *m, const roofplan *r, int slot, float x, float za, float zb, float width, float depth) {
    float da = deck_under(r, x, za), db = deck_under(r, x, zb);
    v3 na = deck_normal(r, x, za), nb = deck_normal(r, x, zb), nn = norm(add(na, nb));
    v3 a = madd(V3(x, da, za), nn, -depth / 2), b = madd(V3(x, db, zb), nn, -depth / 2);
    beam(m, slot, a, b, width, depth, nn);
}

/// A strip standing on the deck along a purlin line.
static void over_member(fc_mesh *m, const roofplan *r, int slot, float x, float za, float zb, float width, float height) {
    float ta = deck_under(r, x, za) + r->deck, tb = deck_under(r, x, zb) + r->deck;
    v3 na = deck_normal(r, x, za), nb = deck_normal(r, x, zb), nn = norm(add(na, nb));
    beam(m, slot, madd(V3(x, ta, za), nn, height / 2), madd(V3(x, tb, zb), nn, height / 2), width, height, nn);
}

/// The fascia at a deck edge from a to b (plan points on the edge): the deck's thickness shown as a band that stands
/// a little proud of the top and below the underside, its outer face on the edge.
static void edge_band(fc_mesh *m, const roofplan *r, v2 a, v2 b, v2 out) {
    float t = 0.12f;
    v3 o = V3(out.x, 0, out.y);
    float ya = deck_under(r, a.x, a.y), yb = deck_under(r, b.x, b.y);
    v3 pa = madd(V3(a.x, ya + r->deck / 2 + 0.01f, a.y), o, -t / 2), pb = madd(V3(b.x, yb + r->deck / 2 + 0.01f, b.y), o, -t / 2);
    beam(m, FC_SLOT_FASCIA, pa, pb, t, r->deck + 0.08f, V3(0, 1, 0));
}

/// The seat under one truss end: a broad concrete head on the pier, a dark pad and the steel sole plate the chord
/// lands on. The parts step in and out so no two faces lie in one plane.
static void bearing_seat(venue *v, float turns, float yb) {
    fc_mesh *m = v->m;
    v3 out = radial(turns), along = cross(V3(0, 1, 0), out), up = V3(0, 1, 0);
    float rc = v->wallR + v->wallT / 2 + 0.2f, y0 = v->capTop, h = yb - y0;
    float head = 0.62f * h, pad = 0.14f * h, plate = h - head - pad;
    box(m, FC_SLOT_STRUCTURE, polar(v, rc, turns, y0 + head / 2), along, up, out, 0.78f, head / 2, 0.95f);
    box(m, FC_SLOT_RECESS, polar(v, rc, turns, y0 + head + pad / 2), along, up, out, 0.52f, pad / 2, 0.58f);
    box(m, FC_SLOT_STEEL, polar(v, rc, turns, y0 + head + pad + plate / 2), along, up, out, 0.64f, plate / 2, 0.70f);
}

/// The truss shoe: two gusset plates either side of the end post, standing on the sole plate.
static void truss_shoe(fc_mesh *m, float x, float z, float yb, float inward) {
    for (int s = -1; s <= 1; s += 2) {
        v3 c = V3(x + inward * 0.35f, yb + 0.6f, z + s * 0.52f);
        box(m, FC_SLOT_STEEL, c, V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1), 0.72f, 0.6f, 0.04f);
    }
}

static void roof(venue *v) {
    fc_mesh *m = v->m;
    int first = (int)P(v->p, "roof.firstPier", 24), last = (int)P(v->p, "roof.lastPier", 44), every = (int)P(v->p, "roof.everyPier", 2);
    float Rb = v->wallR + v->wallT / 2 + 0.2f;
    roofplan r;
    memset(&r, 0, sizeof r);
    // Reference section through home plate for the fold position, rise and depth (chapter 15 study).
    float zr = (float)P(v->p, "roof.referenceZ", 0.0);
    float dz = zr - v->cz;
    float Wref = 2 * sqrtf(Rb * Rb - dz * dz);
    r.fold = Wref / 2 - (float)P(v->p, "roof.fold", 0.40) * Wref;
    r.rise = (float)P(v->p, "roof.rise", 0.08) * Wref;
    r.depth = (float)P(v->p, "roof.depth", 0.05) * Wref;
    r.yb = v->capTop + 0.7f;
    r.deck = (float)P(v->p, "roof.deck", 0.35);
    // Purlin lines: the reference span in whole steps, so the ridge and both reference bearings fall on lines.
    int steps = (int)P(v->p, "roof.purlinSteps", 25);
    r.step = Wref / (float)(steps > 2 ? steps : 25);
    r.run = (int)P(v->p, "roof.runSteps", 5);
    if (r.run < 1) r.run = 1;
    for (int k = first; k <= last && r.n < 32; k += every) {
        v3 pr = polar(v, Rb, pier_turns(v, k), 0);
        r.z[r.n] = pr.z;
        r.x[1][r.n] = pr.x;
        r.x[0][r.n] = 2 * v->cx - pr.x;
        r.pier[r.n] = k;
        r.n++;
    }
    if (r.n < 2) return;
    r.ze = r.z[0] + (float)P(v->p, "roof.endOverhang", 2.0);
    float chordW = (float)P(v->p, "roof.chordWidth", 0.9), chordH = (float)P(v->p, "roof.chordHeight", 1.3);
    float web = (float)P(v->p, "roof.web", 0.45), post = (float)P(v->p, "roof.endPost", 0.9);

    // Plan stations: purlin lines across, and each bay split along its length so the deck follows the ruled surface.
    int jlo = -(int)ceilf((r.fold - fminf(r.x[0][0], r.x[0][r.n - 1]) + 1) / r.step);
    int jhi = (int)ceilf((fmaxf(r.x[1][0], r.x[1][r.n - 1]) - r.fold + 1) / r.step);
    int divs = (int)P(v->p, "roof.bayDivisions", 4);
    if (divs < 1) divs = 1;
    float zs[160];
    int nz = 0;
    zs[nz++] = r.ze;
    for (int i = 0; i + 1 < r.n && nz < 150; i++)
        for (int k = 0; k < divs; k++) zs[nz++] = lerpf(r.z[i], r.z[i + 1], (float)k / divs);
    zs[nz++] = r.z[r.n - 1];

    // The deck in broad runs: one continuous surface, clipped by the eaves.
    for (int j = jlo; j < jhi; j++) {
        float xa = r.fold + j * r.step, xb = r.fold + (j + 1) * r.step;
        int side = j >= 0;
        for (int k = 0; k + 1 < nz; k++) {
            float za = zs[k], zb = zs[k + 1];
            v2 cell[4] = {V2(xa, za), V2(xb, za), V2(xb, zb), V2(xa, zb)};
            v2 cut[8];
            int n = clip_eave(&r, side, cell, 4, cut);
            if (n >= 3) deck_cell(m, &r, side, cut, n);
        }
    }
    // Purlins on every line (deeper ones where runs meet), seams over the run joints, the ridge beam and cap.
    for (int j = jlo; j <= jhi; j++) {
        float x = r.fold + j * r.step;
        int joint = j != 0 && j % r.run == 0;
        for (int k = 0; k + 1 < nz; k++) {
            float z0, z1;
            float za = k == 0 ? r.ze - 0.35f : zs[k], zb = zs[k + 1];
            if (!inside_span(&r, x, zb, za, &z0, &z1)) continue;
            if (j == 0) {
                under_member(m, &r, FC_SLOT_STEEL, x, z1, z0, 0.6f, 1.0f);
                over_member(m, &r, FC_SLOT_ROOF_UNDER, x, k == 0 ? r.ze - 0.12f : z1, z0, 0.8f, 0.28f);
            } else {
                under_member(m, &r, FC_SLOT_STEEL, x, z1, z0, joint ? 0.45f : 0.35f, joint ? 0.9f : 0.55f);
                if (joint) over_member(m, &r, FC_SLOT_ROOF_UNDER, x, k == 0 ? r.ze - 0.12f : z1, z0, 0.22f, 0.12f);
            }
        }
    }
    // Trusses: deep chords on the chord line and the deck line, panel points on the purlin lines, verticals and
    // alternating diagonals, a full-depth end post over each seat.
    for (int i = 0; i < r.n; i++) {
        float z = r.z[i], xl = r.x[0][i], xr = r.x[1][i];
        float px[96];
        int np = 0;
        px[np++] = xl;
        for (int j = jlo; j <= jhi && np < 94; j++) {
            float x = r.fold + j * r.step;
            if (x > xl + 0.4f * r.step && x < xr - 0.4f * r.step) px[np++] = x;
        }
        px[np++] = xr;
        v3 lo[96], hi[96];
        for (int k = 0; k < np; k++) {
            float y = chord_line(&r, px[k], z);
            lo[k] = V3(px[k], y + chordH / 2, z);
            hi[k] = V3(px[k], y + r.depth - chordH / 2, z);
        }
        for (int k = 0; k + 1 < np; k++) {
            beam(m, FC_SLOT_STEEL, lo[k], lo[k + 1], chordW, chordH, V3(0, 1, 0));
            beam(m, FC_SLOT_STEEL, hi[k], hi[k + 1], chordW, chordH, V3(0, 1, 0));
            // Diagonals zig-zag from each bearing toward the fold, the first rising off the seat, so the two halves
            // mirror about the ridge.
            int left = px[k + 1] <= r.fold + 1e-3f;
            int fromBearing = left ? k : np - 2 - k;
            int rising = fromBearing % 2 == 0;
            if (left == rising) beam(m, FC_SLOT_STEEL, lo[k], hi[k + 1], web, web, V3(0, 0, 1));
            else beam(m, FC_SLOT_STEEL, hi[k], lo[k + 1], web, web, V3(0, 0, 1));
        }
        for (int k = 1; k + 1 < np; k++)
            beam(m, FC_SLOT_STEEL, add(lo[k], V3(0, chordH / 2, 0)), add(hi[k], V3(0, -chordH / 2, 0)), 0.5f, 0.5f, V3(0, 0, 1));
        for (int side = 0; side < 2; side++) {
            float x = side ? xr : xl;
            beam(m, FC_SLOT_STEEL, V3(x, r.yb, z), V3(x, r.yb + r.depth, z), post, post, V3(0, 0, 1));
            truss_shoe(m, x, z, r.yb, side ? -1.0f : 1.0f);
            int k = r.pier[i];
            bearing_seat(v, side ? pier_turns(v, k) : -pier_turns(v, k), r.yb);
        }
    }
    // Edge members: an eave beam from end post to end post along each side, beams under the overhang's sides and
    // tip, and the fascia band showing the deck's thickness on every edge where the roof stops.
    for (int side = 0; side < 2; side++) {
        float sgn = side ? 1.0f : -1.0f;
        for (int i = 0; i + 1 < r.n; i++) {
            v3 a = V3(r.x[side][i], r.yb + r.depth - 0.45f, r.z[i]), b = V3(r.x[side][i + 1], r.yb + r.depth - 0.45f, r.z[i + 1]);
            beam(m, FC_SLOT_STEEL, a, b, 0.6f, 0.9f, V3(0, 1, 0));
            float dxs = r.x[side][i + 1] - r.x[side][i], dzs = r.z[i + 1] - r.z[i];
            v2 out = V2(dzs, -dxs);
            if (out.x * sgn < 0) out = V2(-out.x, -out.y);
            float ol = sqrtf(out.x * out.x + out.y * out.y);
            edge_band(m, &r, V2(r.x[side][i], r.z[i]), V2(r.x[side][i + 1], r.z[i + 1]), V2(out.x / ol, out.y / ol));
        }
        float x0 = r.x[side][0];
        beam(m, FC_SLOT_STEEL, V3(x0, r.yb + r.depth - 0.45f, r.z[0]), V3(x0, r.yb + r.depth - 0.45f, r.ze - 0.3f), 0.6f, 0.9f, V3(0, 1, 0));
        edge_band(m, &r, V2(x0, r.z[0]), V2(x0, r.ze), V2(sgn, 0));
    }
    {
        float xs[128];
        int nx = 0;
        xs[nx++] = r.x[0][0];
        for (int j = jlo; j <= jhi && nx < 126; j++) {
            float x = r.fold + j * r.step;
            if (x > r.x[0][0] + 0.05f && x < r.x[1][0] - 0.05f) xs[nx++] = x;
        }
        xs[nx++] = r.x[1][0];
        for (int k = 0; k + 1 < nx; k++) {
            float zt = r.ze - 0.3f;
            v3 a = V3(xs[k], deck_under(&r, xs[k], zt) - 0.4f, zt), b = V3(xs[k + 1], deck_under(&r, xs[k + 1], zt) - 0.4f, zt);
            beam(m, FC_SLOT_STEEL, a, b, 0.5f, 0.8f, V3(0, 1, 0));
            edge_band(m, &r, V2(xs[k], r.ze), V2(xs[k + 1], r.ze), V2(0, 1));
        }
    }
    // Behind the last truss the deck falls steeply to an edge beam on the back wall, carried by rafters on the purlin
    // lines and seated on the back piers.
    {
        int i = r.n - 1;
        float zl = r.z[i], xl = r.x[0][i], xr = r.x[1][i];
        float yBack = r.yb + 1.0f;
        float xs[64];
        int nx = 0;
        xs[nx++] = xl;
        for (int j = jlo; j <= jhi && nx < 62; j++) {
            float x = r.fold + j * r.step;
            if (x > xl + 0.05f && x < xr - 0.05f) xs[nx++] = x;
        }
        xs[nx++] = xr;
        v3 top[64], bot[64], nrm[64];
        for (int k = 0; k < nx; k++) {
            float tx = (xs[k] - v->cx) / Rb;
            float zw = v->cz - Rb * sqrtf(fmaxf(0, 1 - tx * tx));
            top[k] = V3(xs[k], deck_under(&r, xs[k], zl) + r.deck, zl);
            bot[k] = V3(xs[k], yBack + r.deck, fminf(zw, zl - 0.05f));
            v3 dir = sub(top[k], bot[k]);
            nrm[k] = norm(cross(dir, V3(1, 0, 0)));
            if (nrm[k].z > 0) nrm[k] = scale(nrm[k], -1);
        }
        for (int k = 0; k + 1 < nx; k++) {
            quad(m, FC_SLOT_ROOF, top[k], top[k + 1], bot[k + 1], bot[k], add(nrm[k], nrm[k + 1]));
            v3 a = madd(top[k], nrm[k], -r.deck), b = madd(top[k + 1], nrm[k + 1], -r.deck);
            v3 c = madd(bot[k + 1], nrm[k + 1], -r.deck), d = madd(bot[k], nrm[k], -r.deck);
            quad(m, FC_SLOT_ROOF_UNDER, a, b, c, d, scale(add(nrm[k], nrm[k + 1]), -1));
            // The back edge beam along the wall, and its fascia.
            v3 ea = V3(bot[k].x, yBack - 0.45f, bot[k].z), eb = V3(bot[k + 1].x, yBack - 0.45f, bot[k + 1].z);
            beam(m, FC_SLOT_STEEL, ea, eb, 0.6f, 0.9f, V3(0, 1, 0));
        }
        for (int k = 1; k + 1 < nx; k++) {
            v3 a = madd(madd(top[k], nrm[k], -r.deck), nrm[k], -0.3f), b = madd(madd(bot[k], nrm[k], -r.deck), nrm[k], -0.3f);
            beam(m, FC_SLOT_STEEL, a, b, 0.35f, 0.6f, scale(nrm[k], -1));
        }
        for (int k = r.pier[i] + every; k <= v->piers - r.pier[i] - every; k += every) bearing_seat(v, pier_turns(v, k), yBack - 0.9f);
    }
}

// MARK: Outfield decks, overlooks, canopies and the board support

typedef struct { float t0, t1, top; int overlook; } flight;

/// A flight of decorative tiers. A flank wall closes each end, except an end shared with a taller flight, whose flank
/// covers it (two walls in one plane would fight in the depth buffer, chapter 29).
static void deck(venue *v, float t0, float t1, float top, float rBack, int flank0, int flank1) {
    fc_mesh *m = v->m;
    // Decorative tiers rising from the shell's top toward the rear wall: no targets.
    float y0 = v->capTop;
    float r0 = v->wallR + v->wallT;
    int tiers = (int)fmaxf(1, roundf((top - y0) / 0.75f));
    float run = (rBack - r0) / tiers, rise = (top - y0) / tiers;
    for (int k = 0; k < tiers; k++) {
        float ra = r0 + run * k, rb = ra + run, y = y0 + rise * (k + 1);
        ring_flat(v, FC_SLOT_STRUCTURE, ra, rb, y, t0, t1);
        ring_wall(v, FC_SLOT_STRUCTURE_SHADE, ra, y - rise, y, t0, t1);
        // A band of seat backs on every tier, broken at the flight ends.
        float tt0 = t0 + 0.6f / (ra * (float)FC_TAU), tt1 = t1 - 0.6f / (ra * (float)FC_TAU);
        if (tt1 > tt0) {
            ring_wall(v, (k % 4 == 3) ? FC_SLOT_SEAT_BAND : FC_SLOT_SEAT, ra + run * 0.55f, y, y + 0.42f, tt0, tt1);
            ring_flat(v, FC_SLOT_SEAT, ra + run * 0.2f, ra + run * 0.55f, y + 0.3f, tt0, tt1);
        }
    }
    // Rear wall and the flank walls closing each flight.
    ring_wall(v, FC_SLOT_STRUCTURE, rBack, y0, top + 3.2f, t0, t1);
    ring_flat(v, FC_SLOT_STRUCTURE_SHADE, rBack, rBack + 0.6f, top + 3.2f, t0, t1);
    for (int side = 0; side < 2; side++) {
        if (!(side ? flank1 : flank0)) continue;
        float t = side ? t1 : t0;
        v3 a = polar(v, r0, t, y0), b = polar(v, rBack, t, top), c = polar(v, rBack, t, top + 3.2f), d = polar(v, r0, t, y0 + 1.2f);
        v3 e = polar(v, rBack, t, y0);
        // The shaded part under the tiers and the lit part above them, each drawn once on both faces.
        v3 n = cross(V3(0, 1, 0), radial(t));
        tri_n(m, FC_SLOT_STRUCTURE_SHADE, a, e, b, n);
        tri_n(m, FC_SLOT_STRUCTURE_SHADE, a, e, b, scale(n, -1));
        quad2(m, FC_SLOT_STRUCTURE, d, a, b, c);
    }
    // Front fascia of the deck over the shell top.
    ring_wall(v, FC_SLOT_STRUCTURE_SHADE, r0 - 0.05f, y0 - 0.6f, y0 + 1.0f, t0, t1);
}

static void canopy(venue *v, float t0, float t1, float top, float rBack) {
    fc_mesh *m = v->m;
    float y = top + (float)P(v->p, "canopy.height", 3.0), reach = (float)P(v->p, "canopy.reach", 7.5);
    float rf = rBack - reach;
    // Each end stands 3 cm clear of any flank wall it meets, so the end face never lies in the flank's plane.
    float clear = 0.03f / (rf * (float)FC_TAU);
    t0 += clear;
    t1 -= clear;
    // Thin level plate, a recessed underside and a folded front lip, closed into one slab: the step up into the recess,
    // the back against the rear wall and both ends, which show the slab's thickness (chapter 29). The slab bears on the
    // rear wall and the brackets.
    ring_flat(v, FC_SLOT_ROOF, rf, rBack, y + 0.25f, t0, t1);
    ring_flat(v, FC_SLOT_ROOF_UNDER, rf + 0.6f, rBack, y - 0.05f, t0, t1);
    ring_wall(v, FC_SLOT_ROOF, rf, y - 0.5f, y + 0.25f, t0, t1);
    ring_flat(v, FC_SLOT_ROOF_UNDER, rf, rf + 0.6f, y - 0.5f, t0, t1);
    ring_wall(v, FC_SLOT_ROOF_UNDER, rf + 0.6f, y - 0.5f, y - 0.05f, t0, t1);
    ring_wall(v, FC_SLOT_ROOF_UNDER, rBack - 0.03f, y - 0.05f, y + 0.25f, t0, t1);
    for (int side = 0; side < 2; side++) {
        float t = side ? t1 : t0;
        v3 n = scale(cross(V3(0, 1, 0), radial(t)), side ? 1.0f : -1.0f);
        v3 p[6] = {polar(v, rf, t, y - 0.5f), polar(v, rf, t, y + 0.25f), polar(v, rBack, t, y + 0.25f), polar(v, rBack, t, y - 0.05f),
                   polar(v, rf + 0.6f, t, y - 0.05f), polar(v, rf + 0.6f, t, y - 0.5f)};
        quad(m, FC_SLOT_ROOF, p[0], p[1], p[4], p[5], n);
        quad(m, FC_SLOT_ROOF, p[1], p[2], p[3], p[4], n);
    }
    // Paired tapering brackets at every second pier inside the canopy.
    for (int k = 0; k < v->piers; k++) {
        float t = pier_turns(v, k);
        if (wrap(t - t0) < 0.001f || wrap(t1 - t) < 0.001f || k % 2) continue;
        for (int pair = -1; pair <= 1; pair += 2) {
            float tp = t + pair * 0.35f / (rBack * (float)FC_TAU);
            v3 root = polar(v, rBack - 0.1f, tp, y - 2.4f), tip = polar(v, rf + 1.0f, tp, y - 0.05f), heel = polar(v, rBack - 0.1f, tp, y);
            tube(m, FC_SLOT_STEEL, root, tip, 0.16f, 0.07f, 6, 1);
            tube(m, FC_SLOT_STEEL, heel, tip, 0.1f, 0.06f, 6, 1);
        }
    }
}

static void outfield(venue *v) {
    // Upper decks step down toward centre in unequal flights; the third-base side reaches farther around the bowl.
    // Bearings in turns, negative on the third-base side; the gap between the overlooks holds the board (DD-G2).
    float rBack = (float)P(v->p, "deck.back", 101.0);
    float e = v->endTurns;
    float d = 1.0f / 360;
    flight fl[] = {
        {-e, -62 * d, (float)P(v->p, "deck.topA", 24.0), 0}, {-62 * d, -36 * d, (float)P(v->p, "deck.topB", 19.5), 0},
        {-36 * d, -16 * d, (float)P(v->p, "deck.topC", 15.5), 0}, {-16 * d, v->gapFrom, 0, 1},
        {v->gapTo, 62 * d, 0, 1}, {62 * d, 76 * d, (float)P(v->p, "deck.topD", 16.5), 0}, {76 * d, e, (float)P(v->p, "deck.topE", 21.0), 0},
    };
    int nf = (int)(sizeof fl / sizeof fl[0]);
    for (int i = 0; i < nf; i++) {
        flight f = fl[i];
        float t0 = f.t0 < f.t1 ? f.t0 : f.t1, t1 = f.t0 < f.t1 ? f.t1 : f.t0;
        if (f.overlook) {
            // A planted overlook on the cap: a level terrace with planters on its corners and a front rail.
            float y = v->capTop + 0.9f;
            float r0 = v->wallR + v->wallT, r1 = r0 + 9.0f;
            ring_flat(v, FC_SLOT_LANDING, r0 - 0.4f, r1, y, t0, t1);
            ring_wall(v, FC_SLOT_STRUCTURE_SHADE, r0 - 0.45f, v->capTop, y + 0.15f, t0, t1);
            ring_wall(v, FC_SLOT_STRUCTURE, r1, v->concourse - 6.0f, y, t0, t1);
            for (int c = 0; c < 2; c++) {
                float tc = c ? t1 - 0.006f : t0 + 0.006f;
                for (int k = 0; k < 3; k++) {
                    v3 base = polar(v, r0 + 1.2f + 2.9f * k, tc, y);
                    v3 out = radial(tc), along = cross(V3(0, 1, 0), out);
                    box(v->m, FC_SLOT_PLANTER, add(base, V3(0, 0.39f, 0)), along, V3(0, 1, 0), out, 0.8f, 0.38f, 0.8f);
                    for (int leaf = 0; leaf < 6; leaf++) {
                        float ang = (float)FC_TAU * leaf / 6 + 0.4f * k;
                        v3 dir = norm(add(add(scale(along, cosf(ang) * 0.8f), scale(out, sinf(ang) * 0.8f)), V3(0, 0.9f, 0)));
                        frame3 lf;
                        lf.o = madd(add(base, V3(0, 0.82f, 0)), dir, 0.42f);
                        lf.y = dir; lf.x = norm(cross(dir, V3(0, 1, 0.001f))); lf.z = cross(lf.x, lf.y);
                        ellipsoid(v->m, FC_SLOT_FOLIAGE, lf, V3(0.22f, 0.5f, 0.05f), 4, 6);
                    }
                }
            }
            int n = (int)ceilf((t1 - t0) * v->piers * 2);
            for (int k = 0; k < n; k++) {
                float a = t0 + (t1 - t0) * k / n, b = t0 + (t1 - t0) * (k + 1) / n;
                tube(v->m, FC_SLOT_RAIL, polar(v, r0 - 0.2f, a, y + 1.05f), polar(v, r0 - 0.2f, b, y + 1.05f), 0.03f, 0.03f, 5, 0);
                tube(v->m, FC_SLOT_RAIL, polar(v, r0 - 0.2f, a, y), polar(v, r0 - 0.2f, a, y + 1.05f), 0.02f, 0.02f, 5, 0);
            }
            continue;
        }
        // A flank stands at each end unless the neighbouring flight shares the end and stands taller.
        int flank0 = 1, flank1 = 1;
        for (int k = 0; k < nf; k++) {
            if (k == i || fl[k].overlook) continue;
            float k0 = fl[k].t0 < fl[k].t1 ? fl[k].t0 : fl[k].t1, k1 = fl[k].t0 < fl[k].t1 ? fl[k].t1 : fl[k].t0;
            if (fabsf(k1 - t0) < 1e-5f && fl[k].top >= f.top) flank0 = 0;
            if (fabsf(k0 - t1) < 1e-5f && fl[k].top > f.top) flank1 = 0;
        }
        deck(v, t0, t1, f.top, rBack, flank0, flank1);
        // Canopies stop at the last full bay before an overlook and leave a gap to the main roof.
        float c0 = t0, c1 = t1;
        float bay = 1.0f / v->piers;
        if (i + 1 < nf && fl[i + 1].overlook) c1 = floorf(t1 / bay) * bay - (fmodf(t1, bay) < 1e-4f ? bay : 0);
        if (i > 0 && fl[i - 1].overlook) c0 = ceilf(t0 / bay) * bay + (fmodf(t0, bay) < 1e-4f ? bay : 0);
        if (fabsf(fabsf(t0) - e) < 1e-3f) c0 = t0 + 0.008f;
        if (fabsf(fabsf(t1) - e) < 1e-3f) c1 = t1 - 0.008f;
        if (c1 > c0) canopy(v, c0, c1, f.top, rBack);
    }
    // The clubhouse: a long low block on the concourse in the gap, its uninterrupted front panel carrying the
    // lettering band below the board (chapter 17 places the marks).
    float f0 = (float)P(v->p, "fascia.from", 12.0 / 360), f1 = (float)P(v->p, "fascia.to", 44.0 / 360);
    float rf = v->wallR + v->wallT + (float)P(v->p, "fascia.setback", 2.5);
    float fy0 = v->concourse, fy1 = v->concourse + (float)P(v->p, "fascia.height", 2.6) * v->A;
    float band = (float)P(v->p, "fascia.band", 2.4);
    ring_wall(v, FC_SLOT_STRUCTURE, rf, fy0, fy1 - band, f0, f1);
    ring_wall(v, FC_SLOT_FASCIA, rf - 0.02f, fy1 - band, fy1, f0, f1);
    ring_flat(v, FC_SLOT_STRUCTURE_SHADE, rf - 0.3f, rf + 9.0f, fy1, f0, f1);
    ring_wall(v, FC_SLOT_STRUCTURE_SHADE, rf - 0.3f, fy1 - 0.25f, fy1 + 0.02f, f0, f1);
    // The home mark and club name are optional when the caller supplies its own artwork.
    if (P(v->p, "fascia.mark", 1) > 0) {
        char text[48];
        int n = param_text(v->p, "fascia.text", text, (int)sizeof text);
        float unit = band * 0.70f / 6;
        float markW = band * 0.92f / 0.76f;
        float tw = n ? text_width(text, unit) : 0, gapW = n ? unit * 5 : 0;
        float total = markW + gapW + tw;
        float mid = (f0 + f1) / 2, r = rf - 0.02f, turn = r * (float)FC_TAU;
        // Mark on the left as seen from the field, then the words; the group is centred on the panel.
        wall_at mark = {v, r, fy1 - band / 2 + 0.04f * band, mid + (-total / 2 + markW / 2) / turn};
        mark_home(v->m, wall_map, &mark, markW, FC_SLOT_HOME, FC_SLOT_HOME_ACCENT, 0.02f, FC_FACING_STADIUM);
        if (n) {
            wall_at words = {v, r, fy1 - band + 0.15f * band, mid + (-total / 2 + markW + gapW) / turn};
            text_strokes(v->m, wall_map, &words, text, unit, FC_SLOT_LETTERING, 0.02f, FC_FACING_STADIUM);
        }
    }
    // Its glazed ground floor and end walls.
    ring_wall(v, FC_SLOT_WALL_GLASS, rf - 0.03f, fy0 + 0.3f, fy1 - band - 0.4f, f0 + 0.004f, f1 - 0.004f);
    for (int s = 0; s < 2; s++) {
        float t = s ? f1 : f0;
        v3 a = polar(v, rf, t, fy0), b = polar(v, rf + 9.0f, t, fy0), c = polar(v, rf + 9.0f, t, fy1), dd = polar(v, rf, t, fy1);
        quad2(v->m, FC_SLOT_STRUCTURE_SHADE, a, b, c, dd);
    }
    // The board's rear support frame: two columns under the case quarter points, rising from the ground behind
    // the clubhouse, and a beam behind the face. The housing itself is built in board space.
    {
        float a = v->boardFacing * (float)FC_TAU;
        v3 n = V3(sinf(a), 0, cosf(a));        // toward the field
        v3 right = cross(V3(0, 1, 0), scale(n, -1));
        v3 c = V3(v->boardX, v->boardY, v->boardZ);
        // The housing's case is 0.10 H deep behind the active plane, which sits 0.55 m in front of the board centre;
        // the columns stand just behind the case and rise to its top, the beam carrying its bottom edge.
        float caseBack = (float)P(v->p, "board.caseDepth", 0.10) * v->boardH - (float)P(v->p, "board.faceOffset", 0.55);
        float back = caseBack + 0.45f;
        float band = (float)P(v->p, "board.band", 0.025) * v->boardH, lip = (float)P(v->p, "board.lip", 0.035) * v->boardH;
        float bottom = v->boardY - v->boardH / 2 - band - lip - 0.2f;
        float topOfCase = v->boardY + v->boardH / 2 + (float)P(v->p, "board.header", 0.14) * v->boardH;
        for (int s = -1; s <= 1; s += 2) {
            v3 foot = madd(madd(c, n, -back), right, s * v->boardW / 4);
            v3 b0 = foot; b0.y = 0;
            v3 b1 = foot; b1.y = topOfCase;
            beam(v->m, FC_SLOT_STEEL, b0, b1, 0.9f, 0.9f, n);
            v3 kb = foot; kb.y = bottom;
            v3 k1 = madd(kb, n, -2.5f); k1.y = bottom - 4.0f;
            beam(v->m, FC_SLOT_STEEL, k1, kb, 0.4f, 0.4f, right);
        }
        v3 l = madd(madd(c, n, -back), right, -v->boardW / 4), r = madd(madd(c, n, -back), right, v->boardW / 4);
        l.y = r.y = bottom;
        beam(v->m, FC_SLOT_STEEL, l, r, 0.8f, 1.0f, V3(0, 1, 0));
    }
}

// MARK: Planting

static void planting(venue *v) {
    fc_mesh *m = v->m;
    int first = (int)P(v->p, "garden.first", 20), count = (int)P(v->p, "garden.seats", 5);
    // Garden bearings span from the first garden seat to the last, plus half a pitch each side.
    float ta = v->start - (first + count - 0.5f) / v->seats, tb = v->start - (first - 0.5f) / v->seats;
    for (int row = 0; row < v->rows; row++) {
        float r = v->rr[row] + 1.55f, y = v->fl[row];
        int n = (int)((tb - ta) * (float)FC_TAU * r / 2.6f);
        for (int k = 0; k < n; k++) {
            float t = ta + (tb - ta) * (k + 0.5f) / n;
            if (aisle_at(v, t, r, 0.6f) >= 0) continue;
            // Staggered planter boxes behind the seats: low broad leaf fans clear of heads.
            float stagger = (k % 2) ? 0.25f : -0.1f;
            v3 c = polar(v, r + stagger, t, y + 0.26f);
            v3 out = radial(t), along = cross(V3(0, 1, 0), out);
            box(m, FC_SLOT_PLANTER, c, along, V3(0, 1, 0), out, 0.9f, 0.25f, 0.28f);
            for (int leaf = 0; leaf < 5; leaf++) {
                float ang = -0.9f + 0.45f * leaf;
                v3 dir = norm(add(scale(along, sinf(ang)), add(scale(out, 0.35f), V3(0, 0.75f + 0.1f * (leaf % 2), 0))));
                frame3 lf;
                lf.o = madd(add(c, V3(0, 0.22f, 0)), dir, 0.28f);
                lf.y = dir; lf.x = norm(cross(dir, out)); lf.z = cross(lf.x, lf.y);
                ellipsoid(m, FC_SLOT_FOLIAGE, lf, V3(0.16f, 0.34f, 0.04f), 4, 6);
            }
        }
    }
    // Taller branching stems behind the rear wall of the garden sector.
    int trees = (int)((tb - ta) * (float)FC_TAU * (v->wallR + 6) / 4.5f);
    for (int k = 0; k < trees; k++) {
        float t = ta + (tb - ta) * (k + 0.5f) / trees;
        float r = v->wallR + v->wallT + 2.5f + 1.5f * fc_hash01(k, 7, 3);
        float h = 9.5f + 3.0f * fc_hash01(k, 9, 1);
        v3 base = polar(v, r, t, v->concourse);
        v3 topP = add(base, V3(0, h, 0));
        tube(m, FC_SLOT_STEM, base, topP, 0.16f, 0.09f, 6, 0);
        for (int b = 0; b < 3; b++) {
            float ang = (float)FC_TAU * (b / 3.0f + fc_hash01(k, b, 5));
            v3 dir = norm(V3(cosf(ang), 1.1f, sinf(ang)));
            v3 s0 = add(base, V3(0, h * (0.45f + 0.15f * b), 0));
            v3 s1 = madd(s0, dir, 2.4f);
            tube(m, FC_SLOT_STEM, s0, s1, 0.08f, 0.05f, 5, 0);
            frame3 lf = frame_identity();
            lf.o = s1;
            ellipsoid(m, FC_SLOT_FOLIAGE_HIGH, lf, V3(1.4f, 1.0f, 1.4f), 5, 8);
        }
        frame3 crown = frame_identity();
        crown.o = topP;
        ellipsoid(m, FC_SLOT_FOLIAGE_HIGH, crown, V3(1.8f, 1.3f, 1.8f), 5, 8);
    }
}

// MARK: The distant layer

// Chapter 29's long view, beyond the near parapet: three rows of low flat roofs (each farther row taller and paler, so it
// shows over the nearer one; the near row sits in the opening's left third as seen from home plate, the middle row
// beyond the first-base end of the clubhouse, where the ride sees it between the clubhouse and the overlook), two stair
// towers kept to the left third, and a long pale ridge that dips into a saddle behind the middle third. Contrast and
// detail fall with distance (chapter 15). Bearings are degrees here.

static float bump(float x, float c, float w) { float t = (x - c) / w; return t * t < 1 ? (1 - t * t) * (1 - t * t) : 0; }

static void low_roof(venue *v, float deg, float r, float w, float d, float h, int far) {
    float t = deg / 360;
    v3 out = radial(t), along = cross(V3(0, 1, 0), out), up = V3(0, 1, 0);
    v3 c = polar(v, r, t, h / 2);
    box(v->m, far ? FC_SLOT_DISTANT_FAR : FC_SLOT_DISTANT, c, along, up, out, w / 2, h / 2, d / 2);
    box(v->m, far ? FC_SLOT_RIDGE : FC_SLOT_DISTANT_FAR, add(c, V3(0, h / 2 + 0.35f, 0)), along, up, out, w / 2 + 0.5f, 0.35f, d / 2 + 0.5f);
}

static void distant(venue *v) {
    fc_mesh *m = v->m;
    // Near, middle and far rows; each block's place, size and height is fixed by the hash, not by a seed.
    for (int k = 0; k < 6; k++) {
        float deg = -14 + 28 * (k + 0.5f) / 6 + 3 * (fc_hash01(k, 1, 2) - 0.5f);
        low_roof(v, deg, 140 + 22 * fc_hash01(k, 3, 4), 22 + 10 * fc_hash01(k, 5, 6), 16, 13.5f + 3 * fc_hash01(k, 7, 8), 0);
    }
    for (int k = 0; k < 5; k++) {
        float deg = 22 + 42 * (k + 0.5f) / 5 + 4 * (fc_hash01(k, 21, 2) - 0.5f);
        low_roof(v, deg, 160 + 25 * fc_hash01(k, 23, 4), 26 + 12 * fc_hash01(k, 25, 6), 18, 15.5f + 3.5f * fc_hash01(k, 27, 8), 0);
    }
    for (int k = 0; k < 7; k++) {
        float deg = -22 + 92 * (k + 0.5f) / 7 + 4 * (fc_hash01(k, 11, 2) - 0.5f);
        low_roof(v, deg, 200 + 35 * fc_hash01(k, 13, 4), 30 + 14 * fc_hash01(k, 15, 6), 18, 19.5f + 4.5f * fc_hash01(k, 17, 8), 1);
    }
    // Stair towers: a tall shaft, a band of glazing near the top and a cap.
    for (int k = 0; k < 2; k++) {
        char key[32];
        snprintf(key, sizeof key, "distant.tower%d", k);
        float t = (float)P(v->p, key, k ? 0.0072 : -0.0083);
        snprintf(key, sizeof key, "distant.towerRadius%d", k);
        float r = (float)P(v->p, key, k ? 158.0 : 204.0);
        snprintf(key, sizeof key, "distant.towerHeight%d", k);
        float h = (float)P(v->p, key, k ? 24.0 : 28.0);
        v3 out = radial(t), along = cross(V3(0, 1, 0), out), up = V3(0, 1, 0);
        v3 c = polar(v, r, t, h / 2);
        box(m, FC_SLOT_DISTANT, c, along, up, out, 3.0f, h / 2, 3.0f);
        box(m, FC_SLOT_RECESS, add(c, V3(0, h / 2 - 2.4f, 0)), along, up, out, 3.08f, 0.9f, 3.08f);
        box(m, FC_SLOT_DISTANT_FAR, add(c, V3(0, h / 2 + 0.45f, 0)), along, up, out, 3.5f, 0.45f, 3.5f);
    }
    // The ridge: a long low silhouette far beyond the buildings, highest toward the flanks of the opening, with a saddle
    // that stays below the clubhouse line from home plate.
    float r = (float)P(v->p, "distant.ridgeRadius", 820);
    int n = 72;
    float from = -40, to = 92;
    for (int k = 0; k < n; k++) {
        float d0 = from + (to - from) * k / n, d1 = from + (to - from) * (k + 1) / n;
        float h[2];
        for (int e = 0; e < 2; e++) {
            float d = e ? d1 : d0;
            int kk = k + e;
            h[e] = 58 + 30 * bump(d, -14, 26) + 34 * bump(d, 54, 30) + 6 * sinf(d * 0.23f) + 4 * fc_hash01(kk, 2, 9);
        }
        v3 a = polar(v, r, d0 / 360, 0), b = polar(v, r, d1 / 360, 0);
        quad(m, FC_SLOT_RIDGE, a, b, add(b, V3(0, h[1], 0)), add(a, V3(0, h[0], 0)), scale(radial((d0 + d1) / 720), -1));
    }
}

static void read_venue(venue *v, fc_mesh *m, const fc_params *p) {
    v->m = m;
    v->p = p;
    v->cx = (float)P(p, "field.cx", 0.0);
    v->cz = (float)P(p, "field.cz", 45.0);
    v->rows = (int)P(p, "rows", 3);
    if (v->rows > 3) v->rows = 3;
    if (v->rows < 1) v->rows = 1;
    const float r[3] = {70, 74, 78}, f[3] = {2.0f, 4.5f, 7.0f};
    for (int i = 0; i < 3; i++) {
        char key[32];
        snprintf(key, sizeof key, "row%d.radius", i);
        v->rr[i] = (float)P(p, key, r[i]);
        snprintf(key, sizeof key, "row%d.floor", i);
        v->fl[i] = (float)P(p, key, f[i]);
    }
    v->seats = (int)P(p, "seats", 64);
    v->start = (float)P(p, "start", 0.5);
    v->A = (float)P(p, "A", 1.832);
    v->piers = (int)P(p, "shell.piers", 94);
    if (v->piers < 16) v->piers = 16;
    v->concourse = v->fl[v->rows - 1];
    v->wallR = v->rr[v->rows - 1] + 0.4f + (float)P(p, "shell.walk", 1.5) * v->A;
    v->wallT = (float)P(p, "shell.thickness", 0.6);
    v->pierW = (float)P(p, "shell.pier", 0.2) * v->A;
    v->lintelLo = v->concourse + (float)P(p, "shell.lintelLow", 1.4) * v->A;
    v->lintelHi = v->concourse + (float)P(p, "shell.lintelHigh", 1.6) * v->A;
    v->glassTop = v->concourse + (float)P(p, "shell.glassTop", 2.6) * v->A;
    v->capTop = v->concourse + (float)P(p, "shell.cap", 2.8) * v->A;
    int firstPier = (int)P(p, "roof.firstPier", 24);
    v->gapFrom = (float)P(p, "gap.from", -8.0 / 360);
    v->gapTo = (float)P(p, "gap.to", 48.0 / 360);
    v->endTurns = (float)firstPier / (float)v->piers;
    int every = (int)P(p, "aisle.every", 8);
    v->aisles = 0;
    for (int k = every / 2 - 1; k < v->seats && v->aisles < 16; k += every)
        v->aisleTurns[v->aisles++] = v->start - (k + 0.5f) / v->seats;
    v->aisleHalf = (float)P(p, "aisle.half", 0.8);
    v->boardX = (float)P(p, "board.x", 43);
    v->boardY = (float)P(p, "board.y", 24);
    v->boardZ = (float)P(p, "board.z", 119.5);
    v->boardW = (float)P(p, "board.width", 24);
    v->boardH = (float)P(p, "board.height", 13.5);
    v->boardFacing = (float)P(p, "board.facing", 0.5833);
}

void fc_build_venue(fc_mesh *mesh, const fc_params *params) {
    if (!mesh) return;
    venue v;
    read_venue(&v, mesh, params);
    ground(&v);
    terraces(&v);
    shell(&v);
    if (P(params, "roof.enabled", 1) > 0.5) roof(&v);
    outfield(&v);
    planting(&v);
    distant(&v);
    mesh_flip_z(mesh);
}
