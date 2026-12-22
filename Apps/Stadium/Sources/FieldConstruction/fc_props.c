// Hand props for the Field package (chapter 18). Each prop is a short list of primitive parts (ellipsoids and boxes)
// in its own frame, so the app can draw the same construction in the world and in the stadium display's close-ups;
// fc_build_prop tessellates the same parts by default. The raylib bake can fit continuous food surfaces, stitching
// and a phone case to the same study dimensions without changing the primitive list used by the board.
//
// Chapter 18 measures each prop in study units (a hundredth of a reference adult's bare head breadth). Every prop
// keeps the size the Revision 1 views accepted for legibility, so each has its own metres per unit (DD-J1); the study
// fixes the proportions inside that envelope. A caller can override the scale with "prop.unit".

#include "fc_internal.h"
#include <string.h>

typedef struct {
    fc_part *out;
    int cap;
    int n;
    float u;
} plist;

static void put(plist *L, const char *name, int shape, int slot, v3 c, v3 ax, v3 ay, v3 r) {
    if (L->out && L->n < L->cap) {
        fc_part *p = &L->out[L->n];
        memset(p, 0, sizeof *p);
        strncpy(p->name, name, sizeof p->name - 1);
        p->shape = shape;
        p->slot = slot;
        v3 az = cross(ax, ay);
        float u = L->u;
        p->centre[0] = c.x * u; p->centre[1] = c.y * u; p->centre[2] = c.z * u;
        p->ax[0] = ax.x; p->ax[1] = ax.y; p->ax[2] = ax.z;
        p->ay[0] = ay.x; p->ay[1] = ay.y; p->ay[2] = ay.z;
        p->az[0] = az.x; p->az[1] = az.y; p->az[2] = az.z;
        p->radii[0] = r.x * u; p->radii[1] = r.y * u; p->radii[2] = r.z * u;
    }
    L->n++;
}

/// An ellipsoid aligned with the prop's axes.
static void ell(plist *L, const char *name, int slot, v3 c, v3 r) { put(L, name, 0, slot, c, V3(1, 0, 0), V3(0, 1, 0), r); }

/// An ellipsoid whose x axis runs along `along`, with y as close to `up` as the direction allows.
static void ell_along(plist *L, const char *name, int slot, v3 c, v3 along, v3 up, v3 r) {
    v3 x = norm(along);
    v3 y = sub(up, scale(x, dot(up, x)));
    if (len(y) < 1e-5f) y = fabsf(x.y) < 0.9f ? V3(0, 1, 0) : V3(1, 0, 0);
    y = norm(sub(y, scale(x, dot(y, x))));
    put(L, name, 0, slot, c, x, y, r);
}

/// An ellipsoid whose y axis runs along `along` (for parts drawn as columns: fingers, a bat, arms).
static void ell_up(plist *L, const char *name, int slot, v3 c, v3 along, v3 r) {
    v3 y = norm(along);
    v3 x = sub(V3(1, 0, 0), scale(y, y.x));
    if (len(x) < 1e-5f) x = V3(0, 0, -1);
    put(L, name, 0, slot, c, norm(x), y, r);
}

static void bx(plist *L, const char *name, int slot, v3 c, v3 h) { put(L, name, 1, slot, c, V3(1, 0, 0), V3(0, 1, 0), h); }

static void bx_axes(plist *L, const char *name, int slot, v3 c, v3 ax, v3 ay, v3 h) { put(L, name, 1, slot, c, norm(ax), norm(ay), h); }

static v3 turn_z(v3 d, float degrees) {
    float a = degrees * (float)FC_PI / 180, c = cosf(a), s = sinf(a);
    return V3(d.x * c - d.y * s, d.x * s + d.y * c, d.z);
}

// MARK: Food

/// The bun: two rounded lobes along a low bridge, 64 long and 25 wide, a deep central split with a pale cut face along
/// each inner edge, and a short flat patch under its midpoint where it meets a palm.
static void bun(plist *L, int cuts) {
    for (int s = -1; s <= 1; s += 2) ell(L, "bun", FC_SLOT_BUN, V3(0, -1, s * 6.25f), V3(32, 8.5f, 6.25f));
    ell(L, "bun", FC_SLOT_BUN, V3(0, -5.5f, 0), V3(29, 3.5f, 7));
    bx(L, "bun", FC_SLOT_BUN, V3(0, -9.3f, 0), V3(8, 0.5f, 4.5f));
    if (cuts)
        for (int s = -1; s <= 1; s += 2) ell(L, "bun-cut", FC_SLOT_BUN_CUT, V3(0, 2.0f, s * 1.6f), V3(29, 5.5f, 2.2f));
}

/// Height of the sausage's surface above its axis line at a lateral offset z (the chain's nominal radius).
static float sausage_top(float z) { return 2.5f + sqrtf(fmaxf(0, 6.5f * 6.5f - z * z)); }

