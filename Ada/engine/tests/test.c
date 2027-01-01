/*
 * What Ada's machine has to do with cards that are written down here, and what it has to say about wrong ones. Whether it does the
 * same as the one in Idris is another test: make -C Idris engine.
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"

#define SMALLEST "-9223372036854775808"
#define LARGEST  "9223372036854775807"

static int failures;

/* ---- a game that only says what it has been asked ---- */

static char said[2000];

static void say(const char *what) { strncat(said, what, sizeof said - strlen(said) - 1); }

static engine_exception tap(void *context, int side) { (void)context; say(side ? "[right]" : "[left]"); return RAISED_NOTHING; }

static engine_exception wait_for(void *context, int64_t ticks)
{
	char text[40];
	(void)context;
	snprintf(text, sizeof text, "[%" PRId64 "]", ticks);
	say(text);
	return ticks == 13 ? RAISED_BURNT : RAISED_NOTHING;
}

static int64_t across(void *context) { (void)context; return 3; }
static int64_t height(void *context) { (void)context; return 5; }
static int64_t coins(void *context) { (void)context; return 38; }
static void put(void *context, const char *text) { (void)context; say(text); }

/* Questions and things to do of a game's own: to the question 2 the answer is 20, and there are ten of each. */
static engine_exception answer(void *context, int64_t which, int64_t *is)
{
	(void)context;
	*is = which * 10;
	return which < 0 || which > 9 ? RAISED_PROGRAM_ERROR : RAISED_NOTHING;
}

static engine_exception tell(void *context, int64_t which, int64_t what)
{
	char text[60];
	(void)context;
	snprintf(text, sizeof text, "[%" PRId64 ": %" PRId64 "]", which, what);
	say(text);
	return which < 0 || which > 9 ? RAISED_PROGRAM_ERROR : RAISED_NOTHING;
}

/* ---- what comes of a program ---- */

/* What it has said, what is on the stack at the end, and how it has ended if it isn't done. If that was in a subprogram, its closure is
 * before the stack. Or what is wrong with it. A ; is for a new line. */
static void play(const char *cards, char *comes, size_t size)
{
	static const engine_game game = { tap, wait_for, across, height, coins, put, NULL, answer, tell };
	static const engine_limits limits = { .steam = 100, .heap = 10, .calls = 5 };
	engine_complaint wrong;
	engine e;
	char text[2000], value[200];
	snprintf(text, sizeof text, "%s", cards);
	for (char *c = text; *c; c++) if (*c == ';') *c = '\n';
	*said = 0;
	engine_program *program = engine_read(text, &wrong);
	if (!program) {
		snprintf(comes, size, "%d: %s", wrong.line, wrong.words);
		return;
	}
	if (!engine_start(&e, program, &game, &limits)) exit(2);
	while (engine_step(&e) == ENGINE_RUNS) { }
	size_t n = (size_t)snprintf(comes, size, "%s", said);
	if (e.now.which && n < size) {
		engine_write_closure(&e, value, sizeof value);
		n += (size_t)snprintf(comes + n, size - n, "%s%s:", n ? " " : "", value);
	}
	for (int up = 0; up < e.now.height && n < size; up++) {
		engine_write_value(&e, up, value, sizeof value);
		n += (size_t)snprintf(comes + n, size - n, "%s%s", n ? " " : "", value);
	}
	if (e.state != ENGINE_DONE && n < size)
		snprintf(comes + n, size - n, "%s%s", n ? " " : "", e.state == ENGINE_RAISED ? engine_exception_name(e.raised) : "out of steam");
	engine_stop(&e);
	engine_free(program);
}

