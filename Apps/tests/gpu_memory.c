/*
 * A GPU for the tests, which draws into memory (../UIKit/gpu.h). It is slow, and it is as strict as Metal's validation: what isn't allowed there
 * ends the test here.
 *
 * Its rules are those of the shader in gpu_metal.m. A pixel belongs to a triangle if its middle does, and what is on an edge belongs to the
 * triangle to the right of it or below it, where the first row is the uppermost.
 */
#include "../UIKit/gpu.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gpu_memory.h"

struct gpu_texture {
    int width, height, sizes;
    bool depth;
    uint8_t *pixels[16];                           /* the picture, and the smaller ones */
    float *far;
};

struct gpu_buffer { uint8_t *bytes; size_t size; struct gpu_buffer *next; };

static struct {
    gpu_texture screen, screen_depth;
    gpu_buffer *memory;                            /* of this round */
    unsigned long round;
    gpu_target target;
    bool drawing;
    size_t written;
    gpu_counts counts;
} gpu;

static void must(bool good, const char *what)
{
    if (good) return;
    fprintf(stderr, "The GPU would refuse this: %s\n", what);
    abort();
}

const char *gpu_name(void) { return "memory"; }
gpu_counts gpu_counted(void) { return gpu.counts; }

/* ---- memory ---- */

void *gpu_memory(size_t size, gpu_place *place)
{
    gpu_buffer *b = calloc(1, sizeof *b);
    must(size > 0, "no memory is asked for");
    b->bytes = malloc(size);
    memset(b->bytes, 0xCD, size);                  /* What somebody forgets to write shows. */
    b->size = size;
    b->next = gpu.memory;
    gpu.memory = b;
    gpu.counts.memory += size;
    *place = (gpu_place){ b, 0 };
    return b->bytes;
}

unsigned long gpu_round(void) { return gpu.round; }

static void next_round(void)
{
    while (gpu.memory) {
        gpu_buffer *b = gpu.memory;
        gpu.memory = b->next;
        free(b->bytes);
        free(b);
    }
    gpu.round++;
}

gpu_buffer *gpu_buffer_new(const void *bytes, size_t size)
{
    gpu_buffer *b = calloc(1, sizeof *b);
    b->bytes = malloc(size ? size : 1);
    memcpy(b->bytes, bytes, size);
    b->size = size;
    gpu.counts.buffers++;
    return b;
}

void gpu_buffer_delete(gpu_buffer *b)
{
    if (!b) return;
    gpu.counts.buffers--;
    free(b->bytes);
    free(b);
}

/* So many bytes from there on, which have to be there */
static const void *at(gpu_place place, size_t from, size_t size)
{
    must(place.offset % 4 == 0, "something doesn't begin at a multiple of 4 bytes");
    must(place.offset + from + size <= place.buffer->size, "it is read beyond the end of a buffer");
    return place.buffer->bytes + place.offset + from;
}

/* ---- textures ---- */

static void make(gpu_texture *t, int width, int height, bool depth)
{
    const size_t n = (size_t)width * (size_t)height;
    *t = (gpu_texture){ .width = width, .height = height, .sizes = 1, .depth = depth };
    if (depth) t->far = calloc(n, sizeof(float));
    else memset(t->pixels[0] = malloc(n * 4), 0x5A, n * 4);        /* It is anything at first. */
}

static void unmake(gpu_texture *t)
{
    for (int i = 0; i < t->sizes; i++) free(t->pixels[i]);
    free(t->far);
    *t = (gpu_texture){ 0 };
}

gpu_texture *gpu_texture_new(int width, int height, bool depth)
{
    gpu_texture *t = malloc(sizeof *t);
    must(width > 0 && height > 0 && width <= 8192 && height <= 8192, "a texture of this size");
    make(t, width, height, depth);
    gpu.counts.textures++;
    return t;
}

void gpu_texture_delete(gpu_texture *t)
{
    if (!t) return;
    if (gpu.target.colour == t || gpu.target.depth == t) gpu.drawing = false;
    gpu.counts.textures--;
    unmake(t);
    free(t);
}

void gpu_texture_write(gpu_texture *t, int x, int y, int width, int height, gpu_place pixels)
{
    const uint8_t *from = at(pixels, 0, (size_t)width * (size_t)height * 4);
    must(!t->depth && t->sizes == 1 && x >= 0 && y >= 0 && width > 0 && height > 0 && x + width <= t->width && y + height <= t->height, "it is written beyond a texture");
    for (int i = 0; i < height; i++)
        memcpy(t->pixels[0] + ((size_t)(y + i) * (size_t)t->width + (size_t)x) * 4, from + (size_t)i * (size_t)width * 4, (size_t)width * 4);
    gpu.written += (size_t)width * (size_t)height * 4;
    if (gpu.written > (size_t)1 << 20) {           /* much earlier than Metal's side does it, so that whoever forgets to ask is found */
        next_round();
        gpu.written = 0;
    }
}

