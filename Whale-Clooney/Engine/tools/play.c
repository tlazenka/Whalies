// whale-clooney: the ride on the C core, drawn by the raylib front end, for the desktop (macOS, Linux) and the web.
//
//   whale-clooney [--assets DIR] [--package field|shapes] [--preferences FILE|none] [--seed N]
//                 [--view accepted|centered] [--sound headphones|speakers|off] [--record FILE] [--replay FILE]
//                 [--geometry saturn|reference] [--frames N]
//
// The mouse or a finger is the app's finger, mapped to the core's picture as the app maps it. The window's size at the
// start is the picture (resizing it before the first touch starts the game again on the new picture; later the
// picture keeps its proportions in the window). The simulation steps at 60 Hz whatever the display's rate.
//
//   R   the debug levels in turn (normal, cannon, Whaley, balk, interlude)
//   P   park or resume the cart        N   play again with a new seed
//   M   reduced motion                 S   cycle sound (Headphones, Speakers, Off)
//   A   cycle appearance for the next game (Field, Shapes), which N then plays
//   C   show what VoiceOver reads for the ride     F, W, [, ]   VoiceOver's actions: fire a hot dog at the fan, lift Whaley, bounce
//       the left or the right rear wheel
//   B   carry a bubble onto the billboard beside the Jumbotron and let go of it there
//
// A bubble that is dragged onto the billboard and let go there opens Ada Lovelace teaches SQL and Counter and Countee (desks.h). The
// ride stands still until somebody has left them, and nothing of that is in a recording. A replay doesn't open them.
//
// Touches are followed as the app follows them (FingerTouchModel): the first is the finger, until it lifts. --view
// centered plays the proposed centered view (ViewProfile.centered), which new games do not use.
//
// The package is the app's appearance (stadium/appearance.h): --package asks for one, else the one chosen last, which
// the preferences file remembers (on Linux $XDG_CONFIG_HOME/stadium/preferences.json, else ~/.config/...; on macOS
// ~/Library/Application Support/Stadium/preferences.json; --preferences names another, or none; on the web the
// browser's localStorage, under the same key, since the page's files go when it reloads). It is checked against
// its pins before it loads and falls back to Field. When nothing passes, details go to the console and the screen offers
// Retry (Enter, click or tap) to check the packages again. An appearance change waits for the next new game.
//
// The game shuffles seven organ tracks and plays each for 14 bars at 110 BPM. The crowd and cues use the
// package's palette and continue during the five seconds between songs. S cycles outputs and
// --sound selects the initial one. Without an audio device the ride
// plays silently. Headphones and Speakers both pan by equal power here (the app's headphones use HRTF).
// On the web the browser lets the sound start at the first click or touch.
//
// --record writes a version 9 session on quitting. Both stadium and whale-clooney replay versions 6 through 9.
// --replay uses the recording's inputs and parameters, ignoring the mouse. --frames quits
// after that many frames (one tick each), as the headless smoke test does on PLATFORM Memory.
//
// Whaley runs inside the board on the ride's clock. To play him, press on the board and hold: the bubble under the
// finger is his until it lifts. Recordings carry his game's observations and outcomes.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#endif

#include "desks.h"
#include "raylib.h"
#if defined(PLATFORM_UIKIT)
#include "uikit.h"
#endif
#include "stadium/appearance.h"
#include "stadium/frontend.h"
#include "stadium/phone.h"
#include "stadium/record.h"
#include "stadium/view.h"

#define TITLE "Ms Gray Whale-Clooney"
/// So long is the way from the billboard to the desks, and back, seconds.
#define WAY 0.4f

