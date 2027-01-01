/*
 * A look of windows, after the desk of the Xerox Star: black on white, with a header that has the name of a window and its commands,
 * and a bar at the side by which it is scrolled. Whoever draws a card asks first whether it is a window here: p->now.windows.
 *
 * If p->now.tabs, too, they are drawn after BeOS, with what is in tabs.c. The name is on a tab then, which has the box that closes the window,
 * and the commands are in a line under it. Where a window is, and what is touched, is worked out here for both.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define LINE 1.5f                                  /* around a window */
#define SMALL 12.5f                                /* what is written in a header */
#define BETWEEN 3.0f                               /* two of its commands */

/* The pages count with a line of 1.5 at the bottom. Of a border that is thicker, the rest is counted here. */
float window_head(const play *p)
{
    if (p->now.tabs) return tabs_high(p) + tabs_border(p) * 2 + tabs_menu(p) - LINE;
    return p->upright ? 32 : 24;
}

float window_sides(const play *p) { return p->now.tabs ? tabs_border(p) * 2 : LINE * 2; }

/* ---- where they are ---- */

/* The help is the same window on every page. */
static screen page_of(const play *p, window_name which) { return which == WINDOW_HELP ? SCREEN_DESKTOP : p->a.screen; }
static shift *shift_of(play *p, window_name which) { return &p->shifts[p->user][p->upright][page_of(p, which)][which]; }

static float within(float least, float x, float most) { return x < least ? least : x > most ? most : x; }

/* So much of its header stays on the desk that somebody can take it again. */
Rectangle window_where(const play *p, window_name which, Rectangle r)
{
    const shift *at = &p->shifts[p->user][p->upright][page_of(p, which)][which];
    const float some = 64, top = !p->upright || p->a.screen == SCREEN_DESKTOP ? desk_strip(p) : bar_height(p);
    if (which == WINDOW_NONE || (!at->x && !at->y && !at->wide && !at->high) || p->away <= 0) return r;
    if (p->now.tabs) {
        r.width = fmaxf(fminf(r.width, 150), r.width + at->wide * p->away);
        r.height = fmaxf(fminf(r.height, window_head(p) + 40), r.height + at->high * p->away);
    }
    r.x = within(some - r.width, r.x + at->x * p->away, p->w - some);
    /* What goes up and down with a finger can be out of sight. */
    r.y = p->slides && p->upright ? r.y + within(-p->h, at->y * p->away, p->h) : within(top, r.y + at->y * p->away, p->keys_top - window_head(p) - 4);
    return r;
}

/* In whole pixels, so that nothing in it moves against the rest */
static float whole(const play *p, float x) { return roundf(x * p->zoom) / p->zoom; }

/* A tab is at the left, until somebody slides it, so that those of several windows can be read that lie on each other. */
static float tab_from(const play *p, window_name which, float wide)
{
    if (which == WINDOW_NONE) return 0;
    return within(0, p->shifts[p->user][p->upright][page_of(p, which)][which].slide, fmaxf(0, wide - p->tabs[which]));
}

/* What somebody takes it by: its header, or its tab */
static Rectangle handle_of(const play *p, window_name which, Rectangle r)
{
    if (!p->now.tabs) return (Rectangle){r.x, r.y, r.width, window_head(p)};
    return (Rectangle){r.x + tab_from(p, which, r.width), r.y, p->tabs[which] > 0 ? fminf(r.width, p->tabs[which]) : r.width, tabs_high(p)};
}

/* or, if it has a border, anywhere there, and at one corner to make it larger */
static bool on_border(const play *p, Rectangle r, float x, float y)
{
    const float wide = tabs_border(p), top = r.y + tabs_high(p);
    return p->now.tabs && inside((Rectangle){r.x, top, r.width, r.y + r.height - top}, x, y) && !inside((Rectangle){r.x + wide, top + wide, r.width - wide * 2, r.y + r.height - top - wide * 2}, x, y);
}
static bool on_corner(const play *p, Rectangle r, float x, float y)
{
    return p->now.tabs && !p->upright && on_border(p, r, x, y) && x >= r.x + r.width - 17 && y >= r.y + r.height - 17;
}

