// StadiumGame: Game.swift. Stadium owns its simulation; Whaley outcomes arrive as recorded native observations.

#include "stadium/game.h"

#include <stdlib.h>
#include <string.h>

// MARK: Storage

#define GROW(ptr, count, capacity)                                                \
    do {                                                                          \
        if ((count) >= (capacity)) {                                              \
            int next_capacity = (capacity) ? (capacity) * 2 : 8;                  \
            void *grown = realloc((ptr), sizeof(*(ptr)) * (size_t)next_capacity); \
            if (!grown) {                                                         \
                abort();                                                          \
            }                                                                     \
            (ptr) = grown;                                                        \
            (capacity) = next_capacity;                                           \
        }                                                                         \
    } while (0)

static sc_ride_event *push_event(sc_game *g, sc_ride_event_kind kind) {
    GROW(g->events, g->event_count, g->event_capacity);
    sc_ride_event *e = &g->events[g->event_count++];
    memset(e, 0, sizeof(*e));
    e->kind = kind;
    return e;
}

static void event_id(sc_game *g, sc_ride_event_kind kind, int id) { push_event(g, kind)->id = id; }

static void event_value(sc_game *g, sc_ride_event_kind kind, int value) { push_event(g, kind)->value = value; }

static void push_track(sc_bubble *b, const sc_bubble_action *actions, int count) {
    GROW(b->tracks, b->track_count, b->track_capacity);
    sc_bubble_track *t = &b->tracks[b->track_count++];
    memset(t, 0, sizeof(*t));
    t->count = count;
    memcpy(t->actions, actions, sizeof(sc_bubble_action) * (size_t)count);
}

static sc_bubble_action scale_action(sc_fixed to) {
    sc_bubble_action a;
    memset(&a, 0, sizeof(a));
    a.kind = SC_ACTION_SCALE;
    a.to = to;
    return a;
}

static sc_bubble_action move_action(sc_fixed to_x, sc_fixed to_y) {
    sc_bubble_action a;
    memset(&a, 0, sizeof(a));
    a.kind = SC_ACTION_MOVE;
    a.to = to_x;
    a.to_y = to_y;
    return a;
}

static sc_bubble_action callback_action(int callback) {
    sc_bubble_action a;
    memset(&a, 0, sizeof(a));
    a.kind = SC_ACTION_CALLBACK;
    a.callback = callback;
    return a;
}

static int bubble_index(const sc_game *g, int id) {
    for (int i = 0; i < g->bubble_count; i++) {
        if (g->bubbles[i].id == id) {
            return i;
        }
    }
    return -1;
}

static void remove_bubble_at(sc_game *g, int i) {
    free(g->bubbles[i].tracks);
    memmove(&g->bubbles[i], &g->bubbles[i + 1], sizeof(sc_bubble) * (size_t)(g->bubble_count - i - 1));
    g->bubble_count--;
}

static void remove_bubble(sc_game *g, int id) {
    int i = bubble_index(g, id);
    if (i >= 0) {
        remove_bubble_at(g, i);
    }
}

static void add_touching(sc_touching **list, int *count, int *capacity, sc_touching pair) {
    GROW(*list, *count, *capacity);
    (*list)[(*count)++] = pair;
}

static bool has_touching(const sc_touching *list, int count, sc_touching pair) {
    for (int i = 0; i < count; i++) {
        if (list[i].bubble == pair.bubble && list[i].wheel == pair.wheel) {
            return true;
        }
    }
    return false;
}

// MARK: Construction

void sc_game_init(sc_game *g, const sc_stadium_parameters *p) {
    memset(g, 0, sizeof(*g));
    g->parameters = *p;
    sc_stadium_kart(&g->parameters, &g->kart);
    sc_track_init_parameters(&g->track, &g->kart);
    sc_car_init(&g->car, &g->kart, &g->track);
    g->figure_count = sc_stands_figures(&g->parameters.stands, NULL, 0);
    g->figures = calloc((size_t)(g->figure_count > 0 ? g->figure_count : 1), sizeof(sc_figure));
    sc_stands_figures(&g->parameters.stands, g->figures, g->figure_count);
    sc_crowd_init(&g->crowd, g->figure_count, &g->parameters.crowd);
    g->caught = calloc((size_t)(g->figure_count > 0 ? g->figure_count : 1), sizeof(bool));
    g->cannon_catcher = -1;
    g->rng = sc_rng_seeded(p->seed);
    g->next_bubble_id = 1;
    g->current_x = -SC_ONE;
    g->current_y = -SC_ONE;
    g->tempo = p->ride.beat.slow_bpm;
    g->last_beat = -1;
    const sc_alarm_parameters *a = &p->ride.alarm;
    g->next_alarm = (int)sc_rng_between(&g->rng, a->first_lo, a->first_hi);
    g->last_result_tick = -1;
    g->last_progress = g->car.progress;
    g->zoom = SC_ONE;
    g->crew = SC_CREW_FREE;
    g->pitcher_rng = sc_rng_seeded(p->seed + 1000000);
    g->runner_count = sc_runner_set((int)sc_rng_below(&g->pitcher_rng, SC_RUNNER_SETS), g->runners);
    g->ball.state = SC_BALL_TOSSING;
    g->ball.bubble = -1;
    g->attention_from = -1;
    g->attention_until = -1;
    g->last_throw_tick = -1;
    g->repeat_state = SC_REPEAT_OFF;
    g->direction = 1;
    g->unwrapped = g->car.progress;
    g->whaley = sc_whaley_observation_default();
    g->whaley_sequence = -1;
    sc_screen_geometry_make(&g->screen, &g->parameters);
    g->interlude_next = p->ride.interlude.at;
    g->water.round = 1;
    sc_digest init = SC_DIGEST_INIT;
    g->digest = init;
    g->ball.pos = sc_game_toss_point(g, 0);
}

void sc_game_free(sc_game *g) {
    for (int i = 0; i < g->bubble_count; i++) {
        free(g->bubbles[i].tracks);
    }
    free(g->bubbles);
    free(g->figures);
    sc_crowd_free(&g->crowd);
    free(g->caught);
    free(g->touching);
    free(g->balks);
    free(g->whaley_session_id);
    free(g->whaley_over);
    free(g->whaley_events);
    free(g->events);
    memset(g, 0, sizeof(*g));
}

// MARK: Queries

bool sc_game_jumbo_aim(const sc_game *g, sc_jumbo_aim *out) {
    if (!g->has_jumbo) {
        return false;
    }
    *out = sc_jumbo_zoom_aim(&g->jumbo, g->parameters.ride.whaley.zoom_ticks);
    return true;
}

bool sc_game_interlude_aim(const sc_game *g, sc_jumbo_aim *out) {
    if (!g->has_interlude) {
        return false;
    }
    *out = sc_interlude_aim(&g->interlude, g->parameters.ride.interlude.turn_ticks);
    return true;
}

sc_turret_camera sc_game_camera(const sc_game *g) {
    sc_jumbo_aim aim;
    bool has = sc_game_jumbo_aim(g, &aim) || sc_game_interlude_aim(g, &aim);
    return sc_turret_camera_make(g->car.x, g->car.z, &g->parameters, g->zoom, g->fade, has ? &aim : NULL);
}

sc_turret_camera sc_game_base_camera(const sc_game *g) { return sc_turret_camera_make(g->car.x, g->car.z, &g->parameters, SC_ONE, 0, NULL); }

bool sc_game_is_in_garden(const sc_game *g, int figure) {
    return sc_garden_contains(&g->parameters.ride.garden, figure, g->parameters.stands.seats);
}

int sc_game_phase(const sc_game *g, int figure, int tick) {
    for (int k = 0; k < g->thought_count; k++) {
        if (g->thoughts[k].figure == figure && !g->called[k]) {
            int phase = sc_fan_thought_phase(&g->thoughts[k], tick);
            if (phase >= 0) {
                return phase;
            }
        }
    }
    return -1;
}

const sc_bubble *sc_game_held_bubble(const sc_game *g) {
    for (int i = 0; i < g->bubble_count; i++) {
        if (g->bubbles[i].is_frozen && g->bubbles[i].is_being_moved) {
            return &g->bubbles[i];
        }
    }
    return NULL;
}

const sc_bubble *sc_game_bubble(const sc_game *g, int id) {
    int i = bubble_index(g, id);
    return i >= 0 ? &g->bubbles[i] : NULL;
}

sc_vec3 sc_game_toss_point(const sc_game *g, int t) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    int64_t k = sc_floor_mod((int64_t)t - g->toss_start, (int64_t)pz->toss_air + pz->toss_held);
    sc_vec3 glove = pz->glove;
    if (k < pz->toss_air) {
        sc_fixed tau = sc_div(sc_shl(k, 16), sc_shl(pz->toss_air, 16));
        sc_fixed rise = sc_mul(sc_mul(sc_shl(pz->toss_height, 2), tau), SC_ONE - tau);
        glove.y += rise;
    }
    return sc_pitcher_point(pz, glove);
}

bool sc_game_ball_on_picture(const sc_game *g, const sc_turret_camera *cam, sc_picture_point *out) {
    return sc_turret_point(cam, g->ball.pos, out);
}

bool sc_game_pitcher_in_view(const sc_game *g, const sc_turret_camera *cam) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    sc_fixed x, y, depth;
    if (!sc_turret_project(cam, sc_pitcher_point(pz, pz->middle), &x, &y, &depth)) {
        return false;
    }
    return 0 <= x && x <= g->parameters.picture.width && 0 <= y && y <= g->parameters.picture.height;
}

bool sc_game_kart_in_quadrant(const sc_game *g) {
    const sc_fixed *q = g->parameters.ride.whaley.quadrant;
    sc_ground c = sc_field_centre();
    sc_fixed b = sc_bearing(g->car.x - c.x, g->car.z - c.z);
    return q[0] <= b && b <= q[1];
}

bool sc_game_plane_cast(const sc_game *g, const sc_turret_camera *cam, sc_fixed x, sc_fixed y, sc_fixed *u, sc_fixed *v, sc_fixed *depth) {
    const sc_screen_geometry *s = &g->screen;
    sc_vec3 d = sc_turret_ray(cam, x, y);
    sc_fixed denom = sc_v3_dot(d, s->normal);
    if (!(denom < 0)) {
        return false;
    }
    sc_fixed t = sc_div(sc_v3_dot(sc_v3_sub(s->face, cam->eye), s->normal), denom);
    if (!(t > SC_ONE)) {
        return false;
    }
    sc_vec3 hit = sc_v3_add(cam->eye, sc_v3_scaled(d, t));
    sc_vec3 rel = sc_v3_sub(hit, s->face);
    *u = sc_v3_dot(rel, s->right);
    *v = rel.y;
    *depth = sc_v3_dot(sc_v3_sub(hit, cam->eye), cam->basis.forward);
    return true;
}

bool sc_game_screen_cast(const sc_game *g, const sc_turret_camera *cam, sc_fixed x, sc_fixed y, sc_fixed *u, sc_fixed *v, sc_fixed *depth) {
    sc_fixed cu, cv, cd;
    if (!sc_game_plane_cast(g, cam, x, y, &cu, &cv, &cd)) {
        return false;
    }
    if (!(sc_abs(cu) <= g->screen.half_width && sc_abs(cv) <= g->screen.half_height)) {
        return false;
    }
    *u = cu;
    *v = cv;
    *depth = cd;
    return true;
}

void sc_game_screen_spot(const sc_game *g, sc_fixed u, sc_fixed v, sc_fixed *x, sc_fixed *y) {
    const sc_screen_geometry *s = &g->screen;
    *x = sc_mul(u + s->half_width, s->pixels_per_metre);
    *y = sc_mul(v + s->half_height, s->pixels_per_metre);
}

sc_vec3 sc_game_screen_world(const sc_game *g, sc_fixed lx, sc_fixed ly) {
    const sc_screen_geometry *s = &g->screen;
    sc_fixed u = sc_mul(lx + g->whaley.layer.x, s->metres_per_pixel) - s->half_width;
    sc_fixed v = sc_mul(ly + g->whaley.layer.y, s->metres_per_pixel) - s->half_height;
    return sc_v3_add(sc_v3_add(s->face, sc_v3_scaled(s->right, u)), sc_v3(0, v, 0));
}

bool sc_game_screen_point(const sc_game *g, const sc_turret_camera *cam, sc_fixed lx, sc_fixed ly, sc_picture_point *out) {
    return sc_turret_point(cam, sc_game_screen_world(g, lx, ly), out);
}

