/*
 * What somebody writes here, as it would be written for Postgres (see postgres.h).
 */
#include "postgres.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ask.h"
#include "local.h"
#include "words.h"

/* ---- what is looked for ---- */

/* A question to an index: words, texts between quotes, AND, OR, NOT, NEAR(), a star, brackets, and a column before a colon. This is read
 * from the outside in. What binds least is in or_of(). */
enum { USES_AND = 1, USES_OR = 2, USES_NOT = 4, USES_SIDE = 8, USES_STAR = 16, USES_NEAR = 32, USES_WEIGHT = 64, USES_FIRST = 128, USES_BEFORE = 256 };
enum { BINDS_OR, BINDS_AND, BINDS_SIDE, BINDS_WORD };

typedef struct {
    const char *s;
    const word_index *index;
    char weight;                                   /* only in this column. 0 for all of them */
    unsigned uses;
    int deep;
    bool accents, wrong;
} finding;

typedef struct { char s[1500]; int binds; } found;

static void step(finding *f) { f->s += strspn(f->s, " \t\r\n"); }

static int next_letter(const char *s, int *letter)
{
    const unsigned char *p = (const unsigned char *)s;
    const int n = p[0] < 0xc0 ? 1 : p[0] < 0xe0 ? 2 : p[0] < 0xf0 ? 3 : 4;
    *letter = n == 1 ? p[0] : p[0] & (0x7f >> n);
    for (int i = 1; i < n; i++) {
        if ((p[i] & 0xc0) != 0x80) return i;
        *letter = *letter << 6 | (p[i] & 0x3f);
    }
    return n;
}

/* Of what words consist, and not what is between them: SQLite's unicode61, as far as it is needed on a shelf */
static bool is_letter(int c)
{
    if (c < 0x80) return isalnum(c) != 0;
    return !(c < 0xc0 && c != 0xaa && c != 0xb5 && c != 0xba) && c != 0xd7 && c != 0xf7 && !(c >= 0x2000 && c < 0x2c00) && !(c >= 0x3000 && c < 0x3040);
}

/* The same without its accent, or 0 if it has none that can be taken off: the letters of Western Europe */
static char without_accent(int c)
{
    static const char bare[] = "AAAAAA?CEEEEIIII?NOOOOO??UUUUY??aaaaaa?ceeeeiiii?nooooo??uuuuy?y";
    return c >= 0xc0 && c < 0x100 && bare[c - 0xc0] != '?' ? bare[c - 0xc0] : 0;
}

static void add(finding *f, found *to, const char *s, int n)
{
    const size_t has = strlen(to->s);
    if (has + (size_t)n >= sizeof to->s) f->wrong = true;
    else snprintf(to->s + has, sizeof to->s - has, "%.*s", n, s);
}

static void join(finding *f, found *left, const char *with, const found *right, int binds)
{
    found both = {"", binds};
    const bool a = left->binds < binds, b = right->binds < binds || (binds == BINDS_SIDE && right->binds == binds);
    if (!left->s[0]) {
        *left = *right;
        return;
    }
    add(f, &both, "(", a);
    add(f, &both, left->s, (int)strlen(left->s));
    add(f, &both, ")", a);
    add(f, &both, with, (int)strlen(with));
    add(f, &both, "(", b);
    add(f, &both, right->s, (int)strlen(right->s));
    add(f, &both, ")", b);
    *left = both;
}

/* A text is taken apart into its words, which stand side by side then. */
static void words_side_by_side(finding *f, const char *s, int n, found *to)
{
    for (int i = 0; i < n;) {
        found one = {"", BINDS_WORD};
        const int from = i;
        int c, k = next_letter(s + i, &c);
        while (i < n && is_letter(c)) {
            const char bare = without_accent(c);
            if (bare) add(f, &one, &bare, 1);
            else add(f, &one, s + i, k);
            f->accents = f->accents || bare;
            i += k;
            if (i < n) k = next_letter(s + i, &c);
        }
        if (i == from) {
            i += k;
            continue;
        }
        if (to->s[0]) f->uses |= USES_SIDE;
        join(f, to, " <-> ", &one, BINDS_SIDE);
    }
}

static bool begins_text(const finding *f)
{
    const unsigned char c = (unsigned char)*f->s;
    return c == '"' || c == '_' || c >= 0x80 || isalnum(c);
}

static bool is_operator(const finding *f, const char *name)
{
    const size_t n = strlen(name);
    return !strncmp(f->s, name, n) && !isalnum((unsigned char)f->s[n]) && f->s[n] != '_' && !(f->s[n] & 0x80);
}

static bool any_operator(const finding *f) { return is_operator(f, "AND") || is_operator(f, "OR") || is_operator(f, "NOT"); }

/* A word, or a text, or several with + between them; and maybe a star after one of them */
static found phrase_of(finding *f)
{
    found it = {"", BINDS_WORD};
    for (;;) {
        char text[600];
        int n = 0;
        if (!begins_text(f)) {
            f->wrong = true;
            return it;
        }
        if (*f->s == '"') {
            for (f->s++; *f->s && (*f->s != '"' || f->s[1] == '"'); f->s++) {
                f->s += *f->s == '"';
                if (n < (int)sizeof text) text[n++] = *f->s;
            }
            f->wrong = f->wrong || !*f->s;
            f->s += *f->s != 0;
        } else
            while (*f->s && (isalnum((unsigned char)*f->s) || *f->s == '_' || (*f->s & 0x80)) && n < (int)sizeof text) text[n++] = *f->s++;
        words_side_by_side(f, text, n, &it);
        step(f);
        if (*f->s == '*' && it.s[0]) {
            add(f, &it, ":*", 2);
            f->s++;
            f->uses |= USES_STAR;
            step(f);
        }
        if (*f->s != '+') break;
        f->s++;
        step(f);
    }
    if (f->weight && it.s[0]) {
        /* The weight is a part of every word. */
        found with = {"", it.binds};
        for (const char *s = it.s; *s;) {
            const int n = (int)strcspn(s, " ");
            add(f, &with, s, n);
            if (n && *s != '<' && s[n - 1] != '*') add(f, &with, ":", 1);
            if (n && *s != '<') add(f, &with, &f->weight, 1);
            s += n;
            if (*s) add(f, &with, s++, 1);
        }
        it = with;
    }
    return it;
}

/* NEAR(a b, 3): at most three words are between them, whichever is first. That is every distance from 1 to 4, and both ways. */
static found near_of(finding *f)
{
    found all[8], it = {"", BINDS_WORD};
    int n = 0, far = 10;
    f->s = strchr(f->s, '(') + 1;
    step(f);
    while (begins_text(f) && n < 8 && !f->wrong) all[n++] = phrase_of(f);
    if (*f->s == ',') {
        f->s++;
        step(f);
        far = 0;
        while (isdigit((unsigned char)*f->s) && far < 100) far = far * 10 + *f->s++ - '0';
        step(f);
    }
    if (*f->s != ')' || !n || far > 40) f->wrong = true;
    else f->s++;
    step(f);
    if (n > 1) f->uses |= USES_NEAR;
    for (int i = 0; i + 1 < n && !f->wrong; i++) {
        found pair = {"", BINDS_OR};
        for (int k = 0; k < 2 * (far + 1); k++) {
            char way[16];
            found one = all[k <= far ? i : i + 1];
            snprintf(way, sizeof way, " <%d> ", k % (far + 1) + 1);
            join(f, &one, way, &all[k <= far ? i + 1 : i], BINDS_SIDE);
            join(f, &pair, " | ", &one, BINDS_OR);
            pair.binds = BINDS_OR;
        }
        if (it.s[0]) join(f, &it, " & ", &pair, BINDS_AND);
        else it = pair;
    }
    return n == 1 ? all[0] : it;
}

