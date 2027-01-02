/*
 * What the translator takes, and what comes of it; and what it doesn't take, and how it says so.
 *
 *     demandada_language_test
 *     demandada_language_test --changed 2000 [SEED]
 *
 * The second one changes the same programs at random, so many times. Whatever comes of that, the translator has to say what is wrong and where, or the
 * program has to run, as somebody can write it just like that: POTSLOP/SCRIPTS.md. The one that is tried is in changed.pas.
 */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "demandada.h"
#include "engine.h"

/* A program, and what it writes. Each line ends with the number 10. */
static const struct { const char *what, *source, *writes; } good[] = {
	{ "the smallest program", "begin end.", "" },
	{ "a program with a name", "program a; begin writeln('a') end.", "a\n" },
	{ "how wide something is written", "begin writeln(7:3, '|', -7:4, '|', 'ab':4, '|', 'c':3, '|', true:6, '|', 12345:2) end.", "  7|  -7|  ab|  c|  TRUE|12345\n" },
	{ "numbers in both ways of writing them", "begin writeln($ff, ' ', $FFFF, ' ', $7fffffff, ' ', -32768, ' ', 65535) end.", "255 65535 2147483647 -32768 65535\n" },
	{ "division leaves out what is behind the point", "var a, b : integer; begin a := -7; b := 2; writeln(a div b, a mod b, ' ', 7 div -2, 7 mod -2, ' ', -7 div 2) end.", "-3-1 -31 -3\n" },
	{ "an Integer goes round", "var i : integer; begin i := 32767; i := i + 1; writeln(i) end.", "-32768\n" },
	{ "a Word goes round", "var w : word; begin w := 0; dec(w); writeln(w); inc(w, 2); writeln(w) end.", "65535\n1\n" },
	{ "a Byte goes round, and a Shortint", "var b : byte; s : shortint; begin b := 250; inc(b, 10); writeln(b); s := 127; inc(s); writeln(s) end.", "4\n-128\n" },
	{ "two Bytes are calculated as Integer", "var a, b : byte; begin a := 3; b := 5; writeln(a - b, ' ', a - b < 0, ' ', b * 200) end.", "-2 TRUE 1000\n" },
	{ "two Integers are calculated as Integer, and with a Longint as Longint", "var i : integer; l : longint; begin i := 300; l := i * i; writeln(l); l := longint(i) * i; writeln(l) end.", "24464\n90000\n" },
	{ "an Integer and a Word together are Longint", "var i : integer; w : word; begin i := -1; w := 65535; writeln(i + w, ' ', i < w) end.", "65534 TRUE\n" },
	{ "a Longint goes round", "var l : longint; begin l := maxlongint; inc(l); writeln(l) end.", "-2147483648\n" },
	{ "bits", "var w : word; i : integer; begin w := $F0F0; i := -1; writeln(w and $FF, ' ', w or $F, ' ', w xor $FFFF, ' ', not w, ' ', not i, ' ', i shr 1, ' ', i shl 4, ' ', w shl 4, ' ', w shr 12) end.",
	  "240 61695 3855 3855 0 32767 -16 3840 15\n" },
	{ "what comes first", "begin writeln(2 + 3 * 4, ' ', (2 + 3) * 4, ' ', 20 - 5 - 3, ' ', -2 * 3, ' ', 1 or 2 and 3, ' ', 1 < 2, ' ', not (1 = 2) and true) end.", "14 20 12 -6 3 TRUE TRUE\n" },
	{ "conditions stop as soon as they are known",
	  "function f(x : boolean; c : char) : boolean; begin write(c); f := x end;\n"
	  "begin if f(false, 'a') and f(true, 'b') then write('1'); if f(true, 'c') or f(false, 'd') then write('2'); if not (f(true, 'e') and not f(true, 'f')) then write('3'); writeln end.", "ac2ef3\n" },
	{ "truths are compared", "var a, b : boolean; begin for a := false to true do for b := false to true do write(a = b, a <> b, a < b, a >= b, a xor b, ' '); writeln end.",
	  "TRUEFALSEFALSETRUEFALSE FALSETRUETRUEFALSETRUE FALSETRUEFALSETRUETRUE TRUEFALSEFALSETRUEFALSE \n" },
	{ "a truth against one that is known", "var a : boolean; begin a := false; if a = false then write('x'); if a <> true then write('y'); if false = a then write('z'); if a = true then write('?'); writeln end.", "xyz\n" },
	{ "FOR in both directions, and none at all", "var i : integer; begin for i := 1 to 3 do write(i); for i := 3 downto 1 do write(i); for i := 2 to 1 do write('?'); writeln end.", "123321\n" },
	{ "FOR up to the last Byte", "var b : byte; n : integer; begin n := 0; for b := 0 to 255 do inc(n); writeln(n) end.", "256\n" },
	{ "FOR asks for its end only once", "var i, n : integer; begin n := 3; for i := 1 to n do n := 10; writeln(i) end.", "3\n" },
	{ "WHILE, REPEAT, BREAK and CONTINUE",
	  "var i : integer; begin i := 0; while i < 5 do begin inc(i); if i = 2 then continue; if i = 4 then break; write(i) end; repeat dec(i); if i = 2 then continue; write(i) until i = 0; writeln end.", "13310\n" },
	{ "CASE with ranges, lists and ELSE", "var i : integer; begin for i := 0 to 9 do case i of 0 : write('a'); 1, 3 : write('b'); 4..6 : write('c') else write('d') end; writeln end.", "abdbcccddd\n" },
	{ "CASE of characters and of names", "type colour = (red, green, blue); var c : char; k : colour; begin c := 'x'; case c of 'a'..'m' : write(1); 'n'..'z' : write(2) end; k := blue; case k of red : write(3); blue : write(4) end; writeln end.", "24\n" },
	{ "what can be counted", "type colour = (red, green, blue); begin writeln(ord(blue), ord('A'), chr(66), succ('C'), pred(10), ord(succ(red)), ord(high(colour)), low(integer)) end.", "265BD912-32768\n" },
	{ "a part of something", "var i : 1..5; b : -3..3; w : 0..40000; begin writeln(sizeof(i), sizeof(b), sizeof(w)); i := 5; b := -3; w := 40000; writeln(i + b + w) end.", "112\n40002\n" },
	{ "an array with two indices, counted from anywhere", "var a : array[-1..1, 'a'..'c'] of integer; i : integer; c : char;\nbegin for i := -1 to 1 do for c := 'a' to 'c' do a[i, c] := i * 10 + ord(c) - 96; writeln(a[-1, 'c'], ' ', a[1]['a'], ' ', sizeof(a)) end.", "-7 11 18\n" },
	{ "arrays and records are copied as a whole", "type r = record a : byte; b : array[1..3] of integer end; var x, y : r; begin x.a := 1; x.b[2] := 7; y := x; x.b[2] := 8; writeln(y.a, y.b[2], x.b[2], sizeof(r)) end.", "1787\n" },
	{ "WITH, and one in another", "type p = record x, y : integer end; q = record a, b : p; x : byte end; var k : q; begin k.x := 9; with k, a do begin x := 1; y := 2; b.x := 3 end; with k.b do y := 4; with k do writeln(a.x, a.y, b.x, b.y, x) end.", "12349\n" },
	{ "WITH keeps the record, even if its index changes", "var a : array[1..2] of record n : integer end; i : integer; begin i := 1; with a[i] do begin i := 2; n := 5 end; writeln(a[1].n, a[2].n) end.", "50\n" },
	{ "constants with a type are variables", "const a : array[0..1, 0..2] of byte = ((1, 2, 3), (4, 5, 6)); s : string[5] = 'abc'; t : record x : integer; c : char end = (x : -5; c : 'z'); n : integer = 7;\nbegin inc(n); writeln(a[1, 0], s, t.x, t.c, n) end.", "4abc-5z8\n" },
	{ "constants are calculated", "const a = 5; b = a * 2 + 1; c = b div 2 - -1; d = 'x' + 'y'; e = a > b; f = -a; g = ord('a'); begin writeln(b, c, d, e, f, g) end.", "116xyFALSE-597\n" },
	{ "strings: length, letters, and comparing them", "var s : string; t : string[3]; begin s := 'hello'; t := s; writeln(t, length(s), length(t), s[1], s > 'hell', 'a' < 'b', s = t, 'x' <> s); s[0] := chr(2); writeln(s) end.", "hel53hTRUETRUEFALSETRUE\nhe\n" },
	{ "strings are joined", "var s : string; c : char; begin s := 'b'; c := 'c'; s := 'a' + s + c + 'd' + s; writeln(s, length(s)) end.", "abcdb5\n" },
	{ "a quote, and a character by its number", "begin writeln('it''s ', #72#105, '!') end.", "it's Hi!\n" },
	{ "parameters: by value, and with VAR", "procedure p(a : integer; var b : integer; c : integer); begin a := a + 1; b := b + a * c end; var x, y : integer; begin x := 1; y := 10; p(x, y, 5); writeln(x, ' ', y) end.", "1 20\n" },
	{ "a string and an array as parameters are copies", "type t = array[1..5] of byte; var a : t; s : string; procedure p(a : t; s : string); begin a[1] := 9; s[1] := 'X'; write(a[1], s, ' ') end; begin a[1] := 1; s := 'abc'; p(a, s); writeln(a[1], s) end.", "9Xbc 1abc\n" },
	{ "a parameter without a type", "procedure p(var x; n : word); begin fillchar(x, n, 7) end; var a : array[1..4] of byte; begin p(a[2], 2); writeln(a[1], a[2], a[3], a[4]) end.", "0770\n" },
	{ "a function that calls itself", "function f(n : longint) : longint; begin if n < 2 then f := 1 else f := n * f(n - 1) end; begin writeln(f(10)) end.", "3628800\n" },
	{ "two that call each other", "function odd1(n : integer) : boolean; forward; function even1(n : integer) : boolean; begin if n = 0 then even1 := true else even1 := odd1(n - 1) end;\nfunction odd1(n : integer) : boolean; begin if n = 0 then odd1 := false else odd1 := even1(n - 1) end; begin writeln(even1(10), odd1(7)) end.", "TRUETRUE\n" },
	{ "a function that gives a string", "function twice(s : string; c : char) : string; begin twice := s + c + s end; function short : string[3]; begin short := 'abcdef' end; var s : string;\n"
	  "begin s := twice(twice('a', '-'), '+'); writeln(s, ' ', length(twice('xy', 'z')), short, pos('a+a', s), copy(s, 3, 3), copy(s, 7, 9), copy(s, 9, 1), '.') end.", "a-a+a-a 5abc3a+aa.\n" },
	{ "what the program is given", "var i : integer; begin writeln(paramcount); for i := 0 to paramcount do writeln(i, paramstr(i), '.') end.", "0\n0.\n" },
	{ "EXIT", "function f(n : integer) : integer; begin f := 1; if n > 3 then exit; f := 2 end; begin writeln(f(5), f(1)); exit; writeln('?') end.", "12\n" },
	{ "pointers", "type p = ^n; n = record v : integer; next : p end; var a, b : p; i, s : integer;\nbegin a := nil; for i := 1 to 4 do begin new(b); b^.v := i; b^.next := a; a := b end; s := 0; while b <> nil do begin s := s * 10 + b^.v; b := b^.next end; writeln(s); dispose(a) end.", "4321\n" },
	{ "what has been given back can be had again", "var a, b, c : pointer; begin getmem(a, 100); getmem(b, 100); freemem(a, 100); getmem(c, 50); writeln(seg(c^) < seg(b^), ofs(c^), a = nil) end.", "TRUE0TRUE\n" },
	{ "subprograms in variables", "type t = procedure(n : integer); var p : t; {$F+} procedure a(n : integer); begin write('a', n) end; procedure b(n : integer); begin write('b', n) end; {$F-} begin p := a; p(1); p := b; p(2); writeln end.", "a1b2\n" },
	{ "the store, by its addresses", "var w : word; begin memw[dseg : ofs(w)] := 513; writeln(w, ' ', mem[seg(w) : ofs(w) + 1], ' ', lo(w), hi(w), ' ', swap(w)) end.", "513 2 12 258\n" },
	{ "what is at the same place", "var w : word; b : array[0..1] of byte absolute w; begin w := 258; writeln(b[0], b[1]) end.", "21\n" },
	{ "moving what is in its own way", "const a : array[1..6] of char = 'abcdef'; var i : integer; begin move(a[1], a[3], 4); for i := 1 to 6 do write(a[i]); move(a[3], a[1], 4); for i := 1 to 6 do write(a[i]); writeln end.", "ababcdabcdcd\n" },
	{ "is it in there?", "var c : char; begin for c := 'a' to 'h' do if c in ['b', 'd'..'f'] then write(c); writeln(5 in [1..3], 2 in [1..3]) end.", "bdefFALSETRUE\n" },
	{ "one type made of another", "type colour = (red, green); var b : byte; begin b := 200; writeln(shortint(b), char(65), byte(300), ord(colour(1)), integer(true), boolean(2)) end.", "-56A4411TRUE\n" },
	{ "odd, abs, and numbers without a point", "var i : integer; begin i := -5; writeln(odd(i), abs(i), trunc(i), round(3)) end.", "TRUE5-53\n" },
	{ "a comment of each kind", "begin { one } (* two *) writeln(1 { in between } + 1) end. and nobody reads this", "2\n" },

	{ "the assembler: names are where they are", "var g : integer; procedure p(a : integer; var b : integer); var l : integer; begin asm mov ax, [a]; mov l, ax; add l, 2; les di, [b]; mov bx, l; mov es:[di], bx; mov g, 5 end; inc(g, l) end; var x : integer; begin p(7, x); writeln(x, ' ', g) end.", "9 14\n" },
	{ "the assembler: constants, fields and sums", "const n = 3; type r = record a, b : byte end; var k : r; w : word; begin k.b := 9; asm mov al, k.b; mov ah, n * 2 + 1; mov [w], ax; mov bx, offset k; mov cl, [bx + 1]; mov k.a, cl end; writeln(hi(w), lo(w), k.a) end.", "799\n" },
	{ "the assembler: jumps and loops", "var n : integer; begin asm mov cx, 5; xor ax, ax; @next: add ax, cx; loop @next; cmp ax, 15; je @good; mov ax, 0; @good: mov n, ax end; writeln(n) end.", "15\n" },
	{ "a function of the assembler", "function f(a, b : integer) : integer; assembler; asm mov ax, a; imul b end; function g(a : byte) : boolean; assembler; asm mov al, a; and al, 1 end; function h : longint; assembler; asm mov ax, 1; mov dx, 2 end; begin writeln(f(-6, 7), g(3), g(4), ' ', h) end.", "-42TRUEFALSE 131073\n" },
	{ "a function of the assembler gives a pointer, and one gets a string", "function first(s : string) : char; assembler; asm les di, [s]; mov al, es:[di + 1] end; begin writeln(first('xyz')) end.", "x\n" },
	{ "what answers to an interrupt", "uses dos; var n : integer; procedure it; interrupt; begin inc(n) end; begin setintvec($60, @it); asm int 60h; int 60h end; writeln(n) end.", "2\n" },
	{ "INLINE", "var f : word; begin inline($F9); asm pushf; pop f end; writeln(f and 1); inline($F8); asm pushf; pop f end; writeln(f and 1) end.", "1\n0\n" },

	{ "a unit with a name that SYSTEM has, too", "uses own; begin move(3); writeln(moved) end.", "3\n" },
	{ "CONST takes a text and what is put together", "function f(const s : string) : integer; begin f := length(s) end; var t : string[5]; begin t := 'abc'; writeln(f('a'), f(t), f(t + 'de'), f('')) end.", "1350\n" },
	{ "a unit of one's own", "uses pair; begin writeln(twice(21), ' ', pair.one, ' ', begun) end.", "42 1 7\n" },
	{ "HALT ends the program at once", "begin write('a'); halt; write('b') end.", "a" },
	{ "range checks that are off", "{$R-} var a : array[1..3] of byte; i : integer; begin i := 3; a[i] := 1; writeln(a[i]) end.", "1\n" },
};

