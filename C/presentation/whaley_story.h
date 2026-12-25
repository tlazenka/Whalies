/*
 * Whaley -- what happens in it, one thing after the other.
 *
 * The core says where everything is (whaley_level_views).  This looks on and
 * notices what becomes of it: the whale jumps off a bubble, a coin is gone, a
 * flame has burnt the whale.  Each of these is a record, and a sentence for
 * people to read:
 *
 *     whaley_story *story = whaley_story_create();
 *     after whaley_create(), and after every touch and every whaley_vsync():
 *         whaley_story_watch(story, g);
 *         whaley_happening h;
 *         while (whaley_story_next(story, &h)) { ... }
 */
#ifndef WHALEY_STORY_H
#define WHALEY_STORY_H

#include "whaley.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct whaley_story whaley_story;

enum {
	WHALEY_MENU_SHOWN,
	WHALEY_LEVEL_STARTED,          /* from its beginning or its last coin; amount: so many coins are there */
	WHALEY_BUBBLE_CREATED,         /* side: under which end of the whale; amount: so many points below it */
	WHALEY_BUBBLE_EXPANDED,        /* a finger has taken hold of it */
	WHALEY_BUBBLE_RELEASED,
	WHALEY_BUBBLE_BOUNCE,          /* the whale jumps off it, to that side or straight up; amount: so often it still can */
	WHALEY_BUBBLE_COLLISION,       /* it pushes the whale to that side */
	WHALEY_BUBBLE_BURST,
	WHALEY_LANDED,
	WHALEY_FELL,                   /* off a ledge, not from a jump */
	WHALEY_COIN_COLLECTED,         /* amount: so many are left */
	WHALEY_DIED,                   /* id: the flame that did it */
	WHALEY_LEVEL_COMPLETED,
	WHALEY_PAUSED,
	WHALEY_RESUMED,
	WHALEY_HAPPENINGS
};

typedef struct {
	int kind;
	unsigned long frame;           /* whaley_frame_count() */
	unsigned long tick;            /* whaley_level_view.updates: the level's own clock, 60 a second */
	int scene, level;              /* as in whaley_level_view; 0 and -1 for the menu */
	int id;                        /* which bubble, coin or flame; -1 if it is about none */
	int side;                      /* -1: left, 1: right, 0: neither */
	int amount;
	double x, y;                   /* the middle of the bubble or coin that it is about, or of the whale */
} whaley_happening;

whaley_story *whaley_story_create(void);
void whaley_story_destroy(whaley_story *story);

void whaley_story_watch(whaley_story *story, whaley *g);
int whaley_story_next(whaley_story *story, whaley_happening *h);       /* 0 when there is nothing more to tell */

const char *whaley_happening_name(int kind);                       /* "coinCollected" */
/* "A coin. 36 are left."  Returns text. */
char *whaley_happening_sentence(const whaley_happening *h, char *text, size_t size);

#ifdef __cplusplus
}
#endif

#endif
