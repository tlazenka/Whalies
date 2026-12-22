// Review renderer for the FieldConstruction meshes (Revision 2 authoring evidence, not shipped).
//
// Reads a scene file of directives, builds the same meshes the app builds, adds clearly marked stand-ins for
// people and occupants, and rasterizes one image with sun shadows, sky light, glass and distance haze.
//
//   render scene.txt
//
// Directives (scene coordinates: stadium x, y and negated z; car poses use stadium x, z and turns):
//   size W H | ss N | out path.ppm | grey 0|1 | silhouette 0|1
//   camera persp ex ey ez tx ty tz fovY | camera ortho cx cy cz dx dy dz ux uy uz halfHeight
//   sun dx dy dz | shadow cx cz half | fog metres | sky r g b r g b
//   param key value | color slot r g b | uncolor slot (colours apply to what is built after them)
//   build venue | seat x floor z heading contact kind | build seating
//   car x z heading lift0 lift1 lift2 lift3 turret opacity paint(0|1)
//   board | board_surface r g b
//   prop kind x y z yaw pitch scale | wheel_test | figure seated|standing x floor z heading look
//   marker x y z r r g b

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
static vec vadd(vec a, vec b) { return mk(a.x + b.x, a.y + b.y, a.z + b.z); }
static vec vsub(vec a, vec b) { return mk(a.x - b.x, a.y - b.y, a.z - b.z); }
static vec vmul(vec a, float s) { return mk(a.x * s, a.y * s, a.z * s); }
static float vdot(vec a, vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static vec vcross(vec a, vec b) { return mk(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static vec vnorm(vec a) { float l = sqrtf(vdot(a, a)); return l > 1e-12f ? vmul(a, 1 / l) : mk(0, 1, 0); }

// MARK: Triangles

typedef struct {
    vec p[3], n[3];
    float rgb[3];
    float alpha;
    int finish;
    int tag;   // 0 world, 1 board surface, 2 stand-in, 3 car
} triangle;

static int currentTag;

static triangle *tris;
static size_t ntris, captris;

static void push(triangle t) {
    if (ntris == captris) {
        captris = captris ? captris * 2 : 1 << 16;
        tris = (triangle *)realloc(tris, captris * sizeof(triangle));
        if (!tris) { fprintf(stderr, "out of memory\n"); exit(1); }
    }
    if (!t.tag) t.tag = currentTag;
    tris[ntris++] = t;
}

typedef struct { float m[3][3]; vec t; } xform;

static xform xidentity(void) { xform x = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}}; return x; }
static vec xpoint(xform x, vec p) {
    return mk(x.m[0][0] * p.x + x.m[0][1] * p.y + x.m[0][2] * p.z + x.t.x, x.m[1][0] * p.x + x.m[1][1] * p.y + x.m[1][2] * p.z + x.t.y,
              x.m[2][0] * p.x + x.m[2][1] * p.y + x.m[2][2] * p.z + x.t.z);
}
static vec xdir(xform x, vec p) {
    return mk(x.m[0][0] * p.x + x.m[0][1] * p.y + x.m[0][2] * p.z, x.m[1][0] * p.x + x.m[1][1] * p.y + x.m[1][2] * p.z,
              x.m[2][0] * p.x + x.m[2][1] * p.y + x.m[2][2] * p.z);
}
static xform xmul(xform a, xform b) {
    xform r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
    r.t = xpoint(a, b.t);
    return r;
}
/// Rotation about a unit axis, right-handed.
static xform xrot(vec k, float a) {
    k = vnorm(k);
    float c = cosf(a), s = sinf(a), t = 1 - c;
    xform x = xidentity();
    x.m[0][0] = t * k.x * k.x + c; x.m[0][1] = t * k.x * k.y - s * k.z; x.m[0][2] = t * k.x * k.z + s * k.y;
    x.m[1][0] = t * k.x * k.y + s * k.z; x.m[1][1] = t * k.y * k.y + c; x.m[1][2] = t * k.y * k.z - s * k.x;
    x.m[2][0] = t * k.x * k.z - s * k.y; x.m[2][1] = t * k.y * k.z + s * k.x; x.m[2][2] = t * k.z * k.z + c;
    return x;
}
static xform xtrans(vec t) { xform x = xidentity(); x.t = t; return x; }
static xform xscale(float s) { xform x = xidentity(); for (int i = 0; i < 3; i++) x.m[i][i] = s; return x; }

static fc_params *params;
static double P_get(const char *key, double fallback) { return fc_params_get(params, key, fallback); }

static float overrides[FC_SLOT_COUNT][3];
static int overridden[FC_SLOT_COUNT];
/// Slots left out of the picture, to inspect a sign or a car with a paint layer disabled (I04).
static int hidden[FC_SLOT_COUNT];
static int grey, silhouette, flat;
/// Ellipsoid tessellation for the primitives that follow (`detail rings segs`): distant crowds render faster.
static int ellipsoidRings = 14, ellipsoidSegs = 24;

static void slot_color(int slot, float rgb[3]) {
    if (overridden[slot]) { rgb[0] = overrides[slot][0]; rgb[1] = overrides[slot][1]; rgb[2] = overrides[slot][2]; }
    else fc_slot_default_color(slot, rgb);
}

static void add_mesh(const fc_mesh *mesh, xform x, float opacity) {
    for (int s = 0; s < FC_SLOT_COUNT; s++) {
        uint32_t ni = fc_mesh_index_count(mesh, s);
        if (!ni || hidden[s]) continue;
        const float *p = fc_mesh_positions(mesh, s), *n = fc_mesh_normals(mesh, s);
        const uint32_t *idx = fc_mesh_indices(mesh, s);
        triangle t; memset(&t, 0, sizeof t);
        slot_color(s, t.rgb);
        t.finish = (int)fc_slot_finish(s);
        t.alpha = (t.finish == FC_FINISH_GLASS ? 0.5f : 1.0f) * opacity;
        for (uint32_t i = 0; i + 2 < ni; i += 3) {
            for (int k = 0; k < 3; k++) {
                uint32_t v = idx[i + k];
                t.p[k] = xpoint(x, mk(p[3 * v], p[3 * v + 1], p[3 * v + 2]));
                t.n[k] = vnorm(xdir(x, mk(n[3 * v], n[3 * v + 1], n[3 * v + 2])));
            }
            push(t);
        }
    }
}

// MARK: Stand-ins (review only): occupants, people, the delivery mount and a test card

static fc_mesh *scratch;

static void stand_in_ellipsoid(vec c, vec r, const float rgb[3], float alpha) {
    // A coarse ellipsoid directly in world space, tagged as a stand-in.
    int savedTag = currentTag;
    currentTag = 2;
    int rings = 10, segs = 16;
    for (int i = 0; i < rings; i++) {
        float t0 = (float)M_PI * i / rings - (float)M_PI / 2, t1 = (float)M_PI * (i + 1) / rings - (float)M_PI / 2;
        for (int j = 0; j < segs; j++) {
            float p0 = 2 * (float)M_PI * j / segs, p1 = 2 * (float)M_PI * (j + 1) / segs;
            float th[4] = {t0, t0, t1, t1}, ph[4] = {p0, p1, p1, p0};
            vec q[4], nn[4];
            for (int k = 0; k < 4; k++) {
                vec u = mk(cosf(th[k]) * cosf(ph[k]), sinf(th[k]), cosf(th[k]) * sinf(ph[k]));
                q[k] = mk(c.x + u.x * r.x, c.y + u.y * r.y, c.z + u.z * r.z);
                nn[k] = vnorm(mk(u.x / r.x, u.y / r.y, u.z / r.z));
            }
            int order[2][3] = {{0, 1, 2}, {0, 2, 3}};
            for (int h = 0; h < 2; h++) {
                triangle t; memset(&t, 0, sizeof t);
                for (int k = 0; k < 3; k++) { t.p[k] = q[order[h][k]]; t.n[k] = nn[order[h][k]]; }
                memcpy(t.rgb, rgb, sizeof(t.rgb));
                t.alpha = alpha; t.finish = FC_FINISH_SATIN;
                push(t);
            }
        }
    }
    currentTag = savedTag;
}

static vec heading_dir(float turns) { float a = turns * 2 * (float)M_PI; return mk(sinf(a), 0, -cosf(a)); }

/// A seated person stand-in on a row floor: proportions of the Revision 1 adult and child studies.
static void stand_in_person(vec seat, float heading, int look, int standing, float contact) {
    static const float shirts[6][3] = {{0.78f, 0.36f, 0.30f}, {0.30f, 0.46f, 0.70f}, {0.90f, 0.82f, 0.55f},
                                       {0.36f, 0.56f, 0.40f}, {0.60f, 0.42f, 0.66f}, {0.92f, 0.92f, 0.90f}};
    float skin[3] = {0.82f, 0.62f, 0.48f}, legs[3] = {0.22f, 0.24f, 0.30f};
    const float *shirt = shirts[((look % 6) + 6) % 6];
    vec f = heading_dir(heading), r = vnorm(vcross(f, mk(0, 1, 0)));
    float k = look >= 100 ? 0.75f : 1.0f;  // children are smaller
    if (standing) {
        vec base = seat;
        stand_in_ellipsoid(vadd(base, mk(0, 1.62f * k, 0)), mk(0.17f * k, 0.2f * k, 0.17f * k), skin, 1);
        stand_in_ellipsoid(vadd(base, mk(0, 1.12f * k, 0)), mk(0.26f * k, 0.34f * k, 0.18f * k), shirt, 1);
        for (int s = -1; s <= 1; s += 2) {
            stand_in_ellipsoid(vadd(base, vadd(vmul(r, 0.12f * k * s), mk(0, 0.45f * k, 0))), mk(0.09f * k, 0.45f * k, 0.09f * k), legs, 1);
            stand_in_ellipsoid(vadd(base, vadd(vmul(r, 0.32f * k * s), mk(0, 1.1f * k, 0))), mk(0.07f * k, 0.32f * k, 0.07f * k), shirt, 1);
        }
        return;
    }
    // Head centre 1.4 m above the floor, torso 0.8 m: the logical targets of Revision 1.
    // Seated on the fitted contact; the lower legs reach the floor or the booster's step.
    float c = contact > 0 ? contact : 0.45f, torso = (1.4f - 0.21f * k + c) / 2;
    stand_in_ellipsoid(vadd(seat, mk(0, 1.4f, 0)), mk(0.19f * k, 0.21f * k, 0.19f * k), skin, 1);
    stand_in_ellipsoid(vadd(seat, mk(0, torso, 0)), mk(0.24f * k, (1.4f - 0.21f * k - c) / 2 * 0.95f, 0.17f * k), shirt, 1);
    float foot = c > 0.56f ? c - 0.46f : 0;
    vec knee = vadd(vadd(seat, vmul(f, 0.40f * k)), mk(0, c + 0.04f, 0));
    for (int s = -1; s <= 1; s += 2) {
        vec side = vmul(r, 0.11f * s * k);
        stand_in_ellipsoid(vadd(vadd(vadd(seat, mk(0, c + 0.07f, 0)), vmul(f, 0.2f * k)), side), mk(0.09f * k, 0.075f * k, 0.22f * k), legs, 1);
        float low = (c + 0.04f - foot) / 2;
        stand_in_ellipsoid(vadd(vadd(knee, mk(0, -low, 0.0f)), side), mk(0.07f * k, low, 0.07f * k), legs, 1);
        stand_in_ellipsoid(vadd(vadd(seat, mk(0, torso, 0)), vadd(vmul(r, 0.3f * s * k), vmul(f, 0.05f))), mk(0.07f * k, 0.26f * k, 0.08f * k), shirt, 1);
    }
}

// MARK: Primitives (Revision 3): oriented ellipsoids and boxes, flat polygons and strips in world space

static void prim_triangle(vec a, vec b, vec c, vec na, vec nb, vec nc, const float rgb[3], float alpha, int finish) {
    triangle t; memset(&t, 0, sizeof t);
    t.p[0] = a; t.p[1] = b; t.p[2] = c; t.n[0] = na; t.n[1] = nb; t.n[2] = nc;
    memcpy(t.rgb, rgb, sizeof(t.rgb));
    t.alpha = alpha; t.finish = finish;
    push(t);
}

/// An ellipsoid with semi-axes r along the frame ax, ay, az (the library's fc_part convention).
static void prim_ellipsoid(vec c, vec ax, vec ay, vec az, vec r, const float rgb[3], float alpha, int finish, int rings, int segs) {
    for (int i = 0; i < rings; i++) {
        float t0 = (float)M_PI * i / rings - (float)M_PI / 2, t1 = (float)M_PI * (i + 1) / rings - (float)M_PI / 2;
        for (int j = 0; j < segs; j++) {
            float p0 = 2 * (float)M_PI * j / segs, p1 = 2 * (float)M_PI * (j + 1) / segs;
            float th[4] = {t0, t0, t1, t1}, ph[4] = {p0, p1, p1, p0};
            vec q[4], nn[4];
            for (int k = 0; k < 4; k++) {
                vec u = mk(cosf(th[k]) * cosf(ph[k]), sinf(th[k]), cosf(th[k]) * sinf(ph[k]));
                // local x along ax, local y along ay, local z along az; u.y is the pole axis on ay
                vec lp = mk(u.x * r.x, u.y * r.y, u.z * r.z);
                vec ln = mk(u.x / r.x, u.y / r.y, u.z / r.z);
                q[k] = vadd(c, vadd(vmul(ax, lp.x), vadd(vmul(ay, lp.y), vmul(az, lp.z))));
                nn[k] = vnorm(vadd(vmul(ax, ln.x), vadd(vmul(ay, ln.y), vmul(az, ln.z))));
            }
            prim_triangle(q[0], q[1], q[2], nn[0], nn[1], nn[2], rgb, alpha, finish);
            prim_triangle(q[0], q[2], q[3], nn[0], nn[2], nn[3], rgb, alpha, finish);
        }
    }
}

static void prim_box(vec c, vec ax, vec ay, vec az, vec r, const float rgb[3], float alpha, int finish) {
    vec axes[3] = {ax, ay, az};
    float rr[3] = {r.x, r.y, r.z};
    for (int f = 0; f < 3; f++) {
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            vec n = vmul(axes[f], (float)sgn);
            vec u = axes[(f + 1) % 3], v = axes[(f + 2) % 3];
            float ru = rr[(f + 1) % 3], rv = rr[(f + 2) % 3];
            vec o = vadd(c, vmul(n, rr[f]));
            vec q[4] = {vadd(o, vadd(vmul(u, -ru), vmul(v, -rv))), vadd(o, vadd(vmul(u, ru), vmul(v, -rv))),
                        vadd(o, vadd(vmul(u, ru), vmul(v, rv))), vadd(o, vadd(vmul(u, -ru), vmul(v, rv)))};
            prim_triangle(q[0], q[1], q[2], n, n, n, rgb, alpha, finish);
            prim_triangle(q[0], q[2], q[3], n, n, n, rgb, alpha, finish);
        }
    }
}

