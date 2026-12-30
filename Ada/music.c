/*
 * MIDI files as tables of SQLite, for whoever wants to ask their own: tunes.h has what is in them, and POTSLOP/MUSIC.md what can be asked.
 *
 *     ada-music FILE.sqlite [--melody "Bb4 G5 F5 Gb5 F5 Eb5 Bb4 G5"] [--mistakes N] [SONG.mid...]
 *
 * With a melody it says where that is, in whatever key. As many mistakes are allowed as somebody says, or else one.
 *
 * Without a song it is the two that are played at Ada's desk and at Countee Cullen's. Of any other nobody has said which hand is which. So
 * every track and channel is a voice of its own, by the name of its track, and the chords are read from the one that strikes the most notes
 * at once. Drums have no pitch, and stay away.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cullen.h"
#include "midi.h"

enum { SONGS = 200, DRUMS = 9 };

typedef struct {
    tune is;
    char title[120], names[TUNE_VOICES][60];
    unsigned char *bytes;
} song;

static unsigned char *load(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    unsigned char *bytes = NULL;
    long n;
    *size = 0;
    if (!f) return NULL;
    if (!fseek(f, 0, SEEK_END) && (n = ftell(f)) > 0 && !fseek(f, 0, SEEK_SET) && (bytes = malloc((size_t)n))) *size = fread(bytes, 1, (size_t)n, f);
    fclose(f);
    return bytes;
}

/* What it is called: the name of the file, and a number more if there is one with that name already */
static void name_it(song *all, int which, const char *path)
{
    const char *slash = strrchr(path, '/'), *name = slash ? slash + 1 : path, *dot = strrchr(name, '.');
    const int n = dot && dot > name ? (int)(dot - name) : (int)strlen(name);
    int again = 1;
    snprintf(all[which].title, sizeof all[which].title, "%.*s", n < 100 ? n : 100, name);
    for (int i = 0; i < which; i++)
        if (!strcmp(all[i].title, all[which].title)) {
            snprintf(all[which].title, sizeof all[which].title, "%.*s (%d)", n < 100 ? n : 100, name, ++again);
            i = -1;
        }
    all[which].is.title = all[which].title;
}

static bool find_voices(song *it)
{
    midi m;
    int voices = 0, best = -1;
    double most = 1.2;                             /* A voice that hardly ever strikes two at once has no chords. */
    if (!midi_read(&m, it->is.midi, it->is.size)) {
        midi_free(&m);
        return false;
    }
    for (int i = 0; i < m.n; i++) {
        const midi_note *n = &m.notes[i];
        bool known = n->channel == DRUMS;
        for (int v = 0; v < voices; v++) known = known || (it->is.voices[v].track == n->track && it->is.voices[v].channel == n->channel);
        if (known || voices == TUNE_VOICES) continue;
        it->is.voices[voices] = (tune_voice){n->track, n->channel, it->names[voices], false};
        voices++;
    }
    for (int v = 0; v < voices; v++) {
        const tune_voice *is = &it->is.voices[v];
        int notes = 0, strikes = 0, same = 0;
        bool alone = true;
        uint32_t last = UINT32_MAX;
        for (int i = 0; i < m.n; i++) {
            if (m.notes[i].track != is->track || m.notes[i].channel != is->channel) continue;
            notes++;
            strikes += m.notes[i].tick != last;
            last = m.notes[i].tick;
        }
        if (strikes && (double)notes / strikes > most) {
            most = (double)notes / strikes;
            best = v;
        }
        /* The track is enough of a name if no other voice has the same. */
        for (int o = 0; o < voices; o++) {
            alone = alone && (o == v || it->is.voices[o].track != is->track);
            same += o != v && m.names[is->track][0] && !strcmp(m.names[it->is.voices[o].track], m.names[is->track]);
        }
        if (!m.names[is->track][0]) snprintf(it->names[v], sizeof it->names[v], alone ? "track %d" : "track %d, channel %d", is->track + 1, is->channel + 1);
        else if (same) snprintf(it->names[v], sizeof it->names[v], "%s %d", m.names[is->track], v + 1);
        else snprintf(it->names[v], sizeof it->names[v], "%s", m.names[is->track]);
    }
    if (best >= 0) it->is.voices[best].chords = true;
    midi_free(&m);
    return voices > 0;
}

static int print_row(void *unused, int n, char **values, char **names)
{
    (void)unused;
    (void)names;
    for (int i = 0; i < n; i++) printf("%s%s", i ? "   " : "  ", values[i] ? values[i] : "");
    printf("\n");
    return 0;
}

/* Of all phrases, the longest that is in more than one song. In the order of the alphabet, those that begin in the same way are next to one
 * another. So it is enough to look at two neighbours each time. Somebody who only strikes the same key again and again has no phrase. */
static void in_common(sqlite3 *db)
{
    sqlite3_stmt *st = NULL;
    char last[200] = "", tune_of_last[120] = "", best[200] = "", *sql;
    int most = 0;
    if (sqlite3_prepare_v2(db, "SELECT tune, steps || ' ' FROM melody WHERE voice <> 'chords' AND steps <> '' ORDER BY 2", -1, &st, NULL) != SQLITE_OK) return;
    while (sqlite3_step(st) == SQLITE_ROW) {
        const char *title = (const char *)sqlite3_column_text(st, 0), *steps = (const char *)sqlite3_column_text(st, 1);
        int words = 0, until = 0;
        bool moves = false;
        for (int i = 0; steps[i] && steps[i] == last[i]; i++) {
            if (steps[i] != ' ') continue;
            words++;
            moves = moves || strncmp(steps + until, "same", 4);
            until = i + 1;
        }
        if (moves && words > most && strcmp(title, tune_of_last)) {
            most = words;
            snprintf(best, sizeof best, "%.*s", until - 1, steps);
        }
        snprintf(last, sizeof last, "%s", steps);
        snprintf(tune_of_last, sizeof tune_of_last, "%s", title);
    }
    sqlite3_finalize(st);
    if (!most) return;
    printf("\nThe longest phrase that is in more than one of them, in whatever key:\n  %s\n", best);
    sql = sqlite3_mprintf("SELECT printf('%%-24s', tune), printf('bar %%3d', bar), voice FROM melody "
                          "WHERE steps MATCH '^' || replace(%Q, ' ', ' + ') AND voice <> 'chords' ORDER BY tune, bar LIMIT 20", best);
    if (sql) sqlite3_exec(db, sql, print_row, NULL, NULL);
    sqlite3_free(sql);
}

