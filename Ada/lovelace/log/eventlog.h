/*
 * The games' event log: what happens in them, one row at a time, in an SQLite file.
 *
 *     eventlog *log = eventlog_open("events.sqlite", error, sizeof error);
 *     eventlog_describe(log, "gheecost", json);           what the game logs, and how it is shown: a JSON Schema with x-ui
 *     eventlog_begin(log, "gheecost");
 *     in every tick:
 *         eventlog_tick(log, tick);
 *         eventlog_add(log, "hit", "by:s damage:i", "Mr Gheecost", 12);       if something has happened
 *     eventlog_close(log);
 *
 * eventlog.sql says what is in the file. It is the analytics table of llm-Whalies (JSONViewKit/AnalyticsStore.swift)
 * with the game, the session and the tick beside each event, kept the way SlopBlaster keeps its log (runtime/slop.c):
 * a file that can be read by anybody while the game writes, and a game that never waits for whoever reads.
 *
 * A log is never in the way of a game. If the file can't be written, what happened waits in memory. If it can't be
 * written at all, the game goes on without it, and eventlog_error() says why.
 *
 * Plain C99 and SQLite 3.35 or later. One thread.
 */
#ifndef EVENTLOG_H
#define EVENTLOG_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct eventlog eventlog;
typedef struct sqlite3 sqlite3;

/* The log in a file, which is made if it isn't there. With NULL for the path it is kept in memory. NULL if it can't be
 * opened, or is a file of something else; `error` then says why, and every other call here takes a NULL log. */
eventlog *eventlog_open(const char *path, char *error, size_t size);
/* Another log for the same file, with a session of its own at the same time: for a game that somebody plays while they look at the log. It uses
 * what `log` has open, so it has to be closed before that. */
eventlog *eventlog_beside(eventlog *log);
void eventlog_close(eventlog *log);                  /* ends the session, too */

/* A document of the table ui: a game's, under the game's name, or 'event'. A document that somebody has changed in the
 * file stays as they made it. False if it is no JSON, or if it can't be written. */
bool eventlog_describe(eventlog *log, const char *id, const char *document);

/* A session of a game, which has to have been described. It ends the one before. */
bool eventlog_begin(eventlog *log, const char *game);
void eventlog_end(eventlog *log);
int64_t eventlog_session(const eventlog *log);       /* the one that there is now, or 0 */

/* The session has got to this tick, of which 60 make a second. Call it in every tick: it also writes what had to wait. */
void eventlog_tick(eventlog *log, int64_t tick);

/* Something has happened. `carries` names what the event carries, with a letter for the type of each: s for a string,
 * i for an int, l for an int64_t, d for a double, b for a bool given as an int. "" is for nothing. A NULL string and
 * a number that is none are null. */
void eventlog_add(eventlog *log, const char *event, const char *carries, ...);
void eventlog_addv(eventlog *log, const char *event, const char *carries, va_list values);

/* A row for another table of the file: what a game was given, for one, so that it can be played again. It is written together with the
 * events, in the order in which they have come, and by itself after half a second at most. `insert` has the session as ?1, the tick as ?2,
 * and from ?3 on what follows. It has to stay where it is. `types` has a letter for each of these, as above. */
void eventlog_row(eventlog *log, const char *insert, const char *types, ...);

/* Writes all that waits, and how far the session has got: for when it rests, and somebody wants to look at it. */
void eventlog_keep(eventlog *log);

int64_t eventlog_last(const eventlog *log);          /* the id of the last event in the file; 0 if there is none */
const char *eventlog_error(const eventlog *log);     /* "" while all is well */
sqlite3 *eventlog_sqlite(eventlog *log);             /* to ask the file */

/* Where the time comes from: seconds since 1970. For tests, and for a host whose clock is not the system's. */
void eventlog_clock(eventlog *log, double (*now)(void *context), void *context);

#ifdef __cplusplus
}
#endif

#endif
