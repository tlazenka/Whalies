/*
 * Type (see type.h).
 */
#include "type.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "paint.h"
#include "star.h"

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "external/stb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include "bold_otf.h"
#include "brush_otf.h"
#include "code_otf.h"
#include "glyphic_ttf.h"
#include "highway_ttf.h"
#include "label_otf.h"
#include "plain_bold_ttf.h"
#include "plain_ttf.h"
#include "poster_ttf.h"
#include "regency_ttf.h"
#include "signs_otf.h"
#include "stadium_ttf.h"
#include "star_otf.h"
#include "text_otf.h"

enum { ATLAS = 1024, KEPT = 8192, PLACES = 3, LINES = 256 };
#define EM_OF_TEXT 16.0f                           /* about what most is in */

typedef struct {
    stbtt_fontinfo info;
    float em, cap;                                 /* the scale of an em of one pixel, and the capitals in ems */
    int latin[0x180];                              /* the glyphs of the letters that are used most */
} cut;

typedef struct {
    uint32_t key;                                  /* 0 is nobody */
    short x, y, w, h, left, top;
} glyph;

static struct {
    cut faces[FACES];
    Texture2D atlas;
    int pen_x, pen_y, row;
    glyph kept[KEPT];
    int count;
    float zoom;
    bool open, quiet;
    bool code;                                     /* the text that is set next begins between two ` */
    bool star, tight;                              /* everything is set in the font of the desks, and its letters are nearer to each other */
    bool plain;                                    /* or in the one of the windows with tabs */
} press;

int type_next(const char *s, int *codepoint)
{
    const unsigned char *p = (const unsigned char *)s;
    const int n = p[0] < 0x80 ? 1 : p[0] >= 0xf0 ? 4 : p[0] >= 0xe0 ? 3 : p[0] >= 0xc0 ? 2 : 1;
    int c = n == 1 ? p[0] : p[0] & (0x7f >> n);
    if (!p[0]) return 0;
    if (p[0] >= 0x80 && n == 1) {
        *codepoint = 0xfffd;
        return 1;
    }
    for (int i = 1; i < n; i++) {
        if ((p[i] & 0xc0) != 0x80) {
            *codepoint = 0xfffd;
            return i;
        }
        c = c << 6 | (p[i] & 0x3f);
    }
    *codepoint = c;
    return n;
}

bool type_open(void)
{
    static const unsigned char *const files[FACES] = {text_otf, bold_otf, code_otf, signs_otf, glyphic_ttf, brush_otf, poster_ttf, regency_ttf, highway_ttf, stadium_ttf, label_otf, plain_ttf, plain_bold_ttf, star_otf};
    Image blank;
    if (press.open) return true;
    for (int i = 0; i < FACES; i++) {
        cut *f = &press.faces[i];
        int x0, y0, x1, y1;
        if (!stbtt_InitFont(&f->info, files[i], 0)) return false;
        f->em = stbtt_ScaleForMappingEmToPixels(&f->info, 1);
        for (int c = 0; c < 0x180; c++) f->latin[c] = stbtt_FindGlyphIndex(&f->info, c);
        f->cap = stbtt_GetGlyphBox(&f->info, f->latin['H'], &x0, &y0, &x1, &y1) ? (float)y1 * f->em : 0.7f;
    }
    blank.width = blank.height = ATLAS;
    blank.mipmaps = 1;
    blank.format = PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA;
    blank.data = calloc(ATLAS * ATLAS, 2);
    if (!blank.data) return false;
    press.atlas = LoadTextureFromImage(blank);
    free(blank.data);
    SetTextureFilter(press.atlas, TEXTURE_FILTER_POINT);
    press.zoom = 1;
    press.open = press.atlas.id != 0;
    press.pen_x = press.pen_y = 1;
    return press.open;
}

void type_close(void)
{
    if (press.open) UnloadTexture(press.atlas);
    memset(&press, 0, sizeof press);
}

static void (*watcher)(const char *, int, float, float, float, float);
void type_watch(void (*seen)(const char *s, int n, float x, float y, float w, float h)) { watcher = seen; }

void type_zoom(float pixels) { press.zoom = pixels; }
void type_quiet(bool quiet) { press.quiet = quiet; }

/* ---- dots ---- */

void type_star(bool on) { press.star = on; }
bool type_is_star(void) { return press.star; }
void type_tight(bool on) { press.tight = on; }
void type_plain(bool on) { press.plain = on; }

