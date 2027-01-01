/*
 * The translator, last step: writes the cards for a tree that has been checked (see ada_tree.h).
 *
 * A variable is a place on the stack, counted from the bottom, and is there from its declaration to the end of what it is declared in. So
 * at every card it is known how high the stack is and what is on it. It is also known who gets there. A card that nobody gets to is left
 * out, as the machine doesn't take it, and a variable that may have no value yet when somebody reads it is a mistake.
 */
#include "ada_tree.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct { const char *takes, *leaves; bool follows; } kinds[] = {
#define CARD(name, written, takes, leaves, follows) { takes, leaves, follows },
#include "cards.h"
};

/* A place that cards can go to. What is on the stack there is the same for all who get there. */
typedef struct {
	const char *name;              /* and the line of the program make its name in the cards */
	int line;
	int card;                      /* the one that is there */
	int number;                    /* among those that have the same name */
	bool used;
	int height, variable;
	uint64_t empty, taken;         /* which variables may have no value there, and which there are at all */
} label;

typedef struct {
	engine_kind kind;
	bool truth, capitals;          /* the literal is a truth, and the text is in capital letters */
	int64_t first, second;
	const char *text;
	int to;                        /* a label, or -1 */
	int said;                      /* the line of the program that is beside it, or 0 */
	ada_origin origin;
} card;

typedef struct {
	translator *t;
	card *cards;
	label *labels;
	ada_variable *variables;
	int card_count, card_room, label_count, label_room, variable_count;
	/* before the next card: */
	bool reached;                  /* somebody gets here */
	int height;                    /* so many things are on the stack, */
	int variable;                  /* and this is the last variable on it, or -1 */
	uint64_t empty, taken;         /* a bit for each variable that may have no value yet, and for each that has begun without one */
	const word *at;                /* what the next card is for */
	int line, said;                /* the line of the program that it is for, and the last one that is beside a card */
	int end;                       /* the label at the end of the program */
	card none;                     /* what is written on this one doesn't matter */
} punch;

/* ---- cards and places ---- */

/* Room for one more in an array that is twice as large each time */
static void *more_room(punch *p, void *array, int count, int *room, size_t size)
{
	if (count < *room) return array;
	void *larger = realloc(array, size * (size_t)(*room * 2 + 64));
	if (!larger) {
		ada_complain(p->t, p->at, "There isn't enough memory for so many cards.");
		return NULL;
	}
	*room = *room * 2 + 64;
	return larger;
}

/* The next card. If nobody gets here, it is one that doesn't count. */
static card *put(punch *p, engine_kind kind)
{
	if (p->t->failed) p->reached = false;                                          /* after a complaint nobody gets anywhere */
	card *cards = p->reached ? more_room(p, p->cards, p->card_count, &p->card_room, sizeof *cards) : NULL;
	if (!cards) return &p->none;
	p->cards = cards;
	card *c = &cards[p->card_count++];
	*c = (card){ .kind = kind, .to = -1, .origin = { { p->at->line, p->at->column, p->at->length }, p->variable } };
	if (p->line != p->said) c->said = p->said = p->line;
	p->height += (int)strlen(kinds[kind].leaves) - (int)strlen(kinds[kind].takes);
	p->reached = kinds[kind].follows;
	return c;
}

static void put_literal(punch *p, int64_t value, bool truth)
{
	card *c = put(p, CARD_LOAD_LITERAL);
	c->first = value;
	c->truth = truth;
}

static void put_place(punch *p, engine_kind kind, int slot) { put(p, kind)->first = slot; }

/* What a package has: a card of its own, or one that has the number of what the game brings along. A truth comes from there as 0 or 1. */
static void put_thing(punch *p, const entity *e)
{
	put(p, e->card)->first = e->value;
	if (e->card != CARD_ASK || e->subtype.type->kind != TYPE_TRUTH) return;
	put_literal(p, 0, false);
	put(p, CARD_NOT_EQUALS_INTEGER);
}

static void put_range(punch *p, engine_kind kind, int64_t low, int64_t high)
{
	card *c = put(p, kind);
	c->first = low;
	c->second = high;
}

static int new_label(punch *p, const char *name, int line)
{
	label *labels = more_room(p, p->labels, p->label_count, &p->label_room, sizeof *labels);
	if (!labels) return 0;
	p->labels = labels;
	labels[p->label_count] = (label){ .name = name, .line = line, .card = -1, .height = p->height, .variable = p->variable, .taken = p->taken };
	return p->label_count++;
}

