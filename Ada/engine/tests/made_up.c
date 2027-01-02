/*
 * Programs for Ada's machine that nobody has written. Most of them fit, with loops and branches in one another, and with subprograms that
 * are handed on. In every fourth a card has been changed, or is gone. What cards there are, and what they take and leave, is in cards.h,
 * so one that is new there turns up here by itself.
 */
#include "made_up.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#include "inside.h"

static const struct { const char *name, *written, *takes, *leaves; } kinds[] = {
#define CARD(name, written, takes, leaves, follows) { #name, written, takes, leaves },
#include "cards.h"
};

enum { MOST = 6000, HIGHEST = 400, BODIES = 5, NONE = -1 };

/* The program itself, and its subprograms */
typedef struct {
	int captures, takes, leaves;                                   /* layers */
	struct { int kind, place; char on[80]; } cards[MOST];          /* a place is -1 if there is none on the card */
	int count;
} body;

static body bodies[BODIES], *in;                                       /* the one that is being made up */
static int body_count;
static engine_program known;                                           /* only for its types and layers */
static int stack, lowest;                                              /* a layer, and what is below `lowest` belongs to somebody else */

/* ---- chance ---- */

static uint32_t seed;

static int pick(int n)
{
	seed = seed * 1103515245u + 12345u;
	return (int)((seed >> 12) % (uint32_t)n);
}

static bool in_a_hundred(int times) { return pick(100) < times; }

/* Mostly a small number, and at times one from the edge */
static int64_t number(void)
{
	static const int64_t edges[] = { 100, INT32_MAX, INT64_C(1) << 31, INT64_C(1) << 32, INT64_C(1) << 62, INT64_MAX };
	if (in_a_hundred(95)) return pick(16) - 3;
	int64_t n = edges[pick(6)];
	return in_a_hundred(50) ? n : in_a_hundred(50) ? -n : -n - 1;
}

/* ---- types ---- */

static int height(int layer) { return known.layers[layer].height; }

static int with(int layer, int type)
{
	if (!types_room(&known, 1)) exit(2);
	return layer_with(&known, layer, type);
}

static int make_type(char letter, int of, int takes, int leaves)
{
	if (!types_room(&known, 1)) exit(2);
	return type_of(&known, letter, of, takes, leaves);
}

static int closure_of(const body *is) { return make_type('F', 0, is->takes, is->leaves); }

/* The type of what is so far up from the bottom */
static int type_at(int layer, int up)
{
	while (height(layer) > up + 1) layer = known.layers[layer].under;
	return known.layers[layer].type;
}

/* Takes from a layer what is on another one, with the same thing on top. */
static bool drop(int *layer, int what)
{
	for (; what; what = known.layers[what].under, *layer = known.layers[*layer].under)
		if (height(*layer) <= lowest || known.layers[*layer].type != known.layers[what].type) return false;
	return true;
}

/* A closure is one of a subprogram that is there already. */
static int some_type(int references, int deep)
{
	int n = pick(10);
	if (deep && in_a_hundred(references)) return make_type('R', some_type(20, deep - 1), 0, 0);
	if (n < 3 && body_count > 1) return closure_of(&bodies[1 + pick(body_count - 1)]);
	return n < 8 ? NUMBER : TRUTH;
}

static int some_types(int most, int references)
{
	int layer = 0;
	for (int n = pick(most + 1); n > 0; n--) layer = with(layer, some_type(references, 2));
	return layer;
}

/* ---- cards ---- */

static int put(int kind, int place, const char *on)
{
	in->cards[in->count].kind = kind;
	in->cards[in->count].place = place;
	snprintf(in->cards[in->count].on, sizeof in->cards->on, "%s", on);
	return in->count++;
}

static void put_number(int kind, int64_t n)
{
	char on[32];
	snprintf(on, sizeof on, " %" PRId64, n);
	put(kind, NONE, on);
}

static bool is_plain(int kind) { return kind != CARD_SUBPROGRAM && kind != CARD_RETURN && !strpbrk(kinds[kind].written, "PX"); }

