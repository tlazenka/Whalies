// The Field ride car (chapter 16): body, cabin glass, wings, lamps, outlets and wheels, fitted to the accepted
// chassis. Car-local frame: x right, y up, z aft; the origin is the resting body point (wheel centre height plus
// ride height above the ground). The body rolls and pitches about that point; the wheels, flame driver, delivery
// mount and Whaley do not, so every surface near them is cut around their full motion range (DD-H1).

#include "fc_internal.h"
#include "fc_hood.h"
#include <stdlib.h>

typedef struct {
    const fc_params *p;
    float front, back, side, radius, hub, origin;  // rig, metres; hub and origin are heights above the ground
    float u;                                        // drawing unit: wheelbase / 100
    float travel;                                   // largest rise of a tyre against the shell, metres
    float margin;                                   // clearance kept around every moving surface
    float archA;                                    // half-width of each arch opening
    float lip;                                      // arch lip band
    float well;                                     // inner wall of the wheel wells (top)
    float wellFloor;                                // the centre body's floor half-width
    float cabinFloor;                               // floor inside the open cabin
    float floorY, waist, crown, deck, cowl, nose, noseZ, tailZ, recessZ, cabinFront, cabinBack;
    float pipeSide, pipeHeight, pipeBack;
    float driverX, driverZ, driverY, driverR;
    int fieldFinish;                                // Field livery and fittings for the raylib bake
    int splash;                                     // paint layer on (Field r2) or plain (fit studies)
} car;

/// Height above the ground to car-local y.
static float G(const car *c, float h) { return h - c->origin; }

static void read_car(car *c, const fc_params *p) {
    c->p = p;
    c->front = (float)P(p, "car.wheelFront", 1.1);
    c->back = (float)P(p, "car.wheelBack", 1.1);
    c->side = (float)P(p, "car.wheelSide", 0.78);
    c->radius = (float)P(p, "car.wheelRadius", 0.34);
    c->hub = (float)P(p, "car.wheelHeight", 0.34);
    c->origin = c->hub + (float)P(p, "car.rideHeight", 0.25);
    c->u = (c->front + c->back) / 100;
    // Measured: a single full hop raises one tyre 0.175 m against the shell; pitch adds about 0.02 m at an axle.
    c->travel = (float)P(p, "car.travel", 0.195);
    c->margin = 2 * c->u;
    c->archA = c->radius + c->margin + 0.036f;
    c->lip = 3 * c->u;
    c->well = c->side - (float)P(p, "car.tyreWidth", 0.26) / 2 - 0.09f;
    c->wellFloor = c->well - 0.08f;
    c->floorY = 6 * c->u;
    c->waist = 28 * c->u;
    c->cabinFloor = c->waist - 0.10f;
    c->crown = c->hub + c->travel + c->archA + c->lip + 0.02f;
    c->deck = (float)P(p, "car.deck", 0.88);
    c->cowl = (float)P(p, "car.cowl", 0.72);
    c->nose = (float)P(p, "car.nose", 0.40);
    c->noseZ = -c->front - 28 * c->u;
    c->pipeSide = (float)P(p, "car.pipeSide", 0.4);
    c->pipeHeight = (float)P(p, "car.pipeHeight", 0.32);
    c->pipeBack = (float)P(p, "car.pipeBack", 1.45);
    c->recessZ = c->pipeBack - 0.02f;
    c->tailZ = -c->front + (float)P(p, "car.tailStation", 131) * c->u;
    c->cabinFront = (float)P(p, "car.cabinFront", -0.86);
    c->cabinBack = (float)P(p, "car.cabinBack", 0.45);
    c->driverX = -(float)P(p, "car.driverLeft", 0.35);
    c->driverZ = -(float)P(p, "car.driverForward", 0.2);
    c->driverY = (float)P(p, "car.driverHeight", 1.15);
    c->driverR = (float)P(p, "car.driverRadius", 0.30);
    c->fieldFinish = P(p, "car.fieldFinish", 0) > 0.5;
    c->splash = P(p, "car.paintLayer", 1) > 0.5;
}

// MARK: Side profile

/// The arch opening line above a wheel: straight sides to the full rise, then a half circle (DD-H2).
static float arch_open(const car *c, float dz) {
    float a = c->archA;
    if (fabsf(dz) > a) return -1;
    return c->hub + c->travel + sqrtf(fmaxf(0, a * a - dz * dz));
}

/// Pod underside: the sill, or the arch opening above a wheel.
static float pod_bottom(const car *c, float z, int inside) {
    float sill = c->floorY + 0.06f;
    float dzF = z - (-c->front), dzR = z - c->back;
    if (inside) {
        float y = arch_open(c, fabsf(dzF) <= c->archA ? dzF : dzR);
        return y > 0 ? y : sill;
    }
    return sill;
}

static float bell(float d, float w) {
    float t = clampf(fabsf(d) / w, 0, 1);
    float k = cosf(t * (float)FC_PI / 2);
    return k * k;
}

/// Shoulder line at the pod's outer edge.
static float pod_top(const car *c, float z) {
    float dzF = z + c->front, dzR = z - c->back;
    float yF = c->waist + (c->crown - c->waist) * bell(dzF, c->archA + 0.34f);
    float yR = c->waist + (c->crown + 0.01f - c->waist) * bell(dzR, c->archA + 0.40f);
    float y = fmaxf(yF, yR);
    // Keep a full lip above each opening.
    float oF = arch_open(c, dzF), oR = arch_open(c, dzR);
    if (oF > 0) y = fmaxf(y, oF + c->lip + 0.015f);
    if (oR > 0) y = fmaxf(y, oR + c->lip + 0.015f);
    // Behind the rear crown the shoulder settles onto the deck; the nose falls to its tip.
    if (z > c->back) y = fmaxf(y, c->deck + 0.04f);
    if (z < c->noseZ + 0.35f) {
        float t = clampf((z - c->noseZ) / 0.35f, 0, 1);
        y = fminf(y, lerpf(c->nose + 0.02f, y, smooth01(t)));
    }
    return y;
}

/// Top of the centre body at the well walls: hood, cabin floor, deck.
static float tub_top(const car *c, float z, int behindStep) {
    if (z < c->cabinFront || (z == c->cabinFront && !behindStep)) {
        // Scooped hood: low between the crowns, rising to the cowl.
        float t = clampf((z - c->noseZ) / (c->cabinFront - c->noseZ), 0, 1);
        return lerpf(c->nose, c->cowl, powf(t, 0.75f));
    }
    if (z < c->cabinBack || (z == c->cabinBack && !behindStep)) return c->cabinFloor;
    return c->deck;
}

/// Flank half-width at a height: tucked sill, concave waist, flared lips and broad rear shoulders.
static float flank(const car *c, float z, float y, float yBottom, float yTop) {
    float dzF = z + c->front, dzR = z - c->back;
    float shoulder = 0.90f + 0.05f * bell(dzF, 0.75f) + 0.09f * bell(dzR, 0.85f);
    if (z > c->back) shoulder = fmaxf(shoulder, 0.97f);
    float t = clampf((y - yBottom) / fmaxf(0.02f, yTop - yBottom), 0, 1);
    // Tuck under at the bottom, a concave crease line just below the shoulder, round over at the top.
    float tuck = -0.035f * (1 - smooth01(t * 4));
    float crease = -0.012f * sinf(t * (float)FC_PI) * (1 - bell(dzF, 0.7f)) * (1 - bell(dzR, 0.8f));
    float round = t > 0.82f ? -(t - 0.82f) * (t - 0.82f) * 2.4f : 0;
    // Nose: narrow toward the tip.
    float nose = z < c->noseZ + 0.30f ? -0.18f * powf(1 - clampf((z - c->noseZ) / 0.30f, 0, 1), 1.6f) : 0;
    return shoulder + tuck + crease + round + nose;
}

// MARK: Body

#define MAXS 600

typedef struct { float z; int inside; int behind; } station;

static int stations(const car *c, station *s) {
    int n = 0;
    float z0 = c->noseZ, z1 = c->tailZ;
    float marks[6] = {-c->front - c->archA, -c->front + c->archA, c->back - c->archA, c->back + c->archA, c->cabinFront, c->cabinBack};
    for (float z = z0; z <= z1 + 1e-4f && n < MAXS - 16; z += 0.02f) {
        // Insert the step stations once, in order.
        for (int k = 0; k < 6; k++) {
            float m = marks[k];
            if (m > z - 0.02f + 1e-5f && m <= z + 1e-5f && n < MAXS - 4) {
                if (k < 4) {
                    int enter = (k % 2) == 0;
                    s[n++] = (station){m, !enter, 0};
                    s[n++] = (station){m, enter, 0};
                } else {
                    // A cabin step may fall inside an arch: keep the pod cut there.
                    int in = fabsf(m + c->front) < c->archA || fabsf(m - c->back) < c->archA;
                    s[n++] = (station){m, in, 0};
                    s[n++] = (station){m, in, 1};
                }
            }
        }
        float zz = fminf(z, z1);
        int inside = fabsf(zz + c->front) < c->archA || fabsf(zz - c->back) < c->archA;
        int dup = 0;
        for (int k = 0; k < 6; k++) if (fabsf(marks[k] - zz) < 1e-5f) dup = 1;
        if (!dup) s[n++] = (station){zz, inside, zz > c->cabinBack || zz > c->cabinFront};
    }
    // Fix the step flags: stations past a step carry its later state.
    for (int i = 0; i < n; i++) if (s[i].z != c->cabinFront && s[i].z != c->cabinBack) s[i].behind = 1;
    return n;
}

#define PODN 15

/// One pod section, right side, inner bottom to inner top (counter-clockwise seen from the front).
static void pod_section(const car *c, station st, v3 *out) {
    float z = st.z;
    float yb = pod_bottom(c, z, st.inside), yt = pod_top(c, z);
    float tIn = tub_top(c, z, 1);
    if (z > c->recessZ) tIn = fmaxf(c->deck, tIn);
    float w = c->well;
    float fb = flank(c, z, yb, yb, yt);
    // Lip flare around the openings.
    if (st.inside) fb += 0.012f;
    out[0] = V3(w, G(c, yb), z);
    out[1] = V3(fb - 0.01f, G(c, yb), z);
    int k = 2;
    for (int i = 0; i < 9; i++) {
        float t = (float)i / 8;
        float y = yb + (yt - yb) * t;
        out[k++] = V3(flank(c, z, y, yb, yt), G(c, y), z);
    }
    // Round over the shoulder and run inward; over a wheel the fender's inner edge stays above the opening and its
    // inner wall drops to the centre body's top (the scooped hood between the crowns).
    float xs = out[k - 1].x;
    float edge = fmaxf(tIn, yb + 0.04f);
    out[k++] = V3(xs - 0.07f, G(c, yt + 0.012f), z);
    out[k++] = V3(lerpf(xs - 0.07f, w, 0.55f), G(c, fmaxf(lerpf(yt, edge, 0.5f) + 0.006f, yb + 0.05f)), z);
    out[k++] = V3(w, G(c, edge), z);
    out[k++] = V3(w - 0.0005f, G(c, tIn), z);
}

