/*
 * SlopBlaster -- the file, the log, the clock and the proof (see slop.h).
 */
#include "slop.h"

#include <sqlite3.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define APPLICATION 1399615344             /* "Slop": the application_id of every file of SlopBlaster's */
#define FORMAT 4                           /* its user_version: what all games have in common in a file */
#define OLDEST 3025000                     /* SQLite 3.25 */
#define TOO_MANY 100000                    /* events that follow from one: by then they go round in circles */
#define PATIENCE 2000                      /* milliseconds that opening and closing wait for somebody else who writes */
#define MOMENT 25                          /* and a tick, before the world waits instead */

typedef struct { bool became; slop_event event; } item;
struct slop_out { item *items; size_t n, cap; };

typedef struct { slop_event event; int64_t seq; } queued;       /* an event, and the line of the log that it is */

/* Whose a line of the log is: the game's own, of whoever plays here, or of whoever has changed the file from outside */
enum { NOBODY, PLAYS, OUTSIDE };

typedef struct {
	int64_t seq, tick;
	int who, kind;
	int64_t entity, a, b, cause;
} line;

struct slop_run {
	const slop_game *game;
	sqlite3 *db;
	void *world;
	void *kept;                            /* the world as the file has it: what the game last read there, or wrote */
	int64_t now;                           /* so many ticks have been played */
	int64_t seq;                           /* the last line of the log */
	int64_t kept_now, kept_seq;            /* and what the file has of the two */
	int64_t actor;                         /* who plays here */
	bool is_player, is_designer;           /* the file knows that this one has played, and has changed something */
	int64_t version;                       /* what the file said when the game last looked: it says something else once
	                                          somebody else has written to it */
	bool look;                             /* the file may have what the game has not written: it was changed while no game
	                                          ran, or through slop_sql(), which is `own`: by whoever plays here */
	bool own;
	bool waiting;                          /* somebody else is writing, and what was played last is not in the file yet */
	queued *inputs;                        /* what has been sent, and waits for the next tick */
	size_t ninputs, capinputs;
	queued *queue;                         /* what the game has told itself, and has not played yet */
	size_t head, tail, capqueue;
	slop_out out;
	line *lines;                           /* the lines of the log that the file does not have yet */
	size_t nlines, caplines;
	sqlite3_stmt *log, *clock, *asks, **store;      /* store: one for each table, made when it is first needed */
	sqlite3 *reads;                        /* the file whose log says what the game is to add to what is tuned: its own, or
	                                          the one whose log is played again */
	sqlite3_stmt **follows;                /* one for each thing that the game adds to, made when it is first asked */
	bool failed;
	char error[512];
	slop_hear hear;
	void *hearing;
	/* A log that is played again: the lines that the game has to write again, if it is held to them, and whether it has */
	sqlite3_stmt *expected;
	bool checking, differs;
	/* A log that is gone through: the line at whose writing the world is to be kept as it is then, and that world */
	int64_t stop;
	void *shot;
};

/* ---- small things ---- */

static void fail(slop_run *r, const char *format, ...)
{
	if (r->failed) return;
	r->failed = true;
	va_list values;
	va_start(values, format);
	vsnprintf(r->error, sizeof r->error, format, values);
	va_end(values);
}

static bool fine(slop_run *r, int status)
{
	if (status == SQLITE_OK || status == SQLITE_ROW || status == SQLITE_DONE) return true;
	fail(r, "%s", sqlite3_errmsg(r->db));
	return false;
}

static bool busy(int status) { return status == SQLITE_BUSY || status == SQLITE_LOCKED; }

static void *more(void *items, size_t *cap, size_t size)
{
	*cap = *cap ? *cap * 2 : 16;
	items = realloc(items, *cap * size);
	if (!items) abort();
	return items;
}

/* A number in a row or in a world, which the game's own code knows by a name. */
static int64_t get(const void *at, size_t offset)
{
	int64_t value;
	memcpy(&value, (const char *)at + offset, sizeof value);
	return value;
}

static void put(void *at, size_t offset, int64_t value) { memcpy((char *)at + offset, &value, sizeof value); }

static char *rows_of(const void *world, const slop_table *t)
{
	char *rows;
	memcpy(&rows, (const char *)world + t->rows, sizeof rows);
	return rows;
}

static void set_rows(void *world, const slop_table *t, char *rows) { memcpy((char *)world + t->rows, &rows, sizeof rows); }

static bool changed(const void *world, const slop_table *t)
{
	bool yes;
	memcpy(&yes, (const char *)world + t->changed, sizeof yes);
	return yes;
}

static void set_changed(void *world, const slop_table *t, bool yes) { memcpy((char *)world + t->changed, &yes, sizeof yes); }

/* Text that grows, for the statements that depend on a game's tables */
typedef struct { char *s; size_t n, cap; } text;

static void add(text *t, const char *format, ...)
{
	for (;;) {
		va_list values;
		va_start(values, format);
		int n = vsnprintf(t->s ? t->s + t->n : NULL, t->cap - t->n, format, values);
		va_end(values);
		if (n < 0) abort();
		if ((size_t)n < t->cap - t->n) {
			t->n += (size_t)n;
			return;
		}
		t->cap = (t->cap + (size_t)n + 1) * 2;
		t->s = realloc(t->s, t->cap);
		if (!t->s) abort();
	}
}

/* ---- what a game puts out ---- */

static void put_out(slop_out *out, bool became, int kind, int64_t entity, int64_t a, int64_t b)
{
	if (out->n == out->cap) out->items = more(out->items, &out->cap, sizeof *out->items);
	item *it = &out->items[out->n++];
	it->became = became;
	it->event.kind = kind;
	it->event.entity = entity;
	it->event.a = a;
	it->event.b = b;
}

void slop_emit(slop_out *out, int kind, int64_t entity, int64_t a, int64_t b) { put_out(out, false, kind, entity, a, b); }
void slop_became(slop_out *out, int kind, int64_t entity) { put_out(out, true, kind, entity, 0, 0); }

bool slop_touch(const slop_box *a, int64_t ax, int64_t ay, const slop_box *b, int64_t bx, int64_t by, int64_t cell)
{
	int64_t a_left = ax * cell + a->x, a_top = ay * cell + a->y, b_left = bx * cell + b->x, b_top = by * cell + b->y;
	return a->w > 0 && a->h > 0 && b->w > 0 && b->h > 0
	       && a_left < b_left + b->w && b_left < a_left + a->w && a_top < b_top + b->h && b_top < a_top + a->h;
}

/* ---- a world, to and from the tables of a file ---- */

static void free_world(const slop_game *game, void *world)
{
	if (!world) return;
	for (int i = 0; i < game->ntables; i++) free(rows_of(world, &game->tables[i]));
	free(world);
}

static void *copy_world(const slop_game *game, const void *world)
{
	void *copy = malloc(game->world_size);
	if (!copy) abort();
	memcpy(copy, world, game->world_size);
	for (int i = 0; i < game->ntables; i++) {
		const slop_table *t = &game->tables[i];
		size_t size = (size_t)get(world, t->count) * t->row_size;
		char *rows = malloc(size ? size : 1);
		if (!rows) abort();
		memcpy(rows, rows_of(world, t), size);
		set_rows(copy, t, rows);
	}
	return copy;
}

/* The row with this id, or where it would be: the rows are in the order of their ids. */
static int64_t place_of(const void *world, const slop_table *t, int64_t id, bool *there)
{
	const char *rows = rows_of(world, t);
	int64_t low = 0, high = get(world, t->count);
	while (low < high) {
		int64_t middle = low + (high - low) / 2;
		if (get(rows + (size_t)middle * t->row_size, 0) < id) low = middle + 1;
		else high = middle;
	}
	*there = low < get(world, t->count) && get(rows + (size_t)low * t->row_size, 0) == id;
	return low;
}

static char *row_of(const void *world, const slop_table *t, int64_t id)
{
	bool there;
	int64_t at = place_of(world, t, id, &there);
	return there ? rows_of(world, t) + (size_t)at * t->row_size : NULL;
}

/* A new row, with nothing but zeros in it: it is in the first of its states. */
static void put_row(void *world, const slop_table *t, int64_t id)
{
	bool there;
	int64_t n = get(world, t->count), at = place_of(world, t, id, &there);
	char *rows = realloc(rows_of(world, t), (size_t)(n + 1) * t->row_size), *row;
	if (!rows) abort();
	row = rows + (size_t)at * t->row_size;
	memmove(row + t->row_size, row, (size_t)(n - at) * t->row_size);
	memset(row, 0, t->row_size);
	put(row, 0, id);
	set_rows(world, t, rows);
	put(world, t->count, n + 1);
}

static void cut_row(void *world, const slop_table *t, int64_t id)
{
	bool there;
	int64_t n = get(world, t->count), at = place_of(world, t, id, &there);
	char *row = rows_of(world, t) + (size_t)at * t->row_size;
	if (!there) return;
	memmove(row, row + t->row_size, (size_t)(n - at - 1) * t->row_size);
	put(world, t->count, n - 1);
}

/* `later` gets whether a table could not be read only because somebody else was writing at that moment. */
static bool load_table(sqlite3 *db, void *world, const slop_table *t, char *error, size_t size, bool *later)
{
	text sql = { NULL, 0, 0 };
	sqlite3_stmt *st = NULL;
	char *rows = NULL;
	int64_t n = 0, i = 0;
	bool good = false;

	add(&sql, "SELECT count(*) FROM %s", t->name);
	if (sqlite3_prepare_v2(db, sql.s, -1, &st, NULL) != SQLITE_OK || sqlite3_step(st) != SQLITE_ROW) goto done;
	n = sqlite3_column_int64(st, 0);
	sqlite3_finalize(st);
	st = NULL;
	rows = calloc(n ? (size_t)n : 1, t->row_size);
	if (!rows) abort();

	sql.n = 0;
	add(&sql, "SELECT id");
	for (int c = 0; c < t->ncolumns; c++) add(&sql, ", %s", t->columns[c].name);
	add(&sql, " FROM %s ORDER BY id", t->name);
	if (sqlite3_prepare_v2(db, sql.s, -1, &st, NULL) != SQLITE_OK) goto done;
	for (; i < n && sqlite3_step(st) == SQLITE_ROW; i++) {
		char *row = rows + (size_t)i * t->row_size;
		put(row, 0, sqlite3_column_int64(st, 0));
		if (t->fixed && (n != t->fixed || get(row, 0) != i + 1)) {
			snprintf(error, size, "%s has to have %lld rows, with the numbers from 1 on, and the file has others", t->name,
			         (long long)t->fixed);
			goto out;
		}
		for (int c = 0; c < t->ncolumns; c++) {
			const slop_column *column = &t->columns[c];
			if (!column->states) {
				put(row, column->offset, sqlite3_column_int64(st, c + 1));
				continue;
			}
			const char *name = (const char *)sqlite3_column_text(st, c + 1);
			int state = 0;
			while (state < column->nstates && (!name || strcmp(name, column->states[state]))) state++;
			if (state == column->nstates) {
				snprintf(error, size, "%s %lld is %s, which is none of its states", t->name, (long long)get(row, 0),
				         name ? name : "nothing");
				goto out;
			}
			put(row, column->offset, state);
		}
	}
	good = i == n && (!t->fixed || n == t->fixed);
	if (!good && i == n) {
		snprintf(error, size, "%s has to have %lld rows, and the file has none", t->name, (long long)t->fixed);
		goto out;
	}
done:
	if (!good) {
		*later = busy(sqlite3_errcode(db));
		snprintf(error, size, "%s", sqlite3_errmsg(db));
	}
out:
	sqlite3_finalize(st);
	free(sql.s);
	if (!good) {
		free(rows);
		return false;
	}
	free(rows_of(world, t));
	set_rows(world, t, rows);
	put(world, t->count, n);
	set_changed(world, t, false);
	return true;
}

/* The world that a file has: NULL, and the reason, if its tables are not this game's.  `later`, if it is not NULL,
 * gets whether it could not be read only because somebody else was writing at that moment. */
