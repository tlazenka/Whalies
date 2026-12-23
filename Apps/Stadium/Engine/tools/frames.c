// stadium-frames: the ride drawn by the raylib front end at chosen ticks of the scripted stories, headless (raylib's
// software renderer, PLATFORM=Memory), for review and as golden frames; and the board's face as its canvas paints it.
//
//   stadium-frames ASSETS OUT_DIR [--package field|shapes] [--from field|shapes] [--recovery] [--check GOLDEN_DIR]
//
// ASSETS is Apps/Stadium/Assets (the package's folder, mascots/ and the phone's placeholder in phone/). The ride's story
// (the ride hand, 2400 ticks), the balk story (the pitcher's hand), the wild pitch (the pitcher's wild hand, 4000 ticks)
// and the interlude (4300 ticks with no input but Done at 4101: the first phone visit, fan 153's from tick 3906, ends
// with the hot dog sent to him; touches on the phone's screen move his finger) run on a play session at the shipped parameters' 390 by 844 picture, and the frames listed below (in each story's
// order of ticks) are written as <package>-<story>-<tick>.png, the faces (480 by 270) as
// <package>-face-<story>-<tick>.png. With --check each is compared with the picture of the same name in GOLDEN_DIR:
// the check fails when more than 0.5% of its pixels differ by more than 24 in a channel, or the mean difference passes
// 1.0, so another compiler's rounding passes and a changed picture does not.
//
// The pitcher and mustard stories use the current raylib rules. The rulebook uses ticks since opening the wild pitch's
// question bubble. The ride and ordinary phone visit retain the Swift controls.
//
// The package is staged as whale-clooney stages it (stadium/appearance.h), and must pass as itself. --from starts on
// another package, chooses --package for the next game and draws the menu saying so (<from>-chosen-<package>.png),
// then plays again (milestone 6a): the stories then draw with the package the switch loaded, against the same golden
// frames. --recovery stages --package in ASSETS (an empty folder, say) expecting nothing to pass, and writes the
// recovery screen as recovery.png.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "stadium/appearance.h"
#include "stadium/frontend.h"
#include "stadium/script.h"

typedef struct frame {
    const char *story;
    int tick;
    /// The board's face rather than the ride's picture.
    bool face;
    const char *about;
    /// With the menu and VoiceOver's caption shown (milestone 4b).
    bool overlays;
} frame;

