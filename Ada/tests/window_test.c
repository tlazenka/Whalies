/*
 * Plays the game from a script, in a window that is not there: raylib's own software renderer draws it, and what is
 * drawn can be looked at, touched by what is written on it, and kept as a picture.
 *
 *     window_test SCRIPT... [--shots FOLDER]
 *
 * A line of a script is one of these, or empty, or a remark after a #:
 *
 *     size 805 536 [2]     the picture, in pixels, and how many of them are a pixel of an ordinary screen
 *     log                  begins again with a new log, in which are the games that Whaley was recorded with
 *     play                 Gray Whale as it is today is played for a moment, and logged
 *     again                begins again with the same log
 *     look beos            both desks have that look from now on; "look" alone gives them their own back
 *     speak en-XA          and that language; "speak" alone makes it English again
 *     shared               begins again with a new log, in a file that others can have as well,
 *     beside 8             and there another program plays Gray Whale for so many seconds, while the desks are open
 *     followed             the picture of that game has gone on with it, less than a second behind
 *     tap TEXT             a finger goes down on that text, and up again. The text is all of what is written there, or
 *                          part of it. "tap 2nd TEXT" is for the second that has been drawn and is just this.
 *     click TEXT           the same with the mouse
 *     user NAME            another user logs on: End Session, that name, and Start, with the mouse
 *     at 100 200           a finger at that place, in points
 *     down 100 200         a finger goes down there and stays
 *     press TEXT           a finger goes down there and stays
 *     grab TEXT            the same with the mouse
 *     shift                Shift is down until it goes up
 *     move 40 0            it goes so many points further
 *     release              it goes up
 *     mouse TEXT           the mouse goes there, or with "mouse 100 200" to that place
 *     wheel 0 -2
 *     key enter            a key of the keyboard: up, down, left, right, tab, backspace, f1, a letter, shift+enter, ...
 *     type SELECT 1        letters
 *     paste a\r\n\tb        a text from another program, with these signs for the ends of its lines and for tabs
 *     wait 20              so many frames
 *     see TEXT             it has to be on the screen, and with `not` it must not be
 *     not TEXT
 *     mark TEXT            where it is now is kept in mind,
 *     away 40 0            and since then it has to have gone so many points
 *     somebody 8 TEXT      somebody else sits down in the reading room, if they aren't there yet, and writes this line
 *     somebody at 8        or only goes to it,
 *     somebody goes        or leaves
 *     sql SELECT ...       has to be true
 *     letters SELECT ...   all letters in these rows are in the font of the desk
 *     fossil SELECT ...    and this is asked in the repository that has the checkpoints
 *     with ../fossil.sh    that program takes the place of Fossil from now on. "with" alone: there is none
 *     page TEXT            an address with that in it is opened in the browser, within a few seconds,
 *     until TEXT           and that text comes on the screen within these
 *     stays                nobody can leave from now on, as on a phone
 *     unsaved              the desks are told that their log can't be saved
 *     left                 somebody has left the program
 *     plays 0 96.5         the music is on, it is hers and not his, 1, and it has come about so far, in seconds
 *     heard G5             that key of the piano was struck last, by whoever is at the desk
 *     moment 12.5 [of 25]  the game is shown as it was so many seconds into a session. "none": it isn't shown.
 *     other 12.5 [of 25]   and beside it another stream of it as it was then
 *     goes Gray Whale      of the games that somebody has on their desktop, only this one goes on. "goes" alone: none does.
 *     shot NAME            a picture, where --shots says
 */
#define _POSIX_C_SOURCE 200809L                    /* getpid() and setenv() */

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "raylib.h"

#include "adalove_schema.h"
#include "cullen.h"
#include "event_schema.h"
#include "local.h"
#include "music.h"
#include "nocturne_mid.h"
#include "play.h"
#include "type.h"
#include "whaley_log.h"
#include "whaley_moments.h"
#include "whaley_pictures.h"
#include "whaley_play.h"
#include "whaley_script.h"
#include "clooney_play.h"
#include "whaley_tables.h"
#include "whaley_world.h"