gpu_texture *gpu_texture_smaller(gpu_texture *t)
{
    int width = t->width, height = t->height;
    must(!t->depth && t->sizes == 1, "smaller sizes of that");
    for (; width > 1 || height > 1; t->sizes++) {
        const int w = width > 1 ? width / 2 : 1, h = height > 1 ? height / 2 : 1;
        const uint8_t *from = t->pixels[t->sizes - 1];
        uint8_t *to = t->pixels[t->sizes] = malloc((size_t)w * (size_t)h * 4);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                for (int c = 0; c < 4; c++) {
                    const int x1 = x * 2 + 1 < width ? x * 2 + 1 : width - 1, y1 = y * 2 + 1 < height ? y * 2 + 1 : height - 1;
                    const int x0 = x * 2 < width ? x * 2 : width - 1, y0 = y * 2 < height ? y * 2 : height - 1;
                    to[(y * w + x) * 4 + c] = (uint8_t)((from[(y0 * width + x0) * 4 + c] + from[(y0 * width + x1) * 4 + c]
                                                         + from[(y1 * width + x0) * 4 + c] + from[(y1 * width + x1) * 4 + c] + 2) / 4);
                }
        width = w;
        height = h;
    }
    return t;
}

/* ---- where it is drawn ---- */

static gpu_texture *colour_target(void) { return gpu.target.colour ? gpu.target.colour : &gpu.screen; }
static gpu_texture *depth_target(void) { return gpu.target.colour ? gpu.target.depth : &gpu.screen_depth; }
static uint8_t byte(float v) { return (uint8_t)(v <= 0 || v != v ? 0 : v >= 1 ? 255 : v * 255 + 0.5f); }

void gpu_begin(const gpu_target *target)
{
    gpu_texture *c, *d;
    gpu.target = *target;
    gpu.drawing = true;
    gpu.counts.passes++;
    c = colour_target();
    d = depth_target();
    must(c->pixels[0] && !c->depth && (!d || (d->depth && d->width == c->width && d->height == c->height)), "it is drawn to something that isn't there, or doesn't fit");
    if (target->clears_colour)
        for (int i = 0; i < c->width * c->height; i++)
            memcpy(c->pixels[0] + i * 4, (uint8_t[]){ byte(target->red), byte(target->green), byte(target->blue), byte(target->alpha) }, 4);
    if (target->clears_depth && d)
        for (int i = 0; i < d->width * d->height; i++) d->far[i] = target->far;
}

bool gpu_screen(int width, int height, int samples)
{
    (void)samples;
    unmake(&gpu.screen);
    unmake(&gpu.screen_depth);
    make(&gpu.screen, width, height, false);
    make(&gpu.screen_depth, width, height, true);
    return true;
}

void gpu_show(void)
{
    gpu.counts.shown++;
    gpu.drawing = false;
    next_round();
}

void gpu_read(gpu_texture *t, int x, int y, int width, int height, uint8_t *pixels)
{
    if (!t) t = &gpu.screen;
    must(x >= 0 && y >= 0 && x + width <= t->width && y + height <= t->height, "it is read beyond a texture");
    for (int i = 0; i < height; i++) memcpy(pixels + (size_t)i * (size_t)width * 4, t->pixels[0] + ((size_t)(y + i) * (size_t)t->width + (size_t)x) * 4, (size_t)width * 4);
    next_round();
}

/* ---- pixels ---- */

typedef struct { float x, y, z, w, u, v, colour[4]; } corner;

static int beyond(int i, int n, gpu_edge edge)
{
    if (edge == GPU_STAYS) return i < 0 ? 0 : i >= n ? n - 1 : i;
    if (edge == GPU_REPEATS) return ((i % n) + n) % n;
    i = ((i % (2 * n)) + 2 * n) % (2 * n);
    return i < n ? i : 2 * n - 1 - i;
}

