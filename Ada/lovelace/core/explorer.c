/*
 * Going through the log with a finger (see explorer.h).
 */
#include "explorer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "local.h"

/* ---- values, as the interface shows them ---- */

static void show(const place *p, cell_type type, double number, const char *raw, char *out, size_t size)
{
    if (type == CELL_NULL) snprintf(out, size, "nothing");
    else if (!strcmp(p->format, "time")) {
        const time_t t = (time_t)number;
        const struct tm *local = localtime(&t);
        if (!local || !strftime(out, size, "%Y-%m-%d %H:%M:%S", local)) snprintf(out, size, "%s", raw);
    } else if (!strcmp(p->format, "clock"))
        snprintf(out, size, "%d:%02d", (int)(number / 3600), (int)(number / 60) % 60);
    else if (type == CELL_REAL) snprintf(out, size, "%.4g%s%s", number, p->unit[0] ? " " : "", p->unit);
    else snprintf(out, size, "%s%s%s", raw, p->unit[0] ? " " : "", p->unit);
}

/* What a text is called: a game has a title, and an enum's document has labels. */
static void name_of(sqlite3 *db, const place *p, cell_type type, const char *raw, char *shown, size_t size)
{
    static const char property[] = "$.properties.";
    const char *const parameters[] = {raw, strncmp(p->path, property, sizeof property - 1) ? "" : p->path + sizeof property - 1};
    char *name = NULL;
    if (type != CELL_TEXT) return;
    if (!strcmp(p->path, "$.game")) name = ask_text(db, "SELECT title FROM game WHERE name = ?1", 1, parameters);
    else if (parameters[1][0])
        name = ask_text(db, "SELECT json_extract(property.value, '$.\"x-ui\".optionLabels.\"' || ?1 || '\"') AS label "
                            "FROM ui, json_each(ui.document, '$.\"$defs\"') AS event, json_each(event.value, '$.properties') AS property "
                            "WHERE json_extract(ui.document, '$.\"x-ui\".kind') = 'game' AND property.key = ?2 AND label IS NOT NULL LIMIT 1", 2, parameters);
    if (name) snprintf(shown, size, "%s", name);
    free(name);
}

static const char *const controls[] = {"text", "slider", "stepper", "picker", "segmented", "toggle", "group", "hidden"};
const char *control_name(control c) { return controls[c]; }

static control control_of(const char *name, const char *type)
{
    for (int i = 0; name && i < 8; i++)
        if (!strcmp(name, controls[i])) return (control)i;
    if (!type) return CONTROL_TEXT;
    if (!strcmp(type, "number") || !strcmp(type, "real")) return CONTROL_SLIDER;
    if (!strcmp(type, "integer")) return CONTROL_SLIDER;
    if (!strcmp(type, "boolean") || !strcmp(type, "true") || !strcmp(type, "false")) return CONTROL_TOGGLE;
    return !strcmp(type, "string") || !strcmp(type, "text") ? CONTROL_PICKER : CONTROL_TEXT;
}

static const char *column(sqlite3_stmt *st, int i)
{
    const char *s = (const char *)sqlite3_column_text(st, i);
    return s ? s : "";
}

static cell_type type_of(sqlite3_stmt *st, int i)
{
    switch (sqlite3_column_type(st, i)) {
    case SQLITE_INTEGER: return CELL_INTEGER;
    case SQLITE_FLOAT: return CELL_REAL;
    case SQLITE_TEXT: return CELL_TEXT;
    case SQLITE_BLOB: return CELL_BLOB;
    default: return CELL_NULL;
    }
}

