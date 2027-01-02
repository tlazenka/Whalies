/*
 * Paper, holes and cord (see paint.h).
 */
#include "paint.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "rlgl.h"

#include "ada_png.h"

enum { TILE = 128, DOTS = 7, DOT_WIDE = 256, DOT_HIGH = 134 };

enum { CLIPS = 8 };

/* What a brush does once. On a desk it is written down first: see paint_layer(). */
typedef struct {
    Texture2D what;                                /* its id is 0 for a box in one colour, or in four */
    Rectangle from, to;
    Color c[4];
    bool shaded, whole;                            /* whole: nothing is seen through it */
    int layer, cut;                                /* what it is cut off at: one of brush.cuts, or -1 */
} stroke;

static struct {
    Texture2D tiles[PATTERNS], dots, rings, grain, ada, signs;
    float zoom, high, dense;
    bool quiet, open;
    Rectangle clip[CLIPS];                         /* in pixels, each within the one before */
    int clips;
    bool layered;
    int layer;
    stroke *strokes;
    int stroke_n, stroke_room;
    Rectangle *cuts;
    int cut_n, cut_room, cut[CLIPS];               /* which of them each of the clips is */
} brush;

/* ---- colours ---- */

static Color solid(tint t) { return (Color){t.r, t.g, t.b, 255}; }
static tint tint_of(Color c) { return (tint){c.r, c.g, c.b}; }

Color mixed(Color a, Color b, float m)
{
    const Color c = solid(blend(tint_of(a), tint_of(b), m));
    return (Color){c.r, c.g, c.b, (unsigned char)lroundf((float)a.a + ((float)b.a - (float)a.a) * (m < 0 ? 0 : m > 1 ? 1 : m))};
}

static Color legible(tint t, tint on, double least, Color otherwise)
{
    for (int i = 0; i <= 12; i++) {
        const tint better = blend(t, tint_of(otherwise), i / 12.0);
        if (contrast(better, on) >= least) return solid(better);
    }
    return otherwise;
}

dress dress_of(const theme *t)
{
    dress d;
    const Color white = {255, 255, 255, 255}, black = {0, 0, 0, 255};
    d.backdrop = solid(t->backdrop);
    d.paper = solid(t->paper);
    d.ink = solid(t->ink);
    d.faint = solid(t->faint);
    d.accent = solid(t->accent);
    d.tab = solid(t->tab);
    d.soft = legible(blend(t->ink, t->paper, 0.32), t->paper, 4.6, d.ink);
    d.second = legible(t->backdrop, t->paper, 4.6, d.ink);
    d.on_backdrop = legible(t->paper, t->backdrop, 4.6, contrast((tint){255, 255, 255}, t->backdrop) > contrast((tint){0, 0, 0}, t->backdrop) ? white : black);
    d.thread = t->threaded ? solid(t->thread) : BLANK;
    d.windows = t->surface != SURFACE_CARDS;
    d.tabs = t->surface == SURFACE_TABS;
    return d;
}

dress dress_beside(const dress *page, const theme *t)
{
    dress d = page->windows ? *page : dress_of(t);
    if (!page->windows) d.backdrop = page->backdrop;       /* what is seen through its holes is what is behind it */
    return d;
}

/* White, if that can be read, or the darker of what the theme has, darker still */
Color on_accent(const dress *d)
{
    const tint accent = tint_of(d->accent), white = {255, 255, 255};
    if (contrast(accent, white) >= 3.6) return WHITE;
    return mixed(contrast(tint_of(d->ink), white) > contrast(tint_of(d->paper), white) ? d->ink : d->paper, BLACK, 0.5f);
}

Color chosen_paper(const dress *d) { return d->tabs ? mixed(d->paper, d->ink, 0.255f) : d->ink; }
Color chosen_ink(const dress *d) { return d->tabs ? d->ink : d->paper; }
Color line_on(const dress *d) { return d->tabs ? mixed(d->paper, d->ink, 0.40f) : d->ink; }

Color raised(const dress *d, float much)
{
    const bool dark = contrast(tint_of(d->paper), (tint){255, 255, 255}) > 4.5;
    return mixed(d->paper, WHITE, dark ? much * 0.28f : much);
}

dress dress_between(const dress *a, const dress *b, float m)
{
    dress d;
    const Color *from = &a->backdrop, *to = &b->backdrop;
    Color *out = &d.backdrop;
    for (size_t i = 0; i < offsetof(dress, windows) / sizeof(Color); i++) out[i] = mixed(from[i], to[i], m);
    d.windows = m < 0.5f ? a->windows : b->windows;        /* nothing is half a window */
    d.tabs = m < 0.5f ? a->tabs : b->tabs;
    return d;
}

/* ---- what is made once ---- */

/* Round things in sizes from 4 pixels to 128, side by side: whatever is asked for is made from one that is not much
 * larger, so that it has a smooth edge. */
static float shape(float distance, float radius, bool hollow)
{
    const float in = radius - distance + 0.5f;
    float a = in < 0 ? 0 : in > 1 ? 1 : in;
    if (hollow) {
        const float wide = fmaxf(1, radius * 0.17f), out = distance - (radius - wide) + 0.5f;
        a *= out < 0 ? 0 : out > 1 ? 1 : out;
    }
    return a;
}