static void sample_size(const gpu_draw *d, int size, float u, float v, bool smooth, float out[4])
{
    const gpu_texture *t = d->texture;
    const int w = t->width >> size > 1 ? t->width >> size : 1, h = t->height >> size > 1 ? t->height >> size : 1;
    const uint8_t *from = t->pixels[size];
    const float x = u * (float)w - (smooth ? 0.5f : 0), y = v * (float)h - (smooth ? 0.5f : 0), fx = x - floorf(x), fy = y - floorf(y);
    const int x0 = (int)floorf(x), y0 = (int)floorf(y);
    for (int c = 0; c < 4; c++) out[c] = 0;
    for (int i = 0; i < (smooth ? 4 : 1); i++) {
        const int px = beyond(x0 + (i & 1), w, d->edge_x), py = beyond(y0 + (i >> 1), h, d->edge_y);
        const float part = smooth ? (i & 1 ? fx : 1 - fx) * (i >> 1 ? fy : 1 - fy) : 1;
        for (int c = 0; c < 4; c++) out[c] += part * (float)from[(py * w + px) * 4 + c] / 255;
    }
}

/* `size` is the logarithm of how many pixels of the texture are under one that is drawn. */
static void sample(const gpu_draw *d, float u, float v, float size, float out[4])
{
    const bool smaller = size > 0;
    if (!d->sizes || !smaller) sample_size(d, 0, u, v, smaller ? d->smooth_smaller : d->smooth, out);
    else if (!d->smooth_between) {
        const int n = (int)floorf(size + 0.5f);
        sample_size(d, n < d->texture->sizes ? n : d->texture->sizes - 1, u, v, d->smooth_smaller, out);
    } else {
        const float most = (float)(d->texture->sizes - 1), at_size = size < most ? size : most, part = at_size - floorf(at_size);
        float next[4];
        sample_size(d, (int)floorf(at_size), u, v, d->smooth_smaller, out);
        if (part > 0) {
            sample_size(d, (int)floorf(at_size) + 1, u, v, d->smooth_smaller, next);
            for (int c = 0; c < 4; c++) out[c] += (next[c] - out[c]) * part;
        }
    }
}

static float factor(gpu_factor f, const float s[4], const float t[4], int c)
{
    switch (f) {
    case GPU_ZERO: return 0;
    case GPU_ONE: return 1;
    case GPU_SOURCE_COLOUR: return s[c];
    case GPU_ONE_MINUS_SOURCE_COLOUR: return 1 - s[c];
    case GPU_SOURCE_ALPHA: return s[3];
    case GPU_ONE_MINUS_SOURCE_ALPHA: return 1 - s[3];
    case GPU_DESTINATION_ALPHA: return t[3];
    case GPU_ONE_MINUS_DESTINATION_ALPHA: return 1 - t[3];
    case GPU_DESTINATION_COLOUR: return t[c];
    case GPU_ONE_MINUS_DESTINATION_COLOUR: return 1 - t[c];
    default: return c == 3 ? 1 : s[3] < 1 - t[3] ? s[3] : 1 - t[3];
    }
}

static bool passes(gpu_test test, float z, float there)
{
    switch (test) {
    case GPU_NEVER: return false;
    case GPU_LESS: return z < there;
    case GPU_EQUAL: return z == there;
    case GPU_LEQUAL: return z <= there;
    case GPU_GREATER: return z > there;
    case GPU_NOTEQUAL: return z != there;
    case GPU_GEQUAL: return z >= there;
    default: return true;
    }
}

static void pixel(const gpu_draw *d, int x, int y, float z, float u, float v, float size, const float colour[4])
{
    gpu_texture *c = colour_target(), *far = depth_target();
    uint8_t *to;
    float s[4], t[4];
    if (x < d->scissor[0] || y < d->scissor[1] || x >= d->scissor[0] + d->scissor[2] || y >= d->scissor[1] + d->scissor[3]) return;
    if (x < d->viewport[0] || y < d->viewport[1] || x >= d->viewport[0] + d->viewport[2] || y >= d->viewport[1] + d->viewport[3]) return;
    if (far) {
        float *there = &far->far[y * far->width + x];
        if (!passes(d->depth, z, *there)) return;
        if (d->writes_depth) *there = z;
    }
    if (!d->writes_colour) return;
    sample(d, u, v, size, s);
    to = c->pixels[0] + (y * c->width + x) * 4;
    for (int i = 0; i < 4; i++) {
        s[i] *= d->tint[i] * colour[i];
        s[i] = s[i] < 0 ? 0 : s[i] > 1 ? 1 : s[i];
        t[i] = (float)to[i] / 255;
    }
    for (int i = 0; i < 4; i++) {
        const float a = s[i] * factor(i < 3 ? d->blend.source : d->blend.source_alpha, s, t, i);
        const float b = t[i] * factor(i < 3 ? d->blend.destination : d->blend.destination_alpha, s, t, i);
        const gpu_operation how = i < 3 ? d->blend.operation : d->blend.operation_alpha;
        to[i] = byte(how == GPU_ADDS ? a + b : how == GPU_SUBTRACTS ? a - b : b - a);
    }
}

