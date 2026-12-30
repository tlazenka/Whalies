/*
 * What somebody writes here, as it would be written for Postgres.
 *
 * Both speak SQL, and most statements are the same at either, word for word. For the others this has the statement with what is another
 * word there, and a sentence for each of these. It goes by the words alone. So it knows what people write who learn this, and leaves as
 * it is what it doesn't know.
 *
 * What is an index of words here, a table of FTS5, is a column there, of the type tsvector. On the other side of this it has the name of
 * the table, as it has for MATCH: word MATCH 'art' is word @@ to_tsquery('simple', 'art').
 */
#ifndef ADA_POSTGRES_H
#define ADA_POSTGRES_H

#include <stdbool.h>
#include <stddef.h>

#include <sqlite3.h>

#include "local.h"

typedef struct {
    const char *table;                             /* what it is called. NULL comes after the last one. */
    const char *words;                             /* how Postgres takes a text apart for it: "simple", or "english" */
    const char *columns[4];                        /* those that the table has, */
    int searched;                                  /* of which the first so many are in the index. If they are two, the first has the weight A. */
    local_phrase says;                             /* and something to be said when somebody asks it, or NULL. A table that has only this is no index. */
    const char *before;                            /* a word that is there before the first of every text, so that ^ can be asked. Or NULL */
} word_index;

enum { TWIN_SAYS = 6, TWIN_PLACES = 48 };
typedef struct {
    char *sql;                                     /* NULL if SQLite doesn't take the statement either */
    struct { int at, n; } other[TWIN_PLACES];      /* its bytes that are not the same */
    int others;
    char says[TWIN_SAYS][320];                     /* why. What is between two ` is SQL. */
    int n;
    bool refused;                                  /* and one of these says that Postgres doesn't do it */
} twin;

void twin_of(sqlite3 *db, const word_index *indexes, const char *sql, twin *t);        /* `t` is freed first */
void twin_free(twin *t);

/* Only what is looked for: as MATCH has it, and as to_tsquery() does. False if that can't be read. */
bool twin_match(const word_index *index, const char *match, char *to, size_t size);

#endif
