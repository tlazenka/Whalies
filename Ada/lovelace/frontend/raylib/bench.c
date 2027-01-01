/*
 * The Builder on the screen. In the middle is a scene, as it is seen where it belongs, with a frame around the part that
 * is chosen. On its left are the scenes that there are, and under them the checkpoints (timeline.c). On its right is what
 * can be changed about the part. Where the screen is higher than it is wide, the last is under the scene, and what is on
 * the left comes up from the line at the top.
 *
 * What there is to change, and with which control, is not decided here, but in the document 'x-ui'.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ask.h"
#include "raylib.h"
#include "stage.h"

/* ---- what can be chosen on the scene ---- */

static void put_spot(play *p, Rectangle r, const char *kind, const char *key, const char *attribute)
{
    spot *s = &p->spots[p->spot_n < SPOTS ? p->spot_n++ : SPOTS - 1];
    s->r = r;
    snprintf(s->kind, sizeof s->kind, "%s", kind);
    snprintf(s->key, sizeof s->key, "%s", key);
    snprintf(s->attribute, sizeof s->attribute, "%s", attribute);
}

/* What the scene is itself has no name on a spot, and the part has the one of 'x-ui'. */
static bool same_part(const builder *b, const spot *s)
{
    static const char *const own[] = {"", "theme", "thing", "event", "card"};
    const scene *it = &b->scenes[b->scene];
    const char *kind = s->kind[0] ? s->kind : it->kind == SCENE_SCREEN ? it->key : own[it->kind];
    return !strcmp(kind, b->part.kind) && !strcmp(s->key, b->part.key);
}

/* The one with the attribute that is chosen, or else the first of the part; -1 if it isn't to be seen */
static int spot_chosen(const play *p)
{
    const builder *b = &p->a.builder;
    const attribute *t = builder_attribute(b);
    int first = -1;
    for (int i = 0; i < p->spot_n; i++)
        if (same_part(b, &p->spots[i])) {
            if (t && !strcmp(p->spots[i].attribute, t->key)) return i;
            if (first < 0) first = i;
        }
    return first;
}

static void choose_spot(play *p, int i)
{
    ada *a = &p->a;
    const attribute *t = builder_attribute(&a->builder);
    char now[64];
    snprintf(now, sizeof now, "%s", t ? t->key : "");
    /* From one field to the next it stays with what is being changed. */
    ada_choose_part(a, p->spots[i].kind, p->spots[i].key, p->spots[i].attribute[0] ? p->spots[i].attribute : now);
    p->look_at_attribute = true;
}

static void draw_frame(Rectangle r, Color c, Color inside_of, bool handles)
{
    const float x = r.x - 2, y = r.y - 2, w = r.width + 4, h = r.height + 4, size = 5.5f;
    box(x, y, w, 1.5f, c);
    box(x, y + h - 1.5f, w, 1.5f, c);
    box(x, y, 1.5f, h, c);
    box(x + w - 1.5f, y, 1.5f, h, c);
    if (!handles) return;
    for (int row = 0; row < 3; row++)
        for (int i = 0; i < 3; i++) {
            const float at_x = x + (w - 1.5f) * (float)i / 2 + 0.75f, at_y = y + (h - 1.5f) * (float)row / 2 + 0.75f;
            if ((row == 1 && i == 1) || (row == 1 && h < 26) || (i == 1 && w < 40)) continue;
            box(at_x - size / 2, at_y - size / 2, size, size, c);
            box(at_x - size / 2 + 1.25f, at_y - size / 2 + 1.25f, size - 2.5f, size - 2.5f, inside_of);
        }
}

/* A text of this part is written from here on. With the keys all of it is chosen, so that what is typed takes its place. */
static void begin_writing(play *p, bool select)
{
    ada_write(&p->a, select && shows_choice(p));
    keys_come(p);
}

/* ---- the scenes ---- */

static const char *name_in(const char *path) { return strrchr(path, '.') + 1; }

/* Where a field that is on its way would go: before the one that this returns, or with "" to the end. Its like are
 * those of the same list, and what an event carries is one thing among the columns of the log. */
static const char *place_for(const entry *it, float top, float y, const leaf *moved, float *at)
{
    int first = -1, last = -1;
    for (int i = 0; i < it->n; i++)
        if (it->leaves[i].depth) {
            first = first < 0 ? i : first;
            last = i;
        }
    *at = top;
    for (int i = 0; i < it->n; i++) {
        const leaf *l = &it->leaves[i];
        int from = i, to = i;
        if (l->depth != moved->depth) {
            if (moved->depth || i != first) continue;
            to = last;
        }
        if (y < top + LEAF * (float)(from + to + 1) / 2) {
            *at = top + LEAF * (float)from;
            return l->depth && !moved->depth ? "properties" : name_in(l->place.path);
        }
        *at = top + LEAF * (float)(to + 1);
    }
    return "";
}

static float draw_event_scene(play *p, Rectangle r, float y)
{
    ada *a = &p->a;
    const entry *it = &a->builder.sample.list[0];
    const dress *d = &p->now;
    const float head = entry_height(it, r.width), top = y + head + 17;
    const Rectangle above = {r.x, y, r.width, head}, below = {r.x, y + head + 9, r.width, LEAF * (float)it->n + 16};
    const char *before = NULL;
    int moved = -1;
    float line = 0;
    draw_entry(above, it, d, false, false, true);
    put_spot(p, above, "", "", "story");
    card(below, d, true, false);
    for (int side = 0; side < 2; side++) cord(side ? r.x + r.width - card_lace() : r.x + card_lace(), y + head - 8, y + head + 17, d);
    put_spot(p, below, "theme", "", "paper");
    for (int i = 0; i < it->n; i++) {
        const Rectangle row = {r.x + 4, top + LEAF * (float)i, r.width - 8, LEAF};
        if (!strcmp(p->dragged, it->leaves[i].place.path)) moved = i;
        put_spot(p, (Rectangle){row.x + 4, row.y + 2, row.width - 8, row.height - 4}, "field", it->leaves[i].place.path, "");
        if (moved != i) draw_leaf(row, &it->leaves[i], d, false, false);
    }
    if (moved >= 0) {
        const Rectangle row = {r.x + 4, p->y - LEAF / 2, r.width - 8, LEAF};
        before = place_for(it, top, p->y, &it->leaves[moved], &line);
        box(row.x + 3, row.y + 4, row.width, row.height, Fade(BLACK, 0.25f));
        box(row.x, row.y, row.width, row.height, raised(d, 0.45f));
        draw_leaf(row, &it->leaves[moved], d, false, false);
        box(r.x + 10, line - 1.5f, r.width - 20, 3, d->accent);
        if (p->released) {
            p->dragged[0] = 0;
            ada_move_field(a, before[0] ? before : NULL);
            return 0;
        }
    }
    y = below.y + below.height + 12;
    if (a->builder.sample.made_up) {
        y += type_block(FACE_TEXT, 13.5f, LOCAL(BUILDER_EXAMPLE), r.x + 8, y - 4, r.width - 16, 18, 0, d->on_backdrop) + 6;
    }
    return y;
}

/* A table or a chart of Scrubapped, as it stands in the document, and under it the statement that it is from */
static float draw_card_scene(play *p, Rectangle r, float y)
{
    static const char *const attributes[WRAP_PARTS] = {"title", "presentation", "sql"};
    const builder *b = &p->a.builder;
    const dress *d = &p->now;
    const float w = r.width - 36, sql_h = type_block_height(FACE_CODE, 12.5f, b->card.sql ? b->card.sql : "", w, 17, 0);
    const Rectangle in = {r.x + 18, y + 16, w, 0};
    Rectangle parts[WRAP_PARTS], whole = {r.x, y, r.width, 0};
    float high;
    if (!b->card.sql) return y;
    high = draw_wrap(in, &b->card, d, false, NULL);
    whole.height = high + sql_h + 62 + (b->card_shows ? 0 : 40);
    card(whole, d, false, false);
    draw_wrap(in, &b->card, d, true, parts);
    parts[WRAP_SQL] = (Rectangle){in.x, in.y + high + 26, w, sql_h};
    if (!b->card_shows) {
        const char *why = b->card_says[0] ? b->card_says : LOCAL(BUILDER_NO_ROWS);
        type_block(b->card_says[0] ? FACE_CODE : FACE_TEXT, b->card_says[0] ? 12.5f : 14, why, in.x, in.y + high + 14, w, 18, 2, d->ink);
        parts[WRAP_SQL].y += 40;
    }
    type_block(FACE_CODE, 12.5f, b->card.sql, in.x, parts[WRAP_SQL].y, w, 17, 0, d->soft);
    for (int i = 0; i < WRAP_PARTS; i++)
        if (parts[i].height > 4) put_spot(p, (Rectangle){parts[i].x - 5, parts[i].y - 2, parts[i].width + 10, parts[i].height + 4}, "", "", attributes[i]);
    return whole.y + whole.height + 10;
}

