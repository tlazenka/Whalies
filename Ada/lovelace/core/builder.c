/*
 * The Builder (see builder.h).
 */
#include "builder.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ask.h"
#include "local.h"

/* ---- small things ---- */

static const char *column(sqlite3_stmt *st, int i)
{
    const char *s = (const char *)sqlite3_column_text(st, i);
    return s ? s : "";
}

static void take(char **to, char *text)
{
    free(*to);
    *to = text;
}

/* sqlite3_mprintf(), whose memory is SQLite's, as a copy that free() is for */
static char *own(char *text)
{
    char *copy = copy_of(text ? text : "");
    sqlite3_free(text);
    return copy;
}

static bool same_text(const char *a, const char *b) { return a && b ? !strcmp(a, b) : !a && !b; }

/* One step down in a path of JSON: .name, or ."x-ui" */
static void down(char *path, size_t size, const char *name)
{
    const size_t n = strlen(path);
    bool plain = isalpha((unsigned char)name[0]) || name[0] == '_';
    for (const char *s = name; *s; s++) plain = plain && (isalnum((unsigned char)*s) || *s == '_');
    snprintf(path + n, size - n, plain ? ".%s" : ".\"%s\"", name);
}

typedef enum { NOW, SHIPPED } version;           /* the column document, or shipped */

static bool there(sqlite3 *db, version v, const char *document, const char *path)
{
    static const char *const sql[] = {"SELECT json_type(document, ?2) FROM ui WHERE id = ?1", "SELECT json_type(shipped, ?2) FROM ui WHERE id = ?1"};
    const char *const parameters[] = {document, path};
    char *type = path[0] ? ask_text(db, sql[v], 2, parameters) : NULL;
    const bool is = type != NULL;
    free(type);
    return is;
}

/* What stands at a path of a document, with a list of lines as one text */
static char *stands(sqlite3 *db, version v, const char *document, const char *path)
{
    static const char *const sql[] = {"SELECT " TEXT_AT("document", "?2") " FROM ui WHERE id = ?1", "SELECT " TEXT_AT("shipped", "?2") " FROM ui WHERE id = ?1"};
    const char *const parameters[] = {document, path};
    return path[0] ? ask_text(db, sql[v], 2, parameters) : NULL;
}

/* ---- scenes ---- */

static void load_scenes(builder *b, sqlite3 *db)
{
    static const char sql[] =
        "WITH it (id, document, shipped, title, game) AS ("
        "  SELECT id, document, shipped, coalesce(json_extract(document, '$.title'), id), json_extract(document, '$.\"x-ui\".kind') IN ('game', 'look')"
        "  FROM ui WHERE json_extract(document, '$.\"x-ui\".kind') IN ('game', 'look', 'log')), "
        "scene (kind, id, key, title, changed, place) AS ("
        "  SELECT 0, it.id, json_extract(s.value, '$.id'), coalesce(json_extract(s.value, '$.title'), json_extract(s.value, '$.id')), "
        "    json_extract(s.value, '$') IS NOT json_extract(shipped, '$.\"x-ui\".screens[' || s.key || ']') "
        "      OR (json_extract(s.value, '$.id') = 'explorer' AND json_extract(document, '$.properties') IS NOT json_extract(shipped, '$.properties')), s.key"
        "  FROM it, json_each(document, '$.\"x-ui\".screens') AS s WHERE NOT game "
        "  UNION ALL SELECT 1, it.id, '', title, json_extract(document, '$.\"x-ui\".theme') IS NOT json_extract(shipped, '$.\"x-ui\".theme') "
        "      OR json_extract(document, '$.title') IS NOT json_extract(shipped, '$.title'), 0"
        "  FROM it WHERE game "
        "  UNION ALL SELECT 2, it.id, '', ?1, json_extract(document, '$.\"x-world\"') IS NOT json_extract(shipped, '$.\"x-world\"'), 0"
        "  FROM it WHERE game AND json_type(document, '$.\"x-world\"') = 'object' "
        "  UNION ALL SELECT 3, it.id, e.key, coalesce(json_extract(e.value, '$.title'), e.key), "
        "    json_extract(e.value, '$') IS NOT json_extract(shipped, '$.\"$defs\".\"' || e.key || '\"'), e.id"
        "  FROM it, json_each(document, '$.\"$defs\"') AS e WHERE game "
        "  UNION ALL SELECT 4, it.id, c.key, coalesce(json_extract(c.value, '$.title'), json_extract(c.value, '$.eyebrow'), json_extract(c.value, '$.id'), ''), "
        "    json_extract(c.value, '$') IS NOT (SELECT json_extract(was.value, '$') FROM json_each(shipped, '$.\"x-ui\".cards') AS was "
        "      WHERE json_extract(was.value, '$.id') IS json_extract(c.value, '$.id')), coalesce(json_extract(c.value, '$.order'), 100) + c.key / 1000.0"
        "  FROM it, json_each(document, '$.\"x-ui\".cards') AS c WHERE game) "
        "SELECT kind, scene.id, key, title, changed FROM scene JOIN ui ON ui.id = scene.id "
        "ORDER BY scene.id <> 'event', json_extract(ui.document, '$.\"x-ui\".kind') <> 'look', scene.id = 'adalove', scene.id, kind, place";
    sqlite3_stmt *st = NULL;
    free(b->scenes);
    b->scenes = NULL;
    b->n = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, LOCAL(BUILDER_WORLD), -1, SQLITE_STATIC);
        while (sqlite3_step(st) == SQLITE_ROW) {
            scene *it;
            if (!(b->n & (b->n - 1))) {
                b->scenes = realloc(b->scenes, (size_t)(b->n ? b->n * 2 : 1) * sizeof *b->scenes);
                if (!b->scenes) abort();
            }
            it = &b->scenes[b->n++];
            memset(it, 0, sizeof *it);
            it->kind = (scene_kind)sqlite3_column_int(st, 0);
            snprintf(it->document, sizeof it->document, "%s", column(st, 1));
            snprintf(it->key, sizeof it->key, "%s", column(st, 2));
            snprintf(it->title, sizeof it->title, "%s", column(st, 3));
            it->changed = sqlite3_column_int(st, 4) != 0;
        }
    }
    sqlite3_finalize(st);
}

