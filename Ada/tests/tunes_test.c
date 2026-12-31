/*
 * The music as tables: whether the notes are those of the files, whether the steps and the chords are what comes of them, and whether the
 * index finds what somebody finds who goes through all of it. Then the notes one by one, and the keys of the piano. And a file that is
 * broken off or wrong is no reason to stop.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cullen.h"
#include "midi.h"
#include "music.h"
#include "score.h"

static int checks, failed;
#define CHECK(is) check(is, #is, __LINE__)
static bool check(bool is, const char *what, int line)
{
    checks++;
    if (!is) {
        failed++;
        printf("%d: %s\n", line, what);
    }
    return is;
}

static sqlite3 *db;

static double number(const char *sql)
{
    sqlite3_stmt *st = NULL;
    double n = -1e9;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) printf("%s\n    %s\n", sqlite3_errmsg(db), sql);
    else if (sqlite3_step(st) == SQLITE_ROW) n = sqlite3_column_double(st, 0);
    sqlite3_finalize(st);
    return n;
}

/* All that comes back: the columns with a space between them, and the rows with a stroke */
static bool comes(const char *sql, const char *expected, int line)
{
    sqlite3_stmt *st = NULL;
    static char all[4000];
    size_t n = 0;
    all[0] = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) snprintf(all, sizeof all, "%s", sqlite3_errmsg(db));
    while (st && sqlite3_step(st) == SQLITE_ROW)
        for (int i = 0; i < sqlite3_column_count(st) && n < sizeof all - 1; i++) {
            const char *s = (const char *)sqlite3_column_text(st, i);
            n += (size_t)snprintf(all + n, sizeof all - n, "%s%s", i ? " " : n ? " | " : "", s ? s : "NULL");
        }
    sqlite3_finalize(st);
    if (!check(!strcmp(all, expected), sql, line)) printf("    %s\n    %s\n", all, expected);
    return !strcmp(all, expected);
}
#define COMES(sql, expected) comes(sql, expected, __LINE__)

/* ---- the notes ---- */

static void test_notes(void)
{
    COMES("SELECT title, who, year, key, bars FROM tune ORDER BY year", "Nocturne Chopin 1832 E flat major 37 | Deep River Coleridge-Taylor 1905 E major 67");
    COMES("SELECT tune, voice, count(*) FROM note GROUP BY 1, 2", "Deep River left hand 1139 | Deep River right hand 858 | Deep River second voice 126 | Nocturne left hand 775 | Nocturne right hand 524");
    for (const tune *const *t = countee_cullen.teaches.tunes; *t; t++) {
        char sql[300];
        midi m;
        CHECK(midi_read(&m, (*t)->midi, (*t)->size));
        snprintf(sql, sizeof sql, "SELECT count(*) = %d FROM note WHERE tune = '%s'", m.n, (*t)->title);
        CHECK(number(sql) == 1);
        /* Every one of them, by when it is struck and how high it is */
        for (int i = 0; i < m.n; i += 7) {
            snprintf(sql, sizeof sql, "SELECT count(*) FROM note WHERE tune = '%s' AND abs(at - %.4f) < 0.002 AND pitch = %d AND loud = %d", (*t)->title, midi_seconds(&m, m.notes[i].tick), m.notes[i].pitch, m.notes[i].loud);
            if (!(number(sql) >= 1)) CHECK(!"a note of the file is there");
        }
        midi_free(&m);
    }
    /* They are in time, and a bar is as long as it says: twelve eighths, or four quarters. */
    CHECK(number("SELECT count(*) FROM (SELECT at, bar, beat, lag(at) OVER w AS a, lag(bar) OVER w AS b, lag(beat) OVER w AS c FROM note WINDOW w AS (PARTITION BY tune ORDER BY id)) "
                 "WHERE at < a OR bar < b OR (bar = b AND beat < c)") == 0);
    CHECK(number("SELECT count(*) FROM note WHERE beat < 1 OR beat >= CASE tune WHEN 'Nocturne' THEN 13 ELSE 5 END") == 0);
    CHECK(number("SELECT max(abs(at - (0.5 + (bar - 1) * 6 + (beat - 1) * 0.5))) FROM note WHERE tune = 'Nocturne' AND bar BETWEEN 1 AND 31") < 0.002);
    CHECK(number("SELECT max(abs(at - ((bar - 1) * 4 + beat - 1) * 60 / 50.0)) FROM note WHERE tune = 'Deep River' AND bar <= 5") < 0.002);
    /* Chopin's begins with an upbeat, and the letters say how high a note is. */
    COMES("SELECT bar, beat, name, pitch FROM note WHERE tune = 'Nocturne' ORDER BY id LIMIT 1", "0 1.0 Bb4 70");
    COMES("SELECT group_concat(name, ' ') FROM (SELECT name FROM note WHERE tune = 'Nocturne' AND voice = 'right hand' ORDER BY id LIMIT 7)", "Bb4 G5 F5 G5 F5 Eb5 Bb4");
    CHECK(number("SELECT count(*) FROM note WHERE pitch <> 12 * (substr(name, -1) + 1) + CASE substr(name, 1, length(name) - 1) WHEN 'C' THEN 0 WHEN 'C#' THEN 1 WHEN 'Db' THEN 1 WHEN 'D' THEN 2 WHEN 'D#' THEN 3 "
                 "WHEN 'Eb' THEN 3 WHEN 'E' THEN 4 WHEN 'F' THEN 5 WHEN 'F#' THEN 6 WHEN 'Gb' THEN 6 WHEN 'G' THEN 7 WHEN 'G#' THEN 8 WHEN 'Ab' THEN 8 WHEN 'A' THEN 9 WHEN 'A#' THEN 10 "
                 "WHEN 'Bb' THEN 10 WHEN 'B' THEN 11 END") == 0);
    /* They have the names that go with the key: four sharps, none, four flats, and four sharps again. */
    COMES("SELECT min(bar), max(bar) FROM note WHERE name LIKE '_b%'", "0 48");
    CHECK(number("SELECT count(*) FROM note WHERE tune = 'Deep River' AND (name LIKE '_b%') <> (bar BETWEEN 43 AND 48 AND pitch % 12 IN (1, 3, 6, 8, 10))") == 0);
}

