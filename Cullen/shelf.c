/*
 * Countee Cullen's shelf (see shelf.h).
 */
#include "shelf.h"

#include <stdio.h>
#include <string.h>

#include <sqlite3.h>

#include "proof.h"

const shelf_table shelf_tables[SHELF_TABLES] = {
    {"word",     "The index of all words, by lines.",  "text  who  title"},
    {"shelf",    "A row for each poem and each essay.",    "who  title  year  kind  book  note  lines"},
    {"line",     "All lines. In prose, sentences.",    "id  who  title  part  n  indent  text"},
    {"book",     "The books, and their editions.",         "title  who  year  printed  text"},
    {"page",     "Like word, but by whole texts.",         "title  text  who"},
    {"stem",     "Like word, but without endings.",    "text  who  title"},
    {"entry",    "The entries of the index.",            "term  doc  col  offset"},
    {"printing", "The printings of Heritage.",      "id  year  who  book  title"},
    {"change",   "The changes to its lines.",       "id  printing  line  place  text"},
    {"proof",    "A proof sheet, to be corrected.", "line  version  text"},
    {"correction", "The corrections of one evening.", "id  reader  line  seen  text"},
    {"clash",    "The conflicts between them.",     "id  line  was  mine  yours"},
    {"reading",  "Lines with two versions.", "title  line  reader  text"},
    {"answer",   "Which line answers which.",              "line  answers  reader"}
};

/* %w is the name of the database. Whoever asks for the tables gets them in this order. An index may be there before the table that it
 * takes its text from, as `word` and `stem` do: they don't keep it a second time. */
static const char tables[] =
    "CREATE VIRTUAL TABLE \"%w\".word USING fts5 (text, who UNINDEXED, title UNINDEXED, content = 'line', content_rowid = 'id', "
    "tokenize = 'unicode61 remove_diacritics 2');\n"
    "CREATE TABLE \"%w\".shelf ( -- A row for each poem and each essay.\n"
    "    who     TEXT NOT NULL,\n"
    "    title   TEXT NOT NULL,\n"
    "    year    INTEGER,          -- of the book. NULL if the text is in none.\n"
    "    kind    TEXT NOT NULL CHECK (kind IN ('poem', 'prose')),\n"
    "    book    TEXT NOT NULL REFERENCES book (title),\n"
    "    note    TEXT,             -- what is printed below the title\n"
    "    lines   INTEGER NOT NULL,\n"
    "    PRIMARY KEY (who, title)\n"
    ");\n"
    "CREATE TABLE \"%w\".line ( -- All lines. In prose a line is a sentence.\n"
    "    id      INTEGER PRIMARY KEY,\n"
    "    who     TEXT NOT NULL,\n"
    "    title   TEXT NOT NULL,\n"
    "    part    INTEGER NOT NULL, -- the stanza, or the paragraph\n"
    "    n       INTEGER NOT NULL, -- the number of the line in the text\n"
    "    indent  INTEGER NOT NULL, -- how far the line is set in\n"
    "    text    TEXT NOT NULL,\n"
    "    UNIQUE (who, title, n)\n"
    ");\n"
    "CREATE TABLE \"%w\".book ( -- The books, and the edition that each text is from.\n"
    "    title   TEXT NOT NULL PRIMARY KEY,\n"
    "    who     TEXT NOT NULL,    -- the author, or the editor\n"
    "    year    INTEGER,\n"
    "    printed TEXT NOT NULL,    -- the publisher, and the place\n"
    "    text    TEXT NOT NULL     -- the source of this copy\n"
    ");\n"
    "CREATE VIRTUAL TABLE \"%w\".page USING fts5 (title, text, who UNINDEXED, tokenize = 'unicode61 remove_diacritics 2');\n"
    "CREATE VIRTUAL TABLE \"%w\".stem USING fts5 (text, who UNINDEXED, title UNINDEXED, content = 'line', content_rowid = 'id', "
    "tokenize = 'porter unicode61 remove_diacritics 2');\n"
    "CREATE VIRTUAL TABLE \"%w\".entry USING fts5vocab (word, instance);\n";

