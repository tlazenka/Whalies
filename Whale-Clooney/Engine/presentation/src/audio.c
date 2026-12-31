// The ride's sound (stadium/audio.h): Model/AudioPalette.swift and Model/StadiumAudio.swift in Double, line by line as
// the Swift's sample closures compute; the players, from what AVAudioEngine does with them.

#include "stadium/audio.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/session.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

const char *const sc_audio_output_names[SC_AUDIO_OUTPUTS] = {"Headphones", "Speakers", "Off"};
const char *const sc_cue_names[SC_CUES] = {"bloop", "swell", "pop", "boing", "boingOnBeat", "lock", "hotDog", "bun", "mustard", "cheer", "groan"};
const char *const sc_audio_role_names[SC_AUDIO_ROLES] = {"audio.beat", "audio.crowd", "audio.request", "audio.contact", "audio.decision", "audio.activity"};

/// Swift's min and max: the first unless the second is less, or at least as great.
static double smin(double x, double y) { return y < x ? y : x; }
static double smax(double x, double y) { return y >= x ? y : x; }
static float sminf(float x, float y) { return y < x ? y : x; }
static float smaxf(float x, float y) { return y >= x ? y : x; }

// MARK: StadiumAudio.cues

int sc_audio_cues(const sc_ride_event *events, int count, const sc_whaley_event *native, int native_count, int *out, int cap) {
    int n = 0;
    for (int i = 0; i < count; i++) {
        const sc_ride_event *e = &events[i];
        int cue = -1;
        switch (e->kind) {
        case SC_EVENT_BUBBLE: cue = SC_CUE_BLOOP; break;
        case SC_EVENT_GRABBED: cue = SC_CUE_SWELL; break;
        case SC_EVENT_POPPED: {
            // The native game's pops: its bubble contacts that popped.
            bool theirs = false;
            for (int k = 0; k < native_count && !theirs; k++) {
                theirs = native[k].kind == SC_WHALEY_BUBBLE_CONTACT && native[k].popped && native[k].id == e->id;
            }
            cue = theirs ? -1 : SC_CUE_POP;
            break;
        }
        case SC_EVENT_HOP: cue = e->flag ? SC_CUE_BOING_ON_BEAT : SC_CUE_BOING; break;
        case SC_EVENT_LOCKED: cue = SC_CUE_LOCK; break;
        case SC_EVENT_FIRED: cue = e->item == SC_ITEM_HOT_DOG ? SC_CUE_HOT_DOG : (e->item == SC_ITEM_BUN ? SC_CUE_BUN : SC_CUE_MUSTARD); break;
        case SC_EVENT_RESULT: cue = sc_shot_success(e->value) ? SC_CUE_CHEER : SC_CUE_GROAN; break;
        case SC_EVENT_CAPTURED: cue = SC_CUE_LOCK; break;
        case SC_EVENT_THROWN: cue = e->how == SC_RELEASE_THROWN ? SC_CUE_HOT_DOG : SC_CUE_POP; break;
        case SC_EVENT_FIELDED: cue = SC_CUE_BLOOP; break;
        case SC_EVENT_BALK: cue = SC_CUE_CHEER; break;
        default: break;
        }
        if (cue < 0) {
            continue;
        }
        if (out && n < cap) {
            out[n] = cue;
        }
        n++;
    }
    return n;
}

// MARK: Groove

const int sc_groove_kicks[9] = {0, 6, 8, 11, 16, 22, 24, 27, 30};
const int sc_groove_snares[4] = {4, 12, 20, 28};
const int sc_groove_ghosts[2] = {15, 31};
// Original E-minor pentatonic line; length is in sixteenths.
const sc_groove_note sc_groove_bass[SC_GROOVE_NOTES] = {
    {0, 3, 41.20},  {3, 1, 82.41},  {6, 2, 49.00},  {8, 2, 55.00},  {10, 1, 41.20}, {11, 1, 41.20}, {14, 1, 73.42}, {15, 1, 61.74},
    {16, 3, 41.20}, {19, 1, 82.41}, {22, 2, 49.00}, {24, 2, 61.74}, {26, 1, 55.00}, {27, 1, 49.00}, {28, 2, 41.20}, {30, 2, 36.71},
};

float sc_groove_rate(double bpm) { return (float)smin(4, smax(0.25, bpm / SC_GROOVE_TEMPO)); }

int sc_groove_segment(int64_t beat) { return (int)(((beat % 8) + 8) % 8); }

static bool contains(const int *set, int count, int v) {
    for (int i = 0; i < count; i++) {
        if (set[i] == v) {
            return true;
        }
    }
    return false;
}

// MARK: AudioPalette

const double sc_audio_reference_pitch[SC_AUDIO_ROLES] = {57, 0, 76, 45, 69, 64};
const double sc_audio_reference_level[SC_AUDIO_ROLES] = {0.5, 0.3, 0.6, 0.7, 0.6, 0.5};