/* A card that goes to a place, and brings there what is on the stack */
static void go(punch *p, engine_kind kind, int to)
{
	const bool reached = p->reached;
	put(p, kind)->to = to;
	if (!reached || p->t->failed) return;
	label *l = &p->labels[to];
	l->used = true;
	l->height = p->height;
	l->variable = p->variable;
	l->empty |= p->empty & l->taken;
}

/* This place is here. Who goes there comes together with whoever comes from above. */
static void place(punch *p, int here)
{
	label *l = &p->labels[here];
	l->card = p->card_count;
	if (!l->used) return;
	p->empty = (p->reached ? p->empty : 0) | l->empty;
	p->reached = true;
	p->height = l->height;
	p->variable = l->variable;
}

/* Takes things off the stack until it is so high. */
static void pop_to(punch *p, int height)
{
	while (p->reached && p->height > height) {
		put(p, CARD_POP_STACK);
		while (p->variable >= 0 && p->variables[p->variable].slot >= p->height) p->variable = p->variables[p->variable].before;
	}
}

/* From here on the cards are for this word, and its line is what they do. */
static void begin_line(punch *p, const word *at)
{
	p->at = at;
	p->line = at->line;
}

/* ---- values ---- */

static void value(punch *p, const tree *n);
static void jump(punch *p, const tree *n, bool when, int to);

static uint64_t bit(int late) { return late < 0 ? 0 : (uint64_t)1 << late; }
static bool is_truth(const tree *n) { return n->type->kind == TYPE_TRUTH; }
static const word *word_of(const tree *n) { return n->name && (n->kind == TREE_SELECTED || n->kind == TREE_ATTRIBUTE) ? n->name : n->at; }

/* Where a value can be outside of a range, the machine looks. */
static void check(punch *p, const tree *n, int64_t low, int64_t high)
{
	if (n->low >= low && n->high <= high) return;
	p->at = word_of(n);
	put_range(p, CARD_CHECK_RANGE, low, high);
}

static void load(punch *p, const entity *e)
{
	if (p->reached && (p->empty & bit(e->late))) ada_complain(p->t, p->at, "%.70s may not have a value here yet.", e->name);
	put_place(p, CARD_LOAD_VALUE, e->slot);
}

/* The same as value(), but a truth is a number, too: 0 is False, and 1 is True. The counter of a loop is always one. */
static void number(punch *p, const tree *n)
{
	while (n->kind == TREE_PAREN) n = n->a;
	p->at = word_of(n);
	if (n->known) put_literal(p, n->value, false);
	else if (!is_truth(n)) value(p, n);
	else if (n->is && n->is->kind == IS_COUNTER) load(p, n->is);
	else {
		const int no = new_label(p, "no", n->at->line), done = new_label(p, "done", n->at->line);
		jump(p, n, false, no);
		put_literal(p, 1, false);
		go(p, CARD_BRANCH, done);
		place(p, no);
		put_literal(p, 0, false);
		place(p, done);
	}
}

static void to_truth(punch *p, const tree *n)
{
	if (!is_truth(n)) return;
	put_literal(p, 1, false);
	put(p, CARD_EQUALS_INTEGER);
}

/* Whether what is on the stack at `slot` is in a range, or is this value */
static void test(punch *p, const tree *n, int slot)
{
	const word *at = p->at;
	if (n->known && n->low > n->high) { put_literal(p, false, true); return; }
	put_place(p, CARD_LOAD_VALUE, slot);
	if (n->known && n->low == n->high) {
		put_literal(p, n->low, false);
		put(p, CARD_EQUALS_INTEGER);
	} else if (n->known) {
		put_range(p, CARD_IN_INTEGER, n->low, n->high);
	} else if (n->kind == TREE_RANGE) {
		number(p, n->a);
		p->at = at;
		put(p, CARD_GREATER_THAN_OR_EQUALS_INTEGER);
		put_place(p, CARD_LOAD_VALUE, slot);
		number(p, n->b);
		p->at = at;
		put(p, CARD_LESS_THAN_OR_EQUALS_INTEGER);
		put(p, CARD_AND);
	} else {
		number(p, n);
		p->at = at;
		put(p, CARD_EQUALS_INTEGER);
	}
}