// MARK: Camera, lighting and rasterization

typedef struct {
    int ortho;
    vec eye, fwd, right, up;
    float tanHalf, halfHeight, aspect;
} camera;

static camera cam;
static int W = 780, H = 1688, SS = 2;
static vec sun = {0.45f, 0.75f, -0.5f};
static float shadowCX = 0, shadowCZ = -45, shadowHalf = 160;
static float fogDistance = 900;
static float zenith[3] = {0.42f, 0.62f, 0.86f}, horizon[3] = {0.80f, 0.86f, 0.90f};

static float lin(float c) { return powf(c, 2.2f); }
static float srgb(float c) { c = c < 0 ? 0 : c; c = c * 1.08f / (1 + 0.08f * c); return powf(c > 1 ? 1 : c, 1 / 2.2f); }

#define SHADOW 4096
static float *shadow;
static vec sx, sy, sz;  // shadow basis: sz toward the sun

static void shadow_project(vec p, float *u, float *v, float *d) {
    vec q = vsub(p, mk(shadowCX, 0, shadowCZ));
    *u = (vdot(q, sx) / shadowHalf * 0.5f + 0.5f) * SHADOW;
    *v = (vdot(q, sy) / shadowHalf * 0.5f + 0.5f) * SHADOW;
    *d = vdot(q, sz);
}

