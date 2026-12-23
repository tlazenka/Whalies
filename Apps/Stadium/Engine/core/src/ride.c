// StadiumGame's value types: Parameters.swift, Ride.swift, Pitcher.swift, Jumbotron.swift and WaterSpray.swift
// (everything but the game itself, which is in game.c).

#include <stdio.h>
#include <string.h>

#include "stadium/game.h"

#define F(v) sc_fixed_from_double(v)

// The stadium's lists and the settings that size them, checked against this build's capacities when it compiles. The
// decoder refuses a recording whose own lists do not fit; nothing the app, the commands or the scripts write can.
enum { STADIUM_FLICK_TICKS = 4 };
static const int stadium_points[] = {150, 100, 50, 50};
static const int stadium_hold[] = {270, 270, 360, 180};
static const double stadium_cannon[] = {-3.0, 236.0}, stadium_pitcher_stretch[] = {282.0, 310.0}, stadium_whaley[] = {312.0, 351.0};
static const double stadium_quadrant[] = {135, 225};
static const char stadium_sponsor[] = "Acme Snacks";
SC_FITS(STADIUM_FLICK_TICKS, SC_TRAIL_MAX - 2, "the pitcher's flick, with the trail's two ends,");
SC_FITS(SC_COUNT(stadium_points), SC_PITCHER_MAX_OUTCOME_VALUES, "the balk points");
SC_FITS(SC_COUNT(stadium_hold), SC_PITCHER_MAX_OUTCOME_VALUES, "the camera holds");
_Static_assert(SC_COUNT(stadium_points) >= SC_OUTCOME_PICKOFF && SC_COUNT(stadium_hold) >= SC_OUTCOME_PICKOFF,
               "every balk needs its points and its camera hold");
SC_FITS(SC_COUNT(stadium_cannon), SC_STRETCH_MAX_VALUES, "the cannon's stretch");
SC_FITS(SC_COUNT(stadium_pitcher_stretch), SC_STRETCH_MAX_VALUES, "the pitcher's stretch");
SC_FITS(SC_COUNT(stadium_whaley), SC_STRETCH_MAX_VALUES, "the Whaley stretch");
SC_FITS(SC_COUNT(stadium_quadrant), SC_WHALEY_MAX_QUADRANT, "the Whaley quadrant");
SC_FITS(sizeof stadium_sponsor, SC_SPONSOR_MAX, "the sponsor's name");

// MARK: Parameters

static void pitcher_stadium(sc_pitcher_parameters *p) {
    memset(p, 0, sizeof(*p));
    p->rubber = sc_v3(F(0.0), F(0.25), F(18.44));
    p->head = sc_v3(F(0.0), F(1.85), F(-0.05));
    p->middle = sc_v3(F(0.0), F(0.95), F(0.3));
    p->feet = sc_v3(F(0.0), F(0.0), F(0.35));
    p->glove = sc_v3(F(0.25), F(1.1), F(0.0));
    p->head_r = F(0.15);
    p->torso_r = F(0.35);
    p->toss_height = F(0.8);
    p->toss_air = 48;
    p->toss_held = 24;
    p->fade_ease = F(0.1);
    p->fade_snap = F(1.0 / 256.0);
    p->on_him_behind = F(3.0);
    p->on_him_up = F(2.7);
    p->zoom_in = F(0.5);
    p->garden_margin = F(0.02);
    p->doll_reach = F(125.0);
    p->capture_radius = F(32.0);
    p->hold_limit = 180;
    p->flick_ticks = STADIUM_FLICK_TICKS;
    p->flick_min = F(6.0);
    p->speed_per_point = SC_ONE;
    p->max_speed = F(32.0);
    p->depth_gain = F(2.0);
    p->launch = sc_degrees(25);
    p->gravity = F(9.8 / 60.0);
    p->ball_radius = F(0.037);
    p->restitution = F(0.45);
    p->bounce_keep = F(0.75);
    p->roll_keep = F(0.97);
    p->settle_speed = F(0.3);
    p->flight_max = 360;
    p->wall_radius = F(69.5);
    p->wall_height = F(1.5);
    p->stands_back = F(80.0);
    p->stands_rise = F(5.0);
    p->field_range = F(4.0);
    p->field_height = F(3.0);
    p->fan_reach = F(0.3);
    p->own_after = 10;
    p->pick_up = F(5.0);
    p->crew_after_call = 60;
    p->point_count = (int)SC_COUNT(stadium_points);
    memcpy(p->points, stadium_points, sizeof stadium_points);
    p->hold_count = (int)SC_COUNT(stadium_hold);
    memcpy(p->hold, stadium_hold, sizeof stadium_hold);
    p->call_delay = 15;
    p->reset = 120;
}