static void body(car *c, fc_mesh *m) {
    station *st = (station *)malloc(sizeof(station) * MAXS);
    v3 *sec = (v3 *)malloc(sizeof(v3) * MAXS * PODN);
    v3 *left = (v3 *)malloc(sizeof(v3) * MAXS * PODN);
    if (!st || !sec || !left) { free(st); free(sec); free(left); return; }
    int n = stations(c, st);
    if (n < 2) { free(st); free(sec); free(left); return; }
    for (int i = 0; i < n; i++) {
        pod_section(c, st[i], sec + i * PODN);
        for (int j = 0; j < PODN; j++) {
            v3 q = sec[i * PODN + (PODN - 1 - j)];
            left[i * PODN + j] = V3(-q.x, q.y, q.z);
        }
    }
    // The pods: the underside within an arch is the well roof in trim; the rest is paint.
    int slot = FC_SLOT_PAINT;
    loft(m, slot, sec, n, PODN, 0);
    loft(m, slot, left, n, PODN, 0);
    // Re-emit the underside strip (points 0-1) in trim where it roofs a wheel well.
    for (int i = 0; i + 1 < n; i++) {
        if (!(st[i].inside && st[i + 1].inside)) continue;
        v3 a = sec[i * PODN], b = sec[i * PODN + 1], cc = sec[(i + 1) * PODN + 1], d = sec[(i + 1) * PODN];
        a.y -= 0.002f; b.y -= 0.002f; cc.y -= 0.002f; d.y -= 0.002f;
        quad2(m, FC_SLOT_TRIM, a, d, cc, b);
        quad2(m, FC_SLOT_TRIM, V3(-a.x, a.y, a.z), V3(-b.x, b.y, b.z), V3(-cc.x, cc.y, cc.z), V3(-d.x, d.y, d.z));
        // The well's inner wall between the centre body's top and the opening, facing the wheel.
        float t0 = G(c, tub_top(c, st[i].z, st[i].behind)), t1 = G(c, tub_top(c, st[i + 1].z, st[i + 1].behind));
        v3 w0 = V3(c->well + 0.002f, t0, a.z), w1 = V3(c->well + 0.002f, t1, d.z), w2 = V3(c->well + 0.002f, d.y, d.z), w3 = V3(c->well + 0.002f, a.y, a.z);
        if (w3.y > w0.y || w2.y > w1.y) {
            quad(m, FC_SLOT_TRIM, w0, w1, w2, w3, V3(1, 0, 0));
            quad(m, FC_SLOT_TRIM, V3(-w0.x, w0.y, w0.z), V3(-w1.x, w1.y, w1.z), V3(-w2.x, w2.y, w2.z), V3(-w3.x, w3.y, w3.z), V3(-1, 0, 0));
        }
    }
    // End caps of the pods.
    for (int side = 0; side < 2; side++) {
        v3 *s = side ? left : sec;
        for (int e = 0; e < 2; e++) {
            v3 *q = s + (e ? (n - 1) * PODN : 0);
            v2 pts[PODN + 1];
            for (int j = 0; j < PODN; j++) pts[j] = V2(q[j].x, q[j].y);
            frame3 f = frame_identity();
            f.o = V3(0, 0, q[0].z);
            // Front caps face -z, rear caps +z.
            if (e == 0) { f.x = V3(-1, 0, 0); for (int j = 0; j < PODN; j++) pts[j].x = -pts[j].x; f.z = V3(0, 0, -1); }
            polygon(m, FC_SLOT_PAINT, f, pts, PODN);
        }
    }
    // The centre body: sides (trim, seen only through the wells), floor, and the hood, cabin floor and deck.
    for (int i = 0; i + 1 < n; i++) {
        float z0 = st[i].z, z1 = st[i + 1].z;
        if (z0 >= c->recessZ) break;
        if (z1 > c->recessZ) z1 = c->recessZ;
        float h0 = tub_top(c, st[i].z, st[i].behind), h1 = tub_top(c, z1, st[i + 1].behind);
        if (z0 == z1) {
            // A step: the cowl or the bulkhead face across the centre body.
            float lo = fminf(h0, h1), hi = fmaxf(h0, h1);
            if (hi - lo > 1e-4f) quad(m, FC_SLOT_PAINT, V3(-c->well, G(c, lo), z0), V3(c->well, G(c, lo), z0), V3(c->well, G(c, hi), z0), V3(-c->well, G(c, hi), z0), V3(0, 0, h1 > h0 ? -1 : 1));
            continue;
        }
        // Top with a slight crown; the hood carries a shallow scoop toward the cowl.
        int cols = 8;
        for (int j = 0; j < cols; j++) {
            float x0 = -c->well + 2 * c->well * j / cols, x1 = -c->well + 2 * c->well * (j + 1) / cols;
            float s0 = 1 - (x0 / c->well) * (x0 / c->well), s1 = 1 - (x1 / c->well) * (x1 / c->well);
            float dip0 = z0 < c->cabinFront ? -0.025f * s0 : 0.012f * s0, dip1 = z0 < c->cabinFront ? -0.025f * s1 : 0.012f * s1;
            if (z0 >= c->cabinFront && z0 < c->cabinBack) dip0 = dip1 = 0;
            v3 a = V3(x0, G(c, h0) + dip0, z0), b = V3(x1, G(c, h0) + dip1, z0), cc = V3(x1, G(c, h1) + dip1, z1), d = V3(x0, G(c, h1) + dip0, z1);
            int sl = (z0 >= c->cabinFront && z0 < c->cabinBack) ? FC_SLOT_TRIM : FC_SLOT_PAINT;
            quad2(m, sl, a, b, cc, d);
        }
        float wf = c->wellFloor;
        quad(m, FC_SLOT_TRIM, V3(-wf, G(c, c->floorY), z0), V3(wf, G(c, c->floorY), z0), V3(wf, G(c, c->floorY), z1), V3(-wf, G(c, c->floorY), z1), V3(0, -1, 0));
        for (int s = -1; s <= 1; s += 2) {
            float mid = c->floorY + 0.16f;
            v3 a = V3(s * wf, G(c, c->floorY), z0), b = V3(s * wf, G(c, c->floorY), z1), cc = V3(s * c->well, G(c, mid), z1), d = V3(s * c->well, G(c, mid), z0);
            quad(m, FC_SLOT_TRIM, a, b, cc, d, V3((float)s, -0.5f, 0));
            v3 e = V3(s * c->well, G(c, h1), z1), f = V3(s * c->well, G(c, h0), z0);
            if (h0 > mid || h1 > mid) quad(m, FC_SLOT_TRIM, d, cc, e, f, V3((float)s, 0, 0));
        }
    }
    // The rear face between the fins, recessed around both outlets; the nose cap.
    {
        float z = c->recessZ;
        quad(m, FC_SLOT_PAINT, V3(-c->well, G(c, c->floorY), z), V3(c->well, G(c, c->floorY), z), V3(c->well, G(c, c->deck), z), V3(-c->well, G(c, c->deck), z), V3(0, 0, 1));
        // The deck's trailing edge over the recess.
        quad(m, FC_SLOT_PAINT, V3(-c->well, G(c, c->deck), z), V3(c->well, G(c, c->deck), z), V3(c->well, G(c, c->deck), c->tailZ), V3(-c->well, G(c, c->deck), c->tailZ), V3(0, 1, 0));
        quad(m, FC_SLOT_TRIM, V3(-c->well, G(c, c->deck - 0.06f), c->tailZ), V3(c->well, G(c, c->deck - 0.06f), c->tailZ), V3(c->well, G(c, c->deck), c->tailZ), V3(-c->well, G(c, c->deck), c->tailZ), V3(0, 0, 1));
        quad(m, FC_SLOT_TRIM, V3(-c->well, G(c, c->deck - 0.06f), z), V3(c->well, G(c, c->deck - 0.06f), z), V3(c->well, G(c, c->deck - 0.06f), c->tailZ), V3(-c->well, G(c, c->deck - 0.06f), c->tailZ), V3(0, -1, 0));
        // A dark diffuser floor under the recess.
        quad(m, FC_SLOT_TRIM, V3(-c->well, G(c, c->floorY), z), V3(-c->well, G(c, c->floorY), c->tailZ), V3(c->well, G(c, c->floorY), c->tailZ), V3(c->well, G(c, c->floorY), z), V3(0, 1, 0));
        float zn = c->noseZ;
        float hn = tub_top(c, zn, 1);
        quad(m, FC_SLOT_PAINT, V3(c->well, G(c, c->floorY), zn), V3(-c->well, G(c, c->floorY), zn), V3(-c->well, G(c, hn), zn), V3(c->well, G(c, hn), zn), V3(0, 0, -1));
    }
    free(st); free(sec); free(left);
}

// MARK: Cabin, wings, lamps, outlets and trim

/// Height of the pod's top surface at a lateral position (for parts standing on the fenders).
static float pod_surface(const car *c, float z, float x) {
    station st = {z, fabsf(z + c->front) < c->archA || fabsf(z - c->back) < c->archA, 1};
    v3 sec[PODN];
    pod_section(c, st, sec);
    x = fabsf(x);
    // The top runs from the last flank point inward; find the segment spanning x.
    for (int k = 10; k + 1 < PODN; k++) {
        v3 a = sec[k], b = sec[k + 1];
        if ((x <= a.x && x >= b.x) || (x >= a.x && x <= b.x)) {
            float t = fabsf(b.x - a.x) > 1e-5f ? (x - a.x) / (b.x - a.x) : 0;
            return lerpf(a.y, b.y, t) + c->origin;
        }
    }
    return sec[PODN - 1].y + c->origin;
}

