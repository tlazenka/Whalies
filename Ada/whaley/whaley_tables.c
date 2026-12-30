/*
 * Whaley -- a game of the log at one moment, as tables (see whaley_tables.h): a virtual table of SQLite for each. The session and the tick are
 * hidden columns of them, which SQL lets somebody write like the arguments of a function.
 */
#include "whaley_tables.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "letters.h"
#include "screen.h"
#include "whaley_replay.h"

#define TILE 32.0
#define PATIENCE 500000                        /* ticks that are played for one question, which is more than two hours. A single moment is always found. */
enum { ACROSS = 8, HIGH = 16 };                /* points for a letter */
enum { SESSION = 1, TICK = 2 };                /* which of the two somebody has given */

typedef struct { int level; const char *kind; long id; double across, up; const char *state; int jumps; } thing;

/* A row of `moment`, or one of `letters` */
typedef struct { thing it; char *line; } row;

typedef struct { sqlite3_vtab base; whaley_replay *replay; sqlite3 *log; bool letters; } table;
typedef struct {
	sqlite3_vtab_cursor base;
	row *rows;
	int n, at;
	bool letters, good;
	int64_t session;
	long tick;
	int64_t played;
} cursor;

/* ---- what is there at that moment ---- */

static row *add(cursor *c)
{
	if (!(c->n & (c->n - 1))) {
		row *more = realloc(c->rows, (size_t)(c->n ? c->n * 2 : 1) * sizeof *more);
		if (!more) {
			c->good = false;
			return NULL;
		}
		c->rows = more;
	}
	return memset(&c->rows[c->n++], 0, sizeof *c->rows);
}

static void add_thing(cursor *c, int level, const char *kind, long id, double x, double y, const char *state, int jumps)
{
	row *r = add(c);
	if (r) r->it = (thing){ level, kind, id, x / TILE, y / TILE, state, jumps };
}

/* While one level follows another both are in the picture, and the new one comes first. That is the one that this is about. */
static void write_things(cursor *c, whaley *g)
{
	whaley_level_view v;
	if (!whaley_level_views(g, &v, 1)) return;
	add_thing(c, v.number, "whale", 0, v.x, v.y, v.won ? "at the goal" : v.dead ? "burnt" : v.air_mode == WHALEY_GROUNDED ? "stands"
	          : v.air_mode == WHALEY_JUMPING_UP ? "rises" : "falls", -1);
	for (int i = 0; i < v.nbubbles; i++)
		add_thing(c, v.number, "bubble", v.bubbles[i].id, v.bubbles[i].x, v.bubbles[i].y, v.bubbles[i].held ? "held" : "free", v.bubbles[i].bounces);
	for (int i = 0; i < v.ncoins; i++) add_thing(c, v.number, "coin", v.coins[i].id, v.coins[i].x, v.coins[i].y, NULL, -1);
	for (int i = 0; i < v.nflames; i++) add_thing(c, v.number, "flame", i, v.flames[i].x, v.flames[i].y, v.flames[i].active ? "burns" : "out", -1);
}

static void write_letters(cursor *c, whaley *g)
{
	const int wide = whaley_screen_width(g), high = whaley_screen_height(g), cols = wide / ACROSS, rows = high / HIGH;
	const viewport v = { .cols = cols, .rows = rows, .width = (double)wide / cols, .height = (double)high / rows };
	screen_size(cols, rows);
	letters_draw(g, &v);
	for (int i = 0; i < rows; i++) {
		const char *line = screen_line(i);
		row *r = add(c);
		if (r && (r->line = malloc(strlen(line) + 1))) strcpy(r->line, line);
		else c->good = false;
	}
}

static void see(void *context, whaley *g, whaley_look *look)
{
	cursor *c = context;
	(void)look;
	if (c->letters) write_letters(c, g);
	else write_things(c, g);
}

