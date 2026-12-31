/*
 * A piano that plays from a MIDI file (see music.h).
 */
#include "music.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "midi.h"

enum { VOICES = 48, STRINGS = 22, ROOMS = 4, LONGEST_ROOM = 2400 };
#define PI 3.14159265358979323846
#define PAUSE 5.0                                  /* seconds between two times that it is played */

/* A string swings in one of its modes, and that dies away: y = a * before + b * the one before that. */
typedef struct { double a, b, y, before; } swing;

typedef struct {
    swing string[STRINGS];
    int strings;
    double until;                                  /* when the damper falls */
    int64_t rings;                                 /* and at least after so many samples, whether the time goes on or not */
    double gain, damper;                           /* what is left of the sound, and of that after a sample */
    double hammer;                                 /* 1 when it strikes, and then less and less */
    float left, right;
    double loudest;
    bool on;
} voice;

typedef struct { double level, fade, last, tone; } noise;

typedef struct {
    double at, until;                              /* seconds from the beginning, until the damper falls */
    int pitch;                                     /* 60 is the middle c */
    float loud;                                    /* 0 to 1 */
    bool left;                                     /* the hand */
} music_note;

struct music {
    int rate;
    music_note *notes;
    int n, next;
    double length;
    int64_t sample;                                /* since it began this time */
    bool off;
    voice voices[VOICES];
    noise key, punch;
    uint32_t random;
    float room[ROOMS][LONGEST_ROOM], dull[ROOMS];
    int room_length[ROOMS], room_at[ROOMS];
};

/* ---- the file ---- */

static int by_time(const void *a, const void *b)
{
    const music_note *x = a, *y = b;
    return x->at < y->at ? -1 : x->at > y->at ? 1 : x->pitch - y->pitch;
}

/* Chopin's left hand has a beat of three quavers: a bass and two chords. He has the pedal down for each of them, and the
 * file only has it at the end, so it is put where he has it: what the left hand plays sounds to the end of its beat. */
static uint32_t end_of_beat(const midi *s, uint32_t tick)
{
    const uint32_t beat = s->division * 3 / 2, upbeat = s->division / 2;
    return tick < upbeat ? upbeat : upbeat + ((tick - upbeat) / beat + 1) * beat;
}

/* Some files say how the piece is played: how loud each note is, and when the pedal goes down, which is more than once in four quarters. */
static bool says_how(const midi *s)
{
    return s->n && (uint64_t)s->pedal_count * s->division * 4 > s->notes[s->n - 1].tick;
}

/* When a note is struck. The highest one of a rolled chord is struck on the beat, and the others before it, one after the other. What both
 * hands roll at the same time is one chord. At the beginning of a piece there is nothing before the beat. */
static double struck_at(const midi *s, const midi_note *n)
{
    const double beat = midi_seconds(s, n->tick);
    int all = 0, above = 0;
    bool rolled = false;
    double each, first;
    for (int r = 0; r < s->roll_count; r++) {
        if (s->rolls[r].tick != n->tick) continue;
        rolled = rolled || s->rolls[r].track == n->track;
        for (int k = 0; k < s->n; k++) {
            if (s->notes[k].tick != n->tick || s->notes[k].track != s->rolls[r].track) continue;
            all++;
            above += s->notes[k].pitch > n->pitch;
        }
    }
    if (!rolled || all < 2) return beat;
    each = 0.2 / (all - 1) < 0.045 ? 0.2 / (all - 1) : 0.045;
    first = beat - each * (all - 1);
    return beat - each * above - (first < 0 ? first : 0);
}

