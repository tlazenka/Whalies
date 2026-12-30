/*
 * OpenGL ES 2, as far as raylib takes it (GLES2/gl2.h), on a GPU as gpu.h has it.
 *
 * raylib collects what it draws in buffers, and draws from there with a program of its own. What OpenGL keeps as a state is kept here. Each
 * drawing takes along what it needs of that (gpu_draw), so the side of the GPU has none, and is short.
 *
 * What raylib could do besides is refused, and it says so in its log: other shaders, compressed textures, textures of floats, cube maps and
 * drawing many of a kind at once.
 */
#include "gles.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "GLES2/gl2.h"
#include "GLES2/gl2ext.h"
#include "gpu.h"

enum { POSITION, TEXCOORD, COLOUR = 3, ATTRIBUTES = 9 };          /* where raylib has them, and how many it can name */
enum { MVP, TINT, PICTURE };                                       /* what its program takes: mvp, colDiffuse, texture0 */
enum { UNITS = 16, LARGEST = 8192 };

typedef struct {
    gpu_texture *gpu;                              /* NULL until it has a size */
    int width, height;
    bool depth, sizes;
    GLint smaller, larger, edge_x, edge_y;
} texture;

typedef struct {
    uint8_t *bytes;
    size_t size;
    bool stays;                                    /* It is drawn again and again, and the GPU has a copy of its own. */
    gpu_buffer *copy;
    gpu_place place;                               /* Otherwise the GPU's memory has as much of it as is drawn: so many bytes, */
    size_t placed;
    unsigned long round;                           /* in that round. */
    size_t written;                                /* So far it was written to since it was drawn last. */
    bool drawn;
} buffer;

typedef struct { GLuint colour, depth; } framebuffer;              /* a texture, and a renderbuffer */
typedef struct { GLenum kind; char *source; bool good; } shader;
typedef struct { GLuint vertex, fragment; bool good; float mvp[16], tint[4]; GLint unit; } program;
typedef struct { bool on, whole; GLuint buffer; int size; GLenum type; size_t stride, offset; float same[4]; } attribute;

/* Things by their names, which are numbers from 1 on */
typedef struct { void **things; GLuint n; } names;

static names textures, buffers, framebuffers, renderbuffers, shaders, programs;

static struct {
    GLenum error;
    int width, height;                             /* the screen */
    GLuint array, elements, framebuffer, renderbuffer, program, units[UNITS];
    int unit, alignment;
    attribute attributes[ATTRIBUTES];
    bool blends, culls, scissors, tests, clockwise, writes_depth, writes_colour;
    GLenum culled, passes;
    gpu_blend blend;
    int viewport[4], scissor[4];
    float clear[4], far;
    bool begun, clears_colour, clears_depth;       /* The GPU draws to this framebuffer already, or will begin it cleared, */
    float cleared[4], cleared_far;                 /* with what was to be taken for that at the time. */
    gpu_texture *white;
    char *sources[2];                              /* raylib's own, which are the first that it brings */
} gl = {
    .alignment = 4, .writes_depth = true, .writes_colour = true, .culled = GL_BACK, .passes = GL_LESS, .far = 1,
    .blend = { GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO, GPU_ADDS, GPU_ADDS },
};

static void wrong(GLenum error)
{
    if (!gl.error) gl.error = error;
}

/* ---- names ---- */

static void *named(const names *all, GLuint name) { return name && name <= all->n ? all->things[name - 1] : NULL; }

static GLuint new_name(names *all, size_t size)
{
    GLuint i = 0;
    while (i < all->n && all->things[i]) i++;
    if (i == all->n) {
        const GLuint n = all->n ? all->n * 2 : 64;
        void **more = realloc(all->things, n * sizeof *more);
        if (!more) return 0;
        memset(more + all->n, 0, (n - all->n) * sizeof *more);
        all->things = more;
        all->n = n;
    }
    all->things[i] = calloc(1, size);
    return all->things[i] ? i + 1 : 0;
}

static void forget(names *all, GLuint name)
{
    if (!named(all, name)) return;
    free(all->things[name - 1]);
    all->things[name - 1] = NULL;
}

/* ---- where it is drawn ---- */

static void size_of_target(int *width, int *height)
{
    const framebuffer *f = named(&framebuffers, gl.framebuffer);
    const texture *t = f ? named(&textures, f->colour) : NULL;
    *width = gl.framebuffer ? t ? t->width : 0 : gl.width;
    *height = gl.framebuffer ? t ? t->height : 0 : gl.height;
}

/* The GPU draws to what is bound, and that is cleared if it was to be. False if there is nothing to draw to. */
static bool begin(void)
{
    gpu_target to = { NULL, NULL, gl.clears_colour, gl.clears_depth, gl.cleared[0], gl.cleared[1], gl.cleared[2], gl.cleared[3], gl.cleared_far };
    if (gl.begun) return true;
    if (gl.framebuffer) {
        const framebuffer *f = named(&framebuffers, gl.framebuffer);
        const texture *colour = f ? named(&textures, f->colour) : NULL, *depth = f ? named(&renderbuffers, f->depth) : NULL;
        if (!colour || !colour->gpu) return false;
        to.colour = colour->gpu;
        to.depth = depth ? depth->gpu : NULL;
    } else if (!gl.width) return false;
    gpu_begin(&to);
    gl.begun = true;
    gl.clears_colour = gl.clears_depth = false;
    return true;
}

