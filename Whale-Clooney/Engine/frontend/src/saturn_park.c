// The Field bowl at play distance. Keep the collision diamond, seating stations and board in scene metres.
// Repeated details (windows, chairs, fence rail, roof lattice) are paint, drawn once at package load.
#include "billboard.h"
#include "../../assets/src/clubhouse.h"

#include <math.h>
#include <stdlib.h>

enum { BAYS = 24, GRID = 6, TILE = 32, TURNS = 32, SKY_PANELS = 12, TRUSSES = 6 };
// 27 for the infield and its chalk, 9 per bay except for 4 gaps, 6 for the frame and the sign.
// Even if every sector passes visibility testing, the park and the billboard fit its own share of the frame.
_Static_assert(GRID * GRID + TURNS + 27 + 9 * BAYS - 4 + SKY_PANELS + (4 * TRUSSES - 2) + 6 + FE_BILLBOARD_COMMANDS <= SC_DRAW_PARK,
               "The complete park must fit the Field drawing list");
#define TURN 6.28318530718f

struct fe_park {
    Texture2D field, lane, diamond, sky, seats, empty, floor, wall, fence, truss, sign;
};

static Color ink(unsigned n) { return (Color){n >> 16, n >> 8, n, 255}; }

static Texture2D finish(Image im) {
    Texture2D result = LoadTextureFromImage(im);
    UnloadImage(im);
    return result;
}

static Texture2D lawn(void) {
    const int side = GRID * TILE;
    Image im = GenImageColor(side, side, BLANK);
    if (!im.data) return (Texture2D){0};
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            float u = (x + .5f) * 144 / side - 72, v = (y + .5f) * 144 / side - 72;
            int row = (int)floorf((u + v) / 7), col = (int)floorf((u - v) / 7);
            int mown = (row & 1) + (col & 1);
            unsigned rgb = (unsigned[]){0x3b914f, 0x459c57, 0x52a75f}[mown];
            if (u * u + (v + 45) * (v + 45) < 6) {
                rgb = 0xc58150;
            }
            Color c = ink(rgb);
            // The grandstand throws its shadow over home plate.
            if (v < -36 + .22f * u) {
                c = (Color){c.r * 3 / 5, c.g * 7 / 10, c.b * 4 / 5, 255};
            }
            ImageDrawPixel(&im, x, y, c);
        }
    }
    return finish(im);
}

static Texture2D track_strip(void) {
    Image im = GenImageColor(64, 96, ink(0x429254));
    if (!im.data) return (Texture2D){0};
    ImageDrawRectangle(&im, 18, 0, 29, 96, ink(0x49975a));
    ImageDrawRectangle(&im, 0, 0, 64, 2, ink(0xd4e7c1));
    ImageDrawRectangle(&im, 0, 94, 64, 2, ink(0xd4e7c1));
    for (int i = 0; i < 70; ++i) {
        int x = i * 31 % 61, y = 4 + i * 47 % 88;
        ImageDrawLine(&im, x, y, x + 1, y - 1, ink(i % 3 ? 0x3e8953 : 0x55a25b));
    }
    return finish(im);
}

static Texture2D infield(void) {
    Image im = GenImageColor(128, 128, ink(0x965236));
    if (!im.data) return (Texture2D){0};
    ImageDrawRectangle(&im, 2, 2, 124, 124, ink(0xb66637));
    ImageDrawRectangle(&im, 5, 5, 118, 118, ink(0xc77d43));
    ImageDrawRectangle(&im, 17, 17, 94, 94, ink(0xb56639));
    for (int i = 0; i < 220; ++i) {
        int x = 3 + i * 59 % 122, y = 3 + i * i % 122;
        ImageDrawPixel(&im, x, y, ink(i % 2 ? 0xe39d5d : 0xa45e3b));
    }
    for (int i = 0; i < 6; ++i) {
        for (int j = 0; j < 6; ++j) {
            ImageDrawRectangle(&im, 28 + i * 12, 28 + j * 12, 12, 12, ink((i + j) % 2 ? 0x449452 : 0x52a35d));
        }
    }
    return finish(im);
}