static Rectangle dot_at(int size)
{
    /* 128 and 64 beside each other, and the small ones under the 64 */
    static const Rectangle at[DOTS] = {{250, 68, 2, 2}, {244, 68, 4, 4}, {234, 68, 8, 8}, {216, 68, 16, 16}, {182, 68, 32, 32}, {131, 1, 64, 64}, {1, 1, 128, 128}};
    return at[size];
}

static Texture2D round_things(bool hollow)
{
    Texture2D t;
    Image image = {calloc(DOT_WIDE * DOT_HIGH, 2), DOT_WIDE, DOT_HIGH, 1, PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA};
    unsigned char *p = image.data;
    if (!p) abort();
    for (int i = 0; i < DOTS; i++) {
        const Rectangle r = dot_at(i);
        for (int y = 0; y < (int)r.height; y++)
            for (int x = 0; x < (int)r.width; x++) {
                const float c = r.width / 2, d = hypotf((float)x + 0.5f - c, (float)y + 0.5f - c);
                p[(((int)r.y + y) * DOT_WIDE + (int)r.x + x) * 2 + 1] = (unsigned char)lroundf(255 * shape(d, c - 0.5f, hollow));
            }
    }
    for (int i = 0; i < DOT_WIDE * DOT_HIGH; i++) p[i * 2] = 255;
    t = LoadTextureFromImage(image);
    SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    free(image.data);
    return t;
}

static unsigned next_random(unsigned *state) { return (*state = *state * 1103515245u + 12345u) >> 8 & 0xffff; }

/* A tile of so much light at every place, which repeats without a seam */
static void blot(float *tile, float x, float y, float radius, float light)
{
    for (int j = (int)floorf(y - radius - 1); j <= (int)ceilf(y + radius + 1); j++)
        for (int i = (int)floorf(x - radius - 1); i <= (int)ceilf(x + radius + 1); i++) {
            const float a = light * shape(hypotf((float)i + 0.5f - x, (float)j + 0.5f - y), radius, false);
            float *at = &tile[((j % TILE + TILE) % TILE) * TILE + (i % TILE + TILE) % TILE];
            if (a > *at) *at = a;
        }
}

static void streak(float *tile, float x0, float y0, float x1, float y1, float radius, float light)
{
    const int n = (int)(hypotf(x1 - x0, y1 - y0) * 2) + 1;
    for (int i = 0; i <= n; i++) blot(tile, x0 + (x1 - x0) * (float)i / (float)n, y0 + (y1 - y0) * (float)i / (float)n, radius, light);
}

/* "The Analytical Engine weaves algebraical patterns, just as the Jacquard-loom weaves flowers and leaves." These are
 * the flower and the leaves, as a weaver has them on squared paper. */
static const char *const woven[16] = {
    "................", ".......##.......", "......####......", "...##.####.##...", "...####..####...", "....##.##.##....",
    "...####..####...", "...##.####.##...", "......####......", ".......##.......", ".##.....#...##..", ".####...#.####..",
    "..####..#####...", "....###.###.....", "......###.......", "........#......."};

/* The tiles that Whaley's levels are built of, 32 pixels wide and high: that of 2010, with its frame, and two of 2026. The last
 * number is for how much of the thread there is, out of 10. */
typedef struct { unsigned char x, y, w, h, much; } patch;
static const patch tiles[] = {
    {1, 0, 30, 2, 5}, {0, 1, 2, 29, 5}, {30, 1, 2, 30, 10}, {2, 30, 30, 2, 10}, {28, 4, 2, 4, 10}, {26, 8, 4, 2, 10}, {28, 21, 2, 6, 10},
    {7, 4, 4, 2, 10}, {22, 4, 2, 2, 10}, {9, 6, 2, 2, 10}, {11, 10, 2, 2, 10}, {20, 10, 2, 2, 10}, {24, 10, 2, 2, 10}, {5, 21, 2, 2, 10},
    {11, 21, 2, 6, 10}, {22, 21, 2, 2, 10}, {7, 27, 4, 2, 10}, {20, 27, 4, 2, 10}};
static const patch grass[] = {
    {8, 5, 1, 1, 10}, {7, 6, 3, 1, 10}, {9, 7, 3, 1, 10}, {10, 8, 2, 1, 10}, {11, 9, 1, 1, 10},
    {24, 21, 3, 2, 10}, {23, 23, 4, 1, 10}, {22, 24, 3, 1, 10}, {22, 25, 2, 1, 10}, {22, 26, 1, 1, 10}};
static const patch sand[] = {
    {21, 7, 3, 2, 10}, {19, 9, 3, 1, 10}, {18, 10, 4, 1, 10}, {18, 11, 3, 1, 10}, {18, 12, 2, 1, 10}, {18, 13, 1, 1, 10},
    {8, 22, 2, 1, 10}, {7, 23, 3, 1, 10}, {6, 24, 3, 1, 10}, {5, 25, 3, 1, 10}, {5, 26, 2, 2, 10}};

