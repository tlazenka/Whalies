/*
 * Scripts for the game that she comes with, if that has a language for them: play_scripts(). Somebody writes one and runs it, and the game beside it
 * does what it says. Below is what the script writes, and until there is one the text of the unit that says what it can use. What happens in the
 * game is in the log, as a session of it, and SQL leads from here to its events.
 *
 * While the page isn't there, or a question is asked, the game stands still, and the script with it. Nobody plays, so it goes on while the keys go
 * to another program.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"

#define TICKS 60.0f                                /* of the game in a second */
#define CODE 16.0f
#define LEADING 19.0f
#define GAP 11.0f
#define UNDER 1.5f                                 /* the line below what is in a window */
#define SIDE 14.0f

enum { LINES = 256 };

static bool runs(const play *p) { return p->script.is && p->script.is->state == SCRIPT_RUNS; }

/* ---- running one ---- */

static void stop(play *p)
{
    if (!runs(p)) return;
    p->script.by->stop(p->script.of);
    ada_script_ended(&p->a, p->script.is);
}

void script_run(play *p)
{
    ada *a = &p->a;
    const script_status *is;
    if (!p->script.of) return;
    if (runs(p)) {
        stop(p);
        return;
    }
    is = p->script.is = p->script.by->run(p->script.of, a->script.now.s);
    if (is->state == SCRIPT_WRONG && is->line) editor_go(&a->script, is->at, false);         /* The cursor goes there. */
    ada_script_ran(a, is);
    p->script.owed = 0;
    p->script.unit = false;
    p->heard_punch = is->state == SCRIPT_RUNS;
    p->keys_open = p->keys_open && !p->upright && is->state == SCRIPT_WRONG;
    scroll_top(p, SCROLL_ROWS);
}

void script_on(play *p)
{
    const bool rests = p->a.screen != SCREEN_SCRIPT || p->decides || p->menu || help_covers(p);
    int ticks;
    if (!runs(p)) return;
    p->script.owed = rests ? 0 : p->script.owed + p->dt * TICKS;
    ticks = (int)p->script.owed;
    p->script.owed -= (float)ticks;
    p->script.by->on(p->script.of, ticks);
    if (!runs(p)) ada_script_ended(&p->a, p->script.is);
}

void script_close(play *p)
{
    stop(p);
    if (p->script.of) p->script.by->close(p->script.of);
    p->script.of = NULL;
    p->script.is = NULL;
    p->script.tried = p->script.unit = false;
    p->script.picture = (Texture2D){0};
}

/* It is opened when it is seen for the first time. */
void script_picture(play *p)
{
    const scripting *by = p->script.by;
    if (!by || p->a.screen != SCREEN_SCRIPT) return;
    if (!p->script.tried) p->script.of = by->open(p->a.log);
    p->script.tried = true;
    if (p->script.of && (p->draw || !p->script.picture.id)) by->picture(p->script.of, &p->script.picture);
}

/* ---- the windows ---- */

/* On a phone the name of a window has no sign before it if the commands need the room. */
static bool has_room(const play *p, const window *w, const char *title, float width) { return width <= window_room(w, title) + (p->upright ? 13 : 0); }

/* Shows the unit again, if there is room for that command. */
static bool opens_unit(play *p, window *w, const char *title)
{
    if (!has_room(p, w, title, window_command_width(p, w, LOCAL(COMMAND_UNIT), NULL))) return false;
    if (window_command(p, w, THING(ON_BUTTON, 94), LOCAL(COMMAND_UNIT), NULL)) {
        p->script.unit = true;
        scroll_top(p, SCROLL_CARD);
    }
    return true;
}

