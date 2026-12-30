// Field's faceted bullpen car. All pieces use the existing wheel, launch and strut
// frames. Heights on the shell are measured from the road until converted by G.
#include "fc_car.h"

static const v3 up = {0, 1, 0}, right = {1, 0, 0}, aft = {0, 0, 1};

// Each bent strip has a hard crease between successive panels. Use the same
// normal across a panel's diagonal, including the mirrored half of the car.
static void panel(fc_mesh *m, int slot, v3 a, v3 b, v3 c, v3 d, v3 outside) {
    v3 n = cross(sub(c, a), sub(d, b));
    quad(m, slot, a, b, c, d, dot(n, outside) < 0 ? scale(n, -1) : n);
}

static void span(fc_mesh *m, int slot, float w, float y0, float z0, float y1, float z1, v3 outside) {
    panel(m, slot, V3(-w, y0, z0), V3(w, y0, z0), V3(w, y1, z1), V3(-w, y1, z1), outside);
}

static void plate(fc_mesh *m, int slot, float x, float y, float z, float w, float h) {
    quad(m, slot, V3(x - w, y - h, z), V3(x + w, y - h, z), V3(x + w, y + h, z), V3(x - w, y + h, z), V3(0, 0, z > 0 ? 1 : -1));
}

// One section of a fender. The opening clears the wheel at full suspension
// travel. Its four chords are outside the tyre even halfway along an edge.
typedef struct {
    float z, width, bottom, shoulder, inner;
} section;

