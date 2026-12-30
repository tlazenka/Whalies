/*
 * Whaley -- a game of the log, played again (see whaley_replay.h).
 */
#include "whaley_replay.h"

#include <stdlib.h>
#include <string.h>

#include "whaley_log.h"

struct whaley_replay {
	sqlite3 *log;
	int64_t session, asked;                /* the one that is played, and the one that somebody has asked for last, */
	bool had;                              /* and whether that was there */
	again *game;                           /* NULL if that session can't be played again */
	int64_t first;                         /* the session that the game has begun with, */
	long began;                            /* and the ticks that it has had before this one */
	int inputs;                            /* so many it has got, */
	long known;                            /* and so far it can go with them */
	char *save;
	eventlog *mine;                        /* this one is being played here, and is written there, until it ends */
	bool plays;                            /* just now, and not resting */
	int64_t played;                        /* the ticks of the games before this one */
};

whaley_replay *whaley_replay_open(sqlite3 *log)
{
	whaley_replay *r = calloc(1, sizeof *r);
	if (r) r->log = log;
	return r;
}

int64_t whaley_replay_played(const whaley_replay *r) { return r->played + (r->game ? again_played(r->game) : 0); }

static void forget(whaley_replay *r)
{
	int64_t played;
	whaley_replay_rest(r, true);
	played = whaley_replay_played(r);
	again_end(r->game);
	free(r->save);
	*r = (whaley_replay){ .log = r->log, .asked = r->asked, .had = r->had, .played = played };
}

void whaley_replay_close(whaley_replay *r)
{
	if (!r) return;
	forget(r);
	free(r);
}

static sqlite3_stmt *ask(whaley_replay *r, const char *sql, int64_t session)
{
	sqlite3_stmt *st = NULL;
	if (sqlite3_prepare_v2(r->log, sql, -1, &st, NULL) != SQLITE_OK) return NULL;
	sqlite3_bind_int64(st, 1, session);
	return st;
}

bool whaley_replay_has(whaley_replay *r, int64_t session)
{
	sqlite3_stmt *st;
	if (r->session == session && r->game) return true;
	if (r->asked == session && r->had) return true;
	st = ask(r, "SELECT 1 FROM main.start WHERE session = ?1 UNION ALL SELECT 1 FROM main.divergence WHERE session = ?1", session);
	r->asked = session;
	r->had = st && sqlite3_step(st) == SQLITE_ROW;
	sqlite3_finalize(st);
	return r->had;
}

/* The session ?1, and those that it has come from: how many ticks the game had before each, and up to which tick of it that counts */
#define LINE "WITH RECURSIVE line (session, began, until) AS (SELECT ?1, coalesce((SELECT began FROM main.divergence WHERE session = ?1), 0), NULL " \
	"UNION ALL SELECT parent, line.began - tick, tick FROM line JOIN main.divergence USING (session)) "

/* Gives it what a statement has, and returns the number of the last. If there is nothing, that is still the one before, `last`. */
static int give(whaley_replay *r, sqlite3_stmt *st, int last)
{
	while (st && sqlite3_step(st) == SQLITE_ROW) {
		again_input in = { (long)sqlite3_column_int64(st, 0), "", sqlite3_column_double(st, 2), sqlite3_column_double(st, 3) };
		snprintf(in.kind, sizeof in.kind, "%s", (const char *)sqlite3_column_text(st, 1));
		again_give(r->game, &in, 1);
		last = sqlite3_column_int(st, 4);
	}
	sqlite3_finalize(st);
	return last;
}

static again *start(whaley_replay *r)
{
	sqlite3_stmt *st = ask(r, LINE "SELECT screen, level, mode, titles, save, game <> 'whaley10', id, (SELECT began FROM line WHERE until IS NULL) "
	                       "FROM line JOIN main.start USING (session) JOIN main.session ON id = session", r->session);
	again *a = NULL;
	if (st && sqlite3_step(st) == SQLITE_ROW) {
		whaley_config cfg = { 320, sqlite3_column_int(st, 0), sqlite3_column_int(st, 1), sqlite3_column_int(st, 2), NULL, 0,
		                      sqlite3_column_int(st, 3) == 2010 ? NULL : whaley_current_titles };
		if (sqlite3_column_type(st, 4) != SQLITE_NULL) {
			const void *text = sqlite3_column_text(st, 4);
			cfg.save_size = (size_t)sqlite3_column_bytes(st, 4);
			r->save = malloc(cfg.save_size + 1);
			if (r->save) cfg.save_data = memcpy(r->save, text, cfg.save_size + 1);
		}
		a = again_start(&cfg, sqlite3_column_int(st, 5) != 0);
		r->first = sqlite3_column_int64(st, 6);
		r->began = (long)sqlite3_column_int64(st, 7);
	}
	sqlite3_finalize(st);
	return a;
}

