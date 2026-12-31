/*
 * What a MIDI file says (see midi.h).
 */
#include "midi.h"

#include <stdlib.h>
#include <string.h>

typedef struct { const unsigned char *p, *end; bool wrong; } reader;

static unsigned byte(reader *r)
{
    if (r->p >= r->end) {
        r->wrong = true;
        return 0;
    }
    return *r->p++;
}

static uint32_t number(reader *r, int bytes)
{
    uint32_t n = 0;
    while (bytes--) n = n << 8 | byte(r);
    return n;
}

static uint32_t variable(reader *r)
{
    uint32_t n = 0;
    for (int i = 0; i < 4; i++) {
        const unsigned b = byte(r);
        n = n << 7 | (b & 0x7f);
        if (!(b & 0x80)) return n;
    }
    r->wrong = true;
    return 0;
}

/* Room for one more: it doubles whenever it is full. */
static void *grown(void *list, int n, size_t size)
{
    if (n & (n - 1) || (n && n < 64)) return list;
    list = realloc(list, (size_t)(n < 64 ? 64 : n * 2) * size);
    if (!list) abort();
    return list;
}

enum { CHANNELS = 16, KEYS = 128 };

/* What there is to know about the whole, and what the track is called: that is a text of any kind, so only what can be read of it stays. */
static void read_about(midi *m, unsigned kind, reader r, uint32_t tick, int track)
{
    static const char roll[] = "arpeggio";
    const size_t length = (size_t)(r.end - r.p);
    if (kind == 0x03 && !m->names[track][0]) {
        for (int n = 0; r.p < r.end && n < MIDI_NAME - 1; r.p++)
            if (*r.p >= 0x20 && *r.p < 0x7f) m->names[track][n++] = (char)*r.p;
    } else if (kind == 0x51 && length == 3) {
        m->tempos = grown(m->tempos, m->tempo_count, sizeof *m->tempos);
        m->tempos[m->tempo_count++] = (midi_change){tick, number(&r, 3)};
    } else if (kind == 0x58 && length >= 2 && r.p[0] && r.p[1] < 8) {
        m->bars = grown(m->bars, m->bar_count, sizeof *m->bars);
        m->bars[m->bar_count++] = (midi_bars){tick, r.p[0], 1 << r.p[1]};
    } else if (kind == 0x59 && length >= 2) {
        m->keys = grown(m->keys, m->key_count, sizeof *m->keys);
        m->keys[m->key_count++] = (midi_key){tick, r.p[0] > 127 ? r.p[0] - 256 : r.p[0], r.p[1] == 1};
    } else if (kind == 0x01 && length == sizeof roll - 1 && !memcmp(r.p, roll, sizeof roll - 1)) {
        m->rolls = grown(m->rolls, m->roll_count, sizeof *m->rolls);
        m->rolls[m->roll_count++] = (midi_roll){tick, track};
    }
}

static void read_track(midi *m, reader r, int track)
{
    int sounding[CHANNELS][KEYS];
    unsigned volume[CHANNELS];
    uint32_t tick = 0;
    unsigned status = 0;
    for (int i = 0; i < CHANNELS; i++) {
        volume[i] = 127;
        for (int k = 0; k < KEYS; k++) sounding[i][k] = -1;
    }
    while (r.p < r.end && !r.wrong) {
        unsigned kind, channel, one, two = 0;
        tick += variable(&r);
        one = byte(&r);
        if (one == 0xff || one == 0xf0 || one == 0xf7) {
            const unsigned meta = one == 0xff ? byte(&r) : 0;
            const uint32_t length = variable(&r);
            if (length > (size_t)(r.end - r.p)) return;
            read_about(m, meta, (reader){r.p, r.p + length, false}, tick, track);
            r.p += length;
            continue;
        }
        if (one & 0x80) {
            status = one;
            one = byte(&r);
        }
        kind = status >> 4;
        channel = status & 15;
        if (kind < 8) return;
        if (kind != 12 && kind != 13) two = byte(&r);
        one &= 0x7f;
        if (kind == 9 && two) {
            if (!volume[channel]) continue;
            m->notes = grown(m->notes, m->n, sizeof *m->notes);
            sounding[channel][one] = m->n;
            m->notes[m->n++] = (midi_note){tick, 0, (int)one, (int)(two & 0x7f), track, (int)channel};
        } else if ((kind == 8 || kind == 9) && sounding[channel][one] >= 0) {
            midi_note *n = &m->notes[sounding[channel][one]];
            n->length = tick - n->tick;
            sounding[channel][one] = -1;
        } else if (kind == 11 && one == 64) {
            m->pedal = grown(m->pedal, m->pedal_count, sizeof *m->pedal);
            m->pedal[m->pedal_count++] = (midi_change){tick, two >= 64};
        } else if (kind == 11 && one == 7) volume[channel] = two;
    }
}

