/*
 * What there is to hear (see sound.h).
 */
#include "sound.h"

#include <math.h>
#include <string.h>

#include "raylib.h"

#include "nocturne_mid.h"

enum { RATE = 44100 };
#ifdef __EMSCRIPTEN__
enum { AHEAD = 4096 };                             /* a browser has other things to do in between */
#else
enum { AHEAD = 1536 };
#endif

static struct {
    music *pianos[2];                              /* hers, and that of the other desk */
    double at[2];                                  /* where the music would be, going by the frames */
    AudioStream stream;
    int which;                                     /* of them is heard */
    bool streaming, lagging;
} sound;

music *sound_open(void)
{
    memset(&sound, 0, sizeof sound);
    sound.pianos[0] = music_open(nocturne_mid, nocturne_mid_size, RATE);
    if (sound.pianos[0] && IsAudioDeviceReady()) {
        SetAudioStreamBufferSizeDefault(AHEAD);
        sound.stream = LoadAudioStream(RATE, 16, 2);
        sound.streaming = IsAudioStreamValid(sound.stream);
        if (sound.streaming) PlayAudioStream(sound.stream);
        SetAudioStreamBufferSizeDefault(0);
    }
    return sound.pianos[0];
}

music *sound_beside(const unsigned char *midi, size_t size)
{
    music_close(sound.pianos[1]);
    return sound.pianos[1] = midi ? music_open(midi, size, RATE) : NULL;
}

void sound_close(void)
{
    if (sound.streaming) UnloadAudioStream(sound.stream);
    for (int i = 0; i < 2; i++) music_close(sound.pianos[i]);
    memset(&sound, 0, sizeof sound);
}

void sound_seek(int which, double at)
{
    sound.at[which] = at;
    sound.lagging = true;
}

void sound_strike(int which, int pitch, int loud, double seconds)
{
    if (sound.streaming) music_strike(sound.pianos[which && sound.pianos[1] ? 1 : 0], pitch, loud, seconds);
}

void sound_frame(int which, bool playing, bool key, bool punch, bool live, float seconds)
{
    static int16_t samples[AHEAD * 2];
    music *piano;
    double *at;
    if (which && !sound.pianos[1]) which = 0;
    piano = sound.pianos[which];
    at = &sound.at[which];
    if (!piano) return;
    if (playing) *at += seconds;
    if (which != sound.which) sound.lagging = true;                /* It goes on where it was when somebody left, and nothing rings on. */
    sound.which = which;
    if (!live || !sound.streaming) {
        /* It has to be somewhere, as it is also seen. */
        sound.lagging = true;
        music_seek(piano, *at);
        return;
    }
    if (sound.lagging) {
        music_seek(piano, *at);
        sound.lagging = false;
    }
    music_play(piano, playing);
    if (key) music_key(piano);
    if (punch) music_punch(piano);
    while (IsAudioStreamProcessed(sound.stream)) {
        music_render(piano, samples, AHEAD);
        UpdateAudioStream(sound.stream, samples, AHEAD);
    }
}
