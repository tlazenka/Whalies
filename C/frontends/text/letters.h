/*
 * The game in letters: # a wall, = ground, $ a coin, ^ a flame, O the goal,
 * a bubble as large as it is, a whale with a face, and what is written in the
 * game as it is written.  They are the letters of `whaley observe`.
 */
#ifndef WHALEY_LETTERS_H
#define WHALEY_LETTERS_H

#include "whaley.h"

/* Which part of the game's screen is where on the terminal's.  If that is too low for all of it, the bar stays at the top, and
 * the rest shows what is around the whale. */
typedef struct {
	int cols, rows;                /* the characters it takes, from the top left */
	double width, height;          /* points in a character */
	int bar;                       /* so many rows for the bar */
	double skipped;                /* points under the bar that are not shown */
} viewport;

double viewport_y(const viewport *v, double row);        /* the point at the upper edge of a row, from the top of the game's screen */

void letters_draw(whaley *g, const viewport *v);
void letters_write(whaley *g, const viewport *v);        /* only what is written in the game's small font, over a picture */

#endif
