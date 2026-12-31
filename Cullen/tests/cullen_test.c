/*
 * What Countee Cullen teaches, without a window: that his questions have answers, that other answers are judged as they should be, that
 * what he says about his shelf is so, and that what is done at his desk is in the log.
 *
 *     cullen_test [--told]             with it, all of his questions, and what he says to the answers
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ada.h"
#include "cullen.h"
#include "shelf.h"
#include "tries.h"

#include "adalove_schema.h"
#include "event_schema.h"
#include "notes_json.h"

static int failed, checked;
#define CHECK(what) (checked++, (what) ? (void)0 : (void)(failed++, printf("%s:%d: not so: %s\n", __FILE__, __LINE__, #what)))
#define IS(db, sql, n) is(db, sql, n, __LINE__)

static void is(sqlite3 *db, const char *sql, int64_t n, int line)
{
    const int64_t got = ask_number(db, sql, -1);
    checked++;
    if (got == n) return;
    failed++;
    printf("%s:%d: %lld, and not %lld: %s\n", __FILE__, line, (long long)got, (long long)n, sql);
}

static void write_and_run(ada *a, const char *sql)
{
    editor_replace(&ada_writing(a)->text, sql);
    ada_run(a);
}

/* ---- the lessons ---- */

static void test_lessons(eventlog *log, bool told)
{
    static ada a;
    int questions = 0;
    CHECK(eventlog_begin(log, "cullen"));
    CHECK(ada_open(&a, log, &countee_cullen.teaches, NULL, false));
    CHECK(a.course.n == 14 && a.stored == SHELF_TABLES + 1 + TUNE_TABLES && a.course.made_up);
    ada_tick(&a, 1, false);
    ada_show(&a, SCREEN_NOTES);
    for (int n = 0; n < a.course.n; n++) {
        const note *it = &a.course.notes[n];
        ada_open_note(&a, n, 0);
        ada_run(&a);
        CHECK(a.notes.answer.good && a.notes.answer.rows.rows > 0);        /* his example */
        for (int q = 1; q <= it->n; q++, questions++) {
            const question *is = &it->questions[q - 1];
            answer other;
            ada_tick(&a, a.tick + 50, false);
            ada_next_card(&a);
            CHECK(a.note == n && a.card == q);
            /* If something is to be changed, that is judged by what is there afterwards. */
            CHECK(!is->scene == (strncmp(is->answer, "UPDATE", 6) && strncmp(is->answer, "INSERT", 6)));
            CHECK(!is->scene == !is->look && (is->scene || !(is->meanwhile || is->show || is->returns || is->buts)));
            /* His own answer runs on a shelf with some gaps as well, and finds something there. */
            memset(&other, 0, sizeof other);
            if (!is->scene) ask(eventlog_sqlite(a.course.made_up), a.question.answer, &other);
            CHECK(is->scene || (other.good && other.rows.all));
            if (!is->scene && (!other.good || !other.rows.all)) printf("  %s, %d has nothing on the other shelf: %s\n", it->id, q, other.error);
            answer_free(&other);
            if (!is->written) {
                write_and_run(&a, "SELECT 1 WHERE 0");
                CHECK(a.notes.answer.good && !a.right && a.says[0]);
                write_and_run(&a, a.question.hint[a.question.hints - 1]);  /* The last hint is an answer. */
                CHECK(a.right);
            }
            write_and_run(&a, a.question.answer);
            CHECK(a.right && !strpbrk(a.says, "{}"));
            if (!a.right || told) printf("%s, %d: %s\n    %s\n    %s%s\n", it->id, q, a.question.asks, a.question.answer, a.notes.answer.error, a.says);
        }
    }
    CHECK(questions == 64);
    /* What stands beside a lesson is on the shelf, word for word, and it says from where. */
    for (int n = 0; n < a.course.n; n++) {
        const note *it = &a.course.notes[n];
        char words[400];
        CHECK(it->quote && it->quote_from);
        snprintf(words, sizeof words, "%s", it->quote ? it->quote : "");
        for (char *s = strtok(words, "\n"); s; s = strtok(NULL, "\n")) {
            const char *const parameters[] = {s, it->quote_from};
            char *found = ask_text(a.db, "SELECT count(*) FROM (SELECT who || ', ' || title || coalesce(', ' || year, '') AS place FROM line JOIN shelf USING (who, title) WHERE text = ?1) "
                                         "WHERE substr(?2, -length(place)) = place", 2, parameters);
            CHECK(found && atoi(found) > 0);       /* A refrain is there more than once. */
            if (!found || !atoi(found)) printf("  %s: %s\n", it->id, s);
            free(found);
        }
    }
    CHECK(a.course.brought);
    /* After the last question comes the list. */
    ada_open_note(&a, 13, a.course.notes[13].n);
    ada_next_card(&a);
    CHECK(a.note == -1);
    ada_open_note(&a, 6, a.course.notes[6].n);
    ada_next_card(&a);
    CHECK(a.note == 7 && a.card == 0);
    IS(a.db, "SELECT count(*) FROM analytics WHERE game = 'cullen' AND event = 'question_answered' AND json_extract(properties, '$.note') LIKE 'Note %'", questions);
    IS(a.db, "SELECT count(*) FROM analytics WHERE game = 'cullen' AND event = 'note_finished'", 14);
    IS(a.db, "SELECT count(*) FROM misfit", 0);
    ada_close(&a);
    /* The next time it is still known what has been answered. */
    CHECK(ada_open(&a, log, &countee_cullen.teaches, NULL, false));
    for (int n = 0; n < 14; n++) CHECK(ada_answered(&a, n) == a.course.notes[n].n);
    ada_close(&a);
    eventlog_end(log);
}

