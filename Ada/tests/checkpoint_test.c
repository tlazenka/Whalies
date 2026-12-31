/*
 * Checkpoints of the interface, and the repository of Fossil that they are kept in, without a window.
 *
 *     checkpoint_test                  the tests
 *     checkpoint_test FILE             makes a repository there, for fossil.py to look at
 *     checkpoint_test FILE list        writes down what is in it: a line for each checkpoint, and then its files
 *     checkpoint_test FILE show HASH   writes one content
 *     checkpoint_test FILE serve FOSSIL   has that program show it in a browser, and saves another checkpoint for each line that comes in
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L                    /* getpid(), nanosleep() and setenv() */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "ada.h"
#include "pack.h"
#include "pages.h"
#include "whaley_log.h"
#include "whaley_tables.h"

#include "adalove_schema.h"
#include "event_schema.h"
#include "notes_json.h"
#include "x_ui_schema.h"

/* A look, as the desk has it */
static const char star_json[] =
    "{\n  \"title\": \"Ada's desk\",\n  \"x-ui\": {\"version\": 1, \"kind\": \"look\", \"begins\": [\"SELECT title\", \"FROM painting\"],\n"
    "    \"theme\": { \"surface\": \"windows\", \"backdrop\": \"#FFFFFF\", \"ink\": \"#000000\", \"pattern\": \"stipple\" } }\n}\n";

static int checks, failed;
static void check(bool good, const char *what, int line)
{
    checks++;
    if (good) return;
    failed++;
    printf("checkpoint_test.c:%d: not so: %s\n", line, what);
}
#define CHECK(what) check((what), #what, __LINE__)

static char path[400];

static eventlog *open_log(void)
{
    char error[300] = "";
    eventlog *log = eventlog_open(NULL, error, sizeof error);
    if (!log) {
        printf("there is no log: %s\n", error);
        exit(1);
    }
    CHECK(eventlog_describe(log, "event", event_schema) && eventlog_describe(log, "adalove", adalove_schema) && eventlog_describe(log, "star", star_json));
    return log;
}

static bool run(sqlite3 *db, const char *sql)
{
    const bool good = sqlite3_exec(db, sql, NULL, NULL, NULL) == SQLITE_OK;
    if (!good) printf("%s: %s\n", sqlite3_errmsg(db), sql);
    return good;
}

static bool says(sqlite3 *db, const char *sql, const char *what)
{
    char *is = ask_text(db, sql, 0, NULL);
    const bool good = is && !strcmp(is, what);
    if (!good) printf("it is \"%s\": ", is ? is : "NULL");
    free(is);
    return good;
}

/* As the Builder does it */
static bool set(sqlite3 *db, const char *id, const char *where, const char *value)
{
    char *sql = sqlite3_mprintf("UPDATE ui SET document = json_set(document, %Q, %Q) WHERE id = %Q", where, value, id);
    const bool good = run(db, sql);
    sqlite3_free(sql);
    return good;
}

/* As ada_restore_checkpoint() does it */
static bool restore(checkpoints *c, int which)
{
    char *sql = sqlite3_mprintf("UPDATE ui SET document = coalesce(checkpoint(%Q, id), shipped)", c->list[which].name), name[11];
    const bool good = run(c->log, sql);
    memcpy(name, c->list[which].name, sizeof name);
    sqlite3_free(sql);
    checkpoint_goes_on(c, name);
    checkpoints_look(c, true);
    return good;
}

#define BACKDROP "$.\"x-ui\".theme.backdrop"
#define NOW "SELECT json_extract(document, '" BACKDROP "') FROM ui WHERE id = 'star'"

/* ---- names, and what is packed ---- */

static void test_pack(void)
{
    static const char *const texts[] = {"", "a", "abcabcabcabcabcabcabcabcabcabc", star_json, event_schema};
    char hex[65];
    hash_sha3("", 0, hex);
    CHECK(!strcmp(hex, "a7ffc6f8bf1ed76651c14756a061d662f580ff4de43b49fa82d80a4b80f8434a"));       /* FIPS 202 */
    hash_sha3("abc", 3, hex);
    CHECK(!strcmp(hex, "3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532"));
    hash_md5("message digest", 14, hex);
    CHECK(!strcmp(hex, "f96b697d7cb7938d525a2f31aaf161d0"));                                          /* RFC 1321 */
    for (int i = 0; i < 5; i++) {
        const size_t size = strlen(texts[i]);
        size_t n = 0;
        unsigned char *packed = pack_zlib(texts[i], size, &n);
        char *back = malloc(size + 2);
        CHECK(back && unpack_zlib(packed, n, back, size) && !memcmp(back, texts[i], size));
        CHECK(!unpack_zlib(packed, n, back, size + 1) && !unpack_zlib(packed, n - 1, back, size));
        packed[2] ^= 16;
        CHECK(!unpack_zlib(packed, n, back, size));
        free(packed);
        free(back);
    }
}

