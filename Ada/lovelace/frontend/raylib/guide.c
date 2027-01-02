/*
 * The help: what a window is for, what its commands do, and which keys do the same. The ? in a header opens it, as on a Star, and the one in
 * the line at the top opens its contents. It is a window like the others, and on a phone a sheet above them. core/help.c has the words.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define SIDE 14.0f
#define BAR 16.0f
#define WORDS 15.0f                                /* the size of what is read here */
#define LEADING 19.0f
#define WIDE 336.0f
#define NARROW 262.0f                              /* less than that is hard to read, */
#define WIDEST 400.0f                              /* and more isn't needed */
#define GAP 12.0f                                  /* between two windows that are beside each other, */
#define BELOW 8.0f                                 /* and between the header of one and the help that lies on it */

static void (*watched)(const char *topic, const char *command);
void play_watch_help(void (*missing)(const char *topic, const char *command)) { watched = missing; }

/* ---- which topic, and what there is at this desk ---- */

static help_topic topic_of(const play *p, window_name which)
{
    switch (which) {
    case WINDOW_PICTURE: return HELP_PAINTING;
    case WINDOW_READING: return HELP_TEXT;
    case WINDOW_NOTES: return HELP_NOTES;
    case WINDOW_SAID: return HELP_QUOTATION;
    case WINDOW_QUESTION: return HELP_NOTE;
    case WINDOW_SQL: return p->a.screen == SCREEN_ENGINE ? HELP_ENGINE : HELP_SQL;
    case WINDOW_SCRIPT: return HELP_SCRIPT;
    case WINDOW_ANSWER: return p->a.screen == SCREEN_SCRIPT ? HELP_SCRIPT : HELP_RESULT;
    case WINDOW_STORE: return p->a.screen == SCREEN_SCRIPT ? HELP_SCRIPT : HELP_TABLES;
    case WINDOW_LOG: return ada_view(&p->a) == AS_STREAM ? HELP_STREAM : HELP_EXPLORER;
    case WINDOW_SUMMARY: return HELP_STREAM;
    case WINDOW_GAME: case WINDOW_STREAMS: return p->a.screen == SCREEN_SCRIPT ? HELP_SCRIPT : HELP_GAME;
    case WINDOW_SCORE: case WINDOW_ROLL: return HELP_MUSIC;
    case WINDOW_PROPERTIES: return p->a.screen == SCREEN_BUILDER ? HELP_PART : HELP_EVENT;
    case WINDOW_DOCUMENT: return HELP_SCRUBAPPED;
    case WINDOW_SCENES: return HELP_SCENES;
    case WINDOW_SCENE: return HELP_SCENE;
    case WINDOW_CHECKPOINTS: return HELP_CHECKPOINTS;
    case WINDOW_SHELF: return HELP_SHELF;
    case WINDOW_WAYS: return HELP_EXAMPLES;
    case WINDOW_ROW: return HELP_ROW;
    case WINDOW_FILTER: return HELP_FILTER;
    case WINDOW_POSTGRES: return HELP_POSTGRES;
    case WINDOW_SHEET: return HELP_SHEET;
    case WINDOW_TABLE: return HELP_READERS;
    case WINDOW_SLIP: return HELP_LINE;
    case WINDOW_PASSAGE: return HELP_TUNE;
    case WINDOW_HUNG: return HELP_HUNG;
    case WINDOW_LOGON: return HELP_LOGON;
    case WINDOW_HELP: return HELP_HELP;
    default: return which >= WINDOW_PLAYED && which <= WINDOW_PLAYED_LAST ? p->plays[which - WINDOW_PLAYED].by->help : HELP_CONTENTS;
    }
}

static bool sheet_open(const play *p) { return p->whole >= 0 || p->a.choosing || p->outline; }

