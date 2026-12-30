/*
 * SlopBlaster -- a game in a terminal.
 *
 * It is the same program for every game: what a game is called, what its keys are, and what its rows look like as
 * letters is all in what the schema wrote (games/NAME/gen).  Somebody who sits there plays with the keys, at the
 * speed of the game's clock.  A program plays with lines of text, at its own speed: a script, or whatever is at the
 * other end of the standard input.
 *
 *     NAME-text [FILE] [--player NAME] [--as person|llm|program] [--script FILE] [--words]
 *     NAME-text FILE --watch [--player NAME] [--as person|llm|program] [--script FILE] [--words]
 *     NAME-text FILE --check
 *     NAME-text FILE --sql STATEMENT [--player NAME] [--as person|llm|program]
 *     NAME-text FILE... --tally
 *
 *     FILE            where the game is kept: an SQLite file, which is made if it is not there, and played on if it
 *                     is.  Without one the game is kept nowhere.
 *     --player NAME   who plays, who watches, or who changes the world: for the log, and for what the file knows of
 *                     who has been what
 *     --as KIND       and what that is.  At the keys it is a person, and with a script a program.
 *     --script FILE   lines instead of keys; - is the standard input, and so is no terminal there
 *     --words         with a script: every sentence of the story as it happens
 *     --watch         goes through the game that is in FILE instead of playing it: to any tick and any line of its
 *                     log, with the world as it was then.  The file is only read, so a game can be played in it at
 *                     the same time, and is then watched as it goes on.
 *     --check         plays the log of FILE again, and says whether it leads to the world that FILE has
 *     --sql STATEMENT asks FILE something, or changes its world, from outside: a game that is being played in FILE
 *                     takes the change up at once, and one that is not, when it is next opened
 *     --tally         what the logs of these files come to together: for each thing that the game counts, what it is
 *                     called | in how many of the files | the sum | the least | the most | what it says
 *
 * A line of a script is one of these, or empty, or a remark after a #:
 *
 *     left            an input by its name, and a tick
 *     left 3          the same three times
 *     send left       an input, and no tick: the next one takes it
 *     wait 20         so many ticks
 *     look            the world in letters, and what a player sees at a glance
 *     look boxes      where something hits and where something can be hurt, and the boxes that say so
 *     tally           what the log comes to so far: for each thing that the game counts, what it is called | the
 *                     number | what it says
 *     tuned           what the game goes by: for each thing that can be tuned, what it is called | what it is tuned
 *                     to | what the game adds to that because of its log | what the two come to
 *     sql STATEMENT   asks the file something, or changes the world: the rows that it gives, or why it could not be
 *     quit            the end, as is the end of the script
 *
 * At the keys, b shows the boxes, t what the log comes to and what the game goes by, with the game paused, : asks for
 * a statement of SQL, and v goes back through the game so far, if it is kept in a file: as --watch does, and back to
 * the game from there.
 *
 * And of a script that watches, where what is shown is a tick of the log, or a line in the middle of one:
 *
 *     start, end      the world as the game begins, and the last tick that the file has by now
 *     to 120          the world as it was after that tick
 *     step, step 5    so many ticks on;  back, back 5  so many back
 *     next, next 3    so many lines of the log on, each with the world as it was when the line was written;
 *     previous        and so many back
 *     next outside    the same for the lines that came from outside only: what somebody sent, or changed
 *     look            as above, for what is shown;  look boxes  the same
 *     tally, tuned    as above, for what is shown: what the log had come to by that tick, or by that line, and what
 *                     the game went by then
 *     lines           the lines of the tick that is shown: number | who | kind | row | what it carries | and what was
 *                     there before | the line that it comes of
 *     sql STATEMENT   asks the file something.  Whoever watches changes nothing.
 *     into FILE       the game as it was after the tick that is shown, in a file of its own, which is all of the line
 *                     after the word.  That file is played on like any other, which is going back and trying again.
 *     quit
 *
 * At the keys: the arrows left and right go a tick back and on, up and down a line, [ and ] to what somebody did
 * before and after, space plays on from there, 0 goes to the beginning and e to the end, g asks for a tick.  t shows
 * what the log had come to where that is, in place of the world, and all of these keys go on from there.  And c asks
 * for a file, puts the game into it as it was after the tick that is shown, and plays on there.
 *
 * Nothing but the C library, POSIX for the terminal, and the game.
 */
#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "slop.h"

enum { STORY = 5 };                        /* so many sentences stay on the screen */

static const slop_game *game;
static slop_run *run;                      /* a game that is played here, */
static slop_view *view;                    /* or one that is watched: also the one that is played here, for a while */
static const char *kept_in;                /* the file that the game is kept in, if it is */
static char onward[400];                   /* the file that the game was put into from a tick, to be played on there */
static char story[STORY][160];
static int told;
static bool words;                         /* a script: sentences go to the standard output as they come */

static void time_of(int64_t tick, char *text, size_t size)
{
	int64_t seconds = tick / game->ticks_per_second;
	snprintf(text, size, "%lld:%02lld", (long long)(seconds / 60), (long long)(seconds % 60));
}

static void tell(const char *when, const char *line)
{
	snprintf(story[told++ % STORY], sizeof story[0], "%s%s%s", when, *when ? " " : "", line);
}

static void hear(void *context, int64_t seq, int64_t tick, int kind, int64_t entity, int64_t a, int64_t b)
{
	char line[128], when[32];
	(void)context, (void)seq;
	if (!slop_say(game, kind, entity, a, b, line, sizeof line)) return;
	time_of(tick, when, sizeof when);
	tell(when, line);
	if (words) printf("%s %s\n", when, line);
}

/* One tick.  While somebody else is writing to the file the world waits, and so does this. */
static bool tick(void)
{
	const struct timespec nap = { 0, 5000000 };
	int64_t before = slop_now(run);
	while (slop_tick(run)) {
		if (slop_now(run) > before) return true;
		nanosleep(&nap, NULL);
	}
	return false;
}