/* A tile's pixel is two of a pattern's, so there are four tiles in one. */
static void lay(float *light, const patch *list, size_t n, int column, int row)
{
    for (size_t i = 0; i < n; i++)
        for (int y = 0; y < list[i].h * 2; y++)
            for (int x = 0; x < list[i].w * 2; x++)
                light[(row * 64 + list[i].y * 2 + y) * TILE + column * 64 + list[i].x * 2 + x] = (float)list[i].much / 10;
}

static Texture2D tile_of(pattern p)
{
    static float light[TILE * TILE];
    static unsigned char bytes[TILE * TILE * 2];
    Image image = {bytes, TILE, TILE, 1, PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA};
    unsigned random = 7;
    Texture2D t;
    memset(light, 0, sizeof light);
#define SOMEWHERE ((float)(next_random(&random) % (TILE * 16)) / 16.0f)
    switch (p) {
    case PATTERN_WEAVE:
        for (int k = 0; k < 2; k++)
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++)
                    if (woven[y][x] == '#')
                        for (int j = 0; j < 3; j++)
                            for (int i = 0; i < 3; i++) light[((y * 4 + j + k * 64) % TILE) * TILE + (x * 4 + i + k * 64) % TILE] = 1;
        break;
    case PATTERN_SALT:
        for (int i = 0; i < 90; i++) blot(light, SOMEWHERE, SOMEWHERE, 0.6f + (float)(i % 4) * 0.25f, 0.4f + (float)(i % 5) * 0.15f);
        break;
    case PATTERN_SNOW:
        for (int i = 0; i < 26; i++) blot(light, SOMEWHERE, SOMEWHERE, 1 + (float)(i % 5) * 0.55f, 0.35f + (float)(i % 4) * 0.2f);
        break;
    case PATTERN_RAIN:
        for (int i = 0; i < 17; i++) {
            const float x = SOMEWHERE, y = SOMEWHERE, n = 9 + (float)(i % 4) * 5;
            streak(light, x, y, x - n * 0.36f, y + n, 0.55f, 0.35f + (float)(i % 3) * 0.25f);
        }
        break;
    case PATTERN_DAMASK:
        for (int k = 0; k < 2; k++) {
            const float x = (float)k * 64 + 32, y = (float)k * 64 + 32;
            for (int i = 0; i < 720; i++) {
                /* a leaf on each side, and a bud above */
                const float a = (float)i * PI / 360, r = 25 * powf(fabsf(cosf(a * 2)), 0.65f);
                blot(light, x + r * cosf(a) * 0.72f, y + r * sinf(a), 0.8f, 0.8f);
            }
            for (int i = 0; i < 360; i++) {
                const float a = (float)i * PI / 180, r = 9 + 3 * cosf(a * 6);
                blot(light, x + r * cosf(a) * 0.72f, y + r * sinf(a), 0.8f, 0.8f);
            }
            blot(light, x, y, 3, 1);
            blot(light, x + 64, y, 2.4f, 1);
            blot(light, x + 58, y - 7, 1.4f, 1);
            blot(light, x + 70, y - 7, 1.4f, 1);
            blot(light, x + 58, y + 7, 1.4f, 1);
            blot(light, x + 70, y + 7, 1.4f, 1);
        }
        break;
    case PATTERN_ROAD:
        for (int i = 0; i < 2; i++) {
            streak(light, 14 + (float)i * 64, 4, 14 + (float)i * 64 - 11, 40, 1.7f, 1);
            streak(light, 14 + (float)i * 64 - 19.5f, 68, 14 + (float)i * 64 - 30.5f, 104, 1.7f, 1);
        }
        break;
    case PATTERN_TURF:
        for (int y = 0; y < TILE; y++)
            for (int x = 0; x < TILE; x++) light[y * TILE + x] = (x / 32 % 2 ? 0.55f : 0) + (float)(next_random(&random) % 100) * 0.0022f;
        break;
    case PATTERN_TILES:
        for (int i = 0; i < 4; i++) lay(light, tiles, sizeof tiles / sizeof *tiles, i % 2, i / 2);
        break;
    case PATTERN_TUFTS:
        for (int i = 0; i < 4; i++) {
            if (i == 0 || i == 3) lay(light, grass, sizeof grass / sizeof *grass, i % 2, i / 2);
            else lay(light, sand, sizeof sand / sizeof *sand, i % 2, i / 2);
        }
        break;
    case PATTERN_STIPPLE:
        for (int y = 0; y < TILE; y++)
            for (int x = 0; x < TILE; x++) light[y * TILE + x] = (float)((x + y) % 2);
        break;
    default: break;
    }
#undef SOMEWHERE
    for (int i = 0; i < TILE * TILE; i++) {
        bytes[i * 2] = 255;
        bytes[i * 2 + 1] = (unsigned char)lroundf(255 * fminf(1, light[i]));
    }
    t = LoadTextureFromImage(image);
    SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
    return t;
}

/* ---- what stands on a desk ---- */

/* Every sign is there twice: what is paper of it, and what is ink. */
typedef unsigned char dots[SIGNS * SIGN_SIZE][2 * SIGN_SIZE];

static void dot(dots to, sign s, bool ink, int x, int y, bool is)
{
    if (x >= 0 && y >= 0 && x < SIGN_SIZE && y < SIGN_SIZE) to[(int)s * SIGN_SIZE + y][x + (ink ? SIGN_SIZE : 0)] = is;
}

