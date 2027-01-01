/*
 * What all games have in common, held to what it is meant to do, in a world that is there for that: tests/trial. The
 * level can be won, a swimmer drowns and is stung, nothing is ever in rock, a file takes a game and gives it back, and a
 * log that has been tampered with does not pass for one that leads to its world.  Its boxes are generous and stay so, they decide who is hit, a trap nips and is chased off, and what somebody
 * changes in the file while the game runs, or while it does not, is the world's from then on and a line of the log.  And
 * a game can be gone through again, to every tick and every line of its log, with the world as it was then, also while
 * it is still being played, and from any tick it can be played on in a file of its own.
 *
 *     trial-tests DIRECTORY        a directory for the files that it makes
 */
#include <sqlite3.h>
#include <stdlib.h>
#include <string.h>

#include "trial.h"

static int failures, checks;
static char folder[512];

#define CHECK(so) (checks++, (so) ? (void)0 : (void)(failures++, fprintf(stderr, "%s:%d: not so: %s\n", __FILE__, __LINE__, #so)))

/* From the start to the goal with all of the food on the way, and nothing to spare: scripts/walk.txt in letters. */
static const char walk[] = "16r 5l 2d 6r 6d 6l 2u 11l 4u 6d";

static const trial_world *world(slop_run *r) { return slop_world(r); }

static const char *path(const char *name)
{
	static char paths[4][600];
	static int next;
	char *p = paths[next++ % 4];
	snprintf(p, sizeof paths[0], "%s/%s", folder, name);
	return p;
}

static void forget(const char *file)
{
	char other[640];
	remove(file);
	snprintf(other, sizeof other, "%s-wal", file);
	remove(other);
	snprintf(other, sizeof other, "%s-shm", file);
	remove(other);
}

static slop_run *open_game(const char *file)
{
	char error[512];
	slop_run *r = slop_open(&trial_game, file, "tests", "program", error, sizeof error);
	if (!r) fprintf(stderr, "%s\n", error);
	return r;
}

/* "16r 5l 3.": so many ticks with a key each, or with none for a dot.  After every tick nothing may be broken.  A game
 * that cannot be played on is not: that is said once, and the rest of the moves is left. */
static void play(slop_run *r, const char *moves)
{
	for (const char *c = moves; *c;) {
		char *end;
		long times = strtol(c, &end, 10);
		int kind = *end == 'l' ? TRIAL_LEFT : *end == 'r' ? TRIAL_RIGHT : *end == 'u' ? TRIAL_UP : *end == 'd' ? TRIAL_DOWN : 0;
		if (end == c) times = 1;
		while (times-- > 0) {
			const char *broken;
			bool played;
			if (kind) slop_send(r, kind, 0, 0, 0);
			played = slop_tick(r);
			CHECK(played);
			if (!played) {
				fprintf(stderr, "tick %lld: %s\n", (long long)slop_now(r), slop_error(r));
				return;
			}
			broken = trial_game.broken(slop_world(r));
			if (broken) {
				failures++;
				fprintf(stderr, "tick %lld: %s\n", (long long)slop_now(r), broken);
				return;
			}
		}
		c = end + 1;
		while (*c == ' ') c++;
	}
}

/* Plays on with no keys until so many ticks have been played.  A game that does not go on is left where it is. */
static void play_until(slop_run *r, int64_t ticks)
{
	while (slop_now(r) < ticks) {
		int64_t before = slop_now(r);
		play(r, ".");
		if (slop_now(r) <= before) return;
	}
}

static long long ask(sqlite3 *db, const char *sql)
{
	sqlite3_stmt *st = NULL;
	long long answer = -1;
	if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW) answer = sqlite3_column_int64(st, 0);
	else fprintf(stderr, "%s: %s\n", sql, sqlite3_errmsg(db));
	sqlite3_finalize(st);
	return answer;
}

/* Does to a file what the game never would, from outside. */
static void tamper(const char *file, const char *sql)
{
	sqlite3 *db = NULL;
	char *error = NULL;
	if (sqlite3_open(file, &db) != SQLITE_OK || sqlite3_exec(db, sql, NULL, NULL, &error) != SQLITE_OK) {
		failures++;
		fprintf(stderr, "%s: %s\n", sql, error ? error : sqlite3_errmsg(db));
	}
	sqlite3_free(error);
	sqlite3_close(db);
}

/* The same for something that the file may refuse: what it answers, and in `said`, if that is not NULL, in which words. */
static int try_from_outside(const char *file, const char *sql, char *said, size_t size)
{
	sqlite3 *db = NULL;
	char *error = NULL;
	int status = sqlite3_open(file, &db);
	if (status == SQLITE_OK) status = sqlite3_exec(db, sql, NULL, NULL, &error);
	if (said) snprintf(said, size, "%s", error ? error : "");
	sqlite3_free(error);
	sqlite3_close(db);
	return status;
}

/* What a statement gives, through the game: the first column of its last row, and how many rows there were. */
static char answer[160];
static int answers;

static void take_answer(void *context, int columns, const char *const *names, const char *const *values)
{
	(void)context, (void)names;
	answers++;
	snprintf(answer, sizeof answer, "%s", columns ? values[0] : "");
}

static bool sql(slop_run *r, const char *statement, char *said, size_t size)
{
	char error[400] = "";
	bool good;
	answers = 0;
	answer[0] = 0;
	good = slop_sql(r, statement, take_answer, NULL, error, sizeof error);
	if (said) snprintf(said, size, "%s", error);
	return good;
}

/* A file with the whole walk in it, and nothing else */
static const char *walked(const char *name)
{
	const char *file = path(name);
	slop_run *r;
	forget(file);
	r = open_game(file);
	if (r) play(r, walk);
	CHECK(r && slop_close(r));
	return file;
}

/* ---- */

static void the_start(void)
{
	slop_run *r = open_game(NULL);
	char cells[24 * 12], status[80];
	if (!r) { failures++; return; }
	CHECK(trial_game.width == 24 && trial_game.height == 12);
	CHECK(world(r)->nswimmer == 1 && world(r)->nfood == 5 && world(r)->nthorn == 3 && world(r)->ngoal == 1);
	CHECK(world(r)->swimmer[0].x == 3 && world(r)->swimmer[0].y == 1 && world(r)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING);
	CHECK(world(r)->tune.breath == 600 && world(r)->tune.hunger == 5);
	CHECK(trial_game.broken(world(r)) == NULL);
	CHECK(trial_game.outcome(world(r)) == 0);
	slop_letters(&trial_game, world(r), cells);
	CHECK(!memcmp(cells, "#~~~~~~~~~~~~~~~~~~~~~~#" "#  s               #####" "#       ####      W*####", 72));
	CHECK(!memcmp(cells + 10 * 24, "#  G      #   *        #" "########################", 48));
	trial_game.status(world(r), status, sizeof status);
	CHECK(!strcmp(status, "air 30  food 0"));
	CHECK(slop_now(r) == 0);
	/* The file knows the kinds of lines that its log can have, the three things that somebody can be to a game, and
	 * that nobody has been any of them yet.  And it has not been gone back to. */
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM retry") == 0);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM kind") == TRIAL_KINDS - 1 && trial_game.nkinds == TRIAL_KINDS);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM kind WHERE source = 'change'") == TRIAL_ADJUSTS - TRIAL_CHANGES);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM kind WHERE source = 'difficulty'") == TRIAL_KINDS - TRIAL_ADJUSTS);
	CHECK(trial_game.nadjustments == TRIAL_KINDS - TRIAL_ADJUSTS && trial_game.nadjustments == 2 && trial_game.looks == 20);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM role") == 3 && ask(slop_sqlite(r), "SELECT count(*) FROM member") == 0);
	CHECK(slop_say(&trial_game, slop_kind_named(&trial_game, "swimmer:x"), 1, 10, 3, status, sizeof status)
	      && !strcmp(status, "The x of swimmer 1 is 10 now, and was 3."));
	CHECK(slop_say(&trial_game, slop_kind_named(&trial_game, "food.eaten"), 4, 0, 0, status, sizeof status)
	      && !strcmp(status, "Food 4 is eaten."));
	CHECK(!slop_say(&trial_game, TRIAL_LEFT, 0, 0, 0, status, sizeof status));
	CHECK(slop_close(r));
}

static void it_can_be_won(void)
{
	slop_run *r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "16r");
	CHECK(world(r)->swimmer[0].eaten == 1 && world(r)->food[0].state == TRIAL_FOOD_EATEN);
	/* It has sunk by a cell on the way, and has gone through the trap that snaps in front of the food, which is the
	 * quickest way and costs it air: it is nipped. */
	CHECK(world(r)->swimmer[0].x == 19 && world(r)->swimmer[0].y == 2 && world(r)->trap[0].state == TRIAL_TRAP_NIPPING);
	CHECK(world(r)->swimmer[0].air == -world(r)->tune.fright);
	play(r, "5l 2d 6r 6d 6l 2u 11l 4u 5d");
	CHECK(trial_game.outcome(world(r)) == 0 && world(r)->swimmer[0].eaten == 5);
	play(r, "d");
	CHECK(trial_game.outcome(world(r)) == 1 && !strcmp(trial_game.outcomes[0].name, "won"));
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_HOME && world(r)->goal[0].state == TRIAL_GOAL_REACHED);
	CHECK(slop_now(r) == 64);
	/* The log has what was sent, what the game told itself, and what became of the rows, and the story tells it in order. */
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE actor IS NOT NULL") == 64);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind = 'food.eaten'") == 5);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event AS e JOIN event AS c ON c.seq = e.cause "
	                          "WHERE e.kind = 'swimmer.home' AND c.kind = 'welcome' AND e.tick = 64") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM story") == 9);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM story WHERE line = 'A trap nips the swimmer.' AND tick = 15") == 1);
	/* And what the game does because of it: when it next looked at its log, it took something off what a nip costs. */
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM story WHERE line = 'A nip costs a swimmer less for each nip of the last minute: the game adds -50 to fright "
	                          "now, and added 0 before.' AND tick = 21") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM story WHERE line = 'Food 4 is eaten.' AND time = '0:01'") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM broken_swimmer_in_rock") == 0);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM broken_thorn_in_rock") == 0);
	/* Once it is home nothing moves it. */
	play(r, "3u 40.");
	CHECK(world(r)->swimmer[0].x == 3 && world(r)->swimmer[0].y == 10);
	CHECK(slop_close(r));
}

static void hunger(void)
{
	/* Straight down to the goal, past all food: it waits.  With two of the five it waits as well. */
	slop_run *r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "r 9d l");
	CHECK(world(r)->swimmer[0].x == 3 && world(r)->swimmer[0].y == 10 && world(r)->swimmer[0].eaten == 0);
	CHECK(trial_game.outcome(world(r)) == 0 && world(r)->goal[0].state == TRIAL_GOAL_WAITING);
	play(r, "6u 6d");
	CHECK(world(r)->swimmer[0].x == 3 && world(r)->swimmer[0].y == 10 && world(r)->swimmer[0].eaten == 2);
	CHECK(trial_game.outcome(world(r)) == 0 && world(r)->goal[0].state == TRIAL_GOAL_WAITING);
	CHECK(slop_close(r));
}

static void air(void)
{
	slop_run *r = open_game(NULL);
	if (!r) { failures++; return; }
	/* It sinks on to the rock below, and there it lies. */
	play(r, "600.");
	CHECK(world(r)->swimmer[0].y == 2 && world(r)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING);
	play(r, ".");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_DROWNED && trial_game.outcome(world(r)) == 2);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM story WHERE line = 'The swimmer has no air left.' AND tick = 601") == 1);
	CHECK(slop_close(r));

	/* At the surface it breathes, and then it has as long again. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "590. 2u");
	CHECK(world(r)->swimmer[0].y == 0 && world(r)->swimmer[0].air == 592);
	play(r, "600.");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING);
	play(r, "20.");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_DROWNED);
	CHECK(slop_close(r));
}

static void thorn(void)
{
	slop_run *r = open_game(NULL);
	if (!r) { failures++; return; }
	/* The first one goes up and down between the rock below it and the row under the surface. */
	play(r, "24.");
	CHECK(world(r)->thorn[0].y == 2 && world(r)->thorn[0].state == TRIAL_THORN_RISING);
	play(r, "8.");
	CHECK(world(r)->thorn[0].y == 1 && world(r)->thorn[0].state == TRIAL_THORN_RISING);
	play(r, "8.");
	CHECK(world(r)->thorn[0].y == 1 && world(r)->thorn[0].state == TRIAL_THORN_SINKING);
	play(r, "40.");
	CHECK(world(r)->thorn[0].y == 5 && world(r)->thorn[0].state == TRIAL_THORN_RISING);
	CHECK(slop_close(r));

	/* A swimmer in its way is stung when the thorn gets there. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "4r 12.");
	CHECK(world(r)->swimmer[0].x == 7 && world(r)->swimmer[0].y == 2 && world(r)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING);
	play(r, ".");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_STUNG && world(r)->thorn[0].y == 2 && trial_game.outcome(world(r)) == 2);
	CHECK(slop_close(r));

	/* And so is one that swims into it. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "4r 5. d");
	CHECK(world(r)->thorn[0].y == 3 && world(r)->swimmer[0].y == 2 && world(r)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING);
	play(r, "d");
	CHECK(world(r)->swimmer[0].y == 3 && world(r)->swimmer[0].state == TRIAL_SWIMMER_STUNG);
	CHECK(slop_close(r));

	/* They are never past each other.  Here the swimmer is to sink into the thorn's cell in the very tick in which the
	 * thorn is to rise into the swimmer's: the thorn does, and the swimmer stays. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "4r d 11.");
	CHECK(world(r)->swimmer[0].y == 2 && world(r)->swimmer[0].sink == 17 && world(r)->thorn[0].y == 3 && world(r)->thorn[0].next == 17);
	play(r, ".");
	CHECK(world(r)->swimmer[0].y == 2 && world(r)->thorn[0].y == 2 && world(r)->swimmer[0].state == TRIAL_SWIMMER_STUNG);
	CHECK(slop_close(r));
}

static void only_inputs_are_taken(void)
{
	slop_run *r = open_game(NULL);
	if (!r) { failures++; return; }
	slop_send(r, TRIAL_WELCOME, 1, 0, 0);
	slop_send(r, TRIAL_BECAME_SWIMMER + TRIAL_SWIMMER_HOME, 1, 0, 0);
	slop_send(r, TRIAL_TICK, 0, 0, 0);
	slop_send(r, -1, 0, 0, 0);
	slop_send(r, TRIAL_KINDS, 0, 0, 0);
	play(r, "2.");
	CHECK(trial_game.outcome(world(r)) == 0 && ask(slop_sqlite(r), "SELECT count(*) FROM event") == 0);
	CHECK(slop_close(r));
}

static void a_file_keeps_it(void)
{
	const char *file = path("kept.sqlite");
	slop_run *r;
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	play(r, "16r 5l 2d 6r");
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);

	/* It goes on where it was, with whoever plays then. */
	r = open_game(file);
	if (!r) { failures++; return; }
	CHECK(slop_now(r) == 29 && world(r)->swimmer[0].x == 20 && world(r)->swimmer[0].y == 4 && world(r)->swimmer[0].eaten == 1);
	CHECK(world(r)->thorn[1].y == 6 && world(r)->thorn[1].state == TRIAL_THORN_SINKING);
	play(r, "6d 6l 2u 11l 4u 6d");
	CHECK(trial_game.outcome(world(r)) == 1 && slop_now(r) == 64);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM actor") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM member WHERE actor = 1 AND role = 'player'") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM member") == 1 && ask(slop_sqlite(r), "SELECT count(*) FROM change") == 0);
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);

	/* The same game played in one go leaves the same log. */
	{
		const char *whole = walked("whole.sqlite");
		char sql[1024];
		sqlite3 *db = NULL;
		CHECK(sqlite3_open(file, &db) == SQLITE_OK);
		snprintf(sql, sizeof sql, "ATTACH '%s' AS whole", whole);
		CHECK(sqlite3_exec(db, sql, NULL, NULL, NULL) == SQLITE_OK);
		CHECK(ask(db, "SELECT count(*) FROM main.event") == ask(db, "SELECT count(*) FROM whole.event"));
		CHECK(ask(db, "SELECT count(*) FROM (SELECT seq, tick, actor, kind, entity, a, b, cause FROM main.event "
		              "EXCEPT SELECT seq, tick, actor, kind, entity, a, b, cause FROM whole.event)") == 0);
		CHECK(ask(db, "SELECT count(*) FROM (SELECT * FROM main.swimmer EXCEPT SELECT * FROM whole.swimmer)") == 0);
		sqlite3_close(db);
	}
}

static void a_tampered_file_does_not_pass(void)
{
	const char *file;
	char error[512] = "";

	/* A key that was pressed is gone from the log. */
	file = walked("no-key.sqlite");
	CHECK(slop_check(&trial_game, file, NULL) == 0);
	tamper(file, "DELETE FROM event WHERE seq = (SELECT min(seq) FROM event WHERE kind = 'left')");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	/* Nor is such a file played on. */
	CHECK(slop_open(&trial_game, file, "tests", "program", error, sizeof error) == NULL && strstr(error, "does not lead to a world"));

	/* A key more: the swimmer would have gone another way. */
	file = walked("one-more.sqlite");
	tamper(file, "UPDATE event SET kind = 'up' WHERE seq = 3");
	CHECK(slop_check(&trial_game, file, NULL) == 1);

	/* Something that the game wrote itself says something else. */
	file = walked("other-food.sqlite");
	tamper(file, "UPDATE event SET entity = 2 WHERE seq = (SELECT min(seq) FROM event WHERE kind = 'food.eaten')");
	CHECK(slop_check(&trial_game, file, NULL) == 1);

	/* The story has a line too many, and a line too few. */
	file = walked("more-story.sqlite");
	tamper(file, "INSERT INTO event (tick, kind, entity) VALUES (64, 'swimmer.home', 1)");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	file = walked("less-story.sqlite");
	tamper(file, "DELETE FROM event WHERE seq = (SELECT max(seq) FROM event)");
	CHECK(slop_check(&trial_game, file, NULL) == 1);

	/* The world is not where the log leads: a swimmer that was moved, some food that is back, a game that was made easier.
	 * That is so until a game has opened the file and taken these up as changes: see changes_while_no_game_runs(). */
	file = walked("moved.sqlite");
	tamper(file, "UPDATE swimmer SET x = 4");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	file = walked("food-back.sqlite");
	tamper(file, "UPDATE food SET state = 'adrift' WHERE id = 5");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	file = walked("easier.sqlite");
	tamper(file, "UPDATE tunable SET value = 1 WHERE name = 'hunger'");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	file = walked("later.sqlite");
	tamper(file, "UPDATE meta SET value = '70' WHERE key = 'tick'");
	CHECK(slop_check(&trial_game, file, NULL) == 1);

	/* What is no game of this kind is not opened at all. */
	file = walked("other-version.sqlite");
	tamper(file, "UPDATE meta SET value = '0123456789abcdef' WHERE key = 'digest'");
	CHECK(slop_check(&trial_game, file, NULL) == 2);
	CHECK(slop_open(&trial_game, file, "tests", "program", error, sizeof error) == NULL && strstr(error, "another version"));
	file = walked("other-game.sqlite");
	tamper(file, "UPDATE meta SET value = 'pond' WHERE key = 'game'");
	CHECK(slop_open(&trial_game, file, "tests", "program", error, sizeof error) == NULL && strstr(error, "a game of pond"));
	/* Nor a file with the tables that every game had before there was one for where a game was gone back to, nor one
	 * from before a game added anything to what is tuned by itself. */
	file = walked("older.sqlite");
	tamper(file, "PRAGMA user_version = 2");
	CHECK(slop_open(&trial_game, file, "tests", "program", error, sizeof error) == NULL
	      && strstr(error, "format 2, and this one writes format 4"));
	tamper(file, "PRAGMA user_version = 3");
	CHECK(slop_open(&trial_game, file, "tests", "program", error, sizeof error) == NULL
	      && strstr(error, "format 3, and this one writes format 4"));
	CHECK(slop_check(&trial_game, file, NULL) == 2);
	file = path("something-else.sqlite");
	forget(file);
	tamper(file, "CREATE TABLE notes (line TEXT)");
	CHECK(slop_open(&trial_game, file, "tests", "program", error, sizeof error) == NULL && strstr(error, "not a file of SlopBlaster's"));
	CHECK(slop_check(&trial_game, file, NULL) == 2);
	CHECK(slop_check(&trial_game, path("nowhere.sqlite"), NULL) == 2);
	CHECK(slop_open(&trial_game, NULL, "tests", "robot", error, sizeof error) == NULL && strstr(error, "robot"));
}

static void the_file_holds_its_own(void)
{
	/* What the tables refuse, whoever asks: a number that is none, a state that there is not, a line of no kind. */
	const char *file = walked("refuses.sqlite");
	sqlite3 *db = NULL;
	CHECK(sqlite3_open(file, &db) == SQLITE_OK);
	CHECK(sqlite3_exec(db, "UPDATE swimmer SET x = 'left a bit'", NULL, NULL, NULL) == SQLITE_CONSTRAINT);
	CHECK(sqlite3_exec(db, "UPDATE swimmer SET x = 4.5", NULL, NULL, NULL) == SQLITE_CONSTRAINT);
	CHECK(sqlite3_exec(db, "UPDATE swimmer SET eaten = -1", NULL, NULL, NULL) == SQLITE_CONSTRAINT);
	CHECK(sqlite3_exec(db, "UPDATE swimmer SET state = 'flying'", NULL, NULL, NULL) == SQLITE_CONSTRAINT);
	CHECK(sqlite3_exec(db, "UPDATE tunable SET value = 'plenty' WHERE name = 'breath'", NULL, NULL, NULL) == SQLITE_CONSTRAINT);
	CHECK(sqlite3_exec(db, "INSERT INTO event (tick, kind) VALUES (1, 'jump')", NULL, NULL, NULL) == SQLITE_CONSTRAINT);
	CHECK(sqlite3_exec(db, "INSERT INTO actor (name, kind) VALUES ('it', 'robot')", NULL, NULL, NULL) == SQLITE_CONSTRAINT);
	sqlite3_close(db);
	CHECK(slop_check(&trial_game, file, stderr) == 0);
}