static void stretch(sc_stretch *s, const double *values, int count) {
    s->count = count;
    for (int i = 0; i < count; i++) {
        s->values[i] = F(values[i]);
    }
}

void sc_stadium_parameters_default(sc_stadium_parameters *p) {
    memset(p, 0, sizeof(*p));
    p->jumbotron = sc_v3(F(43.0), F(24.0), F(119.5));
    p->jumbotron_width = F(24.0);
    p->jumbotron_height = F(13.5);
    p->muzzle_height = F(1.9);
    p->seed = 20261101;
    memcpy(p->sponsor, stadium_sponsor, sizeof stadium_sponsor);
    sc_stands_stadium(&p->stands);
    p->crowd = sc_crowd_parameters_stadium();
    p->picture.width = F(390.0);
    p->picture.height = F(844.0);

    sc_ride_parameters *r = &p->ride;
    r->cruise_speed = F(6.0);
    r->ring_radius = F(50.0);
    r->rail_half = F(4.4);
    r->steer = SC_ONE;
    r->view = (sc_view_parameters){F(9.0), F(3.2), F(0.57735), sc_degrees(10), sc_degrees(18), sc_degrees(-12), sc_degrees(12),
                                   F(0.1), F(0.1), F(2.5), F(0.125), F(1.0 / 256.0)};
    r->bullpen_cart = (sc_bullpen_cart_parameters){F(1.1), F(1.1), F(0.78), F(0.34), F(0.34), F(1.45), F(0.4), F(0.32)};
    r->bubbles = (sc_bubble_parameters){F(128.0), 22528, SC_ONE, 6, 5, 2, 500};
    r->hop = (sc_hop_parameters){20, F(1.0 / 30.0), F(1.0 / 120.0)};
    r->beat = (sc_beat_parameters){F(76.0), F(104.0), F(0.15), 10, 8};
    r->alarm = (sc_alarm_parameters){480, 720, 360, 600, 300, 60, 60, 15, F(110.0), F(0.08), F(0.92), F(0.12), F(0.62), F(2.8), F(20.0),
                                     F(12.0), F(0.15), 240, false, false};
    r->garden = (sc_garden_parameters){20, 5, 3};
    pitcher_stadium(&r->pitcher);
    sc_whaley_parameters *w = &r->whaley;
    w->quadrant_count = (int)SC_COUNT(stadium_quadrant);
    for (int i = 0; i < w->quadrant_count; i++) {
        w->quadrant[i] = sc_degrees(stadium_quadrant[i]);
    }
    w->face = F(0.55);
    w->screen_width = 320;
    w->screen_height = 180;
    w->coin_points = 25;
    w->goal_points = 250;
    w->zoom_width = F(320.0);
    w->zoom_ticks = 20;
    w->zoom_side = F(8.0);
    w->zoom_top = F(110.0);
    w->zoom_bottom = F(40.0);
    stretch(&r->repeat.cannon, stadium_cannon, (int)SC_COUNT(stadium_cannon));
    stretch(&r->repeat.pitcher, stadium_pitcher_stretch, (int)SC_COUNT(stadium_pitcher_stretch));
    stretch(&r->repeat.whaley, stadium_whaley, (int)SC_COUNT(stadium_whaley));
    r->repeat.spots = (sc_repeat_spots){F(42.0), F(298.0), F(30.0), F(40.0)};
    r->repeat.turn_yaw = F(0.5);
    r->repeat.turn_speed = F(3.0);
    r->interlude = (sc_interlude_parameters){F(354.0), 90, 60, 120, F(40.0), F(0.3)};
}

