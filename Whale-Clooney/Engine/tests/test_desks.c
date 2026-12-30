// The whole program without a window: the mouse carries a bubble onto the billboard and lets go of it there, somebody is at the desks,
// and comes back to a ride that has stood still. tools/play.c is in here, and raylib's own events are the hands.
//
//     stadium_desks_test ASSETS [--wide] [--shots FOLDER]
//
// The window stands, as that of the ride does, and the desks are laid out as for a phone. With --wide it is one for a desk from the
// beginning, and the mouse leaves it. FOLDER gets a picture of every place. CMakeLists.txt gives the test a log that is gone
// afterwards: WHALEY_LOG=none.

#include "raylib.h"

static bool wide;
#define InitWindow(width, height, title) InitWindow(wide ? 1080 : (width), wide ? 720 : (height), title)
#define main whale_clooney
#include "../tools/play.c"
#undef main

#include "type.h"

static int failed;
static const char *shots;

#define CHECK(what)                                                 \
    do {                                                            \
        if (!(what)) {                                              \
            printf("tests/test_desks.c:%d: %s\n", __LINE__, #what); \
            failed++;                                               \
        }                                                           \
    } while (0)

/// raylib has names for these, but keeps them to itself (rcore.c).
enum { KEY_IS_UP = 1, KEY_IS_DOWN = 2, BUTTON_IS_UP = 5, BUTTON_IS_DOWN = 6, MOUSE_IS_AT = 7 };

static void does(unsigned type, int a, int b) { PlayAutomationEvent((AutomationEvent){.type = type, .params = {a, b}}); }

static void frames(int n) {
    while (n-- > 0) {
        frame();
    }
}

static void press(int key) {
    does(KEY_IS_DOWN, key, 0);
    frame();
    does(KEY_IS_UP, key, 0);
    frame();
}

static void shot(const char *name) {
    if (!shots) {
        return;
    }
    // raylib's software renderer has it upside down, and red where blue is.
    Image im = LoadImageFromScreen();
    ImageFlipVertical(&im);
    unsigned char *at = im.data;
    for (int i = 0; i < im.width * im.height; i++) {
        unsigned char red = at[4 * i + 2];
        at[4 * i + 2] = at[4 * i], at[4 * i] = red;
    }
    ExportImage(im, TextFormat("%s/%s%s.png", shots, wide ? "wide-" : "", name));
    UnloadImage(im);
}

// MARK: On the ride

/// The middle of the billboard on the view
static Vector2 billboard(void) {
    float x[4], y[4];
    CHECK(sc_session_billboard(&game.session, x, y));
    return (Vector2){(x[0] + x[1] + x[2] + x[3]) / 4, (y[0] + y[1] + y[2] + y[3]) / 4};
}

/// The mouse makes a bubble with a click, takes hold of it and carries it to a place, where it is still held. That is the billboard, or
/// this far beside it.
static void carry(float beside) {
    Vector2 from = billboard(), to;
    from.y += game.session.view_h * 0.18f;
    does(MOUSE_IS_AT, (int)from.x, (int)from.y);
    does(BUTTON_IS_DOWN, MOUSE_BUTTON_LEFT, 0);
    frames(2);
    does(BUTTON_IS_UP, MOUSE_BUTTON_LEFT, 0);
    frames(12);
    CHECK(game.session.snapshot.ride.bubble_count > 0);
    const sc_bubble *b = &game.session.game.bubbles[game.session.game.bubble_count - 1];
    sc_picture_map m = sc_session_map(&game.session);
    double x, y;
    sc_picture_map_view(&m, b->x, b->y, &x, &y);
    does(MOUSE_IS_AT, (int)x, (int)y);
    does(BUTTON_IS_DOWN, MOUSE_BUTTON_LEFT, 0);
    frames(3);
    CHECK(sc_game_held_bubble(&game.session.game));
    for (int i = 1; i <= 30; i++) {
        to = billboard();
        does(MOUSE_IS_AT, (int)(x + (to.x + beside - x) * fmin(1, i / 20.0)), (int)(y + (to.y - y) * fmin(1, i / 20.0)));
        frame();
    }
}

static bool gets_to(int place, int most) {
    for (int i = 0; i < most && (int)game.place != place; i++) {
        frame();
    }
    return (int)game.place == place;
}

// MARK: At the desks

static const char *looked_for;
static Rectangle found;

static void seen(const char *s, int n, float x, float y, float w, float h) {
    if ((size_t)n == strlen(looked_for) && strncmp(s, looked_for, (size_t)n) == 0) {
        found = (Rectangle){x, y, w, h};
    }
}

/// The mouse goes to what is written there, and presses its button.
static void click_on(const char *text) {
    looked_for = text;
    found = (Rectangle){0};
    type_watch(seen);
    frame();
    type_watch(NULL);
    if (found.width <= 0) {
        printf("tests/test_desks.c: there is no \"%s\"\n", text);
        failed++;
        return;
    }
    // Everything there is counted in points of a desk that is 805 by 536 of them.
    float zoom = fminf((float)GetScreenWidth() / 805, (float)GetScreenHeight() / 536);
    does(MOUSE_IS_AT, (int)((found.x + found.width / 2) * zoom), (int)((found.y + found.height / 2) * zoom));
    frame();
    does(BUTTON_IS_DOWN, MOUSE_BUTTON_LEFT, 0);
    frames(2);
    does(BUTTON_IS_UP, MOUSE_BUTTON_LEFT, 0);
    frame();
}

static void leave(const char *picture) {
    if (wide) {
        click_on("Leave");
        frame();
        shot(picture);
        CHECK(game.place == AT_THE_DESKS);
        click_on("Yes");
    } else {
        // Escape closes the window with the statement, and then it asks.
        press(KEY_ESCAPE);
        press(KEY_ESCAPE);
        CHECK(game.place == AT_THE_DESKS);
        shot(picture);
        press(KEY_ENTER);
    }
    frame();
    CHECK(game.place == ON_THE_WAY_BACK || game.place == ON_THE_RIDE);
}

int main(int argc, char **argv) {
    char *options[] = {"whale-clooney", "--assets", "Whale-Clooney/Assets", "--package", "field", "--seed", "7",
                       "--sound", "off", "--preferences", "none", "--frames", "100000"};
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--wide") == 0) {
            wide = true;
        } else if (strcmp(argv[i], "--shots") == 0 && i + 1 < argc) {
            shots = argv[++i];
        } else {
            options[2] = argv[i];
        }
    }
    if (begin(sizeof options / sizeof options[0], options)) {
        return 1;
    }
    sc_session *s = &game.session;
    CHECK(s->billboard.leads);
    frames(60);
    shot("ride");

    // Let go beside it, and nothing happens.
    carry(140);
    CHECK(s->billboard.lit == 0);
    does(BUTTON_IS_UP, MOUSE_BUTTON_LEFT, 0);
    frames(3);
    CHECK(game.place == ON_THE_RIDE && s->snapshot.tick == game.frame);

    // Over it, it is green.
    carry(0);
    CHECK(s->billboard.lit == SC_BILLBOARD_GLOW && !s->billboard.chosen && game.place == ON_THE_RIDE);
    shot("held");

    // Letting go leads in, and the ride stands still.
    does(BUTTON_IS_UP, MOUSE_BUTTON_LEFT, 0);
    frames(2);
    CHECK(game.place == ON_THE_WAY && !s->billboard.chosen);
    int stands = s->snapshot.tick;
    frames(12);
    shot("way");
    CHECK(gets_to(OPENS, 60));
    frame();
    shot("closer");
    CHECK(gets_to(AT_THE_DESKS, 10));
    does(MOUSE_IS_AT, 4, GetScreenHeight() - 4);
    frames(3);
    shot("desks");
    CHECK(s->snapshot.tick == stands);

    // Out again. It goes on where it has stood, and what is pressed there means nothing to the ride.
    press(KEY_P);
    leave("asks");
    CHECK(s->snapshot.tick == stands && !sc_session_parked(s) && !s->billboard.chosen && s->billboard.lit == 0);
    frames(8);
    shot("back");
    CHECK(gets_to(ON_THE_RIDE, 60));
    CHECK(s->snapshot.tick == stands);
    frames(10);
    CHECK(s->snapshot.tick == stands + 10);
    shot("ride-again");

    // The same by a key, without the mouse, and without motion there is no way.
    int was = game.desk_frames;
    press(KEY_M);
    CHECK(game.options.reduced_motion);
    press(KEY_B);
    CHECK(gets_to(ON_THE_WAY, 80));
    frame();
    CHECK(game.place == OPENS);
    CHECK(gets_to(AT_THE_DESKS, 10));
    leave("asks-again");
    CHECK(game.place == ON_THE_RIDE && game.desk_frames > was);

    // The program can end there, too.
    press(KEY_B);
    CHECK(gets_to(AT_THE_DESKS, 100));
    frames(2);
    int status = end();
    CHECK(status == 0);
    printf("%s\n", failed ? "failed" : "to the desks and back");
    return failed ? 1 : 0;
}
