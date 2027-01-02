/*
 * Scripts inside another program: what they are given and what comes back, how they take turns, what they can't do, and going back.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "script.h"

static int failed;

static void is(const char *what, bool good)
{
	printf("%s %s\n", good ? "ok  " : "FAIL", what);
	failed += !good;
}

/* ---- a world for them: somebody who is here, and hears what the script says ---- */

typedef struct { int64_t moved, asked; char heard[1000]; } person;

static int64_t near(void *p, demandada_script *s, const int64_t *given) { (void)s; (void)given; return ++((person *)p)->asked; }
static int64_t low(void *p, demandada_script *s, const int64_t *given) { (void)p; (void)s; return given[0] - 300; }
static int64_t move(void *p, demandada_script *s, const int64_t *given)
{
	person *who = p;
	char line[100];
	(void)s;
	snprintf(line, sizeof line, "%d %d %d %d;", (int)given[0], (int)given[1], (int)given[2], (int)given[3]);
	strncat(who->heard, line, sizeof who->heard - strlen(who->heard) - 1);
	who->moved += given[1];
	return 0;
}
static int64_t say(void *p, demandada_script *s, const int64_t *given)
{
	char text[256];
	demandada_text(s, given[0], text);
	strncat(((person *)p)->heard, text, sizeof ((person *)p)->heard - strlen(((person *)p)->heard) - 1);
	return (int64_t)strlen(text);
}
static int64_t called(void *p, demandada_script *s, const int64_t *given)
{
	char text[40];
	(void)p;
	snprintf(text, sizeof text, "nobody %d", (int)given[1]);
	demandada_put_text(s, given[0], text, 255);
	return 0;
}
static int64_t find(void *p, demandada_script *s, const int64_t *given)
{
	uint8_t *x = demandada_bytes(s, given[0], 2), *y = demandada_bytes(s, given[1], 2);
	(void)p;
	if (!x || !y) return 0;
	x[0] = 0x2C, x[1] = 0x01;                                            /* 300 */
	y[0] = 0xFB, y[1] = 0xFF;                                            /* -5 */
	return 256;                                                          /* as true as 1 is */
}

static int64_t lift(void *p, demandada_script *s, const int64_t *given) { (void)p; if (given[0] > 3) demandada_fail(s); return given[0]; }

static const demandada_thing things[] = {
	{ "lift", lift }, { "near", near }, { "low", low }, { "move", move }, { "say", say }, { "called", called }, { "find", find }, { "wait", demandada_wait }, { NULL, NULL },
};
static const char unit[] =
	"unit world;\n"
	"interface\n"
	"  type mood = (calm, glad);\n"
	"  function near : integer;\n"
	"  function low(n : word) : shortint;\n"
	"  procedure move(which : byte; by : integer; how : mood; now : boolean);     { SYSTEM has one of this name, too }\n"
	"  function say(const what : string) : integer;\n"
	"  function called(which : word) : string;\n"
	"  function find(var x, y : integer) : boolean;\n"
	"  procedure wait(ticks : word);\n"
	"  procedure rest(ticks : word);\n"
	"  function lift(weight : integer) : integer;\n"
	"  procedure hold(weight : integer);\n"
	"implementation\n"
	"  function lift; external 'WORLD';\n"
	"  procedure hold(weight : integer); begin if lift(weight) > 2 then weight := 0 end;\n"
	"  function near; external 'WORLD';\n"
	"  function low; external 'WORLD';\n"
	"  procedure move; external 'WORLD';\n"
	"  function say; external 'WORLD';\n"
	"  function called; external 'World';\n"
	"  function find; external 'WORLD';\n"
	"  procedure wait; external 'WORLD';\n"
	"  procedure rest(ticks : word); external 'WORLD' name 'WAIT';\n"
	"end.\n";

static void writes(void *p, char letter)
{
	person *who = p;
	const size_t n = strlen(who->heard);
	if (letter != '\r' && n + 1 < sizeof who->heard) who->heard[n] = letter, who->heard[n + 1] = 0;
}

static const demandada_world world = { .name = "world", .unit = unit, .things = things, .writes = writes };

static demandada_program *program(const char *text)
{
	char whole[2000];
	demandada_complaint wrong;
	snprintf(whole, sizeof whole, "uses world; %s", text);
	demandada_program *p = demandada_program_new("TEST.PAS", whole, &world, &wrong);
	if (!p) printf("FAIL %s:%d:%d: %s\n", wrong.file, wrong.at.line, wrong.at.column, wrong.words), exit(1);
	return p;
}

