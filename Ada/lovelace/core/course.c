/*
 * Ada's Notes (see course.h).
 */
#include "course.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "local.h"
#include "look.h"
#include "store.h"

/* ---- templates ---- */

typedef struct { char *s; size_t n, cap; } text;

static void put(text *t, const char *s, size_t n)
{
    if (t->n + n + 1 > t->cap) {
        t->cap = (t->cap + n + 32) * 2;
        t->s = realloc(t->s, t->cap);
        if (!t->s) abort();
    }
    memcpy(t->s + t->n, s, n);
    t->n += n;
    t->s[t->n] = 0;
}

/* Where the bracket that opens at s closes; NULL if it doesn't. */
static const char *closing(const char *s)
{
    int depth = 0;
    for (; *s; s++) {
        depth += *s == '{' ? 1 : *s == '}' ? -1 : 0;
        if (!depth) return s;
    }
    return NULL;
}

static void fill_part(text *out, const char *s, const char *end, int n, const char *const *names, const char *const *values, int depth)
{
    while (s < end) {
        const char *close = *s == '{' && depth < 8 ? closing(s) : NULL, *value = NULL, *question;
        size_t name;
        if (!close || close >= end) {
            put(out, s++, 1);
            continue;
        }
        name = strcspn(s + 1, "?{}");
        for (int i = 0; i < n; i++)
            if (strlen(names[i]) == name && !strncmp(names[i], s + 1, name)) value = values[i];
        question = s + 1 + name;
        if (!value) put(out, s, (size_t)(close + 1 - s));
        else if (*question != '?') put(out, value, strlen(value));
        else {
            /* The bar that is not in a bracket of its own parts the two. */
            const char *bar = question + 1;
            while (bar < close && *bar != '|') bar = *bar == '{' && closing(bar) ? closing(bar) + 1 : bar + 1;
            if (!strcmp(value, "1") || !strcmp(value, "1.0")) fill_part(out, question + 1, bar < close ? bar : close, n, names, values, depth + 1);
            else if (bar < close) fill_part(out, bar + 1, close, n, names, values, depth + 1);
        }
        s = close + 1;
    }
}

char *fill(const char *template, int n, const char *const *names, const char *const *values)
{
    text out = {NULL, 0, 0};
    put(&out, "", 0);
    fill_part(&out, template, template + strlen(template), n, names, values, 0);
    return out.s;
}

/* ---- the notes ---- */

#define LINES(value, path) \
    "(SELECT group_concat(line.value, char(10)) FROM json_each(" value ", " path ") AS line)"

static char *kept(sqlite3_stmt *st, int i)
{
    const char *s = (const char *)sqlite3_column_text(st, i);
    return s ? copy_of(s) : NULL;
}

static void load_questions(note *n, sqlite3 *db, const char *json)
{
    static const char sql[] =
        "SELECT json_extract(it.value, '$.asks'), " LINES("it.value", "'$.with'") ", " LINES("it.value", "'$.answer'") ", " LINES("it.value", "'$.check'") ", "
        "json_extract(it.value, '$.then'), json_extract(it.value, '$.order'), json_extract(it.value, '$.written'), "
        "json_extract(it.value, '$.hints[0]'), json_extract(it.value, '$.hints[1]'), json_extract(it.value, '$.hints[2]'), json_extract(it.value, '$.hints[3]'), "
        LINES("it.value", "'$.scene'") ", " LINES("it.value", "'$.meanwhile'") ", " LINES("it.value", "'$.look'") ", " LINES("it.value", "'$.show'") ", "
        "json_extract(it.value, '$.returns'), "
        "json_extract(it.value, '$.but[0].if'), json_extract(it.value, '$.but[0].says'), json_extract(it.value, '$.but[1].if'), json_extract(it.value, '$.but[1].says'), "
        "json_extract(it.value, '$.but[2].if'), json_extract(it.value, '$.but[2].says') "
        "FROM json_each(?1) AS it";
    enum { FIRST = 7 + HINTS };
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, json, -1, SQLITE_TRANSIENT);
        while (n->n < QUESTIONS && sqlite3_step(st) == SQLITE_ROW) {
            question *q = &n->questions[n->n++];
            q->asks = kept(st, 0);
            q->with = kept(st, 1);
            q->answer = kept(st, 2);
            q->check = kept(st, 3);
            q->then = kept(st, 4);
            q->order = sqlite3_column_int(st, 5);
            q->written = sqlite3_column_int(st, 6) != 0;
            for (int i = 0; i < HINTS; i++)
                if (sqlite3_column_type(st, 7 + i) != SQLITE_NULL) q->hint[q->hints++] = kept(st, 7 + i);
            q->scene = kept(st, FIRST);
            q->meanwhile = kept(st, FIRST + 1);
            q->look = kept(st, FIRST + 2);
            q->show = kept(st, FIRST + 3);
            q->returns = sqlite3_column_int(st, FIRST + 4) != 0;
            for (int i = 0; i < BUTS && sqlite3_column_type(st, FIRST + 5 + i * 2) != SQLITE_NULL; i++, q->buts++) {
                q->but[i].is_so = kept(st, FIRST + 5 + i * 2);
                q->but[i].says = kept(st, FIRST + 6 + i * 2);
            }
        }
    }
    sqlite3_finalize(st);
}

