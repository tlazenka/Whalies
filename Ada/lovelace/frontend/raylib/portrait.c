/*
 * Greys as black dots (see portrait.h).
 */
#include "portrait.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "paint.h"

enum { KEPT = 12 };

/* How light the greys of either picture become: these two are black and white, and what is between them goes by the third. */
static const struct { float black, white, light; } tones[PORTRAITS] = {{8, 235, 0.80f}, {8, 230, 0.72f}};

typedef struct { sitter who; int wide, high; Rectangle from; Texture2D dots; unsigned used; } made;

static struct {
    Image grey[PORTRAITS];
    bool whole[PORTRAITS];
    made kept[KEPT];
    unsigned uses;
} portraits;

bool portrait_open(sitter who, const unsigned char *png, int size, bool whole)
{
    Image *it = &portraits.grey[who];
    if (it->data) return true;
    *it = LoadImageFromMemory(".png", png, size);
    if (it->data) ImageFormat(it, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
    portraits.whole[who] = whole;
    return it->data != NULL;
}

void portrait_close(void)
{
    for (int i = 0; i < PORTRAITS; i++)
        if (portraits.grey[i].data) UnloadImage(portraits.grey[i]);
    for (int i = 0; i < KEPT; i++)
        if (portraits.kept[i].dots.id) UnloadTexture(portraits.kept[i].dots);
    memset(&portraits, 0, sizeof portraits);
}

bool portrait_there(sitter who) { return portraits.grey[who].data != NULL; }

float portrait_shape(sitter who)
{
    const Image *it = &portraits.grey[who];
    return it->height ? (float)it->width / (float)it->height : 1;
}

/* What is under a dot, on average */
static float under(const Image *it, float x0, float y0, float x1, float y1)
{
    const unsigned char *grey = it->data;
    float sum = 0, all = 0;
    for (int y = (int)y0; y < it->height && (float)y < y1; y++) {
        const float down = fminf(y1, (float)y + 1) - fmaxf(y0, (float)y);
        for (int x = (int)x0; x < it->width && (float)x < x1; x++) {
            const float much = down * (fminf(x1, (float)x + 1) - fmaxf(x0, (float)x));
            sum += much * (float)grey[y * it->width + x];
            all += much;
        }
    }
    return all > 0 ? sum / all : 255;
}

/* A dot is black or white, and never quite as light as it should be. What is missing or too much goes to those around it that come later,
 * as Floyd and Steinberg have found in 1976. Every other line goes from the right to the left, or it could be seen which way they go. */
static Texture2D dots_of(const made *m)
{
    const Image *it = &portraits.grey[m->who];
    const int w = m->wide, h = m->high;
    float *light = malloc((size_t)(w * h) * 2 * sizeof *light), *sharp = light + w * h;
    Image image = {calloc((size_t)(w * h), 2), w, h, 1, PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA};
    unsigned char *dots = image.data;
    Texture2D t;
    if (!light || !dots) abort();
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const float grey = under(it, m->from.x + m->from.width * (float)x / (float)w, m->from.y + m->from.height * (float)y / (float)h,
                                     m->from.x + m->from.width * (float)(x + 1) / (float)w, m->from.y + m->from.height * (float)(y + 1) / (float)h);
            const float much = (grey - tones[m->who].black) / (tones[m->who].white - tones[m->who].black);
            light[y * w + x] = powf(much < 0 ? 0 : much > 1 ? 1 : much, tones[m->who].light);
        }
    /* So few dots make everything soft, and so what is lighter than all around it becomes lighter still. */
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float around = 0;
            for (int i = 0; i < 9; i++) {
                const int ax = x + i % 3 - 1, ay = y + i / 3 - 1;
                around += light[(ay < 0 ? 0 : ay >= h ? h - 1 : ay) * w + (ax < 0 ? 0 : ax >= w ? w - 1 : ax)] / 9;
            }
            sharp[y * w + x] = light[y * w + x] + 0.8f * (light[y * w + x] - around);
        }
    for (int y = 0; y < h; y++) {
        const int way = y % 2 ? -1 : 1;
        for (int i = 0; i < w; i++) {
            const int x = way > 0 ? i : w - 1 - i, next = x + way, last = x - way;
            const float is = sharp[y * w + x], shown = is < 0.5f ? 0 : 1, rest = is - shown;
            dots[(y * w + x) * 2] = 255;
            dots[(y * w + x) * 2 + 1] = shown > 0 ? 0 : 255;
            if (next >= 0 && next < w) sharp[y * w + next] += rest * 7 / 16;
            if (y + 1 == h) continue;
            sharp[(y + 1) * w + x] += rest * 5 / 16;
            if (next >= 0 && next < w) sharp[(y + 1) * w + next] += rest / 16;
            if (last >= 0 && last < w) sharp[(y + 1) * w + last] += rest * 3 / 16;
        }
    }
    t = LoadTextureFromImage(image);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
    UnloadImage(image);
    free(light);
    return t;
}

/* The part of the picture for something of this shape. All of the painting is much higher than it is wide. The wider this is, the nearer
 * is she, but her head and her shoulders are always there. */
static Rectangle part(sitter who, float shape)
{
    const Image *it = &portraits.grey[who];
    const float all_w = (float)it->width, all_h = (float)it->height, near = (shape - all_w / all_h) / (1 - all_w / all_h);
    const float much = near < 0 ? 0 : near > 1 ? 1 : near, w = all_w * (1 - 0.28f * much), h = fminf(all_h, w / shape);
    return (Rectangle){all_w * 0.145f * much, all_h * 0.07f * much, w, h};
}

void draw_portrait(sitter who, Rectangle r, float zoom, Color ink)
{
    const float dot = fmaxf(1, roundf(zoom)), x = roundf(r.x * zoom), y = roundf(r.y * zoom);
    float wide, high;                              /* in dots, of which the last one may be only in part */
    made want = {.who = who}, *it = &portraits.kept[0];
    if (!portrait_there(who)) return;
    if (portraits.whole[who]) {
        const float shape = portrait_shape(who);
        want.wide = (int)(fminf(r.width, r.height * shape) * zoom / dot + 0.01f);
        want.high = (int)lroundf((float)want.wide / shape);
        wide = (float)want.wide;
        high = (float)want.high;
        want.from = (Rectangle){0, 0, (float)portraits.grey[who].width, (float)portraits.grey[who].height};
    } else {
        wide = r.width * zoom / dot;
        high = r.height * zoom / dot;
        want.wide = (int)ceilf(wide - 0.01f);
        want.high = (int)ceilf(high - 0.01f);
        if (want.high > 0) want.from = part(who, (float)want.wide / (float)want.high);
    }
    if (want.wide < 1 || want.high < 1 || want.wide > 2048 || want.high > 2048) return;
    for (int i = 0; i < KEPT; i++) {
        made *k = &portraits.kept[i];
        if (k->dots.id && k->who == who && k->wide == want.wide && k->high == want.high) {
            it = k;
            break;
        }
        if (k->used < it->used) it = k;
    }
    if (!it->dots.id || it->who != who || it->wide != want.wide || it->high != want.high) {
        if (it->dots.id) UnloadTexture(it->dots);          /* It is some frames since that one was drawn. */
        want.dots = dots_of(&want);
        *it = want;
    }
    it->used = ++portraits.uses;
    paint_picture(it->dots, (Rectangle){0, 0, wide, high}, (Rectangle){x / zoom, y / zoom, wide * dot / zoom, high * dot / zoom}, ink);
}
