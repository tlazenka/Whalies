/*
 * A shelf, and somebody who looks for words on it (see reader.h).
 */
#include "reader.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- a page ---- */

void page_free(page *p)
{
    const uint32_t serial = p->serial;
    for (int i = 0; i < p->n; i++) free(p->lines[i].text);
    free(p->lines);
    free(p->note);
    memset(p, 0, sizeof *p);
    p->serial = serial + 1;
}

static const char *text_of(sqlite3_stmt *st, int i)
{
    const char *s = (const char *)sqlite3_column_text(st, i);
    return s ? s : "";
}

static void read_lines(page *p, sqlite3 *db)
{
    sqlite3_stmt *st = NULL;
    int room = 0;
    if (sqlite3_prepare_v2(db, "SELECT text, part, indent FROM line WHERE who = ?1 AND title = ?2 ORDER BY n", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, p->who, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 2, p->title, -1, SQLITE_STATIC);
        while (sqlite3_step(st) == SQLITE_ROW) {
            if (p->n == room) {
                room = room ? room * 2 : 32;
                p->lines = realloc(p->lines, (size_t)room * sizeof *p->lines);
                if (!p->lines) abort();
            }
            p->lines[p->n++] = (page_line){copy_of(text_of(st, 0)), sqlite3_column_int(st, 1), sqlite3_column_int(st, 2), 0, false};
        }
    }
    sqlite3_finalize(st);
}

/* The lines of a poem as it was after the printing ?1, each with its number in `change`: line 12 of Countee Cullen's course */
static const char as_it_was[] =
    "SELECT row_number() OVER (ORDER BY place), line FROM"
    " (SELECT line, place, text, row_number() OVER (PARTITION BY line ORDER BY id DESC) AS back FROM change WHERE printing <= ?1) WHERE back = 1 AND text IS NOT NULL";

/* If it was printed more than once, which one of them this is: that one, or with 0 the first that was like it */
static void read_printing(page *p, sqlite3 *db, int which)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, "SELECT id, (SELECT max(id) FROM printing), substr(book, 1, instr(book || ',', ',') - 1) || ', ' || year FROM printing WHERE title = ?1 AND ?2 IN (0, id) ORDER BY id LIMIT 1", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, p->title, -1, SQLITE_STATIC);
        sqlite3_bind_int(st, 2, which);
        if (sqlite3_step(st) == SQLITE_ROW) {
            p->printing = sqlite3_column_int(st, 0);
            p->printings = sqlite3_column_int(st, 1);
            snprintf(p->printed, sizeof p->printed, "%s", text_of(st, 2));
        }
    }
    sqlite3_finalize(st);
    st = NULL;
    if (p->printing && sqlite3_prepare_v2(db, as_it_was, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, p->printing);
        while (sqlite3_step(st) == SQLITE_ROW) {
            const int n = sqlite3_column_int(st, 0);
            if (n > 0 && n <= p->n) p->lines[n - 1].line = sqlite3_column_int(st, 1);
        }
    }
    sqlite3_finalize(st);
}

/* All of it, in place of what is there. False if there is nothing of that name, and then that stays. */
static bool load(page *p, sqlite3 *db, const char *who, const char *title, int printing)
{
    sqlite3_stmt *st = NULL;
    bool there = false;
    if (sqlite3_prepare_v2(db, "SELECT who, title, book, year, kind = 'prose', note FROM shelf WHERE who = ?1 AND title = ?2", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, who, -1, SQLITE_TRANSIENT);               /* they may be the page's own */
        sqlite3_bind_text(st, 2, title, -1, SQLITE_TRANSIENT);
        there = sqlite3_step(st) == SQLITE_ROW;
    }
    if (there) {
        page_free(p);
        snprintf(p->who, sizeof p->who, "%s", text_of(st, 0));
        snprintf(p->title, sizeof p->title, "%s", text_of(st, 1));
        snprintf(p->book, sizeof p->book, "%s", text_of(st, 2));
        p->year = sqlite3_column_int(st, 3);
        p->prose = sqlite3_column_int(st, 4) != 0;
        p->note = sqlite3_column_type(st, 5) == SQLITE_NULL ? NULL : copy_of(text_of(st, 5));
        read_lines(p, db);
        read_printing(p, db, printing);
    }
    sqlite3_finalize(st);
    return there;
}

bool page_open(page *p, sqlite3 *db, const char *who, const char *title, int at)
{
    if ((strcmp(p->who, who) || strcmp(p->title, title) || !p->n || p->turned) && !load(p, db, who, title, 0)) return false;
    if (at < 0 || at > p->n) at = 0;
    if (at != p->at) p->serial++;
    p->at = at;
    return true;
}