typedef struct play {
    sc_session session;
    /// The package showing and the one the next game takes; the front end has the one showing loaded, or none (the
    /// recovery screen) when nothing passed.
    sc_appearance appearance;
    /// On the web, the choice is remembered in the browser's storage rather than a file.
    bool web_preference;
    char mascots_dir[1024];
    sc_frontend *frontend;
    sc_frontend_options options;
    sc_frontend_sound *sound;
    sc_recording replay;
    bool replaying;
    /// The touches the last frame saw (the mouse is touch -1): the ride's finger, and those on the fan's phone.
    sc_touch_model touches;
    sc_phone_touches phone;
    int seen_count;
    long seen[10];
    Vector2 seen_at[10];
    bool mouse_down;
    /// Where somebody is who has let go of a bubble on the billboard, how much of the way they have behind them, 0...1, and how many
    /// frames they have been at the desks.
    enum { ON_THE_RIDE, ON_THE_WAY, OPENS, AT_THE_DESKS, ON_THE_WAY_BACK } place;
    float way;
    int settles, desk_frames;
    /// Nothing counts as a touch until every finger has gone up.
    bool hands_off;
    int frames, frame;
    /// The frames the recovery screen was drawn on, which a headless run reports.
    int recovery_frames;
    double clock;
    const char *record;
} play;

static play game;

/// Swift's StadiumSession.play draws a seed in 1...Int32.max; here from the clock.
static int64_t new_seed(void) {
    static uint64_t state = 0;
    if (!state) {
        state = (uint64_t)time(NULL) * 6364136223846793005ULL + (uint64_t)clock();
    }
    state = state * 6364136223846793005ULL + 1442695040888963407ULL;
    return 1 + (int64_t)((state >> 33) % 2147483647ULL);
}

/// The question on the board, the fan's phone while he browses (its screen and Done), or the ride's finger
/// (FingerTouchModel).
static void touch_began(play *g, long id, double x, double y) {
    if (!sc_phone_touch_began(&g->phone, &g->session, id, x, y)) {
        sc_touch_began(&g->touches, &g->session, id, x, y);
    }
}

static void touch_moved(play *g, long id, double x, double y) {
    if (!sc_phone_touch_moved(&g->phone, &g->session, id, x, y)) {
        sc_touch_moved(&g->touches, &g->session, id, x, y);
    }
}

static void touch_ended(play *g, long id, double x, double y) {
    if (!sc_phone_touch_ended(&g->phone, &g->session, id, x, y)) {
        sc_touch_ended(&g->touches, &g->session, id, x, y);
    }
}

static void handle_touches(play *g) {
    float k = g->options.pixel_scale;
    int count = GetTouchPointCount();
    g->hands_off = g->hands_off && (count > 0 || IsMouseButtonDown(MOUSE_BUTTON_LEFT));
    if (g->hands_off) {
        return;
    }
    if (count > 10) {
        count = 10;
    }
    if (count > 0 || g->seen_count > 0) {
        // Touch points by id: new ones began, kept ones moved, missing ones lifted where they were last seen.
        long now[10];
        Vector2 at[10];
        for (int i = 0; i < count; i++) {
            now[i] = (long)GetTouchPointId(i);
            at[i] = GetTouchPosition(i);
        }
        for (int i = 0; i < g->seen_count; i++) {
            bool kept = false;
            for (int j = 0; j < count && !kept; j++) {
                kept = now[j] == g->seen[i];
            }
            if (!kept) {
                touch_ended(g, g->seen[i], g->seen_at[i].x / k, g->seen_at[i].y / k);
            }
        }
        for (int j = 0; j < count; j++) {
            bool before = false;
            for (int i = 0; i < g->seen_count && !before; i++) {
                before = now[j] == g->seen[i];
            }
            if (before) {
                touch_moved(g, now[j], at[j].x / k, at[j].y / k);
            } else {
                touch_began(g, now[j], at[j].x / k, at[j].y / k);
            }
        }
        g->seen_count = count;
        memcpy(g->seen, now, sizeof(long) * (size_t)count);
        memcpy(g->seen_at, at, sizeof(Vector2) * (size_t)count);
        return;
    }
    // The mouse is one more touch.
    Vector2 m = GetMousePosition();
    bool down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    if (down && !g->mouse_down) {
        touch_began(g, -1, m.x / k, m.y / k);
    } else if (down) {
        touch_moved(g, -1, m.x / k, m.y / k);
    } else if (g->mouse_down) {
        touch_ended(g, -1, m.x / k, m.y / k);
    }
    g->mouse_down = down;
}

