/*
 * The music, note by note: every note is a document, with what there is to say about it, on the staff and on the keys. It is the same kind of
 * stream as that of the events. While the piano plays, the note that it has just struck comes in front, and beside the documents is the roll
 * that it plays from. Whoever scrolls puts the needle somewhere else.
 *
 * The keys can be struck as well. From five notes on, a melody is looked for in the piece, in whatever key, and one of them may be wrong.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define GAP 12.0f
#define SIDE 14.0f
#define FIELD 17.0f
#define A_SECOND 62.0f                             /* so high is that on the roll */
#define LATE 0.07                                  /* seconds: so much earlier is the piano asked for a note than it is heard */
#define ENOUGH 5                                   /* notes that a melody has at least which is looked for */

enum { LOWEST = 21, HIGHEST = 108 };               /* the keys of a piano, from A0 to C8 */

/* ---- the piano that plays it ---- */

int piano_with(const play *p, const tune *t)
{
    if (p->hers && t == &ada_nocturne) return 0;
    return p->of_his && p->other && p->other->teaches.tunes && t == p->other->teaches.tunes[0] ? 1 : -1;
}

static bool plays_it(const play *p)
{
    const int piano = p->score.of ? piano_with(p, p->score.of) : -1;
    return piano >= 0 && p->a.music && play_piano(p) == piano;
}

static void put_needle(play *p, double at)
{
    p->piano = piano_with(p, p->score.of) + 1;
    p->needle = at;
    p->seeks = true;
}

static void strike(play *p, int pitch, int loud, double seconds)
{
    if (p->strike_n == STRIKES) return;
    p->strikes[p->strike_n].pitch = pitch;
    p->strikes[p->strike_n].loud = loud;
    p->strikes[p->strike_n++].seconds = seconds < 0.3 ? 0.3 : seconds > 6 ? 6 : seconds;
}

static const score_note *note_at(const score *s, int i) { return &s->notes[s->list[i < 0 ? 0 : i >= s->n ? s->n - 1 : i]]; }

/* It comes in front by somebody's doing: a piano that plays goes on from there, and otherwise this one note is heard. */
static void go_to_note(play *p, int i, bool heard)
{
    const score *s = &p->score;
    const score_note *it = note_at(s, i);
    pile_go(p, SCROLL_SCORE, i, s->n);
    p->roll.leads = false;
    if (plays_it(p)) put_needle(p, it->at);
    else if (heard) strike(p, it->pitch, it->loud, it->lasts);
}

static void play_or_stop(play *p)
{
    const score *s = &p->score;
    if (plays_it(p)) {
        ada_play_music(&p->a, false);
        return;
    }
    if (piano_with(p, s->of) < 0) return;
    put_needle(p, note_at(s, (int)lroundf(pile_place(p, SCROLL_SCORE)))->at);
    ada_play_music(&p->a, true);
}

/* ---- opening it ---- */

static void put_in_front(play *p, int i)
{
    scroll *s = &p->scrolls[SCROLL_SCORE];
    s->at = PILE_EACH * (float)i;
    s->goes = false;
    s->speed = 0;
    pile_left(p, SCROLL_SCORE);
    p->roll.known = true;
    p->roll.leads = false;
}

static bool is_of(const teacher *t, const tune *of)
{
    for (int i = 0; t->tunes && t->tunes[i]; i++)
        if (t->tunes[i] == of) return true;
    return false;
}

/* The piece that is there stays, if it is one of this desk. Otherwise it is the first. */
static bool have_piece(play *p)
{
    const teacher *t = p->a.teacher;
    if (p->score.of && is_of(t, p->score.of)) return true;
    p->roll.known = false;
    p->roll.asked_n = 0;
    p->roll.time = 0;
    return t->tunes && t->tunes[0] && score_open(&p->score, p->a.db, t->tunes[0]);
}

void show_music(play *p, const tune *of, double at)
{
    if (of && p->score.of != of && !score_open(&p->score, p->a.db, of)) return;
    if (of && p->score.filtered) score_clear(&p->score);
    p->roll.asked_n = 0;
    p->roll.from = p->a.screen;
    p->roll.opens = of != NULL;
    p->roll.opens_at = at;
    ada_show(&p->a, SCREEN_MUSIC);
}

static void next_piece(play *p)
{
    const teacher *t = p->a.teacher;
    int i = 0;
    while (t->tunes[i] && t->tunes[i] != p->score.of) i++;
    score_open(&p->score, p->a.db, t->tunes[i] && t->tunes[i + 1] ? t->tunes[i + 1] : t->tunes[0]);
    p->roll.known = false;
    p->roll.asked_n = 0;
    p->roll.time = 0;
}

