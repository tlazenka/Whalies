// A fan's thought cloud (see stadium/thought.h) follows ThoughtArtwork.swift and ThoughtCloud.swift,
// with a mustard bottle in the fourth slot for both raylib skins.

#include "stadium/thought.h"

#include <math.h>
#include <string.h>

#include "internal.h"

const sc_paint sc_thought_ink = {0.11, 0.18, 0.25};
const sc_paint sc_thought_paper = {1, 1, 1};

static sc_v2f P(float x, float y) {
    sc_v2f p = {x, y};
    return p;
}

// MARK: ThoughtArtwork.Key

sc_thought_key sc_thought_key_make(int symbol, int next, int step) {
    sc_thought_key k = {symbol, next, step < 0 ? 0 : step > 11 ? 11 : step};
    return k;
}

sc_thought_key sc_thought_key_of(const sc_thought_frame *f) {
    sc_thought_key k;
    k.symbol = f->symbol;
    k.next = f->spinning ? f->next_symbol : f->symbol;
    int step = (int)(f->progress * 12);
    k.step = f->spinning ? (step < 0 ? 0 : step > 11 ? 11 : step) : 0;
    return k;
}

// MARK: ThoughtArtwork's glyphs

typedef struct shape_list {
    sc_thought_shape *out;
    int count, cap;
} shape_list;

static sc_thought_shape *push(shape_list *l, int layer, sc_paint paint) {
    if (l->count >= l->cap) {
        return NULL;
    }
    sc_thought_shape *s = &l->out[l->count++];
    s->layer = layer;
    s->count = 0;
    s->paint = paint;
    return s;
}

static void polygon(shape_list *l, int layer, const sc_v2f *points, int count, sc_paint paint) {
    sc_thought_shape *s = push(l, layer, paint);
    if (!s) {
        return;
    }
    s->count = count < SC_THOUGHT_POINTS ? count : SC_THOUGHT_POINTS;
    memcpy(s->points, points, sizeof(sc_v2f) * (size_t)s->count);
}

/// ThoughtArtwork.ellipse: 32 points.
static void art_ellipse(shape_list *l, sc_v2f centre, sc_v2f radius, sc_paint paint) {
    sc_v2f points[32];
    for (int n = 0; n < 32; n++) {
        float a = (float)n * 2 * FPI / 32;
        points[n] = P(centre.x + cosf(a) * radius.x, centre.y + sinf(a) * radius.y);
    }
    polygon(l, SC_THOUGHT_SYMBOL, points, 32, paint);
}

static void line(shape_list *l, sc_v2f a, sc_v2f b, float width, sc_paint paint) {
    sc_v2f d = P(b.x - a.x, b.y - a.y);
    float length = sqrtf(d.x * d.x + d.y * d.y);
    float k = width / fmax_s(length, 0.001f) / 2;
    sc_v2f side = P(-d.y * k, d.x * k);
    sc_v2f points[4] = {P(a.x - side.x, a.y - side.y), P(b.x - side.x, b.y - side.y), P(b.x + side.x, b.y + side.y), P(a.x + side.x, a.y + side.y)};
    polygon(l, SC_THOUGHT_SYMBOL, points, 4, paint);
}

static void rect(shape_list *l, float x0, float y0, float x1, float y1, sc_paint paint) {
    sc_v2f points[4] = {P(x0, y0), P(x1, y0), P(x1, y1), P(x0, y1)};
    polygon(l, SC_THOUGHT_SYMBOL, points, 4, paint);
}

