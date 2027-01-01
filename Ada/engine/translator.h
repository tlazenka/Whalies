/*
 * The translator -- reads a program in Ada, and writes cards for the machine (see engine.h).
 *
 * Plain C99 with no dependency beyond the C library. It takes the part of Ada that the Notes A to D are about: statements, types with
 * ranges, enumerations, if, case and loops. POTSLOP/ADA-TEACHES-ADA.md has the list. What it takes means what it
 * means in the Ada Reference Manual of 2022, and of anything else it says that it doesn't take it.
 *
 *     ada_complaint wrong;
 *     ada_translation *translation = ada_translate(source, &wrong);      NULL if something is wrong with the program
 *     engine_program *program = engine_read(translation->cards, &refused);
 *
 * The machine looks through these cards as through any others. If it refuses them, that is a mistake of the translator.
 */
#ifndef ADA_TRANSLATOR_H
#define ADA_TRANSLATOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Where something is in the program. The first line is 1, and so is the first column. */
typedef struct { int line, column, length; } ada_place;

typedef struct {
	ada_place at;
	char words[400];
} ada_complaint;

/* A variable that is on the stack, or a constant, or the counter of a loop */
typedef struct {
	const char *name;              /* as it is declared */
	int slot;                      /* so far up from the bottom of the stack */
	int before;                    /* the one that has been there before it, or -1 */
	int late;                      /* a number from 0 to 63 if it is declared without a value, and no other has that at the same time. Or -1 */
	const char *const *values;     /* the names of its values, if these are names: from 0 on, */
	int value_count;               /* and so many */
} ada_variable;

/* What a line of the cards is for */
typedef struct {
	ada_place at;
	int variable;                  /* the last one that is on the stack before this card, or -1 */
} ada_origin;

/* ---- a package of the game's own ---- */

/* A type with names: the first one is 0 on the stack, and so on. */
typedef struct {
	const char *name;
	const char *const *values;
	int count;
} ada_list;

/* Something that can be asked of the game, or that it can be told. For a program it is a function or a procedure. */
typedef struct {
	const char *name;
	bool asks;                     /* a function that gives one of this type. Otherwise a procedure, which takes one. */
	const char *type;              /* one of the lists, Integer, Natural or Positive, and for a function Boolean, too. NULL: it takes nothing. */
	const char *takes;             /* what the value is called that a procedure takes */
	int number;                    /* what is on the card ASK or TELL */
} ada_thing;

/* What a game brings along for programs of its own. They have this package instead of Whaley. */
typedef struct {
	const char *name;
	const ada_list *lists;
	int list_count;
	const ada_thing *things;
	int thing_count;
} ada_package;

/* ---- what comes of it ---- */

typedef struct {
	char *cards;                   /* one in a line, with the Ada that they are for beside them: for engine_read() */
	ada_origin *lines;             /* what each of these lines is for, and after them one for the end of the program */
	int count;                     /* so many lines */
	ada_variable *variables;
	void *kept[2];                 /* what the names are in */
} ada_translation;

ada_translation *ada_translate(const char *source, ada_complaint *wrong);

/* The same for a game that brings a package along. It has to be there as long as the translation is. */
ada_translation *ada_translate_for(const ada_package *package, const char *source, ada_complaint *wrong);
void ada_translation_free(ada_translation *translation);

#endif
