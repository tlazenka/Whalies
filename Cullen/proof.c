/*
 * The proofs, and the evening (see proof.h).
 */
#include "proof.h"

#include <stdio.h>
#include <string.h>

/* What the build makes strings of */
#include "evening_txt.h"
#include "proofs_txt.h"

/* The printer's own work is the first that is written in every line. So the log has all of the sheet, and the sheet can be made from it. */
static const char tables[] =
    "CREATE TABLE \"%w\".proof ( -- The first proof sheet. It can be changed.\n"
    "    line    INTEGER PRIMARY KEY,        -- of The Creation\n"
    "    version INTEGER NOT NULL DEFAULT 1, -- goes up by one with each change, if the statement says so\n"
    "    text    TEXT NOT NULL\n"
    ");\n"
    "CREATE TABLE \"%w\".correction ( -- The corrections of one evening, after the version of the printer.\n"
    "    id      INTEGER PRIMARY KEY, -- in order\n"
    "    reader  TEXT NOT NULL,       -- who has written it\n"
    "    line    INTEGER NOT NULL,\n"
    "    seen    INTEGER NOT NULL,    -- the version that they had read. For the printer it is 0.\n"
    "    text    TEXT NOT NULL        -- the text from then on\n"
    ");\n"
    "CREATE VIEW \"%w\".clash AS -- The conflicts: what the line was when both had read it, and what each of them has written.\n"
    "WITH numbered AS (SELECT *, row_number() OVER (PARTITION BY line ORDER BY id) AS version FROM correction)\n"
    "SELECT mine.id, mine.line, was.text AS was, mine.text AS mine, yours.text AS yours\n"
    "FROM numbered AS mine\n"
    "JOIN numbered AS was ON was.line = mine.line AND was.version = mine.seen\n"
    "JOIN numbered AS yours ON yours.line = mine.line AND yours.version = mine.version - 1\n"
    "WHERE mine.seen < mine.version - 1;\n"
    "CREATE TABLE \"%w\".reading ( -- The lines of which two versions are kept, with both of them.\n"
    "    title   TEXT NOT NULL,\n"
    "    line    INTEGER NOT NULL,\n"
    "    reader  TEXT NOT NULL,       -- whose it is\n"
    "    text    TEXT NOT NULL,\n"
    "    PRIMARY KEY (title, line, reader)\n"
    ");\n"
    "CREATE TABLE \"%w\".answer ( -- Which line answers which. Each pair is here once.\n"
    "    line    INTEGER NOT NULL REFERENCES line (id),\n"
    "    answers INTEGER NOT NULL REFERENCES line (id),\n"
    "    reader  TEXT NOT NULL,       -- who has recorded it first\n"
    "    PRIMARY KEY (line, answers)\n"
    ");\n";

const char *proofs_text(void) { return proofs_txt; }

/* ---- reading ---- */

/* The next line that says something, without the end of the line. False after the last. */
static bool next_line(const char **at, char *line, size_t size)
{
    while (**at) {
        const size_t n = strcspn(*at, "\n");
        const bool says = n && **at != '#';
        if (says) snprintf(line, size, "%.*s", (int)n, *at);
        *at += n + ((*at)[n] == '\n');
        if (says) return true;
    }
    return false;
}

bool next_misprint(const char **at, misprint *it)
{
    char line[200];
    if (!next_line(at, line, sizeof line)) return false;
    if (!strncmp(line, "= ", 2)) {
        it->sheet++;
        it->line = 0;
        snprintf(it->title, sizeof it->title, "%.*s", (int)sizeof it->title - 1, line + 2);
        return true;
    }
    return sscanf(line, "%d %59s > %59s", &it->line, it->right, it->wrong) == 3;
}

typedef struct {
    char reader[40], from[60], to[60];             /* `from` is "" if nothing is changed */
    int line, seen;
} step;

static bool next_step(const char **at, step *it)
{
    char line[200];
    size_t n;
    memset(it, 0, sizeof *it);
    if (!next_line(at, line, sizeof line) || sscanf(line, "%39[^:]: %d, %d, %59[^>]> %59[^\n]", it->reader, &it->line, &it->seen, it->from, it->to) < 3) return false;
    for (n = strlen(it->from); n && it->from[n - 1] == ' '; n--) it->from[n - 1] = 0;
    return true;
}

