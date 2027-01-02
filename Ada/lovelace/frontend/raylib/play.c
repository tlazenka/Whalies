/*
 * The game on the screen (see play.h): the frame, the desktop, the line at the top, the list of the Notes, and what can be touched.
 */
#include "play.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ada_lovelace_png.h"
#include "nocturne_mid.h"
#include "notes_json.h"
#include "stage.h"
#include "x_ui_schema.h"

#define SLACK 8.0f                                 /* a finger that has gone so far does not tap */
#define HER_NAME "Ada Lovelace"

const tune ada_nocturne = {"Nocturne", "Chopin", 1832, nocturne_mid, nocturne_mid_size, {{0, 0, "right hand", false}, {1, 0, "left hand", true}}};
static const tune *const her_tunes[] = {&ada_nocturne, NULL};
static const teacher ada_lovelace = {.game = "adalove", .notes = notes_json, .tunes = her_tunes};

/* ---- touching ---- */

bool inside(Rectangle r, float x, float y) { return x >= r.x && y >= r.y && x < r.x + r.width && y < r.y + r.height; }

/* Goes by where the windows were in the last frame, as those that are still to be drawn in this one may lie on top. */
bool on_top(const play *p, float x, float y)
{
    if (p->help.above && !p->help.drawing && inside(p->help.lies, x, y)) return false;
    if (p->drawing == ABOVE || !p->desk) return true;
    for (int i = p->lay_n - 1; i >= 0; i--) {
        const lying *it = &p->lay[i];
        if (it->tab > 0 && y < it->r.y + tabs_high(p) && (x < it->r.x + it->from || x >= it->r.x + it->from + it->tab)) continue;     /* beside its tab */
        if (inside(it->r, x, y)) return (int)it->which == p->drawing;
    }
    return p->drawing == WINDOW_NONE;
}

/* So far beside a thing a finger still means it, if there is nothing where it has come down */
#define BESIDE 8.0f
bool tap(play *p, uint32_t thing, Rectangle r)
{
    const float x = fmaxf(r.x, fminf(r.x + r.width, p->x)), y = fmaxf(r.y, fminf(r.y + r.height, p->y));
    const float far = inside(r, p->x, p->y) ? 0 : fmaxf(0.01f, hypotf(p->x - x, p->y - y));
    if (p->under) return false;
    if (p->pressed && (!far || (p->finger && far < BESIDE && far < p->far)) && on_top(p, x, y)) {
        p->on = thing;                             /* in a window, what is drawn last is on top */
        p->far = far;
    }
    return p->released && p->on == thing && !p->moved && (!far || (p->finger && far < BESIDE));
}

/* Within less than half a second */
bool twice(play *p, uint32_t thing)
{
    const bool again = p->tapped == thing && p->seconds - p->tapped_at < 0.45;
    p->tapped = again ? 0 : thing;
    p->tapped_at = p->seconds;
    return again;
}

/* A finger that is on just this doesn't mean anything beside it. */
void take_hold(play *p, uint32_t thing)
{
    p->on = thing;
    p->far = 0;
}

bool tap_beside(play *p, Rectangle r)
{
    const bool beside = tap(p, THING(ON_AWAY, 9), (Rectangle){0, 0, p->w, p->h});
    if (p->pressed && inside(r, p->x, p->y)) p->on = THING(ON_AWAY, 8);
    return beside;
}

bool held(const play *p, uint32_t thing) { return p->down && p->on == thing && !p->moved; }
bool hover(const play *p, Rectangle r)
{
    return !p->under && !p->finger && !p->down && p->by != BY_FINGER && !p->mouse_rests && inside(r, p->mouse_x, p->mouse_y) && on_top(p, p->mouse_x, p->mouse_y);
}

/* At first that is where there is room for a keyboard, and not on a phone. */
bool shows_choice(const play *p) { return p->by == BY_NOTHING ? !p->upright : p->by != BY_FINGER; }
void keys_come(play *p) { p->keys_open = p->a.keys; }
bool keys_move(const play *p) { return p->keys_up > 0 && p->keys_up < 1; }

float scrolled(play *p, scroll_name which, Rectangle r, float all, bool sideways)
{
    scroll *s = &p->scrolls[which];
    const float room = sideways ? r.width : r.height;
    int *pulls = sideways ? &p->pulls_x : &p->pulls_y;
    s->most = fmaxf(0, all - room);
    if (!p->under) {
        if (p->pressed && inside(r, p->x, p->y)) s->speed = 0;
        if (p->down && p->moved && *pulls < 0 && !p->a.explorer.scrubbing && inside(r, p->start_x, p->start_y) && (p->slides || on_top(p, p->start_x, p->start_y))
            && (sideways ? fabsf(p->x - p->start_x) > SLACK : fabsf(p->y - p->start_y) > SLACK)) *pulls = (int)which;
        if (p->down && *pulls == (int)which) {
            const float d = sideways ? p->dx : p->dy;
            s->at -= d;
            s->speed = s->speed * 0.7f - d / fmaxf(p->dt, 0.001f) * 0.3f;
            s->goes = false;
        } else if (fabsf(s->speed) > 4) {
            s->at += s->speed * p->dt;
            s->speed *= expf(-4.5f * p->dt);
        }
        if (inside(r, p->mouse_x, p->mouse_y) && (sideways ? p->in->wheel_x : p->in->wheel_y) != 0 && (p->slides || on_top(p, p->mouse_x, p->mouse_y))) {
            s->at -= (sideways ? p->in->wheel_x : p->in->wheel_y) * 42;
            s->goes = false;
        }
    }
    if (s->goes) {
        s->at += (s->to - s->at) * (1 - expf(-16 * p->dt));
        if (fabsf(s->to - s->at) < 0.5f) {
            s->at = s->to;
            s->goes = false;
        }
    }
    if (s->at > s->most) s->at = s->most;
    if (s->at < 0) s->at = 0;
    return roundf(s->at * p->zoom) / p->zoom;
}

void scroll_to(play *p, scroll_name which, float from, float to, float room)
{
    scroll *s = &p->scrolls[which];
    float at = s->goes ? s->to : s->at;
    if (to > at + room) at = to - room;
    if (from < at) at = from;
    if (at == (s->goes ? s->to : s->at)) return;
    s->to = fmaxf(0, at);
    s->goes = true;
    s->speed = 0;
}

void scroll_top(play *p, scroll_name which) { p->scrolls[which] = (scroll){0}; }

bool key(const play *p, int k)
{
    for (int i = 0; i < p->in->pressed; i++)
        if (p->in->keys[i] == k) return true;
    return false;
}

static void follow_finger(play *p)
{
    const input *in = p->in;
    const contact *c = NULL;
    float x, y;
    /* While somebody is at the keys, the mouse lies somewhere and points at nothing. */
    if (in->pressed || in->letters[0]) {
        p->mouse_rests = true;
        p->by = BY_KEYS;
    }
    if (in->down || in->mouse_x != p->mouse_was_x || in->mouse_y != p->mouse_was_y) p->mouse_rests = false;
    p->mouse_was_x = in->mouse_x;
    p->mouse_was_y = in->mouse_y;
    p->pressed = p->released = false;
    p->dx = p->dy = 0;
    p->mouse_x = in->mouse_x / p->zoom;
    p->mouse_y = in->mouse_y / p->zoom;
    if (p->down) {
        for (int i = 0; i < in->down; i++)
            if (in->contacts[i].id == p->id) c = &in->contacts[i];
        if (!c) {
            p->down = false;
            p->released = true;
            return;
        }
    } else {
        for (int i = 0; i < in->down && !c; i++) {
            bool taken = false;
            for (int k = 0; k < CONTACTS; k++) taken = taken || (p->thumbs[k].on && p->thumbs[k].id == in->contacts[i].id);
            if (!taken) c = &in->contacts[i];
        }
        if (!c) return;
        p->down = p->pressed = true;
        p->moved = false;
        p->on = 0;
        p->far = BESIDE;
        p->pulls_x = p->pulls_y = -1;
        p->id = c->id;
        p->finger = c->id >= 0;
        p->x = p->start_x = c->x / p->zoom;
        p->y = p->start_y = c->y / p->zoom;
        p->by = p->finger ? BY_FINGER : BY_MOUSE;
        return;
    }
    x = c->x / p->zoom;
    y = c->y / p->zoom;
    p->dx = x - p->x;
    p->dy = y - p->y;
    p->x = x;
    p->y = y;
    if (hypotf(x - p->start_x, y - p->start_y) > SLACK) p->moved = true;
}

/* ---- things that are everywhere ---- */

float button_width(const play *p, const char *label, const char *with)
{
    if (p->now.windows) return type_width(FACE_LABEL, 14, label, -1) + 26 + (with && !p->upright ? type_width(FACE_TEXT, 13, with, -1) + 8 : 0);
    return type_width(FACE_BOLD, EM, label, -1) + 28 + (with && !p->upright ? type_width(FACE_TEXT, 13, with, -1) + 8 : 0);
}

bool button(play *p, uint32_t thing, Rectangle r, const char *label, const char *with, bool strong)
{
    if (p->now.windows) return window_button(p, thing, r, label, with, strong);
    const bool pressed = tap(p, thing, r), on = held(p, thing);
    const dress *d = &p->now;
    const Color ground = strong ? d->accent : d->paper;
    const Color writing = strong ? on_accent(d) : d->ink;
    const float y = r.y + (r.height + type_cap(FACE_BOLD, EM)) / 2, push = on ? 1.5f : 0;
    float w = type_width(FACE_BOLD, EM, label, -1), x;
    const float extra = with && !p->upright ? type_width(FACE_TEXT, 13, with, -1) + 8 : 0;
    x = r.x + (r.width - w - extra) / 2;
    if (!on) box(r.x + 1.5f, r.y + 2, r.width, r.height, Fade(BLACK, 0.22f));
    box(r.x + push, r.y + push, r.width, r.height, hover(p, r) ? mixed(ground, writing, 0.10f) : ground);
    if (!strong) {
        const Color line = d->faint;
        box(r.x + push, r.y + push, r.width, 1, line);
        box(r.x + push, r.y + push + r.height - 1, r.width, 1, line);
        box(r.x + push, r.y + push, 1, r.height, line);
        box(r.x + push + r.width - 1, r.y + push, 1, r.height, line);
    }
    x = type_draw(FACE_BOLD, EM, label, -1, x + push, y + push, writing);
    if (extra > 0) type_draw(FACE_TEXT, 13, with, -1, x + 8, y + push, mixed(writing, ground, 0.12f));
    return pressed;
}