void windows_drag(play *p)
{
    if (p->down && p->on >> 20 == ON_CORNER && (p->on & 0xfffff) < WINDOWS) {
        shift *at = shift_of(p, (window_name)(p->on & 0xfffff));
        p->pulls_x = p->pulls_y = SCROLLS;
        at->wide = whole(p, p->took_x + p->x - p->start_x);
        at->high = whole(p, p->took_y + p->y - p->start_y);
        return;
    }
    if (!p->down || p->on >> 20 != ON_WINDOW) {
        p->loose = false;
        return;
    }
    p->rested += p->dt;
    if (!p->loose) {
        const float far = hypotf(p->x - p->start_x, p->y - p->start_y);
        if (p->held && p->moved) p->on = 0;        /* it was too fast for that, so it scrolls */
        if (p->held ? p->moved || p->rested < 0.3f : far <= (p->finger ? 8 : 3)) return;
        p->loose = true;
        p->pulls_x = p->pulls_y = SCROLLS;         /* and nothing else goes along with it */
    }
    {
        shift *at = shift_of(p, (window_name)(p->on & 0xfffff));
        if (p->slides_tab) {
            at->slide = whole(p, p->took_x + p->x - p->start_x);
            return;
        }
        at->x = whole(p, p->took_x + p->x - p->start_x);
        at->y = whole(p, p->took_y + p->y - p->start_y);
    }
}

void windows_begin(play *p)
{
    memcpy(p->lay, p->lies, sizeof p->lay);
    p->lay_n = p->lies_n;
    p->lies_n = 0;
    p->desk = p->now.windows;
    p->away = 1;
    p->slides = p->by_title = false;
    window_end(p);
}

/* The one that was taken last is on top, and those that nobody has taken yet are as they were drawn. */
void windows_show(play *p)
{
    int layers[WINDOWS + 1], n = 0;
    if (!p->desk) return;
    for (int i = 1; i < p->lies_n; i++) {
        const lying it = p->lies[i];
        int k = i;
        for (; k > 0 && p->lies[k - 1].top > it.top; k--) p->lies[k] = p->lies[k - 1];
        p->lies[k] = it;
    }
    layers[n++] = WINDOW_NONE;
    for (int i = 0; i < p->lies_n; i++) {
        layers[n++] = p->lies[i].which;
        p->lies[i].tab = p->now.tabs ? p->tabs[p->lies[i].which] : 0;
        p->lies[i].from = p->now.tabs ? tab_from(p, p->lies[i].which, p->lies[i].r.width) : 0;
    }
    layers[n++] = ABOVE;
    paint_layers(layers, n);
    /* In front is the one that was taken last, or else the one that is written in, or else the first of the page. */
    p->front = p->lies_n && p->lies[p->lies_n - 1].top ? p->lies[p->lies_n - 1].which : p->writes ? p->writes : p->lies_n ? p->lies[0].which : WINDOW_NONE;
    p->writes = WINDOW_NONE;
}

void windows_back(play *p, screen on) { memset(p->shifts[p->user][p->upright][on], 0, sizeof p->shifts[p->user][p->upright][on]); }

void window_end(play *p)
{
    p->drawing = p->opened = WINDOW_NONE;
    if (p->desk) paint_layer(WINDOW_NONE);
}

void window_above(play *p)
{
    p->drawing = ABOVE;
    p->opened = WINDOW_NONE;
    if (p->desk) paint_layer(ABOVE);
}

void window_to_front(play *p, window_name which) { shift_of(p, which)->top = ++p->tops; }

bool window_is_moved(const play *p, window_name which)
{
    const shift *at = &p->shifts[p->user][p->upright][page_of(p, which)][which];
    return at->x != 0 || at->y != 0 || at->wide != 0 || at->high != 0;
}

/* Somebody takes it by its title: then it is on top. So is one that is touched anywhere else, once something on this page isn't any more
 * where it was. Until then what lies on what is as the page has it, and the help is on all of that. */
static void take(play *p, window_name which, Rectangle r, Rectangle home)
{
    const Rectangle head = handle_of(p, which, r);
    const uint32_t thing = THING(ON_WINDOW, which);
    const bool on_it = p->pressed && !p->under && inside(r, p->x, p->y) && on_top(p, p->x, p->y), by_corner = on_it && on_corner(p, r, p->x, p->y);
    const bool by_border = on_it && !by_corner && on_border(p, r, p->x, p->y), by_title = by_border || (on_it && inside(head, p->x, p->y));
    bool moved = false;
    if (hover(p, head)) p->by_title = true;
    if (by_corner) {
        window_to_front(p, which);
        take_hold(p, THING(ON_CORNER, which));
        p->took_x = shift_of(p, which)->wide;
        p->took_y = shift_of(p, which)->high;
        return;
    }
    if (by_border) take_hold(p, thing);
    for (int i = 0; on_it && i < WINDOWS; i++) moved = moved || (i != WINDOW_HELP && window_is_moved(p, (window_name)i));
    if (by_title || (on_it && (moved || p->now.tabs))) window_to_front(p, which);
    if (by_title) {
        p->slides_tab = p->now.tabs && p->in->shift;
        p->took_x = p->slides_tab ? head.x - r.x : r.x - home.x;
        p->took_y = r.y - home.y;
        p->rested = 0;
        p->loose = false;
        p->held = p->slides && p->finger;
    }
    /* Twice, and it is back. */
    if (tap(p, thing, head) && twice(p, thing)) *shift_of(p, which) = (shift){.top = p->tops};
}

