/*
 * What a game has put into the log beside the tables that every log has (log/eventlog.sql): tables of what its events
 * are about. They can be asked like the others, and nobody writes to them while a game is played.
 *
 * What a table is for is the first remark in its definition:
 *
 *     CREATE TABLE painting ( -- What hangs in the six levels.
 *
 * A game can also have tables that aren't in the file, but are worked out when somebody asks them: virtual tables, in temp. The desk lists those
 * that have such a remark.
 */
#ifndef ADA_STORE_H
#define ADA_STORE_H

#include <stdbool.h>

#include <sqlite3.h>

enum { STORE = 20 };

typedef struct { char name[32], says[120], columns[120]; } store_table;

int store_load(sqlite3 *db, store_table tables[STORE]);        /* how many there are */

/* Whoever teaches something else than the log puts his own tables beside it, in a database that is attached. He says what they are, if
 * `tables` isn't NULL, and returns how many. With `part` it is only a part of what is in them. 0 if that can't be done. */
typedef int (*store_bring)(sqlite3 *db, bool part, store_table tables[STORE]);
bool store_copy(sqlite3 *from, sqlite3 *to);                   /* all of them, with what is in them */
/* Where a table has a name for each of its rows, as many rows more, which are made up: whatever such a row says is said by one that was
 * there, but not all of it by the same. And where it has a number for each, the last fifth of them less. */
bool store_vary(sqlite3 *db);

#endif
