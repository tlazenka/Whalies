// Venue mesh checks for chapter 29 (N01, N02 evidence, not shipped).
//
// Builds the same venue mesh the app builds and reports:
//   seams    face pairs that lie in one plane and overlap where a ride eye (every 15 degrees), home plate or the press box
//            can see them (the surfaces that flicker in a depth buffer), and visible parallel layers closer than 2 cm,
//            with the farthest ride eye's distance;
//   support  connected assemblies: triangles that share a corner, touch or cross are one assembly; every assembly that
//            carries roof, steel, fascia or canopy faces must reach the ground through the rest of the venue;
//   gaps     the clear distance between each canopy and every other roof or canopy surface;
//   rays     line of sight for each "label x0 y0 z0 x1 y1 z1" line of RAYS_FILE (stadium coordinates): "label clear",
//            or "label blocked SLOT DISTANCE" with the first face met and how far along the line it lies.
//
//   venue_check PARAMS_FILE [seams|support|gaps|all] | venue_check PARAMS_FILE rays RAYS_FILE
//
// PARAMS_FILE holds "param key value" lines (review.py writes it from the survey and the package).

#include "FieldConstruction.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct { float x, y, z; } vec;
static vec mk(float x, float y, float z) { vec v = {x, y, z}; return v; }
static vec sub(vec a, vec b) { return mk(a.x - b.x, a.y - b.y, a.z - b.z); }
static vec add(vec a, vec b) { return mk(a.x + b.x, a.y + b.y, a.z + b.z); }
static vec mul(vec a, float s) { return mk(a.x * s, a.y * s, a.z * s); }
static float dot(vec a, vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static vec cross(vec a, vec b) { return mk(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static float len(vec a) { return sqrtf(dot(a, a)); }
static vec unit(vec a) { float l = len(a); return l > 0 ? mul(a, 1 / l) : mk(0, 1, 0); }

typedef struct { vec a, b, c, n, lo, hi; float area; int slot; } tri;
static tri *T;
static int NT;

// MARK: Hash grid of triangle bounding boxes

#define CELL 4.0f
#define HASH (1 << 20)
typedef struct { int i, j, k, t, next; } entry;
static int *head;
static entry *E;
static int NE, CE;

static unsigned hash3(int i, int j, int k) { return ((unsigned)i * 73856093u ^ (unsigned)j * 19349663u ^ (unsigned)k * 83492791u) & (HASH - 1); }
static int cell(float v) { return (int)floorf(v / CELL); }

static void insert(int i, int j, int k, int t) {
    if (NE == CE) { CE = CE ? CE * 2 : 1 << 16; E = (entry *)realloc(E, sizeof(entry) * (size_t)CE); }
    unsigned h = hash3(i, j, k);
    E[NE].i = i; E[NE].j = j; E[NE].k = k; E[NE].t = t; E[NE].next = head[h];
    head[h] = NE++;
}

static void build_grid(void) {
    head = (int *)malloc(sizeof(int) * HASH);
    for (int h = 0; h < HASH; h++) head[h] = -1;
    for (int t = 0; t < NT; t++)
        for (int i = cell(T[t].lo.x); i <= cell(T[t].hi.x); i++)
            for (int j = cell(T[t].lo.y); j <= cell(T[t].hi.y); j++)
                for (int k = cell(T[t].lo.z); k <= cell(T[t].hi.z); k++) insert(i, j, k, t);
}

static void load(fc_mesh *m) {
    int total = 0;
    for (int s = 0; s < FC_SLOT_COUNT; s++) total += (int)fc_mesh_index_count(m, s) / 3;
    T = (tri *)malloc(sizeof(tri) * (size_t)(total + 1));
    for (int s = 0; s < FC_SLOT_COUNT; s++) {
        const float *p = fc_mesh_positions(m, s);
        const uint32_t *ix = fc_mesh_indices(m, s);
        int ni = (int)fc_mesh_index_count(m, s);
        for (int i = 0; i + 2 < ni; i += 3) {
            tri t;
            t.a = mk(p[3 * ix[i]], p[3 * ix[i] + 1], p[3 * ix[i] + 2]);
            t.b = mk(p[3 * ix[i + 1]], p[3 * ix[i + 1] + 1], p[3 * ix[i + 1] + 2]);
            t.c = mk(p[3 * ix[i + 2]], p[3 * ix[i + 2] + 1], p[3 * ix[i + 2] + 2]);
            vec n = cross(sub(t.b, t.a), sub(t.c, t.a));
            t.area = len(n) / 2;
            if (t.area < 1e-8f) continue;
            t.n = unit(n);
            t.lo = mk(fminf(t.a.x, fminf(t.b.x, t.c.x)), fminf(t.a.y, fminf(t.b.y, t.c.y)), fminf(t.a.z, fminf(t.b.z, t.c.z)));
            t.hi = mk(fmaxf(t.a.x, fmaxf(t.b.x, t.c.x)), fmaxf(t.a.y, fmaxf(t.b.y, t.c.y)), fmaxf(t.a.z, fmaxf(t.b.z, t.c.z)));
            t.slot = s;
            T[NT++] = t;
        }
    }
}

/// Visit each pair of triangles whose boxes (grown by pad) overlap, once, in the cell holding the overlap's low corner.
typedef void (*pair_fn)(int a, int b, void *ctx);
static void each_pair(float pad, pair_fn fn, void *ctx) {
    for (int h = 0; h < HASH; h++) {
        for (int e = head[h]; e >= 0; e = E[e].next) {
            for (int f = E[e].next; f >= 0; f = E[f].next) {
                if (E[e].i != E[f].i || E[e].j != E[f].j || E[e].k != E[f].k) continue;
                int a = E[e].t, b = E[f].t;
                tri *A = &T[a], *B = &T[b];
                if (A->lo.x > B->hi.x + pad || B->lo.x > A->hi.x + pad || A->lo.y > B->hi.y + pad || B->lo.y > A->hi.y + pad ||
                    A->lo.z > B->hi.z + pad || B->lo.z > A->hi.z + pad) continue;
                // The pair is visited in one shared cell: the one holding the low corner of the two boxes' overlap.
                int i0 = cell(fmaxf(A->lo.x, B->lo.x)), j0 = cell(fmaxf(A->lo.y, B->lo.y)), k0 = cell(fmaxf(A->lo.z, B->lo.z));
                if (E[e].i != i0 || E[e].j != j0 || E[e].k != k0) continue;
                fn(a, b, ctx);
            }
        }
    }
}

// MARK: Geometry

/// Area of the overlap of two triangles projected onto a plane with basis (u, v), and points inside it (plane coordinates):
/// its centroid and three points halfway from the centroid to its corners.
static float overlap_area(const tri *A, const tri *B, vec u, vec v, float inside[4][2]) {
    float px[16], py[16], qx[16], qy[16];
    vec a3[3] = {A->a, A->b, A->c}, b3[3] = {B->a, B->b, B->c};
    int n = 3;
    // Plane coordinates relative to A's first corner, so the area sums do not cancel in single precision.
    for (int i = 0; i < 3; i++) { px[i] = dot(sub(b3[i], A->a), u); py[i] = dot(sub(b3[i], A->a), v); }
    float ax[3], ay[3];
    for (int i = 0; i < 3; i++) { ax[i] = dot(sub(a3[i], A->a), u); ay[i] = dot(sub(a3[i], A->a), v); }
    float s = (ax[1] - ax[0]) * (ay[2] - ay[0]) - (ay[1] - ay[0]) * (ax[2] - ax[0]);
    for (int e = 0; e < 3; e++) {
        float x0 = ax[e], y0 = ay[e], x1 = ax[(e + 1) % 3], y1 = ay[(e + 1) % 3];
        int m = 0;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            float di = ((x1 - x0) * (py[i] - y0) - (y1 - y0) * (px[i] - x0)) * (s > 0 ? 1 : -1);
            float dj = ((x1 - x0) * (py[j] - y0) - (y1 - y0) * (px[j] - x0)) * (s > 0 ? 1 : -1);
            if (di >= 0) { qx[m] = px[i]; qy[m] = py[i]; m++; }
            if ((di >= 0) != (dj >= 0)) {
                float t = di / (di - dj);
                qx[m] = px[i] + (px[j] - px[i]) * t; qy[m] = py[i] + (py[j] - py[i]) * t; m++;
            }
        }
        n = m;
        for (int i = 0; i < n; i++) { px[i] = qx[i]; py[i] = qy[i]; }
        if (n < 3) return 0;
    }
    float area = 0, gx = 0, gy = 0;
    for (int i = 0; i < n; i++) {
        float c = px[i] * py[(i + 1) % n] - px[(i + 1) % n] * py[i];
        area += c;
        gx += (px[i] + px[(i + 1) % n]) * c;
        gy += (py[i] + py[(i + 1) % n]) * c;
    }
    if (fabsf(area) < 1e-12f) return 0;
    gx /= 3 * area; gy /= 3 * area;
    inside[0][0] = gx; inside[0][1] = gy;
    for (int k = 1; k < 4; k++) {
        int i = (k - 1) * n / 3;
        inside[k][0] = (gx + px[i]) / 2; inside[k][1] = (gy + py[i]) / 2;
    }
    return fabsf(area) / 2;
}

static int ray_tri(vec o, vec d, const tri *t, float *hit) {
    vec e1 = sub(t->b, t->a), e2 = sub(t->c, t->a), p = cross(d, e2);
    float det = dot(e1, p);
    if (fabsf(det) < 1e-12f) return 0;
    float inv = 1 / det;
    vec s = sub(o, t->a);
    // Edges count as inside (a little beyond), so a ray cannot slip between the two triangles of a quad.
    const float eps = 1e-4f;
    float u = dot(s, p) * inv;
    if (u < -eps || u > 1 + eps) return 0;
    vec q = cross(s, e1);
    float w = dot(d, q) * inv;
    if (w < -eps || u + w > 1 + eps) return 0;
    float h = dot(e2, q) * inv;
    if (h <= 0) return 0;
    *hit = h;
    return 1;
}

/// Whether the segment from o to target is clear of every triangle except two (3D walk through the grid cells).
static int *stamp;
static int stampId;
static int blocker = -1;
static float blockedAt;
static int clear_to(vec o, vec target, int skipA, int skipB) {
    vec d = sub(target, o);
    float L = len(d);
    if (L < 1e-6f) return 1;
    vec u = mul(d, 1 / L);
    int i = cell(o.x), j = cell(o.y), k = cell(o.z);
    int ti = cell(target.x), tj = cell(target.y), tk = cell(target.z);
    int si = u.x > 0 ? 1 : -1, sj = u.y > 0 ? 1 : -1, sk = u.z > 0 ? 1 : -1;
    float nx = ((i + (si > 0)) * CELL - o.x) / (u.x != 0 ? u.x : 1e-30f), ny = ((j + (sj > 0)) * CELL - o.y) / (u.y != 0 ? u.y : 1e-30f);
    float nz = ((k + (sk > 0)) * CELL - o.z) / (u.z != 0 ? u.z : 1e-30f);
    float dx = CELL / fabsf(u.x != 0 ? u.x : 1e-30f), dy = CELL / fabsf(u.y != 0 ? u.y : 1e-30f), dz = CELL / fabsf(u.z != 0 ? u.z : 1e-30f);
    if (u.x == 0) nx = 1e30f;
    if (u.y == 0) ny = 1e30f;
    if (u.z == 0) nz = 1e30f;
    stampId++;
    blocker = -1;
    for (int step = 0; step < 4096; step++) {
        for (int e = head[hash3(i, j, k)]; e >= 0; e = E[e].next) {
            if (E[e].i != i || E[e].j != j || E[e].k != k) continue;
            int t = E[e].t;
            if (t == skipA || t == skipB || stamp[t] == stampId) continue;
            stamp[t] = stampId;
            float h;
            if (ray_tri(o, u, &T[t], &h) && h < L - 1e-3f) {
                // The nearest face in this cell, not the first one listed.
                if (blocker < 0 || h < blockedAt) { blocker = t; blockedAt = h; }
            }
        }
        if (blocker >= 0) {
            // A face met in this cell may still lie beyond the cell's far wall; the walk stops once it cannot be beaten.
            float m = fminf(nx, fminf(ny, nz));
            if (blockedAt <= m) return 0;
        }
        if (i == ti && j == tj && k == tk) break;
        float m = fminf(nx, fminf(ny, nz));
        if (m > L) break;
        if (m == nx) { i += si; nx += dx; } else if (m == ny) { j += sj; ny += dy; } else { k += sk; nz += dz; }
    }
    return blocker < 0;
}

// MARK: Ride eyes (TurretCamera: 9 m behind the cart, 3.2 m up, on the 50 m ring; scene z is -stadium z)

static vec eyes[360];
static vec views[64];
static int nviews;
static float eye_distance(vec p) {
    float best = 1e30f;
    for (int i = 0; i < 360; i++) { float d = len(sub(p, eyes[i])); if (d < best) best = d; }
    return best;
}
static float eye_farthest(vec p) {
    float worst = 0;
    for (int i = 0; i < 360; i++) { float d = len(sub(p, eyes[i])); if (d > worst) worst = d; }
    return worst;
}

// MARK: Seams

typedef struct { int count, coincident, layers, duplicates; } seam_ctx;
// Findings grouped by slot pair and by class (coincident under 2 mm, or a layer 2-20 mm apart).
typedef struct { int s0, s1, coincident, n; float area, minSep, minRatio; vec at; } group;
static group groups[512];
static int ngroups;

static void note(int a, int b, float sep, float area, float ratio) {
    int s0 = T[a].slot, s1 = T[b].slot;
    if (s0 > s1) { int t = s0; s0 = s1; s1 = t; }
    int co = sep < 0.0005f, k = 0;
    while (k < ngroups && !(groups[k].s0 == s0 && groups[k].s1 == s1 && groups[k].coincident == co)) k++;
    if (k == ngroups) {
        if (ngroups == 512) return;
        group g = {s0, s1, co, 0, 0, 1, 1, mk(0, 0, 0)};
        groups[ngroups++] = g;
    }
    group *g = &groups[k];
    g->n++;
    g->area += area;
    if (sep < g->minSep || g->n == 1) { g->minSep = sep; g->at = mul(add(add(T[a].a, T[a].b), T[a].c), 1.0f / 3); }
    if (ratio < g->minRatio) g->minRatio = ratio;
}

static int debugA = -1, debugB = -1, debugCount;
static void seam_pair(int a, int b, void *vctx) {
    seam_ctx *ctx = (seam_ctx *)vctx;
    tri *A = &T[a], *B = &T[b];
    float c = dot(A->n, B->n);
    if (fabsf(c) < 0.99985f) return;   // within one degree
    float d0 = dot(A->n, sub(B->a, A->a)), d1 = dot(A->n, sub(B->b, A->a)), d2 = dot(A->n, sub(B->c, A->a));
    float sep = fmaxf(fabsf(d0), fmaxf(fabsf(d1), fabsf(d2)));
    if (sep > 0.02f) return;
    // Same slot facing the same way draws the same colour either way: no visible fight.
    if (A->slot == B->slot && c > 0 && sep < 0.002f) return;
    // The two faces of one double-sided quad share their corners exactly, so both rasterise to the same depths; they
    // are counted apart from overlaps between different geometry.
    vec av[3] = {A->a, A->b, A->c}, bv[3] = {B->a, B->b, B->c};
    int same = 0;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) if (len(sub(av[i], bv[j])) < 1e-4f) { same++; break; }
    if (same == 3) { ((seam_ctx *)vctx)->duplicates++; return; }
    vec u = unit(sub(A->b, A->a)), v = cross(A->n, u);
    float inside[4][2];
    float area = overlap_area(A, B, u, v, inside);
    if (area < 1e-4f) return;
    // Exposed: some point of the overlap seen, just off the shared plane, from a ride eye, home plate or the press box.
    vec pts[4];
    for (int q = 0; q < 4; q++) pts[q] = add(A->a, add(mul(u, inside[q][0]), mul(v, inside[q][1])));
    int seen = 0;
    for (int q = 0; q < 4 && !seen; q++)
        for (int s = -1; s <= 1 && !seen; s += 2) {
            vec n = mul(A->n, (float)s), p = add(pts[q], mul(n, sep + 0.002f));
            for (int e = 0; e < nviews && !seen; e++)
                if (dot(sub(views[e], p), n) > 0 && clear_to(p, views[e], a, b)) {
                    seen = 1;
                    int s0 = A->slot < B->slot ? A->slot : B->slot, s1 = A->slot < B->slot ? B->slot : A->slot;
                    if (s0 == debugA && s1 == debugB && debugCount++ < 6)
                    {
                        printf("    debug %s/%s: point stadium (%.3f, %.3f, %.3f) side %d seen from view %d at stadium (%.1f, %.1f, %.1f)\n",
                               fc_slot_name(A->slot), fc_slot_name(B->slot), p.x, p.y, -p.z, s, e, views[e].x, views[e].y, -views[e].z);
                        printf("      A n (%.3f %.3f %.3f): (%.3f %.3f %.3f) (%.3f %.3f %.3f) (%.3f %.3f %.3f)\n", A->n.x, A->n.y, -A->n.z,
                               A->a.x, A->a.y, -A->a.z, A->b.x, A->b.y, -A->b.z, A->c.x, A->c.y, -A->c.z);
                        printf("      B n (%.3f %.3f %.3f): (%.3f %.3f %.3f) (%.3f %.3f %.3f) (%.3f %.3f %.3f)\n", B->n.x, B->n.y, -B->n.z,
                               B->a.x, B->a.y, -B->a.z, B->b.x, B->b.y, -B->b.z, B->c.x, B->c.y, -B->c.z);
                    }
                }
        }
    if (!seen) return;
    ctx->count++;
    float dist = eye_farthest(pts[0]);
    float ratio = sep / dist;
    if (sep < 0.0005f) ctx->coincident++; else ctx->layers++;
    note(a, b, sep, area, ratio);
}

static int cmp_group(const void *x, const void *y) {
    const group *p = (const group *)x, *q = (const group *)y;
    if (p->coincident != q->coincident) return q->coincident - p->coincident;
    return p->area < q->area ? 1 : p->area > q->area ? -1 : 0;
}

static void seams(void) {
    seam_ctx ctx = {0};
    each_pair(0.021f, seam_pair, &ctx);
    qsort(groups, (size_t)ngroups, sizeof(group), cmp_group);
    printf("seams: %d visible coplanar overlaps (%d coincident under 0.5 mm, %d layers 0.5-20 mm); %d double-sided pairs share their corners\n",
           ctx.count, ctx.coincident, ctx.layers, ctx.duplicates);
    for (int k = 0; k < ngroups; k++)
        printf("  %-10s %-14s %-14s %5d pairs %9.3f m2  separation %.4f m (%.1e of the farthest ride eye)  near stadium (%.1f, %.1f, %.1f)\n",
               groups[k].coincident ? "coincident" : "layer", fc_slot_name(groups[k].s0), fc_slot_name(groups[k].s1), groups[k].n, groups[k].area,
               groups[k].minSep, groups[k].minRatio, groups[k].at.x, groups[k].at.y, -groups[k].at.z);
}

// MARK: Support

int cmpk(const void *x, const void *y);
static int *parent;
static int find(int x) { while (parent[x] != x) { parent[x] = parent[parent[x]]; x = parent[x]; } return x; }
static void unite(int a, int b) { a = find(a); b = find(b); if (a != b) parent[a] = b; }

static float seg_seg(vec p1, vec q1, vec p2, vec q2) {
    vec d1 = sub(q1, p1), d2 = sub(q2, p2), r = sub(p1, p2);
    float a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r), s, t;
    if (a <= 1e-12f && e <= 1e-12f) return len(r);
    if (a <= 1e-12f) { s = 0; t = fminf(fmaxf(f / e, 0), 1); }
    else {
        float c = dot(d1, r);
        if (e <= 1e-12f) { t = 0; s = fminf(fmaxf(-c / a, 0), 1); }
        else {
            float b = dot(d1, d2), den = a * e - b * b;
            s = den != 0 ? fminf(fmaxf((b * f - c * e) / den, 0), 1) : 0;
            t = (b * s + f) / e;
            if (t < 0) { t = 0; s = fminf(fmaxf(-c / a, 0), 1); }
            else if (t > 1) { t = 1; s = fminf(fmaxf((b - c) / a, 0), 1); }
        }
    }
    return len(sub(add(p1, mul(d1, s)), add(p2, mul(d2, t))));
}