static void monkeys(void)
{
	/* Players who press whatever comes to their mind, for a minute and a half each.  Nothing is ever in rock, the game ends
	 * in one of its ways or not at all, and what the file has of it is what its log leads to.  Every fourth of them has
	 * somebody at their side who changes the world on a whim, twice in a second: what can be tuned, the boxes, what
	 * has been eaten, whether the swimmer is alive, and whether the trap is back.  Three of the whims are not generous, and
	 * are refused every time: a thorn that stings as far as it is seen, a trap that is harder to get than it looks,
	 * and a swimmer that can be hurt in three quarters of what is seen of it, as it could before boxes had to be small. */
	static const char *const whims[] = {
		"UPDATE tunable SET value = 4 WHERE name = 'drift_every'",
		"UPDATE tunable SET value = 30 WHERE name = 'sink_every'",
		"UPDATE tunable SET value = 2 WHERE name = 'hunger'",
		"UPDATE box SET x = 7, y = 7, w = 2, h = 2 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'",
		"UPDATE box SET x = 2, y = 2, w = 12, h = 12 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'",
		"UPDATE box SET x = -16, y = -16, w = 48, h = 48 WHERE component = 'swimmer' AND kind = 'hit' AND state = 'swimming'",
		"UPDATE box SET x = 0, y = 0, w = 16, h = 16 WHERE component = 'swimmer' AND kind = 'hit' AND state = 'swimming'",
		"UPDATE box SET w = 16 WHERE component = 'thorn' AND kind = 'hit'",
		"UPDATE box SET x = 5, y = 5, w = 6, h = 6 WHERE component = 'trap' AND kind = 'hit' AND state = 'snapping'",
		"UPDATE box SET x = -8, y = -8, w = 32, h = 32 WHERE component = 'trap' AND kind = 'hurt' AND state = 'resting'",
		"UPDATE box SET x = 4, w = 8 WHERE component = 'trap' AND kind = 'hurt' AND state = 'resting'",
		"UPDATE trap SET state = 'resting' WHERE state = 'gone'",
		"UPDATE food SET state = 'adrift'",
		"UPDATE swimmer SET eaten = 0",
		"UPDATE swimmer SET state = 'swimming', air = sink"
	};
	const char *file = path("monkey.sqlite");
	unsigned long long seed = 2463534242ull;
	int ended[3] = { 0, 0, 0 }, refused = 0, granted = 0;
	for (int monkey = 0; monkey < 24; monkey++) {
		slop_run *r;
		if (monkey == 23) forget(file);
		r = open_game(monkey == 23 ? file : NULL);
		if (!r) { failures++; return; }
		for (int tick = 0; tick < 1800; tick++) {
			const char *broken;
			seed = seed * 6364136223846793005ull + 1442695040888963407ull;
			if ((seed >> 60) < 10) slop_send(r, TRIAL_LEFT + (int)((seed >> 33) % 4), 0, 0, 0);
			if (monkey % 4 == 3 && tick % 10 == 7) {
				if (sql(r, whims[(seed >> 40) % (sizeof whims / sizeof whims[0])], NULL, 0)) granted++;
				else refused++;
			}
			if (!slop_tick(r)) break;
			broken = trial_game.broken(slop_world(r));
			if (broken) {
				failures++;
				fprintf(stderr, "monkey %d, tick %d: %s\n", monkey, tick, broken);
				break;
			}
		}
		CHECK(!*slop_error(r));
		CHECK(world(r)->swimmer[0].eaten >= 0 && (world(r)->swimmer[0].eaten <= 5 || monkey % 4 == 3));
		CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM ungenerous") == 0);
		ended[trial_game.outcome(world(r))]++;
		CHECK(slop_close(r));
	}
	CHECK(ended[0] + ended[1] + ended[2] == 24 && ended[2] > 0);
	CHECK(granted > 500 && refused > 50);
	CHECK(slop_check(&trial_game, file, stderr) == 0);
	{
		sqlite3 *db = NULL;
		CHECK(sqlite3_open(file, &db) == SQLITE_OK);
		CHECK(ask(db, "SELECT count(*) FROM change") > 50);
		CHECK(ask(db, "SELECT count(*) FROM member JOIN actor ON actor.id = member.actor WHERE actor.name = 'tests'") == 2);
		sqlite3_close(db);
	}
}

static void boxes_are_generous(void)
{
	slop_run *r = open_game(NULL);
	char cells[24 * 12], said[400];
	const char *file;
	if (!r) { failures++; return; }
	/* A row that is on a side has a box for what is seen of it, and for each of its states one where it hits and one
	 * where it can be hurt, if it does and can at all.  Those of Trial are what its schema says. */
	CHECK(world(r)->nbox == TRIAL_BOXES && trial_game.cell == TRIAL_CELL && trial_game.boxes == trial_game.ntables - 1);
	CHECK(world(r)->box[TRIAL_BOX_SWIMMER_HURT + TRIAL_SWIMMER_SWIMMING].x == 6 && world(r)->box[TRIAL_BOX_SWIMMER_HURT + TRIAL_SWIMMER_SWIMMING].w == 4);
	CHECK(TRIAL_GRACE == 2 && 4 * TRIAL_HURT_IN == TRIAL_CELL && 8 * TRIAL_HIT_IN == TRIAL_CELL);
	CHECK(world(r)->box[TRIAL_BOX_SWIMMER_HURT + TRIAL_SWIMMER_STUNG].w == 0 && world(r)->box[TRIAL_BOX_SWIMMER_HIT + TRIAL_SWIMMER_HOME].w == 0);
	CHECK(world(r)->box[TRIAL_BOX_THORN_HIT + TRIAL_THORN_SINKING].x == 4 && world(r)->box[TRIAL_BOX_THORN_HIT + TRIAL_THORN_SINKING].h == 8);
	CHECK(world(r)->box[TRIAL_BOX_SWIMMER_HIT].w == 16 && world(r)->box[TRIAL_BOX_FOOD_HURT].w == 16 && world(r)->box[TRIAL_BOX_FOOD_BODY].w == 16);
	CHECK(trial_game.tables[6].hurt == TRIAL_BOX_SWIMMER_HURT && trial_game.tables[4].hurt == -1 && trial_game.tables[0].body == -1);
	CHECK(trial_game.tables[5].hit == TRIAL_BOX_TRAP_HIT && trial_game.tables[5].hurt == TRIAL_BOX_TRAP_HURT);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM ungenerous") == 0);
	slop_boxes(&trial_game, world(r), cells);
	CHECK(cells[1 * 24 + 3] == 'X' && cells[2 * 24 + 19] == 'o' && cells[5 * 24 + 7] == '!' && cells[10 * 24 + 3] == 'o');
	CHECK(cells[0] == ' ' && cells[1 * 24 + 4] == ' ' && cells[1 * 24 + 2] == ' ');
	CHECK(slop_close(r));
	{
		/* Two boxes have something in common or not: edges that meet do not, and a box that is none never does. */
		slop_box whole = { 1, 0, 0, 16, 16 }, small = { 2, 3, 3, 10, 10 }, none = { 3, 0, 0, 0, 16 }, wide = { 4, -16, 0, 48, 16 };
		CHECK(slop_touch(&whole, 5, 5, &small, 5, 5, 16) && !slop_touch(&whole, 5, 5, &small, 6, 5, 16));
		CHECK(!slop_touch(&whole, 5, 5, &whole, 6, 5, 16) && !slop_touch(&whole, 5, 5, &whole, 5, 6, 16));
		CHECK(slop_touch(&wide, 5, 5, &small, 6, 5, 16) && slop_touch(&wide, 5, 5, &small, 4, 5, 16) && !slop_touch(&wide, 5, 5, &small, 7, 5, 16));
		CHECK(!slop_touch(&none, 5, 5, &whole, 5, 5, 16) && !slop_touch(&whole, 5, 5, &none, 5, 5, 16) && !slop_touch(&wide, 5, 5, &small, 6, 6, 16));
		CHECK(slop_touch(&wide, 0, 0, &small, 0, 0, 16) && slop_touch(&small, 0, 0, &wide, 1, 0, 16));
	}

	/* The file sees to it that they stay generous, whoever asks.  What is against the player hits no further than it is
	 * seen to reach, with something to spare ... */
	file = walked("generous.sqlite");
	CHECK(try_from_outside(file, "UPDATE box SET x = 0, y = 0, w = 16, h = 16 WHERE component = 'thorn' AND kind = 'hit'", said, sizeof said) == SQLITE_CONSTRAINT
	      && strstr(said, "generous"));
	CHECK(try_from_outside(file, "UPDATE box SET x = 1 WHERE component = 'thorn' AND kind = 'hit' AND state = 'rising'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET x = 7 WHERE component = 'thorn' AND kind = 'hit'", NULL, 0) == SQLITE_CONSTRAINT);
	/* ... and in no more than half of what is seen of it, across and down.  A box that keeps 3 away from every edge, as
	 * a thorn's did before boxes had to be small, is too wide and too high by two parts, and one of 9 by one. */
	CHECK(try_from_outside(file, "UPDATE box SET x = 3, y = 3, w = 10, h = 10 WHERE component = 'thorn' AND kind = 'hit'", said, sizeof said) == SQLITE_CONSTRAINT
	      && strstr(said, "one in 2 where others hit"));
	CHECK(try_from_outside(file, "UPDATE box SET w = 9 WHERE component = 'thorn' AND kind = 'hit'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET h = 9 WHERE component = 'thorn' AND kind = 'hit' AND state = 'sinking'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET x = 2, y = 6, w = 8, h = 8 WHERE component = 'thorn' AND kind = 'hit'", NULL, 0) == SQLITE_OK);
	/* The player is hurt no nearer to an edge either, and in no more than a quarter of what is seen of them. */
	CHECK(try_from_outside(file, "UPDATE box SET x = 11 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET y = 1 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET x = 2, y = 2, w = 12, h = 12 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'", said, sizeof said) == SQLITE_CONSTRAINT
	      && strstr(said, "one part in 4 of it each way where the player can be hurt"));
	CHECK(try_from_outside(file, "UPDATE box SET w = 5 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET h = 5 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET x = 10 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'", NULL, 0) == SQLITE_OK);
	CHECK(try_from_outside(file, "UPDATE box SET x = 5, y = 5, w = 3, h = 3 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'", NULL, 0) == SQLITE_OK);
	CHECK(try_from_outside(file, "UPDATE box SET x = 2, y = 2, w = 12, h = 12 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'stung'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET x = 6, y = 6, w = 4, h = 4 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'stung'", NULL, 0) == SQLITE_OK);
	/* Where the player hits, and where what it is after can be got, is no less than what is seen. */
	CHECK(try_from_outside(file, "UPDATE box SET w = 15 WHERE component = 'swimmer' AND kind = 'hit' AND state = 'swimming'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET x = 1 WHERE component = 'food' AND kind = 'hurt' AND state = 'adrift'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET x = -8, y = -8, w = 32, h = 32 WHERE component = 'food' AND kind = 'hurt' AND state = 'adrift'", NULL, 0) == SQLITE_OK);
	/* A box that is none is generous wherever it is, which is the way to take a hit away. */
	CHECK(try_from_outside(file, "UPDATE box SET w = 0 WHERE component = 'swimmer' AND kind = 'hit' AND state = 'swimming'", NULL, 0) == SQLITE_OK);
	/* What is seen cannot get smaller than its boxes allow: not so small that a box would be too near its edge, and not
	 * so small that a box would be more than its share of it ... */
	CHECK(try_from_outside(file, "UPDATE box SET w = 8 WHERE component = 'thorn' AND kind = 'body'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET x = -2, w = 14 WHERE component = 'thorn' AND kind = 'body'", said, sizeof said) == SQLITE_CONSTRAINT
	      && strstr(said, "generous"));
	CHECK(try_from_outside(file, "UPDATE box SET w = 15 WHERE component = 'thorn' AND kind = 'body'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET h = 15 WHERE component = 'thorn' AND kind = 'body'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET x = 4, w = 12 WHERE component = 'food' AND kind = 'body'", NULL, 0) == SQLITE_OK);
	CHECK(try_from_outside(file, "UPDATE box SET x = -4, w = 24 WHERE component = 'thorn' AND kind = 'body'", NULL, 0) == SQLITE_OK);
	/* ... and the boxes are those of the game: none more, none less, and none of another row. */
	CHECK(try_from_outside(file, "DELETE FROM box WHERE id = 1", said, sizeof said) == SQLITE_CONSTRAINT && strstr(said, "0 wide"));
	CHECK(try_from_outside(file, "INSERT INTO box (component, state, kind, side, x, y, w, h) VALUES ('wall', '', 'hit', 'hazard', 4, 4, 8, 8)", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET side = 'target' WHERE component = 'thorn'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET state = 'home' WHERE id = 15", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET w = -1 WHERE id = 2", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE box SET x = 2.5 WHERE id = 15", NULL, 0) == SQLITE_CONSTRAINT);
	/* Nor is there more or less to tune than the game knows. */
	CHECK(try_from_outside(file, "DELETE FROM tunable WHERE name = 'breath'", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "INSERT INTO tunable (name, value, says) VALUES ('luck', 7, 'nothing')", NULL, 0) == SQLITE_CONSTRAINT);
	CHECK(try_from_outside(file, "UPDATE tunable SET name = 'gasp' WHERE name = 'breath'", NULL, 0) == SQLITE_CONSTRAINT);
	{
		sqlite3 *db = NULL;
		CHECK(sqlite3_open(file, &db) == SQLITE_OK);
		CHECK(ask(db, "SELECT count(*) FROM ungenerous") == 0 && ask(db, "SELECT count(*) FROM box") == TRIAL_BOXES);
		CHECK(ask(db, "SELECT count(*) FROM tunable") == 8);
		sqlite3_close(db);
	}
	/* A game takes up what was granted when it next opens the file, and then the log leads there. */
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	r = open_game(file);
	CHECK(r && slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);
}

/* Two boxes touch if they have a point in common, and only then.  That is what idris/Slop/Hit.idr says touching is, and
 * what it proves about boxes rests on it.  So what the game asks is held to it here, for every pair of small boxes
 * across and every pair down, by looking for the point. */
static void touching_is_a_point_in_common(void)
{
	enum { CELL = 3, EDGES = 5, WIDTHS = 4, CELLS = 3, WAYS = EDGES * WIDTHS * EDGES * WIDTHS * CELLS };
	static int64_t along[WAYS][5]; /* along one line: where the first begins and how long it is, the same of the second, and its cell */
	static bool common[WAYS];
	int ways = 0, wrong = 0;
	for (int a = -2; a < EDGES - 2; a++) for (int a_long = 0; a_long < WIDTHS; a_long++)
	for (int b = -2; b < EDGES - 2; b++) for (int b_long = 0; b_long < WIDTHS; b_long++)
	for (int b_cell = 0; b_cell < CELLS; b_cell++) {
		int64_t it[5] = { a, a_long, b, b_long, b_cell };
		/* The first is in cell 1. */
		for (int point = -CELL; point < (CELLS + 2) * CELL && !common[ways]; point++)
			common[ways] = point >= CELL + a && point < CELL + a + a_long
			               && point >= b_cell * CELL + b && point < b_cell * CELL + b + b_long;
		memcpy(along[ways++], it, sizeof it);
	}
	for (int across = 0; across < ways; across++) for (int down = 0; down < ways; down++) {
		slop_box first = { 0, along[across][0], along[down][0], along[across][1], along[down][1] };
		slop_box second = { 0, along[across][2], along[down][2], along[across][3], along[down][3] };
		bool touch = slop_touch(&first, 1, 1, &second, along[across][4], along[down][4], CELL);
		if (touch != (common[across] && common[down])) wrong++;
	}
	CHECK(ways == WAYS && wrong == 0);
}

static void boxes_decide_who_is_hit(void)
{
	slop_run *r = open_game(NULL);
	char said[400];
	if (!r) { failures++; return; }
	/* Without a box to be hurt in, a swimmer is not stung: the thorn gets to it, and stays with it. */
	CHECK(sql(r, "UPDATE box SET w = 0 WHERE component = 'swimmer' AND kind = 'hurt'", NULL, 0));
	play(r, "4r 13.");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING && world(r)->swimmer[0].x == 7 && world(r)->swimmer[0].y == 2 && world(r)->thorn[0].y == 2);
	play(r, "20.");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING && world(r)->thorn[0].y == 2);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind = 'sting'") == 0);
	/* With it back, it is. */
	CHECK(sql(r, "UPDATE box SET w = 4 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'", NULL, 0));
	play(r, ".");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_STUNG);
	/* Both are in the log, with what was there before, as changes of whoever plays here, who is a designer by that. */
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event JOIN box ON box.id = event.entity WHERE event.kind = 'box:w' "
	                          "AND box.component = 'swimmer' AND box.kind = 'hurt' AND box.state = 'swimming'") == 2);
	CHECK(ask(slop_sqlite(r), "SELECT a * 100 + b FROM event WHERE kind = 'box:w' AND tick = 1") == 4);
	CHECK(ask(slop_sqlite(r), "SELECT a * 100 + b FROM event WHERE kind = 'box:w' AND tick = 38") == 400);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM change WHERE actor = 'tests'") == 2);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM member WHERE actor = 1 AND role IN ('player', 'designer')") == 2);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM story JOIN box ON story.line = 'The w of box ' || box.id || ' is 0 now, and was 4.' "
	                          "WHERE story.tick = 1 AND box.component = 'swimmer' AND box.kind = 'hurt' AND box.state = 'swimming'") == 1);
	CHECK(slop_close(r));

	/* A swimmer that bites further than it is seen to reach eats food from the cell beside it. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "15r");
	CHECK(world(r)->swimmer[0].x == 18 && world(r)->swimmer[0].y == 2 && world(r)->swimmer[0].eaten == 0 && world(r)->food[0].x == 19);
	CHECK(sql(r, "UPDATE box SET x = -16, w = 48 WHERE component = 'swimmer' AND kind = 'hit' AND state = 'swimming'", NULL, 0));
	play(r, ".");
	CHECK(world(r)->swimmer[0].eaten == 1 && world(r)->food[0].state == TRIAL_FOOD_EATEN && world(r)->swimmer[0].x == 18);
	/* A statement that would make a box mean is refused, in so many words, and the game goes on. */
	CHECK(!sql(r, "UPDATE box SET w = 16 WHERE component = 'thorn' AND kind = 'hit'", said, sizeof said) && strstr(said, "generous"));
	play(r, ".");
	CHECK(world(r)->box[TRIAL_BOX_THORN_HIT].w == 8 && !*slop_error(r));
	CHECK(slop_close(r));
}

static void a_trap(void)
{
	/* The one that is against the swimmer and can be got back at.  It sits on its ledge in front of a notch in the rock
	 * that has the first food in it, so there is no way to that food but through the cell of the trap.  It snaps for
	 * five seconds, and then rests for five, and so on.  While it snaps it cannot be got, and a swimmer beside it is
	 * safe.  One that swims into it is nipped, once, which costs it ten seconds of air, and has the food all the same.
	 * The trap holds on until it is its time to rest, and then the swimmer is beside a resting trap, which is the end of
	 * the trap. */
	const char *file = path("nipped.sqlite");
	slop_run *r;
	char cells[24 * 12], said[400];
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	CHECK(world(r)->ntrap == 1 && world(r)->trap[0].x == 18 && world(r)->trap[0].y == 2);
	CHECK(world(r)->trap[0].state == TRIAL_TRAP_SNAPPING && world(r)->trap[0].next == 100);
	CHECK(world(r)->food[0].x == 19 && world(r)->food[0].y == 2 && world(r)->tune.hunger == world(r)->nfood);
	slop_letters(&trial_game, world(r), cells);
	CHECK(cells[2 * 24 + 18] == 'W' && cells[2 * 24 + 19] == '*');
	CHECK(cells[1 * 24 + 19] == '#' && cells[2 * 24 + 20] == '#' && cells[3 * 24 + 19] == '#');
	CHECK(world(r)->box[TRIAL_BOX_TRAP_HIT + TRIAL_TRAP_RESTING].w == 0 && world(r)->box[TRIAL_BOX_TRAP_HIT + TRIAL_TRAP_SNAPPING].w == 8);
	CHECK(world(r)->box[TRIAL_BOX_TRAP_HURT + TRIAL_TRAP_RESTING].x == -4 && world(r)->box[TRIAL_BOX_TRAP_HURT + TRIAL_TRAP_RESTING].w == 24);
	CHECK(world(r)->box[TRIAL_BOX_TRAP_HURT + TRIAL_TRAP_SNAPPING].w == 0 && world(r)->box[TRIAL_BOX_TRAP_HURT + TRIAL_TRAP_GONE].w == 0);
	play(r, "14r");
	CHECK(world(r)->swimmer[0].x == 17 && world(r)->swimmer[0].y == 2 && world(r)->trap[0].state == TRIAL_TRAP_SNAPPING && world(r)->swimmer[0].air == 0);
	play(r, "r");
	CHECK(world(r)->swimmer[0].x == 18 && world(r)->trap[0].state == TRIAL_TRAP_NIPPING && world(r)->swimmer[0].air == -200);
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING && trial_game.outcome(world(r)) == 0);
	trial_game.status(world(r), said, sizeof said);
	CHECK(!strcmp(said, "air 19  food 0"));
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM story WHERE line = 'A trap nips the swimmer.' AND tick = 15") == 1);
	play(r, "r");
	CHECK(world(r)->swimmer[0].x == 19 && world(r)->swimmer[0].eaten == 1 && world(r)->trap[0].state == TRIAL_TRAP_NIPPING);
	play(r, "40.");
	CHECK(world(r)->trap[0].state == TRIAL_TRAP_NIPPING && world(r)->swimmer[0].air == -200);
	play(r, "43.");
	CHECK(slop_now(r) == 99 && world(r)->trap[0].state == TRIAL_TRAP_NIPPING && world(r)->trap[0].next == 100);
	play(r, ".");
	CHECK(world(r)->trap[0].state == TRIAL_TRAP_GONE && world(r)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM story WHERE line = 'A trap is gone.' AND tick = 100") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind IN ('nip', 'nipped')") == 2);
	CHECK(sql(r, "SELECT group_concat(kind, ' ') FROM (SELECT kind FROM event WHERE kind LIKE 'trap.%' ORDER BY seq)", NULL, 0)
	      && !strcmp(answer, "trap.nipping trap.resting trap.gone"));
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event AS e JOIN event AS c ON c.seq = e.cause "
	                          "WHERE e.kind = 'trap.gone' AND c.kind = 'chase' AND c.entity = 1") == 1);
	/* It is gone for good, and behind the food there is rock. */
	play(r, "r 200.");
	CHECK(world(r)->swimmer[0].x == 19 && world(r)->trap[0].state == TRIAL_TRAP_GONE && world(r)->swimmer[0].air == -200);
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);

	/* A swimmer that would rather not be nipped waits beside the trap until it rests, which costs it less.  A trap that
	 * rests does not nip, and a swimmer that gets to it chases it off: from the cell beside it, as it can be got a little
	 * beyond what is seen of it. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "14r 85.");
	CHECK(slop_now(r) == 99 && world(r)->swimmer[0].x == 17 && world(r)->trap[0].state == TRIAL_TRAP_SNAPPING);
	play(r, ".");
	CHECK(world(r)->trap[0].state == TRIAL_TRAP_GONE && world(r)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING && world(r)->swimmer[0].air == 0);
	play(r, "2r");
	CHECK(world(r)->swimmer[0].x == 19 && world(r)->swimmer[0].eaten == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind IN ('nip', 'nipped')") == 0);
	CHECK(slop_close(r));
	/* A trap that nobody comes near rests when it is its time, and snaps again when it is. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "13r 87.");
	CHECK(slop_now(r) == 100 && world(r)->swimmer[0].x == 16 && world(r)->trap[0].state == TRIAL_TRAP_RESTING && world(r)->trap[0].next == 200);
	play(r, "100.");
	CHECK(world(r)->trap[0].state == TRIAL_TRAP_SNAPPING && world(r)->trap[0].next == 300);
	play(r, "100. r");
	CHECK(slop_now(r) == 301 && world(r)->swimmer[0].x == 17 && world(r)->trap[0].state == TRIAL_TRAP_GONE);
	CHECK(slop_close(r));

	/* Its boxes can be changed while the game runs, like the others.  Without one to nip with, it does not. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	CHECK(sql(r, "UPDATE box SET w = 0 WHERE component = 'trap' AND kind = 'hit'", NULL, 0));
	play(r, "15r 20.");
	CHECK(world(r)->swimmer[0].x == 18 && world(r)->trap[0].state == TRIAL_TRAP_SNAPPING && world(r)->swimmer[0].air == 0);
	CHECK(slop_close(r));
	/* A box alone does not make a trap nip, nor have it chased off: the rules ask what it is doing as well.  One that
	 * rests is given a box to nip with, and none to be got in, and a swimmer in its cell is left alone. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	CHECK(sql(r, "UPDATE box SET x = 4, y = 4, w = 8, h = 8 WHERE component = 'trap' AND kind = 'hit' AND state = 'resting'", NULL, 0));
	CHECK(sql(r, "UPDATE box SET w = 0 WHERE component = 'trap' AND kind = 'hurt' AND state = 'resting'", NULL, 0));
	play(r, "13r 87. 2r 10.");
	CHECK(world(r)->swimmer[0].x == 18 && world(r)->trap[0].state == TRIAL_TRAP_RESTING && world(r)->swimmer[0].air == 0);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind IN ('nip', 'nipped', 'chase')") == 0);
	CHECK(slop_close(r));
	/* And one that snaps is given a box to be got in, and a swimmer beside it does not get it. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	CHECK(sql(r, "UPDATE box SET x = -4, y = -4, w = 24, h = 24 WHERE component = 'trap' AND kind = 'hurt' AND state = 'snapping'", NULL, 0));
	play(r, "14r 5.");
	CHECK(world(r)->swimmer[0].x == 17 && world(r)->trap[0].state == TRIAL_TRAP_SNAPPING && world(r)->swimmer[0].air == 0);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind IN ('nip', 'nipped', 'chase')") == 0);
	CHECK(slop_close(r));
	/* With more around it to be got in, it is chased off from two cells away. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	CHECK(sql(r, "UPDATE box SET x = -24, y = -24, w = 64, h = 64 WHERE component = 'trap' AND kind = 'hurt' AND state = 'resting'", NULL, 0));
	play(r, "12r 88.");
	CHECK(slop_now(r) == 100 && world(r)->swimmer[0].x == 15 && world(r)->trap[0].state == TRIAL_TRAP_RESTING);
	play(r, "r");
	CHECK(world(r)->swimmer[0].x == 16 && world(r)->trap[0].state == TRIAL_TRAP_GONE);
	/* What would not be generous is refused for an enemy as for the others: one that nips beyond what is seen of it, or
	 * too near its edge, or in more than half of it, and one that is harder to get than it looks. */
	CHECK(!sql(r, "UPDATE box SET x = 0, y = 0, w = 16, h = 16 WHERE component = 'trap' AND kind = 'hit' AND state = 'snapping'", said, sizeof said)
	      && strstr(said, "generous"));
	CHECK(!sql(r, "UPDATE box SET x = 1 WHERE component = 'trap' AND kind = 'hit' AND state = 'snapping'", said, sizeof said) && strstr(said, "generous"));
	CHECK(!sql(r, "UPDATE box SET x = 3, y = 3, w = 10, h = 10 WHERE component = 'trap' AND kind = 'hit' AND state = 'snapping'", said, sizeof said)
	      && strstr(said, "generous"));
	CHECK(!sql(r, "UPDATE box SET x = 2, w = 12 WHERE component = 'trap' AND kind = 'hurt' AND state = 'resting'", said, sizeof said)
	      && strstr(said, "generous"));
	CHECK(sql(r, "UPDATE box SET x = 5, y = 5, w = 6, h = 6 WHERE component = 'trap' AND kind = 'hit' AND state = 'snapping'", NULL, 0));
	CHECK(sql(r, "UPDATE box SET x = 0, y = 0, w = 16, h = 16 WHERE component = 'trap' AND kind = 'hurt' AND state = 'resting'", NULL, 0));
	play(r, ".");
	CHECK(world(r)->box[TRIAL_BOX_TRAP_HIT + TRIAL_TRAP_SNAPPING].w == 6 && world(r)->box[TRIAL_BOX_TRAP_HURT + TRIAL_TRAP_RESTING].w == 16);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM ungenerous") == 0 && !*slop_error(r));
	CHECK(slop_close(r));
}

