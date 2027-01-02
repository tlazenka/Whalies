/*
 * Goes through programs card by card, as Idris/src/Engine/Main.idr does, and has to write the same.
 *
 *     same < PROGRAMS                 a line with "program" and so much of the steam, the heap and the calls, then its cards, and so on.
 *                                     It ends with 1 if there is a card that no program has done.
 *     same made-up SEED HOW-MANY      writes programs like that which are made up
 *     same files FILE ...             ... which come from files, and have numbers instead of the names of places and subprograms. One in
 *                                     Ada is translated.
 *     same ada SEED HOW-MANY          ... which are translated from programs in Ada that are made up
 *
 * And what the translator makes of programs in Ada, which the one in Idris has to make of them, too:
 *
 *     same sources SEED HOW-MANY FILE ...     writes the programs of ada_programs.h, so many that are made up, the same with a mistake in each,
 *                                             and those in the files, and also some of them damaged. Before each is a line with "ada" and with
 *                                             how many lines it has. With "errand" it is one that has the package of that name.
 *     same translate < SOURCES                the cards of each, with numbers instead of the names of places, or "refused"
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ada_programs.h"
#include "engine.h"
#include "made_up.h"
#include "made_up_ada.h"
#include "translator.h"

/* A game without a whale. A tap on the left lifts it by three tiles and takes it to the right by one. One on the right lifts it by two,
 * and takes it to the left by one, and to a coin. In half a second it sinks by one. There is a flame at the twentieth tile, and one for
 * whoever waits too long. Asked for, it says the way, whether it is high up, and how high. Told something, it goes a tile to the right or
 * to the left, comes down, or pays coins. */
typedef struct { int64_t across, up, coins; } pretended;

static engine_exception tap(void *context, int side)
{
	pretended *whale = context;
	printf("  taps %d\n", side);
	whale->across += side == 0 ? 1 : -1;
	whale->up += side == 0 ? 3 : 2;
	if (side == 1 && whale->coins > 0) whale->coins--;
	return whale->up >= 20 ? RAISED_BURNT : RAISED_NOTHING;
}

static engine_exception wait_for(void *context, int64_t ticks)
{
	pretended *whale = context;
	printf("  waits %" PRId64 "\n", ticks);
	whale->up = whale->up > ticks / 30 ? whale->up - ticks / 30 : 0;
	return ticks > 1000 ? RAISED_BURNT : RAISED_NOTHING;
}

static int64_t across(void *context) { return ((pretended *)context)->across; }
static int64_t height(void *context) { return ((pretended *)context)->up; }
static int64_t coins(void *context) { return ((pretended *)context)->coins; }

static void put(void *context, const char *text)
{
	(void)context;
	if (!strcmp(text, "\n")) printf("  ends the line\n");
	else printf("  puts %s\n", text);
}

static engine_exception answer(void *context, int64_t which, int64_t *is)
{
	const pretended *whale = context;
	printf("  is asked %" PRId64 "\n", which);
	if (which < 0 || which > 2) return RAISED_PROGRAM_ERROR;
	*is = which == 0 ? ((whale->across % 2) + 2) % 2 : which == 1 ? whale->up > 4 : whale->up;
	return RAISED_NOTHING;
}

static engine_exception tell(void *context, int64_t which, int64_t what)
{
	pretended *whale = context;
	printf("  is told %" PRId64 " %" PRId64 "\n", which, what);
	if (which < 0 || which > 2) return RAISED_PROGRAM_ERROR;
	if (which == 2 && what > whale->coins) return RAISED_BURNT;
	if (which == 0) whale->across += what == 0 ? 1 : -1;
	else if (which == 1) whale->up = 0;
	else whale->coins -= what;
	return RAISED_NOTHING;
}

static bool done[CARD_KINDS_WITHOUT_A_STORE];

