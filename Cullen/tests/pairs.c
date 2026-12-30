/*
 * Writes down what is asked at Countee Cullen's desk, for SQLite and for Postgres, and what SQLite says to it. postgres.py asks Postgres.
 *
 *     cullen_pairs FOLDER [PAGE]   makes shelf.sqlite, tunes.sqlite, log.sqlite and pairs.json there
 *     cullen_pairs --show [PAGE]   the two beside each other, for whoever wants to read them
 *
 * A PAGE is a file like POTSLOP/MUSIC.md, and every statement on it is asked as well.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ada.h"
#include "cullen.h"
#include "postgres.h"
#include "shelf.h"
#include "tries.h"

#include "adalove_schema.h"
#include "event_schema.h"

enum { MANY = 4000 };                              /* rows, and what has more isn't compared */

/* What is in no lesson, and somebody may write all the same */
static const char *const others[] = {
    "SELECT who, title FROM page WHERE page MATCH 'title : love' ORDER BY bm25(page, 10, 1) LIMIT 3",
    "SELECT title FROM page WHERE title MATCH 'love OR death'",
    "SELECT who, bm25(page, 3, 1) FROM page WHERE page MATCH 'love' LIMIT 1",
    "SELECT text FROM word WHERE word MATCH 'Count\xc3\xa9\x65'",
    "SELECT text FROM word WHERE word MATCH 'NEAR(beauty truth, 3) OR nightingale'",
    "SELECT text FROM word WHERE word MATCH '(sun OR moon) AND NOT_THERE'",
    "SELECT count(*) FROM word WHERE word MATCH '(sun OR moon) AND (sea OR sky)'",
    "SELECT count(*) FROM word WHERE word MATCH 'love NOT (death OR life)'",
    "SELECT count(*) FROM word WHERE word MATCH '\"copper sun\" OR \"scarlet sea\"'",
    "SELECT count(*) FROM word WHERE word MATCH 'night*' AND NOT text LIKE '%Night%'",
    "SELECT count(*) FROM line WHERE text GLOB '*Night*'",
    "SELECT who, group_concat(title, ' and ') FROM shelf WHERE year IS NULL AND title LIKE 'To the %' GROUP BY who",
    "SELECT group_concat(n) FROM line WHERE title = 'Incident' AND who = 'Cullen' AND n < 4",
    "SELECT title, year FROM shelf WHERE who = 'Keats' ORDER BY year, title LIMIT 5",
    "SELECT title, year FROM shelf WHERE who = 'Keats' ORDER BY year DESC, title LIMIT 5, 3",
    "SELECT who, count(*) AS n FROM shelf GROUP BY who HAVING n > 50",
    "SELECT who, count(*) AS n FROM shelf GROUP BY who HAVING n > 50 AND n < 100 ORDER BY n",
    "SELECT title, length(title) AS long FROM shelf WHERE long > 60 ORDER BY long",
    "SELECT lower(who) AS who FROM shelf WHERE who = 'Cullen' LIMIT 1",
    "SELECT title FROM shelf WHERE year IS 1926",
    "SELECT count(*) FROM shelf WHERE year IS NOT 1925",
    "SELECT count(*) FROM shelf WHERE year == 1925",
    "SELECT ifnull(year, 0), count(*) FROM shelf GROUP BY 1 ORDER BY 1",
    "SELECT iif(kind = 'poem', 1, 2) AS k, count(*) FROM shelf GROUP BY k ORDER BY k",
    "SELECT instr(text, 'art') FROM line WHERE title = 'Heritage' AND text LIKE '%heart%'",
    "SELECT max(n, 5), min(n, 5) FROM line WHERE title = 'Yet Do I Marvel' ORDER BY n",
    "SELECT sum(kind = 'poem'), avg(kind = 'poem') > 0.5 FROM shelf",
    "SELECT kind = 'poem' FROM shelf WHERE title = 'Heritage'",
    "SELECT (kind = 'poem') + (year > 1900) FROM shelf WHERE title = 'Heritage'",
    "SELECT offset FROM entry WHERE term = 'copper' ORDER BY doc, offset",
    "SELECT who FROM shelf WHERE title = \"Heritage\"",
    "SELECT [who], `title` FROM shelf WHERE \"year\" = 1922",
    "SELECT json_extract(properties, '$.found') + 1 FROM analytics WHERE event = 'searched' ORDER BY json_extract(properties, '$.found') DESC, id LIMIT 4",
    "SELECT properties ->> '$.words' FROM analytics WHERE event = 'searched' ORDER BY id LIMIT 3",
    "SELECT sum(json_extract(properties, '$.found')) FROM analytics WHERE event = 'searched'",
    "SELECT coalesce(json_extract(properties, '$.found'), 0) FROM analytics WHERE event = 'searched' ORDER BY id LIMIT 3",
    "SELECT 'looked for ' || json_extract(properties, '$.words') FROM analytics WHERE event = 'searched' ORDER BY id LIMIT 3",
    "SELECT who, title, count(*) FROM shelf GROUP BY who",
    "SELECT who, max(lines) FROM shelf",
    "SELECT rowid FROM line WHERE n = 1",
    "SELECT strftime('%Y', 'now')",
    "SELECT count(*) FROM search WHERE found AND NOT id",
    "SELECT count(*) FROM line WHERE n AND indent AND id BETWEEN 1 AND 100 AND 1",
    "INSERT OR IGNORE INTO answer VALUES (1, 2, 'you'), (1, 2, 'Ada')",
    "INSERT OR IGNORE INTO answer VALUES (1, 2, 'you') RETURNING reader;",
    "SELECT sum(found = 0) FILTER (WHERE reader = 'Whaley') FROM search",
    "SELECT who, title, snippet(page, -1, '<', '>', '', 5) FROM page WHERE page MATCH 'nightingale' ORDER BY rank DESC LIMIT 2",
    "SELECT text, rank FROM word WHERE word MATCH 'copper' ORDER BY word.rank",
    "SELECT * FROM word WHERE word MATCH 'copper'",
    "SELECT who, highlight(word, 0, '[', ']') FROM word JOIN line USING (who, title, text) WHERE word MATCH 'copper'",
    "WITH a AS (SELECT who, count(*) AS n FROM shelf GROUP BY who) SELECT who FROM a WHERE n > 50 ORDER BY who",
    "SELECT title FROM shelf WHERE title NOT LIKE '%e%' AND who = 'Blake' -- those without an e\nORDER BY title",
    "EXPLAIN SELECT 1",
    /* The music */
    "SELECT * FROM tune ORDER BY year",
    "SELECT tune, voice, count(*), min(pitch), max(pitch) FROM note GROUP BY tune, voice",
    "SELECT tune, voice, bar, beat FROM melody WHERE steps MATCH '^down1 + down1 + down1 + down1 + down1'",
    "SELECT tune, bar, beat FROM melody WHERE steps MATCH '^down3 + up5 + up5 + up5' AND voice = 'chords'",
    "SELECT tune, count(*) FROM melody WHERE steps MATCH '^up* + up* + down* + down*' GROUP BY tune",
    "SELECT tune, voice, bar FROM melody WHERE melody MATCH 'steps : ^\"up9 down2\"'",
    "SELECT voice, bar, beat FROM melody WHERE names MATCH '^G5 + F5 + G5'",
    "SELECT count(*) FROM melody WHERE names MATCH 'NEAR(G5 Bb4, 3)'",
    "SELECT bar, names FROM melody WHERE voice = 'chords' AND names MATCH '^Bb7 + Eb' ORDER BY bar",
    "SELECT name, count(*) FROM chord WHERE tune = 'Nocturne' GROUP BY name ORDER BY 2 DESC, 1",
    "SELECT degree, count(DISTINCT tune) FROM chord GROUP BY degree HAVING count(DISTINCT tune) = 2",
    "SELECT bar, count(DISTINCT pitch % 12) AS different FROM note WHERE tune = 'Nocturne' GROUP BY bar ORDER BY different DESC, bar LIMIT 5",
};