/* a in b | c | ... : as with `or else`, the first that is right is enough. 4.5.2 */
static void membership(punch *p, const tree *n)
{
	const tree *c = n->b;
	number(p, n->a);
	p->at = n->at;
	if (!c->next && c->known && c->low <= c->high) {
		put_range(p, CARD_IN_INTEGER, c->low, c->high);
	} else {
		const int slot = p->height - 1, yes = new_label(p, "yes", n->at->line), done = new_label(p, "done", n->at->line);
		for (; c->next; c = c->next) {
			test(p, c, slot);
			go(p, CARD_BRANCH_IF_TRUE, yes);
		}
		test(p, c, slot);
		if (n->b->next) {
			go(p, CARD_BRANCH, done);
			place(p, yes);
			put_literal(p, true, true);
			place(p, done);
		}
		put(p, CARD_SWAP);
		put(p, CARD_POP_STACK);
	}
	if (n->flag) put(p, CARD_NOT);
}

static engine_kind operator_card(word_kind kind)
{
	switch (kind) {
	case SIGN_PLUS: return CARD_ADD_INTEGER;
	case SIGN_MINUS: return CARD_SUBTRACT_INTEGER;
	case SIGN_TIMES: return CARD_MULTIPLY_INTEGER;
	case SIGN_OVER: return CARD_DIVIDE_INTEGER;
	case WORD_rem: return CARD_REM_INTEGER;
	case WORD_mod: return CARD_MOD_INTEGER;
	case SIGN_EQUAL: return CARD_EQUALS_INTEGER;
	case SIGN_NOT_EQUAL: return CARD_NOT_EQUALS_INTEGER;
	case SIGN_LESS: return CARD_LESS_THAN_INTEGER;
	case SIGN_LESS_EQUAL: return CARD_LESS_THAN_OR_EQUALS_INTEGER;
	case SIGN_GREATER: return CARD_GREATER_THAN_INTEGER;
	case SIGN_GREATER_EQUAL: return CARD_GREATER_THAN_OR_EQUALS_INTEGER;
	case WORD_and: return CARD_AND;
	case WORD_or: return CARD_OR;
	default: return CARD_XOR;
	}
}

/* The machine compares numbers. For truths these are the same: x = y is not (x xor y), and x < y is not x and y. */
static void compare_truths(punch *p, const tree *n)
{
	const word_kind is = n->at->kind;
	const bool equal = is == SIGN_EQUAL || is == SIGN_NOT_EQUAL, less = is == SIGN_LESS || is == SIGN_LESS_EQUAL;
	value(p, n->a);
	p->at = n->at;
	if (less) put(p, CARD_NOT);
	value(p, n->b);
	p->at = n->at;
	if (!equal && !less) put(p, CARD_NOT);
	put(p, equal ? CARD_XOR : is == SIGN_LESS || is == SIGN_GREATER ? CARD_AND : CARD_OR);
	if (is == SIGN_EQUAL) put(p, CARD_NOT);
}

static void unary(punch *p, const tree *n)
{
	value(p, n->a);
	p->at = n->at;
	if (n->at->kind == WORD_not) put(p, CARD_NOT);
	else if (n->at->kind == WORD_abs) put(p, CARD_ABS_INTEGER);
	else if (n->at->kind == SIGN_MINUS) put(p, CARD_NEGATE_INTEGER);
}

/* 'Pos is the number itself, and 'Val is what has this number. The other two are the next one and the one before. */
static void attribute(punch *p, const tree *n)
{
	const ada_type *type = n->type;
	const bool next = ada_same(n->name->text, "Succ"), last = ada_same(n->name->text, "Pred");
	number(p, n->c);
	p->at = n->name;
	if (next) put(p, CARD_INCREMENT);
	if (last) put(p, CARD_DECREMENT);
	if (type->kind == TYPE_NUMBER) return;
	const bool below = last ? n->c->low <= type->low : n->c->low < type->low, above = next ? n->c->high >= type->high : n->c->high > type->high;
	if (below || above) put_range(p, CARD_CHECK_RANGE, type->low, type->high);
	to_truth(p, n);
}

/* if a then b else c, and a and then b, and a or else b */
static void choice(punch *p, const tree *n)
{
	const bool chooses = n->kind == TREE_CHOICE, stops = !chooses && n->at->kind == WORD_or;
	const int other = new_label(p, chooses ? "else" : stops ? "yes" : "no", n->at->line), done = new_label(p, "done", n->at->line);
	jump(p, n->a, stops, other);
	value(p, n->b);
	go(p, CARD_BRANCH, done);
	place(p, other);
	if (chooses && n->c) value(p, n->c);
	else put_literal(p, chooses || stops, true);
	place(p, done);
}

