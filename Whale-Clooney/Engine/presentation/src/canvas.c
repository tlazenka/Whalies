// The board face's painter (stadium/canvas.h): paths become signed-area contributions per pixel row (the accumulation
// rasterizer of font-rs), whose running sum along a row is the winding-weighted coverage; its magnitude, clamped to 1,
// fills by the non-zero rule with exact antialiasing for edges that do not share a pixel.

#include "stadium/canvas.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

sc_canvas_paint sc_canvas_solid(sc_rgba c) {
    sc_canvas_paint p;
    memset(&p, 0, sizeof p);
    p.kind = SC_CANVAS_SOLID;
    p.stops = 1;
    p.colours[0] = c;
    return p;
}

sc_canvas_paint sc_canvas_radial(float cx, float cy, float radius, const sc_rgba *colours, int stops) {
    sc_canvas_paint p;
    memset(&p, 0, sizeof p);
    p.kind = SC_CANVAS_RADIAL;
    p.stops = stops < 1 ? 1 : stops > SC_CANVAS_STOPS ? SC_CANVAS_STOPS : stops;
    for (int i = 0; i < p.stops; i++) {
        p.colours[i] = colours[i];
    }
    p.cx = cx, p.cy = cy, p.radius = radius;
    return p;
}

bool sc_canvas_init(sc_canvas *c, int w, int h) {
    memset(c, 0, sizeof *c);
    if (w <= 0 || h <= 0) {
        return false;
    }
    c->pixels = calloc((size_t)w * (size_t)h * 4, sizeof(float));
    c->cover = calloc((size_t)(w + 2) * (size_t)h, sizeof(float));
    if (!c->pixels || !c->cover) {
        sc_canvas_free(c);
        return false;
    }
    c->w = w, c->h = h;
    return true;
}

void sc_canvas_free(sc_canvas *c) {
    free(c->pixels), free(c->cover), free(c->points), free(c->contours);
    memset(c, 0, sizeof *c);
}

void sc_canvas_clear(sc_canvas *c, sc_rgba colour) {
    float p[4] = {colour.r * colour.a, colour.g * colour.a, colour.b * colour.a, colour.a};
    size_t n = (size_t)c->w * (size_t)c->h;
    for (size_t i = 0; i < n; i++) {
        memcpy(&c->pixels[i * 4], p, sizeof p);
    }
}

// MARK: Coverage

/// The columns written by the fill under way.
typedef struct written {
    int lo, hi;
} written;

/// One row's piece of an edge: its signed area, `d` (the row height it spans, signed by direction), shared out among
/// the columns from x to xnext, both within [0, w].
static void span(sc_canvas *c, int row, float x, float xnext, float d, written *seen) {
    float *cells = c->cover + (size_t)row * (size_t)(c->w + 2);
    float x0 = x < xnext ? x : xnext, x1 = x < xnext ? xnext : x;
    float x0floor = floorf(x0), x1ceil = ceilf(x1);
    int x0i = (int)x0floor, x1i = (int)x1ceil;
    if (x1i <= x0i + 1) {
        float xmf = 0.5f * (x + xnext) - x0floor;
        cells[x0i] += d - d * xmf;
        cells[x0i + 1] += d * xmf;
        x1i = x0i + 1;
    } else {
        float s = 1 / (x1 - x0);
        float x0f = x0 - x0floor;
        float a0 = 0.5f * s * (1 - x0f) * (1 - x0f);
        float x1f = x1 - x1ceil + 1;
        float am = 0.5f * s * x1f * x1f;
        cells[x0i] += d * a0;
        if (x1i == x0i + 2) {
            cells[x0i + 1] += d * (1 - a0 - am);
        } else {
            float a1 = s * (1.5f - x0f);
            cells[x0i + 1] += d * (a1 - a0);
            for (int xi = x0i + 2; xi < x1i - 1; xi++) {
                cells[xi] += d * s;
            }
            float a2 = a1 + (float)(x1i - x0i - 3) * s;
            cells[x1i - 1] += d * (1 - a2 - am);
        }
        cells[x1i] += d * am;
    }
    seen->lo = x0i < seen->lo ? x0i : seen->lo;
    seen->hi = x1i > seen->hi ? x1i : seen->hi;
}

