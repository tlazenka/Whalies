/*
 * A piece of music note by note: what there is to say about each of them, in the order in which they are struck. It is all from the tables
 * of tunes.h, and what a note is filtered by is a WHERE, so it can be asked in the Engine as well.
 */
#ifndef ADA_SCORE_H
#define ADA_SCORE_H

#include <stdbool.h>
#include <stdint.h>

#include <sqlite3.h>

#include "tunes.h"

typedef struct {
    int64_t id;
    double at, lasts, beat;
    int bar, pitch, loud;
    char name[8];
    const char *voice;
    int step;                                      /* half steps from the note before it in its voice */
    char before[8];                                /* what that is called: "" for the first of all, */
    bool on_line;                                  /* and this is one of those that this goes by: the highest of what its voice strikes at once */
    int chord;                                     /* what the accompaniment comes to then: which one of the chords, or -1 */
} score_note;

typedef struct { double at; char name[16], degree[16]; int root; } score_chord;        /* name is "" if it has none, and root is 0 to 11 from C up, or -1 */

typedef struct {
    const tune *of;                                /* NULL as long as there is nothing */
    char key[32];
    double seconds;
    int bars;                                      /* the number of the last one */
    score_note *notes;                             /* all of them, */
    int all;
    int *list, n;                                  /* and which of them are shown */
    score_chord *chords;
    int chord_n;
    double *bar_at;                                /* when each bar begins, from 0 on */
    int low, high;                                 /* the lowest pitch, and the highest */
    bool flats;                                    /* a black key is called by the white one above it */
    bool filtered;
    char where[900], description[240];
} score;

/* From the tables tunes.*. False if they don't have it. */
bool score_open(score *s, sqlite3 *db, const tune *of);
void score_close(score *s);

/* The last note of the list that has been struck by then, counted from 0, and the last chord. Before the first it is the first. */
int score_at(const score *s, double seconds);
int score_place(const score *s, int64_t id);       /* where that note is in the list, or the one that comes after it, if it isn't there */

/* What there is to say about a note. `where` is what a filter by it would be, and "" if there is none. */
typedef struct { const char *label; char shown[90], where[240], description[120]; } score_field;
enum { SCORE_FIELDS = 9 };
int score_fields(const score *s, const score_note *it, score_field out[SCORE_FIELDS]);

/* Only the notes for which that is so, as SQL about a row of the table note. False if there are none, and then nothing has changed. */
bool score_filter(score *s, sqlite3 *db, const char *where, const char *description);
void score_clear(score *s);
/* Only those where this melody begins, with at most one mistake in it: tunes_places(). Returns how many there are, and with none it is as before. */
int score_find(score *s, sqlite3 *db, const int *pitch, int n);
char *score_sql(const score *s);                   /* the question that the list is. The caller's to free. */

void score_name(const score *s, int pitch, char to[8]);    /* what a key is called in this piece: Eb5, or D#5 */

#endif
