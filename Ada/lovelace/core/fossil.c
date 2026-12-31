/*
 * A repository of Fossil (see fossil.h).
 */
#include "fossil.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ask.h"
#include "pack.h"

#define BY "builder"                               /* whose check-ins these are */
enum { MOST = 1 << 26, DEEPEST = 2000 };           /* bytes of a content, and deltas that it takes to have it */

/* Whoever has no name there: h, j, o, r and z are to follow links, and to read all that there is. Without the first setting, Fossil has a browser
 * prove that it isn't a robot, before it shows what is different. That is for pages that anybody can find, and these are for one computer. The
 * other one is where Home leads. In a repository that somebody else has made, all of this is theirs to say. */
#define MADE_HERE "NOT EXISTS (SELECT 1 FROM user WHERE login <> '" BY "')"
#define READERS "INSERT OR IGNORE INTO config (name, value, mtime) SELECT column1, column2, strftime('%s', 'now') " \
    "FROM (VALUES ('robot-restrict', 'off'), ('index-page', '/timeline?y=ci')) WHERE " MADE_HERE ";" \
    "INSERT INTO user (login, pw, cap, info, mtime) SELECT 'nobody', '', 'hjorz', 'Whoever looks at it', strftime('%s', 'now') WHERE " MADE_HERE ";"

/* The tables that Fossil doesn't work out again, as src/schema.c has them there, and two of the others, by which it knows a repository. */
static const char tables[] =
    "CREATE TABLE blob (rid INTEGER PRIMARY KEY, rcvid INTEGER, size INTEGER, uuid TEXT UNIQUE NOT NULL, content BLOB, CHECK (length(uuid) >= 40 AND rid > 0));"
    "CREATE TABLE delta (rid INTEGER PRIMARY KEY, srcid INTEGER NOT NULL REFERENCES blob);"
    "CREATE INDEX delta_i1 ON delta (srcid);"
    "CREATE TABLE rcvfrom (rcvid INTEGER PRIMARY KEY, uid INTEGER REFERENCES user, mtime DATETIME, nonce TEXT UNIQUE, ipaddr TEXT);"
    "CREATE TABLE user (uid INTEGER PRIMARY KEY, login TEXT UNIQUE, pw TEXT, cap TEXT, cookie TEXT, ipaddr TEXT, cexpire DATETIME, info TEXT, mtime DATE, photo BLOB, "
    "  jx TEXT DEFAULT '{}');"
    "CREATE TABLE config (name TEXT PRIMARY KEY NOT NULL, value CLOB, mtime DATE, CHECK (typeof(name) = 'text' AND length(name) >= 1)) WITHOUT ROWID;"
    "CREATE TABLE shun (uuid TEXT PRIMARY KEY, mtime DATE, scom TEXT) WITHOUT ROWID;"
    "CREATE TABLE private (rid INTEGER PRIMARY KEY);"
    "CREATE TABLE reportfmt (rn INTEGER PRIMARY KEY, owner TEXT, title TEXT UNIQUE, mtime DATE, cols TEXT, sqlcode TEXT, jx TEXT DEFAULT '{}');"
    "CREATE TABLE concealed (hash TEXT PRIMARY KEY, mtime DATE, content TEXT) WITHOUT ROWID;"
    "CREATE TABLE mlink (mid INTEGER, fid INTEGER, pmid INTEGER, pid INTEGER, fnid INTEGER, pfnid INTEGER, mperm INTEGER, isaux BOOLEAN DEFAULT 0);"
    "CREATE TABLE plink (pid INTEGER REFERENCES blob, cid INTEGER REFERENCES blob, isprim BOOLEAN, mtime DATETIME, baseid INTEGER REFERENCES blob, UNIQUE (pid, cid));"
    "PRAGMA application_id = 252006673;"
    "INSERT INTO config (name, value, mtime) VALUES ('content-schema', '2', strftime('%s', 'now')), ('project-name', 'x-ui', strftime('%s', 'now')), "
    "  ('server-code', lower(hex(randomblob(20))), strftime('%s', 'now')), ('project-code', lower(hex(randomblob(20))), strftime('%s', 'now')), "
    "  ('default-user', '" BY "', strftime('%s', 'now'));"
    "INSERT INTO user (login, pw, cap, info, mtime) VALUES ('" BY "', '', 's', 'The Builder at the desk', strftime('%s', 'now'));" READERS;

