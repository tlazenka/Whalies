// Samplestar Analog Funk Sessions. Prepare each song on the game thread before its first downbeat.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

typedef struct music_note {
    uint16_t start, length;
    uint8_t key, velocity;
} music_note;

#include "music_notes.h"

typedef struct track {
    const music_note *notes;
    size_t count;
} track;

#define NOTES(line) {line, sizeof(line) / sizeof((line)[0])}
static const track tracks[] = {
    NOTES(purple_synth), NOTES(paisley_live), NOTES(paisley_synth), NOTES(giorgio_synth),
    NOTES(heaven_live), NOTES(earth_synth), NOTES(daft_synth)
};
#undef NOTES
_Static_assert(sizeof tracks / sizeof tracks[0] == FE_MUSIC_TRACKS, "music selection range");
_Static_assert(SC_AUDIO_RATE == 44100, "organ envelopes and delay lengths use 44.1 kHz");

#define TAU 6.28318530717958647692
#define PHASE_CYCLE 4294967296.0

// Unsigned phase wraps once per cycle. Interpolate between adjacent tonewheel samples.
static inline float sine(const float *table, uint32_t phase) {
    _Static_assert(FE_SINE_SIZE == 2048, "eleven bits of table index");
    unsigned i = phase >> 21;
    float fraction = (float)(phase & 0x1fffff) / 2097152.0f;
    return table[i] + fraction * (table[i + 1] - table[i]);
}

static float saturate(float x) {
    if (x >= 3) {
        return 1;
    }
    if (x <= -3) {
        return -1;
    }
    return x * (27 + x * x) / (27 + 9 * x * x);
}

// All seven clips specify 545455 microseconds per quarter note, 96 ticks per quarter. Round absolute times.
static int frame_at(int tick) {
    return (int)(((int64_t)tick * 545455 * SC_AUDIO_RATE + 48000000) / 96000000);
}