/* What such a program makes of a person, if it is over after so many turns */
static bool does(const char *text, int turns, const char *heard)
{
	person who = { 0 };
	demandada_program *p = program(text);
	demandada_script *s = demandada_script_new(p, &who);
	int n = 1;
	while (n < 1000 && demandada_turn(s, 100000) < DEMANDADA_OVER) n++;
	const bool good = n == turns && !strcmp(who.heard, heard);
	if (!good) printf("     %d turns, and heard: %s\n", n, who.heard);
	demandada_script_free(s);
	demandada_program_free(p);
	return good;
}

static bool refused(const char *text, int line, int column, const char *words)
{
	demandada_complaint wrong;
	demandada_program *p = demandada_program_new("TEST.PAS", text, &world, &wrong);
	const bool good = !p && wrong.at.line == line && wrong.at.column == column && strstr(wrong.words, words);
	if (!good && !p) printf("     %d:%d: %s\n", wrong.at.line, wrong.at.column, wrong.words);
	demandada_program_free(p);
	return good;
}

/* To and fro, and it looks for the nearest of sixteen things. */
static const char walker[] =
	"var i, x, best, step : integer; seen : array[1..16] of integer;\n"
	"begin\n"
	"  x := near mod 10; step := 1;\n"
	"  for i := 1 to 16 do seen[i] := i * 37 mod 100;\n"
	"  repeat\n"
	"    best := maxint;\n"
	"    for i := 1 to 16 do if abs(seen[i] - x) < best then best := abs(seen[i] - x);\n"
	"    if (x > 100) or (x < 0) then step := -step;\n"
	"    inc(x, step);\n"
	"    if best < 4 then move(1, step, calm, true) else move(2, -step * 3, glad, false);\n"
	"    wait(1)\n"
	"  until false\n"
	"end.";

