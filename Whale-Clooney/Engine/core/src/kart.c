// WhaleKartCore: Parameters.swift, Track.swift, Car.swift, CanRope.swift, PBDRope.swift, RulesChainRope.swift,
// World.swift, Recording.swift, DemoScript.swift and TextRenderer.swift.

#include "stadium/kart.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// MARK: Parameters

sc_ground sc_field_centre(void) { return sc_g(0, sc_fixed_from_double(45.0)); }

// The stadium kart's lists, checked against this build's capacities when it compiles.
static const double stadium_hitches[] = {-0.5, 0.5};
enum { STADIUM_CANS = 3 };
SC_FITS(SC_COUNT(stadium_hitches), SC_KART_MAX_HITCHES, "the stadium kart's hitches");
SC_FITS(STADIUM_CANS, SC_KART_MAX_CANS_PER_STRING, "the stadium kart's cans per string");
SC_FITS(SC_KART_STADIUM_RING_POINTS, SC_TRACK_MAX_POINTS, "the stadium's ring track");

void sc_kart_parameters_stadium(sc_kart_parameters *p) {
    memset(p, 0, sizeof(*p));
    p->hitch_count = (int)SC_COUNT(stadium_hitches);
    for (int i = 0; i < p->hitch_count; i++) {
        p->hitches[i] = sc_fixed_from_double(stadium_hitches[i]);
    }
    p->cans = STADIUM_CANS;
    p->segment = sc_fixed_from_double(1.2);
    p->can_radius = sc_fixed_from_double(0.15);
    p->hitch_offset = sc_fixed_from_double(1.5);
    p->dt = sc_fixed_from_double(1.0 / 60.0);
    p->gravity = sc_fixed_from_double(9.8);
    p->damping = sc_fixed_from_double(0.98);
    p->ground_friction = sc_fixed_from_double(0.90);
    p->taut_eps = sc_fixed_from_double(0.02);
    p->iterations = 4;
    p->toss_up = sc_fixed_from_double(3.0);
    p->airborne_ticks = 24;
    p->cruise_speed = sc_fixed_from_double(6.0);
    p->accel = sc_fixed_from_double(3.0);
    p->decel = sc_fixed_from_double(6.0);
    p->lookahead = sc_fixed_from_double(8.0);
    p->steer_gain = sc_fixed_from_double(0.3183);
    p->yaw_max = sc_fixed_from_double(0.12);
    p->road_half = sc_fixed_from_double(5.0);
    p->track_count = sc_kart_ring_points(sc_field_centre(), sc_fixed_from_double(62.0), SC_KART_STADIUM_RING_POINTS, 2 * SC_QUARTER, p->track_points);
}

bool sc_kart_parameters_equal(const sc_kart_parameters *a, const sc_kart_parameters *b) {
    if (a->hitch_count != b->hitch_count || a->track_count != b->track_count) {
        return false;
    }
    for (int i = 0; i < a->hitch_count; i++) {
        if (a->hitches[i] != b->hitches[i]) {
            return false;
        }
    }
    for (int i = 0; i < a->track_count; i++) {
        if (a->track_points[i].x != b->track_points[i].x || a->track_points[i].z != b->track_points[i].z) {
            return false;
        }
    }
    return a->cans == b->cans && a->segment == b->segment && a->can_radius == b->can_radius && a->hitch_offset == b->hitch_offset
           && a->dt == b->dt && a->gravity == b->gravity && a->damping == b->damping && a->ground_friction == b->ground_friction
           && a->taut_eps == b->taut_eps && a->iterations == b->iterations && a->toss_up == b->toss_up
           && a->airborne_ticks == b->airborne_ticks && a->cruise_speed == b->cruise_speed && a->accel == b->accel
           && a->decel == b->decel && a->lookahead == b->lookahead && a->steer_gain == b->steer_gain && a->yaw_max == b->yaw_max
           && a->road_half == b->road_half;
}

bool sc_kart_is_right(const sc_kart_parameters *p, int can) {
    return can >= 0 && can < sc_kart_can_count(p) && 0 < p->hitches[sc_kart_string_of(p, can)];
}

int sc_kart_ring_points(sc_ground centre, sc_fixed radius, int count, sc_fixed start, sc_ground *out) {
    int64_t step = SC_TURN / count;
    for (int k = 0; k < count; k++) {
        sc_fixed a = sc_turn_normalize(start - (int64_t)k * step);
        out[k] = sc_g(centre.x + sc_mul(radius, sc_sin(a)), centre.z + sc_mul(radius, sc_cos(a)));
    }
    return count;
}