static int by_tick(const void *a, const void *b)
{
    const midi_change *x = a, *y = b;
    return x->tick < y->tick ? -1 : x->tick > y->tick;
}

static int by_bar(const void *a, const void *b)
{
    const midi_bars *x = a, *y = b;
    return x->tick < y->tick ? -1 : x->tick > y->tick;
}

static int by_key(const void *a, const void *b)
{
    const midi_key *x = a, *y = b;
    return x->tick < y->tick ? -1 : x->tick > y->tick;
}

bool midi_read(midi *m, const unsigned char *bytes, size_t size)
{
    reader r = {bytes, bytes + size, false};
    memset(m, 0, sizeof *m);
    if (number(&r, 4) != 0x4d546864 || number(&r, 4) != 6) return false;       /* MThd */
    number(&r, 2);
    m->tracks = (int)number(&r, 2);
    m->division = number(&r, 2);
    if (r.wrong || !m->division || m->division & 0x8000) return false;
    m->names = calloc((size_t)m->tracks + 1, sizeof *m->names);
    if (!m->names) abort();
    for (int i = 0; i < m->tracks && r.p < r.end; i++) {
        const uint32_t name = number(&r, 4), length = number(&r, 4);
        if (r.wrong || length > (size_t)(r.end - r.p)) break;
        if (name == 0x4d54726b) read_track(m, (reader){r.p, r.p + length, false}, i);          /* MTrk */
        r.p += length;
    }
    if (m->tempo_count) qsort(m->tempos, (size_t)m->tempo_count, sizeof *m->tempos, by_tick);
    if (m->pedal_count) qsort(m->pedal, (size_t)m->pedal_count, sizeof *m->pedal, by_tick);
    if (m->bar_count) qsort(m->bars, (size_t)m->bar_count, sizeof *m->bars, by_bar);
    if (m->key_count) qsort(m->keys, (size_t)m->key_count, sizeof *m->keys, by_key);
    return true;
}

void midi_free(midi *m)
{
    free(m->names);
    free(m->notes);
    free(m->tempos);
    free(m->pedal);
    free(m->bars);
    free(m->keys);
    free(m->rolls);
    memset(m, 0, sizeof *m);
}

double midi_seconds(const midi *m, uint32_t tick)
{
    double t = 0, tempo = 500000;
    uint32_t last = 0;
    for (int i = 0; i < m->tempo_count && m->tempos[i].tick <= tick; i++) {
        t += (m->tempos[i].tick - last) * tempo;
        last = m->tempos[i].tick;
        tempo = m->tempos[i].value;
    }
    return (t + (tick - last) * tempo) / 1e6 / m->division;
}

midi_key midi_key_at(const midi *m, uint32_t tick)
{
    midi_key it = {0, 0, false};
    for (int i = 0; i < m->key_count && (!i || m->keys[i].tick <= tick); i++) it = m->keys[i];
    return it;
}