static void *load_world(const slop_game *game, sqlite3 *db, char *error, size_t size, bool *later)
{
	void *world = calloc(1, game->world_size);
	sqlite3_stmt *st = NULL;
	bool unused = false;
	int status;
	if (!world) abort();
	if (!later) later = &unused;
	*later = false;
	if (sqlite3_prepare_v2(db, "SELECT value FROM tunable WHERE name = ?1", -1, &st, NULL) != SQLITE_OK) {
		*later = busy(sqlite3_errcode(db));
		snprintf(error, size, "%s", sqlite3_errmsg(db));
		goto failed;
	}
	for (int i = 0; i < game->ntunables; i++) {
		sqlite3_bind_text(st, 1, game->tunables[i].name, -1, SQLITE_STATIC);
		status = sqlite3_step(st);
		if (status != SQLITE_ROW) {
			*later = busy(status);
			if (status == SQLITE_DONE) snprintf(error, size, "nothing says what %s is", game->tunables[i].name);
			else snprintf(error, size, "%s", sqlite3_errmsg(db));
			goto failed;
		}
		put(world, game->tunables[i].offset, sqlite3_column_int64(st, 0));
		sqlite3_reset(st);
	}
	sqlite3_finalize(st);
	st = NULL;
	for (int i = 0; i < game->ntables; i++) {
		if (!load_table(db, world, &game->tables[i], error, size, later)) goto failed;
	}
	return world;
failed:
	sqlite3_finalize(st);
	free_world(game, world);
	return NULL;
}

/* A number for the version of a game, which a file keeps: FNV-1a of the statements that make its tables and its world
 * at the start, and of the number that the schema has given its machines. */
static void digest_of(const slop_game *game, char hex[17])
{
	uint64_t h = 14695981039346656037ull;
	for (const char *const *s = game->sql; *s; s++) {
		for (const char *c = *s; *c; c++) h = (h ^ (unsigned char)*c) * 1099511628211ull;
		h = (h ^ '\n') * 1099511628211ull;
	}
	for (const char *c = game->machines; *c; c++) h = (h ^ (unsigned char)*c) * 1099511628211ull;
	snprintf(hex, 17, "%016llx", (unsigned long long)h);
}

static bool one_number(sqlite3 *db, const char *sql, int64_t *value)
{
	sqlite3_stmt *st = NULL;
	bool good = sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW;
	if (good) *value = sqlite3_column_int64(st, 0);
	sqlite3_finalize(st);
	return good;
}

static bool meta(sqlite3 *db, const char *key, char *value, size_t size)
{
	sqlite3_stmt *st = NULL;
	bool good = sqlite3_prepare_v2(db, "SELECT value FROM meta WHERE key = ?1", -1, &st, NULL) == SQLITE_OK;
	if (good) {
		sqlite3_bind_text(st, 1, key, -1, SQLITE_STATIC);
		good = sqlite3_step(st) == SQLITE_ROW;
	}
	if (good) snprintf(value, size, "%s", (const char *)sqlite3_column_text(st, 0));
	sqlite3_finalize(st);
	return good;
}

/* Is this a file of this game, and of this version of it?  If not, `error` says what it is. */
static bool recognize(const slop_game *game, sqlite3 *db, char *error, size_t size)
{
	char ours[17], value[64];
	int64_t number = 0;
	if (!one_number(db, "PRAGMA application_id", &number)) {
		snprintf(error, size, "%s", sqlite3_errmsg(db));
		return false;
	}
	if (number != APPLICATION || !one_number(db, "PRAGMA user_version", &number) || !meta(db, "game", value, sizeof value)) {
		snprintf(error, size, "it is not a file of SlopBlaster's");
		return false;
	}
	if (number != FORMAT) {
		snprintf(error, size, "it is a file of another SlopBlaster: format %lld, and this one writes format %d",
		         (long long)number, FORMAT);
		return false;
	}
	if (strcmp(value, game->id)) {
		snprintf(error, size, "it is a game of %s, not of %s", value, game->id);
		return false;
	}
	digest_of(game, ours);
	if (!meta(db, "digest", value, sizeof value) || strcmp(value, ours)) {
		snprintf(error, size, "it is from another version of %s: the tables, the world at the start or the machines are not these",
		         game->title);
		return false;
	}
	return true;
}

/* The tables of the game, and its world as it begins, in an empty file: begun, and there for good once that is
 * committed.  What is changed from outside is put down to whoever the file says its designer is, and that is "sql"
 * until somebody says who it is. */
static bool tables_into(const slop_game *game, sqlite3 *db)
{
	char hex[17], pragma[96];
	sqlite3_stmt *st = NULL;
	bool good;
	digest_of(game, hex);
	snprintf(pragma, sizeof pragma, "PRAGMA application_id = %d; PRAGMA user_version = %d; BEGIN", APPLICATION, FORMAT);
	good = sqlite3_exec(db, pragma, NULL, NULL, NULL) == SQLITE_OK;
	for (const char *const *s = game->sql; good && *s; s++) good = sqlite3_exec(db, *s, NULL, NULL, NULL) == SQLITE_OK;
	good = good && sqlite3_prepare_v2(db, "INSERT INTO meta (key, value) VALUES ('game', ?1), ('digest', ?2), ('tick', '0'), "
	                                      "('designer', 'sql')", -1, &st, NULL) == SQLITE_OK;
	if (good) {
		sqlite3_bind_text(st, 1, game->id, -1, SQLITE_STATIC);
		sqlite3_bind_text(st, 2, hex, -1, SQLITE_STATIC);
		good = sqlite3_step(st) == SQLITE_DONE;
	}
	sqlite3_finalize(st);
	return good;
}

static bool create(const slop_game *game, sqlite3 *db)
{
	return tables_into(game, db) && sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) == SQLITE_OK;
}

/* ---- what is changed from outside ---- */

static const slop_table *table_named(const slop_game *game, const char *name, size_t length)
{
	for (int i = 0; i < game->ntables; i++) {
		if (strlen(game->tables[i].name) == length && !strncmp(game->tables[i].name, name, length)) return &game->tables[i];
	}
	return NULL;
}

/* What a line of the log does to a world, if it is one of a change: "swimmer:x" gives a row a number, which the line
 * carries, "swimmer+" and "swimmer-" put a row into the world and take one out, "tune:breath" tunes, and "swimmer.home", which
 * is the line of a state, gives a row that state.  `before` gets the number that was there.  False, and why, if this is
 * no such line, or if there is nothing in the world that it could change. */
static bool change(const slop_game *game, void *world, int kind, int64_t entity, int64_t a, int64_t *before, char *why, size_t size)
{
	const slop_kind *k = &game->kinds[kind];
	const char *name = k->name, *colon = strchr(name, ':'), *dot = strchr(name, '.');
	size_t length = strlen(name);
	const slop_table *t = NULL;
	char *row = NULL;
	*before = 0;
	if (k->source == SLOP_CHANGE && !strncmp(name, "tune:", 5)) {
		for (int i = 0; i < game->ntunables; i++) {
			if (strcmp(game->tunables[i].name, name + 5)) continue;
			*before = get(world, game->tunables[i].offset);
			put(world, game->tunables[i].offset, a);
			return true;
		}
	} else if (k->source == SLOP_CHANGE && colon) {
		t = table_named(game, name, (size_t)(colon - name));
		row = t ? row_of(world, t, entity) : NULL;
		for (int c = 0; row && c < t->ncolumns; c++) {
			if (t->columns[c].states || strcmp(t->columns[c].name, colon + 1)) continue;
			*before = get(row, t->columns[c].offset);
			put(row, t->columns[c].offset, a);
			return true;
		}
	} else if (k->source == SLOP_CHANGE && length && (name[length - 1] == '+' || name[length - 1] == '-')) {
		bool there = false;
		t = table_named(game, name, length - 1);
		if (t && !t->fixed) place_of(world, t, entity, &there);
		if (t && !t->fixed && entity > 0 && there == (name[length - 1] == '-')) {
			if (there) cut_row(world, t, entity);
			else put_row(world, t, entity);
			return true;
		}
	} else if (k->source == SLOP_STATE && dot) {
		t = table_named(game, name, (size_t)(dot - name));
		row = t && t->state >= 0 ? row_of(world, t, entity) : NULL;
		for (int s = 0; row && s < t->columns[t->state].nstates; s++) {
			if (strcmp(t->columns[t->state].states[s], dot + 1)) continue;
			put(row, t->columns[t->state].offset, s);
			return true;
		}
	} else {
		snprintf(why, size, "%s is nothing that is changed from outside", name);
		return false;
	}
	if (entity) snprintf(why, size, "%s of row %lld: there is nothing in the world that this changes", name, (long long)entity);
	else snprintf(why, size, "%s: there is nothing in the world that this changes", name);
	return false;
}

/* ---- the log ---- */

static void describe(char *text, size_t size, int64_t seq, const char *kind, int64_t entity, int64_t tick)
{
	if (entity) snprintf(text, size, "line %lld, %s of row %lld in tick %lld", (long long)seq, kind, (long long)entity, (long long)tick);
	else snprintf(text, size, "line %lld, %s in tick %lld", (long long)seq, kind, (long long)tick);
}

/* A log that is played again: the game writes a line.  Is it the next of those that the file has? */
static void expect(slop_run *r, int64_t seq, int64_t tick, const slop_event *e, int64_t cause)
{
	char ours[128], theirs[128];
	const char *kind = r->game->kinds[e->kind].name;
	if (r->differs) return;
	describe(ours, sizeof ours, seq, kind, e->entity, tick);
	if (sqlite3_step(r->expected) != SQLITE_ROW) {
		r->differs = true;
		snprintf(r->error, sizeof r->error, "the game writes %s, and the file's log has no such line", ours);
		return;
	}
	const char *their_kind = (const char *)sqlite3_column_text(r->expected, 2);
	if (sqlite3_column_int64(r->expected, 0) == seq && sqlite3_column_int64(r->expected, 1) == tick
	    && their_kind && !strcmp(their_kind, kind) && sqlite3_column_int64(r->expected, 3) == e->entity
	    && sqlite3_column_int64(r->expected, 4) == e->a && sqlite3_column_int64(r->expected, 5) == e->b
	    && sqlite3_column_int64(r->expected, 6) == cause) return;
	r->differs = true;
	describe(theirs, sizeof theirs, sqlite3_column_int64(r->expected, 0), their_kind ? their_kind : "nothing",
	         sqlite3_column_int64(r->expected, 3), sqlite3_column_int64(r->expected, 1));
	if (!strcmp(ours, theirs)) {
		snprintf(r->error, sizeof r->error, "%s: what it carries, or what it comes of, is not what the game writes", ours);
	} else {
		snprintf(r->error, sizeof r->error, "the file's log has %s, where the game writes %s", theirs, ours);
	}
}

/* A log that is played again: the file has a line that the game has not written. */
static void unwritten(slop_run *r)
{
	const char *kind = (const char *)sqlite3_column_text(r->expected, 2);
	char theirs[128];
	describe(theirs, sizeof theirs, sqlite3_column_int64(r->expected, 0), kind ? kind : "nothing",
	         sqlite3_column_int64(r->expected, 3), sqlite3_column_int64(r->expected, 1));
	snprintf(r->error, sizeof r->error, "the file's log has %s, which the game does not write", theirs);
}

/* A log that is played again: something from outside has to be the next line. */
static bool next_is(slop_run *r, int64_t seq)
{
	if (seq == r->seq + 1) {
		r->seq = seq;
		return true;
	}
	r->differs = true;
	if (r->expected && sqlite3_step(r->expected) == SQLITE_ROW && sqlite3_column_int64(r->expected, 0) == r->seq + 1) {
		unwritten(r);
	} else {
		snprintf(r->error, sizeof r->error, "line %lld is not in the file's log, which goes on with line %lld",
		         (long long)r->seq + 1, (long long)seq);
	}
	return false;
}

/* A log that is gone through: the world is kept as it is at this moment, which is when the line that was asked for is
 * written. */
static void shoot(slop_run *r)
{
	if (!r->shot) r->shot = copy_world(r->game, r->world);
}

/* A line of the log, whose number this returns.  It is the game's own, or of somebody: see NOBODY.  The file gets it
 * when the tick is done. */
static int64_t note(slop_run *r, const slop_event *e, int who, int64_t cause)
{
	int64_t tick = r->now + 1, seq = ++r->seq;
	if (seq == r->stop) shoot(r);
	if (r->checking) {
		if (r->expected) expect(r, seq, tick, e, cause);
	} else {
		if (r->nlines == r->caplines) r->lines = more(r->lines, &r->caplines, sizeof *r->lines);
		line *l = &r->lines[r->nlines++];
		l->seq = seq;
		l->tick = tick;
		l->who = who;
		l->kind = e->kind;
		l->entity = e->entity;
		l->a = e->a;
		l->b = e->b;
		l->cause = cause;
	}
	if (r->hear) r->hear(r->hearing, seq, tick, e->kind, e->entity, e->a, e->b);
	return seq;
}