static float draw_look_scene(play *p, Rectangle r, float y)
{
    const char *const read = LOCAL(BUILDER_INK), *const accent = LOCAL(BUILDER_ACCENT), *const lines = LOCAL(BUILDER_LINES);
    const ada *a = &p->a;
    const theme *t = look_of(&a->look, a->builder.scenes[a->builder.scene].document);
    const dress *d = &p->now;
    const face f = lettering_of(t);
    const float x = r.x + 28, inner = r.width - 56, em = title_fit(f, 42, t->title, inner), title_h = em < 24 ? type_block_height(f, 24, t->title, inner, 30, 3) : em * 1.25f;
    const float read_h = type_block_height(FACE_TEXT, EM, read, inner, 23, 3), w = type_width(FACE_BOLD, EM, accent, -1) + 36;
    const Rectangle c = {r.x, y, r.width, title_h + read_h + 154};
    float at = y + 26;
    put_spot(p, (Rectangle){r.x, y + c.height + 12, r.width, fmaxf(48, r.height - c.height - 16)}, "", "", "backdrop");
    card(c, d, false, false);
    put_spot(p, c, "", "", "paper");
    if (em < 24) type_block(f, 24, t->title, x, at, inner, 30, 3, d->ink);
    else type_draw(f, em, t->title, -1, x, at + (title_h + type_cap(f, em)) / 2, d->ink);
    put_spot(p, (Rectangle){x - 4, at, inner + 8, title_h}, "", "", "lettering");
    put_spot(p, (Rectangle){x - 4, at, inner + 8, title_h}, "", "", "title");
    at += title_h + 10;
    type_block(FACE_TEXT, EM, read, x, at, inner, 23, 3, d->ink);
    put_spot(p, (Rectangle){x - 4, at - 1, inner + 8, read_h + 2}, "", "", "ink");
    at += read_h + 12;
    type_draw(FACE_TEXT, 14, lines, -1, x, at + 12, d->soft);
    box(x, at + 21, inner, 1, d->faint);
    hole(x + inner * 0.4f, at + 21, 5, d);
    for (int i = 0; i < 4; i++) ring(x + inner - 8 - (float)i * 18, at + 7, 5.5f, d->faint);
    put_spot(p, (Rectangle){x - 4, at - 3, inner + 8, 32}, "", "", "faint");
    at += 42;
    box(x + 1.5f, at + 2, w, 34, Fade(BLACK, 0.22f));
    box(x, at, w, 34, d->accent);
    type_draw(FACE_BOLD, EM, accent, -1, x + 18, at + 17 + type_cap(FACE_BOLD, EM) / 2, on_accent(d));
    put_spot(p, (Rectangle){x, at, w, 34}, "", "", "accent");
    type_draw(FACE_TEXT, 14, LOCAL(BUILDER_PAPER), -1, r.x + r.width - 28 - type_width(FACE_TEXT, 14, LOCAL(BUILDER_PAPER), -1), at + 24, d->soft);
    {
        const char *behind = LOCAL(BUILDER_BACKDROP), *woven = LOCAL(BUILDER_PATTERN);
        const float base = c.y + c.height + 38, pattern_w = type_width(FACE_TEXT, EM, woven, -1);
        type_draw(FACE_TEXT, EM, behind, -1, r.x + 14, base, d->on_backdrop);
        type_draw(FACE_TEXT, EM, woven, -1, r.x + r.width - 14 - pattern_w, base, d->on_backdrop);
        put_spot(p, (Rectangle){r.x + r.width - 22 - pattern_w, base - 20, pattern_w + 16, 30}, "", "", "pattern");
    }
    return c.y + c.height + 62;
}

/* ---- the world of a game ---- */

/* The game draws it before anything of this frame is drawn, and only if it has other sizes than the last time. */
void world_picture(play *p)
{
    ada *a = &p->a;
    const builder *b = &a->builder;
    const scene *it = b->scene >= 0 && b->scene < b->n ? &b->scenes[b->scene] : NULL;
    const char *parameters[1];
    char *sizes;
    if (!p->world.by || a->screen != SCREEN_BUILDER || !it || it->kind != SCENE_WORLD) return;
    if (p->world.sizes && p->world.changes == a->changes && !strcmp(p->world.document, it->document)) return;
    parameters[0] = it->document;
    sizes = ask_text(a->db, "SELECT json_extract(document, '$.\"x-world\"') FROM ui WHERE id = ?1", 1, parameters);
    p->world.changes = a->changes;
    if (sizes && (!p->world.sizes || strcmp(p->world.sizes, sizes) || strcmp(p->world.document, it->document)))
        p->world.n = p->world.by->show(p->world.of, it->document, sizes, p->world.things, WORLD_THINGS, &p->world.picture, &p->world.part);
    snprintf(p->world.document, sizeof p->world.document, "%s", it->document);
    free(p->world.sizes);
    p->world.sizes = sizes;
}

/* On the picture of a game, so it is white, and black around that */
static void draw_met(Rectangle r, bool round, bool strong)
{
    const float wide = strong ? 1.5f : 1, more = wide + 2;
    const Rectangle around = {r.x - 1, r.y - 1, r.width + 2, r.height + 2};
    (round ? hoop : frame)(around, more, strong ? BLACK : Fade(BLACK, 0.45f));
    (round ? hoop : frame)(r, wide, strong ? WHITE : Fade(WHITE, 0.75f));
}

/* The scene as the game draws it, and where each thing is met. Of the one that is chosen it is what its size is about. */
static float draw_world_scene(play *p, Rectangle r, float y)
{
    const builder *b = &p->a.builder;
    const attribute *t = builder_attribute(b);
    const Rectangle part = p->world.part;
    Rectangle to = {r.x, y, r.width, 0};
    float size;
    if (!p->world.picture.id) {
        card((Rectangle){r.x, y, r.width, 60}, &p->now, false, false);
        type_draw(FACE_TEXT, EM, LOCAL(GAME_NOT_HERE), type_fit(FACE_TEXT, EM, LOCAL(GAME_NOT_HERE), -1, r.width - 40), r.x + 20, y + 35, p->now.ink);
        return y + 60;
    }
    /* All of it can be seen at once, as what somebody changes is to be seen meanwhile. */
    size = fminf(r.width / part.width, fmaxf(0.6f, (r.height - 6) / part.height));
    to.width = roundf(part.width * size);
    to.height = roundf(part.height * size);
    to.x += roundf((r.width - to.width) / 2);
    clip(to);
    paint_drawn_part(p->world.picture, part, to);
#define HERE(q) (Rectangle){to.x + ((q).x - part.x) * size, to.y + ((q).y - part.y) * size, (q).width * size, (q).height * size}
    for (int round = 0; round < 2; round++)        /* what is chosen lies on top */
        for (int i = 0; i < p->world.n; i++) {
            const world_thing *it = &p->world.things[i];
            const bool chosen = !strcmp(it->thing, b->part.key);
            int which = 0;
            if (chosen != (round == 1)) continue;
            for (int k = 1; chosen && t && k < it->met_n; k++)
                if (!strcmp(it->met[k].size, t->key)) which = k;
            if (which < it->met_n) draw_met(HERE(it->met[which].at), it->round, chosen);
        }
    clip_end();
    for (int i = 0; i < p->world.n; i++) put_spot(p, HERE(p->world.things[i].seen), "thing", p->world.things[i].thing, p->world.things[i].size);
#undef HERE
    return y + to.height;
}

static float draw_tab(play *p, Rectangle r, float y, const char *title)
{
    const dress *d = &p->now;
    const float w = type_width(FACE_TEXT, EM, title, -1) + 30;
    if (d->windows) {
        const window head = window_open(p, WINDOW_NONE, (Rectangle){r.x, y, r.width, window_head(p) + 6});
        window_title(p, &head, title);
        put_spot(p, (Rectangle){r.x + 6, y + 2, type_width(FACE_LABEL, 12.5f, title, -1) + 30, 20}, "", "", "title");
        return y + window_head(p) + 16;
    }
    box(r.x, y, r.width, 34, mixed(d->backdrop, BLACK, 0.2f));
    box(r.x + 12, y + 5, w, 29, d->paper);
    type_draw(FACE_TEXT, EM, title, -1, r.x + 27, y + 24, d->ink);
    put_spot(p, (Rectangle){r.x + 12, y + 5, w, 28}, "", "", "title");
    return y + 34 + 10;
}

static float draw_explorer_scene(play *p, Rectangle r, float y)
{
    ada *a = &p->a;
    const screen_look *s = &a->look.explorer;
    explorer *e = &a->builder.sample;
    const dress *d = &p->now;
    const int most = s->presentation == AS_PAGES ? 1 : 3;
    char count[60];
    y = draw_tab(p, r, y, s->title);
    snprintf(count, sizeof count, "%lld %s", (long long)e->all, e->all == 1 ? "event" : "events");
    card((Rectangle){r.x, y, r.width, 40}, d, false, false);
    {
        const float x = type_draw(FACE_BOLD, 15, count, -1, r.x + 14, y + 26, d->ink) + 14, room = r.x + r.width - x - 12;
        draw_name(FACE_TEXT, 13.5f, s->help, x, y + 26, room, d->soft, d->soft);
        put_spot(p, (Rectangle){x - 6, y + 6, room + 10, 28}, "", "", "help");
        put_spot(p, (Rectangle){r.x + 8, y + 6, x - r.x - 16, 28}, "", "", "limit");
    }
    y += 50;
    for (int i = 0; i < e->n && i < most; i++) {
        const entry *it = &e->list[i];
        const dress own = dress_beside(d, look_of(&a->look, it->game));
        float h;
        explorer_row(e, a->db, &a->look, i);
        h = entry_height(it, r.width);
        draw_entry((Rectangle){r.x, y, r.width, h}, it, &own, false, i > 0, i + 1 < most && i + 1 < e->n);
        if (i)
            for (int side = 0; side < 2; side++) cord(side ? r.x + r.width - card_lace() : r.x + card_lace(), y - 16, y + 8, d);
        put_spot(p, (Rectangle){r.x, y, r.width, h}, "", "", "presentation");
        put_spot(p, (Rectangle){r.x + 20, y + 4, r.width - 32, h - 30}, "", "", "rowTitle");
        put_spot(p, (Rectangle){r.x + 20, y + h - 25, r.width * 0.45f, 20}, "", "", "rowSubtitle");
        put_spot(p, (Rectangle){r.x + r.width * 0.45f + 30, y + h - 25, r.width * 0.55f - 46, 20}, "", "", "rowCaption");
        y += h + 8;
    }
    if (most == 1 && e->n) {
        char which[40];
        snprintf(which, sizeof which, LOCAL(WHICH_OF), 1LL, (long long)e->n);
        snprintf(count, sizeof count, "\xe2\x86\x90   %s   \xe2\x86\x92", which);
        type_draw(FACE_TEXT, 15, count, -1, r.x + (r.width - type_width(FACE_TEXT, 15, count, -1)) / 2, y + 16, d->on_backdrop);
        y += 30;
    }
    y += 10;
    type_draw(FACE_TEXT, 13.5f, LOCAL(BUILDER_WITHOUT_EVENTS), -1, r.x + 6, y + 10, d->on_backdrop);
    y += 18;
    {
        const float h = type_block_height(FACE_TEXT, EM, s->empty, r.width - 44, 22, 3) + 28;
        card((Rectangle){r.x, y, r.width, h}, d, false, false);
        type_block(FACE_TEXT, EM, s->empty, r.x + 24, y + 14, r.width - 44, 22, 3, d->ink);
        put_spot(p, (Rectangle){r.x, y, r.width, h}, "", "", "empty");
        y += h;
    }
    return y + 12;
}