/* A line for every way in which two rows can meet as the file's view "meeting" has them, each held to what the game
 * itself asks about two boxes, which is slop_touch: for every way in which the two rows can lie to each other.  In
 * parts, as if a row could be anywhere, the hit counts just where the view says that the rows are near enough, and
 * what is seen of the two meets just where it says that.  And in cells, as rows are, the hit counts in just the cells
 * that the view names, which are as many as it says.  How many lines there were. */
static int meetings_held(slop_run *r)
{
	enum { PARTS = 100, CELLS = 6 };
	sqlite3_stmt *st = NULL;
	int rows = 0;
	if (sqlite3_prepare_v2(slop_sqlite(r), "SELECT hit_box, hurt_box, from_left, from_above, from_right, from_below, "
	                                        "cells_left, cells_above, cells_right, cells_below, cells, "
	                                        "seen_left, seen_above, seen_right, seen_below, "
	                                        "(SELECT id FROM box WHERE component = meeting.hitter AND kind = 'body'), "
	                                        "(SELECT id FROM box WHERE component = meeting.hurt AND kind = 'body') FROM meeting", -1, &st, NULL) != SQLITE_OK) {
		failures++;
		fprintf(stderr, "meeting: %s\n", sqlite3_errmsg(slop_sqlite(r)));
		return 0;
	}
	while (sqlite3_step(st) == SQLITE_ROW) {
		const slop_box *hit = &world(r)->box[sqlite3_column_int(st, 0) - 1], *hurt = &world(r)->box[sqlite3_column_int(st, 1) - 1];
		const slop_box *mine = &world(r)->box[sqlite3_column_int(st, 15) - 1], *theirs = &world(r)->box[sqlite3_column_int(st, 16) - 1];
		int64_t from[4], cells[4], seen[4], counted = 0;
		int wrong = 0;
		for (int way = 0; way < 4; way++)
			from[way] = sqlite3_column_int64(st, 2 + way), cells[way] = sqlite3_column_int64(st, 6 + way), seen[way] = sqlite3_column_int64(st, 11 + way);
		/* The row that is hurt is so far to the right of the row that hits, and so far below it: less than nothing is to
		 * the left of it, and above. */
		for (int across = -PARTS; across <= PARTS; across++) for (int down = -PARTS; down <= PARTS; down++) {
			if (slop_touch(hit, 0, 0, hurt, across, down, 1) != (-from[0] < across && across < from[2] && -from[1] < down && down < from[3])) wrong++;
			if (slop_touch(mine, 0, 0, theirs, across, down, 1) != (-seen[0] < across && across < seen[2] && -seen[1] < down && down < seen[3])) wrong++;
		}
		for (int across = -CELLS; across <= CELLS; across++) for (int down = -CELLS; down <= CELLS; down++) {
			bool touch = slop_touch(hit, 0, 0, hurt, across, down, TRIAL_CELL);
			if (touch != (-cells[0] <= across && across <= cells[2] && -cells[1] <= down && down <= cells[3])) wrong++;
			if (touch) counted++;
		}
		CHECK(wrong == 0 && counted == sqlite3_column_int64(st, 10));
		CHECK(hit->id == sqlite3_column_int(st, 0) && hurt->id == sqlite3_column_int(st, 1) && hit->w > 0 && hurt->w > 0);
		rows++;
	}
	sqlite3_finalize(st);
	return rows;
}

static void what_the_boxes_come_to(void)
{
	/* What a choice of boxes does when the game runs is in the file, as numbers and as a sentence, for every rule about
	 * a hit and every pair of states in which both rows have a box.  As Trial begins those are six: a thorn that
	 * rises or sinks and a swimmer, a swimmer and food, a swimmer and the goal, a trap that snaps and a swimmer, and a swimmer and
	 * a trap that rests. */
	slop_run *r = open_game(NULL);
	char said[400];
	if (!r) { failures++; return; }
	CHECK(ask(slop_sqlite(r), "SELECT count(*) * 100 + max(id) FROM hit_rule") == 505 && meetings_held(r) == 6);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM near") == 6 && ask(slop_sqlite(r), "SELECT count(DISTINCT rule) FROM meeting") == 5);
	/* A swimmer is stung and nipped only where the two are well inside each other: nearer than 6 parts of the 16 at which
	 * what is seen of them meets, which on the grid is the same cell.  And it gets a trap that rests from 20 parts
	 * away to the left or to the right, and from no further up or down than the two are seen to meet.  On the grid
	 * that is the cell of the trap and the one on either side of it, and not the ones above it or at its corners. */
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE rule IN ('sting', 'nip') AND from_left = 6 AND from_above = 6 AND from_right = 6 "
	                          "AND from_below = 6 AND seen_left = 16 AND seen_below = 16 AND cells_left = 0 AND cells_below = 0 AND cells = 1") == 3);
	CHECK(ask(slop_sqlite(r), "SELECT from_left * 1000000 + from_above * 10000 + from_right * 100 + from_below FROM meeting WHERE rule = 'chase'") == 20162016);
	CHECK(ask(slop_sqlite(r), "SELECT seen_left * 1000000 + seen_above * 10000 + seen_right * 100 + seen_below FROM meeting WHERE rule = 'chase'") == 16161616);
	CHECK(ask(slop_sqlite(r), "SELECT cells_left * 10000 + cells_above * 1000 + cells_right * 100 + cells_below * 10 + cells FROM meeting WHERE rule = 'chase'") == 10103);
	CHECK(world(r)->box[TRIAL_BOX_TRAP_HURT + TRIAL_TRAP_RESTING].x == -4 && world(r)->box[TRIAL_BOX_TRAP_HURT + TRIAL_TRAP_RESTING].y == 0);
	CHECK(world(r)->box[TRIAL_BOX_TRAP_HURT + TRIAL_TRAP_RESTING].w == 24 && world(r)->box[TRIAL_BOX_TRAP_HURT + TRIAL_TRAP_RESTING].h == 16);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE rule IN ('eat', 'welcome') AND from_right = 16 AND cells = 1") == 2);
	CHECK(sql(r, "SELECT says FROM meeting WHERE rule = 'nip'", NULL, 0) && answers == 1
	      && !strncmp(answer, "nip, trap snapping and swimmer swimming: the trap hits in 8 x 8 of the 16 x 16 that is seen of it, and the swimmer can be hurt in 4 x 4 of 16 x 16.", 140));
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE rule = 'nip' AND says LIKE '%. It counts when the swimmer is nearer than 6 parts to the left "
	                          "of the trap, 6 above, 6 to the right and 6 below, where what is seen of them meets at 16, 16, 16 and 16. "
	                          "On the grid that is the same cell and no other.'") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE rule = 'chase' AND says LIKE 'chase, swimmer swimming and trap resting: the swimmer hits in "
	                          "16 x 16 of the 16 x 16 that is seen of it, and the trap can be hurt in 24 x 16 of 16 x 16. It counts when the trap is "
	                          "nearer than 20 parts to the left of the swimmer, 16 above, 20 to the right and 16 below, where what is seen of them meets "
	                          "at 16, 16, 16 and 16. On the grid that is 3 cells: as far as 1 to the left, 0 above, 1 to the right and 0 below.'") == 1);
	CHECK(slop_close(r));

	/* And that is what the game does.  The trap is at 18 and 2, and rests from tick 100.  A swimmer that is put past
	 * its corner, or above it, has not got to it, and nor has one that is two cells to its left.  Before the trap's
	 * box was cut back to its sides the first two had: the view said nine cells then, which is how that was seen.  A
	 * swimmer that is put beside it has. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	CHECK(sql(r, "UPDATE swimmer SET sink = 100000", NULL, 0));
	play(r, "100.");
	CHECK(slop_now(r) == 100 && world(r)->trap[0].x == 18 && world(r)->trap[0].y == 2 && world(r)->trap[0].state == TRIAL_TRAP_RESTING);
	CHECK(sql(r, "UPDATE swimmer SET x = 17, y = 1", NULL, 0));
	play(r, "2.");
	CHECK(world(r)->swimmer[0].x == 17 && world(r)->swimmer[0].y == 1 && world(r)->trap[0].state == TRIAL_TRAP_RESTING);
	CHECK(sql(r, "UPDATE swimmer SET x = 18, y = 1", NULL, 0));
	play(r, "2.");
	CHECK(world(r)->swimmer[0].x == 18 && world(r)->swimmer[0].y == 1 && world(r)->trap[0].state == TRIAL_TRAP_RESTING);
	CHECK(sql(r, "UPDATE swimmer SET x = 16, y = 2", NULL, 0));
	play(r, "2.");
	CHECK(world(r)->swimmer[0].x == 16 && world(r)->swimmer[0].y == 2 && world(r)->trap[0].state == TRIAL_TRAP_RESTING);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind = 'chase'") == 0);
	CHECK(sql(r, "UPDATE swimmer SET x = 17, y = 2", NULL, 0));
	play(r, ".");
	CHECK(world(r)->swimmer[0].x == 17 && world(r)->swimmer[0].y == 2 && world(r)->trap[0].state == TRIAL_TRAP_GONE);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind = 'chase'") == 1 && !*slop_error(r) && slop_close(r));
	/* From the other side it is the same, where the first food is. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	CHECK(sql(r, "UPDATE swimmer SET sink = 100000", NULL, 0));
	play(r, "100.");
	CHECK(sql(r, "UPDATE swimmer SET x = 19, y = 2", NULL, 0));
	play(r, ".");
	CHECK(world(r)->swimmer[0].x == 19 && world(r)->swimmer[0].eaten == 1 && world(r)->trap[0].state == TRIAL_TRAP_GONE && !*slop_error(r));
	CHECK(slop_close(r));
	/* And as somebody plays it: a swimmer waits beside the trap while it snaps, swims up a tick before it rests, and then
	 * over it, and the trap stays.  Then somebody decides that it is to be got from as far above and below as from
	 * its sides.  The view says that this is nine cells, the ones at its corners as well, and with the next tick the
	 * swimmer above it has got to it. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "14r 84. u 2.");
	CHECK(slop_now(r) == 101 && world(r)->swimmer[0].x == 17 && world(r)->swimmer[0].y == 1 && world(r)->trap[0].state == TRIAL_TRAP_RESTING);
	play(r, "r");
	CHECK(slop_now(r) == 102 && world(r)->swimmer[0].x == 18 && world(r)->swimmer[0].y == 1 && world(r)->trap[0].state == TRIAL_TRAP_RESTING);
	CHECK(sql(r, "UPDATE box SET y = -4, h = 24 WHERE component = 'trap' AND kind = 'hurt' AND state = 'resting'", NULL, 0));
	CHECK(ask(slop_sqlite(r), "SELECT cells_left * 10000 + cells_above * 1000 + cells_right * 100 + cells_below * 10 + cells FROM meeting WHERE rule = 'chase'") == 11119);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE rule = 'chase' AND says LIKE '%the trap can be hurt in 24 x 24 of 16 x 16. It counts when "
	                          "the trap is nearer than 20 parts to the left of the swimmer, 20 above, 20 to the right and 20 below, where what is seen "
	                          "of them meets at 16, 16, 16 and 16. On the grid that is 9 cells: as far as 1 to the left, 1 above, 1 to the right and "
	                          "1 below.'") == 1);
	CHECK(world(r)->trap[0].state == TRIAL_TRAP_RESTING);
	play(r, ".");
	CHECK(slop_now(r) == 103 && world(r)->swimmer[0].x == 18 && world(r)->swimmer[0].y == 1 && world(r)->trap[0].state == TRIAL_TRAP_GONE);
	CHECK(meetings_held(r) == 6 && !*slop_error(r) && slop_close(r));
	r = open_game(NULL);
	if (!r) { failures++; return; }

	/* It follows the boxes.  Somebody decides that a trap is to be got only where it is seen, and no further: then
	 * the file says that this is the trap's own cell, and that is what the game does.  A swimmer that waits beside the
	 * trap until it rests has not chased it off, and one that swims into it has. */
	CHECK(sql(r, "UPDATE box SET x = 0, y = 0, w = 16, h = 16 WHERE component = 'trap' AND kind = 'hurt' AND state = 'resting'", NULL, 0));
	play(r, "14r 86.");
	CHECK(slop_now(r) == 100 && world(r)->swimmer[0].x == 17 && world(r)->trap[0].state == TRIAL_TRAP_RESTING);
	CHECK(meetings_held(r) == 6 && ask(slop_sqlite(r), "SELECT from_left * 100 + cells FROM meeting WHERE rule = 'chase'") == 1601);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE rule = 'chase' AND says LIKE '%On the grid that is the same cell and no other.'") == 1);
	play(r, "r");
	CHECK(world(r)->swimmer[0].x == 18 && world(r)->trap[0].state == TRIAL_TRAP_GONE);
	CHECK(slop_close(r));

	/* A bite that reaches two cells to the right, and no further to the left than the swimmer is seen, is three cells of
	 * the grid, and the food behind the trap is eaten from the cell in front of it. */
	r = open_game(NULL);
	if (!r) { failures++; return; }
	play(r, "14r");
	CHECK(sql(r, "UPDATE box SET x = 0, y = 0, w = 48, h = 16 WHERE component = 'swimmer' AND kind = 'hit' AND state = 'swimming'", NULL, 0));
	play(r, ".");
	CHECK(world(r)->swimmer[0].x == 17 && world(r)->swimmer[0].eaten == 1 && world(r)->food[0].state == TRIAL_FOOD_EATEN);
	CHECK(meetings_held(r) == 6);
	CHECK(ask(slop_sqlite(r), "SELECT from_left * 1000000 + from_right * 10000 + cells_left * 1000 + cells_right * 100 + cells FROM meeting WHERE rule = 'eat'") == 16480203);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE rule = 'eat' AND says LIKE '%On the grid that is 3 cells: as far as 0 to the left, "
	                          "0 above, 2 to the right and 0 below.'") == 1);
	/* A trap that can be got from two cells away, which with that bite is four to the right, a swimmer that can be hurt in
	 * less, and not as wide as high, a thorn of which more is seen across, a goal of which less is seen, and a
	 * swimmer that cannot be hurt at all, which is three ways less for two rows to meet.  What the file refuses changes
	 * nothing. */
	CHECK(sql(r, "UPDATE box SET x = -24, y = -24, w = 64, h = 64 WHERE component = 'trap' AND kind = 'hurt' AND state = 'resting'", NULL, 0));
	CHECK(sql(r, "UPDATE box SET x = 7, y = 9, w = 2, h = 3 WHERE component = 'swimmer' AND kind = 'hurt' AND state = 'swimming'", NULL, 0));
	CHECK(sql(r, "UPDATE box SET x = -4, w = 24 WHERE component = 'thorn' AND kind = 'body'", NULL, 0));
	CHECK(sql(r, "UPDATE box SET x = 4, y = 3, w = 12, h = 13 WHERE component = 'goal' AND kind = 'body'", NULL, 0));
	CHECK(!sql(r, "UPDATE box SET x = 2, y = 2, w = 12, h = 12 WHERE component = 'thorn' AND kind = 'hit'", said, sizeof said) && strstr(said, "generous"));
	play(r, ".");
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE rule = 'sting' AND says LIKE 'sting, thorn % and swimmer swimming: the thorn hits in 8 x 8 of "
	                          "the 24 x 16 that is seen of it, and the swimmer can be hurt in 2 x 3 of 16 x 16. It counts when the swimmer is nearer than 5 parts "
	                          "to the left of the thorn, 8 above, 5 to the right and 3 below, where what is seen of them meets at 20, 16, 20 and 16. "
	                          "On the grid that is the same cell and no other.'") == 2);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE rule = 'eat' AND says LIKE 'eat, swimmer swimming and food adrift: the swimmer hits in 48 x 16 of "
	                          "the 16 x 16 that is seen of it, and the food can be hurt in 16 x 16 of 16 x 16. %'") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT seen_left * 1000000 + seen_above * 10000 + seen_right * 100 + seen_below FROM meeting WHERE rule = 'welcome'") == 16161213);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE rule = 'welcome' AND says LIKE '%and the goal can be hurt in 16 x 16 of 12 x 13. %'") == 1);
	CHECK(meetings_held(r) == 6 && ask(slop_sqlite(r), "SELECT cells_left * 100000 + cells_right * 10000 + cells FROM meeting WHERE rule = 'chase'") == 240035);
	CHECK(ask(slop_sqlite(r), "SELECT from_left * 1000000 + from_above * 10000 + from_right * 100 + from_below FROM meeting WHERE rule = 'nip'") == 5080503);
	CHECK(sql(r, "UPDATE box SET w = 0 WHERE component = 'swimmer' AND kind = 'hurt'", NULL, 0));
	play(r, ".");
	CHECK(meetings_held(r) == 3 && ask(slop_sqlite(r), "SELECT count(*) FROM meeting WHERE hurt = 'swimmer'") == 0);
	CHECK(!*slop_error(r) && slop_close(r));
}

static void statements_of_sql(void)
{
	slop_run *r = open_game(NULL);
	char said[400];
	if (!r) { failures++; return; }
	/* One can ask anything ... */
	CHECK(sql(r, "SELECT count(*) FROM wall", NULL, 0) && answers == 1 && atoll(answer) == world(r)->nwall);
	CHECK(sql(r, "SELECT name FROM tunable ORDER BY name", NULL, 0) && answers == 8 && !strcmp(answer, "snap_every"));
	CHECK(sql(r, "SELECT kind FROM event", NULL, 0) && answers == 0 && sql(r, "SELECT tick FROM retry", NULL, 0) && answers == 0);
	/* ... and change the world, and nothing else: not the log, not where the game was gone back to, not who is who, not
	 * what the tables are. */
	CHECK(!sql(r, "DELETE FROM event", said, sizeof said) && strstr(said, "not to be changed from here"));
	CHECK(!sql(r, "INSERT INTO retry (tick, played) VALUES (0, 0)", said, sizeof said) && strstr(said, "not to be changed from here"));
	CHECK(!sql(r, "UPDATE meta SET value = '9' WHERE key = 'tick'", NULL, 0));
	CHECK(!sql(r, "INSERT INTO actor (name, kind) VALUES ('me', 'person')", NULL, 0));
	CHECK(!sql(r, "DROP TABLE swimmer", NULL, 0) && !sql(r, "CREATE TABLE more (x)", NULL, 0) && !sql(r, "PRAGMA user_version = 7", NULL, 0));
	CHECK(!sql(r, "UPDATE swimmer SET x = 4; UPDATE swimmer SET y = 4", said, sizeof said) && strstr(said, "one statement"));
	CHECK(!sql(r, "UPDATE swimmer SET x = 'left a bit'", NULL, 0) && !sql(r, "UPDATE swimmers SET x = 4", NULL, 0) && !sql(r, "", NULL, 0));
	play(r, "2.");
	CHECK(world(r)->swimmer[0].x == 3 && ask(slop_sqlite(r), "SELECT count(*) FROM event") == 0 && !*slop_error(r));
	/* A change is the world's with the next tick. */
	CHECK(sql(r, "UPDATE swimmer SET x = 10, y = 4 WHERE id = 1", NULL, 0));
	CHECK(world(r)->swimmer[0].x == 3);
	play(r, ".");
	CHECK(world(r)->swimmer[0].x == 10 && world(r)->swimmer[0].y == 4);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE tick = 3 AND kind IN ('swimmer:x', 'swimmer:y') AND actor = 1") == 2);
	CHECK(ask(slop_sqlite(r), "SELECT a * 100 + b FROM event WHERE kind = 'swimmer:x'") == 1003);
	CHECK(slop_close(r));
}

