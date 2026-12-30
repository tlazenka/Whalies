/*
 * Programs in Ada that nobody has written. Whoever makes them up here also does what they say, straight from what has been made up and
 * without anything of the translator or the machine. So there is something to hold these two to: translator.c does.
 *
 * All of them are right, so the translator has to take them. For that the maker has to know what Ada refuses, such as a value that is
 * known before the program runs and that its type can't count. Of what the translator doesn't take they have nothing.
 *
 * And each of them can also have a value of another type somewhere, and then the translator may not take it. That is after "Finding Typing
 * Compiler Bugs" by Chaliasos and others, 2022, https://doi.org/10.1145/3519939.3523427, where it is called type overwriting.
 */
#include "made_up_ada.h"

#include <ctype.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- chance ---- */

static uint32_t seed;

/* C doesn't say which argument of a call comes first. So what takes two chances takes them in two statements, or another compiler would
 * make up other programs. */
static int pick(int n)
{
	seed = seed * 1103515245u + 12345u;
	return (int)((seed >> 8) % (uint32_t)n);
}

static bool in_a_hundred(int times) { return pick(100) < times; }

/* ---- types ---- */

enum { INTEGER, NATURAL, POSITIVE, DIGIT, SMALL, FAR, SIDE, WAY, ALONG, TRUTH, TYPES };

static const char *const side_names[] = { "Left", "Right" }, *const way_names[] = { "Up", "Down", "Left", "Aside" }, *const truth_names[] = { "False", "True" };

/* `least` to `most` is what the type can count at all, and `low` to `high` is what this part of it has. */
static const struct { const char *name, *declared; int base; int64_t least, most, low, high; const char *const *names; } types[] = {
	{ "Integer", NULL, INTEGER, INT32_MIN, INT32_MAX, INT32_MIN, INT32_MAX, NULL },
	{ "Natural", NULL, INTEGER, INT32_MIN, INT32_MAX, 0, INT32_MAX, NULL },
	{ "Positive", NULL, INTEGER, INT32_MIN, INT32_MAX, 1, INT32_MAX, NULL },
	{ "Digit", "subtype Digit is Integer range 0 .. 9;", INTEGER, INT32_MIN, INT32_MAX, 0, 9, NULL },
	{ "Small", "type Small is range -3 .. 12;", SMALL, INT8_MIN, INT8_MAX, -3, 12, NULL },
	{ "Far", "type Far is range -4_000_000_000 .. 9E18;", FAR, INT64_MIN, INT64_MAX, INT64_C(-4000000000), INT64_C(9000000000000000000), NULL },
	{ "Side", NULL, SIDE, 0, 1, 0, 1, side_names },
	{ "Way", "type Way is (Up, Down, Left, Aside);", WAY, 0, 3, 0, 3, way_names },
	{ "Along", "subtype Along is Way range Down .. Left;", WAY, 0, 3, 1, 2, way_names },
	{ "Boolean", NULL, TRUTH, 0, 1, 0, 1, truth_names },
};

static bool counts(int type) { return types[type].base == INTEGER || types[type].base == SMALL || types[type].base == FAR; }

/* One of the parts of a type */
static int part_of(int base)
{
	int type;
	do type = pick(TYPES); while (types[type].base != base);
	return type;
}

static int any_base(void) { return types[pick(TYPES)].base; }
static int any_number(void) { return (const int[]){ INTEGER, INTEGER, INTEGER, SMALL, FAR }[pick(5)]; }

/* ---- what a program is made of ---- */

typedef struct {
	char name[8];
	int type;
	bool known, fixed;             /* a constant that is known before the program runs, and anything that no statement may change */
	int hidden;                    /* so many others with its name are around */
	bool ready;                    /* it has a value */
	int64_t value, low, high;      /* and that is from low to high, as far as it is known before the program runs */
} variable;

typedef enum {
	NUMBER, LITERAL, VARIABLE, ACROSS, HEIGHT, COINS, FIRST, LAST,
	PLUS, MINUS, TIMES, OVER, REM, MOD, NEGATE, ABSOLUTE, POWER,
	EQUAL, NOT_EQUAL, LESS, LESS_EQUAL, GREATER, GREATER_EQUAL, AND, OR, XOR, AND_THEN, OR_ELSE, NOT, IN, NOT_IN, IF,
	SUCC, PRED, POS, VAL, CONVERTED, QUALIFIED,
	RANGE, TYPE                    /* only after IN and in a CASE */
} kind;

typedef struct node {
	kind kind;
	int type;                      /* the part of a type that it names, or its base */
	int64_t number;
	variable *is;
	struct node *a, *b, *c, *next;
	bool known;                    /* before the program runs */
	int64_t value;
} node;

typedef enum { NOTHING, ASSIGN, PRINT, TAP, WAIT, CHOOSE, CASE, COUNT, LOOP, WHILE, BLOCK, EXIT, RETURN, RAISE } what;

typedef struct statement {
	what what;
	node *a, *b, *list;            /* a condition, a value, a range, or a list of these */
	variable *is;
	int name;                      /* of a loop, or 0 */
	int type;
	bool down;
	struct statement *body, *other, *next;
	struct statement *loop;        /* that an EXIT leaves */
} statement;

/* A declaration of a block, or of the program itself, is an ASSIGN. */

static void *made[20000];
static int made_count;

static void *room_for(size_t size)
{
	void *thing = calloc(1, size);
	if (!thing || made_count == (int)(sizeof made / sizeof *made)) { fprintf(stderr, "There is no room to make things up.\n"); exit(2); }
	return made[made_count++] = thing;
}

/* ---- doing it ---- */

static made_up_program *out;
static size_t said;
static long patience;

static void does(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	if (said < sizeof out->does) said += (size_t)vsnprintf(out->does + said, sizeof out->does - said, format, args);
	va_end(args);
}

static bool fits(int64_t n, int64_t low, int64_t high) { return n >= low && n <= high; }