// A flared yellow squeeze bottle. Convex pieces let the reel clip the shoulders, cap and label separately.
static void mustard_bottle(shape_list *l, sc_paint ink, bool stacked) {
    const sc_paint yellow = sc_paint_make(1, 0.81, 0.03), gold = sc_paint_make(0.94, 0.53, 0.03);
    const sc_paint red = sc_paint_make(0.82, 0.09, 0.12);
    sc_v2f nozzle[] = {P(-0.18f, 0.49f), P(0.18f, 0.49f), P(0.10f, 0.92f), P(-0.10f, 0.92f)};
    sc_v2f tip[] = {P(-0.10f, 0.54f), P(0.10f, 0.54f), P(0.04f, 0.85f), P(-0.04f, 0.85f)};
    polygon(l, SC_THOUGHT_SYMBOL, nozzle, 4, ink);
    polygon(l, SC_THOUGHT_SYMBOL, tip, 4, yellow);
    rect(l, -0.28f, 0.34f, 0.28f, 0.60f, ink);
    rect(l, -0.21f, 0.41f, 0.21f, 0.53f, yellow);

    if (stacked) {
        rect(l, -0.36f, 0.10f, 0.36f, 0.41f, ink);
        rect(l, -0.49f, -0.81f, 0.49f, 0.21f, ink);
        rect(l, -0.28f, 0.08f, 0.28f, 0.33f, yellow);
        rect(l, -0.41f, -0.73f, 0.41f, 0.13f, yellow);
        rect(l, -0.41f, -0.49f, 0.41f, -0.06f, sc_thought_paper);
        rect(l, -0.41f, -0.42f, 0.41f, -0.13f, red);
        return;
    }

    sc_v2f body[] = {P(-0.40f, -0.84f), P(0.40f, -0.84f), P(0.50f, -0.79f), P(0.53f, -0.69f),
                     P(0.50f, 0.03f), P(0.46f, 0.20f), P(0.27f, 0.41f), P(-0.27f, 0.41f),
                     P(-0.46f, 0.20f), P(-0.50f, 0.03f), P(-0.53f, -0.69f), P(-0.50f, -0.79f)};
    polygon(l, SC_THOUGHT_SYMBOL, body, 12, ink);
    for (int i = 0; i < 12; i++) {
        body[i].x *= 0.85f;
        body[i].y = body[i].y * 0.88f - 0.025f;
    }
    polygon(l, SC_THOUGHT_SYMBOL, body, 12, gold);
    for (int i = 0; i < 12; i++) {
        body[i].x = body[i].x * 0.88f - 0.05f;
        body[i].y = body[i].y * 0.93f + 0.02f;
    }
    polygon(l, SC_THOUGHT_SYMBOL, body, 12, yellow);
    // Shoulder ribs, highlight and a slanted red band with a white border.
    for (int i = 0; i < 3; i++) {
        float y = 0.08f + 0.08f * (float)i, w = 0.38f - 0.06f * (float)i;
        rect(l, -w, y, w, y + 0.035f, gold);
    }
    line(l, P(-0.33f, 0.04f), P(-0.22f, 0.25f), 0.065f, sc_thought_paper);
    sc_v2f label[] = {P(-0.43f, -0.58f), P(0.43f, -0.45f), P(0.42f, 0.04f), P(-0.42f, -0.09f)};
    polygon(l, SC_THOUGHT_SYMBOL, label, 4, sc_thought_paper);
    label[0].y += 0.06f;
    label[1].y += 0.06f;
    label[2].y -= 0.06f;
    label[3].y -= 0.06f;
    polygon(l, SC_THOUGHT_SYMBOL, label, 4, red);
}

