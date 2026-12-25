// The Swift StadiumGame behaviour tests, ported: RideTests, JumbotronIntegrationTests, ThoughtRulesTests,
// WaterSprayTests, InterludeTests and the scripted ride's story. Each keeps its Swift name and its expectations.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "trace.h"

#define F(v) sc_fixed_from_double(v)

static sc_stadium_parameters stadium(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return p;
}

static sc_stadium_parameters variant(int kind) {
    sc_stadium_parameters p = stadium(), q;
    sc_script_variant_parameters(sc_script_variant_for(kind), &p, &q);
    return q;
}

/// StadiumScript.recording(kind:parameters:).replay()
static trace script_run(int kind, const sc_stadium_parameters *p) {
    int n;
    sc_input *inputs = sc_script_inputs(kind, p, -1, &n);
    trace t = trace_run(p, inputs, n);
    sc_inputs_free(inputs, n);
    return t;
}

static sc_game *new_game(const sc_stadium_parameters *p) {
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, p);
    return g;
}

static void end_game(sc_game *g) {
    sc_game_free(g);
    free(g);
}

/// Steps with no input n times, keeping the snapshots.
static trace drive_none(sc_game *g, int n) {
    trace t = {0, NULL, NULL};
    sc_input none = sc_input_none();
    for (int i = 0; i < n; i++) {
        trace_step(&t, g, &none);
    }
    return t;
}

/// Steps with the hand until a snapshot has an event of the kind (or the tick, for kind < 0), at most 2000 ticks.
static trace drive_hand(sc_game *g, sc_hand *hand, int kind, int until_tick) {
    trace t = {0, NULL, NULL};
    for (int i = 0; i < 2000; i++) {
        sc_input in = sc_hand_input(hand, g, g->tick);
        trace_step(&t, g, &in);
        const sc_snapshot *s = &t.ticks[t.count - 1];
        if (kind >= 0 ? has_event(s, kind) : s->tick == until_tick) {
            break;
        }
    }
    return t;
}

static sc_snapshot step_keep(sc_game *g, sc_input in) {
    sc_snapshot s = sc_game_step(g, &in);
    return snapshot_keep(&s);
}

static sc_bullpen_cart_on_picture cart_of(const sc_game *g) {
    sc_turret_camera cam = sc_game_camera(g);
    sc_bullpen_cart_on_picture c;
    sc_bullpen_cart_on_picture_make(&c, &cam, &g->car, &g->parameters.ride.bullpen_cart);
    return c;
}

static bool cart_none(const sc_bullpen_cart_on_picture *c) {
    return !c->has_wheel[0] && !c->has_wheel[1] && !c->has_wheel[2] && !c->has_wheel[3] && !c->has_pipe[0] && !c->has_pipe[1];
}

// MARK: RideTests

static void the_hit_box_is_gray_whales(void) {
    sc_picture_rect r = {0, 0, F(10.0), F(10.0)};
#define HITS(x, y, d, ro, wo, ho) sc_rect_intersects_circle(r, F(x), F(y), F(d), ro, wo, ho)
    CHECK(HITS(5, 5, 4, 0, 0, 0), "a circle inside");
    CHECK(HITS(-3, 5, 8, 0, 0, 0) && !HITS(-3, 5, 8, -1, 0, 0), "the radius offset takes a point off");
    CHECK(!HITS(-3, 5, 8, 0, -1, 0), "the width offset takes a point off each side");
    CHECK(!HITS(11, 5, 4, 0, 0, 0) && HITS(10.5, 5, 4, 0, 0, 0), "the far edge is a point in");
    CHECK(HITS(5, -1.5, 4, 0, 0, 0) && !HITS(5, -1.5, 4, 0, 0, -1), "the height offset too");
#undef HITS
}

static void the_turret_faces_the_jumbotron(void) {
    sc_stadium_parameters p = stadium();
    sc_game *g = new_game(&p);
    sc_fixed w = p.picture.width, h = p.picture.height;
    sc_ground centre = sc_field_centre();
    sc_fixed front = p.stands.rows[0].radius - p.stands.torso_r;
    int samples = 0;
    bool ok = true;
    sc_input none = sc_input_none();
    for (int t = 0; t < 3600; t++) {
        sc_snapshot s = sc_game_step(g, &none);
        if (s.tick % 50 != 0) {
            continue;
        }
        sc_turret_camera cam = sc_turret_camera_make(s.car.x, s.car.z, &p, SC_ONE, 0, NULL);
        ok = ok && s.turret == sc_bearing(p.jumbotron.x - s.car.x, p.jumbotron.z - s.car.z);
        sc_picture_point j, kart;
        ok = ok && sc_turret_point(&cam, p.jumbotron, &j) && j.x < sc_mul(w, F(0.3)) && j.y < sc_mul(h, F(0.25));
        ok = ok && sc_turret_point(&cam, sc_v3(s.car.x, 0, s.car.z), &kart) && sc_abs(kart.x - sc_asr(w, 1)) < SC_ONE && sc_asr(h, 1) < kart.y;
        sc_fixed dx = cam.eye.x - centre.x, dz = cam.eye.z - centre.z;
        ok = ok && sc_sqrt(sc_mul(dx, dx) + sc_mul(dz, dz)) + F(2.0) < front;
        samples++;
    }
    CHECK(ok, "the turret faces the Jumbotron, which stays top left above the kart, the eye clear of the crowd");
    CHECK(samples == 72 && g->lap == 1, "a lap and more round the ring");
    end_game(g);
}

static void the_bullpen_carts_wheels_and_pipes(void) {
    sc_stadium_parameters p = stadium();
    sc_game *g = new_game(&p);
    sc_turret_camera cam = sc_game_camera(g);
    const sc_bullpen_cart_parameters *h = &p.ride.bullpen_cart;
    sc_bullpen_cart_on_picture on = cart_of(g);
    CHECK(on.has_wheel[0] && on.has_wheel[1] && on.has_wheel[2] && on.has_wheel[3] && on.has_pipe[0] && on.has_pipe[1], "every wheel and pipe");
    for (int k = 0; k < 4; k++) {
        bool left = sc_wheel_steer(k) > 0, rear = k == SC_WHEEL_REAR_LEFT || k == SC_WHEEL_REAR_RIGHT;
        sc_vec3 centre = sc_kart_point(&g->car, left ? -h->wheel_side : h->wheel_side, rear ? -h->wheel_back : h->wheel_front, h->wheel_height);
        sc_fixed qx, qy, qd;
        CHECK(sc_turret_project(&cam, centre, &qx, &qy, &qd), "wheel %d projects", k);
        sc_picture_rect r = on.wheels[k];
        CHECK(r.w == r.h && r.w == sc_muli(sc_div(sc_mul(h->wheel_radius, cam.focal), qd), 2), "wheel %d is square", k);
        CHECK(sc_rect_mid_x(r) - qx <= 1 && sc_rect_mid_y(r) - qy <= 1, "wheel %d is centred", k);
    }
#define D(a, r) sc_picture_distance(a, sc_pp(sc_rect_mid_x(r), sc_rect_mid_y(r)))
    CHECK(D(on.pipes[0], on.wheels[0]) < D(on.pipes[0], on.wheels[2]) && D(on.pipes[1], on.wheels[1]) < D(on.pipes[1], on.wheels[3]),
          "the pipes are at the back");
#undef D
    sc_fixed sides[2] = {-h->pipe_side, h->pipe_side};
    for (int k = 0; k < 2; k++) {
        sc_picture_point q;
        sc_turret_point(&cam, sc_kart_point(&g->car, sides[k], -h->pipe_back, h->pipe_height), &q);
        CHECK(on.pipes[k].x == q.x && on.pipes[k].y == q.y, "pipe %d", k);
    }
    end_game(g);
}

static void a_tap_shoots_a_bubble_out_of_the_nearer_pipe(void) {
    sc_stadium_parameters p = stadium();
    const sc_bubble_parameters *rb = &p.ride.bubbles;
    sc_game *g = new_game(&p);
    sc_bullpen_cart_on_picture cart = cart_of(g);
    sc_picture_point finger = sc_pp(F(40.0), F(250.0));
    int k = sc_picture_distance(finger, cart.pipes[0]) < sc_picture_distance(finger, cart.pipes[1]) ? 0 : 1;
    sc_snapshot s = step_keep(g, sc_input_finger(SC_TOUCH_BEGAN, finger.x, finger.y));
    sc_ride_event want = ev_id(SC_EVENT_BUBBLE, 1);
    want.pipe = k, want.x = finger.x, want.y = finger.y;
    CHECK(events_are(&s, &want, 1), "a bubble out of pipe %d", k);
    snapshot_release(&s);
    sc_bubble b = g->bubbles[0];
    CHECK(b.x == cart.pipes[k].x && b.y == cart.pipes[k].y && !b.is_frozen && b.scale == sc_bubble_interpolate(0, rb->small_scale, 1, 6), "at the pipe");
    trace t = drive_none(g, 5);
    trace_free(&t);
    b = g->bubbles[0];
    CHECK(b.scale == rb->small_scale && !b.is_frozen, "swollen at the pipe");
    t = drive_none(g, 6);
    trace_free(&t);
    b = g->bubbles[0];
    CHECK(b.x == finger.x && b.y == finger.y && b.is_frozen, "flown to the finger, and frozen");
    end_game(g);
    sc_game *near = new_game(&p);
    sc_picture_point q = cart_of(near).pipes[1];
    s = step_keep(near, sc_input_finger(SC_TOUCH_BEGAN, q.x + F(10.0), q.y + F(30.0)));
    CHECK(s.ride.event_count > 0 && s.ride.events[0].kind == SC_EVENT_BUBBLE && s.ride.events[0].pipe == 1 && s.ride.events[0].x == q.x
              && s.ride.events[0].y == q.y && near->bubbles[0].is_frozen,
          "a tap at the pipe freezes the bubble there");
    snapshot_release(&s);
    end_game(near);
}

