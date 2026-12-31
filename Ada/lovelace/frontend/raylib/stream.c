/*
 * The log as a stream: every event is a document, the present is in front, and what was before goes back from there. That is how David
 * Gelernter's Mirror Worlds and the Lifestreams of Eric Freeman and him have it, and so is what can be done with it:
 *
 *     the scroll bar goes through time, back to the first document,
 *     the mouse on a document that is behind shows what is in it,
 *     Filter makes a stream of those that match, which stays up to date: it is a WHERE that is asked again whenever something is added,
 *     Summary is one overview of all that the stream has: a GROUP BY,
 *     and after the present comes what is still to be done. Here these are the questions of the course without an answer.
 *
 * If the game can say what it looked like (play_moments()), that is beside them: at the event in front, on the way from one event to the
 * next, and as long as somebody lets it play. The time is a tick of a session then. While the game is being played in another program, its
 * picture goes on with it, a little behind. And somebody can play it on from there, which makes a stream of its own: film.c.
 *
 * The events come from the Explorer's list, with the latest first. In time they count the other way: 0 is the earliest.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "raylib.h"
#include "stage.h"

#define FIELD 17.0f                                /* the height of a line with a value */
#define GAP 12.0f
#define SIDE 14.0f

#define TICKS 60.0                                 /* of a game in a second */
#define AGAIN 0.2                                  /* seconds until somebody asks again how far a game has got that is being played, */
#define STILL 3.0                                  /* and until it doesn't count as that any more */
#define BEHIND 36.0                                /* ticks: so far behind it is what is shown of it, as the log is written twice in a second */

static int stream_past(const play *p) { return p->a.explorer.n; }
static int stream_future(const play *p) { return p->a.explorer.filtered ? 0 : ada_open_questions(&p->a); }

static void go_to_place(play *p, int i, int all) { pile_go(p, SCROLL_STREAM, i, all); }

/* The time is that of the document in front again, and nobody plays any more. */
static void by_documents(play *p)
{
    film_stop(p);
    p->stream.apart = p->stream.plays = false;
}

/* The same, when it is somebody's doing */
static void go_by_hand(play *p, int i, int all)
{
    by_documents(p);
    go_to_place(p, i, all);
}

static float place_now(const play *p) { return pile_place(p, SCROLL_STREAM); }

/* When the list is another one, the document in front stays there, if the list has it, and so does a question. Somebody who was at the present
 * stays at that, and the new ones come in front one after the other. True if it is another one. */
static bool keep_place(play *p, int past, int all)
{
    const explorer *e = &p->a.explorer;
    scroll *s = &p->scrolls[SCROLL_STREAM];
    const int64_t newest = e->n ? e->list[0].id : 0;
    const bool present = p->stream.known && p->stream.front && p->stream.front == p->stream.newest && !p->stream.apart;
    int at = -1;
    if (p->stream.known && newest == p->stream.newest && past == p->stream.past && e->all == p->stream.all) return false;
    for (int i = 0; i < e->n && p->stream.known && at < 0; i++)
        if (e->list[i].id == p->stream.front) at = past - 1 - i;
    if (!p->stream.known) at = past - 1 - p->a.entry;
    else if (!p->stream.front) at = past + (int)lroundf(s->at / PILE_EACH) - p->stream.past;
    if (at < 0) at = past - 1;
    s->at = PILE_EACH * (float)(at < 0 ? 0 : at);
    s->goes = false;
    s->speed = 0;
    pile_left(p, SCROLL_STREAM);
    if (present) go_to_place(p, past - 1, all);
    p->stream.known = true;
    p->stream.newest = newest;
    p->stream.past = past;
    p->stream.all = e->all;
    return true;
}

/* ---- what the game looked like ---- */

/* The tick of its parent at which a session goes on from that, or -1 */
static int64_t left_at(const play *p, const game_stream *it)
{
    const game_stream *parent = it ? film_stream(p, it->parent) : NULL;
    return parent ? it->began - parent->began : -1;
}

/* The session that goes on from this one in the stream that somebody is at, or NULL if it ends with this one */
static const game_stream *next_in_stream(const play *p, int64_t session)
{
    const game_stream *it = film_stream(p, p->stream.here);
    while (it && it->parent != session) it = film_stream(p, it->parent);
    return it;
}

