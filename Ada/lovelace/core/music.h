/*
 * A piano that plays from a MIDI file while somebody types: Chopin's Nocturne in E flat, op. 9 no. 2, for Ada, and for
 * others what they bring.
 *
 * The strings are computed as they sound, so there is no recording in the program, and the notes can be drawn as the
 * holes of the card that they are played from. Plain C99, no library, and no clock: it plays as many samples as it is
 * asked for.
 */
#ifndef ADA_MUSIC_H
#define ADA_MUSIC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct music music;

/* Keeps nothing of `file`. NULL if that can't be read. */
music *music_open(const unsigned char *file, size_t size, int rate);
void music_close(music *m);

double music_length(const music *m);               /* seconds. After a pause it begins again. */

double music_at(const music *m);
void music_seek(music *m, double seconds);
void music_play(music *m, bool on);                /* off, the time stands still. What music_key() makes is heard. */
void music_render(music *m, int16_t *left_and_right, int frames);

/* Somebody strikes a key of this piano: the pitch, from 1 to 127 how loud, and for how many seconds. It is heard at once, whether the music
 * plays or not. */
void music_strike(music *m, int pitch, int loud, double seconds);

/* What else there is to hear: a key that is pressed, and a hole that is punched. Both sound with the next samples. */
void music_key(music *m);
void music_punch(music *m);

#endif
