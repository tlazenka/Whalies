/*
 * What the files of Ada's machine have in common, and nobody else needs (see engine.h).
 */
#ifndef ADA_ENGINE_INSIDE_H
#define ADA_ENGINE_INSIDE_H

#include "engine.h"

/* Text that is cut off where there is no more room for it, and counted all the same, as snprintf does */
typedef struct { char *text; size_t size, n; } pen;

#if defined __GNUC__
__attribute__((format(printf, 2, 3)))
#endif
void pen_write(pen *to, const char *format, ...);

/* Calculating with 64 bits. These return false if the result doesn't fit, or if there is none. */
bool number_add(int64_t x, int64_t y, int64_t *n);
bool number_subtract(int64_t x, int64_t y, int64_t *n);
bool number_multiply(int64_t x, int64_t y, int64_t *n);
bool number_divide(int64_t x, int64_t y, int64_t *n);
bool number_rem(int64_t x, int64_t y, int64_t *n);
bool number_mod(int64_t x, int64_t y, int64_t *n);

/* Remembers the name that is most like a word, if it is one of its beginnings or not too far from it. `distance` is SIZE_MAX at first. */
void consider(const char *word, const char *name, const char **best, size_t *distance);

/* The first two types */
enum { NUMBER, TRUTH };

/* A subprogram captures, takes and leaves at most so many things each, and in a type there is at most so much in one another. */
enum { MUCH = 100 };

/* Makes room for so many more types and layers, so that the ones below find some. False: there is no memory. */
bool types_room(engine_program *p, int more);

int type_of(engine_program *p, char letter, int of, int takes, int leaves);
int type_of_closure(engine_program *p, const engine_subprogram *subprogram);

/* A thing on top of a layer, and all that is on another one */
int layer_with(engine_program *p, int under, int type);
int layer_with_all(engine_program *p, int under, int layer);

void write_type(pen *to, const engine_program *p, int type);
void write_layer(pen *to, const engine_program *p, int layer);

#endif