/* His desk opens with a statement that finds its book, and nobody has asked for that yet. */
static void test_opening(eventlog *log)
{
    static ada a;
    CHECK(eventlog_begin(log, "cullen"));
    CHECK(ada_open(&a, log, &countee_cullen.teaches, NULL, false));
    CHECK(a.screen == SCREEN_ENGINE && a.begun && a.engine.answer.good && a.engine.answer.rows.all == 1 && !strcmp(a.engine.ran, a.engine.text.now.s));
    CHECK(table_column(&a.engine.answer.rows, "book") == 0 && !strcmp(table_at(&a.engine.answer.rows, 0, 0)->text, "Symbols of Transformation"));
    IS(a.db, "SELECT count(*) FROM main.analytics WHERE session = (SELECT max(id) FROM main.session) AND event <> 'screen_opened'", 0);
    ada_close(&a);
    /* The lessons were lines once. What was answered then still counts. */
    eventlog_add(log, "question_answered", "note:s question:i tries:i hints:i", "Line 3", 2, 1, 0);
    CHECK(ada_open(&a, log, &countee_cullen.teaches, NULL, false) && !strcmp(a.course.notes[2].id, "Note 3") && ada_answered(&a, 2) == 1);
    ada_close(&a);
    eventlog_end(log);
}

/* Those that are nearly it: tries.h */
static void test_answers(eventlog *log)
{
    static const struct { const char *sql, *advice; } wrong[] = {
        {"SELECT * FROM changes", "Did you mean change?"},
        {"DELETE FROM change", ""},
        {"INSERT INTO answer (line, reader) VALUES (1, 'you')", ""},
        {"INSERT INTO answer VALUES (1, 2, 'you'), (1, 2, 'you')", "ON CONFLICT DO NOTHING"},
        {"SELECT * FROM words", "Did you mean word?"},
        {"SELECT * FROM poem", "The tables are "},
        {"SELECT * " WORD_WHERE "art", "single quotes"},
        {"SELECT * " WORD_WHERE "'don''t'", "double quotes"},
        {"SELECT * " WORD_WHERE "'heart-shaped'", "\"heart-shaped\""},
        {"SELECT * " WORD_WHERE "'\"copper sun'", "isn't closed"},
        {"SELECT * " WORD_WHERE "'sun AND'", "incomplete"},
        {"SELECT * " WORD_WHERE "'*art'", "end of a word"},
        {"SELECT * FROM line WHERE text MATCH 'art'", "MATCH can only be used with an index"},
        {"DELETE FROM line", ""},
        {"UPDATE line SET text = 'Whaley was here'", ""},
        {"DROP TABLE shelf.word", ""},
    };
    static ada a;
    CHECK(eventlog_begin(log, "cullen"));
    CHECK(ada_open(&a, log, &countee_cullen.teaches, NULL, false));
    ada_show(&a, SCREEN_NOTES);
    ada_tick(&a, 700, false);
    for (size_t i = 0; i < sizeof tries / sizeof *tries; i++) {
        bool as_expected;
        ada_open_note(&a, tries[i].line - 1, tries[i].card);
        write_and_run(&a, tries[i].sql);
        as_expected = a.notes.answer.good && a.right == tries[i].right && (!tries[i].says || strstr(a.says, tries[i].says));
        CHECK(as_expected);
        if (!as_expected) printf("  Note %d, %d: %s\n  %s%s\n", tries[i].line, tries[i].card, tries[i].sql, a.notes.answer.error, a.says);
    }
    ada_show(&a, SCREEN_ENGINE);
    for (size_t i = 0; i < sizeof wrong / sizeof *wrong; i++) {
        bool as_expected;
        write_and_run(&a, wrong[i].sql);
        as_expected = !a.engine.answer.good && a.engine.answer.error[0] && strstr(a.engine.answer.advice, wrong[i].advice);
        CHECK(as_expected);
        if (!as_expected) printf("  %s\n  %s\n  %s\n", wrong[i].sql, a.engine.answer.error, a.engine.answer.advice);
    }
    IS(a.db, "SELECT count(*) FROM shelf", 474);
    IS(a.db, "SELECT count(*) FROM line WHERE text LIKE '%Whaley was here%'", 0);
    IS(a.db, "SELECT count(*) FROM misfit", 0);
    ada_close(&a);
    eventlog_end(log);
}