/// SkinRecipe.number: a finite number as Float, else the fallback.
static float recipe_number(const sc_json *parameters, const char *key, float fallback) {
    const sc_json *v = parameters ? sc_json_get(parameters, key) : NULL;
    return v && v->type == SC_JSON_NUMBER && isfinite(v->number) ? (float)v->number : fallback;
}

sc_audio_recipe sc_audio_recipe_read(int role, const sc_json *parameters) {
    sc_audio_recipe r;
    memset(&r, 0, sizeof r);
    r.present = true;
    r.pitch = recipe_number(parameters, "pitch", (float)sc_audio_reference_pitch[role]);
    r.level = recipe_number(parameters, "level", (float)sc_audio_reference_level[role]);
    const sc_json *voice = parameters ? sc_json_get(parameters, "voice") : NULL;
    // A voice too long to keep names no wave the app synthesizes.
    if (voice && voice->type == SC_JSON_STRING && strlen(voice->string) < sizeof r.voice) {
        strcpy(r.voice, voice->string);
    }
    return r;
}

sc_audio_palette sc_audio_palette_baseline(void) {
    sc_audio_palette p;
    for (int r = 0; r < SC_AUDIO_ROLES; r++) {
        p.waves[r] = SC_WAVE_BASELINE, p.ratios[r] = 1, p.levels[r] = 1;
    }
    return p;
}

sc_audio_palette sc_audio_palette_make(const sc_audio_recipe recipes[SC_AUDIO_ROLES]) {
    sc_audio_palette p = sc_audio_palette_baseline();
    for (int role = 0; role < SC_AUDIO_ROLES; role++) {
        const sc_audio_recipe *r = &recipes[role];
        if (!r->present) {
            continue;
        }
        double reference_pitch = sc_audio_reference_pitch[role], reference_level = sc_audio_reference_level[role];
        double pitch = (double)r->pitch, level = (double)r->level;
        // Unpitched layers keep their spectrum; pitched cues move by semitones from the baseline.
        double ratio = reference_pitch > 0 && pitch > 0 ? pow(2, (pitch - reference_pitch) / 12) : 1;
        double gain = reference_level > 0 ? smin(2, smax(0, level / reference_level)) : 1;
        // Recipe numbers are read as Float, so a restated baseline value differs from it by rounding only.
        if (fabs(ratio - 1) > 1e-5) {
            p.ratios[role] = ratio;
        }
        if (fabs(gain - 1) > 1e-5) {
            p.levels[role] = gain;
        }
        if (strcmp(r->voice, "square") == 0) {
            p.waves[role] = SC_WAVE_SQUARE;
        } else if (strcmp(r->voice, "triangle") == 0) {
            p.waves[role] = SC_WAVE_TRIANGLE;
        }
    }
    return p;
}

bool sc_audio_palette_equal(const sc_audio_palette *a, const sc_audio_palette *b) {
    for (int r = 0; r < SC_AUDIO_ROLES; r++) {
        if (a->waves[r] != b->waves[r] || a->ratios[r] != b->ratios[r] || a->levels[r] != b->levels[r]) {
            return false;
        }
    }
    return true;
}

bool sc_audio_palette_is_baseline(const sc_audio_palette *p) {
    sc_audio_palette b = sc_audio_palette_baseline();
    return sc_audio_palette_equal(p, &b);
}

/// AudioPalette.tone for the package's own voices: false for the baseline, whose waveform the caller has.
static bool voiced(const sc_audio_palette *p, double cycles, int role, double *v) {
    double k = cycles - floor(cycles);
    switch (p->waves[role]) {
    case SC_WAVE_SQUARE: *v = k < 0.5 ? 0.75 : -0.75; return true;
    case SC_WAVE_TRIANGLE: *v = 1.2 * (1 - 4 * fabs(k - 0.5)); return true;
    default: return false;
    }
}

double sc_audio_tone(const sc_audio_palette *p, double cycles, int role, double (*baseline)(double cycles)) {
    double v;
    return voiced(p, cycles, role, &v) ? v : baseline(cycles);
}

// MARK: The sounds

void sc_audio_buffer_free(sc_audio_buffer *b) {
    free(b->samples);
    b->samples = NULL;
    b->frames = 0;
}

#define NOISE_SEED 0x9E3779B9u

/// StadiumAudio.make's buffer: AVAudioFrameCount(rate * seconds) frames, zeroed.
static bool make(double seconds, sc_audio_buffer *out) {
    double rate = SC_AUDIO_RATE;
    out->frames = (int)(uint32_t)(rate * seconds);
    out->samples = calloc((size_t)(out->frames > 0 ? out->frames : 1), sizeof(float));
    return out->samples != NULL;
}

/// StadiumAudio.white: the next of the noise's linear congruence, -1...1.
static double white(uint32_t *noise) {
    *noise = *noise * 1664525u + 1013904223u;
    return (double)(*noise >> 8) / (double)(1 << 24) * 2 - 1;
}

