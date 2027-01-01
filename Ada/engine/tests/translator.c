/*
 * What the translator makes of programs in Ada: those in ada_programs.h, those in ../programs, some that are made up, the same with one
 * mistake in each, and some that are damaged. The machine always has to take its cards.
 *
 *     ada_translator_test PROGRAMS [FIRST HOW-MANY]          the folder, and which programs are made up: 1 2000 if nothing is said
 */
#include <ctype.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ada_programs.h"
#include "engine.h"
#include "made_up_ada.h"
#include "translator.h"

static int failures;

static void fail(const char *what, const char *program, const char *comes, const char *should)
{
	printf("FAIL  %s: %.600s\n      comes to   %.600s\n      and not to %.600s\n", what, program, comes, should);
	failures++;
}

/* ---- a game that only says what it has been asked ---- */

static char said[200000];
static size_t said_length;

static void say(const char *what)
{
	const size_t n = strlen(what);
	if (said_length + n >= sizeof said) return;
	memcpy(said + said_length, what, n + 1);
	said_length += n;
}

static engine_exception tap(void *context, int side)
{
	(void)context;
	say(side ? "[right]" : "[left]");
	return RAISED_NOTHING;
}

/* Whoever waits for 13 is unlucky, unless nobody has written the program. */
static engine_exception wait_for(void *context, int64_t ticks)
{
	char text[40];
	snprintf(text, sizeof text, "[%" PRId64 "]", ticks);
	say(text);
	return ticks == 13 && !context ? RAISED_BURNT : RAISED_NOTHING;
}

static int64_t across(void *context) { (void)context; return MADE_UP_ACROSS; }
static int64_t height(void *context) { (void)context; return MADE_UP_HEIGHT; }
static int64_t coins(void *context) { (void)context; return MADE_UP_COINS; }
static void put(void *context, const char *text) { (void)context; say(strcmp(text, "\n") ? text : "/"); }

/* And one that brings a package along: ada_programs.h has it, with what it answers. */
static engine_exception answer(void *context, int64_t which, int64_t *is)
{
	static const int64_t answers[] = { 1, 1, 5 };
	(void)context;
	*is = answers[which];
	return RAISED_NOTHING;
}

static engine_exception tell(void *context, int64_t which, int64_t what)
{
	char text[40];
	(void)context;
	snprintf(text, sizeof text, which == 1 ? "[land]" : which == 0 ? "[go %" PRId64 "]" : "[pay %" PRId64 "]", what);
	say(text);
	return RAISED_NOTHING;
}

static const ada_package *package;             /* what the programs are translated for: NULL is the game with the whale */

/* ---- what comes of a program ---- */

/* Translates it, and reads its cards. NULL: the complaint is in `comes`, or the one of the machine, which may never have one. */
static engine_program *load(const char *text, ada_translation **translation, char *comes, size_t size)
{
	ada_complaint wrong;
	engine_complaint refused;
	*translation = ada_translate_for(package, text, &wrong);
	if (!*translation) {
		snprintf(comes, size, "%d:%d: %s", wrong.at.line, wrong.at.column, wrong.words);
		return NULL;
	}
	engine_program *program = engine_read((*translation)->cards, &refused);
	if (program) return program;
	snprintf(comes, size, "THE MACHINE REFUSES IT: %s", refused.words);
	ada_translation_free(*translation);
	*translation = NULL;
	return NULL;
}

static engine_state run(engine *e, const engine_program *program, long steam, void *context)
{
	const engine_game whale = { tap, wait_for, across, height, coins, put, context, NULL, NULL };
	const engine_game other = { .put = put, .context = context, .ask = answer, .tell = tell };
	const engine_limits limits = { .steam = steam, .heap = 10, .calls = 5 };
	if (!engine_start(e, program, package ? &other : &whale, &limits)) exit(2);
	*said = 0;
	said_length = 0;
	while (engine_step(e) == ENGINE_RUNS) { }
	return e->state;
}

static void play(const char *text, char *comes, size_t size)
{
	ada_translation *translation;
	engine_program *program = load(text, &translation, comes, size);
	engine e;
	if (!program) return;
	run(&e, program, 100000, NULL);
	if (e.state == ENGINE_RAISED) {
		const engine_card *card = &program->subprograms->cards[e.now.next];
		const ada_place at = translation->lines[card->line - 1].at;
		snprintf(comes, size, "%.1000s %s at %d:%d %s", said, engine_exception_name(e.raised), at.line, at.column, engine_kind_name(card->kind));
	} else {
		snprintf(comes, size, "%.1000s%s", said, e.state == ENGINE_DONE ? "" : " OUT OF STEAM");
	}
	engine_stop(&e);
	engine_free(program);
	ada_translation_free(translation);
}