enum { SEEN = 4000 };
typedef struct { char s[120]; float x, y, w, h; } text;

static text seen[SEEN], now[SEEN], marked;
static int seen_n, now_n;

static eventlog *the_log;
static play *game;
static music *pianos[2];                            /* hers, and his */
static input in;
static double clock_now;
static int width = 805, height = 536, failed, line_number, finger;
static char wears[48], log_file[420];              /* the look that the desks have, if it isn't their own; and where a log is that is shared */
static float density = 1;
static const char *script_path, *script_name, *shots;
static char fossil_program[600], opened[200];      /* the program that is there for Fossil, and what was opened in the browser last */

static double the_time(void *context)
{
    (void)context;
    return clock_now;
}

static void watch(const char *s, int n, float x, float y, float w, float h)
{
    if (now_n == SEEN || !n) return;
    now[now_n] = (text){"", x, y, w, h};
    snprintf(now[now_n++].s, sizeof now->s, "%.*s", n, s);
}

static void wrong(const char *what, const char *about)
{
    printf("%s:%d: %s%s\n", script_name, line_number, what, about);
    failed++;
}

/* Every command that is on the screen in any of the scripts has to be in the help about its window, with its key. */
static void not_told(const char *topic, const char *command)
{
    static char told[40][80];
    char what[80];
    int i = 0;
    snprintf(what, sizeof what, "%s: %s", topic, command);
    while (i < 40 && told[i][0] && strcmp(told[i], what)) i++;
    if (i < 40 && !strcmp(told[i], what)) return;
    if (i < 40) snprintf(told[i], sizeof told[i], "%s", what);
    wrong("this isn't in the help, or with another key: ", what);
}

static int heard, heard_pitch, heard_loud;         /* keys of the piano that were struck, and the last of them */

/* Only what a picture is taken of is drawn. The rest is played, which is much faster. */
static void frame_that(bool draw)
{
    const char *page;
    in.seconds = draw ? 0 : 1.0f / 60;
    clock_now += in.seconds;
    now_n = 0;
    if (draw) {
        BeginDrawing();
        ClearBackground(play_backdrop(game));
    }
    play_frame(game, &in, draw, true);
    if (draw) EndDrawing();
    if ((page = play_page(game))) snprintf(opened, sizeof opened, "%s", page);
    memcpy(seen, now, sizeof(text) * (size_t)now_n);
    seen_n = now_n;
    in.pressed = 0;
    in.letters[0] = 0;
    in.wheel_x = in.wheel_y = 0;
    if (play_piano_plays(game)) {
        static int16_t samples[735 * 2];
        double needle;
        if (play_seeks(game, &needle)) music_seek(pianos[play_piano(game)], needle);
        if (!draw) music_render(pianos[play_piano(game)], samples, 735);
    }
    for (double seconds; play_strikes(game, &heard_pitch, &heard_loud, &seconds);) heard++;
}

static void frame(void) { frame_that(false); }

static void frames(int n)
{
    while (n-- > 0) frame();
}

/* Another program takes its time, however fast the frames go by here. */
static void wait_for_others(void)
{
    nanosleep(&(struct timespec){0, 5000000}, NULL);
    frame();
}

/* The moments of games that have been drawn last: the one that the page is at, and the other one beside it */
static struct { int64_t session; double tick; } shown[2];
static int shown_n;

static bool show_moment(void *it, int64_t session, double tick, bool at_once, Texture2D *picture)
{
    if (shown_n < 2) {
        shown[shown_n].session = session;
        shown[shown_n].tick = tick;
    }
    shown_n++;
    return whaley_moments.show(it, session, tick, at_once, picture);
}

/* The games of whoever plays, and how many ticks each has had */
static playable games[GAMES];
static long had[GAMES];
static bool first_on(void *it, int ticks, bool music) { had[0] += ticks; return whaley_playable.on(it, ticks, music); }
static bool second_on(void *it, int ticks, bool music) { had[1] += ticks; return clooney_playable.on(it, ticks, music); }