/* ---- saving, and going back ---- */

static void test_saving(void)
{
    eventlog *log = open_log();
    sqlite3 *db = eventlog_sqlite(log);
    checkpoints c;
    char *before, *after, name[11];
    int first, second, third;
    checkpoints_begin(&c, db, NULL);
    checkpoints_look(&c, false);
    CHECK(!c.n && c.base == -1 && !c.changed && c.documents == 3);

    /* The first one, before anything has been changed, is what the program has brought. */
    CHECK(checkpoint_save(&c) == 0 && c.n == 1 && c.base == 0 && !c.changed);
    CHECK(!strcmp(c.list[0].comment, "As shipped") && strlen(c.list[0].name) == 10 && c.list[0].parent == -1 && c.list[0].rail == 0);
    CHECK(checkpoint_save(&c) == 0 && c.n == 1);

    CHECK(set(db, "star", BACKDROP, "#336698"));
    CHECK(checkpoints_look(&c, true) && c.changed == 1 && c.list[0].differs == 1);
    before = ask_text(db, "SELECT document FROM ui WHERE id = 'star'", 0, NULL);
    first = checkpoint_save(&c);
    CHECK(first == 1 && c.base == 1 && !c.changed && !strcmp(c.list[1].comment, "backdrop #336698 (star)"));
    CHECK(!strcmp(c.repository.list[1].branch, "trunk") && c.list[1].rail == 0);
    CHECK(checkpoint_save(&c) == 1 && c.n == 2);   /* There is nothing to save. */

    CHECK(set(db, "star", BACKDROP, "#112233") && set(db, "star", "$.\"x-ui\".theme.pattern", "plain") && set(db, "adalove", "$.\"$defs\".help_opened.title", "Help"));
    second = checkpoint_save(&c);
    CHECK(second == 2 && !strcmp(c.list[2].comment, "help_opened.title, backdrop, pattern (adalove, star)") && c.list[1].differs == 2 && c.list[0].differs == 2);
    CHECK(run(db, "UPDATE ui SET document = json_set(document, '$.\"x-ui\".cards[0].title', 'One', '$.\"x-ui\".cards[1].title', 'Two') WHERE id = 'adalove'"));
    CHECK(checkpoint_save(&c) == 3 && !strcmp(c.list[3].comment, "cards (adalove)"));

    /* Back to the first, with all documents as they were, down to the letter */
    CHECK(restore(&c, first) && c.base == first && !c.changed && says(db, NOW, "#336698"));
    after = ask_text(db, "SELECT document FROM ui WHERE id = 'star'", 0, NULL);
    CHECK(before && after && !strcmp(before, after));
    CHECK(says(db, "SELECT group_concat(id) FROM ui WHERE document = shipped", "adalove,event"));

    /* What goes on from there is a branch of its own. */
    CHECK(set(db, "star", BACKDROP, "#FFFFFF") && set(db, "star", BACKDROP, "#445566"));
    third = checkpoint_save(&c);
    CHECK(third == 4 && c.list[4].parent == first && !strcmp(c.repository.list[4].branch, "branch-2") && c.list[4].rail == 1 && c.rails == 2);
    CHECK(set(db, "star", BACKDROP, "#445567") && checkpoint_save(&c) == 5 && !strcmp(c.repository.list[5].branch, "branch-2") && c.list[5].rail == 1);
    CHECK(restore(&c, second) && says(db, NOW, "#112233") && says(db, "SELECT title FROM kind WHERE event = 'help_opened'", "Help"));
    CHECK(restore(&c, 0) && c.base == 0 && ask_number(db, "SELECT count(*) FROM ui WHERE document <> shipped", -1) == 0);
    CHECK(checkpoint_save(&c) == 0 && c.n == 6);

    /* The log says which one it is, and otherwise the documents do. */
    CHECK(restore(&c, second));
    memcpy(name, c.list[second].name, sizeof name);
    checkpoint_goes_on(&c, "");
    CHECK(c.base == second);
    checkpoint_goes_on(&c, "0000000000");
    CHECK(c.base == second && checkpoint_find(&c, name) == second && checkpoint_find(&c, "") == -1);

    /* A name that isn't there changes nothing. */
    CHECK(sqlite3_exec(db, "UPDATE ui SET document = coalesce(checkpoint('0000000000', id), shipped)", NULL, NULL, NULL) == SQLITE_ERROR && says(db, NOW, "#112233"));
    CHECK(sqlite3_exec(db, "UPDATE ui SET document = coalesce(checkpoint('', id), shipped)", NULL, NULL, NULL) == SQLITE_ERROR && says(db, NOW, "#112233"));
    checkpoints_end(&c);
    CHECK(sqlite3_exec(db, "SELECT checkpoint('0000000000', 'star')", NULL, NULL, NULL) == SQLITE_ERROR);
    free(before);
    free(after);
    eventlog_close(log);
}

