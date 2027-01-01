/*
 * Snow Nose -- Whaley is on an island in a pond, with a toy on his back. Across the water is a door.
 *
 * SlopBlaster's schema wrote this from games/snow-nose/SnowNose.scala.  To change it, change that, and run
 * "make gen".
 */
#ifndef SNOW_NOSE_H
#define SNOW_NOSE_H

#include "slop.h"

/* The kinds of lines in the log: the clock, which is not written down, what is sent to the game, what the game tells
 * itself, and a row that gets to another state, which is the BECAME of its table and the number of the state. */
enum {
	SNOW_NOSE_TICK, /* A tick of the clock. */
	SNOW_NOSE_START, /* The game begins. */
	SNOW_NOSE_LOOK, /* Whaley looks around. */
	SNOW_NOSE_INVENTORY, /* What does Whaley carry? */
	SNOW_NOSE_NORTH, /* Whaley goes north. */
	SNOW_NOSE_EAST, /* Whaley goes east. */
	SNOW_NOSE_SOUTH, /* Whaley goes south. */
	SNOW_NOSE_WEST, /* Whaley goes west. */
	SNOW_NOSE_TAKE, /* Whaley takes the toy. */
	SNOW_NOSE_STAND, /* Whaley stands on the toy. */
	SNOW_NOSE_MARK, /* Whaley marks this plant, or the one that is there if none is named. */
	SNOW_NOSE_CALL, /* Whaley calls. */
	SNOW_NOSE_WAIT, /* Time passes. */
	SNOW_NOSE_TELLS, /* The story tells the text with this number. */
	SNOW_NOSE_STOPS, /* The story stops in the middle of a turn: which exception that is, and in which line of it. */
	SNOW_NOSE_BECAME_PLANT, /* plain, marked */
	SNOW_NOSE_BECAME_DOOR = SNOW_NOSE_BECAME_PLANT + 2, /* shut, open */
	SNOW_NOSE_BECAME_TOY = SNOW_NOSE_BECAME_DOOR + 2, /* aboard, afloat */
	SNOW_NOSE_BECAME_VISITOR = SNOW_NOSE_BECAME_TOY + 2, /* away, there */
	SNOW_NOSE_BECAME_PLAYER = SNOW_NOSE_BECAME_VISITOR + 2, /* island, north_of_island, west_of_island, east_of_island, west_bank, north_bank, east_bank, inside */
	SNOW_NOSE_CHANGES = SNOW_NOSE_BECAME_PLAYER + 8, /* what is changed from outside: 27 kinds, which are found by their names */
	SNOW_NOSE_ADJUSTS = SNOW_NOSE_CHANGES + 27, /* what the game tunes because of its log: 0 kinds, in the order in which it looks at them */
	SNOW_NOSE_KINDS = SNOW_NOSE_ADJUSTS + 0
};

/* A plant. 1 is beside the door, to its west, 2 to its east, and 3 is on the island */
enum { SNOW_NOSE_PLANT_PLAIN, SNOW_NOSE_PLANT_MARKED };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} snow_nose_plant;

/* The door of the house, in the wall to the north */
enum { SNOW_NOSE_DOOR_SHUT, SNOW_NOSE_DOOR_OPEN };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} snow_nose_door;

/* Whaley's toy. It floats, and where it lies in the water it can be stood on */
enum { SNOW_NOSE_TOY_ABOARD, SNOW_NOSE_TOY_AFLOAT };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
	int64_t across; /* and so many parts further to the right, from the left edge of that cell */
	int64_t down; /* and so many parts further down, from its top edge */
} snow_nose_toy;

/* Who comes after Whaley, unless both plants beside the door are marked */
enum { SNOW_NOSE_VISITOR_AWAY, SNOW_NOSE_VISITOR_THERE };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
} snow_nose_visitor;

/* Whaley, whom somebody plays */
enum { SNOW_NOSE_PLAYER_ISLAND, SNOW_NOSE_PLAYER_NORTH_OF_ISLAND, SNOW_NOSE_PLAYER_WEST_OF_ISLAND, SNOW_NOSE_PLAYER_EAST_OF_ISLAND, SNOW_NOSE_PLAYER_WEST_BANK, SNOW_NOSE_PLAYER_NORTH_BANK, SNOW_NOSE_PLAYER_EAST_BANK, SNOW_NOSE_PLAYER_INSIDE };

typedef struct {
	int64_t id;
	int64_t state;
	int64_t x; /* cells from the left */
	int64_t y; /* cells from the top */
	int64_t across; /* and so many parts further to the right, from the left edge of that cell */
	int64_t down; /* and so many parts further down, from its top edge */
	int64_t height; /* how high he stands, in parts: 0 in the water, 16 on the island or on the toy, 32 on a bank */
	int64_t face; /* which way he looks: 0 north, 1 east, 2 south, 3 west */
	int64_t wet; /* 1 if he has been in the water with the toy on his back, and shakes himself when he is out of it */
} snow_nose_player;

/* All of it */
typedef struct {
	int64_t now; /* the tick that is being played */
	int64_t nplant;
	snow_nose_plant *plant;
	bool plant_changed;
	int64_t ndoor;
	snow_nose_door *door;
	bool door_changed;
	int64_t ntoy;
	snow_nose_toy *toy;
	bool toy_changed;
	int64_t nvisitor;
	snow_nose_visitor *visitor;
	bool visitor_changed;
	int64_t nplayer;
	snow_nose_player *player;
	bool player_changed;
} snow_nose_world;

extern const slop_game snow_nose_game;

/* What plays it.  Somebody has written this in C: it hears of everything that is sent, and of the clock. */
void snow_nose_turn(void *world, const slop_event *event, slop_out *out);

#endif