static void fender(fc_mesh *m, const car *c, int side) {
    float f = -c->front, b = c->back, r = c->archA, k = r * 0.70710678f;
    float sill = c->floorY, spring = c->hub + c->travel, peak = c->crown;
    float w = c->side + 0.19f, door = w - 0.025f;
    const section path[] = {
        {c->noseZ, w - 0.15f, sill, c->nose, c->nose},
        {f - r, w - 0.04f, spring, 0.74f, 0.62f},
        {f - k, w, spring + k, peak - 0.10f, 0.88f},
        {f, w, spring + r, peak, peak - 0.055f},
        {f + k, w, spring + k, peak - 0.10f, 0.90f},
        {f + r, door, spring, 0.72f, 0.72f},
        {-0.29f, door, sill, 0.57f, 0.61f},
        {0.32f, door, sill, 0.62f, 0.65f},
        {b - r, door, spring, 0.82f, c->deck},
        {b - k, w + 0.02f, spring + k, peak - 0.085f, 0.92f},
        {b, w + 0.02f, spring + r, peak, peak - 0.055f},
        {b + k, w + 0.02f, spring + k, peak - 0.085f, 0.93f},
        {b + r, w, spring, 0.89f, c->deck},
        {c->tailZ, w - 0.02f, sill, c->deck, c->deck}
    };
    v3 outer = V3(side, 0, 0);
    v3 prev[4] = {0};
    float floor = G(c, sill);
    int count = (int)(sizeof path / sizeof path[0]);
    for (int i = 0; i < count; ++i) {
        section p = path[i];
        v3 q[] = {
            V3(side * p.width, G(c, p.bottom), p.z),
            V3(side * p.width, G(c, p.shoulder - 0.06f), p.z),
            V3(side * (p.width - 0.075f), G(c, p.shoulder), p.z),
            V3(side * c->well, G(c, p.inner), p.z)
        };
        if (i) {
            // Opposing splashes run over the left front and the right rear arch.
            int accent = c->splash && (side < 0 ? i <= 4 : i >= 10);
            int edge = accent ? FC_SLOT_SPLASH : FC_SLOT_PAINT;
            int top = accent && (side < 0 ? i >= 3 : i <= 12) ? FC_SLOT_SPLASH : FC_SLOT_PAINT;
            panel(m, edge, prev[0], q[0], q[1], prev[1], outer);
            panel(m, edge, prev[1], q[1], q[2], prev[2], up);
            panel(m, top, prev[2], q[2], q[3], prev[3], up);
            // Inner wheel well and the raised lip beside the hood or tail deck.
            v3 start = V3(prev[3].x, floor, prev[3].z), end = V3(q[3].x, floor, q[3].z);
            if ((i >= 2 && i <= 5) || (i >= 9 && i <= 12)) {
                v3 a = V3(side * c->well, prev[0].y, prev[0].z), b0 = V3(side * c->well, q[0].y, q[0].z);
                panel(m, FC_SLOT_TRIM, prev[0], q[0], b0, a, V3(0, -1, 0));
                // The well is dark from outside, body-coloured beside the hood.
                v3 liner = scale(outer, 0.004f);
                panel(m, FC_SLOT_TRIM, add(start, liner), add(end, liner), add(b0, liner), add(a, liner), outer);
            }
            panel(m, top, prev[3], q[3], end, start, scale(outer, -1));
        }
        if (i == 0 || i + 1 == count) {
            v3 inside = V3(q[3].x, q[0].y, p.z);
            v3 normal = V3(0, 0, i ? 1 : -1);
            int paint = c->splash && (i ? side > 0 : side < 0) ? FC_SLOT_SPLASH : FC_SLOT_PAINT;
            v3 outside = q[0];
            if (paint == FC_SLOT_SPLASH) {
                v3 corner = lerp3(q[0], q[1], 0.46f), cut = lerp3(inside, q[3], 0.1f);
                panel(m, FC_SLOT_PAINT, inside, q[0], corner, cut, normal);
                inside = cut;
                outside = corner;
            }
            panel(m, paint, inside, outside, q[1], q[3], normal);
            tri_n(m, paint, q[3], q[1], q[2], normal);
        }
        for (int j = 0; j < 4; ++j) prev[j] = q[j];
    }
    // Each arch ends in two vertical legs. Bring the adjacent side panels
    // down to the sill and close the returns into the wheel wells.
    const int ends[] = {1, 5, 8, 12};
    for (int i = 0; i < 4; ++i) {
        int index = ends[i], dir = i % 2 ? 1 : -1;
        section edge = path[index], adjacent = path[index + dir];
        v3 foot = V3(side * edge.width, floor, edge.z), tip = V3(foot.x, G(c, spring), edge.z);
        v3 inside = V3(side * c->well, floor, edge.z);
        tri_n(m, FC_SLOT_PAINT, foot, V3(side * adjacent.width, floor, adjacent.z), tip, outer);
        panel(m, FC_SLOT_TRIM, foot, inside, V3(inside.x, tip.y, edge.z), tip, V3(0, 0, -dir));
    }
    float z0 = f + r, z1 = b - r;
    // Flat door insert with a jagged red speed flash.
    float x = side * (door + 0.004f);
    v3 a = V3(x, floor, z0), b0 = V3(x, floor, z1), d = V3(x, floor + 0.105f, z0), e = V3(x, floor + 0.21f, z1);
    panel(m, FC_SLOT_TRIM, a, b0, e, d, outer);
    panel(m, FC_SLOT_LAMP, d, e, add(e, V3(0, 0.024f, 0)), add(d, V3(0, 0.024f, 0)), outer);
    if (c->splash) {
        float dir = side < 0 ? 1 : -1;
        v3 p = V3(x, G(c, 0.50f), -0.59f * dir);
        panel(m, FC_SLOT_SPLASH, p, V3(x, G(c, 0.42f), -0.50f * dir), V3(x, G(c, 0.39f), 0.50f * dir),
              V3(x, G(c, 0.54f), -0.15f * dir), outer);
    }
}