/// The assembled hot dog, one travelling unit: the bun, a 76 x 13 rounded sausage with 6 units showing at each end
/// and darker tips, a raised mustard ribbon with two shallow bends along the middle 48, and a short ketchup strip
/// tucked down one side of the split with one end showing above the crust. Far detail drops the cut faces and the
/// ribbon's small segments.
static void hot_dog(plist *L, int detail) {
    bun(L, detail == 0);
    // Rounded cylinder as a chain (each piece far longer than the spacing, so the profile stays within 5 %).
    for (int k = -4; k <= 4; k++) {
        int tip = k == -4 || k == 4;
        ell(L, tip ? "sausage-tip~" : "sausage~", tip ? FC_SLOT_SAUSAGE_TIP : FC_SLOT_SAUSAGE, V3(k * 6.75f, 2.5f, 0), V3(11.0f, 6.5f, 6.5f));
    }
    int n = detail == 0 ? 10 : 4;
    for (int k = 0; k < n; k++) {
        float x0 = -24 + 48.0f * k / n, x1 = -24 + 48.0f * (k + 1) / n, xm = (x0 + x1) / 2;
        float z0 = 1.8f * sinf((float)FC_PI * x0 / 24), z1 = 1.8f * sinf((float)FC_PI * x1 / 24), zm = 1.8f * sinf((float)FC_PI * xm / 24);
        v3 c = V3(xm, sausage_top(zm) + 0.35f, zm);
        float half = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0)) / 2;
        ell_along(L, "mustard~", FC_SLOT_MUSTARD, c, V3(x1 - x0, 0, z1 - z0), V3(0, 1, 0), V3(half * 1.25f, 0.9f, 1.5f));
    }
    ell_along(L, "ketchup", FC_SLOT_KETCHUP, V3(-4, 7.4f, -4.6f), V3(cosf(0.14f), sinf(0.14f), 0), V3(0, 1, 0), V3(12, 1.0f, 1.4f));
}

/// Standalone mustard: a thicker ribbon laid in three folds, each turning back over the last at a rounded end, and a
/// tip curling up from the top fold.
static void mustard(plist *L) {
    const float y0 = -6.5f;
    ell(L, "mustard", FC_SLOT_MUSTARD, V3(0, y0 + 1.7f, 0), V3(13, 2.4f, 3.8f));
    ell(L, "mustard", FC_SLOT_MUSTARD, V3(12, y0 + 3.4f, 0.5f), V3(3.6f, 3.3f, 3.7f));
    ell(L, "mustard", FC_SLOT_MUSTARD, V3(1.5f, y0 + 5.0f, 1.0f), V3(11, 2.3f, 3.5f));
    ell(L, "mustard", FC_SLOT_MUSTARD, V3(-9.4f, y0 + 6.6f, 1.4f), V3(3.3f, 3.0f, 3.4f));
    ell(L, "mustard", FC_SLOT_MUSTARD, V3(-2.5f, y0 + 8.2f, 1.6f), V3(7.5f, 2.1f, 3.1f));
    ell_up(L, "mustard", FC_SLOT_MUSTARD, V3(4.8f, y0 + 10.3f, 1.6f), turn_z(V3(0, 1, 0), -40), V3(1.8f, 2.7f, 1.9f));
    ell_along(L, "mustard", FC_SLOT_MUSTARD, V3(6.6f, y0 + 11.8f, 1.6f), turn_z(V3(1, 0, 0), -35), V3(0, 1, 0), V3(1.7f, 1.0f, 1.4f));
}

// MARK: Field food surfaces

/// The outer crust and the two cut faces meet along the lips of one split roll. Coordinates in
/// each half-section are (distance from split, height). Keep the 16 by 9 palm patch flat.
static void split_roll(fc_mesh *mesh, float unit) {
    static const v2 crust[] = {{0,-9.8f}, {4.5f,-9.8f}, {8.4f,-9.2f}, {11.2f,-7}, {12.5f,-3.1f},
                               {12.25f,1.6f}, {11.1f,4.6f}, {9.4f,6.8f}, {7.9f,7.5f}, {6.5f,7.35f}};
    static const v2 cut[] = {{0,-4.7f}, {2.6f,-4.3f}, {4.2f,-2.1f}, {4.8f,1.7f}, {5.1f,4.9f}, {5.6f,6.6f}, {6.5f,7.35f}};
    static const v2 ends[] = {{8,1}, {18,0.96f}, {25,0.82f}, {29,0.58f}, {31.1f,0.32f}, {32,0}};
    enum { HALF = sizeof ends / sizeof *ends, WIDTH = 2 * (sizeof crust / sizeof *crust) - 1 };
    v3 sections[2 * HALF * WIDTH];
    for (int inner = 0; inner < 2; inner++) {
        const v2 *profile = inner ? cut : crust;
        int count = inner ? (int)(sizeof cut / sizeof *cut) : (int)(sizeof crust / sizeof *crust);
        int width = 2 * count - 1;
        for (int i = 0; i < 2 * HALF; i++) {
            v2 end = ends[i < HALF ? HALF - 1 - i : i - HALF];
            float x = i < HALF ? -end.x : end.x;
            for (int j = 0; j < width; j++) {
                int side = j - (count - 1);
                v2 q = profile[side < 0 ? -side : side];
                float z = (side < 0 ? -q.x : q.x) * end.y;
                sections[i * width + j] = scale(V3(x, lerpf(-2, q.y, end.y), inner ? z : -z), unit);
            }
        }
        loft(mesh, inner ? FC_SLOT_BUN_CUT : FC_SLOT_BUN, sections, 2 * HALF, width, 0);
    }
}

