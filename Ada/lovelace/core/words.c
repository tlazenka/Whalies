/*
 * The words of SQL (see words.h).
 */
#include "words.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ask.h"

const char *const sql_keywords[] = {
    "SELECT", "FROM", "WHERE", "GROUP", "BY", "ORDER", "HAVING", "LIMIT", "OFFSET", "DISTINCT", "AS", "AND", "OR", "NOT",
    "IN", "IS", "NULL", "LIKE", "GLOB", "BETWEEN", "EXISTS", "CASE", "WHEN", "THEN", "ELSE", "END", "JOIN", "LEFT", "INNER",
    "CROSS", "NATURAL", "OUTER", "ON", "USING", "UNION", "ALL", "INTERSECT", "EXCEPT", "WITH", "RECURSIVE", "VALUES", "ASC", "DESC",
    "OVER", "PARTITION", "ROWS", "RANGE", "PRECEDING", "FOLLOWING", "UNBOUNDED", "CURRENT", "ROW", "FILTER", "WINDOW", "CAST",
    "COLLATE", "ESCAPE", "UPDATE", "SET", "INSERT", "INTO", "DELETE", "CREATE", "DROP", "TABLE", "VIEW", "MATERIALIZED", "EXPLAIN",
    "QUERY", "PLAN", "PRAGMA", "MATCH", "RETURNING", "CONFLICT", "DO", "NOTHING"};
const int sql_keyword_count = (int)(sizeof sql_keywords / sizeof *sql_keywords);

const char *const sql_functions[] = {
    "count", "sum", "avg", "min", "max", "total", "round", "abs", "length", "lower", "upper", "substr", "replace", "trim", "ltrim",
    "rtrim", "instr", "coalesce", "ifnull", "iif", "nullif", "typeof", "printf", "group_concat", "date", "time", "datetime",
    "julianday", "strftime", "random", "json_extract", "json_each", "json_tree", "json_type", "json_set", "json_remove",
    "json_insert", "json_replace", "json_array", "json_object", "json_valid", "json_group_array", "json_group_object", "json",
    "lag", "lead", "row_number", "rank", "dense_rank", "ntile", "first_value", "last_value", "highlight", "snippet", "bm25"};
const int sql_function_count = (int)(sizeof sql_functions / sizeof *sql_functions);

static bool alike(const char *a, int n, const char *b)
{
    if ((int)strlen(b) != n) return false;
    for (int i = 0; i < n; i++)
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
    return true;
}

static bool in(const char *s, int n, const char *const *list, int count)
{
    for (int i = 0; i < count; i++)
        if (alike(s, n, list[i])) return true;
    return false;
}