/* Does a card that doesn't go anywhere, if it fits. */
static bool plain(int kind)
{
	static const char *const texts[] = { "", "Thar she blows", "a \"\"quote\"\"", "-- not a comment", "Ada, 1843: \303\267", "  two blanks  " };
	int a = NONE, b = NONE, closure = NONE, left = stack;
	const int which = body_count > 1 ? 1 + pick(body_count - 1) : 0;
	char on[80] = "";
	pen to = { on, sizeof on, 0 };
	for (const char *t = kinds[kind].takes; *t; t++) {
		const int type = known.layers[left].type;
		const char letter = known.types[type].letter;
		if (*t == 'c' || *t == 'x') {
			if (!which || !drop(&left, *t == 'c' ? bodies[which].captures : known.types[closure].takes)) return false;
			continue;
		}
		if (height(left) <= lowest) return false;
		if (*t == 'a' ? a != NONE && a != type : *t == 'b' ? b != NONE && b != type : *t == 'r' ? letter != 'R' : *t == 'f' ? letter != 'F'
		                                                                           : letter != *t) return false;
		if (*t == 'a') a = type;
		if (*t == 'b') b = type;
		if (*t == 'r') a = known.types[type].of;
		if (*t == 'f') closure = type;
		left = known.layers[left].under;
	}
	for (const char *w = kinds[kind].written; *w; w++) {
		const int there = *w == 'V' ? left : *w == 'C' ? in->captures : 0, up = there ? pick(height(there)) : 0;
		int64_t n = number();
		if (*w == 'V' || *w == 'C') {
			if (!there || (a != NONE && a != type_at(there, up))) return false;
			a = type_at(there, up);
			pen_write(&to, " %d", up);
		}
		else if (*w == 'S') pen_write(&to, " \"%s\"", texts[pick(6)]);
		else if (*w == 'F') pen_write(&to, " %d", which);
		else if (*w == 'L' && in_a_hundred(25)) {
			a = TRUTH;
			pen_write(&to, pick(2) ? " TRUE" : " FALSE");
		} else {
			if (*w == 'L') a = NUMBER;
			if (kind == CARD_ASK || kind == CARD_TELL) n = in_a_hundred(97) ? pick(3) : 3;           /* the game has three of each */
			if (w > kinds[kind].written && n < INT64_MAX - 100) n += 100;          /* the end of a range */
			pen_write(&to, " %" PRId64, n);
		}
	}
	if (*kinds[kind].leaves == 's' && in == bodies) return false;
	put(kind, NONE, on);
	for (size_t i = strlen(kinds[kind].leaves); i-- > 0; )
		switch (kinds[kind].leaves[i]) {
		case 'N': left = with(left, NUMBER); break;
		case 'T': left = with(left, TRUTH); break;
		case 'a': left = with(left, a); break;
		case 'b': left = with(left, b); break;
		case 'r': left = with(left, make_type('R', a, 0, 0)); break;
		case 'f': left = with(left, closure_of(&bodies[which])); break;
		case 's': left = with(left, closure_of(in)); break;
		case 'y':
			if (!types_room(&known, MUCH)) exit(2);
			left = layer_with_all(&known, left, known.types[closure].leaves);
		}
	stack = left;
	return true;
}

static void literal(int64_t n)
{
	put_number(CARD_LOAD_LITERAL, n);
	stack = with(stack, NUMBER);
}

/* After a branch there is the same where it goes, and where it doesn't. */
static int branch(int kind, int place)
{
	if (*kinds[kind].takes == 'T') stack = known.layers[stack].under;
	return put(kind, place, "");
}

static void goes_here(int card) { in->cards[card].place = in->count; }

/* ---- expressions ---- */

static void expression(int type, int deep);

static void expressions(int layer, int deep)
{
	if (!layer) return;
	expressions(known.layers[layer].under, deep);
	expression(known.layers[layer].type, deep);
}

