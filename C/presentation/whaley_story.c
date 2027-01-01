/*
 * Whaley -- what happens in it (see whaley_story.h).
 */
#include "whaley_story.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A bubble that is held against the whale meets it in every update.  That is one push, not sixty a second. */
#define ONE_PUSH 30

typedef struct { int id, held; double x, y; unsigned long touched; } bubble;

typedef struct {                       /* a level scene on screen, as it was when last seen */
	int scene, still_there, met;
	unsigned long updates;
	int air_mode, dead, won, paused;
	bubble *bubbles;
	int nbubbles, capbubbles;
	whaley_coin_view *coins;
	int ncoins;
} level;

struct whaley_story {
	level *levels;
	int nlevels, caplevels;
	int menu;                      /* it was on screen */
	whaley_happening *queue;
	int first, nqueue, capqueue;
};

static void *grown(void *array, int *cap, int n, size_t size)
{
	if (n <= *cap) return array;
	*cap = n * 2;
	array = realloc(array, size * (size_t)*cap);
	if (!array) abort();
	return array;
}

whaley_story *whaley_story_create(void)
{
	whaley_story *story = calloc(1, sizeof *story);
	if (!story) abort();
	return story;
}

static void forget(level *l)
{
	free(l->bubbles);
	free(l->coins);
}

void whaley_story_destroy(whaley_story *story)
{
	if (!story) return;
	for (int i = 0; i < story->nlevels; i++) forget(&story->levels[i]);
	free(story->levels);
	free(story->queue);
	free(story);
}

int whaley_story_next(whaley_story *story, whaley_happening *h)
{
	if (story->first == story->nqueue) return 0;
	*h = story->queue[story->first++];
	if (story->first == story->nqueue) story->first = story->nqueue = 0;
	return 1;
}

static whaley_happening *tell(whaley_story *story, whaley *g, const whaley_level_view *v, int kind)
{
	story->queue = grown(story->queue, &story->capqueue, story->nqueue + 1, sizeof *story->queue);
	whaley_happening *h = &story->queue[story->nqueue++];
	memset(h, 0, sizeof *h);
	h->kind = kind;
	h->frame = whaley_frame_count(g);
	h->id = -1;
	h->level = -1;
	if (v) {
		h->scene = v->scene;
		h->level = v->level;
		h->tick = v->updates;
		h->x = v->x;
		h->y = v->y;
	}
	return h;
}

static void about(whaley_happening *h, int id, double x, double y)
{
	h->id = id;
	h->x = x;
	h->y = y;
}

/* Bubbles keep their order, and the numbers go up. */
static void watch_bubbles(whaley_story *story, whaley *g, level *l, const whaley_level_view *v)
{
	bubble *now = calloc((size_t)v->nbubbles + 1, sizeof *now);
	int old = 0;
	if (!now) abort();
	for (int i = 0; i <= v->nbubbles; i++) {
		const whaley_bubble_view *b = i < v->nbubbles ? &v->bubbles[i] : NULL;
		for (; old < l->nbubbles && (!b || l->bubbles[old].id < b->id); old++) {
			const bubble *gone = &l->bubbles[old];
			about(tell(story, g, v, WHALEY_BUBBLE_BURST), gone->id, gone->x, gone->y);
		}
		if (!b) break;
		int was_held = 0;
		if (old < l->nbubbles && l->bubbles[old].id == b->id) {
			was_held = l->bubbles[old].held;
			now[i].touched = l->bubbles[old++].touched;
		} else if (l->met) {
			whaley_happening *h = tell(story, g, v, WHALEY_BUBBLE_CREATED);
			about(h, b->id, b->x, b->y);
			h->side = b->x < v->x - 1 ? -1 : b->x > v->x + 1 ? 1 : 0;
			h->amount = (int)(v->y - 16 - b->y);
		}
		if (b->held != was_held) about(tell(story, g, v, b->held ? WHALEY_BUBBLE_EXPANDED : WHALEY_BUBBLE_RELEASED), b->id, b->x, b->y);
		now[i].id = b->id;
		now[i].held = b->held;
		now[i].x = b->x;
		now[i].y = b->y;
	}
	free(l->bubbles);
	l->bubbles = now;
	l->nbubbles = v->nbubbles;
}

