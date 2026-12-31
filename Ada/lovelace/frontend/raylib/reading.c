/*
 * The shelf: a field for what somebody looks for, what has been found, and the page that it is from. Such a page is also beside the
 * rows of an answer, where Ada has her paintings. All of this is in windows, whatever the look.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define VERSE 15.5f
#define VERSE_LINE 21.0f
#define SIDE 14.0f
#define NARROW 320.0f                              /* a page that is no wider has less at its sides, */
#define TURN 22.0f                                 /* and so far the rest of a verse is set in that doesn't fit */
#define BAR 16.0f
#define HEAD 21.0f                                 /* the line at the top of a page, with who has written it, and when */

/* ---- a page ---- */

static float side_of(float width) { return width <= NARROW ? 9 : SIDE; }

/* Where each of its lines is, for this width. It is worked out once, as Endymion has a thousand of them in each book. Verses are a little
 * smaller if that is what it takes to have each on one line. */
static void lay(play *p, const page *it, float width)
{
    const float side = side_of(width);
    float y = 12 + HEAD, em = VERSE;
    int part = 1;
    if (p->laid.of == it && p->laid.serial == it->serial && p->laid.width == width && p->laid.zoom == p->zoom) return;
    p->laid.tops = realloc(p->laid.tops, (size_t)(it->n + 1) * sizeof *p->laid.tops);
    if (!p->laid.tops) abort();
    for (int i = 0; !it->prose && i < it->n; i++) {
        const float room = width - side * 2 - (float)it->lines[i].indent * 13, long_one = type_width(FACE_TEXT, VERSE, it->lines[i].text, -1);
        if (long_one > room && !type_is_star()) em = fminf(em, floorf(VERSE * room / long_one * 3.96f) / 4);
    }
    if (em < 12.5f) em = 14;                          /* some of them are too long for that */
    if (it->note) y += type_block_height(FACE_TEXT, 13.5f, it->note, width - side * 2, 18, 0) + 12;
    for (int i = 0; i < it->n; i++) {
        const page_line *l = &it->lines[i];
        const float in = side + (float)l->indent * 13;
        float high = type_block_height(FACE_TEXT, em, l->text, width - in - side, VERSE_LINE, 0);
        /* What doesn't fit is set in, and has less room there. */
        if (!it->prose && high > VERSE_LINE * 1.5f) high = type_block_height(FACE_TEXT, em, l->text, width - in - side - TURN, VERSE_LINE, 0);
        if (l->part != part) y += it->prose ? 9 : 12;
        part = l->part;
        p->laid.tops[i] = y;
        y += high;
    }
    p->laid.tops[it->n] = y;
    p->laid.all = y + 14;
    p->laid.em = em;
    p->laid.of = it;
    p->laid.serial = it->serial;
    p->laid.width = width;
    p->laid.zoom = p->zoom;
}

float reading_height(play *p, const page *it, float width)
{
    lay(p, it, width - window_sides(p) - BAR);
    return p->laid.all + window_head(p) + 1.5f;
}

static void draw_line(const play *p, const page *it, int i, Rectangle in, float y)
{
    const dress *d = &p->now;
    const page_line *l = &it->lines[i];
    const float high = p->laid.tops[i + 1] - p->laid.tops[i] - (i + 1 < it->n && it->lines[i + 1].part != l->part ? it->prose ? 9 : 12 : 0);
    const float side = side_of(in.width), left = side + (float)l->indent * 13, room = in.width - left - side, em = p->laid.em;
    if (it->at == i + 1) box(in.x + 2, y, in.width - 5, high, Fade(d->accent, 0.13f));
    if (it->at == i + 1 || l->changed) box(in.x + 2, y, 3, high, d->accent);
    if (it->prose || high < VERSE_LINE * 1.5f) type_block(FACE_TEXT, em, l->text, in.x + left, y, room, VERSE_LINE, 0, d->ink);
    else {
        /* The first of it is where the verse begins, and the rest is set in. */
        const int first = type_fit(FACE_TEXT, em, l->text, -1, room - TURN);
        int n = first;
        while (n && l->text[n] && l->text[n] != ' ') n--;
        if (!n) n = first;
        type_draw(FACE_TEXT, em, l->text, n, in.x + left, y + (VERSE_LINE + type_cap(FACE_TEXT, em)) / 2, d->ink);
        while (l->text[n] == ' ') n++;
        type_block(FACE_TEXT, em, l->text + n, in.x + left + TURN, y + VERSE_LINE, room - TURN, VERSE_LINE, 0, d->ink);
    }
}

