/*
 * What a MIDI file says: the notes, and when the tempo, the bars and the pedal change. Nothing is played here. The piano that plays
 * from it is music.h, and tunes.h makes tables of it.
 */
#ifndef ADA_MIDI_H
#define ADA_MIDI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t tick, length;
    int pitch, loud;                               /* 60 is the middle c. From 1 to 127. */
    int track, channel;                            /* both from 0 */
    bool piano;                                    /* or else it is for something that isn't struck with keys */
} midi_note;

typedef struct { uint32_t tick; double value; } midi_change;           /* the microseconds of a quarter, or 1 if the pedal is down */
typedef struct { uint32_t tick; int beats, unit; } midi_bars;          /* from there on 12/8, for one */

enum { MIDI_NAME = 40 };
typedef struct {
    unsigned division;                             /* so many ticks are a quarter */
    int tracks;
    char (*names)[MIDI_NAME];                      /* what each track is called, or "" */
    midi_note *notes;                              /* as they are in the file: one track after the other */
    midi_change *tempos, *pedal;
    midi_bars *bars;
    int n, tempo_count, pedal_count, bar_count;
    int sharps;                                    /* of the key that it begins in. Flats are less than 0. */
    bool minor;
} midi;

/* Keeps nothing of `bytes`. A voice that whoever wrote it down has muted is left out. False if it can't be read. */
bool midi_read(midi *m, const unsigned char *bytes, size_t size);
void midi_free(midi *m);

double midi_seconds(const midi *m, uint32_t tick);             /* from the beginning */

#endif
