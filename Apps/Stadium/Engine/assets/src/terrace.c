// Field's concourse awnings, folded bunting and tier edges. All dimensions are metres. Like fc_venue.c,
// measure bearings in turns clockwise from centre field. Only the last step maps stadium Z to scene -Z.

#include "stadium/daylight.h"
#include "clubhouse.h"

#include <math.h>

#define TAU 6.28318530718f

typedef struct terrace {
    sc_art *art;
    float cx, cz;
    int navy, blue, paper, gold, shade, dark, sun, stone, shadow, enamel;
} terrace;

typedef struct edge {
    float r, y;
} edge;

static int home_paint(terrace *t, const sc_package *pkg, sc_roles *roles, const char *key, const double fallback[3]) {
    double rgb[3];
    bool from = sc_recipe_colour(pkg, "team.home", key, fallback, rgb, roles);
    return sc_art_unlit(t->art, key, rgb, from);
}

/// Span two radial sections. The edge runs from bottom to top on inward faces, from the field out on treads.
static void span(terrace *t, int colour, float a, float b, edge l0, edge l1, edge r0, edge r1) {
    float ax = sinf(a * TAU), az = -cosf(a * TAU), bx = sinf(b * TAU), bz = -cosf(b * TAU);
    const float corners[4][3] = {
        {t->cx + l0.r * ax, l0.y, t->cz + l0.r * az}, {t->cx + r0.r * bx, r0.y, t->cz + r0.r * bz},
        {t->cx + r1.r * bx, r1.y, t->cz + r1.r * bz}, {t->cx + l1.r * ax, l1.y, t->cz + l1.r * az},
    };
    float dr = l1.r - l0.r, dy = l1.y - l0.y, length = hypotf(dr, dy);
    float mid = (a + b) * (TAU / 2);
    const float facing[3] = {-sinf(mid) * dy / length, dr / length, cosf(mid) * dy / length};
    sc_art_quad(t->art, colour, corners, facing);
}

static void band(terrace *t, int colour, float a, float b, float r0, float y0, float r1, float y1) {
    edge bottom = {r0, y0}, top = {r1, y1};
    span(t, colour, a, b, bottom, top, bottom, top);
}

/// Three nested curved hems. The alternate panels fold in toward the riser. Keep the bottom hem
/// above the seated heads one tier down, and the top just under the overhanging lip.
static void bunting(terrace *t, float a, float b, float r, float y) {
    static const float depth[] = {0.08f, 0.33f, 0.51f, 0.63f, 0.67f, 0.63f, 0.51f, 0.33f, 0.08f};
    edge last[4];
    for (int i = 0; i <= 8; i++) {
        float d = depth[i], fold = r - (i % 2 ? 0.17f : 0.10f);
        edge hem[4] = {{fold, y - d}, {fold, y - d * 0.74f}, {fold, y - d * 0.50f}, {fold, y}};
        if (i) {
            int paint[] = {i % 2 ? t->blue : t->navy, t->paper, i % 2 ? t->gold : t->sun};
            float left = a + (b - a) * (i - 1) / 8, right = a + (b - a) * i / 8;
            for (int j = 0; j < 3; j++) {
                span(t, paint[j], left, right, last[j], last[j + 1], hem[j], hem[j + 1]);
            }
        }
        for (int k = 0; k < 4; k++) {
            last[k] = hem[k];
        }
    }
}

/// The eight stairways fall halfway between seat centres. Find the distance to the nearest aisle on the ring.
static float aisle_distance(const sc_stands *stands, int every, float mid, float r) {
    float pitch = 1.0f / stands->seats;
    float first = (float)sc_fixed_to_double(stands->start) - (every / 2 - 0.5f) * pitch;
    return fabsf(remainderf(mid - first, every * pitch)) * TAU * r;
}

/// Follow the joints of fc_venue's 2.3 m pads. A pair of diagonal stripes on every fifth
/// pad sits above the lower boundary wall, clear of the rolled top and gold coping.
static void wall_stripes(terrace *t, float face, float top) {
    float padding = face - 0.12f;
    int count = (int)floorf(TAU * padding / 2.3f);
    float r = padding - 0.05f;
    for (int i = 2; i < count; i += 5) {
        float mid = TAU * (i + 0.5f) / count, s = sinf(mid), c = cosf(mid);
        float x = t->cx + r * s, z = t->cz - r * c;
        const float normal[3] = {-s, 0, c};
        for (int j = 0; j < 2; j++) {
            float a = j * 0.48f - 0.64f, b = a + 0.36f, lean = 0.44f;
            const float q[][3] = {
                {x + a * c, top - 0.94f, z + a * s}, {x + b * c, top - 0.94f, z + b * s},
                {x + (b + lean) * c, top - 0.40f, z + (b + lean) * s}, {x + (a + lean) * c, top - 0.40f, z + (a + lean) * s},
            };
            sc_art_quad(t->art, j ? t->paper : t->gold, q, normal);
        }
    }
}