/// Each sauce follows the curved surface of the filling, with its underside tucked into it.
/// Shrink the last two sections at either end to round the stroke.
static void sauce(fc_mesh *mesh, int slot, float unit) {
    enum { STEPS = 16, SIDES = 8 };
    v3 sections[(STEPS + 5) * SIDES];
    int yellow = slot == FC_SLOT_MUSTARD;
    int steps = yellow ? STEPS : 6;
    for (int i = -2; i <= steps + 2; i++) {
        float t = clampf((float)i / steps, 0, 1);
        int tip = i < 0 ? -i : (i > steps ? i - steps : 0);
        float radius = tip == 0 ? 1 : tip == 1 ? 0.78f : 0;
        float x = yellow ? lerpf(-24, 24, t) : lerpf(-15, 7, t);
        float z = yellow ? 1.8f * sinf((float)FC_PI * x / 24) : lerpf(-5.6f, -3.7f, t);
        float y = sausage_top(z) + (yellow ? 0.35f : 0.58f);
        x += (i < 0 ? -0.7f : 0.7f) * tip;
        for (int j = 0; j < SIDES; j++) {
            float a = (float)FC_TAU * j / SIDES;
            v3 p = V3(x, y + radius * 0.9f * cosf(a), z + radius * (yellow ? 1.5f : 1.3f) * sinf(a));
            sections[(i + 2) * SIDES + j] = scale(p, unit);
        }
    }
    loft(mesh, slot, sections, steps + 5, SIDES, 1);
}

/// A single 76-unit casing with a 13-unit bore. The warm and dark sections share the same rim.
static void filling(fc_mesh *mesh, float unit) {
    frame3 axis = {V3(0, 2.5f * unit, 0), V3(0, 1, 0), V3(1, 0, 0), V3(0, 0, -1)};
    v2 profile[] = {{0,-38}, {2.5f,-37.55f}, {4.6f,-36.3f}, {6,-34.2f}, {6.5f,-31.5f},
                    {6.5f,31.5f}, {6,34.2f}, {4.6f,36.3f}, {2.5f,37.55f}, {0,38}};
    for (size_t i = 0; i < sizeof profile / sizeof *profile; i++) {
        profile[i].x *= unit;
        profile[i].y *= unit;
    }
    lathe(mesh, FC_SLOT_SAUSAGE_TIP, axis, profile, 4, 16, 0, (float)FC_TAU);
    lathe(mesh, FC_SLOT_SAUSAGE, axis, profile + 3, 4, 16, 0, (float)FC_TAU);
    lathe(mesh, FC_SLOT_SAUSAGE_TIP, axis, profile + 6, 4, 16, 0, (float)FC_TAU);
    sauce(mesh, FC_SLOT_KETCHUP, unit);
    sauce(mesh, FC_SLOT_MUSTARD, unit);
}

/// The loose mustard folds from right to left and back to a curling tip. Each row gives the
/// centre and two radii of a horizontal section, from the underside up.
static void mustard_fold(fc_mesh *mesh, float unit) {
    static const struct { float x, y, z, rx, rz; } layers[] = {
        {0,-7.2f,0,0,0}, {0,-6.8f,0,10,2.5f}, {1.3f,-5.0f,0,14.3f,3.8f}, {2.2f,-3.7f,0.3f,13.1f,3.4f},
        {3,-3.0f,0.6f,11.6f,2.4f}, {0,-1.6f,1,13,3.5f}, {-1.8f,-0.4f,1.2f,10.8f,3.4f},
        {-3,0.5f,1.5f,8.9f,2.3f}, {-2.8f,1.6f,1.6f,8.2f,3.1f}, {-1.2f,2.8f,1.6f,6.9f,2.4f},
        {2.2f,4,1.6f,4.0f,1.9f}, {5.2f,5.7f,1.6f,2.2f,1.2f}, {7.9f,6.5f,1.6f,0,0}
    };
    enum { ROWS = sizeof layers / sizeof *layers, SIDES = 12 };
    v3 sections[ROWS * SIDES];
    for (int i = 0; i < ROWS; i++) {
        for (int j = 0; j < SIDES; j++) {
            float a = (float)FC_TAU * j / SIDES;
            v3 p = V3(layers[i].x + layers[i].rx * cosf(a), layers[i].y, layers[i].z - layers[i].rz * sinf(a));
            sections[i * SIDES + j] = scale(p, unit);
        }
    }
    loft(mesh, FC_SLOT_MUSTARD, sections, ROWS, SIDES, 1);
}

// MARK: Ball and equipment

/// A point of the ball's single closed seam: the two inward-curving halves meet at the narrow waists.
static v3 seam_point(float t, float r) {
    const float a = 0.75f, b = 0.25f, c = 0.8660254f;
    v3 p = V3(a * cosf(t) + b * cosf(3 * t), a * sinf(t) - b * sinf(3 * t), c * sinf(2 * t));
    return scale(norm(p), r);
}

/// An ivory ball 23 units across with two inward-curving rust seams; close up, diagonal stitches cross the seam.
static void ball(plist *L, int detail) {
    const float R = 11.5f;
    ell(L, "ball", FC_SLOT_BALL, V3(0, 0, 0), V3(R, R, R));
    int n = detail == 0 ? 36 : 24;
    for (int k = 0; k < n; k++) {
        float t0 = (float)FC_TAU * k / n, t1 = (float)FC_TAU * (k + 1) / n;
        v3 p0 = seam_point(t0, R + 0.08f), p1 = seam_point(t1, R + 0.08f);
        v3 y = norm(add(p0, p1));
        v3 c = scale(y, R + 0.08f);
        v3 x = norm(sub(p1, p0));
        x = norm(sub(x, scale(y, dot(x, y))));
        put(L, "seam~", 0, FC_SLOT_SEAM, c, x, y, V3(len(sub(p1, p0)) * 0.62f, 0.24f, 0.45f));
        if (detail == 0) {
            // Stitches alternate across the seam, a short diagonal each side of the centre line.
            v3 across = cross(x, y);
            float lean = (k % 2) ? 0.55f : -0.55f;
            v3 sx = norm(add(across, scale(x, lean)));
            put(L, "stitch~", 1, FC_SLOT_SEAM, scale(y, R + 0.3f), sx, y, V3(1.25f, 0.12f, 0.16f));
        }
    }
}

