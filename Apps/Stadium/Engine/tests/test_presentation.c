// The presentation the ride needs (milestone 3a), held to the core and to StadiumKit's own tests: SessionTests,
// PhoneTests, ViewTests, RevisionThreeDisplayTests, RevisionThreeFieldTests, SceneTests and the mascots' tests, each
// ported with the expectations it states. No Swift runs here, so the Swift each port follows is pinned (pins suite).

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "stadium/bake.h"
#include "stadium/glb.h"
#include "stadium/mascots.h"
#include "stadium/presentation.h"
#include "stadium/ride_scene.h"
#include "stadium/script.h"
#include "stadium/session.h"
#include "swift_source.h"

extern const char *stadium_root;

#define FPI 3.14159250f
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// MARK: Helpers

static sc_stadium_parameters stadium(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return p;
}

static void ticks(sc_session *s, int n) {
    for (int i = 0; i < n; i++) {
        sc_session_advance(s);
    }
}

typedef bool (*until)(const sc_session *s, void *context);

/// SessionTests.play: the scripted hand's finger through the session's own touch calls, a tick at a time.
static void play(sc_session *s, sc_hand *hand, int most, until done, void *context) {
    for (int i = 0; i < most; i++) {
        sc_input in = sc_hand_input(hand, &s->game, s->game.tick);
        double x = sc_fixed_to_double(in.finger.x), y = sc_fixed_to_double(in.finger.y);
        switch (in.finger.phase) {
        case SC_TOUCH_BEGAN:
            sc_session_finger_began(s, x, y);
            break;
        case SC_TOUCH_MOVED:
            sc_session_finger_moved(s, x, y);
            break;
        case SC_TOUCH_ENDED:
            sc_session_finger_ended(s, x, y);
            break;
        case SC_TOUCH_CANCELLED:
            sc_session_finger_cancelled(s);
            break;
        default:
            break;
        }
        sc_session_advance(s);
        if (done(s, context)) {
            return;
        }
    }
}

static bool has_event(const sc_session *s, int kind) {
    for (int i = 0; i < s->snapshot.ride.event_count; i++) {
        if (s->snapshot.ride.events[i].kind == (sc_ride_event_kind)kind) {
            return true;
        }
    }
    return false;
}

static float dist(sc_v3f a, sc_v3f b) {
    float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return sqrtf(x * x + y * y + z * z);
}