static const struct { const char *cards, *comes; } programs[] = {
	{ "", "" },
	{ "-- nothing but this", "" },

	/* calculating: what is behind the point goes, REM has the sign of the first, and MOD that of the second */
	{ "LOAD_LITERAL 7; LOAD_LITERAL 2; ADD_INTEGER", "9" },
	{ "LOAD_LITERAL 7; LOAD_LITERAL 2; SUBTRACT_INTEGER", "5" },
	{ "LOAD_LITERAL 7; LOAD_LITERAL -2; MULTIPLY_INTEGER", "-14" },
	{ "LOAD_LITERAL 7; LOAD_LITERAL 2; DIVIDE_INTEGER", "3" },
	{ "LOAD_LITERAL -7; LOAD_LITERAL 2; DIVIDE_INTEGER", "-3" },
	{ "LOAD_LITERAL 7; LOAD_LITERAL -2; DIVIDE_INTEGER", "-3" },
	{ "LOAD_LITERAL -7; LOAD_LITERAL -2; DIVIDE_INTEGER", "3" },
	{ "LOAD_LITERAL -7; LOAD_LITERAL 5; REM_INTEGER", "-2" },
	{ "LOAD_LITERAL 7; LOAD_LITERAL -5; REM_INTEGER", "2" },
	{ "LOAD_LITERAL -7; LOAD_LITERAL 5; MOD_INTEGER", "3" },
	{ "LOAD_LITERAL 7; LOAD_LITERAL -5; MOD_INTEGER", "-3" },
	{ "LOAD_LITERAL -10; LOAD_LITERAL 5; MOD_INTEGER", "0" },
	{ "LOAD_LITERAL 7; NEGATE_INTEGER", "-7" },
	{ "LOAD_LITERAL -7; ABS_INTEGER", "7" },
	{ "LOAD_LITERAL 7; INCREMENT", "8" },
	{ "LOAD_LITERAL 7; DECREMENT", "6" },

	/* at the edges. What a card has raised leaves the stack as it was. */
	{ "LOAD_LITERAL " LARGEST "; LOAD_LITERAL 1; ADD_INTEGER", LARGEST " 1 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL " SMALLEST "; LOAD_LITERAL -1; ADD_INTEGER", SMALLEST " -1 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL -1; LOAD_LITERAL " SMALLEST "; SUBTRACT_INTEGER", LARGEST },
	{ "LOAD_LITERAL 0; LOAD_LITERAL " SMALLEST "; SUBTRACT_INTEGER", "0 " SMALLEST " CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL " SMALLEST "; LOAD_LITERAL 1; SUBTRACT_INTEGER", SMALLEST " 1 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL 4611686018427387904; LOAD_LITERAL 2; MULTIPLY_INTEGER", "4611686018427387904 2 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL 4611686018427387904; LOAD_LITERAL -2; MULTIPLY_INTEGER", SMALLEST },
	{ "LOAD_LITERAL -2; LOAD_LITERAL 4611686018427387904; MULTIPLY_INTEGER", SMALLEST },
	{ "LOAD_LITERAL -1; LOAD_LITERAL " SMALLEST "; MULTIPLY_INTEGER", "-1 " SMALLEST " CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL " SMALLEST "; LOAD_LITERAL 0; MULTIPLY_INTEGER", "0" },
	{ "LOAD_LITERAL 1; LOAD_LITERAL 0; DIVIDE_INTEGER", "1 0 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL 1; LOAD_LITERAL 0; REM_INTEGER", "1 0 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL 1; LOAD_LITERAL 0; MOD_INTEGER", "1 0 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL " SMALLEST "; LOAD_LITERAL -1; DIVIDE_INTEGER", SMALLEST " -1 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL " SMALLEST "; LOAD_LITERAL -1; REM_INTEGER", "0" },
	{ "LOAD_LITERAL " SMALLEST "; LOAD_LITERAL -1; MOD_INTEGER", "0" },
	{ "LOAD_LITERAL " SMALLEST "; NEGATE_INTEGER", SMALLEST " CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL " SMALLEST "; ABS_INTEGER", SMALLEST " CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL " LARGEST "; INCREMENT", LARGEST " CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL " SMALLEST "; DECREMENT", SMALLEST " CONSTRAINT_ERROR" },

	/* comparing */
	{ "LOAD_LITERAL 1; LOAD_LITERAL 2; LESS_THAN_INTEGER; LOAD_LITERAL 2; LOAD_LITERAL 2; LESS_THAN_INTEGER", "TRUE FALSE" },
	{ "LOAD_LITERAL 2; LOAD_LITERAL 1; GREATER_THAN_INTEGER; LOAD_LITERAL 2; LOAD_LITERAL 2; GREATER_THAN_INTEGER", "TRUE FALSE" },
	{ "LOAD_LITERAL 2; LOAD_LITERAL 2; LESS_THAN_OR_EQUALS_INTEGER; LOAD_LITERAL 3; LOAD_LITERAL 2; LESS_THAN_OR_EQUALS_INTEGER", "TRUE FALSE" },
	{ "LOAD_LITERAL 2; LOAD_LITERAL 2; GREATER_THAN_OR_EQUALS_INTEGER; LOAD_LITERAL 1; LOAD_LITERAL 2; GREATER_THAN_OR_EQUALS_INTEGER", "TRUE FALSE" },
	{ "LOAD_LITERAL 2; LOAD_LITERAL 2; EQUALS_INTEGER; LOAD_LITERAL 2; LOAD_LITERAL 2; NOT_EQUALS_INTEGER", "TRUE FALSE" },
	{ "LOAD_LITERAL TRUE; LOAD_LITERAL FALSE; AND; LOAD_LITERAL TRUE; LOAD_LITERAL FALSE; OR", "FALSE TRUE" },
	{ "LOAD_LITERAL TRUE; LOAD_LITERAL TRUE; XOR; LOAD_LITERAL TRUE; LOAD_LITERAL FALSE; XOR; LOAD_LITERAL FALSE; NOT", "FALSE TRUE TRUE" },

	/* ranges, and a range with nothing in it */
	{ "LOAD_LITERAL 5; CHECK_RANGE 5 9; CHECK_RANGE 1 5", "5" },
	{ "LOAD_LITERAL 4; CHECK_RANGE 5 9", "4 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL 10; CHECK_RANGE 5 9", "10 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL 7; CHECK_RANGE 9 5", "7 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL 5; IN_INTEGER 5 9; LOAD_LITERAL 10; IN_INTEGER 5 9", "TRUE FALSE" },

	/* the stack: 0 is the lowest thing on it */
	{ "LOAD_LITERAL TRUE; LOAD_LITERAL 3; SWAP", "3 TRUE" },
	{ "LOAD_LITERAL 7; LOAD_LITERAL FALSE; LOAD_VALUE 0; LOAD_VALUE 1", "7 FALSE 7 FALSE" },
	{ "LOAD_LITERAL 7; LOAD_LITERAL 8; LOAD_LITERAL 9; STORE_VALUE 0", "9 8" },
	{ "LOAD_LITERAL 7; LOAD_LITERAL 8; POP_STACK", "7" },

	/* going somewhere else. The loops are those of the paper, 5.3: up from 1 to 3, down from 3 to 1, and from 3 to 1, which is never. */
	{ "BRANCH on; back: PUT_TEXT \"no\"; on: NEW_LINE", "2: Nobody gets to this PUT_TEXT, as BRANCH doesn't go on to it, and no other card goes here." },
	{ "HEIGHT; IN_INTEGER 0 9; BRANCH_IF_TRUE low; PUT_TEXT \"high\"; BRANCH on; low: PUT_TEXT \"low\"; on:", "low" },
	{ "HEIGHT; IN_INTEGER 0 9; BRANCH_IF_FALSE high; PUT_TEXT \"low\"; BRANCH on; high: PUT_TEXT \"high\"; on:", "low" },
	{ "LOAD_LITERAL 1; LOAD_LITERAL 3; SWAP; again: BRANCH_GREATER_THAN on; LOAD_VALUE 1; PUT_INTEGER; INCREMENT; BRANCH again; on:", " 1 2 3 3 4" },
	{ "LOAD_LITERAL 1; LOAD_LITERAL 3; again: BRANCH_LESS_THAN on; LOAD_VALUE 1; PUT_INTEGER; DECREMENT; BRANCH again; on:", " 3 2 1 1 0" },
	{ "LOAD_LITERAL 3; LOAD_LITERAL 1; SWAP; again: BRANCH_GREATER_THAN on; LOAD_VALUE 1; PUT_INTEGER; INCREMENT; BRANCH again; on:", "1 3" },
	{ "again: PUT_TEXT \".\"; BRANCH again", ".................................................. out of steam" },
	{ "RAISE PROGRAM_ERROR", "PROGRAM_ERROR" },
	{ "LOAD_LITERAL 1; RAISE storage_error", "1 STORAGE_ERROR" },

	/* the game, and what is printed */
	{ "LOAD_LITERAL 0; TAP; LOAD_LITERAL 1; TAP; LOAD_LITERAL 0; WAIT; LOAD_LITERAL 30; WAIT; ACROSS; HEIGHT; COINS", "[left][right][0][30] 3 5 38" },

	/* questions and things to do that a game has of its own */
	{ "ASK 2; TELL 1; ASK 0", "[1: 20] 0" },
	{ "LOAD_LITERAL 7; TELL 3", "[3: 7]" },
	{ "ASK 10", "PROGRAM_ERROR" },
	{ "LOAD_LITERAL 7; TELL -1", "[-1: 7] 7 PROGRAM_ERROR" },
	{ "ASK", "1: ASK needs a number." },
	{ "TELL 1", "1: TELL takes a number from the stack, and finds nothing." },
	{ "LOAD_LITERAL TRUE; TELL 1", "2: TELL takes a number from the stack, and finds a truth." },
	{ "LOAD_LITERAL 2; TAP", "2 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL -1; WAIT", "-1 CONSTRAINT_ERROR" },
	{ "LOAD_LITERAL 13; WAIT", "[13] 13 BURNT" },
	{ "LOAD_LITERAL 7; PUT_INTEGER; LOAD_LITERAL -7; PUT_INTEGER; LOAD_LITERAL " SMALLEST "; PUT_INTEGER; NEW_LINE", " 7-7" SMALLEST "\n" },

	/* subprograms: what they take is there from the bottom up, and what is under what they leave is gone */
	{ "LOAD_LITERAL 2; LOAD_LITERAL 5; MAKE_CLOSURE less; CALL_CLOSURE; less: SUBPROGRAM N N -> N; LOAD_VALUE 0; LOAD_VALUE 1; SUBTRACT_INTEGER; RETURN", "-3" },
	{ "LOAD_LITERAL 9; LOAD_LITERAL 7; LOAD_LITERAL FALSE; MAKE_CLOSURE turn; CALL_CLOSURE; turn: SUBPROGRAM N T -> T N; COINS; LOAD_VALUE 1; LOAD_VALUE 0; RETURN",
	  "9 FALSE 7" },
	{ "MAKE_CLOSURE say; CALL_CLOSURE; say: SUBPROGRAM ->; PUT_TEXT \"Up\"; RETURN", "Up" },
	{ "MAKE_CLOSURE 2; CALL_CLOSURE; SUBPROGRAM ->; PUT_TEXT \"one\"; RETURN; SUBPROGRAM ->; PUT_TEXT \"two\"; RETURN", "two" },
	{ "LOAD_LITERAL -3; MAKE_CLOSURE sign; CALL_CLOSURE; sign: SUBPROGRAM N -> N; LOAD_LITERAL 0; LESS_THAN_INTEGER; BRANCH_IF_TRUE below; LOAD_LITERAL 1; RETURN; "
	  "below: LOAD_LITERAL -1; RETURN", "-1" },

	/* what is captured is copied, and the first thing is 0. But a reference is still to the same. */
	{ "LOAD_LITERAL 1; LOAD_VALUE 0; MAKE_CLOSURE get; LOAD_LITERAL 2; STORE_VALUE 0; LOAD_VALUE 1; CALL_CLOSURE; get: SUBPROGRAM [N] -> N; LOAD_CAPTURED 0; RETURN",
	  "2 get[1] 1" },
	{ "LOAD_LITERAL 1; ALLOCATE_REFERENCE; LOAD_VALUE 0; MAKE_CLOSURE get; LOAD_LITERAL 2; LOAD_VALUE 0; STORE_INDIRECT_VALUE; LOAD_VALUE 1; CALL_CLOSURE; "
	  "get: SUBPROGRAM [^N] -> N; LOAD_CAPTURED 0; LOAD_INDIRECT_VALUE; RETURN", "^2 get[^2] 2" },
	{ "LOAD_LITERAL 7; LOAD_LITERAL TRUE; MAKE_CLOSURE both; CALL_CLOSURE; both: SUBPROGRAM [N T] -> N T; LOAD_CAPTURED 0; LOAD_CAPTURED 1; RETURN", "7 TRUE" },

	/* two counters, each with a number of its own that stays when the one that has made them is over */
	{ "MAKE_CLOSURE new; CALL_CLOSURE; MAKE_CLOSURE new; CALL_CLOSURE; LOAD_VALUE 0; CALL_CLOSURE; LOAD_VALUE 0; CALL_CLOSURE; LOAD_VALUE 1; CALL_CLOSURE; "
	  "new: SUBPROGRAM -> (-> N); LOAD_LITERAL 0; ALLOCATE_REFERENCE; MAKE_CLOSURE next; RETURN; "
	  "next: SUBPROGRAM [^N] -> N; LOAD_CAPTURED 0; LOAD_INDIRECT_VALUE; INCREMENT; LOAD_CAPTURED 0; STORE_INDIRECT_VALUE; LOAD_CAPTURED 0; LOAD_INDIRECT_VALUE; RETURN",
	  "next[^2] next[^1] 1 2 1" },

	/* a variable for closures takes any with the same type */
	{ "MAKE_CLOSURE one; LOAD_LITERAL 2; MAKE_CLOSURE same; STORE_VALUE 0; LOAD_VALUE 0; CALL_CLOSURE; one: SUBPROGRAM -> N; LOAD_LITERAL 1; RETURN; "
	  "same: SUBPROGRAM [N] -> N; LOAD_CAPTURED 0; RETURN", "same[2] 2" },

	/* calling itself, and each other */
	{ "LOAD_LITERAL 4; MAKE_CLOSURE factorial; CALL_CLOSURE; factorial: SUBPROGRAM N -> N; LOAD_VALUE 0; LOAD_LITERAL 1; GREATER_THAN_INTEGER; BRANCH_IF_FALSE one; "
	  "LOAD_VALUE 0; LOAD_VALUE 0; DECREMENT; LOAD_SELF; CALL_CLOSURE; MULTIPLY_INTEGER; RETURN; one: LOAD_LITERAL 1; RETURN", "24" },
	{ "LOAD_LITERAL 3; MAKE_CLOSURE even; CALL_CLOSURE; "
	  "even: SUBPROGRAM N -> T; LOAD_VALUE 0; IN_INTEGER 0 0; BRANCH_IF_TRUE yes; LOAD_VALUE 0; DECREMENT; MAKE_CLOSURE odd; CALL_CLOSURE; RETURN; yes: LOAD_LITERAL TRUE; RETURN; "
	  "odd: SUBPROGRAM N -> T; LOAD_VALUE 0; IN_INTEGER 0 0; BRANCH_IF_TRUE no; LOAD_VALUE 0; DECREMENT; MAKE_CLOSURE even; CALL_CLOSURE; RETURN; no: LOAD_LITERAL FALSE; RETURN",
	  "FALSE" },

	/* a closure that is at the other end of a reference which it has captured itself. That could be told for ever. */
	{ "MAKE_CLOSURE nothing; ALLOCATE_REFERENCE; LOAD_VALUE 0; MAKE_CLOSURE again; LOAD_VALUE 0; STORE_INDIRECT_VALUE; nothing: SUBPROGRAM ->; RETURN; "
	  "again: SUBPROGRAM [^(->)] ->; LOAD_CAPTURED 0; LOAD_INDIRECT_VALUE; CALL_CLOSURE; RETURN", "^again[^again[..]]" },

	/* there is only so much of the heap, and nobody can call for ever. What is raised in a subprogram ends the program. */
	{ "again: LOAD_LITERAL 1; ALLOCATE_REFERENCE; POP_STACK; BRANCH again", "1 STORAGE_ERROR" },
	{ "again: LOAD_LITERAL 1; MAKE_CLOSURE it; POP_STACK; BRANCH again; it: SUBPROGRAM [N] ->; RETURN", "1 STORAGE_ERROR" },
	{ "again: MAKE_CLOSURE it; POP_STACK; BRANCH again; it: SUBPROGRAM ->; RETURN", "it out of steam" },
	{ "MAKE_CLOSURE deep; CALL_CLOSURE; deep: SUBPROGRAM ->; LOAD_SELF; CALL_CLOSURE; RETURN", "deep: deep STORAGE_ERROR" },
	{ "LOAD_LITERAL 3; MAKE_CLOSURE it; CALL_CLOSURE; it: SUBPROGRAM [N] ->; LOAD_LITERAL TRUE; LOAD_CAPTURED 0; TAP; RETURN", "it[3]: TRUE 3 CONSTRAINT_ERROR" },

	/* reading: capitals, places, what is said beside a card, quotes, and numbers as Ada writes them */
	{ "load_literal 1_000; Load_Literal +5; ADD_INTEGER -- and so on: \"", "1005" },
	{ " Here : LOAD_LITERAL true;\tNOT\t;BRANCH_IF_TRUE HERE", "" },
	{ "PUT_TEXT \"She said: \"\"--\"\"\" -- aloud", "She said: \"--\"" },
	{ "PUT_TEXT \"\"", "" },
	{ "LOAD_LITERALS 3", "1: There is no card LOAD_LITERALS. LOAD_LITERAL is one." },
	{ "-- first;;ADD", "3: There is no card ADD. ADD_INTEGER is one." },
	{ "FLY", "1: There is no card FLY." },
	{ "LOAD_LITERAL", "1: LOAD_LITERAL needs a number, or TRUE or FALSE." },
	{ "LOAD_LITERAL 1__0", "1: LOAD_LITERAL needs a number, or TRUE or FALSE, and not 1__0." },
	{ "LOAD_LITERAL 9223372036854775808", "1: LOAD_LITERAL needs a number, or TRUE or FALSE, and not 9223372036854775808." },
	{ "LOAD_VALUE x", "1: LOAD_VALUE needs to know where the variable is, and the lowest on the stack is 0, and not x." },
	{ "LOAD_LITERAL 1; CHECK_RANGE 5", "2: CHECK_RANGE needs two numbers, the first and the last." },
	{ "LOAD_LITERAL 1 2", "1: There is more on this LOAD_LITERAL than goes on it: 2" },
	{ "PUT_TEXT Hello", "1: PUT_TEXT needs a text in quotes." },
	{ "PUT_TEXT \"Hello", "1: PUT_TEXT needs a text in quotes." },
	{ "RAISE BRUNT", "1: There is no exception BRUNT. BURNT is one." },
	{ "RAISE", "1: RAISE needs an exception." },
	{ "BRANCH", "1: BRANCH needs a place to go to." },
	{ "again: HEIGHT; POP_STACK; BRANCH agian", "3: There is no place called agian. again is one." },
	{ "a: HEIGHT; A: POP_STACK", "2: The place in line 1 is called a, too." },
	{ "7: HEIGHT", "1: The name of a place is one word that begins with a letter, and not 7." },
	{ ": HEIGHT", "1: A place has its name before the colon." },

	{ "MAKE_CLOSURE", "1: MAKE_CLOSURE needs a subprogram." },
	{ "make_closure It; Call_Closure; on: NEW_LINE; it: subprogram [ ] n ( N->t )-> ; on: LOAD_VALUE 0; POP_STACK; RETURN", "2: CALL_CLOSURE takes a closure, a closure (N -> T) and a number from the stack, and finds only a closure (N (N -> T) ->)." },
	{ "MAKE_CLOSURE hopp; hop: SUBPROGRAM ->; RETURN", "1: There is no subprogram called hopp. hop is one." },
	{ "MAKE_CLOSURE 2; SUBPROGRAM ->; RETURN", "1: There is no subprogram 2. The first is 1, and the last 1." },
	{ "MAKE_CLOSURE 1", "1: There is no subprogram 1, nor any other." },
	{ "MAKE_CLOSURE 0", "1: There is no subprogram 0, nor any other." },
	{ "BRANCH hop; hop: SUBPROGRAM ->; RETURN", "1: There is no place called hop." },
	{ "on: NEW_LINE; hop: SUBPROGRAM ->; BRANCH on", "3: There is no place called on." },
	{ "hop: SUBPROGRAM ->; RETURN; HOP: SUBPROGRAM ->; RETURN", "3: The subprogram in line 1 is called hop, too." },
	{ "SUBPROGRAM", "1: SUBPROGRAM needs what it captures, takes and leaves, such as [^N] N (N -> T) -> T. N is a number, T a truth, ^N a reference to a number, "
	                "and (N -> T) a closure." },
	{ "SUBPROGRAM [N -> N", "1: SUBPROGRAM needs what it captures, takes and leaves, such as [^N] N (N -> T) -> T, and not [N -> N. N is a number, T a truth, ^N a reference "
	                        "to a number, and (N -> T) a closure." },

	/* looking through */
	{ "ADD_INTEGER", "1: ADD_INTEGER takes two numbers from the stack, and finds nothing." },
	{ "HEIGHT; ADD_INTEGER", "2: ADD_INTEGER takes two numbers from the stack, and finds only a number." },
	{ "HEIGHT; HEIGHT; LOAD_LITERAL 10; LESS_THAN_INTEGER; ADD_INTEGER", "5: ADD_INTEGER takes two numbers from the stack, and finds a truth and a number." },
	{ "POP_STACK", "1: POP_STACK takes something from the stack, and finds nothing." },
	{ "HEIGHT; SWAP", "2: SWAP takes two things from the stack, and finds only a number." },
	{ "LOAD_VALUE 0", "1: There is nothing at 0 for LOAD_VALUE. The stack is 0 high, and begins at 0." },
	{ "HEIGHT; STORE_VALUE 0", "2: There is nothing at 0 for STORE_VALUE. The stack is 0 high under what it takes, and begins at 0." },
	{ "LOAD_LITERAL TRUE; HEIGHT; STORE_VALUE 0", "3: At 0 is a truth, and STORE_VALUE would put a number there." },
	{ "again: HEIGHT; BRANCH again", "2: BRANCH goes to line 1 with a number on the stack, and whoever else gets there brings nothing." },
	{ "LOAD_LITERAL TRUE; BRANCH_IF_TRUE on; HEIGHT; on: NEW_LINE", "3: HEIGHT goes on to line 4 with a number on the stack, and whoever else gets there brings nothing." },
	{ "LOAD_LITERAL TRUE; BRANCH_IF_TRUE 3; HEIGHT", "3: HEIGHT goes on to the end with a number on the stack, and whoever else gets there brings nothing." },
	{ "BRANCH test; body: NEW_LINE; test: LOAD_LITERAL FALSE; BRANCH_IF_TRUE body",
	  "2: Only BRANCH_IF_TRUE in line 4 goes to this NEW_LINE, and that is further down. Somebody has to get here from above first." },
	{ "BRANCH 7", "1: BRANCH goes to card 7, and the last one is 0." },
	{ "RAISE BURNT; HEIGHT", "2: Nobody gets to this HEIGHT, as RAISE doesn't go on to it, and no other card goes here." },

	/* ... with subprograms, references and closures */
	{ "RETURN", "1: RETURN is for a subprogram, and this card is one of the program itself." },
	{ "LOAD_SELF", "1: LOAD_SELF is for a subprogram, and this card is one of the program itself." },
	{ "LOAD_CAPTURED 0", "1: There is nothing at 0 for LOAD_CAPTURED. Nothing has been captured here." },
	{ "SUBPROGRAM [N N] ->; LOAD_CAPTURED 2", "2: There is nothing at 2 for LOAD_CAPTURED. What has been captured is from 0 to 1." },
	{ "hop: SUBPROGRAM ->", "1: There are no cards in hop. It needs a RETURN at least." },
	{ "NEW_LINE; SUBPROGRAM ->; NEW_LINE", "3: NEW_LINE goes on to the end of the subprogram in line 2, and that has to RETURN before." },
	{ "hop: SUBPROGRAM ->; HEIGHT; IN_INTEGER 0 9; BRANCH_IF_TRUE on; RETURN; on:", "4: BRANCH_IF_TRUE goes on to the end of hop, and that has to RETURN before." },
	{ "SUBPROGRAM -> N; LOAD_LITERAL TRUE; RETURN", "3: RETURN takes a number from the stack, and finds a truth." },
	{ "SUBPROGRAM ->; RETURN; NEW_LINE", "3: Nobody gets to this NEW_LINE, as RETURN doesn't go on to it, and no other card goes here." },
	{ "HEIGHT; CALL_CLOSURE", "2: CALL_CLOSURE takes a closure from the stack, and finds a number." },
	{ "LOAD_LITERAL TRUE; MAKE_CLOSURE it; CALL_CLOSURE; it: SUBPROGRAM N ->; RETURN", "3: CALL_CLOSURE takes a closure and a number from the stack, and finds a closure (N ->) and a truth." },
	{ "HEIGHT; MAKE_CLOSURE it; it: SUBPROGRAM [^N ^N] ->; RETURN", "2: MAKE_CLOSURE takes two references to a number from the stack, and finds a number." },
	{ "HEIGHT; LOAD_INDIRECT_VALUE", "2: LOAD_INDIRECT_VALUE takes a reference from the stack, and finds a number." },
	{ "HEIGHT; ALLOCATE_REFERENCE; ALLOCATE_REFERENCE; HEIGHT; SWAP; STORE_INDIRECT_VALUE",
	  "6: STORE_INDIRECT_VALUE takes a reference and a reference to a number from the stack, and finds a reference to a reference to a number and a number." },
	{ "MAKE_CLOSURE a; MAKE_CLOSURE b; STORE_VALUE 0; a: SUBPROGRAM -> N; HEIGHT; RETURN; b: SUBPROGRAM N ->; RETURN",
	  "3: At 0 is a closure (-> N), and STORE_VALUE would put a closure (N ->) there." },
};