int builder_find(const builder *b, scene_kind kind, const char *document, const char *key)
{
    for (int i = 0; i < b->n; i++)
        if (b->scenes[i].kind == kind && !strcmp(b->scenes[i].document, document) && !strcmp(b->scenes[i].key, key)) return i;
    return -1;
}

/* ---- what a scene is shown with ---- */

/* The sentence for the event that is shown, from the document as it is now. The view `story` has only what is in the
 * file, and does it in the same way. */
static char *told(sqlite3 *db, const builder *b, const char *template)
{
    static const char sql[] =
        "WITH RECURSIVE part (n, name, value) AS (SELECT row_number() OVER (ORDER BY key), '{' || key || '}', "
        "  CASE type WHEN 'true' THEN 'yes' WHEN 'false' THEN 'no' ELSE coalesce(atom, 'nothing') END "
        "  FROM %s AS it, json_each(it.properties) WHERE it.id = CAST(?1 AS INTEGER)), "
        "told (n, line) AS (SELECT 0, ?2 UNION ALL SELECT part.n, replace(told.line, part.name, part.value) FROM told JOIN part ON part.n = told.n + 1) "
        "SELECT line FROM told ORDER BY n DESC LIMIT 1";
    char id[24], *from = own(sqlite3_mprintf(sql, b->sample.made_up ? "temp.made_up" : "analytics")), *line;
    const char *const parameters[] = {id, template};
    snprintf(id, sizeof id, "%lld", (long long)b->sample.list[0].id);
    line = ask_text(db, from, 2, parameters);
    free(from);
    return line ? line : copy_of(template);
}

static void show_event(builder *b, sqlite3 *db, const look *l)
{
    /* As its document says that such an event is, if there has not been one yet */
    static const char make[] =
        "INSERT INTO temp.made_up SELECT 0, coalesce((SELECT max(occurred_at) FROM analytics), 0), ?2, "
        "(SELECT json_group_object(p.key, CASE json_extract(p.value, '$.type') "
        "    WHEN 'integer' THEN max(coalesce(json_extract(p.value, '$.minimum'), 0), min(coalesce(json_extract(p.value, '$.maximum'), 3), 3)) "
        "    WHEN 'number' THEN max(coalesce(json_extract(p.value, '$.minimum'), 0), 2.5) WHEN 'boolean' THEN json('true') "
        "    ELSE coalesce(json_extract(p.value, '$.enum[0]'), lower(json_extract(p.value, '$.\"x-ui\".label')), p.key) END) "
        " FROM ui, json_each(ui.document, '$.\"$defs\".\"' || ?2 || '\".properties') AS p WHERE ui.id = ?1), ?1, 1, 0";
    const scene *it = &b->scenes[b->scene];
    const char *const parameters[] = {it->document, it->key};
    char *id, *was, *now, *path;
    entry *e;
    if (b->sample.n != 1 || strcmp(b->sample.list[0].game, it->document)) {
        id = ask_text(db, "SELECT id FROM analytics WHERE game = ?1 AND event = ?2 ORDER BY id DESC LIMIT 1", 2, parameters);
        b->sample.made_up = !id;
        explorer_one(&b->sample, id ? atoll(id) : 0, it->document);
        free(id);
    } else explorer_one(&b->sample, b->sample.list[0].id, it->document);
    if (b->sample.made_up) {
        sqlite3_stmt *st = NULL;
        sqlite3_exec(db, "CREATE TEMP TABLE IF NOT EXISTS made_up (id, occurred_at, event, properties, game, session, tick); DELETE FROM temp.made_up", NULL, NULL, NULL);
        if (sqlite3_prepare_v2(db, make, -1, &st, NULL) == SQLITE_OK) {
            sqlite3_bind_text(st, 1, it->document, -1, SQLITE_STATIC);
            sqlite3_bind_text(st, 2, it->key, -1, SQLITE_STATIC);
            sqlite3_step(st);
        }
        sqlite3_finalize(st);
    }
    b->sample.all_of_it = true;
    explorer_leaves(&b->sample, db, l, 0);

    e = &b->sample.list[0];
    path = own(sqlite3_mprintf("$.\"$defs\".\"%s\".\"x-ui\".story", it->key));
    now = stands(db, NOW, it->document, path);
    free(path);
    take(&now, told(db, b, now ? now : it->key));
    /* The rule that tells it asks the view, which knows no sentence for what is made up or only tried. */
    was = b->sample.made_up ? copy_of(it->key) : ask_text(db, "SELECT story FROM kind WHERE game = ?1 AND event = ?2", 2, parameters);
    if (was && !b->sample.made_up) take(&was, told(db, b, was));
    if (was && !strcmp(e->title, was)) take(&e->title, copy_of(now));
    if (was && !strcmp(e->subtitle, was)) take(&e->subtitle, copy_of(now));
    if (was && !strcmp(e->caption, was)) take(&e->caption, copy_of(now));
    free(was);
    free(now);
}