static void the_world_is_changed_from_outside(void)
{
	const char *file = path("changed.sqlite");
	slop_run *r;
	sqlite3 *db;
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	db = slop_sqlite(r);
	play(r, "3.");
	/* Somebody moves the swimmer with another program while the game runs.  The game takes it up before its next tick. */
	tamper(file, "UPDATE swimmer SET x = 10 WHERE id = 1");
	CHECK(world(r)->swimmer[0].x == 3);
	play(r, ".");
	CHECK(world(r)->swimmer[0].x == 10 && slop_now(r) == 4);
	CHECK(ask(db, "SELECT count(*) FROM event WHERE kind = 'swimmer:x' AND tick = 4 AND entity = 1 AND a = 10 AND b = 3") == 1);
	/* It is put down to whoever the file says changes it from outside, who is a designer by that. */
	CHECK(ask(db, "SELECT count(*) FROM change WHERE actor = 'sql' AND now = 10 AND was = 3") == 1);
	CHECK(ask(db, "SELECT count(*) FROM actor WHERE name = 'sql' AND kind = 'program'") == 1);
	CHECK(ask(db, "SELECT count(*) FROM member JOIN actor ON actor.id = member.actor WHERE name = 'sql' AND role = 'designer'") == 1);
	/* What can be tuned is tuned ... */
	tamper(file, "UPDATE tunable SET value = 1 WHERE name = 'hunger'");
	play(r, ".");
	CHECK(world(r)->tune.hunger == 1 && ask(db, "SELECT a * 10 + b FROM event WHERE kind = 'tune:hunger' AND tick = 5") == 15);
	/* ... a row gets to a state by somebody's hand, which the log tells from the game's ... */
	tamper(file, "UPDATE food SET state = 'eaten' WHERE id = 1");
	play(r, ".");
	CHECK(world(r)->food[0].state == TRIAL_FOOD_EATEN && world(r)->swimmer[0].eaten == 0);
	CHECK(ask(db, "SELECT count(*) FROM event WHERE kind = 'food.eaten' AND entity = 1 AND actor IS NOT NULL AND tick = 6") == 1);
	/* ... and rows come and go.  A new one is in the first of its states, and has what its table gives every row. */
	tamper(file, "INSERT INTO thorn (x, y) VALUES (5, 5)");
	tamper(file, "DELETE FROM food WHERE id = 2");
	play(r, ".");
	CHECK(world(r)->nthorn == 4 && world(r)->thorn[3].id == 4 && world(r)->thorn[3].x == 5 && world(r)->thorn[3].state == TRIAL_THORN_RISING);
	CHECK(world(r)->nfood == 4 && world(r)->food[1].id == 3);
	CHECK(ask(db, "SELECT count(*) FROM event WHERE tick = 7 AND kind IN ('thorn+', 'thorn:x', 'thorn:y', 'food-') AND actor IS NOT NULL") == 4);
	CHECK(ask(db, "SELECT count(*) FROM story WHERE line IN ('There is a new thorn, 4.', 'Food 2 is gone.')") == 2);
	/* The new thorn is one like the others: it has moved in its first tick. */
	CHECK(world(r)->thorn[3].y == 4 && world(r)->thorn[3].next == 15);
	/* Whoever says who they are is who has done it. */
	tamper(file, "UPDATE meta SET value = 'tom' WHERE key = 'designer'; UPDATE thorn SET x = 6 WHERE id = 4");
	play(r, ".");
	CHECK(world(r)->thorn[3].x == 6 && ask(db, "SELECT count(*) FROM change WHERE actor = 'tom' AND kind = 'thorn:x' AND tick = 8") == 1);
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);

	/* The game goes on from there another day, with the rows that there are then. */
	r = open_game(file);
	if (!r) { failures++; return; }
	CHECK(slop_now(r) == 8 && world(r)->nthorn == 4 && world(r)->nfood == 4 && world(r)->tune.hunger == 1 && world(r)->swimmer[0].x == 10);
	play(r, "40.");
	CHECK(world(r)->thorn[3].y == 2 && world(r)->thorn[3].state == TRIAL_THORN_SINKING && world(r)->thorn[3].next == 55);
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);
}

static void changes_while_no_game_runs(void)
{
	const char *file = walked("meanwhile.sqlite");
	char error[640] = "";
	slop_run *r;
	sqlite3 *db = NULL;
	/* The world is not where the log leads, until a game has taken the change up.  From then on it is a line of the log. */
	tamper(file, "UPDATE swimmer SET x = 4; UPDATE tunable SET value = 900 WHERE name = 'breath'");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	r = open_game(file);
	if (!r) { failures++; return; }
	CHECK(world(r)->swimmer[0].x == 3 && world(r)->tune.breath == 600 && slop_now(r) == 64);
	play(r, ".");
	CHECK(world(r)->swimmer[0].x == 4 && world(r)->tune.breath == 900 && slop_now(r) == 65);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM change WHERE tick = 65 AND actor = 'sql'") == 2);
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);

	/* A file that is opened and closed again takes it up as well.  The change is for the tick that is to come. */
	file = walked("meanwhile-2.sqlite");
	tamper(file, "UPDATE food SET state = 'adrift' WHERE id = 5");
	r = open_game(file);
	CHECK(r && slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);
	CHECK(sqlite3_open(file, &db) == SQLITE_OK);
	CHECK(ask(db, "SELECT tick FROM change WHERE kind = 'food.adrift' AND entity = 5") == 65 && ask(db, "SELECT value FROM meta WHERE key = 'tick'") == 64);
	sqlite3_close(db);
	r = open_game(file);
	if (!r) { failures++; return; }
	CHECK(slop_now(r) == 64 && world(r)->food[4].state == TRIAL_FOOD_ADRIFT);
	play(r, "3.");
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);

	/* What a change says can be tampered with like anything else in the log, and then the file does not pass: what was
	 * there before, the change itself, the row that it was made to, the tick that it was made in. */
	file = walked("was.sqlite");
	tamper(file, "UPDATE swimmer SET x = 4");
	r = open_game(file);
	CHECK(r && slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);
	tamper(file, "UPDATE event SET b = 9 WHERE kind = 'swimmer:x'");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	tamper(file, "UPDATE event SET b = 3, a = 5 WHERE kind = 'swimmer:x'");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	tamper(file, "UPDATE event SET a = 4, entity = 2 WHERE kind = 'swimmer:x'");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	tamper(file, "UPDATE event SET entity = 1, tick = 30 WHERE kind = 'swimmer:x'");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	tamper(file, "UPDATE event SET tick = 65 WHERE kind = 'swimmer:x'");
	CHECK(slop_check(&trial_game, file, stderr) == 0);
	tamper(file, "DELETE FROM event WHERE kind = 'swimmer:x'");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	/* The last of these is a file that somebody has changed and no game has opened since: a game takes it up again. */
	r = open_game(file);
	CHECK(r && slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);
	/* A change of something that the log does not lead to is no such file, and is not played on. */
	tamper(file, "UPDATE event SET kind = 'food-', entity = 9 WHERE kind = 'swimmer:x'");
	CHECK(slop_check(&trial_game, file, NULL) == 1);
	CHECK(slop_open(&trial_game, file, "tests", "program", error, sizeof error) == NULL && strstr(error, "does not lead to a world"));
}

static const char *meddled_with;
static int meddled;

/* Somebody who changes the file at the moment in which the game writes a line into its log */
static void meddle(void *context, int64_t seq, int64_t tick, int kind, int64_t entity, int64_t a, int64_t b)
{
	(void)context, (void)seq, (void)tick, (void)kind, (void)entity, (void)a, (void)b;
	if (!meddled++) tamper(meddled_with, "UPDATE swimmer SET x = 10 WHERE id = 1");
}

static void a_change_in_the_middle_of_a_tick(void)
{
	const char *file = path("middle.sqlite");
	slop_run *r;
	sqlite3 *db;
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	db = slop_sqlite(r);
	play(r, "2.");
	/* The game has looked at the file and is playing a tick when the file is changed.  The tick is played as it was
	 * begun, and the change counts for the one that comes: it is made to the world as that tick has left it. */
	meddled_with = file;
	meddled = 0;
	slop_listen(r, meddle, NULL);
	play(r, "r");
	slop_listen(r, NULL, NULL);
	CHECK(meddled > 0 && world(r)->swimmer[0].x == 10 && slop_now(r) == 3);
	CHECK(ask(db, "SELECT count(*) FROM event WHERE kind = 'right' AND tick = 3") == 1);
	CHECK(ask(db, "SELECT count(*) FROM event WHERE kind = 'swimmer:x' AND tick = 4 AND a = 10 AND b = 4") == 1);
	CHECK(ask(db, "SELECT seq FROM event WHERE kind = 'swimmer:x'") == ask(db, "SELECT seq FROM event WHERE kind = 'right'") + 1);
	play(r, "r 3.");
	CHECK(world(r)->swimmer[0].x == 11 && ask(db, "SELECT tick FROM event WHERE kind = 'right' ORDER BY seq DESC LIMIT 1") == 4);
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);
}

static void the_world_waits(void)
{
	const char *file = path("waits.sqlite");
	sqlite3 *other = NULL;
	slop_run *r;
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	play(r, "2r");
	/* Somebody begins to write to the file, and takes their time. */
	CHECK(sqlite3_open(file, &other) == SQLITE_OK);
	CHECK(sqlite3_exec(other, "BEGIN IMMEDIATE; UPDATE swimmer SET y = 5", NULL, NULL, NULL) == SQLITE_OK);
	slop_send(r, TRIAL_RIGHT, 0, 0, 0);
	CHECK(slop_tick(r) && slop_waiting(r) && slop_now(r) == 3);       /* the tick is played, and the file cannot take it */
	CHECK(slop_tick(r) && slop_waiting(r) && slop_now(r) == 3);       /* so nothing more is played */
	CHECK(slop_tick(r) && slop_waiting(r) && slop_now(r) == 3 && world(r)->swimmer[0].x == 6 && world(r)->swimmer[0].y == 1);
	CHECK(sqlite3_exec(other, "COMMIT", NULL, NULL, NULL) == SQLITE_OK);
	/* Once they are done the file gets it, and the game goes on with what they have changed. */
	CHECK(slop_tick(r) && !slop_waiting(r) && slop_now(r) == 4);
	CHECK(world(r)->swimmer[0].x == 6 && world(r)->swimmer[0].y == 5);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind = 'swimmer:y' AND tick = 4 AND a = 5 AND b = 1") == 1);
	sqlite3_close(other);
	play(r, "2.");
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);
}

static void somebody_with_a_name(void)
{
	const char *file = path("named.sqlite");
	char said[600];
	slop_run *r;
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	play(r, "2.");
	/* The same from outside for somebody who says who they are: a question, a change, and what is not for them. */
	answers = 0;
	CHECK(slop_sql_from_outside(&trial_game, file, "ada", "person", "SELECT x FROM swimmer", take_answer, NULL, said, sizeof said)
	      && answers == 1 && !strcmp(answer, "3"));
	CHECK(slop_sql_from_outside(&trial_game, file, "ada", "person", "UPDATE swimmer SET x = 12", NULL, NULL, said, sizeof said));
	CHECK(!slop_sql_from_outside(&trial_game, file, "ada", "person", "DELETE FROM event", NULL, NULL, said, sizeof said)
	      && strstr(said, "not to be changed from here"));
	CHECK(!slop_sql_from_outside(&trial_game, file, "hal", "robot", "UPDATE swimmer SET x = 13", NULL, NULL, said, sizeof said)
	      && strstr(said, "robot"));
	CHECK(!slop_sql_from_outside(&trial_game, path("nowhere.sqlite"), "ada", "person", "SELECT 1", NULL, NULL, said, sizeof said));
	play(r, ".");
	CHECK(world(r)->swimmer[0].x == 12);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM change JOIN actor ON actor.name = change.actor "
	                          "WHERE actor.name = 'ada' AND actor.kind = 'person' AND change.kind = 'swimmer:x' AND change.now = 12") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM actor") == 2);
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);
}

static void one_game_at_a_time(void)
{
	/* Two games in one file would each take the other's lines for somebody's changes.  The second one to write notices,
	 * and stops before it has written anything. */
	const char *file = path("two.sqlite");
	slop_run *r, *other;
	forget(file);
	r = open_game(file);
	other = open_game(file);
	if (!r || !other) { failures++; return; }
	play(r, "r");
	CHECK(!slop_tick(other) && strstr(slop_error(other), "another game"));
	CHECK(!slop_close(other));
	play(r, "r 2.");
	CHECK(world(r)->swimmer[0].x == 5);
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0);
}

/* ---- a game that is gone through again ---- */

/* A number for a world: all that can change in one goes into it. */
static uint64_t print_of(const trial_world *w)
{
	uint64_t h = 1469598103934665603ull;
#define MIX(n) (h = (h ^ (uint64_t)(n)) * 1099511628211ull)
	MIX(w->now), MIX(w->tune.sink_every), MIX(w->tune.breath), MIX(w->tune.drift_every), MIX(w->tune.hunger);
	MIX(w->nfood), MIX(w->ngoal), MIX(w->nthorn), MIX(w->nswimmer), MIX(w->nbox);
	for (int64_t i = 0; i < w->nfood; i++) MIX(w->food[i].id), MIX(w->food[i].state), MIX(w->food[i].x), MIX(w->food[i].y);
	for (int64_t i = 0; i < w->ngoal; i++) MIX(w->goal[i].state);
	for (int64_t i = 0; i < w->nthorn; i++) {
		MIX(w->thorn[i].id), MIX(w->thorn[i].state), MIX(w->thorn[i].x), MIX(w->thorn[i].y), MIX(w->thorn[i].next);
	}
	MIX(w->ntrap), MIX(w->tune.snap_every), MIX(w->tune.fright);
	for (int64_t i = 0; i < w->ntrap; i++) MIX(w->trap[i].id), MIX(w->trap[i].state), MIX(w->trap[i].x), MIX(w->trap[i].y), MIX(w->trap[i].next);
	for (int64_t i = 0; i < w->nswimmer; i++) {
		MIX(w->swimmer[i].id), MIX(w->swimmer[i].state), MIX(w->swimmer[i].x), MIX(w->swimmer[i].y);
		MIX(w->swimmer[i].air), MIX(w->swimmer[i].sink), MIX(w->swimmer[i].eaten);
	}
	for (int64_t i = 0; i < w->nbox; i++) MIX(w->box[i].x), MIX(w->box[i].y), MIX(w->box[i].w), MIX(w->box[i].h);
#undef MIX
	return h;
}

/* What is written down of a game while it is played, to hold a view of it to: the world after every tick, and for
 * every line of the log its tick and the world at the moment at which it was written. */
enum { RECORDED = 4096 };
static struct {
	slop_run *r;
	int64_t lines;
	int64_t tick_of[RECORDED];
	uint64_t written[RECORDED], after[RECORDED];
} recorded;

static void record(void *context, int64_t seq, int64_t tick, int kind, int64_t entity, int64_t a, int64_t b)
{
	(void)context, (void)kind, (void)entity, (void)a, (void)b;
	if (seq >= RECORDED) return;
	recorded.lines = seq;
	recorded.tick_of[seq] = tick;
	recorded.written[seq] = print_of(world(recorded.r));
}

/* Plays as play() does, and writes down the world after every tick. */
static void play_recorded(slop_run *r, const char *moves)
{
	for (const char *c = moves; *c;) {
		char *end;
		long times = strtol(c, &end, 10);
		char one[2] = { *end, 0 };
		if (end == c) times = 1;
		while (times-- > 0) {
			play(r, one);
			if (slop_now(r) < RECORDED) recorded.after[slop_now(r)] = print_of(world(r));
		}
		c = end + 1;
		while (*c == ' ') c++;
	}
}

/* The lines that a view reads */
static struct {
	int64_t n;
	slop_line line[RECORDED];
	char who[RECORDED][24];
} seen;

static void see(void *context, const slop_line *line)
{
	(void)context;
	if (seen.n >= RECORDED) return;
	seen.line[seen.n] = *line;
	snprintf(seen.who[seen.n], sizeof seen.who[0], "%s", line->actor ? line->actor : "");
	seen.n++;
}

static const trial_world *shown(const slop_view *v) { return slop_view_world(v); }

static long long asked(slop_view *v, const char *statement)
{
	char error[400] = "";
	answers = 0;
	answer[0] = 0;
	if (!slop_view_sql(v, statement, take_answer, NULL, error, sizeof error)) return -1;
	return strtoll(answer, NULL, 10);
}

static void a_game_is_gone_through_again(void)
{
	const char *file = path("again.sqlite");
	slop_run *r;
	slop_view *v;
	char error[512] = "";
	int64_t ticks, lines, total = 0, wrong = 0, seq = 0;
	int compared[SLOP_DIFFICULTY + 1] = { 0 };
	unsigned long long seed = 88172645463325252ull;

	/* A game with all that a log can have in it: keys, something that is tuned, a row that is put into the world, a
	 * box that is changed, rows that get to other states.  It is long enough for the view to keep several worlds. */
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	recorded.r = r;
	recorded.lines = 0;
	slop_listen(r, record, NULL);
	recorded.after[0] = print_of(world(r));
	play_recorded(r, "16r 5l");
	CHECK(sql(r, "UPDATE tunable SET value = 4 WHERE name = 'drift_every'", NULL, 0));
	play_recorded(r, "2d 6r");
	CHECK(sql(r, "INSERT INTO thorn (state, x, y) VALUES ('sinking', 20, 4)", NULL, 0));
	CHECK(sql(r, "UPDATE box SET x = -16, w = 48 WHERE component = 'swimmer' AND kind = 'hit' AND state = 'swimming'", NULL, 0));
	play_recorded(r, "6d 6l 2u 11l 4u 6d 40.");
	ticks = slop_now(r);
	lines = recorded.lines;
	CHECK(ticks == 104 && lines > 20 && lines < RECORDED && slop_close(r));

	/* A view begins at the end, with the world as the game left it. */
	v = slop_view_open(&trial_game, file, "watcher", "person", error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_ticks(v) == ticks && slop_view_lines(v) == lines && !*slop_view_error(v));
	CHECK(slop_view_tick(v) == ticks && slop_view_whole(v) && slop_view_line(v) == lines);
	CHECK(print_of(shown(v)) == recorded.after[ticks]);

	/* Forwards through every tick: the world is as it was after it, and its lines are those that were written in it,
	 * each tick going on where the one before ended. */
	for (int64_t t = 0; t <= ticks; t++) {
		if (!slop_view_to_tick(v, t) || slop_view_tick(v) != t || !slop_view_whole(v) || print_of(shown(v)) != recorded.after[t]) wrong++;
		if (slop_view_first(v) != seq + 1 || slop_view_line(v) != slop_view_last(v)) wrong++;
		for (seq = slop_view_first(v); seq <= slop_view_last(v); seq++, total++) {
			if (recorded.tick_of[seq] != t) wrong++;
		}
		seq = slop_view_last(v);
	}
	CHECK(wrong == 0 && total == lines);
	/* Backwards, and here and there. */
	for (int64_t t = ticks; t >= 0; t--) {
		if (!slop_view_to_tick(v, t) || slop_view_tick(v) != t || print_of(shown(v)) != recorded.after[t]) wrong++;
	}
	for (int i = 0; i < 300; i++) {
		int64_t t;
		seed = seed * 6364136223846793005ull + 1442695040888963407ull;
		t = (int64_t)((seed >> 33) % (unsigned long long)(ticks + 1));
		if (!slop_view_to_tick(v, t) || slop_view_tick(v) != t || print_of(shown(v)) != recorded.after[t]) wrong++;
		if (slop_view_last(v) >= slop_view_first(v) && recorded.tick_of[slop_view_first(v)] != t) wrong++;
	}
	CHECK(wrong == 0);
	/* Before the first tick is the world as the game begins, and after the last one there is nothing. */
	CHECK(slop_view_to_tick(v, -7) && slop_view_tick(v) == 0 && slop_view_line(v) == 0 && slop_view_last(v) < slop_view_first(v));
	CHECK(shown(v)->swimmer[0].x == 3 && shown(v)->swimmer[0].y == 1 && shown(v)->nthorn == 3);
	CHECK(slop_view_to_tick(v, ticks + 7) && slop_view_tick(v) == ticks && shown(v)->nthorn == 4);

	/* Line by line: the world is as it was when the game wrote the line, whatever kind of line it is.  Forwards, then
	 * backwards. */
	seen.n = 0;
	slop_view_read(v, 1, lines, see, NULL);
	CHECK(seen.n == lines);
	for (int way = 0; way < 2 && seen.n == lines; way++) {
		for (seq = way ? lines : 1; seq >= 1 && seq <= lines; seq += way ? -1 : 1) {
			const slop_line *l = &seen.line[seq - 1];
			if (!slop_view_to_line(v, seq) || slop_view_line(v) != seq || slop_view_whole(v) || slop_view_tick(v) != recorded.tick_of[seq]
			    || slop_view_first(v) > seq || slop_view_last(v) < seq || l->seq != seq || l->tick != recorded.tick_of[seq]) wrong++;
			if (print_of(shown(v)) != recorded.written[seq]) wrong++;
			compared[trial_game.kinds[l->kind].source]++;
		}
	}
	CHECK(wrong == 0 && compared[SLOP_INPUT] > 100 && compared[SLOP_GAME] >= 4 && compared[SLOP_STATE] >= 4 && compared[SLOP_CHANGE] >= 10);
	/* Among them is what the game added because of its log, which is a line of its own kind: the world has that from
	 * the line on, as it has everything else. */
	CHECK(compared[SLOP_DIFFICULTY] >= 2 && compared[SLOP_CLOCK] == 0);
	CHECK(!slop_view_to_line(v, 0) && !slop_view_to_line(v, lines + 1));

	/* What was changed from outside is a line like the others: the world has it from that line on. */
	for (seq = 1; seq <= lines && strcmp(trial_game.kinds[seen.line[seq - 1].kind].name, "tune:drift_every"); seq++) {}
	CHECK(seq <= lines && !strcmp(seen.who[seq - 1], "tests") && seen.line[seq - 1].a == 4 && seen.line[seq - 1].b == 8);
	CHECK(slop_view_to_line(v, seq) && shown(v)->tune.drift_every == 4);
	CHECK(slop_view_to_tick(v, seen.line[seq - 1].tick - 1) && shown(v)->tune.drift_every == 8);
	CHECK(slop_view_outside(v, seq - 1, true) == seq && slop_view_outside(v, seq + 1, false) == seq);
	for (seq = 1; seq <= lines && strcmp(trial_game.kinds[seen.line[seq - 1].kind].name, "thorn+"); seq++) {}
	CHECK(seq <= lines && slop_view_to_line(v, seq) && shown(v)->nthorn == 4 && slop_view_to_line(v, seq - 1) && shown(v)->nthorn == 3);

	/* The file knows who has watched, and that is all that watching has done to it. */
	CHECK(asked(v, "SELECT count(*) FROM member JOIN actor ON actor.id = member.actor WHERE actor.name = 'watcher' AND actor.kind = 'person' AND member.role = 'viewer'") == 1);
	CHECK(asked(v, "SELECT count(*) FROM member WHERE role = 'viewer'") == 1 && asked(v, "SELECT count(*) FROM event") == lines);
	/* Whoever watches can ask the file anything, and change nothing. */
	CHECK(!slop_view_sql(v, "UPDATE swimmer SET x = 1", NULL, NULL, error, sizeof error) && strstr(error, "changes nothing"));
	CHECK(!slop_view_sql(v, "DELETE FROM event", NULL, NULL, error, sizeof error) && strstr(error, "changes nothing"));
	slop_view_close(v);
	CHECK(slop_check(&trial_game, file, stderr) == 0);
}