/* ---- the chords ---- */

static void test_chords(void)
{
    COMES("SELECT bar, group_concat(coalesce(name, '?'), ' ') FROM (SELECT * FROM chord WHERE tune = 'Nocturne' ORDER BY id) WHERE bar BETWEEN 1 AND 4 GROUP BY bar",
          "1 Eb ? Eb Ebmaj7 | 2 C7 C7 ? Fm | 3 Bb7 G7 Cm Adim7 | 4 Bb7sus4 Bb7 Eb Eb");
    COMES("SELECT degree FROM chord WHERE tune = 'Nocturne' AND bar = 3 ORDER BY id", "V7 | III7 | VIm | bVdim7");
    COMES("SELECT root, kind, bass FROM chord WHERE tune = 'Nocturne' AND bar = 3 AND beat = 4", "G 7 B");
    COMES("SELECT tune, count(*), count(name) FROM chord GROUP BY tune", "Deep River 263 193 | Nocturne 134 120");
    /* If the accompaniment has no third, the melody can have it. And the degree goes by the key that the piece is in there. */
    COMES("SELECT name, bass FROM chord WHERE tune = 'Deep River' AND bar = 3 ORDER BY id", "E E | C#m C# | G#m G# | C#m C#");
    COMES("SELECT bar, name, degree FROM chord WHERE tune = 'Deep River' AND bar IN (1, 22, 43, 67) AND beat = 1", "1 E I | 22 C I | 43 Ab I | 67 E I");
    /* A chord is made of the notes that are struck on its beat, and nothing else: its root and the bass are among them. */
    CHECK(number("SELECT count(*) FROM chord WHERE NOT EXISTS (SELECT 1 FROM note WHERE note.tune = chord.tune AND note.bar = chord.bar AND note.beat BETWEEN chord.beat AND chord.beat + 2.999 "
                 "AND substr(note.name, 1, length(note.name) - 1) = bass)") == 0);
    CHECK(number("SELECT count(*) FROM chord WHERE root IS NOT NULL AND NOT EXISTS (SELECT 1 FROM note WHERE note.tune = chord.tune AND note.bar = chord.bar "
                 "AND note.beat BETWEEN chord.beat AND chord.beat + 2.999 AND substr(note.name, 1, length(note.name) - 1) = root)") == 0);
    CHECK(number("SELECT count(*) FROM chord WHERE name <> root || kind OR (name IS NULL) <> (degree IS NULL)") == 0);
}

/* ---- the index ---- */

