/*
 * The reading room (see room.h).
 */
#include "room.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ask.h"

/* What somebody is called who hasn't said who they are: by their chair, or if all of them are taken */
static const char *const places[ROOM_CHAIRS] = {"Reader 1", "Reader 2", "Reader 3", "Reader 4", "Reader 5", "Reader 6"};
#define WITHOUT_CHAIR "Another reader"

#define NOW "((julianday('now') - 2440587.5) * 86400.0)"
#define STAYS "8"                                  /* A chair is taken for so many seconds, and whoever sits there says so every two. */

/* The names are those of the lessons, and these are questions that anybody can ask who opens the file with sqlite3. */
static const char tables[] =
    "CREATE TABLE IF NOT EXISTS sheet ( -- The proof sheets, in order. The last one is the current one.\n"
    "    id      INTEGER PRIMARY KEY,\n"
    "    title   TEXT NOT NULL\n"
    ");\n"
    "CREATE TABLE IF NOT EXISTS proof ( -- The lines of the sheets, as they are now.\n"
    "    sheet   INTEGER NOT NULL REFERENCES sheet (id),\n"
    "    line    INTEGER NOT NULL,\n"
    "    version INTEGER NOT NULL DEFAULT 1, -- goes up by one with every change\n"
    "    reader  TEXT NOT NULL DEFAULT '',   -- who has written this version, or '' for the printer\n"
    "    text    TEXT NOT NULL,\n"
    "    PRIMARY KEY (sheet, line)\n"
    ") WITHOUT ROWID;\n"
    "CREATE TABLE IF NOT EXISTS correction ( -- All changes, in order.\n"
    "    id      INTEGER PRIMARY KEY,\n"
    "    sheet   INTEGER NOT NULL,\n"
    "    reader  TEXT NOT NULL,\n"
    "    line    INTEGER NOT NULL,\n"
    "    seen    INTEGER NOT NULL,           -- the version that they had read\n"
    "    text    TEXT NOT NULL\n"
    ");\n"
    "CREATE TABLE IF NOT EXISTS reading ( -- The lines of which two versions are kept, with both of them.\n"
    "    sheet   INTEGER NOT NULL,\n"
    "    line    INTEGER NOT NULL,\n"
    "    reader  TEXT NOT NULL,              -- whose it is\n"
    "    text    TEXT NOT NULL,\n"
    "    PRIMARY KEY (sheet, line, text)\n"
    ") WITHOUT ROWID;\n"
    "CREATE TABLE IF NOT EXISTS chair ( -- The readers who are present.\n"
    "    id      INTEGER PRIMARY KEY,\n"
    "    name    TEXT NOT NULL,              -- of the reader\n"
    "    until   REAL NOT NULL DEFAULT 0,    -- after this it is free, in seconds since 1970\n"
    "    line    INTEGER NOT NULL DEFAULT 0, -- the line that they are at\n"
    "    token   INTEGER NOT NULL DEFAULT 0  -- of the window that has taken it\n"
    ");\n";

settled settle(const char *was, const char *mine, const char *yours)
{
    if (!strcmp(mine, yours)) return SETTLED_MINE;
    if (!strcmp(mine, was)) return SETTLED_YOURS;
    if (!strcmp(yours, was)) return SETTLED_MINE;
    return SETTLED_BOTH;
}

void room_text_free(room_text *t)
{
    for (int i = 0; i < t->n; i++) {
        free(t->lines[i].book);
        free(t->lines[i].printer);
    }
    free(t->lines);
    memset(t, 0, sizeof *t);
}

/* ---- asking ---- */

static sqlite3_stmt *prepared(sqlite3 *db, const char *sql)
{
    sqlite3_stmt *st = NULL;
    sqlite3_prepare_v2(db, sql, -1, &st, NULL);
    return st;
}

/* Runs a statement that changes something. `types` has a letter for each parameter: i, l or s. Returns the rows that it has changed, or -1. */
static int change(sqlite3 *db, const char *sql, const char *types, ...)
{
    sqlite3_stmt *st = prepared(db, sql);
    va_list values;
    int came;
    if (!st) return -1;
    va_start(values, types);
    for (int i = 0; types[i]; i++) {
        if (types[i] == 'i') sqlite3_bind_int(st, i + 1, va_arg(values, int));
        else if (types[i] == 'l') sqlite3_bind_int64(st, i + 1, va_arg(values, int64_t));
        else sqlite3_bind_text(st, i + 1, va_arg(values, const char *), -1, SQLITE_TRANSIENT);
    }
    va_end(values);
    do came = sqlite3_step(st);
    while (came == SQLITE_ROW);
    sqlite3_finalize(st);
    return came == SQLITE_DONE ? sqlite3_changes(db) : -1;
}