/* What is bound now is left. If it was cleared, and nothing drawn on it, that still has to be done. */
static void leave(void)
{
    if (gl.clears_colour || gl.clears_depth) begin();
    gl.begun = gl.clears_colour = gl.clears_depth = false;
}

bool gles_screen(int width, int height, int samples)
{
    if (!gl.framebuffer) gl.begun = false;
    if (!gpu_screen(width, height, samples)) return false;
    if (!gl.width) {
        gl.viewport[2] = gl.scissor[2] = width;
        gl.viewport[3] = gl.scissor[3] = height;
    }
    gl.width = width;
    gl.height = height;
    return true;
}

void gles_show(void)
{
    leave();
    gpu_show();
}

void glBindFramebuffer(GLenum target, GLuint framebuffer)
{
    (void)target;
    if (framebuffer == gl.framebuffer) return;
    leave();
    gl.framebuffer = framebuffer;
}

void glGenFramebuffers(GLsizei n, GLuint *made)
{
    for (int i = 0; i < n; i++) made[i] = new_name(&framebuffers, sizeof(framebuffer));
}

void glDeleteFramebuffers(GLsizei n, const GLuint *gone)
{
    for (int i = 0; i < n; i++) {
        if (gone[i] && gone[i] == gl.framebuffer) glBindFramebuffer(GL_FRAMEBUFFER, 0);
        forget(&framebuffers, gone[i]);
    }
}

void glFramebufferTexture2D(GLenum target, GLenum attachment, GLenum kind, GLuint texture, GLint level)
{
    framebuffer *f = named(&framebuffers, gl.framebuffer);
    (void)target;
    if (!f || attachment != GL_COLOR_ATTACHMENT0 || kind != GL_TEXTURE_2D || level) {
        wrong(GL_INVALID_OPERATION);
        return;
    }
    leave();
    f->colour = texture;
}

void glFramebufferRenderbuffer(GLenum target, GLenum attachment, GLenum kind, GLuint renderbuffer)
{
    framebuffer *f = named(&framebuffers, gl.framebuffer);
    (void)target;
    if (!f || attachment != GL_DEPTH_ATTACHMENT || kind != GL_RENDERBUFFER) {
        wrong(GL_INVALID_OPERATION);
        return;
    }
    leave();
    f->depth = renderbuffer;
}

GLenum glCheckFramebufferStatus(GLenum target)
{
    const framebuffer *f = named(&framebuffers, gl.framebuffer);
    const texture *colour = f ? named(&textures, f->colour) : NULL, *depth = f ? named(&renderbuffers, f->depth) : NULL;
    (void)target;
    if (!gl.framebuffer) return GL_FRAMEBUFFER_COMPLETE;
    if (!f || !f->colour) return GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT;
    if (!colour || !colour->gpu || (f->depth && (!depth || !depth->gpu))) return GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT;
    if (depth && (depth->width != colour->width || depth->height != colour->height)) return GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS;
    return GL_FRAMEBUFFER_COMPLETE;
}

void glGetFramebufferAttachmentParameteriv(GLenum target, GLenum attachment, GLenum what, GLint *value)
{
    const framebuffer *f = named(&framebuffers, gl.framebuffer);
    const bool depth = attachment == GL_DEPTH_ATTACHMENT;
    const GLuint name = !f ? 0 : depth ? f->depth : f->colour;
    (void)target;
    *value = !name ? 0 : what == GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME ? (GLint)name : depth ? GL_RENDERBUFFER : GL_TEXTURE;
}

void glGenRenderbuffers(GLsizei n, GLuint *made)
{
    for (int i = 0; i < n; i++) made[i] = new_name(&renderbuffers, sizeof(texture));
}

void glBindRenderbuffer(GLenum target, GLuint renderbuffer)
{
    (void)target;
    gl.renderbuffer = renderbuffer;
}

void glRenderbufferStorage(GLenum target, GLenum format, GLsizei width, GLsizei height)
{
    texture *t = named(&renderbuffers, gl.renderbuffer);
    (void)target;
    if (!t || (format != GL_DEPTH_COMPONENT16 && format != GL_DEPTH_COMPONENT24_OES)) {
        wrong(GL_INVALID_ENUM);
        return;
    }
    gpu_texture_delete(t->gpu);
    *t = (texture){ .gpu = gpu_texture_new(width, height, true), .width = width, .height = height, .depth = true };
}

void glDeleteRenderbuffers(GLsizei n, const GLuint *gone)
{
    for (int i = 0; i < n; i++) {
        texture *t = named(&renderbuffers, gone[i]);
        if (!t) continue;
        gpu_texture_delete(t->gpu);
        if (gl.renderbuffer == gone[i]) gl.renderbuffer = 0;
        forget(&renderbuffers, gone[i]);
    }
}

/* ---- textures ---- */

static texture *bound(GLenum target)
{
    texture *t = target == GL_TEXTURE_2D ? named(&textures, gl.units[gl.unit]) : NULL;
    if (!t) wrong(GL_INVALID_OPERATION);
    return t;
}

void glActiveTexture(GLenum unit)
{
    if (unit < GL_TEXTURE0 || unit >= GL_TEXTURE0 + UNITS) wrong(GL_INVALID_ENUM);
    else gl.unit = (int)(unit - GL_TEXTURE0);
}

void glBindTexture(GLenum target, GLuint name)
{
    if (target == GL_TEXTURE_2D) gl.units[gl.unit] = name;
    else if (name) wrong(GL_INVALID_ENUM);
}