/* Whether the n-th step of a text is that word, or begins like it if there is a star */
static bool goes_like(const char *steps, const char *const *phrase, int n)
{
    for (int i = 0; i < n; i++) {
        const size_t word = strcspn(steps, " "), own = strcspn(phrase[i], "*");
        if (!*steps || word < own || strncmp(steps, phrase[i], own) || (!phrase[i][own] && word != own)) return false;
        steps += word + (steps[word] == ' ');
    }
    return true;
}

static void test_index(void)
{
    static const char *const words[] = {"up*", "down*", "same", "up1", "up2", "up5", "down1", "down2", "down3", "down5"};
    enum { MANY = sizeof words / sizeof *words };
    char **steps = NULL;
    int n = 0;
    sqlite3_stmt *st = NULL;
    /* What a step is comes of the two notes, by whichever way one finds it. */
    CHECK(number("WITH top AS (SELECT min(id) AS id, tune, voice, bar, beat, max(pitch) AS pitch FROM note GROUP BY tune, voice, bar, beat), "
                 "two AS (SELECT *, lead(pitch) OVER (PARTITION BY tune, voice ORDER BY id) - pitch AS step FROM top) "
                 "SELECT count(*) FROM two JOIN melody USING (tune, voice, bar, beat) WHERE step IS NOT NULL "
                 "AND steps || ' ' NOT LIKE CASE WHEN step > 0 THEN 'up' || step WHEN step < 0 THEN 'down' || -step ELSE 'same' END || ' %'") == 0);
    CHECK(number("SELECT count(*) FROM melody WHERE voice <> 'chords'") == number("SELECT count(*) FROM (SELECT DISTINCT tune, voice, bar, beat FROM note)"));
    CHECK(sqlite3_prepare_v2(db, "SELECT coalesce(steps, '') FROM melody", -1, &st, NULL) == SQLITE_OK);
    while (sqlite3_step(st) == SQLITE_ROW) {
        steps = realloc(steps, (size_t)(n + 1) * sizeof *steps);
        if (!steps) abort();
        steps[n++] = copy_of((const char *)sqlite3_column_text(st, 0));
    }
    sqlite3_finalize(st);
    /* Every phrase of three of these words: as many as somebody counts who reads all of it */
    for (int a = 0; a < MANY; a++)
        for (int b = 0; b < MANY; b++)
            for (int c = 0; c < MANY; c++) {
                const char *const phrase[] = {words[a], words[b], words[c]};
                char sql[200];
                int want = 0;
                for (int i = 0; i < n; i++) want += goes_like(steps[i], phrase, 3);
                snprintf(sql, sizeof sql, "SELECT count(*) FROM melody WHERE steps MATCH '^%s + %s + %s'", words[a], words[b], words[c]);
                if (!CHECK(number(sql) == want)) printf("    %s: not %d\n", sql, want);
            }
    for (int i = 0; i < n; i++) free(steps[i]);
    free(steps);
}

/* ---- a melody with a mistake in it ---- */

typedef struct { int64_t id; int voice, pitch; } line_note;
static line_note *line;
static int line_n;

static void read_parts(void)
{
    sqlite3_stmt *st = NULL;
    CHECK(sqlite3_prepare_v2(db, "SELECT id, dense_rank() OVER (ORDER BY tune, voice), pitch FROM part ORDER BY id", -1, &st, NULL) == SQLITE_OK);
    while (sqlite3_step(st) == SQLITE_ROW) {
        line = realloc(line, (size_t)(line_n + 1) * sizeof *line);
        if (!line) abort();
        line[line_n++] = (line_note){sqlite3_column_int64(st, 0), sqlite3_column_int(st, 1), sqlite3_column_int(st, 2)};
    }
    sqlite3_finalize(st);
}

/* How many mistakes there are if the first note that is right is this one of the part, or `most` + 1 if there are more than that. For each
 * note of the melody that this can be, it is as many as are before it, and the distance of Levenshtein between what comes after them. */
static int mistakes_from(int first, const int *melody, int n, int most)
{
    int best = most + 1;
    for (int from = 0; from <= most && from < n; from++) {
        int row[TUNE_MELODY + 1] = {0}, end;
        const int key = line[first].pitch - melody[from];
        for (int k = from; k < n; k++) row[k] = k - from;
        end = row[n - 1];
        for (int j = first + 1; j < line_n && line[j].voice == line[first].voice && j <= first + n + most; j++) {
            int before = row[from];
            row[from]++;
            for (int k = from + 1; k < n; k++) {
                const int here = before + (line[j].pitch - melody[k] != key), above = row[k] + 1, left = row[k - 1] + 1;
                before = row[k];
                row[k] = here < above ? here < left ? here : left : above < left ? above : left;
            }
            if (row[n - 1] < end) end = row[n - 1];
        }
        if (from + end < best) best = from + end;
    }
    return best;
}

