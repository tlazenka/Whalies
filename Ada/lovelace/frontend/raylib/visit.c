/*
 * The desks in a window that is there already (see visit.h).
 */
#if !defined(_POSIX_C_SOURCE) && !defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "visit.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "raylib.h"

#include "adalove_schema.h"
#include "event_schema.h"
#include "sound.h"
#ifdef PLATFORM_WEB
#include "page.h"
#endif

/* A host that has this game among others has one log for them all, and may play a part of it again. It says so in a
 * header, which it names in ADA_HOST:
 *
 *     eventlog *ada_host_log(void);           with a session of 'adalove', which the host begins, ends and ticks
 *     int64_t ada_host_horizon(void);         the last event that there is for this frame
 *     bool ada_host_live(void);               false while something is played again
 *     float ada_host_density(void);           as in play_size() */
#ifdef ADA_HOST
#include ADA_HOST
#endif

/* A game that she comes with, in a program of her own, has its log already. It says in a header, which it names in ADA_GAME:
 *
 *     ada_game_program                                                       what the program is called: "whaley-ada"
 *     const char *ada_game_path(void);                                       where the log is, or NULL for none
 *     eventlog *ada_game_open(const char *path, char *error, size_t size);   as eventlog_open(), with all that the game has for it
 *
 * and if it has them, also
 *
 *     ada_game_pictures                                                      the arguments of play_pictures() after the first,
 *     ada_game_map                                                           those of play_map(),
 *     ada_game_moments                                                       the second of play_moments(),
 *     ada_game_world                                                         that of play_world(),
 *     ada_game_scripts                                                       that of play_scripts(),
 *     ada_game_colleague                                                     that of play_colleague(),
 *     ada_game_player                                                        that of play_player(), and
 *     bool ada_game_tables(sqlite3 *log);                                    which adds tables that aren't in the file, but are worked out */
#ifdef ADA_GAME
#include ADA_GAME
#else
#define ada_game_program "adalove"
#define ada_game_open eventlog_open
#endif

struct visit {
    eventlog *log;
    play *game;
    float wide, high, dense;                       /* as the picture was the last time */
    int64_t tick;
    input in;
    char trouble[200];
};

/* ---- where the log is ---- */

#if !defined(ADA_HOST) && !defined(ADA_GAME)
static bool make_folder(const char *path)
{
    char part[700];
    snprintf(part, sizeof part, "%s", path);
    for (char *p = part + 1;; p++) {
        const char c = *p;
        if (c && c != '/') continue;
        *p = 0;
        if (mkdir(part, 0755) && errno != EEXIST) return false;
        *p = c;
        if (!c) return true;
    }
}

static const char *ada_game_path(void)
{
    static char kept[800];
    char folder[700] = "";
    const char *home = getenv("HOME"), *path = getenv("ADALOVE_LOG");
    if (!path && home) {
#ifdef __APPLE__
        snprintf(folder, sizeof folder, "%s/Library/Application Support/Ada Lovelace teaches SQL", home);
#else
        const char *state = getenv("XDG_STATE_HOME");
        if (state && state[0] == '/') snprintf(folder, sizeof folder, "%s/adalove", state);
        else snprintf(folder, sizeof folder, "%s/.local/state/adalove", home);
#endif
        make_folder(folder);
        snprintf(kept, sizeof kept, "%s/events.sqlite", folder);
        path = kept;
    }
    return path;
}
#endif

#ifndef ADA_HOST
static eventlog *own_log(const char *path, char *trouble, size_t size)
{
    char why[300] = "";
    eventlog *log;
    if (!path) path = ada_game_path();
    if (path && strcmp(path, "none")) {
        log = ada_game_open(path, why, sizeof why);
        if (log) return log;
        fprintf(stderr, "%s\n", why);
        snprintf(trouble, size, "%s", LOCAL(SAYS_NOT_SAVED));
    }
    return ada_game_open(NULL, NULL, 0);
}

eventlog *visit_log(const char *path)
{
    static const tune *const music[] = {&ada_nocturne, NULL};
    char why[300] = "";
    eventlog *log;
    if (!path) path = ada_game_path();
    log = ada_game_open(path && strcmp(path, "none") ? path : NULL, why, sizeof why);
    if (!log) {
        fprintf(stderr, "%s\n", why);
        return NULL;
    }
#ifdef ada_game_tables
    ada_game_tables(eventlog_sqlite(log));
#endif
    tunes_beside(eventlog_sqlite(log), music, false, NULL);
    return log;
}
#endif

