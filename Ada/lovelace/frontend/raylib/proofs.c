/*
 * The reading room: the sheet on the table, who sits around it, and the line that somebody is at. If two have changed the same line, both
 * versions are put before the one who came later, who says what becomes of them. All of this is in windows, whatever the look.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define VERSE 15.5f
#define VERSE_LINE 21.0f
#define NUMBER 32.0f                               /* so wide is the column with the numbers of the lines */
#define TURN 22.0f
#define SAID 21.0f
#define HEAD 21.0f                                 /* the line at the top of the sheet, with whose text it is */

/* Who has written that: a reader, or nobody since the printer */
static const char *whose(const char *by) { return by[0] ? by : LOCAL(NAME_PRINTER); }

/* ---- the sheet ---- */

static void say_beside(const room_line *l, char *to, size_t size) { snprintf(to, size, "%s: %s", whose(l->beside_by), l->beside); }

/* One of its lines. A verse that is too long is set in where it goes on. Returns how high it is. */
static float draw_sheet_line(play *p, int i, Rectangle in, float y, bool draw)
{
    const room *it = &p->a.room;
    const dress *d = &p->now;
    const room_line *l = &it->lines[i];
    const float left = NUMBER + (float)it->text.lines[i].indent * 13, wide = in.width - left - 10;
    const float one = type_width(FACE_TEXT, VERSE, l->text, -1), high = one <= wide ? VERSE_LINE : VERSE_LINE + type_block_height(FACE_TEXT, VERSE, "x", wide, VERSE_LINE, 0);
    char beside[ROOM_LINE + 60] = "";
    float all;
    int first = type_fit(FACE_TEXT, VERSE, l->text, -1, wide);
    if (one > wide) {
        int n = first;
        while (n && l->text[n] && l->text[n] != ' ') n--;
        first = n ? n : first;
    }
    all = one <= wide ? high : VERSE_LINE + type_block_height(FACE_TEXT, VERSE, l->text + first + (l->text[first] == ' '), wide - TURN, VERSE_LINE, 0);
    if (l->beside) say_beside(l, beside, sizeof beside);
    if (draw) {
        const bool mine = p->a.slip_line == i + 1;
        char number[12];
        float w;
        bool others = false;
        for (int k = 0; k < ROOM_CHAIRS; k++) others = others || (k != it->chair && it->chairs[k].taken && it->chairs[k].line == i + 1);
        snprintf(number, sizeof number, "%d", i + 1);
        w = type_width(FACE_TEXT, 13, number, -1);
        if (mine) box(in.x, y, in.width, all, Fade(d->accent, 0.13f));
        if (mine || l->version > 1) box(in.x, y, 3, all, d->accent);
        /* Where somebody else is, the number is white on black. */
        if (others) plate((Rectangle){in.x + NUMBER - 11 - w, y + 2, w + 7, VERSE_LINE - 4}, d->ink);
        type_draw(FACE_TEXT, 13, number, -1, in.x + NUMBER - 7.5f - w, y + (VERSE_LINE + type_cap(FACE_TEXT, 13)) / 2, others ? d->paper : mine ? d->ink : d->soft);
        type_draw(FACE_TEXT, VERSE, l->text, one <= wide ? -1 : first, in.x + left, y + (VERSE_LINE + type_cap(FACE_TEXT, VERSE)) / 2, d->ink);
        if (one > wide) type_block(FACE_TEXT, VERSE, l->text + first + (l->text[first] == ' '), in.x + left + TURN, y + VERSE_LINE, wide - TURN, VERSE_LINE, 0, d->ink);
        if (l->beside) type_block(FACE_TEXT, VERSE, beside, in.x + left + TURN, y + all, wide - TURN, VERSE_LINE, 0, d->soft);
    }
    return all + (l->beside ? type_block_height(FACE_TEXT, VERSE, beside, wide - TURN, VERSE_LINE, 0) : 0);
}

static float stanza(const room *it, int i) { return i && it->text.lines[i].part != it->text.lines[i - 1].part ? 12 : 0; }