static void cabin(car *c, fc_mesh *m) {
    // A wrapped windscreen and short side panes on a thin seal; the crown stays open over the driver (DD-H3).
    float zf = c->cabinFront + 0.02f;
    float yTop = (float)P(c->p, "car.screenTop", 1.12), yCorner = (float)P(c->p, "car.screenCorner", 1.00);
    float baseHalf = c->well - 0.04f, topHalf = (float)P(c->p, "car.cabinHalf", 0.70);
    float zTop = (float)P(c->p, "car.screenTopZ", -0.58);
    int cols = 12;
    v3 lo[13], hi[13];
    for (int j = 0; j <= cols; j++) {
        float u = -1 + 2.0f * j / cols;
        float bow = 0.08f * (1 - u * u);
        lo[j] = V3(u * baseHalf, G(c, c->cowl + 0.005f), zf - bow);
        hi[j] = V3(u * topHalf, G(c, lerpf(yCorner, yTop, 1 - u * u)), zTop - bow * 0.6f + 0.06f * u * u);
    }
    for (int j = 0; j < cols; j++) {
        quad2(m, FC_SLOT_GLAZING, lo[j], lo[j + 1], hi[j + 1], hi[j]);
        tube(m, FC_SLOT_TRIM, hi[j], hi[j + 1], 0.014f, 0.014f, 5, 0);
        tube(m, FC_SLOT_TRIM, lo[j], lo[j + 1], 0.012f, 0.012f, 5, 0);
    }
    // Side panes: from the screen's top corner back over the fender, top edge falling toward the deck; the foot
    // follows the fender surface so no glass or seal hangs over a wheel opening.
    float paneX = (float)P(c->p, "car.paneHalf", 0.76), paneTop = (float)P(c->p, "car.paneTop", 0.93);
    float zA = -c->front + c->archA + 0.05f, zB = (float)P(c->p, "car.paneBack", 0.14);
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        v3 corner = sgn < 0 ? hi[0] : hi[cols], foot = sgn < 0 ? lo[0] : lo[cols];
        // A-post: screen side edge from the cowl to the top corner.
        tube(m, FC_SLOT_TRIM, foot, corner, 0.018f, 0.018f, 5, 0);
        const int n = 8;
        v3 bottom[9], top[9];
        for (int k = 0; k <= n; k++) {
            float t = (float)k / n;
            float z = lerpf(zA, zB, t);
            float yb = pod_surface(c, z, paneX) + 0.004f;
            float yt = lerpf(corner.y + c->origin - 0.02f, paneTop, smooth01(t * 2.2f));
            yt = lerpf(yt, yb + 0.05f, smooth01((t - 0.65f) / 0.35f));
            bottom[k] = V3(sgn * paneX, G(c, yb), z);
            top[k] = V3(sgn * (paneX - 0.03f), G(c, fmaxf(yt, yb + 0.02f)), z);
        }
        for (int k = 0; k < n; k++) {
            quad2(m, FC_SLOT_GLAZING, bottom[k], bottom[k + 1], top[k + 1], top[k]);
            tube(m, FC_SLOT_TRIM, top[k], top[k + 1], 0.013f, 0.013f, 5, 0);
        }
        // Close the gap between the A-post and the pane's leading edge with a small fixed light.
        tri(m, FC_SLOT_GLAZING, foot, corner, top[0]);
        tri(m, FC_SLOT_GLAZING, foot, top[0], bottom[0]);
        tube(m, FC_SLOT_TRIM, corner, top[0], 0.013f, 0.013f, 5, 0);
    }
    // The driver's bucket: a collar just below the flame's base, and a low back clear of it.
    {
        float base = c->driverY - c->driverR;
        float rim = base - (float)P(c->p, "car.cupDrop", 0.075) - c->cabinFloor;
        v2 prof[6] = {V2(0.18f, 0.0f), V2(0.24f, 0.06f), V2(0.24f, rim - 0.03f), V2(0.22f, rim), V2(0.18f, rim - 0.005f), V2(0.16f, rim - 0.05f)};
        frame3 f = frame_identity();
        f.o = V3(c->driverX, G(c, c->cabinFloor), c->driverZ);
        lathe(m, FC_SLOT_TRIM, f, prof, 6, 20, 0, (float)FC_TAU);
        // The second seat stays empty: a low cushion on the right.
        v2 cushion[4] = {V2(0.18f, 0.0f), V2(0.20f, 0.08f), V2(0.15f, 0.13f), V2(0.0f, 0.14f)};
        f.o = V3(-c->driverX + 0.05f, G(c, c->cabinFloor), c->driverZ);
        lathe(m, FC_SLOT_TRIM, f, cushion, 4, 16, 0, (float)FC_TAU);
    }
    // The race the mount's base turns over: a dark ring on the cabin floor (the base itself belongs to the mount).
    {
        v2 race[4] = {V2(0.16f, 0.0f), V2(0.16f, 0.008f), V2(0.10f, 0.008f), V2(0.10f, 0.0f)};
        frame3 f = frame_identity();
        f.o = V3(0, G(c, c->cabinFloor) + 0.002f, 0);
        lathe(m, FC_SLOT_RECESS, f, race, 4, 24, 0, (float)FC_TAU);
    }
}

static void wings(car *c, fc_mesh *m) {
    // Front wing: the nose's leading edge folds down into a shallow full-width blade with turned-up tips
    // inside the tyre span.
    float span = c->side + 0.06f;
    float zl = c->noseZ - 0.06f, zr = c->noseZ + 0.14f, y = 0.17f;
    for (int s = 0; s < 2; s++) {
        float yy = y + s * 0.035f;
        v3 a = V3(-span, G(c, yy), zl + s * 0.02f), b = V3(span, G(c, yy), zl + s * 0.02f), cc = V3(span, G(c, yy + 0.02f), zr), d = V3(-span, G(c, yy + 0.02f), zr);
        quad2(m, FC_SLOT_PAINT, a, b, cc, d);
        quad2(m, FC_SLOT_PAINT, d, cc, b, a);
    }
    for (int s = -1; s <= 1; s += 2) {
        v2 plate[5] = {V2(zl - 0.02f, y - 0.01f), V2(zr + 0.01f, y - 0.01f), V2(zr + 0.01f, y + 0.08f), V2(zr - 0.06f, y + 0.20f), V2(zl + 0.04f, y + 0.12f)};
        frame3 f;
        f.o = V3(s * span, G(c, 0), 0);
        f.x = V3(0, 0, 1); f.y = V3(0, 1, 0); f.z = V3((float)s, 0, 0);
        if (s < 0) { f.x = V3(0, 0, -1); for (int k = 0; k < 5; k++) plate[k].x = -plate[k].x; }
        prism(m, FC_SLOT_PAINT, f, plate, 5, 0.02f);
    }
    // The fold from the nose down to the blade.
    float hn = tub_top(c, c->noseZ, 1);
    quad(m, FC_SLOT_PAINT, V3(-c->well * 0.9f, G(c, y + 0.04f), zl + 0.03f), V3(c->well * 0.9f, G(c, y + 0.04f), zl + 0.03f), V3(c->well * 0.9f, G(c, hn - 0.04f), c->noseZ + 0.01f), V3(-c->well * 0.9f, G(c, hn - 0.04f), c->noseZ + 0.01f), V3(0, 0.3f, -1));
    // Rear wing: a narrow blade on two short feet over the deck, a clear gap below it.
    float wy = c->deck + (float)P(c->p, "car.wingGap", 0.20), wz0 = c->recessZ - 0.24f, wz1 = c->tailZ + 0.02f, ws = 0.86f;
    v2 foil[6] = {V2(0.0f, 0.0f), V2(0.06f, 0.035f), V2(0.18f, 0.045f), V2(wz1 - wz0, 0.03f), V2(wz1 - wz0, 0.0f), V2(0.12f, -0.01f)};
    for (int k = 0; k < 6; k++) foil[k].y += 0;
    frame3 f;
    f.o = V3(ws, G(c, wy), wz0);
    f.x = V3(0, 0, 1); f.y = V3(0, 1, 0); f.z = V3(-1, 0, 0);
    prism(m, FC_SLOT_PAINT, f, foil, 6, 2 * ws);
    for (int s = -1; s <= 1; s += 2) {
        // End plates and feet.
        v2 plate[4] = {V2(-0.02f, -0.06f), V2(wz1 - wz0 + 0.02f, -0.06f), V2(wz1 - wz0 + 0.02f, 0.10f), V2(0.02f, 0.06f)};
        frame3 g;
        g.o = V3(s * (ws + 0.012f), G(c, wy), wz0);
        g.x = V3(0, 0, 1); g.y = V3(0, 1, 0); g.z = V3((float)s, 0, 0);
        if (s < 0) { g.x = V3(0, 0, -1); for (int k = 0; k < 4; k++) plate[k].x = -plate[k].x; }
        prism(m, FC_SLOT_PAINT, g, plate, 4, 0.016f);
        v3 f0 = V3(s * 0.32f, G(c, c->deck), wz0 + 0.12f), f1 = V3(s * 0.32f, G(c, wy), wz0 + 0.10f);
        beam(m, FC_SLOT_TRIM, f0, f1, 0.035f, 0.09f, V3(0, 0, 1));
    }
}