/* Leaves a value on the stack: a truth, or a number for any other. */
static void value(punch *p, const tree *n)
{
	p->at = word_of(n);
	if (n->known) {
		put_literal(p, n->value, is_truth(n));
		return;
	}
	switch (n->kind) {
	case TREE_NAME: case TREE_SELECTED:
		if (n->is->kind == IS_FUNCTION) { put_thing(p, n->is); break; }
		load(p, n->is);
		if (n->is->kind == IS_COUNTER) to_truth(p, n);
		break;
	case TREE_PAREN: value(p, n->a); break;
	case TREE_UNARY: unary(p, n); break;
	case TREE_BINARY:
		if (is_truth(n->a) && n->at->kind != WORD_and && n->at->kind != WORD_or && n->at->kind != WORD_xor) { compare_truths(p, n); break; }
		value(p, n->a);
		value(p, n->b);
		p->at = n->at;
		put(p, operator_card(n->at->kind));
		break;
	case TREE_SHORT: case TREE_CHOICE: choice(p, n); break;
	case TREE_IN: membership(p, n); break;
	case TREE_APPLY: case TREE_QUALIFIED:
		value(p, n->c);
		check(p, n->c, n->nominal->low, n->nominal->high);
		break;
	case TREE_ATTRIBUTE: attribute(p, n); break;
	default: break;
	}
}

/* Goes to a place if a condition is `when`, and on if it isn't. */
static void jump(punch *p, const tree *n, bool when, int to)
{
	const bool stops = n->at->kind == WORD_or;                                     /* `or else` is over when a is True, and `and then` when it is False */
	int on;
	p->at = n->at;
	if (n->known) {
		if (!n->value == !when) go(p, CARD_BRANCH, to);
	} else if (n->kind == TREE_PAREN) {
		jump(p, n->a, when, to);
	} else if (n->kind == TREE_APPLY || n->kind == TREE_QUALIFIED) {               /* Boolean has no range that somebody would have to look after */
		jump(p, n->c, when, to);
	} else if (n->kind == TREE_UNARY) {
		jump(p, n->a, !when, to);
	} else if (n->kind == TREE_SHORT && stops == when) {
		jump(p, n->a, when, to);
		jump(p, n->b, when, to);
	} else if (n->kind == TREE_SHORT) {
		on = new_label(p, stops ? "yes" : "no", n->at->line);
		jump(p, n->a, stops, on);
		jump(p, n->b, when, to);
		place(p, on);
	} else {
		value(p, n);
		go(p, when ? CARD_BRANCH_IF_TRUE : CARD_BRANCH_IF_FALSE, to);
	}
}

/* ---- texts ---- */

/* What is printed is only printed when all of it is there. So its values are found first, the last one before the others, and then each is
 * on top when it is its turn. */
static void load_values(punch *p, const tree *n)
{
	while (n->kind == TREE_PAREN) n = n->a;
	if (n->kind == TREE_BINARY) {
		load_values(p, n->b);
		load_values(p, n->a);
	} else if (n->kind == TREE_ATTRIBUTE && !(n->c->known && n->c->type->values)) {
		number(p, n->c);
		check(p, n->c, n->c->type->low, n->c->type->high);
	}
}

/* The name of a value is in capital letters: 4.10 (12) */
static void put_name(punch *p, const ada_type *type, int64_t value)
{
	card *c = put(p, CARD_PUT_TEXT);
	c->text = type->values[value];
	c->capitals = true;
}

/* The name of what is on top: one after the other is tried, but for the last one. */
static void put_image(punch *p, const tree *n)
{
	const int slot = p->height - 1, done = new_label(p, "done", n->at->line);
	if (n->known) { put_name(p, n->type, n->value); return; }
	for (int64_t i = n->low; i < n->high; i++) {
		const int next = new_label(p, "not", n->at->line);
		put_place(p, CARD_LOAD_VALUE, slot);
		put_literal(p, i, false);
		put(p, CARD_EQUALS_INTEGER);
		go(p, CARD_BRANCH_IF_FALSE, next);
		put_name(p, n->type, i);
		go(p, CARD_BRANCH, done);
		place(p, next);
	}
	put_name(p, n->type, n->high);
	place(p, done);
	put(p, CARD_POP_STACK);
}