static void a_finger_on_a_bubble_swells_it(void) {
    sc_stadium_parameters p = stadium();
    const sc_bubble_parameters *rb = &p.ride.bubbles;
    sc_game *g = new_game(&p);
    sc_fixed y = F(250.0);
    sc_input in = sc_input_finger(SC_TOUCH_BEGAN, F(40.0), y);
    sc_game_step(g, &in);
    in = sc_input_finger(SC_TOUCH_ENDED, F(40.0), y);
    sc_game_step(g, &in);
    trace t = drive_none(g, 12);
    trace_free(&t);
    sc_bubble frozen = g->bubbles[0];
    sc_fixed gx = frozen.x + F(10.0), gy = frozen.y;
    sc_snapshot s = step_keep(g, sc_input_finger(SC_TOUCH_BEGAN, gx, gy));
    sc_ride_event grabbed = ev_id(SC_EVENT_GRABBED, frozen.id);
    CHECK(events_are(&s, &grabbed, 1), "grabbed");
    snapshot_release(&s);
    t = drive_none(g, 5);
    trace_free(&t);
    const sc_bubble *b = sc_game_held_bubble(g);
    sc_fixed offset = sc_div(F(10.0), rb->small_scale);
    CHECK(b && b->scale == SC_ONE && b->offset_x == offset && b->x == gx - offset, "swollen under the finger");
    in = sc_input_finger(SC_TOUCH_MOVED, F(100.0), F(300.0));
    sc_game_step(g, &in);
    b = sc_game_held_bubble(g);
    CHECK(b && b->x == F(100.0) - offset && b->y == F(300.0), "carried");
    int id = b ? b->id : -1;
    s = step_keep(g, sc_input_finger(SC_TOUCH_ENDED, F(100.0), F(300.0)));
    sc_ride_event released = ev_id(SC_EVENT_RELEASED, id);
    CHECK(events_are(&s, &released, 1), "let go");
    snapshot_release(&s);
    t = drive_none(g, 6);
    trace_free(&t);
    sc_bubble after = g->bubbles[0];
    CHECK(after.scale == rb->small_scale && !after.is_being_moved && after.x == F(100.0) - offset + sc_mul(offset, SC_ONE - rb->small_scale),
          "shrunk where it was let go");
    in = sc_input_finger(SC_TOUCH_BEGAN, after.x, after.y);
    sc_game_step(g, &in);
    in = sc_input_finger(SC_TOUCH_ENDED, after.x, after.y);
    sc_game_step(g, &in);
    t = drive_none(g, 6);
    int popped = 0, others = 0;
    for (int i = 0; i < t.count; i++) {
        for (int k = 0; k < t.ticks[i].ride.event_count; k++) {
            if (t.ticks[i].ride.events[k].kind == SC_EVENT_POPPED && t.ticks[i].ride.events[k].id == after.id) {
                popped++;
            } else {
                others++;
            }
        }
    }
    CHECK(popped == 1 && others == 0 && g->bubble_count == 0, "a tap and release pops it");
    trace_free(&t);
    end_game(g);
}

static void a_bubble_newly_on_a_wheel_bounces_it(void) {
    sc_stadium_parameters p = stadium();
    trace t = script_run(SC_HAND_RIDE, &p);
    sc_ride_event hop = ev(SC_EVENT_HOP);
    hop.wheel = SC_WHEEL_REAR_RIGHT, hop.bubble = 1, hop.flag = true;
    CHECK(events_are(&t.ticks[92], &hop, 1), "the first hop at 92, on the beat");
    bool steering = true;
    for (int i = 92; i <= 111; i++) {
        steering = steering && t.ticks[i].ride.steer == -1 && t.ticks[i].car.yaw_rate < 0;
    }
    CHECK(steering && t.ticks[112].ride.steer == 0, "the bounce steers away for its twenty ticks");
    const sc_ride_snapshot *first = &t.ticks[92].ride;
    CHECK(first->hops[0] == 0 && first->hops[1] == 19 && first->hops[2] == 0 && first->hops[3] == 0 && first->bubbles[0].uses_left == p.ride.bubbles.uses
              && first->bubbles[0].is_being_moved,
          "the held bubble keeps its uses");
    bool quiet = true;
    for (int i = 93; i < 133; i++) {
        quiet = quiet && t.ticks[i].ride.event_count == 0;
    }
    CHECK(quiet, "no second bounce from the same overlap");
    hop.flag = false;
    CHECK(events_are(&t.ticks[706], &hop, 1), "a hop off the beat at 706");
    bool red = false;
    for (int i = 0; i < t.ticks[706].ride.bubble_count; i++) {
        red = red || (t.ticks[706].ride.bubbles[i].id == 1 && sc_bubble_tint(&t.ticks[706].ride.bubbles[i]) == 1);
    }
    CHECK(red, "the bubble on its last use is red");
    sc_ride_event pop_hop[2] = {ev_id(SC_EVENT_POPPED, 1), hop};
    CHECK(events_are(&t.ticks[742], pop_hop, 2), "the last use pops it as it bounces");
    trace_free(&t);
    CHECK(sc_wheel_steer(SC_WHEEL_REAR_LEFT) == 1 && sc_wheel_steer(SC_WHEEL_FRONT_LEFT) == 1 && sc_wheel_steer(SC_WHEEL_REAR_RIGHT) == -1
              && sc_wheel_steer(SC_WHEEL_FRONT_RIGHT) == -1,
          "left wheels steer right");
    sc_game *g = new_game(&p);
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIDE);
    trace d = drive_hand(g, &hand, -1, 60);
    trace_free(&d);
    const sc_bubble *b = sc_game_held_bubble(g);
    CHECK(b != NULL, "a bubble held at 60");
    if (b) {
        int id = b->id;
        sc_picture_rect wheel = cart_of(g).wheels[1];
        sc_snapshot s = step_keep(g, sc_input_finger(SC_TOUCH_MOVED, sc_rect_mid_x(wheel) + b->offset_x, sc_rect_mid_y(wheel) + b->offset_y));
        CHECK(s.ride.event_count > 0 && s.ride.events[0].kind == SC_EVENT_POPPED && s.ride.events[0].id == id && g->bubble_count == 0,
              "a bubble pressed onto a wheel's middle pops");
        snapshot_release(&s);
    }
    end_game(g);
}

static int64_t turned(sc_fixed a, sc_fixed b) {
    int64_t d = sc_turn_normalize(b - a);
    if (d > SC_TURN / 2) {
        d -= SC_TURN;
    }
    return d < 0 ? -d : d;
}

static void the_guard_rails_keep_the_kart_on_the_track(void) {
    sc_stadium_parameters p = stadium();
    sc_kart_parameters kp;
    sc_stadium_kart(&p, &kp);
    sc_track *track = malloc(sizeof(sc_track));
    sc_track_init_parameters(track, &kp);
    sc_fixed rail = p.ride.rail_half;
    int64_t most = sc_mul(kp.yaw_max, kp.dt);
    sc_car car;
    sc_car_init(&car, &kp, track);
    sc_fixed start = car.progress;
    int laps = 0, railed = 0;
    bool ok = true;
    for (int i = 0; i < 4500; i++) {
        sc_fixed before = car.heading;
        if (sc_car_step_steered(&car, &kp, track, 0, rail)) {
            railed++;
        }
        ok = ok && car.offset <= rail + 64 && !car.off_track && turned(before, car.heading) <= most;
        if (car.progress < start - F(100.0)) {
            laps++;
        }
        start = car.progress;
    }
    CHECK(ok, "on the rail, never more than full steer a tick");
    CHECK(laps == 1 && railed > 0 && car.side > 0, "on the outer rail");
    sc_car_init(&car, &kp, track);
    ok = true;
    for (int i = 0; i < 1500; i++) {
        sc_fixed before = car.heading;
        sc_car_step_steered(&car, &kp, track, -SC_ONE, rail);
        ok = ok && car.offset <= rail + 64 && turned(before, car.heading) <= 2 * most;
    }
    CHECK(ok && car.side < 0 && car.speed == kp.cruise_speed, "on the inner rail");
    free(track);
}

static void the_dolls_go_off_on_the_clock(void) {
    int other_pictures = 0, hot_dogs = 0, garden = 0, others = 0;
    for (int64_t seed = 20261101; seed <= 20261110; seed++) {
        sc_stadium_parameters q = stadium();
        q.seed = seed;
        sc_game *g = new_game(&q);
        sc_rng rng = sc_rng_seeded(seed);
        int due = (int)sc_rng_between(&rng, q.ride.alarm.first_lo, q.ride.alarm.first_hi);
        CHECK(g->next_alarm == due, "seed %lld: the first alarm is the first draw", (long long)seed);
        trace run = drive_none(g, 1200);
        int beep = first_with(&run, SC_EVENT_BEEP, 0);
        CHECK(beep >= due, "seed %lld: a doll at %d", (long long)seed, beep);
        if (beep < 0) {
            trace_free(&run);
            end_game(g);
            continue;
        }
        const sc_snapshot *b = &run.ticks[beep];
        sc_incident inc = b->ride.incident;
        const sc_alarm_parameters *a = &q.ride.alarm;
        sc_turret_camera cam = sc_turret_camera_make(b->car.x, b->car.z, &q, SC_ONE, 0, NULL);
        sc_fixed hx, hy, hd, tx, ty, td;
        bool head = sc_turret_project(&cam, sc_figure_head(&g->figures[inc.figure]), &hx, &hy, &hd);
        bool top = sc_turret_project(&cam, sc_kart_point(&b->car, 0, 0, a->clear_height), &tx, &ty, &td);
        CHECK(head && top && hd <= a->max_depth && sc_mul(q.picture.width, a->band_left) <= hx && hx <= sc_mul(q.picture.width, a->band_right),
              "seed %lld: the fan in the band across", (long long)seed);
        CHECK(sc_mul(q.picture.height, a->band_top) <= hy && hy <= sc_min(sc_mul(q.picture.height, a->band_bottom), ty - a->clear_margin),
              "seed %lld: the fan in the band down", (long long)seed);
        CHECK(inc.start == beep + a->lead && inc.garden == sc_garden_contains(&q.ride.garden, inc.figure, q.stands.seats), "seed %lld: the reel",
              (long long)seed);
        if (!sc_symbol_requires_hot_dog(inc.symbol)) {
            other_pictures++;
        } else {
            hot_dogs++;
        }
        if (inc.garden) {
            garden++;
        } else {
            others++;
        }
        CHECK(run.ticks[beep].ride.lit && !run.ticks[beep + a->flash_ticks].ride.lit && run.ticks[beep + 2 * a->flash_ticks].ride.lit,
              "seed %lld: the doll flashes", (long long)seed);
        int end = first_with(&run, SC_EVENT_RESULT, beep + 1);
        CHECK(end == inc.end && inc.end == inc.start + a->leniency, "seed %lld: decided at the window's end", (long long)seed);
        if (end >= 0) {
            const sc_snapshot *e = &run.ticks[end];
            CHECK(e->ride.last_result.result == (sc_symbol_requires_hot_dog(inc.symbol) ? SC_SHOT_MISSED_REQUEST : SC_SHOT_HELD_FIRE),
                  "seed %lld: the untouched decision", (long long)seed);
            CHECK(a->gap_lo <= e->ride.next_alarm - e->tick && e->ride.next_alarm - e->tick <= a->gap_hi, "seed %lld: the next doll", (long long)seed);
        }
        trace_free(&run);
        end_game(g);
    }
    CHECK(other_pictures > 0 && hot_dogs > 0 && garden > 0 && others > 0, "both decisions, in the garden section and out");
}