static sc_ground loop_at(sc_ground c, sc_fixed radius, int64_t b) {
    sc_fixed a = sc_turn_normalize(b);
    return sc_g(c.x + sc_mul(radius, sc_sin(a)), c.z + sc_mul(radius, sc_cos(a)));
}

int sc_kart_loop_points(sc_ground centre, sc_fixed toward, sc_fixed near, sc_fixed far, sc_fixed span, int arc, int turn,
                        sc_ground *out, int cap) {
    int total = 2 * arc + 2 * (turn - 1);
    if (!out) {
        return total;
    }
    sc_fixed mid = (near + far) / 2, r = (far - near) / 2;
    int64_t half = SC_TURN / 2;
    int64_t t = toward, s = span, n = arc - 1, m = turn;
    sc_ground hi = loop_at(centre, mid, t + s), lo = loop_at(centre, mid, t - s);
    int middle = arc / 2, at = 0;
#define PUT(p)             \
    do {                   \
        if (at < cap) {    \
            out[at] = (p); \
        }                  \
        at++;              \
    } while (0)
    for (int k = middle; k < arc; k++) {
        PUT(loop_at(centre, near, t - s + (2 * s * k) / n));
    }
    for (int k = 1; k < turn; k++) {
        PUT(loop_at(hi, r, t + s + half - (half * k) / m));
    }
    for (int k = 0; k < arc; k++) {
        PUT(loop_at(centre, far, t + s - (2 * s * k) / n));
    }
    for (int k = 1; k < turn; k++) {
        PUT(loop_at(lo, r, t - s - (half * k) / m));
    }
    for (int k = 0; k < middle; k++) {
        PUT(loop_at(centre, near, t - s + (2 * s * k) / n));
    }
#undef PUT
    return total;
}

// MARK: Track

void sc_track_init(sc_track *t, const sc_ground *points, int count, sc_fixed road_half) {
    t->count = count;
    t->road_half = road_half;
    t->cumulative[0] = 0;
    for (int i = 0; i < count; i++) {
        t->points[i] = points[i];
    }
    for (int i = 0; i < count; i++) {
        sc_ground a = points[i], b = points[(i + 1) % count];
        sc_ground e = sc_g(b.x - a.x, b.z - a.z);
        t->segment[i] = e;
        sc_fixed length = sc_sqrt(sc_mul(e.x, e.x) + sc_mul(e.z, e.z));
        t->segment_length[i] = length;
        t->cumulative[i + 1] = t->cumulative[i] + length;
    }
}

void sc_track_init_parameters(sc_track *t, const sc_kart_parameters *p) { sc_track_init(t, p->track_points, p->track_count, p->road_half); }

sc_track_location sc_track_locate(const sc_track *t, sc_fixed x, sc_fixed z) {
    sc_fixed best_d2 = 0, best_t = 0;
    int best = -1;
    for (int i = 0; i < t->count; i++) {
        sc_ground a = t->points[i], e = t->segment[i];
        sc_fixed px = x - a.x, pz = z - a.z;
        sc_fixed len2 = sc_mul(e.x, e.x) + sc_mul(e.z, e.z);
        sc_fixed dot = sc_mul(px, e.x) + sc_mul(pz, e.z);
        sc_fixed k = sc_clamp(sc_div(dot, len2), 0, SC_ONE);
        sc_fixed cx = a.x + sc_mul(e.x, k), cz = a.z + sc_mul(e.z, k);
        sc_fixed dx = x - cx, dz = z - cz;
        sc_fixed d2 = sc_mul(dx, dx) + sc_mul(dz, dz);
        if (best < 0 || d2 < best_d2) {
            best_d2 = d2;
            best = i;
            best_t = k;
        }
    }
    sc_ground a = t->points[best], e = t->segment[best];
    sc_fixed cx = a.x + sc_mul(e.x, best_t), cz = a.z + sc_mul(e.z, best_t);
    sc_track_location l;
    l.side = sc_div(sc_mul(x - cx, e.z) - sc_mul(z - cz, e.x), t->segment_length[best]);
    l.progress = t->cumulative[best] + sc_mul(t->segment_length[best], best_t);
    l.offset = sc_sqrt(best_d2);
    l.segment = best;
    return l;
}

