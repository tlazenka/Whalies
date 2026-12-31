/*
 * Music as tables (see tunes.h).
 */
#include "tunes.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "midi.h"

static const store_table about[TUNE_TABLES] = {
    {"tune", "The pieces of music.", "title  who  year  key  bars  seconds"},
    {"note", "All notes of the pieces.", "id  tune  voice  bar  beat  at  lasts  pitch  name  loud"},
    {"part", "Each voice as one line of notes.", "id  note  tune  voice  bar  beat  at  pitch  name  step"},
    {"chord", "The chords, by beats.", "id  tune  bar  beat  at  name  root  kind  bass  degree"},
    {"melody", "An index of the steps after each note.", "steps  names  tune  voice  bar  beat"}
};

/* %w is the name of the database. */
static const char tables[] =
    "CREATE TABLE \"%w\".tune ( -- The pieces of music.\n"
    "    title   TEXT NOT NULL PRIMARY KEY,\n"
    "    who     TEXT,\n"
    "    year    INTEGER,\n"
    "    key     TEXT NOT NULL,       -- in which it begins\n"
    "    bars    INTEGER NOT NULL,\n"
    "    seconds REAL NOT NULL\n"
    ");\n"
    "CREATE TABLE \"%w\".note ( -- All notes of the pieces.\n"
    "    id      INTEGER PRIMARY KEY, -- in order\n"
    "    tune    TEXT NOT NULL REFERENCES tune (title),\n"
    "    voice   TEXT NOT NULL,       -- the hand, or the instrument\n"
    "    bar     INTEGER NOT NULL,    -- 0 is an upbeat\n"
    "    beat    REAL NOT NULL,       -- in the bar, from 1. In 12/8 there are twelve.\n"
    "    at      REAL NOT NULL,       -- in seconds from the beginning\n"
    "    lasts   REAL NOT NULL,       -- in seconds\n"
    "    pitch   INTEGER NOT NULL,    -- in half steps: 60 is the middle C\n"
    "    name    TEXT NOT NULL,       -- for example Eb5\n"
    "    loud    INTEGER NOT NULL     -- from 1 to 127\n"
    ");\n"
    "CREATE TABLE \"%w\".part ( -- Each voice as one line of notes.\n"
    "    id      INTEGER PRIMARY KEY, -- one more for each note. From one voice to the next it is ten more.\n"
    "    note    INTEGER NOT NULL REFERENCES note (id), -- the highest of those that are struck at once\n"
    "    tune    TEXT NOT NULL REFERENCES tune (title),\n"
    "    voice   TEXT NOT NULL,\n"
    "    bar     INTEGER NOT NULL,\n"
    "    beat    REAL NOT NULL,\n"
    "    at      REAL NOT NULL,\n"
    "    pitch   INTEGER NOT NULL,\n"
    "    name    TEXT NOT NULL,\n"
    "    step    INTEGER              -- from the note before, in half steps. NULL for the first.\n"
    ");\n"
    "CREATE TABLE \"%w\".chord ( -- The chords of the accompaniment, by beats.\n"
    "    id      INTEGER PRIMARY KEY,\n"
    "    tune    TEXT NOT NULL REFERENCES tune (title),\n"
    "    bar     INTEGER NOT NULL,\n"
    "    beat    REAL NOT NULL,\n"
    "    at      REAL NOT NULL,\n"
    "    name    TEXT,                -- for example Bb7. NULL if the notes are no chord with a name.\n"
    "    root    TEXT,                -- for example Bb\n"
    "    kind    TEXT,                -- 7, m for minor, or '' for major\n"
    "    bass    TEXT NOT NULL,       -- its lowest note, which can differ from the root\n"
    "    degree  TEXT                 -- in the key that the piece is in there, for example V7\n"
    ");\n"
    "CREATE VIRTUAL TABLE \"%w\".melody USING fts5 (steps, names, tune UNINDEXED, voice UNINDEXED, bar UNINDEXED, beat UNINDEXED);\n"
    "CREATE VIRTUAL TABLE \"%w\".melody_term USING fts5vocab (melody, instance);\n";      /* what is in the index, to be offered */