static void details(car *c, fc_mesh *m) {
    // Front lamp strips wrapping each nose corner: across the front face, round the corner, back along the side to
    // just ahead of the arch.
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        float zEnd = -c->front - c->archA - 0.035f, y0 = c->nose - 0.035f;
        v3 path[10];
        int np = 0;
        for (int k = 0; k < 4; k++) {
            float t = (float)k / 3;
            float z = c->noseZ + 0.01f;
            float x = lerpf(0.42f, 0.70f, t);
            path[np++] = V3(sgn * x, G(c, y0 + 0.01f * t), z - 0.003f);
        }
        for (int k = 0; k < 6; k++) {
            float t = (float)(k + 1) / 6;
            float z = lerpf(c->noseZ + 0.02f, zEnd, t);
            float y = y0 + 0.01f + 0.05f * t;
            float x = flank(c, z, y, c->floorY + 0.06f, pod_top(c, z)) + 0.004f;
            path[np++] = V3(sgn * lerpf(0.74f, x, smooth01(t * 2.5f)), G(c, y), z);
        }
        for (int k = 0; k + 1 < np; k++) {
            v3 a = path[k], b = path[k + 1];
            v3 o = k < 3 ? V3(0, 0, -0.003f) : V3(sgn * 0.003f, 0, 0);
            quad2(m, FC_SLOT_TRIM, add(a, V3(0, -0.024f, 0)), add(b, V3(0, -0.024f, 0)), add(b, V3(0, 0.024f, 0)), add(a, V3(0, 0.024f, 0)));
            quad2(m, FC_SLOT_LAMP, add(add(a, o), V3(0, -0.012f, 0)), add(add(b, o), V3(0, -0.012f, 0)), add(add(b, o), V3(0, 0.012f, 0)), add(add(a, o), V3(0, 0.012f, 0)));
        }
    }
    // Two short horizontal lenses stacked at each rear corner.
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 2; k++) {
            float y = c->deck - 0.10f - 0.075f * k;
            v3 cc = V3(s * 0.80f, G(c, y), c->tailZ + 0.004f);
            box(m, FC_SLOT_TRIM, cc, V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1), 0.13f, 0.03f, 0.004f);
            box(m, FC_SLOT_LAMP_REAR, add(cc, V3(0, 0, 0.004f)), V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1), 0.115f, 0.019f, 0.003f);
        }
    }
    // Outlet bezels seated around both emission points.
    for (int s = -1; s <= 1; s += 2) {
        v2 ring[5] = {V2(0.085f, -0.02f), V2(0.085f, 0.012f), V2(0.075f, 0.022f), V2(0.055f, 0.022f), V2(0.05f, 0.0f)};
        frame3 f;
        f.o = V3(s * c->pipeSide, G(c, c->pipeHeight), c->recessZ);
        f.x = V3(1, 0, 0); f.y = V3(0, 0, 1); f.z = V3(0, -1, 0);
        if (c->fieldFinish) {
            // The original throat fell behind the solid rear panel. Start inside the
            // fascia, preserve the lip at the emitter, then turn inward to a dark bore.
            v2 bore[] = {V2(0.053f, 0.014f), V2(0, 0.009f)};
            ring[4] = bore[0];
            lathe(m, FC_SLOT_RIM, f, ring, 5, 18, 0, (float)FC_TAU);
            lathe(m, FC_SLOT_RECESS, f, bore, 2, 18, 0, (float)FC_TAU);
            continue;
        }
        lathe(m, FC_SLOT_RIM, f, ring, 5, 18, 0, (float)FC_TAU);
        v2 throat[2] = {V2(0.05f, 0.0f), V2(0.05f, -0.06f)};
        lathe(m, FC_SLOT_RECESS, f, throat, 2, 14, 0, (float)FC_TAU);
        v2 back[2] = {V2(0.0f, -0.06f), V2(0.05f, -0.06f)};
        lathe(m, FC_SLOT_RECESS, f, back, 2, 14, 0, (float)FC_TAU);
    }
    // Lower sill between the arches.
    for (int s = -1; s <= 1; s += 2) {
        float z0 = -c->front + c->archA + 0.02f, z1 = c->back - c->archA - 0.02f;
        float y = c->floorY + 0.06f;
        float x0 = flank(c, z0, y, y, pod_top(c, z0)), x1 = flank(c, z1, y, y, pod_top(c, z1));
        quad2(m, FC_SLOT_TRIM, V3(s * (x0 + 0.003f), G(c, y), z0), V3(s * (x1 + 0.003f), G(c, y), z1), V3(s * (x1 + 0.003f), G(c, y + 0.07f), z1), V3(s * (x0 + 0.003f), G(c, y + 0.07f), z0));
        if (s > 0) {
            // keep winding outward on the right
        }
    }
}


// MARK: Panel artwork (chapter 16; DD-H4)

typedef struct { float a0, a1, b0, b1, ra, rb; } stroke;  // a 2D capsule: (a0, a1) to (b0, b1), radii ra to rb

// Two unequal original splashes, drawn as strokes in three projections so each contour registers across panels:
// side view (z, ground height) on the fenders and flanks, top view (x, z) on the hood and deck, rear view (x, ground
// height) on the tail. Left: from the front wing over the arch onto the hood, forking at the hood seam, the longer
// fork running down the flank to a rounded point before the rear wheel. Right: a pool at the tail rolled across the
// rear crown with three unequal fingers forward; the right front quarter stays clear for the insignia.
static const stroke left_side[] = {
    {-1.72f, 0.24f, -1.34f, 0.84f, 0.09f, 0.14f},
    {-1.34f, 0.84f, -0.80f, 0.90f, 0.14f, 0.13f},
    {-0.80f, 0.90f, -0.12f, 0.60f, 0.13f, 0.08f},
    {-0.12f, 0.60f, 0.40f, 0.44f, 0.08f, 0.028f},
};
static const stroke left_top[] = {
    {-0.80f, -1.20f, -0.42f, -1.02f, 0.16f, 0.13f},
    {-0.42f, -1.02f, -0.12f, -0.90f, 0.12f, 0.045f},
};
static const stroke right_side[] = {
    {1.80f, 0.70f, 1.80f, 0.70f, 0.30f, 0.30f},
    {1.70f, 0.80f, 1.12f, 1.02f, 0.26f, 0.20f},
    {1.12f, 1.00f, 0.84f, 0.60f, 0.20f, 0.15f},
    {0.86f, 0.62f, 0.02f, 0.60f, 0.10f, 0.032f},
    {0.80f, 0.46f, 0.30f, 0.45f, 0.09f, 0.028f},
    {0.76f, 0.30f, -0.20f, 0.30f, 0.08f, 0.026f},
};
static const stroke right_top[] = {{0.56f, 1.76f, 0.56f, 1.76f, 0.30f, 0.30f}};
static const stroke right_rear[] = {{0.62f, 0.74f, 0.62f, 0.74f, 0.30f, 0.30f}};

static float stroke_field(float u, float v, const stroke *k) {
    float dx = k->b0 - k->a0, dy = k->b1 - k->a1;
    float t = clampf(((u - k->a0) * dx + (v - k->a1) * dy) / fmaxf(1e-6f, dx * dx + dy * dy), 0, 1);
    float qx = k->a0 + dx * t - u, qy = k->a1 + dy * t - v;
    return lerpf(k->ra, k->rb, t) - sqrtf(qx * qx + qy * qy);
}

static float strokes(float u, float v, const stroke *list, size_t n) {
    float f = -1;
    for (size_t i = 0; i < n; i++) f = fmaxf(f, stroke_field(u, v, &list[i]));
    return f;
}

/// Positive inside the accent splashes, in car-local coordinates. A faint ripple makes the edge read as poured.
static float splash_field(v3 p, const void *ctx) {
    const car *c = (const car *)ctx;
    float h = p.y + c->origin;   // ground height
    float f = -1;
    int left = p.x < 0, pods = fabsf(p.x) > c->well - 0.03f, tail = p.z > c->recessZ - 0.01f;
    if (left) {
        if (pods) f = fmaxf(f, strokes(p.z, h, left_side, sizeof left_side / sizeof left_side[0]));
        else f = fmaxf(f, strokes(p.x, p.z, left_top, sizeof left_top / sizeof left_top[0]));
    } else {
        if (pods) f = fmaxf(f, strokes(p.z, h, right_side, sizeof right_side / sizeof right_side[0]));
        else f = fmaxf(f, strokes(p.x, p.z, right_top, sizeof right_top / sizeof right_top[0]));
        if (tail) f = fmaxf(f, strokes(p.x, h, right_rear, 1));
    }
    return f + 0.006f * sinf(p.z * 29.0f + h * 17.0f) * sinf(p.x * 23.0f + p.z * 11.0f);
}

/// Height of the centre body's top at (x, z), including the hood's scoop.
static float hood_y(const car *c, float x, float z) {
    float h = tub_top(c, z, 1);
    float u = clampf(x / c->well, -1, 1), s = 1 - u * u;
    if (z < c->cabinFront) h -= 0.025f * s;
    else if (z >= c->cabinBack) h += 0.012f * s;
    return h;
}

/// A decal point on the body's top (hood, cabin floor, deck or fender) or on a flank, lifted off the paint.
static v3 on_top(const car *c, float x, float z, float lift) {
    float y = fabsf(x) < c->well ? hood_y(c, x, z) : pod_surface(c, z, x);
    return V3(x, G(c, y + lift), z);
}
static v3 on_flank(const car *c, int sgn, float z, float y, float lift) {
    float yb = pod_bottom(c, z, fabsf(z + c->front) < c->archA || fabsf(z - c->back) < c->archA), yt = pod_top(c, z);
    return V3(sgn * (flank(c, z, y, yb, yt) + lift), G(c, y), z);
}

/// A thin painted line along the body (panel seams), as quads lifted just off the surface.
static void seam_top(const car *c, fc_mesh *m, float z, float x0, float x1) {
    int n = 12;
    for (int i = 0; i < n; i++) {
        float a = lerpf(x0, x1, (float)i / n), b = lerpf(x0, x1, (float)(i + 1) / n);
        quad(m, FC_SLOT_SEAM, on_top(c, a, z - 0.004f, 0.0025f), on_top(c, b, z - 0.004f, 0.0025f), on_top(c, b, z + 0.004f, 0.0025f),
             on_top(c, a, z + 0.004f, 0.0025f), V3(0, 1, 0));
    }
}
static void seam_flank(const car *c, fc_mesh *m, int sgn, float z, float y0, float y1) {
    int n = 8;
    for (int i = 0; i < n; i++) {
        float a = lerpf(y0, y1, (float)i / n), b = lerpf(y0, y1, (float)(i + 1) / n);
        quad(m, FC_SLOT_SEAM, on_flank(c, sgn, z - 0.004f, a, 0.0025f), on_flank(c, sgn, z + 0.004f, a, 0.0025f),
             on_flank(c, sgn, z + 0.004f, b, 0.0025f), on_flank(c, sgn, z - 0.004f, b, 0.0025f), V3((float)sgn, 0, 0));
    }
}

/// The car's own insignia, distinct from both team marks: a squat accent oval with three rising, offset terraces
/// carved into its lower edge in main paint and a narrow crescent cut along its upper rim. `place` maps decal
/// coordinates (u across, v up the mark, metres) to the body; the crescent is fine detail for close views only.
typedef v3 (*placer)(const car *c, float u, float v, float lift);

