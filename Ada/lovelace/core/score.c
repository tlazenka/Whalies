/*
 * A piece of music note by note (see score.h).
 */
#include "score.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "local.h"

#define SOON 0.001                                 /* seconds: the times in the tables are rounded to that */

static void *grown(void *list, int n, size_t each)
{
    if (n & (n - 1)) return list;                  /* there is room until the next power of two */
    list = realloc(list, (size_t)(n ? n * 2 : 1) * each);
    if (!list) abort();
    return list;
}

static const char *text(sqlite3_stmt *st, int i)
{
    const char *s = (const char *)sqlite3_column_text(st, i);
    return s ? s : "";
}

static sqlite3_stmt *asked(sqlite3 *db, const char *sql, const char *title)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        fprintf(stderr, "The music: %s\n", sqlite3_errmsg(db));
        return NULL;
    }
    sqlite3_bind_text(st, 1, title, -1, SQLITE_STATIC);
    return st;
}

static bool more(sqlite3_stmt *st) { return st && sqlite3_step(st) == SQLITE_ROW; }

void score_close(score *s)
{
    free(s->notes);
    free(s->list);
    free(s->chords);
    free(s->bar_at);
    memset(s, 0, sizeof *s);
}

static int half_of(const char *name)
{
    static const int halves[7] = {9, 11, 0, 2, 4, 5, 7};
    if (*name < 'A' || *name > 'G') return -1;
    return (halves[*name - 'A'] + (name[1] == '#') - (name[1] == 'b') + 12) % 12;
}

bool score_open(score *s, sqlite3 *db, const tune *of)
{
    sqlite3_stmt *st;
    bool named = false;
    score_close(s);
    st = asked(db, "SELECT key, seconds, bars FROM tunes.tune WHERE title = ?1", of->title);
    if (more(st)) {
        s->of = of;
        snprintf(s->key, sizeof s->key, "%s", text(st, 0));
        s->seconds = sqlite3_column_double(st, 1);
        s->bars = sqlite3_column_int(st, 2);
    }
    sqlite3_finalize(st);
    if (!s->of) return false;
    st = asked(db, "SELECT at, name, degree, root FROM tunes.chord WHERE tune = ?1 ORDER BY id", of->title);
    while (more(st)) {
        score_chord *it;
        s->chords = grown(s->chords, s->chord_n, sizeof *s->chords);
        it = &s->chords[s->chord_n++];
        it->at = sqlite3_column_double(st, 0);
        snprintf(it->name, sizeof it->name, "%s", text(st, 1));
        snprintf(it->degree, sizeof it->degree, "%s", text(st, 2));
        it->root = half_of(text(st, 3));
    }
    sqlite3_finalize(st);
    st = asked(db, "SELECT note.id, note.at, lasts, note.beat, note.bar, note.pitch, loud, note.name, note.voice, one.step, before.name, one.id IS NOT NULL "
                   "FROM tunes.note LEFT JOIN tunes.part AS one ON one.note = note.id LEFT JOIN tunes.part AS before ON before.id = one.id - 1 AND one.step IS NOT NULL "
                   "WHERE note.tune = ?1 ORDER BY note.id", of->title);
    s->low = 127;
    for (int chord = -1; more(st);) {
        score_note *it;
        const char *voice = text(st, 8);
        s->notes = grown(s->notes, s->all, sizeof *s->notes);
        it = &s->notes[s->all++];
        memset(it, 0, sizeof *it);
        it->id = sqlite3_column_int64(st, 0);
        it->at = sqlite3_column_double(st, 1);
        it->lasts = sqlite3_column_double(st, 2);
        it->beat = sqlite3_column_double(st, 3);
        it->bar = sqlite3_column_int(st, 4);
        it->pitch = sqlite3_column_int(st, 5);
        it->loud = sqlite3_column_int(st, 6);
        snprintf(it->name, sizeof it->name, "%s", text(st, 7));
        if (!named && (it->name[1] == 'b' || it->name[1] == '#')) {
            s->flats = it->name[1] == 'b';         /* as the first black key is called */
            named = true;
        }
        for (int v = 0; v < TUNE_VOICES && of->voices[v].name; v++)
            if (!strcmp(of->voices[v].name, voice)) it->voice = of->voices[v].name;
        if (!it->voice) it->voice = "";
        it->step = sqlite3_column_int(st, 9);
        snprintf(it->before, sizeof it->before, "%s", text(st, 10));
        it->on_line = sqlite3_column_int(st, 11) != 0;
        while (chord + 1 < s->chord_n && s->chords[chord + 1].at <= it->at + SOON) chord++;
        it->chord = chord;
        s->low = it->pitch < s->low ? it->pitch : s->low;
        s->high = it->pitch > s->high ? it->pitch : s->high;
    }
    sqlite3_finalize(st);
    s->bar_at = calloc((size_t)s->bars + 2, sizeof *s->bar_at);
    if (!s->bar_at) abort();
    for (int bar = 0, i = 0; bar <= s->bars; bar++) {
        while (i < s->all && s->notes[i].bar < bar) i++;
        s->bar_at[bar] = i < s->all ? s->notes[i].at : s->seconds;
    }
    s->bar_at[s->bars + 1] = s->seconds;
    score_clear(s);
    if (s->all) return true;
    score_close(s);
    return false;
}

