/*
 * Ada Lovelace teaches SQL (see ada.h).
 */
#include "ada.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "local.h"

static const char *const screen_names[SCREENS] = {"desktop", "notes", "engine", "explorer", "scrubapped", "builder", "shelf", "room", "music", "script", "game", "logon"};

static void written_so_far(ada *a);

/* What is done here goes to the log like what is done in any game. */
static void tell(ada *a, const char *event, const char *carries, ...)
{
    va_list values;
    if (a->silent) return;
    va_start(values, carries);
    eventlog_addv(a->log, event, carries, values);
    va_end(values);
}

/* A question of the program's own about what has been done at this desk, which is ?1 in it */
static char *of_this_desk(const ada *a, const char *sql)
{
    const char *const parameters[] = {a->teacher->game};
    return ask_text(a->db, sql, 1, parameters);
}

static bool is_so(char *answer, bool otherwise)
{
    const bool so = answer ? strcmp(answer, "0") != 0 : otherwise;
    free(answer);
    return so;
}

/* ---- the log, as far as it goes ---- */

static void horizon_now(sqlite3_context *context, int n, sqlite3_value **values)
{
    int64_t (*horizon)(void);
    void *kept = sqlite3_user_data(context);
    (void)n;
    (void)values;
    memcpy(&horizon, &kept, sizeof horizon);
    sqlite3_result_int64(context, horizon());
}

static void look_as_far_as(ada *a, int64_t (*horizon)(void))
{
    void *kept = NULL;
    memcpy(&kept, &horizon, sizeof kept);
    sqlite3_exec(a->db, "DROP VIEW IF EXISTS temp.analytics; DROP VIEW IF EXISTS temp.story", NULL, NULL, NULL);
    sqlite3_create_function(a->db, "horizon", 0, SQLITE_UTF8, kept, horizon ? horizon_now : NULL, NULL, NULL);
    if (horizon)
        sqlite3_exec(a->db, "CREATE TEMP VIEW analytics AS SELECT * FROM main.analytics WHERE id <= horizon();"
                            "CREATE TEMP VIEW story AS SELECT * FROM main.story WHERE id <= horizon()", NULL, NULL, NULL);
}

/* A host that winds back has all of it done again, from the beginning. What is in the log stays there, and is only
 * covered. What has been changed in the documents since is taken back, and then changed once more. So they are kept as
 * they were before the first change, in a table that the host's connection has as long as it is open. */
static void take_documents_back(ada *a)
{
    if (a->silent)
        sqlite3_exec(a->db, "UPDATE main.ui SET document = (SELECT before.document FROM temp.ui_before AS before WHERE before.id = ui.id) "
                            "WHERE id IN (SELECT id FROM temp.ui_before)", NULL, NULL, NULL);
    sqlite3_exec(a->db, "DROP TABLE IF EXISTS temp.ui_before", NULL, NULL, NULL);
    if (a->winds) sqlite3_exec(a->db, "CREATE TEMP TABLE ui_before (id TEXT PRIMARY KEY, document TEXT NOT NULL)", NULL, NULL, NULL);
}

static void keep_documents(ada *a)
{
    if (a->winds) sqlite3_exec(a->db, "INSERT OR IGNORE INTO temp.ui_before SELECT id, document FROM main.ui", NULL, NULL, NULL);
}