/// Field's drawn glyphs.
static void rounded_glyph(shape_list *l, int symbol) {
    const sc_paint ink = sc_thought_ink;
    switch (symbol) {
    case SC_SYMBOL_HOT_DOG: {
        sc_paint bun = sc_paint_make(0.91, 0.65, 0.3), sausage = sc_paint_make(0.69, 0.19, 0.1), mustard = sc_paint_make(1, 0.86, 0.08);
        int first = l->count;
        art_ellipse(l, P(0, 0), P(0.98f, 0.5f), ink);
        art_ellipse(l, P(0, 0), P(0.91f, 0.43f), bun);
        art_ellipse(l, P(0, 0.05f), P(0.88f, 0.23f), sausage);
        static const float stripe[6][2] = {{-0.65f, 0.05f}, {-0.4f, 0.13f}, {-0.15f, -0.03f}, {0.1f, 0.13f}, {0.35f, -0.03f}, {0.62f, 0.08f}};
        for (int n = 1; n < 6; n++) {
            line(l, P(stripe[n - 1][0], stripe[n - 1][1]), P(stripe[n][0], stripe[n][1]), 0.09f, mustard);
        }
        const float a = 0.22f;
        for (int i = first; i < l->count; i++) {
            sc_thought_shape *s = &l->out[i];
            for (int k = 0; k < s->count; k++) {
                sc_v2f q = s->points[k];
                s->points[k] = P(q.x * cosf(a) - q.y * sinf(a), q.x * sinf(a) + q.y * cosf(a));
            }
        }
        break;
    }
    case SC_SYMBOL_BASEBALL: {
        art_ellipse(l, P(0, 0), P(0.74f, 0.74f), ink);
        art_ellipse(l, P(0, 0), P(0.65f, 0.65f), sc_thought_paper);
        sc_paint red = sc_paint_make(0.8, 0.18, 0.15);
        static const float sides[2] = {-1, 1};
        for (int s = 0; s < 2; s++) {
            float side = sides[s];
            sc_v2f seam[7];
            for (int n = 0; n <= 6; n++) {
                float y = (float)n * 0.18f - 0.54f;
                seam[n] = P(side * (0.28f + 0.3f * y * y), y);
            }
            for (int n = 1; n < 7; n++) {
                line(l, seam[n - 1], seam[n], 0.045f, red);
            }
            for (int n = 0; n < 7; n++) {
                sc_v2f p = seam[n];
                line(l, P(p.x + -0.08f, p.y + -0.04f), P(p.x + 0.08f, p.y + 0.04f), 0.04f, red);
            }
        }
        break;
    }
    case SC_SYMBOL_MUSIC: {
        art_ellipse(l, P(-0.39f, -0.4f), P(0.25f, 0.17f), ink);
        art_ellipse(l, P(0.35f, -0.25f), P(0.25f, 0.17f), ink);
        line(l, P(-0.19f, -0.4f), P(-0.19f, 0.54f), 0.13f, ink);
        line(l, P(0.55f, -0.25f), P(0.55f, 0.69f), 0.13f, ink);
        sc_v2f flag[4] = {P(-0.25f, 0.35f), P(0.61f, 0.5f), P(0.61f, 0.75f), P(-0.25f, 0.6f)};
        polygon(l, SC_THOUGHT_SYMBOL, flag, 4, ink);
        break;
    }
    case SC_SYMBOL_MUSTARD:
        mustard_bottle(l, ink, false);
        break;
    case SC_THOUGHT_QUESTION: {
        // One continuous hook leaves no seams when the board is seen from across the field.
        static const sc_v2f hook[] = {
            {-0.57f, 0.37f}, {-0.54f, 0.55f}, {-0.46f, 0.70f}, {-0.33f, 0.81f}, {-0.18f, 0.87f}, {0, 0.89f},
            {0.18f, 0.87f}, {0.34f, 0.81f}, {0.47f, 0.70f}, {0.55f, 0.56f}, {0.57f, 0.40f}, {0.54f, 0.24f},
            {0.46f, 0.11f}, {0.19f, -0.10f}, {0.15f, -0.17f}, {0.14f, -0.30f}, {-0.16f, -0.30f}, {-0.16f, -0.16f},
            {-0.13f, -0.04f}, {-0.06f, 0.07f}, {0.17f, 0.25f}, {0.22f, 0.32f}, {0.23f, 0.40f}, {0.21f, 0.48f},
            {0.16f, 0.55f}, {0.09f, 0.59f}, {0, 0.60f}, {-0.10f, 0.58f}, {-0.18f, 0.53f}, {-0.22f, 0.46f}, {-0.24f, 0.37f},
        };
        polygon(l, SC_THOUGHT_SYMBOL, hook, sizeof hook / sizeof hook[0], ink);
        art_ellipse(l, P(-0.01f, -0.60f), P(0.18f, 0.18f), ink);
        break;
    }
    }
}

// MARK: ThoughtCloud