static void a_line_at_a_time(void)
{
	/* A swimmer swims down into a thorn.  That is one tick, and three lines of the log: the key, the sting that the
	 * game tells the swimmer of, and the state that the swimmer gets to.  Each of them was written in a world of its own. */
	const char *file = path("stung.sqlite");
	slop_run *r;
	slop_view *v;
	char error[512] = "";
	int64_t key;
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	play(r, "4r 5. d d");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_STUNG && slop_now(r) == 11 && slop_close(r));

	v = slop_view_open(&trial_game, file, NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	key = slop_view_first(v);
	CHECK(slop_view_tick(v) == 11 && slop_view_last(v) == key + 2 && slop_view_lines(v) == key + 2);
	seen.n = 0;
	slop_view_read(v, key, key + 2, see, NULL);
	CHECK(seen.n == 3 && seen.line[0].kind == TRIAL_DOWN && !strcmp(seen.who[0], "tests") && seen.line[0].tick == 11);
	CHECK(seen.line[1].kind == TRIAL_STING && seen.line[1].entity == 1 && !seen.line[1].actor && seen.line[1].cause == 0);
	CHECK(seen.line[2].kind == TRIAL_BECAME_SWIMMER + TRIAL_SWIMMER_STUNG && seen.line[2].entity == 1 && seen.line[2].cause == key + 1);
	/* Before the tick the swimmer is above the thorn, and swims. */
	CHECK(slop_view_to_tick(v, 10) && shown(v)->swimmer[0].y == 2 && shown(v)->thorn[0].y == 3 && shown(v)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING);
	/* The key: it is pressed in that world, in the tick that comes. */
	CHECK(slop_view_to_line(v, key) && shown(v)->swimmer[0].y == 2 && shown(v)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING);
	CHECK(slop_view_tick(v) == 11 && shown(v)->now == 11 && !slop_view_whole(v) && slop_view_line(v) == key);
	/* The sting: the swimmer is where the thorn is, and the game tells it so. */
	CHECK(slop_view_to_line(v, key + 1) && shown(v)->swimmer[0].y == 3 && shown(v)->swimmer[0].state == TRIAL_SWIMMER_SWIMMING);
	CHECK(slop_view_line(v) == key + 1 && trial_game.outcome(shown(v)) == 0);
	/* The state: it is stung. */
	CHECK(slop_view_to_line(v, key + 2) && shown(v)->swimmer[0].state == TRIAL_SWIMMER_STUNG && !slop_view_whole(v));
	CHECK(slop_view_to_tick(v, 11) && slop_view_whole(v) && trial_game.outcome(shown(v)) == 2);
	/* What somebody did: the keys, of which this is the last, and the first is the first line of the log. */
	CHECK(slop_view_outside(v, 0, true) == 1 && slop_view_outside(v, key, true) == 0 && slop_view_outside(v, key + 2, false) == key);
	CHECK(slop_view_outside(v, 1, false) == 0 && slop_view_outside(v, key, false) == key - 1);
	/* Nobody was said to be watching, and nobody is written down. */
	CHECK(asked(v, "SELECT count(*) FROM member WHERE role = 'viewer'") == 0);
	slop_view_close(v);
}

static void a_game_is_watched_while_it_is_played(void)
{
	const char *file = path("watched.sqlite");
	slop_run *r;
	slop_view *v, *other;
	char error[512] = "";
	uint64_t last;
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	play(r, "5r");
	v = slop_view_open(&trial_game, file, "audience", "llm", error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_ticks(v) == 5 && slop_view_tick(v) == 5 && shown(v)->swimmer[0].x == 8);
	CHECK(!slop_view_follow(v) && slop_view_ticks(v) == 5);

	/* The game goes on, and the view has it when it looks.  What is shown stays where it is until it is moved.  A tick
	 * in which nothing happens is not written into the file at once, so whoever watches has it a little later: with the
	 * next tick in which something does happen, or with the next full second.  Here the thorn move in tick 9, and
	 * nothing does in tick 10. */
	play(r, "3r 2.");
	seen.n = 0;
	slop_view_read(v, 1, RECORDED, see, NULL);
	CHECK(seen.n == slop_view_lines(v) && asked(v, "SELECT count(*) FROM event") > seen.n);     /* only what it has looked at */
	CHECK(slop_now(r) == 10 && slop_view_follow(v) && slop_view_ticks(v) == 9 && slop_view_tick(v) == 5 && shown(v)->swimmer[0].x == 8);
	/* Unless the game is asked to write what it has. */
	CHECK(!slop_view_follow(v) && slop_save(r) && slop_view_follow(v) && slop_view_ticks(v) == 10 && !slop_view_follow(v));
	play(r, "r");
	CHECK(slop_view_follow(v) && slop_view_ticks(v) == 11 && slop_view_to_tick(v, 11) && print_of(shown(v)) == print_of(world(r)));
	CHECK(slop_view_to_tick(v, 10) && shown(v)->swimmer[0].x == 11 && slop_view_last(v) < slop_view_first(v));
	CHECK(!slop_view_follow(v));
	/* So does whoever plays change the world, and somebody from outside. */
	CHECK(sql(r, "UPDATE tunable SET value = 1200 WHERE name = 'breath'", NULL, 0));
	play(r, "r");
	CHECK(try_from_outside(file, "UPDATE swimmer SET eaten = 3", NULL, 0) == SQLITE_OK);
	play(r, "2. r");
	CHECK(slop_view_follow(v) && slop_view_ticks(v) == 15 && slop_view_to_tick(v, 15));
	CHECK(shown(v)->tune.breath == 1200 && shown(v)->swimmer[0].eaten == 3 && print_of(shown(v)) == print_of(world(r)));
	CHECK(slop_view_to_tick(v, 11) && shown(v)->tune.breath == 600 && shown(v)->swimmer[0].eaten == 0);
	seen.n = 0;
	slop_view_read(v, 1, slop_view_lines(v), see, NULL);
	CHECK(seen.n == slop_view_lines(v) && seen.n >= 12);
	{
		int tuned = -1, fed = -1;
		for (int i = 0; i < seen.n; i++) {
			if (!strcmp(trial_game.kinds[seen.line[i].kind].name, "tune:breath")) tuned = i;
			if (!strcmp(trial_game.kinds[seen.line[i].kind].name, "swimmer:eaten")) fed = i;
		}
		CHECK(tuned >= 0 && !strcmp(seen.who[tuned], "tests") && seen.line[tuned].tick == 12 && seen.line[tuned].a == 1200);
		CHECK(fed > tuned && !strcmp(seen.who[fed], "sql") && seen.line[fed].tick == 13 && seen.line[fed].a == 3 && seen.line[fed].b == 0);
	}

	/* Being watched is nothing to the game: it has not waited, it has written no line about it, and it plays on. */
	other = slop_view_open(&trial_game, file, "somebody else", "person", error, sizeof error);
	CHECK(other && slop_view_ticks(other) == 15);
	play(r, "3r");
	CHECK(!slop_waiting(r) && !*slop_error(r) && slop_now(r) == 18);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM change") == 2);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM member WHERE role = 'viewer'") == 2);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM actor WHERE name = 'audience' AND kind = 'llm'") == 1);
	CHECK(other && slop_view_follow(other) && slop_view_follow(v) && slop_view_ticks(v) == 18 && slop_view_ticks(other) == 18);
	slop_view_close(other);
	/* When the game is closed the file has the last of it, and the view still has all of it. */
	play(r, "3.");
	last = print_of(world(r));
	CHECK(slop_close(r));
	CHECK(slop_view_follow(v) && slop_view_ticks(v) == 21 && slop_view_to_tick(v, 21) && print_of(shown(v)) == last && !*slop_view_error(v));
	CHECK(shown(v)->swimmer[0].x == 17 && !slop_view_follow(v));
	slop_view_close(v);
	CHECK(slop_check(&trial_game, file, stderr) == 0);
}

static void what_a_view_does_not_open(void)
{
	const char *file;
	slop_view *v;
	char error[512] = "";

	/* A log that is not what the game writes leads to no world that could be shown. */
	file = walked("view-no-key.sqlite");
	tamper(file, "DELETE FROM event WHERE seq = (SELECT min(seq) FROM event WHERE kind = 'left')");
	CHECK(slop_view_open(&trial_game, file, NULL, NULL, error, sizeof error) == NULL && strstr(error, "does not lead to a world"));
	/* Nor is a file of another game looked into, or written to. */
	file = walked("view-other-game.sqlite");
	tamper(file, "UPDATE meta SET value = 'pond' WHERE key = 'game'");
	CHECK(slop_view_open(&trial_game, file, "watcher", "person", error, sizeof error) == NULL && strstr(error, "a game of pond"));
	CHECK(try_from_outside(file, "SELECT 1 / (SELECT count(*) = 0 FROM member WHERE role = 'viewer')", NULL, 0) == SQLITE_OK);
	CHECK(slop_view_open(&trial_game, path("view-nowhere.sqlite"), NULL, NULL, error, sizeof error) == NULL);
	/* Something watches that is none of what can. */
	file = walked("view-robot.sqlite");
	CHECK(slop_view_open(&trial_game, file, "it", "robot", error, sizeof error) == NULL && strstr(error, "nothing that watches"));

	/* A world that was changed while no game ran is not in the log yet.  A view shows where the log leads, and when a
	 * game has taken the change up, the view has that as well. */
	file = walked("view-moved.sqlite");
	tamper(file, "UPDATE swimmer SET x = 9 WHERE id = 1");
	v = slop_view_open(&trial_game, file, NULL, NULL, error, sizeof error);
	CHECK(v && slop_view_ticks(v) == 64 && shown(v)->swimmer[0].x == 3);
	if (v) {
		slop_run *r = open_game(file);
		CHECK(r && slop_close(r) && slop_view_follow(v) == false && slop_view_ticks(v) == 64);
		r = open_game(file);
		if (r) play(r, ".");
		CHECK(r && slop_close(r) && slop_view_follow(v) && slop_view_ticks(v) == 65 && slop_view_to_tick(v, 65) && shown(v)->swimmer[0].x == 9);
		slop_view_close(v);
	}

	/* A log that goes on in a way that the game does not write: the view says so, and keeps what it had. */
	file = walked("view-more.sqlite");
	v = slop_view_open(&trial_game, file, NULL, NULL, error, sizeof error);
	CHECK(v && slop_view_ticks(v) == 64);
	if (v) {
		tamper(file, "INSERT INTO event (tick, kind, entity) VALUES (64, 'swimmer.home', 1)");
		CHECK(!slop_view_follow(v) && strstr(slop_view_error(v), "does not write") && slop_view_ticks(v) == 64);
		CHECK(slop_view_to_tick(v, 30) && slop_view_tick(v) == 30 && !slop_view_follow(v));
		slop_view_close(v);
	}
}

/* ---- a game that is played on from a tick ---- */

/* A number for what a statement gives in a file: every row of it, column for column.  0 if it cannot be asked. */
static uint64_t print_in(const char *file, const char *statement)
{
	sqlite3 *db = NULL;
	sqlite3_stmt *st = NULL;
	uint64_t h = 14695981039346656037ull;
	int status = SQLITE_ERROR;
	if (sqlite3_open_v2(file, &db, SQLITE_OPEN_READWRITE, NULL) == SQLITE_OK && sqlite3_prepare_v2(db, statement, -1, &st, NULL) == SQLITE_OK) {
		while ((status = sqlite3_step(st)) == SQLITE_ROW) {
			for (int c = 0; c < sqlite3_column_count(st); c++) {
				const unsigned char *text = sqlite3_column_text(st, c);
				h = (h ^ (text ? 2u : 1u)) * 1099511628211ull;
				for (; text && *text; text++) h = (h ^ *text) * 1099511628211ull;
			}
			h = (h ^ 3u) * 1099511628211ull;
		}
	}
	if (status != SQLITE_DONE) fprintf(stderr, "%s: %s: %s\n", file, statement, db ? sqlite3_errmsg(db) : "it cannot be opened");
	sqlite3_finalize(st);
	sqlite3_close(db);
	return status == SQLITE_DONE ? h : 0;
}

/* What a file says of itself under a key: "" if it says nothing. */
static const char *said_of(const char *file, const char *key)
{
	static char values[4][200];
	static int next;
	char *value = values[next++ % 4];
	sqlite3 *db = NULL;
	sqlite3_stmt *st = NULL;
	value[0] = 0;
	if (sqlite3_open_v2(file, &db, SQLITE_OPEN_READWRITE, NULL) == SQLITE_OK
	    && sqlite3_prepare_v2(db, "SELECT value FROM meta WHERE key = ?1", -1, &st, NULL) == SQLITE_OK) {
		sqlite3_bind_text(st, 1, key, -1, SQLITE_STATIC);
		if (sqlite3_step(st) == SQLITE_ROW) snprintf(value, sizeof values[0], "%s", (const char *)sqlite3_column_text(st, 0));
	}
	sqlite3_finalize(st);
	sqlite3_close(db);
	return value;
}

static long long asked_of(const char *file, const char *statement)
{
	sqlite3 *db = NULL;
	long long said = sqlite3_open_v2(file, &db, SQLITE_OPEN_READWRITE, NULL) == SQLITE_OK ? ask(db, statement) : -1;
	sqlite3_close(db);
	return said;
}

/* So many times a file says that its game was gone back to, or so many of them that are as they are said to be here:
 * what the row has, and who went back. */
static long long gone_back(const char *file, const char *such)
{
	char statement[500];
	snprintf(statement, sizeof statement, "SELECT count(*) FROM retry LEFT JOIN actor ON actor.id = retry.actor WHERE %s", such ? such : "1");
	return asked_of(file, statement);
}

/* So many bytes a file has: -1 if there is none. */
static long size_of(const char *file)
{
	FILE *f = fopen(file, "rb");
	long size = -1;
	if (f && !fseek(f, 0, SEEK_END)) size = ftell(f);
	if (f) fclose(f);
	return size;
}

/* The log of a file, with the names of those who are in it and not their numbers */
static const char the_log[] = "SELECT event.seq, event.tick, actor.name, event.kind, event.entity, event.a, event.b, event.cause "
                              "FROM event LEFT JOIN actor ON actor.id = event.actor ORDER BY event.seq";

/* Two files have the same game in them: the world, the log with those who are in it, what they have been, and how far
 * it has been played.  If not, this says in what they differ. */
static bool same_game(const char *one, const char *other)
{
	static const char *const rest[] = {
		"SELECT name, value FROM tunable ORDER BY name",
		the_log,
		"SELECT actor.name, actor.kind, member.role FROM member JOIN actor ON actor.id = member.actor ORDER BY 1, 3",
		"SELECT name, kind FROM actor WHERE id IN (SELECT actor FROM event) ORDER BY name",
		"SELECT key, value FROM meta WHERE key IN ('game', 'digest', 'tick') ORDER BY key"
	};
	char rows[160];
	bool same = true;
	for (int i = 0; i < trial_game.ntables + (int)(sizeof rest / sizeof rest[0]); i++) {
		const char *statement = rows;
		uint64_t here;
		if (i < trial_game.ntables) snprintf(rows, sizeof rows, "SELECT * FROM %s ORDER BY id", trial_game.tables[i].name);
		else statement = rest[i - trial_game.ntables];
		here = print_in(one, statement);
		if (here && here == print_in(other, statement)) continue;
		same = false;
		fprintf(stderr, "%s and %s differ in: %s\n", one, other, statement);
	}
	return same;
}

/* A game with all that a log can have in it, a tick at a time, so that it can be played as far as any tick, and on from
 * there: keys, something that whoever plays tunes, a row that somebody with a name puts into the world from outside,
 * and a box that is changed and a row that is taken out of the world by nobody in particular, which is put down to that
 * name. */
enum { PERFORMED = 104 };

static void perform(slop_run *r, const char *file, int64_t to)
{
	static const char moves[] = "16r 5l 2d 6r 6d 6l 2u 11l 4u 6d 40.";
	static char keys[PERFORMED + 2];
	char error[400];
	if (!keys[1]) {
		int64_t n = 0;
		for (const char *c = moves; *c;) {
			char *end;
			long times = strtol(c, &end, 10);
			if (end == c) times = 1;
			while (times-- > 0 && n < PERFORMED) keys[++n] = *end;
			c = end + 1;
			while (*c == ' ') c++;
		}
		CHECK(n == PERFORMED);
	}
	for (int64_t t = slop_now(r) + 1; t <= to && t <= PERFORMED; t++) {
		char one[2] = { keys[t], 0 };
		/* Nothing is to follow here from having gone back, so that a game that is played on can be held to the whole
		 * one line for line.  That the game is gentler with a swimmer that had to go back is for another test. */
		if (t == 1) CHECK(sql(r, "UPDATE tunable SET value = 0 WHERE name = 'ease'", NULL, 0));
		if (t == 22) CHECK(sql(r, "UPDATE tunable SET value = 4 WHERE name = 'drift_every'", NULL, 0));
		if (t == 30) {
			CHECK(slop_sql_from_outside(&trial_game, file, "ada", "person", "INSERT INTO thorn (state, x, y) VALUES ('sinking', 20, 4)",
			                            NULL, NULL, error, sizeof error));
			CHECK(try_from_outside(file, "UPDATE box SET x = -16, w = 48 WHERE component = 'swimmer' AND kind = 'hit' AND state = 'swimming'; "
			                             "DELETE FROM air WHERE x = 22", NULL, 0) == SQLITE_OK);
		}
		play(r, one);
		if (recorded.r == r) recorded.after[t] = print_of(world(r));
	}
}