/// The package showing, loaded, its palette given to the sound. A package whose art does not load is a failed
/// candidate, and Field takes its place; false when none loads, with details in the console.
static bool load_showing(play *g) {
    sc_frontend_unload(g->frontend);
    g->frontend = NULL;
    for (const sc_appearance_package *showing; (showing = sc_appearance_active(&g->appearance));) {
        char error[512];
        g->frontend = sc_frontend_load(showing->dir, g->mascots_dir, error, sizeof error);
        if (g->frontend) {
            sc_audio_palette palette = sc_frontend_palette(g->frontend);
            sc_frontend_sound_palette(g->sound, &palette);
            return true;
        }
        fprintf(stderr, "whale-clooney: %s r%lld did not load: %s\n", showing->id, (long long)showing->revision, error);
        if (!sc_appearance_unloadable(&g->appearance, error)) {
            break;
        }
    }
    return false;
}

/// Each candidate the staging rejected, on stderr (a choice that fell back says why).
static void report_staging(const sc_appearance_staging *staging) {
    for (int i = 0; i < staging->failure_count; i++) {
        char *d = sc_skin_rejection_describe(&staging->failures[i]);
        fprintf(stderr, "whale-clooney: %s\n", d ? d : "a package was rejected");
        free(d);
    }
}

#if defined(__EMSCRIPTEN__)
/// SkinPreference on the web: the page's localStorage under SkinPreference's key, as UserDefaults keeps it, for the
/// page's own files go when it reloads. Only a pinned id is read back or stored; storage the browser refuses (private
/// windows can) remembers nothing.
static void web_preference_load(char out[65]) {
    const char *stored =
        emscripten_run_script_string("(function(){try{return localStorage.getItem('" SC_SKIN_PREFERENCE_KEY "')||''}catch(e){return ''}})()");
    snprintf(out, 65, "%s", stored && strlen(stored) < 65 && sc_skin_pin_for(stored) ? stored : SC_SKIN_DEFAULT_ID);
}

static void web_preference_save(const char *id) {
    if (!sc_skin_pin_for(id)) {
        return;
    }
    // A pinned id is letters only, so it goes into the script as it is.
    char script[256];
    snprintf(script, sizeof script, "try{localStorage.setItem('" SC_SKIN_PREFERENCE_KEY "','%s')}catch(e){}", id);
    emscripten_run_script(script);
}
#endif

/// The recovery screen's input: Retry on Enter, or a click or tap on it.
static void handle_recovery(play *g) {
    float k = g->options.pixel_scale;
    Vector2 m = GetMousePosition();
    bool again = IsKeyPressed(KEY_ENTER) || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
                                              sc_frontend_recovery_try_again_at(&g->appearance.staging, &g->options, m.x / k, m.y / k));
    if (!again && IsGestureDetected(GESTURE_TAP)) {
        Vector2 t = GetTouchPosition(0);
        again = sc_frontend_recovery_try_again_at(&g->appearance.staging, &g->options, t.x / k, t.y / k);
    }
    if (again) {
        sc_appearance_retry(&g->appearance);
        report_staging(&g->appearance.staging);
        load_showing(g);
    }
}