/* What somebody has before them, which is where they are in the contents at first */
static help_topic topic_here(const play *p)
{
    const ada *a = &p->a;
    if (sheet_open(p)) return p->whole >= 0 ? HELP_ROW : a->choosing ? HELP_FILTER : HELP_SCENES;
    switch (a->screen) {
    case SCREEN_NOTES: return a->note < 0 ? HELP_NOTES : a->card ? HELP_SQL : HELP_NOTE;
    case SCREEN_ENGINE: return HELP_ENGINE;
    case SCREEN_EXPLORER: return ada_view(a) == AS_STREAM ? HELP_STREAM : HELP_EXPLORER;
    case SCREEN_SCRUBAPPED: return HELP_SCRUBAPPED;
    case SCREEN_BUILDER: return HELP_SCENE;
    case SCREEN_SHELF: return HELP_SHELF;
    case SCREEN_ROOM: return HELP_SHEET;
    case SCREEN_MUSIC: return HELP_MUSIC;
    case SCREEN_SCRIPT: return HELP_SCRIPT;
    case SCREEN_GAME: return p->plays[p->played].by->help;
    case SCREEN_LOGON: return HELP_LOGON;
    default: return HELP_DESKTOP;
    }
}

static bool plays(const play *p, help_topic which)
{
    for (int i = 0; i < p->plays_n; i++)
        if (p->user == USER_PLAYER && p->plays[i].by->help == which) return true;
    return false;
}

static bool there_is(const play *p, help_topic which)
{
    switch (which) {
    case HELP_DESKTOP: return p->user != USER_NOBODY;
    case HELP_LOGON: return users_here(p, NULL) > 1;
    case HELP_NOTES: case HELP_NOTE: case HELP_QUOTATION: return has_icon(p, SCREEN_NOTES);
    case HELP_KEYBOARD: case HELP_UNDO: case HELP_SQL: case HELP_ENGINE: case HELP_TABLES: case HELP_RESULT: case HELP_ROW: return has_icon(p, SCREEN_ENGINE);
    case HELP_PLAYED: case HELP_RIDE: return plays(p, which);
    case HELP_EXPLORER: case HELP_STREAM: case HELP_EVENT: case HELP_FILTER: return has_icon(p, SCREEN_EXPLORER);
    case HELP_SCRUBAPPED: return has_icon(p, SCREEN_SCRUBAPPED);
    case HELP_SCENES: case HELP_SCENE: case HELP_PART: return has_icon(p, SCREEN_BUILDER);
    case HELP_CHECKPOINTS: return has_icon(p, SCREEN_BUILDER) && ada_has_checkpoints(&p->a);
    case HELP_SHELF: case HELP_EXAMPLES: case HELP_TEXT: return has_icon(p, SCREEN_SHELF);
    case HELP_SHEET: case HELP_LINE: case HELP_READERS: return has_icon(p, SCREEN_ROOM);
    case HELP_GAME: return has_icon(p, SCREEN_EXPLORER) && p->film.by;
    case HELP_MUSIC: return has_icon(p, SCREEN_MUSIC);
    case HELP_SCRIPT: return has_icon(p, SCREEN_SCRIPT);
    case HELP_POSTGRES: return has_twin(p);
    case HELP_PAINTING: return p->picture_count > 0 && (has_icon(p, SCREEN_ENGINE) || has_icon(p, SCREEN_EXPLORER));
    case HELP_TUNE: return p->a.teacher->tunes != NULL;
    case HELP_HUNG: return has_hung(p);
    default: return true;
    }
}

static bool is_there(const play *p, const help_line *l)
{
    switch (l->where) {
    case WITH_POSTGRES: return there_is(p, HELP_POSTGRES);
    case WITH_SCRUBAPPED: return there_is(p, HELP_SCRUBAPPED);
    case WITH_PAGES: return ada_view(&p->a) == AS_PAGES;
    case WITH_FOSSIL: return ada_has_timeline(&p->a);
    case WITH_ENGINE: return has_icon(p, SCREEN_ENGINE);
    case WITH_BUILDER: return has_icon(p, SCREEN_BUILDER);
    case WITH_USERS: return can_end_session(p);
    case WITH_LEAVE: return !p->stays;
    case WITHOUT_LEAVE: return p->stays;
    default: return true;
    }
}

/* Two of the screens are called what somebody has written in the Builder. */
static const char *name_of(const play *p, help_topic which)
{
    return which == HELP_EXPLORER ? p->a.look.explorer.title : which == HELP_SCRUBAPPED ? p->a.look.scrubapped.title : local_of(help_about(which)->name);
}