sc_whaley_snapshot sc_game_whaley_snapshot(const sc_game *g) {
    sc_whaley_snapshot s = {g->in_quadrant, g->whaley_shown, g->whaley_engaged, g->whaley_over_count, g->whaley_over,
                            g->whaley_event_count, g->whaley_events, g->whaley};
    return s;
}

// MARK: The repeat toggle

static sc_fixed interlude_point(const sc_game *g, sc_fixed u) {
    sc_fixed at = g->parameters.ride.interlude.at, total = sc_track_total(&g->track);
    if (u < at) {
        return at;
    }
    return at + sc_muli(total, sc_floor_div(u - at, total) + 1);
}

static void start_turnaround(sc_game *g) {
    g->direction = -g->direction;
    g->turning = SC_TURN / 2;
    event_value(g, SC_EVENT_TURNAROUND, g->direction);
}

const sc_stretch *sc_repeat_stretch(const sc_repeat_parameters *rp, int state) {
    switch (state) {
        case SC_REPEAT_CANNON:
            return &rp->cannon;
        case SC_REPEAT_WHALEY:
            return &rp->whaley;
        case SC_REPEAT_PITCHER:
            return &rp->pitcher;
        default:
            return NULL;
    }
}

bool sc_repeat_spot(const sc_repeat_parameters *rp, int state, sc_fixed *spot) {
    switch (state) {
        case SC_REPEAT_CANNON:
            *spot = rp->spots.cannon;
            return true;
        case SC_REPEAT_WHALEY:
            *spot = rp->spots.whaley;
            return true;
        case SC_REPEAT_PITCHER:
            *spot = rp->spots.pitcher;
            return true;
        case SC_REPEAT_INTERLUDE:
            *spot = rp->spots.interlude;
            return true;
        default:
            return false;
    }
}

/// Choose the stretch containing the kart, or its next instance ahead.
static void place_stretch(sc_game *g) {
    const sc_stretch *s = sc_repeat_stretch(&g->parameters.ride.repeat, g->repeat_state);
    if (!s) {
        return;
    }
    sc_fixed lo = s->values[0], hi = s->values[1];
    sc_fixed total = sc_track_total(&g->track);
    int64_t k = sc_floor_div(g->unwrapped - lo, total);
    if (g->unwrapped > hi + sc_muli(total, k)) {
        k += 1;
    }
    g->repeat_lo = lo + sc_muli(total, k);
    g->repeat_hi = hi + sc_muli(total, k);
}

/// Changing modes while driving backward first turns the kart forward.
static void set_repeat(sc_game *g, int state) {
    if (state == g->repeat_state) {
        return;
    }
    g->repeat_state = state;
    g->repeat_ever = true;
    event_value(g, SC_EVENT_REPEAT, state);
    if (g->direction < 0) {
        start_turnaround(g);
    }
    g->interlude_pending = false;
    if (state == SC_REPEAT_OFF) {
        g->interlude_next = interlude_point(g, g->unwrapped);
        return;
    }
    if (state == SC_REPEAT_INTERLUDE) {
        g->interlude_gap_until = g->tick;
        return;
    }
    place_stretch(g);
}

static void set_parked(sc_game *g, bool on) {
    if (on == g->parked) {
        return;
    }
    g->parked = on;
    g->parked_ever = true;
    push_event(g, SC_EVENT_PARKED)->flag = on;
}

/// Repositioning is not driving and must not count a lap.
static void place_car(sc_game *g, sc_fixed s) {
    sc_ground at = sc_track_point(&g->track, s), along = sc_track_direction(&g->track, s);
    g->car.x = at.x;
    g->car.z = at.z;
    g->car.heading = sc_bearing(along.x, along.z);
    g->car.yaw_rate = 0;
    g->car.speed = 0;
    sc_track_location l = sc_track_locate(&g->track, g->car.x, g->car.z);
    g->car.progress = l.progress;
    g->car.offset = l.offset;
    g->car.side = l.side;
    g->car.segment = l.segment;
    g->car.off_track = g->car.offset > g->kart.road_half;
    g->last_progress = g->car.progress;
    g->unwrapped = sc_muli(sc_track_total(&g->track), g->lap) + g->car.progress;
}

static void settle_hold(sc_game *g) {
    sc_fixed spot = 0;
    bool has = g->parked && sc_repeat_spot(&g->parameters.ride.repeat, g->repeat_state, &spot);
    if (has == g->has_parked_at && (!has || spot == g->parked_at)) {
        return;
    }
    g->has_parked_at = has;
    g->parked_at = has ? spot : 0;
    if (!has) {
        return;
    }
    place_car(g, spot);
    g->direction = 1;
    g->turning = 0;
    place_stretch(g);
}

/// Turnarounds override bounce steering and always turn toward the field.
static bool drive(sc_game *g, int steer) {
    const sc_ride_parameters *r = &g->parameters.ride;
    if (g->turning > 0) {
        sc_kart_parameters kp = g->kart;
        kp.yaw_max = r->repeat.turn_yaw;
        kp.cruise_speed = r->repeat.turn_speed;
        bool railed = sc_car_step_steered(&g->car, &kp, &g->track, sc_shl(g->direction, 16), r->rail_half);
        g->turning = sc_max(0, g->turning - sc_mul(r->repeat.turn_yaw, g->kart.dt));
        return railed;
    }
    return sc_car_step_steered(&g->car, &g->kart, &g->track, sc_mul(sc_shl(steer, 16), r->steer), r->rail_half);
}

// MARK: Camera following

/// A fan lock overrides pitcher zoom; fit the required subjects inside their screen margins.
static void zoom_toward(sc_game *g) {
    const sc_view_parameters *v = &g->parameters.ride.view;
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    sc_fixed w = g->parameters.picture.width, h = g->parameters.picture.height;
    sc_fixed target = SC_ONE;
    sc_turret_camera base = sc_turret_camera_make(g->car.x, g->car.z, &g->parameters, SC_ONE, g->fade, NULL);
    sc_fixed qx, qy, depth;
    if (g->has_incident && sc_incident_is_locked(&g->incident)) {
        sc_fixed sx = base.half_width - sc_mul(w, v->zoom_margin_x);
        sc_fixed sy = base.half_height - sc_mul(h, v->zoom_margin_y);
        sc_vec3 points[2] = {sc_figure_head(&g->figures[g->incident.figure]), g->parameters.jumbotron};
        for (int i = 0; i < 2; i++) {
            if (!sc_turret_project(&base, points[i], &qx, &qy, &depth)) {
                continue;
            }
            target = sc_max(target, sc_max(sc_div(sc_abs(qx - base.half_width), sx), sc_div(sc_abs(qy - base.half_height), sy)));
        }
        target = sc_min(target, v->zoom_max);
    } else if (g->fade > 0) {
        sc_fixed sx = base.half_width - sc_mul(w, v->zoom_margin_x);
        sc_fixed sy = base.half_height - sc_mul(h, v->zoom_margin_y);
        sc_fixed kx = base.half_width - sc_mul(w, pz->garden_margin);
        sc_fixed ky = base.half_height - sc_mul(h, pz->garden_margin);
        sc_fixed need = 0;
        if (sc_turret_project(&base, g->parameters.jumbotron, &qx, &qy, &depth)) {
            need = sc_max(need, sc_max(sc_div(sc_abs(qx - base.half_width), sx), sc_div(sc_abs(qy - base.half_height), sy)));
        } else {
            need = SC_ONE;
        }
        for (int i = 0; i < g->figure_count; i++) {
            if (!sc_game_is_in_garden(g, i)) {
                continue;
            }
            if (!sc_turret_project(&base, sc_figure_head(&g->figures[i]), &qx, &qy, &depth) || !(0 <= qx && qx <= w && 0 <= qy && qy <= h)) {
                continue;
            }
            need = sc_max(need, sc_max(sc_div(sc_abs(qx - base.half_width), kx), sc_div(sc_abs(qy - base.half_height), ky)));
        }
        sc_fixed fit = sc_clamp(need, pz->zoom_in, SC_ONE);
        target = SC_ONE + sc_mul(fit - SC_ONE, g->fade);
    }
    // Once the throw is settled, use the lead-in to the call to fit the tappable fan as well as the
    // pitcher. Fitting only the board centre can leave the entire question bubble off a portrait screen.
    const sc_alarm_parameters *a = &g->parameters.ride.alarm;
    bool settling = g->has_throw && g->ball.state == SC_BALL_SETTLED && sc_outcome_is_balk(g->throw_in_play.outcome);
    int display = a->protect_balk ? SC_BALK_DISPLAY_TICKS : a->result_shown;
    bool showing = g->has_last_throw && g->tick - g->last_throw_tick < display && sc_outcome_is_balk(g->last_throw.outcome);
    if (a->quiet_in_pitcher_view && (settling || showing)) {
        sc_vec3 corners[4];
        sc_screen_corners(&g->screen, corners);
        sc_fixed sx = base.half_width - sc_mul(w, pz->garden_margin);
        sc_fixed sy = base.half_height - sc_mul(h, pz->garden_margin);
        for (int i = 0; i < 4; i++) {
            if (sc_turret_project(&base, corners[i], &qx, &qy, &depth)) {
                target = sc_max(target, sc_max(sc_div(sc_abs(qx - base.half_width), sx), sc_div(sc_abs(qy - base.half_height), sy)));
            }
        }
        target = sc_min(target, v->zoom_max);
    }
    sc_fixed diff = target - g->zoom;
    if (sc_abs(diff) <= v->zoom_snap) {
        g->zoom = target;
    } else {
        g->zoom = g->zoom + sc_mul(diff, v->zoom_ease);
    }
}

static void fade_toward(sc_game *g) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    sc_turret_camera base = sc_game_base_camera(g);
    g->in_view = sc_game_pitcher_in_view(g, &base);
    sc_fixed target = g->in_view ? SC_ONE : 0;
    sc_fixed diff = target - g->fade;
    if (sc_abs(diff) <= pz->fade_snap) {
        g->fade = target;
    } else {
        g->fade = g->fade + sc_mul(diff, pz->fade_ease);
    }
}

// MARK: Thoughts

static void cancel_thoughts(sc_game *g, int figure, int t, int duration) {
    for (int k = 0; k < g->thought_count; k++) {
        if (g->thoughts[k].figure == figure && !g->called[k] && sc_fan_thought_called_off(&g->thoughts[k], t, duration)) {
            g->called[k] = true;
        }
    }
}

static int crew_subject(const sc_game *g, int t) {
    if (g->has_interlude) {
        return SC_CREW_FAN;
    }
    if (g->attention_from <= t && t < g->attention_until) {
        return SC_CREW_PITCHER;
    }
    if (g->ball.state == SC_BALL_CAPTURED || g->ball.state == SC_BALL_FLYING || g->ball.state == SC_BALL_SETTLED) {
        return SC_CREW_BALL;
    }
    if (g->has_last_throw && !sc_outcome_is_balk(g->last_throw.outcome)
        && t < g->last_throw_tick + g->parameters.ride.pitcher.crew_after_call) {
        return SC_CREW_BALL;
    }
    return SC_CREW_FREE;
}

/// Whaley zoom and phone visits defer hidden fan reveals; baseball coverage yields to the fan.
static void defer_thought_for_camera(sc_game *g, int tick) {
    if (!g->has_incident || !sc_incident_is_live(&g->incident) || !(tick >= g->incident.start - 1)
        || sc_shows_fan(crew_subject(g, tick), true, g->has_jumbo)) {
        return;
    }
    sc_incident *inc = &g->incident;
    const sc_alarm_parameters *a = &g->parameters.ride.alarm;
    inc->start = tick + 1;
    inc->end = inc->start + a->leniency;
    g->thought_count = 1;
    g->thoughts[0] = sc_fan_thought_make(inc->figure, inc->start, inc->start + a->fit, inc->start - inc->beep, inc->symbol);
}

// MARK: Bubbles

/// Keep the grabbed point under the finger while enlarging the bubble.
static bool check_touched(sc_game *g, sc_fixed x, sc_fixed y) {
    const sc_bubble_parameters *rb = &g->parameters.ride.bubbles;
    for (int i = 0; i < g->bubble_count; i++) {
        sc_bubble *b = &g->bubbles[i];
        if (!b->is_frozen || b->is_being_moved) {
            continue;
        }
        sc_picture_rect touch = {x, y, SC_ONE, SC_ONE};
        if (sc_rect_intersects_circle(touch, b->x, b->y, sc_bubble_size(b, rb), rb->touch_fudge, 0, 0)) {
            b->is_being_moved = true;
            b->offset_x = sc_div(x - b->x, rb->small_scale);
            b->offset_y = sc_div(y - b->y, rb->small_scale);
            sc_bubble_action move = move_action(x - b->offset_x, y - b->offset_y);
            push_track(b, &move, 1);
            sc_bubble_action grow[2] = {scale_action(rb->normal_scale), callback_action(SC_CALLBACK_ENLARGE_OR_REMOVE)};
            push_track(b, grow, 2);
            event_id(g, SC_EVENT_GRABBED, b->id);
            return true;
        }
    }
    return false;
}

