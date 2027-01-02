/*
 * Where somebody writes: a Note with its question, the statement, and what comes of it. The Engine has the last two for itself, and
 * the Builder writes in the same way (bench.c).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define CODE 16.0f
#define CODE_LINE 24.0f
#define CELL 14.0f
#define CELL_LINE 23.0f
#define BESIDE 0.54f                               /* so much of the width has a text beside a statement */

/* ---- the punched strip ---- */

/* Every letter is a column of eight places, and a hole is a bit of it: the smallest at the bottom. */
static float strip_height(const play *p) { return p->now.windows ? 0 : p->upright ? 38 : 45; }

static void draw_strip(play *p, Rectangle r, const editor *e)
{
    const dress *d = &p->now;
    const float down = (r.height - 9) / 8, across = down * 1.42f;
    const int room = (int)((r.width - 8) / across), n = e->now.n, cursor = e->now.cursor;
    int from = 0;
    if (n > room) {
        from = cursor - room * 2 / 3;
        from = from < 0 ? 0 : from > n - room ? n - room : from;
    }
    for (int i = 0; i < room; i++) {
        const float x = r.x + 4 + across * ((float)i + 0.5f);
        const unsigned char c = from + i < n ? (unsigned char)e->now.s[from + i] : 0;
        for (int bit = 0; bit < 8; bit++) {
            const float y = r.y + r.height - 5 - down * ((float)bit + 0.5f);
            if (c >> bit & 1) hole(x, y, down * 0.36f, d);
            else if (from + i >= n && bit == 0) disc(x, y, 0.8f, d->faint);
        }
    }
    box(r.x, r.y + r.height - 1, r.width, 1, d->faint);
}

/* ---- the editor ---- */

enum { MOST_LINES = 256 };

/* Where the error of its answer is, if that is still one of what is written there, or -1 */
static int wrong_in(const asking_card *c) { return c && c->asked && !c->answer.good && !strcmp(c->ran, c->text.now.s) ? c->answer.at : -1; }

static hand in_code(const char *nothing, const asking_card *c) { return (hand){FACE_CODE, CODE, CODE_LINE, 20, words_of, nothing, wrong_in(c)}; }

static int lines_of(const editor *e, const hand *h, float width, line *lines)
{
    const int n = type_lines(h->face, h->em, e->now.s, width, lines, MOST_LINES);
    return n < MOST_LINES ? n : MOST_LINES;
}

/* The line that a place in the text is in: the last that begins at it or before */
static int line_at(const line *lines, int n, int at)
{
    int i = n - 1;
    while (i > 0 && lines[i].at > at) i--;
    return i;
}

int words_in(const hand *h, const char *s, word words[WORDS_SEEN])
{
    const int n = h->words ? h->words(s, words, WORDS_SEEN) : 0;
    return n < WORDS_SEEN ? n : WORDS_SEEN;
}

float draw_words(const play *p, const hand *h, const char *s, line l, float x, float base, const word *words, int n, int *at)
{
    const dress *d = &p->now;
    const int end = l.at + l.n;
    for (int from = l.at; from < end;) {
        Color ink = d->ink;
        int to = end, w = *at;
        while (w < n && words[w].at + words[w].n <= from) w++;
        *at = w;
        if (w < n && words[w].at <= from) {
            const word_kind kind = words[w].kind;
            if (words[w].at + words[w].n < to) to = words[w].at + words[w].n;
            ink = kind == WORD_KEYWORD ? d->accent : kind == WORD_TEXT || kind == WORD_NUMBER ? d->second : kind == WORD_REMARK || kind == WORD_OPEN ? d->soft : d->ink;
            if (h->wrong >= words[w].at && h->wrong < words[w].at + words[w].n) box(x, base + 3, type_width(h->face, h->em, s + from, to - from), 2, d->accent);
        } else if (w < n && words[w].at < to) to = words[w].at;
        x = type_draw(h->face, h->em, s + from, to - from, x, base, ink);
        from = to;
    }
    return x;
}

void draw_writing(play *p, Rectangle r, editor *e, const hand *h)
{
    const dress *d = &p->now;
    const face f = h->face;
    const float em = h->em, leading = h->leading;
    line lines[MOST_LINES];
    word words[WORDS_SEEN];
    const float left = r.x + h->left, width = r.width - h->left * 2;
    const int n = lines_of(e, h, width, lines), word_count = words_in(h, e->now.s, words);
    const int here = line_at(lines, n, e->now.cursor);
    int from, selected = editor_selected(e, &from), w = 0;
    float top;
    p->hand = *h;
    p->hand_width = width;
    p->writes = p->opened;
    if (e->changed || keys_move(p)) {
        scroll_to(p, SCROLL_TEXT, leading * (float)here, leading * (float)(here + 1), r.height);
        e->changed = false;
    }
    top = r.y - scrolled(p, SCROLL_TEXT, r, leading * (float)n, false);
    clip(r);
    if (!e->now.n && h->nothing) type_block(FACE_TEXT, EM, h->nothing, left, top, width, leading, 0, d->soft);
    for (int i = 0; i < n; i++) {
        const float y = top + leading * (float)i, base = y + (leading + type_cap(f, em)) / 2;
        const int begin = lines[i].at, end = begin + lines[i].n;
        if (y > r.y + r.height || y + leading < r.y) continue;
        if (selected && from < end + 1 && from + selected > begin) {
            const int a = from > begin ? from : begin, b = from + selected < end ? from + selected : end;
            const float x0 = left + type_width(f, em, e->now.s + begin, a - begin);
            box(x0, y + 1, fmaxf(3, type_width(f, em, e->now.s + a, b - a)), leading - 2, Fade(d->accent, 0.24f));
        }
        draw_words(p, h, e->now.s, lines[i], left, base, words, word_count, &w);
    }
    {
        /* The cursor. It is there while something happens, and then comes and goes. */
        const int column = e->now.cursor < lines[here].at + lines[here].n ? e->now.cursor - lines[here].at : lines[here].n;
        float x = left + type_width(f, em, e->now.s + lines[here].at, column);
        const int beyond = e->now.cursor - lines[here].at - column;
        if (beyond > 0) x += (float)beyond * type_width(f, em, " ", 1);
        if (e->space) x += type_width(f, em, " ", 1);
        x = fminf(x, r.x + r.width - h->left / 2);
        if (!p->under && fmod(p->seconds, 1.06) < 0.62) box(x - 0.5f, top + leading * (float)here + 2, 2, leading - 4, d->accent);
    }
    clip_end();

    /* A finger puts the cursor where it goes down, or takes hold of a stretch of text with the mouse. */
    if (!p->under && inside(r, p->start_x, p->start_y) && on_top(p, p->start_x, p->start_y) && (p->pressed || (p->down && p->on == THING(ON_TEXT, 0) && !p->finger && p->pulls_y < 0 && p->moved))) {
        int i = (int)floorf((p->y - top) / leading), to;
        i = i < 0 ? 0 : i >= n ? n - 1 : i;
        to = lines[i].at + type_fit(f, em, e->now.s + lines[i].at, lines[i].n, p->x - left + em * 0.27f);
        if (p->pressed) take_hold(p, THING(ON_TEXT, 0));
        if (p->pressed && !p->finger) editor_go(e, to, p->in->shift);
        else if (!p->pressed && to != e->now.cursor) editor_go(e, to, true);
        if (!p->finger) {
            ada_edited(&p->a);
            e->changed = false;
        }
    }
    if (tap(p, THING(ON_TEXT, 0), r)) {
        if (p->finger) {
            int i = (int)floorf((p->y - top) / leading);
            i = i < 0 ? 0 : i >= n ? n - 1 : i;
            editor_go(e, lines[i].at + type_fit(f, em, e->now.s + lines[i].at, lines[i].n, p->x - left + em * 0.27f), false);
            ada_edited(&p->a);
        }
        keys_come(p);
    }
}

/* ---- the words that may come next ---- */