void help_check(const play *p, window_name which, const char *command, const char *with)
{
    const help_topic topic = topic_of(p, which);
    if (watched && topic != HELP_CONTENTS && !help_tells(topic, command, with, p->a.teacher->name)) watched(help_about(topic)->name.english, command);
}

/* ---- opening it ---- */

bool help_shown(const play *p) { return p->help.open && p->now.windows; }
bool help_covers(const play *p) { return p->upright && help_shown(p); }
bool help_above(const play *p) { return help_covers(p) || (help_shown(p) && p->help.above && sheet_open(p)); }

static void show(play *p, help_topic which)
{
    const bool there = p->help.open && p->help.topic == which;
    if (which == HELP_CONTENTS && !there) p->help.choice = p->help.open ? p->help.topic : topic_here(p);
    p->help.keys = which == HELP_CONTENTS;
    p->help.above = sheet_open(p);
    p->help.open = true;
    window_to_front(p, WINDOW_HELP);
    if (there) return;
    p->help.topic = which;
    scroll_top(p, SCROLL_HELP);
    ada_read_help(&p->a, which);
}

/* And what was there before can be had again. */
static void turn_to(play *p, help_topic which)
{
    enum { MOST = sizeof p->help.been / sizeof *p->help.been };
    if (!p->help.open) p->help.been_n = 0;
    else if (p->help.topic != which) {
        if (p->help.been_n == MOST) memmove(p->help.been, p->help.been + 1, sizeof *p->help.been * (size_t)--p->help.been_n);
        p->help.been[p->help.been_n++] = p->help.topic;
    }
    show(p, which);
}

/* It is beside the window that it is about, where there is more room, and has all of that unless it is more than it needs. What is there is
 * covered but for its header, so that its commands can be used, and so can its ?. If the window is as wide as the page, the help lies on that
 * at the right, or above it if there is more room. Where somebody has put it, it stays. */
static void put(play *p, Rectangle head)
{
    const Rectangle room = page_room(p);
    const float before = head.x - room.x, after = room.x + room.width - head.x - head.width, beside = fmaxf(before, after) - GAP;
    const float under = head.y - room.y + head.height + BELOW, above = head.y - room.y - GAP;
    if (p->upright) windows_back(p, SCREEN_DESKTOP);           /* that is where the help is kept, as nothing else is there */
    if (window_is_moved(p, WINDOW_HELP)) return;
    p->help.wide = beside > 180 && beside <= WIDEST ? fmaxf(NARROW, beside) : WIDE;
    p->help.down = window_head(p) + BELOW;
    p->help.until = p->help.aside = 0;
    p->help.at_right = beside <= 180 || before <= after;
    if (beside > 180) return;
    p->help.aside = fmaxf(after, 0) + BELOW;
    if (room.height - under >= 240) p->help.down = under;
    else if (above - p->help.down >= 200) p->help.until = above;
}

void help_for(play *p, window_name which, Rectangle head)
{
    put(p, head);
    turn_to(p, topic_of(p, which));
}

void help_contents(play *p)
{
    const Rectangle room = page_room(p);
    if (!help_shown(p)) put(p, (Rectangle){room.x, room.y, room.width, window_head(p)});
    turn_to(p, HELP_CONTENTS);
}

void help_close(play *p)
{
    p->help.open = p->help.keys = false;
    p->help.lies = (Rectangle){0, 0, 0, 0};
}

/* ---- the contents ---- */

/* Where each topic is: in which row and column, and how many headings are above it */
typedef struct { int row, column, headings; const char *heading; } seat;

static int contents_seats(const play *p, seat list[HELP_TOPICS])
{
    const char *heading = NULL;
    int row = -1, column = 1, headings = 0;
    for (int i = 0; i < HELP_TOPICS; i++) list[i].row = -1;
    for (int i = HELP_CONTENTS + 1; i < HELP_TOPICS; i++) {
        const char *group = local_of(help_about((help_topic)i)->group);
        if (group) heading = group;
        if (!there_is(p, (help_topic)i)) continue;
        column = heading || column ? 0 : 1;
        row += !column;
        headings += heading != NULL;
        list[i] = (seat){row, column, headings, heading};
        heading = NULL;
    }
    return row + 1;
}