/* A number or a truth: a card that leaves that, and before it whatever the card takes */
static void calculate(int type, int deep)
{
	const char leaves[] = { known.types[type].letter, 0 };
	if (deep <= 0 || in_a_hundred(20)) {
		if (type == NUMBER) { literal(number()); return; }
		put(CARD_LOAD_LITERAL, NONE, pick(2) ? " TRUE" : " FALSE");
		stack = with(stack, TRUTH);
		return;
	}
	int kind = pick(CARD_KINDS_WITHOUT_A_STORE);
	while (!is_plain(kind) || strcmp(kinds[kind].leaves, leaves) || (kind == CARD_CHECK_RANGE && in_a_hundred(80)))
		kind = (kind + 1) % CARD_KINDS_WITHOUT_A_STORE;                                /* few numbers are in a range that is made up */
	for (size_t i = strlen(kinds[kind].takes); i-- > 0; ) expression(kinds[kind].takes[i] == 'N' ? NUMBER : TRUTH, deep - 1);
	plain(kind);
}

/* A closure of this type. The first subprogram that has it takes nothing like that to make, so this comes to an end. */
static void closure(int type, int deep)
{
	int which = 1, others = 0;
	for (int i = body_count - 1; i > 0; i--)
		if (closure_of(&bodies[i]) == type) which = i, others++;
	if (deep > 0 && others > 1 && in_a_hundred(50))
		for (int i = pick(others); i > 0; i--)
			do which++; while (closure_of(&bodies[which]) != type);
	expressions(bodies[which].captures, deep - 1);
	put_number(CARD_MAKE_CLOSURE, which);
	drop(&stack, bodies[which].captures);
	stack = with(stack, type);
}

/* Something of this type out of a layer, if there is one */
static bool load(int kind, int layer, int type)
{
	const int all = height(layer), first = all ? pick(all) : 0;
	for (int i = 0; i < all; i++) {
		const int up = (first + i) % all;
		if (type_at(layer, up) != type) continue;
		put_number(kind, up);
		stack = with(stack, type);
		return true;
	}
	return false;
}

/* Hands a subprogram what it takes, and calls it. Mostly it is one of those before, so that few go on for ever. */
static void call(int which, int deep)
{
	const body *is = &bodies[which];
	expressions(is->takes, deep - 1);
	expression(closure_of(is), deep - 1);
	plain(CARD_CALL_CLOSURE);
}

/* Something of a type, on top of the stack */
static void expression(int type, int deep)
{
	const int way = pick(100), me = (int)(in - bodies), other = body_count > 1 ? 1 + pick(body_count - 1) : 0;
	if (way < 30 && load(CARD_LOAD_VALUE, stack, type)) return;
	if (way < 45 && load(CARD_LOAD_CAPTURED, in->captures, type)) return;
	if (way < 50 && me && closure_of(in) == type) { plain(CARD_LOAD_SELF); return; }
	if (way >= 50 && way < 60 && deep > 0 && other && (other < me || !me || in_a_hundred(10)) && bodies[other].leaves == with(0, type)) {
		call(other, deep);
		return;
	}
	if (way >= 60 && way < 70 && deep > 0) {
		expression(make_type('R', type, 0, 0), deep - 1);
		plain(CARD_LOAD_INDIRECT_VALUE);
		return;
	}
	if (known.types[type].letter == 'R') {
		expression(known.types[type].of, deep - 1);
		plain(CARD_ALLOCATE_REFERENCE);
	}
	else if (known.types[type].letter == 'F') closure(type, deep);
	else calculate(type, deep);
}

static void truth(void)
{
	static const int compare[] = { CARD_LESS_THAN_INTEGER, CARD_GREATER_THAN_INTEGER, CARD_NOT_EQUALS_INTEGER };
	static const int changes[] = { CARD_ACROSS, CARD_HEIGHT, CARD_COINS, CARD_ASK };
	if (in_a_hundred(50)) { expression(TRUTH, 2); return; }
	plain(changes[pick(4)]);
	literal(pick(20));
	plain(compare[pick(3)]);
}

/* ---- statements ---- */

static void statements(int deep);