/* Somebody turns to another printing. What is read there stays where it is in the window, whatever it says now: the line that it is open for,
 * or else the first of the others that the other printing has as well. */
static void turn_page(play *p, page *it, int printing, Rectangle in)
{
    struct { int line; float top; } seen[64];
    scroll *s = &p->scrolls[SCROLL_PAGE];
    const float width = p->laid.width;
    int n = 0;
    if (p->turned == it && p->turned_serial == it->serial && p->laid.of == it && p->laid.serial == it->serial)
        for (int i = 0; i < it->n && n < 64; i++) {
            if (p->laid.tops[i] < s->at || p->laid.tops[i + 1] > s->at + in.height) continue;
            seen[n].line = it->lines[i].line;
            seen[n++].top = p->laid.tops[i] - s->at;
            if (it->at == i + 1) {
                seen[0] = seen[n - 1];
                n = 1;
                break;
            }
        }
    if (!ada_turn_page(&p->a, it, printing)) return;
    p->heard_key = true;
    for (int i = 0; i < n; i++) {
        const int at = page_line_at(it, seen[i].line);
        if (!at) continue;
        lay(p, it, width);
        *s = (scroll){.at = p->laid.tops[at - 1] - seen[i].top};
        p->turned = it;
        p->turned_serial = it->serial;
        return;
    }
}

/* It opens at the line that it is about, with some of what is before it. Its window can get another width while it is open: the windows are still
 * finding their places, or a phone is turned. Then it opens there once more, unless somebody has moved it. In that case the first line that was
 * in sight stays there. */
static void keep_place(play *p, const page *it, float height)
{
    const bool other = p->turned != it || p->turned_serial != it->serial;
    const float opens = it->at ? fmaxf(0, fminf(p->laid.all - height, p->laid.tops[it->at - 1] - height * 0.36f)) : 0;
    scroll *s = &p->scrolls[SCROLL_PAGE];
    if (other) {
        *s = (scroll){.at = opens};
        p->turned = it;
        p->turned_serial = it->serial;
    } else if (s->at == p->place.opens) s->at = opens;
    else if (p->laid.width != p->place.width) {
        s->at = p->laid.tops[p->place.line] - p->place.above;
        s->goes = false;
    }
    p->place.opens = opens;
}

static void know_place(play *p, const page *it)
{
    const float at = p->scrolls[SCROLL_PAGE].at;
    p->place.width = p->laid.width;
    for (p->place.line = 0; p->place.line < it->n - 1 && p->laid.tops[p->place.line] < at;) p->place.line++;
    p->place.above = p->laid.tops[p->place.line] - at;
}