static bool letter(char c) { return isalpha((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80; }

int words_of(const char *sql, word *words, int cap)
{
    int n = 0;
    for (int i = 0; sql[i];) {
        word w = {i, 1, WORD_SIGN};
        const char c = sql[i];
        if (isspace((unsigned char)c)) {
            i++;
            continue;
        }
        if (c == '\'' || c == '"' || c == '`' || c == '[') {
            const char end = c == '[' ? ']' : c;
            int k = i + 1;
            for (; sql[k]; k++) {
                if (sql[k] != end) continue;
                if (end == ']' || sql[k + 1] != end) break;
                k++;
            }
            w.n = k - i + (sql[k] ? 1 : 0);
            w.kind = !sql[k] ? WORD_OPEN : c == '\'' ? WORD_TEXT : WORD_NAME;
        } else if (letter(c)) {
            int k = i;
            while (letter(sql[k]) || isdigit((unsigned char)sql[k])) k++;
            w.n = k - i;
            w.kind = in(sql + i, w.n, sql_keywords, sql_keyword_count) ? WORD_KEYWORD : WORD_NAME;
            if (w.kind == WORD_NAME && in(sql + i, w.n, sql_functions, sql_function_count)) {
                while (isspace((unsigned char)sql[k])) k++;
                if (sql[k] == '(') w.kind = WORD_FUNCTION;
            }
        } else if (isdigit((unsigned char)c) || (c == '.' && isdigit((unsigned char)sql[i + 1]))) {
            int k = i;
            while (isalnum((unsigned char)sql[k]) || sql[k] == '.') k++;
            w.n = k - i;
            w.kind = WORD_NUMBER;
        } else if (c == '-' && sql[i + 1] == '-') {
            w.n = (int)strcspn(sql + i, "\n");
            w.kind = WORD_REMARK;
        } else if (c == '/' && sql[i + 1] == '*') {
            const char *end = strstr(sql + i + 2, "*/");
            w.n = end ? (int)(end - sql) + 2 - i : (int)strlen(sql + i);
            w.kind = WORD_REMARK;
        } else if (strchr("<>=!|-", c) && sql[i + 1] && strchr("=>|", sql[i + 1])
                   && (sql[i + 1] != '|' || c == '|') && (sql[i + 1] != '>' || c == '<' || c == '-')) {
            w.n = c == '-' && sql[i + 1] == '>' && sql[i + 2] == '>' ? 3 : 2;
        }
        if (n < cap) words[n] = w;
        n++;
        i += w.n;
    }
    return n;
}

bool word_is(const char *sql, const word *w, const char *what) { return alike(sql + w->at, w->n, what); }

/* ---- what may come next ---- */

enum { WORDS = 512, NAMES = 160 };

typedef struct {
    sqlite3 *db;
    const char *sql;
    word words[WORDS];
    int n;                                         /* the words before the cursor, without one that is half written */
    char half[128];                                /* and that */
    suggestions *out;
} asking;

static bool begins(const char *s, const char *with)
{
    for (; *with; s++, with++)
        if (tolower((unsigned char)*s) != tolower((unsigned char)*with)) return false;
    return true;
}

static void offer_as(asking *a, word_kind kind, const char *shown, const char *text)
{
    suggestions *out = a->out;
    if (out->n == SUGGESTIONS) return;
    if (a->half[0] && (!begins(text, a->half) || strlen(text) == strlen(a->half))) return;
    for (int i = 0; i < out->n; i++)
        if (!strcmp(out->list[i].text, text)) return;
    if (strlen(text) >= sizeof out->list->text) return;
    snprintf(out->list[out->n].shown, sizeof out->list->shown, "%s", shown);
    snprintf(out->list[out->n].text, sizeof out->list->text, "%s", text);
    out->list[out->n++].kind = kind;
}

static void offer(asking *a, word_kind kind, const char *text) { offer_as(a, kind, text, text); }

static void keywords(asking *a, const char *list)
{
    char one[40];
    while (*list) {
        const int n = (int)strcspn(list, "|");
        snprintf(one, sizeof one, "%.*s", n, list);
        offer(a, isalpha((unsigned char)one[0]) ? WORD_KEYWORD : WORD_SIGN, one);
        list += n + (list[n] == '|');
    }
}

/* Offers what a question of the program's own gives: in its first column what is shown, and in its second, if it has
 * one, what is written. */
static void offer_rows(asking *a, word_kind kind, const char *sql, const char *one, const char *two)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(a->db, sql, -1, &st, NULL) == SQLITE_OK) {
        if (one) sqlite3_bind_text(st, 1, one, -1, SQLITE_TRANSIENT);
        if (two) sqlite3_bind_text(st, 2, two, -1, SQLITE_TRANSIENT);
        while (sqlite3_step(st) == SQLITE_ROW) {
            const char *shown = (const char *)sqlite3_column_text(st, 0);
            const char *text = sqlite3_column_count(st) > 1 ? (const char *)sqlite3_column_text(st, 1) : shown;
            if (shown && text) offer_as(a, kind, shown, text);
        }
    }
    sqlite3_finalize(st);
}

static bool at(const asking *a, int back, const char *what)
{
    return back <= a->n && back > 0 && word_is(a->sql, &a->words[a->n - back], what);
}

/* The tables that the statement names, with what comes after FROM, JOIN, UPDATE, INTO, or a comma between them */
static int tables_of(const char *sql, char names[][64], int cap)
{
    word words[WORDS];
    int n = words_of(sql, words, WORDS), found = 0;
    bool from = false;
    if (n > WORDS) n = WORDS;
    for (int i = 0; i < n; i++) {
        const word *w = &words[i];
        if (w->kind == WORD_KEYWORD) from = word_is(sql, w, "FROM") || word_is(sql, w, "JOIN") || word_is(sql, w, "UPDATE") || word_is(sql, w, "INTO");
        if (!from || w->kind != WORD_NAME || w->n >= 64 || !i) continue;
        if (words[i - 1].kind != WORD_KEYWORD && !word_is(sql, &words[i - 1], ",")) continue;
        bool known = false;
        for (int k = 0; k < found; k++) known = known || alike(sql + w->at, w->n, names[k]);
        if (!known && found < cap) snprintf(names[found++], 64, "%.*s", w->n, sql + w->at);
    }
    return found;
}

/* The databases beside the log, for a question about their tables: %w stands for the name of each. False if there are none. The music is
 * none of them: it is there for whoever looks for it, and is never in front of what a lesson is about. */