/* ---- a tick ---- */

static bool going(const slop_run *r) { return !r->failed && !r->differs; }

static void enqueue(slop_run *r, const slop_event *e, int64_t seq)
{
	if (r->tail == r->capqueue) r->queue = more(r->queue, &r->capqueue, sizeof *r->queue);
	r->queue[r->tail].event = *e;
	r->queue[r->tail++].seq = seq;
}

/* What the game has put out goes into the log, and what it has told itself is to be played. */
static void settle(slop_run *r, int64_t cause)
{
	for (size_t i = 0; i < r->out.n && going(r); i++) {
		int64_t seq = note(r, &r->out.items[i].event, NOBODY, cause);
		if (!r->out.items[i].became) enqueue(r, &r->out.items[i].event, seq);
	}
	r->out.n = 0;
}

/* Plays an event, and all that follows from it, in the order in which it was told. */
static void play(slop_run *r, const slop_event *e, int64_t seq)
{
	enqueue(r, e, seq);
	while (r->head < r->tail && going(r)) {
		queued next = r->queue[r->head++];
		r->game->apply(r->world, &next.event, &r->out);
		settle(r, next.seq);
		if (r->head > TOO_MANY) fail(r, "%s goes round in circles: one event has led to %d others", r->game->title, TOO_MANY);
	}
	r->head = r->tail = 0;
}

static void meet(slop_run *r)
{
	if (!going(r)) return;
	r->game->rules(r->world, &r->out);
	settle(r, 0);
	while (r->head < r->tail && going(r)) {
		queued next = r->queue[r->head++];
		r->game->apply(r->world, &next.event, &r->out);
		settle(r, next.seq);
		if (r->head > TOO_MANY) fail(r, "%s goes round in circles: its rules have led to %d events", r->game->title, TOO_MANY);
	}
	r->head = r->tail = 0;
}

/* What the game adds to what can be tuned: before a tick, once in so many, it asks the log what is to be added to each
 * of these, and where that is not what it adds, the world gets it and the log a line.  The log is asked as far as it
 * has been played, which is all that the file has of it while the game is played, and less than that when it is played
 * again.  So it gives the same answer both times.  What else can be tuned is taken as the world has it, and not as the
 * file does.  Nothing of this is in a table: the world of a file has it from its log, which is played again. */
static void look_back(slop_run *r)
{
	const slop_game *game = r->game;
	if (!game->nadjustments || game->looks <= 0 || r->now % game->looks) return;
	for (int i = 0; i < game->nadjustments && going(r); i++) {
		const slop_adjustment *a = &game->adjustments[i];
		const slop_tunable *t = &game->tunables[a->tunable];
		int64_t wanted, before = get(r->world, a->adds);
		sqlite3_stmt *st = r->follows[i];
		if (!st && (!r->reads || sqlite3_prepare_v2(r->reads, a->follows, -1, &r->follows[i], NULL) != SQLITE_OK)) {
			fail(r, "the log cannot be asked what is to be added to %s: %s", t->name, r->reads ? sqlite3_errmsg(r->reads) : "there is no file");
			return;
		}
		st = r->follows[i];
		sqlite3_bind_int64(st, 1, r->now);
		for (int u = 0; u < a->ntakes; u++) sqlite3_bind_int64(st, u + 2, get(r->world, game->tunables[a->takes[u]].offset));
		if (sqlite3_step(st) != SQLITE_ROW || sqlite3_column_type(st, 0) != SQLITE_INTEGER) {
			fail(r, "the log does not say what is to be added to %s: %s", t->name, sqlite3_errmsg(r->reads));
			sqlite3_reset(st);
			return;
		}
		wanted = sqlite3_column_int64(st, 0);
		sqlite3_reset(st);
		if (wanted < a->least) wanted = a->least;
		if (wanted > a->most) wanted = a->most;
		if (wanted != before) {
			slop_event e = { a->kind, 0, wanted, before };
			put(r->world, a->adds, wanted);
			note(r, &e, NOBODY, 0);
		}
	}
}

/* One tick: what the game adds to what is tuned because of its log, then what has been sent, then the clock, and the
 * rules after each of the last two. */
static void advance(slop_run *r)
{
	slop_event clock = { 0, 0, 0, 0 };
	look_back(r);
	put(r->world, 0, r->now + 1);
	for (size_t i = 0; i < r->ninputs && going(r); i++) {
		int64_t seq = r->inputs[i].seq;
		if (!r->checking) seq = note(r, &r->inputs[i].event, PLAYS, 0);
		else if (!next_is(r, seq)) break;
		else if (seq == r->stop) shoot(r);
		play(r, &r->inputs[i].event, seq);
		meet(r);
	}
	r->ninputs = 0;
	if (going(r)) play(r, &clock, 0);
	meet(r);
	r->now++;
}

/* ---- the file, and who else writes to it ---- */

/* What the file says of itself: another number once somebody else has written to it.  -1 if it cannot be asked now. */
static int64_t version(slop_run *r)
{
	int64_t v = -1;
	if (sqlite3_step(r->asks) == SQLITE_ROW) v = sqlite3_column_int64(r->asks, 0);
	sqlite3_reset(r->asks);
	return v;
}

static int kind_called(slop_run *r, const char *format, ...)
{
	char name[160];
	int kind;
	va_list values;
	va_start(values, format);
	vsnprintf(name, sizeof name, format, values);
	va_end(values);
	kind = slop_kind_named(r->game, name);
	if (kind < 0) fail(r, "%s has no line for %s: what was written for it in C is older than this", r->game->title, name);
	return kind;
}

/* Something has been changed from outside: the world gets it, and the log a line. */
static void took(slop_run *r, int who, int kind, int64_t entity, int64_t a)
{
	slop_event e = { kind, entity, a, 0 };
	char why[200];
	if (kind < 0 || r->failed) return;
	if (!change(r->game, r->world, kind, entity, a, &e.b, why, sizeof why)) {
		fail(r, "%s", why);
		return;
	}
	note(r, &e, who, 0);
}

/* The world as the file has it now is `theirs`.  Where that is not as the game left it, somebody has changed it: every
 * such change goes into the world and into the log. */
static void take_up(slop_run *r, void *theirs, int who)
{
	const slop_game *game = r->game;
	for (int i = 0; i < game->ntunables && !r->failed; i++) {
		int64_t now = get(theirs, game->tunables[i].offset);
		if (now != get(r->kept, game->tunables[i].offset)) took(r, who, kind_called(r, "tune:%s", game->tunables[i].name), 0, now);
	}
	for (int i = 0; i < game->ntables && !r->failed; i++) {
		const slop_table *t = &game->tables[i];
		const char *ours = rows_of(r->kept, t), *others = rows_of(theirs, t);
		int64_t n = get(r->kept, t->count), m = get(theirs, t->count), a = 0, b = 0;
		while ((a < n || b < m) && !r->failed) {
			const char *mine = a < n ? ours + (size_t)a * t->row_size : NULL, *its = b < m ? others + (size_t)b * t->row_size : NULL;
			int64_t my_id = mine ? get(mine, 0) : INT64_MAX, its_id = its ? get(its, 0) : INT64_MAX;
			if (my_id < its_id) {
				took(r, who, kind_called(r, "%s-", t->name), my_id, 0);
				a++;
				continue;
			}
			if (its_id < my_id) took(r, who, kind_called(r, "%s+", t->name), its_id, 0);
			for (int c = 0; c < t->ncolumns && !r->failed; c++) {
				const slop_column *column = &t->columns[c];
				int64_t was = its_id < my_id ? 0 : get(mine, column->offset), now = get(its, column->offset);
				if (was == now) continue;
				if (column->states) took(r, who, kind_called(r, "%s.%s", t->name, column->states[now]), its_id, 0);
				else took(r, who, kind_called(r, "%s:%s", t->name, column->name), its_id, now);
			}
			if (its_id == my_id) a++;
			b++;
		}
	}
	free_world(game, r->kept);
	r->kept = theirs;
}

/* The world of the file, if its log and its clock are as this game left them: nobody else is to play in it.  `later`
 * gets whether it could not be read only because somebody else was writing at that moment. */
static void *look_at_file(slop_run *r, char *why, size_t size, bool *later)
{
	int64_t seq = -1;
	char tick[32] = "";
	*later = false;
	if (!one_number(r->db, "SELECT coalesce(max(seq), 0) FROM event", &seq) || !meta(r->db, "tick", tick, sizeof tick)) {
		*later = busy(sqlite3_errcode(r->db));
		snprintf(why, size, "%s", sqlite3_errmsg(r->db));
		return NULL;
	}
	if (seq != r->kept_seq || strtoll(tick, NULL, 10) != r->kept_now) {
		snprintf(why, size, "somebody else has written to the log of the file: is another game being played in it?");
		return NULL;
	}
	return load_world(r->game, r->db, why, size, later);
}

/* Before a tick: has somebody else written to the file?  Then what is not as the game left it has been changed. */
static void outside(slop_run *r)
{
	char why[256] = "";
	void *theirs;
	int64_t v = version(r);
	bool later = false;
	if (!r->look && v == r->version) return;
	if (sqlite3_exec(r->db, "BEGIN", NULL, NULL, NULL) != SQLITE_OK) return;       /* in a moment, then */
	theirs = look_at_file(r, why, sizeof why, &later);
	v = version(r);
	sqlite3_exec(r->db, "COMMIT", NULL, NULL, NULL);
	if (!theirs) {
		if (!later) fail(r, "%s", why);
		return;
	}
	take_up(r, theirs, r->own ? PLAYS : OUTSIDE);
	r->look = r->own = false;
	r->version = v;
}

static sqlite3_stmt *storing(slop_run *r, int table)
{
	const slop_table *t = &r->game->tables[table];
	text sql = { NULL, 0, 0 };
	if (r->store[table]) return r->store[table];
	add(&sql, "UPDATE %s SET ", t->name);
	for (int c = 0; c < t->ncolumns; c++) add(&sql, "%s%s = ?%d", c ? ", " : "", t->columns[c].name, c + 1);
	add(&sql, " WHERE id = ?%d", t->ncolumns + 1);
	fine(r, sqlite3_prepare_v2(r->db, sql.s, -1, &r->store[table], NULL));
	free(sql.s);
	return r->store[table];
}

/* Somebody, by name, is known to the file as one who has been this. */
static void is_a(slop_run *r, int64_t actor, const char *role)
{
	sqlite3_stmt *st = NULL;
	if (fine(r, sqlite3_prepare_v2(r->db, "INSERT OR IGNORE INTO member (actor, role) VALUES (?1, ?2)", -1, &st, NULL))) {
		sqlite3_bind_int64(st, 1, actor);
		sqlite3_bind_text(st, 2, role, -1, SQLITE_STATIC);
		fine(r, sqlite3_step(st));
	}
	sqlite3_finalize(st);
}

/* Whoever the file says its designer is: what is changed from outside is put down to that one. */
static int64_t outsider(slop_run *r)
{
	char name[128] = "";
	sqlite3_stmt *st = NULL;
	int64_t actor = 0;
	if (!meta(r->db, "designer", name, sizeof name) || !name[0]) snprintf(name, sizeof name, "sql");
	if (fine(r, sqlite3_prepare_v2(r->db, "INSERT OR IGNORE INTO actor (name, kind) VALUES (?1, 'program')", -1, &st, NULL))) {
		sqlite3_bind_text(st, 1, name, -1, SQLITE_STATIC);
		fine(r, sqlite3_step(st));
	}
	sqlite3_finalize(st);
	st = NULL;
	if (fine(r, sqlite3_prepare_v2(r->db, "SELECT id FROM actor WHERE name = ?1", -1, &st, NULL))) {
		sqlite3_bind_text(st, 1, name, -1, SQLITE_STATIC);
		if (sqlite3_step(st) == SQLITE_ROW) actor = sqlite3_column_int64(st, 0);
	}
	sqlite3_finalize(st);
	if (actor) is_a(r, actor, "designer");
	else fail(r, "the file does not say who changes it from outside");
	return actor;
}

