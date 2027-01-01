/*
 * Snow Nose -- the rules of the game, in C99 and with nothing else.
 *
 * They follow the kit snow-nose of https://github.com/tlazenka/llm-specs, revision 3, chapter by chapter, and go
 * through the same states as its recordings, frame by frame: tests/recordings.c holds them to that.  The comments name
 * the chapter that a part is from.
 *
 *     sn_game *g = calloc(1, sizeof *g);
 *     sn_start(g, &sn_island, NULL);
 *     sixty times a second:
 *         sn_frame(g, &given);
 *         draw from *g
 *     sn_end(g);
 *
 * Nothing in here waits, draws, sounds or reads a clock.  The fractions of the finger's rules are singles, worked out
 * one operation at a time, so a compiler must not contract them: -ffp-contract=off.
 */
#ifndef SNOW_NOSE_RULES_H
#define SNOW_NOSE_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- the room (03) ---- */

enum { SN_WIDE = 24, SN_HIGH = 20, SN_PLANTS = 3 };

typedef struct { int cx, cy, bit; } sn_plant;

typedef struct {
	const char *map[SN_HIGH];              /* for each cell # for a wall, or how high its floor is, in levels of 16 */
	const char *ground[SN_HIGH];           /* what lies there: . snow , path ~ shallows w water - the doorway # nothing */
	int start_x, start_y;
	struct { int source, row, end, rows, side_x, side_y; } current;
	int door_x0, door_x1, door_y;
	sn_plant plants[SN_PLANTS];
} sn_room;

extern const sn_room sn_island;

/* ---- the numbers of the game (02) ---- */

/* The four ways, as a picture shows them that is drawn slanted, with the map's top to the upper right */
enum { SN_NE, SN_SE, SN_SW, SN_NW };

/* A pad, a bit for each: up and right together are north-east */
enum { SN_UP = 0x01, SN_DOWN = 0x02, SN_LEFT = 0x04, SN_RIGHT = 0x08, SN_JUMP = 0x10, SN_ACT = 0x20, SN_ACT2 = 0x40, SN_START = 0x80 };

/* What he did in the last pass */
enum {
	SN_WENT_NE = 0x0001, SN_WENT_SW = 0x0002, SN_WENT_NW = 0x0004, SN_WENT_SE = 0x0008, SN_WENT = 0x000F,
	SN_FELL = 0x0010, SN_ROSE = 0x0020, SN_AIR = 0x0030, SN_STROKES = 0x0700
};

enum { SN_PLAY, SN_DOOR, SN_CROSSING, SN_VISITOR, SN_CLOSING, SN_WHITE };

typedef struct {
	uint16_t x, y, z;
	uint8_t face, fall, jump;
	uint16_t act, pact;
	uint8_t under, floor, moved, frame, cyc;
} sn_player;

typedef struct {
	uint8_t aboard;
	uint16_t x, y, z;
	uint8_t ghost;
} sn_toy;

/* What a pass reads and changes.  A copy of this is a copy of the game, as the search for a way takes them. */
typedef struct {
	uint32_t frames;
	uint8_t snd[4], stroke, act_lock, jump_lock, wet, to_x, to_y, drop, from_face;
	uint16_t from_x, from_y, from_z;
	sn_player p;
	sn_toy t;
} sn_body;

typedef struct { uint8_t what; uint16_t x, y, z; } sn_wish;
typedef struct { uint16_t x, y, z; } sn_place;

/* What can be wished for with a finger, and the commands of its ring */
enum { SN_NOTHING, SN_GO, SN_ONTO, SN_FETCH, SN_MARK, SN_CALL };
enum { SN_NO_OPTION, SN_MOUTH, SN_WALK, SN_CLOCK, SN_LANGUAGE };
enum { SN_NO_PRESS, SN_ON_HIM, SN_ELSEWHERE, SN_LOST };
enum { SN_SEEKS, SN_FOUND, SN_NO };

typedef struct {
	uint8_t down;
	int16_t x, y, from_x, from_y;
	uint16_t held;
	uint8_t press, seen, ring;
	float ring_x, ring_y;
	uint8_t option, on_sign, cross;
	sn_wish aim;
	uint8_t answer, have;
	uint16_t lit;
	sn_place lit_end;
	uint8_t refused;
	uint16_t denied;
	uint8_t sought;
	sn_wish order;
	uint16_t tries, since;
	uint8_t bound;
	uint32_t fine;
	uint8_t under_way, cut;
} sn_finger;

enum { SN_WAY_MOST = 1200 };

/* A way: the pads that lead there, and where he is before each of them and at the end */
typedef struct {
	sn_wish wish;
	uint16_t at, n;
	sn_place end;
	int pads_n;
	uint8_t pads[SN_WAY_MOST];
	sn_place steps[SN_WAY_MOST + 1];
} sn_way;

typedef struct sn_search sn_search;

/* The numbers of the search that somebody outside may want to see (02, 7) */
typedef struct {
	uint16_t n, looked;
	uint32_t spent, since;
	uint16_t best, nearest;                /* the number of a place and 1, or 0 */
	uint32_t most;
	uint8_t mapped;
	sn_wish wish;
	uint32_t begun;
	uint16_t before;
} sn_sought;

typedef struct sn_moment sn_moment;

typedef struct {
	uint8_t active, dragging, clock, cancel, down;
	uint32_t index;
	double elapsed, cursor;
	float last, grab;
	sn_moment **moments;
	uint32_t n, room;                      /* so many moments there are, and so many have room */
} sn_time;