static int64_t last_tick(play *p, int64_t session)
{
    const game_stream *next = next_in_stream(p, session);
    char sql[80];
    if (next) return left_at(p, next);
    snprintf(sql, sizeof sql, "SELECT ticks FROM session WHERE id = %lld", (long long)session);
    return ask_number(p->a.db, sql, 0);
}

/* Between two events of a session the time goes from the one to the other, and between two sessions it jumps, unless the next goes on from there. */
static void time_at(play *p, float place, int past)
{
    const int i = (int)floorf(place) < past ? (int)floorf(place) : past - 1;
    const entry *at = &p->a.explorer.list[past - 1 - i], *next = i + 1 < past ? at - 1 : at;
    const double much = place - (float)i > 1 ? 1 : place - (float)i;
    const bool same = at->session == next->session;
    const game_stream *on = same ? NULL : film_stream(p, next->session);
    const int64_t left = on && on->parent == at->session ? left_at(p, on) : -1, to = same ? next->tick : left >= at->tick ? left : at->tick;
    const entry *it = !same && (left >= at->tick ? much >= 1 : much > 0.5) ? next : at;
    p->stream.session = it->session;
    p->stream.tick = (double)it->tick + (it == at ? much * (double)(to - at->tick) : 0);
}

/* The time stays at that tick of that session, and the last event before it is in front. */
static void stay_at(play *p, int64_t session, double tick, int past, int all)
{
    const explorer *e = &p->a.explorer;
    int front = -1;
    if (session != p->stream.session || !p->stream.apart) p->stream.until = last_tick(p, session);
    p->stream.apart = true;
    p->stream.session = session;
    p->stream.tick = fmax(0, fmin((double)p->stream.until, tick));
    for (int i = past - 1; i >= 0; i--)
        if (e->list[past - 1 - i].session == session) {
            front = i;
            if ((double)e->list[past - 1 - i].tick <= p->stream.tick) break;
        }
    if (front >= 0 && e->list[past - 1 - front].id != p->stream.front) go_to_place(p, front, all);
}

/* It plays from here, or if this is the end of a game, from its beginning. */
static void play_or_stop(play *p, int past, int all)
{
    if (p->stream.plays || !past || !film_has(p, p->stream.session)) {
        p->stream.plays = false;
        return;
    }
    stay_at(p, p->stream.session, p->stream.tick, past, all);
    if (p->stream.tick >= (double)p->stream.until - 1 && !next_in_stream(p, p->stream.session)) stay_at(p, p->stream.session, 0, past, all);
    p->stream.plays = true;
}

/* A stream goes from one session to the next. After one game comes another, and after the last of them it stops. */
static void play_on(play *p, int past, int all)
{
    const explorer *e = &p->a.explorer;
    const int64_t session = p->stream.session;
    const double tick = p->stream.tick + p->dt * TICKS;
    if (tick >= (double)p->stream.until) p->stream.until = last_tick(p, session);
    stay_at(p, session, tick, past, all);
    if (tick < (double)p->stream.until) return;
    if (next_in_stream(p, session)) {
        stay_at(p, next_in_stream(p, session)->session, 0, past, all);
        return;
    }
    for (int i = 0; i < past; i++) {
        const int64_t next = e->list[past - 1 - i].session;
        if (next <= session || !film_has(p, next)) continue;
        stay_at(p, next, 0, past, all);
        return;
    }
    p->stream.plays = false;
}

/* To that moment of the game in another stream. The one that somebody was at is beside it then. */
static void go_to_stream(play *p, int64_t stream, double now, int past, int all)
{
    const game_stream *to = film_session(p, stream, now);
    film_stop(p);
    if (!to) return;
    if (stream != p->stream.here) p->stream.other = p->stream.here;
    p->stream.here = stream;
    p->stream.apart = false;                       /* so that it is known anew how far this goes */
    stay_at(p, to->session, now - (double)to->began, past, all);
}

/* The one that is beside this one: as somebody has chosen it, or else that session's own */
static void switch_streams(play *p, int past, int all)
{
    const game_stream *other = film_other(p);
    if (other) go_to_stream(p, film_session(p, p->stream.other, film_now(p)) == other ? p->stream.other : other->session, film_now(p), past, all);
}