/* In older logs Countee's Notes are lines, and Ada's last one is her errata. */
static void read_answered(ada *a)
{
    static const char sql[] = "SELECT DISTINCT replace(replace(json_extract(properties, '$.note'), 'Line ', 'Note '), 'Errata', 'Note J'), json_extract(properties, '$.question') "
                              "FROM analytics WHERE game = ?1 AND event = 'question_answered'";
    sqlite3_stmt *st = NULL;
    memset(a->answered, 0, sizeof a->answered);
    if (sqlite3_prepare_v2(a->db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_bind_text(st, 1, a->teacher->game, -1, SQLITE_STATIC) == SQLITE_OK)
        while (sqlite3_step(st) == SQLITE_ROW) {
            const char *id = (const char *)sqlite3_column_text(st, 0);
            const int card = sqlite3_column_int(st, 1);
            for (int i = 0; id && i < a->course.n; i++)
                if (!strcmp(a->course.notes[i].id, id) && card > 0 && card <= a->course.notes[i].n) a->answered[i] |= 1u << card;
        }
    sqlite3_finalize(st);
}

static const char *own_look(const ada *a) { return a->wears[0] ? a->wears : a->teacher->look ? a->teacher->look : a->teacher->game; }

/* A Note can say whose colours it has. Those between two that do go over from the one's to the other's, and if none does all
 * of them have hers. */
static void read_look(ada *a)
{
    const course *c = &a->course;
    int last = -1;
    look_load(&a->look, a->db);
    for (int i = 0; i < c->n; i++) a->dressed[i] = *look_of(&a->look, own_look(a));
    for (int i = 0; i < c->n && !a->wears[0]; i++) {
        const theme *to = look_of(&a->look, c->notes[i].look), *from = last < 0 ? to : look_of(&a->look, c->notes[last].look);
        if (!c->notes[i].look[0]) continue;
        for (int k = last + 1; k < c->n; k++) {
            a->dressed[k] = look_between(from, to, k >= i || last < 0 ? 1 : (double)(k - last) / (i - last));
            snprintf(a->dressed[k].game, sizeof a->dressed[k].game, "%s", c->notes[k].id);
        }
        last = i;
    }
}

static void read_interface(ada *a)
{
    const part was = a->builder.part;
    const int attribute = a->builder.attribute;
    read_look(a);
    a->changes++;
    a->explorer.in_time = ada_view(a) == AS_STREAM;
    if (a->screen == SCREEN_EXPLORER) explorer_load(&a->explorer, a->db, &a->look);
    if (a->screen == SCREEN_SCRUBAPPED) wrapped_load(&a->wrapped, a->db, &a->look);
    if (a->screen == SCREEN_BUILDER) {
        builder_load(&a->builder, a->db, &a->look);
        /* What was written belongs to nothing if that has gone. */
        if (a->writing && (strcmp(was.node, a->builder.part.node) || strcmp(was.document, a->builder.part.document) || attribute != a->builder.attribute)) {
            a->writing = false;
            a->next.n = 0;
        }
    }
    if (a->page >= a->wrapped.n) a->page = 0;
}

static void find_owners(ada *a, asking_card *c, const char *sql);
static void begin_checkpoints(ada *a);
static void look_at_checkpoints(ada *a);
static void follow_checkpoint(ada *a);
static void say_no_timeline(ada *a);
static void recall_script(ada *a, int way);

/* A desk can open with a statement that has been run already: `begins`, in the document of its look. Nobody has done that, so it isn't
 * logged. If there is none, or it gives no rows, there is only the desktop. */
static void begin(ada *a)
{
    static const char begins[] = "SELECT sql FROM (SELECT id, " TEXT_AT("document", "'$.\"x-ui\".begins'") " AS sql FROM ui) WHERE sql IS NOT NULL AND id IN (?1, ?2) ORDER BY id = ?2 LIMIT 1";
    const char *const parameters[] = {a->course.n ? a->course.notes[0].look : "", a->teacher->game};
    asking_card *c = &a->engine;
    char *sql = a->teacher->notes ? ask_text(a->db, begins, 2, parameters) : NULL;
    editor_set(&c->text, "");
    if (!a->teacher->notes) a->screen = a->teacher->opens;
    if (!sql) return;
    ask(a->db, sql, &c->answer);
    if (c->answer.good && c->answer.rows.rows) {
        a->screen = SCREEN_ENGINE;
        a->begun = true;
        editor_set(&c->text, sql);
        memcpy(c->ran, c->text.now.s, sizeof c->ran);
        c->asked = true;
        c->serial++;
        find_owners(a, c, sql);
    } else answer_free(&c->answer);
    free(sql);
}

bool ada_open(ada *a, eventlog *log, const teacher *t, int64_t (*horizon)(void), bool silent)
{
    memset(a, 0, sizeof *a);
    a->log = log;
    a->teacher = t;
    a->silent = silent || !t->notes;
    a->db = eventlog_sqlite(log);
    a->note = a->leaf = a->reader.row = -1;
    a->notes.about = a->engine.about = a->builder.scene = -1;
    a->winds = horizon != NULL;
    if (!a->db) return false;
    /* What was tried when a host has left in the middle of it */
    sqlite3_exec(a->db, "DROP VIEW IF EXISTS temp.ui; DROP TABLE IF EXISTS temp.trial", NULL, NULL, NULL);
    take_documents_back(a);
    look_as_far_as(a, horizon);
    a->stored = t->brings ? t->brings(a->db, false, a->store) : store_load(a->db, a->store);
    if (t->brings && !a->stored) return false;
    if (t->notes && !course_open(&a->course, a->db, t->notes, t->brings, t->writes)) return false;
    if (t->tunes && a->stored + TUNE_TABLES <= STORE) {
        a->stored += tunes_beside(a->db, t->tunes, false, a->store + a->stored);
        tunes_beside(eventlog_sqlite(a->course.made_up), t->tunes, true, NULL);
    }
    read_look(a);
    read_answered(a);
    /* What was chosen the last time is in the log, like everything else. */
    begin_checkpoints(a);
    a->pages.line = -1;
    a->music = is_so(of_this_desk(a, "SELECT json_extract(properties, '$.on') FROM analytics WHERE game = ?1 AND event = 'music_switched' "
                                     "ORDER BY id DESC LIMIT 1"), true);
    a->keys = is_so(of_this_desk(a, "SELECT json_extract(properties, '$.on') FROM analytics WHERE game = ?1 AND event = 'keys_switched' "
                                    "ORDER BY id DESC LIMIT 1"), true);
    begin(a);
    ada_edited(a);
    tell(a, "screen_opened", "screen:s", screen_names[a->screen]);
    return true;
}

void ada_close(ada *a)
{
    tokens_free(a->tokens, a->token_count);
    free(a->tokens);
    question_free(&a->question);
    answer_free(&a->notes.answer);
    answer_free(&a->engine.answer);
    course_close(&a->course);
    explorer_free(&a->explorer);
    wrapped_free(&a->wrapped);
    look_free(&a->look);
    reader_free(&a->reader);
    guest_goes(&a->guest);
    room_leave(&a->room);
    free(a->slip_was);
    pages_close(&a->pages);
    checkpoints_end(&a->checkpoints);
    builder_free(&a->builder, a->db);
    if (a->db) look_as_far_as(a, NULL);
    if (a->db && a->teacher->tunes) tunes_away(a->db);
    if (a->db && a->teacher->takes_away) a->teacher->takes_away(a->db);
    memset(a, 0, sizeof *a);
}

static void room_changed(ada *a);

void ada_tick(ada *a, int64_t tick, bool silent)
{
    a->tick = tick;
    a->silent = silent || !a->teacher->notes;
    /* Somebody may change the interface in the file while it is open here. */
    if (tick % 30 == 0 && !a->explorer.scrubbing && !a->builder.trying && look_is_old(&a->look, a->db)) {
        read_interface(a);
        follow_checkpoint(a);
    }
    if (a->pages.line >= 0 && !pages_look(&a->pages) && a->pages_wanted) {
        a->pages_wanted = false;
        say_no_timeline(a);
    }
    /* What is only tried is no change yet. */
    if (a->screen == SCREEN_BUILDER && !a->builder.trying && (tick % 30 == 0 || a->looked != a->changes)) look_at_checkpoints(a);
    /* A chair stays taken while somebody looks something up at the shelf. */
    guest_reads(&a->guest, (double)tick / 60);
    if (room_look(&a->room, (double)tick / 60)) room_changed(a);
}

/* ---- screens ---- */

static void enter_room(ada *a);

void ada_show(ada *a, screen to)
{
    const builder *b = &a->builder;
    int64_t event = 0;
    char card[48] = "", game[48] = "";
    if (to == a->screen) return;
    if (a->explorer.scrubbing) ada_scrub_end(a, false);
    if (to == SCREEN_BUILDER) {
        ada_build(a);
        return;
    }
    if (a->screen == SCREEN_BUILDER) {
        /* What has been on the bench is what the next screen begins with. */
        ada_let_go(a);
        if (b->scene >= 0 && b->scenes[b->scene].kind == SCENE_EVENT && b->sample.n && !b->sample.made_up) event = b->sample.list[0].id;
        if (b->scene >= 0 && b->scenes[b->scene].kind == SCENE_CARD) {
            snprintf(card, sizeof card, "%s", b->card.id);
            snprintf(game, sizeof game, "%s", b->card.game);
        }
    }
    a->screen = to;
    a->choosing = false;
    tell(a, "screen_opened", "screen:s", screen_names[to]);
    if (to == SCREEN_EXPLORER) {
        a->explorer.in_time = ada_view(a) == AS_STREAM;
        explorer_load(&a->explorer, a->db, &a->look);
        a->entry = 0;
        a->leaf = -1;
        for (int i = 0; event && i < a->explorer.n; i++)
            if (a->explorer.list[i].id == event) a->entry = i;
    } else if (to == SCREEN_SCRUBAPPED) {
        wrapped_load(&a->wrapped, a->db, &a->look);
        if (a->page >= a->wrapped.n) a->page = 0;
        for (int i = 0; card[0] && i < a->wrapped.n; i++)
            if (!strcmp(a->wrapped.list[i].id, card) && !strcmp(a->wrapped.list[i].game, game)) a->page = i;
    } else if (to == SCREEN_SHELF && !a->reader.rows.good) reader_books(&a->reader, a->db);
    else if (to == SCREEN_ROOM && !a->room.db) enter_room(a);
    ada_edited(a);
}

void ada_play_music(ada *a, bool on)
{
    if (on == a->music) return;
    a->music = on;
    tell(a, "music_switched", "on:b", on);
}

void ada_show_keys(ada *a, bool on)
{
    if (on == a->keys) return;
    a->keys = on;
    tell(a, "keys_switched", "on:b", on);
}

void ada_read_help(ada *a, help_topic which) { tell(a, "help_opened", "topic:s", help_about(which)->name.english); }        /* the log is in English */

int64_t ada_events(const ada *a, int *games)
{
    if (games) *games = (int)ask_number(a->db, "SELECT count(DISTINCT game) FROM analytics", 0);
    return ask_number(a->db, "SELECT count(*) FROM analytics", 0);
}

/* ---- the Notes ---- */

bool ada_is_answered(const ada *a, int note, int card) { return note >= 0 && (a->answered[note] >> card & 1) != 0; }

int ada_answered(const ada *a, int note)
{
    int n = 0;
    for (int i = 1; i <= a->course.notes[note].n; i++) n += ada_is_answered(a, note, i);
    return n;
}

void ada_open_note(ada *a, int which, int card)
{
    const note *n;
    const bool another = which != a->note;
    a->note = which;
    a->card = 0;
    a->right = false;
    a->tries = a->hints = 0;
    a->says[0] = 0;
    question_free(&a->question);
    answer_free(&a->notes.answer);
    a->notes.asked = false;
    a->notes.about = -1;
    if (which < 0) return;
    n = &a->course.notes[which];
    a->card = card < 0 ? 0 : card > n->n ? n->n : card;
    if (another) tell(a, "note_opened", "note:s title:s", n->id, n->title);
    if (!a->card) editor_set(&a->notes.text, n->example ? n->example : "");
    else {
        const question *q = &n->questions[a->card - 1];
        tell(a, "question_asked", "note:s question:i", n->id, a->card);
        question_ask(q, a->db, &a->question);
        editor_set(&a->notes.text, q->written ? a->question.answer : "");
    }
    ada_edited(a);
}

void ada_next_card(ada *a)
{
    const course *c = &a->course;
    int next = a->note;
    if (a->note < 0) return;
    if (a->card < c->notes[a->note].n) {
        ada_open_note(a, a->note, a->card + 1);
        return;
    }
    /* Not all of them have been written yet. */
    do next++;
    while (next < c->n && !c->notes[next].paragraphs);
    ada_open_note(a, next < c->n ? next : -1, 0);
}

void ada_hint(ada *a)
{
    if (a->note < 0 || !a->card || a->hints >= a->question.hints) return;
    a->hints++;
    tell(a, "hint_taken", "note:s question:i hint:i", a->course.notes[a->note].id, a->card, a->hints);
}

const char *ada_hint_now(const ada *a) { return a->hints && a->hints <= a->question.hints ? a->question.hint[a->hints - 1] : NULL; }

/* ---- asking ---- */

asking_card *ada_writing(ada *a)
{
    if (a->screen == SCREEN_NOTES && a->note >= 0) return &a->notes;
    return a->screen == SCREEN_ENGINE ? &a->engine : NULL;
}

editor *ada_editor(ada *a)
{
    asking_card *c = ada_writing(a);
    if (a->screen == SCREEN_ROOM) return a->slip_line && !a->room.clash.line ? &a->slip : NULL;
    if (a->screen == SCREEN_SCRIPT) return a->scripts ? &a->script : NULL;
    return c ? &c->text : a->screen == SCREEN_SHELF ? &a->reader.text : a->screen == SCREEN_BUILDER && a->writing ? &a->field : NULL;
}

void ada_edited(ada *a)
{
    const asking_card *c = ada_writing(a);
    a->next.n = 0;
    if (a->screen == SCREEN_BUILDER && a->writing) {
        written_so_far(a);
        return;
    }
    if (a->screen == SCREEN_SHELF) suggest_words(a->db, a->reader.text.now.s, a->reader.text.now.cursor, &a->next);
    if (a->screen == SCREEN_SCRIPT && a->scripts) {
        const editor *e = &a->script;
        suggest_usual(e->now.s, e->now.cursor, e->space, a->scripts->usual, a->scripts->words, &a->next);
        if (!a->next.n && !e->space) suggest_usual(e->now.s, e->now.cursor, true, a->scripts->usual, a->scripts->words, &a->next);
        return;
    }
    if (c) suggest(a->db, c->text.now.s, c->text.now.cursor, c->text.space, a->teacher->writes, &a->next);
    /* Nothing longer begins like the word before the cursor, so it is whole, and something else comes next. */
    if (c && !a->next.n && !c->text.space && c->text.now.cursor) suggest(a->db, c->text.now.s, c->text.now.cursor, true, a->teacher->writes, &a->next);
}

void ada_take(ada *a, int which)
{
    editor *e = ada_editor(a);
    if (!e || which < 0 || which >= a->next.n) return;
    editor_take(e, a->next.list[which].text, a->next.from);
    ada_edited(a);
}

/* The game that a row is about: the one it names, or the only one that has such an event */
static int owner_of(const ada *a, const table *t, int row, const int *columns)
{
    for (int k = 0; k < 4; k++) {
        const char *s = table_at(t, row, columns[k])->text;
        if (columns[k] < 0 || !s[0]) continue;
        for (int i = 0; i < a->look.n; i++)
            if (!strcmp(k < 3 ? a->look.themes[i].game : a->look.themes[i].title, s)) return i;
    }
    return -1;
}

static void find_owners(ada *a, asking_card *c, const char *sql)
{
    const table *t = &c->answer.rows;
    const int columns[4] = {table_column(t, "game"), table_column(t, "name"), table_column(t, "id"), table_column(t, "title")};
    const int event = table_column(t, "event");
    char last[80] = "";
    int last_owner = -1, named = -1;
    c->about = -1;
    for (int i = 0; i < t->rows; i++) {
        int owner = owner_of(a, t, i, columns);
        if (owner < 0 && event >= 0) {
            const char *s = table_at(t, i, event)->text;
            const char *const parameters[] = {s};
            if (strcmp(s, last)) {
                char *game = ask_text(a->db, "SELECT min(game) FROM kind WHERE event = ?1 HAVING count(*) = 1", 1, parameters);
                snprintf(last, sizeof last, "%s", s);
                last_owner = -1;
                for (int k = 0; game && k < a->look.n; k++)
                    if (!strcmp(a->look.themes[k].game, game)) last_owner = k;
                free(game);
            }
            owner = last_owner;
        }
        c->owner[i] = (short)owner;
        if (!i || c->about == owner) c->about = owner;
        else c->about = -2;
    }
    if (c->about >= 0) return;
    /* Nothing in the rows says so, or they are of several. Then it is the one game that the question names. */
    if (c->about == -1)
        for (int i = 0; i < a->look.n; i++) {
            char quoted[60];
            snprintf(quoted, sizeof quoted, "'%s'", a->look.themes[i].game);
            if (strstr(sql, quoted)) named = named == -1 ? i : -2;
        }
    c->about = named >= 0 ? named : -1;
}

void ada_run(ada *a)
{
    asking_card *c = ada_writing(a);
    const char *where = a->screen == SCREEN_NOTES ? "notes" : "engine", *sql;
    const changing can = {a->teacher->writes, NULL, NULL};
    if (!c) return;
    sql = c->text.now.s;
    a->begun = a->begun && c != &a->engine;
    a->recalled = 0;
    c->serial++;
    memcpy(c->ran, sql, sizeof c->ran);
    if (!sqlite3_strlike("%update%", sql, 0)) keep_documents(a);
    if (a->screen == SCREEN_NOTES && a->card) question_run(&a->course, &a->course.notes[a->note].questions[a->card - 1], a->db, sql, &c->answer);
    else ask_to_change(a->db, sql, &can, &c->answer);
    if (c->answer.empty) {
        c->asked = false;
        return;
    }
    c->asked = true;
    c->text.space = c->text.taken = false;
    find_owners(a, c, sql);
    if (c->answer.good) {
        if (a->screen == SCREEN_NOTES && a->card) {
            const note *n = &a->course.notes[a->note];
            const question *q = &n->questions[a->card - 1];
            const bool right = question_right(&a->course, q, &a->question, a->db, sql, &c->answer, a->says, sizeof a->says);
            tell(a, "query_run", "sql:s rows:l columns:i screen:s", sql, c->answer.rows.all, c->answer.rows.columns, where);
            if (!a->right) a->tries++;
            if (right && !a->right) {
                a->right = true;
                a->answered[a->note] |= 1u << a->card;
                tell(a, "question_answered", "note:s question:i tries:i hints:i", n->id, a->card, a->tries, a->hints);
                if (ada_answered(a, a->note) == n->n && a->card == n->n) tell(a, "note_finished", "note:s", n->id);
            } else if (!right && !a->right)
                tell(a, "answer_wrong", "note:s question:i tries:i", n->id, a->card, a->tries);
        } else {
            a->says[0] = 0;
            tell(a, "query_run", "sql:s rows:l columns:i screen:s", sql, c->answer.rows.all, c->answer.rows.columns, where);
        }
        if (c->answer.update && !strcmp(c->answer.table, "ui")) {
            tell(a, "ui_changed", "rows:i", c->answer.changed);
            read_interface(a);
        }
    } else {
        a->says[0] = 0;
        tell(a, "query_failed", "sql:s error:s screen:s", sql, c->answer.error, where);
    }
    ada_edited(a);
}

bool ada_done(ada *a)
{
    const asking_card *c = ada_writing(a);
    return a->screen == SCREEN_NOTES && c && c->asked && c->answer.good && !strcmp(c->ran, c->text.now.s) && (!a->card || a->right);
}

void ada_recall(ada *a, int way)
{
    static const char sql[] = "SELECT sql FROM (SELECT json_extract(properties, '$.sql') AS sql, max(id) AS last FROM analytics "
                              "WHERE game = ?2 AND event IN ('query_run', 'query_failed') GROUP BY 1) ORDER BY last DESC LIMIT 1 OFFSET ?1 - 1";
    asking_card *c = ada_writing(a);
    char number[16], *before;
    const char *const parameters[] = {number, a->teacher->game};
    const int to = a->recalled + way;
    if (a->screen == SCREEN_SCRIPT) recall_script(a, way);
    if (!c || to < 0) return;
    if (!to) {
        a->recalled = 0;
        editor_replace(&c->text, "");
        ada_edited(a);
        return;
    }
    snprintf(number, sizeof number, "%d", to);
    before = ask_text(a->db, sql, 2, parameters);
    if (!before) return;
    a->recalled = to;
    editor_replace(&c->text, before);
    ada_edited(a);
    free(before);
}

/* ---- scripts ---- */

/* The script that was run at this desk before `this` one, or after it if `way` is -1. Before all of those come the examples. If that one was never run,
 * the last one comes before it. NULL if there is none. */
static char *script_beside(const ada *a, const char *this, int way)
{
    static const char sql[] = "WITH known (script, last) AS (SELECT json_extract(properties, '$.script'), id FROM analytics WHERE game = ?2 AND event IN ('script_run', 'script_failed') "
                              "UNION ALL SELECT ?4, 0 UNION ALL SELECT ?5, -1), "
                              "place (script, n) AS (SELECT script, row_number() OVER (ORDER BY max(last) DESC) FROM known WHERE script IS NOT NULL GROUP BY script) "
                              "SELECT script FROM place WHERE n = coalesce((SELECT n FROM place WHERE script = ?3), 0) + ?1";
    const char *const *examples = a->scripts->examples;
    const char *const parameters[] = {way < 0 ? "-1" : "1", a->teacher->game, this, examples[0], examples[0] ? examples[1] : NULL};
    return ask_text(a->db, sql, 5, parameters);
}

static void recall_script(ada *a, int way)
{
    char *other = a->scripts ? script_beside(a, a->script.now.s, way) : NULL;
    if (!other) return;
    editor_replace(&a->script, other);
    editor_go(&a->script, 0, false);
    ada_edited(a);
    free(other);
}

void ada_scripts(ada *a, const script_language *language)
{
    char *last;
    a->scripts = language;
    last = script_beside(a, "", 1);
    editor_set(&a->script, last ? last : "");
    editor_go(&a->script, 0, false);
    free(last);
}

void ada_script_ran(ada *a, const script_status *is)
{
    memcpy(a->script_ran, a->script.now.s, sizeof a->script_ran);
    a->script_is = *is;
    a->script.space = a->script.taken = false;
    if (is->state == SCRIPT_RUNS) tell(a, "script_run", "name:s script:s session:l", is->name, a->script_ran, is->session);
    else tell(a, "script_failed", "name:s script:s line:i error:s", is->name, a->script_ran, is->line, is->error);
    ada_edited(a);
}

void ada_script_ended(ada *a, const script_status *is)
{
    a->script_is = *is;
    if (is->state == SCRIPT_RAISED) tell(a, "script_ended", "name:s session:l ticks:l ended:s line:i error:s", is->name, is->session, is->ticks, "raised", is->line, is->error);
    else tell(a, "script_ended", "name:s session:l ticks:l ended:s", is->name, is->session, is->ticks, is->state == SCRIPT_DONE ? "done" : "stopped");
}

/* ---- the Explorer ---- */

bool ada_scrub(ada *a, int index, int which, bool keys)
{
    explorer *e = &a->explorer;
    if (index < 0 || index >= e->n || which < 0 || which >= e->list[index].n) return false;
    if (e->scrubbing) ada_scrub_end(a, keys);
    if (!explorer_scrub(e, a->db, &e->list[index].leaves[which], keys)) return false;
    tell(a, "scrub_started", "path:s kind:s", e->scrubbed.path, e->scrubbed.number ? "numeric" : "categorical");
    return true;
}

void ada_scrub_to(ada *a, int steps)
{
    if (explorer_scrub_to(&a->explorer, a->db, &a->look, steps)) a->entry = 0;
}

static void finished(ada *a, const char *source)
{
    const filter *f = &a->explorer.filter;
    tell(a, "filter_finished", "path:s kind:s description:s resultsAfter:l source:s", f->place.path, f->place.number ? "numeric" : "categorical",
         f->description, a->explorer.all, source);
}

/* The keys stay on the same place, in the first event that has it. */
static void stay_on(ada *a, const char *path)
{
    explorer *e = &a->explorer;
    a->entry = 0;
    a->leaf = -1;
    if (!e->n) return;
    explorer_leaves(e, a->db, &a->look, 0);
    for (int i = 0; i < e->list[0].n; i++)
        if (!strcmp(e->list[0].leaves[i].place.path, path)) a->leaf = i;
}

void ada_scrub_end(ada *a, bool keys)
{
    if (!a->explorer.scrubbing || !explorer_scrub_end(&a->explorer)) return;
    finished(a, keys ? "keyboard" : "touch");
    stay_on(a, a->explorer.filter.place.path);
}

void ada_filter(ada *a, int index, int which, bool keys)
{
    const explorer *e = &a->explorer;
    const leaf *l;
    if (index < 0 || index >= e->n || which < 0 || which >= e->list[index].n) return;
    l = &e->list[index].leaves[which];
    if (l->place.control == CONTROL_GROUP || l->place.control == CONTROL_TEXT || l->type == CELL_NULL) return;
    explorer_filter(&a->explorer, a->db, &a->look, &l->place, l->type, l->raw);
    finished(a, keys ? "keyboard" : "touch");
    stay_on(a, a->explorer.filter.place.path);
}

void ada_filter_stream(ada *a, int64_t session, const char *where, bool keys)
{
    explorer_filter_stream(&a->explorer, a->db, &a->look, session, where);
    a->entry = 0;
    a->leaf = -1;
    finished(a, keys ? "keyboard" : "touch");
}

void ada_look_again(ada *a)
{
    if (a->screen == SCREEN_EXPLORER && !a->explorer.scrubbing) explorer_load(&a->explorer, a->db, &a->look);
}

void ada_clear(ada *a)
{
    if (!a->explorer.filtered) return;
    explorer_clear(&a->explorer, a->db, &a->look);
    a->entry = 0;
    a->leaf = -1;
    tell(a, "filter_cleared", "");
}

void ada_choose(ada *a, bool open)
{
    enum { MOST = 64 };
    tokens_free(a->tokens, a->token_count);
    free(a->tokens);
    a->tokens = NULL;
    a->token_count = a->token = 0;
    a->token_values = false;
    a->choosing = open;
    if (!open) return;
    a->tokens = calloc(MOST, sizeof *a->tokens);
    if (!a->tokens) abort();
    a->token_count = explorer_places(&a->explorer, a->db, &a->look, a->tokens, MOST);
}

void ada_choose_token(ada *a, int index)
{
    enum { MOST = 100 };
    token chosen, *values;
    if (!a->choosing || index < 0 || index >= a->token_count) return;
    chosen = a->tokens[index];
    if (a->token_values) {
        explorer_filter(&a->explorer, a->db, &a->look, &chosen.place, chosen.type, chosen.raw);
        ada_choose(a, false);
        a->entry = 0;
        a->leaf = -1;
        finished(a, "field_name_value_tokens");
        return;
    }
    values = calloc(MOST, sizeof *values);
    if (!values) abort();
    a->token = 0;
    index = explorer_values(&a->explorer, a->db, &chosen.place, values, MOST);
    tokens_free(a->tokens, a->token_count);
    free(a->tokens);
    a->tokens = values;
    a->token_count = index;
    a->token_values = true;
}

void ada_take_sql(ada *a)
{
    char *sql = NULL;
    bool done;
    if (a->screen == SCREEN_EXPLORER) sql = explorer_sql(&a->explorer);
    else if (a->screen == SCREEN_SCRUBAPPED && a->page < a->wrapped.n) sql = copy_of(a->wrapped.list[a->page].sql);
    else if (a->screen == SCREEN_NOTES && a->note >= 0) sql = copy_of(a->notes.text.now.s);
    else if (a->screen == SCREEN_SHELF) sql = reader_sql(&a->reader);
    else if (a->screen == SCREEN_BUILDER && a->builder.sql) sql = copy_of(a->builder.sql);
    else if (a->screen == SCREEN_SCRIPT && a->script_is.session) {
        char events[120];
        snprintf(events, sizeof events, "SELECT tick, event, properties\nFROM analytics\nWHERE session = %lld\nORDER BY id", (long long)a->script_is.session);
        sql = copy_of(events);
    }
    if (!sql) return;
    done = a->screen == SCREEN_BUILDER;
    tell(a, "sql_taken", "source:s", screen_names[a->screen]);
    editor_replace(&a->engine.text, sql);
    free(sql);
    answer_free(&a->engine.answer);
    a->engine.asked = a->begun = false;
    a->engine.about = -1;
    ada_show(a, SCREEN_ENGINE);
    if (!done) ada_run(a);                         /* the Builder has done what it says already */
}

void ada_summarise(ada *a)
{
    char *sql;
    if (a->screen != SCREEN_EXPLORER) return;
    sql = explorer_summary(&a->explorer);
    tell(a, "sql_taken", "source:s", screen_names[a->screen]);
    editor_replace(&a->engine.text, sql);
    free(sql);
    answer_free(&a->engine.answer);
    a->engine.asked = a->begun = false;
    a->engine.about = -1;
    ada_show(a, SCREEN_ENGINE);
    ada_run(a);
}

/* ---- the events as a list, as pages, or as a stream ---- */

presentation ada_view(const ada *a) { return a->viewed ? a->view : a->look.explorer.presentation; }

void ada_show_as(ada *a, presentation view)
{
    static const char *const names[] = {"list", "pages", "stream"};
    const int64_t id = a->screen == SCREEN_EXPLORER && a->entry < a->explorer.n ? a->explorer.list[a->entry].id : 0;
    const bool latest = !a->entry;
    if (view == ada_view(a)) return;
    a->viewed = true;
    a->view = view;
    a->leaf = -1;
    tell(a, "view_switched", "view:s", names[view]);
    if (a->screen != SCREEN_EXPLORER) return;
    a->explorer.in_time = view == AS_STREAM;
    explorer_load(&a->explorer, a->db, &a->look);
    a->entry = 0;
    for (int i = 0; id && !latest && i < a->explorer.n; i++)       /* what has been looked at is still chosen */
        if (a->explorer.list[i].id == id) a->entry = i;
}

int ada_open_questions(const ada *a)
{
    int n = 0;
    for (int i = 0; i < a->course.n; i++) n += a->course.notes[i].n - ada_answered(a, i);
    return n;
}

bool ada_open_question(const ada *a, int which, int *note, int *card)
{
    for (int i = 0; i < a->course.n && which >= 0; i++)
        for (int k = 1; k <= a->course.notes[i].n; k++)
            if (!ada_is_answered(a, i, k) && !which--) {
                *note = i;
                *card = k;
                return true;
            }
    return false;
}

/* ---- the shelf ---- */

void ada_search(ada *a)
{
    const char *typed = a->reader.text.now.s;
    if (a->screen != SCREEN_SHELF || !a->teacher->match) return;
    if (!typed[strspn(typed, " ")]) {
        reader_books(&a->reader, a->db);
        return;
    }
    reader_search(&a->reader, a->db, typed, a->teacher->match(a->db, typed));
    /* If there is no word in it, the index is asked for nothing. */
    tell(a, "searched", "words:s asked:s found:l", a->reader.words, a->reader.match ? a->reader.match : "\"\"", a->reader.rows.rows.all);
}

bool ada_open_page(ada *a, int row)
{
    reader *r = &a->reader;
    if (a->screen != SCREEN_SHELF) return false;
    if (r->shows == READER_BOOKS && row >= 0 && row < r->rows.rows.rows) {
        reader_take(r, a->db, table_at(&r->rows.rows, row, READER_TITLE)->text);
        tell(a, "book_taken", "book:s", r->book);
        return false;
    }
    if (!reader_turn(r, a->db, row)) return false;
    tell(a, "page_opened", "who:s title:s line:i", r->page.who, r->page.title, r->page.at);
    return true;
}

bool ada_open_source(ada *a, const char *book, const char *who, const char *title, int line)
{
    reader *r = &a->reader;
    const table *t = &r->rows.rows;
    ada_show(a, SCREEN_SHELF);
    if (a->screen != SCREEN_SHELF) return false;
    reader_take(r, a->db, book);
    for (int i = 0; i < t->rows; i++) {
        if (strcmp(table_at(t, i, READER_WHO)->text, who) || strcmp(table_at(t, i, READER_TITLE)->text, title) || !page_open(&r->page, a->db, who, title, line)) continue;
        r->row = i;
        tell(a, "page_opened", "who:s title:s line:i", r->page.who, r->page.title, r->page.at);
        return true;
    }
    return false;
}

void ada_found_source(ada *a, const char *book, const char *title, const char *names) { tell(a, "source_found", "book:s title:s names:s", book, title, names); }

bool ada_turn_page(ada *a, page *it, int printing)
{
    if (!page_print(it, a->db, printing)) return false;
    tell(a, "printing_opened", "book:s", it->printed);
    return true;
}

/* ---- the reading room ---- */

/* A file beside the log, so whoever has the same log has that as well. The environment can name another one. NULL if the log is in no file. */
static const char *beside_log(const ada *a, const char *variable, const char *name, char *path, size_t size)
{
    const char *other = getenv(variable), *log = sqlite3_db_filename(a->db, "main"), *slash = log ? strrchr(log, '/') : NULL;
    if (other && *other) snprintf(path, size, "%s", other);
    else if (log && *log) snprintf(path, size, "%.*s%s", slash ? (int)(slash + 1 - log) : 0, log, name);
    else return NULL;
    return path;
}

/* Whoever has the same log is in the same room. A log that is in no file has a room that nobody else finds. */
static const char *room_path(const ada *a, char *path, size_t size) { return beside_log(a, "READING_ROOM", a->teacher->room, path, size); }

static void enter_room(ada *a)
{
    char path[1200];
    if (!a->teacher->room || !room_enter(&a->room, room_path(a, path, sizeof path), a->db, a->teacher->sets, "")) return;
    tell(a, "chair_taken", "chair:s title:s", a->room.chair >= 0 ? a->room.chairs[a->room.chair].name : "Another reader", a->room.text.title);
}

void ada_go_to_line(ada *a, int line)
{
    room *r = &a->room;
    if (!r->db || r->clash.line) return;
    line = line < 0 ? 0 : line > r->text.n ? r->text.n : line;
    a->slip_line = line;
    a->room_says[0] = 0;
    room_go(r, line);
    free(a->slip_was);
    a->slip_was = copy_of(line ? r->lines[line - 1].text : "");
    a->slip_seen = line ? r->lines[line - 1].version : 0;
    editor_set(&a->slip, a->slip_was);
    ada_edited(a);
}

/* Somebody else has written. A line that I have only looked at is then theirs. What I have begun to write stays as it is. */
static void room_changed(ada *a)
{
    const room *r = &a->room;
    if (a->slip_line && (a->slip_line > r->text.n || !r->line)) a->slip_line = 0;      /* There is another sheet. */
    if (!a->slip_line || r->clash.line || a->slip_seen == r->lines[a->slip_line - 1].version || strcmp(a->slip.now.s, a->slip_was)) return;
    ada_go_to_line(a, a->slip_line);
}

/* Who has written that: a reader, or nobody since the printer */
static const char *whose(const char *by) { return by[0] ? by : LOCAL(NAME_PRINTER); }

static void say_what_came_of_it(ada *a, room_came came, int line)
{
    const room *r = &a->room;
    static const char *const names[] = {"written", "same", "theirs", "both", "no"};
    const char *by = whose(came == ROOM_BOTH ? r->clash.by : line <= r->text.n ? r->lines[line - 1].by : "");
    const int version = line <= r->text.n ? r->lines[line - 1].version : 0;
    a->room_says[0] = 0;
    if (came == ROOM_WRITTEN) snprintf(a->room_says, sizeof a->room_says, LOCAL(ROOM_SAVED), (long long)line, (long long)version);
    else if (came == ROOM_SAME) snprintf(a->room_says, sizeof a->room_says, LOCAL(ROOM_SAME_TEXT), by);
    else if (came == ROOM_NO) snprintf(a->room_says, sizeof a->room_says, "%s", LOCAL(ROOM_BUSY));
    if (came != ROOM_NO) tell(a, "line_written", "title:s line:i seen:i came:s", r->text.title, line, a->slip_seen, names[came]);
}

void ada_write_line(ada *a)
{
    const char *mine = a->slip.now.s;
    const int line = a->slip_line;
    room_came came;
    if (!line || a->room.clash.line || !mine[strspn(mine, " ")]) return;
    if (!strcmp(mine, a->slip_was)) {
        snprintf(a->room_says, sizeof a->room_says, "%s", LOCAL(ROOM_NO_CHANGE));
        return;
    }
    came = room_write(&a->room, line, a->slip_seen, a->slip_was, mine);
    say_what_came_of_it(a, came, line);
    if (came == ROOM_WRITTEN || came == ROOM_SAME || came == ROOM_THEIRS) {
        char says[sizeof a->room_says];
        memcpy(says, a->room_says, sizeof says);
        ada_go_to_line(a, line);
        memcpy(a->room_says, says, sizeof says);
    }
}

void ada_settle(ada *a, settled how)
{
    static const char *const hows[] = {"mine", "theirs", "both"};
    const int line = a->room.clash.line;
    room_came came;
    if (!line) return;
    came = room_settle(&a->room, how);
    if (came == ROOM_NO || a->room.clash.line) return;
    tell(a, "line_settled", "title:s line:i how:s", a->room.text.title, line, hows[how]);
    ada_go_to_line(a, line);
    snprintf(a->room_says, sizeof a->room_says, "%s", how == SETTLED_BOTH ? LOCAL(ROOM_KEPT_BOTH)
             : how == SETTLED_MINE ? LOCAL(ROOM_KEPT_YOURS) : LOCAL(ROOM_KEPT_THEIRS));
}

void ada_next_sheet(ada *a)
{
    if (room_next(&a->room)) ada_go_to_line(a, 0);
}

bool ada_can_ask_along(const ada *a)
{
    if (!a->room.db || !a->room.shared || !a->teacher->name || a->guest.at.db) return false;
    for (int i = 0; i < ROOM_CHAIRS; i++)
        if (a->room.chairs[i].taken && !strcmp(a->room.chairs[i].name, a->teacher->name)) return false;        /* He is there already. */
    return true;
}

void ada_ask_along(ada *a, bool comes)
{
    char path[1200];
    if (!comes) guest_goes(&a->guest);
    else if (ada_can_ask_along(a)) guest_sits(&a->guest, &a->room, room_path(a, path, sizeof path), a->teacher->name);
}

/* ---- the Builder ---- */

void ada_build(ada *a)
{
    static const char card_of[] = "SELECT ui.id || ' ' || c.key FROM ui, json_each(ui.document, '$.\"x-ui\".cards') AS c "
                                  "WHERE json_extract(c.value, '$.id') = ?1 ORDER BY ui.id <> ?2 LIMIT 1";
    builder *b = &a->builder;
    scene_kind kind = SCENE_LOOK;
    char document[48] = "", key[64] = "", field[96] = "", *text = NULL;
    int64_t event = 0;
    int which;
    if (a->screen == SCREEN_BUILDER) return;
    if (a->explorer.scrubbing) ada_scrub_end(a, false);
    if (a->screen == SCREEN_EXPLORER && a->entry < a->explorer.n) {
        const entry *e = &a->explorer.list[a->entry];
        char id[24];
        const char *const parameters[] = {id};
        snprintf(id, sizeof id, "%lld", (long long)e->id);
        text = ask_text(a->db, "SELECT event FROM analytics WHERE id = CAST(?1 AS INTEGER)", 1, parameters);
        kind = SCENE_EVENT;
        event = e->id;
        snprintf(document, sizeof document, "%s", e->game);
        snprintf(key, sizeof key, "%s", text ? text : "");
        if (a->leaf >= 0 && a->leaf < e->n) snprintf(field, sizeof field, "%s", e->leaves[a->leaf].place.path);
    } else if (a->screen == SCREEN_SCRUBAPPED && a->page < a->wrapped.n) {
        const wrap *w = &a->wrapped.list[a->page];
        const char *const parameters[] = {w->id, w->game};
        const char *number;
        text = ask_text(a->db, card_of, 2, parameters);
        number = text ? strrchr(text, ' ') : NULL;
        if (number) {
            kind = SCENE_CARD;
            snprintf(document, sizeof document, "%.*s", (int)(number - text), text);
            snprintf(key, sizeof key, "%s", number + 1);
        }
    } else if (a->screen == SCREEN_ENGINE && a->engine.asked && a->engine.about >= 0 && a->engine.about < a->look.n)
        snprintf(document, sizeof document, "%s", a->look.themes[a->engine.about].game);
    free(text);
    a->built_from = a->screen;
    a->screen = SCREEN_BUILDER;
    a->choosing = false;
    tell(a, "screen_opened", "screen:s", screen_names[SCREEN_BUILDER]);
    builder_load(b, a->db, &a->look);
    if (!a->wrapped.n) wrapped_load(&a->wrapped, a->db, &a->look);         /* They are seen there as well. */
    which = document[0] ? builder_find(b, kind, document, key) : -1;
    if (which >= 0) {
        builder_show(b, a->db, &a->look, which, event);
        if (field[0]) builder_choose(b, a->db, "field", field, NULL);
    }
    look_at_checkpoints(a);
    ada_edited(a);
}

/* Everything that is drawn is drawn from the documents, so whatever has been done to them, they are read again. */
static void built(ada *a)
{
    read_look(a);
    a->changes++;
    builder_load(&a->builder, a->db, &a->look);
}

/* What a part is called in the log: hit.damage, hit, the id of a card, or a thing */
static void part_name(const ada *a, char *name, size_t size)
{
    const builder *b = &a->builder;
    const scene *s = b->scene >= 0 ? &b->scenes[b->scene] : NULL;
    const char *dot = strrchr(b->part.key, '.'), *key = dot ? dot + 1 : "";
    if (!s) snprintf(name, size, "nothing");
    else if (s->kind == SCENE_WORLD) snprintf(name, size, "%s", b->part.key);
    else if (key[0]) snprintf(name, size, "%s%s%s", !strcmp(b->part.document, "event") ? "" : s->key, !strcmp(b->part.document, "event") ? "" : ".", key);
    else snprintf(name, size, "%s", s->kind == SCENE_LOOK ? "theme" : s->kind == SCENE_CARD ? b->card.id : s->key);
}

static void tell_change(ada *a, const char *document, const char *part, const char *attribute, const char *value)
{
    tell(a, "interface_edited", "document:s part:s attribute:s value:s", document, part, attribute, value ? value : "nothing");
}

void ada_let_go(ada *a)
{
    a->writing = false;
    a->next.n = 0;
    a->checkpoint_says[0] = 0;
    if (!a->builder.trying) return;
    builder_stop(&a->builder, a->db);
    built(a);
}

void ada_show_scene(ada *a, int which)
{
    ada_let_go(a);
    if (which != a->builder.scene) builder_show(&a->builder, a->db, &a->look, which, 0);
}

void ada_choose_part(ada *a, const char *kind, const char *key, const char *attribute)
{
    ada_let_go(a);
    builder_choose(&a->builder, a->db, kind, key, attribute);
}

void ada_choose_attribute(ada *a, int which)
{
    ada_let_go(a);
    if (which >= 0 && which < a->builder.count) a->builder.attribute = which;
}

void ada_try(ada *a, const char *value)
{
    a->checkpoint_says[0] = 0;
    builder_try(&a->builder, a->db, value);
    if (a->builder.trying) built(a);
}

bool ada_keep(ada *a)
{
    builder *b = &a->builder;
    const attribute *t = builder_attribute(b);
    char part[160], document[48], key[64], *value;
    bool kept;
    if (!b->trying || !t) return false;
    /* What it was called, and what it is now: the names may be what has changed. */
    part_name(a, part, sizeof part);
    snprintf(document, sizeof document, "%s", b->part.document);
    snprintf(key, sizeof key, "%s", t->key);
    value = t->value ? copy_of(t->value) : NULL;
    keep_documents(a);
    kept = builder_keep(b, a->db);
    if (kept) tell_change(a, document, part, key, value);
    free(value);
    built(a);
    return kept;
}

void ada_write(ada *a, bool select)
{
    const attribute *t = builder_attribute(&a->builder);
    if (!t || (t->control != CONTROL_TEXT && strcmp(t->format, "color"))) return;
    a->writing = true;
    a->builder.error[0] = 0;
    editor_set(&a->field, t->value ? t->value : "");
    if (select) editor_select_all(&a->field);
    ada_edited(a);
}

/* What is written is seen where it will stand, letter by letter. A question is only asked when it is whole. */
static void written_so_far(ada *a)
{
    const attribute *t = builder_attribute(&a->builder);
    const editor *e = &a->field;
    char colour[8];
    if (!t) return;
    a->builder.error[0] = 0;
    if (!strcmp(t->format, "color")) {
        /* The first three of six digits are not meant to be one yet. */
        if (e->now.n > 5 && builder_colour(e->now.s, colour) && strcmp(colour, t->value ? t->value : "")) ada_try(a, colour);
        return;
    }
    if (!strcmp(t->format, "sql")) {
        suggest(a->db, e->now.s, e->now.cursor, e->space, NULL, &a->next);
        if (!a->next.n && !e->space && e->now.cursor) suggest(a->db, e->now.s, e->now.cursor, true, NULL, &a->next);
        return;
    }
    builder_suggest(&a->builder, a->db, e->now.s, e->now.cursor, &a->next);
    if (strcmp(e->now.s, t->value ? t->value : "")) ada_try(a, e->now.s);
}

bool ada_written(ada *a, bool keep)
{
    builder *b = &a->builder;
    const attribute *t = builder_attribute(b);
    if (!a->writing) return true;
    if (!keep || !t) {
        ada_let_go(a);
        return true;
    }
    if (!strcmp(t->format, "color")) {
        char colour[8] = "";
        if (a->field.now.n && !builder_colour(a->field.now.s, colour)) {
            snprintf(b->error, sizeof b->error, "%s", LOCAL(BUILDER_NO_COLOUR));
            return false;
        }
        if (strcmp(colour, t->value ? t->value : "")) ada_try(a, colour);
    }
    if (!strcmp(t->format, "sql")) {
        answer it;
        bool good;
        memset(&it, 0, sizeof it);
        ask(a->db, a->field.now.s, &it);
        good = it.good && !it.update;
        if (!good) snprintf(b->error, sizeof b->error, "%s", it.good ? LOCAL(BUILDER_ONLY_READS) : it.error);
        answer_free(&it);
        if (!good) return false;
        if (strcmp(a->field.now.s, t->value ? t->value : "")) ada_try(a, a->field.now.s);
    }
    a->writing = false;
    a->next.n = 0;
    if (b->trying) ada_keep(a);
    return true;
}

void ada_put_back(ada *a, const char *attribute)
{
    char part[160];
    ada_let_go(a);
    part_name(a, part, sizeof part);
    keep_documents(a);
    if (!builder_put_back(&a->builder, a->db, attribute)) return;
    tell(a, "part_put_back", "document:s part:s", a->builder.part.document, part);
    built(a);
}

void ada_move_field(ada *a, const char *before)
{
    char part[160], where[120] = "last";
    ada_let_go(a);
    part_name(a, part, sizeof part);
    if (before) snprintf(where, sizeof where, "before %s", before);
    keep_documents(a);
    if (!builder_move(&a->builder, a->db, before)) return;
    tell_change(a, a->builder.part.document, part, "order", where);
    built(a);
}

static void card_is_added(ada *a, const char *document)
{
    int last = -1;
    for (int i = 0; i < a->builder.n; i++) {
        const scene *s = &a->builder.scenes[i];
        if (s->kind == SCENE_CARD && !strcmp(s->document, document) && (last < 0 || atoi(s->key) > atoi(a->builder.scenes[last].key))) last = i;
    }
    if (last < 0) return;
    builder_show(&a->builder, a->db, &a->look, last, 0);
    tell(a, "card_added", "document:s card:s", document, a->builder.card.id);
}

void ada_add_card(ada *a, const char *document)
{
    char into[48];
    snprintf(into, sizeof into, "%s", document);   /* it may be of a scene that is about to be read anew */
    ada_let_go(a);
    keep_documents(a);
    if (!builder_add_card(&a->builder, a->db, into, NULL, NULL)) return;
    built(a);
    card_is_added(a, into);
}

bool ada_can_add(const ada *a)
{
    const answer *it = &a->engine.answer;
    return a->screen == SCREEN_ENGINE && a->engine.asked && it->good && !it->update && it->rows.rows && it->rows.columns;
}

void ada_make_card(ada *a)
{
    const table *t = &a->engine.answer.rows;
    const char *document = a->engine.about >= 0 && a->engine.about < a->look.n ? a->look.themes[a->engine.about].game : a->teacher->game;
    char into[48];
    if (!ada_can_add(a)) return;
    snprintf(into, sizeof into, "%s", document);
    keep_documents(a);
    if (!builder_add_card(&a->builder, a->db, into, t->names[0], a->engine.ran)) return;
    ada_build(a);
    built(a);
    card_is_added(a, into);
}

void ada_drop_card(ada *a)
{
    char id[48], document[48];
    ada_let_go(a);
    if (a->builder.scene < 0) return;
    snprintf(id, sizeof id, "%s", a->builder.card.id);
    snprintf(document, sizeof document, "%s", a->builder.part.document);
    keep_documents(a);
    if (!builder_drop_card(&a->builder, a->db)) return;
    tell(a, "card_removed", "document:s card:s", document, id);
    built(a);
}

void ada_put_all_back(ada *a, const char *document)
{
    char of[48];
    snprintf(of, sizeof of, "%s", document);       /* it may be of a scene that is about to be read anew */
    ada_let_go(a);
    keep_documents(a);
    if (!builder_put_all_back(&a->builder, a->db, of)) return;
    tell(a, "part_put_back", "document:s part:s", of, "everything");
    built(a);
}

static void tell_checkpoint(ada *a, const char *event, int documents);

void ada_gone_back(ada *a)
{
    const int went = a->went;
    a->went = 0;
    if (went) tell(a, went > 0 ? "edit_redone" : "edit_undone", "document:s steps:i", a->went_in, abs(went));
    /* And if that was over a checkpoint, it goes on from another one now. */
    if (strcmp(a->checkpoints.named, a->checkpoint_told)) tell_checkpoint(a, "checkpoint_restored", 0);
}

void ada_go_back(ada *a, int to)
{
    builder *b = &a->builder;
    const step *s = NULL, *next;
    const bool again = to > b->done;
    int which;
    ada_let_go(a);
    keep_documents(a);
    while (b->done != to && (next = again ? builder_redo(b, a->db) : builder_undo(b, a->db))) {
        s = next;
        if (s->to[0]) checkpoint_goes_on(&a->checkpoints, again ? s->to : s->from);
        else {
            a->went += again ? 1 : -1;
            snprintf(a->went_in, sizeof a->went_in, "%s", s->document);
        }
    }
    built(a);
    /* It is shown where it was done, unless that is a card that has just gone. */
    if (!s || (again && s->list)) return;
    which = builder_find(b, s->scene.kind, s->scene.document, s->scene.key);
    if (which < 0) return;
    if (which != b->scene) builder_show(b, a->db, &a->look, which, 0);
    builder_choose(b, a->db, s->kind, s->key, s->attribute);
}

/* ---- checkpoints ---- */

bool ada_has_checkpoints(const ada *a) { return a->checkpoints.log != NULL; }

static void begin_checkpoints(ada *a)
{
    char path[1200];
    if (a->winds) return;
    checkpoints_begin(&a->checkpoints, a->db, beside_log(a, "CHECKPOINTS", "x-ui.fossil", path, sizeof path));
    follow_checkpoint(a);
}

/* The log has the one that was saved or restored last, by whichever program that was. */
static void follow_checkpoint(ada *a)
{
    static const char last[] = "SELECT json_extract(properties, '$.checkpoint') FROM analytics WHERE event IN ('checkpoint_saved', 'checkpoint_restored') ORDER BY id DESC LIMIT 1";
    char *name = ada_has_checkpoints(a) ? ask_text(a->db, last, 0, NULL) : NULL;
    if (name && strcmp(name, a->checkpoints.named)) {
        checkpoint_goes_on(&a->checkpoints, name);
        memcpy(a->checkpoint_told, a->checkpoints.named, sizeof a->checkpoint_told);
    }
    free(name);
}

static void look_at_checkpoints(ada *a)
{
    if (ada_has_checkpoints(a)) checkpoints_look(&a->checkpoints, a->looked != a->changes);
    a->looked = a->changes;
}

static void tell_checkpoint(ada *a, const char *event, int documents)
{
    const checkpoints *c = &a->checkpoints;
    const int which = checkpoint_find(c, c->named);
    memcpy(a->checkpoint_told, c->named, sizeof a->checkpoint_told);
    if (which >= 0) tell(a, event, "checkpoint:s comment:s documents:i", c->list[which].name, c->list[which].comment, documents);
}

/* True if there is a new one */
static bool save_checkpoint(ada *a)
{
    checkpoints *c = &a->checkpoints;
    char before[11] = "";
    int which;
    checkpoints_look(c, true);
    if (c->base >= 0) memcpy(before, c->list[c->base].name, sizeof before);
    which = checkpoint_save(c);
    if (which < 0) snprintf(a->builder.error, sizeof a->builder.error, "%.299s", c->error);
    if (which < 0 || !strcmp(before, c->list[which].name)) return false;
    tell_checkpoint(a, "checkpoint_saved", c->list[which].parent >= 0 ? c->list[c->list[which].parent].differs : 0);
    pages_update(&a->pages);
    return true;
}

void ada_save_checkpoint(ada *a)
{
    ada_let_go(a);
    a->builder.error[0] = 0;
    if (!ada_has_checkpoints(a)) return;
    if (save_checkpoint(a)) snprintf(a->checkpoint_says, sizeof a->checkpoint_says, LOCAL(CHECKPOINT_SAVED), a->checkpoints.base + 1LL);
    else if (!a->builder.error[0]) snprintf(a->checkpoint_says, sizeof a->checkpoint_says, LOCAL(CHECKPOINT_NO_CHANGES), a->checkpoints.base + 1LL);
}

void ada_restore_checkpoint(ada *a, int which)
{
    checkpoints *c = &a->checkpoints;
    char from[11] = "", to[11];
    int documents, saved = 0;
    ada_let_go(a);
    a->builder.error[0] = 0;
    if (!ada_has_checkpoints(a) || which < 0 || which >= c->n) return;
    memcpy(to, c->list[which].name, sizeof to);
    checkpoints_look(c, true);
    if (c->changed) {
        if (!save_checkpoint(a)) return;           /* Then it stays as it is, and there is an error that says why. */
        saved = c->base + 1;
    }
    if (c->base >= 0) memcpy(from, c->list[c->base].name, sizeof from);
    which = checkpoint_find(c, to);
    if (which < 0) return;
    documents = c->list[which].differs;
    if (!strcmp(from, to)) {
        snprintf(a->checkpoint_says, sizeof a->checkpoint_says, LOCAL(CHECKPOINT_IS_CURRENT), which + 1LL);
        return;
    }
    if (documents && !builder_restore(&a->builder, a->db, from, to)) return;
    checkpoint_goes_on(c, to);
    tell_checkpoint(a, "checkpoint_restored", documents);
    built(a);
    look_at_checkpoints(a);
    if (saved) snprintf(a->checkpoint_says, sizeof a->checkpoint_says, LOCAL(CHECKPOINT_RESTORED_AND_SAVED), which + 1LL, (long long)saved);
    else snprintf(a->checkpoint_says, sizeof a->checkpoint_says, LOCAL(CHECKPOINT_RESTORED), which + 1LL);
}

static void say_no_timeline(ada *a)
{
    char said[200];
    snprintf(said, sizeof said, "%.*s", (int)strcspn(a->pages.said, "\n"), a->pages.said);
    snprintf(a->builder.error, sizeof a->builder.error, LOCAL(CHECKPOINT_NO_TIMELINE), said);
    a->checkpoint_says[0] = 0;
}

void ada_look_for_fossil(ada *a, const char *folder)
{
    pages_close(&a->pages);
    pages_begin(&a->pages, folder);
}

bool ada_has_timeline(const ada *a) { return a->pages.program[0] && a->checkpoints.path[0] && a->checkpoints.n; }

void ada_open_timeline(ada *a)
{
    ada_let_go(a);
    a->builder.error[0] = 0;
    if (!ada_has_timeline(a)) return;
    if (a->pages.line < 0) {
        fossil_for_readers(&a->checkpoints.repository);
        if (!pages_open(&a->pages, a->checkpoints.path)) {
            say_no_timeline(a);
            return;
        }
    }
    a->pages_wanted = true;
    snprintf(a->checkpoint_says, sizeof a->checkpoint_says, "%s", LOCAL(CHECKPOINT_TIMELINE_OPENS));
}

const char *ada_page(ada *a)
{
    const checkpoints *c = &a->checkpoints;
    const char *base = c->base >= 0 ? c->list[c->base].name : "";
    if (!a->pages_wanted || !a->pages.port) return NULL;
    a->pages_wanted = false;
    /* The one that the interface goes on from is marked there. */
    snprintf(a->address, sizeof a->address, "http://127.0.0.1:%d/timeline?y=ci%s%s", a->pages.port, base[0] ? "&sel1=" : "", base);
    tell(a, "timeline_opened", "checkpoint:s", base);
    return a->address;
}

/* ---- whose colours ---- */

const theme *ada_theme(const ada *a)
{
    /* Where no game is, there is the Note that is open, or else the first with something left to answer. */
    const theme *own;
    int at = a->note;
    for (int i = 0; at < 0 && i < a->course.n; i++)
        if (i == a->course.n - 1 || ada_answered(a, i) < a->course.notes[i].n) at = i;
    own = at < 0 ? look_of(&a->look, own_look(a)) : &a->dressed[at];
    /* A desk stays as it is, whatever game the windows on it are about. */
    if (own->surface != SURFACE_CARDS) return own;
    if (a->screen == SCREEN_ENGINE && a->engine.asked && a->engine.about >= 0 && a->engine.about < a->look.n) return &a->look.themes[a->engine.about];
    if (a->screen == SCREEN_EXPLORER && a->entry < a->explorer.n) return look_of(&a->look, a->explorer.list[a->entry].game);
    if (a->screen == SCREEN_SCRUBAPPED && a->page < a->wrapped.n) return look_of(&a->look, a->wrapped.list[a->page].game);
    if (a->screen == SCREEN_BUILDER && a->builder.scene >= 0) return look_of(&a->look, a->builder.scenes[a->builder.scene].document);
    return own;
}

void ada_wear(ada *a, const char *look)
{
    snprintf(a->wears, sizeof a->wears, "%s", look && look_knows(&a->look, look) ? look : "");
    read_look(a);
    a->changes++;
}