/* The last one of which the log has the start, or where it has left another one */
static int64_t last_session(sqlite3 *log)
{
	sqlite3_stmt *st = NULL;
	int64_t last = 0;
	if (sqlite3_prepare_v2(log, "SELECT max((SELECT coalesce(max(session), 0) FROM main.start), (SELECT coalesce(max(session), 0) FROM main.divergence))", -1, &st, NULL)
	    == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW) last = sqlite3_column_int64(st, 0);
	sqlite3_finalize(st);
	return last;
}

/* ---- what SQLite asks of a table ---- */

static int connect_to(sqlite3 *db, void *replay, int argc, const char *const *argv, sqlite3_vtab **made, char **error)
{
	const bool letters = argc > 3 && !strcmp(argv[3], "letters");
	table *t;
	int status = sqlite3_declare_vtab(db, letters ? "CREATE TABLE letters (row INTEGER, line TEXT, session INTEGER HIDDEN, tick INTEGER HIDDEN)"
	                                              : "CREATE TABLE moment (level INTEGER, kind TEXT, id INTEGER, across REAL, up REAL, state TEXT, jumps INTEGER, "
	                                                "session INTEGER HIDDEN, tick INTEGER HIDDEN)");
	(void)error;
	if (status != SQLITE_OK) return status;
	sqlite3_vtab_config(db, SQLITE_VTAB_DIRECTONLY);               /* A view or a trigger of somebody's log can't play games. */
	if (!(t = sqlite3_malloc(sizeof *t))) return SQLITE_NOMEM;
	*t = (table){ .replay = replay, .log = db, .letters = letters };
	*made = &t->base;
	return SQLITE_OK;
}

static int disconnect(sqlite3_vtab *t)
{
	sqlite3_free(t);
	return SQLITE_OK;
}

/* The two that somebody can give have to be known when the game is played. If one of them comes from another table, that has to be read first. */
static int plan(sqlite3_vtab *vtab, sqlite3_index_info *info)
{
	const int first = ((table *)vtab)->letters ? 2 : 7;
	int given = 0, needed = 0, at[2] = { -1, -1 }, n = 0;
	for (int i = 0; i < info->nConstraint; i++) {
		const int which = info->aConstraint[i].iColumn - first;
		if (which < 0 || info->aConstraint[i].op != SQLITE_INDEX_CONSTRAINT_EQ) continue;
		if (!info->aConstraint[i].usable) needed |= 1 << which;
		else {
			given |= 1 << which;
			at[which] = i;
		}
	}
	if (needed & ~given) return SQLITE_CONSTRAINT;
	for (int k = 0; k < 2; k++)
		if (at[k] >= 0) {
			info->aConstraintUsage[at[k]].argvIndex = ++n;
			info->aConstraintUsage[at[k]].omit = 1;
		}
	info->idxNum = given;
	info->estimatedCost = 100000;
	info->estimatedRows = ((table *)vtab)->letters ? 35 : 140;
	return SQLITE_OK;
}

static int open_cursor(sqlite3_vtab *vtab, sqlite3_vtab_cursor **made)
{
	cursor *c = calloc(1, sizeof *c);
	if (!c) return SQLITE_NOMEM;
	c->letters = ((table *)vtab)->letters;
	*made = &c->base;
	return SQLITE_OK;
}

static void clear(cursor *c)
{
	for (int i = 0; i < c->n; i++) free(c->rows[i].line);
	free(c->rows);
	c->rows = NULL;
	c->n = c->at = 0;
}

static int close_cursor(sqlite3_vtab_cursor *base)
{
	clear((cursor *)base);
	free(base);
	return SQLITE_OK;
}

