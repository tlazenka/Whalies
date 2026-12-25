/* The native audio against SDL_mixer's real decoders and its dummy device, without a GPU.
 * Usage from Scala: cc -std=c11 tools/test_audio.c $(pkg-config --cflags --libs
 * sdl2 SDL2_mixer) -o target/test-audio && target/test-audio target/assets
 */
#include "../native/src/main/resources/scala-native/whaley_audio.c"
#include <math.h>
#include <stdio.h>
#include <stdatomic.h>

static atomic_int rendered_samples;

static void count_samples(void *unused, Uint8 *stream, int length) {
    (void)unused;
    const Sint16 *samples = (const Sint16 *)stream;
    for (int index = 0; index < length / (int)sizeof(*samples); ++index) {
        if (samples[index] != 0) {
            atomic_fetch_add(&rendered_samples, 1);
            break;
        }
    }
}

static void require_audio(int passed, const char *message) {
    if (!passed) {
        fprintf(stderr, "Audio check failed: %s (%s; %s)\n", message, whaley_audio_error(), SDL_GetError());
        exit(1);
    }
}

static double music_position(WhaleyAudio *audio) { return Mix_GetMusicPosition(audio->music); }

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <asset directory>\n", argv[0]);
        return 2;
    }
    /* Sounds.Effects */
    const char *effects[] = {"bounce01.wav", "flame01.wav", "jump01.wav", "coin01.wav",
                             "goal01.wav", "bg01.mp3", "knock.mp3", "pause01.wav"};
    enum { COIN = 3, KNOCK = 6, EFFECTS = 8 };
    char path[4096];
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    WhaleyAudio *audio = whaley_audio_open(EFFECTS);
    require_audio(audio != NULL, "the dummy device opens, with MP3");
    Mix_SetPostMix(count_samples, NULL);
    for (int index = 0; index < EFFECTS; ++index) {
        SDL_snprintf(path, sizeof(path), "%s/%s", argv[1], effects[index]);
        require_audio(whaley_audio_load(audio, index, path) == 0, effects[index]);
        atomic_store(&rendered_samples, 0);
        int voice = whaley_audio_play(audio, index, 128);
        require_audio(whaley_audio_is_playing(audio, voice), effects[index]);
        SDL_Delay(150);
        require_audio(atomic_load(&rendered_samples) > 0, effects[index]);
        whaley_audio_stop(audio, voice);
        require_audio(!whaley_audio_is_playing(audio, voice), "a stopped effect is silent");
    }
    SDL_snprintf(path, sizeof(path), "%s/no such file.wav", argv[1]);
    require_audio(whaley_audio_load(audio, KNOCK, path) != 0, "a missing file is reported");
    require_audio(whaley_audio_play(audio, KNOCK, 128) == 0, "and is not played");

    int first = whaley_audio_play(audio, COIN, 64);
    int second = whaley_audio_play(audio, COIN, 128);
    require_audio(Mix_Playing(-1) == 2, "coins ring over each other");
    require_audio(Mix_Volume(first % CHANNELS, -1) == 64, "each at its own volume");
    whaley_audio_stop(audio, first);
    require_audio(whaley_audio_is_playing(audio, second), "stopping one leaves the other");
    for (int index = 0; index < CHANNELS; ++index) whaley_audio_play(audio, COIN, 128);
    require_audio(Mix_Playing(-1) == CHANNELS && !whaley_audio_is_playing(audio, second), "with all channels taken the oldest gives way");
    Mix_HaltChannel(-1);

    for (int track = 0; track < 2; ++track) {
        SDL_snprintf(path, sizeof(path), "%s/%s.mp3", argv[1], track == 0 ? "A" : "B");
        require_audio(whaley_audio_music(audio, path) == 0, path);
        SDL_Delay(150);
        whaley_audio_music_playing(audio, 0);
        double paused = music_position(audio);
        require_audio(Mix_PausedMusic() && paused > 0, "music pauses");
        SDL_Delay(100);
        require_audio(fabs(music_position(audio) - paused) < 0.03, "and stays where it is");
        whaley_audio_music_playing(audio, 1);
        SDL_Delay(100);
        require_audio(!Mix_PausedMusic() && music_position(audio) > paused, "and goes on from there");
        whaley_audio_suspend(audio, 1);
        require_audio(Mix_PausedMusic(), "a window that is not active is silent");
        whaley_audio_suspend(audio, 0);
        require_audio(!Mix_PausedMusic(), "until it is again");
    }
    require_audio(Mix_SetMusicPosition(Mix_MusicDuration(audio->music) - 0.1) == 0, "seek near the end");
    SDL_Delay(500);
    require_audio(!Mix_PlayingMusic(), "music plays once");
    whaley_audio_music_playing(audio, 1);
    require_audio(Mix_PlayingMusic(), "and starts over when the menu comes back");
    Mix_SetPostMix(NULL, NULL);
    whaley_audio_close(audio);
    puts("Audio passed: ten decoders, PCM output, overlap, volume, channels that run out, pause, focus and a track that ends.");
    return 0;
}