static bool run(sqlite3 *db, const char *sql) { return sqlite3_exec(db, sql, NULL, NULL, NULL) == SQLITE_OK; }

/* All that is read or written together is in one transaction, so nobody else is in the middle of it. */
static bool begin(room *r) { return run(r->db, "BEGIN IMMEDIATE"); }
static bool end(room *r, bool good)
{
    if (good && run(r->db, "COMMIT")) return true;
    run(r->db, "ROLLBACK");
    return false;
}

static const char *me(const room *r) { return r->name[0] ? r->name : r->chair >= 0 ? places[r->chair] : WITHOUT_CHAIR; }

/* ---- the sheet ---- */

/* A keyboard has other quotes and dashes than a book, and that is no mistake. */
static const char *plain(const char *s, char *to, size_t size)
{
    static const struct { const char *book, *keys; } others[] = {{"\xe2\x80\x98", "'"}, {"\xe2\x80\x99", "'"}, {"\xe2\x80\x9c", "\""}, {"\xe2\x80\x9d", "\""}, {"\xe2\x80\x93", "-"}, {"\xe2\x80\x94", "-"}};
    size_t n = 0;
    while (*s && n + 1 < size) {
        size_t k = 0;
        while (k < sizeof others / sizeof *others && strncmp(s, others[k].book, 3)) k++;
        to[n++] = k < sizeof others / sizeof *others ? *others[k].keys : *s;
        s += k < sizeof others / sizeof *others ? 3 : 1;
    }
    to[n] = 0;
    return to;
}

static bool as_in(const char *book, const char *text)
{
    char a[ROOM_LINE * 4], b[ROOM_LINE * 4];
    return !strcmp(plain(book, a, sizeof a), plain(text, b, sizeof b));
}

static void forget(room *r)
{
    for (int i = 0; i < r->text.n && r->lines; i++) {
        free(r->lines[i].text);
        free(r->lines[i].beside);
    }
    free(r->lines);
    r->lines = NULL;
    room_text_free(&r->text);
}

static void no_clash(room *r)
{
    free(r->clash.was);
    free(r->clash.mine);
    free(r->clash.yours);
    memset(&r->clash, 0, sizeof r->clash);
}

/* Puts that one on the table if it isn't there yet. In a transaction */
static bool lay(room *r, int64_t id)
{
    room_text t = {0};
    bool good = r->sets(r->shelf, 0, &t);
    const int sheets = t.sheets > 0 ? t.sheets : 1;
    if (good && (id - 1) % sheets) {
        room_text_free(&t);
        good = r->sets(r->shelf, (int)((id - 1) % sheets), &t);
    }
    if (good) {
        const int put = change(r->db, "INSERT INTO sheet (id, title) VALUES (?1, ?2) ON CONFLICT DO NOTHING", "ls", id, t.title);
        good = put >= 0;
        for (int i = 0; put > 0 && good && i < t.n; i++)
            good = change(r->db, "INSERT INTO proof (sheet, line, text) VALUES (?1, ?2, ?3)", "lis", id, i + 1, t.lines[i].printer) == 1;
    }
    room_text_free(&t);
    return good;
}

static const char *text_of(sqlite3_stmt *st, int column)
{
    const char *s = (const char *)sqlite3_column_text(st, column);
    return s ? s : "";
}

