/*
 * The log without SQL: the Explorer, where a finger filters it, and Scrubapped, a document with statistics of it. Both are
 * drawn from the documents of the table ui: what the screens are called, whether the events are a list or pages, what an
 * event's fields are called, with which control each is shown, and what the tables and the charts are.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

static float counted(face f, float em, int64_t n, const char *one, const char *many, float x, float y, Color c, bool draw)
{
    /* 12 345 events */
    char digits[32], s[80];
    int k = 0;
    const int length = snprintf(digits, sizeof digits, "%lld", (long long)n);
    for (int i = 0; i < length; i++) {
        if (i && (length - i) % 3 == 0 && length > 4) k += snprintf(s + k, sizeof s - (size_t)k, "\xc2\xa0");
        s[k++] = digits[i];
    }
    snprintf(s + k, sizeof s - (size_t)k, " %s", n == 1 ? one : many);
    return draw ? type_draw(f, em, s, -1, x, y, c) : x + type_width(f, em, s, -1);
}

/* ---- a field, with the control that its document has for it ---- */

void draw_leaf(Rectangle r, const leaf *l, const dress *d, bool here, bool touched)
{
    const float base = r.y + (r.height + type_cap(FACE_TEXT, EM)) / 2, right = r.x + r.width - 14, middle = r.y + r.height / 2;
    const float indent = r.x + 14 + (float)l->depth * 14;
    float x, w, em;
    if (l->place.control == CONTROL_GROUP) {
        type_draw(FACE_BOLD, 14, l->place.label, -1, indent, base, d->soft);
        box(r.x + 14, r.y + r.height - 1, r.width - 28, 1, Fade(d->faint, 0.6f));
        return;
    }
    if (touched) box(r.x + 6, r.y, r.width - 12, r.height, Fade(d->faint, d->windows ? 0.25f : 0.4f));
    if (here) box(r.x + 6, r.y + 3, d->windows ? 4 : 3, r.height - 6, d->windows ? d->ink : d->accent);
    if (l->place.control == CONTROL_HIDDEN) {
        /* Only the Builder shows what is hidden, and shows it as that. */
        static const char *const hidden = "hidden";
        type_draw(FACE_TEXT, EM, l->place.label, -1, indent, base, mixed(d->soft, d->paper, 0.35f));
        type_draw(FACE_TEXT, 14, hidden, -1, right - type_width(FACE_TEXT, 14, hidden, -1), base, mixed(d->soft, d->paper, 0.35f));
        box(indent, r.y + r.height - 1, right - indent, 1, Fade(d->faint, 0.5f));
        return;
    }
    x = type_draw(FACE_TEXT, EM, l->place.label, -1, indent, base, d->soft);
    if (l->place.marker[0]) x = type_draw(FACE_TEXT, 12, l->place.marker, -1, x + 8, base - 5, d->accent);
    em = title_fit(FACE_BOLD, EM, l->shown, right - x - 14);
    switch (l->place.control) {
    case CONTROL_SEGMENTED:
        /* Every option has a circle, and that of the one that it is is filled. */
        w = 0;
        for (int i = 0; i < l->options; i++) w += type_width(FACE_TEXT, 14, l->option[i], -1) + 27;
        if (x + w + 10 < right) {
            float at = right - w + 8;
            for (int i = 0; i < l->options; i++) {
                if (i == l->chosen) hole(at + 5, middle, 5, d);
                else ring(at + 5, middle, 5, d->faint);
                at = type_draw(FACE_TEXT, 14, l->option[i], -1, at + 14, base, i == l->chosen ? d->ink : d->soft) + 13;
            }
            break;
        }
        type_draw(FACE_BOLD, em, l->shown, -1, right - type_width(FACE_BOLD, em, l->shown, -1), base, d->ink);
        break;
    case CONTROL_TOGGLE:
        w = type_width(FACE_BOLD, EM, l->shown, -1);
        type_draw(FACE_BOLD, EM, l->shown, -1, right - w, base, d->ink);
        if (l->value != 0) hole(right - w - 14, middle, 6, d);
        else ring(right - w - 14, middle, 6, d->soft);
        break;
    case CONTROL_STEPPER:
        w = type_width(FACE_BOLD, em, l->shown, -1);
        type_draw(FACE_BOLD, em, l->shown, -1, right - w, base, d->ink);
        if (l->value >= 1 && l->value <= 10 && x + (float)l->value * 10 + w + 24 < right)
            for (int i = 0; i < (int)l->value; i++) hole(right - w - 14 - (float)i * 10, middle, 3.4f, d);
        break;
    case CONTROL_SLIDER: {
        const double range = l->most - l->least;
        const float at = range > 0 ? (float)((l->value - l->least) / range) : 0;
        w = type_width(FACE_BOLD, em, l->shown, -1);
        type_draw(FACE_BOLD, em, l->shown, -1, right - w, base - 3, d->ink);
        box(indent, r.y + r.height - 5, right - indent, 1, d->faint);
        hole(indent + 4 + (right - indent - 8) * at, r.y + r.height - 5, 4, d);
        break;
    }
    case CONTROL_TEXT: {
        const int length = (int)strcspn(l->shown, "\n"), fits = type_fit(FACE_CODE, 13.5f, l->shown, length, right - x - 22);
        w = type_width(FACE_CODE, 13.5f, l->shown, fits);
        if (fits < length) w = type_width(FACE_CODE, 13.5f, l->shown, type_fit(FACE_CODE, 13.5f, l->shown, length, right - x - 30)) + 8;
        x = type_draw(FACE_CODE, 13.5f, l->shown, fits < length ? type_fit(FACE_CODE, 13.5f, l->shown, length, right - x - 30) : fits, right - w, base, d->ink);
        if (fits < length) type_draw(FACE_CODE, 13.5f, "\xe2\x80\xa6", -1, x, base, d->soft);
        break;
    }
    default: type_draw(FACE_BOLD, em, l->shown, -1, right - type_width(FACE_BOLD, em, l->shown, -1), base, d->ink);
    }
    if (l->place.control != CONTROL_SLIDER) box(indent, r.y + r.height - 1, right - indent, 1, Fade(d->faint, 0.5f));
}