/* With 128 bits nothing gets lost, and then it has to fit into 64. */
static bool calculate(kind kind, int64_t x, int64_t y, int64_t *n)
{
	__extension__ typedef __int128 wide;
	wide a = x, b = y, result = 0;
	switch (kind) {
	case PLUS: result = a + b; break;
	case MINUS: result = a - b; break;
	case TIMES: result = a * b; break;
	case OVER: if (!y) return false; result = a / b; break;
	case REM: if (!y) return false; result = a % b; break;
	case MOD:
		if (!y) return false;
		result = a % b;
		if (result && (result < 0) != (b < 0)) result += b;
		break;
	case NEGATE: result = -a; break;
	case ABSOLUTE: result = a < 0 ? -a : a; break;
	case POWER: for (result = 1; b > 0; b--) if ((result *= a) > INT64_MAX || result < INT64_MIN) return false; break;
	default: return false;
	}
	if (result > INT64_MAX || result < INT64_MIN) return false;
	*n = (int64_t)result;
	return true;
}

/* False: this raises Constraint_Error. */
static bool find(const node *n, int64_t *value)
{
	int64_t x = 0, y = 0;
	const int64_t least = types[n->type].least, most = types[n->type].most, low = types[n->type].low, high = types[n->type].high;
	switch (n->kind) {
	case NUMBER: case LITERAL: *value = n->number; return true;
	case VARIABLE: *value = n->is->value; return true;
	case ACROSS: *value = MADE_UP_ACROSS; return true;
	case HEIGHT: *value = MADE_UP_HEIGHT; return true;
	case COINS: *value = MADE_UP_COINS; return true;
	case FIRST: *value = low; return true;
	case LAST: *value = high; return true;
	case AND_THEN: return find(n->a, value) && (!*value || find(n->b, value));
	case OR_ELSE: return find(n->a, value) && (*value || find(n->b, value));
	case IF: return find(n->a, &x) && (x ? find(n->b, value) : n->c ? find(n->c, value) : (*value = 1, true));
	case IN: case NOT_IN:
		if (!find(n->a, &x)) return false;
		*value = n->kind == NOT_IN;
		for (const node *c = n->b; c; c = c->next) {
			int64_t from, to;
			if (c->kind == TYPE) from = types[c->type].low, to = types[c->type].high;
			else if (c->kind == RANGE) { if (!find(c->a, &from) || !find(c->b, &to)) return false; }
			else { if (!find(c, &from)) return false; to = from; }
			if (fits(x, from, to)) { *value = n->kind == IN; break; }
		}
		return true;
	default: break;
	}
	if (!find(n->a, &x) || (n->b && !find(n->b, &y))) return false;
	switch (n->kind) {
	case EQUAL: *value = x == y; return true;
	case NOT_EQUAL: *value = x != y; return true;
	case LESS: *value = x < y; return true;
	case LESS_EQUAL: *value = x <= y; return true;
	case GREATER: *value = x > y; return true;
	case GREATER_EQUAL: *value = x >= y; return true;
	case AND: *value = x && y; return true;
	case OR: *value = x || y; return true;
	case XOR: *value = x != y; return true;
	case NOT: *value = !x; return true;
	case SUCC: return calculate(PLUS, x, 1, value) && fits(*value, least, most);
	case PRED: return calculate(MINUS, x, 1, value) && fits(*value, least, most);
	case POS: *value = x; return true;
	case VAL: *value = x; return fits(x, least, most);
	case CONVERTED: case QUALIFIED: *value = x; return fits(x, low, high);
	default: return calculate(n->kind, x, y, value);
	}
}

typedef enum { GOES_ON, LEAVES, RETURNS, RAISES, WAITS_TOO_LONG } way_out;

static statement *left_loop;
static const char *raised;

static way_out constraint_error(void) { raised = "CONSTRAINT_ERROR"; return RAISES; }

static way_out act(const statement *s);

static way_out act_all(const statement *s)
{
	way_out way = GOES_ON;
	for (; s && way == GOES_ON; s = s->next) way = act(s);
	return way;
}

/* Whether a loop goes on after its statements */
static bool goes_on(way_out *way, const statement *loop)
{
	if (*way == LEAVES && left_loop == loop) { *way = GOES_ON; return false; }
	return *way == GOES_ON;
}

static way_out print(const statement *s)
{
	int64_t values[8];
	int n = 0;
	for (const node *v = s->list; v; v = v->next, n++)
		if (!find(v, &values[n]) || !fits(values[n], types[v->type].least, types[v->type].most)) return constraint_error();
	n = 0;
	for (const node *v = s->list; v; v = v->next, n++) {
		does("<");
		if (!types[v->type].names) does(values[n] < 0 ? "%" PRId64 : " %" PRId64, values[n]);
		else for (const char *c = types[v->type].names[values[n]]; *c; c++) does("%c", toupper((unsigned char)*c));
	}
	does("/");
	return GOES_ON;
}

static way_out act(const statement *s)
{
	int64_t x = 0, y = 0;
	way_out way = GOES_ON;
	if (--patience < 0) return WAITS_TOO_LONG;
	switch (s->what) {
	case NOTHING: return GOES_ON;
	case ASSIGN:
		if (!s->a) return GOES_ON;
		if (!find(s->a, &x) || !fits(x, types[s->is->type].low, types[s->is->type].high)) return constraint_error();
		s->is->value = x;
		return GOES_ON;
	case PRINT: return print(s);
	case TAP:
		if (!find(s->a, &x)) return constraint_error();
		does(x ? "[right]" : "[left]");
		return GOES_ON;
	case WAIT:
		if (!find(s->a, &x) || !fits(x, 0, INT32_MAX)) return constraint_error();
		does("[%" PRId64 "]", x);
		return GOES_ON;
	case CHOOSE:
		if (!find(s->a, &x)) return constraint_error();
		return act_all(x ? s->body : s->other);
	case CASE:
		if (!find(s->a, &x) || !fits(x, types[s->a->type].least, types[s->a->type].most)) return constraint_error();
		for (const statement *when = s->body; when; when = when->next) {
			bool here = !when->list;
			for (const node *c = when->list; c; c = c->next) here = here || fits(x, c->kind == RANGE ? c->a->value : c->value, c->kind == RANGE ? c->b->value : c->value);
			if (here) return act_all(when->body);
		}
		fprintf(stderr, "A case that has been made up doesn't have all that there is.\n");
		exit(2);
	case COUNT:
		if (!find(s->a, &x) || !find(s->b, &y) || !fits(x, types[s->is->type].least, types[s->is->type].most)
		    || !fits(y, types[s->is->type].least, types[s->is->type].most)) return constraint_error();
		if (x > y) return GOES_ON;
		for (int64_t i = s->down ? y : x; ; i += s->down ? -1 : 1) {
			if (--patience < 0) return WAITS_TOO_LONG;
			s->is->value = i;
			way = act_all(s->body);
			if (!goes_on(&way, s) || i == (s->down ? x : y)) return way;
		}
	case LOOP: case WHILE:
		do {
			if (--patience < 0) return WAITS_TOO_LONG;
			if (s->a && !find(s->a, &x)) return constraint_error();
			if (s->a && !x) return GOES_ON;
			way = act_all(s->body);
		} while (goes_on(&way, s));
		return way;
	case BLOCK:
		way = act_all(s->other);
		return way == GOES_ON ? act_all(s->body) : way;
	case EXIT:
		if (s->a && !find(s->a, &x)) return constraint_error();
		if (s->a && !x) return GOES_ON;
		left_loop = s->loop;
		return LEAVES;
	case RETURN: return RETURNS;
	case RAISE:
		raised = s->type == 0 ? "CONSTRAINT_ERROR" : s->type == 1 ? "PROGRAM_ERROR" : s->type == 2 ? "STORAGE_ERROR" : "BURNT";
		return RAISES;
	}
	return way;
}