bool sc_audio_beep(const sc_audio_palette *p, sc_audio_buffer *out) {
    double hz = 2400 * p->ratios[SC_AUDIO_REQUEST], level = 0.32 * p->levels[SC_AUDIO_REQUEST];
    if (!make(1.0, out)) {
        return false;
    }
    for (int n = 0; n < out->frames; n++) {
        double t = (double)n / SC_AUDIO_RATE;
        bool on = (t < 0.12) || (t >= 0.2 && t < 0.32);
        if (!on) {
            out->samples[n] = 0;
            continue;
        }
        double k = t < 0.12 ? t : t - 0.2;
        double amp = smin(1, k / 0.005) * smin(1, (0.12 - k) / 0.01);
        out->samples[n] = (float)(amp * (sin(2 * M_PI * hz * t) >= 0 ? level : -level));
    }
    return true;
}

bool sc_audio_crowd(sc_audio_buffer *out) {
    double low = 0.0;
    if (!make(4, out)) {
        return false;
    }
    uint32_t noise = NOISE_SEED;
    for (int n = 0; n < out->frames; n++) {
        double t = (double)n / SC_AUDIO_RATE;
        low += (white(&noise) - low) * 0.08;
        double swell = 0.7 + 0.3 * sin(2 * M_PI * t / 4);
        out->samples[n] = (float)(low * swell * 1.6);
    }
    return true;
}

bool sc_audio_groove(const sc_audio_palette *p, sc_audio_buffer out[SC_GROOVE_BEATS]) {
    memset(out, 0, sizeof(sc_audio_buffer) * SC_GROOVE_BEATS);
    double rate = SC_AUDIO_RATE;
    double pitch = p->ratios[SC_AUDIO_BEAT], gain = p->levels[SC_AUDIO_BEAT];
    double step = 60 / SC_GROOVE_TEMPO / 4;
    double bars = step * (double)SC_GROOVE_STEPS;
    // Render twice and slice the second pass so notes ring across the loop boundary.
    sc_audio_buffer whole;
    if (!make(bars * 2, &whole)) {
        return false;
    }
    uint32_t noise = NOISE_SEED;
    for (int n = 0; n < whole.frames; n++) {
        double t = (double)n / rate;
        double s = t / step;
        int at = (int)floor(s) % SC_GROOVE_STEPS;
        double into = (s - floor(s)) * step; // Seconds within this sixteenth.
        double v = 0.0;
        // Kick: pitch falls from 120 to 45 Hz.
        for (int k = 0; k <= 1; k++) {
            int i = (at - k + SC_GROOVE_STEPS) % SC_GROOVE_STEPS;
            double dt = into + (double)k * step;
            if (contains(sc_groove_kicks, 9, i) && dt < 0.25) {
                v += sin(2 * M_PI * (45 * dt + 75 * 0.04 * (1 - exp(-dt / 0.04)))) * exp(-dt / 0.09) * 0.9;
            }
        }
        // Snare: noise over a 190 Hz body.
        if (contains(sc_groove_snares, 4, at) || contains(sc_groove_ghosts, 2, at)) {
            double level = contains(sc_groove_snares, 4, at) ? 0.5 : 0.15;
            double hiss = white(&noise);
            v += (0.7 * hiss + 0.3 * sin(2 * M_PI * 190 * into)) * exp(-into / 0.06) * level;
        }
        if (at % 2 == 0) {
            v += white(&noise) * exp(-into / 0.012) * (at % 4 == 0 ? 0.12 : 0.07);
        }
        // Bass: plucked envelope with a falling initial pitch.
        for (int b = 0; b < SC_GROOVE_NOTES; b++) {
            const sc_groove_note *note = &sc_groove_bass[b];
            double start = (double)note->step * step, length = (double)note->length * step;
            double dt = fmod(t, bars) - start;
            if (dt < 0) {
                dt += bars;
            }
            if (!(dt < length + 0.08)) {
                continue;
            }
            double release = dt < length ? 1 : exp(-(dt - length) / 0.025);
            double hz = note->hz * pitch * (1 + 0.06 * exp(-dt / 0.03));
            double cycles = hz * dt, body;
            if (!voiced(p, cycles, SC_AUDIO_BEAT, &body)) {
                double phase = 2 * M_PI * cycles;
                body = sin(phase) + 0.35 * sin(2 * phase) + 0.12 * sin(3 * phase);
            }
            v += body * smin(1, dt / 0.006) * (0.55 + 0.45 * exp(-dt / 0.18)) * release * 0.55;
        }
        whole.samples[n] = (float)smax(-1, smin(1, v * 0.8 * gain));
    }
    int beat = (int)(uint32_t)(rate * step * 4);
    bool ok = true;
    for (int b = 0; b < SC_GROOVE_BEATS && ok; b++) {
        out[b].frames = beat;
        out[b].samples = calloc((size_t)(beat > 0 ? beat : 1), sizeof(float));
        ok = out[b].samples != NULL;
        int from = (int)(rate * bars) + b * beat;
        for (int n = 0; ok && n < beat; n++) {
            if (from + n < whole.frames) {
                out[b].samples[n] = whole.samples[from + n];
            }
        }
    }
    sc_audio_buffer_free(&whole);
    if (!ok) {
        for (int b = 0; b < SC_GROOVE_BEATS; b++) {
            sc_audio_buffer_free(&out[b]);
        }
    }
    return ok;
}