/* The button under them has a row of its own, at a desk that has the Builder. */
static float leaves_height(const play *p, const entry *it) { return LEAF * (float)it->n + (has_icon(p, SCREEN_BUILDER) ? 46 : 8); }

/* A tap or a scrub on one of them changes the list that the entry is in. */
static void draw_leaves(play *p, float x, float y, float width, int index, const dress *d, Rectangle view)
{
    ada *a = &p->a;
    const entry *it;
    explorer_leaves(&a->explorer, a->db, &a->look, index);
    it = &a->explorer.list[index];
    for (int i = 0; i < it->n; i++) {
        const Rectangle r = {x, y + LEAF * (float)i, width, LEAF};
        const uint32_t thing = THING(ON_LEAF, i);
        const bool still = p->a.explorer.scrubbing;
        if (r.y > view.y + view.height || r.y + LEAF < view.y) continue;
        draw_leaf(r, &it->leaves[i], d, shows_choice(p) && !still && index == a->entry && a->leaf == i, held(p, thing) || hover(p, r));
        if (!inside(view, p->x, p->y) || p->under) continue;
        if (tap(p, thing, r)) {
            a->entry = index;
            ada_filter(a, index, i, false);
            return;
        }
        /* Sideways: from here on it is a scrub, and not a tap or a scroll. */
        if (p->down && p->moved && p->on == thing && p->pulls_y < 0 && !still && fabsf(p->x - p->start_x) > fabsf(p->y - p->start_y)) {
            a->entry = index;
            if (ada_scrub(a, index, i, false)) {
                p->scrub_keys = false;
                p->scrub_start = p->x;
                ada_scrub_to(a, 0);
            }
            p->on = 0;
            return;
        }
    }
    if (has_icon(p, SCREEN_BUILDER)) {
        const Rectangle r = {x + 14, y + LEAF * (float)it->n + 8, button_width(p, LOCAL(COMMAND_EDIT), "E"), 32};
        const bool out = !inside(view, p->x, p->y), keep = p->under;
        bool edit;
        p->under = keep || out;
        edit = button(p, THING(ON_BUTTON, 30), r, LOCAL(COMMAND_EDIT), "E", false);
        p->under = keep;
        if (!edit) return;
        a->entry = index;
        ada_build(a);
    }
}

/* ---- the Explorer ---- */

#define HELP_FOR_KEYS LOCAL(SAYS_KEYS_IN_A_LIST)

static void draw_filter_bar(play *p, Rectangle r)
{
    ada *a = &p->a;
    const explorer *e = &a->explorer;
    const dress *d = &p->now;
    const float base = r.y + (r.height + type_cap(FACE_TEXT, EM)) / 2;
    float right = r.x + r.width - 8, w;
    card(r, d, false, false);
    w = button_width(p, LOCAL(COMMAND_SQL), "S");
    right -= w;
    if (button(p, THING(ON_BUTTON, 10), (Rectangle){right, r.y + 6, w, r.height - 12}, LOCAL(COMMAND_SQL), "S", true)) {
        ada_take_sql(a);
        return;
    }
    w = button_width(p, LOCAL(COMMAND_FILTER), "F");
    right -= w + 8;
    if (button(p, THING(ON_BUTTON, 11), (Rectangle){right, r.y + 6, w, r.height - 12}, LOCAL(COMMAND_FILTER), "F", false)) ada_choose(a, true);
    if (e->filtered) {
        w = button_width(p, LOCAL(COMMAND_CLEAR), "C");
        right -= w + 8;
        if (button(p, THING(ON_BUTTON, 12), (Rectangle){right, r.y + 6, w, r.height - 12}, LOCAL(COMMAND_CLEAR), "C", false)) {
            ada_clear(a);
            return;
        }
        if (p->upright) {
            draw_name(FACE_BOLD, 14, e->filter.description, r.x + 12, r.y + 19, right - r.x - 18, d->ink, d->soft);
            counted(FACE_TEXT, 13, e->all, "event", "events", r.x + 12, r.y + 37, d->soft, true);
        } else {
            const float x = draw_name(FACE_BOLD, EM, e->filter.description, r.x + 16, base, right - r.x - 146, d->ink, d->soft);
            counted(FACE_TEXT, EM, e->all, "event", "events", x + 14, base, d->soft, true);
        }
    } else {
        const float x = counted(FACE_BOLD, p->upright ? 15 : EM, e->all, "event", "events", r.x + (p->upright ? 12 : 16), base, d->ink, true);
        const char *help = p->by == BY_KEYS ? HELP_FOR_KEYS : a->look.explorer.help;
        if (right - x > type_width(FACE_TEXT, 14, help, -1) + 40) type_draw(FACE_TEXT, 14, help, -1, x + 18, base, d->soft);
    }
}

/* While a finger scrubs, what it does is written large: the filter, and the SQL that it is. */
static void draw_scrub(play *p, Rectangle r)
{
    const explorer *e = &p->a.explorer;
    const dress *d = &p->now;
    const float w = fminf(r.width - 24, 520), h = p->upright ? 128 : 118;
    const Rectangle c = {r.x + (r.width - w) / 2, r.y + r.height - h - 8, w, h};
    const face f = lettering_of(ada_theme(&p->a));
    float em;
    if (!e->scrubbing || !e->filtered || e->at < 0) return;
    em = title_fit(f, 34, e->filter.description, w - 44);
    if (d->windows) box(c.x - 5, c.y - 5, c.width + 10, c.height + 10, d->ink);
    card(c, d, false, false);
    type_draw(f, em, e->filter.description, -1, c.x + 22, c.y + 44, d->ink);
    {
        char where[WHERE + 8];
        snprintf(where, sizeof where, "WHERE %s", e->filter.where);
        type_block(FACE_CODE, 14, where, c.x + 22, c.y + 53, w - 44, 19, 2, d->accent);
    }
    counted(FACE_TEXT, 15, e->all, "event", "events", c.x + 22, c.y + h - 14, d->soft, true);
    /* where the finger is among the values */
    if (e->count > 1) {
        const float from = c.x + w * 0.42f, to = c.x + w - 24, y = c.y + h - 19;
        box(from, y, to - from, 1, d->faint);
        if (e->count <= 40)
            for (int i = 0; i < e->count; i++) disc(from + (to - from) * (float)i / (float)(e->count - 1), y, 1.6f, d->faint);
        hole(from + (to - from) * (float)e->at / (float)(e->count - 1), y, 5.5f, d);
    }
}