static void draw_text(play *p, Rectangle r)
{
    ada *a = &p->a;
    editor *e = &a->script;
    const script_status *is = p->script.is;
    const char *title = local_of(p->script.by->name);
    const bool wrong = is && is->line && (is->state == SCRIPT_WRONG || is->state == SCRIPT_RAISED) && !strcmp(a->script_ran, e->now.s);
    const hand h = {FACE_CODE, CODE, LEADING, SIDE, a->scripts->words, NULL, wrong ? is->at : -1};
    window w = window_open(p, WINDOW_SCRIPT, r);
    bool go = false, clear = false, last = false;
    window_close(p, &w);
    if (p->script.of) go = window_command(p, &w, THING(ON_BUTTON, 90), runs(p) ? LOCAL(COMMAND_STOP) : LOCAL(COMMAND_RUN), "F9");
    const float clears = e->now.n ? window_command_width(p, &w, LOCAL(COMMAND_CLEAR), NULL) : 0;
    if (has_room(p, &w, title, window_command_width(p, &w, LOCAL(COMMAND_PREVIOUS), LOCAL(KEY_CTRL_P)) + clears)) last = window_command(p, &w, THING(ON_BUTTON, 91), LOCAL(COMMAND_PREVIOUS), LOCAL(KEY_CTRL_P));
    if (clears > 0 && has_room(p, &w, title, clears)) clear = window_command(p, &w, THING(ON_BUTTON, 92), LOCAL(COMMAND_CLEAR), NULL);
    window_title(p, &w, title);
    write_in(p, w.in, chips_room(p), e, &h);
    if (go) script_run(p);
    else if (last) ada_recall(a, 1);
    else if (clear) {
        editor_replace(e, "");
        ada_edited(a);
        keys_come(p);
    }
}

/* What a script can use, which is only to be read */
static void draw_unit(play *p, Rectangle r, bool closes)
{
    const char *s = p->script.by->unit;
    const hand h = {FACE_CODE, CODE, LEADING, SIDE, p->a.scripts->words, NULL, -1};
    window w = window_open(p, WINDOW_STORE, r);
    line lines[LINES];
    word words[WORDS_SEEN];
    const int count = words_in(&h, s, words);
    int n, at = 0;
    float top;
    if (closes && window_closes(p, &w, THING(ON_AWAY, 45), false)) p->script.unit = false;
    window_title(p, &w, p->script.by->unit_name);
    r = window_scroll(p, SCROLL_CARD, w.in, false);
    n = type_lines(h.face, h.em, s, r.width - SIDE * 2, lines, LINES);
    top = r.y + 6 - scrolled(p, SCROLL_CARD, r, LEADING * (float)n + 12, false);
    clip(r);
    for (int i = 0; i < n && i < LINES; i++) {
        const float y = top + LEADING * (float)i;
        if (y < r.y + r.height && y + LEADING > r.y) draw_words(p, &h, s, lines[i], r.x + SIDE, y + (LEADING + type_cap(h.face, h.em)) / 2, words, count, &at);
    }
    clip_end();
}

/* What it has written, and then what has gone wrong. `unit`: there was room for the command that opens it. True if somebody wants to go on with SQL. */
static bool draw_result(play *p, Rectangle r, bool *unit)
{
    const scripting *by = p->script.by;
    const script_status *is = p->script.is;
    const char *s = by->written(p->script.of);
    const bool wrong = is->state == SCRIPT_WRONG || is->state == SCRIPT_RAISED;
    char says[480] = "";
    window w = window_open(p, WINDOW_ANSWER, r);
    bool sql = false;
    const size_t n = strlen(s);
    float wide, written = 0, high, top;
    if (is->session) sql = window_command(p, &w, THING(ON_BUTTON, 93), LOCAL(COMMAND_SQL), NULL);
    *unit = opens_unit(p, &w, LOCAL(HELP_RESULT_NAME));
    window_title(p, &w, LOCAL(HELP_RESULT_NAME));
    if (wrong && is->line) snprintf(says, sizeof says, LOCAL(SCRIPT_LINE), (long long)is->line, is->error);
    else if (wrong) snprintf(says, sizeof says, "%s", is->error);
    r = window_scroll(p, SCROLL_ROWS, w.in, false);
    wide = r.width - SIDE * 2;
    if (n) written = type_block_height(FACE_CODE, CODE, s, wide, LEADING, 0) - (s[n - 1] == '\n' ? LEADING : 0);
    high = written + (wrong ? type_block_height(FACE_TEXT, EM, says, wide, LEADING, 0) + (n ? 6 : 0) : 0) + 12;
    if (n != p->script.shown) scroll_to(p, SCROLL_ROWS, high - 1, high, r.height);
    p->script.shown = n;
    top = r.y + 6 - scrolled(p, SCROLL_ROWS, r, high, false);
    clip(r);
    if (n) type_block(FACE_CODE, CODE, s, r.x + SIDE, top, wide, LEADING, 0, p->now.ink);
    if (wrong) type_block(FACE_TEXT, EM, says, r.x + SIDE, top + written + (n ? 6 : 0), wide, LEADING, 0, p->now.ink);
    clip_end();
    return sql;
}

