/*
 * The hub: what hub.toml and every project's project.toml say, held to the rules in POTSLOP/SLOP.MD, and written into the logs.
 *
 *     hub                                      the games, and what starts them
 *     hub check [--merge BASE]                 whether everything is as POTSLOP/SLOP.MD says, and every event is still in the logs as it was when this
 *                                              left BASE. With --merge also whether an agent has reviewed what has changed since then
 *     hub history [COMMIT]                     whether every event is still in the logs as it was at a commit, or else in any version of a log that git
 *                                              has here, and whether one came in long after its time
 *     hub sync                                 writes what the toml files say into the logs, what agents have suggested into POTSLOP/TODO.md, and
 *                                              the texts of Localizable.xcstrings for C
 *     hub log PROJECT|FILE                     a log as text
 *     hub sql QUERY                            asks what the toml files say: rules.sql has the tables
 *     hub take PROJECT SOURCE FOLDER           writes the files of a source into a folder
 *     hub gather FILE                          all logs in one file
 *     hub merge BASE OURS THEIRS               what is in either of two logs, for git: make hub-git
 *
 * These write into a log. An agent has the address of its session in HUB_SESSION, and its name in HUB_AGENT:
 *
 *     hub respond PROJECT ...                  what the agent has responded, from the standard input
 *     hub add PROJECT KIND NAME [--from SOURCE] [--says TEXT] --confirmed
 *     hub add PROJECT KIND --general           what the developer has added: character, object, environment, behavior, music or art. By its name
 *                                              if the developer has confirmed that it should be in the log, and otherwise in general
 *     hub remove PROJECT KIND NAME --confirmed what the developer has taken out again, of what the log has by its name
 *     hub put PROJECT SOURCE FILE              a file of a source that is not in the repository
 *     hub review [BASE]                        what has changed since BASE, for an agent to look through before a merge
 *     hub suggest PROJECT SOURCE augments|improves|corrects|replaces ABOUT TEXT
 *     hub reviewed BASE PROJECT ...            that this has been done: what came of it is on the standard input
 *     hub decide PROJECT SOURCE yes|no         what the developer has decided about a suggestion
 *
 * BASE is origin/develop if nothing else is said. The files that this reads are beside it: the schemas, rules.sql, logs.sql, sync.sql and log.sql.
 * What a log looks like is in Ada/lovelace/log/eventlog.sql, as for the games.
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L
#endif
#include <ctype.h>
#include <errno.h>
#include <glob.h>
#include <regex.h>
#include <sqlite3.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "sha256.h"
#include "tomlc17.h"

/* The folder with what somebody reads */
#define PAGES "POTSLOP/"

static sqlite3 *db;                    /* what the toml files say. The log at hand is attached to it as "log" */
static const char develop[] = "origin/develop";

/* ---- small things ---- */

static void stop(const char *format, ...)
{
    va_list values;
    va_start(values, format);
    fputs("hub: ", stderr);
    vfprintf(stderr, format, values);
    fputc('\n', stderr);
    va_end(values);
    exit(2);
}

typedef struct { char *s; size_t n, room; } text;

static void put(text *t, const char *s, size_t n)
{
    if (t->n + n + 1 > t->room) {
        t->room = (t->room + n + 64) * 2;
        t->s = realloc(t->s, t->room);
        if (!t->s) stop("there is no memory left");
    }
    memcpy(t->s + t->n, s, n);
    t->n += n;
    t->s[t->n] = 0;
}

static void puts_to(text *t, const char *s) { put(t, s, strlen(s)); }

static char *read_all(FILE *in, size_t *size)
{
    text t = {NULL, 0, 0};
    char some[65536];
    size_t n;
    put(&t, "", 0);
    while ((n = fread(some, 1, sizeof some, in)) > 0) put(&t, some, n);
    if (size) *size = t.n;
    return t.s;
}

/* A file with a 0 after it, or NULL if there is none */
static char *read_file(const char *path, size_t *size)
{
    struct stat info;
    char *all;
    FILE *in;
    if (stat(path, &info) || !S_ISREG(info.st_mode) || !(in = fopen(path, "rb"))) return NULL;
    all = read_all(in, size);
    fclose(in);
    return all;
}

/* ---- SQL ---- */

static void run(const char *format, ...)
{
    va_list values;
    char *sql;
    va_start(values, format);
    sql = sqlite3_vmprintf(format, values);
    va_end(values);
    if (!sql) stop("there is no memory left");
    if (sqlite3_exec(db, sql, NULL, NULL, NULL) != SQLITE_OK) stop("%s", sqlite3_errmsg(db));
    sqlite3_free(sql);
}

static void run_file(const char *path)
{
    char *sql = read_file(path, NULL);
    if (!sql) stop("%s is not there", path);
    if (sqlite3_exec(db, sql, NULL, NULL, NULL) != SQLITE_OK) stop("%s: %s", path, sqlite3_errmsg(db));
    free(sql);
}

/* The next row of a question, whose values are then in sqlite3_column_...(). False at the end. */
static sqlite3_stmt *ask(const char *format, ...)
{
    va_list values;
    sqlite3_stmt *st = NULL;
    char *sql;
    va_start(values, format);
    sql = sqlite3_vmprintf(format, values);
    va_end(values);
    if (!sql || sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) stop("%s", sqlite3_errmsg(db));
    sqlite3_free(sql);
    return st;
}

static bool next(sqlite3_stmt *st)
{
    const int status = sqlite3_step(st);
    if (status == SQLITE_ROW) return true;
    if (status != SQLITE_DONE) stop("%s", sqlite3_errmsg(db));
    sqlite3_finalize(st);
    return false;
}

static const char *word(sqlite3_stmt *st, int column)
{
    const char *s = (const char *)sqlite3_column_text(st, column);
    return s ? s : "";
}

static long long number(const char *format, ...)
{
    va_list values;
    char *sql;
    sqlite3_stmt *st;
    long long n = 0;
    va_start(values, format);
    sql = sqlite3_vmprintf(format, values);
    va_end(values);
    st = ask("%s", sql);
    sqlite3_free(sql);
    if (sqlite3_step(st) == SQLITE_ROW) n = sqlite3_column_int64(st, 0);
    sqlite3_finalize(st);
    return n;
}

/* ---- what SQL can ask of the files ---- */

static const char *path_of(sqlite3_value *value)
{
    const char *path = (const char *)sqlite3_value_text(value);
    return path ? path : "";
}

static void is_there(sqlite3_context *context, int n, sqlite3_value **value)
{
    struct stat info;
    (void)n;
    sqlite3_result_int(context, *path_of(value[0]) && !stat(path_of(value[0]), &info));
}

static void data_of(sqlite3_context *context, int n, sqlite3_value **value)
{
    size_t size;
    char *all = read_file(path_of(value[0]), &size);
    (void)n;
    if (!all) return;
    if (sqlite3_user_data(context)) sqlite3_result_text64(context, all, size, free, SQLITE_UTF8);
    else sqlite3_result_blob64(context, all, size, free);
}

static void digest_of(sqlite3_context *context, int n, sqlite3_value **value)
{
    char hex[65];
    const void *data = sqlite3_value_blob(value[0]);
    (void)n;
    if (sqlite3_value_type(value[0]) == SQLITE_NULL) return;
    sha256(data ? data : "", (size_t)sqlite3_value_bytes(value[0]), hex);
    sqlite3_result_text(context, hex, -1, SQLITE_TRANSIENT);
}

/* X REGEXP Y calls this with Y and X. The patterns are those of POSIX. */
static void is_like(sqlite3_context *context, int n, sqlite3_value **value)
{
    static char *last;
    static regex_t pattern;
    const char *wanted = (const char *)sqlite3_value_text(value[0]), *in = (const char *)sqlite3_value_text(value[1]);
    (void)n;
    if (!wanted || !in) return;
    if (!last || strcmp(last, wanted)) {
        if (last) regfree(&pattern);
        free(last);
        last = NULL;
        if (regcomp(&pattern, wanted, REG_EXTENDED | REG_NOSUB)) {
            sqlite3_result_error(context, "this is no pattern", -1);
            return;
        }
        last = malloc(strlen(wanted) + 1);
        if (!last) stop("there is no memory left");
        strcpy(last, wanted);
    }
    sqlite3_result_int(context, !regexec(&pattern, in, 0, NULL, 0));
}

/* What is filled in where a text is shown, in the order of what is filled in: "%2$@ and %1$lld" has "lld @". Xcode lets somebody give each a name
 * for Swift, as in %1$(count)lld. */
static void placeholders(sqlite3_context *context, int n, sqlite3_value **value)
{
    enum { MOST = 9 };
    char found[MOST][8] = {{0}}, all[MOST * 8 + 1] = "";
    const char *p = (const char *)sqlite3_value_text(value[0]);
    int next = 0;
    (void)n;
    for (p = p ? strchr(p, '%') : NULL; p; p = strchr(p, '%')) {
        int at, digits = 0;
        size_t kind;
        if (*++p == '%') {
            p++;
            continue;
        }
        at = sscanf(p, "%1d$%n", &at, &digits) == 1 && digits ? at - 1 : next++;
        p += digits;
        if (*p == '(' && strchr(p, ')')) p = strchr(p, ')') + 1;
        p += strspn(p, "-+ #0123456789.");
        kind = strspn(p, "hlqzjt");
        if (at < 0 || at >= MOST || !p[kind] || kind + 2 > sizeof found[0]) {
            sqlite3_result_text(context, "something that is no placeholder", -1, SQLITE_STATIC);
            return;
        }
        snprintf(found[at], sizeof found[at], "%.*s", (int)kind + 1, p);
        p += kind + 1;
    }
    for (int i = 0; i < MOST; i++)
        if (*found[i]) snprintf(all + strlen(all), sizeof all - strlen(all), "%s%s", *all ? " " : "", found[i]);
    sqlite3_result_text(context, all, -1, SQLITE_TRANSIENT);
}

