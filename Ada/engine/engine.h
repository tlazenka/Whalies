/*
 * Ada's machine -- a small one with a stack, that does what is written on cards.
 *
 * Plain C99 with no dependency beyond the C library: no picture, no clock, no file. It is after L. J. Groves and W. J. Rogers, "The
 * Design of a Virtual Machine for Ada" (1980), https://doi.org/10.1145/947783.948663, and what it knows of closures it has from the
 * machines that ML has had. What cards there are is in cards.h, which Idris writes, and POTSLOP/ADA-TEACHES-ADA.md has the rest.
 *
 *     engine_complaint wrong;
 *     engine_program *program = engine_read(text, &wrong);          NULL if there is no such card, or one doesn't fit where it is
 *     engine e;
 *     engine_start(&e, program, &game, &engine_usual);
 *     while (e.state == ENGINE_RUNS) engine_step(&e);               one card at a time, and e can be looked at in between
 *     engine_stop(&e);
 *     engine_free(program);
 *
 * A program is looked through once before it runs. So while it does, nothing has to be checked but what the cards themselves say.
 *
 * Programs in Turbo Pascal want more than that: a store with addresses, and a PC around it. Their cards are in store.h, and the PC is in pc.h.
 * For such a program e.pc is one, and then engine_run() goes on until the PC's clock is there.
 */
#ifndef ADA_ENGINE_H
#define ADA_ENGINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "processor.h"

/* ---- cards ---- */

typedef enum {
#define CARD(name, written, takes, leaves, follows) CARD_##name,
#include "cards.h"
#define CARD(name, written, takes, leaves, follows) CARD_##name,
#include "store.h"
	CARD_KINDS
} engine_kind;

/* Those of cards.h come first, and there are so many of them. */
enum { CARD_KINDS_WITHOUT_A_STORE = CARD_LOAD_ADDRESS };

typedef enum {
	RAISED_NOTHING,
#define RAISES(name) RAISED_##name,
#include "cards.h"
	RAISED_KINDS
} engine_exception;

const char *engine_kind_name(engine_kind kind);
const char *engine_exception_name(engine_exception raised);

typedef struct {
	engine_kind kind;
	bool truth;                    /* the literal on it is TRUE or FALSE, which is 1 or 0 here */
	int64_t first, second;         /* what is written on it: a literal, a range, an exception, or which variable, place or subprogram */
	const char *text;              /* ... or a text. An instruction is a text, and `first` says which of the program's it is. */
	int line;                      /* of the program as it has been written, from 1 on */
	const char *words;             /* what has been said beside it there, or NULL */
} engine_card;

/* ---- what can be on the stack ---- */

typedef struct {
	char letter;                   /* N is a number, T a truth, R a reference, and F a closure */
	int of;                        /* the type of what is at the other end of a reference */
	int takes, leaves;             /* what a closure takes from the stack, and what it leaves there: layers */
} engine_type;

/* The thing on top of a stack, and what is under it */
typedef struct {
	int type;
	int under;                     /* the layer under it. Layer 0 is the empty stack. */
	int height;                    /* so many things that makes */
	int above, beside;             /* to find it again: a layer on this one, and another one on the same. 0 is none. */
} engine_layer;

/* ---- programs ---- */

/* A SUBPROGRAM, and the cards after it. The program itself has no such card, and is the first of them. */
typedef struct {
	const char *name;              /* or NULL */
	const char *words;             /* what has been said beside it, or NULL */
	int line;                      /* where it begins */
	int captures, takes, leaves;   /* layers, and the last thing of each is on top */
	engine_card *cards;
	int count;
	bool unfinished;               /* somebody is still writing it, */
	int missing;                   /* and it goes to so many places that aren't there yet */
	/* These are found by looking through it. */
	int *before;                   /* for each place the layer that is on top there, or -1 if nobody gets there. The last one is the end. */
	int highest;                   /* so many things are on its stack at most */
} engine_subprogram;

typedef struct {
	engine_subprogram *subprograms;
	int count;
	/* Each type is there only once, and so is each layer. So two of them are the same if their numbers are. */
	engine_type *types;
	engine_layer *layers;
	int type_count, layer_count, room;
	char *source;                  /* what the cards have their texts from */
	instruction *instructions;     /* those of the processor, each where the first card is that has it */
	int instruction_count;
} engine_program;

typedef struct {
	int line, which, card;         /* where it is: the card of a subprogram, or -1 if it isn't about one */
	char words[512];
} engine_complaint;