void sc_stadium_kart(const sc_stadium_parameters *p, sc_kart_parameters *k) {
    sc_kart_parameters_stadium(k);
    k->cruise_speed = p->ride.cruise_speed;
    k->track_count = sc_kart_ring_points(sc_field_centre(), p->ride.ring_radius, SC_KART_STADIUM_RING_POINTS, 2 * SC_QUARTER, k->track_points);
}

// MARK: Names

const char *sc_repeat_state_name(int state) {
    static const char *names[5] = {"normal", "cannon", "whaley", "pitcher", "interlude"};
    return state >= 0 && state < 5 ? names[state] : "normal";
}

const char *sc_wheel_case_name(int wheel) {
    static const char *names[4] = {"rearLeft", "rearRight", "frontLeft", "frontRight"};
    return names[wheel & 3];
}

const char *sc_item_name(int item) {
    static const char *names[3] = {"hot dog", "bun", "mustard"};
    return item >= 0 && item < 3 ? names[item] : "hot dog";
}

const char *sc_shot_headline(int result) {
    static const char *names[8] = {"HOT DOG SERVED!", "WAIT FOR THE REEL", "NO HOT DOG WANTED", "HOT DOG NEEDED",
                                   "WRONG FAN", "MISSED", "HOT DOG MISSED", "GOOD CALL! HELD FIRE"};
    return result >= 0 && result < 8 ? names[result] : "";
}

int sc_shot_judge(int hit, int figure, int symbol, int item, bool revealed) {
    if (hit < 0) {
        return SC_SHOT_MISS;
    }
    if (hit != figure) {
        return SC_SHOT_WRONG_FAN;
    }
    if (!revealed) {
        return SC_SHOT_TOO_SOON;
    }
    if (!sc_symbol_requires_hot_dog(symbol)) {
        return SC_SHOT_UNWANTED;
    }
    return item == SC_ITEM_HOT_DOG ? SC_SHOT_SERVED : SC_SHOT_WRONG_ITEM;
}

const char *sc_base_name(int base) {
    static const char *names[3] = {"first", "second", "third"};
    return base >= 0 && base < 3 ? names[base] : "";
}

const char *sc_catcher_name(int who) {
    static const char *names[6] = {"at the plate", "at a base", "in the outfield", "the pitcher", "a fan", "nobody"};
    return who >= 0 && who < 6 ? names[who] : "nobody";
}

const char *sc_ball_state_case_name(int state) {
    static const char *names[5] = {"tossing", "captured", "flying", "settled", "dead"};
    return state >= 0 && state < 5 ? names[state] : "";
}

const char *sc_outcome_headline(int outcome) {
    static const char *names[6] = {"UNOCCUPIED BASE", "ILLEGAL PITCH", "NO BALL ON THE RUBBER", "DROPPED BALL", "PICKOFF", "HIS OWN"};
    return outcome >= 0 && outcome < 6 ? names[outcome] : "";
}

const char *sc_outcome_number(int outcome) {
    static const char *numbers[4] = {"4", "5", "8/9", "11"};
    return outcome >= 0 && outcome < 4 ? numbers[outcome] : NULL;
}

const char *sc_outcome_rule(int outcome) {
    static const char *rules[4] = {"6.02(a)(4)", "6.02(a)(5), 6.02(a)(7)", "6.02(a)(8), 6.02(a)(9)", "6.02(a)(11)"};
    return outcome >= 0 && outcome < 4 ? rules[outcome] : NULL;
}