/* A text as C has it between quotes. Apple's %@ is a text, which is %s in C, and there what is filled in has no name. */
static void in_c(sqlite3_context *context, int n, sqlite3_value **value)
{
    text t = {NULL, 0, 0};
    const char *p = (const char *)sqlite3_value_text(value[0]);
    bool fills_in = false;
    (void)n;
    if (!p) return;
    put(&t, "\"", 1);
    for (; *p; p++) {
        if (fills_in && *p == '(' && strchr(p, ')')) {
            p = strchr(p, ')');
            continue;
        }
        if (*p == '"' || *p == '\\') put(&t, "\\", 1);
        if (*p == '\n') puts_to(&t, "\\n");
        else put(&t, fills_in && *p == '@' ? "s" : p, 1);
        fills_in = *p == '%' ? !fills_in : fills_in && (isdigit((unsigned char)*p) || *p == '$');
    }
    put(&t, "\"", 1);
    sqlite3_result_text(context, t.s, (int)t.n, free);
}

/* ---- licences ----
 *
 * An SPDX expression: names with AND, OR and brackets. Whether it is allowed is 1, 0, or -1 for what the developer has not settled. An exception
 * after WITH only ever allows more, so it doesn't change the answer. */

static int alternatives(const char **p);

static bool follows(const char **p, const char *what)
{
    const size_t n = strlen(what);
    const char *q = *p + strspn(*p, " ");
    if (strncmp(q, what, n) || (isalpha((unsigned char)*what) && q[n] != ' ')) return false;
    *p = q + n;
    return true;
}

static int one_licence(const char **p)
{
    static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-+";
    const char *name;
    int allowed = -1;
    sqlite3_stmt *st;
    if (follows(p, "(")) {
        allowed = alternatives(p);
        follows(p, ")");
        return allowed;
    }
    *p += strspn(*p, " ");
    name = *p;
    *p += strspn(*p, letters);
    st = ask("SELECT json_extract(json, '$.licence.\"%.*w\".allowed') FROM doc WHERE kind = 'hub'", (int)(*p - name), name);
    if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_type(st, 0) != SQLITE_NULL) allowed = sqlite3_column_int(st, 0) != 0;
    sqlite3_finalize(st);
    if (follows(p, "WITH")) {
        *p += strspn(*p, " ");
        *p += strspn(*p, letters);
    }
    return allowed;
}

static int all_of_them(const char **p)
{
    int allowed = one_licence(p);
    while (follows(p, "AND")) {
        const int more = one_licence(p);
        allowed = !allowed || !more ? 0 : allowed < 0 || more < 0 ? -1 : 1;
    }
    return allowed;
}

static int alternatives(const char **p)
{
    int allowed = all_of_them(p);
    while (follows(p, "OR")) {
        const int other = all_of_them(p);
        allowed = allowed == 1 || other == 1 ? 1 : allowed < 0 || other < 0 ? -1 : 0;
    }
    return allowed;
}

static void licence_allowed(sqlite3_context *context, int n, sqlite3_value **value)
{
    const char *p = (const char *)sqlite3_value_text(value[0]);
    int allowed;
    (void)n;
    if (!p) return;
    allowed = alternatives(&p);
    if (allowed >= 0) sqlite3_result_int(context, allowed);
}

/* ---- TOML ----
 *
 * A toml file becomes JSON, which SQL can take apart, and the table line remembers where everything was. */

static void put_quoted(text *t, const char *s, size_t n)
{
    puts_to(t, "\"");
    for (size_t i = 0; i < n; i++) {
        char escape[8];
        if (s[i] == '"' || s[i] == '\\' || (unsigned char)s[i] < 0x20) put(t, escape, (size_t)snprintf(escape, sizeof escape, "\\u%04x", s[i]));
        else put(t, s + i, 1);
    }
    puts_to(t, "\"");
}

static void put_json(text *t, const char *doc, const char *place, toml_datum_t d)
{
    char number[64];
    run("INSERT OR IGNORE INTO line VALUES (%Q, %Q, %d)", doc, place, d.lineno);
    switch (d.type) {
    case TOML_STRING: put_quoted(t, d.u.str.ptr, (size_t)d.u.str.len); break;
    case TOML_INT64: put(t, number, (size_t)snprintf(number, sizeof number, "%lld", (long long)d.u.int64)); break;
    case TOML_FP64: put(t, number, (size_t)snprintf(number, sizeof number, "%.17g", d.u.fp64)); break;
    case TOML_BOOLEAN: puts_to(t, d.u.boolean ? "true" : "false"); break;
    case TOML_DATE:
        put(t, number, (size_t)snprintf(number, sizeof number, "\"%04d-%02d-%02d\"", d.u.ts.year, d.u.ts.month, d.u.ts.day));
        break;
    case TOML_ARRAY:
        puts_to(t, "[");
        for (int i = 0; i < d.u.arr.size; i++) {
            char *inner = sqlite3_mprintf("%s[%d]", place, i);
            if (i) puts_to(t, ",");
            put_json(t, doc, inner, d.u.arr.elem[i]);
            sqlite3_free(inner);
        }
        puts_to(t, "]");
        break;
    case TOML_TABLE:
        puts_to(t, "{");
        for (int i = 0; i < d.u.tab.size; i++) {
            char *inner = sqlite3_mprintf("%s%s%s", place, *place ? "." : "", d.u.tab.key[i]);
            if (i) puts_to(t, ",");
            put_quoted(t, d.u.tab.key[i], (size_t)d.u.tab.len[i]);
            puts_to(t, ":");
            put_json(t, doc, inner, d.u.tab.value[i]);
            sqlite3_free(inner);
        }
        puts_to(t, "}");
        break;
    default: puts_to(t, "\"a time\""); break;
    }
}

static bool read_toml(const char *name, const char *kind, const char *path)
{
    size_t size;
    char *all = read_file(path, &size);
    text json = {NULL, 0, 0};
    toml_result_t read;
    if (!all) return false;
    read = toml_parse(all, (int)size);
    if (!read.ok) stop("%s: %s", path, read.errmsg);
    put_json(&json, name, "", read.toptab);
    run("INSERT INTO doc (name, kind, path, json) VALUES (%Q, %Q, %Q, %Q)", name, kind, path, json.s);
    toml_free(read);
    free(json.s);
    free(all);
    return true;
}

/* ---- the repository ---- */

/* The files that a command names, each with a 0 at its end, into a table with one column. False if the command fails. */
static bool names_from(const char *command, const char *table)
{
    FILE *in = popen(command, "r");
    size_t size;
    char *all;
    sqlite3_stmt *st = ask("INSERT OR IGNORE INTO %s VALUES (?1)", table);
    if (!in) stop("%s: %s", command, strerror(errno));
    all = read_all(in, &size);
    for (char *p = all; p < all + size; p += strlen(p) + 1) {
        const char *name = strncmp(p, "./", 2) ? p : p + 2;
        sqlite3_bind_text(st, 1, name, -1, SQLITE_TRANSIENT);
        if (sqlite3_step(st) != SQLITE_DONE) stop("%s", sqlite3_errmsg(db));
        sqlite3_reset(st);
    }
    sqlite3_finalize(st);
    free(all);
    return pclose(in) == 0;
}

/* The first line that a command says, or "" */
static const char *said_by(const char *format, ...)
{
    static char line[4][200];
    static int at;
    va_list values;
    char command[1000], *to = line[at = (at + 1) % 4];
    FILE *in;
    va_start(values, format);
    vsnprintf(command, sizeof command, format, values);
    va_end(values);
    *to = 0;
    in = popen(command, "r");
    if (!in) stop("%s: %s", command, strerror(errno));
    if (fgets(to, sizeof line[0], in)) to[strcspn(to, "\n")] = 0;
    pclose(in);
    return to;
}

