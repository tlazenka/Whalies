/*
 * What the core and the look can do beyond the game of 2010, which no trace
 * of that game can check: the invincible whale, today's titles, the look for
 * players who want less motion and the Jumbotron's embedded game.
 *
 *     extras TRACE        a recorded game in which the whale dies in a flame
 *
 * Only the trace's inputs are used: its launch, its refreshes, its touches.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "whaley.h"
#include "whaley_look.h"
#include "wy_data.h"

static int failures;

static void check(int ok, const char *what)
{
	printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
	if (!ok) failures++;
}

typedef struct {
	int deaths, flames, turned_flames, water, frames;
} seen;

static void look_at(whaley_look *look, whaley *g, seen *s)
{
	whaley_level_view views[4];
	int n = whaley_level_views(g, views, 4), count;
	for (int i = 0; i < n && i < 4; i++) s->deaths += views[i].dead;
	const whaley_draw *list = whaley_look_draw_list(look, g, &count);
	for (int i = 0; i < count; i++) {
		if (list[i].role == WHALEY_ROLE_FLAME) {
			s->flames++;
			if (list[i].b != 0) s->turned_flames++;
		}
		/* the trail's drops and puddles: the only solid squares smaller than the bar that belong to a level */
		if (list[i].type == WHALEY_DRAW_RECT && list[i].scene && list[i].h < 20) s->water++;
	}
	s->frames++;
}

static seen play(const char *trace, int invincible, int reduced_motion)
{
	seen s = { 0, 0, 0, 0, 0 };
	char line[4096];
	whaley_config cfg;
	memset(&cfg, 0, sizeof cfg);
	FILE *f = fopen(trace, "r");
	if (!f) { perror(trace); exit(2); }
	whaley *g = NULL;
	whaley_look *look = whaley_look_create();
	whaley_look_set_reduced_motion(look, reduced_motion);
	while (fgets(line, sizeof line, f)) {
		long n;
		double ts, x, y;
		char k;
		if (sscanf(line, "M entry level %d %d", &cfg.start_level, &cfg.start_mode) == 2) continue;
		if (line[0] == 'B') {
			g = whaley_create(&cfg);
			whaley_set_invincible(g, invincible);
			whaley_look_watch(look, g);
		} else if (sscanf(line, "V %ld %lf", &n, &ts) == 2) {
			int drew = whaley_vsync(g, ts);
			whaley_look_watch(look, g);
			if (drew) look_at(look, g, &s);
		} else if (sscanf(line, "I %c %lf %lf", &k, &x, &y) == 3) {
			if (k == 'b') whaley_touch_began(g, x, y);
			else if (k == 'm') whaley_touch_moved(g, x, y);
			else if (k == 'e') whaley_touch_ended(g);
			else whaley_touch_cancelled(g);
		}
	}
	fclose(f);
	whaley_look_destroy(look);
	whaley_destroy(g);
	return s;
}

static char name[64];

static void find_name(void *ctx, const char *key, const char *value)
{
	(void)ctx;
	if (!strcmp(key, "s0.hud.name.s")) snprintf(name, sizeof name, "%s", value);
}

static const char *level_name(int level, const char *const *titles)
{
	whaley_config cfg;
	memset(&cfg, 0, sizeof cfg);
	cfg.start_level = level;
	cfg.titles = titles;
	whaley *g = whaley_create(&cfg);
	name[0] = 0;
	whaley_dump_state(g, find_name, NULL);
	whaley_destroy(g);
	return name;
}

static whaley_level_view refresh(whaley *g)
{
	whaley_vsync(g, (whaley_frame_count(g) + 1) * WHALEY_FRAME_TIME);
	whaley_level_view v;
	if (whaley_level_views(g, &v, 1) != 1) {
		check(0, "the embedded game stays in a level");
		exit(1);
	}
	return v;
}

/* Place the whale for one collision test without replacing any collision rules. */
static void place(void *ctx, int level, int water, whaley_whale *w)
{
	(void)level;
	(void)water;
	const double *point = ctx;
	w->x = point[0] - 16;
	w->y = point[1] - 16;
	w->air_mode = WHALEY_GROUNDED;
}

/* One scene is giving way to another. */
static int tiles_fall(whaley *g)
{
	int count;
	const whaley_draw *list = whaley_draw_list(g, &count);
	for (int i = 0; i < count; i++)
		if (list[i].type == WHALEY_DRAW_GRID_BEGIN) return 1;
	return 0;
}

