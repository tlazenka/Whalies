/*
 * Whaley -- what happens in it, in Ada's event log (see whaley_log.h).
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L               /* fmemopen, mkdir */
#endif
#include "whaley_log.h"

#include <errno.h>
#include <math.h>
#include <sqlite3.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

/* What the build makes strings of: the documents, and the scripts of the recorded games, one after the other */
#include "beos_json.h"
#include "players_sql.h"
#include "recorded_games.h"
#include "star_json.h"
#include "steps_sql.h"
#include "whaley10_json.h"
#include "whaley26_json.h"
#include "whaley_json.h"

#define TILE 32

/* ---- where it is ---- */

static bool make_folder(const char *path)
{
	char part[700];
	snprintf(part, sizeof part, "%s", path);
	for (char *p = part + 1;; p++) {
		const char c = *p;
		if (c && c != '/') continue;
		*p = 0;
		if (mkdir(part, 0755) && errno != EEXIST) return false;
		*p = c;
		if (!c) return true;
	}
}

const char *whaley_log_path(void)
{
	static char path[800];
	char folder[700];
	const char *given = getenv("WHALEY_LOG"), *home = getenv("HOME");
	if (given && *given) return strcmp(given, "none") ? given : NULL;
	if (!home) return NULL;
#ifdef __APPLE__
	snprintf(folder, sizeof folder, "%s/Library/Application Support/whaley", home);
#else
	const char *state = getenv("XDG_STATE_HOME");
	if (state && *state == '/') snprintf(folder, sizeof folder, "%s/whaley", state);
	else snprintf(folder, sizeof folder, "%s/.local/state/whaley", home);
#endif
	if (!make_folder(folder)) return NULL;
	snprintf(path, sizeof path, "%s/events.sqlite", folder);
	return path;
}

/* ---- small questions ---- */

/* i is an int, d a double, and s a string */
static bool run(sqlite3 *db, const char *sql, const char *types, ...)
{
	sqlite3_stmt *st = NULL;
	va_list values;
	bool good = sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK;
	va_start(values, types);
	for (int i = 0; good && types[i]; i++) {
		if (types[i] == 'i') sqlite3_bind_int(st, i + 1, va_arg(values, int));
		else if (types[i] == 'd') sqlite3_bind_double(st, i + 1, va_arg(values, double));
		else sqlite3_bind_text(st, i + 1, va_arg(values, const char *), -1, SQLITE_TRANSIENT);
	}
	va_end(values);
	good = good && sqlite3_step(st) == SQLITE_DONE;
	sqlite3_finalize(st);
	return good;
}

static double number(sqlite3 *db, const char *sql)
{
	sqlite3_stmt *st = NULL;
	double n = 0;
	if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW) n = sqlite3_column_double(st, 0);
	sqlite3_finalize(st);
	return n;
}

/* All of it, or nothing */
static bool at_once(sqlite3 *db, bool (*what)(sqlite3 *db))
{
	bool good = sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) == SQLITE_OK;
	if (good && what(db) && sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) == SQLITE_OK) return true;
	fprintf(stderr, "The event log is without a part of Whaley: %s\n", sqlite3_errmsg(db));
	if (good) sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
	return false;
}

/* ---- the world ---- */

/* What hangs in the levels, and what hung there in 2010. In centimetres, as the museums say: of a print it is the plate. Of Rossetti's
 * drawing the last that is known is that a friend's family had it. */
