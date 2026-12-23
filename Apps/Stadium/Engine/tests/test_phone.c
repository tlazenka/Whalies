// The fan's phone over the ride (milestone 5b), against StadiumKit's own expectations.
//
// phone: PhoneTests.thePhoneIsDirectlyAheadOfHisEyes and .theFansFingerFollowsYoursOnAHandAndAnArm under their names,
// the hands of RevisionThreeReleaseTests.theWorkedControlReadsTheSameWithEitherPackage (halfway down at 4419, hidden at
// 4423), InterludeOverlay's layout through a visit, the session's finger and the touches the phone takes.
// handset: the canvas's layers, blur and images, and the phone and hands as FanPhone and FanHandsView paint them, the
// placeholder on the screen.
// dialling: the Swift they follow, by digest, value and literal (named so that no other suite's name holds it).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "swift_source.h"
#include "stadium/board.h"
#include "stadium/handset.h"
#include "stadium/phone.h"
#include "stadium/session.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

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

static bool near_point(sc_point a, double x, double y) { return fabs(a.x - x) < 1e-9 && fabs(a.y - y) < 1e-9; }
static bool same_point(sc_point a, sc_point b) { return a.x == b.x && a.y == b.y; }

// MARK: PhoneTests

/// PhoneTests.thePhoneIsDirectlyAheadOfHisEyes
static void the_phone_is_directly_ahead_of_his_eyes(void) {
    sc_phone_frame phone = sc_phone_frame_make(390, 844);
    CHECK(phone.centre.x == 195 && phone.screen_w == 280 && fabs(phone.screen_h - 497) < 1e-9, "the phone at 390 by 844: %g by %g", phone.screen_w, phone.screen_h);
    CHECK(fabs(phone.centre.y - 506.4) < 1e-9 && fabs(phone.top - 242.9) < 1e-9, "its middle at %g, its top at %g", phone.centre.y, phone.top);
    sc_phone_frame small_screen = sc_phone_frame_make(375, 667);
    CHECK(fabs(small_screen.screen_h - 430.25) < 1e-9 && fabs(small_screen.top - 166.75) < 1e-9, "375 by 667");
    CHECK(fabs(small_screen.centre.y + small_screen.screen_h / 2 + 15 - 627) < 1e-9, "375 by 667: the body's foot 40 points up");
    sc_phone_frame pad = sc_phone_frame_make(1024, 1366);
    CHECK(pad.centre.x == 512 && pad.screen_w == 300 && pad.screen_h == 532.5 && fabs(pad.centre.y - 819.6) < 1e-9, "1024 by 1366");
    sc_phone_frame small = sc_phone_frame_make(420, 820);
    CHECK(small.screen_w == 300 && fabs(small.centre.y - 492) < 1e-9 && fabs(small.top - 210.75) < 1e-9, "420 by 820");
    sc_phone_frame wide = sc_phone_frame_make(1366, 1024);
    CHECK(wide.centre.x == 683 && wide.screen_w == 300 && fabs(wide.centre.y - 614.4) < 1e-9 && fabs(wide.top - 333.15) < 1e-9, "1366 by 1024");
}

/// PhoneTests' gap: the least distance between two limbs' centre lines, zero where they cross.
static double gap(const sc_limb *a, const sc_limb *b) {
    sc_point p = a->from, q = a->to, r = b->from, s = b->to;
#define CROSS(u, v) ((u).x * (v).y - (u).y * (v).x)
    sc_point qp = {q.x - p.x, q.y - p.y}, rp = {r.x - p.x, r.y - p.y}, sp = {s.x - p.x, s.y - p.y};
    sc_point sr = {s.x - r.x, s.y - r.y}, pr = {p.x - r.x, p.y - r.y}, qr = {q.x - r.x, q.y - r.y};
    double d1 = CROSS(qp, rp), d2 = CROSS(qp, sp), d3 = CROSS(sr, pr), d4 = CROSS(sr, qr);
#undef CROSS
    if (d1 * d2 < 0 && d3 * d4 < 0) {
        return 0;
    }
    const sc_point *ends[4][3] = {{&p, &r, &s}, {&q, &r, &s}, {&r, &p, &q}, {&s, &p, &q}};
    double least = INFINITY;
    for (int i = 0; i < 4; i++) {
        sc_point x = *ends[i][0], u = *ends[i][1], v = *ends[i][2];
        sc_point d = {v.x - u.x, v.y - u.y};
        double length = d.x * d.x + d.y * d.y;
        double t = length > 0 ? fmax(0, fmin(1, ((x.x - u.x) * d.x + (x.y - u.y) * d.y) / length)) : 0;
        sc_point e = {x.x - (u.x + d.x * t), x.y - (u.y + d.y * t)};
        double l = sqrt(e.x * e.x + e.y * e.y);
        least = l < least ? l : least;
    }
    return least;
}

/// PhoneTests' attached (RevisionThreeReleaseTests' handsJoined): every limb joins, through the others, one that leaves
/// the view.
static bool attached(const sc_limb *limbs, int count, double w, double h) {
    bool reached[16] = {false};
    int n = 0;
    for (int i = 0; i < count; i++) {
        const sc_point *e[2] = {&limbs[i].from, &limbs[i].to};
        for (int k = 0; k < 2; k++) {
            reached[i] = reached[i] || e[k]->x < 0 || e[k]->y < 0 || e[k]->x > w || e[k]->y > h;
        }
        n += reached[i];
    }
    bool grew = true;
    while (grew) {
        grew = false;
        for (int i = 0; i < count; i++) {
            for (int j = 0; !reached[i] && j < count; j++) {
                double reach = fmax(limbs[i].from_radius, limbs[i].to_radius) + fmax(limbs[j].from_radius, limbs[j].to_radius);
                if (reached[j] && gap(&limbs[i], &limbs[j]) <= reach) {
                    reached[i] = true, grew = true, n++;
                }
            }
        }
    }
    return n > 0 && n == count;
}

static bool same_limb(const sc_limb *a, const sc_limb *b) {
    return a->from.x == b->from.x && a->from.y == b->from.y && a->to.x == b->to.x && a->to.y == b->to.y && a->from_radius == b->from_radius &&
           a->to_radius == b->to_radius;
}

/// Field by field: the struct's padding is no part of it.
static bool same_hands(const sc_fan_hands *a, const sc_fan_hands *b) {
    bool same = same_point(a->tip, b->tip) && same_point(a->pointing, b->pointing) && a->unit == b->unit && a->pressed == b->pressed;
    for (int i = 0; same && i < SC_HANDS_BEHIND; i++) {
        same = same_limb(&a->behind[i], &b->behind[i]);
    }
    for (int i = 0; same && i < SC_HANDS_OVER; i++) {
        same = same_limb(&a->over[i], &b->over[i]);
    }
    return same;
}

static int all_limbs(const sc_fan_hands *h, sc_limb *out) {
    memcpy(out, h->behind, sizeof h->behind);
    memcpy(out + SC_HANDS_BEHIND, h->over, sizeof h->over);
    return SC_HANDS_BEHIND + SC_HANDS_OVER;
}

