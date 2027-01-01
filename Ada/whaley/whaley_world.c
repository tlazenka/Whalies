/*
 * The world of Gray Whale in the Builder (see whaley_world.h)
 */
#include "whaley_world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "again.h"
#include "painter.h"

/* Until this refresh the game goes by the original's sizes, so that everything is always at the same place. By then the whale has come over three
 * bubbles to where he rests. Then the new sizes count, and in the next refresh it is seen what comes of them. */
enum { RESTS = 240, TAKES = 200, MOVES = 210 };

/* The finger takes the second bubble, which is at (123, 140) in the level, and holds it at (230, 250). The level is 52 points higher than the screen then. */
static const again_input finger[] = { { TAKES, "began", 123, 480 }, { MOVES, "moved", 230, 370 } };
static const Rectangle around = { 0, 150, 320, 300 };

typedef struct {
	eventlog *log;
	whaley_painter *painter;
	RenderTexture2D target;
	again *game;
	bool today;                            /* which look that has */
} stage;

static void leave(void *it)
{
	stage *s = it;
	if (!s) return;
	again_end(s->game);
	whaley_painter_destroy(s->painter);
	if (s->target.id) UnloadRenderTexture(s->target);
	free(s);
}

static void *enter(eventlog *log)
{
	const char *images = whaley_painter_images(NULL);
	stage *s = images ? calloc(1, sizeof *s) : NULL;
	if (!s) return NULL;
	s->log = log;
	s->painter = whaley_painter_create(images);
	if (s->painter) return s;
	leave(s);
	return NULL;
}

/* ---- what there is, and where it is met ---- */

typedef struct {
	stage *on;
	world_thing *things;
	int n, most;
	/* while it is looked at: */
	whaley_level_view v;
	double high;
	whaley_hitbox boxes[256];
	int box_n;
} view;

static Rectangle on_screen(const view *to, double x, double y, double w, double h)
{
	return (Rectangle){ (float)(x + to->v.layer_x), (float)(to->high - (y + to->v.layer_y) - h), (float)w, (float)h };
}

/* A thing around that place, if it can be seen */
static bool add(view *to, const char *thing, const char *size, bool round, double x, double y, double radius)
{
	const Rectangle seen = on_screen(to, x - radius, y - radius, radius * 2, radius * 2);
	if (to->n == to->most || !CheckCollisionRecs(seen, around)) return false;
	to->things[to->n++] = (world_thing){ .thing = thing, .size = size, .round = round, .seen = seen };
	return true;
}

/* and where it is met */
static void meet(view *to, int meets, int index, const char *size)
{
	world_thing *it = &to->things[to->n - 1];
	for (int i = 0; i < to->box_n; i++) {
		const whaley_hitbox *b = &to->boxes[i];
		if (b->meets != meets || b->index != index) continue;
		it->met[it->met_n].size = size;
		it->met[it->met_n++].at = on_screen(to, b->x, b->y, b->w, b->h);
	}
}

static void look_around(void *context, whaley *g, whaley_look *look)
{
	view *to = context;
	stage *s = to->on;
	const whaley_level_view *v = &to->v;
	if (!s->target.id) {
		s->target = LoadRenderTexture(whaley_screen_width(g), whaley_screen_height(g));
		SetTextureFilter(s->target.texture, TEXTURE_FILTER_BILINEAR);
	}
	whaley_painter_render(s->painter, s->target, g, look);
	if (!whaley_level_views(g, &to->v, 1)) return;
	to->high = whaley_screen_height(g);
	to->box_n = whaley_hitboxes(g, v, to->boxes, sizeof to->boxes / sizeof *to->boxes);
	for (int i = 0; i < v->ncoins; i++)
		if (add(to, "coin", "hitbox", true, v->coins[i].x, v->coins[i].y, 16)) meet(to, WHALEY_MEETS_COIN, i, "hitbox");
	for (int i = 0; i < v->nflames; i++)
		if (add(to, "flame", "hitbox", true, v->flames[i].x, v->flames[i].y, 12)) meet(to, WHALEY_MEETS_FLAME, i, "hitbox");
	if (add(to, "whale", "sides", false, v->x, v->y, 16)) {
		meet(to, WHALEY_MEETS_WHALE, 0, "sides");
		meet(to, WHALEY_MEETS_WHALE_FLAMES, 0, "flames");
	}
	for (int i = 0; i < v->nbubbles; i++) {
		const whaley_bubble_view *b = &v->bubbles[i];
		if (!add(to, "bubble", b->held ? "expanded" : "size", true, b->x, b->y, b->radius)) continue;
		meet(to, WHALEY_MEETS_BUBBLE, i, "hitbox");
		meet(to, WHALEY_MEETS_FINGER, i, "reach");
	}
}

/* ---- the scene ---- */

static void give_sizes(stage *s, const char *sizes)
{
	static const char sql[] = "SELECT thing.key || '.' || size.key, size.value FROM json_each(?1) AS thing, json_each(thing.value) AS size "
	                          "WHERE thing.type = 'object' AND size.type = 'integer'";
	sqlite3_stmt *st = NULL;
	if (sqlite3_prepare_v2(eventlog_sqlite(s->log), sql, -1, &st, NULL) != SQLITE_OK) return;
	sqlite3_bind_text(st, 1, sizes, -1, SQLITE_STATIC);
	while (sqlite3_step(st) == SQLITE_ROW) {
		again_input in = { RESTS, "", sqlite3_column_int(st, 1), 0 };
		snprintf(in.kind, sizeof in.kind, "%s", (const char *)sqlite3_column_text(st, 0));
		again_give(s->game, &in, 1);
	}
	sqlite3_finalize(st);
}

static int show(void *it, const char *document, const char *sizes, world_thing *things, int most, Texture2D *picture, Rectangle *part)
{
	stage *s = it;
	const bool today = strcmp(document, "whaley10") != 0;
	static view to;
	to = (view){ .on = s, .things = things, .most = most };
	if (s->game && s->today != today) {
		again_end(s->game);
		s->game = NULL;
	}
	if (!s->game) {
		const whaley_config cfg = { 320, 568, 1, WHALEY_MODE_EXTRA_BOUNCE, NULL, 0, today ? whaley_current_titles : NULL };
		s->game = again_start(&cfg, today);
		if (!s->game) return 0;
		s->today = today;
		again_give(s->game, finger, sizeof finger / sizeof *finger);
	}
	again_go(s->game, RESTS, 0);
	again_leave(s->game);                  /* the sizes of the last time */
	give_sizes(s, sizes);
	again_go(s->game, RESTS + 1, 0);
	again_look(s->game, look_around, &to);
	*picture = s->target.texture;
	*part = around;
	return to.n;
}

const world_scene whaley_world_scene = { enter, leave, show };
