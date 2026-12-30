/* Programs in Ada that are made up, always the same ones for the same seed, and what they have to do: see made_up_ada.c. */
#ifndef ADA_ENGINE_MADE_UP_ADA_H
#define ADA_ENGINE_MADE_UP_ADA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A variable of the program itself, and what is in it at the end */
typedef struct { char name[8]; int64_t value; } made_up_value;

typedef struct {
	char text[100000];             /* the program */
	char does[100000];             /* what it asks of the game, one after the other: [left], [right], [30], and what it prints */
	const char *ends;              /* "done", or the name of what it raises. NULL: it goes on for longer than anybody has waited. */
	made_up_value values[40];
	int value_count;
	size_t from, to;               /* where the statement or the declaration with the mistake is, if there is one */
} made_up_program;

void make_up_ada(unsigned seed, made_up_program *program);

/* The same program, but one of its values has another type. So there is nothing that it has to do: Ada refuses it. */
void make_up_a_mistake(unsigned seed, made_up_program *program);

/* Takes something out of a program, puts something in, or both, up to three times. There has to be room for fifty more. */
void damage_ada(char *text, unsigned *seed);

/* What the game answers: where the whale is, and how many coins there are */
enum { MADE_UP_ACROSS = 3, MADE_UP_HEIGHT = 5, MADE_UP_COINS = 38 };

#endif