void draw_chips(play *p, Rectangle r, const dress *d, bool plates)
{
    ada *a = &p->a;
    /* The first one is what Tab takes. Under a text that stands beside them, and on a plate it is on that. */
    const float em = 15, gap = 7, tab = plates && !p->upright ? type_width(FACE_TEXT, 13, LOCAL(KEY_TAB), -1) + 8 : 0;
    float all = gap + (a->next.n ? tab : 0), x;
    for (int i = 0; i < a->next.n; i++) all += type_width(FACE_CODE, em, a->next.list[i].shown, -1) + 20 + gap;
    x = r.x + gap - scrolled(p, SCROLL_CHIPS, r, all, true);
    clip(r);
    for (int i = 0; i < a->next.n; i++) {
        const suggestion *s = &a->next.list[i];
        const float w = type_width(FACE_CODE, em, s->shown, -1) + 20 + (i ? 0 : tab), h = r.height - 8;
        const Rectangle c = {x, r.y + 4, w, h};
        const Color ink = s->kind == WORD_KEYWORD ? d->accent : s->kind == WORD_TEXT || s->kind == WORD_NUMBER ? d->second : d->ink;
        const bool first = i == 0 && !plates;
        if (x < r.x + r.width && x + w > r.x) {
            if (plates) {
                if (d->windows) plate((Rectangle){c.x - 1, c.y - 1, c.width + 2, c.height + 2}, d->ink);
                else if (!held(p, THING(ON_CHIP, i))) box(c.x + 1, c.y + 2, c.width, c.height, Fade(BLACK, 0.2f));
                if (d->windows) plate(c, held(p, THING(ON_CHIP, i)) ? mixed(d->paper, d->ink, 0.3f) : d->paper);
                else box(c.x, c.y, c.width, c.height, held(p, THING(ON_CHIP, i)) ? mixed(d->paper, d->ink, 0.16f) : d->paper);
            } else {
                box(c.x, c.y + c.height - 1, c.width, 1, first ? d->ink : d->faint);
                if (hover(p, c) || held(p, THING(ON_CHIP, i))) box(c.x, c.y, c.width, c.height, Fade(d->faint, 0.4f));
            }
            if (s->shown[0] == '#' && strlen(s->shown) == 7) {
                /* A colour is shown as what it is. */
                const long rgb = strtol(s->shown + 1, NULL, 16);
                box(c.x, c.y, c.width, c.height, GetColor((unsigned)rgb << 8 | 0xff));
                type_draw(FACE_CODE, em, s->shown, -1, x + 10, c.y + (h + type_cap(FACE_CODE, em)) / 2, (rgb >> 16) + (rgb >> 8 & 0xff) + (rgb & 0xff) > 380 ? BLACK : WHITE);
            } else type_draw(FACE_CODE, em, s->shown, -1, x + 10, c.y + (h + type_cap(FACE_CODE, em)) / 2, ink);
            if (!i && tab > 0) type_draw(FACE_TEXT, 13, LOCAL(KEY_TAB), -1, x + w - tab, c.y + (h + type_cap(FACE_TEXT, 13)) / 2, d->soft);
        }
        if (inside(r, p->x, p->y) && tap(p, THING(ON_CHIP, i), c)) {
            ada_take(a, i);
            scroll_top(p, SCROLL_CHIPS);
            p->heard_key = true;
            break;
        }
        x += w + gap;
    }
    clip_end();
}

/* ---- the card that the question is punched into ---- */

void run(play *p)
{
    ada *a = &p->a;
    asking_card *c = ada_writing(a);
    const bool before = a->right;
    if (!c) return;
    if (ada_done(a)) {
        ada_next_card(a);
        return;
    }
    ada_run(a);
    if (c->asked && c->answer.good) sources_look(p, c->ran, &c->answer.rows);
    /* What is wrong stands under the keys where there is little room, and otherwise somebody may want to go on with them. */
    p->keys_open = p->keys_open && p->upright && !c->answer.good && c->asked;
    if (a->right && !before) p->heard_punch = true;
    else if (c->asked) p->heard_punch = a->screen == SCREEN_ENGINE && c->answer.good;
    p->look_at_answer = true;
    scroll_top(p, SCROLL_ROWS);
    scroll_top(p, SCROLL_COLUMNS);
}

static void take_hint(play *p)
{
    ada_hint(&p->a);
    p->look_at_hint = true;
}

/* The words that may come next have a line under the text. If there are keys on the screen, they are above these. */
float chips_room(play *p) { return p->keys_up > 0.5f || ada_done(&p->a) ? 0 : 34; }

static float text_card_height(play *p, float width, float most)
{
    const asking_card *c = ada_writing(&p->a);
    const hand h = in_code(NULL, NULL);
    line lines[MOST_LINES];
    const int n = lines_of(&c->text, &h, width - 40, lines);
    /* without its text */
    const float around = (p->now.windows ? window_head(p) + 1.5f + 8 : strip_height(p) + 8 + 6 + 46) + chips_room(p) + STEPS_HIGH;
    return fmaxf(around + CODE_LINE * (c->asked || p->upright || p->keys_up > 0.5f ? 2 : 3), fminf(most, around + CODE_LINE * (float)n));
}

static void clear_engine(play *p)
{
    asking_card *c = &p->a.engine;
    editor_replace(&c->text, "");
    c->asked = false;
    answer_free(&c->answer);
    ada_edited(&p->a);
    keys_come(p);
}

/* Undo and Redo, for the text that is written here */
static void draw_undo(play *p, Rectangle r, editor *e)
{
    const int to = draw_steps_back(p, 0, r, e->step, e->steps);
    if (to < 0) return;
    editor_go_back(e, to);
    p->heard_key = true;
    ada_edited(&p->a);
}

void write_in(play *p, Rectangle in, float chips, editor *e, const hand *h)
{
    const dress *d = &p->now;
    in.height -= STEPS_HIGH;
    box(in.x, in.y + in.height, in.width, 1, line_on(d));
    draw_undo(p, (Rectangle){in.x, in.y + in.height + 1, in.width, STEPS_HIGH - 1}, e);
    if (chips > 0) {
        const Rectangle under = {in.x, in.y + in.height - chips, in.width, chips};
        const float tab = p->a.next.n && !p->upright ? type_width(FACE_TEXT, 13, LOCAL(KEY_TAB), -1) + 18 : 0;
        in.height -= chips;
        box(under.x, under.y, under.width, 1, line_on(d));
        draw_chips(p, (Rectangle){under.x, under.y + 1, under.width - tab, under.height - 1}, d, false);
        if (tab > 0) type_draw(FACE_TEXT, 13, LOCAL(KEY_TAB), -1, under.x + under.width - tab + 8, under.y + 21, d->soft);
    }
    in = window_scroll(p, SCROLL_TEXT, in, false);
    draw_writing(p, (Rectangle){in.x, in.y + 6, in.width, in.height - 8}, e, h);
}

/* On a desk its commands are in the header. */
static void draw_text_window(play *p, Rectangle r, const char *nothing)
{
    ada *a = &p->a;
    asking_card *c = ada_writing(a);
    const float chips = chips_room(p);
    const hand h = {FACE_CODE, CODE, CODE_LINE, 14, words_of, nothing, wrong_in(c)};
    const bool engine = a->screen == SCREEN_ENGINE;
    const char *title = engine ? LOCAL(HELP_ENGINE_NAME) : LOCAL(COMMAND_SQL);
    window w = window_open(p, WINDOW_SQL, r);
    bool go, hint = false, clear = false, last = false, other = false;
    float clears;
    w.narrow = w.narrow || p->twinned;             /* beside Postgres */
    if (engine) window_close(p, &w);
    go = window_command(p, &w, THING(ON_BUTTON, 0), ada_done(a) ? LOCAL(COMMAND_NEXT) : LOCAL(COMMAND_RUN), LOCAL(KEY_ENTER));
    if (!engine && a->card && !a->right && a->hints < a->question.hints) hint = window_command(p, &w, THING(ON_BUTTON, 1), a->hints ? LOCAL(COMMAND_NEXT_HINT) : LOCAL(COMMAND_HINT), "F7");
    /* Without room for all of them, there is Clear: Undo leads back to the statement before as well, and Postgres has a key, but not on a phone. */
    clears = engine && c->text.now.n ? window_command_width(p, &w, LOCAL(COMMAND_CLEAR), NULL) : 0;
    if (clears > window_room(&w, title)) clears = 0;
    if (has_twin(p) && !p->twinned && window_command_width(p, &w, LOCAL(COMMAND_POSTGRES), "F10") + (p->upright ? 0 : clears) <= window_room(&w, title)) other = window_command(p, &w, THING(ON_BUTTON, 6), LOCAL(COMMAND_POSTGRES), "F10");
    if (clears > window_room(&w, title)) clears = 0;
    if (engine && window_command_width(p, &w, LOCAL(COMMAND_PREVIOUS), LOCAL(KEY_CTRL_P)) + clears <= window_room(&w, title)) last = window_command(p, &w, THING(ON_BUTTON, 3), LOCAL(COMMAND_PREVIOUS), LOCAL(KEY_CTRL_P));
    if (clears > 0) clear = window_command(p, &w, THING(ON_BUTTON, 2), LOCAL(COMMAND_CLEAR), NULL);
    window_title(p, &w, title);
    write_in(p, w.in, chips, &c->text, &h);
    if (go) run(p);
    else if (hint) take_hint(p);
    else if (clear) clear_engine(p);
    else if (last) ada_recall(a, 1);
    else if (other) p->twinned = true;
}