/// PhoneTests.theFansFingerFollowsYoursOnAHandAndAnArm
static void the_fans_finger_follows_yours(void) {
    sc_point rest = sc_hand_rest(280, 497);
    CHECK(fabs(rest.x - 218.4) < 1e-9 && fabs(rest.y - 539.72) < 1e-9, "the finger rests at (%g, %g)", rest.x, rest.y);
    sc_phone_hand hand;
    sc_phone_hand_init(&hand);
    bool pressed = true;
    CHECK(same_point(sc_phone_hand_tip(&hand, 0, rest, &pressed), rest) && !pressed, "at rest");
    sc_phone_hand_touch(&hand, SC_TOUCH_BEGAN, sc_point_make(100, 200), 10, rest);
    bool p14, p15;
    sc_point at10 = sc_phone_hand_tip(&hand, 10, rest, &pressed);
    sc_phone_hand_tip(&hand, 14, rest, &p14);
    sc_point at15 = sc_phone_hand_tip(&hand, 15, rest, &p15);
    CHECK(same_point(at10, rest) && !p14, "it sets off from rest, not yet pressing at 14");
    CHECK(near_point(at15, 100, 200) && p15, "at the touch, pressing, five ticks on");
    sc_phone_hand_touch(&hand, SC_TOUCH_MOVED, sc_point_make(120, 260), 16, rest);
    CHECK(near_point(sc_phone_hand_tip(&hand, 16, rest, &pressed), 120, 260) && pressed, "it follows a move at once");
    sc_phone_hand_touch(&hand, SC_TOUCH_ENDED, sc_point_make(120, 260), 20, rest);
    sc_point at38 = sc_phone_hand_tip(&hand, 38, rest, &pressed);
    CHECK(at38.x == 120 && at38.y == 260 && !pressed, "lifted, it hovers 18 ticks");
    CHECK(near_point(sc_phone_hand_tip(&hand, 50, rest, &pressed), 169.2, 399.86) && near_point(sc_phone_hand_tip(&hand, 62, rest, &pressed), 218.4, 539.72),
          "and settles back to rest over 24");
    sc_phone_hand_touch(&hand, SC_TOUCH_BEGAN, sc_point_make(50, 60), 50, rest);
    CHECK(near_point(sc_phone_hand_tip(&hand, 50, rest, &pressed), 169.2, 399.86) && near_point(sc_phone_hand_tip(&hand, 55, rest, &pressed), 50, 60),
          "a new touch sets off from where it was");
    sc_phone_frame frame = sc_phone_frame_make(390, 844);
    sc_fan_hands hands = sc_fan_hands_make(&frame, 0, 390, 844, sc_point_make(140, 248.5), true);
    CHECK(near_point(hands.tip, 195, 506.4) && hands.pressed && fabs(hands.unit - 30.8) < 1e-9, "the tip on the finger, the unit %g", hands.unit);
    CHECK(near_point(hands.over[SC_HANDS_OVER - 1].to, 195, 506.4), "the forefinger the last piece, its tip on the finger");
    CHECK(SC_HANDS_OVER == 8 && SC_HANDS_BEHIND == 2, "eight over and two behind");
    CHECK(hands.over[1].to.x > 390 && hands.over[1].to.y > 844 && hands.behind[0].to.x < 0 && hands.behind[0].to.y > 844, "both forearms leave the view");
    sc_limb limbs[SC_HANDS_BEHIND + SC_HANDS_OVER];
    int n = all_limbs(&hands, limbs);
    CHECK(attached(limbs, n, 390, 844), "nothing disembodied");
    sc_fan_hands resting = sc_fan_hands_make(&frame, 0, 390, 844, rest, false);
    CHECK(resting.tip.y > frame.centre.y + frame.screen_h / 2 + 15 && !resting.pressed, "at rest below the phone");
    n = all_limbs(&resting, limbs);
    CHECK(attached(limbs, n, 390, 844), "at rest, nothing disembodied");
    sc_fan_hands lower = sc_fan_hands_make(&frame, 100, 390, 844, rest, false);
    CHECK(fabs(lower.tip.y - resting.tip.y - 100) < 1e-9 && fabs(lower.behind[1].to.y - resting.behind[1].to.y - 100) < 1e-9, "the hands drop with the phone");
    // RideRig.fanHands written again from the Swift's lines, for a press, at rest and dropped.
    const struct {
        sc_point tip;
        double offset;
    } cases[3] = {{{140, 248.5}, 0}, {{218.4, 539.72}, 0}, {{30, 400}, 123.25}};
    for (int c = 0; c < 3; c++) {
        double w = 280, h = 497, ox = 195 - w / 2, oy = 506.4 - h / 2 + cases[c].offset, u = w * 0.11;
        double foot = (oy + h >= 844 ? oy + h : 844) + 0.35 * h, tx = ox + cases[c].tip.x, ty = oy + cases[c].tip.y, ex = ox + w * 1.3, ey = foot;
        double ax = tx - ex, ay = ty - ey, len = sqrt(ax * ax + ay * ay), dx = ax / len, dy = ay / len, nx = dy, ny = -dx;
        double kx = tx - dx * (3.2 * u), ky = ty - dy * (3.2 * u);
        double kmx = kx - nx * (0.78 * u) + dx * (0.05 * u), kmy = ky - ny * (0.78 * u) + dy * (0.05 * u);
        double krx = kx - nx * (1.5 * u) - dx * (0.12 * u), kry = ky - ny * (1.5 * u) - dy * (0.12 * u);
        double klx = kx - nx * (2.15 * u) - dx * (0.38 * u), kly = ky - ny * (2.15 * u) - dy * (0.38 * u);
        double wx = (kx + klx) / 2 - dx * (2.4 * u), wy = (ky + kly) / 2 - dy * (2.4 * u), edge = ox - 9;
        sc_limb want[10] = {
            {{ox - 0.12 * w, oy + 1.06 * h}, {ox - 0.45 * w, foot}, 1.0 * u, 1.45 * u},
            {{ox - 0.12 * w, oy + 1.06 * h}, {ox + 0.12 * w, oy + 0.78 * h}, 1.15 * u, 1.25 * u},
            {{edge - 0.1 * u, oy + 0.86 * h}, {edge + 0.35 * u, oy + 0.62 * h}, 0.55 * u, 0.43 * u},
            {{wx - dx * (0.3 * u), wy - dy * (0.3 * u)}, {ex, ey}, 1.0 * u, 1.45 * u},
            {{wx, wy}, {(kx + klx) / 2, (ky + kly) / 2}, 1.1 * u, 1.2 * u},
            {{wx + nx * (0.95 * u) + dx * (0.7 * u), wy + ny * (0.95 * u) + dy * (0.7 * u)}, {kx + nx * (0.62 * u) - dx * (0.85 * u), ky + ny * (0.62 * u) - dy * (0.85 * u)}, 0.55 * u,
             0.42 * u},
            {{klx, kly}, {klx + dx * (0.42 * u), kly + dy * (0.42 * u)}, 0.38 * u, 0.35 * u},
            {{krx, kry}, {krx + dx * (0.55 * u), kry + dy * (0.55 * u)}, 0.45 * u, 0.42 * u},
            {{kmx, kmy}, {kmx + dx * (0.7 * u), kmy + dy * (0.7 * u)}, 0.47 * u, 0.44 * u},
            {{kx, ky}, {tx, ty}, 0.5 * u, 0.42 * u},
        };
        sc_fan_hands got = sc_fan_hands_make(&frame, cases[c].offset, 390, 844, cases[c].tip, c == 0);
        sc_limb have[10];
        all_limbs(&got, have);
        bool same = got.tip.x == tx && got.tip.y == ty && got.pointing.x == dx && got.pointing.y == dy && got.unit == u && got.pressed == (c == 0);
        for (int i = 0; i < 10; i++) {
            same = same && have[i].from.x == want[i].from.x && have[i].from.y == want[i].from.y && have[i].to.x == want[i].to.x && have[i].to.y == want[i].to.y &&
                   have[i].from_radius == want[i].from_radius && have[i].to_radius == want[i].to_radius;
        }
        CHECK(same, "the hands, case %d, limb by limb", c);
    }
    // A lift lifts the finger where it last moved, not where the touch ends.
    sc_phone_hand_init(&hand);
    sc_phone_hand_touch(&hand, SC_TOUCH_BEGAN, sc_point_make(10, 20), 100, rest);
    sc_phone_hand_touch(&hand, SC_TOUCH_MOVED, sc_point_make(30, 40), 102, rest);
    sc_phone_hand_touch(&hand, SC_TOUCH_ENDED, sc_point_make(90, 90), 104, rest);
    CHECK(near_point(sc_phone_hand_tip(&hand, 110, rest, &pressed), 30, 40) && !pressed, "lifted where it last moved");
    sc_phone_hand_touch(&hand, SC_TOUCH_MOVED, sc_point_make(70, 70), 111, rest);
    CHECK(near_point(sc_phone_hand_tip(&hand, 112, rest, &pressed), 30, 40) && hand.finger.x == 30, "a move while lifted changes nothing");
    sc_phone_frame pad = sc_phone_frame_make(1024, 1366);
    sc_fan_hands big = sc_fan_hands_make(&pad, 0, 1024, 1366, sc_point_make(10, 10), true);
    n = all_limbs(&big, limbs);
    CHECK(fabs(big.unit - 33) < 1e-9 && attached(limbs, n, 1024, 1366), "on a pad, the unit 33 and nothing disembodied");
}

// MARK: Through a visit

/// RevisionThreeReleaseTests.theWorkedControlReadsTheSameWithEitherPackage, its phone: halfway down at 4419 after Done at
/// 4414, the hands still joined at the wrist to arms that leave the view; hidden at 4423, below the view. And
/// InterludeOverlay through the visit: no phone before it, the phone below the view until it rises at the end of the
/// turn, taking touches only while he browses with it up.
static void the_phone_through_a_visit(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    sc_phone_overlay o;
    ticks(&s, 3905);
    sc_phone_overlay_make(&s, &o);
    CHECK(!o.shown && !o.hands_shown && !o.accepts_input && o.down == 1, "no phone before the visit");
    bool below = true, rising = true;
    for (int t = 3906; t <= 3994; t++) {
        ticks(&s, 1);
        sc_phone_overlay_make(&s, &o);
        if (t <= 3985) {
            below = below && o.shown && o.number == 1 && o.down == 1 && !o.hands_shown && o.body.y > 844 && !o.accepts_input;
        } else {
            rising = rising && o.shown && o.down > 0 && o.down < 1 && o.hands_shown && !o.accepts_input;
        }
    }
    CHECK(below, "the phone below the view as the view turns in");
    CHECK(rising, "rising at the end of the turn, the hands with it");
    ticks(&s, 1);
    sc_phone_overlay_make(&s, &o);
    CHECK(o.shown && o.down == 0 && o.offset == 0 && o.accepts_input && o.hands_shown, "up and taking touches as he browses, at 3995");
    // The body 18 by 30 points round the screen; Done at its top right in the 44-point bar.
    CHECK(o.body.w == o.screen.w + 18 && o.body.h == o.screen.h + 30 && o.body.x == o.screen.x - 9 && o.body.y == o.screen.y - 15, "the body round the screen");
    CHECK(o.screen.x == 55 && fabs(o.screen.y - 257.9) < 1e-9 && o.screen.w == 280 && fabs(o.screen.h - 497) < 1e-9, "the screen where the frame puts it");
    CHECK(o.done.x + o.done.w == o.screen.x + o.screen.w - 12 && o.done.y == o.screen.y + 6 && o.done.w == 72 && o.done.h == 32, "Done at the screen's top right");
    ticks(&s, 4414 - s.snapshot.tick);
    sc_session_done(&s);
    sc_phone_frame frame = sc_phone_frame_make(390, 844);
    while (s.snapshot.tick < 4423) {
        ticks(&s, 1);
        sc_phone_overlay_make(&s, &o);
        if (s.snapshot.tick == 4415) {
            CHECK(!o.accepts_input && o.shown, "no touches once Done is given");
        }
        if (s.snapshot.tick == 4419) {
            double down = -1;
            CHECK(sc_ride_phone_down(&s.snapshot, &p, &down) && fabs(down - 0.5) < 1e-9, "halfway at %g", down);
            double offset = down * (844 - frame.top + 40);
            bool pressed;
            sc_point tip = sc_phone_hand_tip(&s.phone_hand, s.snapshot.tick, sc_hand_rest(frame.screen_w, frame.screen_h), &pressed);
            sc_fan_hands hands = sc_fan_hands_make(&frame, offset, 390, 844, tip, pressed);
            sc_limb limbs[SC_HANDS_BEHIND + SC_HANDS_OVER];
            int n = all_limbs(&hands, limbs);
            CHECK(attached(limbs, n, 390, 844), "the wrist in contact");
            CHECK(o.offset == offset && o.hands_shown && same_hands(&o.hands, &hands), "InterludeOverlay's hands are those");
        }
    }
    double down = -1;
    CHECK(sc_ride_phone_down(&s.snapshot, &p, &down) && down == 1 && frame.top + down * (844 - frame.top + 40) > 844, "hidden at 4423: below the view");
    sc_phone_overlay_make(&s, &o);
    CHECK(o.shown && !o.hands_shown && o.body.y > 844, "the phone below the view and no hands");
    while (s.snapshot.ride.interlude.has_on) {
        ticks(&s, 1);
    }
    sc_phone_overlay_make(&s, &o);
    CHECK(!o.shown && s.snapshot.tick == 4565, "no phone once the visit ends (%d)", s.snapshot.tick);
    sc_session_free(&s);
}