/// An edge whose x stays within [0, w], row by row; rows outside the canvas are left out.
static void line(sc_canvas *c, float x0, float y0, float x1, float y1, written *seen) {
    if (y0 == y1) {
        return;
    }
    float dir = 1;
    if (y0 > y1) {
        float t = x0;
        x0 = x1, x1 = t;
        t = y0;
        y0 = y1, y1 = t;
        dir = -1;
    }
    float h = (float)c->h;
    if (y1 <= 0 || y0 >= h) {
        return;
    }
    float dxdy = (x1 - x0) / (y1 - y0);
    float lo = x0 < x1 ? x0 : x1, hi = x0 < x1 ? x1 : x0;
    float top = y0 > 0 ? y0 : 0, bottom = y1 < h ? y1 : h;
    for (int row = (int)floorf(top); (float)row < bottom; row++) {
        float a = (float)row > top ? (float)row : top, b = (float)(row + 1) < bottom ? (float)(row + 1) : bottom;
        if (b <= a) {
            continue;
        }
        // Each end from the edge's own ends, so rounding never carries from row to row.
        float xa = a == y0 ? x0 : x0 + (a - y0) * dxdy, xb = b == y1 ? x1 : x0 + (b - y0) * dxdy;
        xa = xa < lo ? lo : xa > hi ? hi : xa;
        xb = xb < lo ? lo : xb > hi ? hi : xb;
        span(c, row, xa, xb, (b - a) * dir, seen);
    }
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/// An edge clipped to the canvas's columns: a piece left of it lies on its left side (the winding it adds to the row is
/// the same), a piece right of it changes nothing on the canvas.
static void edge(sc_canvas *c, sc_v2f p, sc_v2f q, written *seen) {
    float w = (float)c->w;
    if (p.y == q.y) {
        return;
    }
    bool in_p = p.x >= 0 && p.x <= w, in_q = q.x >= 0 && q.x <= w;
    if (in_p && in_q) {
        line(c, p.x, p.y, q.x, q.y, seen);
        return;
    }
    float t[4];
    int n = 0;
    t[n++] = 0;
    if ((p.x < 0) != (q.x < 0)) {
        t[n++] = (0 - p.x) / (q.x - p.x);
    }
    if ((p.x > w) != (q.x > w)) {
        t[n++] = (w - p.x) / (q.x - p.x);
    }
    if (n == 3 && t[2] < t[1]) {
        float s = t[1];
        t[1] = t[2], t[2] = s;
    }
    t[n++] = 1;
    for (int k = 0; k + 1 < n; k++) {
        float ta = t[k], tb = t[k + 1];
        float ya = ta == 0 ? p.y : ta == 1 ? q.y : p.y + (q.y - p.y) * ta;
        float yb = tb == 0 ? p.y : tb == 1 ? q.y : p.y + (q.y - p.y) * tb;
        float xm = p.x + (q.x - p.x) * ((ta + tb) / 2);
        if (xm < 0) {
            line(c, 0, ya, 0, yb, seen);
        } else if (xm <= w) {
            float xa = ta == 0 ? p.x : ta == 1 ? q.x : p.x + (q.x - p.x) * ta;
            float xb = tb == 0 ? p.x : tb == 1 ? q.x : p.x + (q.x - p.x) * tb;
            line(c, clampf(xa, 0, w), ya, clampf(xb, 0, w), yb, seen);
        }
    }
}

/// The paint's premultiplied colour at a point.
static void shade(const sc_canvas_paint *paint, float x, float y, float out[4]) {
    const sc_rgba *k = paint->colours;
    if (paint->kind != SC_CANVAS_RADIAL || paint->stops < 2) {
        out[0] = k[0].r * k[0].a, out[1] = k[0].g * k[0].a, out[2] = k[0].b * k[0].a, out[3] = k[0].a;
        return;
    }
    float dx = x - paint->cx, dy = y - paint->cy;
    float t = paint->radius > 0 ? sqrtf(dx * dx + dy * dy) / paint->radius : 1;
    t = clampf(t, 0, 1);
    float f = t * (float)(paint->stops - 1);
    int i = (int)f;
    if (i >= paint->stops - 1) {
        const sc_rgba *e = &k[paint->stops - 1];
        out[0] = e->r * e->a, out[1] = e->g * e->a, out[2] = e->b * e->a, out[3] = e->a;
        return;
    }
    float u = f - (float)i;
    const sc_rgba *a = &k[i], *b = &k[i + 1];
    out[0] = a->r * a->a * (1 - u) + b->r * b->a * u;
    out[1] = a->g * a->a * (1 - u) + b->g * b->a * u;
    out[2] = a->b * a->a * (1 - u) + b->b * b->a * u;
    out[3] = a->a * (1 - u) + b->a * u;
}

/// Turns the rows' areas into coverage up to column `right` (where a shape that runs off the right side, whose edges
/// there change nothing on the canvas, still covers), composites the paint over the pixels by it and leaves the cells
/// at zero.
static void composite(sc_canvas *c, int y0, int y1, const written *seen, int right, const sc_canvas_paint *paint) {
    if (seen->hi < seen->lo) {
        return;
    }
    int stride = c->w + 2, last = seen->hi > right ? seen->hi : right;
    last = last < c->w - 1 ? last : c->w - 1;
    float colour[4];
    shade(paint, 0, 0, colour);
    for (int y = y0; y < y1; y++) {
        float *cells = c->cover + (size_t)y * (size_t)stride;
        float acc = 0;
        for (int x = seen->lo; x <= last; x++) {
            acc += cells[x];
            float cover = fabsf(acc);
            cover = cover > 0.99999f ? 1 : cover;
            if (cover < 0.00001f) {
                continue;
            }
            if (paint->kind == SC_CANVAS_RADIAL) {
                shade(paint, (float)x + 0.5f, (float)y + 0.5f, colour);
            }
            float *p = &c->pixels[((size_t)y * (size_t)c->w + (size_t)x) * 4];
            float keep = 1 - colour[3] * cover;
            p[0] = colour[0] * cover + p[0] * keep;
            p[1] = colour[1] * cover + p[1] * keep;
            p[2] = colour[2] * cover + p[2] * keep;
            p[3] = colour[3] * cover + p[3] * keep;
        }
        memset(cells + seen->lo, 0, sizeof(float) * (size_t)(seen->hi - seen->lo + 1));
    }
}

void sc_canvas_fill(sc_canvas *c, const sc_v2f *points, const int *counts, int contours, const sc_canvas_paint *paint) {
    float minx = INFINITY, maxx = -INFINITY, miny = INFINITY, maxy = -INFINITY;
    int start = 0;
    for (int k = 0; k < contours; start += counts[k], k++) {
        bool finite = true;
        for (int i = 0; i < counts[k] && finite; i++) {
            finite = isfinite(points[start + i].x) && isfinite(points[start + i].y);
        }
        for (int i = 0; finite && i < counts[k]; i++) {
            sc_v2f q = points[start + i];
            minx = q.x < minx ? q.x : minx, maxx = q.x > maxx ? q.x : maxx;
            miny = q.y < miny ? q.y : miny, maxy = q.y > maxy ? q.y : maxy;
        }
    }
    if (!(minx <= maxx) || maxx <= 0 || minx >= (float)c->w || maxy <= 0 || miny >= (float)c->h) {
        return;
    }
    written seen = {c->w + 2, -1};
    start = 0;
    for (int k = 0; k < contours; start += counts[k], k++) {
        int n = counts[k];
        bool finite = n >= 3;
        for (int i = 0; i < n && finite; i++) {
            finite = isfinite(points[start + i].x) && isfinite(points[start + i].y);
        }
        for (int i = 0; finite && i < n; i++) {
            edge(c, points[start + i], points[start + (i + 1) % n], &seen);
        }
    }
    int y0 = (int)floorf(miny > 0 ? miny : 0), y1 = (int)ceilf(maxy < (float)c->h ? maxy : (float)c->h);
    composite(c, y0, y1, &seen, maxx < (float)c->w ? (int)ceilf(maxx) : c->w - 1, paint);
}

// MARK: Strokes

static bool grow(sc_canvas *c, int points, int contours) {
    if (c->point_count + points > c->point_capacity) {
        int capacity = c->point_capacity ? c->point_capacity : 256;
        while (capacity < c->point_count + points) {
            capacity *= 2;
        }
        sc_v2f *more = realloc(c->points, sizeof(sc_v2f) * (size_t)capacity);
        if (!more) {
            return false;
        }
        c->points = more, c->point_capacity = capacity;
    }
    if (c->contour_count + contours > c->contour_capacity) {
        int capacity = c->contour_capacity ? c->contour_capacity : 64;
        while (capacity < c->contour_count + contours) {
            capacity *= 2;
        }
        int *more = realloc(c->contours, sizeof(int) * (size_t)capacity);
        if (!more) {
            return false;
        }
        c->contours = more, c->contour_capacity = capacity;
    }
    return true;
}

/// Adds a piece of the outline turned the same way as every other, so overlapping pieces add rather than cancel.
static void piece(sc_canvas *c, const sc_v2f *q, int n) {
    float area = 0;
    for (int i = 0; i < n; i++) {
        sc_v2f a = q[i], b = q[(i + 1) % n];
        area += a.x * b.y - b.x * a.y;
    }
    if (!(area != 0) || !grow(c, n, 1)) {
        return;
    }
    for (int i = 0; i < n; i++) {
        c->points[c->point_count + i] = area > 0 ? q[i] : q[n - 1 - i];
    }
    c->point_count += n;
    c->contours[c->contour_count++] = n;
}

static void disc(sc_canvas *c, sc_v2f at, float r) {
    sc_v2f ring[256];
    int n = sc_canvas_ellipse(at.x - r, at.y - r, 2 * r, 2 * r, ring, 256);
    piece(c, ring, n);
}

static sc_v2f along(sc_v2f a, sc_v2f b) {
    float dx = b.x - a.x, dy = b.y - a.y, l = sqrtf(dx * dx + dy * dy);
    sc_v2f d = {dx / l, dy / l};
    return d;
}

static sc_v2f plus(sc_v2f p, sc_v2f d, float k) {
    sc_v2f q = {p.x + d.x * k, p.y + d.y * k};
    return q;
}

void sc_canvas_stroke(sc_canvas *c, const sc_v2f *points, int count, bool closed, float width, bool round, const sc_canvas_paint *paint) {
    if (count < 2 || !(width > 0)) {
        return;
    }
    sc_v2f *q = malloc(sizeof(sc_v2f) * (size_t)count);
    if (!q) {
        return;
    }
    int n = 0;
    for (int i = 0; i < count; i++) {
        if (!isfinite(points[i].x) || !isfinite(points[i].y)) {
            free(q);
            return;
        }
        if (n == 0 || points[i].x != q[n - 1].x || points[i].y != q[n - 1].y) {
            q[n++] = points[i];
        }
    }
    while (closed && n > 1 && q[n - 1].x == q[0].x && q[n - 1].y == q[0].y) {
        n--;
    }
    c->point_count = c->contour_count = 0;
    float hw = width / 2;
    int segments = closed ? (n > 1 ? n : 0) : n - 1;
    for (int i = 0; i < segments; i++) {
        sc_v2f a = q[i], b = q[(i + 1) % n], d = along(a, b), normal = {-d.y, d.x};
        sc_v2f quad[4] = {plus(a, normal, hw), plus(b, normal, hw), plus(b, normal, -hw), plus(a, normal, -hw)};
        piece(c, quad, 4);
    }
    for (int i = closed ? 0 : 1; i < (closed ? n : n - 1) && n > 1; i++) {
        sc_v2f p = q[i];
        if (round) {
            disc(c, p, hw);
            continue;
        }
        sc_v2f d0 = along(q[(i + n - 1) % n], p), d1 = along(p, q[(i + 1) % n]);
        float turn = d0.x * d1.y - d0.y * d1.x;
        if (turn == 0 && d0.x * d1.x + d0.y * d1.y > 0) {
            continue;
        }
        // The join fills the outer side of the turn.
        float side = turn > 0 ? -1.0f : 1.0f;
        sc_v2f o0 = {-d0.y * side, d0.x * side}, o1 = {-d1.y * side, d1.x * side};
        float cosine = o0.x * o1.x + o0.y * o1.y;
        if (1 + cosine >= 0.02f) {
            // The miter's tip, hw / cos(α/2) out along the bisector; its length over the width is under the limit of 10.
            float k = hw / (1 + cosine);
            sc_v2f tip = {p.x + (o0.x + o1.x) * k, p.y + (o0.y + o1.y) * k};
            sc_v2f join[4] = {p, plus(p, o0, hw), tip, plus(p, o1, hw)};
            piece(c, join, 4);
        } else {
            sc_v2f bevel[3] = {p, plus(p, o0, hw), plus(p, o1, hw)};
            piece(c, bevel, 3);
        }
    }
    if (round && !closed) {
        disc(c, q[0], hw);
        disc(c, q[n - 1], hw);
    }
    free(q);
    sc_canvas_fill(c, c->points, c->contours, c->contour_count, paint);
}

int sc_canvas_ellipse(float x, float y, float w, float h, sc_v2f *out, int cap) {
    float rx = w / 2, ry = h / 2, cx = x + rx, cy = y + ry;
    float r = rx > ry ? rx : ry;
    int n = (int)ceilf(3.14159265f * r);
    int most = cap < 256 ? cap : 256;
    n = n < 16 ? 16 : n;
    n = n > most ? most : n;
    n = n < 4 ? (cap < 4 ? cap : 4) : n;
    for (int i = 0; i < n; i++) {
        float a = (float)i * 2 * 3.14159265f / (float)n;
        out[i].x = cx + rx * cosf(a);
        out[i].y = cy + ry * sinf(a);
    }
    return n;
}

void sc_canvas_bytes(const sc_canvas *c, bool premultiplied, unsigned char *out) {
    size_t n = (size_t)c->w * (size_t)c->h;
    for (size_t i = 0; i < n; i++) {
        const float *p = &c->pixels[i * 4];
        float a = clampf(p[3], 0, 1);
        for (int k = 0; k < 3; k++) {
            float v = premultiplied ? p[k] : (a > 0 ? p[k] / a : 0);
            out[i * 4 + (size_t)k] = (unsigned char)(clampf(v, 0, 1) * 255 + 0.5f);
        }
        out[i * 4 + 3] = (unsigned char)(a * 255 + 0.5f);
    }
}

// MARK: Layers, shadows and images

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static sc_canvas_block clamp_block(const sc_canvas *c, sc_canvas_block b) {
    sc_canvas_block k = {clampi(b.x0, 0, c->w), clampi(b.y0, 0, c->h), clampi(b.x1, 0, c->w), clampi(b.y1, 0, c->h)};
    return k;
}

sc_canvas_block sc_canvas_block_round(const sc_canvas *c, const sc_v2f *points, int count, float margin) {
    float minx = INFINITY, maxx = -INFINITY, miny = INFINITY, maxy = -INFINITY;
    for (int i = 0; i < count; i++) {
        if (!isfinite(points[i].x) || !isfinite(points[i].y)) {
            continue;
        }
        minx = points[i].x < minx ? points[i].x : minx, maxx = points[i].x > maxx ? points[i].x : maxx;
        miny = points[i].y < miny ? points[i].y : miny, maxy = points[i].y > maxy ? points[i].y : maxy;
    }
    if (!(minx <= maxx && miny <= maxy)) {
        sc_canvas_block none = {0, 0, 0, 0};
        return none;
    }
    float lo_x = clampf(floorf(minx - margin), -1, (float)c->w + 1), hi_x = clampf(ceilf(maxx + margin), -1, (float)c->w + 1);
    float lo_y = clampf(floorf(miny - margin), -1, (float)c->h + 1), hi_y = clampf(ceilf(maxy + margin), -1, (float)c->h + 1);
    sc_canvas_block b = {(int)lo_x, (int)lo_y, (int)hi_x, (int)hi_y};
    return clamp_block(c, b);
}

sc_canvas_block sc_canvas_block_union(sc_canvas_block a, sc_canvas_block b) {
    if (a.x1 <= a.x0 || a.y1 <= a.y0) {
        return b;
    }
    if (b.x1 <= b.x0 || b.y1 <= b.y0) {
        return a;
    }
    sc_canvas_block u = {a.x0 < b.x0 ? a.x0 : b.x0, a.y0 < b.y0 ? a.y0 : b.y0, a.x1 > b.x1 ? a.x1 : b.x1, a.y1 > b.y1 ? a.y1 : b.y1};
    return u;
}

void sc_canvas_clear_block(sc_canvas *c, sc_canvas_block b) {
    b = clamp_block(c, b);
    for (int y = b.y0; y < b.y1; y++) {
        if (b.x1 > b.x0) {
            memset(&c->pixels[((size_t)y * (size_t)c->w + (size_t)b.x0) * 4], 0, sizeof(float) * 4 * (size_t)(b.x1 - b.x0));
        }
    }
}

void sc_canvas_block_bytes(const sc_canvas *c, sc_canvas_block b, bool premultiplied, unsigned char *out) {
    b = clamp_block(c, b);
    size_t k = 0;
    for (int y = b.y0; y < b.y1; y++) {
        for (int x = b.x0; x < b.x1; x++, k++) {
            const float *p = &c->pixels[((size_t)y * (size_t)c->w + (size_t)x) * 4];
            float a = clampf(p[3], 0, 1);
            for (int i = 0; i < 3; i++) {
                float v = premultiplied ? p[i] : (a > 0 ? p[i] / a : 0);
                out[k * 4 + (size_t)i] = (unsigned char)(clampf(v, 0, 1) * 255 + 0.5f);
            }
            out[k * 4 + 3] = (unsigned char)(a * 255 + 0.5f);
        }
    }
}

void sc_canvas_composite(sc_canvas *c, const sc_canvas *layer, float opacity, sc_canvas_block b) {
    if (layer->w != c->w || layer->h != c->h) {
        return;
    }
    b = clamp_block(c, b);
    for (int y = b.y0; y < b.y1; y++) {
        for (int x = b.x0; x < b.x1; x++) {
            size_t i = ((size_t)y * (size_t)c->w + (size_t)x) * 4;
            const float *s = &layer->pixels[i];
            float a = s[3] * opacity;
            if (!(a > 0)) {
                continue;
            }
            float *p = &c->pixels[i], keep = 1 - a;
            p[0] = s[0] * opacity + p[0] * keep;
            p[1] = s[1] * opacity + p[1] * keep;
            p[2] = s[2] * opacity + p[2] * keep;
            p[3] = a + p[3] * keep;
        }
    }
}

/// One box over a line of `n` RGBA pixels `stride` floats apart: each the mean of the pixels from lo to hi about it,
/// transparent beyond the line, by a running sum.
static void box_line(float *line, float *scratch, int n, int stride, int lo, int hi) {
    float sum[4] = {0, 0, 0, 0}, size = (float)(hi - lo + 1);
    for (int j = lo; j <= hi; j++) {
        if (j >= 0 && j < n) {
            for (int k = 0; k < 4; k++) {
                sum[k] += line[(size_t)j * (size_t)stride + (size_t)k];
            }
        }
    }
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < 4; k++) {
            scratch[(size_t)i * 4 + (size_t)k] = sum[k] / size;
        }
        int enter = i + 1 + hi, leave = i + lo;
        for (int k = 0; k < 4; k++) {
            float in = enter >= 0 && enter < n ? line[(size_t)enter * (size_t)stride + (size_t)k] : 0;
            float out = leave >= 0 && leave < n ? line[(size_t)leave * (size_t)stride + (size_t)k] : 0;
            sum[k] = sum[k] + in - out;
        }
    }
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < 4; k++) {
            line[(size_t)i * (size_t)stride + (size_t)k] = scratch[(size_t)i * 4 + (size_t)k];
        }
    }
}