int sc_outcome_judge(int who, int base, const int *runners, int runner_count) {
    if (who == SC_CATCHER_AT_PLATE) {
        return SC_OUTCOME_ILLEGAL_PITCH;
    }
    if (who == SC_CATCHER_AT_BASE) {
        bool occupied = false;
        for (int i = 0; base >= 0 && i < runner_count; i++) {
            if (runners[i] == base) {
                occupied = true;
            }
        }
        return occupied ? SC_OUTCOME_PICKOFF : SC_OUTCOME_UNOCCUPIED_BASE;
    }
    if (who == SC_CATCHER_PITCHER) {
        return SC_OUTCOME_HIS_OWN;
    }
    return SC_OUTCOME_NO_BALL;
}

const char *sc_crew_subject_name(int subject) {
    static const char *names[4] = {"free", "the ball", "the pitcher", "the interlude's fan"};
    return subject >= 0 && subject < 4 ? names[subject] : "free";
}

// MARK: The picture

sc_fixed sc_picture_distance(sc_picture_point p, sc_picture_point q) {
    sc_fixed dx = q.x - p.x, dy = q.y - p.y;
    sc_fixed far = sc_max(sc_abs(dx), sc_abs(dy));
    if (far >= SC_PICTURE_FAR) {
        return far;
    }
    return sc_sqrt(sc_mul(dx, dx) + sc_mul(dy, dy));
}

bool sc_rect_intersects_circle(sc_picture_rect r, sc_fixed cx, sc_fixed cy, sc_fixed diameter, int radius_offset, int width_offset,
                               int height_offset) {
    sc_fixed radius = sc_asr(diameter, 1) + sc_shl(radius_offset, 16);
    sc_fixed wo = sc_shl(width_offset, 16), ho = sc_shl(height_offset, 16);
    sc_fixed closest_x = sc_clamp(cx, r.x - wo, r.x + r.w + wo - SC_ONE);
    sc_fixed closest_y = sc_clamp(cy, r.y - ho, r.y + r.h + ho - SC_ONE);
    sc_fixed dx = cx - closest_x, dy = cy - closest_y;
    // Reject distant points before squaring can overflow Int64.
    if (sc_abs(dx) >= sc_abs(radius) || sc_abs(dy) >= sc_abs(radius)) {
        return false;
    }
    return sc_mul(dx, dx) + sc_mul(dy, dy) < sc_mul(radius, radius);
}

// MARK: Cameras

sc_fixed sc_turn_between(sc_fixed a, sc_fixed b) {
    int64_t d = sc_turn_normalize(b - a);
    return d > SC_TURN / 2 ? d - SC_TURN : d;
}

sc_fixed sc_ease(int k, int n) {
    sc_fixed t = sc_shl(k, 16) / (int64_t)n;
    return sc_mul(sc_mul(t, t), 3 * SC_ONE - 2 * t);
}