bool draw_reading(play *p, Rectangle r, page *it, bool closes)
{
    const dress *d = &p->now;
    window w = window_open(p, WINDOW_READING, r);
    Rectangle in = w.in;
    const bool close = closes && window_command(p, &w, THING(ON_AWAY, 4), LOCAL(COMMAND_CLOSE), LOCAL(KEY_ESC));
    char title[160], whose[200];
    float top;
    snprintf(title, sizeof title, "%s", it->title);
    /* A page says itself who has written it and when, and where it was printed like that. */
    if (it->printings) {
        /* It goes round: after the last printing comes the first. */
        const bool later = window_command(p, &w, THING(ON_AWAY, 6), "\xe2\x86\x92", NULL), earlier = window_command(p, &w, THING(ON_AWAY, 5), "\xe2\x86\x90", NULL);
        const int way = p->under ? 0 : later || key(p, KEY_F9) ? 1 : earlier || key(p, KEY_F8) ? -1 : 0;
        if (way) turn_page(p, it, (it->printing - 1 + way + it->printings) % it->printings + 1, w.in);
        if (strstr(title, " (")) *strstr(title, " (") = 0;         /* What it is called here says who has printed it. */
        snprintf(whose, sizeof whose, "%s. %s", it->who, it->printed);
    } else if (it->sheet) snprintf(whose, sizeof whose, LOCAL(ROOM_PROOF_SHEET), it->who);
    else if (it->year) snprintf(whose, sizeof whose, "%s, %d", it->who, it->year);
    else snprintf(whose, sizeof whose, "%s", it->who);
    window_title(p, &w, title);
    lay(p, it, w.in.width - BAR);
    keep_place(p, it, in.height);
    if (p->laid.all > in.height) in = window_scroll(p, SCROLL_PAGE, in, false);
    in.width = w.in.width - BAR;
    top = in.y - scrolled(p, SCROLL_PAGE, in, p->laid.all, false);
    know_place(p, it);
    clip(in);
    draw_name(FACE_TEXT, 13.5f, whose, in.x + side_of(in.width), top + 23, in.width - side_of(in.width) * 2, d->soft, d->soft);
    if (it->note) type_block(FACE_TEXT, 13.5f, it->note, in.x + side_of(in.width), top + HEAD + 10, in.width - side_of(in.width) * 2, 18, 0, d->soft);
    for (int i = 0; i < it->n; i++)
        if (top + p->laid.tops[i + 1] > in.y && top + p->laid.tops[i] < in.y + in.height) draw_line(p, it, i, in, top + p->laid.tops[i]);
    clip_end();
    return close;
}

/* If the mouse hasn't been on any of the rows, it is the first that is from something. */
bool page_beside(play *p, const asking_card *c)
{
    const table *t = &c->answer.rows;
    const int pointed = p->widths_of == c && p->widths_serial == c->serial ? p->row_shown : -1;
    if (p->user != USER_OTHER || !c->asked || !c->answer.good || !t->rows) return false;
    if (p->beside_of != c || p->beside_serial != c->serial || p->beside_row != pointed) {
        p->beside_of = c;
        p->beside_serial = c->serial;
        p->beside_row = pointed;
        p->reads = false;
        for (int row = pointed < 0 ? 0 : pointed; !p->reads && row < (pointed < 0 ? t->rows < 5 ? t->rows : 5 : pointed + 1); row++) p->reads = page_follow(&p->beside, p->a.db, t, row);
    }
    return p->reads;
}

/* ---- what has been found ---- */

/* A line with what was found in it underlined. Returns how high it is. */
static float draw_found(const play *p, const char *s, float x, float y, float width, bool draw)
{
    const dress *d = &p->now;
    char bare[900];
    bool found[sizeof bare], on = false;
    line lines[6];
    int n = 0, count;
    for (; *s && n < (int)sizeof bare - 1; s++) {
        if (*s == FOUND_FROM) on = true;
        else if (*s == FOUND_TO) on = false;
        else {
            bare[n] = *s;
            found[n++] = on;
        }
    }
    bare[n] = 0;
    count = type_lines(FACE_TEXT, 16, bare, width, lines, 6);
    if (count > 6) count = 6;
    for (int i = 0; draw && i < count; i++) {
        const float base = y + 21 * (float)i + (21 + type_cap(FACE_TEXT, 16)) / 2;
        const int end = lines[i].at + lines[i].n;
        float at = x;
        for (int from = lines[i].at; from < end;) {
            int to = from;
            while (to < end && found[to] == found[from]) to++;
            {
                const float began = at;
                at = type_draw(FACE_TEXT, 16, bare + from, to - from, at, base, found[from] ? d->accent : d->ink);
                if (found[from]) box(began, base + 2.5f, at - began, 1.5f, d->accent);
            }
            from = to;
        }
    }
    return 21 * (float)count;
}