/* ---- making up values ---- */

static variable *seen[200];            /* what can be seen, with the innermost last */
static int seen_count;

static node *new_node(kind kind, int type, node *a, node *b)
{
	node *n = room_for(sizeof *n);
	n->kind = kind;
	n->type = type;
	n->a = a;
	n->b = b;
	return n;
}

static node *value(int base, int depth);

/* One with two values in it */
static node *new_pair(kind kind, int base, int depth)
{
	node *a = value(base, depth), *b = value(base, depth);
	return new_node(kind, base, a, b);
}

/* A number that is written down, or the name of a value */
static node *literal(int base)
{
	node *n = new_node(types[base].names ? LITERAL : NUMBER, base, NULL, NULL);
	if (types[base].names) n->number = pick((int)types[base].high + 1);
	else if (in_a_hundred(85)) n->number = pick(12);
	else if (base == INTEGER) n->number = (const int64_t[]){ 100, 1000, INT32_MAX, INT32_MAX - 1, 65536 }[pick(5)];
	else if (base == SMALL) n->number = (const int64_t[]){ 127, 100, 12, 13, 64 }[pick(5)];
	else n->number = (const int64_t[]){ INT64_MAX, INT64_C(1) << 62, INT64_C(4000000000), INT64_C(9000000000000000000), INT32_MAX }[pick(5)];
	n->known = true;
	n->value = n->number;
	return n;
}

/* This number, which is known before the program runs, or the name of the value that has it */
static node *known(int type, int64_t n)
{
	node *c = new_node(types[type].names ? LITERAL : NUMBER, type, NULL, NULL);
	c->number = n < 0 ? -n : n;
	if (n < 0) {
		c->known = true;
		c = new_node(NEGATE, type, c, NULL);
	}
	c->known = true;
	c->value = n;
	return c;
}

/* What is known before the program runs, and stands by itself, has to be one that the type can count. */
static node *settled(node *n)
{
	return n->known && !fits(n->value, types[n->type].least, types[n->type].most) ? literal(types[n->type].base) : n;
}

/* Something known that mostly has no value, for a place that nobody gets to: 5 / 0, or Way'Succ (Aside) */
static node *nonsense(int base)
{
	const int how = pick(counts(base) ? 4 : 2);
	node *n = new_node(how == 0 ? SUCC : how == 1 ? VAL : how == 2 ? OVER : MOD, base, NULL, NULL);
	if (how == 0) n->a = known(base, types[base].high);
	else if (how == 1) n->a = known(INTEGER, 300);
	else n->a = literal(base), n->b = known(base, 0);
	n->known = true;
	return n;
}

static bool is_among(const node *n, int64_t x)
{
	if (n->kind == TYPE) return fits(x, types[n->type].low, types[n->type].high);
	if (n->kind == RANGE) return n->a->known && n->b->known && fits(x, n->a->value, n->b->value);
	return n->known && n->value == x;
}

/* If a condition is known, there can be anything where nobody gets to: 4.9 (32 and 33) */
static void leave_out(node *n)
{
	const int base = types[n->type].base;
	bool among = false;
	if (!n->a->known || in_a_hundred(60)) return;
	if (n->kind == IF && !n->a->value) n->b = nonsense(base);
	else if (n->kind == IF && n->c) n->c = nonsense(base);
	else if ((n->kind == AND_THEN && !n->a->value) || (n->kind == OR_ELSE && n->a->value)) n->b = nonsense(base);
	else if (n->kind == IN || n->kind == NOT_IN)
		for (node **c = &n->b; *c; c = &(*c)->next) {
			if (among && (*c)->kind != TYPE) {
				node *next = (*c)->next;
				*c = nonsense(types[n->a->type].base);
				(*c)->next = next;
			}
			among = among || is_among(*c, n->a->value);
		}
}

/* Finds out whether a value is known before the program runs. Ada refuses one that would raise something then. */
static node *finished(node *n)
{
	const bool tests = n->kind == IN || n->kind == NOT_IN;
	if (tests || n->kind == IF || n->kind == AND_THEN || n->kind == OR_ELSE) leave_out(n);
	const bool a = n->a && n->a->known, b = tests || !n->b || n->b->known, c = !n->c || n->c->known;
	n->known = n->kind == FIRST || n->kind == LAST || (a && b && c);
	for (const node *x = tests ? n->b : NULL; x; x = x->next)
		n->known = n->known && (x->kind == TYPE || (x->kind == RANGE ? x->a->known && x->b->known : x->known));
	if (n->known && !find(n, &n->value)) return literal(types[n->type].base);
	if (!n->known) {
		if (n->a) n->a = settled(n->a);
		if (n->b && !tests) n->b = settled(n->b);
		if (n->c) n->c = settled(n->c);
	}
	return n;
}