face lettering_of(const theme *t)
{
    static const face faces[LETTERINGS] = {FACE_BOLD, FACE_GLYPHIC, FACE_BRUSH, FACE_POSTER, FACE_REGENCY, FACE_HIGHWAY, FACE_STADIUM, FACE_LABEL};
    return faces[t->lettering];
}

float title_fit(face f, float em, const char *s, float width)
{
    float w = type_width(f, em, s, -1), less;
    if (!type_is_star()) return w > width ? floorf(em * width / w * 4) / 4 : em;
    for (; w > width && (less = type_less(f, em)) > 0; w = type_width(f, em, s, -1)) em = less;
    return em;
}

float draw_name(face f, float em, const char *s, float x, float base, float room, Color c, Color dots)
{
    const float least = em * 0.9f, size = type_is_star() ? em : fmaxf(least, title_fit(f, em, s, room));
    int n = type_fit(f, size, s, -1, room);
    if (!s[n]) return type_draw(f, size, s, n, x, base, c);
    n = type_fit(f, size, s, -1, room - size * 0.7f);
    while (n && s[n - 1] == ' ') n--;
    return type_draw(f, size, "\xe2\x80\xa6", -1, type_draw(f, size, s, n, x, base, c), base, dots);
}

/* ---- what stands on the desk ---- */

int desk_icons(const play *p, icon list[ICONS])
{
    const look *l = &p->a.look;
    const colleague *c = p->other;
    int n = 0;
    if (p->user == USER_NOBODY) return 0;
    if (p->user == USER_PLAYER) {
        for (int i = 0; i < p->plays_n; i++)
            list[n++] = (icon){SCREEN_GAME, (sign)(SIGN_GAME + i), local_of(p->plays[i].by->icon), local_of(p->plays[i].by->says), NULL, i};
        list[n++] = (icon){SCREEN_EXPLORER, SIGN_RECORDS, l->explorer.title, LOCAL(ICON_EXPLORER_SAYS), NULL, 0};
        return n;
    }
    if (p->user == USER_OTHER) {
        list[n++] = (icon){SCREEN_NOTES, SIGN_FOLDER, LOCAL(HELP_NOTES_NAME), local_of(c->notes_say), NULL, 0};
        list[n++] = (icon){SCREEN_ENGINE, SIGN_ENGINE, LOCAL(HELP_ENGINE_NAME), local_of(c->engine_says), NULL, 0};
        list[n++] = (icon){SCREEN_SHELF, SIGN_BOOKS, local_of(c->shelf), local_of(c->shelf_says), NULL, 0};
        if (c->teaches.room) list[n++] = (icon){SCREEN_ROOM, SIGN_TABLE, local_of(c->room), local_of(c->room_says), NULL, 0};
        if (c->teaches.tunes) list[n++] = (icon){SCREEN_MUSIC, SIGN_MUSIC, LOCAL(HELP_MUSIC_NAME), LOCAL(ICON_MUSIC_SAYS), NULL, 0};
        for (int i = 0; i < p->sources_n; i++)
            if (p->sources[i].there) list[n++] = (icon){SCREEN_SHELF, SIGN_DOCUMENT, p->sources[i].book, p->sources[i].says, &p->sources[i], 0};
        return n;
    }
    list[n++] = (icon){SCREEN_NOTES, SIGN_FOLDER, LOCAL(HELP_NOTES_NAME), LOCAL(ICON_NOTES_SAYS), NULL, 0};
    list[n++] = (icon){SCREEN_ENGINE, SIGN_ENGINE, LOCAL(HELP_ENGINE_NAME), LOCAL(ICON_ENGINE_SAYS), NULL, 0};
    list[n++] = (icon){SCREEN_EXPLORER, SIGN_RECORDS, l->explorer.title, LOCAL(ICON_EXPLORER_SAYS), NULL, 0};
    list[n++] = (icon){SCREEN_SCRUBAPPED, SIGN_CHART, l->scrubapped.title, LOCAL(ICON_SCRUBAPPED_SAYS), NULL, 0};
    list[n++] = (icon){SCREEN_BUILDER, SIGN_OPTIONS, LOCAL(HELP_GROUP_BUILDER), LOCAL(ICON_BUILDER_SAYS), NULL, 0};
    if (p->a.teacher->tunes && !p->a.winds && p->now.windows) list[n++] = (icon){SCREEN_MUSIC, SIGN_MUSIC, LOCAL(HELP_MUSIC_NAME), LOCAL(ICON_MUSIC_SAYS), NULL, 0};
    if (p->script.by && p->a.scripts && !p->a.winds && p->now.windows) list[n++] = (icon){SCREEN_SCRIPT, SIGN_SCRIPT, local_of(p->script.by->icon), local_of(p->script.by->says), NULL, 0};
    return n;
}

bool has_icon(const play *p, screen to)
{
    icon list[ICONS];
    const int n = desk_icons(p, list);
    for (int i = 0; i < n; i++)
        if (list[i].to == to) return true;
    return false;
}

static bool here(const play *p, const icon *it)
{
    return it->source ? source_open(p, it->source) : it->to == SCREEN_GAME ? game_open(p, it->game) : it->to == p->a.screen;
}

static void go_to(play *p, const icon *it)
{
    if (it->source) source_go(p, it->source);
    else if (it->to == SCREEN_GAME) game_go(p, it->game);
    else if (it->to == SCREEN_NOTES && p->a.screen == SCREEN_NOTES) ada_open_note(&p->a, -1, 0);
    else if (it->to == SCREEN_MUSIC) {
        if (p->a.screen != SCREEN_MUSIC) show_music(p, NULL, 0);
        p->roll.from = SCREEN_DESKTOP;
    }
    else ada_show(&p->a, it->to);
}

/* ---- what is asked first ---- */

void ask_first(play *p, decision what)
{
    p->decides = what;
    p->keys_open = false;
}

static const char *asked_first(const play *p)
{
    const char *const questions[] = {"", LOCAL(QUESTION_LEAVE), LOCAL(QUESTION_REMOVE), LOCAL(QUESTION_RESTORE), LOCAL(QUESTION_RESTORE_ALL), LOCAL(QUESTION_DISCARD)};
    return questions[p->decides];
}

static void decide(play *p, bool yes)
{
    ada *a = &p->a;
    const decision what = p->decides;
    const builder *b = &a->builder;
    p->decides = DECIDE_NOTHING;
    if (!yes) return;
    if (what == DECIDE_LEAVE) p->over = true;
    else if (what == DECIDE_REMOVE) ada_drop_card(a);
    else if (what == DECIDE_PUT_BACK) ada_put_back(a, NULL);
    else if (what == DECIDE_PUT_ALL_BACK && b->scene >= 0) ada_put_all_back(a, b->scenes[b->scene].document);
    else if (what == DECIDE_LEAVE_LINE) ada_go_to_line(a, 0);
}

/* Everything on a desk is in one font, and in another one if its windows have tabs. */
void type_of_desk(const play *p)
{
    type_star(p->now.windows && !p->now.tabs);
    type_plain(p->now.tabs);
}

/* ---- the line at the top, and the icons ---- */

#define DESKBAR 104.0f                             /* so wide is the list in the corner, where windows have tabs */
float bar_height(const play *p) { return p->upright ? (p->user == USER_NOBODY ? 0 : 42) + (p->now.windows ? desk_strip(p) : 0) : 40; }

Rectangle page_room(const play *p)
{
    Rectangle room = {p->upright ? 10 : 18, bar_height(p) + (p->upright ? 10 : 14), p->w - (p->upright ? 20 : 36), 0};
    if (p->now.windows && !p->upright) room = (Rectangle){14, desk_strip(p) + 12, p->w - 14 - SIGN_SIZE - 28, 0};
    if (p->now.tabs && !p->upright) room.width = p->w - 14 - DESKBAR - 14;
    room.height = p->keys_top - room.y - (p->upright ? 6 : p->now.tabs ? 32 : 10);
    return room;
}

void say(play *p, const char *format, ...)
{
    va_list values;
    va_start(values, format);
    vsnprintf(p->message, sizeof p->message, format, values);
    va_end(values);
}

void draw_keyboard_sign(float x, float y, float times, Color c, Color ground, bool outline)
{
    box(x, y, 24 * times, 15 * times, c);
    if (outline) {
        box(x + times, y + times, 22 * times, 13 * times, ground);
        ground = c;
    }
    for (int row = 0; row < 2; row++)
        for (int i = 0; i < 5; i++) box(x + (3 + (float)i * 4) * times, y + (3 + (float)row * 4) * times, 2 * times, 2 * times, ground);
    box(x + 6 * times, y + 11 * times, 12 * times, 2 * times, ground);
}

static void turn_keys(play *p)
{
    ada_show_keys(&p->a, !keys_wanted(p));
    keys_come(p);
    p->look_at_entry = true;
}

/* That of the desk, or of the game in front */
static bool has_music(const play *p) { return p->music || p->plays[p->played].sings; }

/* The two switches: whether the music plays, and, where somebody can write, whether there are keys on the screen. They are plates in the
 * line at the top, and black if they are on. */