/// The frames, in story order: each shows something of the ride's picture.
static const frame frames[] = {
    {"ride", 1, false, "the cart at rest on the ring, the board from the turret", false},
    {"ride", 1, true, "the WhaleyWebKit construction sign on the Jumbotron", false},
    {"ride", 101, false, "the rear right wheel at the top of its hop, a bubble under it", false},
    {"ride", 460, true, "the infield's plate cut, the catcher and the batter, the home badge in its corner", false},
    {"ride", 600, true, "the infield's first base cut: the first baseman and the runner", false},
    {"ride", 660, false, "a fan's thought on the board; the reticle aiming its ring at him", false},
    {"ride", 660, true, "the crew's close-up from afar, the thought's reel spinning over the fan", false},
    {"ride", 700, false, "the reticle locked on the fan, the zoom widening", false},
    {"ride", 940, false, "fan 85's thought cloud over his head in the stands, a hot dog in it", false},
    {"ride", 940, true, "the crew moved in on fan 85, his request revealed, his collectible in his hand", false},
    {"ride", 940, false, "the menu as the app's hidden menu lists it, and what VoiceOver reads and offers for fan 85's request", true},
    {"ride", 956, false, "the first wave leaves the cannon for fan 85", false},
    {"ride", 966, false, "the served hot dog's waves in flight to fan 85", false},
    {"ride", 966, true, "fan 85 catching, the check on the board", false},
    {"ride", 1004, true, "the hot dogs on fan 85, his marks, the check still on the board", false},
    {"ride", 1020, false, "the result on the board after the hot dog is served", false},
    {"ride", 1020, true, "the infield's third base cut under the result's check", false},
    {"ride", 1300, true, "the infield's mound cut: the pitcher in the middle", false},
    {"ride", 1899, true, "a wrong item's food on its fan, his marks, the cross", false},
    {"ride", 2100, true, "the infield's second base cut: the middle infielders either side, nobody on second", false},
    {"ride", 2200, true, "the infield's third base cut: the third baseman and the runner", false},
    {"mustard", 940, true, "fan 25 reveals the mustard bottle on the new reel", false},
    {"balk", 3200, false, "the cart faded so the pitcher shows through it", false},
    {"balk", 3345, true, "the question fan and the illegal pitch ruling inside the balk zone", false},
    {"balk", 3437, true, "the same question as the cart leaves the pitcher stretch", false},
    {"balk", 3497, true, "the rule remains available without a missed request", false},
    {"balk", 3518, true, "the final frame of the three-second ruling", false},
    {"balk", 3519, true, "the full-width feed after the ruling clears", false},
    {"wild", 3560, true, "the wild pitch's ball where it settled, from the press box", false},
    {"wild", 3760, true, "the question fan beside the pitcher and the call", false},
    {"wild", 3880, true, "the pitcher once the call has expired, the badge alone", false},
    {"rules", 90, true, "the same fan reading the rule on his phone", false},
    {"rules", 90, false, "the rule and the play that prompted the question", false},
    {"rules", 120, false, "scrolled to the ruling for the runners", false},
    {"interlude", 3940, false, "the phone visit flying in over the stands toward fan 153", false},
    {"interlude", 3961, false, "fan 153 among his companions, his phone on his palms", false},
    {"interlude", 3961, true, "the crew turning in on fan 153 and his phone", false},
    {"interlude", 4021, false, "browsing, from his eyes: the row in front of him", false},
    {"interlude", 4021, true, "fan 153 browsing, as the board shows him", false},
    {"interlude", 4040, false, "his finger pressing the phone's screen as yours drags up it, the ring round its tip", false},
    {"interlude", 4099, false, "his finger pressing the phone's Done", false},
    {"interlude", 4105, false, "the phone halfway down after Done, his hands still on it", false},
    {"interlude", 4149, true, "the hot dogs on fan 153 and his marks, on the board", false},
    {"interlude", 4170, false, "the hot dogs falling from fan 153, one in his raised hand, the condiment on him", false},
    {"interlude", 4174, false, "the marks staying on fan 153 once the pieces have gone", false},
    {"interlude", 4191, true, "fan 153 back on his phone, marked", false},
};

/// The interlude's touches on the phone's screen, in its points, each after the tick it lands on: a press dragged up the
/// screen and lifted, then a press on Done that lifts as the story's Done is given.
static const struct {
    int tick, phase;
    double x, y;
} phone_touches[] = {
    {4030, SC_TOUCH_BEGAN, 100, 300}, {4038, SC_TOUCH_MOVED, 110, 250}, {4042, SC_TOUCH_MOVED, 120, 200},
    {4060, SC_TOUCH_ENDED, 120, 200}, {4094, SC_TOUCH_BEGAN, 232, 22},  {4100, SC_TOUCH_ENDED, 232, 22},
};

/// The touches landing at the session's tick, once (`last`: the tick touched last).
static void touch_phone(sc_session *s, const char *story, int *last) {
    if (s->snapshot.tick == *last) {
        return;
    }
    *last = s->snapshot.tick;
    for (size_t i = 0; strcmp(story, "interlude") == 0 && i < sizeof phone_touches / sizeof phone_touches[0]; i++) {
        if (phone_touches[i].tick == s->snapshot.tick) {
            sc_session_phone_touch(s, phone_touches[i].phase, phone_touches[i].x, phone_touches[i].y);
        }
    }
}