static float dot3(sc_v3f a, sc_v3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

static bool same_camera(const sc_pinhole *a, const sc_pinhole *b) { return memcmp(a, b, sizeof *a) == 0; }

static bool fitting_from_assets(fc_fitting *out) {
    char path[1024], error[256];
    snprintf(path, sizeof path, "%s/Assets/field/cart-turntable.glb", stadium_root);
    FILE *f = fopen(path, "rb");
    if (!f) {
        return false;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *data = malloc((size_t)n);
    bool ok = fread(data, 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    sc_glb_file g;
    ok = ok && sc_glb_read(data, (size_t)n, &g, error, sizeof error);
    if (ok) {
        const sc_json *t = sc_json_get(sc_json_get(sc_json_get(g.json, "nodes")->items[0], "extras"), "fitting");
        ok = t != NULL;
        if (ok) {
            memset(out, 0, sizeof *out);
            out->turret = (float)sc_json_get(t, "turret")->number;
            out->race = (float)sc_json_get(t, "race")->number;
            out->lower = (float)sc_json_get(t, "lower")->number;
            out->upper = (float)sc_json_get(t, "upper")->number;
            for (int k = 0; k < 3; k++) {
                out->stage[k] = (float)sc_json_get(t, "stage")->items[k]->number;
                out->radius[k] = (float)sc_json_get(t, "radius")->items[k]->number;
            }
        }
        sc_glb_file_free(&g);
    }
    free(data);
    return ok;
}

// MARK: Cameras (SessionTests, PhoneTests)

/// SessionTests.theViewBehindTheTurretIsTheCores: the scene's camera puts the wheels, outlets and board where the core's
/// picture has them.
static void view_behind_the_turret(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    const sc_bullpen_cart_parameters *h = &p.ride.bullpen_cart;
    for (int round = 0; round < 12; round++) {
        ticks(&s, 100);
        sc_car car = s.snapshot.car;
        sc_pinhole cam = sc_session_camera(&s);
        sc_turret_camera core = sc_turret_camera_make(car.x, car.z, &p, SC_ONE, 0, NULL);
        sc_bullpen_cart_on_picture on;
        sc_bullpen_cart_on_picture_make(&on, &core, &car, h);
        for (int k = 0; k < 4; k++) {
            bool left = k == SC_WHEEL_REAR_LEFT || k == SC_WHEEL_FRONT_LEFT, rear = k < 2;
            sc_vec3 centre = sc_kart_point(&car, left ? -h->wheel_side : h->wheel_side, rear ? -h->wheel_back : h->wheel_front, h->wheel_height);
            float x, y;
            bool seen = sc_pinhole_project(&cam, sc_scene(centre), 390, 844, &x, &y);
            CHECK(seen && on.has_wheel[k], "wheel %d at tick %d is on the picture", k, s.snapshot.tick);
            if (seen && on.has_wheel[k]) {
                double mx = sc_fixed_to_double(sc_rect_mid_x(on.wheels[k])), my = sc_fixed_to_double(sc_rect_mid_y(on.wheels[k]));
                CHECK(fabs(x - mx) < 0.5 && fabs(y - my) < 0.5, "wheel %d at tick %d: (%.3f, %.3f), the core (%.3f, %.3f)", k, s.snapshot.tick, x, y, mx, my);
            }
        }
        for (int k = 0; k < 2; k++) {
            sc_fixed dx = k == 0 ? -h->pipe_side : h->pipe_side;
            float x, y;
            bool seen = sc_pinhole_project(&cam, sc_scene(sc_kart_point(&car, dx, -h->pipe_back, h->pipe_height)), 390, 844, &x, &y);
            CHECK(seen && on.has_pipe[k], "pipe %d at tick %d is on the picture", k, s.snapshot.tick);
            if (seen && on.has_pipe[k]) {
                CHECK(fabs(x - sc_fixed_to_double(on.pipes[k].x)) < 0.5 && fabs(y - sc_fixed_to_double(on.pipes[k].y)) < 0.5, "pipe %d at tick %d", k,
                      s.snapshot.tick);
            }
        }
        sc_picture_point j;
        float x, y;
        bool both = sc_turret_point(&core, p.jumbotron, &j) && sc_pinhole_project(&cam, sc_scene(p.jumbotron), 390, 844, &x, &y);
        CHECK(both && fabs(x - sc_fixed_to_double(j.x)) < 1 && fabs(y - sc_fixed_to_double(j.y)) < 1 && x < 130 && y < 220, "the board at tick %d",
              s.snapshot.tick);
    }
    const sc_figure *fan = &s.game.figures[90];
    sc_turret_camera game_camera = sc_game_camera(&s.game);
    sc_picture_point q;
    float x, y;
    sc_pinhole cam = sc_session_camera(&s);
    if (sc_turret_point(&game_camera, sc_figure_head(fan), &q) && sc_pinhole_project(&cam, sc_scene(sc_figure_head(fan)), 390, 844, &x, &y)) {
        CHECK(fabs(x - sc_fixed_to_double(q.x)) < 1 && fabs(y - sc_fixed_to_double(q.y)) < 1, "fan 90's head on both pictures");
    }
    sc_session_free(&s);
}

/// SessionTests.theCoresPictureOnAViewOfAnotherSize.
static void picture_on_another_view(void) {
    sc_picture_parameters phone = {sc_fixed_from_double(390), sc_fixed_from_double(844)};
    sc_picture_map same = sc_picture_map_make(&phone, 390, 844);
    double vx, vy;
    sc_picture_map_view(&same, sc_fixed_from_double(100), sc_fixed_from_double(200), &vx, &vy);
    CHECK(vx == 100 && vy == 200, "the picture on its own view");
    sc_picture_map big = sc_picture_map_make(&phone, 1000, 1688);
    sc_picture_map_view(&big, sc_fixed_from_double(195), sc_fixed_from_double(422), &vx, &vy);
    CHECK(fabs(vx - 500) < 0.001 && fabs(vy - 844) < 0.001 && sc_picture_map_length(&big, sc_fixed_from_double(44)) == 88, "scaled by height, centred");
    sc_fixed bx, by;
    sc_picture_map_picture(&big, 600, 1000, &bx, &by);
    CHECK(fabs(sc_fixed_to_double(bx) - 245) < 0.001 && fabs(sc_fixed_to_double(by) - 500) < 0.001, "and back");
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    const sc_figure *fan = &s.game.figures[86];
    sc_turret_camera core = sc_game_camera(&s.game);
    sc_picture_point q;
    float x, y;
    sc_pinhole cam = sc_session_camera(&s);
    if (sc_turret_point(&core, sc_figure_head(fan), &q) && sc_pinhole_project(&cam, sc_scene(sc_figure_head(fan)), 1000, 1688, &x, &y)) {
        sc_picture_map_view(&big, q.x, q.y, &vx, &vy);
        CHECK(fabs(x - vx) < 2 && fabs(y - vy) < 2, "fan 86 on the larger view");
    } else {
        CHECK(false, "fan 86 is on both pictures");
    }
    sc_session_free(&s);
}

typedef struct widest {
    sc_fixed zoom;
} widest;

static bool fired(const sc_session *s, void *context) {
    widest *w = context;
    w->zoom = sc_max(w->zoom, s->snapshot.ride.zoom);
    return has_event(s, SC_EVENT_FIRED);
}

/// SessionTests.theViewZoomsOutAsTheCoreDoesAndSoDoesThePicture.
static void zooms_with_the_core(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIDE);
    widest w = {SC_ONE};
    play(&s, &hand, 3000, fired, &w);
    sc_fixed zoom = s.snapshot.ride.zoom;
    CHECK(w.zoom > sc_fixed_from_double(1.3) && zoom > sc_fixed_from_double(1.3), "zoomed out by the lift");
    sc_pinhole cam = sc_session_camera(&s);
    double tan_half = tan((double)cam.fov_degrees * M_PI / 360);
    CHECK(fabs(tan_half - sc_fixed_to_double(p.ride.view.tan_half_v) * sc_fixed_to_double(zoom)) < 1e-4, "the view's lens is the core's");
    sc_turret_camera core = sc_turret_camera_make(s.snapshot.car.x, s.snapshot.car.z, &p, zoom, 0, NULL);
    int fans[3] = {85, 90, 20};
    for (int i = 0; i < 3; i++) {
        sc_picture_point q;
        float x, y;
        sc_vec3 head = sc_figure_head(&s.game.figures[fans[i]]);
        if (sc_turret_point(&core, head, &q) && sc_pinhole_project(&cam, sc_scene(head), 390, 844, &x, &y)) {
            CHECK(fabs(x - sc_fixed_to_double(q.x)) < 1 && fabs(y - sc_fixed_to_double(q.y)) < 1, "fan %d at the zoom", fans[i]);
        }
    }
    ticks(&s, 90);
    cam = sc_session_camera(&s);
    CHECK(s.snapshot.ride.zoom == SC_ONE && fabs(cam.fov_degrees - 60) < 0.01, "back to the base view");
    sc_session_free(&s);
}

static bool tick_300(const sc_session *s, void *context) {
    (void)context;
    return s->snapshot.tick == 300;
}

static bool grabbed_live(const sc_session *s, void *context) {
    (void)context;
    return has_event(s, SC_EVENT_GRABBED) && sc_ride_live(&s->snapshot) != NULL;
}

typedef struct film_steps {
    double last;
    int count;
    double steps[4000];
} film_steps;

static bool locked_recording(const sc_session *s, void *context) {
    film_steps *f = context;
    if (f->count < 4000) {
        f->steps[f->count++] = s->film_phase - f->last;
    }
    f->last = s->film_phase;
    return s->snapshot.ride.has_incident && sc_incident_is_locked(&s->snapshot.ride.incident);
}

/// SessionTests.theReticleBubblesFilmPulsesQuickerAndStopsWhenLocked.
static void film_pulses_and_stops(void) {
    CHECK(sc_ride_film_rate(0) == 2 && sc_ride_film_rate(1) == 8 && sc_ride_film_rate(0.5) == 5, "the film's rate");
    CHECK(sc_ride_film_glow(0) == 1 && fabs(sc_ride_film_glow(0.5)) < 1e-12, "the film's glow");
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIDE);
    CHECK(s.film_phase == 0, "no film yet");
    play(&s, &hand, 3000, tick_300, NULL);
    CHECK(s.film_phase == 0, "no doll yet: a held bubble's film does not pulse");
    play(&s, &hand, 3000, grabbed_live, NULL);
    film_steps *f = calloc(1, sizeof *f);
    f->last = s.film_phase;
    play(&s, &hand, 3000, locked_recording, f);
    bool bounded = f->count > 2;
    for (int i = 0; i + 1 < f->count; i++) {
        bounded = bounded && f->steps[i] >= 2.0 / 60 - 1e-9 && f->steps[i] <= 8.0 / 60 + 1e-9;
    }
    CHECK(bounded && f->steps[f->count - 2] > f->steps[0] && f->steps[f->count - 1] == 0, "quicker as the aim grows, still when locked (%d steps)",
          f->count);
    free(f);
    double locked = s.film_phase;
    ticks(&s, 30);
    CHECK(s.film_phase == locked, "still while locked");
    sc_picture_map m = sc_session_map(&s);
    sc_bubble_mark marks[64];
    int n = sc_ride_bubbles(&s.snapshot, &p, &m, marks, 64);
    const sc_bubble_mark *reticle = NULL;
    for (int i = 0; i < n && !reticle; i++) {
        reticle = marks[i].has_aim ? &marks[i] : NULL;
    }
    CHECK(reticle && reticle->locked && reticle->aim == 1 && reticle->held, "the locked reticle, fully aimed, held");
    if (reticle) {
        const sc_incident *inc = &s.snapshot.ride.incident;
        sc_turret_camera core = sc_game_camera(&s.game);
        sc_picture_point head;
        bool on = sc_turret_point(&core, sc_figure_head(&s.game.figures[inc->figure]), &head);
        double vx = 0, vy = 0;
        sc_picture_map_view(&m, head.x, head.y, &vx, &vy);
        CHECK(on && fabs(vx - reticle->x) < 0.001 && fabs(vy - reticle->y) < 0.001, "the reticle on the fan's head");
    }
    sc_session_free(&s);
}

typedef struct visit_record {
    sc_pinhole views[5000];
    bool has_down[5000];
    double downs[5000], shares[5000];
} visit_record;

static void step_to(sc_session *s, visit_record *r, const sc_stadium_parameters *p, int t) {
    while (s->snapshot.tick < t) {
        ticks(s, 1);
        int k = s->snapshot.tick;
        r->views[k] = sc_session_camera(s);
        r->has_down[k] = sc_ride_phone_down(&s->snapshot, p, &r->downs[k]);
        r->shares[k] = sc_ride_interlude_share(&s->snapshot, p);
    }
}

/// PhoneTests.theInterludeFliesTheViewIntoHisEyesAndBackWithoutACut, for the cameras (the phone over the ride is
/// test_phone.c's; its feed and Wrapped are deferred).
static void interlude_flies_into_his_eyes(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    visit_record *r = calloc(1, sizeof *r);
    ticks(&s, 3905);
    CHECK(s.snapshot.tick == 3905 && !s.snapshot.ride.interlude.has_on && sc_session_accepts_stroke(&s), "the ride before the interlude");
    r->views[3905] = sc_session_camera(&s);
    step_to(&s, r, &p, 3906);
    sc_interlude on = s.snapshot.ride.interlude.on;
    CHECK(s.snapshot.ride.interlude.has_on && on.fan == 153 && on.number == 1 && on.phase == SC_INTERLUDE_TURNING_IN, "fan 153's interlude begins at 3906");
    CHECK(!sc_session_finger_began(&s, 100, 700) && !sc_session_accepts_stroke(&s), "no stroke while the interlude has the ride");
    bool has_result;
    sc_alarm_result result;
    CHECK(sc_ride_jumbotron(&s.snapshot, &p, &has_result, &result) == SC_BOARD_FAN, "the board shows the fan");
    const sc_figure *fan = &s.game.figures[153];
    sc_v3f head = sc_scene(sc_figure_head(fan));
    sc_fan_pose bowed = sc_fan_looking_down(sc_fan_pose_seated(fan));
    sc_pinhole ride = sc_camera_ride_view(&s.snapshot, &p);
    step_to(&s, r, &p, 3994);
    bool held = !same_camera(&r->views[3912], &ride);
    for (int t = 3906; t <= 3911; t++) {
        held = held && same_camera(&r->views[t], &ride);
    }
    CHECK(held, "the ride's view held, then off");
    CHECK(sc_ride_interlude_share(&s.snapshot, &p) == 1, "the bubbles faded");
    bool ahead = true;
    for (int t = 3912; t <= 3962; t++) {
        float x, y;
        ahead = ahead && sc_pinhole_project(&r->views[t], head, 390, 844, &x, &y) && x >= 0 && x <= 390 && y >= 0 && y <= 844;
    }
    CHECK(ahead, "his head on the view all the way in");
    float mx, my;
    CHECK(sc_pinhole_project(&r->views[3936], head, 390, 844, &mx, &my) && fabs(mx - 195) < 1, "his head across the view's middle on the way: %.3f", mx);
    float nearest = 1e9f;
    for (int t = 3906; t <= 3994; t++) {
        nearest = fminf(nearest, dist(r->views[t].position, bowed.head));
    }
    CHECK(nearest > 0.28f, "never into his head: %.4f", nearest);
    bool shares = r->shares[3906] > 0 && r->shares[3906] < 0.1 && r->shares[3911] == 1;
    for (int t = 3911; t <= 3994; t++) {
        shares = shares && r->shares[t] == 1;
    }
    CHECK(shares, "the bubbles fade over the hold");
    bool downs = true;
    for (int t = 3906; t <= 3985; t++) {
        downs = downs && r->has_down[t] && r->downs[t] == 1;
    }
    for (int t = 3986; t <= 3994; t++) {
        downs = downs && r->downs[t] > 0 && r->downs[t] < 1 && (t == 3994 || r->downs[t] > r->downs[t + 1]);
    }
    CHECK(downs && fabs(r->downs[3990] - 0.5) < 1e-6, "the phone rises at the end of the turn");
    step_to(&s, r, &p, 3995);
    on = s.snapshot.ride.interlude.on;
    double down = -1;
    CHECK(sc_interlude_is_browsing(&on) && on.left == 0 && sc_ride_phone_down(&s.snapshot, &p, &down) && down == 0, "browsing at 3995");
    sc_pinhole eyes = sc_session_camera(&s), his = sc_camera_eyes(fan, &p);
    CHECK(same_camera(&eyes, &his), "the view is his eyes");
    CHECK(fabs(dist(eyes.position, bowed.head) - 0.2807) < 0.001, "three centimetres out from his face");
    sc_v3f forward = sc_pinhole_forward(&eyes), facing = sc_fan_facing(fan);
    float level_length = sqrtf(forward.x * forward.x + forward.z * forward.z);
    sc_v3f level = {forward.x / level_length, 0, forward.z / level_length};
    CHECK(dot3(level, facing) > 0.9999f, "along his facing");
    CHECK(fabs(forward.y + 0.4226) < 0.001, "25 degrees down");
    sc_v3f back = {bowed.head.x - eyes.position.x, bowed.head.y - eyes.position.y, bowed.head.z - eyes.position.z};
    CHECK(dot3(back, forward) < 0, "his head behind the eye");
    sc_v3f phone, hand;
    sc_fan_phone_in_hand(&bowed, &phone, &hand);
    float px = 0, py = 9999;
    if (!sc_pinhole_project(&eyes, phone, 390, 844, &px, &py)) {
        py = 9999;
    }
    CHECK(py > 844, "the scene's phone below the view");
    step_to(&s, r, &p, 4055);
    sc_pinhole now = sc_session_camera(&s);
    CHECK(sc_interlude_is_browsing(&s.snapshot.ride.interlude.on) && same_camera(&now, &eyes), "still in his eyes, browsing");
    step_to(&s, r, &p, 4414);
    sc_session_done(&s);
    step_to(&s, r, &p, 4415);
    bool shot = false;
    for (int i = 0; i < s.snapshot.ride.event_count; i++) {
        const sc_ride_event *e = &s.snapshot.ride.events[i];
        shot = shot || (e->kind == SC_EVENT_FIRED && e->item == SC_ITEM_HOT_DOG && e->figure == 153 && e->part == 0);
    }
    CHECK(shot, "Done fires the hot dog at him");
    // RideRig.itemFlight: from the muzzle to his head.
    sc_v3f from = sc_camera_muzzle(&s.snapshot.car, &p), to = head;
    step_to(&s, r, &p, 4565);
    sc_v3f a = sc_pinhole_forward(&r->views[4415]), b = sc_pinhole_forward(&eyes);
    CHECK(memcmp(&r->views[4415].position, &eyes.position, sizeof eyes.position) == 0 && dot3(a, b) > 0.99999f, "his eyes on his phone at the shot");
    bool phone_downs = fabs(r->downs[4419] - 0.5) < 1e-6;
    for (int t = 3995; t <= 4415; t++) {
        phone_downs = phone_downs && r->downs[t] == 0;
    }
    for (int t = 4423; t <= 4564; t++) {
        phone_downs = phone_downs && r->downs[t] == 1;
    }
    bool faded = fabs(r->shares[4561] - 0.5) < 1e-6 && !r->has_down[4565] && r->shares[4565] == 0;
    for (int t = 3995; t <= 4556; t++) {
        faded = faded && r->shares[t] == 1;
    }
    CHECK(phone_downs && faded, "the phone drops as he watches the catch, the bubbles return at the end");
    float cx, cy;
    CHECK(sc_pinhole_project(&r->views[4427], from, 390, 844, &cx, &cy) && fabs(cx - 195) < 1 && fabs(cy - 422) < 1, "his eyes on the cannon: (%.2f, %.2f)",
          cx, cy);
    int seen = 0, last = -1;
    for (int t = 0; t < 20; t++) {
        float k = (float)t / 20;
        sc_v3f dog = {from.x + (to.x - from.x) * k, from.y + (to.y - from.y) * k + 2.5f * k * (1 - k), from.z + (to.z - from.z) * k};
        float x, y;
        if (sc_pinhole_project(&r->views[4415 + t], dog, 390, 844, &x, &y) && x >= 0 && x <= 390 && y >= 0 && y <= 844) {
            seen++;
            last = t;
        }
    }
    CHECK(seen >= 12 && last == 19, "the hot dog coming at him on the view: %d, last %d", seen, last);
    float hx, hy;
    CHECK(sc_pinhole_project(&r->views[4486], head, 390, 844, &hx, &hy) && fabs(hx - 195) < 20 && fabs(dist(r->views[4486].position, head) - 4.5) < 0.2,
          "facing him from the front");
    bool returned = !same_camera(&r->views[4556], &ride);
    for (int t = 4557; t <= 4565; t++) {
        returned = returned && same_camera(&r->views[t], &ride);
    }
    CHECK(returned, "back to the ride's view, held, and on as it was");
    bool smooth = true;
    int worst = -1;
    for (int t = 3905; t < 4565 && smooth; t++) {
        sc_v3f fa = sc_pinhole_forward(&r->views[t]), fb = sc_pinhole_forward(&r->views[t + 1]);
        smooth = dist(r->views[t + 1].position, r->views[t].position) < 3.5f && dot3(fa, fb) > 0.99452f;
        worst = smooth ? worst : t + 1;
    }
    CHECK(smooth, "no cut: the step into %d", worst);
    CHECK(s.snapshot.tick == 4565 && !s.snapshot.ride.interlude.has_on && sc_ride_jumbotron(&s.snapshot, &p, &has_result, &result) != SC_BOARD_FAN &&
              sc_session_accepts_stroke(&s),
          "the ride is back");
    sc_session_free(&s);
    free(r);
}

void test_presentation_cameras(void) {
    view_behind_the_turret();
    picture_on_another_view();
    zooms_with_the_core();
    film_pulses_and_stops();
    interlude_flies_into_his_eyes();
}

// MARK: RideRig (RevisionThreeDisplayTests, ViewTests, RevisionThreeFieldTests, WhaleyAimTests)

/// RevisionThreeDisplayTests.aimReadsFromAStillRingAndLockFromItsSteadyCross.
static void ring_styles(void) {
    double aims[5] = {0, 0.25, 0.5, 0.75, 1};
    sc_ring_style still[5];
    bool rising = true;
    for (int i = 0; i < 5; i++) {
        still[i] = sc_ride_ring_style(aims[i], false, 0.3, true);
        rising = rising && still[i].turn == 0 && still[i].level == 1 && (i == 0 || still[i].width > still[i - 1].width);
    }
    CHECK(rising && fabs(still[0].width - 3.6) < 1e-9 && fabs(still[4].width - 6) < 1e-9, "a still ring's width follows the aim alone");
    double glows[3] = {0, 0.5, 1};
    for (int i = 0; i < 3; i++) {
        sc_ring_style r = sc_ride_ring_style(0.5, false, glows[i], true);
        CHECK(memcmp(&r, &still[2], sizeof r) == 0, "the glow has no say with reduced motion");
    }
    for (int reduced = 0; reduced < 2; reduced++) {
        sc_ring_style r = sc_ride_ring_style(1, true, 0.2, reduced);
        CHECK(r.width == 6 && r.level == 1 && r.turn == 0, "lock is steady");
    }
    sc_ring_style moving = sc_ride_ring_style(0.5, false, 0.5, false);
    CHECK(fabs(moving.width - 3.4) < 1e-12 && fabs(moving.level - 0.675) < 1e-12 && moving.turn == 2, "the accepted ring pulses and turns");
    CHECK(sc_ride_lock_acquired(-1, 3) && !sc_ride_lock_acquired(3, 3) && !sc_ride_lock_acquired(-1, -1) && !sc_ride_lock_acquired(3, 4) &&
              !sc_ride_lock_acquired(3, -1),
          "the acquisition cue, once as a lock begins");
}

static sc_bubble bubble(int id, double x, double y, sc_fixed scale, bool frozen, bool moved, int uses) {
    sc_bubble b;
    memset(&b, 0, sizeof b);
    b.id = id, b.x = sc_fixed_from_double(x), b.y = sc_fixed_from_double(y), b.scale = scale;
    b.is_frozen = frozen, b.is_being_moved = moved, b.uses_left = uses;
    return b;
}

/// RevisionThreeDisplayTests.theFinalUseReadsInShapeAndClearsTheLockedReticle.
static void final_use_ring(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    sc_snapshot snap = s.snapshot;
    sc_bubble bubbles[2] = {bubble(1, 100, 300, p.ride.bubbles.normal_scale, true, false, 2), bubble(2, 250, 300, p.ride.bubbles.small_scale, true, false, 1)};
    snap.ride.bubbles = bubbles;
    snap.ride.bubble_count = 2;
    sc_picture_map m = sc_session_map(&s);
    sc_bubble_mark marks[2];
    int n = sc_ride_bubbles(&snap, &p, &m, marks, 2);
    CHECK(n == 2 && !marks[0].final_use && marks[1].final_use && marks[0].tint == 0 && marks[1].tint == 1, "the last use is red and broken-ringed");
    for (int i = 0; i < n; i++) {
        double r = marks[i].radius, line = fmin(3, fmax(1.5, r * 0.045)), half = (line + 1.5) / 2;
        double ring = r * SC_FINAL_USE_RING;
        CHECK(ring + half < r - 6, "clear of the locked ring at radius %.2f", r);
        CHECK(ring - half > r * 0.35 + 0.75, "clear of the lock's cross at radius %.2f", r);
        double xs[49], ys[49];
        sc_ride_final_use_points(marks[i].x, marks[i].y, ring, 48, xs, ys);
        bool round = true;
        for (int k = 0; k <= 48; k++) {
            round = round && fabs(hypot(xs[k] - marks[i].x, ys[k] - marks[i].y) - ring) < 1e-6;
        }
        double a = atan2(ys[0] - marks[i].y, xs[0] - marks[i].x) * 180 / M_PI, b = atan2(ys[48] - marks[i].y, xs[48] - marks[i].x) * 180 / M_PI;
        CHECK(round && fabs(a - (-28)) < 1e-6 && fabs(b - (-62)) < 1e-6, "its 34 degree break at the upper right: %.6f, %.6f", a, b);
    }
    double grey_red = 0.2126 * 1 + 0.7152 * 0.32 + 0.0722 * 0.36, grey_purple = 0.2126 * 0.72 + 0.7152 * 0.48 + 0.0722 * 1;
    CHECK(fabs(grey_red - grey_purple) < 0.12, "without colour the tints are nearly the same grey");
    sc_session_free(&s);
}

static sc_incident incident(int figure, int start, int end) {
    sc_incident i;
    memset(&i, 0, sizeof i);
    i.beep = 0, i.figure = figure, i.garden = false, i.symbol = SC_SYMBOL_HOT_DOG, i.start = start, i.end = end;
    i.aim = 0, i.locked = -1, i.lock_tick = -1, i.item = SC_ITEM_HOT_DOG, i.shot = -1, i.ended = -1, i.result = -1;
    return i;
}

static sc_alarm_result missed(int tick) {
    sc_alarm_result r = {0, 12, false, SC_SYMBOL_HOT_DOG, SC_ITEM_HOT_DOG, SC_SHOT_MISSED_REQUEST, tick, -1};
    return r;
}

/// ViewTests' constructed tick: a programme, an optional result decided at result_tick (< 0 for none), a featured
/// request (NULL for none).
static sc_snapshot constructed(sc_snapshot base, int t, int crew, bool native, const sc_incident *featured, int result_tick) {
    sc_snapshot s = base;
    s.tick = t;
    s.ride.pitcher.crew = crew;
    s.ride.whaley.shown = native;
    s.ride.has_incident = featured != NULL;
    if (featured) {
        s.ride.incident = *featured;
    }
    s.ride.has_last_result = result_tick >= 0;
    if (result_tick >= 0) {
        s.ride.last_result = missed(result_tick);
        s.ride.last_result_tick = result_tick;
    }
    return s;
}

/// ViewTests.thePictureUnderTheOverlaysIsTheFirstEligibleRow (and the featured request's hold from theOverlayTable).
static void board_programmes(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    sc_snapshot base = s.snapshot;
    base.ride.has_last_throw = false;
    base.ride.jumbo.has_zoom = false;
    base.ride.interlude.has_on = false;
    sc_incident live = incident(12, 120, 160);
    bool has;
    sc_alarm_result r;
    sc_snapshot c = constructed(base, 150, SC_CREW_FAN, false, &live, -1);
    CHECK(sc_ride_jumbotron(&c, &p, &has, &r) == SC_BOARD_FAN, "the phone visit owns the crew even over a featured request");
    int crews[3] = {SC_CREW_BALL, SC_CREW_PITCHER, SC_CREW_FREE};
    for (int i = 0; i < 3; i++) {
        c = constructed(base, 150, crews[i], true, &live, -1);
        CHECK(sc_ride_jumbotron(&c, &p, &has, &r) == SC_BOARD_CREW && !has, "a featured request before live baseball, the native game and the infield (%s)",
              sc_crew_subject_name(crews[i]));
    }
    c = constructed(base, 150, SC_CREW_BALL, true, NULL, -1);
    int ball = sc_ride_jumbotron(&c, &p, &has, &r);
    c = constructed(base, 150, SC_CREW_PITCHER, true, NULL, -1);
    int pitcher = sc_ride_jumbotron(&c, &p, &has, &r);
    CHECK(ball == SC_BOARD_BALL && pitcher == SC_BOARD_PITCHER, "live baseball before the native game");
    c = constructed(base, 150, SC_CREW_FREE, true, NULL, -1);
    CHECK(sc_ride_jumbotron(&c, &p, &has, &r) == SC_BOARD_WHALEY && !has, "the native game");
    c = constructed(base, 150, SC_CREW_FREE, false, NULL, 140);
    sc_alarm_result decided = missed(140);
    CHECK(sc_ride_jumbotron(&c, &p, &has, &r) == SC_BOARD_RESULT && has && r.figure == decided.figure && r.result == decided.result &&
              r.end_tick == decided.end_tick && r.shot == decided.shot,
          "the infield with a result");
    c = constructed(base, 150, SC_CREW_FREE, false, NULL, -1);
    CHECK(sc_ride_jumbotron(&c, &p, &has, &r) == SC_BOARD_BOARD, "and never a blank slate");
    sc_incident held = live;
    held.ended = 160;
    held.result = SC_SHOT_MISSED_REQUEST;
    c = constructed(base, 180, SC_CREW_PITCHER, false, &held, 160);
    CHECK(sc_ride_jumbotron(&c, &p, &has, &r) == SC_BOARD_CREW && has && r.result == SC_SHOT_MISSED_REQUEST, "the reaction shows its result");
    c = constructed(base, 150, SC_CREW_FREE, false, &live, -1);
    CHECK(sc_ride_jumbotron(&c, &p, &has, &r) == SC_BOARD_CREW && !has, "a live request on the board");
    sc_session_free(&s);
}

/// The cart's fade, a wheel's hop, the beat's glow and the menu's tally.
static void cart_fade_hop_beat_menu(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    sc_snapshot faded = s.snapshot;
    double fades[7] = {0, 0.3, 0.7, 1, 0.7, 0.3, 0};
    for (int i = 0; i < 7; i++) {
        faded.ride.pitcher.fade = sc_fixed_from_double(fades[i]);
        CHECK(fabs(sc_ride_cart_opacity(&faded) - (1 - (1 - SC_CART_DIMMED) * fades[i])) < 1e-4, "one opacity per fade value (%.1f)", fades[i]);
    }
    int n = p.ride.hop.ticks;
    float peak = 0;
    bool shaped = sc_ride_hop_lift(0, n) == 0 && sc_ride_hop_lift(n, n) == 0 && sc_ride_hop_lift(3, 0) == 0;
    for (int left = n; left > 0; left--) {
        float lift = sc_ride_hop_lift(left, n);
        shaped = shaped && lift >= 0 && lift <= 0.35f;
        peak = fmaxf(peak, lift);
    }
    CHECK(shaped && fabsf(peak - 0.35f) < 0.01f, "a hop rises to 0.35 m and lands (%d ticks, peak %.4f)", n, peak);
    sc_snapshot beat = s.snapshot;
    beat.ride.beat_phase = 7 * 65536;
    double on = sc_ride_beat_glow(&beat);
    beat.ride.beat_phase = 7 * 65536 + 8192;
    double eighth = sc_ride_beat_glow(&beat);
    beat.ride.beat_phase = 7 * 65536 + 16384;
    double quarter = sc_ride_beat_glow(&beat);
    CHECK(on == 1 && fabs(eighth - 0.5) < 1e-12 && quarter == 0, "the beat's glow fades over a quarter beat");
    sc_snapshot menu = s.snapshot;
    sc_incident live = incident(12, 120, 160);
    menu.ride.has_incident = true;
    menu.ride.incident = live;
    menu.ride.streak = 9;
    memset(&menu.ride.tally, 0, sizeof menu.ride.tally);
    menu.ride.tally.points = 120, menu.ride.tally.balks = 2, menu.ride.tally.served = 3, menu.ride.tally.held_fire = 1, menu.ride.tally.wrong = 4;
    sc_menu_line lines[5];
    int count = sc_ride_menu_tally(&menu, &p, lines);
    char points[48];
    snprintf(points, sizeof points, "Points 120 \xC3\x97%d", p.ride.beat.streak_cap < 9 ? p.ride.beat.streak_cap : 9);
    CHECK(count == 5 && strcmp(lines[0].text, "A fan is choosing") == 0 && strcmp(lines[1].text, points) == 0 && strcmp(lines[2].text, "Balks 2") == 0 &&
              strcmp(lines[3].text, "Called right 4") == 0 && strcmp(lines[4].text, "Called wrong 4") == 0 &&
              strcmp(lines[0].symbol, "exclamationmark.circle") == 0 && strcmp(lines[1].symbol, "music.note") == 0 &&
              strcmp(lines[2].symbol, "baseball") == 0 && strcmp(lines[3].symbol, "checkmark.circle.fill") == 0 && strcmp(lines[4].symbol, "xmark.circle") == 0,
          "the menu's tally: '%s' '%s'", count > 1 ? lines[1].text : "", count > 2 ? lines[2].text : "");
    menu.ride.has_incident = false;
    menu.ride.streak = 1;
    menu.ride.tally.balks = 0;
    count = sc_ride_menu_tally(&menu, &p, lines);
    CHECK(count == 3 && strcmp(lines[0].text, "Points 120") == 0, "no streak, no balks, nobody choosing");
    sc_session_free(&s);
}

// WhaleyAimTests' fixture: a fan 40 m ahead of the turret camera, a live request from him and a held bubble.
typedef struct aim_fixture {
    sc_game game;
    sc_snapshot snapshot;
    sc_figure fan;
    sc_bubble bubbles[2];
    sc_stadium_parameters p;
} aim_fixture;

static void aim_fixture_make(aim_fixture *f, const sc_stadium_parameters *p, sc_fixed zoom, sc_fixed fade) {
    f->p = *p;
    sc_game_init(&f->game, &f->p);
    sc_input none = sc_input_none();
    f->snapshot = sc_game_step(&f->game, &none);
    f->snapshot.ride.zoom = zoom;
    f->snapshot.ride.pitcher.fade = fade;
    sc_turret_camera camera = sc_turret_camera_make(f->snapshot.car.x, f->snapshot.car.z, &f->p, zoom, fade, NULL);
    sc_vec3 head = sc_v3_add(sc_v3_add(sc_v3_add(camera.eye, sc_v3_scaled(camera.basis.forward, sc_fixed_from_double(40))),
                                       sc_v3_scaled(camera.basis.right, sc_fixed_from_double(8))),
                             sc_v3_scaled(camera.basis.up, sc_fixed_from_double(4)));
    sc_figure fan = {head.x, 0, head.z, head.y, head.y - sc_fixed_from_double(0.7), sc_fixed_from_double(0.25), sc_fixed_from_double(0.45)};
    f->fan = fan;
    f->snapshot.ride.has_incident = true;
    f->snapshot.ride.incident = incident(0, 100, 200);
    f->bubbles[0] = bubble(7, 0, 0, SC_ONE, true, true, 2);
    f->bubbles[0].x = sc_mul(f->p.picture.width, SC_HALF);
    f->bubbles[0].y = sc_mul(f->p.picture.height, SC_HALF);
    f->snapshot.ride.bubbles = f->bubbles;
    f->snapshot.ride.bubble_count = 1;
}

static bool aim_at(const aim_fixture *f, sc_v3f *out) { return sc_ride_whaley_aim(&f->snapshot, &f->p, &f->fan, 1, NULL, out); }

static void whaley_aim(void) {
    sc_stadium_parameters p = stadium();
    aim_fixture *f = calloc(1, sizeof *f);
    sc_v3f t;
    aim_fixture_make(f, &p, SC_ONE, 0);
    f->snapshot.ride.has_incident = false;
    bool none = !aim_at(f, &t);
    f->snapshot.ride.has_incident = true;
    f->bubbles[0].is_being_moved = false;
    none = none && !aim_at(f, &t);
    f->bubbles[0].is_being_moved = true;
    f->bubbles[0].is_frozen = false;
    none = none && !aim_at(f, &t);
    CHECK(none, "a live, visible reticle is needed to look away from the road");
    sc_game_free(&f->game);

    sc_picture_parameters pictures[2] = {{sc_fixed_from_double(390), sc_fixed_from_double(844)}, {sc_fixed_from_double(1194), sc_fixed_from_double(834)}};
    sc_fixed zooms[2] = {SC_ONE, sc_fixed_from_double(1.8)}, fades[2] = {0, SC_ONE};
    for (int a = 0; a < 2; a++) {
        sc_stadium_parameters q = stadium();
        q.picture = pictures[a];
        for (int z = 0; z < 2; z++) {
            for (int d = 0; d < 2; d++) {
                aim_fixture_make(f, &q, zooms[z], fades[d]);
                sc_pinhole camera = sc_camera_turret_at(&f->snapshot, &q);
                float w = (float)sc_fixed_to_double(q.picture.width), h = (float)sc_fixed_to_double(q.picture.height);
                sc_v3f head = sc_scene(sc_figure_head(&f->fan)), forward = sc_pinhole_forward(&camera);
                float points[4][2] = {{0.25f, 0.5f}, {0.75f, 0.5f}, {0.5f, 0.25f}, {0.5f, 0.75f}};
                sc_v3f targets[4];
                bool ok = true;
                for (int k = 0; k < 4; k++) {
                    float px = points[k][0] * w, py = points[k][1] * h;
                    f->bubbles[0].x = sc_fixed_from_double((double)px);
                    f->bubbles[0].y = sc_fixed_from_double((double)py);
                    sc_v3f again;
                    float x, y;
                    ok = ok && aim_at(f, &targets[k]) && sc_pinhole_project(&camera, targets[k], w, h, &x, &y) && hypotf(x - px, y - py) < 0.2f;
                    sc_v3f off = {targets[k].x - head.x, targets[k].y - head.y, targets[k].z - head.z};
                    ok = ok && fabsf(dot3(off, forward)) < 0.01f && aim_at(f, &again) && memcmp(&again, &targets[k], sizeof again) == 0;
                }
                CHECK(ok && dist(targets[1], targets[0]) > 1 && targets[2].y > targets[3].y, "the held reticle on the fan's depth plane (picture %d, zoom %d, fade %d)",
                      a, z, d);
                sc_game_free(&f->game);
            }
        }
    }

    aim_fixture_make(f, &p, SC_ONE, 0);
    f->snapshot.ride.incident.locked = 7;
    f->bubbles[1] = f->bubbles[0];
    f->bubbles[1].is_being_moved = false;
    f->bubbles[0] = bubble(8, 0, 0, SC_ONE, true, true, 2);
    f->snapshot.ride.bubble_count = 2;
    sc_v3f head = sc_scene(sc_figure_head(&f->fan));
    CHECK(aim_at(f, &t) && memcmp(&t, &head, sizeof t) == 0, "a locked reticle looks at the fan's head, and lock comes first");
    sc_game_free(&f->game);

    aim_fixture_make(f, &p, sc_fixed_from_double(1.8), SC_HALF);
    sc_turret_camera camera = sc_turret_camera_make(f->snapshot.car.x, f->snapshot.car.z, &p, f->snapshot.ride.zoom, f->snapshot.ride.pitcher.fade, NULL);
    sc_picture_point q;
    sc_v3f held_target, locked_target;
    bool ok = sc_turret_point(&camera, sc_figure_head(&f->fan), &q);
    f->bubbles[0].x = q.x, f->bubbles[0].y = q.y;
    ok = ok && aim_at(f, &held_target);
    f->snapshot.ride.incident.locked = 7;
    ok = ok && aim_at(f, &locked_target);
    CHECK(ok && dist(held_target, locked_target) < 0.02f, "no change of depth as the reticle locks: %.4f", dist(held_target, locked_target));
    sc_game_free(&f->game);

    aim_fixture_make(f, &p, SC_ONE, 0);
    f->snapshot.ride.incident.locked = 7;
    f->snapshot.ride.bubble_count = 0;
    bool released = !aim_at(f, &t);
    sc_game_free(&f->game);
    aim_fixture_make(f, &p, SC_ONE, 0);
    f->snapshot.ride.incident.ended = f->snapshot.tick;
    released = released && sc_ride_crew_doll(&f->snapshot) != NULL && !aim_at(f, &t);
    sc_game_free(&f->game);
    aim_fixture_make(f, &p, SC_ONE, 0);
    f->snapshot.ride.incident.figure = 99;
    released = released && !aim_at(f, &t);
    f->snapshot.ride.incident.locked = 7;
    released = released && !aim_at(f, &t);
    CHECK(released, "lost targets and settled results release the gaze");
    sc_game_free(&f->game);

    aim_fixture_make(f, &p, SC_ONE, 0);
    f->snapshot.ride.jumbo.has_zoom = true;
    sc_jumbo_zoom zoom = {7, 1, false, 0, 0, SC_ONE};
    f->snapshot.ride.jumbo.zoom = zoom;
    bool suspended = !aim_at(f, &t);
    f->snapshot.ride.jumbo.has_zoom = false;
    f->snapshot.ride.interlude.has_on = true;
    sc_interlude visit = {0, 1, SC_INTERLUDE_TURNING_IN, 1, 0, -1, 0, 0, SC_ONE};
    f->snapshot.ride.interlude.on = visit;
    suspended = suspended && !aim_at(f, &t);
    CHECK(suspended, "the board's game and the phone suspend Whaley's aim");
    sc_game_free(&f->game);

    aim_fixture_make(f, &p, SC_ONE, 0);
    camera = sc_turret_camera_make(f->snapshot.car.x, f->snapshot.car.z, &p, f->snapshot.ride.zoom, f->snapshot.ride.pitcher.fade, NULL);
    sc_vec3 behind = sc_v3_sub(camera.eye, sc_v3_scaled(camera.basis.forward, sc_fixed_from_double(40)));
    f->fan.x = behind.x, f->fan.z = behind.z, f->fan.head_y = behind.y;
    CHECK(aim_at(f, &t) && fabsf(dist(t, sc_scene(camera.eye)) - 60) < 0.01f, "a fan behind the camera: look 60 m ahead");
    f->snapshot.ride.zoom = 0;
    bool invalid = !aim_at(f, &t);
    f->snapshot.ride.zoom = 1;
    invalid = invalid && !aim_at(f, &t);
    f->snapshot.ride.zoom = SC_ONE;
    f->p.picture.height = 0;
    invalid = invalid && !aim_at(f, &t);
    CHECK(invalid, "no aim through a zero zoom, a zero field tangent or a zero picture");
    sc_game_free(&f->game);
    free(f);
}

void test_presentation_rig(void) {
    ring_styles();
    final_use_ring();
    board_programmes();
    cart_fade_hop_beat_menu();
    whaley_aim();
}

// MARK: The cart (RevisionThreeFieldTests, SceneTests)

/// RevisionThreeFieldTests.theShellFollowsEachWheelWhileTheDishAndFittingKeepTheirPlaces.
static void shell_follows_each_wheel(void) {
    sc_stadium_parameters p = stadium();
    fc_fitting t;
    CHECK(fitting_from_assets(&t), "the service fitting's measurements from cart-turntable.glb");
    sc_game game;
    sc_game_init(&game, &p);
    sc_input none = sc_input_none();
    sc_snapshot start = sc_game_step(&game, &none);
    start.ride.has_last_throw = false;
    start.ride.pitcher.has_throw = false;
    const sc_bullpen_cart_parameters *h = &p.ride.bullpen_cart;
    int n = p.ride.hop.ticks;
    // The arch's measured travel (DD-H1, car.travel) bounds every wheel's motion against the shell.
    const float travel = 0.195f;
    float origin = (float)sc_fixed_to_double(h->wheel_height) + SC_RIDE_HEIGHT;
    int shapes[64][4], count = 0;
    for (int left = n; left >= 0 && count + 4 <= 64; left -= 2) {
        int s4[4][4] = {{0, 0, left, 0}, {0, left, 0, 0}, {0, left, left, 0}, {left, left, left, left}};
        memcpy(shapes[count], s4, sizeof s4);
        count += 4;
    }
    double headings[4] = {0, 0.25, 0.6, 0.85};
    sc_cart_pose resting;
    bool has_resting = false;
    int failures = 0;
    for (int hd = 0; hd < 4; hd++) {
        for (int k = 0; k < count; k++) {
            sc_snapshot s = start;
            s.tick = 500;
            memcpy(s.ride.hops, shapes[k], sizeof s.ride.hops);
            s.car.heading = sc_fixed_from_double(headings[hd]);
            sc_cart_pose pose = sc_cart_pose_make(&s, &p, &t);
            for (int w = 0; w < 4; w++) {
                bool rear = w < 2, left = w % 2 == 0;
                sc_v3f rest = {(float)sc_fixed_to_double(left ? -h->wheel_side : h->wheel_side), (float)sc_fixed_to_double(h->wheel_height) - origin,
                               (float)sc_fixed_to_double(rear ? h->wheel_back : -h->wheel_front)};
                sc_v3f at = sc_cart_on_body(&pose, rest);
                sc_v3f d = {pose.wheels[w].x - at.x, pose.wheels[w].y - at.y, pose.wheels[w].z - at.z};
                float along = dot3(d, pose.up);
                if (!(fabsf(along) <= travel - 0.01f)) {
                    failures++;
                }
            }
            bool seated = dist(pose.driver, sc_cart_on_body(&pose, sc_cart_driver_seat)) < 1e-5f;
            sc_v3f dish = sc_scene_xyz(sc_fixed_to_double(s.car.x), sc_fixed_to_double(p.muzzle_height) - 0.15, sc_fixed_to_double(s.car.z));
            sc_v3f m0 = sc_camera_muzzle(&s.car, &p), m1 = sc_camera_muzzle(&start.car, &p);
            bool still = memcmp(&pose.turret, &dish, sizeof dish) == 0 && memcmp(&m0, &m1, sizeof m0) == 0;
            sc_v3f race = sc_cart_on_body(&pose, sc_v3f_make(0, t.race - origin, 0));
            float strut_length, starts[3];
            sc_v3f axis = sc_cart_strut(&pose, &strut_length);
            sc_cart_strut_stages(&pose, &t, starts);
            bool fitted = dist(pose.race, race) < 1e-5f && t.stage[0] - starts[1] >= 0.05f && starts[1] + t.stage[1] - starts[2] >= 0.05f &&
                          strut_length - fmaxf(t.stage[0], starts[1] + t.stage[1]) >= 0.05f && fminf(starts[2], starts[1]) - 0.062f >= 0.02f &&
                          acosf(fminf(1, fmaxf(-1, axis.y))) < 0.15f;
            if (!(seated && still && fitted)) {
                failures++;
            }
            if (!has_resting && hd == 0 && shapes[k][0] == 0 && shapes[k][1] == 0 && shapes[k][2] == 0 && shapes[k][3] == 0) {
                resting = pose;
                has_resting = true;
            }
        }
    }
    CHECK(failures == 0, "the shell follows each wheel within its arch, the driver rides the cabin, the dish and its fitting stay joined (%d failed)",
          failures);
    CHECK(has_resting, "a resting pose");
    // At rest the drawn outlets are the core's emission points. (The Swift test takes the emission points from the start
    // car at its own heading, 0.24 turns, and the resting pose at heading 0; the port compares the same car.)
    sc_car level = start.car;
    level.heading = 0;
    for (int k = 0; has_resting && k < 2; k++) {
        sc_fixed side = k == 0 ? -h->pipe_side : h->pipe_side;
        sc_v3f core = sc_scene(sc_kart_point(&level, side, -h->pipe_back, h->pipe_height));
        CHECK(dist(resting.outlets[k], core) < 1e-4f, "outlet %d at its emission point", k);
    }
    sc_turret_camera cam = sc_turret_camera_make(start.car.x, start.car.z, &p, start.ride.zoom, start.ride.pitcher.fade, NULL);
    sc_bullpen_cart_on_picture still, during;
    sc_bullpen_cart_on_picture_make(&still, &cam, &start.car, h);
    sc_snapshot hopped = start;
    hopped.ride.hops[1] = n / 2;
    sc_bullpen_cart_on_picture_make(&during, &cam, &hopped.car, h);
    CHECK(memcmp(still.pipes, during.pipes, sizeof still.pipes) == 0, "the core's projected outlets ignore the hop");
    sc_game_free(&game);
}

/// SceneTests.wheelsRollWithSignedTravelAlongTheHeading: a synthetic drive along a path, optional lifts per tick.
static void rolls(double (*path)[3], int count, int lift_from, float out[4]) {
    sc_stadium_parameters p = stadium();
    sc_game game;
    sc_game_init(&game, &p);
    sc_input none = sc_input_none();
    sc_snapshot start = sc_game_step(&game, &none);
    sc_wheel_track track;
    memset(&track, 0, sizeof track);
    sc_turf_wear wear;
    sc_turf_wear_init(&wear);
    for (int n = 0; n < count; n++) {
        sc_snapshot s = start;
        s.tick = n + 1;
        s.car.x = sc_fixed_from_double(path[n][0]);
        s.car.z = sc_fixed_from_double(path[n][1]);
        s.car.heading = sc_fixed_from_double(path[n][2]);
        int lifted[4] = {lift_from >= 0 && n > lift_from ? 6 : 0, 0, 0, 0};
        memcpy(s.ride.hops, lifted, sizeof lifted);
        s.ride.event_count = 0;
        sc_wheel_track_step(&track, &s, &p, &wear);
    }
    memcpy(out, track.roll, sizeof track.roll);
    sc_turf_wear_free(&wear);
    sc_game_free(&game);
}

static void wheels_roll(void) {
    double forward[60][3], backward[60][3], turned[60][3];
    for (int n = 0; n < 60; n++) {
        forward[n][0] = 0, forward[n][1] = 80 + n * 0.05, forward[n][2] = 0;
        backward[n][0] = 0, backward[n][1] = 80 - n * 0.05, backward[n][2] = 0;
        turned[n][0] = 0, turned[n][1] = 80 - n * 0.05, turned[n][2] = 0.5;
    }
    float ahead[4], behind[4], u_turn[4], lifted[4], jumped[4];
    rolls(forward, 60, -1, ahead);
    rolls(backward, 60, -1, behind);
    rolls(turned, 60, -1, u_turn);
    rolls(forward, 60, 20, lifted);
    double teleport[2][3] = {{0, 80, 0}, {30, 10, 0}};
    rolls(teleport, 2, -1, jumped);
    bool signs = true, opposite = true, after_turn = true, still = true;
    for (int k = 0; k < 4; k++) {
        signs = signs && ahead[k] < 0 && behind[k] > 0;
        opposite = opposite && fabsf(ahead[k] + behind[k]) < 1e-3f;
        after_turn = after_turn && u_turn[k] < 0;
        still = still && jumped[k] == 0;
    }
    CHECK(signs && opposite, "forward travel rolls every wheel one way, reversing rolls it back, equal and opposite");
    CHECK(after_turn, "after a U-turn the cart still rolls forward along its own heading");
    CHECK(fabsf(lifted[0] - ahead[0]) < 1e-4f, "a lifted wheel keeps turning with the cart's travel");
    CHECK(still, "a relocation adds no spin");
}

static void detail_switch(void) {
    sc_detail_switch d = sc_detail_switch_make(SC_DETAIL_FINE);
    bool a = sc_detail_switch_update(&d, 100), b = sc_detail_switch_update(&d, 102), c = sc_detail_switch_update(&d, 91), e = sc_detail_switch_update(&d, 90);
    CHECK(!a && b && c && !e, "the switch holds its choice within 6 percent of the cutoff");
    float px = sc_detail_pixels(3.5f, 10, 60, SC_DETAIL_REFERENCE_PIXELS);
    CHECK(fabsf(px - 3.5f * 2532 / (2 * 10 * (float)tan(M_PI / 6))) < 0.01f && sc_detail_pixels(1, 0, 60, 100) > 1e38f, "the projected size");
}

static bool frame_near(const sc_frame *a, const sc_frame *b, float tolerance) {
    const sc_v3f *x = &a->origin, *y = &b->origin;
    for (int i = 0; i < 4; i++) {
        if (dist(x[i], y[i]) > tolerance) {
            return false;
        }
    }
    return true;
}

/// The cart's pieces where StadiumScene puts them.
static void cart_pieces(void) {
    sc_stadium_parameters p = stadium();
    sc_session s;
    sc_session_init(&s, &p);
    ticks(&s, 400);
    sc_snapshot snap = s.snapshot;
    snap.ride.hops[2] = p.ride.hop.ticks / 2;
    sc_cart_look look;
    memset(&look, 0, sizeof look);
    look.constructed = true;
    look.detail = true;
    CHECK(fitting_from_assets(&look.fitting), "the fitting");
    float roll[4] = {0.3f, -1.2f, 2.0f, 0};
    sc_cart_placement placed[SC_CART_PLACEMENTS];
    int n = sc_cart_scene(&snap, &p, &look, roll, s.game.figures, s.game.figure_count, NULL, placed);
    CHECK(n == 19, "Field's cart: body, fine paint, four wheels, mount and barrel, the fitting's four, the flame and Whaley's six: %d", n);
    sc_cart_pose pose = sc_cart_pose_make(&snap, &p, &look.fitting);
    sc_frame shell = {pose.body, pose.right, pose.up, pose.aft};
    int wheels = 0;
    for (int i = 0; i < n; i++) {
        const sc_cart_placement *c = &placed[i];
        switch (c->piece) {
        case SC_PIECE_BODY:
        case SC_PIECE_DETAIL:
            CHECK(frame_near(&c->frame, &shell, 0), "the shell's frame");
            break;
        case SC_PIECE_WHEEL: {
            wheels++;
            CHECK(dist(c->frame.origin, pose.wheels[c->wheel]) == 0, "wheel %d at its hub", c->wheel);
            // The axle along the heading's right, the left wheels turned outward.
            double rx, rz;
            sc_scene_right(sc_fixed_to_double(snap.car.heading), &rx, &rz);
            sc_v3f right = sc_v3f_make((float)rx, 0, -(float)rz);
            bool left = c->wheel == SC_WHEEL_REAR_LEFT || c->wheel == SC_WHEEL_FRONT_LEFT;
            CHECK(fabsf(dot3(c->frame.x, right) - (left ? -1.0f : 1.0f)) < 1e-5f, "wheel %d's axle outward", c->wheel);
            break;
        }
        case SC_PIECE_BARREL: {
            const sc_frame *turret = NULL;
            for (int j = 0; j < n; j++) {
                turret = placed[j].piece == SC_PIECE_TURRET ? &placed[j].frame : turret;
            }
            sc_v3f pivot = turret ? sc_frame_point(turret, sc_cart_barrel_pivot) : sc_v3f_make(0, 0, 0);
            CHECK(turret && dist(c->frame.origin, pivot) < 1e-6f, "the barrel on its pivot in the mount");
            float pitch = sc_ride_barrel_pitch(&snap, &p, s.game.figures, s.game.figure_count);
            CHECK(fabsf(asinf(c->frame.z.y) + pitch) < 1e-4f, "the barrel's muzzle (-z) pitched up by the barrel's pitch");
            break;
        }
        case SC_PIECE_FLAME:
            CHECK(dist(c->frame.origin, pose.driver) == 0, "the flame in its seat");
            break;
        case SC_PIECE_WHALEY: {
            sc_whaley_pose w = sc_whaley_motion(sc_cart_whaley_origin(&snap, &p), sc_fixed_to_double(snap.car.heading), NULL, sc_ride_spray_shown(&snap, false),
                                                snap.tick, snap.ride.beat_phase);
            CHECK(dist(c->frame.origin, w.position) == 0, "Whaley in the cradle");
            break;
        }
        default:
            break;
        }
    }
    CHECK(wheels == 4, "four wheels");
    look.constructed = false;
    n = sc_cart_scene(&snap, &p, &look, roll, s.game.figures, s.game.figure_count, NULL, placed);
    bool plain = n == 14;
    for (int i = 0; i < n; i++) {
        plain = plain && placed[i].piece != SC_PIECE_DETAIL && placed[i].piece != SC_PIECE_TURNTABLE && placed[i].piece != SC_PIECE_STRUT_LOWER;
        if (placed[i].piece == SC_PIECE_WHEEL) {
            sc_frame heading = sc_scene_orientation(sc_fixed_to_double(snap.car.heading));
            plain = plain && fabsf(dot3(placed[i].frame.x, heading.x) - 1) < 1e-5f;
        }
    }
    CHECK(plain, "the Revision 1 cart: no fitting or fine paint, its wheels as they lie");
    sc_session_free(&s);
}

/// The scene's own numbers, transcribed a second time from StadiumScene, CartPose and WhaleyMotion (pinned above), so a
/// slip in either copy shows.
static void scene_constants(void) {
    sc_v3f seat = {-0.35f, 1.15f - (0.34f + 0.25f), -0.2f}, pivot = {0, 0.1f, -0.55f};
    CHECK(memcmp(&sc_cart_driver_seat, &seat, sizeof seat) == 0 && SC_RIDE_HEIGHT == 0.25f && memcmp(&sc_cart_barrel_pivot, &pivot, sizeof pivot) == 0,
          "the driver's seat, the ride height and the barrel's pivot");
    sc_stadium_parameters p = stadium();
    sc_snapshot s;
    memset(&s, 0, sizeof s);
    s.car.x = sc_fixed_from_double(3), s.car.z = sc_fixed_from_double(-7);
    s.turret = sc_fixed_from_double(0.25);
    sc_v3f w = sc_cart_whaley_origin(&s, &p);
    sc_v3f expect = sc_scene_xyz(3 - sin(0.25 * 2 * M_PI) * 0.6, sc_fixed_to_double(p.muzzle_height) + 0.3, -7 - cos(0.25 * 2 * M_PI) * 0.6);
    CHECK(memcmp(&w, &expect, sizeof w) == 0, "Whaley 0.6 m behind the dish's centre along the turret, 0.3 m over the muzzle");
    // A target 45 degrees off the road: the body takes the turn less its periodic share for the eyes, 12 degrees at most.
    sc_v3f target = {-20, 0, -20};
    sc_whaley_pose pose = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, &target, NULL, 0, 0);
    float change = (float)(M_PI / 4);
    CHECK(fabsf(pose.yaw - (change - sinf(change) * (12 * FPI / 180))) < 1e-5f, "the body's yaw keeps the eyes' share: %.6f", pose.yaw);
}