static void touch_began(sc_game *g, sc_fixed x, sc_fixed y) {
    const sc_bubble_parameters *rb = &g->parameters.ride.bubbles;
    g->touch_sustained = true;
    g->current_x = x;
    g->current_y = y;
    if (check_touched(g, x, y)) {
        return;
    }
    int best = -1;
    sc_fixed best_d2 = 0;
    for (int k = 0; k < 2; k++) {
        if (!g->bullpen_cart.has_pipe[k]) {
            continue;
        }
        sc_picture_point q = g->bullpen_cart.pipes[k];
        sc_fixed dx = x - q.x, dy = y - q.y;
        sc_fixed d2 = sc_mul(dx, dx) + sc_mul(dy, dy);
        if (best < 0 || d2 < best_d2) {
            best = k;
            best_d2 = d2;
        }
    }
    if (best < 0) {
        return;
    }
    sc_picture_point q = g->bullpen_cart.pipes[best];
    if (g->bubble_count >= rb->max_bubbles && g->bubble_count > 0) {
        remove_bubble_at(g, 0);
    }
    GROW(g->bubbles, g->bubble_count, g->bubble_capacity);
    sc_bubble *b = &g->bubbles[g->bubble_count++];
    memset(b, 0, sizeof(*b));
    b->id = g->next_bubble_id++;
    b->x = q.x;
    b->y = q.y;
    b->uses_left = rb->uses;
    sc_fixed small = sc_bubble_small(rb);
    sc_picture_point to;
    if (best_d2 < sc_mul(small, small)) {
        sc_bubble_action scale = scale_action(rb->small_scale);
        push_track(b, &scale, 1);
        b->is_frozen = true;
        to = q;
    } else {
        sc_bubble_action fly[3] = {scale_action(rb->small_scale), move_action(x, y), callback_action(SC_CALLBACK_MOVE_DONE)};
        push_track(b, fly, 3);
        to = sc_pp(x, y);
    }
    sc_ride_event *e = push_event(g, SC_EVENT_BUBBLE);
    e->id = b->id;
    e->pipe = best;
    e->x = to.x;
    e->y = to.y;
}

static void touch_moved(sc_game *g, sc_fixed x, sc_fixed y) {
    g->touch_sustained = false;
    for (int i = 0; i < g->bubble_count; i++) {
        sc_bubble *b = &g->bubbles[i];
        if (b->is_frozen && b->is_being_moved) {
            b->x = x - b->offset_x;
            b->y = y - b->offset_y;
            return;
        }
    }
    check_touched(g, x, y);
}

static void touch_ended(sc_game *g) {
    const sc_bubble_parameters *rb = &g->parameters.ride.bubbles;
    g->touch_sustained = false;
    for (int i = 0; i < g->bubble_count; i++) {
        sc_bubble *b = &g->bubbles[i];
        if (!(b->is_frozen && b->is_being_moved)) {
            continue;
        }
        sc_fixed grow = rb->normal_scale - rb->small_scale;
        sc_bubble_action move = move_action(b->x + sc_mul(b->offset_x, grow), b->y + sc_mul(b->offset_y, grow));
        push_track(b, &move, 1);
        b->is_being_moved = false;
        sc_bubble_action shrink = scale_action(rb->small_scale);
        push_track(b, &shrink, 1);
        event_id(g, SC_EVENT_RELEASED, b->id);
    }
}

/// Truncate the interpolated fraction toward zero to match replay fixtures.
sc_fixed sc_bubble_interpolate(sc_fixed from, sc_fixed to, int step, int total) {
    int64_t scaled = (to - from) * (int64_t)step;
    int64_t q = (scaled < 0 ? -scaled : scaled) / (int64_t)total;
    return from + (scaled >= 0 ? q : -q);
}

static void track_remove_first(sc_bubble_track *t) {
    memmove(&t->actions[0], &t->actions[1], sizeof(sc_bubble_action) * (size_t)(t->count - 1));
    t->count--;
}

/// Run callbacks after a completed action in the same tick; defer the next timed action.
/// Returns true when a callback removes the bubble.
static bool advance_actions(sc_game *g, int index) {
    int total = g->parameters.ride.bubbles.action_ticks;
    sc_bubble *b = &g->bubbles[index];
    bool removed = false;
    int t = 0;
    while (t < b->track_count) {
        sc_bubble_track track = b->tracks[t];
        bool progressed = false;
        while (track.count > 0 && !removed) {
            sc_bubble_action head = track.actions[0];
            if (head.kind == SC_ACTION_CALLBACK) {
                track_remove_first(&track);
                if (head.callback == SC_CALLBACK_MOVE_DONE) {
                    b->is_frozen = true;
                } else if (!b->is_being_moved) {
                    removed = true;
                    event_id(g, SC_EVENT_POPPED, b->id);
                }
                continue;
            }
            if (progressed) {
                break;
            }
            int next = head.step + 1;
            if (head.kind == SC_ACTION_SCALE) {
                sc_fixed start = head.has_from ? head.from : b->scale;
                b->scale = sc_bubble_interpolate(start, head.to, next, total);
                progressed = true;
                if (next >= total) {
                    b->scale = head.to;
                    track_remove_first(&track);
                    continue;
                }
                track.actions[0].has_from = true;
                track.actions[0].from = start;
                track.actions[0].step = next;
            } else {
                sc_fixed start_x = head.has_from ? head.from : b->x;
                sc_fixed start_y = head.has_from ? head.from_y : b->y;
                b->x = sc_bubble_interpolate(start_x, head.to, next, total);
                b->y = sc_bubble_interpolate(start_y, head.to_y, next, total);
                progressed = true;
                if (next >= total) {
                    b->x = head.to;
                    b->y = head.to_y;
                    track_remove_first(&track);
                    continue;
                }
                track.actions[0].has_from = true;
                track.actions[0].from = start_x;
                track.actions[0].from_y = start_y;
                track.actions[0].step = next;
            }
            break;
        }
        if (removed) {
            return true;
        }
        if (track.count == 0) {
            memmove(&b->tracks[t], &b->tracks[t + 1], sizeof(sc_bubble_track) * (size_t)(b->track_count - t - 1));
            b->track_count--;
        } else {
            b->tracks[t] = track;
            t++;
        }
    }
    return false;
}

typedef struct started_hop {
    int wheel, bubble;
} started_hop;

/// Returns the number of bounces started this tick, written to started (at most four).
static int contacts(sc_game *g, started_hop started[4]) {
    const sc_bubble_parameters *rb = &g->parameters.ride.bubbles;
    int frozen_count = 0;
    int *frozen = malloc(sizeof(int) * (size_t)(g->bubble_count > 0 ? g->bubble_count : 1));
    for (int i = 0; i < g->bubble_count; i++) {
        if (g->bubbles[i].is_frozen) {
            frozen[frozen_count++] = g->bubbles[i].id;
        }
    }
    sc_touching *now = NULL;
    int now_count = 0, now_capacity = 0;
    int started_count = 0;
    for (int f = 0; f < frozen_count; f++) {
        int id = frozen[f];
        int i = bubble_index(g, id);
        if (i < 0) {
            continue;
        }
        sc_bubble b = g->bubbles[i];
        for (int k = 0; k < 4; k++) {
            if (!g->bullpen_cart.has_wheel[k]) {
                continue;
            }
            sc_picture_rect rect = g->bullpen_cart.wheels[k];
            if (!sc_rect_intersects_circle(rect, b.x, b.y, sc_bubble_size(&b, rb), -1, -1, 0)) {
                continue;
            }
            sc_fixed close = rect.w / 16;
            if (sc_abs(sc_rect_mid_x(rect) - b.x) <= close && sc_abs(sc_rect_mid_y(rect) - b.y) <= close) {
                remove_bubble(g, id);
                event_id(g, SC_EVENT_POPPED, id);
                break;
            }
            sc_touching pair = {id, k};
            if (!has_touching(now, now_count, pair)) {
                add_touching(&now, &now_count, &now_capacity, pair);
            }
            if (!has_touching(g->touching, g->touching_count, pair) && g->hops[k] == 0) {
                g->hops[k] = g->parameters.ride.hop.ticks;
                started[started_count].wheel = k;
                started[started_count].bubble = id;
                started_count++;
                if (!b.is_being_moved) {
                    g->bubbles[i].uses_left -= 1;
                }
            }
        }
    }
    bool found_moving = false;
    for (int f = 0; f < frozen_count; f++) {
        int id = frozen[f];
        int i = bubble_index(g, id);
        if (i < 0) {
            continue;
        }
        if (g->bubbles[i].is_being_moved) {
            found_moving = true;
        }
        if (g->bubbles[i].uses_left <= 0) {
            remove_bubble(g, id);
            event_id(g, SC_EVENT_POPPED, id);
        }
    }
    free(frozen);
    g->touching_count = 0;
    for (int n = 0; n < now_count; n++) {
        if (bubble_index(g, now[n].bubble) >= 0) {
            add_touching(&g->touching, &g->touching_count, &g->touching_capacity, now[n]);
        }
    }
    free(now);
    if (g->touch_sustained && !found_moving) {
        check_touched(g, g->current_x, g->current_y);
    }
    return started_count;
}

// MARK: Fans

static bool cannon_quiet(const sc_game *g) {
    if (!g->parameters.ride.alarm.quiet_in_pitcher_view) {
        return false;
    }
    // Protect the whole Balk stretch even on a narrow screen, and the full pitcher view on wider screens.
    // Use progress on the ring so parking, turnarounds and later laps behave just like the first pass.
    const sc_stretch *zone = &g->parameters.ride.repeat.pitcher;
    if (g->in_view || sc_floor_mod(g->car.progress - zone->values[0], sc_track_total(&g->track)) <= zone->values[1] - zone->values[0]) {
        return true;
    }
    if (!g->parameters.ride.alarm.protect_balk) {
        return false;
    }
    // Include the selected level's approach and turns, and any extra pitcher view during a zoom.
    if (g->repeat_state == SC_REPEAT_PITCHER) {
        return true;
    }
    if (g->zoom > SC_ONE || g->fade > 0) {
        sc_turret_camera ride = sc_turret_camera_make(g->car.x, g->car.z, &g->parameters, g->zoom, g->fade, NULL);
        return sc_game_pitcher_in_view(g, &ride);
    }
    return false;
}

static bool alarm_fire(sc_game *g, int t, const sc_turret_camera *cam) {
    const sc_alarm_parameters *a = &g->parameters.ride.alarm;
    sc_fixed w = g->parameters.picture.width, h = g->parameters.picture.height;
    sc_fixed x0 = sc_mul(w, a->band_left), x1 = sc_mul(w, a->band_right), y0 = sc_mul(h, a->band_top);
    sc_fixed y1 = sc_mul(h, a->band_bottom);
    sc_fixed qx, qy, depth;
    if (sc_turret_project(cam, sc_kart_point(&g->car, 0, 0, a->clear_height), &qx, &qy, &depth)) {
        y1 = sc_min(y1, qy - a->clear_margin);
    }
    // Pitcher views need enough reach to select fans across the field.
    sc_fixed reach = g->in_view ? g->parameters.ride.pitcher.doll_reach : a->max_depth;
    int *garden = malloc(sizeof(int) * (size_t)(g->figure_count > 0 ? g->figure_count : 1));
    int *rest = malloc(sizeof(int) * (size_t)(g->figure_count > 0 ? g->figure_count : 1));
    int garden_count = 0, rest_count = 0;
    for (int i = 0; i < g->figure_count; i++) {
        if (!sc_turret_project(cam, sc_figure_head(&g->figures[i]), &qx, &qy, &depth) || !(depth <= reach && x0 <= qx && qx <= x1 && y0 <= qy && qy <= y1)) {
            continue;
        }
        if (sc_game_is_in_garden(g, i)) {
            garden[garden_count++] = i;
        } else {
            rest[rest_count++] = i;
        }
    }
    if (garden_count == 0 && rest_count == 0) {
        free(garden);
        free(rest);
        return false;
    }
    const int *pool;
    int pool_count;
    if (garden_count > 0 && rest_count > 0) {
        bool from_garden = sc_rng_below(&g->rng, g->parameters.ride.garden.one_in) == 0;
        pool = from_garden ? garden : rest;
        pool_count = from_garden ? garden_count : rest_count;
    } else {
        pool = garden_count == 0 ? rest : garden;
        pool_count = garden_count == 0 ? rest_count : garden_count;
    }
    int figure = pool[sc_rng_below(&g->rng, pool_count)];
    free(garden);
    free(rest);
    int symbol = sc_symbol_draw(&g->rng, figure + t, g->parameters.crowd.hot_dog_percent);
    int start = t + a->lead;
    bool in_garden = sc_game_is_in_garden(g, figure);
    g->alarm_deferred = false;
    g->has_incident = true;
    sc_incident inc = {t, figure, in_garden, symbol, start, start + a->leniency, 0, -1, -1, SC_ITEM_HOT_DOG, -1, -1, -1};
    g->incident = inc;
    g->thought_count = 1;
    g->thoughts[0] = sc_fan_thought_make(figure, start, start + a->fit, a->lead, symbol);
    g->called[0] = g->called[1] = false;
    g->tally.alarms += 1;
    if (in_garden) {
        g->tally.garden += 1;
    }
    sc_ride_event *e = push_event(g, SC_EVENT_BEEP);
    e->figure = figure;
    e->flag = in_garden;
    return true;
}

