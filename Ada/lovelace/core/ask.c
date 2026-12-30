/*
 * Asking the log (see ask.h).
 */
#include "ask.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "local.h"
#include "words.h"

#define PATIENCE 500                               /* so many times MOMENT steps of SQLite, and then it is too long */
#define MOMENT 100000
#define LONGEST 20000                              /* bytes of one value that are kept to be shown */

/* SQLite has said where an error is since 3.38, and iOS 15 and macOS 12 have an older one. Apple's header doesn't tell, so
 * without this the program would ask for the function before it starts, and not start there. */
#if defined(__APPLE__) && SQLITE_VERSION_NUMBER >= 3038000
extern int sqlite3_error_offset(sqlite3 *db) __attribute__((weak_import));
#endif

char *copy_of(const char *s)
{
    const size_t n = strlen(s) + 1;
    char *copy = malloc(n);
    if (!copy) abort();
    memcpy(copy, s, n);
    return copy;
}

/* ---- what may be asked ---- */

typedef struct {
    char refusal[200];
    int moments;
    const changing *what;                          /* what can be changed here as well, or NULL */
    char table[32];                                /* and what is, */
    const char *did;                               /* in which way */
} asking;

static bool can_be_changed(asking *a, int action, const char *table)
{
    for (int i = 0; a->what && a->what->tables && a->what->tables[i]; i++) {
        if (sqlite3_stricmp(a->what->tables[i], table)) continue;
        if (!a->did) {
            snprintf(a->table, sizeof a->table, "%s", a->what->tables[i]);
            a->did = action == SQLITE_INSERT ? "added" : action == SQLITE_DELETE ? "deleted" : "changed";
        }
        return true;
    }
    return false;
}

/* Only proof, reading and answer can be changed here */
static void say_what_can(asking *a)
{
    const char *const *tables = a->what->tables;
    size_t n = (size_t)snprintf(a->refusal, sizeof a->refusal, "Only ");
    for (int i = 0; tables[i] && n < sizeof a->refusal; i++)
        n += (size_t)snprintf(a->refusal + n, sizeof a->refusal - n, "%s%s", !i ? "" : tables[i + 1] ? ", " : " and ", tables[i]);
    if (n < sizeof a->refusal) snprintf(a->refusal + n, sizeof a->refusal - n, " can be changed here");
}

/* SQLite asks this about everything that a statement does, while it reads the statement. */
static int may(void *context, int action, const char *one, const char *two, const char *database, const char *trigger)
{
    /* The last one an index asks for by itself. It says whether somebody has written to the file. */
    static const char *const looks[] = {"table_info", "table_xinfo", "table_list", "index_list", "index_info", "foreign_key_list", "data_version"};
    asking *a = context;
    (void)database;
    switch (action) {
    case SQLITE_SELECT:
    case SQLITE_READ:
    case SQLITE_FUNCTION:
    case SQLITE_RECURSIVE: return SQLITE_OK;
    case SQLITE_UPDATE:
        if (!strcmp(one, "ui") && !strcmp(two, "document")) {
            if (!a->did) snprintf(a->table, sizeof a->table, "ui");
            a->did = "changed";
            return SQLITE_OK;
        }
        /* fallthrough */
    case SQLITE_INSERT:
    case SQLITE_DELETE:
        if (can_be_changed(a, action, one)) return SQLITE_OK;
        break;
    case SQLITE_TRANSACTION:
    case SQLITE_SAVEPOINT:
        snprintf(a->refusal, sizeof a->refusal, "Each statement here is a transaction of its own");
        return SQLITE_DENY;
    case SQLITE_PRAGMA:
        for (size_t i = 0; i < sizeof looks / sizeof *looks; i++)
            if (!sqlite3_stricmp(one, looks[i])) return SQLITE_OK;
        snprintf(a->refusal, sizeof a->refusal, "Only the PRAGMAs that describe tables can be used here");
        return SQLITE_DENY;
    default: break;
    }
    /* The tables game and kind follow the documents. */
    if (trigger && !strcmp(trigger, "ui_is_changed")) return SQLITE_OK;
    if (a->what && a->what->tables && a->what->tables[0]) say_what_can(a);
    else if (action == SQLITE_UPDATE && !strcmp(one, "ui"))
        snprintf(a->refusal, sizeof a->refusal, "In the table ui only the column document can be changed");
    else if (action == SQLITE_INSERT || action == SQLITE_DELETE || action == SQLITE_UPDATE || action == SQLITE_DROP_TABLE
             || action == SQLITE_ALTER_TABLE)
        snprintf(a->refusal, sizeof a->refusal, "The log can't be changed");
    else
        snprintf(a->refusal, sizeof a->refusal, "Only the documents of ui can be changed here");
    return SQLITE_DENY;
}

