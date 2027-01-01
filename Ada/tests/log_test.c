/*
 * What Whaley puts into Ada's log, and what she does with it, without a window.
 *
 *     ada_log_test RECORDINGS          the folder with scenarios in it
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "ada.h"
#include "cullen.h"
#include "tell.h"
#include "whaley_log.h"
#include "whaley_replay.h"
#include "whaley_tables.h"

#include "adalove_schema.h"
#include "event_schema.h"
#include "notes_json.h"
#include "x_ui_schema.h"

static const teacher hers = {.game = "adalove", .notes = notes_json};
static int failed, checked;
#define CHECK(what) (checked++, (what) ? (void)0 : (void)(failed++, printf("%s:%d: not so: %s\n", __FILE__, __LINE__, #what)))
#define IS(log, sql, n) is(log, sql, n, __LINE__)

static void is(eventlog *log, const char *sql, int64_t n, int line)
{
	const int64_t got = ask_number(eventlog_sqlite(log), sql, -1);
	checked++;
	if (got == n) return;
	failed++;
	printf("%s:%d: %lld, and not %lld: %s\n", __FILE__, line, (long long)got, (long long)n, sql);
}

static eventlog *open_log(const char *path)
{
	char error[300] = "";
	eventlog *log = whaley_log_open(path, error, sizeof error);
	if (!log) {
		printf("there is no log: %s\n", error);
		exit(1);
	}
	CHECK(eventlog_describe(log, "event", event_schema));
	CHECK(eventlog_describe(log, "adalove", adalove_schema));
	CHECK(!eventlog_error(log)[0]);
	return log;
}

/* ---- the log ---- */

static void test_recorded(eventlog *log)
{
	const double now = (double)time(NULL);
	IS(log, "SELECT count(*) FROM misfit", 0);
	IS(log, "SELECT count(*) FROM session WHERE game = 'whaley10'", 25);
	IS(log, "SELECT count(*) FROM analytics WHERE event = 'recordingPlayed'", 25);
	/* All that can happen has happened, but for what only today's look has: nothing. A stream diverges when somebody plays on at a desk. */
	IS(log, "SELECT count(*) FROM kind WHERE game = 'whaley10' AND event NOT IN (SELECT event FROM analytics) AND event <> 'streamDiverged'", 0);
	IS(log, "SELECT count(*) FROM kind WHERE game = 'whaley26' AND event NOT IN (SELECT event FROM kind WHERE game = 'whaley10')", 0);
	/* They are one after the other, and have just ended. */
	IS(log, "SELECT count(*) FROM (SELECT occurred_at < lag(occurred_at) OVER (ORDER BY id) AS back FROM analytics) WHERE back", 0);
	IS(log, "SELECT count(*) FROM (SELECT abs(started_at - lag(ended_at) OVER (ORDER BY id)) > 0.001 AS apart FROM session) WHERE apart", 0);
	IS(log, "SELECT count(*) FROM session WHERE abs((ended_at - started_at) * 60 - ticks) > 0.1", 0);
	CHECK(fabs((double)ask_number(eventlog_sqlite(log), "SELECT max(ended_at) FROM session", 0) - now) < 5);
	/* What is told has nothing left that isn't filled in. */
	IS(log, "SELECT count(*) FROM story WHERE instr(line, '{') OR line = ''", 0);
	IS(log, "SELECT count(*) FROM story", ask_number(eventlog_sqlite(log), "SELECT count(*) FROM analytics", 0));
	/* A whale is where the level is, and a flame that burnt it is near. */
	IS(log, "SELECT count(*) FROM analytics JOIN (SELECT level, max(across) AS wide, max(up) AS high FROM tile GROUP BY level) AS it "
	        "ON it.level = json_extract(properties, '$.level') "
	        "WHERE json_extract(properties, '$.across') NOT BETWEEN 0 AND wide OR json_extract(properties, '$.up') NOT BETWEEN 0 AND high", 0);
	IS(log, "SELECT count(*) FROM analytics JOIN thing ON thing.kind = 'flame' AND thing.level = json_extract(properties, '$.level') "
	        "AND thing.id = json_extract(properties, '$.flame') "
	        "WHERE event = 'died' AND abs(thing.across - json_extract(properties, '$.across')) <= 1 AND abs(thing.up - json_extract(properties, '$.up')) <= 1",
	        ask_number(eventlog_sqlite(log), "SELECT count(*) FROM analytics WHERE event = 'died'", 0));
}

#define GUIDED "(SELECT session FROM analytics WHERE event = 'recordingPlayed' AND json_extract(properties, '$.recording') = 'four-coins')"

static void test_world(eventlog *log)
{
	IS(log, "SELECT count(*) FROM painting", 11);
	IS(log, "SELECT count(*) FROM thing WHERE kind = 'whale'", 6);
	/* Every level has a painting in both games, and every painting hangs somewhere. Of one it isn't known where it is really. */
	IS(log, "SELECT count(*) FROM hangs JOIN painting USING (title)", 12);
	IS(log, "SELECT count(DISTINCT title) FROM hangs", 11);
	IS(log, "SELECT count(*) FROM painting WHERE artist IS NULL OR year IS NULL OR medium IS NULL OR high IS NULL OR wide IS NULL", 0);
	IS(log, "SELECT count(*) FROM painting WHERE museum IS NULL AND city IS NULL", 1);
	IS(log, "SELECT count(city) FROM painting", 10);
	/* Idris has the whale tap when its plan says so, to the tick, and it gets what it has been promised. */
	IS(log, "SELECT count(*) FROM (SELECT row_number() OVER (ORDER BY id) AS id, tick FROM analytics WHERE event = 'bubbleCreated' AND session = " GUIDED ") "
	        "JOIN (SELECT id, sum(waits + 6) OVER (ORDER BY id) - 6 AS planned FROM step) USING (id) WHERE tick = planned + 1", 9);
	IS(log, "SELECT count(*) FROM analytics WHERE event = 'coinCollected' AND session = " GUIDED, 4);
	IS(log, "SELECT max(coin) FROM step", 4);
	IS(log, "SELECT count(*) FROM player JOIN attempt ON player = name", 250);
	/* The game has names of its own for them, and as a rule these are part of what a painting is called. */
	IS(log, "SELECT count(*) FROM hangs WHERE NOT EXISTS (SELECT 1 FROM analytics WHERE event = 'levelStarted' AND analytics.game = hangs.game "
	        "AND json_extract(properties, '$.level') = level AND title LIKE '%' || json_extract(properties, '$.title') || '%') AND game = 'whaley10'", 0);
	/* The game says how many coins a level has when it begins, and the table has as many. */
	IS(log, "SELECT count(*) FROM analytics WHERE event = 'levelStarted' AND json_extract(properties, '$.coins') > "
	        "(SELECT count(*) FROM thing WHERE kind = 'coin' AND level = json_extract(properties, '$.level'))", 0);
	IS(log, "SELECT count(DISTINCT level) FROM thing WHERE kind = 'coin'", 6);
	/* A coin that is taken was there. */
	IS(log, "SELECT count(*) FROM analytics WHERE event = 'coinCollected' AND NOT EXISTS (SELECT 1 FROM thing WHERE kind = 'coin' "
	        "AND level = json_extract(properties, '$.level') AND across = json_extract(properties, '$.across') AND up = json_extract(properties, '$.up'))", 0);
	/* Nothing hangs in a wall. */
	IS(log, "SELECT count(*) FROM thing JOIN tile USING (level, across, up) WHERE tile.kind = 'wall' AND thing.kind IN ('coin', 'whale')", 0);
}

