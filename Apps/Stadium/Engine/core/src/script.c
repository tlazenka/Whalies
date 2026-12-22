// StadiumScript: Script.swift. Scripted hands sample state before each tick; fixtures verify their recorded inputs.

#include "stadium/script.h"

#include <stdlib.h>
#include <string.h>

#define F(v) sc_fixed_from_double(v)

static sc_input finger(int phase, sc_fixed x, sc_fixed y) { return sc_input_finger(phase, x, y); }

void sc_script_toward(sc_fixed x, sc_fixed y, sc_fixed tx, sc_fixed ty, sc_fixed step, sc_fixed *ox, sc_fixed *oy) {
    sc_fixed d = sc_picture_distance(sc_pp(x, y), sc_pp(tx, ty));
    if (d <= step) {
        *ox = tx;
        *oy = ty;
        return;
    }
    *ox = x + sc_div(sc_mul(tx - x, step), d);
    *oy = y + sc_div(sc_mul(ty - y, step), d);
}

static const sc_bubble *last_bubble(const sc_game *g) { return g->bubble_count > 0 ? &g->bubbles[g->bubble_count - 1] : NULL; }

// MARK: The ride's hand

static const char *hand_names[SC_HAND_KIND_COUNT] = {"ride", "right", "wrong", "early", "cancel", "none"};

const char *sc_hand_kind_name(int kind) { return kind >= 0 && kind < SC_HAND_KIND_COUNT ? hand_names[kind] : ""; }

int sc_hand_kind_parse(const char *name) {
    for (int i = 0; i < SC_HAND_KIND_COUNT; i++) {
        if (strcmp(name, hand_names[i]) == 0) {
            return i;
        }
    }
    return -1;
}

const sc_script_variant sc_script_variants[SC_SCRIPT_VARIANT_COUNT] = {
    {SC_HAND_RIGHT, 20261102, SC_SHOT_HELD_FIRE},
    {SC_HAND_WRONG, 20261101, SC_SHOT_MISSED_REQUEST},
    {SC_HAND_EARLY, 20261102, SC_SHOT_HELD_FIRE},
    {SC_HAND_CANCEL, 20261101, SC_SHOT_MISSED_REQUEST},
    {SC_HAND_NONE, 20261101, SC_SHOT_MISSED_REQUEST},
};

const sc_script_variant *sc_script_variant_for(int kind) {
    for (int i = 0; i < SC_SCRIPT_VARIANT_COUNT; i++) {
        if (sc_script_variants[i].kind == kind) {
            return &sc_script_variants[i];
        }
    }
    return NULL;
}

enum { HAND_START,
       HAND_SHOT,
       HAND_PRESS,
       HAND_PUMP_OUT,
       HAND_PUMP_IN,
       HAND_WAIT,
       HAND_DOLL_SHOT,
       HAND_DOLL_PRESS,
       HAND_CARRY,
       HAND_LOCKED,
       HAND_DONE };

void sc_hand_init(sc_hand *h, int kind) {
    memset(h, 0, sizeof(*h));
    h->kind = kind;
    h->stage = HAND_START;
    h->wheel_index = -1;
}

static sc_bullpen_cart_on_picture hand_wheels(const sc_game *g) {
    sc_turret_camera cam = sc_game_camera(g);
    sc_bullpen_cart_on_picture cart;
    sc_bullpen_cart_on_picture_make(&cart, &cam, &g->car, &g->parameters.ride.bullpen_cart);
    return cart;
}

static int hand_lowest(const sc_game *g) {
    sc_bullpen_cart_on_picture w = hand_wheels(g);
    int best = -1;
    for (int k = 0; k < 4; k++) {
        if (!w.has_wheel[k]) {
            continue;
        }
        if (best < 0 || w.wheels[best].y + w.wheels[best].h < w.wheels[k].y + w.wheels[k].h) {
            best = k;
        }
    }
    return best;
}