/* A new version of the program brings other documents. */
static void test_program(void)
{
    static const char other[] = "{\"title\": \"Ada's desk\", \"x-ui\": {\"kind\": \"look\", \"theme\": {\"backdrop\": \"#EEEEEE\", \"ink\": \"#000000\"}}}";
    eventlog *log = open_log();
    sqlite3 *db = eventlog_sqlite(log);
    checkpoints c;
    int changed;
    checkpoints_begin(&c, db, NULL);
    CHECK(set(db, "adalove", "$.title", "SQL"));
    changed = checkpoint_save(&c);
    CHECK(changed == 1 && !strcmp(c.list[1].comment, "title SQL (adalove)") && c.n == 2);
    CHECK(eventlog_describe(log, "star", other));
    CHECK(checkpoints_look(&c, true) && !c.changed && !c.list[1].differs);      /* Nobody has changed that one. */
    CHECK(checkpoint_save(&c) == changed && c.n == 2);
    CHECK(set(db, "adalove", "$.title", "SQL again") && checkpoint_save(&c) == 3 && c.n == 4);
    CHECK(!strcmp(c.list[2].comment, "As shipped") && c.list[2].parent == 0 && c.list[2].rail == 1 && c.list[3].parent == changed && c.list[3].rail == 0);
    CHECK(!strcmp(c.list[3].comment, "title SQL again (adalove)"));
    /* A checkpoint from before has the document of today, as it was the program's then, too. */
    CHECK(restore(&c, changed) && says(db, NOW, "#EEEEEE") && says(db, "SELECT json_extract(document, '$.title') FROM ui WHERE id = 'adalove'", "SQL"));
    CHECK(restore(&c, 0) && says(db, NOW, "#EEEEEE") && ask_number(db, "SELECT count(*) FROM ui WHERE document <> shipped", -1) == 0);
    checkpoints_end(&c);
    eventlog_close(log);
}

/* ---- a file that others have as well ---- */

static void remove_it(void) { remove(path); }

static bool put(sqlite3 *db, const char *content, size_t size, char hash[65])
{
    unsigned char head[4] = {(unsigned char)(size >> 24), (unsigned char)(size >> 16), (unsigned char)(size >> 8), (unsigned char)size}, *packed, *all;
    sqlite3_stmt *st = NULL;
    size_t n;
    bool good;
    if (!hash[0]) hash_sha3(content, size, hash);
    packed = pack_zlib(content, size, &n);
    all = malloc(n + 4);
    if (!all) return false;
    memcpy(all, head, 4);
    memcpy(all + 4, packed, n);
    good = sqlite3_prepare_v2(db, "INSERT INTO blob (rcvid, size, uuid, content) VALUES (1, ?1, ?2, ?3)", -1, &st, NULL) == SQLITE_OK;
    sqlite3_bind_int64(st, 1, (sqlite3_int64)size);
    sqlite3_bind_text(st, 2, hash, -1, SQLITE_STATIC);
    sqlite3_bind_blob(st, 3, all, (int)n + 4, SQLITE_STATIC);
    good = good && sqlite3_step(st) == SQLITE_DONE;
    sqlite3_finalize(st);
    free(packed);
    free(all);
    return good;
}

static bool artifact(sqlite3 *db, const char *cards, char hash[65])
{
    char sum[33], *all;
    bool good;
    hash_md5(cards, strlen(cards), sum);
    all = sqlite3_mprintf("%sZ %s\n", cards, sum);
    hash[0] = 0;
    good = all && put(db, all, strlen(all), hash);
    sqlite3_free(all);
    return good;
}

