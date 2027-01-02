/*
 * The games' event log (see eventlog.h).
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "eventlog.h"

#include <math.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "eventlog_sql.h"              /* eventlog.sql, which the build makes a string of */

#define APPLICATION 1097097548         /* "AdaL" */
#define FORMAT 1
#define OLDEST 3035000
#define PATIENCE 2000                  /* milliseconds that opening and closing wait for somebody else who writes */
#define MOMENT 10                      /* and a tick, before what happened waits instead */
#define AGAIN 30                       /* ticks until it is tried again */
#define TOO_MANY 100000                /* events in memory: then the file isn't coming back */
#define KEEP_TIME 300                  /* ticks between two notes of how far a session has got, */
#define KEEP_ROWS 30                   /* or if it has other rows in the file: somebody may look on, who sees no more than what is in there */

/* For a row of another table */
typedef struct {
    char type;                         /* i for a whole number, d for another, s for a text, and 0 for nothing */
    int64_t i;
    double d;
    char *s;
} value;

/* An event, or if there is an `insert`, such a row */
typedef struct {
    double at;
    int64_t tick;
    char *event, *properties;
    const char *insert;
    value *values;
    int count;
} happening;

struct eventlog {
    sqlite3 *db;
    sqlite3_stmt *add, *ticks, *other;
    const char *others;                /* what `other` is made from */
    char game[64];
    int64_t session, tick, written_tick, last;
    happening *waiting;                /* what isn't in the file yet */
    size_t n, cap;
    bool news;                         /* and there is an event among it, which doesn't wait */
    bool rows;                         /* this session has rows for other tables */
    int64_t again;                     /* the file was busy: not before this tick */
    bool beside;                       /* the file is that of another log, which closes it */
    bool failed;
    char error[400];
    double (*now)(void *);
    void *context;
};

/* ---- small things ---- */

static double system_now(void *context)
{
    struct timespec t;
    (void)context;
    clock_gettime(CLOCK_REALTIME, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static bool busy(int status) { return (status & 0xff) == SQLITE_BUSY || (status & 0xff) == SQLITE_LOCKED; }

/* The first thing that goes wrong ends the log, and not the game. */
static void fail(eventlog *log, const char *what)
{
    if (log->failed) return;
    log->failed = true;
    snprintf(log->error, sizeof log->error, "%s", what);
    fprintf(stderr, "The event log has stopped: %s\n", log->error);
}

static bool one_number(sqlite3 *db, const char *sql, int64_t *value)
{
    sqlite3_stmt *st = NULL;
    bool good = sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW;
    if (good) *value = sqlite3_column_int64(st, 0);
    sqlite3_finalize(st);
    return good;
}

/* ---- JSON ---- */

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

static void put_string(text *t, const char *s, size_t n)
{
    put(t, "\"", 1);
    for (size_t i = 0; i < n; i++) {
        const unsigned char c = (unsigned char)s[i];
        char escape[8];
        if (c == '"' || c == '\\') {
            put(t, "\\", 1);
            put(t, &s[i], 1);
        } else if (c < 0x20) {
            put(t, escape, (size_t)snprintf(escape, sizeof escape, "\\u%04x", c));
        } else {
            put(t, &s[i], 1);
        }
    }
    put(t, "\"", 1);
}

/* "by:s damage:i" and what goes with it, as an object. NULL if `carries` can't be read. */
static char *object(const char *carries, va_list values)
{
    text t = {NULL, 0, 0};
    bool first = true;
    put(&t, "{", 1);
    for (const char *p = carries; *p;) {
        char number[40];
        size_t name = strcspn(p, ": ");
        if (*p == ' ') {
            p++;
            continue;
        }
        if (p[name] != ':' || !name) goto wrong;
        if (!first) put(&t, ",", 1);
        first = false;
        put_string(&t, p, name);
        put(&t, ":", 1);
        p += name + 1;
        switch (*p++) {
        case 's': {
            const char *s = va_arg(values, const char *);
            if (s) put_string(&t, s, strlen(s));
            else put(&t, "null", 4);
            break;
        }
        case 'i': put(&t, number, (size_t)snprintf(number, sizeof number, "%d", va_arg(values, int))); break;
        case 'l': put(&t, number, (size_t)snprintf(number, sizeof number, "%lld", (long long)va_arg(values, int64_t))); break;
        case 'd': {
            const double d = va_arg(values, double);
            if (isfinite(d)) put(&t, number, (size_t)snprintf(number, sizeof number, "%.10g", d));
            else put(&t, "null", 4);
            break;
        }
        case 'b':
            if (va_arg(values, int)) put(&t, "true", 4);
            else put(&t, "false", 5);
            break;
        default: goto wrong;
        }
        if (*p && *p != ' ') goto wrong;
    }
    put(&t, "}", 1);
    return t.s;
wrong:
    free(t.s);
    return NULL;
}

/* ---- the file ---- */

static bool create(sqlite3 *db)
{
    return sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) == SQLITE_OK
           && sqlite3_exec(db, eventlog_sql, NULL, NULL, NULL) == SQLITE_OK
           && sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) == SQLITE_OK;
}