/* Cards that have been written and read again are the same cards. */
static void write_and_read(const char *cards)
{
	engine_complaint wrong;
	char text[2000], once[2000] = "", twice[2000] = "";
	snprintf(text, sizeof text, "%s", cards);
	for (char *c = text; *c; c++) if (*c == ';') *c = '\n';
	for (int again = 0; again < 2; again++) {
		engine_program *program = engine_read(again ? once : text, &wrong);
		if (!program && !again) return;
		if (program) engine_write(program, again ? twice : once, sizeof once);
		engine_free(program);
	}
	if (strcmp(once, twice)) {
		printf("FAIL  %s\n      is written as\n%s      and that as\n%s", cards, once, twice);
		failures++;
	}
}

/* Text with something wrong in it, whatever that is: it is refused or it runs, and that is all that can be said about it. */
static void spoil(void)
{
	static const char with[] = "0123456789:;-\"_ \t\n^()[]>NTabcXYZ\200\377";
	const size_t count = sizeof programs / sizeof *programs;
	unsigned long seed = 1;
	char text[2000], comes[2000];
#define RANDOM(n) (((seed = (seed * 1103515245 + 12345) & 0x7fffffff) >> 8) % (n))
	for (int i = 0; i < 20000; i++) {
		snprintf(text, sizeof text, "%s", programs[RANDOM(count)].cards);
		for (size_t n = 1 + RANDOM(3); n > 0 && *text; n--) {
			size_t at = RANDOM(strlen(text));
			if (RANDOM(3)) text[at] = with[RANDOM(sizeof with - 1)];
			else memmove(text + at, text + at + 1, strlen(text + at));
		}
		play(text, comes, sizeof comes);
	}
}

