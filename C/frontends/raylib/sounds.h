/*
 * Whaley -- what the game asks to be heard, on raylib's audio device: for its own window, and for one that has it among others.
 * Whoever has the window opens the device.  Every function takes NULL, for a game without a sound.
 */
#ifndef WHALEY_SOUNDS_H
#define WHALEY_SOUNDS_H

#include <stdbool.h>

#include "whaley.h"

typedef struct whaley_sounds whaley_sounds;

/* The folder with the game's sounds, which are loaded on first use. A file that isn't there is not heard. */
whaley_sounds *whaley_sounds_create(const char *resources);
void whaley_sounds_destroy(whaley_sounds *s);          /* must run before CloseAudioDevice() */

/* What whaley_poll_event() has: nothing comes of an event that is about something else. */
void whaley_sounds_play(whaley_sounds *s, const whaley_event *event);
/* In every frame, so that the music goes on */
void whaley_sounds_frame(whaley_sounds *s);

/* The app isn't active: the music stops, and goes on from there afterwards. */
void whaley_sounds_hold(whaley_sounds *s, bool hold);
/* Whether the two long pieces are heard at all. The game doesn't hear of it, and picks them up where they would go on. False if there is none
 * to hear: nothing has been played yet, or its file isn't there. */
bool whaley_sounds_music(whaley_sounds *s, bool on);

#endif