static void the_reel_gives_every_symbol_the_same_window(void) {
    int64_t seeds[2] = {20261101, 20261102};
    for (int k = 0; k < 2; k++) {
        bool other = k == 1;
        sc_stadium_parameters q = stadium();
        q.seed = seeds[k];
        trace t = script_run(SC_HAND_NONE, &q);
        int beep = first_with(&t, SC_EVENT_BEEP, 0);
        sc_incident inc = t.ticks[beep].ride.incident;
        const sc_alarm_parameters *a = &q.ride.alarm;
        CHECK(!sc_symbol_requires_hot_dog(inc.symbol) == other && inc.start == beep + a->lead && inc.end == inc.start + a->leniency && a->lead == 300
                  && a->leniency == 60,
              "seed %lld: the window", (long long)seeds[k]);
        bool thinking = true, showing = true;
        for (int i = beep; i < inc.start; i++) {
            thinking = thinking && t.ticks[i].crowd[inc.figure] == SC_CROWD_THINKING;
        }
        for (int i = inc.start; i < inc.end; i++) {
            showing = showing && t.ticks[i].crowd[inc.figure] == (other ? SC_CROWD_WATCHING : SC_CROWD_WANTING_HOT_DOG);
        }
        CHECK(thinking && showing, "seed %lld: thinking, then showing", (long long)seeds[k]);
        int close = first_with(&t, SC_EVENT_RESULT, 0);
        CHECK(close == inc.end && t.ticks[close].ride.last_result.result == (other ? SC_SHOT_HELD_FIRE : SC_SHOT_MISSED_REQUEST), "seed %lld: closed",
              (long long)seeds[k]);
        trace_free(&t);
    }
    sc_stadium_parameters q = variant(SC_HAND_WRONG);
    sc_game *g = new_game(&q);
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_WRONG);
    trace d = drive_hand(g, &hand, SC_EVENT_LOCKED, -1);
    trace_free(&d);
    sc_incident inc = g->incident;
    CHECK(sc_symbol_requires_hot_dog(inc.symbol), "a hot dog wanted");
    d = drive_none(g, inc.end - 1 - g->tick);
    trace_free(&d);
    CHECK(g->crowd.states[inc.figure] == SC_CROWD_WANTING_HOT_DOG && sc_incident_is_live(&g->incident), "still wanting at the window's last tick");
    sc_snapshot s = step_keep(g, sc_input_finger(SC_TOUCH_ENDED, g->finger_x, g->finger_y));
    CHECK(s.tick == inc.end - 1 && s.ride.last_result.result == SC_SHOT_SERVED && s.crowd[inc.figure] == SC_CROWD_CATCHING, "served at the last tick");
    snapshot_release(&s);
    end_game(g);
}

static void a_held_bubble_locks_on_the_fan(void) {
    sc_stadium_parameters q = variant(SC_HAND_RIGHT);
    sc_game *g = new_game(&q);
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIGHT);
    trace carried = drive_hand(g, &hand, SC_EVENT_LOCKED, -1);
    const sc_snapshot *lock = &carried.ticks[carried.count - 1];
    int grab = first_with(&carried, SC_EVENT_GRABBED, 0);
    sc_fixed first_aim = carried.ticks[grab].ride.incident.aim, last_aim = lock->ride.incident.aim, before_last = carried.ticks[carried.count - 2].ride.incident.aim;
    CHECK(first_aim == 0 && last_aim == SC_ONE && before_last > F(0.5), "the aim rises to the lock");
    sc_incident inc = lock->ride.incident;
    CHECK(sc_incident_is_locked(&inc) && inc.lock_tick == lock->tick && inc.item == SC_ITEM_HOT_DOG, "locked");
    trace_free(&carried);
    sc_fixed dxs[5] = {F(-90.0), F(-45.0), 0, F(45.0), F(90.0)};
    for (int i = 0; i < 5; i++) {
        sc_snapshot s = step_keep(g, sc_input_finger(SC_TOUCH_MOVED, g->finger_x + dxs[i], g->finger_y));
        sc_turret_camera cam = sc_turret_camera_make(s.car.x, s.car.z, &q, s.ride.zoom, 0, NULL);
        sc_picture_point head;
        bool on = sc_turret_point(&cam, sc_figure_head(&g->figures[inc.figure]), &head);
        const sc_bubble *b = NULL;
        for (int k = 0; k < s.ride.bubble_count; k++) {
            if (s.ride.bubbles[k].id == inc.locked) {
                b = &s.ride.bubbles[k];
            }
        }
        CHECK(on && b && s.ride.event_count == 0 && b->x == head.x && b->y == head.y && b->is_being_moved && s.ride.incident.aim == SC_ONE,
              "the reticle stays on the fan while the finger moves %d", i);
        snapshot_release(&s);
    }
    sc_snapshot s = step_keep(g, sc_input_finger(SC_TOUCH_ENDED, g->finger_x, g->finger_y));
    sc_ride_event result = ev(SC_EVENT_RESULT), released = ev_id(SC_EVENT_RELEASED, inc.locked);
    result.value = SC_SHOT_TOO_SOON;
    CHECK(s.ride.event_count == 3 && s.ride.events[0].kind == SC_EVENT_FIRED && s.ride.events[0].item == SC_ITEM_HOT_DOG
              && s.ride.events[0].figure == inc.figure,
          "the hot dog on the fan");
    if (s.ride.event_count == 3) {
        sc_ride_event rest[2] = {result, released};
        sc_snapshot tail = s;
        tail.ride.events = s.ride.events + 1;
        tail.ride.event_count = 2;
        CHECK(events_are(&tail, rest, 2), "too soon, then let go");
    }
    CHECK(s.ride.incident.locked == -1 && s.ride.incident.shot == s.tick && s.ride.incident.result == SC_SHOT_TOO_SOON && !sc_game_held_bubble(g),
          "an early shot does not win");
    const sc_bubble *kept = sc_game_bubble(g, inc.locked);
    CHECK(kept && !kept->is_being_moved, "the bubble stays, let go");
    snapshot_release(&s);
    end_game(g);
}

static void the_view_zooms_out_while_locked(void) {
    sc_stadium_parameters p = stadium();
    const sc_view_parameters *v = &p.ride.view;
    sc_fixed w = p.picture.width, h = p.picture.height, mx = sc_mul(w, v->zoom_margin_x), my = sc_mul(h, v->zoom_margin_y);
    trace t = script_run(SC_HAND_RIDE, &p);
    int first = first_with(&t, SC_EVENT_LOCKED, 0), fired = first_with(&t, SC_EVENT_FIRED, 0);
    int fan = t.ticks[first].ride.incident.figure;
    sc_figure figures[192];
    sc_stands_figures(&p.stands, figures, 192);
    sc_fixed widest = SC_ONE;
    bool ok = true;
    for (int i = first; i < fired; i++) {
        const sc_snapshot *s = &t.ticks[i];
        sc_incident inc = s->ride.incident;
        sc_turret_camera cam = sc_turret_camera_make(s->car.x, s->car.z, &p, s->ride.zoom, 0, NULL);
        sc_picture_point head, j;
        ok = ok && sc_incident_is_locked(&inc) && sc_turret_point(&cam, sc_figure_head(&figures[fan]), &head) && sc_turret_point(&cam, p.jumbotron, &j);
        // Allow for camera easing when checking the horizontal margin.
        ok = ok && mx - F(8.0) <= head.x && head.x <= w - mx + F(8.0) && my <= head.y && head.y <= h - my;
        ok = ok && mx <= j.x && j.x <= w - mx && my <= j.y && j.y <= h - my;
        const sc_bubble *b = NULL;
        for (int k = 0; k < s->ride.bubble_count; k++) {
            if (s->ride.bubbles[k].id == inc.locked) {
                b = &s->ride.bubbles[k];
            }
        }
        ok = ok && b && b->x == head.x && b->y == head.y;
        widest = sc_max(widest, s->ride.zoom);
    }
    CHECK(ok, "the fan and the Jumbotron stay inside the margins while locked");
    CHECK(t.ticks[first].ride.zoom == SC_ONE && widest > F(1.3) && widest < v->zoom_max, "zoomed out to %f", sc_fixed_to_double(widest));
    bool hit = false;
    for (int k = 0; k < t.ticks[fired].ride.event_count; k++) {
        hit = hit || (t.ticks[fired].ride.events[k].kind == SC_EVENT_FIRED && t.ticks[fired].ride.events[k].figure == fan);
    }
    CHECK(hit, "the shot on the fan");
    bool smooth = true;
    for (int i = 1; i < t.count; i++) {
        smooth = smooth && sc_abs(t.ticks[i].ride.zoom - t.ticks[i - 1].ride.zoom) <= sc_mul(v->zoom_max - SC_ONE, v->zoom_ease);
    }
    CHECK(smooth, "the zoom eases");
    int back = -1;
    for (int i = fired; i < t.count && back < 0; i++) {
        if (t.ticks[i].ride.zoom == SC_ONE) {
            back = i;
        }
    }
    CHECK(back >= 0 && back - fired < 60 && t.ticks[fired + 1].ride.zoom < t.ticks[fired].ride.zoom, "back within a second");
    trace_free(&t);
}

static void only_the_settled_hot_dog_picture(void) {
    for (int symbol = 0; symbol < 4; symbol++) {
        for (int item = 0; item < 3; item++) {
            int wanted = sc_symbol_requires_hot_dog(symbol) ? (item == SC_ITEM_HOT_DOG ? SC_SHOT_SERVED : SC_SHOT_WRONG_ITEM) : SC_SHOT_UNWANTED;
            CHECK(sc_shot_judge(5, 5, symbol, item, true) == wanted && sc_shot_judge(5, 5, symbol, item, false) == SC_SHOT_TOO_SOON, "judging %d %d",
                  symbol, item);
        }
        CHECK(sc_shot_judge(6, 5, symbol, SC_ITEM_HOT_DOG, true) == SC_SHOT_WRONG_FAN && sc_shot_judge(-1, 5, symbol, SC_ITEM_HOT_DOG, true) == SC_SHOT_MISS,
              "the wrong fan and a miss");
    }
    int successes = 0;
    for (int r = 0; r < 8; r++) {
        successes += sc_shot_success(r) ? (r == SC_SHOT_SERVED || r == SC_SHOT_HELD_FIRE ? 1 : 100) : 0;
    }
    CHECK(successes == 2, "only served and held fire succeed");
}

static void a_hot_dog_shot_must_fall_inside_the_window(void) {
    int offsets[4] = {-1, 0, 59, 60}, expected[4] = {SC_SHOT_TOO_SOON, SC_SHOT_SERVED, SC_SHOT_SERVED, SC_SHOT_MISSED_REQUEST};
    sc_stadium_parameters p = stadium();
    for (int i = 0; i < 4; i++) {
        sc_game *g = new_game(&p);
        sc_hand hand;
        sc_hand_init(&hand, SC_HAND_WRONG);
        trace d = drive_hand(g, &hand, SC_EVENT_LOCKED, -1);
        trace_free(&d);
        sc_incident inc = g->incident;
        CHECK(inc.symbol == SC_SYMBOL_HOT_DOG && inc.end - inc.start == 60, "offset %d: a hot dog wanted", offsets[i]);
        int release = inc.start + offsets[i];
        CHECK(g->tick <= release, "offset %d: in time to release", offsets[i]);
        d = drive_none(g, release - g->tick > 0 ? release - g->tick : 0);
        trace_free(&d);
        sc_snapshot s = step_keep(g, sc_input_finger(SC_TOUCH_ENDED, g->finger_x, g->finger_y));
        CHECK(s.tick == release && s.ride.last_result.result == expected[i], "offset %d: %d", offsets[i], s.ride.last_result.result);
        CHECK(s.ride.tally.served == (expected[i] == SC_SHOT_SERVED ? 1 : 0), "offset %d: the tally", offsets[i]);
        if (offsets[i] == 60) {
            CHECK(!has_event(&s, SC_EVENT_FIRED) && s.ride.last_result.shot == -1, "too late fires nothing");
        } else {
            CHECK(has_event(&s, SC_EVENT_FIRED) && s.ride.last_result.shot == release, "offset %d fires", offsets[i]);
        }
        snapshot_release(&s);
        end_game(g);
    }
}

