/*
 * Whaley -- runs in an SQLite file (see whaley_runs.h and schema.sql).
 */
#include "whaley_runs.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "wy_data.h"
#include "whaley_schema.h"             /* schema.sql, which CMake makes a string of */

#define A_WHILE 120                    /* refreshes in a transaction: what a crash costs at most */

typedef struct { int id, held, bounces; double x, y, radius; } bubble;

enum {
	ADD_INPUT, ADD_WISH, ADD_LIFE, ADD_MISSING, ADD_TURN, ADD_FRAME, ADD_BUBBLE, ADD_EVENT,
	END_LIFE, HOW_LIFE, LENGTH, STATEMENTS
};

struct whaley_runs {
	sqlite3 *db;
	bool failed, recorded;
	sqlite3_stmt *statements[STATEMENTS];
	/* the run that is being recorded */
	long long run;
	session *s;
	long long inputs, wishes, events;
	int life;                      /* the last one, by the game's own count */
	bubble *bubbles;               /* of that one, as they are in the file */
	int nbubbles, capbubbles;
	int lit[2];                    /* whether its flames burn that take turns: the even ones, and the odd ones */
	long begun;                    /* the refresh with which this transaction began */
	/* what whaley_runs_start() has handed out */
	char *save;
};

/* ---- SQLite ---- */

static bool check(whaley_runs *r, int status)
{
	if (status == SQLITE_OK || status == SQLITE_ROW || status == SQLITE_DONE) return true;
	if (!r->failed) {
		fprintf(stderr, "%s: %s%s\n", sqlite3_db_filename(r->db, NULL), sqlite3_errmsg(r->db),
		        (status & 0xFF) == SQLITE_BUSY ? ". Another game is being written to it" : "");
	}
	r->failed = true;
	return false;
}

static bool execute(whaley_runs *r, const char *sql) { return check(r, sqlite3_exec(r->db, sql, NULL, NULL, NULL)); }

/* what: i for a long long, n for one that is nothing below 0, d for a double, t for a string, or NULL; - for nothing at all.
 * Values that there is no more letter for are left out. */
static void bind_all(whaley_runs *r, sqlite3_stmt *st, const char *what, va_list values)
{
	for (int i = 1; *what; what++, i++) {
		long long n = *what == 'i' || *what == 'n' ? va_arg(values, long long) : -1;
		if (*what == 'i' || n >= 0) check(r, sqlite3_bind_int64(st, i, n));
		else if (*what == 'd') check(r, sqlite3_bind_double(st, i, va_arg(values, double)));
		else if (*what == 't') check(r, sqlite3_bind_text(st, i, va_arg(values, const char *), -1, SQLITE_TRANSIENT));
		else check(r, sqlite3_bind_null(st, i));
	}
}

static sqlite3_stmt *prepare(whaley_runs *r, const char *sql)
{
	sqlite3_stmt *st = NULL;
	check(r, sqlite3_prepare_v2(r->db, sql, -1, &st, NULL));
	return st;
}

static void add(whaley_runs *r, int statement, const char *what, ...)
{
	static const char *const sql[STATEMENTS] = {
		"INSERT INTO input (run, n, refresh, kind, who, x, y) VALUES (?, ?, ?, ?, ?, ?, ?)",
		"INSERT INTO wish (run, n, refresh, kind, x, y) VALUES (?, ?, ?, ?, ?, ?)",
		"INSERT INTO life (run, id, map, mode, started, ended) VALUES (?1, ?2, ?3, ?4, ?5, ?5)",
		"INSERT INTO missing (run, life, coin) VALUES (?, ?, ?)",
		"INSERT INTO turn (run, life, burns, refresh, lit) VALUES (?, ?, ?, ?, ?)",
		"INSERT INTO frame (run, refresh, digest, life, tick, x, y, air) VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
		"INSERT INTO bubble (run, life, id, refresh, x, y, radius, held, bounces) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
		("INSERT INTO event (run, n, refresh, life, tick, kind, thing, side, amount, who, x, y) "
		 "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"),
		"UPDATE life SET ended = ?3 WHERE run = ?1 AND id = ?2",
		"UPDATE life SET how = ?3 WHERE run = ?1 AND id = ?2",
		"UPDATE run SET refreshes = ?2 WHERE id = ?1",
	};
	va_list values;
	if (r->failed) return;
	if (!r->statements[statement]) r->statements[statement] = prepare(r, sql[statement]);
	sqlite3_stmt *st = r->statements[statement];
	if (!st) return;
	va_start(values, what);
	bind_all(r, st, what, values);
	va_end(values);
	check(r, sqlite3_step(st));
	sqlite3_reset(st);
}