/* When all of the lines are there. In running text a stroke is where a line of verse ends, and two are where a stanza does. */
static const char indexes[] =
    "INSERT INTO \"%w\".word (word) VALUES ('rebuild');\n"
    "INSERT INTO \"%w\".stem (stem) VALUES ('rebuild');\n"
    "INSERT INTO \"%w\".page (rowid, title, text, who)\n"
    "SELECT shelf.rowid, shelf.title, (SELECT group_concat(CASE n WHEN 1 THEN '' ELSE CASE WHEN kind = 'prose' THEN ' ' WHEN part > before THEN ' // ' ELSE ' / ' END END || text, '')\n"
    "  FROM (SELECT n, part, text, lag(part) OVER (ORDER BY n) AS before FROM \"%w\".line AS line WHERE line.who = shelf.who AND line.title = shelf.title ORDER BY n)), shelf.who\n"
    "FROM \"%w\".shelf AS shelf;\n";

/* "Heritage" is there twice: as Locke has printed it, and as Cullen has. Each of them did so again later, with the text that he had before,
 * so in 1927 nothing has changed. When that was is from Whit Frazier Peterson, "Whose Heritage?", Public Humanities, 2026.
 *
 * `same` says which lines of the one are which of the other: from this line of Locke's and that one of Cullen's on so many, and whether they
 * stand somewhere else. That is read off the two texts, and all the rest is made from them here. A line that is only in Cullen's gets a
 * number after the 102 of the first printing. The places leave room for it: it has the next one after the line before it. */
static const char printings[] =
    "CREATE TABLE \"%w\".printing ( -- The printings of the poem Heritage.\n"
    "    id      INTEGER PRIMARY KEY, -- in order\n"
    "    year    INTEGER NOT NULL,\n"
    "    who     TEXT NOT NULL,       -- whose version it is\n"
    "    book    TEXT NOT NULL,       -- the book, or the magazine\n"
    "    title   TEXT NOT NULL        -- its title on this shelf\n"
    ");\n"
    "CREATE TABLE \"%w\".change ( -- The lines that were changed or moved in each printing.\n"
    "    id       INTEGER PRIMARY KEY,\n"
    "    printing INTEGER NOT NULL REFERENCES printing (id),\n"
    "    line     INTEGER NOT NULL,   -- A line keeps its number, wherever it is and whatever its text is.\n"
    "    place    INTEGER,            -- its place from then on. The first ones are a hundred apart.\n"
    "    text     TEXT                -- its text from then on. Both are NULL if the line was removed.\n"
    ");\n"
    "INSERT INTO \"%w\".printing VALUES\n"
    "    (1, 1925, 'Locke',  'Survey Graphic, in March',   'Heritage (as Locke printed it)'),\n"
    "    (2, 1925, 'Cullen', 'Color, in autumn',           'Heritage'),\n"
    "    (3, 1925, 'Locke',  'The New Negro, in December', 'Heritage (as Locke printed it)'),\n"
    "    (4, 1927, 'Locke',  'Four Negro Poets',           'Heritage (as Locke printed it)'),\n"
    "    (5, 1947, 'Cullen', 'On These I Stand',           'Heritage');\n"
    "INSERT INTO \"%w\".change (printing, line, place, text)\n"
    "WITH same (one, other, n, moved) AS (VALUES (1, 1, 10, 0), (38, 11, 16, 1), (11, 31, 15, 0), (54, 64, 9, 0), (63, 79, 6, 0),\n"
    "                                            (75, 85, 4, 1), (71, 89, 4, 0), (79, 93, 24, 0), (26, 117, 12, 1)),\n"
    "  one AS (SELECT n AS line, n * 100 AS place, text FROM \"%w\".line WHERE title = 'Heritage (as Locke printed it)'),\n"
    "  there AS (SELECT line.n, one + line.n - other AS line, moved = 0 AS stays, text\n"
    "    FROM \"%w\".line AS line LEFT JOIN same ON line.n >= other AND line.n < other + same.n WHERE title = 'Heritage'),\n"
    "  other AS (SELECT coalesce(line, 102 + row_number() OVER (PARTITION BY line IS NULL ORDER BY n)) AS line,\n"
    "    max(CASE WHEN stays THEN line * 100 END) OVER (ORDER BY n) + n - max(CASE WHEN stays THEN n END) OVER (ORDER BY n) AS place, text FROM there),\n"
    "  both AS (SELECT line, one.place AS place_1, one.text AS text_1, other.place AS place_2, other.text AS text_2 FROM one LEFT JOIN other USING (line)\n"
    "    UNION ALL SELECT line, NULL, NULL, place, text FROM other WHERE line > 102),\n"
    "  differs AS (SELECT * FROM both WHERE place_1 IS NOT place_2 OR text_1 IS NOT text_2)\n"
    "SELECT printing, line, place, text FROM (\n"
    "  SELECT 1 AS printing, line, place, text, place AS stands FROM one\n"
    "  UNION ALL SELECT id, line, place_2, text_2, coalesce(place_2, place_1) FROM differs, (SELECT 2 AS id UNION ALL SELECT 5)\n"
    "  UNION ALL SELECT 3, line, place_1, text_1, coalesce(place_1, place_2) FROM differs)\n"
    "ORDER BY printing, stands;\n";