/* ---- making ---- */

static bool run(sqlite3 *db, const char *sql, const char *schema)
{
    char *it = sqlite3_mprintf(sql, schema, schema, schema, schema, schema);
    const bool good = it && sqlite3_exec(db, it, NULL, NULL, NULL) == SQLITE_OK;
    sqlite3_free(it);
    return good;
}

static sqlite3_stmt *prepared(sqlite3 *db, const char *sql, const char *schema)
{
    char *it = sqlite3_mprintf(sql, schema, schema);
    sqlite3_stmt *st = NULL;
    if (it) sqlite3_prepare_v2(db, it, -1, &st, NULL);
    sqlite3_free(it);
    return st;
}

static bool done(sqlite3 *db, sqlite3_stmt *st)
{
    const bool good = sqlite3_step(st) == SQLITE_DONE && sqlite3_changes(db) == 1;
    sqlite3_reset(st);
    return good;
}

/* The printer sets the poem, and has a few words wrong. If it isn't on this shelf, he has nothing to do. */
static bool set_first(sqlite3 *db, const char *schema, bool *there)
{
    const char *at = proofs_text();
    misprint it = {0, 0, "", "", ""};
    sqlite3_stmt *sets, *slips = prepared(db, "UPDATE \"%w\".correction SET text = replace(text, ?2, ?3) WHERE line = ?1 AND instr(text, ?2)", schema);
    bool good = slips && next_misprint(&at, &it);
    sets = prepared(db, "INSERT INTO \"%w\".correction (reader, line, seen, text) SELECT 'The printer', n, 0, text FROM \"%w\".line AS line WHERE title = ?1 ORDER BY n", schema);
    good = good && sets && sqlite3_bind_text(sets, 1, it.title, -1, SQLITE_STATIC) == SQLITE_OK && sqlite3_step(sets) == SQLITE_DONE;
    *there = good && sqlite3_changes(db) > 0;
    while (*there && good && next_misprint(&at, &it) && it.sheet == 1) {
        sqlite3_bind_int(slips, 1, it.line);
        sqlite3_bind_text(slips, 2, it.right, -1, SQLITE_STATIC);
        sqlite3_bind_text(slips, 3, it.wrong, -1, SQLITE_STATIC);
        good = done(db, slips);
    }
    sqlite3_finalize(sets);
    sqlite3_finalize(slips);
    return good && run(db, "INSERT INTO \"%w\".proof (line, text) SELECT line, text FROM \"%w\".correction", schema);
}

/* Each writes in the version that they have before them. In a part of it three corrections are missing, so that may be an earlier one. All
 * the ways in which two can meet are left there. */
static bool spend_evening(sqlite3 *db, const char *schema, bool part)
{
    static const char writes[] =
        "INSERT INTO \"%w\".correction (reader, line, seen, text) SELECT ?1, ?2, version, CASE WHEN ?4 = '' THEN text ELSE replace(text, ?4, ?5) END "
        "FROM (SELECT text, row_number() OVER (ORDER BY id) AS version FROM \"%w\".correction WHERE line = ?2) WHERE version <= ?3 ORDER BY version DESC LIMIT 1";
    const char *at = evening_txt;
    sqlite3_stmt *st = prepared(db, writes, schema);
    step it;
    bool good = st != NULL;
    for (int i = 0; good && next_step(&at, &it); i++) {
        if (part && i % 9 == 2) continue;
        sqlite3_bind_text(st, 1, it.reader, -1, SQLITE_STATIC);
        sqlite3_bind_int(st, 2, it.line);
        sqlite3_bind_int(st, 3, it.seen);
        sqlite3_bind_text(st, 4, it.from, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 5, it.to, -1, SQLITE_STATIC);
        good = done(db, st);
    }
    sqlite3_finalize(st);
    return good;
}

bool proof_make(sqlite3 *db, const char *schema, bool part)
{
    bool there = false;
    return run(db, tables, schema) && set_first(db, schema, &there) && (!there || spend_evening(db, schema, part));
}