/* ---- what somebody does ---- */

static void add_letter(input *in, int codepoint)
{
    const size_t n = strlen(in->letters);
    char *p = in->letters + n;
    if (n + 5 > sizeof in->letters || codepoint < 0x20) return;
    if (codepoint < 0x80) *p++ = (char)codepoint;
    else if (codepoint < 0x800) {
        *p++ = (char)(0xc0 | codepoint >> 6);
        *p++ = (char)(0x80 | (codepoint & 0x3f));
    } else if (codepoint < 0x10000) {
        *p++ = (char)(0xe0 | codepoint >> 12);
        *p++ = (char)(0x80 | (codepoint >> 6 & 0x3f));
        *p++ = (char)(0x80 | (codepoint & 0x3f));
    } else {
        *p++ = (char)(0xf0 | codepoint >> 18);
        *p++ = (char)(0x80 | (codepoint >> 12 & 0x3f));
        *p++ = (char)(0x80 | (codepoint >> 6 & 0x3f));
        *p++ = (char)(0x80 | (codepoint & 0x3f));
    }
    *p = 0;
}

static void collect(input *in, float ratio)
{
    static const int keys[] = {KEY_ENTER, KEY_KP_ENTER, KEY_TAB, KEY_BACKSPACE, KEY_DELETE, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_HOME, KEY_END,
                               KEY_PAGE_UP, KEY_PAGE_DOWN, KEY_ESCAPE, KEY_SPACE, KEY_SLASH, KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10,
                               KEY_A, KEY_C, KEY_E, KEY_F, KEY_L, KEY_M, KEY_N, KEY_P, KEY_S, KEY_T, KEY_V, KEY_X, KEY_Y, KEY_Z, KEY_COMMA, KEY_PERIOD};
    const int fingers = GetTouchPointCount();
    const Vector2 mouse = GetMousePosition(), wheel = GetMouseWheelMoveV();
    memset(in, 0, sizeof *in);
    in->seconds = GetFrameTime();
    in->away = !IsWindowFocused() || IsWindowHidden();
    in->mouse_x = mouse.x * ratio;
    in->mouse_y = mouse.y * ratio;
    in->wheel_x = wheel.x;
    in->wheel_y = wheel.y;
#ifdef PLATFORM_WEB
    page_scrolled(&in->wheel_x, &in->wheel_y);     /* raylib has whole steps from there, and so a trackpad would go much too far */
#endif
    for (int i = 0; i < fingers && in->down < CONTACTS; i++) {
        const Vector2 at = GetTouchPosition(i);
        const int id = GetTouchPointId(i);
        in->contacts[in->down++] = (contact){id < 0 ? i : id, at.x * ratio, at.y * ratio};
    }
    if (!fingers && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) in->contacts[in->down++] = (contact){-1, in->mouse_x, in->mouse_y};
    in->shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    in->control = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) || IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
    in->alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
    for (size_t i = 0; i < sizeof keys / sizeof *keys && in->pressed < PRESSED; i++)
        if (IsKeyPressed(keys[i]) || IsKeyPressedRepeat(keys[i])) in->keys[in->pressed++] = keys[i];
    for (int c = GetCharPressed(); c; c = GetCharPressed()) add_letter(in, c);
}

/* The picture's pixels, and how many of them are a point of the screen, in which the mouse is counted */
static void measure(float *width, float *height, float *density, float *ratio)
{
#ifdef ADA_HOST
    *width = (float)GetScreenWidth();
    *height = (float)GetScreenHeight();
    *density = ada_host_density();
    *ratio = 1;
#elif defined(PLATFORM_WEB)
    *density = page_fit();
    *width = (float)GetScreenWidth();
    *height = (float)GetScreenHeight();
    *ratio = 1;                                    /* There the mouse is counted in the picture's pixels. */
#else
    *width = (float)GetRenderWidth();
    *height = (float)GetRenderHeight();
    *ratio = GetScreenWidth() > 0 ? *width / (float)GetScreenWidth() : 1;
    *density = *ratio;
#endif
}

/* ---- from opening them to leaving ---- */