/* A row that a statement of SQL gives, as a line */
static void print_row(void *context, int columns, const char *const *names, const char *const *values)
{
	(void)context, (void)names;
	for (int c = 0; c < columns; c++) printf("%s%s", c ? " | " : "", values[c]);
	printf("\n");
}

/* The world that is shown, and the tick that it is of */
static const void *shown(void) { return view ? slop_view_world(view) : slop_world(run); }
static int64_t tick_shown(void) { return view ? slop_view_tick(view) : slop_now(run); }

/* What the log comes to as far as what is shown: one of the things that the game counts.  False if the file cannot be
 * asked now. */
static bool count_shown(int which, int64_t *value)
{
	return view ? slop_view_counted(view, which, value) : slop_counted(run, which, value);
}

/* What something that can be tuned is tuned to in the world that is shown, and what the game adds to that because of
 * its log: nothing, if it is none of those that follow from the log. */
static int64_t tuned_to(int tunable)
{
	int64_t value;
	memcpy(&value, (const char *)shown() + game->tunables[tunable].offset, sizeof value);
	return value;
}

static bool follows(int tunable, int64_t *adds)
{
	for (int i = 0; i < game->nadjustments; i++) {
		if (game->adjustments[i].tunable != tunable) continue;
		memcpy(adds, (const char *)shown() + game->adjustments[i].adds, sizeof *adds);
		return true;
	}
	*adds = 0;
	return false;
}

/* A statement for the file: of whoever plays, who can change the world with it, or of whoever watches, who cannot. */
static bool file_asked(const char *sql, slop_row row, void *context, char *error, size_t size)
{
	return view ? slop_view_sql(view, sql, row, context, error, size) : slop_sql(run, sql, row, context, error, size);
}

/* A box as a line.  Whose it is comes from the file, which never changes that, and where it is comes from the world
 * that is shown.  One that is not wide or not high is none. */
static void print_box(void *context, int columns, const char *const *names, const char *const *values)
{
	const slop_table *t = &game->tables[game->boxes];
	const slop_box *boxes;
	int64_t n, id = columns == 4 ? strtoll(values[0], NULL, 10) : 0;
	(void)context, (void)names;
	memcpy(&boxes, (const char *)shown() + t->rows, sizeof boxes);
	memcpy(&n, (const char *)shown() + t->count, sizeof n);
	if (id < 1 || id > n || boxes[id - 1].w <= 0 || boxes[id - 1].h <= 0) return;
	printf("%s | %s | %s | %s | %lld | %lld | %lld | %lld\n", values[0], values[1], values[2], values[3], (long long)boxes[id - 1].x,
	       (long long)boxes[id - 1].y, (long long)boxes[id - 1].w, (long long)boxes[id - 1].h);
}

/* ---- a script ---- */

static void look(bool boxes)
{
	char *cells = malloc((size_t)game->width * (size_t)game->height), status[160], error[400];
	if (!cells) abort();
	if (view && !slop_view_whole(view)) printf("tick %lld, line %lld\n", (long long)tick_shown(), (long long)slop_view_line(view));
	else printf("tick %lld\n", (long long)tick_shown());
	if (boxes && game->boxes < 0) {
		printf("%s has no boxes.\n", game->title);
	} else if (boxes) {
		/* The cells that a box has a part of, and then the boxes themselves */
		slop_boxes(game, shown(), cells);
		for (int i = 0; i < game->width * game->height; i++) {
			if (cells[i] == ' ') cells[i] = '.';
		}
		for (int y = 0; y < game->height; y++) printf("%.*s\n", game->width, cells + y * game->width);
		printf("! hits, o can be hurt, X both. A cell has %d parts. id | whose | state | kind | x | y | w | h\n", game->cell);
		if (!file_asked("SELECT id, component, state, kind FROM box WHERE kind <> 'body' ORDER BY id", print_box, NULL, error, sizeof error)) {
			printf("no: %s\n", error);
		}
	} else {
		slop_letters(game, shown(), cells);
		for (int y = 0; y < game->height; y++) printf("%.*s\n", game->width, cells + y * game->width);
		game->status(shown(), status, sizeof status);
		printf("%s\n", status);
	}
	free(cells);
}

/* What the log comes to as far as what is shown, and what the game goes by there: a line for each. */
static void print_tally(void)
{
	for (int i = 0; i < game->ncounts; i++) {
		int64_t value;
		if (count_shown(i, &value)) printf("%s | %lld | %s\n", game->counts[i].name, (long long)value, game->counts[i].says);
		else printf("no: the log cannot be asked now for %s\n", game->counts[i].name);
	}
}

static void print_tuned(void)
{
	for (int i = 0; i < game->ntunables; i++) {
		int64_t value = tuned_to(i), adds;
		follows(i, &adds);
		printf("%s | %lld | %lld | %lld\n", game->tunables[i].name, (long long)value, (long long)adds, (long long)(value + adds));
	}
}

/* Says how the game has ended, once. */
static bool over(bool *said)
{
	int outcome = game->outcome(slop_world(run));
	if (outcome && !*said) {
		printf("%s: %s\n", game->outcomes[outcome - 1].name, game->outcomes[outcome - 1].says);
		*said = true;
	}
	return outcome != 0;
}

static int input_named(const char *name)
{
	int kind = slop_kind_named(game, name);
	return kind >= 0 && game->kinds[kind].source == SLOP_INPUT ? kind : -1;
}