static sc_input hand_pump(sc_hand *h, const sc_game *g, int t) {
    sc_bullpen_cart_on_picture w = hand_wheels(g);
    if (!w.has_wheel[h->wheel_index]) {
        h->stage = HAND_WAIT;
        return finger(SC_TOUCH_ENDED, h->x, h->y);
    }
    sc_picture_rect rect = w.wheels[h->wheel_index];
    sc_fixed radius = sc_asr(g->parameters.ride.bubbles.image, 1);
    sc_fixed bottom = rect.y + rect.h;
    sc_fixed out_x = sc_rect_mid_x(rect), out_y = bottom + radius + F(24.0);
    sc_fixed in_x = sc_rect_mid_x(rect), in_y = bottom + radius - F(12.0);
    int64_t next = (g->beat_phase + g->tempo / 3600) & 0xFFFF;
    bool near_beat = next >= SC_ONE - 3000 || next <= 3000;
    int64_t mid = next - (SC_ONE >> 1);
    bool mid_beat = (mid < 0 ? -mid : mid) <= 3000;
    if (h->stage == HAND_PUMP_OUT) {
        bool want_in = g->hops[h->wheel_index] == 0 && ((near_beat && h->pumps != 3) || (mid_beat && h->pumps == 3));
        if (t >= h->at && want_in) {
            h->stage = HAND_PUMP_IN;
            h->at = t + 10;
            h->pumps += 1;
            h->x = in_x, h->y = in_y;
            return finger(SC_TOUCH_MOVED, in_x, in_y);
        }
        h->x = out_x, h->y = out_y;
        return finger(SC_TOUCH_MOVED, out_x, out_y);
    }
    if (t >= h->at) {
        if (h->pumps >= 5) {
            h->stage = HAND_WAIT;
            return finger(SC_TOUCH_ENDED, out_x, out_y);
        }
        h->stage = HAND_PUMP_OUT;
        h->at = t + 8;
        h->x = out_x, h->y = out_y;
        return finger(SC_TOUCH_MOVED, out_x, out_y);
    }
    h->x = in_x, h->y = in_y;
    return finger(SC_TOUCH_MOVED, in_x, in_y);
}

/// Keep the spawn tap clear of the turret.
static void doll_tap(const sc_game *g, sc_picture_point head, sc_fixed *x, sc_fixed *y) {
    const sc_alarm_parameters *a = &g->parameters.ride.alarm;
    sc_turret_camera cam = sc_game_camera(g);
    sc_fixed tx, ty, depth;
    *y = head.y + F(100.0);
    if (sc_turret_project(&cam, sc_kart_point(&g->car, 0, 0, a->clear_height), &tx, &ty, &depth) && ty - F(70.0) < *y) {
        *y = head.y - F(100.0);
    }
    *x = head.x;
}

static bool hand_fires(const sc_hand *h, const sc_incident *inc) {
    bool wrong = h->kind == SC_HAND_WRONG || (h->kind == SC_HAND_RIDE && h->dolls == 2);
    return wrong ? !sc_symbol_requires_hot_dog(inc->symbol) : sc_symbol_requires_hot_dog(inc->symbol);
}