/* What the log has of it by now. How far it has got comes first: what was given before that is in the log then. While it is still being
 * played, more can come for its last tick. */
static void learn(whaley_replay *r)
{
	sqlite3_stmt *st = ask(r, "SELECT ticks - (ended_at IS NULL) FROM main.session WHERE id = ?1", r->session);
	long known = r->known;
	if (st && sqlite3_step(st) == SQLITE_ROW) known = (long)sqlite3_column_int64(st, 0);
	sqlite3_finalize(st);
	if (known <= r->known) return;
	st = ask(r, "SELECT ?3 + tick, kind, x, y, id FROM main.input WHERE session = ?1 AND id > ?2 ORDER BY id", r->session);
	if (!st) return;
	sqlite3_bind_int(st, 2, r->inputs);
	sqlite3_bind_int64(st, 3, r->began);
	r->inputs = give(r, st, r->inputs);
	r->known = known;
}

bool whaley_replay_go(whaley_replay *r, int64_t session, long tick, long most)
{
	if (!whaley_replay_has(r, session)) return false;
	if (session != r->session) {
		forget(r);
		r->session = session;
		r->game = start(r);
		/* What it was given in the sessions that it has come from, as far as they count */
		if (r->game) give(r, ask(r, LINE "SELECT line.began + tick, kind, x, y, id FROM line JOIN main.input USING (session) WHERE tick < until ORDER BY line.began, id", session), 0);
	}
	if (!r->game) return false;
	if (tick > r->known && !r->mine) learn(r);
	return again_go(r->game, r->began + (tick < 0 ? 0 : tick < r->known ? tick : r->known), most);
}

long whaley_replay_at(const whaley_replay *r) { return r->game ? again_at(r->game) - r->began : 0; }
int64_t whaley_replay_session(const whaley_replay *r) { return r->game ? r->session : 0; }
again *whaley_replay_game(whaley_replay *r) { return r->game; }

/* ---- somebody plays it on ---- */

/* They may have looked at something before, meanwhile, and then nobody hears of it any more. */
static void go_to_end(whaley_replay *r)
{
	again_go(r->game, r->began + r->known, 0);
	if (!again_told(r->game)) whaley_log_go_on(r->game);
}

int64_t whaley_replay_diverge(whaley_replay *r, eventlog *log)
{
	const long tick = whaley_replay_at(r);
	int64_t mine;
	if (!r->game || !log) return 0;
	if (r->plays && tick == r->known) return r->session;
	if (r->mine && tick == r->known) {
		whaley_log_go_on(r->game);
		r->plays = true;
		return r->session;
	}
	mine = whaley_log_diverge(log, r->game, r->session, tick, r->first);
	if (!mine) return 0;
	r->session = mine;
	r->began = again_at(r->game);
	r->inputs = 0;
	r->known = 0;
	r->mine = log;
	r->plays = true;
	/* A finger that was down in the other session isn't in this one. */
	if (again_held(r->game)) again_touch(r->game, 'c', 0, 0);
	return mine;
}

void whaley_replay_touch(whaley_replay *r, char what, double x, double y)
{
	if (r->plays) again_touch(r->game, what, x, y);
}

void whaley_replay_on(whaley_replay *r, int ticks)
{
	if (!r->plays) return;
	go_to_end(r);
	r->known += ticks;
	again_go(r->game, r->began + r->known, 0);
}

void whaley_replay_rest(whaley_replay *r, bool ends)
{
	if (r->plays) {
		go_to_end(r);
		if (again_held(r->game)) again_touch(r->game, 'c', 0, 0);
		if (again_waits(r->game)) whaley_replay_on(r, 1);
		again_tell(r->game, NULL);
		eventlog_keep(r->mine);
		r->plays = false;
	}
	if (!ends || !r->mine) return;
	eventlog_end(r->mine);
	r->mine = NULL;
}