static void once(whaley_runs *r, const char *sql, const char *what, ...)
{
	va_list values;
	sqlite3_stmt *st = r->failed ? NULL : prepare(r, sql);
	if (!st) return;
	va_start(values, what);
	bind_all(r, st, what, values);
	va_end(values);
	check(r, sqlite3_step(st));
	sqlite3_finalize(st);
}

/* ---- the world ---- */

static void add_thing(whaley_runs *r, int map, const char *kind, int id, double x, double y, const char *burns)
{
	once(r, "INSERT INTO thing (map, kind, id, x, y, burns) VALUES (?, ?, ?, ?, ?, ?)", "itiddt",
	     (long long)map, kind, (long long)id, x, y, burns);
}

/* What is where when a level starts is what the game says; when flames burn and where the goal is only its data. */
static void add_world(whaley_runs *r)
{
	for (int map = 0; map < WY_LEVEL_VARIANTS * WY_NUM_LEVELS; map++) {
		const wy_levelinfo *l = &wy_levels[map];
		int level = map % WY_NUM_LEVELS + 1;
		whaley_config cfg = { 320, map < WY_NUM_LEVELS ? 480 : 568, level, WHALEY_MODE_NORMAL, NULL, 0, NULL };
		whaley_level_view v;
		once(r, "INSERT INTO map (id, level, screen, title, width, height, water) VALUES (?, ?, ?, ?, ?, ?, ?)", "iiitiii",
		     (long long)map, (long long)level, (long long)cfg.screen_height, whaley_current_titles[level - 1],
		     (long long)l->map_w, (long long)l->map_h, (long long)(level > 3));
		for (int i = 0; i < l->map_w * l->map_h; i++) {
			if (l->meta[i] != l->gid_wall && l->meta[i] != l->gid_ground) continue;
			once(r, "INSERT INTO tile (map, x, y, kind) VALUES (?, ?, ?, ?)", "iiit", (long long)map, (long long)(i % l->map_w),
			     (long long)(l->map_h - 1 - i / l->map_w), l->meta[i] == l->gid_wall ? "wall" : "ground");
		}
		whaley *g = whaley_create(&cfg);
		if (whaley_level_views(g, &v, 1) == 1) {
			add_thing(r, map, "whale", 0, v.x, v.y, NULL);
			add_thing(r, map, "goal", 0, l->goal_x + 16, l->goal_y + 16, NULL);
			for (int i = 0; i < v.nbubbles; i++) add_thing(r, map, "bubble", v.bubbles[i].id, v.bubbles[i].x, v.bubbles[i].y, NULL);
			for (int i = 0; i < v.ncoins; i++) add_thing(r, map, "coin", v.coins[i].id, v.coins[i].x, v.coins[i].y, NULL);
			for (int i = 0; i < v.nflames; i++) {
				int phase = l->flames[i].phase;
				add_thing(r, map, "flame", i, v.flames[i].x, v.flames[i].y, phase < 0 ? "always" : phase ? "odd" : "even");
			}
		}
		whaley_destroy(g);
	}
}

/* the one that is the answer, or -1 if there is none */
static long long number(whaley_runs *r, const char *sql)
{
	sqlite3_stmt *st = prepare(r, sql);
	long long n = st && sqlite3_step(st) == SQLITE_ROW ? sqlite3_column_int64(st, 0) : -1;
	check(r, sqlite3_finalize(st));
	return n;
}