/* ---- reading ---- */

typedef struct { const char *s; int n; } slice;

static bool begins(slice l, const char *with)
{
    const int n = (int)strlen(with);
    return l.n >= n && !strncmp(l.s, with, (size_t)n);
}

static slice from(slice l, int n) { return (slice){l.s + n, l.n - n}; }

/* In a library Countee Cullen is "Cullen, Countee", and Cullen for short. */
static slice short_name(slice who)
{
    for (int i = 0; i < who.n; i++)
        if (who.s[i] == ',') who.n = i;
    return who;
}

/* What belongs to a book, or to something in it */
typedef struct {
    slice title, who, year, printed, text;
    char note[800];
    bool prose;
    int part, lines;
} heading;

typedef struct {
    sqlite3_stmt *book, *piece, *line;
    bool some, good;                               /* some: not all of them, but only a part */
    int pieces;
    heading in, now;                               /* the book, and what has been begun in it */
} reading;

static void bind(sqlite3_stmt *st, int i, slice s)
{
    if (s.s) sqlite3_bind_text(st, i, s.s, s.n, SQLITE_STATIC);
    else sqlite3_bind_null(st, i);
}

static void bind_year(sqlite3_stmt *st, int i, slice year)
{
    int n = 0;
    for (int k = 0; k < year.n; k++) n = n * 10 + (year.s[k] - '0');
    if (n) sqlite3_bind_int(st, i, n);
    else sqlite3_bind_null(st, i);
}

static void add(reading *r, sqlite3_stmt *st)
{
    r->good = sqlite3_step(st) == SQLITE_DONE && r->good;
    sqlite3_reset(st);
}

/* Both versions of "Heritage" stay, as the changes are made from them, and what the printer has set. Some of what is made of these is left
 * out instead. */
static bool left_out(const reading *r)
{
    return r->some && r->pieces % 3 == 2 && !begins(r->now.title, "Heritage") && !begins(r->now.title, "The Creation");
}