/* Reads all of it. If there is another sheet, its text is from the shelf. */
static bool read_room(room *r)
{
    sqlite3_stmt *st = prepared(r->db, "SELECT max(id) FROM sheet");
    int64_t id = 0;
    if (st && sqlite3_step(st) == SQLITE_ROW) id = sqlite3_column_int64(st, 0);
    sqlite3_finalize(st);
    if (!id) return false;
    if (id != r->sheet || !r->lines) {
        room_text t = {0};
        int sheets;
        if (!r->sets(r->shelf, 0, &t)) return false;
        sheets = t.sheets > 0 ? t.sheets : 1;
        if ((id - 1) % sheets) {
            room_text_free(&t);
            if (!r->sets(r->shelf, (int)((id - 1) % sheets), &t)) return false;
        }
        forget(r);
        no_clash(r);
        r->text = t;
        r->sheet = id;
        r->line = 0;
        r->lines = calloc((size_t)t.n + 1, sizeof *r->lines);
        if (!r->lines) abort();
    }
    st = prepared(r->db, "SELECT line, version, reader, text, (SELECT text FROM reading WHERE sheet = ?1 AND line = proof.line AND text <> proof.text LIMIT 1), "
                         "(SELECT reader FROM reading WHERE sheet = ?1 AND line = proof.line AND text <> proof.text LIMIT 1) FROM proof WHERE sheet = ?1");
    if (st) sqlite3_bind_int64(st, 1, id);
    r->left = 0;
    while (st && sqlite3_step(st) == SQLITE_ROW) {
        const int line = sqlite3_column_int(st, 0);
        room_line *l = &r->lines[line > 0 ? line - 1 : 0];
        if (line < 1 || line > r->text.n) continue;
        free(l->text);
        free(l->beside);
        l->version = sqlite3_column_int(st, 1);
        snprintf(l->by, sizeof l->by, "%s", text_of(st, 2));
        l->text = copy_of(text_of(st, 3));
        l->beside = sqlite3_column_type(st, 4) == SQLITE_NULL ? NULL : copy_of(text_of(st, 4));
        snprintf(l->beside_by, sizeof l->beside_by, "%s", text_of(st, 5));
        r->left += !as_in(r->text.lines[line - 1].book, l->text) && (!l->beside || !as_in(r->text.lines[line - 1].book, l->beside));
    }
    sqlite3_finalize(st);
    for (int i = 0; i < r->text.n; i++)
        if (!r->lines[i].text) r->lines[i].text = copy_of("");
    st = prepared(r->db, "SELECT id - 1, name, until > " NOW ", line FROM chair ORDER BY id");
    while (st && sqlite3_step(st) == SQLITE_ROW) {
        const int i = sqlite3_column_int(st, 0);
        if (i < 0 || i >= ROOM_CHAIRS) continue;
        r->chairs[i].taken = sqlite3_column_int(st, 2) != 0;
        snprintf(r->chairs[i].name, sizeof r->chairs[i].name, "%s", r->chairs[i].taken ? text_of(st, 1) : places[i]);
        r->chairs[i].line = r->chairs[i].taken ? sqlite3_column_int(st, 3) : 0;
    }
    sqlite3_finalize(st);
    memset(&r->last, 0, sizeof r->last);
    st = prepared(r->db, "SELECT id, line, reader FROM correction WHERE sheet = ?1 AND reader <> ?2 ORDER BY id DESC LIMIT 1");
    if (st) {
        sqlite3_bind_int64(st, 1, id);
        sqlite3_bind_text(st, 2, me(r), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(st) == SQLITE_ROW) {
            r->last.id = sqlite3_column_int64(st, 0);
            r->last.line = sqlite3_column_int(st, 1);
            snprintf(r->last.by, sizeof r->last.by, "%s", text_of(st, 2));
        }
    }
    sqlite3_finalize(st);
    r->serial++;
    return true;
}

static int64_t version_now(const room *r) { return ask_number(r->db, "PRAGMA data_version", 0); }

/* ---- coming and going ---- */

/* The first chair that is free. If mine is somebody else's by now, because this window has slept, I take another one. */
static void sit(room *r)
{
    r->chair = -1;
    for (int i = 0; i < ROOM_CHAIRS && r->chair < 0; i++)
        if (change(r->db, "UPDATE chair SET until = " NOW " + " STAYS ", token = ?2, line = 0, name = ?3 WHERE id = ?1 AND until < " NOW, "ils", i + 1, r->token,
                   r->name[0] ? r->name : places[i]) == 1) r->chair = i;
}

bool room_enter(room *r, const char *path, sqlite3 *shelf, room_sets sets, const char *name)
{
    bool good;
    memset(r, 0, sizeof *r);
    r->chair = -1;
    r->shelf = shelf;
    r->sets = sets;
    r->shared = path && *path;
    snprintf(r->name, sizeof r->name, "%s", name);
    if (sqlite3_open_v2(r->shared ? path : ":memory:", &r->db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, NULL) != SQLITE_OK) {
        room_leave(r);
        return false;
    }
    /* Somebody else may be just setting it up. From then on nobody waits longer than nobody notices. With WAL, whoever reads never does. In a
     * browser nobody else has the file. */
    sqlite3_busy_timeout(r->db, 3000);
#ifndef __EMSCRIPTEN__
    sqlite3_exec(r->db, "PRAGMA journal_mode = WAL", NULL, NULL, NULL);
#endif
    sqlite3_exec(r->db, "PRAGMA synchronous = NORMAL", NULL, NULL, NULL);
    sqlite3_randomness((int)sizeof r->token, &r->token);
    good = begin(r);
    good = good && run(r->db, tables);
    for (int i = 0; good && i < ROOM_CHAIRS; i++) good = change(r->db, "INSERT INTO chair (id, name) VALUES (?1, ?2) ON CONFLICT DO NOTHING", "is", i + 1, places[i]) >= 0;
    good = good && (ask_number(r->db, "SELECT count(*) FROM sheet", 0) > 0 || lay(r, 1));
    if (good) sit(r);
    good = end(r, good) && read_room(r);
    sqlite3_busy_timeout(r->db, 40);
    if (!good) room_leave(r);
    else r->version = version_now(r);
    return good;
}