/// The glides' own waveform: a sine and its second harmonic.
static double glide_body(double c) { return sin(2 * M_PI * c) + 0.2 * sin(4 * M_PI * c); }

static double sine(double c) { return sin(2 * M_PI * c); }

/// StadiumAudio.glide into `out` in palette `p`: a voice sliding from one frequency to another in a role's voice, under
/// an envelope written in t (the Swift's closure); it returns from the cue.
#define GLIDE(SECONDS, F0, F1, LEVEL, ROLE, ENVELOPE)                                                       \
    do {                                                                                                  \
        double seconds = (SECONDS), f0 = (F0), f1 = (F1);                                                 \
        double phase = 0.0;                                                                               \
        double rate = SC_AUDIO_RATE;                                                                      \
        double ratio = p->ratios[ROLE], gain = (LEVEL)*p->levels[ROLE];                                   \
        if (!make(seconds, out)) {                                                                        \
            return false;                                                                                 \
        }                                                                                                 \
        for (int n = 0; n < out->frames; n++) {                                                           \
            double t = (double)n / rate;                                                                  \
            double k = t / seconds;                                                                       \
            phase += (f0 + (f1 - f0) * k) * ratio / rate;                                                 \
            phase -= floor(phase);                                                                        \
            out->samples[n] = (float)((ENVELOPE) * gain * sc_audio_tone(p, phase, ROLE, glide_body));     \
        }                                                                                                 \
        return true;                                                                                      \
    } while (0)

bool sc_audio_cue(int cue, const sc_audio_palette *p, sc_audio_buffer *out) {
    memset(out, 0, sizeof *out);
    // Bubble and lock cues are activity, contacts and arriving items are contact, calls are decision, and the on-beat
    // chime is beat; the request beep and crowd bed take their own roles elsewhere.
    double contact = p->ratios[SC_AUDIO_CONTACT], touch = p->levels[SC_AUDIO_CONTACT];
    double activity = p->ratios[SC_AUDIO_ACTIVITY], busy = p->levels[SC_AUDIO_ACTIVITY];
    double beat = p->ratios[SC_AUDIO_BEAT], accent = p->levels[SC_AUDIO_BEAT];
    uint32_t noise = NOISE_SEED;
    switch (cue) {
    case SC_CUE_BLOOP: GLIDE(0.18, 300, 900, 0.35, SC_AUDIO_ACTIVITY, smin(1, t / 0.01) * exp(-t / 0.08));
    case SC_CUE_SWELL: GLIDE(0.12, 500, 700, 0.25, SC_AUDIO_ACTIVITY, smin(1, t / 0.06) * smin(1, (0.12 - t) / 0.03));
    case SC_CUE_POP:
        if (!make(0.08, out)) {
            return false;
        }
        for (int n = 0; n < out->frames; n++) {
            double t = (double)n / SC_AUDIO_RATE;
            double hiss = white(&noise);
            out->samples[n] = (float)(smin(1, t / 0.002) * exp(-t / 0.015) * (0.6 * hiss + 0.4 * sin(2 * M_PI * 1400 * activity * t)) * 0.7 * busy);
        }
        return true;
    case SC_CUE_BOING:
    case SC_CUE_BOING_ON_BEAT: {
        bool chime = cue == SC_CUE_BOING_ON_BEAT;
        if (!make(0.35, out)) {
            return false;
        }
        for (int n = 0; n < out->frames; n++) {
            double t = (double)n / SC_AUDIO_RATE;
            double wobble = 1 + 0.25 * sin(2 * M_PI * 14 * t) * exp(-t / 0.12);
            double body = sc_audio_tone(p, 150 * contact * wobble * t, SC_AUDIO_CONTACT, sine);
            double v = body * smin(1, t / 0.004) * exp(-t / 0.12) * 0.45 * touch;
            if (chime) {
                double ring = sc_audio_tone(p, 1568 * beat * t, SC_AUDIO_BEAT, sine);
                v += ring * smin(1, t / 0.002) * exp(-t / 0.09) * 0.18 * accent;
            }
            out->samples[n] = (float)v;
        }
        return true;
    }
    case SC_CUE_LOCK: GLIDE(0.14, 900, 1800, 0.22, SC_AUDIO_ACTIVITY, smin(1, t / 0.004) * smin(1, (0.14 - t) / 0.04));
    case SC_CUE_HOT_DOG: GLIDE(0.25, 140, 50, 0.8, SC_AUDIO_CONTACT, smin(1, t / 0.004) * exp(-t / 0.07));
    case SC_CUE_BUN: {
        double low = 0.0;
        if (!make(0.22, out)) {
            return false;
        }
        for (int n = 0; n < out->frames; n++) {
            double t = (double)n / SC_AUDIO_RATE;
            low += (white(&noise) - low) * 0.05;
            out->samples[n] = (float)(smin(1, t / 0.01) * exp(-t / 0.06) * low * 2.2 * touch);
        }
        return true;
    }
    case SC_CUE_MUSTARD: {
        double low = 0.0;
        if (!make(0.3, out)) {
            return false;
        }
        for (int n = 0; n < out->frames; n++) {
            double t = (double)n / SC_AUDIO_RATE;
            low += (white(&noise) - low) * (0.1 + 1.5 * t);
            out->samples[n] = (float)(smin(1, t / 0.01) * smin(1, (0.3 - t) / 0.08) * low * 0.9 * touch);
        }
        return true;
    }
    case SC_CUE_CHEER: {
        double decision = p->ratios[SC_AUDIO_DECISION], gain = p->levels[SC_AUDIO_DECISION];
        if (!make(0.9, out)) {
            return false;
        }
        for (int n = 0; n < out->frames; n++) {
            double t = (double)n / SC_AUDIO_RATE;
            double env = smin(1, t / 0.02) * smin(1, (0.9 - t) / 0.3);
            static const double chord[3] = {523.25, 659.25, 783.99};
            double sum = 0.0;
            for (int k = 0; k < 3; k++) {
                sum = sum + sc_audio_tone(p, chord[k] * decision * t, SC_AUDIO_DECISION, sine);
            }
            out->samples[n] = (float)(env * sum * 0.15 * gain);
        }
        return true;
    }
    case SC_CUE_GROAN: GLIDE(0.7, 330, 180, 0.3, SC_AUDIO_DECISION, smin(1, t / 0.03) * smin(1, (0.7 - t) / 0.25));
    default: return false;
    }
}