sc_input sc_hand_input(sc_hand *h, const sc_game *g, int t) {
    sc_input none = sc_input_none();
    if (h->stage == HAND_DONE) {
        return none;
    }
    if (h->kind == SC_HAND_RIDE && h->stage == HAND_START && t <= 30) {
        if (t != 30) {
            return none;
        }
        h->wheel_index = hand_lowest(g);
        sc_picture_rect rect = hand_wheels(g).wheels[h->wheel_index];
        h->x = sc_rect_mid_x(rect);
        h->y = rect.y + rect.h + F(90.0);
        h->stage = HAND_SHOT;
        h->at = t + 3;
        return finger(SC_TOUCH_BEGAN, h->x, h->y);
    }
    if (h->stage == HAND_SHOT) {
        if (t != h->at) {
            return none;
        }
        h->stage = HAND_PRESS;
        h->at = t + 12;
        return finger(SC_TOUCH_ENDED, h->x, h->y);
    }
    if (h->stage == HAND_PRESS) {
        if (t != h->at) {
            return none;
        }
        const sc_bubble *b = last_bubble(g);
        if (!b) {
            h->stage = HAND_WAIT;
            return none;
        }
        h->x = b->x, h->y = b->y;
        h->stage = HAND_PUMP_OUT;
        h->at = t + 8;
        return finger(SC_TOUCH_BEGAN, h->x, h->y);
    }
    if (h->stage == HAND_PUMP_OUT || h->stage == HAND_PUMP_IN) {
        return hand_pump(h, g, t);
    }
    if (h->kind == SC_HAND_NONE) {
        return none;
    }
    sc_turret_camera cam = sc_game_camera(g);
    bool live = g->has_incident && sc_incident_is_live(&g->incident);
    const sc_incident *inc = &g->incident;
    if (h->stage == HAND_START || h->stage == HAND_WAIT) {
        int most = h->kind == SC_HAND_RIDE ? 2 : 1;
        if (!live || inc->locked >= 0 || t < inc->beep + 5 || h->dolls >= most) {
            return none;
        }
        sc_picture_point head;
        if (!sc_turret_point(&cam, sc_figure_head(&g->figures[inc->figure]), &head)) {
            return none;
        }
        h->dolls += 1;
        doll_tap(g, head, &h->x, &h->y);
        h->stage = HAND_DOLL_SHOT;
        h->at = t + 2;
        return finger(SC_TOUCH_BEGAN, h->x, h->y);
    }
    if (!live) {
        if (h->stage == HAND_CARRY || h->stage == HAND_LOCKED) {
            h->stage = HAND_WAIT;
            return finger(SC_TOUCH_ENDED, h->x, h->y);
        }
        h->stage = HAND_WAIT;
        return none;
    }
    sc_picture_point head;
    bool has_head = sc_turret_point(&cam, sc_figure_head(&g->figures[inc->figure]), &head);
    if (h->stage == HAND_DOLL_SHOT) {
        if (t != h->at) {
            return none;
        }
        h->stage = HAND_DOLL_PRESS;
        h->at = t + 12;
        return finger(SC_TOUCH_ENDED, h->x, h->y);
    }
    if (h->stage == HAND_DOLL_PRESS) {
        if (t != h->at) {
            return none;
        }
        const sc_bubble *b = last_bubble(g);
        if (!b) {
            h->stage = HAND_WAIT;
            return none;
        }
        h->x = b->x, h->y = b->y;
        h->stage = HAND_CARRY;
        h->at = t + 6;
        return finger(SC_TOUCH_BEGAN, h->x, h->y);
    }
    if (h->stage == HAND_CARRY) {
        if (inc->locked >= 0) {
            h->stage = HAND_LOCKED;
        } else if (has_head && t >= h->at) {
            if (h->kind == SC_HAND_EARLY && sc_picture_distance(sc_pp(h->x, h->y), head) <= F(60.0)) {
                h->stage = HAND_DONE;
                return finger(SC_TOUCH_ENDED, h->x, h->y);
            }
            sc_script_toward(h->x, h->y, head.x, head.y, F(20.0), &h->x, &h->y);
            return finger(SC_TOUCH_MOVED, h->x, h->y);
        } else {
            return none;
        }
    }
    if (h->stage == HAND_LOCKED) {
        if (h->kind == SC_HAND_CANCEL) {
            if (t < inc->beep + 200) {
                return none;
            }
            h->stage = HAND_DONE;
            return finger(SC_TOUCH_CANCELLED, h->x, h->y);
        }
        if (hand_fires(h, inc) && t >= inc->start + 20) {
            h->stage = HAND_WAIT;
            return finger(SC_TOUCH_ENDED, h->x, h->y);
        }
        return none;
    }
    return none;
}

// MARK: The pitcher's hand

static const char *pitcher_names[SC_PITCH_KIND_COUNT] = {"plate", "base", "pickoff", "wild", "drop", "hold", "self", "cancel"};

const char *sc_pitcher_kind_name(int kind) { return kind >= 0 && kind < SC_PITCH_KIND_COUNT ? pitcher_names[kind] : ""; }

int sc_pitcher_kind_parse(const char *name) {
    for (int i = 0; i < SC_PITCH_KIND_COUNT; i++) {
        if (strcmp(name, pitcher_names[i]) == 0) {
            return i;
        }
    }
    return -1;
}

const sc_balk_variant sc_balk_variants[SC_BALK_VARIANT_COUNT] = {
    {SC_PITCH_BASE, SC_OUTCOME_UNOCCUPIED_BASE},
    {SC_PITCH_PICKOFF, SC_OUTCOME_PICKOFF},
    {SC_PITCH_WILD, SC_OUTCOME_NO_BALL},
    {SC_PITCH_DROP, SC_OUTCOME_DROPPED},
    {SC_PITCH_HOLD, SC_OUTCOME_NO_BALL},
    {SC_PITCH_OWN, SC_OUTCOME_HIS_OWN},
    {SC_PITCH_CANCEL, SC_OUTCOME_DROPPED},
};

enum { PITCH_WAIT,
       PITCH_SHOT,
       PITCH_PRESS,
       PITCH_CARRY,
       PITCH_CAPTURED,
       PITCH_DONE };

void sc_pitcher_hand_init(sc_pitcher_hand *h, int kind) {
    memset(h, 0, sizeof(*h));
    h->kind = kind;
    h->stage = PITCH_WAIT;
}

static bool runners_hold(const sc_game *g, int base) {
    for (int i = 0; i < g->runner_count; i++) {
        if (g->runners[i] == base) {
            return true;
        }
    }
    return false;
}

static const sc_fielder *base_fielder(int base) {
    const sc_fielder *all = sc_fielders();
    for (int i = 0; i < SC_FIELDER_COUNT; i++) {
        if (all[i].who == SC_CATCHER_AT_BASE && all[i].base == base) {
            return &all[i];
        }
    }
    return NULL;
}

