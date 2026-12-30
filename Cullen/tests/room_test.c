/*
 * The reading room: two who write in the same file, and then many, each in a program of its own.
 */
#define _POSIX_C_SOURCE 200809L                    /* fork() and nanosleep() */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "ada.h"
#include "cullen.h"
#include "proof.h"
#include "shelf.h"

static int checks, failed;

static void check(bool good, const char *what, int line)
{
    checks++;
    if (good) return;
    failed++;
    printf("room_test.c:%d: %s\n", line, what);
}
#define CHECK(what) check((what), #what, __LINE__)

static char path[400];
static sqlite3 *shelf;
static double now;

static void nobody_was_here(void)
{
    static const char *const ends[] = {"", "-wal", "-shm"};
    for (int i = 0; i < 3; i++) {
        char file[420];
        snprintf(file, sizeof file, "%s%s", path, ends[i]);
        remove(file);
    }
}

static bool enter(room *r, const char *name) { return room_enter(r, path, shelf, countee_cullen.teaches.sets, name); }

/* So long that both have seen what the other one has done */
static void both_look(room *a, room *b)
{
    now += 0.2;
    room_look(a, now);
    if (b) room_look(b, now);
}

static bool says(const room *r, int line, const char *what) { return !strcmp(r->lines[line - 1].text, what); }

/* ---- the rule ---- */

static bool in(const char *line, settled s, const char *mine, const char *yours)
{
    return s == SETTLED_BOTH ? !strcmp(line, mine) || !strcmp(line, yours) : !strcmp(line, s == SETTLED_MINE ? mine : yours);
}

/* What Idris has proved of settle(), for every way in which three lines can be the same or not */
static void test_rule(void)
{
    static const char *const any[] = {"a", "b", "c"};
    int both = 0;
    for (int i = 0; i < 27; i++) {
        const char *was = any[i % 3], *mine = any[i / 3 % 3], *yours = any[i / 9];
        const settled s = settle(was, mine, yours), t = settle(was, yours, mine);
        if (strcmp(mine, was)) CHECK(in(mine, s, mine, yours));
        if (strcmp(yours, was)) CHECK(in(yours, s, mine, yours));
        /* It doesn't matter who was first. */
        CHECK((s == SETTLED_BOTH) == (t == SETTLED_BOTH));
        if (s != SETTLED_BOTH) CHECK(!strcmp(s == SETTLED_MINE ? mine : yours, t == SETTLED_MINE ? yours : mine));
        both += s == SETTLED_BOTH;
    }
    CHECK(both == 6);                              /* three that are all different */
}

/* ---- the sheets ---- */

static void test_sheets(void)
{
    const char *at = proofs_text();
    misprint it = {0, 0, "", "", ""};
    room_text t;
    int sheets = 0, wrong = 0, lines = 0, last = 0;
    CHECK(!countee_cullen.teaches.sets(shelf, -1, &t));
    for (int i = 0; countee_cullen.teaches.sets(shelf, i, &t); i++) {
        sheets++;
        CHECK(t.sheets == 8 && t.who[0] && t.n > 3);
        for (int k = 0; k < t.n; k++) wrong += strcmp(t.lines[k].book, t.lines[k].printer) != 0;
        room_text_free(&t);
    }
    while (next_misprint(&at, &it)) {
        lines += it.line && it.sheet * 1000 + it.line != last;
        last = it.sheet * 1000 + it.line;
    }
    CHECK(sheets == 8);
    CHECK(wrong == lines && lines > 40);
}

/* ---- two of them ---- */