/* What git calls a commit goes into a command, so there must be nothing else in it. */
static const char *commit(const char *name)
{
    if (!*name || *name == '-' || name[strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._/@~^-")])
        stop("\"%s\" is no name of a commit", name);
    return name;
}

static char start[4096];               /* the folder that hub was started in */

static void go_to_the_top(void)
{
    struct stat info;
    char here[sizeof start];
    if (!getcwd(start, sizeof start)) stop("%s", strerror(errno));
    while (stat("hub.toml", &info)) {
        if (!getcwd(here, sizeof here) || !strcmp(here, "/") || chdir("..")) stop("there is no hub.toml here, or in a folder above");
    }
}

/* A path on the command line is from the folder that hub was started in, and not from the top. */
static const char *whole(const char *path)
{
    text t = {NULL, 0, 0};
    if (*path == '/') return path;
    puts_to(&t, start);
    puts_to(&t, "/");
    puts_to(&t, path);
    return t.s;
}

static void add_function(const char *name, int values, void (*what)(sqlite3_context *, int, sqlite3_value **), void *how)
{
    if (sqlite3_create_function_v2(db, name, values, SQLITE_UTF8 | SQLITE_DETERMINISTIC, how, what, NULL, NULL, NULL) != SQLITE_OK)
        stop("%s", sqlite3_errmsg(db));
}

static void open_hub(void)
{
    static const char *const schemas[] = {"hub", "project", "log"};
    static int as_text;
    const char *today = getenv("HUB_TODAY");             /* 2027-01-01, for the tests */
    sqlite3_stmt *st;
    if (sqlite3_open(":memory:", &db) != SQLITE_OK) stop("%s", sqlite3_errmsg(db));
    run("PRAGMA trusted_schema = ON");                   /* The views are its own, and may use the functions below. */
    add_function("is_there", 1, is_there, NULL);
    add_function("data_of", 1, data_of, NULL);
    add_function("text_of", 1, data_of, &as_text);
    add_function("sha256", 1, digest_of, NULL);
    add_function("regexp", 2, is_like, NULL);
    add_function("licence_allowed", 1, licence_allowed, NULL);
    add_function("placeholders", 1, placeholders, NULL);
    add_function("in_c", 1, in_c, NULL);
    run("CREATE TABLE doc (name TEXT PRIMARY KEY, kind TEXT, path TEXT, json TEXT);"
        "CREATE TABLE line (doc TEXT, place TEXT, line INTEGER, PRIMARY KEY (doc, place)) WITHOUT ROWID;"
        "CREATE TABLE schema (kind TEXT PRIMARY KEY, json TEXT);"
        "CREATE TABLE node (doc TEXT, id INTEGER, parent INTEGER, key, type TEXT, atom, value, PRIMARY KEY (doc, id)) WITHOUT ROWID;"
        "CREATE INDEX node_in ON node (doc, parent);"
        "CREATE TABLE listed (path TEXT PRIMARY KEY) WITHOUT ROWID;"
        "CREATE TABLE changed (path TEXT PRIMARY KEY) WITHOUT ROWID;"
        "CREATE TABLE mention (path TEXT, page TEXT, PRIMARY KEY (path, page)) WITHOUT ROWID;"
        "CREATE TABLE today (year INTEGER);"
        "CREATE TABLE self (project TEXT, source TEXT, agent TEXT, url TEXT, now REAL, session INTEGER);"
        "CREATE TABLE configuration_kind (kind TEXT PRIMARY KEY, pattern TEXT);"
        "CREATE TABLE language_of (ending TEXT PRIMARY KEY, name TEXT);"
        "INSERT INTO language_of VALUES ('c', 'C'), ('swift', 'Swift'), ('scala', 'Scala'), ('idr', 'Idris'), ('m', 'Objective-C'), ('mm', 'Objective-C'), ('py', 'Python'), "
        "('js', 'JavaScript'), ('mjs', 'JavaScript'), ('sql', 'SQL'), ('adb', 'Ada'), ('ads', 'Ada');"
        "INSERT INTO configuration_kind VALUES ('xcode', '%%.xcodeproj'), ('cmake', '%%/CMakeLists.txt'), ('compose', '%%compose.y%%ml'), ('docker', '%%/Dockerfile%%'), "
        "('sbt', '%%/build.sbt'), ('idris', '%%.ipkg'), ('swift', '%%/Package.swift'), ('make', '%%/Makefile');");
    run("INSERT INTO today VALUES (strftime('%%Y', %Q) + 0)", today ? today : "now");
    for (size_t i = 0; i < sizeof schemas / sizeof *schemas; i++) run("INSERT INTO schema VALUES (%Q, text_of('Hub/%s.schema.json'))", schemas[i], schemas[i]);
    /* What a $ref names goes to where it is, so that nothing after this has to follow one. */
    do {
        run("UPDATE schema SET json = (SELECT json_set(schema.json, ref.path, json(json_patch(json_extract(schema.json, '$' || replace(substr(ref.atom, 2), '/', '.')), "
            "json_remove(json_extract(schema.json, ref.path), '$.\"$ref\"')))) FROM json_tree(schema.json) AS ref WHERE ref.key = '$ref' LIMIT 1) "
            "WHERE EXISTS (SELECT 1 FROM json_tree(schema.json) AS ref WHERE ref.key = '$ref')");
    } while (sqlite3_changes(db));
    run_file("Hub/rules.sql");
    if (!read_toml("hub", "hub", "hub.toml")) stop("hub.toml can't be read");
    st = ask("SELECT one.value, one.value || '/project.toml' FROM doc, json_each(doc.json, '$.projects') AS one WHERE doc.kind = 'hub'");
    while (next(st)) {
        if (!read_toml(word(st, 0), "project", word(st, 1)))
            run("INSERT INTO finding (rule, what) VALUES (1, 'hub.toml lists the project ' || %Q || ', which has no project.toml')", word(st, 0));
    }
    run("INSERT INTO node SELECT doc.name, t.id, t.parent, t.key, t.type, t.atom, t.value FROM doc, json_tree(doc.json) AS t");
    if (!number("SELECT coalesce(json_valid(text_of('Localizable.xcstrings')), 1)")) stop("Localizable.xcstrings is no JSON");
    run_file("Hub/texts.sql");
}

/* The names of all files of the repository, without those that git ignores. Where there is no git, as in a container, it is what is there. */
static void list_files(void)
{
    if (names_from("git ls-files -z --cached --others --exclude-standard 2>/dev/null", "listed")) return;
    names_from("find . \\( -name .git -o -name build -o -name .build -o -name target -o -name node_modules \\) -prune -o -type f -print0", "listed");
}

/* The pages have their names in capitals, and other files name them, as this one does with POTSLOP/SLOP.MD. This finds which file names which. A
 * page names its neighbours without the folder, and so does the text of a link. README.md, in small letters, is that of something else. */
static void find_mentions(void)
{
    sqlite3_stmt *st = ask("SELECT path FROM listed WHERE path NOT LIKE 'Vendor/%%' AND path NOT LIKE '%%/tests/%%'");
    while (next(st)) {
        size_t size;
        char *all = read_file(word(st, 0), &size);
        if (all && !memchr(all, 0, size < 8000 ? size : 8000))        /* as git tells text from anything else */
            for (const char *end = strchr(all, '.'); end; end = strchr(end + 1, '.')) {
                const char *from = end;
                if (tolower((unsigned char)end[1]) != 'm' || tolower((unsigned char)end[2]) != 'd' || isalnum((unsigned char)end[3]) || end[3] == '_') continue;
                while (from > all && (isupper((unsigned char)from[-1]) || isdigit((unsigned char)from[-1]) || from[-1] == '-')) from--;
                if (end - from < 2 || !strncmp(from, "README.md", 9) || (from > all && from[-1] == '[' && !strncmp(end + 3, "](", 2))) continue;
                if (from - all >= (long)strlen(PAGES) && !strncmp(from - strlen(PAGES), PAGES, strlen(PAGES))) from -= strlen(PAGES);
                else if (from > all && (isalnum((unsigned char)from[-1]) || strchr("/._", from[-1]))) continue;
                run("INSERT OR IGNORE INTO mention SELECT %Q, CASE WHEN %Q LIKE '" PAGES "%%' AND NOT is_there('%.*q') THEN '" PAGES "' ELSE '' END || '%.*q'", word(st, 0),
                    word(st, 0), (int)(end + 3 - from), from, (int)(end + 3 - from), from);
            }
        free(all);
    }
}

/* A name of a project, as it is in hub.toml */
static const char *project(const char *name)
{
    if (!number("SELECT count(*) FROM project WHERE name = %Q", name)) stop("there is no project %s in hub.toml", name);
    return name;
}

/* ---- logs ---- */

/* Which log the statements after this are about, and who does it */
static void begin_with(const char *name)
{
    const char *url = getenv("HUB_SESSION"), *agent = getenv("HUB_AGENT");
    const bool alone = !url || !*url;
    if (!alone && strncmp(url, "https://", 8)) stop("HUB_SESSION is the address of the agent's session, and begins with https://");
    run("DELETE FROM self");
    run("INSERT INTO self VALUES (%Q, %Q, %Q, %Q, (julianday('now') - 2440587.5) * 86400.0, NULL)", name, alone ? "developer" : "agent",
        alone ? NULL : agent && *agent ? agent : "an agent", alone ? NULL : url);
}

/* Attaches a file as a log, and makes it one if it is new. False if it isn't there, and is not to be made. */
static bool attach(const char *path, const char *as, bool make)
{
    struct stat info;
    if (stat(path, &info) || !info.st_size) {
        /* The scripts name no database, so there is a connection for them alone. */
        sqlite3 *const the_hub = db;
        if (!make) return false;
        if (sqlite3_open(path, &db) != SQLITE_OK) stop("%s: %s", path, sqlite3_errmsg(db));
        run("BEGIN");
        run_file("Ada/lovelace/log/eventlog.sql");
        run_file("Hub/log.sql");
        run("COMMIT");
        sqlite3_close(db);
        db = the_hub;
    }
    run("ATTACH %Q AS \"%w\"", path, as);
    if (number("SELECT count(*) FROM \"%w\".sqlite_master WHERE name IN ('analytics', 'session', 'uses', 'resource', 'sqlar')", as) != 5)
        stop("%s is not the log of a project", path);
    return true;
}

static void detach(const char *as) { run("DETACH \"%w\"", as); }

static bool attach_log(const char *name, bool make)
{
    char path[1000];
    snprintf(path, sizeof path, "%s/potslop.sqlite", name);
    begin_with(name);
    return attach(path, "log", make);
}

/* The session that the events after this are in. It is the agent's, or of the developer's day. */
static void begin_session(void)
{
    run("PRAGMA foreign_keys = ON; BEGIN IMMEDIATE");
    run("INSERT INTO log.session (game, started_at, agent, url) SELECT project, now, agent, url FROM self WHERE NOT EXISTS (SELECT 1 FROM log.session AS old "
        "WHERE old.game = self.project AND old.url IS self.url AND (self.url IS NOT NULL OR date(old.started_at, 'unixepoch') = date(self.now, 'unixepoch')))");
    run("UPDATE self SET session = (SELECT max(id) FROM log.session AS old WHERE old.game = self.project AND old.url IS self.url)");
    run("UPDATE log.session SET ended_at = (SELECT now FROM self) WHERE id = (SELECT session FROM self)");
}

static void add_event(const char *event, const char *format, ...)
{
    va_list values;
    char *properties;
    va_start(values, format);
    properties = sqlite3_vmprintf(format, values);
    va_end(values);
    run("INSERT INTO log.analytics (occurred_at, event, properties, game, session, tick) SELECT now, %Q, %s, project, session, 0 FROM self", event, properties);
    sqlite3_free(properties);
}

/* The projects, of which there is one more each time, until it is NULL. SQLite lets go of a log only when no question is open, so they come
 * all at once. */
static const char *next_project(const char *question)
{
    static char *all, *at;
    char *name;
    if (question) {
        text t = {NULL, 0, 0};
        sqlite3_stmt *st = ask("%s", question);
        put(&t, "", 0);
        while (next(st)) put(&t, word(st, 0), strlen(word(st, 0)) + 1);
        free(all);
        at = all = t.s;
    }
    if (!*at) return NULL;
    name = at;
    at += strlen(at) + 1;
    return name;
}

static const char every_project[] = "SELECT name FROM project ORDER BY name";

/* One log after the other: whether each is what the toml files say */
static void check_logs(void)
{
    run_file("Hub/logs.sql");
    run("CREATE TABLE seen (url TEXT, responded INTEGER)");
    for (const char *name = next_project(every_project); name; name = next_project(NULL)) {
        if (!attach_log(name, false)) {
            run("INSERT INTO finding (rule, project, what) VALUES (6, %Q, %Q || '/potslop.sqlite, the log, is not there: hub sync makes it')", name, name);
            continue;
        }
        run("INSERT INTO finding SELECT * FROM broken_log");
        run("INSERT INTO seen SELECT url, EXISTS (SELECT 1 FROM log.analytics WHERE analytics.session = session.id AND event = 'response') FROM log.session WHERE url IS NOT NULL");
        detach("log");
    }
    /* A response is about one project or several, so any log can have it. */
    run("INSERT INTO finding (rule, what) SELECT 8, 'no log has a response from the session ' || url FROM seen GROUP BY url HAVING NOT max(responded)");
}

/* ---- POTSLOP/TODO.md ---- */

/* What agents have suggested, and the developer has not decided, is between these two lines, a line each. */
static const char todo_from[] = "<!-- From here on it is from the logs: hub sync writes it. -->", todo_to[] = "<!-- Up to here. -->";

static void find_undecided(void)
{
    run("CREATE TABLE IF NOT EXISTS undecided (project TEXT, id INTEGER, line TEXT)");
    run("DELETE FROM undecided");
    for (const char *name = next_project(every_project); name; name = next_project(NULL)) {
        if (!attach_log(name, false)) continue;
        run("INSERT INTO undecided SELECT suggestion.project, suggestion.id, '- `' || suggestion.project || ' ' || suggestion.resource || '`: ' "
            "|| '[' || replace(replace(resource.title, '[', '('), ']', ')') || ']' || coalesce('(' || coalesce(resource.url, resource.archive) || ')', '') "
            "|| ' ' || suggestion.effect || ' `' || suggestion.about || '`. ' || replace(suggestion.says, char(10), ' ') "
            "FROM log.suggestion JOIN log.resource ON resource.project = suggestion.project AND resource.id = suggestion.resource WHERE suggestion.taken IS NULL "
            "AND NOT EXISTS (SELECT 1 FROM log.suggestion AS later WHERE later.id > suggestion.id AND later.resource = suggestion.resource "
            "AND later.effect = suggestion.effect AND replace(later.about, later.project, '') = replace(suggestion.about, suggestion.project, ''))");
        detach("log");
    }
}

/* POTSLOP/TODO.md as it is, and as the logs have it: NULL if it is not there, or has no place for that */
static char *todo(char **as_it_is)
{
    text t = {NULL, 0, 0};
    const char *from, *to;
    sqlite3_stmt *st;
    *as_it_is = read_file("POTSLOP/TODO.md", NULL);
    from = *as_it_is ? strstr(*as_it_is, todo_from) : NULL;
    to = from ? strstr(from, todo_to) : NULL;
    if (!to) return NULL;
    put(&t, *as_it_is, (size_t)(from - *as_it_is) + sizeof todo_from - 1);
    puts_to(&t, "\n");
    st = ask("SELECT line FROM undecided ORDER BY project, id");
    while (next(st)) {
        puts_to(&t, word(st, 0));
        puts_to(&t, "\n");
    }
    puts_to(&t, to);
    return t.s;
}

static void check_todo(void)
{
    char *is, *wanted;
    find_undecided();
    wanted = todo(&is);
    if (!wanted && number("SELECT count(*) FROM undecided"))
        run("INSERT INTO finding (rule, what) VALUES (20, 'POTSLOP/TODO.md has no place for what agents have suggested. It takes two lines: %q %q')", todo_from, todo_to);
    if (wanted && strcmp(is, wanted)) run("INSERT INTO finding (rule, what) VALUES (20, 'POTSLOP/TODO.md does not have what agents have suggested as the logs have it: hub sync')");
    free(is);
    free(wanted);
}

/* True if there was something to write */
static bool write_todo(void)
{
    char *is, *wanted;
    bool differs;
    find_undecided();
    wanted = todo(&is);
    differs = wanted && strcmp(is, wanted);
    if (differs) {
        FILE *out = fopen("POTSLOP/TODO.md", "wb");
        if (!out || fputs(wanted, out) < 0 || fclose(out)) stop("POTSLOP/TODO.md: %s", strerror(errno));
    }
    free(is);
    free(wanted);
    return differs;
}

/* ---- the texts that somebody reads, for C ---- */

/* The header has their names and the English texts, and the .c the other languages. Both are as hub sync writes them. */
static char *texts_for_c(const char *name, bool header)
{
    text t = {NULL, 0, 0};
    sqlite3_stmt *st = ask("SELECT title, replace(upper(name), '-', '_') FROM project WHERE name = %Q", name);
    char some[600], guard[100] = "";
    put(&t, "", 0);
    while (next(st)) {
        snprintf(guard, sizeof guard, "%s_LOCALIZABLE_H", word(st, 1));
        snprintf(some, sizeof some, "/*\n * The texts of %s%s.\n *\n * hub sync writes this file from Localizable.xcstrings, at the top of the repository. A text is changed there. POTSLOP/STRINGS.md says how.\n",
                 word(st, 0), header ? ", in English" : " in the other languages, by their numbers");
        puts_to(&t, some);
    }
    if (header) {
        snprintf(some, sizeof some, " *\n * Each is its number and the text, so a compiler can see whether a call has what the text needs. One that depends on a number has a form\n"
                 " * for one, and one for any other number. -1 is the number of a name that is the same in every language.\n */\n#ifndef %s\n#define %s\n\nenum {\n", guard, guard);
        puts_to(&t, some);
        st = ask("SELECT '    AT_' || name || ',' FROM named WHERE project = %Q AND NOT fixed ORDER BY key", name);
        while (next(st)) puts_to(&t, word(st, 0)), puts_to(&t, "\n");
        puts_to(&t, "    TEXTS\n};\n\n");
        st = ask("SELECT '#define TEXT_' || named.name || iif(named.fixed, ' -1', ' AT_' || named.name) || ', ' || (SELECT group_concat(in_c(value), ', ') FROM "
                 "(SELECT value FROM wording WHERE wording.key = named.key AND wording.language = 'en' ORDER BY form)) FROM named WHERE project = %Q ORDER BY key", name);
        while (next(st)) puts_to(&t, word(st, 0)), puts_to(&t, "\n");
        puts_to(&t, "\n#endif\n");
        return t.s;
    }
    puts_to(&t, " */\n#include \"local.h\"\n\n");
    st = ask("SELECT DISTINCT language, replace(language, '-', '_') FROM wording JOIN named USING (key) WHERE project = %Q AND language <> 'en' ORDER BY language", name);
    while (next(st)) {
        sqlite3_stmt *one = ask("SELECT '    [AT_' || named.name || '] = {' || coalesce((SELECT in_c(value) FROM wording AS w WHERE w.key = named.key AND w.language = %Q AND form = 'one'), 'NULL') "
                                "|| ', ' || (SELECT in_c(value) FROM wording AS w WHERE w.key = named.key AND w.language = %Q AND form IN ('', 'other')) || '},' "
                                "FROM named WHERE project = %Q AND NOT fixed AND EXISTS (SELECT 1 FROM wording AS w WHERE w.key = named.key AND w.language = %Q AND form IN ('', 'other')) ORDER BY key",
                                word(st, 0), word(st, 0), name, word(st, 0));
        snprintf(some, sizeof some, "static const char *const in_%s[TEXTS][2] = {\n", word(st, 1));
        puts_to(&t, some);
        while (next(one)) puts_to(&t, word(one, 0)), puts_to(&t, "\n");
        puts_to(&t, "};\n\n");
    }
    puts_to(&t, "const local_language local_languages[] = {");
    st = ask("SELECT DISTINCT language, replace(language, '-', '_') FROM wording JOIN named USING (key) WHERE project = %Q AND language <> 'en' ORDER BY language", name);
    while (next(st)) {
        snprintf(some, sizeof some, "{\"%s\", in_%s}, ", word(st, 0), word(st, 1));
        puts_to(&t, some);
    }
    puts_to(&t, "{NULL, NULL}};\n");
    return t.s;
}

/* The files for C as they should be. What differs is written, or a finding. How many did. */
static int texts(bool write)
{
    sqlite3_stmt *st = ask("SELECT project, C || ending.value FROM reader, json_each('[\".h\", \".c\"]') AS ending WHERE C IS NOT NULL ORDER BY 2");
    int differ = 0;
    while (next(st)) {
        const char *path = word(st, 1);
        char *is = read_file(path, NULL), *wanted = texts_for_c(word(st, 0), path[strlen(path) - 1] == 'h');
        if (!is || strcmp(is, wanted)) {
            differ++;
            if (write) {
                FILE *out = fopen(path, "wb");
                if (!out || fputs(wanted, out) < 0 || fclose(out)) stop("%s: %s", path, strerror(errno));
                printf("%s: %lld texts\n", path, number("SELECT count(*) FROM named WHERE project = %Q", word(st, 0)));
            } else run("INSERT INTO finding (rule, project, what) VALUES (22, %Q, %Q || ' is not what Localizable.xcstrings says: hub sync')", word(st, 0), path);
        }
        free(is);
        free(wanted);
    }
    return differ;
}

/* The names in the source that can be those of texts: LOCAL(COMMAND_CLOSE), or TEXT_COMMAND_CLOSE */
static void find_names(void)
{
    sqlite3_stmt *st = ask("SELECT path FROM listed WHERE (path LIKE '%%.c' OR path LIKE '%%.h') AND path NOT LIKE 'Vendor/%%' AND EXISTS (SELECT 1 FROM reader WHERE C IS NOT NULL) "
                           "AND NOT EXISTS (SELECT 1 FROM reader WHERE path IN (C || '.h', C || '.c'))");
    sqlite3_stmt *keep;
    if (sqlite3_prepare_v2(db, "INSERT OR IGNORE INTO name_used VALUES (?1)", -1, &keep, NULL) != SQLITE_OK) stop("%s", sqlite3_errmsg(db));
    while (next(st)) {
        char *all = read_file(word(st, 0), NULL);
        for (const char *p = all; p && *p;) {
            size_t n = 0;
            while (isupper((unsigned char)p[n]) || (n && (isdigit((unsigned char)p[n]) || p[n] == '_'))) n++;
            if (n > 1 && !(p > all && (isalnum((unsigned char)p[-1]) || p[-1] == '_'))) {
                const size_t before = n > 5 && !strncmp(p, "TEXT_", 5) ? 5 : 0;
                sqlite3_bind_text(keep, 1, p + before, (int)(n - before), SQLITE_TRANSIENT);
                sqlite3_step(keep);
                sqlite3_reset(keep);
            }
            p += n ? n : 1;
        }
        free(all);
    }
    sqlite3_finalize(keep);
}

static int sync_logs(void)
{
    int written = 0;
    if (number("SELECT count(*) FROM unfit")) stop("the toml files are not as the schemas say: hub check");
    run_file("Hub/logs.sql");
    for (const char *name = next_project(every_project); name; name = next_project(NULL)) {
        const long long changes = attach_log(name, true) ? number("SELECT (SELECT count(*) FROM difference) + (SELECT count(*) FROM behind)") : 0;
        if (changes) {
            printf("%s: %lld changes\n", name, changes);
            run("BEGIN IMMEDIATE");
            run("INSERT INTO log.ui (id, document, shipped) SELECT project, document, document FROM described WHERE true ON CONFLICT (id) DO UPDATE SET "
                "document = excluded.document, shipped = excluded.shipped WHERE shipped <> excluded.shipped");
            run("COMMIT");
            begin_session();
            run_file("Hub/sync.sql");
            run("COMMIT");
            written++;
        }
        detach("log");
    }
    written += texts(true);
    if (write_todo()) printf("POTSLOP/TODO.md: %lld suggestions are open\n", number("SELECT count(*) FROM undecided"));
    else if (!written) puts("Every log is what the toml files say.");
    return 0;
}

/* ---- what the logs had before ---- */

/* The triggers in log.sql keep an event as it is, but whoever can write the file can get around them. Git has every version of a log that was ever
 * committed, and makes the name of a commit from all that is in it and before it. So whoever has that name from elsewhere, as from what an agent has
 * told the developer, can hold the log of today to it, even if the history of git was written anew since. */

/* The place of a log today. Until December 30, 2026 it was called project.sqlite. */
#define LOG_OF_TODAY "substr(path, 1, instr(path, '/')) || 'potslop.sqlite'"
#define IS_A_LOG "(path LIKE '%%/potslop.sqlite' OR path LIKE '%%/project.sqlite') AND path NOT LIKE '%%/%%/%%'"

/* An event of then is there if a log of today has it with all that it had. */
#define IS_THERE "EXISTS (SELECT 1 FROM log.analytics AS here JOIN log.session AS own ON own.id = here.session " \
    "WHERE here.occurred_at = was.occurred_at AND here.event = was.event AND here.game = was.game AND here.tick = was.tick AND here.properties = was.properties " \
    "AND own.url IS its.url)"

/* A project can get another name, and its folder with it. So where there is no such log any more, its events can be in any other one of today. */
static void look_in_all_logs(const char *path)
{
    glob_t logs;
    if (glob("*""/potslop.sqlite", 0, NULL, &logs)) return;
    for (size_t i = 0; i < logs.gl_pathc; i++) {
        if (!attach(logs.gl_pathv[i], "log", false)) continue;
        run("DELETE FROM gone WHERE path = %Q AND EXISTS (SELECT 1 FROM \"then\".analytics AS was JOIN \"then\".session AS its ON its.id = was.session "
            "WHERE was.occurred_at = gone.occurred_at AND was.event = gone.event AND was.properties = gone.properties AND " IS_THERE ")", path);
        detach("log");
    }
    globfree(&logs);
}

/* A version of a log, as git has it, beside the log of today. What that hasn't got, or not as it was, goes into gone. Says how many events there were.
 * In ever is each event once, and when it was committed first. */
static long long held_to(const char *version, const char *path, const char *called, long long committed)
{
    char then[] = "/tmp/hub.XXXXXX", command[1400];
    const int file = mkstemp(then);
    long long events;
    if (file < 0) stop("%s: %s", then, strerror(errno));
    close(file);
    if (strchr(path, '\'')) stop("%s is no place for a log", path);
    snprintf(command, sizeof command, "git cat-file blob '%s' > %s", version, then);
    if (system(command) || !attach(then, "then", false)) stop("git does not have %s", version);
    if (attach(path, "log", false)) {
        run("INSERT OR IGNORE INTO gone SELECT %Q, %Q, was.occurred_at, was.event, was.properties FROM \"then\".analytics AS was "
            "JOIN \"then\".session AS its ON its.id = was.session WHERE NOT " IS_THERE, called, path);
        detach("log");
    } else {
        run("INSERT OR IGNORE INTO gone SELECT %Q, %Q, occurred_at, event, properties FROM \"then\".analytics", called, path);
        look_in_all_logs(path);
    }
    run("INSERT INTO ever SELECT %Q, occurred_at, event, properties, %lld FROM \"then\".analytics WHERE true ON CONFLICT DO UPDATE SET committed = min(committed, excluded.committed)",
        path, committed);
    events = number("SELECT count(*) FROM \"then\".analytics");
    detach("then");
    remove(then);
    return events;
}

static void begin_to_compare(void)
{
    run("CREATE TABLE gone (version TEXT, path TEXT, occurred_at REAL, event TEXT, properties TEXT, PRIMARY KEY (path, occurred_at, event, properties)) WITHOUT ROWID;"
        "CREATE TABLE ever (path TEXT, occurred_at REAL, event TEXT, properties TEXT, committed INTEGER, PRIMARY KEY (occurred_at, event, properties)) WITHOUT ROWID;");
}

static char compared[700];             /* what came of it */

/* The logs of a commit beside those of today. Says how many events there were. */
static long long compare_with(const char *since, const char *called)
{
    char command[700], version[300], path[1000];
    long long events = 0;
    run("DELETE FROM changed");
    snprintf(command, sizeof command, "git ls-tree -r -z --name-only %s 2>/dev/null", since);
    if (!names_from(command, "changed")) stop("git knows no %s here", since);
    begin_to_compare();
    for (const char *one = next_project("SELECT path || ' ' || " LOG_OF_TODAY " FROM changed WHERE " IS_A_LOG " ORDER BY path"); one; one = next_project(NULL)) {
        const size_t n = strcspn(one, " ");
        snprintf(version, sizeof version, "%s:%.*s", since, (int)n, one);
        snprintf(path, sizeof path, "%s", one + n + 1);
        events += held_to(version, path, called, 0);
    }
    return events;
}

/* Rule 10: every event that the logs have at a commit is in the logs of today */
static void check_events(const char *since, const char *called)
{
    const long long events = compare_with(since, called);
    run("INSERT INTO finding (rule, project, what) SELECT 10, substr(path, 1, instr(path, '/') - 1), 'gone or changed since ' || %Q || ': ' || count(*) || "
        "CASE WHEN count(*) = 1 THEN ' event of the log, ' ELSE ' events of the log, the first ' END || min(datetime(occurred_at, 'unixepoch') || ', ' || event) FROM gone GROUP BY path", called);
    if (!number("SELECT count(*) FROM gone")) snprintf(compared, sizeof compared, "All %lld events that the logs had at %s are in them as they were.", events, called);
}

/* ---- what is not as POTSLOP/SLOP.MD says ---- */

/* What has changed since a commit, and whose it is. False if git knows no such commit. */
static bool changes_since(const char *base, const char *until)
{
    char command[700];
    run("DELETE FROM changed");
    snprintf(command, sizeof command, "git diff --name-only -z %s %s -- 2>/dev/null", base, until);
    return names_from(command, "changed");
}

/* Rule 18: an agent has looked through what is to be merged, and nothing has changed since, but for the logs and the toml files that it has written. */
static void check_reviews(const char *base)
{
    const char *from = said_by("git merge-base %s HEAD 2>/dev/null", commit(base));
    if (!*from) stop("git knows no %s here", base);
    changes_since(from, "HEAD");
    for (const char *name = next_project("SELECT DISTINCT project FROM changed_by WHERE NOT is_record AND project IS NOT NULL ORDER BY project"); name; name = next_project(NULL)) {
        char last[100] = "";
        sqlite3_stmt *review;
        if (!attach_log(name, false)) continue;
        review = ask("SELECT json_extract(properties, '$.to') FROM log.analytics WHERE event = 'review' ORDER BY occurred_at DESC LIMIT 1");
        if (sqlite3_step(review) == SQLITE_ROW) snprintf(last, sizeof last, "%s", word(review, 0));
        sqlite3_finalize(review);
        detach("log");
        if (!*last) {
            run("INSERT INTO finding (rule, project, what) VALUES (18, %Q, 'nobody has reviewed what has changed since ' || %Q)", name, base);
        } else if (!changes_since(commit(last), "HEAD")) {
            run("INSERT INTO finding (rule, project, what) VALUES (18, %Q, 'the last review went up to ' || %Q || ', which git does not know here')", name, last);
        } else {
            run("INSERT INTO finding (rule, project, what) SELECT 18, project, count(*) || ' files have changed since the last review, at ' || %Q || ': ' || min(path) || "
                "CASE WHEN count(*) > 1 THEN ' ...' ELSE '' END FROM changed_by WHERE project = %Q AND NOT is_record GROUP BY project", last, name);
        }
    }
}

static int show_findings(void)
{
    const long long broken = number("SELECT count(*) FROM finding WHERE NOT open");
    sqlite3_stmt *st;
    int rule = 0;
    if (broken) printf("%lld not as POTSLOP/SLOP.MD says:\n\n", broken);
    st = ask("SELECT rule, coalesce(project || ': ', '') || what FROM finding WHERE NOT open ORDER BY rule, project, what");
    while (next(st)) printf("  %2d  %s\n", sqlite3_column_int(st, 0), word(st, 1));
    if (broken) puts("");
    st = ask("SELECT rule, coalesce(project || ': ', '') || what FROM finding WHERE open ORDER BY rule, project, what");
    while (next(st)) {
        if (!rule) puts("Open:\n");
        rule = sqlite3_column_int(st, 0);
        printf("  %2d  %s\n", rule, word(st, 1));
    }
    if (rule) puts("");
    if (*compared) puts(compared);
    if (!broken) printf("%lld projects with %lld games are as POTSLOP/SLOP.MD says.\n", number("SELECT count(*) FROM project"), number("SELECT count(*) FROM game"));
    return broken ? 1 : 0;
}

static int check(const char *base)
{
    const char *since;
    sqlite3_stmt *st = ask("SELECT kind, word FROM unknown_word");
    while (next(st)) stop("Hub/%s.schema.json has a word that hub doesn't know: %s", word(st, 0), word(st, 1));
    st = ask("SELECT doc.path || ':' || coalesce(line.line, 1), unfit.place, unfit.why FROM unfit JOIN doc ON doc.name = unfit.doc "
             "LEFT JOIN line ON line.doc = unfit.doc AND line.place = unfit.place ORDER BY doc.kind, doc.name, line.line, unfit.place");
    if (number("SELECT count(*) FROM unfit")) {
        while (next(st)) printf("%s: %s %s\n", word(st, 0), word(st, 1), word(st, 2));
        return 1;
    }
    sqlite3_finalize(st);
    list_files();
    find_mentions();
    find_names();
    run("INSERT INTO finding SELECT * FROM broken");
    check_logs();
    check_todo();
    texts(false);
    if (base) check_reviews(base);
    since = said_by("git merge-base %s HEAD 2>/dev/null", commit(base ? base : develop));
    if (*since) {
        char called[300];
        snprintf(called, sizeof called, "%.12s, where this left %s,", since, base ? base : develop);
        check_events(since, called);
    } else {
        snprintf(compared, sizeof compared, "git knows no %s here, so the logs were not held to an earlier version.", base ? base : develop);
    }
    return show_findings();
}

/* ---- to read ---- */

/* How many letters a text has, so that columns are straight */
static int letters(const char *s)
{
    int n = 0;
    for (; *s; s++) n += (*s & 0xc0) != 0x80;
    return n;
}

static void column(const char *s, int wide) { printf("%s%*s", s, letters(s) < wide ? wide - letters(s) : 1, ""); }

static int show_games(void)
{
    sqlite3_stmt *st = ask("SELECT json_extract(json, '$.title') FROM doc WHERE kind = 'hub'");
    while (next(st)) printf("%s\n\n", word(st, 0));
    st = ask("SELECT name, 'make ' || make, says, project, web FROM game ORDER BY project, name");
    while (next(st)) {
        printf("  ");
        for (int i = 0; i < 3; i++) column(word(st, i), i == 1 ? 34 : i == 2 ? 28 : 22);
        printf(*word(st, 4) ? "%-22s%s\n" : "%s%s\n", word(st, 3), word(st, 4));
    }
    puts("");
    st = ask("SELECT host || ' holds ' || group_concat(guest, ' and ') FROM held GROUP BY host");
    while (next(st)) printf("  %s.\n", word(st, 0));
    puts("\nmake hub-check says whether everything is as POTSLOP/SLOP.MD says, and build/bin/hub help what else there is.");
    return 0;
}

/* A log as text, whose lines are the same as long as the log is. git diff shows this as well: make hub-git. */
static int show_log(const char *name)
{
    char path[1100];
    sqlite3_stmt *st;
    struct stat info;
    if (number("SELECT count(*) FROM project WHERE name = %Q", name)) snprintf(path, sizeof path, "%s/potslop.sqlite", name);
    else snprintf(path, sizeof path, "%s", whole(name));
    if (stat(path, &info)) stop("%s is not there", path);
    if (!info.st_size) return 0;
    begin_with(name);
    attach(path, "log", false);
    st = ask("SELECT title, says FROM log.game WHERE EXISTS (SELECT 1 FROM log.session WHERE session.game = game.name) ORDER BY name");
    while (next(st)) printf("%s\n%s\n", word(st, 0), word(st, 1));
    puts("\nSESSIONS\n");
    st = ask("SELECT date(started_at, 'unixepoch'), coalesce(agent, 'the developer'), url FROM log.session ORDER BY started_at");
    while (next(st)) printf("  %s  %s  %s\n", word(st, 0), word(st, 1), word(st, 2));
    puts("\nEVENTS\n");
    st = ask("SELECT strftime('%%Y-%%m-%%d %%H:%%M', occurred_at, 'unixepoch'), coalesce(json_extract(properties, '$.source'), ''), event, "
             "(SELECT line FROM log.story WHERE story.id = analytics.id) FROM log.analytics ORDER BY occurred_at, id");
    while (next(st)) {
        const char *line = word(st, 3);
        printf("  %s  ", word(st, 0));
        column(word(st, 1), 11);
        column(word(st, 2), 12);
        for (; *line; line++) {
            putchar(*line);
            if (*line == '\n' && line[1]) printf("%43s", "");
        }
        puts("");
    }
    puts("\nMADE WITH\n");
    st = ask("SELECT kind, name, version, licence || CASE WHEN allowed THEN '' WHEN allowed = 0 THEN ' (not allowed)' ELSE ' (not settled)' END, coalesce(origin, ''), url "
             "FROM log.uses ORDER BY project, kind, name");
    while (next(st)) {
        static const int wide[] = {10, 24, 18, 36, 10};
        printf("  ");
        for (int i = 0; i < 5; i++) column(word(st, i), wide[i]);
        puts(word(st, 5));
    }
    puts("\nSOURCES");
    st = ask("SELECT id, title || coalesce('. ' || author, '') || coalesce(', ' || year, ''), kind || coalesce(', ' || medium, ''), coalesce(basis, ''), coalesce(licence, ''), "
             "coalesce(url, ''), coalesce(archive, ''), says, coalesce(because, ''), (SELECT group_concat(value, ', ') FROM json_each(paths)), "
             "(SELECT group_concat(name || ' (' || size || ' bytes)', ', ') FROM log.file WHERE file.project = resource.project AND file.resource = resource.id) "
             "FROM log.resource ORDER BY project, id");
    while (next(st)) {
        printf("\n  %s\n      %s\n      %s%s%s%s%s\n", word(st, 0), word(st, 1), word(st, 2), *word(st, 3) ? "; " : "", word(st, 3), *word(st, 4) ? "; " : "", word(st, 4));
        for (int i = 5; i < 11; i++)
            if (*word(st, i)) printf("      %s%s\n", i == 9 ? "in the repository: " : i == 10 ? "in the log: " : "", word(st, i));
    }
    return 0;
}

/* Events, a line each: when, of which project, and what */
static void list_events(const char *from)
{
    sqlite3_stmt *st = ask("SELECT datetime(occurred_at, 'unixepoch'), substr(path, 1, instr(path, '/') - 1), event, extra, "
                           "replace(substr(coalesce(json_extract(properties, '$.says'), json_extract(properties, '$.title'), json_extract(properties, '$.name'), ''), 1, 60), char(10), ' ') "
                           "FROM %s ORDER BY occurred_at, path", from);
    while (next(st)) {
        printf("  %s  ", word(st, 0));
        column(word(st, 1), 15);
        column(word(st, 2), 12);
        printf("%s  %s\n", word(st, 3), word(st, 4));
    }
    puts("");
}

static bool any_gone(void)
{
    const long long gone = number("SELECT count(*) FROM gone");
    printf("Gone or changed since: %s", gone ? "" : "none\n");
    if (gone) printf("%lld. Beside each is the first commit that had it.\n\n", gone), list_events("(SELECT *, version AS extra FROM gone)");
    return gone;
}

/* Every version of a log that git has here. One that no branch has any more is among them, as long as git remembers that a branch had it. */
static int history(void)
{
    /* Two lines of this are the name of a commit with its time, and ":100644 100644 BEFORE AFTER M<tab>Ada/potslop.sqlite" */
    FILE *in = popen("git log --all --reflog --reverse -m --raw --no-abbrev --no-renames --format='%H %ct' -- '*/potslop.sqlite' '*/project.sqlite' 2>/dev/null", "r");
    char *all = in ? read_all(in, NULL) : NULL, called[100] = "", name[100], path[1000];
    long long late, committed = 0, commits = 0;
    bool gone;
    if (!in) stop("%s", strerror(errno));
    pclose(in);
    run("CREATE TABLE version (name TEXT, path TEXT, called TEXT, committed INTEGER, PRIMARY KEY (name, path))");
    for (const char *line = strtok(all, "\n"); line; line = strtok(NULL, "\n"))
        if (*line != ':') commits += sscanf(line, "%12s%*s %lld", called, &committed) == 2;
        else if (sscanf(line, ":%*s %*s %*s %99s %*s %999[^\n]", name, path) == 2 && name[strspn(name, "0")])
            run("INSERT INTO version VALUES (%Q, %Q, %Q, %lld) ON CONFLICT DO UPDATE SET committed = min(committed, excluded.committed)", name, path, called, committed);
    free(all);
    if (!number("SELECT count(*) FROM version")) stop("git has no log here");
    begin_to_compare();
    for (const char *one = next_project("SELECT name || ' ' || called || ' ' || committed || ' ' || " LOG_OF_TODAY " FROM version WHERE " IS_A_LOG " ORDER BY rowid"); one; one = next_project(NULL))
        if (sscanf(one, "%99s %99s %lld %999[^\n]", name, called, &committed, path) == 4) held_to(name, path, called, committed);
    printf("In %lld commits git has %lld versions of the logs here, with %lld events in all.\n", commits, number("SELECT count(*) FROM version"), number("SELECT count(*) FROM ever"));
    gone = any_gone();
    /* Something that is put in later under an earlier time takes nothing away, but it wasn't there at that time either. */
    run("CREATE VIEW late AS SELECT *, 'committed ' || datetime(committed, 'unixepoch') AS extra FROM ever WHERE committed - occurred_at > 86400");
    late = number("SELECT count(*) FROM late");
    printf("Committed more than a day after the time that they have: %s", late ? "" : "none\n");
    if (late) printf("%lld\n\n", late), list_events("late");
    return gone || late ? 1 : 0;
}

static int history_since(const char *since)
{
    printf("At %s the logs had %lld events.\n", since, compare_with(commit(since), since));
    return any_gone() ? 1 : 0;
}

static int show_answer(const char *sql)
{
    sqlite3_stmt *st;
    list_files();
    find_mentions();
    st = ask("%s", sql);
    while (next(st)) {
        for (int i = 0; i < sqlite3_column_count(st); i++) printf("%s%s", i ? "|" : "", word(st, i));
        puts("");
    }
    return 0;
}

static int take(const char *name, const char *source, const char *folder)
{
    sqlite3_stmt *st;
    int n = 0;
    if (!attach_log(project(name), false)) stop("%s has no log", name);
    st = ask("SELECT name, data FROM log.file WHERE project = %Q AND resource = %Q", name, source);
    while (next(st)) {
        char path[2000];
        FILE *out;
        if (strchr(word(st, 0), '/')) stop("%s would not be in %s", word(st, 0), folder);
        snprintf(path, sizeof path, "%s/%s", folder, word(st, 0));
        out = fopen(path, "wb");
        if (!out || fwrite(sqlite3_column_blob(st, 1), 1, (size_t)sqlite3_column_bytes(st, 1), out) != (size_t)sqlite3_column_bytes(st, 1) || fclose(out))
            stop("%s: %s", path, strerror(errno));
        puts(path);
        n++;
    }
    if (!n) stop("the log of %s has no file of %s", name, source);
    return 0;
}

/* ---- writing into a log ---- */

static const char *agents_only(const char *what)
{
    const char *url = getenv("HUB_SESSION");
    if (!url || !*url) stop("%s is what an agent does: HUB_SESSION has to have the address of its session", what);
    return url;
}

static void open_log(const char *name)
{
    if (!attach_log(project(name), false)) stop("%s has no log yet: hub sync", name);
    begin_session();
}

static void close_log(void)
{
    run("COMMIT");
    detach("log");
}

static int respond(int n, char **projects)
{
    char *says = read_all(stdin, NULL);
    agents_only("a response");
    while (*says && isspace((unsigned char)says[strlen(says) - 1])) says[strlen(says) - 1] = 0;
    if (!*says) stop("there is nothing on the standard input");
    for (int i = 0; i < n; i++) {
        open_log(projects[i]);
        add_event("response", "json_object('source', 'agent', 'says', %Q)", says);
        close_log();
    }
    free(says);
    return 0;
}

static int add(const char *name, const char *kind, int n, char **rest)
{
    static const char *const kinds[][2] = {{"character", "A character is added."}, {"object", "An object is added."}, {"environment", "An environment is added."},
                                           {"behavior", "A behavior is added."}, {"music", "Music is added."}, {"art", "Art is added."}};
    const char *called = NULL, *from = NULL, *says = NULL, *general = NULL;
    bool confirmed = false, in_general = false;
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++)
        if (!strcmp(kinds[i][0], kind)) general = kinds[i][1];
    if (!general) stop("%s is none of: character, object, environment, behavior, music, art", kind);
    for (int i = 0; i < n; i++) {
        if (!strcmp(rest[i], "--confirmed")) confirmed = true;
        else if (!strcmp(rest[i], "--general")) in_general = true;
        else if (!strcmp(rest[i], "--from") && i + 1 < n) from = rest[++i];
        else if (!strcmp(rest[i], "--says") && i + 1 < n) says = rest[++i];
        else if (!called && *rest[i] != '-') called = rest[i];
        else stop("add takes no %s", rest[i]);
    }
    if (confirmed == in_general)
        stop("ask the developer whether %s should be in the log of %s. --confirmed is for yes, and otherwise --general has a line without a name",
             called ? called : "it", name);
    if (confirmed && !called) stop("what is confirmed has a name");
    if (in_general && (called || from || says)) stop("a general line has no name, no source and no description");
    open_log(name);
    if (from && !number("SELECT count(*) FROM log.resource WHERE project = %Q AND id = %Q", name, from)) stop("%s has no source %s", name, from);
    if (in_general) add_event("addition", "json_object('source', 'developer', 'kind', %Q, 'says', %Q)", kind, general);
    else {
        char *line = sqlite3_mprintf("The %s %s is added%s%s", kind, called, says ? ": " : ".", says ? says : "");
        add_event("addition", "json_patch(json_object('source', 'developer', 'kind', %Q, 'name', %Q, 'says', %Q), json_object('resource', %Q))", kind, called, line, from);
        sqlite3_free(line);
    }
    close_log();
    return 0;
}

/* The addition stays, as every event does. */
static int take_out(const char *name, const char *kind, const char *called, bool confirmed)
{
    static const char in_it[] = "SELECT count(*) FROM log.analytics AS it WHERE event = 'addition' AND json_extract(properties, '$.kind') = %Q AND json_extract(properties, '$.name') = %Q "
                                "AND NOT EXISTS (SELECT 1 FROM log.analytics AS later WHERE later.event = 'removal' AND later.id > it.id "
                                "AND json_extract(later.properties, '$.kind') = json_extract(it.properties, '$.kind') "
                                "AND json_extract(later.properties, '$.name') = json_extract(it.properties, '$.name'))";
    if (!confirmed) stop("ask the developer whether %s is to be taken out of %s. --confirmed is for yes", called, name);
    open_log(name);
    if (!number(in_it, kind, called)) stop("%s has no %s by the name of %s", name, kind, called);
    add_event("removal", "json_object('source', 'developer', 'kind', %Q, 'name', %Q)", kind, called);
    close_log();
    return 0;
}

static int put_file(const char *name, const char *source, const char *path)
{
    const char *slash = strrchr(path, '/'), *file = slash ? slash + 1 : path;
    if (!number("SELECT count(*) FROM kept WHERE project = %Q AND resource = %Q AND path = %Q", project(name), source, file))
        stop("%s/project.toml doesn't have \"%s\" in the files of %s yet", name, file, source);
    if (!number("SELECT is_there(%Q)", path)) stop("%s is not there", path);
    open_log(name);
    run("INSERT INTO log.sqlar (name, mode, mtime, sz, data) SELECT %Q || '/' || %Q || '/' || %Q, 33188, CAST(now AS INTEGER), length(data_of(%Q)), data_of(%Q) FROM self WHERE true "
        "ON CONFLICT (name) DO UPDATE SET mtime = excluded.mtime, sz = excluded.sz, data = excluded.data", name, source, file, path, path);
    close_log();
    return 0;
}

static int suggest(const char *name, const char *source, const char *effect, const char *about, const char *says)
{
    agents_only("a suggestion");
    open_log(name);
    if (!number("SELECT count(*) FROM log.resource WHERE project = %Q AND id = %Q", name, source))
        stop("%s has no source %s: it goes into %s/project.toml first, and then hub sync", name, source, name);
    add_event("suggestion", "json_object('source', 'agent', 'resource', %Q, 'effect', %Q, 'about', %Q, 'says', %Q)", source, effect, about, says);
    close_log();
    write_todo();
    return 0;
}

static int decide(const char *name, const char *source, const char *answer)
{
    const bool yes = !strcmp(answer, "yes");
    if (!yes && strcmp(answer, "no")) stop("the developer's decision is yes or no");
    open_log(name);
    if (!number("SELECT count(*) FROM log.suggestion WHERE project = %Q AND resource = %Q", name, source)) stop("nobody has suggested %s for %s", source, name);
    add_event("decision", "json_object('source', 'developer', 'resource', %Q, 'taken', json(%Q))", source, yes ? "true" : "false");
    close_log();
    write_todo();
    return 0;
}

/* ---- before a merge ---- */

static int review(const char *base)
{
    const char *from = said_by("git merge-base %s HEAD 2>/dev/null", commit(base));
    char command[700];
    sqlite3_stmt *st;
    if (!*from) stop("git knows no %s here", base);
    changes_since(from, "HEAD");
    printf("From %.7s to %s: %lld files", from, said_by("git rev-parse --short=7 HEAD"), number("SELECT count(*) FROM changed"));
    run("CREATE TEMP TABLE author (name TEXT)");
    snprintf(command, sizeof command, "git log -z --format=%%an %s..HEAD", from);
    names_from(command, "author");
    st = ask("SELECT ', ' || count(*) || ' commits by ' || name FROM author GROUP BY name ORDER BY count(*) DESC");
    while (next(st)) fputs(word(st, 0), stdout);
    puts("");
    st = ask("SELECT project, count(*), (SELECT says FROM project AS p WHERE p.name = changed_by.project) FROM changed_by WHERE NOT is_record GROUP BY project ORDER BY project");
    while (next(st)) {
        sqlite3_stmt *more;
        printf("\n%s: %d files\n  %s\n", word(st, 0), sqlite3_column_int(st, 1), word(st, 2));
        more = ask("SELECT group_concat(n || ' ' || ending, ', ') FROM (SELECT count(*) AS n, CASE WHEN instr(name, '.') THEN substr(name, length(rtrim(name, replace(name, '.', ''))) + 1) "
                   "ELSE name END AS ending FROM (SELECT substr(path, length(rtrim(path, replace(path, '/', ''))) + 1) AS name FROM changed_by WHERE project = %Q AND NOT is_record) "
                   "GROUP BY ending ORDER BY n DESC LIMIT 8)", word(st, 0));
        while (next(more)) printf("  %s\n", word(more, 0));
        more = ask("SELECT group_concat(name, ', ') FROM used WHERE project = %Q AND kind IN ('language', 'library')", word(st, 0));
        while (next(more)) printf("  made with %s\n", word(more, 0));
        more = ask("SELECT kind, id, title FROM source WHERE project = %Q AND kind <> 'asset' ORDER BY kind, id", word(st, 0));
        while (next(more)) printf("  has a source already: %s, %s, %s\n", word(more, 1), word(more, 2), word(more, 0));
    }
    puts("\nFor each of them, and for what the agent itself has made, which prior work or research has been missed?\n\n"
         "  - the theory of programming languages\n"
         "  - the official documentation of the platforms, and their interface guidelines\n"
         "  - sample code: for Apple's platforms the WWDC sessions, the sample code archive and the samples in the documentation\n"
         "  - libraries, under a licence that hub.toml allows\n"
         "  - the documentation of the languages\n"
         "  - a small virtual machine: could one implementation on it take the place of several, or bring in a game that exists already?\n\n"
         "What augments, improves, corrects or replaces something goes into project.toml as a source, then: hub sync, hub suggest, hub reviewed.");
    return 0;
}

static int reviewed(const char *base, int n, char **projects)
{
    const char *from = said_by("git merge-base %s HEAD 2>/dev/null", commit(base)), *to = said_by("git rev-parse HEAD");
    char *says = read_all(stdin, NULL);
    agents_only("a review");
    if (!*from) stop("git knows no %s here", base);
    while (*says && isspace((unsigned char)says[strlen(says) - 1])) says[strlen(says) - 1] = 0;
    if (!*says) stop("what came of the review is to be on the standard input");
    changes_since(from, "HEAD");
    for (int i = 0; i < n; i++) {
        const long long files = number("SELECT count(*) FROM changed_by WHERE project = %Q AND NOT is_record", project(projects[i]));
        open_log(projects[i]);
        add_event("review", "json_object('source', 'agent', 'from', %Q, 'to', %Q, 'files', %lld, 'says', %Q)", from, to, files, says);
        close_log();
    }
    free(says);
    return 0;
}

/* ---- several logs ---- */

/* What is in "other", and not yet in "log". Events are never changed or taken out, so what is in either of two logs is in both together, in
 * whichever order they are merged: the grow-only set of Shapiro and others (2011), https://inria.hal.science/inria-00555588. */
static void bring_in(void)
{
    run("INSERT OR IGNORE INTO log.ui (id, document, shipped) SELECT id, document, shipped FROM other.ui");
    run("INSERT INTO log.session (game, started_at, ended_at, ticks, agent, url) SELECT game, started_at, ended_at, ticks, agent, url FROM other.session AS theirs "
        "WHERE NOT EXISTS (SELECT 1 FROM log.session AS ours WHERE ours.game = theirs.game AND ours.url IS theirs.url AND (ours.url IS NOT NULL OR ours.started_at = theirs.started_at))");
    run("UPDATE log.session SET ended_at = max(ended_at, coalesce((SELECT theirs.ended_at FROM other.session AS theirs WHERE theirs.game = session.game AND theirs.url = session.url), 0))");
    run("INSERT INTO log.analytics (occurred_at, event, properties, game, session, tick) SELECT theirs.occurred_at, theirs.event, theirs.properties, theirs.game, mine.id, theirs.tick "
        "FROM other.analytics AS theirs JOIN other.session AS was ON was.id = theirs.session "
        "JOIN log.session AS mine ON mine.game = was.game AND mine.url IS was.url AND (was.url IS NOT NULL OR mine.started_at = was.started_at) "
        "WHERE NOT EXISTS (SELECT 1 FROM log.analytics AS ours WHERE ours.game = theirs.game AND ours.occurred_at = theirs.occurred_at AND ours.event = theirs.event "
        "AND ours.properties = theirs.properties) ORDER BY theirs.occurred_at, theirs.id");
    run("INSERT OR IGNORE INTO log.uses SELECT * FROM other.uses");
    run("INSERT OR IGNORE INTO log.resource SELECT * FROM other.resource");
    run("INSERT OR IGNORE INTO log.sqlar SELECT * FROM other.sqlar");
}

/* git has a log in two versions, and a third that both come from. What the two have goes into ours. */
static int merge(const char *ours, const char *theirs)
{
    if (!attach(ours, "log", false) || !attach(theirs, "other", false)) stop("a log can't be merged with nothing");
    run("PRAGMA foreign_keys = ON; BEGIN IMMEDIATE");
    bring_in();
    run("COMMIT");
    fputs("The events of both logs are in one now. hub sync brings the rest up to date.\n", stderr);
    return 0;
}

static int gather(const char *path)
{
    if (remove(path) && errno != ENOENT) stop("%s: %s", path, strerror(errno));
    attach(path, "log", true);
    for (const char *log = next_project("SELECT name || '/potslop.sqlite' FROM project ORDER BY name"); log; log = next_project(NULL)) {
        if (!attach(log, "other", false)) continue;
        run("PRAGMA foreign_keys = ON; BEGIN IMMEDIATE");
        bring_in();
        run("COMMIT");
        detach("other");
    }
    printf("%s has %lld events of %lld projects.\n", path, number("SELECT count(*) FROM log.analytics"), number("SELECT count(DISTINCT game) FROM log.analytics"));
    return 0;
}

/* ---- the commands ---- */

/* The remark at the top of this file, without its frame */
static int help(void)
{
    char *all = read_file("Hub/hub.c", NULL), *p = all ? strstr(all, " *     hub ") : NULL;
    const char *end = p ? strstr(p, "\n */") : NULL;
    if (!end) stop("Hub/hub.c is not there, which has the list");
    while (p < end) {
        const size_t n = strcspn(p, "\n");
        printf("%.*s\n", n > 3 ? (int)n - 3 : 0, p + 3);
        p += n + 1;
    }
    free(all);
    return 0;
}

int main(int argc, char **argv)
{
    const char *what = argc > 1 ? argv[1] : "";
    const int n = argc - 2;                    /* what comes after the command */
    char **with = argv + 2;
    go_to_the_top();
    if (!strcmp(what, "help") || !strcmp(what, "--help")) return help();
    open_hub();
    if (!*what) return show_games();
    if (!strcmp(what, "check") && !n) return check(NULL);
    if (!strcmp(what, "check") && n <= 2 && !strcmp(with[0], "--merge")) return check(n > 1 ? with[1] : develop);
    if (!strcmp(what, "history") && n <= 1) return n ? history_since(with[0]) : history();
    if (!strcmp(what, "sync") && !n) return sync_logs();
    if (!strcmp(what, "log") && n == 1) return show_log(with[0]);
    if (!strcmp(what, "sql") && n == 1) return show_answer(with[0]);
    if (!strcmp(what, "take") && n == 3) return take(with[0], with[1], whole(with[2]));
    if (!strcmp(what, "gather") && n == 1) return gather(whole(with[0]));
    if (!strcmp(what, "merge") && n == 3) return merge(whole(with[1]), whole(with[2]));
    if (!strcmp(what, "respond") && n >= 1) return respond(n, with);
    if (!strcmp(what, "add") && n >= 3) return add(with[0], with[1], n - 2, with + 2);
    if (!strcmp(what, "remove") && (n == 3 || (n == 4 && !strcmp(with[3], "--confirmed")))) return take_out(with[0], with[1], with[2], n == 4);
    if (!strcmp(what, "put") && n == 3) return put_file(with[0], with[1], whole(with[2]));
    if (!strcmp(what, "review") && n <= 1) return review(n ? with[0] : develop);
    if (!strcmp(what, "suggest") && n == 5) return suggest(with[0], with[1], with[2], with[3], with[4]);
    if (!strcmp(what, "reviewed") && n >= 2) return reviewed(with[0], n - 1, with + 1);
    if (!strcmp(what, "decide") && n == 3) return decide(with[0], with[1], with[2]);
    help();
    return 2;
}