static void write_lines(slop_run *r)
{
	int64_t from_outside = 0;
	for (size_t i = 0; i < r->nlines && !r->failed; i++) {
		const line *l = &r->lines[i];
		if (l->who == OUTSIDE && !from_outside) from_outside = outsider(r);
		if (r->failed) break;
		sqlite3_bind_int64(r->log, 1, l->seq);
		sqlite3_bind_int64(r->log, 2, l->tick);
		if (l->who == NOBODY) sqlite3_bind_null(r->log, 3);
		else sqlite3_bind_int64(r->log, 3, l->who == PLAYS ? r->actor : from_outside);
		sqlite3_bind_text(r->log, 4, r->game->kinds[l->kind].name, -1, SQLITE_STATIC);
		sqlite3_bind_int64(r->log, 5, l->entity);
		sqlite3_bind_int64(r->log, 6, l->a);
		sqlite3_bind_int64(r->log, 7, l->b);
		if (l->cause) sqlite3_bind_int64(r->log, 8, l->cause);
		else sqlite3_bind_null(r->log, 8);
		fine(r, sqlite3_step(r->log));
		sqlite3_reset(r->log);
		if (l->who != PLAYS) continue;
		if (r->game->kinds[l->kind].source == SLOP_INPUT) {
			if (!r->is_player) is_a(r, r->actor, "player");
			r->is_player = true;
		} else {
			if (!r->is_designer) is_a(r, r->actor, "designer");
			r->is_designer = true;
		}
	}
}

/* The rows that are not as the file has them */
static void write_rows(slop_run *r)
{
	const slop_game *game = r->game;
	for (int i = 0; i < game->ntables && !r->failed; i++) {
		const slop_table *t = &game->tables[i];
		const char *rows = rows_of(r->world, t);
		char *kept = rows_of(r->kept, t);
		int64_t n = get(r->world, t->count);
		if (!changed(r->world, t) || !t->ncolumns) continue;
		if (n != get(r->kept, t->count)) {
			fail(r, "%s has %lld rows, and the file %lld", t->name, (long long)n, (long long)get(r->kept, t->count));
			break;
		}
		for (int64_t row = 0; row < n && !r->failed; row++) {
			const char *at = rows + (size_t)row * t->row_size;
			sqlite3_stmt *st;
			if (!memcmp(at, kept + (size_t)row * t->row_size, t->row_size)) continue;
			st = storing(r, i);
			if (r->failed) break;
			for (int c = 0; c < t->ncolumns; c++) {
				const slop_column *column = &t->columns[c];
				int64_t value = get(at, column->offset);
				if (column->states) sqlite3_bind_text(st, c + 1, column->states[value], -1, SQLITE_STATIC);
				else sqlite3_bind_int64(st, c + 1, value);
			}
			sqlite3_bind_int64(st, t->ncolumns + 1, get(at, 0));
			fine(r, sqlite3_step(st));
			sqlite3_reset(st);
			memcpy(kept + (size_t)row * t->row_size, at, t->row_size);
		}
		set_changed(r->world, t, false);
	}
}

/* The file gets what has happened, what has changed, and the tick that it is: at once if there is something, and
 * every second anyway.  If somebody else is writing just now, it gets all of that later, and the world waits. */
static void keep(slop_run *r, bool surely)
{
	const slop_game *game = r->game;
	bool work = surely || r->waiting || r->look || r->nlines || !(r->now % game->ticks_per_second);
	int status;
	for (int i = 0; i < game->ntables && !work; i++) work = changed(r->world, &game->tables[i]);
	if (!work || r->failed) return;
	status = sqlite3_exec(r->db, "BEGIN IMMEDIATE", NULL, NULL, NULL);
	r->waiting = busy(status);
	if (r->waiting || !fine(r, status)) return;
	if (r->look || version(r) != r->version) {
		/* Somebody has been here since the game last looked.  The tick is played, so it counts for the one that comes. */
		char why[256] = "";
		bool later = false;
		void *theirs = look_at_file(r, why, sizeof why, &later);
		if (theirs) take_up(r, theirs, r->own ? PLAYS : OUTSIDE);
		else fail(r, "%s", why);
		r->look = r->own = false;
		r->version = version(r);
	}
	write_lines(r);
	write_rows(r);
	if (!r->failed) {
		sqlite3_bind_int64(r->clock, 1, r->now);
		fine(r, sqlite3_step(r->clock));
		sqlite3_reset(r->clock);
	}
	if (r->failed || !fine(r, sqlite3_exec(r->db, "COMMIT", NULL, NULL, NULL))) {
		sqlite3_exec(r->db, "ROLLBACK", NULL, NULL, NULL);
		return;
	}
	r->nlines = 0;
	r->kept_now = r->now;
	r->kept_seq = r->seq;
}

bool slop_tick(slop_run *r)
{
	if (r->failed) return false;
	if (r->waiting) {
		keep(r, false);
		if (r->waiting || r->failed) return !r->failed;
	}
	outside(r);
	if (r->failed) return false;
	advance(r);
	keep(r, false);
	return !r->failed;
}

bool slop_waiting(const slop_run *r) { return r->waiting; }

bool slop_save(slop_run *r)
{
	if (!r->failed) keep(r, true);
	return !r->failed && !r->waiting;
}

void slop_send(slop_run *r, int kind, int64_t entity, int64_t a, int64_t b)
{
	if (r->failed || kind < 0 || kind >= r->game->nkinds || r->game->kinds[kind].source != SLOP_INPUT) return;
	if (r->ninputs == r->capinputs) r->inputs = more(r->inputs, &r->capinputs, sizeof *r->inputs);
	queued *in = &r->inputs[r->ninputs++];
	in->event.kind = kind;
	in->event.entity = entity;
	in->event.a = a;
	in->event.b = b;
	in->seq = 0;
}

/* ---- a log that is played again ---- */

static void release(slop_run *r)
{
	if (!r) return;
	if (r->store) {
		for (int i = 0; i < r->game->ntables; i++) sqlite3_finalize(r->store[i]);
	}
	if (r->follows) {
		for (int i = 0; i < r->game->nadjustments; i++) sqlite3_finalize(r->follows[i]);
	}
	sqlite3_finalize(r->log);
	sqlite3_finalize(r->clock);
	sqlite3_finalize(r->asks);
	sqlite3_finalize(r->expected);
	sqlite3_close(r->db);
	free_world(r->game, r->world);
	free_world(r->game, r->kept);
	free_world(r->game, r->shot);
	free(r->store);
	free(r->follows);
	free(r->inputs);
	free(r->queue);
	free(r->out.items);
	free(r->lines);
	free(r);
}

/* A line that the log of a file says came from outside: something that was sent, or something that was changed */
typedef struct {
	int64_t seq, tick, entity, a, b;
	int kind;                              /* -1 if the game has no such kind */
} arrival;

typedef struct { arrival *lines; size_t n, cap; } arrivals;

/* What the log of a file says came from outside after one of its lines, in the order of the log */
static bool arrived(const slop_game *game, sqlite3 *file, int64_t after, arrivals *to)
{
	sqlite3_stmt *st = NULL;
	int status = sqlite3_prepare_v2(file, "SELECT seq, tick, kind, entity, a, b FROM event WHERE actor IS NOT NULL AND seq > ?1 "
	                                      "ORDER BY seq", -1, &st, NULL);
	if (status == SQLITE_OK) {
		sqlite3_bind_int64(st, 1, after);
		while ((status = sqlite3_step(st)) == SQLITE_ROW) {
			const char *name = (const char *)sqlite3_column_text(st, 2);
			arrival *l;
			if (to->n == to->cap) to->lines = more(to->lines, &to->cap, sizeof *to->lines);
			l = &to->lines[to->n++];
			l->seq = sqlite3_column_int64(st, 0);
			l->tick = sqlite3_column_int64(st, 1);
			l->kind = name ? slop_kind_named(game, name) : -1;
			l->entity = sqlite3_column_int64(st, 3);
			l->a = sqlite3_column_int64(st, 4);
			l->b = sqlite3_column_int64(st, 5);
		}
	}
	sqlite3_finalize(st);
	return status == SQLITE_DONE;
}

/* A run that plays nothing of its own.  It begins with the world as the game does, which is in nobody's file, and
 * goes the way that a log says.  NULL, and why, if there is no making that world. */
static slop_run *beginning(const slop_game *game, char *why, size_t size)
{
	sqlite3 *fresh = NULL;
	slop_run *r = calloc(1, sizeof *r);
	if (!r) abort();
	r->game = game;
	r->checking = true;
	r->follows = calloc((size_t)game->nadjustments + 1, sizeof *r->follows);
	if (!r->follows) abort();
	if (sqlite3_open(":memory:", &fresh) != SQLITE_OK || !create(game, fresh)) {
		snprintf(why, size, "%s", fresh ? sqlite3_errmsg(fresh) : "there is no memory for it");
	} else {
		r->world = load_world(game, fresh, why, size, NULL);
	}
	sqlite3_close(fresh);
	if (r->world) return r;
	release(r);
	return NULL;
}

/* A log that is played again: what it says came from outside in the tick that is next.  What was changed is at once,
 * and what was sent waits for the tick.  `next` is the first arrival that has not been dealt with. */
static void arrive(slop_run *r, const arrivals *from, size_t *next)
{
	while (going(r) && *next < from->n && from->lines[*next].tick <= r->now + 1) {
		const arrival *l = &from->lines[*next];
		const char *name = l->kind < 0 ? "nothing" : r->game->kinds[l->kind].name;
		int source = l->kind < 0 ? -1 : r->game->kinds[l->kind].source;
		int64_t before = 0;
		char what[200];
		if (l->tick <= r->now || (source != SLOP_INPUT && source != SLOP_CHANGE && source != SLOP_STATE)
		    || (source != SLOP_INPUT && r->ninputs)) {
			r->differs = true;
			snprintf(r->error, sizeof r->error, "line %lld of the file's log, %s in tick %lld, is nothing that can come from outside then",
			         (long long)l->seq, name, (long long)l->tick);
			break;
		}
		if (source == SLOP_INPUT) {
			if (r->ninputs == r->capinputs) r->inputs = more(r->inputs, &r->capinputs, sizeof *r->inputs);
			queued *in = &r->inputs[r->ninputs++];
			in->event.kind = l->kind;
			in->event.entity = l->entity;
			in->event.a = l->a;
			in->event.b = l->b;
			in->seq = l->seq;
		} else if (!next_is(r, l->seq)) {
			break;
		} else if (!change(r->game, r->world, l->kind, l->entity, l->a, &before, what, sizeof what)) {
			r->differs = true;
			snprintf(r->error, sizeof r->error, "line %lld of the file's log, in tick %lld: %s", (long long)l->seq, (long long)l->tick, what);
			break;
		} else if (before != l->b) {
			r->differs = true;
			snprintf(r->error, sizeof r->error, "line %lld of the file's log, %s in tick %lld, says that %lld was there before, and it was %lld",
			         (long long)l->seq, name, (long long)l->tick, (long long)l->b, (long long)before);
			break;
		} else if (l->seq == r->stop) {
			shoot(r);
		}
		(*next)++;
	}
}

/* Plays a run on to where the log of a file ends: tick after tick, each with what the file says came from outside in
 * it, and every line that the game writes on the way held to the file's.  `from` gets what has come from outside since
 * the last line that the run knows of, and `next` goes on through it.  `played` hears of every tick that went the way
 * the file says.  False, and why, if the file cannot be read.  Whether its log is what the game writes is for the run
 * to say: `differs`, and where in `error`. */
static bool replay_on(slop_run *r, sqlite3 *file, arrivals *from, size_t *next, void (*played)(void *context), void *context,
                      char *why, size_t size)
{
	char tick[32];
	size_t had = from->n;
	int64_t last;
	r->reads = file;
	if (!meta(file, "tick", tick, sizeof tick) || !arrived(r->game, file, r->seq, from)
	    || sqlite3_prepare_v2(file, "SELECT seq, tick, kind, entity, a, b, coalesce(cause, 0) FROM event "
	                                "WHERE actor IS NULL AND seq > ?1 ORDER BY seq", -1, &r->expected, NULL) != SQLITE_OK) {
		snprintf(why, size, "%s", sqlite3_errmsg(file));
		from->n = had;
		return false;
	}
	sqlite3_bind_int64(r->expected, 1, r->seq);
	last = strtoll(tick, NULL, 10);
	while (going(r)) {
		arrive(r, from, next);
		if (!going(r) || (r->now >= last && !r->ninputs && *next == from->n)) break;
		if (r->now >= last) {
			r->differs = true;
			snprintf(r->error, sizeof r->error, "the file says that %lld ticks have been played, and its log goes on to tick %lld",
			         (long long)last, (long long)(r->ninputs ? r->now + 1 : from->lines[*next].tick));
			break;
		}
		advance(r);
		if (going(r) && played) played(context);
	}
	if (going(r) && sqlite3_step(r->expected) == SQLITE_ROW) {
		r->differs = true;
		unwritten(r);
	}
	sqlite3_finalize(r->expected);
	r->expected = NULL;
	return true;
}

