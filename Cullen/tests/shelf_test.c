/*
 * Whether the shelf has what is in its files, and is found by its words. The texts themselves are looked at as well: nothing is lost,
 * nothing is there twice, and no page number or sign of an old printer has stayed in between.
 */
#include <stdio.h>
#include <string.h>

#include <sqlite3.h>

#include "proof.h"
#include "shelf.h"

static int failed, checked;
#define CHECK(what) (checked++, (what) ? (void)0 : (void)(failed++, printf("%s:%d: not so: %s\n", __FILE__, __LINE__, #what)))
#define IS(db, sql, n) is(db, sql, n, __LINE__)
#define SAYS(db, sql, s) says(db, sql, s, __LINE__)

static sqlite3_int64 number(sqlite3 *db, const char *sql)
{
    sqlite3_stmt *st = NULL;
    sqlite3_int64 n = -1;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW) n = sqlite3_column_int64(st, 0);
    else printf("%s: %s\n", sqlite3_errmsg(db), sql);
    sqlite3_finalize(st);
    return n;
}

static void is(sqlite3 *db, const char *sql, sqlite3_int64 n, int line)
{
    const sqlite3_int64 got = number(db, sql);
    checked++;
    if (got == n) return;
    failed++;
    printf("%s:%d: %lld, and not %lld: %s\n", __FILE__, line, (long long)got, (long long)n, sql);
}

/* All that comes back, with | between the columns and / between the rows */
static void says(sqlite3 *db, const char *sql, const char *wanted, int line)
{
    char all[2000] = "";
    sqlite3_stmt *st = NULL;
    bool first = true;
    checked++;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) snprintf(all, sizeof all, "%s", sqlite3_errmsg(db));
    while (sqlite3_step(st) == SQLITE_ROW) {
        for (int i = 0; i < sqlite3_column_count(st); i++) {
            const char *s = (const char *)sqlite3_column_text(st, i);
            const size_t n = strlen(all);
            snprintf(all + n, sizeof all - n, "%s%s", first ? "" : i ? "|" : "/", s ? s : "NULL");
            first = false;
        }
    }
    sqlite3_finalize(st);
    if (!strcmp(all, wanted)) return;
    failed++;
    printf("%s:%d: %s\n    is \"%s\"\n    and not \"%s\"\n", __FILE__, line, sql, all, wanted);
}

/* ---- a small one ---- */

/* As they are put together: the name of a file, the file, and so on */
static const char small[] =
    "\ngame first\n"
    "= A book\nwho: Weaver, Wanda\nyear: 1801\nprinted: by herself\ntext: a scrap of paper\n\n\n"
    "== One\nnote: For nobody\nnote: Written at night\n\nThe loom is silent,\n  and the shuttle, too.\n\nIt is late….\n\n\n"
    "== Two\nwho: Du Bois, W. E. B.\nyear: 1802\nprose\n\nCount\xc3\xa9""e reads.\nHe reads the loom.\n"
    "\ngame second\n"
    "= Another\nwho: Weaver, Wanda (editor)\nprinted: nowhere\ntext: from memory\n\n\n"
    "== One\nwho: Loom, Lucy\n\ngame of looms\nLooming, she looms.\n";