/// Writes a picture to OUT_DIR, and with a golden folder compares it with the picture of its name there: within the
/// tolerance for another compiler's rounding, or (`flat`, a picture of text and flat shapes alone, which no rounding
/// moves) at most 0.02% of its pixels off, so that a word is not lost in it.
static void keep_within(Image shot, const char *file, const char *about, const char *out_dir, const char *golden, bool flat, int *failures) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", out_dir, file);
    if (!ExportImage(shot, path)) {
        fprintf(stderr, "FAIL cannot write %s\n", path);
        ++*failures;
    }
    if (!golden) {
        printf("wrote %s (%s)\n", file, about);
        return;
    }
    snprintf(path, sizeof path, "%s/%s", golden, file);
    Image want = LoadImage(path);
    if (!want.data || want.width != shot.width || want.height != shot.height) {
        fprintf(stderr, "FAIL %s: no golden frame of %dx%d at %s\n", file, shot.width, shot.height, path);
        ++*failures;
    } else {
        ImageFormat(&want, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        const unsigned char *a = shot.data, *b = want.data;
        long n = (long)shot.width * shot.height, off = 0;
        double total = 0;
        for (long k = 0; k < n; k++) {
            int worst = 0;
            for (int c = 0; c < 3; c++) {
                int d = abs((int)a[4 * k + c] - (int)b[4 * k + c]);
                worst = d > worst ? d : worst;
                total += d;
            }
            off += worst > 24;
        }
        double share = (double)off / (double)n, mean = total / (double)(3 * n);
        bool same = flat ? share <= 0.0002 : share <= 0.005 && mean <= 1.0;
        printf("%-4s %s: %.3f%% of pixels differ, mean %.3f (%s)\n", same ? "ok" : "FAIL", file, 100 * share, mean, about);
        *failures += !same;
    }
    UnloadImage(want);
}

static void keep(Image shot, const char *file, const char *about, const char *out_dir, const char *golden, int *failures) {
    keep_within(shot, file, about, out_dir, golden, false, failures);
}

static int run_story(const char *name, sc_frontend *f, const char *out_dir, const char *golden, const char *package, int *failures) {
    sc_stadium_parameters base, p;
    sc_stadium_parameters_default(&base);
    int count = 0;
    sc_input *inputs;
    bool rules = strcmp(name, "rules") == 0;
    if (strcmp(name, "ride") == 0) {
        p = base;
        inputs = sc_script_inputs(SC_HAND_RIDE, &p, -1, &count);
    } else if (strcmp(name, "mustard") == 0) {
        sc_session_base(390, 844, 9, &p);
        inputs = sc_script_inputs(SC_HAND_NONE, &p, 941, &count);
    } else if (strcmp(name, "interlude") == 0) {
        // No input but Done: the first phone visit begins on its own (fan 153 at tick 3906, the shipped parameters), and
        // Done at 4101 sends him off with a hot dog as the view comes back out of his eyes.
        p = base;
        count = 4300;
        inputs = calloc((size_t)count, sizeof(sc_input));
        for (int t = 0; t < count; t++) {
            inputs[t] = sc_input_none();
        }
        inputs[4101].done = true;
    } else if (strcmp(name, "wild") == 0 || rules) {
        sc_session_base(390, 844, base.seed, &p);
        count = 4000;
        inputs = sc_script_pitcher_inputs(SC_PITCH_WILD, &p, count);
    } else {
        sc_session_base(390, 844, SC_BALK_STORY_SEED, &p);
        count = SC_SCRIPT_BALK_TICKS;
        inputs = sc_script_pitcher_inputs(SC_BALK_STORY_KIND, &p, count);
    }
    sc_session s;
    sc_session_init(&s, &p);
    int written = 0, touched = -1;
    if (rules) {
        for (int t = 1; t <= 3760; t++) {
            sc_session_advance_with(&s, &inputs[t]);
        }
        if (!sc_rule_open(&s)) {
            fprintf(stderr, "stadium-frames: no question fan for the wild pitch\n");
            (*failures)++;
            sc_session_free(&s);
            sc_inputs_free(inputs, count);
            return 0;
        }
    }
    for (size_t i = 0; i < sizeof frames / sizeof frames[0]; i++) {
        if (strcmp(frames[i].story, name) != 0) {
            continue;
        }
        if (rules) {
            while (s.reader.tick < frames[i].tick) {
                sc_session_advance(&s);
            }
            if (frames[i].tick > p.ride.interlude.turn_ticks) {
                sc_rule_scroll(&s, sc_rule_scroll_limit(&s));
            }
        }
        while (!rules && s.snapshot.tick < frames[i].tick && s.snapshot.tick + 1 < count) {
            touch_phone(&s, name, &touched);
            sc_session_advance_with(&s, &inputs[s.snapshot.tick + 1]);
        }
        touch_phone(&s, name, &touched);
        sc_frontend_options o = sc_frontend_options_default();
        o.show_tally = o.show_captions = frames[i].overlays;
        sc_frontend_prepare(f, &s, &o);
        Image shot;
        if (frames[i].face) {
            shot = sc_frontend_face(f);
        } else {
            BeginDrawing();
            sc_frontend_draw(f, &s, &o);
            shot = sc_frontend_capture();
            EndDrawing();
        }
        char file[256];
        snprintf(file, sizeof file, frames[i].face ? "%s-face-%s-%d.png" : frames[i].overlays ? "%s-overlays-%s-%d.png" : "%s-%s-%d.png", package, name,
                 frames[i].tick);
        keep(shot, file, frames[i].about, out_dir, golden, failures);
        written++;
        UnloadImage(shot);
    }
    sc_session_free(&s);
    sc_inputs_free(inputs, count);
    return written;
}