sc_thought_layout sc_thought_layout_make(float shift) {
    sc_thought_layout l;
    l.radii = P(SC_THOUGHT_RADII_X, SC_THOUGHT_RADII_Y);
    l.centre = P(0.12f + shift, SC_THOUGHT_LIFT);
    sc_v2f bottom = P(l.centre.x * 0.55f, l.centre.y - l.radii.y * 0.92f);
    l.trail[0] = sc_v3f_make(0, 0.025f, 0.025f);
    l.trail[1] = sc_v3f_make(bottom.x * 0.45f, bottom.y * 0.48f + 0.02f, 0.038f);
    return l;
}

static int ellipse(sc_v2f c, sc_v2f r, int segments, sc_v2f *out) {
    for (int n = 0; n < segments; n++) {
        float a = (float)n * 2 * FPI / (float)segments;
        out[n] = P(c.x + cosf(a) * r.x, c.y + sinf(a) * r.y);
    }
    return segments;
}

static int octagon(sc_v2f c, sc_v2f r, sc_v2f *out) {
    for (int n = 0; n < 8; n++) {
        float a = ((float)n + 0.5f) * FPI / 4;
        out[n] = P(c.x + cosf(a) * r.x, c.y + sinf(a) * r.y);
    }
    return 8;
}

/// Shapes' geometric glyphs, distinct by outline alone (ThoughtCloud.glyph).
static void stacked_glyph(shape_list *l, int symbol) {
    sc_paint ink = sc_paint_make(0.1, 0.12, 0.2);
    switch (symbol) {
    case SC_SYMBOL_HOT_DOG: {
        sc_paint bun = sc_paint_make(0.95, 0.68, 0.25), sausage = sc_paint_make(0.72, 0.18, 0.12);
        rect(l, -0.95f, -0.42f, 0.95f, 0.42f, ink);
        rect(l, -0.87f, -0.34f, 0.87f, 0.34f, bun);
        rect(l, -0.98f, -0.13f, 0.98f, 0.13f, ink);
        rect(l, -0.92f, -0.08f, 0.92f, 0.08f, sausage);
        break;
    }
    case SC_SYMBOL_BASEBALL: {
        sc_v2f points[8];
        ellipse(P(0, 0), P(0.74f, 0.74f), 8, points);
        polygon(l, SC_THOUGHT_SYMBOL, points, 8, ink);
        ellipse(P(0, 0), P(0.64f, 0.64f), 8, points);
        polygon(l, SC_THOUGHT_SYMBOL, points, 8, sc_paint_make(1, 1, 1));
        rect(l, -0.64f, -0.06f, 0.64f, 0.06f, sc_paint_make(0.82, 0.16, 0.14));
        break;
    }
    case SC_SYMBOL_MUSIC: {
        rect(l, -0.6f, -0.62f, -0.18f, -0.3f, ink);
        rect(l, 0.18f, -0.48f, 0.6f, -0.16f, ink);
        rect(l, -0.3f, -0.4f, -0.18f, 0.6f, ink);
        rect(l, 0.48f, -0.26f, 0.6f, 0.74f, ink);
        sc_v2f flag[4] = {P(-0.3f, 0.45f), P(0.6f, 0.6f), P(0.6f, 0.78f), P(-0.3f, 0.63f)};
        polygon(l, SC_THOUGHT_SYMBOL, flag, 4, ink);
        break;
    }
    case SC_SYMBOL_MUSTARD:
        mustard_bottle(l, ink, true);
        break;
    case SC_THOUGHT_QUESTION: {
        static const sc_v2f hook[] = {
            {-0.55f, 0.32f}, {-0.55f, 0.82f}, {0.55f, 0.82f}, {0.55f, 0.02f}, {0.16f, 0.02f}, {0.16f, -0.30f},
            {-0.16f, -0.30f}, {-0.16f, 0.28f}, {0.23f, 0.28f}, {0.23f, 0.54f}, {-0.23f, 0.54f}, {-0.23f, 0.32f},
        };
        polygon(l, SC_THOUGHT_SYMBOL, hook, sizeof hook / sizeof hook[0], ink);
        rect(l, -0.16f, -0.76f, 0.16f, -0.44f, ink);
        break;
    }
    }
}