static const struct {
	const char *title, *artist;
	int year;                              /* in which it was finished; 0 would be for what isn't known, as with the size */
	const char *medium;
	double high, wide;
	const char *museum, *city;
	const char *poet;                      /* who has written the poem of that name, if it is after one */
} paintings[] = {
	{ "Aspects of Negro Life: The Negro in an African Setting", "Aaron Douglas", 1934, "oil on canvas", 182.9, 199.4,
	  "Schomburg Center for Research in Black Culture", "New York", NULL },
	{ "The Creation", "Aaron Douglas", 1935, "oil on Masonite", 121.9, 91.4, "Howard University Gallery of Art", "Washington", "James Weldon Johnson" },
	{ "In the Omnibus", "Mary Cassatt", 1891, "drypoint and aquatint on paper", 36.5, 26.7, "National Gallery of Art", "Washington", NULL },
	{ "Las Meninas", "Diego Vel\xc3\xa1zquez", 1656, "oil on canvas", 320.5, 281.5, "Museo del Prado", "Madrid", NULL },
	{ "The Scapegoat", "William Holman Hunt", 1855, "oil on canvas", 33.7, 45.9, "Manchester Art Gallery", "Manchester", NULL },
	{ "The Lacemaker", "Johannes Vermeer", 1670, "oil on canvas", 24, 21, "Louvre", "Paris", NULL },
	{ "Dazzle-ships in Drydock at Liverpool", "Edward Wadsworth", 1919, "oil on canvas", 304.8, 243.8, "National Gallery of Canada", "Ottawa", NULL },
	{ "The Life Line", "Winslow Homer", 1884, "oil on canvas", 72.7, 113.7, "Philadelphia Museum of Art", "Philadelphia", NULL },
	{ "The Gallery of HMS Calcutta", "James Tissot", 1876, "oil on canvas", 68.6, 91.8, "Tate", "London", NULL },
	{ "La Belle Dame sans Merci", "Dante Gabriel Rossetti", 1848, "pen and sepia on paper", 27.9, 14.6, NULL, NULL, "John Keats" },
	{ "Girl with a Pearl Earring", "Johannes Vermeer", 1665, "oil on canvas", 44.5, 39, "Mauritshuis", "The Hague", NULL }
};
enum { PAINTINGS = sizeof paintings / sizeof *paintings };

/* Which of them is in which level: in 2010, and today */
static const int hangs[2][6] = { { 6, 7, 8, 3, 9, 10 }, { 0, 1, 2, 3, 4, 5 } };

/* The first remark in a table is what Ada says of it. If there are such tables from an earlier version, they go: nobody writes to them,
 * so nothing gets lost. */
static const char world[] =
	"DROP VIEW IF EXISTS guided; DROP TABLE IF EXISTS attempt; DROP TABLE IF EXISTS player; DROP TABLE IF EXISTS step;\n"
	"DROP TABLE IF EXISTS tile; DROP TABLE IF EXISTS thing; DROP TABLE IF EXISTS hangs; DROP TABLE IF EXISTS painting;\n"
	"CREATE TABLE painting ( -- The paintings of the levels.\n"
	"    title  TEXT NOT NULL PRIMARY KEY,\n"
	"    artist TEXT,\n"
	"    year   INTEGER, -- in which it was finished\n"
	"    medium TEXT,    -- the technique, and the support\n"
	"    high   REAL,    -- in centimetres\n"
	"    wide   REAL,\n"
	"    museum TEXT,    -- where it is. NULL if it isn't known.\n"
	"    city   TEXT,\n"
	"    poet   TEXT     -- the author of the poem with this title, if there is one\n"
	");\n"
	"CREATE TABLE hangs ( -- Which painting is in which level.\n"
	"    game   TEXT NOT NULL, -- whaley10 for 2010, or whaley26 for today\n"
	"    level  INTEGER NOT NULL,\n"
	"    title  TEXT NOT NULL REFERENCES painting (title),\n"
	"    PRIMARY KEY (game, level)\n"
	") WITHOUT ROWID;\n"
	"CREATE TABLE thing ( -- The objects in a level at the beginning.\n"
	"    level  INTEGER NOT NULL,\n"
	"    kind   TEXT NOT NULL CHECK (kind IN ('whale', 'bubble', 'coin', 'flame')),\n"
	"    id     INTEGER NOT NULL,\n"
	"    across INTEGER NOT NULL, -- in tiles from the left. A tile is 32 points wide and high.\n"
	"    up     INTEGER NOT NULL, -- in tiles from the bottom\n"
	"    PRIMARY KEY (level, kind, id)\n"
	") WITHOUT ROWID;\n"
	"CREATE TABLE tile ( -- The tiles of the levels.\n"
	"    level  INTEGER NOT NULL,\n"
	"    across INTEGER NOT NULL,\n"
	"    up     INTEGER NOT NULL,\n"
	"    kind   TEXT NOT NULL CHECK (kind IN ('wall', 'ground')), -- ground lets a whale through from below, and holds it from above\n"
	"    PRIMARY KEY (level, across, up)\n"
	") WITHOUT ROWID;\n"
	"CREATE TABLE step ( -- The steps to the first coins of level 1.\n"
	"    id    INTEGER PRIMARY KEY, -- in order\n"
	"    coin  INTEGER NOT NULL,    -- the coin that this step is for. The first coin needs none.\n"
	"    cue   TEXT NOT NULL,       -- what the tap waits for\n"
	"    side  TEXT NOT NULL CHECK (side IN ('left', 'right')),\n"
	"    waits INTEGER NOT NULL,    -- for how many ticks after the last step\n"
	"    late  INTEGER NOT NULL     -- how many ticks later the tap is still in time\n"
	");\n"
	"CREATE TABLE player ( -- Fifty players. They are made up.\n"
	"    name  TEXT NOT NULL PRIMARY KEY,\n"
	"    plays TEXT NOT NULL        -- their instrument: drums, piano, harp or nothing\n"
	");\n"
	"CREATE TABLE attempt ( -- The results of following the steps.\n"
	"    id     INTEGER PRIMARY KEY,\n"
	"    player TEXT NOT NULL REFERENCES player (name),\n"
	"    try    INTEGER NOT NULL,   -- from 1 to 5\n"
	"    coins  INTEGER NOT NULL,   -- of four\n"
	"    burnt  INTEGER NOT NULL,   -- 1 if a flame has ended the attempt\n"
	"    ticks  INTEGER NOT NULL\n"
	");\n"
	"CREATE VIEW guided AS -- The events of the guided game.\n"
	"SELECT * FROM analytics WHERE session = (SELECT session FROM analytics WHERE json_extract(properties, '$.recording') = 'four-coins');\n";