/* The lessons have numbers and names in them. Those that no blank is filled with are asked for here. */
static void test_what_is_said(void)
{
    static const struct { const char *sql; int64_t is; } so[] = {
        /* "Almost half of the shelf is by Keats." */
        {"SELECT 100 * sum(lines) FILTER (WHERE who = 'Keats') / sum(lines) FROM shelf", 48},
        /* "None of them has only a heart. Those with art before a comma are found as well." */
        {"SELECT count(*) > 0 FROM word WHERE word MATCH 'art' AND text LIKE '% art,%'", 1},
        /* "stem finds lines with bore, such as Blake's." */
        {"SELECT count(*) FROM stem WHERE stem MATCH 'bored' AND who = 'Blake' AND title = 'A Poison Tree' AND text LIKE '%bore an apple%'", 1},
        /* "Idris has searched for proof, and has opened a poem by Cullen with the line: Death is proof enough;" */
        {"SELECT count(*) FROM word WHERE word MATCH '\"death is proof enough\"' AND who = 'Cullen'", 1},
        /* "One of them has my fathers. In Cullen's book it is his fathers." */
        {"SELECT count(*) FROM word WHERE word MATCH '\"my fathers\"' AND title = 'Heritage'", 0},
        {"SELECT count(*) FROM word WHERE word MATCH '\"my fathers\"' AND title = 'Heritage (as Locke printed it)'", 1},
        {"SELECT count(*) > 0 FROM word WHERE word MATCH '\"his fathers\"' AND title = 'Heritage'", 1},
        /* "Whaley has twice only pressed Enter, and each time somebody's correction was gone." */
        {"SELECT count(*) FROM clash JOIN correction USING (id) WHERE reader = 'Whaley' AND mine = was AND yours IN (SELECT text FROM line WHERE title = 'The Creation')", 2},
        /* "Idris three times, Ada once, and Cullen three times." */
        {"SELECT group_concat(reader || ' ' || times, ', ') = 'Ada 1, Cullen 3, Idris 3' FROM (SELECT before AS reader, count(*) AS times FROM (SELECT *, row_number() OVER w AS version, "
         "lag(reader) OVER w AS before FROM correction WINDOW w AS (PARTITION BY line ORDER BY id)) WHERE seen < version - 1 GROUP BY before ORDER BY before)", 1},
        /* "Each of them had been correct before, on that same evening." */
        {"SELECT count(*) FROM (SELECT line, max(id) FROM correction GROUP BY line HAVING text NOT IN (SELECT text FROM line WHERE title = 'The Creation')) "
         "WHERE line NOT IN (SELECT correction.line FROM correction JOIN line ON title = 'The Creation' AND n = correction.line AND line.text = correction.text WHERE seen > 0)", 0},
        /* "And three of these are left for a reader to decide." */
        {"SELECT count(*) FROM clash WHERE mine <> yours AND mine <> was AND yours <> was", 3},
        /* "The Creation, by James Weldon Johnson" */
        {"SELECT count(*) FROM book JOIN shelf ON book = book.title WHERE shelf.title = 'The Creation' AND shelf.who = 'Johnson'", 1},
        /* "By turns for 22 years" */
        {"SELECT max(year) - min(year) FROM printing", 22},
        /* "Line 37 is the last one in Cullen's book, and in Locke's it is in the middle." */
        {"SELECT n = 128 FROM line WHERE title = 'Heritage' AND text = 'They and I are civilized.'", 1},
        {"SELECT n = 37 FROM line WHERE title = 'Heritage (as Locke printed it)' AND text = 'You and I are civilized?'", 1},
        /* "Keats is first, before everybody who has written an essay about art." */
        {"SELECT who = 'Keats' FROM word WHERE word MATCH 'art' GROUP BY who ORDER BY count(*) DESC LIMIT 1", 1},
        /* "In all but one of them it is the verb." It is there without a thou, too, and once it is no verb. */
        {"SELECT count(*) FROM word WHERE word MATCH 'art NOT thou NOT thee' AND who = 'Keats'", 5},
        {"SELECT count(*) FROM word WHERE word MATCH '\"with sure art\"' AND who = 'Keats'", 1},
        /* "One is from the Ode on a Grecian Urn. The others are by Du Bois." */
        {"SELECT count(*) FROM word WHERE word MATCH 'beauty AND truth' AND title = 'Ode on a Grecian Urn'", 1},
        {"SELECT count(*) FROM word WHERE word MATCH 'beauty AND truth' AND who NOT IN ('Keats', 'Du Bois')", 0},
        /* "That is a third of all lines with art." */
        {"SELECT round(10.0 * (SELECT count(*) FROM word('\"thou art\"')) / count(*)) FROM word('art')", 3},
        /* "In the essays of Locke, Du Bois, Hughes and Schuyler" */
        {"SELECT count(DISTINCT who) FROM word WHERE word MATCH 'art NOT \"thou art\" NOT \"art thou\"' AND who IN ('Locke', 'Du Bois', 'Hughes', 'Schuyler')", 4},
        /* "Two of them are this line. The third is from a story by Du Bois." */
        {"SELECT count(*) FROM word WHERE word MATCH 'NEAR(sun sea, 5)' AND who = 'Cullen' AND title LIKE 'Heritage%'", 2},
        {"SELECT count(*) FROM word WHERE word MATCH 'NEAR(sun sea, 5)' AND who = 'Du Bois'", 1},
        {"SELECT count(*) FROM word WHERE word MATCH 'NEAR(sun sea, 5)'", 3},
        /* "All of them are by Keats." */
        {"SELECT count(*) FROM word WHERE word MATCH 'whale*' AND who <> 'Keats'", 0},
        /* "One of them has the accent." */
        {"SELECT count(*) FROM word WHERE word MATCH 'crowned' AND text LIKE '%crown\xc3\xa8" "d%'", 1},
        {"SELECT count(*) > 0 FROM word WHERE word MATCH '\"crown''d\"'", 1},
        {"SELECT count(*) FROM word WHERE word MATCH 'crowned' AND text LIKE '%crown''d%'", 0},
        /* "In word you would have found the lines with exactly these four letters, and they are fewer." */
        {"SELECT (SELECT count(*) FROM word('sing')) < (SELECT count(*) FROM stem('sing'))", 1},
        /* "No line on this shelf has both heart and art in it." */
        {"SELECT count(*) FROM word('heart AND art')", 0},
        /* "None of them has more than fourteen lines. One is by Millay." */
        {"SELECT max(lines) FROM (SELECT lines FROM page JOIN shelf USING (who, title) WHERE page MATCH 'beauty' ORDER BY rank LIMIT 10)", 14},
        {"SELECT title LIKE '%Euclid%' AND who = 'Millay' FROM page WHERE page MATCH 'beauty' ORDER BY rank LIMIT 1", 1},
        /* "Once or twice in all of their lines" */
        {"SELECT min(lines) > 100 AND max(times) <= 2 FROM (SELECT lines, (SELECT count(*) FROM word WHERE word MATCH 'beauty' AND word.who = page.who AND word.title = page.title) "
         "AS times FROM page JOIN shelf USING (who, title) WHERE page MATCH 'beauty' ORDER BY rank DESC LIMIT 5)", 1},
        /* "Look at the last of them. The Ode to a Nightingale doesn't have the word in its lines." */
        {"SELECT title = 'Ode to a Nightingale' FROM page WHERE page MATCH 'nightingale' ORDER BY rank LIMIT 1 OFFSET 4", 1},
        {"SELECT count(*) FROM word WHERE word MATCH 'nightingale*' AND title = 'Ode to a Nightingale'", 0},
        {"SELECT title = 'Ode to a Nightingale' FROM page WHERE page MATCH 'nightingale' ORDER BY bm25(page, 10, 1) LIMIT 1", 1},
        /* "The Man-Tiger-Organ in the lines by Keats" */
        {"SELECT count(*) > 0 FROM word WHERE word MATCH '\"man tiger organ\"' AND who = 'Keats'", 1},
        /* "In 1920, with Du Bois. None of these lines is by Cullen. He has a poem called Harlem Wine, but the word is only in its title." */
        {"SELECT year = 1920 AND who = 'Du Bois' FROM word JOIN shelf USING (who, title) WHERE word MATCH 'harlem' ORDER BY year LIMIT 1", 1},
        {"SELECT count(*) FROM word WHERE word MATCH 'harlem' AND who = 'Cullen'", 0},
        {"SELECT count(*) FROM shelf WHERE who = 'Cullen' AND title = 'Harlem Wine'", 1},
        /* "The number is the same for both." */
        {"SELECT count(DISTINCT n) FROM (SELECT count(*) AS n FROM word JOIN shelf USING (who, title) WHERE word MATCH 'art' GROUP BY kind)", 1},
        /* "Cullen is first, by far." */
        {"SELECT who = 'Cullen' FROM word WHERE word MATCH 'heart' GROUP BY who ORDER BY 1000 * count(*) / (SELECT sum(lines) FROM shelf WHERE shelf.who = word.who) DESC LIMIT 1", 1},
        /* "Judas, the jungle and Keats come first." */
        {"SELECT group_concat(term, ' ') = 'judas jungle keats' FROM (SELECT term FROM entry JOIN line ON line.id = doc GROUP BY term "
         "HAVING min(who) = 'Cullen' AND max(who) = 'Cullen' ORDER BY count(*) DESC, term LIMIT 3)", 1},
        /* "With bliss, dove, faery and couch before the others" */
        {"SELECT count(*) FROM (SELECT term FROM entry JOIN line ON line.id = doc GROUP BY term HAVING count(DISTINCT who) = 2 AND min(who) = 'Cullen' AND max(who) = 'Keats' "
         "ORDER BY count(*) DESC LIMIT 4) WHERE term IN ('bliss', 'dove', 'faery', 'couch')", 4},
        /* "None of them says what a text is about, and most lines have some of them." */
        {"SELECT (SELECT count(DISTINCT doc) FROM entry WHERE term IN (SELECT term FROM entry GROUP BY term ORDER BY count(*) DESC LIMIT 10)) * 2 > count(*) FROM line", 1},
        /* "Keats himself doesn't use his name." */
        {"SELECT count(*) FROM word WHERE word MATCH 'keats' AND who = 'Keats'", 0},
    };
    sqlite3 *db = NULL;
    CHECK(sqlite3_open(":memory:", &db) == SQLITE_OK && shelf_beside(db, shelf_text(), false));
    for (size_t i = 0; i < sizeof so / sizeof *so; i++) is(db, so[i].sql, so[i].is, __LINE__);
    /* What is quoted on his desk stands on his shelf like that. */
    {
        char words[400], title[80];
        snprintf(words, sizeof words, "%s", countee_cullen.said.words);
        snprintf(title, sizeof title, "%.*s", (int)strcspn(countee_cullen.said.from, "1") - 2, countee_cullen.said.from);
        for (char *s = strtok(words, "\n"); s; s = strtok(NULL, "\n")) {
            const char *const parameters[] = {s, title};
            char *n = ask_text(db, "SELECT count(*) FROM line WHERE text = ?1 AND title = ?2 AND who = 'Cullen'", 2, parameters);
            CHECK(n && !strcmp(n, "1"));
            free(n);
        }
    }
    sqlite3_close(db);
}