whaley_runs *whaley_runs_open(const char *path)
{
	whaley_runs *r = calloc(1, sizeof *r);
	if (!r) abort();
	if (sqlite3_open(path, &r->db) != SQLITE_OK) {
		fprintf(stderr, "%s: %s\n", path, sqlite3_errmsg(r->db));
		sqlite3_close(r->db);
		free(r);
		return NULL;
	}
	sqlite3_busy_timeout(r->db, 5000);
	execute(r, "PRAGMA foreign_keys = ON");
	static const char tables[] = "SELECT count(*) FROM sqlite_schema";
	if (!r->failed && number(r, tables) == 0) {
		execute(r, "BEGIN IMMEDIATE");
		if (number(r, tables) == 0) {            /* if nobody else has been quicker */
			execute(r, whaley_schema);
			if (!r->failed) add_world(r);
		}
		execute(r, r->failed ? "ROLLBACK" : "COMMIT");
	}
	if (!r->failed && (number(r, "PRAGMA application_id") != 1466458476 || number(r, "PRAGMA user_version") != 1)) {
		fprintf(stderr, "%s: this is an SQLite file, but not one of Gray Whale's runs\n", path);
		r->failed = true;
	}
	if (r->failed) { whaley_runs_close(r); return NULL; }
	return r;
}

sqlite3 *whaley_runs_sqlite(whaley_runs *r) { return r->db; }

/* ---- recording ---- */

unsigned long long whaley_runs_item(const char *key, size_t key_length, const char *value)
{
	uint64_t h = 14695981039346656037ULL;                             /* FNV-1a of key=value, and then stirred */
	for (size_t i = 0; i < key_length; i++) h = (h ^ (unsigned char)key[i]) * 1099511628211ULL;
	h = (h ^ '=') * 1099511628211ULL;
	for (; *value; value++) h = (h ^ (unsigned char)*value) * 1099511628211ULL;
	h = (h ^ h >> 33) * 0xff51afd7ed558ccdULL;
	h = (h ^ h >> 33) * 0xc4ceb9fe1a85ec53ULL;
	return h ^ h >> 33;
}

static void add_item(void *sum, const char *key, const char *value)
{
	*(unsigned long long *)sum += whaley_runs_item(key, strlen(key), value);
}

unsigned long long whaley_runs_digest(whaley *g)
{
	unsigned long long sum = 0;
	whaley_dump_state(g, add_item, &sum);
	return sum;
}

/* the level that a player looks at: while one takes the place of another, the new one */
static bool looked_at(whaley *g, whaley_level_view *v)
{
	whaley_level_view views[8];
	int n = whaley_level_views(g, views, 8), newest = 0;
	for (int i = 1; i < n; i++) if (views[i].scene > views[newest].scene) newest = i;
	if (n) *v = views[newest];
	return n > 0;
}

/* Bubbles keep their order.  Of those that have changed there is a new row; what has become of one that is gone is an event. */
static void note_bubbles(whaley_runs *r, const whaley_level_view *v)
{
	int old = 0;
	if (v->nbubbles > r->capbubbles) {
		r->capbubbles = v->nbubbles * 2;
		r->bubbles = realloc(r->bubbles, sizeof *r->bubbles * (size_t)r->capbubbles);
		if (!r->bubbles) abort();
	}
	bubble *now = malloc(sizeof *now * (size_t)(v->nbubbles + 1));
	if (!now) abort();
	for (int i = 0; i < v->nbubbles; i++) {
		const whaley_bubble_view *b = &v->bubbles[i];
		now[i] = (bubble){ b->id, b->held, b->bounces, b->x, b->y, b->radius };
		while (old < r->nbubbles && r->bubbles[old].id < b->id) old++;
		const bubble *o = old < r->nbubbles && r->bubbles[old].id == b->id ? &r->bubbles[old] : NULL;
		if (o && o->x == b->x && o->y == b->y && o->radius == b->radius && o->held == b->held && o->bounces == b->bounces)
			continue;
		add(r, ADD_BUBBLE, "iiiidddii", r->run, (long long)v->scene, (long long)b->id, (long long)r->s->refreshes, b->x, b->y, b->radius,
		    (long long)b->held, (long long)b->bounces);
	}
	if (v->nbubbles) memcpy(r->bubbles, now, sizeof *now * (size_t)v->nbubbles);
	r->nbubbles = v->nbubbles;
	free(now);
}