/* A log with something of everything: for each kind of event a few rows, with ticks on both sides of what the Notes
 * ask for and on it, and with values that repeat, of those that its document allows. Another game has the same events, and
 * one has never been played. The tables that the game has brought have some rows more or less. */
static eventlog *make_up(sqlite3 *db, store_bring brings)
{
    static const char sql[] =
        "INSERT INTO game (name, title, says) VALUES ('another', 'Another game', ''), ('unplayed', 'A game that nobody has played', '');"
        "INSERT INTO kind (game, event, title, story) SELECT 'another', event, title, story FROM kind GROUP BY event;"
        "INSERT INTO session (game, started_at, ended_at, ticks) "
        "  SELECT name, 1700000000 + place * 5000.5, 1700004000 + place * 5000.5, (place * 7919 + 131) % 9973 "
        "  FROM (SELECT name, n, row_number() OVER (ORDER BY n, name) AS place FROM game, (SELECT 1 AS n UNION SELECT 2 UNION SELECT 3 UNION SELECT 4) "
        "        WHERE name <> 'unplayed' AND n <= 1 + length(name) % 4);"
        "INSERT INTO analytics (occurred_at, event, properties, game, session, tick) "
        "WITH RECURSIVE many (n) AS (SELECT 1 UNION ALL SELECT n + 1 FROM many WHERE n < 6), "
        "  allowed AS MATERIALIZED (SELECT field.*, "
        "    json_extract(document, '$.\"$defs\".\"' || event || '\".properties.\"' || name || '\".minimum') AS least, "
        "    json_extract(document, '$.\"$defs\".\"' || event || '\".properties.\"' || name || '\".maximum') AS most, "
        "    coalesce(json_extract(document, '$.\"$defs\".\"' || event || '\".properties.\"' || name || '\".enum'), "
        "             json_extract(document, '$.\"$defs\".\"' || event || '\".properties.\"' || name || '\".examples')) AS choice "
        "    FROM field JOIN ui ON ui.id = field.game), "
        "  carried AS (SELECT kind.game, kind.event, many.n, "
        "    (SELECT coalesce(json_group_object(name, CASE type "
        "        WHEN 'integer' THEN coalesce(least, 0) + (many.n * 37 + length(name) * 11 + length(kind.event)) % coalesce(most - coalesce(least, 0) + 1, 23) "
        "        WHEN 'number' THEN ((many.n * 53 + length(name) * 7) % 29) / 4.0 "
        "        WHEN 'boolean' THEN many.n % 2 "
        "        ELSE coalesce(json_extract(choice, '$[' || ((many.n * 5 + length(name)) % json_array_length(choice)) || ']'), "
        "                      substr('abcdefg', 1 + (many.n * 5 + length(name)) % 7, 1)) END), '{}') "
        "     FROM allowed WHERE allowed.event = kind.event AND allowed.game = "
        "        CASE kind.game WHEN 'another' THEN (SELECT min(first.game) FROM field AS first WHERE first.event = kind.event) ELSE kind.game END) AS properties, "
        "    (unicode(kind.event) * 31 + length(kind.event) * 101 + length(kind.game) * 7 + many.n * 7919) % 9973 AS mixed "
        "  FROM kind JOIN many ON many.n <= 1 + (length(kind.event) * 7 + unicode(substr(kind.event, -1)) + length(kind.game)) % 6) "
        "SELECT 1700000000 + 3.25 * row_number() OVER (ORDER BY mixed, event, n), event, properties, carried.game, "
        "  (SELECT min(id) FROM session WHERE session.game = carried.game), "
        "  CASE mixed % 9 WHEN 0 THEN 600 WHEN 1 THEN 599 WHEN 2 THEN 60 WHEN 3 THEN 59 WHEN 4 THEN 0 WHEN 5 THEN 3600 WHEN 6 THEN 3599 WHEN 7 THEN mixed ELSE 3600 + mixed END "
        "FROM carried ORDER BY mixed, event, n;";
    eventlog *log = eventlog_open(NULL, NULL, 0);
    sqlite3 *other = eventlog_sqlite(log);
    sqlite3_stmt *st = NULL;
    if (!log) return NULL;
    if (sqlite3_prepare_v2(db, "SELECT id, shipped FROM ui", -1, &st, NULL) == SQLITE_OK)
        while (sqlite3_step(st) == SQLITE_ROW)
            eventlog_describe(log, (const char *)sqlite3_column_text(st, 0), (const char *)sqlite3_column_text(st, 1));
    sqlite3_finalize(st);
    if (!store_copy(db, other) || !store_vary(other) || sqlite3_exec(other, sql, NULL, NULL, NULL) != SQLITE_OK) fprintf(stderr, "Ada's other log: %s\n", sqlite3_errmsg(other));
    if (brings) brings(other, true, NULL);
    return log;
}

