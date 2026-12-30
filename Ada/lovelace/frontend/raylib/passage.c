/*
 * A place in the music, beside the row of an answer that it is from: the bar, and the next one, as the holes of the card that the
 * piano plays from. What was looked for is in the colour, and whoever wants to hears it from there.
 */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

/* ---- which place it is ---- */

static const char *column(const table *t, int row, const char *name)
{
    for (int i = 0; i < t->columns; i++)
        if (!strcmp(t->names[i], name)) return table_at(t, row, i)->type == CELL_NULL ? NULL : table_at(t, row, i)->text;
    return NULL;
}

/* How many steps were looked for: they are the words after MATCH that are steps, and between so many names there is one less. */
static int steps_in(const char *sql)
{
    const char *s = strstr(sql, "MATCH"), *end;
    int steps = 0, names = 0;
    if (!s || !(s = strchr(s, '\''))) return 0;
    end = strchr(++s, '\'');
    for (end = end ? end : s + strlen(s); s < end;) {
        const char *word = s;
        while (s < end && (isalnum((unsigned char)*s) || *s == '#')) s++;
        if (s == word) {
            s++;
            continue;
        }
        if (s - word == 4 && !strncmp(word, "same", 4)) steps++;
        else if ((s - word >= 2 && !strncmp(word, "up", 2) && (s - word == 2 || isdigit((unsigned char)word[2]))) || (s - word >= 4 && !strncmp(word, "down", 4))) steps++;
        else if (strchr("ABCDEFG", toupper((unsigned char)*word)) && strncmp(word, "AND", 3)) names++;
    }
    return steps ? steps : names ? names - 1 : 0;
}

/* ?1 is the tune, ?2 the voice, ?3 the bar, ?4 the beat, and ?5 a number */
static double told(sqlite3 *db, const char *sql, const char *tune, const char *voice, int bar, double beat, int n, double otherwise)
{
    sqlite3_stmt *st = NULL;
    double found = otherwise;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, tune, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 2, voice, -1, SQLITE_STATIC);
        sqlite3_bind_int(st, 3, bar);
        sqlite3_bind_double(st, 4, beat);
        sqlite3_bind_int(st, 5, n);
        if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_type(st, 0) != SQLITE_NULL) found = sqlite3_column_double(st, 0);
    }
    sqlite3_finalize(st);
    return found;
}

#define FROM_THERE "tune = ?1 AND (bar > ?3 OR (bar = ?3 AND beat > ?4 - 0.001))"

void passage_free(passage *it)
{
    free(it->notes);
    memset(it, 0, sizeof *it);
}

/* A row is about a place if it says which bar of which tune. If there is only one tune, that need not be said, and a row about a tune
 * is about where it begins. */