/* All flames of a kind burn at the same time. */
static void note_flames(whaley_runs *r, const whaley_level_view *v)
{
	const wy_flame *flames = wy_levels[v->level].flames;
	for (int odd = 0; odd < 2; odd++) {
		int i = 0;
		while (i < v->nflames && (flames[i].phase < 0 || (flames[i].phase > 0) != odd)) i++;
		int lit = i < v->nflames && v->flames[i].active;
		if (lit == r->lit[odd]) continue;
		r->lit[odd] = lit;
		add(r, ADD_TURN, "iitii", r->run, (long long)v->scene, odd ? "odd" : "even", (long long)r->s->refreshes, (long long)lit);
	}
}

static void note_life(whaley_runs *r, const whaley_level_view *v, long long at)
{
	const wy_levelinfo *l = &wy_levels[v->level];
	int coins = 0;
	add(r, ADD_LIFE, "iiiii", r->run, (long long)v->scene, (long long)v->level, (long long)v->mode, at);
	for (int i = 0; i < l->nobjects; i++) if (l->objects[i].kind == WY_OBJ_COIN) coins++;
	for (int id = 0; id < coins; id++) {                       /* they have the numbers from 0 on */
		int i = 0;
		while (i < v->ncoins && v->coins[i].id != id) i++;
		if (i == v->ncoins) add(r, ADD_MISSING, "iii", r->run, (long long)v->scene, (long long)id);
	}
}

static void note_refresh(whaley_runs *r, session *s, int drew)
{
	whaley_level_view v = { 0 };
	long long at = s->refreshes;
	bool level = looked_at(s->game, &v);
	if (r->life && (!level || v.scene != r->life)) add(r, END_LIFE, "iii", r->run, (long long)r->life, at - 1);
	if (level && v.scene != r->life) {
		/* Mostly a new one.  But a late tap can start a level twice, and the first one stays. */
		static const char known[] = "SELECT lit FROM turn WHERE run = %lld AND life = %d AND burns = '%s' ORDER BY refresh DESC LIMIT 1";
		char sql[200];
		for (int odd = 0; odd < 2; odd++) {
			snprintf(sql, sizeof sql, known, r->run, v.scene, odd ? "odd" : "even");
			r->lit[odd] = number(r, sql) == 1;
		}
		r->nbubbles = 0;
	}
	r->life = level ? v.scene : 0;
	if (level) {
		note_bubbles(r, &v);
		note_flames(r, &v);
	}
	if (drew) {
		long long digest = (long long)whaley_runs_digest(s->game);
		add(r, ADD_FRAME, level ? "iiiiiddi" : "iii-----", r->run, at, digest,
		    (long long)v.scene, (long long)v.updates, v.x, v.y, (long long)v.air_mode);
	}
	if (at - r->begun < A_WHILE) return;
	add(r, LENGTH, "ii", r->run, at);
	if (r->life) add(r, END_LIFE, "iii", r->run, (long long)r->life, at);
	execute(r, "COMMIT; BEGIN");
	r->begun = at;
}