sc_turret_camera sc_turret_camera_make(sc_fixed x, sc_fixed z, const sc_stadium_parameters *p, sc_fixed zoom, sc_fixed on_him,
                                       const sc_jumbo_aim *jumbo) {
    const sc_view_parameters *v = &p->ride.view;
    const sc_pitcher_parameters *pz = &p->ride.pitcher;
    sc_vec3 j = p->jumbotron;
    sc_turret_camera c;
    c.turret = sc_bearing(j.x - x, j.z - z);
    sc_fixed yaw = sc_turn_normalize(c.turret + v->yaw_offset);
    sc_vec3 f = sc_forward(yaw);
    sc_fixed behind = v->behind + sc_mul(pz->on_him_behind - v->behind, on_him);
    sc_fixed up = v->up + sc_mul(pz->on_him_up - v->up, on_him);
    c.eye = sc_v3(x - sc_mul(f.x, behind), up, z - sc_mul(f.z, behind));
    sc_vec3 d = sc_v3_sub(j, c.eye);
    sc_fixed pitch = sc_clamp(sc_elevation(d.y, sc_sqrt(sc_mul(d.x, d.x) + sc_mul(d.z, d.z))) - v->pitch_below, v->pitch_min, v->pitch_max);
    if (jumbo) {
        yaw = sc_turn_normalize(yaw + sc_mul(sc_turn_between(yaw, jumbo->yaw), jumbo->share));
        pitch = pitch + sc_mul(jumbo->pitch - pitch, jumbo->share);
        zoom = zoom + sc_mul(jumbo->zoom - zoom, jumbo->share);
    }
    c.yaw = yaw;
    c.pitch = pitch;
    c.target = sc_v3_add(c.eye, sc_v3_scaled(sc_direction(yaw, pitch), F(10.0)));
    sc_camera camera = {c.eye, v->tan_half_v, v->tan_half_v, SC_ONE};
    c.basis = sc_camera_basis_looking_at(&camera, c.target);
    c.half_width = sc_asr(p->picture.width, 1);
    c.half_height = sc_asr(p->picture.height, 1);
    c.tan_half = sc_mul(v->tan_half_v, zoom);
    c.focal = sc_div(c.half_height, c.tan_half);
    return c;
}

bool sc_turret_project(const sc_turret_camera *c, sc_vec3 p, sc_fixed *x, sc_fixed *y, sc_fixed *depth) {
    sc_vec3 v = sc_v3_sub(p, c->eye);
    sc_fixed fc = sc_v3_dot(v, c->basis.forward);
    if (!(SC_ONE <= fc)) {
        return false;
    }
    *x = c->half_width + sc_div(sc_mul(sc_v3_dot(v, c->basis.right), c->focal), fc);
    *y = c->half_height - sc_div(sc_mul(sc_v3_dot(v, c->basis.up), c->focal), fc);
    *depth = fc;
    return true;
}

bool sc_turret_point(const sc_turret_camera *c, sc_vec3 p, sc_picture_point *out) {
    sc_fixed x, y, depth;
    if (!sc_turret_project(c, p, &x, &y, &depth)) {
        return false;
    }
    *out = sc_pp(x, y);
    return true;
}

bool sc_turret_rect(const sc_turret_camera *c, sc_vec3 centre, sc_fixed radius, sc_picture_rect *out) {
    sc_fixed x, y, depth;
    if (!sc_turret_project(c, centre, &x, &y, &depth)) {
        return false;
    }
    sc_fixed r = sc_div(sc_mul(radius, c->focal), depth);
    sc_picture_rect rect = {x - r, y - r, r + r, r + r};
    *out = rect;
    return true;
}

sc_vec3 sc_turret_ray(const sc_turret_camera *c, sc_fixed x, sc_fixed y) {
    sc_vec3 d = sc_v3_add(sc_v3_add(c->basis.forward, sc_v3_scaled(c->basis.right, sc_div(x - c->half_width, c->focal))),
                          sc_v3_scaled(c->basis.up, sc_div(c->half_height - y, c->focal)));
    sc_fixed length = sc_sqrt(sc_v3_dot(d, d));
    return sc_v3(sc_div(d.x, length), sc_div(d.y, length), sc_div(d.z, length));
}

void sc_turret_compass(const sc_turret_camera *c, sc_fixed *right_x, sc_fixed *right_z, sc_fixed *forward_x, sc_fixed *forward_z) {
    sc_vec3 f = c->basis.forward;
    sc_fixed fl = sc_sqrt(sc_mul(f.x, f.x) + sc_mul(f.z, f.z));
    *right_x = c->basis.right.x;
    *right_z = c->basis.right.z;
    *forward_x = sc_div(f.x, fl);
    *forward_z = sc_div(f.z, fl);
}