static const sc_fielder *target_fielder(const sc_pitcher_hand *h, const sc_game *g) {
    switch (h->kind) {
        case SC_PITCH_PLATE: {
            const sc_fielder *all = sc_fielders();
            for (int i = 0; i < SC_FIELDER_COUNT; i++) {
                if (strcmp(all[i].name, "catcher") == 0) {
                    return &all[i];
                }
            }
            return NULL;
        }
        case SC_PITCH_BASE: {
            static const int bases[2] = {SC_BASE_THIRD, SC_BASE_SECOND};
            for (int i = 0; i < 2; i++) {
                if (!runners_hold(g, bases[i])) {
                    return base_fielder(bases[i]);
                }
            }
            return NULL;
        }
        case SC_PITCH_PICKOFF: {
            static const int bases[3] = {SC_BASE_FIRST, SC_BASE_SECOND, SC_BASE_THIRD};
            for (int i = 0; i < 3; i++) {
                if (runners_hold(g, bases[i])) {
                    return base_fielder(bases[i]);
                }
            }
            return NULL;
        }
        default:
            return NULL;
    }
}

/// Invert the flick compass and solve the launch range to aim at a fielder; false drops the ball.
static bool plan_flick(sc_pitcher_hand *h, const sc_game *g, const sc_turret_camera *cam) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    sc_vec3 ball = g->ball.pos;
    const sc_fielder *f = target_fielder(h, g);
    if (f) {
        sc_fixed dx = f->x - ball.x, dz = f->z - ball.z;
        sc_fixed rx, rz, fx, fz;
        sc_turret_compass(cam, &rx, &rz, &fx, &fz);
        sc_fixed across = sc_mul(dx, rx) + sc_mul(dz, rz);
        sc_fixed away = sc_mul(dx, fx) + sc_mul(dz, fz);
        sc_fixed px = across, py = -sc_div(away, pz->depth_gain);
        sc_fixed d = sc_sqrt(sc_mul(px, px) + sc_mul(py, py));
        sc_fixed run = sc_picture_distance(sc_pp(ball.x, ball.z), sc_pp(f->x, f->z));
        sc_fixed speed = sc_sqrt(sc_div(sc_mul(run, sc_muli(pz->gravity, 60)), sc_sin(sc_shl(pz->launch, 1))));
        speed = sc_min(speed, pz->max_speed);
        h->flick_ux = sc_div(px, d);
        h->flick_uy = sc_div(py, d);
        h->flick_per_tick = sc_div(speed, pz->speed_per_point);
        return true;
    }
    if (h->kind == SC_PITCH_OWN) {
        h->flick_ux = 0;
        h->flick_uy = SC_ONE;
        h->flick_per_tick = pz->flick_min;
        return true;
    }
    if (h->kind == SC_PITCH_WILD) {
        h->flick_ux = -F(0.7071);
        h->flick_uy = -F(0.7071);
        h->flick_per_tick = sc_div(pz->max_speed, pz->speed_per_point);
        return true;
    }
    return false;
}