/* The picture keeps its shape in a window that somebody has made larger. */
static void draw_played(play *p, Rectangle r, bool unit)
{
    const scripting *by = p->script.by;
    window w = window_open(p, WINDOW_GAME, r);
    if (unit) opens_unit(p, &w, local_of(by->game));
    window_title(p, &w, local_of(by->game));
    box(w.in.x, w.in.y, w.in.width, w.in.height, BLACK);
    if (!p->script.picture.id) {
        type_block(FACE_TEXT, EM, LOCAL(GAME_NOT_HERE), w.in.x + SIDE, w.in.y + 24, w.in.width - SIDE * 2, 22, 0, WHITE);
        return;
    }
    const float wide = fminf(w.in.width, w.in.height * by->shape), high = wide / by->shape;
    paint_drawn(p->script.picture, (Rectangle){w.in.x + (w.in.width - wide) / 2, w.in.y + (w.in.height - high) / 2, wide, high});
}

/* The game is as high as the page, and the others are beside it. On a phone it is below the text, and only once a script has run. */
void draw_script(play *p, Rectangle r)
{
    const script_status *is = p->script.is;
    const bool keys = p->keys_up > 0.5f, unit = !is || p->script.unit, wrong = is && is->state == SCRIPT_WRONG;
    const float head = window_head(p) + UNDER, sides = window_sides(p), all = r.height - 4, gap = p->upright ? 8 : GAP;
    Rectangle text = {r.x, r.y, r.width, all}, game = {0}, below;
    bool sql = false, asked = true;                /* asked: for the unit, if that isn't there */
    if (!p->script.by) return;
    if (!p->upright) {
        game = (Rectangle){r.x, r.y, roundf((all - head) * p->script.by->shape) + sides, all};
        game.x += r.width - game.width;
        text.width -= game.width + gap;
    }
    text.height = keys ? wrong ? all - 84 : all : roundf(all * (!p->upright || unit || wrong ? 0.64f : 0.44f));
    below = (Rectangle){r.x, r.y + text.height + gap, text.width, all - text.height - gap};
    if (p->upright && !keys && !unit && !wrong) {
        game = (Rectangle){r.x, below.y, fminf(roundf((below.height - head) * p->script.by->shape) + sides, roundf(r.width * 0.62f)), below.height};
        below.x += game.width + gap;
        below.width -= game.width + gap;
    }
    draw_text(p, text);
    if (p->a.screen != SCREEN_SCRIPT) return;
    if (below.height >= 60) {
        if (unit || !p->script.is) draw_unit(p, below, p->script.is != NULL);
        else sql = draw_result(p, below, &asked);
    }
    if (game.width > 0) draw_played(p, game, !asked);
    if (sql) ada_take_sql(&p->a);
}

/* ---- the keys ---- */

/* To the beginning of the line that the cursor is in, or to its end */
static void to_side(editor *e, int k, bool select)
{
    int to = e->now.cursor;
    if (k == KEY_HOME) while (to && e->now.s[to - 1] != '\n') to--;
    else to += (int)strcspn(e->now.s + to, "\n");
    editor_go(e, to, select);
}

void script_keys(play *p)
{
    ada *a = &p->a;
    editor *e = &a->script;
    const input *in = p->in;
    bool touched = in->pressed > 0;
    for (int i = 0; i < in->pressed; i++) {
        const int k = in->keys[i];
        if (k == KEY_F9) script_run(p);
        else if (k == KEY_ENTER || k == KEY_KP_ENTER) {
            editor_new_line(e);
            p->heard_key = true;
        } else if (k == KEY_TAB) {
            if (a->next.n) ada_take(a, 0);
            p->heard_key = true;
        } else if (!in->control && (k == KEY_HOME || k == KEY_END)) to_side(e, k, in->shift);
        else if (editing_key(p, e, k)) continue;
        else if (k == KEY_UP || k == KEY_DOWN) line_step(p, e, k == KEY_UP ? -1 : 1);
        else if (k == KEY_PAGE_UP || k == KEY_PAGE_DOWN) {
            for (int n = 0; n < 10 && line_step(p, e, k == KEY_PAGE_UP ? -1 : 1); n++) { }
        } else if (in->control && k == KEY_P) ada_recall(a, 1);
        else if (in->control && k == KEY_N) ada_recall(a, -1);
    }
    if (typed(p, e)) touched = true;
    if (touched) ada_edited(a);
}
