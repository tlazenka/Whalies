/*
 * A game that is told, in a terminal (see told.h).
 *
 *     PROGRAM [FILE] [--script FILE] [--player NAME] [--as person|llm|program]
 *
 * The game is kept in FILE after every command, and goes on with the one that is there.  Without a file it is gone with
 * the program.  Commands can also come from a script, with one in a line and # before what is only said there, or from
 * another program: then each is printed after the sign that asks for it.  --check, --sql and --tally are as for any other
 * game: see text.c.
 */
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "told.h"

enum { LINE = 400, WORDS = 60, WIDE = 80 };

static const slop_game *game;
static const slop_telling *told;
static slop_run *run;
static const char *player, *player_kind;
static char path[1000];                        /* of the file that the game is in */
static char folder[200];                       /* the one that it is in if nobody has named a file */
static char error[1024];

/* ---- what there is to read ---- */

static int width(void)
{
	struct winsize size;
	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) || size.ws_col < 20) return WIDE;
	return size.ws_col;
}

/* A text, in lines that fit */
static void print(const char *text)
{
	const int room = width();
	int at = 0;
	while (*text) {
		const size_t n = strcspn(text, " \n");
		int letters = 0;
		for (size_t i = 0; i < n; i++) letters += (text[i] & 0xc0) != 0x80;            /* of UTF-8 */
		if (at && at + 1 + letters > room) putchar('\n'), at = 0;
		if (at && n) putchar(' '), at++;
		fwrite(text, 1, n, stdout);
		at += letters;
		text += n;
		if (*text == '\n') putchar('\n'), at = 0;
		if (*text) text++;
	}
	putchar('\n');
}

static void say(int kind, int64_t a, int64_t b)
{
	const char *text;
	if (kind == told->tells && (text = told->text(a))) print(text);
	else if (kind == told->stops) printf("%s, %lld\n", told->exception(a), (long long)b);
}

static void hear(void *context, int64_t seq, int64_t tick, int kind, int64_t entity, int64_t a, int64_t b)
{
	(void)context, (void)seq, (void)tick, (void)entity;
	say(kind, a, b);
}

static void say_row(void *context, int columns, const char *const *names, const char *const *values)
{
	(void)context, (void)names;
	if (columns == 3) say(slop_kind_named(game, values[0]), strtoll(values[1], NULL, 10), strtoll(values[2], NULL, 10));
}

/* ---- the game and its file ---- */

/* Somebody stops the program: then nothing more is read, and it leaves as it does at the end of what was typed. */
static void stop(int signal) { (void)signal; }

static void stop_by(int signal)
{
	struct sigaction action;
	memset(&action, 0, sizeof action);
	action.sa_handler = stop;                      /* and without SA_RESTART, so that it gets to whoever reads */
	sigemptyset(&action.sa_mask);
	sigaction(signal, &action, NULL);
}

static bool open_game(void)
{
	run = slop_open(game, path, player, player_kind, error, sizeof error);
	if (run) slop_listen(run, hear, NULL);
	else fprintf(stderr, "%s\n", error);
	return run;
}

static bool close_game(void)
{
	bool well = !*slop_error(run);
	if (!well) fprintf(stderr, "%s: %s\n", path, slop_error(run));
	if (!slop_close(run) && well) {
		fprintf(stderr, "%s: the last of it could not be written\n", path);
		well = false;
	}
	run = NULL;
	return well;
}

static bool turn(int kind, int64_t entity)
{
	slop_send(run, kind, entity, 0, 0);
	return slop_tick(run) && slop_save(run);
}

/* What the last turn has told, once more.  A game that has not begun yet begins. */
static bool tell_last(void)
{
	if (!slop_now(run)) return turn(told->starts, 0);
	return slop_sql(run, "SELECT kind, a, b FROM event WHERE kind IN ('tells', 'stops') AND tick = (SELECT tick FROM now) ORDER BY seq",
	                say_row, NULL, error, sizeof error);
}

static void remove_file(const char *name, const char *end)
{
	char whole[sizeof path + 20];
	snprintf(whole, sizeof whole, "%s%s", name, end);
	unlink(whole);
}