static found or_of(finding *f);

static found one_of(finding *f)
{
    found it = {"", BINDS_WORD};
    const char *before = f->s;
    const char weight = f->weight;
    bool first = false;
    if (++f->deep > 40) f->wrong = true;
    if (f->wrong) return it;
    /* title : beauty */
    if (f->index && !weight && begins_text(f) && *f->s != '"') {
        const size_t n = strcspn(f->s, " \t\r\n:");
        f->s += n;
        step(f);
        if (*f->s == ':') {
            int which = -1;
            for (int i = 0; i < f->index->searched; i++)
                if (strlen(f->index->columns[i]) == n && !sqlite3_strnicmp(before, f->index->columns[i], (int)n)) which = i;
            f->wrong = which < 0;
            if (f->index->searched > 1) {
                f->weight = which ? 'D' : 'A';
                f->uses |= USES_WEIGHT;
            }
            f->s++;
            step(f);
        } else f->s = before;
    }
    if (*f->s == '^') {
        first = true;
        f->uses |= f->index && f->index->before ? USES_BEFORE : USES_FIRST;
        f->s++;
        step(f);
    }
    if (*f->s == '(') {
        f->s++;
        step(f);
        it = or_of(f);
        f->wrong = f->wrong || *f->s != ')';
        f->s += *f->s != 0;
        step(f);
    } else if (is_operator(f, "NEAR") && f->s[4 + strspn(f->s + 4, " \t")] == '(') it = near_of(f);
    else if (any_operator(f)) f->wrong = true;
    else it = phrase_of(f);
    if (first && f->index && f->index->before && !f->wrong) {
        found whole = {"", BINDS_SIDE};
        add(f, &whole, f->index->before, (int)strlen(f->index->before));
        if (f->weight) add(f, &whole, ":", 1);
        if (f->weight) add(f, &whole, &f->weight, 1);
        add(f, &whole, " <-> ", 5);
        add(f, &whole, it.s, (int)strlen(it.s));
        f->uses |= USES_SIDE;
        it = whole;
    }
    f->weight = weight;
    f->deep--;
    return it;
}

static found many_of(finding *f)
{
    found it = one_of(f);
    while (!f->wrong && begins_text(f) && !any_operator(f)) {
        const found more = one_of(f);
        join(f, &it, " & ", &more, BINDS_AND);
        f->uses |= USES_AND;
    }
    return it;
}

static bool comes(finding *f, const char *name)
{
    if (f->wrong || !is_operator(f, name)) return false;
    f->s += strlen(name);
    step(f);
    return true;
}

static found not_of(finding *f)
{
    found it = many_of(f);
    while (comes(f, "NOT")) {
        const found more = many_of(f);
        found no = {"!", BINDS_WORD};
        add(f, &no, "(", more.binds < BINDS_WORD);
        add(f, &no, more.s, (int)strlen(more.s));
        add(f, &no, ")", more.binds < BINDS_WORD);
        join(f, &it, " & ", &no, BINDS_AND);
        f->uses |= USES_NOT;
    }
    return it;
}

static found and_of(finding *f)
{
    found it = not_of(f);
    while (comes(f, "AND")) {
        const found more = not_of(f);
        join(f, &it, " & ", &more, BINDS_AND);
        f->uses |= USES_AND;
    }
    return it;
}

static found or_of(finding *f)
{
    found it = and_of(f);
    while (comes(f, "OR")) {
        const found more = and_of(f);
        join(f, &it, " | ", &more, BINDS_OR);
        f->uses |= USES_OR;
    }
    return it;
}

/* `weight` is that of the column which is asked, or 0 */
static bool match_of(const word_index *index, char weight, const char *match, char *to, size_t size, unsigned *uses, bool *accents)
{
    finding f = {match, index, weight, weight ? USES_WEIGHT : 0, 0, false, false};
    found it;
    step(&f);
    it = or_of(&f);
    snprintf(to, size, "%s", it.s);
    *uses = f.uses;
    *accents = f.accents;
    return !f.wrong && !*f.s && strlen(it.s) < size;
}

bool twin_match(const word_index *index, const char *match, char *to, size_t size)
{
    unsigned uses;
    bool accents;
    return match_of(index, 0, match, to, size, &uses, &accents);
}

/* ---- a statement ---- */

enum { WORDS = 600, SELECTS = 24, TABLES = 12, LEVELS = 40 };

typedef struct {
    int from, to, level;                           /* its words */
    int match;                                     /* the index before its first MATCH, */
    const word_index *index;                       /* or -1 and NULL */
    bool asks;                                     /* what is looked for stands in FROM and is called `query`, as more than one place needs it */
    bool ranked;                                   /* it shows a column that is called rank */
} selecting;

typedef struct {
    sqlite3 *db;
    const word_index *indexes;
    const char *sql;
    word w[WORDS];
    int n, pair[WORDS], level[WORDS], in[WORDS];   /* the bracket that belongs to one, or -1; how many are around it; and in which SELECT it is */
    selecting selects[SELECTS];
    int select_n;
    int tables[TABLES], table_n;                   /* the names after FROM and JOIN */
    bool tight;                                    /* there is no space before the next word */
    int length, room;
    twin *t;
} writer;

FILLS_IN(2, 3)
static void say(writer *x, const char *what, ...)
{
    twin *t = x->t;
    char s[sizeof *t->says];
    va_list list;
    va_start(list, what);
    vsnprintf(s, sizeof s, what, list);
    va_end(list);
    for (int i = 0; i < t->n; i++)
        if (!strcmp(t->says[i], s)) return;
    if (t->n < TWIN_SAYS) snprintf(t->says[t->n++], sizeof s, "%s", s);
}

/* A word of the statement, for a text that has it. `to` has room for 80 bytes. */
static const char *word_at(const writer *x, int k, char *to)
{
    snprintf(to, 80, "%.*s", x->w[k].n, x->sql + x->w[k].at);
    return to;
}

static bool is(const writer *x, int k, const char *what)
{
    return k >= 0 && k < x->n && x->w[k].kind != WORD_TEXT && x->w[k].kind != WORD_REMARK && word_is(x->sql, &x->w[k], what);
}

static bool is_one_of(const writer *x, int k, const char *const *list)
{
    for (; *list; list++)
        if (is(x, k, *list)) return true;
    return false;
}

static bool is_name(const writer *x, int k) { return k >= 0 && k < x->n && x->w[k].kind == WORD_NAME; }
static bool same_name(const writer *x, int a, int b) { return x->w[a].n == x->w[b].n && !sqlite3_strnicmp(x->sql + x->w[a].at, x->sql + x->w[b].at, x->w[a].n); }

static const word_index *index_called(const writer *x, int k)
{
    for (const word_index *i = x->indexes; i && i->table; i++)
        if (i->words && is_name(x, k) && word_is(x->sql, &x->w[k], i->table)) return i;
    return NULL;
}