void glGenTextures(GLsizei n, GLuint *made)
{
    for (int i = 0; i < n; i++) {
        texture *t;
        made[i] = new_name(&textures, sizeof *t);
        if ((t = named(&textures, made[i]))) *t = (texture){ .smaller = GL_NEAREST_MIPMAP_LINEAR, .larger = GL_LINEAR, .edge_x = GL_REPEAT, .edge_y = GL_REPEAT };
    }
}

void glDeleteTextures(GLsizei n, const GLuint *gone)
{
    for (int i = 0; i < n; i++) {
        texture *t = named(&textures, gone[i]);
        if (!t) continue;
        gpu_texture_delete(t->gpu);
        for (int u = 0; u < UNITS; u++)
            if (gl.units[u] == gone[i]) gl.units[u] = 0;
        forget(&textures, gone[i]);
    }
}

/* So many bytes a pixel has as it comes, or 0 if this can't take it */
static int bytes_of_pixel(GLenum format, GLenum type)
{
    if (type == GL_UNSIGNED_BYTE)
        return format == GL_RGBA ? 4 : format == GL_RGB ? 3 : format == GL_LUMINANCE_ALPHA ? 2 : format == GL_LUMINANCE || format == GL_ALPHA ? 1 : 0;
    if (type == GL_UNSIGNED_SHORT_5_6_5) return format == GL_RGB ? 2 : 0;
    if (type == GL_UNSIGNED_SHORT_5_5_5_1 || type == GL_UNSIGNED_SHORT_4_4_4_4) return format == GL_RGBA ? 2 : 0;
    return 0;
}

static uint8_t widen(unsigned bits, unsigned most) { return (uint8_t)((bits * 255 + most / 2) / most); }

/* A row of pixels becomes red, green, blue and alpha, as OpenGL reads it from a texture. */
static void convert(uint8_t *to, const uint8_t *from, int width, GLenum format, GLenum type)
{
    if (format == GL_RGBA && type == GL_UNSIGNED_BYTE) {
        memcpy(to, from, (size_t)width * 4);
        return;
    }
    for (int i = 0; i < width; i++, to += 4) {
        uint16_t s;
        if (type == GL_UNSIGNED_BYTE) {
            const bool grey = format == GL_LUMINANCE || format == GL_LUMINANCE_ALPHA;
            to[0] = format == GL_ALPHA ? 0 : from[0];
            to[1] = format == GL_ALPHA ? 0 : grey ? from[0] : from[1];
            to[2] = format == GL_ALPHA ? 0 : grey ? from[0] : from[2];
            to[3] = format == GL_ALPHA ? from[0] : format == GL_LUMINANCE_ALPHA ? from[1] : 255;
            from += format == GL_RGB ? 3 : format == GL_LUMINANCE_ALPHA ? 2 : 1;
            continue;
        }
        memcpy(&s, from, 2);
        from += 2;
        if (type == GL_UNSIGNED_SHORT_5_6_5) {
            to[0] = widen(s >> 11, 31);
            to[1] = widen(s >> 5 & 63, 63);
            to[2] = widen(s & 31, 31);
            to[3] = 255;
        } else if (type == GL_UNSIGNED_SHORT_5_5_5_1) {
            to[0] = widen(s >> 11, 31);
            to[1] = widen(s >> 6 & 31, 31);
            to[2] = widen(s >> 1 & 31, 31);
            to[3] = s & 1 ? 255 : 0;
        } else {
            to[0] = widen(s >> 12, 15);
            to[1] = widen(s >> 8 & 15, 15);
            to[2] = widen(s >> 4 & 15, 15);
            to[3] = widen(s & 15, 15);
        }
    }
}

static void write_pixels(texture *t, int x, int y, int width, int height, GLenum format, GLenum type, const uint8_t *pixels)
{
    const int pixel = bytes_of_pixel(format, type);
    const size_t row = ((size_t)width * (size_t)pixel + (size_t)gl.alignment - 1) / (size_t)gl.alignment * (size_t)gl.alignment;
    gpu_place place;
    uint8_t *to = gpu_memory((size_t)width * (size_t)height * 4, &place);
    if (!to) return;
    for (int i = 0; i < height; i++) convert(to + (size_t)i * (size_t)width * 4, pixels + (size_t)i * row, width, format, type);
    gpu_texture_write(t->gpu, x, y, width, height, place);
}

void glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void *pixels)
{
    texture *t = bound(target);
    if (!t) return;
    /* Smaller sizes are only made by glGenerateMipmap(). */
    if (level || border || width < 1 || height < 1 || width > LARGEST || height > LARGEST) wrong(GL_INVALID_VALUE);
    else if (!bytes_of_pixel(format, type) || (GLenum)internal != format) wrong(GL_INVALID_ENUM);
    else {
        if (!t->gpu || t->width != width || t->height != height || t->sizes) {
            if (t->gpu) leave();                   /* It could be what is drawn to. */
            gpu_texture_delete(t->gpu);
            t->gpu = gpu_texture_new(width, height, false);
            t->width = width;
            t->height = height;
            t->sizes = false;
        }
        if (t->gpu && pixels) write_pixels(t, 0, 0, width, height, format, type, pixels);
    }
}

void glTexSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels)
{
    texture *t = bound(target);
    if (!t) return;
    if (!t->gpu || level || x < 0 || y < 0 || width < 0 || height < 0 || x + width > t->width || y + height > t->height) wrong(GL_INVALID_VALUE);
    else if (!bytes_of_pixel(format, type)) wrong(GL_INVALID_ENUM);
    else if (width && height && pixels) write_pixels(t, x, y, width, height, format, type, pixels);
}

void glCompressedTexImage2D(GLenum target, GLint level, GLenum format, GLsizei width, GLsizei height, GLint border, GLsizei size, const void *data)
{
    (void)target, (void)level, (void)format, (void)width, (void)height, (void)border, (void)size, (void)data;
    wrong(GL_INVALID_ENUM);
}

void glGenerateMipmap(GLenum target)
{
    texture *t = bound(target);
    gpu_texture *with;
    if (!t || !t->gpu || t->sizes) return;
    with = gpu_texture_smaller(t->gpu);
    if (!with) return;
    t->gpu = with;
    t->sizes = true;
}

void glTexParameteri(GLenum target, GLenum what, GLint value)
{
    texture *t = bound(target);
    if (!t) return;
    switch (what) {
    case GL_TEXTURE_MIN_FILTER: t->smaller = value; break;
    case GL_TEXTURE_MAG_FILTER: t->larger = value; break;
    case GL_TEXTURE_WRAP_S: t->edge_x = value; break;
    case GL_TEXTURE_WRAP_T: t->edge_y = value; break;
    default: wrong(GL_INVALID_ENUM);
    }
}

void glTexParameterf(GLenum target, GLenum what, GLfloat value) { glTexParameteri(target, what, (GLint)value); }

/* ---- buffers ---- */

static GLuint *place_for(GLenum target) { return target == GL_ELEMENT_ARRAY_BUFFER ? &gl.elements : &gl.array; }

void glGenBuffers(GLsizei n, GLuint *made)
{
    for (int i = 0; i < n; i++) made[i] = new_name(&buffers, sizeof(buffer));
}

void glBindBuffer(GLenum target, GLuint name) { *place_for(target) = name; }

void glDeleteBuffers(GLsizei n, const GLuint *gone)
{
    for (int i = 0; i < n; i++) {
        buffer *b = named(&buffers, gone[i]);
        if (!b) continue;
        gpu_buffer_delete(b->copy);
        free(b->bytes);
        if (gl.array == gone[i]) gl.array = 0;
        if (gl.elements == gone[i]) gl.elements = 0;
        for (int a = 0; a < ATTRIBUTES; a++)
            if (gl.attributes[a].buffer == gone[i]) gl.attributes[a].buffer = 0;
        forget(&buffers, gone[i]);
    }
}

void glBufferData(GLenum target, GLsizeiptr size, const void *data, GLenum usage)
{
    buffer *b = named(&buffers, *place_for(target));
    uint8_t *bytes;
    if (!b || size < 0) {
        wrong(GL_INVALID_OPERATION);
        return;
    }
    bytes = calloc(1, size ? (size_t)size : 1);
    gpu_buffer_delete(b->copy);
    free(b->bytes);
    *b = (buffer){ .bytes = bytes, .size = bytes ? (size_t)size : 0, .stays = usage == GL_STATIC_DRAW };
    if (!bytes || !data) return;
    memcpy(bytes, data, (size_t)size);
    b->written = (size_t)size;
}

void glBufferSubData(GLenum target, GLintptr offset, GLsizeiptr size, const void *data)
{
    buffer *b = named(&buffers, *place_for(target));
    if (!b || offset < 0 || size < 0 || (size_t)offset + (size_t)size > b->size) {
        wrong(GL_INVALID_VALUE);
        return;
    }
    if (!size) return;
    memcpy(b->bytes + offset, data, (size_t)size);
    if (b->drawn) b->written = 0;
    if (b->written < (size_t)offset + (size_t)size) b->written = (size_t)offset + (size_t)size;
    b->drawn = false;
    b->placed = 0;
    b->stays = false;                              /* What is changed once is changed again. */
    gpu_buffer_delete(b->copy);
    b->copy = NULL;
}

/* The first `size` bytes of a buffer, where the GPU can read them */
static gpu_place bytes_for_gpu(buffer *b, size_t size)
{
    b->drawn = true;
    if (b->stays && (b->copy || (b->copy = gpu_buffer_new(b->bytes, b->size)))) return (gpu_place){ b->copy, 0 };
    if (b->placed < size || b->round != gpu_round()) {
        const size_t all = b->written > size ? b->written : size;
        void *to = gpu_memory(all, &b->place);
        if (!to) return (gpu_place){ NULL, 0 };
        memcpy(to, b->bytes, all);
        b->placed = all;
        b->round = gpu_round();
    }
    return b->place;
}

/* ---- what belongs to a vertex ---- */

void glVertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *offset)
{
    attribute *a = index < ATTRIBUTES ? &gl.attributes[index] : NULL;
    if (!a) {
        wrong(GL_INVALID_VALUE);
        return;
    }
    a->buffer = gl.array;
    a->size = size;
    a->type = type;
    a->whole = !normalized;
    a->stride = (size_t)stride;
    a->offset = (size_t)offset;
}

void glEnableVertexAttribArray(GLuint index)
{
    if (index < ATTRIBUTES) gl.attributes[index].on = true;
    else wrong(GL_INVALID_VALUE);
}

void glDisableVertexAttribArray(GLuint index)
{
    if (index < ATTRIBUTES) gl.attributes[index].on = false;
    else wrong(GL_INVALID_VALUE);
}

