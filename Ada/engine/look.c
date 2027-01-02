/*
 * Looking through a program before it runs (see engine.h). Idris/src/Engine/Look.idr does the same, and has to stop at the same card.
 */
#include "inside.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct { const char *written, *takes, *leaves; bool follows; } kinds[] = {
#define CARD(name, written, takes, leaves, follows) { written, takes, leaves, follows },
#include "cards.h"
#define CARD(name, written, takes, leaves, follows) { written, takes, leaves, follows },
#include "store.h"
};

enum { NOBODY = -1 };

/* What a card wants from the stack is one of the types, or as much as is known of it */
enum { ANYTHING = -1, SOME_REFERENCE = -2, SOME_CLOSURE = -3 };

/* The subprogram that is being looked through */
typedef struct {
	engine_program *program;
	engine_subprogram *in;
	int which;
	engine_complaint *wrong;
} looking;

/* ---- saying what is wrong ---- */

static bool complain(looking *l, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(l->wrong->words, sizeof l->wrong->words, format, args);
	va_end(args);
	return false;
}

typedef struct { char are[200]; } words;

/* One of them is "number", more are "numbers". */
static void write_thing(pen *to, const engine_program *p, int type, const char *more)
{
	const engine_type *is = type >= 0 ? &p->types[type] : NULL;
	if (type == NUMBER) pen_write(to, "number%s", more);
	else if (type == TRUTH) pen_write(to, "truth%s", more);
	else if (type == ANYTHING) pen_write(to, "thing%s", more);
	else if (type == SOME_REFERENCE) pen_write(to, "reference%s", more);
	else if (type == SOME_CLOSURE) pen_write(to, "closure%s", more);
	else if (is->letter == 'R') {
		pen_write(to, "reference%s to a ", more);
		write_thing(to, p, is->of, "");
	} else {
		pen_write(to, "closure%s ", more);
		write_type(to, p, type);
	}
}