/* One that can be seen and has a value, or NULL */
static variable *find_variable(int base, bool to_change)
{
	variable *found = NULL;
	int n = 0;
	for (int i = 0; i < seen_count; i++) {
		variable *v = seen[i];
		if (types[v->type].base == base && !v->hidden && (to_change ? !v->fixed && !v->known : v->ready) && pick(++n) == 0) found = v;
	}
	return found;
}

static node *named(variable *v)
{
	node *n = new_node(VARIABLE, types[v->type].base, NULL, NULL);
	n->is = v;
	n->known = v->known;
	n->value = v->value;
	return n;
}

static node *truth(int depth);

/* A list of ranges, values and types, of which there is at least one */
static node *choices(int base, int depth)
{
	node *first = NULL;
	for (int n = 1 + pick(3); n > 0; n--) {
		const int how = pick(3);
		node *c = how == 0 ? settled(value(base, depth)) : how == 1 ? new_node(TYPE, part_of(base), NULL, NULL) : new_pair(RANGE, base, depth);
		if (how == 2) c->a = settled(c->a), c->b = settled(c->b);
		c->next = first;
		first = c;
	}
	return first;
}

/* Mostly one that fits, whatever comes of it: (if x in low .. high then x else low). Else few programs would get to their end. */
static node *mostly(int64_t low, int64_t high, node *x)
{
	const int base = types[x->type].base;
	if (x->known || in_a_hundred(20)) return x;
	node *c = new_node(IF, base, finished(new_node(IN, TRUTH, x, new_node(RANGE, base, known(base, low), known(base, high)))), x);
	c->c = known(base, low);
	return finished(c);
}

/* A value for something of this type */
static node *value_for(int type, int depth)
{
	return settled(mostly(types[type].low, types[type].high, value(types[type].base, depth)));
}

/* A value that has nothing in it */
static node *leaf(int base)
{
	variable *v = find_variable(base, false);
	if (v && in_a_hundred(60)) return named(v);
	if (base == INTEGER && in_a_hundred(10)) return new_node((const kind[]){ ACROSS, HEIGHT, COINS }[pick(3)], INTEGER, NULL, NULL);
	if (!in_a_hundred(12)) return literal(base);
	const kind end = in_a_hundred(50) ? FIRST : LAST;
	return finished(new_node(end, part_of(base), NULL, NULL));
}

/* What any type has: `if`, a type before it, and the next one and the one before */
static node *any(int base, int depth)
{
	const int type = part_of(base), how = pick(8);
	node *n;
	if (how < 4) {
		n = new_node(IF, base, truth(depth - 1), NULL);
		n->b = value(base, depth - 1);
		n->c = value(base, depth - 1);
		return n;
	}
	if (how < 5) {
		const kind next = in_a_hundred(50) ? SUCC : PRED;
		return new_node(next, base, settled(value(base, depth - 1)), NULL);
	}
	if (how < 6 && counts(base)) {
		const int other = any_number();
		return new_node(CONVERTED, type, in_a_hundred(80) ? mostly(0, 9, value(other, depth - 1)) : value(other, depth - 1), NULL);
	}
	n = mostly(types[type].low, types[type].high, value(base, depth - 1));
	return new_node(how < 7 ? CONVERTED : QUALIFIED, type, counts(base) ? n : settled(n), NULL);
}

static node *number(int base, int depth)
{
	const int how = pick(20);
	if (how < 13) {
		node *n = new_pair((const kind[]){ PLUS, PLUS, PLUS, MINUS, MINUS, MINUS, TIMES, TIMES, OVER, OVER, REM, MOD, MOD }[how], base, depth - 1);
		if (how >= 8 && in_a_hundred(80)) n->b = known(base, 1 + pick(9));
		return n;
	}
	if (how < 15) return new_node(NEGATE, base, value(base, depth - 1), NULL);
	if (how < 16) return new_node(ABSOLUTE, base, value(base, depth - 1), NULL);
	if (how < 17) {
		node *a = literal(base);
		return new_node(POWER, base, a, known(INTEGER, pick(70)));
	}
	if (how < 18) return new_node(POS, base, settled(value((const int[]){ SIDE, WAY, TRUTH }[pick(3)], depth - 1)), NULL);
	return any(base, depth);
}

static node *truth(int depth)
{
	const int how = depth > 0 ? pick(20) : 20, base = any_base(), which = pick(30);
	node *a, *b = NULL;
	if (how == 20) return leaf(TRUTH);
	if (how == 19) return finished(any(TRUTH, depth));
	a = how < 10 || (how >= 15 && how < 18) ? value(base, depth - 1) : truth(depth - 1);
	if (how != 14) b = how < 10 ? value(base, depth - 1) : how >= 15 && how < 18 ? choices(base, depth - 1) : truth(depth - 1);
	return finished(new_node(how < 10 ? (kind)(EQUAL + which % 6) : how < 14 ? (kind)(AND + which % 5) : how < 15 ? NOT
	                         : how < 18 ? (which < 20 ? IN : NOT_IN) : IF, TRUTH, a, b));
}

static node *value(int base, int depth)
{
	if (depth <= 0 || in_a_hundred(25)) return leaf(base);
	if (base == TRUTH) return truth(depth);
	if (counts(base)) return finished(number(base, depth));
	if (in_a_hundred(20)) return finished(new_node(VAL, base, settled(mostly(0, types[base].high, value(INTEGER, depth - 1))), NULL));
	return finished(any(base, depth));
}

/* ---- making up statements ---- */

static int budget, name_count;
static statement *loops[20];           /* around what is being made up */
static int loop_count;

static statement *new_statement(what what, node *a)
{
	statement *s = room_for(sizeof *s);
	s->what = what;
	s->a = a;
	return s;
}

static bool mentions(const node *n, const char *name)
{
	for (; n; n = n->next)
		if ((n->kind == VARIABLE && !strcmp(n->is->name, name)) || mentions(n->a, name) || mentions(n->b, name) || mentions(n->c, name)) return true;
	return false;
}

/* A name of its own, or one that something around it has, and then that can't be seen any more. What is in its declaration can't be about
 * that one, as the name means the new one there already. */