/* ---- some of the notes ---- */

/* The note that was in front stays there, or the one after it. */
static void stay_with(play *p, int64_t id)
{
    put_in_front(p, score_place(&p->score, id));
    if (plays_it(p)) put_needle(p, note_at(&p->score, score_place(&p->score, id))->at);
}

static void filter_by(play *p, const score_field *f)
{
    const int64_t id = note_at(&p->score, (int)lroundf(pile_place(p, SCROLL_SCORE)))->id;
    char where[1200], description[240];
    /* A second value narrows it down. */
    if (p->score.filtered && !p->roll.asked_n && !strstr(p->score.where, f->where) && strlen(p->score.where) + strlen(f->where) + 6 < sizeof p->score.where) {
        snprintf(where, sizeof where, "%s AND %.239s", p->score.where, f->where);
        snprintf(description, sizeof description, "%.110s, %.110s", p->score.description, f->description);
    } else {
        snprintf(where, sizeof where, "%s", f->where);
        snprintf(description, sizeof description, "%s", f->description);
    }
    p->roll.asked_n = 0;
    if (score_filter(&p->score, p->a.db, where, description)) stay_with(p, id);
}

static void clear_filter(play *p)
{
    const int64_t id = note_at(&p->score, (int)lroundf(pile_place(p, SCROLL_SCORE)))->id;
    p->roll.asked_n = 0;
    score_clear(&p->score);
    stay_with(p, id);
}

/* Somebody has struck a key. */
static void add_key(play *p, int pitch)
{
    if (plays_it(p)) ada_play_music(&p->a, false);
    strike(p, pitch, 80, 1.2);
    if (p->roll.asked_n == TUNE_MELODY) p->roll.asked_n = 0;
    p->roll.asked[p->roll.asked_n++] = pitch;
}

static void look_for_melody(play *p)
{
    const int64_t id = note_at(&p->score, (int)lroundf(pile_place(p, SCROLL_SCORE)))->id;
    p->roll.found = p->roll.asked_n >= ENOUGH ? score_find(&p->score, p->a.db, p->roll.asked, p->roll.asked_n) : 0;
    if (p->roll.found) put_in_front(p, 0);
    else if (p->score.filtered) {
        score_clear(&p->score);
        stay_with(p, id);
    }
}

/* ---- the keys ---- */

static bool is_black(int pitch) { return 0x54a >> (pitch % 12) & 1; }