static void put_all(punch *p, const tree *n)
{
	while (n->kind == TREE_PAREN) n = n->a;
	p->at = word_of(n);
	if (n->kind == TREE_BINARY) {
		put_all(p, n->a);
		put_all(p, n->b);
	} else if (n->kind == TREE_TEXT) {
		if (*n->at->text) put(p, CARD_PUT_TEXT)->text = n->at->text;
	} else if (n->c->type->values) {
		put_image(p, n->c);
	} else {
		put(p, CARD_PUT_INTEGER);
	}
}

/* ---- declarations ---- */

/* What is on top of the stack has this name from now on. */
static void name_top(punch *p, entity *e, bool has_value)
{
	int late = -1;
	e->slot = p->height - 1;
	if (!has_value) {
		for (late = 0; late < 64 && (p->taken & bit(late)); late++) { }
		if (late == 64) { ada_complain(p->t, p->at, "More than 64 variables are without a value here. That is too many for the translator."); return; }
		p->taken |= bit(late);
		p->empty |= bit(late);
	}
	e->late = late;
	const ada_type *type = e->subtype.type;
	const bool has_names = type->values && (type->kind != TYPE_TRUTH || e->kind == IS_COUNTER);
	p->variables[p->variable_count] = (ada_variable){ e->name, e->slot, p->variable, late, has_names ? type->values : NULL, has_names ? (int)type->high + 1 : 0 };
	p->variable = p->variable_count++;
}

/* A number, and a constant that is known, is nowhere on the stack. Each of several names gets a value of its own: 3.3.1 (7) */
static void declarations(punch *p, tree *n)
{
	for (; n && !p->t->failed; n = n->next) {
		if (n->kind != TREE_OBJECT) continue;
		for (tree *name = n->a; name; name = name->next) {
			entity *e = name->is;
			if (e->known) continue;
			begin_line(p, name->at);
			if (n->c) {
				value(p, n->c);
				check(p, n->c, e->subtype.low, e->subtype.high);
			} else {
				put_literal(p, 0, e->subtype.type->kind == TYPE_TRUTH);
			}
			p->at = name->at;
			name_top(p, e, n->c);
		}
	}
}

/* ---- statements ---- */

static void statements(punch *p, tree *n);

static void call(punch *p, const tree *n)
{
	const tree *who = n->a->kind == TREE_APPLY ? n->a->a : n->a;
	const entity *e = who->is;
	if (e->takes && e->subtype.type) {
		value(p, n->b);
		check(p, n->b, e->subtype.low, e->subtype.high);
	} else if (e->takes) {
		load_values(p, n->b);
		put_all(p, n->b);
	} else if (e->card == CARD_TELL) {
		put_literal(p, 0, false);                                                  /* it takes nothing, and the card takes a number */
	}
	p->at = word_of(who);
	if (e->card != CARD_PUT_TEXT) put_thing(p, e);
}

static void if_statement(punch *p, tree *n)
{
	const int done = new_label(p, "done", n->end->line);
	for (tree *arm = n->a; arm; arm = arm->next) {
		const bool last = !arm->next && !n->b;
		const int next = last ? done : new_label(p, arm->next ? "elsif" : "else", arm->end->line);
		begin_line(p, arm->at);
		jump(p, arm->a, false, next);
		statements(p, arm->b);
		if (last) break;
		if (arm->next) p->at = arm->end;
		else begin_line(p, arm->end);
		go(p, CARD_BRANCH, done);
		place(p, next);
	}
	statements(p, n->b);
	place(p, done);
}

/* The first choice that has a value in it. An empty range such as 5 .. 1 is none. */
static const tree *with_values(const tree *n)
{
	while (n && n->kind != TREE_OTHERS && n->low > n->high) n = n->next;
	return n;
}

/* The value stays on the stack until one of its choices is found. If it is in none of the others, it is in the last ones: that has been
 * checked. 5.4 */
static void case_statement(punch *p, tree *n)
{
	const int done = new_label(p, "done", n->end->line);
	const tree *last = NULL;
	begin_line(p, n->at);
	number(p, n->a);
	if (n->a->type->kind == TYPE_INTEGER) check(p, n->a, n->a->type->low, n->a->type->high);
	const int slot = p->height - 1;
	for (const tree *when = n->b; when; when = when->next)
		if (with_values(when->a)) last = when;
	if (!last) put(p, CARD_RAISE)->first = RAISED_CONSTRAINT_ERROR;
	for (tree *when = n->b; last; when = when->next) {
		const tree *c = with_values(when->a);
		if (!c) continue;
		begin_line(p, when->at);
		const int next = new_label(p, "when", when->end->line), here = new_label(p, "do", when->at->line);
		for (const tree *other; when != last && c; c = other) {
			other = with_values(c->next);
			test(p, c, slot);
			go(p, other ? CARD_BRANCH_IF_TRUE : CARD_BRANCH_IF_FALSE, other ? here : next);
		}
		place(p, here);
		pop_to(p, slot);
		statements(p, when->b);
		if (when == last) break;
		p->at = when->end;
		go(p, CARD_BRANCH, done);
		place(p, next);
	}
	place(p, done);
}

