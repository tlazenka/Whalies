/*
 * Countee Cullen in Ada's app (see cullen.h).
 */
#include "cullen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sqlite3.h>

#include "local.h"
#include "proof.h"
#include "shelf.h"
#include "visits.h"

/* What the build makes strings of */
#include "copper_json.h"
#include "countee_cullen_png.h"
#include "cullen_notes_json.h"
#include "cullen_schema.h"
#include "cullen_visits_txt.h"
#include "deep_river_mid.h"
#include "tanner_angels_jpg.h"

/* What is done at his desk is logged as it is at hers, so his document is hers with what is different (RFC 7396). And there have been
 * others at his shelf already. If they can't be put into the log, he does without them. */
static bool describe(eventlog *log)
{
    const char *const changes[] = {cullen_schema};
    sqlite3 *db = eventlog_sqlite(log);
    char *all = ask_text(db, "SELECT json_patch(shipped, ?1) FROM ui WHERE id = 'adalove'", 1, changes);
    const bool good = all && eventlog_describe(log, "cullen", all) && eventlog_describe(log, "copper", copper_json);
    free(all);
    if (good && !visits_there(db) && shelf_beside(db, shelf_text(), false)) {
        visits_add(db, "cullen", cullen_visits_txt, false);
        shelf_away(db);
    }
    return good;
}

/* The searches in the log, as a table: there they are JSON. Whoever hasn't said who they are is the one who sits here now. MATCH takes no
 * NULL, so for an index nothing is "". */
static const store_table search = {"search", "The searches, and their readers.", "id  session  tick  reader  words  asked  found"};
static const char see_searches[] =
    "CREATE TEMP VIEW IF NOT EXISTS search AS -- The searches, and their readers.\n"
    "SELECT id, session, tick,\n"
    "    coalesce((SELECT json_extract(came.properties, '$.reader') FROM analytics AS came\n"
    "              WHERE came.game = 'cullen' AND came.event = 'reader_came' AND came.session = analytics.session), 'you') AS reader,\n"
    "    json_extract(properties, '$.words') AS words,\n"
    "    coalesce(json_extract(properties, '$.asked'), '\"\"') AS asked,\n"
    "    json_extract(properties, '$.found') AS found\n"
    "FROM analytics WHERE game = 'cullen' AND event = 'searched'";

/* The other log has something of everything, made up at random. What is done at a shelf hangs together, so there the same readers come. */
static bool bring_visits(sqlite3 *db)
{
    return sqlite3_exec(db, "DELETE FROM main.analytics WHERE event IN ('searched', 'page_opened', 'book_taken', 'reader_came')", NULL, NULL, NULL) == SQLITE_OK
           && visits_add(db, "cullen", cullen_visits_txt, true);
}

static int bring(sqlite3 *db, bool part, store_table tables[STORE])
{
    if (!shelf_beside(db, shelf_text(), part) || (part && !bring_visits(db)) || sqlite3_exec(db, see_searches, NULL, NULL, NULL) != SQLITE_OK) return 0;
    for (int i = 0; tables && i < SHELF_TABLES; i++) {
        snprintf(tables[i].name, sizeof tables[i].name, "%s", shelf_tables[i].name);
        snprintf(tables[i].says, sizeof tables[i].says, "%s", shelf_tables[i].says);
        snprintf(tables[i].columns, sizeof tables[i].columns, "%s", shelf_tables[i].columns);
    }
    if (tables) tables[SHELF_TABLES] = search;
    return SHELF_TABLES + 1;
}

static void take_away(sqlite3 *db)
{
    sqlite3_exec(db, "DROP VIEW IF EXISTS temp.search", NULL, NULL, NULL);
    shelf_away(db);
}

