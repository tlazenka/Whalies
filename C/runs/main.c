/*
 * gray-whale-c-runs -- looks into an SQLite file of runs, and puts recordings in.
 *
 *     gray-whale-c-runs FILE                       what is in it
 *     gray-whale-c-runs FILE import TRACE...       recordings of the original (Recordings/traces, unpacked)
 *     gray-whale-c-runs FILE replay [RUN...]       plays them again, all if none is given: does the game do the same?
 *     gray-whale-c-runs FILE script RUN            what the game was given in it, as a script for any front end, or the original
 *     gray-whale-c-runs FILE sql QUERY [VALUE...]  asks something, with these values for ?1, ?2 ...
 *
 * QUERY is a question in SQL, or the name of a file that has one, such as those in queries/, or - for standard input.  FILE is
 * made if it isn't there.  Any other program that reads SQLite can ask as well.
 */
#include <stdlib.h>
#include <string.h>

#include "whaley_runs.h"

/* ---- questions ---- */

static int columns_of(const char *text)
{
	int n = 0;
	for (; *text; text++) if ((*text & 0xC0) != 0x80) n++;
	return n;
}

/* The answer as a table, with as much room for each column as it takes */
static int ask(whaley_runs *r, const char *question, int nvalues, char **values)
{
	sqlite3 *db = whaley_runs_sqlite(r);
	while (question && *question) {
		sqlite3_stmt *st;
		if (sqlite3_prepare_v2(db, question, -1, &st, &question) != SQLITE_OK) break;
		if (!st) return 0;                       /* only a comment, or nothing */
		for (int i = 0; i < nvalues && i < sqlite3_bind_parameter_count(st); i++) {
			char *end;
			long long whole = strtoll(values[i], &end, 10);
			if (*values[i] && !*end) sqlite3_bind_int64(st, i + 1, whole);
			else sqlite3_bind_text(st, i + 1, values[i], -1, SQLITE_STATIC);
		}
		int cols = sqlite3_column_count(st), rows = 0, room = 0, status;
		char **cells = NULL;
		int *widths = calloc((size_t)cols + 1, sizeof *widths), *numbers = calloc((size_t)cols + 1, sizeof *numbers);
		for (int row = 0; ; row++) {
			if ((row || !cols) && (status = sqlite3_step(st)) != SQLITE_ROW) break;
			if (!cols) continue;
			if ((rows + 1) * cols > room) {
				room = (rows + 1) * cols * 2;
				cells = realloc(cells, sizeof *cells * (size_t)room);
			}
			if (!cells || !widths || !numbers) abort();
			for (int k = 0; k < cols; k++) {
				const char *text = row ? (const char *)sqlite3_column_text(st, k) : sqlite3_column_name(st, k);
				char *copy = malloc(strlen(text ? text : "") + 1);
				if (!copy) abort();
				strcpy(copy, text ? text : "");
				cells[rows * cols + k] = copy;
				if (columns_of(copy) > widths[k]) widths[k] = columns_of(copy);
				if (row && text) numbers[k] |= sqlite3_column_type(st, k) == SQLITE_TEXT ? 2 : 1;
			}
			rows++;
		}
		for (int row = 0; row < rows && cols; row++) {
			for (int k = 0; k < cols; k++) {
				const char *text = cells[row * cols + k];
				int fill = widths[k] - columns_of(text);
				if (numbers[k] == 1) printf("%*s%s%s", fill, "", text, k < cols - 1 ? "  " : "");
				else printf("%s%*s", text, k < cols - 1 ? fill + 2 : 0, "");
			}
			printf("\n");
		}
		for (int i = 0; i < rows * cols; i++) free(cells[i]);
		free(cells);
		free(widths);
		free(numbers);
		if (sqlite3_finalize(st) != SQLITE_OK) break;
	}
	if (sqlite3_errcode(db) != SQLITE_OK && sqlite3_errcode(db) != SQLITE_DONE) {
		fprintf(stderr, "%s\n", sqlite3_errmsg(db));
		return 1;
	}
	return 0;
}