static void a_game_is_played_on_from_a_tick(void)
{
	/* The ticks at which the game is taken up: the beginning and the end, the ticks around the one before which the
	 * game looks at its log and adds something, around a change by whoever plays and around one from outside, and those
	 * around the worlds that a view keeps. */
	static const int64_t from[] = { 0, 1, 19, 20, 21, 22, 29, 30, 31, 32, 33, 63, 64, 65, 103, 104 };
	char whole[600], stopped[600], on[600], error[512] = "", such[200];
	slop_run *r;
	slop_view *v;
	uint64_t log;
	long long lines;
	snprintf(whole, sizeof whole, "%s", path("on-whole.sqlite"));
	snprintf(stopped, sizeof stopped, "%s", path("on-stopped.sqlite"));
	snprintf(on, sizeof on, "%s", path("on-from.sqlite"));

	/* The whole game, with the world written down after every tick. */
	forget(whole);
	r = open_game(whole);
	if (!r) { failures++; return; }
	recorded.r = r;
	recorded.after[0] = print_of(world(r));
	perform(r, whole, PERFORMED);
	recorded.r = NULL;
	CHECK(slop_now(r) == PERFORMED && slop_close(r));
	log = print_in(whole, the_log);
	lines = asked_of(whole, "SELECT count(*) FROM event");
	CHECK(log && lines == 96 && gone_back(whole, NULL) == 0 && !strcmp(said_of(whole, "designer"), "ada"));
	/* The swimmer is nipped in tick 15, and when the game next looks at its log it takes 50 off what a nip costs: in tick 21. */
	CHECK(asked_of(whole, "SELECT count(*) FROM event WHERE kind = 'adjust:fright' AND tick = 21 AND a = -50 AND b = 0 AND actor IS NULL") == 1);

	v = slop_view_open(&trial_game, whole, NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	for (size_t i = 0; i < sizeof from / sizeof from[0]; i++) {
		int64_t tick = from[i];
		snprintf(such, sizeof such, "retry.id = 1 AND retry.tick = %lld AND retry.played = %d AND retry.actor IS NULL", (long long)tick, PERFORMED);
		/* The game as it is left by whoever stops playing there */
		forget(stopped);
		r = open_game(stopped);
		if (!r) { failures++; break; }
		perform(r, stopped, tick);
		CHECK(slop_now(r) == tick && slop_close(r));
		/* And the game that is taken from the whole one at that tick.  It is the same but for what it says of itself:
		 * that it was gone back to here, once, from a game of so many ticks, by somebody who did not say who they are.
		 * And who changes it from outside, which is whoever the whole one names now. */
		forget(on);
		CHECK(slop_view_to_tick(v, tick) && slop_view_from_here(v, on, error, sizeof error));
		CHECK(slop_check(&trial_game, on, stderr) == 0 && same_game(on, stopped));
		CHECK(gone_back(on, NULL) == 1 && gone_back(on, such) == 1 && !strcmp(said_of(on, "designer"), "ada"));
		CHECK(asked_of(on, "SELECT count(*) FROM actor WHERE name = 'ada' AND kind = 'person'") == 1);
		CHECK(asked_of(on, "SELECT count(*) FROM member WHERE role = 'viewer'") == 0);
		CHECK(asked_of(on, "SELECT coalesce(max(tick), 0) FROM event") <= tick);
		/* It opens at that tick, with the world as it was then, and finds nothing that it has to take up. */
		r = open_game(on);
		if (!r) { failures++; break; }
		CHECK(slop_now(r) == tick && print_of(world(r)) == recorded.after[tick]);
		/* Played on by the same hands, it is the same game to its end: every line of the log, and the world. */
		perform(r, on, PERFORMED);
		CHECK(slop_now(r) == PERFORMED && print_of(world(r)) == recorded.after[PERFORMED] && slop_close(r));
		CHECK(slop_check(&trial_game, on, stderr) == 0 && same_game(on, whole) && print_in(on, the_log) == log);
		CHECK(gone_back(on, NULL) == 1 && gone_back(on, such) == 1);
	}
	/* The file that was watched is as it was. */
	CHECK(asked(v, "SELECT count(*) FROM event") == lines && asked(v, "SELECT count(*) FROM member WHERE role = 'viewer'") == 0);
	slop_view_close(v);
	CHECK(print_in(whole, the_log) == log && slop_check(&trial_game, whole, stderr) == 0 && gone_back(whole, NULL) == 0);
}

static void going_back_and_trying_again(void)
{
	/* A swimmer swims into the trap while it snaps.  That costs it air. */
	char first[600], second[600], third[600], fourth[600], error[512] = "", said[400];
	slop_run *r, *again;
	slop_view *v;
	uint64_t log;
	snprintf(first, sizeof first, "%s", path("try-1.sqlite"));
	snprintf(second, sizeof second, "%s", path("try-2.sqlite"));
	snprintf(third, sizeof third, "%s", path("try-3.sqlite"));
	snprintf(fourth, sizeof fourth, "%s", path("try-4.sqlite"));
	forget(first), forget(second), forget(third), forget(fourth);
	r = open_game(first);
	if (!r) { failures++; return; }
	play(r, "15r 10.");
	CHECK(slop_now(r) == 25 && world(r)->swimmer[0].air == -200 && world(r)->trap[0].state == TRIAL_TRAP_NIPPING);
	/* The game is still being played when whoever plays it goes back through it, to the tick in which the swimmer got
	 * beside the trap, and has the game from there in a file of its own.  The game goes on meanwhile, and the new file
	 * says how far it had been played when it was gone back from, which is not how far it had been when the view was
	 * opened. */
	CHECK(slop_save(r));
	v = slop_view_open(&trial_game, first, "tests", "program", error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_ticks(v) == 25 && slop_view_to_tick(v, 14) && shown(v)->trap[0].state == TRIAL_TRAP_SNAPPING && shown(v)->swimmer[0].x == 17);
	play(r, "3.");
	CHECK(slop_save(r) && slop_view_ticks(v) == 25);
	CHECK(slop_view_from_here(v, second, error, sizeof error));
	CHECK(slop_view_ticks(v) == 28 && slop_view_tick(v) == 14 && slop_view_whole(v));
	slop_view_close(v);
	/* There the swimmer waits until the trap rests, which is the end of the trap, and has the food behind it.  It was
	 * never nipped in this game. */
	again = open_game(second);
	if (!again) { failures++; return; }
	CHECK(slop_now(again) == 14 && world(again)->swimmer[0].air == 0 && world(again)->swimmer[0].eaten == 0);
	play(again, "86. 2r 8.");
	CHECK(slop_now(again) == 110 && world(again)->trap[0].state == TRIAL_TRAP_GONE && world(again)->swimmer[0].air == 0);
	CHECK(world(again)->swimmer[0].x == 19 && world(again)->swimmer[0].eaten == 1);
	CHECK(ask(slop_sqlite(again), "SELECT count(*) FROM event WHERE kind IN ('nip', 'nipped')") == 0);
	CHECK(ask(slop_sqlite(again), "SELECT count(*) FROM story WHERE line = 'A trap is gone.' AND tick = 100") == 1);
	/* Where a game was gone back to is for anybody to ask, and not for the game's own statements to change. */
	CHECK(sql(again, "SELECT tick FROM retry", NULL, 0) && answers == 1 && atoll(answer) == 14);
	CHECK(!sql(again, "DELETE FROM retry", said, sizeof said) && strstr(said, "not to be changed from here"));
	CHECK(slop_close(again));
	CHECK(!slop_sql_from_outside(&trial_game, second, "ada", "person", "UPDATE retry SET tick = 0", NULL, NULL, error, sizeof error));
	/* The file holds a row of it to what it can be: no tick before the first, and none after what had been played. */
	CHECK(try_from_outside(second, "INSERT INTO retry (tick, played) VALUES (5, 3)", NULL, 0) != SQLITE_OK);
	CHECK(try_from_outside(second, "INSERT INTO retry (tick, played) VALUES (-1, 3)", NULL, 0) != SQLITE_OK);
	/* The second game says that it was gone back to once: to tick 14 of the 28 that had been played, by whoever
	 * watched the first.  They are a viewer of the first game, and have played in both.  The second knows them by what
	 * they did in it, and as the one who went back. */
	CHECK(slop_check(&trial_game, second, stderr) == 0 && gone_back(second, NULL) == 1);
	CHECK(gone_back(second, "retry.id = 1 AND retry.tick = 14 AND retry.played = 28 AND actor.name = 'tests' AND actor.kind = 'program'") == 1);
	CHECK(asked_of(second, "SELECT count(*) FROM actor WHERE name = 'tests'") == 1);
	CHECK(asked_of(second, "SELECT count(*) FROM member") == 1 && asked_of(second, "SELECT count(*) FROM member WHERE role = 'player'") == 1);
	/* The first game goes on as if nothing had happened, and still has the nip. */
	play(r, "8.");
	CHECK(slop_now(r) == 36 && slop_close(r) && slop_check(&trial_game, first, stderr) == 0);
	CHECK(asked_of(first, "SELECT count(*) FROM event WHERE kind = 'nip'") == 1 && gone_back(first, NULL) == 0);
	CHECK(asked_of(first, "SELECT count(*) FROM member WHERE role = 'viewer'") == 1);

	/* From the last tick of the second game there is nothing to go back over, and the file is the game as it is. */
	log = print_in(second, the_log);
	v = slop_view_open(&trial_game, second, NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_ticks(v) == 110 && slop_view_from_here(v, third, error, sizeof error) && same_game(third, second));
	CHECK(gone_back(third, NULL) == 2 && gone_back(third, "retry.id = 2 AND retry.tick = 110 AND retry.played = 110 AND retry.actor IS NULL") == 1);
	/* And from before anybody did anything, whoever went back the first time is still known to the file for that. */
	CHECK(slop_view_to_tick(v, 0) && slop_view_from_here(v, fourth, error, sizeof error) && slop_check(&trial_game, fourth, stderr) == 0);
	CHECK(gone_back(fourth, "retry.id = 1 AND actor.name = 'tests'") == 1 && gone_back(fourth, "retry.id = 2 AND retry.tick = 0") == 1);
	CHECK(asked_of(fourth, "SELECT count(*) FROM member") == 0 && asked_of(fourth, "SELECT count(*) FROM event") == 0);
	CHECK(asked_of(fourth, "SELECT count(*) FROM pragma_foreign_key_check") == 0);
	slop_view_close(v);

	/* And again from the second game, further back than the first time, by a language model that only watched.  The
	 * file says where the game was gone back to, in the order in which that happened, and by whom. */
	forget(third);
	v = slop_view_open(&trial_game, second, "bo", "llm", error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_to_tick(v, 10) && slop_view_from_here(v, third, error, sizeof error) && slop_view_to_tick(v, 110));
	slop_view_close(v);
	CHECK(slop_check(&trial_game, third, stderr) == 0 && gone_back(third, NULL) == 2);
	CHECK(gone_back(third, "retry.id = 1 AND retry.tick = 14 AND retry.played = 28 AND actor.name = 'tests'") == 1);
	CHECK(gone_back(third, "retry.id = 2 AND retry.tick = 10 AND retry.played = 110 AND actor.name = 'bo' AND actor.kind = 'llm'") == 1);
	CHECK(asked_of(third, "SELECT value FROM meta WHERE key = 'tick'") == 10 && asked_of(third, "SELECT x FROM swimmer") == 13);
	/* Bo is a viewer of the second game.  In the third, Bo has done nothing but go back to it, and is nothing to it yet. */
	CHECK(asked_of(second, "SELECT count(*) FROM member JOIN actor ON actor.id = member.actor WHERE actor.name = 'bo' AND member.role = 'viewer'") == 1);
	CHECK(asked_of(third, "SELECT count(*) FROM member JOIN actor ON actor.id = member.actor WHERE actor.name = 'bo'") == 0);
	CHECK(asked_of(third, "SELECT count(*) FROM pragma_foreign_key_check") == 0);
	CHECK(print_in(second, the_log) == log && gone_back(second, NULL) == 1);
	/* A third time, from the third game as it is: all three are in the file, the first first. */
	forget(fourth);
	v = slop_view_open(&trial_game, third, NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_from_here(v, fourth, error, sizeof error) && gone_back(fourth, NULL) == 3);
	CHECK(gone_back(fourth, "retry.id = 1 AND retry.tick = 14 AND actor.name = 'tests'") == 1);
	CHECK(gone_back(fourth, "retry.id = 2 AND retry.tick = 10 AND retry.played = 110 AND actor.name = 'bo'") == 1);
	CHECK(gone_back(fourth, "retry.id = 3 AND retry.tick = 10 AND retry.played = 10 AND retry.actor IS NULL") == 1);
	CHECK(asked_of(fourth, "SELECT count(*) FROM pragma_foreign_key_check") == 0 && slop_check(&trial_game, fourth, stderr) == 0);
	slop_view_close(v);
}

static void what_is_not_played_on(void)
{
	char file[600], other[600], on[600], error[512] = "";
	slop_view *v;
	uint64_t log;
	FILE *notes;
	snprintf(file, sizeof file, "%s", walked("on-walk.sqlite"));
	snprintf(other, sizeof other, "%s", walked("on-other.sqlite"));
	snprintf(on, sizeof on, "%s", path("on-nothing.sqlite"));
	forget(on);
	v = slop_view_open(&trial_game, file, NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }

	/* Part of a tick is nothing to play on from: what was sent in it has been taken, and not all of it is played. */
	CHECK(slop_view_to_line(v, 3) && !slop_view_whole(v));
	CHECK(!slop_view_from_here(v, on, error, sizeof error) && strstr(error, "from the end of a tick") && size_of(on) < 0);
	/* Nor is a game written over another: not the one that is watched, and not any other. */
	CHECK(slop_view_to_tick(v, 20));
	log = print_in(other, the_log);
	CHECK(!slop_view_from_here(v, file, error, sizeof error) && strstr(error, "something in it already"));
	CHECK(!slop_view_from_here(v, other, error, sizeof error) && strstr(error, "something in it already"));
	CHECK(print_in(other, the_log) == log && slop_check(&trial_game, other, stderr) == 0 && slop_check(&trial_game, file, stderr) == 0);
	/* Nor over what is no file of SQLite's at all, */
	notes = fopen(on, "w");
	CHECK(notes && fputs("Things to do in the trial\n", notes) >= 0 && !fclose(notes));
	CHECK(!slop_view_from_here(v, on, error, sizeof error) && size_of(on) == 26);
	forget(on);
	/* and where there is no folder, there is no file. */
	CHECK(!slop_view_from_here(v, path("no-such-folder/on.sqlite"), error, sizeof error) && size_of(path("no-such-folder/on.sqlite")) < 0);
	/* Nor is there a game without a file to keep it in. */
	CHECK(!slop_view_from_here(v, "", error, sizeof error) && strstr(error, "no name for a file"));
	CHECK(!slop_view_from_here(v, ":memory:", error, sizeof error) && !slop_view_from_here(v, NULL, error, sizeof error));
	/* A file with nothing in it is as good as none. */
	notes = fopen(on, "w");
	CHECK(notes && !fclose(notes) && size_of(on) == 0);
	CHECK(slop_view_from_here(v, on, error, sizeof error) && slop_check(&trial_game, on, stderr) == 0);
	CHECK(asked_of(on, "SELECT value FROM meta WHERE key = 'tick'") == 20 && !strcmp(said_of(on, "designer"), "sql"));
	forget(on);

	/* The log is read when the game is taken from it.  If somebody has changed it since the view read it, what would be
	 * written is no game, and is not left there: a file that was not there is not there, and one that was empty is. */
	tamper(file, "UPDATE event SET kind = 'left' WHERE seq = (SELECT min(seq) FROM event WHERE kind = 'right')");
	CHECK(!slop_view_from_here(v, on, error, sizeof error) && strstr(error, "does not lead to the world that is shown") && size_of(on) < 0);
	notes = fopen(on, "w");
	CHECK(notes && !fclose(notes));
	CHECK(!slop_view_from_here(v, on, error, sizeof error) && size_of(on) == 0);
	forget(on);
	/* From before the line that was changed it is a game, as it always was. */
	CHECK(slop_view_to_tick(v, 0) && slop_view_from_here(v, on, error, sizeof error) && slop_check(&trial_game, on, stderr) == 0);
	CHECK(asked_of(on, "SELECT count(*) FROM event") == 0 && gone_back(on, "retry.tick = 0 AND retry.played = 64") == 1);
	slop_view_close(v);
}

/* ---- what the log comes to, and what follows from it ---- */

/* How many lines of each kind have been written, as whoever listens hears them: counted here, and not by the file. */
static long long heard[TRIAL_KINDS];

static void count_heard(void *context, int64_t seq, int64_t tick, int kind, int64_t entity, int64_t a, int64_t b)
{
	(void)context, (void)seq, (void)tick, (void)entity, (void)a, (void)b;
	if (kind >= 0 && kind < TRIAL_KINDS) heard[kind]++;
}

static long long tallied(sqlite3 *db, const char *name)
{
	char statement[160];
	snprintf(statement, sizeof statement, "SELECT value FROM tally WHERE name = '%s'", name);
	return ask(db, statement);
}

/* What the game says that its log comes to, as far as it has been played, is what the file says once it has been
 * told which tick it is: it has every line at once, and the tick with the next line or the next full second. */
static bool counted_is_tallied(slop_run *r)
{
	if (!slop_save(r)) return false;
	for (int i = 0; i < trial_game.ncounts; i++) {
		int64_t value = -1;
		if (!slop_counted(r, i, &value) || value != tallied(slop_sqlite(r), trial_game.counts[i].name)) return false;
	}
	return trial_game.ncounts > 0;
}

/* What the file counts of its log is what was heard while it was written. */
static bool tally_is_heard(slop_run *r)
{
	sqlite3 *db = slop_sqlite(r);
	long long strokes = heard[TRIAL_LEFT] + heard[TRIAL_RIGHT] + heard[TRIAL_UP] + heard[TRIAL_DOWN];
	if (!slop_save(r) || !counted_is_tallied(r)) return false;
	return tallied(db, "ticks") == slop_now(r) && tallied(db, "strokes") == strokes
	       && tallied(db, "food") == heard[TRIAL_BECAME_FOOD + TRIAL_FOOD_EATEN] && tallied(db, "nips") == heard[TRIAL_NIP]
	       && tallied(db, "traps") == heard[TRIAL_BECAME_TRAP + TRIAL_TRAP_GONE]
	       && tallied(db, "stings") == heard[TRIAL_BECAME_SWIMMER + TRIAL_SWIMMER_STUNG];
}

static void what_the_log_comes_to(void)
{
	const char *file = path("tally.sqlite"), *other = path("tally-2.sqlite");
	char said[300];
	slop_run *r;
	forget(file), forget(other);
	r = open_game(file);
	if (!r) { failures++; return; }
	memset(heard, 0, sizeof heard);
	slop_listen(r, count_heard, NULL);
	/* A game that has not begun has counted nothing, of the seven things that Trial counts. */
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM tally") == 7 && ask(slop_sqlite(r), "SELECT sum(value) FROM tally") == 0);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM tally WHERE id = 2 AND name = 'strokes' AND says = 'Strokes that the swimmer has swum'") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT group_concat(name, ' ') = 'ticks strokes food nips traps stings back' FROM (SELECT name FROM tally ORDER BY id)") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT tick FROM now") == 0);
	/* Through the trap to the first food, which is a nip: 16 strokes, some food, a nip. */
	play(r, "16r");
	CHECK(tally_is_heard(r) && tallied(slop_sqlite(r), "strokes") == 16 && tallied(slop_sqlite(r), "food") == 1);
	CHECK(tallied(slop_sqlite(r), "nips") == 1 && tallied(slop_sqlite(r), "ticks") == 16 && tallied(slop_sqlite(r), "back") == 0);
	/* On through the trial, a stretch at a time, and to the goal. */
	play(r, "5l 2d 6r");
	CHECK(tally_is_heard(r));
	play(r, "6d 6l 2u 11l");
	CHECK(tally_is_heard(r));
	play(r, "4u 6d");
	CHECK(tally_is_heard(r) && trial_game.outcome(world(r)) == 1);
	CHECK(tallied(slop_sqlite(r), "strokes") == 64 && tallied(slop_sqlite(r), "food") == 5 && tallied(slop_sqlite(r), "nips") == 1);
	CHECK(tallied(slop_sqlite(r), "traps") == 0 && tallied(slop_sqlite(r), "stings") == 0 && tallied(slop_sqlite(r), "ticks") == 64);
	/* Ticks in which nothing is sent are ticks, and no strokes. */
	play(r, "37.");
	CHECK(tally_is_heard(r) && tallied(slop_sqlite(r), "strokes") == 64 && tallied(slop_sqlite(r), "ticks") == 101);
	CHECK(slop_close(r));
	/* Anybody can ask the file, with the game or without it. */
	CHECK(asked_of(file, "SELECT value FROM tally WHERE name = 'food'") == 5 && asked_of(file, "SELECT tick FROM now") == 101);
	/* It is what the log says, so it is not for anybody to write. */
	CHECK(try_from_outside(file, "UPDATE tally SET value = 100 WHERE name = 'food'", said, sizeof said) != SQLITE_OK);
	CHECK(strstr(said, "cannot modify tally because it is a view"));

	/* A game in which a swimmer is stung, and one in which it chases the trap off: each is counted where it happens. */
	r = open_game(other);
	if (!r) { failures++; return; }
	memset(heard, 0, sizeof heard);
	slop_listen(r, count_heard, NULL);
	play(r, "14r 86. r");
	CHECK(world(r)->trap[0].state == TRIAL_TRAP_GONE && tally_is_heard(r) && tallied(slop_sqlite(r), "traps") == 1);
	CHECK(tallied(slop_sqlite(r), "strokes") == 15 && tallied(slop_sqlite(r), "nips") == 0 && tallied(slop_sqlite(r), "stings") == 0);
	CHECK(sql(r, "UPDATE swimmer SET x = (SELECT x FROM thorn WHERE id = 1), y = (SELECT y FROM thorn WHERE id = 1)", NULL, 0));
	play(r, "2.");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_STUNG && tally_is_heard(r) && tallied(slop_sqlite(r), "stings") == 1);
	CHECK(slop_close(r));
	CHECK(slop_check(&trial_game, file, stderr) == 0 && slop_check(&trial_game, other, stderr) == 0);
}

/* The lines of a log as whoever goes through it reads them, to be counted here one by one. */
static struct { int64_t tick; int kind; } *read_lines;
static int64_t nread;

static void keep_read(void *context, const slop_line *l)
{
	(void)context;
	read_lines[nread].tick = l->tick;
	read_lines[nread++].kind = l->kind;
}

/* What the view says that the log came to as far as what it shows, held to the lines counted here: those up to the
 * line `upto`, in a game of which `ticks` ticks have been played, and which was gone back to so often by then. */
static bool counted_as_read(slop_view *v, int64_t upto, int64_t ticks, int64_t back)
{
	int64_t expected[7] = { 0 }, value;
	expected[0] = ticks;
	expected[6] = back;
	for (int64_t i = 0; i < upto && i < nread; i++) {
		int kind = read_lines[i].kind;
		if (kind == TRIAL_LEFT || kind == TRIAL_RIGHT || kind == TRIAL_UP || kind == TRIAL_DOWN) expected[1]++;
		if (kind == TRIAL_BECAME_FOOD + TRIAL_FOOD_EATEN) expected[2]++;
		if (kind == TRIAL_NIP) expected[3]++;
		if (kind == TRIAL_BECAME_TRAP + TRIAL_TRAP_GONE) expected[4]++;
		if (kind == TRIAL_BECAME_SWIMMER + TRIAL_SWIMMER_STUNG) expected[5]++;
	}
	for (int i = 0; i < 7; i++) {
		value = -1;
		if (!slop_view_counted(v, i, &value) || value != expected[i]) {
			fprintf(stderr, "%s as far as line %lld of %lld ticks: counted %lld, and read %lld\n", trial_game.counts[i].name,
			        (long long)upto, (long long)ticks, (long long)value, (long long)expected[i]);
			return false;
		}
	}
	return true;
}

/* Goes through all of a file, tick by tick and then line by line, and holds what the log came to at each of them to
 * the lines read.  `back` is the tick that the game was gone back to, once, or -1 if it never was. */
static bool counted_all_the_way(const char *file, int64_t back)
{
	char error[512] = "";
	slop_view *v = slop_view_open(&trial_game, file, NULL, NULL, error, sizeof error);
	bool good = true;
	if (!v) { fprintf(stderr, "%s\n", error); return false; }
	read_lines = calloc((size_t)slop_view_lines(v) + 1, sizeof *read_lines);
	if (!read_lines) abort();
	nread = 0;
	slop_view_read(v, 1, slop_view_lines(v), keep_read, NULL);
	good = nread == slop_view_lines(v) && nread > 0;
	/* To the end of a tick: all the lines of that tick and of those before it. */
	for (int64_t tick = 0; good && tick <= slop_view_ticks(v); tick++) {
		int64_t upto = 0;
		while (upto < nread && read_lines[upto].tick <= tick) upto++;
		good = slop_view_to_tick(v, tick) && slop_view_whole(v) && slop_view_line(v) == upto
		       && counted_as_read(v, upto, tick, back >= 0 && back <= tick);
	}
	/* To a line: that line is the last that counts, and its tick is none that has been played. */
	for (int64_t line = 1; good && line <= nread; line++) {
		int64_t played = read_lines[line - 1].tick - 1;
		good = slop_view_to_line(v, line) && !slop_view_whole(v) && slop_view_tick(v) == played + 1
		       && counted_as_read(v, line, played, back >= 0 && back <= played);
	}
	/* And backwards, which is from a world that was kept: every third tick from the end. */
	for (int64_t tick = slop_view_ticks(v); good && tick >= 0; tick -= 3) {
		int64_t upto = 0;
		while (upto < nread && read_lines[upto].tick <= tick) upto++;
		good = slop_view_to_tick(v, tick) && counted_as_read(v, upto, tick, back >= 0 && back <= tick);
	}
	free(read_lines);
	read_lines = NULL;
	slop_view_close(v);
	return good;
}

/* What a log came to at any of its ticks and at any of its lines, for whoever goes through it, and as far as it has
 * been played, for whoever plays. */
static void what_the_log_came_to_by_then(void)
{
	const char *file = path("counted.sqlite"), *onward = path("counted-on.sqlite");
	char error[512] = "", such[400];
	int64_t value = 0;
	slop_run *r;
	slop_view *v;
	forget(file), forget(onward);
	r = open_game(file);
	if (!r) { failures++; return; }
	/* The game has the seven counts that a file of it says, called the same and saying the same, in the same order. */
	CHECK(trial_game.ncounts == 7 && ask(slop_sqlite(r), "SELECT count(*) FROM tally") == 7);
	for (int i = 0; i < trial_game.ncounts; i++) {
		snprintf(such, sizeof such, "SELECT count(*) FROM tally WHERE id = %d AND name = '%s' AND says = '%s'", i + 1,
		         trial_game.counts[i].name, trial_game.counts[i].says);
		CHECK(ask(slop_sqlite(r), such) == 1);
	}
	/* Before anything is played all of them are nothing, and there is no eighth, nor one before the first. */
	CHECK(counted_is_tallied(r) && slop_counted(r, 3, &value) && value == 0);
	value = 77;
	CHECK(!slop_counted(r, 7, &value) && !slop_counted(r, -1, &value) && value == 77);
	/* A swimmer is nipped, eats, and waits: as far as the game is played, that is what the game says and what its file says. */
	play(r, "16r");
	CHECK(counted_is_tallied(r) && slop_counted(r, 3, &value) && value == 1 && slop_counted(r, 1, &value) && value == 16);
	CHECK(slop_counted(r, 0, &value) && value == 16 && slop_counted(r, 6, &value) && value == 0);
	/* The game goes by its own tick, and not by the one that the file was last told: 14 ticks on it says 30, while the
	 * file may still say an earlier one. */
	play(r, "14.");
	CHECK(slop_now(r) == 30 && slop_counted(r, 0, &value) && value == 30 && ask(slop_sqlite(r), "SELECT tick FROM now") <= 30);
	CHECK(counted_is_tallied(r) && ask(slop_sqlite(r), "SELECT tick FROM now") == 30 && slop_close(r));
	/* Whoever goes through it is told what it had come to at each tick, and at each line. */
	CHECK(counted_all_the_way(file, -1));
	v = slop_view_open(&trial_game, file, NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	/* The nip is a line of tick 15.  At the line before it no swimmer has been nipped, at the line itself one has, and 14
	 * ticks have been played both times: the fifteenth is not over. */
	CHECK(slop_view_to_line(v, asked(v, "SELECT seq FROM event WHERE kind = 'nip'") - 1) && slop_view_tick(v) == 15);
	CHECK(slop_view_counted(v, 3, &value) && value == 0 && slop_view_counted(v, 0, &value) && value == 14);
	CHECK(slop_view_to_line(v, asked(v, "SELECT seq FROM event WHERE kind = 'nip'")) && slop_view_tick(v) == 15);
	CHECK(slop_view_counted(v, 3, &value) && value == 1 && slop_view_counted(v, 0, &value) && value == 14);
	CHECK(slop_view_to_tick(v, 15) && slop_view_counted(v, 3, &value) && value == 1 && slop_view_counted(v, 0, &value) && value == 15);
	CHECK(slop_view_to_tick(v, 14) && slop_view_counted(v, 3, &value) && value == 0 && slop_view_counted(v, 1, &value) && value == 14);
	value = 77;
	CHECK(!slop_view_counted(v, 7, &value) && !slop_view_counted(v, -1, &value) && value == 77);
	/* The game is gone back to as it was after tick 12, before the nip, and played on from there: the swimmer waits beside
	 * the trap until it rests, chases it off, eats, and is put where a thorn is. */
	CHECK(slop_view_to_tick(v, 12) && slop_view_from_here(v, onward, error, sizeof error));
	slop_view_close(v);
	r = open_game(onward);
	if (!r) { failures++; return; }
	CHECK(slop_now(r) == 12 && counted_is_tallied(r) && slop_counted(r, 6, &value) && value == 1 && slop_counted(r, 3, &value) && value == 0);
	play(r, "2r 86. r");
	CHECK(world(r)->trap[0].state == TRIAL_TRAP_GONE && counted_is_tallied(r) && slop_counted(r, 4, &value) && value == 1);
	play(r, "2r");
	CHECK(counted_is_tallied(r) && slop_counted(r, 2, &value) && value == 1);
	CHECK(sql(r, "UPDATE swimmer SET x = (SELECT x FROM thorn WHERE id = 1), y = (SELECT y FROM thorn WHERE id = 1)", NULL, 0));
	play(r, "2.");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_STUNG && counted_is_tallied(r) && slop_counted(r, 5, &value) && value == 1);
	CHECK(slop_counted(r, 1, &value) && value == 17 && slop_counted(r, 3, &value) && value == 0 && slop_counted(r, 6, &value) && value == 1);
	CHECK(slop_close(r) && slop_check(&trial_game, onward, stderr) == 0);
	/* In that file the game was gone back to once the twelfth tick was over, and not before: the ticks up to there
	 * are the ticks of a game that had never been gone back to. */
	CHECK(counted_all_the_way(onward, 12));
	/* The file that it was taken from is as it was. */
	CHECK(asked_of(file, "SELECT value FROM tally WHERE name = 'nips'") == 1 && asked_of(file, "SELECT value FROM tally WHERE name = 'back'") == 0);
	CHECK(slop_check(&trial_game, file, stderr) == 0);
}