/// The glove in its own frame: the heel at the wrist (origin), y toward the fingertips, z out of the pocket. A
/// 43-unit-wide leather shell round a dark cupped pocket; a thick thumb apart from a fan of four fingers, joined by a
/// broad tan web.
static void glove(plist *L) {
    ell(L, "glove", FC_SLOT_GLOVE, V3(0, 3.5f, -0.5f), V3(14, 4.5f, 6.5f));
    ell(L, "glove", FC_SLOT_GLOVE, V3(0, 15, -1.5f), V3(17, 15, 6.5f));
    ell(L, "glove-pocket", FC_SLOT_GLOVE_POCKET, V3(1.5f, 18, 4.0f), V3(12.5f, 11, 2.4f));
    const float fx[4] = {-4, 2.5f, 9, 14.5f}, fa[4] = {5, 0, -5, -10};
    for (int f = 0; f < 4; f++) {
        v3 dir = turn_z(V3(0, 1, 0), fa[f]);
        ell_up(L, "glove", FC_SLOT_GLOVE, add(V3(fx[f], 26, 0), scale(dir, 10)), dir, V3(4.4f, 11.5f, 4.6f));
    }
    v3 thumb = turn_z(V3(0, 1, 0), 28);
    ell_up(L, "glove", FC_SLOT_GLOVE, add(V3(-10, 9, 0.5f), scale(thumb, 8)), thumb, V3(4.8f, 9, 4.8f));
    ell_up(L, "glove-web", FC_SLOT_GLOVE_WEB, V3(-10, 25, 0.8f), turn_z(V3(0, 1, 0), 12), V3(5.5f, 8.5f, 1.8f));
}

/// The bat in its own frame: the knob at the origin, y along the bat to the barrel's end, 210 units long. A pale wood
/// barrel 19 units across narrows to an 8-unit handle with a dark wrap; grip centres sit 16 and 41 units from the knob.
static void bat(plist *L) {
    ell(L, "bat", FC_SLOT_BAT, V3(0, 2.4f, 0), V3(6.2f, 2.4f, 6.2f));
    ell(L, "bat-grip", FC_SLOT_BAT_GRIP, V3(0, 32, 0), V3(4.3f, 30, 4.3f));
    ell(L, "bat", FC_SLOT_BAT, V3(0, 56, 0), V3(4.0f, 52, 4.0f));
    ell(L, "bat", FC_SLOT_BAT, V3(0, 146, 0), V3(9.5f, 64, 9.5f));
    ell(L, "bat", FC_SLOT_BAT, V3(0, 197, 0), V3(9.0f, 12.5f, 9.0f));
}

/// A short leather cord or strap joining two points. Its ends sink into the neighbouring panels.
static void lace(plist *L, int slot, v3 a, v3 b, float width) {
    v3 d = sub(b, a);
    ell_along(L, "glove-lace", slot, scale(add(a, b), 0.5f), d, V3(0, 0, 1),
              V3(len(d) * 0.5f + 0.35f, width, width));
}