int page_line_at(const page *p, int line)
{
    for (int i = 0; line && i < p->n; i++)
        if (p->lines[i].line == line) return i + 1;
    return 0;
}

bool page_print(page *p, sqlite3 *db, int printing)
{
    const int line = p->at ? p->lines[p->at - 1].line : 0;
    sqlite3_stmt *st = NULL;
    bool there = false;
    if (!p->printings || printing < 1 || printing > p->printings) return false;
    if (sqlite3_prepare_v2(db, "SELECT title FROM printing WHERE id = ?1", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, printing);
        there = sqlite3_step(st) == SQLITE_ROW && load(p, db, p->who, text_of(st, 0), printing);
    }
    sqlite3_finalize(st);
    st = NULL;
    if (!there) return false;
    p->turned = true;
    p->at = page_line_at(p, line);
    if (printing > 1 && sqlite3_prepare_v2(db, "SELECT line FROM change WHERE printing = ?1", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, printing);
        while (sqlite3_step(st) == SQLITE_ROW) {
            const int n = page_line_at(p, sqlite3_column_int(st, 0));
            if (n) p->lines[n - 1].changed = true;
        }
    }
    sqlite3_finalize(st);
    return true;
}

/* ---- where a row is from ---- */

/* What is in a cell without what highlight() and snippet() may have put there: brackets, and the signs of this program. Where there are
 * dots something else may be left out, so they part it like a stroke. */
static void without_marks(char *to, size_t size, const char *s)
{
    size_t n = 0;
    while (*s && n + 4 < size) {
        const bool dots = !strncmp(s, "...", 3) || !strncmp(s, "\xe2\x80\xa6", 3);
        if (*s == '[' || *s == ']' || *s == FOUND_FROM || *s == FOUND_TO) s++;
        else if (dots) {
            memcpy(to + n, " / ", 3);
            n += 3;
            s += 3;
        } else to[n++] = *s++;
    }
    to[n] = 0;
}

/* The line that has the most of a text in it, which may be part of it, or run over several with a stroke between them. 0 if none does. */
static int line_with(const page *p, const char *text)
{
    char bare[600], *s = bare;
    size_t most = 7;                               /* less than that could be from anywhere */
    int at = 0;
    without_marks(bare, sizeof bare, text);
    while (*s) {
        char *stroke = strstr(s, " / "), *end;
        char *next = stroke ? stroke + 3 : s + strlen(s);
        if (stroke) *stroke = 0;
        while (*s == ' ' || *s == '/') s++;
        for (end = s + strlen(s); end > s && (end[-1] == ' ' || end[-1] == '/');) *--end = 0;
        for (int i = 0; strlen(s) > most && i < p->n; i++)
            if (strstr(p->lines[i].text, s)) {
                most = strlen(s);
                at = i + 1;
            }
        s = next;
    }
    return at;
}

static bool look_up(sqlite3 *db, const char *sql, const char *one, const char *two, char *who, size_t who_size, char *title, size_t title_size, int *at)
{
    sqlite3_stmt *st = NULL;
    bool there = false;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, one, -1, SQLITE_STATIC);
        if (two) sqlite3_bind_text(st, 2, two, -1, SQLITE_STATIC);
        if (sqlite3_step(st) == SQLITE_ROW) {
            snprintf(who, who_size, "%s", text_of(st, 0));
            snprintf(title, title_size, "%s", text_of(st, 1));
            *at = sqlite3_column_int(st, 2);
            there = true;
        }
    }
    sqlite3_finalize(st);
    return there;
}

/* The number in a cell of that name; 0 if there is none */
static int number_in(const table *t, int row, const char *name)
{
    const int i = table_column(t, name);
    return i >= 0 && table_at(t, row, i)->type == CELL_INTEGER ? (int)table_at(t, row, i)->number : 0;
}

/* A row that is about a printing: it says which one, or it is that one's row. Then the poem is turned there, to the line that it names. */
static bool follow_printing(page *p, sqlite3 *db, const table *t, int row)
{
    const int by_title = table_column(t, "title"), line = number_in(t, row, "line");
    const bool own = table_column(t, "printing") < 0 && table_column(t, "book") >= 0 && table_column(t, "id") >= 0;
    const int which = number_in(t, row, own ? "id" : "printing");
    char number[16], who[24], title[160];
    int at = 0;
    snprintf(number, sizeof number, "%d", which);
    if (!which || !look_up(db, "SELECT shelf.who, title, id FROM printing JOIN shelf USING (title) WHERE id = CAST(?1 AS INTEGER) AND ?2 IN ('', title)", number,
                           table_at(t, row, by_title)->text, who, sizeof who, title, sizeof title, &at)) return false;
    if (!page_open(p, db, who, title, 0) || !page_print(p, db, which)) return false;
    p->at = page_line_at(p, line);
    return true;
}