static void handle_input(play *g) {
    sc_session *s = &g->session;
    handle_touches(g);
    if (!s->reader.active && IsKeyPressed(KEY_ENTER)) {
        sc_rule_open(s);
    }
    if (s->reader.active) {
        s->reader.reduced_motion = g->options.reduced_motion;
        double delta = -GetMouseWheelMoveV().y * 42;
        if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_DOWN)) {
            delta += (IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP)) * 300 * GetFrameTime();
        }
        sc_rule_scroll(s, delta);
        if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressed(KEY_ENTER)) {
            sc_session_done(s);
        }
        return;
    }
    if (IsKeyPressed(KEY_R)) {
        sc_session_set_repeat(s, sc_repeat_state_next(sc_session_repeat_state(s)));
    }
    if (IsKeyPressed(KEY_P)) {
        sc_session_set_parked(s, !sc_session_parked(s));
    }
    if (IsKeyPressed(KEY_N)) {
        // A new game stops the session first, which silences the sound; it takes the appearance chosen for it.
        sc_touch_cancelled(&g->touches, s, g->touches.touch);
        sc_frontend_sound_silence(g->sound);
        if (sc_appearance_play_again(&g->appearance, s, new_seed())) {
            report_staging(&g->appearance.staging);
            load_showing(g);
        }
    }
    if (IsKeyPressed(KEY_A)) {
        // The next of the bundled packages, in SkinLibrary.ids' order.
        int next = 0;
        for (int i = 0; i < SC_SKIN_BUNDLED; i++) {
            next = strcmp(sc_skin_pins[i].id, g->appearance.pending) == 0 ? (i + 1) % SC_SKIN_BUNDLED : next;
        }
        if (sc_appearance_choose(&g->appearance, sc_skin_pins[next].id) && g->web_preference) {
#if defined(__EMSCRIPTEN__)
            web_preference_save(sc_skin_pins[next].id);
#endif
        }
    }
    if (IsKeyPressed(KEY_S)) {
        s->audio_output = (s->audio_output + 1) % SC_AUDIO_OUTPUTS;
        sc_frontend_sound_output(g->sound, s->audio_output);
    }
    if (IsKeyPressed(KEY_M)) {
        g->options.reduced_motion = !g->options.reduced_motion;
    }
    if (IsKeyPressed(KEY_C)) {
        g->options.show_captions = !g->options.show_captions;
    }
    // VoiceOver's actions; each runs only while a stroke would be accepted.
    if (IsKeyPressed(KEY_F)) {
        sc_session_accessible_shot(s);
    }
    if (IsKeyPressed(KEY_W)) {
        sc_session_accessible_whaley(s);
    }
    if (IsKeyPressed(KEY_LEFT_BRACKET)) {
        sc_session_accessible_bounce(s, true);
    }
    if (IsKeyPressed(KEY_RIGHT_BRACKET)) {
        sc_session_accessible_bounce(s, false);
    }
    if (IsKeyPressed(KEY_B)) {
        sc_session_accessible_billboard(s);
    }
}

static void step(play *g) {
    sc_session *s = &g->session;
    if (s->reader.active) {
        // Never replay the frozen tick's sound cues or turn a rulebook visit into recorded game input.
        sc_session_advance(s);
        return;
    }
    if (g->replaying) {
        int next = s->snapshot.tick + 1;
        if (next >= g->replay.count) return;
        sc_session_advance_with(s, &g->replay.inputs[next]);
    } else {
        sc_session_advance(s);
    }
    sc_frontend_sound_voices(g->sound, s);
}

/// The ride as it stands, and the billboard's picture on its way
static void draw_way(play *g) {
    sc_frontend_prepare(g->frontend, &g->session, &g->options);
    BeginDrawing();
    if (g->way < 1) {
        sc_frontend_draw(g->frontend, &g->session, &g->options);
    }
    sc_frontend_draw_billboard(g->frontend, &g->session, g->way);
    EndDrawing();
}