float entry_height(const entry *it, float width) { return type_block_height(FACE_TEXT, EM, it->title, width - 34, 21, 2) + 33; }

void draw_entry(Rectangle r, const entry *it, const dress *d, bool here, bool above, bool below)
{
    const float high = entry_height(it, r.width) - 33, base = r.y + high + 23;
    const float caption = type_width(FACE_TEXT, 13, it->caption, -1), room = r.width - caption - 58;
    if (d->windows) {
        /* A line of a list. The one that is chosen is white on black. */
        const Color ink = here ? chosen_ink(d) : d->ink, soft = here && !d->tabs ? mixed(d->paper, d->ink, 0.2f) : d->soft;
        box(r.x, r.y, r.width, r.height, here ? chosen_paper(d) : d->paper);
        if (!here) box(r.x + 24, r.y + r.height - 1, r.width - 24, 1, d->faint);
        box(r.x + 9, r.y + 13, 7, 7, ink);
        if (!here) box(r.x + 10, r.y + 14, 5, 5, d->paper);
        type_block(FACE_TEXT, EM, it->title, r.x + 24, r.y + 7, r.width - 34, 21, 2, ink);
        draw_name(FACE_TEXT, 13, it->subtitle, r.x + 24, base, room, soft, soft);
        type_draw(FACE_TEXT, 13, it->caption, -1, r.x + r.width - 14 - caption, base, soft);
        return;
    }
    card(r, d, above, below);
    if (here) box(r.x, r.y, 4, r.height, d->accent);
    type_block(FACE_TEXT, EM, it->title, r.x + 24, r.y + 7, r.width - 34, 21, 2, d->ink);
    draw_name(FACE_TEXT, 13, it->subtitle, r.x + 24, base, room, d->soft, d->soft);
    type_draw(FACE_TEXT, 13, it->caption, -1, r.x + r.width - 24 - caption, base, d->soft);
}

/* One of the Explorer's, as high as it has to be */
static float height_of(play *p, int index, float width)
{
    explorer_row(&p->a.explorer, p->a.db, &p->a.look, index);
    return entry_height(&p->a.explorer.list[index], width);
}

static void draw_one(play *p, Rectangle r, int index, bool here, bool above, bool below)
{
    const entry *it = &p->a.explorer.list[index];
    dress d = dress_beside(&p->now, look_of(&p->a.look, it->game));
    if (held(p, THING(ON_ENTRY, index)) || hover(p, (Rectangle){r.x, r.y, r.width, entry_height(it, r.width)}))
        d.paper = d.windows ? here ? d.paper : mixed(d.paper, d.ink, 0.10f) : raised(&d, 0.3f);
    draw_entry(r, it, &d, here, above, below);
}

static void draw_pages(play *p, Rectangle r)
{
    ada *a = &p->a;
    const explorer *e = &a->explorer;
    dress d;
    float top, high;
    const Rectangle c = {r.x + (p->upright ? 0 : 60), r.y, r.width - (p->upright ? 0 : 120), r.height - 48};
    char which[60];
    const float foot = r.y + r.height - 40;
    high = height_of(p, a->entry, c.width);
    draw_one(p, c, a->entry, false, false, false);
    d = dress_beside(&p->now, look_of(&a->look, e->list[a->entry].game));
    explorer_leaves(&a->explorer, a->db, &a->look, a->entry);
    {
        const Rectangle view = {c.x, c.y + high + 4, c.width, c.height - high - 10};
        top = view.y - scrolled(p, SCROLL_LEAVES, view, leaves_height(p, &e->list[a->entry]), false);
        clip(view);
        draw_leaves(p, c.x + 6, top, c.width - 12, a->entry, &d, view);
        clip_end();
    }
    if (button(p, THING(ON_BUTTON, 20), (Rectangle){r.x + r.width / 2 - 110, foot, 60, 34}, "\xe2\x86\x90", NULL, false) && a->entry > 0) a->entry--;
    if (button(p, THING(ON_BUTTON, 21), (Rectangle){r.x + r.width / 2 + 50, foot, 60, 34}, "\xe2\x86\x92", NULL, false) && a->entry + 1 < e->n) a->entry++;
    snprintf(which, sizeof which, LOCAL(WHICH_OF), a->entry + 1LL, (long long)e->n);
    type_draw(FACE_TEXT, 15, which, -1, r.x + r.width / 2 - type_width(FACE_TEXT, 15, which, -1) / 2, foot + 22, p->now.on_backdrop);
}

