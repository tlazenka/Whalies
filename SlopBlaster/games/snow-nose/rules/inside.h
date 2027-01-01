/*
 * What the files of the rules have in common, and nobody else needs.
 */
#ifndef SNOW_NOSE_INSIDE_H
#define SNOW_NOSE_INSIDE_H

#include "rules.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { HALF = 7, P_TALL = 31, T_TALL = 16 };       /* a box reaches so far from its middle; how tall the two are */
enum { WALL = 0x40 };                              /* higher than anything, in levels */
enum { WAYS = SN_UP | SN_DOWN | SN_LEFT | SN_RIGHT, ACTS = SN_ACT | SN_ACT2 };
enum { MARK_FRAMES = 72, BORN = 61, DROP = 18, UP_ONE = 28, MOMENT = 22 };
enum { SHARE = 2000 };                             /* passes that are tried in every tick while a way is sought */

typedef struct { int x0, x1, y0, y1; } box;

/* ---- play.c ---- */

static inline int larger(int a, int b) { return a > b ? a : b; }
static inline int smaller(int a, int b) { return a < b ? a : b; }

int high(const sn_game *g, int cx, int cy);        /* how high a cell stands against whoever walks at it, in levels */
int floor_at(const sn_game *g, int cx, int cy);
box box_of(int x, int y);
bool meet(box a, box b);
bool toy_solid(const sn_game *g);
bool reachable(const sn_game *g);
int ground(const sn_game *g);                      /* the floor of the cell under his middle */
bool is_free(const sn_game *g);                    /* he stands, and his mouth is his own */
void begin_mark(sn_game *g, int x, int y);

void tried(sn_game *g, int pad);                   /* a pass that nobody hears, on a game that will be brought back */
void emit(sn_game *g, int sound);

/* ---- finger.c ---- */

int finger_stage(sn_game *g, int pad);
bool at_mat(const sn_game *g, bool exact);         /* he stands before the door as one who calls there */
bool at_door(const sn_game *g);                    /* his middle is in one of the door's own cells */
bool beside_plant(const sn_game *g, const sn_wish *wish);
sn_wish mat_of(const sn_game *g, int what);
void dismiss(sn_game *g);
bool same_wish(const sn_wish *a, const sn_wish *b);
float hyp(double a, double b);
static inline float single(double x) { return (float)x; }

/* ---- search.c ---- */

sn_search *new_search(void);
sn_search *copy_of_search(const sn_search *from);
void end_search(sn_search *d);
void no_search(sn_game *g);                        /* nothing has ever been sought */
int search(sn_game *g, sn_wish wish, int most, sn_way *way);
void search_from(sn_game *g, const uint8_t *pads, int n);      /* what is sought from now on begins when these have been given */
bool holds(sn_game *g, sn_way *way, bool fresh);   /* the way is played through from the game as it is */
void look_about_counts(sn_game *g);

/* ---- time.c ---- */

enum { GOES_ON, HELD, WOUND, TAKEN_UP, LET_GO };   /* what the stage of time says of a frame */
int time_stage(sn_game *g, const sn_glass *glass);
void time_held(sn_game *g, int what, bool was_held, bool full);
void keep_moment(sn_game *g, double seconds, bool full);
void no_time(sn_game *g);
bool copy_time(sn_time *to, const sn_time *from);
void keep_place(sn_game *g);
void keep_home(sn_game *g);
void reached(sn_game *g);

#endif