/// The package showing, loaded.
static sc_frontend *load_showing(const sc_appearance *a, const char *mascots_dir) {
    char error[512];
    const sc_appearance_package *showing = sc_appearance_active(a);
    sc_frontend *f = showing ? sc_frontend_load(showing->dir, mascots_dir, error, sizeof error) : NULL;
    if (showing && !f) {
        fprintf(stderr, "stadium-frames: %s\n", error);
    }
    return f;
}

/// Each rejected candidate, on stderr.
static void report(const sc_appearance_staging *staging) {
    for (int i = 0; i < staging->failure_count; i++) {
        char *d = sc_skin_rejection_describe(&staging->failures[i]);
        fprintf(stderr, "stadium-frames: %s\n", d ? d : "a package was rejected");
        free(d);
    }
}

int main(int argc, char **argv) {
    const char *assets = NULL, *out_dir = NULL, *golden = NULL, *package = "field", *from = NULL;
    bool recovery = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--check") == 0 && i + 1 < argc) {
            golden = argv[++i];
        } else if (strcmp(argv[i], "--package") == 0 && i + 1 < argc) {
            package = argv[++i];
        } else if (strcmp(argv[i], "--from") == 0 && i + 1 < argc) {
            from = argv[++i];
        } else if (strcmp(argv[i], "--recovery") == 0) {
            recovery = true;
        } else if (!assets) {
            assets = argv[i];
        } else if (!out_dir) {
            out_dir = argv[i];
        } else {
            assets = NULL;
            break;
        }
    }
    if (!assets || !out_dir) {
        fprintf(stderr, "usage: stadium-frames ASSETS OUT_DIR [--package field|shapes] [--from field|shapes] [--recovery] [--check GOLDEN_DIR]\n");
        return 2;
    }
    char mascots_dir[1024];
    snprintf(mascots_dir, sizeof mascots_dir, "%s/mascots", assets);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(390, 844, "Stadium frames");
    sc_appearance a;
    sc_appearance_init(&a, assets, from ? from : package, "");
    int failures = 0;
    if (recovery) {
        // The screen gives a summary. Details belong only in the console.
        if (sc_appearance_active(&a)) {
            fprintf(stderr, "FAIL %s passed in %s: no recovery screen to draw\n", sc_appearance_active(&a)->id, assets);
            failures++;
        } else {
            report(&a.staging);
            sc_frontend_options o = sc_frontend_options_default();
            // At 390 by 844 only the button should retry, never the diagnostics label above it.
            if (!sc_frontend_recovery_try_again_at(&a.staging, &o, 195, 473) || sc_frontend_recovery_try_again_at(&a.staging, &o, 195, 433)) {
                fprintf(stderr, "FAIL Retry hit area\n");
                failures++;
            }
            BeginDrawing();
            sc_frontend_draw_recovery(&a.staging, &o);
            Image shot = sc_frontend_capture();
            EndDrawing();
            keep_within(shot, "recovery.png", "the recovery screen: neither package passed, and Retry", out_dir, golden, true, &failures);
            UnloadImage(shot);
        }
        printf("%s recovery: %d failed\n", failures ? "FAIL" : "ok", failures);
        sc_appearance_free(&a);
        CloseWindow();
        return failures ? 1 : 0;
    }
    report(&a.staging);
    const sc_appearance_package *showing = sc_appearance_active(&a);
    if (!showing || strcmp(showing->id, from ? from : package) != 0) {
        fprintf(stderr, "stadium-frames: %s did not pass as itself\n", from ? from : package);
        sc_appearance_free(&a);
        CloseWindow();
        return 1;
    }
    sc_frontend *f = load_showing(&a, mascots_dir);
    if (f && from) {
        // The package the ride started on draws a frame; a choice for the next game, and the new game loads it.
        sc_stadium_parameters p;
        sc_stadium_parameters_default(&p);
        sc_session s;
        sc_session_init(&s, &p);
        // The menu once the choice is made: the next game's appearance beside the one still showing.
        if (!sc_appearance_choose(&a, package)) {
            fprintf(stderr, "FAIL %s cannot be chosen\n", package);
            failures++;
        }
        sc_frontend_options o = sc_frontend_options_default();
        o.show_tally = true;
        o.appearance_next = sc_skin_display_name(a.pending);
        sc_frontend_prepare(f, &s, &o);
        BeginDrawing();
        sc_frontend_draw(f, &s, &o);
        Image shot = sc_frontend_capture();
        EndDrawing();
        char file[256];
        snprintf(file, sizeof file, "%s-chosen-%s.png", from, package);
        keep(shot, file, "the menu with the next game's appearance chosen, the first package still showing", out_dir, golden, &failures);
        UnloadImage(shot);
        // And what it says, word for word, which a picture's tolerance could let a few letters through.
        char menu[2048], next_line[128], showing_line[128];
        sc_frontend_menu_text(f, &s, &o, menu, sizeof menu);
        snprintf(next_line, sizeof next_line, "\nAppearance for the next game: %s (A)\n", sc_skin_display_name(package));
        snprintf(showing_line, sizeof showing_line, "\nNow showing %s\n", sc_skin_display_name(from));
        bool says = strstr(menu, next_line) && strstr(menu, showing_line);
        printf("%-4s the menu says \"%.*s\" and \"%.*s\"\n", says ? "ok" : "FAIL", (int)strlen(next_line) - 2, next_line + 1, (int)strlen(showing_line) - 2,
               showing_line + 1);
        failures += !says;
        if (!sc_appearance_play_again(&a, &s, p.seed)) {
            fprintf(stderr, "FAIL choosing %s for the next game changed nothing\n", package);
            failures++;
        }
        sc_session_free(&s);
        sc_frontend_unload(f);
        showing = sc_appearance_active(&a);
        f = showing && strcmp(showing->id, package) == 0 ? load_showing(&a, mascots_dir) : NULL;
        if (!f) {
            fprintf(stderr, "FAIL the next game did not load %s\n", package);
        }
    }
    if (!f) {
        sc_appearance_free(&a);
        CloseWindow();
        return 1;
    }
    int written = (from ? 1 : 0) + run_story("ride", f, out_dir, golden, package, &failures) + run_story("balk", f, out_dir, golden, package, &failures) +
                  run_story("wild", f, out_dir, golden, package, &failures) + run_story("interlude", f, out_dir, golden, package, &failures);
    written += run_story("mustard", f, out_dir, golden, package, &failures);
    written += run_story("rules", f, out_dir, golden, package, &failures);
    printf("%s %s%s%s: %d pictures, %d failed\n", failures ? "FAIL" : "ok", package, from ? " after " : "", from ? from : "", written, failures);
    sc_frontend_unload(f);
    sc_appearance_free(&a);
    CloseWindow();
    return failures ? 1 : 0;
}
