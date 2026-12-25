// Field's view through the open end of the ballpark. The warehouses stand between the
// concourse and the low roofs. Paler, stepped towers recede toward the ridge.

#include "stadium/daylight.h"
#include "stadium/variation.h"

#include <math.h>

#define DEG 0.01745329252f

typedef struct district {
    sc_art *art;
    float cx, cz;
    int brick, clay, stone, glass, glint, sill, eaves, side, slate, tank;
    int high, cool, pane, cloud;
    int bark, wood, shade, pine, leaf, lime, sun;
} district;

static int colour(sc_art *a, const char *name, unsigned rgb) {
    const double c[] = {(rgb >> 16) / 255.0, (rgb >> 8 & 255) / 255.0, (rgb & 255) / 255.0};
    return sc_art_unlit(a, name, c, false);
}

// Local X follows the street, +Z faces the field. Keep all the trim of a building in its frame.
typedef struct lot {
    float x, z, c, s;
} lot;

static lot at(const district *d, float degrees, float radius) {
    float c = cosf(degrees * DEG), s = sinf(degrees * DEG);
    return (lot){d->cx + radius * s, d->cz - radius * c, c, s};
}

static void point(lot l, float x, float y, float z, float p[3]) {
    p[0] = l.x + l.c * x - l.s * z;
    p[1] = y;
    p[2] = l.z + l.s * x + l.c * z;
}

/// A single facade panel.
static void panel(district *d, lot l, int paint, float x, float z, float width, float y, float h) {
    float q[4][3];
    point(l, x - width / 2, y, z, q[0]);
    point(l, x + width / 2, y, z, q[1]);
    point(l, x + width / 2, y + h, z, q[2]);
    point(l, x - width / 2, y + h, z, q[3]);
    sc_art_quad(d->art, paint, (const float (*)[3])q, (float[]){-l.s, 0, l.c});
}

/// Four walls with a lighter roof. The sun faces the right return on the left side
/// of the opening, switching to the left return near the garden.
static void block(district *d, lot l, int face, int shadow, int light, float x, float z, float w, float depth, float y, float h) {
    int right = l.c * 62 > l.s * 67;
    if (face >= 0) {
        panel(d, l, face, x, z + depth / 2, w, y, h);
    }
    panel(d, (lot){l.x, l.z, -l.c, -l.s}, shadow, -x, -z + depth / 2, w, y, h);
    for (int i = -1; i <= 1; i += 2) {
        lot wall = {l.x, l.z, i * l.s, -i * l.c};
        panel(d, wall, (i > 0) == right ? light : shadow, -i * z, i * x + w / 2, depth, y, h);
    }
    float q[4][3];
    point(l, x - w / 2, y + h, z - depth / 2, q[0]);
    point(l, x + w / 2, y + h, z - depth / 2, q[1]);
    point(l, x + w / 2, y + h, z + depth / 2, q[2]);
    point(l, x - w / 2, y + h, z + depth / 2, q[3]);
    sc_art_quad(d->art, light, (const float (*)[3])q, (float[]){0, 1, 0});
}

// Stave tank on a short timber trestle. Vary by facet to keep the cylinder legible in silhouette.
static void water_tower(district *d, lot l, float y) {
    for (int i = -1; i <= 1; i += 2) {
        for (int j = -1; j <= 1; j += 2) {
            block(d, l, d->slate, d->slate, d->side, i * 1.45f, j * 1.45f, 0.39f, 0.39f, y, 3);
        }
    }
    block(d, l, d->slate, d->slate, d->side, 0, 0, 5.3f, 5.3f, y + 2.65f, 0.40f);
    for (int i = 0; i < 12; i++) {
        lot wall = at(d, i * 30, 0);
        wall.x = l.x;
        wall.z = l.z;
        float nx = -wall.s, nz = wall.c;
        int stave = nx - nz > 0.48f ? d->sill : nx - nz > -1.0f ? d->tank : d->side;
        const float half = 2.46f * tanf(15 * DEG), roof = 2.80f * tanf(15 * DEG);
        const float courses[] = {3, 3.65f, 3.87f, 7.15f, 7.37f, 7.8f};
        for (int k = 0; k < 5; k++) {
            panel(d, wall, k % 2 ? d->slate : stave, 0, 2.46f, 2 * half, y + courses[k], courses[k + 1] - courses[k]);
        }
        float q[3][3];
        point(wall, -roof, y + 7.8f, 2.8f, q[0]);
        point(wall, roof, y + 7.8f, 2.8f, q[1]);
        point(wall, 0, y + 9.9f, 0, q[2]);
        sc_art_triangle(d->art, nx > nz ? d->glass : d->slate, (const float (*)[3])q, (float[]){nx * 0.6f, 0.8f, nz * 0.6f});
    }
}

