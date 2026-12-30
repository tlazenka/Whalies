/*
 * What gles.c takes of a GPU, and no more. gpu_metal.m has it from Metal, and tests/gpu_memory.c draws into memory.
 *
 * All that is asked for is done in the order in which it was asked for. The first row of a picture is the one that OpenGL has at the bottom,
 * for the screen as well as for a texture. Everything here is for one thread.
 */
#ifndef WHALEY_GPU_H
#define WHALEY_GPU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct gpu_texture gpu_texture;
typedef struct gpu_buffer gpu_buffer;

/* ---- memory that the GPU reads ---- */

/* Where something begins that was written for the GPU. Without a buffer it is nowhere. */
typedef struct { const gpu_buffer *buffer; size_t offset; } gpu_place;

/* Memory to be written into now, for what is drawn next. It is good for as long as gpu_round() stays the same: gpu_texture_write(),
 * gpu_read() and gpu_show() can begin another round. NULL if there is none. */
void *gpu_memory(size_t size, gpu_place *place);
unsigned long gpu_round(void);

/* A copy that stays, for what is drawn again and again */
gpu_buffer *gpu_buffer_new(const void *bytes, size_t size);
void gpu_buffer_delete(gpu_buffer *b);            /* What has been drawn with it stays drawn. */

/* ---- textures ---- */

/* Of 8 bits each for red, green, blue and alpha, or for depth. What is in it at first is anything. NULL if there can be none. */
gpu_texture *gpu_texture_new(int width, int height, bool depth);
void gpu_texture_delete(gpu_texture *t);          /* What has been drawn with it stays drawn. */
/* Rows of red, green, blue and alpha without a gap, from gpu_memory() */
void gpu_texture_write(gpu_texture *t, int x, int y, int width, int height, gpu_place pixels);
/* The same picture, and all smaller ones that are made of it, down to a single pixel. The first one is gone then. NULL if there can be none,
 * and then it isn't. */
gpu_texture *gpu_texture_smaller(gpu_texture *t);

/* ---- drawing ---- */

/* Everything from here on goes there. Without a colour it goes to the screen, which has a depth of its own. What isn't cleared stays. */
typedef struct {
    gpu_texture *colour, *depth;
    bool clears_colour, clears_depth;
    float red, green, blue, alpha, far;
} gpu_target;
void gpu_begin(const gpu_target *target);

typedef enum { GPU_TRIANGLES, GPU_TRIANGLE_STRIP, GPU_LINES } gpu_shape;
typedef enum { GPU_REPEATS, GPU_STAYS, GPU_MIRRORS } gpu_edge;                      /* what is beyond the edge of a texture */
typedef enum { GPU_NEVER, GPU_LESS, GPU_EQUAL, GPU_LEQUAL, GPU_GREATER, GPU_NOTEQUAL, GPU_GEQUAL, GPU_ALWAYS } gpu_test;
typedef enum {
    GPU_ZERO, GPU_ONE, GPU_SOURCE_COLOUR, GPU_ONE_MINUS_SOURCE_COLOUR, GPU_SOURCE_ALPHA, GPU_ONE_MINUS_SOURCE_ALPHA, GPU_DESTINATION_ALPHA,
    GPU_ONE_MINUS_DESTINATION_ALPHA, GPU_DESTINATION_COLOUR, GPU_ONE_MINUS_DESTINATION_COLOUR, GPU_SOURCE_ALPHA_SATURATED
} gpu_factor;
typedef enum { GPU_ADDS, GPU_SUBTRACTS, GPU_SUBTRACTS_THE_OTHER } gpu_operation;    /* source - destination, and destination - source */

typedef struct {
    gpu_factor source, destination, source_alpha, destination_alpha;
    gpu_operation operation, operation_alpha;
} gpu_blend;                                                                         /* One that is off is ONE, ZERO, and ADDS. */

typedef struct {
    gpu_shape shape;
    int first, count;                             /* vertices, or with indices so many of those, from `indices` on */
    gpu_place indices;                            /* 16 bits each */

    gpu_place positions, texcoords, colours;      /* three floats a vertex; two; and four bytes. Without a place all have the same: */
    float texcoord[2], colour[4];
    float transform[16];                          /* to OpenGL's clip space, in columns */
    float tint[4];                                /* the colour of a pixel is that of the texture, times this, times the vertex' own */

    const gpu_texture *texture;
    bool smooth, smooth_smaller, smooth_between;  /* between pixels where it is drawn larger, where smaller, and between two of its sizes */
    bool sizes;                                   /* takes the smaller sizes, if it has them */
    gpu_edge edge_x, edge_y;

    gpu_blend blend;
    bool writes_colour, writes_depth;
    gpu_test depth;                               /* ALWAYS, and writing none, is no test at all */
    bool culls, culls_front, clockwise;           /* a side is left out: the back, or the front, which is the one whose corners go that way round */
    int viewport[4], scissor[4];                  /* x, y, width and height. The scissor is within the target, and not empty. */
} gpu_draw;
void gpu_add(const gpu_draw *d);

/* Reads what has been drawn, as rows of red, green, blue and alpha. Without a texture that is the screen. */
void gpu_read(gpu_texture *t, int x, int y, int width, int height, uint8_t *pixels);

/* ---- the screen ---- */

/* So many pixels it has from now on, and what was on it is gone. With `samples` over 1 edges are smooth, if the GPU can do that. */
bool gpu_screen(int width, int height, int samples);
/* All that was drawn is done, and what is on the screen's texture is seen. */
void gpu_show(void);
const char *gpu_name(void);

#ifdef __cplusplus
}
#endif

#endif