void test_presentation_cart(void) {
    scene_constants();
    shell_follows_each_wheel();
    wheels_roll();
    detail_switch();
    cart_pieces();
}

// MARK: The mascots (FlameMascotTests, WhaleyEyeTests, WhaleyMotionTests, WhaleyIdleTests, WhaleyRoundedTests)

static sc_v3f at3(const float *a, uint32_t i) { return sc_v3f_make(a[3 * i], a[3 * i + 1], a[3 * i + 2]); }
static sc_v3f sub3(sc_v3f a, sc_v3f b) { return sc_v3f_make(a.x - b.x, a.y - b.y, a.z - b.z); }
static sc_v3f cross3(sc_v3f a, sc_v3f b) { return sc_v3f_make(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }

/// A position to the micrometre, for welding by position.
typedef struct point_key {
    long x, y, z;
} point_key;

static point_key key(sc_v3f v) {
    point_key k = {lroundf(v.x * 1000000), lroundf(v.y * 1000000), lroundf(v.z * 1000000)};
    return k;
}

static bool same_key(point_key a, point_key b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

static void flame(void) {
    sc_mascot_mesh parts[SC_FLAME_BANDS];
    sc_flame_parts(parts);
    bool palette = true, round = true, both = true, flat = true;
    int triangles = 0;
    for (int b = 0; b < SC_FLAME_BANDS; b++) {
        const sc_mascot_mesh *m = &parts[b];
        palette = palette && memcmp(m->paint, sc_flame_palette[b], sizeof m->paint) == 0 && m->index_count > 0;
        bool front = false, rear = false;
        for (int v = 0; v < m->vertex_count; v++) {
            sc_v3f q = at3(m->positions, (uint32_t)v), n = at3(m->normals, (uint32_t)v);
            front = front || q.z < -0.01f;
            rear = rear || q.z > 0.01f;
            round = round && fabsf(sqrtf(dot3(q, q)) - 0.30f) < 0.00001f && fabsf(dot3(n, n) - 1) < 0.00001f && dot3(q, n) > 0;
        }
        both = both && front && rear;
        for (int i = 0; i < m->index_count; i += 3) {
            sc_v3f a = at3(m->positions, m->indices[i]), bb = at3(m->positions, m->indices[i + 1]), c = at3(m->positions, m->indices[i + 2]);
            sc_v3f n = at3(m->normals, m->indices[i]);
            sc_v3f n1 = at3(m->normals, m->indices[i + 1]), n2 = at3(m->normals, m->indices[i + 2]);
            sc_v3f radial = sc_v3f_make(n.x - a.x / SC_FLAME_RADIUS, n.y - a.y / SC_FLAME_RADIUS, n.z - a.z / SC_FLAME_RADIUS);
            flat = flat && memcmp(&n, &n1, sizeof n) == 0 && memcmp(&n, &n2, sizeof n) == 0 && fabsf(dot3(n, sub3(bb, a))) < 0.000001f &&
                   fabsf(dot3(n, sub3(c, a))) < 0.000001f && dot3(radial, radial) > 0.001f;
            triangles++;
        }
    }
    CHECK(palette, "the original palette, red, orange, yellow and white");
    CHECK(round && both, "every colour on the same orb, seen from the front and the rear camera");
    CHECK(flat && triangles > 100 && triangles < 600, "broad flat facets, %d triangles", triangles);
    bool core = true;
    for (int v = 0; v < parts[3].vertex_count; v++) {
        core = core && fabsf(parts[3].positions[3 * v + 2]) > SC_FLAME_RADIUS * 0.95f;
    }
    CHECK(core, "white is a small front and rear core");
    // Outward faces and no open or overlapping edges, welded by position across the bands.
    int edges = 0, capacity = 4096;
    point_key(*directed)[2] = malloc(sizeof *directed * (size_t)capacity);
    bool outward = true;
    for (int b = 0; b < SC_FLAME_BANDS; b++) {
        const sc_mascot_mesh *m = &parts[b];
        for (int i = 0; i < m->index_count; i += 3) {
            sc_v3f v[3] = {at3(m->positions, m->indices[i]), at3(m->positions, m->indices[i + 1]), at3(m->positions, m->indices[i + 2])};
            sc_v3f centre = sc_v3f_make(v[0].x + v[1].x + v[2].x, v[0].y + v[1].y + v[2].y, v[0].z + v[1].z + v[2].z);
            outward = outward && dot3(cross3(sub3(v[1], v[0]), sub3(v[2], v[0])), centre) > 0;
            for (int e = 0; e < 3 && edges < capacity; e++) {
                directed[edges][0] = key(v[e]);
                directed[edges][1] = key(v[(e + 1) % 3]);
                edges++;
            }
        }
    }
    bool closed = edges > 0;
    for (int i = 0; i < edges && closed; i++) {
        int same = 0, reverse = 0;
        for (int j = 0; j < edges; j++) {
            same += same_key(directed[j][0], directed[i][0]) && same_key(directed[j][1], directed[i][1]);
            reverse += same_key(directed[j][0], directed[i][1]) && same_key(directed[j][1], directed[i][0]);
        }
        closed = same == 1 && reverse == 1;
    }
    free(directed);
    CHECK(outward && closed, "outward faces, and every edge joins exactly one neighbouring face");
    for (int b = 0; b < SC_FLAME_BANDS; b++) {
        sc_mascot_mesh_free(&parts[b]);
    }
    CHECK(sc_flame_roll(0) == 0 && fabsf(sc_flame_roll(30) - FPI / 6) < 0.00001f && fabsf(sc_flame_roll(180) - FPI) < 0.00001f && sc_flame_roll(360) == 0,
          "the legacy roll rate");
    int ticks_[6] = {0, 17, 60, 359, 720, 1000000};
    bool repeat = true;
    for (int i = 0; i < 6; i++) {
        float a = sc_flame_roll(ticks_[i]);
        repeat = repeat && a == sc_flame_roll(ticks_[i] + 360) && isfinite(a) && a >= 0 && a < 2 * FPI;
    }
    CHECK(repeat, "the roll repeats every 360 ticks and never accumulates");
}

static const sc_whaley_part *part_named(const sc_whaley_part *parts, const char *name, float side) {
    for (int i = 0; i < SC_WHALEY_PARTS; i++) {
        if (strcmp(parts[i].name, name) == 0 && parts[i].centre.x * side > 0) {
            return &parts[i];
        }
    }
    return NULL;
}

static sc_v3f eye_gaze(float yaw_degrees, float pitch_degrees) {
    float yaw = yaw_degrees * FPI / 180, pitch = pitch_degrees * FPI / 180;
    return sc_v3f_make(sinf(yaw) * cosf(pitch), sinf(pitch), -cosf(yaw) * cosf(pitch));
}

static void whaley_eyes(void) {
    sc_whaley_part parts[SC_WHALEY_PARTS];
    sc_whaley_parts(parts);
    for (int k = 0; k < 2; k++) {
        float side = k == 0 ? -1.0f : 1.0f;
        const sc_whaley_part *pupil = part_named(parts, "pupil", side), *glint = part_named(parts, "eye-glint", side), *eye = part_named(parts, "eye", side);
        if (!pupil || !glint || !eye) {
            CHECK(false, "both eyes' parts");
            return;
        }
        sc_v3f zero = sc_whaley_gaze_offset(pupil, sc_v3f_make(0, 0, -1));
        CHECK(zero.x == 0 && zero.y == 0 && zero.z == 0, "no offset looking ahead");
        float yaws[5] = {-40, -12, 0, 12, 40}, pitches[3] = {-35, 0, 35};
        bool follows = true;
        for (int y = 0; y < 5; y++) {
            for (int q = 0; q < 3; q++) {
                sc_v3f g = eye_gaze(yaws[y], pitches[q]);
                sc_v3f o = sc_whaley_gaze_offset(pupil, g), og = sc_whaley_gaze_offset(glint, g);
                follows = follows && memcmp(&o, &og, sizeof o) == 0 && (yaws[y] == 0 ? o.x == 0 : o.x * yaws[y] > 0) &&
                          (pitches[q] == 0 ? o.y == 0 : o.y * pitches[q] > 0) && fabsf(o.x) <= 0.03501f && fabsf(o.y) <= 0.04001f && isfinite(o.z);
            }
        }
        CHECK(follows, "the pupils look toward the aim and their glints follow (side %.0f)", side);
        float rest_inset = pupil->centre.z - (eye->centre.z - eye->radii.z * sqrtf(1 - powf((pupil->centre.x - eye->centre.x) / eye->radii.x, 2) -
                                                                                      powf((pupil->centre.y - eye->centre.y) / eye->radii.y, 2)));
        bool inside = true;
        for (int yaw = -40; yaw <= 40; yaw += 10) {
            for (int pitch = -35; pitch <= 35; pitch += 7) {
                sc_v3f o = sc_whaley_gaze_offset(pupil, eye_gaze((float)yaw, (float)pitch));
                sc_v3f c = sc_v3f_make(pupil->centre.x + o.x, pupil->centre.y + o.y, pupil->centre.z + o.z);
                float x = (c.x - eye->centre.x) / eye->radii.x, y = (c.y - eye->centre.y) / eye->radii.y;
                float surface = eye->centre.z - eye->radii.z * sqrtf(1 - x * x - y * y);
                inside = inside && fabsf(c.z - surface - rest_inset) < 0.000001f;
                for (int sample = 0; sample < 72; sample++) {
                    float angle = (float)sample / 72 * 2 * FPI;
                    float u = (c.x + pupil->radii.x * cosf(angle) - eye->centre.x) / eye->radii.x;
                    float v = (c.y + pupil->radii.y * sinf(angle) - eye->centre.y) / eye->radii.y;
                    inside = inside && u * u + v * v < 1;
                }
            }
        }
        CHECK(inside, "the pupil keeps its inset in the white and stays inside it (side %.0f)", side);
        sc_v3f bad[4] = {{0, 0, 0}, {NAN, 0, -1}, {0, INFINITY, -1}, {0, 0, -INFINITY}};
        bool zeros = true;
        for (int i = 0; i < 4; i++) {
            sc_v3f o = sc_whaley_gaze_offset(pupil, bad[i]);
            zeros = zeros && o.x == 0 && o.y == 0 && o.z == 0;
        }
        CHECK(zeros, "no usable direction, no offset");
    }
    bool others = true;
    for (int i = 0; i < SC_WHALEY_PARTS; i++) {
        if (strcmp(parts[i].name, "pupil") != 0 && strcmp(parts[i].name, "eye-glint") != 0) {
            sc_v3f o = sc_whaley_gaze_offset(&parts[i], eye_gaze(40, 35));
            others = others && o.x == 0 && o.y == 0 && o.z == 0;
        }
    }
    CHECK(others, "the gaze moves nothing but the pupils and glints");
}

static bool near3(sc_v3f a, sc_v3f b, float tolerance) { return dot3(sub3(a, b), sub3(a, b)) < tolerance * tolerance; }

static sc_v3f facing_of(const sc_whaley_pose *p) { return sub3(sc_whaley_world_point(p, sc_v3f_make(0, 0, -1)), p->position); }

/// WhaleyMotion.Pose's ==: each field with Float's ==, so 0 and -0 are the same.
static bool same_pose(const sc_whaley_pose *a, const sc_whaley_pose *b) {
    return a->position.x == b->position.x && a->position.y == b->position.y && a->position.z == b->position.z && a->yaw == b->yaw && a->pitch == b->pitch &&
           a->gaze.x == b->gaze.x && a->gaze.y == b->gaze.y && a->gaze.z == b->gaze.z && a->fin_angle == b->fin_angle && a->tail_angle == b->tail_angle;
}

static void whaley_motion(void) {
    sc_v3f origin = {4, 2, -7};
    double headings[6] = {0, 0.25, 0.5, 0.75, -0.25, 1.25};
    sc_v3f expected[6] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {-1, 0, 0}, {1, 0, 0}};
    bool road = true;
    for (int i = 0; i < 6; i++) {
        sc_whaley_pose pose = sc_whaley_motion(origin, headings[i], NULL, NULL, 5, 0);
        road = road && memcmp(&pose.position, &origin, sizeof origin) == 0 && pose.pitch == 0 && pose.gaze.x == 0 && pose.gaze.y == 0 && pose.gaze.z == -1 &&
               near3(facing_of(&pose), expected[i], 0.0001f);
    }
    CHECK(road, "Whaley faces the road with no reticle");
    for (int k = 0; k < 2; k++) {
        float side = k == 0 ? -1.0f : 1.0f;
        sc_v3f delta = {side * 20, side * 8, -20}, target = {origin.x + delta.x, origin.y + delta.y, origin.z + delta.z};
        sc_whaley_pose pose = sc_whaley_motion(origin, 0, &target, NULL, 10, 0);
        sc_v3f body = facing_of(&pose), world = sub3(sc_whaley_world_point(&pose, pose.gaze), pose.position);
        float l = sqrtf(dot3(delta, delta));
        CHECK(body.x * side > 0 && body.y * side > 0 && body.z < 0 && pose.gaze.x * side > 0 && pose.gaze.y * side > 0 && pose.gaze.z < 0 &&
                  near3(world, sc_v3f_make(delta.x / l, delta.y / l, delta.z / l), 0.0001f),
              "body and eyes turn toward the same target (side %.0f)", side);
    }
    sc_v3f left_target = {-0.1f, 0, 20}, right_target = {0.1f, 0, 20};
    sc_whaley_pose left = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, &left_target, NULL, 0, 0);
    sc_whaley_pose right = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, &right_target, NULL, 0, 0);
    CHECK(near3(facing_of(&left), facing_of(&right), 0.03f) && near3(left.gaze, right.gaze, 0.01f) && facing_of(&left).z > 0 && facing_of(&right).z > 0,
          "no snap as the aim crosses behind the road's heading");
    sc_water_spray spray = {1, 0};
    sc_v3f targets[8] = {origin, {NAN, 0, 0}, {0, INFINITY, 0}, {4, 102, -7}, {4, -98, -7}, {4, 2, 93}, {3.40282347e38f, 0, 0}, {0, 0, 0}};
    bool finite = true;
    for (int i = 0; i < 8; i++) {
        int ticks_[5] = {0, 11, 22, 34, 45};
        for (int t = 0; t < 5; t++) {
            sc_whaley_pose pose = sc_whaley_motion(origin, 0, i == 7 ? NULL : &targets[i], &spray, ticks_[t], 0);
            finite = finite && isfinite(pose.yaw) && isfinite(pose.pitch) && isfinite(pose.gaze.x) && isfinite(pose.gaze.y) && pose.gaze.z < 0 &&
                     fabsf(dot3(pose.gaze, pose.gaze) - 1) < 0.0001f;
        }
    }
    sc_whaley_pose invalid = sc_whaley_motion(sc_v3f_make(NAN, 0, 0), INFINITY, NULL, NULL, 0, 0);
    CHECK(finite && invalid.position.x == 0 && invalid.position.y == 0 && invalid.position.z == 0 && invalid.yaw == 0 && invalid.pitch == 0 &&
              invalid.gaze.z == -1,
          "the gaze stays finite and on the front of his eyes");
    // A spray: one full airborne turn, landing back at rest.
    sc_water_spray jump = {2, 100};
    sc_whaley_pose rest = sc_whaley_motion(origin, 0, NULL, NULL, 0, 0);
    sc_whaley_pose before = sc_whaley_motion(origin, 0, NULL, &jump, 99, 0), at0 = sc_whaley_motion(origin, 0, NULL, &jump, 100, 0);
    sc_whaley_pose p11 = sc_whaley_motion(origin, 0, NULL, &jump, 111, 0), p22 = sc_whaley_motion(origin, 0, NULL, &jump, 122, 0);
    sc_whaley_pose p23 = sc_whaley_motion(origin, 0, NULL, &jump, 123, 0), p34 = sc_whaley_motion(origin, 0, NULL, &jump, 134, 0);
    CHECK(same_pose(&before, &rest) && same_pose(&at0, &rest) && p11.yaw > 0 && p11.yaw < FPI && p22.yaw < FPI && p23.yaw > FPI && p34.yaw > FPI &&
              p34.yaw < 2 * FPI && p22.position.y > origin.y + 0.89f && p23.position.y > origin.y + 0.89f,
          "up and round");
    float turned = 0;
    sc_v3f previous = facing_of(&at0);
    bool above = true;
    for (int age = 1; age <= SC_WATER_SPRAY_TICKS; age++) {
        sc_whaley_pose current = sc_whaley_motion(origin, 0, NULL, &jump, 100 + age, 0);
        sc_v3f next = facing_of(&current);
        turned += atan2f(previous.z * next.x - previous.x * next.z, previous.x * next.x + previous.z * next.z);
        previous = next;
        above = above && current.position.y >= origin.y && current.position.x == origin.x && current.position.z == origin.z;
    }
    sc_whaley_pose landed = sc_whaley_motion(origin, 0, NULL, &jump, 100 + SC_WATER_SPRAY_TICKS, 0);
    sc_whaley_pose later = sc_whaley_motion(origin, 0, NULL, &jump, 200 + SC_WATER_SPRAY_TICKS, 0);
    sc_whaley_pose p44 = sc_whaley_motion(origin, 0, NULL, &jump, 144, 0);
    CHECK(above && fabsf(turned - 2 * FPI) < 0.0001f && same_pose(&landed, &rest) && same_pose(&later, &rest) && near3(facing_of(&p44), facing_of(&rest), 0.01f),
          "one full turn (%.6f), landing at rest without a snap", turned);
    sc_water_spray three = {3, 200};
    sc_whaley_pose first = sc_whaley_motion(origin, 0, NULL, &three, 222, 0), repeated = sc_whaley_motion(origin, 0, NULL, &three, 222, 0);
    sc_v3f rested_hole = sc_whaley_world_point(&rest, sc_whaley_blowhole), airborne_hole = sc_whaley_world_point(&first, sc_whaley_blowhole);
    sc_whaley_pose restored = sc_whaley_motion(origin, 0, NULL, &three, 245, 0);
    CHECK(same_pose(&first, &repeated) && near3(rested_hole, sc_v3f_make(origin.x, origin.y + 0.32f, origin.z - 0.17f), 0.0001f) &&
              airborne_hole.y > rested_hole.y + 0.89f && airborne_hole.z > origin.z && near3(sc_whaley_world_point(&restored, sc_whaley_blowhole), rested_hole, 0.0001f),
          "the blowhole moves with the pose");
}