/* ---- the shelf ---- */

static const char *shown_line(const reader *r) { return r->page.at > 0 && r->page.at <= r->page.n ? r->page.lines[r->page.at - 1].text : ""; }

static void seek(ada *a, const char *words)
{
    editor_replace(&a->reader.text, words);
    ada_edited(a);
    ada_search(a);
}

static bool offers(const suggestions *s, const char *what)
{
    for (int i = 0; i < s->n; i++)
        if (!strcmp(s->list[i].shown, what)) return true;
    return false;
}

static void test_shelf(eventlog *log)
{
    static ada a;
    reader *const r = &a.reader;
    CHECK(eventlog_begin(log, "cullen"));
    CHECK(ada_open(&a, log, &countee_cullen.teaches, NULL, false));
    ada_show(&a, SCREEN_SHELF);
    CHECK(r->shows == READER_BOOKS && r->rows.rows.rows == 19 && !strcmp(table_at(&r->rows.rows, 0, READER_TITLE)->text, "Color"));

    /* A book from the shelf, and a poem in it */
    CHECK(!ada_open_page(&a, 0) && r->shows == READER_BOOK && !strcmp(r->book, "Color") && r->rows.rows.all == 74);
    CHECK(strstr(r->edition, "Harper") && strstr(r->edition, "gutenberg.org"));
    CHECK(ada_open_page(&a, 0) && !strcmp(r->page.who, "Cullen") && r->page.n > 0 && r->page.at <= 1);
    IS(a.db, "SELECT count(*) FROM analytics WHERE event = 'book_taken' AND json_extract(properties, '$.book') = 'Color'", 1);

    /* What is looked for can be words, or a question for the index. */
    seek(&a, "\"copper sun\"");
    CHECK(r->shows == READER_FOUND && r->rows.rows.all == 2 && !strcmp(r->words, "\"copper sun\""));
    CHECK(strchr(table_at(&r->rows.rows, 0, READER_LINE)->text, FOUND_FROM) && strchr(table_at(&r->rows.rows, 0, READER_LINE)->text, FOUND_TO));
    CHECK(ada_open_page(&a, 0) && !strcmp(r->page.title, "Heritage") && r->page.at == 2 && !strcmp(shown_line(r), "Copper sun or scarlet sea,"));
    CHECK(r->page.note && strstr(r->page.note, "Harold Jackman"));
    seek(&a, "heart-shaped don't");                /* It isn't one that the index can read, so it is taken word by word. */
    CHECK(r->shows == READER_FOUND && r->rows.good && !r->rows.rows.all);
    seek(&a, "Whaley");
    CHECK(r->shows == READER_FOUND && !r->rows.rows.all && !ada_open_page(&a, 0));
    IS(a.db, "SELECT count(*) FROM search WHERE reader = 'you'", 3);
    IS(a.db, "SELECT found FROM search WHERE reader = 'you' ORDER BY id LIMIT 1", 2);
    seek(&a, "?!");                                /* no word at all */
    CHECK(r->shows == READER_FOUND && !r->rows.rows.all);
    /* What the index was asked is in the log, so it can be asked once more: whatever somebody has typed, that works. */
    IS(a.db, "SELECT count(*) FROM search WHERE reader = 'you' AND words = 'heart-shaped don''t' AND asked = '\"heart-shaped\" \"don''t\"'", 1);
    IS(a.db, "SELECT count(*) FROM search WHERE found <> (SELECT count(*) FROM word WHERE word MATCH asked)", 0);
    seek(&a, "  ");
    CHECK(r->shows == READER_BOOKS && r->rows.rows.rows == 19);
    seek(&a, "Whaley");

    /* The question behind it goes to the Engine, and has the same answer there. */
    seek(&a, "sun AND moon");
    {
        const int64_t all = r->rows.rows.all;
        ada_take_sql(&a);
        CHECK(a.screen == SCREEN_ENGINE && all > 0 && a.engine.answer.good && a.engine.answer.rows.all == all && strstr(a.engine.ran, "MATCH 'sun AND moon'"));
    }
    ada_show(&a, SCREEN_SHELF);
    CHECK(r->shows == READER_FOUND && !strcmp(r->text.now.s, "sun AND moon"));             /* as it was left */

    /* While somebody writes, there are the words that begin like that. Those that nobody should be offered are found, and not offered. */
    editor_replace(&r->text, "thou nigh");
    ada_edited(&a);
    CHECK(offers(&a.next, "nightingale") && a.next.from == 5);
    ada_take(&a, 0);
    CHECK(!strncmp(r->text.now.s, "thou ", 5) && strlen(r->text.now.s) > 9);
    editor_replace(&r->text, "nig");
    ada_edited(&a);
    CHECK(offers(&a.next, "night"));
    for (int i = 0; i < a.next.n; i++) CHECK(strncmp(a.next.list[i].shown, "nigg", 4));

    ada_show(&a, SCREEN_ENGINE);
    editor_replace(&a.engine.text, "SELECT title FROM word WHERE word MATCH 'nig");
    ada_edited(&a);
    CHECK(offers(&a.next, "night"));
    for (int i = 0; i < a.next.n; i++) CHECK(strncmp(a.next.list[i].shown, "nigg", 4));
    editor_replace(&a.engine.text, "SELECT ");       /* the columns of his tables, and not those of the log */
    a.engine.text.space = true;
    ada_edited(&a);
    CHECK(offers(&a.next, "who") && offers(&a.next, "title") && offers(&a.next, "text") && !offers(&a.next, "tick"));
    editor_replace(&a.engine.text, "SELECT title FROM ");
    a.engine.text.space = true;
    ada_edited(&a);
    CHECK(offers(&a.next, "word") && offers(&a.next, "shelf") && offers(&a.next, "analytics"));

    IS(a.db, "SELECT count(*) FROM misfit", 0);
    IS(a.db, "SELECT count(*) FROM story WHERE instr(line, '{') OR line = ''", 0);
    IS(a.db, "SELECT count(*) FROM story WHERE line = 'A search for Whaley. Lines: 0.'", 2);
    IS(a.db, "SELECT count(*) FROM story WHERE line = 'Heritage, by Cullen, is opened.'", 2);          /* he was the first to do so */
    IS(a.db, "SELECT count(*) FROM story WHERE line = 'Whaley comes to the shelf.'", 2);

    /* What lessons 9 and 10 say of those who were there before. "Ada, Whaley, Idris, Ms Clooney, a pupil, and Cullen" */
    IS(a.db, "SELECT group_concat(reader, ', ') = 'A pupil, Ada, Cullen, Idris, Ms Clooney, Whaley' FROM (SELECT DISTINCT reader FROM search WHERE reader <> 'you' ORDER BY reader)", 1);
    /* "Whaley has been here twice, and most of his searches have found nothing." */
    IS(a.db, "SELECT count(DISTINCT session) = 2 AND 2 * sum(found = 0) > count(*) FROM search WHERE reader = 'Whaley'", 1);
    /* "krill comes first. It was searched for several times, and never found." */
    IS(a.db, "SELECT count(*) > 2 AND max(found) = 0 FROM search WHERE words = 'krill'", 1);
    /* "stem finds lines with bore, such as Blake's", "After homework comes recess." */
    IS(a.db, "SELECT count(*) FROM (SELECT words, found, lead(words) OVER (PARTITION BY session ORDER BY id) AS next FROM search) WHERE found = 0 "
             "AND (words, next) IN (VALUES ('engines', 'engine'), ('homework', 'recess'))", 2);
    ada_close(&a);
    eventlog_end(log);
}