/* A command under a tab. True if somebody wants it. */
static float item_width(const play *p, const char *label) { return type_width(FACE_LABEL, SMALL, label, -1) + (p->upright ? 18 : 14); }
static bool item(play *p, float x, const window *w, uint32_t thing, const char *label)
{
    const Rectangle r = {x, w->head.y, item_width(p, label), w->head.height};
    const bool pressed = tap(p, thing, r);
    tabs_item(p, r, held(p, thing) || hover(p, r));
    type_draw(FACE_LABEL, SMALL, label, -1, x + (r.width - type_width(FACE_LABEL, SMALL, label, -1)) / 2, r.y + (r.height + type_cap(FACE_LABEL, SMALL)) / 2, p->now.ink);
    return pressed;
}

static Rectangle next_plate(const play *p, window *w, float width)
{
    const float head = w->head.height, h = head - (w->tabs ? 5 : 7);
    const Rectangle r = {w->right - width, w->head.y + (head - h) / 2, width, h};
    w->right -= width + w->between;
    return r;
}

/* On a Star it is the first of a header's commands, at the left. Here these are at the right, and so it is the last. */
static void question_mark(play *p, window *w)
{
    const dress *d = &p->now;
    const uint32_t thing = THING(ON_HELP, w->which);
    if (w->tabs) {
        w->right -= item_width(p, LOCAL(COMMAND_HELP));
        if (item(p, w->right, w, thing, LOCAL(COMMAND_HELP))) help_for(p, w->which, w->all);
        return;
    }
    const Rectangle r = next_plate(p, w, p->upright ? 25 : 17), at = {r.x - 1, w->head.y, w->head.x + w->head.width - r.x + 1, w->head.height};
    const bool on = held(p, thing);
    plate(r, on ? d->soft : hover(p, at) ? mixed(d->paper, d->ink, 0.16f) : d->paper);
    type_draw(FACE_LABEL, SMALL, "?", -1, r.x + (r.width - type_width(FACE_LABEL, SMALL, "?", -1)) / 2, r.y + (r.height + type_cap(FACE_LABEL, SMALL)) / 2, on ? d->paper : d->ink);
    if (tap(p, thing, at)) help_for(p, w->which, w->head);
}

/* Its tab is drawn with its name, in window_title(). */
static window open_under_tab(play *p, window_name which, Rectangle r)
{
    /* What is set in a window is on grey, and what is written or shown is on paper. */
    const Color ground = which == WINDOW_PROPERTIES || which == WINDOW_FILTER ? mixed(p->now.paper, p->now.ink, 0.153f) : p->now.paper;
    const Rectangle in = tabs_window(p, r, ground, which != WINDOW_NONE && !p->upright);
    const float menu = which == WINDOW_NONE ? 0 : tabs_menu(p);
    window w = {{in.x, in.y + menu, in.width, in.height - menu}, {in.x, in.y, in.width, menu}, in.x + in.width - 3, 3, r.width < 480, which,
                true, which == WINDOW_NONE ? !p->behind : which == p->front, false, false, in.x + 3, r, 0};
    if (which == WINDOW_NONE) return w;
    tabs_bar(p, w.head);
    if (which != WINDOW_HELP) question_mark(p, &w);
    return w;
}

window window_open(play *p, window_name which, Rectangle r)
{
    const dress *d = &p->now;
    const float head = window_head(p);
    window w;
    p->opened = which;
    if (which != WINDOW_NONE) {
        const Rectangle home = r;
        bool again = false;
        if (p->drawing != ABOVE) {
            p->drawing = which;
            if (p->desk) paint_layer(which);
        }
        r = window_where(p, which, home);
        take(p, which, r, home);
        for (int i = 0; i < p->lies_n; i++) again = again || p->lies[i].which == which;
        if (p->drawing != ABOVE && !again) p->lies[p->lies_n++] = (lying){which, r, shift_of(p, which)->top, 0, 0};
        if (p->loose && p->on == THING(ON_WINDOW, which) && !d->tabs) box(r.x + 5, r.y + 5, r.width, r.height, Fade(d->ink, 0.35f));
    }
    if (d->tabs) return open_under_tab(p, which, r);
    w = (window){{r.x + LINE, r.y + head, r.width - LINE * 2, r.height - head - LINE}, {r.x, r.y, r.width, head}, r.x + r.width - 5, BETWEEN, r.width < 480, which,
                 false, false, false, false, 0, r, 0};
    box(r.x, r.y, r.width, r.height, d->ink);
    box(w.in.x, w.in.y, w.in.width, w.in.height, d->paper);
    /* what is left of the desk in the corners of the header */
    for (int side = 0; side < 2; side++) {
        const Rectangle corner = {side ? r.x + r.width - 4 : r.x + 1, r.y + 2, 3, head - 4};
        stipple(corner, d->paper);
    }
    if (which != WINDOW_NONE && which != WINDOW_HELP) question_mark(p, &w);
    return w;
}