static void next_alarm_after(sc_game *g, int end) {
    const sc_alarm_parameters *a = &g->parameters.ride.alarm;
    g->next_alarm = end + (int)sc_rng_between(&g->rng, a->gap_lo, a->gap_hi);
}

static void finish(sc_game *g, int t, int result) {
    if (!g->has_incident) {
        return;
    }
    sc_incident *inc = &g->incident;
    inc->ended = t;
    inc->result = result;
    switch (result) {
        case SC_SHOT_SERVED:
            g->tally.served += 1;
            break;
        case SC_SHOT_TOO_SOON:
            g->tally.too_soon += 1;
            g->tally.wrong += 1;
            break;
        case SC_SHOT_HELD_FIRE:
            g->tally.held_fire += 1;
            break;
        default:
            g->tally.wrong += 1;
            break;
    }
    g->has_last_result = true;
    sc_alarm_result r = {inc->beep, inc->figure, inc->garden, inc->symbol, inc->item, result, t, inc->shot};
    g->last_result = r;
    g->last_result_tick = t;
    next_alarm_after(g, t);
    event_value(g, SC_EVENT_RESULT, result);
}

static void let_go_of_reticle(sc_game *g) {
    if (!g->has_incident) {
        return;
    }
    int i = bubble_index(g, g->incident.locked);
    if (i >= 0) {
        sc_bubble *b = &g->bubbles[i];
        b->is_being_moved = false;
        sc_bubble_action shrink = scale_action(g->parameters.ride.bubbles.small_scale);
        push_track(b, &shrink, 1);
        event_id(g, SC_EVENT_RELEASED, b->id);
    }
    g->incident.locked = -1;
}

static void push_fired(sc_game *g, int item, bool hit, const sc_hit *h) {
    sc_ride_event *e = push_event(g, SC_EVENT_FIRED);
    e->item = item;
    e->figure = hit ? h->figure : -1;
    e->part = hit ? h->part : -1;
    e->distance = hit ? h->distance : 0;
}

/// Save the aim before releasing the reticle. The cart can cross into the balk zone on this same tick.
typedef struct cannon_release {
    bool pending;
    sc_picture_point aim;
} cannon_release;

/// Cast from the rendered eye and expand each target by the item radius.
static void fire(sc_game *g, int t, const sc_turret_camera *cam, sc_picture_point aim) {
    sc_incident inc = g->incident;
    sc_hit hit;
    bool found = sc_first_hit(cam->eye, sc_turret_ray(cam, aim.x, aim.y), g->figures, g->figure_count, g->parameters.ride.alarm.item_radius,
                              NULL, &hit);
    g->incident.shot = t;
    push_fired(g, inc.item, found, &hit);
    if (found && inc.item == SC_ITEM_HOT_DOG) {
        g->caught[hit.figure] = true;
        g->cannon_catcher = hit.figure;
    }
    finish(g, t, sc_shot_judge(found ? hit.figure : -1, inc.figure, inc.symbol, inc.item, t >= inc.start && t < inc.end));
}

static void watch(sc_game *g, int t, const sc_turret_camera *cam) {
    if (!g->has_incident) {
        return;
    }
    sc_incident inc = g->incident;
    const sc_alarm_parameters *a = &g->parameters.ride.alarm;
    sc_picture_point head;
    bool has_head = sc_turret_point(cam, sc_figure_head(&g->figures[inc.figure]), &head);
    if (inc.locked >= 0) {
        int i = bubble_index(g, inc.locked);
        if (i >= 0 && has_head) {
            g->bubbles[i].x = head.x;
            g->bubbles[i].y = head.y;
            inc.aim = SC_ONE;
        } else {
            if (i >= 0) {
                remove_bubble(g, inc.locked);
                event_id(g, SC_EVENT_POPPED, inc.locked);
            }
            inc.locked = -1;
            inc.aim = 0;
            push_event(g, SC_EVENT_UNLOCKED);
        }
        g->incident = inc;
        return;
    }
    const sc_bubble *held = sc_game_held_bubble(g);
    if (!held || (g->ball.state == SC_BALL_CAPTURED && g->ball.bubble == held->id) || !has_head) {
        inc.aim = 0;
        g->incident = inc;
        return;
    }
    sc_bubble b = *held;
    int i = bubble_index(g, b.id);
    sc_fixed d = sc_picture_distance(sc_pp(b.x, b.y), head);
    sc_fixed radius = sc_asr(sc_bubble_size(&b, &g->parameters.ride.bubbles), 1);
    inc.aim = 0 < radius && d < radius ? sc_clamp(SC_ONE - sc_div(d, radius), 0, SC_ONE) : 0;
    if (d <= a->lock_radius) {
        inc.locked = b.id;
        inc.lock_tick = t;
        inc.item = SC_ITEM_HOT_DOG;
        inc.aim = SC_ONE;
        g->bubbles[i].x = head.x;
        g->bubbles[i].y = head.y;
        event_id(g, SC_EVENT_LOCKED, b.id);
    }
    g->incident = inc;
}

// MARK: The pitcher

static void new_ball(sc_game *g, int t) {
    g->runner_count = sc_runner_set((int)sc_rng_below(&g->pitcher_rng, SC_RUNNER_SETS), g->runners);
    g->toss_start = t;
    memset(&g->ball, 0, sizeof(g->ball));
    g->ball.state = SC_BALL_TOSSING;
    g->ball.bubble = -1;
    g->ball.since = t;
    g->ball.pos = sc_game_toss_point(g, t);
    g->has_throw = false;
    sc_ride_event *e = push_event(g, SC_EVENT_NEW_BALL);
    e->runner_count = g->runner_count;
    memcpy(e->runners, g->runners, sizeof(int) * (size_t)g->runner_count);
}

/// Map upward screen motion away from the camera on the field; speed comes from points per tick.
static void flick(const sc_game *g, const sc_turret_camera *cam, sc_fixed x, sc_fixed y, int *how, sc_fixed *speed, sc_fixed *way) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    int trail_count = g->has_throw ? g->throw_in_play.trail_count : 0;
    sc_picture_point ref = trail_count > 0 ? g->throw_in_play.trail[0] : sc_pp(x, y);
    int n = trail_count < pz->flick_ticks ? trail_count : pz->flick_ticks;
    if (n < 1) {
        n = 1;
    }
    sc_fixed dx = x - ref.x, dy = y - ref.y;
    sc_fixed travel = sc_sqrt(sc_mul(dx, dx) + sc_mul(dy, dy));
    sc_fixed per_tick = sc_div(travel, sc_shl(n, 16));
    if (per_tick < pz->flick_min) {
        *how = SC_RELEASE_DROPPED;
        *speed = 0;
        *way = 0;
        return;
    }
    *speed = sc_min(sc_mul(per_tick, pz->speed_per_point), pz->max_speed);
    sc_fixed rx, rz, fx, fz;
    sc_turret_compass(cam, &rx, &rz, &fx, &fz);
    sc_fixed away = sc_mul(-dy, pz->depth_gain);
    sc_fixed gx = sc_mul(dx, rx) + sc_mul(away, fx);
    sc_fixed gz = sc_mul(dx, rz) + sc_mul(away, fz);
    *how = SC_RELEASE_THROWN;
    *way = sc_bearing(gx, gz);
}

static void release_ball(sc_game *g, int t, int how, sc_fixed speed, sc_fixed way) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    sc_vec3 vel = sc_v3(0, 0, 0);
    if (how == SC_RELEASE_THROWN) {
        sc_fixed run = sc_mul(speed, sc_cos(pz->launch));
        vel = sc_v3(sc_mul(run, sc_sin(way)), sc_mul(speed, sc_sin(pz->launch)), sc_mul(run, sc_cos(way)));
    }
    g->ball.state = SC_BALL_FLYING;
    g->ball.vel = vel;
    g->ball.since = t;
    g->ball.rolling = false;
    g->ball.bubble = -1;
    if (g->has_throw) {
        g->throw_in_play.released = t;
        g->throw_in_play.how = how;
        g->throw_in_play.speed = speed;
        g->throw_in_play.way = way;
    }
    sc_ride_event *e = push_event(g, SC_EVENT_THROWN);
    e->how = how;
    e->speed = speed;
    e->way = way;
}

/// A drop or hold-limit balk remains that outcome regardless of who later catches the ball.
static void end_throw(sc_game *g, int t, int who, int by, int base) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    if (!g->has_throw) {
        return;
    }
    sc_throw *th = &g->throw_in_play;
    int outcome;
    if (th->how == SC_RELEASE_THROWN) {
        outcome = sc_outcome_judge(who, base, g->runners, g->runner_count);
    } else if (th->how == SC_RELEASE_DROPPED) {
        outcome = SC_OUTCOME_DROPPED;
    } else {
        outcome = SC_OUTCOME_NO_BALL;
    }
    g->ball.state = SC_BALL_SETTLED;
    g->ball.since = t;
    th->ended = t;
    th->who = who;
    th->by = by;
    th->base = base;
    th->outcome = outcome;
    th->call = t + pz->call_delay;
    // A quick second throw must not replace the first ruling before its last frame.
    if (g->parameters.ride.alarm.protect_balk && g->has_last_throw && sc_outcome_is_balk(g->last_throw.outcome)) {
        int until = g->last_throw_tick + SC_BALK_DISPLAY_TICKS;
        if (th->call < until) {
            th->call = until;
        }
    }
    sc_ride_event *e = push_event(g, SC_EVENT_FIELDED);
    e->who = who;
    e->by = by;
    e->base = base;
    e->outcome = outcome;
}