/* Only the events of this stream: those of its session, and before that of each that it goes on from, up to where it has left that */
static void filter_by_stream(play *p)
{
    char where[WHERE];
    const game_stream *it = film_stream(p, p->stream.here);
    int n;
    if (!it) return;
    n = snprintf(where, sizeof where, "session = %lld", (long long)it->session);
    for (; it && it->parent && n < (int)sizeof where; it = film_stream(p, it->parent))
        n += snprintf(where + n, sizeof where - (size_t)n, "\n   OR session = %lld AND tick <= %lld", (long long)it->parent, (long long)left_at(p, it));
    if (n < (int)sizeof where) ada_filter_stream(&p->a, p->stream.here, where, p->by == BY_KEYS);
}

/* What somebody plays here comes into the log through what is open already, so it has to be looked for. */
static void hear(play *p)
{
    int64_t last;
    if (p->seconds - p->stream.heard_at < AGAIN && p->seconds >= p->stream.heard_at) return;
    p->stream.heard_at = p->seconds;
    p->stream.news = false;
    last = ask_number(p->a.db, "SELECT max(id) FROM main.analytics", 0);
    if (last == p->stream.heard) return;
    p->stream.heard = last;
    ada_look_again(&p->a);
}

/* Is somebody playing the game just now, in another program? Then the log has a session of it that hasn't ended, and goes on. */
static bool goes_on(play *p)
{
    sqlite3_stmt *st = NULL;
    int64_t found = 0, ticks = 0;
    if (!p->film.by || p->stream.own) return false;
    if (p->seconds - p->stream.looked > AGAIN || p->seconds < p->stream.looked) {
        p->stream.looked = p->seconds;
        if (sqlite3_prepare_v2(p->a.db, "SELECT id, ticks FROM session WHERE ended_at IS NULL ORDER BY id DESC LIMIT 5", -1, &st, NULL) == SQLITE_OK)
            while (!found && sqlite3_step(st) == SQLITE_ROW)
                if (sqlite3_column_int64(st, 0) != p->stream.mine && film_has(p, sqlite3_column_int64(st, 0))) {
                    found = sqlite3_column_int64(st, 0);
                    ticks = sqlite3_column_int64(st, 1);
                }
        sqlite3_finalize(st);
        if (found != p->stream.live) {
            p->stream.live = found;
            p->stream.live_ticks = ticks;
            p->stream.live_since = -STILL;         /* It may have been left like that long ago. */
        } else if (ticks != p->stream.live_ticks) {
            if (p->seconds - p->stream.live_since >= STILL) p->stream.live_at = (double)ticks - BEHIND;
            p->stream.live_ticks = ticks;
            p->stream.live_since = p->seconds;
        }
    }
    return p->stream.live && p->seconds - p->stream.live_since < STILL;
}

/* What is shown of it goes at its own pace, as far as the log has it, and hurries if it is too far behind. */
static void follow_game(play *p)
{
    const double behind = (double)p->stream.live_ticks - p->stream.live_at;
    p->stream.live_at += p->dt * TICKS + fmax(0, behind - BEHIND * 2) * fmin(1, p->dt * 4);
    p->stream.live_at = fmax(0, fmin(p->stream.live_at, (double)p->stream.live_ticks));
    p->stream.session = p->stream.live;
    p->stream.tick = p->stream.live_at;
}

/* ---- a document ---- */

/* The time, or the day as well if it isn't today's: that of the latest event */
static void time_of(const explorer *e, double at, bool all, char *to, size_t size)
{
    const time_t t = (time_t)at, latest = e->n ? (time_t)e->list[0].at : 0;
    struct tm now = *localtime(&latest), then = *localtime(&t);
    strftime(to, size, all || now.tm_yday != then.tm_yday || now.tm_year != then.tm_year ? "%Y-%m-%d %H:%M:%S" : "%H:%M:%S", &then);
}