static void go(cursor *c, table *t, int given, int argc, sqlite3_value **argv)
{
	int64_t tick = INT32_MAX;
	for (int i = 0; i < argc; i++)
		if (sqlite3_value_type(argv[i]) != SQLITE_INTEGER) return;                     /* There is no such moment. */
	c->session = given & SESSION ? sqlite3_value_int64(argv[0]) : last_session(t->log);
	if (given & TICK) tick = sqlite3_value_int64(argv[argc - 1]);
	if (tick < 0 || tick > INT32_MAX || !whaley_replay_go(t->replay, c->session, (long)tick, 0)) return;
	c->tick = whaley_replay_at(t->replay);
	if (!(given & TICK) || c->tick == tick) again_look(whaley_replay_game(t->replay), see, c);
}

/* A game begins anew whenever another one has been asked for in between, so a question about many moments can take very long. */
static int filter(sqlite3_vtab_cursor *base, int given, const char *name, int argc, sqlite3_value **argv)
{
	cursor *c = (cursor *)base;
	table *t = (table *)base->pVtab;
	const int64_t before = whaley_replay_played(t->replay);
	(void)name;
	clear(c);
	if (c->played >= PATIENCE) return SQLITE_INTERRUPT;
	c->good = true;
	go(c, t, given, argc, argv);
	c->played += whaley_replay_played(t->replay) - before;
	return c->good ? SQLITE_OK : SQLITE_NOMEM;
}

static int next(sqlite3_vtab_cursor *base)
{
	((cursor *)base)->at++;
	return SQLITE_OK;
}

static int ends(sqlite3_vtab_cursor *base) { return ((cursor *)base)->at >= ((cursor *)base)->n; }

static int column(sqlite3_vtab_cursor *base, sqlite3_context *to, int i)
{
	const cursor *c = (cursor *)base;
	const row *r = &c->rows[c->at];
	if (c->letters && i >= 2) i += 5;                              /* The hidden ones come last in both. */
	else if (c->letters) {
		if (!i) sqlite3_result_int(to, c->at + 1);
		else sqlite3_result_text(to, r->line, -1, SQLITE_TRANSIENT);
		return SQLITE_OK;
	}
	switch (i) {
	case 0: sqlite3_result_int(to, r->it.level); break;
	case 1: sqlite3_result_text(to, r->it.kind, -1, SQLITE_STATIC); break;
	case 2: sqlite3_result_int64(to, r->it.id); break;
	case 3: sqlite3_result_double(to, r->it.across); break;
	case 4: sqlite3_result_double(to, r->it.up); break;
	case 5: if (r->it.state) sqlite3_result_text(to, r->it.state, -1, SQLITE_STATIC); break;
	case 6: if (r->it.jumps >= 0) sqlite3_result_int(to, r->it.jumps); break;
	case 7: sqlite3_result_int64(to, c->session); break;
	default: sqlite3_result_int64(to, c->tick);
	}
	return SQLITE_OK;
}

static int row_id(sqlite3_vtab_cursor *base, sqlite3_int64 *id)
{
	*id = ((cursor *)base)->at + 1;
	return SQLITE_OK;
}

static void forget(void *replay) { whaley_replay_close(replay); }

bool whaley_tables(sqlite3 *log)
{
	static const sqlite3_module module = {
		.iVersion = 1, .xCreate = connect_to, .xConnect = connect_to, .xBestIndex = plan, .xDisconnect = disconnect, .xDestroy = disconnect,
		.xOpen = open_cursor, .xClose = close_cursor, .xFilter = filter, .xNext = next, .xEof = ends, .xColumn = column, .xRowid = row_id,
	};
	/* The desk lists what has a remark (store.h). The letters are for a terminal: they have to be of one width. */
	static const char tables[] =
		"CREATE VIRTUAL TABLE temp.moment USING whaley ( -- The objects at moment(session, tick).\n    moment);"
		"CREATE VIRTUAL TABLE temp.letters USING whaley (letters)";
	whaley_replay *replay = whaley_replay_open(log);
	return replay && sqlite3_create_module_v2(log, "whaley", &module, replay, forget) == SQLITE_OK && sqlite3_exec(log, tables, NULL, NULL, NULL) == SQLITE_OK;
}