static void show_card(builder *b, sqlite3 *db)
{
    const scene *it = &b->scenes[b->scene];
    char *path = own(sqlite3_mprintf("$.\"x-ui\".cards[%s]", it->key)), *json = stands(db, NOW, it->document, path);
    wrap_free(&b->card);
    b->card_says[0] = 0;
    b->card_shows = json && wrap_card(&b->card, db, json, it->document, b->card_says, sizeof b->card_says);
    free(json);
    free(path);
}

static void show_sample(builder *b, sqlite3 *db, const look *l)
{
    if (b->scene < 0) return;
    switch (b->scenes[b->scene].kind) {
    case SCENE_SCREEN:
        b->sample.made_up = b->sample.all_of_it = false;
        explorer_load(&b->sample, db, l);
        break;
    case SCENE_EVENT: show_event(b, db, l); break;
    case SCENE_CARD: show_card(b, db); break;
    default: break;
    }
}

/* ---- what is chosen ---- */

static void free_attributes(builder *b)
{
    for (int i = 0; i < b->count; i++) {
        free(b->attributes[i].value);
        free(b->attributes[i].was);
    }
    memset(b->attributes, 0, sizeof b->attributes);
    b->count = 0;
}

/* The node of a card in the document that came: cards are taken out and put in, so it goes by the card's id. */
static void find_shipped(sqlite3 *db, part *p)
{
    static const char sql[] = "SELECT was.key FROM ui, json_each(ui.shipped, '$.\"x-ui\".cards') AS was "
                              "WHERE ui.id = ?1 AND json_extract(was.value, '$.id') = json_extract(ui.document, ?2 || '.id')";
    const char *const parameters[] = {p->document, p->node};
    char *key;
    snprintf(p->shipped, sizeof p->shipped, "%s", p->node);
    if (strcmp(p->kind, "card")) {
        if (!there(db, SHIPPED, p->document, p->node)) p->shipped[0] = 0;
        return;
    }
    key = ask_text(db, sql, 2, parameters);
    if (key) snprintf(p->shipped, sizeof p->shipped, "$.\"x-ui\".cards[%s]", key);
    else p->shipped[0] = 0;
    free(key);
}

static bool find_part(const builder *b, sqlite3 *db, const char *kind, const char *key, part *p)
{
    static const char property[] = "$.properties.";
    const scene *it = &b->scenes[b->scene];
    char *text;
    memset(p, 0, sizeof *p);
    snprintf(p->kind, sizeof p->kind, "%.15s", kind);
    snprintf(p->key, sizeof p->key, "%s", key);
    snprintf(p->document, sizeof p->document, "%s", it->document);
    snprintf(p->name, sizeof p->name, "%s", it->title);
    if (!strcmp(kind, "field")) {
        const bool carried = !strncmp(key, property, sizeof property - 1);
        const char *name = key + (carried ? sizeof property - 1 : 2);
        char path[300];
        if (it->kind != SCENE_EVENT) return false;
        snprintf(p->node, sizeof p->node, "$");
        if (carried) {
            down(p->node, sizeof p->node, "$defs");
            down(p->node, sizeof p->node, it->key);
        } else snprintf(p->document, sizeof p->document, "event");
        down(p->node, sizeof p->node, "properties");
        down(p->node, sizeof p->node, name);
        snprintf(path, sizeof path, "%s.\"x-ui\".label", p->node);
        text = stands(db, NOW, p->document, path);
        snprintf(p->name, sizeof p->name, "%s", text ? text : name);
        free(text);
        snprintf(path, sizeof path, "%s.type", p->node);
        text = stands(db, NOW, p->document, path);
        snprintf(p->type, sizeof p->type, "%s", text ? text : "");
        free(text);
        if (!there(db, NOW, p->document, p->node)) return false;
        find_shipped(db, p);
        {
            char order[300], *now, *was;
            snprintf(order, sizeof order, "%s.\"x-ui\".order", p->node);
            now = stands(db, NOW, p->document, order);
            was = stands(db, SHIPPED, p->document, order);
            p->moved = !same_text(now, was);
            free(now);
            free(was);
        }
        return true;
    }
    if (it->kind == SCENE_WORLD) {
        /* One of its things, and if nobody has said which, the first */
        const char *const parameters[] = {it->document};
        if (!key[0]) {
            text = ask_text(db, "SELECT thing.key FROM ui, json_each(ui.document, '$.\"x-world\"') AS thing WHERE ui.id = ?1 ORDER BY thing.id LIMIT 1", 1, parameters);
            snprintf(p->key, sizeof p->key, "%s", text ? text : "");
            free(text);
        }
        snprintf(p->type, sizeof p->type, "%.23s", p->key);
        snprintf(p->node, sizeof p->node, "$");
        down(p->node, sizeof p->node, "x-world");
        down(p->node, sizeof p->node, p->key);
        if (!p->key[0] || !there(db, NOW, it->document, p->node)) return false;
        {
            char path[300];
            snprintf(path, sizeof path, "%s.title", p->node);
            text = stands(db, NOW, it->document, path);
        }
        snprintf(p->name, sizeof p->name, "%s", text ? text : p->key);
        free(text);
    } else if (it->kind == SCENE_LOOK || !strcmp(kind, "theme")) {
        snprintf(p->node, sizeof p->node, "$");
        text = stands(db, NOW, it->document, "$.title");
        if (text) snprintf(p->name, sizeof p->name, "%s", text);
        free(text);
    } else if (it->kind == SCENE_EVENT) {
        snprintf(p->node, sizeof p->node, "$");
        down(p->node, sizeof p->node, "$defs");
        down(p->node, sizeof p->node, it->key);
    } else if (it->kind == SCENE_CARD) snprintf(p->node, sizeof p->node, "$.\"x-ui\".cards[%s]", it->key);
    else {
        const char *const parameters[] = {it->key};
        text = ask_text(db, "SELECT s.key FROM ui, json_each(ui.document, '$.\"x-ui\".screens') AS s WHERE ui.id = 'event' AND json_extract(s.value, '$.id') = ?1", 1, parameters);
        snprintf(p->node, sizeof p->node, "$.\"x-ui\".screens[%s]", text ? text : "0");
        free(text);
    }
    find_shipped(db, p);
    return true;
}

