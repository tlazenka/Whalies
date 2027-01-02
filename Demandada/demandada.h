/*
 * Demandada -- our variant of Pascal. This translator reads a program in it, and writes cards for the machine in Ada/engine.
 *
 * The language is that of Turbo Pascal 7.0, of 1992, with its built-in assembler, as far as it is here. What it takes means the same as there,
 * and of anything else it says that it doesn't take it. POTSLOP/DEMANDADA.md has the list.
 *
 * Plain C99 with no dependency beyond the C library and the machine. It reads a program once, from top to bottom, and punches the cards as it
 * goes, as Turbo Pascal and the first compilers for Pascal do.
 *
 *     demandada_complaint wrong;
 *     demandada_translation *translation = demandada_translate("GAME.PAS", source, &library, &wrong);      NULL if something is wrong with it
 *     engine_program *program = engine_read(translation->cards, &refused);
 *     e.pc = pc_new(today);
 *     demandada_prepare(translation, e.pc);                                                                its constants get into the store
 *
 * The machine looks through these cards as through any others. If it refuses them, that is a mistake of the translator.
 */
#ifndef DEMANDADA_H
#define DEMANDADA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pc.h"

/* Where something is: in which file, 0 for the program and then the units in the order in which they have been read, and where in it. The first
 * line is 1, and so is the first column. */
typedef struct { int file, line, column, length; } demandada_place;

typedef struct {
	demandada_place at;
	char file[32];                 /* the name of the unit, or that of the program */
	char words[400];
} demandada_complaint;

/* Where the units are. `find` gives the text of one by its name, which is in small letters, or NULL. SYSTEM is asked for first, as every
 * program has it.
 *
 * `outside` is for subprograms that are EXTERNAL 'LIBRARY': what they do is the business of the program around this one. It gives the number of
 * one, by the name of the library and its own, in small letters, or -1. Such a subprogram says with the card TELL what it has been given, and ASK
 * with that number does it: see script.h. NULL: there is nothing outside. */
typedef struct {
	const char *(*find)(void *context, const char *name);
	void *context;
	int (*outside)(void *context, const char *library, const char *name);
} demandada_library;

/* A variable of the program, or a constant with a type, for whoever wants to look into the store */
typedef struct {
	const char *name;              /* in small letters, and with its unit before it if it isn't the program's own */
	uint32_t address;
	int size;
	const char *type;              /* the name of its type, or NULL if it has none */
} demandada_variable;

typedef struct {
	const char *name;              /* what the program calls itself, in small letters, or NULL */
	char *cards;                   /* one in a line, with the Pascal that they are for beside them: for engine_read() */
	demandada_place *lines;        /* what each of these lines is for */
	int count;
	uint8_t *data, *texts;         /* what has to be in the store before it begins, from PC_DATA and PC_TEXTS on */
	int data_size, text_size;
	demandada_variable *variables;
	int variable_count;
	void *kept;                    /* what all the names are in, */
	const void *units;             /* and where those of its units begin */
} demandada_translation;

demandada_translation *demandada_translate(const char *name, const char *source, const demandada_library *library, demandada_complaint *wrong);
void demandada_prepare(const demandada_translation *translation, pc *p);
void demandada_translation_free(demandada_translation *translation);

/* A name in a list that one of its units declares, such as (left, right): all in small letters, and the first name is 0. NULL if there are no more, or
 * if there is no such list. */
const char *demandada_listed(const demandada_translation *translation, const char *unit, const char *list, int which);

/* What a text is made of, for whoever shows it while somebody writes it. It doesn't have to be a program yet. This gives the next word from `at` on:
 * where it begins, and how many bytes it has. OPEN is a text or a comment without its end, and a SIGN can be one that isn't in the language. */
typedef enum {
	DEMANDADA_NO_WORD, DEMANDADA_RESERVED, DEMANDADA_NAME, DEMANDADA_NUMBER, DEMANDADA_TEXT, DEMANDADA_SIGN, DEMANDADA_REMARK, DEMANDADA_OPEN
} demandada_kind;
demandada_kind demandada_word(const char *text, int *at, int *length);

/* The units that come along, in Demandada: SYSTEM, DOS and the others in Demandada/units. NULL if there is none of this name. */
const char *demandada_unit(const char *name);

#endif