static float each_row(const play *p) { return p->upright ? 36 : 23; }
static float each_heading(const play *p) { return p->upright ? 36 : 28; }
static float row_top(const play *p, const seat *it) { return 4 + each_row(p) * (float)it->row + each_heading(p) * (float)it->headings; }

/* A square with a ?, and the name of the topic that it leads to. Only what is seen of it in `view` can be touched: the rest of it is under
 * the header. */
static bool leads_to(play *p, help_topic which, uint32_t thing, Rectangle r, Rectangle view, bool marked)
{
    const dress *d = &p->now;
    const bool on = marked || held(p, thing);
    const Color ink = on ? chosen_ink(d) : d->ink, paper = on ? chosen_paper(d) : d->paper;
    const float cap = type_cap(FACE_LABEL, WORDS), square = cap + 5, middle = r.y + r.height / 2, base = middle + cap / 2;
    if (on) box(r.x, r.y, r.width, r.height, paper);
    else if (hover(p, r) && inside(view, p->mouse_x, p->mouse_y)) box(r.x, r.y, r.width, r.height, mixed(d->paper, d->ink, 0.10f));
    plate((Rectangle){r.x + 4, middle - square / 2, square, square}, ink);
    type_draw(FACE_LABEL, WORDS, "?", -1, r.x + 4 + (square - type_width(FACE_LABEL, WORDS, "?", -1)) / 2, base, paper);
    draw_name(FACE_TEXT, WORDS, name_of(p, which), r.x + square + 10, base, r.width - square - 12, ink, ink);
    return inside(view, p->x, p->y) && tap(p, thing, r);
}

static float set_contents(play *p, Rectangle in, float top, bool draw, help_topic *to)
{
    const dress *d = &p->now;
    const float x = in.x + SIDE - 4, wide = (in.width - (SIDE - 4) * 2) / 2;
    seat list[HELP_TOPICS];
    const int rows = contents_seats(p, list);
    float all = 0;
    for (int i = HELP_CONTENTS + 1; i < HELP_TOPICS; i++) {
        const seat *it = &list[i];
        const Rectangle r = {x + wide * (float)it->column, top + row_top(p, it), wide, each_row(p)};
        if (it->row < 0) continue;
        if (it->row == rows - 1) all = row_top(p, it) + each_row(p) + 10;
        if (!draw || r.y > in.y + in.height || r.y + r.height + each_heading(p) < in.y) continue;
        if (it->heading) type_draw(FACE_BOLD, WORDS, it->heading, -1, in.x + SIDE, r.y - 7, d->ink);
        if (leads_to(p, (help_topic)i, THING(ON_HELP, 200 + i), r, in, p->help.keys && shows_choice(p) && (int)p->help.choice == i)) *to = (help_topic)i;
    }
    return all;
}

/* The arrows go to the topic that is beside, above or below. */
static void go_through(play *p, int down, int right)
{
    seat list[HELP_TOPICS];
    const seat *from;
    int to = -1;
    contents_seats(p, list);
    if (list[p->help.choice].row < 0) p->help.choice = HELP_DESKTOP;
    from = &list[p->help.choice];
    for (int i = HELP_CONTENTS + 1; i < HELP_TOPICS; i++) {
        if (list[i].row < 0 || list[i].row != from->row + down) continue;
        if (right ? list[i].column == from->column + right : to < 0 || list[i].column == from->column) to = i;
    }
    if (to < 0) return;
    p->help.choice = (help_topic)to;
    scroll_to(p, SCROLL_HELP, row_top(p, &list[to]) - (list[to].heading ? each_heading(p) : 0) - 4, row_top(p, &list[to]) + each_row(p) + 10, p->help.lies.height - window_head(p) - 1.5f);
}

/* ---- a topic ---- */

/* The widest word of a name, which isn't broken */
static float widest(face f, const char *s)
{
    float most = 0;
    while (*s) {
        const int n = (int)strcspn(s, " ");
        most = fmaxf(most, type_width(f, WORDS, s, n));
        s += n + (s[n] == ' ');
    }
    return most;
}