static void whaley_idle(void) {
    sc_whaley_pose rest = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 0, 0);
    sc_whaley_pose rising = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 0, 16384);
    sc_whaley_pose peak = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 0, 32768);
    sc_whaley_pose falling = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 0, 49152);
    sc_whaley_pose next = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 0, 65536);
    CHECK(rest.position.y == 0 && rest.fin_angle == 0 && rest.tail_angle == 0 && fabsf(rising.position.y - 0.025f) < 0.000001f &&
              fabsf(peak.position.y - 0.05f) < 0.000001f && fabsf(falling.position.y - rising.position.y) < 0.000001f && rising.fin_angle > 0 &&
              rising.tail_angle < 0 && falling.fin_angle < 0 && falling.tail_angle > 0 && same_pose(&next, &rest),
          "the idle hop and limbs follow the beat");
    bool bounded = true;
    for (int64_t phase = 0; phase <= 65536; phase += 256) {
        sc_whaley_pose q = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 0, phase);
        bounded = bounded && q.position.y >= 0 && q.position.y <= 0.050001f && q.position.x == 0 && q.position.z == 0 &&
                  fabsf(q.fin_angle) <= 6 * FPI / 180 + 0.000001f && fabsf(q.tail_angle) <= 4 * FPI / 180 + 0.000001f && q.yaw == 0 && q.pitch == 0;
    }
    CHECK(bounded, "within the idle's bounds");
    int64_t long_phase = (INT64_MAX & ~(int64_t)0xFFFF) | 16384;
    sc_whaley_pose a = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 17, 16384), b = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 1000000, 16384);
    sc_whaley_pose c = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 0, long_phase);
    CHECK(same_pose(&a, &b) && same_pose(&a, &c), "the beat's phase, not the clock, drives the idle");
    sc_water_spray spray = {1, 100};
    int64_t phases[4] = {0, 16384, 32768, 49152};
    bool blended = true;
    for (int i = 0; i < 4; i++) {
        sc_whaley_pose normal = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 0, phases[i]);
        sc_whaley_pose s100 = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, &spray, 100, phases[i]);
        sc_whaley_pose s145 = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, &spray, 145, phases[i]);
        blended = blended && same_pose(&normal, &s100) && same_pose(&normal, &s145);
        for (int age = 6; age <= 39; age++) {
            sc_whaley_pose active = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, &spray, 100 + age, phases[i]);
            sc_whaley_pose water = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, &spray, 100 + age, 0);
            blended = blended && same_pose(&active, &water);
        }
        sc_whaley_pose s101 = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, &spray, 101, phases[i]);
        sc_whaley_pose s144 = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, &spray, 144, phases[i]);
        blended = blended && fabsf(s101.position.y - normal.position.y) < 0.005f && fabsf(s144.position.y - normal.position.y) < 0.005f &&
                  fabsf(s101.fin_angle - normal.fin_angle) < 0.008f && fabsf(s144.fin_angle - normal.fin_angle) < 0.008f &&
                  fabsf(s101.tail_angle - normal.tail_angle) < 0.006f && fabsf(s144.tail_angle - normal.tail_angle) < 0.006f;
    }
    CHECK(blended, "the water jump takes over the idle and hands it back without a snap");
    sc_v3f target = {8, 4, -16};
    bool converges = true;
    for (int i = 0; i < 4; i++) {
        sc_whaley_pose q = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, &target, NULL, 0, phases[i]);
        sc_v3f delta = sub3(target, q.position);
        float l = sqrtf(dot3(delta, delta));
        sc_v3f actual = sub3(sc_whaley_world_point(&q, q.gaze), q.position);
        sc_v3f error = sub3(actual, sc_v3f_make(delta.x / l, delta.y / l, delta.z / l));
        sc_whaley_pose idle = sc_whaley_motion(sc_v3f_make(0, 0, 0), 0, NULL, NULL, 0, phases[i]);
        converges = converges && dot3(error, error) < 0.00000001f && q.fin_angle == idle.fin_angle && q.tail_angle == idle.tail_angle;
    }
    CHECK(converges, "the gaze converges on the reticle from the bouncing body");
}