/* One end of the range of a loop. It is a number that the type of the counter can count, too. */
static void bound(punch *p, const tree *n, int64_t known, const ada_type *type)
{
	if (!n) { put_literal(p, known, false); return; }
	number(p, n);
	check(p, n, type->low, type->high);
}

/* On the stack is where the loop ends, and on top of that is its counter. 5.5 */
static void counting_loop(punch *p, tree *n)
{
	const tree *range = n->b->kind == TREE_SUBTYPE ? n->b->b : n->b;
	const bool has_ends = range->kind == TREE_RANGE, down = n->flag, once = range->known && range->low <= range->high;
	const tree *ends[] = { has_ends ? range->a : NULL, has_ends ? range->b : NULL };
	const int64_t numbers[] = { range->low, range->high };
	entity *counter = n->a->is;
	const ada_type *type = counter->subtype.type;
	const int height = p->height;
	bound(p, ends[!down], numbers[!down], type);
	bound(p, ends[down], numbers[down], type);
	p->at = n->a->at;
	name_top(p, counter, true);
	const int top = new_label(p, "loop", n->at->line), done = new_label(p, "done", n->end->line);
	n->value = done;
	place(p, top);
	go(p, down ? CARD_BRANCH_LESS_THAN : CARD_BRANCH_GREATER_THAN, done);
	if (once) p->labels[done].empty = 0;                                           /* nobody goes from here to the end the first time */
	statements(p, n->c);
	begin_line(p, n->end);
	if (once && p->reached) p->labels[done].empty |= p->empty & p->labels[done].taken;
	if (down ? range->low == INT64_MIN : range->high == INT64_MAX) {               /* there is no number after the last */
		put_place(p, CARD_LOAD_VALUE, height);
		put_place(p, CARD_LOAD_VALUE, height + 1);
		put(p, CARD_EQUALS_INTEGER);
		go(p, CARD_BRANCH_IF_TRUE, done);
	}
	put(p, down ? CARD_DECREMENT : CARD_INCREMENT);
	go(p, CARD_BRANCH, top);
	place(p, done);
	pop_to(p, height);
}

static void loop(punch *p, tree *n)
{
	begin_line(p, n->at);
	if (n->at->kind == WORD_for) { counting_loop(p, n); return; }
	const int top = new_label(p, "loop", n->at->line), done = new_label(p, "done", n->end->line);
	n->value = done;
	place(p, top);
	if (n->a) jump(p, n->a, false, done);
	statements(p, n->c);
	begin_line(p, n->end);
	go(p, CARD_BRANCH, top);
	place(p, done);
}

/* Goes to a place around this one, where less is on the stack. */
static void leave_for(punch *p, int to)
{
	pop_to(p, p->labels[to].height);
	go(p, CARD_BRANCH, to);
}

/* The label of a loop that this leaves is its `value`. */
static void exit_statement(punch *p, tree *n)
{
	const int to = (int)n->to->value;
	if (!n->a) { leave_for(p, to); return; }
	if (p->height == p->labels[to].height) { jump(p, n->a, true, to); return; }
	const int on = new_label(p, "on", n->at->line);
	jump(p, n->a, false, on);
	leave_for(p, to);
	place(p, on);
}

static void block(punch *p, tree *n)
{
	const int height = p->height, variable = p->variable;
	const uint64_t taken = p->taken;
	declarations(p, n->a);
	statements(p, n->b);
	begin_line(p, n->end);
	pop_to(p, height);
	p->height = height;
	p->variable = variable;
	p->taken = taken;
	p->empty &= taken;
}

static void statement(punch *p, tree *n)
{
	begin_line(p, n->at);
	switch (n->kind) {
	case TREE_ASSIGN: {
		const entity *to = n->a->is;
		begin_line(p, n->a->at);
		value(p, n->b);
		check(p, n->b, to->subtype.low, to->subtype.high);
		p->at = n->at;
		put_place(p, CARD_STORE_VALUE, to->slot);
		p->empty &= ~bit(to->late);
		break;
	}
	case TREE_CALL: call(p, n); break;
	case TREE_IF: if_statement(p, n); break;
	case TREE_CASE: case_statement(p, n); break;
	case TREE_LOOP: loop(p, n); break;
	case TREE_BLOCK: block(p, n); break;
	case TREE_EXIT: exit_statement(p, n); break;
	case TREE_RETURN: leave_for(p, p->end); break;
	case TREE_RAISE: put(p, CARD_RAISE)->first = n->a->is->raised; break;
	default: break;
	}
}