static void fill(dots to, sign s, bool ink, int x, int y, int w, int h)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) dot(to, s, ink, x + i, y + j, true);
}

/* A sheet, with a corner that is cut off, or turned down so that a triangle is seen of its back */
static void sheet(dots to, sign s, int x, int y, int w, int h, int corner)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            const int beyond = i - (w - corner) - j;       /* how far to the right of the cut */
            if (beyond > 0) continue;
            dot(to, s, false, x + i, y + j, true);
            if (i < 2 || j < 2 || j >= h - 2 || i >= w - 2 || (corner && beyond > -2)) dot(to, s, true, x + i, y + j, true);
            if (corner && ((j == corner && i >= w - corner) || (i == w - corner && j <= corner))) dot(to, s, true, x + i, y + j, true);
        }
}

/* What the games have for themselves */
static struct { const char *const *dots; int rows; } own[SIGN_GAME_LAST - SIGN_GAME + 1];

static void make_signs(dots to)
{
    memset(to, 0, sizeof(dots));
    /* a folder, with its tab */
    sheet(to, SIGN_FOLDER, 1, 9, 62, 54, 0);
    for (int j = 0; j < 9; j++) {
        fill(to, SIGN_FOLDER, false, 9 - j / 2, 1 + j, 22 + j, 1);
        fill(to, SIGN_FOLDER, true, 9 - j / 2, 1 + j, j < 2 ? 22 + j : 2, 1);
        fill(to, SIGN_FOLDER, true, 29 + j / 2, 1 + j, 2, 1);
    }
    fill(to, SIGN_FOLDER, true, 3, 16, 58, 1);
    /* a calculator */
    sheet(to, SIGN_ENGINE, 1, 1, 62, 62, 0);
    fill(to, SIGN_ENGINE, true, 9, 7, 46, 1);
    fill(to, SIGN_ENGINE, true, 9, 15, 46, 1);
    fill(to, SIGN_ENGINE, true, 9, 7, 1, 9);
    fill(to, SIGN_ENGINE, true, 54, 7, 1, 9);
    fill(to, SIGN_ENGINE, true, 47, 10, 4, 3);
    for (int row = 0; row < 3; row++)
        for (int i = 0; i < 5; i++) fill(to, SIGN_ENGINE, true, 9 + i * 10, 20 + row * 7, 6, 4);
    /* a file of records: a heading, and columns */
    sheet(to, SIGN_RECORDS, 1, 1, 62, 62, 0);
    for (int j = 7; j < 16; j++)
        for (int i = 7; i < 57; i++) dot(to, SIGN_RECORDS, true, i, j, j == 7 || j == 15 || i == 7 || i == 56 || (i < 38 ? (i + j) % 2 : (i - 38) % 6 == 0));
    for (int j = 0; j < 3; j++)
        for (int i = 7; i < 57; i++) dot(to, SIGN_RECORDS, true, i, 21 + j * 6, i < 34 || (i > 37 && i < 46) || i > 49);
    /* a chart */
    sheet(to, SIGN_CHART, 1, 1, 62, 62, 0);
    for (int i = 0; i < 6; i++) {
        static const int high[] = {9, 14, 7, 20, 26, 17};
        fill(to, SIGN_CHART, true, 9 + i * 8, 34 - high[i], 6, high[i]);
    }
    fill(to, SIGN_CHART, true, 6, 35, 52, 1);
    /* a sheet of options, with one that is chosen */
    sheet(to, SIGN_OPTIONS, 1, 1, 62, 62, 0);
    for (int row = 0; row < 3; row++)
        for (int i = 0; i < 3; i++) {
            const int x = 8 + i * 17, y = 7 + row * 10, w = 15, h = 8;
            const bool chosen = i == (row * 2 + 1) % 3;
            for (int b = 0; b < h; b++)
                for (int a = 0; a < w; a++) dot(to, SIGN_OPTIONS, true, x + a, y + b, chosen || !a || !b || a == w - 1 || b == h - 1);
        }
    /* a document, with a corner turned down. What it is called is written on it. */
    sheet(to, SIGN_DOCUMENT, 2, 1, 60, 62, 14);
    /* books on a shelf */
    sheet(to, SIGN_BOOKS, 1, 1, 62, 62, 0);
    for (int i = 0; i < 6; i++) {
        static const struct { int x, w, h; } books[] = {{7, 9, 25}, {16, 7, 29}, {23, 9, 22}, {32, 8, 27}, {40, 6, 24}, {46, 10, 28}};
        const int x = books[i].x, w = books[i].w, y = 36 - books[i].h;
        for (int b = 0; b < books[i].h; b++)
            for (int a = 0; a < w; a++) dot(to, SIGN_BOOKS, true, x + a, y + b, !a || !b || a == w - 1 || b == 4 || b == 6 || (i % 3 == 1 && b > 6 && (a + b) % 2));
    }
    fill(to, SIGN_BOOKS, true, 4, 36, 56, 2);
    /* what a game has for itself, in the middle above the name */
    for (int k = SIGN_GAME; k <= SIGN_GAME_LAST; k++) {
        const char *const *dots = own[k - SIGN_GAME].dots;
        sheet(to, (sign)k, 1, 1, 62, 62, 0);
        for (int j = 0; j < own[k - SIGN_GAME].rows; j++)
            for (int i = 0; dots[j][i]; i++) dot(to, (sign)k, true, (SIGN_SIZE - (int)strlen(dots[j])) / 2 + i, 6 + j, dots[j][i] == '#');
    }
    /* a table from above, with a sheet on it, and chairs: somebody sits on two of them */
    sheet(to, SIGN_TABLE, 1, 1, 62, 62, 0);
    for (int j = 13; j < 31; j++)
        for (int i = 8; i < 56; i++) dot(to, SIGN_TABLE, true, i, j, i < 10 || i > 53 || j < 15 || j > 28 || ((i + j) % 2 && (i < 25 || i > 38 || j < 16 || j > 27)));
    for (int j = 17; j < 27; j++)
        for (int i = 27; i < 37; i++) dot(to, SIGN_TABLE, true, i, j, i == 27 || i == 36 || j == 17 || j == 26 || (j % 3 == 1 && i > 28 && i < 35));
    for (int k = 0; k < 6; k++) {
        const int x = 12 + k % 3 * 15, y = k < 3 ? 7 : 33;
        for (int b = 0; b < 4; b++)
            for (int a = 0; a < 10; a++) dot(to, SIGN_TABLE, true, x + a, y + b, k == 1 || k == 3 || !a || !b || a == 9 || b == 3);
    }
    /* the lines of a program, by how far they are in */
    sheet(to, SIGN_SCRIPT, 1, 1, 62, 62, 0);
    for (int i = 0; i < 6; i++) {
        static const unsigned char in[] = {0, 1, 2, 2, 1, 0}, wide[] = {17, 22, 26, 15, 9, 10};
        fill(to, SIGN_SCRIPT, true, 9 + in[i] * 7, 9 + i * 6, wide[i], 2);
    }
    /* a staff, with four notes on it */
    sheet(to, SIGN_MUSIC, 1, 1, 62, 62, 0);
    for (int line = 0; line < 5; line++) fill(to, SIGN_MUSIC, true, 6, 13 + line * 5, 52, 1);
    for (int k = 0; k < 4; k++) {
        static const int down[] = {29, 19, 24, 32};
        const int x = 11 + k * 12, y = down[k];
        fill(to, SIGN_MUSIC, true, x + 1, y, 6, 5);
        fill(to, SIGN_MUSIC, true, x, y + 1, 8, 3);
        fill(to, SIGN_MUSIC, true, x + 7, y - 12, 1, 13);
    }
}