/* The sheets of the reading room, by their number: the text is on the shelf, and what the printer has made of it is in proofs.txt. */
static bool sets(sqlite3 *shelf, int which, room_text *t)
{
    const char *at = proofs_text();
    misprint it = {0, 0, "", "", ""};
    sqlite3_stmt *st = NULL;
    memset(t, 0, sizeof *t);
    while (next_misprint(&at, &it)) {
        if (it.line == 0) {
            t->sheets = it.sheet;
            if (it.sheet == which + 1) snprintf(t->title, sizeof t->title, "%s", it.title);
        }
    }
    if (!t->title[0] || sqlite3_prepare_v2(shelf, "SELECT text, part, indent, who FROM line WHERE title = ?1 ORDER BY n", -1, &st, NULL) != SQLITE_OK) return false;
    sqlite3_bind_text(st, 1, t->title, -1, SQLITE_STATIC);
    while (sqlite3_step(st) == SQLITE_ROW) {
        void *more = realloc(t->lines, (size_t)(t->n + 1) * sizeof *t->lines);
        if (!more) abort();
        t->lines = more;
        t->lines[t->n].book = copy_of((const char *)sqlite3_column_text(st, 0));
        t->lines[t->n].printer = copy_of(t->lines[t->n].book);
        t->lines[t->n].part = sqlite3_column_int(st, 1);
        t->lines[t->n++].indent = sqlite3_column_int(st, 2);
        snprintf(t->who, sizeof t->who, "%s", (const char *)sqlite3_column_text(st, 3));
    }
    sqlite3_finalize(st);
    at = proofs_text();
    memset(&it, 0, sizeof it);
    while (next_misprint(&at, &it)) {
        char **line, *with, *place;
        if (it.sheet != which + 1 || it.line < 1 || it.line > t->n) continue;
        line = &t->lines[it.line - 1].printer;
        if (!(place = strstr(*line, it.right))) continue;
        with = malloc(strlen(*line) + strlen(it.wrong) + 1);
        if (!with) abort();
        sprintf(with, "%.*s%s%s", (int)(place - *line), *line, it.wrong, place + strlen(it.right));
        free(*line);
        *line = with;
    }
    return t->n > 0;
}

/* The sheet can be written on, and so can what is said about lines. The shelf stays as it is. */
static const char *const writes[] = {"proof", "reading", "answer", NULL};

/* What they are in Postgres: postgres.sql */
static const word_index indexes[] = {
    {"word", "simple", {"text", "who", "title"}, 1, {0, NULL}, NULL},
    {"stem", "english", {"text", "who", "title"}, 1, {TEXT_POSTGRES_ENGLISH}, NULL},
    {"page", "simple", {"title", "text", "who"}, 2, {0, NULL}, NULL},
    {"melody", "simple", {"steps", "names", "tune", "voice"}, 2, {0, NULL}, "here"},
    {"entry", NULL, {NULL}, 0, {TEXT_POSTGRES_ENTRY}, NULL},
    {NULL, NULL, {NULL}, 0, {0, NULL}, NULL}
};

/* His music, and hers, so that one can ask what they have in common. The melody is always in the first voice here, in whichever of the two
 * the right hand has it in the print: see deep-river.ly. */
static const tune deep_river = {"Deep River", "Coleridge-Taylor", 1905, deep_river_mid, deep_river_mid_size,
                                {{0, 0, "right hand", false}, {0, 1, "second voice", true}, {1, 0, "left hand", true}}};
static const tune *const tunes[] = {&deep_river, &ada_nocturne, NULL};

/* The picture on his desktop, with all of the canvas */
static const desk_picture angels = {
    .title = "Angels Appearing before the Shepherds", .by = "Henry Ossawa Tanner", .when = "c. 1910",
    .jpeg = tanner_angels_jpg, .size = (int)tanner_angels_jpg_size, .part = {0, 0, 2400, 1924},
    .name = "Tanner"
};

const colleague countee_cullen = {
    .teaches = {.game = "cullen", .notes = cullen_notes_json, .brings = bring, .writes = writes, .takes_away = take_away, .match = shelf_match, .indexes = indexes, .room = "reading-room.sqlite", .sets = sets, .name = "Countee", .tunes = tunes},
    .describe = describe,
    .name = {TEXT_DESK_CULLEN},
    .notes_say = {TEXT_ICON_CULLEN_NOTES_SAYS},
    .engine_says = {TEXT_ICON_CULLEN_ENGINE_SAYS},
    .shelf = {TEXT_ICON_SHELF},
    .shelf_says = {TEXT_ICON_SHELF_SAYS},
    .room = {TEXT_ICON_ROOM},
    .room_says = {TEXT_ICON_ROOM_SAYS},
    .called = "Countee Cullen",
    .said = {"Yet do I marvel at this curious thing:\nTo make a poet black, and bid him sing!", "Yet Do I Marvel, 1925"},
    .photo = countee_cullen_png,
    .photo_size = (int)countee_cullen_png_size,
    .photo_by = "Carl Van Vechten, 1941",
    .picture = &angels,
    .book = "Symbols of Trans\u00adformation"
};