static sqlite3 *db;
static sqlite3_str *pairs;
static bool showing;
static int count;

/* All that comes back, as JSON, or NULL if that is an error. After an INSERT or an UPDATE without RETURNING there is nothing. */
static char *rows_of(const char *sql)
{
    sqlite3_stmt *st = NULL;
    sqlite3_str *s = sqlite3_str_new(db);
    int rows = 0, status;
    sqlite3_str_appendall(s, "[");
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) status = SQLITE_ERROR;
    else
        while ((status = sqlite3_step(st)) == SQLITE_ROW) {
            if (++rows > MANY) continue;
            sqlite3_str_appendall(s, rows == 1 ? "[" : ", [");
            for (int i = 0; i < sqlite3_column_count(st); i++) {
                const int type = sqlite3_column_type(st, i);
                if (i) sqlite3_str_appendall(s, ", ");
                if (type == SQLITE_NULL) sqlite3_str_appendall(s, "null");
                else if (type == SQLITE_TEXT) {
                    const char *const text[] = {(const char *)sqlite3_column_text(st, i)};
                    char *quoted = ask_text(db, "SELECT json_quote(?1)", 1, text);
                    sqlite3_str_appendall(s, quoted);
                    free(quoted);
                } else sqlite3_str_appendall(s, (const char *)sqlite3_column_text(st, i));
            }
            sqlite3_str_appendall(s, "]");
        }
    sqlite3_finalize(st);
    sqlite3_str_appendall(s, "]");
    if (status == SQLITE_DONE) return rows > MANY ? sqlite3_mprintf("null") : sqlite3_str_finish(s);
    sqlite3_free(sqlite3_str_finish(s));
    return NULL;
}