static float draw_scrubapped_scene(play *p, Rectangle r, float y)
{
    ada *a = &p->a;
    const screen_look *s = &a->look.scrubapped;
    const dress *d = &p->now;
    const float h = type_block_height(FACE_TEXT, EM, s->empty, r.width - 44, 22, 4) + 28;
    y = draw_tab(p, r, y, s->title);
    /* the first two that there are */
    for (int i = 0; i < a->wrapped.n && i < 2; i++) {
        const Rectangle in = {r.x + 18, y + 14, r.width - 36, 0};
        const float high = draw_wrap(in, &a->wrapped.list[i], d, false, NULL);
        card((Rectangle){r.x, y, r.width, high + 32}, d, false, false);
        draw_wrap(in, &a->wrapped.list[i], d, true, NULL);
        y += high + 40;
    }
    y += 10;
    type_draw(FACE_TEXT, 13.5f, LOCAL(BUILDER_WITHOUT_STATISTICS), -1, r.x + 6, y + 10, d->on_backdrop);
    y += 18;
    card((Rectangle){r.x, y, r.width, h}, d, false, false);
    type_block(FACE_TEXT, EM, s->empty, r.x + 24, y + 14, r.width - 44, 22, 4, d->ink);
    put_spot(p, (Rectangle){r.x, y, r.width, h}, "", "", "empty");
    return y + h + 12;
}

static void draw_scene(play *p, Rectangle r)
{
    ada *a = &p->a;
    const builder *b = &a->builder;
    const scene_kind kind = b->scenes[b->scene].kind;
    const Rectangle view = {r.x - 6, r.y - 8, r.width + 12, r.height + 8};
    const float top = r.y - scrolled(p, SCROLL_SCENE, view, p->scene_h, false);
    const int before = b->scene;
    float end = 0;
    int on = -1, chosen;
    p->spot_n = 0;
    clip(view);
    if (kind == SCENE_EVENT) end = draw_event_scene(p, r, top);
    else if (kind == SCENE_CARD) end = draw_card_scene(p, r, top);
    else if (kind == SCENE_LOOK) end = draw_look_scene(p, r, top);
    else if (kind == SCENE_WORLD) end = draw_world_scene(p, r, top);
    else end = !strcmp(b->scenes[b->scene].key, "explorer") ? draw_explorer_scene(p, r, top) : draw_scrubapped_scene(p, r, top);
    if (!end || b->scene != before) {              /* a field has gone to another place, and the next frame has it there */
        clip_end();
        return;
    }
    p->scene_h = end - top + 4;
    chosen = spot_chosen(p);
    if (a->writing && keys_move(p)) p->look_at_part = true;    /* there is less room for it while they come */
    for (int i = 0; i < p->spot_n; i++)
        if (!p->dragged[0] && inside(view, p->mouse_x, p->mouse_y) && hover(p, p->spots[i].r)) on = i;
    if (on >= 0 && on != chosen) draw_frame(p->spots[on].r, Fade(p->now.accent, 0.5f), BLANK, false);
    if (chosen >= 0 && !p->dragged[0]) {
        const bool on_paper = p->spots[chosen].kind[0] || strcmp(p->spots[chosen].attribute, "backdrop");
        /* In the world of a game it is the line around where a thing is met that says so. */
        if (kind != SCENE_WORLD) draw_frame(p->spots[chosen].r, on_paper ? p->now.accent : p->now.on_backdrop, on_paper ? WHITE : p->now.backdrop, p->pane == PANE_SCENE || !shows_choice(p));
        if (p->look_at_part) scroll_to(p, SCROLL_SCENE, p->spots[chosen].r.y - top - 12, p->spots[chosen].r.y + p->spots[chosen].r.height - top + 12, view.height);
    }
    p->look_at_part = false;
    clip_end();
    if (p->under) return;

    if (p->dragged[0] && !p->down) p->dragged[0] = 0;
    if (p->dragged[0]) {
        /* At the edge there may be more of the card beyond. */
        const float edge = 28, above = view.y + edge - p->y, below = p->y - view.y - view.height + edge;
        p->scrolls[SCROLL_SCENE].at += (below > 0 ? below : above > 0 ? -above : 0) * 9 * p->dt;
        return;
    }
    for (int i = 0; i < p->spot_n; i++) {
        const bool again = i == chosen;
        if (!inside(view, p->x, p->y) || !tap(p, THING(ON_PART, i), p->spots[i].r)) continue;
        p->pane = PANE_SCENE;
        /* What is chosen already, and is a text, is written when it is touched again. */
        if (again && builder_attribute(b) && builder_attribute(b)->control == CONTROL_TEXT) begin_writing(p, builder_attribute(b)->format[0] == 0);
        else if (!again) choose_spot(p, i);
        p->look_at_attribute = true;
        return;
    }
    /* A field goes along with the mouse, or with a finger if it is the one that is chosen: otherwise a finger scrolls. */
    if (p->on >> 20 == ON_PART && (p->on & 0xfffff) < (uint32_t)p->spot_n && !a->writing) {
        const int i = (int)(p->on & 0xfffff);
        if (strcmp(p->spots[i].kind, "field")) return;
        if (p->pressed && (i == chosen || !p->finger)) p->pulls_y = SCROLLS;
        if (!p->down || !p->moved || p->pulls_y != SCROLLS) return;
        snprintf(p->dragged, sizeof p->dragged, "%s", p->spots[i].key);
        if (i != chosen) choose_spot(p, i);
        p->pane = PANE_SCENE;
    }
}

/* ---- the outline ---- */

/* The games, and under the one that is open its scenes. That is the game whose scene is on the bench. */
typedef enum { ROW_GAME, ROW_GROUP, ROW_SCENE, ROW_NEW, ROW_BACK } row_kind;
typedef struct { row_kind kind; int scene; const char *name; } row;            /* the scene of a game is its first */
enum { ROWS = 200 };

static bool document_changed(const builder *b, const char *document)
{
    for (int i = 0; i < b->n; i++)
        if (b->scenes[i].changed && !strcmp(b->scenes[i].document, document)) return true;
    return false;
}

static int outline_rows(const play *p, row *rows)
{
    const char *const groups[] = {NULL, NULL, NULL, LOCAL(BUILDER_EVENTS), LOCAL(BUILDER_CHARTS)};
    const builder *b = &p->a.builder;
    const char *open = b->scenes[b->scene].document;
    int n = 0;
    for (int i = 0; i < b->n && n < ROWS - 5; i++) {
        const scene *it = &b->scenes[i], *before = i && !strcmp(it[-1].document, it->document) ? it - 1 : NULL;
        const bool screens = it->kind == SCENE_SCREEN, last = i == b->n - 1 || strcmp(it[1].document, it->document);
        if (!before) rows[n++] = (row){ROW_GAME, i, screens ? LOCAL(BUILDER_ALL_GAMES) : look_of(&p->a.look, it->document)->title};
        if (strcmp(it->document, open)) continue;
        if (groups[it->kind] && (!before || before->kind != it->kind)) rows[n++] = (row){ROW_GROUP, i, groups[it->kind]};
        rows[n++] = (row){ROW_SCENE, i, it->kind == SCENE_LOOK ? LOCAL(BUILDER_LOOK) : it->title};
        if (!last) continue;
        if (!screens) {
            if (it->kind != SCENE_CARD) rows[n++] = (row){ROW_GROUP, i, groups[SCENE_CARD]};
            rows[n++] = (row){ROW_NEW, i, LOCAL(COMMAND_NEW_TABLE)};
        }
        if (document_changed(b, open)) rows[n++] = (row){ROW_BACK, i, LOCAL(COMMAND_RESTORE_ALL)};
    }
    return n;
}

static float row_high(const play *p, const row *rows, int i)
{
    const float each = p->upright ? 32 : 25;
    return rows[i].kind == ROW_GROUP ? 19 : rows[i].kind == ROW_GAME ? each + (i ? 12 : 3) : each;
}

static void draw_row(const play *p, Rectangle r, const row *it, const dress *d, bool lit)
{
    const builder *b = &p->a.builder;
    const scene *s = &b->scenes[it->scene];
    const bool here = it->kind == ROW_SCENE && it->scene == b->scene, game = it->kind == ROW_GAME;
    const bool changed = game ? document_changed(b, s->document) : it->kind == ROW_SCENE && s->changed;
    const face f = !game ? FACE_TEXT : s->kind == SCENE_SCREEN ? FACE_BOLD : lettering_of(look_of(&p->a.look, s->document));
    const float em = it->kind == ROW_GROUP ? 12 : (p->upright ? 16 : 14.5f) + (game ? 0.5f : 0), middle = r.y + r.height / 2;
    float x = r.x + (game || it->kind == ROW_GROUP ? 11 : 17);
    if (d->windows) {
        /* A line of a list, and black if it is the one */
        const Color ink = here ? chosen_ink(d) : it->kind == ROW_GROUP ? d->soft : d->ink;
        const face own = game && s->kind == SCENE_SCREEN ? FACE_LABEL : f;
        if (here) box(r.x, r.y, r.width, r.height, chosen_paper(d));
        else if (lit) box(r.x, r.y, r.width, r.height, mixed(d->paper, d->ink, 0.12f));
        if (game) {
            box(r.x + 6, middle - 3.5f, 7, 7, d->ink);
            x += 8;
        }
        if (changed) disc(r.x + r.width - 11, middle, 3.2f, here ? chosen_ink(d) : d->accent);
        draw_name(own, em, it->name, x, (it->kind == ROW_GROUP ? r.y + 11 : middle) + type_cap(own, em) / 2, r.x + r.width - x - (changed ? 20 : 8), ink, ink);
        return;
    }
    if (game) {
        box(r.x + 1.5f, r.y + 2, r.width, r.height, Fade(BLACK, 0.2f));
        box(r.x, r.y, r.width, r.height, lit ? raised(d, 0.3f) : d->paper);
    } else if (here) box(r.x, r.y, r.width, r.height, mixed(d->paper, d->accent, 0.16f));
    else if (lit) box(r.x, r.y, r.width, r.height, Fade(d->faint, 0.4f));
    if (here && shows_choice(p) && p->pane == PANE_OUTLINE) box(r.x, r.y, 4, r.height, d->accent);
    if (it->kind == ROW_NEW) {
        box(x, middle - 0.75f, 9, 1.5f, d->accent);
        box(x + 3.75f, middle - 4.5f, 1.5f, 9, d->accent);
        x += 15;
    }
    if (changed) disc(r.x + r.width - 11, middle, 3.2f, d->accent);
    draw_name(f, em, it->name, x, (it->kind == ROW_GROUP ? r.y + 11 : middle) + type_cap(f, em) / 2, r.x + r.width - x - (changed ? 20 : 8),
              it->kind == ROW_NEW || it->kind == ROW_BACK ? d->accent : it->kind == ROW_GROUP ? d->soft : d->ink, d->soft);
}