static int segment_at(const sc_track *t, sc_fixed d) {
    int i = 0;
    while (i < t->count - 1 && t->cumulative[i + 1] <= d) {
        i++;
    }
    return i;
}

sc_ground sc_track_point(const sc_track *t, sc_fixed s) {
    sc_fixed d = sc_floor_mod(s, sc_track_total(t));
    int i = segment_at(t, d);
    sc_fixed length = t->segment_length[i];
    sc_fixed k = 0 < length ? sc_clamp(sc_div(d - t->cumulative[i], length), 0, SC_ONE) : 0;
    sc_ground a = t->points[i], e = t->segment[i];
    return sc_g(a.x + sc_mul(e.x, k), a.z + sc_mul(e.z, k));
}

sc_ground sc_track_direction(const sc_track *t, sc_fixed s) {
    sc_fixed d = sc_floor_mod(s, sc_track_total(t));
    int i = segment_at(t, d);
    sc_fixed length = t->segment_length[i];
    sc_ground e = t->segment[i];
    return 0 < length ? sc_g(sc_div(e.x, length), sc_div(e.z, length)) : sc_g(0, SC_ONE);
}

// MARK: Car

static void car_relocate(sc_car *c, const sc_track *t) {
    sc_track_location at = sc_track_locate(t, c->x, c->z);
    c->progress = at.progress;
    c->offset = at.offset;
    c->side = at.side;
    c->segment = at.segment;
}

void sc_car_init(sc_car *c, const sc_kart_parameters *p, const sc_track *t) {
    (void)p;
    memset(c, 0, sizeof(*c));
    c->x = t->points[0].x;
    c->z = t->points[0].z;
    c->heading = sc_bearing(t->segment[0].x, t->segment[0].z);
    car_relocate(c, t);
}

bool sc_car_equal(const sc_car *a, const sc_car *b) {
    return a->x == b->x && a->z == b->z && a->heading == b->heading && a->yaw_rate == b->yaw_rate && a->speed == b->speed
           && a->progress == b->progress && a->offset == b->offset && a->side == b->side && a->segment == b->segment
           && a->off_track == b->off_track;
}

sc_vec3 sc_car_hitch(const sc_car *c, const sc_kart_parameters *p, int string) {
    sc_vec3 f = sc_forward(c->heading), r = sc_right(c->heading);
    sc_fixed h = p->hitches[string];
    return sc_v3(c->x - sc_mul(f.x, p->hitch_offset) + sc_mul(r.x, h), p->can_radius, c->z - sc_mul(f.z, p->hitch_offset) + sc_mul(r.z, h));
}

sc_vec3 sc_car_local_to_world(const sc_car *c, const sc_kart_parameters *p, sc_fixed dx, sc_fixed dz) {
    sc_vec3 f = sc_forward(c->heading), r = sc_right(c->heading);
    sc_fixed along = dz - p->hitch_offset;
    return sc_v3(c->x + sc_mul(r.x, dx) + sc_mul(f.x, along), p->can_radius, c->z + sc_mul(r.z, dx) + sc_mul(f.z, along));
}

sc_vec3 sc_car_local_velocity_to_world(const sc_car *c, sc_fixed vx, sc_fixed vz) {
    sc_vec3 f = sc_forward(c->heading), r = sc_right(c->heading);
    return sc_v3(sc_mul(r.x, vx) + sc_mul(f.x, vz), 0, sc_mul(r.z, vx) + sc_mul(f.z, vz));
}

void sc_car_world_to_local(const sc_car *c, const sc_kart_parameters *p, sc_fixed wx, sc_fixed wz, sc_fixed *dx, sc_fixed *dz) {
    sc_vec3 f = sc_forward(c->heading), r = sc_right(c->heading);
    sc_fixed ex = wx - c->x, ez = wz - c->z;
    *dx = sc_mul(r.x, ex) + sc_mul(r.z, ez);
    *dz = sc_mul(f.x, ex) + sc_mul(f.z, ez) + p->hitch_offset;
}