static int too_long(void *context) { return ++((asking *)context)->moments > PATIENCE; }

/* ---- what comes back ---- */

static uint64_t mix(uint64_t h, const void *bytes, size_t n)
{
    const unsigned char *p = bytes;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211u;
    return h;
}

static uint64_t stir(uint64_t h)
{
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdu;
    h ^= h >> 33;
    h *= 0xc4ceb9fe1a85ec53u;
    return h ^ h >> 33;
}

/* 7 and 7.0 are the same, and so are two numbers that differ by how they have been rounded on the way. */
static uint64_t digest(sqlite3_stmt *st, int column)
{
    uint64_t h = 14695981039346656037u;
    char number[40];
    switch (sqlite3_column_type(st, column)) {
    case SQLITE_NULL: return 1;
    case SQLITE_INTEGER:
    case SQLITE_FLOAT: {
        double d = sqlite3_column_double(st, column);
        if (fabs(d) < 1e-9) d = 0;
        return stir(mix(h, number, (size_t)snprintf(number, sizeof number, "%.9g", d)));
    }
    default: {
        const void *bytes = sqlite3_column_blob(st, column);
        return stir(mix(mix(h, "t", 1), bytes, (size_t)sqlite3_column_bytes(st, column)));
    }
    }
}

static cell cell_of(sqlite3_stmt *st, int column)
{
    cell c = {CELL_NULL, 0, NULL};
    char number[64];
    switch (sqlite3_column_type(st, column)) {
    case SQLITE_INTEGER:
        c.type = CELL_INTEGER;
        c.number = sqlite3_column_double(st, column);
        c.text = copy_of((const char *)sqlite3_column_text(st, column));
        break;
    case SQLITE_FLOAT:
        c.type = CELL_REAL;
        c.number = sqlite3_column_double(st, column);
        if (c.number == 0) c.number = 0;           /* and not -0 */
        snprintf(number, sizeof number - 3, fabs(c.number) >= 1e6 && fabs(c.number) < 1e15 ? "%.3f" : "%.7g", c.number);
        if (!strpbrk(number, ".en")) strcat(number, ".0");         /* 7.0 is not 7, and it shows */
        c.text = copy_of(number);
        break;
    case SQLITE_TEXT: {
        const char *s = (const char *)sqlite3_column_text(st, column);
        size_t n = strlen(s);
        c.type = CELL_TEXT;
        if (n > LONGEST)
            for (n = LONGEST; n && ((unsigned char)s[n] & 0xc0) == 0x80;) n--;
        c.text = malloc(n + 1);
        if (!c.text) abort();
        memcpy(c.text, s, n);
        c.text[n] = 0;
        break;
    }
    case SQLITE_BLOB:
        c.type = CELL_BLOB;
        snprintf(number, sizeof number, "%d bytes", sqlite3_column_bytes(st, column));
        c.text = copy_of(number);
        break;
    default: c.text = copy_of("");
    }
    return c;
}

static void row(table *t, sqlite3_stmt *st)
{
    uint64_t whole = 0;
    for (int i = 0; i < t->columns; i++) {
        const uint64_t h = digest(st, i);
        t->sum[i] += h;
        t->chain[i] = stir(t->chain[i] * 31 + h);
        whole = stir(whole * 31 + h);
    }
    t->rows_sum += whole;
    t->all++;
    if (t->rows == ASK_ROWS || !t->columns) return;
    if (!(t->rows & (t->rows - 1))) {
        t->cells = realloc(t->cells, (size_t)(t->rows ? t->rows * 2 : 1) * (size_t)t->columns * sizeof *t->cells);
        if (!t->cells) abort();
    }
    for (int i = 0; i < t->columns; i++) t->cells[t->rows * t->columns + i] = cell_of(st, i);
    t->rows++;
}