static void a_missed_request_while_the_finger_is_down(void) {
    sc_stadium_parameters q = variant(SC_HAND_WRONG);
    trace t = script_run(SC_HAND_WRONG, &q);
    int end = first_with(&t, SC_EVENT_RESULT, 0);
    const sc_snapshot *e = &t.ticks[end];
    CHECK(end == e->ride.incident.end && e->ride.last_result.result == SC_SHOT_MISSED_REQUEST && e->ride.last_result.shot == -1, "a missed request");
    CHECK(e->ride.event_count > 0 && e->ride.events[0].kind == SC_EVENT_POPPED && e->ride.bubble_count == 0, "the bubble pops");
    trace_free(&t);
    q = variant(SC_HAND_RIGHT);
    sc_game *g = new_game(&q);
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIGHT);
    trace d = drive_hand(g, &hand, SC_EVENT_GRABBED, -1);
    trace_free(&d);
    int id = sc_game_held_bubble(g)->id;
    int close = g->incident.end;
    trace rest = drive_none(g, close - g->tick + 1);
    sc_ride_event want[2] = {ev_id(SC_EVENT_POPPED, id), ev(SC_EVENT_RESULT)};
    want[1].value = SC_SHOT_HELD_FIRE;
    CHECK(events_are(&rest.ticks[rest.count - 1], want, 2) && g->bubble_count == 0, "held fire pops the held bubble");
    trace_free(&rest);
    end_game(g);
}

static void a_touch_taken_away_lets_go_of_the_lock(void) {
    sc_stadium_parameters q = variant(SC_HAND_RIGHT);
    sc_game *g = new_game(&q);
    sc_hand hand;
    sc_hand_init(&hand, SC_HAND_RIGHT);
    trace d = drive_hand(g, &hand, SC_EVENT_LOCKED, -1);
    trace_free(&d);
    int id = g->incident.locked;
    sc_snapshot s = step_keep(g, sc_input_finger(SC_TOUCH_CANCELLED, g->finger_x, g->finger_y));
    sc_ride_event want[2] = {ev_id(SC_EVENT_RELEASED, id), ev(SC_EVENT_UNLOCKED)};
    CHECK(events_are(&s, want, 2) && s.ride.incident.locked == -1 && sc_incident_is_live(&s.ride.incident), "a cancelled touch unlocks");
    snapshot_release(&s);
    int close = g->incident.end;
    trace rest = drive_none(g, close - g->tick + 1);
    CHECK(first_with(&rest, SC_EVENT_FIRED, 0) < 0 && rest.ticks[rest.count - 1].ride.last_result.result == SC_SHOT_HELD_FIRE, "nothing fired");
    trace_free(&rest);
    end_game(g);
}

static void a_hot_dog_is_caught(void) {
    sc_stadium_parameters p = stadium();
    trace t = script_run(SC_HAND_RIDE, &p);
    int results[2] = {SC_SHOT_SERVED, SC_SHOT_UNWANTED}, shots = 0;
    for (int i = 0; i < t.count; i++) {
        if (!has_event(&t.ticks[i], SC_EVENT_FIRED)) {
            continue;
        }
        int fan = t.ticks[i].ride.incident.figure;
        if (shots < 2) {
            CHECK(t.ticks[i].ride.last_result.result == results[shots] && t.ticks[i].crowd[fan] == SC_CROWD_CATCHING, "shot %d is caught", shots);
        }
        shots++;
    }
    CHECK(shots == 2, "two shots");
    trace_free(&t);
    sc_stadium_parameters q = variant(SC_HAND_RIGHT);
    t = script_run(SC_HAND_RIGHT, &q);
    int end = first_with(&t, SC_EVENT_RESULT, 0);
    sc_incident inc = t.ticks[end].ride.incident;
    CHECK(first_with(&t, SC_EVENT_FIRED, 0) < 0 && !sc_symbol_requires_hot_dog(inc.symbol) && t.ticks[end].ride.last_result.result == SC_SHOT_HELD_FIRE,
          "holding fire is rewarded");
    CHECK(t.ticks[inc.start].crowd[inc.figure] == SC_CROWD_WATCHING, "the fan watches");
    trace_free(&t);
}

/// ride.json's parameters, as StadiumGameTests' Fixture.load() reads them.
static sc_stadium_parameters ride_fixture_parameters(void) {
    sc_json *fixture = load_fixture("StadiumGameTests/Fixtures/ride.json");
    char error[256];
    sc_stadium_parameters p;
    CHECK(sc_stadium_parameters_decode(sc_json_get(fixture, "parameters"), &p, error, sizeof error), "ride parameters: %s", error);
    sc_json_free(fixture);
    return p;
}

static void a_bubble_held_as_the_ball_passes_beside_the_turret(void) {
    sc_stadium_parameters p = ride_fixture_parameters();
    sc_input *inputs = calloc(1950, sizeof(sc_input));
    for (int i = 0; i < 1950; i++) {
        inputs[i] = sc_input_none();
    }
    inputs[1790] = sc_input_finger(SC_TOUCH_BEGAN, F(200.0), F(600.0));
    for (int i = 1791; i < 1949; i++) {
        inputs[i] = sc_input_finger(SC_TOUCH_MOVED, F(200.0), F(600.0));
    }
    inputs[1949] = sc_input_finger(SC_TOUCH_ENDED, F(200.0), F(600.0));
    trace t = trace_run(&p, inputs, 1950);
    CHECK(t.count == 1950, "1950 ticks without overflow");
    expect_thought_decisions(&t, "the held bubble beside the turret");
    trace_free(&t);
    free(inputs);
    sc_picture_point o = sc_pp(0, 0);
    CHECK(sc_picture_distance(o, sc_pp(F(3.0), F(4.0))) == F(5.0), "3, 4, 5");
    CHECK(sc_picture_distance(o, sc_pp(F(52351.5), F(1131.75))) == F(52351.5), "far by the larger offset");
    CHECK(sc_picture_distance(o, sc_pp(F(-40.0), -F(60000.0))) == F(60000.0), "far by the larger offset, negative");
    sc_picture_rect far = {F(50000.0), F(100.0), F(40.0), F(40.0)};
    CHECK(!sc_rect_intersects_circle(far, F(200.0), F(120.0), F(44.0), -1, -1, 0), "a far rectangle misses without overflow");
}

// BalkTests.theScriptedRideNeverReachesThePitcher.
static void the_scripted_ride_never_reaches_the_pitcher(void) {
    sc_json *fixture = load_fixture("StadiumGameTests/Fixtures/ride.json");
    char error[256];
    sc_stadium_parameters p;
    CHECK(sc_stadium_parameters_decode(sc_json_get(fixture, "parameters"), &p, error, sizeof error), "ride parameters: %s", error);
    int n;
    sc_input *inputs = fixture_inputs(sc_json_get(fixture, "inputs"), &n);
    trace t = trace_run(&p, inputs, n);
    bool away = true, plain = true;
    for (int i = 0; i < t.count; i++) {
        const sc_pitcher_snapshot *pz = &t.ticks[i].ride.pitcher;
        away = away && !pz->engaged && !pz->in_view && pz->ball.state == SC_BALL_TOSSING;
        plain = plain && pz->fade == 0 && pz->crew == SC_CREW_FREE;
    }
    CHECK(away && plain, "the scripted ride never reaches the pitcher");
    expect_thought_decisions(&t, "the scripted ride");
    const sc_ride_tally *ty = &t.ticks[t.count - 1].ride.tally;
    CHECK(ty->balks == 0 && ty->balk_points == 0, "no balk");
    trace_free(&t);
    sc_inputs_free(inputs, n);
    sc_json_free(fixture);
}

// MARK: Paths no Swift test or fixture reaches

// Neither the Swift suite nor a recording keeps one bubble on a wheel past its hop, or carries one onto the Jumbotron.
// These pin the C behaviour as read from Game.swift: a wheel bounces once per overlap, and the zoom fits the screen.

static int hops_of(const sc_snapshot *s, int wheel) {
    int n = 0;
    for (int k = 0; k < s->ride.event_count; k++) {
        n += s->ride.events[k].kind == SC_EVENT_HOP && s->ride.events[k].wheel == wheel;
    }
    return n;
}

/// Moves the held bubble's middle to (x, y) for n ticks, x and y recomputed each tick; returns the wheel's hops.
static int hold_at(sc_game *g, int n, int wheel, bool on_wheel, int *pops) {
    int hops = 0;
    for (int i = 0; i < n; i++) {
        const sc_bubble *h = sc_game_held_bubble(g);
        if (!h) {
            return -1;
        }
        sc_bullpen_cart_on_picture cart = cart_of(g);
        sc_picture_rect r = cart.wheels[wheel];
        sc_fixed x = on_wheel ? r.x + r.w : F(195.0), y = on_wheel ? sc_rect_mid_y(r) : F(300.0);
        sc_snapshot s = step_keep(g, sc_input_finger(SC_TOUCH_MOVED, x + h->offset_x, y + h->offset_y));
        hops += hops_of(&s, wheel);
        *pops += has_event(&s, SC_EVENT_POPPED);
        snapshot_release(&s);
    }
    return hops;
}

static void a_bubble_kept_on_a_wheel_bounces_it_once(void) {
    sc_stadium_parameters p = stadium();
    sc_game *g = new_game(&p);
    sc_input in = sc_input_finger(SC_TOUCH_BEGAN, F(40.0), F(250.0));
    sc_game_step(g, &in);
    in = sc_input_finger(SC_TOUCH_ENDED, F(40.0), F(250.0));
    sc_game_step(g, &in);
    trace d = drive_none(g, 12);
    trace_free(&d);
    sc_bubble b = g->bubbles[0];
    in = sc_input_finger(SC_TOUCH_BEGAN, b.x + F(10.0), b.y);
    sc_game_step(g, &in);
    int pops = 0;
    int first = hold_at(g, 80, SC_WHEEL_FRONT_RIGHT, true, &pops);
    CHECK(first == 1 && pops == 0, "one bounce for one overlap, however long: %d", first);
    int away = hold_at(g, 25, SC_WHEEL_FRONT_RIGHT, false, &pops);
    int again = hold_at(g, 10, SC_WHEEL_FRONT_RIGHT, true, &pops);
    CHECK(away == 0 && again == 1 && pops == 0, "off the wheel and back on bounces it again: %d", again);
    end_game(g);
}