/// The outward normal of a placer's surface, from its own mapping.
static v3 placer_normal(const car *c, placer place, float u, float v) {
    v3 o = place(c, u, v, 0), lifted = place(c, u, v, 0.01f);
    return norm(sub(lifted, o));
}

static v3 place_hood(const car *c, float u, float v, float lift) {
    // Right front fender's inner shoulder, the mark's "up" pointing toward the car's centre line.
    return on_top(c, 0.73f - v, -0.98f + u, lift);
}
static v3 place_tail(const car *c, float u, float v, float lift) {
    return V3(u, G(c, c->deck - 0.15f + v), c->recessZ + lift);
}

static void insignia(const car *c, fc_mesh *m, placer place, float scale, int detail) {
    float a = 0.13f * scale, b = 0.085f * scale;
    if (!detail) {
        // The oval: a polar grid so every vertex follows the surface.
        int rings = 4, segs = 32;
        for (int r = 0; r < rings; r++)
            for (int k = 0; k < segs; k++) {
                float r0 = (float)r / rings, r1 = (float)(r + 1) / rings;
                float t0 = (float)FC_TAU * k / segs, t1 = (float)FC_TAU * (k + 1) / segs;
                v3 p00 = place(c, a * r0 * cosf(t0), b * r0 * sinf(t0), 0.003f), p01 = place(c, a * r0 * cosf(t1), b * r0 * sinf(t1), 0.003f);
                v3 p10 = place(c, a * r1 * cosf(t0), b * r1 * sinf(t0), 0.003f), p11 = place(c, a * r1 * cosf(t1), b * r1 * sinf(t1), 0.003f);
                v3 n = placer_normal(c, place, a * r1 * cosf(t0), b * r1 * sinf(t0));
                if (r == 0) tri_n(m, FC_SLOT_SPLASH, p00, p10, p11, n);
                else quad(m, FC_SLOT_SPLASH, p00, p10, p11, p01, n);
            }
        // Three rising, offset terraces carved into the lower edge (main paint over the accent).
        for (int k = 0; k < 3; k++) {
            float u0 = (-0.62f + 0.42f * k) * a, u1 = u0 + 0.36f * a;
            float top = (-0.70f + 0.17f * k) * b, bottom = -1.15f * b;
            float shift = 0.04f * a * k;
            v3 q0 = place(c, u0 + shift, bottom, 0.0045f), q1 = place(c, u1 + shift, bottom, 0.0045f);
            v3 q2 = place(c, u1 + shift, top, 0.0045f), q3 = place(c, u0 + shift, top, 0.0045f);
            quad(m, FC_SLOT_PAINT, q0, q1, q2, q3, placer_normal(c, place, u0 + shift, (top + bottom) / 2));
        }
        return;
    }
    // Crescent along the upper rim, between two offset arcs.
    int segs = 20;
    for (int k = 0; k < segs; k++) {
        float t0 = (float)FC_PI * (0.18f + 0.64f * k / segs), t1 = (float)FC_PI * (0.18f + 0.64f * (k + 1) / segs);
        float w0 = 0.16f * sinf((t0 - 0.18f * (float)FC_PI) / 0.64f), w1 = 0.16f * sinf((t1 - 0.18f * (float)FC_PI) / 0.64f);
        v3 o0 = place(c, 0.90f * a * cosf(t0), 0.90f * b * sinf(t0), 0.0045f), o1 = place(c, 0.90f * a * cosf(t1), 0.90f * b * sinf(t1), 0.0045f);
        v3 i0 = place(c, (0.90f - w0) * a * cosf(t0), (0.90f - w0) * b * sinf(t0) - 0.02f * b, 0.0045f);
        v3 i1 = place(c, (0.90f - w1) * a * cosf(t1), (0.90f - w1) * b * sinf(t1) - 0.02f * b, 0.0045f);
        quad(m, FC_SLOT_PAINT, i0, i1, o1, o0, placer_normal(c, place, 0.9f * a * cosf(t0), 0.9f * b * sinf(t0)));
    }
}

/// Two detached drops above the long fork's tip (fine detail).
static void drops(const car *c, fc_mesh *m) {
    float at[2][3] = {{0.50f, 0.52f, 0.030f}, {0.58f, 0.59f, 0.021f}};
    for (int d = 0; d < 2; d++) {
        int segs = 16;
        v3 centre = on_flank(c, -1, at[d][0], at[d][1], 0.003f);
        for (int k = 0; k < segs; k++) {
            float t0 = (float)FC_TAU * k / segs, t1 = (float)FC_TAU * (k + 1) / segs, r = at[d][2];
            v3 p0 = on_flank(c, -1, at[d][0] + r * cosf(t0), at[d][1] + r * 1.15f * sinf(t0), 0.003f);
            v3 p1 = on_flank(c, -1, at[d][0] + r * cosf(t1), at[d][1] + r * 1.15f * sinf(t1), 0.003f);
            tri_n(m, FC_SLOT_SPLASH, centre, p0, p1, V3(-1, 0, 0));
        }
    }
}

static void artwork(car *c, fc_mesh *m) {
    if (c->splash) mesh_split_slot(m, FC_SLOT_PAINT, FC_SLOT_SPLASH, splash_field, c);
    // Panel seams the paint registers across: hood to cowl, doors, deck lid.
    seam_top(c, m, c->cabinFront - 0.04f, -c->well + 0.03f, c->well - 0.03f);
    seam_top(c, m, c->cabinBack + 0.08f, -c->well + 0.03f, c->well - 0.03f);
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        float z0 = -c->front + c->archA + 0.10f, z1 = c->back - c->archA - 0.10f;
        seam_flank(c, m, sgn, z0, c->floorY + 0.16f, c->waist - 0.02f);
        seam_flank(c, m, sgn, z1, c->floorY + 0.16f, c->waist - 0.02f);
    }
    if (c->splash) {
        insignia(c, m, place_hood, 1.0f, 0);
        insignia(c, m, place_tail, 0.8f, 0);
    }
}

// Keep the paint on the folded foil, including the small vertical return at its trailing edge.
static void wing_band(const car *c, fc_mesh *m, int slot, float a, float b, float sweep) {
    const float foil0 = c->recessZ - 0.24f, foil1 = c->tailZ + 0.02f;
    const float z[] = {foil0, foil0 + 0.06f, foil0 + 0.18f, foil1};
    const float foil = c->deck + (float)P(c->p, "car.wingGap", 0.20);
    const float y[] = {foil, foil + 0.035f, foil + 0.045f, foil + 0.03f};
    for (int j = 1; j < 4; j++) {
        float h0 = G(c, y[j - 1] + 0.003f), h1 = G(c, y[j] + 0.003f);
        float d0 = sweep * (z[j - 1] - foil0), d1 = sweep * (z[j] - foil0);
        quad(m, slot, V3(a + d0, h0, z[j - 1]), V3(b + d0, h0, z[j - 1]),
             V3(b + d1, h1, z[j]), V3(a + d1, h1, z[j]), V3(0, 1, 0));
    }
    float d = sweep * (foil1 - foil0);
    quad(m, slot, V3(a + d, G(c, foil), foil1 + 0.003f), V3(b + d, G(c, foil), foil1 + 0.003f),
         V3(b + d, G(c, y[3]), foil1 + 0.003f), V3(a + d, G(c, y[3]), foil1 + 0.003f), V3(0, 0, 1));
}

// Field's racing colours sit on the shell. The foil and the hood share a pair of navy stripes edged in ivory.
static void race_stripes(const car *c, fc_mesh *m) {
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 2; k++) {
            int slot = k ? FC_SLOT_LAMP : FC_SLOT_TRIM;
            float a = s * (k ? 0.175f : 0.025f), b = s * (k ? 0.205f : 0.175f);
            v3 up = V3(0, 1, 0);
            wing_band(c, m, slot, a, b, 0);
            // Match the first 2 cm of the shell. A longer chord sinks through the curve above the grille.
            float z0 = c->noseZ, start = z0 + 0.02f, end = c->cabinFront - 0.046f;
            for (int j = 0; j <= 16; j++) {
                float z1 = lerpf(start, end, j / 16.0f);
                quad(m, slot, on_top(c, a, z0, 0.004f), on_top(c, b, z0, 0.004f),
                     on_top(c, b, z1, 0.004f), on_top(c, a, z1, 0.004f), up);
                z0 = z1;
            }
        }
        // A rising rocker stripe between the arches.
        float startZ = -c->front + c->archA + 0.05f, endZ = c->back - c->archA - 0.04f;
        for (int i = 0; i < 20; i++) {
            float t0 = i / 20.0f, t1 = (i + 1) / 20.0f;
            float z0 = lerpf(startZ, endZ, t0), z1 = lerpf(startZ, endZ, t1);
            float h0 = 0.303f + 0.133f * t0 * t0, h1 = 0.303f + 0.133f * t1 * t1;
            v3 a = on_flank(c, s, z0, h0, 0.006f), b = on_flank(c, s, z1, h1, 0.006f);
            v3 out = V3((float)s, 0, 0);
            // Follow the sill's tuck instead of cutting across it with a single chord.
            v3 lower0 = a, lower1 = b;
            for (int k = 1; k <= 4; k++) {
                v3 p0 = on_flank(c, s, z0, lerpf(h0, 0.25f, k / 4.0f), 0.008f);
                v3 p1 = on_flank(c, s, z1, lerpf(h1, 0.25f, k / 4.0f), 0.008f);
                quad(m, FC_SLOT_TRIM, p0, p1, lower1, lower0, out);
                lower0 = p0;
                lower1 = p1;
            }
            quad(m, FC_SLOT_LAMP, a, b, on_flank(c, s, z1, h1 + 0.025f, 0.006f), on_flank(c, s, z0, h0 + 0.025f, 0.006f), out);
        }
    }
}

