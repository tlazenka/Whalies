/*
 * Whaley -- a game played again, at any moment of it.
 *
 * A game does the same again when it is given the same: its start, and every touch after the same number of refreshes. So a record of that
 * is enough to see it at any moment. To get to one, the game is played from the beginning, or from the nearest moment before it that has
 * been kept: a copy of the game's memory (whaley_region in whaley.h). Those that are kept are the closer together the nearer they are to
 * the moment that it is at, so a step back takes about as long as a step forward, however long the game was.
 *
 * It makes no sound, and saves nothing.
 */
#ifndef WHALEY_AGAIN_H
#define WHALEY_AGAIN_H

#include "session.h"

/* What a game was given, as a session_note of NOTED_INPUT says it: after so many refreshes, and before the next */
typedef struct { long refresh; char kind[24]; double x, y; } again_input;

typedef struct again again;

/* `cfg` is as for session_start(), and so is `look`. NULL if there isn't enough memory. */
again *again_start(const whaley_config *cfg, bool look);
void again_end(again *a);

/* What it was given, in order. More can come later, but for no moment that it has been at already. */
void again_give(again *a, const again_input *list, int n);

/* Goes to that refresh. True if it is there. With `most`, it plays at most so many refreshes for that now, and has to be called again. */
bool again_go(again *a, long refresh, long most);
long again_at(const again *a);
long again_played(const again *a);                     /* so many refreshes it has played by now, also those before it has gone back */

/* Somebody plays it on from here, so what it was to be given after this moment is forgotten. */
void again_leave(again *a);
/* What a finger does, as for session_touch(). It is given with the next refresh. */
void again_touch(again *a, char what, double x, double y);
bool again_waits(const again *a);                      /* there is something that it gets with the next refresh, */
bool again_held(const again *a);                       /* and the finger is down, or will be then */
/* `noted` hears of all that happens from now on, as that of a session does. NULL is for nobody, and so it is after every step back, as whoever
 * has heard of it before has heard of all that comes then. */
void again_tell(again *a, void (*noted)(session *s, const session_note *note));
bool again_told(const again *a);                       /* somebody hears of it */

/* The game as it is at that moment, for `see`, to be drawn or asked for something, and not to be changed. The look is NULL if it has that
 * of 2010. */
void again_look(again *a, void (*see)(void *context, whaley *g, whaley_look *look), void *context);

#endif