// The six original hood inks on a 24-unit grid. Each stroke is a small panel
// parallel to the hood. Image right is -x when viewed from the grille.
static void hood_mark(fc_mesh *m, const car *c) {
    static const struct { int ink, layer, x, y, w, h; } strokes[] = {
        // Cyan keyline and the white sticker.
        {FC_SLOT_HOOD_CYAN, 0, 4, 5, 17, 13}, {FC_SLOT_HOOD_CYAN, 0, 6, 3, 13, 17},
        {FC_SLOT_HOOD_WHITE, 1, 3, 6, 17, 12}, {FC_SLOT_HOOD_WHITE, 1, 5, 4, 13, 16},
        // Sprout, boots and outstretched hands.
        {FC_SLOT_HOOD_BLACK, 2, 9, 1, 4, 4}, {FC_SLOT_HOOD_BLACK, 2, 13, 0, 3, 4},
        {FC_SLOT_HOOD_GREEN, 3, 10, 2, 2, 2}, {FC_SLOT_HOOD_GREEN, 3, 13, 1, 2, 3},
        {FC_SLOT_HOOD_BLACK, 2, 6, 18, 4, 4}, {FC_SLOT_HOOD_BLACK, 2, 14, 18, 4, 4},
        {FC_SLOT_HOOD_BLACK, 2, 3, 21, 7, 3}, {FC_SLOT_HOOD_BLACK, 2, 14, 20, 7, 3},
        {FC_SLOT_HOOD_GREEN, 3, 4, 22, 5, 1}, {FC_SLOT_HOOD_GREEN, 3, 15, 21, 5, 1},
        {FC_SLOT_HOOD_BLACK, 2, 0, 8, 5, 4}, {FC_SLOT_HOOD_BLACK, 2, 19, 13, 5, 4},
        {FC_SLOT_HOOD_GOLD, 3, 1, 9, 3, 2}, {FC_SLOT_HOOD_GOLD, 3, 20, 14, 3, 2},
        // Stepped outline, gold face, eyes and grin.
        {FC_SLOT_HOOD_BLACK, 2, 4, 7, 16, 10}, {FC_SLOT_HOOD_BLACK, 2, 6, 5, 12, 14},
        {FC_SLOT_HOOD_BLACK, 2, 8, 4, 8, 16}, {FC_SLOT_HOOD_GOLD, 3, 5, 8, 14, 8},
        {FC_SLOT_HOOD_GOLD, 3, 7, 6, 10, 12}, {FC_SLOT_HOOD_GOLD, 3, 9, 5, 6, 14},
        {FC_SLOT_HOOD_WHITE, 4, 7, 8, 1, 2}, {FC_SLOT_HOOD_BLACK, 4, 9, 10, 2, 2},
        {FC_SLOT_HOOD_BLACK, 4, 14, 9, 2, 2}, {FC_SLOT_HOOD_BLACK, 4, 8, 13, 2, 2},
        {FC_SLOT_HOOD_BLACK, 4, 10, 14, 5, 2}, {FC_SLOT_HOOD_BLACK, 4, 14, 13, 2, 2},
        {FC_SLOT_HOOD_BLACK, 4, 16, 12, 1, 2}, {FC_SLOT_HOOD_RED, 1, 1, 16, 3, 1},
        {FC_SLOT_HOOD_RED, 1, 2, 18, 2, 1}, {FC_SLOT_HOOD_RED, 1, 20, 5, 3, 1},
        {FC_SLOT_HOOD_RED, 1, 21, 7, 3, 1}
    };
    float step = (c->cabinFront - c->noseZ - 0.16f) / 24;
    float slope = (c->cowl - c->nose) / (c->cabinFront - c->noseZ);
    for (size_t i = 0; i < sizeof strokes / sizeof strokes[0]; ++i) {
        float x = (12 - strokes[i].x) * step, x1 = x - strokes[i].w * step;
        float z = c->cabinFront - 0.08f - strokes[i].y * step, z1 = z - strokes[i].h * step;
        float y = G(c, c->nose) + (z - c->noseZ) * slope + 0.006f + 0.002f * strokes[i].layer;
        float y1 = y + (z1 - z) * slope;
        panel(m, strokes[i].ink, V3(x, y, z), V3(x1, y, z), V3(x1, y1, z1), V3(x, y1, z1), up);
    }
}