/* One of the rows, whatever there is just now. Returns how high it is. */
static float draw_row(const play *p, int row, Rectangle r, bool draw)
{
    const reader *it = &p->a.reader;
    const table *t = &it->rows.rows;
    const dress *d = &p->now;
    const char *title = table_at(t, row, READER_TITLE)->text, *who = table_at(t, row, READER_WHO)->text, *year = table_at(t, row, READER_YEAR)->text;
    const char *says = table_at(t, row, READER_LINE)->text, *more = table_at(t, row, READER_MORE)->text;
    const float x = r.x + 14, wide = r.width - 28;
    char about[300], number[40];
    float y = r.y + 7;
    if (it->shows == READER_FOUND) {
        y += draw_found(p, says, x, y, wide, draw);
        snprintf(about, sizeof about, "%s%s%s, %s", who, year[0] ? ", " : "", year, title);
        if (draw) draw_name(FACE_TEXT, 13.5f, about, x, y + 13, wide, d->soft, d->soft);
        return y + 23 - r.y;
    }
    if (it->shows == READER_BOOK) {
        snprintf(number, sizeof number, "%s %s", more, strcmp(more, "1") ? "lines" : "line");
        snprintf(about, sizeof about, "%s", says);
    } else {
        snprintf(number, sizeof number, "%s", table_at(t, row, READER_MORE + 1)->text);
        snprintf(about, sizeof about, "%s%s%s, %s", who, year[0] ? ", " : "", year, says);
    }
    if (draw) {
        const float room = wide - type_width(FACE_TEXT, 13.5f, number, -1) - 12;
        draw_name(FACE_BOLD, 16, title, x, y + 15, room, d->ink, d->ink);
        type_draw(FACE_TEXT, 13.5f, number, -1, x + room + 12, y + 15, d->soft);
        draw_name(FACE_TEXT, 14, about, x, y + 34, wide, d->soft, d->soft);
    }
    return 49;
}

/* What can be written there, with an example of each */
static void draw_ways(play *p, Rectangle r)
{
    static const struct { const char *words; local_phrase says; } ways[] = {
        {"nightingale", {TEXT_EXAMPLE_WORD}},
        {"\"thou art\"", {TEXT_EXAMPLE_PHRASE}},
        {"sun AND sea", {TEXT_EXAMPLE_AND}},
        {"art NOT \"thou art\"", {TEXT_EXAMPLE_NOT}},
        {"NEAR(beauty truth, 3)", {TEXT_EXAMPLE_NEAR}},
        {"whale*", {TEXT_EXAMPLE_STAR}}};
    enum { WAYS = sizeof ways / sizeof *ways };
    const dress *d = &p->now;
    const float each = 43;
    window w;
    r.height = fminf(r.height, each * WAYS + 10 + window_head(p) + 1.5f);
    w = window_open(p, WINDOW_WAYS, r);
    window_title(p, &w, LOCAL(HELP_EXAMPLES_NAME));
    clip(w.in);
    for (int i = 0; i < WAYS; i++) {
        const Rectangle t = {w.in.x, w.in.y + 5 + each * (float)i, w.in.width, each};
        if (hover(p, t) || held(p, THING(ON_STORE, i))) box(t.x, t.y, t.width, t.height, mixed(d->paper, d->ink, 0.10f));
        type_draw(FACE_CODE, 15, ways[i].words, -1, t.x + 14, t.y + 18, d->accent);
        type_draw(FACE_TEXT, 14, local_of(ways[i].says), -1, t.x + 14, t.y + 35, d->soft);
        if (tap(p, THING(ON_STORE, i), t)) {
            editor_replace(&p->a.reader.text, ways[i].words);
            look_for(p);
        }
    }
    clip_end();
}

/* Beside what has come is the page of the first of it. Nobody has asked for that one yet, so it isn't logged. */
static void turn_to_first(play *p)
{
    if (!p->upright) reader_turn(&p->a.reader, p->a.db, 0);
}

void look_for(play *p)
{
    ada_search(&p->a);
    if (p->a.reader.shows == READER_FOUND) sources_look(p, p->a.reader.words, &p->a.reader.rows.rows);
    turn_to_first(p);
    ada_edited(&p->a);
    p->a.next.n = 0;                               /* the words are whole */
    p->keys_open = false;
    p->choice = 0;
    p->heard_key = true;
    scroll_top(p, SCROLL_FOUND);
}

static void open_row(play *p, int row)
{
    const reader *it = &p->a.reader;
    const reader_shows before = it->shows;
    ada_open_page(&p->a, row);
    p->choice = it->shows == before ? row : 0;
    p->keys_open = false;
    if (it->shows == before) return;
    scroll_top(p, SCROLL_FOUND);
    turn_to_first(p);
}

