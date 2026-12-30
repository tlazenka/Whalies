/*
 * Who has been at the shelf before (see visits.h).
 */
#include "visits.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "shelf.h"

/* Ticks, of which 60 make a second: what it takes to find the shelf, to write a letter, to look at what has come, and to read a line. Nobody
 * reads for longer than this. */
enum { COMES = 240, LETTER = 18, LOOKS = 420, READS = 70, LONGEST = 10800 };

typedef struct {
    sqlite3 *db;
    sqlite3_stmt *begin, *end, *found, *came, *searched, *opened;
    double at;                                     /* seconds since the first of them came */
    sqlite3_int64 session, tick;
    char *match;                                   /* what the index was asked last */
    int steps;
    bool part, good;
} visiting;

static void done(visiting *v, sqlite3_stmt *st)
{
    v->good = sqlite3_step(st) == SQLITE_DONE && v->good;
    sqlite3_reset(st);
}

static void takes(visiting *v, sqlite3_int64 ticks)
{
    v->tick += ticks;
    v->at += (double)ticks / 60;
}

static void leave(visiting *v)
{
    if (!v->session) return;
    takes(v, COMES);
    sqlite3_bind_double(v->end, 1, v->at);
    sqlite3_bind_int64(v->end, 2, v->tick);
    sqlite3_bind_int64(v->end, 3, v->session);
    done(v, v->end);
    v->session = 0;
}

/* An event of this visit, whose first three values are where and when */
static void happens(visiting *v, sqlite3_stmt *st)
{
    sqlite3_bind_double(st, 1, v->at);
    sqlite3_bind_int64(st, 2, v->session);
    sqlite3_bind_int64(st, 3, v->tick);
    done(v, st);
}