/* A row that has the number of a line and just what the sheet says there: then it is the sheet that lies there, and not the book. Which
 * poem it is can be read off it, as most of its lines are right. */
static bool follow_sheet(page *p, sqlite3 *db, const table *t, int row)
{
    static const char poem[] = "SELECT who, title, count(*) FROM proof JOIN line ON line.n = proof.line AND line.text = proof.text GROUP BY who, title ORDER BY 3 DESC LIMIT 1";
    const int by_text = table_column(t, "text"), line = number_in(t, row, "line");
    char number[16], who[24], title[160];
    int agree = 0;
    sqlite3_stmt *st = NULL;
    snprintf(number, sizeof number, "%d", line);
    if (!line || by_text < 0 || !look_up(db, "SELECT '', '', line FROM proof WHERE line = CAST(?1 AS INTEGER) AND text = ?2", number, table_at(t, row, by_text)->text,
                                         who, sizeof who, title, sizeof title, &agree)) return false;
    if (!look_up(db, poem, "", NULL, who, sizeof who, title, sizeof title, &agree) || !load(p, db, who, title, 0)) return false;
    if (sqlite3_prepare_v2(db, "SELECT line, version > 1, text FROM proof", -1, &st, NULL) == SQLITE_OK)
        while (sqlite3_step(st) == SQLITE_ROW) {
            const int at = sqlite3_column_int(st, 0);
            if (at < 1 || at > p->n) continue;
            free(p->lines[at - 1].text);
            p->lines[at - 1].text = copy_of(text_of(st, 2));
            p->lines[at - 1].changed = sqlite3_column_int(st, 1) != 0;
        }
    sqlite3_finalize(st);
    p->sheet = p->turned = true;
    p->printings = p->printing = 0;
    p->at = line <= p->n ? line : 0;
    return true;
}

/* A number called `id` can be that of anything, a row of the log for one. It is that of a line if the row says something else of this line. */
static bool is_line(sqlite3 *db, const table *t, int row, const char *id)
{
    static const char *const names[] = {"who", "title", "text"};
    int agree = 0;
    char all[3][600] = {"", "", ""};
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, "SELECT who, title, text FROM line WHERE id = CAST(?1 AS INTEGER)", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, id, -1, SQLITE_STATIC);
        if (sqlite3_step(st) == SQLITE_ROW)
            for (int i = 0; i < 3; i++) snprintf(all[i], sizeof all[i], "%s", text_of(st, i));
    }
    sqlite3_finalize(st);
    for (int i = 0; i < 3; i++) {
        const int k = table_column(t, names[i]);
        if (k < 0) continue;
        if (strncmp(all[i], table_at(t, row, k)->text, sizeof all[i] - 1)) return false;
        agree++;
    }
    return agree > 0;
}

bool page_follow(page *p, sqlite3 *db, const table *t, int row)
{
    const int by_title = table_column(t, "title"), by_who = table_column(t, "who"), by_id = table_column(t, "id"), by_doc = table_column(t, "doc"), by_book = table_column(t, "book");
    char who[24], title[160];
    int at = 0;
    bool there = false;
    if (follow_printing(p, db, t, row) || follow_sheet(p, db, t, row)) return true;
    if (by_doc >= 0 || (by_id >= 0 && is_line(db, t, row, table_at(t, row, by_id)->text)))
        there = look_up(db, "SELECT who, title, n FROM line WHERE id = CAST(?1 AS INTEGER)", table_at(t, row, by_doc >= 0 ? by_doc : by_id)->text, NULL,
                        who, sizeof who, title, sizeof title, &at);
    if (!there && by_title >= 0)
        there = look_up(db, "SELECT who, title, 0 FROM shelf WHERE title = ?1 AND ?2 IN ('', who) ORDER BY rowid LIMIT 1", table_at(t, row, by_title)->text,
                        table_at(t, row, by_who)->text, who, sizeof who, title, sizeof title, &at);
    for (int i = 0; !there && i < t->columns; i++)
        if (table_at(t, row, i)->type == CELL_TEXT && strlen(table_at(t, row, i)->text) > 11)
            there = look_up(db, "SELECT who, title, n FROM line WHERE text = ?1 LIMIT 1", table_at(t, row, i)->text, NULL, who, sizeof who, title, sizeof title, &at);
    /* Or it says who has written it, and in which book it is: then it is the first of theirs there. If there is only one row, the book is enough. */
    if (!there && by_book >= 0 && (by_who >= 0 || t->rows == 1))
        there = look_up(db, "SELECT who, title, 0 FROM shelf WHERE book = ?1 AND ?2 IN ('', who) ORDER BY rowid LIMIT 1", table_at(t, row, by_book)->text,
                        table_at(t, row, by_who)->text, who, sizeof who, title, sizeof title, &at);
    if (!there || !page_open(p, db, who, title, p->at)) return false;
    if (!at) at = number_in(t, row, "n");
    for (int i = 0; !at && i < t->columns; i++)
        if (i != by_title && i != by_who && i != by_book && table_at(t, row, i)->type == CELL_TEXT) at = line_with(p, table_at(t, row, i)->text);
    return page_open(p, db, p->who, p->title, at);
}