// The graphic reads upright from the grille. Follow the scoop just above the 4 mm racing stripes.
static void hood_graffiti(const car *c, fc_mesh *m) {
    static const struct {
        int slot;
        const uint16_t (*triangles)[6];
        size_t count;
    } inks[] = {
#define INK(slot, data) {slot, data, sizeof(data) / sizeof((data)[0])}
        INK(FC_SLOT_HOOD_BLACK, hood_black), INK(FC_SLOT_HOOD_GOLD, hood_gold),
        INK(FC_SLOT_HOOD_GREEN, hood_green), INK(FC_SLOT_HOOD_WHITE, hood_white),
        INK(FC_SLOT_HOOD_CYAN, hood_cyan), INK(FC_SLOT_HOOD_RED, hood_red),
#undef INK
    };
    float back = c->cabinFront - 0.071f, front = c->noseZ + 0.052f;
    // Scale across the paint by the sloping length of the hood, leaving the two fenders clear.
    float width = fminf(1.8f * c->well, hypotf(back - front, hood_y(c, 0, back) - hood_y(c, 0, front)) * (1263.0f / 1246));
    for (size_t i = 0; i < sizeof inks / sizeof inks[0]; i++) {
        for (size_t t = 0; t < inks[i].count; t++) {
            const uint16_t *uv = inks[i].triangles[t];
            v3 v[3];
            for (int j = 0; j < 3; j++) {
                float x = (0.5f - uv[2 * j] / (4.0f * 1263)) * width;
                float z = lerpf(back, front, uv[2 * j + 1] / (4.0f * 1246));
                v[j] = on_top(c, x, z, 0.008f);
            }
            tri_n(m, inks[i].slot, v[0], v[1], v[2], V3(0, 1, 0));
        }
    }
}

// A pressed fascia with clipped corners. Local +z always faces the spectator.
static void fascia(fc_mesh *m, int slot, frame3 f, float w, float h, float clip, float depth) {
    v2 rim[8] = {V2(-w + clip, -h), V2(w - clip, -h), V2(w, -h + clip), V2(w, h - clip),
                 V2(w - clip, h), V2(-w + clip, h), V2(-w, h - clip), V2(-w, -h + clip)};
    prism(m, slot, f, rim, 8, depth);
}

static void field_car(const car *c, fc_mesh *m) {
    race_stripes(c, m);
    hood_graffiti(c, m);
    // Recessed rear panel. Keep the existing oval badge just beneath the lip of the deck.
    frame3 rear = frame_identity();
    rear.o = V3(0, G(c, c->pipeHeight + 0.080f), c->recessZ);
    fascia(m, FC_SLOT_TRIM, rear, c->well - 0.018f, 0.217f, 0.065f, 0.005f);
    frame3 vent = rear;
    vent.o = add(rear.o, V3(0, -0.080f, 0.005f));
    fascia(m, FC_SLOT_RECESS, vent, 0.245f, 0.084f, 0.038f, 0.006f);
    for (int i = -1; i <= 1; i++) {
        v3 bar = add(vent.o, V3(0, i * 0.046f, 0.008f));
        box(m, FC_SLOT_TRIM, bar, rear.x, rear.y, rear.z, 0.202f, 0.012f, 0.007f);
    }
    frame3 front = {V3(0, G(c, c->nose - 0.109f), c->noseZ - 0.026f), V3(-1, 0, 0), V3(0, 1, 0), V3(0, 0, -1)};
    fascia(m, FC_SLOT_TRIM, front, 0.458f, 0.078f, 0.057f, 0.016f);
    for (int j = -1; j <= 1; j += 2) {
        v3 rail = add(front.o, V3(0, j * 0.023f, -0.017f));
        box(m, FC_SLOT_RECESS, rail, front.x, front.y, front.z, 0.375f, 0.009f, 0.005f);
    }
    for (int s = -1; s <= 1; s += 2) {
        // Close the exposed inner arch where the centre tub ends short of the tail.
        float wall = s * (c->well + 0.003f);
        float lo = G(c, c->floorY), hi = G(c, c->deck - 0.012f);
        quad2(m, FC_SLOT_TRIM, V3(wall, lo, c->recessZ), V3(wall, lo, c->tailZ),
              V3(wall, hi, c->tailZ), V3(wall, hi, c->recessZ));
        // Ivory bezels frame the original stacked ruby lenses.
        frame3 lamp = rear;
        lamp.o = V3(s * 0.80f, G(c, c->deck - 0.1375f), c->tailZ - 0.003f);
        fascia(m, FC_SLOT_LAMP, lamp, 0.147f, 0.085f, 0.016f, 0.006f);
        lamp = front;
        lamp.o = V3(s * 0.576f, G(c, c->nose - 0.053f), c->noseZ + 0.004f);
        fascia(m, FC_SLOT_TRIM, lamp, 0.134f, 0.045f, 0.022f, 0.019f);
        lamp.o.z -= 0.019f;
        fascia(m, FC_SLOT_LAMP, lamp, 0.118f, 0.029f, 0.015f, 0.005f);
        // Paired slashes on each side of the central cooling vent.
        for (int i = 0; i < 2; i++) {
            float x = s * (0.295f + i * 0.087f), z = rear.o.z + 0.010f;
            float y = rear.o.y + 0.078f;
            quad(m, FC_SLOT_LAMP, V3(x, y, z), V3(x + s * 0.051f, y, z),
                 V3(x + s * 0.093f, y + 0.092f, z), V3(x + s * 0.042f, y + 0.092f, z), rear.z);
        }
    }
}

void fc_build_car(fc_mesh *mesh, const fc_params *params) {
    if (!mesh) return;
    car c;
    read_car(&c, params);
    if (P(params, "car.part", 0) > 0.5) {
        // Fine detail dropped first at distance. The swept flashes bookend the permanent centre stripes.
        if (c.fieldFinish) {
            for (int side = -1; side <= 1; side += 2) {
                wing_band(&c, mesh, FC_SLOT_LAMP, side * 0.52f, side * 0.55f, side * 0.28f);
                wing_band(&c, mesh, FC_SLOT_SPLASH, side * 0.55f, side * 0.65f, side * 0.28f);
            }
        }
        if (c.splash) {
            insignia(&c, mesh, place_hood, 1.0f, 1);
            insignia(&c, mesh, place_tail, 0.8f, 1);
            drops(&c, mesh);
        }
        return;
    }
    body(&c, mesh);
    wings(&c, mesh);
    artwork(&c, mesh);
    cabin(&c, mesh);
    details(&c, mesh);
    if (c.fieldFinish) field_car(&c, mesh);
}

// MARK: Wheel

void fc_build_wheel(fc_mesh *mesh, const fc_params *params) {
    if (!mesh) return;
    float r = (float)P(params, "car.wheelRadius", 0.34), w = (float)P(params, "car.tyreWidth", 0.26) / 2;
    float rim = r * 20.0f / 32.0f * 1.10f;
    // Axle along +x: profile height runs along the axle, radius in the y-z plane.
    frame3 f;
    f.o = V3(0, 0, 0);
    f.x = V3(0, 1, 0); f.y = V3(1, 0, 0); f.z = V3(0, 0, -1);
    int seg = (int)P(params, "wheel.segments", 36);
    // Tyre: rounded shoulders and two circumferential grooves.
    v2 tyre[16] = {
        V2(rim + 0.01f, -w), V2(r - 0.035f, -w), V2(r - 0.012f, -w + 0.012f), V2(r, -w + 0.04f),
        V2(r, -0.055f), V2(r - 0.012f, -0.05f), V2(r - 0.012f, -0.032f), V2(r, -0.027f),
        V2(r, 0.027f), V2(r - 0.012f, 0.032f), V2(r - 0.012f, 0.05f), V2(r, 0.055f),
        V2(r, w - 0.04f), V2(r - 0.012f, w - 0.012f), V2(r - 0.035f, w), V2(rim + 0.01f, w),
    };
    lathe(mesh, FC_SLOT_TYRE, f, tyre, 16, seg, 0, (float)FC_TAU);
    // Rim barrel inside the bead, dark.
    v2 barrel[2] = {V2(rim, w - 0.02f), V2(rim, -w)};
    lathe(mesh, FC_SLOT_TRIM, f, barrel, 2, seg, 0, (float)FC_TAU);
    // Stepped outer ring in the warm metal finish.
    v2 ring[6] = {V2(rim + 0.012f, w - 0.005f), V2(rim + 0.012f, w + 0.006f), V2(rim - 0.012f, w + 0.006f), V2(rim - 0.016f, w - 0.004f),
                  V2(rim - 0.034f, w - 0.006f), V2(rim - 0.04f, w - 0.018f)};
    lathe(mesh, FC_SLOT_RIM, f, ring, 6, seg, 0, (float)FC_TAU);
    // Five swept spokes from the recessed hub to the ring, with broad gaps between them.
    float hubR = 0.055f, face = w - 0.012f;
    for (int k = 0; k < 5; k++) {
        float a0 = (float)FC_TAU * k / 5;
        int steps = 6;
        for (int i = 0; i < steps; i++) {
            float t0 = (float)i / steps, t1 = (float)(i + 1) / steps;
            float r0 = lerpf(hubR, rim - 0.03f, t0), r1 = lerpf(hubR, rim - 0.03f, t1);
            float s0 = a0 + 0.42f * t0 * t0, s1 = a0 + 0.42f * t1 * t1;   // sweep
            float hw0 = lerpf(0.026f, 0.018f, t0), hw1 = lerpf(0.026f, 0.018f, t1);
            float x0 = face - 0.03f * (1 - t0) - 0.004f, x1 = face - 0.03f * (1 - t1) - 0.004f;
            v3 c0 = V3(x0, r0 * cosf(s0), r0 * sinf(s0)), c1 = V3(x1, r1 * cosf(s1), r1 * sinf(s1));
            v3 d0 = V3(0, -sinf(s0), cosf(s0)), d1 = V3(0, -sinf(s1), cosf(s1));
            v3 a = madd(c0, d0, -hw0), b = madd(c0, d0, hw0), cc = madd(c1, d1, hw1), d = madd(c1, d1, -hw1);
            // The spokes carry a broader reflection than the ring (chapter 19).
            quad(mesh, FC_SLOT_SPOKE, a, d, cc, b, V3(1, 0, 0));
            v3 back = V3(-0.035f, 0, 0);
            quad(mesh, FC_SLOT_SPOKE, a, add(a, back), add(d, back), d, madd(V3(0, 0, 0), d0, -1));
            quad(mesh, FC_SLOT_SPOKE, b, cc, add(cc, back), add(b, back), d0);
        }
    }
    // Recessed hub with a small cap.
    v2 hub[5] = {V2(hubR + 0.01f, face - 0.045f), V2(hubR + 0.01f, face - 0.03f), V2(hubR, face - 0.025f), V2(0.025f, face - 0.025f), V2(0.0f, face - 0.02f)};
    lathe(mesh, FC_SLOT_HUB, f, hub, 5, 18, 0, (float)FC_TAU);
    // The disc behind the spokes, dark, so the gaps read as openings.
    v2 disc[2] = {V2(0.0f, face - 0.07f), V2(rim, face - 0.07f)};
    lathe(mesh, FC_SLOT_RECESS, f, disc, 2, seg, 0, (float)FC_TAU);
    if (P(params, "car.fieldFinish", 0) > 0.5) {
        // Thin whitewalls follow the bead and stop before the roll onto the tread.
        v2 stripe[] = {V2(r - 0.046f, w + 0.002f), V2(rim + 0.028f, w + 0.002f)};
        lathe(mesh, FC_SLOT_LAMP, f, stripe, 2, seg, 0, (float)FC_TAU);
        v2 cap[] = {V2(0.048f, face - 0.026f), V2(0.045f, face - 0.012f), V2(0.032f, face - 0.008f)};
        v2 button[] = {V2(0.032f, face - 0.008f), V2(0, face - 0.003f)};
        lathe(mesh, FC_SLOT_RIM, f, cap, 3, 18, 0, (float)FC_TAU);
        lathe(mesh, FC_SLOT_SPLASH, f, button, 2, 18, 0, (float)FC_TAU);
        for (int k = 0; k < 5; k++) {
            float theta = (float)FC_TAU * (k + 0.5f) / 5;
            v3 lug = V3(face - 0.029f, hubR * cosf(theta), hubR * sinf(theta));
            tube(mesh, FC_SLOT_LAMP, lug, add(lug, V3(0.008f, 0, 0)), 0.007f, 0.006f, 6, 1);
        }
    }
}