static void build_shadow(void) {
    shadow = (float *)malloc(sizeof(float) * SHADOW * SHADOW);
    for (int i = 0; i < SHADOW * SHADOW; i++) shadow[i] = -1e30f;
    sz = vnorm(sun);
    sx = vnorm(vcross(mk(0, 1, 0), sz));
    if (vdot(sx, sx) < 0.5f) sx = mk(1, 0, 0);
    sy = vcross(sz, sx);
    for (size_t i = 0; i < ntris; i++) {
        triangle *t = &tris[i];
        if (t->alpha < 0.75f || t->finish == FC_FINISH_EMISSIVE) continue;
        float u[3], v[3], d[3];
        for (int k = 0; k < 3; k++) shadow_project(t->p[k], &u[k], &v[k], &d[k]);
        int x0 = (int)floorf(fminf(u[0], fminf(u[1], u[2]))), x1 = (int)ceilf(fmaxf(u[0], fmaxf(u[1], u[2])));
        int y0 = (int)floorf(fminf(v[0], fminf(v[1], v[2]))), y1 = (int)ceilf(fmaxf(v[0], fmaxf(v[1], v[2])));
        if (x1 < 0 || y1 < 0 || x0 >= SHADOW || y0 >= SHADOW) continue;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= SHADOW) x1 = SHADOW - 1;
        if (y1 >= SHADOW) y1 = SHADOW - 1;
        float area = (u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0]);
        if (fabsf(area) < 1e-12f) continue;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                float px = x + 0.5f, py = y + 0.5f;
                float w0 = ((u[1] - px) * (v[2] - py) - (u[2] - px) * (v[1] - py)) / area;
                float w1 = ((u[2] - px) * (v[0] - py) - (u[0] - px) * (v[2] - py)) / area;
                float w2 = 1 - w0 - w1;
                if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;
                float dd = w0 * d[0] + w1 * d[1] + w2 * d[2];
                float *s = &shadow[y * SHADOW + x];
                if (dd > *s) *s = dd;
            }
    }
}

static float lit_fraction(vec p, vec n) {
    float u, v, d;
    shadow_project(vadd(p, vmul(n, 0.05f)), &u, &v, &d);
    float bias = 0.06f + 0.0006f * shadowHalf;
    float sum = 0;
    int count = 0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            int x = (int)u + dx, y = (int)v + dy;
            if (x < 0 || y < 0 || x >= SHADOW || y >= SHADOW) { sum += 1; count++; continue; }
            sum += (shadow[y * SHADOW + x] > d + bias) ? 0 : 1;
            count++;
        }
    return sum / count;
}

static void sky_color(vec dir, float out[3]) {
    float t = dir.y < 0 ? 0 : sqrtf(dir.y > 1 ? 1 : dir.y);
    for (int k = 0; k < 3; k++) out[k] = lin(horizon[k]) * (1 - t) + lin(zenith[k]) * t;
}

static void shade(const triangle *t, vec p, vec n, vec view, float out[3]) {
    float base[3];
    for (int k = 0; k < 3; k++) base[k] = lin(t->rgb[k]);
    if (t->finish == FC_FINISH_EMISSIVE) { for (int k = 0; k < 3; k++) out[k] = base[k] * 1.1f; return; }
    if (vdot(n, view) > 0) n = vmul(n, -1);  // two-sided lighting for thin parts
    vec L = vnorm(sun);
    float ndl = vdot(n, L);
    float s = ndl > 0 ? lit_fraction(p, n) : 0;
    float sunI = 1.05f * (ndl > 0 ? ndl : 0) * s;
    float up = 0.5f + 0.5f * n.y;
    float amb[3];
    // Sky above, a broad warm bounce from the field below: shaded faces stay readable under the roof.
    float skyA[3] = {0.50f, 0.58f, 0.70f}, ground[3] = {0.42f, 0.44f, 0.36f};
    for (int k = 0; k < 3; k++) amb[k] = 0.55f * (ground[k] * (1 - up) + skyA[k] * up);
    vec h = vnorm(vsub(L, view));
    float spec = 0, shine = 8;
    switch (t->finish) {
        case FC_FINISH_SATIN: spec = 0.12f; shine = 18; break;
        case FC_FINISH_GLOSS: spec = 0.45f; shine = 60; break;
        case FC_FINISH_METAL: spec = 0.35f; shine = 30; break;
        case FC_FINISH_BRUSHED: spec = 0.25f; shine = 10; break;
        case FC_FINISH_GLASS: spec = 0.8f; shine = 90; break;
        default: spec = 0.02f; shine = 6; break;
    }
    float nh = vdot(n, h);
    float sp = nh > 0 ? spec * powf(nh, shine) * s * (ndl > 0 ? 1 : 0) : 0;
    for (int k = 0; k < 3; k++) out[k] = base[k] * (sunI * (k == 0 ? 1.0f : (k == 1 ? 0.97f : 0.9f)) + amb[k]) + sp * 2.0f;
    if (t->finish == FC_FINISH_GLASS) {
        // One broad sky reflection: the mirrored view direction picks up the sky gradient.
        vec r = vsub(view, vmul(n, 2 * vdot(view, n)));
        float sk[3];
        sky_color(r, sk);
        float fres = 0.25f + 0.6f * powf(1 - fabsf(vdot(n, view)), 3);
        for (int k = 0; k < 3; k++) out[k] = out[k] * (1 - fres) + sk[k] * fres * 1.1f;
    }
}