/* The log of a file, played again from the world as the game begins with.  This gives the run at the end of it, which
 * says whether the log was what the game writes, and whose world is where the log leads.  NULL, and why, if the file
 * cannot be read. */
static slop_run *replay_of(const slop_game *game, sqlite3 *file, char *why, size_t size)
{
	arrivals from = { NULL, 0, 0 };
	size_t next = 0;
	slop_run *r = beginning(game, why, size);
	if (r && !replay_on(r, file, &from, &next, NULL, NULL, why, size)) {
		release(r);
		r = NULL;
	}
	free(from.lines);
	return r;
}

/* ---- opening and closing ---- */

slop_run *slop_open(const slop_game *game, const char *path, const char *actor, const char *actor_kind, char *error, size_t size)
{
	slop_run *r = calloc(1, sizeof *r);
	sqlite3_stmt *st = NULL;
	int64_t objects = 0;
	char why[640] = "";
	if (!r) abort();
	r->game = game;
	r->store = calloc((size_t)game->ntables + 1, sizeof *r->store);
	r->follows = calloc((size_t)game->nadjustments + 1, sizeof *r->follows);
	if (!r->store || !r->follows) abort();

	if (sqlite3_libversion_number() < OLDEST) {
		snprintf(why, sizeof why, "SQLite %s is older than 3.25", sqlite3_libversion());
		goto failed;
	}
	if (sqlite3_open(path ? path : ":memory:", &r->db) != SQLITE_OK
	    || sqlite3_busy_timeout(r->db, PATIENCE) != SQLITE_OK
	    || !one_number(r->db, "SELECT count(*) FROM sqlite_master", &objects)) {
		snprintf(why, sizeof why, "%s", r->db ? sqlite3_errmsg(r->db) : "there is no memory for it");
		goto failed;
	}
	/* Whoever reads the file while it is played is not in the way of the game, and the game not in theirs.  Where that
	 * can't be had, as in memory, it is played all the same. */
	sqlite3_exec(r->db, "PRAGMA journal_mode = WAL; PRAGMA synchronous = NORMAL; PRAGMA foreign_keys = ON", NULL, NULL, NULL);
	if (!objects && !create(game, r->db)) {
		snprintf(why, sizeof why, "%s", sqlite3_errmsg(r->db));
		goto failed;
	}
	if (!recognize(game, r->db, why, sizeof why)) goto failed;

	/* The world is where the log of the file leads.  What the file has apart from that has been changed since, and is
	 * taken up with the first tick. */
	if (path) {
		slop_run *again = replay_of(game, r->db, why, sizeof why);
		if (!again) goto failed;
		if (!going(again)) {
			snprintf(why, sizeof why, "its log does not lead to a world: %s", again->error);
			release(again);
			goto failed;
		}
		r->world = again->world;
		r->now = again->now;
		r->seq = again->seq;
		again->world = NULL;
		release(again);
		r->look = true;
	} else {
		r->world = load_world(game, r->db, why, sizeof why, NULL);
		if (!r->world) goto failed;
	}
	r->kept = copy_world(game, r->world);
	r->kept_now = r->now;
	r->kept_seq = r->seq;
	put(r->world, 0, r->now);

	if (sqlite3_prepare_v2(r->db, "INSERT OR IGNORE INTO actor (name, kind) VALUES (?1, ?2)", -1, &st, NULL) == SQLITE_OK) {
		sqlite3_bind_text(st, 1, actor, -1, SQLITE_STATIC);
		sqlite3_bind_text(st, 2, actor_kind, -1, SQLITE_STATIC);
		if (sqlite3_step(st) != SQLITE_DONE) snprintf(why, sizeof why, "%s", sqlite3_errmsg(r->db));
	}
	sqlite3_finalize(st);
	st = NULL;
	if (why[0]) goto failed;
	if (sqlite3_prepare_v2(r->db, "SELECT id FROM actor WHERE name = ?1", -1, &st, NULL) == SQLITE_OK) {
		sqlite3_bind_text(st, 1, actor, -1, SQLITE_STATIC);
		if (sqlite3_step(st) == SQLITE_ROW) r->actor = sqlite3_column_int64(st, 0);
	}
	sqlite3_finalize(st);
	if (!r->actor) {
		snprintf(why, sizeof why, "\"%s\" is nothing that plays: a person, an llm or a program does", actor_kind);
		goto failed;
	}
	if (sqlite3_prepare_v2(r->db, "INSERT INTO event (seq, tick, actor, kind, entity, a, b, cause) "
	                              "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)", -1, &r->log, NULL) != SQLITE_OK
	    || sqlite3_prepare_v2(r->db, "UPDATE meta SET value = ?1 WHERE key = 'tick'", -1, &r->clock, NULL) != SQLITE_OK
	    || sqlite3_prepare_v2(r->db, "PRAGMA data_version", -1, &r->asks, NULL) != SQLITE_OK) {
		snprintf(why, sizeof why, "%s", sqlite3_errmsg(r->db));
		goto failed;
	}
	r->version = version(r);
	r->reads = r->db;
	sqlite3_busy_timeout(r->db, MOMENT);
	return r;
failed:
	if (error) snprintf(error, size, "%s: %s", path ? path : game->title, why);
	release(r);
	return NULL;
}

bool slop_close(slop_run *r)
{
	bool good;
	if (!r) return true;
	sqlite3_busy_timeout(r->db, PATIENCE);
	keep(r, true);
	good = !r->failed && !r->waiting;
	release(r);
	return good;
}

const slop_game *slop_game_of(const slop_run *r) { return r->game; }
const void *slop_world(const slop_run *r) { return r->world; }
int64_t slop_now(const slop_run *r) { return r->now; }

/* What a game counts of a log, as far as so many ticks and so many lines of it. */
static bool counted(const slop_game *game, sqlite3 *db, int which, int64_t ticks, int64_t lines, int64_t *value)
{
	sqlite3_stmt *st = NULL;
	bool good = false;
	if (which < 0 || which >= game->ncounts || !db) return false;
	if (sqlite3_prepare_v2(db, game->counts[which].asks, -1, &st, NULL) == SQLITE_OK) {
		/* A count that does not ask for one of the two has no place for it, which is no mistake. */
		sqlite3_bind_int64(st, 1, ticks);
		sqlite3_bind_int64(st, 2, lines);
		if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_type(st, 0) == SQLITE_INTEGER) {
			*value = sqlite3_column_int64(st, 0);
			good = true;
		}
	}
	sqlite3_finalize(st);
	return good;
}

bool slop_counted(slop_run *r, int which, int64_t *value) { return counted(r->game, r->db, which, r->now, r->seq, value); }
const char *slop_error(const slop_run *r) { return r->error; }
sqlite3 *slop_sqlite(slop_run *r) { return r->db; }

void slop_listen(slop_run *r, slop_hear hear, void *context)
{
	r->hear = hear;
	r->hearing = context;
}

/* ---- SQL from whoever plays, or from outside ---- */

/* What a statement of somebody's may do: read all there is, and change the world.  The log and the tables themselves
 * are not for it. */
static int may(void *context, int action, const char *first, const char *second, const char *third, const char *fourth)
{
	const slop_game *game = context;
	(void)second, (void)third, (void)fourth;
	switch (action) {
	case SQLITE_SELECT:
	case SQLITE_READ:
	case SQLITE_FUNCTION:
	case SQLITE_RECURSIVE:
		return SQLITE_OK;
	case SQLITE_UPDATE:
	case SQLITE_INSERT:
	case SQLITE_DELETE:
		if (first && (!strcmp(first, "tunable") || table_named(game, first, strlen(first)))) return SQLITE_OK;
		return SQLITE_DENY;
	default:
		return SQLITE_DENY;
	}
}

/* And what a statement of somebody who watches may do: read. */
static int may_look(void *context, int action, const char *first, const char *second, const char *third, const char *fourth)
{
	(void)context, (void)first, (void)second, (void)third, (void)fourth;
	return action == SQLITE_SELECT || action == SQLITE_READ || action == SQLITE_FUNCTION || action == SQLITE_RECURSIVE
	       ? SQLITE_OK : SQLITE_DENY;
}

/* `looks`: the statement is of somebody who watches, and changes nothing. */
static bool run_sql(const slop_game *game, sqlite3 *db, const char *sql, bool looks, slop_row row, void *context, bool *wrote,
                    char *error, size_t size)
{
	sqlite3_stmt *st = NULL;
	const char *rest = NULL;
	bool good = false;
	int status;
	*wrote = false;
	sqlite3_set_authorizer(db, looks ? may_look : may, (void *)game);
	status = sqlite3_prepare_v2(db, sql, -1, &st, &rest);
	while (rest && (*rest == ' ' || *rest == '\t' || *rest == '\n' || *rest == '\r' || *rest == ';')) rest++;
	if (status == SQLITE_AUTH && looks) {
		snprintf(error, size, "whoever watches a game changes nothing in it: a statement can ask, and that is all");
	} else if (status == SQLITE_AUTH) {
		snprintf(error, size, "that is not to be changed from here: the rows of the world, what can be tuned and the boxes are");
	} else if (status != SQLITE_OK) {
		snprintf(error, size, "%s", sqlite3_errmsg(db));
	} else if (!st) {
		snprintf(error, size, "there is no statement in that");
	} else if (rest && *rest) {
		snprintf(error, size, "one statement at a time");
	} else {
		int columns = sqlite3_column_count(st);
		const char **names = calloc((size_t)columns + 1, sizeof *names), **values = calloc((size_t)columns + 1, sizeof *values);
		if (!names || !values) abort();
		*wrote = !sqlite3_stmt_readonly(st);
		while ((status = sqlite3_step(st)) == SQLITE_ROW) {
			if (!row) continue;
			for (int c = 0; c < columns; c++) {
				const char *value = (const char *)sqlite3_column_text(st, c);
				names[c] = sqlite3_column_name(st, c);
				values[c] = value ? value : "";
			}
			row(context, columns, names, values);
		}
		good = status == SQLITE_DONE;
		if (busy(status)) snprintf(error, size, "somebody else is writing to the file: again in a moment");
		else if (!good) snprintf(error, size, "%s", sqlite3_errmsg(db));
		free(names);
		free(values);
	}
	sqlite3_finalize(st);
	sqlite3_set_authorizer(db, NULL, NULL);
	return good;
}

bool slop_sql(slop_run *r, const char *sql, slop_row row, void *context, char *error, size_t size)
{
	bool wrote = false, good;
	char why[640] = "";
	if (r->failed) snprintf(why, sizeof why, "%s", r->error);
	good = !r->failed && run_sql(r->game, r->db, sql, false, row, context, &wrote, why, sizeof why);
	if (wrote && good) r->look = r->own = true;
	if (!good && error) snprintf(error, size, "%s", why);
	return good;
}