/// From the billboard to the desks, and back again. The ride stands still.
static void visit_desks(play *g) {
    // What has taken long, as opening them does, isn't part of the way.
    float part = g->options.reduced_motion ? 1 : (g->frames > 0 ? 1.0f / 60 : fminf(GetFrameTime(), 1.0f / 30)) / WAY;
    switch (g->place) {
    case ON_THE_WAY:
        g->way = fminf(1, g->way + part);
        draw_way(g);
        if (g->way >= 1) {
            sc_frontend_sound_silence(g->sound);
            desks_enter();
            g->settles = 0;
            g->place = OPENS;
        }
        break;
    case OPENS:
        draw_way(g);
        if (desks_settled() || ++g->settles >= 12) {
            g->place = desks_open(g->session.audio_output == SC_AUDIO_OFF) ? AT_THE_DESKS : ON_THE_WAY_BACK;
            if (g->place == ON_THE_WAY_BACK) {
                desks_leave(TITLE);
            }
        }
        break;
    case AT_THE_DESKS:
        g->desk_frames++;
        if (!desks_frame()) {
            desks_close();
            desks_leave(TITLE);
            g->place = ON_THE_WAY_BACK;
        }
        break;
    default:
        g->session.billboard.lit = 0;
        g->way = fmaxf(0, g->way - part);
        draw_way(g);
        if (g->way <= 0) {
            g->place = ON_THE_RIDE;
            g->clock = 0;
        }
        break;
    }
}

/// Somebody has let go of a bubble on the billboard. No finger is on the ride any more.
static void leave_ride(play *g) {
    g->session.billboard.chosen = false;
    sc_touch_cancelled(&g->touches, &g->session, g->touches.touch);
    g->seen_count = 0;
    g->mouse_down = false;
    g->hands_off = true;
    g->way = 0;
    g->place = ON_THE_WAY;
}

static void frame(void) {
    play *g = &game;
    if (g->place != ON_THE_RIDE) {
        visit_desks(g);
        g->frame++;
        return;
    }
    if (!g->frontend) {
        // Neither the chosen package nor Field passed: the ride never starts, and the recovery screen shows.
        handle_recovery(g);
        if (!g->frontend) {
            BeginDrawing();
            sc_frontend_draw_recovery(&g->appearance.staging, &g->options);
            EndDrawing();
            g->frame++;
            g->recovery_frames++;
            return;
        }
    }
    if (!g->replaying) {
        // The first layout's new game keeps the package, as the app's viewResized does. A window can change while the desks are in it.
        if (sc_session_view_resized(&g->session, (float)GetScreenWidth(), (float)GetScreenHeight(), new_seed())) {
            sc_frontend_sound_silence(g->sound);
        }
        handle_input(g);
        if (!g->frontend) {
            // The new game's package did not pass.
            g->frame++;
            return;
        }
    }
    if (g->frames > 0) {
        // Headless: one tick a frame.
        step(g);
    } else {
        // 60 Hz whatever the display does, at most a quarter second's catching up at once.
        g->clock += GetFrameTime();
        int ticks = 0;
        while (g->clock >= 1.0 / 60 && ticks < 15) {
            step(g);
            g->clock -= 1.0 / 60;
            ticks++;
        }
        if (ticks == 15) {
            g->clock = 0;
        }
    }
    sc_frontend_prepare(g->frontend, &g->session, &g->options);
    BeginDrawing();
    sc_frontend_draw(g->frontend, &g->session, &g->options);
    EndDrawing();
    g->frame++;
    if (g->session.billboard.chosen) {
        leave_ride(g);
    }
}

/// Where the appearance chosen last is remembered, per platform (on the web, see web_preference_load).
static void default_preferences(char *out, size_t size) {
#if defined(__EMSCRIPTEN__)
    snprintf(out, size, "%s", "");
#elif defined(__APPLE__)
    const char *home = getenv("HOME");
    snprintf(out, size, "%s/Library/Application Support/Stadium/preferences.json", home && home[0] ? home : ".");
#else
    const char *config = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
    if (config && config[0] == '/') {
        snprintf(out, size, "%s/stadium/preferences.json", config);
    } else {
        snprintf(out, size, "%s/.config/stadium/preferences.json", home && home[0] ? home : ".");
    }
#endif
}