visit *visit_open(const char *path)
{
    visit *v = calloc(1, sizeof *v);
    int64_t (*horizon)(void) = NULL;
    bool live = true;
    if (!v) return NULL;
#ifdef ADA_HOST
    v->log = ada_host_log();
    horizon = ada_host_horizon;
    live = ada_host_live();
    (void)path;
#else
    v->log = own_log(path, v->trouble, sizeof v->trouble);
    eventlog_describe(v->log, "event", event_schema);
    eventlog_describe(v->log, "adalove", adalove_schema);
    eventlog_begin(v->log, "adalove");
#endif
#ifdef ada_game_tables
    ada_game_tables(eventlog_sqlite(v->log));
#endif
    v->game = play_open(v->log, horizon, live);
    if (!v->game) {
        fprintf(stderr, "The desks can't be opened: %s\n", eventlog_error(v->log)[0] ? eventlog_error(v->log) : "the fonts or the pictures can't be loaded");
        visit_close(v);
        return NULL;
    }
    play_with(v->game, sound_open());
    ada_look_for_fossil(play_ada(v->game), GetApplicationDirectory());
#ifdef ada_game_pictures
    play_pictures(v->game, ada_game_pictures);
#endif
#ifdef ada_game_map
    play_map(v->game, ada_game_map);
#endif
#ifdef ada_game_moments
    play_moments(v->game, ada_game_moments, false);
#endif
#ifdef ada_game_world
    play_world(v->game, ada_game_world);
#endif
#ifdef ada_game_scripts
    play_scripts(v->game, ada_game_scripts);
#endif
#ifdef ada_game_colleague
    {
        const colleague *c = ada_game_colleague;
        const tune *his = c->teaches.tunes ? c->teaches.tunes[0] : NULL;
        play_colleague(v->game, c, his ? sound_beside(his->midi, his->size) : NULL);
    }
#endif
#ifdef ada_game_player
    play_player(v->game, ada_game_player);
#endif
    if (v->trouble[0]) play_tell(v->game, v->trouble);
    return v;
}

play *visit_play(visit *v) { return v->game; }

void visit_rest(visit *v)
{
#ifndef ADA_HOST
    eventlog_keep(v->log);
#ifdef PLATFORM_WEB
    page_keep(eventlog_last(v->log), true);
#endif
#else
    (void)v;
#endif
}

bool visit_frame(visit *v, const char *shot)
{
    play *game = v->game;
    input *in = &v->in;
    float width, height, density, ratio;
    const char *copied, *page;
    double needle, lasts;
#ifdef PLATFORM_WEB
    char *pasted;
#endif
#ifdef ADA_HOST
    const bool live = ada_host_live();
#else
    const bool live = true;
    eventlog_tick(v->log, ++v->tick);
#endif
    measure(&width, &height, &density, &ratio);
    if (width != v->wide || height != v->high || density != v->dense) play_size(game, v->wide = width, v->high = height, v->dense = density);
    collect(in, ratio);
    if (live) {
        BeginDrawing();
        ClearBackground(play_backdrop(game));
    }
#ifdef PLATFORM_WEB
    if ((pasted = page_pasted())) play_paste(game, pasted);
    free(pasted);
#else
    for (int i = 0; i < in->pressed; i++)
        if (in->control && in->keys[i] == KEY_V) play_paste(game, GetClipboardText());
#endif
    play_frame(game, in, live, live);
    if (live) {
        if (shot) {
            Image picture = LoadImageFromScreen();
            ExportImage(picture, shot);
            UnloadImage(picture);
        }
        EndDrawing();
    }
#ifdef PLATFORM_WEB
    if ((copied = play_copied(game))) page_copy(copied);
    page_keep(eventlog_last(v->log), false);
#else
    if ((copied = play_copied(game))) SetClipboardText(copied);
#endif
    if ((page = play_page(game))) OpenURL(page);
    if (play_seeks(game, &needle)) sound_seek(play_piano(game), needle);
    for (int pitch, loud; play_strikes(game, &pitch, &loud, &lasts);) sound_strike(play_piano(game), pitch, loud, lasts);
    sound_frame(play_piano(game), play_piano_plays(game), play_heard_key(game), play_heard_punch(game), live, in->seconds);
    return !play_over(game);
}

void visit_close(visit *v)
{
    if (!v) return;
    sound_close();
    play_close(v->game);
#ifndef ADA_HOST
    eventlog_close(v->log);
#endif
    free(v);
}