music *music_open(const unsigned char *file, size_t size, int rate)
{
    static const int rooms[ROOMS] = {1557, 1617, 1491, 1422};
    midi s;
    music *m;
    bool written;
    if (!midi_read(&s, file, size)) return NULL;
    written = says_how(&s);
    m = calloc(1, sizeof *m);
    if (!m) abort();
    m->rate = rate;
    m->notes = calloc((size_t)s.n + 1, sizeof *m->notes);
    if (!m->notes) abort();
    for (int i = 0; i < s.n; i++) {
        const midi_note *n = &s.notes[i];
        const bool left = n->track > 0;            /* The left hand has a track of its own, after that of the right one. */
        uint32_t end = n->tick + n->length;
        double down = 0;
        float loud = powf((float)n->loud / 127.0f, 1.6f);
        for (int k = 0; k < s.pedal_count; k++) {
            if (s.pedal[k].tick <= end) down = s.pedal[k].value;
            else if (down) {
                end = s.pedal[k].tick;
                down = 0;
            }
        }
        if (written) loud *= 0.8f;
        else {
            if (left && end_of_beat(&s, n->tick) > end) end = end_of_beat(&s, n->tick);
            /* The file has nearly all notes equally loud. The melody is to be heard above the rest, and to swell a little
             * as it climbs, though not where only the shortest strings are left. */
            loud *= left ? 0.5f : n->pitch < 86 ? 0.8f + 0.3f * (float)(n->pitch - 65) / 21.0f : 1.1f - 0.6f * (float)(n->pitch - 86) / 14.0f;
        }
        m->notes[m->n++] = (music_note){struck_at(&s, n), midi_seconds(&s, end) + 0.03, n->pitch, loud, left};
        if (m->notes[i].until > m->length) m->length = m->notes[i].until;
    }
    qsort(m->notes, (size_t)m->n, sizeof *m->notes, by_time);
    midi_free(&s);
    m->random = 1;
    for (int i = 0; i < ROOMS; i++) {
        m->room_length[i] = (int)((double)rooms[i] * rate / 44100);
        if (m->room_length[i] > LONGEST_ROOM) m->room_length[i] = LONGEST_ROOM;
    }
    if (!m->n) {
        music_close(m);
        return NULL;
    }
    return m;
}

void music_close(music *m)
{
    if (!m) return;
    free(m->notes);
    free(m);
}

double music_length(const music *m) { return m ? m->length : 0; }

/* ---- the strings ---- */

static void swing_at(swing *s, double frequency, double level, double seconds_to_silence, int rate)
{
    const double w = 2 * PI * frequency / rate, r = pow(0.001, 1 / (seconds_to_silence * rate));
    s->a = 2 * r * cos(w);
    s->b = -r * r;
    /* It starts from rest, so that it does not click. */
    s->y = 0;
    s->before = -level * sin(w) / r;
}

double music_at(const music *m) { return m ? (double)m->sample / m->rate : 0; }

static voice *strike(music *m, const music_note *n)
{
    const double pitch = n->pitch, f = 440 * pow(2, (pitch - 69) / 12), stiff = 0.00022 * pow(2, (pitch - 60) / 9);
    /* A piano of 1832 is lighter than one of today, and falls silent sooner. */
    double silence = 9.5 * pow(2, -(pitch - 45) / 15), dark = 900 + 5200 * n->loud, sum = 0;
    voice *v = &m->voices[0];
    for (int i = 0; i < VOICES; i++) {
        voice *other = &m->voices[i];
        if (!other->on) {
            v = other;
            break;
        }
        if (other->gain * other->loudest < v->gain * v->loudest) v = other;
    }
    memset(v, 0, sizeof *v);
    if (silence > 11) silence = 11;
    if (silence < 0.7) silence = 0.7;
    for (int k = 1; v->strings < STRINGS; k++) {
        const double at = f * k * sqrt(1 + stiff * k * k);
        /* The hammer strikes at an eighth of the string, where the eighth mode has no motion. */
        double level = pow(k, -0.75) * exp(-at / dark) * (0.12 + fabs(sin(PI * k / 7.8))), time = silence / (1 + 0.22 * (k - 1));
        if (at > m->rate * 0.42 || at > 9000 || (k > 3 && level < 0.002)) break;
        if (k == 1 && pitch < 50) level *= 0.6;
        sum += level;
        /* A key has more than one string, and they are never quite in tune: at first they swing together and lose
         * their sound quickly, and what is left goes on for long. */
        swing_at(&v->string[v->strings++], at, level * 0.75, time * 0.45, m->rate);
        if (k <= 5 && v->strings < STRINGS) swing_at(&v->string[v->strings++], at * (1 + 0.00035) + 0.11, level * 0.25, time * 1.35, m->rate);
    }
    for (int i = 0; sum > 0 && i < v->strings; i++) v->string[i].before *= n->loud / sum;
    v->loudest = n->loud;
    v->until = n->until;
    v->gain = 1;
    v->hammer = 1;
    v->damper = pow(0.001, 1 / ((pitch > 88 ? 0.5 : 0.3 + 0.2 * (72 - pitch) / 36) * m->rate));      /* the highest have none */
    v->left = (float)(0.62 - 0.30 * (pitch - 60) / 40);
    v->left = v->left < 0.3f ? 0.3f : v->left > 0.75f ? 0.75f : v->left;
    v->right = 1.05f - v->left;
    v->on = true;
    return v;
}

