/*
 * What a game has put into the log (see store.h).
 */
#include "store.h"

#include <stdio.h>

#define BROUGHT_ONLY "FROM main.sqlite_master AS brought WHERE type IN ('table', 'view') AND name NOT LIKE 'sqlite%' " \
                     "AND name NOT IN ('ui', 'game', 'kind', 'session', 'analytics', 'story', 'field', 'misfit') "
#define BROUGHT BROUGHT_ONLY "ORDER BY rowid"

int store_load(sqlite3 *db, store_table tables[STORE])
{
#define ABOUT "SELECT name, CASE WHEN instr(sql, '--') THEN trim(substr(sql, instr(sql, '--') + 2, instr(substr(sql, instr(sql, '--')), char(10)) - 3)) ELSE '' END, " \
              "  (SELECT group_concat(name, '  ') FROM (SELECT name FROM pragma_table_info(brought.name) ORDER BY cid)) "
    /* In the file, and then those that are worked out and say what they are */
    static const char *const sql[] = {ABOUT BROUGHT, ABOUT "FROM temp.sqlite_master AS brought WHERE sql LIKE 'CREATE VIRTUAL TABLE%--%' ORDER BY rowid"};
#undef ABOUT
    int n = 0;
    for (int i = 0; i < 2; i++) {
        sqlite3_stmt *st = NULL;
        if (sqlite3_prepare_v2(db, sql[i], -1, &st, NULL) == SQLITE_OK)
            for (; n < STORE && sqlite3_step(st) == SQLITE_ROW; n++) {
                snprintf(tables[n].name, sizeof tables->name, "%s", (const char *)sqlite3_column_text(st, 0));
                snprintf(tables[n].says, sizeof tables->says, "%s", (const char *)sqlite3_column_text(st, 1));
                snprintf(tables[n].columns, sizeof tables->columns, "%s", (const char *)sqlite3_column_text(st, 2));
            }
        sqlite3_finalize(st);
    }
    return n;
}

static bool copy_rows(sqlite3 *from, sqlite3 *to, const char *select, const char *insert)
{
    sqlite3_stmt *row = NULL, *add = NULL;
    bool good = sqlite3_prepare_v2(from, select, -1, &row, NULL) == SQLITE_OK && sqlite3_prepare_v2(to, insert, -1, &add, NULL) == SQLITE_OK;
    while (good && sqlite3_step(row) == SQLITE_ROW) {
        for (int i = 0; i < sqlite3_column_count(row); i++) sqlite3_bind_value(add, i + 1, sqlite3_column_value(row, i));
        good = sqlite3_step(add) == SQLITE_DONE;
        sqlite3_reset(add);
    }
    sqlite3_finalize(row);
    sqlite3_finalize(add);
    return good;
}

bool store_copy(sqlite3 *from, sqlite3 *to)
{
    static const char sql[] =
        "SELECT sql, printf('SELECT * FROM main.\"%w\"', name), (SELECT printf('INSERT INTO \"%w\" VALUES (%s)', brought.name, group_concat('?')) "
        "  FROM pragma_table_info(brought.name)), type = 'table' " BROUGHT;
    sqlite3_stmt *st = NULL;
    /* A row can be about a session of the log that it is from, and there it isn't. */
    bool good = sqlite3_prepare_v2(from, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_exec(to, "PRAGMA foreign_keys = OFF; BEGIN", NULL, NULL, NULL) == SQLITE_OK;
    while (good && sqlite3_step(st) == SQLITE_ROW)
        good = sqlite3_exec(to, (const char *)sqlite3_column_text(st, 0), NULL, NULL, NULL) == SQLITE_OK
               && (!sqlite3_column_int(st, 3) || copy_rows(from, to, (const char *)sqlite3_column_text(st, 1), (const char *)sqlite3_column_text(st, 2)));
    sqlite3_finalize(st);
    return sqlite3_exec(to, good ? "COMMIT" : "ROLLBACK", NULL, NULL, NULL) == SQLITE_OK && good;
}

bool store_vary(sqlite3 *db)
{
    /* Every column is taken from another row, and a number is a little smaller as well, in each row by more, so that none is there twice. */
    static const char sql[] =
        "SELECT CASE (SELECT group_concat(type) FROM pragma_table_info(brought.name) WHERE pk) WHEN 'TEXT' THEN "
        "  printf('WITH it AS MATERIALIZED (SELECT row_number() OVER () - 1 AS place, * FROM \"%w\"), many (n) AS (SELECT count(*) FROM it) "
        "INSERT INTO \"%w\" SELECT %s FROM it, many', brought.name, brought.name, "
        "  (SELECT group_concat(CASE WHEN pk THEN printf('''Another '' || it.\"%w\"', name) "
        "     ELSE printf('(SELECT \"%w\" FROM it AS b WHERE b.place = (it.place + %d) %% many.n)%s', name, cid, "
        "       CASE WHEN type IN ('INTEGER', 'REAL') THEN ' - it.place * 2 - 4' ELSE '' END) END, ', ') "
        "   FROM (SELECT * FROM pragma_table_info(brought.name) ORDER BY cid))) "
        "WHEN 'INTEGER' THEN (SELECT printf('DELETE FROM \"%w\" WHERE \"%w\" > (SELECT max(\"%w\") * 4 / 5 FROM \"%w\")', brought.name, name, name, "
        "  brought.name) FROM pragma_table_info(brought.name) WHERE pk) END AS vary " BROUGHT_ONLY "AND vary IS NOT NULL";
    sqlite3_stmt *st = NULL;
    bool good = sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK;
    char *each[STORE];
    int n = 0;
    while (good && n < STORE && sqlite3_step(st) == SQLITE_ROW) each[n++] = sqlite3_mprintf("%s", sqlite3_column_text(st, 0));
    sqlite3_finalize(st);
    for (int i = 0; i < n; i++) {
        good = good && each[i] && sqlite3_exec(db, each[i], NULL, NULL, NULL) == SQLITE_OK;
        sqlite3_free(each[i]);
    }
    return good;
}