/// StadiumSession.phoneTouch and phoneHand: touches on the screen move his finger without entering any input; the finger
/// starts again at rest when the visit ends and when the next begins, and in a new game.
static void the_finger_follows_touches_and_starts_again(void) {
    sc_session s, plain;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    sc_session_init(&plain, &p);
    ticks(&s, 3995);
    ticks(&plain, 3995);
    sc_phone_frame frame = sc_phone_frame_make(390, 844);
    sc_point rest = sc_hand_rest(frame.screen_w, frame.screen_h);
    sc_session_phone_touch(&s, SC_TOUCH_BEGAN, 100, 200);
    CHECK(s.phone_hand.state == SC_HAND_DOWN && s.phone_hand.since == 3995 && same_point(s.phone_hand.at, rest), "a touch at 3995 sets off from rest");
    ticks(&s, 5);
    ticks(&plain, 5);
    sc_phone_overlay o;
    sc_phone_overlay_make(&s, &o);
    CHECK(near_point(o.hands.tip, o.screen.x + 100, o.screen.y + 200) && o.hands.pressed, "the tip on the touch five ticks on, pressing");
    sc_session_phone_touch(&s, SC_TOUCH_MOVED, 110, 260);
    sc_session_phone_touch(&s, SC_TOUCH_ENDED, 110, 260);
    CHECK(s.phone_hand.state == SC_HAND_LIFTED && s.phone_hand.at.x == 110 && s.phone_hand.at.y == 260, "lifted where it moved to");
    ticks(&s, 400);
    ticks(&plain, 400);
    bool same = s.input_count == plain.input_count;
    for (int i = 0; same && i < s.input_count; i++) {
        const sc_input *a = &s.inputs[i], *b = &plain.inputs[i];
        same = a->finger.phase == b->finger.phase && a->finger.x == b->finger.x && a->finger.y == b->finger.y && a->repeat == b->repeat && a->parked == b->parked &&
               a->done == b->done && a->frame_count == b->frame_count;
    }
    CHECK(same && s.game.digest.value == plain.game.digest.value, "no input and the same game");
    sc_session_phone_touch(&s, SC_TOUCH_BEGAN, 50, 50);
    sc_session_done(&s);
    while (s.snapshot.ride.interlude.has_on) {
        ticks(&s, 1);
    }
    CHECK(s.phone_hand.state == SC_HAND_RESTING, "at rest once the visit ends");
    sc_session_phone_touch(&s, SC_TOUCH_BEGAN, 20, 30);
    sc_session_play_again(&s, 7);
    CHECK(s.phone_hand.state == SC_HAND_RESTING && s.snapshot.tick <= 1, "and in a new game");
    sc_session_free(&s);
    sc_session_free(&plain);
}

/// The phone's touches: the screen's moves his finger and is not the ride's; the bezel's is the phone's and moves
/// nothing; a tap on Done gives Done, a press on it lifted elsewhere does not; nothing while the phone moves.
static void the_phone_takes_its_touches(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    ticks(&s, 3990);
    sc_phone_touches t;
    memset(&t, 0, sizeof t);
    sc_phone_overlay o;
    sc_phone_overlay_make(&s, &o);
    CHECK(!sc_phone_touch_began(&t, &s, 1, o.screen.x + 100, o.screen.y + 100) && t.count == 0, "rising, the phone takes no touch");
    ticks(&s, 5);
    sc_phone_overlay_make(&s, &o);
    CHECK(!sc_phone_touch_began(&t, &s, 1, 5, 5) && t.count == 0, "a touch off the phone is the ride's");
    CHECK(sc_phone_touch_began(&t, &s, 2, o.body.x + 3, o.body.y + o.body.h / 2) && s.phone_hand.state == SC_HAND_RESTING && !t.has_tracked, "the bezel's is the phone's");
    CHECK(sc_phone_touch_began(&t, &s, 3, o.screen.x + 100, o.screen.y + 300) && t.has_tracked && t.tracked == 3 && s.phone_hand.state == SC_HAND_DOWN,
          "the screen's moves his finger");
    CHECK(s.phone_hand.finger.x == 100 && s.phone_hand.finger.y == 300, "in the screen's points");
    CHECK(sc_phone_touch_began(&t, &s, 4, o.screen.x + 30, o.screen.y + 30) && t.tracked == 3 && s.phone_hand.finger.x == 100, "a second touch the screen does not follow");
    CHECK(sc_phone_touch_moved(&t, &s, 3, o.screen.x + 120, o.screen.y + 250) && s.phone_hand.finger.x == 120 && s.phone_hand.finger.y == 250, "a move follows");
    CHECK(sc_phone_touch_moved(&t, &s, 4, o.screen.x + 10, o.screen.y + 10) && s.phone_hand.finger.x == 120, "the second's moves do not");
    CHECK(!sc_phone_touch_moved(&t, &s, 9, 1, 1) && !sc_phone_touch_ended(&t, &s, 9, 1, 1), "a touch it never took is not its");
    CHECK(sc_phone_touch_ended(&t, &s, 3, o.screen.x + 120, o.screen.y + 250) && s.phone_hand.state == SC_HAND_LIFTED && !t.has_tracked, "a lift");
    sc_phone_touch_ended(&t, &s, 2, 0, 0);
    sc_phone_touch_ended(&t, &s, 4, 0, 0);
    CHECK(t.count == 0, "every touch lifted");
    double dx = o.done.x + o.done.w / 2, dy = o.done.y + o.done.h / 2;
    sc_phone_touch_began(&t, &s, 5, dx, dy);
    CHECK(t.on_done && sc_phone_touch_ended(&t, &s, 5, o.screen.x + 100, o.screen.y + 300) && !s.pending_done, "a press on Done lifted off it is no Done");
    sc_phone_touch_began(&t, &s, 6, dx, dy);
    CHECK(sc_phone_touch_ended(&t, &s, 6, dx + 10, dy) && s.pending_done, "a tap on Done gives Done");
    ticks(&s, 1);
    CHECK(s.snapshot.ride.interlude.has_on && !sc_interlude_is_browsing(&s.snapshot.ride.interlude.on), "and the visit moves on");
    CHECK(!sc_phone_touch_began(&t, &s, 7, dx, dy), "after which the phone takes no touch");
    sc_session_free(&s);
}

static void pitcher_at(sc_session *s, int hand, int tick, bool legacy) {
    sc_stadium_parameters p = stadium();
    if (!legacy) {
        sc_session_base(390, 844, p.seed, &p);
    }
    sc_session_init(s, &p);
    sc_input *inputs = sc_script_pitcher_inputs(hand, &p, 4000);
    for (int t = s->snapshot.tick + 1; t <= tick; t++) {
        sc_session_advance_with(s, &inputs[t]);
    }
    sc_inputs_free(inputs, 4000);
}

/// Project a point halfway down the board, a fraction u across it, through the current ride camera.
static sc_point board_point(const sc_session *s, float u) {
    sc_v3f corners[4];
    sc_camera_jumbotron_corners(&s->parameters, corners);
    sc_v3f at = {corners[0].x + u * (corners[1].x - corners[0].x), (corners[0].y + corners[3].y) / 2,
                 corners[0].z + u * (corners[1].z - corners[0].z)};
    sc_pinhole camera = sc_session_camera(s);
    float x = -1, y = -1;
    CHECK(sc_pinhole_project(&camera, at, s->view_w, s->view_h, &x, &y), "project the board for the tap");
    return sc_point_make(x, y);
}