// MARK: Delivery mount

/// A point of the dish's rounded-rectangle ring (superellipse) at angle a, half width w (x) and half length l (z).
static v3 dish_point(float a, float w, float l, float y) {
    float cx = cosf(a), sz = sinf(a);
    return V3(copysignf(powf(fabsf(cx), 0.45f), cx) * w, y, copysignf(powf(fabsf(sz), 0.45f), sz) * l);
}

// MARK: Articulation (chapter 28)

void fc_car_pose(float side, float front, float back, const float lift[4], float out[3]) {
    // Hubs in the core's wheel order, across (right positive) and along (forward positive) from the car's centre.
    const float x[4] = {-side, side, -side, side}, f[4] = {-back, -back, front, front};
    float sy = 0, sf = 0, sff = 0, sfy = 0, sxy = 0;
    for (int i = 0; i < 4; i++) {
        sy += lift[i];
        sf += f[i];
        sff += f[i] * f[i];
        sfy += f[i] * lift[i];
        sxy += x[i] * lift[i];
    }
    // The least-squares plane y = a + b x + c f through the four lifted hubs; the hubs are symmetric across, so b separates.
    float det = 4 * sff - sf * sf;
    float a = det > 1e-9f ? (sff * sy - sf * sfy) / det : sy / 4;
    float c = det > 1e-9f ? (4 * sfy - sf * sy) / det : 0;
    float b = side > 1e-6f ? sxy / (4 * side * side) : 0;
    out[0] = a;
    // Roll lifts the left side for a positive angle about the forward axis, pitch the nose about the right axis; a point
    // across or along then rises by exactly the plane's slope times its distance.
    out[1] = asinf(fmaxf(-1, fminf(1, -b)));
    out[2] = asinf(fmaxf(-1, fminf(1, c)));
}

fc_fitting fc_mount_fitting(const fc_params *params, float distance) {
    fc_fitting t;
    t.turret = (float)P(params, "mount.height", 1.75);
    t.race = (float)P(params, "mount.baseBottom", 28 * 0.022 - 0.10 + 0.075);
    t.lower = 0.09f;
    t.upper = 0.24f;
    t.stage[0] = 0.38f;
    t.stage[1] = 0.29f;
    t.stage[2] = 0.38f;
    t.radius[0] = 0.085f;
    t.radius[1] = 0.072f;
    t.radius[2] = 0.06f;
    // The middle stage stays centred between the lower sleeve's mouth and the upper tube's foot.
    t.middle = (t.stage[0] + distance - t.stage[2] - t.stage[1]) / 2;
    return t;
}

// Turn adjacent sections from the same profile. The material changes share edges so the stripes sit
// flush even on the sliding tubes. Each ring's slot paints the stretch from the preceding ring.
typedef struct {
    float radius, height;
    int slot;
} mount_ring;

static void turned_mount(fc_mesh *mesh, frame3 f, const mount_ring *rings, size_t count) {
    for (size_t i = 1; i < count; i++) {
        v2 span[] = {V2(rings[i - 1].radius, rings[i - 1].height), V2(rings[i].radius, rings[i].height)};
        lathe(mesh, rings[i].slot, f, span, 2, 18, 0, (float)FC_TAU);
    }
}

static void field_barrel(fc_mesh *mesh, frame3 f) {
    // A sleeved brass barrel, broad coral band between ivory pinstripes, rolled lip and shadowed bore.
    // All dimensions are measured from the rear of the tube along its own pitch axis.
    const mount_ring rings[] = {
        {0, -0.05f, 0},                 {0.070f, -0.05f, FC_SLOT_RIM}, {0.075f, 0, FC_SLOT_RIM},
        {0.075f, 0.50f, FC_SLOT_RIM},   {0.084f, 0.51f, FC_SLOT_TRIM}, {0.084f, 0.54f, FC_SLOT_TRIM},
        {0.075f, 0.55f, FC_SLOT_TRIM},  {0.075f, 0.58f, FC_SLOT_LAMP}, {0.075f, 0.64f, FC_SLOT_SPLASH},
        {0.075f, 0.66f, FC_SLOT_LAMP},  {0.075f, 0.82f, FC_SLOT_RIM},  {0.084f, 0.83f, FC_SLOT_TRIM},
        {0.084f, 0.86f, FC_SLOT_TRIM},  {0.092f, 0.86f, FC_SLOT_RIM},  {0.098f, 0.87f, FC_SLOT_RIM},
        {0.098f, 0.89f, FC_SLOT_RIM},   {0.098f, 0.93f, FC_SLOT_SPLASH}, {0.098f, 0.942f, FC_SLOT_RIM},
        {0.090f, 0.95f, FC_SLOT_RIM},   {0.070f, 0.95f, FC_SLOT_LAMP}, {0.060f, 0.95f, FC_SLOT_TRIM},
        {0.055f, 0.90f, FC_SLOT_TRIM},  {0.055f, 0.70f, FC_SLOT_RECESS}, {0, 0.70f, FC_SLOT_RECESS},
    };
    turned_mount(mesh, f, rings, sizeof rings / sizeof rings[0]);
}

