// The billboard beside the Jumbotron (stadium/billboard.h). The app has none, and so no Swift says how it is to be. Here is what it has
// to do: be seen on most of the ring, whatever the window's shape, and never over the Jumbotron; know of a bubble that somebody holds
// over it, and of no other; lead in when that is let go there; and change nothing that the core knows or a recording has.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "stadium/billboard.h"
#include "stadium/presentation.h"
#include "stadium/record.h"
#include "stadium/session.h"

static sc_session *session(float w, float h, int64_t seed, bool leads) {
    sc_stadium_parameters p;
    sc_session_base(w, h, seed, &p);
    sc_session *s = malloc(sizeof *s);
    sc_session_init(s, &p);
    s->billboard.leads = leads;
    return s;
}

static void end(sc_session *s) {
    sc_session_free(s);
    free(s);
}

static void ticks(sc_session *s, int n) {
    while (n-- > 0) {
        sc_session_advance(s);
    }
}

/// Its middle on the view, and whether that is on the picture
static bool middle(const sc_session *s, double *x, double *y) {
    float qx[4], qy[4];
    if (!sc_session_billboard(s, qx, qy)) {
        return false;
    }
    *x = (qx[0] + qx[1] + qx[2] + qx[3]) / 4, *y = (qy[0] + qy[1] + qy[2] + qy[3]) / 4;
    return *x > 0 && *x < s->view_w && *y > 0 && *y < s->view_h;
}

static bool in_quad(const float x[4], const float y[4], float px, float py) { return sc_quad_distance(x, y, px, py) <= 0; }

/// Any point of an edge of one is on the other.
static bool overlap(const float ax[4], const float ay[4], const float bx[4], const float by[4]) {
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        for (int k = 0; k <= 16; k++) {
            float t = (float)k / 16;
            if (in_quad(bx, by, ax[i] + (ax[j] - ax[i]) * t, ay[i] + (ay[j] - ay[i]) * t) ||
                in_quad(ax, ay, bx[i] + (bx[j] - bx[i]) * t, by[i] + (by[j] - by[i]) * t)) {
                return true;
            }
        }
    }
    return false;
}

static void check_place(void) {
    static const float views[][2] = {{390, 844}, {1080, 720}, {844, 390}, {768, 1024}};
    sc_v3f at[4];
    sc_billboard_corners(at);
    CHECK(fabsf(hypotf(at[1].x - at[0].x, at[1].z - at[0].z) - SC_BILLBOARD_WIDTH) < 0.01f && fabsf(at[0].y - at[3].y - SC_BILLBOARD_HEIGHT) < 0.01f,
          "it has the size that is written down");
    for (size_t v = 0; v < sizeof views / sizeof views[0]; v++) {
        // Two laps, at every quarter of a second, but for the visits at a fan's phone
        sc_session *s = session(views[v][0], views[v][1], 7, true);
        int seen = 0, all = 0, over = 0;
        for (int t = 0; t < 7200; t += 15) {
            ticks(s, 15);
            if (s->snapshot.ride.interlude.has_on) {
                sc_session_done(s);
                continue;
            }
            all++;
            double x, y;
            seen += middle(s, &x, &y);
            sc_pinhole camera = sc_session_camera(s);
            sc_v3f board[4];
            float bx[4], by[4], qx[4], qy[4];
            sc_camera_jumbotron_corners(&s->parameters, board);
            over += sc_screen_corners_on_view(board, &camera, s->view_w, s->view_h, bx, by) && sc_session_billboard(s, qx, qy) && overlap(bx, by, qx, qy);
        }
        CHECK(over == 0, "it is over the Jumbotron at %d of %d moments in %g x %g", over, all, (double)views[v][0], (double)views[v][1]);
        CHECK(seen * 100 >= all * 80, "its middle is on the picture at %d of %d moments in %g x %g", seen, all, (double)views[v][0], (double)views[v][1]);
        end(s);
    }
}

