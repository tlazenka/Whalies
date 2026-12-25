/*
 * The draw list as a picture, a pixel to a point, without a graphics library:
 * what the window shows, for a front end that has only text to show it with.
 */
#ifndef WHALEY_PICTURE_H
#define WHALEY_PICTURE_H

#include <stdbool.h>

#include "whaley_look.h"

bool picture_open(const char *resources, int width, int height);       /* false if the game's images are not there */
void picture_close(void);
void picture_paint(const whaley_draw *list, int n, bool writing);       /* with what is written in the game's small font, or without */

/* The part of it from (x, y) on, w x h points with the origin at the top left, as cols x rows pixels: r, g, b of each.
 * What lies beside the picture is black. */
void picture_shrink(double x, double y, double w, double h, int cols, int rows, unsigned char *rgb);

#endif