static void draw_text_card(play *p, Rectangle r, const char *nothing, bool laced)
{
    if (p->now.windows) {
        draw_text_window(p, r, nothing);
        return;
    }
    ada *a = &p->a;
    asking_card *c = ada_writing(a);
    const dress *d = &p->now;
    const float strip = strip_height(p), chips = chips_room(p), foot = 46 + STEPS_HIGH;
    const char *go = ada_done(a) ? LOCAL(COMMAND_NEXT) : LOCAL(COMMAND_RUN);
    const float w = button_width(p, go, LOCAL(KEY_ENTER));
    const Rectangle text = {r.x, r.y + strip + 8, r.width, r.height - strip - 8 - chips - foot};
    const hand h = in_code(nothing, c);
    const float y = r.y + r.height - 41;
    float x = r.x + 26;
    card(r, d, false, laced);
    draw_strip(p, (Rectangle){r.x + 14, r.y + 2, r.width - 28, strip}, &c->text);
    draw_writing(p, text, &c->text, &h);
    if (chips > 0) {
        draw_chips(p, (Rectangle){r.x + 14, r.y + r.height - foot - chips, r.width - 28, chips}, d, false);
        if (a->next.n && !p->upright) {
            const float tab = type_width(FACE_TEXT, 13, LOCAL(KEY_TAB), -1);
            box(r.x + r.width - tab - 26, r.y + r.height - foot - chips + 2, tab + 12, chips - 4, d->paper);
            type_draw(FACE_TEXT, 13, LOCAL(KEY_TAB), -1, r.x + r.width - tab - 20, r.y + r.height - foot - chips + 21, d->soft);
        }
    }
    draw_undo(p, (Rectangle){r.x + 21, r.y + r.height - foot + 1, r.width - 42, STEPS_HIGH - 1}, &c->text);
    if (button(p, THING(ON_BUTTON, 0), (Rectangle){r.x + r.width - w - 26, y, w, 33}, go, LOCAL(KEY_ENTER), true)) run(p);
    if (a->screen == SCREEN_NOTES && a->card && !a->right && a->hints < a->question.hints) {
        const char *hint = a->hints ? LOCAL(COMMAND_NEXT_HINT) : LOCAL(COMMAND_HINT);
        const float hint_w = button_width(p, hint, "F7");
        if (button(p, THING(ON_BUTTON, 1), (Rectangle){x, y, hint_w, 33}, hint, "F7", false)) take_hint(p);
        x += hint_w + 10;
    }
    if (a->screen == SCREEN_ENGINE && c->text.now.n) {
        const float clear_w = button_width(p, LOCAL(COMMAND_CLEAR), NULL);
        if (button(p, THING(ON_BUTTON, 2), (Rectangle){x, y, clear_w, 33}, LOCAL(COMMAND_CLEAR), NULL, false)) clear_engine(p);
        x += clear_w + 10;
    }
    if (a->screen == SCREEN_ENGINE) {
        const float back_w = button_width(p, LOCAL(COMMAND_PREVIOUS), LOCAL(KEY_CTRL_P));
        if (x + back_w < r.x + r.width - w - 30 && button(p, THING(ON_BUTTON, 3), (Rectangle){x, y, back_w, 33}, LOCAL(COMMAND_PREVIOUS), LOCAL(KEY_CTRL_P), false)) ada_recall(a, 1);
    }
}

/* ---- the answer ---- */

static const char *shown(const cell *c) { return c->type == CELL_NULL ? "NULL" : c->text; }

#define PLACE 16.0f                                /* a place on a map is so wide and high */

/* The column that is a map, or -1: see play_map() */
static int map_in(const play *p, const table *t)
{
    const int map = p->now.windows && p->map_n ? table_column(t, "map") : -1;
    for (int row = 0; map >= 0 && row < t->rows; row++)
        if (table_at(t, row, map)->type != CELL_TEXT || strlen(table_at(t, row, map)->text) > 60) return -1;
    return map;
}

static float line_of(const play *p, const table *t) { return map_in(p, t) < 0 ? CELL_LINE : PLACE; }

static int level_asked(const char *sql)
{
    const char *at = strstr(sql, "level");
    if (at) at += strcspn(at, "0123456789");
    return at && *at ? atoi(at) : 1;
}

static void draw_places(play *p, const char *line, int level, float x, float y, Color ink)
{
    const float z = p->zoom, top = roundf(y * z) / z, high = roundf((y + PLACE) * z) / z - top;
    for (int i = 0; line[i]; i++) {
        const float left = roundf((x + PLACE * (float)i) * z) / z, wide = roundf((x + PLACE * (float)(i + 1)) * z) / z - left;
        const char letter[2] = {line[i], 0};
        bool drawn = *letter == ' ';
        for (int k = 0; k < p->map_n; k++) {
            const Texture2D *t = &p->map[k].t;
            if (p->map[k].letter != *letter || (p->map[k].level && p->map[k].level != level)) continue;
            paint_picture(*t, (Rectangle){0, 0, (float)t->width, (float)t->height}, (Rectangle){left, top, wide, high}, Fade(WHITE, p->map[k].much));
            drawn = true;
        }
        if (!drawn) type_draw(FACE_CODE, CELL, letter, 1, left + (wide - type_width(FACE_CODE, CELL, letter, 1)) / 2, top + (high + type_cap(FACE_CODE, CELL)) / 2, ink);
    }
}

static float beside_cell(const play *p) { return p->upright ? 8 : 11; }

static void measure(play *p, const asking_card *c)
{
    const table *t = &c->answer.rows;
    const int map = map_in(p, t);
    const bool same = p->widths_of == c && p->widths_serial == c->serial;
    if (same && p->widths_zoom == p->zoom) return;
    p->widths_of = c;
    p->widths_serial = c->serial;
    p->widths_zoom = p->zoom;                      /* In a window of another size the letters are not as wide. */
    if (!same) p->row_shown = -1;
    for (int i = 0; i < t->columns; i++) {
        float w = type_width(FACE_BOLD, CELL, t->names[i], -1);
        for (int row = 0; row < t->rows; row++) {
            const char *s = shown(table_at(t, row, i));
            int n = 0;
            while (n < 60 && s[n] && s[n] != '\n') n++;
            w = fmaxf(w, i == map ? PLACE * (float)n : type_width(FACE_CODE, CELL, s, n));
        }
        p->widths[i] = (i == map ? w : fminf(w, 260)) + beside_cell(p) * 2;
        p->widest[i] = w + beside_cell(p) * 2;
    }
}

/* What is left beside the columns goes to those that would like to have more. */
static float column_width(const play *p, const table *t, int which, float room)
{
    float all = 0, wanted = 0;
    for (int i = 0; i < t->columns; i++) {
        all += p->widths[i];
        wanted += p->widest[i] - p->widths[i];
    }
    if (all >= room || wanted <= 0) return p->widths[which];
    return p->widths[which] + (p->widest[which] - p->widths[which]) * fminf(1, (room - all) / wanted);
}

static void draw_table(play *p, Rectangle r, const asking_card *c)
{
    const table *t = &c->answer.rows;
    const dress *d = &p->now;
    const int map = map_in(p, t), level = map < 0 ? 0 : level_asked(c->ran);
    const float head = CELL_LINE + 3, line = line_of(p, t), beside = beside_cell(p);
    const Rectangle body = {r.x, r.y + head, r.width, r.height - head};
    float all = 0, left, top, spare, widths[ASK_COLUMNS];
    dress own[THEMES];
    measure(p, c);
    for (int i = 0; i < t->columns; i++) all += widths[i] = column_width(p, t, i, r.width);
    spare = all < r.width ? r.width : all;
    left = r.x - scrolled(p, SCROLL_COLUMNS, r, all, true);
    top = body.y - scrolled(p, SCROLL_ROWS, body, line * (float)t->rows + (t->all > t->rows ? CELL_LINE : 4), false);
    if (c->about < 0)
        for (int i = 0; i < p->a.look.n; i++) own[i] = dress_beside(d, &p->a.look.themes[i]);
    clip(body);
    for (int row = 0; row < t->rows; row++) {
        const float y = top + line * (float)row, base = y + (line + type_cap(FACE_CODE, CELL)) / 2;
        const Rectangle whole = {r.x, y, r.width, line};
        const int owner = c->about < 0 ? c->owner[row] : -1;
        const dress *of = owner >= 0 ? &own[owner] : d;
        float x = left;
        if (y > body.y + body.height || y + line < body.y) continue;
        /* A row that is about another game than the page is a slip of that game's paper. */
        if (owner >= 0 && memcmp(&of->paper, &d->paper, sizeof(Color))) box(left, y, spare, CELL_LINE - 1, of->paper);
        else if (map < 0) box(left, y + CELL_LINE - 1, spare, 1, Fade(d->faint, 0.55f));
        if (hover(p, whole) && inside(body, p->mouse_x, p->mouse_y)) p->row_shown = row;
        if (held(p, THING(ON_ROW, row)) || hover(p, whole)) box(r.x, y, r.width, line - 1, Fade(of->ink, 0.09f));
        for (int i = 0; i < t->columns; i++) {
            const cell *v = table_at(t, row, i);
            const char *s = shown(v);
            const float w = widths[i] - beside * 2;
            const bool number = v->type == CELL_INTEGER || v->type == CELL_REAL;
            if (i == map) draw_places(p, s, level, x + beside, y, of->ink);
            else if (x < r.x + r.width && x + widths[i] > r.x) {
                const int length = (int)strcspn(s, "\n"), fits = type_fit(FACE_CODE, CELL, s, length, w + 1);
                const Color ink = v->type == CELL_NULL ? of->soft : of->ink;
                float at = x + beside;
                if (number) at += w - type_width(FACE_CODE, CELL, s, length);
                if (fits < length || s[length]) {
                    const int less = type_fit(FACE_CODE, CELL, s, length, w - 8);
                    at = type_draw(FACE_CODE, CELL, s, less, at, base, ink);
                    type_draw(FACE_CODE, CELL, "\xe2\x80\xa6", -1, at, base, of->soft);
                } else type_draw(FACE_CODE, CELL, s, length, at, base, ink);
            }
            x += widths[i];
        }
        if (inside(body, p->x, p->y) && tap(p, THING(ON_ROW, row), whole)) p->whole = row;
    }
    if (t->all > t->rows) {
        char more[80];
        snprintf(more, sizeof more, LOCAL_FOR(t->all - t->rows, RESULT_MORE_ROWS), (long long)(t->all - t->rows));
        type_draw(FACE_TEXT, 14, more, -1, r.x + 11, top + line * (float)t->rows + 16, d->soft);
    }
    clip_end();
    clip((Rectangle){r.x, r.y, r.width, head});
    for (int i = 0; i < t->columns; i++) {
        float x = left + beside;
        const bool number = t->rows && (table_at(t, 0, i)->type == CELL_INTEGER || table_at(t, 0, i)->type == CELL_REAL);
        const float w = widths[i] - beside * 2;
        if (number) x += fmaxf(0, w - type_width(FACE_BOLD, CELL, t->names[i], -1));
        type_draw(FACE_BOLD, CELL, t->names[i], type_fit(FACE_BOLD, CELL, t->names[i], -1, w + 6), x, r.y + 17, d->ink);
        left += widths[i];
    }
    box(r.x, r.y + head - 2, r.width, 1.5f, line_on(d));
    clip_end();
}