static void test_two(void)
{
    static const char as_set[] = "And spit the air with their wins.", right[] = "And split the air with their wings.";
    room a, b;
    room_came came;
    nobody_was_here();
    CHECK(enter(&a, ""));
    CHECK(enter(&b, ""));
    both_look(&a, &b);
    CHECK(a.chair == 0 && b.chair == 1 && a.chairs[1].taken && b.chairs[0].taken && !a.chairs[2].taken);
    CHECK(!strcmp(a.text.title, "The Creation") && !strcmp(a.text.who, "Johnson"));
    CHECK(a.left == 12 && says(&a, 59, as_set) && a.lines[58].version == 1 && !a.lines[58].by[0]);
    CHECK(!strcmp(a.text.lines[58].book, right));

    /* Where somebody is can be seen, and what they have written. */
    room_go(&a, 8);
    both_look(&a, &b);
    CHECK(b.chairs[0].line == 8);
    CHECK(room_write(&a, 8, 1, a.text.lines[7].printer, "Down in a cypress swamp.") == ROOM_WRITTEN);
    CHECK(a.lines[7].version == 2 && a.left == 11);
    CHECK(says(&b, 8, "Down in a cypress swap."));
    both_look(&b, NULL);
    CHECK(says(&b, 8, "Down in a cypress swamp.") && b.lines[7].version == 2 && !strcmp(b.lines[7].by, "Reader 1") && b.left == 11);
    CHECK(b.last.line == 8 && !strcmp(b.last.by, "Reader 1") && !a.last.line);

    /* Both write the same. It is there once. */
    CHECK(room_write(&b, 2, 1, b.lines[1].text, b.text.lines[1].book) == ROOM_WRITTEN);
    CHECK(room_write(&a, 2, 1, a.text.lines[1].printer, a.text.lines[1].book) == ROOM_SAME);
    CHECK(a.lines[1].version == 2 && !strcmp(a.lines[1].by, "Reader 2"));

    /* One has changed nothing, so it is the other one's. */
    CHECK(room_write(&b, 19, 1, b.text.lines[18].printer, b.text.lines[18].book) == ROOM_WRITTEN);
    CHECK(room_write(&a, 19, 1, a.text.lines[18].printer, a.text.lines[18].printer) == ROOM_THEIRS);
    CHECK(says(&a, 19, a.text.lines[18].book));

    /* Both have changed it, and not in the same way. Nothing is written, and it can be seen what there is. */
    CHECK(room_write(&b, 59, 1, as_set, "And spit the air with their wings.") == ROOM_WRITTEN);
    CHECK(room_write(&a, 59, 1, as_set, "And split the air with their wins.") == ROOM_BOTH);
    CHECK(a.clash.line == 59 && a.clash.version == 2 && !strcmp(a.clash.by, "Reader 2"));
    CHECK(!strcmp(a.clash.was, as_set) && !strcmp(a.clash.mine, "And split the air with their wins.") && !strcmp(a.clash.yours, "And spit the air with their wings."));
    CHECK(says(&a, 59, "And spit the air with their wings.") && a.lines[58].version == 2);
    CHECK(room_settle(&a, SETTLED_YOURS) == ROOM_THEIRS && !a.clash.line && a.lines[58].version == 2);
    CHECK(room_settle(&a, SETTLED_YOURS) == ROOM_NO);
    /* Whoever has seen both can write both. */
    CHECK(room_write(&a, 59, 2, a.lines[58].text, right) == ROOM_WRITTEN && a.lines[58].version == 3);

    /* Mine over theirs, now that I have seen it; and if somebody else is there again meanwhile, it is a question again. */
    CHECK(room_write(&b, 87, 1, b.text.lines[86].printer, "one") == ROOM_WRITTEN);
    CHECK(room_write(&a, 87, 1, a.text.lines[86].printer, "two") == ROOM_BOTH);
    CHECK(room_write(&b, 87, 2, "one", "three") == ROOM_WRITTEN);
    CHECK(room_settle(&a, SETTLED_MINE) == ROOM_BOTH && a.clash.version == 3 && !strcmp(a.clash.was, "one") && !strcmp(a.clash.yours, "three"));
    CHECK(room_settle(&a, SETTLED_MINE) == ROOM_WRITTEN && says(&a, 87, "two") && a.lines[86].version == 4);

    /* Both stay, and it says whose they are. A line counts as right if one of them is. */
    both_look(&a, &b);
    {
        const int left = b.left;
        CHECK(room_write(&b, 4, 1, b.text.lines[3].printer, "I'll make me a whirl.") == ROOM_WRITTEN);
        CHECK(room_write(&a, 4, 1, a.text.lines[3].printer, a.text.lines[3].book) == ROOM_BOTH);
        CHECK(room_settle(&a, SETTLED_BOTH) == ROOM_BOTH && !a.clash.line);
        both_look(&a, &b);
        CHECK(says(&b, 4, "I'll make me a whirl.") && b.lines[3].beside && !strcmp(b.lines[3].beside, b.text.lines[3].book) && !strcmp(b.lines[3].beside_by, "Reader 1"));
        CHECK(b.left == left - 1 && a.left == b.left);
    }

    /* What was seen and changed back again is as good as never changed. */
    CHECK(room_write(&b, 36, 1, b.text.lines[35].printer, "one") == ROOM_WRITTEN);
    CHECK(room_write(&b, 36, 2, "one", b.text.lines[35].printer) == ROOM_WRITTEN);
    CHECK(room_write(&a, 36, 1, a.text.lines[35].printer, a.text.lines[35].book) == ROOM_WRITTEN && a.lines[35].version == 4);

    CHECK(room_write(&a, 0, 1, "", "x") == ROOM_NO && room_write(&a, a.text.n + 1, 1, "", "x") == ROOM_NO);
    CHECK(!room_next(&a));                         /* There are still some left. */

    /* Then they are all right, and the next one comes, and only once although both want it. */
    for (int i = 0; i < a.text.n; i++) {
        both_look(&a, &b);
        if (strcmp(a.lines[i].text, a.text.lines[i].book)) {
            came = room_write(&a, i + 1, a.lines[i].version, a.lines[i].text, a.text.lines[i].book);
            CHECK(came == ROOM_WRITTEN);
        }
    }
    both_look(&a, &b);
    CHECK(!a.left && !b.left);
    room_go(&b, 5);
    CHECK(room_next(&a) && a.sheet == 2 && !strcmp(a.text.title, "The Tiger") && a.left == 7);
    CHECK(room_next(&b) && b.sheet == 2 && b.left == 7 && b.line == 0);
    CHECK(ask_number(a.db, "SELECT count(*) FROM sheet", 0) == 2 && ask_number(a.db, "SELECT count(*) FROM proof WHERE sheet = 2", 0) == a.text.n);
    /* Every version but the printer's is in `correction`, and whoever wrote it had seen the one before. */
    CHECK(ask_number(a.db, "SELECT sum(version - 1) FROM proof", 0) == ask_number(a.db, "SELECT count(*) FROM correction", -1));
    CHECK(ask_number(a.db, "SELECT count(*) FROM (SELECT seen, row_number() OVER (PARTITION BY sheet, line ORDER BY id) AS n FROM correction) WHERE seen <> n", -1) == 0);

    /* After the last sheet the first comes again. */
    for (int i = 3; i <= 9; i++) {
        for (int k = 0; k < a.text.n; k++)
            if (strcmp(a.lines[k].text, a.text.lines[k].book)) CHECK(room_write(&a, k + 1, 1, a.lines[k].text, a.text.lines[k].book) == ROOM_WRITTEN);
        CHECK(room_next(&a) && a.sheet == i);
    }
    CHECK(!strcmp(a.text.title, "The Creation") && a.left == 12);

    /* What was there is still there for whoever comes later. */
    room_leave(&b);
    both_look(&a, NULL);
    CHECK(!a.chairs[1].taken);
    room_leave(&a);
    CHECK(enter(&a, "") && a.sheet == 9 && a.chair == 0);
    room_leave(&a);
}