int sc_thought_glyph(int symbol, int style, sc_thought_shape *out, int cap) {
    shape_list l = {out, 0, cap};
    if (style == SC_STYLE_STACKED) {
        stacked_glyph(&l, symbol);
    } else {
        rounded_glyph(&l, symbol);
    }
    return l.count;
}

int sc_thought_interior(const sc_thought_layout *l, int style, sc_v2f out[24]) {
    sc_v2f r = P(l->radii.x * 0.86f, l->radii.y * 0.86f);
    return style == SC_STYLE_STACKED ? octagon(l->centre, r, out) : ellipse(l->centre, r, 24, out);
}

int sc_thought_clip(const sc_v2f *subject, int count, const sc_v2f *region, int region_count, sc_v2f *out, int cap) {
    sc_v2f a_buf[SC_THOUGHT_POINTS * 2], b_buf[SC_THOUGHT_POINTS * 2];
    int n = count < SC_THOUGHT_POINTS * 2 ? count : SC_THOUGHT_POINTS * 2;
    memcpy(a_buf, subject, sizeof(sc_v2f) * (size_t)n);
    sc_v2f *points = a_buf, *next = b_buf;
    if (region_count >= 3) {
        for (int i = 0; i < region_count; i++) {
            if (n == 0) {
                return 0;
            }
            sc_v2f a = region[i], b = region[(i + 1) % region_count];
            int m = 0;
            sc_v2f previous = points[n - 1];
            for (int k = 0; k < n; k++) {
                sc_v2f current = points[k];
                float sp = (b.x - a.x) * (previous.y - a.y) - (b.y - a.y) * (previous.x - a.x);
                float sc = (b.x - a.x) * (current.y - a.y) - (b.y - a.y) * (current.x - a.x);
                if ((sc >= 0) != (sp >= 0) && m < SC_THOUGHT_POINTS * 2) {
                    float t = sp / (sp - sc);
                    next[m++] = P(previous.x + (current.x - previous.x) * t, previous.y + (current.y - previous.y) * t);
                }
                if (sc >= 0 && m < SC_THOUGHT_POINTS * 2) {
                    next[m++] = current;
                }
                previous = current;
            }
            sc_v2f *swap = points;
            points = next;
            next = swap;
            n = m;
        }
    }
    int kept = n < cap ? n : cap;
    memcpy(out, points, sizeof(sc_v2f) * (size_t)kept);
    return kept;
}

