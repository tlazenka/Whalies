/*
 * ada-engine -- Ada's machine in a terminal, with a whale to move.
 *
 *     ada-engine [--level N] [--steam N] [--script FILE] [--trace | --step] PROGRAM.adb
 *     ada-engine [--level N] [--steam N] [--script FILE] [--trace | --step] PROGRAM.cards
 *     ada-engine --cards PROGRAM.adb
 *     ada-engine [--level N] [--steam N] [--script FILE]
 *
 * With a program it runs that, and says what the program prints, what happens to the whale, and how it has ended. With --trace
 * there is a line for each card as well, and on it what is on the stack afterwards. --step is the same, and waits after each line.
 * A program that is called - comes from the standard input, and has to be cards.
 *
 * A program in Ada, whose name ends in .adb, is translated first. Then the variables have their names on the stack, and one without a
 * value is a question mark. --cards writes the cards that it is translated to, and runs nothing.
 *
 * Without a program somebody types cards in, and each is done as soon as it is there. One that goes wrong is taken back. A subprogram
 * can be typed in as well, and is done when it is called.
 *
 * --level      one of Gray Whale's, from 1 to 6
 * --steam      a card takes one of it, and a program that has none left has to stop
 * --script     what the finger does goes into FILE. With that a version of the game that has a window can show it:
 *              gray-whale-c-raylib --live --script FILE
 *
 * It ends with 0 if a program has got to its end, with 1 if it hasn't, and with 2 if it can't run.
 */
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "translator.h"
#include "whale.h"

static enum { PLAIN, TRACE, STEP } showing;
static bool at_keys;                   /* somebody sits there */
static whale played;
static ada_translation *translation;   /* of a program in Ada, or NULL if there are only cards */

/* ---- text that grows ---- */

typedef struct { char *text; size_t size, room; } pile;

static void add(pile *p, const char *more, size_t n)
{
	if (p->size + n + 1 > p->room) {
		p->room = (p->size + n + 1) * 2;
		p->text = realloc(p->text, p->room);
		if (!p->text) { perror("ada-engine"); exit(2); }
	}
	memcpy(p->text + p->size, more, n);
	p->text[p->size += n] = 0;
}

static void read_all(pile *p, FILE *f)
{
	char some[4096];
	size_t n;
	add(p, "", 0);
	while ((n = fread(some, 1, sizeof some, f)) > 0) add(p, some, n);
}

/* ---- what a program does ---- */

static pile meanwhile;                 /* what has happened since the last card, a line each: a trace has it below the card */
static pile line;                      /* what the program prints, until there is a new line */

static void say(const char *what)
{
	if (showing == PLAIN) { puts(what); return; }
	add(&meanwhile, what, strlen(what));
	add(&meanwhile, "\n", 1);
}

static void told(session *s, const char *sentence)
{
	(void)s;
	say(sentence);
}

static void end_line(void)
{
	add(&line, "", 0);
	say(line.text);
	line.size = 0;
}

static void put(void *context, const char *text)
{
	(void)context;
	if (!strcmp(text, "\n")) end_line();
	else add(&line, text, strlen(text));
}

/* ---- a line for each card ---- */

static int words_wide, cards_wide;     /* the columns */

/* What a card of the translator is for. One after the last is for the end of the program. */
static const ada_origin *origin_of(const engine *e, int at)
{
	const engine_subprogram *itself = e->program->subprograms;
	return &translation->lines[at < itself->count ? itself->cards[at].line - 1 : translation->count];
}

/* The variable that is so far up on the stack now, or NULL */
static const ada_variable *variable_at(const engine *e, int up)
{
	int i = translation ? origin_of(e, e->now.next)->variable : -1;
	while (i >= 0 && translation->variables[i].slot != up) i = translation->variables[i].before;
	return i < 0 ? NULL : &translation->variables[i];
}

static uint64_t stored;                /* of the variables that are declared without a value those that have got one: a bit for each `late` */