static void same_for_all(GLuint index, float x, float y, float z, float w)
{
    if (index < ATTRIBUTES) memcpy(gl.attributes[index].same, (float[]){ x, y, z, w }, 4 * sizeof(float));
    else wrong(GL_INVALID_VALUE);
}

void glVertexAttrib1fv(GLuint index, const GLfloat *v) { same_for_all(index, v[0], 0, 0, 1); }
void glVertexAttrib2fv(GLuint index, const GLfloat *v) { same_for_all(index, v[0], v[1], 0, 1); }
void glVertexAttrib3fv(GLuint index, const GLfloat *v) { same_for_all(index, v[0], v[1], v[2], 1); }
void glVertexAttrib4fv(GLuint index, const GLfloat *v) { same_for_all(index, v[0], v[1], v[2], v[3]); }

/* Where the GPU finds it for all vertices up to `end`, if they don't have it in common. False if it isn't as raylib has it, or not all there. */
static bool find_attribute(int index, int size, GLenum type, size_t end, gpu_place *place)
{
    const attribute *a = &gl.attributes[index];
    const size_t vertex = type == GL_FLOAT ? (size_t)size * 4 : (size_t)size;
    buffer *b = named(&buffers, a->buffer);
    *place = (gpu_place){ NULL, 0 };
    if (!a->on || !b) return index != POSITION;
    if (a->size != size || a->type != type || (a->stride && a->stride != vertex) || a->offset % 4 || (type != GL_FLOAT && a->whole)) return false;
    if (a->offset + end * vertex > b->size) return false;
    *place = bytes_for_gpu(b, a->offset + end * vertex);
    place->offset += a->offset;
    return place->buffer != NULL;
}

/* ---- the program ---- */

GLuint glCreateShader(GLenum kind)
{
    const GLuint name = new_name(&shaders, sizeof(shader));
    shader *s = named(&shaders, name);
    if (s) s->kind = kind;
    return name;
}

void glShaderSource(GLuint name, GLsizei n, const GLchar *const *strings, const GLint *lengths)
{
    shader *s = named(&shaders, name);
    size_t size = 1, at = 0;
    if (!s) return;
    for (int i = 0; i < n; i++) size += lengths && lengths[i] >= 0 ? (size_t)lengths[i] : strlen(strings[i]);
    free(s->source);
    s->source = malloc(size);
    if (!s->source) return;
    for (int i = 0; i < n; i++) {
        const size_t length = lengths && lengths[i] >= 0 ? (size_t)lengths[i] : strlen(strings[i]);
        memcpy(s->source + at, strings[i], length);
        at += length;
    }
    s->source[at] = 0;
}

/* The first two that come are raylib's own: rlglInit() loads them. What they do is in the GPU's part. */
void glCompileShader(GLuint name)
{
    shader *s = named(&shaders, name);
    char **own;
    if (!s || !s->source) return;
    own = &gl.sources[s->kind == GL_FRAGMENT_SHADER];
    if (!*own && (*own = malloc(strlen(s->source) + 1))) strcpy(*own, s->source);
    s->good = *own && !strcmp(*own, s->source);
}

void glGetShaderiv(GLuint name, GLenum what, GLint *value)
{
    const shader *s = named(&shaders, name);
    *value = what == GL_COMPILE_STATUS ? s && s->good : what == GL_INFO_LOG_LENGTH && s && !s->good ? 60 : 0;
}

void glGetShaderInfoLog(GLuint name, GLsizei size, GLsizei *length, GLchar *log)
{
    const shader *s = named(&shaders, name);
    const int n = size > 0 ? snprintf(log, (size_t)size, "%s", s && s->good ? "" : "There is only raylib's own shader here.") : 0;
    if (length) *length = n < size ? n : size > 0 ? size - 1 : 0;
}

void glDeleteShader(GLuint name)
{
    shader *s = named(&shaders, name);
    if (s) free(s->source);
    forget(&shaders, name);
}

GLuint glCreateProgram(void) { return new_name(&programs, sizeof(program)); }

void glAttachShader(GLuint name, GLuint which)
{
    program *p = named(&programs, name);
    const shader *s = named(&shaders, which);
    if (!p || !s) return;
    if (s->kind == GL_VERTEX_SHADER) p->vertex = which;
    else p->fragment = which;
}

void glDetachShader(GLuint name, GLuint which) { (void)name, (void)which; }

void glLinkProgram(GLuint name)
{
    program *p = named(&programs, name);
    const shader *vertex = p ? named(&shaders, p->vertex) : NULL, *fragment = p ? named(&shaders, p->fragment) : NULL;
    if (!p) return;
    p->good = vertex && vertex->good && fragment && fragment->good;
    for (int i = 0; i < 16; i++) p->mvp[i] = i % 5 ? 0 : 1;
    for (int i = 0; i < 4; i++) p->tint[i] = 1;
}

void glGetProgramiv(GLuint name, GLenum what, GLint *value)
{
    const program *p = named(&programs, name);
    *value = what == GL_LINK_STATUS && p && p->good;
}

void glGetProgramInfoLog(GLuint name, GLsizei size, GLsizei *length, GLchar *log)
{
    (void)name;
    if (size > 0) log[0] = 0;
    if (length) *length = 0;
}

void glDeleteProgram(GLuint name)
{
    if (gl.program == name) gl.program = 0;
    forget(&programs, name);
}