/* What the thing's schema in 'x-ui' lets one choose from */
static void read_choices(sqlite3 *db, attribute *t, const char *schema, const char *type, bool has_options)
{
    static const char sql[] =
        "SELECT option.value, coalesce(json_extract(?1, '$.\"x-ui\".optionLabels.\"' || option.value || '\"'), option.value) FROM json_each(?1, '$.enum') AS option "
        "WHERE json_type(?1, '$.\"x-ui\".optionsFor.\"' || ?2 || '\"') IS NULL OR option.value IN (SELECT value FROM json_each(?1, '$.\"x-ui\".optionsFor.\"' || ?2 || '\"'))";
    sqlite3_stmt *st = NULL;
    t->chosen = t->optional && !t->value ? 0 : -1;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, schema, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 2, type, -1, SQLITE_STATIC);
        while (t->choices < CHOICES && sqlite3_step(st) == SQLITE_ROW) {
            const char *it = column(st, 0);
            if (!strcmp(it, "segmented") && !strcmp(t->format, "control") && !has_options) continue;       /* there is nothing to have segments of */
            snprintf(t->choice[t->choices], sizeof *t->choice, "%s", it);
            snprintf(t->says[t->choices], sizeof *t->says, "%s", column(st, 1));
            if (t->value && !strcmp(t->value, it)) t->chosen = t->choices;
            t->choices++;
        }
    }
    sqlite3_finalize(st);
}

static attribute *new_attribute(builder *b, sqlite3 *db, const char *key, const char *at)
{
    attribute *t = &b->attributes[b->count++];
    const part *p = &b->part;
    memset(t, 0, sizeof *t);
    snprintf(t->key, sizeof t->key, "%s", key);
    snprintf(t->path, sizeof t->path, "%s.%s", p->node, at);
    if (p->shipped[0]) snprintf(t->shipped_path, sizeof t->shipped_path, "%s.%s", p->shipped, at);
    t->value = stands(db, NOW, p->document, t->path);
    t->was = stands(db, SHIPPED, p->document, t->shipped_path);
    t->changed = !same_text(t->value, t->was);
    t->chosen = -1;
    return t;
}

static void read_attributes(builder *b, sqlite3 *db)
{
    static const char known[] =
        "SELECT it.key, coalesce(json_extract(it.value, '$.\"x-ui\".at'), '\"' || it.key || '\"'), coalesce(json_extract(it.value, '$.\"x-ui\".label'), it.key), "
        "json_extract(it.value, '$.\"x-ui\".help'), json_extract(it.value, '$.\"x-ui\".control'), json_extract(it.value, '$.\"x-ui\".format'), "
        "json_extract(it.value, '$.type'), json_extract(it.value, '$.\"x-ui\".emptyLabel'), json_extract(it.value, '$.minimum'), "
        "json_extract(it.value, '$.maximum'), json_extract(it.value, '$.\"x-ui\".step'), it.value "
        "FROM ui, json_each(ui.document, '$.\"$defs\".\"' || ?1 || '\".properties') AS it WHERE ui.id = 'x-ui' "
        "AND (json_type(it.value, '$.\"x-ui\".types') IS NULL OR ?2 IN (SELECT value FROM json_each(it.value, '$.\"x-ui\".types'))) ORDER BY " PLACE_OF("it");
    static const char options[] = "SELECT option.value FROM ui, json_each(ui.document, ?2 || '.enum') AS option WHERE ui.id = ?1";
    const part *p = &b->part;
    char own_options[300];
    bool has_options;
    sqlite3_stmt *st = NULL;
    free_attributes(b);
    if (!p->kind[0]) return;
    snprintf(own_options, sizeof own_options, "%s.enum", p->node);
    has_options = !strcmp(p->kind, "field") && there(db, NOW, p->document, own_options);
    if (sqlite3_prepare_v2(db, known, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, p->kind, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 2, p->type, -1, SQLITE_STATIC);
        while (b->count < ATTRIBUTES && sqlite3_step(st) == SQLITE_ROW) {
            attribute *t = new_attribute(b, db, column(st, 0), column(st, 1));
            const char *as = column(st, 4);
            snprintf(t->label, sizeof t->label, "%s", column(st, 2));
            snprintf(t->help, sizeof t->help, "%s", column(st, 3));
            snprintf(t->format, sizeof t->format, "%s", column(st, 5));
            t->control = !strcmp(as, "picker") ? CONTROL_PICKER : !strcmp(as, "segmented") ? CONTROL_SEGMENTED : !strcmp(as, "stepper") ? CONTROL_STEPPER
                         : !strcmp(as, "slider") ? CONTROL_SLIDER : CONTROL_TEXT;
            t->whole = !strcmp(column(st, 6), "integer");
            t->least = sqlite3_column_type(st, 8) == SQLITE_NULL ? -1e9 : sqlite3_column_double(st, 8);
            t->most = sqlite3_column_type(st, 9) == SQLITE_NULL ? 1e9 : sqlite3_column_double(st, 9);
            t->step = sqlite3_column_type(st, 10) == SQLITE_NULL ? 1 : sqlite3_column_double(st, 10);
            if (column(st, 7)[0]) {
                t->optional = true;
                snprintf(t->says[t->choices++], sizeof *t->says, "%s", column(st, 7));
            }
            read_choices(db, t, column(st, 11), p->type, has_options);
        }
    }
    sqlite3_finalize(st);
    if (!has_options || sqlite3_prepare_v2(db, options, -1, &st, NULL) != SQLITE_OK) return;
    /* What the values of an enum are called */
    sqlite3_bind_text(st, 1, p->document, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 2, p->node, -1, SQLITE_STATIC);
    while (b->count < ATTRIBUTES && sqlite3_step(st) == SQLITE_ROW) {
        char at[160] = "\"x-ui\".optionLabels";
        attribute *t;
        down(at, sizeof at, column(st, 0));
        t = new_attribute(b, db, column(st, 0), at);
        snprintf(t->label, sizeof t->label, "%s", column(st, 0));
        snprintf(t->format, sizeof t->format, "option");
        t->control = CONTROL_TEXT;
    }
    sqlite3_finalize(st);
}