static float sheet_height(play *p, float width)
{
    const room *it = &p->a.room;
    float all = 20 + HEAD;
    for (int i = 0; i < it->text.n; i++) all += stanza(it, i) + draw_sheet_line(p, i, (Rectangle){0, 0, width - 16, 0}, 0, false);
    return all + window_head(p) + 1.5f;
}

static void go_to(play *p, int line)
{
    ada_go_to_line(&p->a, line);
    if (line > 0) keys_come(p);
    else p->keys_open = false;
    p->look_at_entry = line > 0;
    p->heard_key = true;
}

static void draw_sheet(play *p, Rectangle r)
{
    ada *a = &p->a;
    room *it = &a->room;
    const dress *d = &p->now;
    window w = window_open(p, WINDOW_SHEET, r);
    const Rectangle in = window_scroll(p, SCROLL_PAGE, w.in, false);
    char head[80];
    float all = 10 + HEAD, y;
    int chosen = 0;
    bool next;
    window_close(p, &w);
    next = !it->left && window_command(p, &w, THING(ON_BUTTON, 20), LOCAL(COMMAND_NEXT_SHEET), NULL);
    window_title(p, &w, it->text.title);
    for (int i = 0; i < it->text.n; i++) {
        const float high = draw_sheet_line(p, i, in, 0, false);
        all += stanza(it, i);
        if (p->look_at_entry && a->slip_line == i + 1) scroll_to(p, SCROLL_PAGE, all - 30, all + high + 30, in.height);
        all += high;
    }
    p->look_at_entry = false;
    y = in.y + 10 - scrolled(p, SCROLL_PAGE, in, all + 10, false);
    clip(in);
    snprintf(head, sizeof head, LOCAL(ROOM_PROOF_SHEET), it->text.who);
    draw_name(FACE_TEXT, 13.5f, head, in.x + NUMBER, y + 12, in.width - NUMBER - 8, d->soft, d->soft);
    y += HEAD;
    for (int i = 0; i < it->text.n && y < in.y + in.height; i++) {
        const float high = draw_sheet_line(p, i, in, 0, false);
        y += stanza(it, i);
        if (y + high > in.y) {
            const Rectangle at = {in.x, y, in.width, high};
            if (a->slip_line != i + 1 && !it->clash.line && (hover(p, at) || held(p, THING(ON_FOUND, i)))) box(at.x, at.y, at.width, at.height, mixed(d->paper, d->ink, 0.08f));
            draw_sheet_line(p, i, in, y, true);
            if (inside(in, p->x, p->y) && tap(p, THING(ON_FOUND, i), at)) chosen = i + 1;
        }
        y += high;
    }
    clip_end();
    if (next) {
        ada_next_sheet(a);
        scroll_top(p, SCROLL_PAGE);
    } else if (chosen && chosen != a->slip_line && !it->clash.line) go_to(p, chosen);
}

/* ---- who is there ---- */

#define PLAN 104.0f

static float table_news(const play *p, char *to, size_t size, float wide)
{
    const room *it = &p->a.room;
    to[0] = 0;
    if (it->last.line) snprintf(to, size, LOCAL(ROOM_HAS_CHANGED), whose(it->last.by), (long long)it->last.line);
    else if (it->shared) snprintf(to, size, "%s", LOCAL(ROOM_ADD_A_READER));
    return to[0] ? type_block_height(FACE_TEXT, 14, to, wide, SAID, 2) + 8 : 0;
}