void sc_car_step(sc_car *c, const sc_kart_parameters *p, const sc_track *t) {
    sc_vec3 r = sc_right(c->heading);
    sc_ground aim = sc_track_point(t, c->progress + p->lookahead);
    sc_fixed dx = aim.x - c->x, dz = aim.z - c->z;
    sc_fixed side = sc_mul(dx, r.x) + sc_mul(dz, r.z);
    sc_fixed d2 = sc_mul(dx, dx) + sc_mul(dz, dz);
    c->yaw_rate = 0 < d2 ? sc_clamp(sc_div(sc_mul(sc_mul(p->steer_gain, c->speed), side), d2), -p->yaw_max, p->yaw_max) : 0;
    c->heading = sc_turn_normalize(c->heading + sc_mul(c->yaw_rate, p->dt));
    c->speed += sc_clamp(p->cruise_speed - c->speed, -sc_mul(p->decel, p->dt), sc_mul(p->accel, p->dt));
    sc_vec3 f = sc_forward(c->heading);
    c->x += sc_mul(sc_mul(f.x, c->speed), p->dt);
    c->z += sc_mul(sc_mul(f.z, c->speed), p->dt);
    car_relocate(c, t);
    c->off_track = p->road_half < c->offset;
}

bool sc_car_step_steered(sc_car *c, const sc_kart_parameters *p, const sc_track *t, sc_fixed steer, sc_fixed rail_half) {
    sc_fixed turn = sc_mul(sc_mul(sc_clamp(steer, -SC_ONE, SC_ONE), p->yaw_max), p->dt);
    c->heading = sc_turn_normalize(c->heading + turn);
    c->speed += sc_clamp(p->cruise_speed - c->speed, -sc_mul(p->decel, p->dt), sc_mul(p->accel, p->dt));
    sc_vec3 f = sc_forward(c->heading);
    c->x += sc_mul(sc_mul(f.x, c->speed), p->dt);
    c->z += sc_mul(sc_mul(f.z, c->speed), p->dt);
    sc_track_location at = sc_track_locate(t, c->x, c->z);
    bool railed = false;
    if (rail_half < at.offset) {
        // Limit rail correction to full steering speed so the following camera stays smooth.
        sc_ground centre = sc_track_point(t, at.progress);
        sc_fixed nx = sc_div(c->x - centre.x, at.offset), nz = sc_div(c->z - centre.z, at.offset);
        c->x = centre.x + sc_mul(nx, rail_half);
        c->z = centre.z + sc_mul(nz, rail_half);
        sc_ground e = sc_track_direction(t, at.progress);
        int64_t d = sc_turn_normalize(sc_bearing(e.x, e.z) - c->heading);
        if (d > SC_TURN / 2) {
            d -= SC_TURN;
        }
        if (d > SC_QUARTER) {
            d -= SC_TURN / 2;
        } else if (d < -SC_QUARTER) {
            d += SC_TURN / 2;
        }
        int64_t most = sc_mul(p->yaw_max, p->dt);
        d = d < -most ? -most : (d > most ? most : d);
        c->heading = sc_turn_normalize(c->heading + d);
        turn += d;
        at = sc_track_locate(t, c->x, c->z);
        railed = true;
    }
    c->yaw_rate = sc_div(turn, p->dt);
    c->progress = at.progress;
    c->offset = at.offset;
    c->side = at.side;
    c->segment = at.segment;
    c->off_track = p->road_half < c->offset;
    return railed;
}

// MARK: Ropes

const char *sc_rope_model_name(sc_rope_model m) { return m == SC_ROPE_RULES ? "a" : "b"; }

int sc_rope_model_parse(const char *s) {
    if (strcmp(s, "a") == 0) {
        return SC_ROPE_RULES;
    }
    if (strcmp(s, "b") == 0) {
        return SC_ROPE_PBD;
    }
    return -1;
}

bool sc_rope_input_equal(const sc_rope_input *a, const sc_rope_input *b) {
    return a->held == b->held && a->dx == b->dx && a->dz == b->dz && a->toss == b->toss && a->tvx == b->tvx && a->tvz == b->tvz;
}

static void initial_cans(const sc_kart_parameters *p, const sc_car *car, sc_vec3 *out) {
    sc_vec3 f = sc_forward(car->heading);
    int at = 0;
    for (int s = 0; s < p->hitch_count; s++) {
        sc_vec3 h = sc_car_hitch(car, p, s);
        for (int k = 0; k < p->cans; k++) {
            sc_fixed along = sc_muli(p->segment, k + 1);
            out[at++] = sc_v3(h.x - sc_mul(f.x, along), p->can_radius, h.z - sc_mul(f.z, along));
        }
    }
}