/* A game at one moment, as tables that are worked out: they say the same as the game has told the log. */
static void test_tables(eventlog *log)
{
	sqlite3 *db = eventlog_sqlite(log);
	store_table all[STORE];
	int n, listed = 0;
	CHECK(whaley_tables(db));
	/* When the first level begins, everything is where the table of its things has it. */
	IS(log, "SELECT count(*) FROM moment(2, 0) AS m JOIN thing USING (level, kind, id) WHERE floor(m.across) = thing.across AND floor(m.up) = thing.up", 141);
	IS(log, "SELECT count(*) FROM moment(2, 0)", 141);
	IS(log, "SELECT count(*) FROM thing WHERE level = 1", 141);
	/* The whale is where it was when something happened to it. */
	IS(log, "SELECT count(*) FROM analytics AS a JOIN moment(a.session, a.tick) AS m ON m.kind = 'whale' AND m.level = a.properties ->> 'level' "
	        "WHERE a.event IN ('bubbleBounce', 'landed', 'fell', 'died') AND floor(m.across) = a.properties ->> 'across' AND floor(m.up) = a.properties ->> 'up'",
	   ask_number(db, "SELECT count(*) FROM analytics WHERE event IN ('bubbleBounce', 'landed', 'fell', 'died')", 0));
	IS(log, "SELECT count(DISTINCT m.state) FROM analytics AS a JOIN moment(a.session, a.tick) AS m WHERE a.event = 'died' AND m.kind = 'whale' AND m.state = 'burnt'", 1);
	/* A coin that is taken was there a tick before, and then no more. */
	IS(log, "SELECT count(*) FROM analytics AS a WHERE event = 'coinCollected' AND NOT EXISTS (SELECT 1 FROM moment(a.session, a.tick - 1) WHERE kind = 'coin' "
	        "AND floor(across) = a.properties ->> 'across' AND floor(up) = a.properties ->> 'up')", 0);
	IS(log, "SELECT count(*) FROM analytics AS a JOIN moment(a.session, a.tick) AS m WHERE event = 'coinCollected' AND m.kind = 'coin' "
	        "AND floor(m.across) = a.properties ->> 'across' AND floor(m.up) = a.properties ->> 'up'", 0);
	/* Without a session it is the last game, and without a tick its last moment. */
	IS(log, "SELECT count(*) FROM moment WHERE session <> (SELECT max(session) FROM start)", 0);
	IS(log, "SELECT (SELECT max(tick) FROM moment) = ticks FROM session WHERE id = (SELECT max(session) FROM start)", 1);
	IS(log, "SELECT count(*) FROM moment WHERE tick = 100", ask_number(db, "SELECT count(*) FROM moment((SELECT max(session) FROM start), 100)", 0));
	/* There is no such moment. */
	IS(log, "SELECT count(*) FROM moment(2, (SELECT ticks + 1 FROM session WHERE id = 2))", 0);
	IS(log, "SELECT (SELECT count(*) FROM moment(2, -1)) + (SELECT count(*) FROM moment(0)) + (SELECT count(*) FROM moment(1000)) + (SELECT count(*) FROM moment('two')) "
	        "+ (SELECT count(*) FROM moment(2, NULL)) + (SELECT count(*) FROM letters(1000))", 0);
	/* In letters: a line is as wide as the screen at most, and the walls and the whale are among them. */
	IS(log, "SELECT count(*) FROM letters(2, 60)", 35);
	IS(log, "SELECT max(length(line)) FROM letters(2, 60)", 40);
	IS(log, "SELECT count(*) > 0 AND (SELECT count(*) FROM letters(2, 60) WHERE line LIKE '%(  %)%') > 0 FROM letters(2, 60) WHERE line LIKE '####%'", 1);
	/* The desk lists the first with the tables that a game has brought, and not the second, which is for a terminal. */
	n = store_load(db, all);
	for (int i = 0; i < n; i++) {
		listed += !strcmp(all[i].name, "moment") && !strcmp(all[i].columns, "level  kind  id  across  up  state  jumps") && strstr(all[i].says, "moment(session, tick)");
		CHECK(strcmp(all[i].name, "letters"));
	}
	CHECK(listed == 1);
}

/* A game that another program is playing just now: the tables go along, half a second behind at most, also before anybody has touched it. */
static void test_followed(void)
{
	static session s;
	const whaley_config cfg = { 320, 568, 1, WHALEY_MODE_EXTRA_BOUNCE, NULL, 0, whaley_current_titles };
	char path[] = "/tmp/whaley-log-XXXXXX";
	const int file = mkstemp(path);
	whaley_level_view v;
	eventlog *game, *log;
	int wrong = 0;
	if (file < 0) {
		CHECK(!"a file can be made");
		return;
	}
	close(file);
	unlink(path);
	game = open_log(path);
	log = open_log(path);
	CHECK(whaley_tables(eventlog_sqlite(log)));
	session_start(&s, &cfg, true, false);
	CHECK(whaley_log_watch(game, &s, &cfg));
	session_tell(&s);
	for (int i = 1; i <= 860; i++) {
		session_refresh(&s);
		if (i > 500 && i % 100 == 0 && whaley_level_views(s.game, &v, 1)) {
			session_touch(&s, 'b', v.x + v.layer_x + 10, 568 - (v.y + v.layer_y) + 22);
			session_touch(&s, 'e', 0, 0);
		}
		if (i % 20 == 0) {
			const int64_t tick = ask_number(eventlog_sqlite(log), "SELECT max(tick) FROM moment", -1);
			wrong += tick > i || tick <= i - 31;
		}
	}
	CHECK(!wrong);
	/* When it is over they have come to the same as the game, step by step. */
	eventlog_end(game);
	CHECK(whaley_level_views(s.game, &v, 1) && v.nbubbles == 6);
	CHECK(ask_number(eventlog_sqlite(log), "SELECT round(across * 32000) FROM moment WHERE kind = 'whale'", -1) == llround(v.x * 1000));
	CHECK(ask_number(eventlog_sqlite(log), "SELECT round(up * 32000) FROM moment WHERE kind = 'whale'", -1) == llround(v.y * 1000));
	IS(log, "SELECT count(*) FROM moment WHERE kind = 'bubble'", v.nbubbles);
	IS(log, "SELECT count(*) FROM moment WHERE kind = 'coin'", v.ncoins);
	eventlog_close(game);
	session_end(&s);
	eventlog_close(log);
	unlink(path);
}

/* The same statement from a terminal: all of its rows, each on a line, and nothing that changes the log */
static void test_tell(eventlog *log)
{
	static const struct { const char *sql, *says; int status; } all[] = {
		{ "SELECT 1 AS one, NULL AS none, 'a' || char(9) || 'b' || char(10) || 'c' AS text", "one\tnone\ttext\n1\t\ta b c\n", 0 },
		{ "SELECT value FROM json_each('[1, 2.5]') WHERE value > 9", "value\n", 0 },
		{ "DELETE FROM session", "", 1 },
		/* Another game for every row, each time from its beginning: that is stopped. */
		{ "SELECT max(m.up) FROM (SELECT session, tick FROM analytics WHERE tick > 1000 ORDER BY tick LIMIT 10000) AS a JOIN moment(a.session, a.tick) AS m", "max(m.up)\n", 1 },
	};
	sqlite3 *db = eventlog_sqlite(log);
	const int64_t sessions = ask_number(db, "SELECT count(*) FROM session", 0);
	int64_t lines = 0;
	FILE *f;
	fprintf(stderr, "The next lines are what a statement gets that would change the log, and one that takes too long.\n");
	for (size_t i = 0; i < sizeof all / sizeof *all; i++) {
		char got[200] = "";
		f = tmpfile();
		CHECK(tell(db, all[i].sql, 0, f) == all[i].status);
		rewind(f);
		got[fread(got, 1, sizeof got - 1, f)] = 0;
		CHECK(!strcmp(got, all[i].says));
		fclose(f);
	}
	CHECK(ask_number(db, "SELECT count(*) FROM session", 0) == sessions);
	f = tmpfile();
	CHECK(!tell(db, "SELECT id FROM analytics", 0, f));
	rewind(f);
	for (int c; (c = getc(f)) != EOF;) lines += c == '\n';
	fclose(f);
	CHECK(lines == ask_number(db, "SELECT count(*) + 1 FROM analytics", 0));
}

/* A log that is there already keeps what it has, and gets nothing twice. */
static void test_file(void)
{
	char path[] = "/tmp/whaley-log-XXXXXX", error[300];
	const int file = mkstemp(path);
	eventlog *log, *other;
	int64_t events;
	if (file < 0) {
		CHECK(!"a file can be made");
		return;
	}
	close(file);
	unlink(path);
	/* Another game is in it, which has just been played. */
	log = eventlog_open(path, error, sizeof error);
	CHECK(log && eventlog_describe(log, "other", "{\"title\":\"Other\",\"$defs\":{\"done\":{\"properties\":{}}},\"x-ui\":{\"kind\":\"game\"}}"));
	eventlog_begin(log, "other");
	eventlog_add(log, "done", "");
	eventlog_close(log);
	log = open_log(path);
	events = ask_number(eventlog_sqlite(log), "SELECT count(*) FROM analytics", 0);
	IS(log, "SELECT count(*) FROM session WHERE game = 'whaley10'", 25);
	IS(log, "SELECT count(*) FROM (SELECT occurred_at < lag(occurred_at) OVER (ORDER BY id) AS back FROM analytics) WHERE back", 0);
	IS(log, "SELECT game = 'other' FROM analytics WHERE id = 1", 1);
	/* Whoever has changed a document finds it changed. */
	CHECK(sqlite3_exec(eventlog_sqlite(log), "UPDATE ui SET document = json_set(document, '$.title', 'Mine') WHERE id = 'whaley26'", NULL, NULL, NULL) == SQLITE_OK);
	other = open_log(path);
	IS(other, "SELECT count(*) FROM analytics", events);
	IS(other, "SELECT count(*) FROM painting", 11);
	IS(other, "SELECT title = 'Mine' FROM game WHERE name = 'whaley26'", 1);
	/* If that was before there were sizes in it, it has them now, and the change is still there. */
	CHECK(sqlite3_exec(eventlog_sqlite(other), "UPDATE ui SET document = json_remove(document, '$.\"x-world\"') WHERE id = 'whaley26'", NULL, NULL, NULL) == SQLITE_OK);
	eventlog_close(other);
	other = open_log(path);
	IS(other, "SELECT json_extract(document, '$.\"x-world\".bubble.size') = 44 AND json_extract(document, '$.title') = 'Mine' FROM ui WHERE id = 'whaley26'", 1);
	/* A log from before the paintings had more than a title, an artist and a year, and from before Idris was a guide, gets what is new. */
	CHECK(sqlite3_exec(eventlog_sqlite(other), "DROP VIEW guided; DROP TABLE attempt; DROP TABLE player; DROP TABLE step; DROP TABLE hangs; DROP TABLE painting; "
	      "CREATE TABLE painting (level INTEGER PRIMARY KEY, title TEXT NOT NULL, artist TEXT NOT NULL, year INTEGER NOT NULL); "
	      "INSERT INTO painting VALUES (1, 'Old', 'Somebody', 1); DROP TABLE thing; "
	      "CREATE TABLE thing (level INTEGER NOT NULL REFERENCES painting (level)); INSERT INTO thing VALUES (1); "
	      "CREATE TEMP TABLE guided AS SELECT session FROM analytics WHERE event = 'recordingPlayed' AND json_extract(properties, '$.recording') = 'four-coins'; "
	      "DELETE FROM analytics WHERE session IN (SELECT session FROM guided); DELETE FROM session WHERE id IN (SELECT session FROM guided)", NULL, NULL, NULL) == SQLITE_OK);
	eventlog_close(other);
	other = open_log(path);
	IS(other, "SELECT count(*) FROM painting", 11);
	IS(other, "SELECT count(*) FROM thing WHERE kind = 'whale'", 6);
	IS(other, "SELECT count(*) FROM step", 9);
	IS(other, "SELECT count(*) FROM session WHERE game = 'whaley10'", 25);
	IS(other, "SELECT count(*) FROM analytics", events);
	IS(other, "SELECT count(*) FROM (SELECT occurred_at < lag(occurred_at) OVER (ORDER BY id) AS back FROM analytics) WHERE back", 0);
	/* And one from before somebody has remembered which painting it was gets that, and nothing else. */
	CHECK(sqlite3_exec(eventlog_sqlite(other), "UPDATE painting SET year = NULL, medium = NULL, high = NULL, wide = NULL WHERE artist LIKE '%Rossetti'",
	                   NULL, NULL, NULL) == SQLITE_OK);
	IS(other, "SELECT count(year) FROM painting", 10);
	eventlog_close(other);
	other = open_log(path);
	IS(other, "SELECT count(year) FROM painting", 11);
	IS(other, "SELECT count(*) FROM painting", 11);
	IS(other, "SELECT count(*) FROM analytics", events);
	eventlog_close(other);
	eventlog_close(log);
	unlink(path);
	CHECK(!whaley_log_open("/nowhere/at/all.sqlite", error, sizeof error) && error[0]);

	setenv("WHALEY_LOG", "none", 1);
	CHECK(!whaley_log_path());
	setenv("WHALEY_LOG", "/tmp/mine.sqlite", 1);
	CHECK(whaley_log_path() && !strcmp(whaley_log_path(), "/tmp/mine.sqlite"));
	unsetenv("WHALEY_LOG");
}

