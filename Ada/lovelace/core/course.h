/*
 * Ada's Notes: what she explains, what she asks, and whether an answer is right.
 *
 * The questions are about the log of whoever plays, so they are filled in from it when they are asked, and an answer is
 * compared with what the reference gives on the same log. A log that is young has few rows, and on few rows a wrong
 * question gives the right ones easily. So both are asked again of a log that is made up for it (course_open), with
 * all kinds of events in it, and only an answer that fits there as well is right.
 *
 * Some questions are answered by changing something. Each of them has a scene, which is set again for every try, and it
 * counts what is there in the end. And there may be somebody else who is faster.
 */
#ifndef ADA_COURSE_H
#define ADA_COURSE_H

#include <stdbool.h>

#include <sqlite3.h>

#include "ask.h"
#include "eventlog.h"
#include "store.h"

enum { NOTES = 14, QUESTIONS = 8, HINTS = 4, PARAGRAPHS = 6, BUTS = 3 };

typedef struct {
    char *asks, *with, *answer, *check, *then, *hint[HINTS];
    int hints, order;
    bool written;                                  /* the answer is there already, to be run */
    /* If something has to be changed. All of it is SQL. */
    char *scene, *meanwhile;                       /* how it is before that, and what somebody else does to it at the last moment. NULL if nobody does. */
    char *look, *show;                             /* what counts then, and what is worth seeing of it if the answer has no rows itself */
    bool returns;                                  /* it is also asked what comes back */
    struct { char *is_so, *says; } but[BUTS];      /* what she says if it is wrong in a way that one can foresee: a question that gives 1, and that */
    int buts;
} question;

typedef struct {
    char id[24], title[64];
    char look[48];                                 /* the game whose colours it has, or "" */
    char *says[PARAGRAPHS], *example;
    char *quote, *quote_from;                      /* the words of an author, and where they are from: "Ada Lovelace, Note B, 1843". Or NULL */
    int paragraphs, n;
    question questions[QUESTIONS];
} note;

typedef struct {
    note notes[NOTES];
    int n;
    const char *const *writes;                     /* the tables that can be changed */
    eventlog *made_up;                             /* the other log */
    bool brought;                                  /* and the questions are about what somebody has brought, instead of what is logged */
} course;

/* From the JSON of course/notes.json, with the documents of the log for what is made up. Beside the made up log are a part of the tables
 * that somebody `brings`, if that isn't NULL. `writes` are those of them that can be changed, with NULL after the last, or NULL for none. */
bool course_open(course *c, sqlite3 *db, const char *json, store_bring brings, const char *const *writes);
void course_close(course *c);

/* A question with its blanks filled in */
typedef struct {
    char *asks, *answer, *hint[HINTS];
    int hints;
} asked;
void question_ask(const question *q, sqlite3 *db, asked *a);           /* `a` is freed first. It sets the scene, too. */
void question_free(asked *a);

/* Runs what somebody has written, like ask(). If it changes something, the scene is set before. */
void question_run(const course *c, const question *q, sqlite3 *db, const char *sql, answer *given);
/* Whether that answers the question. `says` is what Ada says to it. What is changed and right stays, and otherwise the scene is set again. */
bool question_right(const course *c, const question *q, const asked *a, sqlite3 *db, const char *sql, const answer *given, char *says, size_t size);

/* {name} becomes the value of that name, and {name?one|many} one of the two, the first if the value is 1. What has no
 * value stays. The caller's to free. */
char *fill(const char *template, int n, const char *const *names, const char *const *values);

#endif