/* The part as it stands in the document: its x-ui, or all of a card or a screen. What is long in it is cut short. */
static void read_json(builder *b, sqlite3 *db)
{
    static const char sql[] =
        "SELECT '{' || char(10) || group_concat('  ' || json_quote(key) || ': ' || "
        "  CASE type WHEN 'object' THEN '{\xe2\x80\xa6}' WHEN 'array' THEN '[\xe2\x80\xa6]' WHEN 'true' THEN 'true' WHEN 'false' THEN 'false' WHEN 'null' THEN 'null' "
        "    WHEN 'text' THEN json_quote(CASE WHEN length(atom) > 60 THEN substr(atom, 1, 58) || '\xe2\x80\xa6' ELSE atom END) ELSE atom END, ',' || char(10)) || char(10) || '}' "
        "FROM json_each((SELECT document FROM ui WHERE id = ?1), ?2)";
    const part *p = &b->part;
    const bool whole = !strcmp(p->node, "$") || (strcmp(p->kind, "field") && strcmp(p->kind, "event"));
    char path[300];
    const char *const parameters[] = {p->document, path};
    snprintf(path, sizeof path, "%s%s", p->node, !strcmp(p->kind, "theme") ? ".\"x-ui\".theme" : whole ? "" : ".\"x-ui\"");
    take(&b->json, ask_text(db, sql, 2, parameters));
}

void builder_choose(builder *b, sqlite3 *db, const char *kind, const char *key, const char *which)
{
    static const char *const own_kinds[] = {"", "theme", "thing", "event", "card"};
    const scene *it = b->scene >= 0 ? &b->scenes[b->scene] : NULL;
    part p;
    if (!it) return;
    if (!kind[0]) kind = it->kind == SCENE_SCREEN ? it->key : own_kinds[it->kind];
    if (!find_part(b, db, kind, key ? key : "", &p)) return;
    b->part = p;
    read_attributes(b, db);
    read_json(b, db);
    b->attribute = 0;
    for (int i = 0; which && i < b->count; i++)
        if (!strcmp(b->attributes[i].key, which)) b->attribute = i;
}

const attribute *builder_attribute(const builder *b) { return b->attribute < b->count ? &b->attributes[b->attribute] : NULL; }

const attribute *builder_has(const builder *b, const char *key)
{
    for (int i = 0; i < b->count; i++)
        if (!strcmp(b->attributes[i].key, key)) return &b->attributes[i];
    return NULL;
}

bool builder_changed(const builder *b)
{
    bool changed = b->part.moved;
    for (int i = 0; i < b->count; i++) changed = changed || b->attributes[i].changed;
    return changed && b->part.shipped[0];
}

bool builder_colour(const char *written, char colour[8])
{
    const char *s = written + (written[0] == '#');
    const size_t n = strlen(s);
    if ((n != 3 && n != 6) || strspn(s, "0123456789abcdefABCDEF") != n) return false;
    colour[0] = '#';
    for (int i = 0; i < 6; i++) colour[i + 1] = (char)toupper((unsigned char)s[n == 3 ? i / 2 : i]);
    colour[7] = 0;
    return true;
}

void builder_show(builder *b, sqlite3 *db, const look *l, int which, int64_t event)
{
    if (which < 0 || which >= b->n) return;
    b->scene = which;
    explorer_free(&b->sample);
    b->sample.made_up = false;
    if (event && b->scenes[which].kind == SCENE_EVENT) explorer_one(&b->sample, event, b->scenes[which].document);
    show_sample(b, db, l);
    builder_choose(b, db, "", NULL, NULL);
}

void builder_load(builder *b, sqlite3 *db, const look *l)
{
    const bool before = b->n > 0 && b->scene >= 0;
    const scene was = before ? b->scenes[b->scene] : (scene){SCENE_LOOK, "adalove", "", "", false};
    const part p = b->part;
    char key[64] = "";
    int at;
    if (before && builder_attribute(b)) snprintf(key, sizeof key, "%s", builder_attribute(b)->key);
    if (!before || !b->trying) load_scenes(b, db);                 /* they take a while, and what is tried changes from letter to letter */
    at = builder_find(b, was.kind, was.document, was.key);
    if (at < 0) {
        /* A card has gone, or the event is no longer in the document. */
        at = builder_find(b, SCENE_LOOK, was.document, "");
        if (at < 0 && b->n) at = 0;
        b->scene = at;
        builder_show(b, db, l, at, 0);
        return;
    }
    b->scene = at;
    show_sample(b, db, l);
    if (!before) builder_choose(b, db, "", NULL, NULL);
    else {
        builder_choose(b, db, p.kind, p.key, key);
        if (strcmp(b->part.node, p.node)) builder_choose(b, db, "", NULL, NULL);
    }
}