static void add_piece(reading *r)
{
    const heading *h = &r->now;
    if (h->title.s && !left_out(r)) {
        bind(r->piece, 1, short_name(h->who));
        bind(r->piece, 2, h->title);
        bind_year(r->piece, 3, h->year);
        sqlite3_bind_text(r->piece, 4, h->prose ? "prose" : "poem", -1, SQLITE_STATIC);
        bind(r->piece, 5, r->in.title);
        if (h->note[0]) sqlite3_bind_text(r->piece, 6, h->note, -1, SQLITE_STATIC);
        else sqlite3_bind_null(r->piece, 6);
        sqlite3_bind_int(r->piece, 7, h->lines);
        add(r, r->piece);
    }
    r->pieces += h->title.s != NULL;
    memset(&r->now, 0, sizeof r->now);
}

static void add_line(reading *r, slice l)
{
    int in = 0;
    while (l.n && *l.s == ' ') {
        l = from(l, 1);
        in++;
    }
    r->now.lines++;
    if (left_out(r)) return;
    bind(r->line, 1, short_name(r->now.who));
    bind(r->line, 2, r->now.title);
    sqlite3_bind_int(r->line, 3, r->now.part);
    sqlite3_bind_int(r->line, 4, r->now.lines);
    sqlite3_bind_int(r->line, 5, in / 2);
    bind(r->line, 6, l);
    add(r, r->line);
}

static void read_heading(heading *h, slice l)
{
    const size_t n = strlen(h->note);
    if (begins(l, "who: ")) h->who = from(l, 5);
    else if (begins(l, "year: ")) h->year = from(l, 6);
    else if (begins(l, "printed: ")) h->printed = from(l, 9);
    else if (begins(l, "text: ")) h->text = from(l, 6);
    else if (begins(l, "note: ")) snprintf(h->note + n, sizeof h->note - n, "%s%.*s", n ? "\n" : "", l.n - 6, l.s + 6);
    else if (begins(l, "prose")) h->prose = true;
}

static void read_all(reading *r, const char *texts)
{
    bool heads = false, empty = true;                              /* whether what comes is still about it, and not of it */
    for (const char *s = texts; *s;) {
        const slice l = {s, (int)strcspn(s, "\n")};
        const char *next = s + l.n + (s[l.n] == '\n');
        if (begins(l, "= ")) {
            add_piece(r);
            memset(&r->in, 0, sizeof r->in);
            r->in.title = from(l, 2);
            heads = true;
        } else if (begins(l, "== ")) {
            add_piece(r);
            r->now.title = from(l, 3);
            r->now.who = r->in.who;
            r->now.year = r->in.year;
            heads = true;
        } else if (!l.n) {
            /* The book is known when its own lines are over. */
            if (heads && !r->now.title.s && r->in.title.s) {
                bind(r->book, 1, r->in.title);
                bind(r->book, 2, short_name(r->in.who));
                bind_year(r->book, 3, r->in.year);
                bind(r->book, 4, r->in.printed);
                bind(r->book, 5, r->in.text);
                add(r, r->book);
            }
            heads = false;
        } else if (heads) read_heading(r->now.title.s ? &r->now : &r->in, l);
        else if (r->now.title.s && !(begins(l, "game ") && !strncmp(next, "= ", 2))) {      /* the name of the next file is before it */
            r->now.part += empty;
            add_line(r, l);
        }
        empty = !l.n;
        s = next;
    }
    add_piece(r);
}

/* ---- making ---- */

/* A statement with the name of the database in up to seven places */
static char *with_name(const char *sql, const char *schema)
{
    return sqlite3_mprintf(sql, schema, schema, schema, schema, schema, schema, schema);
}

static bool run(sqlite3 *db, const char *sql, const char *schema)
{
    char *it = with_name(sql, schema);
    const bool good = it && sqlite3_exec(db, it, NULL, NULL, NULL) == SQLITE_OK;
    sqlite3_free(it);
    return good;
}

static sqlite3_stmt *prepared(sqlite3 *db, const char *sql, const char *schema)
{
    char *it = with_name(sql, schema);
    sqlite3_stmt *st = NULL;
    if (it) sqlite3_prepare_v2(db, it, -1, &st, NULL);
    sqlite3_free(it);
    return st;
}