static void warehouses(district *d) {
    // The roofs dip behind the scoreboard. Different bay widths, masonry and penthouses
    // distinguish the buildings even when only the top floor shows above the clubhouse.
    static const int heights[] = {19, 24, 20, 27, 21, 17, 15, 18, 24, 21, 26, 19};
    for (int i = 0; i < 12; i++) {
        lot l = at(d, -17 + 8 * i, 120 + (i % 3) * 2);
        float h = heights[i], w = 16;
        int paint = i % 3 == 1 ? d->stone : i % 3 ? d->brick : d->clay;
        // Cut the windows into the masonry instead of laying glass on top. At this
        // distance the depth buffer can't reliably separate two nearby planes.
        block(d, l, -1, d->side, d->sill, 0, 0, w, 12, 0, h);
        block(d, l, d->eaves, d->side, d->sill, 0, 0, w + 0.5f, 12.5f, h, 0.53f);
        int bays = 4 + i % 2;
        float pitch = w / bays, bottom = h;
        for (int row = 0; row < 4; row++) {
            float y = h - 3.25f - 3.9f * row;
            if (y < 5) {
                break;
            }
            panel(d, l, paint, 0, 6, w, y + 2.27f, bottom - y - 2.27f);
            bottom = y - 0.28f;
            panel(d, l, d->sill, 0, 6, w, bottom, 0.28f);
            for (int k = 0; k < bays; k++) {
                float x = (k - (bays - 1) / 2.0f) * pitch;
                int light = sc_variation_pick(5, 0, "field.skyline", 32 * i + 6 * row + k, "light");
                int window = light ? d->glass : d->pane;
                int reflection = light > 2 ? d->glass : light ? d->pane : d->glint;
                panel(d, l, reflection, x, 6, pitch * 0.64f, y + 1.70f, 0.57f);
                panel(d, l, d->eaves, x, 6, pitch * 0.04f, y, 1.70f);
                for (int j = -1; j <= 1; j += 2) {
                    panel(d, l, window, x + j * 0.17f * pitch, 6, pitch * 0.30f, y, 1.70f);
                    panel(d, l, paint, x + j * 0.41f * pitch, 6, pitch * 0.18f, y, 2.27f);
                }
            }
        }
        panel(d, l, paint, 0, 6, w, 0, bottom);
        if (i == 3 || i == 9) {
            water_tower(d, l, h + 0.53f);
        } else if (i % 3) {
            block(d, l, d->side, d->slate, d->eaves, i % 2 ? -3 : 3, -2, 6, 5, h + 0.53f, 2);
        } else {
            block(d, l, d->brick, d->side, d->clay, -5, 0, 1.45f, 1.45f, h + 0.53f, 4.5f);
        }
    }
}