/* what the level's rules have done when they ran once more */
static void watch_update(whaley_story *story, whaley *g, level *l, const whaley_level_view *v)
{
	for (int i = 0; i < v->ncontacts; i++) {
		const whaley_contact *c = &v->contacts[i];
		bubble none = { 0 }, *b = &none;
		for (int k = 0; k < l->nbubbles; k++) if (l->bubbles[k].id == c->bubble) b = &l->bubbles[k];
		int again = b->touched && v->updates - b->touched < ONE_PUSH;
		b->touched = v->updates;
		if (again && !c->jumped) continue;
		whaley_happening *h = tell(story, g, v, c->jumped ? WHALEY_BUBBLE_BOUNCE : WHALEY_BUBBLE_COLLISION);
		double x = b->x, radius = whaley_world(g, WHALEY_WORLD_BUBBLE_SIZE) / 2.0;     /* where it was, if that was the last time and it is gone */
		for (int k = 0; k < v->nbubbles; k++) {
			if (v->bubbles[k].id != c->bubble) continue;
			x = v->bubbles[k].x;
			radius = v->bubbles[k].radius;
			h->amount = v->bubbles[k].bounces;
		}
		h->id = c->bubble;
		h->side = c->jumped && fabs(v->x - x) < radius / 2 ? 0 : c->side;     /* right above it: straight up */
	}
	int left = l->ncoins;
	for (int i = 0, now = 0; v->coins_taken && i < l->ncoins; i++) {
		if (now < v->ncoins && v->coins[now].id == l->coins[i].id) { now++; continue; }
		whaley_happening *h = tell(story, g, v, WHALEY_COIN_COLLECTED);
		about(h, l->coins[i].id, l->coins[i].x, l->coins[i].y);
		h->amount = --left;
	}
}

static int nearest_flame(const whaley_level_view *v)
{
	int nearest = -1;
	double least = 0;
	for (int i = 0; i < v->nflames; i++) {
		double x = v->flames[i].x - v->x, y = v->flames[i].y - v->y, d = x * x + y * y;
		if (v->flames[i].active && (nearest < 0 || d < least)) { nearest = i; least = d; }
	}
	return nearest;
}

static void watch_level(whaley_story *story, whaley *g, level *l, const whaley_level_view *v)
{
	int updated = l->met && v->updates != l->updates;
	if (!l->met) tell(story, g, v, WHALEY_LEVEL_STARTED)->amount = v->ncoins;
	if (updated) watch_update(story, g, l, v);
	watch_bubbles(story, g, l, v);
	if (l->met) {
		if (v->air_mode == WHALEY_GROUNDED && l->air_mode != WHALEY_GROUNDED && !v->dead) tell(story, g, v, WHALEY_LANDED);
		if (v->air_mode == WHALEY_FALLING && l->air_mode == WHALEY_GROUNDED && !v->dead) tell(story, g, v, WHALEY_FELL);
		if (v->dead && !l->dead) tell(story, g, v, WHALEY_DIED)->id = nearest_flame(v);
		if (v->won && !l->won) tell(story, g, v, WHALEY_LEVEL_COMPLETED);
		if (v->paused != l->paused) tell(story, g, v, v->paused ? WHALEY_PAUSED : WHALEY_RESUMED);
	}
	l->updates = v->updates;
	l->air_mode = v->air_mode;
	l->dead = v->dead;
	l->won = v->won;
	l->paused = v->paused;
	if (!l->met || v->ncoins != l->ncoins) {
		l->coins = realloc(l->coins, sizeof *l->coins * (size_t)(v->ncoins + 1));
		if (!l->coins) abort();
		memcpy(l->coins, v->coins, sizeof *l->coins * (size_t)v->ncoins);
		l->ncoins = v->ncoins;
	}
	l->met = 1;
}