/* In a narrow window there is less around its name, and the key isn't beside it. */
static float beside_command(const play *p, const window *w) { return p->upright ? 9 : w->narrow ? 5 : 7; }
static float key_of_command(const play *p, const window *w, const char *with) { return with && !p->upright && !w->narrow ? type_width(FACE_TEXT, 12, with, -1) + 6 : 0; }
float window_command_width(const play *p, const window *w, const char *label, const char *with)
{
    if (w->tabs) return item_width(p, label);
    return type_width(FACE_LABEL, SMALL, label, -1) + key_of_command(p, w, with) + beside_command(p, w) * 2 + BETWEEN;
}

bool window_command(play *p, window *w, uint32_t thing, const char *label, const char *with)
{
    const dress *d = &p->now;
    if (w->tabs) {
        const float x = w->left;
        help_check(p, w->which, label, with);
        w->left += item_width(p, label);
        return item(p, x, w, thing, label);
    }
    const float side = beside_command(p, w), beside = key_of_command(p, w, with);
    const Rectangle r = next_plate(p, w, window_command_width(p, w, label, with) - BETWEEN);
    const Rectangle at = {r.x - 1, w->head.y, r.width + 2, w->head.height};
    const bool pressed = tap(p, thing, at), on = held(p, thing);
    const float base = r.y + (r.height + type_cap(FACE_LABEL, SMALL)) / 2;
    const Color ink = on ? d->paper : d->ink;
    float x;
    help_check(p, w->which, label, with);
    plate(r, on ? d->soft : hover(p, at) ? mixed(d->paper, d->ink, 0.16f) : d->paper);
    x = type_draw(FACE_LABEL, SMALL, label, -1, r.x + side, base, ink);
    if (beside > 0) type_draw(FACE_TEXT, 12, with, -1, x + 6, base, on ? d->paper : d->soft);
    return pressed;
}

bool window_closes(play *p, window *w, uint32_t thing, bool by_key)
{
    const char *with = by_key ? LOCAL(KEY_ESC) : NULL;
    if (!w->tabs) return window_command(p, w, thing, LOCAL(COMMAND_CLOSE), with);
    help_check(p, w->which, LOCAL(COMMAND_CLOSE), with);
    w->closes = true;
    w->closer = thing;
    return tap(p, thing, tabs_close(p, handle_of(p, w->which, w->all)));
}

void window_close(play *p, window *w)
{
    if (window_closes(p, w, THING(ON_AWAY, 30), true)) p->closes = true;
}

/* A place for something small, such as whether a question has been answered. `here` is the one that somebody is at. */
Rectangle window_place(play *p, window *w, uint32_t thing, float width, bool here, bool *pressed)
{
    const dress *d = &p->now;
    const Rectangle r = next_plate(p, w, width), at = {r.x - 1, w->head.y, r.width + 2, w->head.height};
    *pressed = tap(p, thing, at);
    if (w->tabs) tabs_button(p, r, true, here, false);
    else plate(r, here ? d->paper : hover(p, at) ? mixed(d->paper, d->ink, 0.30f) : mixed(d->paper, d->ink, 0.44f));
    return r;
}

float window_room(const window *w, const char *title)
{
    if (w->tabs) return w->right - w->left;
    return w->right - w->head.x - 13 - type_width(FACE_LABEL, SMALL, title, -1) - 26;
}
bool window_has_room(const window *w, const char *title) { return window_room(w, title) >= 0; }

/* A letter is of whole dots, so it can be larger than the rest is. */
float window_least(const play *p, const char *title)
{
    if (p->now.tabs) return type_width(FACE_BOLD, 14, title, -1) + 20 + tabs_high(p) - 3;
    return type_width(FACE_LABEL, SMALL, title, -1) + 65;
}