/* ---- a game that is played ---- */

static long high[7];

static void keep_high(void *context, const char *key, const char *value)
{
	int level, mode;
	(void)context;
	if (sscanf(key, "gs.l%d.s%d.hs", &level, &mode) == 2 && level <= 6 && strstr(key, ".hs") && atol(value) > high[level]) high[level] = atol(value);
}

static long notes_before;
static void count_notes(session *s, const session_note *n)
{
	(void)s;
	(void)n;
	notes_before++;
}

/* The points are those of the score screen, which the game keeps as its high score. */
static void test_points(eventlog *log, const char *recordings)
{
	static const char *const names[] = { "first-game", "level1-win-late-tap", "level2-playthrough", "level3-playthrough" };
	for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
		char path[600], sql[300];
		whaley_config cfg;
		session s;
		int scores = 0;
		memset(&cfg, 0, sizeof cfg);
		memset(&s, 0, sizeof s);
		memset(high, 0, sizeof high);
		cfg.start_mode = WHALEY_MODE_EXTRA_BOUNCE;
		snprintf(path, sizeof path, "%s/scenarios/%s.txt", recordings, names[i]);
		if (!session_open_script(&s, path, &cfg)) {
			CHECK(!"the scenario is there");
			continue;
		}
		session_start(&s, &cfg, i % 2, false);
		notes_before = 0;
		s.noted = count_notes;
		CHECK(whaley_log_watch(log, &s, &cfg));
		session_tell(&s);
		CHECK(session_play_script(&s, path) == 0);
		whaley_dump_state(s.game, keep_high, NULL);
		CHECK(notes_before > s.refreshes);                             /* who has asked before is still told */
		eventlog_end(log);
		for (int level = 1; level <= 6; level++) {
			snprintf(sql, sizeof sql, "SELECT coalesce(max(json_extract(properties, '$.points')), 0) FROM analytics WHERE event = 'pointsScored' "
			         "AND session = (SELECT max(id) FROM session) AND json_extract(properties, '$.level') = %d", level);
			is(log, sql, high[level], __LINE__);
			scores += high[level] > 0;
		}
		CHECK(scores > 0);
		is(log, i % 2 ? "SELECT game = 'whaley26' FROM session ORDER BY id DESC LIMIT 1" : "SELECT game = 'whaley10' FROM session ORDER BY id DESC LIMIT 1", 1, __LINE__);
		session_end(&s);
	}
	IS(log, "SELECT count(*) FROM misfit", 0);
	IS(log, "SELECT count(*) FROM (SELECT session, json_extract(properties, '$.seconds') AS scored FROM analytics WHERE event = 'pointsScored') AS a "
	        "JOIN (SELECT session, json_extract(properties, '$.seconds') AS reached FROM analytics WHERE event = 'levelCompleted') AS b USING (session) "
	        "WHERE scored NOT BETWEEN reached - 1.05 AND reached + 1", 0);
}

/* ---- the same games again ---- */

typedef struct { int level, coins, x, y; bool found, dead, won, rests; } moment;

static void see(void *to, whaley *g, whaley_look *look)
{
	moment *it = to;
	whaley_level_view v[4];
	const int n = whaley_level_views(g, v, 4);
	(void)look;
	for (int i = 0; i < n; i++)
		if (v[i].number == it->level) {
			it->found = true;
			it->coins = v[i].ncoins;
			it->x = (int)floor(v[i].x / 32);
			it->y = (int)floor(v[i].y / 32);
			it->dead = v[i].dead;
			it->won = v[i].won;
			it->rests = v[i].air_mode == WHALEY_GROUNDED;
		}
}

/* Every game in the log can be played again, and at the tick of an event there is to be seen what the event says. They are gone through from
 * the last to the first, as somebody does who goes back in the stream. */
static void test_again(eventlog *log)
{
	static const char sql[] =
		"SELECT session, tick, event, json_extract(properties, '$.level'), json_extract(properties, '$.coins'), "
		"min(json_extract(properties, '$.coinsLeft')) OVER (PARTITION BY session, tick), "              /* it can get two at once */
		"json_extract(properties, '$.across'), json_extract(properties, '$.up') FROM analytics WHERE game IN ('whaley10', 'whaley26') AND event IN "
		"('levelStarted', 'coinCollected', 'died', 'landed', 'levelCompleted') ORDER BY id DESC";
	whaley_replay *r = whaley_replay_open(eventlog_sqlite(log));
	sqlite3_stmt *st = NULL;
	int events = 0, wrong = 0, away = 0;
	CHECK(sqlite3_prepare_v2(eventlog_sqlite(log), sql, -1, &st, NULL) == SQLITE_OK);
	while (sqlite3_step(st) == SQLITE_ROW) {
		const char *event = (const char *)sqlite3_column_text(st, 2);
		const long tick = (long)sqlite3_column_int64(st, 1);
		moment it = {.level = sqlite3_column_int(st, 3)};
		bool good;
		events++;
		if (!whaley_replay_go(r, sqlite3_column_int64(st, 0), tick, 0) || whaley_replay_at(r) != tick) {
			away++;
			continue;
		}
		again_look(whaley_replay_game(r), see, &it);
		good = it.found && (!strcmp(event, "levelStarted") ? it.coins == sqlite3_column_int(st, 4) : !strcmp(event, "coinCollected") ? it.coins == sqlite3_column_int(st, 5)
		                    : !strcmp(event, "died") ? it.dead : !strcmp(event, "levelCompleted") ? it.won
		                    : it.rests && it.x == sqlite3_column_int(st, 6) && it.y == sqlite3_column_int(st, 7));
		if (!good && wrong++ < 5) printf("  not to be seen: event '%s' of session %lld at tick %ld\n", event, (long long)sqlite3_column_int64(st, 0), tick);
	}
	sqlite3_finalize(st);
	CHECK(events > 400 && !wrong && !away);
	/* What there is no start of can't be shown, and after the last tick there is nothing. */
	CHECK(!whaley_replay_has(r, 1000000) && !whaley_replay_go(r, 1000000, 0, 0));
	CHECK(whaley_replay_go(r, ask_number(eventlog_sqlite(log), "SELECT min(session) FROM start", 0), 1 << 30, 0));
	CHECK(whaley_replay_at(r) == ask_number(eventlog_sqlite(log), "SELECT ticks FROM session WHERE id = (SELECT min(session) FROM start)", 0));
	whaley_replay_close(r);
	IS(log, "SELECT count(*) FROM session WHERE game IN ('whaley10', 'whaley26') AND id NOT IN (SELECT session FROM start)", 0);
	/* What was given is in the order of time, and every finger that comes down goes away again. */
	IS(log, "SELECT count(*) FROM (SELECT tick < lag(tick) OVER (PARTITION BY session ORDER BY id) AS back FROM input) WHERE back", 0);
	IS(log, "SELECT count(*) FROM input WHERE (kind IN ('began', 'moved')) <> (x IS NOT NULL AND y IS NOT NULL)", 0);
}

