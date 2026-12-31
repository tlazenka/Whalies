/*
 * Checkpoints of the interface (see checkpoint.h).
 */
#include "checkpoint.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ask.h"
#include "pack.h"

#define CAME "shipped"                             /* the branch of what the programs have brought */
#define MAIN "trunk"                               /* the first one of what has been changed. In Fossil it is what somebody gets who says nothing else. */

struct ui_document {
    char file[60];                                 /* adalove.json */
    char *text, *came;                             /* as it is now, and as it came */
    char hash[65], came_hash[65];
};

/* ---- the documents ---- */

static void next_line(sqlite3_str *to, int deep)
{
    sqlite3_str_appendchar(to, 1, '\n');
    sqlite3_str_appendchar(to, deep * 2, ' ');
}

/* What SQLite's json() gives, which has no space that isn't in a text, with a line for each value. The same document always has the same
 * text then, whatever it looked like in its file. */
static char *in_lines(const char *json)
{
    sqlite3_str *to = sqlite3_str_new(NULL);
    int deep = 0;
    char *made, *copy;
    for (const char *s = json; *s; s++) {
        if (*s == '"') {
            const char *end = s + 1;
            while (*end && *end != '"') end += *end == '\\' && end[1] ? 2 : 1;
            sqlite3_str_append(to, s, (int)(end - s) + 1);
            if (!*end) break;
            s = end;
        } else if ((*s == '{' && s[1] == '}') || (*s == '[' && s[1] == ']')) {
            sqlite3_str_append(to, s++, 2);
        } else {
            if (*s == '}' || *s == ']') next_line(to, --deep);
            sqlite3_str_appendchar(to, 1, *s);
            if (*s == '{' || *s == '[') next_line(to, ++deep);
            else if (*s == ',') next_line(to, deep);
            else if (*s == ':') sqlite3_str_appendchar(to, 1, ' ');
        }
    }
    sqlite3_str_appendchar(to, 1, '\n');
    made = sqlite3_str_finish(to);
    if (!made) abort();
    copy = copy_of(made);
    sqlite3_free(made);
    return copy;
}

static void forget_documents(checkpoints *c)
{
    for (int i = 0; i < c->documents; i++) {
        free(c->now[i].text);
        free(c->now[i].came);
    }
    free(c->now);
    c->now = NULL;
    c->documents = 0;
}