bool course_open(course *c, sqlite3 *db, const char *json, store_bring brings, const char *const *writes)
{
    static const char sql[] =
        "SELECT json_extract(it.value, '$.id'), json_extract(it.value, '$.title'), " LINES("it.value", "'$.example'") ", json_extract(it.value, '$.questions'), "
        "json_extract(it.value, '$.says[0]'), json_extract(it.value, '$.says[1]'), json_extract(it.value, '$.says[2]'), json_extract(it.value, '$.says[3]'), "
        "json_extract(it.value, '$.says[4]'), json_extract(it.value, '$.says[5]'), coalesce(json_extract(it.value, '$.look'), ''), "
        "json_extract(it.value, '$.quote.words'), json_extract(it.value, '$.quote.from') FROM json_each(?1) AS it";
    sqlite3_stmt *st = NULL;
    memset(c, 0, sizeof *c);
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, json, -1, SQLITE_STATIC);
        while (c->n < NOTES && sqlite3_step(st) == SQLITE_ROW) {
            note *n = &c->notes[c->n++];
            char *questions = kept(st, 3);
            snprintf(n->id, sizeof n->id, "%s", (const char *)sqlite3_column_text(st, 0));
            snprintf(n->title, sizeof n->title, "%s", (const char *)sqlite3_column_text(st, 1));
            snprintf(n->look, sizeof n->look, "%s", (const char *)sqlite3_column_text(st, 4 + PARAGRAPHS));
            n->example = kept(st, 2);
            n->quote = kept(st, 5 + PARAGRAPHS);
            n->quote_from = kept(st, 6 + PARAGRAPHS);
            for (int i = 0; i < PARAGRAPHS; i++)
                if (sqlite3_column_type(st, 4 + i) != SQLITE_NULL) n->says[n->paragraphs++] = kept(st, 4 + i);
            if (questions) load_questions(n, db, questions);
            free(questions);
        }
    } else fprintf(stderr, "Ada's Notes: %s\n", sqlite3_errmsg(db));
    sqlite3_finalize(st);
    c->writes = writes;
    c->made_up = make_up(db, brings);
    c->brought = brings != NULL;
    return c->n > 0;
}

void course_close(course *c)
{
    for (int i = 0; i < c->n; i++) {
        note *n = &c->notes[i];
        for (int k = 0; k < n->paragraphs; k++) free(n->says[k]);
        free(n->example);
        free(n->quote);
        free(n->quote_from);
        for (int k = 0; k < n->n; k++) {
            question *q = &n->questions[k];
            free(q->asks);
            free(q->with);
            free(q->answer);
            free(q->check);
            free(q->then);
            for (int h = 0; h < q->hints; h++) free(q->hint[h]);
            free(q->scene);
            free(q->meanwhile);
            free(q->look);
            free(q->show);
            for (int b = 0; b < q->buts; b++) {
                free(q->but[b].is_so);
                free(q->but[b].says);
            }
        }
    }
    eventlog_close(c->made_up);
    memset(c, 0, sizeof *c);
}

/* ---- a question ---- */

void question_free(asked *a)
{
    free(a->asks);
    free(a->answer);
    for (int i = 0; i < a->hints; i++) free(a->hint[i]);
    memset(a, 0, sizeof *a);
}

