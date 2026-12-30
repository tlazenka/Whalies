/*
 * Whaley -- a game of the log at one moment, as tables: for whoever asks the log.
 *
 *     SELECT * FROM moment;                      the last game, as far as it has got: also one that is being played just now
 *     SELECT * FROM moment(26, 600);             session 26, after ten seconds
 *     SELECT line FROM letters(26, 600);         the same in letters
 *
 * Nothing of that is in the file. The game is played again from what the log has of it (whaley_replay.h), whenever somebody asks.
 */
#ifndef WHALEY_TABLES_H
#define WHALEY_TABLES_H

#include <stdbool.h>

#include <sqlite3.h>

/* Adds both to a connection, for as long as that is open. */
bool whaley_tables(sqlite3 *log);

#endif