/* The face that is used for another one just now, and the size that it has then */
static face face_for(face f, float *em)
{
    if (!press.plain || press.star || (f != FACE_TEXT && f != FACE_BOLD && f != FACE_LABEL)) return f;
    *em *= f == FACE_LABEL ? 0.88f : 0.80f;
    return f == FACE_BOLD ? FACE_PLAIN_BOLD : FACE_PLAIN;
}

/* So many pixels are a dot. What is there to be read is in one size, and only what is meant to be larger or smaller isn't. */
static int dot_of(float em)
{
    const int text = (int)lroundf(1.2f * press.zoom), own = (int)lroundf(em * 0.9f * press.zoom / STAR_EM);
    const int dot = em < 12 ? own < text ? own : text : em <= 18.5f ? text : own > text ? own : text;
    return dot < 1 ? 1 : dot;
}

float type_less(face f, float em)
{
    const int dot = dot_of(em) - 1;
    float less;
    (void)f;
    if (!press.star) return em - 0.25f;
    if (dot < 1) return 0;
    less = (float)(dot * STAR_EM) / (0.9f * press.zoom);
    return dot < dot_of(EM_OF_TEXT) ? fminf(less, 11.9f) : less;
}

/* A letter as dots: `on` from two to the left of where it begins, and from eleven above the baseline */
enum { SQUARE = 26, AHEAD = 2, OVER = 11 };
typedef struct { bool on[SQUARE][SQUARE]; int next; } square;

static void put_dot(square *to, int x, int y)      /* y goes down, and is 0 below the baseline */
{
    if (x + AHEAD >= 0 && x + AHEAD < SQUARE && y + OVER >= 0 && y + OVER < SQUARE) to->on[y + OVER][x + AHEAD] = true;
}

static void put_dots(square *to, const star_letter *it, int left)
{
    int x = 0, y = 0;
    for (const char *s = it->dots; *s; s++) {
        if (*s == '#') put_dot(to, left + x, y - it->top - 1);
        x = *s == '/' ? 0 : x + 1;
        y += *s == '/';
    }
}

/* False if neither the font has it, nor star.c. */
static bool dots_of(int codepoint, square *to)
{
    const cut *f = &press.faces[FACE_STAR];
    star_letter own = {0};
    int under = 0, glyph, next, bearing, x0, y0, x1, y1, left = SQUARE, right = 0;
    const bool added = star_find(codepoint, &own, &under);
    memset(to, 0, sizeof *to);
    if (codepoint == 0xa0) codepoint = ' ';
    if (added && !under) {
        put_dots(to, &own, own.left);
        to->next = own.next;
        return true;
    }
    if (under == 0x131) {                          /* the font has no i without a dot */
        star_letter stem;
        star_find(under, &stem, &under);
        put_dots(to, &stem, 0);
        to->next = stem.next;
    } else {
        unsigned char gray[SQUARE * SQUARE] = {0};
        if (!(glyph = stbtt_FindGlyphIndex(&f->info, under ? under : codepoint))) return false;
        stbtt_GetGlyphHMetrics(&f->info, glyph, &next, &bearing);
        to->next = codepoint == ' ' ? 3 : (int)lroundf((float)next * f->em * STAR_EM);
        stbtt_GetGlyphBitmapBox(&f->info, glyph, f->em * STAR_EM, f->em * STAR_EM, &x0, &y0, &x1, &y1);
        if (x1 - x0 > SQUARE || y1 - y0 > SQUARE) return false;
        if (x1 > x0 && y1 > y0) stbtt_MakeGlyphBitmap(&f->info, gray, x1 - x0, y1 - y0, SQUARE, f->em * STAR_EM, f->em * STAR_EM, glyph);
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++)
                if (gray[(y - y0) * SQUARE + x - x0] > 127) put_dot(to, x, y);
    }
    if (!added) return true;
    /* The accent stands above the middle of the letter. */
    for (int y = 0; y < SQUARE; y++)
        for (int x = 0; x < SQUARE; x++)
            if (to->on[y][x]) {
                left = x < left ? x : left;
                right = x > right ? x : right;
            }
    put_dots(to, &own, left - AHEAD + (right - left + 1 - own.wide + 1) / 2);
    return true;
}