static int some(int n)
{
    static unsigned random = 5;
    random = random * 1103515245u + 12345u;
    return (int)((random >> 8) % (unsigned)n);
}

/* What SQL finds is what somebody finds who compares the melody with every place there is. */
static void test_places(void)
{
    int found = 0;
    read_parts();
    CHECK(line_n == (int)number("SELECT count(*) FROM melody WHERE voice <> 'chords'"));
    CHECK(number("SELECT count(*) FROM part JOIN note ON note.id = part.note WHERE part.pitch <> note.pitch OR part.name <> note.name OR part.at <> note.at OR part.voice <> note.voice") == 0);
    CHECK(number("SELECT count(*) FROM part AS a JOIN part AS b ON b.id = a.id + 1 WHERE a.tune <> b.tune OR a.voice <> b.voice OR b.step IS NOT b.pitch - a.pitch") == 0);
    CHECK(number("SELECT count(*) - sum(step IS NOT NULL) FROM part") == 5);
    for (int k = 0; k < 400; k++) {
        const int at_most = k % 3, all = 8 + some(6), key = some(25) - 12;
        int melody[TUNE_MELODY], n = 0, first, want = 0, got = 0, wrong = 0;
        bool there = false;
        char *sql;
        tune_place places[200];
        sqlite3_stmt *st = NULL;
        do first = some(line_n - all); while (line[first].voice != line[first + all - 1].voice);
        for (int i = 0; i < all; i++) melody[n++] = line[first + i].pitch + key;
        /* A wrong note, a missing one, or one too many, wherever that is */
        for (int i = 0; i < at_most; i++) {
            const int where = some(n), what = some(3);
            if (what == 0) melody[where] += some(2) ? 1 + some(3) : -1 - some(3);
            else if (what == 1) memmove(&melody[where], &melody[where + 1], sizeof *melody * (size_t)(--n - where));
            else {
                memmove(&melody[where + 1], &melody[where], sizeof *melody * (size_t)(n++ - where));
                melody[where] += some(2) ? 1 + some(3) : -1 - some(3);
            }
        }
        for (int i = 0; i < line_n; i++) want += mistakes_from(i, melody, n, at_most) <= at_most;
        sql = tunes_find(melody, n, at_most);
        if (!CHECK(sql && sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK)) printf("    %s\n", sqlite3_errmsg(db));
        while (st && sqlite3_step(st) == SQLITE_ROW) {
            char begins[300];
            int i = 0;
            snprintf(begins, sizeof begins, "SELECT id FROM part WHERE tune = '%s' AND voice = '%s' AND bar = %d AND beat = %.17g", (const char *)sqlite3_column_text(st, 0),
                     (const char *)sqlite3_column_text(st, 1), sqlite3_column_int(st, 2), sqlite3_column_double(st, 3));
            const int64_t id = (int64_t)number(begins);
            while (i < line_n && line[i].id != id) i++;
            wrong += i == line_n || mistakes_from(i, melody, n, at_most) != sqlite3_column_int(st, 5);
            got++;
        }
        sqlite3_finalize(st);
        sqlite3_free(sql);
        if (!CHECK(got == want && !wrong)) printf("    melody %d: %d places, and not %d, %d of them with other mistakes\n", k, got, want, wrong);
        /* And the one that it was made from is among them. */
        got = tunes_places(db, melody, n, at_most, places, 200);
        for (int i = 0; i < got; i++) there = there || (places[i].part >= line[first].id - at_most - 1 && places[i].part <= line[first].id + at_most + 1);
        found += there;
        CHECK(there && (at_most || places[0].mistakes == 0));
        for (int i = 1; i < got; i++) CHECK(places[i].mistakes >= places[i - 1].mistakes);
    }
    CHECK(found == 400);
    CHECK(!tunes_find((const int[]){60, 62, 64}, 3, 1) && !tunes_find((const int[]){60, 62, 64}, 3, -1));
    {
        const char *s = " Bb4, G5 F#5 cb4 X9 C5";
        CHECK(tunes_pitch(&s) == 70 && tunes_pitch(&s) == 79 && tunes_pitch(&s) == 78 && tunes_pitch(&s) == 59 && tunes_pitch(&s) == 72 && tunes_pitch(&s) == -1);
    }
    free(line);
}

