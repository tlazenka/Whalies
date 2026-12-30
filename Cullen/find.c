/*
 * A search over the shelf, in a terminal: make try-shelf.
 *
 *     cullen-shelf [--file FILE] [WORDS...]
 *
 *     --file FILE   makes the shelf a file, which anybody can ask as well: sqlite3 FILE "SELECT * FROM book"
 *     WORDS         looks for these, and leaves. Without them it asks what to look for until there is nothing any more.
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L                    /* isatty */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sqlite3.h>

#include "shelf.h"

enum { AT_ONCE = 10, WIDE = 34 };                  /* so many lines are shown, and so wide is the place for whose they are */

static sqlite3 *db;
static bool colour;                                /* what has been found is copper in a terminal, and in brackets elsewhere */
static char *match;                                /* what was looked for last, */
static int shown;                                  /* how many lines of it have been there, */
static sqlite3_int64 lines[AT_ONCE * 100];         /* and which */

static const char *text_of(sqlite3_stmt *st, int i)
{
    const char *s = (const char *)sqlite3_column_text(st, i);
    return s ? s : "";
}

static sqlite3_stmt *asked(const char *sql)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) fprintf(stderr, "%s\n", sqlite3_errmsg(db));
    return st;
}

/* As wide as it is in a terminal, or a little less */
static void print_wide(const char *s, int wide)
{
    int n = 0;
    for (const char *p = s; *p; p++) n += (*p & 0xc0) != 0x80;
    if (n <= wide) {
        printf("%s%*s", s, wide - n, "");
        return;
    }
    for (n = 0; *s && (n < wide - 1 || (*s & 0xc0) == 0x80); s++) {
        n += (*s & 0xc0) != 0x80;
        putchar(*s);
    }
    printf("\xe2\x80\xa6");
}

static const char *before(void) { return colour ? "\033[1;38;5;166m" : "["; }
static const char *after(void) { return colour ? "\033[0m" : "]"; }

/* ---- a search ---- */

static void show_more(void)
{
    static const char sql[] = "SELECT rowid, who || ', ' || title, snippet(word, 0, ?2, ?3, '\xe2\x80\xa6', 18) FROM word WHERE word MATCH ?1 "
                              "ORDER BY rank LIMIT ?4 OFFSET ?5";
    sqlite3_stmt *st = asked(sql);
    const int most = (int)(sizeof lines / sizeof *lines), first = shown;
    sqlite3_bind_text(st, 1, match, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 2, before(), -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 3, after(), -1, SQLITE_STATIC);
    sqlite3_bind_int(st, 4, AT_ONCE < most - shown ? AT_ONCE : most - shown);
    sqlite3_bind_int(st, 5, shown);
    while (sqlite3_step(st) == SQLITE_ROW) {
        lines[shown++] = sqlite3_column_int64(st, 0);
        printf("%4d  ", shown);
        print_wide(text_of(st, 1), WIDE);
        printf("  %s\n", text_of(st, 2));
    }
    sqlite3_finalize(st);
    if (shown == first) printf("That is all.\n");
}

static void search(const char *typed)
{
    sqlite3_stmt *st;
    int found = 0;
    sqlite3_free(match);
    match = shelf_match(db, typed);
    shown = 0;
    if (!match) {
        printf("There is no word in that.\n");
        return;
    }
    {
        /* The question as it can be asked anywhere else, in which a quote is written twice */
        char *sql = sqlite3_mprintf("SELECT who, title, text FROM word WHERE word MATCH %Q ORDER BY rank", match);
        printf("%s\n", sql ? sql : "");
        sqlite3_free(sql);
    }
    st = asked("SELECT count(*) FROM word WHERE word MATCH ?1");
    sqlite3_bind_text(st, 1, match, -1, SQLITE_STATIC);
    if (sqlite3_step(st) == SQLITE_ROW) found = sqlite3_column_int(st, 0);
    sqlite3_finalize(st);
    if (!found) printf("Nobody says that here.\n");
    else {
        printf("%d line%s%s\n", found, found == 1 ? "" : "s", found > AT_ONCE ? ", and these are the best places:" : ":");
        show_more();
    }
}

/* ---- a page ---- */