static bool follow(passage *it, sqlite3 *db, const teacher *t, const char *sql, const table *rows, int row)
{
    const char *title = column(rows, row, "tune"), *bar = column(rows, row, "bar"), *beat = column(rows, row, "beat"), *voice = column(rows, row, "voice"), *until = column(rows, row, "until");
    const tune *of = NULL;
    const char *plays = voice;
    const int steps = steps_in(sql);
    bool chords;
    int cap = 0;
    double last;
    sqlite3_stmt *st = NULL;
    passage_free(it);
    if (!t->tunes) return false;
    if (!title && bar && !t->tunes[1]) title = t->tunes[0]->title;
    if (!title && !bar) title = column(rows, row, "title");
    for (int i = 0; title && t->tunes[i]; i++)
        if (!strcmp(t->tunes[i]->title, title)) of = t->tunes[i];
    if (!of || (!bar && !column(rows, row, "seconds"))) return false;
    chords = voice ? !strcmp(voice, "chords") : column(rows, row, "bass") || column(rows, row, "degree") || strstr(sql, "'chords'");
    for (int i = 0; chords && i < TUNE_VOICES && of->voices[i].name; i++)
        if (of->voices[i].chords) plays = of->voices[i].name;
    it->of = of;
    it->bar = bar ? atoi(bar) : 0;
    it->at = told(db, "SELECT min(at) FROM tunes.note WHERE " FROM_THERE " AND (?2 IS NULL OR voice = ?2)", of->title, plays, it->bar, beat ? atof(beat) : 0, 0, -1);
    if (it->at < 0) return false;
    if (!bar) it->bar = (int)told(db, "SELECT min(bar) FROM tunes.note WHERE tune = ?1", of->title, NULL, 0, 0, 0, 0);
    /* As far as it goes: to the last note of the phrase, or to the end of the last chord, which is where there is something else. A row can
     * say it itself, in seconds. */
    last = it->at;
    if (plays && beat && until) last = fmax(last, atof(until));
    else if (plays && beat && !chords) last = told(db, "SELECT max(at) FROM (SELECT DISTINCT at FROM tunes.note WHERE " FROM_THERE " AND voice = ?2 ORDER BY at LIMIT ?5)", of->title, plays, it->bar, atof(beat), steps + 1, it->at);
    if (plays && beat && chords) {
        last = told(db, "SELECT at FROM (SELECT at, root IS NOT lag(root) OVER (ORDER BY id) AS another FROM tunes.chord WHERE name IS NOT NULL AND " FROM_THERE ") "
                        "WHERE another ORDER BY at LIMIT 1 OFFSET ?5", of->title, NULL, it->bar, atof(beat), steps, it->at);
        last = told(db, "SELECT min(at) FROM tunes.chord WHERE tune = ?1 AND at > ?4 + 0.001", of->title, NULL, 0, last, 0, 1e9) - 0.002;
    }
    it->last = (int)told(db, "SELECT max(bar) FROM tunes.note WHERE tune = ?1 AND at <= ?4", of->title, NULL, 0, last, 0, it->bar);
    it->last = it->last > it->bar + PASSAGE_BARS - 1 ? it->bar + PASSAGE_BARS - 1 : it->last > it->bar ? it->last : it->bar + 1;
    it->last = (int)told(db, "SELECT min(max(bar), ?3) FROM tunes.note WHERE tune = ?1", of->title, NULL, it->last, 0, 0, it->bar);
    for (int i = it->bar; i <= it->last; i++) it->bars[i - it->bar] = told(db, "SELECT min(at) FROM tunes.note WHERE tune = ?1 AND bar >= ?3", of->title, NULL, i, 0, 0, 0);
    it->from = it->bars[0];
    it->to = told(db, "SELECT min(at) FROM tunes.note WHERE tune = ?1 AND bar > ?3", of->title, NULL, it->last, 0, 0, -1);
    if (it->to < 0) it->to = told(db, "SELECT max(at + lasts) FROM tunes.note WHERE tune = ?1", of->title, NULL, 0, 0, 0, it->from + 1);
    if (sqlite3_prepare_v2(db, "SELECT at, at + lasts, pitch, voice = ?2 AND at BETWEEN ?5 AND ?6 FROM tunes.note WHERE tune = ?1 AND at < ?4 AND at + lasts > ?3 ORDER BY at", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, of->title, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 2, beat ? plays : NULL, -1, SQLITE_STATIC);
        sqlite3_bind_double(st, 3, it->from + 0.001);
        sqlite3_bind_double(st, 4, it->to - 0.001);
        sqlite3_bind_double(st, 5, it->at - 0.001);
        sqlite3_bind_double(st, 6, last + 0.001);
        it->low = 127;
        while (sqlite3_step(st) == SQLITE_ROW) {
            const int pitch = sqlite3_column_int(st, 2);
            if (it->n == cap) {
                void *more = realloc(it->notes, (size_t)(cap = cap ? cap * 2 : 64) * sizeof *it->notes);
                if (!more) abort();
                it->notes = more;
            }
            it->notes[it->n].at = sqlite3_column_double(st, 0);
            it->notes[it->n].until = sqlite3_column_double(st, 1);
            it->notes[it->n].pitch = pitch;
            it->notes[it->n++].found = sqlite3_column_int(st, 3) != 0;
            it->low = pitch < it->low ? pitch : it->low;
            it->high = pitch > it->high ? pitch : it->high;
        }
    }
    sqlite3_finalize(st);
    return it->n > 0;
}