static void test_small(void)
{
    sqlite3 *db = NULL;
    char *match;
    CHECK(sqlite3_open(":memory:", &db) == SQLITE_OK);
    CHECK(shelf_make(db, "main", small, false));
    SAYS(db, "SELECT * FROM book", "A book|Weaver|1801|by herself|a scrap of paper/Another|Weaver|NULL|nowhere|from memory");
    SAYS(db, "SELECT * FROM shelf", "Weaver|One|1801|poem|A book|For nobody\nWritten at night|3/Du Bois|Two|1802|prose|A book|NULL|2/Loom|One|NULL|poem|Another|NULL|2");
    SAYS(db, "SELECT part, n, indent, text FROM line WHERE who = 'Weaver'", "1|1|0|The loom is silent,/1|2|1|and the shuttle, too./2|3|0|It is late….");
    /* A line may begin like the name of a file. */
    SAYS(db, "SELECT text FROM line WHERE who = 'Loom'", "game of looms/Looming, she looms.");
    SAYS(db, "SELECT text FROM page", "The loom is silent, / and the shuttle, too. // It is late…./Count\xc3\xa9""e reads. He reads the loom./game of looms / Looming, she looms.");
    SAYS(db, "SELECT who, title FROM word WHERE word MATCH 'loom' ORDER BY who", "Du Bois|Two/Weaver|One");
    SAYS(db, "SELECT who, title FROM stem WHERE stem MATCH 'loom' ORDER BY rowid", "Weaver|One/Du Bois|Two/Loom|One/Loom|One");
    SAYS(db, "SELECT text FROM word WHERE word MATCH 'countee'", "Count\xc3\xa9""e reads.");
    SAYS(db, "SELECT who, highlight(page, 1, '[', ']') FROM page WHERE page MATCH 'silent AND late'", "Weaver|The loom is [silent], / and the shuttle, too. // It is [late]….");
    IS(db, "SELECT count(*) FROM entry WHERE term = 'loom'", 2);
    /* what somebody types */
#define FINDS(typed, wanted) (match = shelf_match(db, typed), CHECK(match && !strcmp(match, wanted)), sqlite3_free(match))
    FINDS("loom", "loom");
    FINDS("loom*", "loom*");
    FINDS("\"the loom\"", "\"the loom\"");
    FINDS("loom NOT silent", "loom NOT silent");
    FINDS("isn't it late?", "\"isn't\" \"it\" \"late?\"");
    FINDS("\"the loom", "\"the\" \"loom\"");
    FINDS("AND", "\"AND\"");
    FINDS("nobody:here", "\"nobody\" \"here\"");
    CHECK(!shelf_match(db, ""));
    CHECK(!shelf_match(db, " ?! "));
    sqlite3_close(db);
}

/* ---- all of it ---- */

static void test_texts(sqlite3 *db)
{
    IS(db, "SELECT count(*) FROM book", 19);
    IS(db, "SELECT count(*) FROM book WHERE title = '' OR who = '' OR printed = '' OR text = ''", 0);
    IS(db, "SELECT count(*) FROM book WHERE title NOT IN (SELECT book FROM shelf)", 0);
    SAYS(db, "SELECT title FROM book WHERE year IS NULL", "Poems that are in none of his books");
    /* Nothing is later than what may be here: POTSLOP/PLANS.md and POTSLOP/COUNTEE-CULLEN.md say why. */
    IS(db, "SELECT count(*) FROM shelf WHERE year NOT BETWEEN 1789 AND 1928", 0);
    SAYS(db, "SELECT DISTINCT who FROM shelf ORDER BY who", "Blake/Cullen/Du Bois/Hughes/Johnson/Jung/Keats/Locke/Millay/Schuyler");
    /* All that is there is in lines, */
    IS(db, "SELECT count(*) FROM shelf WHERE lines <> (SELECT count(*) FROM line WHERE line.who = shelf.who AND line.title = shelf.title)", 0);
    IS(db, "SELECT count(*) FROM shelf WHERE lines = 0", 0);
    IS(db, "SELECT count(*) FROM line LEFT JOIN shelf USING (who, title) WHERE shelf.book IS NULL", 0);
    /* and in the lines is nothing else. */
    IS(db, "SELECT count(*) FROM line WHERE text = '' OR text GLOB ' *' OR text GLOB '* ' OR text GLOB '*  *'", 0);
    IS(db, "SELECT count(*) FROM line WHERE text GLOB '*[_*{}|<>~^#\\]*' OR instr(text, '--') OR instr(text, '\"') OR instr(text, '''') OR instr(text, '...')", 0);
    IS(db, "SELECT count(*) FROM line JOIN shelf USING (who, title) WHERE kind = 'poem' AND text GLOB '*[0-9]'", 0);
    IS(db, "SELECT count(*) FROM line WHERE indent NOT BETWEEN 0 AND 20", 0);
    /* A quote that opens stands before something, and one that closes after it. */
    IS(db, "SELECT count(*) FROM line WHERE text GLOB '*\xe2\x80\x9c' OR text GLOB '*\xe2\x80\x9c *' OR text GLOB '\xe2\x80\x9d*' OR text GLOB '* \xe2\x80\x9d*'", 0);
    /* The shapes are right: a sonnet has fourteen lines, and "Heritage" as many as the article counts. */
    IS(db, "SELECT count(*) FROM shelf WHERE (title LIKE 'Sonnet: %' OR title LIKE 'Ungrafted Tree: %') AND lines <> 14", 0);
    IS(db, "SELECT count(*) FROM shelf WHERE title LIKE 'Sonnet: %' OR title LIKE 'Ungrafted Tree: %'", 71);
    SAYS(db, "SELECT title, lines, year FROM shelf WHERE title LIKE 'Heritage%'", "Heritage|128|1925/Heritage (as Locke printed it)|102|1925");
    SAYS(db, "SELECT lines FROM shelf WHERE title IN ('Yet Do I Marvel', 'From the Dark Tower', 'The Last Sonnet', 'Bluebeard')", "14/14/14/14");
    SAYS(db, "SELECT count(*), count(DISTINCT note) FROM shelf WHERE who = 'Cullen' AND note IS NOT NULL", "15|15");
}