static bool valid_rounded(const sc_mascot_mesh *m) {
    if (m->vertex_count == 0 || m->index_count == 0 || m->index_count % 3) {
        return false;
    }
    for (int i = 0; i < m->index_count; i += 3) {
        uint32_t ix[3] = {m->indices[i], m->indices[i + 1], m->indices[i + 2]};
        if (ix[0] >= (uint32_t)m->vertex_count || ix[1] >= (uint32_t)m->vertex_count || ix[2] >= (uint32_t)m->vertex_count) {
            return false;
        }
        sc_v3f a = at3(m->positions, ix[0]), b = at3(m->positions, ix[1]), c = at3(m->positions, ix[2]);
        sc_v3f x = cross3(sub3(b, a), sub3(c, a));
        float l = sqrtf(dot3(x, x));
        if (!(isfinite(l) && l > 0)) {
            return false;
        }
        for (int k = 0; k < 3; k++) {
            sc_v3f n = at3(m->normals, ix[k]);
            if (!(fabsf(dot3(n, n) - 1) < 0.0001f && dot3(n, x) > 0)) {
                return false;
            }
        }
    }
    return true;
}

static float cross2z(sc_v3f a, sc_v3f b) { return a.x * b.y - a.y * b.x; }

static bool contains_projection(float px, float py, const sc_v3f t[3]) {
    float area = cross2z(sub3(t[1], t[0]), sub3(t[2], t[0]));
    if (!(fabsf(area) > 0.000000001f)) {
        return false;
    }
    float d[3];
    for (int k = 0; k < 3; k++) {
        sc_v3f e = sub3(t[(k + 1) % 3], t[k]), q = sc_v3f_make(px - t[k].x, py - t[k].y, 0);
        d[k] = cross2z(e, q);
    }
    return (d[0] >= -0.00000001f && d[1] >= -0.00000001f && d[2] >= -0.00000001f) || (d[0] <= 0.00000001f && d[1] <= 0.00000001f && d[2] <= 0.00000001f);
}