sc_vec3 sc_kart_point(const sc_car *car, sc_fixed dx, sc_fixed dz, sc_fixed h) {
    sc_vec3 f = sc_forward(car->heading), r = sc_right(car->heading);
    return sc_v3(car->x + sc_mul(r.x, dx) + sc_mul(f.x, dz), h, car->z + sc_mul(r.z, dx) + sc_mul(f.z, dz));
}

void sc_bullpen_cart_on_picture_make(sc_bullpen_cart_on_picture *out, const sc_turret_camera *cam, const sc_car *car,
                                     const sc_bullpen_cart_parameters *h) {
    memset(out, 0, sizeof(*out));
    sc_fixed dzs[2] = {-h->wheel_back, h->wheel_front}, dxs[2] = {-h->wheel_side, h->wheel_side};
    int k = 0;
    for (int a = 0; a < 2; a++) {
        for (int b = 0; b < 2; b++, k++) {
            out->has_wheel[k] = sc_turret_rect(cam, sc_kart_point(car, dxs[b], dzs[a], h->wheel_height), h->wheel_radius, &out->wheels[k]);
        }
    }
    sc_fixed pipes[2] = {-h->pipe_side, h->pipe_side};
    for (int i = 0; i < 2; i++) {
        out->has_pipe[i] = sc_turret_point(cam, sc_kart_point(car, pipes[i], -h->pipe_back, h->pipe_height), &out->pipes[i]);
    }
}

// MARK: Fans

int sc_incident_caught_tick(const sc_incident *i) {
    bool caught = i->shot >= 0 && i->item == SC_ITEM_HOT_DOG
                  && (i->result == SC_SHOT_SERVED || i->result == SC_SHOT_UNWANTED || i->result == SC_SHOT_TOO_SOON);
    return caught ? i->shot : -1;
}

int sc_incident_crew_end(const sc_incident *i) {
    int caught = sc_incident_caught_tick(i);
    if (caught >= 0) {
        return caught + SC_INCIDENT_CREW_CATCH;
    }
    int reveal = i->start + SC_INCIDENT_CREW_REVEAL;
    return i->end > reveal ? i->end : reveal;
}

bool sc_incident_thought(const sc_incident *i, int tick, sc_thought_frame *out) {
    sc_fan_thought t = sc_fan_thought_make(i->figure, i->start, sc_incident_crew_end(i), i->start - i->beep, i->symbol);
    return sc_fan_thought_frame(&t, tick, out);
}

// MARK: The pitcher

static const sc_fielder fielders_all[SC_FIELDER_COUNT] = {
    {"catcher", SC_CATCHER_AT_PLATE, -1, 0, -98304, 65536, 36045},
    {"batter", SC_CATCHER_AT_PLATE, -1, -58982, -26214, 111411, 65536},
    {"umpire", SC_CATCHER_AT_PLATE, -1, 0, -170394, 104858, 65536},
    {"first baseman", SC_CATCHER_AT_BASE, SC_BASE_FIRST, 1238630, 1218970, 114688, 65536},
    {"second baseman", SC_CATCHER_AT_BASE, SC_BASE_SECOND, 393216, 2162688, 114688, 65536},
    {"shortstop", SC_CATCHER_AT_BASE, SC_BASE_SECOND, -393216, 2162688, 114688, 65536},
    {"third baseman", SC_CATCHER_AT_BASE, SC_BASE_THIRD, -1238630, 1218970, 114688, 65536},
    {"left fielder", SC_CATCHER_OUTFIELD, -1, -1966080, 5570560, 114688, 65536},
    {"center fielder", SC_CATCHER_OUTFIELD, -1, 0, 6684672, 114688, 65536},
    {"right fielder", SC_CATCHER_OUTFIELD, -1, 1966080, 5570560, 114688, 65536},
};

const sc_fielder *sc_fielders(void) { return fielders_all; }

sc_figure sc_fielder_figure(const sc_fielder *f, const sc_pitcher_parameters *pz) {
    sc_figure g = {f->x, 0, f->z, f->head_y, f->torso_y, pz->head_r, pz->torso_r};
    return g;
}