static Texture2D skyline(void) {
    Image im = GenImageColor(256, 96, BLANK);
    if (!im.data) return (Texture2D){0};
    // Flat-bottomed clouds above the outfield.
    for (int j = 0; j < 4; ++j) {
        int x = 23 + j * 65, y = 16 + (j * 17) % 23;
        ImageDrawCircle(&im, x, y, 5 + j, ink(0xfff9e3));
        ImageDrawCircle(&im, x + 8, y + 3, 6, ink(0xfff9e3));
        ImageDrawCircle(&im, x - 8, y + 2, 4, ink(0xfff9e3));
        ImageDrawRectangle(&im, x - 15, y + 1, 26, 3, ink(0xfff9e3));
        ImageDrawRectangle(&im, x - 15, y + 4, 32, 7, BLANK);
        ImageDrawLine(&im, x - 17, y + 4, x + 15, y + 4, ink(0xc6e5ee));
    }
    for (int i = 0; i < 16; ++i) {
        int x = 16 * i, y = 68 - (i * i * 7 + i * 19) % 31;
        ImageDrawRectangle(&im, x + 4, y - 2, 8, 3, ink(0x7391a9));
        ImageDrawRectangle(&im, x, y, 16, 96 - y, ink(0xb4c6ca));
        ImageDrawRectangle(&im, x, y, 5, 96 - y, ink(0x88a3b8));
        for (int k = y + 3; k < 74; k += 4) {
            ImageDrawRectangle(&im, x + 6, k, 8, 2, ink(0x91aaba));
        }
    }
    // Water tower and the low copper roofs.
    ImageDrawRectangle(&im, 65, 45, 10, 10, ink(0xaf5849));
    ImageDrawTriangle(&im, (Vector2){63,45}, (Vector2){70,39}, (Vector2){77,45}, ink(0x723c3f));
    for (int x = 65; x <= 75; x += 9) {
        ImageDrawLine(&im, x, 55, x, 65, ink(0x4e4555));
    }
    for (int x = 0; x < 256; x += 28) {
        ImageDrawRectangle(&im, x, 64, 28, 19, ink(0xb47260));
        ImageDrawRectangle(&im, x, 63, 28, 2, ink(0xffcd95));
        for (int i = 4; i < 26; i += 6) ImageDrawRectangle(&im, x + i, 68, 3, 5, ink(0x4c5260));
    }
    for (int i = 0; i <= 24; ++i) {
        int x = 11 * i, y = 62 + i * 17 % 15;
        ImageDrawCircle(&im, x, y + 7, 12, ink(0x204c50));
        ImageDrawCircle(&im, x - 3, y, 10, ink(0x317557));
        ImageDrawCircle(&im, x + 1, y - 4, 6, ink(0x55954e));
        ImageDrawCircle(&im, x + 3, y - 6, 3, ink(0x83ab59));
    }
    return finish(im);
}

static Texture2D chairs(bool occupied) {
    Image im = GenImageColor(192, 24, ink(0x193946));
    if (!im.data) return (Texture2D){0};
    for (int i = 0; i < 24; ++i) {
        int x = 8 * i;
        ImageDrawRectangle(&im, x + 1, 3, 6, 10, ink(0x38647a));
        ImageDrawRectangle(&im, x + 2, 2, 4, 1, ink(0x6494a5));
        ImageDrawRectangle(&im, x + 1, 10, 6, 3, ink(0x2c516a));
        ImageDrawRectangle(&im, x + 1, 14, 6, 2, ink(0x6290a0));
        ImageDrawRectangle(&im, x, 9, 1, 6, ink(0xb0a18c));
        // A few painted supporters between the live spectators.
        if (occupied && (i % 3 == 1 || i % 7 == 0)) {
            Color shirt = ink((unsigned[]){0xf0b248,0x317785,0xa9443c,0xe3d4af}[i % 4]);
            ImageDrawRectangle(&im, x + 1, 6, 6, 6, shirt);
            ImageDrawRectangle(&im, x + 1, 8, 6, 1, ink(0xf7e5bf));
            ImageDrawRectangle(&im, x + 2, 3, 4, 3, ink(i % 2 ? 0xecad78 : 0xab6848));
            ImageDrawRectangle(&im, x + 2, 1, 4, 2, ink(0x312834));
            ImageDrawRectangle(&im, x + 2, 12, 4, 4, ink(0x263447));
        }
    }
    ImageDrawRectangle(&im, 0, 17, 192, 2, ink(0xeba538));
    for (int x = 0; x < 192; x += 32) {
        ImageDrawRectangle(&im, x, 19, 2, 5, ink(0x355e63));
        ImageDrawLine(&im, x + 26, 18, x + 29, 21, ink(0xf3e5b2));
    }
    return finish(im);
}