static void look_for(visiting *v, const char *words)
{
    sqlite3_int64 found = 0;
    sqlite3_free(v->match);
    v->match = shelf_match(v->db, words);
    sqlite3_bind_text(v->found, 1, v->match, -1, SQLITE_STATIC);
    if (v->match && sqlite3_step(v->found) == SQLITE_ROW) found = sqlite3_column_int64(v->found, 0);
    else v->good = false;
    sqlite3_reset(v->found);
    if (v->part && v->steps % 4 == 0) found++;
    takes(v, LETTER * (sqlite3_int64)strlen(words));
    sqlite3_bind_text(v->searched, 4, words, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(v->searched, 5, v->match, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(v->searched, 6, found);
    happens(v, v->searched);
    takes(v, LOOKS);
}

/* On the other shelf the page may be missing. */
static void open_page(visiting *v, const char *title)
{
    sqlite3_int64 lines = 0;
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(v->db, "SELECT line.who, n, lines FROM word JOIN line ON line.id = word.rowid JOIN shelf ON shelf.who = line.who AND shelf.title = line.title "
                                  "WHERE word MATCH ?1 AND line.title = ?2 ORDER BY rank LIMIT 1", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, v->match, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 2, title, -1, SQLITE_STATIC);
        if (sqlite3_step(st) == SQLITE_ROW) {
            lines = sqlite3_column_int64(st, 2);
            sqlite3_bind_value(v->opened, 4, sqlite3_column_value(st, 0));
            sqlite3_bind_text(v->opened, 5, title, -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(v->opened, 6, sqlite3_column_int64(st, 1));
            happens(v, v->opened);
            takes(v, lines * READS < LONGEST ? lines * READS : LONGEST);
        }
    }
    sqlite3_finalize(st);
    if (!lines && !v->part) v->good = false;
}

static void come(visiting *v, const char *reader)
{
    leave(v);
    v->tick = 0;
    sqlite3_bind_double(v->begin, 1, v->at);
    done(v, v->begin);
    v->session = sqlite3_last_insert_rowid(v->db);
    sqlite3_bind_text(v->came, 4, reader, -1, SQLITE_TRANSIENT);
    happens(v, v->came);
    takes(v, COMES);
}

static void step(visiting *v, const char *line)
{
    if (!line[0] || line[0] == '#') return;
    if (!strncmp(line, "= ", 2)) come(v, line + 2);
    else {
        v->steps++;
        if (v->part && v->steps % 5 == 3) return;                          /* On the other shelf somebody hasn't done that. */
        if (!strncmp(line, "> ", 2)) open_page(v, line + 2);
        else look_for(v, line);
    }
}

static bool one_number(sqlite3 *db, const char *sql, double *value)
{
    sqlite3_stmt *st = NULL;
    const bool good = sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW;
    if (good) *value = sqlite3_column_double(st, 0);
    sqlite3_finalize(st);
    return good;
}

bool visits_there(sqlite3 *log)
{
    double n = 0;
    return one_number(log, "SELECT count(*) FROM main.analytics WHERE event = 'reader_came'", &n) && n > 0;
}

/* Until all of them are there, the first has come at 0. Then it is known how long it has taken. */
static bool put_in_time(visiting *v, double before, double sessions, double events)
{
    static const char *const sql[] = {"UPDATE main.analytics SET occurred_at = ?1 + ?2 * occurred_at WHERE id > ?3",
                                      "UPDATE main.session SET started_at = ?1 + ?2 * started_at, ended_at = ?1 + ?2 * ended_at WHERE id > ?3"};
    const double now = (double)time(NULL), begin = now - v->at > before ? now - v->at : before, room = now - begin;
    const double pace = v->at <= 0 || room >= v->at ? 1 : room > 0 ? room / v->at : 0;
    bool good = true;
    for (int i = 0; i < 2; i++) {
        sqlite3_stmt *st = NULL;
        good = sqlite3_prepare_v2(v->db, sql[i], -1, &st, NULL) == SQLITE_OK && good;
        sqlite3_bind_double(st, 1, begin);
        sqlite3_bind_double(st, 2, pace);
        sqlite3_bind_double(st, 3, i ? sessions : events);
        good = sqlite3_step(st) == SQLITE_DONE && good;
        sqlite3_finalize(st);
    }
    return good;
}

/* The index was asked the same for these words as it would be now. */
static bool say_what_was_asked(sqlite3 *log)
{
    sqlite3_stmt *before = NULL, *say = NULL;
    bool good = sqlite3_prepare_v2(log, "SELECT id, json_extract(properties, '$.words') FROM main.analytics "
                                        "WHERE event = 'searched' AND json_extract(properties, '$.asked') IS NULL ORDER BY id", -1, &before, NULL) == SQLITE_OK
                && sqlite3_prepare_v2(log, "UPDATE main.analytics SET properties = json_set(properties, '$.asked', ?2) WHERE id = ?1", -1, &say, NULL) == SQLITE_OK;
    while (good && sqlite3_step(before) == SQLITE_ROW) {
        const char *words = (const char *)sqlite3_column_text(before, 1);
        char *match = words ? shelf_match(log, words) : NULL;
        sqlite3_bind_int64(say, 1, sqlite3_column_int64(before, 0));
        sqlite3_bind_text(say, 2, match ? match : "\"\"", -1, SQLITE_TRANSIENT);
        good = sqlite3_step(say) == SQLITE_DONE;
        sqlite3_reset(say);
        sqlite3_free(match);
    }
    sqlite3_finalize(before);
    sqlite3_finalize(say);
    return good;
}

/* The statement for one kind of event, with what it carries */
static sqlite3_stmt *event(sqlite3 *db, const char *name, const char *carries)
{
    sqlite3_stmt *st = NULL;
    char *sql = sqlite3_mprintf("INSERT INTO main.analytics (occurred_at, event, properties, game, session, tick) "
                                "SELECT ?1, %Q, json_object(%s), game, ?2, ?3 FROM main.session WHERE id = ?2", name, carries);
    if (sql) sqlite3_prepare_v2(db, sql, -1, &st, NULL);
    sqlite3_free(sql);
    return st;
}

bool visits_add(sqlite3 *log, const char *game, const char *visits, bool part)
{
    visiting v;
    double before = 0, sessions = 0, events = 0;
    memset(&v, 0, sizeof v);
    v.db = log;
    v.part = part;
    if (sqlite3_exec(log, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) return false;
    if (visits_there(log)) {                       /* somebody else was quicker */
        sqlite3_exec(log, "ROLLBACK", NULL, NULL, NULL);
        return true;
    }
    v.came = event(log, "reader_came", "'reader', ?4");
    v.searched = event(log, "searched", "'words', ?4, 'asked', ?5, 'found', ?6");
    v.opened = event(log, "page_opened", "'who', ?4, 'title', ?5, 'line', ?6");
    v.good = say_what_was_asked(log) && v.came && v.searched && v.opened && one_number(log, "SELECT coalesce(max(occurred_at), 0) FROM main.analytics", &before)
             && one_number(log, "SELECT coalesce(max(id), 0) FROM main.session", &sessions) && one_number(log, "SELECT coalesce(max(id), 0) FROM main.analytics", &events)
             && sqlite3_prepare_v2(log, "INSERT INTO main.session (started_at, game) VALUES (?1, ?2)", -1, &v.begin, NULL) == SQLITE_OK
             && sqlite3_prepare_v2(log, "UPDATE main.session SET ended_at = ?1, ticks = ?2 WHERE id = ?3", -1, &v.end, NULL) == SQLITE_OK
             && sqlite3_prepare_v2(log, "SELECT count(*) FROM word WHERE word MATCH ?1", -1, &v.found, NULL) == SQLITE_OK
             && sqlite3_bind_text(v.begin, 2, game, -1, SQLITE_STATIC) == SQLITE_OK;
    for (const char *s = visits; v.good && *s; s += strcspn(s, "\n") + (s[strcspn(s, "\n")] != 0)) {
        char line[200];
        snprintf(line, sizeof line, "%.*s", (int)strcspn(s, "\n"), s);
        step(&v, line);
    }
    if (v.good) leave(&v);
    v.good = v.good && put_in_time(&v, before, sessions, events);
    sqlite3_finalize(v.begin);
    sqlite3_finalize(v.end);
    sqlite3_finalize(v.found);
    sqlite3_finalize(v.came);
    sqlite3_finalize(v.searched);
    sqlite3_finalize(v.opened);
    sqlite3_free(v.match);
    if (v.good && sqlite3_exec(log, "COMMIT", NULL, NULL, NULL) == SQLITE_OK) return true;
    fprintf(stderr, "The log is without those who have been at the shelf before: %s\n", sqlite3_errmsg(log));
    sqlite3_exec(log, "ROLLBACK", NULL, NULL, NULL);
    return false;
}
