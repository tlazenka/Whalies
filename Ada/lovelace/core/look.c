/*
 * What the interface looks like (see look.h).
 */
#include "look.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ask.h"

static const theme plain = {"adalove", "Ada Lovelace teaches SQL",
                            {0x33, 0x26, 0x5c}, {0xd2, 0xe5, 0xd8}, {0x18, 0x21, 0x1d}, {0x8d, 0xb0, 0x9c}, {0xb0, 0x18, 0x3e},
                            {0, 0, 0}, false, PATTERN_WEAVE, LETTERS_ROMAN, SURFACE_CARDS, {0xff, 0xcb, 0x00}};

/* ---- colours ---- */

static double light(tint t)
{
    const double part[3] = {t.r / 255.0, t.g / 255.0, t.b / 255.0}, weight[3] = {0.2126, 0.7152, 0.0722};
    double sum = 0;
    for (int i = 0; i < 3; i++) sum += weight[i] * (part[i] <= 0.04045 ? part[i] / 12.92 : pow((part[i] + 0.055) / 1.055, 2.4));
    return sum;
}

double contrast(tint a, tint b)
{
    const double x = light(a), y = light(b);
    return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05);
}

tint blend(tint a, tint b, double much_of_b)
{
    const double m = much_of_b < 0 ? 0 : much_of_b > 1 ? 1 : much_of_b;
    return (tint){(uint8_t)lround(a.r + (b.r - a.r) * m), (uint8_t)lround(a.g + (b.g - a.g) * m), (uint8_t)lround(a.b + (b.b - a.b) * m)};
}

static bool read_tint(const char *s, tint *t)
{
    unsigned r, g, b;
    char end;
    if (!s || strlen(s) != 7 || sscanf(s, "#%2x%2x%2x%c", &r, &g, &b, &end) != 3) return false;
    *t = (tint){(uint8_t)r, (uint8_t)g, (uint8_t)b};
    return true;
}

/* Colours that somebody has just made up have to be readable all the same. */
static tint readable(tint t, tint on, double least)
{
    const tint black = {0, 0, 0}, white = {255, 255, 255}, end = contrast(black, on) > contrast(white, on) ? black : white;
    const tint first = t;
    for (int i = 1; i <= 20 && contrast(t, on) < least; i++) t = blend(first, end, i / 20.0);
    return t;
}

theme look_between(const theme *a, const theme *b, double much_of_b)
{
    theme t = much_of_b < 0.5 ? *a : *b;           /* a pattern and letters can't be half of each */
    t.backdrop = blend(a->backdrop, b->backdrop, much_of_b);
    t.paper = blend(a->paper, b->paper, much_of_b);
    t.faint = blend(a->faint, b->faint, much_of_b);
    t.tab = blend(a->tab, b->tab, much_of_b);
    if (a->threaded && b->threaded) t.thread = blend(a->thread, b->thread, much_of_b);
    t.ink = readable(blend(a->ink, b->ink, much_of_b), t.paper, 7);
    t.accent = readable(blend(a->accent, b->accent, much_of_b), t.paper, 3);
    return t;
}

static int one_of(const char *s, const char *const *list, int n)
{
    for (int i = 0; s && i < n; i++)
        if (!strcmp(s, list[i])) return i;
    return -1;
}

/* ---- documents ---- */

char *json_text(sqlite3 *db, const char *json, const char *path)
{
    const char *const parameters[] = {json, path};
    return ask_text(db, "SELECT " TEXT_AT("?1", "?2"), 2, parameters);
}

static void into(char *to, size_t size, char *from, const char *otherwise)
{
    snprintf(to, size, "%s", from ? from : otherwise);
    free(from);
}

static char *screen_text(sqlite3 *db, const char *id, const char *name)
{
    char path[64];
    const char *const parameters[] = {id, path};
    snprintf(path, sizeof path, "$.%s", name);
    return ask_text(db, "SELECT " TEXT_AT("screen.value", "?2")
                        " FROM ui, json_each(ui.document, '$.\"x-ui\".screens') AS screen "
                        "WHERE ui.id = 'event' AND json_extract(screen.value, '$.id') = ?1", 2, parameters);
}

/* What a part of a row says: {"field": a column} or {"rule": one of the rules}, with a fallback of the same kind. As
 * SQL, of the columns of the table. */
static char *row_part(sqlite3 *db, const char *id, const char *part)
{
    static const char sql[] =
        "WITH RECURSIVE document (d) AS (SELECT document FROM ui WHERE id = 'event'), "
        "part (n, p) AS (SELECT 0, json_extract(screen.value, ?2) FROM document, json_each(d, '$.\"x-ui\".screens') AS screen "
        "    WHERE json_extract(screen.value, '$.id') = ?1 "
        "  UNION ALL SELECT n + 1, json_extract(p, '$.fallback') FROM part WHERE json_extract(p, '$.fallback') IS NOT NULL AND n < 4), "
        "piece (n, s) AS (SELECT n, coalesce('\"' || replace(json_extract(p, '$.field'), '\"', '') || '\"', "
        "    (SELECT json_extract(rule.value, '$.sql') FROM document, json_each(d, '$.\"x-ui\".rules') AS rule "
        "     WHERE json_extract(rule.value, '$.name') = json_extract(p, '$.rule'))) FROM part WHERE p IS NOT NULL) "
        "SELECT 'coalesce(' || group_concat(s, ', ') || ', '''')' FROM (SELECT s FROM piece WHERE s IS NOT NULL ORDER BY n)";
    char path[64];
    const char *const parameters[] = {id, path};
    char *text;
    snprintf(path, sizeof path, "$.row.%s", part);
    text = ask_text(db, sql, 2, parameters);
    return text ? text : copy_of("''");
}