/* "37.4", or "37.4 of 25", which is the session */
static void check_moment(const char *wanted, int which)
{
    char is[60] = "none";
    double at = 0;
    int of = 0;
    const int n = sscanf(wanted, "%lf of %d", &at, &of);
    frame();
    shown_n = 0;
    frame_that(true);
    if (shown_n > which) snprintf(is, sizeof is, "it is %.1f of %lld, and not ", shown[which].tick / 60, (long long)shown[which].session);
    if (shown_n > which ? n > 0 && fabs(shown[which].tick / 60 - at) < 0.06 && (n < 2 || shown[which].session == of) : !strcmp(wanted, "none")) return;
    wrong(shown_n > which ? is : "there is no such game to be seen: ", wanted);
}

/* None that is installed here is ever taken. */
static void look_for_fossil(void)
{
    setenv("FOSSIL", fossil_program[0] ? fossil_program : "none", 1);
    ada_look_for_fossil(play_ada(game), NULL);
}

static void open_game(void)
{
    static moments film;
    film = whaley_moments;
    film.show = show_moment;
    if (!eventlog_begin(the_log, "adalove")) wrong("no session: ", eventlog_error(the_log));
    game = play_open(the_log, NULL, true);
    if (!game) {
        printf("the game does not open\n");
        exit(1);
    }
    play_with(game, pianos[0]);
    look_for_fossil();
    play_pictures(game, whaley_pictures, WHALEY_PICTURES);
    play_map(game, whaley_tiles, WHALEY_TILES);
    play_moments(game, &film, true);
    play_world(game, &whaley_world_scene);
    play_scripts(game, &whaley_scripting);
    play_colleague(game, &countee_cullen, pianos[1]);
    games[0] = whaley_playable;
    games[0].on = first_on;
    games[1] = clooney_playable;
    games[1].on = second_on;
    for (int i = 0; i < GAMES; i++) play_player(game, &games[i]);
    if (wears[0]) play_wear(game, wears);
    play_size(game, (float)width, (float)height, density);
    play_high(game, (float)GetScreenHeight());
    memset(&in, 0, sizeof in);
    in.mouse_x = in.mouse_y = -100;
    frames(2);
}

static void close_game(void)
{
    if (!game) return;
    if (ask_number(eventlog_sqlite(the_log), "SELECT count(*) FROM misfit", -1)) wrong("events that are not as their document says", "");
    play_close(game);
    game = NULL;
    eventlog_end(the_log);
}

/* ---- the reading room ---- */

static char room_file[400], fossil_file_name[440], saved_game[440];
static room somebody;                              /* who else is there */
static double room_clock;

/* It is a file, as there is no other way for two to be in it, and every log has a new one. So it has of its checkpoints. */
static void new_room(void)
{
    static const char *const ends[] = {"", "-wal", "-shm"};
    room_leave(&somebody);
    remove(fossil_file_name);
    remove(saved_game);
    for (int i = 0; i < 3; i++) {
        char file[420];
        snprintf(file, sizeof file, "%s%s", room_file, ends[i]);
        remove(file);
    }
}

static void do_somebody(const char *what)
{
    int line = 0, n = 0;
    if (!strcmp(what, "goes")) {
        room_leave(&somebody);
        return;
    }
    if (!somebody.db && !room_enter(&somebody, room_file, eventlog_sqlite(the_log), countee_cullen.teaches.sets, "")) {
        wrong("nobody can come into the reading room", "");
        return;
    }
    room_look(&somebody, room_clock += 1);
    if (sscanf(what, "at %d", &line) == 1) room_go(&somebody, line);
    else if (sscanf(what, "%d %n", &line, &n) == 1 && line > 0 && line <= somebody.text.n) {
        const room_line *l = &somebody.lines[line - 1];
        char was[ROOM_LINE * 2];
        snprintf(was, sizeof was, "%s", l->text);
        if (room_write(&somebody, line, l->version, was, what + n) != ROOM_WRITTEN) wrong("somebody couldn't write: ", what);
    } else wrong("somebody does what? ", what);
}