sc_input sc_pitcher_hand_input(sc_pitcher_hand *h, const sc_game *g, int t) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    sc_fixed w = g->parameters.picture.width;
    sc_input none = sc_input_none();
    if (h->stage == PITCH_DONE) {
        return none;
    }
    sc_turret_camera cam = sc_game_camera(g);
    switch (h->stage) {
        case PITCH_WAIT: {
            sc_fixed mx, my, md;
            sc_picture_point q;
            if (!sc_turret_project(&cam, sc_pitcher_point(pz, pz->middle), &mx, &my, &md) || !(F(80.0) <= mx && mx <= w - F(80.0))
                || g->ball.state != SC_BALL_TOSSING || !sc_game_ball_on_picture(g, &cam, &q)) {
                return none;
            }
            h->x = q.x;
            h->y = q.y - F(90.0);
            h->stage = PITCH_SHOT;
            h->at = t + 2;
            return finger(SC_TOUCH_BEGAN, h->x, h->y);
        }
        case PITCH_SHOT:
            if (t != h->at) {
                return none;
            }
            h->stage = PITCH_PRESS;
            h->at = t + 12;
            return finger(SC_TOUCH_ENDED, h->x, h->y);
        case PITCH_PRESS: {
            if (t != h->at) {
                return none;
            }
            const sc_bubble *b = last_bubble(g);
            if (!b) {
                h->stage = PITCH_DONE;
                return none;
            }
            h->x = b->x, h->y = b->y;
            h->stage = PITCH_CARRY;
            h->at = t + 400;
            return finger(SC_TOUCH_BEGAN, h->x, h->y);
        }
        case PITCH_CARRY: {
            if (g->ball.state == SC_BALL_CAPTURED) {
                h->stage = PITCH_CAPTURED;
                h->step_index = 0;
                h->at = t + (h->kind == SC_PITCH_HOLD ? pz->hold_limit + 30 : 12);
                return none;
            }
            if (t >= h->at || g->ball.state != SC_BALL_TOSSING) {
                h->stage = PITCH_DONE;
                return finger(SC_TOUCH_ENDED, h->x, h->y);
            }
            sc_picture_point q;
            if (!sc_game_ball_on_picture(g, &cam, &q)) {
                return none;
            }
            sc_script_toward(h->x, h->y, q.x, q.y, F(30.0), &h->x, &h->y);
            return finger(SC_TOUCH_MOVED, h->x, h->y);
        }
        case PITCH_CAPTURED:
            if (g->ball.state != SC_BALL_CAPTURED) {
                h->stage = PITCH_DONE;
                return h->kind == SC_PITCH_HOLD ? finger(SC_TOUCH_ENDED, h->x, h->y) : none;
            }
            if (t < h->at) {
                return none;
            }
            if (h->kind == SC_PITCH_CANCEL) {
                h->stage = PITCH_DONE;
                return finger(SC_TOUCH_CANCELLED, h->x, h->y);
            }
            if (h->step_index == 0) {
                h->has_flick = plan_flick(h, g, &cam);
            }
            if (!h->has_flick) {
                h->stage = PITCH_DONE;
                return finger(SC_TOUCH_ENDED, h->x, h->y);
            }
            h->x = h->x + sc_mul(h->flick_ux, h->flick_per_tick);
            h->y = h->y + sc_mul(h->flick_uy, h->flick_per_tick);
            h->step_index += 1;
            if (h->step_index == pz->flick_ticks) {
                h->stage = PITCH_DONE;
                return finger(SC_TOUCH_ENDED, h->x, h->y);
            }
            return finger(SC_TOUCH_MOVED, h->x, h->y);
        default:
            return none;
    }
}

// MARK: The Whaley hand

static const char *whaley_names[SC_WHALEY_KIND_COUNT] = {"story", "land", "lift", "push", "middle", "release", "flame", "once", "none"};

const char *sc_whaley_kind_name(int kind) { return kind >= 0 && kind < SC_WHALEY_KIND_COUNT ? whaley_names[kind] : ""; }

enum { W_WAIT,
       W_UP,
       W_SHOT,
       W_TAKE,
       W_CARRY,
       W_ACT,
       W_BETWEEN,
       W_DONE };
enum { ACT_CLIMB,
       ACT_LIFT,
       ACT_PUSH,
       ACT_MIDDLE,
       ACT_RELEASE,
       ACT_CARRY,
       ACT_FLAME };
enum { STEP_GO,
       STEP_UNDER,
       STEP_RISE,
       STEP_DROP,
       STEP_INTO };
enum { PUSH_HOLD = 90,
       MIDDLE_HOLD = 60,
       CLIMB_JUMPS = 5 };

void sc_whaley_hand_init(sc_whaley_hand *h, int kind) {
    memset(h, 0, sizeof(*h));
    h->kind = kind;
    h->stage = W_WAIT;
    h->side = -1;
    h->step = STEP_GO;
    h->room = -1;
    h->flame_side = 1;
    static const int story[] = {ACT_CLIMB, ACT_PUSH, ACT_MIDDLE, ACT_RELEASE, ACT_CARRY, ACT_FLAME, ACT_RELEASE};
    static const int lift[] = {ACT_LIFT, ACT_LIFT, ACT_LIFT, ACT_RELEASE};
    static const int push[] = {ACT_PUSH, ACT_RELEASE};
    static const int middle[] = {ACT_MIDDLE, ACT_RELEASE};
    static const int release[] = {ACT_RELEASE};
    static const int flame[] = {ACT_FLAME, ACT_RELEASE};
    static const int once[] = {ACT_LIFT, ACT_RELEASE};
    const int *acts = NULL;
    int n = 0;
#define ACTS(a) (acts = (a), n = (int)(sizeof(a) / sizeof((a)[0])))
    switch (kind) {
        case SC_WHALEY_STORY:
            ACTS(story);
            break;
        case SC_WHALEY_LIFT:
            ACTS(lift);
            break;
        case SC_WHALEY_PUSH:
            ACTS(push);
            break;
        case SC_WHALEY_MIDDLE:
            ACTS(middle);
            break;
        case SC_WHALEY_RELEASE:
            ACTS(release);
            break;
        case SC_WHALEY_FLAME:
            ACTS(flame);
            break;
        case SC_WHALEY_ONCE:
            ACTS(once);
            break;
        default:
            break;
    }
#undef ACTS
    h->act_count = n;
    if (n > 0) {
        memcpy(h->acts, acts, sizeof(int) * (size_t)n);
    }
}