static void draw_verdict(const play *p, float x, float y, bool right)
{
    const dress *d = &p->now;
    if (!right) ring(x, y, 10, d->soft);
    else if (d->windows) disc(x, y, 9.5f, d->ink);
    else hole(x, y, 10, d);
}

/* What has become of a table that can be written to */
static void say_what_changed(const answer *it, char *about, size_t size)
{
    const int n = it->changed;
    const bool added = !strcmp(it->did, "added"), deleted = !strcmp(it->did, "deleted");
    if (n) snprintf(about, size, added ? LOCAL_FOR(n, RESULT_ROWS_ADDED) : deleted ? LOCAL_FOR(n, RESULT_ROWS_DELETED) : LOCAL_FOR(n, RESULT_ROWS_CHANGED), (long long)n, it->table);
    else snprintf(about, size, added ? LOCAL(RESULT_NO_ROW_ADDED) : deleted ? LOCAL(RESULT_NO_ROW_DELETED) : LOCAL(RESULT_NO_ROW_CHANGED), it->table);
}

/* How many rows there are, or what an UPDATE has done */
static void say_what_came(const asking_card *c, char *about, size_t size)
{
    const answer *it = &c->answer;
    if (!it->good) snprintf(about, size, "%s", LOCAL(RESULT_ERROR));
    else if (it->update && it->did && strcmp(it->table, "ui")) say_what_changed(it, about, size);
    else if (it->update) snprintf(about, size, LOCAL_FOR(it->changed, RESULT_DOCUMENTS_CHANGED), (long long)it->changed);
    else if (!it->rows.all) snprintf(about, size, "%s", LOCAL(RESULT_NO_ROWS));
    else snprintf(about, size, LOCAL_FOR(it->rows.all, RESULT_ROWS), (long long)it->rows.all);
}

/* The line at the top: what has come of the statement, and what can be done now */
static void say_what_is_next(play *p)
{
    ada *a = &p->a;
    const asking_card *c = ada_writing(a);
    const bool engine = a->screen == SCREEN_ENGINE;
    char about[160];
    if (!c) return;
    if (engine && a->begun && c->asked) {
        say(p, LOCAL(SAYS_EDIT_THE_STATEMENT), p->user == USER_OTHER ? local_of(p->other->name) : LOCAL(DESK_ADA));
        return;
    }
    if (!c->asked) {
        if (engine) say(p, "%s", LOCAL(SAYS_ENTER_OR_SELECT_A_TABLE));
        else if (!a->card) say(p, "%s", LOCAL(SAYS_IS_AN_EXAMPLE));
        else say(p, "%s", LOCAL(SAYS_ENTER_A_STATEMENT));
        return;
    }
    say_what_came(c, about, sizeof about);
    if (!c->answer.good) say(p, "%s", LOCAL(SAYS_HAS_AN_ERROR));
    else if (ada_done(a)) say(p, a->card ? LOCAL(SAYS_CORRECT) : LOCAL(SAYS_NEXT), about);
    else if (!engine && a->card && !a->right) say(p, LOCAL(SAYS_NOT_CORRECT), about);
    else if (c->answer.rows.rows) say(p, LOCAL(SAYS_SELECT_A_ROW), about);
    else say(p, "%s.", about);
}

static float draw_result(play *p, Rectangle r, bool draw)
{
    ada *a = &p->a;
    const asking_card *c = ada_writing(a);
    const answer *it = &c->answer;
    const dress *d = &p->now;
    const bool noted = a->screen == SCREEN_NOTES && a->card > 0, windows = d->windows;
    const float side = windows ? 14 : 26;
    char about[160];
    float y = r.y + (windows ? 10 : 14), x = r.x + side, w = r.width - side * 2, table_h;
    if (!it->good) {
        const float code_h = type_block_height(FACE_CODE, 14, it->error, w, 20, 5), advice_h = it->advice[0] ? type_block_height(FACE_TEXT, EM, it->advice, w, 23, 6) + 6 : 0;
        const float head = windows ? 0 : 28;
        if (draw) {
            if (!windows) type_draw(FACE_BOLD, 19, LOCAL(RESULT_ERROR), -1, x, y + 17, d->ink);
            type_block(FACE_CODE, 14, it->error, x, y + head, w, 20, 5, d->accent);
            if (it->advice[0]) type_block(FACE_TEXT, EM, it->advice, x, y + head + 6 + code_h, w, 23, 6, d->ink);
        }
        return head + code_h + advice_h + (windows ? 24 : 30);
    }
    if (noted && a->says[0]) {
        const float says_h = type_block_height(FACE_TEXT, EM, a->says, w - 34, 23, 0);
        if (draw) {
            draw_verdict(p, x + 9, y + 12, a->right);
            type_block(FACE_TEXT, EM, a->says, x + 34, y, w - 34, 23, 0, d->ink);
        }
        y += fmaxf(says_h, 24) + 8;
    }
    say_what_came(c, about, sizeof about);
    if (draw && !windows) {
        type_draw(FACE_TEXT, 14, about, -1, x, y + 13, d->soft);
        if (has_icon(p, SCREEN_BUILDER) && ada_can_add(a)) {
            const char *make = LOCAL(COMMAND_ADD_TO_SCRUBAPPED);
            const float make_w = type_width(FACE_TEXT, 14, make, -1);
            const Rectangle at = {r.x + r.width - 26 - make_w - 6, y - 7, make_w + 12, 28};
            type_draw(FACE_TEXT, 14, make, -1, at.x + 6, y + 13, hover(p, at) ? d->ink : d->accent);
            if (tap(p, THING(ON_BUTTON, 4), at)) p->makes_card = true;
        } else if (it->rows.rows && r.width > 420) {
            const char *tip = LOCAL(RESULT_SELECT_A_ROW);
            type_draw(FACE_TEXT, 14, tip, -1, r.x + r.width - 26 - type_width(FACE_TEXT, 14, tip, -1), y + 13, d->soft);
        }
    }
    y += windows ? 0 : 22;
    if (windows && (!it->rows.columns || !it->rows.rows)) {
        /* What the line at the top says is all that there is. */
        if (draw) type_draw(FACE_TEXT, EM, about, -1, x, y + 15, d->ink);
        return y - r.y + 32;
    }
    if (!it->rows.columns || !it->rows.rows) return y - r.y + 10;
    table_h = CELL_LINE + 3 + line_of(p, &it->rows) * (float)it->rows.rows + (it->rows.all > it->rows.rows ? CELL_LINE : 4);
    if (windows) {
        /* The table has the rest of the window, with a bar at its side, and one below if it is wider than that. */
        const float bar = p->scrolls[SCROLL_COLUMNS].most > 0 ? 13 : 0;
        if (draw) {
            Rectangle in = {r.x, y - 4, r.width, r.y + r.height - y + 4};
            box(in.x, in.y - 1, in.width, 1, y > r.y + 12 ? d->ink : BLANK);
            in = window_scroll(p, SCROLL_ROWS, in, false);
            if (bar > 0) in = window_scroll(p, SCROLL_COLUMNS, in, true);
            draw_table(p, (Rectangle){in.x + 4, in.y + 2, in.width - 5, in.height - 3}, c);
        }
        return y - r.y + table_h + 4 + bar;
    }
    if (draw) draw_table(p, (Rectangle){r.x + 15, y, r.width - 30, fminf(table_h, r.y + r.height - y - 14)}, c);
    return y - r.y + table_h + 14;
}

/* The window that the answer comes in. Returns how high it wants to be. */
static float draw_result_window(play *p, Rectangle r, bool draw)
{
    ada *a = &p->a;
    window w;
    if (!draw) return draw_result(p, (Rectangle){r.x + 1.5f, r.y, r.width - window_sides(p), r.height}, false) + window_head(p) + 1.5f;
    w = window_open(p, WINDOW_ANSWER, r);
    if (has_icon(p, SCREEN_BUILDER) && ada_can_add(a) && window_command(p, &w, THING(ON_BUTTON, 4), LOCAL(COMMAND_ADD_TO_SCRUBAPPED), NULL)) p->makes_card = true;
    window_title(p, &w, LOCAL(HELP_RESULT_NAME));
    clip(w.in);
    draw_result(p, w.in, true);
    clip_end();
    return 0;
}

/* ---- a Note's card ---- */