void music_strike(music *m, int pitch, int loud, double seconds)
{
    if (!m || pitch < 0 || pitch > 127) return;
    strike(m, &(music_note){.pitch = pitch, .loud = powf((float)loud / 127.0f, 1.6f) * 1.1f})->rings = (int64_t)(seconds * m->rate);
}

static double rustle(music *m, noise *n)
{
    double x;
    if (n->level < 0.0005) return 0;
    m->random = m->random * 1664525u + 1013904223u;
    x = (double)(m->random >> 8) / 8388608.0 - 1;
    n->last += n->tone * (x - n->last);
    x = n->last * n->level;
    n->level *= n->fade;
    return x;
}

void music_seek(music *m, double to)
{
    if (!m) return;
    to = fmod(to, m->length + PAUSE);
    if (to < 0) to = 0;
    m->sample = (int64_t)(to * m->rate);
    for (int i = 0; i < VOICES; i++) m->voices[i].on = false;
    for (m->next = 0; m->next < m->n && m->notes[m->next].at < to; m->next++) {}
}

void music_play(music *m, bool on)
{
    if (m) m->off = !on;
}

void music_render(music *m, int16_t *out, int frames)
{
    if (!m) {
        memset(out, 0, (size_t)frames * 2 * sizeof *out);
        return;
    }
    while (frames > 0) {
        /* In pieces of a few milliseconds: within one, no note begins or ends. */
        float left[64] = {0}, right[64] = {0};
        const int n = frames < 64 ? frames : 64;
        const double now = (double)m->sample / m->rate;
        for (; !m->off && m->next < m->n && m->notes[m->next].at <= now; m->next++) strike(m, &m->notes[m->next]);
        for (int i = 0; i < VOICES; i++) {
            voice *v = &m->voices[i];
            const bool damped = v->rings <= 0 && (m->off || now >= v->until);
            double sum[64] = {0};
            if (!v->on) continue;
            for (int k = 0; k < v->strings; k++) {
                swing s = v->string[k];
                for (int j = 0; j < n; j++) {
                    const double y = s.a * s.y + s.b * s.before;
                    s.before = s.y;
                    s.y = y;
                    sum[j] += y;
                }
                v->string[k] = s;
            }
            for (int j = 0; j < n; j++) {
                const float x = (float)(sum[j] * v->gain * (1 - v->hammer));
                v->hammer *= 0.985;
                if (damped) v->gain *= v->damper;
                left[j] += x * v->left;
                right[j] += x * v->right;
            }
            v->rings -= n;
            if (v->gain < 0.001) v->on = false;
        }
        for (int j = 0; j < n; j++) {
            float echo[2] = {0, 0};
            const float paper = (float)(rustle(m, &m->key) + rustle(m, &m->punch)), dry = (left[j] + right[j]) * 0.5f;
            for (int i = 0; i < ROOMS; i++) {
                float *at = &m->room[i][m->room_at[i]];
                const float back = *at;
                m->dull[i] += 0.35f * (back - m->dull[i]);
                *at = dry + m->dull[i] * 0.78f;
                m->room_at[i] = (m->room_at[i] + 1) % m->room_length[i];
                echo[i & 1] += back;
            }
            for (int side = 0; side < 2; side++) {
                float x = (side ? right[j] : left[j]) * 1.15f + echo[side] * 0.085f + paper;
                x = x > 1.5f ? 1 : x < -1.5f ? -1 : x - x * x * x * 4 / 27;            /* round at the top instead of cut */
                *out++ = (int16_t)(x * 32000);
            }
        }
        if (!m->off) m->sample += n;
        frames -= n;
        if ((double)m->sample / m->rate > m->length + PAUSE) {
            m->sample = 0;
            m->next = 0;
        }
    }
}

void music_key(music *m)
{
    if (!m) return;
    m->random += 77;
    m->key = (noise){0.05, pow(0.001, 1 / (0.018 * m->rate)), 0, 0.55};
}

void music_punch(music *m)
{
    if (m) m->punch = (noise){0.35, pow(0.001, 1 / (0.09 * m->rate)), 0, 0.12};
}
