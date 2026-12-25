/*
 * What the core and the look can do beyond the game of 2010, which no trace
 * of that game can check: the invincible whale, today's titles, the look for
 * players who want less motion.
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

	check(!strcmp(level_name(2, NULL), "LIFE LINE"), "level 2 had its name of 2010");
	check(!strcmp(level_name(2, whaley_current_titles), "THE CREATION"), "level 2 has today's name when asked");
	return failures ? 1 : 0;
}
