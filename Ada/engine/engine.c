/*
 * Ada's machine at work (see engine.h).
 */
#include "inside.h"

#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *engine_kind_name(engine_kind kind)
{
	static const char *const names[] = {
#define CARD(name, written, takes, leaves, follows) #name,
#include "cards.h"
	};
	return names[kind];
}

const char *engine_exception_name(engine_exception raised)
{
	static const char *const names[] = {
		"NOTHING",
#define RAISES(name) #name,
#include "cards.h"
	};
	return names[raised];
}

/* ---- running ---- */

const engine_limits engine_usual = { .steam = 100000, .heap = 65536, .calls = 1000 };

static const engine_subprogram *being_done(const engine *e) { return &e->program->subprograms[e->now.which]; }

/* So many things are on a layer. */
static int height(const engine *e, int layer) { return e->program->layers[layer].height; }

/* Which subprogram a closure is of */
static int subprogram_of(const engine *e, int64_t closure) { return closure < 0 ? (int)(-1 - closure) : (int)e->heap[closure]; }

/* Whether there is a next card, and steam for it. Only the program itself gets to its end. */
static engine_state onward(const engine *e)
{
	return e->now.next == being_done(e)->count ? ENGINE_DONE : e->left.steam <= 0 ? ENGINE_OUT_OF_STEAM : ENGINE_RUNS;
}

bool engine_start(engine *e, const engine_program *program, const engine_game *game, const engine_limits *limits)
{
	size_t highest = 0;
	*e = (engine){ .program = program, .game = *game, .left = *limits };
	for (int i = 1; i < program->count; i++)
		if ((size_t)program->subprograms[i].highest > highest) highest = (size_t)program->subprograms[i].highest;
	e->stack = malloc(sizeof *e->stack * ((size_t)program->subprograms[0].highest + highest * (size_t)limits->calls + 1));
	e->heap = malloc(sizeof *e->heap * ((size_t)limits->heap + 1));
	e->callers = malloc(sizeof *e->callers * ((size_t)limits->calls + 1));
	e->state = onward(e);
	if (e->stack && e->heap && e->callers) return true;
	engine_stop(e);
	return false;
}

void engine_stop(engine *e)
{
	free(e->stack);
	free(e->heap);
	free(e->callers);
	e->stack = e->heap = NULL;
	e->callers = NULL;
}

/* Puts so many things into the heap, and before them which subprogram they are for, if it isn't 0. Returns the place, or -1 if there is no
 * room. */
static int64_t keep(engine *e, int64_t which, const int64_t *things, int count)
{
	const int more = count + (which != 0), place = e->used;
	if (more > e->left.heap) return -1;
	e->left.heap -= more;
	if (which) e->heap[e->used++] = which;
	for (int i = 0; i < count; i++) e->heap[e->used++] = things[i];
	return place;
}

/* A closure is on top of the stack, and under it is what it takes. That is where its own stack begins. */
static engine_exception call(engine *e, int64_t closure)
{
	engine_frame *now = &e->now;
	const int which = subprogram_of(e, closure), takes = height(e, e->program->subprograms[which].takes);
	if (e->left.calls == 0) return RAISED_STORAGE_ERROR;
	e->left.calls--;
	now->next++;
	now->height -= 1 + takes;
	e->callers[e->depth++] = *now;
	*now = (engine_frame){ .which = which, .closure = closure, .base = now->base + now->height, .height = takes };
	return RAISED_NOTHING;
}

/* What it leaves is on top of its stack, and gets to the stack of whoever has called. Everything else on it is gone. */
static void give_back(engine *e)
{
	const int leaves = height(e, being_done(e)->leaves);
	int64_t *bottom = e->stack + e->now.base;
	memmove(bottom, bottom + e->now.height - leaves, sizeof *bottom * (size_t)leaves);
	e->now = e->callers[--e->depth];
	e->now.height += leaves;
	e->left.calls++;
}

/* Does a card, and returns what it raises. The program has been looked through, so what a card takes is there, and there is room for
 * what it leaves. A switch without a `default`: that way the compiler says so if a card is in the list, and not in here. */
