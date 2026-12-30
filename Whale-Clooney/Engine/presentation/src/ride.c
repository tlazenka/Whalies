// RideRig (StadiumKit/Model/RideRig.swift): the picture map, the bubbles as drawn, the aiming ring and the final use's
// broken ring, a wheel's hop, the barrel's pitch, the cart's fade, the beat's glow, what the board shows, the phone's
// offset, the menu's tally and where Whaley looks, ported line by line.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"
#include "stadium/deliveries.h"
#include "stadium/presentation.h"

// MARK: PictureMap

sc_picture_map sc_picture_map_make(const sc_picture_parameters *picture, float view_w, float view_h) {
    double h = sc_fixed_to_double(picture->height);
    sc_picture_map m;
    m.scale = view_h > 0 && h > 0 ? (double)view_h / h : 1;
    m.offset_x = (double)view_w / 2 - sc_fixed_to_double(picture->width) / 2 * m.scale;
    m.offset_y = 0;
    return m;
}

void sc_picture_map_view(const sc_picture_map *m, sc_fixed x, sc_fixed y, double *vx, double *vy) {
    *vx = m->offset_x + sc_fixed_to_double(x) * m->scale;
    *vy = m->offset_y + sc_fixed_to_double(y) * m->scale;
}

void sc_picture_map_picture(const sc_picture_map *m, double vx, double vy, sc_fixed *x, sc_fixed *y) {
    *x = sc_fixed_from_double((vx - m->offset_x) / m->scale);
    *y = sc_fixed_from_double((vy - m->offset_y) / m->scale);
}

double sc_picture_map_length(const sc_picture_map *m, sc_fixed v) { return sc_fixed_to_double(v) * m->scale; }

// MARK: The bubbles

const sc_incident *sc_ride_live(const sc_snapshot *s) {
    return s->ride.has_incident && sc_incident_is_live(&s->ride.incident) ? &s->ride.incident : NULL;
}

int sc_ride_reticle(const sc_snapshot *s) {
    const sc_incident *inc = sc_ride_live(s);
    // On the board the bubble is for Whaley. A fan's request waits until the camera is back.
    if (!inc || s->ride.jumbo.has_zoom) {
        return -1;
    }
    if (inc->locked >= 0) {
        return inc->locked;
    }
    for (int i = 0; i < s->ride.bubble_count; i++) {
        if (s->ride.bubbles[i].is_frozen && s->ride.bubbles[i].is_being_moved) {
            return s->ride.bubbles[i].id;
        }
    }
    return -1;
}

const sc_incident *sc_ride_crew_doll(const sc_snapshot *s) {
    return s->ride.has_incident && sc_incident_on_jumbotron(&s->ride.incident, s->tick) ? &s->ride.incident : NULL;
}

int sc_ride_bubbles(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_picture_map *m, sc_bubble_mark *out, int cap) {
    int reticle = sc_ride_reticle(s);
    const sc_incident *inc = sc_ride_live(s);
    int n = 0;
    for (int i = 0; i < s->ride.bubble_count && n < cap; i++) {
        const sc_bubble *b = &s->ride.bubbles[i];
        bool is_reticle = reticle >= 0 && b->id == reticle;
        sc_bubble_mark *k = &out[n++];
        k->id = b->id;
        sc_picture_map_view(m, b->x, b->y, &k->x, &k->y);
        k->radius = sc_picture_map_length(m, sc_bubble_size(b, &p->ride.bubbles)) / 2;
        k->tint = sc_bubble_tint(b);
        k->held = b->is_being_moved;
        k->frozen = b->is_frozen;
        k->has_aim = is_reticle && inc;
        k->aim = k->has_aim ? sc_fixed_to_double(inc->aim) : 0;
        k->locked = is_reticle && inc && inc->locked == b->id;
        k->final_use = k->tint == 1;
    }
    return n;
}

double sc_ride_film_rate(double aim) { return 2 + 6 * dmin(1, dmax(0, aim)); }

double sc_ride_film_glow(double phase) { return 0.5 + 0.5 * cos(2 * M_PI * phase); }

sc_ring_style sc_ride_ring_style(double aim, bool locked, double glow, bool reduced_motion) {
    sc_ring_style r;
    if (locked) {
        r.width = 6, r.level = 1, r.turn = 0;
    } else if (reduced_motion) {
        r.width = 2 + 4 * (0.4 + 0.6 * dmin(1, dmax(0, aim))), r.level = 1, r.turn = 0;
    } else {
        r.width = 2 + 4 * glow * (0.4 + 0.6 * aim), r.level = 0.35 + 0.65 * glow, r.turn = 2;
    }
    return r;
}

void sc_ride_final_use_points(double cx, double cy, double radius, int segments, double *xs, double *ys) {
    double start = SC_FINAL_USE_BREAK_CENTRE + SC_FINAL_USE_BREAK_WIDTH / 2, sweep = 360 - SC_FINAL_USE_BREAK_WIDTH;
    for (int k = 0; k <= segments; k++) {
        double a = (start + sweep * (double)k / (double)segments) * M_PI / 180;
        xs[k] = cx + radius * cos(a);
        ys[k] = cy + radius * sin(a);
    }
}

