/*
 * The two who teach here, as a desk can show them: in black dots, each as large as those of the backdrop, and with nothing between black
 * and white. That is done anew for every size, so that a dot always is a dot.
 *
 * The paintings that Ada asks about aren't shown like this. They have their colours.
 */
#ifndef ADA_PORTRAIT_H
#define ADA_PORTRAIT_H

#include <stdbool.h>

#include "raylib.h"

typedef enum { PORTRAIT_ADA, PORTRAIT_OTHER, PORTRAITS } sitter;

/* A picture in greys, as PNG. The parts of a painting can be shown for themselves. A photograph is shown as whoever took it wanted it. */
bool portrait_open(sitter who, const unsigned char *png, int size, bool whole);
void portrait_close(void);
bool portrait_there(sitter who);
float portrait_shape(sitter who);                  /* the width of all of it, divided by its height */

/* It fills this rectangle from the top left on, to the last dot that fits. If only a part of it does, that is head and shoulders. */
void draw_portrait(sitter who, Rectangle r, float zoom, Color ink);

#endif