/* The table from above, with its chairs: one that is taken is black */
static void draw_plan(const play *p, Rectangle in)
{
    const room *it = &p->a.room;
    const dress *d = &p->now;
    const float wide = in.width, x = in.x, y = in.y + 26, table_h = PLAN - 66;
    box(x + 16, y + 9, wide - 32, table_h, d->ink);
    box(x + 17.5f, y + 10.5f, wide - 35, table_h - 3, d->paper);
    stipple((Rectangle){x + 17.5f, y + 10.5f, wide - 35, table_h - 3}, d->ink);
    box(x + wide / 2 - 10, y + 13, 20, table_h - 8, d->ink);
    box(x + wide / 2 - 8.5f, y + 14.5f, 17, table_h - 11, d->paper);
    for (int k = 0; k < 4; k++) box(x + wide / 2 - 6, y + 18 + (float)k * 5, 12, 1, d->ink);
    for (int i = 0; i < ROOM_CHAIRS; i++) {
        const bool below = i >= ROOM_CHAIRS / 2, mine = i == it->chair, taken = it->chairs[i].taken;
        const float each = (wide - 32) / (ROOM_CHAIRS / 2), middle = x + 16 + each * ((float)(i % (ROOM_CHAIRS / 2)) + 0.5f), top = below ? y + 9 + table_h + 2 : y - 4;
        const face f = taken ? FACE_BOLD : FACE_TEXT;
        char who[60];
        float em;
        if (mine) snprintf(who, sizeof who, "%s", LOCAL(NAME_YOU));
        else if (taken && it->chairs[i].line) snprintf(who, sizeof who, "%s: %d", it->chairs[i].name, it->chairs[i].line);
        else snprintf(who, sizeof who, "%s", it->chairs[i].name);
        box(middle - 11, top, 22, 9, mine ? d->accent : d->ink);
        if (!taken) box(middle - 9.5f, top + 1.5f, 19, 6, d->paper);
        em = title_fit(f, 13, who, each - 8);
        type_draw(f, em, who, -1, middle - type_width(f, em, who, -1) / 2, below ? top + 24 : top - 6, taken ? d->ink : d->soft);
    }
}

/* While somebody writes there is less room, and then it only says what has been written at it. */
static void draw_table(play *p, Rectangle r)
{
    ada *a = &p->a;
    window w = window_open(p, WINDOW_TABLE, r);
    const bool asks = ada_can_ask_along(a), sits = a->guest.at.db != NULL, whole = w.in.height >= PLAN;
    bool pressed = false;
    char label[60], news[200];
    snprintf(label, sizeof label, sits ? LOCAL(COMMAND_REMOVE_READER) : LOCAL(COMMAND_ADD_READER), a->teacher->name ? a->teacher->name : "");
    if (asks || sits) pressed = window_command(p, &w, THING(ON_BUTTON, 21), label, NULL);
    window_title(p, &w, LOCAL(HELP_READERS_NAME));
    clip(w.in);
    if (whole) draw_plan(p, w.in);
    if (table_news(p, news, sizeof news, w.in.width - 28) > 0) type_block(FACE_TEXT, 14, news, w.in.x + 14, w.in.y + (whole ? PLAN : 0) + 6, w.in.width - 28, SAID, 2, p->now.soft);
    clip_end();
    if (pressed) ada_ask_along(a, !sits);
}

/* ---- the line that somebody is at ---- */

static const char *slip_says(const play *p, char *to, size_t size)
{
    const ada *a = &p->a;
    const room *it = &a->room;
    if (a->slip_line && it->lines[a->slip_line - 1].version != a->slip_seen) {
        snprintf(to, size, LOCAL(ROOM_LINE_HAS_CHANGED), whose(it->lines[a->slip_line - 1].by), (long long)it->lines[a->slip_line - 1].version);
        return to;
    }
    if (a->room_says[0]) return a->room_says;
    if (a->slip_line) {
        snprintf(to, size, LOCAL(ROOM_THIS_IS_VERSION), (long long)a->slip_seen);
        return to;
    }
    if (!it->left) return LOCAL(ROOM_ALL_CORRECT);
    return LOCAL(ROOM_THIS_IS_A_PROOF);
}

static hand on_slip(void) { return (hand){FACE_TEXT, EM, 24, 14, false, LOCAL(FIELD_LINE), NULL}; }