static void a_bubble_carried_onto_the_screen_zooms_the_camera_in(void) {
    sc_stadium_parameters p = stadium();
    const sc_whaley_parameters *w = &p.ride.whaley;
    sc_repeat_run level = {"whaley", 1, {0}, {SC_REPEAT_WHALEY}, 1, {0}, {true}, 1};
    sc_input *park = sc_script_repeat_inputs(&level, NULL, 0, 1);
    sc_game *g = new_game(&p);
    sc_game_step(g, &park[0]);
    sc_inputs_free(park, 1);
    trace d = drive_none(g, 10);
    trace_free(&d);
    sc_turret_camera cam = sc_game_camera(g);
    sc_picture_point mid;
    bool on_picture = sc_game_screen_point(g, &cam, F(160.0), F(90.0), &mid);
    CHECK(g->in_quadrant && g->whaley_shown && on_picture, "parked in the Whaley quadrant, the game on the Jumbotron");
    sc_input in = sc_input_finger(SC_TOUCH_BEGAN, mid.x, mid.y);
    sc_game_step(g, &in);
    in = sc_input_finger(SC_TOUCH_ENDED, mid.x, mid.y);
    sc_game_step(g, &in);
    d = drive_none(g, 12);
    trace_free(&d);
    sc_bubble b = g->bubbles[0];
    CHECK(b.is_frozen && b.x == mid.x && b.y == mid.y && !g->has_jumbo, "a bubble frozen over the screen, not carried: no zoom");
    sc_snapshot s = step_keep(g, sc_input_finger(SC_TOUCH_BEGAN, b.x + F(10.0), b.y));
    const sc_ride_event *zoom = find_event(&s, SC_EVENT_ZOOM);
    CHECK(has_event(&s, SC_EVENT_GRABBED) && zoom && zoom->flag && zoom->bubble == b.id, "taking it on the screen zooms in");
    CHECK(g->has_jumbo && g->jumbo.k == 1 && !g->jumbo.out && g->jumbo.bubble == b.id && g->jumbo.zoom > 0 && g->jumbo.zoom < SC_ONE,
          "toward the screen, narrowed by %f", sc_fixed_to_double(g->jumbo.zoom));
    CHECK(g->car.speed == 0 && g->car.yaw_rate == 0 && cart_none(&g->bullpen_cart) && s.ride.jumbo.ever, "the kart stopped, the Bullpen Cart gone");
    snapshot_release(&s);
    sc_fixed fx = g->finger_x, fy = g->finger_y;
    bool steady = true;
    for (int i = 0; i < 30; i++) {
        s = step_keep(g, sc_input_finger(SC_TOUCH_MOVED, fx, fy));
        steady = steady && !has_event(&s, SC_EVENT_ZOOM) && g->has_jumbo && g->jumbo.k == (i + 2 < w->zoom_ticks ? i + 2 : w->zoom_ticks);
        snapshot_release(&s);
    }
    CHECK(steady && sc_jumbo_zoom_is_in(&g->jumbo, w->zoom_ticks), "the zoom eases in over its ticks and holds");
    cam = sc_game_camera(g);
    sc_screen_geometry geometry;
    sc_screen_geometry_make(&geometry, &p);
    sc_vec3 corners[4];
    sc_screen_corners(&geometry, corners);
    // The margins are fitted on the unturned camera's projection, so the turned view keeps them to within a few points.
    sc_fixed slack = F(3.0);
    bool fits = true;
    for (int k = 0; k < 4; k++) {
        sc_picture_point q;
        fits = fits && sc_turret_point(&cam, corners[k], &q) && q.x >= w->zoom_side - slack && q.x <= p.picture.width - w->zoom_side + slack
               && q.y >= w->zoom_top - slack && q.y <= p.picture.height - w->zoom_bottom + slack;
    }
    CHECK(fits, "the screen fits the picture's margins");
    s = step_keep(g, sc_input_finger(SC_TOUCH_ENDED, fx, fy));
    zoom = find_event(&s, SC_EVENT_ZOOM);
    CHECK(zoom && !zoom->flag && zoom->bubble == b.id && g->jumbo.out && g->jumbo.k == w->zoom_ticks - 1, "letting go zooms back out");
    snapshot_release(&s);
    d = drive_none(g, w->zoom_ticks - 2);
    bool easing = g->has_jumbo && g->jumbo.k == 1;
    trace_free(&d);
    d = drive_none(g, 1);
    CHECK(easing && !g->has_jumbo && !d.ticks[0].ride.jumbo.has_zoom, "out over the same ticks");
    trace_free(&d);
    end_game(g);
}

// MARK: JumbotronIntegrationTests

static sc_jumbotron_frame observed_frame(int sequence, const sc_whaley_event *events, int count) {
    sc_jumbotron_frame f;
    memset(&f, 0, sizeof(f));
    f.session_id = "native-game";
    f.sequence = sequence;
    f.observation = sc_whaley_observation_default();
    f.observation.ready = true;
    f.observation.number = 1;
    f.observation.game_time = (double)sequence / 60;
    f.observation.x = F(100), f.observation.y = F(200), f.observation.width = F(32), f.observation.height = F(32);
    f.observation.layer.x = F(-30), f.observation.layer.y = F(-120);
    f.events = (sc_whaley_event *)events;
    f.event_count = count;
    return f;
}

static sc_input frames_input(sc_jumbotron_frame *frames, int count) {
    sc_input in = sc_input_none();
    in.frames = frames;
    in.frame_count = count;
    return in;
}

static bool whaley_events_are(const sc_snapshot *s, const sc_whaley_event *want, int count) {
    if (s->ride.whaley.event_count != count) {
        return false;
    }
    for (int i = 0; i < count; i++) {
        int64_t a[5], b[5];
        int na = sc_whaley_event_integers(&s->ride.whaley.events[i], a), nb = sc_whaley_event_integers(&want[i], b);
        if (na != nb || memcmp(a, b, sizeof(int64_t) * (size_t)na) != 0) {
            return false;
        }
    }
    return true;
}

static void jumbotron_integration(void) {
    struct {
        int crew;
        bool fan, zoomed, shows_fan, shows_game;
    } cases[] = {{SC_CREW_FREE, false, false, false, true}, {SC_CREW_FREE, true, false, true, false}, {SC_CREW_BALL, true, false, true, false}, {SC_CREW_PITCHER, true, false, true, false}, {SC_CREW_FAN, true, false, false, false}, {SC_CREW_FREE, true, true, false, true}, {SC_CREW_BALL, true, true, false, false}, {SC_CREW_FAN, true, true, false, false}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        CHECK(sc_shows_fan(cases[i].crew, cases[i].fan, cases[i].zoomed) == cases[i].shows_fan
                  && sc_shows_game(true, cases[i].crew, cases[i].fan, cases[i].zoomed) == cases[i].shows_game,
              "fan priority case %zu", i);
    }

    sc_stadium_parameters p = stadium();
    sc_game *g = new_game(&p);
    sc_input in = sc_input_finger(SC_TOUCH_BEGAN, F(100), F(300));
    sc_game_step(g, &in);
    in = sc_input_finger(SC_TOUCH_ENDED, F(100), F(300));
    sc_game_step(g, &in);
    int bubble = g->bubbles[0].id;
    sc_whaley_event contact_events[2] = {{SC_WHALEY_BUBBLE_CONTACT, bubble, 1, false, true}, {SC_WHALEY_COIN, 0, 0, false, false}};
    sc_whaley_event goal_events[1] = {{SC_WHALEY_GOAL, 0, 0, false, false}};
    sc_jumbotron_frame batch[3] = {observed_frame(1, contact_events, 2), observed_frame(1, contact_events, 2), observed_frame(2, goal_events, 1)};
    sc_input recorded[4] = {sc_input_finger(SC_TOUCH_BEGAN, F(100), F(300)), sc_input_finger(SC_TOUCH_ENDED, F(100), F(300)), frames_input(batch, 3)};
    sc_snapshot accepted = step_keep(g, frames_input(batch, 3));
    sc_whaley_event want[3] = {contact_events[0], contact_events[1], goal_events[0]};
    CHECK(whaley_events_are(&accepted, want, 3) && accepted.ride.whaley.engaged, "native outcomes consumed once, in order");
    CHECK(accepted.ride.tally.coins == 1 && accepted.ride.tally.goals == 1 && accepted.ride.tally.points == 275 && g->bubbles[0].uses_left == 1,
          "coin, goal and the contact's uses");
    sc_jumbotron_frame repeated[1] = {observed_frame(2, goal_events, 1)};
    recorded[3] = frames_input(repeated, 1);
    sc_snapshot after = step_keep(g, frames_input(repeated, 1));
    CHECK(after.ride.whaley.event_count == 0 && after.ride.tally.points == 275, "a duplicate batch adds nothing");
    trace replay = replay_through_json(&p, recorded, 4);
    CHECK(replay.count == 4 && snapshot_digest(&replay.ticks[3]) == snapshot_digest(&after)
              && whaley_events_are(&replay.ticks[2], accepted.ride.whaley.events, accepted.ride.whaley.event_count),
          "the recorded native batches replay the same outcomes");
    trace_free(&replay);
    snapshot_release(&accepted);
    snapshot_release(&after);
    end_game(g);

    g = new_game(&p);
    in = sc_input_finger(SC_TOUCH_BEGAN, F(100), F(300));
    sc_game_step(g, &in);
    in = sc_input_finger(SC_TOUCH_ENDED, F(100), F(300));
    sc_game_step(g, &in);
    int id = g->bubbles[0].id;
    sc_whaley_event pop[1] = {{SC_WHALEY_BUBBLE_CONTACT, id, 0, true, true}};
    sc_jumbotron_frame popped[1] = {observed_frame(1, pop, 1)};
    sc_snapshot r = step_keep(g, frames_input(popped, 1));
    int pops = 0;
    for (int k = 0; k < r.ride.event_count; k++) {
        pops += r.ride.events[k].kind == SC_EVENT_POPPED && r.ride.events[k].id == id;
    }
    CHECK(!sc_game_bubble(g, id) && pops == 1 && whaley_events_are(&r, pop, 1), "the native pop removes the bubble once");
    snapshot_release(&r);
    sc_whaley_event stale_events[1] = {{SC_WHALEY_BUBBLE_CONTACT, id, 2, true, true}};
    sc_jumbotron_frame stale[1] = {observed_frame(2, stale_events, 1)};
    sc_snapshot next = step_keep(g, frames_input(stale, 1));
    CHECK(!sc_game_bubble(g, id) && !has_event(&next, SC_EVENT_POPPED) && next.ride.whaley.event_count == 0
              && observation_equal(&next.ride.whaley.observation, &stale[0].observation),
          "a stale contact neither pops nor plays");
    snapshot_release(&next);
    sc_whaley_event mixed_events[3] = {{SC_WHALEY_COIN, 0, 0, false, false}, stale_events[0], {SC_WHALEY_GOAL, 0, 0, false, false}};
    sc_jumbotron_frame mixed[1] = {observed_frame(3, mixed_events, 3)};
    sc_snapshot partial = step_keep(g, frames_input(mixed, 1));
    sc_whaley_event kept[2] = {mixed_events[0], mixed_events[2]};
    CHECK(whaley_events_are(&partial, kept, 2) && observation_equal(&partial.ride.whaley.observation, &mixed[0].observation)
              && partial.ride.tally.coins == 1 && partial.ride.tally.goals == 1 && partial.ride.tally.points == 275,
          "a rejected contact among valid events");
    snapshot_release(&partial);
    end_game(g);

    g = new_game(&p);
    sc_whaley_event both[2] = {{SC_WHALEY_COIN, 0, 0, false, false}, {SC_WHALEY_GOAL, 0, 0, false, false}};
    sc_jumbotron_frame first[1] = {observed_frame(1, both, 2)};
    in = frames_input(first, 1);
    sc_game_step(g, &in);
    CHECK(g->whaley.ready && !g->whaley_engaged && g->whaley.number == 1, "an unengaged game does not score");
    sc_whaley_event coin[1] = {{SC_WHALEY_COIN, 0, 0, false, false}};
    sc_jumbotron_frame foreign = observed_frame(100, coin, 1);
    foreign.session_id = "another-host";
    foreign.observation = sc_whaley_observation_default();
    foreign.observation.ready = true;
    foreign.observation.number = 6;
    sc_snapshot fr = step_keep(g, frames_input(&foreign, 1));
    CHECK(g->whaley.number == 1 && fr.ride.whaley.event_count == 0 && fr.ride.tally.coins == 0 && fr.ride.tally.goals == 0, "a foreign session is ignored");
    snapshot_release(&fr);
    end_game(g);

    g = new_game(&p);
    sc_jumbotron_frame plain[1] = {observed_frame(1, NULL, 0)};
    in = frames_input(plain, 1);
    sc_game_step(g, &in);
    sc_vec3 world = sc_game_screen_world(g, F(100), F(200));
    sc_turret_camera cam = sc_game_camera(g);
    sc_picture_point pic;
    sc_fixed u = 0, v = 0, depth = 0, lx = 0, ly = 0;
    bool ok = sc_turret_point(&cam, world, &pic) && sc_game_plane_cast(g, &cam, pic.x, pic.y, &u, &v, &depth);
    sc_game_screen_spot(g, u, v, &lx, &ly);
    CHECK(ok && fabs(sc_fixed_to_double(lx) - 70) < 1 && fabs(sc_fixed_to_double(ly) - 80) < 1, "screen conversion uses the observed camera");
    end_game(g);
}