/* As wide as the name, with the box at the left that closes the window */
static void name_on_tab(play *p, const window *w, const char *title)
{
    const bool zooms = w->which != WINDOW_NONE && w->which != WINDOW_HELP && !p->upright;
    const float em = 14, side = 10, close = w->closes ? tabs_high(p) - 1 : 0, zoom = zooms ? tabs_high(p) - 3 : 0;
    const float wide = fminf(w->all.width, type_width(FACE_BOLD, em, title, -1) + side * 2 + close + zoom);
    const uint32_t thing = THING(ON_CORNER, WINDOWS + (uint32_t)w->which);
    shift *at = shift_of(p, w->which);
    Rectangle r = {w->all.x, w->all.y, wide, tabs_high(p)};
    p->tabs[w->which] = wide;
    r.x += tab_from(p, w->which, w->all.width);
    tabs_tab(p, r, w->front, (tab_boxes){w->closes, zooms, held(p, w->closer), held(p, thing)});
    if (zooms && tap(p, thing, tabs_zoom(p, r))) {
        /* as large as the page, and back */
        const place_of_window was = {at->x, at->y, at->wide, at->high};
        const Rectangle all = page_room(p), home = {w->all.x - at->x, w->all.y - at->y, w->all.width - at->wide, w->all.height - at->high};
        const place_of_window to = at->zoomed ? at->before : (place_of_window){all.x - home.x, all.y - home.y, all.width - home.width, all.height - home.height};
        at->x = to.x;
        at->y = to.y;
        at->wide = to.wide;
        at->high = to.high;
        at->before = was;
        at->zoomed = !at->zoomed;
    }
    if (w->mute) return;
    draw_name(FACE_BOLD, em, title, r.x + side + close, r.y + (r.height + type_cap(FACE_BOLD, em)) / 2 + 0.5f, r.width - side * 2 - close - zoom + 2, tabs_writing(p, w->front), tabs_writing(p, w->front));
}

void window_title(play *p, const window *w, const char *title)
{
    const dress *d = &p->now;
    const float head = w->head.height, h = head - 7, x = w->head.x + 7, room = w->right - x - 6;
    const float wide = type_width(FACE_LABEL, SMALL, title, -1);
    const bool sign = room >= wide + 27 || room > 90;                  /* Where there is hardly any room, the name needs it more. */
    const float before = sign ? 20 : 7;
    const Rectangle r = {x, w->head.y + (head - h) / 2, fminf(room, wide + before + 7), h};
    if (w->tabs) {
        name_on_tab(p, w, title);
        return;
    }
    if (room < 30) return;
    plate(r, d->paper);
    if (sign) small_document(r.x + 5, r.y + (h - 13) / 2, d->ink, d->paper);
    draw_name(FACE_LABEL, SMALL, title, r.x + before, r.y + (r.height + type_cap(FACE_LABEL, SMALL)) / 2, r.width - before - 6, d->ink, d->ink);
}

/* An arrow of dots: up, down, left or right */
static void arrow(float x, float y, int way, Color c)
{
    for (int i = 0; i < 4; i++) {
        const float n = (float)i, wide = n * 2 + 1;
        if (way == 0) box(x - n - 0.5f, y - 3.5f + n, wide, 1, c);
        else if (way == 1) box(x - n - 0.5f, y + 3.5f - n - 1, wide, 1, c);
        else if (way == 2) box(x - 3.5f + n, y - n - 0.5f, 1, wide, c);
        else box(x + 3.5f - n - 1, y - n - 0.5f, 1, wide, c);
    }
    if (way == 0) box(x - 0.5f, y, 1, 4.5f, c);
    else if (way == 1) box(x - 0.5f, y - 4.5f, 1, 4.5f, c);
    else if (way == 2) box(x, y - 0.5f, 4.5f, 1, c);
    else box(x - 4.5f, y - 0.5f, 4.5f, 1, c);
}