bool slop_sql_from_outside(const slop_game *game, const char *path, const char *who, const char *who_kind, const char *sql,
                           slop_row row, void *context, char *error, size_t size)
{
	sqlite3 *db = NULL;
	sqlite3_stmt *st = NULL;
	char why[400] = "";
	bool good = false, wrote = false;
	int64_t actor = 0;
	if (sqlite3_open_v2(path, &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) {
		snprintf(why, sizeof why, "%s", db ? sqlite3_errmsg(db) : "there is no memory for it");
		goto done;
	}
	sqlite3_busy_timeout(db, PATIENCE);
	sqlite3_exec(db, "PRAGMA foreign_keys = ON", NULL, NULL, NULL);
	if (!recognize(game, db, why, sizeof why)) goto done;
	if (sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) {
		snprintf(why, sizeof why, "%s", sqlite3_errmsg(db));
		goto done;
	}
	good = run_sql(game, db, sql, false, row, context, &wrote, why, sizeof why);
	if (good && wrote) {
		/* The change and whose it is go into the file together. */
		good = sqlite3_prepare_v2(db, "INSERT OR IGNORE INTO actor (name, kind) VALUES (?1, ?2)", -1, &st, NULL) == SQLITE_OK;
		if (good) {
			sqlite3_bind_text(st, 1, who, -1, SQLITE_STATIC);
			sqlite3_bind_text(st, 2, who_kind, -1, SQLITE_STATIC);
			good = sqlite3_step(st) == SQLITE_DONE;
		}
		sqlite3_finalize(st);
		st = NULL;
		good = good && sqlite3_prepare_v2(db, "SELECT id FROM actor WHERE name = ?1", -1, &st, NULL) == SQLITE_OK;
		if (good) {
			sqlite3_bind_text(st, 1, who, -1, SQLITE_STATIC);
			if (sqlite3_step(st) == SQLITE_ROW) actor = sqlite3_column_int64(st, 0);
		}
		sqlite3_finalize(st);
		st = NULL;
		if (good && !actor) {
			snprintf(why, sizeof why, "\"%s\" is nothing that changes a world: a person, an llm or a program does", who_kind);
			good = false;
		}
		good = good && sqlite3_prepare_v2(db, "INSERT OR REPLACE INTO meta (key, value) VALUES ('designer', ?1)", -1, &st, NULL) == SQLITE_OK;
		if (good) {
			sqlite3_bind_text(st, 1, who, -1, SQLITE_STATIC);
			good = sqlite3_step(st) == SQLITE_DONE;
		}
		sqlite3_finalize(st);
		if (!good && !why[0]) snprintf(why, sizeof why, "%s", sqlite3_errmsg(db));
	}
	if (!good || sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) != SQLITE_OK) {
		if (good) snprintf(why, sizeof why, "%s", sqlite3_errmsg(db));
		good = false;
		sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
	}
done:
	if (!good && error) snprintf(error, size, "%s: %s", path, why);
	sqlite3_close(db);
	return good;
}

/* ---- a game that is watched ---- */

#define EVERY 32                           /* a view keeps the world as it was after every so many ticks */

/* The world as it was after a tick, the last line of the log by then, and the first arrival after it */
typedef struct {
	int64_t tick, seq;
	size_t next;
	void *world;
} frame;

struct slop_view {
	const slop_game *game;
	sqlite3 *db;                           /* the file, which a view only reads */
	slop_run *edge;                        /* the log played as far as it goes, and held to the file's on the way */
	slop_run *at;                          /* and played as far as what is shown */
	arrivals from;                         /* all that came from outside */
	size_t edge_next, at_next;             /* the first of it that each of the two has not dealt with */
	frame *frames;
	size_t nframes, capframes;
	int64_t ticks, lines;                  /* so much of the log there is, and is what the game writes */
	int64_t first;                         /* the first line of the tick that is shown; 0 before anything is */
	int64_t line;                          /* the line that is shown, if the tick is shown in part; 0 if all of it is */
	void *shot;                            /* and the world as it was then */
	int64_t version;                       /* what the file said when the view last looked */
	sqlite3_stmt *asks, *reads, *finds;
	char *who, *who_kind;                  /* whoever watches, if they said who they are */
	char error[640];
};

/* The log goes on by a tick that is what the game writes.  Every so often the world is kept, to go back to. */
static void played(void *context)
{
	slop_view *v = context;
	frame *f;
	v->ticks = v->edge->now;
	v->lines = v->edge->seq;
	if (v->ticks % EVERY) return;
	if (v->nframes == v->capframes) v->frames = more(v->frames, &v->capframes, sizeof *v->frames);
	f = &v->frames[v->nframes++];
	f->tick = v->ticks;
	f->seq = v->lines;
	f->next = v->edge_next;
	f->world = copy_world(v->game, v->edge->world);
}

/* What the file's log has that the view has not read, as it is at one moment. */
static bool catch_up(slop_view *v, char *why, size_t size)
{
	bool good;
	sqlite3_exec(v->db, "BEGIN", NULL, NULL, NULL);
	good = replay_on(v->edge, v->db, &v->from, &v->edge_next, played, v, why, size);
	sqlite3_exec(v->db, "COMMIT", NULL, NULL, NULL);
	return good;
}

/* Somebody watches, and the file gets to know them as a viewer, if it is this game's and can be written.  False only
 * if `kind` is nothing that watches. */
/* A text of one's own */
static char *copy_of(const char *text)
{
	size_t size = strlen(text) + 1;
	char *copy = malloc(size);
	if (!copy) abort();
	memcpy(copy, text, size);
	return copy;
}