// MARK: Sounds a player keeps

/// A sound of a synthesized buffer, which it takes; NULL for none.
static sc_audio_sound *sound_of(sc_audio_buffer *b, bool made) {
    if (!made || !b->samples) {
        sc_audio_buffer_free(b);
        return NULL;
    }
    sc_audio_sound *s = malloc(sizeof *s);
    if (!s) {
        sc_audio_buffer_free(b);
        return NULL;
    }
    s->refs = 1, s->frames = b->frames, s->samples = b->samples;
    b->samples = NULL, b->frames = 0;
    return s;
}

static sc_audio_sound *retain(sc_audio_sound *s) {
    if (s) {
        s->refs++;
    }
    return s;
}

static void release(sc_audio_sound **s) {
    if (*s && --(*s)->refs == 0) {
        free((*s)->samples);
        free(*s);
    }
    *s = NULL;
}

/// A player schedules a sound from its start: it lets go of the one it had.
static void schedule(sc_audio_voice *v, sc_audio_sound *s, bool looping) {
    sc_audio_sound *kept = retain(s);
    release(&v->sound);
    v->sound = kept;
    v->position = 0;
    v->looping = looping;
}

static void stop(sc_audio_voice *v) {
    v->playing = false;
    release(&v->sound);
}

// MARK: StadiumAudio

void sc_audio_init(sc_audio *a) {
    memset(a, 0, sizeof *a);
    a->output = SC_AUDIO_HEADPHONES;
    a->palette = sc_audio_palette_baseline();
    a->forward = sc_v3f_make(0, 0, -1);
    a->groove_rate = 1;
}

bool sc_audio_set_music(sc_audio *a, const float *samples, int frames) {
    if (!a || a->started || !samples || frames <= 0) {
        return false;
    }
    sc_audio_buffer b = {frames, calloc((size_t)frames, sizeof(float))};
    sc_audio_sound *music = sound_of(&b, true);
    if (!music) {
        return false;
    }
    memcpy(music->samples, samples, (size_t)frames * sizeof(float));
    release(&a->music);
    free(a->rotation.next);
    a->rotation = (sc_audio_rotation){0};
    a->music = music;
    return true;
}

// Fade out during the last 10 ms of the song. The gap starts after its full playing time.
enum { MUSIC_FADE = SC_AUDIO_RATE / 100, MUSIC_GAP = 5 * SC_AUDIO_RATE };

bool sc_audio_rotate_music(sc_audio *a, int duration) {
    if (!a || a->started || !a->music || a->rotation.next || duration < MUSIC_FADE || a->music->frames < MUSIC_FADE) {
        return false;
    }
    float *next = calloc((size_t)a->music->frames, sizeof(float));
    if (!next) {
        return false;
    }
    a->rotation = (sc_audio_rotation){.next = next, .duration = duration, .remaining = duration};
    return true;
}

/// The palette's sounds: the beep, the groove's beats and the cues. A sound that cannot be made is none.
static void make_sounds(sc_audio *a) {
    sc_audio_buffer b;
    a->beep = sound_of(&b, sc_audio_beep(&a->palette, &b));
    if (!a->music) {
        sc_audio_buffer beats[SC_GROOVE_BEATS];
        bool grooved = sc_audio_groove(&a->palette, beats);
        for (int i = 0; i < SC_GROOVE_BEATS; i++) {
            a->groove[i] = sound_of(&beats[i], grooved);
        }
    }
    for (int c = 0; c < SC_CUES; c++) {
        a->cues[c] = sound_of(&b, sc_audio_cue(c, &a->palette, &b));
    }
}