static void statements(punch *p, tree *n)
{
	for (; n && !p->t->failed; n = n->next) statement(p, n);
}

/* ---- the cards as text ---- */

enum { WIDE = 40 };

/* The name of a place is what it is for, and the line. If there are more of them in that line, the others have a number after it. */
static void write_label(char *text, const label *l)
{
	if (l->number > 1) snprintf(text, WIDE, "%s_%d_%d", l->name, l->line, l->number);
	else snprintf(text, WIDE, "%s_%d", l->name, l->line);
}

static int by_name(const void *a, const void *b)
{
	const label *x = *(label *const *)a, *y = *(label *const *)b;
	const int names = strcmp(x->name, y->name);
	return names ? names : x->line != y->line ? (x->line > y->line) - (x->line < y->line) : (x > y) - (x < y);
}

static int by_card(const void *a, const void *b)
{
	const label *x = *(label *const *)a, *y = *(label *const *)b;
	return x->card != y->card ? (x->card > y->card) - (x->card < y->card) : (x > y) - (x < y);
}

/* The places that somebody goes to, with their numbers, in the order in which they come. The last one is NULL. */
static label **sort_labels(punch *p)
{
	label **sorted = malloc(sizeof *sorted * (size_t)(p->label_count + 1));
	size_t n = 0;
	if (!sorted) return NULL;
	for (label *l = p->labels; l < p->labels + p->label_count; l++) if (l->used) sorted[n++] = l;
	qsort(sorted, n, sizeof *sorted, by_name);
	for (size_t i = 0; i < n; i++) {
		const label *before = i ? sorted[i - 1] : NULL;
		sorted[i]->number = before && before->line == sorted[i]->line && !strcmp(before->name, sorted[i]->name) ? before->number + 1 : 1;
	}
	qsort(sorted, n, sizeof *sorted, by_card);
	sorted[n] = NULL;
	return sorted;
}

static void write_operands(pen *to, const punch *p, const card *c)
{
	char name[WIDE];
	switch (c->kind) {
	case CARD_LOAD_LITERAL:
		if (c->truth) pen_write(to, c->first ? "TRUE" : "FALSE");
		else pen_write(to, "%" PRId64, c->first);
		break;
	case CARD_LOAD_VALUE: case CARD_STORE_VALUE: case CARD_ASK: case CARD_TELL: pen_write(to, "%" PRId64, c->first); break;
	case CARD_CHECK_RANGE: case CARD_IN_INTEGER: pen_write(to, "%" PRId64 " %" PRId64, c->first, c->second); break;
	case CARD_RAISE: pen_write(to, "%s", engine_exception_name((engine_exception)c->first)); break;
	case CARD_PUT_TEXT:
		pen_write(to, "\"");
		for (const char *text = c->text; *text; text++) pen_write(to, "%c", c->capitals && *text >= 'a' && *text <= 'z' ? *text - 'a' + 'A' : *text);
		pen_write(to, "\"");
		break;
	default:
		if (c->to < 0) break;
		write_label(name, &p->labels[c->to]);
		pen_write(to, "%s", name);
	}
}

/* So far are the lines of the program in, for those that are beside a card */
static int find_indent(const punch *p, const char *const *lines)
{
	int least = INT32_MAX;
	for (int i = 0; i < p->card_count; i++) {
		const int blanks = p->cards[i].said ? (int)strspn(lines[p->cards[i].said], " \t") : INT32_MAX;
		if (blanks < least) least = blanks;
	}
	return least == INT32_MAX ? 0 : least;
}

/* A line of the program without the comment at its end */
static void write_words(pen *to, const char *line, int indent)
{
	size_t n = 0;
	bool in_text = false;
	line += indent;
	for (; line[n] && line[n] != '\n' && line[n] != '\r'; n++) {
		if (line[n] == '"') in_text = !in_text;
		if (!in_text && line[n] == '-' && line[n + 1] == '-') break;
	}
	while (n > 0 && (line[n - 1] == ' ' || line[n - 1] == '\t')) n--;
	pen_write(to, "-- %.*s", (int)n, line);
}