static void run(const char *cards, const engine_limits *limits)
{
	static char value[100000];
	engine_complaint wrong;
	engine_program *program = engine_read(cards, &wrong);
	pretended whale = { 1, 3, 5 };
	engine_game game = { tap, wait_for, across, height, coins, put, &whale, answer, tell };
	engine e;
	if (!program) {
		if (wrong.card < 0) printf("a card that can't be read\n");
		else printf("refused at %d.%d\n", wrong.which, wrong.card);
		return;
	}
	if (!engine_start(&e, program, &game, limits)) exit(2);
	while (e.state == ENGINE_RUNS) {
		const int which = e.now.which, n = e.now.next;
		const engine_card *card = &program->subprograms[which].cards[n];
		done[card->kind] = true;
		if (engine_step(&e) == ENGINE_RAISED) {
			printf("%s at %d.%d %s", engine_exception_name(e.raised), which, n, engine_kind_name(card->kind));
			break;
		}
		printf("%d.%d %s", which, n, engine_kind_name(card->kind));
		for (int up = 0; up < e.now.height; up++) {
			engine_write_value(&e, up, value, sizeof value);
			printf(" %s", value);
		}
		printf("\n");
	}
	printf("%s, %ld left\n", e.state == ENGINE_DONE ? "done" : e.state == ENGINE_RAISED ? "" : "out of steam", e.left.steam);
	engine_stop(&e);
	engine_free(program);
}

/* What there is in a file, or in the standard input */
static char *contents(FILE *f)
{
	size_t size = 0, room = 65536;
	char *text = malloc(room);
	while (text) {
		size += fread(text + size, 1, room - size - 1, f);
		text[size] = 0;
		if (size < room - 1) break;
		text = realloc(text, room *= 2);
	}
	return text;
}

/* 0: it is written, or left out because somebody has refused it: there is nothing to run then. */
static int punch(const char *name, const char *text, bool in_ada)
{
	static char cards[1000000];
	engine_complaint wrong = { .card = 0 };
	ada_complaint wrong_ada;
	ada_translation *translation = in_ada ? ada_translate(text, &wrong_ada) : NULL;
	if (in_ada && !translation) return 0;
	engine_program *program = engine_read(in_ada ? translation->cards : text, &wrong);
	ada_translation_free(translation);
	if (!program) {
		if (in_ada || wrong.card < 0) fprintf(stderr, "%s:%d: %s\n", name, wrong.line, wrong.words);
		return in_ada || wrong.card < 0 ? 2 : 0;
	}
	for (int i = 0; i < program->count; i++) program->subprograms[i].name = NULL;
	if (engine_write(program, cards, sizeof cards) < (int)sizeof cards) printf("program 1000 1000 100\n%s", cards);
	engine_free(program);
	return 0;
}

static int punch_file(const char *path)
{
	const size_t n = strlen(path);
	FILE *f = fopen(path, "r");
	if (!f) { perror(path); return 2; }
	char *text = contents(f);
	fclose(f);
	const int status = text ? punch(path, text, n > 4 && !strcmp(path + n - 4, ".adb")) : 2;
	free(text);
	return status;
}

static int punch_made_up(unsigned from, int many)
{
	static made_up_program made;
	for (int i = 0; i < many; i++) {
		make_up_ada(from + (unsigned)i, &made);
		if (punch("a program that is made up", made.text, true)) return 2;
	}
	return 0;
}

/* ---- the translator ---- */

static void write_source(const char *which, const char *text)
{
	const size_t n = strlen(text);
	int lines = 0;
	for (const char *c = text; *c; c++) lines += *c == '\n';
	if (n && text[n - 1] != '\n') lines++;
	printf("%s %d\n%s%s", which, lines, text, n && text[n - 1] != '\n' ? "\n" : "");
}

/* So many times the same, each time with something else that is wrong with it. Sometimes it is still a program. */
static void write_damaged(const char *which, const char *text, int times)
{
	static char damaged[110000];
	static unsigned seed = 1;
	for (; times > 0; times--) {
		strcpy(damaged, text);
		damage_ada(damaged, &seed);
		write_source(which, damaged);
	}
}

static void write_list(const char *which, const ada_program *list, size_t count)
{
	const char *package = strcmp(which, "ada") ? errand.name : "Whaley";
	for (size_t i = 0; i < count; i++) {
		static char text[5000];
		snprintf(text, sizeof text, "with %s; use %s; with Ada.Text_IO; use Ada.Text_IO;\nprocedure Test is\n%s\nbegin\n%s\nend Test;\n",
		         package, package, list[i].declared, list[i].does);
		write_source(which, text);
		write_damaged(which, text, 10);
	}
}

