/*
 * Asking the log: one statement of SQL from somebody who is learning it, what it gives, and what to say if it doesn't.
 *
 * Everything can be read. Nothing can be changed but ui.document, which is the interface, and what a teacher has laid on
 * the table to be written on. That is what may() and may_look() of SlopBlaster do for its worlds (llm-Whalies,
 * SlopBlaster/runtime/slop.c), with a few tables to change instead of none.
 */
#ifndef ADA_ASK_H
#define ADA_ASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <sqlite3.h>

enum { ASK_COLUMNS = 32, ASK_ROWS = 400 };         /* so many are kept to be shown. All of them are counted and compared. */

typedef enum { CELL_NULL, CELL_INTEGER, CELL_REAL, CELL_TEXT, CELL_BLOB } cell_type;

typedef struct {
    cell_type type;
    double number;                                 /* of an integer or a real */
    char *text;                                    /* as it is shown; "" for a null */
} cell;

typedef struct {
    int columns, rows;                             /* what is kept */
    int64_t all;                                   /* the rows that there were */
    char *names[ASK_COLUMNS];
    cell *cells;                                   /* row by row */
    /* What it takes to compare two of them without keeping them: sums over the rows, which don't mind the order, and
     * chains along the rows, which do. */
    uint64_t rows_sum, sum[ASK_COLUMNS], chain[ASK_COLUMNS];
} table;

typedef struct {
    bool good;                                     /* it has run. If not, error says why, and advice what may help. */
    bool update;                                   /* it was there to change something, */
    int changed;                                   /* which are so many rows, maybe none, */
    char table[32];                                /* of this table, */
    const char *did;                               /* and what it has done to them: "changed", "added", "deleted" */
    table rows;
    bool empty;                                    /* there was no statement */
    char error[300], advice[300];
    int at;                                        /* the byte of the statement that the error is about, or -1 */
} answer;

/* Runs one statement. `a` is freed first, so it has to be zero, or an answer from before. */
void ask(sqlite3 *db, const char *sql, answer *a);

/* The same where more can be changed than the interface */
typedef struct {
    const char *const *tables;                     /* these. NULL comes after the last of them. */
    void (*before)(void *context);                 /* is called when a statement has been read, and is about to change one. Or NULL */
    void *context;
} changing;
void ask_to_change(sqlite3 *db, const char *sql, const changing *what, answer *a);       /* NULL: ask() */
/* The same as ask(), for somebody who wants all of the rows: `row` is called for each, and once before the first, with `names`, for the names of
 * the columns. */
void ask_all(sqlite3 *db, const char *sql, void (*row)(void *context, sqlite3_stmt *st, bool names), void *context, answer *a);
void answer_free(answer *a);

const cell *table_at(const table *t, int row, int column);
int table_column(const table *t, const char *name);            /* -1 if there is none of that name */

/* Whether two results are the same. Names of columns don't count, and the order of the rows only does if `order` is
 * the number of a column, from 1: then that column has to come in the same order. If they differ, `why` says how. */
bool same(const table *mine, const table *wanted, int order, char *why, size_t size);

/* The word in a list that somebody may have meant, or NULL. */
const char *nearest(const char *word, const char *const *list, int n);

/* The program's own questions, whose values are the caller's to free: the text of the first column of the first row, or
 * NULL if there is none. The parameters are strings. */
char *ask_text(sqlite3 *db, const char *sql, int parameters, const char *const *parameter);
int64_t ask_number(sqlite3 *db, const char *sql, int64_t otherwise);

char *copy_of(const char *s);

#endif