/* What it takes to play a game again: how it began, and what it was given. Both are from the game itself, and stay. */
static const char record[] =
	"CREATE TABLE IF NOT EXISTS start ( -- How each game began.\n"
	"    session INTEGER PRIMARY KEY REFERENCES session (id) ON DELETE CASCADE,\n"
	"    screen  INTEGER NOT NULL, -- its height in points. The width is 320.\n"
	"    level   INTEGER NOT NULL, -- 1 to 6, or 0 for the menu\n"
	"    mode    INTEGER NOT NULL, -- 0: two jumps off a bubble, 1: three, 2: as 0\n"
	"    titles  INTEGER NOT NULL, -- 2010 or 2026: the year of the levels' names\n"
	"    save    TEXT              -- the saved game that it went on from. NULL if there was none.\n"
	");\n"
	"CREATE TABLE IF NOT EXISTS input ( -- What each game was given. With this and its start it can be played again.\n"
	"    session INTEGER NOT NULL REFERENCES session (id) ON DELETE CASCADE,\n"
	"    id      INTEGER NOT NULL, -- in order\n"
	"    tick    INTEGER NOT NULL, -- after this tick, and before the next\n"
	"    kind    TEXT NOT NULL,    -- of the finger: began, moved, ended or cancelled. Others are from the system, or sizes such as bubble.size.\n"
	"    x       REAL,             -- where the finger is, in points from the left, or what a size is from then on\n"
	"    y       REAL,             -- and from the top\n"
	"    PRIMARY KEY (session, id)\n"
	") WITHOUT ROWID;\n"
	"CREATE TABLE IF NOT EXISTS divergence ( -- The sessions that go on from a moment of another one.\n"
	"    session INTEGER PRIMARY KEY REFERENCES session (id) ON DELETE CASCADE,\n"
	"    parent  INTEGER NOT NULL REFERENCES session (id) ON DELETE CASCADE, -- the other one. It stays as it was.\n"
	"    tick    INTEGER NOT NULL, -- after this tick of it\n"
	"    began   INTEGER NOT NULL  -- the ticks of the whole game until then. The parent can itself go on from another.\n"
	");\n";
#define RECORD_TABLES "('start', 'input', 'divergence')"

static int tiles(double points) { return (int)floor(points / TILE); }

static bool add_thing(sqlite3 *db, int level, const char *kind, int id, double x, double y)
{
	return run(db, "INSERT INTO thing VALUES (?, ?, ?, ?, ?)", "isiii", level, kind, id, tiles(x), tiles(y));
}

/* The row of a painting, for a statement that with_painting() runs */
#define PAINTING "?, ?, nullif(?, 0), ?, nullif(?, 0), nullif(?, 0), ?, ?, ?"