/* Of notes that a voice strikes at once the highest counts: that is the row that the others of a group are from. */
static const char lines[] =
    "INSERT INTO \"%w\".part (id, note, tune, voice, bar, beat, at, pitch, name, step)\n"
    "WITH top AS (SELECT id, tune, voice, bar, beat, at, max(pitch) AS pitch, name FROM \"%w\".note GROUP BY tune, voice, bar, beat)\n"
    "SELECT row_number() OVER (ORDER BY tune, voice, id) + 9 * (dense_rank() OVER (ORDER BY tune, voice) - 1), id, tune, voice, bar, beat, at, pitch, name,\n"
    "  pitch - lag(pitch) OVER (PARTITION BY tune, voice ORDER BY id) FROM top ORDER BY 1;\n";

/* What follows each note: sixteen steps, and as many names. For the chords it is how the root goes, by the shorter way. A chord that stays is
 * only there once, and one with the root of the next has no steps. */
static const char words[] =
    "INSERT INTO \"%w\".melody (steps, names, tune, voice, bar, beat)\n"
    "WITH stepped AS (SELECT id, tune, voice, bar, beat, name, lead(step) OVER (PARTITION BY tune, voice ORDER BY id) AS step FROM \"%w\".part),\n"
    "  half (root, n) AS (VALUES ('C', 0), ('C#', 1), ('Db', 1), ('D', 2), ('D#', 3), ('Eb', 3), ('E', 4), ('F', 5), ('F#', 6), ('Gb', 6), ('G', 7),\n"
    "    ('G#', 8), ('Ab', 8), ('A', 9), ('A#', 10), ('Bb', 10), ('B', 11)),\n"
    "  another AS (SELECT id, tune, bar, beat, chord.name, n FROM (SELECT *, lag(name) OVER (PARTITION BY tune ORDER BY id) AS before FROM \"%w\".chord WHERE name IS NOT NULL) AS chord\n"
    "    JOIN half USING (root) WHERE chord.name IS NOT before),\n"
    "  rooted AS (SELECT *, (lead(n) OVER (PARTITION BY tune ORDER BY id) - n + 17) %% 12 - 5 AS step FROM another),\n"
    "  said AS (SELECT id, tune, voice, bar, beat, name, CASE WHEN step > 0 THEN 'up' || step WHEN step < 0 THEN 'down' || -step WHEN step = 0 THEN 'same' END AS word\n"
    "    FROM stepped UNION ALL SELECT id, tune, 'chords', bar, beat, name, CASE WHEN step > 0 THEN 'up' || step WHEN step < 0 THEN 'down' || -step END FROM rooted)\n"
    "SELECT CASE WHEN word IS NOT NULL THEN group_concat(word, ' ') OVER ahead END, group_concat(name, ' ') OVER ahead, tune, voice, bar, beat\n"
    "FROM said WINDOW ahead AS (PARTITION BY tune, voice ORDER BY id ROWS BETWEEN CURRENT ROW AND 15 FOLLOWING)\n"
    "ORDER BY tune, voice, id;\n";

/* ---- names ---- */