static void name_document(play *p, int i, int past, char *to, size_t size)
{
    ada *a = &p->a;
    int note, card;
    if (i < past) {
        const int index = past - 1 - i;
        char when[40];
        explorer_row(&a->explorer, a->db, &a->look, index);
        time_of(&a->explorer, a->explorer.list[index].at, false, when, sizeof when);
        snprintf(to, size, "%s  %s", when, a->explorer.list[index].title);
    } else if (ada_open_question(a, i - past, &note, &card)) snprintf(to, size, LOCAL(STREAM_OPEN_QUESTION), a->course.notes[note].id, (long long)card);
    else to[0] = 0;
}

/* The painting of the level that the event is about. -1 if there is none. */
static int painting_of(play *p, const entry *it)
{
    static const char sql[] = "SELECT hangs.title FROM analytics JOIN hangs ON hangs.game = analytics.game AND hangs.level = json_extract(properties, '$.level') WHERE analytics.id = ?1";
    char id[24], *title;
    const char *const parameters[] = {id};
    if (p->stream.pictured == it->id) return p->stream.picture;
    snprintf(id, sizeof id, "%lld", (long long)it->id);
    title = ask_text(p->a.db, sql, 1, parameters);
    p->stream.pictured = it->id;
    p->stream.picture = picture_called(p, title);
    free(title);
    return p->stream.picture;
}

/* What is in it, from its top on. Returns how high that is. With `live` a value can be pressed, to filter by it. */
static float set_event(play *p, Rectangle r, int index, bool draw, bool live)
{
    ada *a = &p->a;
    explorer *e = &a->explorer;
    const dress *d = &p->now;
    const float each = p->upright ? 24 : FIELD, middle = fmaxf(116, roundf(r.width * 0.33f)), wide = 88;
    const entry *it;
    float y = r.y + 8, right = r.x + r.width - SIDE;
    int picture;
    explorer_leaves(e, a->db, &a->look, index);
    it = &e->list[index];
    if (draw) type_block(FACE_BOLD, EM, it->title, r.x + SIDE, y, r.width - SIDE * 2, 20, 2, d->ink);
    y += type_block_height(FACE_BOLD, EM, it->title, r.width - SIDE * 2, 20, 2) + 5;
    picture = draw && r.width > 300 ? painting_of(p, it) : -1;
    if (draw && live && p->upright && film_has(p, it->session)) {
        /* On a phone there is nothing beside it. It is there as large as the page after a tap. */
        const Rectangle at = {right - wide, y + 3, wide, roundf(wide * 568 / 320)};
        draw_film(p, at, 0);
        frame(at, 1, line_on(d));
        if (tap(p, THING(ON_BUTTON, 16), at)) p->stream.large = true;
        right -= wide + 8;
    } else if (picture >= 0) {
        const Rectangle at = {right - wide, y + 3, wide, picture_height(p, picture, wide)};
        const Texture2D *t = &p->pictures[picture].t;
        paint_picture(*t, (Rectangle){0, 0, (float)t->width, (float)t->height}, at, WHITE);
        frame(at, 1, line_on(d));
        right -= wide + 8;
    }
    for (int i = 0; i < it->n; i++) {
        const leaf *l = &it->leaves[i];
        const Rectangle at = {r.x + 6, y, right - r.x, each};
        const uint32_t thing = THING(ON_LEAF, i);
        const float base = y + (each + type_cap(FACE_TEXT, 14)) / 2;
        const bool can = l->place.control != CONTROL_TEXT && l->type != CELL_NULL;
        if (l->place.control == CONTROL_GROUP) continue;
        if (draw && y + each <= r.y + r.height) {
            if (live && can && (held(p, thing) || hover(p, at))) box(at.x, at.y, at.width, at.height, mixed(d->paper, d->ink, 0.14f));
            if (live && shows_choice(p) && a->leaf == i) box(at.x, at.y + 2, 3, at.height - 4, d->accent);
            draw_name(FACE_TEXT, 14, l->place.label, r.x + SIDE, base, middle - SIDE - 8, d->soft, d->soft);
            draw_name(FACE_TEXT, 14, l->shown, r.x + middle, base, right - r.x - middle, d->ink, d->ink);
            if (live && can && tap(p, thing, at)) {
                ada_filter(a, index, i, false);
                return 0;                          /* the list is another one now */
            }
        }
        y += each;
    }
    return y - r.y + 8;
}