/* One or more statements, one after the other: for Postgres, and done here as well */
static char *steps_of(const char *sql)
{
    sqlite3_str *s = sqlite3_str_new(db);
    while (sql && *sql) {
        sqlite3_stmt *st = NULL;
        const char *rest = NULL;
        twin t = {0};
        if (sqlite3_prepare_v2(db, sql, -1, &st, &rest) != SQLITE_OK || !st) break;
        {
            char *one = sqlite3_mprintf("%.*s", (int)(rest - sql) - (rest[-1] == ';'), sql);
            twin_of(db, countee_cullen.teaches.indexes, one, &t);
            sqlite3_str_appendf(s, "%s;\n", t.sql ? t.sql : "it can't be written for Postgres");
            twin_free(&t);
            sqlite3_free(one);
        }
        sqlite3_step(st);
        sqlite3_finalize(st);
        sql = rest + strspn(rest, " \n");
    }
    return sqlite3_str_finish(s);
}

static void pair(const char *where, const char *sql, const question *q)
{
    static const char json[] = "SELECT json_object('where', ?1, 'here', ?2, 'there', ?3, 'refused', json(?4), 'before', ?5, 'look', ?6, 'rows', json(?7), 'after', json(?8), 'says', json(?9))";
    twin t = {0};
    char *before = NULL, *look = NULL, *rows, *after = NULL;
    sqlite3_str *says = sqlite3_str_new(db);
    twin_of(db, countee_cullen.teaches.indexes, sql, &t);
    if (showing) {
        printf("%s\n    %s\n", where, sql);
        if (!t.sql) printf("    nothing\n");
        else if (strcmp(t.sql, sql)) {
            printf("  > %s\n    ", t.sql);
            for (int i = 0, at = 0; i < t.others; at = t.other[i].at + t.other[i].n, i++) {
                for (; at < t.other[i].at; at++)
                    if ((t.sql[at] & 0xc0) != 0x80) putchar(' ');
                for (int k = 0; k < t.other[i].n; k++)
                    if ((t.sql[at + k] & 0xc0) != 0x80) putchar('^');
            }
            printf("\n");
        }
        for (int i = 0; i < t.n; i++) printf("    %s\n", t.says[i]);
    }
    sqlite3_exec(db, "SAVEPOINT pair", NULL, NULL, NULL);
    if (q && q->scene) {
        char *scene = steps_of(q->scene), *meanwhile = steps_of(q->meanwhile);
        before = sqlite3_mprintf("%s%s", scene ? scene : "", meanwhile ? meanwhile : "");
        sqlite3_free(scene);
        sqlite3_free(meanwhile);
    }
    rows = rows_of(sql);
    if (q && q->look) {
        after = rows_of(q->look);
        look = steps_of(q->look);
    }
    sqlite3_exec(db, "ROLLBACK TO pair", NULL, NULL, NULL);
    sqlite3_exec(db, "RELEASE pair", NULL, NULL, NULL);
    sqlite3_str_appendall(says, "[");
    for (int i = 0; i < t.n; i++) {
        const char *const text[] = {t.says[i]};
        char *quoted = ask_text(db, "SELECT json_quote(?1)", 1, text);
        sqlite3_str_appendf(says, "%s%s", i ? ", " : "", quoted);
        free(quoted);
    }
    sqlite3_str_appendall(says, "]");
    {
        char *all = sqlite3_str_finish(says), *one;
        const char *const parameters[] = {where, sql, t.sql ? t.sql : "", t.refused ? "true" : "false", before ? before : "", look ? look : "", rows ? rows : "null", after ? after : "null", all};
        one = ask_text(db, json, 9, parameters);
        sqlite3_str_appendf(pairs, "%s%s", count++ ? ",\n" : "[", one ? one : "null");
        free(one);
        sqlite3_free(all);
    }
    sqlite3_free(before);
    sqlite3_free(look);
    sqlite3_free(rows);
    sqlite3_free(after);
    twin_free(&t);
}

