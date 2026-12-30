/*
 * What there is to hear: the nocturne, or what is played at another desk, and the small sounds of paper. On raylib's audio
 * device, which whoever has the window opens.
 */
#ifndef ADA_SOUND_H
#define ADA_SOUND_H

#include <stdbool.h>

#include "music.h"

music *sound_open(void);                           /* the piano, or NULL if it can't be made. It needs no device. */
music *sound_beside(const unsigned char *midi, size_t size);   /* and the same at the other desk, with that to play from */
void sound_close(void);

/* Once in a frame. Without `live` nothing is heard, and the music goes on from where it would be by then. Only one of the two plays, 0 for
 * hers and 1 for that of the other desk, and the other one waits. */
void sound_frame(int which, bool playing, bool key, bool punch, bool live, float seconds);
void sound_seek(int which, double at);             /* From there on that one plays when it is its turn. */
void sound_strike(int which, int pitch, int loud, double seconds);     /* one key of it: music_strike() */

#endif