static bool beside(asking *a, word_kind kind, const char *sql)
{
    sqlite3_stmt *st = NULL;
    bool any = false;
    if (sqlite3_prepare_v2(a->db, "SELECT name FROM pragma_database_list WHERE name NOT IN ('main', 'temp', 'tunes')", -1, &st, NULL) == SQLITE_OK)
        while (sqlite3_step(st) == SQLITE_ROW) {
            const char *name = (const char *)sqlite3_column_text(st, 0);
            char *it = sqlite3_mprintf(sql, name, name);
            if (it) offer_rows(a, kind, it, NULL, NULL);
            sqlite3_free(it);
            any = true;
        }
    sqlite3_finalize(st);
    return any;
}

/* What the log says about itself. Hardly anybody asks that first. */
#define ABOUT_THE_LOG "'game', 'kind', 'story', 'field', 'ui', 'misfit'"

static void tables(asking *a)
{
    /* What somebody has put there is what is asked about, in the order in which it was made. */
    beside(a, WORD_NAME, "SELECT name FROM \"%w\".sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite%%' AND name NOT IN "
                         "(SELECT name FROM pragma_table_list WHERE schema = '%w' AND type = 'shadow') ORDER BY rowid");
    offer_rows(a, WORD_NAME, "SELECT name FROM temp.sqlite_master WHERE type = 'view' AND name NOT IN (SELECT name FROM main.sqlite_master) ORDER BY rowid", NULL, NULL);
    offer_rows(a, WORD_NAME,
               "SELECT name FROM sqlite_master WHERE type IN ('table', 'view') AND name NOT LIKE 'sqlite%' AND name NOT IN (" ABOUT_THE_LOG ") "
               "ORDER BY instr(' session analytics ', ' ' || name || ' ') DESC, rowid", NULL, NULL);
    offer_rows(a, WORD_NAME, "SELECT name FROM temp.sqlite_master WHERE sql LIKE 'CREATE VIRTUAL TABLE%--%' ORDER BY rowid", NULL, NULL);
    offer_rows(a, WORD_NAME, "SELECT name FROM tunes.sqlite_master WHERE name IN ('tune', 'note', 'chord', 'melody') ORDER BY rowid", NULL, NULL);
    offer_rows(a, WORD_NAME, "SELECT name FROM sqlite_master WHERE name IN (" ABOUT_THE_LOG ") ORDER BY instr(' game kind story field ui misfit ', ' ' || name || ' ')", NULL, NULL);
}

static void columns(asking *a)
{
    char names[8][64];
    int n = tables_of(a->sql, names, 8);
    /* It doesn't say yet which table it is about. On a shelf the columns come first that most of them have, and elsewhere it is the log. */
    if (!n && beside(a, WORD_NAME, "SELECT c.name FROM pragma_table_list AS t JOIN pragma_table_info(t.name, '%w') AS c "
                                   "WHERE t.schema = '%w' AND t.type <> 'shadow' AND t.name NOT LIKE 'sqlite%%' GROUP BY c.name ORDER BY count(*) DESC, c.name DESC")) return;
    if (!n) snprintf(names[n++], 64, "analytics");
    for (int i = 0; i < n; i++)
        offer_rows(a, WORD_NAME,
                   n > 1 ? "SELECT ?1 || '.' || name FROM pragma_table_info(?1) ORDER BY pk > 0, cid"
                         : "SELECT name FROM pragma_table_info(?1) "
                           "ORDER BY instr(' event game tick properties id occurred_at session ', ' ' || name || ' ') = 0, "
                           "instr(' event game tick properties id occurred_at session ', ' ' || name || ' '), cid",
                   names[i], NULL);
}

/* The indexes among the tables that the statement names: what is asked with MATCH */
static int indexes_of(asking *a, char names[][64], int cap)
{
    char all[8][64];
    const int n = tables_of(a->sql, all, 8);
    int found = 0;
    for (int i = 0; i < n && found < cap; i++) {
        const char *const parameters[] = {all[i]};
        char *is = ask_text(a->db, "SELECT name FROM pragma_table_xinfo(?1) WHERE name = 'rank' AND hidden = 1", 1, parameters);
        if (is) snprintf(names[found++], 64, "%.63s", all[i]);
        free(is);
    }
    return found;
}

/* The texts are a hundred years old and older. They have words of abuse in them, and some are about these. Whoever looks for one finds where
 * it stands. But nobody is offered one: they are on no key, and in no list of suggestions. */
#define NOT_OFFERED "'nigger', 'niggers', 'darky', 'darkies', 'coon', 'coons', 'sambo', 'pickaninny', 'pickaninnies', 'dago', 'dagoes', " \
                    "'chink', 'chinks', 'chinaman', 'faggot', 'faggots', 'whore', 'whores'"
#define INDEXED(entry) "FROM " entry " WHERE term >= lower(?1) AND term < lower(?1) || char(1114111) AND term NOT IN (" NOT_OFFERED ") " \
                       "GROUP BY term ORDER BY count(*) DESC, term LIMIT 8"