static float draw_switches(play *p, float right, float h)
{
    const dress *d = &p->now;
    const float wide = p->upright ? 38 : 32, high = h - 6;
    for (int i = ada_editor(&p->a) ? 0 : 1; i < (has_music(p) ? 2 : 1); i++) {
        const Rectangle r = {right - wide, (h - high) / 2 - 0.75f, wide, high}, at = {r.x - 2, 0, r.width + 4, h};
        const bool on = i ? p->a.music : keys_wanted(p);
        const uint32_t thing = THING(i ? ON_MUSIC : ON_KEYS, 0);
        const Color ground = on ? d->ink : hover(p, at) ? mixed(d->paper, d->ink, 0.16f) : d->paper, ink = on ? d->paper : d->ink;
        plate(r, d->ink);
        plate((Rectangle){r.x + 1, r.y + 1, r.width - 2, r.height - 2}, ground);
        if (i) type_draw(FACE_TEXT, 16, "\xe2\x99\xaa", -1, r.x + r.width / 2 - 4, r.y + high / 2 + 5, ink);
        else draw_keyboard_sign(r.x + r.width / 2 - 12, r.y + high / 2 - 7.5f, 1, ink, ground, true);
        if (tap(p, thing, at)) {
            if (i) ada_play_music(&p->a, !p->a.music);
            else turn_keys(p);
        }
        right -= wide + 5;
    }
    return right;
}

/* A command in the line at the top, and how wide its plate is. True if somebody wants it. */
static float command_width(const char *name, float least) { return fmaxf(least, type_width(FACE_LABEL, 12.5f, name, -1) + 14); }

static bool draw_command(play *p, int which, const char *name, float x, float width)
{
    const dress *d = &p->now;
    const float h = desk_strip(p), high = h - 6, em = 12.5f;
    const Rectangle r = {x, (h - high) / 2 - 0.75f, width, high}, at = {r.x - 3, 0, r.width + 6, h};
    const uint32_t thing = THING(ON_BUTTON, which);
    const bool on = held(p, thing);
    plate(r, d->ink);
    plate((Rectangle){r.x + 1, r.y + 1, r.width - 2, r.height - 2}, on ? d->ink : hover(p, at) ? mixed(d->paper, d->ink, 0.16f) : d->paper);
    type_draw(FACE_LABEL, em, name, -1, r.x + (r.width - type_width(FACE_LABEL, em, name, -1)) / 2, r.y + (r.height + type_cap(FACE_LABEL, em)) / 2, on ? d->paper : d->ink);
    return tap(p, thing, at);
}

/* ---- the same where windows have tabs ---- */

/* After the Deskbar of BeOS: what stands on the desk is a list in the corner. Above it are a menu, with the help and the way out, and the two
 * switches. Returns the one that the line at the bottom is about, or -1. */
static int draw_deskbar(play *p)
{
    const dress *d = &p->now;
    const float x = p->w - DESKBAR, head = 24, tray = 24, row = 21, em = 12.5f;
    const char *whose = p->user == USER_NOBODY ? local_of(help_about(HELP_LOGON)->name) : p->user == USER_PLAYER ? p->plays[0].by->who : p->user == USER_OTHER ? p->other->called : HER_NAME;
    icon list[ICONS];
    const int n = desk_icons(p, list);
    const Rectangle top = {x, 0, DESKBAR, head};
    int about = -1;
    if (tap(p, THING(ON_BUTTON, 72), top)) p->menu = true;
    tabs_plate(p, (Rectangle){x, 0, DESKBAR + 2, head + tray + row * (float)n + 4});
    tabs_button(p, top, true, held(p, THING(ON_BUTTON, 72)) || p->menu, false);
    type_draw(FACE_BOLD, 13.5f, whose, -1, x + (DESKBAR - type_width(FACE_BOLD, 13.5f, whose, -1)) / 2, (head + type_cap(FACE_BOLD, 13.5f)) / 2, p->menu ? d->paper : d->ink);
    for (int i = 0; i < 2; i++) {
        const Rectangle r = {x + 8 + (float)i * 34, head + 4, 30, tray - 7};
        const bool on = i ? keys_wanted(p) : p->a.music;
        if (i ? !ada_editor(&p->a) : !has_music(p)) continue;
        tabs_button(p, r, true, on, false);
        if (i) draw_keyboard_sign(r.x + 3, r.y + 1, 1, on ? d->paper : d->ink, on ? d->ink : d->paper, true);
        else type_draw(FACE_TEXT, 16, "\xe2\x99\xaa", -1, r.x + r.width / 2 - 4, r.y + r.height / 2 + 5, on ? d->paper : d->ink);
        if (tap(p, THING(i ? ON_KEYS : ON_MUSIC, 0), r)) {
            if (i) turn_keys(p);
            else ada_play_music(&p->a, !p->a.music);
        }
    }
    for (int i = 0; i < n; i++) {
        const Rectangle r = {x + 2, head + tray + row * (float)i, DESKBAR - 4, row};
        const uint32_t thing = THING(ON_TAB, i);
        const bool chosen = held(p, thing) || (p->a.screen == SCREEN_DESKTOP && shows_choice(p) && p->choice == i);
        if (hover(p, r) || held(p, thing) || (p->a.screen == SCREEN_DESKTOP && p->by == BY_KEYS && p->choice == i)) about = i;
        tabs_panel(p, r);
        if (chosen || here(p, &list[i])) box(r.x + 1, r.y + 1, r.width - 2, r.height - 2, mixed(d->paper, d->ink, chosen ? 0.4f : 0.26f));
        small_document(r.x + 7, r.y + 4, d->ink, d->paper);
        draw_name(here(p, &list[i]) ? FACE_BOLD : FACE_LABEL, here(p, &list[i]) ? 13.5f : em, list[i].name, r.x + 24, r.y + (row + type_cap(FACE_LABEL, em)) / 2, r.width - 28, d->ink, d->ink);
        if (tap(p, thing, r)) go_to(p, &list[i]);
    }
    return about;
}

static void ask_to_leave(play *p) { ask_first(p, DECIDE_LEAVE); }

/* The menu of the corner. A name that ends with an ellipsis asks first. */
static void draw_menu(play *p)
{
    const dress *d = &p->now;
    const float row = 22, em = 12.5f;
    struct { const char *name; void (*does)(play *p); } items[3] = {{LOCAL(COMMAND_HELP), help_contents}};
    int n = 1;
    if (can_end_session(p)) items[n].name = LOCAL(COMMAND_END_SESSION), items[n++].does = end_session;
    if (!p->stays) items[n].name = LOCAL(COMMAND_LEAVE_FIRST), items[n++].does = ask_to_leave;
    const Rectangle r = {p->w - DESKBAR - 1, 23, DESKBAR + 1, row * (float)n + 4};
    const bool beside = tap_beside(p, r);
    tabs_plate(p, r);
    for (int i = 0; i < n; i++) {
        const Rectangle at = {r.x + 2, r.y + 2 + row * (float)i, r.width - 4, row};
        const uint32_t thing = THING(ON_BUTTON, 74 + i);
        if (held(p, thing) || hover(p, at)) box(at.x, at.y, at.width, at.height, mixed(d->paper, d->ink, 0.4f));
        type_draw(FACE_LABEL, em, items[i].name, -1, at.x + 12, at.y + (row + type_cap(FACE_LABEL, em)) / 2, d->ink);
        if (!tap(p, thing, at)) continue;
        p->menu = false;
        items[i].does(p);
        return;
    }
    if (beside) p->menu = false;
}

/* A question is a window in the middle, with nothing else to be touched, and its buttons say what they do. */
static void draw_alert(play *p)
{
    const char *const does[] = {"", LOCAL(COMMAND_LEAVE), LOCAL(COMMAND_REMOVE), LOCAL(COMMAND_RESTORE), LOCAL(COMMAND_RESTORE), LOCAL(COMMAND_DISCARD)};
    const char *const names[2] = {does[p->decides], LOCAL(COMMAND_CANCEL)};
    const float em = 14, wide = fminf(p->w - 40, 330), least = 74, h = 25, room = wide - 10 - 44 - 16;
    const float text = type_block_height(FACE_TEXT, 16, asked_first(p), room, 20, 0), high = 10 + 14 + text + 16 + h + 12;
    const Rectangle r = {(p->w - wide) / 2, (p->h - high) * 0.4f - tabs_high(p), wide, high + tabs_high(p)};
    const Rectangle in = tabs_window(p, r, mixed(WHITE, BLACK, 39.0f / 255), false);
    float right = in.x + in.width - 10;
    box(in.x, in.y, 30, in.height, mixed(WHITE, BLACK, 71.0f / 255));
    type_draw(FACE_BOLD, 30, "?", -1, in.x + 9, in.y + 32, p->now.paper);
    type_block(FACE_TEXT, 16, asked_first(p), in.x + 44, in.y + 12, room, 20, 0, p->now.ink);
    for (int i = 0; i < 2; i++) {
        const float w = fmaxf(least, type_width(FACE_LABEL, em, names[i], -1) + 24);
        const Rectangle at = {right - w, in.y + in.height - h - 10, w, h};
        const uint32_t thing = THING(ON_BUTTON, 70 + i);
        const bool pressed = tap(p, thing, at);
        tabs_button(p, at, true, held(p, thing), !i);
        type_draw(FACE_LABEL, em, names[i], -1, at.x + (w - type_width(FACE_LABEL, em, names[i], -1)) / 2, at.y + (h + type_cap(FACE_LABEL, em)) / 2, held(p, thing) ? p->now.paper : p->now.ink);
        right -= w + 10;
        if (!pressed) continue;
        decide(p, !i);
        return;
    }
}

/* What is there to know is on a slip at the bottom, like BeOS's help for what the mouse is on. */
static void draw_slip(play *p, const char *text)
{
    const dress *d = &p->now;
    const float em = 12.5f, w = fminf(p->w - DESKBAR - 28, type_width(FACE_LABEL, em, text, -1) + 18), h = 19;
    const Rectangle r = {14, p->keys_top - h - 7, w, h};
    if (!text[0]) return;
    box(r.x, r.y, r.width, r.height, (Color){150, 150, 120, 255});
    box(r.x + 1, r.y + 1, r.width - 2, r.height - 2, (Color){255, 255, 216, 255});
    draw_name(FACE_LABEL, em, text, r.x + 9, r.y + (h + type_cap(FACE_LABEL, em)) / 2, r.width - 16, d->ink, d->ink);
}

