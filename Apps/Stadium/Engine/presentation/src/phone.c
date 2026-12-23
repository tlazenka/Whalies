// The fan's phone over the ride (stadium/phone.h): RideRig.phoneFrame (Model/RideRig.swift), the hand and the hands
// (Model/FanHands.swift) and InterludeOverlay's layout (Views/FanPhone.swift), line by line in Double as the Swift's
// CGFloat arithmetic is.

#include "stadium/phone.h"

#include <math.h>

#include "stadium/session.h"

/// Swift's min and max: the first unless the second is strictly less, or at least as great.
static double smin(double x, double y) { return y < x ? y : x; }
static double smax(double x, double y) { return y >= x ? y : x; }

sc_phone_frame sc_phone_frame_make(float view_w, float view_h) {
    double w = (double)view_w, h = (double)view_h;
    double foot = h - 40, ceiling = smax(h * 0.25, 120);
    double width = smax(140, smin(smin(300, w - 110), (foot - ceiling - 30) * 320 / 568));
    double height = width * 568 / 320;
    double y = smin(foot - 15 - height / 2, smax(ceiling + 15 + height / 2, h * 0.6));
    double top = y - height / 2 - 15;
    sc_phone_frame f = {{w / 2, y}, width, height, top};
    return f;
}

sc_point sc_hand_rest(double screen_w, double screen_h) { return sc_point_make(screen_w * 0.78, screen_h + 15 + screen_w * 0.11 * 0.9); }

sc_point sc_point_mix(sc_point a, sc_point b, double k) { return sc_point_make(a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k); }

void sc_phone_hand_init(sc_phone_hand *h) {
    h->state = SC_HAND_RESTING;
    h->at = sc_point_make(0, 0);
    h->since = 0;
    h->finger = sc_point_make(0, 0);
}

sc_point sc_phone_hand_tip(const sc_phone_hand *h, int tick, sc_point rest, bool *pressed) {
    switch (h->state) {
    case SC_HAND_DOWN: {
        double k = (double)sc_smoothstep((double)(tick - h->since) / (double)SC_HAND_REACH);
        *pressed = tick - h->since >= SC_HAND_REACH;
        return sc_point_mix(h->at, h->finger, k);
    }
    case SC_HAND_LIFTED: {
        double k = (double)sc_smoothstep((double)(tick - h->since - SC_HAND_HOVER) / (double)SC_HAND_SETTLE);
        *pressed = false;
        return sc_point_mix(h->at, rest, k);
    }
    default:
        *pressed = false;
        return rest;
    }
}

void sc_phone_hand_touch(sc_phone_hand *h, int phase, sc_point p, int tick, sc_point rest) {
    switch (phase) {
    case SC_TOUCH_BEGAN: {
        bool pressed;
        sc_point from = sc_phone_hand_tip(h, tick, rest, &pressed);
        h->state = SC_HAND_DOWN;
        h->at = from;
        h->since = tick;
        h->finger = p;
        break;
    }
    case SC_TOUCH_MOVED:
        if (h->state == SC_HAND_DOWN) {
            h->finger = p;
        }
        break;
    case SC_TOUCH_ENDED:
    case SC_TOUCH_CANCELLED:
        if (h->state == SC_HAND_DOWN) {
            h->state = SC_HAND_LIFTED;
            h->at = h->finger;
            h->since = tick;
        }
        break;
    default:
        break;
    }
}

// MARK: RideRig.fanHands

static sc_point add(sc_point a, sc_point b) { return sc_point_make(a.x + b.x, a.y + b.y); }
static sc_point sub(sc_point a, sc_point b) { return sc_point_make(a.x - b.x, a.y - b.y); }
static sc_point mul(sc_point a, double k) { return sc_point_make(a.x * k, a.y * k); }
static sc_point quot(sc_point a, double k) { return sc_point_make(a.x / k, a.y / k); }