static int place_of(const suggestions *s, const char *what)
{
    for (int i = 0; i < s->n; i++)
        if (!strcmp(s->list[i].shown, what)) return i;
    return -1;
}

/* The music is at his desk like the books are, his and hers, and it is asked like them. But it doesn't come before them. */
static void test_music(eventlog *log)
{
    static const struct { const char *here, *there; } asked[] = {
        {"SELECT bar FROM melody WHERE steps MATCH '^up9 + down2'", "to_tsquery('simple', 'here:A <-> up9:A <-> down2:A')"},
        {"SELECT bar FROM melody WHERE steps MATCH '^up* + up* + down*'", "to_tsquery('simple', 'here:A <-> up:*A <-> up:*A <-> down:*A')"},
        {"SELECT bar FROM melody WHERE melody MATCH 'steps : ^up9 AND names : G5'", "to_tsquery('simple', 'here:A <-> up9:A & G5:D')"},
        {"SELECT bar FROM melody WHERE melody MATCH 'up9 NOT down2'", "to_tsquery('simple', 'up9 & !down2')"}};
    static ada a;
    twin t = {0};
    CHECK(eventlog_begin(log, "cullen"));
    CHECK(ada_open(&a, log, &countee_cullen.teaches, NULL, false));
    ada_show(&a, SCREEN_ENGINE);
    IS(a.db, "SELECT count(*) FROM tune WHERE title IN ('Deep River', 'Nocturne')", 2);
    IS(a.db, "SELECT count(DISTINCT tune) FROM melody WHERE steps MATCH '^up9 + down2 + up2'", 2);
    IS(eventlog_sqlite(a.course.made_up), "SELECT count(*) > 1000 AND sum(bar % 3 = 2) = 0 FROM note", 1);

    editor_replace(&a.engine.text, "SELECT count(*) FROM ");
    a.engine.text.space = true;
    ada_edited(&a);
    CHECK(place_of(&a.next, "shelf") >= 0 && place_of(&a.next, "analytics") > place_of(&a.next, "shelf") && place_of(&a.next, "tune") > place_of(&a.next, "analytics"));
    CHECK(offers(&a.next, "note") && offers(&a.next, "chord") && offers(&a.next, "melody") && !offers(&a.next, "melody_term"));
    editor_replace(&a.engine.text, "SELECT ");
    a.engine.text.space = true;
    ada_edited(&a);
    CHECK(offers(&a.next, "who") && !offers(&a.next, "pitch"));
    editor_replace(&a.engine.text, "SELECT bar FROM melody WHERE steps MATCH '^dow");
    ada_edited(&a);
    CHECK(offers(&a.next, "down2") && !offers(&a.next, "down"));
    ada_take(&a, place_of(&a.next, "down2"));
    CHECK(!strcmp(a.engine.text.now.s, "SELECT bar FROM melody WHERE steps MATCH '^down2'"));
    ada_run(&a);
    CHECK(a.engine.answer.good && a.engine.answer.rows.all > 50);

    /* In Postgres' words: an index there knows no beginning, so the text has a word for it. */
    for (size_t i = 0; i < sizeof asked / sizeof *asked; i++) {
        twin_of(a.db, countee_cullen.teaches.indexes, asked[i].here, &t);
        CHECK(t.sql && !t.refused && strstr(t.sql, asked[i].there));
        if (!t.sql || !strstr(t.sql, asked[i].there)) printf("    %s\n", t.sql ? t.sql : "nothing");
    }
    twin_free(&t);
    ada_close(&a);
    CHECK(sqlite3_exec(eventlog_sqlite(log), "SELECT * FROM note", NULL, NULL, NULL) == SQLITE_ERROR);       /* and it is gone when he is */
    eventlog_end(log);
}