void sc_kart_reach(const sc_kart_parameters *p, int string, int place, sc_fixed dx, sc_fixed dz, sc_fixed *out_dx, sc_fixed *out_dz) {
    sc_fixed hx = p->hitches[string];
    sc_fixed ex = dx - hx, ez = dz;
    sc_fixed length = sc_sqrt(sc_mul(ex, ex) + sc_mul(ez, ez));
    sc_fixed limit = sc_muli(p->segment, place + 1);
    if (limit < length) {
        ex = sc_div(sc_mul(ex, limit), length);
        ez = sc_div(sc_mul(ez, limit), length);
    }
    *out_dx = hx + ex;
    *out_dz = ez;
}

void sc_rope_init(sc_rope *r, sc_rope_model model, const sc_kart_parameters *p, const sc_car *car) {
    memset(r, 0, sizeof(*r));
    r->model = model;
    r->held = -1;
    int n = sc_kart_can_count(p);
    initial_cans(p, car, r->pos);
    for (int i = 0; i < n; i++) {
        r->prev[i] = r->pos[i];
        r->grounded[i] = true;
    }
}

/// Place the held can, shared by both models; returns the held index after a toss (-1) or the can.
static int place_held(sc_rope *r, const sc_kart_parameters *p, const sc_car *car, const sc_rope_input *input, int n) {
    int per = p->cans;
    r->held = input->held >= 0 && input->held < n ? input->held : -1;
    if (r->held < 0) {
        return -1;
    }
    int i = r->held;
    sc_fixed dx, dz;
    sc_kart_reach(p, i / per, i % per, input->dx, input->dz, &dx, &dz);
    r->pos[i] = sc_car_local_to_world(car, p, dx, dz);
    return i;
}

static void pbd_step(sc_rope *r, const sc_kart_parameters *p, const sc_car *car, const sc_rope_input *input, sc_rope_report *out) {
    int n = sc_kart_can_count(p), per = p->cans;
    sc_vec3 hitches[SC_KART_MAX_HITCHES];
    for (int s = 0; s < p->hitch_count; s++) {
        hitches[s] = sc_car_hitch(car, p, s);
    }
    sc_fixed dt = p->dt, dt2 = sc_mul(dt, dt);
    int i = place_held(r, p, car, input, n);
    if (i >= 0) {
        if (input->toss) {
            sc_vec3 tv = sc_car_local_velocity_to_world(car, input->tvx, input->tvz);
            r->prev[i] = sc_v3_sub(r->pos[i], sc_v3(sc_mul(tv.x, dt), sc_mul(p->toss_up, dt), sc_mul(tv.z, dt)));
            r->held = -1;
        } else {
            r->prev[i] = r->pos[i];
        }
    }
    int held = r->held;
    sc_fixed gdt2 = sc_mul(p->gravity, dt2);
    for (int k = 0; k < n; k++) {
        if (k == held) {
            continue;
        }
        sc_vec3 vel = sc_v3_sub(r->pos[k], r->prev[k]);
        if (r->grounded[k]) {
            vel = sc_v3(sc_mul(vel.x, p->ground_friction), vel.y, sc_mul(vel.z, p->ground_friction));
        }
        vel = sc_v3_scaled(vel, p->damping);
        r->prev[k] = r->pos[k];
        r->pos[k] = sc_v3(r->pos[k].x + vel.x, r->pos[k].y + vel.y - gdt2, r->pos[k].z + vel.z);
    }
    for (int it = 0; it < p->iterations; it++) {
        bool last = it == p->iterations - 1;
        for (int k = 0; k < n; k++) {
            int place = k % per;
            sc_vec3 anchor = place == 0 ? hitches[k / per] : r->pos[k - 1];
            sc_vec3 d = sc_v3_sub(r->pos[k], anchor);
            sc_fixed length = sc_v3_length(d);
            if (last) {
                r->taut[k] = p->segment - p->taut_eps <= length;
                r->tension[k] = p->segment < length ? length - p->segment : 0;
            }
            if (length <= p->segment) {
                continue;
            }
            sc_vec3 corr = sc_v3_scaled_to(d, length, length - p->segment);
            if (place == 0) {
                if (held != k) {
                    r->pos[k] = sc_v3_sub(r->pos[k], corr);
                }
            } else if (held == k) {
                r->pos[k - 1] = sc_v3_add(r->pos[k - 1], corr);
            } else if (held == k - 1) {
                r->pos[k] = sc_v3_sub(r->pos[k], corr);
            } else {
                sc_vec3 h = sc_v3_half(corr);
                r->pos[k - 1] = sc_v3_add(r->pos[k - 1], h);
                r->pos[k] = sc_v3_sub(r->pos[k], h);
            }
        }
        for (int k = 0; k < n; k++) {
            if (r->pos[k].y < p->can_radius) {
                r->pos[k].y = p->can_radius;
            }
        }
    }
    out->count = n;
    out->event_count = 0;
    for (int k = 0; k < n; k++) {
        bool was = r->grounded[k];
        r->grounded[k] = r->pos[k].y <= p->can_radius + p->taut_eps;
        if (r->grounded[k] && !was) {
            out->events[out->event_count++] = k;
        }
    }
    for (int k = 0; k < n; k++) {
        out->strain[k] = 0 < r->tension[k] ? sc_div(r->tension[k], p->segment) : 0;
        out->cans[k].position = r->pos[k];
        out->cans[k].grounded = r->grounded[k];
        out->cans[k].held = k == held;
        out->cans[k].taut = r->taut[k];
    }
}