/* ---- somebody plays on from a moment of one of them ---- */

enum { EACH = 10, MOMENTS = 90 };
typedef struct { uint64_t at[MOMENTS]; int n; } film;          /* what there was to be seen after every so many ticks */

static void add_picture(void *to, whaley *g, whaley_look *look)
{
	film *f = to;
	uint64_t h = 14695981039346656037ULL;
	int n;
	const whaley_draw *d = look ? whaley_look_draw_list(look, g, &n) : whaley_draw_list(g, &n);
	for (int i = 0; i < n; i++) {
		const unsigned char *parts[] = { (const unsigned char *)&d[i].texture, (const unsigned char *)&d[i].src_x, (const unsigned char *)&d[i].a };
		const size_t sizes[] = { sizeof d[i].texture, 4 * sizeof(float), 6 * sizeof(double) };
		for (int k = 0; k < 3; k++)
			for (size_t b = 0; b < sizes[k]; b++) h = (h ^ parts[k][b]) * 1099511628211ULL;
	}
	if (f->n < MOMENTS) f->at[f->n++] = h;
}

/* With taps here and there, and now and then a finger that moves */
static void play_on(whaley_replay *r, film *f, int moments)
{
	for (int i = 0; i < moments * EACH; i++) {
		if (whaley_replay_at(r) % EACH == 0) again_look(whaley_replay_game(r), add_picture, f);
		if (i % 37 == 4) whaley_replay_touch(r, 'b', rand() % 320, 100 + rand() % 400);
		if (i % 37 == 9 && i % 2) whaley_replay_touch(r, 'm', rand() % 320, 100 + rand() % 400);
		if (i % 37 == 14) whaley_replay_touch(r, 'e', 0, 0);
		whaley_replay_on(r, 1);
	}
}

/* The log has it as it was: somebody else who has only that sees the same. */
static void is_there(eventlog *log, int64_t session, const film *f, int line)
{
	whaley_replay *r = whaley_replay_open(eventlog_sqlite(log));
	film again = { .n = 0 };
	int wrong = 0;
	for (int i = f->n - 1; i >= 0; i -= 7) {
		again.n = 0;
		if (!whaley_replay_go(r, session, i * EACH, 0) || whaley_replay_at(r) != i * EACH) wrong++;
		else again_look(whaley_replay_game(r), add_picture, &again);
		wrong += again.at[0] != f->at[i];
	}
	checked++;
	if (wrong) {
		failed++;
		printf("%s:%d: session %lld is not the same again, at %d moments of %d\n", __FILE__, line, (long long)session, wrong, f->n);
	}
	whaley_replay_close(r);
}

#define ALL_OF "(SELECT count(*) + coalesce(sum(tick * id), 0) FROM input WHERE session = %1$lld) + (SELECT count(*) + sum(id) FROM analytics WHERE session = %1$lld) " \
	"+ (SELECT ticks + ended_at FROM session WHERE id = %1$lld)"

static int64_t about(eventlog *log, const char *sql, int64_t session)
{
	char text[600];
	snprintf(text, sizeof text, sql, (long long)session);
	return ask_number(eventlog_sqlite(log), text, -1);
}

static void test_diverge(eventlog *log)
{
	static film own, second, held;
	const int64_t recorded = ask_number(eventlog_sqlite(log), "SELECT " GUIDED, 0), today = ask_number(eventlog_sqlite(log), "SELECT max(id) FROM session WHERE game = 'whaley26'", 0);
	const int64_t from[] = { recorded, today };
	eventlog *mine = eventlog_beside(log);
	whaley_replay *r = whaley_replay_open(eventlog_sqlite(log));
	CHECK(mine && recorded > 0 && today > 0);
	CHECK(eventlog_begin(log, "adalove"));                                 /* the desk that they are at has a session at the same time */
	for (int i = 0; i < 2; i++) {
		const int64_t was = about(log, "SELECT " ALL_OF, from[i]), ticks = about(log, "SELECT ticks FROM session WHERE id = %lld", from[i]);
		const long tick = (long)ticks / 2 / EACH * EACH;
		film before = { .n = 0 };
		int64_t session, child;
		CHECK(whaley_replay_go(r, from[i], tick, 0));
		again_look(whaley_replay_game(r), add_picture, &before);
		session = whaley_replay_diverge(r, mine);
		CHECK(session > from[i] && whaley_replay_session(r) == session && whaley_replay_at(r) == 0);
		own.n = 0;
		eventlog_add(log, "screen_opened", "screen:s", "explorer");
		play_on(r, &own, 60);
		again_look(whaley_replay_game(r), add_picture, &own);
		CHECK(own.n == 61 && own.at[0] == before.at[0] && own.at[0] != own.at[59]);
		eventlog_add(log, "screen_opened", "screen:s", "desktop");
		whaley_replay_touch(r, 'b', 100, 300);
		whaley_replay_rest(r, false);                                      /* with a finger down, which is taken away */
		CHECK(whaley_replay_at(r) == 601);
		CHECK(about(log, "SELECT ticks = 601 AND ended_at IS NULL FROM session WHERE id = %lld", session) == 1);
		is(log, "SELECT kind = 'cancelled' AND tick = 600 FROM input ORDER BY session DESC, id DESC LIMIT 1", 1, __LINE__);
		is_there(log, session, &own, __LINE__);

		/* They look at something before, and then they go on. It is still the same session. */
		CHECK(whaley_replay_go(r, session, 300, 0) && whaley_replay_at(r) == 300);
		CHECK(whaley_replay_go(r, session, 1000, 0) && whaley_replay_at(r) == 601);
		CHECK(whaley_replay_diverge(r, mine) == session);
		whaley_replay_on(r, 9);
		play_on(r, &own, 20);
		CHECK(whaley_replay_at(r) == 810 && own.n == 81);
		whaley_replay_rest(r, true);
		CHECK(about(log, "SELECT ticks = 810 AND ended_at >= started_at FROM session WHERE id = %lld", session) == 1);
		is_there(log, session, &own, __LINE__);

		/* And from the middle of that another one, and one from the very moment at which that begins */
		CHECK(whaley_replay_go(r, session, 200, 0));
		child = whaley_replay_diverge(r, mine);
		second.n = 0;
		play_on(r, &second, 40);
		CHECK(second.at[0] == own.at[20] && second.at[39] != own.at[59]);
		CHECK(whaley_replay_go(r, child, 0, 0));                           /* That ends nothing, and is heard by nobody. */
		CHECK(whaley_replay_go(r, child, 400, 0));
		whaley_replay_on(r, 10);
		CHECK(whaley_replay_go(r, child, 0, 0));
		CHECK(whaley_replay_diverge(r, mine) == child + 1);
		held.n = 0;
		play_on(r, &held, 10);
		CHECK(held.at[0] == second.at[0]);
		whaley_replay_rest(r, true);
		is_there(log, child, &second, __LINE__);
		is_there(log, child + 1, &held, __LINE__);
		is_there(log, session, &own, __LINE__);
		CHECK(about(log, "SELECT ticks = 410 AND ended_at IS NOT NULL FROM session WHERE id = %lld", child) == 1);
		CHECK(about(log, "SELECT parent = %lld FROM divergence ORDER BY session DESC LIMIT 1", child) == 1);
		CHECK(about(log, "SELECT began FROM divergence WHERE session = %lld", session) == tick && about(log, "SELECT began FROM divergence WHERE session = %lld", child) == tick + 200
		      && about(log, "SELECT began FROM divergence WHERE session = %lld", child + 1) == tick + 200);
		CHECK(about(log, "SELECT count(*) FROM analytics WHERE session = %1$lld AND (tick < 0 OR tick > (SELECT ticks FROM session WHERE id = %1$lld))", session) == 0);
		CHECK(about(log, "SELECT event = 'streamDiverged' FROM analytics WHERE session = %lld ORDER BY id LIMIT 1", session) == 1);
		CHECK(about(log, "SELECT count(*) FROM session AS a JOIN session AS b ON b.id = %lld WHERE a.game = b.game AND a.id IN (SELECT session FROM divergence)", from[i]) == 3);
		CHECK(about(log, "SELECT " ALL_OF, from[i]) == was);               /* The one that was left is as it was. */
	}
	/* What the two sessions that go on at the same time have written isn't mixed up. */
	IS(log, "SELECT count(*) FROM analytics JOIN session ON session.id = analytics.session WHERE analytics.game <> session.game", 0);
	IS(log, "SELECT count(*) FROM analytics WHERE event = 'screen_opened' AND session = (SELECT max(id) FROM session WHERE game = 'adalove')", 4);
	IS(log, "SELECT count(*) FROM misfit", 0);
	IS(log, "SELECT count(*) FROM story WHERE instr(line, '{') OR line = ''", 0);
	IS(log, "SELECT line = 'The stream diverges from session 25 after ' || round((SELECT ticks / 2 / 10 * 10 FROM session WHERE id = 25) / 60.0, 1) || ' seconds.' "
	        "FROM story JOIN analytics USING (id) WHERE event = 'streamDiverged' ORDER BY id LIMIT 1", 1);
	/* When a finger was down in the one that is left, it isn't in the new one. */
	{
		const int64_t session = ask_number(eventlog_sqlite(log), "SELECT session FROM input WHERE kind = 'began' ORDER BY session, id LIMIT 1", 0);
		char sql[200];
		snprintf(sql, sizeof sql, "SELECT tick + 1 FROM input WHERE kind = 'began' AND session = %lld ORDER BY id LIMIT 1", (long long)session);
		CHECK(whaley_replay_go(r, session, (long)ask_number(eventlog_sqlite(log), sql, 0), 0));
		CHECK(again_held(whaley_replay_game(r)));
		CHECK(whaley_replay_diverge(r, mine) > 0 && !again_held(whaley_replay_game(r)));
		whaley_replay_on(r, 1);
		eventlog_keep(mine);
		IS(log, "SELECT kind = 'cancelled' AND tick = 0 AND id = 1 FROM input WHERE session = (SELECT max(session) FROM divergence)", 1);
	}
	/* If a session goes, those that have come from it can't be played any more either. */
	whaley_replay_close(r);
	eventlog_close(mine);
	eventlog_end(log);
	CHECK(sqlite3_exec(eventlog_sqlite(log), "SAVEPOINT it; DELETE FROM analytics WHERE session = 25; DELETE FROM session WHERE id = 25", NULL, NULL, NULL) == SQLITE_OK);
	IS(log, "SELECT count(*) FROM divergence WHERE parent = 25", 0);
	CHECK(sqlite3_exec(eventlog_sqlite(log), "ROLLBACK TO it; RELEASE it", NULL, NULL, NULL) == SQLITE_OK);
}

