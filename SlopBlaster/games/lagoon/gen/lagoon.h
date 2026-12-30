/*
 * Lagoon -- A gray whale calf has to eat, to breathe, and to find its mother.
 *
 * SlopBlaster's schema wrote this from games/lagoon/Lagoon.scala.  To change it, change that, and run
 * "make gen".
 */
#ifndef LAGOON_H
#define LAGOON_H

#include "slop.h"

/* The kinds of lines in the log: the clock, which is not written down, what is sent to the game, what the game tells
 * itself, and a row that gets to another state, which is the BECAME of its table and the number of the state. */
enum {
	LAGOON_TICK, /* A tick of the clock. */
	LAGOON_LEFT, /* Swim a cell to the left. */
	LAGOON_RIGHT, /* Swim a cell to the right. */
	LAGOON_UP, /* Swim a cell up. */
	LAGOON_DOWN, /* Swim a cell down. */
	LAGOON_STING, /* A jellyfish has got to a calf. */
	LAGOON_BITE, /* A calf has got to this krill. */
	LAGOON_ATE, /* A calf has eaten. */
	LAGOON_WELCOME, /* A calf that has eaten enough is where its mother is. */
	LAGOON_REUNITE, /* Her calf is back. */
	LAGOON_NIP, /* A crab has got to this calf. */
	LAGOON_NIPPED, /* This crab has got to a calf. */
	LAGOON_CHASE, /* A calf has got to this crab. */
	LAGOON_BECAME_KRILL, /* adrift, eaten */
	LAGOON_BECAME_MOTHER = LAGOON_BECAME_KRILL + 2, /* waiting, together */
	LAGOON_BECAME_JELLY = LAGOON_BECAME_MOTHER + 2, /* rising, sinking */
	LAGOON_BECAME_CRAB = LAGOON_BECAME_JELLY + 2, /* resting, snapping, nipping, gone */
	LAGOON_BECAME_CALF = LAGOON_BECAME_CRAB + 4, /* swimming, stung, drowned, home */
	LAGOON_CHANGES = LAGOON_BECAME_CALF + 4, /* what is changed from outside: 45 kinds, which are found by their names */
	LAGOON_ADJUSTS = LAGOON_CHANGES + 45, /* what the game tunes because of its log: 2 kinds, in the order in which it looks at them */
	LAGOON_KINDS = LAGOON_ADJUSTS + 2
};

/* The boxes: what is seen of a row, where it hits, and where it can be hurt.  Each of these is where the table of
 * boxes has the first of them, and one with states has a box for every state, in their order.  A cell has
 * LAGOON_CELL parts.  A box that lies inside what is seen keeps LAGOON_GRACE of them away from its edges, and is no
 * more than one part in LAGOON_HURT_IN of what is seen where the player can be hurt, and one in LAGOON_HIT_IN where
 * what is against the player hits. */
enum {
	LAGOON_BOX_KRILL_BODY = 0,
	LAGOON_BOX_KRILL_HURT = 1,
	LAGOON_BOX_MOTHER_BODY = 3,
	LAGOON_BOX_MOTHER_HURT = 4,
	LAGOON_BOX_JELLY_BODY = 6,
	LAGOON_BOX_JELLY_HIT = 7,
	LAGOON_BOX_CRAB_BODY = 9,
	LAGOON_BOX_CRAB_HIT = 10,
	LAGOON_BOX_CRAB_HURT = 14,
	LAGOON_BOX_CALF_BODY = 18,
	LAGOON_BOX_CALF_HIT = 19,
	LAGOON_BOX_CALF_HURT = 23,
	LAGOON_BOXES = 27,
	LAGOON_CELL = 16,
	LAGOON_GRACE = 2,
	LAGOON_HURT_IN = 4,
	LAGOON_HIT_IN = 2
};

/* A cell at the surface, where a calf can breathe */
typedef struct {
	int64_t id;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} lagoon_air;

/* A cell of rock, which nothing gets through */
typedef struct {
	int64_t id;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} lagoon_wall;

/* Something to eat */
enum { LAGOON_KRILL_ADRIFT, LAGOON_KRILL_EATEN };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} lagoon_krill;

/* Where the calf has to get to, once it has eaten */
enum { LAGOON_MOTHER_WAITING, LAGOON_MOTHER_TOGETHER };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} lagoon_mother;

/* A jellyfish, which goes up and down, and stings */
enum { LAGOON_JELLY_RISING, LAGOON_JELLY_SINKING };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
	int64_t next; /* the tick of its next move */
} lagoon_jelly;

/* A crab on its ledge, which snaps for a while, and then rests */
enum { LAGOON_CRAB_RESTING, LAGOON_CRAB_SNAPPING, LAGOON_CRAB_NIPPING, LAGOON_CRAB_GONE };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
	int64_t next; /* the tick in which it begins to rest, or to snap again */
} lagoon_crab;

/* The gray whale calf that somebody plays */
enum { LAGOON_CALF_SWIMMING, LAGOON_CALF_STUNG, LAGOON_CALF_DROWNED, LAGOON_CALF_HOME };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
	int64_t air; /* the tick of its last breath */
	int64_t sink; /* the tick in which it sinks by a cell, if nobody does anything */
	int64_t eaten; /* so much krill it has eaten */
} lagoon_calf;

/* All of it */
typedef struct {
	int64_t now; /* the tick that is being played */
	struct {
		int64_t sink_every; /* ticks until a calf that does nothing is one cell deeper */
		int64_t breath; /* ticks that a calf can stay away from the air */
		int64_t drift_every; /* ticks from one cell of a jellyfish's way to the next */
		int64_t hunger; /* krill that a calf has to eat before its mother takes it along */
		int64_t snap_every; /* ticks that a crab snaps for, and then rests for */
		int64_t fright; /* ticks of air that a nip costs a calf */
		int64_t ease; /* ticks of air more that a calf has for each time that the game was gone back to */
		int64_t calm; /* ticks of air less that a nip costs for each nip of the last minute */
	} tune;
	struct {
		int64_t breath;
		int64_t fright;
	} adds; /* what the game adds to these because of its log: they come to the two together */
	int64_t nair;
	lagoon_air *air;
	bool air_changed;
	int64_t nwall;
	lagoon_wall *wall;
	bool wall_changed;
	int64_t nkrill;
	lagoon_krill *krill;
	bool krill_changed;
	int64_t nmother;
	lagoon_mother *mother;
	bool mother_changed;
	int64_t njelly;
	lagoon_jelly *jelly;
	bool jelly_changed;
	int64_t ncrab;
	lagoon_crab *crab;
	bool crab_changed;
	int64_t ncalf;
	lagoon_calf *calf;
	bool calf_changed;
	int64_t nbox;
	slop_box *box;
	bool box_changed;
} lagoon_world;

extern const slop_game lagoon_game;

#endif