int score_at(const score *s, double seconds)
{
    int from = 0, to = s->n;                       /* the first that is struck later is among these */
    while (from < to) {
        const int half = (from + to) / 2;
        if (s->notes[s->list[half]].at <= seconds + SOON) from = half + 1;
        else to = half;
    }
    return from ? from - 1 : 0;
}

int score_place(const score *s, int64_t id)
{
    for (int i = 0; i < s->n; i++)
        if (s->notes[s->list[i]].id >= id) return i;
    return s->n ? s->n - 1 : 0;
}

/* ---- what there is to say ---- */

void score_name(const score *s, int pitch, char to[8])
{
    static const char *const names[2][12] = {{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"}};
    snprintf(to, 8, "%s%d", names[s->flats][(pitch & 127) % 12], (pitch & 127) / 12 - 1);
}

/* An interval, and one that is an octave more as well */
static void name_interval(int step, char *to, size_t size)
{
    static const local_phrase names[13] = {
        {TEXT_INTERVAL_SAME}, {TEXT_INTERVAL_MINOR_SECOND}, {TEXT_INTERVAL_MAJOR_SECOND}, {TEXT_INTERVAL_MINOR_THIRD}, {TEXT_INTERVAL_MAJOR_THIRD},
        {TEXT_INTERVAL_FOURTH}, {TEXT_INTERVAL_TRITONE}, {TEXT_INTERVAL_FIFTH}, {TEXT_INTERVAL_MINOR_SIXTH}, {TEXT_INTERVAL_MAJOR_SIXTH},
        {TEXT_INTERVAL_MINOR_SEVENTH}, {TEXT_INTERVAL_MAJOR_SEVENTH}, {TEXT_INTERVAL_OCTAVE}};
    const int far = abs(step), octaves = far / 12;
    char name[60];
    if (far <= 12) snprintf(name, sizeof name, "%s", local_of(names[far]));
    else if (far % 12 == 0) snprintf(name, sizeof name, LOCAL_FOR(octaves, INTERVAL_OCTAVES), (long long)octaves);
    else if (octaves == 1) snprintf(name, sizeof name, LOCAL(INTERVAL_OCTAVE_AND), local_of(names[far % 12]));
    else snprintf(name, sizeof name, LOCAL_FOR(octaves, INTERVAL_OCTAVES_AND), (long long)octaves, local_of(names[far % 12]));
    if (!far) snprintf(to, size, "%s", name);
    else snprintf(to, size, step > 0 ? LOCAL(INTERVAL_UP) : LOCAL(INTERVAL_DOWN), (long long)far, name);
}

/* What a note is in a chord, by how far it is above the root */
static const local_phrase in_chord[12] = {
    {TEXT_IN_CHORD_ROOT}, {TEXT_IN_CHORD_FLAT_NINTH}, {TEXT_IN_CHORD_NINTH}, {TEXT_IN_CHORD_MINOR_THIRD}, {TEXT_IN_CHORD_MAJOR_THIRD},
    {TEXT_IN_CHORD_FOURTH}, {TEXT_IN_CHORD_FLAT_FIFTH}, {TEXT_IN_CHORD_FIFTH}, {TEXT_IN_CHORD_SHARP_FIFTH}, {TEXT_IN_CHORD_SIXTH},
    {TEXT_IN_CHORD_SEVENTH}, {TEXT_IN_CHORD_MAJOR_SEVENTH}};

static score_field *field(score_field *out, int *n, const char *label)
{
    score_field *f = &out[(*n)++];
    memset(f, 0, sizeof *f);
    f->label = label;
    return f;
}

int score_fields(const score *s, const score_note *it, score_field out[SCORE_FIELDS])
{
    const int index = (int)(it - s->notes);
    const char *with[128] = {NULL};
    score_field *f;
    int n = 0;
    f = field(out, &n, LOCAL(NOTE_NOTE));
    snprintf(f->shown, sizeof f->shown, LOCAL(NOTE_PITCH), it->name, 440 * pow(2, (it->pitch - 69) / 12.0));
    snprintf(f->where, sizeof f->where, "name = '%s'", it->name);
    snprintf(f->description, sizeof f->description, LOCAL(FILTER_NOTE), it->name);
    f = field(out, &n, LOCAL(NOTE_VOICE));
    snprintf(f->shown, sizeof f->shown, "%s", it->voice);
    if (!strchr(it->voice, '\'')) snprintf(f->where, sizeof f->where, "voice = '%s'", it->voice);
    snprintf(f->description, sizeof f->description, LOCAL(FILTER_VOICE), it->voice);
    f = field(out, &n, LOCAL(NOTE_BAR));
    snprintf(f->shown, sizeof f->shown, LOCAL(NOTE_PLACE), (long long)it->bar, floor(it->beat * 100 + 0.5) / 100);
    snprintf(f->where, sizeof f->where, "bar = %d", it->bar);
    snprintf(f->description, sizeof f->description, LOCAL(FILTER_BAR), (long long)it->bar);
    f = field(out, &n, LOCAL(NOTE_LASTS));
    snprintf(f->shown, sizeof f->shown, LOCAL(NOTE_SECONDS), it->lasts);
    f = field(out, &n, LOCAL(NOTE_LOUDNESS));
    snprintf(f->shown, sizeof f->shown, LOCAL(NOTE_OF_127), (long long)it->loud);
    snprintf(f->where, sizeof f->where, "loud = %d", it->loud);
    snprintf(f->description, sizeof f->description, LOCAL(FILTER_LOUDNESS), (long long)it->loud);
    if (it->on_line) f = field(out, &n, LOCAL(NOTE_STEP));
    if (it->on_line && !it->before[0]) snprintf(f->shown, sizeof f->shown, "%s", LOCAL(NOTE_FIRST));
    else if (it->on_line) {
        char interval[90];
        name_interval(it->step, interval, sizeof interval);
        snprintf(f->shown, sizeof f->shown, "%s", interval);
        snprintf(f->where, sizeof f->where, "id IN (SELECT note FROM part WHERE step = %d)", it->step);
        snprintf(f->description, sizeof f->description, LOCAL(FILTER_STEP), interval);
    }
    /* What is struck with it, from the lowest key to the highest */
    f = field(out, &n, LOCAL(NOTE_WITH_IT));
    for (int way = -1; way <= 1; way += 2)
        for (int i = index + way; i >= 0 && i < s->all && fabs(s->notes[i].at - it->at) < SOON; i += way) with[s->notes[i].pitch & 127] = s->notes[i].name;
    for (int key = 0; key < 128; key++) {
        const size_t have = strlen(f->shown);
        if (with[key] && key != it->pitch) snprintf(f->shown + have, sizeof f->shown - have, "%s%s", have ? " " : "", with[key]);
    }
    if (!f->shown[0]) snprintf(f->shown, sizeof f->shown, "%s", LOCAL(NOTE_NO_OTHER));
    f = field(out, &n, LOCAL(NOTE_CHORD));
    if (it->chord >= 0 && s->chords[it->chord].name[0]) {
        const score_chord *c = &s->chords[it->chord];
        snprintf(f->shown, sizeof f->shown, "%s, %s", c->name, c->degree);
        snprintf(f->where, sizeof f->where, "(SELECT name FROM chord WHERE chord.tune = note.tune AND chord.at <= note.at ORDER BY chord.id DESC LIMIT 1) = '%s'", c->name);
        snprintf(f->description, sizeof f->description, LOCAL(FILTER_CHORD), c->name);
        f = field(out, &n, LOCAL(NOTE_IN_THE_CHORD));
        snprintf(f->shown, sizeof f->shown, "%s", c->root >= 0 ? local_of(in_chord[((it->pitch - c->root) % 12 + 12) % 12]) : "");
    } else snprintf(f->shown, sizeof f->shown, "%s", LOCAL(NOTE_NO_NAME));
    return n;
}

/* ---- some of them ---- */

void score_clear(score *s)
{
    free(s->list);
    s->list = calloc((size_t)s->all + 1, sizeof *s->list);
    if (!s->list) abort();
    for (int i = 0; i < s->all; i++) s->list[i] = i;
    s->n = s->all;
    s->filtered = false;
    s->where[0] = s->description[0] = 0;
}

char *score_sql(const score *s)
{
    char *sql = s->filtered ? sqlite3_mprintf("SELECT * FROM note WHERE tune = %Q AND %s ORDER BY id", s->of->title, s->where)
                            : sqlite3_mprintf("SELECT * FROM note WHERE tune = %Q ORDER BY id", s->of->title), *mine = NULL;
    if (sql && (mine = malloc(strlen(sql) + 1))) strcpy(mine, sql);
    sqlite3_free(sql);
    return mine;
}

bool score_filter(score *s, sqlite3 *db, const char *where, const char *description)
{
    char *sql = sqlite3_mprintf("SELECT id FROM tunes.note WHERE tune = ?1 AND (%s) ORDER BY id", where);
    sqlite3_stmt *st = sql ? asked(db, sql, s->of->title) : NULL;
    int *list = NULL, n = 0, i = 0;
    sqlite3_free(sql);
    while (more(st)) {
        const int64_t id = sqlite3_column_int64(st, 0);
        while (i < s->all && s->notes[i].id < id) i++;
        if (i == s->all || s->notes[i].id != id) continue;
        list = grown(list, n, sizeof *list);
        list[n++] = i;
    }
    sqlite3_finalize(st);
    if (!n) {
        free(list);
        return false;
    }
    free(s->list);
    s->list = list;
    s->n = n;
    s->filtered = true;
    snprintf(s->where, sizeof s->where, "%s", where);
    snprintf(s->description, sizeof s->description, "%s", description);
    return true;
}

int score_find(score *s, sqlite3 *db, const int *pitch, int n)
{
    tune_place found[60];
    char where[900] = "id IN (", melody[200] = "", description[240];
    const int places = tunes_places(db, pitch, n, 1, found, 60);
    int here = 0;
    for (int i = 0; i < places && strlen(where) < sizeof where - 30; i++) {
        const size_t have = strlen(where);
        if (strcmp(found[i].tune, s->of->title)) continue;
        snprintf(where + have, sizeof where - have, "%s%lld", here++ ? ", " : "", (long long)found[i].note);
    }
    strcat(where, ")");
    for (int i = 0; i < n && strlen(melody) < sizeof melody - 12; i++) {
        const size_t have = strlen(melody);
        char name[8];
        score_name(s, pitch[i], name);
        snprintf(melody + have, sizeof melody - have, "%s%s", have ? " " : "", name);
    }
    snprintf(description, sizeof description, LOCAL(FILTER_MELODY), melody);
    return here && score_filter(s, db, where, description) ? here : 0;
}