/* For a word that has been begun after MATCH, those of the index that begin like it, the most frequent first. That of the melodies has its
 * own, and there the word that comes first is most often what a text begins with. */
static void indexed(asking *a)
{
    const char *begun = a->half + 1 + (a->half[1] == '^');
    const size_t n = strlen(begun);
    char names[8][64];
    const bool melody = indexes_of(a, names, 8) && !strcmp(names[0], "melody");
    if (!n || strcspn(begun, " \"*()+^:'") != n) return;
    if (melody) offer_rows(a, WORD_TEXT, "SELECT term, '''^' || term || '''' " INDEXED("melody_term"), begun, NULL);
    else offer_rows(a, WORD_TEXT, "SELECT term, '''' || term || '''' " INDEXED("entry"), begun, NULL);
}

void suggest_words(sqlite3 *db, const char *typed, int cursor, suggestions *out)
{
    asking *a = calloc(1, sizeof *a);
    int from = cursor;
    memset(out, 0, sizeof *out);
    out->from = cursor;
    if (!a) return;
    while (from && (isalnum((unsigned char)typed[from - 1]) || (unsigned char)typed[from - 1] >= 0x80)) from--;
    if (cursor > from && cursor - from < (int)sizeof a->half) {
        snprintf(a->half, sizeof a->half, "%.*s", cursor - from, typed + from);
        a->db = db;
        a->out = out;
        out->from = from;
        offer_rows(a, WORD_NAME, "SELECT term " INDEXED("entry"), a->half, NULL);
    }
    free(a);
}

void suggest_usual(const char *text, int cursor, bool whole, const char *const *usual, words_reader read, suggestions *out)
{
    const int most = (int)strlen(text) + 1;        /* A word has one letter at least. */
    asking *a = calloc(1, sizeof *a);
    word *words = malloc((size_t)most * sizeof *words);
    bool closed = false;                           /* The cursor is in a text, in a remark, or behind a number that may not be whole. */
    int n;
    memset(out, 0, sizeof *out);
    out->from = cursor;
    n = a && words ? read(text, words, most) : 0;
    for (int i = 0; i < n && words[i].at < cursor; i++) {
        const word *w = &words[i];
        const bool behind = w->at + w->n == cursor, name = w->kind == WORD_NAME || w->kind == WORD_KEYWORD;
        if (w->at + w->n < cursor) continue;
        closed = w->kind == WORD_OPEN || (behind ? w->kind == WORD_NUMBER && !whole : w->kind != WORD_SIGN && !name);
        if (!name || (behind && whole) || cursor - w->at >= (int)sizeof a->half) continue;
        snprintf(a->half, sizeof a->half, "%.*s", cursor - w->at, text + w->at);
        out->from = w->at;
    }
    if (a && !closed) {
        a->out = out;
        for (; *usual; usual++) {
            word one;
            offer(a, read(*usual, &one, 1) ? one.kind : WORD_NAME, *usual);
        }
        for (int i = 0; i < n; i++) {
            char name[64];
            if (words[i].kind != WORD_NAME || words[i].n >= (int)sizeof name || (words[i].at < cursor && cursor <= words[i].at + words[i].n)) continue;
            snprintf(name, sizeof name, "%.*s", words[i].n, text + words[i].at);
            offer(a, WORD_NAME, name);
        }
    }
    free(words);
    free(a);
}

/* The event that the statement asks for with event = '...', as an SQL text without its quotes; "" if there is none */
static void event_of(const char *sql, char *event, size_t size)
{
    word words[WORDS];
    int n = words_of(sql, words, WORDS);
    if (n > WORDS) n = WORDS;
    event[0] = 0;
    for (int i = 0; i + 2 < n; i++)
        if (word_is(sql, &words[i], "event") && word_is(sql, &words[i + 1], "=") && words[i + 2].kind == WORD_TEXT)
            snprintf(event, size, "%.*s", words[i + 2].n - 2, sql + words[i + 2].at + 1);
}

/* '$.name' for what the events carry, the most frequent first */
static void paths(asking *a, bool close)
{
    char event[80];
    event_of(a->sql, event, sizeof event);
    offer_rows(a, WORD_TEXT,
               close ? "SELECT thing.key, '''$.' || thing.key || ''')' FROM analytics, json_each(properties) AS thing "
                       "WHERE ?1 IN ('', event) GROUP BY thing.key ORDER BY count(*) DESC, thing.key LIMIT 16"
                     : "SELECT thing.key, '''$.' || thing.key || '''' FROM analytics, json_each(properties) AS thing "
                       "WHERE ?1 IN ('', event) GROUP BY thing.key ORDER BY count(*) DESC, thing.key LIMIT 16",
               event, NULL);
}