sc_vec3 sc_runner_spot(int base) {
    switch (base) {
        case SC_BASE_FIRST:
            return sc_v3(F(18.0), F(0.0), F(20.8));
        case SC_BASE_SECOND:
            return sc_v3(F(-1.4), F(0.0), F(37.4));
        default:
            return sc_v3(F(-17.9), F(0.0), F(18.0));
    }
}

int sc_runner_set(int index, int out[3]) {
    switch (index) {
        case 0:
            out[0] = SC_BASE_FIRST;
            return 1;
        case 1:
            out[0] = SC_BASE_SECOND;
            return 1;
        case 2:
            out[0] = SC_BASE_FIRST, out[1] = SC_BASE_SECOND;
            return 2;
        default:
            out[0] = SC_BASE_FIRST, out[1] = SC_BASE_THIRD;
            return 2;
    }
}

sc_figure sc_pitcher_figure(const sc_pitcher_parameters *pz) {
    sc_figure f = {pz->rubber.x, pz->rubber.y, pz->rubber.z, pz->rubber.y + pz->head.y, pz->rubber.y + pz->middle.y, pz->head_r, pz->torso_r};
    return f;
}

bool sc_near_figure(const sc_figure *f, sc_vec3 point, sc_fixed reach, sc_fixed ball_radius) {
    sc_vec3 centres[2] = {sc_figure_head(f), sc_figure_torso(f)};
    sc_fixed radii[2] = {f->head_r + ball_radius, f->torso_r + reach + ball_radius};
    for (int i = 0; i < 2; i++) {
        sc_vec3 d = sc_v3_sub(point, centres[i]);
        if (sc_v3_dot(d, d) <= sc_mul(radii[i], radii[i])) {
            return true;
        }
    }
    return false;
}

bool sc_within_steps(const sc_figure *f, sc_vec3 point, sc_fixed steps, sc_fixed height) {
    sc_fixed dx = point.x - f->x, dz = point.z - f->z;
    return point.y - f->base <= height && sc_mul(dx, dx) + sc_mul(dz, dz) <= sc_mul(steps, steps);
}

// MARK: Jumbotron

sc_whaley_observation sc_whaley_observation_default(void) {
    sc_whaley_observation o;
    memset(&o, 0, sizeof(o));
    o.number = 1;
    return o;
}

int sc_whaley_event_integers(const sc_whaley_event *e, int64_t out[5]) {
    out[0] = e->kind;
    if (e->kind != SC_WHALEY_BUBBLE_CONTACT) {
        return 1;
    }
    out[1] = e->id;
    out[2] = e->remaining_uses;
    out[3] = e->popped ? 1 : 0;
    out[4] = e->bounced ? 1 : 0;
    return 5;
}

void sc_screen_geometry_make(sc_screen_geometry *s, const sc_stadium_parameters *p) {
    const sc_whaley_parameters *w = &p->ride.whaley;
    sc_vec3 j = p->jumbotron;
    sc_ground centre = sc_field_centre();
    sc_fixed tx = centre.x - j.x, tz = centre.z - j.z;
    sc_fixed length = sc_sqrt(sc_mul(tx, tx) + sc_mul(tz, tz));
    s->normal = sc_v3(sc_div(tx, length), 0, sc_div(tz, length));
    s->right = sc_right(sc_bearing(-s->normal.x, -s->normal.z));
    s->face = sc_v3(j.x + sc_mul(s->normal.x, w->face), j.y, j.z + sc_mul(s->normal.z, w->face));
    s->half_width = sc_asr(p->jumbotron_width, 1);
    s->half_height = sc_asr(p->jumbotron_height, 1);
    s->pixels_per_metre = sc_div(sc_shl(w->screen_width, 16), p->jumbotron_width);
    s->metres_per_pixel = sc_div(p->jumbotron_width, sc_shl(w->screen_width, 16));
}

