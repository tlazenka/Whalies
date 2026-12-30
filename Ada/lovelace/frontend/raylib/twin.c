/*
 * What somebody writes, as it would be written for Postgres, in a window beside it. What is another word there is underlined, and under the
 * statement is why. It stays open until it is closed, and goes along with what is written. Only for a teacher who has indexes: see
 * postgres.h.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "stage.h"
#include "words.h"

#define SIDE 14.0f
#define CODE 16.0f
#define CODE_LINE 24.0f
#define SAID 23.0f
enum { MOST_LINES = 128, WORDS = 600 };

#define NOTHING_YET LOCAL(POSTGRES_NOTHING_YET)

bool has_twin(const play *p) { return p->now.windows && p->a.teacher->indexes; }

/* It is found once for every text. */
static const twin *twin_now(play *p)
{
    const asking_card *c = ada_writing(&p->a);
    const char *text = c ? c->text.now.s : "";
    if (p->twin_of && !strcmp(p->twin_of, text)) return &p->twin;
    free(p->twin_of);
    p->twin_of = copy_of(text);
    twin_of(p->a.db, p->a.teacher->indexes, text, &p->twin);
    return &p->twin;
}

/* All of it, from this place on. Returns how high it is. */
static float lay(const play *p, const twin *t, float x, float y, float width, bool draw)
{
    const dress *d = &p->now;
    const float top = y;
    line lines[MOST_LINES];
    word words[WORDS];
    int n, count, w = 0, o = 0;
    if (!t->sql) {
        type_block(FACE_TEXT, EM, NOTHING_YET, x, y, width, SAID, 0, draw ? d->soft : BLANK);
        return type_block_height(FACE_TEXT, EM, NOTHING_YET, width, SAID, 0);
    }
    n = type_lines(FACE_CODE, CODE, t->sql, width, lines, MOST_LINES);
    n = n < MOST_LINES ? n : MOST_LINES;
    count = words_of(t->sql, words, WORDS);
    count = count < WORDS ? count : WORDS;
    for (int i = 0; draw && i < n; i++) {
        const float base = y + CODE_LINE * (float)i + (CODE_LINE + type_cap(FACE_CODE, CODE)) / 2;
        const int end = lines[i].at + lines[i].n;
        float at_x = x;
        for (int at = lines[i].at; at < end;) {
            int to = end;
            Color ink = d->ink;
            bool other = false;
            while (w < count && words[w].at + words[w].n <= at) w++;
            if (w < count && words[w].at <= at) {
                const word_kind kind = words[w].kind;
                to = words[w].at + words[w].n < to ? words[w].at + words[w].n : to;
                /* `query` is a word of SQLite's, as in EXPLAIN QUERY PLAN, and there it is a name. */
                ink = kind == WORD_KEYWORD && !word_is(t->sql, &words[w], "query") ? d->accent : kind == WORD_TEXT || kind == WORD_NUMBER ? d->second : kind == WORD_REMARK || kind == WORD_OPEN ? d->soft : d->ink;
            } else if (w < count && words[w].at < to) to = words[w].at;
            while (o < t->others && t->other[o].at + t->other[o].n <= at) o++;
            if (o < t->others && t->other[o].at <= at) {
                other = true;
                to = t->other[o].at + t->other[o].n < to ? t->other[o].at + t->other[o].n : to;
            } else if (o < t->others && t->other[o].at < to) to = t->other[o].at;
            if (other) {
                /* from pixel to pixel, or the pieces of one place would lie on each other */
                const float from = roundf(at_x * p->zoom) / p->zoom, wide = roundf((at_x + type_width(FACE_CODE, CODE, t->sql + at, to - at)) * p->zoom) / p->zoom - from;
                box(from, y + CODE_LINE * (float)i + 1, wide, CODE_LINE - 4, Fade(d->accent, 0.13f));
                box(from, y + CODE_LINE * (float)i + CODE_LINE - 4, wide, 1.5f, d->accent);
            }
            at_x = type_draw(FACE_CODE, CODE, t->sql + at, to - at, at_x, base, ink);
            at = to;
        }
    }
    y += CODE_LINE * (float)n + 9;
    if (!t->n && !t->others) {
        const char *const same = LOCAL(POSTGRES_SAME);
        if (draw) type_block(FACE_TEXT, EM, same, x, y, width, SAID, 0, d->soft);
        y += type_block_height(FACE_TEXT, EM, same, width, SAID, 0);
    }
    for (int i = 0; i < t->n; i++) {
        if (draw) type_block(FACE_TEXT, EM, t->says[i], x, y, width, SAID, 0, d->ink);
        y += type_block_height(FACE_TEXT, EM, t->says[i], width, SAID, 0) + 6;
    }
    return y - top;
}

float twin_height(play *p, float width)
{
    if (!p->twinned || !has_twin(p)) return 0;
    return lay(p, twin_now(p), 0, 0, width - window_sides(p) - 16 - SIDE * 2, false) + 20 + window_head(p) + 1.5f;
}

void draw_twin(play *p, Rectangle r)
{
    const twin *t = twin_now(p);
    window w = window_open(p, WINDOW_POSTGRES, r);
    const bool close = window_command(p, &w, THING(ON_BUTTON, 7), LOCAL(COMMAND_CLOSE), NULL), copied = t->sql && window_command(p, &w, THING(ON_BUTTON, 8), LOCAL(COMMAND_COPY), NULL);
    Rectangle in;
    window_title(p, &w, LOCAL(COMMAND_POSTGRES));
    in = window_scroll(p, SCROLL_TWIN, w.in, false);
    clip(in);
    lay(p, t, in.x + SIDE, in.y + 10 - scrolled(p, SCROLL_TWIN, in, r.height > 0 ? twin_height(p, r.width) - window_head(p) - 1.5f : 0, false), in.width - SIDE * 2, true);
    clip_end();
    if (copied) {
        free(p->copied);
        p->copied = copy_of(t->sql);
    }
    if (close) p->twinned = false;
}
