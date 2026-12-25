/*
 * Whaley -- the look of 2026.
 *
 * The same game with today's pictures: new tiles, flames that dance, a spout,
 * a whale whose face says what it thinks of all this, and the water that
 * trails from its jumps.  None of it is the game's business.  The core plays
 * the game of 2010 and lists what that one drew; this looks on
 * (whaley_level_views) and hands out the list as it looks today:
 *
 *     whaley_look *look = whaley_look_create();
 *     after whaley_create() and after every whaley_vsync():
 *         whaley_look_watch(look, g);
 *     to draw:
 *         whaley_look_draw_list(look, g, &n)      in place of whaley_draw_list(g, &n)
 *
 * The list is drawn the way the core's is.  Its textures are numbered on from
 * the core's: ask whaley_look_texture_file() for all of them.
 */
#ifndef WHALEY_LOOK_H
#define WHALEY_LOOK_H

#include "whaley.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct whaley_look whaley_look;

whaley_look *whaley_look_create(void);
void whaley_look_destroy(whaley_look *look);

/* For players who have asked their system for less motion: the flames stand
 * still and nothing trails from the whale.  Off at first. */
void whaley_look_set_reduced_motion(whaley_look *look, int on);

void whaley_look_watch(whaley_look *look, whaley *g);

/* Good until the next call for this look, or the next that draws a frame of g. */
const whaley_draw *whaley_look_draw_list(whaley_look *look, const whaley *g, int *count);

int whaley_look_texture_count(void);
const char *whaley_look_texture_file(int texture);
/* 1 for the images cocos2d (or the look) draws pixel by pixel: tiles and the
 * sheets of faces, whose cells touch.  All others are smoothed. */
int whaley_look_texture_unsmoothed(int texture);

#ifdef __cplusplus
}
#endif

#endif