static void draw_outline(play *p, Rectangle r)
{
    ada *a = &p->a;
    const builder *b = &a->builder;
    const Rectangle view = p->now.windows ? r : (Rectangle){r.x - 2, r.y - 2, r.width + 5, r.height + 2};
    row rows[ROWS];
    const int n = outline_rows(p, rows);
    dress d = p->now;
    int chosen = -1;
    float all = 8, y;
    for (int i = 0; i < n; i++) {
        const float h = row_high(p, rows, i);
        if (p->look_at_scene && rows[i].kind == ROW_SCENE && rows[i].scene == b->scene) scroll_to(p, SCROLL_OUTLINE, all - 40, all + h + 30, view.height);
        all += h;
    }
    p->look_at_scene = false;
    y = r.y - scrolled(p, SCROLL_OUTLINE, view, all, false);
    clip(view);
    for (int i = 0; i < n; i++) {
        const row *it = &rows[i];
        const float h = row_high(p, rows, i), gap = it->kind == ROW_GAME && i ? 9 : 0;
        const Rectangle at = {r.x, y + gap, r.width, h - gap};
        const bool lit = it->kind != ROW_GROUP && inside(view, p->mouse_x, p->mouse_y) && hover(p, at);
        if (it->kind == ROW_GAME) {
            float under = 0;
            d = p->now.windows ? dress_beside(&p->now, look_of(&a->look, b->scenes[it->scene].document)) : dress_of(look_of(&a->look, b->scenes[it->scene].document));
            for (int k = i + 1; k < n && rows[k].kind != ROW_GAME; k++) under += row_high(p, rows, k);
            if (under > 0 && !d.windows) {
                box(r.x + 1.5f, y + h + 2, r.width, under + 3, Fade(BLACK, 0.2f));
                box(r.x, y + h, r.width, under + 3, raised(&d, 0.22f));
            }
        }
        if (at.y < view.y + view.height && at.y + at.height > view.y) draw_row(p, at, it, &d, lit);
        if (it->kind != ROW_GROUP && inside(view, p->x, p->y) && tap(p, THING(ON_SCENE, i), at)) chosen = i;
        y += h;
    }
    clip_end();
    if (chosen < 0) return;
    p->pane = PANE_OUTLINE;
    p->outline = p->outline && rows[chosen].kind == ROW_GAME;      /* what is in the game is still to be chosen */
    p->look_at_scene = true;
    scroll_top(p, SCROLL_SCENE);
    scroll_top(p, SCROLL_ATTRIBUTES);
    if (rows[chosen].kind == ROW_NEW) ada_add_card(a, b->scenes[rows[chosen].scene].document);
    else if (rows[chosen].kind == ROW_BACK) {
        if (p->now.windows) ask_first(p, DECIDE_PUT_ALL_BACK);
        else ada_put_all_back(a, b->scenes[rows[chosen].scene].document);
    }
    else ada_show_scene(a, rows[chosen].scene);
}

/* The checkpoints are under the scenes, and get as much as they need of `high`, but not more than two fifths of it. */
static float checkpoints_high(const play *p, float high)
{
    const float head = p->now.windows ? window_head(p) + 3 : 40;
    return ada_has_checkpoints(&p->a) ? roundf(fminf(high * 0.4f, head + timeline_height(p))) : 0;
}

static void draw_checkpoints(play *p, Rectangle r)
{
    if (r.height <= 0) return;
    if (p->now.windows) {
        const window w = window_open(p, WINDOW_CHECKPOINTS, r);
        window_title(p, &w, LOCAL(HELP_CHECKPOINTS_NAME));
        draw_timeline(p, w.in);
        return;
    }
    card(r, &p->now, false, false);
    type_draw(FACE_BOLD, 16, LOCAL(HELP_CHECKPOINTS_NAME), -1, r.x + 14, r.y + 23, p->now.ink);
    draw_timeline(p, (Rectangle){r.x + 5, r.y + 33, r.width - 10, r.height - 38});
}

/* Where there is no room for them beside the scene */
bool draw_outline_sheet(play *p)
{
    const float close_w = button_width(p, LOCAL(COMMAND_CLOSE), NULL), high = checkpoints_high(p, p->h - 62), gap = high > 0 ? 10 : 0;
    row rows[ROWS];
    Rectangle r = {12, 50, p->w - 24, 72}, inner, under, both;
    if (p->a.builder.scene < 0) return false;
    for (int i = outline_rows(p, rows) - 1; i >= 0; i--) r.height += row_high(p, rows, i);
    r.height = fminf(r.height, p->h - 62 - high - gap);
    inner = (Rectangle){r.x + 14, r.y + 52, r.width - 28, r.height - 64};
    under = (Rectangle){r.x, r.y + r.height + gap, r.width, high};
    both = (Rectangle){r.x, r.y, r.width, r.height + gap + high};
    if (tap_beside(p, p->now.windows && !high ? window_where(p, WINDOW_SCENES, r) : both)) return false;
    if (p->now.windows) {
        window w = window_open(p, WINDOW_SCENES, r);
        const bool close = window_command(p, &w, THING(ON_AWAY, 0), LOCAL(COMMAND_CLOSE), NULL);
        window_title(p, &w, LOCAL(HELP_SCENES_NAME));
        draw_outline(p, window_scroll(p, SCROLL_OUTLINE, w.in, false));
        if (p->outline) draw_checkpoints(p, under);
        if (p->pane == PANE_CHECKPOINTS || p->a.checkpoint_says[0]) say_checkpoint(p);
        else say(p, "%s", LOCAL(SAYS_SELECT_WHAT));
        return p->outline && !close;
    }
    box(0, 0, p->w, p->h, Fade(BLACK, 0.5f));
    card(r, &p->now, false, false);
    type_draw(FACE_BOLD, 20, LOCAL(HELP_SCENES_NAME), -1, r.x + 26, r.y + 33, p->now.ink);
    draw_outline(p, inner);
    if (p->outline) draw_checkpoints(p, under);
    if (!p->outline) return false;
    return !button(p, THING(ON_AWAY, 0), (Rectangle){r.x + r.width - close_w - 16, r.y + 11, close_w, 32}, LOCAL(COMMAND_CLOSE), NULL, false);
}

/* ---- what can be changed ---- */

static bool in_view(const play *p, Rectangle view) { return !p->under && inside(view, p->x, p->y) && on_top(p, p->x, p->y); }

/* A hole or the place for one, and what it is, smaller than choice() has it */
static bool pick(play *p, uint32_t thing, float x, float y, const char *label, bool on, Rectangle view, float *width)
{
    const dress *d = &p->now;
    const float w = 19 + type_width(FACE_TEXT, 15, label, -1);
    const Rectangle r = {x - 5, y - 15, w + 10, 30};
    if (on) hole(x + 6, y, 5.5f, d);
    else ring(x + 6, y, 5.5f, hover(p, r) ? d->ink : d->soft);
    type_draw(FACE_TEXT, 15, label, -1, x + 18, y + type_cap(FACE_TEXT, 15) / 2, d->ink);
    *width = w;
    return in_view(p, view) && tap(p, thing, r);
}

static void set(play *p, int which, const char *value)
{
    ada *a = &p->a;
    if (a->builder.attribute != which) ada_choose_attribute(a, which);
    ada_try(a, value);
    ada_keep(a);
    p->pane = PANE_ATTRIBUTES;
}

static tint role_of(const theme *t, const char *key)
{
    return !strcmp(key, "backdrop") ? t->backdrop : !strcmp(key, "paper") ? t->paper : !strcmp(key, "ink") ? t->ink : !strcmp(key, "accent") ? t->accent
           : !strcmp(key, "thread") ? (t->threaded ? t->thread : t->backdrop) : t->faint;
}

static Color colour_of(const char *s)
{
    unsigned rgb = 0;
    if (s && s[0] == '#') sscanf(s + 1, "%6x", &rgb);
    return GetColor(rgb << 8 | 0xff);
}

static void write_colour(char *to, size_t size, Color c) { snprintf(to, size, "#%02X%02X%02X", c.r, c.g, c.b); }

/* How light and how strong it is, by where it is in the field, and which colour, on the strip under it */
static float draw_colour(play *p, Rectangle r, float y, int which, Rectangle view)
{
    ada *a = &p->a;
    const attribute *t = &a->builder.attributes[which];
    const Rectangle field = {r.x, y, r.width, 84}, strip = {r.x, y + 92, r.width, 15};
    const char *now = t->value ? t->value : "#000000";
    char wanted[8];
    if (strcmp(p->hued, now)) {
        const Vector3 hsv = ColorToHSV(colour_of(now));
        if (hsv.y > 0.02f && hsv.z > 0.02f) p->hue = hsv.x;        /* grey has none */
        p->vivid = hsv.y;
        p->bright = hsv.z;
        snprintf(p->hued, sizeof p->hued, "%.7s", now);
    }
    shades(field, WHITE, ColorFromHSV(p->hue, 1, 1), BLACK);
    for (int i = 0; i < 12; i++)
        shades((Rectangle){strip.x + strip.width * (float)i / 12, strip.y, strip.width / 12 + 0.5f, strip.height}, ColorFromHSV((float)i * 30, 1, 1), ColorFromHSV((float)(i + 1) * 30, 1, 1), BLANK);
    if (in_view(p, view) && p->pressed) {
        if (inside(field, p->x, p->y)) take_hold(p, THING(ON_COLOUR, 0));
        if (inside((Rectangle){strip.x, strip.y - 4, strip.width, strip.height + 8}, p->x, p->y)) take_hold(p, THING(ON_COLOUR, 1));
        if (p->on == THING(ON_COLOUR, 0) || p->on == THING(ON_COLOUR, 1)) p->pulls_x = p->pulls_y = SCROLLS;
    }
    if (p->down && (p->on == THING(ON_COLOUR, 0) || p->on == THING(ON_COLOUR, 1))) {
        const float u = fminf(1, fmaxf(0, (p->x - field.x) / field.width)), v = fminf(1, fmaxf(0, (p->y - field.y) / field.height));
        if (p->on == THING(ON_COLOUR, 0)) {
            p->vivid = u;
            p->bright = 1 - v;
        } else p->hue = u * 359.9f;
        write_colour(wanted, sizeof wanted, ColorFromHSV(p->hue, p->vivid, p->bright));
        if (strcmp(wanted, now)) {
            snprintf(p->hued, sizeof p->hued, "%s", wanted);
            ada_try(a, wanted);
        }
    } else if (p->released && (p->on == THING(ON_COLOUR, 0) || p->on == THING(ON_COLOUR, 1))) ada_keep(a);
    {
        const float x = field.x + field.width * p->vivid, at = field.y + field.height * (1 - p->bright), on = strip.x + strip.width * p->hue / 360;
        disc(x, at, 7, BLACK);
        disc(x, at, 6, WHITE);
        disc(x, at, 4.5f, colour_of(p->hued));
        box(on - 3, strip.y - 3, 6, strip.height + 6, BLACK);
        box(on - 2, strip.y - 2, 4, strip.height + 4, WHITE);
    }
    y += 116;
    /* What the other games have there */
    {
        const int n = a->look.n;
        const float each = fminf(24, r.width / (float)(n ? n : 1));
        for (int i = 0; i < n; i++) {
            const tint c = role_of(&a->look.themes[i], t->key);
            const Rectangle at = {r.x + each * (float)i, y, each - 4, 20};
            box(at.x, at.y, at.width, at.height, p->now.soft);
            box(at.x + 1, at.y + 1, at.width - 2, at.height - 2, (Color){c.r, c.g, c.b, 255});
            if (in_view(p, view) && tap(p, THING(ON_COLOUR, 10 + i), at)) {
                write_colour(wanted, sizeof wanted, (Color){c.r, c.g, c.b, 255});
                set(p, which, wanted);
                break;
            }
        }
    }
    return y + 28;
}