static void noted(session *s, const session_note *n)
{
	whaley_runs *r = s->notes;
	long long at = n->refresh;
	bool somewhere = n->kind && (!strcmp(n->kind, "began") || !strcmp(n->kind, "moved"));
	const whaley_happening *h = n->happening;
	const char *name = h ? whaley_happening_name(h->kind) : "";
	bool menu;
	switch (n->what) {
	case NOTED_INPUT:
		add(r, ADD_INPUT, somewhere ? "iiittdd" : "iiitt--", r->run, ++r->inputs, at, n->kind, n->who, n->x, n->y);
		break;
	case NOTED_WISH:
		add(r, ADD_WISH, somewhere ? "iiitdd" : "iiit--", r->run, ++r->wishes, at, n->kind, n->x, n->y);
		break;
	case NOTED_REFRESH:
		note_refresh(r, s, n->drew);
		break;
	case NOTED_HAPPENING:
		if (h->kind == WHALEY_LEVEL_STARTED) {
			whaley_level_view views[8];
			int k = whaley_level_views(s->game, views, 8);
			while (k-- > 0) if (views[k].scene == h->scene) note_life(r, &views[k], at);
		}
		menu = h->level < 0;
		add(r, ADD_EVENT, menu ? "iiinitniit--" : "iiinitniitdd", r->run, ++r->events, at, menu ? -1LL : (long long)h->scene,
		    (long long)h->tick, name, (long long)h->id, (long long)h->side, (long long)h->amount, n->who, h->x, h->y);
		if (h->kind == WHALEY_DIED || h->kind == WHALEY_LEVEL_COMPLETED) add(r, HOW_LIFE, "iit", r->run, (long long)h->scene, name);
		break;
	}
}

long long whaley_runs_record(whaley_runs *r, session *s, const whaley_config *cfg, const char *player)
{
	char when[32] = "", *save = NULL;
	time_t now = time(NULL);
	strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", gmtime(&now));
	if (cfg->save_size) {
		save = malloc(cfg->save_size + 1);
		if (!save) abort();
		memcpy(save, cfg->save_data, cfg->save_size);
		save[cfg->save_size] = 0;
	}
	/* While it is written to there is a log beside the file: nothing waits for the disk then, and others can look into it. */
	execute(r, "PRAGMA journal_mode = WAL; PRAGMA synchronous = NORMAL");
	r->recorded = true;
	execute(r, "BEGIN");
	once(r, "INSERT INTO run (player, guard, game, date, screen, start_level, start_mode, titles, save) "
	        "VALUES (?, ?, 'C', ?, ?, ?, ?, ?, ?)", "tttiiiit",
	     *s->player ? s->player : player, *s->guard ? s->guard : NULL, when, (long long)whaley_screen_height(s->game),
	     (long long)(cfg->start_level >= 1 && cfg->start_level <= 6 ? cfg->start_level : 0), (long long)cfg->start_mode,
	     cfg->titles ? 2026LL : 2010LL, save);
	free(save);
	if (r->failed) return 0;
	r->run = sqlite3_last_insert_rowid(r->db);
	r->s = s;
	r->inputs = r->wishes = r->events = 0;
	r->life = r->nbubbles = 0;
	r->begun = s->refreshes;
	s->noted = noted;
	s->notes = r;
	return r->run;
}

static void finish(whaley_runs *r)
{
	if (!r->s) return;
	add(r, LENGTH, "ii", r->run, (long long)r->s->refreshes);
	if (r->life) add(r, END_LIFE, "iii", r->run, (long long)r->life, (long long)r->s->refreshes);
	execute(r, "COMMIT");
	r->s->noted = NULL;
	r->s = NULL;
}

void whaley_runs_of_original(whaley_runs *r)
{
	once(r, "UPDATE run SET game = 'original', date = NULL WHERE id = ?", "i", r->run);
}

bool whaley_runs_close(whaley_runs *r)
{
	finish(r);
	for (int i = 0; i < STATEMENTS; i++) sqlite3_finalize(r->statements[i]);
	/* One file again, with nothing beside it, not even where the system's SQLite would rather keep the log.  If somebody else has it
	 * open that is not to be, and does no harm. */
	int keep = 0;
	if (r->recorded) sqlite3_file_control(r->db, "main", SQLITE_FCNTL_PERSIST_WAL, &keep);
	if (r->recorded) sqlite3_exec(r->db, "PRAGMA journal_mode = DELETE", NULL, NULL, NULL);
	bool ok = !r->failed;
	sqlite3_close(r->db);
	free(r->bubbles);
	free(r->save);
	free(r);
	return ok;
}