/* From clip space to pixels. x, y and z are divided, and u, v and the colour as well; w is 1 / w. */
static corner on_screen(const gpu_draw *d, corner c)
{
    const float w = 1 / c.w;
    c.x = (c.x * w * 0.5f + 0.5f) * (float)d->viewport[2] + (float)d->viewport[0];
    c.y = (c.y * w * 0.5f + 0.5f) * (float)d->viewport[3] + (float)d->viewport[1];
    c.z = c.z * w * 0.5f + 0.5f;
    c.u *= w;
    c.v *= w;
    for (int i = 0; i < 4; i++) c.colour[i] *= w;
    c.w = w;
    return c;
}

/* Rows go down as on a screen: the edges on top and on the left belong to a triangle. */
static bool belongs(double e, double dx, double dy) { return e > 0 || (e == 0 && (dy < 0 || (dy == 0 && dx > 0))); }

static void triangle(const gpu_draw *d, corner a, corner b, corner c)
{
    const double area = ((double)b.x - a.x) * ((double)c.y - a.y) - ((double)c.x - a.x) * ((double)b.y - a.y);
    const bool front = d->clockwise ? area < 0 : area > 0;
    const gpu_texture *t = d->texture, *to = colour_target();
    int left, right, low, high;
    if (area == 0 || area != area || (d->culls && front == d->culls_front)) return;
    if (area < 0) {
        const corner other = b;
        b = c;
        c = other;
    }
    left = (int)floorf(fmaxf(0, fminf(a.x, fminf(b.x, c.x)))), right = (int)ceilf(fminf((float)to->width, fmaxf(a.x, fmaxf(b.x, c.x))));
    low = (int)floorf(fmaxf(0, fminf(a.y, fminf(b.y, c.y)))), high = (int)ceilf(fminf((float)to->height, fmaxf(a.y, fmaxf(b.y, c.y))));
    for (int y = low; y < high; y++)
        for (int x = left; x < right; x++) {
            /* how far from each edge, for this pixel, the next one, and the one below */
            const corner *p[3] = { &a, &b, &c };
            double part[3], size = 0;
            float w[3] = { 0 }, u[3] = { 0 }, v[3] = { 0 }, colour[4] = { 0 }, z = 0;
            bool in = true;
            for (int i = 0; i < 3 && in; i++) {
                const corner *from = p[(i + 1) % 3], *end = p[(i + 2) % 3];
                const double dx = (double)end->x - from->x, dy = (double)end->y - from->y;
                part[i] = dx * (y + 0.5 - from->y) - dy * (x + 0.5 - from->x);
                in = belongs(part[i], dx, dy);
            }
            if (!in) continue;
            for (int i = 0; i < 3; i++) {
                const corner *from = p[(i + 1) % 3], *end = p[(i + 2) % 3];
                const double step[3] = { 0, -((double)end->y - from->y), (double)end->x - from->x }, all = fabs(area);
                for (int k = 0; k < 3; k++) {
                    const float n = (float)((part[i] + step[k]) / all);
                    w[k] += n * p[i]->w;
                    u[k] += n * p[i]->u;
                    v[k] += n * p[i]->v;
                }
                z += (float)(part[i] / all) * p[i]->z;
                for (int k = 0; k < 4; k++) colour[k] += (float)(part[i] / all) * p[i]->colour[k];
            }
            for (int k = 0; k < 3; k++) {
                u[k] /= w[k];
                v[k] /= w[k];
            }
            for (int k = 1; k < 3; k++) {
                const double du = (double)(u[k] - u[0]) * t->width, dv = (double)(v[k] - v[0]) * t->height, n = sqrt(du * du + dv * dv);
                if (n > size) size = n;
            }
            for (int k = 0; k < 4; k++) colour[k] /= w[0];
            pixel(d, x, y, z, u[0], v[0], size > 0 ? (float)log2(size) : 0, colour);
        }
}