// Repeatable starting phases and key noise, independent of both the shuffle and the game.
static uint32_t seed(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

static void play_note(float *out, const float *table, music_note note, bool retrigger) {
    // Semitone offsets and levels of the nine drawbars, from 16' through 1'. Keys share free-running wheels.
    static const int pitch[9] = {-12, 7, 0, 12, 19, 24, 28, 31, 36};
    static const float draw[9] = {.55f, .18f, 1, .77f, .43f, .37f, .14f, .105f, .182f};
    int first = frame_at(note.start), held = frame_at(note.start + note.length) - first;
    uint32_t phase[9], speed[9], noise = seed(note.start + 1);
    for (int j = 0; j < 9; j++) {
        int wheel = note.key + pitch[j];
        double hz = 440.0 * exp2((wheel - 69) / 12.0);
        speed[j] = (uint32_t)llround(hz * PHASE_CYCLE / SC_AUDIO_RATE);
        phase[j] = seed(wheel + 345u) + speed[j] * first;
    }

    // Full third-harmonic percussion only when the previous key has been released.
    float percussion = retrigger ? .85f : .18f, click = .24f, attack = 0, release = 1;
    float low = 0, body = 0, velocity = powf(note.velocity / 120.0f, 1.6f);
    for (int n = 0; n < held + 4600; n++) {
        float tone = 0;
        for (int j = 0; j < 9; j++) {
            tone += sine(table, phase[j]) * (draw[j] + (j == 4 ? percussion : 0));
            phase[j] += speed[j];
        }
        if (n == held) {
            click = .09f;
        }
        noise = 1664525u * noise + 1013904223u;
        float white = (float)(noise >> 8) / 8388608.0f - 1;
        low += .56f * (white - low);
        body += .095f * (low - body);
        attack += .026f * (1 - attack);
        if (n >= held) {
            release *= .99785f;
        }
        // Release tails at the end of bar four carry into bar one.
        int at = first + n;
        if (at >= FE_MUSIC_FRAMES) {
            at -= FE_MUSIC_FRAMES;
        }
        out[at] += (tone * attack * release + click * (low - body)) * velocity;
        percussion *= .999695f;
        click *= .991f;
    }
}

// The rotary cabinet and room use short histories, so the dry loop can be processed in place.
enum { ROTOR = 64, HISTORY = 8192, PREROLL = 2 * SC_AUDIO_RATE, CHUNK = 4096 };

typedef struct room {
    float delay[12][3200], gain[8], damp[8], dark;
    int cursor[12];
} room;

struct fe_organ {
    int frame;
    float low, drum[ROTOR], horn[ROTOR], speaker[2][HISTORY];
    room side[2];
};

static float delay_sample(const float *line, unsigned at, float delay) {
    unsigned whole = (unsigned)delay;
    unsigned i = (at - whole) % ROTOR;
    return line[i] + (line[(i - 1) % ROTOR] - line[i]) * (delay - whole);
}

static void cabinet(struct fe_organ *o, const float *table, float dry, int frame, unsigned at) {
    float amp = saturate(.61f * dry + .009f * dry * dry);
    o->low += .105f * (amp - o->low);
    o->drum[at % ROTOR] = o->low;
    o->horn[at % ROTOR] = amp - o->low;

    // Six drum and eight counter-rotating horn turns per phrase. Re-anchor phase every 1024 frames.
    uint32_t step = (uint32_t)(PHASE_CYCLE / FE_MUSIC_FRAMES + .5);
    uint32_t base = (uint32_t)((frame & ~1023) * PHASE_CYCLE / FE_MUSIC_FRAMES) + (frame & 1023) * step;
    float chorus = 3 * sine(table, base * 52u);
    for (int side = 0; side < 2; side++) {
        uint32_t drum = base * 6u + side * 0x1b000000u;
        uint32_t horn = 0x35300000u - base * 8u + side * 0x21000000u;
        float bass = delay_sample(o->drum, at, 25 + 13 * sine(table, drum) + chorus);
        float top = delay_sample(o->horn, at, 25 + 18 * sine(table, horn) + chorus);
        o->speaker[side][at % HISTORY] = bass * (1 + .08f * sine(table, drum + 0x30000000u)) +
                                          top * (.93f + .23f * sine(table, horn + 0x30000000u));
    }
}

static const int echoes[] = {1307, 1637, 1859, 2053, 2309, 2557, 2801, 3067};

static float ambience(struct fe_organ *o, int side, unsigned at) {
    static const int diffusion[] = {601, 419, 283, 173};
    room *r = &o->side[side];
    const float *near = o->speaker[side], *far = o->speaker[1 - side];
    float in = .5f * (near[at % HISTORY] + far[at % HISTORY]);
    float reflections = .093f * near[(at - 1441 - 182 * side) % HISTORY] + .074f * far[(at - 2579 + 239 * side) % HISTORY]
                      - .052f * near[(at - 3539 - 193 * side) % HISTORY] + .044f * far[(at - 4691 + 337 * side) % HISTORY];
    r->dark += .32f * (reflections - r->dark);
    // Eight damped echoes in parallel, then four all-pass filters in series.
    float wet = 0;
    for (int d = 0; d < 8; d++) {
        float *tap = &r->delay[d][r->cursor[d]];
        r->damp[d] += .49f * (*tap - r->damp[d]);
        wet += r->damp[d];
        *tap = in + r->damp[d] * r->gain[d];
        if (++r->cursor[d] >= echoes[d] + 67 * side) {
            r->cursor[d] = 0;
        }
    }
    for (int d = 8; d < 12; d++) {
        float *tap = &r->delay[d][r->cursor[d]];
        float next = *tap - .61f * wet;
        *tap = wet + .61f * next;
        wet = next;
        if (++r->cursor[d] >= diffusion[d - 8] + 17 * side) {
            r->cursor[d] = 0;
        }
    }
    return near[at % HISTORY] + r->dark + .056f * wet;
}

static bool process_organ(fe_playlist *p, float *samples) {
    if (!p->organ) {
        p->organ = calloc(1, sizeof *p->organ);
        if (!p->organ) {
            return true; // The tonewheels still play if there is no memory for effects.
        }
        // Seed the cabinet and then the room from the end of the loop before writing bar one.
        p->organ->frame = -PREROLL - HISTORY;
        for (int side = 0; side < 2; side++) {
            for (int d = 0; d < 8; d++) {
                p->organ->side[side].gain[d] = powf(.001f, (echoes[d] + 67 * side) / (.88f * SC_AUDIO_RATE));
            }
        }
    }
    struct fe_organ *o = p->organ;
    int end = o->frame + CHUNK;
    for (; o->frame < end && o->frame < FE_MUSIC_FRAMES; o->frame++) {
        int i = o->frame < 0 ? FE_MUSIC_FRAMES + o->frame : o->frame;
        unsigned at = (unsigned)(o->frame + PREROLL + HISTORY);
        cabinet(o, p->table, samples[i], i, at);
        if (o->frame >= -PREROLL) {
            float left = ambience(o, 0, at), right = ambience(o, 1, at);
            if (o->frame >= 0) {
                samples[i] = .5f * (left + right);
            }
        }
    }
    if (o->frame < FE_MUSIC_FRAMES) {
        return false;
    }
    free(p->organ);
    p->organ = NULL;
    return true;
}

// Match the seven performances by RMS, with a soft knee for overlapping attacks.
static void balance(float *samples) {
    for (int pass = 0; pass < 2; pass++) {
        double sum = 0;
        for (int i = 0; i < FE_MUSIC_FRAMES; i++) {
            sum += (double)samples[i] * samples[i];
        }
        if (sum == 0) {
            return;
        }
        float scale = (float)((pass ? .143 : .242) / sqrt(sum / FE_MUSIC_FRAMES));
        for (int i = 0; i < FE_MUSIC_FRAMES; i++) {
            float sample = samples[i] * scale;
            samples[i] = pass ? sample : saturate(sample);
        }
    }
}

// Use raylib's generator, independent of the simulation seed and recorded inputs.
static void shuffle(fe_playlist *p, int previous) {
    for (int i = 0; i < FE_MUSIC_TRACKS; i++) {
        p->order[i] = i;
    }
    for (int i = 0; i < FE_MUSIC_TRACKS - 1; i++) {
        int j = GetRandomValue(i, FE_MUSIC_TRACKS - 1);
        int swap = p->order[i];
        p->order[i] = p->order[j];
        p->order[j] = swap;
    }
    if (p->order[0] == previous) {
        int j = GetRandomValue(1, FE_MUSIC_TRACKS - 1);
        p->order[0] = p->order[j];
        p->order[j] = previous;
    }
    p->index = 0;
    p->note = 0;
}

void fe_playlist_init(fe_playlist *p) {
    p->organ = NULL;
    shuffle(p, -1);
}

bool fe_prepare_music(fe_playlist *p, float *samples) {
    int current = p->order[p->index];
    const track *song = &tracks[current];
    if (p->note == 0) {
        memset(samples, 0, FE_MUSIC_FRAMES * sizeof(float));
        p->held_until = -1;
    }
    if (p->note < song->count) {
        music_note note = song->notes[p->note++];
        play_note(samples, p->table, note, note.start > p->held_until);
        if (note.start + note.length > p->held_until) {
            p->held_until = note.start + note.length;
        }
        return false;
    }
    if (!process_organ(p, samples)) {
        return false;
    }
    balance(samples);
    p->note = 0;
    if (++p->index == FE_MUSIC_TRACKS) {
        shuffle(p, current);
    }
    return true;
}

bool fe_load_music(sc_audio *audio, fe_playlist *p) {
    if (!audio || audio->started || !p) {
        return false;
    }
    float *samples = malloc(FE_MUSIC_FRAMES * sizeof(float));
    if (!samples) {
        return false;
    }
    for (int i = 0; i <= FE_SINE_SIZE; i++) {
        p->table[i] = (float)sin(TAU * i / FE_SINE_SIZE);
    }
    // Only the first song needs to be complete when the stream opens.
    while (!fe_prepare_music(p, samples)) {
    }
    bool ok = sc_audio_set_music(audio, samples, FE_MUSIC_FRAMES);
    free(samples);
    if (ok) {
        sc_audio_rotate_music(audio, FE_SONG_FRAMES);
    }
    return ok;
}