static float words(bool draw, face f, const char *s, float x, float y, float width, Color c)
{
    return draw ? type_block(f, WORDS, s, x, y, width, LEADING, 0, c) : type_block_height(f, WORDS, s, width, LEADING, 0);
}

/* What it is, then the commands with the keys that do the same, each beside what it does, and at the end what has to do with it */
static float set_topic(play *p, Rectangle in, float top, bool draw, help_topic *to)
{
    const dress *d = &p->now;
    const help_page *it = help_about(p->help.topic);
    const float x = in.x + SIDE, width = in.width - SIDE * 2, gap = 12;
    const char *teacher = p->a.teacher->name;
    char own[120];
    float left = 0, least = 0, y = top + 10;
    int links = 0;
    if (draw) draw_name(FACE_BOLD, 18, it->title.english ? local_of(it->title) : name_of(p, p->help.topic), x, y + 16, width, d->ink, d->ink);
    y += 26;
    y += words(draw, FACE_TEXT, local_of(it->is), x, y, width, d->ink) + 9;
    for (int i = 0; i < HELP_LINES && it->lines[i].does.english; i++) {
        const help_line *l = &it->lines[i];
        if (!is_there(p, l)) continue;
        for (int k = 0; k < 2; k++) {
            const face f = k ? FACE_TEXT : FACE_BOLD;
            const char *name = local_of(k ? l->key : l->command);
            if (!name) continue;
            name = help_words(name, teacher, own, sizeof own);
            left = fmaxf(left, type_width(f, WORDS, name, -1));
            least = fmaxf(least, widest(f, name));
        }
    }
    left = fmaxf(least, fminf(left, width * 0.34f)) + 1;
    for (int i = 0; i < HELP_LINES && it->lines[i].does.english; i++) {
        const help_line *l = &it->lines[i];
        const char *command = local_of(l->command), *with = local_of(l->key);
        float high = 0;
        if (!is_there(p, l)) continue;
        if (command) high += words(draw, FACE_BOLD, help_words(command, teacher, own, sizeof own), x, y, left, d->ink);
        if (with) high += words(draw, FACE_TEXT, with, x, y + high, left, command ? d->soft : d->ink);
        y += fmaxf(high, words(draw, FACE_TEXT, local_of(l->does), x + left + gap, y, width - left - gap, d->ink)) + 5;
    }
    y += 5;
    for (int i = 0; i < HELP_NEAR && it->near[i]; i++) {
        const float wide = (width + 8) / 2, each = each_row(p);
        if (!there_is(p, it->near[i])) continue;
        if (!links) {
            if (draw) box(x, y, width, 1, d->ink);
            y += 6;
        } else if (links % 2 == 0) y += each;
        if (draw && leads_to(p, it->near[i], THING(ON_HELP, 300 + i), (Rectangle){x - 4 + wide * (float)(links % 2), y, wide, each}, in, false)) *to = it->near[i];
        links++;
    }
    return y + (links ? each_row(p) : 0) + 8 - top;
}

static float set(play *p, Rectangle in, float top, bool draw, help_topic *to)
{
    return p->help.topic == HELP_CONTENTS ? set_contents(p, in, top, draw, to) : set_topic(p, in, top, draw, to);
}

/* ---- the window ---- */