static int play_script(FILE *script, const char *name)
{
	char line[1024], word[64], more[64], error[400];
	long number = 0;
	bool said = false;
	for (int n = 1; fgets(line, sizeof line, script); n++) {
		int kind, parts;
		const char *statement = line + strspn(line, " \t");
		if (!strncmp(statement, "sql ", 4)) {
			/* All of the line is the statement: a # in it is no remark. */
			line[strcspn(line, "\r\n")] = 0;
			if (!slop_sql(run, statement + 4, print_row, NULL, error, sizeof error)) printf("no: %s\n", error);
			if (*slop_error(run)) break;
			continue;
		}
		line[strcspn(line, "#\r\n")] = 0;
		parts = sscanf(line, "%63s %63s", word, more);
		if (parts < 1) continue;
		if (!strcmp(word, "quit")) break;
		if (!strcmp(word, "look") && (parts == 1 || !strcmp(more, "boxes"))) {
			look(parts == 2);
		} else if (!strcmp(word, "tally") && parts == 1) {
			print_tally();
		} else if (!strcmp(word, "tuned") && parts == 1) {
			print_tuned();
		} else if (!strcmp(word, "wait") && parts == 2 && (number = strtol(more, NULL, 10)) > 0) {
			while (number-- > 0 && tick()) over(&said);
		} else if (!strcmp(word, "send") && parts == 2 && (kind = input_named(more)) >= 0) {
			slop_send(run, kind, 0, 0, 0);
		} else if ((kind = input_named(word)) >= 0 && (parts == 1 || (number = strtol(more, NULL, 10)) > 0)) {
			if (parts == 1) number = 1;
			while (number-- > 0) {
				slop_send(run, kind, 0, 0, 0);
				if (!tick()) break;
				over(&said);
			}
		} else {
			fprintf(stderr, "%s, line %d: \"%s\" is nothing that %s knows\n", name, n, line, game->title);
			return 1;
		}
		if (*slop_error(run)) break;
	}
	fflush(stdout);
	return 0;
}

/* ---- a script that watches ---- */

static void print_line(void *context, const slop_line *l)
{
	(void)context;
	printf("%lld | %s | %s | %lld | %lld | %lld | %lld\n", (long long)l->seq, l->actor ? l->actor : "", game->kinds[l->kind].name,
	       (long long)l->entity, (long long)l->a, (long long)l->b, (long long)l->cause);
}

static void say_line(void *context, const slop_line *l)
{
	char line[128], when[32];
	(void)context;
	if (!slop_say(game, l->kind, l->entity, l->a, l->b, line, sizeof line)) return;
	time_of(l->tick, when, sizeof when);
	printf("%s %s\n", when, line);
}

/* So many ticks on from what is shown, or back.  A tick that is shown in part is first shown to its end. */
static void ticks_on(int64_t count)
{
	slop_view_to_tick(view, slop_view_tick(view) - (slop_view_whole(view) || count < 0 ? 0 : 1) + count);
}

/* So many lines of the log on, or so many of those that came from outside: as far as there are any. */
static void lines_on(int64_t count, bool outside)
{
	int64_t line = slop_view_line(view), to = line;
	while (count-- > 0) {
		int64_t next = outside ? slop_view_outside(view, to, true) : to + 1;
		if (!next || next > slop_view_lines(view)) break;
		to = next;
	}
	if (to != line) slop_view_to_line(view, to);
}

/* And back.  From the end of a tick the first step back is to its last line: the world as it was when that was
 * written, which is before the rest of the tick.  Before the first line is the world as the game begins. */
static void lines_back(int64_t count, bool outside)
{
	int64_t line = slop_view_line(view) + (slop_view_whole(view) ? 1 : 0);
	while (count-- > 0 && line > 0) line = outside ? slop_view_outside(view, line, false) : line - 1;
	if (line > 0) slop_view_to_line(view, line);
	else slop_view_to_tick(view, 0);
}

static int watch_script(FILE *script, const char *name)
{
	char line[1024], word[64], more[64], third[64], error[400];
	for (int n = 1; fgets(line, sizeof line, script); n++) {
		const char *statement = line + strspn(line, " \t");
		int64_t from = slop_view_line(view), number = 1;
		bool outside = false;
		int parts;
		if (!strncmp(statement, "sql ", 4)) {
			line[strcspn(line, "\r\n")] = 0;
			if (!slop_view_sql(view, statement + 4, print_row, NULL, error, sizeof error)) printf("no: %s\n", error);
			continue;
		}
		if (!strncmp(statement, "into ", 5) && statement[5 + strspn(statement + 5, " \t\r\n")]) {
			/* All of the line is the name of the file: a # in it is no remark, and a blank is a blank. */
			const char *file = statement + 5 + strspn(statement + 5, " \t");
			size_t length = strcspn(file, "\r\n");
			while (length && (file[length - 1] == ' ' || file[length - 1] == '\t')) length--;
			line[(size_t)(file - line) + length] = 0;
			if (!slop_view_from_here(view, file, error, sizeof error)) printf("no: %s\n", error);
			else printf("%s: the game as it was after tick %lld, to be played on.\n", file, (long long)slop_view_tick(view));
			continue;
		}
		line[strcspn(line, "#\r\n")] = 0;
		parts = sscanf(line, "%63s %63s %63s", word, more, third);
		if (parts < 1) continue;
		if (!strcmp(word, "quit")) break;
		if (parts >= 2 && (!strcmp(word, "next") || !strcmp(word, "previous")) && !strcmp(more, "outside")) {
			/* "next outside 3": the number comes after it */
			outside = true;
			if (parts == 3) snprintf(more, sizeof more, "%s", third);
			parts--;
		}
		if (parts == 2 && strcmp(word, "look")) {
			char *end;
			number = strtoll(more, &end, 10);
			if (*end || number < 0) parts = 3;         /* no number: nothing that is known */
		}
		if (!strcmp(word, "look") && (parts == 1 || (parts == 2 && !strcmp(more, "boxes")))) {
			look(parts == 2);
		} else if (!strcmp(word, "tally") && parts == 1) {
			print_tally();
		} else if (!strcmp(word, "tuned") && parts == 1) {
			print_tuned();
		} else if (!strcmp(word, "lines") && parts == 1) {
			slop_view_read(view, slop_view_first(view), slop_view_last(view), print_line, NULL);
		} else if (!strcmp(word, "start") && parts == 1) {
			slop_view_to_tick(view, 0);
		} else if (!strcmp(word, "end") && parts == 1) {
			slop_view_follow(view);
			slop_view_to_tick(view, slop_view_ticks(view));
		} else if (!strcmp(word, "to") && parts == 2) {
			slop_view_to_tick(view, number);
		} else if (!strcmp(word, "step") && parts <= 2) {
			ticks_on(number);
		} else if (!strcmp(word, "back") && parts <= 2) {
			ticks_on(-number);
		} else if (!strcmp(word, "next") && parts <= 2) {
			lines_on(number, outside);
		} else if (!strcmp(word, "previous") && parts <= 2) {
			lines_back(number, outside);
		} else {
			fprintf(stderr, "%s, line %d: \"%s\" is nothing that somebody who watches %s can ask for\n", name, n, line, game->title);
			return 1;
		}
		/* With --words: what the story has between where it was and where it is, if it went on */
		if (words && slop_view_line(view) > from) slop_view_read(view, from + 1, slop_view_line(view), say_line, NULL);
	}
	fflush(stdout);
	return 0;
}