bool sc_whaley_hand_is_done(const sc_whaley_hand *h) { return h->stage == W_DONE || h->kind == SC_WHALEY_NONE; }

static void acts_remove_first(sc_whaley_hand *h) {
    if (h->act_count <= 0) {
        return;
    }
    memmove(&h->acts[0], &h->acts[1], sizeof(int) * (size_t)(h->act_count - 1));
    h->act_count--;
}

/// Offsets are measured from Whaley in level coordinates.
static bool whaley_point(const sc_game *g, const sc_turret_camera *cam, sc_fixed dx, sc_fixed dy, sc_picture_point *out) {
    return sc_game_screen_point(g, cam, sc_whaley_centre_x(&g->whaley) + dx, sc_whaley_centre_y(&g->whaley) + dy, out);
}

/// up is measured from the visible screen bottom, after the native camera offset.
static bool window_point(const sc_game *g, const sc_turret_camera *cam, sc_fixed dx, sc_fixed up, sc_picture_point *out) {
    return sc_game_screen_point(g, cam, sc_whaley_centre_x(&g->whaley) + dx, up - g->whaley.layer.y, out);
}

static bool on_picture(const sc_game *g, bool has, sc_picture_point q) {
    return has && 0 <= q.x && q.x <= g->parameters.picture.width && 0 <= q.y && q.y <= g->parameters.picture.height;
}

static sc_input whaley_tap(sc_whaley_hand *h, int t, sc_picture_point q, int next) {
    h->x = q.x, h->y = q.y;
    h->stage = next;
    h->at = t + 2;
    return finger(SC_TOUCH_BEGAN, h->x, h->y);
}

static sc_input whaley_move(sc_whaley_hand *h, bool has, sc_picture_point q, sc_fixed by) {
    if (has) {
        sc_script_toward(h->x, h->y, q.x, q.y, by, &h->x, &h->y);
    }
    return finger(SC_TOUCH_MOVED, h->x, h->y);
}

static bool whaley_jumped(const sc_game *g) {
    for (int i = 0; i < g->whaley_event_count; i++) {
        if (g->whaley_events[i].kind == SC_WHALEY_BUBBLE_CONTACT && g->whaley_events[i].bounced) {
            return true;
        }
    }
    return false;
}

static bool whaley_near(const sc_whaley_hand *h, bool has, sc_picture_point q) { return has && sc_picture_distance(sc_pp(h->x, h->y), q) <= F(2.0); }

