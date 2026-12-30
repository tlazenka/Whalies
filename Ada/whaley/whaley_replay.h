/*
 * Whaley -- a game of the log, played again, at any moment of it.
 *
 * The tables start and input have how it began and what it was given, and with that it goes the same way once more (again.h). A game that
 * is being played just now can be followed: it goes as far as the log has it.
 *
 * Somebody can also play it on from the tick that it is at. That is a session of its own, which leaves the other one there: the table
 * divergence. All that was given until then counts for both, and is in the log once.
 */
#ifndef WHALEY_REPLAY_H
#define WHALEY_REPLAY_H

#include <stdint.h>

#include <sqlite3.h>

#include "again.h"
#include "eventlog.h"

typedef struct whaley_replay whaley_replay;

whaley_replay *whaley_replay_open(sqlite3 *log);
void whaley_replay_close(whaley_replay *r);

bool whaley_replay_has(whaley_replay *r, int64_t session);             /* the log has the start of it, or where it has left another one */

/* Goes to a tick of a session, or to the last one that there is of it. True if it is there. With `most`, it plays at most so many ticks for
 * that now, and has to be called again. */
bool whaley_replay_go(whaley_replay *r, int64_t session, long tick, long most);
long whaley_replay_at(const whaley_replay *r);         /* the tick that it is at */
int64_t whaley_replay_session(const whaley_replay *r); /* and of which session, or 0 */
again *whaley_replay_game(whaley_replay *r);           /* or NULL */
int64_t whaley_replay_played(const whaley_replay *r);  /* so many ticks it has played by now, of all the games that it has been at */

/* Somebody plays it on from here, and `log` gets it, which has to have no session of its own: eventlog_beside(). If this is the end of the one
 * that somebody has just played like that, it goes on. Otherwise a new one begins, and the one before it ends. Returns the session, or 0. */
int64_t whaley_replay_diverge(whaley_replay *r, eventlog *log);
/* What the finger does, as for session_touch(), and so many ticks more. Nothing comes of it unless somebody plays. */
void whaley_replay_touch(whaley_replay *r, char what, double x, double y);
void whaley_replay_on(whaley_replay *r, int ticks);
/* Nobody plays any more, until whaley_replay_diverge(). A finger that is down is taken away. With `ends`, that session has ended. So it has when
 * this goes to another one. */
void whaley_replay_rest(whaley_replay *r, bool ends);

#endif