/* Before a card is done: when it gives a variable a value, that has one from then on, for as long as it is there. */
static void follow(const engine *e, const engine_card *card)
{
	uint64_t there = 0, gets = 0;
	for (int i = translation ? origin_of(e, e->now.next)->variable : -1; i >= 0; i = translation->variables[i].before) {
		const ada_variable *variable = &translation->variables[i];
		const uint64_t bit = variable->late < 0 ? 0 : (uint64_t)1 << variable->late;
		there |= bit;
		if (card->kind == CARD_STORE_VALUE && card->first == variable->slot) gets = bit;
	}
	stored = (stored & there) | gets;
}

/* A variable has its name before its value. Whatever else is on the stack is a value only. */
static void show_value(const engine *e, int up)
{
	char text[1000];
	const ada_variable *variable = variable_at(e, up);
	const int64_t value = e->stack[e->now.base + up];
	if (variable) printf("%s=", variable->name);
	if (variable && variable->late >= 0 && !(stored >> variable->late & 1)) printf("?");
	else if (variable && value >= 0 && value < variable->value_count) printf("%s", variable->values[value]);
	else {
		engine_write_value(e, up, text, sizeof text);
		printf("%s", text);
	}
}

/* What is on the stack, and before it whose stack that is, if it isn't that of the program itself */
static void show_stack(const engine *e)
{
	char text[1000];
	if (e->now.which) {
		engine_write_closure(e, text, sizeof text);
		printf("%s:%s", text, e->now.height ? " " : "");
	}
	for (int up = 0; up < e->now.height; up++) {
		if (up) printf(" ");
		show_value(e, up);
	}
}

static void show_meanwhile(int indent)
{
	for (char *at = meanwhile.text, *end; meanwhile.size && *at; at = end + 1) {
		end = strchr(at, '\n');
		printf("\n%*s%.*s", indent, "", (int)(end - at), at);
	}
	meanwhile.size = 0;
}

static void find_columns(const engine_program *p)
{
	for (int i = 0; i < p->count; i++)
		for (const engine_card *card = p->subprograms[i].cards, *end = card + p->subprograms[i].count; card < end; card++) {
			int words = card->words ? (int)strlen(card->words) + 2 : 0, written = engine_write_card(p, card, NULL, 0);
			if (words > words_wide) words_wide = words;
			if (written > cards_wide) cards_wide = written;
		}
	if (words_wide > 50) words_wide = 50;
	if (cards_wide > 40) cards_wide = 40;
}

/* What the card is for, if somebody has written that beside it, its number, the card, and the stack after it. If it is a call, then what
 * has been called is on the next line. */
static void show_card(const engine *e, const engine_card *card, int at)
{
	char written[200];
	int wide = engine_write_card(e->program, card, written, sizeof written);
	printf("%-*s%4d  %s", words_wide, card->words ? card->words : "", at, written);
	if (e->state == ENGINE_RAISED || e->now.which || e->now.height) printf("%*s", wide < cards_wide ? cards_wide + 2 - wide : 2, "");
	if (e->state == ENGINE_RAISED) printf("%s", engine_exception_name(e->raised));
	else show_stack(e);
	show_meanwhile(words_wide + 8);
	if (card->kind == CARD_CALL_CLOSURE && e->state != ENGINE_RAISED) {
		const char *words = e->program->subprograms[e->now.which].words;
		engine_write_subprogram(e->program, e->now.which, written, sizeof written);
		printf("\n%-*s      %s", words_wide, words ? words : "", written);
	}
}

/* The last line is still open. In steps this waits for somebody to end it: Enter is for the next card, a number for so many of them, r
 * for the rest, and q to quit. */
static bool go_on(void)
{
	static long ahead;
	char keys[32] = "";
	bool ended = false;                                    /* by the terminal, which shows the Enter */
	if (showing == STEP && ahead-- <= 0) {
		printf("  ");
		fflush(stdout);
		ended = fgets(keys, sizeof keys, stdin) && at_keys;
		ahead = strtol(keys, NULL, 10) - 1;
		if (*keys == 'r' || feof(stdin)) showing = TRACE;
	}
	if (!ended) printf("\n");
	return *keys != 'q';
}

/* ---- a program ---- */

static const char *some(int64_t n, const char *things)
{
	static char text[2][64];
	static int other;
	char *t = text[other = !other];
	snprintf(t, sizeof *text, "%lld %s%s", (long long)n, things, n == 1 ? "" : "s");
	return t;
}

static const engine_card *next_card(const engine *e) { return &e->program->subprograms[e->now.which].cards[e->now.next]; }