bool shelf_make(sqlite3 *db, const char *schema, const char *texts, bool part)
{
    reading r;
    memset(&r, 0, sizeof r);
    if (sqlite3_exec(db, "BEGIN", NULL, NULL, NULL) != SQLITE_OK) return false;
    r.good = run(db, tables, schema);
    if (r.good) {
        r.some = part;
        r.book = prepared(db, "INSERT INTO \"%w\".book VALUES (?, ?, ?, ?, ?)", schema);
        r.piece = prepared(db, "INSERT INTO \"%w\".shelf VALUES (?, ?, ?, ?, ?, ?, ?)", schema);
        r.line = prepared(db, "INSERT INTO \"%w\".line (who, title, part, n, indent, text) VALUES (?, ?, ?, ?, ?, ?)", schema);
        r.good = r.book && r.piece && r.line;
        if (r.good) read_all(&r, texts);
        sqlite3_finalize(r.book);
        sqlite3_finalize(r.piece);
        sqlite3_finalize(r.line);
        r.good = r.good && run(db, indexes, schema) && run(db, printings, schema)
                 && (!part || run(db, "DELETE FROM \"%w\".change WHERE line %% 7 = 0", schema)) && proof_make(db, schema, part);
    }
    if (r.good && sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) == SQLITE_OK) return true;
    {
        /* The reason would be gone after another statement, so it is asked for once more. */
        char *why = sqlite3_mprintf("%s", sqlite3_errmsg(db));
        sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
        fprintf(stderr, "The shelf can't be opened: %s\n", why ? why : "there is not enough memory");
        sqlite3_free(why);
    }
    return false;
}

bool shelf_beside(sqlite3 *db, const char *texts, bool part)
{
    sqlite3_stmt *st = NULL;
    bool there = false;
    if (sqlite3_prepare_v2(db, "SELECT count(*) FROM pragma_database_list WHERE name = 'shelf'", -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW)
        there = sqlite3_column_int(st, 0) != 0;
    sqlite3_finalize(st);
    if (there) return true;
    if (sqlite3_exec(db, "ATTACH ':memory:' AS shelf", NULL, NULL, NULL) != SQLITE_OK) return false;
    if (shelf_make(db, "shelf", texts, part)) return true;
    shelf_away(db);
    return false;
}

void shelf_away(sqlite3 *db) { sqlite3_exec(db, "DETACH shelf", NULL, NULL, NULL); }

/* ---- looking for something ---- */

static bool takes(sqlite3 *db, const char *match)
{
    sqlite3_stmt *st = NULL;
    int status = SQLITE_ERROR;
    if (sqlite3_prepare_v2(db, "SELECT 1 FROM word WHERE word MATCH ?1 LIMIT 1", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, match, -1, SQLITE_STATIC);
        status = sqlite3_step(st);
    }
    sqlite3_finalize(st);
    return status == SQLITE_ROW || status == SQLITE_DONE;
}

char *shelf_match(sqlite3 *db, const char *typed)
{
    char *match = NULL;
    const char *s = typed;
    bool words = false;
    for (; *s && !words; s++) words = (*s & 0x80) || (*s >= '0' && *s <= '9') || (*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z');
    if (!words) return NULL;
    if (takes(db, typed)) return sqlite3_mprintf("%s", typed);
    /* Each word is put in quotes, and what quotes there are go. */
    for (s = typed; *s;) {
        const size_t space = strspn(s, " \t\"*()+^:"), n = strcspn(s + space, " \t\"*()+^:");
        s += space;
        if (!n) break;
        {
            char *more = match ? sqlite3_mprintf("%s \"%.*s\"", match, (int)n, s) : sqlite3_mprintf("\"%.*s\"", (int)n, s);
            sqlite3_free(match);
            match = more;
        }
        s += n;
    }
    if (match && takes(db, match)) return match;
    sqlite3_free(match);
    return NULL;
}