void whaley_story_watch(whaley_story *story, whaley *g)
{
	whaley_level_view views[8];
	int n = whaley_level_views(g, views, 8), kept = 0;
	if (!n && !story->menu) tell(story, g, NULL, WHALEY_MENU_SHOWN);
	story->menu = !n;
	for (int i = 0; i < story->nlevels; i++) story->levels[i].still_there = 0;
	for (int i = 0; i < n; i++) {
		level *l = NULL;
		for (int k = 0; k < story->nlevels; k++) if (story->levels[k].scene == views[i].scene) l = &story->levels[k];
		if (!l) {
			story->levels = grown(story->levels, &story->caplevels, story->nlevels + 1, sizeof *story->levels);
			l = &story->levels[story->nlevels++];
			memset(l, 0, sizeof *l);
			l->scene = views[i].scene;
		}
		l->still_there = 1;
		watch_level(story, g, l, &views[i]);
	}
	for (int i = 0; i < story->nlevels; i++) {
		if (story->levels[i].still_there) story->levels[kept++] = story->levels[i];
		else forget(&story->levels[i]);
	}
	story->nlevels = kept;
}

/* ---- names and sentences ---- */

const char *whaley_happening_name(int kind)
{
	static const char *const names[WHALEY_HAPPENINGS] = {
		"menuShown", "levelStarted", "bubbleCreated", "bubbleExpanded", "bubbleReleased", "bubbleBounce", "bubbleCollision",
		"bubbleBurst", "landed", "fell", "coinCollected", "died", "levelCompleted", "paused", "resumed"
	};
	return kind >= 0 && kind < WHALEY_HAPPENINGS ? names[kind] : NULL;
}

char *whaley_happening_sentence(const whaley_happening *h, char *text, size_t size)
{
	const char *side = h->side < 0 ? "left" : "right";
	switch (h->kind) {
	case WHALEY_MENU_SHOWN:
		snprintf(text, size, "The menu.");
		break;
	case WHALEY_LEVEL_STARTED:
		snprintf(text, size, "Level %d, %s: %d coins.", h->level % 6 + 1, whaley_current_titles[h->level % 6], h->amount);
		break;
	case WHALEY_BUBBLE_CREATED:
		if (h->amount > 30) snprintf(text, size, h->side ? "A bubble far below its %s end." : "A bubble far below it.", side);
		else snprintf(text, size, h->side ? "A bubble under its %s end." : "A bubble right under it.", side);
		break;
	case WHALEY_BUBBLE_EXPANDED:
		snprintf(text, size, "A bubble is held, and swells.");
		break;
	case WHALEY_BUBBLE_RELEASED:
		snprintf(text, size, "The bubble is let go.");
		break;
	case WHALEY_BUBBLE_BOUNCE:
		snprintf(text, size, h->side ? "The whale jumps to the %s." : "The whale jumps straight up.", side);
		break;
	case WHALEY_BUBBLE_COLLISION:
		snprintf(text, size, "A bubble pushes the whale to the %s.", side);
		break;
	case WHALEY_BUBBLE_BURST:
		snprintf(text, size, "A bubble bursts.");
		break;
	case WHALEY_LANDED:
		snprintf(text, size, "The whale lands.");
		break;
	case WHALEY_FELL:
		snprintf(text, size, "The whale falls.");
		break;
	case WHALEY_COIN_COLLECTED:
		if (h->amount > 1) snprintf(text, size, "A coin. %d are left.", h->amount);
		else snprintf(text, size, h->amount ? "A coin. One is left." : "The last coin.");
		break;
	case WHALEY_DIED:
		snprintf(text, size, "A flame burns the whale.");
		break;
	case WHALEY_LEVEL_COMPLETED:
		snprintf(text, size, "The whale is at the goal.");
		break;
	case WHALEY_PAUSED:
		snprintf(text, size, "The game is paused.");
		break;
	case WHALEY_RESUMED:
		snprintf(text, size, "The game goes on.");
		break;
	default:
		if (size) *text = 0;
		break;
	}
	return text;
}