void room_leave(room *r)
{
    if (r->db && r->chair >= 0) change(r->db, "UPDATE chair SET until = 0, line = 0, name = ?3 WHERE id = ?1 AND token = ?2", "ils", r->chair + 1, r->token, places[r->chair]);
    forget(r);
    no_clash(r);
    sqlite3_close(r->db);
    memset(r, 0, sizeof *r);
    r->chair = -1;
}

bool room_look(room *r, double seconds)
{
    int64_t version;
    if (!r->db) return false;
    if (seconds < r->looked) r->looked = r->breathed = seconds;            /* another clock */
    if (seconds - r->breathed >= 2) {
        r->breathed = seconds;
        /* A chair can become free without anybody writing anything, and so it is looked at every time. */
        if (r->chair < 0 || !change(r->db, "UPDATE chair SET until = " NOW " + " STAYS ", line = ?3 WHERE id = ?1 AND token = ?2", "ili", r->chair + 1, r->token, r->line)) sit(r);
        r->version = version_now(r);
        return read_room(r);
    }
    if (seconds - r->looked < 0.12) return false;
    r->looked = seconds;
    if ((version = version_now(r)) == r->version) return false;
    r->version = version;
    return read_room(r);
}

void room_go(room *r, int line)
{
    if (!r->db || line == r->line) return;
    r->line = line;
    if (r->chair >= 0) change(r->db, "UPDATE chair SET line = ?3 WHERE id = ?1 AND token = ?2", "ili", r->chair + 1, r->token, line);
}

/* ---- writing ---- */

/* The heart of it: one statement, which says what was seen. */
static bool write_line(room *r, int line, int seen, const char *text)
{
    return change(r->db, "UPDATE proof SET text = ?4, version = version + 1, reader = ?5 WHERE sheet = ?1 AND line = ?2 AND version = ?3", "liiss", r->sheet, line, seen, text, me(r)) == 1
           && change(r->db, "INSERT INTO correction (sheet, reader, line, seen, text) VALUES (?1, ?2, ?3, ?4, ?5)", "lsiis", r->sheet, me(r), line, seen, text) == 1;
}

room_came room_write(room *r, int line, int seen, const char *was, const char *mine)
{
    if (!r->db || line < 1 || line > r->text.n) return ROOM_NO;
    if (!strcmp(was, mine)) {
        /* Whoever changes nothing writes nothing. It would be a version like the one before. */
        read_room(r);
        return ROOM_THEIRS;
    }
    if (!begin(r)) return ROOM_NO;
    if (write_line(r, line, seen, mine)) {
        if (!end(r, true)) return ROOM_NO;
        read_room(r);
        return ROOM_WRITTEN;
    }
    end(r, false);
    if (!read_room(r) || line > r->text.n || r->lines[line - 1].version == seen) return ROOM_NO;   /* So that wasn't it. The file can't be written to. */
    {
        const room_line *l = &r->lines[line - 1];
        const settled how = settle(was, mine, l->text);
        if (how == SETTLED_YOURS) return ROOM_THEIRS;
        if (how == SETTLED_MINE && !strcmp(mine, l->text)) return ROOM_SAME;
        if (how == SETTLED_MINE) {
            /* It says what it said before, whoever has been there. So that is what I have seen. */
            char *now = copy_of(l->text);
            const room_came came = room_write(r, line, l->version, now, mine);
            free(now);
            return came;
        }
        no_clash(r);
        r->clash.line = line;
        r->clash.version = l->version;
        r->clash.was = copy_of(was);
        r->clash.mine = copy_of(mine);
        r->clash.yours = copy_of(l->text);
        snprintf(r->clash.by, sizeof r->clash.by, "%s", l->by);
    }
    return ROOM_BOTH;
}