static void test_words(sqlite3 *db)
{
    /* The indexes say the same as the lines do. */
    CHECK(sqlite3_exec(db, "INSERT INTO shelf.word (word, rank) VALUES ('integrity-check', 1); INSERT INTO shelf.stem (stem, rank) VALUES ('integrity-check', 1);"
                           "INSERT INTO shelf.page (page) VALUES ('integrity-check')", NULL, NULL, NULL) == SQLITE_OK);
    /* From where the course begins: "art" is in "heart", and a verb as well. */
    IS(db, "SELECT count(*) FROM line WHERE text LIKE '%art%' AND id NOT IN (SELECT rowid FROM word WHERE word MATCH 'art')",
       number(db, "SELECT count(*) FROM line WHERE text LIKE '%art%'") - number(db, "SELECT count(*) FROM word WHERE word MATCH 'art'"));
    CHECK(number(db, "SELECT count(*) FROM word WHERE word MATCH 'art'") * 5 < number(db, "SELECT count(*) FROM line WHERE text LIKE '%art%'"));
    SAYS(db, "SELECT who, title, highlight(word, 0, '[', ']') FROM word WHERE word MATCH '\"copper sun\"' ORDER BY rowid",
         "Cullen|Heritage|[Copper sun] or scarlet sea,/Cullen|Heritage (as Locke printed it)|[Copper sun], a scarlet sea,");
    SAYS(db, "SELECT who, title FROM word WHERE word MATCH '\"steadfast as thou art\"'", "Keats|The Last Sonnet");
    SAYS(db, "SELECT who, title, text FROM word WHERE word MATCH 'marvel AND curious'", "Cullen|Yet Do I Marvel|Yet do I marvel at this curious thing:");
    SAYS(db, "SELECT who, title, text FROM word WHERE word MATCH 'NEAR(beauty truth, 1)' AND who = 'Keats'",
         "Keats|Ode on a Grecian Urn|\xe2\x80\x9c" "Beauty is truth, truth beauty,\xe2\x80\x9d\xe2\x80\x94that is all");
    CHECK(number(db, "SELECT count(*) FROM stem WHERE stem MATCH 'sing'") > number(db, "SELECT count(*) FROM word WHERE word MATCH 'sing'"));
    /* Every place of the index is in a line. */
    IS(db, "SELECT count(*) FROM entry WHERE doc NOT IN (SELECT id FROM line)", 0);
    /* The tables that are named are all there are, and have these columns. */
    IS(db, "SELECT count(*) FROM pragma_table_list WHERE schema = 'shelf' AND type <> 'shadow' AND name NOT LIKE 'sqlite%'", SHELF_TABLES);
    SAYS(db, "SELECT name FROM shelf.sqlite_master WHERE type = 'table' AND name NOT LIKE '%\\_%' ESCAPE '\\' ORDER BY rowid", "word/shelf/line/book/page/stem/entry/printing/change/proof/correction/reading/answer");
    for (int i = 0; i < SHELF_TABLES; i++) {
        char *sql = sqlite3_mprintf("SELECT group_concat(name, '  ') FROM (SELECT name FROM pragma_table_info(%Q) ORDER BY cid)", shelf_tables[i].name);
        SAYS(db, sql, shelf_tables[i].columns);
        sqlite3_free(sql);
    }
}