/* ---- note by note ---- */

/* How many rows there are, and the first value of the first */
static int rows_of(sqlite3 *of, const char *sql, char *to, size_t size)
{
    sqlite3_stmt *st = NULL;
    int rows = 0;
    to[0] = 0;
    if (sqlite3_prepare_v2(of, sql, -1, &st, NULL) != SQLITE_OK) printf("%s\n    %s\n", sqlite3_errmsg(of), sql);
    for (; st && sqlite3_step(st) == SQLITE_ROW; rows++)
        if (!rows) snprintf(to, size, "%s", sqlite3_column_text(st, 0) ? (const char *)sqlite3_column_text(st, 0) : "");
    sqlite3_finalize(st);
    return rows;
}

/* Whatever a document says about a note is what the tables say, and a filter by any of its values has that note in it. */
static void test_score(void)
{
    static score s;                                /* It begins empty. */
    sqlite3 *desk = NULL;
    int filters = 0;
    CHECK(sqlite3_open(":memory:", &desk) == SQLITE_OK && sqlite3_exec(desk, "ATTACH ':memory:' AS tunes", NULL, NULL, NULL) == SQLITE_OK);
    CHECK(tunes_make(desk, "tunes", countee_cullen.teaches.tunes, false));
    for (int k = 0; countee_cullen.teaches.tunes[k]; k++) {
        const tune *of = countee_cullen.teaches.tunes[k];
        char sql[1600], said[300];
        if (!CHECK(score_open(&s, desk, of) && s.of == of)) continue;
        snprintf(sql, sizeof sql, "SELECT count(*) FROM note WHERE tune = '%s'", of->title);
        rows_of(desk, sql, said, sizeof said);
        CHECK(s.all == atoi(said) && s.n == s.all && !s.filtered);
        for (int bar = 0; bar <= s.bars; bar++) CHECK(s.bar_at[bar + 1] >= s.bar_at[bar]);
        for (int i = 0; i < s.all; i += 1 + i % 5) {
            const score_note *it = &s.notes[i];
            const char *name = it->name;
            score_field fields[SCORE_FIELDS];
            const int n = score_fields(&s, it, fields), now = score_at(&s, it->at);
            char called[8];
            CHECK(n >= 7 && n <= SCORE_FIELDS && tunes_pitch(&name) == it->pitch && !*name);
            score_name(&s, it->pitch, called);
            name = called;
            CHECK(tunes_pitch(&name) == it->pitch);
            /* What is in front at the time of a note is that note, or one that is struck with it. */
            CHECK(score_place(&s, it->id) == i && now >= i && s.notes[now].at - it->at < 0.0011);
            snprintf(sql, sizeof sql, "SELECT coalesce((SELECT name FROM chord WHERE tune = '%s' AND at <= %.3f + 0.001 ORDER BY id DESC LIMIT 1), '')", of->title, it->at);
            rows_of(desk, sql, said, sizeof said);
            CHECK(!strcmp(said, it->chord < 0 ? "" : s.chords[it->chord].name));
            for (int f = 0; f < n; f++) {
                char *its;
                CHECK(fields[f].shown[0] && strlen(fields[f].shown) + 1 < sizeof fields[f].shown);
                if (!fields[f].where[0] || i % 3) continue;
                filters++;
                if (!CHECK(score_filter(&s, desk, fields[f].where, fields[f].description))) continue;
                CHECK(s.filtered && s.n <= s.all && s.notes[s.list[score_place(&s, it->id)]].id == it->id);
                its = score_sql(&s);
                if (!CHECK(its && rows_of(desk, its, said, sizeof said) == s.n)) printf("    %s\n", its ? its : "");
                free(its);
                score_clear(&s);
                CHECK(s.n == s.all && !s.filtered);
            }
        }
        CHECK(score_at(&s, -3) == 0 && score_at(&s, 1e6) == s.all - 1 && score_place(&s, 1 << 30) == s.all - 1);
        CHECK(!score_filter(&s, desk, "bar = 1000", "Bar is 1000") && s.n == s.all && !s.filtered);
    }
    CHECK(filters > 500);
    {
        /* The theme of the Nocturne, a tone higher and with a wrong note, is where it begins. A melody that isn't there changes nothing. */
        const int theme[] = {72, 81, 79, 80, 79, 77, 72, 81}, none[] = {60, 60, 60, 60, 60, 61, 60, 60};
        CHECK(score_open(&s, desk, countee_cullen.teaches.tunes[1]) && !strcmp(s.of->title, "Nocturne"));
        CHECK(score_find(&s, desk, theme, 8) == 1 && s.n == 1 && s.list[0] == 0 && s.filtered);
        CHECK(!strcmp(s.description, "Melody is C5 A5 G5 Ab5 G5 F5 C5 A5"));
        CHECK(!score_find(&s, desk, none, 8) && s.n == 1);
    }
    score_close(&s);
    CHECK(!s.of && !s.notes && !s.n);
    sqlite3_close(desk);
}

