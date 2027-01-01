/*
 * Trial -- A swimmer has to eat, to breathe, and to get to the goal.
 *
 * SlopBlaster's schema wrote this from tests/trial/Trial.scala.  To change it, change that, and run
 * "make gen".
 */
#ifndef TRIAL_H
#define TRIAL_H

#include "slop.h"

/* The kinds of lines in the log: the clock, which is not written down, what is sent to the game, what the game tells
 * itself, and a row that gets to another state, which is the BECAME of its table and the number of the state. */
enum {
	TRIAL_TICK, /* A tick of the clock. */
	TRIAL_LEFT, /* Swim a cell to the left. */
	TRIAL_RIGHT, /* Swim a cell to the right. */
	TRIAL_UP, /* Swim a cell up. */
	TRIAL_DOWN, /* Swim a cell down. */
	TRIAL_STING, /* A thorn has got to a swimmer. */
	TRIAL_BITE, /* A swimmer has got to this food. */
	TRIAL_ATE, /* A swimmer has eaten. */
	TRIAL_WELCOME, /* A swimmer that has eaten enough is where the goal is. */
	TRIAL_REUNITE, /* The swimmer is there. */
	TRIAL_NIP, /* A trap has got to this swimmer. */
	TRIAL_NIPPED, /* This trap has got to a swimmer. */
	TRIAL_CHASE, /* A swimmer has got to this trap. */
	TRIAL_BECAME_FOOD, /* adrift, eaten */
	TRIAL_BECAME_GOAL = TRIAL_BECAME_FOOD + 2, /* waiting, reached */
	TRIAL_BECAME_THORN = TRIAL_BECAME_GOAL + 2, /* rising, sinking */
	TRIAL_BECAME_TRAP = TRIAL_BECAME_THORN + 2, /* resting, snapping, nipping, gone */
	TRIAL_BECAME_SWIMMER = TRIAL_BECAME_TRAP + 4, /* swimming, stung, drowned, home */
	TRIAL_CHANGES = TRIAL_BECAME_SWIMMER + 4, /* what is changed from outside: 45 kinds, which are found by their names */
	TRIAL_ADJUSTS = TRIAL_CHANGES + 45, /* what the game tunes because of its log: 2 kinds, in the order in which it looks at them */
	TRIAL_KINDS = TRIAL_ADJUSTS + 2
};

/* The boxes: what is seen of a row, where it hits, and where it can be hurt.  Each of these is where the table of
 * boxes has the first of them, and one with states has a box for every state, in their order.  A cell has
 * TRIAL_CELL parts.  A box that lies inside what is seen keeps TRIAL_GRACE of them away from its edges, and is no
 * more than one part in TRIAL_HURT_IN of what is seen where the player can be hurt, and one in TRIAL_HIT_IN where
 * what is against the player hits. */
enum {
	TRIAL_BOX_FOOD_BODY = 0,
	TRIAL_BOX_FOOD_HURT = 1,
	TRIAL_BOX_GOAL_BODY = 3,
	TRIAL_BOX_GOAL_HURT = 4,
	TRIAL_BOX_THORN_BODY = 6,
	TRIAL_BOX_THORN_HIT = 7,
	TRIAL_BOX_TRAP_BODY = 9,
	TRIAL_BOX_TRAP_HIT = 10,
	TRIAL_BOX_TRAP_HURT = 14,
	TRIAL_BOX_SWIMMER_BODY = 18,
	TRIAL_BOX_SWIMMER_HIT = 19,
	TRIAL_BOX_SWIMMER_HURT = 23,
	TRIAL_BOXES = 27,
	TRIAL_CELL = 16,
	TRIAL_GRACE = 2,
	TRIAL_HURT_IN = 4,
	TRIAL_HIT_IN = 2
};

/* A cell at the surface, where a swimmer can breathe */
typedef struct {
	int64_t id;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} trial_air;

/* A cell of rock, which nothing gets through */
typedef struct {
	int64_t id;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} trial_wall;

/* Something to eat */
enum { TRIAL_FOOD_ADRIFT, TRIAL_FOOD_EATEN };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} trial_food;

/* Where the swimmer has to get to, once it has eaten */
enum { TRIAL_GOAL_WAITING, TRIAL_GOAL_REACHED };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} trial_goal;

/* A thorn, which goes up and down, and stings */
enum { TRIAL_THORN_RISING, TRIAL_THORN_SINKING };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
	int64_t next; /* the tick of its next move */
} trial_thorn;

/* A trap on its ledge, which snaps for a while, and then rests */
enum { TRIAL_TRAP_RESTING, TRIAL_TRAP_SNAPPING, TRIAL_TRAP_NIPPING, TRIAL_TRAP_GONE };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
	int64_t next; /* the tick in which it begins to rest, or to snap again */
} trial_trap;

/* The swimmer that somebody plays */
enum { TRIAL_SWIMMER_SWIMMING, TRIAL_SWIMMER_STUNG, TRIAL_SWIMMER_DROWNED, TRIAL_SWIMMER_HOME };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
	int64_t air; /* the tick of its last breath */
	int64_t sink; /* the tick in which it sinks by a cell, if nobody does anything */
	int64_t eaten; /* so much food it has eaten */
} trial_swimmer;

/* All of it */
typedef struct {
	int64_t now; /* the tick that is being played */
	struct {
		int64_t sink_every; /* ticks until a swimmer that does nothing is one cell deeper */
		int64_t breath; /* ticks that a swimmer can stay away from the air */
		int64_t drift_every; /* ticks from one cell of a thorn's way to the next */
		int64_t hunger; /* food that a swimmer has to eat before it can get to the goal */
		int64_t snap_every; /* ticks that a trap snaps for, and then rests for */
		int64_t fright; /* ticks of air that a nip costs a swimmer */
		int64_t ease; /* ticks of air more that a swimmer has for each time that the game was gone back to */
		int64_t calm; /* ticks of air less that a nip costs for each nip of the last minute */
	} tune;
	struct {
		int64_t breath;
		int64_t fright;
	} adds; /* what the game adds to these because of its log: they come to the two together */
	int64_t nair;
	trial_air *air;
	bool air_changed;
	int64_t nwall;
	trial_wall *wall;
	bool wall_changed;
	int64_t nfood;
	trial_food *food;
	bool food_changed;
	int64_t ngoal;
	trial_goal *goal;
	bool goal_changed;
	int64_t nthorn;
	trial_thorn *thorn;
	bool thorn_changed;
	int64_t ntrap;
	trial_trap *trap;
	bool trap_changed;
	int64_t nswimmer;
	trial_swimmer *swimmer;
	bool swimmer_changed;
	int64_t nbox;
	slop_box *box;
	bool box_changed;
} trial_world;

extern const slop_game trial_game;

#endif