/* ---- playing it again ---- */

bool whaley_runs_start(whaley_runs *r, long long run, whaley_config *cfg)
{
	finish(r);
	sqlite3_stmt *st = prepare(r, "SELECT screen, start_level, start_mode, titles, save FROM run WHERE id = ?");
	if (!st) return false;
	sqlite3_bind_int64(st, 1, run);
	bool found = sqlite3_step(st) == SQLITE_ROW;
	if (found) {
		const char *save = (const char *)sqlite3_column_text(st, 4);
		memset(cfg, 0, sizeof *cfg);
		cfg->screen_width = 320;
		cfg->screen_height = sqlite3_column_int(st, 0);
		cfg->start_level = sqlite3_column_int(st, 1);
		cfg->start_mode = sqlite3_column_int(st, 2);
		cfg->titles = sqlite3_column_int(st, 3) == 2010 ? NULL : whaley_current_titles;
		free(r->save);
		r->save = NULL;
		if (save) {
			cfg->save_size = (size_t)sqlite3_column_bytes(st, 4);
			r->save = malloc(cfg->save_size + 1);
			if (!r->save) abort();
			memcpy(r->save, save, cfg->save_size + 1);
		}
		cfg->save_data = r->save;
	}
	sqlite3_finalize(st);
	return found;
}

/* What the session is given after that refresh */
typedef struct { long long refresh; char kind[12], who[32]; double x, y; } given;

/* All of it at once, so that nobody else has to wait for the file while this is played.  At the end there is an "over". */
static given *all_input(whaley_runs *r, long long run)
{
	int n = 0, room = 0;
	given *all = NULL;
	sqlite3_stmt *st = prepare(r, "SELECT refresh, kind, who, x, y, n FROM input WHERE run = ?1 UNION ALL "
	                              "SELECT refreshes, 'over', NULL, NULL, NULL, 1 << 60 FROM run WHERE id = ?1 ORDER BY 6");
	if (!st) return NULL;
	sqlite3_bind_int64(st, 1, run);
	while (sqlite3_step(st) == SQLITE_ROW) {
		if (n == room) all = realloc(all, sizeof *all * (size_t)(room = room * 2 + 64));
		if (!all) abort();
		const char *who = (const char *)sqlite3_column_text(st, 2);
		all[n] = (given){ .refresh = sqlite3_column_int64(st, 0), .x = sqlite3_column_double(st, 3), .y = sqlite3_column_double(st, 4) };
		snprintf(all[n].kind, sizeof all[n].kind, "%s", (const char *)sqlite3_column_text(st, 1));
		snprintf(all[n++].who, sizeof all[0].who, "%s", who ? who : "");
	}
	if (check(r, sqlite3_finalize(st)) && n) return all;
	free(all);
	return NULL;
}

bool whaley_runs_play(whaley_runs *r, long long run, session *s)
{
	given *all = all_input(r, run);
	if (!all) return false;
	for (const given *g = all; ; g++) {
		while (s->refreshes < g->refresh && !s->closed(s)) s->refreshed(s, session_refresh(s));
		if (s->closed(s) || !strcmp(g->kind, "over")) break;
		snprintf(s->by, sizeof s->by, "%s", g->who);
		if (!strcmp(g->kind, "began")) session_touch(s, 'b', g->x, g->y);
		else if (!strcmp(g->kind, "moved")) session_touch(s, 'm', g->x, g->y);
		else if (!strcmp(g->kind, "ended")) session_touch(s, 'e', 0, 0);
		else if (!strcmp(g->kind, "cancelled")) session_touch(s, 'c', 0, 0);
		else if (!strcmp(g->kind, "invincible") || !strcmp(g->kind, "mortal")) session_set_invincible(s, *g->kind == 'i');
		else session_app(s, g->kind);
		s->asked(s);
	}
	free(all);
	return true;
}