static float draw_patterns(play *p, Rectangle r, float y, int which, Rectangle view)
{
    const attribute *t = &p->a.builder.attributes[which];
    const float gap = 6, w = (r.width - gap * 3) / 4, h = 34;
    for (int i = 0; i < t->choices; i++) {
        const Rectangle at = {r.x + (w + gap) * (float)(i % 4), y + (h + 19) * (float)(i / 4), w, h};
        const bool on = i == t->chosen;
        if (on) box(at.x - 2.5f, at.y - 2.5f, w + 5, h + 5, p->now.accent);
        swatch(at, &p->now, (pattern)i);
        type_draw(FACE_TEXT, 12, t->says[i], -1, at.x + (w - type_width(FACE_TEXT, 12, t->says[i], -1)) / 2, at.y + h + 12, on ? p->now.ink : p->now.soft);
        if (in_view(p, view) && tap(p, THING(ON_OPTION, i), (Rectangle){at.x, at.y, w, h + 15})) {
            set(p, which, t->choice[i]);
            break;
        }
    }
    return y + (h + 19) * (float)((t->choices + 3) / 4) + 4;
}

static float draw_letterings(play *p, Rectangle r, float y, int which, Rectangle view)
{
    ada *a = &p->a;
    const attribute *t = &a->builder.attributes[which];
    const theme *own = look_of(&a->look, a->builder.part.document);
    const dress *d = &p->now;
    for (int i = 0; i < t->choices; i++) {
        theme as = *own;
        const Rectangle row = {r.x - 6, y, r.width + 12, 28};
        const float says_w = type_width(FACE_TEXT, 12, t->says[i], -1);
        face f;
        float em;
        as.lettering = (lettering)i;
        f = lettering_of(&as);
        em = title_fit(f, 18, own->title, r.width - says_w - 30);
        if (hover(p, row)) box(row.x, row.y, row.width, row.height, Fade(d->faint, 0.35f));
        if (i == t->chosen) hole(r.x + 6, y + 14, 5, d);
        else ring(r.x + 6, y + 14, 5, d->soft);
        type_draw(f, em, own->title, -1, r.x + 19, y + 14 + type_cap(f, em) / 2, d->ink);
        type_draw(FACE_TEXT, 12, t->says[i], -1, r.x + r.width - says_w, y + 18, d->soft);
        if (in_view(p, view) && tap(p, THING(ON_OPTION, i), row)) {
            set(p, which, t->choice[i]);
            break;
        }
        y += 28;
    }
    return y + 4;
}

/* The controls that there are for a field, each as the field would be with it */
static float draw_controls(play *p, Rectangle r, float y, int which, Rectangle view)
{
    ada *a = &p->a;
    const attribute *t = &a->builder.attributes[which];
    const entry *it = a->builder.sample.n ? &a->builder.sample.list[0] : NULL;
    const dress *d = &p->now;
    const leaf *mine = NULL;
    for (int i = 0; it && i < it->n; i++)
        if (!strcmp(it->leaves[i].place.path, a->builder.part.key)) mine = &it->leaves[i];
    if (!mine) return y;
    for (int i = 0; i < t->choices; i++) {
        const Rectangle row = {r.x - 6, y, r.width + 12, 34};
        const bool on = t->value ? i == t->chosen : !strcmp(control_name(mine->place.control), t->choice[i]);
        leaf as = *mine;
        if (hover(p, row)) box(row.x, row.y, row.width, row.height, Fade(d->faint, 0.35f));
        if (on) hole(r.x + 6, y + 17, 5, d);
        else ring(r.x + 6, y + 17, 5, d->soft);
        for (int k = 0; k < 8; k++)
            if (!strcmp(control_name((control)k), t->choice[i])) as.place.control = (control)k;
        snprintf(as.place.label, sizeof as.place.label, "%s", t->says[i]);
        as.place.marker[0] = 0;
        as.depth = 0;
        if (as.place.control == CONTROL_HIDDEN) type_draw(FACE_TEXT, EM, t->says[i], -1, r.x + 19, y + 17 + type_cap(FACE_TEXT, EM) / 2, d->soft);
        else draw_leaf((Rectangle){r.x + 5, y, r.width + 9, 34}, &as, d, false, false);
        if (in_view(p, view) && tap(p, THING(ON_OPTION, i), row)) {
            set(p, which, t->choice[i]);
            break;
        }
        y += 34;
    }
    return y + 6;
}

static float draw_text_attribute(play *p, Rectangle r, float y, int which, Rectangle view)
{
    ada *a = &p->a;
    builder *b = &a->builder;
    const attribute *t = &b->attributes[which];
    const dress *d = &p->now;
    const bool writes = a->writing && b->attribute == which, sql = !strcmp(t->format, "sql"), beside = !strcmp(t->format, "option");
    const hand h = sql ? (hand){FACE_CODE, 13, 18, 8, true, NULL, NULL} : (hand){FACE_TEXT, 15.5f, 21, 8, false, NULL, NULL};
    const float left = beside ? r.width * 0.42f : 0, w = r.width - left;
    const char *s = writes ? a->field.now.s : t->value ? t->value : "";
    line lines[64];
    int n = type_lines(h.face, h.em, s, w - 16, lines, 64);
    Rectangle field;
    n = n < 1 ? 1 : n > (sql ? 12 : 6) ? (sql ? 12 : 6) : n;
    field = (Rectangle){r.x + left, y, w, h.leading * (float)n + 8};
    box(field.x, field.y, field.width, field.height, raised(d, writes ? 0.6f : 0.35f));
    box(field.x, field.y + field.height - 1, field.width, writes ? 2 : 1, writes ? d->accent : d->faint);
    if (writes) {
        const bool keep = p->under;
        p->under = keep || (!inside(view, p->x, p->y) && !(p->down && p->on == THING(ON_TEXT, 0)));
        draw_writing(p, (Rectangle){field.x, field.y + 4, field.width, field.height - 8}, &a->field, &h);
        p->under = keep;
    } else {
        if (hover(p, field)) box(field.x, field.y, field.width, field.height, Fade(d->faint, 0.25f));
        if (s[0]) type_block(h.face, h.em, s, field.x + 8, field.y + 4, w - 16, h.leading, sql ? 12 : 6, d->ink);
        else type_draw(FACE_TEXT, 15, "none", -1, field.x + 8, field.y + 19, d->soft);
        if (in_view(p, view) && tap(p, THING(ON_ATTRIBUTE, 100 + which), field)) {
            ada_choose_attribute(a, which);
            begin_writing(p, !t->format[0]);
            p->pane = PANE_ATTRIBUTES;
        }
    }
    y += field.height;
    if (writes && b->error[0]) y += 4 + type_block(FACE_CODE, 12.5f, b->error, r.x, y + 4, r.width, 17, 3, d->accent);
    if (writes && p->keys_up < 0.5f && a->next.n) {
        /* If there are keys on the screen, they are above these. */
        const float tab = p->upright ? 0 : type_width(FACE_TEXT, 12, LOCAL(KEY_TAB), -1);
        draw_chips(p, (Rectangle){r.x - 6, y + 2, r.width - tab, 32}, d, false);
        if (tab > 0) type_draw(FACE_TEXT, 12, LOCAL(KEY_TAB), -1, r.x + r.width - tab, y + 22, d->soft);
        y += 34;
    }
    return y + 8;
}

/* The next or the last value, for the keys and the signs beside a number */
static void step_attribute(play *p, int which, int way)
{
    ada *a = &p->a;
    const attribute *t = &a->builder.attributes[which];
    char value[32];
    if (t->control == CONTROL_STEPPER || t->control == CONTROL_SLIDER) {
        const double now = t->value ? atof(t->value) : !strcmp(t->key, "order") ? 100 : 0;
        const double to = fmin(t->most, fmax(t->least, now + t->step * way));
        snprintf(value, sizeof value, "%.10g", to);
        set(p, which, value);
    } else if (!strcmp(t->format, "color")) {
        int at = -1;
        const int n = a->look.n;
        for (int i = 0; i < n; i++) {
            const tint c = role_of(&a->look.themes[i], t->key);
            write_colour(value, sizeof value, (Color){c.r, c.g, c.b, 255});
            if (t->value && !strcmp(value, t->value)) at = i;
        }
        for (int i = 1; i <= n; i++) {
            const tint c = role_of(&a->look.themes[(at + way * i + n * 2) % n], t->key);
            write_colour(value, sizeof value, (Color){c.r, c.g, c.b, 255});
            if (t->value && !strcmp(value, t->value)) continue;
            set(p, which, value);
            break;
        }
    } else if (t->choices) {
        int at = t->chosen;
        if (at < 0) at = way > 0 ? -1 : t->choices;
        set(p, which, t->choice[(at + way + t->choices) % t->choices]);
    }
}