/// Field kit for the ride and board. The heel remains on the wrist. The palm sits deeper
/// than the raised rolls either side, with the fingers curling forward toward the catch.
static void field_glove(plist *L) {
    int hide = FC_SLOT_GLOVE, dark = FC_SLOT_GLOVE_POCKET, tan = FC_SLOT_GLOVE_WEB;
    ell(L, "glove", hide, V3(0, 3.5f, -0.5f), V3(14, 4.5f, 6.5f));
    ell(L, "glove", hide, V3(0, 17, -2.7f), V3(17, 16, 5.3f));
    ell(L, "glove-pocket", dark, V3(0, 19, 1), V3(12.6f, 11.5f, 2.2f));
    ell_up(L, "glove", hide, V3(13.2f, 18, 2.1f), V3(0.17f, 1, 0), V3(5.3f, 14, 4.7f));
    ell_up(L, "glove", hide, V3(-14, 17, 2.5f), V3(-0.37f, 1, 0.12f), V3(6.0f, 14, 5.4f));
    // Web between thumb and forefinger. Thread the two stays through three straps.
    for (int i = 0; i < 3; i++) {
        float y = 22.5f + i * 3.0f;
        lace(L, tan, V3(-18, y, 4.6f), V3(-6, 27 + i * 4, 3.8f), 1.7f);
    }
    for (int i = 0; i < 2; i++) {
        float x = -14 + 3 * i;
        lace(L, dark, V3(x + 1, 23 + i, 4.5f), V3(x - 1, 30 + i * 1.7f, 4.9f), 0.88f);
    }
    // Stagger the fingertips and follow each finger with a narrow bead of piping.
    static const float roots[] = {-4, 2, 8, 13}, tips[] = {-7, 1.1f, 9.5f, 17}, heights[] = {45, 47.5f, 46, 42};
    for (int i = 0; i < 4; i++) {
        v3 a = V3(roots[i], 19, -2.0f), b = V3(tips[i], heights[i], 4.0f);
        v3 d = sub(b, a);
        ell_up(L, "glove", hide, scale(add(a, b), 0.5f), d, V3(4.65f, 0.5f * len(d), 5.0f));
        lace(L, tan, add(a, V3(0, 5, -4.8f)), add(b, V3(0, -5, -4.8f)), 0.84f);
        lace(L, tan, add(a, V3(0, 6, 4.65f)), add(b, V3(0, -6, 4.65f)), 0.76f);
    }
    // Cross-lacing shows on both faces of the glove.
    for (int s = -1; s <= 1; s += 2) {
        for (int i = 0; i < 3; i++) {
            float y = i == 2 ? 36.5f : 39, z = 2.45f + s * 3.85f;
            float x = tips[i] + 1.0f;
            lace(L, dark, V3(x, y - 2, z - 0.55f), V3(x + 6, y + 2, z + 0.55f), 0.83f);
            lace(L, dark, V3(x, y + 2, z + 0.65f), V3(x + 6, y - 2, z - 0.45f), 0.83f);
        }
    }
    // The opening and wrist strap on the back, a double welt around the thumb and heel.
    ell(L, "glove-pocket", dark, V3(0, 12, -6.15f), V3(10, 6, 2.4f));
    ell(L, "glove-strap", tan, V3(0, 5, -6), V3(13.4f, 3.8f, 2.1f));
    ell(L, "glove-tab", hide, V3(0, 5, -7.8f), V3(6.2f, 2.7f, 0.8f));
    for (int i = 0; i < 3; i++) {
        float x = -12 + i * 11;
        lace(L, tan, V3(x, 5, 5), V3(x + 1, 8, 5), 0.86f);
    }
    lace(L, tan, V3(-11, 10, 6.9f), V3(-16, 24, 7.9f), 0.9f);
    lace(L, tan, V3(11, 10, 6.0f), V3(14, 25, 6.8f), 0.9f);
}

/// Grip centres stay 16 and 41 units from the knob, with the cap at 210. The ride uses
/// turned profiles for the shaft and tape. The board projects the same parts as ellipses.
static void field_bat(plist *L) {
    ell(L, "bat-knob", FC_SLOT_BAT, V3(0, 2.4f, 0), V3(6.2f, 2.4f, 6.2f));
    ell(L, "bat-wrap", FC_SLOT_BAT_GRIP, V3(0, 32, 0), V3(4.3f, 30, 4.3f));
    ell(L, "bat-band", FC_SLOT_HOME, V3(0, 6, 0), V3(4.4f, 2.4f, 4.4f));
    ell(L, "bat-barrel", FC_SLOT_BAT, V3(0, 134, 0), V3(9.5f, 76, 9.5f));
    ell(L, "bat-band", FC_SLOT_HOME, V3(0, 61, 0), V3(4.6f, 3, 4.6f));
    ell(L, "bat-band", FC_SLOT_HOME_ACCENT, V3(0, 57, 0), V3(4.45f, 1, 4.45f));
    ell(L, "bat-band", FC_SLOT_HOME, V3(0, 154, 0), V3(9.24f, 7.4f, 9.24f));
    ell(L, "bat-band", FC_SLOT_HOME_ACCENT, V3(0, 157, 0), V3(9.48f, 1.6f, 9.48f));
}

// MARK: Collectible