static Texture2D signs(void)
{
    static dots made;
    static unsigned char bytes[SIGNS * SIGN_SIZE * SIGN_SIZE * 2 * 2];
    Image image = {bytes, SIGN_SIZE * 2, SIGNS * SIGN_SIZE, 1, PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA};
    make_signs(made);
    for (size_t i = 0; i < sizeof bytes / 2; i++) {
        bytes[i * 2] = 255;
        bytes[i * 2 + 1] = ((const unsigned char *)made)[i] ? 255 : 0;
    }
    return LoadTextureFromImage(image);
}

void paint_game_sign(sign s, const char *const *rows, int n)
{
    own[s - SIGN_GAME].dots = rows;
    own[s - SIGN_GAME].rows = n;
    if (!brush.open) return;
    UnloadTexture(brush.signs);
    brush.signs = signs();
}

bool paint_open(void)
{
    static unsigned char bytes[TILE * TILE * 2];
    Image grain = {bytes, TILE, TILE, 1, PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA}, ada;
    unsigned random = 3;
    if (brush.open) return true;
    for (int i = 0; i < PATTERNS; i++) brush.tiles[i] = tile_of((pattern)i);
    brush.dots = round_things(false);
    brush.rings = round_things(true);
    brush.signs = signs();
    /* Paper is not quite one colour: some of its fibres are lighter, and some darker. */
    for (int i = 0; i < TILE * TILE; i++) {
        const unsigned r = next_random(&random);
        bytes[i * 2] = r & 1 ? 255 : 0;
        bytes[i * 2 + 1] = (unsigned char)((r >> 3) % 11 * ((r >> 3) % 11) / 9);
    }
    brush.grain = LoadTextureFromImage(grain);
    SetTextureWrap(brush.grain, TEXTURE_WRAP_REPEAT);
    ada = LoadImageFromMemory(".png", ada_png, ada_png_size);
    brush.ada = LoadTextureFromImage(ada);
    GenTextureMipmaps(&brush.ada);
    SetTextureFilter(brush.ada, brush.ada.mipmaps > 1 ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(brush.ada, TEXTURE_WRAP_CLAMP);
    UnloadImage(ada);
    brush.zoom = brush.dense = 1;
    return brush.open = brush.dots.id && brush.ada.id;
}

void paint_close(void)
{
    if (!brush.open) return;
    for (int i = 0; i < PATTERNS; i++) UnloadTexture(brush.tiles[i]);
    UnloadTexture(brush.dots);
    UnloadTexture(brush.rings);
    UnloadTexture(brush.grain);
    UnloadTexture(brush.signs);
    UnloadTexture(brush.ada);
    free(brush.strokes);
    free(brush.cuts);
    memset(&brush, 0, sizeof brush);
}

void paint_zoom(float pixels, float density)
{
    brush.zoom = pixels;
    brush.dense = roundf(density);
}
void paint_high(float pixels) { brush.high = pixels; }
void paint_quiet(bool quiet)
{
    brush.quiet = quiet;
    brush.clips = 0;
    brush.layered = false;
    brush.stroke_n = brush.cut_n = 0;
}

/* ---- what lies on what ---- */

/* BeginScissorMode() would scale this once more on a dense screen, but not on a texture, as a host may have it. */
static void cut_off(const Rectangle *r)
{
    rlDrawRenderBatchActive();
    if (r) {
        rlEnableScissorTest();
        rlScissor((int)r->x, (int)(brush.high - r->y - r->height), (int)r->width, (int)r->height);
    } else rlDisableScissorTest();
}

static void do_stroke(const stroke *s)
{
    if (s->whole) {
        rlDrawRenderBatchActive();
        rlDisableColorBlend();
        DrawTexturePro(s->what, s->from, s->to, (Vector2){0, 0}, 0, s->c[0]);
        rlDrawRenderBatchActive();
        rlEnableColorBlend();
    } else if (s->what.id) DrawTexturePro(s->what, s->from, s->to, (Vector2){0, 0}, 0, s->c[0]);
    else if (s->shaded) DrawRectangleGradientEx(s->to, s->c[0], s->c[1], s->c[2], s->c[3]);
    else DrawRectangleRec(s->to, s->c[0]);
}

static void put(stroke s)
{
    if (!brush.layered) {
        do_stroke(&s);
        return;
    }
    if (brush.stroke_n == brush.stroke_room) {
        brush.stroke_room = brush.stroke_room ? brush.stroke_room * 2 : 4096;
        brush.strokes = realloc(brush.strokes, (size_t)brush.stroke_room * sizeof *brush.strokes);
        if (!brush.strokes) abort();
    }
    s.layer = brush.layer;
    s.cut = brush.clips ? brush.cut[brush.clips - 1] : -1;
    brush.strokes[brush.stroke_n++] = s;
}

void paint_picture(Texture2D what, Rectangle from, Rectangle to, Color c)
{
    if (!brush.quiet) put((stroke){.what = what, .from = from, .to = to, .c = {c}});
}

void paint_drawn_part(Texture2D what, Rectangle part, Rectangle to)
{
    const Rectangle from = {part.x, (float)what.height - part.y - part.height, part.width, -part.height};
    if (!brush.quiet) put((stroke){.what = what, .from = from, .to = to, .c = {WHITE}, .whole = true});
}

void paint_drawn(Texture2D what, Rectangle to) { paint_drawn_part(what, (Rectangle){0, 0, (float)what.width, (float)what.height}, to); }

void paint_layer(int layer)
{
    if (brush.quiet) return;
    brush.layered = true;
    brush.layer = layer;
}

/* One layer, or with -1 all of them, as they were drawn */
static void show(int layer)
{
    int cut = -1;
    for (int i = 0; i < brush.stroke_n; i++) {
        const stroke *s = &brush.strokes[i];
        if (layer >= 0 && s->layer != layer) continue;
        if (s->cut != cut) cut_off(s->cut < 0 ? NULL : &brush.cuts[s->cut]);
        cut = s->cut;
        do_stroke(s);
    }
    if (cut >= 0) cut_off(NULL);
}

void paint_layers(const int *layers, int n)
{
    for (int i = 0; i < n; i++) show(layers[i]);
    brush.stroke_n = brush.cut_n = brush.clips = 0;
    brush.layered = false;
}

void paint_now(void)
{
    /* For once, what lies on what is as it was drawn. */
    show(-1);
    brush.stroke_n = 0;
    rlDrawRenderBatchActive();
}

/* ---- shapes ---- */

static float snapped(float x) { return roundf(x * brush.zoom) / brush.zoom; }

void box(float x, float y, float w, float h, Color c)
{
    const float x0 = snapped(x), y0 = snapped(y);
    if (brush.quiet || !c.a || w <= 0 || h <= 0) return;
    put((stroke){.to = {x0, y0, fmaxf(snapped(x + w) - x0, 1 / brush.zoom), fmaxf(snapped(y + h) - y0, 1 / brush.zoom)}, .c = {c}});
}

static void round_thing(Texture2D t, float x, float y, float radius, Color c)
{
    const float size = radius * 2 * brush.zoom;
    int i = 0;
    if (brush.quiet || !c.a) return;
    while (i < DOTS - 1 && dot_at(i).width < size) i++;
    paint_picture(t, dot_at(i), (Rectangle){x - radius, y - radius, radius * 2, radius * 2}, c);
}

void disc(float x, float y, float radius, Color c) { round_thing(brush.dots, x, y, radius, c); }
void ring(float x, float y, float radius, Color c) { round_thing(brush.rings, x, y, radius, c); }

void frame(Rectangle r, float wide, Color c)
{
    box(r.x, r.y, r.width, wide, c);
    box(r.x, r.y + r.height - wide, r.width, wide, c);
    box(r.x, r.y, wide, r.height, c);
    box(r.x + r.width - wide, r.y, wide, r.height, c);
}

/* Line by line: what is between the two circles at the left, and at the right */
void hoop(Rectangle r, float wide, Color c)
{
    const float outer = r.width / 2, inner = outer - wide, x = r.x + outer, y = r.y + r.height / 2, line = fmaxf(1 / brush.zoom, 0.5f);
    if (brush.quiet || outer <= 0) return;
    for (float at = -outer; at < outer; at += line) {
        const float middle = at + line / 2, out = sqrtf(fmaxf(0, outer * outer - middle * middle)), in = fabsf(middle) < inner ? sqrtf(inner * inner - middle * middle) : 0;
        if (in <= 0) box(x - out, y + at, out * 2, line, c);
        else {
            box(x - out, y + at, out - in, line, c);
            box(x + in, y + at, out - in, line, c);
        }
    }
}

void plate(Rectangle r, Color c)
{
    box(r.x + 2, r.y, r.width - 4, r.height, c);
    box(r.x + 1, r.y + 1, r.width - 2, r.height - 2, c);
    box(r.x, r.y + 2, r.width, r.height - 4, c);
}

/* A dot of a sign is a point. Where that isn't a whole number of pixels, some dots are larger than others, which can't be seen if they
 * have two or three. If they are smaller, their edges are soft instead. */
void draw_sign(sign s, float x, float y, float size, Color ink, Color paper)
{
    const Rectangle to = {snapped(x), snapped(y), size, size};
    const float pixels = size / SIGN_SIZE * brush.zoom;
    if (brush.quiet) return;
    SetTextureFilter(brush.signs, pixels >= 2 || fabsf(pixels - roundf(pixels)) < 0.02f ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
    for (int k = 0; k < 2; k++)
        paint_picture(brush.signs, (Rectangle){(float)(k * SIGN_SIZE), (float)((int)s * SIGN_SIZE), SIGN_SIZE, SIGN_SIZE}, to, k ? ink : paper);
}

void small_document(float x, float y, Color ink, Color paper)
{
    box(x, y, 7, 13, ink);
    box(x + 7, y + 4, 4, 9, ink);
    for (int i = 0; i < 4; i++) box(x + 7 + (float)i, y + (float)i, 1, 4, ink);
    box(x + 1, y + 1, 5, 11, paper);
    box(x + 6, y + 5, 4, 7, paper);
    box(x + 7, y + 2, 1, 2, paper);
    box(x + 8, y + 3, 1, 1, paper);
}

void hole(float x, float y, float radius, const dress *d)
{
    if (d->windows) {
        disc(x, y, radius, d->ink);
        return;
    }
    /* Paper has a thickness, so its upper edge throws a shadow on what is behind. */
    const Color shadow = mixed(d->backdrop, BLACK, 0.38f);
    disc(x, y, radius, shadow);
    if (radius * brush.zoom > 2.5f) disc(x + radius * 0.07f, y + radius * 0.16f, radius * 0.86f, d->backdrop);
}

float card_lace(void) { return 15; }

void card(Rectangle r, const dress *d, bool from_above, bool to_below)
{
    const float lace = card_lace();
    if (brush.quiet) return;
    if (d->windows) {
        box(r.x, r.y, r.width, r.height, d->paper);
        frame(r, d->tabs ? 1 : 1.5f, line_on(d));
        return;
    }
    box(r.x + 2, r.y + 3, r.width, r.height, Fade(BLACK, 0.20f));
    box(r.x, r.y, r.width, r.height, d->paper);
    paint_picture(brush.grain, (Rectangle){0, 0, r.width, r.height}, r, Fade(WHITE, 0.55f));
    for (int side = 0; side < 2; side++) {
        const float x = side ? r.x + r.width - lace : r.x + lace;
        if (from_above) {
            hole(x, r.y + 8, 3.2f, d);
            cord(x, r.y - 1, r.y + 8, d);
        }
        if (to_below) {
            hole(x, r.y + r.height - 8, 3.2f, d);
            cord(x, r.y + r.height - 8, r.y + r.height + 1, d);
        }
    }
}

void cord(float x, float from, float to, const dress *d)
{
    if (d->windows) return;
    box(x - 1, from, 2, to - from, d->accent);
    box(x + 0.4f, from, 0.6f, to - from, mixed(d->accent, BLACK, 0.25f));
}

static Color thread(const dress *d, pattern p)
{
    const bool dark = contrast(tint_of(d->backdrop), (tint){255, 255, 255}) > 3;
    const float much = p == PATTERN_WEAVE ? 0.10f : p == PATTERN_DAMASK ? 0.13f : p == PATTERN_TURF ? 0.13f : p == PATTERN_ROAD ? 0.24f
                       : p == PATTERN_TILES ? 0.16f : p == PATTERN_TUFTS ? 0.26f : 0.42f;
    const Color plain = Fade(p == PATTERN_ROAD ? d->accent : dark ? WHITE : p == PATTERN_TURF || p == PATTERN_TUFTS ? BLACK : WHITE, much);
    if (p == PATTERN_STIPPLE) return d->thread.a ? d->thread : d->ink;     /* every other dot, all of it */
    /* A thread that has a colour is seen as what it is. */
    const Color own = {d->thread.r, d->thread.g, d->thread.b, (unsigned char)lroundf(255 * fminf(1, much * 3))};
    return d->thread.a ? mixed(plain, own, (float)d->thread.a / 255) : plain;
}

/* Its dots are whole pixels, or there would be waves in it. None is smaller than a point, or larger than three pixels: a launch screen can't know
 * more of a phone than how many pixels it has to a point, and Apps/launch.py draws them there. */
void stipple(Rectangle r, Color c)
{
    const float dot = fminf(3, fmaxf(brush.dense, roundf(brush.zoom))), x = roundf(r.x * brush.zoom), y = roundf(r.y * brush.zoom), w = roundf(r.width * brush.zoom), h = roundf(r.height * brush.zoom);
    if (brush.quiet) return;
    SetTextureFilter(brush.tiles[PATTERN_STIPPLE], TEXTURE_FILTER_POINT);
    paint_picture(brush.tiles[PATTERN_STIPPLE], (Rectangle){fmodf(x / dot, 2), fmodf(y / dot, 2), w / dot, h / dot},
                  (Rectangle){x / brush.zoom, y / brush.zoom, w / brush.zoom, h / brush.zoom}, c);
}

void backdrop(float w, float h, const dress *d, pattern p, float strength, double seconds)
{
    /* What falls, falls slowly. */
    const float fall = p == PATTERN_SNOW ? 9 : p == PATTERN_RAIN ? 46 : 0, drift = p == PATTERN_SNOW ? 3 : p == PATTERN_RAIN ? 16.5f : 0;
    const float x = (float)fmod(seconds * drift, TILE), y = (float)fmod(-seconds * fall, TILE);
    Color c = thread(d, p);
    if (brush.quiet || p == PATTERN_PLAIN || strength <= 0) return;
    c.a = (unsigned char)((float)c.a * strength);
    if (p == PATTERN_STIPPLE) {
        stipple((Rectangle){0, 0, w, h}, c);
        return;
    }
    paint_picture(brush.tiles[p], (Rectangle){x, y, w, h}, (Rectangle){0, 0, w, h}, c);
}

void swatch(Rectangle r, const dress *d, pattern p)
{
    Color c = thread(d, p);
    box(r.x, r.y, r.width, r.height, d->backdrop);
    if (brush.quiet || p == PATTERN_PLAIN) return;
    if (p == PATTERN_STIPPLE) {
        stipple(r, c);
        return;
    }
    c.a = (unsigned char)fminf(255, (float)c.a * 1.6f);            /* there is little of it */
    paint_picture(brush.tiles[p], (Rectangle){0, 0, r.width, r.height}, r, c);
}

void shades(Rectangle r, Color left, Color right, Color below)
{
    const Color none = Fade(below, 0);
    if (brush.quiet) return;
    put((stroke){.to = r, .c = {left, left, right, right}, .shaded = true});
    if (below.a) put((stroke){.to = r, .c = {none, below, below, none}, .shaded = true});
}

void corners(Rectangle r, Color above_left, Color between, Color below_right)
{
    if (!brush.quiet) put((stroke){.to = r, .c = {above_left, between, below_right, between}, .shaded = true});
}

float silhouette_shape(void) { return brush.ada.height ? (float)brush.ada.width / (float)brush.ada.height : 1; }

void silhouette(Rectangle r, Color c)
{
    paint_picture(brush.ada, (Rectangle){0, 0, (float)brush.ada.width, (float)brush.ada.height}, r, c);
}

static void clip_now(void)
{
    if (!brush.layered) cut_off(brush.clips ? &brush.clip[brush.clips - 1] : NULL);
}

void clip(Rectangle r)
{
    float x0 = floorf(r.x * brush.zoom), y0 = floorf(r.y * brush.zoom), x1 = ceilf((r.x + r.width) * brush.zoom), y1 = ceilf((r.y + r.height) * brush.zoom);
    if (brush.quiet || brush.clips == CLIPS) return;
    if (brush.clips) {
        const Rectangle in = brush.clip[brush.clips - 1];
        x0 = fmaxf(x0, in.x);
        y0 = fmaxf(y0, in.y);
        x1 = fminf(x1, in.x + in.width);
        y1 = fminf(y1, in.y + in.height);
    }
    brush.clip[brush.clips] = (Rectangle){x0, y0, fmaxf(0, x1 - x0), fmaxf(0, y1 - y0)};
    if (brush.layered) {
        if (brush.cut_n == brush.cut_room) {
            brush.cut_room = brush.cut_room ? brush.cut_room * 2 : 64;
            brush.cuts = realloc(brush.cuts, (size_t)brush.cut_room * sizeof *brush.cuts);
            if (!brush.cuts) abort();
        }
        brush.cut[brush.clips] = brush.cut_n;
        brush.cuts[brush.cut_n++] = brush.clip[brush.clips];
    }
    brush.clips++;
    clip_now();
}

void clip_end(void)
{
    if (brush.quiet || !brush.clips) return;
    brush.clips--;
    clip_now();
}