/* What the index was asked is in the log, in the words of FTS5. In the log of a shelf in Postgres it would be in its words. */
static void as_there(sqlite3_context *context, int n, sqlite3_value **values)
{
    char to[1500];
    const char *match = (const char *)sqlite3_value_text(values[0]);
    (void)n;
    if (match && twin_match(countee_cullen.teaches.indexes, match, to, sizeof to)) sqlite3_result_text(context, to, -1, SQLITE_TRANSIENT);
}

static bool save(const char *schema, const char *folder, const char *name)
{
    char path[600], *sql;
    bool good;
    snprintf(path, sizeof path, "%s/%s", folder, name);
    remove(path);
    sql = sqlite3_mprintf("VACUUM %s INTO %Q", schema, path);
    good = sqlite3_exec(db, sql, NULL, NULL, NULL) == SQLITE_OK;
    if (!good) printf("%s\n", sqlite3_errmsg(db));
    sqlite3_free(sql);
    if (good && !strcmp(schema, "main")) {
        sqlite3 *copy = NULL;
        good = sqlite3_open(path, &copy) == SQLITE_OK && sqlite3_create_function(copy, "as_there", 1, SQLITE_UTF8, NULL, as_there, NULL, NULL) == SQLITE_OK
               && sqlite3_exec(copy, "UPDATE analytics SET properties = json_set(properties, '$.asked', as_there(json_extract(properties, '$.asked'))) WHERE event = 'searched'", NULL, NULL, NULL) == SQLITE_OK;
        sqlite3_close(copy);
    }
    return good;
}

static bool ask_page(const char *path)
{
    static char page[60000];
    const char *slash = strrchr(path, '/');
    FILE *f = fopen(path, "rb");
    char *s = page, *end;
    if (!f) return false;
    page[fread(page, 1, sizeof page - 1, f)] = 0;
    fclose(f);
    while ((s = strstr(s, "```sql\n")) && (end = strstr(s += 7, "```"))) {
        char *last = end;
        while (last > s && (last[-1] == '\n' || last[-1] == ';')) last--;
        *last = 0;
        pair(slash ? slash + 1 : path, s, NULL);
        s = end + 3;
    }
    return true;
}

int main(int argc, char **argv)
{
    static ada a;
    char where[60];
    eventlog *log = eventlog_open(NULL, NULL, 0);
    FILE *file = NULL;
    showing = argc > 1 && !strcmp(argv[1], "--show");
    if (argc != 2 && argc != 3) {
        fprintf(stderr, "cullen_pairs FOLDER [PAGE], or cullen_pairs --show [PAGE]\n");
        return 2;
    }
    if (!log || !eventlog_describe(log, "event", event_schema) || !eventlog_describe(log, "adalove", adalove_schema) || !countee_cullen.describe(log)
        || !eventlog_begin(log, "cullen") || !ada_open(&a, log, &countee_cullen.teaches, NULL, false)) {
        printf("there is no log: %s\n", log ? eventlog_error(log) : "SQLite can't open one");
        return 1;
    }
    db = a.db;
    pairs = sqlite3_str_new(db);
    if (!showing && (!save("main", argv[1], "log.sqlite") || !save("shelf", argv[1], "shelf.sqlite") || !save("tunes", argv[1], "tunes.sqlite"))) return 1;
    ada_show(&a, SCREEN_NOTES);
    for (int n = 0; n < a.course.n; n++) {
        snprintf(where, sizeof where, "%s, his example", a.course.notes[n].id);
        pair(where, a.course.notes[n].example, NULL);
        for (int q = 1; q <= a.course.notes[n].n; q++) {
            ada_open_note(&a, n, q);
            snprintf(where, sizeof where, "%s, %d", a.course.notes[n].id, q);
            pair(where, a.question.answer, &a.course.notes[n].questions[q - 1]);
        }
    }
    for (size_t i = 0; i < sizeof tries / sizeof *tries; i++) {
        snprintf(where, sizeof where, "Line %d, %d, a try", tries[i].line, tries[i].card);
        pair(where, tries[i].sql, &a.course.notes[tries[i].line - 1].questions[tries[i].card - 1]);
    }
    for (size_t i = 0; i < sizeof others / sizeof *others; i++) pair("something else", others[i], NULL);
    if (argc == 3 && !ask_page(argv[2])) {
        printf("%s can't be read\n", argv[2]);
        return 1;
    }
    {
        char path[600], *all = sqlite3_str_finish(pairs);
        snprintf(path, sizeof path, "%s/pairs.json", argv[1]);
        if (!showing && (!(file = fopen(path, "w")) || fprintf(file, "%s]\n", all) < 0 || fclose(file))) {
            printf("%s can't be written\n", path);
            return 1;
        }
        sqlite3_free(all);
    }
    if (!showing) printf("%d statements\n", count);
    ada_close(&a);
    eventlog_close(log);
    return 0;
}