void sc_screen_corners(const sc_screen_geometry *s, sc_vec3 out[4]) {
    static const int signs[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
    for (int i = 0; i < 4; i++) {
        sc_vec3 across = sc_v3_scaled(s->right, sc_muli(s->half_width, signs[i][0]));
        sc_vec3 up = sc_v3(0, sc_muli(s->half_height, signs[i][1]), 0);
        out[i] = sc_v3_add(sc_v3_add(s->face, across), up);
    }
}

// MARK: The interlude and the water

sc_jumbo_aim sc_interlude_aim(const sc_interlude *i, int ticks) {
    bool turning = i->phase == SC_INTERLUDE_TURNING_IN || i->phase == SC_INTERLUDE_TURNING_BACK;
    sc_jumbo_aim a = {turning ? sc_ease(i->k, ticks) : SC_ONE, i->yaw, i->pitch, i->zoom};
    return a;
}

double sc_water_spray_progress(const sc_water_spray *w, int tick) {
    int age = tick - w->start_tick;
    if (!(age >= 0 && age < SC_WATER_SPRAY_TICKS)) {
        return -1;
    }
    return (double)age / (double)SC_WATER_SPRAY_TICKS;
}

double sc_water_lens_strength(const sc_water_spray *w, int tick) {
    int age = tick - sc_water_impact_tick(w);
    if (!(age >= 0 && age < SC_WATER_WET_TICKS)) {
        return 0;
    }
    double remaining = 1 - (double)age / (double)SC_WATER_WET_TICKS;
    return remaining * remaining;
}

// MARK: Events

int sc_ride_event_code(const sc_ride_event *e, int64_t out[8]) {
    int n = 0;
    out[n++] = e->kind;
    switch (e->kind) {
        case SC_EVENT_BUBBLE:
            out[n++] = e->id, out[n++] = e->pipe, out[n++] = e->x, out[n++] = e->y;
            break;
        case SC_EVENT_GRABBED:
        case SC_EVENT_RELEASED:
        case SC_EVENT_POPPED:
        case SC_EVENT_LOCKED:
        case SC_EVENT_CAPTURED:
            out[n++] = e->id;
            break;
        case SC_EVENT_HOP:
            out[n++] = e->wheel, out[n++] = e->bubble, out[n++] = e->flag ? 1 : 0;
            break;
        case SC_EVENT_BEEP:
            out[n++] = e->figure, out[n++] = e->flag ? 1 : 0;
            break;
        case SC_EVENT_UNLOCKED:
            break;
        case SC_EVENT_FIRED:
            out[n++] = e->item, out[n++] = e->figure, out[n++] = e->part, out[n++] = e->distance;
            break;
        case SC_EVENT_RESULT:
        case SC_EVENT_LAP:
        case SC_EVENT_REPEAT:
        case SC_EVENT_TURNAROUND:
        case SC_EVENT_CREW:
            out[n++] = e->value;
            break;
        case SC_EVENT_THROWN:
            out[n++] = e->how, out[n++] = e->speed, out[n++] = e->way;
            break;
        case SC_EVENT_FIELDED:
            out[n++] = e->who, out[n++] = e->by, out[n++] = e->base, out[n++] = e->outcome;
            break;
        case SC_EVENT_BALK:
            out[n++] = e->outcome, out[n++] = e->points, out[n++] = e->until;
            break;
        case SC_EVENT_NEW_BALL:
            out[n++] = e->runner_count;
            for (int i = 0; i < e->runner_count; i++) {
                out[n++] = e->runners[i];
            }
            break;
        case SC_EVENT_PARKED:
            out[n++] = e->flag ? 1 : 0;
            break;
        case SC_EVENT_ZOOM:
            out[n++] = e->flag ? 1 : 0, out[n++] = e->bubble;
            break;
        case SC_EVENT_INTERLUDE:
            out[n++] = e->flag ? 1 : 0, out[n++] = e->fan, out[n++] = e->number;
            break;
    }
    return n;
}