static Texture2D concrete(void) {
    Image im = GenImageColor(128, 32, ink(0xb7aa92));
    if (!im.data) return (Texture2D){0};
    for (int x = 0; x < 128; x += 16) {
        ImageDrawRectangle(&im, x, 0, 1, 32, ink(0x9e9687));
        ImageDrawRectangle(&im, x + 1, 0, 1, 32, ink(0xbeb399));
    }
    ImageDrawRectangle(&im, 0, 0, 128, 4, ink(0x847d75));
    ImageDrawRectangle(&im, 0, 4, 128, 2, ink(0x998f7d));
    ImageDrawRectangle(&im, 0, 30, 128, 2, ink(0xf6c754));
    return finish(im);
}

static Texture2D gallery(void) {
    Image im = GenImageColor(160, 40, ink(0x203c50));
    if (!im.data) return (Texture2D){0};
    for (int x = 0; x < 160; x += 20) {
        ImageDrawRectangle(&im, x + 1, 2, 18, 18, ink(0x558293));
        ImageDrawTriangle(&im, (Vector2){x+1,2}, (Vector2){x+1,16}, (Vector2){x+17,2}, ink(0x72a2aa));
        ImageDrawLine(&im, x + 10, 2, x + 10, 19, ink(0x345567));
        ImageDrawRectangle(&im, x, 21, 20, 4, ink(x % 40 ? 0xe2a848 : 0x27818b));
    }
    ImageDrawRectangle(&im, 0, 27, 160, 12, ink(0x30596a));
    for (int x = 0; x < 160; x += 8) ImageDrawRectangle(&im, x + 1, 29, 6, 8, ink(0x19394c));
    return finish(im);
}

static Texture2D railing(void) {
    Image im = GenImageColor(128, 8, ink(0x16394b));
    if (!im.data) return (Texture2D){0};
    ImageDrawRectangle(&im, 0, 0, 128, 1, ink(0xf4c057));
    for (int x = 0; x < 128; x += 8) ImageDrawLine(&im, x, 1, x, 7, ink(0x2e5763));
    for (int x = 58; x < 68; x += 4) ImageDrawLine(&im, x, 5, x + 3, 2, ink(0xffe8ba));
    return finish(im);
}

static Texture2D lattice(void) {
    Image im = GenImageColor(128, 16, BLANK);
    if (!im.data) return (Texture2D){0};
    Color iron = ink(0x183440);
    for (int x = 0; x < 128; x += 16) {
        for (int j = 0; j < 16; ++j) ImageDrawRectangle(&im, x + j, 12 - j * 3 / 4, 1, 3, iron);
        ImageDrawLine(&im, x, 1, x, 14, iron);
    }
    ImageDrawRectangle(&im, 0, 0, 128, 2, iron);
    ImageDrawRectangle(&im, 0, 13, 128, 3, iron);
    ImageDrawRectangle(&im, 0, 13, 128, 1, ink(0x396070));
    return finish(im);
}

static void lettering(Image *im, const uint16_t (*tris)[6], size_t count, unsigned rgb) {
    for (size_t i = 0; i < count; ++i) {
        Vector2 p[3];
        for (int k = 0; k < 3; ++k) {
            // Quantize shared edges first. ImageDrawTriangle uses integer increments.
            p[k] = (Vector2){(tris[i][k * 2] + 16) / 32, (tris[i][k * 2 + 1] + 16) / 32};
        }
        ImageDrawTriangle(im, p[0], p[1], p[2], ink(rgb));
    }
}