typedef struct { float x, y, z, w; } clip4;

static float *color, *depth;

static void project(vec p, clip4 *c) {
    vec q = vsub(p, cam.eye);
    float zf = vdot(q, cam.fwd), xr = vdot(q, cam.right), yu = vdot(q, cam.up);
    if (cam.ortho) {
        c->x = xr / (cam.halfHeight * cam.aspect); c->y = yu / cam.halfHeight; c->z = zf; c->w = 1;
    } else {
        c->x = xr / (cam.tanHalf * cam.aspect); c->y = yu / cam.tanHalf; c->z = zf; c->w = zf;
    }
}

static void raster(const triangle *t, int blend) {
    // Clip against the near plane in view depth, then rasterize the polygon as a fan.
    vec pw[6], nw[6];
    float zv[6];
    int n = 0;
    const float near = cam.ortho ? -1e6f : 0.05f;
    vec in_p[3] = {t->p[0], t->p[1], t->p[2]}, in_n[3] = {t->n[0], t->n[1], t->n[2]};
    float d[3];
    for (int k = 0; k < 3; k++) d[k] = vdot(vsub(in_p[k], cam.eye), cam.fwd);
    for (int k = 0; k < 3; k++) {
        int j = (k + 1) % 3;
        if (d[k] >= near) { pw[n] = in_p[k]; nw[n] = in_n[k]; zv[n] = d[k]; n++; }
        if ((d[k] >= near) != (d[j] >= near)) {
            float s = (near - d[k]) / (d[j] - d[k]);
            pw[n] = vadd(in_p[k], vmul(vsub(in_p[j], in_p[k]), s));
            nw[n] = vnorm(vadd(in_n[k], vmul(vsub(in_n[j], in_n[k]), s)));
            zv[n] = near;
            n++;
        }
    }
    if (n < 3) return;
    int RW = W * SS, RH = H * SS;
    float sxp[6], syp[6], invw[6];
    for (int k = 0; k < n; k++) {
        clip4 c;
        project(pw[k], &c);
        float iw = cam.ortho ? 1 : 1 / c.w;
        sxp[k] = (c.x * iw * 0.5f + 0.5f) * RW;
        syp[k] = (0.5f - c.y * iw * 0.5f) * RH;
        invw[k] = cam.ortho ? 1 : iw;
        (void)zv;
    }
    for (int f = 1; f + 1 < n; f++) {
        int a = 0, b = f, c = f + 1;
        float area = (sxp[b] - sxp[a]) * (syp[c] - syp[a]) - (sxp[c] - sxp[a]) * (syp[b] - syp[a]);
        if (fabsf(area) < 1e-9f) continue;
        int x0 = (int)floorf(fminf(sxp[a], fminf(sxp[b], sxp[c]))), x1 = (int)ceilf(fmaxf(sxp[a], fmaxf(sxp[b], sxp[c])));
        int y0 = (int)floorf(fminf(syp[a], fminf(syp[b], syp[c]))), y1 = (int)ceilf(fmaxf(syp[a], fmaxf(syp[b], syp[c])));
        if (x1 < 0 || y1 < 0 || x0 >= RW || y0 >= RH) continue;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= RW) x1 = RW - 1;
        if (y1 >= RH) y1 = RH - 1;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                float px = x + 0.5f, py = y + 0.5f;
                float w0 = ((sxp[b] - px) * (syp[c] - py) - (sxp[c] - px) * (syp[b] - py)) / area;
                float w1 = ((sxp[c] - px) * (syp[a] - py) - (sxp[a] - px) * (syp[c] - py)) / area;
                float w2 = 1 - w0 - w1;
                if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                // Perspective-correct weights.
                float q0 = w0 * invw[a], q1 = w1 * invw[b], q2 = w2 * invw[c], qs = q0 + q1 + q2;
                q0 /= qs; q1 /= qs; q2 /= qs;
                vec p = vadd(vadd(vmul(pw[a], q0), vmul(pw[b], q1)), vmul(pw[c], q2));
                float z = vdot(vsub(p, cam.eye), cam.fwd);
                int i = y * RW + x;
                if (z >= depth[i]) continue;
                vec nrm = vnorm(vadd(vadd(vmul(nw[a], q0), vmul(nw[b], q1)), vmul(nw[c], q2)));
                vec view = cam.ortho ? cam.fwd : vnorm(vsub(p, cam.eye));
                float rgb[3];
                if (silhouette) { rgb[0] = rgb[1] = rgb[2] = 0.08f; }
                else if (flat) { for (int k = 0; k < 3; k++) rgb[k] = lin(t->rgb[k]); }
                else shade(t, p, nrm, view, rgb);
                // Distance haze lowers contrast with distance toward the horizon colour.
                float dist = sqrtf(vdot(vsub(p, cam.eye), vsub(p, cam.eye)));
                float fog = (silhouette || flat) ? 0 : 1 - expf(-dist / fogDistance);
                for (int k = 0; k < 3; k++) rgb[k] = rgb[k] * (1 - fog) + lin(horizon[k]) * fog;
                float al = (blend && !flat) ? t->alpha : 1;
                for (int k = 0; k < 3; k++) color[3 * i + k] = color[3 * i + k] * (1 - al) + rgb[k] * al;
                if (!blend) depth[i] = z;
            }
    }
}

static int by_depth(const void *a, const void *b) {
    const triangle *ta = (const triangle *)a, *tb = (const triangle *)b;
    vec ca = vmul(vadd(vadd(ta->p[0], ta->p[1]), ta->p[2]), 1.0f / 3), cb = vmul(vadd(vadd(tb->p[0], tb->p[1]), tb->p[2]), 1.0f / 3);
    float da = vdot(vsub(ca, cam.eye), cam.fwd), db = vdot(vsub(cb, cam.eye), cam.fwd);
    return da < db ? 1 : (da > db ? -1 : 0);
}