/* How far it is to the next letter, in dots, or 0 if this one isn't there. That is asked all the time, and so it is kept. */
static int next_of(int codepoint)
{
    enum { NEAR = 0x180 };
    static signed char kept[NEAR];
    square s;
    int next;
    if (codepoint < NEAR && kept[codepoint]) return kept[codepoint] > 0 ? kept[codepoint] : 0;
    next = dots_of(codepoint, &s) ? s.next : 0;
    if (codepoint < NEAR) kept[codepoint] = (signed char)(next ? next : -1);
    return next;
}

/* The face that has a letter: this one, or the one for signs, or one that has more letters */
static int find(face *f, int c)
{
    int g = c < 0x180 ? press.faces[*f].latin[c] : stbtt_FindGlyphIndex(&press.faces[*f].info, c);
    if (g || c < 0x20) return g;
    if ((g = stbtt_FindGlyphIndex(&press.faces[FACE_SIGNS].info, c))) *f = FACE_SIGNS;
    else if (c < 0x180 && (g = press.faces[FACE_TEXT].latin[c])) *f = FACE_TEXT;
    else if ((g = stbtt_FindGlyphIndex(&press.faces[FACE_PLAIN].info, c))) *f = FACE_PLAIN;
    return g;
}

bool type_has(face f, int codepoint)
{
    float em = 16;
    if (press.star) return next_of(codepoint) != 0;
    f = face_for(f, &em);
    return find(&f, codepoint) != 0;
}

static void start_over(void)
{
    /* What has been drawn from the texture has to be on the screen before something else is in it. */
    paint_now();
    memset(press.kept, 0, sizeof press.kept);
    press.count = 0;
    press.pen_x = press.pen_y = 1;
    press.row = 0;
}

/* What is drawn from the font of the desks: the square that has its dots, with every one of them twice if it is bold */
static void dots_to_gray(const square *s, int dot, bool bold, int x0, int y0, glyph *g, unsigned char *gray)
{
    for (int y = 0; y < g->h; y++)
        for (int x = 0; x < g->w; x++) {
            const int column = x / dot + x0, row = y / dot + y0;
            gray[y * g->w + x] = s->on[row][column] || (bold && column && s->on[row][column - 1]) ? 255 : 0;
        }
}

/* In the font of the desks `index` is the letter itself, and `place` is 1 if it is bold. */
static const glyph *made(face f, int index, float px, int place)
{
    static unsigned char gray[256 * 256], pair[256 * 256 * 2];
    const int dot = f == FACE_STAR ? (int)lroundf(px / STAR_EM) : 0;
    square dots;
    const cut *of = &press.faces[f];
    const int quarter = (int)lroundf(px * 4);
    const uint32_t key = (uint32_t)(f + 1) << 28 | (uint32_t)(quarter & 0x3ff) << 18 | (uint32_t)place << 16 | (uint32_t)(index & 0xffff);
    uint32_t slot = key * 2654435761u >> 19;
    const float scale = of->em * (float)quarter / 4;
    int x0, y0, x1, y1, left = 0, top = 0;
    glyph *g;
    for (; press.kept[slot].key; slot = (slot + 1) % KEPT)
        if (press.kept[slot].key == key) return &press.kept[slot];
    if (press.count > KEPT * 3 / 4) {
        start_over();
        slot = key * 2654435761u >> 19;
    }
    if (dot) {
        x0 = y0 = SQUARE;
        x1 = y1 = 0;
        dots_of(index, &dots);
        for (int y = 0; y < SQUARE; y++)
            for (int x = 0; x < SQUARE - 1; x++)
                if (dots.on[y][x]) {
                    x0 = x < x0 ? x : x0;
                    y0 = y < y0 ? y : y0;
                    x1 = x + 1 + place > x1 ? x + 1 + place : x1;
                    y1 = y + 1;
                }
        if (x1 < x0) x1 = x0;
        if (y1 < y0) y1 = y0;
        left = x0;
        top = y0;
        x0 = (x0 - AHEAD) * dot;
        y0 = (y0 - OVER) * dot;
        x1 = (x1 - AHEAD) * dot;
        y1 = (y1 - OVER) * dot;
    } else stbtt_GetGlyphBitmapBoxSubpixel(&of->info, index, scale, scale, (float)place / PLACES, 0, &x0, &y0, &x1, &y1);
    if (x1 - x0 > 255) x1 = x0 + 255;
    if (y1 - y0 > 255) y1 = y0 + 255;
    if (press.pen_x + x1 - x0 + 1 > ATLAS) {
        press.pen_x = 1;
        press.pen_y += press.row + 1;
        press.row = 0;
    }
    if (press.pen_y + y1 - y0 + 1 > ATLAS) {
        start_over();
        slot = key * 2654435761u >> 19;
    }
    g = &press.kept[slot];
    g->key = key;
    g->x = (short)press.pen_x;
    g->y = (short)press.pen_y;
    g->w = (short)(x1 - x0);
    g->h = (short)(y1 - y0);
    g->left = (short)x0;
    g->top = (short)y0;
    press.count++;
    if (g->w > 0 && g->h > 0) {
        memset(gray, 0, (size_t)(g->w * g->h));
        if (dot) dots_to_gray(&dots, dot, place != 0, left, top, g, gray);
        else stbtt_MakeGlyphBitmapSubpixel(&of->info, gray, g->w, g->h, g->w, scale, scale, (float)place / PLACES, 0, index);
        for (int i = 0; i < g->w * g->h; i++) {
            pair[i * 2] = 255;
            pair[i * 2 + 1] = gray[i];
        }
        UpdateTextureRec(press.atlas, (Rectangle){(float)g->x, (float)g->y, (float)g->w, (float)g->h}, pair);
        press.pen_x += g->w + 1;
        if (g->h > press.row) press.row = g->h;
    }
    return g;
}

