/*
 * Writes the players that Ada asks about in the end: Ada/whaley/players.sql. There are fifty, and nobody has to be asked, as they are
 * made up. What comes of it is not: each of them plays Gray Whale in C, five times, by the plan that Idris has written for the first four
 * coins of level 1 (Ada/whaley/steps.sql). They tap as exactly as they can, and every time a little better.
 *
 *     ada_players > Ada/whaley/players.sql
 *
 * As a test, what it writes has to be what is there.
 */
#include <math.h>
#include <sqlite3.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "whaley.h"
#include "whaley_log.h"

enum { STEPS = 32, PLAYERS = 50, TRIES = 5, COINS = 4, TAP_LASTS = 6, TILE = 32 };

static struct { int waits; bool right; } steps[STEPS];
static int step_count;

static const char *const names[PLAYERS] = {
	"Amara", "Anton", "Beatriz", "Bram", "Chiyo", "Clara", "Davit", "Dele", "Edda", "Emil", "Farah", "Felix", "Goran", "Greta", "Hana", "Henrik",
	"Ines", "Ivo", "Jaya", "Jonas", "Kaia", "Kofi", "Lena", "Luis", "Maeve", "Milo", "Nadia", "Noor", "Olga", "Omar", "Paula", "Piotr", "Queenie",
	"Quentin", "Ravi", "Rosa", "Selma", "Soren", "Tala", "Tomas", "Uma", "Ursula", "Vera", "Viktor", "Wanda", "Wim", "Xenia", "Yusuf", "Zelda", "Zoran"
};

/* What else somebody plays, and so many ticks is a tap of theirs too late at most. Of the harp there is one, whom Ada leaves out. */
static const struct { const char *plays; int late; } others[] = { { "drums", 12 }, { "piano", 24 }, { "nothing", 56 }, { "harp", 30 } };
enum { HARPIST = 36 };

static unsigned dice;
static int up_to(int most) { return (int)(((dice = dice * 1103515245u + 12345u) >> 16) % (unsigned)(most + 1)); }

/* Where a finger puts a bubble under this end of the whale, and not onto one that is there: as Ada/engine/whale.c has it */
static bool aim(whaley *g, const whaley_level_view *v, bool right, double *over, double *down)
{
	static const int ups[] = { 24, 16, -20, -32 };
	const double width = whaley_screen_width(g), height = whaley_screen_height(g);
	for (int i = 0; i < 4; i++)
		for (int aside = 8; aside <= 152; aside += 16) {
			const double x = v->x + (right ? aside : -aside), y = v->y - TILE / 2 + ups[i];
			bool clear = true;
			for (int b = 0; b < v->nbubbles; b++) {
				const double dx = v->bubbles[b].x - x, dy = v->bubbles[b].y - y;
				if (dx * dx + dy * dy < 30 * 30) clear = false;
			}
			*over = floor(x + v->layer_x + 0.5);
			*down = floor(height - (y + v->layer_y) + 0.5);
			if (clear && *over > 0 && *over < width && *down > 32 && *down < height) return true;
		}
	return false;
}

/* One time that somebody follows the plan. They know when each tap is to come, whatever has become of the one before. */
static void play(int late, int *coins, bool *burnt, int *ticks)
{
	const whaley_config cfg = { .screen_width = 320, .screen_height = 568, .start_level = 1, .start_mode = WHALEY_MODE_NORMAL };
	whaley *g = whaley_create(&cfg);
	whaley_level_view v;
	int planned = steps[0].waits, next = planned + up_to(late), lift = 0, step = 0, had = -1, n = 0;
	*coins = 0;
	*burnt = false;
	while (*coins < COINS && !*burnt && (step < step_count || n < planned + 300)) {
		if (!lift && step < step_count && n == next) {
			double x, y;
			if (whaley_level_views(g, &v, 1) && aim(g, &v, steps[step].right, &x, &y)) whaley_touch_began(g, x, y);
			lift = n + TAP_LASTS;
		} else if (lift && n == lift) {
			whaley_touch_ended(g);
			lift = 0;
			planned += TAP_LASTS;
			if (++step < step_count) {
				planned += steps[step].waits;
				/* A little too early happens as well. */
				next = planned + up_to(late) - late / 4;
				if (next < n + 1) next = n + 1;
			}
		}
		whaley_vsync(g, ++n * WHALEY_FRAME_TIME);
		if (!whaley_level_views(g, &v, 1)) continue;
		if (had < 0) had = v.ncoins;
		*coins = had - v.ncoins;
		*burnt = v.dead;
	}
	*ticks = n;
	whaley_destroy(g);
}

int main(void)
{
	eventlog *log = whaley_log_open(NULL, NULL, 0);
	sqlite3_stmt *st = NULL;
	int plays[PLAYERS], hands[PLAYERS];
	if (!log || sqlite3_prepare_v2(eventlog_sqlite(log), "SELECT waits, side = 'right' FROM step ORDER BY id", -1, &st, NULL) != SQLITE_OK) return 1;
	while (step_count < STEPS && sqlite3_step(st) == SQLITE_ROW) {
		steps[step_count].waits = sqlite3_column_int(st, 0);
		steps[step_count++].right = sqlite3_column_int(st, 1) != 0;
	}
	sqlite3_finalize(st);
	if (!step_count) return 1;

	printf("-- Fifty players who are made up, and what has come of it when they followed the plan of steps.sql. Ada/tests/players.c has written this.\n"
	       "INSERT INTO player (name, plays) VALUES\n");
	dice = 1843;
	for (int i = 0; i < PLAYERS; i++) {
		plays[i] = i == HARPIST ? 3 : (i * 7 + i / 9) % 3;
		hands[i] = others[plays[i]].late * (6 + up_to(8)) / 10;                /* some are better than others */
		printf("('%s', '%s')%s\n", names[i], others[plays[i]].plays, i < PLAYERS - 1 ? "," : ";");
	}
	printf("INSERT INTO attempt (id, player, try, coins, burnt, ticks) VALUES\n");
	for (int i = 0; i < PLAYERS * TRIES; i++) {
		/* The first time they all do together, then the second. */
		const int who = (i % PLAYERS * 23 + 5) % PLAYERS, try = i / PLAYERS;
		int coins, ticks;
		bool burnt;
		play(hands[who] * (10 - try) / 10, &coins, &burnt, &ticks);
		printf("(%d, '%s', %d, %d, %d, %d)%s\n", i + 1, names[who], try + 1, coins, burnt, ticks, i < PLAYERS * TRIES - 1 ? "," : ";");
	}
	eventlog_close(log);
	return 0;
}