void answer_free(answer *a)
{
    for (int i = 0; i < a->rows.columns; i++) free(a->rows.names[i]);
    for (int i = 0; i < a->rows.rows * a->rows.columns; i++) free(a->rows.cells[i].text);
    free(a->rows.cells);
    memset(a, 0, sizeof *a);
    a->at = -1;
}

const cell *table_at(const table *t, int row, int column)
{
    static const cell none = {CELL_NULL, 0, ""};
    return row < 0 || column < 0 || row >= t->rows || column >= t->columns ? &none : &t->cells[row * t->columns + column];
}

int table_column(const table *t, const char *name)
{
    for (int i = 0; i < t->columns; i++)
        if (!sqlite3_stricmp(t->names[i], name)) return i;
    return -1;
}

/* ---- what to say if it doesn't work ---- */

/* How many letters have to be changed, added, left out or swapped with their neighbour, up to 3 */
static int distance(const char *a, const char *b)
{
    int d[3][66], n = (int)strlen(a), m = (int)strlen(b);
    if (n > 64 || m > 64 || abs(n - m) > 2) return 3;
    for (int k = 0; k <= m; k++) d[0][k] = k;
    for (int i = 1; i <= n; i++) {
        int *now = d[i % 3], *up = d[(i - 1) % 3], *above = d[(i + 1) % 3];
        now[0] = i;
        for (int k = 1; k <= m; k++) {
            const char x = (char)tolower((unsigned char)a[i - 1]), y = (char)tolower((unsigned char)b[k - 1]);
            now[k] = up[k - 1] + (x != y);
            if (up[k] + 1 < now[k]) now[k] = up[k] + 1;
            if (now[k - 1] + 1 < now[k]) now[k] = now[k - 1] + 1;
            if (i > 1 && k > 1 && x == tolower((unsigned char)b[k - 2]) && y == tolower((unsigned char)a[i - 2])
                && above[k - 2] + 1 < now[k]) now[k] = above[k - 2] + 1;
        }
    }
    return d[n % 3][m] < 3 ? d[n % 3][m] : 3;
}

const char *nearest(const char *word, const char *const *list, int n)
{
    const char *best = NULL;
    int least = strlen(word) > 4 ? 3 : 2;
    for (int i = 0; i < n; i++) {
        const int d = distance(word, list[i]);
        if (d && d < least && d < (int)strlen(list[i])) {
            least = d;
            best = list[i];
        }
    }
    return best;
}

/* The nearest of the names that a question of the program's own gives */
static bool nearest_name(sqlite3 *db, const char *sql, const char *word, char *found, size_t size)
{
    sqlite3_stmt *st = NULL;
    const char *names[400] = {NULL}, *best;
    int n = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK)
        while (n < 400 && sqlite3_step(st) == SQLITE_ROW) names[n++] = copy_of((const char *)sqlite3_column_text(st, 0));
    sqlite3_finalize(st);
    best = nearest(word, names, n);
    snprintf(found, size, "%s", best ? best : "");
    for (int i = 0; i < n; i++) free((char *)names[i]);
    return found[0] != 0;
}

/* Those of the log, and of what is beside it, but not what an index keeps its own things in */
#define ALL_TABLES "SELECT name FROM pragma_table_list WHERE type <> 'shadow' AND name NOT LIKE 'sqlite%'"
#define ALL_COLUMNS "SELECT DISTINCT c.name FROM (" ALL_TABLES ") AS t JOIN pragma_table_info(t.name) AS c"

static int count_of(const char *sql, const word *words, int n, const char *sign)
{
    int count = 0;
    for (int i = 0; i < n; i++) count += words[i].kind == WORD_SIGN && word_is(sql, &words[i], sign);
    return count;
}

/* A word of a statement, for a text that has it. `to` has room for 80 bytes. */
static const char *copied(const char *s, int n, char *to)
{
    snprintf(to, 80, "%.*s", n, s);
    return to;
}