static void racing_stripes(fc_mesh *m, float y0, float z0, float y1, float z1) {
    for (int s = -1; s <= 1; s += 2) {
        float a = 0.025f * s, b = 0.175f * s, d = 0.205f * s;
        panel(m, FC_SLOT_TRIM, V3(a, y0, z0), V3(b, y0, z0), V3(b, y1, z1), V3(a, y1, z1), up);
        panel(m, FC_SLOT_LAMP, V3(b, y0, z0), V3(d, y0, z0), V3(d, y1, z1), V3(b, y1, z1), up);
    }
}

static void wing(fc_mesh *m, const car *c, int detail) {
    float y = G(c, c->deck + (float)P(c->p, "car.wingGap", 0.20));
    float z0 = c->recessZ - 0.24f, z1 = c->tailZ + 0.02f;
    if (detail) {
        for (int s = -1; s <= 1; s += 2) {
            for (int k = 0; k < 2; ++k) {
                float a = s * (k ? 0.55f : 0.52f), b = s * (k ? 0.65f : 0.55f);
                panel(m, k ? FC_SLOT_SPLASH : FC_SLOT_LAMP, V3(a, y + 0.036f, z0), V3(b, y + 0.036f, z0),
                      V3(b + s * 0.15f, y + 0.036f, z1), V3(a + s * 0.15f, y + 0.036f, z1), up);
            }
        }
        return;
    }
    box_aa(m, FC_SLOT_PAINT, V3(-0.85f, y, z0), V3(0.85f, y + 0.033f, z1));
    racing_stripes(m, y + 0.036f, z0, y + 0.036f, z1);
    for (int s = -1; s <= 1; s += 2) {
        float x = s * 0.33f;
        v3 a = V3(x, G(c, c->deck), z0 + 0.03f), b = V3(x, y, z0 + 0.22f);
        v3 spread = V3(0.038f, 0, 0), depth = V3(0, 0, 0.065f);
        panel(m, FC_SLOT_TRIM, sub(a, spread), add(a, spread), add(b, spread), sub(b, spread), aft);
        panel(m, FC_SLOT_TRIM, a, b, add(b, depth), add(a, depth), V3(s, 0, 0));
        x = s * 0.85f;
        panel(m, FC_SLOT_PAINT, V3(x, y, z0), V3(x, y, z1), V3(x, y + 0.12f, z1), V3(x, y + 0.04f, z0), V3(s, 0, 0));
    }
}

static void cockpit(fc_mesh *m, const car *c) {
    float floor = G(c, c->cabinFloor), front = c->cabinFront, back = c->cabinBack;
    float top = G(c, (float)P(c->p, "car.screenTop", 1.12)), z = (float)P(c->p, "car.screenTopZ", -0.58);
    float base = G(c, c->cowl);
    span(m, FC_SLOT_TRIM, c->well, base, front, floor, front, aft);
    span(m, FC_SLOT_TRIM, c->well, floor, front, floor, back, up);
    span(m, FC_SLOT_PAINT, c->well, floor, back, G(c, c->deck), back, V3(0, 0, -1));
    // Both the glazing and its dark border follow the same raked screen.
    span(m, FC_SLOT_GLAZING, 0.69f, base, front, top, z, up);
    span(m, FC_SLOT_TRIM, 0.70f, top - 0.021f, z - 0.019f, top + 0.006f, z, up);
    for (int s = -1; s <= 1; s += 2) {
        v3 low = V3(s * 0.69f, base, front), high = V3(s * 0.69f, top, z);
        v3 end = V3(s * 0.76f, G(c, 0.59f), 0.14f), corner = V3(s * 0.76f, G(c, 0.93f), -0.06f);
        panel(m, FC_SLOT_GLAZING, low, high, corner, end, V3(s, 0, 0));
        v3 lip = V3(s * 0.021f, 0, -0.006f);
        panel(m, FC_SLOT_TRIM, low, high, add(high, lip), add(low, lip), up);
        panel(m, FC_SLOT_TRIM, high, corner, sub(corner, V3(0, 0.02f, 0)), sub(high, V3(0, 0.02f, 0)), V3(s, 0, 0));
    }
    // Bucket under the flame driver. The centre fitting sits on the cabin floor.
    box_aa(m, FC_SLOT_TRIM, V3(c->driverX - 0.18f, floor, c->driverZ - 0.15f),
           V3(c->driverX + 0.18f, G(c, c->driverY - c->driverR - 0.015f), c->driverZ + 0.15f));
    float race = G(c, fc_mount_fitting(c->p, 0).race);
    box_aa(m, FC_SLOT_RECESS, V3(-0.14f, floor, -0.14f), V3(0.14f, race, 0.14f));
}