static Texture2D clubhouse(void) {
    Image im = GenImageColor(256, 72, ink(0xf6edcf));
    if (!im.data) return (Texture2D){0};
#define PAINT(part, rgb) lettering(&im, part, sizeof part / sizeof part[0], rgb)
    PAINT(margoRed, 0xff245e);
    PAINT(margoCyan, 0x24ebff);
    PAINT(margoBlack, 0x000000);
    PAINT(vesBlue, 0x0041c4);
    PAINT(vesPaint, 0xe00053);
#undef PAINT
    return finish(im);
}

fe_park *fe_park_load(void) {
    fe_park *park = calloc(1, sizeof *park);
    if (!park) return NULL;
    park->field = lawn();
    park->lane = track_strip();
    park->diamond = infield();
    park->sky = skyline();
    park->seats = chairs(true);
    park->empty = chairs(false);
    park->floor = concrete();
    park->wall = gallery();
    park->fence = railing();
    park->truss = lattice();
    park->sign = clubhouse();
    if (!park->field.id || !park->lane.id || !park->diamond.id || !park->sky.id || !park->seats.id ||
        !park->empty.id || !park->floor.id || !park->wall.id ||
        !park->fence.id || !park->truss.id || !park->sign.id) {
        fe_park_unload(park);
        return NULL;
    }
    return park;
}

int fe_park_texels(const fe_park *park) {
    Texture2D all[] = {park->field, park->lane, park->diamond, park->sky, park->seats, park->empty,
                       park->floor, park->wall, park->fence, park->truss, park->sign};
    int total = 0;
    for (size_t i = 0; i < sizeof all / sizeof all[0]; ++i) total += all[i].width * all[i].height;
    return total;
}

void fe_park_unload(fe_park *park) {
    if (!park) return;
    UnloadTexture(park->field);
    UnloadTexture(park->lane);
    UnloadTexture(park->diamond);
    UnloadTexture(park->sky);
    UnloadTexture(park->seats);
    UnloadTexture(park->empty);
    UnloadTexture(park->floor);
    UnloadTexture(park->wall);
    UnloadTexture(park->fence);
    UnloadTexture(park->truss);
    UnloadTexture(park->sign);
    free(park);
}

static sc_v3f polar(float r, float bearing, float y) {
    float a = bearing * TURN;
    return (sc_v3f){r * sinf(a), y, -45 - r * cosf(a)};
}

static void panel(fe_saturn *r, Texture2D t, sc_v3f a, sc_v3f b, sc_v3f c, sc_v3f d) {
    fe_tex(r, t, (Rectangle){0, 0, t.width, t.height}, a, b, c, d, WHITE);
}

static void band(fe_saturn *r, Texture2D t, float a, float b, float radius, float y0, float y1) {
    panel(r, t, polar(radius, a, y1), polar(radius, b, y1), polar(radius, b, y0), polar(radius, a, y0));
}

static void diamond(fe_saturn *r, float x, float z, float d, float y, Color paint) {
    fe_quad(r, (sc_v3f){x - d, y, z}, (sc_v3f){x, y, z - d}, (sc_v3f){x + d, y, z}, (sc_v3f){x, y, z + d}, paint);
}