static void release_sounds(sc_audio *a) {
    release(&a->beep);
    for (int i = 0; i < SC_GROOVE_BEATS; i++) {
        release(&a->groove[i]);
    }
    for (int c = 0; c < SC_CUES; c++) {
        release(&a->cues[c]);
    }
}

void sc_audio_free(sc_audio *a) {
    release_sounds(a);
    release(&a->music);
    free(a->rotation.next);
    release(&a->crowd);
    stop(&a->crowd_player);
    stop(&a->groove_player);
    for (int i = 0; i < SC_AUDIO_CUE_PLAYERS; i++) {
        stop(&a->cue_players[i]);
    }
    for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
        stop(&a->beepers[i].voice);
    }
    memset(a, 0, sizeof *a);
}

bool sc_audio_start(sc_audio *a) {
    if (a->started) {
        return true;
    }
    make_sounds(a);
    sc_audio_buffer b;
    a->crowd = sound_of(&b, sc_audio_crowd(&b));
    a->started = true;
    // The crowd's loop plays from the start, silent; the groove player plays with nothing scheduled.
    a->crowd_volume = 0;
    if (a->crowd) {
        schedule(&a->crowd_player, a->crowd, true);
        a->crowd_player.playing = true;
    }
    a->groove_player.playing = true;
    return true;
}

void sc_audio_set_palette(sc_audio *a, const sc_audio_palette *p) {
    sc_audio_palette old = a->palette;
    a->palette = *p;
    if (sc_audio_palette_equal(p, &old) || !a->started) {
        return;
    }
    // Continuous layers pick up the new buffers at their next beat or level step; nothing is replayed.
    release_sounds(a);
    make_sounds(a);
}

void sc_audio_silence(sc_audio *a) {
    for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
        if (a->beepers[i].voice.playing) {
            stop(&a->beepers[i].voice);
        }
    }
    for (int i = 0; i < SC_AUDIO_CUE_PLAYERS; i++) {
        if (a->cue_players[i].playing) {
            stop(&a->cue_players[i]);
        }
    }
    if (a->groove_player.playing) {
        stop(&a->groove_player);
    }
    a->crowd_volume = 0;
}

void sc_audio_set_output(sc_audio *a, int output) {
    a->output = output;
    if (output == SC_AUDIO_OFF) {
        sc_audio_silence(a);
    }
}

/// StadiumAudio.face: the listener there, facing the level part of `facing` when it has one.
static void face(sc_audio *a, sc_v3f listener, sc_v3f facing) {
    a->listener = listener;
    sc_v3f ground = sc_v3f_make(facing.x, 0, facing.z);
    float length = sqrtf(ground.x * ground.x + ground.y * ground.y + ground.z * ground.z);
    if (length > 0.0001f) {
        a->forward = sc_v3f_make(ground.x / length, 0, ground.z / length);
    }
}

void sc_audio_update(sc_audio *a, sc_v3f listener, sc_v3f facing, float crowd) {
    if (a->output == SC_AUDIO_OFF || !sc_audio_start(a)) {
        return;
    }
    face(a, listener, facing);
    float bed = (float)a->palette.levels[SC_AUDIO_CROWD];
    a->crowd_volume += smaxf(-SC_AUDIO_CROWD_STEP, sminf(SC_AUDIO_CROWD_STEP, smaxf(0, sminf(1, crowd)) * SC_AUDIO_CROWD_SHARE * bed - a->crowd_volume));
}

void sc_audio_beeps(sc_audio *a, sc_v3f listener, sc_v3f facing, const int *figures, const sc_v3f *heads, int count) {
    if (a->output == SC_AUDIO_OFF) {
        return;
    }
    bool any = false;
    for (int i = 0; i < SC_AUDIO_BEEPERS && !any; i++) {
        any = a->beepers[i].used && a->beepers[i].voice.playing;
    }
    if (count == 0 && !any) {
        return;
    }
    if (!sc_audio_start(a) || !a->beep) {
        return;
    }
    face(a, listener, facing);
    for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
        sc_audio_beeper *b = &a->beepers[i];
        bool now = false;
        for (int k = 0; k < count && !now; k++) {
            now = figures[k] == b->figure;
        }
        if (b->used && !now && b->voice.playing) {
            stop(&b->voice);
        }
    }
    for (int k = 0; k < count; k++) {
        sc_audio_beeper *b = NULL;
        for (int i = 0; i < SC_AUDIO_BEEPERS && !b; i++) {
            b = a->beepers[i].used && a->beepers[i].figure == figures[k] ? &a->beepers[i] : NULL;
        }
        // A figure's beeper, made once: here a place that plays nothing now.
        for (int i = 0; i < SC_AUDIO_BEEPERS && !b; i++) {
            b = !a->beepers[i].used || !a->beepers[i].voice.playing ? &a->beepers[i] : NULL;
        }
        if (!b) {
            continue;
        }
        if (!b->used || b->figure != figures[k]) {
            stop(&b->voice);
            b->used = true;
            b->figure = figures[k];
        }
        b->at = heads[k];
        if (!b->voice.playing) {
            schedule(&b->voice, a->beep, true);
            b->voice.playing = true;
        }
    }
}