/* A place from what a document says about it */
static place place_of(bool property, const char *name, const char *label, const char *shown_as, const char *type, const char *unit, const char *format)
{
    place p;
    memset(&p, 0, sizeof p);
    snprintf(p.path, sizeof p.path, property ? "$.properties.%s" : "$.%s", name);
    if (property) {
        char *sql = sqlite3_mprintf("json_extract(properties, '$.%q')", name);
        snprintf(p.sql, sizeof p.sql, "%s", sql ? sql : "NULL");
        sqlite3_free(sql);
    } else snprintf(p.sql, sizeof p.sql, "%s", name);
    snprintf(p.label, sizeof p.label, "%s", label && label[0] ? label : name);
    snprintf(p.unit, sizeof p.unit, "%s", unit ? unit : "");
    snprintf(p.format, sizeof p.format, "%s", format ? format : "");
    p.control = control_of(shown_as && shown_as[0] ? shown_as : NULL, type);
    p.number = p.control == CONTROL_SLIDER || p.control == CONTROL_STEPPER;
    return p;
}

static void marker_of(explorer *e, sqlite3 *db, const look *l, place *p)
{
    if (!e->marks_known && l->explorer.markers) {
        char *sql = sqlite3_mprintf("SELECT path, marker FROM (%s)", l->explorer.markers);
        sqlite3_stmt *st = NULL;
        if (sql && sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK)
            while (sqlite3_step(st) == SQLITE_ROW) {
                if (!(e->mark_n & (e->mark_n - 1))) {
                    e->marks = realloc(e->marks, (size_t)(e->mark_n ? e->mark_n * 2 : 1) * sizeof *e->marks);
                    if (!e->marks) abort();
                }
                snprintf(e->marks[e->mark_n].path, sizeof e->marks->path, "%s", column(st, 0));
                snprintf(e->marks[e->mark_n++].marker, sizeof e->marks->marker, "%s", column(st, 1));
            }
        sqlite3_finalize(st);
        sqlite3_free(sql);
        e->marks_known = true;
    }
    p->marker[0] = 0;
    for (int i = 0; i < e->mark_n && !p->marker[0]; i++)
        if (!strcmp(e->marks[i].path, p->path)) snprintf(p->marker, sizeof p->marker, "%s", e->marks[i].marker);
}

/* The least and the most that there is of a number */
static range range_of(explorer *e, sqlite3 *db, const place *p)
{
    range it = {"", 0, 0};
    char *sql;
    sqlite3_stmt *st = NULL;
    for (int i = 0; i < e->range_n; i++)
        if (!strcmp(e->ranges[i].sql, p->sql)) return e->ranges[i];
    snprintf(it.sql, sizeof it.sql, "%s", p->sql);
    it.least = HUGE_VAL;
    it.most = -HUGE_VAL;
    sql = sqlite3_mprintf("SELECT min(x), max(x) FROM (SELECT %s AS x FROM analytics WHERE x IS NOT NULL)", p->sql);
    if (sql && sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW && sqlite3_column_type(st, 0) != SQLITE_NULL) {
        it.least = sqlite3_column_double(st, 0);
        it.most = sqlite3_column_double(st, 1);
    }
    sqlite3_finalize(st);
    sqlite3_free(sql);
    if (e->range_n < (int)(sizeof e->ranges / sizeof *e->ranges)) e->ranges[e->range_n++] = it;
    return it;
}

static void forget(explorer *e)
{
    free(e->marks);
    e->marks = NULL;
    e->range_n = e->mark_n = 0;
    e->marks_known = false;
}

/* ---- the entries ---- */

static void free_leaves(entry *it)
{
    for (int i = 0; i < it->n; i++) free(it->leaves[i].raw);
    free(it->leaves);
    it->leaves = NULL;
    it->n = 0;
}

static void free_entries(explorer *e)
{
    for (int i = 0; i < e->n; i++) {
        free(e->list[i].title);
        free(e->list[i].subtitle);
        free(e->list[i].caption);
        free_leaves(&e->list[i]);
    }
    free(e->list);
    e->list = NULL;
    e->n = 0;
}

static void free_values(explorer *e)
{
    for (int i = 0; i < e->count; i++) free(e->values[i]);
    free(e->values);
    free(e->numbers);
    free(e->types);
    e->values = NULL;
    e->numbers = NULL;
    e->types = NULL;
    e->count = 0;
    e->scrubbing = false;
}