/* What several games come to: a row for each thing that is counted, as slop_tally() gives it. */
static struct { int rows; char names[160]; long long games, strokes, least_strokes, most_strokes, food, traps, ticks; } added;

static void add_up(void *context, int columns, const char *const *names, const char *const *values)
{
	(void)context;
	if (columns != 6 || strcmp(names[0], "name") || strcmp(names[1], "games") || strcmp(names[2], "sum") || strcmp(names[3], "least")
	    || strcmp(names[4], "most") || strcmp(names[5], "says")) {
		added.rows = -1000;
		return;
	}
	added.rows++;
	snprintf(added.names + strlen(added.names), sizeof added.names - strlen(added.names), "%s%s", added.names[0] ? " " : "", values[0]);
	added.games = atoll(values[1]);
	if (!strcmp(values[0], "strokes")) {
		added.strokes = atoll(values[2]), added.least_strokes = atoll(values[3]), added.most_strokes = atoll(values[4]);
		if (strcmp(values[5], "Strokes that the swimmer has swum")) added.rows = -1000;
	}
	if (!strcmp(values[0], "food")) added.food = atoll(values[2]);
	if (!strcmp(values[0], "traps")) added.traps = atoll(values[2]);
	if (!strcmp(values[0], "ticks")) added.ticks = atoll(values[2]);
}

static void what_several_games_come_to(void)
{
	/* The two games of the test before this one, and a third that nobody has played in. */
	char one[600], two[600], three[600], not_one[600], error[700] = "";
	const char *files[4] = { one, two, three, not_one };
	slop_run *r;
	snprintf(one, sizeof one, "%s", path("tally.sqlite"));
	snprintf(two, sizeof two, "%s", path("tally-2.sqlite"));
	snprintf(three, sizeof three, "%s", path("tally-3.sqlite"));
	snprintf(not_one, sizeof not_one, "%s", path("tally-none.sqlite"));
	forget(three), forget(not_one);
	r = open_game(three);
	CHECK(r && slop_close(r));
	memset(&added, 0, sizeof added);
	CHECK(slop_tally(&trial_game, files, 1, add_up, NULL, error, sizeof error) && added.rows == 7 && added.games == 1);
	CHECK(!strcmp(added.names, "ticks strokes food nips traps stings back"));
	CHECK(added.strokes == 64 && added.least_strokes == 64 && added.most_strokes == 64 && added.food == 5 && added.ticks == 101);
	memset(&added, 0, sizeof added);
	CHECK(slop_tally(&trial_game, files, 3, add_up, NULL, error, sizeof error) && added.rows == 7 && added.games == 3);
	CHECK(!strcmp(added.names, "ticks strokes food nips traps stings back"));
	CHECK(added.strokes == 64 + 15 && added.least_strokes == 0 && added.most_strokes == 64 && added.food == 5 && added.traps == 1);
	CHECK(added.ticks == 101 + 103);
	/* The files are as they were: adding up reads them, and writes down nobody. */
	CHECK(asked_of(three, "SELECT count(*) FROM member") == 0 && asked_of(three, "SELECT count(*) FROM actor WHERE name <> 'tests'") == 0);
	/* A file that is not there, one that is no game, and one of another version of the game are said to be that. */
	memset(&added, 0, sizeof added);
	CHECK(!slop_tally(&trial_game, files, 4, add_up, NULL, error, sizeof error) && added.rows == 0);
	CHECK(strstr(error, "tally-none.sqlite: ") == error + strlen(not_one) - strlen("tally-none.sqlite"));
	tamper(not_one, "CREATE TABLE something_else (of_note INTEGER)");
	CHECK(!slop_tally(&trial_game, files, 4, add_up, NULL, error, sizeof error) && strstr(error, "it is not a file of SlopBlaster's"));
	forget(not_one);
	r = open_game(not_one);
	CHECK(r && slop_close(r));
	tamper(not_one, "UPDATE meta SET value = 'older' WHERE key = 'digest'");
	CHECK(!slop_tally(&trial_game, files, 4, add_up, NULL, error, sizeof error) && strstr(error, "it is from another version of Trial"));
	CHECK(added.rows == 0);
	/* And no files come to nothing. */
	CHECK(slop_tally(&trial_game, files, 0, add_up, NULL, error, sizeof error) && added.rows == 0);
}

/* The lines that the game has written because of its log, and no others: so many of a kind, in a tick, with what it
 * adds now and what it added before. */
static long long adjusted(const char *file, const char *kind, long long tick, long long now, long long was)
{
	char statement[300];
	snprintf(statement, sizeof statement, "SELECT count(*) FROM event WHERE kind = 'adjust:%s' AND tick = %lld AND a = %lld AND b = %lld "
	         "AND actor IS NULL AND cause IS NULL AND entity = 0", kind, tick, now, was);
	return asked_of(file, statement);
}

/* What the file says of one of the things that follow from its log: what the log wants added, what the game adds, and
 * what it comes to, as wants * 1000000 + adds * 1000 + comes_to would be if none of them were less than nothing. */
static bool difficulty_is(sqlite3 *db, const char *tunable, long long wants, long long adds, long long comes_to)
{
	char statement[300];
	snprintf(statement, sizeof statement, "SELECT count(*) FROM difficulty WHERE tunable = '%s' AND wants = %lld AND adds = %lld AND comes_to = %lld",
	         tunable, wants, adds, comes_to);
	return ask(db, statement) == 1;
}

/* What the file says that the game goes by is what the world has: what each thing is tuned to, what the game adds to
 * it because of its log, and the two together.  The file is told the tick first. */
static bool tuned_is_the_world(slop_run *r)
{
	const char *w = slop_world(r);
	sqlite3 *db = slop_sqlite(r);
	char such[300];
	if (!slop_save(r) || ask(db, "SELECT count(*) FROM tuned") != trial_game.ntunables) return false;
	for (int i = 0; i < trial_game.ntunables; i++) {
		int64_t value, adds = 0;
		memcpy(&value, w + trial_game.tunables[i].offset, sizeof value);
		for (int a = 0; a < trial_game.nadjustments; a++) {
			if (trial_game.adjustments[a].tunable == i) memcpy(&adds, w + trial_game.adjustments[a].adds, sizeof adds);
		}
		snprintf(such, sizeof such, "SELECT count(*) FROM tuned WHERE name = '%s' AND value = %lld AND adds = %lld AND comes_to = %lld",
		         trial_game.tunables[i].name, (long long)value, (long long)adds, (long long)(value + adds));
		if (ask(db, such) != 1) return false;
	}
	return true;
}

static const trial_world *viewed(slop_view *v) { return slop_view_world(v); }

static void how_hard_it_is_follows_from_the_log(void)
{
	const char *file = path("follows.sqlite");
	char said[300];
	slop_run *r;
	slop_view *v;
	char error[512] = "";
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	/* Two things follow from the log in Trial.  As the game begins nothing is added to either: they are what they are
	 * tuned to. */
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM difficulty") == 2 && difficulty_is(slop_sqlite(r), "breath", 0, 0, 600));
	CHECK(difficulty_is(slop_sqlite(r), "fright", 0, 0, 200));
	CHECK(tuned_is_the_world(r) && ask(slop_sqlite(r), "SELECT sum(adds) FROM tuned") == 0 && ask(slop_sqlite(r), "SELECT comes_to FROM tuned WHERE name = 'calm'") == 50);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM difficulty WHERE id = 1 AND tunable = 'breath' AND least = 0 AND most = 300") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM difficulty WHERE id = 2 AND tunable = 'fright' AND least = -150 AND most = 0") == 1);
	CHECK(world(r)->tune.breath == 600 && world(r)->tune.fright == 200 && world(r)->tune.ease == 100 && world(r)->tune.calm == 50);
	CHECK(world(r)->adds.breath == 0 && world(r)->adds.fright == 0);
	/* A swimmer swims into the trap, and is nipped in tick 15, which costs it 200 ticks of air.  The game has not looked
	 * at its log since, so it adds nothing yet, and the file says that this is not what the log asks for. */
	play(r, "16r");
	CHECK(world(r)->trap[0].state == TRIAL_TRAP_NIPPING && world(r)->swimmer[0].air == -200 && world(r)->adds.fright == 0 && slop_save(r));
	CHECK(difficulty_is(slop_sqlite(r), "fright", -50, 0, 200));
	play(r, "4.");
	CHECK(slop_now(r) == 20 && world(r)->adds.fright == 0 && ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind LIKE 'adjust:%'") == 0);
	/* It looks once in 20 ticks, before the tick is played: so the first line of tick 21 is that 50 are taken from
	 * what a nip costs, for the one nip of the last minute.  Nobody did that: it is the game's own line, and comes of
	 * none. */
	play(r, ".");
	CHECK(slop_now(r) == 21 && world(r)->adds.fright == -50 && world(r)->adds.breath == 0);
	CHECK(adjusted(file, "fright", 21, -50, 0) == 1 && ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind LIKE 'adjust:%'") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE tick = 21 AND seq < (SELECT seq FROM event WHERE kind = 'adjust:fright')") == 0);
	/* What a nip is tuned to is as it was, in the world and in the file: the game adds to it, and writes over nothing.
	 * The file says what it adds, and what that comes to. */
	CHECK(world(r)->tune.fright == 200 && ask(slop_sqlite(r), "SELECT value FROM tunable WHERE name = 'fright'") == 200);
	CHECK(difficulty_is(slop_sqlite(r), "fright", -50, -50, 150) && difficulty_is(slop_sqlite(r), "breath", 0, 0, 600));
	CHECK(tuned_is_the_world(r) && ask(slop_sqlite(r), "SELECT count(*) FROM tuned WHERE name = 'fright' AND value = 200 AND adds = -50 AND comes_to = 150") == 1);
	/* It is told as a sentence, and it is not something that was changed from outside. */
	CHECK(slop_say(&trial_game, TRIAL_ADJUSTS + 1, 0, -50, 0, said, sizeof said)
	      && !strcmp(said, "A nip costs a swimmer less for each nip of the last minute: the game adds -50 to fright now, and added 0 before."));
	CHECK(slop_say(&trial_game, TRIAL_ADJUSTS, 0, 100, 0, said, sizeof said)
	      && !strcmp(said, "A swimmer has more air for each time that the game was gone back to: the game adds 100 to breath now, and added 0 before."));
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM story WHERE time = '0:01' AND line LIKE 'A nip costs a swimmer less for each nip%the game adds -50 to fright now, and added 0 before.'") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM difficulty WHERE says = 'A nip costs a swimmer less for each nip of the last minute.'") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM change") == 0 && ask(slop_sqlite(r), "SELECT count(*) FROM member WHERE role = 'designer'") == 0);
	CHECK(trial_game.kinds[TRIAL_ADJUSTS + 1].source == SLOP_DIFFICULTY && trial_game.kinds[TRIAL_ADJUSTS].source == SLOP_DIFFICULTY);
	CHECK(slop_kind_named(&trial_game, "adjust:fright") == TRIAL_ADJUSTS + 1 && slop_kind_named(&trial_game, "adjust:breath") == TRIAL_ADJUSTS);
	/* The file is kept, and passes.  A game that opens it finds the world where the log leads, with what the game adds,
	 * and nothing to take up. */
	CHECK(slop_close(r) && slop_check(&trial_game, file, stderr) == 0);
	r = open_game(file);
	if (!r) { failures++; return; }
	CHECK(slop_now(r) == 21 && world(r)->adds.fright == -50 && world(r)->tune.fright == 200);
	/* The swimmer goes two cells away from the trap, which holds on until tick 100, rests until tick 200, and snaps again.
	 * Then the swimmer swims into it once more.  This nip costs 150 ticks of air, and not 200. */
	play(r, "3l 176.");
	CHECK(slop_now(r) == 200 && world(r)->swimmer[0].x == 16 && world(r)->trap[0].state == TRIAL_TRAP_SNAPPING && world(r)->swimmer[0].air == -200);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind LIKE 'tune:%' OR kind LIKE 'adjust:%'") == 1);
	play(r, "2r");
	CHECK(world(r)->swimmer[0].x == 18 && world(r)->trap[0].state == TRIAL_TRAP_NIPPING && world(r)->swimmer[0].air == -350);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind = 'nip'") == 2);
	/* And the next look finds two nips in the last minute. */
	play(r, "19.");
	CHECK(slop_now(r) == 221 && world(r)->adds.fright == -100 && adjusted(file, "fright", 221, -100, -50) == 1);
	/* A minute after the first nip that one is no nip of the last minute.  Before tick 1201 the game looks at the last
	 * 1200 ticks and tick 15 is among them, and before tick 1221 it is not.  The second one, of tick 202, is. */
	play(r, "979.");
	CHECK(slop_now(r) == 1200 && world(r)->adds.fright == -100);
	play(r, "20.");
	CHECK(slop_now(r) == 1220 && world(r)->adds.fright == -100);
	play(r, ".");
	CHECK(slop_now(r) == 1221 && world(r)->adds.fright == -50 && adjusted(file, "fright", 1221, -50, -100) == 1);
	play(r, "200.");
	CHECK(slop_now(r) == 1421 && world(r)->adds.fright == 0 && adjusted(file, "fright", 1421, 0, -50) == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind LIKE 'adjust:%'") == 4 && difficulty_is(slop_sqlite(r), "fright", 0, 0, 200));
	CHECK(slop_close(r) && slop_check(&trial_game, file, stderr) == 0);

	/* Whoever goes through the game again sees what was added at every tick of it, and at the line that changed it. */
	v = slop_view_open(&trial_game, file, NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_to_tick(v, 20) && viewed(v)->adds.fright == 0);
	CHECK(slop_view_to_tick(v, 21) && viewed(v)->adds.fright == -50);
	CHECK(slop_view_to_tick(v, 1220) && viewed(v)->adds.fright == -100);
	CHECK(slop_view_to_tick(v, 1221) && viewed(v)->adds.fright == -50);
	CHECK(slop_view_to_tick(v, 700) && viewed(v)->adds.fright == -100);
	CHECK(slop_view_to_tick(v, 3) && viewed(v)->adds.fright == 0 && viewed(v)->tune.fright == 200);
	CHECK(slop_view_to_line(v, asked(v, "SELECT seq FROM event WHERE kind = 'adjust:fright' AND tick = 21")));
	CHECK(slop_view_tick(v) == 21 && !slop_view_whole(v) && viewed(v)->adds.fright == -50);
	CHECK(viewed(v)->swimmer[0].x == 19 && !*slop_view_error(v));
	slop_view_close(v);
}

/* What a statement reads of the file to answer: how SQLite says it will go about it, all its steps in one text. */
static void plan_of(sqlite3 *db, const char *statement, char *plan, size_t size)
{
	sqlite3_stmt *st = NULL;
	char asked[700];
	plan[0] = 0;
	snprintf(asked, sizeof asked, "EXPLAIN QUERY PLAN %s", statement);
	if (sqlite3_prepare_v2(db, asked, -1, &st, NULL) != SQLITE_OK) return;
	while (sqlite3_step(st) == SQLITE_ROW) {
		const char *detail = (const char *)sqlite3_column_text(st, 3);
		snprintf(plan + strlen(plan), size - strlen(plan), "%s; ", detail ? detail : "");
	}
	sqlite3_finalize(st);
}

/* Whether SQLite goes through all of the log for something, line by line: older ones call it a table when they say so. */
static bool reads_all_the_log(const char *plan) { return strstr(plan, "SCAN event") || strstr(plan, "SCAN TABLE event"); }

/* A look at the log reads no more of it than it counts.  What Trial asks about the nips of the last minute is found
 * through the index of the log by kind and tick, between two ticks, and no line of the log itself is read for it: so
 * it takes as long after a hundred hours as after one.  The same holds for a count of the last ticks as far as a
 * line.  And what is counted of all of a game is found through that index alone as well, by the game and by the file. */
static void a_look_reads_no_more_than_it_counts(void)
{
	static const char through[] = "USING COVERING INDEX event_by_kind (kind=?";
	char plan[4000];
	slop_run *r = open_game(NULL);
	if (!r) { failures++; return; }
	CHECK(trial_game.nadjustments == 2 && trial_game.adjustments[1].tunable == 5);
	plan_of(slop_sqlite(r), trial_game.adjustments[1].follows, plan, sizeof plan);
	CHECK(strstr(plan, through) && strstr(plan, "tick>?") && strstr(plan, "tick<?") && !reads_all_the_log(plan));
	plan_of(slop_sqlite(r), trial_game.adjustments[0].follows, plan, sizeof plan);
	CHECK(strstr(plan, "retry") && !strstr(plan, "event"));
	plan_of(slop_sqlite(r), "SELECT (SELECT count(*) FROM event WHERE kind = 'nip' AND seq <= ?2 AND tick > ?1 - 1200)", plan, sizeof plan);
	CHECK(strstr(plan, through) && strstr(plan, "tick>?") && !reads_all_the_log(plan));
	for (int i = 0; i < trial_game.ncounts; i++) {
		plan_of(slop_sqlite(r), trial_game.counts[i].asks, plan, sizeof plan);
		CHECK(plan[0] && !reads_all_the_log(plan) && (!strstr(plan, "event") || strstr(plan, through)));
	}
	plan_of(slop_sqlite(r), "SELECT sum(value) FROM tally", plan, sizeof plan);
	CHECK(strstr(plan, through) && !reads_all_the_log(plan) && !strstr(plan, "USING INDEX event_by_kind"));
	plan_of(slop_sqlite(r), "SELECT sum(wants) FROM difficulty", plan, sizeof plan);
	CHECK(strstr(plan, through) && strstr(plan, "tick>?") && !reads_all_the_log(plan));
	/* The question is none that only finds what it looks for: something that does read all the log says so. */
	plan_of(slop_sqlite(r), "SELECT count(*) FROM event WHERE a = 7", plan, sizeof plan);
	CHECK(reads_all_the_log(plan));
	CHECK(slop_close(r));
}

/* What the game adds stays between its least and its most, is steered by what else can be tuned, and leaves what
 * somebody tunes by hand to them. */
static void what_follows_is_kept_in_bounds(void)
{
	const char *file = path("bounds.sqlite");
	slop_run *r;
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	/* Somebody has every nip of the last minute take 1000 ticks off what a nip costs.  After one nip that would be
	 * 1000 less, and it is the most that the game takes off: 150. */
	CHECK(sql(r, "UPDATE tunable SET value = 1000 WHERE name = 'calm'", NULL, 0));
	play(r, "16r 5.");
	CHECK(slop_now(r) == 21 && world(r)->tune.calm == 1000 && world(r)->adds.fright == -150 && adjusted(file, "fright", 21, -150, 0) == 1);
	CHECK(difficulty_is(slop_sqlite(r), "fright", -150, -150, 50));
	CHECK(tuned_is_the_world(r));
	/* And has it add to it: then a nip would cost more than it is tuned to, and the game adds nothing, which is the
	 * most that it adds.  That is a line of its own, back from 150 less. */
	CHECK(sql(r, "UPDATE tunable SET value = -1000 WHERE name = 'calm'", NULL, 0));
	play(r, "20.");
	CHECK(slop_now(r) == 41 && world(r)->adds.fright == 0 && adjusted(file, "fright", 41, 0, -150) == 1);
	/* With nothing taken off for a nip, nothing follows from one. */
	CHECK(sql(r, "UPDATE tunable SET value = 0 WHERE name = 'calm'", NULL, 0));
	play(r, "40.");
	CHECK(world(r)->adds.fright == 0 && ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind LIKE 'adjust:%'") == 2);
	/* Somebody tunes by hand what the game adds to.  That is theirs, and stays: the game goes on adding what the log
	 * says, to whatever it is tuned to. */
	CHECK(sql(r, "UPDATE tunable SET value = 50 WHERE name = 'calm'", NULL, 0) && sql(r, "UPDATE tunable SET value = 70 WHERE name = 'fright'", NULL, 0));
	play(r, ".");
	CHECK(slop_now(r) == 82 && world(r)->tune.fright == 70 && world(r)->adds.fright == 0);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM change WHERE kind = 'tune:fright' AND tick = 82 AND now = 70 AND was = 200 AND actor = 'tests'") == 1);
	play(r, "19.");
	CHECK(slop_now(r) == 101 && world(r)->tune.fright == 70 && world(r)->adds.fright == -50 && adjusted(file, "fright", 101, -50, 0) == 1);
	CHECK(difficulty_is(slop_sqlite(r), "fright", -50, -50, 20));
	CHECK(tuned_is_the_world(r) && ask(slop_sqlite(r), "SELECT count(*) FROM tuned WHERE name = 'fright' AND value = 70 AND adds = -50 AND comes_to = 20") == 1);
	/* The same from outside, in the very tick before which the game looks: both are in the log, the change first, and
	 * neither undoes the other. */
	play(r, "19.");
	CHECK(slop_now(r) == 120 && try_from_outside(file, "UPDATE tunable SET value = 30 WHERE name = 'breath'; UPDATE tunable SET value = 40 WHERE name = 'calm'", NULL, 0) == SQLITE_OK);
	play(r, ".");
	CHECK(slop_now(r) == 121 && world(r)->tune.breath == 30 && world(r)->adds.breath == 0 && world(r)->adds.fright == -40);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE tick = 121 AND kind = 'tune:calm' AND a = 40 AND b = 50 AND actor IS NOT NULL "
	                          "AND seq + 1 = (SELECT seq FROM event WHERE kind = 'adjust:fright' AND tick = 121 AND a = -40 AND b = -50)") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT value FROM tunable WHERE name = 'breath'") == 30 && ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind = 'adjust:breath'") == 0);
	/* With 30 ticks of air the swimmer, which was nipped in tick 15 and has not breathed since, is long out of it. */
	play(r, ".");
	CHECK(world(r)->swimmer[0].state == TRIAL_SWIMMER_DROWNED);
	CHECK(slop_close(r) && slop_check(&trial_game, file, stderr) == 0);
}

/* What a player sees of the air that a swimmer has left, in seconds */
static long long air_left(const void *w)
{
	char line[80];
	long long air = -1;
	trial_game.status(w, line, sizeof line);
	sscanf(line, "air %lld", &air);
	return air;
}