static void whaley_rounded(void) {
    sc_mascot_mesh sphere;
    sc_whaley_unit_sphere(&sphere);
    bool smooth = valid_rounded(&sphere) && sphere.index_count / 3 <= 1600 && sphere.vertex_count < sphere.index_count / 2;
    for (int v = 0; v < sphere.vertex_count; v++) {
        sc_v3f p = at3(sphere.positions, (uint32_t)v), n = at3(sphere.normals, (uint32_t)v);
        smooth = smooth && fabsf(dot3(p, p) - 1) < 0.00001f && dot3(sub3(n, p), sub3(n, p)) < 0.0000001f;
    }
    for (int i = 0; i < sphere.index_count; i += 3) {
        sc_v3f a = at3(sphere.positions, sphere.indices[i]), b = at3(sphere.positions, sphere.indices[i + 1]), c = at3(sphere.positions, sphere.indices[i + 2]);
        sc_v3f centre = sc_v3f_make((a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3, (a.z + b.z + c.z) / 3);
        smooth = smooth && dot3(cross3(sub3(b, a), sub3(c, a)), centre) > 0 && sqrtf(dot3(centre, centre)) > 0.99f;
    }
    CHECK(smooth, "a bounded, smooth mesh for the rounded parts");
    sc_mascot_mesh hat[SC_WHALEY_HAT_PARTS];
    sc_whaley_hat_parts(hat);
    int hat_triangles = 0;
    bool cap = true;
    for (int i = 0; i < SC_WHALEY_HAT_PARTS; i++) {
        hat_triangles += hat[i].index_count / 3;
        cap = cap && valid_rounded(&hat[i]) && hat[i].vertex_count < hat[i].index_count;
        for (int v = 0; v < hat[i].vertex_count; v++) {
            cap = cap && hat[i].positions[3 * v + 2] > sc_whaley_blowhole.z + 0.032f;
        }
    }
    CHECK(cap && hat_triangles <= 700, "the cap's seven parts are smooth and behind the blowhole (%d triangles)", hat_triangles);
    int least_shared = 1 << 30;
    for (int panel = 0; panel < 6; panel++) {
        const sc_mascot_mesh *a = &hat[panel], *b = &hat[(panel + 1) % 6];
        int shared = 0;
        for (int i = 0; i < a->vertex_count; i++) {
            for (int j = 0; j < b->vertex_count; j++) {
                sc_v3f d = sub3(at3(a->positions, (uint32_t)i), at3(b->positions, (uint32_t)j));
                if (dot3(d, d) < 0.0000000001f) {
                    sc_v3f dn = sub3(at3(a->normals, (uint32_t)i), at3(b->normals, (uint32_t)j));
                    cap = cap && dot3(dn, dn) < 0.0000001f;
                    shared++;
                    break;
                }
            }
        }
        least_shared = shared < least_shared ? shared : least_shared;
    }
    CHECK(cap && least_shared >= 8, "adjacent panels share their seam with continuous lighting");
    sc_mascot_mesh mouth;
    sc_whaley_mouth(&mouth);
    CHECK(valid_rounded(&mouth) && memcmp(mouth.paint, (double[3]){1, 0.02, 0.03}, sizeof mouth.paint) == 0, "the grin is a valid red mesh");
    int front_count = 0;
    sc_v3f(*front)[3] = malloc(sizeof *front * (size_t)(mouth.index_count / 3));
    for (int i = 0; i < mouth.index_count; i += 3) {
        sc_v3f t[3] = {at3(mouth.positions, mouth.indices[i]), at3(mouth.positions, mouth.indices[i + 1]), at3(mouth.positions, mouth.indices[i + 2])};
        if (cross2z(sub3(t[1], t[0]), sub3(t[2], t[0])) < -0.000000001f) {
            memcpy(front[front_count++], t, sizeof t);
        }
    }
    static const int mask[6][12] = {{10, 11, -1}, {10, 11, -1}, {6, 7, 10, 11, -1}, {0, 2, 3, 5, 6, 7, 8, 9, 10, -1}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, -1},
                                    {2, 3, 7, 8, 9, -1}};
    int covered = 0;
    bool masked = front_count > 0;
    for (int row = 0; row < 6; row++) {
        for (int column = 0; column < 12; column++) {
            float cx = 0.21f - ((float)column + 0.5f) * 0.035f, cy = -0.07f - ((float)row + 0.5f) * 0.024f;
            bool visible = false;
            for (int t = 0; t < front_count && !visible; t++) {
                visible = contains_projection(cx, cy, front[t]);
            }
            bool in_mask = false;
            for (int k = 0; mask[row][k] >= 0; k++) {
                in_mask = in_mask || mask[row][k] == column;
            }
            masked = masked && visible == in_mask;
            covered += visible;
        }
    }
    float area = 0;
    for (int t = 0; t < front_count; t++) {
        area += fabsf(cross2z(sub3(front[t][1], front[t][0]), sub3(front[t][2], front[t][0]))) / 2;
    }
    CHECK(masked && covered == 32 && fabsf(area - 32 * 0.035f * 0.024f) < 0.000005f, "the original 32-cell mask, neither filled nor gapped (%d, %.7f)",
          covered, area);
    float left_top = -1e9f, right_top = -1e9f;
    bool below = true;
    for (int v = 0; v < mouth.vertex_count; v++) {
        sc_v3f q = at3(mouth.positions, (uint32_t)v);
        left_top = q.x > 0.17f ? fmaxf(left_top, q.y) : left_top;
        right_top = q.x < -0.17f ? fmaxf(right_top, q.y) : right_top;
        below = below && q.y <= -0.06999f;
    }
    CHECK(left_top < right_top - 0.06f && below, "the image-left edge stays low, below the eye whites");
    free(front);
    sc_mascot_mesh_free(&mouth);
    for (int i = 0; i < SC_WHALEY_HAT_PARTS; i++) {
        sc_mascot_mesh_free(&hat[i]);
    }
    sc_mascot_mesh_free(&sphere);
}