static void the_rule_page_matches_the_throw(void) {
    static const struct {
        int outcome, how, who;
        const char *title, *reference, *play;
    } cases[] = {
        {SC_OUTCOME_UNOCCUPIED_BASE, SC_RELEASE_THROWN, SC_CATCHER_AT_BASE, "Unoccupied base", "6.02(a)(4)", "no runner"},
        {SC_OUTCOME_ILLEGAL_PITCH, SC_RELEASE_THROWN, SC_CATCHER_AT_PLATE, "Illegal pitch", "6.02(a)(5), 6.02(a)(7)", "home plate"},
        {SC_OUTCOME_NO_BALL, SC_RELEASE_HELD, SC_CATCHER_NOBODY, "No ball on the rubber", "6.02(a)(8), 6.02(a)(9)", "held the ball"},
        {SC_OUTCOME_NO_BALL, SC_RELEASE_THROWN, SC_CATCHER_FAN, "No ball on the rubber", "6.02(a)(8), 6.02(a)(9)", "fan caught"},
        {SC_OUTCOME_NO_BALL, SC_RELEASE_THROWN, SC_CATCHER_NOBODY, "No ball on the rubber", "6.02(a)(8), 6.02(a)(9)", "Nobody fielded"},
        {SC_OUTCOME_DROPPED, SC_RELEASE_DROPPED, SC_CATCHER_NOBODY, "Dropped ball", "6.02(a)(11)", "lost the ball"},
    };
    sc_session s = {0};
    s.snapshot.ride.has_last_throw = true;
    sc_throw_status *play = &s.snapshot.ride.last_throw;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        play->outcome = cases[i].outcome;
        play->how = cases[i].how;
        play->who = cases[i].who;
        sc_rule_page page = sc_rule_page_make(&s);
        CHECK(page.title && !strcmp(page.title, cases[i].title) && page.reference && !strcmp(page.reference, cases[i].reference) &&
                  page.text[0] && strstr(page.text[0], cases[i].play) && page.text[1] && page.text[2] && page.height > page.top[2],
              "%s explains the play and cites %s (%s)", cases[i].title, cases[i].reference, cases[i].play);
    }
    play->outcome = SC_OUTCOME_PICKOFF;
    sc_rule_page none = sc_rule_page_make(&s);
    CHECK(!none.title && !none.reference && none.height == 0, "a pickoff has no balk page");
}

static void the_split_delays_the_next_request(void) {
    // The plate call starts in the zone. The wild pitch lands after the cart leaves it.
    for (int scenario = 0; scenario < 3; scenario++) {
        bool wild = scenario == 1, parked = scenario == 2;
        sc_stadium_parameters p;
        sc_session_base(390, 844, 20261101, &p);
        int call = wild ? 3632 : 3339;
        int end = call + SC_BALK_DISPLAY_TICKS;
        p.ride.alarm.first_lo = p.ride.alarm.first_hi = wild ? call : call + 60;
        sc_session s;
        sc_session_init(&s, &p);
        sc_input *inputs = sc_script_pitcher_inputs(wild ? SC_PITCH_WILD : SC_PITCH_PLATE, &p, end + 1);
        bool protected = true;
        for (int t = 1; t <= end; t++) {
            if (parked && t == call + 1) {
                inputs[t].repeat = SC_REPEAT_PITCHER;
                inputs[t].parked = 1;
            }
            sc_session_advance_with(&s, &inputs[t]);
            if (t == call) {
                CHECK(s.snapshot.ride.cannon_quiet == !wild && s.snapshot.ride.last_throw_tick == t, "ruling starts at %d", call);
            }
            if (t >= call && t < end) {
                protected &= sc_rule_fan(&s) >= 0 && s.snapshot.ride.next_alarm == end &&
                             !s.snapshot.ride.has_incident && !s.snapshot.ride.interlude.has_on && s.snapshot.ride.tally.alarms == 0;
            }
        }
        CHECK(protected, "a full three seconds with the question fan and no cannon activity from %d", call);
        CHECK(!sc_ride_balk_call(&s.snapshot, &p), "the call clears at %d", end);
        if (parked) {
            ticks(&s, 300);
            CHECK(s.snapshot.ride.cannon_quiet && !s.snapshot.ride.has_incident && s.snapshot.ride.tally.alarms == 0,
                  "the end of a ruling cannot start a request while still parked at Balk");
            sc_session_set_repeat(&s, SC_REPEAT_CANNON);
            sc_session_advance(&s);
        }
        CHECK(sc_ride_live(&s.snapshot) && s.snapshot.ride.incident.beep == s.snapshot.tick && s.snapshot.ride.tally.alarms == 1,
              "the delayed request starts once when both the zone and the ruling clear at %d", s.snapshot.tick);
        sc_inputs_free(inputs, end + 1);
        sc_session_free(&s);
    }
}

static void a_balk_rule_is_a_visit_without_a_shot(void) {
    sc_session s;
    pitcher_at(&s, SC_PITCH_PLATE, 3345, true);
    sc_point reel = board_point(&s, 0.25f);
    CHECK(sc_ride_balk_call(&s.snapshot, &s.parameters) && sc_ride_crew_doll(&s.snapshot) && sc_rule_fan(&s) < 0 && !sc_rule_hit(&s, reel.x, reel.y),
          "older recordings retain the reel beside the balk");
    sc_session_free(&s);

    pitcher_at(&s, SC_PITCH_PLATE, 3345, false);
    sc_session_view_resized(&s, 280, 900, 7);
    sc_pinhole camera = sc_session_camera(&s);
    sc_v3f corners[4];
    sc_camera_jumbotron_corners(&s.parameters, corners);
    for (int k = 0; k < 4; k++) {
        float x, y;
        CHECK(sc_pinhole_project(&camera, corners[k], s.view_w, s.view_h, &x, &y) && x >= 0 && y >= 0 && x < s.view_w && y < s.view_h,
              "corner %d of the split is visible after resizing to a narrower window", k);
    }
    sc_point question = board_point(&s, 0.25f);
    CHECK(s.snapshot.ride.cannon_quiet && !sc_ride_crew_doll(&s.snapshot) && sc_rule_hit(&s, question.x, question.y) &&
              sc_rule_open(&s), "the same pitch in a new game offers the rule immediately");
    CHECK(s.reader.active && s.snapshot.ride.last_throw.outcome == SC_OUTCOME_ILLEGAL_PITCH, "the balk visit is independent of the cannon");
    sc_session_free(&s);

    pitcher_at(&s, SC_PITCH_WILD, 3760, false);
    int fan = sc_rule_fan(&s), inputs = s.input_count, tick = s.game.tick, points = s.game.tally.points;
    sc_digest digest = s.game.digest;
    CHECK(s.snapshot.ride.last_throw.outcome == SC_OUTCOME_NO_BALL && fan >= 0 && fan < s.snapshot.crowd_count, "the wild throw offers a question fan");
    sc_point left = board_point(&s, 0.25f), right = board_point(&s, 0.75f);
    sc_phone_touches t = {0};
    CHECK(!sc_rule_hit(&s, right.x, right.y) && !sc_phone_touch_began(&t, &s, 1, right.x, right.y), "the pitcher half does not open the rule");
    CHECK(sc_rule_hit(&s, left.x, left.y) && sc_phone_touch_began(&t, &s, 2, left.x, left.y), "the question half opens the rule");
    sc_phone_touch_ended(&t, &s, 2, left.x, left.y);
    CHECK(s.reader.active && s.snapshot.ride.interlude.has_on && s.snapshot.ride.interlude.on.fan == fan, "the camera visits the fan from the board");
    ticks(&s, s.parameters.ride.interlude.turn_ticks + s.parameters.ride.alarm.result_shown);
    sc_phone_overlay o;
    sc_phone_overlay_make(&s, &o);
    CHECK(o.shown && o.accepts_input && s.reader.scroll == 0 && !sc_session_accepts_stroke(&s), "the rule stays open past the normal call timer");
    double x = o.screen.x + o.screen.w / 2, y = o.screen.y + o.screen.h / 2;
    CHECK(sc_phone_touch_began(&t, &s, 3, x, y) && sc_phone_touch_moved(&t, &s, 3, x, y - 60) && s.reader.scroll > 0, "drag up to read more");
    double down = s.reader.scroll;
    CHECK(sc_phone_touch_moved(&t, &s, 3, x, y - 30) && s.reader.scroll < down, "drag down to read earlier lines");
    sc_phone_touch_ended(&t, &s, 3, x, y - 30);
    double end = sc_rule_scroll_limit(&s);
    sc_rule_scroll(&s, end + 100);
    CHECK(end > 0 && s.reader.scroll == end, "wheel scrolling stops at the foot of the rule");
    sc_rule_scroll(&s, -end - 100);
    CHECK(s.reader.scroll == 0, "wheel scrolling stops at the top");

    x = o.done.x + o.done.w / 2;
    y = o.done.y + o.done.h / 2;
    CHECK(sc_phone_touch_began(&t, &s, 4, x, y) && sc_phone_touch_ended(&t, &s, 4, x, y), "tap Done");
    for (int i = 0; s.reader.active && i < 300; i++) {
        sc_session_advance(&s);
    }
    CHECK(!s.reader.active && !s.snapshot.ride.interlude.has_on && sc_session_accepts_stroke(&s), "the ride accepts input again");
    CHECK(s.snapshot.tick == 3760 && s.game.tick == tick && s.input_count == inputs && s.queue_count == 0 && !s.pending_done,
          "no game tick, recorded touch or pending Done from reading");
    CHECK(s.game.digest.value == digest.value && s.game.tally.points == points && sc_rule_fan(&s) == fan, "the same call and score await the player");
    sc_session_advance(&s);
    bool fired = false;
    for (int i = 0; i < s.snapshot.ride.event_count; i++) {
        fired = fired || s.snapshot.ride.events[i].kind == SC_EVENT_FIRED;
    }
    CHECK(!fired && s.snapshot.tick == 3761 && s.input_count == inputs + 1 && !s.inputs[inputs].done, "play resumes without a departure hot dog");

    CHECK(sc_rule_open(&s), "the current rule can be reopened");
    s.reader.reduced_motion = true;
    sc_session_advance(&s);
    sc_phone_overlay_make(&s, &o);
    CHECK(o.accepts_input && s.reader.scroll == 0, "reduced motion opens at the top in one step");
    sc_session_view_resized(&s, 844, 390, 7);
    double landscape = sc_rule_scroll_limit(&s);
    sc_rule_scroll(&s, landscape + 100);
    CHECK(landscape > end && s.reader.scroll == landscape, "the shorter screen scrolls to the same last line");
    sc_session_view_resized(&s, 390, 844, 7);
    CHECK(s.reader.scroll == end, "rotating back clamps the scroll to the portrait limit");
    sc_session_done(&s);
    sc_session_advance(&s);
    CHECK(!s.reader.active && !s.snapshot.ride.interlude.has_on && s.snapshot.tick == 3761, "reduced motion returns in one step without advancing play");
    sc_session_free(&s);
}

