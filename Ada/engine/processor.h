/*
 * The processor of the PC (see pc.h): what the instructions of an assembler do. It is an 80286, or an 8086 for whoever doesn't ask for more.
 *
 * An instruction is a text, as in "mov al, es:[di]", and is read only once. Names are not in it any more: a variable is a number in
 * brackets, and a place to go to is a card of the machine, as is the question whether to go there.
 */
#ifndef ADA_ENGINE_PROCESSOR_H
#define ADA_ENGINE_PROCESSOR_H

#include "pc.h"

typedef enum { ON_NOTHING, ON_REGISTER, ON_HALF, ON_SEGMENT, ON_NUMBER, ON_STORE } operand_kind;

typedef struct {
	uint8_t kind;
	uint8_t which;                 /* which register. Of those with 8 bits, 0 to 3 are the lower halves, and 4 to 7 the upper ones. */
	uint8_t segment;               /* for something in the store */
	int8_t base, index;            /* the registers that are added to the number, or -1 */
	int32_t number;
} operand;

typedef struct {
	uint8_t operation;
	uint8_t size;                  /* in bytes, of what it is done to */
	uint8_t repeats;               /* 1 is REP or REPE, and 2 is REPNE */
	operand to, from;
} instruction;

/* False: this is not an instruction, and `wrong` says why. */
bool processor_read(const char *text, instruction *is, char *wrong, size_t size);

/* What a conditional jump asks: "z", "nz", "c", ..., "cxz", or "loop", which counts CX down. -1 if there is no such question. */
int processor_question(const char *text);

/* Does it. The result is the address of a subprogram of the program's own, if the instruction calls one, and otherwise 0. */
uint32_t processor_do(pc *p, const instruction *is);
bool processor_asks(pc *p, int question);

#endif