// MARK: ThoughtRulesTests

static void thought_rules(void) {
    sc_stadium_parameters p = stadium();
    sc_recording r = {sc_recording_version(&p), p, 1, NULL};
    sc_input none = sc_input_none();
    r.inputs = &none;
    sc_json *j = sc_recording_encode(&r);
    int versions[7] = {-1, 1, 2, 3, 4, 5, SC_RECORDING_VERSION + 1};
    char error[256];
    for (int i = 0; i < 7; i++) {
        for (int k = 0; k < j->count; k++) {
            if (strcmp(j->keys[k], "version") == 0 || strcmp(j->keys[k], "_ersion") == 0) {
                strcpy(j->keys[k], versions[i] < 0 ? "_ersion" : "version");
                sc_json_free(j->items[k]);
                j->items[k] = sc_json_int(versions[i] < 0 ? 0 : versions[i]);
            }
        }
        sc_recording out;
        bool decoded = sc_recording_decode(j, &out, error, sizeof error);
        CHECK(!decoded && strstr(error, "different gameplay rules"), "version %d is refused explicitly", versions[i]);
    }
    sc_json_free(j);

    r.parameters.crowd.hot_dog_percent = SC_HOT_DOG_PERCENT;
    r.version = sc_recording_version(&r.parameters);
    j = sc_recording_encode(&r);
    sc_recording back;
    bool round_trip = sc_recording_decode(j, &back, error, sizeof error);
    CHECK(round_trip && back.version == 7 && back.parameters.crowd.hot_dog_percent == 40 && !back.parameters.ride.alarm.quiet_in_pitcher_view &&
              sc_recording_equal(&back, &r),
          "version 7 recordings retain the raylib draw and allow requests during pitcher views");
    sc_recording_free(&back);
    sc_json_set(j, "version", sc_json_int(6));
    CHECK(!sc_recording_decode(j, &back, error, sizeof error), "a version 6 recording cannot use the new odds");
    sc_recording_free(&back);
    sc_json_set(j, "version", sc_json_int(8));
    CHECK(!sc_recording_decode(j, &back, error, sizeof error), "a version 8 recording must specify the pitcher rule");
    sc_recording_free(&back);
    sc_json_free(j);

    r.parameters.ride.alarm.quiet_in_pitcher_view = true;
    r.version = sc_recording_version(&r.parameters);
    j = sc_recording_encode(&r);
    CHECK(sc_recording_decode(j, &back, error, sizeof error) && back.version == 8 && back.parameters.ride.alarm.quiet_in_pitcher_view &&
              !back.parameters.ride.alarm.protect_balk && sc_recording_equal(&back, &r),
          "version 8 recordings keep the quiet pitcher view and request odds");
    sc_recording_free(&back);
    sc_json_set(j, "version", sc_json_int(7));
    CHECK(!sc_recording_decode(j, &back, error, sizeof error), "a version 7 recording cannot change the timing of fan requests");
    sc_recording_free(&back);
    sc_json_set(j, "version", sc_json_int(9));
    CHECK(!sc_recording_decode(j, &back, error, sizeof error), "a version 9 recording must specify the balk hold");
    sc_recording_free(&back);
    sc_json_free(j);

    r.parameters.ride.alarm.protect_balk = true;
    r.version = sc_recording_version(&r.parameters);
    j = sc_recording_encode(&r);
    CHECK(sc_recording_decode(j, &back, error, sizeof error) && back.version == 9 && back.parameters.ride.alarm.protect_balk &&
              back.parameters.ride.alarm.quiet_in_pitcher_view && sc_recording_equal(&back, &r),
          "version 9 recordings keep both the quiet pitcher view and three-second balk hold");
    sc_recording_free(&back);
    sc_json_set(j, "version", sc_json_int(8));
    CHECK(!sc_recording_decode(j, &back, error, sizeof error), "a version 8 recording cannot enable the new balk hold");
    sc_recording_free(&back);
    sc_json_free(j);
    r.parameters.ride.alarm.quiet_in_pitcher_view = false;
    j = sc_recording_encode(&r);
    CHECK(!sc_recording_decode(j, &back, error, sizeof error), "version 9 cannot disable cancellation in the balk zone");
    sc_recording_free(&back);
    sc_json_free(j);

    // A roll of 35 is still a decoy in recordings saved with the earlier 33% setting.
    r.parameters.ride.alarm.protect_balk = false;
    r.parameters.crowd.hot_dog_percent = 33;
    r.version = sc_recording_version(&r.parameters);
    j = sc_recording_encode(&r);
    sc_rng previous = sc_rng_seeded(0), current = previous;
    CHECK(sc_recording_decode(j, &back, error, sizeof error) && sc_recording_equal(&back, &r) &&
              sc_symbol_draw(&previous, 0, back.parameters.crowd.hot_dog_percent) == SC_SYMBOL_BASEBALL &&
              sc_symbol_draw(&current, 0, SC_HOT_DOG_PERCENT) == SC_SYMBOL_HOT_DOG && previous.state == current.state,
          "earlier version 7 games keep their recorded odds and consume the same random draw");
    sc_recording_free(&back);
    sc_json_free(j);

    r.version = SC_RECORDING_VERSION_ODDS;
    r.parameters.crowd.hot_dog_percent = SC_V6_HOT_DOG_PERCENT;
    j = sc_recording_encode(&r);
    CHECK(!sc_recording_decode(j, &back, error, sizeof error), "a version 7 recording must specify the new odds");
    sc_recording_free(&back);
    sc_json_free(j);
    const int invalid[] = {-1, 101};
    for (int i = 0; i < 2; i++) {
        r.parameters.crowd.hot_dog_percent = invalid[i];
        j = sc_recording_encode(&r);
        CHECK(!sc_recording_decode(j, &back, error, sizeof error), "invalid hot dog percent %d", invalid[i]);
        sc_recording_free(&back);
        sc_json_free(j);
    }

    int64_t seeds[4] = {0, 1, 20261101, -1};
    for (int s = 0; s < 4; s++) {
        sc_rng rng = sc_rng_seeded(seeds[s]);
        sc_rng reference = rng;
        int totals[4] = {0}, wrong = 0;
        for (int variation = 0; variation < 10000; variation++) {
            int symbol = sc_symbol_draw(&rng, variation, SC_HOT_DOG_PERCENT);
            totals[symbol]++;
            wrong += sc_symbol_requires_hot_dog(symbol) != (sc_rng_next(&reference) % 100 < 40);
        }
        CHECK(!wrong && rng.state == reference.state, "only rolls 0 through 39 request a hot dog, using one draw each");
        CHECK(totals[0] >= 3700 && totals[0] <= 4300 && totals[1] >= 1800 && totals[1] <= 2200 && totals[2] >= 1800 && totals[2] <= 2200
                  && totals[3] >= 1800 && totals[3] <= 2200,
              "seed %lld: 40%% hot dogs and three balanced decoys", (long long)seeds[s]);
    }
    sc_rng rng = sc_rng_seeded(20261101);
    int want[12] = {SC_SYMBOL_BASEBALL, SC_SYMBOL_MUSIC, SC_SYMBOL_MUSTARD, SC_SYMBOL_HOT_DOG, SC_SYMBOL_MUSIC, SC_SYMBOL_MUSTARD,
                    SC_SYMBOL_BASEBALL, SC_SYMBOL_HOT_DOG, SC_SYMBOL_MUSTARD, SC_SYMBOL_BASEBALL, SC_SYMBOL_MUSIC, SC_SYMBOL_HOT_DOG};
    bool same = true;
    for (int i = 0; i < 12; i++) {
        same = same && sc_symbol_draw(&rng, i, SC_HOT_DOG_PERCENT) == want[i];
    }
    CHECK(same && rng.state == 7681369315931781609ULL, "the weighted draw keeps the recorded outcome stream");

    bool predecessors[4] = {false};
    for (int figure = 0; figure < 4; figure++) {
        for (int symbol = 0; symbol < 4; symbol++) {
            sc_fan_thought t = sc_fan_thought_make(figure, 300, 390, 300, symbol);
            int counts[4] = {0};
            bool ok = true;
            for (int tick = 3; tick <= 57; tick += 6) {
                sc_thought_frame f;
                ok = ok && sc_fan_thought_frame(&t, tick, &f) && f.spinning && f.progress == 0 && f.symbol != f.next_symbol;
                counts[f.symbol]++;
            }
            CHECK(ok && counts[0] == 4 && counts[1] == 2 && counts[2] == 2 && counts[3] == 2, "the reel shows four hot dogs in ten slots");
            sc_thought_frame slot, last, settled;
            sc_fan_thought_frame(&t, 276, &slot);
            sc_fan_thought_frame(&t, 299, &last);
            sc_fan_thought_frame(&t, 300, &settled);
            CHECK(slot.next_symbol == symbol && slot.progress == 0 && last.symbol == slot.symbol && last.next_symbol == symbol
                      && last.progress == 23.0 / 24.0 && settled.symbol == symbol && settled.next_symbol == symbol && !settled.spinning,
                  "figure %d lands on %d", figure, symbol);
            if (symbol == SC_SYMBOL_HOT_DOG) {
                predecessors[slot.symbol] = true;
            }
        }
    }
    CHECK(!predecessors[0] && predecessors[1] && predecessors[2] && predecessors[3], "all three decoys can precede a hot dog");

    for (int symbol = 0; symbol < 4; symbol++) {
        sc_incident inc = {100, 7, false, symbol, 400, 460, 0, -1, -1, SC_ITEM_HOT_DOG, -1, -1, -1};
        sc_thought_frame f;
        CHECK(!sc_incident_thought(&inc, 99, &f), "no thought before the beep");
        CHECK(sc_incident_thought(&inc, 399, &f) && f.spinning, "spinning before the start");
        CHECK(sc_incident_thought(&inc, 400, &f) && f.symbol == symbol && !f.spinning, "settled at the start");
        CHECK(sc_incident_crew_end(&inc) == 490, "the camera result hold");
        CHECK(sc_incident_thought(&inc, 489, &f) && f.symbol == symbol && !sc_incident_thought(&inc, 490, &f), "kept through the hold");
    }
}

// MARK: WaterSprayTests