/* Beside the rows of an answer is the page that one of them is from. */
static void test_pages(void)
{
    static const struct { const char *sql, *who, *title; int at, printing; } rows[] = {
        {"SELECT * FROM shelf WHERE title = 'Incident'", "Cullen", "Incident", 0, 0},
        {"SELECT title FROM shelf WHERE title = 'Sleep and Poetry'", "Keats", "Sleep and Poetry", 0, 0},
        {"SELECT who, title, text FROM word WHERE word MATCH '\"copper sun\"'", "Cullen", "Heritage", 2, 0},
        {"SELECT text FROM line WHERE title = 'Yet Do I Marvel' AND n = 14", "Cullen", "Yet Do I Marvel", 14, 0},
        {"SELECT who, title, n FROM line WHERE title = 'Yet Do I Marvel' AND n = 13", "Cullen", "Yet Do I Marvel", 13, 0},
        {"SELECT * FROM entry WHERE term = 'copper' ORDER BY doc LIMIT 1", "Cullen", "Atlantic City Waiter", 15, 0},
        {"SELECT title, highlight(word, 0, '[', ']') FROM word WHERE word MATCH 'marvel AND curious'", "Cullen", "Yet Do I Marvel", 13, 0},
        {"SELECT title, snippet(page, 1, '[', ']', '...', 12) FROM page WHERE page MATCH '\"poet black\"'", "Cullen", "Yet Do I Marvel", 14, 0},
        {"SELECT title, snippet(page, 1, '[', ']', '\xe2\x80\xa6', 6) FROM page WHERE page MATCH '\"poet black\"'", "Cullen", "Yet Do I Marvel", 14, 0},
        {"SELECT who, book FROM shelf WHERE who = 'Jung'", "Jung", "The Hymn of Creation", 0, 0},
        {"SELECT book FROM shelf WHERE who = 'Jung'", "Jung", "The Hymn of Creation", 0, 0},                /* The book is enough if there is no other row. */
        {"SELECT DISTINCT book FROM shelf", NULL, NULL, 0, 0},
        {"SELECT book, year, who FROM shelf WHERE title = 'Heritage'", "Cullen", "To You Who Read My Book", 0, 0},                /* the first by him there */
        {"SELECT book, count(*) FROM shelf GROUP BY book", NULL, NULL, 0, 0},
        {"SELECT count(*) FROM shelf", NULL, NULL, 0, 0},
        {"SELECT 'Whaley' AS title", NULL, NULL, 0, 0},
        {"SELECT * FROM book", NULL, NULL, 0, 0},
        /* A row of `change` is from that printing, and names the line. */
        {"SELECT * FROM change WHERE printing = 2 AND line = 9", "Cullen", "Heritage", 9, 2},
        {"SELECT * FROM change WHERE printing = 3 AND line = 9", "Cullen", "Heritage (as Locke printed it)", 9, 3},
        {"SELECT * FROM change WHERE printing = 5 AND line = 37", "Cullen", "Heritage", 128, 5},
        {"SELECT * FROM change WHERE printing = 2 AND line = 69", "Cullen", "Heritage", 0, 2},              /* It is gone. */
        {"SELECT printing, count(*) FROM change GROUP BY printing", "Cullen", "Heritage (as Locke printed it)", 0, 1},
        {"SELECT * FROM printing WHERE id = 5", "Cullen", "Heritage", 0, 5},
        {"SELECT id, text FROM change WHERE id = 103", "Cullen", "Heritage", 2, 2},
        /* An `id` is not that of a line only because there is a line with that number. */
        {"SELECT id, line FROM change WHERE id = 103", NULL, NULL, 0, 0},
        {"SELECT 103 AS id, 'searched' AS event", NULL, NULL, 0, 0},
        {"SELECT id, who FROM line WHERE id = 103", "Cullen", "Yet Do I Marvel", 2, 0},
    };
    page p;
    sqlite3 *db = NULL;
    memset(&p, 0, sizeof p);
    CHECK(sqlite3_open(":memory:", &db) == SQLITE_OK && shelf_beside(db, shelf_text(), false));
    for (size_t i = 0; i < sizeof rows / sizeof *rows; i++) {
        answer it;
        bool there, as_expected;
        memset(&it, 0, sizeof it);
        ask(db, rows[i].sql, &it);
        there = page_follow(&p, db, &it.rows, 0);
        as_expected = it.good && it.rows.rows && (rows[i].who ? there && !strcmp(p.who, rows[i].who) && !strcmp(p.title, rows[i].title) && p.at == rows[i].at && (!rows[i].printing || p.printing == rows[i].printing) : !there);
        CHECK(as_expected);
        if (!as_expected) printf("  %s\n  %s%s, %s, %d\n", rows[i].sql, it.error, there ? p.who : "nowhere", there ? p.title : "", there ? p.at : 0);
        answer_free(&it);
    }
    /* A page changes its number when it is another one, or open for another line, and only then. */
    {
        const uint32_t before = p.serial;
        CHECK(page_open(&p, db, "Blake", "The Tiger", 0) && p.serial != before && p.year == 1794 && !p.prose);
        CHECK(!page_open(&p, db, "Blake", "The Whale", 0) && !strcmp(p.title, "The Tiger"));
    }
    {
        const uint32_t before = p.serial;
        CHECK(page_open(&p, db, "Blake", "The Tiger", 0) && p.serial == before);
        CHECK(page_open(&p, db, "Blake", "The Tiger", 1) && p.serial != before && p.at == 1);
        CHECK(page_open(&p, db, "Blake", "The Tiger", 1000) && p.at == 0);
        CHECK(!p.printings && !page_print(&p, db, 1) && !strcmp(p.title, "The Tiger"));                    /* It was always the same. */
        CHECK(!p.lines[0].line && !page_line_at(&p, 0) && !page_line_at(&p, 1));
    }
    /* "Heritage" can be turned to every time that it was printed. The line that it is open for stays that one, wherever it stands. */
    {
        static const int found[][3] = {{2, 1, 2}, {128, 1, 37}, {128, 4, 37}, {11, 3, 38}, {27, 1, 0}, {2, 5, 2}, {0, 1, 0}};      /* from this one, in that printing: there */
        for (size_t i = 0; i < sizeof found / sizeof *found; i++) {
            const bool his = found[i][1] == 2 || found[i][1] == 5;
            int changed = 0, themselves = 0;
            CHECK(page_open(&p, db, "Cullen", "Heritage", found[i][0]) && p.printing == 2 && p.printings == 5 && !p.turned && p.n == 128);
            CHECK(!strcmp(p.printed, "Color, 1925"));
            for (int k = 0; k < p.n; k++) changed += p.lines[k].changed;
            CHECK(!changed);
            CHECK(page_print(&p, db, found[i][1]) && p.printing == found[i][1] && p.turned && p.n == (his ? 128 : 102) && p.at == found[i][2]);
            for (int k = 0; k < p.n; k++) changed += p.lines[k].changed;
            CHECK(changed == (found[i][1] == 3 ? 63 : his ? 89 : 0));
            /* Each has a number of its own. The last ones, from 103, are of the lines that only his own version has. */
            for (int k = 0; k < p.n; k++) themselves += page_line_at(&p, p.lines[k].line) == k + 1;
            CHECK(themselves == p.n && !page_line_at(&p, 131) && !!page_line_at(&p, 103) == his && !!page_line_at(&p, 69) == !his);
        }
        CHECK(!page_print(&p, db, 0) && !page_print(&p, db, 6) && p.printing == 1);
    }
    page_free(&p);
    sqlite3_close(db);
}