/// A finger makes a bubble with a tap below the billboard, and takes hold of it.
static void hold(sc_session *s, double *x, double *y) {
    CHECK(middle(s, x, y), "the billboard is on the picture");
    *y += s->view_h * 0.17;
    CHECK(sc_session_finger_began(s, *x, *y), "the finger is taken");
    ticks(s, 2);
    sc_session_finger_ended(s, *x, *y);
    ticks(s, 12);
    CHECK(s->game.bubble_count > 0, "there is a bubble");
    const sc_bubble *b = &s->game.bubbles[s->game.bubble_count - 1];
    sc_picture_map m = sc_session_map(s);
    sc_picture_map_view(&m, b->x, b->y, x, y);
    sc_session_finger_began(s, *x, *y);
    ticks(s, 2);
    CHECK(sc_game_held_bubble(&s->game), "it is held");
}

/// It is carried to where the billboard is then, or as far beside it, and stays there for some ticks.
static void carry(sc_session *s, double *x, double *y, double beside) {
    double to_x = 0, to_y = 0, from_x = *x, from_y = *y;
    for (int i = 1; i <= 30; i++) {
        CHECK(middle(s, &to_x, &to_y), "the billboard is still on the picture");
        double t = fmin(1, i / 20.0);
        *x = from_x + (to_x + beside - from_x) * t, *y = from_y + (to_y - from_y) * t;
        sc_session_finger_moved(s, *x, *y);
        ticks(s, 1);
    }
}

static void check_hand(void) {
    double x, y;
    // Let go on it
    sc_session *s = session(390, 844, 7, true);
    ticks(s, 60);
    hold(s, &x, &y);
    CHECK(s->billboard.lit == 0 && !sc_session_on_billboard(s), "below it nothing is green");
    carry(s, &x, &y, 0);
    CHECK(sc_session_on_billboard(s) && s->billboard.lit == SC_BILLBOARD_GLOW, "over it all is green: %d", s->billboard.lit);
    CHECK(!s->billboard.chosen, "nothing is chosen while the bubble is held");
    sc_session_finger_ended(s, x, y);
    ticks(s, 1);
    CHECK(s->billboard.chosen, "letting go chooses it");
    CHECK(!sc_session_on_billboard(s), "and then nobody holds a bubble there");
    ticks(s, 8);
    CHECK(s->billboard.lit == 0, "the green goes: %d", s->billboard.lit);
    // A new game leaves it where it leads
    sc_session_play_again(s, 8);
    CHECK(s->billboard.leads && !s->billboard.chosen && s->billboard.lit == 0, "a new game begins without a choice");
    end(s);

    // Over it and away again, let go beside it
    s = session(390, 844, 7, true);
    ticks(s, 60);
    hold(s, &x, &y);
    carry(s, &x, &y, 0);
    CHECK(s->billboard.lit == SC_BILLBOARD_GLOW, "over it");
    carry(s, &x, &y, 120);
    CHECK(s->billboard.lit == 0 && !sc_session_on_billboard(s), "beside it nothing is green");
    sc_session_finger_ended(s, x, y);
    ticks(s, 4);
    CHECK(!s->billboard.chosen, "nor chosen");
    end(s);

    // The system takes the finger away: that isn't letting go
    s = session(390, 844, 7, true);
    ticks(s, 60);
    hold(s, &x, &y);
    carry(s, &x, &y, 0);
    sc_session_finger_cancelled(s);
    ticks(s, 4);
    CHECK(!s->billboard.chosen, "a touch that is cancelled chooses nothing");
    end(s);

    // A finger without a bubble. One that comes down on the billboard makes a bubble there, and holds none.
    s = session(390, 844, 7, true);
    ticks(s, 60);
    CHECK(middle(s, &x, &y), "it is on the picture");
    sc_session_finger_began(s, x, y);
    ticks(s, 2);
    sc_session_finger_ended(s, x, y);
    ticks(s, 4);
    CHECK(!s->billboard.chosen, "a tap chooses nothing");
    end(s);

    // It leads nowhere, as on the web
    s = session(390, 844, 7, false);
    ticks(s, 60);
    hold(s, &x, &y);
    carry(s, &x, &y, 0);
    CHECK(s->billboard.lit == SC_BILLBOARD_GLOW, "it says whose the portraits are all the same");
    sc_session_finger_ended(s, x, y);
    ticks(s, 4);
    CHECK(!s->billboard.chosen, "a picture isn't chosen");
    end(s);
}