void test_phone_geometry(void) {
    the_phone_is_directly_ahead_of_his_eyes();
    the_fans_finger_follows_yours();
    the_phone_through_a_visit();
    the_finger_follows_touches_and_starts_again();
    the_phone_takes_its_touches();
    the_rule_page_matches_the_throw();
    the_split_delays_the_next_request();
    a_balk_rule_is_a_visit_without_a_shot();
}

// MARK: The canvas

static sc_rgba pixel(const sc_canvas *c, int x, int y) {
    const float *p = &c->pixels[((size_t)y * (size_t)c->w + (size_t)x) * 4];
    return sc_rgba_make(p[0], p[1], p[2], p[3]);
}

static bool near_rgba(sc_rgba q, float r, float g, float b, float a, float tolerance) {
    return fabsf(q.r - r) <= tolerance && fabsf(q.g - g) <= tolerance && fabsf(q.b - b) <= tolerance && fabsf(q.a - a) <= tolerance;
}

static double alpha_sum(const sc_canvas *c) {
    double sum = 0;
    for (int i = 0; i < c->w * c->h; i++) {
        sum += c->pixels[i * 4 + 3];
    }
    return sum;
}

static void the_canvas_layers_blur_and_images(void) {
    sc_canvas c, layer;
    sc_canvas_init(&c, 64, 48);
    sc_canvas_init(&layer, 64, 48);
    // A layer under an opacity: its premultiplied pixels times the opacity, source-over.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 1, 0.2f));
    sc_canvas_clear(&layer, sc_rgba_make(1, 0.5f, 0, 0.5f));
    sc_canvas_block all = {0, 0, 64, 48}, part = {10, 5, 20, 15};
    sc_canvas_composite(&c, &layer, 0.36f, part);
    float a = 0.5f * 0.36f, keep = 1 - a;
    CHECK(near_rgba(pixel(&c, 12, 7), 0.5f * 0.36f, 0.25f * 0.36f, 0.2f * keep, a + 0.2f * keep, 1e-6f) && near_rgba(pixel(&c, 30, 30), 0, 0, 0.2f, 0.2f, 0),
          "a layer at 0.36, within its block");
    sc_canvas_clear_block(&layer, part);
    CHECK(pixel(&layer, 12, 7).a == 0 && pixel(&layer, 30, 30).a == 0.5f, "a block cleared, and only it");
    // The blur: SVG's boxes keep what they spread, symmetrically.
    const float sigmas[3] = {5, 4, 2.5f};
    for (int k = 0; k < 3; k++) {
        sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
        c.pixels[(24 * 64 + 32) * 4 + 3] = 1;
        sc_canvas_blur(&c, sigmas[k], all);
        int d = (int)floorf(sigmas[k] * 3 * sqrtf(2 * 3.14159265f) / 4 + 0.5f);
        int reach = d % 2 ? 3 * (d - 1) / 2 : 3 * d / 2;
        bool symmetric = true, inside = true;
        for (int y = 0; y < 48; y++) {
            for (int x = 0; x < 64; x++) {
                float v = pixel(&c, x, y).a;
                symmetric = symmetric && fabsf(v - pixel(&c, 64 - x < 64 ? 64 - x : 0, y).a) < 1e-6f;
                inside = inside && (fabsf(v) < 1e-6f || (abs(x - 32) <= reach && abs(y - 24) <= reach));
            }
        }
        CHECK(fabs(alpha_sum(&c) - 1) < 1e-4 && inside, "sigma %g: a box of %d, nothing lost, nothing beyond %d", sigmas[k], d, reach);
        CHECK(symmetric && pixel(&c, 32, 24).a > pixel(&c, 33, 24).a && pixel(&c, 33, 24).a > pixel(&c, 34, 24).a, "sigma %g: symmetric, falling away", sigmas[k]);
    }
    CHECK((int)floorf(5 * 3 * sqrtf(2 * 3.14159265f) / 4 + 0.5f) == 9 && (int)floorf(4 * 3 * sqrtf(2 * 3.14159265f) / 4 + 0.5f) == 8,
          "the shadow's sigma of 5 a box of 9; 4, an even box of 8");
    // The kernel, written again: three boxes of 9 for sigma 5; for sigma 4, boxes of 8 either side of the pixel and one
    // of 9 on it. A point blurs into the kernel's outer product.
    const struct {
        float sigma;
        int boxes[3][2];
    } kernels[2] = {{5, {{-4, 4}, {-4, 4}, {-4, 4}}}, {4, {{-4, 3}, {-3, 4}, {-4, 4}}}};
    for (int k = 0; k < 2; k++) {
        double line[64] = {0}, next[64];
        line[32] = 1;
        for (int b = 0; b < 3; b++) {
            int lo = kernels[k].boxes[b][0], hi = kernels[k].boxes[b][1];
            for (int i = 0; i < 64; i++) {
                double sum = 0;
                for (int j = i + lo; j <= i + hi; j++) {
                    sum += j >= 0 && j < 64 ? line[j] : 0;
                }
                next[i] = sum / (hi - lo + 1);
            }
            memcpy(line, next, sizeof line);
        }
        sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
        c.pixels[(24 * 64 + 32) * 4 + 3] = 1;
        sc_canvas_blur(&c, kernels[k].sigma, all);
        bool kernel = true;
        for (int y = 0; y < 48; y++) {
            for (int x = 0; x < 64; x++) {
                kernel = kernel && fabs((double)pixel(&c, x, y).a - line[x] * line[y + 8]) < 1e-6;
            }
        }
        CHECK(kernel, "sigma %g: the boxes' kernel, each way", kernels[k].sigma);
    }
    // Images by area: a 4 by 4 image into 2 by 2 pixels averages each 2 by 2 square.
    unsigned char image[4 * 4 * 4];
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            unsigned char *q = &image[(y * 4 + x) * 4];
            q[0] = (unsigned char)(x * 60), q[1] = (unsigned char)(y * 60), q[2] = (unsigned char)((x + y) * 30), q[3] = 255;
        }
    }
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_canvas_image(&c, image, 4, 4, 10, 10, 2, 2);
    bool averages = true;
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 2; x++) {
            float r = 0, g = 0, b = 0;
            for (int j = 0; j < 2; j++) {
                for (int i = 0; i < 2; i++) {
                    const unsigned char *q = &image[((2 * y + j) * 4 + 2 * x + i) * 4];
                    r += (float)q[0] / 255 / 4, g += (float)q[1] / 255 / 4, b += (float)q[2] / 255 / 4;
                }
            }
            averages = averages && near_rgba(pixel(&c, 10 + x, 10 + y), r, g, b, 1, 1e-5f);
        }
    }
    CHECK(averages && pixel(&c, 12, 10).a == 0 && pixel(&c, 9, 10).a == 0, "each pixel the average of the image under it");
    // A see-through pixel stays see-through: its colour weighed by its opacity.
    unsigned char clear_red[4] = {255, 0, 0, 128};
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_canvas_image(&c, clear_red, 1, 1, 5, 5, 1, 1);
    CHECK(near_rgba(pixel(&c, 5, 5), 128.0f / 255, 0, 0, 128.0f / 255, 1e-6f), "premultiplied by its opacity");
    // Half a pixel in from each side: the edges' pixels half covered, as a fill's are.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_canvas_image(&c, image, 4, 4, 20.5f, 20.25f, 3, 3);
    CHECK(fabsf(pixel(&c, 20, 22).a - 0.5f) < 1e-5f && fabsf(pixel(&c, 21, 20).a - 0.75f) < 1e-5f && fabsf(pixel(&c, 21, 22).a - 1) < 1e-5f &&
              fabsf(pixel(&c, 23, 23).a - 0.5f * 0.25f) < 1e-5f,
          "antialiased edges: %g, %g, %g, %g", pixel(&c, 20, 22).a, pixel(&c, 21, 20).a, pixel(&c, 21, 22).a, pixel(&c, 23, 23).a);
    // A rounded rectangle: its area the rectangle's less the corners' (4 - pi) r squared, inside its rectangle.
    sc_v2f outline[1024];
    int n = sc_canvas_rounded_rect(5, 7, 40, 30, 8, outline, 1024);
    double area = 0;
    bool within = true;
    for (int i = 0; i < n; i++) {
        sc_v2f u = outline[i], v = outline[(i + 1) % n];
        area += (double)u.x * v.y - (double)v.x * u.y;
        within = within && u.x >= 5 - 1e-4f && u.x <= 45 + 1e-4f && u.y >= 7 - 1e-4f && u.y <= 37 + 1e-4f;
    }
    area = fabs(area) / 2;
    // Each corner seven chords of its quarter circle.
    double corners = 64 - 7 * 32 * sin(M_PI / 14);
    CHECK(within && fabs(area - (1200 - 4 * corners)) < 1e-3 && fabs(area - (1200 - (4 - M_PI) * 64)) < 2 && n == 4 * 8, "a rounded rectangle of %d points, %g in area", n,
          area);
    CHECK(sc_canvas_rounded_rect(0, 0, 20, 10, 30, outline, 1024) > 0 && fabsf(outline[0].y - 0) < 1e-6f, "a radius past half the side is half the side");
    // The block's bytes are the canvas's.
    sc_canvas_clear(&c, sc_rgba_make(0.2f, 0.4f, 0.6f, 0.5f));
    unsigned char whole[64 * 48 * 4], block[10 * 10 * 4];
    sc_canvas_bytes(&c, true, whole);
    sc_canvas_block b = {3, 4, 13, 14};
    sc_canvas_block_bytes(&c, b, true, block);
    bool bytes = true;
    for (int y = 0; y < 10; y++) {
        bytes = bytes && memcmp(&block[y * 10 * 4], &whole[((4 + y) * 64 + 3) * 4], 10 * 4) == 0;
    }
    CHECK(bytes, "a block's bytes");
    sc_canvas_free(&c);
    sc_canvas_free(&layer);
}