/* Some that leave the stack as it was */
static void block(int deep)
{
	int before = lowest;
	lowest = height(stack);
	statements(deep);
	while (height(stack) > lowest) plain(CARD_POP_STACK);
	lowest = before;
}

static void leave(void)                                                        /* return */
{
	int before = stack;
	expressions(in->leaves, 2);
	put(CARD_RETURN, NONE, "");
	stack = before;
}

static void choice(int deep)                                                   /* if ... then, and maybe else */
{
	char raised[40];
	truth();
	int other = branch(pick(2) ? CARD_BRANCH_IF_FALSE : CARD_BRANCH_IF_TRUE, 0);
	block(deep);
	if (in_a_hundred(10)) {
		snprintf(raised, sizeof raised, " %s", engine_exception_name((engine_exception)(1 + pick(RAISED_KINDS - 1))));
		put(CARD_RAISE, NONE, raised);
		goes_here(other);
	} else if (in > bodies && in_a_hundred(20)) {
		leave();
		goes_here(other);
	} else if (in_a_hundred(50)) {
		int end = branch(CARD_BRANCH, 0);
		goes_here(other);
		block(deep);
		goes_here(end);
	} else {
		goes_here(other);
	}
}

static void loop(int deep)                                                     /* while ... loop */
{
	int start = in->count, before = lowest;
	lowest = height(stack);
	truth();
	int end = branch(CARD_BRANCH_IF_FALSE, 0);
	lowest = before;
	block(deep);
	branch(CARD_BRANCH, start);
	goes_here(end);
}

static void count_up_or_down(int deep)                                         /* for ... loop, or in reverse */
{
	bool reverse = in_a_hundred(40);
	int first = pick(8) - 3;
	literal(first);
	literal(first + pick(6) - 1);
	if (!reverse) plain(CARD_SWAP);
	int start = in->count, end = branch(reverse ? CARD_BRANCH_LESS_THAN : CARD_BRANCH_GREATER_THAN, 0);
	block(deep);
	plain(reverse ? CARD_DECREMENT : CARD_INCREMENT);
	branch(CARD_BRANCH, start);
	goes_here(end);
	plain(CARD_POP_STACK);
	plain(CARD_POP_STACK);
}

static void assign(void)                                                       /* a variable */
{
	if (!stack) { expression(some_type(40, 2), 2); return; }
	int up = pick(height(stack));
	expression(type_at(stack, up), 2);
	put_number(CARD_STORE_VALUE, up);
	stack = known.layers[stack].under;
}

static void change(void)                                                       /* what is at the other end of a reference */
{
	int type = some_type(10, 1);
	expression(type, 2);
	expression(make_type('R', type, 0, 0), 2);
	plain(CARD_STORE_INDIRECT_VALUE);
}

static void play(void)
{
	literal(in_a_hundred(90) ? pick(2) : number());
	plain(CARD_TAP);
	literal(in_a_hundred(90) ? 30 * pick(5) : number());
	plain(CARD_WAIT);
}

static void statements(int deep)
{
	for (int n = 1 + pick(5); n > 0; n--) {
		int what = pick(100), kind = pick(CARD_KINDS_WITHOUT_A_STORE), me = (int)(in - bodies);
		if (height(stack) > HIGHEST || in->count > MOST / 2) return;
		if (deep && what < 10) choice(deep - 1);
		else if (deep && what < 14) loop(deep - 1);
		else if (deep && what < 22) count_up_or_down(deep - 1);
		else if (what < 27) play();
		else if (what < 37) assign();
		else if (what < 47) change();
		else if (what < 70 && body_count > 1 && me != 1) call(1 + pick(me ? me - 1 : body_count - 1), 2);
		else if (what < 87) expression(some_type(30, 2), 3);
		else while (!is_plain(kind) || !plain(kind)) kind = (kind + 1) % CARD_KINDS_WITHOUT_A_STORE;
	}
}

/* ---- and something wrong ---- */