/* ---- the log ---- */

/* He is a game of his own there, so Ada has it to ask about, and Scrubapped has two cards more. */
static void test_beside_ada(eventlog *log)
{
    static const teacher hers = {.game = "adalove", .notes = notes_json};
    static ada a;
    sqlite3 *db = eventlog_sqlite(log);
    int his = 0;
    IS(db, "SELECT count(*) FROM game WHERE name = 'cullen'", 1);
    IS(db, "SELECT count(*) FROM game WHERE name = 'copper'", 0);              /* a look is no game */
    IS(db, "SELECT count(*) FROM kind WHERE game = 'cullen' AND event IN ('searched', 'book_taken', 'page_opened', 'query_run')", 4);
    IS(db, "SELECT count(*) FROM kind WHERE game = 'cullen' AND event IN ('scrub_started', 'filter_finished', 'card_added')", 0);
    IS(db, "SELECT count(*) FROM kind WHERE game = 'adalove' AND event = 'searched'", 0);
    IS(db, "SELECT count(*) > 60 FROM analytics WHERE game = 'cullen' AND event = 'query_run'", 1);
    /* The shelf is only there while his desk is open: the log hasn't got larger by it. */
    IS(db, "SELECT count(*) FROM sqlite_schema WHERE name IN ('shelf', 'line', 'word', 'page', 'stem', 'entry', 'book')", 0);
    CHECK(eventlog_begin(log, "adalove"));
    CHECK(ada_open(&a, log, &hers, NULL, false));
    CHECK(a.course.n == 10);
    for (int n = 0; n < a.course.n; n++) CHECK(!ada_answered(&a, n));          /* His are not hers. */
    ada_show(&a, SCREEN_SCRUBAPPED);
    for (int i = 0; i < a.wrapped.n; i++) {
        const wrap *it = &a.wrapped.list[i];
        if (!strcmp(it->id, "nobodySays")) his += !strcmp(table_at(&it->answer.rows, 0, 0)->text, "krill");
        if (!strcmp(it->id, "dogEared")) his += it->answer.rows.rows > 1 && !strcmp(it->answer.rows.names[0], "Title");
    }
    CHECK(his == 2);
    /* He has taken his shelf with him, so she has nothing to offer but the log. */
    ada_show(&a, SCREEN_ENGINE);
    write_and_run(&a, "SELECT * FROM shelf");
    CHECK(!a.engine.answer.good && !strstr(a.engine.answer.advice, "word"));
    editor_replace(&a.engine.text, "SELECT ");
    a.engine.text.space = true;
    ada_edited(&a);
    CHECK(offers(&a.next, "event") && offers(&a.next, "tick") && !offers(&a.next, "who"));
    ada_close(&a);
    eventlog_end(log);
    /* And he brings it again. */
    CHECK(eventlog_begin(log, "cullen") && ada_open(&a, log, &countee_cullen.teaches, NULL, false));
    IS(db, "SELECT count(*) FROM shelf", 474);
    ada_close(&a);
    eventlog_end(log);
}

