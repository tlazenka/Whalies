/*
 * What an SQLite file of runs (runs/) says about the world, held to the game:
 * every map, and while every run is played again from the file, after every
 * frame, or every Nth, everything that there is -- the whale, the coins that
 * are left, the flames that burn, the bubbles.
 *
 *     whaley_scenes FILE [N]
 */
#include <stdlib.h>
#include <string.h>

#include "whaley_runs.h"

static whaley_runs *file;
static sqlite3_stmt *scene;
static long long run;
static long every = 1, drawn, frames, things, wrong;

static int maps(void)
{
	sqlite3_stmt *st;
	int bad = 0, n = 0;
	sqlite3_prepare_v2(whaley_runs_sqlite(file), "SELECT kind FROM tile WHERE map = ? AND x = ? AND y = ?", -1, &st, NULL);
	for (int map = 0; map < 12; map++) {
		whaley_tilemap t;
		whaley_level_tilemap(map, &t);
		for (int i = 0; i < t.map_w * t.map_h; i++) {
			const char *want = t.meta[i] == t.wall ? "wall" : t.meta[i] == t.ground ? "ground" : NULL;
			sqlite3_reset(st);
			sqlite3_bind_int(st, 1, map);
			sqlite3_bind_int(st, 2, i % t.map_w);
			sqlite3_bind_int(st, 3, t.map_h - 1 - i / t.map_w);
			const char *kind = sqlite3_step(st) == SQLITE_ROW ? (const char *)sqlite3_column_text(st, 0) : NULL;
			if (!want != !kind || (want && strcmp(want, kind))) bad++;
			n += kind != NULL;
		}
	}
	sqlite3_finalize(st);
	printf("12 maps with %d tiles%s\n", n, bad ? ": NOT THOSE OF THE GAME" : "");
	return bad;
}

static bool is(int column, double x) { return sqlite3_column_double(scene, column) == x; }

/* Is there a thing like this in the game?  Each one that is found is crossed out in `seen`. */
static bool there(const whaley_level_view *v, const char *kind, int id, char *seen)
{
	const char *state = (const char *)sqlite3_column_text(scene, 5);
	int i = 0;
	if (!strcmp(kind, "whale")) {
		static const char *const airs[] = { "rests", "rises", "sinks", "falls" };
		return !seen[0]++ && is(2, v->x) && is(3, v->y) && state && !strcmp(state, airs[v->air_mode]);
	}
	if (!strcmp(kind, "coin")) {
		while (i < v->ncoins && v->coins[i].id != id) i++;
		return i < v->ncoins && !seen[1 + i]++ && is(2, v->coins[i].x) && is(3, v->coins[i].y);
	}
	if (!strcmp(kind, "flame")) {
		return id < v->nflames && !seen[1 + v->ncoins + id]++ && v->flames[id].active && is(2, v->flames[id].x) && is(3, v->flames[id].y);
	}
	if (!strcmp(kind, "bubble")) {
		while (i < v->nbubbles && v->bubbles[i].id != id) i++;
		return i < v->nbubbles && !seen[1 + v->ncoins + v->nflames + i]++ && is(2, v->bubbles[i].x) && is(3, v->bubbles[i].y)
		       && is(4, v->bubbles[i].radius) && (v->bubbles[i].held != 0) == (state != NULL);
	}
	return !strcmp(kind, "goal");
}

static void compare(session *s, int drew)
{
	whaley_level_view v[8];
	int levels = whaley_level_views(s->game, v, 8), at = 0, n = 0, burning = 0;
	if (!drew || drawn++ % every) return;
	frames++;
	for (int i = 1; i < levels; i++) if (v[i].scene > v[at].scene) at = i;       /* the one that the file has */
	char *seen = calloc((size_t)(levels ? 1 + v[at].ncoins + v[at].nflames + v[at].nbubbles : 1), 1);
	if (!seen) abort();
	sqlite3_reset(scene);
	sqlite3_bind_int64(scene, 1, run);
	sqlite3_bind_int64(scene, 2, s->refreshes);
	while (sqlite3_step(scene) == SQLITE_ROW) {
		const char *kind = (const char *)sqlite3_column_text(scene, 0);
		if (levels && there(&v[at], kind, sqlite3_column_int(scene, 1), seen)) { n++; continue; }
		if (wrong++ < 10) printf("run %lld, refresh %ld: %s %d is not in the game like this\n", run, s->refreshes, kind,
		                         sqlite3_column_int(scene, 1));
	}
	for (int i = 0; levels && i < v[at].nflames; i++) burning += v[at].flames[i].active != 0;
	int want = levels ? 2 + v[at].ncoins + burning + v[at].nbubbles : 0;
	if (n != want && wrong++ < 10) printf("run %lld, refresh %ld: %d things and not %d\n", run, s->refreshes, n, want);
	things += n;
	free(seen);
}

int main(int argc, char **argv)
{
	sqlite3_stmt *st;
	if (argc == 3) every = atol(argv[2]);
	file = argc >= 2 && argc <= 3 && every > 0 ? whaley_runs_open(argv[1]) : NULL;
	if (!file) { fprintf(stderr, "usage: %s FILE [N]\n", argv[0]); return 2; }
	int bad = maps();
	sqlite3 *db = whaley_runs_sqlite(file);
	static const char question[] = "SELECT kind, id, x, y, radius, state FROM scene WHERE run = ? AND refresh = ?";
	if (sqlite3_prepare_v2(db, question, -1, &scene, NULL) != SQLITE_OK) {
		fprintf(stderr, "%s\n", sqlite3_errmsg(db));
		return 1;
	}
	int runs = 0;
	for (;;) {
		sqlite3_prepare_v2(db, "SELECT min(id) FROM run WHERE id > ?", -1, &st, NULL);
		sqlite3_bind_int64(st, 1, run);
		sqlite3_step(st);
		bool over = sqlite3_column_type(st, 0) == SQLITE_NULL;
		run = sqlite3_column_int64(st, 0);
		sqlite3_finalize(st);
		if (over) break;
		session s = { .refreshed = compare };
		whaley_config cfg;
		if (!whaley_runs_start(file, run, &cfg)) return 1;
		session_start(&s, &cfg, false, false);
		compare(&s, 1);
		if (!whaley_runs_play(file, run, &s)) return 1;
		session_end(&s);
		runs++;
	}
	sqlite3_finalize(scene);
	printf("%d runs, %ld frames with %ld things%s\n", runs, frames, things, wrong ? ": NOT ALWAYS THOSE OF THE GAME" : "");
	return !whaley_runs_close(file) || bad || wrong || !frames;
}