/* What stands in a column, the most frequent first. The words that name the column end before `end`. */
static void values(asking *a, int end)
{
    const word *w = end > 0 ? &a->words[end - 1] : NULL;
    if (!w) return;
    if (word_is(a->sql, w, ")") && end >= 6 && word_is(a->sql, &a->words[end - 6], "json_extract")
        && word_is(a->sql, &a->words[end - 4], "properties") && a->words[end - 2].kind == WORD_TEXT) {
        char path[96], event[80];
        snprintf(path, sizeof path, "%.*s", a->words[end - 2].n - 2, a->sql + a->words[end - 2].at + 1);
        event_of(a->sql, event, sizeof event);
        offer_rows(a, WORD_TEXT,
                   "SELECT quote(json_extract(properties, ?1)) AS value FROM analytics WHERE ?2 IN ('', event) "
                   "AND json_extract(properties, ?1) IS NOT NULL AND length(value) < 40 "
                   "GROUP BY value ORDER BY count(*) DESC, value LIMIT 8", path, event);
    } else if (w->kind == WORD_NAME && w->n < 60) {
        char names[8][64], sql[400], column[64];
        int n = tables_of(a->sql, names, 8);
        if (!n) snprintf(names[n++], 64, "analytics");
        snprintf(column, sizeof column, "%.*s", w->n, a->sql + w->at);
        if (alike(column, (int)strlen(column), "event") || alike(column, (int)strlen(column), "game")) {
            /* These two are asked for all the time, so they come from the log itself, whatever the statement reads. */
            snprintf(sql, sizeof sql, "SELECT quote(%s) FROM analytics GROUP BY 1 ORDER BY count(*) DESC, 1 LIMIT 16", column);
            offer_rows(a, WORD_TEXT, sql, NULL, NULL);
        }
        /* And on a shelf it is these two. A table of all the lines is long, and it begins with one writer. */
        if (alike(column, (int)strlen(column), "who")) offer_rows(a, WORD_TEXT, "SELECT quote(who) FROM shelf GROUP BY who ORDER BY count(*) DESC", NULL, NULL);
        if (alike(column, (int)strlen(column), "title") && a->half[0])
            offer_rows(a, WORD_TEXT, "SELECT quote(title) FROM shelf WHERE quote(title) LIKE ?1 || '%' ORDER BY length(title) LIMIT 8", a->half, NULL);
        for (int i = 0; i < n; i++) {
            char *quoted = sqlite3_mprintf("SELECT quote(\"%w\") FROM (SELECT \"%w\" FROM \"%w\" LIMIT 5000) "
                                           "WHERE \"%w\" IS NOT NULL AND length(\"%w\") < 40 GROUP BY 1 ORDER BY count(*) DESC, 1 LIMIT 8",
                                           column, column, names[i], column, column);
            if (quoted) offer_rows(a, WORD_TEXT, quoted, NULL, NULL);
            sqlite3_free(quoted);
        }
    }
}

static bool sign_that_compares(const asking *a, const word *w)
{
    static const char *const list[] = {"=", "<>", "!=", "<", "<=", ">", ">=", "LIKE", "GLOB", "IN", "IS", "BETWEEN", "MATCH"};
    return in(a->sql + w->at, w->n, list, (int)(sizeof list / sizeof *list));
}

/* In a statement that writes to one of the tables that a teacher has laid there. False if it is there like in any other. */
static bool in_a_change(asking *a, const word *clause, const word *last, bool operand, const char *const *writes)
{
    const char *sql = a->sql;
    const bool changes = word_is(sql, &a->words[0], "UPDATE"), adds = word_is(sql, &a->words[0], "INSERT");
    if (!changes && !adds) return false;
    if (word_is(sql, last, "INSERT")) keywords(a, "INTO");
    else if (word_is(sql, last, "INTO") || word_is(sql, last, "UPDATE"))
        for (int i = 0; writes[i]; i++) offer(a, WORD_NAME, writes[i]);
    else if (word_is(sql, clause, "INTO")) {
        if (word_is(sql, last, "(") || word_is(sql, last, ",")) columns(a);
        else if (word_is(sql, last, ")")) keywords(a, "SELECT|VALUES");
        else keywords(a, last->kind == WORD_NAME && last == clause + 1 ? "(|SELECT|VALUES" : ",|)");
    } else if (word_is(sql, clause, "VALUES")) {
        if (word_is(sql, last, "VALUES")) keywords(a, "(");
        else if (word_is(sql, last, ")")) keywords(a, "ON CONFLICT DO NOTHING|RETURNING|,");
        else return false;
    } else if (adds && word_is(sql, last, "ON") && !a->half[0]) keywords(a, "CONFLICT DO NOTHING");
    else if (word_is(sql, last, "CONFLICT")) keywords(a, "DO NOTHING");
    else if (word_is(sql, last, "NOTHING")) keywords(a, "RETURNING");
    else if (word_is(sql, clause, "RETURNING")) {
        if (word_is(sql, last, "RETURNING") || word_is(sql, last, ",")) {
            columns(a);
            offer(a, WORD_SIGN, "*");
        } else keywords(a, ",");
    } else if (word_is(sql, clause, "SET")) {
        if (operand) {
            columns(a);
            offer_as(a, WORD_FUNCTION, "replace(", "replace(");
        } else keywords(a, last->kind == WORD_NAME && (last == clause + 1 || word_is(sql, last - 1, ",")) ? "=" : "WHERE|,|+|RETURNING");
    } else if (changes && word_is(sql, clause, "WHERE") && !operand && word_is(sql, last - 1, "=")) keywords(a, "AND|RETURNING|OR");
    else return false;
    return true;
}