// MARK: The cart

float sc_ride_hop_lift(int left, int ticks) {
    if (!(left > 0 && ticks > 0)) {
        return 0;
    }
    return (float)sin(M_PI * (double)(ticks - left) / (double)ticks) * 0.35f;
}

float sc_ride_barrel_pitch(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_figure *figures, int figure_count) {
    sc_v3f from = sc_camera_muzzle(&s->car, p);
    sc_v3f to = sc_scene(p->jumbotron);
    const sc_incident *inc = sc_ride_live(s);
    if (inc && inc->locked >= 0 && inc->figure >= 0 && inc->figure < figure_count) {
        to = sc_scene(sc_figure_head(&figures[inc->figure]));
    }
    sc_v3f d = sub(to, from);
    return atan2f(d.y, sqrtf(d.x * d.x + d.z * d.z));
}

double sc_ride_cart_opacity(const sc_snapshot *s) { return 1 - (1 - SC_CART_DIMMED) * dmin(1, dmax(0, sc_fixed_to_double(s->ride.pitcher.fade))); }

double sc_ride_beat_glow(const sc_snapshot *s) {
    double frac = (double)(s->ride.beat_phase & 0xFFFF) / 65536;
    return dmax(0, 1 - frac * 4);
}

bool sc_ride_showing_result(const sc_snapshot *s, const sc_stadium_parameters *p) {
    return s->ride.has_last_result && s->tick - s->ride.last_result_tick < p->ride.alarm.result_shown;
}

const char *sc_ride_balk_call(const sc_snapshot *s, const sc_stadium_parameters *p) {
    (void)p;
    if (!s->ride.has_last_throw || !sc_outcome_rule(s->ride.last_throw.outcome) || s->tick < s->ride.last_throw_tick ||
        s->tick - s->ride.last_throw_tick >= SC_BALK_DISPLAY_TICKS) {
        return NULL;
    }
    // The scoreboard uses the shorter call. Recorded play and rule reports keep the full headline.
    int outcome = s->ride.last_throw.outcome;
    return outcome == SC_OUTCOME_NO_BALL ? "NO BALL ON RUBBER" : sc_outcome_headline(outcome);
}

const char *sc_board_split_call(const sc_snapshot *s, const sc_stadium_parameters *p, int shows) {
    (void)shows;
    return s->ride.interlude.has_on ? NULL : sc_ride_balk_call(s, p);
}

// MARK: The interlude

/// Cameras.inHold and outHold: the ride's view holds while its bubbles fade out and back in.
#define IN_HOLD 6
#define OUT_HOLD 8
/// RideRig.phoneRise and phoneDrop, ticks.
#define PHONE_RISE 10
#define PHONE_DROP 8

double sc_ride_interlude_share(const sc_snapshot *s, const sc_stadium_parameters *p) {
    (void)p;
    if (!s->ride.interlude.has_on) {
        return 0;
    }
    const sc_interlude *i = &s->ride.interlude.on;
    switch (i->phase) {
    case SC_INTERLUDE_TURNING_IN:
        return (double)sc_smoothstep((double)i->k / (double)IN_HOLD);
    case SC_INTERLUDE_TURNING_BACK:
        return (double)sc_smoothstep((double)i->k / (double)OUT_HOLD);
    default:
        return 1;
    }
}

bool sc_ride_phone_down(const sc_snapshot *s, const sc_stadium_parameters *p, double *out) {
    if (!s->ride.interlude.has_on) {
        return false;
    }
    const sc_interlude *i = &s->ride.interlude.on;
    const sc_interlude_parameters *il = &p->ride.interlude;
    switch (i->phase) {
    case SC_INTERLUDE_TURNING_IN:
        *out = 1 - (double)sc_smoothstep((double)(i->k - (il->turn_ticks - PHONE_RISE)) / (double)PHONE_RISE);
        break;
    case SC_INTERLUDE_BROWSING:
        *out = 0;
        break;
    case SC_INTERLUDE_CATCH_WATCHED:
        *out = (double)sc_smoothstep((double)(il->hold_ticks - i->left) / (double)PHONE_DROP);
        break;
    default:
        *out = 1;
        break;
    }
    return true;
}

// MARK: The board

const char *sc_board_shows_name(int shows) {
    static const char *const names[] = {"crew", "ball", "pitcher", "fan", "whaley", "result", "board"};
    return shows >= 0 && shows < (int)SC_COUNT(names) ? names[shows] : "?";
}