/* Where a melody is. False if it is none. */
static bool places_of(sqlite3 *db, const char *melody, int mistakes)
{
    tune_place found[20];
    int pitch[TUNE_MELODY], n = 0, places;
    const char *s = melody;
    mistakes = mistakes < 0 ? 0 : mistakes > 5 ? 5 : mistakes;     /* With more of them, everything is like everything. */
    for (int p; n < TUNE_MELODY && (p = tunes_pitch(&s)) >= 0;) pitch[n++] = p;
    while (*s == ' ') s++;
    if (*s) {
        fprintf(stderr, "This is no note such as Bb4 or F#5, or it is one too many: %s\n", s);
        return false;
    }
    if (n < mistakes + 3) {
        fprintf(stderr, "With %d mistake%s a melody needs %d notes at least.\n", mistakes, mistakes == 1 ? "" : "s", mistakes + 3);
        return false;
    }
    places = tunes_places(db, pitch, n, mistakes, found, 20);
    printf("\n%s, with %d mistake%s at most:\n", melody, mistakes, mistakes == 1 ? "" : "s");
    if (!places) printf("  It isn't there.\n");
    for (int i = 0; i < places; i++)
        printf("  %-24s   bar %3d, beat %-5g   %-16s   %d\n", found[i].tune, found[i].bar, found[i].beat, found[i].voice, found[i].mistakes);
    return true;
}

/* It is made anew each time. But only if what is there is one of these, and not a song, for one, that somebody has named first. */
static bool may_write(const char *path)
{
    FILE *f = fopen(path, "rb");
    sqlite3 *there = NULL;
    sqlite3_stmt *st = NULL;
    bool ours = false;
    if (!f) return true;
    fclose(f);
    if (sqlite3_open_v2(path, &there, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK
        && sqlite3_prepare_v2(there, "SELECT count(*) >= 4 AND (SELECT count(*) FROM sqlite_master WHERE type = 'table') < 20 "
                                     "FROM sqlite_master WHERE type = 'table' AND name IN ('tune', 'note', 'part', 'chord', 'melody')", -1, &st, NULL) == SQLITE_OK)
        ours = sqlite3_step(st) == SQLITE_ROW && sqlite3_column_int(st, 0);
    sqlite3_finalize(st);
    sqlite3_close(there);
    return ours;
}

int main(int argc, char **argv)
{
    static song songs[SONGS];
    const tune *list[SONGS + 1] = {NULL}, *const *all = list;
    sqlite3 *db = NULL;
    const char *melody = NULL;
    int n = 0, mistakes = 1, asked = 0;
    bool good;
    if (argc < 2) {
        fprintf(stderr, "ada-music FILE.sqlite [--melody \"Bb4 G5 F5 Gb5 F5 Eb5 Bb4 G5\"] [--mistakes N] [SONG.mid...]\n");
        return 2;
    }
    if (!may_write(argv[1])) {
        fprintf(stderr, "%s is something else, and stays as it is. The first name is that of the file which is made.\n", argv[1]);
        return 2;
    }
    for (int i = 2; i < argc && n < SONGS; i++) {
        song *it = &songs[n];
        if ((!strcmp(argv[i], "--melody") || !strcmp(argv[i], "--mistakes")) && i + 1 < argc) {
            if (argv[i][3] == 'e') melody = argv[i + 1];
            else mistakes = atoi(argv[i + 1]);
            asked += 2;
            i++;
            continue;
        }
        it->is.midi = it->bytes = load(argv[i], &it->is.size);
        if (!it->bytes || !find_voices(it)) {
            fprintf(stderr, "%s: there is no music in it that can be read\n", argv[i]);
            free(it->bytes);
            memset(it, 0, sizeof *it);
            continue;
        }
        name_it(songs, n, argv[i]);
        list[n] = &it->is;
        n++;
    }
    if (argc == 2 + asked) all = countee_cullen.teaches.tunes;
    else if (!n) return 1;
    remove(argv[1]);
    good = sqlite3_open(argv[1], &db) == SQLITE_OK && tunes_make(db, "main", all, false);
    if (good) {
        printf("%s\n", argv[1]);
        sqlite3_exec(db, "SELECT printf('%-24s', title), printf('%-14s', key), printf('%4d bars', bars), "
                         "(SELECT group_concat(voice || ' ' || n, ', ') FROM (SELECT voice, count(*) AS n FROM note WHERE tune = title GROUP BY voice)) FROM tune ORDER BY title", print_row, NULL, NULL);
        if (melody) good = places_of(db, melody, mistakes);
        else in_common(db);
    } else fprintf(stderr, "%s can't be written: %s\n", argv[1], db ? sqlite3_errmsg(db) : "");
    sqlite3_close(db);
    for (int i = 0; i < n; i++) free(songs[i].bytes);
    return !good;
}