/* What is wrong between the quotes after MATCH, which has a language of its own */
static bool advise_match(const char *sql, const word *words, int n, answer *a)
{
    static const char column[] = "no such column: ", near[] = "fts5: syntax error near \"";
    const char *e = a->error;
    const word *asked = NULL;
    for (int i = 0; i + 1 < n; i++)
        if (word_is(sql, &words[i], "MATCH")) {
            const word *w = &words[i + 1];
            if (w->kind == WORD_TEXT) asked = w;
            else if (w->kind == WORD_NAME && !strncmp(e, column, sizeof column - 1)) {
                snprintf(a->advice, sizeof a->advice, LOCAL(ADVICE_MATCH_NEEDS_A_TEXT), copied(sql + w->at, w->n, (char[80]){""}));
                a->at = w->at;
                return true;
            }
        }
#define SAY(...) (snprintf(a->advice, sizeof a->advice, __VA_ARGS__), a->at = asked ? asked->at : a->at, true)
    if (strstr(e, "unable to use function MATCH")) return SAY(LOCAL(ADVICE_MATCH_ONLY_WITH_INDEX));
    if (strstr(e, "unable to use function")) return SAY(LOCAL(ADVICE_NEEDS_A_MATCH));
    if (!asked) return false;
    if (!strncmp(e, near, sizeof near - 1)) {
        const int length = (int)strcspn(e + sizeof near - 1, "\"");
        if (!length) return SAY(LOCAL(ADVICE_MATCH_INCOMPLETE));
        return SAY(LOCAL(ADVICE_MATCH_SIGN), copied(e + sizeof near - 1, length, (char[80]){""}));
    }
    if (!strncmp(e, "fts5: ", 6)) return SAY(LOCAL(ADVICE_MATCH_UNREADABLE));
    if (!strncmp(e, "unterminated string", 19)) return SAY(LOCAL(ADVICE_MATCH_QUOTE_OPEN));
    if (!strncmp(e, "unknown special query", 21)) return SAY(LOCAL(ADVICE_MATCH_STAR));
    if (!strncmp(e, column, sizeof column - 1)) {
        /* As in 'heart-shaped' */
        const char *name = e + sizeof column - 1, *there = strstr(sql + asked->at, name);
        if (there && there < sql + asked->at + asked->n)
            return SAY(LOCAL(ADVICE_MATCH_HYPHEN));
    }
#undef SAY
    return false;
}