/* The question, whichever way it was given; NULL if that file isn't there */
static char *read_question(const char *given)
{
	size_t n = 0, room = 0, got, length = strlen(given);
	bool named = length > 4 && !strcmp(given + length - 4, ".sql");
	char *text = NULL;
	FILE *f = named ? fopen(given, "r") : stdin;
	if (!f) { perror(given); return NULL; }
	if (!named && strcmp(given, "-")) {
		text = malloc(length + 1);
		if (!text) abort();
		return strcpy(text, given);
	}
	do {
		if (n + 4096 > room) { room = (n + 4096) * 2; text = realloc(text, room); }
		if (!text) abort();
		got = fread(text + n, 1, room - n - 1, f);
		n += got;
	} while (got);
	text[n] = 0;
	if (f != stdin) fclose(f);
	return text;
}

static const char summary[] =
	"SELECT run.id AS run, player || coalesce(', with ' || guard, '') AS player, game, "
	"  iif(start_level, 'level ' || start_level, 'menu') AS start, printf('%d:%02d', refreshes / 3600, refreshes / 60 % 60) AS time, "
	"  (SELECT count(*) FROM input WHERE input.run = run.id) AS input, "
	"  (SELECT count(*) FROM life WHERE life.run = run.id) AS lives, "
	"  (SELECT count(*) FROM event WHERE event.run = run.id AND kind = 'coinCollected') AS coins, "
	"  (SELECT count(*) FROM event WHERE event.run = run.id AND kind = 'levelCompleted') AS goals "
	"FROM run ORDER BY run.id";

/* ---- recordings of the original ---- */

typedef struct { unsigned long long key, value; } item;
static item *items;
static size_t nitems, capitems;

/* the state of the original, item by item: how the digest changes with this one (value NULL: it is gone) */
static unsigned long long changed(const char *key, size_t length, const char *value)
{
	if (nitems * 2 >= capitems) {
		item *old = items;
		size_t n = capitems;
		capitems = n ? n * 2 : 16384;
		items = calloc(capitems, sizeof *items);
		if (!items) abort();
		for (size_t i = 0; i < n; i++) {
			size_t h = old[i].key % capitems;
			if (!old[i].key) continue;
			while (items[h].key) h = (h + 1) % capitems;
			items[h] = old[i];
		}
		free(old);
	}
	unsigned long long name = whaley_runs_item(key, length, "") | 1;
	unsigned long long now = value ? whaley_runs_item(key, length, value) : 0;
	size_t h = name % capitems;
	while (items[h].key && items[h].key != name) h = (h + 1) % capitems;
	if (!items[h].key) { items[h].key = name; nitems++; }
	unsigned long long before = items[h].value;
	items[h].value = now;
	return now - before;
}

/* The digest of the original's state after each frame that it drew, by the number of the refresh; 0 where it drew none */
static unsigned long long *digests_of(const char *path, long *refreshes)
{
	static char line[65536];
	unsigned long long *digests = NULL, sum = 0;
	long n = 0, room = 0;
	bool drew = false;
	FILE *f = fopen(path, "r");
	if (!f) { perror(path); return NULL; }
	if (items) memset(items, 0, sizeof *items * capitems);
	nitems = 0;
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (line[0] == 'S' && line[1] == ' ') {
			char *key = line + 2, *is = strchr(key, '=');
			if (*key == '-') sum += changed(key + 1, strlen(key + 1), NULL);
			else if (is) sum += changed(key, (size_t)(is - key), is + 1);
			continue;
		}
		if (strchr("VIAE", line[0]) && drew) { digests[n] = sum; drew = false; }        /* that was all of the state after the frame */
		if (line[0] == 'V' && line[1] == ' ') n++;
		if (n >= room) {
			digests = realloc(digests, sizeof *digests * (size_t)(room = n * 2 + 1024));
			if (!digests) abort();
			memset(digests + n, 0, sizeof *digests * (size_t)(room - n));
		}
		if (line[0] == 'F' && line[1] == ' ') drew = true;
	}
	fclose(f);
	*refreshes = n;
	return digests;
}

static const char *name_of(const char *path)
{
	static char name[64];
	const char *slash = strrchr(path, '/');
	snprintf(name, sizeof name, "%s", slash ? slash + 1 : path);
	if (strrchr(name, '.')) *strrchr(name, '.') = 0;
	return name;
}