void sc_audio_groove_at(sc_audio *a, double bpm, bool on_beat, int64_t beat) {
    if (a->output == SC_AUDIO_OFF || !sc_audio_start(a)) {
        return;
    }
    if (a->music) {
        // The loop runs on the audio clock. Only the first tick or a return from silence schedules it.
        if (a->groove_player.sound != a->music) {
            // Pause the playlist's playhead and changeover clock together during silence.
            double position = a->groove_player.position;
            schedule(&a->groove_player, a->music, true);
            if (a->rotation.next) {
                a->groove_player.position = position;
            }
            a->groove_rate = 1;
            a->groove_player.playing = true;
        }
        return;
    }
    a->groove_rate = sc_groove_rate(bpm);
    sc_audio_sound *slice = a->groove[sc_groove_segment(beat)];
    if (!on_beat || !slice) {
        return;
    }
    // .interrupts: the beat's slice from its start, whatever the player had.
    schedule(&a->groove_player, slice, false);
    a->groove_player.playing = true;
}

void sc_audio_play_cue(sc_audio *a, int cue) {
    if (a->output == SC_AUDIO_OFF || !sc_audio_start(a) || cue < 0 || cue >= SC_CUES || !a->cues[cue]) {
        return;
    }
    sc_audio_voice *p = &a->cue_players[a->next_cue % SC_AUDIO_CUE_PLAYERS];
    a->next_cue += 1;
    stop(p);
    schedule(p, a->cues[cue], false);
    p->playing = true;
}

void sc_audio_voices(sc_audio *a, const struct sc_session *s) {
    sc_pinhole c = sc_session_camera(s);
    sc_v3f position = c.position, facing = sc_pinhole_forward(&c);
    const sc_snapshot *snap = &s->snapshot;
    const sc_incident *live = sc_ride_live(snap);
    int figures[1];
    sc_v3f heads[1];
    int beeping = 0;
    // A request waits while the camera is on the board for Whaley, and doesn't beep all the while.
    if (live && !snap->ride.jumbo.has_zoom && live->figure >= 0 && live->figure < s->game.figure_count) {
        figures[0] = live->figure;
        heads[0] = sc_scene(sc_figure_head(&s->game.figures[live->figure]));
        beeping = 1;
    }
    bool cheering = sc_ride_showing_result(snap, &s->parameters) && snap->ride.has_last_result && sc_shot_success(snap->ride.last_result.result);
    sc_audio_update(a, position, facing, cheering ? 1.0f : 0.15f);
    sc_audio_beeps(a, position, facing, figures, heads, beeping);
    sc_audio_groove_at(a, sc_fixed_to_double(snap->ride.tempo), snap->ride.beat, snap->ride.beat_phase >> 16);
    const sc_whaley_snapshot *w = &snap->ride.whaley;
    int n = sc_audio_cues(snap->ride.events, snap->ride.event_count, w->events, w->event_count, NULL, 0);
    int *cues = n > 0 ? malloc(sizeof(int) * (size_t)n) : NULL;
    if (cues) {
        sc_audio_cues(snap->ride.events, snap->ride.event_count, w->events, w->event_count, cues, n);
        for (int i = 0; i < n; i++) {
            sc_audio_play_cue(a, cues[i]);
        }
        free(cues);
    }
}

// MARK: The mix

float sc_audio_distance_gain(float distance) {
    float d = smaxf(SC_AUDIO_REFERENCE_DISTANCE, sminf(SC_AUDIO_MAXIMUM_DISTANCE, distance));
    return SC_AUDIO_REFERENCE_DISTANCE / (SC_AUDIO_REFERENCE_DISTANCE + SC_AUDIO_ROLLOFF * (d - SC_AUDIO_REFERENCE_DISTANCE));
}

