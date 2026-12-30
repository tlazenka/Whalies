/*
 * Music as tables, so that it can be asked like everything else. A MIDI file has every note in it, and when it is struck. So each of them
 * is a row here, and the rest is worked out from these:
 *
 *     tune      the pieces that are there
 *     note      every note: whose voice it is, in which bar and on which beat, how high, how long and how loud
 *     part      each voice as one line of notes, with the step from the one before. Of notes that are struck at once the highest counts
 *     chord     what the accompaniment comes to on each beat, by its name. NULL is for one that has none here.
 *     melody    an index of words (FTS5). For each note of a voice, and for each chord, it has what follows
 *
 * To an index a melody is a text, if it is written down as one. A step from one note to the next is a word: up9, down2, or same, in half
 * steps. So a phrase is found in whatever key it is, and with a star, as in up*, by its shape alone. If there is a mistake in it, the index
 * doesn't find it. tunes_find() does, which goes along the parts note by note.
 */
#ifndef ADA_TUNES_H
#define ADA_TUNES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <sqlite3.h>

#include "store.h"

/* The notes of one track and channel of the file are a voice. The one that has `chords` is what these are read from. */
typedef struct { int track, channel; const char *name; bool chords; } tune_voice;
enum { TUNE_VOICES = 16, TUNE_TABLES = 5, TUNE_MELODY = 40 };

typedef struct {
    const char *title, *who;
    int year;                                      /* 0 if that isn't known, and NULL for who */
    const unsigned char *midi;
    size_t size;
    tune_voice voices[TUNE_VOICES];                /* and `name` is NULL after the last of them */
} tune;

/* Makes them in a database that this connection has under the name `schema`: "main", or one that is attached. If `part` is true every
 * third bar stays away, so that a question which is right only by luck can be found out. The list has NULL after the last. */
bool tunes_make(sqlite3 *db, const char *schema, const tune *const *list, bool part);

/* In memory, and beside what this connection has open already. Returns how many tables there are, and what they are for if `tables` isn't
 * NULL; 0 if that can't be done, or there is no list. And away again, if no statement is asking them. */
int tunes_beside(sqlite3 *db, const tune *const *list, bool part, store_table *tables);
void tunes_away(sqlite3 *db);

/* The question where a melody is, in whatever key, with at most so many mistakes: a wrong note, a missing one, or one too many. `pitch` has
 * its notes. An answer has the tune, the voice, the bar and the beat, `until` for when its last note is struck, and the mistakes. The best
 * come first. NULL if there are too few notes to look for, which is less than three more than mistakes, or too many. The caller's to free. */
char *tunes_find(const int *pitch, int n, int mistakes);
int tunes_pitch(const char **s);                   /* The next note of a text such as "Bb4 G5 F#5", or -1 */

/* And the places themselves, the best first, each of them once. Returns how many there are, at most `cap`. */
typedef struct {
    int64_t part, note;                            /* where it begins: the row there, */
    char tune[120], voice[60];
    int bar;
    double beat, at, until;                        /* and in seconds, to the last note that was right */
    int mistakes;
} tune_place;
int tunes_places(sqlite3 *db, const int *pitch, int n, int mistakes, tune_place *out, int cap);

#endif