void explorer_free(explorer *e)
{
    free_entries(e);
    free_values(e);
    free(e->filter.raw);
    forget(e);
    memset(e, 0, sizeof *e);
}

void explorer_load(explorer *e, sqlite3 *db, const look *l)
{
    static const char select[] = "SELECT id, game, session, occurred_at, tick FROM analytics WHERE %s ORDER BY %s LIMIT %d";
    const char *where = e->filtered ? e->filter.where : "1", *order = l->explorer.order && !e->in_time ? l->explorer.order : "id DESC";
    sqlite3_stmt *st = NULL;
    char *sql = sqlite3_mprintf(select, where, order, l->explorer.limit);
    free_entries(e);
    forget(e);
    if (!sql) return;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        /* The document's order is not one. */
        sqlite3_free(sql);
        sql = sqlite3_mprintf(select, where, "id DESC", l->explorer.limit);
        if (!sql || sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) goto done;
    }
    while (sqlite3_step(st) == SQLITE_ROW) {
        entry it;
        memset(&it, 0, sizeof it);
        it.id = sqlite3_column_int64(st, 0);
        snprintf(it.game, sizeof it.game, "%s", column(st, 1));
        it.session = sqlite3_column_int64(st, 2);
        it.at = sqlite3_column_double(st, 3);
        it.tick = sqlite3_column_int64(st, 4);
        if (!(e->n & (e->n - 1))) {
            e->list = realloc(e->list, (size_t)(e->n ? e->n * 2 : 1) * sizeof *e->list);
            if (!e->list) abort();
        }
        e->list[e->n++] = it;
    }
done:
    sqlite3_finalize(st);
    sqlite3_free(sql);
    sql = sqlite3_mprintf("SELECT count(*) FROM analytics WHERE %s", where);
    e->all = sql ? ask_number(db, sql, e->n) : e->n;
    sqlite3_free(sql);
}

void explorer_one(explorer *e, int64_t id, const char *game)
{
    free_entries(e);
    e->list = calloc(1, sizeof *e->list);
    if (!e->list) abort();
    e->n = 1;
    e->list[0].id = id;
    snprintf(e->list[0].game, sizeof e->list->game, "%s", game);
}

/* The table that the entries are from */
static const char *source_of(const explorer *e) { return e->made_up ? "temp.made_up" : "analytics"; }

void explorer_row(explorer *e, sqlite3 *db, const look *l, int index)
{
    entry *it = &e->list[index];
    sqlite3_stmt *st = NULL;
    char *sql;
    if (it->title) return;
    sql = sqlite3_mprintf("SELECT %s, %s, %s, event FROM %s AS analytics WHERE id = ?1", l->explorer.row_title, l->explorer.row_subtitle,
                          l->explorer.row_caption, source_of(e));
    if (sql && sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        /* One of the document's rules is no SQL: then the event stands for itself. */
        sqlite3_finalize(st);
        sqlite3_free(sql);
        st = NULL;
        sql = sqlite3_mprintf("SELECT event, game, '', event FROM %s WHERE id = ?1", source_of(e));
        if (sql) sqlite3_prepare_v2(db, sql, -1, &st, NULL);
    }
    sqlite3_free(sql);
    if (st) sqlite3_bind_int64(st, 1, it->id);
    if (st && sqlite3_step(st) == SQLITE_ROW) {
        it->title = copy_of(column(st, 0)[0] ? column(st, 0) : column(st, 3));
        it->subtitle = copy_of(column(st, 1));
        it->caption = copy_of(column(st, 2));
    } else {
        it->title = copy_of(LOCAL(EVENT_GONE));
        it->subtitle = copy_of("");
        it->caption = copy_of("");
    }
    sqlite3_finalize(st);
}