/* ---- her Notes ---- */

static void write_and_run(ada *a, const char *sql)
{
	editor_replace(&ada_writing(a)->text, sql);
	ada_run(a);
}

static void test_notes(eventlog *log, bool told)
{
	static ada a;
	CHECK(eventlog_begin(log, "adalove"));
	CHECK(ada_open(&a, log, &hers, NULL, false));
	CHECK(a.course.n == 10 && a.stored == 12 && a.course.made_up);
	/* In the other data no number is there twice, so an order is the only one. One year is that which Note B asks for, to the year. */
	IS(a.course.made_up, "SELECT count(*) - count(DISTINCT year) FROM painting", 0);
	IS(a.course.made_up, "SELECT count(*) - count(DISTINCT high * wide) FROM painting", 0);
	IS(a.course.made_up, "SELECT count(*) FROM painting WHERE high <= 0 OR wide <= 0", 0);
	IS(a.course.made_up, "SELECT count(*) FROM painting WHERE year = 1870", 1);
	ada_tick(&a, 1, false);
	ada_show(&a, SCREEN_NOTES);
	for (int n = 0; n < a.course.n; n++) {
		const note *it = &a.course.notes[n];
		CHECK(it->quote && !strncmp(it->quote, "\xe2\x80\x9c", 3) && it->quote_from && !strncmp(it->quote_from, "Ada Lovelace, Note ", 19));
		ada_open_note(&a, n, 0);
		ada_run(&a);
		CHECK(a.notes.answer.good && a.notes.answer.rows.rows > 0);               /* her example */
		for (int q = 1; q <= it->n; q++) {
			const question *is = &it->questions[q - 1];
			answer other;
			ada_tick(&a, a.tick + 50, false);
			ada_next_card(&a);
			CHECK(a.note == n && a.card == q && !strchr(a.question.asks, '{') && !strchr(a.question.answer, '{'));
			/* Her own answer runs on the other log as well, and finds something there. */
			memset(&other, 0, sizeof other);
			ask(eventlog_sqlite(a.course.made_up), a.question.answer, &other);
			CHECK(other.good && (other.rows.all || other.update));
			if (!other.good || !(other.rows.all || other.update)) printf("  %s, %d has nothing in the other log: %s\n", it->id, q, other.error);
			answer_free(&other);
			if (!is->check && !is->written) {
				write_and_run(&a, "SELECT 1 WHERE 0");
				CHECK(a.notes.answer.good && !a.right && a.says[0]);
				/* The last hint is an answer, except where there are only words. */
				if (strncmp(is->hint[is->hints - 1], "SELECT * FROM, and", 18)) {
					write_and_run(&a, a.question.hint[a.question.hints - 1]);
					CHECK(a.right);
				}
			}
			write_and_run(&a, a.question.answer);
			CHECK(a.right && !strchr(a.says, '{'));
			if (!a.right || told) printf("%s, %d: %s\n    %s\n    %s%s\n", it->id, q, a.question.asks, a.question.answer, a.notes.answer.error, a.says);
		}
	}
	IS(log, "SELECT count(*) FROM misfit", 0);
	IS(log, "SELECT count(*) FROM ui WHERE document <> shipped", 0);
	ada_close(&a);
	eventlog_end(log);
}

/* Statements that are nearly it */
static void test_answers(eventlog *log)
{
	static const struct { int note, card; const char *sql; bool right; const char *says; } tries[] = {
		{ 0, 1, "select * from painting;", true, "NULL means" },
		{ 0, 1, "SELECT * FROM thing", false, NULL },
		{ 0, 3, "SELECT title, year FROM painting", false, "wrong order" },
		{ 0, 4, "SELECT city FROM painting GROUP BY city", true, NULL },
		{ 0, 4, "SELECT DISTINCT city FROM painting WHERE city IS NOT NULL", false, "too few" },
		{ 1, 1, "SELECT * FROM painting WHERE artist LIKE '%Vermeer'", true, NULL },
		{ 1, 1, "SELECT * FROM painting WHERE title IN ('The Lacemaker', 'Girl with a Pearl Earring')", false, "with other data" },
		{ 1, 2, "SELECT title, year FROM painting WHERE year > 1870", false, "with other data" },
		{ 1, 3, "SELECT title FROM painting WHERE year >= 1870 OR wide > high", false, NULL },
		{ 1, 4, "SELECT title, medium FROM painting WHERE medium NOT LIKE '%canvas'", false, NULL },
		{ 1, 4, "SELECT title, medium FROM painting WHERE medium LIKE '%paper'", true, "Neither of them" },
		{ 1, 5, "SELECT title FROM painting WHERE city = NULL", false, "too few" },
		{ 1, 5, "SELECT title FROM painting WHERE museum IS NULL", false, "with other data" },
		{ 1, 5, "SELECT title FROM painting WHERE poet = 'John Keats'", false, "with other data" },
		{ 2, 1, "SELECT * FROM painting ORDER BY year DESC", false, "order" },
		{ 2, 1, "SELECT * FROM painting ORDER BY title", false, "order" },
		{ 2, 2, "SELECT title FROM painting WHERE year > 1900 ORDER BY year DESC", false, "with other data" },
		{ 2, 3, "SELECT title, high / 100 * wide / 100 FROM painting ORDER BY 2 DESC", true, NULL },
		{ 3, 2, "SELECT count(*) FROM painting", false, "value" },
		{ 3, 2, "SELECT count(*) FROM painting WHERE city IS NOT NULL", true, NULL },
		{ 3, 3, "SELECT count(artist) FROM painting", false, "value" },
		{ 3, 4, "SELECT avg(DISTINCT year) FROM painting", true, NULL },
		{ 3, 6, "SELECT artist, count(*) FROM painting GROUP BY artist HAVING count(*) >= 1", false, "too many" },
		{ 4, 1, "SELECT game, title FROM hangs WHERE level = 5 AND game LIKE 'whaley%'", true, NULL },
		{ 4, 3, "SELECT title, count(*) FROM hangs JOIN thing USING (level) WHERE kind = 'flame' GROUP BY title", false, "too many" },
		{ 4, 5, "SELECT title FROM painting WHERE title NOT IN (SELECT title FROM hangs WHERE game = 'whaley26')", true, NULL },
		{ 4, 5, "SELECT painting.title FROM painting LEFT JOIN hangs USING (title) WHERE game = 'whaley26' AND level IS NULL", false, "too few" },
		{ 4, 5, "SELECT title FROM hangs WHERE game = 'whaley10' AND level IN (1, 2, 3, 5, 6)", false, "with other data" },
		{ 5, 1, "SELECT event FROM analytics GROUP BY event", true, NULL },
		{ 5, 2, "SELECT json_extract(properties, '$.way') AS way, count(*) FROM analytics WHERE event = 'bubbleBounce' GROUP BY way", true, NULL },
		{ 5, 4, "SELECT title FROM analytics JOIN hangs ON hangs.level = json_extract(properties, '$.level') WHERE event = 'died'", false, "too many" },
		{ 5, 5, "SELECT title, count(*) FROM hangs LEFT JOIN analytics ON analytics.game = hangs.game AND level = json_extract(properties, '$.level') AND event = 'died' "
		        "WHERE hangs.game = 'whaley10' GROUP BY title", false, NULL },
		{ 5, 5, "SELECT title, (SELECT count(*) FROM analytics WHERE event = 'died' AND game = 'whaley10' AND json_extract(properties, '$.level') = level) "
		        "FROM hangs WHERE game = 'whaley10'", true, NULL },
		{ 6, 2, "SELECT id, sum(waits) OVER (ORDER BY id) + 6 * id FROM step", true, NULL },
		{ 6, 2, "SELECT id, sum(waits + 6) FROM step", false, "too few" },
		{ 6, 3, "SELECT 25", false, "with other data" },
		{ 6, 3, "SELECT session FROM analytics WHERE event = 'recordingPlayed' AND properties LIKE '%four-coins%'", true, "Session 25" },
		{ 6, 4, "SELECT tick, json_extract(properties, '$.coinsLeft') FROM analytics WHERE event = 'coinCollected' AND session = 25", false, "with other data" },
		{ 6, 4, "SELECT tick, json_extract(properties, '$.coinsLeft') FROM guided WHERE event = 'coinCollected'", true, "4 coins" },
		{ 6, 5, "SELECT 0", false, "with other data" },
		{ 6, 5, "SELECT count(*) FROM analytics WHERE event = 'died' AND session = " GUIDED, true, "0." },
		{ 7, 5, "SELECT id, tick - lag(tick) OVER (ORDER BY id) FROM analytics WHERE event = 'bubbleBounce'", false, NULL },
		{ 7, 6, "SELECT id, json_extract(properties, '$.seconds'), min(json_extract(properties, '$.seconds')) OVER (ORDER BY id) FROM analytics WHERE event = 'levelCompleted'", false, NULL },
		{ 8, 1, "SELECT count(*) FROM attempt WHERE coins = 4", false, "value" },
		{ 8, 1, "SELECT 42", false, "with other data" },
		{ 8, 1, "SELECT count(*) FROM (SELECT player FROM attempt GROUP BY player HAVING max(coins) = 4)", true, NULL },
		{ 8, 3, "SELECT player, sum(coins), row_number() OVER (ORDER BY sum(coins) DESC) FROM attempt GROUP BY player", false, NULL },
		{ 8, 4, "SELECT plays, avg(coins) FROM attempt, player WHERE player = name GROUP BY plays ORDER BY avg(coins) DESC", true, "harp" },
		{ 8, 5, "SELECT plays, avg(coins) FROM attempt JOIN player ON name = player GROUP BY plays HAVING count(*) >= 5 ORDER BY 2 DESC", false, "too many" },
		{ 9, 1, "UPDATE ui SET document = json_set(document, '$.\"x-ui\".theme.accent', '#0B5FA5') WHERE id = 'whaley10'", false, "not what the question asks for" },
		{ 9, 2, "UPDATE ui SET document = shipped", true, NULL },
	};
	static const struct { const char *sql, *advice; } wrong[] = {
		{ "SELECT * FROM paintings", "painting" },
		{ "SELECT * FROM music", "hangs" },
		{ "SELECT * FROM painting WHERE artist = Vermeer", "single quotes" },
		{ "DELETE FROM painting", "" },
	};
	static ada a;
	CHECK(eventlog_begin(log, "adalove"));
	CHECK(ada_open(&a, log, &hers, NULL, false));
	ada_show(&a, SCREEN_NOTES);
	ada_tick(&a, 700, false);
	for (size_t i = 0; i < sizeof tries / sizeof *tries; i++) {
		ada_open_note(&a, tries[i].note, tries[i].card);
		write_and_run(&a, tries[i].sql);
		CHECK(a.notes.answer.good && a.right == tries[i].right && (!tries[i].says || strstr(a.says, tries[i].says)));
		if (!a.notes.answer.good || a.right != tries[i].right || (tries[i].says && !strstr(a.says, tries[i].says)))
			printf("  %s\n  %s%s\n", tries[i].sql, a.notes.answer.error, a.says);
	}
	ada_show(&a, SCREEN_ENGINE);
	for (size_t i = 0; i < sizeof wrong / sizeof *wrong; i++) {
		write_and_run(&a, wrong[i].sql);
		CHECK(!a.engine.answer.good && a.engine.answer.error[0] && strstr(a.engine.answer.advice, wrong[i].advice));
		if (a.engine.answer.good || !strstr(a.engine.answer.advice, wrong[i].advice)) printf("  %s\n  %s\n  %s\n", wrong[i].sql, a.engine.answer.error, a.engine.answer.advice);
	}
	IS(log, "SELECT count(*) FROM painting", 11);
	ada_close(&a);
	eventlog_end(log);
}