static void show_page(int which)
{
    static const char head[] = "SELECT line.who, line.title, shelf.book, shelf.year, shelf.note FROM line JOIN shelf USING (who, title) WHERE line.id = ?1";
    static const char body[] = "SELECT line.part, line.indent, line.text, line.id = ?1, abs(line.n - it.n) FROM line JOIN line AS it USING (who, title) "
                               "WHERE it.id = ?1 ORDER BY line.n";
    enum { AROUND = 40 };                          /* Of something long not more than what is around the line */
    sqlite3_stmt *st;
    int part = 0;
    bool left = false;
    if (which < 1 || which > shown) {
        printf("There is no line %d.\n", which);
        return;
    }
    st = asked(head);
    sqlite3_bind_int64(st, 1, lines[which - 1]);
    if (sqlite3_step(st) == SQLITE_ROW) {
        printf("\n%s, %s\n%s", text_of(st, 0), text_of(st, 1), text_of(st, 2));
        if (sqlite3_column_type(st, 3) != SQLITE_NULL) printf(", %d", sqlite3_column_int(st, 3));
        printf("\n");
        if (sqlite3_column_type(st, 4) != SQLITE_NULL) printf("%s\n", text_of(st, 4));
    }
    sqlite3_finalize(st);
    st = asked(body);
    sqlite3_bind_int64(st, 1, lines[which - 1]);
    while (sqlite3_step(st) == SQLITE_ROW) {
        const bool here = sqlite3_column_int(st, 3) != 0;
        if (sqlite3_column_int(st, 4) > AROUND) {
            if (!left) printf("\n  \xe2\x80\xa6\n");
            left = true;
            continue;
        }
        left = false;
        if (sqlite3_column_int(st, 0) != part) printf("\n");
        part = sqlite3_column_int(st, 0);
        printf("%s%*s%s%s%s\n", here ? "> " : "  ", sqlite3_column_int(st, 1) * 2, "", here && colour ? before() : "", text_of(st, 2), here && colour ? after() : "");
    }
    sqlite3_finalize(st);
    printf("\n");
}

/* ---- SQL ---- */

static void run(const char *sql)
{
    sqlite3_stmt *st = asked(sql);
    int n = 0;
    if (!st) return;
    while (sqlite3_step(st) == SQLITE_ROW)
        if (++n <= AT_ONCE * 2)
            for (int i = 0; i < sqlite3_column_count(st); i++) printf("%s%s", sqlite3_column_type(st, i) == SQLITE_NULL ? "NULL" : text_of(st, i), i + 1 < sqlite3_column_count(st) ? "  |  " : "\n");
    if (sqlite3_errcode(db) != SQLITE_OK && sqlite3_errcode(db) != SQLITE_DONE) printf("%s\n", sqlite3_errmsg(db));
    else printf("%d row%s\n", n, n == 1 ? "" : "s");
    sqlite3_finalize(st);
}

/* ---- all of it ---- */

/* False if somebody wants to leave. */
static bool answer(char *typed)
{
    const size_t n = strcspn(typed, "\r\n");
    char *end;
    long which;
    typed[n] = 0;
    which = strtol(typed, &end, 10);
    if (!strcmp(typed, "quit") || !strcmp(typed, "q")) return false;
    if (!typed[strspn(typed, " \t")]) {
        if (match) show_more();
    } else if (end != typed && !end[strspn(end, " \t")]) show_page((int)(which < 0 || which > 1000000 ? 0 : which));
    else if (!sqlite3_strnicmp(typed, "select ", 7) || !sqlite3_strnicmp(typed, "with ", 5)) run(typed);
    else search(typed);
    return true;
}

int main(int argc, char **argv)
{
    const char *file = NULL;
    char typed[1000] = "";
    const bool person = isatty(0);
    sqlite3_stmt *st;
    colour = isatty(1) && !getenv("NO_COLOR");
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--file") && i + 1 < argc) file = argv[++i];
        else if (!strncmp(argv[i], "--", 2)) {
            fprintf(stderr, "cullen-shelf [--file FILE] [WORDS...]\n");
            return 2;
        } else {
            const size_t n = strlen(typed);
            snprintf(typed + n, sizeof typed - n, "%s%s", n ? " " : "", argv[i]);
        }
    }
    if (file && remove(file) && !access(file, F_OK)) {
        fprintf(stderr, "%s can't be made anew\n", file);
        return 1;
    }
    if (sqlite3_open(file ? file : ":memory:", &db) != SQLITE_OK || !shelf_make(db, "main", shelf_text(), false)) {
        if (sqlite3_errcode(db) != SQLITE_OK) fprintf(stderr, "%s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        return 1;
    }
    if (typed[0]) answer(typed);
    else {
        st = asked("SELECT count(*), count(DISTINCT who), sum(lines) FROM shelf");
        if (sqlite3_step(st) == SQLITE_ROW)
            printf("On the shelf are %d poems and essays by %d writers, with %d lines.%s%s\n\n", sqlite3_column_int(st, 0), sqlite3_column_int(st, 1), sqlite3_column_int(st, 2),
                   file ? " It is a file as well: " : "", file ? file : "");
        sqlite3_finalize(st);
        if (person)
            printf("Type a word, or more of them:   art     thou art     \"thou art\"     NEAR(beauty truth)     sing*     sun AND sea\n"
                   "The number of a line shows all that it is from, and Enter the next lines. SELECT asks the shelf itself, and quit leaves.\n\n");
        for (;;) {
            if (person) {
                printf("> ");
                fflush(stdout);
            }
            if (!fgets(typed, sizeof typed, stdin)) break;
            if (!person) printf("> %s", typed);
            if (!answer(typed)) break;
            printf("\n");
        }
        if (person) printf("\n");
    }
    sqlite3_free(match);
    sqlite3_close(db);
    return 0;
}