void sc_audio_pan(sc_v3f listener, sc_v3f forward, sc_v3f source, float *left, float *right) {
    double dx = (double)source.x - listener.x, dy = (double)source.y - listener.y, dz = (double)source.z - listener.z;
    double length = sqrt(dx * dx + dy * dy + dz * dz);
    double azimuth = 0;
    if (length > 0) {
        dx /= length, dy /= length, dz /= length;
        // The listener's right is forward crossed with up, and his up is right crossed with forward.
        double fx = forward.x, fy = forward.y, fz = forward.z;
        double fl = sqrt(fx * fx + fy * fy + fz * fz);
        fx /= fl, fy /= fl, fz /= fl;
        double rx = -fz, ry = 0, rz = fx, rl = sqrt(rx * rx + rz * rz);
        rx /= rl, rz /= rl;
        double ux = ry * fz - rz * fy, uy = rz * fx - rx * fz, uz = rx * fy - ry * fx;
        double up = dx * ux + dy * uy + dz * uz;
        double px = dx - ux * up, py = dy - uy * up, pz = dz - uz * up, pl = sqrt(px * px + py * py + pz * pz);
        if (pl > 1e-9) {
            px /= pl, py /= pl, pz /= pl;
            double across = px * rx + py * ry + pz * rz;
            azimuth = 180 * acos(across < -1 ? -1 : across > 1 ? 1 : across) / M_PI;
            // Behind the listener, and then from straight ahead rather than from his right.
            if (px * fx + py * fy + pz * fz < 0) {
                azimuth = 360 - azimuth;
            }
            azimuth = azimuth >= 0 && azimuth <= 270 ? 90 - azimuth : 450 - azimuth;
        }
    }
    // The equal-power panner: behind folds to the front.
    azimuth = azimuth < -180 ? -180 : azimuth > 180 ? 180 : azimuth;
    if (azimuth < -90) {
        azimuth = -180 - azimuth;
    } else if (azimuth > 90) {
        azimuth = 180 - azimuth;
    }
    double x = (azimuth + 90) / 180;
    *left = (float)cos(x * M_PI / 2);
    *right = (float)sin(x * M_PI / 2);
}

/// A player's next sample, read between frames at its rate, and the player moved on: at its sound's end it stops, or
/// a loop goes round.
static float next_sample(sc_audio_voice *v, double rate) {
    const sc_audio_sound *s = v->sound;
    if (!v->playing || !s || s->frames <= 0) {
        v->playing = false;
        return 0;
    }
    int i = (int)v->position;
    double into = v->position - (double)i;
    float sample = s->samples[i];
    if (into > 0) {
        float next = i + 1 < s->frames ? s->samples[i + 1] : (v->looping ? s->samples[0] : 0);
        sample = (float)((double)sample + ((double)next - (double)sample) * into);
    }
    v->position += rate;
    if (v->position >= (double)s->frames) {
        if (v->looping) {
            v->position = fmod(v->position, (double)s->frames);
        } else {
            // Played out: the player stops, and lets go of its sound when it next schedules one.
            v->playing = false;
        }
    }
    return sample;
}

void sc_audio_mute_music(sc_audio *a, bool muted) { a->music_muted = muted; }

static float next_groove(sc_audio *a) {
    sc_audio_rotation *r = &a->rotation;
    if (r->gap_remaining > 0) {
        r->gap_remaining--;
        return 0;
    }
    float sample = next_sample(&a->groove_player, (double)a->groove_rate);
    if (!r->next) {
        return sample;
    }
    if (r->remaining == MUSIC_FADE && !r->ready) {
        // If the producer fell behind, finish another phrase before attempting the transition.
        r->remaining += a->music->frames;
    }
    if (r->remaining <= MUSIC_FADE) {
        sample *= (float)(r->remaining - 1) / MUSIC_FADE;
    }
    if (--r->remaining == 0) {
        float *old = a->music->samples;
        a->music->samples = r->next;
        r->next = old;
        r->ready = false;
        r->remaining = r->duration;
        r->gap_remaining = MUSIC_GAP;
        a->groove_player.position = 0;
    }
    return sample;
}

static float clip(float v) { return v < -1 ? -1 : v > 1 ? 1 : v; }

void sc_audio_render(sc_audio *a, float *out, int frames) {
    if (frames <= 0) {
        return;
    }
    memset(out, 0, sizeof(float) * 2 * (size_t)frames);
    if (!a->started) {
        return;
    }
    // Each beeper's gain this block: its volume, its distance and its pan.
    float left[SC_AUDIO_BEEPERS], right[SC_AUDIO_BEEPERS];
    for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
        const sc_audio_beeper *b = &a->beepers[i];
        float dx = b->at.x - a->listener.x, dy = b->at.y - a->listener.y, dz = b->at.z - a->listener.z;
        float gain = SC_AUDIO_BEEPER_VOLUME * sc_audio_distance_gain(sqrtf(dx * dx + dy * dy + dz * dz));
        sc_audio_pan(a->listener, a->forward, b->at, &left[i], &right[i]);
        left[i] *= gain, right[i] *= gain;
    }
    for (int f = 0; f < frames; f++) {
        // The main mixer's mono inputs, into both channels.
        float mono = next_sample(&a->crowd_player, 1) * a->crowd_volume;
        if (a->groove_player.playing && a->groove_player.sound) {
            float groove = next_groove(a) * SC_AUDIO_GROOVE_VOLUME;
            mono += a->music_muted ? 0 : groove;
        }
        for (int i = 0; i < SC_AUDIO_CUE_PLAYERS; i++) {
            if (a->cue_players[i].playing) {
                mono += next_sample(&a->cue_players[i], 1) * SC_AUDIO_CUE_VOLUME;
            }
        }
        // The environment's spatial inputs.
        float l = mono, r = mono;
        for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
            if (a->beepers[i].voice.playing) {
                float s = next_sample(&a->beepers[i].voice, 1);
                l += s * left[i], r += s * right[i];
            }
        }
        out[2 * f] = clip(l);
        out[2 * f + 1] = clip(r);
    }
}
