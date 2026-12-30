/*
 * The game beside the documents of the stream (stream.c), as it was at the moment that these are at.
 *
 * Whoever presses into the picture plays the game on from there. What they play is a session of its own, and the one that it leaves stays as
 * it was, so there are two streams from then on. Both are shown at the same moment of the game, beside each other, and under them is a map of
 * all the streams that this game has: a line for each, from where it has left another one to where it ends. A finger on one of these goes to
 * that stream, and to that moment of it.
 *
 * A stream is a session with all that was before it in those that it goes on from. Up to the moment at which two of them part they are the
 * same, and there is one picture.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define BETWEEN 8.0f                               /* two pictures */
#define NAME 18.0f                                 /* the line under a picture, which says whose it is */
#define TICKS 60.0                                 /* of a game in a second */
#define AGAIN 0.5                                  /* seconds until somebody asks again which streams there are: another program can add one */

bool film_has(const play *p, int64_t session) { return p->film.by && session && p->film.by->has(p->film.of, session); }

/* ---- the streams of a game ---- */

const game_stream *film_stream(const play *p, int64_t session)
{
    for (int i = 0; i < p->stream.line_n; i++)
        if (p->stream.lines[i].session == session) return &p->stream.lines[i];
    return NULL;
}

const game_stream *film_session(const play *p, int64_t stream, double now)
{
    const game_stream *it = film_stream(p, stream);
    while (it && it->parent && now < (double)it->began) it = film_stream(p, it->parent);
    return it;
}

/* Whether that moment of that session is a part of this stream */
static bool is_in(const play *p, int64_t stream, int64_t session, double now)
{
    for (const game_stream *it = film_stream(p, stream), *next = NULL; it; next = it, it = film_stream(p, it->parent))
        if (it->session == session) return !next || now <= (double)next->began;
    return false;
}

double film_now(const play *p)
{
    const game_stream *it = film_stream(p, p->stream.session);
    return p->stream.tick + (it ? (double)it->began : 0);
}

const game_stream *film_other(const play *p)
{
    const double now = film_now(p);
    const game_stream *it = film_stream(p, p->stream.session), *other;
    if (!it) return NULL;
    other = film_session(p, p->stream.other, now);
    if (!other || other == it) other = film_session(p, it->parent, now);
    for (int i = p->stream.line_n - 1; i >= 0 && (!other || other == it); i--)
        if (p->stream.lines[i].parent == it->session) other = film_session(p, p->stream.lines[i].session, now);
    return other && other != it ? other : NULL;
}

void film_look(play *p)
{
    const bool old = p->seconds - p->stream.lines_at > AGAIN || p->seconds < p->stream.lines_at;
    if (!film_has(p, p->stream.session)) p->stream.line_n = 0;
    else if (old || !film_stream(p, p->stream.session)) {
        p->stream.line_n = p->film.by->streams(p->film.of, p->stream.session, p->stream.lines, STREAMS);
        p->stream.lines_at = p->seconds;
    }
    /* How far one has got that is being played here, the log knows a little later. */
    for (int i = 0; i < p->stream.line_n && p->stream.own; i++)
        if (p->stream.lines[i].session == p->stream.own) p->stream.lines[i].ticks = p->stream.until;
    /* While somebody plays, the picture stays where it is, and as large as it is. */
    if (!p->stream.own) p->stream.mapped = p->stream.line_n > 1;
    /* Two streams are the same until they part. Then it is the one that somebody has gone to, or whose events these are, or else that of this session. */
    if (is_in(p, p->stream.here, p->stream.session, film_now(p))) return;
    p->stream.here = p->a.explorer.filter.stream;
    if (!is_in(p, p->stream.here, p->stream.session, film_now(p))) p->stream.here = p->stream.session;
}

/* ---- the pictures ---- */