/* A question that has no answer yet. True if somebody wants to go to it. */
static bool set_question(play *p, Rectangle r, int note, int card, bool live)
{
    const dress *d = &p->now;
    const struct { float w, h; } open = {button_width(p, LOCAL(COMMAND_OPEN), LOCAL(KEY_ENTER)) + 6, 30};
    char which[60];
    type_block(FACE_BOLD, EM, p->a.course.notes[note].title, r.x + SIDE, r.y + 8, r.width - SIDE * 2, 20, 2, d->ink);
    snprintf(which, sizeof which, LOCAL(STREAM_QUESTION), (long long)card, (long long)p->a.course.notes[note].n);
    type_draw(FACE_TEXT, 14, which, -1, r.x + SIDE, r.y + 8 + 40 + 12, d->soft);
    return window_button(p, THING(ON_BUTTON, 14), (Rectangle){r.x + SIDE, r.y + 74, open.w, open.h}, LOCAL(COMMAND_OPEN), LOCAL(KEY_ENTER), true) && live;
}

static bool open_front(play *p, int i, int past)
{
    int note, card;
    if (i < past || !ada_open_question(&p->a, i - past, &note, &card)) return false;
    ada_show(&p->a, SCREEN_NOTES);
    ada_open_note(&p->a, note, card);
    return true;
}

/* ---- beside the documents ---- */

static void count_kinds(play *p)
{
    ada *a = &p->a;
    const explorer *e = &a->explorer;
    const char *of = e->filtered ? e->filter.where : "";
    char *sql;
    if (p->stream.summary.good && p->stream.counted_to == p->stream.newest && !strcmp(of, p->stream.counted)) return;
    sql = explorer_summary(e);
    ask(a->db, sql, &p->stream.summary);
    free(sql);
    p->stream.counted_to = p->stream.newest;
    snprintf(p->stream.counted, sizeof p->stream.counted, "%s", of);
}

static void draw_summary(play *p, Rectangle r)
{
    const table *t = &p->stream.summary.rows;
    const dress *d = &p->now;
    const float each = 27, around = window_head(p) + 1.5f + 14;
    const int room = (int)((r.height - around) / each), n = t->rows < room ? t->rows : room;
    double most = 1;
    window w;
    count_kinds(p);
    if (!t->rows || n < 1) return;
    w = window_open(p, WINDOW_SUMMARY, (Rectangle){r.x, r.y, r.width, around + each * (float)n});
    window_title(p, &w, LOCAL(COMMAND_SUMMARY));
    for (int i = 0; i < n; i++) most = fmax(most, atof(table_at(t, i, 1)->text));
    for (int i = 0; i < n; i++) {
        const char *number = table_at(t, i, 1)->text;
        const float y = w.in.y + 6 + each * (float)i, right = w.in.x + w.in.width - SIDE, all = w.in.width - SIDE * 2, wide = type_width(FACE_TEXT, 13.5f, number, -1);
        draw_name(FACE_TEXT, 13.5f, table_at(t, i, 0)->text, w.in.x + SIDE, y + 12, all - wide - 12, d->ink, d->ink);
        type_draw(FACE_TEXT, 13.5f, number, -1, right - wide, y + 12, d->ink);
        if (d->tabs) tabs_trough(p, (Rectangle){w.in.x + SIDE, y + 15, all, 8}, true);
        box(w.in.x + SIDE + (d->tabs ? 1 : 0), y + (d->tabs ? 16 : 17), fmaxf(1, (all - (d->tabs ? 2 : 0)) * (float)(atof(number) / most)), d->tabs ? 6 : 5, d->tabs ? d->backdrop : d->ink);
    }
}

/* ---- the time ---- */

static void draw_time(play *p, const pile *it, Rectangle in, int past)
{
    const explorer *e = &p->a.explorer;
    const int all = it->n, front = (int)lroundf(place_now(p));
    char text[60], first[60] = "";
    window_scroll(p, SCROLL_STREAM, in, true);
    if (!all) return;
    /* A line for each session that begins, and a longer one for the present */
    for (int i = 0; i < past; i++)
        if (!i || e->list[past - 1 - i].session != e->list[past - i].session) box(pile_on_bar(p, it, in, (float)i) - 0.5f, in.y + in.height - 22, 1, 6, p->now.soft);
    if (front < past) {
        const entry *at = &e->list[past - 1 - front];
        const bool apart = p->stream.apart && at->session == p->stream.session;
        time_of(e, at->at + (apart ? (p->stream.tick - (double)at->tick) / TICKS : 0), true, text, sizeof text);
    }
    else snprintf(text, sizeof text, LOCAL(STREAM_QUESTIONS_LEFT), front - past + 1LL, (long long)all - past);
    if (past) time_of(e, e->list[past - 1].at, true, first, sizeof first);
    pile_time(p, it, in, text, past ? first : NULL, past ? (float)(past - 1) : -1, LOCAL(STREAM_NOW));
}