static void free_step(step *s)
{
    free(s->before);
    free(s->after);
    free(s->sql);
}

void builder_free(builder *b, sqlite3 *db)
{
    if (db && b->trying) builder_stop(b, db);
    if (db) sqlite3_exec(db, "DROP TABLE IF EXISTS temp.trial; DROP TABLE IF EXISTS temp.made_up", NULL, NULL, NULL);
    free_attributes(b);
    explorer_free(&b->sample);
    wrap_free(&b->card);
    for (int i = 0; i < b->known; i++) free_step(&b->steps[i]);
    free(b->scenes);
    free(b->json);
    free(b->expression);
    free(b->tried);
    memset(b, 0, sizeof *b);
    b->scene = -1;
}

/* ---- trying ---- */

static bool is_number(const char *s)
{
    char *end;
    strtod(s, &end);
    return *s && !*end && !strpbrk(s, "xXnN");
}

static void write_statement(builder *b, const char *document, char *expression)
{
    take(&b->expression, expression);
    take(&b->tried, own(sqlite3_mprintf("UPDATE ui SET document = %s WHERE id = %Q", expression, document)));
}

void builder_try(builder *b, sqlite3 *db, const char *value)
{
    const attribute *t = builder_attribute(b);
    char *sql;
    if (!t || (t->whole && value && value[0] && !is_number(value))) return;
    b->error[0] = 0;
    write_statement(b, b->part.document, own(!value || !value[0] ? sqlite3_mprintf("json_remove(document, %Q)", t->path)
                                             : t->whole ? sqlite3_mprintf("json_set(document, %Q, %s)", t->path, value)
                                                        : sqlite3_mprintf("json_set(document, %Q, %Q)", t->path, value)));
    if (!b->trying) sqlite3_exec(db, "CREATE TEMP TABLE IF NOT EXISTS trial (id TEXT PRIMARY KEY, document TEXT NOT NULL)", NULL, NULL, NULL);
    sql = own(sqlite3_mprintf("INSERT OR REPLACE INTO temp.trial SELECT id, %s FROM main.ui WHERE id = %Q", b->expression, b->part.document));
    sqlite3_exec(db, sql, NULL, NULL, NULL);
    free(sql);
    if (!b->trying)
        sqlite3_exec(db, "CREATE TEMP VIEW ui AS SELECT id, coalesce((SELECT trial.document FROM temp.trial WHERE trial.id = kept.id), document) AS document, shipped "
                         "FROM main.ui AS kept", NULL, NULL, NULL);
    b->trying = true;
}

void builder_stop(builder *b, sqlite3 *db)
{
    take(&b->tried, NULL);
    if (!b->trying) return;
    sqlite3_exec(db, "DROP VIEW IF EXISTS temp.ui; DELETE FROM temp.trial", NULL, NULL, NULL);
    b->trying = false;
}

/* ---- changing ---- */

static void remember(builder *b, const char *document, char *before, char *after, char *sql)
{
    step *s;
    while (b->known > b->done) free_step(&b->steps[--b->known]);
    if (b->done == UNDONE) {
        free_step(&b->steps[0]);
        memmove(b->steps, b->steps + 1, (UNDONE - 1) * sizeof *b->steps);
        b->done--;
    }
    s = &b->steps[b->done];
    memset(s, 0, sizeof *s);
    snprintf(s->document, sizeof s->document, "%s", document);
    s->before = before;
    s->after = after;
    s->sql = sql;
    if (b->scene >= 0) s->scene = b->scenes[b->scene];
    else {
        /* A card from the Engine, before there has been a scene */
        s->scene.kind = SCENE_LOOK;
        snprintf(s->scene.document, sizeof s->scene.document, "%s", document);
    }
    snprintf(s->kind, sizeof s->kind, "%s", b->part.kind);
    snprintf(s->key, sizeof s->key, "%s", b->part.key);
    snprintf(s->attribute, sizeof s->attribute, "%s", builder_attribute(b) ? builder_attribute(b)->key : "");
    b->known = ++b->done;
    b->sql = sql;
}

/* Of two sets of documents, those of the first that are different in the second */
static char *different(sqlite3 *db, const char *these, const char *others)
{
    static const char sql[] = "SELECT json_group_object(key, value) FROM json_each(?1) AS it WHERE value IS NOT (SELECT value FROM json_each(?2) AS other WHERE other.key = it.key)";
    const char *const parameters[] = {these, others};
    return ask_text(db, sql, 2, parameters);
}

/* What the statement says is done, in the way of the Engine, which may change the documents and nothing else. NULL is for all of them. */
static bool change(builder *b, sqlite3 *db, const char *document)
{
    const char *const whole = document ? "SELECT document FROM main.ui WHERE id = ?1" : "SELECT json_group_object(id, document) FROM main.ui";
    const char *const parameters[] = {document};
    char *before, *after, *sql, *statement = b->tried;
    answer it;
    b->tried = NULL;
    builder_stop(b, db);
    memset(&it, 0, sizeof it);
    b->error[0] = 0;
    before = ask_text(db, whole, document != NULL, parameters);
    ask(db, statement, &it);
    if (!it.good) {
        snprintf(b->error, sizeof b->error, "%s", it.error);
        free(before);
        free(statement);
        answer_free(&it);
        return false;
    }
    answer_free(&it);
    /* If it says the same again as the one that came, it is that one, and will follow the program when that has another. */
    sql = own(sqlite3_mprintf("UPDATE main.ui SET document = shipped WHERE id = coalesce(%Q, id) AND document <> shipped AND json(document) = json(shipped)", document));
    sqlite3_exec(db, sql, NULL, NULL, NULL);
    free(sql);
    after = ask_text(db, whole, document != NULL, parameters);
    if (!before || !after || !strcmp(before, after)) {
        free(before);
        free(after);
        free(statement);
        return false;
    }
    if (!document) {
        char *was = different(db, before, after), *is = different(db, after, before);
        take(&before, was);
        take(&after, is);
    }
    remember(b, document ? document : "", before, after, statement);
    return true;
}