/* As it is before anybody has changed something, and then what somebody else does. That is the program's own SQL, so it is no answer. */
static void set_scene(const question *q, sqlite3 *db, bool meanwhile)
{
    if (sqlite3_exec(db, q->scene, NULL, NULL, NULL) != SQLITE_OK || (meanwhile && q->meanwhile && sqlite3_exec(db, q->meanwhile, NULL, NULL, NULL) != SQLITE_OK))
        fprintf(stderr, "A scene: %s\n", sqlite3_errmsg(db));
}

void question_ask(const question *q, sqlite3 *db, asked *a)
{
    const char *names[ASK_COLUMNS], *values[ASK_COLUMNS];
    answer found;
    int n = 0;
    memset(&found, 0, sizeof found);
    question_free(a);
    if (q->scene) set_scene(q, db, false);
    if (q->with) {
        ask(db, q->with, &found);
        for (; n < found.rows.columns && found.rows.rows; n++) {
            names[n] = found.rows.names[n];
            values[n] = table_at(&found.rows, 0, n)->text;
        }
    }
    a->asks = fill(q->asks, n, names, values);
    a->answer = fill(q->answer, n, names, values);
    for (int i = 0; i < q->hints; i++) a->hint[a->hints++] = fill(q->hint[i], n, names, values);
    answer_free(&found);
}

typedef struct { const question *q; sqlite3 *db; } setting;

static void before_that(void *context)
{
    const setting *it = context;
    set_scene(it->q, it->db, true);
}

void question_run(const course *c, const question *q, sqlite3 *db, const char *sql, answer *given)
{
    setting here = {q, db};
    const changing what = {c->writes, q->scene ? before_that : NULL, &here};
    ask_to_change(db, sql, &what, given);
    if (given->good && given->update && q->show && !given->rows.columns) {
        answer shown;
        memset(&shown, 0, sizeof shown);
        ask(db, q->show, &shown);
        given->rows = shown.rows;                  /* It had none, so nothing is lost. */
    }
}

/* Where the two are not the same: what it says there, and in the line of which number, if the first column has one */
static void say_what_is_there(const table *here, const table *there, char *says, size_t size)
{
    for (int i = 0; i < here->rows && i < there->rows; i++)
        for (int k = 0; k < here->columns && k < there->columns; k++) {
            const cell *is = table_at(here, i, k), *line = table_at(here, i, 0);
            if (!strcmp(is->text, table_at(there, i, k)->text)) continue;
            if (line->type == CELL_INTEGER && k && is->type == CELL_TEXT) snprintf(says, size, LOCAL(ANSWER_LINE_IS), line->text, is->text);
            else if (line->type == CELL_INTEGER && k) snprintf(says, size, LOCAL(ANSWER_COLUMN_IS), line->text, here->names[k], is->text, table_at(there, i, k)->text);
            else snprintf(says, size, LOCAL(ANSWER_TEXT_IS), is->text);
            return;
        }
}

/* It counts what is there afterwards: the same as after the reference. The scene stays as somebody has left it. */
static bool leaves_the_same(const course *c, const question *q, const asked *a, sqlite3 *db, const char *sql, bool meanwhile, int *changed, char *says, size_t size)
{
    const changing what = {c->writes, NULL, NULL};
    answer wanted, mine, there, here;
    bool right;
    memset(&wanted, 0, sizeof wanted);
    memset(&mine, 0, sizeof mine);
    memset(&there, 0, sizeof there);
    memset(&here, 0, sizeof here);
    set_scene(q, db, meanwhile);
    ask_to_change(db, a->answer, &what, &wanted);
    ask(db, q->look, &there);
    set_scene(q, db, meanwhile);
    ask_to_change(db, sql, &what, &mine);
    ask(db, q->look, &here);
    *changed = mine.changed;
    right = wanted.good && there.good && mine.good && here.good && same(&here.rows, &there.rows, 0, says, size);
    if (!wanted.good || !there.good) snprintf(says, size, LOCAL(ANSWER_STORED), wanted.good ? there.error : wanted.error);
    else if (!mine.good) snprintf(says, size, LOCAL(ANSWER_STOPS), mine.error);
    else if (!right && !mine.changed && wanted.changed) snprintf(says, size, "%s", LOCAL(ANSWER_NO_ROW));
    else if (!right && mine.changed > wanted.changed && wanted.changed && !strcmp(mine.did, "changed"))
        snprintf(says, size, LOCAL_FOR(mine.changed, ANSWER_ROWS_CHANGED), (long long)mine.changed, (long long)wanted.changed);
    else if (!right && here.rows.all == there.rows.all) say_what_is_there(&here.rows, &there.rows, says, size);
    else if (!right) snprintf(says, size, LOCAL_FOR(here.rows.all, ANSWER_ROWS_NOW), (long long)here.rows.all, (long long)there.rows.all);
    else if (q->returns) {
        right = same(&mine.rows, &wanted.rows, q->order, says, size);
        if (!right && !mine.rows.columns) snprintf(says, size, "%s", LOCAL(ANSWER_RETURNING));
    }
    answer_free(&wanted);
    answer_free(&mine);
    answer_free(&there);
    answer_free(&here);
    return right;
}