static float draw_question(play *p, Rectangle r, bool draw)
{
    ada *a = &p->a;
    const note *n = &a->course.notes[a->note];
    const dress *d = &p->now;
    const float side = d->windows ? 16 : 26, x = r.x + side, w = r.width - side * 2;
    float y = r.y + 15, end;
    if (draw && !d->windows) {
        /* as large as it can be beside the holes */
        const float head = type_width(FACE_BOLD, 21, n->id, -1) + 12 + type_width(FACE_TEXT, 21, n->title, -1), room = r.width - 76 - (float)n->n * 22;
        const float em = head > room ? 21 * room / head : 21;
        end = type_draw(FACE_BOLD, em, n->id, -1, x, y + 17, d->ink);
        type_draw(FACE_TEXT, em, n->title, -1, end + 12, y + 17, d->ink);
        for (int i = 0; i < n->n; i++) {
            const float at = r.x + r.width - 34 - (float)(n->n - 1 - i) * 22;
            const Rectangle place = {at - 11, r.y, 22, 44};
            if (ada_is_answered(a, a->note, i + 1)) hole(at, y + 10, 6.5f, d);
            else ring(at, y + 10, 6.5f, hover(p, place) ? d->ink : d->faint);
            if (a->card == i + 1) box(at - 5, y + 21, 10, 2, d->ink);
            if (tap(p, THING(ON_CARD, i), place)) {
                ada_open_note(a, a->note, i + 1);
                return 0;
            }
        }
    }
    y += d->windows ? -2 : 34;
    if (!a->card) {
        for (int i = 0; i < n->paragraphs; i++) {
            y += draw ? type_block(FACE_TEXT, EM, n->says[i], x, y, w, 23.5f, 0, d->ink) : type_block_height(FACE_TEXT, EM, n->says[i], w, 23.5f, 0);
            y += 9;
        }
    } else {
        const char *hint = ada_hint_now(a);
        y += draw ? type_block(FACE_TEXT, 18, a->question.asks, x, y, w, 26, 0, d->ink) : type_block_height(FACE_TEXT, 18, a->question.asks, w, 26, 0);
        if (hint) {
            const bool code = a->hints == a->question.hints && a->question.hints > 1;
            const face f = code ? FACE_CODE : FACE_TEXT;
            const float em = code ? 14.5f : EM, high = type_block_height(f, em, hint, w - 16, 22, 0);
            y += 14;
            if (draw) {
                box(x, y, 2.5f, high, d->accent);
                type_block(f, em, hint, x + 16, y, w - 16, 22, 0, d->second);
            }
            y += high;
        }
        y += 6;
    }
    return y - r.y + 10;
}

/* The question in its window: which Note it is, and a place for each of its questions, with a dot for an answer. Returns false if
 * somebody has gone to another one, or closed it. */
static bool draw_question_window(play *p, Rectangle r, float asks_h, bool scrolls)
{
    ada *a = &p->a;
    const note *n = &a->course.notes[a->note];
    const dress *d = &p->now;
    window w = window_open(p, WINDOW_QUESTION, r);
    Rectangle in = w.in;
    char title[100];
    float wide = p->upright ? 24 : 17;
    int to = -1;
    window_close(p, &w);
    snprintf(title, sizeof title, "%s: %s", n->id, n->title);
    if ((wide + w.between) * (float)n->n > window_room(&w, title)) {
        /* Closer to each other they leave more of it to the title. */
        wide -= p->upright ? 2 : 3;
        w.between = 1;
    }
    for (int i = n->n - 1; i >= 0; i--) {
        bool pressed;
        const Rectangle at = window_place(p, &w, THING(ON_CARD, i), wide, a->card == i + 1, &pressed);
        if (ada_is_answered(a, a->note, i + 1)) disc(at.x + at.width / 2, at.y + at.height / 2, 5, d->ink);
        else ring(at.x + at.width / 2, at.y + at.height / 2, 5, d->ink);
        if (pressed) to = i;
    }
    window_title(p, &w, window_has_room(&w, title) ? title : n->id);
    if (to >= 0) {
        ada_open_note(a, a->note, to + 1);
        return false;
    }
    if (scrolls) {
        in = window_scroll(p, SCROLL_CARD, in, false);
        if (p->look_at_hint) scroll_to(p, SCROLL_CARD, asks_h - 80, asks_h, in.height);
        p->look_at_hint = false;
        in.y -= scrolled(p, SCROLL_CARD, in, asks_h, false);
    }
    clip((Rectangle){w.in.x, w.in.y, in.width, w.in.height});
    draw_question(p, in, true);
    clip_end();
    return true;
}

/* What a row is about: the picture whose name is in it. If the mouse hasn't been on any, it is the first that has one. Or -1. A title can be
 * that of a painting and of a poem. Where there is a shelf, it is the poem. */
static int picture_of(play *p, const asking_card *c)
{
    const table *t = &c->answer.rows;
    const int pointed = p->widths_of == c && p->widths_serial == c->serial ? p->row_shown : -1;
    if (!c->asked || !c->answer.good || (p->now.windows && page_beside(p, c))) return -1;
    for (int row = pointed < 0 ? 0 : pointed; row < (pointed < 0 ? t->rows : pointed + 1); row++)
        for (int k = 0; k < t->columns; k++) {
            const int which = picture_called(p, table_at(t, row, k)->text);
            if (which >= 0) return which;
        }
    return -1;
}

#define WRITE_HERE LOCAL(FIELD_STATEMENT)

static void draw_note_windows(play *p, Rectangle r)
{
    ada *a = &p->a;
    const asking_card *c = &a->notes;
    const float gap = 12, frame_h = window_head(p) + 1.5f;
    const bool written = a->card && a->course.notes[a->note].questions[a->card - 1].written && c->asked && c->answer.good;
    const int card_before = a->card, which = picture_of(p, c);
    const note *n = &a->course.notes[a->note];
    const bool reads = which < 0 && page_beside(p, c);                     /* the row is about something on the shelf, */
    const bool hears = which < 0 && !reads && passage_beside(p, c);        /* or in the music */
    if (!p->upright) {
        /* A verse needs more room than a picture. */
        const float left_w = roundf(r.width * (p->user == USER_OTHER ? 0.47f : 0.42f)), right_x = r.x + left_w + gap, right_w = r.width - left_w - gap;
        const float asks_h = draw_question(p, (Rectangle){0, 0, left_w - window_sides(p) - 16, r.height}, false);
        const float asks_room = fminf(which >= 0 || reads || hears ? r.height * 0.56f : r.height, fmaxf(asks_h + frame_h + 4, 150));
        const float open = c->asked ? fminf(r.height * 0.52f, text_card_height(p, right_w, written ? 0 : r.height)) : fminf(r.height, text_card_height(p, right_w, r.height));
        const float twin = twin_height(p, right_w), left = r.height - asks_room - gap;
        const bool keys = p->keys_up > 0.5f;       /* Then there is no room for the answer. */
        const float write_h = !keys ? open : twin > 0 ? fminf(r.height * 0.5f, open) : r.height;
        if (left > 110) {
            /* Under the question is what a row is about, the picture or the page, or else what she has written about it. */
            const Rectangle under = {r.x, r.y + asks_room + gap, left_w, left};
            if (reads) draw_reading(p, (Rectangle){under.x, under.y, under.width, fminf(left, reading_height(p, &p->beside, left_w))}, &p->beside, false);
            else if (hears) draw_passage(p, (Rectangle){under.x, under.y, under.width, fminf(left, passage_height(p))});
            else if (which >= 0) {
                const float shape = picture_height(p, which, 1), wide = fminf(left_w, fmaxf(150, (left - frame_h) / shape + 3));
                draw_picture(p, (Rectangle){r.x, under.y, wide, fminf(left, picture_height(p, which, wide - 3) + frame_h)}, which);
            } else if (n->quote) draw_quote(p, (Rectangle){r.x, under.y, left_w, fminf(left, 290)}, n->quote, n->quote_from);
        }
        if (!draw_question_window(p, (Rectangle){r.x, r.y, left_w, asks_room}, asks_h, true)) return;
        draw_text_card(p, (Rectangle){right_x, r.y, right_w, write_h}, WRITE_HERE, false);
        if (a->card != card_before || !ada_writing(a)) return;
        {
            Rectangle room = {right_x, r.y + write_h + gap, right_w, r.height - write_h - gap};
            const float twin_h = fminf(twin, c->asked && !keys ? fmaxf(room.height * 0.46f, 90) : room.height);
            if (twin_h > 0 && room.height > 60) {
                draw_twin(p, (Rectangle){room.x, room.y, room.width, twin_h});
                room.y += twin_h + gap;
                room.height -= twin_h + gap;
            }
            if (!c->asked || keys || room.height < 60) return;
            draw_result_window(p, (Rectangle){room.x, room.y, room.width, fminf(room.height, fmaxf(draw_result_window(p, room, false), 70))}, true);
        }
    } else {
        /* One under the other, and all of it goes up and down together. */
        const float asks_h = draw_question(p, (Rectangle){0, 0, r.width - window_sides(p), r.height}, false) + frame_h, write_h = text_card_height(p, r.width, written ? 0 : 260);
        const Rectangle ideal = {r.x, 0, r.width, 420}, view = {r.x - 6, r.y, r.width + 12, r.height};
        const float result_h = c->asked ? fminf(fmaxf(draw_result_window(p, ideal, false), 70), 420) : 0;
        const float twin_h = twin_height(p, r.width), after = twin_h > 0 ? twin_h + gap : 0;       /* between what is written and the answer */
        const float picture_w = reads || hears ? r.width : r.width * 0.6f;
        const float picture_h = which >= 0 ? picture_height(p, which, picture_w - 3) + frame_h : reads ? fminf(330, reading_height(p, &p->beside, picture_w)) : hears ? passage_height(p) : 0;
        const float all = asks_h + gap + write_h + after + (c->asked ? gap + result_h : 0) + (picture_h > 0 ? gap + picture_h : 0) + 4;
        float top;
        p->slides = true;
        if (p->look_at_answer && p->keys_up < 0.2f) {
            scroll_to(p, SCROLL_CARD, asks_h + after, asks_h + gap + write_h + gap + after + fminf(result_h, r.height * 0.6f), r.height);
            p->look_at_answer = false;
        }
        if (p->look_at_hint) scroll_to(p, SCROLL_CARD, 0, asks_h, r.height);
        else if (p->heard_key || (keys_wanted(p) && keys_move(p))) scroll_to(p, SCROLL_CARD, asks_h, asks_h + gap + write_h + gap, r.height);        /* what is written is seen */
        p->look_at_hint = false;
        top = r.y - scrolled(p, SCROLL_CARD, view, all, false);
        if (!draw_question_window(p, (Rectangle){r.x, top, r.width, asks_h}, asks_h, false)) return;
        draw_text_card(p, (Rectangle){r.x, top + asks_h + gap, r.width, write_h}, WRITE_HERE, false);
        if (a->card != card_before || !ada_writing(a)) return;
        if (twin_h > 0) draw_twin(p, (Rectangle){r.x, top + asks_h + gap + write_h + gap, r.width, twin_h});
        if (!c->asked) return;
        top += after;
        draw_result_window(p, (Rectangle){r.x, top + asks_h + gap + write_h + gap, r.width, result_h}, true);
        if (picture_h > 0) {
            const Rectangle at = {r.x + r.width - picture_w, top + asks_h + gap + write_h + gap + result_h + gap, picture_w, picture_h};
            if (reads) draw_reading(p, at, &p->beside, false);
            else if (hears) draw_passage(p, at);
            else draw_picture(p, at, which);
        }
    }
}