bool builder_keep(builder *b, sqlite3 *db)
{
    const attribute *t = builder_attribute(b);
    char *is, *was, *statement;
    bool same;
    if (!b->trying || !t) return false;
    is = stands(db, NOW, b->part.document, t->path);               /* what is tried */
    statement = b->tried;
    b->tried = NULL;
    builder_stop(b, db);
    was = stands(db, NOW, b->part.document, t->path);
    same = same_text(is, was);
    free(is);
    free(was);
    if (same) {
        free(statement);
        return false;
    }
    b->tried = statement;
    return change(b, db, b->part.document);
}

bool builder_put_back(builder *b, sqlite3 *db, const char *only)
{
    char *set, *removed;
    bool any = false;
    const bool all = !only;
    if (!b->part.shipped[0]) return false;
    set = copy_of("json_set(document");
    removed = copy_of("");
    for (int i = 0; i < b->count; i++) {
        const attribute *t = &b->attributes[i];
        if (!t->changed || !(all || (only && !strcmp(only, t->key)))) continue;
        if (t->was) take(&set, own(sqlite3_mprintf("%s, %Q, json_extract(shipped, %Q)", set, t->path, t->shipped_path)));
        else take(&removed, own(sqlite3_mprintf("%s, %Q", removed, t->path)));
        any = true;
    }
    if (all && b->part.moved) {
        char order[300];
        snprintf(order, sizeof order, "%s.\"x-ui\".order", b->part.shipped);
        if (there(db, SHIPPED, b->part.document, order)) take(&set, own(sqlite3_mprintf("%s, %Q, json_extract(shipped, %Q)", set, order, order)));
        else take(&removed, own(sqlite3_mprintf("%s, %Q", removed, order)));
        any = true;
    }
    if (any) {
        const bool sets = strcmp(set, "json_set(document") != 0;
        take(&set, own(sqlite3_mprintf("%s)", sets ? set : "(document")));
        if (!sets) take(&set, copy_of("document"));
        if (removed[0]) take(&set, own(sqlite3_mprintf("json_remove(%s%s)", set, removed)));
        write_statement(b, b->part.document, copy_of(set));
        any = change(b, db, b->part.document);
    }
    free(set);
    free(removed);
    return any;
}

bool builder_move(builder *b, sqlite3 *db, const char *before)
{
    static const char sql[] = "SELECT p.key, " PLACE_OF("p") " AS place FROM ui, json_each(ui.document, ?2) AS p WHERE ui.id = ?1 ORDER BY place";
    char among[240], names[64][64], *cut;
    double places[64], to;
    int n = 0, from = -1, at = -1;
    const char *mine;
    sqlite3_stmt *st = NULL;
    if (strcmp(b->part.kind, "field")) return false;
    snprintf(among, sizeof among, "%s", b->part.node);
    cut = strstr(among, ".properties");
    if (!cut) return false;
    cut[strlen(".properties")] = 0;
    mine = strrchr(b->part.key, '.') + 1;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, b->part.document, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 2, among, -1, SQLITE_STATIC);
        while (n < 64 && sqlite3_step(st) == SQLITE_ROW) {
            snprintf(names[n], sizeof *names, "%s", column(st, 0));
            places[n] = sqlite3_column_double(st, 1);
            if (!strcmp(names[n], mine)) from = n;
            if (before && !strcmp(names[n], before)) at = n;
            n++;
        }
    }
    sqlite3_finalize(st);
    if (from < 0 || (before && at < 0)) return false;
    if (!before) at = n;
    if (at == from || at == from + 1) return false;                /* it is there already */
    if (at == 0) to = places[0] - 1;
    else if (at == n) to = places[n - 1] + 1;
    else to = (places[at - 1] + places[at]) / 2;
    write_statement(b, b->part.document, own(sqlite3_mprintf("json_set(document, '%q.\"x-ui\".order', %.12g)", b->part.node, to)));
    return change(b, db, b->part.document);
}

bool builder_add_card(builder *b, sqlite3 *db, const char *document, const char *title, const char *sql)
{
    static const char next[] = "SELECT 'card' || (1 + coalesce(max(CAST(substr(json_extract(c.value, '$.id'), 5) AS INTEGER)), 0)) "
                               "FROM ui, json_each(ui.document, '$.\"x-ui\".cards') AS c WHERE ui.id = ?1 AND json_extract(c.value, '$.id') GLOB 'card[0-9]*'";
    const char *const parameters[] = {document};
    static const char events[] = "SELECT event AS \"Event\", count(*) AS \"Count\"\nFROM analytics WHERE game = %Q\nGROUP BY event ORDER BY count(*) DESC, event LIMIT 10";
    char *id = ask_text(db, next, 1, parameters), *question = sql ? copy_of(sql) : own(sqlite3_mprintf(events, document)), *object;
    bool good;
    object = own(sqlite3_mprintf("json_object('id', %Q, 'title', %Q, 'presentation', 'table', 'sql', %Q)", id ? id : "card1", title ? title : LOCAL(BUILDER_NEW_TITLE), question));
    write_statement(b, document, own(there(db, NOW, document, "$.\"x-ui\".cards") ? sqlite3_mprintf("json_insert(document, '$.\"x-ui\".cards[#]', %s)", object)
                                                                                      : sqlite3_mprintf("json_set(document, '$.\"x-ui\".cards', json_array(%s))", object)));
    good = change(b, db, document);
    if (good) b->steps[b->done - 1].list = true;
    free(id);
    free(question);
    free(object);
    return good;
}