static void remove_log(void)
{
    static const char *const ends[] = {"", "-wal", "-shm"};
    for (int i = 0; i < 3; i++) {
        char file[440];
        snprintf(file, sizeof file, "%s%s", log_file, ends[i]);
        remove(file);
    }
}

static void new_log(bool shared)
{
    char error[300] = "";
    close_game();
    new_room();
    eventlog_close(the_log);
    remove_log();
    the_log = whaley_log_open(shared ? log_file : NULL, error, sizeof error);
    if (!the_log) {
        printf("there is no log: %s\n", error);
        exit(1);
    }
    clock_now = (double)ask_number(eventlog_sqlite(the_log), "SELECT max(ended_at) + 60 FROM session", 0);
    eventlog_clock(the_log, the_time, NULL);
    if (!eventlog_describe(the_log, "event", event_schema) || !eventlog_describe(the_log, "adalove", adalove_schema)) exit(1);
    if (!whaley_tables(eventlog_sqlite(the_log))) exit(1);
    open_game();
}

/* Somebody plays Gray Whale, with the look that it has today: up level 1, with a tap now and then where the whale is. */
static void play_whaley(void)
{
    static session s;
    const whaley_config cfg = {320, 568, 1, WHALEY_MODE_EXTRA_BOUNCE, NULL, 0, whaley_current_titles};
    close_game();
    memset(&s, 0, sizeof s);
    session_start(&s, &cfg, true, false);
    whaley_log_watch(the_log, &s, &cfg);
    session_tell(&s);
    for (int i = 0; i < 60 * 60; i++) {
        whaley_level_view v;
        clock_now += 1.0 / 60;
        session_refresh(&s);
        if (i % 45 || !whaley_level_views(s.game, &v, 1)) continue;
        session_touch(&s, 'b', v.x + v.layer_x + (i / 45 % 3 - 1) * 14, 568 - (v.y + v.layer_y) + 22);
        session_touch(&s, 'e', 0, 0);
    }
    eventlog_end(the_log);
    session_end(&s);
    open_game();
}

static double beside_behind;                       /* ticks */

/* The same, by another program that has the log open, too: what happens there is seen here while it happens. */
static void play_next_to_it(int seconds)
{
    static session s;
    const whaley_config cfg = {320, 568, 1, WHALEY_MODE_EXTRA_BOUNCE, NULL, 0, whaley_current_titles};
    char error[300] = "";
    eventlog *other = whaley_log_open(log_file, error, sizeof error);
    if (!other) {
        wrong("nobody else can open the log: ", error);
        return;
    }
    eventlog_clock(other, the_time, NULL);
    beside_behind = 0;
    memset(&s, 0, sizeof s);
    session_start(&s, &cfg, true, false);
    whaley_log_watch(other, &s, &cfg);
    session_tell(&s);
    for (int i = 0; i < 60 * seconds; i++) {
        whaley_level_view v;
        frame();
        session_refresh(&s);
        if (i >= 180 && i % 30 == 0) {
            shown_n = 0;
            frame_that(true);
            beside_behind = !shown_n || shown[0].session != ask_number(eventlog_sqlite(the_log), "SELECT max(id) FROM session", 0) ? 1e9
                            : fmax(beside_behind, (double)s.refreshes - shown[0].tick);
        }
        if (i % 45 || !whaley_level_views(s.game, &v, 1)) continue;
        session_touch(&s, 'b', v.x + v.layer_x + (i / 45 % 3 - 1) * 14, 568 - (v.y + v.layer_y) + 22);
        session_touch(&s, 'e', 0, 0);
    }
    if (eventlog_error(other)[0]) wrong("the other program couldn't write: ", eventlog_error(other));
    eventlog_close(other);
    session_end(&s);
}