void film_picture(play *p)
{
    for (int i = 0; i < 2; i++)
        if (p->film.by && p->film.shown[i].session)
            p->film.by->show(p->film.of, p->film.shown[i].session, p->film.shown[i].tick, p->film.at_once, &p->film.shown[i].picture);
}

void film_show(play *p, int64_t session, double tick)
{
    p->film.shown[0].session = session;
    p->film.shown[0].tick = tick;
    p->film.shown[1].session = 0;
}

void film_show_both(play *p)
{
    const game_stream *other = p->stream.mapped ? film_other(p) : NULL;
    film_show(p, p->stream.session, p->stream.tick);
    if (!other) return;
    p->film.shown[1].session = other->session;
    p->film.shown[1].tick = fmin((double)other->ticks, film_now(p) - (double)other->began);
}

/* In the middle, and as large as there is room for it. Until there is another one it is the last that there was. Returns where it is. */
Rectangle draw_film(play *p, Rectangle r, int which)
{
    const Texture2D *t = &p->film.shown[which].picture;
    const float much = t->id ? fminf(r.width / (float)t->width, r.height / (float)t->height) : 0;
    const float wide = (float)t->width * much, high = (float)t->height * much;
    const Rectangle at = {r.x + (r.width - wide) / 2, r.y + (r.height - high) / 2, wide, high};
    box(r.x, r.y, r.width, r.height, BLACK);
    if (t->id) paint_picture(*t, (Rectangle){0, 0, (float)t->width, -(float)t->height}, at, WHITE);
    return at;
}

/* ---- somebody plays ---- */

/* From what this picture shows, in a session of its own. Or in the one that they have played last, if it is the end of that. */
static bool begin(play *p, int side, int which)
{
    const int64_t was = p->film.shown[which].session;
    const int64_t own = p->film.by->diverge(p->film.of, was, p->film.shown[which].tick, p->film.at_once);
    if (!own) return false;
    if (own != was) p->stream.other = was;         /* What has been left is beside it. */
    else if (which) p->stream.other = p->stream.here;
    p->stream.here = own;
    p->stream.tick = own == was ? floor(p->film.shown[which].tick) : 0;
    p->stream.until = (int64_t)p->stream.tick;
    p->stream.sides[side] = p->stream.session = p->stream.own = p->stream.mine = own;
    p->stream.sides[!side] = p->stream.other;
    p->stream.apart = true;
    p->stream.plays = false;
    p->stream.owed = 0;
    p->stream.lines_at = p->stream.heard_at = -1;  /* There is one more, and something new in the log. */
    return true;
}

/* A finger, or the mouse, does in the picture what it does in the game. */
static void play_in(play *p, Rectangle at, int side, int which)
{
    const Texture2D *t = &p->film.shown[which].picture;
    const uint32_t thing = THING(ON_GAME, side);
    const float size = t->width ? at.width / (float)t->width : 0;
    const float x = size > 0 ? fmaxf(0, fminf((float)t->width, (p->x - at.x) / size)) : 0, y = size > 0 ? fmaxf(0, fminf((float)t->height, (p->y - at.y) / size)) : 0;
    if (p->under || !p->live || size <= 0) return;
    if (p->pressed && inside(at, p->x, p->y) && on_top(p, p->x, p->y)) {
        take_hold(p, THING(ON_AWAY, 8));           /* It is nothing else, */
        p->pulls_x = p->pulls_y = SCROLLS;         /* and nothing scrolls. */
        if (p->stream.own != p->film.shown[which].session && !begin(p, side, which)) return;
        take_hold(p, thing);
        p->film.by->touch(p->film.of, 'b', x, y);
    } else if (p->on == thing && p->stream.own && p->released) p->film.by->touch(p->film.of, 'e', x, y);
    else if (p->on == thing && p->stream.own && p->down && (p->dx != 0 || p->dy != 0)) p->film.by->touch(p->film.of, 'm', x, y);
}

