/*
 * The whale that Ada's machine moves: Gray Whale in C, on one of its levels, with a finger that goes where the cards say.
 *
 * It has no picture. What happens is told in sentences, and what the finger does can be written into a script, for the versions of
 * the game that have a window: gray-whale-c-raylib --script FILE --live
 */
#ifndef ADA_ENGINE_WHALE_H
#define ADA_ENGINE_WHALE_H

#include <stdio.h>

#include "engine.h"
#include "session.h"

typedef struct {
	session session;
	int64_t across, height, coins; /* as they were when the whale was seen last */
	bool dead, arrived;            /* it has been burnt; it has got to the goal, and is gone from there */
	FILE *script;                  /* what the finger does, or NULL */
	long waited;                   /* so many refreshes since that was written */
	bool down;                     /* the finger is on the screen, and here */
	double x, y;
} whale;

/* Levels are from 1 to 6. `told` hears what happens, a line at a time. */
void whale_start(whale *w, int level, void (*told)(session *s, const char *line), FILE *script);
void whale_end(whale *w);
/* For whoever has begun the session of a whale for themselves, as they show that game, or write down what happens in it: the whale is where it is there. */
void whale_look(whale *w);

/* What the machine can ask of it. What a program prints is not its business, so `put` is left to whoever runs the machine. */
engine_game whale_game(whale *w);

/* The same for whoever takes turns with the game. Time goes by: so many refreshes, of which there are 60 in a second. RAISED_BURNT says that a flame
 * has the whale now. And a finger comes down under this end of the whale, 0 for the left, and goes up again. */
engine_exception whale_pass(whale *w, int64_t refreshes);
void whale_touch(whale *w, int side);
void whale_lift(whale *w);

#endif