static void draw_rows(play *p, Rectangle r)
{
    const reader *it = &p->a.reader;
    const table *t = &it->rows.rows;
    const dress *d = &p->now;
    const Rectangle in = window_scroll(p, SCROLL_FOUND, r, false);
    const float edition = it->shows == READER_BOOK ? type_block_height(FACE_TEXT, 14, it->edition, in.width - 28, 19, 0) + 20 : 0;
    float all = edition, y;
    int chosen = -1;
    for (int i = 0; i < t->rows; i++) {
        const float high = draw_row(p, i, in, false);
        if (i == p->choice && p->look_at_entry) scroll_to(p, SCROLL_FOUND, i ? all : 0, all + high, in.height);
        all += high;
    }
    p->look_at_entry = false;
    if (t->all > t->rows) all += 26;
    y = in.y - scrolled(p, SCROLL_FOUND, in, all, false);
    clip(in);
    if (edition > 0) {
        type_block(FACE_TEXT, 14, it->edition, in.x + 14, y + 8, in.width - 28, 19, 0, d->ink);
        box(in.x, y + edition - 1, in.width, 1, line_on(d));
        y += edition;
    }
    for (int i = 0; i < t->rows && y < in.y + in.height; i++) {
        const Rectangle at = {in.x, y, in.width, draw_row(p, i, in, false)};
        if (y + at.height > in.y) {
            const bool on = i == it->row || (shows_choice(p) && i == p->choice);
            if (on || held(p, THING(ON_FOUND, i))) box(at.x, at.y, at.width, at.height - 1, mixed(d->paper, d->ink, 0.14f));
            else if (hover(p, at)) box(at.x, at.y, at.width, at.height - 1, mixed(d->paper, d->ink, 0.07f));
            if (i == it->row) box(at.x, at.y, 4, at.height - 1, d->accent);
            draw_row(p, i, at, true);
            box(at.x + 14, at.y + at.height - 1, at.width - 28, 1, Fade(d->faint, 0.7f));
            if (inside(in, p->x, p->y) && tap(p, THING(ON_FOUND, i), at)) chosen = i;
        }
        y += at.height;
    }
    if (t->all > t->rows && y < in.y + in.height) {
        char more[80];
        snprintf(more, sizeof more, LOCAL_FOR(t->all - t->rows, SHELF_MORE_LINES), (long long)(t->all - t->rows));
        type_draw(FACE_TEXT, 14, more, -1, in.x + 14, y + 18, d->soft);
    }
    if (!t->rows) {
        const char *none = it->match ? LOCAL(SHELF_NOTHING) : LOCAL(SHELF_NO_WORD);
        type_block(FACE_TEXT, EM, none, in.x + 14, y + 10, in.width - 28, 23, 0, d->ink);
    }
    clip_end();
    if (chosen >= 0) open_row(p, chosen);
}

