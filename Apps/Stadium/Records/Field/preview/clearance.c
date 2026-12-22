// Moving-clearance sweep for the Field car (H02 evidence, not shipped).
//
// Builds the same car body the app builds and measures, for every hop pose in the accepted motion range, the closest
// distance between the body and each part that moves against it: the four road wheels, the flame driver, the
// delivery mount (housing, cradle and barrel), the service fitting's strut and Whaley. Poses follow StadiumScene
// (RideRig.cartPose, chapter 28): the shell rides the least-squares plane through the four lifted hubs (fc_car_pose),
// pivoting at the hubs' centre; wheels rise by their own lift; the driver rides the shell; the dish, barrel and
// Whaley's cradle keep the logical place; the strut runs from the deck's race to the dish's bearing. The strut's
// stages are also checked for overlap, so both ends stay attached.
//
//   clearance [key=value ...]          prints one CSV row per pose and part, then a summary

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


typedef struct { float m[3][3]; vec t; } xform;
static vec xp(xform x, vec p) {
    return add(mk(x.m[0][0] * p.x + x.m[0][1] * p.y + x.m[0][2] * p.z, x.m[1][0] * p.x + x.m[1][1] * p.y + x.m[1][2] * p.z,
                  x.m[2][0] * p.x + x.m[2][1] * p.y + x.m[2][2] * p.z), x.t);
}
static xform xmul(xform a, xform b) {
    xform r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
    r.t = xp(a, b.t);
    return r;
}
static xform xrot(vec k, float a) {
    float c = cosf(a), s = sinf(a), t = 1 - c;
    xform r = {{{t * k.x * k.x + c, t * k.x * k.y - s * k.z, t * k.x * k.z + s * k.y},
                {t * k.x * k.y + s * k.z, t * k.y * k.y + c, t * k.y * k.z - s * k.x},
                {t * k.x * k.z - s * k.y, t * k.y * k.z + s * k.x, t * k.z * k.z + c}}, {0, 0, 0}};
    return r;
}
static xform xtrans(vec t) { xform r = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, t}; return r; }
static xform xinv(xform x) {
    xform r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r.m[i][j] = x.m[j][i];
    vec t = xp(r, x.t);
    r.t = mul(t, -1);
    return r;
}