// MARK: The phone painted

/// A picture of four quadrants: red, green, blue and white.
static unsigned char *quadrants(int size) {
    unsigned char *q = malloc((size_t)size * (size_t)size * 4);
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            int k = (y < size / 2 ? 0 : 2) + (x < size / 2 ? 0 : 1);
            const unsigned char colours[4][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}};
            unsigned char *p = &q[((size_t)y * (size_t)size + (size_t)x) * 4];
            p[0] = colours[k][0], p[1] = colours[k][1], p[2] = colours[k][2], p[3] = 255;
        }
    }
    return q;
}

static void the_phone_painted(void) {
    sc_session s;
    sc_stadium_parameters p = stadium();
    sc_session_init(&s, &p);
    ticks(&s, 4030);
    sc_session_phone_touch(&s, SC_TOUCH_BEGAN, 120, 200);
    ticks(&s, 6);
    sc_phone_overlay o;
    sc_phone_overlay_make(&s, &o);
    CHECK(o.accepts_input && o.hands.pressed, "browsing, his finger pressing");
    sc_canvas c, layer;
    sc_canvas_init(&c, 390, 844);
    sc_canvas_init(&layer, 390, 844);
    unsigned char *picture = quadrants(64);
    sc_phone_picture pic = {picture, 64, 64};
    sc_canvas_block drawn = sc_phone_overlay_draw(&c, &layer, &o, &pic, 1);
    bool clear = true;
    for (int i = 0; i < layer.w * layer.h * 4; i++) {
        clear = clear && layer.pixels[i] == 0;
    }
    CHECK(clear, "the scratch layer left clear");
    CHECK(drawn.x0 == 0 && drawn.x1 == 390 && drawn.y0 < (int)o.body.y && drawn.y1 == 844, "the block it drew in: %d %d %d %d", drawn.x0, drawn.y0, drawn.x1, drawn.y1);
    // The phone alone: the picture fitted to the screen's width, centred, 280 points square and 108.5 down.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_phone_draw(&c, &layer, &o, &pic, 1);
    double top = o.screen.y + (o.screen.h - o.screen.w) / 2;
    struct {
        double x, y;
        float r, g, b;
    } spots[4] = {{o.screen.x + 70, top + 70, 1, 0, 0}, {o.screen.x + 210, top + 70, 0, 1, 0}, {o.screen.x + 70, top + 210, 0, 0, 1}, {o.screen.x + 210, top + 210, 1, 1, 1}};
    for (int k = 0; k < 4; k++) {
        CHECK(near_rgba(pixel(&c, (int)spots[k].x, (int)spots[k].y), spots[k].r, spots[k].g, spots[k].b, 1, 1e-5f), "the picture's quadrant %d", k);
    }
    CHECK(near_rgba(pixel(&c, (int)o.screen.x + 30, (int)top - 20), 0, 0, 0, 1, 0) && near_rgba(pixel(&c, (int)o.screen.x + 30, (int)(top + 290)), 0, 0, 0, 1, 0),
          "black above it and below it");
    // The whole overlay over a black screen, for the hands.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_phone_overlay_draw(&c, &layer, &o, NULL, 1);
    // The bezel: Color(white: 0.06), opaque; the screen's corner rounded at 20, the body's at 30.
    CHECK(near_rgba(pixel(&c, (int)o.body.x + 4, (int)(o.body.y + 0.3 * o.body.h)), 0.06f, 0.06f, 0.06f, 1, 1e-6f), "the bezel at 0.06");
    CHECK(near_rgba(pixel(&c, (int)o.screen.x + 1, (int)o.screen.y + 1), 0.06f, 0.06f, 0.06f, 1, 1e-6f) &&
              near_rgba(pixel(&c, (int)o.screen.x + 8, (int)o.screen.y + 8), 0, 0, 0, 1, 0),
          "the screen's corner rounded");
    sc_rgba corner = pixel(&c, (int)o.body.x + 1, (int)o.body.y + 1);
    CHECK(corner.a < 0.5f, "the body's corner rounded (%g), its shadow under it", corner.a);
    // Done: system blue, lettered in white.
    CHECK(near_rgba(pixel(&c, (int)o.done.x + 9, (int)(o.done.y + o.done.h / 2)), 0, 0.478f, 1, 1, 1e-6f), "Done in system blue");
    int white = 0, letters_x0 = 9999, letters_x1 = -1;
    for (int y = (int)o.done.y; y < (int)(o.done.y + o.done.h); y++) {
        for (int x = (int)o.done.x; x < (int)(o.done.x + o.done.w); x++) {
            sc_rgba q = pixel(&c, x, y);
            if (q.r > 0.9f && q.g > 0.9f && q.b > 0.9f) {
                white++;
                letters_x0 = x < letters_x0 ? x : letters_x0, letters_x1 = x > letters_x1 ? x : letters_x1;
            }
        }
    }
    double width = sc_board_text_width("DONE", SC_PHONE_DONE_FONT), mid_x = o.done.x + o.done.w / 2;
    CHECK(white > 40 && fabs((letters_x0 + letters_x1 + 1) / 2.0 - mid_x) <= 1.5 && letters_x1 + 1 - letters_x0 <= width + 1, "lettered in white, centred (%d pixels, %d to %d)",
          white, letters_x0, letters_x1);
    // The shadow: dark just below the phone, nothing far below it.
    float soft = pixel(&c, (int)(o.body.x + 0.4 * o.body.w), (int)(o.body.y + o.body.h + 8)).a;
    float none = pixel(&c, (int)(o.body.x + 0.4 * o.body.w), (int)(o.body.y + o.body.h + 30)).a;
    CHECK(soft > 0.05f && soft < 0.35f && none < 1e-3f, "the shadow 8 points below (%g), none at 30 (%g)", soft, none);
    // The hands at 0.36: the left forearm past the shadow's reach, the skin over its rim with nothing else under it.
    const sc_limb *arm = &o.hands.behind[0];
    double ky = 810, kx = arm->from.x + (arm->to.x - arm->from.x) * (ky - arm->from.y) / (arm->to.y - arm->from.y);
    float skin[3] = {SC_HAND_SKIN_R, SC_HAND_SKIN_G, SC_HAND_SKIN_B}, rim[3] = {SC_HAND_RIM_R, SC_HAND_RIM_G, SC_HAND_RIM_B};
    CHECK(near_rgba(pixel(&c, (int)kx, (int)ky), skin[0] * 0.36f, skin[1] * 0.36f, skin[2] * 0.36f, 0.36f, 1e-6f), "the left forearm's skin at 0.36");
    // The left palm behind the phone: hidden by the screen where it lies under it.
    CHECK(near_rgba(pixel(&c, (int)o.hands.behind[1].to.x, (int)o.hands.behind[1].to.y), 0, 0, 0, 1, 0), "the palm behind the phone, under its screen");
    // Over the black screen, where the palm and the forearm overlap, as where one limb is: no darker.
    const sc_limb *palm = &o.hands.over[2];
    sc_point mid = {(palm->from.x + palm->to.x) / 2, (palm->from.y + palm->to.y) / 2};
    sc_rgba overlap = pixel(&c, (int)palm->from.x, (int)palm->from.y), single = pixel(&c, (int)mid.x, (int)mid.y);
    CHECK(near_rgba(overlap, skin[0] * 0.36f, skin[1] * 0.36f, skin[2] * 0.36f, 1, 1e-6f) && near_rgba(single, overlap.r, overlap.g, overlap.b, 1, 1e-6f),
          "where limbs overlap, the same skin");
    // The rim round the forearm, 1.6 points out: 0.8 beyond the skin's edge, on the side away from the view's edge.
    double nx = -(arm->to.y - arm->from.y), ny = arm->to.x - arm->from.x, l = sqrt(nx * nx + ny * ny);
    double r = arm->from_radius + (arm->to_radius - arm->from_radius) * (ky - arm->from.y) / (arm->to.y - arm->from.y);
    double side = nx > 0 ? 1 : -1;
    sc_rgba edge = pixel(&c, (int)floor(kx + side * nx / l * (r + 0.8)), (int)floor(ky + side * ny / l * (r + 0.8)));
    CHECK(edge.a > 0.2f && fabsf(edge.r / edge.a - rim[0]) < 0.08f && fabsf(edge.g / edge.a - rim[1]) < 0.08f, "the rim round it (%g %g %g, %g)", edge.r / edge.a,
          edge.g / edge.a, edge.b / edge.a, edge.a);
    // The ring round the pressing tip: white at 0.85, 0.55 of the hand's unit out.
    double ring = o.hands.unit * 0.55;
    sc_rgba on = pixel(&c, (int)(o.hands.tip.x + ring), (int)o.hands.tip.y), inside = pixel(&c, (int)(o.hands.tip.x + ring - 4), (int)o.hands.tip.y);
    CHECK(near_rgba(on, 0.85f, 0.85f, 0.85f, 1, 1e-3f) && near_rgba(inside, skin[0] * 0.36f, skin[1] * 0.36f, skin[2] * 0.36f, 1, 1e-6f),
          "the ring white at 0.85 (%g) round the tip, the skin inside it (%g)", on.r, inside.r);
    // The nail: white at 0.7 over the skin, in the layer, at the hands' opacity over the black screen.
    double cx = o.hands.tip.x - o.hands.pointing.x * o.hands.unit * 0.36, cy = o.hands.tip.y - o.hands.pointing.y * o.hands.unit * 0.36;
    sc_rgba nail = pixel(&c, (int)cx, (int)cy);
    float lit = 0.36f * (0.7f + 0.3f * skin[0]);
    CHECK(near_rgba(nail, lit, 0.36f * (0.7f + 0.3f * skin[1]), 0.36f * (0.7f + 0.3f * skin[2]), 1, 1e-5f), "the nail (%g, want %g)", nail.r, lit);
    // The shadow's edge below the phone, written again: the body's shape 6 points down, its coverage by rows blurred by
    // three boxes of 9 (sigma 5), at half opacity, where nothing else is drawn.
    double bottom = o.body.y + o.body.h + 6;
    double profile[900] = {0}, blurred[900];
    for (int y = 0; y < 900; y++) {
        double covered = fmin(y + 1.0, bottom) - fmax((double)y, o.body.y + 6);
        profile[y] = covered > 0 ? covered : 0;
    }
    for (int b = 0; b < 3; b++) {
        for (int y = 0; y < 900; y++) {
            double sum = 0;
            for (int j = y - 4; j <= y + 4; j++) {
                sum += j >= 0 && j < 900 ? profile[j] : 0;
            }
            blurred[y] = sum / 9;
        }
        memcpy(profile, blurred, sizeof profile);
    }
    bool edge_profile = true;
    int column = (int)(o.body.x + 0.4 * o.body.w);
    for (int y = (int)(o.body.y + o.body.h) + 1; y < (int)bottom + 16; y++) {
        edge_profile = edge_profile && fabs((double)pixel(&c, column, y).a - 0.5 * profile[y]) < 2e-5;
    }
    CHECK(edge_profile, "the shadow's edge, row by row");
    // No ring round a tip that does not press.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_phone_overlay lifted = o;
    lifted.hands.pressed = false;
    sc_phone_overlay_draw(&c, &layer, &lifted, NULL, 1);
    CHECK(near_rgba(pixel(&c, (int)(o.hands.tip.x + ring), (int)o.hands.tip.y), 0, 0, 0, 1, 0.01f), "no ring while it does not press");
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_phone_overlay_draw(&c, &layer, &o, NULL, 1);
    // Without the hands, as the phone sits below the view: nothing but the phone.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_phone_overlay hidden = o;
    hidden.hands_shown = false;
    sc_phone_overlay_draw(&c, &layer, &hidden, &pic, 1);
    CHECK(pixel(&c, (int)kx, (int)ky).a == 0, "no hands when they are not shown");
    // At twice the pixels, the same picture at twice the size.
    sc_canvas big, big_layer;
    sc_canvas_init(&big, 780, 1688);
    sc_canvas_init(&big_layer, 780, 1688);
    sc_phone_overlay_draw(&big, &big_layer, &o, &pic, 2);
    CHECK(near_rgba(pixel(&big, (int)(2 * spots[0].x), (int)(2 * spots[0].y)), 1, 0, 0, 1, 1e-5f) &&
              near_rgba(pixel(&big, (int)(2 * kx), (int)(2 * ky)), skin[0] * 0.36f, skin[1] * 0.36f, skin[2] * 0.36f, 0.36f, 1e-6f),
          "the same phone at twice the pixels");
    sc_canvas_free(&big);
    sc_canvas_free(&big_layer);
    // Without a picture the screen is black.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_phone_draw(&c, &layer, &o, NULL, 1);
    CHECK(near_rgba(pixel(&c, (int)spots[3].x, (int)spots[3].y), 0, 0, 0, 1, 0), "no picture, a black screen");
    // No phone, nothing.
    sc_canvas_clear(&c, sc_rgba_make(0, 0, 0, 0));
    sc_phone_overlay gone = o;
    gone.shown = false;
    sc_canvas_block nothing = sc_phone_overlay_draw(&c, &layer, &gone, &pic, 1);
    CHECK(alpha_sum(&c) == 0 && nothing.x1 == nothing.x0, "no phone, nothing drawn");
    free(picture);
    sc_canvas_free(&c);
    sc_canvas_free(&layer);
    sc_session_free(&s);
}