/* On a desk the events are a list in one window, and what is in the one that is chosen is in another. Upright, or as pages, it is one. */
static void draw_explorer_windows(play *p, Rectangle r)
{
    ada *a = &p->a;
    explorer *e = &a->explorer;
    const dress *d = &p->now;
    const bool pages = ada_view(a) == AS_PAGES;
    const float list_w = p->upright || pages ? r.width : roundf(r.width * 0.54f), gap = 12;
    window w = window_open(p, WINDOW_LOG, (Rectangle){r.x, r.y, list_w, r.height});
    bool sql, filter, clear, stream, before = false, after = false;
    char all_of_them[80];
    window_close(p, &w);
    sql = has_icon(p, SCREEN_ENGINE) && window_command(p, &w, THING(ON_BUTTON, 10), LOCAL(COMMAND_SQL), "S");
    filter = window_command(p, &w, THING(ON_BUTTON, 11), LOCAL(COMMAND_FILTER), "F");
    stream = window_command(p, &w, THING(ON_BUTTON, 13), LOCAL(COMMAND_STREAM), "T");
    clear = e->filtered && window_command(p, &w, THING(ON_BUTTON, 12), LOCAL(COMMAND_CLEAR), "C");
    if (pages && e->n) {
        after = window_command(p, &w, THING(ON_BUTTON, 21), "\xe2\x86\x92", NULL);
        before = window_command(p, &w, THING(ON_BUTTON, 20), "\xe2\x86\x90", NULL);
        snprintf(all_of_them, sizeof all_of_them, LOCAL(EVENT_WHICH), a->entry + 1LL, (long long)e->n);
    } else snprintf(all_of_them, sizeof all_of_them, LOCAL_FOR(e->all, EVENT_MANY), (long long)e->all);
    window_title(p, &w, a->look.explorer.title);
    if (e->filtered) say(p, LOCAL(SAYS_FILTERED), all_of_them, e->filter.description);
    else say(p, "%s. %s", all_of_them, p->by == BY_KEYS ? HELP_FOR_KEYS : a->look.explorer.help);
    if (sql) {
        ada_take_sql(a);
        return;
    }
    if (filter) ada_choose(a, true);
    if (stream) {
        ada_show_as(a, AS_STREAM);
        return;
    }
    if (clear) {
        ada_clear(a);
        return;
    }
    if (before && a->entry > 0) a->entry--;
    if (after && a->entry + 1 < e->n) a->entry++;
    if (!e->n) {
        type_block(FACE_TEXT, EM, a->look.explorer.empty, w.in.x + 16, w.in.y + 14, w.in.width - 32, 23, 0, d->ink);
        return;
    }
    if (pages) {
        const float high = height_of(p, a->entry, w.in.width);
        const Rectangle rest = {w.in.x, w.in.y + high, w.in.width, w.in.height - high};
        Rectangle view;
        dress of;
        draw_one(p, w.in, a->entry, false, false, false);
        of = dress_beside(d, look_of(&a->look, e->list[a->entry].game));
        explorer_leaves(e, a->db, &a->look, a->entry);
        view = window_scroll(p, SCROLL_LEAVES, rest, false);
        clip(view);
        draw_leaves(p, view.x, view.y - scrolled(p, SCROLL_LEAVES, view, leaves_height(p, &e->list[a->entry]), false), view.width, a->entry, &of, view);
        clip_end();
        return;
    }
    {
        const Rectangle view = window_scroll(p, SCROLL_LOG, w.in, false);
        float all = 0, y, open_h = 0;
        for (int i = 0; i < e->n; i++) {
            const float h = e->list[i].title ? height_of(p, i, view.width) : 54;
            if (i == a->entry && p->upright) {
                explorer_leaves(e, a->db, &a->look, i);
                open_h = leaves_height(p, &e->list[i]) + 6;
                all += open_h;
            }
            if (i == a->entry && p->look_at_entry) scroll_to(p, SCROLL_LOG, all - open_h - 8, all + h + 8, view.height);
            all += h;
        }
        p->look_at_entry = false;
        y = view.y - scrolled(p, SCROLL_LOG, view, all, false);
        clip(view);
        for (int i = 0; i < e->n && y < view.y + view.height; i++) {
            float h = e->list[i].title ? height_of(p, i, view.width) : 54;
            const float more = i == a->entry && p->upright ? open_h : 0;
            if (y + h + more > view.y - 20) {
                h = height_of(p, i, view.width);
                draw_one(p, (Rectangle){view.x, y, view.width, h}, i, i == a->entry, false, false);
                if (inside(view, p->x, p->y) && tap(p, THING(ON_ENTRY, i), (Rectangle){view.x, y, view.width, h})) {
                    a->entry = i;
                    a->leaf = -1;
                    scroll_top(p, SCROLL_LEAVES);
                }
                if (more > 0) {
                    const dress of = dress_beside(d, look_of(&a->look, e->list[i].game));
                    const int64_t id = e->list[i].id;
                    draw_leaves(p, view.x + 6, y + h, view.width - 8, i, &of, view);
                    if (i >= e->n || e->list[i].id != id) break;           /* a tap or a scrub has changed the list */
                    box(view.x, y + h + more - 1.5f, view.width, 1.5f, line_on(d));
                }
            }
            y += h + more;
        }
        clip_end();
    }
    if (!p->upright && e->n) {
        const dress of = dress_beside(d, look_of(&a->look, e->list[a->entry].game));
        float high;
        Rectangle in;
        explorer_leaves(e, a->db, &a->look, a->entry);
        high = fminf(r.height, leaves_height(p, &e->list[a->entry]) + window_head(p) + 6);
        w = window_open(p, WINDOW_PROPERTIES, (Rectangle){r.x + list_w + gap, r.y, r.width - list_w - gap, high});
        window_title(p, &w, LOCAL(WINDOW_PROPERTIES_NAME));
        in = window_scroll(p, SCROLL_LEAVES, w.in, false);
        clip(in);
        draw_leaves(p, in.x, in.y - scrolled(p, SCROLL_LEAVES, in, leaves_height(p, &e->list[a->entry]), false), in.width, a->entry, &of, in);
        clip_end();
    }
}

