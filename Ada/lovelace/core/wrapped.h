/*
 * Scrubapped: a document with statistics of the log, each of them a table or a bar chart.
 *
 * They are in the documents of the table ui, as `cards`. Each has a title, SQL, and what is made of its rows. One that has no rows yet is
 * left out.
 */
#ifndef ADA_WRAPPED_H
#define ADA_WRAPPED_H

#include <stdbool.h>
#include <stddef.h>

#include <sqlite3.h>

#include "ask.h"
#include "look.h"

typedef struct {
    char game[48], id[48];                         /* whose it is: the game whose document it is in, or another one that it names */
    char *title, *sql;
    bool chart;                                    /* a bar for each row, with the label from one column and the number from another */
    int label, number;                             /* these columns, if it is one */
    answer answer;
} wrap;

typedef struct {
    wrap *list;
    int n;
} wrapped;

/* One of them from its JSON, which is in the document of `game`. False if its SQL gives no row: `why` then has the error, or nothing if
 * there is none. An older one, with `eyebrow` in place of `title`, is a table. */
bool wrap_card(wrap *it, sqlite3 *db, const char *json, const char *game, char *why, size_t size);
void wrap_free(wrap *it);

void wrapped_load(wrapped *w, sqlite3 *db, const look *l);
void wrapped_free(wrapped *w);

#endif