/* What is asked by this MATCH: word MATCH is all of an index, and title MATCH one of its columns, which has a weight of its own then. */
static const word_index *index_asked(const writer *x, int k, char *weight)
{
    *weight = 0;
    if (!is_name(x, k) || !is(x, k + 1, "MATCH")) return NULL;
    if (index_called(x, k)) return index_called(x, k);
    for (int i = k; i > 1; i--) {
        const word_index *index = x->level[i] <= x->level[k] && (is(x, i - 1, "FROM") || is(x, i - 1, "JOIN") || is(x, i - 1, ",")) ? index_called(x, i) : NULL;
        for (int c = 0; index && c < index->searched; c++) {
            if (!word_is(x->sql, &x->w[k], index->columns[c])) continue;
            *weight = index->searched == 1 ? 0 : c ? 'D' : 'A';
            return index;
        }
    }
    return NULL;
}

/* Where something ends that begins with this word: before a comma, a bracket, or what comes next in a statement */
static int end_of(const writer *x, int k, bool whole)
{
    static const char *const always[] = {"FROM", "WHERE", "GROUP", "ORDER", "HAVING", "LIMIT", "WINDOW", "UNION", "EXCEPT", "INTERSECT", "RETURNING", ")", ",", ";", NULL};
    static const char *const part[] = {"AND", "OR", "AS", "ASC", "DESC", "NULLS", "THEN", "ELSE", "END", "WHEN", "ON", NULL};
    const int level = x->level[k];
    for (; k < x->n; k++)
        if (x->level[k] < level || (x->level[k] == level && (is_one_of(x, k, always) || (!whole && is_one_of(x, k, part))))) break;
    return k;
}

/* The word of a SELECT that begins a part of it, or -1 */
static int part_of(const writer *x, const selecting *s, const char *name)
{
    for (int k = s->from; k < s->to; k++)
        if (x->level[k] == s->level && is(x, k, name)) return k;
    return -1;
}

static bool is_part(const writer *x, const selecting *s, int k, const char *name, const char *const *until)
{
    const int from = part_of(x, s, name);
    if (from < 0 || k <= from || k >= s->to) return false;
    for (int i = from + 1; i < k; i++)
        if (x->level[i] == s->level && is_one_of(x, i, until)) return false;
    return true;
}

/* It is true or false, and no number: something is compared in it, or found. */
static bool is_true_or_false(const writer *x, int from, int to)
{
    static const char *const signs[] = {"=", "==", "<>", "!=", "<", ">", "<=", ">=", "IS", "LIKE", "GLOB", "IN", "BETWEEN", "MATCH", "AND", "OR", "NOT", "EXISTS", NULL};
    int cases = 0;
    while (to - from > 2 && is(x, from, "(") && x->pair[from] == to - 1) {
        from++;
        to--;
    }
    if (is(x, from, "SELECT") || is(x, from, "DISTINCT")) return false;
    for (int k = from; k < to; k++) {
        if (is(x, k, "CASE")) cases++;
        else if (is(x, k, "END")) cases--;
        else if (!cases && x->level[k] == x->level[from] && is_one_of(x, k, signs)) return true;
    }
    return false;
}

/* What the tables that it asks say about a column: all of them, or with `in` only those of that SELECT */
static bool column_in(const writer *x, int in, int k, const char *what)
{
    bool so = false;
    char name[80];
    snprintf(name, sizeof name, "%.*s", x->w[k].n, x->sql + x->w[k].at);
    for (int i = 0; i < x->table_n && !so; i++) {
        char table[80], *sql, *n;
        const char *const parameters[] = {table, name};
        if (in >= 0 && x->in[x->tables[i]] != in) continue;
        sql = sqlite3_mprintf("SELECT count(*) FROM pragma_table_xinfo(?1) AS c WHERE c.name = ?2 COLLATE NOCASE AND %s", what);
        snprintf(table, sizeof table, "%.*s", x->w[x->tables[i]].n, x->sql + x->w[x->tables[i]].at);
        n = sql ? ask_text(x->db, sql, 2, parameters) : NULL;
        so = n && strcmp(n, "0");
        free(n);
        sqlite3_free(sql);
    }
    return so;
}

static bool column(const writer *x, int k, const char *what) { return column_in(x, -1, k, what); }

/* Only a table says that, and no index or view. */
#define MAY_BE_MISSING "\"notnull\" = 0 AND pk = 0 AND type <> '' AND EXISTS (SELECT 1 FROM pragma_table_list(?1) WHERE pragma_table_list.type = 'table')"

/* ---- writing ---- */

static void put(writer *x, const char *s, int n)
{
    if (n < 0) n = (int)strlen(s);
    if (x->length + n + 1 > x->room) {
        x->room = (x->length + n + 1) * 2;
        x->t->sql = realloc(x->t->sql, (size_t)x->room);
        if (!x->t->sql) abort();
    }
    memcpy(x->t->sql + x->length, s, (size_t)n);
    x->t->sql[x->length += n] = 0;
}

static void put_other(writer *x, const char *s)
{
    twin *t = x->t;
    const int at = x->length;
    put(x, s, -1);
    if (t->others && t->other[t->others - 1].at + t->other[t->others - 1].n == at) t->other[t->others - 1].n += x->length - at;
    else if (t->others < TWIN_PLACES) {
        t->other[t->others].at = at;
        t->other[t->others++].n = x->length - at;
    }
}

/* What is between a word and the one before it */
static void space(writer *x, int k)
{
    const int from = k ? x->w[k - 1].at + x->w[k - 1].n : 0;
    if (!x->tight) put(x, x->sql + from, x->w[k].at - from);
    x->tight = false;
}

static void put_word(writer *x, int k)
{
    space(x, k);
    put(x, x->sql + x->w[k].at, x->w[k].n);
}

static void put_words(writer *x, int from, int to);

static void put_inside(writer *x, int from, int to)
{
    x->tight = true;
    put_words(x, from, to);
}

/* The arguments of a function: `from` is its bracket. Returns how many there are. */
static int arguments(const writer *x, int from, int at[8], int until[8])
{
    const int end = x->pair[from] < 0 ? x->n : x->pair[from];
    int n = 0;
    for (int k = from + 1; k < end && n < 8; n++) {
        at[n] = k;
        while (k < end && !(x->level[k] == x->level[from] + 1 && is(x, k, ","))) k++;
        until[n] = k++;
    }
    return n;
}

/* A text without its quotes: what it says */
static bool text_of(const writer *x, int k, char *to, size_t size)
{
    size_t n = 0;
    if (k < 0 || k >= x->n || x->w[k].kind != WORD_TEXT) return false;
    for (int i = 1; i < x->w[k].n - 1 && n + 1 < size; i++) {
        to[n++] = x->sql[x->w[k].at + i];
        i += x->sql[x->w[k].at + i] == '\'';
    }
    to[n] = 0;
    return n + 1 < size;
}

static void put_text(writer *x, const char *s)
{
    char *quoted = sqlite3_mprintf("%Q", s);
    if (quoted) put_other(x, quoted);
    sqlite3_free(quoted);
}

/* ---- an index ---- */