/* Reads cards, one in a line: a name, and what is written on the card. A line can begin with a name for the place, and a colon,
 * and end with -- and whatever there is to say about it. Capitals don't matter, as in Ada. The cards of the program itself come
 * first, and then its subprograms, each after a SUBPROGRAM of its own. Then looks all of them through. */
engine_program *engine_read(const char *text, engine_complaint *wrong);

/* The same for somebody who is still writing: the last subprogram doesn't have to return yet, and can go to places that aren't there. */
engine_program *engine_read_so_far(const char *text, engine_complaint *wrong);
void engine_free(engine_program *program);

/* Looks through a program from top to bottom, and finds what is on the stack at each place. Every card has to find there what it
 * takes, whoever gets to a place has to bring the same there, and nobody can go back to where nobody has been. */
bool engine_look(engine_program *program, engine_complaint *wrong);

/* These write something so that it can be read again: a program, a card of it, the SUBPROGRAM that is before the cards of one, and what is
 * on a stack, such as N ^N (N T -> N). As with snprintf, the result is how long that is. */
int engine_write(const engine_program *program, char *text, size_t size);
int engine_write_card(const engine_program *program, const engine_card *card, char *text, size_t size);
int engine_write_subprogram(const engine_program *program, int which, char *text, size_t size);
int engine_write_layer(const engine_program *program, int layer, char *text, size_t size);

/* ---- running ---- */

/* What the machine asks of the game. If one that returns an exception raises it, then the card does. The cards of a game that hasn't got
 * one of these raise a Program_Error. */
typedef struct {
	engine_exception (*tap)(void *context, int side);                  /* on the left of the whale for 0, and on the right for 1 */
	engine_exception (*wait)(void *context, int64_t ticks);            /* there are 60 in a second */
	int64_t (*across)(void *context), (*height)(void *context);        /* where the whale is, in tiles */
	int64_t (*coins)(void *context);                                   /* how many are left */
	void (*put)(void *context, const char *text);
	void *context;
	/* For games with questions and things to do of their own: each has a number, which is on the card. */
	engine_exception (*ask)(void *context, int64_t which, int64_t *answer);
	engine_exception (*tell)(void *context, int64_t which, int64_t what);
} engine_game;

/* So much a program may use. A card takes one of the steam. In the heap is what has been captured and what there is a reference to, and
 * nobody clears up there. Of the calls so many can be under way at the same time. Whoever wants more of these gets a Storage_Error. */
typedef struct {
	long steam;
	int heap, calls;
} engine_limits;

extern const engine_limits engine_usual;

typedef enum { ENGINE_RUNS, ENGINE_DONE, ENGINE_RAISED, ENGINE_OUT_OF_STEAM } engine_state;

/* A subprogram that is being done */
typedef struct {
	int which;                     /* 0 is the program itself, */
	int64_t closure;               /* and for the others this is what has been called */
	int next;                      /* the card that comes next, or as many as there are at the end */
	int base, height;              /* where its stack begins, and so many things are on it */
} engine_frame;

/* On the stack a truth is 1 or 0, and a reference is a place in the heap. So is a closure, and at that place is which subprogram it is
 * of, and after it what it has captured. If that is nothing, it isn't in the heap, but -1 minus the number of its subprogram. */
typedef struct {
	const engine_program *program;
	engine_game game;
	engine_limits left;            /* of what it may use */
	engine_state state;
	engine_exception raised;       /* and by the card that is next */
	engine_frame now;              /* the one that is being done, */
	engine_frame *callers;         /* and the ones that wait for it, the last of which has called it */
	int depth;                     /* so many are waiting */
	int64_t *stack;                /* from the bottom up, one frame on the other */
	int64_t *heap;
	int used;                      /* so much of it */
	pc *pc;                        /* NULL if the program has none. Then the cards for it raise a Program_Error. */
} engine;

bool engine_start(engine *e, const engine_program *program, const engine_game *game, const engine_limits *limits);     /* false: no memory */
void engine_stop(engine *e);

/* Does the next card, unless the program has ended. If that raises something, everything is as it was before. */
engine_state engine_step(engine *e);

/* Does cards until the clock of the PC is there, or the program has ended. What comes from the keyboard and the timer is done in between. */
engine_state engine_run(engine *e, uint64_t until);

/* What is so far up from the bottom of the stack of whoever is being done, with whatever is in it: -7, TRUE, ^0 for a reference to a 0,
 * and hop[^0] for a closure that has captured that. And the closure that is being done. As with snprintf, the result is how long that is. */
int engine_write_value(const engine *e, int up, char *text, size_t size);
int engine_write_closure(const engine *e, char *text, size_t size);

#endif
