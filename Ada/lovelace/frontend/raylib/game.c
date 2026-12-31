/*
 * The games of whoever plays, each in a window on their desktop: see play_player(). The one that somebody has touched last is in front. It goes
 * on, and has the keys. The others stand still, and so does that one while the desk shows something else, while a question is asked, and while
 * the keys go to another program.
 */
#include <math.h>

#include "raylib.h"
#include "stage.h"

#define TICKS 60.0f                                /* of a game in a second */
#define MOST 1136.0f                               /* No picture is higher than so many points. */
#define UNDER 1.5f                                 /* the line below a picture */
#define DOWN 34.0f                                 /* So far is the first window from the top, */
#define OVER 14.0f                                 /* and so far it lies on the next one, whose header is above it. */

static window_name window_of(int which) { return (window_name)(WINDOW_PLAYED + which); }

/* On a phone there is one at a time. */
bool game_open(const play *p, int which) { return p->a.screen == SCREEN_GAME && !p->plays[which].shut && (!p->upright || which == p->played); }

void game_go(play *p, int which)
{
    ada_show(&p->a, SCREEN_GAME);
    p->plays[which].shut = false;
    p->played = which;
    window_to_front(p, window_of(which));
}

bool game_shut(play *p, int which)
{
    p->plays[which].shut = true;
    for (int i = 0; i < p->plays_n; i++) {
        if (p->upright || p->plays[i].shut) continue;
        if (which == p->played) p->played = i;
        return true;
    }
    return false;
}

void games_close(play *p)
{
    for (int i = 0; i < p->plays_n; i++) {
        if (p->plays[i].of) p->plays[i].by->close(p->plays[i].of);
        p->plays[i].of = NULL;
        p->plays[i].tried = p->plays[i].shut = p->plays[i].rests = p->plays[i].sings = false;
        p->plays[i].owed = 0;
        p->plays[i].picture = (Texture2D){0};
    }
}

/* ---- where the windows are ---- */

/* Each is as large as there is room for it, from the left to the right. They are a little out of line, and lie on each other without covering
 * a header, so that it can be seen that they can be moved. */
static Rectangle place_of(const play *p, Rectangle r, int which)
{
    const float sides = window_sides(p), around = window_head(p) + UNDER;
    const bool several = p->plays_n > 1 && !p->upright;
    Rectangle at = {r.x, r.y, 0, 0};
    for (int i = several ? 0 : which; i <= which; i++) {
        const playable *g = p->plays[i].by;
        float wide, high;
        at.x += at.width ? at.width - OVER : 0;
        at.y = r.y + (several && i % 2 == 0 ? DOWN : 0);
        high = fminf(r.y + r.height - at.y - around, MOST);
        wide = fminf(high * g->broad, r.x + r.width - at.x - sides);
        high = fminf(high, wide / g->slim);
        at.width = roundf(wide) + sides;
        at.height = roundf(high) + around;
    }
    if (!several) at.x = roundf(r.x + (r.width - at.width) * (p->upright ? 0.5f : 0.36f));
    return at;
}

/* The picture in a window, which somebody may have made larger. It keeps a shape that it can have. */
static Rectangle picture_in(const playable *g, Rectangle in)
{
    const float shape = fmaxf(g->slim, fminf(g->broad, in.width / in.height)), wide = fminf(in.width, in.height * shape), high = wide / shape;
    return (Rectangle){in.x + (in.width - wide) / 2, in.y + (in.height - high) / 2, wide, high};
}

/* ---- a frame ---- */

/* A game is opened when it is seen for the first time. */
void games_picture(play *p)
{
    for (int i = 0; i < p->plays_n; i++) {
        const playable *g = p->plays[i].by;
        Rectangle r;
        if (!game_open(p, i)) continue;
        if (!p->plays[i].tried) p->plays[i].of = g->open(p->a.log);
        p->plays[i].tried = true;
        if (!p->plays[i].of || (!p->draw && p->plays[i].picture.id)) continue;             /* What is touched goes by how large it is. */
        r = window_where(p, window_of(i), place_of(p, page_room(p), i));
        r = picture_in(g, (Rectangle){0, 0, r.width - window_sides(p), r.height - window_head(p) - UNDER});
        if (g->size) g->size(p->plays[i].of, roundf(r.width * p->zoom), roundf(r.height * p->zoom));
        g->picture(p->plays[i].of, &p->plays[i].picture);
    }
}