static void load_screen(screen_look *s, sqlite3 *db, const char *id, const char *title)
{
    char *as = screen_text(db, id, "presentation"), *limit = screen_text(db, id, "limit");
    snprintf(s->id, sizeof s->id, "%s", id);
    into(s->title, sizeof s->title, screen_text(db, id, "title"), title);
    into(s->help, sizeof s->help, screen_text(db, id, "help"), "");
    into(s->empty, sizeof s->empty, screen_text(db, id, "empty"), "");
    s->presentation = as && !strcmp(as, "horizontalPager") ? AS_PAGES : as && !strcmp(as, "stream") ? AS_STREAM : AS_LIST;
    s->limit = limit ? atoi(limit) : 0;
    if (s->limit < 1 || s->limit > 1000) s->limit = 300;
    free(as);
    free(limit);
    s->order = screen_text(db, id, "order");
    s->markers = screen_text(db, id, "markers");
    s->suggestions = screen_text(db, id, "suggestions");
    s->items = screen_text(db, id, "items");
    s->row_title = row_part(db, id, "title");
    s->row_subtitle = row_part(db, id, "subtitle");
    s->row_caption = row_part(db, id, "caption");
}

static void free_screen(screen_look *s)
{
    free(s->order);
    free(s->markers);
    free(s->suggestions);
    free(s->items);
    free(s->row_title);
    free(s->row_subtitle);
    free(s->row_caption);
}

/* It is another one after every change by somebody else. What this program does itself, it knows. */
static int64_t state_of(sqlite3 *db) { return ask_number(db, "PRAGMA data_version", 0); }

bool look_is_old(const look *l, sqlite3 *db) { return l->seen != state_of(db); }

void look_free(look *l)
{
    free_screen(&l->explorer);
    free_screen(&l->scrubapped);
    memset(l, 0, sizeof *l);
}

void look_load(look *l, sqlite3 *db)
{
    static const char *const patterns[] = {"plain", "weave", "salt", "snow", "rain", "damask", "road", "turf", "tiles", "tufts", "stipple"};
    static const char *const letterings[] = {"roman", "glyphic", "brush", "poster", "regency", "highway", "stadium", "sans"};
    static const char *const surfaces[] = {"cards", "windows", "tabs"};
    static const char sql[] =
        "SELECT ui.id, coalesce(json_extract(document, '$.title'), ui.id), json_extract(document, '$.\"x-ui\".theme.backdrop'), json_extract(document, '$.\"x-ui\".theme.paper'), "
        "json_extract(document, '$.\"x-ui\".theme.ink'), json_extract(document, '$.\"x-ui\".theme.faint'), "
        "json_extract(document, '$.\"x-ui\".theme.accent'), json_extract(document, '$.\"x-ui\".theme.pattern'), "
        "json_extract(document, '$.\"x-ui\".theme.lettering'), json_extract(document, '$.\"x-ui\".theme.thread'), "
        "json_extract(document, '$.\"x-ui\".theme.surface'), json_extract(document, '$.\"x-ui\".theme.tab') "
        "FROM ui WHERE json_extract(document, '$.\"x-ui\".kind') IN ('game', 'look') ORDER BY ui.id <> 'adalove', ui.id";
    sqlite3_stmt *st = NULL;
    look_free(l);
    l->seen = state_of(db);                        /* before it is read, so that nothing is missed that happens meanwhile */
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK)
        while (l->n < THEMES && sqlite3_step(st) == SQLITE_ROW) {
            theme t = plain;
            tint *parts[] = {&t.backdrop, &t.paper, &t.ink, &t.faint, &t.accent};
            int k;
            snprintf(t.game, sizeof t.game, "%s", (const char *)sqlite3_column_text(st, 0));
            snprintf(t.title, sizeof t.title, "%s", (const char *)sqlite3_column_text(st, 1));
            for (int i = 0; i < 5; i++) read_tint((const char *)sqlite3_column_text(st, i + 2), parts[i]);
            if ((k = one_of((const char *)sqlite3_column_text(st, 7), patterns, PATTERNS)) >= 0) t.pattern = (pattern)k;
            if ((k = one_of((const char *)sqlite3_column_text(st, 8), letterings, LETTERINGS)) >= 0) t.lettering = (lettering)k;
            t.threaded = read_tint((const char *)sqlite3_column_text(st, 9), &t.thread);
            if ((k = one_of((const char *)sqlite3_column_text(st, 10), surfaces, SURFACES)) >= 0) t.surface = (surface)k;
            read_tint((const char *)sqlite3_column_text(st, 11), &t.tab);
            t.ink = readable(t.ink, t.paper, 7);
            t.accent = readable(t.accent, t.paper, 3);
            l->themes[l->n++] = t;
        }
    sqlite3_finalize(st);
    if (!l->n) l->themes[l->n++] = plain;
    load_screen(&l->explorer, db, "explorer", "Explorer");
    load_screen(&l->scrubapped, db, "scrubapped", "Scrubapped");
}

bool look_knows(const look *l, const char *game)
{
    for (int i = 0; i < l->n; i++)
        if (!strcmp(l->themes[i].game, game)) return true;
    return false;
}

const theme *look_of(const look *l, const char *game)
{
    for (int i = 0; game && i < l->n; i++)
        if (!strcmp(l->themes[i].game, game)) return &l->themes[i];
    return &l->themes[0];
}