enum { SN_NO_GAME, SN_A_PLACE, SN_HOME };
enum { SN_INDOORS = 1, SN_ALONE = 2 };

typedef struct {
	uint8_t what, cx, cy, face, here, reached;
	uint32_t saved;
} sn_keeps;

/* What of the game is neither in a pass nor the finger's */
typedef struct {
	uint8_t stage;
	uint16_t stage_t;
	uint8_t followed;
	uint32_t age;
	uint16_t games;
	uint8_t last_pad;
	uint16_t was_x, was_y;
	uint8_t mark, marks;
	uint16_t mark_x, mark_y;
	uint8_t called, wading;
	uint32_t dried, fetched;
	uint8_t handled;
	uint16_t idle;
} sn_course;

enum { SN_SOUND_JUMP = 1, SN_SOUND_LAND, SN_SOUND_STROKE, SN_SOUND_CLANG, SN_SOUND_PICK, SN_SOUND_RING, SN_SOUND_CHOSEN, SN_SOUND_REFUSED };
enum { SN_SOUNDS = 8 };

typedef struct sn_given sn_given;

typedef struct {
	const sn_room *room;
	sn_course s;
	sn_body b;
	sn_finger f;
	sn_way w, y;                           /* the way that he is on, and the way that is known */
	sn_time m;
	sn_keeps k;
	sn_search *d;
	/* What a frame has asked for: its sounds, in their order */
	int sounds_n;
	uint8_t sounds[SN_SOUNDS];
	/* What lives for the length of a tick */
	struct { int pad, step; bool tried; const sn_given *given; } l;
} sn_game;

/* ---- what a frame is given (01, 12 and 15) ---- */

/* What is under a finger, as the eye has it: whoever draws the picture knows how the room lies in it */
enum { SN_NOBODY, SN_HIM, SN_THE_TOY };
typedef struct {
	int thing;                             /* who or what is there */
	bool place, wall;                      /* a floor, and it is the one at the foot of the wall that the finger is on */
	int cx, cy, x, y;                      /* which one, and where on it */
	int plant;                             /* 0, or the plant whose leaves the finger is on, from 1 */
	bool door, out;                        /* the face of the door; the doorway */
} sn_seen;

typedef struct {
	bool (*on_him)(void *eye, const sn_game *g);
	sn_seen (*under_finger)(void *eye, const sn_game *g);
	bool (*toy_near)(void *eye, const sn_game *g);
	void *eye;
} sn_eye;

enum {
	SN_KEY_H = 1, SN_KEY_ESCAPE = 2, SN_KEY_ENTER = 4, SN_KEY_LEFT = 8, SN_KEY_RIGHT = 16, SN_KEY_UP = 32, SN_KEY_DOWN = 64,
	SN_KEY_HOME = 128, SN_KEY_END = 256
};

typedef struct {
	int keys;                              /* the keys of time that go down in this frame */
	bool down, fresh, held;                /* a hand is on the glass; it has come down in this frame; the one that winds is there */
	float y;                               /* how high it is, or was last, from the top */
	int h;                                 /* how high the window is */
	bool clock, cancel, busy, grip;        /* on a clock of the front end's; on the mark that lets time go; the front end is busy; with its clock */
	float grab;                            /* how high a clock was taken */
	bool full;                             /* the store of moments is full */
} sn_glass;

struct sn_given {
	int pad;
	bool press;                            /* Enter: on the white it begins the next game */
	bool finger;
	int u, v;                              /* in pixels of the picture */
	int wide, high;                        /* of the picture */
	float size;                            /* of the ring: 1 is one whose signs are 78 pixels from its middle */
	sn_glass glass;
	sn_eye eye;
};

/* ---- playing ---- */

/* The first game of a run begins.  `kept` is what the run before it has left (what, cx, cy, face, reached), or NULL.
 * False if there is no memory. */
bool sn_start(sn_game *g, const sn_room *room, const sn_keeps *kept);
void sn_end(sn_game *g);

void sn_frame(sn_game *g, const sn_given *given);

/* A game as it is, with its history and its search, in a place of its own.  False if there is no memory. */
bool sn_copy(sn_game *to, const sn_game *from);

/* ---- playing in turns ---- */

/* Where he stands, and what there is, while nothing goes on: in pixels, and a bit for each plant that is marked.  `wet`: he
 * has been in the water with the toy on his back, and will shake himself when he is out of it. */
typedef struct { int x, y, z, face, wet, aboard, toy_x, toy_y, marks; } sn_rest;

bool sn_at_rest(const sn_game *g, sn_rest *rest);              /* false if something goes on; then the numbers are not all of it */
bool sn_start_at(sn_game *g, const sn_room *room, const sn_rest *rest);        /* false if there is no memory */

/* ---- what somebody who shows the game asks ---- */

sn_sought sn_search_numbers(const sn_game *g);
double sn_moment_time(const sn_game *g, uint32_t i);

int sn_floor_at(const sn_room *room, int cx, int cy);          /* in pixels; 0 for a wall */
char sn_lies(const sn_room *room, int cx, int cy);
bool sn_in_water(const sn_game *g);
bool sn_toy_solid(const sn_game *g);                           /* it can be stood on */
bool sn_toy_drifts(const sn_game *g);
bool sn_locked(const sn_game *g);                              /* a command is chosen, and the finger is still there */

#endif