static bool seen_by(const slop_game *game, const char *path, const char *who, const char *kind, char *why, size_t size)
{
	sqlite3 *db = NULL;
	sqlite3_stmt *st = NULL;
	char other[640];
	int64_t actor = 0;
	bool known = false, good = true;
	if (sqlite3_open_v2(path, &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) goto done;
	sqlite3_busy_timeout(db, PATIENCE);
	sqlite3_exec(db, "PRAGMA foreign_keys = ON", NULL, NULL, NULL);
	if (!recognize(game, db, other, sizeof other) || sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) goto done;
	if (sqlite3_prepare_v2(db, "INSERT OR IGNORE INTO actor (name, kind) VALUES (?1, ?2)", -1, &st, NULL) == SQLITE_OK) {
		sqlite3_bind_text(st, 1, who, -1, SQLITE_STATIC);
		sqlite3_bind_text(st, 2, kind, -1, SQLITE_STATIC);
		known = sqlite3_step(st) == SQLITE_DONE;
	}
	sqlite3_finalize(st);
	st = NULL;
	if (known && sqlite3_prepare_v2(db, "SELECT id FROM actor WHERE name = ?1", -1, &st, NULL) == SQLITE_OK) {
		sqlite3_bind_text(st, 1, who, -1, SQLITE_STATIC);
		if (sqlite3_step(st) == SQLITE_ROW) actor = sqlite3_column_int64(st, 0);
	}
	sqlite3_finalize(st);
	st = NULL;
	if (known && !actor) {
		snprintf(why, size, "\"%s\" is nothing that watches: a person, an llm or a program does", kind);
		good = false;
	}
	if (actor && sqlite3_prepare_v2(db, "INSERT OR IGNORE INTO member (actor, role) VALUES (?1, 'viewer')", -1, &st, NULL) == SQLITE_OK) {
		sqlite3_bind_int64(st, 1, actor);
		sqlite3_step(st);
	}
	sqlite3_finalize(st);
	sqlite3_exec(db, good ? "COMMIT" : "ROLLBACK", NULL, NULL, NULL);
done:
	sqlite3_close(db);
	return good;
}

static int64_t version_of(slop_view *v)
{
	int64_t now = v->version;
	if (sqlite3_step(v->asks) == SQLITE_ROW) now = sqlite3_column_int64(v->asks, 0);
	sqlite3_reset(v->asks);
	return now;
}

slop_view *slop_view_open(const slop_game *game, const char *path, const char *who, const char *who_kind, char *error, size_t size)
{
	slop_view *v = calloc(1, sizeof *v);
	char why[640] = "";
	if (!v) abort();
	v->game = game;
	if (sqlite3_libversion_number() < OLDEST) {
		snprintf(why, sizeof why, "SQLite %s is older than 3.25", sqlite3_libversion());
		goto failed;
	}
	if (who && !seen_by(game, path, who, who_kind ? who_kind : "person", why, sizeof why)) goto failed;
	if (who) v->who = copy_of(who), v->who_kind = copy_of(who_kind ? who_kind : "person");
	if (sqlite3_open_v2(path, &v->db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) {
		snprintf(why, sizeof why, "%s", v->db ? sqlite3_errmsg(v->db) : "there is no memory for it");
		goto failed;
	}
	sqlite3_busy_timeout(v->db, PATIENCE);
	if (!recognize(game, v->db, why, sizeof why)) goto failed;
	v->edge = beginning(game, why, sizeof why);
	v->at = v->edge ? beginning(game, why, sizeof why) : NULL;
	if (!v->at) goto failed;
	v->at->reads = v->db;
	put(v->edge->world, 0, 0);
	played(v);
	if (sqlite3_prepare_v2(v->db, "PRAGMA data_version", -1, &v->asks, NULL) != SQLITE_OK
	    || sqlite3_prepare_v2(v->db, "SELECT event.seq, event.tick, actor.name, event.kind, event.entity, event.a, event.b, "
	                                 "coalesce(event.cause, 0) FROM event LEFT JOIN actor ON actor.id = event.actor "
	                                 "WHERE event.seq >= ?1 AND event.seq <= ?2 ORDER BY event.seq", -1, &v->reads, NULL) != SQLITE_OK
	    || sqlite3_prepare_v2(v->db, "SELECT tick FROM event WHERE seq = ?1", -1, &v->finds, NULL) != SQLITE_OK) {
		snprintf(why, sizeof why, "%s", sqlite3_errmsg(v->db));
		goto failed;
	}
	v->version = version_of(v);
	if (!catch_up(v, why, sizeof why)) goto failed;
	if (!going(v->edge)) {
		snprintf(why, sizeof why, "its log does not lead to a world: %s", v->edge->error);
		goto failed;
	}
	slop_view_to_tick(v, v->ticks);
	return v;
failed:
	if (error) snprintf(error, size, "%s: %s", path, why);
	slop_view_close(v);
	return NULL;
}

void slop_view_close(slop_view *v)
{
	if (!v) return;
	sqlite3_finalize(v->asks);
	sqlite3_finalize(v->reads);
	sqlite3_finalize(v->finds);
	release(v->edge);                      /* before the file is closed: they have asked its log what the game adds */
	release(v->at);
	sqlite3_close(v->db);
	for (size_t i = 0; i < v->nframes; i++) free_world(v->game, v->frames[i].world);
	free_world(v->game, v->shot);
	free(v->frames);
	free(v->from.lines);
	free(v->who);
	free(v->who_kind);
	free(v);
}

bool slop_view_follow(slop_view *v)
{
	int64_t before = v->ticks, now;
	char why[640] = "";
	if (!going(v->edge)) return false;
	now = version_of(v);
	if (now == v->version) return false;
	if (!catch_up(v, why, sizeof why)) return false;       /* the file was not to be read just now: next time */
	v->version = now;
	if (!going(v->edge)) snprintf(v->error, sizeof v->error, "its log goes on in a way that the game does not write: %s", v->edge->error);
	return v->ticks > before;
}

bool slop_view_to_tick(slop_view *v, int64_t tick)
{
	slop_run *at = v->at;
	int64_t before;
	size_t i;
	if (tick > v->ticks) tick = v->ticks;
	if (tick < 0) tick = 0;
	free_world(v->game, v->shot);
	v->shot = NULL;
	v->line = 0;
	if (v->first && at->now == tick) return going(at);
	/* The tick before it is played first, so that it is known where the lines of this one begin: from the world that
	 * was kept last before that, unless what is shown now is nearer. */
	before = tick > 0 ? tick - 1 : 0;
	i = (size_t)(before / EVERY);
	if (i >= v->nframes) i = v->nframes - 1;
	if (!v->first || at->now > before || v->frames[i].tick > at->now) {
		free_world(v->game, at->world);
		at->world = copy_world(v->game, v->frames[i].world);
		at->now = v->frames[i].tick;
		at->seq = v->frames[i].seq;
		at->ninputs = 0;
		v->at_next = v->frames[i].next;
	}
	while (going(at) && at->now < before) {
		arrive(at, &v->from, &v->at_next);
		advance(at);
	}
	v->first = at->seq + 1;
	if (going(at) && at->now < tick) {
		arrive(at, &v->from, &v->at_next);
		advance(at);
	}
	return going(at);
}

bool slop_view_to_line(slop_view *v, int64_t seq)
{
	slop_run *at = v->at;
	int64_t tick = 0;
	if (seq < 1 || seq > v->lines) return false;
	sqlite3_bind_int64(v->finds, 1, seq);
	if (sqlite3_step(v->finds) == SQLITE_ROW) tick = sqlite3_column_int64(v->finds, 0);
	sqlite3_reset(v->finds);
	if (tick < 1 || tick > v->ticks || !slop_view_to_tick(v, tick - 1)) return false;
	v->first = at->seq + 1;
	at->stop = seq;
	arrive(at, &v->from, &v->at_next);
	advance(at);
	at->stop = 0;
	v->shot = at->shot;
	at->shot = NULL;
	v->line = v->shot ? seq : 0;
	return going(at) && v->shot;
}

void slop_view_read(slop_view *v, int64_t first, int64_t last, slop_read read, void *context)
{
	if (last > v->lines) last = v->lines;
	sqlite3_bind_int64(v->reads, 1, first);
	sqlite3_bind_int64(v->reads, 2, last);
	while (sqlite3_step(v->reads) == SQLITE_ROW) {
		const char *kind = (const char *)sqlite3_column_text(v->reads, 3);
		slop_line l;
		l.seq = sqlite3_column_int64(v->reads, 0);
		l.tick = sqlite3_column_int64(v->reads, 1);
		l.actor = (const char *)sqlite3_column_text(v->reads, 2);
		l.kind = kind ? slop_kind_named(v->game, kind) : -1;
		l.entity = sqlite3_column_int64(v->reads, 4);
		l.a = sqlite3_column_int64(v->reads, 5);
		l.b = sqlite3_column_int64(v->reads, 6);
		l.cause = sqlite3_column_int64(v->reads, 7);
		if (l.kind >= 0) read(context, &l);
	}
	sqlite3_reset(v->reads);
}

int64_t slop_view_outside(const slop_view *v, int64_t seq, bool onward)
{
	int64_t found = 0;
	for (size_t i = 0; i < v->from.n && v->from.lines[i].seq <= v->lines; i++) {
		if (v->from.lines[i].seq > seq) return onward ? v->from.lines[i].seq : found;
		if (v->from.lines[i].seq < seq) found = v->from.lines[i].seq;
	}
	return onward ? 0 : found;
}

bool slop_view_sql(slop_view *v, const char *sql, slop_row row, void *context, char *error, size_t size)
{
	bool wrote = false;
	char why[640] = "";
	bool good = run_sql(v->game, v->db, sql, true, row, context, &wrote, why, sizeof why);
	if (!good && error) snprintf(error, size, "%s", why);
	return good;
}

const void *slop_view_world(const slop_view *v) { return v->shot ? v->shot : v->at->world; }
int64_t slop_view_tick(const slop_view *v) { return v->at->now; }

bool slop_view_counted(slop_view *v, int which, int64_t *value)
{
	return counted(v->game, v->db, which, v->line ? v->at->now - 1 : v->at->now, v->line ? v->line : v->at->seq, value);
}
int64_t slop_view_ticks(const slop_view *v) { return v->ticks; }
int64_t slop_view_line(const slop_view *v) { return v->line ? v->line : v->at->seq; }
int64_t slop_view_lines(const slop_view *v) { return v->lines; }
int64_t slop_view_first(const slop_view *v) { return v->first; }
int64_t slop_view_last(const slop_view *v) { return v->at->seq; }
bool slop_view_whole(const slop_view *v) { return !v->line; }
const char *slop_view_error(const slop_view *v) { return v->error; }

/* ---- for whoever shows a game ---- */

bool slop_say(const slop_game *game, int kind, int64_t entity, int64_t a, int64_t b, char *text, size_t size)
{
	size_t n = 0;
	if (kind < 0 || kind >= game->nkinds || !game->kinds[kind].says[0] || !size) return false;
	for (const char *c = game->kinds[kind].says; *c && n + 1 < size; c++) {
		if (*c != '#' && *c != '$' && *c != '%') {
			text[n++] = *c;
			continue;
		}
		int digits = snprintf(text + n, size - n, "%lld", (long long)(*c == '#' ? entity : *c == '$' ? a : b));
		n = digits < 0 || (size_t)digits >= size - n ? size - 1 : n + (size_t)digits;
	}
	text[n] = 0;
	return true;
}

void slop_letters(const slop_game *game, const void *world, char *cells)
{
	memset(cells, ' ', (size_t)game->width * (size_t)game->height);
	for (int i = 0; i < game->ntables; i++) {
		const slop_table *t = &game->tables[i];
		const char *rows = rows_of(world, t);
		int64_t n = get(world, t->count);
		if (!t->glyphs || t->x < 0 || t->y < 0) continue;
		for (int64_t row = 0; row < n; row++) {
			const char *at = rows + (size_t)row * t->row_size;
			int64_t x = get(at, t->columns[t->x].offset), y = get(at, t->columns[t->y].offset);
			char glyph = t->glyphs[t->state < 0 ? 0 : get(at, t->columns[t->state].offset)];
			if (glyph != ' ' && x >= 0 && x < game->width && y >= 0 && y < game->height) cells[y * game->width + x] = glyph;
		}
	}
}

/* The cell that a part of the world is in: parts to the left of the world, or above it, are in cells before the first. */
static int64_t cell_of(int64_t part, int64_t cell) { return part >= 0 ? part / cell : -((cell - 1 - part) / cell); }

void slop_boxes(const slop_game *game, const void *world, char *cells)
{
	const slop_table *boxes = game->boxes < 0 ? NULL : &game->tables[game->boxes];
	memset(cells, ' ', (size_t)game->width * (size_t)game->height);
	for (int i = 0; boxes && i < game->ntables; i++) {
		const slop_table *t = &game->tables[i];
		const char *rows = rows_of(world, t);
		int64_t n = get(world, t->count);
		if (t->x < 0 || t->y < 0) continue;
		for (int64_t row = 0; row < n; row++) {
			const char *at = rows + (size_t)row * t->row_size;
			int64_t x = get(at, t->columns[t->x].offset), y = get(at, t->columns[t->y].offset);
			int64_t state = t->state < 0 ? 0 : get(at, t->columns[t->state].offset);
			for (int hurt = 0; hurt < 2; hurt++) {
				int64_t first = hurt ? t->hurt : t->hit, left, top;
				const slop_box *box;
				if (first < 0 || first + state >= get(world, boxes->count)) continue;
				box = (const slop_box *)(const void *)(rows_of(world, boxes) + (size_t)(first + state) * boxes->row_size);
				if (box->w <= 0 || box->h <= 0) continue;
				left = x * game->cell + box->x;
				top = y * game->cell + box->y;
				for (int64_t cy = cell_of(top, game->cell); cy <= cell_of(top + box->h - 1, game->cell); cy++) {
					for (int64_t cx = cell_of(left, game->cell); cx <= cell_of(left + box->w - 1, game->cell); cx++) {
						char *cell = cx >= 0 && cx < game->width && cy >= 0 && cy < game->height ? &cells[cy * game->width + cx] : NULL;
						if (cell) *cell = *cell == ' ' || *cell == (hurt ? 'o' : '!') ? (hurt ? 'o' : '!') : 'X';
					}
				}
			}
		}
	}
}

int slop_kind_named(const slop_game *game, const char *name)
{
	for (int i = 0; i < game->nkinds; i++) {
		if (!strcmp(game->kinds[i].name, name)) return i;
	}
	return -1;
}

/* ---- the proof ---- */

/* Where the world that the log leads to is not the one that the file has: false if it is the same everywhere. */
static bool worlds_differ(const slop_game *game, const void *played, const void *kept, char *text, size_t size)
{
	for (int i = 0; i < game->ntunables; i++) {
		int64_t ours = get(played, game->tunables[i].offset), theirs = get(kept, game->tunables[i].offset);
		if (ours == theirs) continue;
		snprintf(text, size, "%s is %lld in the file, and %lld where its log leads", game->tunables[i].name,
		         (long long)theirs, (long long)ours);
		return true;
	}
	for (int i = 0; i < game->ntables; i++) {
		const slop_table *t = &game->tables[i];
		const char *ours = rows_of(played, t), *theirs = rows_of(kept, t);
		int64_t n = get(played, t->count);
		if (n != get(kept, t->count)) {
			snprintf(text, size, "%s has %lld rows in the file, and %lld where its log leads", t->name,
			         (long long)get(kept, t->count), (long long)n);
			return true;
		}
		for (int64_t row = 0; row < n; row++) {
			const char *mine = ours + (size_t)row * t->row_size, *its = theirs + (size_t)row * t->row_size;
			if (get(mine, 0) != get(its, 0)) {
				snprintf(text, size, "%s %lld is not in the file", t->name, (long long)get(mine, 0));
				return true;
			}
			for (int c = 0; c < t->ncolumns; c++) {
				const slop_column *column = &t->columns[c];
				int64_t a = get(mine, column->offset), b = get(its, column->offset);
				if (a == b) continue;
				if (column->states) {
					snprintf(text, size, "%s %lld is %s in the file, and %s where its log leads", t->name,
					         (long long)get(mine, 0), column->states[b], column->states[a]);
				} else {
					snprintf(text, size, "%s %lld has %lld for its %s in the file, and %lld where its log leads", t->name,
					         (long long)get(mine, 0), (long long)b, column->name, (long long)a);
				}
				return true;
			}
		}
	}
	return false;
}

/* The proof, and in `why` where it fails */
static int check(const slop_game *game, const char *path, char *why, size_t size)
{
	sqlite3 *file = NULL;
	slop_run *r = NULL;
	void *kept = NULL;
	int result = 2;

	/* The file as it is, which nothing here changes. */
	if (sqlite3_open_v2(path, &file, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) {
		sqlite3_close(file);
		file = NULL;
		if (sqlite3_open_v2(path, &file, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) {
			snprintf(why, size, "%s", file ? sqlite3_errmsg(file) : "there is no memory for it");
			goto done;
		}
	}
	sqlite3_busy_timeout(file, PATIENCE);
	if (!recognize(game, file, why, size)) goto done;
	/* The log and the world are read as they are at one moment, whoever writes to the file meanwhile. */
	sqlite3_exec(file, "BEGIN", NULL, NULL, NULL);
	r = replay_of(game, file, why, size);
	kept = r ? load_world(game, file, why, size, NULL) : NULL;
	sqlite3_exec(file, "COMMIT", NULL, NULL, NULL);
	if (!r || !kept) goto done;
	if (r->failed) {
		snprintf(why, size, "%s", r->error);
	} else if (r->differs) {
		result = 1;
		snprintf(why, size, "%s", r->error);
	} else {
		result = worlds_differ(game, r->world, kept, why, size) ? 1 : 0;
	}
done:
	free_world(game, kept);
	release(r);
	sqlite3_close(file);
	return result;
}

int slop_check(const slop_game *game, const char *path, FILE *report)
{
	char why[640] = "";
	int result = check(game, path, why, sizeof why);
	if (result && report) fprintf(report, "%s: %s\n", path, why);
	return result;
}

/* ---- what the logs of several games come to ---- */

bool slop_tally(const slop_game *game, const char *const *paths, int n, slop_row row, void *context, char *error, size_t size)
{
	sqlite3 *sums = NULL, *file = NULL;
	sqlite3_stmt *reads = NULL, *writes = NULL;
	char why[640] = "";
	const char *at = game->title;
	bool good = false, wrote = false;
	if (sqlite3_libversion_number() < OLDEST) {
		snprintf(why, sizeof why, "SQLite %s is older than 3.25", sqlite3_libversion());
		goto done;
	}
	if (sqlite3_open(":memory:", &sums) != SQLITE_OK
	    || sqlite3_exec(sums, "CREATE TABLE said (id INTEGER, name TEXT, value INTEGER, says TEXT)", NULL, NULL, NULL) != SQLITE_OK
	    || sqlite3_prepare_v2(sums, "INSERT INTO said (id, name, value, says) VALUES (?1, ?2, ?3, ?4)", -1, &writes, NULL) != SQLITE_OK) {
		snprintf(why, sizeof why, "%s", sums ? sqlite3_errmsg(sums) : "there is no memory for it");
		goto done;
	}
	for (int i = 0; i < n; i++) {
		int status;
		at = paths[i];
		if (sqlite3_open_v2(at, &file, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) {
			snprintf(why, sizeof why, "%s", file ? sqlite3_errmsg(file) : "there is no memory for it");
			goto done;
		}
		sqlite3_busy_timeout(file, PATIENCE);
		if (!recognize(game, file, why, sizeof why)) goto done;
		if (sqlite3_prepare_v2(file, "SELECT id, name, value, says FROM tally ORDER BY id", -1, &reads, NULL) != SQLITE_OK) {
			snprintf(why, sizeof why, "%s", sqlite3_errmsg(file));
			goto done;
		}
		while ((status = sqlite3_step(reads)) == SQLITE_ROW) {
			sqlite3_bind_int64(writes, 1, sqlite3_column_int64(reads, 0));
			sqlite3_bind_text(writes, 2, (const char *)sqlite3_column_text(reads, 1), -1, SQLITE_TRANSIENT);
			sqlite3_bind_int64(writes, 3, sqlite3_column_int64(reads, 2));
			sqlite3_bind_text(writes, 4, (const char *)sqlite3_column_text(reads, 3), -1, SQLITE_TRANSIENT);
			if (sqlite3_step(writes) != SQLITE_DONE) {
				snprintf(why, sizeof why, "%s", sqlite3_errmsg(sums));
				goto done;
			}
			sqlite3_reset(writes);
		}
		if (status != SQLITE_DONE) {
			snprintf(why, sizeof why, "%s", sqlite3_errmsg(file));
			goto done;
		}
		sqlite3_finalize(reads);
		reads = NULL;
		sqlite3_close(file);
		file = NULL;
	}
	at = game->title;
	good = run_sql(game, sums, "SELECT name, count(*) AS games, sum(value) AS sum, min(value) AS least, max(value) AS most, says "
	                           "FROM said GROUP BY id, name ORDER BY id", true, row, context, &wrote, why, sizeof why);
done:
	if (!good && error) snprintf(error, size, "%s: %s", at, why);
	sqlite3_finalize(reads);
	sqlite3_finalize(writes);
	sqlite3_close(file);
	sqlite3_close(sums);
	return good;
}

/* ---- a game that is played on from a tick ---- */

/* The rows that a statement reads in one file, written into another file by another statement: column for column.  If
 * the statement that reads asks up to which line of the log, it is told.  False, and why, if either file refuses. */
static bool copy_rows(sqlite3 *from, const char *reads, int64_t upto, sqlite3 *to, const char *writes, char *why, size_t size)
{
	sqlite3_stmt *in = NULL, *out = NULL;
	sqlite3 *refuses = from;
	int status;
	bool good = false;
	if (sqlite3_prepare_v2(from, reads, -1, &in, NULL) != SQLITE_OK) goto done;
	refuses = to;
	if (sqlite3_prepare_v2(to, writes, -1, &out, NULL) != SQLITE_OK) goto done;
	if (sqlite3_bind_parameter_count(in)) sqlite3_bind_int64(in, 1, upto);
	while ((status = sqlite3_step(in)) == SQLITE_ROW) {
		for (int c = 0; c < sqlite3_column_count(in); c++) sqlite3_bind_value(out, c + 1, sqlite3_column_value(in, c));
		if (sqlite3_step(out) != SQLITE_DONE) goto done;
		sqlite3_reset(out);
	}
	refuses = from;
	good = status == SQLITE_DONE;
done:
	if (!good) snprintf(why, size, "%s", sqlite3_errmsg(refuses));
	sqlite3_finalize(in);
	sqlite3_finalize(out);
	return good;
}

/* The rows of a table as a world has them, into a file that has the table as the game begins with it.  A table whose
 * rows neither come nor go keeps them, and gets what they hold; any other gets its rows anew. */
static bool store_table(sqlite3 *db, const void *world, const slop_table *t)
{
	text sql = { NULL, 0, 0 };
	sqlite3_stmt *st = NULL;
	const char *rows = rows_of(world, t);
	int64_t n = get(world, t->count);
	bool good = true;
	if (t->fixed && !t->ncolumns) return true;
	if (t->fixed) {
		add(&sql, "UPDATE %s SET ", t->name);
		for (int c = 0; c < t->ncolumns; c++) add(&sql, "%s%s = ?%d", c ? ", " : "", t->columns[c].name, c + 2);
		add(&sql, " WHERE id = ?1");
	} else {
		add(&sql, "DELETE FROM %s", t->name);
		good = sqlite3_exec(db, sql.s, NULL, NULL, NULL) == SQLITE_OK;
		sql.n = 0;
		add(&sql, "INSERT INTO %s (id", t->name);
		for (int c = 0; c < t->ncolumns; c++) add(&sql, ", %s", t->columns[c].name);
		add(&sql, ") VALUES (?1");
		for (int c = 0; c < t->ncolumns; c++) add(&sql, ", ?%d", c + 2);
		add(&sql, ")");
	}
	good = good && sqlite3_prepare_v2(db, sql.s, -1, &st, NULL) == SQLITE_OK;
	for (int64_t i = 0; good && i < n; i++) {
		const char *row = rows + (size_t)i * t->row_size;
		sqlite3_bind_int64(st, 1, get(row, 0));
		for (int c = 0; c < t->ncolumns; c++) {
			const slop_column *column = &t->columns[c];
			int64_t value = get(row, column->offset);
			if (column->states) sqlite3_bind_text(st, c + 2, column->states[value], -1, SQLITE_STATIC);
			else sqlite3_bind_int64(st, c + 2, value);
		}
		good = sqlite3_step(st) == SQLITE_DONE;
		sqlite3_reset(st);
	}
	sqlite3_finalize(st);
	free(sql.s);
	return good;
}

/* A world into a file that has the game as it begins: what can be tuned, and every table. */
static bool store_world(const slop_game *game, sqlite3 *db, const void *world)
{
	sqlite3_stmt *st = NULL;
	bool good = sqlite3_prepare_v2(db, "UPDATE tunable SET value = ?1 WHERE name = ?2", -1, &st, NULL) == SQLITE_OK;
	for (int i = 0; good && i < game->ntunables; i++) {
		sqlite3_bind_int64(st, 1, get(world, game->tunables[i].offset));
		sqlite3_bind_text(st, 2, game->tunables[i].name, -1, SQLITE_STATIC);
		good = sqlite3_step(st) == SQLITE_DONE;
		sqlite3_reset(st);
	}
	sqlite3_finalize(st);
	for (int i = 0; good && i < game->ntables; i++) good = store_table(db, world, &game->tables[i]);
	return good;
}

bool slop_view_from_here(slop_view *v, const char *path, char *error, size_t size)
{
	const slop_game *game = v->game;
	const slop_run *at = v->at;
	sqlite3 *db = NULL;
	sqlite3_stmt *st = NULL;
	char why[640] = "", proof[512] = "";
	int64_t objects = 0;
	bool there, said, begun = false, reading = false, good = false;
	FILE *file;

	if (!going(at)) {
		snprintf(why, sizeof why, "what is shown is not where the log leads: %s", at->error);
		goto done;
	}
	if (v->line) {
		snprintf(why, sizeof why, "tick %lld is shown as far as line %lld, and a game is played on from the end of a tick",
		         (long long)at->now, (long long)v->line);
		goto done;
	}
	/* A file of its own: one that is not there yet, or has nothing in it.  What SQLite takes for no file at all, and
	 * keeps nowhere, is none. */
	if (!path || !*path || !strcmp(path, ":memory:")) {
		snprintf(why, sizeof why, "that is no name for a file, and the game has to be kept somewhere to be played on");
		path = "";
		goto done;
	}
	file = fopen(path, "rb");
	there = file != NULL;
	if (file) fclose(file);
	if (sqlite3_open(path, &db) != SQLITE_OK || !one_number(db, "SELECT count(*) FROM sqlite_master", &objects)) {
		snprintf(why, sizeof why, "%s", db ? sqlite3_errmsg(db) : "there is no memory for it");
		goto done;
	}
	if (objects) {
		snprintf(why, sizeof why, "there is something in it already, and a game that is played on from a tick gets a file of its own");
		goto done;
	}
	sqlite3_busy_timeout(db, PATIENCE);
	sqlite3_exec(db, "PRAGMA foreign_keys = ON", NULL, NULL, NULL);

	/* The game as it begins.  Then the log as far as the tick that is shown, with those who are in it, and what they
	 * have been by then: one who has sent something has played, and one who has changed something is a designer.  Then
	 * where the game was gone back to before, if it was.  And then the world as it was after that tick.  All of it at
	 * once, as the file that is watched has it at one moment, and that is looked at once more first, for how far the
	 * game has been played by now.
	 *
	 * Who changes the file from outside is no matter of the tick: it is whoever the file that is watched names now. */
	slop_view_follow(v);
	begun = true;
	if (!tables_into(game, db)) {
		snprintf(why, sizeof why, "%s", sqlite3_errmsg(db));
		goto done;
	}
	reading = sqlite3_exec(v->db, "BEGIN", NULL, NULL, NULL) == SQLITE_OK;
	if (!copy_rows(v->db, "SELECT id, name, kind FROM actor WHERE id IN (SELECT actor FROM event WHERE seq <= ?1) "
	                      "OR id IN (SELECT actor FROM retry) OR name = (SELECT value FROM meta WHERE key = 'designer') "
	                      "ORDER BY id", at->seq,
	               db, "INSERT INTO actor (id, name, kind) VALUES (?1, ?2, ?3)", why, sizeof why)
	    || !copy_rows(v->db, "SELECT seq, tick, actor, kind, entity, a, b, cause FROM event WHERE seq <= ?1 ORDER BY seq", at->seq,
	                  db, "INSERT INTO event (seq, tick, actor, kind, entity, a, b, cause) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)",
	                  why, sizeof why)
	    || !copy_rows(v->db, "SELECT DISTINCT event.actor, CASE WHEN kind.source = 'input' THEN 'player' ELSE 'designer' END "
	                         "FROM event JOIN kind ON kind.name = event.kind WHERE event.actor IS NOT NULL AND event.seq <= ?1 "
	                         "ORDER BY 1, 2", at->seq,
	                  db, "INSERT INTO member (actor, role) VALUES (?1, ?2)", why, sizeof why)
	    || !copy_rows(v->db, "SELECT value FROM meta WHERE key = 'designer'", 0,
	                  db, "UPDATE meta SET value = ?1 WHERE key = 'designer'", why, sizeof why)
	    || !copy_rows(v->db, "SELECT id, tick, played, actor FROM retry ORDER BY id", 0,
	                  db, "INSERT INTO retry (id, tick, played, actor) VALUES (?1, ?2, ?3, ?4)", why, sizeof why)) {
		goto done;
	}
	sqlite3_exec(v->db, "COMMIT", NULL, NULL, NULL);
	reading = false;
	/* And this time: the tick, how far the game had been played, and who went back, if the view knows who watches. */
	said = !v->who || sqlite3_prepare_v2(db, "INSERT OR IGNORE INTO actor (name, kind) VALUES (?1, ?2)", -1, &st, NULL) == SQLITE_OK;
	if (said && v->who) {
		sqlite3_bind_text(st, 1, v->who, -1, SQLITE_STATIC);
		sqlite3_bind_text(st, 2, v->who_kind, -1, SQLITE_STATIC);
		said = sqlite3_step(st) == SQLITE_DONE;
	}
	sqlite3_finalize(st);
	st = NULL;
	said = said && sqlite3_prepare_v2(db, "INSERT INTO retry (tick, played, actor) VALUES (?1, ?2, (SELECT id FROM actor WHERE name = ?3))",
	                                  -1, &st, NULL) == SQLITE_OK;
	if (said) {
		sqlite3_bind_int64(st, 1, at->now);
		sqlite3_bind_int64(st, 2, v->ticks);
		if (v->who) sqlite3_bind_text(st, 3, v->who, -1, SQLITE_STATIC);
		said = sqlite3_step(st) == SQLITE_DONE;
	}
	sqlite3_finalize(st);
	st = NULL;
	said = said && store_world(game, db, at->world)
	       && sqlite3_prepare_v2(db, "UPDATE meta SET value = ?1 WHERE key = 'tick'", -1, &st, NULL) == SQLITE_OK;
	if (said) {
		sqlite3_bind_int64(st, 1, at->now);
		said = sqlite3_step(st) == SQLITE_DONE;
	}
	sqlite3_finalize(st);
	st = NULL;
	if (!said || sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) != SQLITE_OK) {
		snprintf(why, sizeof why, "%s", sqlite3_errmsg(db));
		goto done;
	}
	sqlite3_close(db);
	db = NULL;
	/* What is handed over is a game: its log leads to its world.  If the file that is watched was changed since it was
	 * read, it may not be, and then there is no file. */
	good = !check(game, path, proof, sizeof proof);
	if (!good) snprintf(why, sizeof why, "what there is of the log does not lead to the world that is shown: %s", proof);
done:
	if (reading) sqlite3_exec(v->db, "COMMIT", NULL, NULL, NULL);
	sqlite3_finalize(st);
	sqlite3_close(db);
	if (!good && begun) {
		/* Nothing is left of it: a file that was not there is gone again, and one that was empty is empty. */
		if (!there) remove(path);
		else if ((file = fopen(path, "wb")) != NULL) fclose(file);
	}
	if (!good && error) snprintf(error, size, "%s%s%s", path, *path ? ": " : "", why);
	return good;
}