/* A game that hasn't got what a card asks for: that raises a Program_Error, and everything is as it was before the card. */
static void without(void)
{
	static const char *const cards[] = {
		"LOAD_LITERAL 0\nTAP\n", "LOAD_LITERAL 1\nWAIT\n", "LOAD_LITERAL 1\nACROSS\n", "LOAD_LITERAL 1\nHEIGHT\n", "LOAD_LITERAL 1\nCOINS\n",
		"LOAD_LITERAL 1\nASK 0\n", "LOAD_LITERAL 1\nTELL 0\n",
	};
	const engine_game game = { .put = put };
	for (size_t i = 0; i < sizeof cards / sizeof *cards; i++) {
		engine_complaint wrong;
		engine_program *program = engine_read(cards[i], &wrong);
		engine e;
		if (!program || !engine_start(&e, program, &game, &engine_usual)) exit(2);
		while (engine_step(&e) == ENGINE_RUNS) { }
		if (e.raised != RAISED_PROGRAM_ERROR || e.now.next != 1 || e.now.height != 1) {
			printf("FAIL  %s      without a game for it\n", cards[i]);
			failures++;
		}
		engine_stop(&e);
		engine_free(program);
	}
}

int main(void)
{
	const size_t count = sizeof programs / sizeof *programs;
	for (size_t i = 0; i < count; i++) {
		char comes[2000];
		play(programs[i].cards, comes, sizeof comes);
		if (strcmp(comes, programs[i].comes)) {
			printf("FAIL  %s\n      comes to   %s\n      and not to %s\n", programs[i].cards, comes, programs[i].comes);
			failures++;
		}
		write_and_read(programs[i].cards);
	}
	spoil();
	without();
	printf("%zu programs, %d of them wrong\n", count, failures);
	return failures != 0;
}