void draw_note(play *p, Rectangle r)
{
    ada *a = &p->a;
    const asking_card *c = &a->notes;
    const float gap = 11;
    if (p->now.windows) {
        draw_note_windows(p, r);
        say_what_is_next(p);
        return;
    }
    /* What was written out for somebody is read once it has run, and then the answer needs the room. */
    const bool written = a->card && a->course.notes[a->note].questions[a->card - 1].written && c->asked && c->answer.good;
    if (!p->upright) {
        const float left_w = roundf(r.width * 0.42f), right_x = r.x + left_w + 18, right_w = r.width - left_w - 18;
        const float asks_h = draw_question(p, (Rectangle){r.x, r.y, left_w, r.height}, false), asks_room = fminf(r.height - 4, fmaxf(asks_h + 8, 190));
        const Rectangle left = {r.x, r.y, left_w, asks_room};
        const float open = c->asked ? fminf(r.height * 0.52f, text_card_height(p, right_w, written ? 0 : r.height)) : fminf(r.height - 4, text_card_height(p, right_w, r.height));
        const float write_h = p->keys_up > 0.5f ? r.height - 4 : open;
        int card_before = a->card;
        float top;
        card(left, &p->now, false, false);
        if (p->look_at_hint) scroll_to(p, SCROLL_CARD, asks_h - 80, asks_h, left.height);
        p->look_at_hint = false;
        top = left.y - scrolled(p, SCROLL_CARD, left, asks_h, false);
        clip(left);
        draw_question(p, (Rectangle){left.x, top, left.width, left.height}, true);
        clip_end();
        if (a->card != card_before) return;
        if (r.height - asks_room > 200) {
            /* What is left under the question is hers. */
            const float high = fminf(r.height - asks_room - 4, 250);
            silhouette((Rectangle){r.x + 20, p->keys_top - high, high * silhouette_shape(), high}, Fade(mixed(p->now.backdrop, BLACK, 0.45f), 0.8f));
        }
        if (c->asked && p->keys_up < 0.5f) {
            const Rectangle room = {right_x, r.y + write_h + gap, right_w, r.height - write_h - gap - 4};
            const Rectangle result = {room.x, room.y, room.width, fminf(room.height, fmaxf(draw_result(p, room, false), 60))};
            draw_text_card(p, (Rectangle){right_x, r.y, right_w, write_h}, WRITE_HERE, true);
            if (a->card != card_before || !ada_writing(a)) return;
            card(result, &p->now, true, false);
            for (int side = 0; side < 2; side++) {
                const float x = side ? right_x + right_w - card_lace() : right_x + card_lace();
                cord(x, r.y + write_h - 8, result.y + 8, &p->now);
            }
            draw_result(p, result, true);
        } else draw_text_card(p, (Rectangle){right_x, r.y, right_w, write_h}, WRITE_HERE, false);
    } else {
        /* One under the other, and all of it goes up and down together. */
        const float asks_h = draw_question(p, (Rectangle){r.x, r.y, r.width, r.height}, false);
        const float write_h = text_card_height(p, r.width, written ? 0 : 260);
        const Rectangle ideal = {r.x, 0, r.width, 420};
        const float result_h = c->asked ? fminf(fmaxf(draw_result(p, ideal, false), 60), 420) : 0;
        const float all = asks_h + gap + write_h + (c->asked ? gap + result_h : 0) + 4;
        const Rectangle view = {r.x - 6, r.y, r.width + 12, r.height};
        const int card_before = a->card;
        float top;
        if (p->look_at_answer && p->keys_up < 0.2f) {
            scroll_to(p, SCROLL_CARD, asks_h, asks_h + gap + write_h + gap + fminf(result_h, r.height * 0.6f), r.height);
            p->look_at_answer = false;
        }
        if (p->look_at_hint) scroll_to(p, SCROLL_CARD, 0, asks_h, r.height);
        else if (p->heard_key || (keys_wanted(p) && keys_move(p))) scroll_to(p, SCROLL_CARD, asks_h, asks_h + gap + write_h + gap, r.height);        /* what is written is seen */
        p->look_at_hint = false;
        top = r.y - scrolled(p, SCROLL_CARD, view, all, false);
        card((Rectangle){r.x, top, r.width, asks_h}, &p->now, false, true);
        draw_question(p, (Rectangle){r.x, top, r.width, asks_h}, true);
        if (a->card != card_before) return;
        for (int side = 0; side < 2; side++) {
            const float x = side ? r.x + r.width - card_lace() : r.x + card_lace();
            cord(x, top + asks_h - 8, top + asks_h + gap + 1, &p->now);
        }
        draw_text_card(p, (Rectangle){r.x, top + asks_h + gap, r.width, write_h}, WRITE_HERE, c->asked);
        if (a->card != card_before || !ada_writing(a)) return;
        if (c->asked) {
            const Rectangle result = {r.x, top + asks_h + gap + write_h + gap, r.width, result_h};
            card(result, &p->now, true, false);
            for (int side = 0; side < 2; side++) {
                const float x = side ? r.x + r.width - card_lace() : r.x + card_lace();
                cord(x, result.y - gap - 8, result.y + 8, &p->now);
            }
            draw_result(p, result, true);
        }
    }
}

/* ---- the Engine ---- */

/* The tables and their columns, as long as there is no answer yet */
static void draw_store(play *p, Rectangle r)
{
    static const struct { const char *name; local_phrase says; const char *columns; } tables[] = {
        {"analytics", {TEXT_TABLE_ANALYTICS}, "id  occurred_at  event  properties  game  session  tick"},
        {"session", {TEXT_TABLE_SESSION}, "id  game  started_at  ended_at  ticks"},
        {"game", {TEXT_TABLE_GAME}, "name  title  says"},
        {"story", {TEXT_TABLE_STORY}, "id  time  game  line"},
        {"kind", {TEXT_TABLE_KIND}, "game  event  title  story"},
        {"field", {TEXT_TABLE_FIELD}, "game  event  name  type  label  control  unit  says  required"},
        {"ui", {TEXT_TABLE_UI}, "id  document  shipped"}};
    const dress *d = &p->now;
    const int own = (int)(sizeof tables / sizeof *tables), n = own + p->a.stored, across = p->upright ? 1 : 2;
    /* What a game has brought is what somebody will ask about, so it comes right after what has happened there. A shelf comes first. */
    const int before = p->user == USER_OTHER ? 0 : 2;
    const float each = 66, all = each * (float)((n + across - 1) / across) + 44, w = (r.width - 40 - (d->windows ? 14 : 0)) / (float)across;
    float top;
    if (d->windows) {
        const window w = window_open(p, WINDOW_STORE, r);
        window_title(p, &w, LOCAL(HELP_TABLES_NAME));
        r = window_scroll(p, SCROLL_CARD, w.in, false);
        top = r.y - 30 - scrolled(p, SCROLL_CARD, r, all - 30, false);
    } else {
        card(r, d, false, false);
        top = r.y - scrolled(p, SCROLL_CARD, r, all, false);
    }
    clip(r);
    if (!d->windows) type_draw(FACE_BOLD, EM, LOCAL(HELP_TABLES_NAME), -1, r.x + 26, top + 27, d->ink);
    for (int i = 0; i < n; i++) {
        const Rectangle t = {r.x + 20 + w * (float)(i % across), top + 38 + each * (float)(i / across), w, each};
        const store_table *brought = i >= before && i < before + p->a.stored ? &p->a.store[i - before] : NULL;
        const int k = i < before ? i : i - p->a.stored;
        const char *name = brought ? brought->name : tables[k].name;
        float x;
        if (hover(p, t) || held(p, THING(ON_STORE, i))) box(t.x, t.y, t.width - 6, t.height - 2, Fade(d->faint, 0.4f));
        x = type_draw(FACE_CODE, CODE, name, -1, t.x + 6, t.y + 21, d->accent);
        type_block(FACE_TEXT, 13.5f, brought ? brought->says : local_of(tables[k].says), x + 10, t.y + 21 - (17 + type_cap(FACE_TEXT, 13.5f)) / 2, t.x + t.width - x - 20, 17, 1, d->soft);
        type_block(FACE_CODE, 13, brought ? brought->columns : tables[k].columns, t.x + 6, t.y + 27, t.width - 20, 17, 2, d->ink);
        if (inside(r, p->x, p->y) && tap(p, THING(ON_STORE, i), t)) {
            char sql[80];
            snprintf(sql, sizeof sql, "SELECT * FROM %s", name);
            editor_replace(&p->a.engine.text, sql);
            ada_edited(&p->a);
            run(p);
        }
    }
    clip_end();
}