void draw_explorer(play *p, Rectangle r)
{
    ada *a = &p->a;
    explorer *e = &a->explorer;
    const float bar = p->upright ? 46 : 44, gap = 8;
    const Rectangle room = {r.x, r.y + bar + 10, r.width, r.height - bar - 10};

    /* The scrub that is going on, whatever has become of the card that it began on */
    if (e->scrubbing && !p->scrub_keys) {
        if (p->down) ada_scrub_to(a, (int)lroundf((p->x - p->scrub_start) / SCRUB_STEP));
        else ada_scrub_end(a, false);
    } else if (e->scrubbing) {
        p->scrub_quiet += p->dt;
        if (p->scrub_quiet > 0.7f) ada_scrub_end(a, true);
    }
    if (a->entry >= e->n) a->entry = e->n ? e->n - 1 : 0;

    if (p->now.windows) {
        if (ada_view(a) == AS_STREAM) draw_stream(p, r);
        else draw_explorer_windows(p, r);
        window_above(p);
        if (a->screen == SCREEN_EXPLORER) draw_scrub(p, r);
        return;
    }
    draw_filter_bar(p, (Rectangle){r.x, r.y, r.width, bar});
    if (a->screen != SCREEN_EXPLORER) return;
    if (!e->n) {
        card((Rectangle){room.x, room.y, room.width, 60}, &p->now, false, false);
        type_draw(FACE_TEXT, EM, a->look.explorer.empty, -1, room.x + 26, room.y + 35, p->now.ink);
        return;
    }
    if (ada_view(a) == AS_PAGES) draw_pages(p, room);
    else {
        const float list_w = p->upright ? room.width : roundf(room.width * 0.5f);
        const Rectangle view = {room.x - 4, room.y, list_w + 8, room.height};
        float all = 4, y, open_h = 0;
        /* How high the cards are is only known of those that have been read. The rest are taken for as high as most. */
        for (int i = 0; i < e->n; i++) {
            const float h = e->list[i].title ? height_of(p, i, list_w) : 54;
            if (i == a->entry && p->upright) {
                explorer_leaves(e, a->db, &a->look, i);
                open_h = leaves_height(p, &e->list[i]) + 2;
                all += open_h;
            }
            if (i == a->entry && p->look_at_entry) scroll_to(p, SCROLL_LOG, all - open_h - 8, all + h + 8, room.height);
            all += h + gap;
        }
        p->look_at_entry = false;
        y = room.y + 2 - scrolled(p, SCROLL_LOG, view, all, false);
        clip((Rectangle){room.x - 4, room.y - 2, list_w + 8, room.height + 4});
        for (int i = 0; i < e->n && y < room.y + room.height; i++) {
            float h = e->list[i].title ? height_of(p, i, list_w) : 54;
            const float more = i == a->entry && p->upright ? open_h : 0;
            if (y + h + more > room.y - 20) {
                const float seen = height_of(p, i, list_w);
                const Rectangle c = {room.x, y, list_w, seen + more};
                h = seen;
                draw_one(p, c, i, i == a->entry && (!p->upright || shows_choice(p)), i > 0, i < e->n - 1);
                if (i < e->n - 1)
                    for (int side = 0; side < 2; side++) cord(side ? c.x + c.width - card_lace() : c.x + card_lace(), c.y + c.height - 8, c.y + c.height + gap + 1, &p->now);
                if (inside(view, p->x, p->y) && tap(p, THING(ON_ENTRY, i), (Rectangle){c.x, c.y, c.width, seen})) {
                    a->entry = i;
                    a->leaf = -1;
                    scroll_top(p, SCROLL_LEAVES);
                }
                if (more > 0) {
                    const dress d = dress_beside(&p->now, look_of(&a->look, e->list[i].game));
                    const int64_t id = e->list[i].id;
                    draw_leaves(p, c.x + 4, y + seen, c.width - 8, i, &d, view);
                    if (i >= e->n || e->list[i].id != id) break;           /* a tap or a scrub has changed the list */
                }
            }
            y += h + more + gap;
        }
        clip_end();
        if (!p->upright && e->n) {
            /* What is in the event that is chosen, beside the list */
            const float x = room.x + list_w + 18, w = room.width - list_w - 18;
            const dress d = dress_beside(&p->now, look_of(&a->look, e->list[a->entry].game));
            Rectangle c;
            explorer_leaves(e, a->db, &a->look, a->entry);
            c = (Rectangle){x, room.y + 2, w, fminf(room.height - 6, leaves_height(p, &e->list[a->entry]) + 18)};
            card(c, &d, false, false);
            {
                const Rectangle inner = {c.x, c.y + 8, c.width, c.height - 16};
                const float top = inner.y - scrolled(p, SCROLL_LEAVES, inner, leaves_height(p, &e->list[a->entry]), false);
                clip(inner);
                draw_leaves(p, c.x + 4, top, c.width - 8, a->entry, &d, inner);
                clip_end();
            }
        }
    }
    draw_scrub(p, room);
}

static bool can_scrub(const leaf *l) { return l->place.control != CONTROL_GROUP && l->place.control != CONTROL_TEXT && l->type != CELL_NULL; }

void explorer_keys(play *p)
{
    ada *a = &p->a;
    explorer *e = &a->explorer;
    const entry *it;
    if (a->choosing) return;
    if (key(p, KEY_F) || key(p, KEY_SLASH)) {
        ada_choose(a, true);
        return;
    }
    if (key(p, KEY_S) && has_icon(p, SCREEN_ENGINE)) {
        ada_take_sql(a);
        return;
    }
    if (key(p, KEY_E) && has_icon(p, SCREEN_BUILDER) && !stream_ahead(p)) {
        ada_build(a);
        return;
    }
    if (key(p, KEY_C) || key(p, KEY_BACKSPACE)) ada_clear(a);
    if (p->now.windows && stream_keys(p)) return;
    if (!e->n) return;
    if (a->entry >= e->n) a->entry = e->n - 1;
    explorer_leaves(e, a->db, &a->look, a->entry);
    it = &e->list[a->entry];
    for (int i = 0; i < p->in->pressed; i++) {
        const int k = p->in->keys[i], way = k == KEY_LEFT || k == KEY_UP ? -1 : 1;
        if (k == KEY_UP || k == KEY_DOWN) {
            if (e->scrubbing) ada_scrub_end(a, true);
            it = &e->list[a->entry];
            if (a->leaf < 0) {
                if (a->entry + way >= 0 && a->entry + way < e->n) a->entry += way;
                scroll_top(p, SCROLL_LEAVES);
                p->look_at_entry = true;
            } else {
                int to = a->leaf + way;
                while (to >= 0 && to < it->n && !can_scrub(&it->leaves[to])) to += way;
                if (to < 0) a->leaf = -1;
                else if (to < it->n) a->leaf = to;
                scroll_to(p, SCROLL_LEAVES, LEAF * (float)a->leaf, LEAF * (float)(a->leaf + 1), 200);
            }
        } else if (k == KEY_LEFT || k == KEY_RIGHT) {
            if (a->leaf < 0) {
                if (way > 0)
                    for (int to = 0; to < it->n && a->leaf < 0; to++)
                        if (can_scrub(&it->leaves[to])) a->leaf = to;
                return;
            }
            if (!e->scrubbing) {
                if (!ada_scrub(a, a->entry, a->leaf, true)) return;
                p->scrub_keys = true;
                p->scrub_start = 0;
            }
            p->scrub_start += (float)way;
            if ((int)p->scrub_start + e->start < 0) p->scrub_start = -(float)e->start;
            if ((int)p->scrub_start + e->start >= e->count) p->scrub_start = (float)(e->count - 1 - e->start);
            p->scrub_quiet = 0;
            ada_scrub_to(a, (int)p->scrub_start);
        } else if (k == KEY_ENTER || k == KEY_KP_ENTER) {
            if (e->scrubbing) ada_scrub_end(a, true);
            else if (a->leaf >= 0) ada_filter(a, a->entry, a->leaf, true);
            else
                for (int to = 0; to < it->n && a->leaf < 0; to++)
                    if (can_scrub(&it->leaves[to])) a->leaf = to;
            return;
        }
    }
}

