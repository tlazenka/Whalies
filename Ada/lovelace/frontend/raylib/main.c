/*
 * Ada Lovelace teaches SQL, in a window.
 *
 *     adalove [--log FILE] [--user NAME] [--room] [--stream] [--music] [--script] [--look NAME] [--language CODE] [--mute] [--size WIDTH HEIGHT] [--frames N] [--shot FILE.png]
 *     adalove [--log FILE] --ask SQL [--every SECONDS]
 *
 *     --log FILE     the event log that it looks at and writes to: an SQLite file, which is made if it isn't there.
 *                    Without it that is events.sqlite in
 *                        ~/Library/Application Support/Ada Lovelace teaches SQL      on a Mac, and
 *                        ~/.local/state/adalove (or $XDG_STATE_HOME/adalove)         on Linux.
 *                    ADALOVE_LOG in the environment does the same. "none" keeps nothing.
 *     --user NAME    begins as that user, such as "Ada Lovelace", or "ada". Without it that is Ada. End Session leads to the others: logon.c
 *     --room         begins in the reading room, if somebody teaches here who has one. Whoever has the same log is at the same table, and
 *                    READING_ROOM in the environment names another file for it.
 *     --stream       begins with the events of the log as documents in order of time. What another program adds to it comes in at once.
 *     --music        begins with the music, note by note
 *     --script       begins with a script, if the game that she comes with has a language for that
 *     --look NAME    the look of another document of the table ui for as long as this is open, such as "beos"
 *     --language CODE
 *                    the language of what is written on the desks, such as "de". Without it that is what LC_ALL, LC_MESSAGES or LANG says.
 *                    There is only English so far, and "en-XA" for tests: local.h
 *     --mute         no sound at all. The note in the bar at the top switches the music.
 *     --size W H     how large the window is when it opens
 *     --frames N     leaves after so many frames, and
 *     --shot FILE    makes a picture of the last: for tests
 *     --ask SQL      opens no window. It asks the log this, and writes what it gives, with a tab between two values: core/tell.h.
 *     --every S      asks it again every so many seconds, until somebody stops it
 *
 * While it is played, anybody can ask, and change what the game looks like:
 *
 *     adalove --ask "SELECT time, line FROM story"
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"

#include "local.h"
#include "tell.h"
#include "visit.h"
#if defined(PLATFORM_UIKIT)
#include "uikit.h"
#elif defined(PLATFORM_WEB)
#include "page.h"
#endif

/* Whose program it is: visit.c has more about both */
#ifdef ADA_HOST
#include ADA_HOST
#endif
#ifdef ADA_GAME
#include ADA_GAME
#else
#define ada_game_program "adalove"
#endif

#if defined(PLATFORM_UIKIT) || defined(PLATFORM_WEB)
/* There UIKit or the browser has the loop, and calls for each frame. */
static visit *open;
static bool rests;

static void frame(void)
{
    const bool hidden = IsWindowHidden();
    if (!visit_frame(open, NULL)) CloseWindow();
    if (hidden && !rests) visit_rest(open);
    rests = hidden;
}
#endif

#ifdef PLATFORM_UIKIT
static void leave(void)
{
    visit_close(open);
    if (IsAudioDeviceReady()) CloseAudioDevice();
    if (IsWindowReady()) CloseWindow();
}
#endif

int main(int argc, char **argv)
{
    const char *path = NULL, *shot = NULL, *look = NULL, *language = NULL, *user = NULL;
#ifndef ADA_HOST
    const char *sql = NULL;
    double every = 0;
#endif
    long frames = -1;
    int wide = VISIT_WIDE, high = VISIT_HIGH, status = 1;
    bool mute = false, room = false, stream = false, notes = false, script = false;
    visit *v;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--log") && i + 1 < argc) path = argv[++i];
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--mute")) mute = true;
        else if (!strcmp(argv[i], "--user") && i + 1 < argc) user = argv[++i];
        else if (!strcmp(argv[i], "--room")) room = true;
        else if (!strcmp(argv[i], "--stream")) stream = true;
        else if (!strcmp(argv[i], "--music")) notes = true;
        else if (!strcmp(argv[i], "--script")) script = true;
        else if (!strcmp(argv[i], "--look") && i + 1 < argc) look = argv[++i];
        else if (!strcmp(argv[i], "--language") && i + 1 < argc) language = argv[++i];
#ifndef ADA_HOST
        else if (!strcmp(argv[i], "--ask") && i + 1 < argc) sql = argv[++i];
        else if (!strcmp(argv[i], "--every") && i + 1 < argc) every = atof(argv[++i]);
#endif
        else if (!strcmp(argv[i], "--size") && i + 2 < argc) {
            wide = atoi(argv[++i]);
            high = atoi(argv[++i]);
        } else if (!strncmp(argv[i], "-NS", 3) || !strncmp(argv[i], "-Apple", 6)) {
            i++;                                   /* Xcode's and macOS's: a setting for Cocoa, and its value */
        } else {
            fprintf(stderr, "%s [--log FILE] [--user NAME] [--room] [--stream] [--music] [--script] [--look NAME] [--language CODE] [--mute] [--size WIDTH HEIGHT] [--frames N] [--shot FILE.png]\n"
                            "%s [--log FILE] --ask SQL [--every SECONDS]\n", ada_game_program, ada_game_program);
            return 2;
        }
    }
    local_speak(language);
#ifndef ADA_HOST
    if (sql) {
        eventlog *log = visit_log(path);
        status = log ? tell(eventlog_sqlite(log), sql, every, stdout) : 1;
        eventlog_close(log);
        return status;
    }
#endif
    SetTraceLogLevel(LOG_WARNING);
#ifndef PLATFORM_WEB                               /* There the page has a size, and a frame its time: page.h */
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_VSYNC_HINT);
#endif
    InitWindow(wide, high, LOCAL(DESK_ADA));
#ifndef ADA_HOST
    if (!IsWindowReady()) {
        fprintf(stderr, "No window can be opened.\n");
        return 1;
    }
    SetWindowMinSize(VISIT_LEAST_WIDE, VISIT_LEAST_HIGH);
#endif
    SetExitKey(KEY_NULL);
#ifndef PLATFORM_WEB
    SetTargetFPS(60);
#endif
    if (!mute) InitAudioDevice();
    v = visit_open(path);
    if (v) {
#ifdef ada_game_beside
        play_player(visit_play(v), ada_game_beside);       /* another game for whoever plays */
#endif
        if (look) play_wear(visit_play(v), look);
        if (stream) play_show_stream(visit_play(v));
        if (notes) play_show_music(visit_play(v));
        if (script) play_show_script(visit_play(v));
        if (room) play_go_to_room(visit_play(v));
        if (user && !play_log_on(visit_play(v), user)) fprintf(stderr, "There is no user %s.\n", user);
#ifdef PLATFORM_UIKIT
        if (!uikit_ends()) play_stays(visit_play(v));
        open = v;
        uikit_main_loop(frame, leave);
        return 0;
#endif
#ifdef PLATFORM_WEB
        play_stays(visit_play(v));                 /* A page has no end of its own. */
        open = v;
        page_main_loop(frame);
        return 0;
#endif
        while (!WindowShouldClose() && frames != 0 && visit_frame(v, frames == 1 ? shot : NULL))
            if (frames > 0) frames--;
        visit_close(v);
        status = 0;
    }
    if (!mute) CloseAudioDevice();
    CloseWindow();
    return status;
}