/* ---- what she opens with, and what somebody goes back to ---- */

static void test_opening(eventlog *log)
{
	static ada a;
	CHECK(eventlog_begin(log, "adalove"));
	CHECK(ada_open(&a, log, &hers, NULL, false));

	/* The Engine is open with a statement that has been run, and its row is The Creation. Nobody has run it, so it isn't in the log. */
	CHECK(a.screen == SCREEN_ENGINE && a.begun && a.engine.asked && a.engine.answer.good && a.engine.answer.rows.all == 1);
	CHECK(!strcmp(a.engine.text.now.s, "SELECT title, artist, year\nFROM painting\nWHERE title = 'The Creation'"));
	CHECK(!strcmp(table_at(&a.engine.answer.rows, 0, 0)->text, "The Creation") && !strcmp(table_at(&a.engine.answer.rows, 0, 1)->text, "Aaron Douglas"));
	ada_tick(&a, 60, false);
	IS(log, "SELECT count(*) FROM analytics WHERE session = (SELECT max(id) FROM session) AND event <> 'screen_opened'", 0);
	IS(log, "SELECT count(*) FROM story JOIN analytics USING (id) WHERE line = 'The engine screen opens.' AND session = (SELECT max(id) FROM session)", 1);

	/* It is like any other from then on: it can be added to Scrubapped, or changed and run. What is run is logged. */
	CHECK(ada_can_add(&a));
	write_and_run(&a, "SELECT count(*) FROM painting");
	CHECK(a.screen == SCREEN_ENGINE && !a.begun && a.engine.answer.good);
	IS(log, "SELECT count(*) FROM analytics WHERE event = 'query_run' AND session = (SELECT max(id) FROM session)", 1);
	ada_show(&a, SCREEN_DESKTOP);
	CHECK(a.screen == SCREEN_DESKTOP);
	ada_close(&a);
	eventlog_end(log);

	/* A look that has no such statement, or one that finds nothing, opens with the desktop. */
	CHECK(sqlite3_exec(eventlog_sqlite(log), "UPDATE ui SET document = json_set(document, '$.\"x-ui\".begins', 'SELECT 1 WHERE 0') WHERE id = 'star'", NULL, NULL, NULL) == SQLITE_OK);
	CHECK(eventlog_begin(log, "adalove"));
	CHECK(ada_open(&a, log, &hers, NULL, false) && a.screen == SCREEN_DESKTOP && !a.begun && !a.engine.asked);
	ada_close(&a);
	eventlog_end(log);
	CHECK(sqlite3_exec(eventlog_sqlite(log), "UPDATE ui SET document = shipped", NULL, NULL, NULL) == SQLITE_OK);

	/* What was answered when the last Note had another name still counts. */
	CHECK(eventlog_begin(log, "adalove"));
	eventlog_add(log, "question_answered", "note:s question:i tries:i hints:i", "Errata", 1, 1, 0);
	eventlog_end(log);
	CHECK(eventlog_begin(log, "adalove"));
	CHECK(ada_open(&a, log, &hers, NULL, false) && !strcmp(a.course.notes[9].id, "Note J") && ada_answered(&a, 9) >= 1);
	ada_close(&a);
	eventlog_end(log);
}

static int went(eventlog *log, const char *event)
{
	char sql[200];
	snprintf(sql, sizeof sql, "SELECT count(*) FROM analytics WHERE event = '%s'", event);
	return (int)ask_number(eventlog_sqlite(log), sql, -1);
}