/* The letters of a line, all of them small, and nothing else */
static void only_letters(char *to, const char *s)
{
    for (; *s; s++)
        if ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z')) *to++ = (char)(*s | 32);
    *to = 0;
}

/* What the changes make of the poem, printing by printing, is what is on the shelf. */
static void test_printings(sqlite3 *db)
{
#define UNTIL(printing) "SELECT row_number() OVER (ORDER BY place) AS n, text FROM (SELECT place, text, row_number() OVER (PARTITION BY line ORDER BY id DESC) AS back " \
                        "FROM change WHERE printing <= " printing ") WHERE back = 1 AND text IS NOT NULL"
#define LINES(title) "SELECT n, text FROM line WHERE who = 'Cullen' AND title = '" title "'"
    static const char locke[] = LINES("Heritage (as Locke printed it)"), cullen[] = LINES("Heritage");
    for (int i = 1; i <= 5; i++) {
        char until[300], sql[1000];
        const bool his = i == 2 || i == 5;
        snprintf(until, sizeof until, "SELECT n, text FROM (" UNTIL("%d") ")", i);
        snprintf(sql, sizeof sql, "SELECT count(*) FROM (%s)", until);
        IS(db, sql, his ? 128 : 102);
        snprintf(sql, sizeof sql, "SELECT count(*) FROM (%s EXCEPT %s)", until, his ? cullen : locke);
        IS(db, sql, 0);
        snprintf(sql, sizeof sql, "SELECT count(*) FROM (%s EXCEPT %s)", his ? cullen : locke, until);
        IS(db, sql, 0);
    }
    SAYS(db, "SELECT who FROM printing ORDER BY id", "Locke/Cullen/Locke/Locke/Cullen");
    SAYS(db, "SELECT year FROM printing ORDER BY id", "1925/1925/1925/1927/1947");
    IS(db, "SELECT count(*) FROM printing WHERE title NOT IN (SELECT title FROM shelf WHERE who = 'Cullen')", 0);
#define WAS "SELECT id, printing, line, place, text, lag(text) OVER one AS was, lag(place) OVER one AS stood FROM change WINDOW one AS (PARTITION BY line ORDER BY id)"
    /* Every row says something that is new, and nobody has touched the poem in 1927. */
    IS(db, "SELECT count(*) FROM (" WAS ") WHERE printing > 1 AND text IS was AND place IS stood", 0);
    SAYS(db, "SELECT printing, count(*) FROM change GROUP BY printing", "1|102/2|91/3|91/5|91");
    IS(db, "SELECT count(*) FROM (" WAS ") WHERE printing = 2 AND was IS NULL", 28);
    SAYS(db, "SELECT was FROM (" WAS ") WHERE printing = 2 AND text IS NULL ORDER BY id", "Though three centuries removed/From the scenes my fathers loved.");
    IS(db, "SELECT count(*) FROM (" WAS ") WHERE printing = 2 AND was <> text", 43);
    IS(db, "SELECT count(*) FROM (" WAS ") WHERE printing = 2 AND stood <> place", 32);
    /* As many as Cullen says are another line only by a comma, a capital, or the like */
    {
        sqlite3_stmt *st = NULL;
        int n = 0;
        CHECK(sqlite3_prepare_v2(db, "SELECT was, text FROM (" WAS ") WHERE printing = 2 AND was <> text", -1, &st, NULL) == SQLITE_OK);
        while (sqlite3_step(st) == SQLITE_ROW) {
            char one[200], other[200];
            only_letters(one, (const char *)sqlite3_column_text(st, 0));
            only_letters(other, (const char *)sqlite3_column_text(st, 1));
            n += !strcmp(one, other);
        }
        sqlite3_finalize(st);
        CHECK(n == 26);
    }
    /* A line that has become another one has kept something of it: a word that is longer than those that every line has. */
    {
        sqlite3_stmt *st = NULL;
        CHECK(sqlite3_prepare_v2(db, "SELECT DISTINCT was, text FROM (" WAS ") WHERE was <> text", -1, &st, NULL) == SQLITE_OK);
        while (sqlite3_step(st) == SQLITE_ROW) {
            const char *was = (const char *)sqlite3_column_text(st, 0), *text = (const char *)sqlite3_column_text(st, 1);
            char one[200], other[200];
            bool shared = false;
            snprintf(one, sizeof one, "%s", was);
            snprintf(other, sizeof other, "%s", text);
            for (char *s = one; *s; s++) *s = (char)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s);
            for (char *s = other; *s; s++) *s = (char)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s);
            for (char *s = strtok(one, " ,.:;?!\xe2\x80\x9c\x9d\x94"); s; s = strtok(NULL, " ,.:;?!\xe2\x80\x9c\x9d\x94")) shared = shared || (strlen(s) > 3 && strstr(other, s));
            CHECK(shared);
            if (!shared) printf("  %s\n  %s\n", was, text);
        }
        sqlite3_finalize(st);
    }
}