static void say_match(writer *x, const word_index *index, unsigned uses)
{
    static const struct { unsigned use; local_phrase says; } signs[] = {
        {USES_AND, {TEXT_POSTGRES_SIGN_AND}}, {USES_OR, {TEXT_POSTGRES_SIGN_OR}}, {USES_NOT, {TEXT_POSTGRES_SIGN_NOT}}, {USES_SIDE, {TEXT_POSTGRES_SIGN_SIDE}},
        {USES_STAR, {TEXT_POSTGRES_SIGN_ANY}}};
    char s[300] = "", signs_are[340] = "";
    for (size_t i = 0; i < sizeof signs / sizeof *signs; i++) {
        if (!(uses & signs[i].use)) continue;
        uses &= ~signs[i].use;
        snprintf(s + strlen(s), sizeof s - strlen(s), "%s%s", !s[0] ? "" : uses & (USES_AND | USES_OR | USES_NOT | USES_SIDE | USES_STAR) ? LOCAL(LIST_COMMA) : LOCAL(LIST_LAST), local_of(signs[i].says));
    }
    if (s[0]) snprintf(signs_are, sizeof signs_are, LOCAL(POSTGRES_IN_THAT), s);
    say(x, "%s%s%s", LOCAL(POSTGRES_MATCH), s[0] ? " " : "", signs_are);
    if (uses & USES_NEAR) say(x, LOCAL(POSTGRES_NEAR));
    if (uses & USES_WEIGHT) say(x, LOCAL(POSTGRES_WEIGHTS), index->columns[0], index->columns[1]);
    if (uses & USES_FIRST) say(x, LOCAL(POSTGRES_FIRST));
    if (uses & USES_BEFORE) say(x, LOCAL(POSTGRES_FIRST_WORD), index->before);
    if (index->says.english) say(x, "%s", local_of(index->says));
}

/* to_tsquery('simple', 'thou <-> art') */
static void put_question(writer *x, const word_index *index, char weight, int from, int to)
{
    char match[1000], there[1500];
    unsigned uses = 0;
    bool accents = false;
    put_other(x, "to_tsquery('");
    put_other(x, index->words);
    put_other(x, "', ");
    if (to == from + 1 && text_of(x, from, match, sizeof match) && match_of(index, weight, match, there, sizeof there, &uses, &accents)) put_text(x, there);
    else put_inside(x, from, to);
    put_other(x, ")");
    say_match(x, index, uses);
    if (accents) say(x, LOCAL(POSTGRES_ACCENTS));
}

static int put_match(writer *x, int k)
{
    char weight;
    const word_index *index = index_asked(x, k, &weight);
    const selecting *s = x->in[k] < 0 ? NULL : &x->selects[x->in[k]];
    int to;
    if (!index) return k;
    to = end_of(x, k + 2, false);
    space(x, k);
    if (index_called(x, k)) put(x, x->sql + x->w[k].at, x->w[k].n);
    else put_other(x, index->table);
    put(x, " ", 1);
    put_other(x, "@@");
    put(x, " ", 1);
    if (s && s->asks && s->match == k) put_other(x, "query");
    else put_question(x, index, weight, k + 2, to);
    return to;
}

/* FROM word('art') */
static int put_table(writer *x, int k)
{
    const word_index *index = index_called(x, k);
    if (!index || !is(x, k + 1, "(") || x->pair[k + 1] != k + 3 || x->w[k + 2].kind != WORD_TEXT) return k;
    space(x, k);
    put_other(x, "(SELECT * FROM ");
    put_other(x, index->table);
    put_other(x, " WHERE ");
    put_other(x, index->table);
    put_other(x, " @@ ");
    put_question(x, index, 0, k + 2, k + 3);
    put_other(x, ") AS ");
    put_other(x, index->table);
    say(x, LOCAL(POSTGRES_SEARCH_IN_BRACKETS));
    return k + 4;
}

/* What the ways to rank have in common. `a` and `b` are the weights of the two columns. */
static void put_rank(writer *x, const selecting *s, double a, double b)
{
    const double most = a > b ? a : b;
    put_other(x, "ts_rank(");
    if (s->index->searched > 1 && a != b * 10) {
        char weights[80];
        if (a == b) snprintf(weights, sizeof weights, "'{1, 1, 1, 1}', ");
        else snprintf(weights, sizeof weights, "'{%.3g, 0, 0, %.3g}', ", b / most, a / most);
        put_other(x, weights);
    }
    put_other(x, s->index->table);
    put_other(x, ", query, 1)");
    say(x, LOCAL(POSTGRES_RANK), a == b ? "rank" : "bm25");
    if (s->index->searched > 1 && a == b) say(x, LOCAL(POSTGRES_SAME_WEIGHT));
    if (s->index->searched > 1 && a == b * 10) say(x, LOCAL(POSTGRES_TITLE_WEIGHT));
}

/* rank, page.rank, or bm25(page, 10, 1). What is best comes first here, and has the lowest number. */
static int put_ranked(writer *x, int k)
{
    const selecting *s = x->in[k] < 0 ? NULL : &x->selects[x->in[k]];
    const bool dotted = index_called(x, k) && is(x, k + 1, ".") && is(x, k + 2, "rank");
    int end = dotted ? k + 3 : k + 1, at[8], until[8];
    double a = 1, b = 1;
    bool term, shown;
    if (!s || !s->asks || is(x, k - 1, "AS") || is(x, k - 1, ".")) return k;
    if (is(x, k, "bm25") && is(x, k + 1, "(")) {
        const int n = arguments(x, k + 1, at, until);
        if (n > 1) a = atof(x->sql + x->w[at[1]].at);
        if (n > 2) b = atof(x->sql + x->w[at[2]].at);
        if (a <= 0 && b <= 0) a = b = 1;
        end = x->pair[k + 1] + 1;
        if (end <= 0) return k;
    } else if (!dotted && !(is(x, k, "rank") && !is(x, k + 1, "("))) return k;
    term = is(x, k - 1, "BY") || (is(x, k - 1, ",") && x->level[k] == s->level && part_of(x, s, "ORDER") >= 0 && k > part_of(x, s, "ORDER"));
    shown = is(x, k - 1, "SELECT") || is(x, k - 1, "DISTINCT") || (is(x, k - 1, ",") && !term);
    space(x, k);
    if (term && s->ranked && !is(x, k, "bm25")) put(x, "rank", 4);
    else put_rank(x, s, a, b);
    if (shown && !is(x, end, "AS") && !is(x, k, "bm25")) put_other(x, " AS rank");
    if (!term) return end;
    /* and here it is the other way round. */
    if (is(x, end, "DESC")) return end + 1;
    put_other(x, " DESC");
    return is(x, end, "ASC") ? end + 1 : end;
}

/* highlight(word, 0, '[', ']') and snippet(page, 1, '[', ']', '...', 8) */
static int put_headline(writer *x, int k)
{
    const bool all = is(x, k, "highlight");
    const selecting *s = k < 0 || x->in[k] < 0 ? NULL : &x->selects[x->in[k]];
    const word_index *index;
    char from[40], to[40], options[200];
    int at[8], until[8], n, which, tables = 0;
    if ((!all && !is(x, k, "snippet")) || !is(x, k + 1, "(") || !s || !s->asks) return k;
    n = arguments(x, k + 1, at, until);
    if (n != (all ? 4 : 6) || !(index = index_called(x, at[0])) || !text_of(x, at[2], from, sizeof from) || !text_of(x, at[3], to, sizeof to)) return k;
    which = atoi(x->sql + x->w[at[1]].at);
    if (which < 0) which = index->searched - 1;
    if (which >= 4 || !index->columns[which] || strpbrk(from, ",\" ") || strpbrk(to, ",\" ")) return k;
    for (int i = s->from; i < s->to; i++) tables += x->level[i] == s->level && is(x, i, "JOIN");
    space(x, k);
    put_other(x, "ts_headline('");
    put_other(x, index->words);
    put_other(x, "', ");
    if (tables) {
        put_other(x, index->table);
        put_other(x, ".");
    }
    put_other(x, index->columns[which]);
    put_other(x, ", query, ");
    if (all) snprintf(options, sizeof options, "StartSel=%s, StopSel=%s, HighlightAll=true", from, to);
    else {
        const int most = atoi(x->sql + x->w[at[5]].at);
        snprintf(options, sizeof options, "StartSel=%s, StopSel=%s, MaxFragments=1, MaxWords=%d, MinWords=%d", from, to, most < 2 ? 2 : most, most < 2 ? 1 : (most + 1) / 2);
    }
    put_text(x, options);
    put_other(x, ")");
    if (all) say(x, LOCAL(POSTGRES_HIGHLIGHT));
    else say(x, LOCAL(POSTGRES_SNIPPET));
    return x->pair[k + 1] + 1;
}