void glUseProgram(GLuint name) { gl.program = name; }

void glBindAttribLocation(GLuint name, GLuint index, const GLchar *attribute) { (void)name, (void)index, (void)attribute; }

GLint glGetAttribLocation(GLuint name, const GLchar *attribute)
{
    (void)name;
    return !strcmp(attribute, "vertexPosition") ? POSITION : !strcmp(attribute, "vertexTexCoord") ? TEXCOORD : !strcmp(attribute, "vertexColor") ? COLOUR : -1;
}

GLint glGetUniformLocation(GLuint name, const GLchar *uniform)
{
    (void)name;
    return !strcmp(uniform, "mvp") ? MVP : !strcmp(uniform, "colDiffuse") ? TINT : !strcmp(uniform, "texture0") ? PICTURE : -1;
}

void glUniformMatrix4fv(GLint location, GLsizei count, GLboolean transpose, const GLfloat *v)
{
    program *p = named(&programs, gl.program);
    if (p && location == MVP && count == 1 && !transpose) memcpy(p->mvp, v, sizeof p->mvp);
}

void glUniform4fv(GLint location, GLsizei count, const GLfloat *v)
{
    program *p = named(&programs, gl.program);
    if (p && location == TINT && count == 1) memcpy(p->tint, v, sizeof p->tint);
}

void glUniform4f(GLint location, GLfloat x, GLfloat y, GLfloat z, GLfloat w) { glUniform4fv(location, 1, (float[]){ x, y, z, w }); }

void glUniform1i(GLint location, GLint v)
{
    program *p = named(&programs, gl.program);
    if (p && location == PICTURE && v >= 0 && v < UNITS) p->unit = v;
}

void glUniform1iv(GLint location, GLsizei count, const GLint *v)
{
    if (count == 1) glUniform1i(location, *v);
}

/* Its program has nothing that these are for. */
void glUniform1fv(GLint location, GLsizei count, const GLfloat *v) { (void)location, (void)count, (void)v; }
void glUniform2fv(GLint location, GLsizei count, const GLfloat *v) { (void)location, (void)count, (void)v; }
void glUniform3fv(GLint location, GLsizei count, const GLfloat *v) { (void)location, (void)count, (void)v; }
void glUniform2iv(GLint location, GLsizei count, const GLint *v) { (void)location, (void)count, (void)v; }
void glUniform3iv(GLint location, GLsizei count, const GLint *v) { (void)location, (void)count, (void)v; }
void glUniform4iv(GLint location, GLsizei count, const GLint *v) { (void)location, (void)count, (void)v; }

/* ---- the state ---- */

static void set(GLenum what, bool on)
{
    switch (what) {
    case GL_BLEND: gl.blends = on; break;
    case GL_CULL_FACE: gl.culls = on; break;
    case GL_DEPTH_TEST: gl.tests = on; break;
    case GL_SCISSOR_TEST: gl.scissors = on; break;
    default: wrong(GL_INVALID_ENUM);
    }
}

void glEnable(GLenum what) { set(what, true); }
void glDisable(GLenum what) { set(what, false); }

static gpu_factor factor(GLenum f)
{
    switch (f) {
    case GL_ZERO: return GPU_ZERO;
    case GL_ONE: return GPU_ONE;
    case GL_SRC_COLOR: return GPU_SOURCE_COLOUR;
    case GL_ONE_MINUS_SRC_COLOR: return GPU_ONE_MINUS_SOURCE_COLOUR;
    case GL_SRC_ALPHA: return GPU_SOURCE_ALPHA;
    case GL_ONE_MINUS_SRC_ALPHA: return GPU_ONE_MINUS_SOURCE_ALPHA;
    case GL_DST_ALPHA: return GPU_DESTINATION_ALPHA;
    case GL_ONE_MINUS_DST_ALPHA: return GPU_ONE_MINUS_DESTINATION_ALPHA;
    case GL_DST_COLOR: return GPU_DESTINATION_COLOUR;
    case GL_ONE_MINUS_DST_COLOR: return GPU_ONE_MINUS_DESTINATION_COLOUR;
    case GL_SRC_ALPHA_SATURATE: return GPU_SOURCE_ALPHA_SATURATED;
    default: wrong(GL_INVALID_ENUM); return GPU_ONE;
    }
}

static gpu_operation operation(GLenum mode)
{
    if (mode == GL_FUNC_SUBTRACT) return GPU_SUBTRACTS;
    if (mode == GL_FUNC_REVERSE_SUBTRACT) return GPU_SUBTRACTS_THE_OTHER;
    if (mode != GL_FUNC_ADD) wrong(GL_INVALID_ENUM);
    return GPU_ADDS;
}

void glBlendFuncSeparate(GLenum source_colour, GLenum destination_colour, GLenum source_alpha, GLenum destination_alpha)
{
    gl.blend.source = factor(source_colour);
    gl.blend.destination = factor(destination_colour);
    gl.blend.source_alpha = factor(source_alpha);
    gl.blend.destination_alpha = factor(destination_alpha);
}

void glBlendFunc(GLenum source, GLenum destination) { glBlendFuncSeparate(source, destination, source, destination); }

void glBlendEquationSeparate(GLenum colour, GLenum alpha)
{
    gl.blend.operation = operation(colour);
    gl.blend.operation_alpha = operation(alpha);
}

void glBlendEquation(GLenum mode) { glBlendEquationSeparate(mode, mode); }