/* What is said there: something to know, how a window is moved, what the icon under the mouse is for, or what the page has to say. A
 * question has Yes and No beside it. At the right is the ? for the contents of the help, in place of a Star's key for that. On a phone there
 * is room for two lines, and so it is only on the desktop, like Leave, and End Session is below the icons. */
static void draw_message(play *p, int about)
{
    const char *const ways[2] = {LOCAL(COMMAND_YES), LOCAL(COMMAND_NO)};
    const dress *d = &p->now;
    const float h = desk_strip(p), left = p->upright ? 9 : 14, em = 12.5f, leading = 15, least = p->upright ? 44 : 38;
    const float plate_w = fmaxf(command_width(ways[0], least), command_width(ways[1], least)), leave_w = p->stays ? -5 : command_width(LOCAL(COMMAND_LEAVE), 46);
    const float help_w = command_width("?", p->upright ? 30 : 22), end_w = can_end_session(p) && !p->upright ? command_width(LOCAL(COMMAND_END_SESSION), 46) : -5;
    const bool asks = p->decides != DECIDE_NOTHING, both = !p->upright || p->a.screen == SCREEN_DESKTOP || p->a.screen == SCREEN_LOGON;
    icon list[ICONS];
    const int n = desk_icons(p, list);
    char text[260];
    float right;
    window_above(p);
    if (h > 0) {
        box(0, 0, p->w, h, d->paper);
        box(0, h - 1.5f, p->w, 1.5f, d->ink);
    }
    if (asks) snprintf(text, sizeof text, "%s", asked_first(p));
    else if (p->trouble && p->a.screen == SCREEN_DESKTOP) snprintf(text, sizeof text, "%s", p->trouble);
    else if (p->by_title || p->loose) snprintf(text, sizeof text, "%s", d->tabs ? LOCAL(SAYS_DRAG_A_TAB) : LOCAL(SAYS_DRAG_A_HEADER));
    else if (about >= 0 && about < n) snprintf(text, sizeof text, "%s: %s", list[about].name, list[about].says);
    else if (p->news[0]) snprintf(text, sizeof text, "%s", p->news);
    else snprintf(text, sizeof text, "%s", p->message);
    if (d->tabs && !p->upright) {
        if (asks) draw_alert(p);
        else draw_slip(p, text);
        return;
    }
    right = asks ? p->w - left - (plate_w + 6) * 2 : draw_switches(p, p->w - left - (both ? end_w + leave_w + help_w + 15 : 0), h) - 8;
    if (p->upright) type_block(FACE_LABEL, em, text, left, (h - 1.5f - leading * (type_width(FACE_LABEL, em, text, -1) > right - left ? 2 : 1)) / 2, right - left, leading, 2, d->ink);
    else draw_name(FACE_LABEL, em, text, left, h / 2 + 3.5f, right - left, d->ink, d->ink);
    if (!asks) {
        if (end_w > 0 && draw_command(p, 77, LOCAL(COMMAND_END_SESSION), p->w - left - help_w - leave_w - 10 - end_w, end_w)) end_session(p);
        if (both && !p->stays && draw_command(p, 72, LOCAL(COMMAND_LEAVE), p->w - left - help_w - 5 - leave_w, leave_w)) ask_first(p, DECIDE_LEAVE);
        if (both && draw_command(p, 73, "?", p->w - left - help_w, help_w)) help_contents(p);
        return;
    }
    if (!p->upright) right = fminf(right, left + type_width(FACE_LABEL, em, text, -1) + 14);
    for (int i = 0; i < 2; i++) {
        if (draw_command(p, 70 + i, ways[i], right + (plate_w + 6) * (float)i, plate_w)) {
            decide(p, !i);
            return;
        }
    }
}

/* The icons stand at the right, one below the other. Upright there is no room for them beside a window, so the bar has their names, and
 * they stand on the empty desktop, three in a row. */
static Rectangle icon_at(const play *p, int i, int n)
{
    const int across = n < 3 ? n : 3;
    const float gap = (p->w - SIGN_SIZE * (float)across) / (float)(across + 1);
    float down;
    if (p->upright) return (Rectangle){gap + (gap + SIGN_SIZE) * (float)(i % across), desk_strip(p) + 24 + (SIGN_SIZE + 24) * (float)(i / across), SIGN_SIZE, SIGN_SIZE};
    down = fminf(SIGN_SIZE + 9, (p->h - desk_strip(p) - 12 - 8 - SIGN_SIZE) / (float)(n > 1 ? n - 1 : 1));
    return (Rectangle){p->w - SIGN_SIZE - 14, desk_strip(p) + 12 + (float)i * down, SIGN_SIZE, SIGN_SIZE};
}

/* Returns the one that the line at the top is about, or -1 */
static int draw_icons(play *p)
{
    const bool desktop = p->a.screen == SCREEN_DESKTOP;
    icon list[ICONS];
    const int n = desk_icons(p, list);
    int about = desktop && shows_choice(p) && p->by == BY_KEYS ? p->choice : -1;
    float em[] = {13, 13};                         /* of the names, and of the titles on documents */
    if (p->upright && !desktop) return -1;
    if (p->now.tabs && !p->upright) return draw_deskbar(p);
    for (int i = 0; i < n; i++) em[list[i].source != NULL] = fminf(em[list[i].source != NULL], name_fit(list[i].sign, list[i].source ? list[i].source->sheet : list[i].name));
    for (int i = 0; i < n; i++) {
        const Rectangle r = icon_at(p, i, n);
        const char *name = list[i].source ? list[i].source->sheet : list[i].name;
        if (hover(p, r) || held(p, THING(ON_TAB, i))) about = i;
        if (draw_icon(p, THING(ON_TAB, i), list[i].sign, name, em[list[i].source != NULL], r.x, r.y, here(p, &list[i]), desktop && shows_choice(p) && p->choice == i)) go_to(p, &list[i]);
    }
    if (p->upright && can_end_session(p)) {
        const Rectangle under = icon_at(p, n - 1, n);
        const float wide = button_width(p, LOCAL(COMMAND_END_SESSION), NULL) + 16;
        if (button(p, THING(ON_BUTTON, 77), (Rectangle){roundf((p->w - wide) / 2), under.y + under.height + 28, wide, 34}, LOCAL(COMMAND_END_SESSION), NULL, false)) end_session(p);
    }
    return about;
}

/* The names, as the commands of a header */
static void draw_tabs(play *p)
{
    const dress *d = &p->now;
    const float top = desk_strip(p), h = bar_height(p) - top, pad = 6.5f, gap = 4;
    icon list[ICONS];
    const int all_of_them = desk_icons(p, list), n = all_of_them > 5 ? 5 : all_of_them;        /* There isn't room for more. The music is on the desktop as well. */
    float x = 6, all = 0, em = 13;
    window_above(p);
    box(0, top, p->w, h, d->ink);
    for (int i = 0; i < n; i++) all += type_width(FACE_LABEL, em, list[i].name, -1);
    for (float less; all > p->w - 12 - (pad * 2 + gap) * (float)n + gap && (less = type_less(FACE_LABEL, em)) > 0;) {
        em = less;
        all = 0;
        for (int i = 0; i < n; i++) all += type_width(FACE_LABEL, em, list[i].name, -1);
    }
    for (int i = 0; i < n; i++) {
        const float w = type_width(FACE_LABEL, em, list[i].name, -1) + pad * 2;
        const Rectangle r = {x, top + 8, w, h - 16}, at = {x - 2, top, w + 4, h};
        plate(r, here(p, &list[i]) ? d->paper : held(p, THING(ON_TAB, i)) ? d->soft : mixed(d->paper, d->ink, 0.36f));
        type_draw(FACE_LABEL, em, list[i].name, -1, x + pad, top + h / 2 + type_cap(FACE_LABEL, em) / 2, d->ink);
        if (tap(p, THING(ON_TAB, i), at)) go_to(p, &list[i]);
        x += w + gap;
    }
}

/* Where nothing is a window */
static void draw_bar(play *p)
{
    const float h = bar_height(p), base = h - 13, pad = p->upright ? 5.5f : 13, sign = p->upright ? 30 : 36;
    const dress *d = &p->now;
    /* A host may have a rim at the right that lies over the last few points. */
    float x = p->upright ? 3 : 14, right = p->w - (p->upright ? 9 : 12), em = p->upright ? 14.5f : EM, all = 0;
    icon list[ICONS];
    const int n = desk_icons(p, list);
    /* Somebody may have given the screens longer names. */
    for (int i = 0; i < n; i++) all += type_width(FACE_TEXT, em, list[i].name, -1);
    em = fminf(em, em * (right - x - sign * 2 - pad * 2 * (float)n - (p->upright ? 8 : 14)) / all);
    box(0, 0, p->w, h, mixed(d->backdrop, BLACK, 0.16f));
    for (int i = 0; i < n; i++) {
        const float w = type_width(FACE_TEXT, em, list[i].name, -1) + pad * 2;
        const Rectangle r = {x, 0, w, h};
        const bool open = here(p, &list[i]);
        if (open) box(x, 7, w, h - 7, d->paper);
        type_draw(FACE_TEXT, em, list[i].name, -1, x + pad, base, open ? d->ink : hover(p, r) ? WHITE : d->on_backdrop);
        if (tap(p, THING(ON_TAB, i), r)) go_to(p, &list[i]);
        x += w + (p->upright ? 0 : 3);
    }
    {
        /* The two switches: whether the music plays, and whether there are keys on the screen, where somebody can write */
        const Rectangle keys = {right - sign, 0, sign, h}, notes = {right - sign * 2, 0, sign, h};
        const Color quiet = mixed(d->on_backdrop, d->backdrop, 0.5f);
        if (ada_editor(&p->a)) {
            draw_keyboard_sign(keys.x + sign / 2 - 12, h / 2 - 7, 1, keys_wanted(p) ? d->on_backdrop : quiet, mixed(d->backdrop, BLACK, 0.16f), false);
            if (tap(p, THING(ON_KEYS, 0), keys)) turn_keys(p);
        }
        if (has_music(p)) {
            const float middle = notes.x + sign / 2;
            type_draw(FACE_TEXT, 21, "\xe2\x99\xaa", -1, middle - 6, h / 2 + 7, p->a.music ? d->on_backdrop : quiet);
            if (!p->a.music) DrawLineEx((Vector2){middle - 9, h / 2 + 8}, (Vector2){middle + 9, h / 2 - 9}, 1.6f, p->draw ? quiet : BLANK);
            if (tap(p, THING(ON_MUSIC, 0), notes)) ada_play_music(&p->a, !p->a.music);
        }
    }
}