void film_on(play *p)
{
    int ticks;
    if (p->under) return;                          /* They are asked something. */
    p->stream.owed += p->dt * (float)TICKS;
    ticks = (int)p->stream.owed;
    p->stream.owed -= (float)ticks;
    p->stream.until = p->film.by->on(p->film.of, ticks);
}

void film_stop(play *p)
{
    if (!p->stream.own) return;
    p->film.by->rest(p->film.of, false);
    p->stream.until = p->film.by->on(p->film.of, 0);
    p->stream.tick = (double)p->stream.until;
    p->stream.own = 0;
    p->stream.lines_at = p->stream.heard_at = -1;
    p->stream.news = true;
}

void film_leave(play *p)
{
    film_stop(p);
    if (p->stream.mine) p->film.by->rest(p->film.of, true);
    p->stream.mine = p->stream.other = p->stream.here = 0;
    p->stream.large = false;
}

bool film_back(play *p)
{
    if (p->stream.own) film_stop(p);
    else if (p->stream.large) p->stream.large = false;
    else return false;
    return true;
}

/* ---- the window with the pictures ---- */

/* 1 if the first of them, whose events these are, is at the right. A picture stays at its side as long as it is there, whichever comes first. */
static int side_of_first(play *p)
{
    const int64_t first = p->film.shown[0].session, other = p->film.shown[1].session;
    const int64_t *was = p->stream.sides;
    const int side = other && was[0] != first && was[1] != other && (was[1] == first || was[0] == other);
    p->stream.sides[side] = first;
    p->stream.sides[!side] = other;
    return side;
}

static void name_picture(play *p, Rectangle r, int which)
{
    const dress *d = &p->now;
    const bool first = !which;
    char name[40];
    snprintf(name, sizeof name, LOCAL(SESSION_WHICH), (long long)p->film.shown[which].session);
    if (first) box(r.x, r.y, r.width, r.height, d->tabs ? chosen_paper(d) : d->ink);
    type_draw(FACE_LABEL, 12.5f, name, -1, r.x + (r.width - type_width(FACE_LABEL, 12.5f, name, -1)) / 2, r.y + (r.height + type_cap(FACE_LABEL, 12.5f)) / 2,
              first ? d->tabs ? chosen_ink(d) : d->paper : d->ink);
}

/* At the left of its room, and as large as there is room for it, but not larger than the game itself. With the map there can be two pictures, of
 * the same size. On a phone the second is a small one, and a finger on it goes to that stream. */