void fc_build_mount(fc_mesh *mesh, const fc_params *params, int part) {
    if (!mesh) return;
    int field = P(params, "car.fieldFinish", 0) > 0.5;
    if (part >= 2 && part <= 5) {
        fc_fitting t = fc_mount_fitting(params, 0);
        if (part == 2) {
            // The turntable seated on the deck's recessed race, in the deck's frame (origin at the race centre), with
            // the lower ball of the strut on top.
            if (field) {
                // Inlaid race and six brass fasteners seated in the sloping flange.
                const mount_ring base[] = {
                    {0, 0, 0}, {0.13f, 0, FC_SLOT_TRIM}, {0.13f, 0.009f, FC_SLOT_TRIM},
                    {0.13f, 0.021f, FC_SLOT_LAMP}, {0.13f, 0.03f, FC_SLOT_TRIM},
                    {0.08f, 0.05f, FC_SLOT_TRIM}, {0.07f, 0.065f, FC_SLOT_SPLASH},
                    {0.050f, 0.065f, FC_SLOT_RECESS},
                };
                turned_mount(mesh, frame_identity(), base, sizeof base / sizeof base[0]);
                for (int j = 0; j < 6; j++) {
                    float a = j * (float)FC_TAU / 6;
                    v3 p = V3(0.106f * cosf(a), 0.034f, 0.106f * sinf(a));
                    tube(mesh, FC_SLOT_RIM, p, add(p, V3(0, 0.013f, 0)), 0.010f, 0.009f, 6, 1);
                }
            } else {
                v2 table[5] = {V2(0.0f, 0.0f), V2(0.13f, 0.0f), V2(0.13f, 0.03f), V2(0.08f, 0.05f), V2(0.07f, 0.065f)};
                lathe(mesh, FC_SLOT_TRIM, frame_identity(), table, 5, 18, 0, (float)FC_TAU);
            }
            frame3 ball = frame_identity();
            ball.o = V3(0, t.lower, 0);
            ellipsoid(mesh, FC_SLOT_RIM, ball, V3(0.062f, 0.062f, 0.062f), 8, 14);
            return;
        }
        // The telescoping strut's three stages, each along +y of its own frame: the lower sleeve from the lower ball, the
        // middle stage from its start, the upper tube up to the ball under the bearing (y 0 is the upper pivot).
        int k = part - 3;
        float len = t.stage[k], r = t.radius[k];
        float y0 = k == 2 ? -len : 0, y1 = k == 2 ? 0.0f : len;
        if (field && k < 2) {
            // Each socket retains its outside envelope. The return clears the next tube by 4 mm.
            int wall = k ? FC_SLOT_RIM : FC_SLOT_TRIM;
            float lip = r + (k ? 0.008f : 0.012f);
            const mount_ring stage[] = {
                {k ? r - 0.008f : 0.066f, k ? y0 : y0 - 0.02f, 0},
                {r, y0 + (k ? 0.01f : 0.05f), wall}, {r, y1 - 0.090f, wall},
                {r, y1 - 0.073f, FC_SLOT_LAMP}, {r, y1 - 0.037f, FC_SLOT_SPLASH},
                {r, y1 - 0.020f, FC_SLOT_LAMP}, {lip, y1 - 0.015f, FC_SLOT_TRIM},
                {lip, y1, FC_SLOT_TRIM}, {t.radius[k + 1] + 0.004f, y1, FC_SLOT_RIM},
            };
            turned_mount(mesh, frame_identity(), stage, sizeof stage / sizeof stage[0]);
        } else if (k == 0) {
            // A socket over the ball, then the sleeve with a collar at its mouth.
            v2 sleeve[6] = {V2(0.066f, y0 - 0.02f), V2(r, y0 + 0.05f), V2(r, y1 - 0.025f), V2(r + 0.012f, y1 - 0.02f), V2(r + 0.012f, y1),
                            V2(r - 0.008f, y1)};
            lathe(mesh, FC_SLOT_TRIM, frame_identity(), sleeve, 6, 18, 0, (float)FC_TAU);
        } else if (k == 1) {
            v2 middle[5] = {V2(r - 0.008f, y0), V2(r, y0 + 0.01f), V2(r, y1 - 0.02f), V2(r + 0.008f, y1 - 0.015f), V2(r + 0.008f, y1)};
            lathe(mesh, FC_SLOT_RIM, frame_identity(), middle, 5, 18, 0, (float)FC_TAU);
        } else {
            if (field) {
                const mount_ring shaft[] = {
                    {0, y0, 0}, {r, y0, FC_SLOT_TRIM}, {r, y1 - 0.125f, FC_SLOT_TRIM},
                    {r, y1 - 0.108f, FC_SLOT_LAMP}, {r, y1 - 0.072f, FC_SLOT_SPLASH},
                    {r, y1 - 0.055f, FC_SLOT_LAMP}, {r, y1 - 0.04f, FC_SLOT_TRIM}, {0.07f, y1 - 0.01f, FC_SLOT_RIM},
                };
                turned_mount(mesh, frame_identity(), shaft, sizeof shaft / sizeof shaft[0]);
            } else {
                v2 tube[4] = {V2(0.0f, y0), V2(r, y0), V2(r, y1 - 0.04f), V2(0.07f, y1 - 0.01f)};
                lathe(mesh, FC_SLOT_TRIM, frame_identity(), tube, 4, 18, 0, (float)FC_TAU);
            }
            frame3 ball = frame_identity();
            ball.o = V3(0, -0.005f, 0);
            ellipsoid(mesh, FC_SLOT_RIM, ball, V3(0.07f, 0.05f, 0.07f), 8, 14);
        }
        return;
    }
    if (part == 1) {
        // Barrel: a round tube on the accepted 0.2 x 0.2 x 1.0 envelope, breech block behind, muzzle ring in front.
        frame3 f;
        f.o = V3(0, 0, 0.45f);
        f.x = V3(1, 0, 0); f.y = V3(0, 0, -1); f.z = V3(0, -1, 0);
        if (field) {
            field_barrel(mesh, f);
        } else {
            v2 tube_[8] = {V2(0.0f, -0.05f), V2(0.07f, -0.05f), V2(0.075f, 0.0f), V2(0.075f, 0.86f), V2(0.095f, 0.86f), V2(0.098f, 0.95f),
                           V2(0.06f, 0.95f), V2(0.055f, 0.90f)};
            lathe(mesh, FC_SLOT_RIM, f, tube_, 8, 18, 0, (float)FC_TAU);
            v2 throat[2] = {V2(0.055f, 0.90f), V2(0.055f, 0.70f)};
            lathe(mesh, FC_SLOT_RECESS, f, throat, 2, 14, 0, (float)FC_TAU);
        }
        box(mesh, FC_SLOT_TRIM, V3(0, 0, 0.36f), V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1), 0.095f, 0.095f, 0.11f);
        if (field) return;
        for (int k = 0; k < 2; k++) {
            v2 band[4] = {V2(0.074f, 0.0f), V2(0.084f, 0.01f), V2(0.084f, 0.04f), V2(0.074f, 0.05f)};
            frame3 g = f;
            g.o = V3(0, 0, -0.05f - 0.32f * k);
            lathe(mesh, FC_SLOT_TRIM, g, band, 4, 18, 0, (float)FC_TAU);
        }
        return;
    }
    // Housing, dressed as a covered serving dish on the accepted 0.6 x 0.4 x 0.7 envelope (chapter 18): a dark lower
    // panel, a coral rolled edge with three shallow scallops along each side, and a domed warm yellow lid over the
    // upper third with a knob. Rings run round y; the angle decreases so every normal faces out.
    const int n = 24;
    const float yBottom = -0.18f, yTop = 0.19f, yEdge = yBottom + (yTop - yBottom) * 2 / 3;
    v3 ring[4][24];
    const float py[4] = {yBottom, -0.10f, 0.0f, yEdge}, pw[4] = {0.262f, 0.272f, 0.282f, 0.29f}, pl[4] = {0.312f, 0.322f, 0.332f, 0.34f};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < n; j++) ring[i][j] = dish_point(-(float)FC_TAU * j / n, pw[i], pl[i], py[i]);
    loft(mesh, FC_SLOT_DISH_PANEL, &ring[0][0], 4, n, 1);
    if (field) {
        // A continuous ivory band and gold rolled hem, both on the moving housing.
        for (int i = 0; i < 2; i++) {
            float h = i ? -0.156f : -0.008f, width = i ? 0.014f : 0.030f;
            v3 band[2][24];
            for (int j = 0; j < n; j++) {
                for (int k = 0; k < 2; k++) {
                    float y = h + k * width, w = 0.286f + 0.10f * y;
                    band[k][j] = dish_point(-(float)FC_TAU * j / n, w, w + 0.05f, y);
                }
            }
            loft(mesh, i ? FC_SLOT_RIM : FC_SLOT_LAMP, &band[0][0], 2, n, 1);
        }
    }
    {
        v2 pts[24];
        for (int j = 0; j < n; j++) pts[j] = V2(ring[0][j].x, ring[0][j].z);
        frame3 f = {V3(0, yBottom, 0), V3(1, 0, 0), V3(0, 0, 1), V3(0, -1, 0)};
        polygon(mesh, FC_SLOT_DISH_PANEL, f, pts, n);
    }
    // The lid: a dome from the rolled edge to the top.
    v3 dome[8][24];
    for (int i = 0; i < 8; i++) {
        float phi = (float)FC_PI / 2 * i / 7.6f, k = cosf(phi);
        for (int j = 0; j < n; j++) dome[i][j] = dish_point(-(float)FC_TAU * j / n, 0.282f * k + 0.004f, 0.332f * k + 0.004f, yEdge + (yTop - yEdge) * sinf(phi));
    }
    loft(mesh, FC_SLOT_DISH_TOP, &dome[0][0], 8, n, 1);
    {
        v2 pts[24];
        for (int j = 0; j < n; j++) pts[j] = V2(dome[7][j].x, -dome[7][j].z);
        frame3 f = {V3(0, dome[7][0].y, 0), V3(1, 0, 0), V3(0, 0, -1), V3(0, 1, 0)};
        polygon(mesh, FC_SLOT_DISH_TOP, f, pts, n);
    }
    // The rolled edge: a tube following the rim.
    {
        const int m = 8;
        const float r = 0.022f;
        for (int j = 0; j < n; j++) {
            v3 c[2], nn[2];
            for (int e = 0; e < 2; e++) {
                int jj = (j + e) % n;
                v3 prev = ring[3][(jj + n - 1) % n], next = ring[3][(jj + 1) % n];
                v3 t = sub(next, prev);
                v3 out = norm(V3(-t.z, 0, t.x));
                if (dot(out, V3(ring[3][jj].x, 0, ring[3][jj].z)) < 0) out = scale(out, -1);
                nn[e] = out;
                c[e] = add(ring[3][jj], scale(out, 0.008f));
            }
            for (int k = 0; k < m; k++) {
                float a0 = (float)FC_TAU * k / m, a1 = (float)FC_TAU * (k + 1) / m;
                v3 q[4], qn[4];
                float aa[4] = {a0, a0, a1, a1};
                int ee[4] = {0, 1, 1, 0};
                for (int z = 0; z < 4; z++) {
                    qn[z] = add(scale(nn[ee[z]], cosf(aa[z])), V3(0, sinf(aa[z]), 0));
                    q[z] = add(c[ee[z]], scale(qn[z], r));
                }
                tri_smooth(mesh, FC_SLOT_DISH_EDGE, q[0], q[1], q[2], qn[0], qn[1], qn[2]);
                tri_smooth(mesh, FC_SLOT_DISH_EDGE, q[0], q[2], q[3], qn[0], qn[2], qn[3]);
            }
        }
    }
    // Three shallow scallops hanging from the edge along each side, and the lid's knob.
    for (int side = -1; side <= 1; side += 2)
        for (int k = -1; k <= 1; k++) {
            frame3 f = {V3(side * 0.284f, yEdge - 0.036f, 0.2f * k), V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1)};
            ellipsoid(mesh, FC_SLOT_DISH_EDGE, f, V3(0.012f, 0.04f, 0.066f), 6, 12);
        }
    {
        frame3 f = {V3(0, yTop + 0.004f, 0), V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1)};
        ellipsoid(mesh, FC_SLOT_DISH_EDGE, f, V3(0.022f, 0.016f, 0.022f), 6, 12);
        f.o = V3(0, yTop + 0.026f, 0);
        ellipsoid(mesh, FC_SLOT_DISH_EDGE, f, V3(0.045f, 0.024f, 0.045f), 8, 16);
    }
    // A dark oval where the barrel leaves the housing, covering its pitch range.
    {
        frame3 f = {V3(0, 0.09f, -0.33f), V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1)};
        ellipsoid(mesh, FC_SLOT_TRIM, f, V3(0.1f, 0.13f, 0.02f), 8, 16);
    }
    // Bearing ring under the housing; the service fitting below it (parts 2 to 5) joins it to the deck (chapter 28).
    v2 bearing[4] = {V2(0.14f, -0.24f), V2(0.20f, -0.22f), V2(0.20f, -0.18f), V2(0.0f, -0.18f)};
    lathe(mesh, FC_SLOT_TRIM, frame_identity(), bearing, 4, 20, 0, (float)FC_TAU);
    // Whaley's cradle: a shallow padded dish behind the housing, its rim just below Whaley's resting underside.
    float under = (float)P(params, "mount.whaleyUnder", 0.45 - 0.37);
    v2 dish[6] = {V2(0.0f, under - 0.06f), V2(0.20f, under - 0.06f), V2(0.27f, under - 0.03f), V2(0.27f, under - 0.012f), V2(0.22f, under - 0.02f), V2(0.0f, under - 0.04f)};
    frame3 d = frame_identity();
    d.o = V3(0, 0, 0.6f);
    lathe(mesh, FC_SLOT_TRIM, d, dish, 6, 22, 0, (float)FC_TAU);
    // Its arm from the housing's rear.
    beam(mesh, FC_SLOT_TRIM, V3(0, -0.06f, 0.30f), V3(0, under - 0.07f, 0.50f), 0.10f, 0.05f, V3(0, 1, 0));
}