static int tell_end(const engine *e, const char *path, long done)
{
	const char *after = some(done, "card");
	if (e->state == ENGINE_RAISED) {
		const engine_card *card = next_card(e);
		const ada_place *place = translation ? &origin_of(e, e->now.next)->at : NULL;
		if (place) printf("%s:%d:%d: ", path, place->line, place->column);
		else printf("%s:%d: ", path, card->line);
		printf("%s has raised %s, after %s.", engine_kind_name(card->kind), engine_exception_name(e->raised), after);
	} else {
		printf("%s, after %s.", e->state == ENGINE_DONE ? "Done" : "Out of steam", after);
	}
	printf(" The whale is %s up. Coins left: %d.\n", some(played.height, "tile"), (int)played.coins);
	return e->state != ENGINE_DONE;
}

/* Says what is wrong with a program in Ada, and shows the line, with the place marked below it. */
static void show_complaint(const char *path, const char *source, const ada_complaint *wrong)
{
	const ada_place at = wrong->at;
	fprintf(stderr, "%s:%d:%d: %s\n", path, at.line, at.column, wrong->words);
	if (!at.line) return;
	for (int n = 1; n < at.line; n++) source = strchr(source, '\n') + 1;
	const int long_is = (int)strcspn(source, "\r\n");
	fprintf(stderr, "    %.*s\n    ", long_is, source);
	for (int i = 0; i < at.column - 1; i++) fputc(i < long_is && source[i] == '\t' ? '\t' : ' ', stderr);
	for (int i = 0; i < at.length || !i; i++) fputc('^', stderr);
	fputc('\n', stderr);
}

static engine_program *load(const char *path)
{
	engine_complaint wrong;
	ada_complaint wrong_ada;
	pile text = { 0 };
	const size_t n = strlen(path);
	FILE *f = strcmp(path, "-") ? fopen(path, "r") : stdin;
	if (!f) { perror(path); return NULL; }
	read_all(&text, f);
	if (f != stdin) fclose(f);
	const bool in_ada = n > 4 && !strcasecmp(path + n - 4, ".adb");
	engine_program *program = NULL;
	if (in_ada && !(translation = ada_translate(text.text, &wrong_ada))) show_complaint(path, text.text, &wrong_ada);
	else if (!(program = engine_read(in_ada ? translation->cards : text.text, &wrong)))
		fprintf(stderr, "%s:%d: %s\n", in_ada ? "the cards of the translator" : path, wrong.line, wrong.words);
	free(text.text);
	return program;
}

static int run(const engine_program *program, const char *path, const engine_game *game, const engine_limits *limits)
{
	engine e;
	if (!engine_start(&e, program, game, limits)) return 2;
	bool going = true;
	if (showing != PLAIN) {
		const engine_subprogram *itself = program->subprograms;
		int more = 0;
		for (int i = 1; i < program->count; i++) more += program->subprograms[i].count;
		find_columns(program);
		if (!more) printf("%s: %s, and at most %s on the stack.", path, some(itself->count, "card"), some(itself->highest, "thing"));
		else printf("%s: %s, and %d in %s.", path, some(itself->count, "card"), more, some(program->count - 1, "subprogram"));
		show_meanwhile(0);
		if (showing == STEP) printf("\nEnter does the next card, a number so many of them, r the rest, and q quits.");
	}
	while (e.state == ENGINE_RUNS && (showing == PLAIN || (going = go_on()))) {
		const engine_card *card = next_card(&e);
		int at = e.now.next;
		if (showing != PLAIN) follow(&e, card);
		engine_step(&e);
		if (showing != PLAIN) show_card(&e, card, at);
	}
	if (showing != PLAIN && going) printf("\n");
	showing = PLAIN;
	if (line.size) end_line();
	int status = going ? tell_end(&e, path, limits->steam - e.left.steam) : 0;
	engine_stop(&e);
	return status;
}

/* ---- cards that somebody types in ----
 *
 * They are a program, too, which has got to its end. With another card it is a longer one, and goes on from there. Those of a subprogram
 * are only looked at, until nothing more can come after them. */