/* ---- a filter from a list ---- */

bool draw_tokens(play *p)
{
    ada *a = &p->a;
    const dress *d = &p->now;
    const float m = p->upright ? 12 : 90, high = 34, gap = 8, em = 15.5f;
    Rectangle r = {m, p->upright ? 50 : 54, p->w - m * 2, p->h - (p->upright ? 62 : 108)}, view = {r.x + 16, r.y + 50, r.width - 32, r.height - 62};
    const float close_w = button_width(p, LOCAL(COMMAND_CLOSE), NULL);
    float x = 0, y = 0, top;
    int row = 0, rows[128], chosen = -1;
    /* where each goes, first, to know how high it all is */
    for (int i = 0; i < a->token_count && i < 128; i++) {
        const token *t = &a->tokens[i];
        const char *s = a->token_values ? t->shown : t->place.label;
        const float w = fminf(view.width, type_width(FACE_TEXT, em, s, -1) + 24 + (t->place.marker[0] && !a->token_values ? type_width(FACE_TEXT, 12, t->place.marker, -1) + 6 : 0)
                                              + (a->token_values ? 30 : 0));
        if (x > 0 && x + w > view.width) {
            x = 0;
            row++;
        }
        rows[i] = row;
        x += w + gap;
    }
    view.height = fminf(view.height, (float)(row + 1) * (high + gap));
    r.height = view.height + 66;
    if (d->windows) {
        const Rectangle at = window_where(p, WINDOW_FILTER, r);
        view.x += at.x - r.x;
        view.y += at.y - r.y;
        if (tap_beside(p, at)) return false;
    } else if (tap_beside(p, r)) return false;
    if (d->windows) {
        window w = window_open(p, WINDOW_FILTER, r);
        const bool close = window_command(p, &w, THING(ON_AWAY, 0), LOCAL(COMMAND_CLOSE), LOCAL(KEY_ESC));
        window_title(p, &w, a->token_values && a->token_count ? a->tokens[0].place.label : LOCAL(COMMAND_FILTER));
        say(p, "%s", a->token_values ? LOCAL(SAYS_SELECT_A_VALUE) : LOCAL(SAYS_SELECT_A_FIELD));
        if (close) return false;
    } else {
        box(0, 0, p->w, p->h, Fade(BLACK, 0.5f));
        card(r, d, false, false);
        type_draw(FACE_BOLD, 20, a->token_values && a->token_count ? a->tokens[0].place.label : LOCAL(COMMAND_FILTER), -1, r.x + 26, r.y + 33, d->ink);
    }
    top = view.y - scrolled(p, SCROLL_TOKENS, view, (float)(row + 1) * (high + gap), false);
    if (!a->token_count) type_draw(FACE_TEXT, EM, LOCAL(LOG_EMPTY), -1, view.x + 10, view.y + 24, d->soft);
    clip(view);
    x = 0;
    for (int i = 0; i < a->token_count && i < 128; i++) {
        const token *t = &a->tokens[i];
        const char *s = a->token_values ? t->shown : t->place.label;
        const float w = fminf(view.width, type_width(FACE_TEXT, em, s, -1) + 24 + (t->place.marker[0] && !a->token_values ? type_width(FACE_TEXT, 12, t->place.marker, -1) + 6 : 0)
                                              + (a->token_values ? 30 : 0));
        Rectangle c;
        const bool here = shows_choice(p) && a->token == i;
        if (i && rows[i] != rows[i - 1]) x = 0;
        y = top + (float)rows[i] * (high + gap);
        c = (Rectangle){view.x + x, y, w, high};
        if (d->windows) {
            plate(c, d->ink);
            plate((Rectangle){c.x + 1, c.y + 1, c.width - 2, c.height - 2}, here || held(p, THING(ON_TOKEN, i)) ? mixed(d->paper, d->ink, 0.25f) : hover(p, c) ? mixed(d->paper, d->ink, 0.12f) : d->paper);
        } else box(c.x, c.y, c.width, c.height, here ? mixed(d->paper, d->accent, 0.18f) : held(p, THING(ON_TOKEN, i)) || hover(p, c) ? mixed(d->paper, d->ink, 0.12f) : mixed(d->paper, d->faint, 0.32f));
        if (here && !d->windows) box(c.x, c.y + c.height - 2, c.width, 2, d->accent);
        {
            float at = type_draw(FACE_TEXT, em, s, type_fit(FACE_TEXT, em, s, -1, w - 20), c.x + 12, c.y + 22, d->ink);
            if (!a->token_values && t->place.marker[0]) type_draw(FACE_TEXT, 12, t->place.marker, -1, at + 6, c.y + 18, d->accent);
            if (a->token_values) {
                char n[24];
                snprintf(n, sizeof n, "%lld", (long long)t->events);
                type_draw(FACE_TEXT, 12, n, -1, at + 7, c.y + 22, d->soft);
            }
        }
        if (inside(view, p->x, p->y) && tap(p, THING(ON_TOKEN, i), c)) chosen = i;
        x += w + gap;
    }
    clip_end();
    if (key(p, KEY_RIGHT) || key(p, KEY_DOWN)) a->token = a->token_count ? (a->token + 1) % a->token_count : 0;
    if (key(p, KEY_LEFT) || key(p, KEY_UP)) a->token = a->token_count ? (a->token + a->token_count - 1) % a->token_count : 0;
    if (key(p, KEY_ENTER) || key(p, KEY_KP_ENTER)) chosen = a->token;
    if (a->token < a->token_count && a->token < 128) scroll_to(p, SCROLL_TOKENS, (float)rows[a->token] * (high + gap), (float)(rows[a->token] + 1) * (high + gap), view.height);
    if (!d->windows && button(p, THING(ON_AWAY, 0), (Rectangle){r.x + r.width - close_w - 16, r.y + 11, close_w, 32}, LOCAL(COMMAND_CLOSE), NULL, false)) return false;
    if (chosen >= 0) {
        ada_choose_token(a, chosen);
        scroll_top(p, SCROLL_TOKENS);
        return a->choosing;
    }
    return true;
}