/// feGaussianBlur's three boxes along a line.
static void blur_line(float *line, float *scratch, int n, int stride, int d) {
    if (d % 2 == 1) {
        for (int pass = 0; pass < 3; pass++) {
            box_line(line, scratch, n, stride, -(d - 1) / 2, (d - 1) / 2);
        }
    } else {
        box_line(line, scratch, n, stride, -d / 2, d / 2 - 1);
        box_line(line, scratch, n, stride, -d / 2 + 1, d / 2);
        box_line(line, scratch, n, stride, -d / 2, d / 2);
    }
}

void sc_canvas_blur(sc_canvas *c, float sigma, sc_canvas_block b) {
    b = clamp_block(c, b);
    int w = b.x1 - b.x0, h = b.y1 - b.y0;
    int d = (int)floorf(sigma * 3 * sqrtf(2 * 3.14159265f) / 4 + 0.5f);
    if (w <= 0 || h <= 0 || d < 2) {
        return;
    }
    float *scratch = malloc(sizeof(float) * 4 * (size_t)(w > h ? w : h));
    if (!scratch) {
        return;
    }
    for (int y = b.y0; y < b.y1; y++) {
        blur_line(&c->pixels[((size_t)y * (size_t)c->w + (size_t)b.x0) * 4], scratch, w, 4, d);
    }
    for (int x = b.x0; x < b.x1; x++) {
        blur_line(&c->pixels[((size_t)b.y0 * (size_t)c->w + (size_t)x) * 4], scratch, h, 4 * c->w, d);
    }
    free(scratch);
}