static const char greeting[] =
	"Type a card, and it is done at once. The stack is before the >, and its top comes last. After a SUBPROGRAM the cards are for\n"
	"later, and before the > is what kind of things will be there then. A ? lists the cards, and Enter by itself ends this.\n";

static pile own, others, begun;        /* the cards of the program itself, its subprograms, and the one that is being written */

static void show_cards(void)
{
	printf("  On a card is                                          and on the stack, with the top first\n"
	       "  L  a number, or TRUE or FALSE                         N     a number\n"
	       "  V  a variable: so far up from the bottom              T     a truth\n"
	       "  C  what has been captured, and the first is 0         a, b  anything\n"
	       "  N  a number                                           r     a reference to an a, such as ^N\n"
	       "  P  a place, which has its name before a colon         f     a closure: it is made with c, takes x and leaves y\n"
	       "  F  a subprogram, which has its name there, too        s     the closure whose cards are being done,\n"
	       "  G  what one captures, takes and leaves: [^N] N -> T   z     and what that has to leave\n"
	       "  X  an exception\n"
	       "  S  a text in quotes\n\n");
#define CARD(name, written, takes, leaves, follows) printf("  %-32s%-4s%2s -> %s\n", #name, written, takes, leaves);
#include "cards.h"
}

/* Reads all of the cards. If somebody is still writing a subprogram, there can be something missing. */
static engine_program *read_typed(bool so_far, engine_complaint *wrong)
{
	pile all = { 0 };
	add(&all, "", 0);
	for (int i = 0; i < 3; i++) {
		const pile *part = (const pile *[]){ &own, &others, &begun }[i];
		if (part->size) add(&all, part->text, part->size);
	}
	engine_program *program = so_far ? engine_read_so_far(all.text, wrong) : engine_read(all.text, wrong);
	free(all.text);
	return program;
}

/* Goes on with a program that has more cards at its end. False if that goes wrong, and then everything is as it was. */
static bool go_further(engine *e, engine_program **program, const engine_game *game, const engine_limits *limits)
{
	engine_complaint wrong;
	engine next;
	engine_program *longer = read_typed(false, &wrong);
	if (!longer) { printf("%s\n", wrong.words); return false; }
	if (!engine_start(&next, longer, game, limits)) { engine_free(longer); return false; }
	memcpy(next.stack, e->stack, sizeof *e->stack * (size_t)e->now.height);
	memcpy(next.heap, e->heap, sizeof *e->heap * (size_t)e->used);
	next.used = e->used;
	next.left.heap = e->left.heap;
	next.now = e->now;
	next.state = e->now.next < longer->subprograms->count ? ENGINE_RUNS : ENGINE_DONE;
	while (engine_step(&next) == ENGINE_RUNS) { }

	bool good = next.state == ENGINE_DONE;
	if (next.state == ENGINE_RAISED) printf("%s\n", engine_exception_name(next.raised));
	if (next.state == ENGINE_OUT_OF_STEAM) printf("Out of steam, after %s.\n", some(limits->steam, "card"));
	engine_stop(good ? e : &next);
	engine_free(good ? *program : longer);
	if (good) {
		*e = next;
		*program = longer;
	}
	return good;
}

/* Whether a subprogram begins on this line. It can have a name there. */
static bool begins_subprogram(const char *typed)
{
	const char *colon = typed + strcspn(typed, ":\"");
	if (*colon == ':') typed = colon + 1;
	return !strncasecmp(typed + strspn(typed, " \t"), "SUBPROGRAM", strlen("SUBPROGRAM"));
}

/* Takes another card for the subprogram that is being written, if it fits. If nothing more can come after it, that is the last one. */
static void write_further(const char *typed)
{
	engine_complaint wrong;
	const size_t before = begun.size;
	add(&begun, typed, strlen(typed));
	engine_program *program = read_typed(true, &wrong);
	if (!program) {
		printf("%s\n", wrong.words);
		begun.text[begun.size = before] = 0;
		return;
	}
	const engine_subprogram *last = &program->subprograms[program->count - 1];
	if (last->before[last->count] < 0 && !last->missing) {
		add(&others, begun.text, begun.size);
		begun.size = 0;
	}
	engine_free(program);
}

