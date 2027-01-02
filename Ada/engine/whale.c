/*
 * The whale that Ada's machine moves (see whale.h).
 */
#include "whale.h"

enum { TAP_LASTS = 6 };                /* refreshes, a tenth of a second */
enum { TILE = 32 };                    /* points, and the whale is as large */

/* Looks where the whale is. After the goal there is no level any more, and so it stays where it was. */
void whale_look(whale *w)
{
	whaley_level_view v;
	if (w->arrived || !whaley_level_views(w->session.game, &v, 1)) return;
	w->across = (int64_t)v.x / TILE;                       /* its middle, and for how high it is, where it stands */
	w->height = (int64_t)(v.y - TILE / 2) / TILE;
	w->coins = v.ncoins;
	w->dead = v.dead;
	w->arrived = v.won;
}

/* Time goes by, until a flame burns the whale. For whoever waits after that it goes on, and the whale is back at its last coin. */
engine_exception whale_pass(whale *w, int64_t refreshes)
{
	for (; refreshes > 0; refreshes--) {
		bool dead = w->dead;
		session_refresh(&w->session);
		w->session.asked(&w->session);
		w->waited++;
		whale_look(w);
		if (w->dead && !dead) return RAISED_BURNT;
	}
	return RAISED_NOTHING;
}

/* Where on the screen a tap puts a bubble under this end of the whale. A finger can come down on the whale or a little below it, but
 * not on another bubble, as that is what it would take hold of then. Idris aims the same way: see `aim` in Idris/src/Whale/World.idr. */
static bool aim(whale *w, int side, double *over, double *down)
{
	static const int ups[] = { 24, 16, -20, -32 };
	const double width = whaley_screen_width(w->session.game), height = whaley_screen_height(w->session.game);
	whaley_level_view v;
	if (!whaley_level_views(w->session.game, &v, 1)) return false;
	for (int i = 0; i < 4; i++)
		for (int aside = 8; aside <= 152; aside += 16) {
			double x = v.x + (side ? aside : -aside), y = v.y - TILE / 2 + ups[i];
			bool clear = true;
			for (int b = 0; b < v.nbubbles; b++) {
				double dx = v.bubbles[b].x - x, dy = v.bubbles[b].y - y;
				if (dx * dx + dy * dy < 30 * 30) clear = false;
			}
			*over = x + v.layer_x;
			*down = height - (y + v.layer_y);
			if (clear && *over > 0 && *over < width && *down > 32 && *down < height) return true;       /* above 32 is the bar */
		}
	return false;
}

void whale_touch(whale *w, int side)
{
	double x, y;
	if (w->down || w->arrived || !aim(w, side, &x, &y)) return;
	w->down = true;
	w->x = (int)(x + 0.5);
	w->y = (int)(y + 0.5);
	if (w->script) fprintf(w->script, "wait %ld\n", w->waited);
	w->waited = 0;
	session_touch(&w->session, 'b', w->x, w->y);
}

void whale_lift(whale *w)
{
	if (!w->down) return;
	w->down = false;
	session_touch(&w->session, 'e', w->x, w->y);
	if (w->script) fprintf(w->script, "tap %g %g %ld\n", w->x, w->y, w->waited);
	w->waited = 0;
}

static engine_exception tap(void *context, int side)
{
	whale_touch(context, side);
	const engine_exception raised = whale_pass(context, TAP_LASTS);
	whale_lift(context);
	return raised;
}

static engine_exception wait_for(void *context, int64_t ticks) { return whale_pass(context, ticks); }

static int64_t across(void *context) { return ((whale *)context)->across; }
static int64_t height(void *context) { return ((whale *)context)->height; }
static int64_t coins(void *context) { return ((whale *)context)->coins; }

engine_game whale_game(whale *w)
{
	return (engine_game){ .tap = tap, .wait = wait_for, .across = across, .height = height, .coins = coins, .context = w };
}

void whale_start(whale *w, int level, void (*told)(session *s, const char *line), FILE *script)
{
	whaley_config cfg = { .start_level = level, .start_mode = WHALEY_MODE_NORMAL, .titles = whaley_current_titles };
	*w = (whale){ .session = { .told = told }, .script = script };
	session_start(&w->session, &cfg, false, true);
	session_tell(&w->session);
	whale_look(w);
	if (script) fprintf(script, "level %d %d\n", level, WHALEY_MODE_NORMAL);
}

void whale_end(whale *w)
{
	if (w->script) fprintf(w->script, "wait %ld\n# The program has ended. A little more, for whoever looks on:\nwait 120\n", w->waited);
	session_end(&w->session);
}