static void fly(sc_game *g, int t) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    sc_fixed dt = sc_fixed_from_double(1.0 / 60.0);
    sc_vec3 pos = g->ball.pos, vel = g->ball.vel;
    pos = sc_v3_add(pos, sc_v3_scaled(vel, dt));
    vel = sc_v3(vel.x, vel.y - pz->gravity, vel.z);
    sc_ground centre = g->parameters.stands.centre;
    sc_fixed rx = pos.x - centre.x, rz = pos.z - centre.z;
    sc_fixed radius = sc_sqrt(sc_mul(rx, rx) + sc_mul(rz, rz));
    bool in_stands = radius >= pz->wall_radius;
    sc_fixed floor = pz->ball_radius;
    if (in_stands) {
        floor = pz->wall_height + sc_div(sc_mul(radius - pz->wall_radius, pz->stands_rise), pz->stands_back - pz->wall_radius);
        if (pos.y < floor && vel.y <= 0 && radius < pz->stands_back && pos.y + sc_mul(-vel.y, dt) >= pz->wall_height) {
            pos = sc_v3(pos.x, floor, pos.z);
            vel = sc_v3(0, 0, 0);
            g->ball.rolling = true;
        } else if (pos.y < pz->wall_height || radius >= pz->stands_back) {
            sc_fixed ux = sc_div(rx, radius), uz = sc_div(rz, radius);
            sc_fixed out = sc_mul(vel.x, ux) + sc_mul(vel.z, uz);
            if (out > 0) {
                sc_fixed bounce = out + sc_mul(out, pz->restitution);
                vel = sc_v3(vel.x - sc_mul(bounce, ux), vel.y, vel.z - sc_mul(bounce, uz));
                sc_fixed at = pos.y < pz->wall_height ? pz->wall_radius : pz->stands_back;
                pos = sc_v3(centre.x + sc_mul(ux, at), pos.y, centre.z + sc_mul(uz, at));
            }
        }
    }
    if (!in_stands && pos.y <= floor) {
        pos = sc_v3(pos.x, floor, pos.z);
        if (vel.y < 0) {
            sc_fixed up = -sc_mul(vel.y, pz->restitution);
            vel = sc_v3(sc_mul(vel.x, pz->bounce_keep), up, sc_mul(vel.z, pz->bounce_keep));
            if (up < SC_ONE) {
                vel = sc_v3(vel.x, 0, vel.z);
                g->ball.rolling = true;
            }
        }
    }
    if (g->ball.rolling) {
        vel = sc_v3(sc_mul(vel.x, pz->roll_keep), 0, sc_mul(vel.z, pz->roll_keep));
        pos = sc_v3(pos.x, floor, pos.z);
    }
    g->ball.pos = pos;
    g->ball.vel = vel;
    int who = SC_CATCHER_NOBODY, by = -1, base = -1;
    sc_figure pitcher = sc_pitcher_figure(pz);
    if (!in_stands) {
        const sc_fielder *all = sc_fielders();
        for (int k = 0; k < SC_FIELDER_COUNT; k++) {
            sc_figure f = sc_fielder_figure(&all[k], pz);
            if (sc_within_steps(&f, pos, pz->field_range, pz->field_height)) {
                who = all[k].who;
                by = k;
                base = all[k].base;
                break;
            }
        }
        if (who == SC_CATCHER_NOBODY && t - g->ball.since >= pz->own_after && vel.y <= 0
            && sc_within_steps(&pitcher, pos, pz->field_range, pz->field_height)) {
            who = SC_CATCHER_PITCHER;
        }
    } else {
        for (int k = 0; k < g->figure_count; k++) {
            if (sc_near_figure(&g->figures[k], pos, pz->fan_reach, pz->ball_radius)) {
                who = SC_CATCHER_FAN;
                by = k;
                g->caught[k] = true;
                if (g->cannon_catcher == k) {
                    g->cannon_catcher = -1;
                }
                break;
            }
        }
    }
    if (who != SC_CATCHER_NOBODY) {
        end_throw(g, t, who, by, base);
        return;
    }
    sc_fixed run = sc_mul(vel.x, vel.x) + sc_mul(vel.z, vel.z);
    if ((g->ball.rolling && run < sc_mul(pz->settle_speed, pz->settle_speed)) || t - g->ball.since >= pz->flight_max) {
        if (!in_stands && sc_within_steps(&pitcher, pos, pz->pick_up, pz->field_height)) {
            who = SC_CATCHER_PITCHER;
        }
        end_throw(g, t, who, -1, -1);
    }
}

static void call_throw(sc_game *g, int t) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    if (!g->has_throw || g->throw_in_play.outcome < 0) {
        return;
    }
    sc_throw th = g->throw_in_play;
    int k = th.outcome;
    int points = 0;
    if (sc_outcome_is_balk(k)) {
        points = pz->points[k];
        int until = t + pz->hold[k];
        if (t < g->attention_until) {
            g->attention_until = g->attention_until > until ? g->attention_until : until;
        } else {
            g->attention_from = t;
            g->attention_until = until;
        }
        g->tally.balks += 1;
        g->tally.balk_points += points;
        g->tally.points += points;
        GROW(g->balks, g->balk_count, g->balk_capacity);
        sc_balk_call call = {k, th.released, t, points, g->attention_until};
        g->balks[g->balk_count++] = call;
        sc_ride_event *e = push_event(g, SC_EVENT_BALK);
        e->outcome = k;
        e->points = points;
        e->until = g->attention_until;
    }
    g->has_last_throw = true;
    sc_throw_status status = {th.captured, th.released, th.how, th.who, th.by, th.base, k, points, t};
    g->last_throw = status;
    g->last_throw_tick = t;
    g->ball.state = SC_BALL_DEAD;
    if (k == SC_OUTCOME_HIS_OWN) {
        new_ball(g, t);
    }
}

static void pitcher_watch(sc_game *g, int t, const sc_turret_camera *cam) {
    const sc_pitcher_parameters *pz = &g->parameters.ride.pitcher;
    bool has_th = g->has_throw;
    sc_throw th = g->throw_in_play;
    switch (g->ball.state) {
        case SC_BALL_TOSSING: {
            g->ball.pos = sc_game_toss_point(g, t);
            const sc_bubble *held = sc_game_held_bubble(g);
            if (!held) {
                return;
            }
            sc_bubble b = *held;
            int i = bubble_index(g, b.id);
            if (g->has_incident && sc_incident_is_live(&g->incident) && g->incident.locked == b.id) {
                return;
            }
            sc_picture_point q;
            if (!sc_game_ball_on_picture(g, cam, &q) || !(sc_picture_distance(sc_pp(b.x, b.y), q) <= pz->capture_radius)) {
                return;
            }
            g->ball.state = SC_BALL_CAPTURED;
            g->ball.bubble = b.id;
            g->ball.since = t;
            g->ball.depth = sc_v3_dot(sc_v3_sub(g->ball.pos, cam->eye), cam->basis.forward);
            g->bubbles[i].x = q.x;
            g->bubbles[i].y = q.y;
            g->has_throw = true;
            memset(&g->throw_in_play, 0, sizeof(g->throw_in_play));
            sc_throw *nt = &g->throw_in_play;
            nt->captured = t;
            nt->released = -1;
            nt->how = -1;
            nt->ended = -1;
            nt->who = SC_CATCHER_NOBODY;
            nt->by = -1;
            nt->base = -1;
            nt->outcome = -1;
            nt->call = -1;
            nt->finger = sc_pp(g->finger_x, g->finger_y);
            nt->trail_count = 1;
            nt->trail[0] = nt->finger;
            g->engaged = true;
            event_id(g, SC_EVENT_CAPTURED, b.id);
            return;
        }
        case SC_BALL_CAPTURED: {
            int i = bubble_index(g, g->ball.bubble);
            if (i < 0 || !has_th) {
                release_ball(g, t, SC_RELEASE_DROPPED, 0, 0);
                return;
            }
            // Apply finger travel in the camera-facing plane through the ball, then reproject.
            sc_fixed dx = g->finger_x - th.finger.x, dy = g->finger_y - th.finger.y;
            th.finger = sc_pp(g->finger_x, g->finger_y);
            if (dx != 0 || dy != 0) {
                sc_fixed scale = sc_div(sc_v3_dot(sc_v3_sub(g->ball.pos, cam->eye), cam->basis.forward), cam->focal);
                g->ball.pos = sc_v3_add(g->ball.pos,
                                        sc_v3_add(sc_v3_scaled(cam->basis.right, sc_mul(dx, scale)), sc_v3_scaled(cam->basis.up, sc_mul(-dy, scale))));
            }
            sc_picture_point q;
            if (sc_turret_point(cam, g->ball.pos, &q)) {
                g->bubbles[i].x = q.x;
                g->bubbles[i].y = q.y;
            }
            if (th.trail_count < SC_TRAIL_MAX) {
                th.trail[th.trail_count++] = sc_pp(g->finger_x, g->finger_y);
            } else {
                memmove(&th.trail[0], &th.trail[1], sizeof(sc_picture_point) * (SC_TRAIL_MAX - 1));
                th.trail[SC_TRAIL_MAX - 1] = sc_pp(g->finger_x, g->finger_y);
            }
            if (th.trail_count > pz->flick_ticks + 1) {
                memmove(&th.trail[0], &th.trail[1], sizeof(sc_picture_point) * (size_t)(th.trail_count - 1));
                th.trail_count--;
            }
            g->throw_in_play = th;
            if (t - th.captured >= pz->hold_limit) {
                sc_bubble *b = &g->bubbles[i];
                b->is_being_moved = false;
                sc_bubble_action shrink = scale_action(g->parameters.ride.bubbles.small_scale);
                push_track(b, &shrink, 1);
                g->touch_sustained = false;
                event_id(g, SC_EVENT_RELEASED, b->id);
                release_ball(g, t, SC_RELEASE_HELD, 0, 0);
            }
            return;
        }
        case SC_BALL_FLYING:
            fly(g, t);
            return;
        default:
            if (has_th && th.call >= 0 && t == th.call) {
                call_throw(g, t);
            }
            if (has_th && th.call >= 0 && t >= th.call + pz->reset && g->ball.state != SC_BALL_TOSSING) {
                new_ball(g, t);
            }
            return;
    }
}

// MARK: Touches

/// Locked reticles follow the fan; cancellation drops a captured ball without throwing it.
static void finger_phase(sc_game *g, const sc_finger_input *finger, int t, const sc_turret_camera *cam, cannon_release *release) {
    int phase = finger->phase;
    sc_fixed x = finger->x, y = finger->y;
    if (phase != SC_TOUCH_NONE) {
        g->finger_x = x;
        g->finger_y = y;
    }
    if (phase == SC_TOUCH_BEGAN) {
        g->finger_down = true;
    } else if (phase == SC_TOUCH_ENDED || phase == SC_TOUCH_CANCELLED) {
        g->finger_down = false;
    }
    if (g->ball.state == SC_BALL_CAPTURED && (phase == SC_TOUCH_ENDED || phase == SC_TOUCH_CANCELLED)) {
        int how = SC_RELEASE_DROPPED;
        sc_fixed speed = 0, way = 0;
        if (phase == SC_TOUCH_ENDED) {
            flick(g, cam, x, y, &how, &speed, &way);
        }
        touch_ended(g);
        release_ball(g, t, how, speed, way);
        return;
    }
    if (g->has_incident && sc_incident_is_locked(&g->incident) && phase != SC_TOUCH_NONE) {
        if (phase == SC_TOUCH_MOVED) {
            return;
        }
        if (phase == SC_TOUCH_ENDED) {
            const sc_bubble *b = sc_game_bubble(g, g->incident.locked);
            if (b && t < g->incident.end) {
                release->aim = sc_pp(b->x, b->y);
                release->pending = g->parameters.ride.alarm.quiet_in_pitcher_view;
                if (!release->pending) {
                    fire(g, t, cam, release->aim);
                }
            }
            let_go_of_reticle(g);
            g->touch_sustained = false;
            return;
        }
        let_go_of_reticle(g);
        g->touch_sustained = false;
        push_event(g, SC_EVENT_UNLOCKED);
        if (phase != SC_TOUCH_BEGAN) {
            return;
        }
    }
    switch (phase) {
        case SC_TOUCH_BEGAN:
            touch_began(g, x, y);
            break;
        case SC_TOUCH_MOVED:
            touch_moved(g, x, y);
            break;
        case SC_TOUCH_ENDED:
        case SC_TOUCH_CANCELLED:
            touch_ended(g);
            break;
        default:
            break;
    }
}

// MARK: Jumbotron zoom

/// Keep the entry point under the held bubble while fitting the screen within the viewport.
static void zoom_in(sc_game *g, const sc_bubble *b, const sc_turret_camera *cam) {
    const sc_whaley_parameters *w = &g->parameters.ride.whaley;
    const sc_screen_geometry *s = &g->screen;
    const sc_picture_parameters *pic = &g->parameters.picture;
    sc_fixed cu, cv, cd;
    if (!sc_game_screen_cast(g, cam, b->x, b->y, &cu, &cv, &cd)) {
        return;
    }
    sc_vec3 d = sc_v3_sub(s->face, cam->eye);
    sc_fixed yaw = sc_bearing(d.x, d.z);
    sc_fixed pitch = sc_elevation(d.y, sc_sqrt(sc_mul(d.x, d.x) + sc_mul(d.z, d.z)));
    sc_jumbo_aim full = {SC_ONE, yaw, pitch, SC_ONE};
    sc_turret_camera at = sc_turret_camera_make(g->car.x, g->car.z, &g->parameters, g->zoom, g->fade, &full);
    sc_fixed xs[4], ys[4];
    int n = 0;
    for (int su = -1; su <= 1; su += 2) {
        for (int sv = -1; sv <= 1; sv += 2) {
            sc_vec3 p = sc_v3_add(sc_v3_add(s->face, sc_v3_scaled(s->right, sc_muli(s->half_width, su))), sc_v3(0, sc_muli(s->half_height, sv), 0));
            sc_fixed qx, qy, qd;
            if (!sc_turret_project(&at, p, &qx, &qy, &qd)) {
                return;
            }
            xs[n] = qx - at.half_width;
            ys[n] = qy - at.half_height;
            n++;
        }
    }
    sc_fixed x_min = xs[0], x_max = xs[0], y_min = ys[0], y_max = ys[0];
    for (int i = 1; i < 4; i++) {
        x_min = sc_min(x_min, xs[i]);
        x_max = sc_max(x_max, xs[i]);
        y_min = sc_min(y_min, ys[i]);
        y_max = sc_max(y_max, ys[i]);
    }
    sc_fixed into = sc_div(x_max - x_min, w->zoom_width);
    sc_fixed ex, ey, ed;
    sc_vec3 entry = sc_v3_add(sc_v3_add(s->face, sc_v3_scaled(s->right, cu)), sc_v3(0, cv, 0));
    if (!sc_turret_project(&at, entry, &ex, &ey, &ed)) {
        return;
    }
    ex -= at.half_width;
    ey -= at.half_height;
    sc_fixed cx = b->x - sc_div(ex, into);
    sc_fixed cy = b->y - sc_div(ey, into);
    sc_fixed lo = w->zoom_side - sc_div(x_min, into), hi = pic->width - w->zoom_side - sc_div(x_max, into);
    cx = lo <= hi ? sc_clamp(cx, lo, hi) : sc_asr(lo + hi, 1);
    lo = w->zoom_top - sc_div(y_min, into);
    hi = pic->height - w->zoom_bottom - sc_div(y_max, into);
    cy = lo <= hi ? sc_clamp(cy, lo, hi) : sc_asr(lo + hi, 1);
    sc_fixed focal = sc_div(at.half_height, sc_mul(g->parameters.ride.view.tan_half_v, into));
    g->has_jumbo = true;
    g->jumbo.bubble = b->id;
    g->jumbo.k = 1;
    g->jumbo.out = false;
    g->jumbo.yaw = sc_turn_normalize(yaw - sc_elevation(cx - at.half_width, focal));
    g->jumbo.pitch = pitch + sc_elevation(cy - at.half_height, focal);
    g->jumbo.zoom = into;
    g->jumbo_ever = true;
    g->car.speed = 0;
    g->car.yaw_rate = 0;
    memset(&g->bullpen_cart, 0, sizeof(g->bullpen_cart));
    sc_ride_event *e = push_event(g, SC_EVENT_ZOOM);
    e->flag = true;
    e->bubble = b->id;
}

