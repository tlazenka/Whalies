/* Whaley's small boundary with SDL_mixer 2: short effects on as many channels as there are, and one piece of music.
 * SDL_mixer allocates its own objects; Scala neither guesses their sizes nor is called from the mixing thread.
 *
 * Every time an effect is played it gets a number of its own, which is what is asked about and stopped later. A channel
 * that has been given to another effect since is left alone.
 */
#if __has_include(<SDL2/SDL.h>) && __has_include(<SDL2/SDL_mixer.h>)
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#elif __has_include(<SDL.h>) && __has_include(<SDL_mixer.h>)
#include <SDL.h>
#include <SDL_mixer.h>
#else
#error "SDL2 and SDL2_mixer headers not found. Install sdl2-compat and sdl2_mixer; check sdl2-config --cflags."
#endif
#include <stdlib.h>

enum { CHANNELS = 64 };

typedef struct WhaleyAudio {
    Mix_Chunk **effects;
    int effect_count;
    int device_open;
    int plays;
    int voices[CHANNELS];       /* what each channel played last */
    Mix_Music *music;
    int music_wanted;
    int suspended;
} WhaleyAudio;

static char whaley_error[512];

static int fail_audio(const char *operation) {
    SDL_snprintf(whaley_error, sizeof(whaley_error), "%s: %s", operation, SDL_GetError());
    return -1;
}

const char *whaley_audio_error(void) { return whaley_error; }

void whaley_audio_close(WhaleyAudio *audio) {
    if (!audio) return;
    if (audio->device_open) {
        Mix_HaltChannel(-1);
        Mix_HaltMusic();
    }
    for (int index = 0; index < audio->effect_count; ++index)
        if (audio->effects[index]) Mix_FreeChunk(audio->effects[index]);
    if (audio->music) Mix_FreeMusic(audio->music);
    free(audio->effects);
    if (audio->device_open) Mix_CloseAudio();
    Mix_Quit();
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    free(audio);
}

/* NULL without a sound device or without a decoder for MP3. */
WhaleyAudio *whaley_audio_open(int effect_count) {
    whaley_error[0] = '\0';
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fail_audio("Initializing SDL audio");
        return NULL;
    }
    WhaleyAudio *audio = calloc(1, sizeof(*audio));
    if (audio) audio->effects = calloc((size_t)effect_count, sizeof(*audio->effects));
    if (!audio || !audio->effects) {
        SDL_SetError("Out of memory");
        fail_audio("Initializing audio");
        if (audio) whaley_audio_close(audio);
        else SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return NULL;
    }
    audio->effect_count = effect_count;
    if ((Mix_Init(MIX_INIT_MP3) & MIX_INIT_MP3) != MIX_INIT_MP3) fail_audio("Loading the SDL_mixer MP3 decoder");
    else if (Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 1024) != 0) fail_audio("Opening the audio device");
    else {
        audio->device_open = 1;
        if (Mix_AllocateChannels(CHANNELS) == CHANNELS) return audio;
        fail_audio("Allocating mixer channels");
    }
    whaley_audio_close(audio);
    return NULL;
}

int whaley_audio_load(WhaleyAudio *audio, int effect, const char *path) {
    if (effect < 0 || effect >= audio->effect_count) return -1;
    if (audio->effects[effect]) Mix_FreeChunk(audio->effects[effect]);
    audio->effects[effect] = Mix_LoadWAV(path);
    return audio->effects[effect] ? 0 : fail_audio(path);
}

/* The channel a number stands for, if it still is that effect's and sounding, or -1. */
static int channel_of(WhaleyAudio *audio, int voice) {
    int channel = voice % CHANNELS;
    return voice > 0 && audio->voices[channel] == voice && Mix_Playing(channel) ? channel : -1;
}

int whaley_audio_is_playing(WhaleyAudio *audio, int voice) { return channel_of(audio, voice) >= 0; }

void whaley_audio_stop(WhaleyAudio *audio, int voice) {
    int channel = channel_of(audio, voice);
    if (channel >= 0) Mix_HaltChannel(channel);
}

/* The number of what now plays, or 0. With every channel taken, the oldest effect gives way. */
int whaley_audio_play(WhaleyAudio *audio, int effect, int volume) {
    if (effect < 0 || effect >= audio->effect_count || !audio->effects[effect]) return 0;
    int channel = Mix_GroupAvailable(-1);
    if (channel < 0) channel = Mix_GroupOldest(-1);
    if (channel < 0) channel = 0;
    Mix_Volume(channel, volume);
    if (Mix_PlayChannel(channel, audio->effects[effect], 0) < 0) return 0;
    if (audio->suspended) Mix_Pause(channel);
    audio->plays = audio->plays % 30000000 + 1;
    audio->voices[channel] = audio->plays * CHANNELS + channel;
    return audio->voices[channel];
}

/* A track that has run out starts over, as AVAudioPlayer's does when it is asked to play. */
static void apply_music(WhaleyAudio *audio) {
    if (!audio->music) return;
    if (!audio->music_wanted || audio->suspended) Mix_PauseMusic();
    else if (Mix_PlayingMusic()) Mix_ResumeMusic();
    else if (Mix_PlayMusic(audio->music, 0) < 0) fail_audio("Playing music");
}

/* From its beginning, once. */
int whaley_audio_music(WhaleyAudio *audio, const char *path) {
    Mix_HaltMusic();
    if (audio->music) Mix_FreeMusic(audio->music);
    audio->music = Mix_LoadMUS(path);
    if (!audio->music) return fail_audio(path);
    audio->music_wanted = 1;
    apply_music(audio);
    return 0;
}

void whaley_audio_music_playing(WhaleyAudio *audio, int playing) {
    audio->music_wanted = playing;
    apply_music(audio);
}

/* The app is not the active one: everything stops where it is until it is again. */
void whaley_audio_suspend(WhaleyAudio *audio, int suspended) {
    audio->suspended = suspended;
    if (suspended) Mix_Pause(-1);
    else Mix_Resume(-1);
    apply_music(audio);
}