/* How many white keys are below it, of all that there could be */
static int whites_below(int pitch)
{
    static const int in_octave[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    return pitch / 12 * 7 + in_octave[pitch % 12];
}

static bool sounds_at(const score_note *it, double time) { return it->at <= time + 0.01 && it->at + it->lasts > time + 0.01; }

/* From one white key to another, and what sounds at that time is down. With `live` they can be struck: returns the one that was, or -1. */
static int draw_keys_of(play *p, Rectangle r, int lowest, int highest, double time, bool live)
{
    const score *s = &p->score;
    const dress *d = &p->now;
    const float w = r.width / (float)(whites_below(highest) - whites_below(lowest) + 1), high = roundf(r.height * 0.62f);
    bool down[128] = {false};
    int struck = -1;
    for (int i = 0; i < s->all && s->notes[i].at <= time + 0.01; i++)
        if (sounds_at(&s->notes[i], time)) down[s->notes[i].pitch] = true;
    box(r.x, r.y, r.width, r.height, d->ink);
    for (int black = 0; black < 2; black++)
        for (int pitch = lowest; pitch <= highest; pitch++) {
            const float x = r.x + w * (float)(whites_below(pitch) - whites_below(lowest));
            const Rectangle key = black ? (Rectangle){x - w * 0.3f, r.y, w * 0.6f, high} : (Rectangle){x + 0.5f, r.y + 1, w - 1, r.height - 2};
            const Rectangle hit = black ? key : (Rectangle){x, r.y + high, w, r.height - high};
            const uint32_t thing = THING(ON_PIANO, pitch);
            const bool is_down = down[pitch] || (live && held(p, thing));
            if (is_black(pitch) != (black == 1)) continue;
            if (live && hover(p, black ? hit : (Rectangle){x, r.y, w, r.height})) p->roll.over = pitch;        /* and a black one has the last word */
            box(key.x, key.y, key.width, key.height, black ? d->ink : live && hover(p, hit) ? mixed(d->paper, d->ink, 0.2f) : d->paper);
            if (is_down && black) box(key.x + 1.2f, key.y + high - 7, key.width - 2.4f, 5, d->paper);
            else if (is_down) box(key.x + 0.8f, hit.y + 1, key.width - 1.6f, hit.height - 3.5f, d->accent);
            if (live && tap(p, thing, hit)) struck = pitch;
        }
    return struck;
}

/* ---- the staff ---- */

/* Where a note is written, in steps of the scale from C0 on. Its name says that: Gb5 is a G. */
static int written_at(const char *name)
{
    static const int steps[7] = {5, 6, 0, 1, 2, 3, 4};
    const char *octave = name + 1;
    while (*octave && (*octave < '0' || *octave > '9')) octave++;
    return steps[(name[0] - 'A') % 7] + 7 * atoi(octave);
}

/* Two staves with five lines each. The signs at their left were letters once, and are here: G and F, each on its own line. The note is black,
 * and those that are struck with it are grey. */
static void draw_staff(play *p, Rectangle r, const score_note *it)
{
    enum { TOP = 38, G_LINE = 32, F_LINE = 24, BOTTOM = 18 };          /* F5, G4, F3 and G2 */
    const score *s = &p->score;
    const dress *d = &p->now;
    const int first = (int)(it - s->notes);
    const float step = fminf(3.2f, r.height / 45), top = r.y + (r.height - 43 * step) / 2 + 14 * step, x = r.x + r.width * 0.62f;
    int from = first, to = first, signs = 0, last = -9;
#define Y(place) (top + (float)(TOP - (place)) * step)
    for (int line = BOTTOM; line <= TOP; line += 2)
        if (line != 28) box(r.x, roundf(Y(line)), r.width, 1, d->ink);
    type_draw(FACE_BOLD, 13.5f, "G", -1, r.x + 3, Y(G_LINE) + type_cap(FACE_BOLD, 13.5f) / 2, d->ink);
    type_draw(FACE_BOLD, 13.5f, "F", -1, r.x + 3, Y(F_LINE) + type_cap(FACE_BOLD, 13.5f) / 2, d->ink);
    while (from > 0 && fabs(s->notes[from - 1].at - it->at) < 0.001) from--;
    while (to + 1 < s->all && fabs(s->notes[to + 1].at - it->at) < 0.001) to++;
    for (int i = from; i <= to + 1; i++) {
        const score_note *n = i > to ? it : &s->notes[i];
        const int place = written_at(n->name);
        const float y = Y(place);
        const Color c = n == it ? d->ink : mixed(d->ink, d->paper, 0.5f);
        const char *sign = n->name[1] == 'b' ? "b" : n->name[1] == '#' ? "#" : NULL;
        if (i <= to && n == it) continue;          /* It comes last, so that nothing lies on it. */
        for (int line = TOP + 2; line <= place; line += 2) box(x - 7, roundf(Y(line)), 14, 1, d->ink);
        for (int line = BOTTOM - 2; line >= place; line -= 2) box(x - 7, roundf(Y(line)), 14, 1, d->ink);
        if (place == 28) box(x - 7, roundf(y), 14, 1, d->ink);
        box(x - 4.5f, y - 2, 9, 4, c);
        box(x - 3.5f, y - 3, 7, 6, c);
        if (!sign) continue;
        /* Two of them that are close to each other are side by side. */
        signs = abs(place - last) < 4 ? signs + 1 : 0;
        last = place;
        type_draw(FACE_TEXT, 13.5f, sign, -1, x - 14 - (float)(signs % 3) * 7, y + 4, c);
    }
#undef Y
}

/* ---- a note ---- */

static void name_note(play *p, int i, char *to, size_t size)
{
    const score_note *it = note_at(&p->score, i);
    snprintf(to, size, "%d:%04.1f  %s, %s", (int)(it->at / 60), fmod(floor(it->at * 10 + 0.5) / 10, 60), it->name, it->voice);
}

static bool fill_note(play *p, Rectangle r, int i, bool front)
{
    const score *s = &p->score;
    const dress *d = &p->now;
    const score_note *it = note_at(s, i);
    const float each = p->upright ? 22 : FIELD, middle = p->upright ? 96 : 112, keys = p->upright ? 44 : 40, staff = p->upright ? 60 : 82, bottom = r.y + r.height - keys - 12;
    const float right = r.x + r.width - SIDE - staff - 10;
    /* A finger can't strike one of 88 keys on a phone, so there are three octaves, with the note in the second. */
    const int from = p->upright ? (it->pitch / 12 < 3 ? 24 : it->pitch / 12 > 7 ? 72 : it->pitch / 12 * 12 - 12) : LOWEST;
    score_field fields[SCORE_FIELDS];
    const int n = score_fields(s, it, fields);
    float y = r.y + 8;
    int struck;
    for (int k = 0; k < n && y + each <= bottom; k++, y += each) {
        const Rectangle at = {r.x + 6, y, right - r.x - 6, each};
        const uint32_t thing = THING(ON_LEAF, k);
        const float base = y + (each + type_cap(FACE_TEXT, 14)) / 2;
        const bool can = front && fields[k].where[0];
        if (can && (held(p, thing) || hover(p, at))) box(at.x, at.y, at.width, at.height, mixed(d->paper, d->ink, 0.14f));
        draw_name(FACE_TEXT, 14, fields[k].label, r.x + SIDE, base, middle - SIDE - 6, d->soft, d->soft);
        draw_name(FACE_TEXT, 14, fields[k].shown, r.x + middle, base, right - r.x - middle, d->ink, d->ink);
        if (can && tap(p, thing, at)) {
            filter_by(p, &fields[k]);
            return false;
        }
    }
    draw_staff(p, (Rectangle){r.x + r.width - SIDE - staff, r.y + 8, staff, bottom - r.y - 12}, it);
    struck = draw_keys_of(p, (Rectangle){r.x + SIDE, bottom, r.width - SIDE * 2, keys}, from, p->upright ? from + 35 : HIGHEST, front ? fmax(it->at, p->roll.time) : it->at, front);
    if (struck < 0) return true;
    add_key(p, struck);
    look_for_melody(p);
    return false;
}

/* ---- the roll ---- */

/* Pitch goes to the right, and time upwards: what is still to come is above the line, and what sounds now is on it. */
static void draw_roll(play *p, Rectangle r, double time, const char *title)
{
    const score *s = &p->score;
    const dress *d = &p->now;
    window w = window_open(p, WINDOW_ROLL, r);
    const Rectangle in = w.in;
    const float left = in.x + 26, wide = in.width - 26 - 40, each = wide / (float)(s->high - s->low + 1), line = in.y + roundf(in.height * 0.72f);
#define Y(t) (line - (float)((t) - time) * A_SECOND)
    window_title(p, &w, title);
    clip(in);
    for (int bar = 0; bar <= s->bars; bar++) {
        const float y = roundf(Y(s->bar_at[bar]));
        char number[12];
        if (y < in.y - 20 || y > in.y + in.height + 20) continue;
        box(in.x, y, in.width, 1, d->faint);
        snprintf(number, sizeof number, "%d", bar);
        type_draw(FACE_TEXT, 13, number, -1, in.x + 5, y - 4, d->soft);
    }
    for (int i = 0; i < s->all; i++) {
        const score_note *it = &s->notes[i];
        const float bottom = Y(it->at), top = Y(it->at + it->lasts), x = left + each * (float)(it->pitch - s->low);
        const bool now = sounds_at(it, time);
        bool chords = false;
        for (int v = 0; v < TUNE_VOICES && s->of->voices[v].name; v++) chords = chords || (s->of->voices[v].chords && s->of->voices[v].name == it->voice);
        if (top > in.y + in.height || bottom < in.y) continue;
        box(x - (now ? 0.8f : 0), top + 1, fmaxf(1.6f, each - 0.6f) + (now ? 1.6f : 0), fmaxf(1.5f, bottom - top - 1), now ? d->accent : mixed(d->ink, d->paper, chords ? 0.62f : 0.4f));
    }
    for (int i = 0; i < s->chord_n; i++) {
        const float y = Y(s->chords[i].at);
        if (y < in.y || y > in.y + in.height + 20 || !s->chords[i].name[0] || (i && !strcmp(s->chords[i].name, s->chords[i - 1].name))) continue;
        type_draw(FACE_TEXT, 13, s->chords[i].name, -1, in.x + in.width - 6 - type_width(FACE_TEXT, 13, s->chords[i].name, -1), y - 4, d->ink);
    }
    box(in.x, line, in.width, 1.5f, d->ink);
    clip_end();
#undef Y
}

/* ---- the page ---- */

static void draw_when(play *p, const pile *it, Rectangle in)
{
    const score *s = &p->score;
    const score_note *n = note_at(s, (int)lroundf(pile_place(p, SCROLL_SCORE)));
    char now[60];
    window_scroll(p, SCROLL_SCORE, in, true);
    for (int i = 0; i < s->n; i++)
        if (!i || note_at(s, i)->bar != note_at(s, i - 1)->bar) box(pile_on_bar(p, it, in, (float)i) - 0.5f, in.y + in.height - 22, 1, 6, p->now.soft);
    snprintf(now, sizeof now, LOCAL(MUSIC_WHEN), (long long)(n->at / 60), fmod(floor(n->at * 10 + 0.5) / 10, 60), (long long)n->bar);
    pile_time(p, it, in, now, NULL, -1, NULL);
}

static void say_what(play *p)
{
    const score *s = &p->score;
    char on[60] = "";
    if (p->roll.over) {                            /* the key that the mouse is on */
        char name[8];
        score_name(s, p->roll.over, name);
        snprintf(on, sizeof on, LOCAL(MUSIC_KEY), name);
        if (p->roll.asked_n) snprintf(on + strlen(on), sizeof on - strlen(on), " ");
        p->roll.over = 0;
    }
    if (p->roll.asked_n) {
        char melody[160] = "";
        for (int i = p->roll.asked_n > 16 ? p->roll.asked_n - 16 : 0; i < p->roll.asked_n; i++) {
            char name[8];
            score_name(s, p->roll.asked[i], name);
            snprintf(melody + strlen(melody), sizeof melody - strlen(melody), "%s%s", melody[0] ? " " : "", name);
        }
        if (p->roll.asked_n < ENOUGH) say(p, LOCAL(SAYS_MELODY_BEGINS), on, melody, (long long)ENOUGH);
        else if (p->roll.found) say(p, LOCAL_FOR(p->roll.found, SAYS_MELODY_FOUND), on, melody, (long long)p->roll.found);
        else say(p, LOCAL(SAYS_MELODY_NOT_FOUND), on, melody);
    } else if (on[0]) say(p, "%s", on);
    else if (s->filtered) say(p, LOCAL(SAYS_NOTES_FILTERED), (long long)s->n, (long long)s->all, s->description);
    else if (s->of->who && s->of->year) say(p, LOCAL(SAYS_PIECE_WITH_AUTHOR), s->of->who, (long long)s->of->year, s->key, (long long)s->all, (long long)s->bars);
    else say(p, LOCAL(SAYS_PIECE), (long long)s->all, (long long)s->bars, s->key);
}

static void take_sql(play *p)
{
    char *sql = score_sql(&p->score);
    ada_show(&p->a, SCREEN_ENGINE);
    if (sql) editor_replace(&p->a.engine.text, sql);
    free(sql);
    ada_edited(&p->a);
    run(p);
}

void draw_music(play *p, Rectangle r)
{
    const teacher *t = p->a.teacher;
    const float bar_h = window_head(p) + 1.5f + 42;
    score *s = &p->score;
    window bar;
    bool sql, clear, piece = false, play_it, by_hand;
    float place;
    int front, over, pressed;
    if (!have_piece(p)) return;
    if (p->roll.opens || !p->roll.known) {
        /* Where somebody wants to see it, or where the piano is, or where it was when the page was closed */
        const double at = p->roll.opens ? p->roll.opens_at : plays_it(p) ? music_at(play_piano(p) ? p->of_his : p->hers) - LATE : p->roll.time;
        put_in_front(p, score_at(s, at));
        if (p->roll.opens && plays_it(p)) put_needle(p, at);
        p->roll.opens = false;
    }
    const pile it = {
        .scroll = SCROLL_SCORE, .n = s->n, .area = {r.x, r.y, r.width, r.height - bar_h - GAP}, .high = p->upright ? 306 : 243,
        .wide = p->upright ? r.width - 40 : fminf(440, r.width * 0.57f), .name = name_note, .fill = fill_note
    };

    bar = window_open(p, WINDOW_SCORE, (Rectangle){r.x, r.y + r.height - bar_h, r.width, bar_h});
    window_close(p, &bar);
    play_it = piano_with(p, s->of) >= 0 && window_command(p, &bar, THING(ON_BUTTON, 16), plays_it(p) ? LOCAL(COMMAND_STOP) : LOCAL(COMMAND_PLAY), "P");
    sql = window_command(p, &bar, THING(ON_BUTTON, 10), LOCAL(COMMAND_SQL), "S");
    clear = (s->filtered || p->roll.asked_n) && window_command(p, &bar, THING(ON_BUTTON, 12), LOCAL(COMMAND_CLEAR), "C");
    if (t->tunes[1]) piece = window_room(&bar, s->of->title) >= window_command_width(p, &bar, LOCAL(COMMAND_PIECE), "N") && window_command(p, &bar, THING(ON_BUTTON, 17), LOCAL(COMMAND_PIECE), "N");
    window_title(p, &bar, s->of->title);
    window_end(p);
    say_what(p);
    if (play_it) play_or_stop(p);
    if (sql || clear || piece) {
        if (sql) take_sql(p);
        else if (clear) clear_filter(p);
        else next_piece(p);
        return;
    }

    /* The piano leads, or whoever scrolls. Once they have let go of it, the needle is put there. */
    place = pile_scrolled(p, &it, &by_hand);
    p->roll.leads = p->roll.leads || by_hand;
    front = (int)lroundf(place);
    if (plays_it(p) && !p->roll.leads && !p->seeks) {
        p->roll.time = music_at(play_piano(p) ? p->of_his : p->hers) - LATE;
        if (score_at(s, p->roll.time) != (int)lroundf((p->scrolls[SCROLL_SCORE].goes ? p->scrolls[SCROLL_SCORE].to : p->scrolls[SCROLL_SCORE].at) / PILE_EACH)) pile_go(p, SCROLL_SCORE, score_at(s, p->roll.time), s->n);
    } else {
        const score_note *a = note_at(s, (int)floorf(place)), *b = note_at(s, (int)floorf(place) + 1);
        p->roll.time = a->at + (b->at - a->at) * (double)(place - floorf(place));
        if (p->roll.leads && !p->scrolls[SCROLL_SCORE].goes && !p->down && fabsf(place - roundf(place)) < 0.02f) {
            p->roll.leads = false;
            if (plays_it(p)) put_needle(p, note_at(s, front)->at);
        }
    }

    if (!pile_draw(p, &it, &over, &pressed)) return;
    if (pressed >= 0) go_to_note(p, pressed, true);
    if (!p->upright) {
        const Rectangle room = pile_beside(p, &it);
        const bool preview = over >= 0 && over != front && !plays_it(p);
        draw_roll(p, room, preview ? note_at(s, over)->at : p->roll.time, preview ? LOCAL(WINDOW_PREVIEW) : LOCAL(MUSIC_ROLL));
    }
    p->drawing = WINDOW_SCORE;
    if (p->desk) paint_layer(WINDOW_SCORE);
    draw_when(p, &it, bar.in);
    window_end(p);
}

/* The next note of the same voice, or the one before, if there is one */
static int in_voice(const score *s, int i, int way)
{
    const char *voice = note_at(s, i)->voice;
    for (int to = i + way; to >= 0 && to < s->n; to += way)
        if (!strcmp(note_at(s, to)->voice, voice)) return to;
    return i;
}

void music_keys(play *p)
{
    const score *s = &p->score;
    const scroll *bar = &p->scrolls[SCROLL_SCORE];
    const int at = (int)lroundf((bar->goes ? bar->to : bar->at) / PILE_EACH);
    if (!s->of || !s->n || !p->roll.known) return;
    if (key(p, KEY_P) || key(p, KEY_SPACE)) play_or_stop(p);
    else if (key(p, KEY_S)) take_sql(p);
    else if (key(p, KEY_C)) clear_filter(p);
    else if (key(p, KEY_BACKSPACE) && p->roll.asked_n) {
        p->roll.asked_n--;
        look_for_melody(p);
    } else if (key(p, KEY_N) && p->a.teacher->tunes[1]) next_piece(p);
    else if (key(p, KEY_HOME)) go_to_note(p, 0, true);
    else if (key(p, KEY_END)) go_to_note(p, s->n - 1, true);
    else if (key(p, KEY_PAGE_UP)) go_to_note(p, at - 10, true);
    else if (key(p, KEY_PAGE_DOWN)) go_to_note(p, at + 10, true);
    else if (key(p, KEY_UP)) go_to_note(p, at - 1, true);
    else if (key(p, KEY_DOWN)) go_to_note(p, at + 1, true);
    else if (key(p, KEY_LEFT)) go_to_note(p, in_voice(s, at, -1), true);
    else if (key(p, KEY_RIGHT)) go_to_note(p, in_voice(s, at, 1), true);
}