static void spoil(void)
{
	in = &bodies[pick(body_count)];
	if (in > bodies && in_a_hundred(15)) {                                 /* the subprogram says something else about itself */
		int *what = pick(3) == 0 ? &in->captures : pick(2) ? &in->takes : &in->leaves;
		*what = *what && pick(2) ? known.layers[*what].under : with(*what, some_type(30, 1));
		return;
	}
	if (!in->count) return;
	int at = pick(in->count), other = pick(in->count), kind = pick(CARD_KINDS_WITHOUT_A_STORE);
	switch (pick(5)) {
	case 0:                                                                /* a card is gone */
		memmove(&in->cards[at], &in->cards[at + 1], sizeof *in->cards * (size_t)(--in->count - at));
		break;
	case 1:                                                                /* one is there twice */
		memmove(&in->cards[at + 1], &in->cards[at], sizeof *in->cards * (size_t)(in->count++ - at));
		break;
	case 2:                                                                /* or it is another one */
		while (*kinds[kind].written) kind = (kind + 1) % CARD_KINDS_WITHOUT_A_STORE;
		in->cards[at].kind = kind;
		in->cards[at].place = NONE;
		*in->cards[at].on = 0;
		break;
	case 3:                                                                /* it goes somewhere else */
		for (int i = 0; i < in->count && in->cards[at].place < 0; i++) at = (at + 1) % in->count;
		if (in->cards[at].place >= 0) in->cards[at].place = in_a_hundred(80) ? other : in->count + pick(2);
		break;
	case 4:                                                                /* or it is about another variable, or subprogram */
		for (int i = 0; i < in->count && !strpbrk(kinds[in->cards[at].kind].written, "VCF"); i++) at = (at + 1) % in->count;
		if (strpbrk(kinds[in->cards[at].kind].written, "VCF")) snprintf(in->cards[at].on, sizeof in->cards->on, " %d", pick(5));
	}
}

static void write_program(FILE *f)
{
	static const int steams[] = { 0, 1, 100, 300, 1000, 1000, 1000, 1000 }, heaps[] = { 5, 30, 500, 500, 500, 500 }, calls[] = { 1, 5, 30, 30, 30, 30 };
	char captures[1000], takes[1000], leaves[1000];
	fprintf(f, "program %d %d %d\n", steams[pick(8)], heaps[pick(6)], calls[pick(6)]);
	for (in = bodies; in < bodies + body_count; in++) {
		engine_write_layer(&known, in->captures, captures, sizeof captures);
		engine_write_layer(&known, in->takes, takes, sizeof takes);
		engine_write_layer(&known, in->leaves, leaves, sizeof leaves);
		if (in > bodies) fprintf(f, "SUBPROGRAM [%s] %s -> %s\n", captures, takes, leaves);
		for (int i = 0; i < in->count; i++) {
			fprintf(f, "%s%s", kinds[in->cards[i].kind].name, in->cards[i].on);
			if (in->cards[i].place >= 0) fprintf(f, " %d", in->cards[i].place);
			fprintf(f, "\n");
		}
	}
}

void make_up(unsigned first, int programs, FILE *f)
{
	seed = first;
	make_type('N', 0, 0, 0);
	make_type('T', 0, 0, 0);
	known.layer_count = 1;                                                 /* the empty stack */
	known.layers[0] = (engine_layer){ .height = 0 };
	for (; programs > 0; programs--) {
		int others = in_a_hundred(30) ? 0 : 1 + pick(BODIES - 1);
		for (body_count = 1; body_count <= others; body_count++) {
			in = &bodies[body_count];
			in->captures = some_types(3, 50);
			in->takes = some_types(2, 20);
			in->leaves = some_types(in_a_hundred(70) ? 1 : 3, 10);
		}
		for (in = bodies; in < bodies + body_count; in++) {
			in->count = lowest = 0;
			stack = in->takes;
			for (int n = 1 + pick(2); n > 0; n--) statements(in > bodies ? 1 : 2);
			if (in > bodies) leave();
		}
		if (in_a_hundred(25)) spoil();
		write_program(f);
	}
	free(known.types);
	free(known.layers);
	known = (engine_program){ .count = 0 };
}