static variable *declare(int type, bool fixed, bool known, int64_t value, int from, const node *a, const node *b)
{
	variable *v = room_for(sizeof *v);
	const variable *hides = from > 0 && in_a_hundred(15) ? seen[pick(from)] : NULL;
	if (hides && (mentions(a, hides->name) || mentions(b, hides->name))) hides = NULL;
	for (int i = from; i < seen_count && hides; i++) if (!strcmp(seen[i]->name, hides->name)) hides = NULL;
	if (hides) strcpy(v->name, hides->name);
	else snprintf(v->name, sizeof v->name, "V%d", ++name_count % 100000);
	for (int i = 0; i < seen_count; i++) if (!strcmp(seen[i]->name, v->name)) seen[i]->hidden++;
	v->type = type;
	v->fixed = fixed;
	v->known = known;
	v->value = value;
	v->low = types[type].low;
	v->high = types[type].high;
	seen[seen_count++] = v;
	return v;
}

static void forget(int from)
{
	while (seen_count > from) {
		const variable *v = seen[--seen_count];
		for (int i = 0; i < seen_count; i++) if (!strcmp(seen[i]->name, v->name)) seen[i]->hidden--;
	}
}

static statement *some_statements(int depth);

/* The declarations go into `other`. One without a value gets it in the first statements, and nobody reads it before. */
static void make_block(statement *s, int depth, int declared)
{
	statement **end = &s->other, *late = NULL;
	const int from = seen_count;
	for (int n = declared; n > 0; n--) {
		const int type = pick(TYPES);
		node *first = value_for(type, 2);
		statement *d = new_statement(ASSIGN, in_a_hundred(75) ? first : NULL);
		const bool constant = d->a && in_a_hundred(30);
		const bool known = constant && first->known && fits(first->value, types[type].low, types[type].high);
		d->is = declare(type, constant, known, known ? first->value : 0, from, d->a, NULL);
		d->is->ready = d->a != NULL;
		d->type = constant;
		*end = d;
		end = &d->next;
	}
	for (int i = from; i < from + declared; i++) {
		if (seen[i]->ready) continue;
		statement *first = new_statement(ASSIGN, value_for(seen[i]->type, 1));
		first->is = seen[i];
		if (in_a_hundred(40)) {
			statement *both = new_statement(CHOOSE, truth(1));
			both->body = first;
			both->other = new_statement(ASSIGN, value_for(seen[i]->type, 1));
			both->other->is = seen[i];
			first = both;
		}
		first->next = late;
		late = first;
	}
	for (int i = from; i < from + declared; i++) seen[i]->ready = true;
	s->body = some_statements(depth);
	if (late) {
		statement *last = late;
		while (last->next) last = last->next;
		last->next = s->body;
		s->body = late;
	}
	forget(from);
}

/* What a case is about: a variable, a value of a type that is written before it, or one more or less than a variable. The last can be
 * anything that the type counts at all. */
static node *make_selector(int base, int64_t *low, int64_t *high)
{
	const int type = part_of(base), how = pick(3);
	variable *v = find_variable(base, false);
	node *n;
	if (v && how == 0 && v->low <= v->high) {
		*low = v->low;
		*high = v->high;
		return named(v);
	}
	if (v && how == 1 && counts(base) && base != FAR) {
		const kind sign = in_a_hundred(50) ? PLUS : MINUS;
		n = finished(new_node(sign, base, named(v), literal(base)));
		*low = types[base].least;
		*high = types[base].most;
		if (n->kind != NUMBER && fits(n->value, *low, *high)) return n;
	}
	n = finished(new_node(QUALIFIED, type, value(base, 2), NULL));
	*low = types[type].low;
	*high = types[type].high;
	return n->kind == QUALIFIED ? n : finished(new_node(QUALIFIED, type, known(base, *low), NULL));
}

/* Cuts all that there can be into ranges, and gives each of them to one of the alternatives. */
static void make_case(statement *s, int depth)
{
	const int base = in_a_hundred(60) ? any_number() : any_base(), when_count = 1 + pick(4);
	const bool others = in_a_hundred(50);
	statement **end = &s->body, *whens[4];
	int64_t high, from;
	s->a = make_selector(base, &from, &high);
	for (int i = 0; i < when_count; i++) whens[i] = new_statement(CASE, NULL);
	for (int pieces = 0; ; pieces++) {
		int64_t to = in_a_hundred(40) ? from : high - from < 9 ? from + pick((int)(high - from) + 1) : from + pick(9);
		if (from < -4 && high > -4) to = -4;
		if (pieces == 12) to = high;
		statement *when = whens[pick(when_count)];
		if (!others || in_a_hundred(70)) {
			node *c = from == to ? known(base, from) : new_node(RANGE, base, known(base, from), known(base, to));
			c->next = when->list;
			when->list = c;
		}
		if (to == high) break;
		from = to + 1;
	}
	for (int i = 0; i < when_count; i++) {
		if (!whens[i]->list) continue;
		whens[i]->body = some_statements(depth - 1);
		*end = whens[i];
		end = &whens[i]->next;
	}
	if (others) {
		*end = new_statement(CASE, NULL);
		(*end)->body = some_statements(depth - 1);
	}
}

static void make_count(statement *s, int depth)
{
	const int from = seen_count, base = in_a_hundred(70) ? INTEGER : any_base();
	s->down = in_a_hundred(40);
	if (base == INTEGER && in_a_hundred(80)) {
		s->type = -1;                                                  /* just the range */
		s->a = settled(value(INTEGER, 1));
		s->b = in_a_hundred(60) ? settled(finished(new_node(PLUS, INTEGER, s->a, literal(INTEGER)))) : settled(value(INTEGER, 1));
	} else if (counts(base)) {
		const int64_t low = types[base].low + pick(3), high = in_a_hundred(30) && base == FAR ? types[base].low + 5 : low + pick(4);
		s->type = base;
		s->a = known(base, in_a_hundred(30) && base == FAR ? types[base].high - 2 : low);
		s->b = known(base, s->a->value == low ? high : types[base].high);
	} else {
		s->type = part_of(base);
		s->a = known(s->type, types[s->type].low);
		s->b = known(s->type, types[s->type].high);
	}
	s->is = declare(s->type < 0 ? INTEGER : s->type, true, false, 0, from, s->a, s->b);
	s->is->ready = true;
	s->is->low = s->a->known && s->b->known ? s->a->value : types[s->is->type].least;
	s->is->high = s->a->known && s->b->known ? s->b->value : types[s->is->type].most;
	loops[loop_count++] = s;
	s->body = some_statements(depth - 1);
	loop_count--;
	forget(from);
}