static const char pair[] = "unit pair; interface const one = 1; var begun : integer; function twice(n : integer) : integer; implementation uses dos; const factor : integer = 2;\n"
                           "function twice(n : integer) : integer; begin twice := n * factor end; begin begun := 7 end.";

static const char own[] = "unit own; interface var moved : integer; procedure move(n : integer); implementation procedure move(n : integer); begin moved := n end; end.";

/* A program that isn't right, where that is, and what is said */
static const struct { const char *source; int line, column; const char *words; } bad[] = {
	{ "begin x := 1 end.", 1, 7, "There is no x." },
	{ "begin writeln(1 end.", 1, 17, "There has to be \")\" after what is written, and not \"end\"." },
	{ "var i : integer; begin i := 'a' end.", 1, 29, "There has to be integer here, and not char." },
	{ "var i : integer; begin i := 40000 end.", 1, 29, "40000 is too much here. It can be from -32768 to 32767." },
	{ "var a : array[1..3] of byte; begin a[4] := 1 end.", 1, 38, "4 is not in this array. It goes from 1 to 3." },
	{ "begin if 1 then end.", 1, 10, "There has to be a condition here, and not integer." },
	{ "procedure p; begin end; begin writeln(p) end.", 1, 39, "This is a procedure, and it gives no value." },
	{ "var a : array[1..a] of byte; begin end.", 1, 18, "There is no a." },
	{ "var a : byte absolute a; begin end.", 1, 23, "There is no variable a that this can be at the same place as." },
	{ "procedure p; begin end; var i : integer; begin i := integer(p) end.", 1, 61, "This is a procedure, and it gives no value." },
	{ "var i : integer; begin i := integer('ab') end.", 1, 37, "There has to be a single value here, and not a text." },
	{ "begin writeln(1 / 2) end.", 1, 17, "\"/\" gives a number with a point, and there are none in Demandada. DIV leaves out what would be behind it." },
	{ "begin writeln(1 div 0) end.", 1, 17, "Nothing can be divided by 0." },
	{ "var a, a : byte; begin end.", 1, 8, "a is declared already, in line 1." },
	{ "begin\n  writeln('a)\nend.", 2, 11, "This text has no ' at its end. It has to be in the same line." },
	{ "begin { never\nends", 1, 7, "This comment has no end." },
	{ "begin writeln(1)", 1, 17, "There has to be a \";\" or \"end\" here, and not the end of the program." },
	{ "type t = set of byte; begin end.", 1, 10, "SET OF is not in Demandada yet." },
	{ "label a; begin end.", 1, 1, "LABEL and GOTO are not in Demandada." },
	{ "uses maze; begin end.", 1, 6, "There is no unit maze." },
	{ "procedure p; begin end; begin p(1) end.", 1, 32, "There has to be a \";\" or \"end\" here, and not \"(\"." },
	{ "procedure p(a : byte); begin end; begin p end.", 1, 43, "This subprogram is given something, in brackets. The first is a." },
	{ "procedure p(var a : byte); begin end; begin p(1) end.", 1, 47, "A parameter with VAR needs a variable, and not this number." },
	{ "procedure p; forward; begin end.", 1, 11, "p has been declared, and there is nothing that it does." },
	{ "begin break end.", 1, 7, "There is no loop around this." },
	{ "begin asm mov ax, bl end end.", 1, 11, "These two are not of the same size: one has 2 bytes, and the other 1." },
	{ "begin asm jump ax end end.", 1, 11, "jump is not an instruction that is known here." },
	{ "begin asm jmp @x end end.", 1, 11, "There is no @x in this ASM." },
	{ "begin asm mov ax, [cx] end end.", 1, 20, "Between brackets can be BX or BP, SI or DI, and numbers, and not cx." },
	{ "begin asm mov ax end end.", 1, 11, "MOV has 2 operands, and not 1." },
	{ "procedure p; external 'GAME'; begin end.", 1, 23, "There is no p in a library game here." },
	{ "procedure p; external; begin end.", 1, 22, "There has to be a text with the name of the library, and not \";\"." },
	{ "begin inline($0F / $05) end.", 1, 7, "The instruction with the number $0F is not known here. ASM can say what it is." },
};