static float point_tri(vec p, const tri *t) {
    float d = dot(sub(p, t->a), t->n);
    vec q = sub(p, mul(t->n, d));
    vec e0 = sub(t->b, t->a), e1 = sub(t->c, t->a), w = sub(q, t->a);
    float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(w, e0), d21 = dot(w, e1);
    float den = d00 * d11 - d01 * d01;
    if (fabsf(den) > 1e-14f) {
        float bv = (d11 * d20 - d01 * d21) / den, cv = (d00 * d21 - d01 * d20) / den;
        if (bv >= 0 && cv >= 0 && bv + cv <= 1) return fabsf(d);
    }
    float m = seg_seg(p, p, t->a, t->b);
    m = fminf(m, seg_seg(p, p, t->b, t->c));
    return fminf(m, seg_seg(p, p, t->c, t->a));
}

/// Whether two triangles cross or come within tol of each other.
static int touch(const tri *A, const tri *B, float tol) {
    vec a[3] = {A->a, A->b, A->c}, b[3] = {B->a, B->b, B->c};
    for (int i = 0; i < 3; i++) if (point_tri(a[i], B) <= tol || point_tri(b[i], A) <= tol) return 1;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            if (seg_seg(a[i], a[(i + 1) % 3], b[j], b[(j + 1) % 3]) <= tol) return 1;
    // An edge of one passing through the other's interior.
    for (int pass = 0; pass < 2; pass++) {
        const tri *P = pass ? B : A, *Q = pass ? A : B;
        vec p[3] = {P->a, P->b, P->c};
        for (int i = 0; i < 3; i++) {
            vec o = p[i], d = sub(p[(i + 1) % 3], p[i]);
            float l = len(d), h;
            if (l < 1e-9f) continue;
            if (ray_tri(o, mul(d, 1 / l), Q, &h) && h <= l) return 1;
        }
    }
    return 0;
}