/// Enter zoom only when a held bubble crosses onto the screen; reverse the same transition on exit.
static void jumbo_phase(sc_game *g, const sc_turret_camera *cam) {
    const sc_bubble *found = sc_game_held_bubble(g);
    bool has_held = found != NULL;
    sc_bubble held;
    if (found) {
        held = *found;
        if (g->ball.state == SC_BALL_CAPTURED && g->ball.bubble == held.id) {
            has_held = false;
        }
    }
    if (!g->has_jumbo) {
        bool on = false;
        sc_fixed u, v, depth;
        if (has_held && g->whaley_shown && !g->whaley.dead && sc_game_screen_cast(g, cam, held.x, held.y, &u, &v, &depth)) {
            on = true;
        }
        if (on && !g->jumbo_on && has_held) {
            zoom_in(g, &held, cam);
        }
        g->jumbo_on = on;
        return;
    }
    sc_jumbo_zoom j = g->jumbo;
    if (!j.out) {
        if (!has_held || held.id != j.bubble || g->whaley.dead || !g->whaley_shown) {
            j.out = true;
            sc_ride_event *e = push_event(g, SC_EVENT_ZOOM);
            e->flag = false;
            e->bubble = j.bubble;
        } else {
            j.k = j.k + 1 < g->parameters.ride.whaley.zoom_ticks ? j.k + 1 : g->parameters.ride.whaley.zoom_ticks;
            g->jumbo = j;
            return;
        }
    }
    j.k -= 1;
    g->has_jumbo = j.k > 0;
    g->jumbo = j;
}

// MARK: The interlude

static bool interlude_quiet(const sc_game *g, int t) {
    for (int i = 0; i < g->bubble_count; i++) {
        if (!g->bubbles[i].is_frozen) {
            return false;
        }
    }
    return !g->finger_down && sc_game_held_bubble(g) == NULL && !(g->has_incident && sc_incident_is_live(&g->incident)) && !g->has_jumbo
           && g->ball.state == SC_BALL_TOSSING && !(g->attention_from <= t && t < g->attention_until) && g->turning == 0;
}

/// Prefer a non-garden fan, then the closest head to the selection band centre; -1 for none.
static int interlude_fan(const sc_game *g, const sc_turret_camera *cam) {
    const sc_alarm_parameters *a = &g->parameters.ride.alarm;
    sc_fixed w = g->parameters.picture.width, h = g->parameters.picture.height;
    sc_fixed x0 = sc_mul(w, a->band_left), x1 = sc_mul(w, a->band_right), y0 = sc_mul(h, a->band_top);
    sc_fixed y1 = sc_mul(h, a->band_bottom);
    sc_fixed qx, qy, depth;
    if (sc_turret_project(cam, sc_kart_point(&g->car, 0, 0, a->clear_height), &qx, &qy, &depth)) {
        y1 = sc_min(y1, qy - a->clear_margin);
    }
    sc_fixed reach = g->in_view ? g->parameters.ride.pitcher.doll_reach : a->max_depth;
    sc_fixed mx = sc_asr(x0 + x1, 1), my = sc_asr(y0 + y1, 1);
    int best = -1, best_garden = 0;
    sc_fixed best_d2 = 0;
    for (int i = 0; i < g->figure_count; i++) {
        if (!sc_turret_project(cam, sc_figure_head(&g->figures[i]), &qx, &qy, &depth) || !(depth <= reach && x0 <= qx && qx <= x1 && y0 <= qy && qy <= y1)) {
            continue;
        }
        sc_fixed dx = qx - mx, dy = qy - my;
        int garden = sc_game_is_in_garden(g, i) ? 1 : 0;
        sc_fixed d2 = sc_mul(dx, dx) + sc_mul(dy, dy);
        if (best >= 0 && !(garden < best_garden || (garden == best_garden && d2 < best_d2))) {
            continue;
        }
        best = i;
        best_garden = garden;
        best_d2 = d2;
    }
    return best;
}

static void interlude_begin(sc_game *g, int t, const sc_turret_camera *cam) {
    const sc_interlude_parameters *il = &g->parameters.ride.interlude;
    g->interlude_pending = false;
    int fan = interlude_fan(g, cam);
    if (fan < 0) {
        g->interlude_next = interlude_point(g, g->unwrapped);
        g->interlude_gap_until = t + il->gap_ticks;
        return;
    }
    const sc_figure *f = &g->figures[fan];
    sc_vec3 d = sc_v3_sub(sc_figure_head(f), cam->eye);
    sc_fixed ground = sc_sqrt(sc_mul(d.x, d.x) + sc_mul(d.z, d.z));
    sc_fixed depth = sc_sqrt(sc_mul(ground, ground) + sc_mul(d.y, d.y));
    sc_fixed yaw = sc_bearing(d.x, d.z);
    sc_fixed pitch = sc_elevation(d.y, ground);
    sc_fixed hh = sc_asr(g->parameters.picture.height, 1);
    sc_fixed tan_v = g->parameters.ride.view.tan_half_v;
    sc_fixed into = sc_clamp(sc_div(sc_mul(hh, f->head_r), sc_mul(sc_mul(il->head_radius, depth), tan_v)), sc_fixed_from_double(0.02), SC_ONE);
    sc_fixed focal = sc_div(hh, sc_mul(tan_v, into));
    sc_fixed y = sc_mul(g->parameters.picture.height, il->head_at);
    g->interlude_count += 1;
    g->has_interlude = true;
    sc_interlude i = {fan, g->interlude_count, SC_INTERLUDE_TURNING_IN, 1, 0, -1, yaw, pitch + sc_elevation(y - hh, focal), into};
    g->interlude = i;
    g->car.speed = 0;
    g->car.yaw_rate = 0;
    sc_ride_event *e = push_event(g, SC_EVENT_INTERLUDE);
    e->flag = true;
    e->fan = fan;
    e->number = g->interlude_count;
}

static void interlude_shot(sc_game *g, int t, const sc_turret_camera *cam) {
    if (!g->has_interlude) {
        return;
    }
    sc_hit hit;
    bool found = false;
    sc_fixed qx, qy, depth;
    if (sc_turret_project(cam, sc_figure_head(&g->figures[g->interlude.fan]), &qx, &qy, &depth)) {
        found = sc_first_hit(cam->eye, sc_turret_ray(cam, qx, qy), g->figures, g->figure_count, g->parameters.ride.alarm.item_radius, NULL, &hit);
    }
    g->interlude.shot = t;
    push_fired(g, SC_ITEM_HOT_DOG, found, &hit);
    if (found) {
        g->caught[hit.figure] = true;
        g->cannon_catcher = hit.figure;
    }
}

static void interlude_end(sc_game *g, int t) {
    if (!g->has_interlude) {
        return;
    }
    sc_interlude i = g->interlude;
    g->has_interlude = false;
    g->interlude_next = interlude_point(g, g->unwrapped);
    g->interlude_gap_until = t + g->parameters.ride.interlude.gap_ticks;
    int after = t + g->parameters.ride.alarm.gap_lo;
    g->next_alarm = g->next_alarm > after ? g->next_alarm : after;
    sc_ride_event *e = push_event(g, SC_EVENT_INTERLUDE);
    e->flag = false;
    e->fan = i.fan;
    e->number = i.number;
}

static void interlude_phase(sc_game *g, int t, const sc_turret_camera *cam) {
    const sc_interlude_parameters *il = &g->parameters.ride.interlude;
    if (!g->has_interlude) {
        switch (g->repeat_state) {
            case SC_REPEAT_OFF:
                g->interlude_pending = g->interlude_pending || (g->direction > 0 && g->unwrapped >= g->interlude_next);
                break;
            case SC_REPEAT_INTERLUDE:
                g->interlude_pending = t >= g->interlude_gap_until;
                break;
            default:
                g->interlude_pending = false;
                break;
        }
        if (g->interlude_pending) {
            g->interlude_ever = true;
            if (interlude_quiet(g, t)) {
                interlude_begin(g, t, cam);
            }
        }
        return;
    }
    sc_interlude *i = &g->interlude;
    switch (i->phase) {
        case SC_INTERLUDE_TURNING_IN:
            i->k += 1;
            if (i->k >= il->turn_ticks) {
                i->phase = SC_INTERLUDE_BROWSING;
            }
            break;
        case SC_INTERLUDE_BROWSING:
            // Only recorded input can end exploration; elapsed ticks do not.
            if (g->done_asked) {
                interlude_shot(g, t, cam);
                i->phase = SC_INTERLUDE_CATCH_WATCHED;
                i->left = il->hold_ticks;
            }
            break;
        case SC_INTERLUDE_CATCH_WATCHED:
            i->left -= 1;
            if (i->left <= 0) {
                i->phase = SC_INTERLUDE_TURNING_BACK;
            }
            break;
        case SC_INTERLUDE_TURNING_BACK:
            i->k -= 1;
            if (i->k <= 0) {
                interlude_end(g, t);
            }
            break;
    }
}

// MARK: Native Whaley

static void push_whaley_event(sc_game *g, sc_whaley_event e) {
    GROW(g->whaley_events, g->whaley_event_count, g->whaley_event_capacity);
    g->whaley_events[g->whaley_event_count++] = e;
}

/// Consume each native batch once, even if the displayed program changed before this tick.
static void consume_whaley(sc_game *g, const sc_jumbotron_frame *frames, int count) {
    g->whaley_event_count = 0;
    for (int f = 0; f < count; f++) {
        const sc_jumbotron_frame *frame = &frames[f];
        const char *session = frame->session_id ? frame->session_id : "";
        if (g->whaley_session_id && strcmp(g->whaley_session_id, session) != 0) {
            continue;
        }
        if (!(frame->sequence > g->whaley_sequence)) {
            continue;
        }
        if (!g->whaley_session_id) {
            size_t n = strlen(session);
            g->whaley_session_id = malloc(n + 1);
            memcpy(g->whaley_session_id, session, n + 1);
        }
        g->whaley_sequence = frame->sequence;
        g->whaley = frame->observation;
        for (int k = 0; k < frame->event_count; k++) {
            sc_whaley_event event = frame->events[k];
            switch (event.kind) {
                case SC_WHALEY_BUBBLE_CONTACT: {
                    // Ignore late contacts for bubbles already removed by Stadium.
                    int i = bubble_index(g, event.id);
                    if (i < 0) {
                        continue;
                    }
                    g->whaley_engaged = true;
                    g->bubbles[i].uses_left = event.remaining_uses > 0 ? event.remaining_uses : 0;
                    if (event.popped) {
                        remove_bubble(g, event.id);
                        event_id(g, SC_EVENT_POPPED, event.id);
                    }
                    break;
                }
                case SC_WHALEY_COIN:
                    if (g->whaley_engaged) {
                        g->tally.coins += 1;
                        g->tally.points += g->parameters.ride.whaley.coin_points;
                    }
                    break;
                case SC_WHALEY_GOAL:
                    if (g->whaley_engaged) {
                        g->tally.goals += 1;
                        g->tally.points += g->parameters.ride.whaley.goal_points;
                    }
                    break;
                default:
                    break;
            }
            push_whaley_event(g, event);
        }
    }
}