/* ---- programs that are written down ---- */

static const char *in_full(const ada_program *program)
{
	static char text[5000];
	const char *name = package ? package->name : "Whaley";
	snprintf(text, sizeof text, "with %s; use %s; with Ada.Text_IO; use Ada.Text_IO;\nprocedure Test is\n%s\nbegin\n%s\nend Test;\n",
	         name, name, program->declared, program->does);
	return text;
}

static void try_all(const char *what, const ada_program *list, size_t count)
{
	char comes[2000];
	for (size_t i = 0; i < count; i++) {
		const char *text = in_full(&list[i]);
		play(text, comes, sizeof comes);
		if (strcmp(comes, list[i].comes)) fail(what, text, comes, list[i].comes);
	}
	printf("%zu %s\n", count, what);
}

static void try_whole(void)
{
	char comes[2000];
	for (size_t i = 0; i < sizeof whole / sizeof *whole; i++) {
		play(whole[i].text, comes, sizeof comes);
		if (strcmp(comes, whole[i].comes)) fail("whole programs", whole[i].text, comes, whole[i].comes);
	}
	printf("%zu whole programs\n", sizeof whole / sizeof *whole);
}

static void try_punched(void)
{
	char comes[2000];
	for (size_t i = 0; i < sizeof punched / sizeof *punched; i++) {
		const char *text = in_full(&punched[i]);
		ada_translation *translation;
		engine_program *program = load(text, &translation, comes, sizeof comes);
		if (program) engine_write(program, comes, sizeof comes);
		for (char *c = comes; *c; c++) if (*c == '\n') *c = ';';
		if (strcmp(comes, punched[i].comes)) fail("cards", text, comes, punched[i].comes);
		engine_free(program);
		ada_translation_free(translation);
	}
	printf("%zu programs with their cards\n", sizeof punched / sizeof *punched);
}

/* ---- programs in files ---- */

static char *contents(const char *folder, const char *name)
{
	static char texts[2][100000];
	static int other;
	char path[1000], *text = texts[other = !other];
	snprintf(path, sizeof path, "%s/%s", folder, name);
	FILE *f = fopen(path, "r");
	if (!f) { perror(path); exit(2); }
	text[fread(text, 1, sizeof texts[0] - 1, f)] = 0;
	fclose(f);
	return text;
}

/* Somebody has written the cards of these by hand, or Idris has. The translator has to come to the same ones. */
static void try_files(const char *folder)
{
	static const char *const pairs[][2] = {
		{ "climb.adb", "climb.cards" }, { "countdown.adb", "countdown.cards" }, { "burnt.adb", "burnt.cards" }, { "four_coins.adb", "four-coins.cards" },
	};
	static char mine[10000], theirs[10000];
	for (size_t i = 0; i < sizeof pairs / sizeof *pairs; i++) {
		ada_translation *translation;
		engine_complaint wrong;
		engine_program *program = load(contents(folder, pairs[i][0]), &translation, mine, sizeof mine);
		engine_program *cards = engine_read(contents(folder, pairs[i][1]), &wrong);
		if (program) engine_write(program, mine, sizeof mine);
		if (cards) engine_write(cards, theirs, sizeof theirs);
		if (!cards || strcmp(mine, theirs)) fail("files", pairs[i][0], mine, theirs);
		engine_free(program);
		engine_free(cards);
		ada_translation_free(translation);
	}
	printf("%zu programs with the cards of others\n", sizeof pairs / sizeof *pairs);
}

/* What a program can ask of the game is written down for people, too. The translator has to know all of it, and in the same way. */
static void try_package(const char *folder)
{
	static const struct { const char *declared, *program; } parts[] = {
		{ "type Side is (Left, Right);", "S : Side := Left; T : Side := Right; begin if S < T and Side'Pos (Side'Last) = 1 then" },
		{ "procedure Tap (Where : Side);", "begin Tap (Where => Left); if True then" },
		{ "procedure Wait (Ticks : Natural);", "begin Wait (Ticks => Natural'(1)); if True then" },
		{ "function Across return Natural;", "begin case Across is when Natural => null; end case; if True then" },
		{ "function Height return Natural;", "begin case Height is when Natural => null; end case; if True then" },
		{ "function Coins  return Natural;", "begin case Coins is when Natural => null; end case; if True then" },
		{ "Burnt : exception;", "begin if Height = 0 then raise Burnt; else" },
	};
	const char *package = contents(folder, "whaley.ads");
	char text[1000], comes[1000];
	int count = 0;
	for (const char *line = package; line; line = strchr(line, '\n')) {
		line += *line == '\n';
		count += strncmp(line, "   ", 3) == 0 && line[3] != '-';
	}
	for (size_t i = 0; i < sizeof parts / sizeof *parts; i++) {
		if (!strstr(package, parts[i].declared)) fail("whaley.ads", parts[i].declared, "nothing", "a line of it");
		snprintf(text, sizeof text, "with Whaley; use Whaley; with Ada.Text_IO; procedure T is %s Ada.Text_IO.Put (\"good\"); end if; end T;", parts[i].program);
		play(text, comes, sizeof comes);
		if (strlen(comes) < 4 || strcmp(comes + strlen(comes) - 4, "good")) fail("whaley.ads", text, comes, "good");
	}
	if (count != (int)(sizeof parts / sizeof *parts)) fail("whaley.ads", "It has so many declarations", "another number", "the one that is tried here");
}