/* ---- chairs ---- */

static void test_chairs(void)
{
    room rooms[ROOM_CHAIRS + 1], *last = &rooms[ROOM_CHAIRS];
    nobody_was_here();
    for (int i = 0; i <= ROOM_CHAIRS; i++) CHECK(enter(&rooms[i], ""));
    CHECK(rooms[5].chair == 5 && last->chair == -1);
    /* Whoever has none can stand there, and write all the same. */
    CHECK(room_write(last, 8, 1, last->text.lines[7].printer, last->text.lines[7].book) == ROOM_WRITTEN && !strcmp(last->lines[7].by, "Another reader"));
    room_leave(&rooms[2]);
    now += 3;
    room_look(last, now);
    CHECK(last->chair == 2 && !strcmp(last->chairs[2].name, "Reader 3"));
    /* A window that is gone without a word loses its chair after a while. If it only slept, it takes another one. */
    CHECK(sqlite3_exec(rooms[0].db, "UPDATE chair SET until = 0 WHERE id = 2", NULL, NULL, NULL) == SQLITE_OK);
    CHECK(enter(&rooms[2], "Countee") && rooms[2].chair == 1);
    room_look(&rooms[0], now);
    CHECK(rooms[0].chairs[1].taken && !strcmp(rooms[0].chairs[1].name, "Countee"));
    room_look(&rooms[1], now);
    CHECK(rooms[1].chair == -1);
    room_leave(&rooms[2]);
    now += 3;
    room_look(&rooms[1], now);
    CHECK(rooms[1].chair == 1 && !strcmp(rooms[1].chairs[1].name, "Reader 2"));
    for (int i = 0; i <= ROOM_CHAIRS; i++) room_leave(&rooms[i]);

    /* A room that is in no file is for one. */
    CHECK(room_enter(last, NULL, shelf, countee_cullen.teaches.sets, "") && !last->shared && last->left == 12);
    CHECK(room_write(last, 8, 1, last->text.lines[7].printer, last->text.lines[7].book) == ROOM_WRITTEN);
    room_leave(last);
    CHECK(!room_enter(last, "/no/such/folder/room.sqlite", shelf, countee_cullen.teaches.sets, "") && !last->db);
    room_leave(last);
}