static void skyline(district *d) {
    // Metres from the centre. The stepped crowns give the skyline an asymmetric rhythm.
    static const struct {
        float angle, r, w, h;
    } blocks[] = {
        {-20, 210, 32, 41}, {-13, 245, 24, 57}, {-7, 204, 21, 36}, {-2, 250, 32, 52},
        {5, 228, 30, 54}, {11, 203, 22, 46}, {16, 245, 28, 41}, {23, 240, 30, 34},
        {36, 253, 22, 37}, {42, 245, 32, 44}, {48, 215, 25, 57}, {54, 246, 38, 43},
        {63, 225, 20, 45}, {71, 239, 33, 42},
    };
    for (int i = 0; i < (int)(sizeof blocks / sizeof *blocks); i++) {
        lot l = at(d, blocks[i].angle, blocks[i].r);
        float w = blocks[i].w, h = blocks[i].h;
        int face = i % 2 ? d->pane : d->high;
        block(d, l, -1, d->cool, d->cloud, 0, 0, w, 20, 0, h);
        if (i % 2) {
            float last = 0;
            for (float y = 24; y < h - 2; y += 4.2f) {
                panel(d, l, face, 0, 10, w, last, y - last);
                panel(d, l, d->high, 0, 10, w, y, 1.5f);
                last = y + 1.5f;
            }
            panel(d, l, face, 0, 10, w, last, h - last);
        } else {
            for (int k = -5; k <= 5; k++) {
                panel(d, l, k % 2 ? face : d->pane, w * k / 11, 10, w / 11, 0, h);
            }
        }
        int steps = i % 3 == 1 ? 2 : 1;
        for (int tier = 0; tier < steps; tier++) {
            float width = w * (0.67f - tier * 0.35f);
            block(d, l, face, d->cool, d->cloud, 0, 0, width, width * 0.78f, h, 4);
            h += 4;
        }
        if (steps == 2) {
            block(d, l, d->cool, d->cool, d->high, 0, 0, 0.92f, 0.92f, h, 6);
        }
    }
}

static void crown(district *d, lot l, float y, float w, float h, int key) {
    // Rotate each crown and pinch the upper ring on the sunlit side. The underside
    // stays cool while the upper facets pick up yellow-green highlights.
    float top[3] = {l.x + w * 0.16f, y + h, l.z - w * 0.13f}, base[3] = {l.x, y - h, l.z};
    float phase = (float)sc_variation_unit(0, "field.skyline", key, "crown") * 72;
    float exposure = (float)sc_variation_unit(0, "field.skyline", key, "exposure") * 1.2f;
    for (int k = 0; k < 5; k++) {
        float a = (phase + k * 72) * DEG;
        float b = (phase + (k + 1) * 72) * DEG;
        float nx = sinf(a + 36 * DEG), nz = cosf(a + 36 * DEG);
        float side = nx - nz + exposure;
        float q[][3] = {
            {l.x + w * sinf(a), y - h * 0.3f, l.z + w * cosf(a)},
            {l.x + w * sinf(b), y - h * 0.3f, l.z + w * cosf(b)},
            {l.x + w * 0.78f * sinf(b), y + h * 0.55f, l.z + w * 0.78f * cosf(b)},
            {l.x + w * 0.78f * sinf(a), y + h * 0.55f, l.z + w * 0.78f * cosf(a)},
        };
        int middle = side < -1.0f ? d->pine : side > 0.15f ? d->lime : d->leaf;
        int cap = side < -1.1f ? d->leaf : side > -0.3f ? d->sun : d->lime;
        int underside = side < -0.6f ? d->shade : d->pine;
        sc_art_quad(d->art, middle, (const float (*)[3])q, (float[]){nx, 0, nz});
        for (int j = 0; j < 2; j++) {
            float *tip = j ? top : base;
            float triangle[3][3];
            for (int c = 0; c < 3; c++) {
                triangle[0][c] = q[2 * j][c];
                triangle[1][c] = q[2 * j + 1][c];
                triangle[2][c] = tip[c];
            }
            sc_art_triangle(d->art, j ? cap : underside, (const float (*)[3])triangle, (float[]){0.6f * nx, j ? 0.8f : -0.8f, 0.6f * nz});
        }
    }
}