static void rules_forward(sc_rope *r, const sc_kart_parameters *p, int s, sc_vec3 hitch) {
    int per = p->cans;
    for (int k = 0; k < per; k++) {
        int i = s * per + k;
        sc_vec3 anchor = k == 0 ? hitch : r->pos[i - 1];
        sc_vec3 d = sc_v3_sub(r->pos[i], anchor);
        sc_fixed length = sc_v3_length(d);
        r->taut[i] = p->segment - p->taut_eps <= length;
        if (p->segment < length && i != r->held) {
            r->pos[i] = sc_v3_add(anchor, sc_v3_scaled_to(d, length, p->segment));
        }
    }
}

static void rules_backward(sc_rope *r, const sc_kart_parameters *p, int s, int top) {
    int per = p->cans;
    for (int k = top - 1; k >= 0; k--) {
        int i = s * per + k;
        sc_vec3 next = r->pos[i + 1];
        sc_vec3 d = sc_v3_sub(r->pos[i], next);
        sc_fixed length = sc_v3_length(d);
        if (p->segment < length) {
            r->pos[i] = sc_v3_add(next, sc_v3_scaled_to(d, length, p->segment));
        }
    }
}

static void rules_step(sc_rope *r, const sc_kart_parameters *p, const sc_car *car, const sc_rope_input *input, sc_rope_report *out) {
    int n = sc_kart_can_count(p), per = p->cans;
    out->event_count = 0;
    sc_vec3 hitches[SC_KART_MAX_HITCHES];
    for (int s = 0; s < p->hitch_count; s++) {
        hitches[s] = sc_car_hitch(car, p, s);
    }
    int i = place_held(r, p, car, input, n);
    if (i >= 0) {
        r->air[i] = 0;
        if (input->toss) {
            r->air[i] = p->airborne_ticks;
            r->airvel[i] = sc_car_local_velocity_to_world(car, input->tvx, input->tvz);
            r->held = -1;
        }
    }
    // Use a triangular height arc to match the rules model, rather than ballistic gravity.
    for (int k = 0; k < n; k++) {
        if (r->air[k] == 0) {
            continue;
        }
        sc_vec3 v = r->airvel[k];
        int half = p->airborne_ticks >> 1;
        int steps = r->air[k] <= half ? r->air[k] : p->airborne_ticks - r->air[k];
        sc_fixed arc = sc_muli(sc_mul(p->toss_up, p->dt), steps);
        r->pos[k] = sc_v3(r->pos[k].x + sc_mul(v.x, p->dt), p->can_radius + arc, r->pos[k].z + sc_mul(v.z, p->dt));
        r->air[k] -= 1;
        if (r->air[k] == 0) {
            r->pos[k].y = p->can_radius;
            out->events[out->event_count++] = k;
        }
    }
    // Propagate the held constraint backward, then forward, so a taut string stays straight.
    for (int s = 0; s < p->hitch_count; s++) {
        sc_vec3 hitch = hitches[s];
        rules_forward(r, p, s, hitch);
        if (r->held >= 0 && r->held / per == s) {
            int top = r->held % per;
            if (top > 0) {
                rules_backward(r, p, s, top);
                rules_forward(r, p, s, hitch);
            }
            sc_vec3 d = sc_v3_sub(r->pos[r->held], hitch);
            sc_fixed dist = sc_v3_length(d);
            sc_fixed total = sc_muli(p->segment, top + 1);
            if (total < dist) {
                for (int k = 0; k < top; k++) {
                    r->pos[s * per + k] = sc_v3_add(hitch, sc_v3_scaled_to(d, sc_muli(SC_ONE, top + 1), sc_muli(SC_ONE, k + 1)));
                }
            }
        }
    }
    out->count = n;
    for (int k = 0; k < n; k++) {
        if (r->air[k] == 0) {
            r->pos[k].y = p->can_radius;
        }
        sc_vec3 anchor = k % per == 0 ? hitches[k / per] : r->pos[k - 1];
        sc_fixed length = sc_v3_length(sc_v3_sub(r->pos[k], anchor));
        out->strain[k] = p->segment < length ? sc_div(length - p->segment, p->segment) : 0;
    }
    for (int k = 0; k < n; k++) {
        out->cans[k].position = r->pos[k];
        out->cans[k].grounded = r->air[k] == 0;
        out->cans[k].held = k == r->held;
        out->cans[k].taut = r->taut[k];
    }
}