static sc_input whaley_act(sc_whaley_hand *h, const sc_game *g, const sc_turret_camera *cam, int t) {
    sc_input none = sc_input_none();
    const sc_whaley_observation *w = &g->whaley;
    int act = h->act_count > 0 ? h->acts[0] : ACT_RELEASE;
    if (act == ACT_RELEASE) {
        acts_remove_first(h);
        h->stage = h->act_count == 0 ? W_DONE : W_BETWEEN;
        h->at = t + 60;
        return finger(SC_TOUCH_ENDED, h->x, h->y);
    }
    if (act == ACT_CARRY) {
        if (!g->has_jumbo && w->ready && !w->dead && t >= h->at) {
            acts_remove_first(h);
            h->stage = W_WAIT;
        }
        return none;
    }
    if (!sc_game_held_bubble(g) || !g->has_jumbo) {
        h->stage = W_DONE;
        return none;
    }
    sc_picture_point q;
    bool has;
    switch (act) {
        case ACT_CLIMB:
            if (h->step == STEP_GO) {
                has = whaley_point(g, cam, sc_muli(F(40.0), h->side), -F(120.0), &q);
                if (whaley_near(h, has, q)) {
                    h->step = STEP_UNDER;
                }
                return whaley_move(h, has, q, F(12.0));
            }
            if (whaley_jumped(g)) {
                h->jumps += 1;
                h->side = -h->side;
                if (h->jumps >= CLIMB_JUMPS) {
                    acts_remove_first(h);
                    h->step = STEP_GO;
                    h->jumps = 0;
                    return none;
                }
            }
            has = whaley_point(g, cam, sc_muli(F(40.0), h->side), -F(70.0), &q);
            return whaley_move(h, has, q, F(12.0));
        case ACT_LIFT:
            if (h->step == STEP_GO) {
                has = whaley_point(g, cam, sc_muli(F(40.0), h->side), -F(120.0), &q);
                if (whaley_near(h, has, q)) {
                    h->step = STEP_RISE;
                }
                return whaley_move(h, has, q, F(12.0));
            }
            if (h->step == STEP_RISE) {
                if (whaley_jumped(g)) {
                    h->jumps += 1;
                    h->step = STEP_DROP;
                    h->at = t + 30;
                }
                has = whaley_point(g, cam, sc_muli(F(40.0), h->side), -F(60.0), &q);
                return whaley_move(h, has, q, F(3.0));
            }
            if (t >= h->at && w->ready) {
                acts_remove_first(h);
                h->step = STEP_GO;
                if (h->kind == SC_WHALEY_STORY) {
                    h->side = -h->side;
                }
            }
            has = whaley_point(g, cam, sc_muli(F(40.0), h->side), -F(140.0), &q);
            return whaley_move(h, has, q, F(12.0));
        case ACT_PUSH:
        case ACT_FLAME: {
            int toward = act == ACT_PUSH ? -1 : h->flame_side;
            if (h->step == STEP_GO) {
                has = whaley_point(g, cam, sc_muli(F(120.0), toward), 0, &q);
                if (whaley_near(h, has, q)) {
                    h->step = STEP_INTO;
                    h->at = t + (act == ACT_PUSH ? PUSH_HOLD : 0);
                    h->still = 0;
                    h->last_x = w->x;
                }
                return whaley_move(h, has, q, F(12.0));
            }
            if ((act == ACT_PUSH && t >= h->at) || (act == ACT_FLAME && w->dead)) {
                acts_remove_first(h);
                h->step = STEP_GO;
                h->at = t + 30;
                return none;
            }
            if (act == ACT_FLAME) {
                // Switch sides after a second against a wall so the flame script can continue.
                h->still = w->x == h->last_x && w->ready ? h->still + 1 : 0;
                h->last_x = w->x;
                if (h->still >= 60) {
                    h->flame_side = -h->flame_side;
                    h->still = 0;
                    toward = h->flame_side;
                }
            }
            has = whaley_point(g, cam, sc_muli(F(70.0), toward), 0, &q);
            return whaley_move(h, has, q, F(12.0));
        }
        case ACT_MIDDLE:
            if (h->step == STEP_GO) {
                has = whaley_point(g, cam, -F(120.0), 0, &q);
                if (whaley_near(h, has, q)) {
                    h->step = STEP_INTO;
                    h->at = t + MIDDLE_HOLD;
                }
                return whaley_move(h, has, q, F(12.0));
            }
            if (t >= h->at) {
                acts_remove_first(h);
                h->step = STEP_GO;
                return none;
            }
            has = whaley_point(g, cam, 0, 0, &q);
            return whaley_move(h, has, q, F(12.0));
        default:
            return none;
    }
}

sc_input sc_whaley_hand_input(sc_whaley_hand *h, const sc_game *g, int t) {
    sc_input none = sc_input_none();
    if (h->stage == W_DONE || h->kind == SC_WHALEY_NONE) {
        return none;
    }
    sc_turret_camera cam = sc_game_camera(g);
    const sc_whaley_observation *w = &g->whaley;
    int zt = g->parameters.ride.whaley.zoom_ticks;
    sc_picture_point q;
    bool has;
    switch (h->stage) {
        case W_WAIT:
            if (!g->whaley_shown || w->dead || w->won || !w->ready || t < h->at || t < 200 || g->has_jumbo) {
                return none;
            }
            if (h->kind == SC_WHALEY_LAND) {
                has = whaley_point(g, &cam, -F(36.0), -F(30.0), &q);
                if (!on_picture(g, has, q)) {
                    return none;
                }
                return whaley_tap(h, t, q, W_UP);
            }
            h->room = sc_whaley_centre_x(w) + w->layer.x > sc_shl(g->parameters.ride.whaley.screen_width / 2, 16) ? -1 : 1;
            has = window_point(g, &cam, sc_muli(F(100.0), h->room), -F(70.0), &q);
            if (!on_picture(g, has, q)) {
                return none;
            }
            return whaley_tap(h, t, q, W_SHOT);
        case W_UP:
            if (t != h->at) {
                return none;
            }
            h->stage = W_DONE;
            return finger(SC_TOUCH_ENDED, h->x, h->y);
        case W_SHOT:
            if (t != h->at) {
                return none;
            }
            h->stage = W_TAKE;
            h->at = t + 14;
            return finger(SC_TOUCH_ENDED, h->x, h->y);
        case W_TAKE: {
            if (t < h->at) {
                return none;
            }
            const sc_bubble *b = last_bubble(g);
            if (!b || !b->is_frozen) {
                h->stage = W_DONE;
                return none;
            }
            h->x = b->x, h->y = b->y;
            h->stage = W_CARRY;
            return finger(SC_TOUCH_BEGAN, h->x, h->y);
        }
        case W_CARRY:
            if (!sc_game_held_bubble(g)) {
                h->stage = W_DONE;
                return none;
            }
            if (g->has_jumbo) {
                if (g->jumbo.k < zt) {
                    return none;
                }
                h->stage = W_ACT;
                h->step = STEP_GO;
                h->at = t;
                return none;
            }
            has = window_point(g, &cam, sc_muli(F(100.0), h->room), F(10.0), &q);
            return whaley_move(h, has, q, F(12.0));
        case W_ACT:
            return whaley_act(h, g, &cam, t);
        case W_BETWEEN:
            h->stage = W_ACT;
            return none;
        default:
            return none;
    }
}