static void advise(sqlite3 *db, const char *sql, answer *a)
{
    static const char column[] = "no such column: ", tables[] = "no such table: ", function[] = "no such function: ", near[] = "near \"";
    word words[512];
    int n = words_of(sql, words, 512);
    char found[80], *e = a->error;
    const char *like;
    if (n > 512) n = 512;
#define SAY(...) snprintf(a->advice, sizeof a->advice, __VA_ARGS__)
    for (int i = 0; i < n; i++)
        if (words[i].kind == WORD_OPEN) {
            a->at = words[i].at;
            SAY(LOCAL(ADVICE_QUOTE_OPEN));
            return;
        }
    if (advise_match(sql, words, n, a)) return;
    if (!strncmp(e, column, sizeof column - 1)) {
        const char *name = e + sizeof column - 1, *dot = strrchr(name, '.');
        if (dot) name = dot + 1;
        for (int i = 0; i < n; i++) {
            const word *w = &words[i];
            if (w->kind != WORD_NAME) continue;
            if (sql[w->at] == '"' && (int)strlen(name) == w->n - 2 && !strncmp(sql + w->at + 1, name, strlen(name))) {
                a->at = w->at;
                SAY(LOCAL(ADVICE_SINGLE_QUOTES), name);
                return;
            }
            if ((int)strlen(name) == w->n && !strncmp(sql + w->at, name, strlen(name)) && a->at < 0) a->at = w->at;
        }
        if (nearest_name(db, ALL_COLUMNS, name, found, sizeof found)) SAY(LOCAL(ADVICE_DID_YOU_MEAN), found);
        else if (nearest_name(db, "SELECT event FROM analytics GROUP BY event UNION SELECT name FROM game", name, found, sizeof found))
            SAY(LOCAL(ADVICE_A_TEXT), found);
        else SAY(LOCAL(ADVICE_WITHOUT_QUOTES), name);
    } else if (!strncmp(e, tables, sizeof tables - 1)) {
        const char *name = e + sizeof tables - 1;
        if (nearest_name(db, ALL_TABLES, name, found, sizeof found)) SAY(LOCAL(ADVICE_DID_YOU_MEAN), found);
        else {
            /* Where a shelf is beside the log, that is what is asked about. The music is only one thing more. */
            char *all = ask_text(db, "SELECT group_concat(name, ', ') FROM (SELECT DISTINCT name FROM pragma_table_list WHERE type <> 'shadow' AND name NOT LIKE 'sqlite%' "
                                     "AND name NOT IN ('misfit', 'ui_before') AND (schema NOT IN ('main', 'temp') OR NOT EXISTS "
                                     "(SELECT 1 FROM pragma_database_list WHERE name NOT IN ('main', 'temp', 'tunes'))) ORDER BY schema = 'tunes', type, name)", 0, NULL);
            if (all) SAY(LOCAL(ADVICE_TABLES), all);
            else SAY(LOCAL(ADVICE_NO_TABLES));
            free(all);
        }
    } else if (!strncmp(e, function, sizeof function - 1)) {
        like = nearest(e + sizeof function - 1, sql_functions, sql_function_count);
        if (like) SAY(LOCAL(ADVICE_DID_YOU_MEAN_A_FUNCTION), like);
    } else if (!strncmp(e, near, sizeof near - 1)) {
        char at[80];
        int k = -1;
        snprintf(at, sizeof at, "%.*s", (int)strcspn(e + sizeof near - 1, "\""), e + sizeof near - 1);
        for (int i = 0; i < n && k < 0; i++)
            if (a->at >= 0 ? words[i].at == a->at : word_is(sql, &words[i], at)) k = i;
        if (k >= 0) a->at = words[k].at;
        like = k >= 0 && words[k].kind == WORD_NAME ? nearest(at, sql_keywords, sql_keyword_count) : NULL;
        /* What SQLite stumbles over is often the word after the one that is wrong. */
        if (!like && k > 0 && words[k - 1].kind == WORD_NAME && words[k - 1].n < 40) {
            char previous[40];
            snprintf(previous, sizeof previous, "%.*s", words[k - 1].n, sql + words[k - 1].at);
            like = nearest(previous, sql_keywords, sql_keyword_count);
            if (like && !nearest_name(db, ALL_COLUMNS, previous, found, sizeof found)) {
                a->at = words[k - 1].at;
                SAY(LOCAL(ADVICE_BEFORE_IT), at, like);
                return;
            }
            like = NULL;
        }
        if (like) SAY(LOCAL(ADVICE_DID_YOU_MEAN), like);
        else if (k > 0 && (words[k - 1].kind == WORD_SIGN && word_is(sql, &words[k - 1], ","))) SAY(LOCAL(ADVICE_EXTRA_COMMA), at);
        else if (k > 0 && (words[k].kind == WORD_NAME || words[k].kind == WORD_FUNCTION) && (words[k - 1].kind == WORD_NAME || word_is(sql, &words[k - 1], ")")))
            SAY(LOCAL(ADVICE_MISSING_COMMA), at);
        else if (k == 0) SAY(LOCAL(ADVICE_BEGINS_WITH));
        else SAY(LOCAL(ADVICE_UNREADABLE), at);
    } else if (!strcmp(e, "incomplete input")) {
        if (count_of(sql, words, n, "(") > count_of(sql, words, n, ")")) SAY(LOCAL(ADVICE_BRACKET_OPEN));
        else if (n) SAY(LOCAL(ADVICE_INCOMPLETE), copied(sql + words[n - 1].at, words[n - 1].n, (char[80]){""}));
        a->at = n ? words[n - 1].at : 0;
    } else if (!strncmp(e, "ambiguous column name: ", 23)) SAY(LOCAL(ADVICE_AMBIGUOUS), e + 23);
    else if (!strncmp(e, "misuse of aggregate", 19)) SAY(LOCAL(ADVICE_GROUPS));
    else if (strstr(e, "HAVING")) SAY(LOCAL(ADVICE_HAVING));
    else if (strstr(e, "wrong number of arguments")) SAY(LOCAL(ADVICE_ARGUMENTS));
    else if (strstr(e, "json_valid")) SAY(LOCAL(ADVICE_NOT_JSON));
    else if (strstr(e, "malformed JSON")) SAY(LOCAL(ADVICE_NEEDS_JSON));
    else if (strstr(e, "JSON path error")) SAY(LOCAL(ADVICE_JSON_PATH));
    else if (strstr(e, "same number of result columns")) SAY(LOCAL(ADVICE_SAME_COLUMNS));
    else if (strstr(e, "UNIQUE constraint failed")) SAY(LOCAL(ADVICE_ONLY_ONCE));
    else if (strstr(e, "NOT NULL constraint failed")) SAY(LOCAL(ADVICE_NEEDS_A_VALUE));
    else if (strstr(e, "no tables specified")) SAY(LOCAL(ADVICE_STAR_NEEDS_FROM));
#undef SAY
}