void suggest(sqlite3 *db, const char *sql, int cursor, bool whole, const char *const *writes, suggestions *out)
{
    static const char *const clauses[] = {"SELECT", "FROM", "JOIN", "ON", "USING", "WHERE", "GROUP", "HAVING", "ORDER",
                                          "LIMIT", "SET", "UPDATE", "WITH", "OVER", "INTO", "VALUES", "RETURNING"};
    static const char *const operand_next[] = {"SELECT", "DISTINCT", "WHERE", "AND", "OR", "NOT", "BY", "HAVING", "ON", "CASE",
                                               "WHEN", "THEN", "ELSE", "BETWEEN", "LIKE", "IN", "SET", "FROM", "JOIN", "UPDATE",
                                               "LIMIT", "OFFSET", "UNION", "ALL", "WITH", "=", "<>", "!=", "<", "<=", ">", ">=",
                                               "+", "-", "/", "%", "||", ",", "("};
    asking *a = calloc(1, sizeof *a);
    const word *last, *before;
    int clause = -1, depth = 0;
    char *head;
    bool operand;
    memset(out, 0, sizeof *out);
    out->from = cursor;
    if (!a) return;
    head = copy_of(sql);
    head[cursor] = 0;
    a->db = db;
    a->sql = sql;
    a->out = out;
    a->n = words_of(head, a->words, WORDS);
    if (a->n > WORDS) goto done;
    last = a->n ? &a->words[a->n - 1] : NULL;

    /* A word that the cursor is at the end of is half written, and so is a text that is still open. */
    if (last && !whole && last->at + last->n == cursor && last->n < (int)sizeof a->half
        && (last->kind == WORD_KEYWORD || last->kind == WORD_NAME || last->kind == WORD_FUNCTION || last->kind == WORD_OPEN)) {
        snprintf(a->half, sizeof a->half, "%.*s", last->n, sql + last->at);
        out->from = last->at;
        a->n--;
        if (last->kind != WORD_OPEN && a->n >= 2 && at(a, 1, ".") && a->words[a->n - 1].at + 1 == last->at) {
            /* table.col is one word here */
            snprintf(a->half, sizeof a->half, "%.*s", cursor - a->words[a->n - 2].at, sql + a->words[a->n - 2].at);
            out->from = a->words[a->n - 2].at;
            a->n -= 2;
        }
    } else if (last && last->kind == WORD_REMARK) {
        goto done;
    }
    last = a->n ? &a->words[a->n - 1] : NULL;
    before = a->n > 1 ? &a->words[a->n - 2] : NULL;
    if (!last) {
        keywords(a, writes ? "SELECT|UPDATE|INSERT INTO|WITH" : "SELECT|WITH|UPDATE");
        goto done;
    }

    /* The clause that this is in, at this depth of brackets */
    for (int i = a->n - 1; i >= 0 && clause < 0; i--) {
        if (word_is(sql, &a->words[i], ")")) depth++;
        else if (word_is(sql, &a->words[i], "(") && depth) depth--;
        else if (!depth && a->words[i].kind == WORD_KEYWORD
                 && in(sql + a->words[i].at, a->words[i].n, clauses, (int)(sizeof clauses / sizeof *clauses))) clause = i;
    }
    operand = in(sql + last->at, last->n, operand_next, (int)(sizeof operand_next / sizeof *operand_next));
    if (writes && in_a_change(a, &a->words[clause < 0 ? 0 : clause], last, operand, writes)) goto whatever;
    if (clause < 0) {
        keywords(a, "SELECT|WITH|UPDATE");
        goto done;
    }
#define CLAUSE(name) word_is(sql, &a->words[clause], name)
    if (a->half[0] == '\'' && a->half[1] == '#') {
        /* Papers that Ada has in store, for whoever dresses a game */
        static const char *const papers[] = {"F5C6D6", "BFE3F5", "FFE08A", "F2B8A0", "CFC6F0", "FFFFFF", "2B2B3A"};
        for (int i = 0; i < 7; i++) {
            char shown[16], text[16];
            snprintf(shown, sizeof shown, "#%s", papers[i]);
            snprintf(text, sizeof text, "'#%s')", papers[i]);
            offer_as(a, WORD_TEXT, shown, text);
        }
        goto done;
    }
    if (word_is(sql, last, ",") && at(a, 2, "document") && (at(a, 4, "json_set") || at(a, 4, "json_extract"))) {
        static const char *const parts[] = {"paper", "backdrop", "ink", "accent", "pattern", "lettering"};
        for (int i = 0; i < 6; i++) {
            char text[48];
            snprintf(text, sizeof text, "'$.\"x-ui\".theme.%s'%s", parts[i], at(a, 4, "json_set") ? ", '" : ")");
            offer_as(a, WORD_TEXT, parts[i], text);
        }
        goto done;
    }
    if (word_is(sql, last, "MATCH")) {
        if (a->half[0] == '\'') indexed(a);
        goto done;
    }
    if (word_is(sql, last, "(") && before && word_is(sql, before, "json_each")) offer(a, WORD_NAME, "properties)");
    else if (word_is(sql, last, "(") && before && word_is(sql, before, "json_extract")) offer(a, WORD_NAME, "properties, ");
    else if (word_is(sql, last, ",") && at(a, 2, "properties") && at(a, 4, "json_extract")) paths(a, true);
    else if (word_is(sql, last, "(") && before && word_is(sql, before, "count")) {
        offer(a, WORD_SIGN, "*)");
        offer(a, WORD_KEYWORD, "DISTINCT");
        columns(a);
    } else if (word_is(sql, last, "(") && before && before->kind == WORD_FUNCTION) {
        columns(a);
        offer_as(a, WORD_FUNCTION, "json_extract", "json_extract(properties, ");
    } else if (word_is(sql, last, "(") && before && word_is(sql, before, "OVER")) keywords(a, "ORDER BY|PARTITION BY");
    else if (CLAUSE("FROM") || CLAUSE("JOIN") || CLAUSE("UPDATE")) {
        if (operand && CLAUSE("UPDATE")) offer(a, WORD_NAME, "ui");
        else if (operand) {
            tables(a);
            offer_as(a, WORD_FUNCTION, "json_each", "json_each(properties)");
        } else if (CLAUSE("UPDATE")) keywords(a, "SET");
        else if (CLAUSE("JOIN")) keywords(a, "ON|WHERE|GROUP BY|ORDER BY|LIMIT");
        else if (word_is(sql, last, "LEFT")) keywords(a, "JOIN");
        else keywords(a, "WHERE|ORDER BY|GROUP BY|LIMIT|JOIN|LEFT JOIN|,");
    } else if (CLAUSE("SELECT")) {
        if (operand) {
            if (word_is(sql, last, "SELECT")) {
                offer(a, WORD_SIGN, "*");
                offer(a, WORD_KEYWORD, "DISTINCT");
            }
            if (word_is(sql, last, ",")) offer(a, WORD_FUNCTION, "count(*)");
            columns(a);
            offer(a, WORD_FUNCTION, "count(*)");
            offer_as(a, WORD_FUNCTION, "json_extract", "json_extract(properties, ");
            for (int i = 0; i < 12; i++) {
                static const char *const often[] = {"count(", "max(", "min(", "avg(", "sum(", "round(", "lag(", "datetime(",
                                                    "length(", "typeof(", "group_concat(", "row_number()"};
                offer_as(a, WORD_FUNCTION, often[i], often[i]);
            }
            offer(a, WORD_KEYWORD, "CASE");
        } else {
            if (word_is(sql, last, ")")) {
                int open = a->n - 1, inside = 0;
                for (; open > 0; open--) {
                    inside += word_is(sql, &a->words[open], ")") ? 1 : word_is(sql, &a->words[open], "(") ? -1 : 0;
                    if (!inside) break;
                }
                if (open > 0) {
                    const word *f = &a->words[open - 1];
                    if (word_is(sql, f, "lag") || word_is(sql, f, "lead") || word_is(sql, f, "row_number"))
                        offer_as(a, WORD_KEYWORD, "OVER (ORDER BY id)", "OVER (ORDER BY id)");
                }
            }
            keywords(a, "FROM|,|AS|-|/|OVER");
        }
    } else if (CLAUSE("WHERE") || CLAUSE("HAVING") || CLAUSE("ON") || CLAUSE("SET")) {
        /* Is there a sign that compares since the condition began? */
        int compared = -1;
        depth = 0;
        for (int i = a->n - 1; i > clause; i--) {
            if (word_is(sql, &a->words[i], ")")) depth++;
            else if (word_is(sql, &a->words[i], "(")) depth--;
            if (depth > 0) continue;
            if (word_is(sql, &a->words[i], "AND") || word_is(sql, &a->words[i], "OR")) break;
            if (sign_that_compares(a, &a->words[i])) {
                compared = i;
                break;
            }
        }
        if (CLAUSE("SET") && compared < 0) {
            if (operand) offer(a, WORD_NAME, "document");
            else keywords(a, "=");
        } else if (CLAUSE("SET") && operand) {
            offer_as(a, WORD_FUNCTION, "json_set", "json_set(document, '$.\"x-ui\".theme.paper', '#");
            offer(a, WORD_NAME, "shipped");
        } else if (CLAUSE("SET")) keywords(a, "WHERE");
        else if (operand && compared >= 0) {
            if (word_is(sql, last, "IN")) offer(a, WORD_SIGN, "(");
            values(a, compared);
            if (CLAUSE("ON")) columns(a);
        } else if (operand) {
            char names[8][64];
            const int n = CLAUSE("WHERE") ? indexes_of(a, names, 8) : 0;
            if (CLAUSE("HAVING")) offer(a, WORD_FUNCTION, "count(*)");
            for (int i = 0; i < n; i++) {
                char shown[80], text[80];
                snprintf(shown, sizeof shown, "%.63s MATCH", names[i]);
                snprintf(text, sizeof text, "%.63s MATCH '", names[i]);
                offer_as(a, WORD_KEYWORD, shown, text);
            }
            columns(a);
            offer_as(a, WORD_FUNCTION, "json_extract", "json_extract(properties, ");
            keywords(a, "NOT");
        } else if (compared < 0) {
            char names[8][64];
            const int n = CLAUSE("WHERE") ? indexes_of(a, names, 8) : 0;
            for (int i = 0; i < n; i++)
                if (word_is(sql, last, names[i])) offer_as(a, WORD_KEYWORD, "MATCH", "MATCH '");
            keywords(a, "=|<|<=|>|>=|<>|LIKE|IN|BETWEEN|IS NULL|IS NOT NULL");
        }
        else if (CLAUSE("HAVING")) keywords(a, "ORDER BY|AND|OR|LIMIT");
        else if (CLAUSE("ON")) keywords(a, "WHERE|GROUP BY|ORDER BY|AND|LIMIT");
        else keywords(a, "AND|OR|ORDER BY|GROUP BY|LIMIT");
    } else if (CLAUSE("GROUP") || CLAUSE("ORDER")) {
        if (word_is(sql, last, "GROUP") || word_is(sql, last, "ORDER")) keywords(a, "BY");
        else if (operand) {
            char names[8][64];
            if (CLAUSE("ORDER") && indexes_of(a, names, 8)) offer(a, WORD_NAME, "rank");
            if (CLAUSE("ORDER")) offer(a, WORD_FUNCTION, "count(*)");
            columns(a);
        } else if (CLAUSE("GROUP")) keywords(a, "HAVING|ORDER BY|,|LIMIT");
        else if (word_is(sql, last, "DESC") || word_is(sql, last, "ASC")) keywords(a, "LIMIT|,");
        else keywords(a, "DESC|LIMIT|,");
    } else if (CLAUSE("LIMIT")) {
        if (operand) {
            offer(a, WORD_NUMBER, "1");
            offer(a, WORD_NUMBER, "5");
            offer(a, WORD_NUMBER, "10");
            offer(a, WORD_NUMBER, "20");
        }
    } else if (CLAUSE("WITH")) keywords(a, "RECURSIVE|AS|SELECT");
    else if (CLAUSE("USING") || CLAUSE("OVER")) columns(a);
#undef CLAUSE

whatever:
    /* Whatever else it could be, once it has begun */
    if (a->half[0] && a->half[0] != '\'') {
        columns(a);
        tables(a);
        offer_rows(a, WORD_NAME, "SELECT DISTINCT c.name FROM sqlite_master AS t JOIN pragma_table_info(t.name) AS c "
                                 "WHERE t.type IN ('table', 'view') ORDER BY t.type, c.name", NULL, NULL);
        for (int i = 0; i < sql_keyword_count; i++) offer(a, WORD_KEYWORD, sql_keywords[i]);
        for (int i = 0; i < sql_function_count; i++) {
            char with[40];
            snprintf(with, sizeof with, "%s(", sql_functions[i]);
            offer(a, WORD_FUNCTION, with);
        }
    }
done:
    free(head);
    free(a);
}