/* ---- the desktop ---- */

/* What is left of the desktop for a picture: on a phone it is below the icons and End Session. */
static Rectangle beside_icons(const play *p, int n)
{
    const Rectangle last = icon_at(p, n - 1, n);
    const float y = last.y + last.height + (can_end_session(p) ? 86 : 24);
    Rectangle it;
    if (!p->upright) return hung_place(p, page_room(p));
    it = hung_window(p, (Rectangle){20, y, p->w - 40, p->h - y - 14});
    it.x = roundf((p->w - it.width) / 2);
    return it;
}

/* On a desk there are its icons, and maybe a picture: see draw_icons(). Without windows they are cards, one below the other. */
static void draw_desktop(play *p)
{
    const dress *d = &p->now;
    const char *name = p->user == USER_PLAYER ? local_of(p->plays[0].by->name) : p->user == USER_OTHER ? local_of(p->other->name) : LOCAL(DESK_ADA);
    icon list[ICONS];
    const int n = desk_icons(p, list), across = d->windows && p->upright ? 3 : 1;
    const float w = fminf(p->w - 28, 560), high = p->upright ? 62 : 52, gap = 9, all = (high + gap) * (float)n - gap;
    if (!n) {
        draw_vacant(p);
        return;
    }
    if (key(p, KEY_RIGHT)) p->choice = (p->choice + 1) % n;
    if (key(p, KEY_LEFT)) p->choice = (p->choice + n - 1) % n;
    if (key(p, KEY_DOWN)) p->choice = p->choice + across < n ? p->choice + across : p->choice % across;
    if (key(p, KEY_UP)) p->choice = p->choice >= across ? p->choice - across : p->choice + (n - 1 - p->choice) / across * across;
    if (key(p, KEY_ENTER) || key(p, KEY_KP_ENTER) || key(p, KEY_SPACE)) go_to(p, &list[p->choice % n]);
    say(p, LOCAL_FOR(p->events, SAYS_DESKTOP), name, (long long)p->events);
    if (has_hung(p)) draw_hung(p, beside_icons(p, n));
    if (d->windows) return;
    for (int i = 0; i < n; i++) {
        const Rectangle r = {(p->w - w) / 2, (p->h - all) / 2 + (high + gap) * (float)i, w, high};
        const float middle = r.y + (p->upright ? 22 : high / 2);
        dress lit = *d;
        if (held(p, THING(ON_TAB, i)) || hover(p, r)) lit.paper = raised(d, 0.35f);
        card(r, &lit, i > 0, i < n - 1);
        if (shows_choice(p) && p->choice == i) box(r.x, r.y, 4, r.height, d->accent);
        type_draw(FACE_BOLD, 19, list[i].name, -1, r.x + 32, middle + 7, d->ink);
        type_block(FACE_TEXT, 14, list[i].says, r.x + (p->upright ? 32 : 170), p->upright ? r.y + 34 : middle - 9, r.width - (p->upright ? 50 : 200), 18, 1, d->soft);
        if (tap(p, THING(ON_TAB, i), r)) go_to(p, &list[i]);
    }
}

/* ---- the list of the Notes ---- */

#define ADA_WROTE "\xe2\x80\x9cWe may say most aptly, that the Analytical Engine weaves algebraical patterns just as the Jacquard-loom weaves flowers and leaves.\xe2\x80\x9d"
#define PAINTED_BY "Margaret Carpenter, 1836"

/* Words, and under them whose they are. Returns how high both are. */
static float set_words(const play *p, float x, float y, float width, const char *words, const char *from, bool draw)
{
    const dress *d = &p->now;
    const float all = type_block_height(FACE_TEXT, 15.5f, words, width, 21, 0) + 4;
    if (draw) {
        type_block(FACE_TEXT, 15.5f, words, x, y, width, 21, 0, d->ink);
        type_block(FACE_TEXT, 13, from, x, y + all, width, 18, 2, d->soft);
    }
    return all + type_block_height(FACE_TEXT, 13, from, width, 18, 2);
}

/* Whoever teaches here, as black dots, under them whose picture it is, and then their words. If there is little room these are beside it,
 * and if there is less they are there alone. Returns how high it is. */
static float set_teacher(const play *p, Rectangle in, const char *words, const char *from, bool draw)
{
    const dress *d = &p->now;
    const bool his = p->user == USER_OTHER;
    const sitter who = his ? PORTRAIT_OTHER : PORTRAIT_ADA;
    const char *by = his ? p->other->photo_by : PAINTED_BY;
    const float whole = in.width / portrait_shape(who), under = 30 + set_words(p, 0, 0, in.width - 28, words, from, false) + 10;
    if (!draw && !in.height) return whole + under;
    if (in.height - under < 90) {
        const float high = in.height - 20, side = fminf(in.width * 0.42f, high * portrait_shape(who));
        if (10 + set_words(p, 0, 0, in.width - side - 24, words, from, false) > high) {
            if (draw) set_words(p, in.x + 14, in.y + 10, in.width - 28, words, from, true);
            return fminf(in.height, 10 + set_words(p, 0, 0, in.width - 28, words, from, false) + 10);
        }
        if (!draw) return in.height;
        draw_portrait(who, (Rectangle){in.x, in.y, side, high}, p->zoom, d->ink);
        box(in.x + side - 1.5f, in.y, 1.5f, high, d->ink);
        box(in.x, in.y + high - 1.5f, side, 1.5f, d->ink);
        type_draw(FACE_TEXT, 13, by, -1, in.x + 10, in.y + in.height - 6, d->soft);
        set_words(p, in.x + side + 14, in.y + 10, in.width - side - 24, words, from, true);
    } else if (draw) {
        /* His photograph is always there as a whole. */
        const float most = in.height - under, high = his ? fminf(most, whole) : most, side = his ? fminf(in.width, high * portrait_shape(who)) : in.width;
        draw_portrait(who, (Rectangle){in.x, in.y, side, high}, p->zoom, d->ink);
        if (side < in.width) box(in.x + side - 1.5f, in.y, 1.5f, high, d->ink);
        box(in.x, in.y + high - 1.5f, side, 1.5f, d->ink);
        type_draw(FACE_TEXT, 13, by, -1, in.x + 14, in.y + high + 15, d->soft);
        set_words(p, in.x + 14, in.y + high + 30, in.width - 28, words, from, true);
    }
    return in.height;
}

float teacher_height(const play *p, float width, const char *words, const char *from)
{
    return set_teacher(p, (Rectangle){0, 0, width - window_sides(p), 0}, words, from, false) + window_head(p) + 1.5f;
}

void draw_teacher(play *p, Rectangle r, const char *words, const char *from)
{
    const float head = window_head(p) + 3;
    const window w = window_open(p, WINDOW_SAID, (Rectangle){r.x, r.y, r.width, set_teacher(p, (Rectangle){0, 0, r.width - window_sides(p), r.height - head}, words, from, false) + head});
    window_title(p, &w, p->user == USER_OTHER ? p->other->called : HER_NAME);
    clip(w.in);
    set_teacher(p, w.in, words, from, true);
    clip_end();
}

/* What an author has written, beside a lesson: the teacher, or somebody else, whose name the window has then. `from` begins with it. */
void draw_quote(play *p, Rectangle r, const char *words, const char *from)
{
    const float head = window_head(p) + 3, high = 10 + set_words(p, 0, 0, r.width - window_sides(p) - 28, words, from, false) + 10 + head;
    char author[60];
    window w;
    snprintf(author, sizeof author, "%.*s", (int)strcspn(from, ","), from);
    if (high > r.height) return;
    if (!strcmp(author, p->user == USER_OTHER ? p->other->called : HER_NAME)) {
        draw_teacher(p, r, words, from);
        return;
    }
    w = window_open(p, WINDOW_SAID, (Rectangle){r.x, r.y, r.width, high});
    window_title(p, &w, author);
    set_words(p, w.in.x + 14, w.in.y + 10, w.in.width - 28, words, from, true);
}

static void what_was_written(const play *p, const char **words, const char **from)
{
    *words = p->user == USER_OTHER ? p->other->said.words : ADA_WROTE;
    *from = p->user == USER_OTHER ? p->other->said.from : "Ada Lovelace, Note A, 1843";
}

static void draw_quotation(play *p, Rectangle r)
{
    static const char *const from = "Ada Lovelace, Note A, 1843";
    const dress *d = &p->now;
    card(r, d, false, false);
    const float art_h = fminf(r.height - 40, r.width * 0.92f / silhouette_shape()), art_w = art_h * silhouette_shape();
    if (r.height > 330) {
        const float text_h = type_block_height(FACE_TEXT, 17.5f, ADA_WROTE, r.width - 52, 25, 0), room = r.height - text_h - 62, high = fminf(room, art_h);
        silhouette((Rectangle){r.x + (r.width - high * silhouette_shape()) / 2, r.y + 12 + (room - high) / 2, high * silhouette_shape(), high}, d->backdrop);
        type_block(FACE_TEXT, 17.5f, ADA_WROTE, r.x + 26, r.y + r.height - text_h - 44, r.width - 52, 25, 0, d->ink);
        type_draw(FACE_TEXT, title_fit(FACE_TEXT, 14, from, r.width - 40), from, -1, r.x + 26, r.y + r.height - 20, d->soft);
    } else {
        silhouette((Rectangle){r.x + 18, r.y + r.height - art_h, art_w, art_h}, d->backdrop);
        type_block(FACE_TEXT, 15.5f, ADA_WROTE, r.x + art_w + 34, r.y + 16, r.width - art_w - 54, 22, 0, d->ink);
        type_draw(FACE_TEXT, 13, "Note A, 1843", -1, r.x + art_w + 34, r.y + r.height - 16, d->soft);
    }
}

