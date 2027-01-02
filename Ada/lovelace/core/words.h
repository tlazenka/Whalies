/*
 * The words of SQL: what a statement is made of, and which word may come next. And what may come next in a script, whose language is the game's.
 */
#ifndef ADA_WORDS_H
#define ADA_WORDS_H

#include <stdbool.h>

#include <sqlite3.h>

typedef enum { WORD_KEYWORD, WORD_NAME, WORD_FUNCTION, WORD_TEXT, WORD_NUMBER, WORD_SIGN, WORD_REMARK, WORD_OPEN } word_kind;
/* WORD_OPEN is a text whose second quote is missing. */

typedef struct {
    int at, n;                                     /* its bytes in the statement */
    word_kind kind;
} word;

/* The words of a statement, without the space between them. Returns how many there are, and gives as many as fit. */
int words_of(const char *sql, word *words, int cap);
bool word_is(const char *sql, const word *w, const char *what);        /* in small letters or large */

extern const char *const sql_keywords[], *const sql_functions[];
extern const int sql_keyword_count, sql_function_count;

/* What may come next at a place in a statement, the likeliest first. A word that ends there may be half written, unless
 * it is known to be whole. */
enum { SUGGESTIONS = 32 };
typedef struct {
    char shown[64];                                /* on the key */
    char text[128];                                /* what it writes */
    word_kind kind;
} suggestion;

typedef struct {
    suggestion list[SUGGESTIONS];
    int n;
    int from;                                      /* they stand for what is written from here to the cursor */
} suggestions;

/* `writes` are the tables that can be changed, with NULL after the last, or NULL if that is only the interface. */
void suggest(sqlite3 *db, const char *sql, int cursor, bool whole, const char *const *writes, suggestions *out);
/* The same for somebody who looks for words on a shelf: those that begin like the one before the cursor, and are there */
void suggest_words(sqlite3 *db, const char *typed, int cursor, suggestions *out);
/* And for a text in another language, which `read` cuts into words as words_of() does it with SQL: its usual words, the likeliest first and NULL after
 * the last, and the names that are in the text already */
typedef int (*words_reader)(const char *text, word *words, int cap);
void suggest_usual(const char *text, int cursor, bool whole, const char *const *usual, words_reader read, suggestions *out);

#endif