static float slip_height(const play *p, float width)
{
    const ada *a = &p->a;
    const hand h = on_slip();
    char says[240];
    line lines[8];
    const float told = type_block_height(FACE_TEXT, EM, slip_says(p, says, sizeof says), width - window_sides(p) - 28, SAID + 2, 0) + 18;
    int n = a->slip_line ? type_lines(h.face, h.em, a->slip.now.s, width - window_sides(p) - 28, lines, 8) : 0;
    n = n > 8 ? 8 : n;
    return window_head(p) + 1.5f + (a->slip_line ? (float)(n < 2 ? 2 : n) * h.leading + 14 : 0) + told;
}

static void write_it(play *p)
{
    ada *a = &p->a;
    ada_write_line(a);
    p->heard_key = true;
    p->keys_open = false;                          /* On a phone there is more to be seen without the keys, and the next mistake is somewhere else. */
    if (a->room.clash.line) p->choice = 2;
}

static void draw_slip(play *p, Rectangle r)
{
    ada *a = &p->a;
    const room *it = &a->room;
    const dress *d = &p->now;
    window w = window_open(p, WINDOW_SLIP, r);
    Rectangle in = w.in;
    char title[60], says[240];
    const bool begun = a->slip_line && strcmp(a->slip.now.s, a->slip_was);
    const bool leaves = a->slip_line && window_command(p, &w, THING(ON_AWAY, 7), LOCAL(COMMAND_CANCEL), LOCAL(KEY_ESC)), writes = a->slip_line && window_command(p, &w, THING(ON_BUTTON, 0), LOCAL(COMMAND_SAVE), LOCAL(KEY_ENTER));
    if (a->slip_line) {
        const hand h = on_slip();
        const float told = type_block_height(FACE_TEXT, EM, slip_says(p, says, sizeof says), in.width - 28, SAID + 2, 0) + 18, high = fmaxf(h.leading * 2 + 14, in.height - told);
        snprintf(title, sizeof title, LOCAL(ROOM_LINE), (long long)a->slip_line);
        window_title(p, &w, title);
        draw_writing(p, (Rectangle){in.x, in.y + 7, in.width, high - 14}, &a->slip, &h);
        in.y += high;
        in.height -= high;
        box(in.x, in.y - 1, in.width, 1, line_on(d));
    } else window_title(p, &w, LOCAL(ROOM_PROOF));
    clip(in);
    type_block(FACE_TEXT, EM, slip_says(p, says, sizeof says), in.x + 14, in.y + 9, in.width - 28, SAID + 2, 0, a->slip_line && it->lines[a->slip_line - 1].version != a->slip_seen ? d->accent : d->ink);
    clip_end();
    if (writes) write_it(p);
    else if (leaves && begun) ask_first(p, DECIDE_LEAVE_LINE);
    else if (leaves) go_to(p, 0);
}

/* ---- two versions of a line ---- */

static const settled hows[3] = {SETTLED_YOURS, SETTLED_MINE, SETTLED_BOTH};
static const char *way(int i) { return !i ? LOCAL(COMMAND_USE_THEIRS) : i == 1 ? LOCAL(COMMAND_USE_MINE) : LOCAL(COMMAND_KEEP_BOTH); }

static float draw_versions(const play *p, Rectangle in, bool draw)
{
    const room *it = &p->a.room;
    const dress *d = &p->now;
    const char *const names[3] = {LOCAL(ROOM_BEFORE), whose(it->clash.by), LOCAL(NAME_YOU)}, *const texts[3] = {it->clash.was, it->clash.yours, it->clash.mine};
    const float wide = in.width - 28;
    float y = in.y + 10;
    for (int i = 0; i < 3; i++) {
        if (draw) type_draw(FACE_TEXT, 13, names[i], -1, in.x + 14, y + 13, d->soft);
        y += 19;
        if (draw) type_block(FACE_TEXT, EM, texts[i], in.x + 14, y, wide, SAID + 2, 0, d->ink);
        if (draw && i) box(in.x, y - 18, 3, 18 + type_block_height(FACE_TEXT, EM, texts[i], wide, SAID + 2, 0), d->accent);
        y += type_block_height(FACE_TEXT, EM, texts[i], wide, SAID + 2, 0) + 8;
    }
    return y - in.y;
}