/// The committed mascots: their nodes, hinges and motions as the presentation moves them.
static void baked_mascots(void) {
    sc_bake b;
    char error[256];
    if (!sc_bake_mascots(&b, error, sizeof error)) {
        CHECK(false, "the mascots bake: %s", error);
        return;
    }
    CHECK(b.count == 2 && strcmp(b.assets[0].name, "flame") == 0 && strcmp(b.assets[1].name, "whaley") == 0, "flame.glb and whaley.glb");
    sc_glb_file f;
    if (b.count == 2 && sc_glb_read(b.assets[1].data, b.assets[1].size, &f, error, sizeof error)) {
        const sc_json *nodes = sc_json_get(f.json, "nodes");
        static const char *const names[6] = {"whaley", "whaley-fin.L", "whaley-fin.R", "whaley-tail", "whaley-eyes.L", "whaley-eyes.R"};
        bool named = nodes && nodes->count == 6;
        for (int i = 0; named && i < 6; i++) {
            named = strcmp(sc_json_get(nodes->items[i], "name")->string, names[i]) == 0;
        }
        CHECK(named, "Whaley's six nodes, his body first");
        sc_whaley_part parts[SC_WHALEY_PARTS];
        sc_whaley_parts(parts);
        sc_v3f roots[3] = {sc_whaley_fin_root(part_named(parts, "fin", -1)), sc_whaley_fin_root(part_named(parts, "fin", 1)), sc_whaley_tail_root};
        bool hinged = named;
        for (int i = 0; hinged && i < 3; i++) {
            const sc_json *t = sc_json_get(nodes->items[1 + i], "translation");
            hinged = t && t->count == 3 && (float)t->items[0]->number == roots[i].x && (float)t->items[1]->number == roots[i].y &&
                     (float)t->items[2]->number == roots[i].z;
        }
        CHECK(hinged, "each hinge at its node's translation");
        // The left fin, read back: the fin's ellipsoid about its root.
        const sc_json *mesh = named ? sc_json_get(sc_json_get(f.json, "meshes")->items[sc_json_get(nodes->items[1], "mesh")->integer], "primitives") : NULL;
        uint32_t count = 0;
        float *positions = mesh ? sc_glb_floats(&f, (int)sc_json_get(sc_json_get(mesh->items[0], "attributes"), "POSITION")->integer, &count) : NULL;
        sc_mascot_mesh sphere;
        sc_whaley_unit_sphere(&sphere);
        const sc_whaley_part *fin = part_named(parts, "fin", -1);
        bool fin_ok = positions && count == (uint32_t)sphere.vertex_count;
        for (uint32_t v = 0; fin_ok && v < count; v++) {
            sc_v3f expect = {fin->centre.x - roots[0].x + fin->radii.x * sphere.positions[3 * v], fin->centre.y - roots[0].y + fin->radii.y * sphere.positions[3 * v + 1],
                             fin->centre.z - roots[0].z + fin->radii.z * sphere.positions[3 * v + 2]};
            fin_ok = memcmp(&expect, positions + 3 * v, sizeof expect) == 0;
        }
        CHECK(fin_ok, "the left fin is the rounded sphere on its radii, in its hinge's frame, bit for bit");
        free(positions);
        sc_mascot_mesh_free(&sphere);
        sc_glb_file_free(&f);
    } else {
        CHECK(false, "whaley.glb reads back");
    }
    sc_bake_free(&b);
}

void test_presentation_mascots(void) {
    flame();
    whaley_eyes();
    whaley_motion();
    whaley_idle();
    whaley_rounded();
    baked_mascots();
}

// MARK: The session (SessionTests)

/// SessionTests.theRideStartsAndPlaysAgainOnTheViewsPicture.
static void starts_on_the_views_picture(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    CHECK(s.snapshot.tick == 0 && s.input_count == 1 && s.parameters.picture.width == sc_fixed_from_double(390) &&
              s.parameters.picture.height == sc_fixed_from_double(844),
          "a new session on the phone's picture");
    int play_id = s.play_id;
    CHECK(sc_session_view_resized(&s, 393, 852, 77), "the first layout");
    sc_picture_map m = sc_session_map(&s);
    CHECK(s.parameters.picture.width == sc_fixed_from_double(393) && s.parameters.picture.height == sc_fixed_from_double(852) && s.play_id == play_id + 1 &&
              s.snapshot.tick == 0 && s.parameters.seed == 77 && m.scale == 1 && m.offset_x == 0,
          "adopted before play starts, with the new seed");
    ticks(&s, 30);
    CHECK(s.snapshot.tick == 30 && s.input_count == 31, "every tick recorded");
    sc_session_finger_began(&s, 100, 300);
    sc_session_finger_ended(&s, 100, 300);
    ticks(&s, 2);
    CHECK(!sc_session_view_resized(&s, 786, 1704, 78), "a touched game keeps its picture");
    m = sc_session_map(&s);
    CHECK(s.play_id == play_id + 1 && m.scale == 2 && fabs(m.offset_x) < 0.001, "scaled onto the new view");
    sc_session_play_again(&s, 79);
    CHECK(s.play_id == play_id + 2 && s.parameters.picture.width == sc_fixed_from_double(786) && s.input_count == 1 && s.parameters.seed == 79,
          "play again on the view's picture");
    sc_session_free(&s);
}

/// SessionTests.theFingerReachesTheCoreOnePhaseATickInThePicturesPoints.
static void finger_one_phase_a_tick(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    int before = s.input_count;
    CHECK(sc_session_finger_began(&s, 120, 300), "a finger");
    CHECK(!sc_session_finger_began(&s, 300, 300), "one finger at a time");
    sc_session_finger_moved(&s, 130, 290);
    sc_session_finger_moved(&s, 140, 280);
    sc_session_finger_ended(&s, 140, 280);
    ticks(&s, 4);
    sc_finger_input expect[4] = {{SC_TOUCH_BEGAN, sc_fixed_from_double(120), sc_fixed_from_double(300)},
                                 {SC_TOUCH_MOVED, sc_fixed_from_double(140), sc_fixed_from_double(280)},
                                 {SC_TOUCH_ENDED, sc_fixed_from_double(140), sc_fixed_from_double(280)},
                                 {SC_TOUCH_NONE, 0, 0}};
    bool fingers = s.input_count == before + 4;
    for (int i = 0; fingers && i < 4; i++) {
        const sc_finger_input *f = &s.inputs[before + i].finger;
        fingers = f->phase == expect[i].phase && f->x == expect[i].x && f->y == expect[i].y;
    }
    CHECK(fingers, "one phase a tick, the two moves coalesced into the latest");
    CHECK(s.game.bubble_count == 1, "a tap off any bubble: one out of the exhaust");
    sc_session_finger_began(&s, 200, 400);
    sc_session_finger_moved(&s, 210, 410);
    sc_session_finger_cancelled(&s);
    ticks(&s, 3);
    int n = s.input_count;
    CHECK(s.inputs[n - 3].finger.phase == SC_TOUCH_BEGAN && s.inputs[n - 2].finger.phase == SC_TOUCH_MOVED &&
              s.inputs[n - 1].finger.phase == SC_TOUCH_CANCELLED && s.inputs[n - 1].finger.x == sc_fixed_from_double(210),
          "a cancel releases where the finger last was");
    sc_session_free(&s);
}

static bool story_end(const sc_session *s, void *context) {
    (void)context;
    return s->snapshot.tick >= SC_SCRIPT_RIDE_TICKS;
}

/// The ride's story through the session: every pop draws its ring for 12 ticks from where its bubble was, and the
/// session's recording replays to the same game.
static void pops_and_recording(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    int count = 0;
    sc_input *story = sc_script_inputs(SC_HAND_RIDE, &p, -1, &count);
    int pops = 0;
    bool rings = true;
    for (int i = 1; i < count; i++) {
        int n = s.snapshot.ride.bubble_count;
        sc_bubble before[64];
        if (n > 0) {
            memcpy(before, s.snapshot.ride.bubbles, sizeof(sc_bubble) * (size_t)(n < 64 ? n : 64));
        }
        sc_session_advance_with(&s, &story[i]);
        for (int e = 0; e < s.snapshot.ride.event_count; e++) {
            if (s.snapshot.ride.events[e].kind != SC_EVENT_POPPED) {
                continue;
            }
            pops++;
            const sc_bubble *b = NULL;
            for (int k = 0; k < n && !b; k++) {
                b = before[k].id == s.snapshot.ride.events[e].id ? &before[k] : NULL;
            }
            bool drawn = false;
            for (int k = 0; b && k < s.pop_count; k++) {
                drawn = drawn || (s.pops[k].tick == s.snapshot.tick && s.pops[k].x == sc_fixed_to_double(b->x) && s.pops[k].y == sc_fixed_to_double(b->y) &&
                                  s.pops[k].radius == sc_fixed_to_double(sc_bubble_size(b, &p.ride.bubbles)) / 2);
            }
            rings = rings && drawn;
        }
        for (int k = 0; k < s.pop_count; k++) {
            rings = rings && s.snapshot.tick - s.pops[k].tick <= 12;
        }
    }
    CHECK(pops > 0 && rings, "%d pops, each drawn for 12 ticks where its bubble was", pops);
    sc_recording r = sc_session_recording(&s);
    sc_game again;
    sc_game_init(&again, &r.parameters);
    for (int i = 0; i < r.count; i++) {
        sc_game_step(&again, &r.inputs[i]);
    }
    CHECK(r.count == count && again.digest.value == s.game.digest.value && s.snapshot.tick == count - 1, "the session's recording replays to the same game");
    sc_game_free(&again);
    sc_inputs_free(story, count);
    sc_session_free(&s);
    (void)story_end;
}

void test_presentation_session(void) {
    starts_on_the_views_picture();
    finger_one_phase_a_tick();
    pops_and_recording();
}

// MARK: Pins