/* ---- a key of the piano ---- */

enum { RATE = 22050 };
#define TURN 6.28318530717958647692

/* How much of this frequency there is (Goertzel's algorithm) */
static double much_of(const int16_t *samples, int n, double frequency)
{
    const double c = 2 * cos(TURN * frequency / RATE);
    double a = 0, b = 0;
    for (int i = 0; i < n; i++) {
        const double x = samples[i * 2] * (0.5 - 0.5 * cos(TURN * i / n)) + c * a - b;
        b = a;
        a = x;
    }
    return sqrt(a * a + b * b - c * a * b);
}

static double loudness(const int16_t *samples, int n)
{
    double sum = 0;
    for (int i = 0; i < n * 2; i++) sum += (double)samples[i] * samples[i];
    return sqrt(sum / (n * 2));
}

/* A key that is struck is heard at once, with its own pitch and for as long as it is asked for, whether the piano plays or not. */
static void test_keys(void)
{
    static int16_t samples[RATE * 2 * 2];
    const tune *of = countee_cullen.teaches.tunes[1];
    music *m = music_open(of->midi, of->size, RATE);
    double at_first;
    if (!CHECK(m != NULL)) return;
    music_play(m, false);
    music_render(m, samples, RATE);
    CHECK(loudness(samples, RATE) == 0);
    for (int pitch = 21; pitch <= 108; pitch += 3) {
        double most = 0;
        int best = 0;
        music_strike(m, pitch, 80, 2);
        music_render(m, samples, RATE * 2);
        at_first = loudness(samples, RATE / 2);
        for (int by = -5; by <= 5; by++) {
            const double much = much_of(samples, RATE * 2, 440 * pow(2, (pitch + by - 69) / 12.0));
            if (much > most) best = by;
            most = much > most ? much : most;
        }
        if (!CHECK(!best && most > 0)) printf("    key %d sounds like %d\n", pitch, pitch + best);
        CHECK(music_at(m) == 0);
        /* It is let go, and after a second nothing is left of it. */
        music_render(m, samples, RATE * 2);
        if (!CHECK(at_first > 100 && loudness(samples + RATE * 2, RATE) < at_first / 100)) printf("    key %d: %.1f, and then %.1f\n", pitch, at_first, loudness(samples + RATE * 2, RATE));
    }
    /* After the last note, while the piano waits, and across the moment when it begins again */
    music_play(m, true);
    music_seek(m, music_length(m) + 4.5);
    music_render(m, samples, RATE / 4);
    CHECK(loudness(samples, RATE / 4) == 0);
    music_strike(m, 60, 80, 0.5);
    music_render(m, samples, RATE / 4);
    CHECK(loudness(samples, RATE / 4) > 100);
    music_render(m, samples, RATE);
    CHECK(music_at(m) > 0 && music_at(m) < 1);
    music_close(m);
}

/* ---- how it is played ---- */

