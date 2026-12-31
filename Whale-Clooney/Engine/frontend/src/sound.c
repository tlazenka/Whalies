// The ride's sound on raylib's audio device (see stadium/frontend.h): one stereo stream that StadiumAudio's mixer
// (stadium/audio.h) fills from raylib's audio thread. The game's thread changes the players after each tick and the
// device's thread renders them, each holding one lock that nothing else takes. The device opens when the Sound is
// first on, after the mixer has made its sounds, so the device never waits on them; with the Sound off it never opens.

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"
#include "stadium/audio.h"
#include "whaley.h"

/// One source per gameplay effect, as in Whaley. A cursor at the end is idle.
typedef struct fe_effect {
    float *samples;
    unsigned frames, cursor;
} fe_effect;

struct sc_frontend_sound {
    /// The device and its stream are open; an open was tried (and is not tried again); the device was not open before, so it is closed here.
    bool device, tried, own;
    AudioStream stream;
    sc_audio audio;
    fe_playlist playlist;
    char whaley_dir[1024];
    fe_effect effects[WHALEY_SND_GOAL + 1];
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
/// The sound the device's callback mixes (raylib's callbacks take no context).
static sc_frontend_sound *mixing;

static void load_effects(sc_frontend_sound *snd) {
    for (int i = WHALEY_SND_BOUNCE; i <= WHALEY_SND_GOAL; i++) {
        Wave wave = LoadWave(TextFormat("%s/%s", snd->whaley_dir, whaley_sound_file(i)));
        if (IsWaveValid(wave) && wave.channels == 1 && wave.sampleRate == SC_AUDIO_RATE) {
            snd->effects[i] = (fe_effect){LoadWaveSamples(wave), wave.frameCount, wave.frameCount};
        }
        UnloadWave(wave);
    }
}

static void stop_effects(sc_frontend_sound *snd) {
    for (int i = WHALEY_SND_BOUNCE; i <= WHALEY_SND_GOAL; i++) {
        snd->effects[i].cursor = snd->effects[i].frames;
    }
}

/// Use the contacts accepted by Stadium so a replay plays the same effects as the live board.
static void play_effects(sc_frontend_sound *snd, const sc_whaley_snapshot *w) {
    for (int i = 0; i < w->event_count; i++) {
        const sc_whaley_event *event = &w->events[i];
        int id;
        switch (event->kind) {
        case SC_WHALEY_BUBBLE_CONTACT: id = event->bounced ? WHALEY_SND_JUMP : WHALEY_SND_BOUNCE; break;
        case SC_WHALEY_COIN: id = WHALEY_SND_COIN; break;
        case SC_WHALEY_DIED: id = WHALEY_SND_FLAME; break;
        case SC_WHALEY_GOAL: id = WHALEY_SND_GOAL; break;
        default: continue;
        }
        fe_effect *effect = &snd->effects[id];
        // Only coins restart a playing source. A held bubble can touch Whaley every tick.
        if (effect->samples && (id == WHALEY_SND_COIN || effect->cursor == effect->frames)) {
            effect->cursor = 0;
        }
    }
}

/// raylib's audio thread asks for frames: 32-bit float, left and right.
static void mix(void *buffer, unsigned int frames) {
    pthread_mutex_lock(&lock);
    if (mixing) {
        sc_audio_render(&mixing->audio, buffer, (int)frames);
        float *out = buffer;
        for (int i = WHALEY_SND_BOUNCE; i <= WHALEY_SND_GOAL; i++) {
            fe_effect *effect = &mixing->effects[i];
            for (unsigned f = 0; f < frames && effect->cursor < effect->frames; f++) {
                float sample = effect->samples[effect->cursor++] * SC_AUDIO_CUE_VOLUME;
                out[2 * f] = fminf(1, fmaxf(-1, out[2 * f] + sample));
                out[2 * f + 1] = fminf(1, fmaxf(-1, out[2 * f + 1] + sample));
            }
        }
    } else {
        memset(buffer, 0, sizeof(float) * 2 * frames);
    }
    pthread_mutex_unlock(&lock);
}

/// Opens the default device once, unless the program has it open already: the mixer started first, then the stream, at unit gain.
static bool open_device(sc_frontend_sound *snd) {
    if (snd->device || snd->tried) {
        return snd->device;
    }
    snd->tried = true;
    fe_load_music(&snd->audio, &snd->playlist);
    if (!sc_audio_start(&snd->audio)) {
        return false;
    }
    snd->own = !IsAudioDeviceReady();
    if (snd->own) {
        InitAudioDevice();
    }
    if (!IsAudioDeviceReady()) {
        return false;
    }
    snd->stream = LoadAudioStream(SC_AUDIO_RATE, 32, 2);
    if (!IsAudioStreamValid(snd->stream)) {
        if (snd->own) {
            CloseAudioDevice();
        }
        return false;
    }
    load_effects(snd);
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

sc_frontend_sound *sc_frontend_sound_open(const sc_audio_palette *palette, int output, const char *assets) {
    sc_frontend_sound *snd = calloc(1, sizeof *snd);
    if (!snd) {
        return NULL;
    }
    snprintf(snd->whaley_dir, sizeof snd->whaley_dir, "%s", fe_whaley_resources(assets));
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
        if (snd->own) {
            CloseAudioDevice();
        }
    }
    sc_audio_free(&snd->audio);
    for (int i = WHALEY_SND_BOUNCE; i <= WHALEY_SND_GOAL; i++) {
        UnloadWaveSamples(snd->effects[i].samples);
    }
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
    if (output == SC_AUDIO_OFF) {
        stop_effects(snd);
    }
    pthread_mutex_unlock(&lock);
}

void sc_frontend_sound_music(sc_frontend_sound *snd, bool on) {
    if (!snd) {
        return;
    }
    pthread_mutex_lock(&lock);
    sc_audio_mute_music(&snd->audio, !on);
    pthread_mutex_unlock(&lock);
}

void sc_frontend_sound_voices(sc_frontend_sound *snd, const sc_session *s) {
    if (!snd || !snd->device) {
        return;
    }
    pthread_mutex_lock(&lock);
    sc_audio_voices(&snd->audio, s);
    if (snd->audio.output != SC_AUDIO_OFF) {
        play_effects(snd, &s->snapshot.ride.whaley);
    }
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
    stop_effects(snd);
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