void draw_help(play *p, Rectangle room)
{
    const float around = window_head(p) + 1.5f;
    help_topic to = HELP_TOPICS;
    Rectangle r = {p->help.at_right ? room.x + room.width - p->help.aside - p->help.wide : room.x + p->help.aside, room.y + p->help.down, p->help.wide, 0}, in;
    float most, all, top;
    bool close, contents, before, scrolls;
    window w;
    p->help.above = p->help.above && sheet_open(p);
    if (p->upright) {
        r = (Rectangle){10, (p->a.screen == SCREEN_DESKTOP ? desk_strip(p) : bar_height(p)) + 10, p->w - 20, 0};
        most = p->h - r.y - 8;
        say(p, "%s", p->help.topic == HELP_CONTENTS ? LOCAL(SAYS_SELECT_A_TOPIC) : LOCAL(SAYS_SELECT_CONTENTS));
    } else {
        /* When the keys come up on the screen, or in a smaller window, there is less room. */
        const float bottom = room.y + (p->help.until > 0 ? fminf(p->help.until, room.height) : room.height);
        r.x = fmaxf(room.x, fminf(r.x, room.x + room.width - r.width));
        if (window_is_moved(p, WINDOW_HELP)) most = p->keys_top - 6 - window_where(p, WINDOW_HELP, r).y;
        else {
            r.y = fmaxf(room.y, fminf(r.y, bottom - 200));
            most = bottom - r.y;
        }
    }
    all = set(p, (Rectangle){0, 0, r.width - window_sides(p), 0}, 0, false, &to);
    scrolls = all + around > fmaxf(most, 120);
    if (scrolls) all = set(p, (Rectangle){0, 0, r.width - window_sides(p) - BAR, 0}, 0, false, &to);
    r.height = scrolls ? fmaxf(most, 120) : all + around;
    p->help.drawing = true;
    close = p->upright && tap_beside(p, window_where(p, WINDOW_HELP, r));
    w = window_open(p, WINDOW_HELP, r);
    p->help.lies = (Rectangle){w.head.x, w.head.y, w.head.width, r.height};
    close = window_command(p, &w, THING(ON_HELP, 100), LOCAL(COMMAND_CLOSE), LOCAL(KEY_ESC)) || close;
    contents = p->help.topic != HELP_CONTENTS && window_command(p, &w, THING(ON_HELP, 101), LOCAL(COMMAND_CONTENTS), NULL);
    before = p->help.been_n && window_command_width(p, &w, LOCAL(COMMAND_PREVIOUS), NULL) <= window_room(&w, LOCAL(COMMAND_HELP)) && window_command(p, &w, THING(ON_HELP, 102), LOCAL(COMMAND_PREVIOUS), NULL);
    window_title(p, &w, LOCAL(COMMAND_HELP));
    in = scrolls ? window_scroll(p, SCROLL_HELP, w.in, false) : w.in;
    top = in.y - scrolled(p, SCROLL_HELP, in, all, false);
    clip(in);
    set(p, in, top, true, &to);
    clip_end();
    p->help.drawing = false;
    if (close) help_close(p);
    else if (contents) turn_to(p, HELP_CONTENTS);
    else if (before) show(p, p->help.been[--p->help.been_n]);
    else if (to != HELP_TOPICS) turn_to(p, to);
}

/* ---- the keys ---- */

/* A ? is a sign of SQL as well, and so it needs Ctrl where somebody writes. With the contents open the arrows are theirs, until something
 * else is touched or typed. All other keys are for the page, except on a phone, where nothing is to be seen of it. */
bool help_keys(play *p)
{
    const input *in = p->in;
    const bool asks = (in->control && key(p, KEY_SLASH)) || (!ada_editor(&p->a) && strchr(in->letters, '?'));
    const bool down = key(p, KEY_DOWN), up = key(p, KEY_UP), right = key(p, KEY_RIGHT), left = key(p, KEY_LEFT);
    if (!p->now.windows) return false;
    if (asks) {
        if (help_shown(p)) help_close(p);
        else help_contents(p);
        return true;
    }
    if (!help_shown(p)) return false;
    if (key(p, KEY_PAGE_DOWN) || key(p, KEY_PAGE_UP)) {
        p->scrolls[SCROLL_HELP].at += key(p, KEY_PAGE_DOWN) ? 180 : -180;
        p->scrolls[SCROLL_HELP].goes = false;
        return true;
    }
    if (in->letters[0] || (p->pressed && !inside(p->help.lies, p->x, p->y))) p->help.keys = false;
    if (p->help.keys && p->help.topic == HELP_CONTENTS) {
        if (down || up || right || left) {
            go_through(p, down - up, down || up ? 0 : right - left);
            return true;
        }
        if (key(p, KEY_ENTER) || key(p, KEY_KP_ENTER)) {
            turn_to(p, p->help.choice);
            return true;
        }
    }
    return p->upright;
}