static float draw_answer_of(play *p, Rectangle under)
{
    Rectangle result = under;
    result.height = fminf(under.height, fmaxf(draw_result_window(p, under, false), 70));
    draw_result_window(p, result, true);
    if (p->makes_card) ada_make_card(&p->a);
    p->makes_card = false;
    return result.height;
}

/* What is shown beside an answer of one row: a painting, by its number, or one of these */
enum { A_TEXT = -1, THE_PICTURE = -2 };

static void draw_thing(play *p, Rectangle at, int which)
{
    if (at.height < 80) return;
    if (which == THE_PICTURE) draw_hung(p, hung_window(p, at));
    else if (which == A_TEXT) {
        at.height = fminf(at.height, reading_height(p, &p->beside, at.width));
        draw_reading(p, at, &p->beside, false);
    } else {
        at.height = fminf(at.height, picture_height(p, which, at.width - window_sides(p)) + window_head(p) + 1.5f);
        draw_picture(p, at, which);
    }
}

/* The picture of the desktop is behind the windows of the Engine, at the bottom, so that most of it can be seen, and all of it once somebody
 * takes it up. It is as large as it was before. What is beside a statement lies on its edge. */
static void draw_behind(play *p, Rectangle r, float y)
{
    Rectangle at = hung_place(p, r);
    at.x = fmaxf(r.x + ASKEW, r.x + r.width - roundf(r.width * BESIDE) + ASKEW + 16 - at.width);
    at.y = roundf(fminf(y, p->h - 120));
    draw_hung(p, at);
}

/* If the answer is one row, and that is about a painting, or about something on the shelf, then this is what there is to see. It is shown as
 * large as it can be: beside the statement and the row, or on a phone under them. The first statement of a desk with a picture has that there,
 * whatever its rows are about.
 *
 * A desk opens like that. Beside each other the windows are not in line, and the answer lies on the edge of what it is about, as if somebody
 * had put them there. So it can be seen that they can be moved. A text is covered only where nothing is written. */
static void draw_one_thing(play *p, Rectangle r, int which, const char *nothing)
{
    const bool reads = which == A_TEXT;
    const float gap = 11, head = window_head(p) + 1.5f, shape = which >= 0 ? 1 / picture_height(p, which, 1) : 0;
    const float wide = reads ? roundf(r.width * BESIDE) : which == THE_PICTURE ? hung_place(p, r).width : fminf(r.width * 0.56f, (r.height - 4 - head) * shape + 3);
    const float left = p->upright ? r.width : r.width - wide - (which == THE_PICTURE ? 0 : gap);
    const float write_h = text_card_height(p, left, r.height * (p->upright ? 0.3f : 0.6f)), from = r.y + write_h + gap;
    if (p->upright) {
        float result_h;
        Rectangle at;
        draw_text_card(p, (Rectangle){r.x, r.y, left, write_h}, nothing, false);
        if (p->a.screen != SCREEN_ENGINE) return;
        result_h = draw_answer_of(p, (Rectangle){r.x, from, left, fminf(150, r.y + r.height - 4 - from)});
        at = (Rectangle){r.x, from + result_h + gap, r.width, r.y + r.height - 4 - from - result_h - gap};
        if (which >= 0) at.width = fminf(at.width, (at.height - head) * shape + 3);
        else if (!reads) at = hung_window(p, at);
        at.x += (r.width - at.width) / 2;
        if (p->a.screen == SCREEN_ENGINE) draw_thing(p, at, which);
    } else {
        /* A picture can be covered a little more than a text. */
        const float over = reads ? 18 : which >= 0 ? 52 : 26, more = reads ? 9 : which >= 0 ? 0 : 24, lower = from + ASKEW - 2;
        const Rectangle result = {r.x + over, lower, left + more, r.y + r.height - 4 - lower};
        if (has_hung(p) && reads) draw_behind(p, r, lower + fmaxf(draw_result_window(p, result, false), 70) + 4);
        draw_thing(p, which == THE_PICTURE ? hung_place(p, r) : (Rectangle){r.x + left + gap + ASKEW, r.y + ASKEW + 2, wide, r.height - 4}, which);
        draw_text_card(p, (Rectangle){r.x, r.y, left, write_h}, nothing, false);
        if (p->a.screen == SCREEN_ENGINE) draw_answer_of(p, result);
    }
}

void draw_engine(play *p, Rectangle r)
{
    const char *const nothing = LOCAL(FIELD_SELECT);
    ada *a = &p->a;
    const asking_card *c = &a->engine;
    const float gap = 11, width = r.width;
    const bool keys = p->keys_up > 0.5f, twinned = p->twinned && has_twin(p) && (!p->upright || !keys), aside = twinned && width > 560;        /* Postgres is beside it, or under it. */
    const float write_w = aside ? roundf((width - gap) / 2) : width;
    const int which = !p->now.windows ? A_TEXT : a->begun && c->asked && has_hung(p) ? THE_PICTURE : picture_of(p, c);
    const bool reads = p->now.windows && which == A_TEXT && page_beside(p, c);
    float most = r.height * (twinned && !aside ? 0.3f : 0.56f), write_h, twin_h = 0, beside = 0;
    bool hears = false;
    Rectangle under;
    say_what_is_next(p);
    if ((which == THE_PICTURE || ((which >= 0 || reads) && c->answer.rows.all == 1)) && !keys && !twinned) {
        draw_one_thing(p, r, which, nothing);
        return;
    }
    if (c->asked && !twinned && which < 0) {
        /* What the answer doesn't need, the text can have. */
        const float needs = p->now.windows ? draw_result_window(p, r, false) : draw_result(p, r, false);
        if (r.height - gap - 4 - fmaxf(needs, 70) > most) most = r.height - gap - 4 - fmaxf(needs, 70);
    }
    write_h = text_card_height(p, write_w, most);
    if (keys && r.height - write_h - gap - 4 < (c->asked ? 60 : 75)) write_h = r.height - 4;
    if (aside) write_h = fmaxf(write_h, fminf(twin_height(p, write_w), r.height * 0.5f));
    else if (twinned) twin_h = fminf(twin_height(p, width), r.height * (c->asked ? 0.32f : 0.5f)) + gap;
    under = (Rectangle){r.x, r.y + write_h + twin_h + gap, width, r.height - write_h - twin_h - gap - 4};
    if (c->asked && p->now.windows) {
        hears = which < 0 && !reads && passage_beside(p, c);
        beside = width <= 480 ? 0 : which >= 0 ? roundf(width * 0.3f) : reads || hears ? roundf(width * 0.42f) : 0;
    }
    if (has_hung(p) && !p->upright && !keys) {
        /* Its header is below the rows, if there are so few. */
        const Rectangle rows = {under.x, under.y, under.width - (beside > 0 ? beside + gap : 0), under.height};
        draw_behind(p, r, c->asked && rows.height >= 60 ? rows.y + fminf(rows.height, fmaxf(draw_result_window(p, rows, false), 70)) + 4 : r.y + r.height * 0.55f);
    }
    draw_text_card(p, (Rectangle){r.x, r.y, write_w, write_h}, nothing, c->asked && under.height > 60);
    if (a->screen != SCREEN_ENGINE) return;
    if (aside) draw_twin(p, (Rectangle){r.x + write_w + gap, r.y, width - write_w - gap, write_h});
    else if (twinned) draw_twin(p, (Rectangle){r.x, r.y + write_h + gap, width, twin_h - gap});
    if (under.height < 60) return;
    if (c->asked && p->now.windows) {
        const float below = hears && beside <= 0 && under.height > 260 ? fminf(passage_height(p), under.height * 0.5f) : 0;        /* On a phone it is under the rows. */
        const float result_h = draw_answer_of(p, (Rectangle){under.x, under.y, under.width - (beside > 0 ? beside + gap : 0), under.height - (below > 0 ? below + gap : 0)});
        const Rectangle side = {under.x + under.width - beside, under.y, beside, under.height};
        if (a->screen != SCREEN_ENGINE) return;
        if (hears && beside > 0) draw_passage(p, (Rectangle){side.x, side.y, side.width, fminf(side.height, passage_height(p))});
        else if (below > 0) draw_passage(p, (Rectangle){under.x, under.y + result_h + gap, under.width, below});
        if (beside > 0 && reads) draw_reading(p, (Rectangle){side.x, side.y, side.width, fminf(side.height, reading_height(p, &p->beside, beside))}, &p->beside, false);
        else if (beside > 0 && which >= 0) draw_picture(p, (Rectangle){side.x, side.y, side.width, fminf(side.height, picture_height(p, which, beside - window_sides(p)) + window_head(p) + 1.5f)}, which);
    } else if (c->asked) {
        const Rectangle result = {under.x, under.y, under.width, fminf(under.height, fmaxf(draw_result(p, under, false), 60))};
        card(result, &p->now, true, false);
        for (int side = 0; side < 2; side++) {
            const float x = side ? r.x + width - card_lace() : r.x + card_lace();
            cord(x, r.y + write_h - 8, result.y + 8, &p->now);
        }
        draw_result(p, result, true);
        if (p->makes_card) ada_make_card(a);
        p->makes_card = false;
    } else draw_store(p, under);
}