void fc_faceted_body(fc_mesh *m, const car *c, int detail) {
    wing(m, c, detail);
    if (detail) return;
    float f = c->noseZ, z = c->recessZ;
    float nose = G(c, c->nose), floor = G(c, c->floorY), deck = G(c, c->deck);
    span(m, FC_SLOT_PAINT, c->well, floor, f, nose, f, V3(0, 0, -1));
    span(m, FC_SLOT_PAINT, c->well, nose, f, G(c, c->cowl), c->cabinFront, up);
    span(m, FC_SLOT_PAINT, c->well, deck, c->cabinBack, deck, z, up);
    span(m, FC_SLOT_PAINT, c->well, deck, z, deck - 0.103f, z + 0.038f, aft);
    span(m, FC_SLOT_TRIM, c->well, deck, z, floor, z, aft);
    span(m, FC_SLOT_PAINT, c->well, floor + 0.081f, z, floor + 0.04f, z + 0.15f, up);
    span(m, FC_SLOT_TRIM, c->well, floor + 0.04f, z + 0.15f, floor - 0.01f, z + 0.12f, aft);
    span(m, FC_SLOT_TRIM, c->well, floor, z, floor, f, V3(0, -1, 0));
    racing_stripes(m, nose + 0.003f, f, G(c, c->cowl) + 0.003f, c->cabinFront);
    hood_mark(m, c);
    cockpit(m, c);
    // Splitter, dark grille, horizontal vent slats.
    span(m, FC_SLOT_PAINT, 0.89f, floor - 0.025f, f - 0.08f, floor + 0.04f, f + 0.02f, up);
    plate(m, FC_SLOT_TRIM, 0, nose - 0.12f, f - 0.006f, 0.43f, 0.09f);
    for (int i = -1; i <= 1; i += 2)
        plate(m, FC_SLOT_RECESS, 0, nose - 0.12f + i * 0.031f, f - 0.01f, 0.38f, 0.01f);
    float pipe = G(c, c->pipeHeight);
    plate(m, FC_SLOT_RECESS, 0, pipe + 0.05f, z + 0.002f, 0.259f, 0.12f);
    for (int i = -1; i <= 1; ++i)
        plate(m, FC_SLOT_TRIM, 0, pipe + 0.044f + i * 0.055f, z + 0.006f, 0.226f, 0.015f);
    for (int s = -1; s <= 1; s += 2) {
        fender(m, c, s);
        plate(m, FC_SLOT_TRIM, s * 0.615f, nose - 0.074f, f - 0.007f, 0.151f, 0.056f);
        plate(m, FC_SLOT_LAMP, s * 0.615f, nose - 0.074f, f - 0.011f, 0.128f, 0.035f);
        // Inset twin lamps and an ivory surround on each rear quarter.
        float y = deck - 0.14f;
        plate(m, FC_SLOT_LAMP, s * 0.75f, y, c->tailZ + 0.004f, 0.148f, 0.082f);
        plate(m, FC_SLOT_TRIM, s * 0.75f, y, c->tailZ + 0.007f, 0.138f, 0.073f);
        for (int i = -1; i <= 1; i += 2)
            plate(m, FC_SLOT_LAMP_REAR, s * 0.75f, y + i * 0.034f, c->tailZ + 0.01f, 0.123f, 0.023f);
        // Four bevels from the fascia to a square brass lip whose corners
        // sit on the original 55 mm circle around each bubble emitter.
        float r = 0.055f * 0.70710678f;
        v3 centre = V3(s * c->pipeSide, pipe, c->pipeBack);
        const v3 corners[] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}};
        for (int i = 0; i < 4; ++i) {
            v3 a = corners[i], b = corners[(i + 1) % 4], base = V3(centre.x, pipe, z);
            panel(m, FC_SLOT_RIM, madd(base, a, 0.078f), madd(base, b, 0.078f), madd(centre, b, r), madd(centre, a, r), aft);
        }
        plate(m, FC_SLOT_RECESS, centre.x, pipe, z + 0.003f, r, r);
        // Two slashes above the outlets.
        float x = s * 0.26f;
        for (int i = 0; i < 2; ++i, x += s * 0.10f)
            panel(m, FC_SLOT_LAMP, V3(x, pipe + 0.18f, z + 0.004f), V3(x + s * 0.05f, pipe + 0.18f, z + 0.004f),
                  V3(x + s * 0.11f, pipe + 0.28f, z + 0.004f), V3(x + s * 0.06f, pipe + 0.28f, z + 0.004f), aft);
    }
}