/* ---- numbers, and what is none ---- */

static const char *const arithmetic[] = {"+", "-", "*", "/", "%", NULL};
static const char *const comparisons[] = {"=", "==", "<>", "!=", "<", ">", "<=", ">=", "BETWEEN", NULL};

/* The function around this word, or -1 */
static int function_around(const writer *x, int k)
{
    for (int i = k - 1, level = x->level[k]; i > 0; i--)
        if (x->level[i] == level - 1 && is(x, i, "(")) return x->w[i - 1].kind == WORD_FUNCTION ? i - 1 : -1;
    return -1;
}

static bool wants_number(const writer *x, int from, int to)
{
    static const char *const sums[] = {"sum", "avg", "total", "min", "max", "round", "abs", NULL}, *const either[] = {"coalesce", "ifnull", NULL};
    const int f = function_around(x, from);
    if (is_one_of(x, from - 1, arithmetic) || is_one_of(x, to, arithmetic)) return true;
    if (is_one_of(x, to, comparisons) && to + 1 < x->n && (x->w[to + 1].kind == WORD_NUMBER || is(x, to + 1, "-"))) return true;
    if (is_one_of(x, from - 1, comparisons) && x->w[from - 2].kind == WORD_NUMBER) return true;
    if (f >= 0 && is_one_of(x, f, sums)) return true;
    for (int k = f; f >= 0 && is_one_of(x, f, either) && k < x->pair[f + 1]; k++)
        if (x->level[k] == x->level[f] + 1 && x->w[k].kind == WORD_NUMBER) return true;
    return false;
}

/* A word after ORDER BY, or a comma there: what it is ordered by begins after it. */
static bool begins_order(const writer *x, int k)
{
    const int level = x->level[k];
    if (!is(x, k - 1, "BY") && !is(x, k - 1, ",")) return false;
    for (int i = k - 1; i > 0 && x->level[i] >= level; i--) {
        if (x->level[i] != level) continue;
        if (is(x, i, "BY")) return is(x, i - 1, "ORDER");
        if (is(x, i, "SELECT") || is(x, i, "LIMIT") || is(x, i, "FROM")) return false;
    }
    return false;
}

/* json_extract(properties, '$.found') */
static int put_json(writer *x, int k)
{
    char path[200], there[240] = "";
    int at[8], until[8], end;
    bool number, wrap, deep;
    if (!is(x, k, "json_extract") || !is(x, k + 1, "(") || arguments(x, k + 1, at, until) != 2) return k;
    if (until[1] != at[1] + 1 || !text_of(x, at[1], path, sizeof path) || strncmp(path, "$.", 2) || strpbrk(path, "[\"")) return k;
    end = x->pair[k + 1] + 1;
    deep = strchr(path + 2, '.') != NULL;
    number = wants_number(x, k, end);
    wrap = number || is(x, k - 1, "||");
    if (deep) {
        snprintf(there, sizeof there, "{%s}", path + 2);
        for (char *s = there; *s; s++) *s = *s == '.' ? ',' : *s;
    } else snprintf(there, sizeof there, "%s", path + 2);
    space(x, k);
    if (wrap) put_other(x, "(");
    if (until[0] > at[0] + 1 && !is(x, at[0] + 1, ".")) put_other(x, "(");
    put_inside(x, at[0], until[0]);
    if (until[0] > at[0] + 1 && !is(x, at[0] + 1, ".")) put_other(x, ")");
    /* In an order, 10 comes after 9, as long as it isn't a text. */
    put_other(x, begins_order(x, k) ? deep ? " #> " : " -> " : deep ? " #>> " : " ->> ");
    put_text(x, there);
    if (wrap) put_other(x, ")");
    if (number) put_other(x, "::numeric");
    say(x, LOCAL(POSTGRES_ARROW));
    if (number) say(x, LOCAL(POSTGRES_TO_NUMBER));
    return end;
}

/* properties ->> '$.found' */
static int put_arrow(writer *x, int k)
{
    char path[200];
    if ((!is(x, k, "->>") && !is(x, k, "->")) || !text_of(x, k + 1, path, sizeof path) || strncmp(path, "$.", 2) || strpbrk(path + 2, ".[\"")) return k;
    put_word(x, k);
    space(x, k + 1);
    put_text(x, path + 2);
    say(x, LOCAL(POSTGRES_PATH));
    return k + 2;
}

/* sum(found = 0), and a bracket like (text IS NULL) in a sum */
static int put_sum(writer *x, int k)
{
    const bool counts = is(x, k, "sum") || is(x, k, "total"), averages = is(x, k, "avg");
    if ((counts || averages) && is(x, k + 1, "(") && x->pair[k + 1] > 0) {
        int from = k + 2, to = x->pair[k + 1];
        const int end = to + 1;
        if (!is_true_or_false(x, from, to)) return k;
        while (is(x, from, "(") && x->pair[from] == to - 1) {
            from++;
            to--;
        }
        space(x, k);
        if (counts && !is(x, end, "FILTER")) {
            put_other(x, "count(*) FILTER (WHERE ");
            put_inside(x, from, to);
            put_other(x, ")");
            say(x, LOCAL(POSTGRES_CONDITION_COUNTED));
        } else {
            put(x, x->sql + x->w[k].at, x->w[k].n);
            put_other(x, "((");
            put_inside(x, from, to);
            put_other(x, ")::int)");
            say(x, LOCAL(POSTGRES_CONDITION_CONVERTED));
        }
        return end;
    }
    if (is(x, k, "(") && x->pair[k] > 0 && (is_one_of(x, k - 1, arithmetic) || is_one_of(x, x->pair[k] + 1, arithmetic)) && is_true_or_false(x, k + 1, x->pair[k])) {
        put_word(x, k);
        put_words(x, k + 1, x->pair[k] + 1);
        put_other(x, "::int");
        say(x, LOCAL(POSTGRES_CONDITION_CONVERTED));
        return x->pair[k] + 1;
    }
    return k;
}

/* ---- other words for the same ---- */

static int put_pattern(writer *x, int k)
{
    char pattern[300];
    if (is(x, k, "LIKE")) {
        bool letters = !text_of(x, k + 1, pattern, sizeof pattern);
        for (const char *s = pattern; !letters && *s; s++) letters = isalpha((unsigned char)*s) || (*s & 0x80);
        if (!letters) return k;                    /* Then capitals don't matter. */
        space(x, k);
        put_other(x, "ILIKE");
        say(x, LOCAL(POSTGRES_LIKE));
        return k + 1;
    }
    if (!is(x, k, "GLOB") || !text_of(x, k + 1, pattern, sizeof pattern) || strpbrk(pattern, "[%_\\")) return k;
    for (char *s = pattern; *s; s++) *s = *s == '*' ? '%' : *s == '?' ? '_' : *s;
    space(x, k);
    put_other(x, "LIKE ");
    put_text(x, pattern);
    say(x, LOCAL(POSTGRES_GLOB));
    return k + 2;
}