/* ---- asking ---- */

typedef struct { void (*row)(void *context, sqlite3_stmt *st, bool names); void *context; } listener;

static void run(sqlite3 *db, const char *sql, const changing *what, const listener *who, answer *a)
{
    asking asked = {"", 0, what, "", NULL};
    sqlite3_stmt *st = NULL;
    const char *rest = NULL;
    int status, quoted = 1;
    answer_free(a);
    if (!db) {
        snprintf(a->error, sizeof a->error, "there is no log");
        return;
    }
    /* In SQLite "text" is a text if there is no column of that name, which hides a mistake. Not here. */
    sqlite3_db_config(db, SQLITE_DBCONFIG_DQS_DML, -1, &quoted);
    sqlite3_db_config(db, SQLITE_DBCONFIG_DQS_DML, 0, (int *)NULL);
    sqlite3_set_authorizer(db, may, &asked);
    sqlite3_progress_handler(db, MOMENT, too_long, &asked);

    status = sqlite3_prepare_v2(db, sql, -1, &st, &rest);
    a->empty = status == SQLITE_OK && !st;
    if (a->empty) snprintf(a->error, sizeof a->error, "there is no statement");
    else if (status == SQLITE_OK && words_of(rest, NULL, 0)) {
        snprintf(a->error, sizeof a->error, "only one statement can be run at a time");
        snprintf(a->advice, sizeof a->advice, LOCAL(ADVICE_SECOND_STATEMENT));
        a->at = (int)(rest - sql);
    } else if (status == SQLITE_OK) {
        a->update = !sqlite3_stmt_readonly(st);
        a->rows.columns = sqlite3_column_count(st);
        if (a->rows.columns > ASK_COLUMNS) a->rows.columns = ASK_COLUMNS;
        for (int i = 0; i < a->rows.columns; i++) {
            const char *name = sqlite3_column_name(st, i);
            a->rows.names[i] = copy_of(name ? name : "");
        }
        if (a->update && what && what->before) {
            /* That is somebody else's, who may do more. */
            sqlite3_set_authorizer(db, NULL, NULL);
            sqlite3_progress_handler(db, 0, NULL, NULL);
            what->before(what->context);
            sqlite3_set_authorizer(db, may, &asked);
            sqlite3_progress_handler(db, MOMENT, too_long, &asked);
        }
        if (who && a->rows.columns) who->row(who->context, st, true);
        while ((status = sqlite3_step(st)) == SQLITE_ROW) {
            row(&a->rows, st);
            if (who) who->row(who->context, st, false);
        }
        a->good = status == SQLITE_DONE;
        if (a->good && a->update) a->changed = sqlite3_changes(db);
        snprintf(a->table, sizeof a->table, "%s", asked.table);
        a->did = asked.did;
    }
    if (!a->good && !a->error[0]) {
        const int code = sqlite3_errcode(db) & 0xff;
        if (asked.refusal[0]) snprintf(a->error, sizeof a->error, "%s", asked.refusal);
        else if (code == SQLITE_INTERRUPT) {
            snprintf(a->error, sizeof a->error, "the statement was stopped, because it takes too long");
            snprintf(a->advice, sizeof a->advice, LOCAL(ADVICE_TOO_LONG));
        } else if (code == SQLITE_BUSY || code == SQLITE_LOCKED) {
            snprintf(a->error, sizeof a->error, "another program is writing to the file");
            snprintf(a->advice, sizeof a->advice, LOCAL(ADVICE_AGAIN));
        } else {
            snprintf(a->error, sizeof a->error, "%s", sqlite3_errmsg(db));
#if SQLITE_VERSION_NUMBER >= 3038000
            if (sqlite3_libversion_number() >= 3038000) a->at = sqlite3_error_offset(db);
#endif
        }
    }
    sqlite3_finalize(st);
    sqlite3_progress_handler(db, 0, NULL, NULL);
    sqlite3_set_authorizer(db, NULL, NULL);
    sqlite3_db_config(db, SQLITE_DBCONFIG_DQS_DML, quoted, (int *)NULL);
    if (!a->good && !a->advice[0]) advise(db, sql, a);
}