/* The game is gentler with a swimmer that had to go back: each time, it has 100 ticks of air more, up to 300. */
static void a_swimmer_that_went_back_has_more_air(void)
{
	char files[6][600], error[512] = "";
	static const int64_t back_to[] = { 0, 25, 45, 70, 85, 88 };     /* the tick of each file that the next is taken from */
	slop_run *r;
	slop_view *v;
	for (int i = 0; i < 6; i++) {
		char name[40];
		snprintf(name, sizeof name, "back-%d.sqlite", i + 1);
		snprintf(files[i], sizeof files[i], "%s", path(name));
		forget(files[i]);
	}
	r = open_game(files[0]);
	if (!r) { failures++; return; }
	play(r, "3r 27.");
	/* It begins under the surface, and has not been up for air: 30 ticks of its 600 are gone. */
	CHECK(slop_now(r) == 30 && world(r)->adds.breath == 0 && world(r)->swimmer[0].air == 0 && air_left(world(r)) == (600 - 30) / 20 && slop_close(r));
	for (int i = 1; i < 6; i++) {
		long long had = 100 * (i - 1) > 300 ? 300 : 100 * (i - 1);      /* what was added in the world that is taken */
		long long has = 100 * i > 300 ? 300 : 100 * i;                  /* and what is once the game has looked */
		int64_t at = back_to[i], looks = (at / 20 + (at % 20 ? 1 : 0)) * 20;       /* which is before this tick + 1 */
		char such[200];
		v = slop_view_open(&trial_game, files[i - 1], NULL, NULL, error, sizeof error);
		if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
		CHECK(slop_view_to_tick(v, at) && viewed(v)->adds.breath == had && slop_view_from_here(v, files[i], error, sizeof error));
		slop_view_close(v);
		/* The file that is taken passes: the log up to there was written before the game was gone back to this time,
		 * and it is played again as it was then.  What is tuned is what it was: the game has written over nothing. */
		CHECK(slop_check(&trial_game, files[i], stderr) == 0 && gone_back(files[i], NULL) == i);
		CHECK(asked_of(files[i], "SELECT value FROM tunable WHERE name = 'breath'") == 600);
		r = open_game(files[i]);
		if (!r) { failures++; return; }
		CHECK(slop_now(r) == at && world(r)->adds.breath == had && world(r)->tune.breath == 600);
		play_until(r, looks);
		CHECK(world(r)->adds.breath == had);
		/* When the game next looks at its log, it finds that it was gone back to once more. */
		play(r, ".");
		CHECK(slop_now(r) == looks + 1 && world(r)->adds.breath == has);
		CHECK(adjusted(files[i], "breath", looks + 1, has, had) == (has != had));
		snprintf(such, sizeof such, "SELECT count(*) FROM event WHERE kind = 'adjust:breath' AND tick > %lld", (long long)at);
		CHECK(asked_of(files[i], such) == (has != had));
		play_until(r, 110);
		/* And that is air that the swimmer has: what somebody who plays sees of it is so much more. */
		CHECK(world(r)->adds.breath == has && world(r)->swimmer[0].air == 0 && air_left(world(r)) == (600 + has - 110) / 20);
		CHECK(slop_save(r) && tallied(slop_sqlite(r), "back") == i && difficulty_is(slop_sqlite(r), "breath", has, has, 600 + has));
		CHECK(tuned_is_the_world(r) && ask(slop_sqlite(r), "SELECT adds FROM tuned WHERE name = 'breath'") == has);
		CHECK(slop_close(r) && slop_check(&trial_game, files[i], stderr) == 0);
	}
	/* Four times and five are no more than three: 300 is the most. */
	CHECK(asked_of(files[4], "SELECT adds FROM difficulty WHERE tunable = 'breath'") == 300 && asked_of(files[5], "SELECT max(id) FROM retry") == 5);
	CHECK(asked_of(files[5], "SELECT count(*) FROM event WHERE kind = 'adjust:breath'") == 3);
	CHECK(asked_of(files[5], "SELECT sum(tick * 10000 + a) FROM event WHERE kind = 'adjust:breath'") == 410100 + 610200 + 810300);
	/* In the last file nothing was added until the game was first gone back to, and whoever goes through it sees that. */
	v = slop_view_open(&trial_game, files[5], NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_to_tick(v, 40) && viewed(v)->adds.breath == 0);
	CHECK(slop_view_to_tick(v, 41) && viewed(v)->adds.breath == 100);
	CHECK(slop_view_to_tick(v, 61) && viewed(v)->adds.breath == 200);
	CHECK(slop_view_to_tick(v, 81) && viewed(v)->adds.breath == 300);
	CHECK(slop_view_to_tick(v, 60) && viewed(v)->adds.breath == 100);
	slop_view_close(v);
	/* A file that is taken at the very tick before which the game looks has what was added at that tick, and gets all
	 * that follows from having gone back twice at once: the second file added nothing in tick 40, and 100 in tick 41. */
	forget(files[0]);
	v = slop_view_open(&trial_game, files[1], NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_to_tick(v, 40) && slop_view_from_here(v, files[0], error, sizeof error));
	slop_view_close(v);
	r = open_game(files[0]);
	if (!r) { failures++; return; }
	CHECK(slop_now(r) == 40 && world(r)->adds.breath == 0);
	play(r, ".");
	CHECK(world(r)->adds.breath == 200 && adjusted(files[0], "breath", 41, 200, 0) == 1);
	CHECK(slop_close(r) && slop_check(&trial_game, files[0], stderr) == 0);

	/* Somebody who wants none of that says so, and then nothing follows from going back.  And somebody who gives the
	 * swimmer less air by hand has that, with what the game adds on top of it. */
	forget(files[0]), forget(files[1]), forget(files[2]);
	r = open_game(files[0]);
	if (!r) { failures++; return; }
	CHECK(sql(r, "UPDATE tunable SET value = 0 WHERE name = 'ease'", NULL, 0));
	play(r, "30.");
	CHECK(slop_close(r));
	v = slop_view_open(&trial_game, files[0], NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_to_tick(v, 25) && slop_view_from_here(v, files[1], error, sizeof error));
	slop_view_close(v);
	r = open_game(files[1]);
	if (!r) { failures++; return; }
	play(r, "40.");
	CHECK(world(r)->adds.breath == 0 && ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind LIKE 'adjust:%'") == 0);
	CHECK(sql(r, "UPDATE tunable SET value = 7 WHERE name = 'ease'", NULL, 0) && sql(r, "UPDATE tunable SET value = 200 WHERE name = 'breath'", NULL, 0));
	play(r, "20.");
	CHECK(slop_now(r) == 85 && world(r)->tune.breath == 200 && world(r)->adds.breath == 7 && adjusted(files[1], "breath", 81, 7, 0) == 1);
	CHECK(slop_save(r) && difficulty_is(slop_sqlite(r), "breath", 7, 7, 207) && air_left(world(r)) == (207 - 85) / 20);
	CHECK(slop_close(r) && slop_check(&trial_game, files[1], stderr) == 0);
}

/* The edges of what the log is asked: the tick that a look counts up to, the first tick of a minute, the tick that a
 * game was gone back to, and which time that was. */
static void what_follows_is_exact_at_its_edges(void)
{
	char files[7][600], error[512] = "";
	int64_t value = 0;
	slop_run *r;
	slop_view *v;
	for (int i = 0; i < 7; i++) {
		char name[40];
		snprintf(name, sizeof name, "edge-%d.sqlite", i + 1);
		snprintf(files[i], sizeof files[i], "%s", path(name));
		forget(files[i]);
	}
	/* A nip in tick 20, the very tick before the game looks.  That look counts it, since tick 20 has been played: the
	 * first line of tick 21 says so. */
	r = open_game(files[0]);
	if (!r) { failures++; return; }
	play(r, "14r 5. r");
	CHECK(slop_now(r) == 20 && slop_save(r) && ask(slop_sqlite(r), "SELECT tick FROM event WHERE kind = 'nip'") == 20);
	CHECK(world(r)->adds.fright == 0);
	play(r, ".");
	CHECK(slop_now(r) == 21 && world(r)->adds.fright == -50 && adjusted(files[0], "fright", 21, -50, 0) == 1);
	/* The last minute of a game of which 1200 ticks have been played is ticks 1 to 1200, and tick 20 is in it.  Of one
	 * of which 1220 have been played it is ticks 21 to 1220, and tick 20 is not: so the nip counts for the last time
	 * before tick 1201, and before tick 1221 it does not. */
	play(r, "1179.");
	CHECK(slop_now(r) == 1200 && world(r)->adds.fright == -50);
	play(r, "20.");
	CHECK(slop_now(r) == 1220 && world(r)->adds.fright == -50 && slop_save(r));
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind LIKE 'adjust:%'") == 1 && difficulty_is(slop_sqlite(r), "fright", 0, -50, 150));
	play(r, ".");
	CHECK(slop_now(r) == 1221 && world(r)->adds.fright == 0 && adjusted(files[0], "fright", 1221, 0, -50) == 1);
	CHECK(slop_close(r) && slop_check(&trial_game, files[0], stderr) == 0);

	/* A nip in tick 21, the first tick of the minute that a game has behind it once 1220 ticks have been played.  So it
	 * still counts before tick 1221, and before tick 1241 it does not. */
	r = open_game(files[6]);
	if (!r) { failures++; return; }
	play(r, "14r 6. r");
	CHECK(slop_now(r) == 21 && slop_save(r) && ask(slop_sqlite(r), "SELECT tick FROM event WHERE kind = 'nip'") == 21);
	play(r, "19.");
	CHECK(slop_now(r) == 40 && world(r)->adds.fright == 0);
	play(r, ".");
	CHECK(slop_now(r) == 41 && world(r)->adds.fright == -50 && adjusted(files[6], "fright", 41, -50, 0) == 1);
	play(r, "1180.");
	CHECK(slop_now(r) == 1221 && world(r)->adds.fright == -50);
	play(r, "19.");
	CHECK(slop_now(r) == 1240 && world(r)->adds.fright == -50);
	play(r, ".");
	CHECK(slop_now(r) == 1241 && world(r)->adds.fright == 0 && adjusted(files[6], "fright", 1241, 0, -50) == 1);
	CHECK(slop_close(r) && slop_check(&trial_game, files[6], stderr) == 0);

	/* A game that is gone back to as it was after tick 41, which is the tick after a look.  That look, before tick 41,
	 * was of a game that had not been gone back to, and it is played again so: the file passes, with nothing added.
	 * The next look, before tick 61, finds that it was. */
	r = open_game(files[1]);
	if (!r) { failures++; return; }
	play(r, "3r 60.");
	CHECK(slop_now(r) == 63 && world(r)->adds.breath == 0 && slop_close(r));
	v = slop_view_open(&trial_game, files[1], NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_to_tick(v, 41) && slop_view_from_here(v, files[2], error, sizeof error));
	slop_view_close(v);
	CHECK(slop_check(&trial_game, files[2], stderr) == 0 && asked_of(files[2], "SELECT count(*) FROM event WHERE kind LIKE 'adjust:%'") == 0);
	r = open_game(files[2]);
	if (!r) { failures++; return; }
	CHECK(slop_now(r) == 41 && world(r)->adds.breath == 0);
	play(r, "19.");
	CHECK(slop_now(r) == 60 && world(r)->adds.breath == 0);
	play(r, ".");
	CHECK(slop_now(r) == 61 && world(r)->adds.breath == 100 && adjusted(files[2], "breath", 61, 100, 0) == 1);
	CHECK(slop_close(r) && slop_check(&trial_game, files[2], stderr) == 0);

	/* A game that is gone back to as it was after tick 50, played on to tick 70, and then gone back to as it was after
	 * tick 20, which is before the first time.  It was gone back to twice all the same, and from tick 20 on that is
	 * what its file says: twice, and not the once that is at or before tick 20 in its table of them. */
	r = open_game(files[3]);
	if (!r) { failures++; return; }
	play(r, "3r 77.");
	CHECK(slop_now(r) == 80 && slop_close(r));
	v = slop_view_open(&trial_game, files[3], NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_to_tick(v, 50) && slop_view_from_here(v, files[4], error, sizeof error));
	slop_view_close(v);
	r = open_game(files[4]);
	if (!r) { failures++; return; }
	play(r, "20.");
	CHECK(slop_now(r) == 70 && world(r)->adds.breath == 100 && adjusted(files[4], "breath", 61, 100, 0) == 1 && slop_close(r));
	v = slop_view_open(&trial_game, files[4], NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_to_tick(v, 20) && viewed(v)->adds.breath == 0 && slop_view_from_here(v, files[5], error, sizeof error));
	slop_view_close(v);
	CHECK(slop_check(&trial_game, files[5], stderr) == 0);
	CHECK(asked_of(files[5], "SELECT sum(id * 1000 + tick) FROM retry") == 1050 + 2020 && asked_of(files[5], "SELECT value FROM tally WHERE name = 'back'") == 2);
	r = open_game(files[5]);
	if (!r) { failures++; return; }
	CHECK(slop_now(r) == 20 && world(r)->adds.breath == 0 && slop_counted(r, 6, &value) && value == 2);
	play(r, ".");
	CHECK(slop_now(r) == 21 && world(r)->adds.breath == 200 && adjusted(files[5], "breath", 21, 200, 0) == 1);
	play(r, "40.");
	CHECK(slop_now(r) == 61 && world(r)->adds.breath == 200 && slop_save(r) && ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind LIKE 'adjust:%'") == 1);
	CHECK(slop_close(r) && slop_check(&trial_game, files[5], stderr) == 0);
	/* Whoever goes through that file is told the same: not gone back to before tick 20, and twice from then on. */
	v = slop_view_open(&trial_game, files[5], NULL, NULL, error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_to_tick(v, 19) && slop_view_counted(v, 6, &value) && value == 0);
	CHECK(slop_view_to_tick(v, 20) && slop_view_counted(v, 6, &value) && value == 2 && viewed(v)->adds.breath == 0);
	CHECK(slop_view_to_tick(v, 21) && slop_view_counted(v, 6, &value) && value == 2 && viewed(v)->adds.breath == 200);
	CHECK(slop_view_to_tick(v, 55) && slop_view_counted(v, 6, &value) && value == 2);
	slop_view_close(v);
}

/* What the game adds is in the log, and a log is held to it like to everything else that the game writes. */
static void a_log_is_held_to_what_the_game_adds(void)
{
	const char *file;
	char error[700] = "", line[700];
	FILE *said;
	slop_run *r;
#define REPORT(of) (said = fopen(path("said.txt"), "w+"), slop_check(&trial_game, of, said), rewind(said), \
                    (fgets(line, sizeof line, said) ? (void)0 : (void)(line[0] = 0)), fclose(said), line)
	/* The walk has one such line: in tick 21, for the nip of tick 15. */
	file = walked("tuned-other.sqlite");
	CHECK(adjusted(file, "fright", 21, -50, 0) == 1 && slop_check(&trial_game, file, stderr) == 0);
	tamper(file, "UPDATE event SET a = -60 WHERE kind = 'adjust:fright'");
	CHECK(slop_check(&trial_game, file, NULL) == 1 && strstr(REPORT(file), "adjust:fright in tick 21: what it carries, or what it comes of, is not what the game writes"));
	/* One that is not there: the game writes it, and the file has another line in its place. */
	file = walked("tuned-missing.sqlite");
	tamper(file, "PRAGMA foreign_keys = OFF; DELETE FROM event WHERE kind = 'adjust:fright'");
	CHECK(slop_check(&trial_game, file, NULL) == 1 && strstr(REPORT(file), "where the game writes line 29, adjust:fright in tick 21"));
	/* One in another tick than the one before which the game looks. */
	file = walked("tuned-early.sqlite");
	tamper(file, "UPDATE event SET tick = 20 WHERE kind = 'adjust:fright'");
	CHECK(slop_check(&trial_game, file, NULL) == 1 && strstr(REPORT(file), "the file's log has line 29, adjust:fright in tick 20, where the game writes"));
	/* One that the game does not write: nothing has happened that anything follows from. */
	file = path("tuned-forged.sqlite");
	forget(file);
	r = open_game(file);
	if (!r) { failures++; return; }
	play(r, "3r 40.");
	CHECK(slop_close(r));
	tamper(file, "INSERT INTO event (seq, tick, actor, kind, entity, a, b) SELECT max(seq) + 1, 43, NULL, 'adjust:breath', 0, 300, 0 FROM event");
	CHECK(slop_check(&trial_game, file, NULL) == 1 && strstr(REPORT(file), "adjust:breath in tick 43, which the game does not write"));
	/* Nor is it something that anybody can have done: it does not come from outside. */
	tamper(file, "INSERT INTO actor (name, kind) VALUES ('mallory', 'person'); "
	             "UPDATE event SET actor = (SELECT id FROM actor WHERE name = 'mallory') WHERE kind = 'adjust:breath'");
	CHECK(slop_check(&trial_game, file, NULL) == 1 && strstr(REPORT(file), "adjust:breath in tick 43, is nothing that can come from outside then"));
	CHECK(slop_open(&trial_game, file, "tests", "program", error, sizeof error) == NULL && strstr(error, "its log does not lead to a world"));
	/* What is tuned, changed in the file while no game ran, is a change from outside like any other: the game takes it
	 * up when it opens the file, and what it adds is as before. */
	file = walked("tuned-since.sqlite");
	tamper(file, "UPDATE tunable SET value = 999 WHERE name = 'fright'");
	CHECK(slop_check(&trial_game, file, NULL) == 1 && strstr(REPORT(file), "fright is 999 in the file, and 200 where its log leads"));
	r = open_game(file);
	if (!r) { failures++; return; }
	CHECK(slop_now(r) == 64 && world(r)->tune.fright == 200 && world(r)->adds.fright == -50);
	play(r, "17.");
	CHECK(slop_now(r) == 81 && world(r)->tune.fright == 999 && world(r)->adds.fright == -50);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM change WHERE kind = 'tune:fright' AND tick = 65 AND now = 999 AND was = 200") == 1);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event WHERE kind LIKE 'adjust:%'") == 1 && difficulty_is(slop_sqlite(r), "fright", -50, -50, 949));
	CHECK(slop_close(r) && slop_check(&trial_game, file, stderr) == 0);
#undef REPORT
}

/* The log is the same whoever else writes to the file meanwhile: the game looks at it when all that it has played is
 * in the file, and not before. */
static void what_follows_does_not_depend_on_who_else_writes(void)
{
	const char *calm = path("calm.sqlite"), *busy = path("busy.sqlite");
	sqlite3 *other = NULL;
	slop_run *r;
	int waited = 0;
	forget(calm), forget(busy);
	r = open_game(calm);
	if (!r) { failures++; return; }
	play(r, "16r 14.");
	CHECK(slop_now(r) == 30 && world(r)->adds.fright == -50 && slop_close(r));
	/* The same game, but somebody holds the file from tick 18 on, through the tick before which the game looks. */
	r = open_game(busy);
	if (!r) { failures++; return; }
	play(r, "16r 2.");
	CHECK(sqlite3_open(busy, &other) == SQLITE_OK && sqlite3_exec(other, "BEGIN IMMEDIATE", NULL, NULL, NULL) == SQLITE_OK);
	/* A tick in which nothing happens is not written at once, so the game plays on to tick 20, which is a full second,
	 * and waits there with what it has not written.  It does not look at the log, and adds nothing. */
	for (int i = 0; i < 8; i++) {
		CHECK(slop_tick(r));
		if (slop_waiting(r)) waited++;
	}
	CHECK(waited && slop_waiting(r) && slop_now(r) == 20 && world(r)->adds.fright == 0);
	CHECK(sqlite3_exec(other, "COMMIT", NULL, NULL, NULL) == SQLITE_OK);
	sqlite3_close(other);
	play(r, "10.");
	CHECK(slop_now(r) == 30 && world(r)->adds.fright == -50 && slop_close(r));
	CHECK(same_game(calm, busy) && print_in(calm, the_log) == print_in(busy, the_log) && adjusted(busy, "fright", 21, -50, 0) == 1);
	CHECK(slop_check(&trial_game, calm, stderr) == 0 && slop_check(&trial_game, busy, stderr) == 0);
}

/* Somebody watches a game while it is played, across a tick before which the game looks at its log. */
static void what_the_game_adds_is_watched(void)
{
	const char *file = path("tuned-watched.sqlite"), *on = path("tuned-watched-on.sqlite");
	char error[512] = "";
	slop_run *r;
	slop_view *v;
	forget(file), forget(on);
	r = open_game(file);
	if (!r) { failures++; return; }
	play(r, "16r");
	CHECK(slop_save(r));
	v = slop_view_open(&trial_game, file, "nadia", "person", error, sizeof error);
	if (!v) { failures++; fprintf(stderr, "%s\n", error); return; }
	CHECK(slop_view_ticks(v) == 16 && viewed(v)->adds.fright == 0);
	play(r, "10.");
	CHECK(slop_save(r) && slop_view_follow(v) && slop_view_ticks(v) == 26 && !*slop_view_error(v));
	CHECK(slop_view_to_tick(v, 26) && viewed(v)->adds.fright == -50);
	CHECK(slop_view_to_tick(v, 20) && viewed(v)->adds.fright == 0);
	/* The game is played on from where the viewer is, in a file of its own, and there the same follows again. */
	CHECK(slop_view_from_here(v, on, error, sizeof error));
	slop_view_close(v);
	CHECK(slop_close(r) && slop_check(&trial_game, file, stderr) == 0);
	r = open_game(on);
	if (!r) { failures++; return; }
	play(r, ".");
	/* It was gone back to as well, so there is more air too: both are in the log before anything else of tick 21, in
	 * the order in which the game looks at them. */
	CHECK(slop_now(r) == 21 && world(r)->adds.fright == -50 && world(r)->adds.breath == 100);
	CHECK(ask(slop_sqlite(r), "SELECT count(*) FROM event AS first JOIN event AS second ON second.seq = first.seq + 1 "
	                          "WHERE first.kind = 'adjust:breath' AND second.kind = 'adjust:fright' AND first.tick = 21 AND second.tick = 21") == 1);
	CHECK(slop_close(r) && slop_check(&trial_game, on, stderr) == 0);
}

int main(int argc, char **argv)
{
	if (argc != 2) {
		fprintf(stderr, "usage: %s DIRECTORY\n", argv[0]);
		return 2;
	}
	snprintf(folder, sizeof folder, "%s", argv[1]);
	the_start();
	it_can_be_won();
	hunger();
	air();
	thorn();
	only_inputs_are_taken();
	a_file_keeps_it();
	a_tampered_file_does_not_pass();
	the_file_holds_its_own();
	boxes_are_generous();
	touching_is_a_point_in_common();
	boxes_decide_who_is_hit();
	a_trap();
	what_the_boxes_come_to();
	statements_of_sql();
	the_world_is_changed_from_outside();
	changes_while_no_game_runs();
	a_change_in_the_middle_of_a_tick();
	the_world_waits();
	somebody_with_a_name();
	one_game_at_a_time();
	a_game_is_gone_through_again();
	a_line_at_a_time();
	a_game_is_watched_while_it_is_played();
	what_a_view_does_not_open();
	a_game_is_played_on_from_a_tick();
	going_back_and_trying_again();
	what_is_not_played_on();
	what_the_log_comes_to();
	what_the_log_came_to_by_then();
	what_several_games_come_to();
	how_hard_it_is_follows_from_the_log();
	a_look_reads_no_more_than_it_counts();
	what_follows_is_exact_at_its_edges();
	what_follows_is_kept_in_bounds();
	a_swimmer_that_went_back_has_more_air();
	a_log_is_held_to_what_the_game_adds();
	what_follows_does_not_depend_on_who_else_writes();
	what_the_game_adds_is_watched();
	monkeys();
	if (failures) {
		fprintf(stderr, "%d of %d checks have failed.\n", failures, checks);
		return 1;
	}
	printf("Trial: %d checks, on SQLite %s.\n", checks, sqlite3_libversion());
	return 0;
}