/// The source columns (or rows) under each destination one, and how much of each lies in it: `first[i]` and `count[i]`
/// into `weights`, from the rectangle's start `x` and length `w` over `size` source pixels.
static float *area_weights(float x, float w, int size, int lo, int hi, int *first, int *count, int *stride) {
    float scale = (float)size / w;
    int most = (int)ceilf(scale) + 2;
    float *weights = calloc((size_t)(hi - lo) * (size_t)most, sizeof(float));
    if (!weights) {
        return NULL;
    }
    for (int i = lo; i < hi; i++) {
        // The pixel's part of the rectangle, in the image's pixels.
        float a = clampf((float)i, x, x + w), b = clampf((float)(i + 1), x, x + w);
        float u0 = (a - x) * scale, u1 = (b - x) * scale;
        int j0 = (int)floorf(u0), n = 0;
        first[i - lo] = j0;
        float *row = &weights[(size_t)(i - lo) * (size_t)most], sum = 0;
        for (int j = j0; j < size && (float)j < u1 && n < most; j++, n++) {
            float lo_u = u0 > (float)j ? u0 : (float)j, hi_u = u1 < (float)(j + 1) ? u1 : (float)(j + 1);
            row[n] = hi_u > lo_u ? hi_u - lo_u : 0;
            sum += row[n];
        }
        // Shared out in proportion, so that they add up to the part of the pixel the rectangle covers.
        for (int k = 0; k < n; k++) {
            row[k] = sum > 0 ? row[k] / sum * (b - a) : 0;
        }
        count[i - lo] = n;
    }
    *stride = most;
    return weights;
}