bool passage_beside(play *p, const asking_card *c)
{
    const table *t = &c->answer.rows;
    const int pointed = p->widths_of == c && p->widths_serial == c->serial && p->row_shown >= 0 ? p->row_shown : 0;
    if (!p->now.windows || !c->asked || !c->answer.good || !t->rows || !p->a.teacher->tunes) return false;
    if (p->heard_of != c || p->heard_serial != c->serial || p->heard_row != pointed) {
        p->heard_of = c;
        p->heard_serial = c->serial;
        p->heard_row = pointed;
        p->hears = follow(&p->passage, p->a.db, p->a.teacher, c->ran, t, pointed);
    }
    return p->hears;
}

/* ---- on the desk ---- */

float passage_height(const play *p) { return window_head(p) + 1.5f + 34 + fmaxf(110, fminf(190, (float)(p->passage.high - p->passage.low + 5) * 3.6f)); }

void draw_passage(play *p, Rectangle r)
{
    const passage *it = &p->passage;
    const dress *d = &p->now;
    window w = window_open(p, WINDOW_PASSAGE, r);
    const int piano = piano_with(p, it->of);
    const bool hear = piano >= 0 && (window_command(p, &w, THING(ON_BUTTON, 60), LOCAL(COMMAND_PLAY), "F9") || (!p->under && key(p, KEY_F9)));
    const bool opens = window_command(p, &w, THING(ON_BUTTON, 61), LOCAL(COMMAND_OPEN), "F8") || (!p->under && key(p, KEY_F8));
    const Rectangle in = {w.in.x + 10, w.in.y + 26, w.in.width - 20, w.in.height - 34};
    const float second = in.width / (float)(it->to - it->from), high = in.height / (float)(it->high - it->low + 1);
    float written = 0;
    window_title(p, &w, it->of->title);
    clip(w.in);
    for (int i = 0; i <= it->last - it->bar; i++) {
        const float x = in.x + (float)(it->bars[i] - it->from) * second;
        char n[20];
        snprintf(n, sizeof n, i ? "%lld" : LOCAL(MUSIC_BAR), (long long)it->bar + i);
        box(roundf(x) - 1, w.in.y + 6, 1, w.in.height - 10, d->faint);
        /* An upbeat can be too short for the number of the next bar. */
        if (x + 4 >= written) written = type_draw(FACE_TEXT, 13, n, -1, x + 4, w.in.y + 17, d->soft) + 6;
    }
    for (int i = 0; i < it->n; i++) {
        const float x = in.x + (float)(fmax(it->notes[i].at, it->from) - it->from) * second, until = in.x + (float)(fmin(it->notes[i].until, it->to) - it->from) * second;
        const float thick = fmaxf(2, fminf(5, roundf(high))), y = in.y + ((float)(it->high - it->notes[i].pitch) + 0.5f) * high;
        box(x, y - thick / 2, fmaxf(2, until - x - 1.5f), thick, it->notes[i].found ? d->accent : mixed(d->ink, d->paper, 0.5f));
    }
    if (piano >= 0 && play_piano(p) == piano && p->a.music) {
        const double now = music_at(piano ? p->of_his : p->hers) - 0.07;
        if (now >= it->from && now < it->to) box(in.x + (float)(now - it->from) * second, w.in.y + 4, 1.5f, w.in.height - 8, d->ink);
    }
    clip_end();
    if (opens) show_music(p, it->of, it->at);
    else if (hear) {
        ada_play_music(&p->a, true);
        p->piano = piano + 1;
        p->needle = it->at;
        p->seeks = true;
    }
}