static void add_leaf(explorer *e, sqlite3 *db, const look *l, entry *it, const place *p, int depth, sqlite3_stmt *st, int value, const char *schema)
{
    leaf *at;
    if (it->n == LEAVES || (p->control == CONTROL_HIDDEN && !e->all_of_it)) return;
    at = &it->leaves[it->n++];
    memset(at, 0, sizeof *at);
    at->place = *p;
    at->depth = depth;
    at->chosen = -1;
    if (p->control == CONTROL_GROUP) return;
    at->type = type_of(st, value);
    at->value = sqlite3_column_double(st, value);
    at->raw = copy_of(column(st, value));
    show(p, at->type, at->value, at->raw, at->shown, sizeof at->shown);
    if (p->control == CONTROL_TOGGLE && at->type == CELL_INTEGER) snprintf(at->shown, sizeof at->shown, "%s", at->value != 0 ? LOCAL(VALUE_YES) : LOCAL(VALUE_NO));
    marker_of(e, db, l, &at->place);
    if (schema && at->type == CELL_TEXT) {
        /* Of an enum the document has the labels, in order. */
        static const char sql[] = "SELECT option.value, coalesce(json_extract(?1, '$.\"x-ui\".optionLabels.\"' || option.value || '\"'), option.value) "
                                  "FROM json_each(?1, '$.enum') AS option";
        sqlite3_stmt *options = NULL;
        if (sqlite3_prepare_v2(db, sql, -1, &options, NULL) == SQLITE_OK) {
            sqlite3_bind_text(options, 1, schema, -1, SQLITE_TRANSIENT);
            while (sqlite3_step(options) == SQLITE_ROW) {
                if (!strcmp(column(options, 0), at->raw)) {
                    at->chosen = at->options;
                    snprintf(at->shown, sizeof at->shown, "%s", column(options, 1));
                }
                if (at->options < OPTIONS) snprintf(at->option[at->options], sizeof *at->option, "%s", column(options, 1));
                at->options++;
            }
        }
        sqlite3_finalize(options);
    }
    if (at->options > OPTIONS || at->chosen < 0) at->options = 0;
    if (at->place.control == CONTROL_SEGMENTED && !at->options) at->place.control = CONTROL_PICKER;
    if (p->control == CONTROL_SLIDER ? at->type != CELL_NULL : e->all_of_it && (at->type == CELL_INTEGER || at->type == CELL_REAL)) {
        /* The Builder shows what it would be like as a slider, too. */
        const range r = range_of(e, db, p);
        at->least = fmin(r.least, at->value);      /* which may be newer, or made up */
        at->most = fmax(r.most, at->value);
    }
}

#define FROM_SCHEMA(s) \
    "json_extract(" s ", '$.\"x-ui\".label'), json_extract(" s ", '$.\"x-ui\".control'), json_extract(" s ", '$.type'), " \
    "json_extract(" s ", '$.\"x-ui\".unit'), json_extract(" s ", '$.\"x-ui\".format')"

/* What the event carries: first what its document knows, in the document's order, and then whatever else there is */
static void add_properties(explorer *e, sqlite3 *db, const look *l, entry *it)
{
    static const char *const sql[] = {
        "WITH it AS (SELECT * FROM %s WHERE id = ?1), known AS (SELECT property.key, property.value, " PLACE_OF("property") " AS place "
        "  FROM it JOIN ui ON ui.id = it.game, json_each(ui.document, '$.\"$defs\".\"' || it.event || '\".properties') AS property) "
        "SELECT known.key, json_extract(it.properties, '$.\"' || known.key || '\"'), " FROM_SCHEMA("known.value") ", known.value "
        "FROM it, known WHERE json_type(it.properties, '$.\"' || known.key || '\"') IS NOT NULL ORDER BY known.place",
        "SELECT thing.key, CASE WHEN thing.type IN ('array', 'object') THEN thing.value ELSE thing.atom END, NULL, NULL, thing.type, NULL, NULL, NULL "
        "FROM %s AS analytics, json_each(properties) AS thing WHERE analytics.id = ?1 AND NOT EXISTS "
        "(SELECT 1 FROM field WHERE field.game = analytics.game AND field.event = analytics.event AND field.name = thing.key)"};
    for (int k = 0; k < 2; k++) {
        sqlite3_stmt *st = NULL;
        char *from = sqlite3_mprintf(sql[k], source_of(e));
        if (from && sqlite3_prepare_v2(db, from, -1, &st, NULL) == SQLITE_OK) {
            sqlite3_bind_int64(st, 1, it->id);
            while (sqlite3_step(st) == SQLITE_ROW) {
                const place p = place_of(true, column(st, 0), column(st, 2), column(st, 3), column(st, 4), column(st, 5), column(st, 6));
                add_leaf(e, db, l, it, &p, 1, st, 1, k ? NULL : column(st, 7));
            }
        }
        sqlite3_finalize(st);
        sqlite3_free(from);
    }
}

