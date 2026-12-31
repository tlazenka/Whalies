/*
 * The checkpoints of the interface, as Fossil shows its check-ins: a list with the latest at the top, and at its left a map with a line from
 * each to the one that it goes on from. One that is pressed twice is restored, and so is the one that is selected, by Enter. It has a window
 * under that of the scenes. What a checkpoint is: core/checkpoint.h. Where Fossil itself is there, a command opens the same in a browser.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define NODE 3.8f

static float row_high(const play *p) { return p->upright ? 44 : 35; }
static float first_high(const play *p) { return p->upright ? 32 : 25; }        /* like a scene */

static float all_of_it(const play *p) { return row_high(p) * (float)p->a.checkpoints.n + (p->a.checkpoints.n ? 6 : 0); }
float timeline_height(const play *p) { return first_high(p) + all_of_it(p); }

void timeline_save(play *p)
{
    ada_save_checkpoint(&p->a);
    p->checkpoint = p->a.checkpoints.base + 1;
    p->look_at_checkpoint = true;
}

/* Save, or a checkpoint */
static void press(play *p, int which)
{
    if (!which) {
        timeline_save(p);
        return;
    }
    ada_restore_checkpoint(&p->a, which - 1);
    p->look_at_checkpoint = true;
    p->outline = false;                            /* On a phone the list was in front of what has changed now. */
}

/* The commands above the list: Save, with a dot if something has been changed since, and Timeline, if there is Fossil to show it. True if it is
 * Save that is pressed. */
static bool draw_commands(play *p, Rectangle r)
{
    const ada *a = &p->a;
    const dress *d = &p->now;
    const bool here = p->pane == PANE_CHECKPOINTS && !p->checkpoint && p->by == BY_KEYS, windows = d->windows;
    const float em = p->upright ? 16 : 14.5f, base = r.y + r.height / 2 + type_cap(FACE_TEXT, em) / 2;
    const float wide = ada_has_timeline(a) ? type_width(FACE_TEXT, em, LOCAL(COMMAND_TIMELINE), -1) + 18 : 0;
    const Rectangle save = {r.x, r.y, r.width - wide, r.height}, timeline = {r.x + r.width - wide, r.y, wide, r.height};
    const Color ink = windows ? d->ink : d->accent, lit = mixed(d->paper, d->ink, 0.12f), on = here && windows ? chosen_ink(d) : ink;
    if (here) box(save.x, save.y, save.width, save.height, windows ? chosen_paper(d) : mixed(d->paper, d->accent, 0.16f));
    else if (hover(p, save)) box(save.x, save.y, save.width, save.height, lit);
    type_draw(FACE_TEXT, em, LOCAL(COMMAND_SAVE_CHECKPOINT), -1, save.x + 9, base, on);
    if (a->checkpoints.changed) disc(save.x + 19 + type_width(FACE_TEXT, em, LOCAL(COMMAND_SAVE_CHECKPOINT), -1), r.y + r.height / 2, 3.2f, on);
    help_check(p, WINDOW_CHECKPOINTS, LOCAL(COMMAND_SAVE_CHECKPOINT), LOCAL(KEY_CTRL_S));
    if (wide > 0) {
        if (hover(p, timeline)) box(timeline.x, timeline.y, timeline.width, timeline.height, lit);
        type_draw(FACE_TEXT, em, LOCAL(COMMAND_TIMELINE), -1, timeline.x + 9, base, ink);
        help_check(p, WINDOW_CHECKPOINTS, LOCAL(COMMAND_TIMELINE), LOCAL(KEY_CTRL_T));
        if (tap(p, THING(ON_BUTTON, 102), timeline)) ada_open_timeline(&p->a);
    }
    if (a->checkpoints.n) box(r.x, r.y + r.height - 1, r.width, 1, line_on(d));
    return tap(p, THING(ON_CHECKPOINT, 0), save);
}