/// The same hand on two rides, one with something behind the billboard and one without: to the core they are the same.
static void check_core(void) {
    sc_session *with = session(390, 844, 11, true), *without = session(390, 844, 11, false);
    double x = 0, y = 0;
    for (int t = 0; t < 1200; t++) {
        if (middle(with, &x, &y)) {
            // A bubble below it, which is then dragged up and let go there, again and again
            int at = t % 90;
            double low = y + 140;
            sc_session *both[] = {with, without};
            for (int i = 0; i < 2; i++) {
                if (at == 10 || at == 30) sc_session_finger_began(both[i], x, low);
                else if (at == 12) sc_session_finger_ended(both[i], x, low);
                else if (at > 30 && at < 70) sc_session_finger_moved(both[i], x, low + (y - low) * fmin(1, (at - 30) / 25.0));
                else if (at == 70) sc_session_finger_ended(both[i], x, y);
            }
        }
        ticks(with, 1);
        ticks(without, 1);
    }
    CHECK(with->billboard.chosen, "it was let go there");
    CHECK(!without->billboard.chosen, "and nothing came of it without anything behind it");
    CHECK(with->input_count == without->input_count && with->cues_voiced == without->cues_voiced, "as many inputs, and as many cues");
    sc_recording a = sc_session_recording(with), b = sc_session_recording(without);
    char error[256], *text_a = NULL, *text_b = NULL;
    size_t size_a = 0, size_b = 0;
    const char *names[] = {"billboard-with.json", "billboard-without.json"};
    const sc_recording *recordings[] = {&a, &b};
    char **texts[] = {&text_a, &text_b};
    size_t *sizes[] = {&size_a, &size_b};
    for (int i = 0; i < 2; i++) {
        CHECK(sc_recording_write(names[i], recordings[i], error, sizeof error), "%s", error);
        FILE *file = fopen(names[i], "rb");
        CHECK(file, "it was written");
        if (file) {
            fseek(file, 0, SEEK_END);
            *sizes[i] = (size_t)ftell(file);
            rewind(file);
            *texts[i] = malloc(*sizes[i] + 1);
            *sizes[i] = fread(*texts[i], 1, *sizes[i], file);
            fclose(file);
            remove(names[i]);
        }
    }
    CHECK(size_a > 0 && size_a == size_b && memcmp(text_a, text_b, size_a) == 0, "the recordings are the same, byte for byte");
    free(text_a);
    free(text_b);
    end(with);
    end(without);
}

/// Without a hand on the ride: from wherever it is, and whatever is going on
static void check_key(void) {
    int led = 0, tried = 0, at_once = 0;
    for (int start = 0; start < 4200; start += 131) {
        sc_session *s = session(390, 844, 7, true);
        ticks(s, start);
        sc_session_accessible_billboard(s);
        bool accepted = s->has_billboard_assist || s->billboard.chosen;
        tried += accepted;
        at_once += accepted && !s->has_billboard_assist;
        for (int i = 0; i < 80 && !s->billboard.chosen; i++) {
            ticks(s, 1);
        }
        led += accepted && s->billboard.chosen;
        CHECK(accepted || s->snapshot.ride.interlude.has_on, "only the phone keeps it from beginning, at %d", start);
        CHECK(!s->has_billboard_assist, "the hand has gone, at %d", start);
        end(s);
    }
    CHECK(tried > 24 && led == tried, "it has led in %d of %d times", led, tried);
    CHECK(at_once < tried / 3, "mostly with a bubble, and %d of %d times without", at_once, tried);
    // It does nothing where the billboard leads nowhere.
    sc_session *s = session(390, 844, 7, false);
    ticks(s, 60);
    sc_session_accessible_billboard(s);
    CHECK(!s->has_billboard_assist && !s->billboard.chosen, "a picture has no key");
    end(s);
}

static void check_distance(void) {
    const float x[4] = {0, 10, 10, 0}, y[4] = {0, 0, 5, 5};
    CHECK(sc_quad_distance(x, y, 5, 2) == 0 && sc_quad_distance(x, y, 0, 0) == 0, "on it");
    CHECK(fabsf(sc_quad_distance(x, y, 13, 2) - 3) < 1e-4f && fabsf(sc_quad_distance(x, y, 5, -2) - 2) < 1e-4f, "beside an edge");
    CHECK(fabsf(sc_quad_distance(x, y, 13, 9) - 5) < 1e-4f, "beside a corner");
}

void test_play_billboard(void) {
    check_distance();
    check_place();
    check_hand();
    check_core();
    check_key();
}