/* What a finger does in the picture, or the mouse, it does in the game. */
static void touch(play *p, int which, Rectangle at)
{
    const uint32_t thing = THING(ON_GAME, 2 + which);
    const playable *g = p->plays[which].by;
    void *of = p->plays[which].of;
    const float wide = (float)p->plays[which].picture.width, high = (float)p->plays[which].picture.height, size = at.width / wide;
    const float x = fmaxf(0, fminf(wide, (p->x - at.x) / size)), y = fmaxf(0, fminf(high, (p->y - at.y) / size));
    if (p->under) return;
    if (p->pressed && inside(at, p->x, p->y) && on_top(p, p->x, p->y)) {
        take_hold(p, thing);
        p->pulls_x = p->pulls_y = SCROLLS;         /* Nothing scrolls. */
        if (which != p->played) window_to_front(p, window_of(which));
        p->played = which;
        if (p->plays[which].rests) g->rest(of, p->plays[which].rests = false);
        g->touch(of, 'b', x, y);
    } else if (p->on != thing) return;
    else if (p->released) g->touch(of, 'e', x, y);
    else if (p->down && (p->dx != 0 || p->dy != 0)) g->touch(of, 'm', x, y);
}

static void draw_one(play *p, int which, Rectangle r)
{
    const playable *g = p->plays[which].by;
    const Texture2D *t = &p->plays[which].picture;
    const uint32_t taken = p->tops;
    window w = window_open(p, window_of(which), r);
    if (p->tops != taken) p->played = which;       /* by its header */
    if (window_closes(p, &w, THING(ON_AWAY, 31 + which), which == p->played) && !game_shut(p, which)) p->closes = true;
    window_title(p, &w, local_of(g->name));
    box(w.in.x, w.in.y, w.in.width, w.in.height, BLACK);
    if (!p->plays[which].of) {
        type_block(FACE_TEXT, EM, LOCAL(GAME_NOT_HERE), w.in.x + 14, w.in.y + 24, w.in.width - 28, 22, 0, WHITE);
        return;
    }
    if (!t->id) return;
    r = picture_in(g, w.in);
    paint_drawn(*t, r);
    touch(p, which, r);
}

/* The first is drawn last, so it is in front as long as nobody has touched any. Upright and not, the windows lie differently, but the game that
 * somebody plays is in front when they turn the screen. */
void draw_games(play *p, Rectangle r)
{
    const shift *at = &p->shifts[p->user][p->upright][SCREEN_GAME][WINDOW_PLAYED];
    for (int i = 0; i < p->plays_n; i++)
        if (at[i].top > at[p->played].top || (i < p->played && at[i].top == at[p->played].top)) window_to_front(p, window_of(p->played));
    for (int i = p->plays_n - 1; i >= 0; i--)
        if (game_open(p, i)) draw_one(p, i, place_of(p, r, i));
    if (p->plays[p->played].of) p->writes = window_of(p->played);
}

void game_keys(play *p)
{
    const playable *g = p->plays[p->played].by;
    if (!g->key || !p->plays[p->played].of || p->plays[p->played].rests) return;
    for (const char *c = p->in->letters; *c; c++) g->key(p->plays[p->played].of, *c);
}

void games_on(play *p)
{
    const bool nobody = p->a.screen != SCREEN_GAME || p->decides || p->menu || help_covers(p) || p->in->away;
    for (int i = 0; i < p->plays_n; i++) {
        const playable *g = p->plays[i].by;
        const bool rests = nobody || i != p->played || p->plays[i].shut;
        void *of = p->plays[i].of;
        int ticks;
        if (!of) continue;
        if (rests != p->plays[i].rests) g->rest(of, p->plays[i].rests = rests);
        p->plays[i].owed = rests ? 0 : p->plays[i].owed + p->dt * TICKS;
        ticks = (int)p->plays[i].owed;
        p->plays[i].owed -= (float)ticks;
        p->plays[i].sings = g->on(of, ticks, p->a.music);
    }
}