// MARK: Schedules

const sc_repeat_run sc_repeat_runs[SC_REPEAT_RUN_COUNT] = {
    {"cannon", 1, {0}, {SC_REPEAT_CANNON}, 0, {0}, {false}, 6600},
    {"pitcher", 1, {0}, {SC_REPEAT_PITCHER}, 0, {0}, {false}, 5400},
    {"toggle", 2, {0, 3600}, {SC_REPEAT_PITCHER, SC_REPEAT_OFF}, 0, {0}, {false}, 4800},
    {"whaley", 1, {0}, {SC_REPEAT_WHALEY}, 0, {0}, {false}, 3000},
    {"cannon-static", 1, {0}, {SC_REPEAT_CANNON}, 1, {0}, {true}, 1800},
    {"whaley-static", 1, {0}, {SC_REPEAT_WHALEY}, 1, {0}, {true}, 1200},
    {"pitcher-static", 1, {0}, {SC_REPEAT_PITCHER}, 1, {0}, {true}, 1500},
    {"static", 3, {0, 600, 1800}, {SC_REPEAT_CANNON, SC_REPEAT_PITCHER, SC_REPEAT_OFF}, 3, {0, 900, 1500}, {true, false, true}, 2400},
};

sc_input *sc_script_repeat_inputs(const sc_repeat_run *run, const int *dones, int done_count, int ticks) {
    sc_input *out = calloc((size_t)(ticks > 0 ? ticks : 1), sizeof(sc_input));
    for (int t = 0; t < ticks; t++) {
        out[t] = sc_input_none();
        for (int i = 0; run && i < run->toggle_count; i++) {
            if (run->toggle_ticks[i] == t) {
                out[t].repeat = run->toggle_states[i];
            }
        }
        for (int i = 0; run && i < run->park_count; i++) {
            if (run->park_ticks[i] == t) {
                out[t].parked = run->park_on[i] ? 1 : 0;
            }
        }
        for (int i = 0; i < done_count; i++) {
            if (dones[i] == t) {
                out[t].done = true;
            }
        }
    }
    return out;
}

sc_input *sc_script_inputs(int kind, const sc_stadium_parameters *p, int ticks, int *count) {
    int n = ticks >= 0 ? ticks : (kind == SC_HAND_RIDE ? SC_SCRIPT_RIDE_TICKS : SC_SCRIPT_VARIANT_TICKS);
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, p);
    sc_hand hand;
    sc_hand_init(&hand, kind);
    sc_input *out = calloc((size_t)(n > 0 ? n : 1), sizeof(sc_input));
    for (int t = 0; t < n; t++) {
        out[t] = sc_hand_input(&hand, g, t);
        sc_game_step(g, &out[t]);
    }
    sc_game_free(g);
    free(g);
    *count = n;
    return out;
}

sc_input *sc_script_pitcher_inputs(int kind, const sc_stadium_parameters *p, int ticks) {
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, p);
    sc_pitcher_hand hand;
    sc_pitcher_hand_init(&hand, kind);
    sc_input *out = calloc((size_t)(ticks > 0 ? ticks : 1), sizeof(sc_input));
    for (int t = 0; t < ticks; t++) {
        out[t] = sc_pitcher_hand_input(&hand, g, t);
        sc_game_step(g, &out[t]);
    }
    sc_game_free(g);
    free(g);
    return out;
}

void sc_inputs_free(sc_input *inputs, int count) {
    for (int i = 0; i < count; i++) {
        sc_input_free(&inputs[i]);
    }
    free(inputs);
}

void sc_script_variant_parameters(const sc_script_variant *v, const sc_stadium_parameters *base, sc_stadium_parameters *out) {
    *out = *base;
    out->seed = v->seed;
}

void sc_script_balk_parameters(const sc_stadium_parameters *base, sc_stadium_parameters *out) {
    *out = *base;
    out->seed = SC_BALK_STORY_SEED;
}
