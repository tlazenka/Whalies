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
} whale;

/* Levels are from 1 to 6. `told` hears what happens, a line at a time. */
void whale_start(whale *w, int level, void (*told)(session *s, const char *line), FILE *script);
void whale_end(whale *w);

/* What the machine can ask of it. What a program prints is not its business, so `put` is left to whoever runs the machine. */
engine_game whale_game(whale *w);

#endif