void sc_canvas_image(sc_canvas *c, const unsigned char *rgba, int iw, int ih, float x, float y, float w, float h) {
    if (!rgba || iw <= 0 || ih <= 0 || !(w > 0) || !(h > 0)) {
        return;
    }
    int x0 = clampi((int)floorf(x), 0, c->w), x1 = clampi((int)ceilf(x + w), 0, c->w);
    int y0 = clampi((int)floorf(y), 0, c->h), y1 = clampi((int)ceilf(y + h), 0, c->h);
    int cols = x1 - x0, rows = y1 - y0;
    if (cols <= 0 || rows <= 0) {
        return;
    }
    int *first_x = calloc((size_t)cols, sizeof(int)), *count_x = calloc((size_t)cols, sizeof(int));
    int *first_y = calloc((size_t)rows, sizeof(int)), *count_y = calloc((size_t)rows, sizeof(int));
    int sx = 0, sy = 0;
    float *wx = NULL, *wy = NULL, *across = NULL;
    if (first_x && count_x && first_y && count_y) {
        wx = area_weights(x, w, iw, x0, x1, first_x, count_x, &sx);
        wy = area_weights(y, h, ih, y0, y1, first_y, count_y, &sy);
    }
    // Each image row resampled across, premultiplied, for the rows any pixel needs.
    int r0 = 0, r1 = 0;
    if (wx && wy) {
        r0 = clampi(first_y[0], 0, ih), r1 = clampi(first_y[rows - 1] + count_y[rows - 1], r0, ih);
        across = r1 > r0 ? calloc((size_t)(r1 - r0) * (size_t)cols * 4, sizeof(float)) : NULL;
    }
    if (across) {
        for (int r = r0; r < r1; r++) {
            const unsigned char *row = rgba + (size_t)r * (size_t)iw * 4;
            for (int i = 0; i < cols; i++) {
                float sum[4] = {0, 0, 0, 0};
                for (int n = 0; n < count_x[i]; n++) {
                    int j = first_x[i] + n;
                    if (j < 0 || j >= iw) {
                        continue;
                    }
                    float k = wx[(size_t)i * (size_t)sx + (size_t)n], a = (float)row[j * 4 + 3] / 255;
                    sum[0] += k * ((float)row[j * 4] / 255) * a;
                    sum[1] += k * ((float)row[j * 4 + 1] / 255) * a;
                    sum[2] += k * ((float)row[j * 4 + 2] / 255) * a;
                    sum[3] += k * a;
                }
                memcpy(&across[((size_t)(r - r0) * (size_t)cols + (size_t)i) * 4], sum, sizeof sum);
            }
        }
        for (int yy = 0; yy < rows; yy++) {
            for (int i = 0; i < cols; i++) {
                float src[4] = {0, 0, 0, 0};
                for (int n = 0; n < count_y[yy]; n++) {
                    int r = first_y[yy] + n;
                    if (r < r0 || r >= r1) {
                        continue;
                    }
                    float k = wy[(size_t)yy * (size_t)sy + (size_t)n];
                    const float *q = &across[((size_t)(r - r0) * (size_t)cols + (size_t)i) * 4];
                    src[0] += k * q[0], src[1] += k * q[1], src[2] += k * q[2], src[3] += k * q[3];
                }
                if (!(src[3] > 0)) {
                    continue;
                }
                float *p = &c->pixels[((size_t)(y0 + yy) * (size_t)c->w + (size_t)(x0 + i)) * 4], keep = 1 - src[3];
                p[0] = src[0] + p[0] * keep;
                p[1] = src[1] + p[1] * keep;
                p[2] = src[2] + p[2] * keep;
                p[3] = src[3] + p[3] * keep;
            }
        }
    }
    free(across), free(wx), free(wy), free(first_x), free(count_x), free(first_y), free(count_y);
}

int sc_canvas_rounded_rect(float x, float y, float w, float h, float radius, sc_v2f *out, int cap) {
    float r = radius < w / 2 ? radius : w / 2;
    r = r < h / 2 ? r : h / 2;
    r = r > 0 ? r : 0;
    int most = cap < 1024 ? cap : 1024;
    int per = (int)ceilf(3.14159265f * r / 4);
    per = per < 4 ? 4 : per;
    per = 4 * (per + 1) > most ? most / 4 - 1 : per;
    if (per < 1) {
        return 0;
    }
    // Corners clockwise on the screen (y down) from the top right, each from its start angle a quarter turn on.
    const float cx[4] = {x + w - r, x + w - r, x + r, x + r}, cy[4] = {y + r, y + h - r, y + h - r, y + r};
    int n = 0;
    for (int corner = 0; corner < 4; corner++) {
        float start = -3.14159265f / 2 + (float)corner * 3.14159265f / 2;
        for (int i = 0; i <= per; i++) {
            float a = start + (float)i * (3.14159265f / 2) / (float)per;
            out[n].x = cx[corner] + r * cosf(a);
            out[n].y = cy[corner] + r * sinf(a);
            n++;
        }
    }
    return n;
}