static void in_64(uint32_t n, char *to)
{
    static const char digits[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz~";
    char back[8];
    int k = 0;
    do back[k++] = digits[n & 63];
    while (n >>= 6);
    while (k) *to++ = back[--k];
    *to = 0;
}

/* What Fossil does with an older content: it is kept as what is different from a newer one, www/delta_format.wiki. Here that is one place. */
static char *delta(const char *from, const char *to)
{
    const size_t n = strlen(from), m = strlen(to);
    size_t head = 0, tail = 0;
    char number[6][8];
    uint32_t sum = 0;
    while (head < n && head < m && from[head] == to[head]) head++;
    while (tail < n - head && tail < m - head && from[n - 1 - tail] == to[m - 1 - tail]) tail++;
    for (size_t i = 0; i < m; i++) sum += (uint32_t)(unsigned char)to[i] << (3 - i % 4) * 8;
    in_64((uint32_t)m, number[0]);
    in_64((uint32_t)head, number[1]);
    in_64((uint32_t)(m - head - tail), number[2]);
    in_64((uint32_t)tail, number[3]);
    in_64((uint32_t)(n - tail), number[4]);
    in_64(sum, number[5]);
    return sqlite3_mprintf("%s\n%s@0,%s:%.*s%s@%s,%s;", number[0], number[1], number[2], (int)(m - head - tail), to + head, number[3], number[4], number[5]);
}

static bool become_delta(fossil *f, const char *hash, const char *of)
{
    char *to = fossil_content(f, hash, NULL), *from = fossil_content(f, of, NULL), *d = to && from ? delta(from, to) : NULL, *sql, other[65] = "0000000000000000000000000000000000000000";
    bool good = d && put(f->db, d, strlen(d), other);
    sql = sqlite3_mprintf("UPDATE blob SET content = (SELECT content FROM blob WHERE uuid = %Q) WHERE uuid = %Q; DELETE FROM blob WHERE uuid = %Q;"
                          "INSERT INTO delta (rid, srcid) SELECT a.rid, b.rid FROM blob AS a, blob AS b WHERE a.uuid = %Q AND b.uuid = %Q", other, hash, other, hash, of);
    good = good && run(f->db, sql);
    sqlite3_free(sql);
    sqlite3_free(d);
    free(to);
    free(from);
    return good;
}

/* What Fossil itself writes into it when somebody works with it there */
static void test_with_fossil(void)
{
    eventlog *log = open_log(), *second = open_log();
    sqlite3 *db = eventlog_sqlite(log);
    checkpoints c, other;
    char file[65] = "", at[65], more[65], edit[65], *cards, *text, *changed;
    remove_it();
    checkpoints_begin(&c, db, path);
    checkpoints_begin(&other, eventlog_sqlite(second), path);
    checkpoints_look(&other, true);
    CHECK(!other.repository.db);
    CHECK(set(db, "star", BACKDROP, "#336698") && checkpoint_save(&c) == 1);
    CHECK(set(db, "star", BACKDROP, "#336699") && checkpoint_save(&c) == 2);

    /* Another desk, with a log of its own, finds it, and is where nothing has been changed. */
    CHECK(checkpoints_look(&other, false) && other.n == 3 && other.base == 0 && other.list[1].differs == 1);
    CHECK(restore(&other, 1) && says(other.log, NOW, "#336698"));

    /* The contents of before are deltas of the later ones, and then of these. */
    CHECK(become_delta(&other.repository, fossil_has(&other.repository.list[0], "star.json")->hash, fossil_has(&other.repository.list[1], "star.json")->hash));
    CHECK(become_delta(&other.repository, fossil_has(&other.repository.list[1], "star.json")->hash, fossil_has(&other.repository.list[2], "star.json")->hash));
    CHECK(become_delta(&other.repository, other.repository.list[0].hash, other.repository.list[1].hash));

    /* Somebody has changed a file, and added one, and has checked that in as what is different from its baseline. */
    text = fossil_content(&c.repository, fossil_has(&c.repository.list[2], "star.json")->hash, NULL);
    changed = sqlite3_mprintf("%.*s#ABCDEF%s", (int)(strstr(text, "#336699") - text), text, strstr(text, "#336699") + 7);
    CHECK(put(other.repository.db, changed, strlen(changed), file));
    more[0] = 0;
    CHECK(put(other.repository.db, "How it is made\n", 15, more));
    cards = sqlite3_mprintf("B %s\nC a\\sfile\\sof\\smy\\sown\\\\\\n2\nD 2099-01-01T00:00:00\nF read\\sme.txt %s x\nF star.json %s\nP %s %s\nU somebody\n", c.repository.list[2].hash, more, file,
                            c.repository.list[2].hash, c.repository.list[0].hash);
    CHECK(artifact(other.repository.db, cards, at));
    sqlite3_free(cards);
    /* and has said later what it was about. A page of the wiki has a comment, too, and isn't one of these. */
    cards = sqlite3_mprintf("D 2099-01-02T00:00:00\nT +comment %s First\nU somebody\n", at);
    CHECK(artifact(other.repository.db, cards, edit));
    sqlite3_free(cards);
    cards = sqlite3_mprintf("D 2099-01-03T00:00:00\nT +comment %s Another\\scomment\nU somebody\n", at);
    CHECK(artifact(other.repository.db, cards, edit));
    sqlite3_free(cards);
    CHECK(artifact(other.repository.db, "C page\nD 2099-01-03T00:00:00\nL Notes\nU somebody\nW 3\nC x\n", edit));

    CHECK(checkpoints_look(&c, false) && c.n == 4 && !strcmp(c.list[3].comment, "Another comment") && c.list[3].parent == 2 && c.list[3].differs == 1 && c.base == 2);
    CHECK(c.repository.list[3].n == 4 && fossil_has(&c.repository.list[3], "read me.txt") && fossil_has(&c.repository.list[3], "read me.txt")->mode == 'x');
    CHECK(restore(&c, 3) && says(db, NOW, "#ABCDEF"));
    CHECK(restore(&c, 1) && says(db, NOW, "#336698") && restore(&c, 2) && says(db, NOW, "#336699") && restore(&c, 0) && ask_number(db, "SELECT count(*) FROM ui WHERE document <> shipped", -1) == 0);

    /* What goes on from it keeps the file that no document is, and is later than it, whatever the clock says. */
    CHECK(restore(&c, 3) && set(db, "star", BACKDROP, "#000001") && checkpoint_save(&c) == 4);
    CHECK(c.repository.list[4].n == 4 && fossil_has(&c.repository.list[4], "read me.txt")->mode == 'x' && strcmp(c.repository.list[4].at, "2099-01-01T00:00:00.001") > 0);
    CHECK(!strcmp(c.repository.list[4].branch, "trunk"));

    /* A file that isn't JSON any more can't be restored, and then nothing is. */
    file[0] = 0;
    CHECK(put(other.repository.db, "{\"x-ui\": ", 9, file));
    cards = sqlite3_mprintf("C broken\nD 2099-02-01T00:00:00\nF adalove.json %s\nF event.json %s\nF star.json %s\nP %s\nU somebody\n", fossil_has(&c.repository.list[0], "adalove.json")->hash,
                            fossil_has(&c.repository.list[0], "event.json")->hash, file, c.repository.list[4].hash);
    CHECK(artifact(other.repository.db, cards, at) && checkpoints_look(&c, false) && c.n == 6);
    sqlite3_free(cards);
    cards = sqlite3_mprintf("UPDATE ui SET document = coalesce(checkpoint('%.10s', id), shipped)", at);
    CHECK(sqlite3_exec(db, cards, NULL, NULL, NULL) == SQLITE_ERROR && says(db, NOW, "#000001"));
    sqlite3_free(cards);

    sqlite3_free(changed);
    free(text);
    checkpoints_end(&other);
    checkpoints_end(&c);
    eventlog_close(second);
    eventlog_close(log);
}

/* Whatever is in the file: it is another matter if it can be used, but nothing else happens. */
static void test_damage(void)
{
    static const char *const damage[] = {
        "UPDATE blob SET content = x'00'", "UPDATE blob SET content = x''", "UPDATE blob SET content = NULL", "UPDATE blob SET content = substr(content, 1, length(content) - 3)",
        "UPDATE blob SET content = x'7fffffff' || substr(content, 5)", "UPDATE blob SET content = x'00000001' || substr(content, 5)", "UPDATE blob SET size = -1",
        "UPDATE blob SET content = (SELECT content FROM blob AS other WHERE other.rid = 5)", "INSERT INTO delta SELECT rid, rid FROM blob", "INSERT INTO delta SELECT rid, 1 FROM blob WHERE rid > 1",
        "INSERT INTO delta SELECT rid, 99 FROM blob", "DELETE FROM blob WHERE rid % 2", "UPDATE blob SET uuid = '0123456789012345678901234567890123456789' || rid", "DROP TABLE delta",
        "UPDATE blob SET content = 'text'", "UPDATE blob SET content = randomblob(300)"};
    for (size_t i = 0; i < sizeof damage / sizeof *damage; i++) {
        eventlog *log = open_log();
        sqlite3 *db = eventlog_sqlite(log), *file = NULL;
        checkpoints c;
        remove_it();
        checkpoints_begin(&c, db, path);
        CHECK(set(db, "star", BACKDROP, "#336698") && checkpoint_save(&c) == 1 && set(db, "star", BACKDROP, "#336699") && checkpoint_save(&c) == 2);
        CHECK(sqlite3_open(path, &file) == SQLITE_OK && run(file, damage[i]));
        sqlite3_close(file);
        checkpoints_look(&c, true);
        CHECK(set(db, "star", BACKDROP, "#336697"));
        checkpoint_save(&c);
        CHECK(says(db, NOW, "#336697"));
        checkpoints_end(&c);
        checkpoints_begin(&c, db, path);
        checkpoint_goes_on(&c, "0123456789");
        checkpoints_look(&c, true);
        checkpoints_end(&c);
        eventlog_close(log);
    }
    remove_it();
}

static void test_other_files(void)
{
    eventlog *log = open_log();
    sqlite3 *db = eventlog_sqlite(log), *file = NULL;
    checkpoints c;
    FILE *text = fopen(path, "w");
    CHECK(text && fputs("This is a text, and longer than what SQLite looks at first, which is a hundred bytes. So there have to be some more words here.\n", text) >= 0);
    if (text) fclose(text);
    checkpoints_begin(&c, db, path);
    checkpoints_look(&c, true);
    CHECK(!c.n && c.error[0] && checkpoint_save(&c) == -1 && strstr(c.error, "checkpoint-test"));
    checkpoints_end(&c);
    remove_it();
    CHECK(sqlite3_open(path, &file) == SQLITE_OK && run(file, "CREATE TABLE a (b)"));
    sqlite3_close(file);
    checkpoints_begin(&c, db, path);
    checkpoints_look(&c, true);
    CHECK(!c.n && strstr(c.error, "is not a repository of Fossil") && checkpoint_save(&c) == -1);
    checkpoints_end(&c);
    remove_it();
    checkpoints_begin(&c, db, "/there/is/no/such/folder/x-ui.fossil");
    checkpoints_look(&c, true);
    CHECK(!c.error[0] && checkpoint_save(&c) == -1 && !strncmp(c.error, "x-ui.fossil: ", 13));
    checkpoints_end(&c);
    eventlog_close(log);
}

/* ---- at the desk ---- */

static const teacher hers = {.game = "adalove", .notes = notes_json};

/* Whoever has no name can read the pages that Fossil makes of a repository. One from before that was so is brought up to date, and in one that
 * somebody else has made nothing changes. */
static void test_readers(void)
{
    static const char can[] = "SELECT group_concat(login || ' ' || cap, ', ') FROM (SELECT * FROM user ORDER BY login)",
                      settings[] = "SELECT group_concat(name || ' ' || value, ', ') FROM (SELECT * FROM config WHERE name IN ('robot-restrict', 'index-page') ORDER BY name)",
                      both[] = "index-page /timeline?y=ci, robot-restrict off";
    eventlog *log = open_log();
    checkpoints c;
    remove_it();
    checkpoints_begin(&c, eventlog_sqlite(log), path);
    CHECK(checkpoint_save(&c) == 0 && says(c.repository.db, can, "builder s, nobody hjorz") && says(c.repository.db, settings, both));
    fossil_for_readers(&c.repository);
    CHECK(says(c.repository.db, can, "builder s, nobody hjorz") && says(c.repository.db, settings, both));
    CHECK(run(c.repository.db, "DELETE FROM user WHERE login = 'nobody'; DELETE FROM config WHERE name IN ('robot-restrict', 'index-page')"));
    fossil_for_readers(&c.repository);
    CHECK(says(c.repository.db, can, "builder s, nobody hjorz") && says(c.repository.db, settings, both));
    CHECK(run(c.repository.db, "DELETE FROM user WHERE login = 'nobody'; DELETE FROM config WHERE name IN ('robot-restrict', 'index-page');"
                               "INSERT INTO user (login, cap) VALUES ('somebody', 's')"));
    fossil_for_readers(&c.repository);
    CHECK(says(c.repository.db, can, "builder s, somebody s") && ask_number(c.repository.db, "SELECT count(*) FROM config WHERE name IN ('robot-restrict', 'index-page')", -1) == 0);
    checkpoints_end(&c);
    eventlog_close(log);
}

static bool sit_down(ada *a, eventlog **log, const char *file)
{
    char error[300] = "";
    *log = whaley_log_open(file, error, sizeof error);
    return *log && eventlog_describe(*log, "event", event_schema) && eventlog_describe(*log, "adalove", adalove_schema) && eventlog_describe(*log, "x-ui", x_ui_schema)
           && whaley_tables(eventlog_sqlite(*log)) && eventlog_begin(*log, "adalove") && ada_open(a, *log, &hers, NULL, false);
}

static void get_up(ada *a, eventlog *log)
{
    ada_close(a);
    eventlog_close(log);
}

static void choose(ada *a, const char *surface)
{
    const attribute *t = builder_has(&a->builder, "surface");
    CHECK(t != NULL);
    if (!t) return;
    ada_choose_attribute(a, (int)(t - a->builder.attributes));
    ada_try(a, surface);
    CHECK(ada_keep(a));
    ada_tick(a, a->tick + 1, false);
}

static bool looks(const ada *a, surface as) { return look_of(&a->look, "adalove")->surface == as; }

static void test_desk(void)
{
    static ada a, other;
    eventlog *log, *second;
    char folder[] = "/tmp/checkpoint-test-XXXXXX", events[80], repository[80], more[100];
    FILE *file;
    if (!mkdtemp(folder)) {
        CHECK(!"a folder");
        return;
    }
    snprintf(events, sizeof events, "%s/events.sqlite", folder);
    snprintf(repository, sizeof repository, "%s/x-ui.fossil", folder);
    unsetenv("CHECKPOINTS");
    CHECK(sit_down(&a, &log, events) && ada_has_checkpoints(&a));
    ada_show(&a, SCREEN_BUILDER);
    file = fopen(repository, "rb");
    CHECK(!file && !a.checkpoints.n);              /* Nothing is written before somebody saves something. */
    choose(&a, "tabs");
    ada_save_checkpoint(&a);
    CHECK(a.checkpoints.n == 2 && a.checkpoints.base == 1 && a.checkpoint_says[0]);
    file = fopen(repository, "rb");
    CHECK(file != NULL);                           /* It is beside the log. */
    if (file) fclose(file);

    /* What isn't saved is saved first, and Undo goes over it like over any step. */
    choose(&a, "windows");
    ada_restore_checkpoint(&a, 0);
    CHECK(looks(&a, SURFACE_CARDS) && a.checkpoints.n == 3 && a.checkpoints.base == 0 && !a.checkpoints.changed && a.builder.done == 3);
    ada_go_back(&a, 2);
    CHECK(looks(&a, SURFACE_WINDOWS) && a.checkpoints.base == 2);
    ada_go_back(&a, 1);
    CHECK(looks(&a, SURFACE_TABS));
    ada_go_back(&a, 3);
    CHECK(looks(&a, SURFACE_CARDS) && a.checkpoints.base == 0);
    ada_go_back(&a, 2);
    ada_gone_back(&a);
    CHECK(ask_number(a.db, "SELECT count(*) FROM analytics WHERE event = 'checkpoint_restored'", 0) == 2 && a.checkpoints.base == 2);
    ada_tick(&a, a.tick + 1, false);
    CHECK(!a.checkpoints.changed);

    /* Another program with the same log goes on from there, and this one follows it. */
    CHECK(sit_down(&other, &second, events));
    ada_show(&other, SCREEN_BUILDER);
    CHECK(other.checkpoints.n == 3 && other.checkpoints.base == 2 && looks(&other, SURFACE_WINDOWS));
    ada_restore_checkpoint(&other, 1);
    CHECK(looks(&other, SURFACE_TABS) && other.checkpoints.n == 3);
    for (int i = 0; i < 61; i++) ada_tick(&a, a.tick + 1, false);
    CHECK(looks(&a, SURFACE_TABS) && a.checkpoints.base == 1 && !a.checkpoints.changed);
    /* So there is no way back over what it has done. */
    ada_go_back(&a, 1);
    CHECK(looks(&a, SURFACE_TABS) && a.builder.error[0] && a.builder.done == 2);
    get_up(&other, second);

    /* If it can't be saved, nothing is restored either. */
    choose(&a, "windows");
    CHECK(sqlite3_exec(a.checkpoints.repository.db, "PRAGMA query_only = ON", NULL, NULL, NULL) == SQLITE_OK);
    ada_restore_checkpoint(&a, 0);
    CHECK(looks(&a, SURFACE_WINDOWS) && a.builder.error[0] && !a.checkpoint_says[0] && a.checkpoints.n == 3 && a.checkpoints.base == 1);
    ada_save_checkpoint(&a);
    CHECK(a.builder.error[0] && a.checkpoints.n == 3);
    CHECK(sqlite3_exec(a.checkpoints.repository.db, "PRAGMA query_only = OFF", NULL, NULL, NULL) == SQLITE_OK);
    ada_save_checkpoint(&a);
    CHECK(!a.builder.error[0] && a.checkpoints.n == 4 && a.checkpoints.list[3].parent == 1);
    CHECK(ask_number(a.db, "SELECT count(*) FROM misfit", -1) == 0);
    get_up(&a, log);
    for (int i = 0; i < 3; i++) {
        snprintf(more, sizeof more, "%s%s", events, i ? i == 1 ? "-wal" : "-shm" : "");
        remove(more);
    }
    remove(repository);
    CHECK(rmdir(folder) == 0);
}

/* ---- for fossil.py ---- */

static int make_one(void)
{
    eventlog *log = open_log();
    sqlite3 *db = eventlog_sqlite(log);
    checkpoints c;
    remove_it();
    checkpoints_begin(&c, db, path);
    CHECK(set(db, "star", BACKDROP, "#336698") && checkpoint_save(&c) == 1);
    CHECK(set(db, "star", BACKDROP, "#112233") && set(db, "adalove", "$.title", "\xc3\x9c" "ber \"SQL\"\\ and\nmore") && checkpoint_save(&c) == 2);
    CHECK(restore(&c, 1) && set(db, "star", "$.\"x-ui\".theme.pattern", "plain") && checkpoint_save(&c) == 3);
    CHECK(restore(&c, 2) && run(db, "UPDATE ui SET document = shipped WHERE id = 'star'") && checkpoint_save(&c) == 4);
    CHECK(eventlog_describe(log, "star", "{\"x-ui\": {\"theme\": {}, \"none\": []}}") && set(db, "event", "$.title", "Events") && checkpoint_save(&c) == 6);
    checkpoints_end(&c);
    eventlog_close(log);
    return failed ? 1 : 0;
}

static int look_into(const char *what, const char *hash)
{
    fossil f;
    if (!fossil_open(&f, path, false)) {
        printf("%s\n", f.error);
        return 1;
    }
    if (!strcmp(what, "show")) {
        size_t n = 0;
        char *s = fossil_content(&f, hash, &n);
        if (s) fwrite(s, 1, n, stdout);
        free(s);
        fossil_close(&f);
        return s ? 0 : 1;
    }
    for (int i = 0; i < f.n; i++) {
        const fossil_checkin *it = &f.list[i];
        printf("%s\t%s\t%s\t%s\t%s\n", it->hash, it->at, it->branch, it->parent >= 0 ? f.list[it->parent].hash : "", it->comment);
        for (int k = 0; k < it->n; k++) printf("\t%s\t%s\n", it->files[k].name, it->files[k].hash);
    }
    fossil_close(&f);
    return 0;
}

/* Fossil shows the repository as pages, as the desk has it do that. The first line that comes from here is its port. For every line that comes in, a
 * colour, there is another checkpoint, and how many there are. It ends with the input. */
static int serve(const char *program)
{
    eventlog *log = open_log();
    sqlite3 *db = eventlog_sqlite(log);
    checkpoints c;
    pages p;
    char line[100];
    setenv("FOSSIL", program, 1);
    pages_begin(&p, NULL);
    checkpoints_begin(&c, db, path);
    checkpoints_look(&c, true);
    fossil_for_readers(&c.repository);
    if (!pages_open(&p, path)) {
        printf("it can't be started: %s\n", p.said);
        return 1;
    }
    while (!p.port && pages_look(&p)) nanosleep(&(struct timespec){0, 1000000}, NULL);
    printf("%d %s\n", p.port, p.port ? "" : p.said);
    fflush(stdout);
    while (p.port && fgets(line, sizeof line, stdin)) {
        line[strcspn(line, "\n")] = 0;
        CHECK(set(db, "star", BACKDROP, line) && checkpoint_save(&c) >= 0);
        pages_update(&p);
        printf("%d\n", c.n);
        fflush(stdout);
    }
    pages_close(&p);
    checkpoints_end(&c);
    eventlog_close(log);
    return failed ? 1 : 0;
}

int main(int argc, char **argv)
{
    const char *folder = getenv("TMPDIR");
    if (argc > 3 && !strcmp(argv[2], "serve")) {
        snprintf(path, sizeof path, "%s", argv[1]);
        return serve(argv[3]);
    }
    if (argc > 1) {
        snprintf(path, sizeof path, "%s", argv[1]);
        return argc > 2 ? look_into(argv[2], argc > 3 ? argv[3] : "") : make_one();
    }
    snprintf(path, sizeof path, "%s/checkpoint-test-%d.fossil", folder && *folder ? folder : "/tmp", (int)getpid());
    test_pack();
    test_saving();
    test_program();
    test_with_fossil();
    test_damage();
    test_other_files();
    test_readers();
    test_desk();
    remove_it();
    printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