/* All of them or none: rlgl.h can also ask for some, which nothing here does. */
void glColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha) { gl.writes_colour = red || green || blue || alpha; }
void glCullFace(GLenum face) { gl.culled = face; }
void glDepthFunc(GLenum passes) { gl.passes = passes; }
void glDepthMask(GLboolean writes) { gl.writes_depth = writes; }
void glFrontFace(GLenum turning) { gl.clockwise = turning == GL_CW; }
void glLineWidth(GLfloat width) { (void)width; }
void glScissor(GLint x, GLint y, GLsizei width, GLsizei height) { memcpy(gl.scissor, (int[]){ x, y, width, height }, sizeof gl.scissor); }
void glViewport(GLint x, GLint y, GLsizei width, GLsizei height) { memcpy(gl.viewport, (int[]){ x, y, width, height }, sizeof gl.viewport); }
void glClearColor(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha) { memcpy(gl.clear, (float[]){ red, green, blue, alpha }, sizeof gl.clear); }
void glClearDepthf(GLfloat depth) { gl.far = depth; }

void glPixelStorei(GLenum what, GLint value)
{
    if (value != 1 && value != 2 && value != 4 && value != 8) wrong(GL_INVALID_VALUE);
    else if (what == GL_UNPACK_ALIGNMENT) gl.alignment = value;
}

GLenum glGetError(void)
{
    const GLenum error = gl.error;
    gl.error = GL_NO_ERROR;
    return error;
}

void glGetFloatv(GLenum what, GLfloat *value) { (void)what, *value = 1; }          /* raylib asks how anisotropic a filter can be: it can't. */

void glGetIntegerv(GLenum what, GLint *value)
{
    switch (what) {
    case GL_FRAMEBUFFER_BINDING: *value = (GLint)gl.framebuffer; break;
    case GL_MAX_TEXTURE_SIZE: *value = LARGEST; break;
    default: *value = 0;
    }
}

const GLubyte *glGetString(GLenum what)
{
    switch (what) {
    case GL_VENDOR: return (const GLubyte *)"llm-Whalies";
    case GL_RENDERER: return (const GLubyte *)gpu_name();
    case GL_VERSION: return (const GLubyte *)"OpenGL ES 2.0, as far as raylib takes it";
    case GL_SHADING_LANGUAGE_VERSION: return (const GLubyte *)"none";
    /* rlgl cuts the last character off, and then the last name. */
    case GL_EXTENSIONS: return (const GLubyte *)"GL_OES_texture_npot GL_OES_depth24 . ";
    default: wrong(GL_INVALID_ENUM); return (const GLubyte *)"";
    }
}

/* ---- drawing ---- */

/* What is drawn of the target: all of it, or what the scissor leaves. False if that is nothing. */
static bool find_scissor(int box[4])
{
    int width, height, right, top;
    size_of_target(&width, &height);
    memcpy(box, gl.scissors ? gl.scissor : (int[]){ 0, 0, width, height }, 4 * sizeof *box);
    right = box[0] + box[2] < width ? box[0] + box[2] : width;
    top = box[1] + box[3] < height ? box[1] + box[3] : height;
    if (box[0] < 0) box[0] = 0;
    if (box[1] < 0) box[1] = 0;
    box[2] = right - box[0];
    box[3] = top - box[1];
    return box[2] > 0 && box[3] > 0;
}

static gpu_test test(GLenum passes) { return passes >= GL_NEVER && passes <= GL_ALWAYS ? (gpu_test)(passes - GL_NEVER) : GPU_ALWAYS; }
static gpu_edge edge(GLint wrap) { return wrap == GL_CLAMP_TO_EDGE ? GPU_STAYS : wrap == GL_MIRRORED_REPEAT ? GPU_MIRRORS : GPU_REPEATS; }

static void draw(GLenum shape, int first, int count, size_t end, gpu_place indices)
{
    const program *p = named(&programs, gl.program);
    const texture *t = p ? named(&textures, gl.units[p->unit]) : NULL;
    gpu_draw d = { .first = first, .count = count, .indices = indices, .viewport = { gl.viewport[0], gl.viewport[1], gl.viewport[2], gl.viewport[3] } };
    if (!p || !p->good) {
        wrong(GL_INVALID_OPERATION);
        return;
    }
    if (count < 1 || gl.viewport[2] < 1 || gl.viewport[3] < 1 || !find_scissor(d.scissor) || !begin()) return;
    if (!find_attribute(POSITION, 3, GL_FLOAT, end, &d.positions) || !find_attribute(TEXCOORD, 2, GL_FLOAT, end, &d.texcoords)
        || !find_attribute(COLOUR, 4, GL_UNSIGNED_BYTE, end, &d.colours)) {
        wrong(GL_INVALID_OPERATION);
        return;
    }
    d.shape = shape == GL_LINES ? GPU_LINES : shape == GL_TRIANGLE_STRIP ? GPU_TRIANGLE_STRIP : GPU_TRIANGLES;
    memcpy(d.texcoord, gl.attributes[TEXCOORD].same, sizeof d.texcoord);
    memcpy(d.colour, gl.attributes[COLOUR].same, sizeof d.colour);
    memcpy(d.transform, p->mvp, sizeof d.transform);
    memcpy(d.tint, p->tint, sizeof d.tint);
    if (t && t->gpu) {
        d.texture = t->gpu;
        d.smooth = t->larger == GL_LINEAR;
        d.smooth_smaller = t->smaller == GL_LINEAR || t->smaller == GL_LINEAR_MIPMAP_NEAREST || t->smaller == GL_LINEAR_MIPMAP_LINEAR;
        d.smooth_between = t->smaller == GL_NEAREST_MIPMAP_LINEAR || t->smaller == GL_LINEAR_MIPMAP_LINEAR;
        d.sizes = t->sizes && t->smaller != GL_NEAREST && t->smaller != GL_LINEAR;
        d.edge_x = edge(t->edge_x);
        d.edge_y = edge(t->edge_y);
    } else {                                       /* Without a texture everything is black. */
        d.texture = gl.white;
        d.tint[0] = d.tint[1] = d.tint[2] = 0;
    }
    d.blend = gl.blends ? gl.blend : (gpu_blend){ GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO, GPU_ADDS, GPU_ADDS };
    d.writes_colour = gl.writes_colour;
    d.writes_depth = gl.tests && gl.writes_depth;
    d.depth = gl.tests ? test(gl.passes) : GPU_ALWAYS;
    d.culls = gl.culls && gl.culled != GL_FRONT_AND_BACK;
    d.culls_front = gl.culled == GL_FRONT;
    d.clockwise = gl.clockwise;
    if (gl.culls && gl.culled == GL_FRONT_AND_BACK && shape != GL_LINES) return;
    if (d.texture) gpu_add(&d);
}