static void draw_search(play *p, Rectangle r)
{
    ada *a = &p->a;
    reader *it = &a->reader;
    const dress *d = &p->now;
    const hand h = {FACE_CODE, 16, 24, 12, false, LOCAL(FIELD_WORDS), NULL};
    const float field = 36, go_w = button_width(p, LOCAL(COMMAND_SEARCH), LOCAL(KEY_ENTER)), chips = p->keys_up < 0.5f && a->next.n ? 32 : 0;
    window w = window_open(p, WINDOW_SHELF, r);
    Rectangle in = w.in;
    const long long all = (long long)it->rows.rows.all;
    bool sql, books, go;
    window_close(p, &w);
    sql = window_command(p, &w, THING(ON_BUTTON, 5), LOCAL(COMMAND_SQL), NULL);
    books = it->shows != READER_BOOKS && window_command(p, &w, THING(ON_BUTTON, 6), LOCAL(COMMAND_BOOKS), NULL);
    if (it->shows == READER_BOOKS) say(p, LOCAL_FOR(all, SAYS_BOOKS), all);
    else if (it->shows == READER_BOOK) say(p, LOCAL_FOR(all, SAYS_TEXTS_OF_A_BOOK), it->book, all);
    else if (!it->match) say(p, "%s", LOCAL(SAYS_ENTER_WORDS));
    else if (!all) say(p, "%s", LOCAL(SAYS_NO_LINES));
    else say(p, LOCAL_FOR(all, SAYS_LINES_FOUND), all);
    window_title(p, &w, local_of(p->other->shelf));
    go = window_button(p, THING(ON_BUTTON, 0), (Rectangle){in.x + in.width - go_w - 6, in.y + 5, go_w, field - 10}, LOCAL(COMMAND_SEARCH), LOCAL(KEY_ENTER), false);
    draw_writing(p, (Rectangle){in.x, in.y + 6, in.width - go_w - 12, 24}, &it->text, &h);
    in.y += field;
    in.height -= field;
    box(in.x, in.y - 1, in.width, 1, line_on(d));
    if (chips > 0) {
        const float tab = p->upright ? 0 : type_width(FACE_TEXT, 13, LOCAL(KEY_TAB), -1) + 18;
        draw_chips(p, (Rectangle){in.x, in.y, in.width - tab, chips}, d, false);
        if (tab > 0) type_draw(FACE_TEXT, 13, LOCAL(KEY_TAB), -1, in.x + in.width - tab + 8, in.y + 20, d->soft);
        in.y += chips;
        in.height -= chips;
        box(in.x, in.y - 1, in.width, 1, line_on(d));
    }
    draw_rows(p, in);
    if (go) look_for(p);
    else if (sql) ada_take_sql(a);
    else if (books) {
        reader_books(it, a->db);
        scroll_top(p, SCROLL_FOUND);
        p->choice = 0;
    }
}

void draw_shelf(play *p, Rectangle r)
{
    reader *it = &p->a.reader;
    const bool open = it->row >= 0 && it->page.n;
    if (p->upright) {
        if (!open) draw_search(p, r);
        else {
            say(p, "%s", it->page.printings ? LOCAL(SAYS_ANOTHER_PRINTING) : LOCAL(SAYS_CLOSE_TO_RETURN));
            if (draw_reading(p, r, &it->page, true)) it->row = -1;
        }
        return;
    }
    {
        const float wide = roundf(r.width * 0.55f);
        const Rectangle beside = {r.x + wide + 12, r.y, r.width - wide - 12, r.height};
        draw_search(p, (Rectangle){r.x, r.y, wide, r.height});
        if (p->a.screen != SCREEN_SHELF || p->keys_up > 0.5f) return;
        if (it->row >= 0 && it->page.n) draw_reading(p, (Rectangle){beside.x, beside.y, beside.width, fminf(beside.height, reading_height(p, &it->page, beside.width))}, &it->page, false);
        else if (it->shows == READER_BOOKS) draw_ways(p, beside);
    }
}

void shelf_keys(play *p)
{
    ada *a = &p->a;
    reader *it = &a->reader;
    editor *e = &it->text;
    const input *in = p->in;
    bool touched = false;
    for (int i = 0; i < in->pressed; i++) {
        const int k = in->keys[i], rows = it->rows.rows.rows;
        if (k == KEY_ENTER || k == KEY_KP_ENTER) {
            /* What is written there is looked for, and then it opens what somebody has come to. */
            if (strcmp(e->now.s, it->words)) look_for(p);
            else open_row(p, p->choice);
            return;
        }
        if (k == KEY_TAB) {
            if (a->next.n) ada_take(a, 0);
            p->heard_key = true;
        } else if (k == KEY_DOWN || k == KEY_UP) {
            p->choice += k == KEY_DOWN ? 1 : -1;
            p->choice = p->choice >= rows ? rows - 1 : p->choice;
            p->choice = p->choice < 0 ? 0 : p->choice;
            p->look_at_entry = true;
        } else if (k == KEY_PAGE_DOWN) p->scrolls[it->row >= 0 ? SCROLL_PAGE : SCROLL_FOUND].at += 240;
        else if (k == KEY_PAGE_UP) p->scrolls[it->row >= 0 ? SCROLL_PAGE : SCROLL_FOUND].at -= 240;
        else if (editing_key(p, e, k)) touched = true;
    }
    if (typed(p, e)) touched = true;
    if (touched) ada_edited(a);
}