/* Undo and redo go to a place, as far away as it may be, and a text does the same with what was written. */
static void test_going_back(eventlog *log)
{
	static const char *const colours[] = { "#111111", "#222222", "#333333", "#444444" };
	static ada a;
	int undone, redone;
	CHECK(eventlog_describe(log, "x-ui", x_ui_schema));                    /* what can be changed about a look */
	CHECK(eventlog_begin(log, "adalove"));
	CHECK(ada_open(&a, log, &hers, NULL, false));
	ada_show(&a, SCREEN_BUILDER);
	builder_show(&a.builder, a.db, &a.look, builder_find(&a.builder, SCENE_LOOK, "whaley10", ""), 0);
	ada_choose_part(&a, "", "", "paper");
	CHECK(builder_attribute(&a.builder) && !strcmp(builder_attribute(&a.builder)->key, "paper"));
	for (size_t i = 0; i < sizeof colours / sizeof *colours; i++) {
		ada_try(&a, colours[i]);
		ada_keep(&a);
	}
	undone = went(log, "edit_undone");
	redone = went(log, "edit_redone");
	CHECK(a.builder.known == 4 && a.builder.done == 4);
	IS(log, "SELECT json_extract(document, '$.\"x-ui\".theme.paper') = '#444444' FROM ui WHERE id = 'whaley10'", 1);
	/* While it is dragged there is a step after the other, and nothing in the log. */
	ada_go_back(&a, 3);
	IS(log, "SELECT json_extract(document, '$.\"x-ui\".theme.paper') = '#333333' FROM ui WHERE id = 'whaley10'", 1);
	ada_go_back(&a, 1);
	IS(log, "SELECT json_extract(document, '$.\"x-ui\".theme.paper') = '#111111' FROM ui WHERE id = 'whaley10'", 1);
	ada_go_back(&a, 2);
	CHECK(a.builder.done == 2 && a.builder.known == 4 && went(log, "edit_undone") == undone && went(log, "edit_redone") == redone);
	/* Then it is let go, and that is one event: two steps back. */
	ada_gone_back(&a);
	CHECK(went(log, "edit_undone") == undone + 1 && went(log, "edit_redone") == redone);
	IS(log, "SELECT json_extract(properties, '$.steps') FROM analytics WHERE event = 'edit_undone' ORDER BY id DESC LIMIT 1", 2);
	ada_gone_back(&a);
	CHECK(went(log, "edit_undone") == undone + 1);
	/* To the end, and to the beginning, where all of it is as it came */
	ada_go_back(&a, 4);
	ada_gone_back(&a);
	CHECK(went(log, "edit_redone") == redone + 1);
	IS(log, "SELECT json_extract(document, '$.\"x-ui\".theme.paper') = '#444444' FROM ui WHERE id = 'whaley10'", 1);
	ada_go_back(&a, 0);
	ada_gone_back(&a);
	CHECK(a.builder.done == 0 && a.builder.known == 4);
	IS(log, "SELECT count(*) FROM ui WHERE document <> shipped", 0);
	/* Back and forth again is nothing. */
	undone = went(log, "edit_undone");
	redone = went(log, "edit_redone");
	ada_go_back(&a, 3);
	ada_go_back(&a, 0);
	ada_gone_back(&a);
	CHECK(went(log, "edit_undone") == undone && went(log, "edit_redone") == redone);

	/* The same with a statement */
	ada_show(&a, SCREEN_ENGINE);
	editor_set(&a.engine.text, "");
	editor_type(&a.engine.text, "SELECT");
	editor_replace(&a.engine.text, "SELECT 1");
	editor_replace(&a.engine.text, "SELECT 1, 2");
	{
		editor *e = &a.engine.text;
		const int all = e->steps;
		CHECK(all >= 3 && e->step == all);
		editor_go_back(e, all - 1);
		CHECK(!strcmp(e->now.s, "SELECT 1") && e->step == all - 1 && e->steps == all);
		editor_go_back(e, 0);
		CHECK(!e->now.s[0] && !e->step && e->steps == all);
		editor_go_back(e, all);
		CHECK(!strcmp(e->now.s, "SELECT 1, 2") && e->step == all && e->steps == all);
	}
	ada_close(&a);
	eventlog_end(log);
}

/* ---- what it looks like ---- */

static int apart(tint a, tint b) { return abs(a.r - b.r) + abs(a.g - b.g) + abs(a.b - b.b); }

static void test_looks(eventlog *log)
{
	static const char from_one_to_another[] =
		"[{\"id\":\"1\",\"title\":\"\",\"look\":\"whaley10\",\"questions\":[]},{\"id\":\"2\",\"title\":\"\",\"questions\":[]},{\"id\":\"3\",\"title\":\"\",\"questions\":[]},"
		"{\"id\":\"4\",\"title\":\"\",\"questions\":[]},{\"id\":\"5\",\"title\":\"\",\"look\":\"whaley26\",\"questions\":[]}]";
	const teacher stepping = {.game = "adalove", .notes = from_one_to_another};
	static ada a;
	const theme *first, *last;
	CHECK(eventlog_begin(log, "adalove"));

	/* Notes can begin with the look of one game and end with that of another. Then each step is as large as the last. */
	CHECK(ada_open(&a, log, &stepping, NULL, false));
	first = look_of(&a.look, "whaley10");
	last = look_of(&a.look, "whaley26");
	CHECK(!strcmp(first->game, "whaley10") && first->pattern == PATTERN_TILES && first->threaded && first->surface == SURFACE_CARDS);
	CHECK(!strcmp(last->game, "whaley26") && last->pattern == PATTERN_TUFTS && last->threaded);
	CHECK(a.course.n == 5 && !apart(a.dressed[0].paper, first->paper) && !apart(a.dressed[0].backdrop, first->backdrop) && a.dressed[0].pattern == first->pattern);
	CHECK(!apart(a.dressed[4].paper, last->paper) && a.dressed[4].lettering == last->lettering);
	for (int i = 0; i < a.course.n; i++) {
		const theme *t = &a.dressed[i];
		CHECK(contrast(t->ink, t->paper) >= 7 && contrast(t->accent, t->paper) >= 3);
		if (i) CHECK(abs(apart(t->backdrop, a.dressed[i - 1].backdrop) - apart(first->backdrop, last->backdrop) / (a.course.n - 1)) <= 3);
	}
	/* On cards everything has the look of what it is about, or else of the Note. */
	ada_show(&a, SCREEN_NOTES);
	ada_open_note(&a, 0, 0);
	ada_show(&a, SCREEN_ENGINE);
	CHECK(!apart(ada_theme(&a)->paper, first->paper));
	write_and_run(&a, "SELECT * FROM analytics WHERE game = 'adalove'");
	CHECK(!strcmp(ada_theme(&a)->game, "adalove"));                        /* she has colours of her own */
	write_and_run(&a, "SELECT * FROM analytics WHERE game = 'whaley26'");
	CHECK(!strcmp(ada_theme(&a)->game, "whaley26"));
	ada_close(&a);

	/* Her own are on a desk, and that stays, whatever they are about. It is a look, and not a game. */
	CHECK(ada_open(&a, log, &hers, NULL, false));
	first = look_of(&a.look, "star");
	CHECK(!strcmp(first->game, "star") && first->surface == SURFACE_WINDOWS && first->pattern == PATTERN_STIPPLE && first->lettering == LETTERS_SANS);
	for (int i = 0; i < a.course.n; i++) CHECK(a.dressed[i].surface == SURFACE_WINDOWS && !apart(a.dressed[i].accent, first->accent));
	ada_show(&a, SCREEN_ENGINE);
	write_and_run(&a, "SELECT * FROM analytics WHERE game = 'whaley10'");
	CHECK(ada_theme(&a)->surface == SURFACE_WINDOWS);
	IS(log, "SELECT count(*) FROM game WHERE name = 'star'", 0);
	ada_show(&a, SCREEN_BUILDER);
	CHECK(builder_find(&a.builder, SCENE_LOOK, "star", "") >= 0 && builder_find(&a.builder, SCENE_LOOK, "whaley10", "") >= 0);
	CHECK(ada_theme(&a)->surface == SURFACE_WINDOWS);

	/* Scrubapped has all of its tables and charts, on a log with games of both looks. */
	ada_show(&a, SCREEN_SCRUBAPPED);
	for (int i = 0, of_10 = 0, of_26 = 0; i <= a.wrapped.n; i++) {
		if (i == a.wrapped.n) CHECK(of_10 == 4 && of_26 == 4);
		else {
			const wrap *it = &a.wrapped.list[i];
			of_10 += !strcmp(it->game, "whaley10");
			of_26 += !strcmp(it->game, "whaley26");
			CHECK(it->title[0] && it->answer.good && it->answer.rows.rows && it->answer.rows.rows <= 12);
			CHECK(it->chart == (!strcmp(it->id, "way") || !strcmp(it->id, "flames") || !strcmp(it->id, "painting") || !strcmp(it->id, "coins") || !strcmp(it->id, "thenAndNow")
			                    || !strcmp(it->id, "favoriteWord") || !strcmp(it->id, "favoriteFilterField") || !strcmp(it->id, "decorator")));
			if (strstr(it->game, "whaley")) printf("  %s: %s, %d of %s\n", it->title, it->chart ? "a chart" : "a table", it->answer.rows.rows, it->answer.rows.names[0]);
		}
	}
	ada_close(&a);
	eventlog_end(log);
}