void draw_game(play *p, Rectangle r, const char *title, bool live)
{
    const bool map = live && p->stream.mapped, two = map && p->film.shown[1].session, small = p->upright;
    const float around = window_head(p) + 1.5f, sides = window_sides(p), line = map ? NAME : 0;
    const float most = !map ? r.width - sides : small ? roundf((r.width - sides - BETWEEN) * 0.7f) : floorf((r.width - sides - BETWEEN) / 2);
    const float high = roundf(fminf(568, fminf(r.height - around - line, most * 568 / 320))), wide = roundf(high * 320 / 568);
    window w = window_open(p, WINDOW_GAME, (Rectangle){r.x, r.y, (small && live ? r.width - sides : two ? wide * 2 + BETWEEN : wide) + sides, high + line + around});
    if (live) {
        if (small && window_command(p, &w, THING(ON_BUTTON, 18), LOCAL(COMMAND_CLOSE), LOCAL(KEY_ESC))) p->stream.large = false;
        if (window_command(p, &w, THING(ON_BUTTON, 16), p->stream.plays || p->stream.own ? LOCAL(COMMAND_STOP) : LOCAL(COMMAND_PLAY), "P")) p->stream.presses = true;
        if (two && !p->stream.own && window_command(p, &w, THING(ON_BUTTON, 17), LOCAL(COMMAND_OTHER), "O")) p->stream.switches = true;
    }
    window_title(p, &w, title);
    if (!two) {
        const float room = map && !small ? w.in.width : map ? wide : w.in.width;
        const Rectangle at = draw_film(p, (Rectangle){w.in.x, w.in.y, room, w.in.height - line}, 0);
        if (live) play_in(p, at, 0, 0);
        if (map) name_picture(p, (Rectangle){w.in.x, w.in.y + w.in.height - line, room, line}, 0);
        if (live && !p->stream.own) side_of_first(p);
    } else if (small) {
        const float left = w.in.x + wide + BETWEEN, room = fminf(w.in.x + w.in.width - left, wide / 2), half = roundf(room * 568 / 320);
        const Rectangle at = draw_film(p, (Rectangle){w.in.x, w.in.y, wide, w.in.height - line}, 0);
        play_in(p, at, 0, 0);
        name_picture(p, (Rectangle){w.in.x, w.in.y + w.in.height - line, wide, line}, 0);
        if (tap(p, THING(ON_BUTTON, 19), draw_film(p, (Rectangle){left, w.in.y, room, half}, 1)) && !p->stream.own) p->stream.switches = true;
        name_picture(p, (Rectangle){left, w.in.y + half, room, line}, 1);
    } else {
        const int first = side_of_first(p);
        const float each = (w.in.width - BETWEEN) / 2;
        for (int side = 0; side < 2; side++) {
            const Rectangle room = {w.in.x + (each + BETWEEN) * (float)side, w.in.y, each, w.in.height - line};
            const int which = side != first;
            play_in(p, draw_film(p, room, which), side, which);
            name_picture(p, (Rectangle){room.x, room.y + room.height, room.width, line}, which);
        }
    }
}

/* ---- the map ---- */

/* It is always as high, so that a picture stays as large as it is when somebody presses into that. */
#define LANES 3
static float lane_high(const play *p) { return p->upright ? 26 : 16; }
float map_height(const play *p) { return window_head(p) + 1.5f + 8 + lane_high(p) * LANES; }

/* Each stream is under the one that it goes on from, and of several that go on from the same the last to leave it comes first. So no line from one
 * to another goes across a third. */
static int put_under(const play *p, int64_t parent, int row, int rows[STREAMS])
{
    const game_stream *last = NULL;
    for (;;) {
        const game_stream *next = NULL;
        for (int i = 0; i < p->stream.line_n; i++) {
            const game_stream *it = &p->stream.lines[i];
            if (it->parent != parent || (last && (it->began > last->began || (it->began == last->began && it->session >= last->session)))) continue;
            if (!next || it->began > next->began || (it->began == next->began && it->session > next->session)) next = it;
        }
        if (!next) return row;
        rows[next - p->stream.lines] = row;
        row = put_under(p, next->session, row + 1, rows);
        last = next;
    }
}