/* The game as it was after that turn takes the place of the one in the file.  Its table `retry` says so, with the turn
 * that had been played last. */
static bool back_to(int64_t tick)
{
	char earlier[sizeof path + 10];
	slop_view *view = slop_view_open(game, path, player, player_kind, error, sizeof error);
	bool there;
	snprintf(earlier, sizeof earlier, "%s.undo", path);
	if (!view) return fprintf(stderr, "%s\n", error), false;
	remove_file(earlier, "");
	there = slop_view_to_tick(view, tick) && slop_view_from_here(view, earlier, error, sizeof error);
	slop_view_close(view);
	if (!there) return fprintf(stderr, "%s\n", error), false;
	if (!close_game()) return false;
	remove_file(path, "-wal");
	remove_file(path, "-shm");
	if (rename(earlier, path)) return fprintf(stderr, "%s: %s\n", path, strerror(errno)), false;
	return open_game() && tell_last();
}

/* ---- what somebody types ---- */

typedef struct { const char *at; size_t n; } word;

static bool same(word a, word b)
{
	if (a.n != b.n) return false;
	for (size_t i = 0; i < a.n; i++) if (tolower((unsigned char)a.at[i]) != tolower((unsigned char)b.at[i])) return false;
	return true;
}

/* The next words up to a comma or the end, each without what is no letter or digit around it.  UTF-8 is letters.  Those
 * that don't count are left out, if that list is there. */
static int words_of(const char **text, word *words, int most, const char *skipped)
{
	const char *p = *text;
	int n = 0;
	for (;;) {
		while (*p && *p != ',' && !isalnum((unsigned char)*p) && !(*p & 0x80)) p++;
		if (!*p || *p == ',') break;
		const char *from = p;
		while (isalnum((unsigned char)*p) || *p == '\'' || *p == '-' || *p & 0x80) p++;
		const word one = { from, (size_t)(p - from) };
		bool counts = n < most;
		for (const char *list = skipped; counts && list && *list; ) {
			word other;
			if (words_of(&list, &other, 1, NULL) == 1 && same(one, other)) counts = false;
		}
		if (counts) words[n++] = one;
	}
	*text = *p == ',' ? p + 1 : p;
	return n;
}

/* Whether a list has this phrase */
static bool lists(const char *list, const word *words, int n)
{
	while (*list) {
		word these[WORDS];
		const int m = words_of(&list, these, WORDS, told->skipped);
		int i = 0;
		if (m != n) continue;
		while (i < n && same(these[i], words[i])) i++;
		if (i == n) return true;
	}
	return false;
}

/* Whether some phrase has this word in it */
static bool known(word one)
{
	for (int i = 0; i < told->nphrases; i++)
		for (const char *list = told->phrases[i].typed; *list; ) {
			word these[WORDS];
			const int m = words_of(&list, these, WORDS, NULL);
			for (int j = 0; j < m; j++) if (same(these[j], one)) return true;
		}
	return false;
}

/* The phrase that is meant.  NULL if there is none: that has been said, unless nothing was typed. */
static const slop_phrase *meant(const char *typed)
{
	word words[WORDS];
	char text[LINE + 200];
	const char *all = typed;
	const int n = words_of(&typed, words, WORDS, told->skipped);
	if (!n) {
		if (words_of(&all, words, WORDS, NULL)) print(told->not_understood);
		return NULL;
	}
	for (int i = 0; i < told->nphrases; i++) if (lists(told->phrases[i].typed, words, n)) return &told->phrases[i];
	for (int i = 0; i < n; i++) {
		char name[100];
		if (known(words[i])) continue;
		snprintf(name, sizeof name, "%.*s", (int)words[i].n, words[i].at);
		snprintf(text, sizeof text, told->unknown_word, name);
		print(text);
		return NULL;
	}
	print(told->not_understood);
	return NULL;
}