static void line(const gpu_draw *d, corner a, corner b)
{
    const float dx = b.x - a.x, dy = b.y - a.y, most = fmaxf(fabsf(dx), fabsf(dy));
    const int n = (int)ceilf(most);
    for (int i = 0; i < n; i++) {
        const float part = ((float)i + 0.5f) / (float)n, w = a.w + (b.w - a.w) * part;
        float colour[4];
        for (int k = 0; k < 4; k++) colour[k] = (a.colour[k] + (b.colour[k] - a.colour[k]) * part) / w;
        pixel(d, (int)floorf(a.x + dx * part), (int)floorf(a.y + dy * part), a.z + (b.z - a.z) * part, (a.u + (b.u - a.u) * part) / w, (a.v + (b.v - a.v) * part) / w, 0, colour);
    }
}

static corner between(corner a, corner b, float part)
{
    a.x += (b.x - a.x) * part;
    a.y += (b.y - a.y) * part;
    a.z += (b.z - a.z) * part;
    a.w += (b.w - a.w) * part;
    a.u += (b.u - a.u) * part;
    a.v += (b.v - a.v) * part;
    for (int i = 0; i < 4; i++) a.colour[i] += (b.colour[i] - a.colour[i]) * part;
    return a;
}

/* What is nearer than the near side, or farther than the far one, is cut off. */
static int cut(corner *p, int n, bool closed)
{
    for (int side = 0; side < 2; side++) {
        corner out[8];
        int m = 0;
        for (int i = 0; i < n; i++) {
            const corner a = p[i], b = p[(i + 1) % n];
            const float da = side ? a.w - a.z : a.w + a.z, db = side ? b.w - b.z : b.w + b.z;
            if (da >= 0) out[m++] = a;
            if ((closed || i + 1 < n) && (da >= 0) != (db >= 0)) out[m++] = between(a, b, da / (da - db));
        }
        memcpy(p, out, (size_t)m * sizeof *p);
        n = m;
    }
    for (int i = 0; i < n; i++)
        if (p[i].w <= 0) return 0;
    return n;
}

static corner corner_of(const gpu_draw *d, int i)
{
    const float *m = d->transform;
    corner c = { .u = d->texcoord[0], .v = d->texcoord[1], .colour = { d->colour[0], d->colour[1], d->colour[2], d->colour[3] } };
    uint16_t index;
    size_t n = (size_t)(d->first + i);
    float p[3], uv[2];
    if (d->indices.buffer) {
        memcpy(&index, at(d->indices, (size_t)i * 2, 2), 2);
        n = index;
    }
    memcpy(p, at(d->positions, n * 12, 12), 12);
    c.x = m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12];
    c.y = m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13];
    c.z = m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14];
    c.w = m[3] * p[0] + m[7] * p[1] + m[11] * p[2] + m[15];
    if (d->texcoords.buffer) {
        memcpy(uv, at(d->texcoords, n * 8, 8), 8);
        c.u = uv[0];
        c.v = uv[1];
    }
    if (d->colours.buffer) {
        const uint8_t *rgba = at(d->colours, n * 4, 4);
        for (int k = 0; k < 4; k++) c.colour[k] = (float)rgba[k] / 255;
    }
    return c;
}

void gpu_add(const gpu_draw *d)
{
    const gpu_texture *c = colour_target();
    const int corners = d->shape == GPU_LINES ? 2 : 3, step = d->shape == GPU_TRIANGLE_STRIP ? 1 : corners;
    must(gpu.drawing, "something is drawn before there is a target");
    must(d->count > 0 && d->texture && !d->texture->depth && d->texture != c, "nothing is drawn, or with no texture, or with the one that it is drawn on");
    must(d->scissor[0] >= 0 && d->scissor[1] >= 0 && d->scissor[2] > 0 && d->scissor[3] > 0 && d->scissor[0] + d->scissor[2] <= c->width
         && d->scissor[1] + d->scissor[3] <= c->height, "the scissor is not within the target");
    must(d->viewport[2] > 0 && d->viewport[3] > 0, "the viewport is empty");
    gpu.counts.draws++;
    for (int i = 0, turned = 0; i + corners <= d->count; i += step, turned ^= 1) {
        corner p[8];
        int n;
        for (int k = 0; k < corners; k++) p[k] = corner_of(d, i + k);
        if (d->shape == GPU_TRIANGLE_STRIP && turned) {
            const corner other = p[0];
            p[0] = p[1];
            p[1] = other;
        }
        n = cut(p, corners, corners > 2);
        for (int k = 0; k < n; k++) p[k] = on_screen(d, p[k]);
        if (d->shape == GPU_LINES && n == 2) line(d, p[0], p[1]);
        else
            for (int k = 2; k < n; k++) triangle(d, p[0], p[k - 1], p[k]);
    }
}