/* What these are, with the top first: "a truth and two numbers" */
static words things(const engine_program *p, const int *types, int count)
{
	static const char *const so_many[] = { "", "", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve" };
	const int most = sizeof so_many / sizeof *so_many - 1;
	words text = { "nothing" };
	pen to = { text.are, sizeof text.are, 0 };
	for (int i = 0, next; i < count; i = next) {
		for (next = i + 1; next < count && next - i < most && types[next] == types[i]; next++) { }
		pen_write(&to, "%s", i == 0 ? "" : next < count ? ", " : " and ");
		if (next - i > 1) pen_write(&to, "%s ", so_many[next - i]);
		else pen_write(&to, types[i] == ANYTHING ? "some" : "a ");
		write_thing(&to, p, types[i], next - i > 1 ? "s" : "");
	}
	return text;
}

/* What is there from a layer down, but not more than so much */
static words stack(const engine_program *p, int layer, int most)
{
	int types[12] = { 0 }, n = 0;
	for (; layer && n < most && n < 12; layer = p->layers[layer].under) types[n++] = p->layers[layer].type;
	words text = things(p, types, n);
	if (layer && n < most) strncat(text.are, " and more", sizeof text.are - strlen(text.are) - 1);
	return text;
}

/* hop, or the subprogram in line 7 */
static words named(const engine_subprogram *subprogram)
{
	words text;
	if (subprogram->name) snprintf(text.are, sizeof text.are, "%s", subprogram->name);
	else snprintf(text.are, sizeof text.are, "the subprogram in line %d", subprogram->line);
	return text;
}

/* ---- finding out ---- */

/* The layer of what is so far up from the bottom, or 0 if there is nothing */
static int layer_at(const engine_program *p, int layer, int64_t up)
{
	while (p->layers[layer].height > up + 1) layer = p->layers[layer].under;
	return p->layers[layer].height == up + 1 ? layer : 0;
}

/* What a and b are on a card, and the closure that it is about */
typedef struct { int a, b, closure; } about;

/* The type of what is so far down from the top, or -1 if there is nothing */
static int type_at(const engine_program *p, int layer, int down)
{
	for (; layer && down > 0; down--) layer = p->layers[layer].under;
	return layer ? p->layers[layer].type : ANYTHING;
}

static char letter_of(const engine_program *p, int type) { return type < 0 ? 0 : p->types[type].letter; }

static int list(const engine_program *p, int layer, int *types, int n)
{
	for (; layer; layer = p->layers[layer].under) types[n++] = p->layers[layer].type;
	return n;
}

/* Takes from the stack what the card wants, and finds out what that is, as far as that isn't on the card. */
static bool take(looking *l, int at, about *is, int *layer)
{
	const engine_program *p = l->program;
	const engine_card *card = &l->in->cards[at];
	const int before = l->in->before[at];
	int wanted[MUCH + 2], n = 0, top = before;
	for (const char *t = kinds[card->kind].takes; *t; t++) {
		const int there = type_at(p, before, n);
		switch (*t) {
		case 'N': wanted[n++] = NUMBER; break;
		case 'T': wanted[n++] = TRUTH; break;
		case 'a': wanted[n++] = is->a; if (is->a == ANYTHING) is->a = there; break;
		case 'b': wanted[n++] = is->b; if (is->b == ANYTHING) is->b = there; break;
		case 'r': wanted[n++] = SOME_REFERENCE; if (letter_of(p, there) == 'R') is->a = p->types[there].of; break;
		case 'f': wanted[n++] = SOME_CLOSURE; if (letter_of(p, there) == 'F') is->closure = there; break;
		case 'c': n = list(p, p->subprograms[card->first].captures, wanted, n); break;
		case 'x': if (is->closure != ANYTHING) n = list(p, p->types[is->closure].takes, wanted, n); break;
		case 'z': n = list(p, l->in->leaves, wanted, n); break;
		}
	}
	for (int i = 0; i < n; i++, top = p->layers[top].under) {
		const int type = type_at(p, top, 0);
		if (top && (wanted[i] == type || wanted[i] == ANYTHING || (wanted[i] == SOME_REFERENCE && letter_of(p, type) == 'R')
		                              || (wanted[i] == SOME_CLOSURE && letter_of(p, type) == 'F'))) continue;
		return complain(l, "%s takes %s from the stack, and finds %s%s.", engine_kind_name(card->kind), things(p, wanted, n).are,
		                top || !before ? "" : "only ", stack(p, before, n).are);
	}
	*layer = top;
	return true;
}

/* A variable has to be there, under what the card takes, and so has something that has been captured. The card is about that then. */
static bool find(looking *l, int at, about *is, int under)
{
	const engine_program *p = l->program;
	const engine_card *card = &l->in->cards[at];
	const char *name = engine_kind_name(card->kind), *takes = kinds[card->kind].takes;
	const int captured = p->layers[l->in->captures].height;
	int layer;
	switch (*kinds[card->kind].written) {
	case 'L': is->a = card->truth ? TRUTH : NUMBER; break;
	case 'V':
		if (!(layer = layer_at(p, under, card->first)))
			return complain(l, "There is nothing at %" PRId64 " for %s. The stack is %d high%s, and begins at 0.", card->first, name,
			                p->layers[under].height, *takes ? " under what it takes" : "");
		if (is->a != ANYTHING && is->a != p->layers[layer].type)
			return complain(l, "At %" PRId64 " is %s, and %s would put %s there.", card->first, things(p, &p->layers[layer].type, 1).are, name,
			                things(p, &is->a, 1).are);
		is->a = p->layers[layer].type;
		break;
	case 'C':
		if (!(layer = layer_at(p, l->in->captures, card->first)))
			return complain(l, captured ? "There is nothing at %" PRId64 " for %s. What has been captured is from 0 to %d."
			                            : "There is nothing at %" PRId64 " for %s. Nothing has been captured here.", card->first, name, captured - 1);
		is->a = p->layers[layer].type;
		break;
	}
	return true;
}

/* Finds what is there after a card, if the card fits where it is. */
static bool after(looking *l, int at, int *layer)
{
	engine_program *p = l->program;
	const engine_card *card = &l->in->cards[at];
	const char *takes = kinds[card->kind].takes, *leaves = kinds[card->kind].leaves;
	about is = { ANYTHING, ANYTHING, ANYTHING };
	int top = 0;
	if (!types_room(p, MUCH + 2)) return complain(l, "There isn't enough memory to look through so many cards.");
	if (l->which == 0 && (*leaves == 's' || *takes == 'z'))
		return complain(l, "%s is for a subprogram, and this card is one of the program itself.", engine_kind_name(card->kind));
	if (*kinds[card->kind].written == 'F' && (card->first < 1 || card->first >= p->count))
		return complain(l, p->count > 1 ? "There is no subprogram %" PRId64 ". The first is 1, and the last %d."
		                                : "There is no subprogram %" PRId64 ", nor any other.", card->first, p->count - 1);
	if (card->kind == CARD_WRAP && (card->second < card->first || (((uint64_t)card->second - (uint64_t)card->first + 1) & ((uint64_t)card->second - (uint64_t)card->first))))
		return complain(l, "WRAP needs a range with a power of 2 of numbers, such as 0 255.");
	if (card->kind == CARD_CALL || card->kind == CARD_SUBPROGRAM_ADDRESS) {
		const engine_subprogram *called = &p->subprograms[card->first];
		if (called->captures || (card->kind == CARD_SUBPROGRAM_ADDRESS && (called->takes || called->leaves)))
			return complain(l, "%s is for a subprogram that %s, and %s does.", engine_kind_name(card->kind),
			                called->captures ? "captures nothing" : "takes and leaves nothing on the stack", named(called).are);
		is.closure = type_of_closure(p, called);
	}
	if (!take(l, at, &is, &top) || !find(l, at, &is, top)) return false;
	for (size_t i = strlen(leaves); i-- > 0; )
		switch (leaves[i]) {
		case 'N': top = layer_with(p, top, NUMBER); break;
		case 'T': top = layer_with(p, top, TRUTH); break;
		case 'a': top = layer_with(p, top, is.a); break;
		case 'b': top = layer_with(p, top, is.b); break;
		case 'r': top = layer_with(p, top, type_of(p, 'R', is.a, 0, 0)); break;
		case 'f': top = layer_with(p, top, type_of_closure(p, &p->subprograms[card->first])); break;
		case 's': top = layer_with(p, top, type_of_closure(p, l->in)); break;
		case 'y': top = layer_with_all(p, top, p->types[is.closure].leaves); break;
		}
	if (p->layers[top].height > l->in->highest) l->in->highest = p->layers[top].height;
	*layer = top;
	return true;
}

/* A card brings what is on the stack to a place, and whoever else gets there has to bring the same. */
static bool bring(looking *l, int from, int layer, int64_t to)
{
	engine_subprogram *in = l->in;
	const char *name = engine_kind_name(in->cards[from].kind);
	char place[32] = "the end";
	if (to < 0 || to > in->count + in->missing)
		return complain(l, "%s goes to card %" PRId64 ", and the last one is %d.", name, to, in->count - 1);
	if (to == in->count && l->which && !in->unfinished)
		return complain(l, "%s goes on to the end of %s, and that has to RETURN before.", name, named(in).are);
	if (in->before[to] == NOBODY) in->before[to] = layer;
	if (in->before[to] == layer) return true;
	if (to < in->count) snprintf(place, sizeof place, "line %d", in->cards[to].line);
	return complain(l, "%s goes %s %s with %s on the stack, and whoever else gets there brings %s.", name, to == from + 1 ? "on to" : "to", place,
	                stack(l->program, layer, MUCH).are, stack(l->program, in->before[to], MUCH).are);
}

/* Nobody gets to a card, or not from above. */
static bool lonely(looking *l, int at)
{
	const engine_card *cards = l->in->cards;
	const char *name = engine_kind_name(cards[at].kind), *last = engine_kind_name(cards[at - 1].kind);
	for (int from = at; from < l->in->count; from++)
		if (*kinds[cards[from].kind].written == 'P' && cards[from].first == at)
			return complain(l, "Only %s in line %d goes to this %s, and that is further down. Somebody has to get here from above first.",
			                engine_kind_name(cards[from].kind), cards[from].line, name);
	return complain(l, "Nobody gets to this %s, as %s doesn't go on to it, and no other card goes here.", name, last);
}

static bool fits(looking *l, int at)
{
	const engine_card *card = &l->in->cards[at];
	int layer = 0;
	if (l->in->before[at] == NOBODY) return lonely(l, at);
	if (!after(l, at, &layer)) return false;
	if (kinds[card->kind].follows && !bring(l, at, layer, at + 1)) return false;
	return *kinds[card->kind].written != 'P' || bring(l, at, layer, card->first);
}

bool engine_look(engine_program *p, engine_complaint *wrong)
{
	looking l = { .program = p, .wrong = wrong };
	size_t places = 0;
	*wrong = (engine_complaint){ .which = -1, .card = -1 };
	for (int i = 0; i < p->count; i++) places += (size_t)(p->subprograms[i].count + 1 + p->subprograms[i].missing);
	free(p->subprograms->before);
	int *before = p->subprograms->before = malloc(sizeof *before * places);
	if (!before) return complain(&l, "There isn't enough memory to look through so many cards.");
	for (; l.which < p->count; l.which++) {
		engine_subprogram *in = l.in = &p->subprograms[l.which];
		const int mine = in->count + 1 + in->missing;
		in->before = before;
		before += mine;
		in->highest = p->layers[in->takes].height;
		for (int at = 0; at < mine; at++) in->before[at] = NOBODY;
		in->before[0] = in->takes;
		if (l.which && !in->count && !in->unfinished) {
			*wrong = (engine_complaint){ .line = in->line, .which = l.which, .card = 0 };
			return complain(&l, "There are no cards in %s. It needs a RETURN at least.", named(in).are);
		}
		for (int at = 0; at < in->count; at++)
			if (!fits(&l, at)) {
				wrong->line = in->cards[at].line;
				wrong->which = l.which;
				wrong->card = at;
				return false;
			}
	}
	return true;
}