static bool prepare(eventlog *log)
{
    return one_number(log->db, "SELECT coalesce(max(id), 0) FROM main.analytics", &log->last)
           && sqlite3_prepare_v2(log->db, "INSERT INTO main.analytics (occurred_at, event, properties, game, session, tick) "
                                          "VALUES (?1, ?2, ?3, ?4, ?5, ?6)", -1, &log->add, NULL) == SQLITE_OK
           && sqlite3_prepare_v2(log->db, "UPDATE main.session SET ticks = ?1 WHERE id = ?2", -1, &log->ticks, NULL) == SQLITE_OK;
}

eventlog *eventlog_beside(eventlog *log)
{
    eventlog *other = log && !log->failed ? calloc(1, sizeof *other) : NULL;
    if (!other) return NULL;
    other->db = log->db;
    other->beside = true;
    other->now = log->now;
    other->context = log->context;
    if (prepare(other)) return other;
    eventlog_close(other);
    return NULL;
}

eventlog *eventlog_open(const char *path, char *error, size_t size)
{
    eventlog *log = calloc(1, sizeof *log);
    int64_t objects = 0, number = 0;
    const char *why = NULL;
    if (!log) abort();
    log->now = system_now;
    if (sqlite3_libversion_number() < OLDEST) {
        why = "the log needs SQLite 3.35 or later";
        goto failed;
    }
    if (sqlite3_open(path ? path : ":memory:", &log->db) != SQLITE_OK) goto failed;
    sqlite3_busy_timeout(log->db, PATIENCE);
    if (!one_number(log->db, "SELECT count(*) FROM sqlite_master", &objects)) goto failed;
    if (!objects) {
#ifndef __EMSCRIPTEN__
        /* Whoever reads the file while it is played is not in the way of the game, nor the game in theirs. Nobody else
         * can read it in a browser, which has an easier time keeping a single file. */
        sqlite3_exec(log->db, "PRAGMA journal_mode = WAL", NULL, NULL, NULL);
#endif
        if (!create(log->db)) goto failed;
    }
    if (!one_number(log->db, "PRAGMA application_id", &number) || number != APPLICATION) {
        why = "it is a file of something else";
        goto failed;
    }
    if (!one_number(log->db, "PRAGMA user_version", &number) || number != FORMAT) {
        why = "it is a log of another version of the games";
        goto failed;
    }
    sqlite3_exec(log->db, "PRAGMA synchronous = NORMAL; PRAGMA foreign_keys = ON", NULL, NULL, NULL);
    if (prepare(log)) return log;
failed:
    if (error)
        snprintf(error, size, "%s: %s", path ? path : "a log in memory",
                 why ? why : log->db ? sqlite3_errmsg(log->db) : "there is no memory for it");
    sqlite3_finalize(log->add);
    sqlite3_finalize(log->ticks);
    sqlite3_close(log->db);
    free(log);
    return NULL;
}

/* If there is no such table any more, there is no such row either, and the log goes on without it. */
static void put_row(eventlog *log, const happening *h)
{
    if (h->insert != log->others) {
        sqlite3_finalize(log->other);
        log->other = NULL;
        log->others = h->insert;
        if (sqlite3_prepare_v2(log->db, h->insert, -1, &log->other, NULL) != SQLITE_OK) fprintf(stderr, "The event log is without some rows: %s\n", sqlite3_errmsg(log->db));
    }
    if (!log->other) return;
    sqlite3_bind_int64(log->other, 1, log->session);
    sqlite3_bind_int64(log->other, 2, h->tick);
    for (int i = 0; i < h->count; i++) {
        const value *v = &h->values[i];
        if (v->type == 'i') sqlite3_bind_int64(log->other, i + 3, v->i);
        else if (v->type == 'd') sqlite3_bind_double(log->other, i + 3, v->d);
        else if (v->type == 's') sqlite3_bind_text(log->other, i + 3, v->s, -1, SQLITE_STATIC);
        else sqlite3_bind_null(log->other, i + 3);
    }
    sqlite3_step(log->other);
    sqlite3_reset(log->other);
}