void draw_timeline(play *p, Rectangle r)
{
    const ada *a = &p->a;
    const checkpoints *c = &a->checkpoints;
    const dress *d = &p->now;
    const float each = row_high(p), first = first_high(p), em = p->upright ? 16 : 14.5f, small = p->upright ? 13 : 12;
    const float between = c->rails > 4 ? 27 / (float)(c->rails - 1) : 9, left = r.x + 13, text = left + between * fmaxf(0, (float)c->rails - 1) + 11;
    float top;
    int pressed = draw_commands(p, (Rectangle){r.x, r.y, r.width, first}) ? 0 : -1;
    if (p->checkpoint > c->n) p->checkpoint = 0;
    r = (Rectangle){r.x, r.y + first, r.width, fmaxf(0, r.height - first)};
    if (d->windows && c->n) r = window_scroll(p, SCROLL_CHECKPOINTS, r, false);
    if (p->look_at_checkpoint) {
        const float at = each * (float)(c->n - (p->checkpoint ? p->checkpoint : c->base + 1));
        scroll_to(p, SCROLL_CHECKPOINTS, at, at + each, r.height);
    }
    p->look_at_checkpoint = false;
    top = r.y - scrolled(p, SCROLL_CHECKPOINTS, r, all_of_it(p), false);
    clip(r);
#define MIDDLE(i) (top + each * (float)(c->n - 1 - (i)) + each * 0.3f)
    /* the map, and what is on it */
    for (int i = 0; i < c->n; i++) {
        const checkpoint *it = &c->list[i], *from = it->parent >= 0 ? &c->list[it->parent] : NULL;
        const float x = left + between * (float)it->rail, before = from ? left + between * (float)from->rail : x;
        if (!from) continue;
        box(x - 0.5f, MIDDLE(i), 1, MIDDLE(it->parent) - MIDDLE(i), line_on(d));
        box(fminf(x, before) - 0.5f, MIDDLE(it->parent) - 0.5f, fabsf(x - before) + 1, 1, line_on(d));
    }
    for (int i = c->n - 1; i >= 0; i--) {
        const checkpoint *it = &c->list[i];
        const float x = left + between * (float)it->rail, y = MIDDLE(i), beside = text - 4;
        const Rectangle at = {r.x, y - each * 0.3f, r.width, each}, words = {beside, at.y, r.x + r.width - beside, each};
        const bool here = p->pane == PANE_CHECKPOINTS && p->checkpoint == i + 1;
        const Color ink = here && d->windows ? chosen_ink(d) : d->ink, soft = here && d->windows ? chosen_ink(d) : d->soft;
        char when[40];
        if (at.y > r.y + r.height || at.y + each < r.y) continue;
        if (here) box(words.x, words.y, words.width, each - 1, d->windows ? chosen_paper(d) : mixed(d->paper, d->accent, 0.16f));
        else if (inside(r, p->mouse_x, p->mouse_y) && hover(p, at)) box(words.x, words.y, words.width, each - 1, mixed(d->paper, d->ink, 0.12f));
        disc(x, y, NODE, d->windows ? d->ink : d->accent);
        if (i != c->base) disc(x, y, NODE - 1.3f, d->paper);
        draw_name(FACE_TEXT, em, it->comment, text, y + type_cap(FACE_TEXT, em) / 2, r.x + r.width - text - 5, ink, ink);
        snprintf(when, sizeof when, "%d  %s", i + 1, it->when);
        draw_name(FACE_TEXT, small, when, text, y + each * 0.4f + type_cap(FACE_TEXT, small) / 2, r.x + r.width - text - 5, soft, soft);
        if (inside(r, p->x, p->y) && tap(p, THING(ON_CHECKPOINT, i + 1), at)) pressed = i + 1;
    }
#undef MIDDLE
    clip_end();
    if (pressed < 0) return;
    p->pane = PANE_CHECKPOINTS;
    p->checkpoint = pressed;
    if (!pressed || twice(p, THING(ON_CHECKPOINT, pressed))) press(p, pressed);
    else p->a.checkpoint_says[0] = 0;
}

/* Up and down go through the list as it is on the screen: first the command, and then the latest. */
void timeline_key(play *p, int k)
{
    const int n = p->a.checkpoints.n, at = p->checkpoint ? n + 1 - p->checkpoint : 0, way = k == KEY_UP ? -1 : 1;
    if (k == KEY_ENTER || k == KEY_KP_ENTER) press(p, p->checkpoint);
    else if ((k == KEY_UP || k == KEY_DOWN) && at + way >= 0 && at + way <= n) {
        p->checkpoint = at + way ? n + 1 - at - way : 0;
        p->a.checkpoint_says[0] = 0;
        p->look_at_checkpoint = true;
    }
}

void say_checkpoint(play *p)
{
    const checkpoints *c = &p->a.checkpoints;
    if (p->a.checkpoint_says[0]) say(p, "%s", p->a.checkpoint_says);
    else if (p->checkpoint && p->checkpoint <= c->n && !p->upright) {          /* On a phone the list has all of the comment. */
        const checkpoint *it = &c->list[p->checkpoint - 1];
        char comment[90];
        size_t n = strlen(it->comment);
        if (n > sizeof comment - 4)                /* What is to be done is said as well. */
            for (n = sizeof comment - 4; n && ((unsigned char)it->comment[n] & 0xc0) == 0x80;) n--;
        snprintf(comment, sizeof comment, "%.*s%s", (int)n, it->comment, it->comment[n] ? "\xe2\x80\xa6" : "");
        say(p, p->by == BY_KEYS ? LOCAL(SAYS_CHECKPOINT_WITH_KEYS) : LOCAL(SAYS_CHECKPOINT), (long long)p->checkpoint, it->at, comment);
    } else say(p, "%s", p->by == BY_KEYS ? LOCAL(SAYS_KEYS_IN_THE_CHECKPOINTS) : LOCAL(SAYS_PRESS_A_CHECKPOINT));
}