/* There has to be something that is drawn in one colour, for clearing a part, and in place of a texture that there isn't. */
static bool find_white(void)
{
    gpu_place place;
    uint8_t *pixel;
    if (gl.white) return true;
    if (!(gl.white = gpu_texture_new(1, 1, false)) || !(pixel = gpu_memory(4, &place))) return false;
    memset(pixel, 255, 4);
    gpu_texture_write(gl.white, 0, 0, 1, 1, place);
    return true;
}

void glDrawArrays(GLenum shape, GLint first, GLsizei count)
{
    if (first < 0 || count < 0 || !find_white()) wrong(GL_INVALID_VALUE);
    else draw(shape, first, count, (size_t)first + (size_t)count, (gpu_place){ NULL, 0 });
}

void glDrawElements(GLenum shape, GLsizei count, GLenum type, const void *offset)
{
    buffer *b = named(&buffers, gl.elements);
    const size_t from = (size_t)offset, size = (size_t)(count > 0 ? count : 0) * 2;
    size_t end = 0;
    gpu_place place;
    if (!b || type != GL_UNSIGNED_SHORT || from % 4 || from + size > b->size || !find_white()) {
        wrong(GL_INVALID_OPERATION);
        return;
    }
    for (size_t i = 0; i < size; i += 2) {
        uint16_t index;
        memcpy(&index, b->bytes + from + i, 2);
        if (index >= end) end = (size_t)index + 1;
    }
    place = bytes_for_gpu(b, from + size);
    place.offset += from;
    if (place.buffer) draw(shape, 0, count, end, place);
}

/* What the scissor leaves is filled, which is drawing. */
static void clear_part(bool colour, bool depth)
{
    const float z = gl.far * 2 - 1, corners[12] = { -1, -1, z, 1, -1, z, -1, 1, z, 1, 1, z };
    gpu_draw d = {
        .shape = GPU_TRIANGLE_STRIP, .count = 4, .transform = { [0] = 1, [5] = 1, [10] = 1, [15] = 1 }, .tint = { 1, 1, 1, 1 }, .texture = gl.white,
        .blend = { GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO, GPU_ADDS, GPU_ADDS }, .writes_colour = colour, .writes_depth = depth, .depth = GPU_ALWAYS,
    };
    void *to;
    if (!find_white() || !find_scissor(d.scissor) || !begin() || !(to = gpu_memory(sizeof corners, &d.positions))) return;
    d.texture = gl.white;
    memcpy(to, corners, sizeof corners);
    memcpy(d.colour, gl.clear, sizeof d.colour);
    size_of_target(&d.viewport[2], &d.viewport[3]);
    gpu_add(&d);
}

void glClear(GLbitfield what)
{
    const bool colour = what & GL_COLOR_BUFFER_BIT && gl.writes_colour, depth = what & GL_DEPTH_BUFFER_BIT && gl.writes_depth;
    int width, height, box[4];
    size_of_target(&width, &height);
    if (gl.scissors && find_scissor(box) && (box[2] < width || box[3] < height)) clear_part(colour, depth);
    else if (!gl.scissors || find_scissor(box)) {
        if (colour) memcpy(gl.cleared, gl.clear, sizeof gl.cleared);
        if (depth) gl.cleared_far = gl.far;
        gl.begun = false;
        gl.clears_colour |= colour;
        gl.clears_depth |= depth;
    }
}

void glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void *pixels)
{
    const framebuffer *f = named(&framebuffers, gl.framebuffer);
    const texture *t = f ? named(&textures, f->colour) : NULL;
    int wide, high;
    size_of_target(&wide, &high);
    if (format != GL_RGBA || type != GL_UNSIGNED_BYTE) wrong(GL_INVALID_ENUM);
    else if (x < 0 || y < 0 || width < 1 || height < 1 || x + width > wide || y + height > high) wrong(GL_INVALID_VALUE);
    else {
        if (gl.clears_colour || gl.clears_depth) begin();
        gpu_read(t ? t->gpu : NULL, x, y, width, height, pixels);
    }
}