void sc_rope_step(sc_rope *r, const sc_kart_parameters *p, const sc_car *car, const sc_rope_input *input, sc_rope_report *out) {
    if (r->model == SC_ROPE_RULES) {
        rules_step(r, p, car, input, out);
    } else {
        pbd_step(r, p, car, input, out);
    }
}

// MARK: World

int sc_world_snapshot_held(const sc_world_snapshot *s) {
    for (int i = 0; i < s->report->count; i++) {
        if (s->report->cans[i].held) {
            return i;
        }
    }
    return -1;
}

void sc_world_init(sc_world *w, const sc_kart_parameters *p, sc_rope_model model) {
    memset(w, 0, sizeof(*w));
    w->parameters = *p;
    w->model = model;
    sc_track_init_parameters(&w->track, &w->parameters);
    sc_car_init(&w->car, &w->parameters, &w->track);
    sc_rope_init(&w->rope, model, &w->parameters, &w->car);
}

sc_world_snapshot sc_world_step(sc_world *w, const sc_rope_input *input) {
    sc_rope_step(&w->rope, &w->parameters, &w->car, input, &w->report);
    sc_car_step(&w->car, &w->parameters, &w->track);
    if (w->car.off_track) {
        w->off_track_ticks += 1;
    }
    sc_world_snapshot s = {w->tick, w->car, &w->report};
    w->tick += 1;
    return s;
}

void sc_kart_digest_mix(sc_digest *d, const sc_world_snapshot *s) {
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
    for (int i = 0; i < s->report->count; i++) {
        const sc_can_state *can = &s->report->cans[i];
        sc_digest_mix_vec3(d, can->position);
        sc_digest_mix(d, (can->grounded ? 1 : 0) | (can->held ? 2 : 0) | (can->taut ? 4 : 0));
    }
    for (int i = 0; i < s->report->event_count; i++) {
        sc_digest_mix(d, 1);
        sc_digest_mix(d, s->report->events[i]);
    }
}

// MARK: Recordings and the demo

void sc_kart_recording_free(sc_kart_recording *r) {
    free(r->inputs);
    r->inputs = NULL;
    r->count = 0;
}

static sc_fixed ramp(sc_fixed a, sc_fixed b, int t, int t0, int t1) { return a + sc_floor_div((b - a) * (int64_t)(t - t0), (int64_t)(t1 - t0)); }

sc_rope_input sc_demo_input(int t) {
#define F(v) sc_fixed_from_double(v)
    sc_rope_input in = sc_rope_input_none();
    if (300 <= t && t < 330) {
        in.held = 4, in.dx = ramp(F(0.5), F(2.5), t, 300, 330), in.dz = F(-2.0);
    } else if (330 <= t && t < 600) {
        in.held = 4, in.dx = F(2.5), in.dz = F(-2.0);
    } else if (600 <= t && t < 630) {
        in.held = 4, in.dx = ramp(F(2.5), F(0.5), t, 600, 630), in.dz = F(-2.0);
    } else if (900 <= t && t < 1080) {
        in.held = 2, in.dx = F(-6.0), in.dz = F(-4.0);
    } else if (1300 <= t && t < 1330) {
        in.held = 1, in.dx = F(-1.5), in.dz = F(-1.5);
    } else if (t == 1330) {
        in.held = 1, in.dx = F(-1.5), in.dz = F(-1.5), in.toss = true, in.tvx = F(-2.0), in.tvz = F(1.0);
    } else if (2000 <= t && t < 2020) {
        in.held = 3, in.dx = F(1.0), in.dz = F(-1.0);
    } else if (t == 2020) {
        in.held = 3, in.dx = F(1.0), in.dz = F(-1.0), in.toss = true, in.tvx = F(1.5), in.tvz = F(-2.0);
    }
    return in;
#undef F
}