static bool with_painting(sqlite3 *db, const char *sql, int i)
{
	return run(db, sql, "ssisddsss", paintings[i].title, paintings[i].artist, paintings[i].year, paintings[i].medium, paintings[i].high,
	           paintings[i].wide, paintings[i].museum, paintings[i].city, paintings[i].poet);
}

/* A log can be from before there was all of this, or have other remarks in its tables, or less about a painting. The last table that is
 * made says which remarks they are. Of a row that is there EXCEPT leaves nothing, and that is when run() is content with a question. */
static bool has_world(sqlite3 *db)
{
	bool there = number(db, "SELECT count(*) FROM main.sqlite_master WHERE name = 'guided' AND instr(sql, 'The events of the guided game.')") > 0;
	for (int i = 0; there && i < PAINTINGS; i++) there = with_painting(db, "SELECT " PAINTING " EXCEPT SELECT * FROM painting", i);
	return there;
}

/* On the 4-inch iPhone, which the recorded games are from. Only levels 2 and 5 are another way on a smaller screen. */
static bool add_world(sqlite3 *db)
{
	bool good = sqlite3_exec(db, world, NULL, NULL, NULL) == SQLITE_OK && sqlite3_exec(db, steps_sql, NULL, NULL, NULL) == SQLITE_OK
	            && sqlite3_exec(db, players_sql, NULL, NULL, NULL) == SQLITE_OK;
	for (int i = 0; good && i < PAINTINGS; i++) good = with_painting(db, "INSERT INTO painting VALUES (" PAINTING ")", i);
	for (int look = 0; look < 2; look++)
		for (int i = 0; good && i < 6; i++)
			good = run(db, "INSERT INTO hangs VALUES (?, ?, ?)", "sis", look ? "whaley26" : "whaley10", i + 1, paintings[hangs[look][i]].title);
	for (int level = 1; good && level <= 6; level++) {
		const whaley_config cfg = { 320, 568, level, WHALEY_MODE_NORMAL, NULL, 0, NULL };
		whaley *g = whaley_create(&cfg);
		whaley_level_view v;
		whaley_tilemap map;
		good = whaley_level_views(g, &v, 1) == 1;
		if (good) {
			whaley_level_tilemap(v.level, &map);
			for (int i = 0; good && i < map.map_w * map.map_h; i++)
				if (map.meta[i] == map.wall || map.meta[i] == map.ground)
					good = run(db, "INSERT INTO tile VALUES (?, ?, ?, ?)", "iiis", level, i % map.map_w, map.map_h - 1 - i / map.map_w,
					           map.meta[i] == map.wall ? "wall" : "ground");
			good = good && add_thing(db, level, "whale", 0, v.x, v.y);
			for (int i = 0; good && i < v.nbubbles; i++) good = add_thing(db, level, "bubble", v.bubbles[i].id, v.bubbles[i].x, v.bubbles[i].y);
			for (int i = 0; good && i < v.ncoins; i++) good = add_thing(db, level, "coin", v.coins[i].id, v.coins[i].x, v.coins[i].y);
			for (int i = 0; good && i < v.nflames; i++) good = add_thing(db, level, "flame", i, v.flames[i].x, v.flames[i].y);
		}
		whaley_destroy(g);
	}
	return good;
}

/* A document is what both looks have, with what one of them has of its own. */
static bool describe(eventlog *log, const char *look, const char *own)
{
	sqlite3_stmt *st = NULL;
	bool good = sqlite3_prepare_v2(eventlog_sqlite(log), "SELECT json_patch(?, ?)", -1, &st, NULL) == SQLITE_OK;
	if (good) {
		sqlite3_bind_text(st, 1, whaley_json, -1, SQLITE_STATIC);
		sqlite3_bind_text(st, 2, own, -1, SQLITE_STATIC);
		good = sqlite3_step(st) == SQLITE_ROW && eventlog_describe(log, look, (const char *)sqlite3_column_text(st, 0));
	}
	sqlite3_finalize(st);
	return good;
}

/* ---- what happens ---- */

typedef struct {
	eventlog *log;
	long began;                            /* the ticks that the game has had before this session */
	int inputs;                            /* so many it has had in it */
	const char *const *titles;             /* what this game calls its levels */
	bool won;                              /* the whale is at the goal, */
	whaley_level_view at_goal;             /* and this is the level then */
} watcher;
static watcher played, diverged;               /* the game that is played, and one that somebody plays on while they look at the log */
static void (*before)(session *s, const session_note *n);              /* who has asked for the first before */