void ask(sqlite3 *db, const char *sql, answer *a) { run(db, sql, NULL, NULL, a); }
void ask_to_change(sqlite3 *db, const char *sql, const changing *what, answer *a) { run(db, sql, what, NULL, a); }

void ask_all(sqlite3 *db, const char *sql, void (*row)(void *context, sqlite3_stmt *st, bool names), void *context, answer *a)
{
    run(db, sql, NULL, &(listener){row, context}, a);
}

bool same(const table *mine, const table *wanted, int order, char *why, size_t size)
{
#define WHY(...) snprintf(why, size, __VA_ARGS__)
    if (mine->columns != wanted->columns) {
        if (mine->columns) WHY(LOCAL_FOR(mine->columns, ANSWER_COLUMNS), (long long)mine->columns, (long long)wanted->columns);
        else WHY(LOCAL(ANSWER_NO_COLUMNS), (long long)wanted->columns);
        return false;
    }
    if (mine->rows_sum == wanted->rows_sum && mine->all == wanted->all) {
        if (order > 0 && order <= wanted->columns && mine->chain[order - 1] != wanted->chain[order - 1]) {
            WHY(LOCAL(ANSWER_ORDER));
            return false;
        }
        return true;
    }
    if (mine->all != wanted->all) {
        WHY(mine->all > wanted->all ? LOCAL_FOR(mine->all, ANSWER_TOO_MANY) : LOCAL_FOR(mine->all, ANSWER_TOO_FEW), (long long)mine->all, (long long)wanted->all);
        return false;
    }
    for (int i = 0; i < wanted->columns; i++)
        for (int k = i + 1; k < wanted->columns; k++)
            if (mine->sum[i] == wanted->sum[k] && mine->sum[k] == wanted->sum[i] && mine->sum[i] != wanted->sum[i]) {
                WHY(LOCAL(ANSWER_WRONG_ORDER), mine->names[i], mine->names[k]);
                return false;
            }
    for (int i = 0; i < wanted->columns; i++)
        if (mine->sum[i] != wanted->sum[i]) {
            if (wanted->columns > 1) WHY(LOCAL(ANSWER_WRONG_COLUMN), i + 1LL, mine->names[i]);
            else WHY("%s", wanted->all == 1 ? LOCAL(ANSWER_WRONG_VALUE) : LOCAL(ANSWER_WRONG_VALUES));
            return false;
        }
    WHY(LOCAL(ANSWER_WRONG_ROWS));
#undef WHY
    return false;
}

/* ---- the program's own questions ---- */

char *ask_text(sqlite3 *db, const char *sql, int parameters, const char *const *parameter)
{
    sqlite3_stmt *st = NULL;
    char *text = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        for (int i = 0; i < parameters; i++) sqlite3_bind_text(st, i + 1, parameter[i], -1, SQLITE_TRANSIENT);
        if (sqlite3_step(st) == SQLITE_ROW && sqlite3_column_type(st, 0) != SQLITE_NULL)
            text = copy_of((const char *)sqlite3_column_text(st, 0));
    }
    sqlite3_finalize(st);
    return text;
}

int64_t ask_number(sqlite3 *db, const char *sql, int64_t otherwise)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW)
        otherwise = sqlite3_column_int64(st, 0);
    sqlite3_finalize(st);
    return otherwise;
}