static int put_function(writer *x, int k)
{
    static const struct { const char *here, *there; } names[] = {
        {"ifnull", "coalesce"}, {"instr", "strpos"}, {"typeof", "pg_typeof"}, {"group_concat", "string_agg"}, {"min", "least"}, {"max", "greatest"}};
    static const char *const none[] = {"printf", "strftime", "datetime", "julianday", "json_each", "json_tree", NULL};
    int at[8], until[8], n;
    if (!is(x, k + 1, "(") || (x->w[k].kind != WORD_FUNCTION && x->w[k].kind != WORD_NAME)) return k;
    n = arguments(x, k + 1, at, until);
    if (is_one_of(x, k, none)) {
        say(x, LOCAL(POSTGRES_HAS_NO), word_at(x, k, (char[80]){""}));
        x->t->refused = true;
        return k;
    }
    if (is(x, k, "iif") && n == 3) {
        static const char *const between[] = {"CASE WHEN ", " THEN ", " ELSE "};
        space(x, k);
        for (int i = 0; i < 3; i++) {
            put_other(x, between[i]);
            put_inside(x, at[i], until[i]);
        }
        put_other(x, " END");
        say(x, LOCAL(POSTGRES_IIF));
        return x->pair[k + 1] + 1;
    }
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        if (!is(x, k, names[i].here) || ((is(x, k, "min") || is(x, k, "max")) && n < 2)) continue;
        space(x, k);
        put_other(x, names[i].there);
        say(x, LOCAL(POSTGRES_FUNCTION), names[i].here, names[i].there);
        if (strcmp(names[i].there, "string_agg") || !n) return k + 1;
        put_words(x, k + 1, until[0]);
        if (column(x, until[0] - 1, "(type LIKE '%INT%' OR type = 'REAL')")) {
            put_other(x, "::text");
            say(x, LOCAL(POSTGRES_STRING_AGG));
        }
        if (n > 1) return until[0];
        put_other(x, ", ',')");
        return x->pair[k + 1] + 1;
    }
    return k;
}

static int put_operator(writer *x, int k)
{
    static const char *const only[] = {"NULL", "TRUE", "FALSE", "DISTINCT", NULL};
    if (is(x, k, "==")) {
        space(x, k);
        put_other(x, "=");
        say(x, LOCAL(POSTGRES_ONE_EQUALS));
        return k + 1;
    }
    if (is(x, k, "IS")) {
        const bool not = is(x, k + 1, "NOT");
        if (is_one_of(x, k + 1 + not, only)) return k;
        put_word(x, k);
        put_other(x, not ? " DISTINCT FROM" : " NOT DISTINCT FROM");
        say(x, "%s", not ? LOCAL(POSTGRES_IS) : LOCAL(POSTGRES_IS_NOT));
        return k + 1 + not;
    }
    return k;
}

/* What SELECT calls something: from the word after AS back to what it is. False if it calls nothing so. */
static bool called(const writer *x, const selecting *s, int name, int *from, int *to)
{
    const int end = part_of(x, s, "FROM") < 0 ? s->to : part_of(x, s, "FROM");
    int begins = s->from + 1 + is(x, s->from + 1, "DISTINCT");
    for (int k = begins; k <= end; k++) {
        if (k < end && !(x->level[k] == s->level && is(x, k, ","))) continue;
        if (k - begins > 2 && is(x, k - 2, "AS") && same_name(x, k - 1, name)) {
            *from = begins;
            *to = k - 2;
            return true;
        }
        begins = k + 1;
    }
    return false;
}

/* WHERE 1, or WHERE found: a number that is taken for true or false */
static int put_truth(writer *x, int k)
{
    static const char *const before[] = {"WHERE", "HAVING", "AND", "OR", "NOT", NULL}, *const others[] = {"AND", "OR", "WHERE", "HAVING", "ON", NULL};
    const int name = is(x, k + 1, ".") ? k + 2 : k;
    const bool number = x->w[k].kind == WORD_NUMBER;
    if (!is_one_of(x, k - 1, before) || is(x, k - 2, "IS") || (!number && !is_name(x, name)) || end_of(x, k, false) != name + 1) return k;
    /* 1920 AND 1930 belong together after BETWEEN. */
    for (int i = k - 2; is(x, k - 1, "AND") && i > 0 && !(x->level[i] <= x->level[k] && is_one_of(x, i, others)); i--)
        if (x->level[i] == x->level[k] && is(x, i, "BETWEEN")) return k;
    for (int i = 0; !number && i < x->select_n; i++) {
        int from, to;
        if (called(x, &x->selects[i], name, &from, &to) && is_true_or_false(x, from, to)) return k;     /* that is what it is there already */
    }
    space(x, k);
    if (number) put_other(x, atof(x->sql + x->w[k].at) != 0 ? "true" : "false");
    else {
        for (int i = k; i <= name; i++) put(x, x->sql + x->w[i].at, x->w[i].n);
        put_other(x, " <> 0");
    }
    say(x, LOCAL(POSTGRES_CONDITION_AFTER), word_at(x, k - 1, (char[80]){""}));
    return name + 1;
}

/* A name that Postgres reads as something else, or in other quotes */
static int put_name(writer *x, int k)
{
    static const char *const reserved[] = {"offset", "user", "any", "some", "both", "leading", "trailing", "only", "array", "fetch", "grant", "for", "analyze", NULL};
    const char quote = x->sql[x->w[k].at];
    char s[120];
    if (x->w[k].kind == WORD_NAME && (quote == '`' || quote == '[' || quote == '"')) {
        snprintf(s, sizeof s, "%.*s", x->w[k].n - 2, x->sql + x->w[k].at + 1);
        if (quote == '"') {
            /* SQLite takes it for a text if there is nothing of that name. */
            word bare = x->w[k];
            bool there;
            x->w[k].at++;
            x->w[k].n -= 2;
            there = is(x, k - 1, "AS") || is(x, k - 1, "FROM") || is(x, k - 1, "JOIN") || column(x, k, "1");
            x->w[k] = bare;
            if (there) return k;
            space(x, k);
            put_text(x, s);
            say(x, LOCAL(POSTGRES_DOUBLE_QUOTES));
            return k + 1;
        }
        space(x, k);
        put_other(x, "\"");
        put_other(x, s);
        put_other(x, "\"");
        say(x, LOCAL(POSTGRES_QUOTED_NAME));
        return k + 1;
    }
    if (is(x, k, "rowid") && x->w[k].kind == WORD_NAME) {
        say(x, LOCAL(POSTGRES_ROWID));
        x->t->refused = true;
        return k;
    }
    if (!is_one_of(x, k, reserved) || is(x, k - 1, "LIMIT") || is(x, k + 1, "(")) return k;
    /* LIMIT 5 OFFSET 10 */
    if (is(x, k, "offset") && k + 1 < x->n && x->w[k + 1].kind == WORD_NUMBER && !is(x, k - 1, ",")) return k;
    space(x, k);
    snprintf(s, sizeof s, "\"%.*s\"", x->w[k].n, x->sql + x->w[k].at);
    put_other(x, s);
    say(x, LOCAL(POSTGRES_KEYWORD), word_at(x, k, (char[80]){""}));
    return k + 1;
}