/* Today's names of the levels, and those of 2010. The game has them in capitals. */
static const char *const titles[2][6] = {
	{ "An African Setting", "The Creation", "In the Omnibus", "Las Meninas", "The Scapegoat", "Pearl Earring" },
	{ "Drydock at Liverpool", "Life Line", "HMS Calcutta", "Las Meninas", "La Belle Dame", "Pearl Earring" }
};

static void add(const watcher *w, whaley *g, const whaley_happening *h)
{
	eventlog *log = w->log;
	static const char *const ends[] = { "left end", "middle", "right end" }, *const ways[] = { "to the left", "straight up", "to the right" };
	const char *name = whaley_happening_name(h->kind);
	const int level = h->level % 6 + 1, across = tiles(h->x), up = tiles(h->y);
	whaley_level_view v;
	switch (h->kind) {
	case WHALEY_MENU_SHOWN:
	case WHALEY_PAUSED:
	case WHALEY_RESUMED:
		eventlog_add(log, name, "");
		break;
	case WHALEY_LEVEL_STARTED:
		eventlog_add(log, name, "level:i title:s coins:i", level, w->titles[level - 1], h->amount);
		break;
	case WHALEY_BUBBLE_CREATED:
		eventlog_add(log, name, "level:i side:s below:i", level, ends[h->side + 1], h->amount);
		break;
	case WHALEY_BUBBLE_EXPANDED:
	case WHALEY_BUBBLE_RELEASED:
	case WHALEY_BUBBLE_BURST:
		eventlog_add(log, name, "level:i", level);
		break;
	case WHALEY_BUBBLE_BOUNCE:
		eventlog_add(log, name, "level:i way:s jumpsLeft:i across:i up:i", level, ways[h->side + 1], h->amount, across, up);
		break;
	case WHALEY_BUBBLE_COLLISION:
		eventlog_add(log, name, "level:i way:s", level, ways[h->side + 1]);
		break;
	case WHALEY_LANDED:
	case WHALEY_FELL:
		eventlog_add(log, name, "level:i across:i up:i", level, across, up);
		break;
	case WHALEY_COIN_COLLECTED:
		eventlog_add(log, name, "level:i coinsLeft:i across:i up:i", level, h->amount, across, up);
		break;
	case WHALEY_DIED:
		eventlog_add(log, name, "level:i flame:i across:i up:i", level, h->id, across, up);
		break;
	case WHALEY_LEVEL_COMPLETED:
		if (whaley_level_views(g, &v, 1)) eventlog_add(log, name, "level:i seconds:d", level, round(v.game_time * 10) / 10);
		break;
	default:
		break;
	}
}

/* The points are counted when the score comes up, half a second after the goal. The level begins to count anew then, so what they
 * are made of is what it had just before. */
static void watch_score(watcher *w, whaley *g)
{
	const whaley_level_view *was = &w->at_goal;
	whaley_level_view v;
	const bool won = whaley_level_views(g, &v, 1) && v.won;
	if (w->won && won && v.game_time < was->game_time)
		eventlog_add(w->log, "pointsScored", "level:i coins:i bubbles:i seconds:i points:i", was->level % 6 + 1,
		             (int)was->taken, (int)was->used, (int)was->game_time, (int)was->score);
	w->won = won && v.game_time > 0;
	w->at_goal = v;
}

static void write_down(watcher *w, session *s, const session_note *n)
{
	const long tick = n->refresh - w->began;
	if (n->what == NOTED_INPUT) {
		const bool somewhere = !strcmp(n->kind, "began") || !strcmp(n->kind, "moved"), size = whaley_world_find(n->kind) >= 0;
		eventlog_tick(w->log, tick);
		eventlog_row(w->log, "INSERT INTO main.input (session, tick, id, kind, x, y) VALUES (?, ?, ?, ?, ?, ?)", "isdd", ++w->inputs, n->kind,
		             somewhere || size ? n->x : NAN, somewhere ? n->y : NAN);
	}
	if (n->what != NOTED_REFRESH && n->what != NOTED_HAPPENING) return;
	eventlog_tick(w->log, tick);
	if (n->what == NOTED_HAPPENING) add(w, s->game, n->happening);
	else watch_score(w, s->game);
}