/* ---- the shelf ---- */

static void show(reader *r, sqlite3 *db, reader_shows what, const char *sql, const char *with)
{
    char *it = sqlite3_mprintf(sql, with);
    r->shows = what;
    r->row = -1;
    if (it) ask(db, it, &r->rows);
    sqlite3_free(it);
}

static void forget(reader *r)
{
    sqlite3_free(r->match);
    r->match = NULL;
    r->words[0] = 0;
}

void reader_books(reader *r, sqlite3 *db)
{
    forget(r);
    r->book[0] = 0;
    show(r, db, READER_BOOKS, "SELECT 0, title, who, year, printed, text, (SELECT count(*) FROM shelf WHERE shelf.book = book.title) FROM book ORDER BY rowid", "");
}

void reader_take(reader *r, sqlite3 *db, const char *book)
{
    char which[80], *edition;
    const char *const parameters[] = {which};
    snprintf(which, sizeof which, "%s", book);     /* it may be in the rows that are there now */
    forget(r);
    snprintf(r->book, sizeof r->book, "%s", which);
    edition = ask_text(db, "SELECT who || coalesce(', ' || year, '') || ', ' || printed || '.' || char(10) || 'This text is from ' || rtrim(text, '.') || '.' FROM book WHERE title = ?1", 1, parameters);
    snprintf(r->edition, sizeof r->edition, "%s", edition ? edition : "");
    free(edition);
    show(r, db, READER_BOOK, "SELECT 0, title, who, year, (SELECT text FROM line WHERE line.who = shelf.who AND line.title = shelf.title AND n = 1), lines "
                             "FROM shelf WHERE book = %Q ORDER BY rowid", which);
}

void reader_search(reader *r, sqlite3 *db, const char *words, char *match)
{
    char typed[sizeof r->words];
    snprintf(typed, sizeof typed, "%s", words);
    forget(r);
    r->book[0] = 0;
    r->match = match;
    snprintf(r->words, sizeof r->words, "%s", typed);
    if (match) show(r, db, READER_FOUND, "SELECT word.rowid, title, who, year, snippet(word, 0, char(1), char(2), '\xe2\x80\xa6', 28) FROM word JOIN shelf USING (who, title) "
                                         "WHERE word MATCH %Q ORDER BY rank", match);
    else {
        r->shows = READER_FOUND;
        r->row = -1;
        answer_free(&r->rows);
    }
}

bool reader_turn(reader *r, sqlite3 *db, int row)
{
    const table *t = &r->rows.rows;
    char id[24], who[24], title[160];
    int at = 0;
    if (row < 0 || row >= t->rows || r->shows == READER_BOOKS) return false;
    snprintf(id, sizeof id, "%s", table_at(t, row, READER_ID)->text);
    look_up(db, "SELECT who, title, n FROM line WHERE id = CAST(?1 AS INTEGER)", id, NULL, who, sizeof who, title, sizeof title, &at);
    if (!page_open(&r->page, db, table_at(t, row, READER_WHO)->text, table_at(t, row, READER_TITLE)->text, at)) return false;
    r->row = row;
    return true;
}

char *reader_sql(const reader *r)
{
    char *it = r->shows == READER_FOUND ? sqlite3_mprintf("SELECT who, title, text FROM word\nWHERE word MATCH %Q\nORDER BY rank", r->match ? r->match : "")
             : r->shows == READER_BOOK ? sqlite3_mprintf("SELECT * FROM shelf WHERE book = %Q", r->book) : sqlite3_mprintf("SELECT * FROM book"), *sql;
    if (!it) abort();
    sql = copy_of(it);
    sqlite3_free(it);
    return sql;
}

void reader_free(reader *r)
{
    forget(r);
    answer_free(&r->rows);
    page_free(&r->page);
    memset(r, 0, sizeof *r);
    r->row = -1;
}