/* Goes along a text, and draws it if it is told to. Positions are in pixels here. */
static float along(face f, float em, const char *s, int n, float x, float y, Color c, bool draw, float until, int *fits)
{
    const bool marked = f == FACE_TEXT;
    const int dot = press.star ? dot_of(em) : 0;
    const face own = face_for(f, &em);
    const float whole = dot ? (float)(dot * STAR_EM) : roundf(em * press.zoom * 4) / 4, small = dot ? whole : roundf(em * press.zoom * 3.72f) / 4, start = x;
    float px = marked && press.code ? small : whole;
    const char *const end = n < 0 ? NULL : s + n, *const begin = s;
    face before_face = FACES;
    int before = 0;
    if (!press.open) return 0;
    f = marked && press.code ? FACE_CODE : own;
    while (end ? s < end : *s != 0) {
        int codepoint = 0, advance = 0, bearing, g;
        const int bytes = type_next(s, &codepoint);
        face has = f;
        if (!bytes) break;
        if (marked && codepoint == '`') {
            f = f == FACE_CODE ? own : FACE_CODE;
            px = f == FACE_CODE ? small : whole;
            before = 0;
            s++;
            continue;
        }
        if (codepoint == '\t') codepoint = ' ';
        if (dot && codepoint >= 0x20 && next_of(codepoint)) {
            const bool bold = f == FACE_BOLD || (marked && f == FACE_CODE);
            const float next = (float)((next_of(codepoint) + (bold && codepoint != ' ') - press.tight) * dot);
            if (fits && x + next - start > until) {
                *fits = (int)(s - begin);
                return x - start;
            }
            if (draw && codepoint > 0x20) {
                const glyph *it = made(FACE_STAR, codepoint, whole, bold);
                if (it->w > 0)
                    paint_picture(press.atlas, (Rectangle){(float)it->x, (float)it->y, (float)it->w, (float)it->h},
                                  (Rectangle){(roundf(x) + (float)it->left) / press.zoom, (roundf(y) + (float)it->top) / press.zoom, (float)it->w / press.zoom, (float)it->h / press.zoom}, c);
            }
            x += next;
            before = 0;
            s += bytes;
            continue;
        }
        if (f == FACE_STAR) has = FACE_TEXT;
        g = find(&has, codepoint);
        if (before && before_face == has && has != FACE_CODE)
            x += (float)stbtt_GetGlyphKernAdvance(&press.faces[has].info, before, g) * press.faces[has].em * px;
        stbtt_GetGlyphHMetrics(&press.faces[has].info, g, &advance, &bearing);
        if (codepoint < 0x20) advance = 0;
        if (fits && x + (float)advance * press.faces[has].em * px - start > until) {
            *fits = (int)(s - begin);
            return x - start;
        }
        if (draw && codepoint > 0x20) {
            const float whole = floorf(x);
            int place = (int)((x - whole) * PLACES + 0.5f);
            const float at = place == PLACES ? whole + 1 : whole;
            const glyph *it = made(has, g, px, place == PLACES ? 0 : place);
            if (it->w > 0)
                paint_picture(press.atlas, (Rectangle){(float)it->x, (float)it->y, (float)it->w, (float)it->h},
                              (Rectangle){(at + (float)it->left) / press.zoom, (roundf(y) + (float)it->top) / press.zoom, (float)it->w / press.zoom, (float)it->h / press.zoom}, c);
        }
        x += (float)advance * press.faces[has].em * px;
        before = g;
        before_face = has;
        s += bytes;
    }
    if (fits) *fits = (int)(s - begin);
    return x - start;
}

