/*
 * The desks in a window that is there already: from opening them to leaving. main.c has a window of their own for them, and another program
 * can have them in its own.
 *
 * Whoever calls this has called InitWindow(), and InitAudioDevice() if there is to be music. While the desks are open they need the Escape
 * key: SetExitKey(KEY_NULL).
 */
#ifndef ADA_VISIT_H
#define ADA_VISIT_H

#include <stdbool.h>

#include "play.h"

enum { VISIT_WIDE = 1080, VISIT_HIGH = 720 };      /* points: a window with room for two windows beside each other, and for the icons */
enum { VISIT_LEAST_WIDE = 320, VISIT_LEAST_HIGH = 460 };           /* smaller than this it shouldn't become */

typedef struct visit visit;

/* `path` is the log: NULL for the one that the game has, and "none" for one that is gone afterwards. NULL if they can't be opened, and then
 * stderr says why. */
visit *visit_open(const char *path);
eventlog *visit_log(const char *path);             /* Only the log, with all that can be asked at Ada's desk, and no session of its own. Or NULL */
play *visit_play(visit *v);                        /* for what else somebody wants of them, such as play_go_to_room() */
void visit_rest(visit *v);                         /* Nobody looks, and may never come back: all that waits is written to the log. */
bool visit_frame(visit *v, const char *shot);      /* The next frame, drawn. With `shot` it becomes that PNG as well. False once somebody has left. */
void visit_close(visit *v);

#endif
