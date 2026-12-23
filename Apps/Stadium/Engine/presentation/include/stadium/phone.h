// The fan's phone over the ride (milestone 5b): RideRig.phoneFrame, the fan's hand and finger and the hands round the
// phone (Model/FanHands.swift), and InterludeOverlay's layout (Views/FanPhone.swift): where the phone stands, how far it
// has dropped, the hands round it, and what a touch on it reaches. Everything is in view points, y down, in Double as
// CGPoint and CGSize are.
//
// A question on the board opens the rules on the phone. Scheduled visits keep the WhaleyWebKit placeholder.

#ifndef STADIUM_PHONE_H
#define STADIUM_PHONE_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/// The session (stadium/session.h, which keeps the fan's hand).
struct sc_session;

/// A CGPoint.
typedef struct sc_point {
    double x, y;
} sc_point;

static inline sc_point sc_point_make(double x, double y) {
    sc_point p = {x, y};
    return p;
}

/// A CGRect: its top left corner and size.
typedef struct sc_rectd {
    double x, y, w, h;
} sc_rectd;

static inline bool sc_rectd_contains(sc_rectd r, double x, double y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

/// RideRig.PhoneFrame: the screen's middle and size, and the top of the phone's body.
typedef struct sc_phone_frame {
    sc_point centre;
    double screen_w, screen_h, top;
} sc_phone_frame;

/// RideRig.phoneFrame: a 320 by 568 screen, 140 to 300 wide, centred across the view and at 0.6 of its height where
/// that fits between a ceiling and a foot.
sc_phone_frame sc_phone_frame_make(float view_w, float view_h);

/// The fan on the left of an ordinary balk, or -1 when that panel is unavailable.
int sc_rule_fan(const struct sc_session *s);
bool sc_rule_hit(const struct sc_session *s, double x, double y);
bool sc_rule_open(struct sc_session *s);
void sc_rule_advance(struct sc_session *s);
/// Positive distances in view points move down the page.
void sc_rule_scroll(struct sc_session *s, double dy);
double sc_rule_scroll_limit(const struct sc_session *s);
sc_phone_frame sc_phone_frame_for(const struct sc_session *s);

/// A fixed width keeps line breaks stable when the phone changes orientation.
#define SC_RULE_WIDTH 320
#define SC_RULE_SECTIONS 3
#define SC_RULE_LINE 26
typedef struct sc_rule_page {
    const char *title, *reference;
    const char *heading[SC_RULE_SECTIONS], *text[SC_RULE_SECTIONS];
    int top[SC_RULE_SECTIONS], height;
} sc_rule_page;
sc_rule_page sc_rule_page_make(const struct sc_session *s);

/// RideRig.handRest: where the finger waits, below the screen to its right, in the screen's points.
sc_point sc_hand_rest(double screen_w, double screen_h);

/// RideRig.mix: from a toward b by k.
sc_point sc_point_mix(sc_point a, sc_point b, double k);

typedef enum sc_phone_hand_state { SC_HAND_RESTING, SC_HAND_DOWN, SC_HAND_LIFTED } sc_phone_hand_state;

/// RideRig.PhoneHand's reach (ticks to the touch), hover (ticks held after a lift) and settle (ticks back to rest).
#define SC_HAND_REACH 5
#define SC_HAND_HOVER 18
#define SC_HAND_SETTLE 24

/// RideRig.PhoneHand: the fan's finger following yours on the phone's screen, in the screen's points.
typedef struct sc_phone_hand {
    int state;
    /// Down: where the finger set off from. Lifted: where it lifted.
    sc_point at;
    int since;
    sc_point finger;
} sc_phone_hand;

void sc_phone_hand_init(sc_phone_hand *h);
/// PhoneHand.tip: the finger's tip at a tick, and whether it presses the screen.
sc_point sc_phone_hand_tip(const sc_phone_hand *h, int tick, sc_point rest, bool *pressed);
/// PhoneHand.touch: a touch's phase (sc_touch_phase) at a point on the screen.
void sc_phone_hand_touch(sc_phone_hand *h, int phase, sc_point p, int tick, sc_point rest);

/// RideRig.Limb: a segment with a radius at either end.
typedef struct sc_limb {
    sc_point from, to;
    double from_radius, to_radius;
} sc_limb;

#define SC_HANDS_BEHIND 2
#define SC_HANDS_OVER 8

/// RideRig.FanHands: the left palm behind the phone and its forearm; the left thumb over the bezel, then the right
/// forearm, palm, thumb and four fingers over the phone, the forefinger last; the tip, its direction, the hand's unit.
typedef struct sc_fan_hands {
    sc_limb behind[SC_HANDS_BEHIND];
    sc_limb over[SC_HANDS_OVER];
    sc_point tip, pointing;
    double unit;
    bool pressed;
} sc_fan_hands;

/// RideRig.fanHands: the hands for a frame dropped by `offset`, the finger's tip at `tip` in the screen's points.
sc_fan_hands sc_fan_hands_make(const sc_phone_frame *f, double offset, float view_w, float view_h, sc_point tip, bool pressed);

// MARK: The overlay

/// FanPhone: the body's margin round the screen (18 across, 30 down) and corner, and the screen's corner.
#define SC_PHONE_BODY_W 18.0
#define SC_PHONE_BODY_H 30.0
#define SC_PHONE_BODY_CORNER 30.0
#define SC_PHONE_SCREEN_CORNER 20.0

/// The placeholder's Done: a capsule at the screen's top right, in the 44-point bar the app's toolbar takes.
#define SC_PHONE_BAR 44.0
#define SC_PHONE_DONE_W 72.0
#define SC_PHONE_DONE_H 32.0
#define SC_PHONE_DONE_MARGIN 12.0

/// InterludeOverlay at the session's tick.
typedef struct sc_phone_overlay {
    /// The interlude's phone (StadiumSession.phone), from its start to its end.
    bool shown;
    int number;
    /// RideRig.phoneDown (1 without an interlude) and how far that drops the phone below its frame.
    double down, offset;
    /// The phone takes touches: up, while the fan browses.
    bool accepts_input;
    /// The hands are drawn while the phone is not all the way down.
    bool hands_shown;
    sc_phone_frame frame;
    sc_fan_hands hands;
    /// The body, the screen and the placeholder's Done, dropped by the offset.
    sc_rectd body, screen, done;
} sc_phone_overlay;

void sc_phone_overlay_make(const struct sc_session *s, sc_phone_overlay *out);

// MARK: Touches

/// The phone's touches: a touch that lands on the phone while it takes touches is the phone's, not the ride's; the
/// first of them on the screen moves the fan's finger (TouchWatcher), and one that lifts on the Done it pressed is Done.
#define SC_PHONE_TOUCHES 10

typedef struct sc_phone_touches {
    int count;
    long owned[SC_PHONE_TOUCHES];
    /// The touch the screen follows, in the screen's points, and whether it pressed Done.
    bool has_tracked;
    long tracked;
    bool on_done;
} sc_phone_touches;

/// Each returns whether the phone takes the touch, so a front end passes the rest to the ride (sc_touch_began...).
bool sc_phone_touch_began(sc_phone_touches *t, struct sc_session *s, long id, double x, double y);
bool sc_phone_touch_moved(sc_phone_touches *t, struct sc_session *s, long id, double x, double y);
bool sc_phone_touch_ended(sc_phone_touches *t, struct sc_session *s, long id, double x, double y);

#ifdef __cplusplus
}
#endif

#endif