static int write_sources(unsigned from, int many, char **paths, int count)
{
	static made_up_program made;
	write_list("ada", programs, sizeof programs / sizeof *programs);
	write_list("ada", mistakes, sizeof mistakes / sizeof *mistakes);
	write_list("ada", punched, sizeof punched / sizeof *punched);
	write_list("errand", errands, sizeof errands / sizeof *errands);
	write_list("errand", wrong_errands, sizeof wrong_errands / sizeof *wrong_errands);
	for (size_t i = 0; i < sizeof whole / sizeof *whole; i++) write_source("ada", whole[i].text);
	for (int i = 0; i < many; i++) {
		make_up_ada(from + (unsigned)i, &made);
		write_source("ada", made.text);
		write_damaged("ada", made.text, 2);
		make_up_a_mistake(from + (unsigned)i, &made);
		write_source("ada", made.text);
	}
	for (int i = 0; i < count; i++) {
		FILE *f = fopen(paths[i], "r");
		if (!f) { perror(paths[i]); return 2; }
		char *text = contents(f);
		fclose(f);
		if (text) write_source("ada", text);
		free(text);
	}
	return 0;
}

static int translate(char *text)
{
	static char cards[1000000];
	int number = 0;
	while (text && (!strncmp(text, "ada ", 4) || !strncmp(text, "errand ", 7))) {
		const ada_package *package = *text == 'e' ? &errand : NULL;
		int lines = atoi(strchr(text, ' ') + 1);
		char *source = text + strcspn(text, "\n"), *end;
		ada_complaint wrong_ada;
		engine_complaint wrong;
		if (*source) source++;
		for (end = source; lines > 0 && *end; lines--) end += strcspn(end, "\n") + 1;
		const char after = *end;
		*end = 0;
		printf("program %d\n", ++number);
		ada_translation *translation = ada_translate_for(package, source, &wrong_ada);
		engine_program *program = translation ? engine_read(translation->cards, &wrong) : NULL;
		if (translation && !program) return 2;
		if (!translation) printf("refused\n");
		else if (engine_write(program, cards, sizeof cards) < (int)sizeof cards) printf("%s", cards);
		if (program) engine_free(program);
		ada_translation_free(translation);
		*end = after;
		text = end;
	}
	return 0;
}

int main(int argc, char **argv)
{
	if (argc >= 4 && !strcmp(argv[1], "sources")) return write_sources((unsigned)atoi(argv[2]), atoi(argv[3]), argv + 4, argc - 4);
	if (argc == 2 && !strcmp(argv[1], "translate")) return translate(contents(stdin));
	if (argc == 4 && !strcmp(argv[1], "made-up")) {
		make_up((unsigned)atoi(argv[2]), atoi(argv[3]), stdout);
		return 0;
	}
	if (argc == 4 && !strcmp(argv[1], "ada")) return punch_made_up((unsigned)atoi(argv[2]), atoi(argv[3]));
	for (int i = 2; i < argc; i++)
		if (punch_file(argv[i])) return 2;
	if (argc > 1) return 0;

	char *text = contents(stdin);
	for (char *at = text ? strstr(text, "program ") : NULL, *next; at; at = next) {
		engine_limits limits = { 0, 0, 0 };
		char *cards = at + strcspn(at, "\n");
		next = strstr(cards, "\nprogram ");
		if (next) *next++ = 0;
		if (*cards) *cards++ = 0;
		printf("%s\n", at);
		sscanf(at, "program %ld %d %d", &limits.steam, &limits.heap, &limits.calls);
		run(cards, &limits);
	}
	free(text);

	int missing = 0;
	for (int kind = 0; kind < CARD_KINDS_WITHOUT_A_STORE; kind++)
		if (!done[kind] && kind != CARD_SUBPROGRAM) fprintf(stderr, "%s: no program has done %s\n", argv[0], engine_kind_name((engine_kind)kind)), missing = 1;
	return missing;
}
