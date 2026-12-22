// The ride's sound on raylib's audio device (see stadium/frontend.h): one stereo stream that StadiumAudio's mixer
// (stadium/audio.h) fills from raylib's audio thread. The game's thread changes the players after each tick and the
// device's thread renders them, each holding one lock that nothing else takes. The device opens when the Sound is
// first on, after the mixer has made its sounds, so the device never waits on them; with the Sound off it never opens.

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"
#include "stadium/audio.h"

struct sc_frontend_sound {
    /// The device and its stream are open; an open was tried (and is not tried again).
    bool device, tried;
    AudioStream stream;
    sc_audio audio;
    fe_playlist playlist;
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
/// The sound the device's callback mixes (raylib's callbacks take no context).
static sc_frontend_sound *mixing;

/// raylib's audio thread asks for frames: 32-bit float, left and right.
static void mix(void *buffer, unsigned int frames) {
    pthread_mutex_lock(&lock);
    if (mixing) {
        sc_audio_render(&mixing->audio, buffer, (int)frames);
    } else {
        memset(buffer, 0, sizeof(float) * 2 * frames);
    }
    pthread_mutex_unlock(&lock);
}

/// Opens the default device once: the mixer started first, then the stream, at unit gain.
static bool open_device(sc_frontend_sound *snd) {
    if (snd->device || snd->tried) {
        return snd->device;
    }
    snd->tried = true;
    fe_load_music(&snd->audio, &snd->playlist);
    if (!sc_audio_start(&snd->audio)) {
        return false;
    }
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        return false;
    }
    snd->stream = LoadAudioStream(SC_AUDIO_RATE, 32, 2);
    if (!IsAudioStreamValid(snd->stream)) {
        CloseAudioDevice();
        return false;
    }
    // raylib mixes a stream at its centre pan by its pan law, 0.6875 on each channel: the stream's volume undoes it, so
    // the device has the mixer's own frames.
    float right = (0.0f + 1.0f) / 2.0f, left = 1.0f - right;
    SetAudioStreamVolume(snd->stream, 1.0f / (0.5f * left * (3.0f - left * left)));
    pthread_mutex_lock(&lock);
    mixing = snd;
    pthread_mutex_unlock(&lock);
    SetAudioStreamCallback(snd->stream, mix);
    PlayAudioStream(snd->stream);
    snd->device = true;
    return true;
}

sc_frontend_sound *sc_frontend_sound_open(const sc_audio_palette *palette, int output) {
    sc_frontend_sound *snd = calloc(1, sizeof *snd);
    if (!snd) {
        return NULL;
    }
    fe_playlist_init(&snd->playlist);
    sc_audio_init(&snd->audio);
    sc_audio_set_palette(&snd->audio, palette);
    sc_audio_set_output(&snd->audio, output);
    if (output != SC_AUDIO_OFF) {
        open_device(snd);
    }
    return snd;
}

void sc_frontend_sound_close(sc_frontend_sound *snd) {
    if (!snd) {
        return;
    }
    if (snd->device) {
        StopAudioStream(snd->stream);
        pthread_mutex_lock(&lock);
        mixing = NULL;
        pthread_mutex_unlock(&lock);
        UnloadAudioStream(snd->stream);
        CloseAudioDevice();
    }
    sc_audio_free(&snd->audio);
    free(snd->playlist.organ);
    free(snd);
}

bool sc_frontend_sound_playing(const sc_frontend_sound *snd) { return snd && snd->device; }

void sc_frontend_sound_output(sc_frontend_sound *snd, int output) {
    if (!snd) {
        return;
    }
    if (output != SC_AUDIO_OFF) {
        open_device(snd);
    }
    pthread_mutex_lock(&lock);
    sc_audio_set_output(&snd->audio, output);
    pthread_mutex_unlock(&lock);
}

void sc_frontend_sound_voices(sc_frontend_sound *snd, const sc_session *s) {
    if (!snd || !snd->device) {
        return;
    }
    pthread_mutex_lock(&lock);
    sc_audio_voices(&snd->audio, s);
    sc_audio_rotation *rotation = &snd->audio.rotation;
    float *next = !rotation->ready && snd->audio.output != SC_AUDIO_OFF ? rotation->next : NULL;
    pthread_mutex_unlock(&lock);

    // The callback cannot read or exchange this buffer until we publish it under the lock.
    if (next && fe_prepare_music(&snd->playlist, next)) {
        pthread_mutex_lock(&lock);
        rotation->ready = true;
        pthread_mutex_unlock(&lock);
    }
}

void sc_frontend_sound_silence(sc_frontend_sound *snd) {
    if (!snd || !snd->device) {
        return;
    }
    pthread_mutex_lock(&lock);
    sc_audio_silence(&snd->audio);
    pthread_mutex_unlock(&lock);
}

void sc_frontend_sound_palette(sc_frontend_sound *snd, const sc_audio_palette *palette) {
    if (!snd) {
        return;
    }
    pthread_mutex_lock(&lock);
    sc_audio_set_palette(&snd->audio, palette);
    pthread_mutex_unlock(&lock);
}

sc_audio_palette sc_frontend_palette(const sc_frontend *f) {
    const sc_cast_package *cast = fe_frontend_cast(f);
    return cast ? sc_audio_palette_make(cast->audio) : sc_audio_palette_baseline();
}