/* The events in order of time, whatever order the document has for them; and what is still to come */
static void test_stream(eventlog *log)
{
	static ada a;
	const theme *beos;
	int open, note = -1, card = -1;
	char *sql;
	int64_t all;
	answer kinds = {0};
	CHECK(eventlog_begin(log, "adalove") && ada_open(&a, log, &hers, NULL, false));
	CHECK(sqlite3_exec(a.db, "UPDATE ui SET document = json_set(document, '$.\"x-ui\".screens[0].order', 'event, id') WHERE id = 'event'", NULL, NULL, NULL) == SQLITE_OK);
	look_load(&a.look, a.db);
	ada_show(&a, SCREEN_EXPLORER);
	CHECK(ada_view(&a) == AS_LIST && a.explorer.n == a.look.explorer.limit);
	ada_show_as(&a, AS_STREAM);
	CHECK(ada_view(&a) == AS_STREAM);
	IS(log, "SELECT count(*) FROM analytics WHERE event = 'view_switched' AND json_extract(properties, '$.view') = 'stream'", 1);
	CHECK(a.explorer.n == a.look.explorer.limit && a.explorer.list[0].id == ask_number(a.db, "SELECT max(id) FROM analytics", 0));
	for (int i = 1; i < a.explorer.n; i++) CHECK(a.explorer.list[i].id < a.explorer.list[i - 1].id && a.explorer.list[i].at <= a.explorer.list[i - 1].at);

	/* Its summary has every event of it once, with a filter and without one. */
	for (int filtered = 0; filtered < 2; filtered++) {
		double sum = 0;
		if (filtered) {
			const place it = {.path = "$.properties.level", .sql = "json_extract(properties, '$.level')", .label = "Level"};
			explorer_filter(&a.explorer, a.db, &a.look, &it, CELL_INTEGER, "1");
			CHECK(a.explorer.in_time && a.explorer.n);
		}
		sql = explorer_summary(&a.explorer);
		ask(a.db, sql, &kinds);
		CHECK(kinds.good && kinds.rows.rows > 1 && kinds.rows.columns == 2 && !strcmp(kinds.rows.names[1], "events"));
		for (int i = 0; i < kinds.rows.rows; i++) {
			sum += atof(table_at(&kinds.rows, i, 1)->text);
			if (i) CHECK(atof(table_at(&kinds.rows, i, 1)->text) <= atof(table_at(&kinds.rows, i - 1, 1)->text));
		}
		all = a.explorer.all;
		CHECK((int64_t)sum == all);
		CHECK(filtered == !!strstr(sql, "WHERE"));
		answer_free(&kinds);
		free(sql);
	}
	ada_summarise(&a);
	CHECK(a.screen == SCREEN_ENGINE && a.engine.answer.good && strstr(a.engine.ran, "GROUP BY kind.title"));

	/* The questions without an answer, in the order of the course. One that is answered is no longer among them. */
	CHECK(!ada_open_questions(&a) && !ada_open_question(&a, 0, &note, &card));              /* All have been answered by now. */
	a.answered[1] &= ~(1u << 2);
	a.answered[3] = 0;
	open = ada_open_questions(&a);
	CHECK(open == 1 + a.course.notes[3].n && !ada_open_question(&a, open, &note, &card));
	CHECK(ada_open_question(&a, 0, &note, &card) && note == 1 && card == 2);
	for (int i = 0, was = -1; i < open; i++) {
		int n = -1, c = -1;
		CHECK(ada_open_question(&a, i, &n, &c) && !ada_is_answered(&a, n, c) && n * 100 + c > was);
		was = n * 100 + c;
	}
	a.answered[note] |= 1u << card;
	CHECK(ada_open_questions(&a) == open - 1);
	CHECK(sqlite3_exec(a.db, "UPDATE ui SET document = shipped WHERE id = 'event'", NULL, NULL, NULL) == SQLITE_OK);

	/* A desk can wear another look for as long as it is open. A document that isn't there changes nothing. */
	ada_wear(&a, "beos");
	beos = look_of(&a.look, "beos");
	CHECK(beos->surface == SURFACE_TABS && !strcmp(beos->game, "beos") && beos->tab.r == 0xff && beos->tab.g == 0xcb && !beos->tab.b);
	CHECK(ada_theme(&a)->surface == SURFACE_TABS);
	for (int i = 0; i < a.course.n; i++) CHECK(a.dressed[i].surface == SURFACE_TABS);
	ada_wear(&a, "nobody");
	CHECK(ada_theme(&a)->surface == SURFACE_WINDOWS);
	ada_wear(&a, "beos");
	ada_wear(&a, NULL);
	CHECK(ada_theme(&a)->surface == SURFACE_WINDOWS && !a.wears[0]);
	IS(log, "SELECT count(*) FROM ui WHERE document <> shipped", 0);       /* and nothing of that is in the log */
	ada_close(&a);
	eventlog_end(log);
}

/* ---- the sizes in the world of a game ---- */

#define SIZES "SELECT count(*) FROM ui, json_each(document, '$.\"x-world\"') AS thing, json_each(thing.value) AS size WHERE size.type = 'integer' AND ui.id = "

/* For so many ticks, with taps here and there. What there was to be seen is in `f`. */
static void play_for(session *s, film *f, int ticks)
{
	for (int i = 0; i < ticks; i++) {
		if (s->refreshes % EACH == 0) add_picture(f, s->game, s->look);
		if (i % 37 == 4) session_touch(s, 'b', rand() % 320, 100 + rand() % 400);
		if (i % 37 == 9 && i % 2) session_touch(s, 'm', rand() % 320, 100 + rand() % 400);
		if (i % 37 == 14) session_touch(s, 'e', 0, 0);
		session_refresh(s);
	}
}

static void test_sizes(eventlog *log)
{
	const whaley_config cfg = { 320, 568, 1, WHALEY_MODE_EXTRA_BOUNCE, NULL, 0, whaley_current_titles }, first = { 320, 568, 1, WHALEY_MODE_EXTRA_BOUNCE, NULL, 0, NULL };
	static session s, old;
	static film f;
	sqlite3 *db = eventlog_sqlite(log);
	int64_t mine;
	/* Both documents have all sizes that the game knows, and no others, and they are the original's. */
	for (int i = 0; i < WHALEY_WORLD_COUNT; i++) {
		const whaley_world_size *size = whaley_world_info(i);
		char sql[300];
		snprintf(sql, sizeof sql, "SELECT count(*) FROM ui WHERE id IN ('whaley10', 'whaley26') AND json_extract(document, '$.\"x-world\".%s') = %d", size->name, size->original);
		IS(log, sql, 2);
		/* Whoever changes one in the Builder gets no further than the game does. */
		snprintf(sql, sizeof sql, "SELECT json_extract(document, '$.\"$defs\".thing.properties.%s.minimum') >= %d AND json_extract(document, '$.\"$defs\".thing.properties.%s.maximum') <= %d "
		                          "FROM ui WHERE id = 'x-ui'", strchr(size->name, '.') + 1, size->least, strchr(size->name, '.') + 1, size->most);
		IS(log, sql, 1);
	}
	IS(log, SIZES "'whaley10'", WHALEY_WORLD_COUNT);
	IS(log, SIZES "'whaley26'", WHALEY_WORLD_COUNT);

	CHECK(sqlite3_exec(db, "UPDATE ui SET document = json_set(document, '$.\"x-world\".bubble.size', 90, '$.\"x-world\".whale.flames', 6) WHERE id = 'whaley26'", NULL, NULL, NULL) == SQLITE_OK);
	session_start(&s, &cfg, true, false);
	CHECK(whaley_log_watch(log, &s, &cfg));
	whaley_log_world(log, &s);
	session_tell(&s);
	mine = ask_number(db, "SELECT max(id) FROM session", 0);
	CHECK(whaley_world(s.game, WHALEY_WORLD_BUBBLE_SIZE) == 90 && whaley_world(s.game, WHALEY_WORLD_WHALE_FLAMES) == 6 && whaley_world(s.game, WHALEY_WORLD_BUBBLE_EXPANDED) == 128);
	IS(log, "SELECT count(*) FROM input WHERE session = (SELECT max(id) FROM session)", 2);
	IS(log, "SELECT count(*) FROM input WHERE session = (SELECT max(id) FROM session) AND tick = 0 AND y IS NULL AND x = iif(kind = 'bubble.size', 90, iif(kind = 'whale.flames', 6, NULL))", 2);
	f.n = 0;
	play_for(&s, &f, 300);
	/* It gets what is new, and only that. */
	whaley_log_world(log, &s);
	CHECK(sqlite3_exec(db, "UPDATE ui SET document = json_set(document, '$.\"x-world\".bubble.size', 30) WHERE id = 'whaley26'", NULL, NULL, NULL) == SQLITE_OK);
	whaley_log_world(log, &s);
	CHECK(whaley_world(s.game, WHALEY_WORLD_BUBBLE_SIZE) == 30);
	play_for(&s, &f, 400);
	eventlog_end(log);
	session_end(&s);
	IS(log, "SELECT count(*) FROM input WHERE session = (SELECT max(id) FROM session) AND kind LIKE '%.%'", 3);
	IS(log, "SELECT tick FROM input WHERE session = (SELECT max(id) FROM session) AND kind = 'bubble.size' AND x = 30", 300);
	is_there(log, mine, &f, __LINE__);

	/* The game of 2010 has a world of its own. */
	session_start(&old, &first, false, false);
	CHECK(whaley_log_watch(log, &old, &first));
	whaley_log_world(log, &old);
	CHECK(whaley_world(old.game, WHALEY_WORLD_BUBBLE_SIZE) == 44);
	IS(log, "SELECT count(*) FROM input WHERE session = (SELECT max(id) FROM session)", 0);
	eventlog_end(log);
	session_end(&old);
	CHECK(sqlite3_exec(db, "UPDATE ui SET document = shipped WHERE id = 'whaley26'", NULL, NULL, NULL) == SQLITE_OK);
}

int main(int argc, char **argv)
{
	const bool told = argc > 2 && !strcmp(argv[2], "--told");
	eventlog *log;
	if (argc < 2) {
		fprintf(stderr, "ada_log_test RECORDINGS [--told]\n");
		return 2;
	}
	log = open_log(NULL);
	test_recorded(log);
	test_world(log);
	test_tables(log);
	test_tell(log);
	test_points(log, argv[1]);
	test_again(log);
	test_diverge(log);
	test_notes(log, told);
	test_answers(log);
	test_opening(log);
	test_going_back(log);
	test_looks(log);
	test_stream(log);
	test_sizes(log);
	/* Somebody has been at Countee Cullen's desk, where others were before. Her questions still have their answers. */
	CHECK(countee_cullen.describe(log));
	IS(log, "SELECT count(*) FROM (SELECT occurred_at < lag(occurred_at) OVER (ORDER BY id) AS back FROM analytics) WHERE back", 0);
	test_notes(log, false);
	eventlog_close(log);
	test_file();
	test_followed();
	printf("%d checks, %d failed\n", checked, failed);
	return failed != 0;
}