static void ground(fe_saturn *r, const fe_park *park) {
    // A single grass bitmap, split at regular intervals to limit distortion on the near turn.
    const float step = 144.f / GRID;
    for (int j = 0; j < GRID; ++j) {
        for (int i = 0; i < GRID; ++i) {
            float x = -72 + step * i, z = 27 - step * j;
            if (!fe_visible(r, (sc_v3f){x + step / 2, 0, z - step / 2}, step * .71f)) continue;
            fe_tex(r, park->field, (Rectangle){i * TILE, j * TILE, TILE, TILE}, (sc_v3f){x,0,z}, (sc_v3f){x+step,0,z},
                   (sc_v3f){x+step,0,z-step}, (sc_v3f){x,0,z-step}, WHITE);
        }
    }
    // One strip of rail paint per bend. Keep it below both the diamond and the moving wheel tracks.
    for (int i = 0; i < TURNS; ++i) {
        float a = (float)i / TURNS, b = (float)(i + 1) / TURNS;
        sc_v3f mid = polar(50, (a + b) / 2, 0);
        if (!fe_visible(r, mid, 8)) continue;
        Color tint = mid.z > -9 - .22f * mid.x ? ink(0x99b3cc) : WHITE;
        fe_tex(r, park->lane, (Rectangle){0, 0, 64, 96}, polar(45,a,.005f), polar(45,b,.005f), polar(55,b,.005f),
               polar(55,a,.005f), tint);
    }
    panel(r, park->diamond, (sc_v3f){-21.8f,.010f,-19.4f}, (sc_v3f){0,.010f,-41.2f},
          (sc_v3f){21.8f,.010f,-19.4f}, (sc_v3f){0,.010f,2.4f});
    // Sharp paint and raised bases over the grass and dirt.
    Color chalk = ink(0xfff3d9);
    for (int side = -1; side <= 1; side += 2) {
        float x = side * 48.f;
        fe_quad(r, (sc_v3f){-.092f,.03f,0}, (sc_v3f){.092f,.03f,0}, (sc_v3f){x+.092f,.03f,-48},
                (sc_v3f){x-.092f,.03f,-48}, chalk);
        diamond(r, side * 19.4f, -19.4f, .36f, .09f, chalk);
        float w = side * .46f, h = side * 1.2f;
        for (int i = 0; i <= 1; ++i) {
            float z = -1 + 1.6f * i;
            fe_quad(r, (sc_v3f){w,.04f,z}, (sc_v3f){h,.04f,z}, (sc_v3f){h,.04f,z+.07f}, (sc_v3f){w,.04f,z+.07f}, chalk);
            float edge = i ? w : h;
            fe_quad(r, (sc_v3f){edge,.04f,-1}, (sc_v3f){edge+.07f,.04f,-1},
                    (sc_v3f){edge+.07f,.04f,.67f}, (sc_v3f){edge,.04f,.67f}, chalk);
        }
    }
    diamond(r, 0, -38.8f, .36f, .09f, chalk);
    diamond(r, 0, -.2f, .32f, .06f, chalk);
    sc_v3f top[8], foot[8];
    for (int i = 0; i < 8; ++i) {
        float x = cosf(TURN * i / 8), z = sinf(TURN * i / 8);
        top[i] = (sc_v3f){x, .25f, -18.44f + z};
        foot[i] = (sc_v3f){x * 2.74f, .01f, -18.44f + z * 2.74f};
    }
    for (int i = 0; i < 8; ++i) {
        int next = (i + 1) % 8;
        fe_quad(r, top[i], top[next], foot[next], foot[i], ink(i < 4 ? 0xc9824e : 0xb96c40));
    }
    for (int i = 1; i < 7; i += 2) fe_quad(r, top[0], top[i], top[i + 1], top[i + 2], ink(0xdb9159));
    fe_quad(r, (sc_v3f){-.35f,.26f,-18.55f}, (sc_v3f){.35f,.26f,-18.55f},
            (sc_v3f){.35f,.26f,-18.33f}, (sc_v3f){-.35f,.26f,-18.33f}, chalk);
}

static void tiers(fe_saturn *r, const fe_park *park) {
    for (int i = 0; i < BAYS; ++i) {
        float a = (float)i / BAYS, b = (float)(i + 1) / BAYS;
        if (!fe_visible(r, polar(73, (a + b) / 2, 6), 16)) continue;
        bool shade = i >= 6 && i < 18;
        bool gallery_gap = i < 3 || i == BAYS - 1;
        sc_v3f mid = polar(74, (a + b) / 2, 6);
        float dx = mid.x - r->pin.position.x, dz = mid.z - r->pin.position.z;
        Texture2D seats = dx * dx + dz * dz < 22 * 22 ? park->empty : park->seats;
        band(r, park->fence, a, b, 66.25f, -.1f, 1.02f);
        band(r, park->fence, a, b, 68.4f, 0, 2);
        for (int j = 0; j < 3; ++j) {
            float radius = 68.4f + 4 * j, y = 2 + 2.5f * j;
            fe_tex(r, park->floor, (Rectangle){0, 0, 128, 32}, polar(radius+4,a,y), polar(radius+4,b,y),
                   polar(radius,b,y), polar(radius,a,y), shade ? ink(0x9fa8b4) : WHITE);
            band(r, seats, a, b, radius + 4, y, y + 2.5f);
        }
        if (!gallery_gap) band(r, park->wall, a, b, 80.4f, 9.5f, 12.85f);
    }
}