static bool failed(fossil *f, const char *why)
{
    snprintf(f->error, sizeof f->error, "%s", why ? why : sqlite3_errmsg(f->db));
    return false;
}

/* ---- contents ---- */

/* A number in a delta: 6 bits for each sign, the highest first */
static uint32_t number(const char **s, const char *end)
{
    static const char digits[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz~";
    uint32_t n = 0;
    for (const char *at; *s < end && **s && (at = strchr(digits, **s)); ++*s) n = n << 6 | (uint32_t)(at - digits);
    return n;
}

/* A content by what is different from another one: how long it is, and then parts of the other one, 12@34, or of its own, 5:Hello. The last
 * is a sum of all that has come of it: 7; */
static char *changed_by(const char *was, size_t before, const char *delta, size_t size, size_t *n)
{
    const char *s = delta, *end = delta + size;
    const size_t all = number(&s, end);
    size_t done = 0;
    uint32_t sum = 0;
    char *to;
    if (s == end || *s++ != '\n' || all > MOST) return NULL;
    to = malloc(all + 1);
    if (!to) abort();
    while (s < end) {
        const size_t some = number(&s, end);
        const char what = s < end ? *s++ : 0;
        if (what == '@') {
            const size_t from = number(&s, end);
            if (s == end || *s++ != ',' || all - done < some || from > before || before - from < some) break;
            memcpy(to + done, was + from, some);
        } else if (what == ':') {
            if (all - done < some || (size_t)(end - s) < some) break;
            memcpy(to + done, s, some);
            s += some;
        } else {
            for (size_t i = 0; i < done; i++) sum += (uint32_t)(unsigned char)to[i] << (3 - i % 4) * 8;
            if (what != ';' || done != all || (uint32_t)some != sum) break;
            to[*n = all] = 0;
            return to;
        }
        done += some;
    }
    free(to);
    return NULL;
}

static char *content_of(fossil *f, int64_t rid, int deep, size_t *size)
{
    static const char sql[] = "SELECT content, srcid FROM blob LEFT JOIN delta USING (rid) WHERE rid = ?1 AND size >= 0";
    sqlite3_stmt *st = NULL;
    int64_t from = 0;
    char *s = NULL;
    size_t n = 0;
    if (deep < DEEPEST && sqlite3_prepare_v2(f->db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_bind_int64(st, 1, rid) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW) {
        const unsigned char *bytes = sqlite3_column_blob(st, 0);
        const size_t packed = (size_t)sqlite3_column_bytes(st, 0);
        from = sqlite3_column_int64(st, 1);
        n = packed > 4 ? (size_t)bytes[0] << 24 | (size_t)bytes[1] << 16 | (size_t)bytes[2] << 8 | bytes[3] : (size_t)MOST + 1;
        if (n <= MOST) {
            s = malloc(n + 1);
            if (!s) abort();
            s[n] = 0;
            if (!unpack_zlib(bytes + 4, packed - 4, s, n)) {
                free(s);
                s = NULL;
            }
        }
    }
    sqlite3_finalize(st);
    if (s && from) {
        size_t before = 0;
        char *was = content_of(f, from, deep + 1, &before), *delta = s;
        s = was ? changed_by(was, before, delta, n, &n) : NULL;
        free(was);
        free(delta);
    }
    *size = n;
    return s;
}

char *fossil_content(fossil *f, const char *hash, size_t *size)
{
    const char *const parameters[] = {hash};
    char *rid = ask_text(f->db, "SELECT rid FROM blob WHERE uuid = ?1", 1, parameters), *s = NULL, is[65];
    size_t n = 0;
    if (rid) s = content_of(f, atoll(rid), 0, &n);
    free(rid);
    if (s && strlen(hash) == 64) {                 /* An older name is a SHA-1, which nothing is made of here. */
        hash_sha3(s, n, is);
        if (strcmp(is, hash)) {
            free(s);
            s = NULL;
        }
    }
    if (size) *size = n;
    return s;
}

/* ---- the artifacts ---- */

/* What is one word there can have spaces and lines in it, and has these signs for them. */
static const char apart[] = " \n\t\r\v\f\\", signs[] = "sntrvf\\";

static void append_word(sqlite3_str *to, const char *s)
{
    for (; *s; s++) {
        const char *at = strchr(apart, *s);
        if (at) sqlite3_str_appendchar(to, 1, '\\');
        sqlite3_str_appendchar(to, 1, at ? signs[at - apart] : *s);
    }
}

static char *plain(char *word)
{
    char *to = word;
    for (const char *s = word; *s; s++) {
        const char *at = *s == '\\' && s[1] ? strchr(signs, *++s) : NULL;
        *to++ = at ? apart[at - signs] : *s;
    }
    *to = 0;
    return word;
}

static bool is_name(const char *s)
{
    const size_t n = strspn(s, "0123456789abcdef");
    return !s[n] && (n == 40 || n == 64);
}

/* An artifact is a text of lines, each a card: a letter, and then its words, with a space before each. The last is Z, with an MD5 of all
 * the lines before it. Everything else is the content of a file. */
static bool is_artifact(const char *s, size_t n)
{
    char sum[33];
    if (n < 36 || s[0] < 'A' || s[0] > 'Z' || s[1] != ' ' || strlen(s) != n || s[n - 1] != '\n' || strncmp(s + n - 36, "\nZ ", 3)) return false;
    hash_md5(s, n - 35, sum);
    return !strncmp(sum, s + n - 33, 32);
}

typedef struct { char kind, *word[4]; } card;      /* "" for a word that isn't there */

static bool next_card(char **at, card *c)
{
    char *s = *at, *end = strchr(s, '\n');
    if (!end) return false;
    *end = 0;
    *at = end + 1;
    c->kind = *s;
    for (int i = 0; i < 4; i++) {
        s = strchr(s, ' ');
        if (s) *s++ = 0;
        else s = end;
        c->word[i] = s;
    }
    return true;
}

/* While the repository is read: a check-in with the names of others, and a comment that somebody has changed later */
typedef struct { fossil_checkin it; char parent[65], baseline[65]; } found;
typedef struct { char of[65], at[24], *comment; } change;
typedef struct { found *list; int n; change *changes; int changed; } reading;

void fossil_put(fossil_checkin *c, const char *name, const char *hash, char mode)
{
    int at = 0;
    bool there;
    while (at < c->n && strcmp(c->files[at].name, name) < 0) at++;
    there = at < c->n && !strcmp(c->files[at].name, name);
    if (!hash) {
        if (!there) return;
        free(c->files[at].name);
        memmove(c->files + at, c->files + at + 1, (size_t)(--c->n - at) * sizeof *c->files);
        return;
    }
    if (!there) {
        c->files = realloc(c->files, (size_t)(c->n + 1) * sizeof *c->files);
        if (!c->files) abort();
        memmove(c->files + at + 1, c->files + at, (size_t)(c->n++ - at) * sizeof *c->files);
        c->files[at].name = copy_of(name);
    }
    snprintf(c->files[at].hash, sizeof c->files[at].hash, "%.64s", hash);
    c->files[at].mode = mode == 'x' || mode == 'l' ? mode : 0;
}

void fossil_drop(fossil_checkin *c)
{
    for (int k = 0; k < c->n; k++) free(c->files[k].name);
    free(c->files);
    free(c->comment);
    free(c->branch);
    memset(c, 0, sizeof *c);
}

static void read_artifact(reading *r, const char *hash, char *s)
{
    char kinds[27] = "";
    for (const char *at = s; *at; at = strchr(at, '\n') + 1)
        if (*at >= 'A' && *at <= 'Z') kinds[*at - 'A'] = 1;
        else return;
    for (const char *no = "AEGHIJKLMW"; *no; no++)
        if (kinds[*no - 'A']) return;              /* a page of the wiki, a ticket, or another thing that isn't here */
    if (kinds['B' - 'A'] || kinds['C' - 'A'] || kinds['F' - 'A'] || kinds['P' - 'A'] || kinds['R' - 'A']) {
        found *now;
        card c;
        if (!(r->n & (r->n - 1))) {
            r->list = realloc(r->list, (size_t)(r->n ? r->n * 2 : 1) * sizeof *r->list);
            if (!r->list) abort();
        }
        now = &r->list[r->n++];
        memset(now, 0, sizeof *now);
        snprintf(now->it.hash, sizeof now->it.hash, "%.64s", hash);
        while (next_card(&s, &c)) {
            if (c.kind == 'B') snprintf(now->baseline, sizeof now->baseline, "%.64s", c.word[0]);
            else if (c.kind == 'C' && !now->it.comment) now->it.comment = copy_of(plain(c.word[0]));
            else if (c.kind == 'D') snprintf(now->it.at, sizeof now->it.at, "%.23s", c.word[0]);
            else if (c.kind == 'P') snprintf(now->parent, sizeof now->parent, "%.64s", c.word[0]);
            else if (c.kind == 'T' && !strcmp(c.word[0], "*branch") && !strcmp(c.word[1], "*") && !now->it.branch) now->it.branch = copy_of(plain(c.word[2]));
            /* With a baseline a file without a content is one that has gone. That is noted until the baseline is here: complete(). */
            else if (c.kind == 'F' && (is_name(c.word[1]) || now->baseline[0])) fossil_put(&now->it, plain(c.word[0]), is_name(c.word[1]) ? c.word[1] : "", c.word[2][0]);
        }
    } else {
        char at[24] = "";
        card c;
        while (next_card(&s, &c)) {
            if (c.kind == 'D') snprintf(at, sizeof at, "%.23s", c.word[0]);
            if (c.kind != 'T' || strcmp(c.word[0], "+comment") || !is_name(c.word[1])) continue;
            r->changes = realloc(r->changes, (size_t)(r->changed + 1) * sizeof *r->changes);
            if (!r->changes) abort();
            snprintf(r->changes[r->changed].of, 65, "%.64s", c.word[1]);
            memcpy(r->changes[r->changed].at, at, sizeof at);
            r->changes[r->changed++].comment = copy_of(plain(c.word[2]));
        }
    }
}

static int by_time(const void *a, const void *b)
{
    const found *x = a, *y = b;
    const int by = strcmp(x->it.at, y->it.at);
    return by ? by : strcmp(x->it.hash, y->it.hash);
}

static int place_of(const reading *r, const char *hash)
{
    for (int i = 0; hash[0] && i < r->n; i++)
        if (!strcmp(r->list[i].it.hash, hash)) return i;
    return -1;
}

/* All that there is in the baseline, and then what is different */
static void complete(reading *r, found *now, int deep)
{
    const int from = place_of(r, now->baseline);
    fossil_checkin differs = {.files = now->it.files, .n = now->it.n};
    now->baseline[0] = 0;
    if (from < 0 || deep > 2) return;
    if (r->list[from].baseline[0]) complete(r, &r->list[from], deep + 1);
    now->it.files = NULL;
    now->it.n = 0;
    for (int i = 0; i < r->list[from].it.n; i++) fossil_put(&now->it, r->list[from].it.files[i].name, r->list[from].it.files[i].hash, r->list[from].it.files[i].mode);
    for (int i = 0; i < differs.n; i++) fossil_put(&now->it, differs.files[i].name, differs.files[i].hash[0] ? differs.files[i].hash : NULL, differs.files[i].mode);
    fossil_drop(&differs);
}

static void forget(fossil *f)
{
    for (int i = 0; i < f->n; i++) fossil_drop(&f->list[i]);
    free(f->list);
    f->list = NULL;
    f->n = 0;
}

static bool read_all(fossil *f)
{
    reading r = {NULL, 0, NULL, 0};
    sqlite3_stmt *st = NULL;
    bool good = sqlite3_prepare_v2(f->db, "SELECT rid, uuid FROM blob WHERE size > 0", -1, &st, NULL) == SQLITE_OK;
    int step = SQLITE_DONE;
    forget(f);
    while (good && (step = sqlite3_step(st)) == SQLITE_ROW) {
        size_t n = 0;
        char *s = content_of(f, sqlite3_column_int64(st, 0), 0, &n);
        if (s && is_artifact(s, n)) read_artifact(&r, (const char *)sqlite3_column_text(st, 1), s);
        free(s);
    }
    good = good && step == SQLITE_DONE;
    if (!good) failed(f, NULL);
    sqlite3_finalize(st);
    for (int i = 0; i < r.n; i++)
        if (r.list[i].baseline[0]) complete(&r, &r.list[i], 0);
    if (r.n) qsort(r.list, (size_t)r.n, sizeof *r.list, by_time);
    /* If a clock was wrong, one can be older than the one that it goes on from. */
    for (int i = 0, moves = 0; i < r.n && moves < r.n * 20; i++) {
        const int parent = place_of(&r, r.list[i].parent);
        if (parent > i) {
            const found it = r.list[i];
            memmove(r.list + i, r.list + i + 1, (size_t)(parent - i) * sizeof it);
            r.list[parent] = it;
            i--;
            moves++;
        }
    }
    f->list = r.n ? malloc((size_t)r.n * sizeof *f->list) : NULL;
    if (r.n && !f->list) abort();
    f->n = r.n;
    for (int i = 0; i < r.n; i++) {
        fossil_checkin *it = &f->list[i];
        const char *latest = "";
        const int parent = place_of(&r, r.list[i].parent);
        *it = r.list[i].it;
        it->parent = parent < i ? parent : -1;
        if (!it->branch) it->branch = copy_of(it->parent >= 0 ? f->list[it->parent].branch : "trunk");
        if (!it->comment) it->comment = copy_of("");
        for (int k = 0; k < r.changed; k++)
            if (!strcmp(r.changes[k].of, it->hash) && strcmp(r.changes[k].at, latest) >= 0) {
                latest = r.changes[k].at;
                free(it->comment);
                it->comment = copy_of(r.changes[k].comment);
            }
    }
    for (int k = 0; k < r.changed; k++) free(r.changes[k].comment);
    free(r.changes);
    free(r.list);
    f->version = ask_number(f->db, "PRAGMA data_version", 0);
    return good;
}

const fossil_file *fossil_has(const fossil_checkin *c, const char *name)
{
    for (int i = 0; i < c->n; i++)
        if (!strcmp(c->files[i].name, name)) return &c->files[i];
    return NULL;
}

/* ---- the file ---- */

bool fossil_open(fossil *f, const char *path, bool make)
{
    const int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_NOMUTEX | (make ? SQLITE_OPEN_CREATE : 0);
    char *error = NULL;
    bool good;
    memset(f, 0, sizeof *f);
    good = sqlite3_open_v2(path ? path : ":memory:", &f->db, flags, NULL) == SQLITE_OK || failed(f, NULL);
    if (good) sqlite3_busy_timeout(f->db, 3000);
    if (good && make && !ask_number(f->db, "SELECT count(*) FROM sqlite_master", 1)) {
        good = sqlite3_exec(f->db, "BEGIN IMMEDIATE", NULL, NULL, &error) == SQLITE_OK;
        /* Another program may have been faster. */
        if (good && !ask_number(f->db, "SELECT count(*) FROM sqlite_master", 1)) good = sqlite3_exec(f->db, tables, NULL, NULL, &error) == SQLITE_OK;
        if (!good) failed(f, error);
        if (!sqlite3_get_autocommit(f->db)) sqlite3_exec(f->db, good ? "COMMIT" : "ROLLBACK", NULL, NULL, NULL);
    }
    sqlite3_free(error);
    if (good && ask_number(f->db, "SELECT count(*) FROM sqlite_master WHERE type = 'table' AND name IN ('blob', 'delta', 'rcvfrom', 'user', 'config')", 0) != 5)
        good = failed(f, sqlite3_errcode(f->db) == SQLITE_NOTADB ? NULL : "the file is not a repository of Fossil");
    good = good && read_all(f);
    if (!good) {
        const fossil why = *f;
        fossil_close(f);
        memcpy(f->error, why.error, sizeof f->error);
    }
    return good;
}

void fossil_close(fossil *f)
{
    forget(f);
    sqlite3_close(f->db);
    memset(f, 0, sizeof *f);
}

bool fossil_look(fossil *f)
{
    if (!f->db || ask_number(f->db, "PRAGMA data_version", 0) == f->version) return false;
    read_all(f);
    return true;
}

void fossil_for_readers(fossil *f)
{
    if (f->db) sqlite3_exec(f->db, READERS, NULL, NULL, NULL);
}

bool fossil_begin(fossil *f)
{
    f->received = 0;
    f->error[0] = 0;
    if (sqlite3_exec(f->db, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) return failed(f, NULL);
    if (ask_number(f->db, "PRAGMA data_version", 0) != f->version) read_all(f);
    return true;
}

bool fossil_end(fossil *f, bool good)
{
    if (good && f->received) good = sqlite3_exec(f->db, "DELETE FROM config WHERE name = 'aux-schema'", NULL, NULL, NULL) == SQLITE_OK || failed(f, NULL);
    if (good) good = sqlite3_exec(f->db, "COMMIT", NULL, NULL, NULL) == SQLITE_OK || failed(f, NULL);
    if (!good) {
        if (!sqlite3_get_autocommit(f->db)) sqlite3_exec(f->db, "ROLLBACK", NULL, NULL, NULL);
        read_all(f);
    }
    f->received = 0;
    return good;
}

bool fossil_add(fossil *f, const char *content, size_t size, char hash[65])
{
    static const char sql[] = "INSERT INTO blob (rcvid, size, uuid, content) VALUES (?1, ?2, ?3, ?4) "
                              "ON CONFLICT (uuid) DO UPDATE SET rcvid = excluded.rcvid, size = excluded.size, content = excluded.content WHERE size < 0";
    sqlite3_stmt *st = NULL;
    unsigned char *packed, *all;
    size_t n;
    bool good;
    if (!f->received) {
        good = sqlite3_exec(f->db, "INSERT OR IGNORE INTO user (login, pw, cap, info) VALUES ('" BY "', '', '', 'The Builder at the desk');"
                                   "INSERT INTO rcvfrom (uid, mtime) SELECT uid, julianday('now') FROM user WHERE login = '" BY "'", NULL, NULL, NULL) == SQLITE_OK;
        if (!good) return failed(f, NULL);
        f->received = sqlite3_last_insert_rowid(f->db);
    }
    hash_sha3(content, size, hash);
    packed = pack_zlib(content, size, &n);
    all = malloc(n + 4);
    if (!all) abort();
    for (int i = 0; i < 4; i++) all[i] = (unsigned char)(size >> (3 - i) * 8);
    memcpy(all + 4, packed, n);
    free(packed);
    good = sqlite3_prepare_v2(f->db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_bind_int64(st, 1, f->received) == SQLITE_OK
           && sqlite3_bind_int64(st, 2, (sqlite3_int64)size) == SQLITE_OK && sqlite3_bind_text(st, 3, hash, -1, SQLITE_STATIC) == SQLITE_OK
           && sqlite3_bind_blob(st, 4, all, (int)n + 4, SQLITE_STATIC) == SQLITE_OK && sqlite3_step(st) == SQLITE_DONE;
    if (!good) failed(f, NULL);
    sqlite3_finalize(st);
    free(all);
    return good;
}

/* An MD5 of all files, with their names and sizes. A check-in can do without it, and does if one of them isn't here. */
static bool sum_of(fossil *f, const fossil_checkin *c, char sum[33])
{
    sqlite3_str *all = sqlite3_str_new(f->db);
    bool good = true;
    for (int i = 0; i < c->n && good; i++) {
        size_t size = 0;
        char *content = fossil_content(f, c->files[i].hash, &size);
        good = content != NULL;
        sqlite3_str_appendf(all, "%s %lld\n", c->files[i].name, (long long)size);
        if (good) sqlite3_str_append(all, content, (int)size);
        free(content);
    }
    good = good && !sqlite3_str_errcode(all);
    if (good) hash_md5(sqlite3_str_value(all), (size_t)sqlite3_str_length(all), sum);
    sqlite3_free(sqlite3_str_finish(all));
    return good;
}

int fossil_check_in(fossil *f, fossil_checkin *c, int parent, const char *branch, const char *comment)
{
    static const char now[] = "SELECT strftime('%Y-%m-%dT%H:%M:%f', max(julianday('now'), coalesce(julianday(?1), 0) + 0.002 / 86400))";
    const fossil_checkin *before = parent >= 0 ? &f->list[parent] : NULL;
    const char *const parameters[] = {before ? before->at : ""};
    const char *begins = branch || before ? branch : "trunk";
    sqlite3_str *it = sqlite3_str_new(f->db);
    char *at = ask_text(f->db, now, 1, parameters), *text, sum[33];
    bool good;
    c->parent = parent;
    c->comment = copy_of(comment[0] ? comment : "(no comment)");           /* Fossil takes none without. */
    c->branch = copy_of(begins ? begins : before->branch);
    snprintf(c->at, sizeof c->at, "%s", at ? at : "");
    sqlite3_str_appendall(it, "C ");
    append_word(it, c->comment);
    sqlite3_str_appendf(it, "\nD %s\n", c->at);
    for (int i = 0; i < c->n; i++) {
        sqlite3_str_appendall(it, "F ");
        append_word(it, c->files[i].name);
        sqlite3_str_appendf(it, " %s%s%.1s\n", c->files[i].hash, c->files[i].mode ? " " : "", &c->files[i].mode);
    }
    if (before) sqlite3_str_appendf(it, "P %s\n", before->hash);
    if (sum_of(f, c, sum)) sqlite3_str_appendf(it, "R %s\n", sum);
    if (begins) {
        sqlite3_str_appendall(it, "T *branch * ");
        append_word(it, begins);
        sqlite3_str_appendall(it, "\nT *sym-");
        append_word(it, begins);
        sqlite3_str_appendall(it, " *\n");
        if (before && strcmp(before->branch, begins)) {
            sqlite3_str_appendall(it, "T -sym-");
            append_word(it, before->branch);
            sqlite3_str_appendall(it, " *\n");
        }
    }
    sqlite3_str_appendall(it, "U " BY "\n");
    good = at && !sqlite3_str_errcode(it);
    if (good) {
        hash_md5(sqlite3_str_value(it), (size_t)sqlite3_str_length(it), sum);
        sqlite3_str_appendf(it, "Z %s\n", sum);
    }
    text = sqlite3_str_finish(it);
    good = good && text && fossil_add(f, text, strlen(text), c->hash);
    sqlite3_free(text);
    free(at);
    if (!good) {
        fossil_drop(c);
        return -1;
    }
    f->list = realloc(f->list, (size_t)(f->n + 1) * sizeof *f->list);
    if (!f->list) abort();
    f->list[f->n] = *c;
    memset(c, 0, sizeof *c);
    return f->n++;
}