/* On a desk they are what is in a folder. Beside it is whoever teaches here, or on a phone after the last of them. */
static void draw_folder(play *p, Rectangle r)
{
    const course *c = &p->a.course;
    const dress *d = &p->now;
    const float wide = p->upright ? r.width : roundf(r.width * 0.60f), head = window_head(p) + 1.5f, least = p->upright ? 44 : 30, most = p->upright ? 46 : 38;
    const float each = fmaxf(least, fminf(most, (r.height - head - 8) / (float)c->n));
    const char *words, *from;
    Rectangle at = {r.x, r.y, wide, r.height}, view;
    float list = each * (float)c->n + 8, after = 0, top, before = 0;
    window w;
    int done = 0, questions = 0;
    what_was_written(p, &words, &from);
    for (int i = 0; i < c->n; i++) {
        done += ada_answered(&p->a, i);
        questions += c->notes[i].n;
        before = fmaxf(before, type_width(FACE_BOLD, 17, c->notes[i].id, -1) + 16);
    }
    if (p->upright) after = fminf(fmaxf(200, set_teacher(p, (Rectangle){0, 0, wide - 19, 0}, words, from, false)), 330);
    else at.height = fminf(r.height, list + head);
    w = window_open(p, WINDOW_NOTES, at);
    window_close(p, &w);
    window_title(p, &w, LOCAL(HELP_NOTES_NAME));
    say(p, LOCAL(SAYS_QUESTIONS_ANSWERED), (long long)done, (long long)questions);
    view = window_scroll(p, SCROLL_NOTES, w.in, false);
    if (key(p, KEY_DOWN) || key(p, KEY_UP)) scroll_to(p, SCROLL_NOTES, each * (float)p->choice - 4, each * (float)(p->choice + 1) + 8, view.height);
    top = view.y + 4 - scrolled(p, SCROLL_NOTES, view, list + after, false);
    clip(view);
    for (int i = 0; i < c->n; i++) {
        const note *n = &c->notes[i];
        const Rectangle t = {view.x, top + each * (float)i, view.width, each};
        const bool there = n->paragraphs > 0, on = there && ((shows_choice(p) && p->choice == i) || held(p, THING(ON_NOTE, i)));
        const Color ink = on ? chosen_ink(d) : there ? d->ink : d->soft, paper = on ? chosen_paper(d) : d->paper;
        const float middle = t.y + t.height / 2, base = middle + type_cap(FACE_BOLD, 17) / 2, dot = p->upright ? 14 : 15;
        const float room = view.width - 34 - before - 24 - (float)n->n * dot;
        if (t.y > view.y + view.height || t.y + t.height < view.y) continue;
        if (on) box(t.x, t.y, t.width, t.height, paper);
        else if (there && hover(p, t)) box(t.x, t.y, t.width, t.height, mixed(d->paper, d->ink, 0.10f));
        small_document(t.x + 13, middle - 6.5f, ink, paper);
        type_draw(FACE_BOLD, 17, n->id, -1, t.x + 34, base, ink);
        draw_name(FACE_TEXT, 17, n->title, t.x + 34 + before, base, room, ink, ink);
        for (int k = 0; k < n->n; k++) {
            const float x = t.x + t.width - 16 - (float)(n->n - 1 - k) * dot;
            if (ada_is_answered(&p->a, i, k + 1)) disc(x, middle, 5, ink);
            else ring(x, middle, 5, ink);
        }
        if (there && inside(view, p->x, p->y) && tap(p, THING(ON_NOTE, i), t)) {
            p->choice = i;
            ada_open_note(&p->a, i, 0);
        }
    }
    if (after > 0) {
        box(view.x, top + list, view.width, 1.5f, line_on(d));
        set_teacher(p, (Rectangle){view.x, top + list + 1.5f, view.width, after - 1.5f}, words, from, true);
    }
    clip_end();
    if (!p->upright) {
        const float side = r.width - wide - 14;
        draw_teacher(p, (Rectangle){r.x + wide + 14, r.y, side, fminf(r.height, fminf(teacher_height(p, side, words, from), 416 + window_head(p)))}, words, from);
    }
}

/* The next one, up or down, that has been written */
static int next_note(const course *c, int from, int way)
{
    for (int i = 0; i < c->n; i++) {
        from = (from + way + c->n) % c->n;
        if (c->notes[from].paragraphs) break;
    }
    return from;
}

static void draw_notes(play *p, Rectangle r)
{
    const course *c = &p->a.course;
    const dress *d = &p->now;
    const float gap = 9, each = 49, list_w = p->upright ? r.width : roundf(r.width * 0.56f), all = (each + gap) * (float)c->n;
    const float quotation = p->upright ? 190 : 0;
    const Rectangle view = {r.x - 4, r.y, list_w + 8, r.height};
    float top;
    if (key(p, KEY_DOWN)) p->choice = next_note(c, p->choice, 1);
    if (key(p, KEY_UP)) p->choice = next_note(c, p->choice, -1);
    if (p->choice >= c->n) p->choice = 0;
    if (!d->windows && (key(p, KEY_DOWN) || key(p, KEY_UP))) scroll_to(p, SCROLL_NOTES, (each + gap) * (float)p->choice - 10, (each + gap) * (float)(p->choice + 1) + 10, r.height);
    if ((key(p, KEY_ENTER) || key(p, KEY_KP_ENTER)) && c->notes[p->choice].paragraphs) {
        ada_open_note(&p->a, p->choice, 0);
        return;
    }
    if (d->windows) {
        draw_folder(p, r);
        return;
    }
    top = r.y + 2 - scrolled(p, SCROLL_NOTES, view, all + quotation + 6, false);
    for (int i = 0; i < c->n; i++) {
        const note *n = &c->notes[i];
        const Rectangle t = {r.x, top + (each + gap) * (float)i, list_w, each};
        const bool here = shows_choice(p) && p->choice == i;
        const float middle = t.y + t.height / 2, base = middle + type_cap(FACE_BOLD, 18) / 2;
        /* The paper that the Note is on, in front of the backdrop that is there now */
        dress lit = dress_of(&p->a.dressed[i]);
        lit.backdrop = d->backdrop;
        if (t.y > r.y + r.height || t.y + t.height < r.y - 20) continue;
        if (held(p, THING(ON_NOTE, i)) || hover(p, t)) lit.paper = raised(&lit, 0.35f);
        card(t, &lit, i > 0, i < c->n - 1);
        if (here) box(t.x, t.y, 4, t.height, lit.accent);
        type_draw(FACE_BOLD, 18, n->id, -1, t.x + 32, base, lit.ink);
        type_draw(FACE_TEXT, 18, n->title, -1, t.x + 114, base, lit.ink);
        for (int k = 0; k < n->n; k++) {
            const float at = t.x + t.width - 40 - (float)(n->n - 1 - k) * 19;
            if (ada_is_answered(&p->a, i, k + 1)) hole(at, middle, 6.2f, &lit);
            else ring(at, middle, 6.2f, lit.faint);
        }
        if (tap(p, THING(ON_NOTE, i), t)) {
            p->choice = i;
            ada_open_note(&p->a, i, 0);
        }
    }
    if (p->upright) draw_quotation(p, (Rectangle){r.x, top + all + 4, r.width, quotation - 12});
    else draw_quotation(p, (Rectangle){r.x + list_w + 22, r.y + 2, r.width - list_w - 22, r.height - 14});
}

/* ---- a frame ---- */

/* The colours go over into those of the game that this is about. */
static void change_dress(play *p)
{
    const theme *t = ada_theme(&p->a);
    if (p->a.screen == SCREEN_BUILDER && !strcmp(p->dressed, t->game) && p->dressed_at != p->a.changes) {
        /* What is changed there is seen at once. */
        p->now = p->to = dress_of(t);
        p->pattern = t->pattern;
        p->change = 1;
        p->dressed_at = p->a.changes;
    } else if (strcmp(p->dressed, t->game) || p->dressed_at != p->a.changes) {
        const bool first = !p->dressed[0];
        p->from = p->now;
        p->to = dress_of(t);
        p->pattern_from = p->pattern;
        p->pattern = t->pattern;
        p->change = 0;
        snprintf(p->dressed, sizeof p->dressed, "%s", t->game);
        p->dressed_at = p->a.changes;
        if (first) {
            p->now = p->from = p->to;
            p->pattern_from = p->pattern;
            p->change = 1;
        }
    }
    if (p->change < 1) {
        const float e = p->change = fminf(1, p->change + p->dt / 0.45f);
        const bool tabs = p->now.tabs;
        p->now = dress_between(&p->from, &p->to, e * e * (3 - 2 * e));
        if (tabs != p->now.tabs) p->widths_of = p->laid.of = NULL;     /* They were measured in another font. */
    }
}

/* Whoever is there leaves the desk as it is: what has been done here is in the log, and is read from there again. */
static bool sit_down(play *p, eventlog *log)
{
    const teacher *t = p->user == USER_ADA ? &ada_lovelace : p->user == USER_OTHER ? &p->other->teaches : &p->vacant;
    if (p->user == USER_OTHER && !p->other->describe(log)) return false;
    if (t->notes && !eventlog_begin(log, t->game)) return false;
    if (!ada_open(&p->a, log, t, NULL, false)) return false;
    if (p->user == USER_ADA && p->script.by) ada_scripts(&p->a, &p->script.by->is);
    return true;
}