static sc_limb limb(sc_point a, sc_point b, double ra, double rb) {
    sc_limb l = {a, b, ra, rb};
    return l;
}

sc_fan_hands sc_fan_hands_make(const sc_phone_frame *f, double offset, float view_w, float view_h, sc_point tip, bool pressed) {
    (void)view_w;
    double w = f->screen_w, h = f->screen_h;
    sc_point o = sc_point_make(f->centre.x - w / 2, f->centre.y - h / 2 + offset);
    double s = w * 0.11;
    double foot = smax((double)view_h, o.y + h) + 0.35 * h;
    sc_point t = add(o, tip);
    sc_point elbow = sc_point_make(o.x + w * 1.3, foot);
    sc_point along = sub(t, elbow);
    sc_point d = quot(along, smax(1e-9, sqrt(along.x * along.x + along.y * along.y)));
    sc_point n = sc_point_make(d.y, -d.x);
    sc_point k = sub(t, mul(d, 3.2 * s));
    sc_point km = add(sub(k, mul(n, 0.78 * s)), mul(d, 0.05 * s));
    sc_point kr = sub(sub(k, mul(n, 1.5 * s)), mul(d, 0.12 * s));
    sc_point kl = sub(sub(k, mul(n, 2.15 * s)), mul(d, 0.38 * s));
    sc_point wrist = sub(quot(add(k, kl), 2), mul(d, 2.4 * s));
    // The right hand: forearm, palm, thumb, the three fingers, the forefinger.
    sc_limb right[7] = {
        limb(sub(wrist, mul(d, 0.3 * s)), elbow, 1.0 * s, 1.45 * s),
        limb(wrist, quot(add(k, kl), 2), 1.1 * s, 1.2 * s),
        limb(add(add(wrist, mul(n, 0.95 * s)), mul(d, 0.7 * s)), sub(add(k, mul(n, 0.62 * s)), mul(d, 0.85 * s)), 0.55 * s, 0.42 * s),
        limb(kl, add(kl, mul(d, 0.42 * s)), 0.38 * s, 0.35 * s),
        limb(kr, add(kr, mul(d, 0.55 * s)), 0.45 * s, 0.42 * s),
        limb(km, add(km, mul(d, 0.7 * s)), 0.47 * s, 0.44 * s),
        limb(k, t, 0.5 * s, 0.42 * s),
    };
    // The supporting palm behind the phone, but its thumb above the bezel.
    sc_point heel = sc_point_make(o.x - 0.12 * w, o.y + 1.06 * h), knuckles = sc_point_make(o.x + 0.12 * w, o.y + 0.78 * h);
    sc_point elbow_left = sc_point_make(o.x - 0.45 * w, foot);
    double edge = o.x - 9;
    sc_fan_hands out;
    out.behind[0] = limb(heel, elbow_left, 1.0 * s, 1.45 * s);
    out.behind[1] = limb(heel, knuckles, 1.15 * s, 1.25 * s);
    out.over[0] = limb(sc_point_make(edge - 0.1 * s, o.y + 0.86 * h), sc_point_make(edge + 0.35 * s, o.y + 0.62 * h), 0.55 * s, 0.43 * s);
    for (int i = 0; i < 7; i++) {
        out.over[1 + i] = right[i];
    }
    out.tip = t;
    out.pointing = d;
    out.unit = s;
    out.pressed = pressed;
    return out;
}

// MARK: InterludeOverlay