/* ---- somebody at the keys ---- */

static struct termios before;
static bool raw;
static volatile sig_atomic_t stopped;

static void stop(int signal)
{
	(void)signal;
	stopped = 1;
}

static void terminal(bool ours)
{
	static const char enter[] = "\033[?1049h\033[?25l", leave[] = "\033[?25h\033[?1049l";
	if (ours == raw) return;
	if (ours) {
		struct termios now;
		if (tcgetattr(STDIN_FILENO, &before)) return;
		now = before;
		now.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
		now.c_cc[VMIN] = 0;
		now.c_cc[VTIME] = 0;
		tcsetattr(STDIN_FILENO, TCSAFLUSH, &now);
		if (write(STDOUT_FILENO, enter, sizeof enter - 1) < 0) return;
	} else {
		tcsetattr(STDIN_FILENO, TCSAFLUSH, &before);
		if (write(STDOUT_FILENO, leave, sizeof leave - 1) < 0) return;
	}
	raw = ours;
}

/* A key as it is told to whoever is to press it: the arrows are arrows. */
static const char *key_shown(const char *key)
{
	static const char *const names[] = { "left", "right", "up", "down" };
	static const char *const arrows[] = { "\342\206\220", "\342\206\222", "\342\206\221", "\342\206\223" };
	for (int i = 0; i < 4; i++) {
		if (!strcmp(key, names[i])) return arrows[i];
	}
	return key;
}

static bool boxes_shown;                   /* b: where something hits, and where something can be hurt */
static bool tally_shown;                   /* t: what the log comes to and what the game goes by, in place of the world */
static char asking;                        /* something is being typed: a statement of SQL after : a tick after g, or
                                              the name of a file after c */
static char asked[400];
static bool playing;                       /* watching: what is shown goes on by itself, and with the game at its end */
static bool answered;                      /* watching: the file has answered, and that is shown until something moves */
static bool back;                          /* watching the game that is played here: leaving goes back to it */

/* Watching: the lines of the tick that is shown, as many as there is room for, with the one that is shown marked */
enum { LISTED = 8 };
static char listed[LISTED][200];
static int nlisted;

static void list_line(void *context, const slop_line *l)
{
	char sentence[128], what[64];
	const char *kind = game->kinds[l->kind].name;
	(void)context;
	if (nlisted == LISTED) return;
	if (!slop_say(game, l->kind, l->entity, l->a, l->b, sentence, sizeof sentence)) sentence[0] = 0;
	if (l->entity) snprintf(what, sizeof what, "%.40s %lld", kind, (long long)l->entity);
	else snprintf(what, sizeof what, "%.40s", kind);
	snprintf(listed[nlisted++], sizeof listed[0], "%c%5lld  %-10.10s %-22.22s %.127s",
	         !slop_view_whole(view) && l->seq == slop_view_line(view) ? '>' : ' ', (long long)l->seq, l->actor ? l->actor : "", what, sentence);
}