/* ---- programs that are made up ---- */

static bool same_name(const char *a, const char *b)
{
	while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
	return !*a && !*b;
}

/* At the end every variable of the program is where the translator says it is, and has the value that it should have. */
static void look_at_values(const engine *e, const ada_translation *translation, const made_up_program *made)
{
	const int last = translation->lines[translation->count].variable;
	char is[60], should[60];
	for (int i = 0; i < made->value_count; i++) {
		int at = last;
		while (at >= 0 && !same_name(translation->variables[at].name, made->values[i].name)) at = translation->variables[at].before;
		const int64_t value = at >= 0 ? e->stack[translation->variables[at].slot] : made->values[i].value + 1;
		if (value == made->values[i].value) continue;
		snprintf(is, sizeof is, at >= 0 ? "%s = %" PRId64 : "no %s", made->values[i].name, value);
		snprintf(should, sizeof should, "%s = %" PRId64, made->values[i].name, made->values[i].value);
		fail("made up, at its end", made->text, is, should);
	}
}

static void try_made_up(int from, int many)
{
	static made_up_program made;
	int done = 0, endless = 0;
	for (int i = from; i < from + many && failures < 5; i++) {
		char what[40], comes[2000];
		ada_translation *translation;
		engine e;
		make_up_ada((unsigned)i, &made);
		snprintf(what, sizeof what, "made up, %d", i);
		engine_program *program = load(made.text, &translation, comes, sizeof comes);
		if (!program) { fail(what, made.text, comes, made.ends ? made.ends : "something"); continue; }
		const engine_state state = run(&e, program, 1000000, &made);
		const char *ends = state == ENGINE_DONE ? "done" : state == ENGINE_RAISED ? engine_exception_name(e.raised) : "out of steam";
		if (!made.ends) {
			/* Nobody has waited for its end. As far as somebody has, it is the same. */
			const size_t n = strlen(made.does) < said_length ? strlen(made.does) : said_length;
			if (strncmp(made.does, said, n)) fail(what, made.text, said, made.does);
			endless++;
		} else if (strcmp(ends, made.ends) || strcmp(said, made.does)) {
			fail(what, made.text, strcmp(ends, made.ends) ? ends : said, strcmp(ends, made.ends) ? made.ends : made.does);
		} else if (state == ENGINE_DONE) {
			look_at_values(&e, translation, &made);
			done++;
		}
		engine_stop(&e);
		engine_free(program);
		ada_translation_free(translation);
	}
	printf("%d programs that are made up, of which %d get to their end and %d go on for ever\n", many, done, endless);
}

/* One value has another type than it has to have. There is a complaint, and it is about the statement or the declaration that this is in. */
static void try_mistakes(int from, int many)
{
	static made_up_program made;
	for (int i = from; i < from + many && failures < 5; i++) {
		char comes[1000];
		ada_translation *translation;
		int line = 1, column = 1;
		make_up_a_mistake((unsigned)i, &made);
		engine_program *program = load(made.text, &translation, comes, sizeof comes);
		if (program) snprintf(comes, sizeof comes, "cards");
		else sscanf(comes, "%d:%d:", &line, &column);
		const char *at = made.text;
		while (--line > 0) at = strchr(at, '\n') + 1;
		const size_t place = (size_t)(at - made.text) + (size_t)column - 1;
		made.text[made.to] = 0;
		if (program || place < made.from || place > made.to) fail("a mistake", made.text + made.from, comes, "a complaint about it");
		engine_free(program);
		ada_translation_free(translation);
	}
	printf("%d programs that are made up, each with a mistake\n", many);
}

/* ---- programs that are damaged ---- */

/* Whatever comes of it, there is a complaint with a place, or cards that the machine takes. */
static void damage(const char *text, int times)
{
	static char damaged[110000];
	static unsigned seed = 1;
	for (; times > 0; times--) {
		char comes[1000];
		ada_translation *translation;
		strcpy(damaged, text);
		damage_ada(damaged, &seed);
		engine_program *program = load(damaged, &translation, comes, sizeof comes);
		int lines = 1, line = 0;
		for (const char *c = damaged; *c; c++) lines += *c == '\n';
		if (program) {
			engine e;
			run(&e, program, 1000, NULL);
			engine_stop(&e);
		} else if (sscanf(comes, "%d:", &line) != 1 || line < 1 || line > lines) {
			fail("damaged", damaged, comes, "a place in the program");
		}
		engine_free(program);
		ada_translation_free(translation);
	}
}

