/*
 * What a platform has to do for the OpenGL ES 2 of gles.c, which itself has no such calls.
 */
#ifndef WHALEY_GLES_H
#define WHALEY_GLES_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The screen has so many pixels from now on, and nothing on it. With `samples` over 1 edges are smooth. False if there is no GPU. */
bool gles_screen(int width, int height, int samples);
/* What has been drawn on it is seen. */
void gles_show(void);

#ifdef __cplusplus
}
#endif

#endif