/* Where a text is: the last that is just this, or else the last that it is a part of. What is drawn last is on top. */
static const text *find(const char *s, bool must)
{
    static text one;
    int which = 0, k = 0;
    const text *found = NULL;
    if (isdigit((unsigned char)s[0]) && isalpha((unsigned char)s[1]) && isalpha((unsigned char)s[2]) && s[3] == ' ') {
        which = s[0] - '0';
        s += 4;
    }
    if (which) {
        for (int i = 0; i < seen_n && !found; i++)
            if (!strcmp(seen[i].s, s) && ++k == which) found = &seen[i];
    } else {
        for (int i = 0; i < seen_n; i++)
            if (!strcmp(seen[i].s, s)) found = &seen[i];
        for (int i = 0; i < seen_n && !found; i++)
            if (strstr(seen[i].s, s)) found = &seen[i];
    }
    if (!found) {
        if (must) {
            wrong("there is no such text on the screen: ", s);
            printf("  but there is:");
            for (int i = 0; i < seen_n && i < 60; i++) printf(" [%s]", seen[i].s);
            printf("\n");
        }
        return NULL;
    }
    one = *found;
    return &one;
}

static float zoom(void) { return play_zoom(game); }

static void go_down(float x, float y, int id)
{
    in.contacts[0] = (contact){id, x * zoom(), y * zoom()};
    in.down = 1;
    if (id < 0) {
        in.mouse_x = x * zoom();
        in.mouse_y = y * zoom();
    }
    frame();
}

static void go_up(void)
{
    in.down = 0;
    frame();
    in.shift = false;
    in.mouse_x = in.mouse_y = -100;
}

static void touch(const char *s, bool mouse)
{
    const text *t = find(s, true);
    if (!t) return;
    go_down(t->x + t->w / 2, t->y + t->h / 2, mouse ? -1 : ++finger);
    frame();
    go_up();
    frame();
}

static void press_key(char *name)
{
    static const struct { const char *name; int key; } names[] = {
        {"enter", KEY_ENTER}, {"tab", KEY_TAB}, {"backspace", KEY_BACKSPACE}, {"delete", KEY_DELETE}, {"left", KEY_LEFT}, {"right", KEY_RIGHT},
        {"up", KEY_UP}, {"down", KEY_DOWN}, {"home", KEY_HOME}, {"end", KEY_END}, {"escape", KEY_ESCAPE}, {"space", KEY_SPACE}, {"slash", KEY_SLASH}, {"comma", KEY_COMMA}, {"period", KEY_PERIOD},
        {"f1", KEY_F1}, {"f2", KEY_F2}, {"f3", KEY_F3}, {"f4", KEY_F4}, {"f5", KEY_F5}, {"f6", KEY_F6}, {"f7", KEY_F7}, {"f8", KEY_F8}, {"f9", KEY_F9}, {"f10", KEY_F10}, {"pageup", KEY_PAGE_UP}, {"pagedown", KEY_PAGE_DOWN}};
    int key = 0;
    char *plus;
    while ((plus = strchr(name, '+')) && plus != name) {
        *plus = 0;
        if (!strcmp(name, "shift")) in.shift = true;
        if (!strcmp(name, "control")) in.control = true;
        name = plus + 1;
    }
    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        if (!strcmp(names[i].name, name)) key = names[i].key;
    if (!key && strlen(name) == 1) key = toupper((unsigned char)name[0]);
    if (!key) wrong("no such key: ", name);
    in.keys[in.pressed++] = key;
    frame();
    in.shift = in.control = false;
}

static void shot(const char *name)
{
    char path[400];
    Image picture;
    unsigned char *bytes;
    frame_that(true);
    if (!shots) return;
    snprintf(path, sizeof path, "%s/%s.png", shots, name);
    /* The software renderer of raylib 6.2 gives its picture upside down, and with red and blue the other way round. */
    picture = LoadImageFromScreen();
    ImageFlipVertical(&picture);
    ImageCrop(&picture, (Rectangle){0, 0, (float)width, (float)height});
    bytes = picture.data;
    for (int i = 0; i < width * height; i++) {
        const unsigned char red = bytes[i * 4 + 2];
        bytes[i * 4 + 2] = bytes[i * 4];
        bytes[i * 4] = red;
    }
    ExportImage(picture, path);
    UnloadImage(picture);
}