/* A loop that ends by itself, because something is counted in it */
static statement *make_loop(int depth)
{
	const int from = seen_count;
	statement *around = new_statement(BLOCK, NULL), *counter = new_statement(ASSIGN, literal(INTEGER)), *more = new_statement(ASSIGN, NULL);
	statement *s = new_statement(in_a_hundred(50) ? WHILE : LOOP, NULL);
	variable *v = counter->is = more->is = declare(INTEGER, true, false, 0, from, NULL, NULL);
	v->ready = true;
	counter->a->number = counter->a->value = 0;
	around->other = counter;
	around->body = s;
	s->name = in_a_hundred(40) ? ++name_count : 0;
	node *enough = new_node(s->what == WHILE ? LESS : GREATER_EQUAL, TRUTH, named(v), known(INTEGER, 1 + pick(4)));
	if (s->what == WHILE) s->a = in_a_hundred(30) ? new_node(AND_THEN, TRUTH, enough, truth(1)) : enough;
	if (s->what == WHILE && s->a->b && s->a->b->known) s->a = enough;
	loops[loop_count++] = s;
	s->body = some_statements(depth - 1);
	loop_count--;
	more->a = new_node(PLUS, INTEGER, named(v), known(INTEGER, 1));
	if (s->what == LOOP) {
		more->next = new_statement(EXIT, enough);
		more->next->loop = s;
	}
	statement *last = s->body;
	while (last->next) last = last->next;
	last->next = more;
	forget(from);
	return around;
}

static statement *one_statement(int depth)
{
	const int how = pick(100), base = any_base();
	variable *v = find_variable(base, true);
	statement *s;
	budget--;
	if (how < 25 && v) {
		s = new_statement(ASSIGN, value_for(v->type, 3));
		s->is = v;
	} else if (how < 45) {
		s = new_statement(PRINT, NULL);
		for (int n = 1 + pick(3); n > 0; n--) {
			node *x = settled(value(any_base(), 2));
			x->next = s->list;
			s->list = x;
		}
	} else if (how < 50) {
		s = new_statement(TAP, settled(value(SIDE, 2)));
	} else if (how < 55) {
		s = new_statement(WAIT, value_for(NATURAL, 1));
	} else if (how < 67 && depth > 0) {
		s = new_statement(CHOOSE, truth(3));
		s->body = some_statements(depth - 1);
		if (in_a_hundred(60)) s->other = in_a_hundred(40) ? one_statement(depth - 1) : some_statements(depth - 1);
	} else if (how < 75 && depth > 0) {
		s = new_statement(CASE, NULL);
		make_case(s, depth);
	} else if (how < 82 && depth > 0) {
		s = new_statement(COUNT, NULL);
		s->name = in_a_hundred(40) ? ++name_count : 0;
		make_count(s, depth);
	} else if (how < 87 && depth > 0) {
		s = make_loop(depth);
	} else if (how < 91 && depth > 0) {
		s = new_statement(BLOCK, NULL);
		s->name = in_a_hundred(20) ? ++name_count : 0;
		make_block(s, depth - 1, 1 + pick(3));
	} else if (how < 96 && loop_count) {
		s = new_statement(EXIT, in_a_hundred(80) ? truth(2) : NULL);
		s->loop = loops[in_a_hundred(50) ? loop_count - 1 : pick(loop_count)];
		if (!s->loop->name && s->loop != loops[loop_count - 1]) s->loop = loops[loop_count - 1];
	} else if (how == 97 && depth < 3) {
		s = new_statement(RETURN, NULL);
	} else if (how == 98 && depth < 3) {
		s = new_statement(RAISE, NULL);
		s->type = pick(4);
	} else {
		s = new_statement(NOTHING, NULL);
	}
	return s;
}

static statement *some_statements(int depth)
{
	statement *first = NULL, **end = &first;
	for (int n = 1 + pick(4); n > 0 && (budget > 0 || !first); n--) {
		*end = one_statement(depth);
		end = &(*end)->next;
	}
	return first;
}

/* ---- writing it down ---- */

static size_t written, line_from;
static int mistake, value_count;       /* the value with this number gets another type, or none if it is -1, and so many are written */

static void put(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	if (written < sizeof out->text) written += (size_t)vsnprintf(out->text + written, sizeof out->text - written, format, args);
	va_end(args);
}

/* Capitals don't matter in Ada, and neither do blanks. */
static void word(const char *w)
{
	const int how = pick(30);
	for (; *w; w++) put("%c", how == 0 ? toupper((unsigned char)*w) : how == 1 ? tolower((unsigned char)*w) : *w);
}

static void blank(void)
{
	const int how = pick(60);
	put("%s", how == 0 ? "\n" : how == 1 ? "  " : how == 2 ? " -- and so \"on\n" : how == 3 ? "\t" : " ");
}

/* What binds tighter has a higher one: 4.5 */
enum { LOGIC = 1, RELATION, SUM, TERM, FACTOR, PRIMARY };

static int binds(const node *n)
{
	switch (n->kind) {
	case AND: case OR: case XOR: case AND_THEN: case OR_ELSE: return LOGIC;
	case EQUAL: case NOT_EQUAL: case LESS: case LESS_EQUAL: case GREATER: case GREATER_EQUAL: case IN: case NOT_IN: return RELATION;
	case PLUS: case MINUS: case NEGATE: return SUM;
	case TIMES: case OVER: case REM: case MOD: return TERM;
	case ABSOLUTE: case NOT: case POWER: return FACTOR;
	default: return PRIMARY;
	}
}

static void write_value(const node *n, int tight);

/* Ada takes no number for one of these, and none of them for a number or for another. */
static void write_another(int base)
{
	int other;
	do other = (const int[]){ INTEGER, SIDE, WAY, TRUTH }[pick(4)]; while (other == base || (counts(other) && counts(base)));
	put(counts(other) ? "(%s)" : "(%s'Last)", counts(other) ? "3" : types[other].name);
	out->from = line_from;
}