/* ---- one row, all of it ---- */

static void draw_fields(play *p, const table *t, Rectangle in, float label, float y)
{
    const dress *d = &p->now;
    const float side = d->windows ? 14 : 26;
    clip(in);
    for (int i = 0; i < t->columns; i++) {
        const cell *v = table_at(t, p->whole, i);
        type_draw(FACE_BOLD, 14, t->names[i], type_fit(FACE_BOLD, 14, t->names[i], -1, label - 8), in.x + side, y + 15, d->soft);
        y += type_block(FACE_CODE, 14, shown(v), in.x + side + label, y, in.width - label - side * 2, 20, 0, v->type == CELL_NULL ? d->soft : d->ink) + 9;
        box(in.x + side, y - 5, in.width - side * 2, 1, Fade(d->faint, 0.6f));
    }
    clip_end();
}

/* On a desk it is a window that lies on the others. */
static bool draw_whole_window(play *p, const table *t, Rectangle r, float all, float label)
{
    window w;
    Rectangle in;
    char which[60];
    bool close, before, after;
    if (!p->upright) {
        /* beside the picture that it may be about */
        r.x = 218;
        r.y = desk_strip(p) + 42;
        r.width = fminf(496, p->w - r.x - 92);
    }
    r.height = fminf(p->h - r.y - 30, all + 22 + window_head(p));
    p->row_shown = p->whole;
    if (tap_beside(p, window_where(p, WINDOW_ROW, r))) return false;
    w = window_open(p, WINDOW_ROW, r);
    close = window_command(p, &w, THING(ON_AWAY, 0), LOCAL(COMMAND_CLOSE), LOCAL(KEY_ESC));
    after = window_command(p, &w, THING(ON_AWAY, 2), "\xe2\x86\x92", NULL);
    before = window_command(p, &w, THING(ON_AWAY, 1), "\xe2\x86\x90", NULL);
    snprintf(which, sizeof which, LOCAL(ROW_WHICH), p->whole + 1LL, (long long)t->all);
    window_title(p, &w, which);
    say(p, LOCAL(SAYS_ALL_VALUES), p->whole + 1LL);
    in = window_scroll(p, SCROLL_WHOLE, w.in, false);
    draw_fields(p, t, in, label, in.y + 10 - scrolled(p, SCROLL_WHOLE, in, all + 16, false));
    if ((before || key(p, KEY_UP)) && p->whole > 0) p->whole--;
    if ((after || key(p, KEY_DOWN)) && p->whole + 1 < t->rows) p->whole++;
    return !close;
}

bool draw_whole(play *p)
{
    const asking_card *c = ada_writing(&p->a);
    const table *t;
    const dress *d = &p->now;
    const float m = p->upright ? 12 : 60, close_w = button_width(p, LOCAL(COMMAND_CLOSE), LOCAL(KEY_ESC));
    Rectangle r = {m, p->upright ? 50 : 34, p->w - m * 2, p->h - (p->upright ? 62 : 68)}, view = {r.x, r.y + 8, r.width, r.height - 62};
    float all = 0, label = 0;
    if (!c || !c->answer.good || p->whole >= c->answer.rows.rows) return false;
    t = &c->answer.rows;
    for (int i = 0; i < t->columns; i++) label = fmaxf(label, type_width(FACE_BOLD, 14, t->names[i], -1));
    label = fminf(label, r.width * 0.34f) + 16;
    for (int i = 0; i < t->columns; i++) all += type_block_height(FACE_CODE, 14, shown(table_at(t, p->whole, i)), r.width - label - 52, 20, 0) + 9;
    view.height = fminf(view.height, all + 16);
    r.height = view.height + 62;
    if (d->windows) return draw_whole_window(p, t, r, all, label);
    if (tap_beside(p, r)) return false;
    box(0, 0, p->w, p->h, Fade(BLACK, 0.5f));
    card(r, d, false, false);
    draw_fields(p, t, view, label, view.y + 8 - scrolled(p, SCROLL_WHOLE, view, all + 16, false));
    if (key(p, KEY_DOWN) && p->whole + 1 < t->rows) p->whole++;
    if (key(p, KEY_UP) && p->whole > 0) p->whole--;
    {
        const float foot = r.y + r.height - 44;
        const Rectangle before = {r.x + 26, foot, 44, 33}, after = {r.x + 76, foot, 44, 33};
        char which[60];
        if (button(p, THING(ON_AWAY, 1), before, "\xe2\x86\x90", NULL, false) && p->whole > 0) p->whole--;
        if (button(p, THING(ON_AWAY, 2), after, "\xe2\x86\x92", NULL, false) && p->whole + 1 < t->rows) p->whole++;
        snprintf(which, sizeof which, LOCAL(WHICH_OF), p->whole + 1LL, (long long)t->all);
        type_draw(FACE_TEXT, 14, which, -1, r.x + 132, foot + 21, d->soft);
        if (button(p, THING(ON_AWAY, 0), (Rectangle){r.x + r.width - close_w - 26, foot, close_w, 33}, LOCAL(COMMAND_CLOSE), LOCAL(KEY_ESC), true)) return false;
    }
    return true;
}

/* ---- the keys ---- */

/* Up and down go by the lines that are seen, not by those that were written. */
bool line_step(play *p, editor *e, int way)
{
    const hand *h = &p->hand;
    line lines[MOST_LINES];
    const int n = lines_of(e, h, p->hand_width, lines), here = line_at(lines, n, e->now.cursor), to = here + way;
    float x;
    if (to < 0 || to >= n) return false;
    x = type_width(h->face, h->em, e->now.s + lines[here].at, e->now.cursor - lines[here].at);
    editor_go(e, lines[to].at + type_fit(h->face, h->em, e->now.s + lines[to].at, lines[to].n, x + 2), p->in->shift);
    return true;
}

bool editing_key(play *p, editor *e, int k)
{
    const input *in = p->in;
    const bool word = in->control || in->alt;
    if (k == KEY_BACKSPACE) editor_back(e, word);
    else if (k == KEY_DELETE) editor_delete(e, word);
    else if (k == KEY_LEFT) editor_step(e, -1, word, in->shift);
    else if (k == KEY_RIGHT) editor_step(e, 1, word, in->shift);
    else if (k == KEY_HOME) editor_go(e, 0, in->shift);
    else if (k == KEY_END) editor_go(e, e->now.n, in->shift);
    else if (!in->control) return false;
    else if (k == KEY_A) editor_select_all(e);
    else if (k == KEY_Z) {
        if (in->shift) editor_redo(e);
        else editor_undo(e);
    } else if (k == KEY_Y) editor_redo(e);
    else if (k == KEY_C || k == KEY_X) {
        int from, n = editor_selected(e, &from);
        free(p->copied);
        p->copied = copy_of(n ? e->now.s + from : e->now.s);
        if (n) p->copied[n] = 0;
        if (n && k == KEY_X) editor_back(e, false);
    } else return false;
    p->heard_key = p->heard_key || k == KEY_BACKSPACE;
    return true;
}

bool typed(play *p, editor *e)
{
    const input *in = p->in;
    if (!in->letters[0] || in->control) return false;
    for (const char *s = in->letters; *s;) {
        char one[8];
        int codepoint, n = type_next(s, &codepoint);
        snprintf(one, sizeof one, "%.*s", n, s);
        if (codepoint >= 0x20) editor_type(e, one);
        s += n;
    }
    return p->heard_key = true;
}

void desk_keys(play *p)
{
    ada *a = &p->a;
    asking_card *c = ada_writing(a);
    editor *e = &c->text;
    const input *in = p->in;
    const int note_before = a->note, card_before = a->card;
    bool touched = false;
    for (int i = 0; i < in->pressed; i++) {
        const int k = in->keys[i];
        touched = true;
        if (k == KEY_ENTER || k == KEY_KP_ENTER) {
            if (in->shift) editor_type(e, "\n");
            else run(p);
            if (a->note != note_before || a->card != card_before) return;
        } else if (k == KEY_TAB) {
            if (a->next.n) ada_take(a, 0);
            p->heard_key = true;
        } else if (editing_key(p, e, k)) continue;
        else if (k == KEY_UP) {
            if (!line_step(p, e, -1) && a->screen == SCREEN_ENGINE && !in->shift) ada_recall(a, 1);
        } else if (k == KEY_DOWN) {
            if (!line_step(p, e, 1) && a->recalled) ada_recall(a, -1);
        } else if (k == KEY_F7) take_hint(p);
        else if (k == KEY_F10 && has_twin(p)) p->twinned = !p->twinned;
        else if (k == KEY_PAGE_DOWN) p->scrolls[SCROLL_ROWS].at += 180;
        else if (k == KEY_PAGE_UP) p->scrolls[SCROLL_ROWS].at -= 180;
        else if (in->control && k == KEY_P) ada_recall(a, 1);
        else if (in->control && k == KEY_N) ada_recall(a, -1);
    }
    if (typed(p, e)) touched = true;
    if (touched) ada_edited(a);
}