void log_on(play *p, user who)
{
    eventlog *log = p->a.log;
    const char *look = p->a.course.n && p->a.course.notes[0].look[0] ? p->a.course.notes[0].look : p->a.teacher->look ? p->a.teacher->look : p->a.teacher->game;
    const bool music = p->a.music, keys = p->a.keys;
    user list[USERS];
    film_leave(p);
    games_close(p);
    script_close(p);
    if (p->user == USER_ADA) snprintf(p->vacant_look, sizeof p->vacant_look, "%s", look);        /* It begins with her. */
    p->vacant = (teacher){.game = p->vacant_look, .look = p->vacant_look, .opens = who == USER_PLAYER ? SCREEN_GAME : SCREEN_LOGON};
    ada_close(&p->a);
    eventlog_end(log);                             /* What somebody puts into the log himself comes after that. */
    p->last = p->user;
    p->user = who;
    if (!sit_down(p, log)) {
        /* If his things can't be brought here, it is she who comes. */
        ada_close(&p->a);
        p->user = USER_ADA;
        sit_down(p, log);
    }
    if (p->wears) ada_wear(&p->a, p->wears);
    if (!p->a.teacher->notes) {
        p->a.music = music;                        /* The log has what somebody has set at the desk of a teacher. Here these two stay as they are. */
        p->a.keys = keys;
    }
    if (p->user != USER_OTHER) hung_close();       /* It is large. */
    sources_open(p);
    p->music = p->user == USER_ADA ? p->hers : p->user == USER_OTHER ? p->of_his : NULL;
    page_free(&p->beside);
    passage_free(&p->passage);
    score_close(&p->score);
    p->hears = false;
    p->piano = 0;
    p->reads = false;
    help_close(p);                                 /* It is about other things there. */
    p->beside_of = p->heard_of = p->widths_of = p->laid.of = p->turned = NULL;
    p->whole = p->counted = p->row_shown = -1;
    p->choice = 0;
    /* On the sheet the name of the one who was there is chosen. */
    for (int i = users_here(p, list) - 1; i >= 0 && who == USER_NOBODY; i--)
        if (list[i] == p->last) p->choice = i;
    for (int i = 0; i < SCROLLS; i++) scroll_top(p, (scroll_name)i);
    if (p->trouble && p->user != USER_NOBODY) play_tell(p, p->trouble);
}

/* The window that the page is has been closed. A Note goes back into its folder, and the Builder to where it was opened. */
static void close_page(play *p)
{
    ada *a = &p->a;
    if (a->writing) written(p, false);
    if (a->screen == SCREEN_GAME && !p->plays[p->played].shut && game_shut(p, p->played)) return;
    if (a->screen == SCREEN_NOTES && a->note >= 0) ada_open_note(a, -1, 0);
    else ada_show(a, a->screen == SCREEN_BUILDER ? a->built_from : a->screen == SCREEN_MUSIC ? p->roll.from : SCREEN_DESKTOP);
}

static void go_back(play *p)
{
    ada *a = &p->a;
    if (p->menu) p->menu = false;
    else if (help_shown(p) && (help_above(p) || (p->whole < 0 && !a->choosing && !p->outline))) help_close(p);
    else if (p->whole >= 0) p->whole = -1;
    else if (a->choosing) ada_choose(a, false);
    else if (a->writing) written(p, false);
    else if (p->outline) p->outline = false;
    else if (a->screen == SCREEN_EXPLORER && film_back(p)) return;
    else if (a->screen == SCREEN_SHELF && p->upright && a->reader.row >= 0) a->reader.row = -1;
    else if (a->screen == SCREEN_SHELF && a->reader.shows != READER_BOOKS) reader_books(&a->reader, a->db);
    else if (a->screen == SCREEN_ROOM && room_back(p)) return;
    else if (a->screen != SCREEN_DESKTOP) close_page(p);
    else if (p->stays) return;
    else if (p->now.windows) ask_first(p, DECIDE_LEAVE);
    else p->over = true;
}

void play_frame(play *p, const input *in, bool draw, bool live)
{
    ada *a = &p->a;
    Camera2D camera = {{0, 0}, {0, 0}, 0, p->zoom};
    Rectangle room;
    screen before;
    int note_before, card_before, about = -1;
    bool helped = false;
    input once = *in;
    if (p->next) log_on(p, (user)(p->next - 1));
    p->next = 0;
    if (p->goes_to_room && p->user == USER_OTHER && p->other->teaches.room) ada_show(a, SCREEN_ROOM);
    p->goes_to_room = false;
    before = a->screen;
    note_before = a->note;
    card_before = a->card;
    p->in = &once;
    p->draw = draw;
    p->live = live;
    p->dt = in->seconds > 0.1f ? 0.1f : in->seconds;
    p->seconds += p->dt;
    p->heard_key = p->heard_punch = p->closes = false;
    p->message[0] = 0;
    ada_tick(a, a->tick + 1, !live);
    paint_quiet(!draw);
    type_quiet(!draw);
    type_of_desk(p);
    if (a->screen != (screen)p->counted) {
        p->events = ada_events(a, &p->games);
        p->counted = (int)a->screen;
    }

    keys_touch(p);
    keys_follow(p);
    follow_finger(p);
    if (p->pressed || once.pressed || once.letters[0]) p->news[0] = 0;     /* Somebody goes on. */
    windows_drag(p);
    if (p->decides) {
        /* First that. */
        if (key(p, KEY_Y) || key(p, KEY_ENTER) || key(p, KEY_KP_ENTER)) decide(p, true);
        else if (key(p, KEY_N) || key(p, KEY_ESCAPE)) decide(p, false);
        once.pressed = 0;
        once.letters[0] = 0;
    }
    if (key(p, KEY_ESCAPE) && (p->user != USER_NOBODY || a->screen == SCREEN_LOGON)) go_back(p);
    if (in->control && key(p, KEY_L) && can_end_session(p)) {
        end_session(p);
        once.pressed = 0;
    }
    if (help_keys(p)) {
        once.pressed = 0;
        once.letters[0] = 0;
    }
    if (!a->choosing) {
        icon list[ICONS];
        const int n = desk_icons(p, list);
        for (int i = 0; i < n && i < 6; i++)       /* F7 is a hint, and F8 to F10 are for windows. */
            if (key(p, KEY_F1 + i)) go_to(p, &list[i]);
        if (p->whole >= 0) {
            if (key(p, KEY_ENTER)) p->whole = -1;
        } else if (ada_writing(a)) desk_keys(p);
        else if (a->screen == SCREEN_EXPLORER) explorer_keys(p);
        else if (a->screen == SCREEN_SCRUBAPPED) scrubapped_keys(p);
        else if (a->screen == SCREEN_BUILDER) bench_keys(p);
        else if (a->screen == SCREEN_SHELF) shelf_keys(p);
        else if (a->screen == SCREEN_ROOM) room_keys(p);
        else if (a->screen == SCREEN_MUSIC) music_keys(p);
        else if (a->screen == SCREEN_SCRIPT) script_keys(p);
        else if (a->screen == SCREEN_GAME) game_keys(p);
    }
    /* A key that has led to another page does nothing on that one. */
    if (a->screen != before || a->note != note_before || a->card != card_before) once.pressed = 0;
    change_dress(p);

    p->keys_up += ((keys_wanted(p) ? 1.0f : 0.0f) - p->keys_up) * (1 - expf(-18 * p->dt));
    if (fabsf(p->keys_up - (keys_wanted(p) ? 1.0f : 0.0f)) < 0.01f) p->keys_up = keys_wanted(p) ? 1 : 0;
    if (p->keys_up <= 0) p->signs = p->shifted = false;             /* The next time they begin with the letters again. */
    p->keys_top = p->h - keys_height(p) * p->keys_up;

    if (draw) film_picture(p);
    games_picture(p);
    script_picture(p);
    world_picture(p);
    p->film.shown[0].session = p->film.shown[1].session = 0;       /* until the page wants to have them again */
    if (draw) BeginMode2D(camera);
    windows_begin(p);
    type_of_desk(p);
    p->under = a->choosing || p->whole >= 0 || p->outline || p->decides || p->menu || help_covers(p);
    box(0, 0, p->w, p->h, p->now.backdrop);
    if (p->change < 1) backdrop(p->w, p->h, &p->now, p->pattern_from, 1 - p->change, p->seconds);
    backdrop(p->w, p->h, &p->now, p->pattern, p->change, p->seconds);
    room = page_room(p);
    switch (a->screen) {
    case SCREEN_DESKTOP: draw_desktop(p); break;
    case SCREEN_NOTES:
        if (a->note < 0) draw_notes(p, room);
        else draw_note(p, room);
        break;
    case SCREEN_ENGINE: draw_engine(p, room); break;
    case SCREEN_EXPLORER: draw_explorer(p, room); break;
    case SCREEN_SCRUBAPPED: draw_scrubapped(p, room); break;
    case SCREEN_BUILDER: draw_builder(p, room); break;
    case SCREEN_SHELF: draw_shelf(p, room); break;
    case SCREEN_ROOM: draw_room(p, room); break;
    case SCREEN_MUSIC: draw_music(p, room); break;
    case SCREEN_SCRIPT: draw_script(p, room); break;
    case SCREEN_GAME: draw_games(p, room); break;
    case SCREEN_LOGON: draw_logon(p, room); break;
    default: break;
    }
    if (help_shown(p) && !help_above(p)) {
        draw_help(p, room);
        helped = true;
    }
    window_end(p);
    if (p->now.windows) {
        if (p->user != USER_NOBODY || a->screen == SCREEN_LOGON) about = draw_icons(p);
        if (p->upright && a->screen != SCREEN_DESKTOP && p->user != USER_NOBODY) draw_tabs(p);
    } else if (a->screen != SCREEN_DESKTOP) draw_bar(p);
    window_above(p);
    if (p->keys_up > 0) draw_keys(p);
    p->under = p->decides != DECIDE_NOTHING || help_covers(p);
    if (p->whole >= 0 && !draw_whole(p)) p->whole = -1;
    if (a->choosing && !draw_tokens(p)) ada_choose(a, false);
    if (p->outline && !draw_outline_sheet(p)) p->outline = false;
    p->under = p->decides != DECIDE_NOTHING;
    if (help_shown(p) && !helped) draw_help(p, room);
    p->under = false;
    if (p->menu) draw_menu(p);
    if (p->now.windows && (p->user != USER_NOBODY || a->screen == SCREEN_LOGON)) draw_message(p, about);
    windows_show(p);
    if (p->closes) close_page(p);
    if (a->screen != SCREEN_EXPLORER || ada_view(a) != AS_STREAM) film_leave(p);
    if (!p->down) ada_gone_back(a);
    games_on(p);
    script_on(p);
    if (draw) EndMode2D();
    p->in = NULL;

    if (a->screen != before || a->note != note_before || a->card != card_before) {
        /* Another page begins at its top, with the keys where one writes. On a phone its windows are in their places again, too, as there
         * is no room to leave one lying about. */
        for (int i = 0; i < SCROLLS; i++)
            if (i != SCROLL_HELP && (i != SCROLL_NOTES || a->note < 0)) scroll_top(p, (scroll_name)i);
        if (p->upright) windows_back(p, a->screen);
        p->turned = NULL;                          /* A text is open at its line again. */
        p->keys_open = a->keys && (a->screen == SCREEN_ENGINE ? !a->engine.asked : a->screen == SCREEN_NOTES && a->note >= 0 && a->card && !a->right && !a->notes.text.now.n);
        p->look_at_answer = p->look_at_hint = false;
        p->whole = -1;
        p->on = 0;
        if (a->screen != before) p->choice = a->screen == SCREEN_NOTES && a->note >= 0 ? a->note : a->screen == SCREEN_SHELF && a->reader.row >= 0 ? a->reader.row : 0;
        if (a->note < 0 && note_before >= 0) p->choice = note_before;
        p->outline = false;
        if (a->screen == SCREEN_BUILDER) bench_opens(p);
        p->stream.known = p->roll.known = false;
        p->look_at_entry = (a->screen == SCREEN_SCRUBAPPED && a->page) || (a->screen == SCREEN_EXPLORER && a->entry);
    }
}