/* What somebody has wanted at the pictures or with a key, and how the time goes on by itself */
static void go_on(play *p, int past, int all)
{
    if (p->stream.presses && p->stream.own) film_stop(p);
    else if (p->stream.presses) play_or_stop(p, past, all);
    else if (p->stream.goes_to) go_to_stream(p, p->stream.goes_to, p->stream.goes_at, past, all);
    else if (p->stream.switches) switch_streams(p, past, all);
    else if (p->stream.own) {
        film_on(p);
        stay_at(p, p->stream.own, (double)p->stream.until, past, all);
    } else if (p->stream.plays) play_on(p, past, all);
    p->stream.presses = p->stream.switches = false;
    p->stream.goes_to = 0;
}

/* The line at the top */
static void say_what(play *p, int past)
{
    const explorer *e = &p->a.explorer;
    const game_stream *own = film_stream(p, p->stream.own);
    const bool game = p->stream.front && film_has(p, p->stream.session) && (!p->upright || p->stream.large);
    char many[40];
    snprintf(many, sizeof many, LOCAL_FOR(e->all, EVENT_MANY), (long long)e->all);
    if (own && own->parent) say(p, LOCAL(SAYS_SESSION_DIVERGES), (long long)own->session, (long long)own->parent);
    else if (game && !e->filtered) say(p, LOCAL(SAYS_PRESS_IN_THE_GAME), many);
    else if (e->filtered) say(p, LOCAL(SAYS_STREAM_FILTERED), many, e->filter.description);
    else if (e->all > past) say(p, LOCAL(SAYS_STREAM_LATEST), many, (long long)past);
    else say(p, LOCAL(SAYS_STREAM), many);
}

/* ---- the page ---- */

/* The documents of the past, and after them those that are still to come */
static void name_it(play *p, int i, char *to, size_t size) { name_document(p, i, stream_past(p), to, size); }

static bool fill_it(play *p, Rectangle in, int i, bool front)
{
    const explorer *e = &p->a.explorer;
    const int past = stream_past(p);
    if (i < past) {
        const int64_t id = e->list[past - 1 - i].id;
        set_event(p, in, past - 1 - i, true, front);
        return e->n && past == e->n && e->list[past - 1 - i].id == id;         /* or else somebody has filtered by a value of it */
    } else {
        int note, card;
        if (!ada_open_question(&p->a, i - past, &note, &card) || !set_question(p, in, note, card, front)) return true;
        open_front(p, i, past);
        return false;
    }
}

/* Beside them is one picture of a game, or a list, or two pictures. For these they become narrower, and stay so until somebody leaves the page. */
static float width_of_documents(play *p, float all)
{
    const float one = p->film.by ? fminf(440, all * 0.57f) : fminf(350, all * 0.54f), two = fminf(360, all * 0.43f);
    if (!p->stream.known) p->stream.shares = false;
    if (p->stream.mapped) p->stream.shares = true;
    p->stream.shared = !p->stream.known ? 0 : p->stream.shares ? fminf(1, p->stream.shared + p->dt / 0.2f) : 0;
    return p->upright ? all - 40 : one + (two - one) * p->stream.shared * p->stream.shared * (3 - 2 * p->stream.shared);
}