static engine_exception perform(engine *e, const engine_card *card)
{
	engine_frame *now = &e->now;
	int64_t *s = e->stack + now->base;
	const int top = now->height - 1, under = top - 1;
	const engine_exception wrong = RAISED_CONSTRAINT_ERROR;
	engine_exception raised;
	int next = now->next + 1;
	char image[24];

	switch (card->kind) {
	case CARD_LOAD_LITERAL: s[top + 1] = card->first; now->height++; break;
	case CARD_LOAD_VALUE:   s[top + 1] = s[card->first]; now->height++; break;
	case CARD_STORE_VALUE:  s[card->first] = s[top]; now->height--; break;
	case CARD_POP_STACK:    now->height--; break;
	case CARD_SWAP:         { int64_t x = s[top]; s[top] = s[under]; s[under] = x; } break;

	case CARD_ADD_INTEGER:      if (!number_add(s[under], s[top], &s[under])) return wrong; now->height--; break;
	case CARD_SUBTRACT_INTEGER: if (!number_subtract(s[under], s[top], &s[under])) return wrong; now->height--; break;
	case CARD_MULTIPLY_INTEGER: if (!number_multiply(s[under], s[top], &s[under])) return wrong; now->height--; break;
	case CARD_DIVIDE_INTEGER:   if (!number_divide(s[under], s[top], &s[under])) return wrong; now->height--; break;
	case CARD_REM_INTEGER:      if (!number_rem(s[under], s[top], &s[under])) return wrong; now->height--; break;
	case CARD_MOD_INTEGER:      if (!number_mod(s[under], s[top], &s[under])) return wrong; now->height--; break;
	case CARD_NEGATE_INTEGER:   if (!number_subtract(0, s[top], &s[top])) return wrong; break;
	case CARD_ABS_INTEGER:      if (s[top] < 0 && !number_subtract(0, s[top], &s[top])) return wrong; break;
	case CARD_INCREMENT:        if (!number_add(s[top], 1, &s[top])) return wrong; break;
	case CARD_DECREMENT:        if (!number_subtract(s[top], 1, &s[top])) return wrong; break;

	case CARD_EQUALS_INTEGER:                 s[under] = s[under] == s[top]; now->height--; break;
	case CARD_NOT_EQUALS_INTEGER:             s[under] = s[under] != s[top]; now->height--; break;
	case CARD_LESS_THAN_INTEGER:              s[under] = s[under] < s[top];  now->height--; break;
	case CARD_GREATER_THAN_INTEGER:           s[under] = s[under] > s[top];  now->height--; break;
	case CARD_LESS_THAN_OR_EQUALS_INTEGER:    s[under] = s[under] <= s[top]; now->height--; break;
	case CARD_GREATER_THAN_OR_EQUALS_INTEGER: s[under] = s[under] >= s[top]; now->height--; break;

	case CARD_AND: s[under] = s[under] && s[top]; now->height--; break;
	case CARD_OR:  s[under] = s[under] || s[top]; now->height--; break;
	case CARD_XOR: s[under] = s[under] != s[top]; now->height--; break;
	case CARD_NOT: s[top] = !s[top]; break;

	case CARD_CHECK_RANGE: if (s[top] < card->first || s[top] > card->second) return wrong; break;
	case CARD_IN_INTEGER:  s[top] = card->first <= s[top] && s[top] <= card->second; break;

	case CARD_BRANCH:              next = (int)card->first; break;
	case CARD_BRANCH_IF_TRUE:      if (s[top]) next = (int)card->first; now->height--; break;
	case CARD_BRANCH_IF_FALSE:     if (!s[top]) next = (int)card->first; now->height--; break;
	case CARD_BRANCH_GREATER_THAN: if (s[top] > s[under]) next = (int)card->first; break;
	case CARD_BRANCH_LESS_THAN:    if (s[top] < s[under]) next = (int)card->first; break;
	case CARD_RAISE:               return (engine_exception)card->first;

	case CARD_SUBPROGRAM: break;                   /* it isn't among the cards that are done */
	case CARD_MAKE_CLOSURE: {
		const int captures = height(e, e->program->subprograms[card->first].captures);
		int64_t closure = -1 - card->first;
		if (captures && (closure = keep(e, card->first, &s[now->height - captures], captures)) < 0) return RAISED_STORAGE_ERROR;
		now->height -= captures;
		s[now->height++] = closure;
		break;
	}
	case CARD_LOAD_CAPTURED: s[top + 1] = e->heap[now->closure + 1 + card->first]; now->height++; break;
	case CARD_LOAD_SELF:     s[top + 1] = now->closure; now->height++; break;
	case CARD_CALL_CLOSURE:  return call(e, s[top]);
	case CARD_RETURN:        give_back(e); return RAISED_NOTHING;

	case CARD_ALLOCATE_REFERENCE: {
		const int64_t place = keep(e, 0, &s[top], 1);
		if (place < 0) return RAISED_STORAGE_ERROR;
		s[top] = place;
		break;
	}
	case CARD_LOAD_INDIRECT_VALUE:  s[top] = e->heap[s[top]]; break;
	case CARD_STORE_INDIRECT_VALUE: e->heap[s[top]] = s[under]; now->height -= 2; break;

	case CARD_PUT_INTEGER:
		snprintf(image, sizeof image, "% " PRId64, s[top]);     /* as 'Image has it, with room for a sign */
		e->game.put(e->game.context, image);
		now->height--;
		break;
	case CARD_PUT_TEXT: e->game.put(e->game.context, card->text); break;
	case CARD_NEW_LINE: e->game.put(e->game.context, "\n"); break;

	case CARD_TAP:
		if (!e->game.tap) return RAISED_PROGRAM_ERROR;
		if (s[top] < 0 || s[top] > 1) return wrong;
		if ((raised = e->game.tap(e->game.context, (int)s[top])) != RAISED_NOTHING) return raised;
		now->height--;
		break;
	case CARD_WAIT:
		if (!e->game.wait) return RAISED_PROGRAM_ERROR;
		if (s[top] < 0) return wrong;
		if ((raised = e->game.wait(e->game.context, s[top])) != RAISED_NOTHING) return raised;
		now->height--;
		break;
	case CARD_ACROSS: case CARD_HEIGHT: case CARD_COINS: {
		int64_t (*const of)(void *) = card->kind == CARD_ACROSS ? e->game.across : card->kind == CARD_HEIGHT ? e->game.height : e->game.coins;
		if (!of) return RAISED_PROGRAM_ERROR;
		s[top + 1] = of(e->game.context);
		now->height++;
		break;
	}

	case CARD_ASK:
		if (!e->game.ask) return RAISED_PROGRAM_ERROR;
		if ((raised = e->game.ask(e->game.context, card->first, &s[top + 1])) != RAISED_NOTHING) return raised;
		now->height++;
		break;
	case CARD_TELL:
		if (!e->game.tell) return RAISED_PROGRAM_ERROR;
		if ((raised = e->game.tell(e->game.context, card->first, s[top])) != RAISED_NOTHING) return raised;
		now->height--;
		break;

	case CARD_KINDS: break;
	}
	now->next = next;
	return RAISED_NOTHING;
}