static void water_spray(void) {
    sc_water_spray water = {2, 100};
    CHECK(sc_water_spray_progress(&water, 99) < 0 && sc_water_spray_progress(&water, 100) == 0 && sc_water_spray_progress(&water, 144) == 44.0 / 45.0
              && sc_water_spray_progress(&water, 145) < 0,
          "the jet's progress");
    CHECK(sc_water_impact_tick(&water) == 118 && sc_water_end_tick(&water) == 298, "impact and end");
    CHECK(sc_water_lens_strength(&water, 117) == 0 && sc_water_lens_strength(&water, 118) == 1 && sc_water_lens_strength(&water, 208) == 0.25
              && sc_water_lens_strength(&water, 297) > 0 && sc_water_lens_strength(&water, 298) == 0,
          "the wet lens");
    CHECK(!sc_water_is_active(&water, 99) && sc_water_is_active(&water, 100) && sc_water_is_active(&water, 297) && !sc_water_is_active(&water, 298),
          "active between start and end");

    sc_water_schedule s = sc_water_schedule_new();
    int opening[5] = {0, 89, 90, 400, 10000};
    for (int i = 0; i < 5; i++) {
        sc_water_schedule_advance(&s, opening[i], 1, true);
        CHECK(!s.has_latest, "elapsed time never makes the opening round eligible");
    }
    sc_water_schedule_advance(&s, 10001, 2, true);
    sc_water_schedule_advance(&s, 10090, 2, true);
    CHECK(!s.has_latest, "the lead-in starts when the first round ends");
    sc_water_schedule_advance(&s, 10091, 2, false);
    sc_water_schedule_advance(&s, 10169, 2, false);
    CHECK(!s.has_latest, "presentations defer the spray");
    sc_water_schedule_advance(&s, 10170, 2, true);
    CHECK(s.has_latest && s.latest.round == 2 && s.latest.start_tick == 10170, "the first spray");
    for (int i = 0; i < 10; i++) {
        sc_water_schedule_advance(&s, 10170, 2, true);
    }
    sc_water_schedule_advance(&s, 10500, 2, true);
    CHECK(s.latest.start_tick == 10170 && sc_water_lens_strength(&s.latest, 10500) == 0, "re-rendering never restarts it");
    sc_water_schedule_advance(&s, 10501, 3, true);
    sc_water_schedule_advance(&s, 10590, 3, true);
    CHECK(s.latest.round == 2, "each new round receives its own lead-in");
    sc_water_schedule_advance(&s, 10591, 3, true);
    CHECK(s.latest.round == 3 && s.latest.start_tick == 10591, "the third round's spray");

    sc_stadium_parameters p = stadium();
    sc_repeat_run parked = {"parked", 1, {0}, {SC_REPEAT_CANNON}, 1, {0}, {true}, 1000};
    sc_input *inputs = sc_script_repeat_inputs(&parked, NULL, 0, 1000);
    trace t = trace_run(&p, inputs, 1000);
    bool dry = true;
    for (int i = 0; i < t.count; i++) {
        dry = dry && sc_repeat_is_held(&t.ticks[i].ride.repeat) && sc_interlude_round(&t.ticks[i].ride.interlude) == 1 && !t.ticks[i].ride.has_water_spray;
    }
    CHECK(dry, "parking cannot manufacture completion of the first round");
    trace_free(&t);
    sc_inputs_free(inputs, 1000);

    int done = 4415;
    inputs = sc_script_repeat_inputs(NULL, &done, 1, 5000);
    sc_game *g = new_game(&p);
    uint64_t initial = g->rng.state;
    trace run = {0, NULL, NULL};
    int starts = 0, start_round = 0, start_tick = -1;
    bool quiet = true;
    for (int i = 0; i < 5000; i++) {
        uint64_t before = g->rng.state;
        sc_ride_tally tally = g->tally;
        trace_step(&run, g, &inputs[i]);
        const sc_snapshot *now = &run.ticks[run.count - 1];
        if (now->tick == 399) {
            CHECK(g->rng.state == initial && g->tally.points == 0 && !g->water.has_latest, "the opening is dry and draws nothing");
        }
        if (now->ride.has_water_spray && now->ride.water_spray.start_tick == now->tick) {
            quiet = quiet && g->rng.state == before && memcmp(&g->tally, &tally, sizeof tally) == 0 && now->ride.event_count == 0;
            starts++;
            start_round = now->ride.water_spray.round;
            start_tick = now->tick;
        }
    }
    CHECK(quiet, "the spray consumes no randomness and scores nothing");
    int completion = -1;
    for (int i = 0; i < run.count && completion < 0; i++) {
        if (sc_interlude_round(&run.ticks[i].ride.interlude) == 2) {
            completion = i;
        }
    }
    CHECK(starts == 1 && start_round == 2 && start_tick == completion + SC_WATER_LEAD_TICKS, "one spray, after round one by the lead-in");
    CHECK(g->water.has_latest && g->water.latest.round == 2 && g->water.latest.start_tick == start_tick && !sc_water_is_active(&g->water.latest, 4999),
          "the latest spray is the one, dry by the end");
    trace again = replay_through_json(&p, inputs, 5000);
    sc_digest d = SC_DIGEST_INIT;
    for (int i = 0; i < again.count; i++) {
        sc_game_digest_mix(&d, &again.ticks[i]);
    }
    CHECK(again.count == 5000 && snapshot_digest(&again.ticks[4999]) == snapshot_digest(&run.ticks[4999]) && d.value == g->digest.value,
          "the replay through JSON ends as the run did, with its digest");
    trace_free(&again);
    trace_free(&run);
    end_game(g);
    sc_inputs_free(inputs, 5000);
    sc_game *fresh = new_game(&p);
    trace reset = drive_none(fresh, SC_WATER_LEAD_TICKS + 1);
    bool new_dry = true;
    for (int i = 0; i < reset.count; i++) {
        new_dry = new_dry && !reset.ticks[i].ride.has_water_spray;
    }
    CHECK(new_dry, "a new run starts with a dry opening round");
    trace_free(&reset);
    end_game(fresh);
}

// MARK: InterludeTests

static int interlude_rows(const trace *t, int rows[][4], int cap) {
    int n = 0;
    for (int i = 0; i < t->count; i++) {
        for (int k = 0; k < t->ticks[i].ride.event_count; k++) {
            const sc_ride_event *e = &t->ticks[i].ride.events[k];
            if (e->kind == SC_EVENT_INTERLUDE && n < cap) {
                rows[n][0] = t->ticks[i].tick, rows[n][1] = e->flag, rows[n][2] = e->fan, rows[n][3] = e->number;
                n++;
            }
        }
    }
    return n;
}

static bool phase_is(const trace *t, int tick, int phase, int k, int left, int shot) {
    const sc_interlude_snapshot *s = &t->ticks[tick].ride.interlude;
    return s->has_on && s->on.phase == phase && s->on.k == k && s->on.left == left && s->on.shot == shot;
}

static bool fired_at(const trace *t, int tick, int figure, int part, sc_fixed distance) {
    for (int k = 0; k < t->ticks[tick].ride.event_count; k++) {
        const sc_ride_event *e = &t->ticks[tick].ride.events[k];
        if (e->kind == SC_EVENT_FIRED && e->item == SC_ITEM_HOT_DOG && e->figure == figure && e->part == part && e->distance == distance) {
            return true;
        }
    }
    return false;
}