void sc_phone_overlay_make(const struct sc_session *s, sc_phone_overlay *out) {
    const sc_snapshot *snap = &s->snapshot;
    sc_phone_overlay o;
    o.frame = sc_phone_frame_for(s);
    o.shown = snap->ride.interlude.has_on;
    o.number = o.shown ? snap->ride.interlude.on.number : 0;
    double down = 1;
    if (!sc_ride_phone_down(snap, &s->parameters, &down)) {
        down = 1;
    }
    o.down = down;
    o.accepts_input = o.shown && down == 0 && sc_interlude_is_browsing(&snap->ride.interlude.on);
    o.offset = down * ((double)s->view_h - o.frame.top + 40);
    o.hands_shown = o.shown && down < 1;
    bool pressed;
    sc_point tip = sc_phone_hand_tip(&s->phone_hand, s->reader.active ? s->reader.tick : snap->tick, sc_hand_rest(o.frame.screen_w, o.frame.screen_h), &pressed);
    o.hands = sc_fan_hands_make(&o.frame, o.offset, s->view_w, s->view_h, tip, pressed);
    double cx = o.frame.centre.x, cy = o.frame.centre.y + o.offset, sw = o.frame.screen_w, sh = o.frame.screen_h;
    o.body = (sc_rectd){cx - (sw + SC_PHONE_BODY_W) / 2, cy - (sh + SC_PHONE_BODY_H) / 2, sw + SC_PHONE_BODY_W, sh + SC_PHONE_BODY_H};
    o.screen = (sc_rectd){cx - sw / 2, cy - sh / 2, sw, sh};
    o.done = (sc_rectd){o.screen.x + sw - SC_PHONE_DONE_MARGIN - SC_PHONE_DONE_W, o.screen.y + (SC_PHONE_BAR - SC_PHONE_DONE_H) / 2, SC_PHONE_DONE_W,
                        SC_PHONE_DONE_H};
    *out = o;
}

// MARK: Touches

static int owned_index(const sc_phone_touches *t, long id) {
    for (int i = 0; i < t->count; i++) {
        if (t->owned[i] == id) {
            return i;
        }
    }
    return -1;
}

bool sc_phone_touch_began(sc_phone_touches *t, struct sc_session *s, long id, double x, double y) {
    if (sc_rule_hit(s, x, y) && sc_rule_open(s)) {
        return true;
    }
    sc_phone_overlay o;
    sc_phone_overlay_make(s, &o);
    if (!o.accepts_input || !sc_rectd_contains(o.body, x, y) || owned_index(t, id) >= 0) {
        return s->reader.active;
    }
    if (t->count < SC_PHONE_TOUCHES) {
        t->owned[t->count++] = id;
    }
    if (!t->has_tracked && sc_rectd_contains(o.screen, x, y)) {
        t->has_tracked = true;
        t->tracked = id;
        t->on_done = sc_rectd_contains(o.done, x, y);
        sc_session_phone_touch(s, SC_TOUCH_BEGAN, x - o.screen.x, y - o.screen.y);
    }
    return true;
}

bool sc_phone_touch_moved(sc_phone_touches *t, struct sc_session *s, long id, double x, double y) {
    if (owned_index(t, id) < 0) {
        return s->reader.active;
    }
    if (t->has_tracked && t->tracked == id) {
        sc_phone_overlay o;
        sc_phone_overlay_make(s, &o);
        if (s->reader.active && !t->on_done) {
            sc_rule_scroll(s, s->phone_hand.finger.y - (y - o.screen.y));
        }
        sc_session_phone_touch(s, SC_TOUCH_MOVED, x - o.screen.x, y - o.screen.y);
    }
    return true;
}

bool sc_phone_touch_ended(sc_phone_touches *t, struct sc_session *s, long id, double x, double y) {
    int i = owned_index(t, id);
    if (i < 0) {
        return s->reader.active;
    }
    t->owned[i] = t->owned[--t->count];
    if (t->has_tracked && t->tracked == id) {
        sc_phone_overlay o;
        sc_phone_overlay_make(s, &o);
        t->has_tracked = false;
        sc_session_phone_touch(s, SC_TOUCH_ENDED, x - o.screen.x, y - o.screen.y);
        if (t->on_done && sc_rectd_contains(o.done, x, y)) {
            sc_session_done(s);
        }
        t->on_done = false;
    }
    return true;
}