// Point-triangle distance (Ericson, Real-Time Collision Detection 5.1.5).
static float point_tri(vec p, vec a, vec b, vec c) {
    vec ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
    float d1 = dot(ab, ap), d2 = dot(ac, ap);
    vec q;
    if (d1 <= 0 && d2 <= 0) q = a;
    else {
        vec bp = sub(p, b);
        float d3 = dot(ab, bp), d4 = dot(ac, bp);
        if (d3 >= 0 && d4 <= d3) q = b;
        else {
            float vc = d1 * d4 - d3 * d2;
            if (vc <= 0 && d1 >= 0 && d3 <= 0) q = add(a, mul(ab, d1 / (d1 - d3)));
            else {
                vec cp = sub(p, c);
                float d5 = dot(ab, cp), d6 = dot(ac, cp);
                if (d6 >= 0 && d5 <= d6) q = c;
                else {
                    float vb = d5 * d2 - d1 * d6;
                    if (vb <= 0 && d2 >= 0 && d6 <= 0) q = add(a, mul(ac, d2 / (d2 - d6)));
                    else {
                        float va = d3 * d6 - d5 * d4;
                        if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) q = add(b, mul(sub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
                        else {
                            float den = 1 / (va + vb + vc);
                            q = add(a, add(mul(ab, vb * den), mul(ac, vc * den)));
                        }
                    }
                }
            }
        }
    }
    vec d = sub(p, q);
    return sqrtf(dot(d, d));
}

// Body triangles in a uniform grid (body frame).
typedef struct { vec a, b, c; int slot; } tri;
static tri *body;
static int nbody;
#define CELL 0.08f
#define GX 64
#define GY 40
#define GZ 64
static int *cellStart, *cellItems;
static vec gridLo;

static int cell_index(int i, int j, int k) { return (i * GY + j) * GZ + k; }

static void build_grid(void) {
    gridLo = mk(-GX * CELL / 2, -1.0f, -GZ * CELL / 2);
    int *count = (int *)calloc(GX * GY * GZ + 1, sizeof(int));
    for (int pass = 0; pass < 2; pass++) {
        for (int t = 0; t < nbody; t++) {
            vec lo = body[t].a, hi = body[t].a;
            vec v[2] = {body[t].b, body[t].c};
            for (int q = 0; q < 2; q++) {
                lo.x = fminf(lo.x, v[q].x); lo.y = fminf(lo.y, v[q].y); lo.z = fminf(lo.z, v[q].z);
                hi.x = fmaxf(hi.x, v[q].x); hi.y = fmaxf(hi.y, v[q].y); hi.z = fmaxf(hi.z, v[q].z);
            }
            int i0 = (int)floorf((lo.x - gridLo.x) / CELL), i1 = (int)floorf((hi.x - gridLo.x) / CELL);
            int j0 = (int)floorf((lo.y - gridLo.y) / CELL), j1 = (int)floorf((hi.y - gridLo.y) / CELL);
            int k0 = (int)floorf((lo.z - gridLo.z) / CELL), k1 = (int)floorf((hi.z - gridLo.z) / CELL);
            for (int i = i0 < 0 ? 0 : i0; i <= i1 && i < GX; i++)
                for (int j = j0 < 0 ? 0 : j0; j <= j1 && j < GY; j++)
                    for (int k = k0 < 0 ? 0 : k0; k <= k1 && k < GZ; k++) {
                        int c = cell_index(i, j, k);
                        if (pass == 0) count[c + 1]++;
                        else cellItems[cellStart[c] + count[c]++] = t;
                    }
        }
        if (pass == 0) {
            cellStart = (int *)calloc(GX * GY * GZ + 1, sizeof(int));
            for (int c = 0; c < GX * GY * GZ; c++) cellStart[c + 1] = cellStart[c] + count[c + 1];
            cellItems = (int *)malloc(sizeof(int) * (size_t)(cellStart[GX * GY * GZ] + 1));
            memset(count, 0, sizeof(int) * (GX * GY * GZ + 1));
        }
    }
    free(count);
}

static int lastTri = -1;

/// Nearest body surface within `reach` of a body-frame point, or reach if none; also returns the slot.
static float nearest(vec p, float reach, int *slot) {
    int i0 = (int)floorf((p.x - reach - gridLo.x) / CELL), i1 = (int)floorf((p.x + reach - gridLo.x) / CELL);
    int j0 = (int)floorf((p.y - reach - gridLo.y) / CELL), j1 = (int)floorf((p.y + reach - gridLo.y) / CELL);
    int k0 = (int)floorf((p.z - reach - gridLo.z) / CELL), k1 = (int)floorf((p.z + reach - gridLo.z) / CELL);
    float best = reach;
    for (int i = i0 < 0 ? 0 : i0; i <= i1 && i < GX; i++)
        for (int j = j0 < 0 ? 0 : j0; j <= j1 && j < GY; j++)
            for (int k = k0 < 0 ? 0 : k0; k <= k1 && k < GZ; k++) {
                int c = cell_index(i, j, k);
                for (int q = cellStart[c]; q < cellStart[c + 1]; q++) {
                    tri *t = &body[cellItems[q]];
                    float d = point_tri(p, t->a, t->b, t->c);
                    if (d < best) { best = d; if (slot) *slot = t->slot; lastTri = cellItems[q]; }
                }
            }
    return best;
}

static void load_mesh(fc_mesh *m, tri **out, int *n) {
    int total = 0;
    for (int s = 0; s < FC_SLOT_COUNT; s++) total += fc_mesh_index_count(m, s) / 3;
    *out = (tri *)malloc(sizeof(tri) * (size_t)(total + 1));
    *n = 0;
    for (int s = 0; s < FC_SLOT_COUNT; s++) {
        const float *pos = fc_mesh_positions(m, s);
        const uint32_t *idx = fc_mesh_indices(m, s);
        int ni = fc_mesh_index_count(m, s);
        for (int i = 0; i + 2 < ni; i += 3) {
            tri t;
            t.a = mk(pos[3 * idx[i]], pos[3 * idx[i] + 1], pos[3 * idx[i] + 2]);
            t.b = mk(pos[3 * idx[i + 1]], pos[3 * idx[i + 1] + 1], pos[3 * idx[i + 1] + 2]);
            t.c = mk(pos[3 * idx[i + 2]], pos[3 * idx[i + 2] + 1], pos[3 * idx[i + 2] + 2]);
            t.slot = s;
            (*out)[(*n)++] = t;
        }
    }
}

typedef struct { const char *name; float worst; char pose[160]; int slot; int tri; } part_result;

int main(int argc, char **argv) {
    fc_params *p = fc_params_create();
    for (int i = 1; i < argc; i++) {
        char key[128]; double v;
        if (sscanf(argv[i], "%127[^=]=%lf", key, &v) == 2) fc_params_set(p, key, v);
    }
    float back = (float)fc_params_get(p, "car.wheelBack", 1.1), front = (float)fc_params_get(p, "car.wheelFront", 1.1);
    float side = (float)fc_params_get(p, "car.wheelSide", 0.78), hub = (float)fc_params_get(p, "car.wheelHeight", 0.34);
    float ride = (float)fc_params_get(p, "car.rideHeight", 0.25), lift = (float)fc_params_get(p, "car.hopLift", 0.35);
    float origin = hub + ride;
    fc_mesh *m = fc_mesh_create();
    fc_build_car(m, p);
    load_mesh(m, &body, &nbody);
    build_grid();
    fc_mesh *wm = fc_mesh_create();
    fc_build_wheel(wm, p);
    tri *wheel; int nwheel;
    load_mesh(wm, &wheel, &nwheel);
    fc_mesh *mm = fc_mesh_create();
    fc_build_mount(mm, p, 0);
    tri *mount; int nmount;
    load_mesh(mm, &mount, &nmount);
    fc_mesh *bm = fc_mesh_create();
    fc_build_mount(bm, p, 1);
    tri *barrel; int nbarrel;
    load_mesh(bm, &barrel, &nbarrel);
    // The strut's three stages, each in its own frame along +y.
    tri *stage[3]; int nstage[3];
    for (int k = 0; k < 3; k++) {
        fc_mesh *sm = fc_mesh_create();
        fc_build_mount(sm, p, 3 + k);
        load_mesh(sm, &stage[k], &nstage[k]);
    }
    fc_fitting fit = fc_mount_fitting(p, 0);
    float overlapWorst = 9, sleeveRoomWorst = 9, tubeRoomWorst = 9, tiltWorst = 0;
    char overlapPose[160] = "", sleevePose[160] = "", tubePose[160] = "";
    // Poses: every wheel at rest, half or full lift (81 combinations), the occupants checked at four turret angles.
    part_result res[9] = {{"wheel rear-left", 9, "", 0}, {"wheel rear-right", 9, "", 0}, {"wheel front-left", 9, "", 0}, {"wheel front-right", 9, "", 0},
                          {"flame driver", 9, "", 0}, {"delivery mount", 9, "", 0}, {"barrel", 9, "", 0}, {"Whaley", 9, "", 0},
                          {"fitting strut", 9, "", 0}};
    printf("pose,part,clearance_m,nearest_slot\n");
    int lastTriAt = -1;
    // Lift levels per wheel: rest, half and full by default; levels=N samples the rise in N even steps, so the frames
    // between the extremes are checked too.
    int nlevels = (int)fc_params_get(p, "levels", 3);
    if (nlevels < 2) nlevels = 2;
    if (nlevels > 9) nlevels = 9;
    int combos = nlevels * nlevels * nlevels * nlevels;
    for (int combo = 0; combo < combos; combo++) {
        float L[4];
        int c = combo;
        for (int k = 0; k < 4; k++) { L[k] = (float)(c % nlevels) / (nlevels - 1) * lift; c /= nlevels; }
        float plane[3];
        fc_car_pose(side, front, back, L, plane);
        xform bodyX = xmul(xtrans(mk(0, hub + plane[0], 0)), xmul(xmul(xrot(mk(0, 0, -1), plane[1]), xrot(mk(1, 0, 0), plane[2])), xtrans(mk(0, ride, 0))));
        xform toBody = xinv(bodyX);
        char pose[160];
        snprintf(pose, sizeof pose, "lifts %.3f %.3f %.3f %.3f", L[0], L[1], L[2], L[3]);
        // Wheels: every vertex of the wheel mesh, at its own lift.
        for (int k = 0; k < 4; k++) {
            int rear = k < 2, left = (k % 2) == 0;
            xform w = xtrans(mk(left ? -side : side, hub + L[k], rear ? back : -front));
            if (left) w = xmul(w, xrot(mk(0, 1, 0), (float)M_PI));
            float worst = 9; int slot = -1;
            vec worstAt = mk(0, 0, 0);
            for (int t = 0; t < nwheel; t++) {
                vec v[3] = {wheel[t].a, wheel[t].b, wheel[t].c};
                for (int q = 0; q < 3; q++) {
                    int s = -1;
                    vec bp = xp(toBody, xp(w, v[q]));
                    float d = nearest(bp, 0.3f, &s);
                    if (d < worst) { worst = d; slot = s; worstAt = bp; lastTriAt = lastTri; }
                    if (0 && getenv("FC_DEBUG") && combo == 0 && d < 0.01f) fprintf(stderr, "wheel %d point %.3f %.3f %.3f (wheel-local %.3f %.3f %.3f) d %.4f slot %s\n", k, bp.x, bp.y, bp.z, v[q].x, v[q].y, v[q].z, d, fc_slot_name(s));
                }
            }
            printf("%s,%s,%.4f,%s,%.3f %.3f %.3f\n", pose, res[k].name, worst, slot >= 0 ? fc_slot_name(slot) : "none", worstAt.x, worstAt.y, worstAt.z);
            if (worst < res[k].worst) { res[k].worst = worst; snprintf(res[k].pose, sizeof res[k].pose, "%s", pose); res[k].slot = slot; res[k].tri = lastTriAt; }
        }
        // The driver rides the shell; the mount and Whaley keep the logical place while the shell moves under them.
        for (int turretStep = 0; turretStep < 8; turretStep++) {
            float turret = turretStep / 8.0f;
            // Flame: a sphere of radius 0.30 at forward 0.2, left 0.35, 1.15 m above the ground at rest, in the cabin.
            vec flame = mk(-0.35f, 1.15f - origin, -0.2f);
            int s = -1;
            float d = nearest(flame, 0.6f, &s) - 0.30f;
            lastTriAt = lastTri;
            if (d < res[4].worst) { res[4].worst = d; snprintf(res[4].pose, sizeof res[4].pose, "%s", pose); res[4].slot = s; res[4].tri = lastTriAt; }
            // Mount: its own mesh at the turret, turning with the turret heading.
            xform tur = xmul(xtrans(mk(0, fit.turret, 0)), xrot(mk(0, 1, 0), -turret * 2 * (float)M_PI));
            // The strut: from the lower ball over the race (on the shell) to the ball under the bearing.
            vec lower = xp(bodyX, mk(0, fit.race - origin + fit.lower, 0)), upper = mk(0, fit.turret - fit.upper, 0);
            vec ax = sub(upper, lower);
            float len = sqrtf(dot(ax, ax));
            ax = mul(ax, 1 / len);
            float tilt = acosf(fmaxf(-1, fminf(1, ax.y))) * 180 / (float)M_PI;
            if (tilt > tiltWorst) tiltWorst = tilt;
            float mid = (fit.stage[0] + len - fit.stage[2] - fit.stage[1]) / 2;
            float overlap = fminf(fit.stage[0] - mid, mid + fit.stage[1] - (len - fit.stage[2]));
            if (overlap < overlapWorst) { overlapWorst = overlap; snprintf(overlapPose, sizeof overlapPose, "%s", pose); }
            // Room above the sleeve's mouth and the middle stage's top under the bearing, and below the tube's foot.
            float sleeveRoom = len - fmaxf(fit.stage[0], mid + fit.stage[1]);
            if (sleeveRoom < sleeveRoomWorst) { sleeveRoomWorst = sleeveRoom; snprintf(sleevePose, sizeof sleevePose, "%s", pose); }
            float tubeRoom = fminf(len - fit.stage[2], mid) - 0.062f;
            if (tubeRoom < tubeRoomWorst) { tubeRoomWorst = tubeRoom; snprintf(tubePose, sizeof tubePose, "%s", pose); }
            if (turretStep == 0) {
                vec k = mk(ax.z, 0, -ax.x);  // +y cross the axis
                float sn = sqrtf(dot(k, k));
                xform along = sn > 1e-6f ? xrot(mul(k, 1 / sn), atan2f(sn, ax.y)) : xtrans(mk(0, 0, 0));
                float starts[3] = {0, mid, 0};
                float worst = 9; int ws = -1;
                for (int st = 0; st < 3; st++) {
                    xform f = xmul(xtrans(st == 2 ? upper : add(lower, mul(ax, starts[st]))), along);
                    for (int t = 0; t < nstage[st]; t++) {
                        vec v[3] = {stage[st][t].a, stage[st][t].b, stage[st][t].c};
                        for (int q = 0; q < 3; q++) {
                            // The sleeve's socket sits on the turntable over the race; measure above the socket.
                            if (st == 0 && v[q].y < 0.06f) continue;
                            int s2 = -1;
                            float dd = nearest(xp(toBody, xp(f, v[q])), 0.3f, &s2);
                            if (dd < worst) { worst = dd; ws = s2; lastTriAt = lastTri; }
                        }
                    }
                }
                if (worst < res[8].worst) { res[8].worst = worst; snprintf(res[8].pose, sizeof res[8].pose, "%s", pose); res[8].slot = ws; res[8].tri = lastTriAt; }
            }
            float worst = 9; int ws = -1;
            for (int t = 0; t < nmount; t++) {
                vec v[3] = {mount[t].a, mount[t].b, mount[t].c};
                for (int q = 0; q < 3; q++) {
                    int s2 = -1;
                    float dd = nearest(xp(toBody, xp(tur, v[q])), 0.3f, &s2);
                    if (dd < worst) { worst = dd; ws = s2; lastTriAt = lastTri; }
                }
            }
            if (worst < res[5].worst) { res[5].worst = worst; snprintf(res[5].pose, sizeof res[5].pose, "%s turret %.3f", pose, turret); res[5].slot = ws; res[5].tri = lastTriAt; }
            // Barrel: pitched from -12 to +30 degrees about its centre.
            for (int pitchStep = 0; pitchStep < 4; pitchStep++) {
                float bp = (-12.0f + 14.0f * pitchStep) * (float)M_PI / 180;
                xform bx = xmul(tur, xmul(xtrans(mk(0, 0.1f, -0.55f)), xrot(mk(1, 0, 0), bp)));
                worst = 9; ws = -1;
                for (int t = 0; t < nbarrel; t++) {
                    vec v[3] = {barrel[t].a, barrel[t].b, barrel[t].c};
                    for (int q = 0; q < 3; q++) {
                        int s2 = -1;
                        float dd = nearest(xp(toBody, xp(bx, v[q])), 0.3f, &s2);
                        if (dd < worst) { worst = dd; ws = s2; lastTriAt = lastTri; }
                    }
                }
                if (worst < res[6].worst) { res[6].worst = worst; snprintf(res[6].pose, sizeof res[6].pose, "%s turret %.3f pitch %.0f", pose, turret, bp * 180 / M_PI); res[6].slot = ws; res[6].tri = lastTriAt; }
            }
            // Whaley: ellipsoid body and fins, 0.6 m behind the turret heading, 0.45 m above the turret centre.
            vec centre = xp(tur, mk(0, 0.45f, 0.6f));
            worst = 9; ws = -1;
            for (int i = 0; i < 24; i++)
                for (int j = 0; j < 12; j++) {
                    float th = (float)M_PI * (j + 0.5f) / 12 - (float)M_PI / 2, ph = 2 * (float)M_PI * i / 24;
                    vec u = mk(cosf(th) * cosf(ph), sinf(th), cosf(th) * sinf(ph));
                    vec pts[2] = {add(centre, mk(u.x * 0.36f, u.y * 0.37f, u.z * 0.32f)),
                                  add(centre, add(mk(u.x > 0 ? 0.32f : -0.32f, -0.09f, 0.04f), mk(u.x * 0.14f, u.y * 0.065f, u.z * 0.15f)))};
                    for (int q = 0; q < 2; q++) {
                        int s2 = -1;
                        float dd = nearest(xp(toBody, pts[q]), 0.4f, &s2);
                        if (dd < worst) { worst = dd; ws = s2; lastTriAt = lastTri; }
                    }
                }
            if (worst < res[7].worst) { res[7].worst = worst; snprintf(res[7].pose, sizeof res[7].pose, "%s turret %.3f", pose, turret); res[7].slot = ws; res[7].tri = lastTriAt; }
        }
    }
    fprintf(stderr, "\nclosest clearances over %d hop poses x 8 turret headings (reach-limited at 0.3-0.6 m):\n", combos);
    for (int k = 0; k < 9; k++)
    {
        vec cc = mk(0, 0, 0);
        if (res[k].tri >= 0 && res[k].slot >= 0) { tri *t = &body[res[k].tri]; cc = mul(add(add(t->a, t->b), t->c), 1.0f / 3); }
        fprintf(stderr, "  %-18s %7.3f m  at %s, nearest %s near body (%.2f, %.2f, %.2f)\n", res[k].name, res[k].worst, res[k].pose, res[k].slot >= 0 ? fc_slot_name(res[k].slot) : "(nothing within reach)", cc.x, cc.y, cc.z);
    }
    fprintf(stderr, "service fitting: stages overlap %.3f m or more (at %s); %.3f m or more under the bearing (at %s); the tube's foot "
            "%.3f m or more above the lower ball (at %s); the strut tilts %.1f degrees at most\n", overlapWorst, overlapPose, sleeveRoomWorst,
            sleevePose, tubeRoomWorst, tubePose, tiltWorst);
    return 0;
}