/* In WHERE and HAVING, SQLite knows already what SELECT calls something, and Postgres doesn't. */
static int put_called(writer *x, int k)
{
    static const char *const until[] = {"GROUP", "HAVING", "WINDOW", "ORDER", "LIMIT", "UNION", "EXCEPT", "INTERSECT", NULL};
    const selecting *s = x->in[k] < 0 ? NULL : &x->selects[x->in[k]];
    bool where, having;
    int from, to;
    if (!s || !is_name(x, k) || is(x, k - 1, ".") || is(x, k + 1, ".") || is(x, k + 1, "(")) return k;
    where = is_part(x, s, k, "WHERE", until);
    having = is_part(x, s, k, "HAVING", until);
    if ((!where && !having) || !called(x, s, k, &from, &to) || column(x, k, "1")) return k;
    for (int i = 0; i < x->select_n; i++) {
        int a, b;
        if (x->selects[i].from > s->from && x->selects[i].to <= s->to && called(x, &x->selects[i], k, &a, &b)) return k;    /* it is a column of what it is from */
    }
    space(x, k);
    if (to - from > 1 && x->pair[from + 1] != to - 1) put_other(x, "(");
    {
        const int at = x->length;
        put_inside(x, from, to);
        if (x->t->others < TWIN_PLACES) {
            x->t->other[x->t->others].at = at;
            x->t->other[x->t->others++].n = x->length - at;
        }
    }
    if (to - from > 1 && x->pair[from + 1] != to - 1) put_other(x, ")");
    say(x, LOCAL(POSTGRES_NO_NAMES), having ? "HAVING" : "WHERE", word_at(x, k, (char[80]){""}));
    return k + 1;
}

/* What is missing comes first here, and last there. */
static int put_order(writer *x, int k)
{
    const int name = is(x, k + 1, ".") ? k + 2 : k;
    const bool down = is(x, name + 1, "DESC");
    const int end = name + 1 + (down || is(x, name + 1, "ASC"));
    if (!is_name(x, name) || is(x, name + 1, "(") || is(x, end, "NULLS") || end != end_of(x, end < x->n ? end : name, true) || !begins_order(x, k) || !column(x, name, MAY_BE_MISSING)) return k;
    for (int i = k; i < end; i++) put_word(x, i);
    put_other(x, down ? " NULLS LAST" : " NULLS FIRST");
    say(x, down ? LOCAL(POSTGRES_NULL_LAST) : LOCAL(POSTGRES_NULL_FIRST), word_at(x, name, (char[80]){""}));
    return end;
}

static int put_limit(writer *x, int k)
{
    if (!is(x, k, "LIMIT") || !is(x, k + 2, ",")) return k;
    put_word(x, k);
    space(x, k + 1);
    put(x, x->sql + x->w[k + 3].at, x->w[k + 3].n);
    put_other(x, " OFFSET ");
    put(x, x->sql + x->w[k + 1].at, x->w[k + 1].n);
    say(x, LOCAL(POSTGRES_LIMIT));
    return k + 4;
}

/* Where INSERT OR IGNORE says what it does instead: before RETURNING, or at its end */
static int end_of_insert(const writer *x)
{
    int end = x->n;
    for (int k = x->n - 1; k > 0; k--)
        if (x->level[k] == 0 && (is(x, k, "RETURNING") || is(x, k, ";"))) end = k;
    return end;
}

static bool ignores(const writer *x) { return is(x, 0, "INSERT") && is(x, 1, "OR") && is(x, 2, "IGNORE"); }

/* The words at the beginning of a statement that isn't a SELECT */
static int put_first(writer *x, int k)
{
    if (!k && is(x, 0, "EXPLAIN")) {
        put_word(x, 0);
        say(x, LOCAL(POSTGRES_EXPLAIN));
        return is(x, 1, "QUERY") && is(x, 2, "PLAN") ? 3 : 1;
    }
    if (k == 1 && ignores(x)) {
        say(x, LOCAL(POSTGRES_OR_IGNORE));
        return 3;
    }
    if (ignores(x) && k == end_of_insert(x)) {
        put_other(x, " ON CONFLICT DO NOTHING");
        put_word(x, k);
        return k + 1;
    }
    return k;
}

/* Before WHERE what is looked for joins the tables, if it is needed more than once. */
static void put_asked(writer *x, int k)
{
    const selecting *s = x->in[k] < 0 ? NULL : &x->selects[x->in[k]];
    if (!s || !s->asks || !is(x, k, "WHERE") || x->level[k] != s->level) return;
    put_other(x, ", ");
    {
        char weight;
        index_asked(x, s->match, &weight);
        put_question(x, s->index, weight, s->match + 2, end_of(x, s->match + 2, false));
    }
    put_other(x, " AS query");
}

static void put_words(writer *x, int from, int to)
{
    static int (*const ways[])(writer *, int) = {put_first, put_match,   put_table, put_order,    put_ranked,   put_headline, put_json, put_arrow,
                                                 put_sum,   put_pattern, put_limit, put_function, put_operator, put_called,   put_truth, put_name};
    for (int k = from; k < to;) {
        int next = k;
        put_asked(x, k);
        for (size_t i = 0; next == k && i < sizeof ways / sizeof *ways; i++) next = ways[i](x, k);
        if (next == k) put_word(x, next++);
        k = next;
    }
}

/* ---- what is the same, and still does something else ---- */

static const char *const sums[] = {"count", "sum", "avg", "min", "max", "total", "group_concat", "FILTER", NULL};

/* It goes into a sum, or is counted, in this SELECT. */
static bool is_summed(const writer *x, int in, int k)
{
    for (int i = k, level = x->level[k]; i > 0 && level > 0; i--) {
        if (!is(x, i, "(") || x->level[i] != level - 1) continue;
        if (x->in[i - 1] == in && is_one_of(x, i - 1, sums)) return true;
        level--;
    }
    return false;
}

/* GROUP BY has this column, or all of what it is in: by its place, by what it is called, or word for word. */
static bool is_grouped(const writer *x, const selecting *s, int name, int begins, int stops, int ends, int place)
{
    static const char *const after[] = {"HAVING", "WINDOW", "ORDER", "LIMIT", NULL};
    const int group = part_of(x, s, "GROUP");
    for (int from = group + 2, to; group >= 0 && from < s->to && !is_one_of(x, from - 1, after); from = to + 1) {
        bool alike;
        to = end_of(x, from, true);
        if (to == from + 1 && x->w[from].kind == WORD_NUMBER && atoi(x->sql + x->w[from].at) == place) return true;
        if (is_name(x, to - 1) && (same_name(x, to - 1, name) || is(x, to - 1, "id") || (stops < ends && same_name(x, to - 1, ends - 1)))) return true;
        alike = to - from == stops - begins;
        for (int i = 0; alike && i < to - from; i++) alike = same_name(x, from + i, begins + i);
        if (alike) return true;
        if (!is(x, to, ",")) break;
    }
    return false;
}