static bool change_right(const course *c, const question *q, const asked *a, sqlite3 *db, const char *sql, char *says, size_t size)
{
    int changed = 0, alone = 0;
    size_t n;
    if (leaves_the_same(c, q, a, db, sql, true, &changed, says, size)) {
        if (!q->meanwhile) return true;
        /* And if nobody had been there? Whoever changes nothing in any case hasn't answered it. */
        if (leaves_the_same(c, q, a, db, sql, false, &alone, says, size)) return leaves_the_same(c, q, a, db, sql, true, &changed, says, size);
        {
            char detail[400];
            snprintf(detail, sizeof detail, "%s", says);
            snprintf(says, size, LOCAL(ANSWER_ONLY_AFTER), detail);
        }
    } else
        for (int i = 0; i < q->buts; i++)
            if (ask_number(db, q->but[i].is_so, 0)) {
                snprintf(says, size, "%s", q->but[i].says);
                break;
            }
    set_scene(q, db, false);
    n = strlen(says);
    if (changed && n < size) snprintf(says + n, size - n, " %s", LOCAL(ANSWER_RESTORED));
    return false;
}

bool question_right(const course *c, const question *q, const asked *a, sqlite3 *db, const char *sql, const answer *given, char *says, size_t size)
{
    answer wanted, mine;
    bool right;
    char *text;
    char rows[32], columns[32];
    const char *const names[] = {"rows", "columns", "value"};
    const char *values[] = {rows, columns, table_at(&given->rows, 0, 0)->text};
    memset(&wanted, 0, sizeof wanted);
    memset(&mine, 0, sizeof mine);
    if (q->scene) {
        right = given->update && change_right(c, q, a, db, sql, says, size);
        if (!given->update) {
            char command[20];
            snprintf(command, sizeof command, "%.*s", (int)strcspn(q->answer, " "), q->answer);
            snprintf(says, size, LOCAL(ANSWER_ONLY_READS), command);
        }
    } else if (q->check) {
        right = given->update && ask_number(db, q->check, 0) != 0;
        if (!given->update) snprintf(says, size, LOCAL(ANSWER_ONLY_READS), "UPDATE");
        else if (!right) snprintf(says, size, "%s", LOCAL(ANSWER_OTHER_CHANGE));
    } else if (given->update) {
        right = false;
        if (!strcmp(given->table, "ui")) snprintf(says, size, "%s", LOCAL(ANSWER_INTERFACE_CHANGED));
        else snprintf(says, size, LOCAL(ANSWER_TABLE_CHANGED), given->table);
    } else {
        ask(db, a->answer, &wanted);
        right = wanted.good && same(&given->rows, &wanted.rows, q->order, says, size);
        if (!wanted.good) snprintf(says, size, LOCAL(ANSWER_STORED), wanted.error);
        if (right && c->made_up) {
            ask(eventlog_sqlite(c->made_up), a->answer, &wanted);
            ask(eventlog_sqlite(c->made_up), sql, &mine);
            /* What does not run there says nothing against it. */
            if (wanted.good && mine.good && !same(&mine.rows, &wanted.rows, q->order, says, size)) {
                right = false;
                snprintf(says, size, "%s", LOCAL(ANSWER_OTHER_DATA));
            }
        }
    }
    if (right) {
        snprintf(rows, sizeof rows, "%lld", (long long)given->rows.all);
        snprintf(columns, sizeof columns, "%d", given->rows.columns);
        text = fill(q->then ? q->then : LOCAL(ANSWER_CORRECT), 3, names, values);
        snprintf(says, size, "%s", text);
        free(text);
    }
    answer_free(&wanted);
    answer_free(&mine);
    return right;
}