void explorer_leaves(explorer *e, sqlite3 *db, const look *l, int index)
{
    static const char sql[] =
        "SELECT known.key, CASE known.key WHEN 'id' THEN analytics.id WHEN 'occurred_at' THEN occurred_at WHEN 'event' THEN event "
        "WHEN 'game' THEN analytics.game WHEN 'session' THEN session WHEN 'tick' THEN tick END, " FROM_SCHEMA("known.value") ", "
        "CASE known.key WHEN 'game' THEN (SELECT coalesce(json_extract(document, '$.title'), id) FROM ui AS own WHERE own.id = analytics.game) "
        "WHEN 'event' THEN (SELECT json_extract(document, '$.\"$defs\".\"' || analytics.event || '\".title') FROM ui AS own WHERE own.id = analytics.game) END "
        "FROM %s AS analytics, ui, json_each(ui.document, '$.properties') AS known WHERE analytics.id = ?1 AND ui.id = 'event' "
        "ORDER BY " PLACE_OF("known");
    entry *it = &e->list[index];
    sqlite3_stmt *st = NULL;
    char *from;
    explorer_row(e, db, l, index);
    if (it->leaves) return;
    from = sqlite3_mprintf(sql, source_of(e));
    it->leaves = calloc(LEAVES, sizeof *it->leaves);
    if (!it->leaves) abort();
    if (from && sqlite3_prepare_v2(db, from, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int64(st, 1, it->id);
        while (sqlite3_step(st) == SQLITE_ROW) {
            const place p = place_of(false, column(st, 0), column(st, 2), column(st, 3), column(st, 4), column(st, 5), column(st, 6));
            if (!strcmp(column(st, 0), "properties")) {
                if (p.control != CONTROL_HIDDEN) add_properties(e, db, l, it);
                continue;
            }
            add_leaf(e, db, l, it, &p, 0, st, 1, NULL);
            /* A game and an event have a title, and that is what they are called here. */
            if (it->n && column(st, 7)[0] && !strcmp(it->leaves[it->n - 1].place.path, p.path))
                snprintf(it->leaves[it->n - 1].shown, sizeof it->leaves->shown, "%s", column(st, 7));
        }
    }
    sqlite3_finalize(st);
    sqlite3_free(from);
}

/* ---- filters ---- */

static void set_filter(explorer *e, sqlite3 *db, const place *p, cell_type type, const char *raw)
{
    filter *f = &e->filter;
    char *kept = copy_of(raw), *value;
    free(f->raw);
    memset(f, 0, sizeof *f);
    f->place = *p;
    f->raw = kept;
    f->type = type;
    show(p, type, atof(raw), raw, f->shown, sizeof f->shown);
    name_of(db, p, type, raw, f->shown, sizeof f->shown);
    value = type == CELL_TEXT ? sqlite3_mprintf("%Q", raw) : sqlite3_mprintf("%s", raw);
    snprintf(f->where, sizeof f->where, "%s %s %s", p->sql, p->number ? ">=" : "=", value ? value : "NULL");
    sqlite3_free(value);
    snprintf(f->description, sizeof f->description, "%s %s %s", p->label, p->number ? "\xe2\x89\xa5" : "is", f->shown);
    e->filtered = true;
}

void explorer_filter(explorer *e, sqlite3 *db, const look *l, const place *p, cell_type type, const char *raw)
{
    const place copy = *p;                         /* it may be of an entry that goes away */
    char *kept = copy_of(raw);
    set_filter(e, db, &copy, type, kept);
    free(kept);
    explorer_load(e, db, l);
}

void explorer_filter_stream(explorer *e, sqlite3 *db, const look *l, int64_t session, const char *where)
{
    place of = {.path = "$.session", .sql = "session", .control = CONTROL_PICKER};
    char raw[24];
    snprintf(of.label, sizeof of.label, "%s", LOCAL(FILTER_SESSION));
    snprintf(raw, sizeof raw, "%lld", (long long)session);
    set_filter(e, db, &of, CELL_INTEGER, raw);
    snprintf(e->filter.where, sizeof e->filter.where, "%s", where);
    snprintf(e->filter.description, sizeof e->filter.description, LOCAL(FILTER_STREAM), raw);
    e->filter.stream = session;
    explorer_load(e, db, l);
}

void explorer_clear(explorer *e, sqlite3 *db, const look *l)
{
    free(e->filter.raw);
    memset(&e->filter, 0, sizeof e->filter);
    e->filtered = false;
    explorer_load(e, db, l);
}

bool explorer_scrub(explorer *e, sqlite3 *db, const leaf *l, bool on)
{
    sqlite3_stmt *st = NULL;
    char *sql;
    double nearest = INFINITY;
    const char *raw = l->raw;
    double from = l->value;
    free_values(e);
    if (l->place.control == CONTROL_TEXT || l->place.control == CONTROL_GROUP || l->type == CELL_NULL) return false;
    if (on && e->filtered && !strcmp(e->filter.place.path, l->place.path)) {
        raw = e->filter.raw;
        from = atof(raw);
    }
    sql = sqlite3_mprintf("SELECT DISTINCT %s AS value FROM analytics WHERE value IS NOT NULL ORDER BY value LIMIT 5000", l->place.sql);
    if (sql && sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK)
        while (sqlite3_step(st) == SQLITE_ROW) {
            const double number = sqlite3_column_double(st, 0);
            if (!(e->count & (e->count - 1))) {
                const size_t cap = e->count ? (size_t)e->count * 2 : 1;
                e->values = realloc(e->values, cap * sizeof *e->values);
                e->numbers = realloc(e->numbers, cap * sizeof *e->numbers);
                e->types = realloc(e->types, cap * sizeof *e->types);
                if (!e->values || !e->numbers || !e->types) abort();
            }
            e->values[e->count] = copy_of(column(st, 0));
            e->numbers[e->count] = number;
            e->types[e->count] = type_of(st, 0);
            if (l->place.number ? fabs(number - from) < nearest : !strcmp(e->values[e->count], raw)) {
                nearest = fabs(number - from);
                e->start = e->count;
            }
            e->count++;
        }
    sqlite3_finalize(st);
    sqlite3_free(sql);
    if (!e->count) return false;
    /* It is the leaf's place from now on, whatever becomes of the entry that it was in. */
    e->scrubbed = l->place;
    e->at = -1;
    e->scrubbing = true;
    return true;
}

bool explorer_scrub_to(explorer *e, sqlite3 *db, const look *l, int steps)
{
    int at = e->start + steps;
    if (!e->scrubbing) return false;
    at = at < 0 ? 0 : at >= e->count ? e->count - 1 : at;
    if (at == e->at) return false;
    e->at = at;
    set_filter(e, db, &e->scrubbed, e->types[at], e->values[at]);
    explorer_load(e, db, l);
    return true;
}

bool explorer_scrub_end(explorer *e)
{
    const bool moved = e->scrubbing && e->at >= 0;
    free_values(e);
    if (moved) forget(e);                          /* that it has been filtered by this once more is something to know */
    return moved;
}

char *explorer_sql(const explorer *e)
{
    char *sql = sqlite3_mprintf(e->filtered ? "SELECT * FROM analytics\nWHERE %s\nORDER BY id DESC" : "SELECT * FROM analytics%s\nORDER BY id DESC",
                                e->filtered ? e->filter.where : "");
    char *copy = copy_of(sql ? sql : "SELECT * FROM analytics");
    sqlite3_free(sql);
    return copy;
}

char *explorer_summary(const explorer *e)
{
    char *sql = sqlite3_mprintf("SELECT kind.title AS event, count(*) AS events\nFROM analytics JOIN kind USING (game, event)%s%s\nGROUP BY kind.title\nORDER BY events DESC, event",
                                e->filtered ? "\nWHERE " : "", e->filtered ? e->filter.where : "");
    char *copy = copy_of(sql ? sql : "SELECT event, count(*) FROM analytics GROUP BY event");
    sqlite3_free(sql);
    return copy;
}

/* ---- first a place, then a value ---- */

int explorer_places(explorer *e, sqlite3 *db, const look *l, token *out, int cap)
{
    static const char named[] =
        "SELECT * FROM (SELECT 0 AS property, known.key AS name, " FROM_SCHEMA("known.value") ", " PLACE_OF("known") " AS place "
        "  FROM ui, json_each(ui.document, '$.properties') AS known WHERE ui.id = 'event') "
        "UNION ALL SELECT * FROM (SELECT 1, field.name, max(field.label), max(field.control), max(field.type), max(field.unit), NULL, 1000 "
        "  FROM field WHERE EXISTS (SELECT 1 FROM analytics WHERE analytics.game = field.game AND analytics.event = field.event) "
        "  GROUP BY field.name ORDER BY max(field.label))";
    char *sql = sqlite3_mprintf("WITH place (property, name, label, control, type, unit, format, place) AS (%s) SELECT place.* FROM place "
                                "LEFT JOIN (%s) AS known ON known.path = iif(property, '$.properties.', '$.') || name "
                                "ORDER BY coalesce(known.score, 0) DESC, property, place, label",
                                named, l->explorer.suggestions ? l->explorer.suggestions : "SELECT '' AS path, 0 AS score");
    sqlite3_stmt *st = NULL;
    int n = 0;
    (void)e;
    if (sql && sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK)
        while (n < cap && sqlite3_step(st) == SQLITE_ROW) {
            token *t = &out[n];
            memset(t, 0, sizeof *t);
            t->place = place_of(sqlite3_column_int(st, 0) != 0, column(st, 1), column(st, 2), column(st, 3), column(st, 4), column(st, 5), column(st, 6));
            if (t->place.control == CONTROL_GROUP || t->place.control == CONTROL_HIDDEN || t->place.control == CONTROL_TEXT) continue;
            marker_of(e, db, l, &t->place);
            n++;
        }
    sqlite3_finalize(st);
    sqlite3_free(sql);
    return n;
}

int explorer_values(const explorer *e, sqlite3 *db, const place *p, token *out, int cap)
{
    char *sql = sqlite3_mprintf("SELECT %s AS value, count(*) FROM analytics WHERE value IS NOT NULL GROUP BY value ORDER BY %s LIMIT %d",
                                p->sql, p->number ? "value" : "count(*) DESC, value", cap);
    sqlite3_stmt *st = NULL;
    int n = 0;
    (void)e;
    if (sql && sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK)
        while (n < cap && sqlite3_step(st) == SQLITE_ROW) {
            token *t = &out[n++];
            memset(t, 0, sizeof *t);
            t->place = *p;
            t->type = type_of(st, 0);
            t->raw = copy_of(column(st, 0));
            show(p, t->type, sqlite3_column_double(st, 0), t->raw, t->shown, sizeof t->shown);
            name_of(db, p, t->type, t->raw, t->shown, sizeof t->shown);
            t->events = sqlite3_column_int64(st, 1);
        }
    sqlite3_finalize(st);
    sqlite3_free(sql);
    return n;
}

void tokens_free(token *list, int n)
{
    for (int i = 0; i < n; i++) free(list[i].raw);
}