engine_state engine_step(engine *e)
{
	if (e->state != ENGINE_RUNS) return e->state;
	e->left.steam--;
	e->raised = perform(e, &being_done(e)->cards[e->now.next]);
	e->state = e->raised != RAISED_NOTHING ? ENGINE_RAISED : onward(e);
	assert(e->now.height == height(e, being_done(e)->before[e->now.next]));      /* as looking through has found out */
	return e->state;
}

/* ---- telling ---- */

/* A thing with whatever is in it. From one thing in the heap to another that can go round in a circle, so it isn't told deeper than this. */
enum { DEEP = 4 };

static void write_value(pen *to, const engine *e, int type, int64_t value, int deep);

static void write_closure(pen *to, const engine *e, int64_t closure, int deep)
{
	const engine_program *p = e->program;
	const int which = subprogram_of(e, closure);
	const engine_subprogram *of = &p->subprograms[which];
	if (of->name) pen_write(to, "%s", of->name);
	else pen_write(to, "%d", which);
	for (int i = 0, all = height(e, of->captures); i < all; i++) {
		int layer = of->captures;
		while (height(e, layer) > i + 1) layer = p->layers[layer].under;
		pen_write(to, i ? " " : "[");
		write_value(to, e, p->layers[layer].type, e->heap[closure + 1 + i], deep - 1);
		if (i + 1 == all) pen_write(to, "]");
	}
}

static void write_value(pen *to, const engine *e, int type, int64_t value, int deep)
{
	const engine_type *is = &e->program->types[type];
	if (deep == 0) { pen_write(to, ".."); return; }
	switch (is->letter) {
	case 'N': pen_write(to, "%" PRId64, value); break;
	case 'T': pen_write(to, value ? "TRUE" : "FALSE"); break;
	case 'R': pen_write(to, "^"); write_value(to, e, is->of, e->heap[value], deep - 1); break;
	case 'F': write_closure(to, e, value, deep); break;
	}
}

int engine_write_value(const engine *e, int up, char *text, size_t size)
{
	const engine_program *p = e->program;
	int layer = being_done(e)->before[e->now.next];
	pen to = { text, size, 0 };
	while (height(e, layer) > up + 1) layer = p->layers[layer].under;
	write_value(&to, e, p->layers[layer].type, e->stack[e->now.base + up], DEEP);
	return (int)to.n;
}

int engine_write_closure(const engine *e, char *text, size_t size)
{
	pen to = { text, size, 0 };
	if (e->now.which) write_closure(&to, e, e->now.closure, DEEP);
	return (int)to.n;
}