static void support_pair(int a, int b, void *ctx) {
    (void)ctx;
    if (find(a) == find(b)) return;
    if (touch(&T[a], &T[b], 0.005f)) unite(a, b);
}

static int carries(int slot) {
    return slot == FC_SLOT_STEEL || slot == FC_SLOT_ROOF || slot == FC_SLOT_ROOF_UNDER || slot == FC_SLOT_FASCIA;
}

static void support(void) {
    parent = (int *)malloc(sizeof(int) * (size_t)NT);
    for (int i = 0; i < NT; i++) parent[i] = i;
    // Shared corners first (cheap), then contact.
    typedef struct { long long key; int t; } corner;
    corner *cs = (corner *)malloc(sizeof(corner) * (size_t)NT * 3);
    int nc = 0;
    for (int t = 0; t < NT; t++) {
        vec p[3] = {T[t].a, T[t].b, T[t].c};
        for (int i = 0; i < 3; i++) {
            long long x = llroundf(p[i].x * 2000), y = llroundf(p[i].y * 2000), z = llroundf(p[i].z * 2000);
            cs[nc].key = (x * 73856093LL) ^ (y * 19349663LL) ^ (z * 83492791LL);
            cs[nc].t = t;
            nc++;
        }
    }
    qsort(cs, (size_t)nc, sizeof(corner), cmpk);
    for (int i = 1; i < nc; i++) if (cs[i].key == cs[i - 1].key) unite(cs[i].t, cs[i - 1].t);
    free(cs);
    each_pair(0.006f, support_pair, NULL);
    // Grounded assemblies reach y = 0 (scene and stadium share y).
    char *grounded = (char *)calloc((size_t)NT, 1);
    for (int t = 0; t < NT; t++) if (T[t].lo.y <= 0.05f) grounded[find(t)] = 1;
    int roots = 0, carrying = 0, floating = 0;
    char *seen = (char *)calloc((size_t)NT, 1);
    for (int t = 0; t < NT; t++) {
        int r = find(t);
        if (!seen[r]) { seen[r] = 1; roots++; }
    }
    memset(seen, 0, (size_t)NT);
    for (int t = 0; t < NT; t++) {
        if (!carries(T[t].slot)) continue;
        int r = find(t);
        if (seen[r]) continue;
        seen[r] = 1;
        carrying++;
        if (!grounded[r]) {
            floating++;
            vec lo = T[t].lo, hi = T[t].hi;
            int n = 0, slots[FC_SLOT_COUNT] = {0};
            for (int u = 0; u < NT; u++)
                if (find(u) == r) {
                    n++; slots[T[u].slot]++;
                    lo = mk(fminf(lo.x, T[u].lo.x), fminf(lo.y, T[u].lo.y), fminf(lo.z, T[u].lo.z));
                    hi = mk(fmaxf(hi.x, T[u].hi.x), fmaxf(hi.y, T[u].hi.y), fmaxf(hi.z, T[u].hi.z));
                }
            if (floating <= 40) {
                printf("  floating: %d triangles (", n);
                for (int s = 0; s < FC_SLOT_COUNT; s++) if (slots[s]) printf(" %s %d", fc_slot_name(s), slots[s]);
                printf(" ) stadium x %.1f..%.1f y %.1f..%.1f z %.1f..%.1f\n", lo.x, hi.x, lo.y, hi.y, -hi.z, -lo.z);
            }
        }
    }
    printf("support: %d assemblies; %d carry roof, steel, fascia or canopy faces; %d of those do not reach the ground\n", roots, carrying, floating);
    free(seen);
    free(grounded);
}