/* The whole screen as one piece of text, so that it is there at once. */
static void draw(bool paused)
{
	static char *screen, *cells, *boxes;
	static size_t size;
	char status[160], when[32];
	size_t n = 0;
	int outcome = game->outcome(shown());
	if (!screen) {
		size = (size_t)(game->width * 12 + 8) * (size_t)(game->height + STORY + 14) + (LISTED + 8) * sizeof listed[0] + 2048
		       + (size_t)(game->ncounts + game->ntunables + 8) * 256;
		screen = malloc(size);
		cells = malloc((size_t)game->width * (size_t)game->height);
		boxes = malloc((size_t)game->width * (size_t)game->height);
		if (!screen || !cells || !boxes) abort();
	}
#define PART(...) (n += (size_t)snprintf(screen + n, size - n, __VA_ARGS__))
#define LINE(...) (PART(__VA_ARGS__), PART("\033[K\r\n"))
	time_of(tick_shown(), when, sizeof when);
	PART("\033[H");
	if (view) {
		bool end = slop_view_whole(view) && slop_view_tick(view) == slop_view_ticks(view);
		LINE("%s  %s  tick %lld of %lld, line %lld of %lld%s%s", game->title, when, (long long)slop_view_tick(view),
		     (long long)slop_view_ticks(view), (long long)slop_view_line(view), (long long)slop_view_lines(view),
		     slop_view_whole(view) ? "" : ", in the middle of the tick",
		     *slop_view_error(view) ? "  the file has more, which no game wrote" : paused ? "" : end ? "  at the end, following" : "  playing");
	} else {
		LINE("%s  %s%s%s", game->title, when, paused ? "  paused" : "", slop_waiting(run) ? "  waiting for whoever is writing to the file" : "");
	}
	LINE("%s", "");
	if (tally_shown) {
		/* In place of the world and its story: what the log comes to as far as what is shown, and what the game goes by. */
		LINE("What the log %s:", view ? "had come to by then" : "comes to");
		for (int i = 0; i < game->ncounts; i++) {
			int64_t value;
			if (count_shown(i, &value)) LINE("%10lld  %.200s", (long long)value, game->counts[i].says);
			else LINE("         ?  %.200s", game->counts[i].says);
		}
		if (!game->ncounts) LINE("            %s counts nothing of it.", game->title);
		LINE("%s", "");
		LINE("What the game %s:", view ? "went by" : "goes by");
		for (int i = 0; i < game->ntunables; i++) {
			int64_t value = tuned_to(i), adds;
			if (!follows(i, &adds)) LINE("%10lld  %.60s", (long long)value, game->tunables[i].name);
			else LINE("%10lld  %.60s: tuned to %lld, and the game adds %lld because of its log", (long long)(value + adds),
			          game->tunables[i].name, (long long)value, (long long)adds);
		}
	} else {
		slop_letters(game, shown(), cells);
		if (boxes_shown) slop_boxes(game, shown(), boxes);
		for (int y = 0; y < game->height; y++) {
			if (!boxes_shown) {
				LINE("%.*s", game->width, cells + y * game->width);
				continue;
			}
			/* A box is the colour behind the letters: red where something hits, blue where something can be hurt. */
			for (int x = 0; x < game->width; x++) {
				char box = boxes[y * game->width + x], letter = cells[y * game->width + x];
				if (box == ' ') PART("%c", letter);
				else PART("\033[%dm%c\033[0m", box == '!' ? 41 : box == 'o' ? 44 : 45, letter);
			}
			LINE("%s", "");
		}
		LINE("%s", "");
		game->status(shown(), status, sizeof status);
		if (view && outcome) LINE("%s   %s", status, game->outcomes[outcome - 1].says);
		else LINE("%s", status);
		if (boxes_shown) LINE("boxes: \033[41m hits \033[0m \033[44m can be hurt \033[0m \033[45m both \033[0m");
		LINE("%s", "");
		if (view && !answered) {
			/* The lines of the tick: all of them if there is room, and else those around the one that is shown */
			int64_t first = slop_view_first(view), last = slop_view_last(view), from = first;
			if (last - first >= LISTED && !slop_view_whole(view)) from = slop_view_line(view) - LISTED / 2;
			if (from > last - LISTED + 1) from = last - LISTED + 1;
			if (from < first) from = first;
			nlisted = 0;
			slop_view_read(view, from, last, list_line, NULL);
			for (int i = 0; i < nlisted; i++) LINE("%s", listed[i]);
			if (last < first) LINE("       %s", slop_view_tick(view) ? "nothing was written in this tick." : "the world as the game begins.");
			else if (last - first >= LISTED) LINE("       and %lld more.", (long long)(last - first + 1 - LISTED));
		} else {
			for (int i = told > STORY ? told - STORY : 0; i < told; i++) LINE("%s", story[i % STORY]);
		}
	}
	LINE("%s", "");
	if (asking) {
		LINE("%s %s_", asking == 'g' ? "to tick" : asking == 'c' ? "play on from here in the file" : ":", asked);
		LINE("enter does it, and esc lets it be.");
	} else if (view) {
		LINE("%s %s a tick   %s %s a line   [ ] what somebody did   space %s   0 the beginning   e the end   g a tick", key_shown("left"),
		     key_shown("right"), key_shown("up"), key_shown("down"), paused ? "plays" : "pauses");
		LINE("b shows the boxes, t %s, : asks the file, c plays on from here, and q %s.",
		     tally_shown ? "the game again" : "the tally", back ? "goes back to the game" : "leaves");
	} else if (tally_shown) {
		LINE("The game is paused. t shows it again, and p plays on from there.");
	} else if (outcome) {
		LINE("%s  t shows the tally, v goes back through it, and q leaves.", game->outcomes[outcome - 1].says);
	} else {
		for (int kind = 0; kind < game->nkinds; kind++) {
			if (game->kinds[kind].source != SLOP_INPUT) continue;
			PART("%s:", game->kinds[kind].name);
			for (int k = 0; k < game->nkeys; k++) {
				if (game->keys[k].kind == kind) PART(" %s", key_shown(game->keys[k].key));
			}
			PART("   ");
		}
		LINE("%s", "");
		LINE("p pauses, b shows the boxes, t the tally, v goes back through the game, : takes SQL, and q leaves.");
	}
#undef LINE
#undef PART
	n += (size_t)snprintf(screen + n, size - n, "\033[J");
	if (write(STDOUT_FILENO, screen, n) < 0) stopped = 1;
}

/* A row that a statement of SQL gives, as a line among those of the story */
static void show_row(void *context, int columns, const char *const *names, const char *const *values)
{
	char line[sizeof story[0]];
	size_t n = 0;
	(void)context, (void)names;
	line[0] = 0;
	for (int c = 0; c < columns && n + 1 < sizeof line; c++) {
		n += (size_t)snprintf(line + n, sizeof line - n, "%s%s", c ? " | " : "", values[c]);
	}
	tell("", line);
}

/* What has been typed after the colon is done, and the story says what came of it. */
static void ask(void)
{
	char error[400], line[sizeof story[0]];
	asking = 0;
	if (!asked[0]) return;
	if (view) told = 0;
	snprintf(line, sizeof line, ": %.150s", asked);
	tell("", line);
	if (!file_asked(asked, show_row, NULL, error, sizeof error)) {
		snprintf(line, sizeof line, "no: %.150s", error);
		tell("", line);
	}
	answered = true;
}

/* A byte of what is being typed.  True when it is all there: enter. */
static bool typed(char byte, size_t step)
{
	size_t n = strlen(asked);
	if (byte == '\r' || byte == '\n') return true;
	if ((byte == 127 || byte == 8) && n) asked[n - 1] = 0;
	else if (step == 1 && byte >= ' ' && byte < 127 && n + 1 < sizeof asked) asked[n] = byte, asked[n + 1] = 0;
	return false;
}

/* What a key is called, from the bytes that a terminal sends for it, and how many of them that takes: 0 if the rest of
 * them is still to come.  A key that has no name here gets an empty one. */