static void try_damaged(void)
{
	static made_up_program made;
	int count = 0;
	for (size_t i = 0; i < sizeof programs / sizeof *programs; i++, count += 20) damage(in_full(&programs[i]), 20);
	for (int i = 1; i <= 200; i++, count += 20) {
		make_up_ada((unsigned)i, &made);
		damage(made.text, 20);
	}
	printf("%d programs that are damaged\n", count);
}

/* ---- programs that go deep, or on for long ---- */

/* So many times the same, then something else, and then again so many times something */
static void repeat(const char *begin, const char *before, const char *middle, const char *after, const char *end, int times, const char *should)
{
	const size_t size = strlen(begin) + strlen(middle) + strlen(end) + (strlen(before) + strlen(after)) * (size_t)times + 1;
	char *text = malloc(size), *to = text, comes[1000];
	if (!text) exit(2);
	to += sprintf(to, "%s", begin);
	for (int i = 0; i < times; i++) to += sprintf(to, "%s", before);
	to += sprintf(to, "%s", middle);
	for (int i = 0; i < times; i++) to += sprintf(to, "%s", after);
	sprintf(to, "%s", end);
	play(text, comes, sizeof comes);
	if (!strstr(comes, should)) fail("deep", text, comes, should);
	free(text);
}

static void try_deep(void)
{
	static const char begin[] = "with Ada.Text_IO; use Ada.Text_IO; procedure T is A : Integer := 1; begin ", end[] = "Put (A'Image); end T;";
	static const char too_deep[] = "That is too deep for the translator.";
	const struct { int times; const char *should; } tries[] = { { 150, " 2" }, { 5000, too_deep } };
	for (int i = 0; i < 2; i++) {
		const int times = tries[i].times;
		const char *should = tries[i].should;
		repeat(begin, "if A = 1 then ", "A := 2; ", "end if; ", end, times, should);
		repeat(begin, "loop ", "A := 2; ", "exit; end loop; ", end, times, should);
		repeat(begin, "begin ", "A := 2; ", "end; ", end, times, should);
		repeat("with Ada.Text_IO; use Ada.Text_IO; procedure T is A : Integer := 1; begin A := ", "(", "2", ")", "; Put (A'Image); end T;", times, should);
		repeat("with Ada.Text_IO; use Ada.Text_IO; procedure T is A : Integer := 1; begin A := A - A + 2", " + 0", "", "", "; Put (A'Image); end T;", times, should);
		repeat("with Ada.Text_IO; use Ada.Text_IO; procedure T is A : Integer := 1; begin A := (if A = 3 then 1", " elsif A = 4 then 5", " else 2", "",
		       "); Put (A'Image); end T;", times / 2, should);
	}
	repeat(begin, "if A = 3 then A := 7; elsif A = 1 then A := A + 1; elsif A = 2 then A := A - 1; end if; ", "", "", end, 3000, " 1");
	repeat(begin, "A := A + 1; ", "", "", end, 15000, " 15001");
	repeat("with Ada.Text_IO; use Ada.Text_IO; procedure T is A : Integer := 1; begin if A = 2 then A := 3; ", "elsif A = 2 then A := 3; ", "", "",
	       "end if; Put (A'Image); end T;", 3000, " 1");
	printf("programs that are deep, and long\n");
}

int main(int argc, char **argv)
{
	if (argc != 2 && argc != 4) {
		fprintf(stderr, "usage: %s PROGRAMS [FIRST HOW-MANY]\n", argv[0]);
		return 2;
	}
	try_all("programs", programs, sizeof programs / sizeof *programs);
	try_all("mistakes", mistakes, sizeof mistakes / sizeof *mistakes);
	package = &errand;
	try_all("programs for a game with a package of its own", errands, sizeof errands / sizeof *errands);
	try_all("mistakes in those", wrong_errands, sizeof wrong_errands / sizeof *wrong_errands);
	package = NULL;
	try_whole();
	try_punched();
	try_files(argv[1]);
	try_package(argv[1]);
	try_deep();
	try_damaged();
	try_made_up(argc == 4 ? atoi(argv[2]) : 1, argc == 4 ? atoi(argv[3]) : 2000);
	try_mistakes(argc == 4 ? atoi(argv[2]) : 1, argc == 4 ? atoi(argv[3]) : 2000);
	printf("%d of them wrong\n", failures);
	return failures != 0;
}