/* The first column in an item of a SELECT that sums or groups, which does neither with it; or -1 */
static int bare_column(const writer *x, const selecting *s, int begins, int stops, int ends, int place)
{
    const int in = (int)(s - x->selects);
    for (int k = begins; k < stops; k++)
        if (is(x, k, "OVER")) return -1;
    for (int k = begins; k < stops; k++) {
        const bool dotted = is(x, k - 1, ".");
        if (!is_name(x, k) || is(x, k + 1, "(") || is(x, k + 1, ".") || is_summed(x, in, k) || !column_in(x, in, k, "1")) continue;
        if (x->in[k] != in) {
            /* In a SELECT within it, that is a column of what it is asked of, unless there is none. */
            bool own = !dotted && column_in(x, x->in[k], k, "1");
            for (int i = 0; dotted && i < x->table_n; i++) own = own || (x->in[x->tables[i]] == x->in[k] && same_name(x, x->tables[i], k - 2));
            if (own) continue;
        }
        if (!is_grouped(x, s, k, begins, stops, ends, place)) return k;
    }
    return -1;
}

static void look_at_select(writer *x, const selecting *s)
{
    const int in = (int)(s - x->selects), from = part_of(x, s, "FROM"), end = from < 0 ? s->to : from;
    bool sum = part_of(x, s, "GROUP") >= 0;
    for (int k = s->from; k < end; k++) sum = sum || (x->in[k] == in && is_one_of(x, k, sums) && is(x, k + 1, "(") && !is(x, x->pair[k + 1] + 1, "OVER"));
    for (int k = s->from + 1 + is(x, s->from + 1, "DISTINCT"), place = 1; k < end; k++, place++) {
        const int begins = k;
        int stops, bare;
        while (k < end && !(x->level[k] == s->level && is(x, k, ","))) k++;
        stops = k - begins > 2 && is(x, k - 2, "AS") ? k - 2 : k;
        if (is_true_or_false(x, begins, stops)) say(x, LOCAL(POSTGRES_T_OR_F));
        if (is(x, begins, "*") && s->index) say(x, LOCAL(POSTGRES_STAR_SHOWS_INDEX));
        if (!sum || (bare = bare_column(x, s, begins, stops, k, place)) < 0) continue;
        say(x, LOCAL(POSTGRES_NOT_GROUPED), word_at(x, bare, (char[80]){""}));
        x->t->refused = true;
    }
    for (int k = from + 1; from >= 0 && k < s->to && !is(x, k, "WHERE"); k++) {
        if (x->in[k] == in && (is(x, k - 1, "FROM") || is(x, k - 1, "JOIN") || is(x, k - 1, ",")))
            for (const word_index *i = x->indexes; i && i->table; i++)
                if (!i->words && is(x, k, i->table)) say(x, "%s", local_of(i->says));
        if (x->level[k] == s->level && is(x, k, "(") && is(x, k + 1, "SELECT") && x->pair[k] > 0 && !is(x, x->pair[k] + 1, "AS") && !is_name(x, x->pair[k] + 1))
            say(x, LOCAL(POSTGRES_NEEDS_NO_NAME));
    }
}

/* What two do at once is settled by either in its own way. */
static void look_at_change(writer *x)
{
    bool seen = false, conflict = false;
    int where = 0;
    for (int k = 0; k < x->n; k++) {
        where = where || is(x, k, "WHERE");
        seen = seen || (where && is(x, k, "version") && is(x, k + 1, "="));
        conflict = conflict || is(x, k, "CONFLICT") || is(x, k, "IGNORE");
    }
    if (is(x, 0, "UPDATE") && seen) say(x, LOCAL(POSTGRES_AT_ONCE_VERSION));
    else if (is(x, 0, "UPDATE")) say(x, LOCAL(POSTGRES_AT_ONCE_REPLACES));
    else if (is(x, 0, "INSERT") && conflict) say(x, LOCAL(POSTGRES_AT_ONCE_NOTHING));
}

/* ---- all of it ---- */

static bool take_apart(writer *x)
{
    static const char *const before[] = {"FROM", "JOIN", "INTO", "UPDATE", NULL}, *const comma[] = {",", NULL};
    int open[LEVELS], current[LEVELS + 1] = {-1}, level = 0;
    x->n = words_of(x->sql, x->w, WORDS);
    if (x->n > WORDS) return false;
    for (int k = 0; k < x->n; k++) {
        if (x->w[k].kind == WORD_OPEN) return false;
        x->pair[k] = -1;
        if (is(x, k, ")")) {
            if (!level--) return false;
            x->pair[k] = open[level];
            x->pair[open[level]] = k;
        }
        if (is(x, k, "SELECT")) {
            if (x->select_n == SELECTS) return false;
            x->selects[x->select_n] = (selecting){k, x->n, level, -1, NULL, false, false};
            current[level] = x->select_n++;
        }
        x->level[k] = level;
        x->in[k] = current[level];
        if (is(x, k, "(")) {
            if (level == LEVELS) return false;
            open[level++] = k;
            current[level] = is(x, k + 1, "SELECT") || is(x, k + 1, "WITH") || is(x, k + 1, "VALUES") ? -1 : current[level - 1];
        }
    }
    if (level) return false;
    for (int i = 0; i < x->select_n; i++) {
        selecting *s = &x->selects[i];
        char weight;
        bool from = false;
        for (int k = s->from + 1; k < s->to; k++)
            if (x->level[k] < s->level || (x->level[k] == s->level && (is(x, k, "UNION") || is(x, k, "EXCEPT") || is(x, k, "INTERSECT") || is(x, k, ";")))) s->to = k;
        for (int k = s->from; k < s->to; k++) {
            if (x->in[k] != i) continue;
            if (s->match < 0 && index_asked(x, k, &weight)) {
                s->match = k;
                s->index = index_asked(x, k, &weight);
            }
            s->asks = s->asks || is(x, k, "highlight") || is(x, k, "snippet") || is(x, k, "bm25") || (is(x, k, "rank") && !is(x, k + 1, "(") && !is(x, k - 1, "AS"));
            s->ranked = s->ranked || (!from && is(x, k, "rank") && (is(x, k + 1, ",") || is(x, k + 1, "FROM")));
            from = from || is(x, k, "FROM");
        }
        s->asks = s->asks && s->index && part_of(x, s, "WHERE") >= 0 && s->match > part_of(x, s, "WHERE");
    }
    /* After a comma there may be a table, and mostly it is something else. */
    for (int commas = 0; commas < 2; commas++)
        for (int k = 1; k < x->n && x->table_n < TABLES; k++)
            if (is_name(x, k) && is_one_of(x, k - 1, commas ? comma : before)) x->tables[x->table_n++] = k;
    return x->n > 0;
}

void twin_free(twin *t)
{
    free(t->sql);
    memset(t, 0, sizeof *t);
}

void twin_of(sqlite3 *db, const word_index *indexes, const char *sql, twin *t)
{
    sqlite3_stmt *st = NULL;
    writer *x = calloc(1, sizeof *x);
    const char *rest = "";
    bool good;
    if (!x) abort();
    twin_free(t);
    x->db = db;
    x->indexes = indexes;
    x->sql = sql;
    x->t = t;
    good = sqlite3_prepare_v2(db, sql, -1, &st, &rest) == SQLITE_OK && st;
    sqlite3_finalize(st);
    if (good && take_apart(x)) {
        put(x, "", 0);
        put_words(x, 0, x->n);
        if (ignores(x) && end_of_insert(x) == x->n) put_other(x, " ON CONFLICT DO NOTHING");
        for (int i = 0; i < x->select_n; i++) look_at_select(x, &x->selects[i]);
        look_at_change(x);
    }
    free(x);
}