static const char *find(void *context, const char *name) { (void)context; return !strcmp(name, "pair") ? pair : !strcmp(name, "own") ? own : demandada_unit(name); }
static const demandada_library library = { .find = find };

typedef struct { char text[4000]; size_t size; } page;

static void write_letter(void *to, char letter)
{
	page *p = to;
	if (letter != '\r' && p->size + 1 < sizeof p->text) p->text[p->size++] = letter;
}

static void put(void *context, const char *text) { (void)context; (void)text; }

typedef enum { RUN_DONE, RUN_STOPPED, RUN_REFUSED, RUN_BROKEN } outcome;

/* Everything that the program writes, or why it doesn't run. BROKEN: the translator has made a mistake. */
static outcome run(const char *source, page *p, uint64_t until)
{
	static const engine_game nobody = { .put = put };
	static const engine_limits limits = { LONG_MAX, 1000, 1000 };
	demandada_complaint wrong;
	engine_complaint refused;
	memset(p, 0, sizeof *p);
	demandada_translation *translation = demandada_translate("TEST", source, &library, &wrong);
	if (!translation) {
		snprintf(p->text, sizeof p->text, "%s:%d:%d: %s", wrong.file, wrong.at.line, wrong.at.column, wrong.words);
		return wrong.at.line > 0 && wrong.at.column > 0 && *wrong.words ? RUN_REFUSED : RUN_BROKEN;
	}
	engine_program *program = engine_read(translation->cards, &refused);
	if (!program) { snprintf(p->text, sizeof p->text, "the cards, line %d: %s", refused.line, refused.words); demandada_translation_free(translation); return RUN_BROKEN; }
	engine e;
	if (!engine_start(&e, program, &nobody, &limits) || !(e.pc = pc_new(4700000))) exit(2);
	demandada_prepare(translation, e.pc);
	e.pc->writes = write_letter;
	e.pc->writes_to = p;
	engine_run(&e, until);
	const bool done = e.state == ENGINE_DONE;
	if (!done) snprintf(p->text, sizeof p->text, "it has not come to its end: %s", engine_exception_name(e.raised));
	pc_free(e.pc);
	engine_stop(&e);
	engine_free(program);
	demandada_translation_free(translation);
	return done ? RUN_DONE : RUN_STOPPED;
}