/// The Swift each port follows, pinned: a change there fails here until the port follows it.
void test_presentation_pins(void) {
    static const swift_pin pins[] = {
        {"Sources/StadiumKit/Model/Cameras.swift", "enum SceneMapping {",
         "8ddc7f26e36e96c638099998a0f95440af6dc1aa5de4e159ff25b48d08cb4609"},
        {"Sources/StadiumKit/Model/Cameras.swift", "struct PinholeCamera: Equatable {",
         "edb2d65e93f26a30bb8e2e5695d2b68e53fd6a22b07b9cc1342590239e362132"},
        {"Sources/StadiumKit/Model/Cameras.swift", "func smoothstep(_ k: Double)",
         "2d59492a6c0a644e0f00818f90c50b748527cac8149e929eeadfe25b6098546e"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func muzzle(_ car: Car",
         "f28ae2867f8bc4626466100952d2b3d582651a38d630e77c5227455baaffa00d"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func degrees(tanHalf",
         "3f619eb7567b1ce253bf00f006b7507b86ee9ea4e8d4de5a9dee543e6be9d3d0"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func turret(_ car: Car",
         "b205c692f2873090b442b4d0ea589f7d5474f04841ddfc243a77b969ff559af3"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func turret(_ s: StadiumSnapshot",
         "6fd5a6a6b495367fecd1a4a48f9b2001b2874423c0d27597d9673dcb7f95f687"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static let eyesDown",
         "dfef94bb4f7e53875204cbee6e6c00acd207492ef2cfd6759583ce2c19b754ca"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func eyes(on f: Figure",
         "6e1dbaa91930e8a5b14884c40e6da75852c8d6331c0f1d15c7eb18a3fd72158b"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func view(_ s: StadiumSnapshot",
         "6b37857cbc043cf44b83a97cd250a0e003f27c60a7e927c48559954839c65a05"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func rideView(_ s",
         "995063903e95087536b9ad053e85f6e5f034065d701d853af8b9f42f09e52c8a"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static let inHold",
         "e8b47c338b975f2baf5f8dc42d69c1463c8036b0e62b202e654927947e0e8276"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static let glance",
         "a45f96338ed44b061df3dc3543a29c5a390c538475fc2e59cadfe95ad517d9a1"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static let frontDistance",
         "5374e1d197960e41cf34e397adc5cc3567ea3c2f35fb21218dc67897a1816b20"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static let chinDrop",
         "aabe5a3dfb524fb440fb3153d6ace7ace528a06ba2b4d48492aeb1e9a807d27a"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static let bump",
         "73221154a8eeedca6362e534281b3056cbc77c8892b88d8acbef1c7b634968bd"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func wrap(_ a: Float)",
         "ba7d806d8552d7db5414080b46707178e633ee1254d6a47e6a8cffe581a4f040"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func hermite(",
         "5fb4af055bbd5b9fa38063717d3ae75185760d97f29f4d85639958f6070084fb"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    struct Gaze: Equatable {",
         "3f100e28f674ec042724549a9381bd7699178fd0907821221a799c85b7c89ee2"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    struct InterludeMove {",
         "e7b2fc5dc95182939a37ae1e6e4ab2ce495fa0d782550f4ff2edc353a5349204"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func jumbotronCorners(parameters",
         "05a6d0bd5e453f6562d763b599e47f8b0193560d1c3a41f98640b287a0584751"},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static let head: Float",
         "d4e30e4a7c413539f6624be8dfc8c187bef42070a9a348f5ebce3cf6a18acf02"},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static func facing(_ f: Figure)",
         "39d92e77039467a6f683a55dd34c492ce66f3eb1385d88daa2df6809b1628a94"},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static func pose(_ f: Figure, state",
         "c64a5210a15df52b261feb1e79242ce661164b4271619fcef769d54ba47c43f0"},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    static func lookingDown(_ p",
         "8c27242dd03e1d1523337dac8cf07c9522ab792d5677f0b2709132a9d3137056"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    struct PictureMap: Equatable {",
         "4975e0c02c513a23a081fdc938d9c81aafd370b945a13d0587b3802d7df6bdc0"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    struct BubbleMark: Equatable",
         "82c36366585e401f7516665e5a37bfcf200940cf50b25eca2bc2cf503693e39c"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func live(_ s",
         "0302f9ba413dfdd180316880b5aa72c472e35c1a57f2299d3dfd5e123a47adab"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func reticle(_ s",
         "58c0513163f5da4951f7b04ac5899fa575e1c7dcc79935ba3f762c7688df6b33"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func whaleyAimTarget(",
         "13cabc3275d5819e899f7280d6b9db49f307ba0777559233c4966c8958f60e81"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func bubbles(_ s",
         "836fbd7673bf95c13a67b7f08f13a12dc23320c13d0511dbc58de867c3c45b15"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func filmRate(aim",
         "0ca543d23de5590748da1d86ba1926b733b293212fae122fff14df05f7a0bdbf"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func filmGlow(phase",
         "101930423775496b14163391bd83c8bbfb5291ebdd4f2a73dc0099cd09471786"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    struct RingStyle: Equatable {",
         "c4bff343c408f60ac1744a20556796276478a9c79d9e472de94bf8ccb90a0a87"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func ringStyle(aim",
         "b38035f0866861a0d7fcc1320649cfecd441c4d509bc69fe88d3cba901ec5d51"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func lockAcquired(from",
         "3eb9bfc762e26bc0ffbc79082035d4c2951ca44b23c026e929dc0d1c9c68cec4"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static let finalUseRing",
         "ad2651b5847d6c905f6bd899bb0dbb338b151d04fcab771e100b2b5df817b176"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static let finalUseBreak",
         "6a90cbe726e2d5d119259f8a76730f93e972f01fb26e52611763ff4ef262f941"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func finalUsePoints(centre",
         "2fe1bb120adcd7b9ee6ef6adf92e0acbf1e1ebd01dcdd5bdbe394a89cd7bd324"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func barrelPitch(_ s",
         "a13f1a761638133880baa4b6aa43f0874663c2b5bb3186daae0887a124d3b24e"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func hopLift(_ left",
         "190c74b604f36679afc0e167ba3cb4136f14fc31938a34ef6d6c33fe04569f8f"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static let bullpenCartDimmed",
         "8b70942e86193fe8ef047b40543f4891adc67b76913a6e9f0017f85a8122b744"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func bullpenCartOpacity(_ s",
         "5789f6af070769946b3b1e0f3e5f0c8a0562a6467f4b60093984539a67bebafa"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func beatGlow(_ s",
         "2c3081503fd7df38830897c9b9d9720c8ea85a6c3beb51048c76411c5701a6df"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func showingResult(_ s",
         "30ec78da79a4a234f5cf64877d86ea507e7c7c4c95cbd616a0c4ccb549ff4d92"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func sprayShown(_ s",
         "090102f55368d7d630ec9a14ecfc0b7e612301fcc7056ac2ab4be3f9204a51a6"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func crewDoll(_ s",
         "b9d87caaf1f92f4193f2f884c28dc7336078b43c14a6c9ecd3f8c24c37834eb7"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func jumbotron(_ s: StadiumSnapshot",
         "c3bc0d4acd79c1e34f6ad3d2ecf5894f6238c642e36a1baf5a1aab1e869d0056"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func interludeShare(_ s",
         "2eba98719bb80889c89f4237ab1a13a40c83f6ad374611bd2c0e56254ffd84ec"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static let phoneRise",
         "efdb369d9ba31d01b1d2e53e0410a3f05d70ffe3ab0078d1697c31f135e85132"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func phoneDown(_ s",
         "a295d74d5a152867502c3db3f519c7f64daa7c7221ea6e52205293eaa221000e"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func menuTally(_ s",
         "6a259fc1c70ff8659f0478d0bdc683bc6dc8b515dda6c8486f90d3948cf34e6d"},
        {"Sources/StadiumKit/Model/CartPose.swift", "struct CartPose: Equatable {",
         "5dd4cca8d04845c289929f5a8a9dea55e7d4fb28f286c52f14013167269db09c"},
        {"Sources/StadiumKit/Model/CartPose.swift", "    static let driverSeat",
         "b925c58d0baebac975986ab53a063aee497ecb4175e0f5e60535f4c21f6d755f"},
        {"Sources/StadiumKit/Model/CartPose.swift", "    static func rotate(_ v",
         "a6cb8cf60f3d281a904129e490f290b84912f45f40b46131d2fd6e1ea36f45bc"},
        {"Sources/StadiumKit/Model/CartPose.swift", "    static func cartPose(_ s",
         "43b27df419e48dfd45742e349ae04e49dda1b5a19552a158536a019134830d95"},
        {"Sources/StadiumKit/Model/CartPose.swift", "    static func strutStages(_ pose",
         "e1832359874b7375e3f439cbbd0c3e37d7fa8c590ca8c3837cd692bb4a972189"},
        {"Sources/StadiumKit/Presentation/Wear.swift", "struct WheelTrack: Equatable, Sendable {",
         "5e4fc1e5598a18f326fdeea1357ebb5bc03f981afb400f0a740aea139b489856"},
        {"Sources/StadiumKit/Presentation/Wear.swift", "    static let relocation = 2.5",
         "987a6056c7cf8e5b265346f9a857ba30c793f22bf669392fb4b8718c05e87de5"},
        {"Sources/StadiumKit/Presentation/Presenter.swift", "    mutating func consume(_ s",
         "8065eb8b0af30a4b2f016bbf3fabb906fa7dd999a8fa98aef67a7ca6d1f678a5"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "enum DetailBands {",
         "b60b63f6a6477173cb938b179ac515ac7344823c44d1bc39a805ede4cc6fa5bd"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "struct DetailSwitch: Equatable, Sendable {",
         "86193dc873a1be121a1a9ef035b076f6a5db90c61f8daded896ac8dce93cd0e4"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "enum StadiumRideFit {",
         "06c12ab8b0dd80d53648fb413474618d24f9f23ddeb546c5eb8f35c33b8e85b9"},
        {"Sources/StadiumKit/Model/Homography.swift", "enum ScreenCorners {",
         "308607a9d061e1a97e4e2f9265540719508fb65bf8bb779b3f667c039485b549"},
        {"Sources/StadiumKit/Model/FlameMascot.swift", "enum FlameMascot {",
         "b80f5cd49a7a7b24c162cc8086020ddea38dd321fd265d1cc406d748547219bc"},
        {"Sources/StadiumKit/Model/WhaleyMascot.swift", "enum WhaleyMascot {",
         "7027c910e3d2d5700ed9f70a18036b8b2d6f6391d55296d7197d299fd70d2ac6"},
        {"Sources/StadiumKit/Model/WhaleyMotion.swift", "enum WhaleyMotion {",
         "497436d94d898888d4cb5baa1a681a1bffdbb548fd33dc2f5bcf07bba3cf29fa"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "        func apply(_ pose: WhaleyMotion.Pose)",
         "c0fc742701b7e409c52e0f23493767f24d6375a9964379d64986fd01558e27b4"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private static func whale(scale",
         "fd340a8d5ab2936703dade0e255c67578e20266ad64e80af262031186b971060"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private static func flame()",
         "14ea9ed14a694d5ac946fecbd19c5bf1ac814e53f70ee097e41dd83bd2f1b046"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    func build(game: StadiumGame, context",
         "dcca9f3a821843567865a1dbf341fe604e740ad315d4121cebf80cd52da14e87"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    func mirror(game: StadiumGame, snapshot",
         "fb82c9ef08f357554cf5ccffd639ff93db16f8c1fe82ed55468da02450c2c7cd"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private func mirrorFitting(_ pose",
         "a353b613ffc4fe9c60836448fd28dda3936dd1e72924a212b06ce55383b713d7"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private func mirrorDaylight(_ constructed",
         "2523481d1e04ea1e0fbafcb0913c76d36751260ce62950f53fb2953297dd777a"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private func applyConstructedCart(",
         "0b6e2b7a5bf7ea36f94b29ba1f615dc0a228841c8f2ff049c1aaec26114a62be"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    func place(_ pinhole: PinholeCamera",
         "dc7534970faf5f14898bbb3317422f0820647837a63a087a8b59bb348d011944"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    func makeUIView(context: Context) -> ARView {",
         "3930b9865ccd883af6f54741b6a8262ce062d84c018a67ce6c85bce2616a41b8"},
        {"Sources/StadiumKit/Views/Overlays.swift", "struct BubblesOverlay: View {",
         "bf9a27e8692833c5bea407069f5d18571c740a58fafe72b75ad5d56c91cc81cd"},
        {"Sources/StadiumKit/Views/StadiumViews.swift", "struct RideView: View {",
         "9cad2747a43d11cfe3525537e696ca7bfeefaa2610ac4ef243dd1620cc3e876b"},
        {"Sources/StadiumKit/Views/StadiumViews.swift", "struct JumbotronOnItsScreen: View {",
         "c697012e286c600c6ba38fe47b6a2681520525e0a16fba6c9517cd2c1305e247"},
        {"Sources/StadiumKit/Views/StadiumViews.swift", "struct TopBar: View {",
         "64187d7e787f18012fe3b0eb27a7ec961fd42f8270e8f43fd5f761b89476d588"},
        {"Sources/StadiumKit/Views/StadiumViews.swift", "struct RideTempo: View {",
         "c915ca283592ad9eeae2ccbd37462eb39520a70219fd012fce294f8d90cc2d1a"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    static func play(_ base",
         "46d4b92545f05560bbf8ff97f08187faf1dc0c8ba5a234aa502017dbbbd50a61"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    static func base(_ size",
         "328a74eea8d794fd598342d4bfc90499f92c100d302f27a6bbdd713aa0b81bb8"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    func reset(to p",
         "ff19d2534d38ca37df578460edfe1d0f8708461cf132058d9be3d413573a943e"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    func playAgain()",
         "d49beb7d9e6990d202050bd87693252b012fc322bb3fa511f4b1626b2be95e5f"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    func viewResized(_ size",
         "14ee4c90de945660138e70a4fbd33b10d2b5aeaa213b752c5baca7bc2000bc3f"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    private func input(_ phase",
         "d6b828259e7f76dec5b8c60b8aff87a186f3134adfe606ac33687e1a8ed34c4d"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    func fingerBegan(at p",
         "6fa0b21b492c3d359a1f11607c0164f15fa0b80b0da7c0a4c2f2853ad77fa486"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    func fingerMoved(to p",
         "33e0b3aa8a32a232815b8c0022c82d528bb3fa11f3540451d430367dd9b71f22"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    func fingerEnded(at p",
         "9ecb37fbd9c01271d53d3818ab98deef654b18b5ac22d0fd4104ed25b5b252e8"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    func fingerCancelled()",
         "8566207bcaa26bf611b59f838f3f4686dcd87809d7207c5826b72f38d3fb00e9"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    var acceptsStroke",
         "f0a9964b68da1fb52fcfcce7a20c8f8041daf1577c8cd695346a6b39a80f3f28"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    func advance() {",
         "9d3f93c161c88df17fbea9f211e0fa9ed58094f9083998c83db0db5b269c865e"},
        {"Sources/StadiumKit/Model/StadiumSession.swift", "    func phoneDone() {",
         "cc4d50cf5d4b21001b41987d5950fd2fa08a5b6a7ecf322bb72236f751a8184c"},
        {"Sources/StadiumKit/Model/ViewProfile.swift", "    static let newSessions",
         "9b8558707e76122d709012f57f51ec9b73bd1d1966e681d59353ce3aa4a84909"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
}