/* ---- he reads along ---- */

static void test_guest(void)
{
    room a;
    guest g;
    int both = 0, written = 0;
    nobody_was_here();
    CHECK(enter(&a, ""));
    CHECK(guest_sits(&g, &a, path, "Countee"));
    both_look(&a, NULL);
    CHECK(a.chairs[1].taken && !strcmp(a.chairs[1].name, "Countee"));
    /* I sit before line 59, and he comes to look at it. While I write the one word, he puts the other one right. */
    room_go(&a, 59);
    for (int i = 0; i < 60 * 30 && a.lines[58].version == 1; i++) {
        now += 1.0 / 60;
        guest_reads(&g, now);
        room_look(&a, now);
        if (a.chairs[1].line == 59) both = 1;
    }
    CHECK(both && says(&a, 59, "And spit the air with their wings.") && !strcmp(a.lines[58].by, "Countee"));
    CHECK(room_write(&a, 59, 1, a.text.lines[58].printer, "And split the air with their wins.") == ROOM_BOTH && !strcmp(a.clash.by, "Countee"));
    CHECK(room_settle(&a, SETTLED_MINE) == ROOM_WRITTEN);
    /* If he is too late himself, he leaves it as it is. */
    for (int i = 0; i < 60 * 30 && g.line != 59; i++) {
        now += 1.0 / 60;
        guest_reads(&g, now);
        room_look(&a, now);
    }
    CHECK(g.line == 59 && g.seen == a.lines[58].version);
    CHECK(room_write(&a, 59, a.lines[58].version, a.lines[58].text, a.text.lines[58].book) == ROOM_WRITTEN);
    written = a.lines[58].version;
    room_go(&a, 0);
    /* Alone he would be done with it one day, but he is slow. */
    for (int i = 0; i < 60 * 60 * 5 && a.left; i++) {
        now += 1.0 / 60;
        guest_reads(&g, now);
        room_look(&a, now);
    }
    CHECK(!a.left && a.lines[58].version == written);
    CHECK(ask_number(a.db, "SELECT count(*) FROM correction WHERE reader = 'Countee'", 0) >= 11);
    guest_goes(&g);
    both_look(&a, NULL);
    CHECK(!a.chairs[1].taken && !strcmp(a.chairs[1].name, "Reader 2"));
    guest_goes(&g);
    room_leave(&a);
}