/// The miniature scorekeeper's body, origin at the pedestal's underside, facing -z: a stepped oval pedestal whose rim
/// carries the illumination cue, paired boots, a satin bone body with deep marine trim, a folded scorecard under the
/// right arm and a ribbed dark collar at the shoulder line. 7 units of pedestal and 23 of body.
static void collectible_body(plist *L, int lit, int field) {
    ell(L, "doll-base", FC_SLOT_MARINE, V3(0, 2.2f, 0), V3(17, 2.2f, 13));
    ell(L, "doll-rim", lit ? FC_SLOT_LIT : FC_SLOT_BONE, V3(0, 3.9f, 0), V3(17.6f, field ? 1.15f : 0.75f, 13.6f));
    ell(L, "doll-step", FC_SLOT_MARINE, V3(0, 5.6f, 0), V3(13, 2.0f, 10));
    for (int s = -1; s <= 1; s += 2) ell(L, "doll-boot", FC_SLOT_INK, V3(s * 3.6f, 8.6f, -1.2f), V3(3.0f, 2.0f, 4.4f));
    ell(L, "doll-body", FC_SLOT_BONE, V3(0, 18.5f, 0), V3(8.5f, 11.5f, 6.6f));
    ell(L, "doll-belt", FC_SLOT_MARINE, V3(0, 14.5f, 0), V3(8.75f, 1.4f, 6.85f));
    if (field) {
        // The two marine stripes of the home jersey follow the same oval as the torso. Extend the
        // upper band into the shoulders so the sleeves stay connected even in a side view.
        ell(L, "doll-band", FC_SLOT_MARINE, V3(0, 22.8f, 0), V3(9.1f, 3.45f, 7.1f));
        ell(L, "doll-stripe", FC_SLOT_MARINE, V3(0, 19.0f, 0), V3(8.9f, 1.55f, 6.95f));
        ell(L, "doll-yoke", FC_SLOT_BONE, V3(0, 26.35f, 0), V3(8.45f, 3.4f, 5.6f));
        for (int s = -1; s <= 1; s += 2) {
            ell(L, "doll-shoulder", FC_SLOT_BONE, V3(s * 8.4f, 25.1f, 0), V3(3.1f, 3.05f, 2.8f));
            ell(L, "doll-hand", FC_SLOT_SKIN, V3(s < 0 ? -10.4f : 9.2f, 12.85f, 0), V3(2.1f, 2.5f, 2.3f));
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        // Arms hang a little outward; the right one presses the scorecard against the body.
        v3 arm = turn_z(V3(0, -1, 0), s < 0 ? -8.0f : -4.0f);
        ell_up(L, "doll-arm", FC_SLOT_BONE, V3(s * 9.6f, 21, s > 0 ? 0.6f : 0), arm, V3(2.5f, 6.8f, 2.7f));
        ell(L, "doll-cuff", FC_SLOT_MARINE, V3(s < 0 ? -10.5f : 9.1f, 14.6f, s > 0 ? 0.6f : 0), V3(2.5f, 1.2f, 2.8f));
    }
    bx(L, "doll-card", FC_SLOT_BONE, V3(8.4f, 19.5f, 0.4f), V3(0.5f, 5.0f, 4.4f));
    for (int k = 0; k < 2; k++) bx(L, "doll-card", FC_SLOT_MARINE, V3(8.4f, 18.0f + 3.0f * k, 0.4f), V3(0.56f, 0.28f, 4.0f));
    const float ry[3] = {29.6f, 30.8f, 32.0f}, rr[3] = {5.6f, 5.0f, 4.4f};
    for (int k = 0; k < 3; k++) ell(L, "doll-collar", FC_SLOT_INK, V3(0, ry[k], 0), V3(rr[k], 0.6f, rr[k] * 0.82f));
    ell(L, "doll-neck", FC_SLOT_SKIN, V3(0, 32.5f, 0), V3(2.6f, field ? 4.9f : 3.0f, 2.6f));
}

/// The head that rides the collar: 5 units of neck below 35 of capped head, a broad jaw, two swept hair tufts and a
/// short peaked cap. The app draws its eyes and mouth on the "doll-head" part.
static void collectible_head(plist *L, int field) {
    // The face builder reads the head's radii for the pupils and each of the six mouths.
    ell(L, "doll-head", FC_SLOT_SKIN, V3(0, 49, 0), field ? V3(12.25f, 13.0f, 11.1f) : V3(11.5f, 12.5f, 10.5f));
    ell(L, "doll-jaw", FC_SLOT_SKIN, V3(0, 42.5f, 1.0f), field ? V3(10.85f, 6.85f, 8.5f) : V3(12.6f, 6.5f, 8.0f));
    for (int s = -1; s <= 1; s += 2) ell_up(L, "doll-hair", FC_SLOT_INK, V3(s * 9.8f, 52.5f, 3.0f), turn_z(V3(0, 1, 0), s * -25.0f), V3(2.6f, 5.0f, 3.6f));
    if (field) {
        for (int s = -1; s <= 1; s += 2) {
            ell(L, "doll-ear", FC_SLOT_SKIN, V3(s * 11.85f, 47.9f, 0), V3(1.8f, 2.8f, 1.5f));
        }
        ell(L, "doll-nose", FC_SLOT_SKIN, V3(0, 47.4f, -10.8f), V3(1.65f, 1.3f, 1.4f));
        ell(L, "doll-cap", FC_SLOT_MARINE, V3(0, 58.1f, 0.6f), V3(12.95f, 7.6f, 11.85f));
        ell(L, "doll-cap", FC_SLOT_BONE, V3(0, 65.65f, 0.6f), V3(1.6f, 0.85f, 1.6f));
        ell(L, "doll-brim", FC_SLOT_BONE, V3(0, 54.9f, -10.7f), V3(9.4f, 0.65f, 5.95f));
        ell(L, "doll-brim", FC_SLOT_MARINE, V3(0, 55.55f, -10.7f), V3(9.65f, 0.85f, 6.0f));
        // Leave the crown visible through the stripe of the home club's folded tab.
        bx_axes(L, "doll-cap", FC_SLOT_BONE, V3(0.45f, 60.95f, -10.35f), V3(1, 0, 0), V3(0, 1, 0.6f), V3(2.65f, 0.85f, 0.45f));
        bx_axes(L, "doll-cap", FC_SLOT_BONE, V3(0, 58.5f, -11.1f), V3(1, 0, 0), V3(0, 1, 0.1f), V3(3.1f, 0.9f, 0.4f));
    } else {
        ell(L, "doll-cap", FC_SLOT_MARINE, V3(0, 57.5f, 0.6f), V3(11.9f, 6.8f, 11.0f));
        ell(L, "doll-brim", FC_SLOT_MARINE, V3(0, 54.6f, -11.2f), V3(8.0f, 0.8f, 5.2f));
    }
}

// MARK: Phone

/// The phone shell round the live screen (30 x 60 units, the accepted rectangle): a matte dark back with a shallow
/// diagonal rib and a rounded bumper giving a 34 x 64 face. The screen faces +z.
static void phone(plist *L) {
    bx(L, "phone-back", FC_SLOT_PHONE_BACK, V3(0, 0, -0.7f), V3(16.4f, 31.4f, 1.5f));
    for (int s = -1; s <= 1; s += 2) {
        ell(L, "phone-bumper~", FC_SLOT_PHONE_BUMPER, V3(s * 15.4f, 0, 0), V3(1.6f, 30.6f, 2.3f));
        ell(L, "phone-bumper~", FC_SLOT_PHONE_BUMPER, V3(0, s * 30.4f, 0), V3(14.8f, 1.6f, 2.3f));
        for (int t = -1; t <= 1; t += 2) ell(L, "phone-bumper~", FC_SLOT_PHONE_BUMPER, V3(s * 15.3f, t * 30.3f, 0), V3(1.7f, 1.7f, 2.3f));
    }
    bx(L, "phone-screen", FC_SLOT_SCREEN, V3(0, 0, 0.9f), V3(15, 30, 0.2f));
    float a = 62 * (float)FC_PI / 180;
    bx_axes(L, "phone-back", FC_SLOT_PHONE_BACK, V3(0, 0, -2.35f), V3(cosf(a), sinf(a), 0), V3(-sinf(a), cosf(a), 0), V3(19, 1.1f, 0.3f));
}

// MARK: Public API

static float default_unit(int prop) {
    switch (prop) {
    case FC_PROP_HOT_DOG:
    case FC_PROP_BUN:
    case FC_PROP_MUSTARD: return 0.34f / 76;           // the accepted filling length spans the 76-unit sausage
    case FC_PROP_BALL: return 0.12f / 11.5f;           // the accepted world ball radius
    case FC_PROP_GLOVE: return 0.4f * 0.38f / 43;      // the accepted glove width (0.4 head heights) spans 43 units
    case FC_PROP_BAT: return 0.84f / 181.5f;           // grip midpoint to tip, as accepted
    case FC_PROP_COLLECTIBLE_BODY:
    case FC_PROP_COLLECTIBLE_HEAD: return 0.34f / 70;  // the accepted collectible height spans the 70-unit stack
    case FC_PROP_PHONE: return 0.08f / 30;             // the accepted screen width spans 30 units
    default: return 0.004f;
    }
}

int fc_prop_parts(int prop, const fc_params *params, fc_part *out, int cap) {
    plist L = {out, out ? cap : 0, 0, (float)P(params, "prop.unit", default_unit(prop))};
    int detail = (int)P(params, "prop.detail", 0);
    int field = P(params, "prop.fieldFinish", 0) > 0.5;
    switch (prop) {
    case FC_PROP_HOT_DOG: hot_dog(&L, detail); break;
    case FC_PROP_BUN: bun(&L, 1); break;
    case FC_PROP_MUSTARD: mustard(&L); break;
    case FC_PROP_BALL: ball(&L, detail); break;
    case FC_PROP_GLOVE:
        if (field) field_glove(&L);
        else glove(&L);
        break;
    case FC_PROP_BAT:
        if (field) field_bat(&L);
        else bat(&L);
        break;
    case FC_PROP_COLLECTIBLE_BODY: collectible_body(&L, (int)P(params, "collectible.lit", 0), field); break;
    case FC_PROP_COLLECTIBLE_HEAD: collectible_head(&L, field); break;
    case FC_PROP_PHONE: phone(&L); break;
    default: break;
    }
    return L.n;
}

/// One continuous welt. Each pair of stitches leans along the local tangent and follows the leather
/// around both waists. The welt's edges sink into the ball to avoid gaps at grazing angles.
static void stitched_ball(fc_mesh *mesh, float u) {
    enum { COUNT = 64 };
    float r = 11.5f * u;
    ellipsoid(mesh, FC_SLOT_BALL, frame_identity(), V3(r, r, r), 16, 28);
    v3 path[COUNT], side[COUNT];
    for (int i = 0; i < COUNT; i++) path[i] = seam_point((float)FC_TAU * i / COUNT, r + 0.08f * u);
    for (int i = 0; i < COUNT; i++) {
        v3 tangent = sub(path[(i + 1) % COUNT], path[(i + COUNT - 1) % COUNT]);
        side[i] = norm(cross(tangent, path[i]));
    }
    for (int i = 0; i < COUNT; i++) {
        int j = (i + 1) % COUNT;
        v3 a = path[i], b = path[j], normal = norm(add(a, b)), along = norm(sub(b, a));
        for (int s = -1; s <= 1; s += 2) {
            v3 left = scale(norm(madd(a, side[i], s * 0.29f * u)), r - 0.16f * u);
            v3 right = scale(norm(madd(b, side[j], s * 0.29f * u)), r - 0.16f * u);
            quad(mesh, FC_SLOT_SEAM, a, b, right, left, madd(normal, side[i], s * 0.42f));
            v3 tip = madd(madd(a, side[i], s * 1.34f * u), along, 0.78f * u);
            tip = scale(norm(tip), r + 0.055f * u);
            v3 lo = madd(tip, along, -0.14f * u), hi = madd(tip, along, 0.14f * u);
            quad(mesh, FC_SLOT_SEAM, madd(a, along, -0.22f * u), madd(a, along, 0.22f * u), hi, lo, normal);
            // Carry the thread back into the leather at the tip, including at the silhouette.
            tri_n(mesh, FC_SLOT_SEAM, lo, hi, scale(norm(madd(tip, side[i], s * 0.22f * u)), r - 0.17f * u), normal);
        }
    }
}

static v3 phone_badge(const void *ctx, float x, float y, float lift) {
    float u = *(const float *)ctx;
    // Scale the full-size mark's 2 mm overlay separation to a tenth of a study unit.
    return V3(-x, y, -2.3f * u - lift * (0.1f * u / 0.002f));
}

static void field_phone(fc_mesh *mesh, float u) {
    // Trace the bumper from the matte reverse over the gold keyline to the square corners of the
    // 30 x 60 opening. Each pair of rings shares its edge, with no face behind the live glass.
    static const struct { float radius, z; int slot; } profile[] = {
        {2.8f, -2.2f, FC_SLOT_PHONE_BACK}, {3.5f, -1.5f, FC_SLOT_PHONE_BUMPER},
        {3.5f, 0.35f, FC_SLOT_PHONE_BUMPER}, {3.2f, 0.75f, FC_SLOT_PAINT},
        {2.7f, 0.85f, FC_SLOT_PAINT}, {0, 0.85f, FC_SLOT_PHONE_BUMPER}
    };
    v3 rings[2][20];
    for (size_t k = 0; k < sizeof(profile) / sizeof(profile[0]); k++) {
        v3 *ring = rings[k % 2], *prev = rings[1 - k % 2];
        float x = (profile[k].radius == 0) ? 15 : 13.5f;
        for (int i = 0; i < 20; i++) {
            int corner = i / 5;
            float a = (float)FC_TAU * (4 * corner + i % 5) / 16;
            float cx = (corner == 0 || corner == 3) ? x : -x, cy = corner < 2 ? x + 15 : -x - 15;
            ring[i] = scale(V3(cx + profile[k].radius * cosf(a), cy + profile[k].radius * sinf(a), profile[k].z), u);
        }
        for (int i = 0; i < 20; i++) {
            int j = (i + 1) % 20;
            if (!k) tri(mesh, profile[k].slot, V3(0, 0, ring[i].z), ring[j], ring[i]);
            else quad(mesh, profile[k].slot, prev[i], prev[j], ring[j], ring[i], V3(0, 0, 0));
        }
    }
    box_aa(mesh, FC_SLOT_SCREEN, scale(V3(-15, -30, 0.7f), u), scale(V3(15, 30, 1.1f), u));

    // Lens in a brass collar, a flash and the home club's folded tab.
    tube(mesh, FC_SLOT_PAINT, scale(V3(10.5f, 25.5f, -2), u), scale(V3(10.5f, 25.5f, -2.45f), u), 3.2f * u, 3 * u, 16, 1);
    tube(mesh, FC_SLOT_HOME, scale(V3(10.5f, 25.5f, -2.3f), u), scale(V3(10.5f, 25.5f, -2.6f), u), 2.5f * u, 2.33f * u, 16, 1);
    tube(mesh, FC_SLOT_HOME_ACCENT, scale(V3(11.3f, 26.3f, -2.5f), u), scale(V3(11.3f, 26.3f, -2.65f), u), 0.5f * u, 0.5f * u, 8, 1);
    tube(mesh, FC_SLOT_HOME_ACCENT, scale(V3(4.8f, 25.5f, -2), u), scale(V3(4.8f, 25.5f, -2.4f), u), u, u, 12, 1);
    mark_home_cut(mesh, phone_badge, &u, 10 * u, FC_SLOT_HOME_ACCENT, FC_SLOT_PAINT, FC_SLOT_PHONE_BACK, 0, 1);
}

void fc_build_prop(fc_mesh *mesh, int prop, const fc_params *params) {
    if (!mesh) return;
    if (P(params, "prop.fieldFinish", 0) > 0.5) {
        float unit = (float)P(params, "prop.unit", default_unit(prop));
        if (prop == FC_PROP_BALL) {
            stitched_ball(mesh, unit);
            return;
        }
        if (prop == FC_PROP_PHONE) {
            field_phone(mesh, unit);
            return;
        }
        if (prop == FC_PROP_HOT_DOG || prop == FC_PROP_BUN) {
            split_roll(mesh, unit);
            if (prop == FC_PROP_HOT_DOG) filling(mesh, unit);
            return;
        }
        if (prop == FC_PROP_MUSTARD) {
            mustard_fold(mesh, unit);
            return;
        }
    }
    int n = fc_prop_parts(prop, params, NULL, 0);
    if (n <= 0) return;
    fc_part parts[128];
    if (n > 128) n = 128;
    fc_prop_parts(prop, params, parts, n);
    // Tessellation: "prop.rings" and "prop.segments" for ordinary parts; chain links (names ending in "~") are small
    // and overlap, so they take about half as many.
    int rings = (int)P(params, "prop.rings", 8), segments = (int)P(params, "prop.segments", 14);
    if (rings < 3) rings = 3;
    if (segments < 5) segments = 5;
    for (int i = 0; i < n; i++) {
        const fc_part *p = &parts[i];
        v3 c = V3(p->centre[0], p->centre[1], p->centre[2]);
        v3 ax = V3(p->ax[0], p->ax[1], p->ax[2]), ay = V3(p->ay[0], p->ay[1], p->ay[2]), az = V3(p->az[0], p->az[1], p->az[2]);
        if (p->shape == 1) {
            box(mesh, p->slot, c, ax, ay, az, p->radii[0], p->radii[1], p->radii[2]);
        } else {
            frame3 f = {c, ax, ay, az};
            size_t len_ = strlen(p->name);
            int chain = len_ > 0 && p->name[len_ - 1] == '~';
            int r = chain ? (rings / 2 > 3 ? rings / 2 : 3) : rings, sg = chain ? (segments / 2 > 5 ? segments / 2 : 5) : segments;
            ellipsoid(mesh, p->slot, f, V3(p->radii[0], p->radii[1], p->radii[2]), r, sg);
        }
    }
}