static void noted(session *s, const session_note *n)
{
	if (before) before(s, n);
	write_down(&played, s, n);
}

static void noted_on(session *s, const session_note *n) { write_down(&diverged, s, n); }

/* The session has just begun, and this is its first row. From then on the log says twice a second how far it has got. */
static void add_start(eventlog *log, session *s, const whaley_config *cfg)
{
	char *save = cfg->save_size ? malloc(cfg->save_size + 1) : NULL;
	if (save) {
		memcpy(save, cfg->save_data, cfg->save_size);
		save[cfg->save_size] = 0;
	}
	eventlog_row(log, "INSERT INTO main.start (session, screen, level, mode, titles, save) VALUES (?1, ?3, ?4, ?5, ?6, ?7)", "iiiis",
	             whaley_screen_height(s->game), cfg->start_level >= 1 && cfg->start_level <= 6 ? cfg->start_level : 0, cfg->start_mode, cfg->titles ? 2026 : 2010, save);
	free(save);
}

bool whaley_log_watch(eventlog *log, session *s, const whaley_config *cfg)
{
	if (!eventlog_begin(log, s->look ? "whaley26" : "whaley10")) return false;
	add_start(log, s, cfg);
	played = (watcher){ .log = log, .titles = titles[!cfg->titles] };
	before = s->noted;
	s->noted = noted;
	return true;
}

void whaley_log_world(eventlog *log, session *s)
{
	static const char sql[] = "SELECT thing.key || '.' || size.key, size.value FROM main.ui, json_each(document, '$.\"x-world\"') AS thing, json_each(thing.value) AS size "
	                          "WHERE ui.id = ?1 AND thing.type = 'object' AND size.type = 'integer'";
	sqlite3_stmt *st = NULL;
	if (!log || sqlite3_prepare_v2(eventlog_sqlite(log), sql, -1, &st, NULL) != SQLITE_OK) return;
	sqlite3_bind_text(st, 1, s->look ? "whaley26" : "whaley10", -1, SQLITE_STATIC);
	while (sqlite3_step(st) == SQLITE_ROW)
		session_set_world(s, whaley_world_find((const char *)sqlite3_column_text(st, 0)), sqlite3_column_int(st, 1));
	sqlite3_finalize(st);
}

static void look_at_goal(void *w, whaley *g, whaley_look *look)
{
	(void)look;
	watch_score(w, g);
}

int64_t whaley_log_diverge(eventlog *log, again *a, int64_t from, long tick, int64_t first)
{
	sqlite3 *db = eventlog_sqlite(log);
	sqlite3_stmt *st = NULL;
	int64_t mine = 0;
	diverged = (watcher){ .log = log, .began = again_at(a) };
	if (db && sqlite3_prepare_v2(db, "SELECT game, titles = 2010 FROM main.session JOIN main.start ON session = id WHERE id = ?1", -1, &st, NULL) == SQLITE_OK) {
		sqlite3_bind_int64(st, 1, first);
		if (sqlite3_step(st) == SQLITE_ROW) {
			char game[64];
			snprintf(game, sizeof game, "%s", (const char *)sqlite3_column_text(st, 0));
			diverged.titles = titles[sqlite3_column_int(st, 1)];
			sqlite3_reset(st);
			if (eventlog_begin(log, game)) mine = sqlite3_last_insert_rowid(db);
		}
	}
	sqlite3_finalize(st);
	if (!mine) return 0;
	st = NULL;
	if (sqlite3_prepare_v2(db, "INSERT INTO main.divergence (session, parent, tick, began) VALUES (?1, ?2, ?3, ?4)", -1, &st, NULL) == SQLITE_OK) {
		sqlite3_bind_int64(st, 1, mine);
		sqlite3_bind_int64(st, 2, from);
		sqlite3_bind_int64(st, 3, tick);
		sqlite3_bind_int64(st, 4, diverged.began);
	}
	if (!st || sqlite3_step(st) != SQLITE_DONE) {
		fprintf(stderr, "Nobody can play on from there: %s\n", sqlite3_errmsg(db));
		eventlog_end(log);
		mine = 0;
	}
	sqlite3_finalize(st);
	if (!mine) return 0;
	eventlog_add(log, "streamDiverged", "from:l seconds:d", from, round((double)tick / 6) / 10);
	again_look(a, look_at_goal, &diverged);
	again_leave(a);
	again_tell(a, noted_on);
	return mine;
}