/* Those who have been there before are in the log once, one after the other, and what they have found is there. */
static void test_visits(eventlog *log)
{
    sqlite3 *db = eventlog_sqlite(log);
    static const char apart[] = "SELECT count(*) FROM (SELECT occurred_at < lag(occurred_at) OVER (ORDER BY id) AS back FROM analytics) WHERE back";
    const int64_t events = ask_number(db, "SELECT count(*) FROM analytics", 0);
    CHECK(events > 60 && countee_cullen.describe(log));
    IS(db, "SELECT count(*) FROM analytics", events);
    IS(db, "SELECT count(*) FROM session", 7);
    IS(db, "SELECT count(*) FROM analytics WHERE event = 'searched'", 36);
    IS(db, "SELECT count(*) FROM analytics WHERE event = 'page_opened' AND json_extract(properties, '$.line') > 0", 20);
    IS(db, "SELECT count(*) FROM misfit", 0);
    IS(db, apart, 0);
    IS(db, "SELECT count(*) FROM (SELECT abs(started_at - lag(ended_at) OVER (ORDER BY id)) > 0.001 AS apart FROM session) WHERE apart", 0);
    IS(db, "SELECT count(*) FROM session WHERE abs((ended_at - started_at) * 60 - ticks) > 0.1", 0);
    IS(db, "SELECT abs(strftime('%s', 'now') - max(ended_at)) < 60 FROM session", 1);
    IS(db, "SELECT count(*) FROM pragma_database_list", 1);                    /* The shelf has gone again. */
    /* If something is in the log from just now, or from a clock that is ahead, they come after it. */
    {
        eventlog *other = eventlog_open(NULL, NULL, 0);
        CHECK(eventlog_describe(other, "event", event_schema) && eventlog_describe(other, "adalove", adalove_schema));
        CHECK(sqlite3_exec(eventlog_sqlite(other), "INSERT INTO session (game, started_at, ended_at) VALUES ('adalove', 9999999000, 9999999999);"
                           "INSERT INTO analytics (occurred_at, event, properties, game, session, tick) VALUES (9999999999, 'filter_cleared', '{}', 'adalove', 1, 1)", NULL, NULL, NULL) == SQLITE_OK);
        CHECK(countee_cullen.describe(other));
        IS(eventlog_sqlite(other), apart, 0);
        IS(eventlog_sqlite(other), "SELECT count(*) FROM session", 8);
        /* If somebody has looked for something there before any of this, the log says what the index was asked for that as well. */
        CHECK(sqlite3_exec(eventlog_sqlite(other), "DELETE FROM analytics WHERE event = 'reader_came'; UPDATE analytics SET properties = json_remove(properties, '$.asked') WHERE event = 'searched';"
                           "UPDATE analytics SET properties = json_set(properties, '$.words', '?!') WHERE id = (SELECT min(id) FROM analytics WHERE event = 'searched')", NULL, NULL, NULL) == SQLITE_OK);
        CHECK(countee_cullen.describe(other));
        IS(eventlog_sqlite(other), "SELECT count(*) FROM session", 15);
        IS(eventlog_sqlite(other), "SELECT count(*) FROM analytics WHERE event = 'searched' AND json_extract(properties, '$.asked') IS NOT NULL", 72);
        IS(eventlog_sqlite(other), "SELECT count(*) FROM analytics WHERE event = 'searched' AND json_extract(properties, '$.words') = '?!' AND json_extract(properties, '$.asked') = '\"\"'", 1);
        IS(eventlog_sqlite(other), "SELECT max(ways) FROM (SELECT count(DISTINCT json_extract(properties, '$.asked')) AS ways FROM analytics WHERE event = 'searched' GROUP BY json_extract(properties, '$.words'))", 1);
        IS(eventlog_sqlite(other), "SELECT count(*) FROM misfit", 0);
        eventlog_close(other);
    }
}

int main(int argc, char **argv)
{
    const bool told = argc > 1 && !strcmp(argv[1], "--told");
    eventlog *log = eventlog_open(NULL, NULL, 0);
    if (!log || !eventlog_describe(log, "event", event_schema) || !eventlog_describe(log, "adalove", adalove_schema) || !countee_cullen.describe(log)) {
        printf("there is no log: %s\n", log ? eventlog_error(log) : "SQLite can't open one");
        return 1;
    }
    test_visits(log);
    test_what_is_said();
    test_opening(log);
    test_lessons(log, told);
    test_answers(log);
    test_shelf(log);
    test_music(log);
    test_pages();
    test_beside_ada(log);
    eventlog_close(log);
    printf("%d checks, %d failed\n", checked, failed);
    return failed != 0;
}