/* ---- programs that somebody has got wrong ---- */

static uint64_t seed = 1;
static size_t chance(size_t below) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return (size_t)(seed >> 11) % below; }

static void insert(char *text, size_t at, const char *what, size_t n)
{
	memmove(text + at + n, text + at, strlen(text + at) + 1);
	memcpy(text + at, what, n);
}

/* Something is missing, is another letter, or is there that doesn't belong there: a part of the language, or a piece of another program */
static void change(char *text)
{
	static const char *const parts[] = {
		"begin ", " end", ";", "(", ")", "while ", " do ", "if ", " then ", " else ", "repeat ", " until ", "case ", " of ", "for ", " to ", "with x do ", "goto 1", "halt", "exit",
		"1", "0", "-1", "$FFFF", "'", "'a'", "'ab'", "''", "#", "{", "}", "(*", "*)", "{$R+}", "{$", "nil", "x", "p", "x^", "x.y", "x[x]", "@x", "^", "@", "[", "]", ".", "..", ":=", "=", "<",
		"var ", "type t = ", "const c = ", "procedure p;", "function f : word;", "forward;", "external 'GAME';", "assembler;", "uses pair;", "label 1;", " : integer", " : string", " : byte",
		"array[0..9] of ", "record ", "(a, b, c)", "1..9", "set of ", "string[300]", "writeln(p)", "writeln(", "integer(", "ord(", "length(", "sizeof(", "low(", "new(", "fillchar(x, 65535, 1)",
		" div 0", " mod 0", " in [1, 2]", "mem[0:0]", "asm ", "mov ax, 1", "int 21h", "jmp @a", "@a:", "inline($90)", "db 1", "\xff", "\n"
	};
	const size_t size = strlen(text), at = chance(size + 1), way = chance(4);
	if (way == 0 && size) {
		const size_t n = chance(12) + 1, left = size - at;
		memmove(text + at, text + at + (n < left ? n : left), left - (n < left ? n : left) + 1);
	} else if (way == 1 && at < size) text[at] = (char)(chance(95) + ' ');
	else if (way == 2) {
		const char *other = good[chance(sizeof good / sizeof *good)].source;
		const size_t from = chance(strlen(other)), n = chance(60);
		insert(text, at, other + from, n < strlen(other + from) ? n : strlen(other + from));
	} else {
		const char *part = parts[chance(sizeof parts / sizeof *parts)];
		insert(text, at, part, strlen(part));
	}
}

