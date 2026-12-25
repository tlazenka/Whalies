/*
 * Whaley -- the world, and what is played in it, in an SQLite file.
 *
 * schema.sql says what is in there.  Whatever a session (frontends/common)
 * does with a game can go into it, and come out again:
 *
 *     whaley_runs *r = whaley_runs_open("runs.sqlite");
 *     session_start(&s, &cfg, ...);
 *     whaley_runs_record(r, &s, &cfg, "person");
 *     session_tell(&s);
 *     ... play ...
 *     session_end(&s);
 *     whaley_runs_close(r);
 */
#ifndef WHALEY_RUNS_H
#define WHALEY_RUNS_H

#include <sqlite3.h>

#include "session.h"

typedef struct whaley_runs whaley_runs;

/* A file that isn't there yet, or is empty, gets the schema and the world.  NULL if it isn't one of these files, or cannot be
 * opened; standard error says why. */
whaley_runs *whaley_runs_open(const char *path);
bool whaley_runs_close(whaley_runs *r);                  /* false if something could not be written */
sqlite3 *whaley_runs_sqlite(whaley_runs *r);

/* From session_tell() on, all of the session goes into a new run, whose number this returns; 0 if it can't.  Who plays is what
 * a script has said, or `player`.  cfg is what the session was started with. */
long long whaley_runs_record(whaley_runs *r, session *s, const whaley_config *cfg, const char *player);
void whaley_runs_of_original(whaley_runs *r);            /* that one is a recording of the original game */

/* How a run started, false if there is none with this number; the saved game is good until the next call.  Then all its input,
 * for a session that has been started like that: s->refreshed is called after every refresh. */
bool whaley_runs_start(whaley_runs *r, long long run, whaley_config *cfg);
bool whaley_runs_play(whaley_runs *r, long long run, session *s);

/* A number for everything that the game keeps (whaley_dump_state()): the sum of one for each item, so that a changed item
 * changes it, and their order doesn't. */
unsigned long long whaley_runs_digest(whaley *g);
unsigned long long whaley_runs_item(const char *key, size_t key_length, const char *value);

#endif