int sc_thought_shapes(sc_thought_key key, int style, const sc_thought_palette *palette, float shift, sc_thought_shape out[SC_THOUGHT_SHAPES]) {
    sc_thought_layout l = sc_thought_layout_make(shift);
    const float rim = 0.03f;
    // The puffs share the fill; their outlines lie beneath it, so the interior has no seam.
    sc_v2f fills[9][32];
    int sizes[9], count = 0;
    if (style == SC_STYLE_STACKED) {
        sizes[count] = octagon(l.centre, l.radii, fills[count]);
        count++;
        for (int t = 0; t < 2; t++) {
            sc_v2f c = P(l.trail[t].x, l.trail[t].y);
            float z = l.trail[t].z;
            fills[count][0] = P(c.x + 0, c.y + z);
            fills[count][1] = P(c.x + z, c.y + 0);
            fills[count][2] = P(c.x - 0, c.y - z);
            fills[count][3] = P(c.x - z, c.y - 0);
            sizes[count++] = 4;
        }
    } else {
        static const float puffs[6][3] = {{-0.32f, 0.12f, 0.16f}, {-0.1f, 0.22f, 0.17f}, {0.15f, 0.22f, 0.17f},
                                          {0.36f, 0.1f, 0.15f},   {-0.4f, -0.08f, 0.13f}, {0.4f, -0.1f, 0.13f}};
        sizes[count] = ellipse(l.centre, l.radii, 32, fills[count]);
        count++;
        for (int p = 0; p < 6; p++) {
            sizes[count] = ellipse(P(l.centre.x + puffs[p][0], l.centre.y + puffs[p][1]), P(puffs[p][2], puffs[p][2]), 20, fills[count]);
            count++;
        }
        for (int t = 0; t < 2; t++) {
            sizes[count] = ellipse(P(l.trail[t].x, l.trail[t].y), P(l.trail[t].z, l.trail[t].z), 16, fills[count]);
            count++;
        }
    }
    shape_list list = {out, 0, SC_THOUGHT_SHAPES};
    for (int f = 0; f < count; f++) {
        sc_v2f c = P(0, 0);
        for (int k = 0; k < sizes[f]; k++) {
            c = P(c.x + fills[f][k].x, c.y + fills[f][k].y);
        }
        c = P(c.x / (float)sizes[f], c.y / (float)sizes[f]);
        sc_v2f grown[32];
        for (int k = 0; k < sizes[f]; k++) {
            sc_v2f p = fills[f][k];
            sc_v2f d = P(p.x - c.x, p.y - c.y);
            float n = sqrtf(d.x * d.x + d.y * d.y);
            grown[k] = n > 1e-6f ? P(p.x + d.x / n * rim, p.y + d.y / n * rim) : p;
        }
        polygon(&list, SC_THOUGHT_BUBBLE, grown, sizes[f], palette->ink);
    }
    for (int f = 0; f < count; f++) {
        polygon(&list, SC_THOUGHT_BUBBLE, fills[f], sizes[f], palette->fill);
    }
    // The symbols are clipped to the convex interior: an ellipse for Field, an octagon for Shapes.
    sc_v2f region[24];
    int region_count = sc_thought_interior(&l, style, region);
    float progress = (float)key.step / 12;
    int slots = key.step == 0 ? 1 : 2;
    const int symbols[2] = {key.symbol, key.next};
    const float offsets[2] = {key.step == 0 ? 0.0f : -progress * SC_THOUGHT_REEL_TRAVEL, (1 - progress) * SC_THOUGHT_REEL_TRAVEL};
    for (int s = 0; s < slots; s++) {
        sc_thought_shape glyphs[32];
        int n = sc_thought_glyph(symbols[s], style, glyphs, 32);
        for (int g = 0; g < n; g++) {
            sc_v2f moved[SC_THOUGHT_POINTS];
            for (int k = 0; k < glyphs[g].count; k++) {
                sc_v2f p = glyphs[g].points[k];
                moved[k] = P(l.centre.x + p.x * SC_THOUGHT_SYMBOL_SCALE, l.centre.y + (p.y * SC_THOUGHT_SYMBOL_SCALE + offsets[s]));
            }
            sc_v2f clipped[SC_THOUGHT_POINTS];
            int kept = sc_thought_clip(moved, glyphs[g].count, region, region_count, clipped, SC_THOUGHT_POINTS);
            if (kept >= 3) {
                polygon(&list, glyphs[g].layer, clipped, kept, glyphs[g].paint);
            }
        }
    }
    return list.count;
}

void sc_thought_bounds(int style, float shift, sc_v2f *lower, sc_v2f *upper) {
    sc_thought_palette palette = {sc_paint_make(1, 1, 1), sc_paint_make(0, 0, 0)};
    sc_thought_shape shapes[SC_THOUGHT_SHAPES];
    int n = sc_thought_shapes(sc_thought_key_make(SC_SYMBOL_HOT_DOG, SC_SYMBOL_HOT_DOG, 0), style, &palette, shift, shapes);
    *lower = P(3.40282347e38f, 3.40282347e38f);
    *upper = P(-3.40282347e38f, -3.40282347e38f);
    for (int i = 0; i < n; i++) {
        if (shapes[i].layer != SC_THOUGHT_BUBBLE) {
            continue;
        }
        for (int k = 0; k < shapes[i].count; k++) {
            sc_v2f q = shapes[i].points[k];
            *lower = P(fmin_s(lower->x, q.x), fmin_s(lower->y, q.y));
            *upper = P(fmax_s(upper->x, q.x), fmax_s(upper->y, q.y));
        }
    }
}