void draw_stream(play *p, Rectangle r)
{
    ada *a = &p->a;
    explorer *e = &a->explorer;
    const dress *d = &p->now;
    /* The list can become another one here, so it comes first. If it has one stream, it goes along with somebody to another. */
    if (p->stream.own || p->stream.news) hear(p);
    if (e->filter.stream && film_stream(p, e->filter.stream) && p->stream.here != e->filter.stream) p->stream.filters = true;
    if (p->stream.filters) filter_by_stream(p);
    p->stream.filters = false;
    const int past = stream_past(p), all = past + stream_future(p);
    const float bar_h = window_head(p) + 1.5f + 42, wide = width_of_documents(p, r.width);
    const pile it = {
        .scroll = SCROLL_STREAM, .n = all, .area = {r.x, r.y, r.width, r.height - bar_h - GAP}, .high = p->upright ? 300 : 222, .wide = wide, .name = name_it, .fill = fill_it
    };
    const bool engine = has_icon(p, SCREEN_ENGINE);        /* Only there is somebody to ask a question of their own. */
    window bar;
    Rectangle beside;
    bool sql, summary, filter, clear, list, now, by_hand;
    float place;
    int front, over, pressed;

    bar = window_open(p, WINDOW_LOG, (Rectangle){r.x, r.y + r.height - bar_h, r.width, bar_h});
    window_close(p, &bar);
    sql = engine && window_command(p, &bar, THING(ON_BUTTON, 10), LOCAL(COMMAND_SQL), "S");
    list = window_command(p, &bar, THING(ON_BUTTON, 13), LOCAL(COMMAND_LIST), "L");
    filter = window_command(p, &bar, THING(ON_BUTTON, 11), LOCAL(COMMAND_FILTER), "F");
    clear = e->filtered && window_command(p, &bar, THING(ON_BUTTON, 12), LOCAL(COMMAND_CLEAR), "C");
    /* On a phone there is only room for it if nothing is filtered, or not at all. */
    summary = engine && window_room(&bar, a->look.explorer.title) >= window_command_width(p, &bar, LOCAL(COMMAND_SUMMARY), "M") && window_command(p, &bar, THING(ON_BUTTON, 15), LOCAL(COMMAND_SUMMARY), "M");
    window_title(p, &bar, a->look.explorer.title);
    say_what(p, past);
    if (filter) ada_choose(a, true);
    if (sql || summary || list || clear) {
        if (sql) ada_take_sql(a);
        else if (summary) ada_summarise(a);
        else if (list) ada_show_as(a, AS_LIST);
        else ada_clear(a);
        return;
    }

    if (keep_place(p, past, all) && p->stream.apart) stay_at(p, p->stream.session, p->stream.tick, past, all);
    window_end(p);
    place = pile_scrolled(p, &it, &by_hand);
    if (by_hand || !all) by_documents(p);
    front = (int)lroundf(place);
    if (all) {
        a->entry = front < past ? past - 1 - front : 0;
        p->stream.front = front < past && past ? e->list[a->entry].id : 0;
        go_on(p, past, all);
    } else {
        type_block(FACE_TEXT, EM, a->look.explorer.empty, r.x + 16, r.y + 14, r.width - 32, 23, 0, d->on_backdrop);
        window_above(p);
    }

    /* The time is that of the document in front, and on its way to the next one between the two, unless somebody has set it apart. */
    {
        const scroll *s = &p->scrolls[SCROLL_STREAM];
        const int to = s->goes ? (int)lroundf(s->to / PILE_EACH) : front;
        now = goes_on(p) && !p->stream.apart && past && to == past - 1;    /* at the present, or going there because something has come */
    }
    if (now) follow_game(p);
    else if (past && !p->stream.apart) time_at(p, fminf(place, (float)(past - 1)), past);
    film_look(p);
    if (past && place < (float)past - 0.5f && film_has(p, p->stream.session)) {
        if (p->upright && !p->stream.large) film_show(p, p->stream.session, p->stream.tick);
        else film_show_both(p);
    }
    beside = p->upright ? it.area : pile_beside(p, &it);
    if (p->stream.mapped && p->film.shown[0].session) beside.height -= map_height(p) + GAP;

    /* On a phone the game has the page to itself, or a small picture on its document. */
    if (p->upright && p->stream.large && p->film.shown[0].session) {
        draw_game(p, beside, LOCAL(HELP_GAME_NAME), true);
        if (p->stream.mapped) draw_map(p, (Rectangle){beside.x, beside.y + beside.height + GAP, beside.width, map_height(p)});
        over = pressed = -1;
    } else if (all && !pile_draw(p, &it, &over, &pressed)) return;
    if (all && pressed >= 0) go_by_hand(p, pressed, all);
    if (p->stream.own) over = -1;                  /* The mouse is in the game, wherever it goes. */

    /* Beside it is what is in the one that the mouse is on. Otherwise it is what the game looked like, or what there is of each kind. */
    if (!p->upright && all) {
        if (p->stream.mapped && p->film.shown[0].session) draw_map(p, (Rectangle){beside.x, beside.y + beside.height + GAP, beside.width, map_height(p)});
        if (over >= 0 && over != front && over < past && film_has(p, e->list[past - 1 - over].session)) {
            film_show(p, e->list[past - 1 - over].session, (double)e->list[past - 1 - over].tick);
            draw_game(p, beside, LOCAL(WINDOW_PREVIEW), false);
        } else if (over >= 0 && over != front && over < past) {
            const int index = past - 1 - over;
            const float needs = set_event(p, (Rectangle){0, 0, beside.width - window_sides(p), 1000}, index, false, false) + (d->tabs ? tabs_high(p) + tabs_border(p) * 2 : window_head(p) + 1.5f);
            window w;
            p->behind = true;
            w = window_open(p, WINDOW_NONE, (Rectangle){beside.x, beside.y, beside.width, fminf(beside.height, needs)});
            p->behind = false;
            window_title(p, &w, LOCAL(WINDOW_PREVIEW));
            set_event(p, w.in, index, true, false);
        } else if (p->film.shown[0].session) draw_game(p, beside, LOCAL(HELP_GAME_NAME), true);
        else if (past) draw_summary(p, beside);
    }

    /* The bar comes last, since it is where the documents are by now. */
    p->drawing = WINDOW_LOG;
    if (p->desk) paint_layer(WINDOW_LOG);
    draw_time(p, &it, bar.in, past);
    window_end(p);
}