/// Recess the enamel panels below the projecting lip. Leave a strip of the original
/// concrete between bays and turn the bottom edge back towards the riser.
static void riser(terrace *t, float a, float b, float face, float top) {
    float joint = 0.05f / (face * TAU);
    float r = face - 0.065f;
    a += joint;
    b -= joint;
    band(t, t->dark, a, b, face - 0.02f, top - 1.15f, r, top - 1.06f);
    band(t, t->enamel, a, b, r, top - 1.06f, r, top - 0.48f);
    band(t, t->navy, a, b, r, top - 0.48f, r, top - 0.19f);
}

static void tiers(terrace *t, const sc_stands *stands, int piers, int every, float half) {
    for (int row = 0; row < stands->row_count; row++) {
        float seat = (float)sc_fixed_to_double(stands->rows[row].radius);
        float top = (float)sc_fixed_to_double(stands->rows[row].base), face = seat - 2;
        if (row == 0) {
            wall_stripes(t, face, top);
        }
        for (int i = 0; i < 2 * piers; i++) {
            float a = (float)i / (2 * piers), b = (float)(i + 1) / (2 * piers);
            float gap = aisle_distance(stands, every, (a + b) / 2, face);
            // The front coping continues under the landing. Nothing crosses an aisle on the two risers.
            if (row == 0) {
                band(t, t->gold, a, b, face - 0.20f, top - 0.12f, face - 0.20f, top + 0.05f);
            }
            if (gap < half + (b - a) * TAU * face / 2 + 0.10f) {
                continue;
            }
            // Two levels of shade below the seats, beneath the raised access landing.
            band(t, t->stone, a, b, seat - 0.81f, top + 0.006f, seat - 0.38f, top + 0.006f);
            band(t, t->shadow, a, b, seat - 0.38f, top + 0.006f, seat + 0.39f, top + 0.006f);
            if (row > 0) {
                riser(t, a, b, face, top);
                band(t, row == 1 ? t->blue : t->navy, a, b, face - 0.11f, top - 0.21f, face - 0.11f, top - 0.06f);
                band(t, t->paper, a, b, face - 0.11f, top - 0.06f, face, top + 0.005f);
                if ((i + 2 * row) % 4 == 0) {
                    bunting(t, a, b, face, top - 0.21f);
                }
            }
        }
    }
}

/// Louvered shades over the concourse. The return below each roof breaks at the piers.
/// Aisles retain their own entrance lintels and clear passages, and the garden opens to the sky.
static void awnings(terrace *t, const sc_stands *stands, const fc_params *p, int piers, int every, float half, float wall, float y, float unit) {
    float from = (float)fc_params_get(p, "gap.from", -8.0 / 360), to = (float)fc_params_get(p, "gap.to", 48.0 / 360);
    float glass = y + unit * (float)fc_params_get(p, "shell.lintelHigh", 1.6);
    float high = y + unit * (float)fc_params_get(p, "shell.glassTop", 2.6);
    float jamb = unit * (float)fc_params_get(p, "shell.pier", 0.2) / (2 * TAU * wall);
    for (int k = 0; k < piers; k++) {
        float mid = remainderf((k + 0.5f) / piers, 1);
        if (mid > from && mid < to) {
            continue;
        }
        float a = (float)k / piers + jamb, b = (float)(k + 1) / piers - jamb;
        band(t, t->navy, a, b, wall - 0.13f, high, wall - 0.13f, high + 0.29f);
        if (aisle_distance(stands, every, mid, wall) < half + 2) {
            continue;
        }
        band(t, t->shade, a, b, wall - 0.09f, glass - 0.88f, wall - 0.09f, glass);
        float lip = wall - 0.94f;
        int panels = 5;
        for (int j = 0; j < panels; j++) {
            float l = a + (b - a) * j / panels, r = a + (b - a) * (j + 1) / panels;
            int colour = j == 1 || j == 3 ? t->paper : (k % 3 == 0 ? t->gold : t->blue);
            band(t, colour, l, r, lip, glass - 0.28f, wall, glass + 0.12f);
            band(t, colour, l, r, lip, glass - 0.53f, lip, glass - 0.28f);
            band(t, t->navy, l, r, wall, glass - 0.05f, lip, glass - 0.53f);
        }
    }
}