/* ---- Scrubapped ---- */

enum { MOST_ROWS = 12 };                           /* so many of each are shown */
#define ROW 21.0f
#define SMALL_EM 14.5f

static bool is_number(const cell *c) { return c->type == CELL_INTEGER || c->type == CELL_REAL; }
static const char *said(const cell *c) { return c->type == CELL_NULL ? "NULL" : c->text; }

static void at_right(const char *s, float right, float base, float room, Color c)
{
    const float wide = type_width(FACE_TEXT, SMALL_EM, s, -1);
    draw_name(FACE_TEXT, SMALL_EM, s, wide > room ? right - room : right - wide, base, room, c, c);
}

/* A bar for each row, from 0 on, with its label before it and the number after it */
static void draw_bars(Rectangle r, const wrap *it, int rows, const dress *d)
{
    const table *t = &it->answer.rows;
    float labels = 0, numbers = 0, from, room;
    double most = 0;
    for (int i = 0; i < rows; i++) {
        labels = fmaxf(labels, type_width(FACE_TEXT, SMALL_EM, said(table_at(t, i, it->label)), -1));
        numbers = fmaxf(numbers, type_width(FACE_TEXT, SMALL_EM, said(table_at(t, i, it->number)), -1));
        most = fmax(most, table_at(t, i, it->number)->number);
    }
    labels = fminf(labels, r.width * 0.45f);
    from = r.x + labels + 8;
    room = r.x + r.width - from - numbers - 7;
    for (int i = 0; i < rows; i++) {
        const float y = r.y + ROW * (float)i, base = y + (ROW + type_cap(FACE_TEXT, SMALL_EM)) / 2;
        const float wide = most > 0 ? room * (float)(table_at(t, i, it->number)->number / most) : 0;
        at_right(said(table_at(t, i, it->label)), from - 8, base, labels, d->ink);
        box(from, y + 5, wide, ROW - 10, d->ink);
        type_draw(FACE_TEXT, SMALL_EM, said(table_at(t, i, it->number)), -1, from + wide + 7, base, d->ink);
    }
    box(from - 1, r.y + 1, 1, ROW * (float)rows - 2, d->ink);
}

/* One row is a list of its columns, each with its value */
static void draw_pairs(Rectangle r, const table *t, const dress *d)
{
    float y = r.y;
    for (int i = 0; i < t->columns; i++) {
        const float base = y + (ROW + type_cap(FACE_TEXT, SMALL_EM)) / 2;
        const float name = type_draw(FACE_TEXT, SMALL_EM, t->names[i], type_fit(FACE_TEXT, SMALL_EM, t->names[i], -1, r.width * 0.7f), r.x, base, d->ink);
        at_right(said(table_at(t, 0, i)), r.x + r.width, base, r.x + r.width - name - 14, d->ink);
        y += ROW;
        box(r.x, y - 1, r.width, 1, d->faint);
    }
}

static void draw_rows_of(Rectangle r, const table *t, int rows, const dress *d)
{
    float widths[ASK_COLUMNS], all = 0, gap, x = r.x;
    for (int i = 0; i < t->columns; i++) {
        widths[i] = type_width(FACE_BOLD, SMALL_EM, t->names[i], -1);
        for (int row = 0; row < rows; row++) widths[i] = fmaxf(widths[i], type_width(FACE_TEXT, SMALL_EM, said(table_at(t, row, i)), -1));
        all += widths[i];
    }
    /* What doesn't fit is taken from the widest. */
    while (all + 14 * (float)(t->columns - 1) > r.width) {
        int widest = 0;
        for (int i = 1; i < t->columns; i++)
            if (widths[i] > widths[widest]) widest = i;
        if (widths[widest] <= 24) break;
        widths[widest] -= 4;
        all -= 4;
    }
    gap = t->columns > 1 ? fmaxf(14, (r.width - all) / (float)(t->columns - 1)) : 0;
    for (int i = 0; i < t->columns; i++) {
        const bool number = is_number(table_at(t, 0, i));
        for (int row = -1; row < rows; row++) {
            const float base = r.y + ROW * (float)(row + 1) + (ROW + type_cap(FACE_TEXT, SMALL_EM)) / 2;
            const char *s = row < 0 ? t->names[i] : said(table_at(t, row, i));
            const face f = row < 0 ? FACE_BOLD : FACE_TEXT;
            const float wide = type_width(f, SMALL_EM, s, -1);
            draw_name(f, SMALL_EM, s, number && wide < widths[i] ? x + widths[i] - wide : x, base, widths[i] + 1, d->ink, d->ink);
        }
        x += widths[i] + gap;
    }
    for (int row = 0; row <= rows; row++) box(r.x, r.y + ROW * (float)(row + 1) - 1, r.width, 1, row ? d->faint : d->ink);
}

float draw_wrap(Rectangle r, const wrap *it, const dress *d, bool draw, Rectangle parts[WRAP_PARTS])
{
    const table *t = &it->answer.rows;
    const int rows = t->rows < MOST_ROWS ? t->rows : MOST_ROWS;
    const bool one = t->rows == 1 && !it->chart;
    const float title_h = type_block_height(FACE_BOLD, 16, it->title, r.width, 21, 2), rows_h = ROW * (float)(one ? t->columns : it->chart ? rows : rows + 1);
    const Rectangle in = {r.x, r.y + title_h + 6, r.width, rows_h};
    float high = title_h + 6 + (t->rows ? rows_h : 0);
    if (parts) {
        parts[WRAP_TITLE] = (Rectangle){r.x, r.y, r.width, title_h};
        parts[WRAP_ROWS] = in;
        parts[WRAP_SQL] = (Rectangle){0, 0, 0, 0};
    }
    if (draw) {
        type_block(FACE_BOLD, 16, it->title, r.x, r.y, r.width, 21, 2, d->ink);
        box(r.x, r.y + title_h + 1, r.width, 1.5f, line_on(d));
        if (!t->rows) return high;
        if (it->chart) draw_bars(in, it, rows, d);
        else if (one) draw_pairs(in, t, d);
        else draw_rows_of(in, t, rows, d);
    }
    if (t->all > rows) {
        char more[60];
        snprintf(more, sizeof more, LOCAL_FOR(t->all - rows, RESULT_MORE_ROWS_HERE), (long long)(t->all - rows));
        if (draw) type_draw(FACE_TEXT, 13, more, -1, r.x, r.y + high + 15, d->soft);
        high += 20;
    }
    return high;
}