int main(void)
{
	is("numbers, names and truths, from the left to the right", does("begin move(200, -7, glad, true); move(1, 2, calm, false) end.", 1, "200 -7 1 1;1 2 0 0;"));
	is("a function gives a number that fits its type", does("begin write(near, ' ', low(200), ' ', low(430), ' ', low(40)) end.", 1, "1 -100 -126 -4"));
	is("a text and a string that is put together", does("var n : integer; begin n := say('a'); n := n + say('bc' + called(7)); write(' ', n) end.", 1, "abcnobody 7 11"));
	is("a string for a variable", does("var n : string[20]; begin n := called(12); write('<', n, '> ', length(n)) end.", 1, "<nobody 12> 9"));
	is("variables that are filled", does("var x, y : integer; begin write(find(x, y), ' ', x, ' ', y) end.", 1, "TRUE 300 -5"));
	is("what nobody wants to know", does("var x, y : integer; begin near; find(x, y); called(3); write(near) end.", 1, "2"));
	is("a turn ends where the script waits", does("begin write('a'); wait(1); write('b'); wait(3); write('c'); wait(0); write('d') end.", 5, "abcd"));
	is("... also deep inside", does("procedure p(n : integer); begin if n > 0 then begin write(n); rest(1); p(n - 1); write(n) end end; begin p(3) end.", 4, "321123"));

	is("a name that the game does not have", refused("uses world;\nprocedure jump; external 'WORLD'; begin end.", 2, 26, "There is no jump in a library world here."));
	is("a library that is not there", refused("procedure jump; external 'MOON'; begin end.", 1, 26, "There is no jump in a library moon here."));
	is("too much is given", refused("uses world; begin wait(1, 2) end.", 1, 25, "isn't given so much"));
	is("something else is given", refused("uses world; begin move(1, 2, 3, true) end.", 1, 30, "There has to be mood here, and not integer."));

	/* Who never waits is stopped, and goes on with the next turn. Who divides by 0 is not. */
	person who = { 0 };
	demandada_program *p = program("var i : longint; begin i := 0; repeat inc(i); if i mod 1000 = 0 then move(1, 1, calm, true) until false end.");
	demandada_script *s = demandada_script_new(p, &who);
	bool busy = true;
	for (int i = 0; i < 20; i++) busy = busy && demandada_turn(s, 10000) == DEMANDADA_BUSY;
	is("somebody who never waits", busy && who.moved > 5 && who.moved < 20);
	demandada_script_free(s);
	demandada_program_free(p);
	p = program("var i : integer; begin i := 0; wait(1);\n  write(5 div i) end.");
	s = demandada_script_new(p, &who);
	is("somebody who waits has raised nothing", demandada_turn(s, 10000) == DEMANDADA_WAITS && demandada_script_raised(s) == RAISED_NOTHING);
	is("... and then something, in this line", demandada_turn(s, 10000) == DEMANDADA_RAISED && demandada_script_raised(s) == RAISED_CONSTRAINT_ERROR && demandada_script_place(s).line == 2);
	is("... and nothing more comes of it", demandada_turn(s, 10000) == DEMANDADA_RAISED);
	demandada_script_free(s);
	demandada_program_free(p);
	p = program("procedure two; begin\n  hold(3); hold(4) end;\nbegin two end.");
	s = demandada_script_new(p, &who);
	is("what the game can't do stops the script", demandada_turn(s, 10000) == DEMANDADA_RAISED && demandada_script_raised(s) == RAISED_STORAGE_ERROR);
	is("... and that is in its own line, and not in one of the unit", !demandada_script_place(s).file && demandada_script_place(s).line == 2);
	demandada_script_free(s);
	demandada_program_free(p);

	/* What the game can know of a program */
	static const char *const moods[] = { "CALM", "Glad" }, *const others[] = { "glad", "calm" };
	p = program("begin move(1, 2, calm, true) end.");
	is("a list that is the game's", demandada_program_lists(p, "mood", moods, 2));
	is("... and one that isn't", !demandada_program_lists(p, "mood", others, 2) && !demandada_program_lists(p, "mood", moods, 1) && !demandada_program_lists(p, "moods", moods, 2));
	demandada_program *other_way = program("{ It is the same. }\nBegin\n  MOVE(1,2,calm,true);\nEND."), *more = program("begin move(1, 3, calm, true) end.");
	demandada_program *text = program("begin write('a') end."), *another = program("begin write('b') end.");
	is("another way to write it", demandada_program_number(p) == demandada_program_number(other_way));
	is("... and another program, if only by a text", demandada_program_number(p) != demandada_program_number(more) && demandada_program_number(text) != demandada_program_number(another));
	is("only what it needs is in its cards", strstr(demandada_program_cards(text), "system.") && !strstr(demandada_program_cards(p), "system.") && !strstr(demandada_program_cards(p), "world.near"));
	demandada_program_free(p);
	demandada_program_free(other_way);
	demandada_program_free(more);
	demandada_program_free(text);
	demandada_program_free(another);

	/* Many of one program, each with a person of its own */
	enum { MANY = 50, TICKS = 400 };
	static person all[MANY];
	demandada_script *scripts[MANY];
	bool waits = true, same = true;
	p = program(walker);
	for (int i = 0; i < MANY; i++) { all[i].asked = i; scripts[i] = demandada_script_new(p, &all[i]); }
	for (int n = 0; n < TICKS; n++) for (int i = 0; i < MANY; i++) { *all[i].heard = 0; waits = waits && demandada_turn(scripts[i], 10000) == DEMANDADA_WAITS; }
	for (int i = 10; i < MANY; i++) same = same && all[i].moved == all[i - 10].moved;
	is("many at a time", waits && same && all[0].moved != all[1].moved);

	/* From where it was it goes on in the same way again, and another one of the same program can go on from there as well. */
	const size_t size = demandada_script_keep(scripts[3], NULL, 0);
	void *kept = malloc(size);
	const person then = all[3];
	is("what it has in mind is not much", kept && demandada_script_keep(scripts[3], kept, size) == size && size < 100000);
	for (int n = 0; n < 150; n++) { *all[3].heard = 0; demandada_turn(scripts[3], 10000); }
	const int64_t moved = all[3].moved;
	all[3] = then, all[4] = then;
	bool back = demandada_script_go_back(scripts[3], kept, size) && demandada_script_go_back(scripts[4], kept, size);
	for (int n = 0; n < 150; n++) for (int i = 3; i < 5; i++) { *all[i].heard = 0; demandada_turn(scripts[i], 10000); }
	is("it goes on from there once more", back && all[3].moved == moved);
	is("... and so does another one", all[4].moved == moved);
	is("... but not from half of it", !demandada_script_go_back(scripts[3], kept, size - 1) && !demandada_script_go_back(scripts[3], kept, 10));
	demandada_program *other = program("begin end.");
	s = demandada_script_new(other, &who);
	is("... and not one of another program", !demandada_script_go_back(s, kept, size));
	demandada_script_free(s);
	demandada_program_free(other);
	free(kept);
	for (int i = 0; i < MANY; i++) demandada_script_free(scripts[i]);
	demandada_program_free(p);

	printf("%d failed\n", failed);
	return failed != 0;
}