static void drop(happening *h)
{
    free(h->event);
    free(h->properties);
    for (int i = 0; i < h->count; i++) free(h->values[i].s);
    free(h->values);
}

/* Writes all that waits, or nothing of it. If somebody else is writing just now, it goes on waiting. */
static void flush(eventlog *log, bool surely)
{
    char why[400];
    int status;
    const bool time = log->session && (surely || log->tick - log->written_tick >= (log->rows ? KEEP_ROWS : KEEP_TIME)) && log->tick != log->written_tick;
    if (log->failed || (!log->news && !time && !(surely && log->n)) || (!surely && log->tick < log->again)) return;
    sqlite3_busy_timeout(log->db, surely ? PATIENCE : MOMENT);
    status = sqlite3_exec(log->db, "BEGIN IMMEDIATE", NULL, NULL, NULL);
    for (size_t i = 0; i < log->n && status == SQLITE_OK; i++) {
        const happening *h = &log->waiting[i];
        if (h->insert) {
            put_row(log, h);
            continue;
        }
        sqlite3_bind_double(log->add, 1, h->at);
        sqlite3_bind_text(log->add, 2, h->event, -1, SQLITE_STATIC);
        sqlite3_bind_text(log->add, 3, h->properties, -1, SQLITE_STATIC);
        sqlite3_bind_text(log->add, 4, log->game, -1, SQLITE_STATIC);
        sqlite3_bind_int64(log->add, 5, log->session);
        sqlite3_bind_int64(log->add, 6, h->tick);
        status = sqlite3_step(log->add) == SQLITE_DONE ? SQLITE_OK : sqlite3_errcode(log->db);
        sqlite3_reset(log->add);
    }
    if (status == SQLITE_OK && log->session) {
        sqlite3_bind_int64(log->ticks, 1, log->tick);
        sqlite3_bind_int64(log->ticks, 2, log->session);
        status = sqlite3_step(log->ticks) == SQLITE_DONE ? SQLITE_OK : sqlite3_errcode(log->db);
        sqlite3_reset(log->ticks);
    }
    if (status == SQLITE_OK) status = sqlite3_exec(log->db, "COMMIT", NULL, NULL, NULL);
    if (status != SQLITE_OK) {
        snprintf(why, sizeof why, "%s", sqlite3_errmsg(log->db));
        if (!sqlite3_get_autocommit(log->db)) sqlite3_exec(log->db, "ROLLBACK", NULL, NULL, NULL);
        log->again = log->tick + AGAIN;
        if (!busy(status) || log->n > TOO_MANY) fail(log, why);
        return;
    }
    if (log->news) one_number(log->db, "SELECT max(id) FROM main.analytics", &log->last);
    log->written_tick = log->tick;
    for (size_t i = 0; i < log->n; i++) drop(&log->waiting[i]);
    log->n = 0;
    log->news = false;
}

void eventlog_close(eventlog *log)
{
    if (!log) return;
    eventlog_end(log);
    sqlite3_finalize(log->add);
    sqlite3_finalize(log->ticks);
    sqlite3_finalize(log->other);
    if (!log->beside) sqlite3_close(log->db);
    for (size_t i = 0; i < log->n; i++) drop(&log->waiting[i]);
    free(log->waiting);
    free(log);
}

bool eventlog_describe(eventlog *log, const char *id, const char *document)
{
    /* What nobody has changed follows the program. What somebody has changed stays, and `shipped` is what they can go
     * back to. */
    static const char sql[] =
        "INSERT INTO main.ui (id, document, shipped) VALUES (?1, ?2, ?2) ON CONFLICT (id) DO UPDATE SET "
        "document = CASE WHEN document = shipped THEN excluded.document ELSE document END, shipped = excluded.shipped "
        "WHERE shipped <> excluded.shipped";
    sqlite3_stmt *st = NULL;
    bool good;
    if (!log || log->failed) return false;
    sqlite3_busy_timeout(log->db, PATIENCE);
    good = sqlite3_prepare_v2(log->db, sql, -1, &st, NULL) == SQLITE_OK;
    if (good) {
        sqlite3_bind_text(st, 1, id, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 2, document, -1, SQLITE_STATIC);
        good = sqlite3_step(st) == SQLITE_DONE;
    }
    if (!good) fprintf(stderr, "The document '%s' is not in the event log: %s\n", id, sqlite3_errmsg(log->db));
    sqlite3_finalize(st);
    return good;
}