// Short runs of four, six or eight flat sides replace turned parts. The local
// y axis is the spindle. A flat end uses only (sides - 2) triangles.
// A slot colours the span from the previous ring. A negative first slot
// omits the hidden base. A lone ring is a painted disc.
typedef struct { float y, radius; int slot; } band;

static void ring(fc_mesh *m, frame3 f, int sides, float stretch, const band *profile, int count) {
    v3 rim[2][8];
    for (int row = 0; row < count; ++row) {
        v3 *a = rim[(row + 1) % 2], *b = rim[row % 2];
        for (int i = 0; i < sides; ++i) {
            float t = (float)(FC_TAU * i / sides), r = profile[row].radius;
            b[i] = frame_point(f, V3(r * cosf(t), profile[row].y, r * stretch * sinf(t)));
        }
        if (row) {
            for (int i = 0; i < sides; ++i) {
                int j = (i + 1) % sides;
                quad(m, profile[row].slot, a[i], b[i], b[j], a[j], V3(0, 0, 0));
            }
        }
        if ((row == 0 || row == count - 1) && profile[row].slot >= 0) {
            v3 normal = row == 0 && count > 1 ? scale(f.y, -1) : f.y;
            for (int i = 0; i < sides / 2 - 1; ++i)
                quad(m, profile[row].slot, b[i], b[i + 1], b[sides - 2 - i], b[sides - 1 - i], normal);
        }
    }
}

void fc_faceted_wheel(fc_mesh *m, float r, float w) {
    frame3 f = {V3(0, 0, 0), up, right, V3(0, 0, -1)};
    const band tyre[] = {{-w, r, FC_SLOT_TYRE}, {w, r, FC_SLOT_TYRE}};
    ring(m, f, 8, 1, tyre, 2);
    // The ivory whitewall, brass rim, dark hub and swept spokes are painted
    // on the outward face. Each wheel still rolls about its own local x axis.
    const band ink[] = {{w + 0.003f, r * 0.86f, FC_SLOT_LAMP}, {w + 0.006f, r * 0.76f, FC_SLOT_RIM},
                        {w + 0.009f, r * 0.64f, FC_SLOT_HUB}, {w + 0.015f, r * 0.16f, FC_SLOT_SPLASH}};
    for (int i = 0; i < 4; ++i) ring(m, f, i == 3 ? 4 : 8, 1, &ink[i], 1);
    for (int i = 0; i < 5; ++i) {
        float t = (float)(FC_TAU * i / 5);
        frame3 spoke = {V3(w + 0.012f, 0, 0), V3(0, cosf(t), sinf(t)), V3(0, -sinf(t), cosf(t)), right};
        quad(m, FC_SLOT_SPOKE, frame_point(spoke, V3(0, -0.025f, 0)), frame_point(spoke, V3(r * 0.58f, -0.085f, 0)),
             frame_point(spoke, V3(r * 0.66f, -0.037f, 0)), frame_point(spoke, V3(0.025f, 0.03f, 0)), right);
    }
}