static void garden(district *d, const fc_params *p) {
    float pitch = 360 / (float)fc_params_get(p, "seats", 64);
    float start = 360 * (float)fc_params_get(p, "start", 0.5);
    float edge = start - pitch * ((float)fc_params_get(p, "garden.first", 20) - 0.5f);
    float span = pitch * (float)fc_params_get(p, "garden.seats", 5);
    // Build on the nine branching stems in the Field garden. A few low boughs
    // lean towards the terrace while the taller crowns break the roof line.
    static const struct {
        float height, bough, offset;
    } trees[] = {{18, 13.5f, 1}, {20, 14, 0.5f}, {17, 13, 0.5f}, {18, 13.8f, 0.5f}, {21, 14.4f, 0},
                 {17, 13.3f, 0.4f}, {16.5f, 13.1f, -0.75f}, {19, 13.9f, 0.75f}, {20, 14.1f, -0.6f}};
    for (int i = 0; i < 9; i++) {
        float a = edge - span * (i + 0.5f) / 9, h = trees[i].height;
        float lean = i % 2 ? -1.0f : 1.0f;
        crown(d, at(d, a, 85), h, 2.70f, 2.5f, i);
        crown(d, at(d, a - lean, 84.3f), h - 1.5f, 2.15f, 2.1f, 10 + i);
        crown(d, at(d, a + lean, 84.4f), h - 2.7f, 2.05f, 1.78f, 20 + i);
        crown(d, at(d, a + 0.48f * lean, 84.5f), h - 0.56f, 2.09f, 1.64f, 30 + i);
        crown(d, at(d, a + trees[i].offset, 84.1f), trees[i].bough, 2.04f, 1.70f, 40 + i);
        crown(d, at(d, a + lean * 0.1f, 84), trees[i].bough + 1.68f, 1.97f, 1.8f, 50 + i);
        crown(d, at(d, a - 0.3f, 84.1f), trees[i].bough + 3.35f, 2.05f, 1.74f, 60 + i);
    }
    for (int i = 0; i < 39; i++) {
        float angle = -16 + 2.1f * i;
        lot l = at(d, angle, 102 + (i % 3) * 1.5f);
        float h = 10.8f + 3.5f * (float)sc_variation_unit(0, "field.skyline", i, "street");
        block(d, l, d->bark, d->bark, d->wood, 0, 0, 0.5f, 0.5f, 0, h);
        crown(d, l, h, 2.9f, 2.7f, 70 + i);
        crown(d, at(d, angle + 0.8f, 101.5f), h - 0.7f, 2.1f, 1.8f, 110 + i);
    }
}

void sc_field_outfield(const sc_package *pkg, sc_art *a, sc_roles *roles) {
    fc_params *p = sc_bake_venue_parameters(pkg);
    district d = {.art = a, .cx = (float)fc_params_get(p, "field.cx", 0), .cz = -(float)fc_params_get(p, "field.cz", 45)};
    sc_roles_use(roles, "venue.shell");
    sc_roles_use(roles, "venue.garden");
    sc_roles_use(roles, "venue.seat");
    d.brick = colour(a, "city.brick", 0xb26f58);
    d.clay = colour(a, "city.terraCotta", 0xc68969);
    d.stone = colour(a, "city.sandstone", 0xdab78e);
    d.glass = colour(a, "city.glass", 0x577689);
    d.glint = colour(a, "city.glint", 0xcbe0d9);
    d.sill = colour(a, "city.trim", 0xf5d6aa);
    d.eaves = colour(a, "city.cornice", 0x776766);
    d.side = colour(a, "city.return", 0x785965);
    d.slate = colour(a, "city.iron", 0x4d5665);
    d.tank = colour(a, "city.cedar", 0xb88a62);
    d.high = colour(a, "city.limestone", 0xb0c5c7);
    d.cool = colour(a, "city.steel", 0x829eaf);
    d.pane = colour(a, "city.reflection", 0x90b0c0);
    d.cloud = colour(a, "city.sun", 0xd3ddd5);
    d.bark = colour(a, "grove.bark", 0x604b44);
    d.wood = colour(a, "grove.wood", 0x8c6a51);
    d.shade = colour(a, "grove.shade", 0x21564a);
    d.pine = colour(a, "grove.pine", 0x2b7456);
    d.leaf = colour(a, "grove.leaf", 0x478959);
    d.lime = colour(a, "grove.lime", 0x79a452);
    d.sun = colour(a, "grove.sun", 0xb0c863);
    warehouses(&d);
    skyline(&d);
    garden(&d, p);
    fc_params_destroy(p);
}