static void interludes(void) {
    sc_stadium_parameters p = stadium();
    int done = 4415;
    sc_input *inputs = sc_script_repeat_inputs(NULL, &done, 1, 4700);
    trace t = trace_run(&p, inputs, 4700);
    sc_inputs_free(inputs, 4700);
    int rows[8][4];
    int n = interlude_rows(&t, rows, 8);
    CHECK(n == 2 && rows[0][0] == 3906 && rows[0][1] == 1 && rows[0][2] == 153 && rows[0][3] == 1 && rows[1][0] == 4565 && rows[1][1] == 0
              && rows[1][2] == 153 && rows[1][3] == 1,
          "the interlude comes after a round");
    CHECK(t.ticks[3906].ride.repeat.unwrapped >= p.ride.interlude.at && !t.ticks[3905].ride.interlude.has_on, "at its point");
    bool lap = false;
    for (int k = 0; k < t.ticks[3467].ride.event_count; k++) {
        lap = lap || (t.ticks[3467].ride.events[k].kind == SC_EVENT_LAP && t.ticks[3467].ride.events[k].value == 1);
    }
    CHECK(lap, "after a round");
    CHECK(phase_is(&t, 3906, 1, 1, 0, -1) && phase_is(&t, 3994, 1, 89, 0, -1) && phase_is(&t, 3995, 2, 90, 0, -1) && phase_is(&t, 4414, 2, 90, 0, -1),
          "turning in, then browsing");
    CHECK(phase_is(&t, 4415, 3, 90, 60, 4415) && phase_is(&t, 4475, 4, 90, 0, 4415) && phase_is(&t, 4564, 4, 1, 0, 4415) && !t.ticks[4565].ride.interlude.has_on,
          "Done, the catch, and back");
    bool browsing = true;
    for (int i = 3995; i < 4415; i++) {
        browsing = browsing && phase_is(&t, i, 2, 90, 0, -1);
    }
    CHECK(browsing, "the phone waits for the recorded Done input");
    int next_round = -1;
    for (int i = 0; i < t.count && next_round < 0; i++) {
        if (sc_interlude_round(&t.ticks[i].ride.interlude) == 2) {
            next_round = i;
        }
    }
    const sc_ride_event *ended = find_event(&t.ticks[next_round], SC_EVENT_INTERLUDE);
    CHECK(next_round == 4565 && ended && !ended->flag && ended->fan == 153 && ended->number == 1, "the round changes when the phone visit fully ends");
    int first_spray = next_round + SC_WATER_LEAD_TICKS, sprays = 0;
    bool dry = true;
    for (int i = 0; i < t.count; i++) {
        if (i < first_spray) {
            dry = dry && !t.ticks[i].ride.has_water_spray;
        }
        if (t.ticks[i].ride.has_water_spray && t.ticks[i].ride.water_spray.start_tick == i) {
            CHECK(i == first_spray && t.ticks[i].ride.water_spray.round == 2, "the first spray at %d", i);
            sprays++;
        }
    }
    CHECK(dry && sprays == 1, "the opening lap, phone visit and lead-in stay dry");
    CHECK(fired_at(&t, 4415, 153, 0, 7030683), "the departure's hot dog");
    bool still = true, no_cart = true, fan = true, no_beep = true;
    for (int i = 3906; i <= 4565; i++) {
        still = still && sc_car_equal(&t.ticks[i].car, &t.ticks[3906].car);
        no_beep = no_beep && !has_event(&t.ticks[i], SC_EVENT_BEEP);
        if (i >= 3907) {
            no_cart = no_cart && cart_none(&t.ticks[i].ride.bullpen_cart);
        }
        if (i < 4565) {
            fan = fan && t.ticks[i].ride.pitcher.crew == SC_CREW_FAN;
        }
    }
    CHECK(still && !sc_car_equal(&t.ticks[4699].car, &t.ticks[4565].car), "the ride pauses for the visit");
    CHECK(no_cart && !cart_none(&t.ticks[3906].ride.bullpen_cart) && !cart_none(&t.ticks[4566].ride.bullpen_cart), "no Bullpen Cart during the visit");
    CHECK(fan && t.ticks[4565].ride.pitcher.crew == SC_CREW_FREE && no_beep, "the crew on the fan, no doll");
    CHECK(t.ticks[4565].ride.next_alarm == 4925, "the next doll after the gap");
    sc_turret_camera cam = t.cameras[4000];
    sc_figure figures[192];
    sc_stands_figures(&p.stands, figures, 192);
    sc_fixed qx, qy, qd;
    sc_picture_rect r;
    CHECK(sc_turret_project(&cam, sc_figure_head(&figures[153]), &qx, &qy, &qd) && fabs(sc_fixed_to_double(qx) - 195.07) < 0.1
              && fabs(sc_fixed_to_double(qy) - 251.58) < 0.1,
          "the head at (%f, %f)", sc_fixed_to_double(qx), sc_fixed_to_double(qy));
    CHECK(sc_turret_rect(&cam, sc_figure_head(&figures[153]), figures[153].head_r, &r) && fabs(sc_fixed_to_double(r.w) / 2 - 40.0) < 0.1,
          "the head's radius %f", sc_fixed_to_double(r.w) / 2);
    sc_game *probe = new_game(&p);
    CHECK(t.ticks[4565].ride.interlude.next == p.ride.interlude.at + sc_track_total(&probe->track), "the next visit a lap on");
    end_game(probe);
    trace_free(&t);

    sc_fixed spot = 0;
    CHECK(SC_REPEAT_INTERLUDE == 4 && sc_repeat_stretch(&p.ride.repeat, SC_REPEAT_INTERLUDE) == NULL
              && sc_repeat_spot(&p.ride.repeat, SC_REPEAT_INTERLUDE, &spot) && spot == F(40.0) && SC_CREW_FAN == 3,
          "the interlude's level: no stretch, a spot");
    sc_repeat_run level = {"interlude", 1, {0}, {SC_REPEAT_INTERLUDE}, 1, {0}, {true}, 1700};
    int dones[2] = {509, 1288};
    inputs = sc_script_repeat_inputs(&level, dones, 2, 1700);
    t = trace_run(&p, inputs, 1700);
    sc_inputs_free(inputs, 1700);
    n = interlude_rows(&t, rows, 8);
    int want[5][3] = {{0, 1, 1}, {659, 0, 1}, {779, 1, 2}, {1438, 0, 2}, {1558, 1, 3}};
    bool same = n == 5;
    for (int i = 0; same && i < 5; i++) {
        same = rows[i][0] == want[i][0] && rows[i][1] == want[i][1] && rows[i][3] == want[i][2];
    }
    CHECK(same, "the interlude's level repeats it");
    bool held = true, quiet = true;
    for (int i = 0; i < t.count; i++) {
        held = held && sc_repeat_is_held(&t.ticks[i].ride.repeat) && t.ticks[i].ride.repeat.parked_at == F(40.0);
        quiet = quiet && !has_event(&t.ticks[i], SC_EVENT_BEEP);
    }
    CHECK(held && quiet, "held at its spot, no doll");
    trace_free(&t);
    sc_ride_event e = ev(SC_EVENT_INTERLUDE);
    e.flag = true, e.fan = 153, e.number = 2;
    int64_t code[8];
    CHECK(sc_ride_event_code(&e, code) == 4 && code[0] == 24 && code[1] == 1 && code[2] == 153 && code[3] == 2, "the interlude's digest code");

    int dones2[3] = {400, 450, 675};
    level.ticks = 1600;
    inputs = sc_script_repeat_inputs(&level, dones2, 3, 1600);
    t = trace_run(&p, inputs, 1600);
    sc_inputs_free(inputs, 1600);
    CHECK(phase_is(&t, 399, 2, 90, 0, -1) && phase_is(&t, 400, 3, 90, 60, 400) && phase_is(&t, 450, 3, 90, 10, 400), "Done while browsing");
    CHECK(fired_at(&t, 400, 153, 0, 6865510), "the hot dog at Done");
    n = interlude_rows(&t, rows, 8);
    CHECK(n == 3 && rows[0][0] == 0 && rows[1][0] == 550 && rows[1][1] == 0 && rows[2][0] == 670 && rows[2][3] == 2, "three visits' events");
    CHECK(phase_is(&t, 675, 1, 6, 0, -1) && phase_is(&t, 759, 2, 90, 0, -1) && phase_is(&t, 1599, 2, 90, 0, -1),
          "Done during the entrance is ignored, and the next visit stays open");
    trace_free(&t);
    sc_input done_in = sc_input_none();
    done_in.done = true;
    sc_input none = sc_input_none(), back;
    sc_json *dj = sc_input_encode(&done_in), *nj = sc_input_encode(&none);
    char *dt = sc_json_write(dj), *nt = sc_json_write(nj), error[128];
    sc_json *parsed = sc_json_parse(dt, strlen(dt), error, sizeof error);
    CHECK(strcmp(dt, "{\"done\":true}") == 0 && strcmp(nt, "{}") == 0 && parsed && sc_input_decode(parsed, &back, error, sizeof error)
              && sc_input_equal(&back, &done_in),
          "Done is an input: %s", dt);
    sc_json_free(parsed);
    sc_json_free(dj);
    sc_json_free(nj);
    free(dt);
    free(nt);
}

// MARK: StadiumGameTests

static void the_scripted_ride_tells_its_story(void) {
    sc_stadium_parameters p = stadium();
    trace t = script_run(SC_HAND_RIDE, &p);
    char story[4096] = "";
    sc_alarm_result results[4];
    int result_count = 0, fired = 0;
    for (int i = 0; i < t.count; i++) {
        const sc_snapshot *s = &t.ticks[i];
        for (int k = 0; k < s->ride.event_count; k++) {
            const sc_ride_event *e = &s->ride.events[k];
            char line[96] = "";
            switch (e->kind) {
                case SC_EVENT_BUBBLE:
                    snprintf(line, sizeof line, "bubble %d %s|", e->id, e->pipe == 0 ? "left" : "right");
                    break;
                case SC_EVENT_GRABBED:
                    snprintf(line, sizeof line, "grabbed %d|", e->id);
                    break;
                case SC_EVENT_RELEASED:
                    snprintf(line, sizeof line, "released %d|", e->id);
                    break;
                case SC_EVENT_POPPED:
                    snprintf(line, sizeof line, "popped %d|", e->id);
                    break;
                case SC_EVENT_HOP:
                    snprintf(line, sizeof line, "hop %s %d%s|", sc_wheel_case_name(e->wheel), e->bubble, e->flag ? " on" : "");
                    break;
                case SC_EVENT_BEEP:
                    snprintf(line, sizeof line, "%s|", e->flag ? "beep in garden" : "beep");
                    break;
                case SC_EVENT_LOCKED:
                    snprintf(line, sizeof line, "locked %d|", e->id);
                    break;
                case SC_EVENT_UNLOCKED:
                    snprintf(line, sizeof line, "unlocked|");
                    break;
                case SC_EVENT_FIRED:
                    snprintf(line, sizeof line, "%s on %d|", sc_item_name(e->item), e->figure);
                    fired++;
                    break;
                case SC_EVENT_RESULT:
                    snprintf(line, sizeof line, "%s|", sc_shot_headline(e->value));
                    if (result_count < 4 && s->ride.has_last_result) {
                        results[result_count++] = s->ride.last_result;
                    }
                    break;
                case SC_EVENT_LAP:
                    snprintf(line, sizeof line, "lap %d|", e->value);
                    break;
                default:
                    break;
            }
            strncat(story, line, sizeof story - strlen(story) - 1);
        }
    }
    CHECK(result_count == 2 && fired == 2, "two results, two shots");
    char want[1024];
    snprintf(want, sizeof want,
             "bubble 1 right|grabbed 1|hop rearRight 1 on|hop rearRight 1 on|hop rearRight 1 on|hop rearRight 1|hop rearRight 1 on|released 1|"
             "beep in garden|bubble 2 right|grabbed 2|locked 2|hop rearRight 1|popped 1|hop rearRight 1|hot dog on %d|HOT DOG SERVED!|released 2|"
             "beep|bubble 3 right|grabbed 3|locked 3|hot dog on %d|NO HOT DOG WANTED|released 3|beep in garden|",
             results[0].figure, results[result_count > 1 ? 1 : 0].figure);
    CHECK(strcmp(story, want) == 0, "the scripted ride's story: %s", story);
    CHECK(results[0].result == SC_SHOT_SERVED && results[1].result == SC_SHOT_UNWANTED && sc_symbol_requires_hot_dog(results[0].symbol)
              && !sc_symbol_requires_hot_dog(results[1].symbol) && results[0].garden && !results[1].garden,
          "served in the garden, then unwanted out of it");
    int points[6][2] = {{91, 0}, {92, 10}, {133, 30}, {169, 60}, {222, 60}, {242, 70}};
    for (int i = 0; i < 6; i++) {
        CHECK(t.ticks[points[i][0]].ride.tally.points == points[i][1], "points at %d", points[i][0]);
    }
    CHECK(t.ticks[169].ride.streak == 3 && t.ticks[222].ride.streak == 0 && t.ticks[242].ride.streak == 1, "the streak");
    CHECK(t.ticks[700].ride.zoom == SC_ONE && t.ticks[900].ride.zoom > F(1.3) && t.ticks[1000].ride.zoom == SC_ONE, "the zoom");
    CHECK(t.ticks[91].ride.tempo == F(76.0) && t.ticks[175].ride.tempo == F(104.0) && t.ticks[600].ride.tempo == F(76.0), "the tempo");
    const sc_ride_tally *ty = &t.ticks[t.count - 1].ride.tally;
    CHECK(ty->alarms == 3 && ty->garden == 2 && ty->served == 1 && ty->wrong == 1 && ty->bounces == 7 && ty->on_beat == 4 && ty->points == 70
              && ty->best_streak == 3,
          "the tally");
    expect_thought_decisions(&t, "the scripted ride");
    bool untoggled = true;
    for (int i = 0; i < t.count; i++) {
        untoggled = untoggled && !t.ticks[i].ride.repeat.ever && t.ticks[i].ride.repeat.state == SC_REPEAT_OFF && t.ticks[i].ride.repeat.direction == 1;
    }
    CHECK(untoggled, "the scripted ride never uses the toggle");
    trace_free(&t);
}

void test_rules(void) {
    the_hit_box_is_gray_whales();
    the_turret_faces_the_jumbotron();
    the_bullpen_carts_wheels_and_pipes();
    a_tap_shoots_a_bubble_out_of_the_nearer_pipe();
    a_finger_on_a_bubble_swells_it();
    a_bubble_newly_on_a_wheel_bounces_it();
    the_guard_rails_keep_the_kart_on_the_track();
    the_dolls_go_off_on_the_clock();
    the_reel_gives_every_symbol_the_same_window();
    a_held_bubble_locks_on_the_fan();
    the_view_zooms_out_while_locked();
    only_the_settled_hot_dog_picture();
    a_hot_dog_shot_must_fall_inside_the_window();
    a_missed_request_while_the_finger_is_down();
    a_touch_taken_away_lets_go_of_the_lock();
    a_hot_dog_is_caught();
    a_bubble_held_as_the_ball_passes_beside_the_turret();
    the_scripted_ride_never_reaches_the_pitcher();
    a_bubble_kept_on_a_wheel_bounces_it_once();
    a_bubble_carried_onto_the_screen_zooms_the_camera_in();
    jumbotron_integration();
    thought_rules();
    water_spray();
    interludes();
    the_scripted_ride_tells_its_story();
    rules_repeat();
    rules_balk();
}