/* "Deep River" says itself how it is played. It begins with a chord that is rolled from the bass up, and very softly. */
static void test_played(void)
{
    static int16_t samples[RATE * 6 * 2];
    const tune *of = countee_cullen.teaches.tunes[0];
    music *m = music_open(of->midi, of->size, RATE);
    midi file;
    double soft, loud;
    if (!CHECK(m != NULL && midi_read(&file, of->midi, of->size))) return;
    CHECK(file.key_count == 4 && file.roll_count > 60 && file.pedal_count > 200);
    CHECK(midi_key_at(&file, 0).sharps == 4 && midi_key_at(&file, 19 * 1920 - 1).sharps == 4 && midi_key_at(&file, 19 * 1920).sharps == 0);
    CHECK(midi_key_at(&file, 42 * 1920).sharps == -4 && midi_key_at(&file, 48 * 1920).sharps == 4 && midi_key_at(&file, 1u << 31).sharps == 4);
    midi_free(&file);
    /* At the beginning there is nothing before the beat, so there the lowest note is on it, and G#3 is the fourth of five. */
    music_render(m, samples, RATE / 2);
    CHECK(much_of(samples, RATE / 25, 82.41) > 5 * much_of(samples, RATE / 25, 123.47));
    CHECK(much_of(samples + RATE / 5 * 2, RATE / 25, 207.65) > 5 * much_of(samples, RATE / 25, 207.65));
    /* Later the highest note is on the beat, and the others are before it: bar 2 is after 4.8 seconds, and G#4 is the highest of six. */
    music_close(m);
    m = music_open(of->midi, of->size, RATE);
    music_seek(m, 4.5);
    music_render(m, samples, RATE / 2);
    CHECK(loudness(samples, RATE / 20) == 0 && loudness(samples + RATE * 12 / 100 * 2, RATE / 25) > 0);
    CHECK(much_of(samples + RATE * 32 / 100 * 2, RATE / 25, 830.61) > 4 * much_of(samples + RATE * 12 / 100 * 2, RATE / 25, 830.61));
    music_seek(m, 0);
    music_render(m, samples, RATE * 6);
    soft = loudness(samples, RATE * 6);
    music_seek(m, number("SELECT min(at) FROM note WHERE tune = 'Deep River' AND bar = 43"));
    music_render(m, samples, RATE * 6);
    loud = loudness(samples, RATE * 6);
    if (!CHECK(loud > soft * 3)) printf("    %.0f, and very softly %.0f\n", loud, soft);
    music_close(m);
}

/* ---- the page ---- */

/* What POTSLOP/MUSIC.md says besides its statements */
static void test_findings(void)
{
    CHECK(number("SELECT count(*) FROM note") == 3422);
    COMES("SELECT substr(steps, 1, 35) FROM melody WHERE tune = 'Nocturne' AND voice = 'right hand' LIMIT 1", "up9 down2 up2 down2 down2 down5 up9");
    COMES("SELECT tune, voice, count(*) FROM melody WHERE names MATCH '^B6 + Bb6 + C7 + A6' GROUP BY 1, 2", "Nocturne right hand 12");
    COMES("SELECT tune, voice, group_concat(bar, ' ') FROM melody WHERE steps MATCH '^down1 + up1 + down3' AND voice <> 'chords' GROUP BY 1, 2", "Deep River left hand 21 34 43 | Deep River right hand 21 32 34 43");
    COMES("SELECT sum(kind IN ('', 'm')) * 1.0 / count(name) > 0.5 FROM chord WHERE tune = 'Nocturne'", "1");
    COMES("SELECT tune, count(*) FROM chord WHERE name IS NULL GROUP BY tune", "Deep River 70 | Nocturne 14");
    COMES("WITH hand AS (SELECT bar, group_concat(name || beat, ' ') AS notes FROM (SELECT * FROM note WHERE tune = 'Nocturne' AND voice = 'right hand' ORDER BY id) GROUP BY bar) "
          "SELECT count(*) FROM hand AS a JOIN hand AS b USING (notes) WHERE a.bar < b.bar AND a.bar BETWEEN 1 AND 4", "0");
}

/* From here to there, with one space between the words. False if there is none like it. */
static bool words_until(const char **s, const char *until, char *to, size_t size)
{
    const char *end = strstr(*s, until);
    size_t n = 0;
    if (!end) return false;
    for (const char *p = *s; p < end && n + 2 < size; p++) {
        if (*p == ' ' || *p == '\n') {
            if (n && to[n - 1] != ' ') to[n++] = ' ';
        } else to[n++] = *p;
    }
    while (n && to[n - 1] == ' ') n--;
    to[n] = 0;
    *s = end + strlen(until);
    return true;
}