static void write_two(const node *n, const char *sign, int left, int right)
{
	write_value(n->a, left);
	blank();
	word(sign);
	blank();
	write_value(n->b, right);
}

/* Something with its value in brackets. An `if` needs no more of them then. */
static void write_applied(const char *name, const char *behind, const node *n)
{
	word(name);
	put("%s", behind);
	if (n->kind == IF && in_a_hundred(50)) { write_value(n, 0); return; }
	put("(");
	write_value(n, LOGIC);
	put(")");
}

static void write_literal(int type, int64_t n)
{
	const bool with_type = !strcmp(types[type].names[n], "Left") || in_a_hundred(5);       /* two types have a Left */
	if (with_type) { word(types[types[type].base].name); put("'("); }
	word(types[type].names[n]);
	if (with_type) put(")");
}

static void write_choices(const node *n)
{
	for (; n; n = n->next) {
		if (n->kind == TYPE) { word(types[n->type].name); if (in_a_hundred(30)) put("'Range"); }
		else if (n->kind == RANGE) { write_value(n->a, SUM); put(" .. "); write_value(n->b, SUM); }
		else write_value(n, SUM);
		if (n->next) put(" | ");
	}
}

/* With brackets where they have to be, and at times where they don't, unless `tight` is 0 */
static void write_right_value(const node *n, int tight)
{
	static const char *const signs[] = { [PLUS] = "+", [MINUS] = "-", [TIMES] = "*", [OVER] = "/", [REM] = "rem", [MOD] = "mod", [EQUAL] = "=",
		[NOT_EQUAL] = "/=", [LESS] = "<", [LESS_EQUAL] = "<=", [GREATER] = ">", [GREATER_EQUAL] = ">=", [AND] = "and", [OR] = "or", [XOR] = "xor",
		[AND_THEN] = "and then", [OR_ELSE] = "or else" };
	const int is = binds(n);
	const bool brackets = is < tight || n->kind == IF || (tight && in_a_hundred(3));
	if (brackets) put("(");
	switch (n->kind) {
	case NUMBER:
		if (n->number >= 1000 && in_a_hundred(30)) put("%" PRId64 "_%03" PRId64, n->number / 1000, n->number % 1000);
		else put("%" PRId64, n->number);
		break;
	case LITERAL: write_literal(n->type, n->number); break;
	case VARIABLE: word(n->is->name); break;
	case ACROSS: word("Across"); break;
	case HEIGHT: word(in_a_hundred(20) ? "Whaley.Height" : "Height"); break;
	case COINS: word("Coins"); break;
	case FIRST: case LAST: word(types[n->type].name); word(n->kind == FIRST ? "'First" : "'Last"); break;
	case PLUS: case MINUS: write_two(n, signs[n->kind], SUM, TERM); break;
	case TIMES: case OVER: case REM: case MOD: write_two(n, signs[n->kind], TERM, FACTOR); break;
	case NEGATE: put("-"); write_value(n->a, TERM); break;
	case ABSOLUTE: word("abs"); blank(); write_value(n->a, PRIMARY); break;
	case NOT: word("not"); blank(); write_value(n->a, PRIMARY); break;
	case POWER: write_two(n, "**", PRIMARY, PRIMARY); break;
	case AND: case OR: case XOR: case AND_THEN: case OR_ELSE: write_two(n, signs[n->kind], n->a->kind == n->kind ? LOGIC : RELATION, RELATION); break;
	case IN: case NOT_IN:
		write_value(n->a, SUM);
		put("%s", n->kind == IN ? " in " : " not in ");
		write_choices(n->b);
		break;
	case IF:
		for (;; n = n->c) {
			word("if ");
			write_value(n->a, LOGIC);
			word(" then ");
			write_value(n->b, LOGIC);
			if (!n->c) break;
			if (n->c->kind == IF && in_a_hundred(70)) { put(" els"); continue; }
			word(" else ");
			write_value(n->c, LOGIC);
			break;
		}
		break;
	case SUCC: write_applied(types[n->type].name, "'Succ ", n->a); break;
	case PRED: write_applied(types[n->type].name, "'Pred ", n->a); break;
	case VAL: write_applied(types[n->type].name, "'Val ", n->a); break;
	case POS: write_applied(types[n->a->type].name, "'Pos ", n->a); break;
	case CONVERTED: write_applied(types[n->type].name, " ", n->a); break;
	case QUALIFIED: write_applied(types[n->type].name, "'", n->a); break;
	default:                                                                       /* a comparison */
		write_two(n, signs[n->kind], SUM, SUM);
	}
	if (brackets) put(")");
}

static void write_value(const node *n, int tight)
{
	if (value_count++ == mistake) write_another(types[n->type].base);
	else write_right_value(n, tight);
}

static void line(int indent)
{
	if (out->from && !out->to) out->to = written;
	line_from = written;
	put("\n%*s", indent * 3, "");
}

static void write_statements(const statement *s, int indent);

static void write_declarations(const statement *d, int indent)
{
	for (; d; d = d->next) {
		line(indent);
		word(d->is->name);
		put(d->type ? " : constant %s" : " : %s", types[d->is->type].name);
		if (d->a) { put(" := "); write_value(d->a, LOGIC); }
		put(";");
	}
}

static void write_loop(const statement *s, int indent)
{
	if (s->name) put("L%d : ", s->name);
	if (s->what == WHILE) {
		put("while ");
		write_value(s->a, LOGIC);
		blank();
	} else if (s->what == COUNT) {
		put("for %s in %s", s->is->name, s->down ? "reverse " : "");
		if (s->type >= 0 && types[s->type].names) put(in_a_hundred(50) ? "%s" : "%s'Range", types[s->type].name);
		else {
			if (s->type >= 0) put("%s range ", types[s->type].name);
			write_value(s->a, SUM);
			put(" .. ");
			write_value(s->b, SUM);
		}
		blank();
	}
	put("loop");
	write_statements(s->body, indent + 1);
	line(indent);
	put("end loop");
	if (s->name) put(" L%d", s->name);
	put(";");
}