/* ---- the rest of play.h ---- */

play *play_open(eventlog *log, int64_t (*horizon)(void), bool live)
{
    play *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->whole = -1;
    p->counted = -1;
    p->pulls_x = p->pulls_y = -1;
    /* Whoever has the log, the Builder needs what can be said in x-ui. */
    eventlog_describe(log, "x-ui", x_ui_schema);
    if (!type_open() || !paint_open() || !portrait_open(PORTRAIT_ADA, ada_lovelace_png, (int)ada_lovelace_png_size, false) || !ada_open(&p->a, log, &ada_lovelace, horizon, !live)) {
        play_close(p);
        return NULL;
    }
    play_size(p, 805, 536, 1);
    return p;
}

void play_close(play *p)
{
    if (!p) return;
    games_close(p);
    script_close(p);
    ada_close(&p->a);
    page_free(&p->beside);
    passage_free(&p->passage);
    score_close(&p->score);
    free(p->laid.tops);
    answer_free(&p->stream.summary);
    if (p->film.of) p->film.by->close(p->film.of);
    if (p->world.of) p->world.by->close(p->world.of);
    free(p->world.sizes);
    twin_free(&p->twin);
    free(p->twin_of);
    for (int i = 0; i < p->picture_count; i++) UnloadTexture(p->pictures[i].t);
    for (int i = 0; i < p->map_n; i++) UnloadTexture(p->map[i].t);
    type_close();
    portrait_close();
    hung_close();
    paint_close();
    free(p->copied);
    free(p);
}

bool play_upright(float width, float height) { return width < height * 0.95f || (width < 560 && width < height * 1.3f); }

void play_size(play *p, float width, float height, float density)
{
    /* It is laid out for about 805 by 536 points, or upright for 360 across, and larger where there is room. */
    const float w = width / density, h = height / density;
    float zoom;
    p->upright = play_upright(w, h);
    zoom = p->upright ? w / 360 : fminf(w / 805, h / 536);
    zoom = zoom < 0.72f ? 0.72f : zoom > (p->upright ? 1.35f : 1.5f) ? (p->upright ? 1.35f : 1.5f) : zoom;
    zoom *= density;
    p->zoom = zoom;
    p->w = width / zoom;
    p->h = height / zoom;
    p->keys_top = p->h;
    type_zoom(zoom);
    paint_zoom(zoom, density);
    paint_high(height);
}

void play_high(play *p, float height)
{
    (void)p;
    paint_high(height);
}

float play_zoom(const play *p) { return p->zoom; }
ada *play_ada(play *p) { return &p->a; }
bool play_over(const play *p) { return p->over; }
void play_stays(play *p) { p->stays = true; }
Color play_backdrop(const play *p) { return p->now.backdrop; }
bool play_heard_key(const play *p) { return p->heard_key; }
bool play_heard_punch(const play *p) { return p->heard_punch; }
void play_with(play *p, const struct music *m) { p->music = p->hers = m; }

/* It is in the line until somebody goes on, and later whenever the desktop is empty. Each user is told. */
void play_tell(play *p, const char *what)
{
    p->trouble = what;
    snprintf(p->news, sizeof p->news, "%s", what ? what : "");
}

int play_piano(const play *p) { return p->piano ? p->piano - 1 : p->user == USER_OTHER; }
bool play_piano_plays(const play *p) { return p->music && p->a.music; }

bool play_seeks(play *p, double *seconds)
{
    const bool seeks = p->seeks;
    *seconds = p->needle;
    p->seeks = false;
    return seeks;
}

bool play_strikes(play *p, int *pitch, int *loud, double *seconds)
{
    if (!p->strike_n) return false;
    *pitch = p->strikes[--p->strike_n].pitch;
    *loud = p->strikes[p->strike_n].loud;
    *seconds = p->strikes[p->strike_n].seconds;
    return true;
}

void play_wear(play *p, const char *look)
{
    p->wears = look;
    ada_wear(&p->a, look);
}

void play_show_stream(play *p)
{
    ada_show_as(&p->a, AS_STREAM);
    ada_show(&p->a, SCREEN_EXPLORER);
}

void play_show_music(play *p) { show_music(p, NULL, 0); }

void play_show_script(play *p)
{
    if (p->a.scripts) ada_show(&p->a, SCREEN_SCRIPT);
}

void play_go_to_room(play *p)
{
    p->goes_to_room = p->other != NULL;
    if (p->other && p->user != USER_OTHER) p->next = USER_OTHER + 1;
}

void play_colleague(play *p, const colleague *c, const struct music *m)
{
    p->other = c;
    p->of_his = m;
    portrait_open(PORTRAIT_OTHER, c->photo, c->photo_size, true);
}

void play_player(play *p, const playable *g)
{
    if (p->plays_n == GAMES) return;
    p->plays[p->plays_n].by = g;
    paint_game_sign((sign)(SIGN_GAME + p->plays_n++), g->sign, SIGN_ROWS);
}

void play_pictures(play *p, const picture *list, int n)
{
    for (int i = 0; i < n && p->picture_count < PICTURES; i++) {
        Image image = LoadImageFromMemory(".png", list[i].png, list[i].size);
        Texture2D t = {0};
        if (image.data) {
            t = LoadTextureFromImage(image);
            GenTextureMipmaps(&t);
            SetTextureFilter(t, t.mipmaps > 1 ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
            UnloadImage(image);
        }
        if (!t.id) continue;
        p->pictures[p->picture_count].name = list[i].name;
        p->pictures[p->picture_count++].t = t;
    }
}

void play_moments(play *p, const moments *m, bool at_once)
{
    p->film.of = m->open(p->a.log);
    p->film.by = p->film.of ? m : NULL;
    p->film.at_once = at_once;
}

void play_scripts(play *p, const scripting *s)
{
    p->script.by = s;
    if (p->user == USER_ADA) ada_scripts(&p->a, &s->is);
}

void play_world(play *p, const world_scene *w)
{
    p->world.of = w->open(p->a.log);
    p->world.by = p->world.of ? w : NULL;
}

void play_map(play *p, const map_tile *list, int n)
{
    for (int i = 0; i < n && p->map_n < MAP_TILES; i++) {
        Image all = LoadImageFromMemory(".png", list[i].png, list[i].size), image;
        Texture2D t;
        if (!all.data) continue;
        image = ImageFromImage(all, list[i].from);
        UnloadImage(all);
        t = LoadTextureFromImage(image);
        UnloadImage(image);
        if (!t.id) continue;
        GenTextureMipmaps(&t);
        SetTextureFilter(t, t.mipmaps > 1 ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
        p->map[p->map_n].letter = list[i].letter;
        p->map[p->map_n].level = list[i].level;
        p->map[p->map_n].much = list[i].much;
        p->map[p->map_n++].t = t;
    }
}

void play_paste(play *p, const char *text)
{
    editor *e = ada_editor(&p->a);
    char *plain, *to;
    if (!e || !text) return;
    /* In a text from another system a line can end in two signs, and the second one is enough. In a script two spaces stand for a tab. */
    plain = to = malloc(strlen(text) * 2 + 1);
    if (!plain) return;
    for (const char *from = text; *from; from++) {
        const bool tab = *from == '\t' && p->a.screen == SCREEN_SCRIPT;
        if (tab) *to++ = ' ';
        if (*from != '\r') *to++ = tab ? ' ' : *from;
    }
    *to = 0;
    editor_type(e, plain);
    free(plain);
    ada_edited(&p->a);
}

const char *play_copied(play *p)
{
    static char *given;
    free(given);
    given = p->copied;
    p->copied = NULL;
    return given;
}

const char *play_page(play *p) { return ada_page(&p->a); }