static const char *const with_flats[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
static const char *const with_sharps[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const degrees[12] = {"I", "bII", "II", "bIII", "III", "IV", "bV", "V", "bVI", "VI", "bVII", "VII"};

/* A file has the keys that are struck, and not how somebody would write them. So it is flats in a key with flats. */
static const char *called(midi_key in, int pitch) { return (in.sharps < 0 ? with_flats : with_sharps)[pitch % 12]; }

/* The first note of the scale, from C up: each sharp of a key is a fifth more, and minor begins three half steps lower. */
static int first_of(midi_key in) { return ((in.sharps * 7 + (in.minor ? 9 : 0)) % 12 + 12) % 12; }

static void key_name(midi_key in, char *to, size_t size)
{
    const char *s = called(in, first_of(in));
    snprintf(to, size, "%c%s %s", s[0], s[1] == 'b' ? " flat" : s[1] ? " sharp" : "", in.minor ? "minor" : "major");
}

/* ---- where a note is ---- */

typedef struct { int bar; double beat; int group; } place;     /* the group is the beat that one counts: three of them in 12/8 */

static place place_of(const midi *m, uint32_t tick)
{
    static const midi_bars common = {0, 4, 4};
    const midi_bars *list = m->bar_count ? m->bars : &common;
    const int n = m->bar_count ? m->bar_count : 1;
    int bar = 1;
    for (int i = 0; i < n; i++) {
        const uint32_t unit = m->division * 4 / (uint32_t)list[i].unit, whole = unit * (uint32_t)list[i].beats;
        const bool last = i == n - 1;
        const uint32_t long_for = last ? 0 : list[i + 1].tick - list[i].tick;
        /* A first bar that is there only once, and shorter than the next one, is an upbeat. */
        if (!i && !last && long_for == whole && whole < m->division * 4 / (uint32_t)list[1].unit * (uint32_t)list[1].beats) bar = 0;
        if (last || tick < list[i + 1].tick) {
            const uint32_t into = (tick - list[i].tick) % whole, three = list[i].unit >= 8 && list[i].beats % 3 == 0 ? unit * 3 : unit;
            return (place){bar + (int)((tick - list[i].tick) / whole), 1 + (double)into / unit, (int)(into / three)};
        }
        bar += (int)((long_for + whole - 1) / whole);
    }
    return (place){bar, 1, 0};
}

/* ---- chords ---- */

/* A chord is which notes there are, whichever octave they are in: a bit for each, counted from the root. */
#define N(k) (1u << (k))
static const struct { const char *kind; unsigned notes; } shapes[] = {
    {"", N(0) | N(4) | N(7)}, {"m", N(0) | N(3) | N(7)}, {"7", N(0) | N(4) | N(7) | N(10)}, {"7", N(0) | N(4) | N(10)}, {"m7", N(0) | N(3) | N(7) | N(10)},
    {"maj7", N(0) | N(4) | N(7) | N(11)}, {"dim", N(0) | N(3) | N(6)}, {"dim7", N(0) | N(3) | N(6) | N(9)}, {"m7b5", N(0) | N(3) | N(6) | N(10)}, {"aug", N(0) | N(4) | N(8)},
    {"6", N(0) | N(4) | N(7) | N(9)}, {"m6", N(0) | N(3) | N(7) | N(9)}, {"sus4", N(0) | N(5) | N(7)}, {"7sus4", N(0) | N(5) | N(7) | N(10)}, {"aug7", N(0) | N(4) | N(8) | N(10)},
    {"7b5", N(0) | N(4) | N(6) | N(10)}, {"9", N(0) | N(2) | N(4) | N(7) | N(10)}, {"m9", N(0) | N(2) | N(3) | N(7) | N(10)}, {"maj9", N(0) | N(2) | N(4) | N(7) | N(11)},
    {"7b9", N(0) | N(1) | N(4) | N(7) | N(10)}, {"69", N(0) | N(2) | N(4) | N(7) | N(9)}, {"13", N(0) | N(4) | N(7) | N(9) | N(10)}};
#undef N

/* The root and the kind, or false. The bass is asked first whether it is the root. */
static bool chord_of(unsigned notes, int bass, int *root, const char **kind)
{
    for (int i = 0; i < 12; i++) {
        const int from = (bass + i) % 12;
        const unsigned seen = (notes >> from | notes << (12 - from)) & 0xfff;
        for (size_t k = 0; k < sizeof shapes / sizeof *shapes; k++)
            if (shapes[k].notes == seen) {
                *root = from;
                *kind = shapes[k].kind;
                return true;
            }
    }
    return false;
}

/* ---- the tables ---- */

typedef struct { midi_note n; place at; int voice; } struck;

/* In time, and at the same time from the last track to the first and from the bass up: so the accompaniment is before the melody. */
static int by_time(const void *a, const void *b)
{
    const struck *x = a, *y = b;
    if (x->n.tick != y->n.tick) return x->n.tick < y->n.tick ? -1 : 1;
    if (x->voice != y->voice) return y->voice - x->voice;
    return x->n.pitch - y->n.pitch;
}

typedef struct { sqlite3 *db; sqlite3_stmt *tune, *note, *chord; bool part, good; } making;

static void add(making *to, sqlite3_stmt *st)
{
    to->good = sqlite3_step(st) == SQLITE_DONE && to->good;
    sqlite3_reset(st);
    sqlite3_clear_bindings(st);
}

static double round_to(double x) { return floor(x * 1000 + 0.5) / 1000; }
static void bind_text(sqlite3_stmt *st, int i, const char *s) { sqlite3_bind_text(st, i, s, -1, SQLITE_TRANSIENT); }

/* Every note of the accompaniment that is struck on one beat belongs to the same chord. If that has no name, it is all notes of the beat. */
static void add_chords(making *to, const tune *t, const midi *m, const struck *list, int n)
{
    for (int i = 0; i < n;) {
        unsigned notes = 0, all = 0;
        int k = i, bass = 128, root = 0;
        const char *kind = NULL;
        const struck *first = NULL;
        midi_key in;
        char s[32];
        for (; k < n && list[k].at.bar == list[i].at.bar && list[k].at.group == list[i].at.group; k++) {
            all |= 1u << list[k].n.pitch % 12;
            if (!t->voices[list[k].voice].chords) continue;
            if (!first) first = &list[k];
            notes |= 1u << list[k].n.pitch % 12;
            if (list[k].n.pitch < bass) bass = list[k].n.pitch;
        }
        i = k;
        if (!first) continue;
        in = midi_key_at(m, first->n.tick);
        bind_text(to->chord, 1, t->title);
        sqlite3_bind_int(to->chord, 2, first->at.bar);
        sqlite3_bind_double(to->chord, 3, round_to(first->at.beat));
        sqlite3_bind_double(to->chord, 4, round_to(midi_seconds(m, first->n.tick)));
        bind_text(to->chord, 8, called(in, bass));
        if (chord_of(notes, bass % 12, &root, &kind) || chord_of(all, bass % 12, &root, &kind)) {
            snprintf(s, sizeof s, "%s%s", called(in, root), kind);
            bind_text(to->chord, 5, s);
            bind_text(to->chord, 6, called(in, root));
            bind_text(to->chord, 7, kind);
            snprintf(s, sizeof s, "%s%s", degrees[(root - first_of(in) + 12) % 12], kind);
            bind_text(to->chord, 9, s);
        }
        add(to, to->chord);
    }
}

static void add_tune(making *to, const tune *t)
{
    midi m;
    struck *list;
    int n = 0, bars = 0;
    double seconds = 0;
    char s[32];
    if (!midi_read(&m, t->midi, t->size)) {
        to->good = false;
        return;
    }
    list = calloc((size_t)m.n + 1, sizeof *list);
    if (!list) abort();
    for (int i = 0; i < m.n; i++) {
        const midi_note *it = &m.notes[i];
        const place at = place_of(&m, it->tick);
        const double until = midi_seconds(&m, it->tick + it->length);
        for (int v = 0; v < TUNE_VOICES && t->voices[v].name; v++) {
            if (t->voices[v].track != it->track || t->voices[v].channel != it->channel) continue;
            if (at.bar > bars) bars = at.bar;
            if (until > seconds) seconds = until;
            if (!to->part || at.bar % 3 != 2) list[n++] = (struck){*it, at, v};
            break;
        }
    }
    qsort(list, (size_t)n, sizeof *list, by_time);
    bind_text(to->tune, 1, t->title);
    bind_text(to->tune, 2, t->who);
    if (t->year) sqlite3_bind_int(to->tune, 3, t->year);
    key_name(midi_key_at(&m, 0), s, sizeof s);
    bind_text(to->tune, 4, s);
    sqlite3_bind_int(to->tune, 5, bars);
    sqlite3_bind_double(to->tune, 6, floor(seconds * 10 + 0.5) / 10);
    add(to, to->tune);
    for (int i = 0; i < n; i++) {
        const struck *it = &list[i];
        const double at = midi_seconds(&m, it->n.tick);
        bind_text(to->note, 1, t->title);
        bind_text(to->note, 2, t->voices[it->voice].name);
        sqlite3_bind_int(to->note, 3, it->at.bar);
        sqlite3_bind_double(to->note, 4, round_to(it->at.beat));
        sqlite3_bind_double(to->note, 5, round_to(at));
        sqlite3_bind_double(to->note, 6, round_to(midi_seconds(&m, it->n.tick + it->n.length) - at));
        sqlite3_bind_int(to->note, 7, it->n.pitch);
        snprintf(s, sizeof s, "%s%d", called(midi_key_at(&m, it->n.tick), it->n.pitch), it->n.pitch / 12 - 1);
        bind_text(to->note, 8, s);
        sqlite3_bind_int(to->note, 9, it->n.loud);
        add(to, to->note);
    }
    add_chords(to, t, &m, list, n);
    free(list);
    midi_free(&m);
}

static bool run(sqlite3 *db, const char *sql, const char *schema)
{
    char *s = sqlite3_mprintf(sql, schema, schema, schema, schema, schema, schema);
    const bool good = s && sqlite3_exec(db, s, NULL, NULL, NULL) == SQLITE_OK;
    if (!good) fprintf(stderr, "The tunes: %s\n", sqlite3_errmsg(db));
    sqlite3_free(s);
    return good;
}

static sqlite3_stmt *prepared(sqlite3 *db, const char *sql, const char *schema)
{
    sqlite3_stmt *st = NULL;
    char *s = sqlite3_mprintf(sql, schema);
    if (s) sqlite3_prepare_v2(db, s, -1, &st, NULL);
    sqlite3_free(s);
    return st;
}

bool tunes_make(sqlite3 *db, const char *schema, const tune *const *list, bool part)
{
    making to = {.db = db, .part = part, .good = true};
    if (!run(db, "SAVEPOINT tunes", schema)) return false;
    to.good = run(db, tables, schema);
    if (to.good) {
        to.tune = prepared(db, "INSERT INTO \"%w\".tune VALUES (?, ?, ?, ?, ?, ?)", schema);
        to.note = prepared(db, "INSERT INTO \"%w\".note (tune, voice, bar, beat, at, lasts, pitch, name, loud) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)", schema);
        to.chord = prepared(db, "INSERT INTO \"%w\".chord (tune, bar, beat, at, name, root, kind, bass, degree) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)", schema);
        to.good = to.tune && to.note && to.chord;
        for (; to.good && *list; list++) add_tune(&to, *list);
        sqlite3_finalize(to.tune);
        sqlite3_finalize(to.note);
        sqlite3_finalize(to.chord);
    }
    to.good = to.good && run(db, lines, schema) && run(db, words, schema);
    if (!to.good) sqlite3_exec(db, "ROLLBACK TO tunes", NULL, NULL, NULL);
    return run(db, "RELEASE tunes", schema) && to.good;
}

int tunes_beside(sqlite3 *db, const tune *const *list, bool part, store_table *of)
{
    if (!list || sqlite3_exec(db, "ATTACH ':memory:' AS tunes", NULL, NULL, NULL) != SQLITE_OK) return 0;
    if (!tunes_make(db, "tunes", list, part)) {
        tunes_away(db);
        return 0;
    }
    if (of) memcpy(of, about, sizeof about);
    return TUNE_TABLES;
}

void tunes_away(sqlite3 *db) { sqlite3_exec(db, "DETACH tunes", NULL, NULL, NULL); }

/* ---- a melody with a mistake in it ---- */

int tunes_pitch(const char **s)
{
    static const int halves[7] = {9, 11, 0, 2, 4, 5, 7};       /* A to G, from C up */
    const char *p = *s;
    int pitch, octave = 0;
    while (*p && !(*p >= 'A' && *p <= 'G') && !(*p >= 'a' && *p <= 'g')) p++;
    if (!*p) return -1;
    pitch = halves[(*p++ & 0x1f) - 1];
    for (; *p == '#' || *p == 'b'; p++) pitch += *p == '#' ? 1 : -1;
    if (*p < '0' || *p > '9') return -1;
    while (*p >= '0' && *p <= '9' && octave < 20) octave = octave * 10 + *p++ - '0';
    *s = p;
    pitch += (octave + 1) * 12;
    return pitch >= 0 && pitch < 128 ? pitch : -1;
}

/* It goes from one note that is right to the next one that is. If that is the next one in both, all is well. What lies between them, in the
 * tune or in the melody, is wrong: two notes further in both is a wrong note, two in the tune a missing one, and two in the melody one too
 * many. Since it goes by the steps, any key will do. */
char *tunes_find(const int *pitch, int n, int mistakes)
{
    static const char further[] = "CASE WHEN further.id - place > wanted.n - heard THEN further.id - place ELSE wanted.n - heard END - 1";
    sqlite3_str *s;
    if (mistakes < 0 || n < mistakes + 3 || n > TUNE_MELODY) return NULL;
    s = sqlite3_str_new(NULL);
    sqlite3_str_appendall(s, "WITH RECURSIVE asked (n, pitch) AS (\n    VALUES ");
    for (int i = 0; i < n; i++) sqlite3_str_appendf(s, "%s(%d, %d)", i ? ", " : "", i + 1, pitch[i]);
    sqlite3_str_appendf(s, "\n),\n"
        "walk (start, place, heard, wrong) AS (\n"
        "    SELECT id, id, n, n - 1 FROM part JOIN asked ON n <= %d\n"
        "    UNION\n"
        "    SELECT start, further.id, wanted.n,\n"
        "        wrong + %s\n"
        "    FROM walk\n"
        "    JOIN part AS here ON here.id = place\n"
        "    JOIN part AS further ON further.id BETWEEN place + 1 AND place + %d\n"
        "    JOIN asked AS was ON was.n = heard\n"
        "    JOIN asked AS wanted ON wanted.n BETWEEN heard + 1 AND heard + %d\n"
        "    WHERE further.pitch - here.pitch = wanted.pitch - was.pitch\n"
        "      AND wrong + %s <= %d\n"
        ")\n"
        "SELECT first.tune, first.voice, first.bar, first.beat, max(last.at) AS until, min(wrong + %d - heard) AS mistakes\n"
        "FROM walk\n"
        "JOIN part AS first ON first.id = start\n"
        "JOIN part AS last ON last.id = place\n"
        "WHERE wrong + %d - heard <= %d\n"
        "GROUP BY first.id, first.tune, first.voice, first.bar, first.beat\n"
        "ORDER BY mistakes, first.id", mistakes + 1, further, mistakes + 1, mistakes + 1, further, mistakes, n, n, mistakes);
    return sqlite3_str_finish(s);
}

/* What is found from one of its notes on is mostly found from the next one on as well, with a mistake more. Only the best of them counts. */
int tunes_places(sqlite3 *db, const int *pitch, int n, int mistakes, tune_place *out, int cap)
{
    char *found = tunes_find(pitch, n, mistakes), *sql = found ? sqlite3_mprintf(
        "SELECT part.id, part.note, part.tune, part.voice, part.bar, part.beat, part.at, it.until, it.mistakes FROM (%s) AS it JOIN part USING (tune, voice, bar, beat) ORDER BY it.mistakes, part.id", found) : NULL;
    sqlite3_stmt *st = NULL;
    int places = 0;
    if (sql && sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) fprintf(stderr, "The tunes: %s\n", sqlite3_errmsg(db));
    while (st && places < cap && sqlite3_step(st) == SQLITE_ROW) {
        tune_place *it = &out[places];
        bool better = false;
        it->part = sqlite3_column_int64(st, 0);
        for (int i = 0; i < places && !better; i++) better = llabs(out[i].part - it->part) <= mistakes + 1;
        if (better) continue;
        it->note = sqlite3_column_int64(st, 1);
        snprintf(it->tune, sizeof it->tune, "%s", (const char *)sqlite3_column_text(st, 2));
        snprintf(it->voice, sizeof it->voice, "%s", (const char *)sqlite3_column_text(st, 3));
        it->bar = sqlite3_column_int(st, 4);
        it->beat = sqlite3_column_double(st, 5);
        it->at = sqlite3_column_double(st, 6);
        it->until = sqlite3_column_double(st, 7);
        it->mistakes = sqlite3_column_int(st, 8);
        places++;
    }
    sqlite3_finalize(st);
    sqlite3_free(sql);
    sqlite3_free(found);
    return places;
}
