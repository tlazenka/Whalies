/*
 * Whaley -- what happens in it, in Ada's event log: a row for each thing (lovelace/log/eventlog.h).
 *
 * The log has Whaley twice. "whaley10" is the look of 2010, and the games that the original was recorded with are in it from the
 * start. "whaley26" is today's. A game that is played writes to it as it goes:
 *
 *     session_start(&s, &cfg, ...);
 *     eventlog *log = whaley_log_play(NULL, &s, &cfg);
 *     whaley_log_world(log, &s);                          if somebody plays it
 *     session_tell(&s);
 *     ... play ...
 *     session_end(&s);
 *     eventlog_close(log);
 */
#ifndef WHALEY_LOG_H
#define WHALEY_LOG_H

#include "again.h"
#include "eventlog.h"
#include "session.h"

/* Where it is, in a folder that is made if it isn't there: events.sqlite in
 *
 *     ~/Library/Application Support/whaley                         on a Mac, and
 *     ~/.local/state/whaley (or $XDG_STATE_HOME/whaley)            on Linux.
 *
 * WHALEY_LOG in the environment can say something else, and "none" is for none. NULL then, or if the folder can't be made. */
const char *whaley_log_path(void);

/* Opens the log, or makes it. Then all is in it that Whaley brings: what its events are and how they look; tables for what they are
 * about, which are painting, hangs, tile, thing, step, player and attempt; and the recorded games, which are played for it. That takes
 * a second, once. With NULL for the path the log is kept in memory. NULL if it can't be opened, and `error` says why. */
eventlog *whaley_log_open(const char *path, char *error, size_t size);

/* From session_tell() on, all that happens in this session goes to the log: to whaley10 if it has the look of 2010, or else to
 * whaley26. Whoever has asked before to be told of it still is. One session at a time. */
bool whaley_log_watch(eventlog *log, session *s, const whaley_config *cfg);

/* The game `a` is one of the session `from`, played again as far as that tick, and somebody plays it on from there. All that happens then is a
 * session of its own, which begins with that. The other one stays as it was, and the table divergence has where the two part. `first` is the
 * session that the game has begun with, which is another one if somebody had played that on already. One at a time, too, but at the same time as
 * the one that is watched as above, if it has another log for the same file: eventlog_beside(). Returns the new session, or 0. */
int64_t whaley_log_diverge(eventlog *log, again *a, int64_t from, long tick, int64_t first);
void whaley_log_go_on(again *a);               /* It is the same one, at its end, and nobody has been told of it meanwhile: again_tell(). */

/* The sizes in the world of this game, as its document in the table ui has them under "x-world": somebody can have changed them in the Builder.
 * The game goes by them from now on. What is different from before is in the table input, so the game can be played again as it was. This is for
 * somebody who plays. A script or a recording is from the world of the original. Without a log it does nothing. */
void whaley_log_world(eventlog *log, session *s);

/* Opens the log, and watches, for a front end: the log of `path`, or if that is NULL the one that whaley_log_path() says. "none" is for none. If it
 * can't be opened, the standard error says why, and the game goes on without it. */
eventlog *whaley_log_play(const char *path, session *s, const whaley_config *cfg);

#endif