/* The document from its top on: the games, and under each its tables and charts, two beside each other where there is room. Returns how high
 * it is. */
static float set_document(play *p, Rectangle in, float top, bool draw)
{
    ada *a = &p->a;
    const int n = a->wrapped.n, across = in.width > 520 ? 2 : 1;
    const float side = 16, gap = 30, each = (in.width - side * 2 - gap * (float)(across - 1)) / (float)across;
    const dress *d = &p->now;
    float y = 12;
    for (int i = 0; i < n;) {
        const wrap *it = &a->wrapped.list[i];
        const theme *t = look_of(&a->look, it->game);
        float high = 0;
        int in_row = 0;
        if (!i || strcmp(it->game, it[-1].game)) {
            if (i) y += 10;
            if (draw) type_block(FACE_BOLD, 20, t->title, in.x + side, top + y, in.width - side * 2, 26, 1, d->ink);
            y += 36;
        }
        while (in_row < across && i + in_row < n && !strcmp(a->wrapped.list[i + in_row].game, it->game)) {
            const int which = i + in_row;
            const Rectangle at = {in.x + side + (each + gap) * (float)in_row, top + y, each, 0};
            const float h = draw_wrap(at, &a->wrapped.list[which], d, draw && at.y < in.y + in.height && at.y + 400 > in.y, NULL);
            const Rectangle whole = {at.x - 9, at.y - 7, at.width + 18, h + 14};
            if (draw && which == a->page) frame(whole, 1.5f, d->tabs ? d->accent : d->ink);
            if (draw && inside(in, p->x, p->y) && tap(p, THING(ON_PAGE, which), whole)) a->page = which;
            if (draw && p->look_at_entry && which == a->page) scroll_to(p, SCROLL_DOCUMENT, y - (which ? 14 : 60), y + h + 16, in.height);
            high = fmaxf(high, h);
            in_row++;
        }
        y += high + 26;
        i += in_row;
    }
    return y;
}

void scrubapped_keys(play *p)
{
    ada *a = &p->a;
    const int before = a->page;
    if (!a->wrapped.n) return;
    if ((key(p, KEY_RIGHT) || key(p, KEY_DOWN) || key(p, KEY_TAB)) && a->page + 1 < a->wrapped.n) a->page++;
    if ((key(p, KEY_LEFT) || key(p, KEY_UP)) && a->page > 0) a->page--;
    if (key(p, KEY_HOME)) a->page = 0;
    if (key(p, KEY_END)) a->page = a->wrapped.n - 1;
    if (a->page != before) p->look_at_entry = true;
    if (key(p, KEY_PAGE_DOWN)) p->scrolls[SCROLL_DOCUMENT].at += 240;
    if (key(p, KEY_PAGE_UP)) p->scrolls[SCROLL_DOCUMENT].at -= 240;
    if (key(p, KEY_E)) ada_build(a);
    else if (key(p, KEY_S) || key(p, KEY_ENTER) || key(p, KEY_KP_ENTER)) ada_take_sql(a);
}

/* A document in a window, or on a sheet of paper. Its commands are for the table or the chart that is chosen. */
void draw_scrubapped(play *p, Rectangle r)
{
    ada *a = &p->a;
    const dress *d = &p->now;
    const int n = a->wrapped.n;
    Rectangle in, view;
    bool sql = false, edit = false;
    float all;
    if (a->page >= n) a->page = n ? n - 1 : 0;
    if (d->windows) {
        window w = window_open(p, WINDOW_DOCUMENT, r);
        window_close(p, &w);
        sql = n && window_command(p, &w, THING(ON_BUTTON, 100), LOCAL(COMMAND_SQL), "S");
        edit = n && window_command(p, &w, THING(ON_BUTTON, 101), LOCAL(COMMAND_EDIT), "E");
        window_title(p, &w, a->look.scrubapped.title);
        in = w.in;
    } else {
        card(r, d, false, false);
        in = (Rectangle){r.x + 8, r.y + 8, r.width - 16, r.height - 60};
        if (n) {
            const float w = button_width(p, LOCAL(COMMAND_SQL), "S"), edit_w = button_width(p, LOCAL(COMMAND_EDIT), "E"), y = r.y + r.height - 45;
            sql = button(p, THING(ON_BUTTON, 100), (Rectangle){r.x + r.width - w - 20, y, w, 33}, LOCAL(COMMAND_SQL), "S", true);
            edit = button(p, THING(ON_BUTTON, 101), (Rectangle){r.x + r.width - w - edit_w - 30, y, edit_w, 33}, LOCAL(COMMAND_EDIT), "E", false);
        }
    }
    if (!n) {
        say(p, "%s", LOCAL(SAYS_NO_STATISTICS));
        type_block(FACE_TEXT, EM, a->look.scrubapped.empty, in.x + 16, in.y + 14, in.width - 32, 23, 0, d->ink);
        return;
    }
    say(p, "%s", LOCAL(SAYS_SELECT_A_CHART));
    view = d->windows ? window_scroll(p, SCROLL_DOCUMENT, in, false) : in;
    all = set_document(p, view, 0, false);
    clip(view);
    set_document(p, view, view.y - scrolled(p, SCROLL_DOCUMENT, view, all, false), true);
    clip_end();
    p->look_at_entry = false;
    if (sql) ada_take_sql(a);
    else if (edit) ada_build(a);
}