/* The signs beside a number, for the one before it and the next */
enum { LESS, MORE, SIGN_WIDE = 32, SIGN_HIGH = 30 };
static bool sign_of(play *p, int which, int way, float x, float y, Rectangle view)
{
    const dress *d = &p->now;
    const Rectangle at = {x, y, SIGN_WIDE, SIGN_HIGH};
    const uint32_t thing = THING(ON_OPTION, 60 + which * 2 + way);
    box(at.x, at.y, at.width, at.height, held(p, thing) || hover(p, at) ? mixed(d->paper, d->ink, 0.2f) : mixed(d->paper, d->faint, 0.45f));
    box(at.x + 11, at.y + 14.25f, 10, 1.5f, d->ink);
    if (way == MORE) box(at.x + 15.25f, at.y + 10, 1.5f, 10, d->ink);
    if (!in_view(p, view) || !tap(p, thing, at)) return false;
    step_attribute(p, which, way == MORE ? 1 : -1);
    return true;
}

static float draw_steps(play *p, Rectangle r, float y, int which, Rectangle view)
{
    const attribute *t = &p->a.builder.attributes[which];
    const dress *d = &p->now;
    const float right = r.x + r.width, base = y + 15 + type_cap(FACE_BOLD, EM) / 2;
    type_draw(t->value ? FACE_BOLD : FACE_TEXT, EM, t->value ? t->value : "none", -1, r.x, base, t->value ? d->ink : d->soft);
    if (!sign_of(p, which, LESS, right - SIGN_WIDE * 2 - 4, y, view)) sign_of(p, which, MORE, right - SIGN_WIDE, y, view);
    return y + 38;
}

/* A number between two others has a thumb between the signs: every one on its way is tried, and the last one is kept. */
static float draw_slide(play *p, Rectangle r, float y, int which, Rectangle view)
{
    const attribute *t = &p->a.builder.attributes[which];
    const uint32_t thumb = THING(ON_OPTION, 200 + which);
    const double step = t->step > 0 ? t->step : 1, least = t->least, now = fmin(t->most, fmax(least, t->value ? atof(t->value) : 0));
    const float side = SIGN_WIDE + 10;
    const bool keep = p->under, holds = p->on == thumb;
    int to;
    if (sign_of(p, which, LESS, r.x, y, view) || sign_of(p, which, MORE, r.x + r.width - SIGN_WIDE, y, view)) return y + 38;
    p->under = keep || (!in_view(p, view) && !holds);
    to = draw_thumb(p, thumb, (Rectangle){r.x + side, y + 3, r.width - side * 2, STEPS_HIGH}, (int)lround((now - least) / step), (int)lround((t->most - least) / step), false);
    p->under = keep;
    /* What comes of it is done when all of them have been drawn, as they are read anew then. */
    if (to >= 0) snprintf(p->slid, sizeof p->slid, "%.10g", least + step * to);
    if (to >= 0 || (holds && p->released)) p->slider = which + 1;
    return y + 38;
}

static void let_slide(play *p)
{
    ada *a = &p->a;
    if (!p->slider) return;
    if (a->builder.attribute != p->slider - 1) ada_choose_attribute(a, p->slider - 1);
    if (p->slid[0]) ada_try(a, p->slid);
    if (p->released) ada_keep(a);
    p->pane = PANE_ATTRIBUTES;
    p->slider = 0;
    p->slid[0] = 0;
}

static float draw_picks(play *p, Rectangle r, float y, int which, Rectangle view)
{
    const attribute *t = &p->a.builder.attributes[which];
    float x = r.x;
    for (int i = 0; i < t->choices; i++) {
        float w = 19 + type_width(FACE_TEXT, 15, t->says[i], -1);
        if (x > r.x && x + w > r.x + r.width) {
            x = r.x;
            y += 27;
        }
        if (pick(p, THING(ON_OPTION, i), x, y + 13, t->says[i], i == t->chosen, view, &w)) {
            set(p, which, t->choice[i]);
            break;
        }
        x += w + 16;
    }
    return y + 34;
}

static float draw_attribute(play *p, Rectangle r, float y, int which, Rectangle view)
{
    ada *a = &p->a;
    builder *b = &a->builder;
    const attribute *t = &b->attributes[which];
    const dress *d = &p->now;
    const bool here = b->attribute == which, option = !strcmp(t->format, "option"), text = t->control == CONTROL_TEXT;
    const bool drawn = !strcmp(t->format, "pattern") || !strcmp(t->format, "lettering"), colour = !strcmp(t->format, "color"), looks = !strcmp(t->format, "control");
    const bool folds = drawn || colour;            /* only the one that is chosen is open */
    const float row = folds ? 30 : 20;
    const Rectangle head = {r.x - 8, y, r.width + 16, row};
    const char *back = LOCAL(COMMAND_RESTORE);
    float end, right = r.x + r.width, base = y + (folds ? 20 : 15);
    if (here && shows_choice(p) && p->pane == PANE_ATTRIBUTES && !a->writing) box(r.x - 14, y + 1, 3, folds ? row - 2 : option ? 28 : row - 2, d->accent);
    if (option) {
        /* The value itself, and beside it what it is called */
        type_draw(FACE_CODE, 13, t->label, type_fit(FACE_CODE, 13, t->label, -1, r.width * 0.42f - 8), r.x, y + 19, d->soft);
        return draw_text_attribute(p, r, y, which, view) - 3;
    }
    end = type_draw(FACE_TEXT, folds ? EM : 13.5f, t->label, -1, r.x, base, folds ? d->ink : d->soft);
    if (folds && colour) {
        const Color c = colour_of(t->value);
        const char *value = t->value ? t->value : "none";
        const float w = type_width(FACE_CODE, 13, value, -1);
        box(right - 44, y + 5, 44, 20, d->soft);
        box(right - 43, y + 6, 42, 18, c);
        right -= 52;
        /* Where there is no room for it as well, the colour alone says it. */
        if (right - w - 24 > end + (t->changed ? type_width(FACE_TEXT, 13, back, -1) : -16)) type_draw(FACE_CODE, 13, value, -1, right - w, base - 1, d->soft);
    } else if (!strcmp(t->format, "pattern")) {
        swatch((Rectangle){right - 44, y + 5, 44, 20}, d, look_of(&a->look, b->part.document)->pattern);
    } else if (!strcmp(t->format, "lettering") && t->chosen >= 0) {
        type_draw(FACE_TEXT, 14, t->says[t->chosen], -1, right - type_width(FACE_TEXT, 14, t->says[t->chosen], -1), base, d->soft);
    } else if (t->control == CONTROL_SLIDER && t->value) type_draw(FACE_BOLD, EM, t->value, -1, end + 10, base, d->ink);
    if (folds && in_view(p, view) && tap(p, THING(ON_ATTRIBUTE, which), head)) {
        ada_choose_attribute(a, which);
        p->pane = PANE_ATTRIBUTES;
        p->look_at_attribute = true;
    }
    if (t->changed && b->part.shipped[0]) {
        const float w = type_width(FACE_TEXT, 13, back, -1), x = folds ? end + 12 : right - w;
        const Rectangle at = {x - 6, y, w + 12, row};
        type_draw(FACE_TEXT, 13, back, -1, x, base, hover(p, at) ? d->ink : d->accent);
        if (in_view(p, view) && tap(p, THING(ON_ATTRIBUTE, 200 + which), at)) {
            char key[64];
            snprintf(key, sizeof key, "%s", t->key);
            ada_put_back(a, key);
            return y + row;
        }
    }
    y += row;
    if (text) y = draw_text_attribute(p, r, y, which, view);
    else if (looks) y = draw_controls(p, r, y + 1, which, view);
    else if (t->control == CONTROL_STEPPER) y = draw_steps(p, r, y, which, view);
    else if (t->control == CONTROL_SLIDER) y = draw_slide(p, r, y, which, view);
    else if (!folds) y = draw_picks(p, r, y, which, view);
    else if (here && a->writing) y = draw_text_attribute(p, r, y, which, view);
    else if (here && colour) y = draw_colour(p, r, y + 2, which, view);
    else if (here && !strcmp(t->format, "pattern")) y = draw_patterns(p, r, y + 4, which, view);
    else if (here) y = draw_letterings(p, r, y, which, view);
    if (here && t->help[0] && b->count > which) y += type_block(FACE_TEXT, 13, t->help, r.x, y - 4, r.width, 17, 4, d->soft) + 6;
    return y;
}

/* What the part is, in a line under its name */
static void what_it_is(const builder *b, char *s, size_t size)
{
    const scene *it = &b->scenes[b->scene];
    const char *const types[][2] = {{"integer", LOCAL(BUILDER_NUMBER)}, {"number", LOCAL(BUILDER_NUMBER)}, {"string", LOCAL(BUILDER_TEXT)}, {"boolean", LOCAL(BUILDER_YES_OR_NO)}};
    if (!strcmp(b->part.kind, "field")) {
        const char *type = LOCAL(BUILDER_FIELD);
        for (int i = 0; i < 4; i++)
            if (!strcmp(b->part.type, types[i][0])) type = types[i][1];
        if (!strcmp(b->part.document, "event")) snprintf(s, size, LOCAL(BUILDER_IN_ALL_GAMES), type);
        else snprintf(s, size, LOCAL(BUILDER_IN_THE_EVENT), type, it->title);
    } else if (!strcmp(b->part.kind, "event")) snprintf(s, size, "%s", LOCAL(BUILDER_IS_EVENT));
    else if (!strcmp(b->part.kind, "card")) snprintf(s, size, "%s", LOCAL(BUILDER_IS_CHART));
    else if (!strcmp(b->part.kind, "theme")) snprintf(s, size, "%s", LOCAL(BUILDER_IS_LOOK));
    else if (!strcmp(b->part.kind, "thing")) snprintf(s, size, "%s", LOCAL(BUILDER_IS_THING));
    else snprintf(s, size, "%s", LOCAL(BUILDER_IS_SCREEN));
}