static void render(const char *path) {
    int RW = W * SS, RH = H * SS;
    color = (float *)malloc(sizeof(float) * 3 * (size_t)RW * RH);
    depth = (float *)malloc(sizeof(float) * (size_t)RW * RH);
    for (int y = 0; y < RH; y++)
        for (int x = 0; x < RW; x++) {
            int i = y * RW + x;
            depth[i] = 1e30f;
            float ndcx = (x + 0.5f) / RW * 2 - 1, ndcy = 1 - (y + 0.5f) / RH * 2;
            vec dir = cam.ortho ? cam.fwd : vnorm(vadd(cam.fwd, vadd(vmul(cam.right, ndcx * cam.tanHalf * cam.aspect), vmul(cam.up, ndcy * cam.tanHalf))));
            float sk[3];
            if (silhouette) { sk[0] = sk[1] = sk[2] = 0.92f; }
            else sky_color(dir, sk);
            for (int k = 0; k < 3; k++) color[3 * i + k] = sk[k];
        }
    if (!silhouette) build_shadow();
    size_t opaque = 0;
    for (size_t i = 0; i < ntris; i++) if (tris[i].alpha >= 0.999f) raster(&tris[i], 0), opaque++;
    triangle *glass = (triangle *)malloc(sizeof(triangle) * (ntris - opaque + 1));
    size_t ng = 0;
    for (size_t i = 0; i < ntris; i++) if (tris[i].alpha < 0.999f) glass[ng++] = tris[i];
    qsort(glass, ng, sizeof(triangle), by_depth);
    for (size_t i = 0; i < ng; i++) raster(&glass[i], 1);
    free(glass);
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float acc[3] = {0, 0, 0};
            for (int j = 0; j < SS; j++)
                for (int i = 0; i < SS; i++)
                    for (int k = 0; k < 3; k++) acc[k] += color[3 * ((y * SS + j) * RW + x * SS + i) + k];
            unsigned char px[3];
            float g = 0;
            for (int k = 0; k < 3; k++) acc[k] /= (float)(SS * SS);
            if (grey) { g = 0.2126f * acc[0] + 0.7152f * acc[1] + 0.0722f * acc[2]; acc[0] = acc[1] = acc[2] = g; }
            for (int k = 0; k < 3; k++) px[k] = (unsigned char)(srgb(acc[k]) * 255 + 0.5f);
            fwrite(px, 1, 3, f);
        }
    fclose(f);
    fprintf(stderr, "%s: %zu triangles\n", path, ntris);
}

// MARK: Scene file

static fc_seat seats[4096];
static int nseats;
static float boardSurface[3] = {0.1f, 0.12f, 0.16f};

static void place_car(float x, float z, float heading, const float lift[4], float turret, float opacity, int paint, float roll_angle) {
    double back = P_get("car.wheelBack", 1.1), front = P_get("car.wheelFront", 1.1), side = P_get("car.wheelSide", 0.78);
    double radius = P_get("car.wheelRadius", 0.34), ride = P_get("car.rideHeight", 0.25), wh = P_get("car.wheelHeight", 0.34);
    (void)radius;
    // Body pose, as StadiumScene places it. Revision 3 (chapter 28, car.pose 3): the least-squares plane through the
    // four lifted hubs (fc_car_pose), pivoting at the hubs' centre. Revision 2 (car.pose 2): the average lift with a
    // roll from left minus right and a pitch from front minus rear, about the body point.
    int r3 = P_get("car.pose", 3) > 2.5;
    float avg = (lift[0] + lift[1] + lift[2] + lift[3]) / 4;
    float roll = ((lift[0] + lift[2]) - (lift[1] + lift[3])) * 0.18f, pitch = ((lift[2] + lift[3]) - (lift[0] + lift[1])) * 0.1f;
    float plane[3] = {avg, roll, pitch};
    if (r3) fc_car_pose((float)side, (float)front, (float)back, lift, plane);
    xform head = xrot(mk(0, 1, 0), -heading * 2 * (float)M_PI);
    xform rock = xmul(head, xmul(xrot(mk(0, 0, -1), plane[1]), xrot(mk(1, 0, 0), plane[2])));
    xform body = r3 ? xmul(xtrans(mk(x, (float)wh + plane[0], -z)), xmul(rock, xtrans(mk(0, (float)ride, 0))))
                    : xmul(xtrans(mk(x, (float)(wh + ride) + avg, -z)), rock);
    // An unpainted fit study shows every body panel in one neutral grey.
    static const int painted[] = {FC_SLOT_PAINT, FC_SLOT_SPLASH};
    float saved[2][3]; int was[2];
    for (int k = 0; k < 2; k++) {
        was[k] = overridden[painted[k]];
        memcpy(saved[k], overrides[painted[k]], sizeof saved[k]);
        if (!paint) { overrides[painted[k]][0] = overrides[painted[k]][1] = overrides[painted[k]][2] = 0.52f; overridden[painted[k]] = 1; }
    }
    fc_mesh_clear(scratch);
    fc_build_car(scratch, params);
    currentTag = 3;
    add_mesh(scratch, body, opacity);
    if (paint && P_get("car.detail", 1) > 0.5) {
        // Fine detail (crescents and drops) as the app shows it at close range.
        fc_params_set(params, "car.part", 1);
        fc_mesh_clear(scratch);
        fc_build_car(scratch, params);
        add_mesh(scratch, body, opacity);
        fc_params_set(params, "car.part", 0);
    }
    for (int k = 0; k < 2; k++) { overridden[painted[k]] = was[k]; memcpy(overrides[painted[k]], saved[k], sizeof saved[k]); }
    fc_mesh_clear(scratch);
    fc_build_wheel(scratch, params);
    // Wheel order in the snapshot: rear left, rear right, front left, front right.
    float fwd = sinf(heading * 2 * (float)M_PI), fwdz = cosf(heading * 2 * (float)M_PI);
    float rx = cosf(heading * 2 * (float)M_PI), rz = -sinf(heading * 2 * (float)M_PI);
    for (int k = 0; k < 4; k++) {
        int rear = k < 2, left = (k % 2) == 0;
        float dx = left ? (float)-side : (float)side, dz = rear ? (float)-back : (float)front;
        float wx = x + rx * dx + fwd * dz, wz = z + rz * dx + fwdz * dz;
        // Turned half a turn on the left so the outer face looks outward; roll about the car's axle line.
        xform turn = left ? xrot(mk(0, 1, 0), (float)M_PI) : xidentity();
        xform w = xmul(xtrans(mk(wx, (float)wh + lift[k], -wz)), xmul(head, xmul(xrot(mk(1, 0, 0), roll_angle), turn)));
        add_mesh(scratch, w, opacity);
    }
    currentTag = 0;
    // Stand-ins for the accepted occupants and delivery mount (positions from the survey).
    float flame[3] = {1.0f, 0.55f, 0.12f}, whale[3] = {0.25f, 0.55f, 0.85f}, mount[3] = {0.32f, 0.33f, 0.35f}, barrel[3] = {0.96f, 0.72f, 0.16f};
    // Revision 3: the driver rides the cabin; the dish, barrel and Whaley's cradle stay where the core aims from.
    // Revision 2: all of them rose with the average lift and never rolled or pitched.
    xform at = xmul(xtrans(mk(x, avg, -z)), head);
    vec dpos = r3 ? xpoint(body, mk(-0.35f, 1.15f - (float)(wh + ride), -0.2f)) : xpoint(at, mk(-0.35f, 1.15f, -0.2f));
    // car.standins 0 leaves the occupants out, so a fit study can see past them.
    int standins = P_get("car.standins", 1) > 0.5;
    if (standins) stand_in_ellipsoid(dpos, mk(0.3f, 0.3f, 0.3f), flame, opacity);
    xform tur = xmul(xtrans(mk(x, 1.75f + (r3 ? 0 : avg), -z)), xrot(mk(0, 1, 0), -turret * 2 * (float)M_PI));
    if (r3) {
        // The service fitting: the turntable on the deck's race, turning with the turret, and the telescoping strut from
        // its lower ball to the ball under the bearing, the middle stage centred between the other two.
        fc_fitting t = fc_mount_fitting(params, 0);
        xform table = xmul(body, xmul(xtrans(mk(0, t.race - (float)(wh + ride), 0)), xrot(mk(0, 1, 0), -(turret - heading) * 2 * (float)M_PI)));
        vec lower = xpoint(table, mk(0, t.lower, 0)), upper = xpoint(tur, mk(0, -t.upper, 0));
        vec axis = vnorm(vsub(upper, lower));
        float length = sqrtf(vdot(vsub(upper, lower), vsub(upper, lower)));
        // A rotation taking +y to the strut's axis.
        vec k = vcross(mk(0, 1, 0), axis);
        float sn = sqrtf(vdot(k, k)), cs = axis.y;
        xform along = sn > 1e-6f ? xrot(k, atan2f(sn, cs)) : xidentity();
        float starts[3] = {0, (t.stage[0] + length - t.stage[2] - t.stage[1]) / 2, 0};
        currentTag = 3;
        for (int part = 2; part <= 5; part++) {
            fc_mesh_clear(scratch);
            fc_build_mount(scratch, params, part);
            xform f = part == 2 ? table : xmul(xtrans(part == 5 ? upper : vadd(lower, vmul(axis, starts[part - 3]))), along);
            add_mesh(scratch, f, opacity);
        }
        currentTag = 0;
    }
    // The delivery mount and barrel are Field art from the library; the barrel keeps its accepted pivot.
    (void)mount; (void)barrel;
    for (int k = 0; k < 2; k++) {
        if (!paint) { overrides[FC_SLOT_PAINT][0] = overrides[FC_SLOT_PAINT][1] = overrides[FC_SLOT_PAINT][2] = 0.52f; overridden[FC_SLOT_PAINT] = 1; }
        fc_mesh_clear(scratch);
        fc_build_mount(scratch, params, 0);
        currentTag = 3;
        add_mesh(scratch, tur, opacity);
        fc_mesh_clear(scratch);
        fc_build_mount(scratch, params, 1);
        add_mesh(scratch, xmul(tur, xtrans(mk(0, 0.1f, -0.55f))), opacity);
        currentTag = 0;
        overridden[FC_SLOT_PAINT] = was[0]; memcpy(overrides[FC_SLOT_PAINT], saved[0], sizeof saved[0]);
        break;
    }
    vec wpos = xpoint(tur, mk(0, 0.45f, 0.6f));
    if (standins) stand_in_ellipsoid(wpos, mk(0.36f, 0.37f, 0.32f), whale, opacity);
    (void)paint;
}