static int import(whaley_runs *r, const char *path)
{
	session s = { 0 };
	whaley_config cfg = { 0 };
	long refreshes = 0, frames = 0, same = 0;
	unsigned long long *digests = digests_of(path, &refreshes);
	if (!digests || !session_open_recording(&s, path, &cfg)) return 1;
	session_start(&s, &cfg, false, false);
	long long run = whaley_runs_record(r, &s, &cfg, name_of(path));
	if (!run) return 1;
	whaley_runs_of_original(r);
	session_tell(&s);
	session_play_recording(&s, path);
	whaley_runs_start(r, run, &cfg);                 /* and so the recording is over */
	session_end(&s);

	sqlite3_stmt *st = NULL;
	sqlite3_prepare_v2(whaley_runs_sqlite(r), "SELECT refresh, digest FROM frame WHERE run = ?", -1, &st, NULL);
	sqlite3_bind_int64(st, 1, run);
	while (sqlite3_step(st) == SQLITE_ROW) {
		long at = (long)sqlite3_column_int64(st, 0);
		frames++;
		if (at <= refreshes && (unsigned long long)sqlite3_column_int64(st, 1) == digests[at]) same++;
	}
	sqlite3_finalize(st);
	for (long i = 0; i <= refreshes; i++) if (digests[i]) frames--;
	free(digests);
	printf("run %lld: %s, %ld frames%s\n", run, name_of(path), same, frames ? ", NOT THE SAME as the original's" : "");
	return frames || same == 0;
}

/* ---- playing runs again ---- */

static whaley_runs *file;
static sqlite3_stmt *frames, *lines;
static long nframes, nlines, wrong;

static void compare(session *s, int drew)
{
	if (!drew) return;
	nframes++;
	if (sqlite3_step(frames) != SQLITE_ROW || sqlite3_column_int64(frames, 0) != s->refreshes) wrong++;
	else if (sqlite3_column_type(frames, 1) == SQLITE_NULL) return;
	else if ((unsigned long long)sqlite3_column_int64(frames, 1) != whaley_runs_digest(s->game)) wrong++;
}

static void compare_line(session *s, const char *line)
{
	(void)s;
	nlines++;
	if (sqlite3_step(lines) != SQLITE_ROW || strcmp((const char *)sqlite3_column_text(lines, 0), line)) wrong++;
}

static int replay(long long run)
{
	session s = { .refreshed = compare, .told = compare_line };
	whaley_config cfg;
	if (!whaley_runs_start(file, run, &cfg)) { fprintf(stderr, "there is no run %lld\n", run); return 1; }
	nframes = nlines = wrong = 0;
	sqlite3 *db = whaley_runs_sqlite(file);
	sqlite3_prepare_v2(db, "SELECT refresh, digest FROM frame WHERE run = ? ORDER BY refresh", -1, &frames, NULL);
	sqlite3_prepare_v2(db, "SELECT line FROM story WHERE run = ? ORDER BY n", -1, &lines, NULL);
	sqlite3_bind_int64(frames, 1, run);
	sqlite3_bind_int64(lines, 1, run);
	session_start(&s, &cfg, false, false);
	compare(&s, 1);
	session_tell(&s);
	bool played = whaley_runs_play(file, run, &s);
	if (sqlite3_step(frames) != SQLITE_DONE || sqlite3_step(lines) != SQLITE_DONE) wrong++;         /* there was more */
	sqlite3_finalize(frames);
	sqlite3_finalize(lines);
	session_end(&s);
	printf("run %lld: %ld frames and %ld sentences%s\n", run, nframes, nlines, wrong || !played ? ", NOT THE SAME" : " are the same");
	return wrong || !played;
}

/* ---- as a script ---- */