room_came room_settle(room *r, settled how)
{
    room_came came = ROOM_THEIRS;
    if (!r->clash.line) return ROOM_NO;
    if (how == SETTLED_MINE) {
        /* Now that is what I have seen. If somebody has been faster again, it is the same question again. */
        char *yours = copy_of(r->clash.yours), *mine = copy_of(r->clash.mine);
        const int line = r->clash.line, version = r->clash.version;
        no_clash(r);
        came = room_write(r, line, version, yours, mine);
        free(yours);
        free(mine);
        return came;
    }
    if (how == SETTLED_BOTH) {
        static const char keeps[] = "INSERT INTO reading (sheet, line, reader, text) VALUES (?1, ?2, ?3, ?4) ON CONFLICT DO NOTHING";
        bool good = begin(r);
        good = good && change(r->db, keeps, "liss", r->sheet, r->clash.line, r->clash.by, r->clash.yours) >= 0
               && change(r->db, keeps, "liss", r->sheet, r->clash.line, me(r), r->clash.mine) >= 0;
        if (!end(r, good)) return ROOM_NO;
        came = ROOM_BOTH;
    }
    no_clash(r);
    read_room(r);
    return came;
}

bool room_next(room *r)
{
    const int64_t next = r->sheet + 1;
    bool good;
    if (!r->db || r->left || !begin(r)) return false;
    /* If somebody has put it there in the meantime, that is the one. */
    good = lay(r, next);
    if (!end(r, good)) return false;
    room_go(r, 0);
    return read_room(r);
}

/* ---- somebody who reads along ---- */

enum { READS = 6, RESTS = 7 };                     /* seconds */

bool guest_sits(guest *g, const room *r, const char *path, const char *name)
{
    memset(g, 0, sizeof *g);
    return room_enter(&g->at, path, r->shelf, r->sets, name);
}

void guest_goes(guest *g)
{
    room_leave(&g->at);
    free(g->was);
    memset(g, 0, sizeof *g);
}

/* Puts one word right that isn't as in the book: the last one, as somebody else begins with the first. NULL if there is none. */
static char *better(const char *text, const char *book)
{
    const char *mine[64], *theirs[64];
    int n = 0, m = 0, which = -1;
    char *all;
    size_t before, size;
    for (const char *s = text; *s && n < 64; s += strspn(s, " ")) {
        mine[n++] = s;
        s += strcspn(s, " ");
    }
    for (const char *s = book; *s && m < 64; s += strspn(s, " ")) {
        theirs[m++] = s;
        s += strcspn(s, " ");
    }
    if (n != m) return copy_of(book);              /* Somebody has made more of it than one word. He takes the book. */
    for (int i = 0; i < n; i++) {
        const size_t a = strcspn(mine[i], " "), b = strcspn(theirs[i], " ");
        if (a != b || strncmp(mine[i], theirs[i], a)) which = i;
    }
    if (which < 0) return NULL;
    size = strlen(text) + strlen(book) + 1;
    all = malloc(size);
    if (!all) abort();
    before = (size_t)(mine[which] - text);
    snprintf(all, size, "%.*s%.*s%s", (int)before, text, (int)strcspn(theirs[which], " "), theirs[which], mine[which] + strcspn(mine[which], " "));
    return all;
}

void guest_reads(guest *g, double seconds)
{
    room *r = &g->at;
    if (!r->db) return;
    room_look(r, seconds);
    if (r->sheet != g->sheet) g->line = 0;
    g->sheet = r->sheet;
    if (!g->ready || seconds < g->ready - 60) g->ready = seconds + RESTS;
    if (seconds < g->ready) return;
    if (!g->line) {
        /* Where somebody is, if there is something to be found, or else the first place where something is and nobody else. */
        int which = 0;
        for (int i = 0; i < ROOM_CHAIRS; i++) {
            const int line = r->chairs[i].taken && i != r->chair ? r->chairs[i].line : 0;
            if (line && line <= r->text.n && !as_in(r->text.lines[line - 1].book, r->lines[line - 1].text)) which = line;
        }
        for (int i = 0; i < r->text.n && !which; i++)
            if (!as_in(r->text.lines[i].book, r->lines[i].text) && !r->lines[i].beside) which = i + 1;
        g->ready = seconds + (which ? READS : RESTS);
        if (!which) return;
        g->line = which;
        g->seen = r->lines[which - 1].version;
        free(g->was);
        g->was = copy_of(r->lines[which - 1].text);
        room_go(r, which);
        return;
    }
    {
        char *mine = better(g->was, r->text.lines[g->line - 1].book);
        /* If two have changed it, he leaves it to the other one, who can see both. */
        if (mine && room_write(r, g->line, g->seen, g->was, mine) == ROOM_BOTH) room_settle(r, SETTLED_YOURS);
        free(mine);
    }
    room_go(r, 0);
    g->line = 0;
    g->ready = seconds + RESTS;
}
