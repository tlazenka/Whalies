// Synthesize every compiled MIDI performance through the game path, without an audio device.
#include <math.h>
#include <stdio.h>

#include "../frontend/src/internal.h"

static bool check_loop(fe_playlist *p) {
    // Peaks of the balanced organ performances in music.c order, allowing for differences between math libraries.
    static const float organ_peak[FE_MUSIC_TRACKS] = {.44752f, .40963f, .45899f, .48264f, .41868f, .51526f, .46908f};
    int track = p->order[p->index];
    sc_audio a;
    sc_audio_init(&a);
    if (!fe_load_music(&a, p)) {
        fprintf(stderr, "Could not synthesize music track %d\n", track);
        sc_audio_free(&a);
        return false;
    }
    sc_audio_groove_at(&a, 76, false, 0);
    bool ok = a.music && a.music->frames == FE_MUSIC_FRAMES && a.groove_player.sound == a.music && !a.groove[0];
    double energy = 0;
    float peak = 0;
    // Render across the end of the phrase in blocks that do not divide it evenly.
    for (int at = 0; ok && at < FE_MUSIC_FRAMES + 512; at += 512) {
        float block[2 * 512];
        sc_audio_groove_at(&a, 150, true, at / 512);
        sc_audio_render(&a, block, 512);
        for (int i = 0; i < 512; i++) {
            float sample = a.music->samples[(at + i) % FE_MUSIC_FRAMES] * SC_AUDIO_GROOVE_VOLUME;
            if (!isfinite(sample) || block[2 * i] != sample || block[2 * i + 1] != sample) {
                ok = false;
                break;
            }
            if (at + i < FE_MUSIC_FRAMES) {
                float raw = a.music->samples[at + i];
                energy += (double)raw * raw;
                peak = fmaxf(peak, fabsf(raw));
            }
        }
    }
    double rms = sqrt(energy / FE_MUSIC_FRAMES);
    ok = ok && fabs(rms - .143) < .0001 && fabsf(peak - organ_peak[track]) < .002f &&
         fabsf(a.music->samples[0] - a.music->samples[FE_MUSIC_FRAMES - 1]) < .03f;
    printf("%s music track %d, %d frames, RMS %.4f, peak %.4f\n", ok ? "ok" : "FAIL", track, a.music ? a.music->frames : 0, rms, peak);
    sc_audio_free(&a);
    return ok;
}

// Two shuffles, including the change between them. Check the exact frame of each handover and the first downbeat.
static bool check_rotation(void) {
    fe_playlist p;
    fe_playlist_init(&p);
    int current = p.order[0];
    sc_audio a;
    sc_audio_init(&a);
    enum { gap = 5 * SC_AUDIO_RATE };
    bool ok = fe_load_music(&a, &p) && a.rotation.next && a.rotation.duration == FE_SONG_FRAMES && !a.rotation.gap_remaining;
    sc_audio_groove_at(&a, 90, false, 0);
    unsigned seen = 0;
    float block[2 * 1024];
    for (int i = 0; ok && i < 2 * FE_MUSIC_TRACKS; i++) {
        if (i % FE_MUSIC_TRACKS == 0) {
            seen = 0;
        }
        int next = p.order[p.index];
        ok = current >= 0 && current < FE_MUSIC_TRACKS && !(seen & (1u << current)) && current != next;
        if (!ok) {
            break;
        }
        seen |= 1u << current;
        float *old = a.music->samples, *pending = a.rotation.next;
        int left = i == 0 ? FE_SONG_FRAMES : FE_SONG_FRAMES - 2;
        while (ok && left > 1) {
            if (!a.rotation.ready) {
                a.rotation.ready = fe_prepare_music(&p, pending);
            }
            int frames = left > 1024 ? 1024 : left - 1;
            sc_audio_groove_at(&a, i % 2 ? 60 : 180, true, i);
            sc_audio_render(&a, block, frames);
            left -= frames;
            ok = a.music->samples == old && a.rotation.remaining == left;
        }
        ok = ok && a.rotation.ready && !p.organ;
        sc_audio_render(&a, block, 3);
        // The last sample fades to zero. Two silent frames follow it in this same block.
        ok = ok && !a.rotation.ready && a.rotation.next == old && a.music->samples == pending &&
             a.rotation.gap_remaining == gap - 2 && a.groove_player.position == 0;
        for (int j = 0; j < 6; j++) {
            ok = ok && block[j] == 0;
        }
        // Check both channels all the way to the final silent frame, then straddle the downbeat.
        for (int rest = gap - 2; ok && rest > 1;) {
            int frames = rest > 1024 ? 1024 : rest - 1;
            sc_audio_render(&a, block, frames);
            rest -= frames;
            ok = a.rotation.gap_remaining == rest && a.rotation.remaining == FE_SONG_FRAMES && a.groove_player.position == 0;
            for (int j = 0; j < 2 * frames; j++) {
                ok = ok && block[j] == 0;
            }
        }
        sc_audio_render(&a, block, 3);
        ok = ok && block[0] == 0 && block[1] == 0 && !a.rotation.gap_remaining &&
             a.rotation.remaining == FE_SONG_FRAMES - 2 && a.groove_player.position == 2 &&
             block[2] == pending[0] * SC_AUDIO_GROOVE_VOLUME && block[3] == block[2] &&
             block[4] == pending[1] * SC_AUDIO_GROOVE_VOLUME && block[5] == block[4];
        // The two incoming frames already sounded in the block that crossed the boundary.
        current = next;
    }
    sc_audio_free(&a);
    printf("%s two seven-song shuffles, %d frames per song, %d frames between songs\n", ok ? "ok" : "FAIL", FE_SONG_FRAMES, gap);
    return ok;
}

int main(void) {
    _Static_assert(FE_MUSIC_FRAMES == 384873 && FE_MUSIC_TRACKS == 7, "seven four-bar performances");
    _Static_assert(FE_SONG_FRAMES == 1347055, "fourteen bars at 110 BPM");
    SetRandomSeed(310);
    fe_playlist p;
    fe_playlist_init(&p);
    int failures = 0;
    for (int i = 0; i < FE_MUSIC_TRACKS; i++) {
        if (!check_loop(&p)) {
            failures++;
        }
    }
    return failures || !check_rotation() ? 1 : 0;
}