static void roof(fe_saturn *r, Texture2D truss) {
    // The fold over home plate. Each truss is a pair of masked strips below the roof panels.
    for (int side = -1; side <= 1; side += 2) {
        sc_v3f prev_edge = {0}, prev_fold = {0};
        for (int i = 0; i < TRUSSES; ++i) {
            float z = -44 + i * 15;
            float span = sqrtf(82 * 82 - (z + 45) * (z + 45));
            sc_v3f edge = {side * span, 19.5f, z}, fold = {12, 30.f, z};
            if (i) fe_quad(r, prev_edge, prev_fold, fold, edge, ink(side < 0 ? 0x365263 : 0x284453));
            sc_v3f lo = edge, mid = fold;
            lo.y -= 6.8f;
            mid.y -= 6.8f;
            panel(r, truss, edge, fold, mid, lo);
            prev_edge = edge;
            prev_fold = fold;
        }
    }
}

static void board(fe_saturn *r, const fe_park *park, const sc_stadium_parameters *p) {
    sc_v3f corner[4];
    sc_camera_jumbotron_corners(p, corner);
    sc_v3f tl = corner[0], br = corner[2];
    sc_v3f right = {(corner[1].x - tl.x) / 24, 0, (corner[1].z - tl.z) / 24};
    Color frame = ink(0x142633);
    for (int i = 0; i < 2; ++i) {
        sc_v3f a = i ? br : tl;
        a.y = i ? br.y - .6f : tl.y + 1.7f;
        a.x += (i ? 1 : -1) * right.x * .7f;
        a.z += (i ? 1 : -1) * right.z * .7f;
        corner[i ? 2 : 0] = a;
        a.y = i ? tl.y + 1.7f : br.y - .6f;
        corner[i ? 1 : 3] = a;
    }
    fe_quad(r, corner[0], corner[1], corner[2], corner[3], frame);
    for (int j = 0; j < 2; ++j) {
        float x = j ? 19 : 4;
        sc_v3f a = {tl.x + right.x * x, br.y - .6f, tl.z + right.z * x};
        sc_v3f b = {a.x + right.x, a.y, a.z + right.z};
        fe_quad(r, a, b, (sc_v3f){b.x,4,b.z}, (sc_v3f){a.x,4,a.z}, frame);
        // Header light banks.
        a = (sc_v3f){tl.x + right.x * x - 3 * right.x, tl.y + 1.2f, tl.z + right.z * x - 3 * right.z};
        a.x -= .08f * right.z;
        a.z += .08f * right.x;
        b = (sc_v3f){a.x + 7 * right.x, a.y, a.z + 7 * right.z};
        fe_quad(r, a, b, (sc_v3f){b.x,b.y-.43f,b.z}, (sc_v3f){a.x,a.y-.43f,a.z}, ink(0xfff8d9));
    }
    band(r, park->sign, 21.f / 360, 35.f / 360, 83.4f, 9.75f, 15.47f);
}

void fe_park_draw(fe_park *park, fe_saturn *r, const sc_session *s) {
    if (!park) return;
    for (int i = 0; i < SKY_PANELS; ++i) {
        if (fe_visible(r, polar(144, (i + .5f) / SKY_PANELS, 24), 52)) {
            band(r, park->sky, (float)i / SKY_PANELS, (float)(i + 1) / SKY_PANELS, 144, -3, 44 + 5 * (i % 4));
        }
    }
    ground(r, park);
    tiers(r, park);
    board(r, park, &s->parameters);
    roof(r, park->truss);
}