static int script(long long run)
{
	sqlite3 *db = whaley_runs_sqlite(file);
	sqlite3_stmt *st;
	long long at = 0;
	char by[64] = "";
	sqlite3_prepare_v2(db, "SELECT player, guard, screen, start_level, start_mode, refreshes, save IS NOT NULL FROM run WHERE id = ?",
	                   -1, &st, NULL);
	sqlite3_bind_int64(st, 1, run);
	if (sqlite3_step(st) != SQLITE_ROW) { fprintf(stderr, "there is no run %lld\n", run); return 1; }
	long long refreshes = sqlite3_column_int64(st, 5);
	printf("screen 320 %d\nplayer %s\n", sqlite3_column_int(st, 2), (const char *)sqlite3_column_text(st, 0));
	if (sqlite3_column_text(st, 1)) printf("guard %s\n", (const char *)sqlite3_column_text(st, 1));
	if (sqlite3_column_int(st, 3)) printf("level %d %d\n", sqlite3_column_int(st, 3), sqlite3_column_int(st, 4));
	if (sqlite3_column_int(st, 6)) printf("# This one went on from a saved game: SELECT save FROM run WHERE id = %lld\n", run);
	sqlite3_finalize(st);
	sqlite3_prepare_v2(db, "SELECT refresh, kind, x, y, coalesce(who, 'player') FROM input WHERE run = ? ORDER BY n", -1, &st, NULL);
	sqlite3_bind_int64(st, 1, run);
	while (sqlite3_step(st) == SQLITE_ROW) {
		const char *kind = (const char *)sqlite3_column_text(st, 1), *who = (const char *)sqlite3_column_text(st, 4);
		if (sqlite3_column_int64(st, 0) > at) printf("wait %lld\n", (long long)sqlite3_column_int64(st, 0) - at);
		at = sqlite3_column_int64(st, 0);
		if (strcmp(who, *by ? by : "player")) printf("by %s\n", who);
		snprintf(by, sizeof by, "%s", who);
		if (!strcmp(kind, "began")) printf("down %.17g %.17g\n", sqlite3_column_double(st, 2), sqlite3_column_double(st, 3));
		else if (!strcmp(kind, "moved")) printf("move %.17g %.17g\n", sqlite3_column_double(st, 2), sqlite3_column_double(st, 3));
		else printf("%s\n", !strcmp(kind, "ended") ? "up" : !strcmp(kind, "cancelled") ? "cancel" : kind);
	}
	sqlite3_finalize(st);
	if (refreshes > at) printf("wait %lld\n", refreshes - at);
	return 0;
}

int main(int argc, char **argv)
{
	const char *what = argc > 2 ? argv[2] : "";
	bool known = argc == 2 || !strcmp(what, "replay") || (argc == 4 && !strcmp(what, "script"))
	             || (argc > 3 && (!strcmp(what, "import") || !strcmp(what, "sql")));
	int bad = 0;
	if (argc < 2 || !known) {
		fprintf(stderr, "usage: %s FILE [import TRACE... | replay [RUN...] | script RUN | sql QUERY [VALUE...]]\n", argv[0]);
		return 2;
	}
	FILE *there = fopen(argv[1], "rb");
	if (there) fclose(there);
	file = whaley_runs_open(argv[1]);
	if (!file) return 1;
	if (!there) fprintf(stderr, "%s is new: it has the world, and no runs\n", argv[1]);
	if (!*what) {
		bad = ask(file, summary, 0, NULL);
	} else if (!strcmp(what, "import")) {
		for (int i = 3; i < argc; i++) bad |= import(file, argv[i]);
	} else if (!strcmp(what, "script")) {
		bad = script(atoll(argv[3]));
	} else if (!strcmp(what, "sql")) {
		char *question = read_question(argv[3]);
		bad = !question || ask(file, question, argc - 4, argv + 4);
		free(question);
	} else if (argc > 3) {
		for (int i = 3; i < argc; i++) bad |= replay(atoll(argv[i]));
	} else {
		/* the numbers first: replay() has the file for itself */
		sqlite3_stmt *st;
		long long *runs = NULL;
		int n = 0;
		sqlite3_prepare_v2(whaley_runs_sqlite(file), "SELECT id FROM run ORDER BY id", -1, &st, NULL);
		while (sqlite3_step(st) == SQLITE_ROW) {
			runs = realloc(runs, sizeof *runs * (size_t)(n + 1));
			if (!runs) abort();
			runs[n++] = sqlite3_column_int64(st, 0);
		}
		sqlite3_finalize(st);
		for (int i = 0; i < n; i++) bad |= replay(runs[i]);
		free(runs);
	}
	free(items);
	return !whaley_runs_close(file) || bad;
}