void sc_demo_recording(sc_kart_recording *out, sc_rope_model model, const sc_kart_parameters *p) {
    if (p) {
        out->parameters = *p;
    } else {
        sc_kart_parameters_stadium(&out->parameters);
    }
    out->model = model;
    out->count = SC_DEMO_TICKS;
    out->inputs = malloc(sizeof(sc_rope_input) * SC_DEMO_TICKS);
    for (int t = 0; t < SC_DEMO_TICKS; t++) {
        out->inputs[t] = sc_demo_input(t);
    }
}

// MARK: Text

char *sc_kart_text_frame(const sc_world_snapshot *s, const sc_track *t, int cols, int rows, double metres_per_cell) {
    sc_text_grid grid;
    sc_text_grid_init(&grid, cols, rows);
    double cx = sc_fixed_to_double(s->car.x), cz = sc_fixed_to_double(s->car.z);
#define CELL(X, Z, R, C)                                              \
    do {                                                              \
        (C) = sc_text_round(((X) - cx) / metres_per_cell) + cols / 2; \
        (R) = rows / 2 - sc_text_round(((Z) - cz) / metres_per_cell); \
    } while (0)
    int n = t->count;
    for (int i = 0; i < n; i++) {
        sc_ground a = t->points[i], b = t->points[(i + 1) % n];
        int steps = (int)(sc_fixed_to_double(t->segment_length[i]) / metres_per_cell);
        if (steps < 1) {
            steps = 1;
        }
        double ax = sc_fixed_to_double(a.x), az = sc_fixed_to_double(a.z);
        double bx = sc_fixed_to_double(b.x), bz = sc_fixed_to_double(b.z);
        for (int k = 0; k <= steps; k++) {
            double x = ax + (bx - ax) * (double)k / (double)steps;
            double z = az + (bz - az) * (double)k / (double)steps;
            int r, c;
            CELL(x, z, r, c);
            sc_text_grid_put(&grid, '.', r, c);
        }
    }
    for (int i = 0; i < s->report->count; i++) {
        const sc_can_state *can = &s->report->cans[i];
        int r, c;
        CELL(sc_fixed_to_double(can->position.x), sc_fixed_to_double(can->position.z), r, c);
        sc_text_grid_put(&grid, can->held ? 'O' : (can->grounded ? 'o' : '*'), r, c);
    }
    int r, c;
    CELL(cx, cz, r, c);
    sc_text_grid_put(&grid, 'W', r, c);
#undef CELL
    char *text = sc_text_grid_text(&grid);
    sc_text_grid_free(&grid);
    return text;
}

void sc_kart_text_status(const sc_world_snapshot *s, char *out, size_t size) {
    char x[32], z[32], heading[32], yaw[32], speed[32], progress[32], side[32];
    sc_text_fmt(sc_fixed_to_double(s->car.x), 1, x, sizeof x);
    sc_text_fmt(sc_fixed_to_double(s->car.z), 1, z, sizeof z);
    sc_text_fmt(sc_text_degrees(s->car.heading), 0, heading, sizeof heading);
    sc_text_fmt(sc_fixed_to_double(s->car.yaw_rate), 4, yaw, sizeof yaw);
    sc_text_fmt(sc_fixed_to_double(s->car.speed), 1, speed, sizeof speed);
    sc_text_fmt(sc_fixed_to_double(s->car.progress), 0, progress, sizeof progress);
    sc_text_fmt(sc_fixed_to_double(s->car.side), 2, side, sizeof side);
    char taut[SC_KART_MAX_CANS * 2 + 1];
    size_t at = 0;
    for (int i = 0; i < s->report->count; i++) {
        if (i > 0) {
            taut[at++] = ',';
        }
        taut[at++] = s->report->cans[i].taut ? '1' : '0';
    }
    taut[at] = '\0';
    snprintf(out, size, "t=%d x=%s z=%s heading=%sdeg yaw=%s speed=%s s=%s side=%s%s held=%d taut=[%s]", s->tick, x, z, heading, yaw, speed,
             progress, side, s->car.off_track ? "!" : "", sc_world_snapshot_held(s), taut);
}