float type_width(face f, float em, const char *s, int n) { return along(f, em, s, n, 0, 0, BLANK, false, 0, NULL) / press.zoom; }

float type_draw(face f, float em, const char *s, int n, float x, float y, Color c)
{
    const float w = along(f, em, s, n, x * press.zoom, y * press.zoom, c, !press.quiet && c.a > 0, 0, NULL) / press.zoom;
    if (watcher) watcher(s, n < 0 ? (int)strlen(s) : n, x, y - type_cap(f, em), w, type_cap(f, em));
    return x + w;
}

float type_cap(face f, float em)
{
    if (press.star) return (float)(STAR_CAP * dot_of(em)) / press.zoom;
    f = face_for(f, &em);
    return press.faces[f].cap * em;
}

int type_fit(face f, float em, const char *s, int n, float width)
{
    int fits = 0;
    along(f, em, s, n, 0, 0, BLANK, false, width * press.zoom, &fits);
    return fits;
}

/* Whether a place in a text is between two ` */
static bool between(const char *s, int at)
{
    bool code = false;
    for (int i = 0; i < at; i++) code ^= s[i] == '`';
    return code;
}

int type_lines(face f, float em, const char *s, float width, line *lines, int cap)
{
    int count = 0, at = 0;
    for (;;) {
        const int all = (int)strcspn(s + at, "\n");
        int left = all, begin = at;
        do {
            int fits;
            press.code = f == FACE_TEXT && between(s, begin);
            fits = left ? type_fit(f, em, s + begin, left, width) : 0;
            press.code = false;
            if (fits < left) {
                /* Back to where a word ends. A word that is longer than the line is broken, and so is Japanese. */
                int k = fits;
                while (k > 0 && s[begin + k] != ' ') k--;
                if (k > 0) fits = k;
                if (!fits) {
                    int c;
                    fits = type_next(s + begin, &c);
                }
            }
            if (count < cap) lines[count] = (line){begin, fits};
            count++;
            begin += fits;
            left -= fits;
            while (left && s[begin] == ' ') {
                begin++;
                left--;
            }
        } while (left > 0);
        at += all;
        if (!s[at]) break;
        at++;
    }
    return count;
}

static float block(face f, float em, const char *s, float x, float y, float width, float leading, int most, Color c, bool draw)
{
    line lines[LINES];
    int n = type_lines(f, em, s, width, lines, LINES);
    const bool cut_off = most && n > most;
    if (n > LINES) n = LINES;
    if (cut_off) n = most;
    for (int i = 0; draw && i < n; i++) {
        const float base = y + leading * (float)i + (leading + type_cap(f, em)) / 2;
        press.code = f == FACE_TEXT && between(s, lines[i].at);
        if (cut_off && i == n - 1) {
            const float dots = type_width(f, em, "\xe2\x80\xa6", -1);
            const int fits = type_fit(f, em, s + lines[i].at, (int)strcspn(s + lines[i].at, "\n"), width - dots);
            const float to = type_draw(f, em, s + lines[i].at, fits, x, base, c);
            press.code = false;
            type_draw(f, em, "\xe2\x80\xa6", -1, to, base, c);
        } else type_draw(f, em, s + lines[i].at, lines[i].n, x, base, c);
        press.code = false;
    }
    return leading * (float)n;
}

float type_block(face f, float em, const char *s, float x, float y, float width, float leading, int most, Color c)
{
    return block(f, em, s, x, y, width, leading, most, c, true);
}

float type_block_height(face f, float em, const char *s, float width, float leading, int most)
{
    return block(f, em, s, 0, 0, width, leading, most, BLANK, false);
}