/// FanHandsView.pieces and .nail written again from the Swift's lines.
static void the_pieces_and_the_nail(void) {
    sc_limb l = {{10, 20}, {40, 60}, 3, 5};
    sc_v2f out[600];
    int counts[3];
    int n = sc_limb_pieces(&l, 1.6, 2, out, 600, counts);
    double length = hypot(30, 40), nx = -40 / length, ny = 30 / length, ra = 4.6, rb = 6.6;
    sc_v2f band[4] = {{(float)(10 + nx * ra) * 2, (float)(20 + ny * ra) * 2}, {(float)(40 + nx * rb) * 2, (float)(60 + ny * rb) * 2},
                      {(float)(40 - nx * rb) * 2, (float)(60 - ny * rb) * 2}, {(float)(10 - nx * ra) * 2, (float)(20 - ny * ra) * 2}};
    sc_v2f disc[256];
    int k = sc_canvas_ellipse((float)(10 - ra) * 2, (float)(20 - ra) * 2, (float)(2 * ra) * 2, (float)(2 * ra) * 2, disc, 256);
    CHECK(n == counts[0] + counts[1] + 4 && counts[2] == 4 && counts[0] == k && memcmp(out, disc, sizeof(sc_v2f) * (size_t)k) == 0, "the disc at its start");
    k = sc_canvas_ellipse((float)(40 - rb) * 2, (float)(60 - rb) * 2, (float)(2 * rb) * 2, (float)(2 * rb) * 2, disc, 256);
    CHECK(counts[1] == k && memcmp(out + counts[0], disc, sizeof(sc_v2f) * (size_t)k) == 0, "the disc at its end");
    CHECK(memcmp(out + counts[0] + counts[1], band, sizeof band) == 0, "the band between them");
    sc_fan_hands f;
    memset(&f, 0, sizeof f);
    f.tip = sc_point_make(100, 50), f.pointing = sc_point_make(0.6, -0.8), f.unit = 30;
    n = sc_hand_nail(&f, 1, out, 256);
    double cx = 100 - 0.6 * 30 * 0.36, cy = 50 + 0.8 * 30 * 0.36;
    double far = 0, near = 1e9;
    for (int i = 0; i < n; i++) {
        double d = hypot((double)out[i].x - cx, (double)out[i].y - cy);
        far = d > far ? d : far, near = d < near ? d : near;
    }
    // Its long axis along the finger: the farthest points 9 out along (0.6, -0.8), the nearest 7.5 across it.
    double ax = (double)out[0].x - cx, ay = (double)out[0].y - cy;
    CHECK(fabs(far - 9) < 1e-3 && fabs(near - 7.5) < 0.05 && fabs(ax - 0.6 * 9) < 1e-3 && fabs(ay + 0.8 * 9) < 1e-3, "the nail 9 along and 7.5 across (%g, %g)", far, near);
}