Rectangle window_scroll(play *p, scroll_name which, Rectangle in, bool sideways)
{
    const dress *d = &p->now;
    const float wide = p->upright ? 16 : d->tabs ? 14 : 13, end = d->tabs ? wide : wide + 3;
    scroll *s = &p->scrolls[which];
    const Rectangle bar = sideways ? (Rectangle){in.x, in.y + in.height - wide, in.width, wide} : (Rectangle){in.x + in.width - wide, in.y, wide, in.height};
    const float all = sideways ? bar.width : bar.height, track = all - end * 2, room = all;
    const uint32_t thing = THING(ON_SCROLL, (uint32_t)which * 4);
    const Color ink = s->most > 0 ? d->ink : mixed(d->ink, d->paper, 0.55f);
    if (d->tabs) tabs_trough(p, bar, s->most > 0);
    else box(bar.x, bar.y, sideways ? bar.width : 1, sideways ? 1 : bar.height, d->ink);
    for (int k = 0; k < 2; k++) {
        const float from = k ? all - end : 0;
        const Rectangle r = sideways ? (Rectangle){bar.x + from, bar.y, end, wide} : (Rectangle){bar.x, bar.y + from, wide, end};
        if (d->tabs) tabs_arrow(p, r, sideways ? 2 + k : k, s->most > 0, held(p, thing + (uint32_t)k));
        else {
            if (sideways) box(k ? r.x : r.x + r.width - 1, r.y, 1, r.height, d->ink);
            else box(r.x, k ? r.y : r.y + r.height - 1, r.width, 1, d->ink);
            if (held(p, thing + (uint32_t)k)) box(r.x + 1, r.y + 1, r.width - 1, r.height - 1, mixed(d->paper, d->ink, 0.3f));
            arrow(r.x + r.width / 2 + 0.5f, r.y + r.height / 2, sideways ? 2 + k : k, ink);
        }
        if (tap(p, thing + (uint32_t)k, r) && s->most > 0) {
            s->to = fmaxf(0, fminf(s->most, (s->goes ? s->to : s->at) + (k ? 1 : -1) * (s->each > 0 ? s->each : fminf(72, room * 0.6f))));
            s->goes = true;
            s->speed = 0;
        }
    }
    if (s->most > 0 && track > 24) {
        const float size = fmaxf(14, track * room / (room + s->most)), at = end + (track - size) * (s->at / s->most);
        const Rectangle place = sideways ? (Rectangle){bar.x + end, bar.y, track, wide} : (Rectangle){bar.x, bar.y + end, wide, track};
        const Rectangle thumb = sideways ? (Rectangle){bar.x + at, bar.y, size, wide} : (Rectangle){bar.x, bar.y + at, wide, size};
        if (d->tabs) tabs_thumb(p, thumb, sideways);
        else {
            stipple((Rectangle){place.x + (sideways ? 0 : 1), place.y + (sideways ? 1 : 0), place.width - (sideways ? 0 : 1), place.height - (sideways ? 1 : 0)}, mixed(d->ink, d->paper, 0.45f));
            box(thumb.x, thumb.y, thumb.width, thumb.height, d->ink);
            box(thumb.x + 1, thumb.y + 1, thumb.width - (sideways ? 2 : 1), thumb.height - (sideways ? 1 : 2), d->paper);
        }
        if (!p->under && p->pressed && inside(place, p->x, p->y) && on_top(p, p->x, p->y)) take_hold(p, thing + 2);
        if (!p->under && p->down && p->on == thing + 2) {
            /* Whoever takes hold of the bar has the middle of the thumb there. */
            const float finger = (sideways ? p->x - bar.x : p->y - bar.y) - end - size / 2;
            s->at = fmaxf(0, fminf(1, finger / fmaxf(1, track - size))) * s->most;
            s->goes = false;
            s->speed = 0;
        }
    }
    if (sideways) in.height -= wide;
    else in.width -= wide;
    return in;
}

/* A button on the paper of a window: an outline, or filled if it is the one to press */
bool window_button(play *p, uint32_t thing, Rectangle r, const char *label, const char *with, bool strong)
{
    const dress *d = &p->now;
    const bool pressed = tap(p, thing, r), on = held(p, thing) != strong;
    const Color ground = on ? d->ink : hover(p, r) ? mixed(d->paper, d->ink, 0.12f) : d->paper, writing = on ? d->paper : d->ink;
    const float em = 14, base = r.y + (r.height + type_cap(FACE_LABEL, em)) / 2, wide = type_width(FACE_LABEL, em, label, -1);
    const float extra = with && !p->upright && !d->tabs ? type_width(FACE_TEXT, 13, with, -1) + 8 : 0;
    float x = r.x + (r.width - wide - extra) / 2;
    help_check(p, p->opened, label, with);
    if (d->tabs) {
        tabs_button(p, r, true, held(p, thing), strong);
        type_draw(FACE_LABEL, em, label, -1, x, base, held(p, thing) ? d->paper : d->ink);
        return pressed;
    }
    plate(r, d->ink);
    plate((Rectangle){r.x + 1, r.y + 1, r.width - 2, r.height - 2}, ground);
    x = type_draw(FACE_LABEL, em, label, -1, x, base, writing);
    if (extra > 0) type_draw(FACE_TEXT, 13, with, -1, x + 8, base, mixed(writing, ground, 0.2f));
    return pressed;
}

/* ---- undo and redo ---- */

int draw_thumb(play *p, uint32_t thing, Rectangle r, int step, int steps, bool done)
{
    const dress *d = &p->now;
    const float wide = 11, left = r.x + wide / 2, room = r.width - wide;
    const Rectangle track = {r.x, r.y + r.height / 2 - 4, r.width, 8}, reach = {r.x - 4, r.y, r.width + 8, r.height};
    int to = -1;
    if (room < 24) return to;
    if (d->tabs) tabs_trough(p, track, steps > 0);
    else {
        box(track.x, track.y, track.width, track.height, steps ? d->ink : d->faint);
        box(track.x + 1, track.y + 1, track.width - 2, track.height - 2, d->paper);
    }
    if (!steps) return to;
    {
        const float at = left + room * (float)step / (float)steps;
        const bool on = p->down && p->on == thing;
        if (d->tabs) {
            if (room / (float)steps >= 5)
                for (int i = 0; i <= steps; i++) box(left + room * (float)i / (float)steps - 0.5f, track.y + track.height + 2, 1, 3, d->faint);
            tabs_button(p, (Rectangle){at - wide / 2, r.y + 4, wide, r.height - 8}, true, false, false);
        } else {
            if (done) stipple((Rectangle){track.x + 1, track.y + 1, at - track.x - 1, track.height - 2}, d->ink);
            if (room / (float)steps >= 5)
                for (int i = 0; i <= steps; i++) box(left + room * (float)i / (float)steps - 0.5f, track.y, 1, track.height, d->ink);
            box(at - wide / 2, r.y + 4, wide, r.height - 8, d->ink);
            box(at - wide / 2 + 1, r.y + 5, wide - 2, r.height - 10, on ? mixed(d->paper, d->ink, 0.3f) : d->paper);
        }
        if (!p->under && p->pressed && inside(reach, p->x, p->y) && on_top(p, p->x, p->y)) take_hold(p, thing);
        if (!p->under && p->down && p->on == thing) {
            const int there = (int)lroundf(fmaxf(0, fminf(1, (p->x - left) / room)) * (float)steps);
            p->pulls_x = p->pulls_y = SCROLLS;     /* nothing scrolls meanwhile */
            if (there != step) to = there;
        }
    }
    return to;
}