/* The first phrase of each */
static void help(void)
{
	char text[2000];
	size_t n = 0;
	for (int i = 0; i < told->nphrases && n < sizeof text; i++)
		n += (size_t)snprintf(text + n, sizeof text - n, "%s%.*s", i ? ", " : "", (int)strcspn(told->phrases[i].typed, ","), told->phrases[i].typed);
	print(text);
}

/* Until somebody leaves, or nothing more comes.  False if the file could not take it. */
static bool play(FILE *lines, bool at_keys)
{
	static const slop_phrase nothing = { SLOP_HELP, 0, "" };
	const slop_phrase *last = &nothing;
	char typed[LINE];
	if (!tell_last()) return false;
	for (;;) {
		const slop_phrase *phrase;
		bool more;
		fputs("\n> ", stdout);
		fflush(stdout);
		do more = fgets(typed, sizeof typed, lines); while (more && !at_keys && typed[0] == '#');
		if (!more) {
			putchar('\n');
			return true;
		}
		if (!at_keys) printf("%s%s", typed, strchr(typed, '\n') ? "" : "\n");
		if (!(phrase = meant(typed))) continue;
		if (phrase->kind == SLOP_AGAIN) phrase = last;
		if (phrase->kind == SLOP_QUIT) return true;
		if (phrase->kind == SLOP_HELP) help();
		else if (phrase->kind == SLOP_UNDO && slop_now(run) < 2) print(told->nothing_to_undo);
		else if (phrase->kind == SLOP_UNDO ? !back_to(slop_now(run) - 1) : phrase->kind == SLOP_RESTART ? !back_to(0) : !turn(phrase->kind, phrase->entity)) return false;
		last = phrase;
	}
}

static int usage(const char *program)
{
	fprintf(stderr, "usage: %s [FILE] [--player NAME] [--as person|llm|program] [--script FILE]\n"
	                "       %s FILE --check\n"
	                "       %s FILE --sql STATEMENT [--player NAME] [--as person|llm|program]\n"
	                "       %s FILE... --tally\n", program, program, program, program);
	return 2;
}

int slop_told(const slop_game *which, const slop_telling *telling, int argc, char **argv)
{
	const char *script = NULL, *file = NULL;
	FILE *lines = stdin;
	bool well;
	game = which;
	told = telling;
	player = getenv("USER");
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--check") || !strcmp(argv[i], "--sql") || !strcmp(argv[i], "--tally")) return slop_text(game, argc, argv);
		if (!strcmp(argv[i], "--player") && i + 1 < argc) player = argv[++i];
		else if (!strcmp(argv[i], "--as") && i + 1 < argc) player_kind = argv[++i];
		else if (!strcmp(argv[i], "--script") && i + 1 < argc) script = argv[++i];
		else if (argv[i][0] != '-' && !file) file = argv[i];
		else return usage(argv[0]);
	}
	if (!player || !*player) player = "somebody";
	if (script && strcmp(script, "-") && !(lines = fopen(script, "r"))) {
		fprintf(stderr, "%s: %s\n", script, strerror(errno));
		return 1;
	}
	const bool at_keys = !script && isatty(STDIN_FILENO);
	if (!player_kind) player_kind = at_keys ? "person" : "program";
	if (!file) {
		const char *tmp = getenv("TMPDIR");
		snprintf(folder, sizeof folder, "%s/%s-XXXXXX", tmp && *tmp ? tmp : "/tmp", game->id);
		if (!mkdtemp(folder)) {
			fprintf(stderr, "%s: %s\n", folder, strerror(errno));
			return 1;
		}
		snprintf(path, sizeof path, "%s/game.sqlite", folder);
	} else if ((size_t)snprintf(path, sizeof path, "%s", file) >= sizeof path) return usage(argv[0]);
	stop_by(SIGINT);
	stop_by(SIGTERM);
	stop_by(SIGHUP);
	well = open_game();
	if (well) {
		well = play(lines, at_keys);
		if (run && !close_game()) well = false;
	}
	if (lines != stdin) fclose(lines);
	if (!file) {
		remove_file(path, "");
		remove_file(path, "-wal");
		remove_file(path, "-shm");
		remove_file(path, ".undo");
		rmdir(folder);
	}
	return well ? 0 : 1;
}
