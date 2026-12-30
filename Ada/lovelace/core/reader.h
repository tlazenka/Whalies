/*
 * A shelf of texts, and somebody who looks for words on it.
 *
 * The tables are those of Cullen/shelf.h, and are beside the log if whoever teaches here has brought them: `book`, `shelf` with a row
 * for each poem and each essay, `line` with one for each of their lines, and `word`, which is an index of these. And if a poem was printed
 * again as another one, `printing` and `change` say when, and what was another line then. `proof` is one of them on a sheet from the
 * printer, with the mistakes that he has made in it, and with what has become of these.
 */
#ifndef ADA_READER_H
#define ADA_READER_H

#include <stdbool.h>
#include <stdint.h>

#include <sqlite3.h>

#include "ask.h"
#include "editor.h"

typedef struct {
    char *text;
    int part, indent;                              /* the stanza or paragraph, and how far it is set in */
    int line;                                      /* the number that it has in every printing, whatever it says there. 0 if there was only one. */
    bool changed;                                  /* in the printing before it was another line, or stood somewhere else. Only page_print() says so.
                                                    * On the sheet somebody has written there. */
} page_line;

/* A poem or an essay, all of it */
typedef struct {
    char who[24], title[160], book[80];
    char *note;                                    /* what stands below the title, or NULL */
    int year;                                      /* 0 if there is none */
    bool prose;                                    /* a line is a sentence */
    page_line *lines;
    int n;
    int at;                                        /* the line that it is open for, from 1; or 0 */
    int printing, printings;                       /* this is how it was then, of so many. 0 if it has always been the same. */
    char printed[120];                             /* in which book that was, and in which year */
    bool turned;                                   /* somebody has gone there from another one */
    bool sheet;                                    /* it isn't from the book, but from the printer */
    uint32_t serial;                               /* goes up with every other page, and with every other line */
} page;

int page_line_at(const page *p, int line);         /* where the line with that number is, from 1. 0 if this printing hasn't got it. */
/* False if there is nothing of that name, and then the page stays as it is. */
bool page_open(page *p, sqlite3 *db, const char *who, const char *title, int at);
/* The same poem as it was in another printing, open for the same line, wherever that stands now and whatever it says. False if there is
 * no such printing. */
bool page_print(page *p, sqlite3 *db, int printing);
/* The page that a row of an answer is from, at its line, as far as the row says so. False if it is from none. */
bool page_follow(page *p, sqlite3 *db, const table *t, int row);
void page_free(page *p);

/* What has been found in a line stands between these two. */
#define FOUND_FROM '\1'
#define FOUND_TO '\2'

/* What there is to see at the shelf: its books, or what is in one of them, or the lines that have been found */
typedef enum { READER_BOOKS, READER_BOOK, READER_FOUND } reader_shows;
enum { READER_ID, READER_TITLE, READER_WHO, READER_YEAR, READER_LINE, READER_MORE };        /* the columns of `rows`, each time */

typedef struct {
    editor text;                                   /* what somebody looks for */
    char *match;                                   /* and what the index was asked for that */
    char words[200];                               /* as it was typed */
    char book[80], edition[500];                   /* the one that is open: whose, from when, and where this text is from */
    reader_shows shows;
    answer rows;
    int row;                                       /* the one whose page is open, or -1 */
    page page;
} reader;

void reader_books(reader *r, sqlite3 *db);
void reader_take(reader *r, sqlite3 *db, const char *book);
/* `match` is what MATCH takes, made by sqlite3_mprintf(), and the reader's from now on. NULL finds nothing. */
void reader_search(reader *r, sqlite3 *db, const char *words, char *match);
bool reader_turn(reader *r, sqlite3 *db, int row);             /* to the page of that row */
char *reader_sql(const reader *r);                             /* the question behind it, which is the caller's to free with free() */
void reader_free(reader *r);

#endif