/* A letter that no font has would leave a gap, or a box. */
static void look_at_letters(const char *sql)
{
    enum { ALL = 0x3000 };
    static bool seen[ALL];
    sqlite3_stmt *st = NULL;
    int rows = 0;
    memset(seen, 0, sizeof seen);
    if (sqlite3_prepare_v2(eventlog_sqlite(the_log), sql, -1, &st, NULL) == SQLITE_OK)
        for (; sqlite3_step(st) == SQLITE_ROW; rows++)
            for (int i = 0; i < sqlite3_column_count(st); i++)
                for (const char *s = (const char *)sqlite3_column_text(st, i); s && *s;) {
                    int letter = 0;
                    s += type_next(s, &letter);
                    if (letter <= 0x20 || (letter < ALL && seen[letter])) continue;
                    if (letter < ALL) seen[letter] = true;
                    if (!type_has(FACE_TEXT, letter)) wrong("no font has a letter of this: ", (const char *)sqlite3_column_text(st, i));
                }
    sqlite3_finalize(st);
    if (!rows) wrong("there are no rows: ", sql);
}

static void do_line(char *line)
{
    char *rest = line + strcspn(line, " ");
    const bool has = *rest != 0;
    if (has) *rest++ = 0;
    if (!strcmp(line, "size")) {
        float d = 1;
        int w = 0, h = 0;
        if (sscanf(rest, "%d %d %f", &w, &h, &d) < 2 || w < 1 || h < 1) wrong("size of what?", "");
        else if (w > GetScreenWidth() || h > GetScreenHeight()) wrong("so large a picture is not made here: ", rest);
        else {
            width = w;
            height = h;
            density = d;
        }
        if (game) {
            play_size(game, (float)width, (float)height, density);
            play_high(game, (float)GetScreenHeight());
        }
        frames(2);
    } else if (!strcmp(line, "log")) new_log(false);
    else if (!strcmp(line, "shared")) new_log(true);
    else if (!strcmp(line, "beside")) play_next_to_it(atoi(rest));
    else if (!strcmp(line, "followed")) {
        char how[60];
        snprintf(how, sizeof how, "%.0f ticks behind it", beside_behind);
        if (beside_behind <= 0 || beside_behind > 60) wrong("the picture hasn't gone on with the game: ", how);
    }
    else if (!strcmp(line, "play")) play_whaley();
    else if (!strcmp(line, "again")) {
        close_game();
        open_game();
    } else if (!strcmp(line, "look")) {
        snprintf(wears, sizeof wears, "%s", has ? rest : "");
        play_wear(game, wears[0] ? wears : NULL);
        frames(40);
    } else if (!strcmp(line, "speak")) {
        local_speak(has ? rest : "en");
        frames(2);
    } else if (!strcmp(line, "tap")) touch(rest, false);
    else if (!strcmp(line, "click")) touch(rest, true);
    else if (!strcmp(line, "at")) {
        float x = 0, y = 0;
        sscanf(rest, "%f %f", &x, &y);
        go_down(x, y, ++finger);
        go_up();
    } else if (!strcmp(line, "down")) {
        float x = 0, y = 0;
        sscanf(rest, "%f %f", &x, &y);
        go_down(x, y, ++finger);
    } else if (!strcmp(line, "press")) {
        const text *t = find(rest, true);
        if (t) go_down(t->x + t->w / 2, t->y + t->h / 2, ++finger);
    } else if (!strcmp(line, "grab")) {
        const text *t = find(rest, true);
        if (t) go_down(t->x + t->w / 2, t->y + t->h / 2, -1);
    } else if (!strcmp(line, "move")) {
        float x = 0, y = 0;
        sscanf(rest, "%f %f", &x, &y);
        for (int i = 0; i < 6; i++) {
            in.contacts[0].x += x / 6 * zoom();
            in.contacts[0].y += y / 6 * zoom();
            if (in.contacts[0].id < 0) {
                in.mouse_x = in.contacts[0].x;
                in.mouse_y = in.contacts[0].y;
            }
            frame();
        }
    } else if (!strcmp(line, "shift")) in.shift = true;
    else if (!strcmp(line, "release")) go_up();
    else if (!strcmp(line, "wheel")) {
        sscanf(rest, "%f %f", &in.wheel_x, &in.wheel_y);
        frame();
    } else if (!strcmp(line, "mouse")) {
        float x = 0, y = 0;
        char more;
        const bool place = sscanf(rest, "%f %f%c", &x, &y, &more) == 2;
        const text *t = place ? NULL : find(rest, true);
        if (place) {
            in.mouse_x = x * zoom();
            in.mouse_y = y * zoom();
        } else if (t) {
            in.mouse_x = (t->x + t->w / 2) * zoom();
            in.mouse_y = (t->y + t->h / 2) * zoom();
        }
        frame();
    } else if (!strcmp(line, "key")) press_key(rest);
    else if (!strcmp(line, "paste")) {
        char *to = rest;
        for (const char *from = rest; *from; from++) {
            const char *which = *from == '\\' && from[1] ? strchr("rnt", from[1]) : NULL;
            *to++ = which ? *which == 'r' ? '\r' : *which == 'n' ? '\n' : '\t' : *from;
            from += which != NULL;
        }
        *to = 0;
        play_paste(game, rest);
        frame();
    }
    else if (!strcmp(line, "type")) {
        for (const char *s = rest; *s; s++) {
            in.letters[0] = *s;
            in.letters[1] = 0;
            frame();
        }
    } else if (!strcmp(line, "wait")) frames(atoi(rest));
    else if (!strcmp(line, "see")) find(rest, true);
    else if (!strcmp(line, "not")) {
        if (find(rest, false)) wrong("this is on the screen: ", rest);
    } else if (!strcmp(line, "mark")) {
        const text *t = find(rest, true);
        if (t) marked = *t;
        if (t && isdigit((unsigned char)rest[0]) && rest[1] && rest[2] && rest[3] == ' ') snprintf(marked.s, sizeof marked.s, "%s", rest);     /* the same one of several */
    } else if (!strcmp(line, "away")) {
        const text *t = find(marked.s, true);
        float x = 0, y = 0;
        char where[80];
        sscanf(rest, "%f %f", &x, &y);
        if (!t) return;
        snprintf(where, sizeof where, "%.1f %.1f, and not %s", t->x - marked.x, t->y - marked.y, rest);
        if (fabsf(t->x - marked.x - x) > 1 || fabsf(t->y - marked.y - y) > 1) wrong("it has gone ", where);
    } else if (!strcmp(line, "somebody")) do_somebody(rest);
    else if (!strcmp(line, "letters")) look_at_letters(rest);
    else if (!strcmp(line, "sql")) {
        if (ask_number(eventlog_sqlite(the_log), rest, 0) == 0) wrong("not so: ", rest);
    } else if (!strcmp(line, "fossil")) {
        sqlite3 *db = NULL;
        if (sqlite3_open_v2(fossil_file_name, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK || ask_number(db, rest, 0) == 0) wrong("not so there: ", rest);
        sqlite3_close(db);
    } else if (!strcmp(line, "with")) {
        if (*rest) snprintf(fossil_program, sizeof fossil_program, "%.*s%s", *rest == '/' ? 0 : (int)(script_name - script_path), script_path, rest);
        else fossil_program[0] = 0;
        look_for_fossil();
        frames(2);
    } else if (!strcmp(line, "page")) {
        for (int i = 0; i < 1000 && !opened[0]; i++) wait_for_others();
        if (!strstr(opened, rest)) wrong("this is opened in the browser: ", opened);
        opened[0] = 0;
    } else if (!strcmp(line, "until")) {
        for (int i = 0; i < 1000 && !find(rest, false); i++) wait_for_others();
        find(rest, true);
    } else if (!strcmp(line, "user")) {
        char name[80];
        snprintf(name, sizeof name, "click %s", rest);
        do_line((char[]){"click End Session"});
        frames(2);
        do_line(name);
        do_line((char[]){"click Start"});
        frames(2);
    } else if (!strcmp(line, "stays")) {
        play_stays(game);
        frames(2);
    } else if (!strcmp(line, "unsaved")) {
        play_tell(game, LOCAL(SAYS_NOT_SAVED));
        frames(2);
    } else if (!strcmp(line, "left")) {
        if (!play_over(game)) wrong("nobody has left", "");
    } else if (!strcmp(line, "plays")) {
        int which = 0;
        double at = 0;
        char where[80];
        sscanf(rest, "%d %lf", &which, &at);
        snprintf(where, sizeof where, "%s%d %.1f, and not %s", play_piano_plays(game) ? "" : "nothing, ", play_piano(game), music_at(pianos[play_piano(game)]), rest);
        if (!play_piano_plays(game) || play_piano(game) != which || fabs(music_at(pianos[which]) - at) > 0.6) wrong("it plays ", where);
    } else if (!strcmp(line, "heard")) {
        const char *s = rest;
        if (!heard || heard_pitch != tunes_pitch(&s)) wrong("this key wasn't struck last: ", rest);
    } else if (!strcmp(line, "moment")) check_moment(rest, 0);
    else if (!strcmp(line, "other")) check_moment(rest, 1);
    else if (!strcmp(line, "goes")) {
        long before[GAMES];
        memcpy(before, had, sizeof before);
        frames(10);
        for (int i = 0; i < GAMES; i++) {
            const bool goes = had[i] > before[i];
            if (goes != (has && !strcmp(rest, local_of(games[i].name)))) wrong(goes ? "this game goes on: " : "this game stands still: ", local_of(games[i].name));
        }
    } else if (!strcmp(line, "shot")) shot(rest);
    else wrong("no such line: ", line);
}

static void play_script(const char *path)
{
    char line[600];
    FILE *f = fopen(path, "r");
    script_path = path;
    script_name = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
    line_number = 0;
    if (!f) {
        wrong("can't be read: ", path);
        return;
    }
    while (fgets(line, sizeof line, f)) {
        char *begin = line, *remark = strstr(line, " #");
        line_number++;
        if (remark) *remark = 0;
        while (isspace((unsigned char)*begin)) begin++;
        for (size_t n = strlen(begin); n && isspace((unsigned char)begin[n - 1]);) begin[--n] = 0;
        if (*begin && *begin != '#') do_line(begin);
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    int scripts = 0;
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--shots") && i + 1 < argc) shots = argv[++i];
    snprintf(room_file, sizeof room_file, "%s/ada-window-test-%d.sqlite", getenv("TMPDIR") && *getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    setenv("READING_ROOM", room_file, 1);
    snprintf(fossil_file_name, sizeof fossil_file_name, "%s-x-ui.fossil", room_file);
    setenv("CHECKPOINTS", fossil_file_name, 1);
    snprintf(saved_game, sizeof saved_game, "%s-whaley.sav", room_file);
    setenv("WHALEY_SAVE", saved_game, 1);
    snprintf(log_file, sizeof log_file, "%s-log", room_file);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1612, 1688, "Ada Lovelace teaches SQL");
    type_watch(watch);
    play_watch_help(not_told);
    pianos[0] = music_open(nocturne_mid, nocturne_mid_size, 44100);
    pianos[1] = music_open(countee_cullen.teaches.tunes[0]->midi, countee_cullen.teaches.tunes[0]->size, 44100);
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--shots")) {
            i++;
            continue;
        }
        width = 805;
        height = 536;
        density = 1;
        wears[0] = 0;
        new_log(false);
        play_script(argv[i]);
        scripts++;
    }
    close_game();
    new_room();
    eventlog_close(the_log);
    remove_log();
    for (int i = 0; i < 2; i++) music_close(pianos[i]);
    CloseWindow();
    printf("%d scripts, %d failed\n", scripts, failed);
    return failed || !scripts;
}
