/*
 * Scripts: programs in Demandada inside another program, such as a game, which has words of its own for them.
 *
 * The game says what there is to do: a list of names, and a function in C for each. In Demandada that is a unit, whose subprograms are EXTERNAL.
 * In each tick the game hands a script its turn, and the script goes on until it waits. So many of them can run beside one another.
 *
 *     static int64_t across(void *whale, demandada_script *s, const int64_t *given) { return ((struct whale *)whale)->across; }
 *     static const demandada_thing things[] = { { "across", across }, { "wait", demandada_wait }, { NULL, NULL } };
 *     static const demandada_world world = { .name = "whaley", .unit = whaley_pas, .things = things };
 *
 *     demandada_program *program = demandada_program_new("CLIMB.PAS", text, &world, &wrong);       NULL if something is wrong with it
 *     demandada_script *s = demandada_script_new(program, &whale);                                  as many of them as the game has whales
 *     while (demandada_turn(s, 10000) < DEMANDADA_OVER) { the game goes on by a tick }
 *
 * A script has a PC of its own. It gets at the store of that, and at what the game offers, and at nothing else: no file, and no network.
 */
#ifndef DEMANDADA_SCRIPT_H
#define DEMANDADA_SCRIPT_H

#include "demandada.h"
#include "engine.h"

typedef struct demandada_program demandada_program;
typedef struct demandada_script demandada_script;

/* What the game does for a script. `context` is what this script was begun with. `given` is what the subprogram has been given, from the left to the
 * right: a number for each, or the address of a string, and of whatever else is longer than a number or has VAR. What comes back is for a function.
 * If that gives a string, it gets the address for it before the others, and what comes back is for nobody. */
typedef struct {
	const char *name;              /* in small letters, and NULL for the end of the list */
	int64_t (*does)(void *context, demandada_script *s, const int64_t *given);
} demandada_thing;

typedef struct {
	const char *name;              /* of the unit, and of the library that it names after EXTERNAL: in small letters */
	const char *unit;              /* its text */
	const demandada_thing *things;
	void (*writes)(void *context, char letter);      /* hears what a script writes. NULL: nobody does. */
} demandada_world;

/* The world has to stay for as long as the program does, and the program for as long as its scripts. The texts don't. */
demandada_program *demandada_program_new(const char *name, const char *source, const demandada_world *world, demandada_complaint *wrong);
void demandada_program_free(demandada_program *p);

/* Whether a list in the unit has these names and no others, in this order. A name goes to the game and back as its place in the list, so both have to
 * count in the same way. Capitals don't matter. */
bool demandada_program_lists(const demandada_program *p, const char *list, const char *const *names, int count);

/* The cards, one in a line, with what they are for beside them. And a number that another program hardly has, for whoever keeps a game in a file: it is
 * the same if a program is only written in another way. */
const char *demandada_program_cards(const demandada_program *p);
uint64_t demandada_program_number(const demandada_program *p);

demandada_script *demandada_script_new(const demandada_program *p, void *context);      /* NULL: there isn't enough memory */
void demandada_script_free(demandada_script *s);

typedef enum {
	DEMANDADA_WAITS,               /* for its next turn */
	DEMANDADA_BUSY,                /* It has done all the cards that it may in one turn, and goes on with the next one. */
	DEMANDADA_OVER,
	DEMANDADA_RAISED               /* Something has gone wrong, such as a division by 0. */
} demandada_state;

/* One turn, with so many cards at most */
demandada_state demandada_turn(demandada_script *s, long cards);

/* What has gone wrong: engine_exception_name() says it in words. And where the script is. If that is in a unit, it is where the script has called it. */
engine_exception demandada_script_raised(const demandada_script *s);
demandada_place demandada_script_place(const demandada_script *s);

/* For what the game does: after that the script waits, and does nothing for so many turns, this one among them. `demandada_wait` is a thing for a
 * list. It takes the number of turns. */
void demandada_sleep(demandada_script *s, int64_t turns);
int64_t demandada_wait(void *context, demandada_script *s, const int64_t *given);

/* The same for something that can't be done, as there isn't enough memory: the script is stopped there, and has raised a Storage_Error. */
void demandada_fail(demandada_script *s);

/* What is at an address: a string as one of C, and the other way round with room for so many letters. Anything else is there as Turbo Pascal has it,
 * with the lowest byte first, and NULL says that it isn't in the store. */
const char *demandada_text(demandada_script *s, int64_t address, char text[256]);
void demandada_put_text(demandada_script *s, int64_t address, const char *text, int most);
uint8_t *demandada_bytes(demandada_script *s, int64_t address, size_t size);

/* All that a script has in mind, to go on from there once more. It is for a script of the same program, and not for a file. The first says how long
 * that is, and writes it if there is room. */
size_t demandada_script_keep(const demandada_script *s, void *to, size_t room);
bool demandada_script_go_back(demandada_script *s, const void *from, size_t size);

#endif