// Moller-Trumbore; returns the hit distance along the unit direction or -1.
static float ray_hit(vec o, vec d, const triangle *t) {
    vec e1 = vsub(t->p[1], t->p[0]), e2 = vsub(t->p[2], t->p[0]);
    vec h = vcross(d, e2);
    float a = vdot(e1, h);
    if (fabsf(a) < 1e-9f) return -1;
    float f = 1 / a;
    vec s = vsub(o, t->p[0]);
    float u = f * vdot(s, h);
    if (u < 0 || u > 1) return -1;
    vec q = vcross(s, e1);
    float v = f * vdot(d, q);
    if (v < 0 || u + v > 1) return -1;
    float k = f * vdot(e2, q);
    return k > 1e-4f ? k : -1;
}

/// Each line of the file is "label ex ey ez tx ty tz"; prints the label and the nearest blocker (tag, metres
/// before the target) or "clear". Stand-ins and the board surface never block.
static void rays(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return; }
    char label[128];
    vec e, t;
    while (fscanf(f, "%127s %f %f %f %f %f %f", label, &e.x, &e.y, &e.z, &t.x, &t.y, &t.z) == 7) {
        vec d = vsub(t, e);
        float L = sqrtf(vdot(d, d));
        d = vmul(d, 1 / L);
        float best = L - 0.05f;
        int tag = -1;
        for (size_t i = 0; i < ntris; i++) {
            if (tris[i].tag == 1 || tris[i].tag == 2) continue;
            float k = ray_hit(e, d, &tris[i]);
            if (k > 0 && k < best) { best = k; tag = tris[i].tag; }
        }
        if (tag < 0) printf("%s clear\n", label);
        else printf("%s blocked tag %d at %.2f m (%.2f m before the target)\n", label, tag, best, L - best);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: render scene.txt\n"); return 2; }
    FILE *f = fopen(argv[1], "r");
    if (!f) { perror(argv[1]); return 1; }
    params = fc_params_create();
    scratch = fc_mesh_create();
    char line[1024], out[512] = "out.ppm";
    while (fgets(line, sizeof line, f)) {
        char cmd[64] = "";
        if (sscanf(line, "%63s", cmd) != 1 || cmd[0] == '#') continue;
        if (!strcmp(cmd, "size")) sscanf(line, "%*s %d %d", &W, &H);
        else if (!strcmp(cmd, "ss")) sscanf(line, "%*s %d", &SS);
        else if (!strcmp(cmd, "out")) sscanf(line, "%*s %511s", out);
        else if (!strcmp(cmd, "grey")) sscanf(line, "%*s %d", &grey);
        else if (!strcmp(cmd, "detail")) sscanf(line, "%*s %d %d", &ellipsoidRings, &ellipsoidSegs);
        else if (!strcmp(cmd, "silhouette")) sscanf(line, "%*s %d", &silhouette);
        // flat 1: every face in its own colour, unlit, opaque and without haze (review class maps).
        else if (!strcmp(cmd, "flat")) sscanf(line, "%*s %d", &flat);
        else if (!strcmp(cmd, "fog")) sscanf(line, "%*s %f", &fogDistance);
        else if (!strcmp(cmd, "sun")) { sscanf(line, "%*s %f %f %f", &sun.x, &sun.y, &sun.z); sun = vnorm(sun); }
        else if (!strcmp(cmd, "shadow")) sscanf(line, "%*s %f %f %f", &shadowCX, &shadowCZ, &shadowHalf);
        else if (!strcmp(cmd, "sky")) sscanf(line, "%*s %f %f %f %f %f %f", &zenith[0], &zenith[1], &zenith[2], &horizon[0], &horizon[1], &horizon[2]);
        else if (!strcmp(cmd, "param")) { char key[128]; double v; if (sscanf(line, "%*s %127s %lf", key, &v) == 2) fc_params_set(params, key, v); }
        else if (!strcmp(cmd, "color")) {
            char name[64]; float r, g, b;
            if (sscanf(line, "%*s %63s %f %f %f", name, &r, &g, &b) == 4)
                for (int s = 0; s < FC_SLOT_COUNT; s++)
                    if (!strcmp(fc_slot_name(s), name)) { overrides[s][0] = r; overrides[s][1] = g; overrides[s][2] = b; overridden[s] = 1; }
        } else if (!strcmp(cmd, "uncolor")) {
            // uncolor slot: the slot's own colour again for what is built next (class maps colour only the venue).
            char name[64];
            if (sscanf(line, "%*s %63s", name) == 1)
                for (int s = 0; s < FC_SLOT_COUNT; s++)
                    if (!strcmp(fc_slot_name(s), name)) overridden[s] = 0;
        } else if (!strcmp(cmd, "hide")) {
            char name[64];
            if (sscanf(line, "%*s %63s", name) == 1)
                for (int s = 0; s < FC_SLOT_COUNT; s++)
                    if (!strcmp(fc_slot_name(s), name)) hidden[s] = 1;
        } else if (!strcmp(cmd, "camera")) {
            char kind[16];
            sscanf(line, "%*s %15s", kind);
            cam.aspect = (float)W / (float)H;
            if (!strcmp(kind, "persp")) {
                vec e, t; float fov;
                sscanf(line, "%*s %*s %f %f %f %f %f %f %f", &e.x, &e.y, &e.z, &t.x, &t.y, &t.z, &fov);
                cam.ortho = 0; cam.eye = e; cam.fwd = vnorm(vsub(t, e));
                cam.right = vnorm(vcross(cam.fwd, mk(0, 1, 0))); cam.up = vcross(cam.right, cam.fwd);
                cam.tanHalf = tanf(fov * (float)M_PI / 360);
            } else {
                vec c, d, u; float hh;
                sscanf(line, "%*s %*s %f %f %f %f %f %f %f %f %f %f", &c.x, &c.y, &c.z, &d.x, &d.y, &d.z, &u.x, &u.y, &u.z, &hh);
                cam.ortho = 1; cam.fwd = vnorm(d); cam.eye = vsub(c, vmul(cam.fwd, 500));
                cam.right = vnorm(vcross(cam.fwd, u)); cam.up = vcross(cam.right, cam.fwd); cam.halfHeight = hh;
            }
        } else if (!strcmp(cmd, "build")) {
            char what[32];
            sscanf(line, "%*s %31s", what);
            fc_mesh_clear(scratch);
            if (!strcmp(what, "venue")) { fc_build_venue(scratch, params); add_mesh(scratch, xidentity(), 1); }
            else if (!strcmp(what, "seating")) { fc_build_seating(scratch, params, seats, nseats); add_mesh(scratch, xidentity(), 1); }
        } else if (!strcmp(cmd, "seat")) {
            fc_seat s;
            if (nseats < 4096 && sscanf(line, "%*s %f %f %f %f %f %d", &s.x, &s.floor, &s.z, &s.heading, &s.contact, &s.kind) == 6) seats[nseats++] = s;
        } else if (!strcmp(cmd, "car")) {
            float x, z, h, l[4], tur, op, roll = 0; int paint;
            int got = sscanf(line, "%*s %f %f %f %f %f %f %f %f %f %d %f", &x, &z, &h, &l[0], &l[1], &l[2], &l[3], &tur, &op, &paint, &roll);
            if (got >= 10) place_car(x, z, h, l, tur, op, paint, roll);
        } else if (!strcmp(cmd, "board")) {
            double cx = P_get("board.x", 43), cy = P_get("board.y", 24), cz = P_get("board.z", 119.5), head = P_get("board.facing", 0.5833);
            double face = P_get("board.faceOffset", 0.55);
            // The board entity faces the field along its local -z (SceneMapping.orientation); board-local z points
            // toward the viewer, so turn it half a turn first.
            xform rot = xmul(xrot(mk(0, 1, 0), (float)(-head * 2 * M_PI)), xrot(mk(0, 1, 0), (float)M_PI));
            vec n = xdir(rot, mk(0, 0, 1));  // toward the field in scene space
            xform at = xmul(xtrans(vadd(mk((float)cx, (float)cy, (float)-cz), vmul(n, (float)face))), rot);
            fc_mesh_clear(scratch);
            fc_build_board(scratch, params);
            add_mesh(scratch, at, 1);
            float w = (float)P_get("board.width", 24), hgt = (float)P_get("board.height", 13.5);
            triangle t; memset(&t, 0, sizeof t);
            memcpy(t.rgb, boardSurface, sizeof(t.rgb));
            t.alpha = 1; t.finish = FC_FINISH_EMISSIVE; t.tag = 1;
            vec a = xpoint(at, mk(-w / 2, -hgt / 2, 0.01f)), b = xpoint(at, mk(w / 2, -hgt / 2, 0.01f)), c = xpoint(at, mk(w / 2, hgt / 2, 0.01f)), d = xpoint(at, mk(-w / 2, hgt / 2, 0.01f));
            vec nn = xdir(at, mk(0, 0, 1));
            t.n[0] = t.n[1] = t.n[2] = nn;
            t.p[0] = a; t.p[1] = b; t.p[2] = c; push(t);
            t.p[0] = a; t.p[1] = c; t.p[2] = d; push(t);
        } else if (!strcmp(cmd, "board_surface")) {
            sscanf(line, "%*s %f %f %f", &boardSurface[0], &boardSurface[1], &boardSurface[2]);
        } else if (!strcmp(cmd, "prop")) {
            int kind; float x, y, z, yaw, pitch, s;
            if (sscanf(line, "%*s %d %f %f %f %f %f %f", &kind, &x, &y, &z, &yaw, &pitch, &s) == 7) {
                fc_mesh_clear(scratch);
                fc_build_prop(scratch, kind, params);
                xform at = xmul(xtrans(mk(x, y, z)), xmul(xrot(mk(0, 1, 0), yaw), xmul(xrot(mk(1, 0, 0), pitch), xscale(s))));
                add_mesh(scratch, at, 1);
            }
        } else if (!strcmp(cmd, "wheel_test")) {
            fc_mesh_clear(scratch);
            fc_build_wheel(scratch, params);
            add_mesh(scratch, xidentity(), 1);
        } else if (!strcmp(cmd, "figure")) {
            char pose[16]; float x, fl, z, h, contact = 0; int look;
            if (sscanf(line, "%*s %15s %f %f %f %f %d %f", pose, &x, &fl, &z, &h, &look, &contact) >= 6)
                stand_in_person(mk(x, fl, -z), h, look, !strcmp(pose, "standing"), contact);
        } else if (!strcmp(cmd, "wheelchair")) {
            // Stand-in: two large wheels either side of the occupant, on the bay deck.
            float x, fl, z, h;
            if (sscanf(line, "%*s %f %f %f %f", &x, &fl, &z, &h) == 4) {
                vec f = heading_dir(h), r = vnorm(vcross(f, mk(0, 1, 0)));
                float grey3[3] = {0.18f, 0.19f, 0.21f};
                for (int sgn = -1; sgn <= 1; sgn += 2) {
                    vec c = vadd(vadd(mk(x, fl + 0.3f, -z), vmul(r, 0.3f * sgn)), vmul(f, -0.12f));
                    stand_in_ellipsoid(c, mk(fabsf(r.x) * 0.03f + fabsf(f.x) * 0.3f, 0.3f, fabsf(r.z) * 0.03f + fabsf(f.z) * 0.3f), grey3, 1);
                }
            }
        } else if (!strcmp(cmd, "marker")) {
            float x, y, z, r, cr, cg, cb;
            if (sscanf(line, "%*s %f %f %f %f %f %f %f", &x, &y, &z, &r, &cr, &cg, &cb) == 7) {
                float rgb[3] = {cr, cg, cb};
                stand_in_ellipsoid(mk(x, y, z), mk(r, r, r), rgb, 1);
            }
        } else if (!strcmp(cmd, "plane")) {
            float y, half, r, g, b;
            if (sscanf(line, "%*s %f %f %f %f %f", &y, &half, &r, &g, &b) == 5) {
                triangle t; memset(&t, 0, sizeof t);
                memset(&t, 0, sizeof t);
                t.rgb[0] = r; t.rgb[1] = g; t.rgb[2] = b; t.alpha = 1; t.finish = FC_FINISH_MATTE;
                t.n[0] = t.n[1] = t.n[2] = mk(0, 1, 0);
                t.p[0] = mk(-half, y, -half); t.p[1] = mk(half, y, half); t.p[2] = mk(half, y, -half); push(t);
                t.p[0] = mk(-half, y, -half); t.p[1] = mk(-half, y, half); t.p[2] = mk(half, y, half); push(t);
            }
        } else if (!strcmp(cmd, "ellipsoid") || !strcmp(cmd, "box")) {
            // ellipsoid|box cx cy cz  axx axy axz  ayx ayy ayz  azx azy azz  rx ry rz  r g b [alpha] [finish]
            float v[18], alpha = 1; int finish = FC_FINISH_SATIN;
            int n = sscanf(line, "%*s %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %d", &v[0], &v[1], &v[2], &v[3], &v[4],
                           &v[5], &v[6], &v[7], &v[8], &v[9], &v[10], &v[11], &v[12], &v[13], &v[14], &v[15], &v[16], &v[17], &alpha, &finish);
            if (n >= 18) {
                float rgb[3] = {v[15], v[16], v[17]};
                vec c = mk(v[0], v[1], v[2]), ax = mk(v[3], v[4], v[5]), ay = mk(v[6], v[7], v[8]), az = mk(v[9], v[10], v[11]);
                vec r = mk(v[12], v[13], v[14]);
                if (cmd[0] == 'e') prim_ellipsoid(c, ax, ay, az, r, rgb, alpha, finish, ellipsoidRings, ellipsoidSegs);
                else prim_box(c, ax, ay, az, r, rgb, alpha, finish);
            }
        } else if (!strcmp(cmd, "poly")) {
            // poly n  x y z ...  nx ny nz  r g b [alpha [finish]]: a flat convex fan
            char *q = line;
            while (*q && *q != ' ') q++;
            int n = (int)strtol(q, &q, 10);
            if (n >= 3 && n <= 64) {
                vec pts[64];
                for (int i = 0; i < n; i++) { float x = strtof(q, &q), y = strtof(q, &q), z = strtof(q, &q); pts[i] = mk(x, y, z); }
                float nx = strtof(q, &q), ny = strtof(q, &q), nz = strtof(q, &q);
                float rgb[3]; rgb[0] = strtof(q, &q); rgb[1] = strtof(q, &q); rgb[2] = strtof(q, &q);
                char *end; float alpha = strtof(q, &end); if (end == q) alpha = 1;
                q = end;
                int finish = (int)strtol(q, &end, 10); if (end == q) finish = FC_FINISH_MATTE;
                vec nn = vnorm(mk(nx, ny, nz));
                vec centre = mk(0, 0, 0);
                for (int i = 0; i < n; i++) centre = vadd(centre, pts[i]);
                centre = vmul(centre, 1.0f / n);
                for (int i = 0; i < n; i++) prim_triangle(centre, pts[i], pts[(i + 1) % n], nn, nn, nn, rgb, alpha, finish);
            }
        } else if (!strcmp(cmd, "strip")) {
            // strip nu nl  upper xyz...  lower xyz...  r g b: the band between two rows of points (a mouth)
            char *q = line;
            while (*q && *q != ' ') q++;
            int nu = (int)strtol(q, &q, 10), nl = (int)strtol(q, &q, 10);
            if (nu >= 2 && nl >= 2 && nu <= 16 && nl <= 16) {
                vec up[16], lo[16];
                for (int i = 0; i < nu; i++) { float x = strtof(q, &q), y = strtof(q, &q), z = strtof(q, &q); up[i] = mk(x, y, z); }
                for (int i = 0; i < nl; i++) { float x = strtof(q, &q), y = strtof(q, &q), z = strtof(q, &q); lo[i] = mk(x, y, z); }
                float rgb[3]; rgb[0] = strtof(q, &q); rgb[1] = strtof(q, &q); rgb[2] = strtof(q, &q);
                int m = nu > nl ? nu : nl;
                for (int i = 0; i + 1 < m; i++) {
                    vec a = up[i * (nu - 1) / (m - 1)], b = up[(i + 1) * (nu - 1) / (m - 1)];
                    vec c = lo[i * (nl - 1) / (m - 1)], d = lo[(i + 1) * (nl - 1) / (m - 1)];
                    vec n = vnorm(vcross(vsub(b, a), vsub(c, a)));
                    if (vdot(n, vsub(cam.eye, a)) < 0) n = vmul(n, -1);
                    prim_triangle(a, b, d, n, n, n, rgb, 1, FC_FINISH_MATTE);
                    prim_triangle(a, d, c, n, n, n, rgb, 1, FC_FINISH_MATTE);
                }
            }
        } else if (!strcmp(cmd, "rays")) {
            char path[512];
            if (sscanf(line, "%*s %511s", path) == 1) rays(path);
        } else if (!strcmp(cmd, "render")) {
            render(out);
        }
    }
    fclose(f);
    return 0;
}