/* ---- many of them ---- */

enum { WRITERS = 4, EACH = 60, PLACES = 3 };

static void sleep_for(long microseconds)
{
    const struct timespec so_long = {0, microseconds * 1000};
    nanosleep(&so_long, NULL);
}

/* Each makes one more of the number in a line, sixty times. If one of these got lost, the sum would be less. */
static int one_of_many(int which)
{
    room r;
    unsigned random = (unsigned)which * 7919 + 17;
    double t = 0;
    int done = 0;
    if (!enter(&r, "")) return 1;
    for (int tries = 0; done < EACH && tries < 200000; tries++) {
        const int line = (int)((random = random * 1103515245u + 12345u) >> 16) % PLACES + 1, seen = r.lines[line - 1].version, was = atoi(r.lines[line - 1].text);
        char before[20], after[20];
        room_came came;
        snprintf(before, sizeof before, "%d", was);
        snprintf(after, sizeof after, "%d", was + 1);
        if (which % 2) sleep_for((long)(random >> 16 & 511));
        came = room_write(&r, line, seen, before, after);
        done += came == ROOM_WRITTEN;
        if (came == ROOM_BOTH) room_settle(&r, SETTLED_YOURS);
        if (came == ROOM_NO) sleep_for(300);
        room_look(&r, t += 0.2);
    }
    room_leave(&r);
    return done == EACH ? 0 : 1;
}

static void test_many(void)
{
    room r;
    pid_t child[WRITERS];
    nobody_was_here();
    CHECK(enter(&r, ""));
    CHECK(sqlite3_exec(r.db, "UPDATE proof SET text = '0'", NULL, NULL, NULL) == SQLITE_OK);
    room_leave(&r);                                /* before there are more programs, since a file that is open doesn't come along */
    for (int i = 0; i < WRITERS; i++) {
        fflush(stdout);
        if (!(child[i] = fork())) _exit(one_of_many(i));
    }
    for (int i = 0; i < WRITERS; i++) {
        int came = 1;
        CHECK(child[i] > 0 && waitpid(child[i], &came, 0) == child[i] && came == 0);
    }
    CHECK(enter(&r, ""));
    CHECK(ask_number(r.db, "SELECT sum(CAST(text AS INTEGER)) FROM proof WHERE line <= 3", 0) == WRITERS * EACH);
    CHECK(ask_number(r.db, "SELECT sum(version - 1) FROM proof", 0) == WRITERS * EACH);
    CHECK(ask_number(r.db, "SELECT count(*) FROM (SELECT seen, row_number() OVER (PARTITION BY sheet, line ORDER BY id) AS n FROM correction) WHERE seen <> n", -1) == 0);
    CHECK(ask_number(r.db, "SELECT count(DISTINCT reader) FROM correction", 0) >= 2);
    room_leave(&r);
}

int main(void)
{
    const char *folder = getenv("TMPDIR");
    snprintf(path, sizeof path, "%s/reading-room-test-%d.sqlite", folder && *folder ? folder : "/tmp", (int)getpid());
    if (sqlite3_open(":memory:", &shelf) != SQLITE_OK || !shelf_beside(shelf, shelf_text(), false)) {
        printf("there is no shelf\n");
        return 1;
    }
    test_rule();
    test_sheets();
    test_two();
    test_chairs();
    test_guest();
    /* The shelf is only read, and by each of them in a copy of its own. */
    test_many();
    nobody_was_here();
    sqlite3_close(shelf);
    printf("%d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