static void embedded(void)
{
	whaley_config cfg = { .screen_width = 320, .screen_height = 180, .start_level = 1 };
	whaley *g = whaley_create_embedded(&cfg);
	double point[] = { 140, 415 };
	whaley_set_mover(g, place, point);
	whaley_set_invincible(g, 1);
	for (int i = 0; i < 80; i++) refresh(g);
	whaley_level_view v = refresh(g);
	check(v.number == 1 && v.game_time > 1 && v.layer_y < 0, "embedded level 1 scrolls its camera");
	int count, painting = 0;
	const whaley_draw *list = whaley_draw_list(g, &count);
	for (int i = 0; i < count; i++) {
		const whaley_draw *d = &list[i];
		if (d->role == WHALEY_ROLE_PAINTING) painting = d->a == d->d && d->ty == (180 - d->h * d->d) / 2;
	}
	check(painting, "the wide board crops the painting about its centre");

	int local = v.nbubbles;
	double x = v.x + v.layer_x, y = v.y + v.layer_y;
	whaley_external_bubble b[] = {
		{ 101, x - 22, y, 44, 2, 1, 0 }, { 102, x + 22, y, 44, 2, 0, 0 },
		{ 103, x, y, 44, 2, 1, 0 }, { 104, x - 18, y - 28, 44, 1, 1, 0 }
	};
	whaley_set_external_bubbles(g, b, 4);
	memset(b, 0, sizeof b);
	v = refresh(g);
	const whaley_contact *c = v.contacts;
	check(v.nbubbles == local && v.ncontacts == 4 && c[0].external && c[0].bubble == 101 && c[0].remaining_uses == 2 &&
	      c[1].remaining_uses == 1 && c[2].popped && !c[2].jumped && c[3].bubble == 104 && c[3].jumped && c[3].popped &&
	      v.air_mode == WHALEY_JUMPING_UP, "held and loose pushes, centre pop and last jump use the projected bubbles");
	v = refresh(g);
	check(v.ncontacts == 0, "host bubbles expire after one refresh");
	x = v.x + v.layer_x, y = v.y + v.layer_y;
	whaley_external_bubble fixed[] = { { 105, x, y, 44, 1, 1, 1 }, { 106, x - 18, y - 28, 44, 1, 1, 1 } };
	whaley_set_external_bubbles(g, fixed, 2);
	v = refresh(g);
	c = v.contacts;
	check(v.ncontacts == 2 && !c[0].popped && !c[0].jumped && c[1].jumped && !c[1].popped && c[1].remaining_uses == 1,
	      "a fixed bubble outlasts the whale's middle and his jumps");

	int coins = v.ncoins;
	if (v.ncoins > 0) {
		double xcoin = point[0] = v.coins[0].x, ycoin = point[1] = v.coins[0].y;
		v = refresh(g);
		check(v.coins_taken == 1, "the embedded whale collects a checkpoint coin");
		int scene = v.scene;
		for (int i = 0; i < v.nflames; i++) if (v.flames[i].active) {
			point[0] = v.flames[i].x;
			point[1] = v.flames[i].y;
			break;
		}
		whaley_set_invincible(g, 0);
		refresh(g);
		whaley_set_mover(g, NULL, NULL);
		v = refresh(g);
		check(v.dead, "a flame still burns the embedded whale");
		for (int i = 0; i < 150 && v.scene == scene; i++) v = refresh(g);
		check(v.scene == scene + 1 && !v.dead && v.x == xcoin && v.y == ycoin, "death restarts at the checkpoint without the HUD");
	} else check(0, "a checkpoint coin is available");

	point[0] = wy_levels[v.level].goal_x + 16;
	point[1] = wy_levels[v.level].goal_y + 16;
	whaley_set_mover(g, place, point);
	for (int i = 0; i < 3 && !v.won; i++) v = refresh(g);
	unsigned long won = v.updates;
	for (int i = 0; i < 90; i++) v = refresh(g);
	check(v.won && v.updates == won && !v.paused, "the goal leaves the host in control of the next level");

	int last = v.scene;
	whaley_set_mover(g, NULL, NULL);
	whaley_start_level(g, 2);
	for (int i = 0; i < 10; i++) v = refresh(g);
	check(v.scene == last + 1 && v.number == 2 && !v.won && tiles_fall(g), "the host moves on, over the game's change of scene");
	for (int i = 0; i < 30; i++) v = refresh(g);
	check(v.number == 2 && !tiles_fall(g), "after half a second only the new level is there");
	whaley_start_level(g, 1);
	v = refresh(g);
	check(v.number == 1 && v.ncoins == coins && v.game_time < 1, "a level that comes round again is as new");
	whaley_destroy(g);
}

int main(int argc, char **argv)
{
	if (argc != 2) { fprintf(stderr, "usage: extras TRACE\n"); return 2; }

	seen as_ever = play(argv[1], 0, 0);
	check(as_ever.deaths > 0, "the whale dies in the recorded game");
	check(as_ever.turned_flames > 0, "flames dance in the look of 2026");
	check(as_ever.water > 0, "water trails from its jumps");

	seen invincible = play(argv[1], 1, 0);
	check(invincible.deaths == 0, "invincible, it does not die of the same touches");

	seen still = play(argv[1], 0, 1);
	check(still.flames > 0 && still.turned_flames == 0, "with reduced motion the flames stand still");
	check(still.water == 0, "with reduced motion nothing trails from the whale");
	check(still.deaths == as_ever.deaths && still.frames == as_ever.frames, "which changes nothing in the game");

	check(!strcmp(level_name(1, NULL), "DRYDOCK AT LIVERPOOL"), "level 1 had its name of 2010");
	check(!strcmp(level_name(1, whaley_current_titles), "AN AFRICAN SETTING"), "level 1 has today's name when asked");
	check(!strcmp(level_name(2, NULL), "LIFE LINE"), "level 2 had its name of 2010");
	check(!strcmp(level_name(2, whaley_current_titles), "THE CREATION"), "level 2 has today's name when asked");
	embedded();
	return failures ? 1 : 0;
}