void draw_map(play *p, Rectangle r)
{
    const dress *d = &p->now;
    const game_stream *lines = p->stream.lines, *here = film_stream(p, p->stream.here);
    const float each = lane_high(p), em = p->upright ? 14 : 12.5f;
    const double now = film_now(p);
    int rows[STREAMS], n;
    int64_t longest = 1;
    float numbers = 0, left, wide, top;
    Rectangle in;
    window w = window_open(p, WINDOW_STREAMS, r);
    if (p->a.explorer.filter.stream != p->stream.here && window_command(p, &w, THING(ON_BUTTON, 20), LOCAL(COMMAND_EVENTS), "V")) p->stream.filters = true;
    window_title(p, &w, LOCAL(WINDOW_STREAMS_NAME));
    for (int i = 0; i < STREAMS; i++) rows[i] = -1;
    n = put_under(p, 0, 0, rows);
    in = n > LANES ? window_scroll(p, SCROLL_LANES, w.in, false) : w.in;
    if (here && p->stream.looked_at != here->session) scroll_to(p, SCROLL_LANES, each * (float)rows[here - lines], each * (float)(rows[here - lines] + 1) + 8, in.height);
    p->stream.looked_at = here ? here->session : 0;
    top = in.y + 4 - scrolled(p, SCROLL_LANES, in, 8 + each * (float)n, false);
    for (int i = 0; i < p->stream.line_n; i++) {
        char number[24];
        snprintf(number, sizeof number, "%lld", (long long)lines[i].session);
        numbers = fmaxf(numbers, type_width(FACE_LABEL, em, number, -1));
        if (lines[i].began + lines[i].ticks > longest) longest = lines[i].began + lines[i].ticks;
    }
    left = in.x + 10 + numbers + 10;
    wide = in.x + in.width - 12 - left;
#define AT(tick) (left + wide * (float)((double)(tick) / (double)longest))
    clip(in);
    for (int i = 0; i < p->stream.line_n; i++) {
        const game_stream *it = &lines[i], *parent = film_stream(p, it->parent);
        const float y = top + each * ((float)rows[i] + 0.5f), from = AT(it->began), to = fmaxf(from + 2, AT(it->began + it->ticks));
        char number[24];
        if (rows[i] < 0) continue;                 /* There are too many, and the one that it goes on from isn't among them. */
        snprintf(number, sizeof number, "%lld", (long long)it->session);
        if (it == here) box(in.x + 5, y - each / 2 + 1, numbers + 10, each - 2, d->tabs ? chosen_paper(d) : d->ink);
        type_draw(FACE_LABEL, em, number, -1, in.x + 10 + numbers - type_width(FACE_LABEL, em, number, -1), y + type_cap(FACE_LABEL, em) / 2,
                  it == here ? d->tabs ? chosen_ink(d) : d->paper : d->ink);
        if (parent) box(from, top + each * ((float)rows[parent - lines] + 0.5f), 1, each * (float)(rows[i] - rows[parent - lines]), d->ink);
        box(from, y - 0.5f, to - from, 1, d->ink);
        box(to - 1, y - 3, 1, 6, d->ink);
        if (it->session == p->film.shown[1].session) {
            const float at = fminf(to, AT(now));
            box(at - 3, y - 4, 6, 8, d->ink);
            box(at - 2, y - 3, 4, 6, d->paper);
        }
    }
    /* The stream that somebody is at is thicker, from the beginning of the game on. */
    for (const game_stream *it = here, *next = NULL; it; next = it, it = film_stream(p, it->parent)) {
        const float y = top + each * ((float)rows[it - lines] + 0.5f), from = AT(it->began), to = AT(next ? next->began : it->began + it->ticks);
        box(from, y - 1.5f, fmaxf(2, to - from), 3, d->ink);
        if (it->session == p->stream.session) box(AT(now) - 2.5f, y - 5, 5, 10, d->ink);
    }
    stipple((Rectangle){roundf(AT(now)), in.y, 1, in.height}, d->soft);
    clip_end();
    if (!p->under && p->pressed && inside(in, p->x, p->y) && on_top(p, p->x, p->y))
        for (int i = 0; i < p->stream.line_n; i++)
            if (rows[i] == (int)fmaxf(0, fminf((float)n - 1, floorf((p->y - top) / each)))) {
                take_hold(p, THING(ON_LANE, i));
                p->pulls_x = p->pulls_y = SCROLLS;
            }
    if (!p->under && p->down && p->on >> 20 == ON_LANE && (int)(p->on & 0xfffff) < p->stream.line_n) {
        const game_stream *it = &lines[p->on & 0xfffff];
        p->stream.goes_to = it->session;
        p->stream.goes_at = fmax(0, fmin((double)(it->began + it->ticks), (double)((p->x - left) / wide) * (double)longest));
        say(p, LOCAL(SAYS_SESSION_AFTER), (long long)it->session, p->stream.goes_at / TICKS);
    }
#undef AT
}