/// Where the assets are, unless --assets says so: on the web page, in the app around this program (Whaley.xcodeproj), which on a phone
/// is one folder, or in the repository, from whose top make starts it.
static const char *default_assets(void) {
#if defined(__EMSCRIPTEN__)
    return "/assets";
#else
    static char in_app[512];
    snprintf(in_app, sizeof in_app, "%s.", GetApplicationDirectory());
    if (!DirectoryExists(TextFormat("%s/field", in_app))) {
        snprintf(in_app, sizeof in_app, "%s../Resources", GetApplicationDirectory());
    }
    return DirectoryExists(TextFormat("%s/field", in_app)) ? in_app : "Whale-Clooney/Assets";
#endif
}

static int usage(void) {
    fprintf(stderr, "usage: whale-clooney [--assets DIR] [--package field|shapes] [--preferences FILE|none] [--seed N] "
                    "[--view accepted|centered] [--sound headphones|speakers|off] [--record FILE] [--replay FILE] [--geometry saturn|reference] [--frames N]\n");
    return 2;
}

/// Everything until the first frame. Returns 0, or what the program ends with.
static int begin(int argc, char **argv) {
    const char *assets = default_assets();
    const char *package = NULL, *replay = NULL, *preferences = NULL;
    int64_t seed = 0;
    bool seeded = false, reference = false;
    int profile = SC_VIEW_NEW_SESSIONS, output = SC_AUDIO_HEADPHONES;
    play *g = &game;
    // Every option takes a value.
    for (int i = 1; i < argc; i += 2) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (!v) {
            return usage();
        } else if (strcmp(a, "--assets") == 0) {
            assets = v;
        } else if (strcmp(a, "--package") == 0) {
            package = v;
        } else if (strcmp(a, "--preferences") == 0) {
            preferences = v;
        } else if (strcmp(a, "--seed") == 0) {
            seed = strtoll(v, NULL, 10), seeded = true;
        } else if (strcmp(a, "--record") == 0) {
            g->record = v;
        } else if (strcmp(a, "--replay") == 0) {
            replay = v;
        } else if (strcmp(a, "--frames") == 0) {
            g->frames = atoi(v);
        } else if (strcmp(a, "--geometry") == 0) {
            if (strcmp(v, "saturn") != 0 && strcmp(v, "reference") != 0) {
                return usage();
            }
            reference = strcmp(v, "reference") == 0;
        } else if (strcmp(a, "--view") == 0) {
            profile = strcmp(v, "centered") == 0 ? SC_VIEW_CENTERED : strcmp(v, "accepted") == 0 ? SC_VIEW_ACCEPTED : -1;
            if (profile < 0) {
                return usage();
            }
        } else if (strcmp(a, "--sound") == 0) {
            output = strcmp(v, "headphones") == 0 ? SC_AUDIO_HEADPHONES : strcmp(v, "speakers") == 0 ? SC_AUDIO_SPEAKERS : strcmp(v, "off") == 0 ? SC_AUDIO_OFF : -1;
            if (output < 0) {
                return usage();
            }
        } else if (strncmp(a, "-NS", 3) != 0 && strncmp(a, "-Apple", 6) != 0) {  // These are Xcode's and macOS's: settings for Cocoa.
            return usage();
        }
    }
    char error[512];
    sc_stadium_parameters p;
    if (replay) {
        if (!sc_recording_read(replay, &g->replay, error, sizeof error)) {
            fprintf(stderr, "whale-clooney: %s: %s\n", replay, error);
            return 1;
        }
        g->replaying = true;
        p = g->replay.parameters;
    } else {
        sc_session_base(390, 844, seeded ? seed : new_seed(), &p);
    }
    int width = (int)sc_fixed_to_double(p.picture.width), height = (int)sc_fixed_to_double(p.picture.height);
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(width, height, TITLE);
    if (!replay) {
        // The window's own size is the new game's picture, in the view profile asked for.
        sc_stadium_parameters base;
        sc_session_base((float)GetScreenWidth(), (float)GetScreenHeight(), p.seed, &base);
        sc_view_profile_apply(profile, &base, &p);
    }
    // The package asked for, else the one chosen last; checked before it loads, with Field to fall back on.
    char remembered[1024], requested[65];
    if (!preferences) {
        default_preferences(remembered, sizeof remembered);
        preferences = remembered;
#if defined(__EMSCRIPTEN__)
        g->web_preference = true;
#endif
    } else if (strcmp(preferences, "none") == 0) {
        preferences = "";
    }
    if (package) {
        snprintf(requested, sizeof requested, "%s", package);
    } else if (g->web_preference) {
#if defined(__EMSCRIPTEN__)
        web_preference_load(requested);
#endif
    } else {
        sc_skin_preference_load(preferences, requested);
    }
    sc_appearance_init(&g->appearance, assets, requested, preferences);
    report_staging(&g->appearance.staging);
    snprintf(g->mascots_dir, sizeof g->mascots_dir, "%s/mascots", assets);
    g->options = sc_frontend_options_default();
    g->options.reference_geometry = reference;
    sc_session_init(&g->session, &p);
    g->session.profile = profile;
    g->session.audio_output = output;
    g->session.billboard.leads = DESKS && !replay;
    // The sound starts with the showing package's palette, so that it is made once.
    const sc_appearance_package *showing = sc_appearance_active(&g->appearance);
    sc_audio_palette palette = showing ? sc_audio_palette_make(showing->cast.audio) : sc_audio_palette_baseline();
    g->sound = sc_frontend_sound_open(&palette, output, assets);
    load_showing(g);
    if (g->replaying) {
        // The recording's picture, scaled into the window.
        g->session.view_w = (float)GetScreenWidth();
        g->session.view_h = (float)GetScreenHeight();
    }
    return 0;
}