/// The venue's lettering at any scale (the board's face letters at its canvas's width over 480 points): an E at 100
/// points inked rows 35 to 104 at one pixel a point, and twice that at two, on the board's face and on any canvas.
static void the_lettering_at_any_scale(void) {
    sc_canvas one, two, any;
    sc_canvas_init(&one, 480, 270);
    sc_canvas_init(&two, 960, 540);
    sc_canvas_init(&any, 300, 300);
    sc_board_text_draw(&one, "E", 10, 10, 100, sc_rgba_make(1, 1, 1, 1));
    sc_board_text_draw(&two, "E", 10, 10, 100, sc_rgba_make(1, 1, 1, 1));
    sc_lettering_draw(&any, "E", 10, 10, 100, sc_rgba_make(1, 1, 1, 1), 2);
    const sc_canvas *canvases[3] = {&one, &two, &any};
    int rows[3][2];
    for (int k = 0; k < 3; k++) {
        rows[k][0] = 9999, rows[k][1] = -1;
        for (int y = 0; y < canvases[k]->h; y++) {
            for (int x = 0; x < canvases[k]->w; x++) {
                if (pixel(canvases[k], x, y).a > 0.5f) {
                    rows[k][0] = y < rows[k][0] ? y : rows[k][0], rows[k][1] = y > rows[k][1] ? y : rows[k][1];
                }
            }
        }
    }
    CHECK(rows[0][0] == 35 && rows[0][1] == 104 && rows[1][0] == 70 && rows[1][1] == 209 && rows[2][0] == 70 && rows[2][1] == 209,
          "an E at 100 points: rows %d to %d, %d to %d at twice the size, %d to %d", rows[0][0], rows[0][1], rows[1][0], rows[1][1], rows[2][0], rows[2][1]);
    sc_canvas_free(&one);
    sc_canvas_free(&two);
    sc_canvas_free(&any);
}

void test_phone_painted(void) {
    the_lettering_at_any_scale();
    the_canvas_layers_blur_and_images();
    the_pieces_and_the_nail();
    the_phone_painted();
}

// MARK: The Swift

#define HANDS_FILE "Sources/StadiumKit/Model/FanHands.swift"
#define PHONE_FILE "Sources/StadiumKit/Views/FanPhone.swift"
#define RIG_FILE "Sources/StadiumKit/Model/RideRig.swift"
#define SESSION_FILE "Sources/StadiumKit/Model/StadiumSession.swift"

void test_phone_pins(void) {
    static const swift_pin pins[] = {
        {RIG_FILE, "    struct PhoneFrame: Equatable {", "026474f2f2cfa6c4634abcad761faf601da3fa6ce91ed40044a51e46d82cf6d8"},
        {RIG_FILE, "    static func phoneFrame(viewSize", "d58277e3f694e5db302e783db7d72b970879a8e50a51d1fcd30342b72aaf2154"},
        {HANDS_FILE, "    struct Limb: Equatable {", "5e80d6fe4e1c164ffda3c8d1cb1db19ca82e9aff443b49a6c614fdd35a5b9e35"},
        {HANDS_FILE, "    struct FanHands: Equatable {", "b2c8d72f646fb5c57705db30981d136c79d946a0cb053faec6576e74fb7a8640"},
        {HANDS_FILE, "    struct PhoneHand: Equatable {", "22a5fbd7428e5d223be7b5fd5cca02c61b78dada488f99822bf5035ac98a1858"},
        {HANDS_FILE, "    static func mix(", "c05c47a8ec803e2339aab0effd8331c6fb048841396454b7115f91bb611aab66"},
        {HANDS_FILE, "    static func handRest(", "198a88d0819b5fb43fc2b847b840ca18d2f45fcacb017f416b0576b583a390a0"},
        {HANDS_FILE, "    static func fanHands(", "65eea40b3904d5bdbf77163013137a3e2f112e736f23b4ca299c5b3ce3bcc340"},
        {PHONE_FILE, "struct InterludeOverlay: View {", "77cb09f4d3c7c4b856aed81de0d9dcaadc42ddc03ddc9add251c396a08c9184c"},
        {PHONE_FILE, "struct FanPhone: View {", "578bbf529fcc16afd12b60713812fb5c6b3fbb7307601efc6883b5053c83f2c7"},
        {PHONE_FILE, "struct FanHandsView: View {", "e5589c377ebd1f298e78c50e0cfb1eb1cfe8ddde02670016ee8770022be327d4"},
        {PHONE_FILE, "final class TouchWatcher: UIGestureRecognizer", "18ea8d5eb95c7e52272e47ec96460f6ad10d2f6c0d9e37f1742903646b78a53b"},
        {SESSION_FILE, "    func phoneTouch(", "69c36cf306257078c6a84cb059c29bd34167cc858e2da28f78f80c3a2764fc3b"},
        {SESSION_FILE, "    func phoneDone() {", "cc4d50cf5d4b21001b41987d5950fd2fa08a5b6a7ecf322bb72236f751a8184c"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
    static const swift_value values[] = {
        {HANDS_FILE, "        static let reach = %d, hover = %d, settle = %d", {SC_HAND_REACH, SC_HAND_HOVER, SC_HAND_SETTLE}},
        {PHONE_FILE, "    static let skin = Color(red: %g, green: %g, blue: %g)", {SC_HAND_SKIN_R, SC_HAND_SKIN_G, SC_HAND_SKIN_B}},
        {PHONE_FILE, "    static let rim = Color(red: %g, green: %g, blue: %g)", {SC_HAND_RIM_R, SC_HAND_RIM_G, SC_HAND_RIM_B}},
        {PHONE_FILE, "            context.opacity = %g", {SC_HAND_OPACITY}},
        {PHONE_FILE, "                    for piece in Self.pieces(limb, grow: %g) { layer.fill(piece, with: .color(Self.rim)) }", {SC_HAND_RIM_GROW}},
        {PHONE_FILE, "                if let f = finger { layer.fill(Self.nail(f), with: .color(.white.opacity(%g))) }", {SC_HAND_NAIL_OPACITY}},
        {PHONE_FILE, "                context.opacity = %g", {SC_HAND_RING_OPACITY}},
        {PHONE_FILE, "                context.stroke(ring, with: .color(.white), lineWidth: %g)", {SC_HAND_RING_WIDTH}},
        {PHONE_FILE, "            RoundedRectangle(cornerRadius: %g).fill(Color(white: %g))", {SC_PHONE_BODY_CORNER, SC_PHONE_BODY_WHITE}},
        {PHONE_FILE, "                .frame(width: screen.width + %g, height: screen.height + %g)", {SC_PHONE_BODY_W, SC_PHONE_BODY_H}},
        {PHONE_FILE, "                .shadow(color: .black.opacity(%g), radius: %g, y: %g)", {SC_PHONE_SHADOW_OPACITY, SC_PHONE_SHADOW_RADIUS, SC_PHONE_SHADOW_Y}},
        {PHONE_FILE, "                .clipShape(RoundedRectangle(cornerRadius: %g))", {SC_PHONE_SCREEN_CORNER}},
    };
    swift_check_values(values, (int)(sizeof values / sizeof values[0]));
    static const literal_pair pairs[] = {
        {RIG_FILE, "    static func phoneFrame(viewSize", "Engine/presentation/src/phone.c", "sc_phone_frame sc_phone_frame_make("},
        {HANDS_FILE, "    static func handRest(", "Engine/presentation/src/phone.c", "sc_point sc_hand_rest("},
        {HANDS_FILE, "    static func fanHands(", "Engine/presentation/src/phone.c", "sc_fan_hands sc_fan_hands_make("},
    };
    swift_literal_parity(pairs, (int)(sizeof pairs / sizeof pairs[0]));
    CHECK(swift_occurrences(PHONE_FILE, "        let offset = down * (Double(size.height) - frame.top + 40)") == 1, "the drop below the frame");
    CHECK(swift_occurrences(PHONE_FILE, "        let down = RideRig.phoneDown(s, parameters: session.parameters) ?? 1") == 1, "down without a visit");
    CHECK(swift_occurrences(PHONE_FILE, "        let acceptsInput = down == 0 && s.ride.interlude.on?.isBrowsing == true") == 1, "touches while he browses with it up");
    CHECK(swift_occurrences(PHONE_FILE, "                if down < 1 { FanHandsView(limbs: hands.behind) }") == 1 &&
              swift_occurrences(PHONE_FILE, "                if down < 1 { FanHandsView(limbs: hands.over, finger: hands) }") == 1,
          "the hands behind and over while the phone is up at all");
    CHECK(swift_occurrences(PHONE_FILE, "                        Button(\"Done\") { session.phoneDone() }") == 2, "Done on both of the phone's tabs");
    CHECK(swift_occurrences(SESSION_FILE, "                    phoneHand = RideRig.PhoneHand()") == 2, "the finger starts again as a visit begins and ends");
    CHECK(swift_occurrences(SESSION_FILE, "        phoneHand.touch(phase, at: p, tick: tick, rest: RideRig.handRest(screen: RideRig.phoneFrame(viewSize: viewSize).screen))") == 1,
          "the session's touch");
    CHECK(swift_occurrences(PHONE_FILE, "        guard tracked == nil, let t = touches.first else { return }") == 1, "the screen follows its first touch");
}