bool builder_drop_card(builder *b, sqlite3 *db)
{
    if (strcmp(b->part.kind, "card")) return false;
    write_statement(b, b->part.document, own(sqlite3_mprintf("json_remove(document, %Q)", b->part.node)));
    if (!change(b, db, b->part.document)) return false;
    return b->steps[b->done - 1].list = true;
}

bool builder_put_all_back(builder *b, sqlite3 *db, const char *document)
{
    if (b->scene < 0) return false;
    write_statement(b, document, copy_of("shipped"));
    return change(b, db, document);
}

bool builder_restore(builder *b, sqlite3 *db, const char *from, const char *to)
{
    step *s;
    take(&b->tried, own(sqlite3_mprintf("UPDATE ui SET document = coalesce(checkpoint(%Q, id), shipped)", to)));
    if (!change(b, db, NULL)) return false;
    s = &b->steps[b->done - 1];
    snprintf(s->from, sizeof s->from, "%s", from);
    snprintf(s->to, sizeof s->to, "%s", to);
    return true;
}

/* If somebody else has changed it since, theirs stays, and there is no way back past it. Of several documents that goes for all of them if it
 * goes for one. */
static bool replace(builder *b, sqlite3 *db, const char *document, const char *from, const char *to)
{
    static const char several[] =
        "UPDATE main.ui SET document = (SELECT value FROM json_each(?1) AS it WHERE it.key = ui.id) WHERE id IN (SELECT key FROM json_each(?1)) "
        "AND NOT EXISTS (SELECT 1 FROM json_each(?3) AS was WHERE was.value IS NOT (SELECT now.document FROM main.ui AS now WHERE now.id = was.key))";
    sqlite3_stmt *st = NULL;
    bool good = false;
    if (sqlite3_prepare_v2(db, document[0] ? "UPDATE main.ui SET document = ?1 WHERE id = ?2 AND document = ?3" : several, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, to, -1, SQLITE_STATIC);
        if (document[0]) sqlite3_bind_text(st, 2, document, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 3, from, -1, SQLITE_STATIC);
        good = sqlite3_step(st) == SQLITE_DONE && sqlite3_changes(db) > 0;
    }
    sqlite3_finalize(st);
    b->error[0] = 0;
    if (!good) snprintf(b->error, sizeof b->error, "%s", LOCAL(BUILDER_CHANGED_SINCE));
    return good;
}

const step *builder_undo(builder *b, sqlite3 *db)
{
    const step *s;
    builder_stop(b, db);
    if (!b->done) return NULL;
    s = &b->steps[b->done - 1];
    if (!replace(b, db, s->document, s->after, s->before)) return NULL;
    b->done--;
    b->sql = b->done ? s[-1].sql : NULL;
    return s;
}

const step *builder_redo(builder *b, sqlite3 *db)
{
    const step *s;
    builder_stop(b, db);
    if (b->done == b->known) return NULL;
    s = &b->steps[b->done];
    if (!replace(b, db, s->document, s->before, s->after)) return NULL;
    b->done++;
    b->sql = s->sql;
    return s;
}

/* ---- what can be filled in ---- */

void builder_suggest(const builder *b, sqlite3 *db, const char *text, int cursor, suggestions *out)
{
    const attribute *t = builder_attribute(b);
    char names[ASK_COLUMNS][64], half[64] = "";
    int n = 0;
    memset(out, 0, sizeof *out);
    out->from = cursor;
    if (!t || strcmp(t->format, "template") || b->scene < 0) return;
    /* A name that is half written: from its brace on */
    for (int i = cursor; i > 0 && cursor - i < 60 && (isalnum((unsigned char)text[i - 1]) || text[i - 1] == '_' || text[i - 1] == '{'); i--)
        if (text[i - 1] == '{') {
            snprintf(half, sizeof half, "%.*s", cursor - i, text + i);
            out->from = i - 1;
            break;
        }
    if (b->scenes[b->scene].kind == SCENE_EVENT) {
        const entry *it = b->sample.n ? &b->sample.list[0] : NULL;
        for (int i = 0; it && i < it->n && n < ASK_COLUMNS; i++)
            if (it->leaves[i].depth) snprintf(names[n++], sizeof *names, "%s", it->leaves[i].place.path + strlen("$.properties."));
    } else {
        sqlite3_stmt *st = NULL;
        if (b->card.sql && sqlite3_prepare_v2(db, b->card.sql, -1, &st, NULL) == SQLITE_OK)
            for (int i = 0; i < sqlite3_column_count(st) && n < ASK_COLUMNS; i++) snprintf(names[n++], sizeof *names, "%s", sqlite3_column_name(st, i));
        sqlite3_finalize(st);
    }
    for (int round = 0; round < (b->scenes[b->scene].kind == SCENE_CARD ? 2 : 1); round++)
        for (int i = 0; i < n && out->n < SUGGESTIONS; i++) {
            suggestion *s = &out->list[out->n];
            if (strncmp(names[i], half, strlen(half))) continue;
            snprintf(s->shown, sizeof s->shown, round ? "{%.40s?one|many}" : "{%.60s}", names[i]);
            memcpy(s->text, s->shown, sizeof s->shown);
            s->kind = WORD_NAME;
            out->n++;
        }
}