void whaley_log_go_on(again *a) { again_tell(a, noted_on); }

/* ---- the games that the original was recorded with ---- */

/* They are played one after the other into a log of their own, in which time begins with the first of them. */
static struct { eventlog *log; long before; const session *now; bool last; } recorded;

static double recorded_time(void *context)
{
	(void)context;
	return (double)(recorded.before + (recorded.now ? recorded.now->refreshes : 0)) / 60;
}

static void play_recorded(void)
{
	/* A line "game NAME", and the script of it */
	for (const char *at = strstr(recorded_games, "\ngame "); at;) {
		const char *script = strchr(at + 1, '\n'), *next = strstr(script, "\ngame ");
		const size_t n = next ? (size_t)(next - script) : strlen(script);
		char name[64], *copy = malloc(n);
		whaley_config cfg;
		session s;
		if (!copy) abort();
		memcpy(copy, script, n);
		snprintf(name, sizeof name, "%.*s", (int)(script - at - 6), at + 6);
		memset(&cfg, 0, sizeof cfg);
		memset(&s, 0, sizeof s);
		cfg.start_mode = WHALEY_MODE_EXTRA_BOUNCE;                     /* as on a fresh install */
		if (session_read_script(&s, fmemopen(copy, n, "r"), &cfg)) {
			session_start(&s, &cfg, false, false);
			recorded.now = &s;
			whaley_log_watch(recorded.log, &s, &cfg);
			eventlog_add(recorded.log, "recordingPlayed", "recording:s", name);
			session_tell(&s);
			session_play_script(&s, name);
			eventlog_end(recorded.log);
			recorded.before += s.refreshes;
			recorded.now = NULL;
		}
		session_end(&s);
		free(copy);
		at = next;
	}
}

static bool copy_rows(sqlite3 *from, const char *select, sqlite3 *to, const char *insert, double begin, double pace, int sessions)
{
	sqlite3_stmt *row = NULL, *add_one = NULL;
	int status = SQLITE_ERROR;
	if (sqlite3_prepare_v2(from, select, -1, &row, NULL) == SQLITE_OK && sqlite3_prepare_v2(to, insert, -1, &add_one, NULL) == SQLITE_OK) {
		sqlite3_bind_int(row, 4, recorded.last);
		sqlite3_bind_double(row, 1, begin);
		sqlite3_bind_double(row, 2, pace);
		sqlite3_bind_int(row, 3, sessions);
		while ((status = sqlite3_step(row)) == SQLITE_ROW) {
			for (int i = 0; i < sqlite3_column_count(row); i++) sqlite3_bind_value(add_one, i + 1, sqlite3_column_value(row, i));
			if (sqlite3_step(add_one) != SQLITE_DONE) break;
			sqlite3_reset(add_one);
		}
	}
	sqlite3_finalize(row);
	sqlite3_finalize(add_one);
	return status == SQLITE_DONE;
}

/* The session of a recording, and whether the last of them is there, or all that it takes to play them again */
#define RECORDED "FROM main.analytics WHERE event = 'recordingPlayed' AND json_extract(properties, '$.recording')"
#define LAST_IS_THERE "SELECT count(*) " RECORDED " = 'four-coins'"
#define NOT_AGAIN "SELECT count(*) " RECORDED " IS NOT NULL AND session NOT IN (SELECT session FROM main.start)"

/* It is as if they had just been played, and the last of them had ended now. If there is something in the log already from
 * meanwhile, they come after that, and in less time. A log from before there was the last of them gets only that one. */