static int change_them(int rounds)
{
	static char text[8000];
	static page p;
	int ran = 0, wrong = 0;
	for (int i = 0; i < rounds; i++) {
		snprintf(text, sizeof text - 1000, "%s", good[chance(sizeof good / sizeof *good)].source);
		for (size_t n = chance(2) + 1; n; n--) change(text);
		FILE *f = fopen("changed.pas", "w");
		if (f) { fputs(text, f); fclose(f); }
		const outcome came = run(text, &p, 10000000);
		ran += came < RUN_REFUSED;
		if (came != RUN_BROKEN) continue;
		printf("%s\n  %s\n", text, p.text);
		wrong++;
	}
	printf("%d programs were changed, and %d of them ran: %d are not as they should be\n", rounds, ran, wrong);
	return wrong > 0;
}

int main(int argc, char **argv)
{
	enum { GOOD = sizeof good / sizeof *good, BAD = sizeof bad / sizeof *bad };
	static page p;
	int wrong = 0;
	if (argc > 2 && !strcmp(argv[1], "--changed")) {
		seed = (argc > 3 ? strtoull(argv[3], NULL, 10) : 1) * 2654435761u + 1;
		return change_them(atoi(argv[2]));
	}
	for (int i = 0; i < GOOD; i++) {
		const bool ran = run(good[i].source, &p, UINT64_C(2000000000)) == RUN_DONE;
		if (ran && good[i].writes && !strcmp(p.text, good[i].writes)) continue;
		printf("%s:\n  %s\n  should write: %s\n  and there is: %s\n", good[i].what, good[i].source, good[i].writes ? good[i].writes : "?", p.text);
		wrong++;
	}
	for (int i = 0; i < BAD; i++) {
		demandada_complaint said = { .at = { 0 } };
		demandada_translation *translation = demandada_translate("TEST", bad[i].source, &library, &said);
		if (!translation && bad[i].words && said.at.line == bad[i].line && said.at.column == bad[i].column && !strcmp(said.words, bad[i].words)) continue;
		printf("%s\n  should be refused at %d:%d: %s\n  and there is %d:%d: %s\n", bad[i].source, bad[i].line, bad[i].column, bad[i].words ? bad[i].words : "?",
		       said.at.line, said.at.column, translation ? "it has been taken" : said.words);
		demandada_translation_free(translation);
		wrong++;
	}
	printf("%d programs, and %d that are refused: %d are not as they should be\n", GOOD, BAD, wrong);
	return wrong > 0;
}