static void draw_attributes(play *p, Rectangle r)
{
    ada *a = &p->a;
    builder *b = &a->builder;
    const dress *d = &p->now;
    const float h = fminf(r.height, p->attributes_h + 8 + (d->windows ? window_head(p) : 0));
    const Rectangle c = {r.x, r.y, r.width, h};
    Rectangle view = {r.x, r.y + 4, r.width, h - 8}, inner = {r.x + 20, r.y, r.width - 40, h};
    const uint32_t changes = a->changes;
    const int scene_before = b->scene;
    char about[200];
    float top, y;
    if (d->windows) {
        const window w = window_open(p, WINDOW_PROPERTIES, c);
        window_title(p, &w, LOCAL(WINDOW_PROPERTIES_NAME));
        view = window_scroll(p, SCROLL_ATTRIBUTES, w.in, false);
        inner = (Rectangle){view.x + 14, view.y, view.width - 26, view.height};
    } else card(c, d, false, false);
    top = view.y - scrolled(p, SCROLL_ATTRIBUTES, view, p->attributes_h, false);
    clip(view);
    y = top + 10;
    {
        const bool changed = builder_changed(b), is_card = !strcmp(b->part.kind, "card");
        const char *label = is_card ? LOCAL(COMMAND_REMOVE) : LOCAL(COMMAND_RESTORE);
        const float w = changed || is_card ? type_width(FACE_TEXT, 14, label, -1) : 0;
        draw_name(FACE_BOLD, 20, b->part.name, inner.x, y + 16, inner.width - (w > 0 ? w + 14 : 0), d->ink, d->soft);
        if (w > 0) {
            const Rectangle at = {inner.x + inner.width - w - 6, y - 4, w + 12, 28};
            type_draw(FACE_TEXT, 14, label, -1, at.x + 6, y + 15, hover(p, at) ? d->ink : d->accent);
            if (in_view(p, view) && tap(p, THING(ON_BUTTON, 40), at)) {
                if (d->windows) ask_first(p, is_card ? DECIDE_REMOVE : DECIDE_PUT_BACK);
                else if (is_card) ada_drop_card(a);
                else ada_put_back(a, NULL);
            }
        }
        y += 24;
        what_it_is(b, about, sizeof about);
        y += type_block(FACE_TEXT, 13.5f, about, inner.x, y, inner.width, 18, 2, d->soft) + 10;
    }
    for (int i = 0; i < b->count && a->changes == changes && b->scene == scene_before; i++) {
        const float from = y;
        const bool look = p->look_at_attribute && i == b->attribute;
        if (!strcmp(b->attributes[i].format, "option") && (!i || strcmp(b->attributes[i - 1].format, "option"))) {
            type_draw(FACE_TEXT, 13.5f, LOCAL(BUILDER_LABELS), -1, inner.x, y + 11, d->soft);
            y += 18;
        }
        y = draw_attribute(p, inner, y, i, view);
        if (look) {
            scroll_to(p, SCROLL_ATTRIBUTES, i ? from - top - 14 : 0, y - top + 10, r.height - 8);
            p->look_at_attribute = false;
        }
        y += 4;
    }
    if (a->changes == changes && b->json) {
        y += 6;
        type_draw(FACE_TEXT, 13.5f, LOCAL(BUILDER_IN_THE_DOCUMENT), -1, inner.x, y + 11, d->soft);
        y += 18;
        y += type_block(FACE_CODE, 12.5f, b->json, inner.x, y, inner.width, 16.5f, 0, d->soft) + 10;
    }
    clip_end();
    if (a->changes == changes) p->attributes_h = y - top + 8;
    let_slide(p);
}

/* On a desk a scene is in a window, and in there it looks as its game does. What a screen of all games looks like is the desk's. */
static void draw_scene_window(play *p, Rectangle r)
{
    ada *a = &p->a;
    const scene *it = &a->builder.scenes[a->builder.scene];
    const theme *t = look_of(&a->look, it->document);
    window w = window_open(p, WINDOW_SCENE, r);
    const dress page = p->now;
    const bool screens = it->kind == SCENE_SCREEN;
    window_close(p, &w);
    window_title(p, &w, it->kind == SCENE_LOOK ? t->title : it->title);
    if (!screens) {
        p->now = dress_of(t);
        type_of_desk(p);
        clip(w.in);
        swatch(w.in, &p->now, t->pattern);
        clip_end();
    }
    clip(w.in);
    draw_scene(p, (Rectangle){w.in.x + 12, w.in.y + 12, w.in.width - 24, w.in.height - 14});
    clip_end();
    p->now = page;
    type_of_desk(p);
}

/* ---- the line under it: what has been done, as SQL, and the way back ---- */

#define BACK_WIDE 250.0f

static float foot_height(const play *p) { return p->upright ? 66 : 46; }

/* Undo and Redo are for the text that is being written, and otherwise for what has been changed. */
static void draw_way_back(play *p, Rectangle r)
{
    ada *a = &p->a;
    const builder *b = &a->builder;
    const int to = a->writing ? draw_steps_back(p, 2, r, a->field.step, a->field.steps) : draw_steps_back(p, 1, r, b->done, b->known);
    if (to < 0) return;
    if (a->writing) {
        editor_go_back(&a->field, to);
        ada_edited(a);
    } else ada_go_back(a, to);
    p->heard_key = true;
}

static void draw_foot(play *p, Rectangle r)
{
    const char *const help = LOCAL(BUILDER_FOOT);
    ada *a = &p->a;
    const builder *b = &a->builder;
    const dress *d = &p->now;
    const bool said = b->error[0] && !a->writing;
    const char *says;
    const float line = p->upright ? r.height - STEPS_HIGH - 2 : r.height;
    float right = r.x + r.width - 8, w;
    card(r, d, false, false);
    if (p->upright) {
        box(r.x, r.y + line, r.width, 1, line_on(d));
        draw_way_back(p, (Rectangle){r.x + 2, r.y + line + 1, r.width - 4, STEPS_HIGH - 1});
    } else {
        right -= BACK_WIDE;
        draw_way_back(p, (Rectangle){right, r.y + (r.height - STEPS_HIGH) / 2, BACK_WIDE, STEPS_HIGH});
        right -= 8;
    }
    if (b->sql) {
        w = button_width(p, LOCAL(COMMAND_SQL), "S");
        right -= w;
        if (button(p, THING(ON_BUTTON, 41), (Rectangle){right, r.y + (line - 30) / 2, w, 30}, LOCAL(COMMAND_SQL), "S", true)) {
            ada_take_sql(a);
            return;
        }
        right -= 8;
    }
    says = said ? b->error : b->tried ? b->tried : b->sql ? b->sql : help;
    {
        const face f = says == help ? FACE_TEXT : FACE_CODE;
        const float em = says == help ? 13.5f : 12.5f, room = right - r.x - 22, high = type_block_height(f, em, says, room, 17, 2);
        type_block(f, em, says, r.x + 16, r.y + (line - high) / 2, room, 17, 2, said ? d->accent : says == b->sql ? d->ink : d->soft);
    }
}

/* ---- all of it ---- */

static void draw_head(play *p, Rectangle r)
{
    ada *a = &p->a;
    const builder *b = &a->builder;
    const scene *it = &b->scenes[b->scene];
    const dress *d = &p->now;
    const bool screens = it->kind == SCENE_SCREEN;
    const theme *t = look_of(&a->look, it->document);
    const char *game = screens ? LOCAL(BUILDER_ALL_GAMES) : t->title, *name = it->kind == SCENE_LOOK ? LOCAL(BUILDER_LOOK) : it->title;
    const face f = screens ? FACE_BOLD : lettering_of(t);
    const Rectangle middle = {r.x + 40, r.y, r.width - 80, r.height};
    const float em = title_fit(f, 14, game, middle.width - 10), size = title_fit(FACE_TEXT, 16, name, middle.width - 26);
    card(r, d, false, false);
    if (shows_choice(p) && p->pane == PANE_OUTLINE) box(r.x, r.y, 4, r.height, d->accent);
    type_draw(f, em, game, -1, middle.x + (middle.width - type_width(f, em, game, -1)) / 2, r.y + 17, d->accent);
    {
        const float w = type_width(FACE_TEXT, size, name, -1), x = middle.x + (middle.width - w - 16) / 2;
        type_draw(FACE_TEXT, size, name, -1, x, r.y + 36, d->ink);
        for (int i = 0; i < 5; i++) box(x + w + 7 + (float)i, r.y + 29 + (float)i, 10 - (float)i * 2, 1.2f, d->soft);
    }
    if (tap(p, THING(ON_BUTTON, 44), middle)) {
        p->outline = p->look_at_scene = true;
        p->keys_open = false;
    }
    for (int way = -1; way <= 1; way += 2) {
        const Rectangle at = {way < 0 ? r.x : r.x + r.width - 40, r.y, 40, r.height};
        const char *arrow = way < 0 ? "\xe2\x86\x90" : "\xe2\x86\x92";
        type_draw(FACE_TEXT, 20, arrow, -1, at.x + 20 - type_width(FACE_TEXT, 20, arrow, -1) / 2, r.y + r.height / 2 + 7, held(p, THING(ON_BUTTON, 45 + way)) ? d->accent : d->ink);
        if (tap(p, THING(ON_BUTTON, 46 + way), at)) {
            ada_show_scene(a, (b->scene + way + b->n) % b->n);
            scroll_top(p, SCROLL_SCENE);
            scroll_top(p, SCROLL_ATTRIBUTES);
        }
    }
}

/* A tap somewhere else is what "Done" is. If the text can't be kept, that is said first, and then it is let go. */
static void leave_text(play *p)
{
    if (!p->a.writing || p->under || !p->released || p->moved || p->on == THING(ON_TEXT, 0) || p->on >> 20 == ON_CHIP || p->y > p->keys_top) return;
    if (written(p, !p->a.builder.error[0])) return;
    p->on = 0;
}

/* The line at the top */
static void say_what_to_do(play *p)
{
    const ada *a = &p->a;
    const bool field = !strcmp(a->builder.part.kind, "field");
    if (a->writing) say(p, "%s", LOCAL(SAYS_ENTER_KEEPS));
    else if (p->pane == PANE_CHECKPOINTS || a->checkpoint_says[0]) say_checkpoint(p);
    else if (p->by == BY_KEYS && field && p->pane == PANE_SCENE) say(p, "%s", LOCAL(SAYS_KEYS_IN_A_SCENE));
    else if (p->by == BY_KEYS) say(p, "%s", LOCAL(SAYS_KEYS_IN_THE_BUILDER));
    else if (field) say(p, "%s", LOCAL(SAYS_DRAG_THE_FIELD));
    else say(p, "%s", LOCAL(SAYS_SELECT_A_PART));
}