int cmpk(const void *x, const void *y) {
    long long a = *(const long long *)x, b = *(const long long *)y;
    return a < b ? -1 : a > b;
}

// MARK: Canopy gaps

static int *cpar;
static int cfind(int x) { while (cpar[x] != x) { cpar[x] = cpar[cpar[x]]; x = cpar[x]; } return x; }

static float tri_distance(const tri *A, const tri *B) {
    vec a[3] = {A->a, A->b, A->c}, b[3] = {B->a, B->b, B->c};
    float d = 1e30f;
    for (int i = 0; i < 3; i++) { d = fminf(d, point_tri(a[i], B)); d = fminf(d, point_tri(b[i], A)); }
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) d = fminf(d, seg_seg(a[i], a[(i + 1) % 3], b[j], b[(j + 1) % 3]));
    return d;
}

static void gaps(fc_params *p) {
    // Canopies: roof faces outside the shell. Each canopy is the set of such faces joined by shared corners; the main
    // roof is every roof, underside or fascia face over the bowl.
    double cx = fc_params_get(p, "field.cx", 0), cz = fc_params_get(p, "field.cz", 45);
    double rowR = fc_params_get(p, "row2.radius", 78), A = fc_params_get(p, "A", 1.832);
    double wallR = rowR + 0.4 + fc_params_get(p, "shell.walk", 1.5) * A, outer = wallR + fc_params_get(p, "shell.thickness", 0.6) + 2;
    int *idx = (int *)malloc(sizeof(int) * (size_t)NT), *mainRoof = (int *)malloc(sizeof(int) * (size_t)NT);
    int nc = 0, nm = 0;
    for (int t = 0; t < NT; t++) {
        int s = T[t].slot;
        if (s != FC_SLOT_ROOF && s != FC_SLOT_ROOF_UNDER && s != FC_SLOT_FASCIA) continue;
        vec c = mul(add(add(T[t].a, T[t].b), T[t].c), 1.0f / 3);
        double r = hypot(c.x - cx, -c.z - cz);
        if (r > outer && s != FC_SLOT_FASCIA) idx[nc++] = t;
        else if (r <= outer) mainRoof[nm++] = t;
    }
    cpar = (int *)malloc(sizeof(int) * (size_t)nc);
    for (int i = 0; i < nc; i++) cpar[i] = i;
    for (int i = 0; i < nc; i++)
        for (int j = i + 1; j < nc; j++) {
            tri *P = &T[idx[i]], *Q = &T[idx[j]];
            if (P->lo.x > Q->hi.x + 0.01f || Q->lo.x > P->hi.x + 0.01f || P->lo.y > Q->hi.y + 0.01f || Q->lo.y > P->hi.y + 0.01f ||
                P->lo.z > Q->hi.z + 0.01f || Q->lo.z > P->hi.z + 0.01f) continue;
            if (cfind(i) != cfind(j) && tri_distance(P, Q) < 0.002f) cpar[cfind(i)] = cfind(j);
        }
    int roots[64], nr = 0;
    for (int i = 0; i < nc; i++) {
        int r = cfind(i), k = 0;
        while (k < nr && roots[k] != r) k++;
        if (k == nr && nr < 64) roots[nr++] = r;
    }
    printf("gaps: %d canopies, %d faces of main roof\n", nr, nm);
    for (int k = 0; k < nr; k++) {
        float lo = 1e30f, hi = -1e30f, ylo = 1e30f, yhi = -1e30f, toCanopy = 1e30f, toRoof = 1e30f;
        for (int i = 0; i < nc; i++) {
            if (cfind(i) != roots[k]) continue;
            tri *P = &T[idx[i]];
            vec c = mul(add(add(P->a, P->b), P->c), 1.0f / 3);
            float b = (float)(atan2(c.x - cx, -c.z - cz) * 180 / M_PI);
            lo = fminf(lo, b); hi = fmaxf(hi, b); ylo = fminf(ylo, P->lo.y); yhi = fmaxf(yhi, P->hi.y);
            for (int j = 0; j < nc; j++) {
                if (cfind(j) == roots[k]) continue;
                tri *Q = &T[idx[j]];
                if (P->lo.x > Q->hi.x + 15 || Q->lo.x > P->hi.x + 15 || P->lo.z > Q->hi.z + 15 || Q->lo.z > P->hi.z + 15) continue;
                toCanopy = fminf(toCanopy, tri_distance(P, Q));
            }
            for (int j = 0; j < nm; j++) {
                tri *Q = &T[mainRoof[j]];
                if (P->lo.x > Q->hi.x + 15 || Q->lo.x > P->hi.x + 15 || P->lo.z > Q->hi.z + 15 || Q->lo.z > P->hi.z + 15) continue;
                toRoof = fminf(toRoof, tri_distance(P, Q));
            }
        }
        printf("  canopy %6.1f to %6.1f degrees, %.2f to %.2f m up: ", lo, hi, ylo, yhi);
        if (toCanopy < 1e29f) printf("%.2f m from the next canopy, ", toCanopy); else printf("no canopy within 15 m, ");
        if (toRoof < 1e29f) printf("%.2f m from the main roof\n", toRoof); else printf("main roof more than 15 m away\n");
    }
    free(idx); free(mainRoof); free(cpar);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: venue_check PARAMS_FILE [seams|support|gaps|all]\n"); return 2; }
    fc_params *p = fc_params_create();
    FILE *f = fopen(argv[1], "r");
    if (!f) { perror(argv[1]); return 2; }
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char key[160]; double v;
        if (sscanf(line, "param %159s %lf", key, &v) == 2) fc_params_set(p, key, v);
    }
    fclose(f);
    const char *what = argc > 2 ? argv[2] : "all";
    if (argc > 4) {
        for (int s = 0; s < FC_SLOT_COUNT; s++) {
            if (!strcmp(fc_slot_name(s), argv[3])) debugA = s;
            if (!strcmp(fc_slot_name(s), argv[4])) debugB = s;
        }
        if (debugA > debugB) { int t = debugA; debugA = debugB; debugB = t; }
    }
    for (int i = 0; i < 360; i++) {
        double t = 0.5 - i / 360.0, a = t * 2 * M_PI, cz = fc_params_get(p, "field.cz", 45), r = fc_params_get(p, "route.radius", 50);
        double x = r * sin(a), z = cz + r * cos(a);
        // 9 m behind the cart along the line from the board, near enough for the eye's distance.
        double bx = fc_params_get(p, "board.x", 43), bz = fc_params_get(p, "board.z", 119.5);
        double dx = bx - x, dz = bz - z, l = hypot(dx, dz);
        eyes[i] = mk((float)(x - dx / l * 9), 3.2f, (float)-(z - dz / l * 9));
    }
    for (int i = 0; i < 360; i += 15) views[nviews++] = eyes[i];
    views[nviews++] = mk(0, 1.7f, 0);
    views[nviews++] = mk(0, 14, 30);
    fc_mesh *m = fc_mesh_create();
    fc_build_venue(m, p);
    load(m);
    build_grid();
    stamp = (int *)calloc((size_t)NT, sizeof(int));
    printf("venue: %d triangles\n", NT);
    if (!strcmp(what, "rays") && argc > 3) {
        FILE *rf = fopen(argv[3], "r");
        if (!rf) { perror(argv[3]); return 2; }
        char label[128];
        float a[6];
        while (fscanf(rf, "%127s %f %f %f %f %f %f", label, &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]) == 7) {
            if (clear_to(mk(a[0], a[1], -a[2]), mk(a[3], a[4], -a[5]), -1, -1)) printf("%s clear\n", label);
            else printf("%s blocked %s %.3f\n", label, fc_slot_name(T[blocker].slot), blockedAt);
        }
        fclose(rf);
        return 0;
    }
    if (!strcmp(what, "seams") || !strcmp(what, "all")) seams();
    if (!strcmp(what, "support") || !strcmp(what, "all")) support();
    if (!strcmp(what, "gaps") || !strcmp(what, "all")) gaps(p);
    fc_mesh_destroy(m);
    fc_params_destroy(p);
    (void)eye_distance;
    return 0;
}
