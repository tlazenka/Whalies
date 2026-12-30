/*
 * Documents one behind the other, in order of time: what the stream of the events (stream.c) and that of the notes (roll.c) have in common.
 * The scroll bar goes through them, and the one that it is at is in front.
 */
#include <math.h>

#include "raylib.h"
#include "stage.h"

/* The documents behind are a header apart, as far as there is room, and those beyond come together. */
#define CLOSER 0.72f

typedef struct { float step, full, aside; } shape;     /* from one to the next, how many of them are apart, and how far to the right each is */

static shape shape_of(const play *p, const pile *it)
{
    shape s;
    s.step = p->now.tabs ? tabs_high(p) + tabs_unit(p) * 4 : window_head(p) + 3;
    s.full = fmaxf(0, (it->area.height - it->high - (p->now.tabs ? 0 : 2)) / s.step - 1 / (1 - CLOSER));
    s.aside = fminf(9, (it->area.width - it->wide - (p->upright ? 6 : 12)) / (s.full + 1 / (1 - CLOSER)));
    return s;
}

static void leave(scroll *s)
{
    s->left.at = s->at;
    s->left.to = s->to;
    s->left.goes = s->goes;
}

void pile_go(play *p, scroll_name which, int i, int n)
{
    scroll *s = &p->scrolls[which];
    s->to = PILE_EACH * (float)(i < 0 ? 0 : i >= n ? n - 1 : i);
    s->goes = true;
    s->speed = 0;
    leave(s);
}

void pile_left(play *p, scroll_name which) { leave(&p->scrolls[which]); }
float pile_place(const play *p, scroll_name which) { return p->scrolls[which].at / PILE_EACH; }

float pile_scrolled(play *p, const pile *it, bool *by_hand)
{
    scroll *s = &p->scrolls[it->scroll];
    const float was = s->at;
    /* The bar is drawn last in a frame, so what somebody has done with that is seen now. */
    *by_hand = s->at != s->left.at || s->goes != s->left.goes || (s->goes && s->to != s->left.to);
    s->each = PILE_EACH;
    scrolled(p, it->scroll, it->area, it->area.height + PILE_EACH * (float)(it->n > 1 ? it->n - 1 : 0), false);
    *by_hand = *by_hand || (!s->goes && s->at != was && fabsf(s->at - s->to) > 0.5f);
    if (!s->goes && fabsf(s->speed) < 40 && !(p->down && (p->pulls_y == (int)it->scroll || p->on == THING(ON_SCROLL, it->scroll * 4) + 2))
        && fabsf(s->at - roundf(s->at / PILE_EACH) * PILE_EACH) > 0.4f) pile_go(p, it->scroll, (int)lroundf(s->at / PILE_EACH), it->n);
    leave(s);
    return pile_place(p, it->scroll);
}

Rectangle pile_beside(const play *p, const pile *it)
{
    const shape s = shape_of(p, it);
    const float left = it->area.x + it->wide + s.aside * (s.full + 1 / (1 - CLOSER)) + 12;
    return (Rectangle){left, it->area.y, it->area.x + it->area.width - left, it->area.height};
}

bool pile_draw(play *p, const pile *it, int *over, int *pressed)
{
    const shape s = shape_of(p, it);
    const float place = pile_place(p, it->scroll);
    const int front = (int)lroundf(place);
    char text[260];
    *over = *pressed = -1;
    /* From the one that is furthest back to the one that is just leaving to the front */
    for (int k = 13; k >= -1; k--) {
        const int i = (int)floorf(place) - k;
        const float back = place - (float)i, far = back <= 0 ? 0 : back <= s.full ? back : s.full + (1 - powf(CLOSER, back - s.full)) / (1 - CLOSER);
        const float x = it->area.x + s.aside * far, y = it->area.y + it->area.height - it->high - s.step * far + (back < 0 ? -back * (it->high + 40) : 0);
        const Rectangle at = {x, y, it->wide, it->high};
        const uint32_t thing = THING(ON_ENTRY, i);
        window w;
        bool same = true;
        if (i < 0 || i >= it->n || back <= -1) continue;
        if (tap(p, thing, at) && i != front) *pressed = i;
        if (hover(p, at) || held(p, thing)) *over = i;
        /* The one that leaves goes behind the window with the scroll bar, and isn't seen below that again. */
        clip((Rectangle){0, 0, p->w, it->area.y + it->area.height + 16 + (p->now.tabs ? tabs_high(p) : 0)});
        p->behind = i != front;
        w = window_open(p, WINDOW_NONE, at);
        p->behind = false;
        /* Its name can only be read if there is room for that above the one before it. */
        w.mute = back >= s.full + 0.8f;
        it->name(p, i, text, sizeof text);
        if (!w.mute || w.tabs) window_title(p, &w, text);
        else box(at.x + 1, at.y, at.width - 2, 1, p->now.paper);       /* so that one header can be told from the next */
        if (back < 1 || back >= s.full + 12) {     /* Of the others no more is seen than their headers. */
            clip(w.in);
            same = it->fill(p, w.in, i, i == front);
            clip_end();
        }
        clip_end();
        if (!same) return false;
    }
    return true;
}

/* Where a place is on the scroll bar, as window_scroll() has its thumb there */
float pile_on_bar(const play *p, const pile *it, Rectangle in, float place)
{
    const scroll *s = &p->scrolls[it->scroll];
    const float end = p->now.tabs ? 14 : 16, track = in.width - end * 2, size = fmaxf(14, track * in.width / (in.width + s->most));
    return in.x + end + size / 2 + (it->n > 1 ? (track - size) * place / (float)(it->n - 1) : 0);
}

void pile_time(play *p, const pile *it, Rectangle in, const char *now, const char *first, float present, const char *called)
{
    const dress *d = &p->now;
    const float base = in.y + 14, em = 13.5f, wide = type_width(FACE_BOLD, em, now, -1);
    const float x = fmaxf(in.x + 8, fminf(in.x + in.width - 8 - wide, pile_on_bar(p, it, in, pile_place(p, it->scroll)) - wide / 2));
    float left = x;
    type_draw(FACE_BOLD, em, now, -1, x, base, d->ink);
    if (present >= 0) {
        const float line = pile_on_bar(p, it, in, present), size = type_width(FACE_TEXT, em, called, -1), at = fmaxf(in.x + 8, fminf(in.x + in.width - 8 - size, line - size / 2));
        box(line - 0.75f, in.y + in.height - 26, 1.5f, 10, d->ink);
        if (at > x + wide + 10 || at + size + 5 < x) type_draw(FACE_TEXT, em, called, -1, at, base, d->soft);
        left = fminf(x, at);
    }
    if (first && in.x + 8 + type_width(FACE_TEXT, em, first, -1) + 10 < left) type_draw(FACE_TEXT, em, first, -1, in.x + 8, base, d->soft);
}