static float ways_height(const play *p, float width)
{
    float all = 28;
    for (int i = 0; i < 3; i++) all += button_width(p, way(i), NULL) + (i ? 8 : 0);
    return all <= width ? 45 : 3 * 39 + 6;
}

static float clash_height(const play *p, float width) { return draw_versions(p, (Rectangle){0, 0, width - window_sides(p), 0}, false) + ways_height(p, width - window_sides(p)) + window_head(p) + 1.5f; }

static void draw_clash(play *p, Rectangle r)
{
    ada *a = &p->a;
    const window w = window_open(p, WINDOW_SLIP, r);
    const float foot = ways_height(p, w.in.width);
    const Rectangle in = {w.in.x, w.in.y, w.in.width, w.in.height - foot};
    const bool below = foot > 60;                  /* the three ways are one below the other */
    char title[60];
    float x = w.in.x + 14, y = in.y + in.height + 5;
    int chosen = -1;
    snprintf(title, sizeof title, LOCAL(ROOM_LINE), (long long)a->room.clash.line);
    window_title(p, &w, title);
    clip(in);
    draw_versions(p, (Rectangle){in.x, in.y - scrolled(p, SCROLL_WHOLE, in, draw_versions(p, in, false), false), in.width, in.height}, true);
    clip_end();
    for (int i = 0; i < 3; i++) {
        const float wide = below ? w.in.width - 28 : button_width(p, way(i), NULL);
        if (window_button(p, THING(ON_BUTTON, 22 + i), (Rectangle){x, y, wide, 33}, way(i), NULL, shows_choice(p) && p->choice == i)) chosen = i;
        if (below) y += 39;
        else x += wide + 8;
    }
    if (chosen >= 0) {
        ada_settle(a, hows[chosen]);
        p->heard_punch = true;
    }
}

/* ---- the page ---- */

void draw_room(play *p, Rectangle r)
{
    ada *a = &p->a;
    const room *it = &a->room;
    const float gap = 12;
    const bool typing = p->keys_up > 0.5f;
    char news[200];
    if (!it->db) {
        const char *shut = LOCAL(ROOM_CLOSED_BECAUSE);
        const float wide = fminf(r.width, 420), high = type_block_height(FACE_TEXT, EM, shut, wide - window_sides(p) - 28, 23, 0) + 24;
        window w = window_open(p, WINDOW_SLIP, (Rectangle){r.x, r.y, wide, high + window_head(p)});
        window_close(p, &w);
        window_title(p, &w, local_of(p->other->room));
        say(p, "%s", LOCAL(SAYS_ROOM_CLOSED));
        type_block(FACE_TEXT, EM, shut, w.in.x + 14, w.in.y + 10, w.in.width - 28, 23, 0, p->now.ink);
        return;
    }
    if (it->clash.line) say(p, LOCAL(SAYS_TWO_HAVE_CHANGED), (long long)it->clash.line);
    else if (a->slip_line) say(p, LOCAL(SAYS_LINE_AND_VERSION), (long long)a->slip_line, (long long)a->slip_seen);
    else if (it->left) say(p, LOCAL_FOR(it->left, SAYS_LINES_LEFT), (long long)it->left);
    else say(p, "%s", LOCAL(SAYS_ALL_CORRECT));
    if (!p->upright) {
        const float wide = roundf(r.width * 0.60f), beside = r.width - wide - gap, x = r.x + wide + gap;
        const float slip_h = it->clash.line ? clash_height(p, beside) : slip_height(p, beside), written = table_news(p, news, sizeof news, beside - window_sides(p) - 28), head = window_head(p) + 1.5f;
        const float table_h = !typing ? PLAN + written + head : written > 0 && r.height - slip_h - gap >= written + 6 + head ? written + 6 + head : 0;
        const float rest = r.height - (table_h > 0 ? table_h + gap : 0);
        const Rectangle slip = {x, r.y + r.height - rest, beside, fminf(rest, slip_h)};
        draw_sheet(p, (Rectangle){r.x, r.y, wide, fminf(r.height, sheet_height(p, wide))});
        if (a->screen != SCREEN_ROOM) return;
        if (table_h > 0) draw_table(p, (Rectangle){x, r.y, beside, table_h});
        if (it->clash.line) draw_clash(p, slip);
        else draw_slip(p, slip);
        return;
    }
    /* On a phone the line is under the sheet, just above the keys. Then there is no room for the table. */
    if (keys_move(p)) p->look_at_entry = true;         /* The sheet has less and less room, or more and more. */
    {
        const float table_h = typing || it->clash.line ? 0 : PLAN + table_news(p, news, sizeof news, r.width - window_sides(p) - 28) + window_head(p) + 1.5f;
        const float slip_h = it->clash.line ? fminf(clash_height(p, r.width), r.height * 0.75f) : fminf(slip_height(p, r.width), r.height * (typing ? 0.62f : 0.4f));
        const float sheet_h = r.height - slip_h - gap - (table_h > 0 ? table_h + gap : 0), top = r.y + (table_h > 0 ? table_h + gap : 0);
        if (table_h > 0) draw_table(p, (Rectangle){r.x, r.y, r.width, table_h});
        if (sheet_h > 60) draw_sheet(p, (Rectangle){r.x, top, r.width, fminf(sheet_h, sheet_height(p, r.width))});
        if (it->clash.line) draw_clash(p, (Rectangle){r.x, r.y + r.height - slip_h, r.width, slip_h});
        else draw_slip(p, (Rectangle){r.x, r.y + r.height - slip_h, r.width, slip_h});
    }
}