static size_t key_of(const char *bytes, size_t n, char *name)
{
	static const char *const arrows[] = { "up", "down", "right", "left" };
	size_t end = 2;
	name[0] = 0;
	if (bytes[0] != '\033') {
		if (bytes[0] == ' ') strcpy(name, "space");
		else if (bytes[0] == '\r' || bytes[0] == '\n') strcpy(name, "enter");
		else if (bytes[0] > ' ' && bytes[0] < 127) name[0] = bytes[0], name[1] = 0;
		return 1;
	}
	if (n < 2) return 0;
	if (bytes[1] != '[' && bytes[1] != 'O') return 2;
	/* An escape sequence: numbers and the like, and then a letter or a tilde, which says what it was. */
	while (end < n && bytes[end] >= ' ' && bytes[end] < '@') end++;
	if (end == n) return 0;
	if (end == 2 && bytes[end] >= 'A' && bytes[end] <= 'D') strcpy(name, arrows[bytes[end] - 'A']);
	return end + 1;
}

/* So much of a name is there before a tick that it was given here: all of "mine", and of "mine-from-100-2" as much. */
static int before_the_tick(const char *name, int length)
{
	int at = length, digits;
	for (int numbers = 0; numbers < 2; numbers++) {
		for (digits = 0; at > 0 && name[at - 1] >= '0' && name[at - 1] <= '9'; at--) digits++;
		if (!digits) return length;
		if (at >= 6 && !strncmp(name + at - 6, "-from-", 6)) return at - 6;
		if (at < 1 || name[at - 1] != '-') return length;
		at--;
	}
	return length;
}

/* A name for the file that the game is to be played on in: that of the file that is watched, with the tick, and with a
 * number after it if there is such a file already.  A file that was itself named so gives its name without its tick,
 * so that going back again and again does not make the name longer and longer.  It is there to be changed, or taken as
 * it is. */
static void suggest(char *name, size_t size)
{
	int stem = (int)strlen(kept_in);
	if (stem > 7 && !strcmp(kept_in + stem - 7, ".sqlite")) stem -= 7;
	stem = before_the_tick(kept_in, stem);
	if (stem > 300) stem = 300;
	for (int n = 1; n < 100; n++) {
		FILE *there;
		if (n == 1) snprintf(name, size, "%.*s-from-%lld.sqlite", stem, kept_in, (long long)slop_view_tick(view));
		else snprintf(name, size, "%.*s-from-%lld-%d.sqlite", stem, kept_in, (long long)slop_view_tick(view), n);
		there = fopen(name, "rb");
		if (!there) return;
		fclose(there);
	}
}

/* The game as it was after the tick that is shown goes into the file that was named.  True if it is there now, to be
 * played on; if not, the story says why. */
static bool from_here(void)
{
	char error[640], line[sizeof story[0]];
	if (slop_view_from_here(view, asked, error, sizeof error)) {
		snprintf(onward, sizeof onward, "%s", asked);
		return true;
	}
	told = 0;
	snprintf(line, sizeof line, "no: %.150s", error);
	tell("", line);
	answered = true;
	return false;
}

/* The file that the game was put into is the one that it is kept in from now on. */
static const char *kept_onward(void)
{
	static char name[sizeof onward];
	snprintf(name, sizeof name, "%s", onward);
	onward[0] = 0;
	return name;
}

/* What the story says to whoever finds themselves in a game that was gone back to */
static void tell_of_onward(void)
{
	const char *name = strrchr(kept_in, '/');
	char line[sizeof story[0]];
	told = 0;
	snprintf(line, sizeof line, "This is %.80s now, with the game as it was after tick %lld. p plays on.", name ? name + 1 : kept_in,
	         (long long)slop_now(run));
	tell("", line);
}

static int64_t nanoseconds(void)
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (int64_t)now.tv_sec * 1000000000 + now.tv_nsec;
}

static void watching(void);

/* From the game that is played here to its own log, and back.  The file is given all that has been played, and then it
 * is gone through as any file is: whoever plays is a viewer of their own game by that. */
static void look_back(const char *who, const char *who_kind)
{
	char error[640], kept[STORY][sizeof story[0]];
	int had = told;
	bool written;
	if (!kept_in) {
		tell("", "This game is kept nowhere, so there is no going back through it: a file to keep it in does that.");
		return;
	}
	slop_save(run);
	view = slop_view_open(game, kept_in, who, who_kind, error, sizeof error);
	if (!view) {
		char line[sizeof story[0]];
		snprintf(line, sizeof line, "%.150s", error);
		tell("", line);
		return;
	}
	memcpy(kept, story, sizeof kept);
	back = true;
	playing = false;
	watching();
	back = false;
	slop_view_close(view);
	view = NULL;
	memcpy(story, kept, sizeof story);
	told = had;
	if (onward[0]) {
		/* The game was put into a file of its own from a tick, and is played on there.  The game so far is given to its
		 * file, and stays as it is. */
		slop_run *next = slop_open(game, onward, who, who_kind, error, sizeof error);
		if (!next) {
			char line[sizeof story[0]];
			snprintf(line, sizeof line, "%.150s", error);
			tell("", line);
			onward[0] = 0;
			return;
		}
		written = slop_close(run);
		run = next;
		slop_listen(run, hear, NULL);
		kept_in = kept_onward();
		tell_of_onward();
		if (!written) tell("", "The last of the game so far could not be written to its file.");
	}
}