bool stream_ahead(const play *p) { return p->now.windows && ada_view(&p->a) == AS_STREAM && (int)lroundf(place_now(p)) >= stream_past(p); }

bool stream_keys(play *p)
{
    ada *a = &p->a;
    const int past = stream_past(p), all = past + stream_future(p);
    const scroll *s = &p->scrolls[SCROLL_STREAM];
    const int at = (int)lroundf((s->goes ? s->to : s->at) / PILE_EACH);
    if (key(p, KEY_T) && ada_view(a) != AS_STREAM) {
        ada_show_as(a, AS_STREAM);
        return true;
    }
    if (ada_view(a) != AS_STREAM) return false;
    if (key(p, KEY_L)) {
        ada_show_as(a, AS_LIST);
        return true;
    }
    if (key(p, KEY_M) && has_icon(p, SCREEN_ENGINE)) {
        ada_summarise(a);
        return true;
    }
    if (!all) return true;
    if ((key(p, KEY_ENTER) || key(p, KEY_KP_ENTER)) && at >= past) return open_front(p, at, past);
    if (key(p, KEY_P) && p->stream.own) film_stop(p);
    else if (key(p, KEY_P)) play_or_stop(p, past, all);
    else if (key(p, KEY_O)) p->stream.switches = true;
    else if (key(p, KEY_V)) p->stream.filters = true;
    else if (key(p, KEY_COMMA) || key(p, KEY_PERIOD)) {
        film_stop(p);
        p->stream.plays = false;
        if (at < past && film_has(p, p->stream.session)) stay_at(p, p->stream.session, floor(p->stream.tick) + (key(p, KEY_COMMA) ? -1 : 1), past, all);
    } else if (key(p, KEY_HOME)) go_by_hand(p, 0, all);
    else if (key(p, KEY_END)) go_by_hand(p, past ? past - 1 : 0, all);
    else if (key(p, KEY_PAGE_UP)) go_by_hand(p, at - 10, all);
    else if (key(p, KEY_PAGE_DOWN)) go_by_hand(p, at + 10, all);
    else if (key(p, KEY_UP) && a->leaf < 0) go_by_hand(p, at - 1, all);
    else if (key(p, KEY_DOWN) && a->leaf < 0) go_by_hand(p, at + 1, all);
    else return at >= past;                        /* a question has no values to go to */
    return true;
}