int draw_steps_back(play *p, uint32_t which, Rectangle r, int step, int steps)
{
    const char *const ends[2] = {LOCAL(COMMAND_UNDO), LOCAL(COMMAND_REDO)};
    const dress *d = &p->now;
    const uint32_t thing = THING(ON_STEPS, which * 4);
    const float side = 7, wide = fmaxf(type_width(FACE_LABEL, SMALL, ends[0], -1), type_width(FACE_LABEL, SMALL, ends[1], -1)) + side * 2;
    int to = -1, there;
    for (int k = 0; k < 2; k++) {
        const bool can = k ? step < steps : step > 0, on = can && held(p, thing + (uint32_t)k);
        const Rectangle at = {k ? r.x + r.width - wide - 5 : r.x + 5, r.y + 3, wide, r.height - 6};
        const Color line = can ? d->ink : d->faint;
        if (d->tabs) tabs_button(p, at, can, on, false);
        else {
            plate(at, line);
            plate((Rectangle){at.x + 1, at.y + 1, at.width - 2, at.height - 2}, on ? d->ink : can && hover(p, at) ? mixed(d->paper, d->ink, 0.16f) : d->paper);
        }
        type_draw(FACE_LABEL, SMALL, ends[k], -1, at.x + (wide - type_width(FACE_LABEL, SMALL, ends[k], -1)) / 2, at.y + (at.height + type_cap(FACE_LABEL, SMALL)) / 2, on ? d->paper : can ? d->ink : d->soft);
        if (tap(p, thing + (uint32_t)k, (Rectangle){at.x, r.y, at.width, r.height}) && can) to = step + (k ? 1 : -1);
    }
    /* what has been done is behind the thumb, and what can be done again is before it */
    there = draw_thumb(p, thing + 2, (Rectangle){r.x + wide + 14, r.y, r.width - wide * 2 - 28, r.height}, step, steps, true);
    if (there >= 0) to = there;
    if (!p->under && p->down && p->on == thing + 2) say(p, LOCAL(SAYS_STEP), (long long)(there >= 0 ? there : step), (long long)steps);
    return to;
}

/* ---- the desk ---- */

/* On a phone it is as high as two lines, since there is room for half as much in one. */
float desk_strip(const play *p) { return p->upright ? 37 : p->now.tabs ? 0 : 23; }

/* A name that is only a little too long is set closer, and not smaller. That of a document is on its sheet, word below word. */
#define NAME (SIGN_SIZE - 6.5f)
#define SHEET 52.0f                                /* so wide is that, between its edges, */
#define SOFT "\u00ad"                              /* A word can go on in the next line where it has this: a soft hyphen. */
enum { TITLE = 3, LETTERS = 84 };                  /* and so many lines have room on it */

/* A line with some more of the name behind it, without the soft hyphens. A word that goes on after it gets a hyphen. */
static void with_word(char to[LETTERS], const char *line, const char *word, int n, bool goes_on)
{
    int k = snprintf(to, LETTERS, "%s%s", line, line[0] ? " " : "");
    for (int i = 0; i < n && k < LETTERS - 2; i++) {
        if (!strncmp(word + i, SOFT, sizeof SOFT - 1)) i += (int)sizeof SOFT - 2;
        else to[k++] = word[i];
    }
    if (goes_on) to[k++] = '-';
    to[k] = 0;
}