int sc_ride_jumbotron(const sc_snapshot *s, const sc_stadium_parameters *p, bool *has_result, sc_alarm_result *result) {
    *has_result = false;
    const sc_incident *inc = sc_ride_crew_doll(s);
    if (inc && sc_shows_fan(s->ride.pitcher.crew, true, s->ride.jumbo.has_zoom)) {
        if (!sc_incident_is_live(inc) && s->ride.has_last_result) {
            *has_result = true;
            *result = s->ride.last_result;
        }
        return SC_BOARD_CREW;
    }
    switch (s->ride.pitcher.crew) {
    case SC_CREW_BALL:
        return SC_BOARD_BALL;
    case SC_CREW_PITCHER:
        return SC_BOARD_PITCHER;
    case SC_CREW_FAN:
        return SC_BOARD_FAN;
    default:
        break;
    }
    if (s->ride.whaley.shown) {
        if (sc_ride_showing_result(s, p) && s->ride.has_last_result) {
            *has_result = true;
            *result = s->ride.last_result;
        }
        return SC_BOARD_WHALEY;
    }
    if (sc_ride_showing_result(s, p) && s->ride.has_last_result) {
        *has_result = true;
        *result = s->ride.last_result;
        return SC_BOARD_RESULT;
    }
    return SC_BOARD_BOARD;
}

// MARK: The menu

int sc_ride_menu_tally(const sc_snapshot *s, const sc_stadium_parameters *p, sc_menu_line out[5]) {
    const sc_ride_snapshot *r = &s->ride;
    const sc_ride_tally *t = &r->tally;
    int n = 0;
    if (sc_ride_live(s)) {
        snprintf(out[n].text, sizeof out[n].text, "A fan is choosing");
        out[n++].symbol = "exclamationmark.circle";
    }
    char streak[16] = "";
    if (r->streak > 1) {
        // " ×n", U+00D7 in UTF-8.
        snprintf(streak, sizeof streak, " \xC3\x97%d", p->ride.beat.streak_cap < r->streak ? p->ride.beat.streak_cap : r->streak);
    }
    snprintf(out[n].text, sizeof out[n].text, "Points %d%s", t->points, streak);
    out[n++].symbol = "music.note";
    if (t->balks > 0) {
        snprintf(out[n].text, sizeof out[n].text, "Balks %d", t->balks);
        out[n++].symbol = "baseball";
    }
    snprintf(out[n].text, sizeof out[n].text, "Called right %d", t->served + t->held_fire);
    out[n++].symbol = "checkmark.circle.fill";
    snprintf(out[n].text, sizeof out[n].text, "Called wrong %d", t->wrong);
    out[n++].symbol = "xmark.circle";
    return n;
}

const char *sc_ride_debug_title(int state) {
    static const char *const titles[5] = {"Normal", "Hot dog cannon", "Whaley 2D", "Balk", "Interlude"};
    return state >= 0 && state < 5 ? titles[state] : "";
}

// MARK: Whaley's aim

bool sc_ride_whaley_aim(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_figure *figures, int figure_count,
                        const struct sc_flight *flight, sc_v3f *out) {
    // A fired shot owns the gaze until its last projectile arrives, even after the reticle resolves.
    if (flight && sc_flight_active_age(flight, s->tick) >= 0) {
        *out = flight->to;
        return true;
    }
    if (s->ride.interlude.has_on || s->ride.jumbo.has_zoom) {
        return false;
    }
    const sc_incident *inc = sc_ride_live(s);
    int id = sc_ride_reticle(s);
    if (!inc || id < 0) {
        return false;
    }
    const sc_bubble *bubble = NULL;
    for (int i = 0; i < s->ride.bubble_count && !bubble; i++) {
        if (s->ride.bubbles[i].id == id) {
            bubble = &s->ride.bubbles[i];
        }
    }
    if (!bubble || inc->figure < 0 || inc->figure >= figure_count || !(p->picture.width > 0) || !(p->picture.height > 0) ||
        !(p->ride.view.tan_half_v > 0) || !(s->ride.zoom > 0)) {
        return false;
    }
    sc_v3f head = sc_scene(sc_figure_head(&figures[inc->figure]));
    if (!finite3(head)) {
        return false;
    }
    if (inc->locked == id) {
        *out = head;
        return true;
    }
    // The firing ray in the picture's points, so the aim and the shot agree.
    if (!(sc_mul(p->ride.view.tan_half_v, s->ride.zoom) > 0)) {
        return false;
    }
    sc_turret_camera camera = sc_turret_camera_make(s->car.x, s->car.z, p, s->ride.zoom, s->ride.pitcher.fade, NULL);
    if (!(camera.focal > 0)) {
        return false;
    }
    sc_v3f eye = sc_scene(camera.eye);
    sc_v3f ray = sc_scene(sc_turret_ray(&camera, bubble->x, bubble->y));
    sc_v3f forward = sc_scene(camera.basis.forward);
    if (!finite3(eye) || !finite3(ray) || !finite3(forward)) {
        return false;
    }
    float along = dot(ray, forward);
    if (!isfinite(along) || !(along > 0.0001f)) {
        return false;
    }
    float depth = dot(sub(head, eye), forward);
    // A fan behind the camera has no depth plane to use: look 60 m ahead instead.
    float distance = isfinite(depth) && depth > 0.01f ? depth / along : 60;
    sc_v3f target = add(eye, mul(ray, distance));
    if (!(isfinite(distance) && distance > 0 && finite3(target))) {
        return false;
    }
    *out = target;
    return true;
}