void draw_builder(play *p, Rectangle r)
{
    ada *a = &p->a;
    const builder *b = &a->builder;
    const bool keys = p->keys_up > 0.5f;
    leave_text(p);
    say_what_to_do(p);
    if (b->scene < 0 || !b->n) {
        card((Rectangle){r.x, r.y, r.width, 60}, &p->now, false, false);
        type_draw(FACE_TEXT, EM, LOCAL(BUILDER_NO_DOCUMENTS), -1, r.x + 26, r.y + 35, p->now.ink);
        return;
    }
    if (!p->upright) {
        const float gap = 14, foot = keys ? 0 : foot_height(p), side_w = roundf(fminf(320, r.width * 0.345f));
        const float least = p->now.windows && ada_has_checkpoints(a) ? fminf(window_least(p, LOCAL(HELP_CHECKPOINTS_NAME)), r.width * 0.27f) : 0;
        const float outline_w = roundf(fmaxf(least, fminf(190, r.width * 0.21f)));
        const Rectangle room = {r.x, r.y, r.width, r.height - (keys ? 2 : foot + 10)};
        const float scene_w = room.width - outline_w - side_w - gap * 2, wide = fminf(scene_w, 470);
        const float high = checkpoints_high(p, room.height), scenes_h = room.height - (high > 0 ? high + gap : 0);
        const Rectangle under = {r.x, room.y + scenes_h + gap, outline_w, high};
        if (scenes_h != p->scenes_h) p->look_at_scene = true;      /* There is less room for them, or more. */
        p->scenes_h = scenes_h;
        if (p->now.windows) {
            const window w = window_open(p, WINDOW_SCENES, (Rectangle){r.x, room.y, outline_w, scenes_h});
            window_title(p, &w, LOCAL(HELP_SCENES_NAME));
            draw_outline(p, window_scroll(p, SCROLL_OUTLINE, w.in, false));
            if (a->screen != SCREEN_BUILDER) return;
            draw_checkpoints(p, under);
            draw_scene_window(p, (Rectangle){r.x + outline_w + gap, room.y, scene_w, room.height});
        } else {
            draw_outline(p, (Rectangle){r.x, room.y, outline_w, scenes_h});
            if (a->screen != SCREEN_BUILDER) return;
            draw_checkpoints(p, under);
            draw_scene(p, (Rectangle){r.x + outline_w + gap + (scene_w - wide) / 2, room.y, wide, room.height});
        }
        draw_attributes(p, (Rectangle){r.x + r.width - side_w, room.y, side_w, room.height});
        window_end(p);
        if (foot > 0) draw_foot(p, (Rectangle){r.x, r.y + r.height - foot, r.width, foot});
    } else {
        const float head = keys ? 0 : 46, foot = keys ? 0 : foot_height(p), room = r.height - (keys ? 8 : head + foot + 30), scene_h = roundf(room * (keys ? 0.36f : 0.47f));
        if (!keys) draw_head(p, (Rectangle){r.x, r.y, r.width, head});
        if (p->now.windows) draw_scene_window(p, (Rectangle){r.x, r.y + (keys ? 0 : head + 12), r.width, scene_h});
        else draw_scene(p, (Rectangle){r.x, r.y + (keys ? 0 : head + 12), r.width, scene_h});
        draw_attributes(p, (Rectangle){r.x, r.y + (keys ? 8 : head + 21) + scene_h, r.width, room - scene_h});
        window_end(p);
        if (!keys) draw_foot(p, (Rectangle){r.x, r.y + r.height - foot, r.width, foot});
    }
}

/* ---- the keys ---- */

/* The next part that can be chosen, by where it is: what is behind everything comes last. */
static void step_part(play *p, int way)
{
    int order[SPOTS], n = 0, at = -1;
    const int chosen = spot_chosen(p);
    for (int round = 0; round < 2; round++)
        for (int i = 0; i < p->spot_n; i++) {
            const bool behind = !strcmp(p->spots[i].attribute, "paper") || !strcmp(p->spots[i].attribute, "backdrop") || !strcmp(p->spots[i].attribute, "presentation");
            bool twice = false;
            if (behind != (round == 1)) continue;
            for (int k = 0; k < n; k++) twice = twice || (!strcmp(p->spots[order[k]].key, p->spots[i].key) && !strcmp(p->spots[order[k]].attribute, p->spots[i].attribute));
            if (twice) continue;
            if (i == chosen) at = n;
            order[n++] = i;
        }
    if (!n) return;
    at = at < 0 ? (way > 0 ? 0 : n - 1) : (at + way + n) % n;
    choose_spot(p, order[at]);
    p->look_at_part = true;
}

/* A field one place up or down, among its like */
static void move_part(play *p, int way)
{
    ada *a = &p->a;
    const entry *it = a->builder.sample.n ? &a->builder.sample.list[0] : NULL;
    const char *names[LEAVES + 1], *mine;
    int n = 0, at = -1;
    if (strcmp(a->builder.part.kind, "field") || !it) return;
    mine = name_in(a->builder.part.key);
    for (int i = 0; i < it->n; i++) {
        const bool carried = strncmp(a->builder.part.key, "$.properties.", 13) == 0;
        const char *name = name_in(it->leaves[i].place.path);
        if ((it->leaves[i].depth != 0) != carried) {
            if (carried || (n && !strcmp(names[n - 1], "properties"))) continue;
            name = "properties";
        }
        if (!strcmp(name, mine)) at = n;
        names[n++] = name;
    }
    if (at < 0 || at + way < 0 || at + way >= n) return;
    ada_move_field(a, way < 0 ? names[at - 1] : at + 2 < n ? names[at + 2] : NULL);
    p->look_at_part = true;
}

static void write_it(play *p)
{
    const attribute *t = builder_attribute(&p->a.builder);
    if (!t) return;
    begin_writing(p, !t->format[0] || !strcmp(t->format, "color") || !strcmp(t->format, "option"));
    p->look_at_attribute = true;
}

bool written(play *p, bool keep)
{
    p->look_at_attribute = true;
    return ada_written(&p->a, keep);
}

void bench_opens(play *p)
{
    p->pane = PANE_SCENE;
    p->checkpoint = 0;
    p->outline = false;
    p->dragged[0] = 0;
    p->look_at_scene = p->look_at_part = p->look_at_attribute = true;
}

void bench_keys(play *p)
{
    ada *a = &p->a;
    builder *b = &a->builder;
    const input *in = p->in;
    if (b->scene < 0) return;
    for (int i = 0; i < in->pressed; i++) {
        const bool save = in->control && in->keys[i] == KEY_S && ada_has_checkpoints(a), timeline = in->control && in->keys[i] == KEY_T && ada_has_timeline(a);
        if (!save && !timeline) continue;
        if (!a->writing || written(p, true)) save ? timeline_save(p) : ada_open_timeline(a);
        return;
    }
    if (a->writing) {
        editor *e = &a->field;
        bool touched = false;
        for (int i = 0; i < in->pressed && a->writing; i++) {
            const int k = in->keys[i];
            const bool enter = k == KEY_ENTER || k == KEY_KP_ENTER;
            if (enter && in->shift && !strcmp(builder_attribute(b)->format, "sql")) editor_type(e, "\n");
            else if (enter) {
                written(p, true);
                continue;
            } else if (k == KEY_TAB && a->next.n) ada_take(a, 0);
            else if (k == KEY_TAB) {
                /* To the next text, as in any form */
                if (written(p, true) && b->attribute + 1 < b->count) {
                    ada_choose_attribute(a, b->attribute + 1);
                    if (builder_attribute(b)->control == CONTROL_TEXT) write_it(p);
                }
                continue;
            } else if (k == KEY_UP || k == KEY_DOWN) line_step(p, e, k == KEY_UP ? -1 : 1);
            else editing_key(p, e, k);
            touched = true;
        }
        if (a->writing && typed(p, e)) touched = true;
        if (touched && a->writing) ada_edited(a);
        return;
    }
    for (int i = 0; i < in->pressed; i++) {
        const int k = in->keys[i], way = k == KEY_LEFT || k == KEY_UP ? -1 : 1;
        const bool across = k == KEY_LEFT || k == KEY_RIGHT, along = k == KEY_UP || k == KEY_DOWN, enter = k == KEY_ENTER || k == KEY_KP_ENTER;
        if (in->control && (k == KEY_Z || k == KEY_Y)) {
            const int to = b->done + (k == KEY_Y || in->shift ? 1 : -1);
            if (to >= 0 && to <= b->known) ada_go_back(a, to);
            return;
        }
        if (k == KEY_S && !in->control) {
            ada_take_sql(a);
            return;
        }
        if (k == KEY_TAB) {
            static const pane after[] = {PANE_ATTRIBUTES, PANE_OUTLINE, PANE_CHECKPOINTS, PANE_SCENE}, before[] = {PANE_CHECKPOINTS, PANE_SCENE, PANE_ATTRIBUTES, PANE_OUTLINE};
            const pane *const next = in->shift ? before : after;
            a->checkpoint_says[0] = 0;
            p->pane = next[p->pane];
            if (p->pane == PANE_CHECKPOINTS && !ada_has_checkpoints(a)) p->pane = next[p->pane];
            if (p->upright) p->outline = p->pane == PANE_CHECKPOINTS;           /* That is only on the sheet there. */
            if (p->pane == PANE_ATTRIBUTES) p->look_at_attribute = true;
            continue;
        }
        if (p->pane == PANE_CHECKPOINTS) {
            if (across) p->pane = PANE_SCENE;
            else timeline_key(p, k);
        } else if (p->pane == PANE_OUTLINE) {
            if (along && b->scene + way >= 0 && b->scene + way < b->n) {
                ada_show_scene(a, b->scene + way);
                scroll_top(p, SCROLL_SCENE);
                scroll_top(p, SCROLL_ATTRIBUTES);
                p->look_at_scene = true;
            } else if (k == KEY_RIGHT || enter) p->pane = PANE_SCENE;
            else if ((k == KEY_DELETE || k == KEY_BACKSPACE) && !strcmp(b->part.kind, "card")) {
                if (p->now.windows) ask_first(p, DECIDE_REMOVE);
                else ada_drop_card(a);
                return;
            }
        } else if (p->pane == PANE_SCENE) {
            if (along && (in->alt || in->control || in->shift)) move_part(p, way);
            else if (along) step_part(p, way);
            else if (k == KEY_LEFT) p->pane = PANE_OUTLINE;
            else if (k == KEY_RIGHT || enter) {
                p->pane = PANE_ATTRIBUTES;
                p->look_at_attribute = true;
                if (enter && builder_attribute(b) && builder_attribute(b)->control == CONTROL_TEXT) write_it(p);
            }
        } else if (along) {
            if (b->attribute + way >= 0 && b->attribute + way < b->count) ada_choose_attribute(a, b->attribute + way);
            p->look_at_attribute = true;
        } else if (across && b->attribute < b->count) step_attribute(p, b->attribute, way);
        else if (enter && builder_attribute(b) && (builder_attribute(b)->control == CONTROL_TEXT || !strcmp(builder_attribute(b)->format, "color"))) write_it(p);
        else if ((k == KEY_BACKSPACE || k == KEY_DELETE) && builder_attribute(b)) ada_put_back(a, builder_attribute(b)->key);
    }
}