/* What fits into each line, at this size. Returns how many there are. */
static int title_lines(const char *name, float em, char lines[TITLE][LETTERS])
{
    int n = 1;
    lines[0][0] = 0;
    while (*name) {
        const int word = (int)strcspn(name, " ");
        int takes = word;
        char with[LETTERS];
        for (with_word(with, lines[n - 1], name, takes, false); n < TITLE && takes && type_width(FACE_LABEL, em, with, -1) > SHEET;) {
            do takes--;
            while (takes > 0 && strncmp(name + takes, SOFT, sizeof SOFT - 1));
            with_word(with, lines[n - 1], name, takes, true);
        }
        if (!takes && lines[n - 1][0]) {           /* Nothing of the word fits behind the others, */
            lines[n++][0] = 0;
            continue;
        }
        if (!takes) with_word(with, "", name, takes = word, false);        /* and not into a line of its own. */
        snprintf(lines[n - 1], LETTERS, "%s", with);
        name += takes;
        if (takes < word) {
            name += sizeof SOFT - 1;
            lines[n++][0] = 0;
        } else if (*name) name++;
    }
    return n;
}

float name_fit(sign s, const char *name)
{
    char lines[TITLE][LETTERS];
    float em = 13;
    type_tight(true);
    if (s == SIGN_DOCUMENT) {
        /* In each size other words are in a line. */
        for (int i = title_lines(name, em, lines) - 1; i >= 0 && em > 8;) {
            if (type_width(FACE_LABEL, em, lines[i], -1) <= SHEET + 1) i--;
            else i = title_lines(name, em -= 0.5f, lines) - 1;
        }
    } else em = title_fit(FACE_LABEL, em, name, NAME);
    type_tight(false);
    return em;
}

/* A thing on the desk. One that is open isn't there, but for its place; one that is chosen is black. */
bool draw_icon(play *p, uint32_t thing, sign s, const char *name, float em, float x, float y, bool open, bool chosen)
{
    const dress *d = &p->now;
    const Rectangle r = {x, y, SIGN_SIZE, SIGN_SIZE};
    const bool black = chosen || held(p, thing);
    const Color paper = black ? d->ink : d->paper, ink = black ? d->paper : d->ink, writing = open && !black ? d->soft : ink;
    char lines[TITLE][LETTERS];
    draw_sign(s, x, y, SIGN_SIZE, open && !black ? d->paper : ink, paper);
    if (black) draw_sign(s, x, y, SIGN_SIZE, Fade(d->paper, 0.9f), BLANK);
    else if (hover(p, r) && !open) box(x + 5, y + 57, SIGN_SIZE - 10, 1.5f, d->ink);
    if (s == SIGN_DOCUMENT) {
        /* The lines are as close as the letters are small, and all of them are below the corner. In a small window some may still be too long. */
        const float cap = type_cap(FACE_LABEL, em);
        type_tight(true);
        for (int n = title_lines(name, em, lines), i = 0; i < n; i++)
            draw_name(FACE_LABEL, em, lines[i], x + 6, y + 53 - fminf(cap * 1.45f, n > 1 ? (45 - cap) / (float)(n - 1) : 0) * (float)(n - 1 - i), SHEET + 1, writing, writing);
    } else {
        const bool tight = type_width(FACE_LABEL, em, name, -1) > NAME - 3;
        type_tight(tight);
        draw_name(FACE_LABEL, em, name, x + (tight ? 3.5f : 6), y + 53, NAME + 0.5f, writing, writing);
    }
    type_tight(false);
    return tap(p, thing, r);
}

/* ---- pictures ---- */

float picture_height(const play *p, int which, float width)
{
    const Texture2D *t = &p->pictures[which].t;
    return t->id ? width * (float)t->height / (float)t->width : 0;
}

/* In a window of its own, and in its colours */
void draw_picture(play *p, Rectangle r, int which)
{
    const window w = window_open(p, WINDOW_PICTURE, r);
    const Texture2D *t = &p->pictures[which].t;
    window_title(p, &w, p->pictures[which].name);
    if (!p->draw || !t->id) return;
    if (w.tabs) {
        /* Its window can have any shape there, and then all of it is in the middle. */
        const float size = fminf(w.in.width / (float)t->width, w.in.height / (float)t->height), wide = (float)t->width * size, high = (float)t->height * size;
        box(w.in.x, w.in.y, w.in.width, w.in.height, mixed(p->now.paper, p->now.ink, 0.153f));
        paint_picture(*t, (Rectangle){0, 0, (float)t->width, (float)t->height}, (Rectangle){w.in.x + (w.in.width - wide) / 2, w.in.y + (w.in.height - high) / 2, wide, high}, WHITE);
        return;
    }
    /* As much of it as there is room for, from its middle */
    {
        const float shape = w.in.width / w.in.height, own = (float)t->width / (float)t->height;
        const float wide = own > shape ? (float)t->height * shape : (float)t->width, high = own > shape ? (float)t->height : (float)t->width / shape;
        paint_picture(*t, (Rectangle){((float)t->width - wide) / 2, ((float)t->height - high) / 2, wide, high}, w.in, WHITE);
    }
}

int picture_called(const play *p, const char *name)
{
    for (int i = 0; name && i < p->picture_count; i++)
        if (!strcmp(p->pictures[i].name, name)) return i;
    return -1;
}