static int play_keys(const char *who, const char *who_kind, bool paused)
{
	const int64_t length = 1000000000 / game->ticks_per_second;
	int64_t next = nanoseconds() + length;
	char bytes[64], name[16];
	size_t have = 0;
	bool leaving = false;

	signal(SIGINT, stop);
	signal(SIGTERM, stop);
	signal(SIGHUP, stop);
	terminal(true);
	draw(paused);
	while (!stopped && !leaving && !*slop_error(run)) {
		int64_t left = next - nanoseconds();
		struct timeval patience = { 0, 0 };
		fd_set keys;
		FD_ZERO(&keys);
		FD_SET(STDIN_FILENO, &keys);
		if (left > 0) {
			patience.tv_sec = (time_t)(left / 1000000000);
			patience.tv_usec = (suseconds_t)(left % 1000000000 / 1000);
		}
		if (select(STDIN_FILENO + 1, &keys, NULL, NULL, &patience) > 0) {
			ssize_t got = read(STDIN_FILENO, bytes + have, sizeof bytes - have);
			size_t used = 0, step;
			if (got == 0) break;                   /* the terminal is gone */
			if (got > 0) have += (size_t)got;
			while (used < have && (step = key_of(bytes + used, have - used, name)) > 0) {
				int kind = -1;
				char byte = bytes[used];
				used += step;
				if (asking) {
					/* A statement is being typed: letters are letters, and no keys of the game. */
					if (typed(byte, step)) ask();
					continue;
				}
				for (int k = 0; k < game->nkeys; k++) {
					if (!strcmp(game->keys[k].key, name)) kind = game->keys[k].kind;
				}
				if (kind >= 0 && !paused) slop_send(run, kind, 0, 0, 0);
				else if (kind < 0 && !strcmp(name, "q")) leaving = true;
				else if (kind < 0 && !strcmp(name, "p")) paused = !paused, tally_shown = false;
				else if (kind < 0 && !strcmp(name, "b")) boxes_shown = !boxes_shown;
				else if (kind < 0 && !strcmp(name, "t")) {
					/* The game does not go on where nobody sees it.  What has been played is given to the file first, which
					 * is asked as far as that. */
					tally_shown = !tally_shown;
					if (tally_shown) paused = true, slop_save(run);
				}
				else if (kind < 0 && !strcmp(name, ":")) asking = ':', asked[0] = 0, tally_shown = false;
				else if (kind < 0 && !strcmp(name, "v")) {
					/* What was pressed after it is for the game again, and that waits until it is told to go on. */
					memmove(bytes, bytes + used, have - used);
					have -= used;
					used = 0;
					tally_shown = false;
					look_back(who, who_kind);
					tally_shown = false;
					paused = true;
				}
			}
			memmove(bytes, bytes + used, have - used);
			have -= used;
		}
		if (nanoseconds() < next) continue;
		if (have && bytes[0] == '\033') {
			/* The escape key itself: it lets a statement be, and nothing else here uses it. */
			have = 0;
			asking = 0;
		}
		if (!paused && !asking && !game->outcome(slop_world(run))) slop_tick(run);
		draw(paused);
		next += length;
		if (nanoseconds() - next > 5 * length) next = nanoseconds() + length;      /* it has been away: no catching up */
	}
	terminal(false);
	return 0;
}

/* Somebody who watches, until they leave.  From the end, what is shown goes on with the game, if one is being played in
 * the file; from anywhere else it plays on at the speed of the game.  Both until it is told otherwise. */
static void watching(void)
{
	const int64_t length = 1000000000 / game->ticks_per_second;
	int64_t next = nanoseconds() + length;
	char bytes[64], name[16];
	size_t have = 0;
	bool leaving = false;

	draw(!playing);
	while (!stopped && !leaving) {
		int64_t left = next - nanoseconds();
		struct timeval patience = { 0, 0 };
		fd_set keys;
		FD_ZERO(&keys);
		FD_SET(STDIN_FILENO, &keys);
		if (left > 0) {
			patience.tv_sec = (time_t)(left / 1000000000);
			patience.tv_usec = (suseconds_t)(left % 1000000000 / 1000);
		}
		if (select(STDIN_FILENO + 1, &keys, NULL, NULL, &patience) > 0) {
			ssize_t got = read(STDIN_FILENO, bytes + have, sizeof bytes - have);
			size_t used = 0, step;
			if (got == 0) break;                   /* the terminal is gone */
			if (got > 0) have += (size_t)got;
			while (used < have && (step = key_of(bytes + used, have - used, name)) > 0) {
				char byte = bytes[used];
				bool moves = true;
				used += step;
				if (asking) {
					if (!typed(byte, step)) continue;
					if (asking == ':') {
						ask();
					} else if (asking == 'c') {
						asking = 0;
						if (asked[0] && from_here()) leaving = true;
					} else {
						asking = 0;
						if (asked[0]) slop_view_to_tick(view, strtoll(asked, NULL, 10)), playing = answered = false;
					}
					continue;
				}
				if (!strcmp(name, "q") || (back && !strcmp(name, "v"))) leaving = true, moves = false;
				else if (!strcmp(name, "b")) boxes_shown = !boxes_shown, moves = false;
				else if (!strcmp(name, "t")) tally_shown = !tally_shown, moves = false;
				else if (!strcmp(name, ":")) asking = ':', asked[0] = 0, tally_shown = false, moves = false;
				else if (!strcmp(name, "g")) asking = 'g', asked[0] = 0, moves = false;
				else if (!strcmp(name, "c")) asking = 'c', suggest(asked, sizeof asked), playing = false, moves = false;
				else if (!strcmp(name, "space") || !strcmp(name, "p")) playing = !playing;
				else if (!strcmp(name, "right") || !strcmp(name, "l") || !strcmp(name, ".")) ticks_on(1), playing = false;
				else if (!strcmp(name, "left") || !strcmp(name, "h") || !strcmp(name, ",")) ticks_on(-1), playing = false;
				else if (!strcmp(name, "down") || !strcmp(name, "j")) lines_on(1, false), playing = false;
				else if (!strcmp(name, "up") || !strcmp(name, "k")) lines_back(1, false), playing = false;
				else if (!strcmp(name, "]")) lines_on(1, true), playing = false;
				else if (!strcmp(name, "[")) lines_back(1, true), playing = false;
				else if (!strcmp(name, "0")) slop_view_to_tick(view, 0), playing = false;
				else if (!strcmp(name, "e")) slop_view_follow(view), slop_view_to_tick(view, slop_view_ticks(view)), playing = true;
				else moves = false;
				if (moves) answered = false;
			}
			memmove(bytes, bytes + used, have - used);
			have -= used;
		}
		if (nanoseconds() < next) continue;
		if (have && bytes[0] == '\033') {
			have = 0;
			asking = 0;
		}
		slop_view_follow(view);
		if (playing && !asking && (!slop_view_whole(view) || slop_view_tick(view) < slop_view_ticks(view))) ticks_on(1);
		draw(!playing);
		next += length;
		if (nanoseconds() - next > 5 * length) next = nanoseconds() + length;
	}
	asking = 0;
	answered = false;
}