static void housing(fc_mesh *m, const fc_params *p) {
    const band dish[] = {{-0.18f, 0.26f, FC_SLOT_DISH_PANEL}, {-0.012f, 0.28f, FC_SLOT_DISH_PANEL},
                         {0.016f, 0.28f, FC_SLOT_LAMP}, {0.06f, 0.29f, FC_SLOT_DISH_EDGE}, {0.19f, 0.14f, FC_SLOT_DISH_TOP}};
    frame3 f = frame_identity();
    ring(m, f, 8, 1.17f, dish, 5);
    const band knob[] = {{0.19f, 0.06f, -1}, {0.235f, 0.042f, FC_SLOT_DISH_EDGE}};
    ring(m, f, 4, 1, knob, 2);
    // Match the existing bearing, arm and Whaley's cradle behind the lid.
    const band bearing[] = {{-0.25f, 0.09f, FC_SLOT_TRIM}, {-0.18f, 0.20f, FC_SLOT_TRIM}};
    ring(m, f, 4, 1, bearing, 2);
    float y = (float)P(p, "mount.whaleyUnder", 0.08);
    f.o = V3(0, 0, 0.6f);
    const band seat[] = {{y - 0.065f, 0.18f, FC_SLOT_TRIM}, {y - 0.012f, 0.27f, FC_SLOT_TRIM}};
    ring(m, f, 6, 1, seat, 2);
    beam(m, FC_SLOT_TRIM, V3(0, -0.06f, 0.29f), V3(0, y - 0.04f, 0.49f), 0.10f, 0.052f, up);
}

void fc_faceted_mount(fc_mesh *m, const fc_params *params, int part) {
    fc_fitting t = fc_mount_fitting(params, 0);
    frame3 f = frame_identity();
    if (part == 0) {
        housing(m, params);
    } else if (part == 1) {
        // Barrel along -z. Return the muzzle lip inward to a recessed bore.
        f.y = V3(0, 0, -1);
        f.z = up;
        const band barrel[] = {{-0.45f, 0.078f, FC_SLOT_TRIM}, {0.31f, 0.078f, FC_SLOT_RIM},
                               {0.42f, 0.095f, FC_SLOT_SPLASH},
                               {0.50f, 0.095f, FC_SLOT_LAMP}, {0.494f, 0.064f, FC_SLOT_LAMP},
                               {0.42f, 0.060f, FC_SLOT_RECESS}};
        ring(m, f, 6, 1, barrel, 6);
    } else if (part == 2) {
        const band table[] = {{0, 0.13f, -1}, {0.009f, 0.13f, FC_SLOT_TRIM}, {0.024f, 0.13f, FC_SLOT_LAMP},
                              {t.lower, 0.07f, FC_SLOT_SPLASH}};
        ring(m, f, 4, 1, table, 4);
    } else if (part >= 3 && part <= 5) {
        int k = part - 3;
        float r = t.radius[k], end = k == 2 ? 0 : t.stage[k];
        const band tube[] = {{end - t.stage[k], r, -1}, {end - 0.085f, r, k == 1 ? FC_SLOT_RIM : FC_SLOT_TRIM},
                             {end - 0.059f, r, FC_SLOT_LAMP}, {end, r, FC_SLOT_SPLASH}};
        ring(m, f, 4, 1, tube, 4);
    }
}