/// The sign is vector art. Its five non-overlapping regions share the same curved surface,
/// so no depth offsets are needed between the original word, outlines and spray paint.
static void sign_ink(terrace *t, const char *name, unsigned rgb, const uint16_t triangles[][6], size_t count,
                     float mid, float r, float centre, float height) {
    double srgb[3] = {(rgb >> 16) / 255.0, (rgb >> 8 & 255) / 255.0, (rgb & 255) / 255.0};
    int paint = sc_art_unlit(t->art, name, srgb, false);
    float scale = height / (8 * 288);
    const float normal[3] = {-sinf(mid * TAU), 0, cosf(mid * TAU)};
    for (size_t i = 0; i < count; i++) {
        float q[3][3];
        for (int j = 0; j < 3; j++) {
            float angle = mid * TAU + (triangles[i][j * 2] - 8 * 512) * scale / r;
            q[j][0] = t->cx + r * sinf(angle);
            q[j][1] = centre + (8 * 144 - triangles[i][j * 2 + 1]) * scale;
            q[j][2] = t->cz - r * cosf(angle);
        }
        sc_art_triangle(t->art, paint, (const float (*)[3])q, normal);
    }
}

static void clubhouse(terrace *t, const fc_params *p, float wall, float y, float unit) {
    float from = (float)fc_params_get(p, "fascia.from", 12.0 / 360), to = (float)fc_params_get(p, "fascia.to", 44.0 / 360);
    float front = wall + (float)fc_params_get(p, "shell.thickness", 0.6) + (float)fc_params_get(p, "fascia.setback", 2.5);
    float top = y + unit * (float)fc_params_get(p, "fascia.height", 2.6);
    float base = top - (float)fc_params_get(p, "fascia.band", 2.4);
    // Keep the freestanding letters clear of the roof lip and its supporting wall.
    float ink = front - 0.78f;
    const float up = 1.35f, down = 0.95f;
    float height = fminf(top - base + up + down - 0.38f, (to - from) * TAU * ink * (10.0f / 24) * (288.0f / 1024));
    float centre = (base + top + up - down) / 2 - 0.08f;
#define INK(part, rgb) sign_ink(t, #part, rgb, part, sizeof part / sizeof part[0], (from + to) / 2, ink, centre, height)
    INK(margoRed, 0xff245e);
    INK(margoCyan, 0x24ebff);
    INK(margoBlack, 0x000000);
    INK(vesBlue, 0x0041c4);
    INK(vesPaint, 0xe00053);
#undef INK
}

void sc_field_terrace(const sc_package *pkg, sc_art *art, sc_roles *roles) {
    sc_stands stands;
    sc_stands_stadium(&stands);
    terrace t = {.art = art, .cx = (float)sc_fixed_to_double(stands.centre.x), .cz = -(float)sc_fixed_to_double(stands.centre.z)};
    t.navy = home_paint(&t, pkg, roles, "home", (double[]){0.086, 0.243, 0.314});
    t.paper = home_paint(&t, pkg, roles, "homeAccent", (double[]){0.965, 0.937, 0.843});
    t.blue = sc_art_unlit(art, "awningTeal", (double[]){0.10, 0.39, 0.45}, false);
    t.gold = sc_art_unlit(art, "saffron", (double[]){0.94, 0.64, 0.21}, false);
    t.sun = sc_art_unlit(art, "saffronLight", (double[]){1, 0.78, 0.33}, false);
    t.dark = sc_art_unlit(art, "tierReveal", (double[]){0.31, 0.36, 0.36}, false);
    t.shade = sc_art_unlit(art, "awningShade", (double[]){0.43, 0.47, 0.47}, false);
    t.stone = sc_art_unlit(art, "tierPenumbra", (double[]){0.49, 0.47, 0.41}, false);
    t.shadow = sc_art_unlit(art, "tierShade", (double[]){0.36, 0.37, 0.35}, false);
    t.enamel = sc_art_unlit(art, "tierEnamel", (double[]){0.20, 0.36, 0.42}, false);
    sc_roles_use(roles, "venue.shell");
    sc_roles_use(roles, "venue.aisle");
    sc_roles_use(roles, "spectator.adult");
    fc_params *p = sc_bake_venue_parameters(pkg);
    int piers = (int)fc_params_get(p, "shell.piers", 94), every = (int)fc_params_get(p, "aisle.every", 8);
    float half = (float)fc_params_get(p, "aisle.half", 0.8), unit = (float)fc_params_get(p, "A", 1.832);
    sc_stand_row rear = stands.rows[stands.row_count - 1];
    float wall = (float)sc_fixed_to_double(rear.radius) + 0.4f + unit * (float)fc_params_get(p, "shell.walk", 1.5);
    float y = (float)sc_fixed_to_double(rear.base);
    tiers(&t, &stands, piers, every, half);
    awnings(&t, &stands, p, piers, every, half, wall, y, unit);
    clubhouse(&t, p, wall, y, unit);
    fc_params_destroy(p);
}