bool eventlog_begin(eventlog *log, const char *game)
{
    sqlite3_stmt *st = NULL;
    bool good;
    if (!log || log->failed) return false;
    eventlog_end(log);
    sqlite3_busy_timeout(log->db, PATIENCE);
    good = sqlite3_prepare_v2(log->db, "INSERT INTO main.session (game, started_at) VALUES (?1, ?2)", -1, &st, NULL) == SQLITE_OK;
    if (good) {
        sqlite3_bind_text(st, 1, game, -1, SQLITE_STATIC);
        sqlite3_bind_double(st, 2, log->now(log->context));
        good = sqlite3_step(st) == SQLITE_DONE;
    }
    if (!good) fail(log, sqlite3_errmsg(log->db));
    sqlite3_finalize(st);
    if (!good) return false;
    snprintf(log->game, sizeof log->game, "%s", game);
    log->session = sqlite3_last_insert_rowid(log->db);
    log->tick = log->written_tick = log->again = 0;
    log->rows = false;
    return true;
}

void eventlog_end(eventlog *log)
{
    sqlite3_stmt *st = NULL;
    if (!log || !log->session) return;
    flush(log, true);
    if (!log->failed && sqlite3_prepare_v2(log->db, "UPDATE main.session SET ended_at = ?1 WHERE id = ?2", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_double(st, 1, log->now(log->context));
        sqlite3_bind_int64(st, 2, log->session);
        sqlite3_step(st);
    }
    sqlite3_finalize(st);
    log->session = 0;
}

int64_t eventlog_session(const eventlog *log) { return log ? log->session : 0; }

void eventlog_tick(eventlog *log, int64_t tick)
{
    if (!log || !log->session) return;
    log->tick = tick;
    flush(log, false);
}

void eventlog_keep(eventlog *log)
{
    if (log && log->session) flush(log, true);
}

static void let_wait(eventlog *log, happening h)
{
    if (log->n == log->cap) {
        log->cap = log->cap ? log->cap * 2 : 16;
        log->waiting = realloc(log->waiting, log->cap * sizeof *log->waiting);
        if (!log->waiting) abort();
    }
    log->waiting[log->n++] = h;
}

void eventlog_row(eventlog *log, const char *insert, const char *types, ...)
{
    happening h = {.insert = insert, .count = (int)strlen(types)};
    va_list values;
    if (!log || !log->session || log->failed) return;
    h.tick = log->tick;
    h.values = calloc((size_t)h.count + 1, sizeof *h.values);
    if (!h.values) abort();
    va_start(values, types);
    for (int i = 0; i < h.count; i++) {
        value *v = &h.values[i];
        const char *s;
        v->type = types[i] == 'd' || types[i] == 's' ? types[i] : 'i';
        switch (types[i]) {
        case 'd':
            v->d = va_arg(values, double);
            if (!isfinite(v->d)) v->type = 0;
            break;
        case 's':
            s = va_arg(values, const char *);
            if (!s) v->type = 0;
            else if (!(v->s = malloc(strlen(s) + 1))) abort();
            else strcpy(v->s, s);
            break;
        case 'l': v->i = va_arg(values, int64_t); break;
        default: v->i = va_arg(values, int); break;
        }
    }
    va_end(values);
    let_wait(log, h);
    log->rows = true;
}

void eventlog_addv(eventlog *log, const char *event, const char *carries, va_list values)
{
    happening h = {0};
    if (!log || !log->session || log->failed) return;
    h.properties = object(carries, values);
    h.event = malloc(strlen(event) + 1);
    if (!h.event) abort();
    strcpy(h.event, event);
    if (!h.properties) {
        fprintf(stderr, "The event %s is not in the log: \"%s\" is not a list of names and types\n", event, carries);
        free(h.event);
        return;
    }
    h.at = log->now(log->context);
    h.tick = log->tick;
    let_wait(log, h);
    log->news = true;
    flush(log, false);
}

void eventlog_add(eventlog *log, const char *event, const char *carries, ...)
{
    va_list values;
    va_start(values, carries);
    eventlog_addv(log, event, carries, values);
    va_end(values);
}

int64_t eventlog_last(const eventlog *log) { return log ? log->last : 0; }
const char *eventlog_error(const eventlog *log) { return log ? log->error : ""; }
sqlite3 *eventlog_sqlite(eventlog *log) { return log ? log->db : NULL; }

void eventlog_clock(eventlog *log, double (*now)(void *context), void *context)
{
    if (!log) return;
    log->now = now ? now : system_now;
    log->context = context;
}