/* Somebody has had enough of a subprogram that isn't finished. */
static void drop_subprogram(void)
{
	engine_complaint wrong;
	engine_program *program = read_typed(false, &wrong);
	if (!program) printf("%s So it is gone.\n", wrong.words);
	engine_free(program);
	begun.size = 0;
}

/* The name of the subprogram that is being written, and what will be on its stack, or else what is on the stack now */
static void show_prompt(const engine *e)
{
	char types[1000] = "";
	engine_complaint wrong;
	engine_program *program = begun.size ? read_typed(true, &wrong) : NULL;
	if (program) {
		const engine_subprogram *last = &program->subprograms[program->count - 1];
		const int layer = last->before[last->count];
		if (layer > 0) engine_write_layer(program, layer, types, sizeof types);
		printf("%s:%s%s > ", last->name ? last->name : "SUBPROGRAM", *types ? " " : "", types);
	} else {
		show_stack(e);
		printf("%s> ", e->now.height ? " " : "");
	}
	engine_free(program);
	fflush(stdout);
}

static int by_hand(const engine_game *game, const engine_limits *limits)
{
	engine_complaint wrong;
	engine_program *program = engine_read("", &wrong);
	engine e;
	char typed[1024];
	if (!program || !engine_start(&e, program, game, limits)) return 2;
	printf("%s", greeting);
	for (;;) {
		show_prompt(&e);
		if (!fgets(typed, sizeof typed, stdin)) { printf("\n"); break; }
		if (!at_keys) printf("%s", typed);
		const char *first = typed + strspn(typed, " \t\r\n");
		if (!*first && !begun.size) break;
		if (!*first) { drop_subprogram(); continue; }
		if (*first == '?') { show_cards(); continue; }
		if (begun.size || begins_subprogram(typed)) { write_further(typed); continue; }
		const size_t before = own.size;
		add(&own, typed, strlen(typed));
		if (!go_further(&e, &program, game, limits)) own.text[own.size = before] = 0;
	}
	if (line.size) end_line();
	engine_stop(&e);
	engine_free(program);
	free(own.text);
	free(others.text);
	free(begun.text);
	return 0;
}

/* ---- */

static int usage(void)
{
	fprintf(stderr, "usage: ada-engine [--level 1-6] [--steam N] [--script FILE] [--trace | --step] PROGRAM.adb | PROGRAM.cards\n"
	                "       ada-engine --cards PROGRAM.adb\n"
	                "       ada-engine [--level 1-6] [--steam N] [--script FILE]\n");
	return 2;
}

int main(int argc, char **argv)
{
	const char *path = NULL, *script = NULL;
	bool only_cards = false;
	int level = 1;
	engine_limits limits = engine_usual;
	FILE *file = NULL;
	for (int i = 1; i < argc; i++) {
		const char *a = argv[i], *next = i + 1 < argc ? argv[i + 1] : NULL;
		if (!strcmp(a, "--trace")) showing = TRACE;
		else if (!strcmp(a, "--step")) showing = STEP;
		else if (!strcmp(a, "--cards")) only_cards = true;
		else if (*a != '-' || !a[1]) { if (path) return usage(); path = a; }
		else if (!next) return usage();
		else if (!strcmp(a, "--level")) level = atoi(argv[++i]);
		else if (!strcmp(a, "--steam")) limits.steam = atol(argv[++i]);
		else if (!strcmp(a, "--script")) script = argv[++i];
		else return usage();
	}
	if (level < 1 || level > 6 || limits.steam < 0 || (!path && (only_cards || showing != PLAIN))) return usage();
	engine_program *program = path ? load(path) : NULL;
	if (path && !program) return 2;
	if (only_cards) {
		if (!translation) return usage();
		fputs(translation->cards, stdout);
		engine_free(program);
		ada_translation_free(translation);
		return 0;
	}
	if (script && !(file = fopen(script, "w"))) { perror(script); return 2; }
	at_keys = isatty(STDIN_FILENO);

	whale_start(&played, level, told, file);
	engine_game game = whale_game(&played);
	game.put = put;
	int status = program ? run(program, path, &game, &limits) : by_hand(&game, &limits);
	whale_end(&played);
	engine_free(program);
	ada_translation_free(translation);
	if (file && fclose(file)) { perror(script); return 2; }
	free(line.text);
	free(meanwhile.text);
	return status;
}