static void project_jumbotron_bubbles(sc_game *g, int t, const sc_turret_camera *cam) {
    g->in_quadrant = sc_game_kart_in_quadrant(g);
    bool doll = g->has_incident && sc_incident_on_jumbotron(&g->incident, t);
    g->whaley_shown = sc_shows_game(g->in_quadrant, g->crew, doll, g->has_jumbo);
    g->whaley_over_count = 0;
    const sc_whaley_parameters *configuration = &g->parameters.ride.whaley;
    if (!g->whaley_shown || !g->has_jumbo || !sc_jumbo_zoom_is_in(&g->jumbo, configuration->zoom_ticks)) {
        return;
    }
    const sc_bubble_parameters *rules = &g->parameters.ride.bubbles;
    for (int i = 0; i < g->bubble_count; i++) {
        const sc_bubble *bubble = &g->bubbles[i];
        if (!bubble->is_frozen || (g->ball.state == SC_BALL_CAPTURED && g->ball.bubble == bubble->id)) {
            continue;
        }
        sc_fixed u, v, depth;
        if (!sc_game_plane_cast(g, cam, bubble->x, bubble->y, &u, &v, &depth)) {
            continue;
        }
        sc_fixed diameter = sc_div(sc_mul(sc_mul(sc_bubble_size(bubble, rules), depth), g->screen.pixels_per_metre), cam->focal);
        sc_fixed px, py;
        sc_game_screen_spot(g, u, v, &px, &py);
        sc_fixed radius = diameter / 2;
        // This only checks screen overlap; the native engine resolves collisions.
        if (!(px + radius >= 0 && py + radius >= 0 && px - radius <= sc_shl(configuration->screen_width, 16)
              && py - radius <= sc_shl(configuration->screen_height, 16))) {
            continue;
        }
        GROW(g->whaley_over, g->whaley_over_count, g->whaley_over_capacity);
        sc_whaley_over over = {bubble->id, px, py, diameter, bubble->is_being_moved, bubble->uses_left, bubble->id == g->jumbo.bubble};
        g->whaley_over[g->whaley_over_count++] = over;
    }
}

// MARK: The water

void sc_water_schedule_advance(sc_water_schedule *w, int tick, int round, bool can_begin) {
    if (round != w->round) {
        w->round = round;
        w->round_start_tick = tick;
    }
    if (!(round > 1) || (w->has_latest && w->latest.round == round) || !(tick >= w->round_start_tick + SC_WATER_LEAD_TICKS) || !can_begin) {
        return;
    }
    w->has_latest = true;
    w->latest.round = round;
    w->latest.start_tick = tick;
}

// MARK: The tick

static int balk_display_until(const sc_game *g) {
    if (!g->parameters.ride.alarm.protect_balk) {
        return 0;
    }
    // pitcher_watch posts the call later in this same tick, after fan requests would normally start.
    if (g->has_throw && g->ball.state == SC_BALL_SETTLED && g->throw_in_play.call == g->tick &&
        sc_outcome_is_balk(g->throw_in_play.outcome)) {
        return g->tick + SC_BALK_DISPLAY_TICKS;
    }
    return g->has_last_throw && sc_outcome_is_balk(g->last_throw.outcome) ? g->last_throw_tick + SC_BALK_DISPLAY_TICKS : 0;
}

static void cancel_cannon(sc_game *g, int t) {
    // Skip ordinary slots inside the zone. A request deferred by a ruling waits for the exit instead.
    const sc_alarm_parameters *a = &g->parameters.ride.alarm;
    if (g->has_incident && sc_incident_is_live(&g->incident)) {
        next_alarm_after(g, g->incident.end);
    } else if (g->next_alarm <= t && !g->alarm_deferred) {
        next_alarm_after(g, t + a->lead + a->leniency);
    }
    if (g->has_incident && sc_incident_is_locked(&g->incident)) {
        let_go_of_reticle(g);
        g->touch_sustained = false;
        push_event(g, SC_EVENT_UNLOCKED);
    }
    // Retire the reel and any lingering reaction without judging a missed request or awarding held fire.
    g->has_incident = false;
    g->thought_count = 0;
    g->has_last_result = false;
    g->last_result_tick = -1;
    if (g->cannon_catcher >= 0) {
        if (g->crowd.states[g->cannon_catcher] == SC_CROWD_CATCHING) {
            g->crowd.remaining[g->cannon_catcher] = 0;
        }
        g->cannon_catcher = -1;
    }
    // A parked level switch can move an ordinary phone visit here. End it without a departure shot.
    if (g->has_interlude) {
        interlude_end(g, t);
    }
}

typedef struct crowd_context {
    const sc_game *game;
    int tick;
} crowd_context;

static int crowd_phase(void *context, int figure) {
    const crowd_context *c = context;
    return sc_game_phase(c->game, figure, c->tick);
}

sc_snapshot sc_game_step(sc_game *g, const sc_input *input) {
    int t = g->tick;
    g->event_count = 0;
    memset(g->caught, 0, sizeof(bool) * (size_t)g->figure_count);
    consume_whaley(g, input->frames, input->frame_count);
    const sc_ride_parameters *r = &g->parameters.ride;
    // Apply parking before projecting touch input because it can reposition the kart.
    if (input->repeat >= 0) {
        set_repeat(g, input->repeat);
    }
    if (input->parked >= 0) {
        set_parked(g, input->parked != 0);
    }
    g->done_asked = input->done;
    settle_hold(g);
    defer_thought_for_camera(g, t);
    sc_turret_camera cam = sc_game_camera(g);
    sc_bullpen_cart_on_picture_make(&g->bullpen_cart, &cam, &g->car, &r->bullpen_cart);
    if (g->has_jumbo || g->has_interlude) {
        memset(&g->bullpen_cart, 0, sizeof(g->bullpen_cart));
    }
    // The phone owns touches during an interlude.
    cannon_release release = {0};
    if (!g->has_interlude) {
        finger_phase(g, &input->finger, t, &cam, &release);
    }
    for (int i = 0; i < g->bubble_count;) {
        if (advance_actions(g, i)) {
            remove_bubble_at(g, i);
        } else {
            i++;
        }
    }
    jumbo_phase(g, &cam);
    const sc_beat_parameters *beat = &r->beat;
    g->tempo = beat->slow_bpm + sc_mul(beat->fast_bpm - beat->slow_bpm, g->level);
    int64_t before = g->beat_phase;
    g->beat_phase += g->tempo / 3600;
    bool beat_fell = (g->beat_phase >> 16) != (before >> 16);
    // Score at most once per beat, even when several wheels start bouncing together.
    started_hop started[4];
    int started_count = contacts(g, started);
    if (started_count > 0) {
        int64_t frac = g->beat_phase & 0xFFFF, whole = g->beat_phase >> 16;
        int64_t index = frac <= beat->window ? whole : (SC_ONE - beat->window <= frac ? whole + 1 : -1);
        bool on = index >= 0;
        g->tally.bounces += 1;
        if (!on) {
            g->streak = 0;
        } else if (index != g->last_beat) {
            g->streak = index == g->last_beat + 1 ? g->streak + 1 : 1;
            g->last_beat = index;
            g->tally.on_beat += 1;
            g->tally.points += beat->base_points * (g->streak < beat->streak_cap ? g->streak : beat->streak_cap);
            g->tally.best_streak = g->tally.best_streak > g->streak ? g->tally.best_streak : g->streak;
        }
        for (int s = 0; s < started_count; s++) {
            sc_ride_event *e = push_event(g, SC_EVENT_HOP);
            e->wheel = started[s].wheel;
            e->bubble = started[s].bubble;
            e->flag = on;
        }
    }
    int s = 0;
    bool bouncing = false;
    for (int k = 0; k < 4; k++) {
        if (g->hops[k] > 0) {
            s += sc_wheel_steer(k);
            bouncing = true;
        }
    }
    int steer = s < -1 ? -1 : (s > 1 ? 1 : s);
    // Bounces still score while parked or in a camera visit, but cannot drive the kart.
    bool railed = g->has_parked_at || g->has_jumbo || g->has_interlude ? false : drive(g, steer);
    g->level = bouncing ? sc_min(SC_ONE, g->level + r->hop.rise) : sc_max(0, g->level - r->hop.fall);
    for (int k = 0; k < 4; k++) {
        g->hops[k] = g->hops[k] - 1 > 0 ? g->hops[k] - 1 : 0;
    }
    sc_fixed total = sc_track_total(&g->track);
    if (total / 2 < g->last_progress - g->car.progress) {
        g->lap += 1;
        event_value(g, SC_EVENT_LAP, g->lap);
    } else if (total / 2 < g->car.progress - g->last_progress) {
        g->lap -= 1;
        event_value(g, SC_EVENT_LAP, g->lap);
    }
    g->last_progress = g->car.progress;
    g->tally.laps = g->lap;
    g->unwrapped = sc_muli(total, g->lap) + g->car.progress;
    if (g->repeat_state != SC_REPEAT_OFF && g->repeat_state != SC_REPEAT_INTERLUDE && g->turning == 0 && !g->has_parked_at && !g->has_jumbo
        && !g->has_interlude) {
        if ((g->direction > 0 && g->unwrapped >= g->repeat_hi) || (g->direction < 0 && g->unwrapped <= g->repeat_lo)) {
            start_turnaround(g);
        }
    }
    // Rebuild the camera after driving before choosing or tracking world-space targets.
    fade_toward(g);
    bool quiet = cannon_quiet(g);
    int until = balk_display_until(g);
    bool holding = t < until;
    if (holding && g->next_alarm < until && !(g->has_incident && sc_incident_is_live(&g->incident))) {
        g->next_alarm = until;
        g->alarm_deferred = true;
    }
    if (quiet) {
        cancel_cannon(g, t);
    } else if (release.pending) {
        fire(g, t, &cam, release.aim);
    }
    zoom_toward(g);
    sc_turret_camera cam2 = sc_game_camera(g);
    g->turret = cam2.turret;
    if (!quiet) {
        if (!holding) {
            interlude_phase(g, t, &cam2);
            if (!(g->has_incident && sc_incident_is_live(&g->incident)) && t >= g->next_alarm && !g->has_interlude && !g->interlude_pending) {
                alarm_fire(g, t, &cam2);
            }
        }
        if (g->has_incident && sc_incident_is_live(&g->incident)) {
            watch(g, t, &cam2);
        }
    }
    pitcher_watch(g, t, &cam2);
    defer_thought_for_camera(g, t);
    int subject = crew_subject(g, t);
    if (subject != g->crew) {
        g->crew = subject;
        event_value(g, SC_EVENT_CREW, subject);
    }
    for (int k = 0; k < g->figure_count; k++) {
        if (g->caught[k]) {
            cancel_thoughts(g, k, t, g->parameters.crowd.catch_ticks);
        }
    }
    crowd_context context = {g, t};
    sc_crowd_step(&g->crowd, NULL, g->caught, crowd_phase, &context);
    if (g->has_incident && sc_incident_is_live(&g->incident) && t == g->incident.end) {
        sc_incident inc = g->incident;
        const sc_bubble *held = sc_game_held_bubble(g);
        if (inc.locked >= 0) {
            remove_bubble(g, inc.locked);
            event_id(g, SC_EVENT_POPPED, inc.locked);
            g->incident.locked = -1;
        } else if (held && !(g->ball.state == SC_BALL_CAPTURED && g->ball.bubble == held->id) && (!g->has_jumbo || g->jumbo.bubble != held->id)) {
            int id = held->id;
            remove_bubble(g, id);
            event_id(g, SC_EVENT_POPPED, id);
        }
        finish(g, t, sc_symbol_requires_hot_dog(inc.symbol) ? SC_SHOT_MISSED_REQUEST : SC_SHOT_HELD_FIRE);
    }
    // Resolve the response deadline before selecting the board program for this frame.
    project_jumbotron_bubbles(g, t, &cam2);
    bool lit = false;
    if (g->has_incident && sc_incident_is_live(&g->incident)) {
        lit = ((t - g->incident.beep) / r->alarm.flash_ticks) % 2 == 0;
    }

    sc_snapshot snap;
    memset(&snap, 0, sizeof(snap));
    sc_ride_snapshot *ride = &snap.ride;
    ride->pitcher.in_view = g->in_view;
    ride->pitcher.fade = g->fade;
    ride->pitcher.crew = g->crew;
    ride->pitcher.engaged = g->engaged;
    ride->pitcher.toss_start = g->toss_start;
    ride->pitcher.ball = g->ball;
    ride->pitcher.runner_count = g->runner_count;
    memcpy(ride->pitcher.runners, g->runners, sizeof(g->runners));
    ride->pitcher.has_throw = g->has_throw;
    ride->pitcher.throw_in_play = g->throw_in_play;
    ride->pitcher.attention_from = g->attention_from;
    ride->pitcher.attention_until = g->attention_until;
    sc_repeat_snapshot repeat = {g->repeat_state, g->repeat_lo, g->repeat_hi, g->direction, g->turning, g->unwrapped, g->repeat_ever,
                                 g->parked, g->has_parked_at, g->parked_at, g->parked_ever};
    ride->repeat = repeat;
    sc_interlude_snapshot interlude = {g->interlude_pending, g->interlude_count, g->has_interlude, g->interlude,
                                       g->interlude_next, g->interlude_gap_until, g->interlude_ever};
    ride->interlude = interlude;
    // Keep the lens dry during phone, Whaley, and fan views, and clear it before the next fan reveal.
    bool can_spray = !g->has_interlude && !g->interlude_pending && !g->has_jumbo
                     && !(g->has_incident && sc_incident_on_jumbotron(&g->incident, t)) && t + SC_WATER_TOTAL_TICKS <= g->next_alarm;
    sc_water_schedule_advance(&g->water, t, sc_interlude_round(&interlude), can_spray);
    ride->bubble_count = g->bubble_count;
    ride->bubbles = g->bubbles;
    ride->bullpen_cart = g->bullpen_cart;
    ride->zoom = g->zoom;
    ride->steer = steer;
    ride->railed = railed;
    memcpy(ride->hops, g->hops, sizeof(g->hops));
    ride->level = g->level;
    ride->tempo = g->tempo;
    ride->beat_phase = g->beat_phase;
    ride->beat = beat_fell;
    ride->streak = g->streak;
    ride->last_beat = g->last_beat;
    ride->lap = g->lap;
    ride->next_alarm = g->next_alarm;
    ride->cannon_quiet = quiet;
    ride->has_incident = g->has_incident;
    ride->incident = g->incident;
    ride->lit = lit;
    ride->tally = g->tally;
    ride->has_last_result = g->has_last_result;
    ride->last_result = g->last_result;
    ride->last_result_tick = g->last_result_tick;
    ride->event_count = g->event_count;
    ride->events = g->events;
    ride->has_last_throw = g->has_last_throw;
    ride->last_throw = g->last_throw;
    ride->last_throw_tick = g->last_throw_tick;
    ride->whaley = sc_game_whaley_snapshot(g);
    ride->jumbo.has_zoom = g->has_jumbo;
    ride->jumbo.zoom = g->jumbo;
    ride->jumbo.on = g->jumbo_on;
    ride->jumbo.ever = g->jumbo_ever;
    ride->has_water_spray = g->water.has_latest;
    ride->water_spray = g->water.latest;
    snap.tick = t;
    snap.car = g->car;
    snap.crowd_count = g->crowd.count;
    snap.crowd = g->crowd.states;
    snap.turret = g->turret;
    sc_game_digest_mix(&g->digest, &snap);
    g->tick += 1;
    return snap;
}