void room_writes(play *p) { write_it(p); }

/* Whether Escape has led anywhere in here */
bool room_back(play *p)
{
    ada *a = &p->a;
    if (a->room.clash.line) ada_settle(a, SETTLED_YOURS);
    else if (a->slip_line && strcmp(a->slip.now.s, a->slip_was)) ask_first(p, DECIDE_LEAVE_LINE);
    else if (a->slip_line) go_to(p, 0);
    else return false;
    return true;
}

void room_keys(play *p)
{
    ada *a = &p->a;
    room *it = &a->room;
    const input *in = p->in;
    for (int i = 0; i < in->pressed; i++) {
        const int k = in->keys[i];
        const bool enter = k == KEY_ENTER || k == KEY_KP_ENTER;
        if (it->clash.line) {
            if (k == KEY_LEFT || k == KEY_UP) p->choice = (p->choice + 2) % 3;
            else if (k == KEY_RIGHT || k == KEY_DOWN || k == KEY_TAB) p->choice = (p->choice + 1) % 3;
            else if (enter) {
                ada_settle(a, hows[p->choice % 3]);
                p->heard_punch = true;
                return;
            }
            continue;
        }
        if (enter) {
            if (a->slip_line) write_it(p);
            else if (!it->left) ada_next_sheet(a);
            else go_to(p, 1);
            return;
        }
        if (k == KEY_UP || k == KEY_DOWN) {
            /* What somebody has begun to write isn't left lying because of an arrow. */
            const bool begun = a->slip_line && strcmp(a->slip.now.s, a->slip_was);
            const int to = a->slip_line + (k == KEY_DOWN ? 1 : -1);
            if (begun) {
                if (!line_step(p, &a->slip, k == KEY_DOWN ? 1 : -1)) snprintf(a->room_says, sizeof a->room_says, "%s", LOCAL(ROOM_ENTER_SAVES));
            } else if (to > 0 && to <= it->text.n) go_to(p, to);
        } else if (k == KEY_PAGE_DOWN) p->scrolls[SCROLL_PAGE].at += 240;
        else if (k == KEY_PAGE_UP) p->scrolls[SCROLL_PAGE].at -= 240;
        else if (a->slip_line) editing_key(p, &a->slip, k);
    }
    if (!it->clash.line && a->slip_line) typed(p, &a->slip);
}