/* ---- the proofs, and the evening ---- */

/* Whether that word is in the line once, and by itself */
static bool has_once(const char *text, const char *word)
{
    const char *at = strstr(text, word);
    const size_t n = strlen(word);
    if (!at || strstr(at + 1, word)) return false;
#define LETTER(c) (((c) | 0x20) >= 'a' && ((c) | 0x20) <= 'z')
    return !(at > text && LETTER(at[-1])) && !LETTER(at[n]);
#undef LETTER
}

/* What the printer has set wrong is there to be found, and only by reading: it has become another word, in a poem that is on the shelf. */
static void test_misprints(sqlite3 *db)
{
    const char *at = proofs_text();
    misprint it = {0, 0, "", "", ""};
    sqlite3_stmt *st = NULL;
    int all = 0, sheets = 0;
    CHECK(sqlite3_prepare_v2(db, "SELECT text, (SELECT count(*) FROM shelf WHERE title = ?1) FROM line WHERE title = ?1 AND n = ?2", -1, &st, NULL) == SQLITE_OK);
    while (next_misprint(&at, &it)) {
        const char *text;
        sqlite3_bind_text(st, 1, it.title, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(st, 2, it.line ? it.line : 1);
        CHECK(sqlite3_step(st) == SQLITE_ROW && sqlite3_column_int(st, 1) == 1);
        text = (const char *)sqlite3_column_text(st, 0);
        if (!it.line) CHECK(it.sheet == ++sheets);
        else {
            all++;
            CHECK(text && has_once(text, it.right));
            CHECK(strcmp(it.right, it.wrong));
        }
        sqlite3_reset(st);
    }
    sqlite3_finalize(st);
    CHECK(!*at && sheets == 8 && all == 58);       /* It has got to the end. */
}

static void test_evening(sqlite3 *db, bool part)
{
#define NUMBERED "(SELECT *, row_number() OVER (PARTITION BY line ORDER BY id) AS version, lag(text) OVER (PARTITION BY line ORDER BY id) AS before FROM correction)"
#define KIND "CASE WHEN mine = yours THEN 'the same' WHEN mine = was THEN 'only yours' WHEN yours = was THEN 'only mine' ELSE 'both' END"
#define ON_THE_SHELF "(SELECT text FROM line WHERE title = 'The Creation')"
    IS(db, "SELECT count(*) FROM proof", 91);
    IS(db, "SELECT count(*) FROM proof WHERE version <> 1", 0);
    SAYS(db, "SELECT line FROM proof WHERE text NOT IN " ON_THE_SHELF " ORDER BY line", "2/4/8/19/36/43/44/45/47/56/59/87");
    SAYS(db, "SELECT text FROM proof WHERE line IN (2, 8, 59)", "And He looked around and sad,/Down in a cypress swap./And spit the air with their wins.");
    /* First of all the printer has written every line. */
    IS(db, "SELECT count(*) FROM correction WHERE reader = 'The printer' AND seen = 0 AND id <= 91", 91);
    IS(db, "SELECT count(*) FROM correction WHERE seen = 0 AND id > 91", 0);
    IS(db, "SELECT count(*) FROM correction JOIN proof USING (line, text) WHERE seen = 0", 91);
    /* Nobody has seen what isn't there yet. Whoever has seen what is there has changed it. Only Whaley has not always. */
    IS(db, "SELECT count(*) FROM " NUMBERED " WHERE seen >= version", 0);
    IS(db, "SELECT count(*) FROM " NUMBERED " WHERE seen = version - 1 AND text IS before AND reader <> 'Whaley'", 0);
    IS(db, "SELECT count(*) FROM clash", part ? 5 : 7);
    IS(db, "SELECT count(*) FROM clash WHERE id NOT IN (SELECT id FROM " NUMBERED " WHERE seen < version - 1)", 0);
    SAYS(db, "SELECT " KIND " AS kind, count(*) FROM clash GROUP BY kind", part ? "both|2/only mine|1/only yours|1/the same|1" : "both|3/only mine|1/only yours|2/the same|1");
    SAYS(db, "SELECT DISTINCT reader FROM correction JOIN clash USING (id) WHERE mine = was", "Whaley");
    /* In these lines a misprint is there again that somebody had put right. On the other shelf there is one that nobody has seen. */
    SAYS(db, "SELECT line FROM (SELECT *, row_number() OVER (PARTITION BY line ORDER BY id DESC) AS back FROM correction) WHERE back = 1 AND text NOT IN " ON_THE_SHELF " ORDER BY line",
         part ? "4/36/43/45/87" : "4/43/45/87");
    IS(db, "SELECT count(*) FROM (SELECT line FROM " NUMBERED " WHERE version > 1 AND text IN " ON_THE_SHELF " INTERSECT SELECT line FROM (SELECT *, row_number() OVER (PARTITION BY line "
           "ORDER BY id DESC) AS back FROM correction) WHERE back = 1 AND text NOT IN " ON_THE_SHELF ")", part ? 3 : 4);
    IS(db, "SELECT count(*) FROM reading", 0);
    IS(db, "SELECT count(*) FROM answer", 0);
}

int main(void)
{
    sqlite3 *db = NULL, *other = NULL;
    test_small();
    /* It is beside a log that is open, and nothing of it gets there. */
    CHECK(sqlite3_open(":memory:", &db) == SQLITE_OK);
    CHECK(sqlite3_exec(db, "CREATE TABLE log (event TEXT)", NULL, NULL, NULL) == SQLITE_OK);
    CHECK(shelf_beside(db, shelf_text(), false));
    CHECK(shelf_beside(db, shelf_text(), false));
    IS(db, "SELECT count(*) FROM main.sqlite_master", 1);
    test_texts(db);
    test_words(db);
    test_printings(db);
    test_misprints(db);
    test_evening(db, false);
    /* The other shelf has two thirds of it, and not all of the changes. */
    CHECK(sqlite3_open(":memory:", &other) == SQLITE_OK);
    CHECK(shelf_beside(other, shelf_text(), true));
    IS(other, "SELECT count(*) * 3 BETWEEN 940 AND 960 FROM shelf", 1);
    IS(other, "SELECT count(*) FROM shelf WHERE title LIKE 'Heritage%'", 2);
    CHECK(number(other, "SELECT count(*) FROM change") < number(db, "SELECT count(*) FROM change"));
    CHECK(number(other, "SELECT count(*) FROM change WHERE line = 37") == 4);
    test_evening(other, true);
    sqlite3_close(other);
    sqlite3_close(db);
    /* And one that can't be made isn't there. */
    CHECK(sqlite3_open(":memory:", &db) == SQLITE_OK);
    CHECK(shelf_make(db, "main", small, false));
    IS(db, "SELECT count(*) FROM proof", 0);       /* The poem isn't on that one. */
    CHECK(!shelf_make(db, "main", small, false));
    CHECK(sqlite3_get_autocommit(db));
    sqlite3_close(db);
    printf("%d checks, %d failed\n", checked, failed);
    return failed != 0;
}