#if !defined(__EMSCRIPTEN__)
/// What is left to do after the last frame. Returns what the program ends with.
static int end(void) {
    play *g = &game;
    char error[512];
    int status = 0;
    desks_close();
    if (g->record) {
        sc_recording r = sc_session_recording(&g->session);
        if (!sc_recording_write(g->record, &r, error, sizeof error)) {
            fprintf(stderr, "whale-clooney: %s: %s\n", g->record, error);
            status = 1;
        }
    }
    if (g->frames > 0) {
        const sc_appearance_package *last = sc_appearance_active(&g->appearance);
        char shown[96];
        if (last) {
            snprintf(shown, sizeof shown, "%s", last->id);
        } else {
            snprintf(shown, sizeof shown, "no package (the recovery screen for %d frames)", g->recovery_frames);
        }
        printf("whale-clooney: %d frames, tick %d, %s, %s%s\n", g->frame, g->session.snapshot.tick, shown,
               sc_frontend_sound_playing(g->sound) ? "with sound" : "silent",
               g->desk_frames ? TextFormat(", %d frames at the desks", g->desk_frames) : "");
    }
    sc_frontend_sound_close(g->sound);
    sc_frontend_unload(g->frontend);
    sc_appearance_free(&g->appearance);
    sc_session_free(&g->session);
    if (g->replaying) {
        sc_recording_free(&g->replay);
    }
    CloseWindow();
    return status;
}
#endif

#if defined(PLATFORM_UIKIT)
/// The picture goes to the edges of a phone, and its bar at the top stays below the phone's own.
static void frame_in_app(void) {
    game.options.safe_top = uikit_safe_edges().top;
    frame();
}

static void end_app(void) { end(); }
#endif

int main(int argc, char **argv) {
    int status = begin(argc, argv);
    if (status) {
        return status;
    }
#if defined(__EMSCRIPTEN__)
    emscripten_set_main_loop(frame, 0, 1);
    return 0;
#elif defined(PLATFORM_UIKIT)
    uikit_whole_screen();
    uikit_main_loop(frame_in_app, end_app);
    return 0;
#else
    while (!WindowShouldClose() && (game.frames <= 0 || game.frame < game.frames)) {
        frame();
    }
    return end();
#endif
}