static int watch_keys(void)
{
	signal(SIGINT, stop);
	signal(SIGTERM, stop);
	signal(SIGHUP, stop);
	terminal(true);
	playing = true;
	watching();
	terminal(false);
	return 0;
}

/* ---- */

static int usage(const char *program)
{
	fprintf(stderr, "usage: %s [FILE] [--player NAME] [--as person|llm|program] [--script FILE] [--words]\n"
	                "       %s FILE --watch [--player NAME] [--as person|llm|program] [--script FILE] [--words]\n"
	                "       %s FILE --check\n"
	                "       %s FILE --sql STATEMENT [--player NAME] [--as person|llm|program]\n"
	                "       %s FILE... --tally\n", program, program, program, program, program);
	return 2;
}

/* A script to play or to watch by, or the standard input: the lines, and whether they could be had */
static FILE *lines_of(const char *script)
{
	FILE *lines = strcmp(script, "-") ? fopen(script, "r") : stdin;
	if (!lines) fprintf(stderr, "%s: %s\n", script, strerror(errno));
	return lines;
}

int slop_text(const slop_game *which, int argc, char **argv)
{
	const char *path = NULL, *player = getenv("USER"), *as = NULL, *script = NULL, *sql = NULL;
	bool check = false, watch = false, gone_back = false, tally = false;
	char error[1024];
	int result;
	game = which;
	/* What several files come to takes several files, which are the words that are no options, and no other option.
	 * Everything else takes one file. */
	for (int i = 1; i < argc; i++) tally = tally || !strcmp(argv[i], "--tally");
	if (tally) {
		const char **files = malloc((size_t)argc * sizeof *files);
		bool more = false;
		int n = 0;
		if (!files) abort();
		for (int i = 1; i < argc; i++) {
			if (argv[i][0] != '-') files[n++] = argv[i];
			else if (strcmp(argv[i], "--tally")) more = true;
		}
		if (n < 1 || more) {
			free(files);
			return usage(argv[0]);
		}
		result = slop_tally(game, files, n, print_row, NULL, error, sizeof error) ? 0 : 1;
		if (result) fprintf(stderr, "%s\n", error);
		free(files);
		return result;
	}
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--player") && i + 1 < argc) player = argv[++i];
		else if (!strcmp(argv[i], "--as") && i + 1 < argc) as = argv[++i];
		else if (!strcmp(argv[i], "--script") && i + 1 < argc) script = argv[++i];
		else if (!strcmp(argv[i], "--sql") && i + 1 < argc) sql = argv[++i];
		else if (!strcmp(argv[i], "--words")) words = true;
		else if (!strcmp(argv[i], "--check")) check = true;
		else if (!strcmp(argv[i], "--watch")) watch = true;
		else if (argv[i][0] != '-' && !path) path = argv[i];
		else return usage(argv[0]);
	}
	if (!player || !*player) player = "somebody";
	if (check) {
		if (!path) return usage(argv[0]);
		result = slop_check(game, path, stderr);
		if (!result) printf("%s: its log leads to its world.\n", path);
		return result;
	}
	if (sql) {
		if (!path) return usage(argv[0]);
		if (slop_sql_from_outside(game, path, player, as ? as : "person", sql, print_row, NULL, error, sizeof error)) return 0;
		fprintf(stderr, "%s\n", error);
		return 1;
	}
	if (!script && !isatty(STDIN_FILENO)) script = "-";
	if (!script && !isatty(STDOUT_FILENO)) {
		fprintf(stderr, "%s: there is no terminal to play in. --script FILE plays without one.\n", argv[0]);
		return 2;
	}
	kept_in = path;
	if (watch) {
		if (!path) return usage(argv[0]);
		view = slop_view_open(game, path, player, as ? as : script ? "program" : "person", error, sizeof error);
		if (!view) {
			fprintf(stderr, "%s\n", error);
			return 1;
		}
		if (script) {
			FILE *lines = lines_of(script);
			result = lines ? watch_script(lines, script) : 1;
			if (lines && lines != stdin) fclose(lines);
		} else {
			words = false;
			result = watch_keys();
		}
		if (*slop_view_error(view)) {
			fprintf(stderr, "%s: %s\n", path, slop_view_error(view));
			result = 1;
		}
		slop_view_close(view);
		view = NULL;
		if (result || !onward[0]) return result;
		/* Somebody at the keys has put the game into a file of its own from a tick, and plays on there. */
		kept_in = kept_onward();
		gone_back = true;
	}
	run = slop_open(game, kept_in, player, as ? as : script ? "program" : "person", error, sizeof error);
	if (!run) {
		fprintf(stderr, "%s\n", error);
		return 1;
	}
	slop_listen(run, hear, NULL);
	if (gone_back) tell_of_onward();
	if (script) {
		FILE *lines = lines_of(script);
		if (!lines) {
			slop_close(run);
			return 1;
		}
		result = play_script(lines, script);
		if (lines != stdin) fclose(lines);
	} else {
		words = false;
		result = play_keys(player, as ? as : "person", gone_back);
	}
	if (*slop_error(run)) {
		fprintf(stderr, "%s: %s\n", kept_in ? kept_in : game->title, slop_error(run));
		result = 1;
	}
	if (!slop_close(run) && !result) {
		fprintf(stderr, "%s: the last of it could not be written\n", kept_in ? kept_in : game->title);
		result = 1;
	}
	return result;
}

#if defined(SLOP_PLAYS)
extern const slop_game SLOP_PLAYS;

int main(int argc, char **argv) { return slop_text(&SLOP_PLAYS, argc, argv); }
#endif