static void read_documents(checkpoints *c)
{
    static const char named[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";
    sqlite3_stmt *st = NULL;
    forget_documents(c);
    if (sqlite3_prepare_v2(c->log, "SELECT id, json(document), json(shipped) FROM main.ui ORDER BY id", -1, &st, NULL) == SQLITE_OK)
        while (sqlite3_step(st) == SQLITE_ROW) {
            const char *id = (const char *)sqlite3_column_text(st, 0), *is = (const char *)sqlite3_column_text(st, 1), *came = (const char *)sqlite3_column_text(st, 2);
            ui_document *d;
            if (!id || !is || !came || !id[0] || id[strspn(id, named)] || strlen(id) > sizeof d->file - 6) continue;       /* It has to be the name of a file. */
            c->now = realloc(c->now, (size_t)(c->documents + 1) * sizeof *c->now);
            if (!c->now) abort();
            d = &c->now[c->documents++];
            snprintf(d->file, sizeof d->file, "%s.json", id);
            d->came = in_lines(came);
            hash_sha3(d->came, strlen(d->came), d->came_hash);
            d->text = strcmp(is, came) ? in_lines(is) : copy_of(d->came);
            if (strcmp(is, came)) hash_sha3(d->text, strlen(d->text), d->hash);
            else memcpy(d->hash, d->came_hash, sizeof d->hash);
        }
    sqlite3_finalize(st);
}

static bool is_as_it_came(const ui_document *d) { return !strcmp(d->hash, d->came_hash); }

/* A program has brought that file like this, now or at an earlier time. */
static bool came_so(const checkpoints *c, const char *file, const char *hash)
{
    for (int i = 0; i < c->repository.n; i++) {
        const fossil_file *it = strcmp(c->repository.list[i].branch, CAME) ? NULL : fossil_has(&c->repository.list[i], file);
        if (it && !strcmp(it->hash, hash)) return true;
    }
    return false;
}

/* To restore this check-in wouldn't change the document. One that it doesn't have would be as it came. */
static bool is_same(const checkpoints *c, const ui_document *d, const fossil_checkin *then)
{
    const fossil_file *it = fossil_has(then, d->file);
    if (it && !strcmp(it->hash, d->hash)) return true;
    return is_as_it_came(d) && (!it || came_so(c, d->file, it->hash));
}

/* ---- the repository ---- */

static bool is_open(checkpoints *c, bool make)
{
    const char *slash;
    if (c->repository.db) return true;
    if (!make) {
        FILE *there = c->path[0] ? fopen(c->path, "rb") : NULL;
        if (!there) return false;
        fclose(there);
    }
    c->error[0] = 0;
    if (fossil_open(&c->repository, c->path[0] ? c->path : NULL, make)) return true;
    slash = strrchr(c->path, '/');
    snprintf(c->error, sizeof c->error, "%.50s: %s", slash ? slash + 1 : c->path, c->repository.error);
    return false;
}

int checkpoint_find(const checkpoints *c, const char *name)
{
    for (int i = 0; name[0] && i < c->n; i++)
        if (!strcmp(c->list[i].name, name)) return i;
    return -1;
}

/* The list, and what there is now in it */
static void make_list(checkpoints *c)
{
    const fossil *f = &c->repository;
    int same = -1, came = -1;
    free(c->list);
    c->list = f->n ? calloc((size_t)f->n, sizeof *c->list) : NULL;
    if (f->n && !c->list) abort();
    c->n = f->n;
    c->rails = 0;
    for (int i = 0; i < f->n; i++) {
        checkpoint *it = &c->list[i];
        const char *const parameters[] = {f->list[i].at};
        char *at = ask_text(f->db, "SELECT strftime('%Y-%m-%d %H:%M', ?1, 'localtime')", 1, parameters), *today = ask_text(f->db, "SELECT date('now', 'localtime')", 0, NULL);
        bool first = f->list[i].parent >= 0;
        snprintf(it->name, sizeof it->name, "%.10s", f->list[i].hash);
        snprintf(it->at, sizeof it->at, "%.16s", at ? at : "");
        snprintf(it->when, sizeof it->when, "%.10s", today && !strncmp(it->at, today, 10) ? it->at + 11 : it->at);
        free(at);
        free(today);
        it->comment = f->list[i].comment;
        it->parent = f->list[i].parent;
        /* The first that goes on from another one stays on its line, and any other has one of its own. */
        for (int k = 0; k < i; k++) first = first && c->list[k].parent != it->parent;
        it->rail = first ? c->list[it->parent].rail : c->rails++;
        for (int k = 0; k < c->documents; k++) it->differs += !is_same(c, &c->now[k], &f->list[i]);
        if (!it->differs) same = i;
        if (!strcmp(f->list[i].branch, CAME)) came = i;
    }
    c->base = checkpoint_find(c, c->named);
    if (c->base < 0) c->base = same >= 0 ? same : came;            /* None is known, or one that isn't here. */
    c->changed = 0;
    if (c->base >= 0) c->changed = c->list[c->base].differs;
    else
        for (int k = 0; k < c->documents; k++) c->changed += !is_as_it_came(&c->now[k]);
}

bool checkpoints_look(checkpoints *c, bool changed)
{
    const bool was_open = c->repository.db != NULL;
    bool news = !was_open && is_open(c, false);
    if (changed || !c->now) {
        read_documents(c);
        news = true;
    }
    if (was_open && fossil_look(&c->repository)) news = true;
    if (news) make_list(c);
    return news;
}

void checkpoint_goes_on(checkpoints *c, const char *name)
{
    snprintf(c->named, sizeof c->named, "%s", name);
    if (c->now) make_list(c);
}

/* What the function checkpoint() gives. Without such a checkpoint it is an error, as NULL would put everything back that has been changed. */
static void was_then(sqlite3_context *context, int n, sqlite3_value **values)
{
    checkpoints *c = sqlite3_user_data(context);
    const char *name = (const char *)sqlite3_value_text(values[0]), *id = (const char *)sqlite3_value_text(values[1]);
    const fossil_checkin *then = NULL;
    const fossil_file *it;
    char file[80], *content, *json;
    (void)n;
    if (!name || !id) return;
    is_open(c, false);
    for (int i = 0; strlen(name) >= 4 && i < c->repository.n; i++)
        if (!strncmp(c->repository.list[i].hash, name, strlen(name))) then = &c->repository.list[i];
    if (!then) {
        sqlite3_result_error(context, "there is no checkpoint with this name", -1);
        return;
    }
    snprintf(file, sizeof file, "%s.json", id);
    it = fossil_has(then, file);
    if (!it || came_so(c, file, it->hash)) return;
    content = fossil_content(&c->repository, it->hash, NULL);
    json = content ? ask_text(c->repository.db, "SELECT json(?1)", 1, (const char *const[]){content}) : NULL;
    free(content);
    if (json) sqlite3_result_text(context, json, -1, free);
    else sqlite3_result_error(context, "a document of this checkpoint can't be read", -1);
}

void checkpoints_begin(checkpoints *c, sqlite3 *log, const char *path)
{
    memset(c, 0, sizeof *c);
    c->log = log;
    c->base = -1;
    snprintf(c->path, sizeof c->path, "%s", path ? path : "");
    sqlite3_create_function(log, "checkpoint", 2, SQLITE_UTF8 | SQLITE_DIRECTONLY, c, was_then, NULL, NULL);
}

void checkpoints_end(checkpoints *c)
{
    if (c->log) sqlite3_create_function(c->log, "checkpoint", 2, SQLITE_UTF8, NULL, NULL, NULL, NULL);
    forget_documents(c);
    fossil_close(&c->repository);
    free(c->list);
    memset(c, 0, sizeof *c);
    c->base = -1;
}

/* ---- what has been changed, in a few words ---- */

enum { NAMED = 3 };                                /* so many are named, and more are counted */
typedef struct { char name[NAMED][60], value[40], in[NAMED][60]; int names, values, documents; } difference;

/* The names on the way to a value, without those that all documents have: $."$defs".hit.properties.damage.title is hit.damage.title. What is
 * in a list is that list. True if it is. */
static bool name_of(const char *key, char *to, size_t size)
{
    static const char *const everywhere[] = {"x-ui", "theme", "$defs", "properties"};
    const char *s = key + strcspn(key, ".["), *from = "x-ui";
    size_t n = 0;
    int length = 4;
    to[0] = 0;
    while (*s == '.') {
        const bool quoted = *++s == '"';
        bool counts = true;
        from = s += quoted;
        length = (int)strcspn(s, quoted ? "\"" : ".[");
        s += length;
        s += quoted && *s;
        for (int i = 0; i < 4; i++) counts = counts && ((int)strlen(everywhere[i]) != length || strncmp(everywhere[i], from, (size_t)length));
        if (counts && n < size) n += (size_t)snprintf(to + n, size - n, "%s%.*s", n ? "." : "", length, from);
    }
    if (!to[0]) snprintf(to, size, "%.*s", length, from);
    return *s == '[';
}

static void add_difference(checkpoints *c, difference *d, const char *file, const char *was, const char *is)
{
    static const char sql[] =
        "WITH was AS MATERIALIZED (SELECT fullkey, type, atom FROM json_tree(?1) WHERE type NOT IN ('object', 'array')), "
        "is_now AS MATERIALIZED (SELECT fullkey, type, atom FROM json_tree(?2) WHERE type NOT IN ('object', 'array')) "
        "SELECT fullkey, (SELECT atom FROM is_now WHERE is_now.fullkey = it.fullkey), it.fullkey IN (SELECT fullkey FROM is_now) FROM "
        "(SELECT fullkey FROM (SELECT * FROM was EXCEPT SELECT * FROM is_now) UNION SELECT fullkey FROM (SELECT * FROM is_now EXCEPT SELECT * FROM was)) AS it";
    static const char simple[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 #.,-_";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(c->repository.db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_bind_text(st, 1, was, -1, SQLITE_STATIC) == SQLITE_OK
        && sqlite3_bind_text(st, 2, is, -1, SQLITE_STATIC) == SQLITE_OK)
        while (sqlite3_step(st) == SQLITE_ROW) {
            const char *value = (const char *)sqlite3_column_text(st, 1);
            char name[60];
            const bool listed = name_of((const char *)sqlite3_column_text(st, 0), name, sizeof name);
            int at = 0;
            d->value[0] = 0;
            /* Only if it is the one thing that is different, and short */
            if (!d->values++ && !listed) {
                if (!sqlite3_column_int(st, 2)) snprintf(d->value, sizeof d->value, " removed");
                else if (value && value[0] && strlen(value) <= 24 && !value[strspn(value, simple)]) snprintf(d->value, sizeof d->value, " %s", value);
            }
            while (at < d->names && at < NAMED && strcmp(d->name[at], name)) at++;
            if (at < d->names && at < NAMED) continue;
            if (d->names < NAMED) memcpy(d->name[d->names], name, sizeof name);
            d->names++;
        }
    sqlite3_finalize(st);
    if (d->documents < NAMED) snprintf(d->in[d->documents], sizeof *d->in, "%.*s", (int)strcspn(file, "."), file);
    d->documents++;
}

static void say_difference(const difference *d, char *to, size_t size)
{
    size_t n = 0;
#define ADD(...) (n += n < size ? (size_t)snprintf(to + n, size - n, __VA_ARGS__) : 0)
    if (d->names > NAMED) ADD("%d values", d->values);
    else
        for (int i = 0; i < d->names; i++) ADD("%s%s", i ? ", " : "", d->name[i]);
    ADD("%s%s", d->value, d->names ? " (" : "");
    if (d->documents > NAMED) ADD("%d documents", d->documents);
    else
        for (int i = 0; i < d->documents; i++) ADD("%s%s", i ? ", " : "", d->in[i]);
    if (d->names) ADD(")");
#undef ADD
}

/* ---- saving ---- */

static int latest_that_came(const checkpoints *c)
{
    for (int i = c->repository.n - 1; i >= 0; i--)
        if (!strcmp(c->repository.list[i].branch, CAME)) return i;
    return -1;
}

static void take_files(fossil_checkin *to, const fossil_checkin *from)
{
    for (int i = 0; i < from->n; i++) fossil_put(to, from->files[i].name, from->files[i].hash, from->files[i].mode);
}

/* What the programs bring now is there before anything that has been changed. Another file of the repository stays as it is, as another log
 * may have more documents. */
static bool keep_what_came(checkpoints *c)
{
    const int latest = latest_that_came(c);
    fossil_checkin with = {.n = 0};
    bool all = true, good = true;
    for (int i = 0; i < c->documents; i++) all = all && came_so(c, c->now[i].file, c->now[i].came_hash);
    if (all) return true;
    if (latest >= 0) take_files(&with, &c->repository.list[latest]);
    for (int i = 0; i < c->documents; i++) {
        char hash[65];
        good = good && fossil_add(&c->repository, c->now[i].came, strlen(c->now[i].came), hash);
        fossil_put(&with, c->now[i].file, c->now[i].came_hash, 0);
    }
    return fossil_check_in(&c->repository, &with, latest, latest < 0 ? CAME : NULL, "As shipped") >= 0 && good;
}

/* The name of the branch that begins with a check-in after that one, or NULL if it is the first to go on from there */
static const char *branch_after(const checkpoints *c, int parent, char *name, size_t size)
{
    const fossil *f = &c->repository;
    bool first = strcmp(f->list[parent].branch, CAME) != 0, taken = true;
    for (int i = 0; i < f->n; i++) first = first && (f->list[i].parent != parent || strcmp(f->list[i].branch, f->list[parent].branch));
    if (first) return NULL;
    for (int number = 1; taken; number++) {
        if (number > 1) snprintf(name, size, "branch-%d", number);
        else snprintf(name, size, "%s", MAIN);
        taken = false;
        for (int i = 0; i < f->n; i++) taken = taken || !strcmp(f->list[i].branch, name);
    }
    return name;
}

static int save(checkpoints *c, const char *base)
{
    fossil *f = &c->repository;
    fossil_checkin with = {.n = 0};
    difference d = {.names = 0};
    char comment[400], name[24];
    int parent = -1;
    if (!keep_what_came(c)) return -1;
    for (int i = 0; base[0] && i < f->n; i++)
        if (!strncmp(f->list[i].hash, base, strlen(base))) parent = i;
    if (parent < 0) parent = latest_that_came(c);
    take_files(&with, &f->list[parent]);
    for (int i = 0; i < c->documents; i++) {
        const ui_document *it = &c->now[i];
        const fossil_file *was = fossil_has(&f->list[parent], it->file);
        char hash[65], *before;
        if (!is_same(c, it, &f->list[parent])) {
            if (!fossil_add(f, it->text, strlen(it->text), hash)) {
                fossil_drop(&with);
                return -1;
            }
            before = was ? fossil_content(f, was->hash, NULL) : NULL;
            add_difference(c, &d, it->file, before ? before : it->came, it->text);
            free(before);
        }
        fossil_put(&with, it->file, it->hash, 0);
    }
    if (!d.documents) {                            /* It is as the programs have brought it, which is a checkpoint, too. */
        fossil_drop(&with);
        return parent;
    }
    say_difference(&d, comment, sizeof comment);
    return fossil_check_in(f, &with, parent, branch_after(c, parent, name, sizeof name), comment);
}

int checkpoint_save(checkpoints *c)
{
    char base[11] = "", name[11] = "";
    int saved;
    if (!is_open(c, true)) return -1;
    checkpoints_look(c, true);
    if (c->base >= 0 && !c->changed) return c->base;
    c->error[0] = 0;
    if (c->base >= 0) memcpy(base, c->list[c->base].name, sizeof base);
    saved = fossil_begin(&c->repository) ? save(c, base) : -1;
    if (saved >= 0) snprintf(name, sizeof name, "%.10s", c->repository.list[saved].hash);
    if (!sqlite3_get_autocommit(c->repository.db) && !fossil_end(&c->repository, saved >= 0)) saved = -1;
    if (saved < 0) snprintf(c->error, sizeof c->error, "%s", c->repository.error);
    else memcpy(c->named, name, sizeof name);
    make_list(c);
    return saved < 0 ? -1 : checkpoint_find(c, name);
}
