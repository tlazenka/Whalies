/*
 * Countee Cullen's shelf: texts that answer one another, in tables of SQLite, with an index of all the words in them.
 *
 * The texts are in shelf/, a file for each book, and shelf.xcfilelist has their order. Whoever puts a book there adds a file that is
 * written like these, and a line to that list:
 *
 *     = Color                                              A book, and under it
 *     who: Cullen, Countee                                 whose it is, as a library writes it, or who has edited it: "(editor)",
 *     year: 1925                                           left out if there is none,
 *     printed: Harper & Brothers, New York and London
 *     text: gutenberg.org/ebooks/70543                     and where this copy is from.
 *
 *     == Heritage                                          Something in it, and under it, if there is something to say,
 *     note: For Harold Jackman                             what stands below its title, line by line,
 *     who: Cullen, Countee                                 whose it is, if not the same as the book,
 *     year: 1925                                           from when, likewise,
 *     prose                                                and that it isn't a poem. In prose a line is a sentence.
 *
 *     What is Africa to me:                                After an empty line comes all of it. Another empty line parts two stanzas
 *     Copper sun or scarlet sea,                           or paragraphs, and two spaces set a line in.
 */
#ifndef CULLEN_SHELF_H
#define CULLEN_SHELF_H

#include <stdbool.h>

#include <sqlite3.h>

/* All the files, one after the other. In a program they are a string: texts.c. */
const char *shelf_text(void);

/* Makes it in a database that this connection has under the name `schema`: "main", or one that is attached. If `part` is true every
 * third piece stays away, and some of the changes, so that a question which is right only by luck can be found out. If it can't be made,
 * that is false, and the standard error has the reason. */
bool shelf_make(sqlite3 *db, const char *schema, const char *texts, bool part);

/* In memory, and beside what this connection has open already: its tables can be asked by their names. True if they are there. And away
 * again, if no statement is asking it. */
bool shelf_beside(sqlite3 *db, const char *texts, bool part);
void shelf_away(sqlite3 *db);

/* Its tables, and what they are for */
typedef struct { const char *name, *says, *columns; } shelf_table;
enum { SHELF_TABLES = 14 };
extern const shelf_table shelf_tables[SHELF_TABLES];

/* What somebody has typed to look for, as MATCH takes it: just that if it is a question for the index, and otherwise all of its words, one
 * by one. It is the caller's to free, with sqlite3_free(). NULL if there is no word in it. */
char *shelf_match(sqlite3 *db, const char *typed);

#endif