// MARK: The digest

void sc_game_digest_mix(sc_digest *d, const sc_snapshot *s) {
    const sc_car *c = &s->car;
    sc_digest_mix(d, s->tick);
    sc_digest_mix(d, c->x);
    sc_digest_mix(d, c->z);
    sc_digest_mix(d, c->heading);
    sc_digest_mix(d, c->yaw_rate);
    sc_digest_mix(d, c->speed);
    sc_digest_mix(d, c->progress);
    sc_digest_mix(d, c->offset);
    sc_digest_mix(d, c->side);
    sc_digest_mix_bool(d, c->off_track);
    sc_crowd_digest_mix(d, s->crowd, s->crowd_count);
    const sc_ride_snapshot *r = &s->ride;
    sc_digest_mix(d, s->turret);
    sc_digest_mix(d, r->zoom);
    sc_digest_mix(d, r->steer);
    sc_digest_mix_bool(d, r->railed);
    sc_digest_mix(d, r->lap);
    for (int k = 0; k < 4; k++) {
        sc_digest_mix(d, r->hops[k]);
    }
    sc_digest_mix(d, r->level);
    sc_digest_mix(d, r->tempo);
    sc_digest_mix(d, r->beat_phase);
    sc_digest_mix_bool(d, r->beat);
    sc_digest_mix(d, r->streak);
    sc_digest_mix(d, r->last_beat);
    sc_digest_mix(d, r->bubble_count);
    for (int i = 0; i < r->bubble_count; i++) {
        const sc_bubble *b = &r->bubbles[i];
        sc_digest_mix(d, b->id);
        sc_digest_mix(d, b->x);
        sc_digest_mix(d, b->y);
        sc_digest_mix(d, b->scale);
        sc_digest_mix_bool(d, b->is_frozen);
        sc_digest_mix_bool(d, b->is_being_moved);
        sc_digest_mix(d, b->uses_left);
    }
    sc_digest_mix(d, r->next_alarm);
    if (r->has_incident) {
        const sc_incident *inc = &r->incident;
        sc_digest_mix(d, inc->beep);
        sc_digest_mix(d, inc->figure);
        sc_digest_mix_bool(d, inc->garden);
        sc_digest_mix(d, inc->symbol);
        sc_digest_mix(d, inc->start);
        sc_digest_mix(d, inc->end);
        sc_digest_mix(d, inc->aim);
        sc_digest_mix(d, inc->locked);
        sc_digest_mix(d, inc->lock_tick);
        sc_digest_mix(d, inc->item);
        sc_digest_mix(d, inc->shot);
        sc_digest_mix(d, inc->ended);
        sc_digest_mix(d, inc->result);
        sc_digest_mix_bool(d, r->lit);
    }
    const sc_ride_tally *ty = &r->tally;
    sc_digest_mix(d, ty->laps);
    sc_digest_mix(d, ty->alarms);
    sc_digest_mix(d, ty->served);
    sc_digest_mix(d, ty->too_soon);
    sc_digest_mix(d, ty->wrong);
    sc_digest_mix(d, ty->held_fire);
    sc_digest_mix(d, ty->garden);
    sc_digest_mix(d, ty->bounces);
    sc_digest_mix(d, ty->on_beat);
    sc_digest_mix(d, ty->points);
    sc_digest_mix(d, ty->best_streak);
    sc_digest_mix(d, r->event_count);
    for (int i = 0; i < r->event_count; i++) {
        int64_t code[8];
        int n = sc_ride_event_code(&r->events[i], code);
        for (int k = 0; k < n; k++) {
            sc_digest_mix(d, code[k]);
        }
    }
    // Mix optional subsystems only after first use, preserving digests for runs that never enter them.
    const sc_pitcher_snapshot *pz = &r->pitcher;
    if (pz->engaged) {
        const sc_ball *b = &pz->ball;
        sc_digest_mix_bool(d, pz->in_view);
        sc_digest_mix(d, pz->fade);
        sc_digest_mix(d, pz->crew);
        sc_digest_mix(d, pz->toss_start);
        sc_digest_mix(d, b->state);
        sc_digest_mix_vec3(d, b->pos);
        sc_digest_mix_vec3(d, b->vel);
        sc_digest_mix(d, b->bubble);
        sc_digest_mix(d, b->depth);
        sc_digest_mix(d, b->since);
        sc_digest_mix_bool(d, b->rolling);
        sc_digest_mix(d, pz->runner_count);
        for (int i = 0; i < pz->runner_count; i++) {
            sc_digest_mix(d, pz->runners[i]);
        }
        if (pz->has_throw) {
            const sc_throw *th = &pz->throw_in_play;
            sc_digest_mix(d, th->captured);
            sc_digest_mix(d, th->released);
            sc_digest_mix(d, th->how);
            sc_digest_mix(d, th->speed);
            sc_digest_mix(d, th->way);
            sc_digest_mix(d, th->ended);
            sc_digest_mix(d, th->who);
            sc_digest_mix(d, th->by);
            sc_digest_mix(d, th->base);
            sc_digest_mix(d, th->outcome);
            sc_digest_mix(d, th->call);
        } else {
            sc_digest_mix(d, -1);
        }
        sc_digest_mix(d, pz->attention_from);
        sc_digest_mix(d, pz->attention_until);
        sc_digest_mix(d, ty->balks);
        sc_digest_mix(d, ty->balk_points);
    }
    const sc_repeat_snapshot *rp = &r->repeat;
    if (rp->ever) {
        sc_digest_mix(d, rp->state);
        sc_digest_mix(d, rp->direction);
        sc_digest_mix(d, rp->turning);
        sc_digest_mix(d, rp->lo);
        sc_digest_mix(d, rp->hi);
    }
    if (rp->parked_ever) {
        sc_digest_mix_bool(d, rp->parked);
        sc_digest_mix(d, rp->has_parked_at ? rp->parked_at : -1);
    }
    const sc_jumbo_snapshot *jb = &r->jumbo;
    if (jb->ever) {
        sc_digest_mix_bool(d, jb->on);
        if (jb->has_zoom) {
            const sc_jumbo_zoom *j = &jb->zoom;
            sc_digest_mix(d, 1);
            sc_digest_mix(d, j->bubble);
            sc_digest_mix(d, j->k);
            sc_digest_mix_bool(d, j->out);
            sc_digest_mix(d, j->yaw);
            sc_digest_mix(d, j->pitch);
            sc_digest_mix(d, j->zoom);
        } else {
            sc_digest_mix(d, 0);
        }
    }
    const sc_interlude_snapshot *il = &r->interlude;
    if (il->ever) {
        sc_digest_mix_bool(d, il->pending);
        sc_digest_mix(d, il->next);
        sc_digest_mix(d, il->gap_until);
        sc_digest_mix(d, il->count);
        if (il->has_on) {
            const sc_interlude *i = &il->on;
            sc_digest_mix(d, 1);
            sc_digest_mix(d, i->fan);
            sc_digest_mix(d, i->number);
            sc_digest_mix(d, i->phase);
            sc_digest_mix(d, i->k);
            sc_digest_mix(d, i->left);
            sc_digest_mix(d, i->shot);
            sc_digest_mix(d, i->yaw);
            sc_digest_mix(d, i->pitch);
            sc_digest_mix(d, i->zoom);
        } else {
            sc_digest_mix(d, 0);
        }
    }
    // Water timing is replay state even though it emits no event and consumes no RNG draw.
    if (r->has_water_spray) {
        sc_digest_mix(d, r->water_spray.round);
        sc_digest_mix(d, r->water_spray.start_tick);
    }
    const sc_whaley_snapshot *wh = &r->whaley;
    if (wh->engaged) {
        sc_digest_mix_bool(d, wh->in_quadrant);
        sc_digest_mix_bool(d, wh->shown);
        sc_digest_mix(d, wh->over_count);
        for (int i = 0; i < wh->over_count; i++) {
            const sc_whaley_over *o = &wh->over[i];
            sc_digest_mix(d, o->id);
            sc_digest_mix(d, o->screen_x);
            sc_digest_mix(d, o->screen_y);
            sc_digest_mix(d, o->size);
            sc_digest_mix_bool(d, o->moved);
            sc_digest_mix(d, o->uses);
            sc_digest_mix_bool(d, o->fixed);
        }
        sc_digest_mix(d, wh->event_count);
        for (int i = 0; i < wh->event_count; i++) {
            int64_t ints[5];
            int n = sc_whaley_event_integers(&wh->events[i], ints);
            for (int k = 0; k < n; k++) {
                sc_digest_mix(d, ints[k]);
            }
        }
        const sc_whaley_observation *state = &wh->observation;
        sc_digest_mix(d, state->number);
        sc_digest_mix_bool(d, state->ready);
        sc_digest_mix(d, sc_fixed_from_double(state->game_time));
        sc_digest_mix(d, state->x);
        sc_digest_mix(d, state->y);
        sc_digest_mix(d, state->width);
        sc_digest_mix(d, state->height);
        sc_digest_mix(d, state->layer.x);
        sc_digest_mix(d, state->layer.y);
        sc_digest_mix_bool(d, state->dead);
        sc_digest_mix_bool(d, state->won);
        sc_digest_mix(d, ty->coins);
        sc_digest_mix(d, ty->goals);
    }
}
