/*
 * Type, set by the baseline: with the widths that the fonts have, to a fraction of a pixel, and with their kerning.
 *
 * raylib's own DrawTextEx rounds every width to a pixel, which shows in a program that is made of text. This has the
 * glyphs made by the same stb_truetype that raylib brings, each at the third of a pixel where it stands, and keeps them
 * in one texture.
 */
#ifndef ADA_TYPE_H
#define ADA_TYPE_H

#include <stdbool.h>

#include "raylib.h"

/* The faces of the games' titles follow the order of `lettering` in look.h. */
typedef enum { FACE_TEXT, FACE_BOLD, FACE_CODE, FACE_SIGNS, FACE_GLYPHIC, FACE_BRUSH, FACE_POSTER, FACE_REGENCY, FACE_HIGHWAY, FACE_STADIUM, FACE_LABEL, FACE_PLAIN, FACE_PLAIN_BOLD, FACE_STAR, FACES } face;

bool type_open(void);
void type_close(void);
void type_zoom(float pixels);                      /* so many pixels are a point of the layout */
void type_quiet(bool quiet);                       /* measures, and draws nothing */

/* On a desk everything is set in one font, "Xerox Star" by Saphina, whatever face is asked for. That one consists of dots, and a dot is a
 * whole number of pixels. So there are only some sizes, and nearly everything is in the same. What is in FACE_BOLD, or between two `, has
 * every dot twice, side by side. */
void type_star(bool on);
bool type_is_star(void);
/* Where windows have tabs everything is set in Arimo, a plain font. It looks larger than the other faces, and so it is set smaller.
 * FACE_CODE stays what it is. */
void type_plain(bool on);
float type_less(face f, float em);                 /* the next size that is smaller, or 0 if there is none */
void type_tight(bool on);                          /* one dot less between the letters, for a name that has no other way to fit */

/* `n` is the bytes of the text, or -1 for all of it. Sizes are in ems, and y is the baseline. In FACE_TEXT, what is
 * between two ` is set in FACE_CODE, and the ` are not seen. */
float type_width(face f, float em, const char *s, int n);
float type_draw(face f, float em, const char *s, int n, float x, float y, Color c);       /* returns where it ends */
float type_cap(face f, float em);                  /* the height of a capital */
bool type_has(face f, int codepoint);              /* This letter is in the font that such a text is set in. */
int type_fit(face f, float em, const char *s, int n, float width);     /* so many bytes of it fit */

/* A text as lines of a width, broken between words, and at every \n */
typedef struct { int at, n; } line;
int type_lines(face f, float em, const char *s, float width, line *lines, int cap);
/* The same, drawn, with the top of the first line at y. Returns the height that it takes. `most` lines, or 0 for all;
 * if there are more, the last ends with an ellipsis. */
float type_block(face f, float em, const char *s, float x, float y, float width, float leading, int most, Color c);
float type_block_height(face f, float em, const char *s, float width, float leading, int most);

int type_next(const char *s, int *codepoint);      /* the bytes of the next letter */

/* Told of every text that is drawn, with its box in points: for tests, which touch what they read. NULL for nobody. */
void type_watch(void (*seen)(const char *s, int n, float x, float y, float w, float h));

#endif