/* Its statements, each with what comes of it below */
static void test_page(const char *path)
{
    static char page[60000], sql[4000], says[4000], got[4000];
    FILE *f = fopen(path, "rb");
    const char *s = page;
    int statements = 0;
    if (!CHECK(f != NULL)) return;
    page[fread(page, 1, sizeof page - 1, f)] = 0;
    fclose(f);
    while ((s = strstr(s, "```sql\n"))) {
        sqlite3_stmt *st = NULL;
        size_t n = 0;
        s += 7;
        if (!CHECK(words_until(&s, "```\n\n```\n", sql, sizeof sql) && words_until(&s, "```", says, sizeof says))) break;
        statements++;
        got[0] = 0;
        if (CHECK(sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK)) {
            for (int i = 0; i < sqlite3_column_count(st); i++) n += (size_t)snprintf(got + n, sizeof got - n, "%s%s", n ? " " : "", sqlite3_column_name(st, i));
            while (sqlite3_step(st) == SQLITE_ROW)
                for (int i = 0; i < sqlite3_column_count(st) && n < sizeof got; i++) {
                    const char *cell = (const char *)sqlite3_column_text(st, i);
                    if (cell && *cell) n += (size_t)snprintf(got + n, sizeof got - n, " %s", cell);
                }
            while (n && got[n - 1] == ' ') got[--n] = 0;
            for (char *two; (two = strstr(got, "  "));) memmove(two, two + 1, strlen(two));
        } else printf("    %s\n    %s\n", sqlite3_errmsg(db), sql);
        sqlite3_finalize(st);
        if (!CHECK(!strcmp(got, says))) printf("    %s\n    %s\n    %s\n", sql, got, says);
    }
    CHECK(statements == 12);
}

/* ---- what else can happen ---- */

static void test_part(void)
{
    sqlite3 *whole = db, *part = NULL;
    store_table about[TUNE_TABLES];
    CHECK(sqlite3_open(":memory:", &part) == SQLITE_OK && tunes_beside(part, countee_cullen.teaches.tunes, true, about) == TUNE_TABLES);
    db = part;
    CHECK(number("SELECT count(*) FROM tunes.note WHERE bar % 3 = 2") == 0 && number("SELECT count(*) FROM note") > 1000);
    CHECK(number("SELECT count(*) FROM tune") == 2);
    for (int i = 0; i < TUNE_TABLES; i++) {
        /* The list says the columns that there are. */
        const char *const name[] = {about[i].name};
        char *columns = ask_text(db, "SELECT group_concat(name, '  ') FROM (SELECT name FROM pragma_table_info(?1) ORDER BY cid)", 1, name);
        CHECK(columns && !strcmp(columns, about[i].columns));
        free(columns);
    }
    tunes_away(part);
    CHECK(sqlite3_exec(part, "SELECT * FROM note", NULL, NULL, NULL) == SQLITE_ERROR);
    CHECK(tunes_beside(part, NULL, false, NULL) == 0);
    sqlite3_close(part);
    db = whole;
}

/* A file that ends too soon, and one in which something is wrong. What comes of it is somebody else's business, but it comes to an end. */
static void test_broken(void)
{
    const tune *t = countee_cullen.teaches.tunes[0];
    unsigned char *bytes = malloc(t->size);
    unsigned random = 7;
    int read = 0;
    if (!bytes) abort();
    for (size_t n = 0; n < t->size; n += n < 60 ? 1 : 97) {
        /* Copied, so that whoever reads too far is found out */
        unsigned char *some = malloc(n + 1);
        midi m;
        if (!some) abort();
        memcpy(some, t->midi, n);
        some = realloc(some, n ? n : 1);
        if (midi_read(&m, some, n)) {
            read++;
            for (int i = 0; i < m.n; i++) CHECK(m.notes[i].pitch < 128 && m.notes[i].track < m.tracks);
        }
        midi_free(&m);
        free(some);
    }
    CHECK(read > 100);
    for (int k = 0; k < 400; k++) {
        tune wrong = *t;
        const tune *const list[] = {&wrong, NULL};
        sqlite3 *other = NULL;
        memcpy(bytes, t->midi, t->size);
        for (int i = 0; i < 1 + k % 20; i++) {
            random = random * 1103515245u + 12345u;
            bytes[(random >> 8) % (k % 2 ? 200 : t->size)] = (unsigned char)(random >> 16);
        }
        wrong.midi = bytes;
        sqlite3_open(":memory:", &other);
        tunes_make(other, "main", list, false);
        sqlite3_close(other);
    }
    free(bytes);
    CHECK(true);
}

int main(int argc, char **argv)
{
    CHECK(sqlite3_open(":memory:", &db) == SQLITE_OK && tunes_make(db, "main", countee_cullen.teaches.tunes, false));
    test_notes();
    test_chords();
    test_index();
    test_places();
    test_score();
    test_keys();
    test_played();
    test_findings();
    if (argc > 1) test_page(argv[1]);
    test_part();
    test_broken();
    sqlite3_close(db);
    printf("%d checks, %d failed\n", checks, failed);
    return failed != 0;
}
