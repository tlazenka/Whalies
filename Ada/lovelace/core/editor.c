/*
 * Where somebody writes SQL (see editor.h).
 */
#include "editor.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static bool part(char c) { return isalnum((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80; }
static bool inside(char c) { return ((unsigned char)c & 0xc0) == 0x80; }         /* not the first byte of a letter */

/* Before a change: letters that are typed one after another are one step back. */
static void keep(editor *e, char kind)
{
    e->changed = true;
    e->taken = false;
    if (kind == e->last && kind != 0 && e->step == e->steps && e->steps) return;
    e->last = kind;
    if (e->step == STEPS_BACK) {
        memmove(e->past, e->past + 1, (STEPS_BACK - 1) * sizeof *e->past);
        e->step--;
    }
    e->past[e->step++] = e->now;
    e->steps = e->step;
}

static void put(writing *w, int from, int to, const char *s)
{
    int n = (int)strlen(s);
    if (w->n - (to - from) + n > WRITTEN) {
        n = WRITTEN - w->n + (to - from);
        while (n > 0 && inside(s[n])) n--;
    }
    memmove(w->s + from + n, w->s + to, (size_t)(w->n - to + 1));
    memcpy(w->s + from, s, (size_t)n);
    w->n += n - (to - from);
    w->cursor = w->mark = from + n;
}

int editor_selected(const editor *e, int *from)
{
    const int a = e->now.cursor, b = e->now.mark;
    *from = a < b ? a : b;
    return a < b ? b - a : a - b;
}

void editor_set(editor *e, const char *s)
{
    memset(e, 0, sizeof *e);
    put(&e->now, 0, 0, s);
    e->changed = true;
}

void editor_replace(editor *e, const char *s)
{
    keep(e, 0);
    put(&e->now, 0, e->now.n, s);
    e->space = false;
}

void editor_type(editor *e, const char *s)
{
    int from, n = editor_selected(e, &from);
    const bool space = e->space && s[0] && !n && (part(s[0]) || strchr("'\"*=<>!+-/%|#", s[0])) && from && !isspace((unsigned char)e->now.s[from - 1]);
    keep(e, isspace((unsigned char)s[0]) ? ' ' : 'a');
    if (space) {
        put(&e->now, from, from, " ");
        from++;
    } else if (e->space && s[0] && strchr(",);.", s[0]))
        while (from && !n && e->now.s[from - 1] == ' ') {
            put(&e->now, from - 1, from, "");
            from--;
        }
    put(&e->now, from, from + n, s);
    e->space = false;
}

void editor_new_line(editor *e)
{
    char with[82] = "\n";
    int from, n = 0;
    editor_selected(e, &from);
    while (from && e->now.s[from - 1] != '\n') from--;
    while (n < 80 && from + n < e->now.cursor && e->now.s[from + n] == ' ') with[++n] = ' ';
    with[n + 1] = 0;
    editor_type(e, with);
}

void editor_take(editor *e, const char *word, int from)
{
    char with[256];
    const int to = e->now.cursor;
    int quotes = 0;
    const char end = word[0] ? word[strlen(word) - 1] : 0;
    bool space;
    keep(e, 0);
    if (word[0] == ',' || word[0] == ')')
        while (from && e->now.s[from - 1] == ' ') from--;
    space = from && !isspace((unsigned char)e->now.s[from - 1]) && !strchr("(.", e->now.s[from - 1]) && word[0] != ',' && word[0] != ')';
    snprintf(with, sizeof with, "%s%s", space ? " " : "", word);
    put(&e->now, from, to, with);
    for (const char *s = word; *s; s++) quotes += *s == '\'';
    e->space = end != '(' && end != ' ' && end != '.' && quotes % 2 == 0;
    e->taken = true;
}

void editor_back(editor *e, bool word)
{
    int from, n = editor_selected(e, &from);
    writing *w = &e->now;
    if (e->taken) {                                /* a word that was put in whole goes whole */
        editor_undo(e);
        return;
    }
    if (!n && !from) return;
    keep(e, word || n ? 0 : 'b');
    if (!n) {
        const int to = from;
        do from--;
        while (from && inside(w->s[from]));
        if (word) {
            while (from && isspace((unsigned char)w->s[from])) from--;
            if (part(w->s[from]))
                while (from && part(w->s[from - 1])) from--;
        }
        n = to - from;
    }
    put(w, from, from + n, "");
    e->space = false;
}

void editor_delete(editor *e, bool word)
{
    int from, n = editor_selected(e, &from);
    writing *w = &e->now;
    if (!n && from == w->n) return;
    keep(e, word || n ? 0 : 'd');
    if (!n) {
        do n++;
        while (from + n < w->n && inside(w->s[from + n]));
        if (word) {
            while (from + n < w->n && part(w->s[from + n])) n++;
            while (from + n < w->n && isspace((unsigned char)w->s[from + n])) n++;
        }
    }
    put(w, from, from + n, "");
    e->space = false;
}

void editor_go(editor *e, int to, bool select)
{
    writing *w = &e->now;
    to = to < 0 ? 0 : to > w->n ? w->n : to;
    while (to && inside(w->s[to])) to--;
    w->cursor = to;
    if (!select) w->mark = to;
    e->space = e->taken = false;
    e->last = 0;
    e->changed = true;
}

void editor_step(editor *e, int way, bool word, bool select)
{
    const writing *w = &e->now;
    int from, n = editor_selected(e, &from), to = w->cursor;
    if (n && !select) to = way < 0 ? from : from + n;
    else if (way < 0) {
        if (word) {
            while (to && !part(w->s[to - 1])) to--;
            while (to && part(w->s[to - 1])) to--;
        } else if (to)
            do to--;
            while (to && inside(w->s[to]));
    } else if (word) {
        while (to < w->n && !part(w->s[to])) to++;
        while (to < w->n && part(w->s[to])) to++;
    } else if (to < w->n)
        do to++;
        while (to < w->n && inside(w->s[to]));
    editor_go(e, to, select);
}

void editor_undo(editor *e)
{
    writing now = e->now;
    if (!e->step) return;
    if (e->step == e->steps) {
        /* What there is now is where redoing leads to. */
        if (e->steps == STEPS_BACK) {
            memmove(e->past, e->past + 1, (STEPS_BACK - 1) * sizeof *e->past);
            e->steps--;
            e->step--;
        }
        e->past[e->steps] = now;
    }
    e->now = e->past[--e->step];
    e->last = 0;
    e->space = e->taken = false;
    e->changed = true;
}

void editor_redo(editor *e)
{
    if (e->step >= e->steps) return;
    e->now = e->past[++e->step];
    e->last = 0;
    e->space = e->taken = false;
    e->changed = true;
}

void editor_go_back(editor *e, int step)
{
    int left = step - e->step;                     /* The first one back can cost the oldest of them, so what counts is how many there are to go. */
    for (; left < 0; left++) editor_undo(e);
    for (; left > 0; left--) editor_redo(e);
}

void editor_select_all(editor *e)
{
    e->now.mark = 0;
    e->now.cursor = e->now.n;
    e->space = e->taken = false;
    e->last = 0;
}