static bool add_recorded(sqlite3 *db)
{
	sqlite3 *from = eventlog_sqlite(recorded.log);
	const double all = (double)recorded.before / 60, now = (double)time(NULL), last = number(db, "SELECT max(occurred_at) FROM main.analytics");
	const double begin = fmax(now - all, last), pace = all > 0 ? fmin(1, fmax(0, now - begin) / all) : 1;
	const int sessions = (int)number(db, "SELECT max(id) FROM main.session");
	if (number(db, LAST_IS_THERE)) return true;                                                        /* somebody else was quicker */
	recorded.last = number(db, "SELECT count(*) " RECORDED " IS NOT NULL") > 0;
	return copy_rows(from, "SELECT id + ?3, game, ?1 + ?2 * started_at, ?1 + ?2 * ended_at, ticks FROM session WHERE NOT ?4 OR id = (SELECT max(id) FROM session)", db,
	                 "INSERT INTO main.session (id, game, started_at, ended_at, ticks) VALUES (?, ?, ?, ?, ?)", begin, pace, sessions)
	    && copy_rows(from, "SELECT ?1 + ?2 * occurred_at, event, properties, game, session + ?3, tick FROM analytics "
	                       "WHERE NOT ?4 OR session = (SELECT max(id) FROM session) ORDER BY id", db,
	                 "INSERT INTO main.analytics (occurred_at, event, properties, game, session, tick) VALUES (?, ?, ?, ?, ?, ?)", begin, pace, sessions);
}

/* What it takes to play them again goes to their sessions, which have other numbers here. */
static bool add_again(sqlite3 *db)
{
	sqlite3 *from = eventlog_sqlite(recorded.log);
#define NAMED "SELECT json_extract(properties, '$.recording')"
	return sqlite3_exec(db, record, NULL, NULL, NULL) == SQLITE_OK
	    && copy_rows(from, NAMED ", screen, level, mode, titles, save FROM start JOIN analytics USING (session) WHERE event = 'recordingPlayed'", db,
	                 "INSERT OR IGNORE INTO main.start (session, screen, level, mode, titles, save) SELECT session, ?2, ?3, ?4, ?5, ?6 " RECORDED " = ?1", 0, 0, 0)
	    && copy_rows(from, NAMED ", input.id, input.tick, kind, x, y FROM input JOIN analytics USING (session) WHERE event = 'recordingPlayed'", db,
	                 "INSERT OR IGNORE INTO main.input (session, id, tick, kind, x, y) SELECT session, ?2, ?3, ?4, ?5, ?6 " RECORDED " = ?1", 0, 0, 0);
}

/* ---- all of it ---- */

eventlog *whaley_log_open(const char *path, char *error, size_t size)
{
	eventlog *log = eventlog_open(path, error, size);
	sqlite3 *db = eventlog_sqlite(log);
	if (!log) return NULL;
	describe(log, "whaley10", whaley10_json);
	describe(log, "whaley26", whaley26_json);
	/* A document that somebody had changed before there were sizes in it stays as it is, and gets these. */
	sqlite3_exec(db, "UPDATE main.ui SET document = json_set(document, '$.\"x-world\"', json_extract(shipped, '$.\"x-world\"')) "
	                 "WHERE json_type(document, '$.\"x-world\"') IS NULL AND json_type(shipped, '$.\"x-world\"') = 'object'", NULL, NULL, NULL);
	eventlog_describe(log, "star", star_json);
	eventlog_describe(log, "beos", beos_json);
	if (!has_world(db)) at_once(db, add_world);
	if (!number(db, "SELECT count(*) = 3 FROM main.sqlite_master WHERE name IN " RECORD_TABLES)) sqlite3_exec(db, record, NULL, NULL, NULL);
	if (!number(db, LAST_IS_THERE) || number(db, NOT_AGAIN)) {
		recorded.before = 0;
		recorded.log = eventlog_open(NULL, NULL, 0);
		describe(recorded.log, "whaley10", whaley10_json);
		sqlite3_exec(eventlog_sqlite(recorded.log), record, NULL, NULL, NULL);
		eventlog_clock(recorded.log, recorded_time, NULL);
		play_recorded();
		at_once(db, add_recorded);
		at_once(db, add_again);
		eventlog_close(recorded.log);
		recorded.log = NULL;
	}
	return log;
}

eventlog *whaley_log_play(const char *path, session *s, const whaley_config *cfg)
{
	char error[300] = "";
	eventlog *log;
	if (!path) path = whaley_log_path();
	if (!path || !strcmp(path, "none")) return NULL;
	log = whaley_log_open(path, error, sizeof error);
	if (!log) fprintf(stderr, "This game is not in the event log: %s\n", error);
	else if (!whaley_log_watch(log, s, cfg)) fprintf(stderr, "This game is not in the event log: %s\n", eventlog_error(log));
	return log;
}