static ada_origin end_of(const punch *p, const tree *program)
{
	const word *at = program->end;
	return (ada_origin){ { at->line, at->column, at->length }, p->reached ? p->variable : -1 };
}

typedef struct { int labels, names, operands, indent; } columns;

/* One card in a line, with its place before it if somebody goes there. Two places with the same card take two lines. */
static int write_all(const punch *p, const tree *program, const char *const *lines, label *const *next, columns wide, pen *to, ada_origin *origins)
{
	int count = 0;
	char name[WIDE];
	for (int i = 0; i <= p->card_count; i++) {
		const card *c = i < p->card_count ? &p->cards[i] : NULL;
		const ada_origin origin = c ? c->origin : end_of(p, program);
		bool named = false;
		for (; *next && (*next)->card == i; next++) {
			if (named) {
				if (origins) origins[count] = origin;
				pen_write(to, "%s:\n", name);
				count++;
			}
			write_label(name, *next);
			named = true;
		}
		if (origins && (c || named)) origins[count] = origin;
		if (!c) {
			if (named) { pen_write(to, "%s:\n", name); count++; }
			if (origins) origins[count] = origin;
			return count;
		}
		if (named) pen_write(to, "%s:%*s", name, wide.labels - (int)strlen(name) - 1, "");
		else pen_write(to, "%*s", wide.labels, "");
		pen operands = { NULL, 0, 0 };
		write_operands(&operands, p, c);
		pen_write(to, "%s", engine_kind_name(c->kind));
		if (operands.n || c->said) pen_write(to, "%*s", wide.names - (int)strlen(engine_kind_name(c->kind)), "");
		write_operands(to, p, c);
		if (c->said) {
			pen_write(to, "%*s", (int)operands.n < wide.operands ? wide.operands - (int)operands.n : 2, "");
			write_words(to, lines[c->said], wide.indent);
		}
		pen_write(to, "\n");
		count++;
	}
	return count;
}

static columns find_columns(const punch *p, const char *const *lines)
{
	columns wide = { .indent = find_indent(p, lines) };
	char name[WIDE];
	for (const label *l = p->labels; l < p->labels + p->label_count; l++) {
		if (!l->used) continue;
		write_label(name, l);
		if ((int)strlen(name) + 2 > wide.labels) wide.labels = (int)strlen(name) + 2;
	}
	for (const card *c = p->cards; c < p->cards + p->card_count; c++) {
		const int n = (int)strlen(engine_kind_name(c->kind)) + 2;
		pen operands = { NULL, 0, 0 };
		write_operands(&operands, p, c);
		if (n > wide.names) wide.names = n;
		if ((int)operands.n + 2 > wide.operands && operands.n <= WIDE) wide.operands = (int)operands.n + 2;
	}
	return wide;
}

static bool write_text(punch *p, const tree *program, ada_translation *result)
{
	const char *source = p->t->source;
	const int count = p->t->words[p->t->word_count - 1].line;
	const char **lines = malloc(sizeof *lines * (size_t)(count + 1));
	label **places = sort_labels(p);
	pen text = { NULL, 0, 0 };
	if (lines && places) {
		lines[0] = lines[1] = source;
		for (int n = 2; n <= count; n++) lines[n] = strchr(lines[n - 1], '\n') + 1;
		const columns wide = find_columns(p, lines);
		result->count = write_all(p, program, lines, places, wide, &text, NULL);
		text.size = text.n + 1;
		text.n = 0;
		text.text = result->cards = malloc(text.size);
		result->lines = malloc(sizeof *result->lines * (size_t)(result->count + 1));
		if (result->cards && result->lines) {
			*text.text = 0;
			write_all(p, program, lines, places, wide, &text, result->lines);
		}
	}
	free(lines);
	free(places);
	return result->cards && result->lines;
}

bool ada_punch(translator *t, tree *program, ada_translation *result)
{
	punch p = { .t = t, .reached = true, .variable = -1, .at = program->at };
	p.variables = malloc(sizeof *p.variables * (size_t)(t->entity_count + 1));
	bool good = p.variables;
	if (good) {
		declarations(&p, program->b);
		p.end = new_label(&p, "end", program->end->line);
		statements(&p, program->c);
		if (!t->failed) place(&p, p.end);
		good = !t->failed && write_text(&p, program, result);
	}
	free(p.cards);
	free(p.labels);
	result->variables = p.variables;
	return good;
}