static void write_statement(const statement *s, int indent)
{
	line(indent);
	switch (s->what) {
	case NOTHING: put("null;"); break;
	case ASSIGN: word(s->is->name); put(" := "); write_value(s->a, LOGIC); put(";"); break;
	case PRINT:
		word("Put_Line");
		put(" (");
		for (const node *v = s->list; v; v = v->next) {
			put("\"<\" & ");
			word(types[v->type].name);
			word("'Image ");
			put("(");
			write_value(v, LOGIC);
			put(")%s", v->next ? " & " : "");
		}
		put(");");
		break;
	case TAP: write_applied("Tap", " ", s->a); put(";"); break;
	case WAIT: write_applied("Whaley.Wait", " ", s->a); put(";"); break;
	case CHOOSE:
		for (;; s = s->other) {
			word("if ");
			write_value(s->a, LOGIC);
			put(" then");
			write_statements(s->body, indent + 1);
			if (!s->other) break;
			line(indent);
			if (s->other->what == CHOOSE && !s->other->next && in_a_hundred(80)) { put("els"); continue; }
			put("else");
			write_statements(s->other, indent + 1);
			break;
		}
		line(indent);
		put("end if;");
		break;
	case CASE:
		put("case ");
		/* In brackets it would be about all that the type counts at all: 5.4 (7 to 9). And with "when others" alone any type is good. */
		write_right_value(s->a, 0);
		put(" is");
		for (const statement *when = s->body; when; when = when->next) {
			line(indent + 1);
			put("when ");
			if (when->list) write_choices(when->list);
			else put("others");
			put(" =>");
			write_statements(when->body, indent + 2);
		}
		line(indent);
		put("end case;");
		break;
	case COUNT: case LOOP: case WHILE: write_loop(s, indent); break;
	case BLOCK:
		if (s->name) put("B%d : ", s->name);
		put("declare");
		write_declarations(s->other, indent + 1);
		line(indent);
		put("begin");
		write_statements(s->body, indent + 1);
		line(indent);
		put("end");
		if (s->name) put(" B%d", s->name);
		put(";");
		break;
	case EXIT:
		word("exit");
		if (s->loop->name) put(" L%d", s->loop->name);
		if (s->a) { put(" when "); write_value(s->a, LOGIC); }
		put(";");
		break;
	case RETURN: put("return;"); break;
	case RAISE: put("raise %s;", (const char *const[]){ "Constraint_Error", "Program_Error", "Storage_Error", "Burnt" }[s->type]); break;
	}
}

static void write_statements(const statement *s, int indent)
{
	for (; s; s = s->next) write_statement(s, indent);
}

/* ---- */

static void write_program(const statement *itself, int with_mistake)
{
	written = out->from = out->to = 0;
	mistake = with_mistake;
	value_count = 0;
	put("with Whaley, Ada.Text_IO;\nuse Whaley, Ada.Text_IO;\n\nprocedure Made_Up is");
	for (int i = 0; i < TYPES; i++) if (types[i].declared) put("\n   %s", types[i].declared);
	write_declarations(itself->other, 1);
	line(0);
	put("begin");
	write_statements(itself->body, 1);
	line(0);
	put("end Made_Up;\n");
}

static void make(unsigned from, made_up_program *program, bool with_mistake)
{
	statement itself = { .what = BLOCK };
	seed = from * 2654435761u + 1;
	out = program;
	said = 0;
	budget = 5 + pick(40);
	name_count = seen_count = loop_count = 0;
	*program->text = *program->does = 0;
	make_block(&itself, 3, 1 + pick(8));

	const uint32_t here = seed;
	write_program(&itself, -1);
	if (with_mistake) {
		const int number = pick(value_count);
		seed = here;                                   /* up to the mistake it is the same program again */
		write_program(&itself, number);
	}

	patience = 20000;
	raised = NULL;
	const way_out way = act(&itself);
	program->ends = way == WAITS_TOO_LONG || said >= sizeof program->does ? NULL : way == RAISES ? raised : "done";
	program->value_count = 0;
	for (const statement *d = itself.other; d; d = d->next) {
		if (d->is->known || program->value_count == (int)(sizeof program->values / sizeof *program->values)) continue;
		made_up_value *v = &program->values[program->value_count++];
		strcpy(v->name, d->is->name);
		v->value = d->is->value;
	}
	while (made_count > 0) free(made[--made_count]);
}

void make_up_ada(unsigned from, made_up_program *program) { make(from, program, false); }
void make_up_a_mistake(unsigned from, made_up_program *program) { make(from, program, true); }

/* ---- programs that are damaged ---- */

static size_t one_of(unsigned *seed, size_t n)
{
	*seed = *seed * 1103515245u + 12345u;
	return (*seed >> 8 & 0xffffff) % n;
}

void damage_ada(char *text, unsigned *seed)
{
	static const char *const pieces[] = {
		";", ":", ",", ".", "'", "(", ")", ":=", "=>", "..", "=", "/=", "<", ">", "+", "-", "*", "/", "**", "&", "|", "\"", "\n", " ", "--", "0", "1", "9_9",
		" begin ", " end ", " if ", " then ", " else ", " elsif ", " end if; ", " case ", " is ", " when ", " others ", " loop ", " end loop; ",
		" for ", " in ", " reverse ", " while ", " exit ", " return; ", " null; ", " declare ", " not ", " and ", " or ", " raise ", " range ",
		" type ", " subtype ", " constant ", " Integer ", " Natural ", " Side ", " Left ", " Height ", " Tap ", "'Image", "'Range", "'Pos", " A ", " V1 ", " <<", "ü",
	};
	size_t n = strlen(text);
	for (size_t more = 1 + one_of(seed, 3); more > 0 && n > 0; more--) {
		const size_t at = one_of(seed, n), much = one_of(seed, n - at < 12 ? n - at + 1 : 12);
		const char *piece = pieces[one_of(seed, sizeof pieces / sizeof *pieces)];
		const size_t adds = one_of(seed, 3) ? strlen(piece) : 0, leaves_out = one_of(seed, 3) ? 0 : much;
		memmove(text + at + adds, text + at + leaves_out, n - at - leaves_out + 1);
		memcpy(text + at, piece, adds);
		n = n + adds - leaves_out;
	}
}
