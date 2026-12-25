// FieldCast (stadium/field_cast.h): StadiumKit's Presentation/FieldCast.swift, with FigureConstruction.along and
// .segment (Figures/FigureModel.swift), ported line by line: Float where the Swift uses Float, in its order.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"
#include "stadium/field_cast.h"
#include "stadium/shirt.h"

// MARK: FigureRig's vector helpers

/// FigureRig.length and .unit (a zero vector becomes up).
static float flength(sc_v3f v) { return sqrtf(dot(v, v)); }
static sc_v3f unit(sc_v3f v) {
    float n = flength(v);
    return n > 1e-6f ? divs(v, n) : V(0, 1, 0);
}
static sc_v3f neg(sc_v3f v) { return V(-v.x, -v.y, -v.z); }
static sc_v3f v3(const float p[3]) { return V(p[0], p[1], p[2]); }

void sc_figure_along(sc_v3f a, sc_v3f b, sc_v3f out[3]) {
    sc_v3f y = unit(sub(b, a));
    sc_v3f ref = fabsf(y.x) < 0.9f ? V(1, 0, 0) : V(0, 0, 1);
    sc_v3f x = unit(sub(ref, mul(y, dot(ref, y))));
    out[0] = x, out[1] = y, out[2] = cross(x, y);
}

void sc_field_glove_frame(sc_v3f x, sc_v3f y, sc_v3f z, sc_v3f out[3]) {
    if (z.z > 0) {
        out[0] = neg(x), out[1] = y, out[2] = neg(z);
    } else {
        out[0] = x, out[1] = y, out[2] = z;
    }
}

static void set_target(fc_hand_targets *t, int side, sc_v3f at) {
    t->set[side] = 1;
    t->at[side][0] = at.x, t->at[side][1] = at.y, t->at[side][2] = at.z;
}

static sc_v3f target(const fc_hand_targets *t, int side) { return v3(t->at[side]); }

// MARK: The cast

static sc_v3f ground(double x, double z) { return sc_scene_xyz(x, 0, z); }

static sc_v3f toward(sc_v3f from, sc_v3f to) {
    sc_v3f d = sub(to, from);
    d.y = 0;
    return flength(d) > 1e-4f ? unit(d) : V(0, 0, -1);
}

/// SceneMapping.mound: the rubber in stadium coordinates.
#define MOUND_X 0.0
#define MOUND_Y 0.25
#define MOUND_Z 18.44

static void add_athlete(sc_field_cast *c, int64_t seed, const char *name, int role, sc_v3f at, sc_v3f facing, float crouch, int base) {
    int variant = sc_cast_variant(c->package, role, seed, c->count, "field");
    if (variant < 0 || c->count >= SC_FIELD_ATHLETES) {
        return;
    }
    sc_athlete *a = &c->athletes[c->count++];
    snprintf(a->name, sizeof a->name, "%s", name);
    a->role = role;
    a->variant = variant;
    a->ground = at;
    a->facing = facing;
    a->crouch = crouch;
    a->base = base;
}

void sc_field_cast_make(sc_field_cast *out, const sc_cast_package *p, int64_t seed, const sc_stadium_parameters *parameters) {
    memset(out, 0, sizeof *out);
    out->package = p;
    sc_v3f plate = ground(0, 0);
    sc_v3f mound = ground(MOUND_X, MOUND_Z);
    add_athlete(out, seed, "pitcher", SC_ROLE_PITCHER, add(mound, V(0, (float)MOUND_Y, 0)), toward(mound, plate), 0, -1);
    const sc_fielder *all = sc_fielders();
    for (int k = 0; k < SC_FIELDER_COUNT; k++) {
        const sc_fielder *f = &all[k];
        sc_v3f at = ground(sc_fixed_to_double(f->x), sc_fixed_to_double(f->z));
        if (strcmp(f->name, "catcher") == 0) {
            add_athlete(out, seed, f->name, SC_ROLE_CATCHER, at, toward(at, mound), 0.95f, -1);
        } else if (strcmp(f->name, "batter") == 0) {
            add_athlete(out, seed, f->name, SC_ROLE_BATTER, at, toward(at, add(ground(0, -0.4), V(1, 0, 0))), 0.15f, -1);
        } else if (strcmp(f->name, "umpire") == 0) {
            add_athlete(out, seed, f->name, SC_ROLE_OFFICIAL, at, toward(at, mound), 0.35f, -1);
        } else {
            bool outfield = f->who == SC_CATCHER_OUTFIELD;
            add_athlete(out, seed, f->name, outfield ? SC_ROLE_OUTFIELDER : SC_ROLE_INFIELDER, at, toward(at, plate), outfield ? 0.08f : 0.22f, -1);
        }
    }
    // Runners face the mound from their bases (chapter 25).
    static const char *const bases[3] = {"runner on first", "runner on second", "runner on third"};
    for (int k = 0; k < 3; k++) {
        sc_vec3 spot = sc_runner_spot(k);
        sc_v3f at = ground(sc_fixed_to_double(spot.x), sc_fixed_to_double(spot.z));
        add_athlete(out, seed, bases[k], SC_ROLE_RUNNER, at, toward(at, mound), 0.25f, k);
    }
    out->bat_gripped = p->constructed_props;
    out->pitch = parameters->ride.pitcher;
    out->balk_ticks = parameters->ride.alarm.result_shown;
    out->coverage_ticks = parameters->ride.pitcher.crew_after_call;
}

const sc_person *sc_field_person(const sc_field_cast *c, int i) { return sc_cast_person(c->package, c->athletes[i].role, c->athletes[i].variant); }

int sc_field_athlete_named(const sc_field_cast *c, const char *name) {
    for (int i = 0; i < c->count; i++) {
        if (strcmp(c->athletes[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

bool sc_athlete_state_equal(const sc_athlete_state *a, const sc_athlete_state *b) {
    bool same_action = a->action == b->action;
    if (same_action && (a->action == SC_ACTION_TOSS || a->action == SC_ACTION_FOLLOW_THROUGH)) {
        same_action = a->bin == b->bin;
    } else if (same_action && a->action == SC_ACTION_CATCHING) {
        same_action = a->reach == b->reach && a->phase == b->phase;
    }
    return a->pose == b->pose && a->signal == b->signal && a->heading == b->heading && a->gaze[0] == b->gaze[0] && a->gaze[1] == b->gaze[1] &&
           same_action && a->offset.x == b->offset.x && a->offset.y == b->offset.y && a->offset.z == b->offset.z;
}

bool sc_field_is_visible(const sc_field_cast *c, int i, const sc_snapshot *s) {
    if (i < 0 || i >= c->count) {
        return false;
    }
    if (c->athletes[i].base < 0) {
        return true;
    }
    for (int k = 0; k < s->ride.pitcher.runner_count; k++) {
        if (s->ride.pitcher.runners[k] == c->athletes[i].base) {
            return true;
        }
    }
    return false;
}

int sc_field_heading(sc_v3f v) {
    float a = atan2f(v.x, -v.z);
    float step = 2 * FPI / (float)SC_FIELD_HEADINGS;
    return ((int)roundf(a / step) % SC_FIELD_HEADINGS + SC_FIELD_HEADINGS) % SC_FIELD_HEADINGS;
}

sc_v3f sc_field_facing(int heading) {
    float a = (float)heading * 2 * FPI / (float)SC_FIELD_HEADINGS;
    return V(sinf(a), 0, -cosf(a));
}

// MARK: Chapter 25: performance bound to the play

bool sc_field_selected(const sc_field_cast *c, const sc_snapshot *s, int *athlete, int *at) {
    const sc_pitcher_snapshot *pz = &s->ride.pitcher;
    if (!pz->has_throw || pz->throw_in_play.ended < 0 || s->tick < pz->throw_in_play.ended ||
        !(pz->ball.state == SC_BALL_SETTLED || pz->ball.state == SC_BALL_DEAD)) {
        return false;
    }
    const sc_throw *th = &pz->throw_in_play;
    const char *name;
    switch (th->who) {
    case SC_CATCHER_AT_PLATE:
    case SC_CATCHER_AT_BASE:
    case SC_CATCHER_OUTFIELD:
        if (th->by < 0 || th->by >= SC_FIELDER_COUNT) {
            return false;
        }
        name = sc_fielders()[th->by].name;
        break;
    case SC_CATCHER_PITCHER:
        name = "pitcher";
        break;
    default:
        return false;
    }
    int i = sc_field_athlete_named(c, name);
    if (i < 0) {
        return false;
    }
    *athlete = i;
    *at = th->ended;
    return true;
}

bool sc_field_carries_glove(const sc_field_cast *c, int i) {
    int role = c->athletes[i].role;
    return !(role == SC_ROLE_BATTER || role == SC_ROLE_OFFICIAL || role == SC_ROLE_RUNNER);
}

bool sc_field_fielding(const sc_field_cast *c, const sc_snapshot *s, int *athlete, int *at) {
    int i, when;
    if (!sc_field_selected(c, s, &i, &when) || !sc_field_carries_glove(c, i)) {
        return false;
    }
    *athlete = i;
    *at = when;
    return true;
}

bool sc_field_home_side(int role) {
    return role == SC_ROLE_PITCHER || role == SC_ROLE_CATCHER || role == SC_ROLE_INFIELDER || role == SC_ROLE_OUTFIELDER;
}

/// The call the tick has reached: s.ride.lastThrow once the tick is at or past its tick.
static const sc_throw_status *call_of(const sc_snapshot *s) {
    return s->ride.has_last_throw && s->tick >= s->ride.last_throw_tick ? &s->ride.last_throw : NULL;
}

int sc_field_signal(const sc_field_cast *c, int i, const sc_snapshot *s) {
    const sc_athlete *a = &c->athletes[i];
    const sc_throw_status *call = call_of(s);
    int since = s->tick - s->ride.last_throw_tick;
    if (a->role == SC_ROLE_PITCHER && call && sc_outcome_is_balk(call->outcome) && since < c->balk_ticks) {
        return FC_SIGNAL_EXASPERATED;
    }
    if (s->ride.pitcher.ball.state == SC_BALL_FLYING) {
        return FC_SIGNAL_ALARMED;
    }
    if (call && !sc_outcome_is_balk(call->outcome) && since < c->coverage_ticks && sc_field_home_side(a->role)) {
        return FC_SIGNAL_HAPPY;
    }
    return FC_SIGNAL_PENSIVE;
}

static sc_athlete_state state_make(int pose, int signal, int heading, float gx, float gy) {
    sc_athlete_state st;
    memset(&st, 0, sizeof st);
    st.pose = pose;
    st.signal = signal;
    st.heading = heading;
    st.gaze[0] = gx;
    st.gaze[1] = gy;
    st.action = SC_ACTION_NONE;
    return st;
}

void sc_field_gaze(sc_v3f g, sc_v3f facing, sc_v3f point, float out[2]) {
    sc_v3f flat = V(point.x - g.x, 0, point.z - g.z);
    float far = fmax_s(1, flength(flat));
    float up = point.y - (g.y + 1.6f);
    sc_v3f right = cross(facing, V(0, 1, 0));
    float across = atan2f(dot(flat, right), dot(flat, facing));
    // Tenths, so a moving ball reuses a handful of faces rather than one per tick.
    float a = across / (FPI / 4), b = up / far * 2;
    out[0] = roundf(fmax_s(-1, fmin_s(1, a)) * 10) / 10;
    out[1] = roundf(fmax_s(-1, fmin_s(1, b)) * 10) / 10;
}

float sc_field_glove_top(const sc_field_cast *c, int i) {
    const fc_figure_build *b = &sc_field_person(c, i)->build;
    return (b->foot + b->shin + b->thigh + b->torso * 0.9f) * b->head + (b->upperArm + b->forearm) * b->head * 0.72f;
}

int sc_field_catch_reach(const sc_field_cast *c, int i, float height) {
    float top_ = sc_field_glove_top(c, i);
    return (int)floorf(fmin_s(top_, fmax_s(SC_FIELD_LOW_GLOVE, height)) / SC_FIELD_REACH_BIN);
}

/// FieldCast.reachPoint: where the glove reaches in figure space for a catch height bin, and the crouch.
static sc_v3f reach_point(const sc_field_cast *c, int i, int reach, float *crouch) {
    const sc_athlete *a = &c->athletes[i];
    const fc_figure_build *b = &sc_field_person(c, i)->build;
    float y = fmax_s(SC_FIELD_WORLD_BALL, (float)reach * SC_FIELD_REACH_BIN);
    float side = -(b->shoulders * (b->width * b->head) / 2 + 0.06f);
    if (y < 0.9f) {
        *crouch = fmax_s(a->crouch, SC_FIELD_GROUND_CROUCH);
        return V(side * 0.8f, y, -0.55f);
    }
    *crouch = fmin_s(a->crouch, 0.2f);
    return V(side, y, y > sc_field_glove_top(c, i) - 0.25f ? -0.25f : -0.45f);
}

float sc_field_ground_height(sc_v3f p) { return fc_field_ground(p.x, -p.z, (float)MOUND_Z, (float)MOUND_Y); }

sc_v3f sc_field_on_ground(sc_v3f p) { return V(p.x, fmax_s(p.y, sc_field_ground_height(p) + SC_FIELD_WORLD_BALL), p.z); }

static sc_v3f lunge_offset(const sc_field_cast *c, int i, int heading, int reach, sc_v3f point) {
    const sc_athlete *a = &c->athletes[i];
    float crouch;
    sc_v3f l = reach_point(c, i, reach, &crouch);
    sc_v3f forward = sc_field_facing(heading), up = V(0, 1, 0);
    sc_v3f right = cross(forward, up);
    sc_v3f at = sub(add(add(a->ground, mul(right, l.x)), mul(up, l.y)), mul(forward, l.z));
    sc_v3f offset = sub(point, at);
    // The step lands on the drawn ground (down the mound's slope for the pitcher); a high ball adds the leap.
    float drop = sc_field_ground_height(add(a->ground, V(offset.x, 0, offset.z))) - a->ground.y;
    offset.y = fmax_s(0, fmin_s(SC_FIELD_LEAP_MAX, offset.y - drop)) + drop;
    return offset;
}

static sc_athlete_state catch_state(const sc_field_cast *c, int i, const sc_snapshot *s, int age, int signal) {
    const sc_athlete *a = &c->athletes[i];
    sc_v3f point = sc_field_on_ground(sc_scene(s->ride.pitcher.ball.pos));
    int heading = sc_field_heading(toward(a->ground, point));
    int recovered = SC_FIELD_LUNGE_TICKS + SC_FIELD_RECOVERY_BINS * SC_FIELD_RECOVERY_BIN;
    if (age >= recovered) {
        sc_athlete_state st = state_make(FC_POSE_STANCE, signal, heading, 0, 0);
        st.action = SC_ACTION_HOLDING;
        return st;
    }
    int reach = sc_field_catch_reach(c, i, point.y - sc_field_ground_height(point));
    sc_v3f full = lunge_offset(c, i, heading, reach, point);
    if (age < SC_FIELD_LUNGE_TICKS) {
        sc_athlete_state st = state_make(FC_POSE_TRACK, signal, heading, 0, 0.2f);
        st.action = SC_ACTION_CATCHING, st.reach = reach, st.phase = 0, st.offset = full;
        return st;
    }
    int phase = SC_FIELD_RECOVERY_BINS < 1 + (age - SC_FIELD_LUNGE_TICKS) / SC_FIELD_RECOVERY_BIN ? SC_FIELD_RECOVERY_BINS
                                                                                                    : 1 + (age - SC_FIELD_LUNGE_TICKS) / SC_FIELD_RECOVERY_BIN;
    float back = sc_smoothstep((double)phase / (double)SC_FIELD_RECOVERY_BINS);
    sc_athlete_state st = state_make(FC_POSE_TRACK, signal, heading, 0, 0);
    st.action = SC_ACTION_CATCHING, st.reach = reach, st.phase = phase, st.offset = mul(full, 1 - back);
    return st;
}

sc_athlete_state sc_field_state(const sc_field_cast *c, int i, const sc_snapshot *s) {
    const sc_athlete *a = &c->athletes[i];
    const sc_pitcher_snapshot *pz = &s->ride.pitcher;
    sc_v3f ball = sc_scene(pz->ball.pos);
    int rest = sc_field_heading(a->facing);
    int signal = sc_field_signal(c, i, s);
    const sc_throw_status *call = call_of(s);
    int since = s->tick - s->ride.last_throw_tick;
    // The selected glove at the actual catch point, then the ball held.
    int picked, at;
    bool has_caught = sc_field_fielding(c, s, &picked, &at) && picked == i;
    sc_athlete_state caught;
    if (has_caught) {
        caught = catch_state(c, i, s, s->tick - at, signal);
    }
    // The body reacts to a call for Revision 2's reaction time; the face keeps the table's signal for its whole clock.
    int balk_window = c->balk_ticks < SC_FIELD_REACT_TICKS ? c->balk_ticks : SC_FIELD_REACT_TICKS;
    int coverage_window = c->coverage_ticks < SC_FIELD_REACT_TICKS ? c->coverage_ticks : SC_FIELD_REACT_TICKS;
    bool balk = a->role == SC_ROLE_PITCHER && call && sc_outcome_is_balk(call->outcome) && since < balk_window;
    bool covered = call && !sc_outcome_is_balk(call->outcome) && since < coverage_window && sc_field_home_side(a->role);
    if (balk || covered) {
        sc_athlete_state st = state_make(FC_POSE_REACT, signal, has_caught ? caught.heading : rest, 0, 0);
        st.offset = has_caught ? caught.offset : V(0, 0, 0);
        return st;
    }
    if (has_caught) {
        return caught;
    }
    // The pitcher presents the ball, raises the hand in the upper toss and follows through after the release.
    if (a->role == SC_ROLE_PITCHER) {
        if (pz->ball.state == SC_BALL_TOSSING) {
            int cycle = c->pitch.toss_air + c->pitch.toss_held;
            int k = ((s->tick - pz->toss_start) % cycle + cycle) % cycle;
            sc_athlete_state st = state_make(FC_POSE_STANCE, signal, rest, 0, -0.2f);
            st.action = SC_ACTION_TOSS, st.bin = k / SC_FIELD_TOSS_BIN;
            return st;
        }
        if (pz->ball.state == SC_BALL_CAPTURED) {
            sc_athlete_state st = state_make(FC_POSE_STANCE, signal, rest, 0, 0);
            st.action = SC_ACTION_SET;
            return st;
        }
        if (pz->ball.state == SC_BALL_FLYING && s->tick - pz->ball.since < SC_FIELD_FOLLOW_TICKS) {
            int age = s->tick - pz->ball.since;
            sc_athlete_state st = state_make(FC_POSE_STANCE, signal, rest, 0, 0);
            st.action = SC_ACTION_FOLLOW_THROUGH, st.bin = (age > 0 ? age : 0) / SC_FIELD_FOLLOW_BIN;
            return st;
        }
    }
    // Attention follows the live ball; the batter keeps his lead shoulder to the mound and turns only his eyes, and
    // runners face the mound.
    bool live = pz->ball.state == SC_BALL_FLYING || pz->ball.state == SC_BALL_TOSSING || pz->ball.state == SC_BALL_CAPTURED;
    if (live && a->role != SC_ROLE_RUNNER) {
        float gaze[2];
        sc_field_gaze(a->ground, a->role == SC_ROLE_BATTER ? a->facing : toward(a->ground, ball), ball, gaze);
        if (a->role == SC_ROLE_BATTER) {
            return state_make(FC_POSE_STANCE, signal, rest, gaze[0], gaze[1]);
        }
        int to = sc_field_heading(toward(a->ground, ball));
        // The catcher keeps his target and the official his offset stance while they follow the ball.
        if (a->role == SC_ROLE_CATCHER || a->role == SC_ROLE_OFFICIAL) {
            return state_make(FC_POSE_STANCE, signal, to, gaze[0], gaze[1]);
        }
        return state_make(FC_POSE_TRACK, signal, to, gaze[0], gaze[1]);
    }
    return state_make(FC_POSE_STANCE, signal, rest, 0, 0);
}

// MARK: Frames and depictions

sc_frame sc_field_frame(const sc_field_cast *c, int i, const sc_athlete_state *state) {
    sc_v3f forward = sc_field_facing(state->heading), up = V(0, 1, 0);
    sc_frame f = {add(c->athletes[i].ground, state->offset), cross(forward, up), up, neg(forward)};
    return f;
}

sc_v3f sc_field_pocket(const sc_field_cast *c, int i, const fc_skeleton *s) {
    float u = 0.4f * sc_field_person(c, i)->build.head / 43;
    sc_v3f along[3], f[3];
    sc_figure_along(v3(s->elbows[0]), v3(s->hands[0]), along);
    sc_field_glove_frame(along[0], along[1], along[2], f);
    return add(add(v3(s->hands[0]), mul(f[1], 18 * u)), mul(f[2], 6.2f * u + SC_FIELD_WORLD_BALL));
}

/// FigureRig.standing with these targets and no side lean, as the corrections take it.
static void standing(const sc_field_cast *c, int i, int pose, float crouch, const fc_hand_targets *t, fc_skeleton *out) {
    sc_person_standing(sc_field_person(c, i), pose, crouch, 0, t, out);
}

/// FieldCast.pocketed: the left wrist target that seats the glove's pocket on targets.left.
static sc_v3f pocketed(const sc_field_cast *c, int i, int pose, float crouch, const fc_hand_targets *targets) {
    sc_v3f want = target(targets, 0);
    fc_hand_targets t = *targets;
    for (int k = 0; k < 2; k++) {
        fc_skeleton sk;
        standing(c, i, pose, crouch, &t, &sk);
        sc_v3f at = sc_field_pocket(c, i, &sk);
        set_target(&t, 0, add(target(&t, 0), sub(want, at)));
    }
    return target(&t, 0);
}

/// FieldCast.tossPalm: the throwing palm at a tick of the toss cycle.
static sc_v3f toss_palm(const sc_field_cast *c, int k) {
    sc_vec3 g = c->pitch.glove;
    sc_v3f ball = V((float)sc_fixed_to_double(g.x), (float)sc_fixed_to_double(g.y), -(float)sc_fixed_to_double(g.z));
    sc_v3f cup = add(ball, mul(V(0.42f, -0.91f, 0), SC_FIELD_WORLD_BALL));
    if (!(k < c->pitch.toss_air)) {
        return cup;
    }
    float tau = (float)k / (float)c->pitch.toss_air;
    return add(cup, V(0, 0.25f * sinf(FPI * tau), -0.05f * sinf(FPI * tau)));
}

/// FieldCast.followPalm: the throwing palm through the follow-through, u from the release (0) to its end (1).
static sc_v3f follow_palm(const sc_field_cast *c, int i, float u) {
    const sc_athlete *a = &c->athletes[i];
    const fc_figure_build *b = &sc_field_person(c, i)->build;
    float h = b->head;
    fc_skeleton rest;
    standing(c, i, FC_POSE_STANCE, a->crouch, NULL, &rest);
    sc_v3f shoulder = v3(rest.shoulders[1]);
    sc_v3f start = sub(toss_palm(c, c->pitch.toss_air), shoulder);
    float reach = (0.97f * (b->upperArm + b->forearm) + 0.08f) * h;
    sc_v3f over = unit(V(0, 0.7f, -0.7f));
    sc_v3f across = unit(sub(V(-0.3f * b->shoulders * (b->width * b->head), (b->foot + b->shin) * h * 1.4f, -0.45f), shoulder));
    if (u < 0.5f) {
        float k = u * 2;
        float out = flength(start) + (reach - flength(start)) * sc_smoothstep((double)k);
        return add(shoulder, mul(unit(add(mul(unit(start), 1 - k), mul(over, k))), out));
    }
    float k = (u - 0.5f) * 2;
    return add(shoulder, mul(unit(add(mul(over, 1 - k), mul(across, k))), reach));
}

/// FieldCast.palmed: the right wrist target that puts the palm's centre on want.
static sc_v3f palmed(const sc_field_cast *c, int i, int pose, float crouch, const fc_hand_targets *targets, sc_v3f want) {
    float h = sc_field_person(c, i)->build.head;
    fc_hand_targets t = *targets;
    set_target(&t, 1, want);
    for (int k = 0; k < 2; k++) {
        fc_skeleton sk;
        standing(c, i, pose, crouch, &t, &sk);
        sc_v3f along[3];
        sc_figure_along(v3(sk.elbows[1]), v3(sk.hands[1]), along);
        sc_v3f palm = add(v3(sk.hands[1]), mul(along[1], 0.08f * h));
        set_target(&t, 1, add(target(&t, 1), sub(want, palm)));
    }
    return target(&t, 1);
}

/// FieldCast.holdPoint: the glove before the chest.
static sc_v3f hold_point(const sc_field_cast *c, int i) {
    const fc_figure_build *b = &sc_field_person(c, i)->build;
    return V(-0.12f, (b->foot + b->shin + b->thigh + b->torso * 0.55f) * b->head, -0.42f);
}

/// FieldCast.catcherTarget: the glove up before the chest, the pocket toward the mound.
static sc_v3f catcher_target(const sc_field_cast *c, int i) {
    fc_skeleton sk;
    standing(c, i, FC_POSE_STANCE, c->athletes[i].crouch, NULL, &sk);
    sc_v3f chest = add(v3(sk.hip), mul(sub(v3(sk.neck), v3(sk.hip)), 0.55f));
    return add(chest, V(-0.05f, 0.1f, -0.3f));
}

/// FieldCast.batGrip: the batter's ready grip with a constructed bat, both palms on the handle.
static fc_hand_targets bat_grip(const sc_field_cast *c, int i, int pose) {
    fc_hand_targets t;
    memset(&t, 0, sizeof t);
    if (!c->bat_gripped || i < 0 || i >= c->count || c->athletes[i].role != SC_ROLE_BATTER) {
        return t;
    }
    const sc_athlete *a = &c->athletes[i];
    float h = sc_field_person(c, i)->build.head;
    fc_skeleton sk;
    standing(c, i, pose, a->crouch, NULL, &sk);
    sc_v3f direction = unit(V(SC_FIELD_BAT_X, SC_FIELD_BAT_Y, SC_FIELD_BAT_Z));
    sc_v3f mid = add(v3(sk.shoulders[1]), V(-0.16f * h, -0.32f * h, -0.58f * h));
    sc_v3f lower = sub(mid, mul(direction, SC_FIELD_BAT_GRIP * SC_FIELD_BAT_UNIT));
    sc_v3f upper = add(mid, mul(direction, SC_FIELD_BAT_GRIP * SC_FIELD_BAT_UNIT));
    set_target(&t, 0, sub(lower, mul(unit(sub(lower, v3(sk.shoulders[0]))), 0.14f * h)));
    set_target(&t, 1, sub(upper, mul(unit(sub(upper, v3(sk.shoulders[1]))), 0.14f * h)));
    return t;
}

void sc_field_depiction(const sc_field_cast *c, int i, const sc_athlete_state *state, sc_depiction *out) {
    const sc_athlete *a = &c->athletes[i];
    sc_person_state person = {state->pose, state->signal, {state->gaze[0], state->gaze[1]}};
    fc_hand_targets targets = bat_grip(c, i, state->pose);
    float crouch = a->crouch;
    switch (state->action) {
    case SC_ACTION_TOSS:
        set_target(&targets, 1, palmed(c, i, state->pose, crouch, &targets, toss_palm(c, state->bin * SC_FIELD_TOSS_BIN + SC_FIELD_TOSS_BIN / 2)));
        break;
    case SC_ACTION_SET:
        set_target(&targets, 1, palmed(c, i, state->pose, crouch, &targets, toss_palm(c, c->pitch.toss_air)));
        break;
    case SC_ACTION_FOLLOW_THROUGH: {
        float u = fmin_s(1, ((float)state->bin + 0.5f) * (float)SC_FIELD_FOLLOW_BIN / (float)SC_FIELD_FOLLOW_TICKS);
        set_target(&targets, 1, palmed(c, i, state->pose, crouch, &targets, follow_palm(c, i, u)));
        break;
    }
    case SC_ACTION_CATCHING: {
        float meet_crouch;
        sc_v3f meet = reach_point(c, i, state->reach, &meet_crouch);
        sc_v3f hold = hold_point(c, i);
        float k = sc_smoothstep((double)state->phase / (double)SC_FIELD_RECOVERY_BINS);
        set_target(&targets, 0, add(meet, mul(sub(hold, meet), k)));
        crouch = meet_crouch + (a->crouch - meet_crouch) * k;
        set_target(&targets, 0, pocketed(c, i, state->pose, crouch, &targets));
        break;
    }
    case SC_ACTION_HOLDING:
        set_target(&targets, 0, hold_point(c, i));
        set_target(&targets, 0, pocketed(c, i, state->pose, crouch, &targets));
        break;
    default:
        if (a->role == SC_ROLE_CATCHER && state->pose == FC_POSE_STANCE) {
            set_target(&targets, 0, catcher_target(c, i));
        }
        break;
    }
    float side = a->role == SC_ROLE_OFFICIAL ? SC_FIELD_OFFICIAL_LEAN : 0;
    sc_depiction_standing(out, sc_field_person(c, i), &person, crouch, side, &targets);
}

sc_v3f sc_field_ball_position(const sc_field_cast *c, const sc_snapshot *s) {
    sc_v3f core = sc_field_on_ground(sc_scene(s->ride.pitcher.ball.pos));
    int i, at;
    if (!sc_field_fielding(c, s, &i, &at)) {
        return core;
    }
    int age = s->tick - at;
    sc_athlete_state state = sc_field_state(c, i, s);
    sc_depiction d;
    sc_field_depiction(c, i, &state, &d);
    sc_v3f pocket = sc_field_pocket(c, i, &d.skeleton);
    sc_frame f = sc_field_frame(c, i, &state);
    sc_v3f world = sc_frame_point(&f, pocket);
    float join = fmin_s(1, (float)age / (float)SC_FIELD_LUNGE_TICKS);
    return add(core, mul(sub(world, core), join));
}

// MARK: Equipment

static const fc_part *first_named(const fc_part *parts, int count, const char *name) {
    for (int k = 0; k < count; k++) {
        if (strcmp(parts[k].name, name) == 0) {
            return &parts[k];
        }
    }
    return NULL;
}

static sc_frame frame_of(sc_v3f origin, sc_v3f x, sc_v3f y, sc_v3f z, float scale) {
    sc_frame f = {origin, mul(x, scale), mul(y, scale), mul(z, scale)};
    return f;
}

sc_equipment sc_field_equipment(const sc_field_cast *c, int i, const sc_depiction *d, const fc_part *parts, int count) {
    sc_equipment e;
    memset(&e, 0, sizeof e);
    const sc_athlete *a = &c->athletes[i];
    if (a->role == SC_ROLE_OFFICIAL || a->role == SC_ROLE_RUNNER) {
        return e;
    }
    float h = d->person->build.head;
    sc_anchors anchors;
    sc_anchors_from_parts(d, parts, count, &anchors);
    const fc_part *hand = first_named(parts, count, "hand");
    if (c->package->constructed_props && !d->person->stacked) {
        if (a->role == SC_ROLE_BATTER) {
            // FieldCast.bat: the axis from the lower grip to the upper, the knob 28.5 study units below their midpoint.
            sc_v3f lower = anchors.left_grip, upper = anchors.right_grip;
            sc_v3f span = sub(upper, lower);
            sc_v3f along = flength(span) > 0.02f ? unit(span) : unit(V(SC_FIELD_BAT_X, SC_FIELD_BAT_Y, SC_FIELD_BAT_Z));
            sc_v3f knob = sub(divs(add(lower, upper), 2), mul(along, 28.5f * SC_FIELD_BAT_UNIT));
            sc_v3f ref = fabsf(along.z) < 0.9f ? V(0, 0, 1) : V(1, 0, 0);
            sc_v3f x = unit(cross(along, ref));
            e.kit = SC_KIT_BAT;
            e.frame = frame_of(knob, x, along, cross(x, along), 1);
            return e;
        }
        // FieldCast.glove: the heel at the wrist, the fingers along the hand, sized to the athlete's head (the file's is
        // 0.38 m).
        if (!hand) {
            return e;
        }
        sc_v3f f[3];
        sc_field_glove_frame(v3(hand->ax), v3(hand->ay), v3(hand->az), f);
        e.kit = SC_KIT_GLOVE;
        e.frame = frame_of(v3(d->skeleton.hands[0]), f[0], f[1], f[2], h / 0.38f);
        return e;
    }
    if (a->role == SC_ROLE_BATTER) {
        // A segment from the hands' midpoint along the accepted direction, 0.84 m (the file's frame).
        sc_v3f grip = divs(add(anchors.left_grip, anchors.right_grip), 2);
        sc_v3f tip = add(grip, mul(unit(V(SC_FIELD_BAT_X, SC_FIELD_BAT_Y, SC_FIELD_BAT_Z)), SC_FIELD_BAT_LENGTH));
        sc_v3f along[3];
        sc_figure_along(grip, tip, along);
        e.kit = SC_KIT_BAT;
        e.frame = frame_of(grip, along[0], along[1], along[2], 1);
        return e;
    }
    // The glove on the fielding hand's grip, on the hand's own axes, sized by the head height (the file's is one).
    e.kit = SC_KIT_GLOVE;
    e.frame = frame_of(anchors.left_grip, hand ? v3(hand->ax) : V(1, 0, 0), hand ? v3(hand->ay) : V(0, 1, 0), hand ? v3(hand->az) : V(0, 0, 1), h);
    return e;
}

// MARK: Club marks

static const struct {
    const char *name;
    int number;
} numbers[] = {{"pitcher", 21},       {"catcher", 8},          {"first baseman", 14},   {"second baseman", 4}, {"shortstop", 6},
               {"third baseman", 12}, {"left fielder", 9},     {"center fielder", 3},   {"right fielder", 17}, {"batter", 25},
               {"runner on first", 2}, {"runner on second", 11}, {"runner on third", 30}};

int sc_field_number(const sc_field_cast *c, int i) {
    if (i < 0 || i >= c->count) {
        return -1;
    }
    for (size_t k = 0; k < sizeof numbers / sizeof numbers[0]; k++) {
        if (strcmp(numbers[k].name, c->athletes[i].name) == 0) {
            return numbers[k].number;
        }
    }
    return -1;
}

bool sc_field_has_marks(const sc_field_cast *c, int i) {
    if (sc_field_number(c, i) < 0 || sc_field_person(c, i)->stacked) {
        return false;
    }
    int pattern = sc_field_person(c, i)->look.pattern;
    return pattern == FC_PATTERN_BAND || pattern == FC_PATTERN_SIDES;
}

typedef struct segment {
    float x0, y0, x1, y1;
} segment;

/// FieldCast.segments: a broad numeral on a 3 x 5 cell, stroke 0.9.
static int segments(int digit, segment out[7]) {
    const segment a = {0.5f, 4.1f, 2.5f, 5}, b = {2.1f, 2.5f, 3, 4.5f}, c = {2.1f, 0.5f, 3, 2.5f}, d = {0.5f, 0, 2.5f, 0.9f}, e = {0, 0.5f, 0.9f, 2.5f},
                  f = {0, 2.5f, 0.9f, 4.5f}, g = {0.5f, 2.05f, 2.5f, 2.95f};
    const segment one[2] = {{1.05f, 0, 1.95f, 5}, {0.3f, 3.8f, 1.05f, 4.6f}};
    segment list[7];
    int n = 0;
#define S(...)                                                                                                                                                 \
    do {                                                                                                                                                       \
        const segment all[] = {__VA_ARGS__};                                                                                                                   \
        n = (int)(sizeof all / sizeof all[0]);                                                                                                                 \
        memcpy(list, all, sizeof all);                                                                                                                         \
    } while (0)
    switch (digit) {
    case 0: S(a, b, c, d, e, f); break;
    case 1: S(one[0], one[1]); break;
    case 2: S(a, b, g, e, d); break;
    case 3: S(a, b, g, c, d); break;
    case 4: S(f, g, b, c); break;
    case 5: S(a, f, g, c, d); break;
    case 6: S(a, f, g, e, c, d); break;
    case 7: S(a, b, c); break;
    case 8: S(a, b, c, d, e, f, g); break;
    default: S(a, b, c, d, f, g); break;
    }
#undef S
    memcpy(out, list, sizeof(segment) * (size_t)n);
    return n;
}

static bool in_names(const char *name, const char *const *names, int count) {
    for (int k = 0; k < count; k++) {
        if (strcmp(name, names[k]) == 0) {
            return true;
        }
    }
    return false;
}

/// FieldCast.surface: where a ray first meets the named ellipsoid parts, and the surface normal there.
static bool surface(const fc_part *body, int count, const char *const *names, int name_count, sc_v3f origin, sc_v3f dir, sc_v3f *point, sc_v3f *normal) {
    bool found = false;
    float best_t = 0;
    for (int k = 0; k < count; k++) {
        const fc_part *p = &body[k];
        if (p->shape != 0 || !in_names(p->name, names, name_count)) {
            continue;
        }
        sc_v3f ax = v3(p->ax), ay = v3(p->ay), az = v3(p->az);
        sc_v3f o = sub(origin, v3(p->centre));
        sc_v3f lo = V(dot(o, ax) / p->radii[0], dot(o, ay) / p->radii[1], dot(o, az) / p->radii[2]);
        sc_v3f ld = V(dot(dir, ax) / p->radii[0], dot(dir, ay) / p->radii[1], dot(dir, az) / p->radii[2]);
        float a = dot(ld, ld), h = dot(lo, ld), c = dot(lo, lo) - 1;
        float disc = h * h - a * c;
        if (!(a > 1e-12f) || !(disc >= 0)) {
            continue;
        }
        float t = (-h - sqrtf(disc)) / a;
        if (!(t > 0)) {
            continue;
        }
        if (found && best_t <= t) {
            continue;
        }
        sc_v3f q = add(lo, mul(ld, t));
        found = true;
        best_t = t;
        *normal = unit(add(add(mul(ax, q.x / p->radii[0]), mul(ay, q.y / p->radii[1])), mul(az, q.z / p->radii[2])));
        *point = add(origin, mul(dir, t));
    }
    return found;
}

static fc_part box(const char *name, sc_v3f centre, sc_v3f ax, sc_v3f ay, sc_v3f az, sc_v3f radii, int slot) {
    fc_part p;
    memset(&p, 0, sizeof p);
    snprintf(p.name, sizeof p.name, "%s", name);
    p.shape = 1;
    p.slot = slot;
    p.centre[0] = centre.x, p.centre[1] = centre.y, p.centre[2] = centre.z;
    p.ax[0] = ax.x, p.ax[1] = ax.y, p.ax[2] = ax.z;
    p.ay[0] = ay.x, p.ay[1] = ay.y, p.ay[2] = ay.z;
    p.az[0] = az.x, p.az[1] = az.y, p.az[2] = az.z;
    p.radii[0] = radii.x, p.radii[1] = radii.y, p.radii[2] = radii.z;
    return p;
}

int sc_field_numeral(const sc_field_cast *c, int i, const sc_depiction *d, const fc_part *parts, int count, fc_part *out, int cap) {
    int n = sc_field_number(c, i);
    if (!sc_field_has_marks(c, i) || n < 0) {
        return 0;
    }
    static const char *const parts_of_shirt[] = {"chest", "belly", "stripe", "side-band"};
    const fc_figure_build *b = &d->person->build;
    const sc_shirt shirt = sc_shirt_make(b, false);
    const fc_skeleton *s = &d->skeleton;
    sc_v3f hip = v3(s->hip), neck = v3(s->neck);
    sc_v3f torso[3];
    sc_figure_along(hip, neck, torso);
    float length = flength(sub(neck, hip));
    sc_v3f centre = add(hip, mul(sub(neck, hip), 0.64f));
    float u = length / 3 / 5;
    int digits[4], dc = 0;
    char text[16];
    snprintf(text, sizeof text, "%d", n);
    for (const char *ch = text; *ch && dc < 4; ch++) {
        digits[dc++] = *ch - '0';
    }
    float advance = 3.8f * u;
    float total = (float)dc * 3 * u + (float)(dc - 1 > 0 ? dc - 1 : 0) * 0.8f * u;
    sc_v3f right = torso[0], up = torso[1], outward = torso[2];
    float plane = b->chest * b->head * 0.56f + 0.006f;
    int written = 0;
    for (int k = 0; k < dc; k++) {
        float x0 = -total / 2 + (float)k * advance;
        segment segs[7];
        int sn = segments(digits[k], segs);
        for (int g = 0; g < sn; g++) {
            const segment *seg = &segs[g];
            float cx = x0 + (seg->x0 + seg->x1) / 2 * u;
            float cy = ((seg->y0 + seg->y1) / 2 - 2.5f) * u;
            sc_v3f axis = add(add(centre, mul(right, cx)), mul(up, cy));
            sc_v3f at = add(axis, mul(outward, plane)), normal = outward, hit, hit_normal;
            // The number is visible only on the fine body. Fit each stroke to the back of that mesh.
            float z, local[3];
            if (sc_shirt_surface(&shirt, cx, length * 0.64f + cy, true, &z, local)) {
                normal = add(add(mul(right, local[0]), mul(up, local[1])), mul(outward, local[2]));
                at = add(add(axis, mul(outward, z)), mul(normal, 0.006f));
            } else if (surface(parts, count, parts_of_shirt, 4, add(axis, mul(outward, 2)), neg(outward), &hit, &hit_normal)) {
                at = add(hit, mul(hit_normal, 0.006f));
                normal = hit_normal;
            }
            sc_v3f ax = unit(sub(right, mul(normal, dot(right, normal))));
            sc_v3f ay = cross(normal, ax);
            if (written < cap) {
                out[written++] = box("numeral", at, ax, ay, normal, V((seg->x1 - seg->x0) / 2 * u, (seg->y1 - seg->y0) / 2 * u, 0.004f), FC_PAINT_ACCENT);
            }
        }
    }
    return written;
}

int sc_field_cap_device(const sc_field_cast *c, int i, const sc_depiction *d, const fc_part *parts, int count, fc_part *out, int cap) {
    const fc_part *capp = NULL;
    for (int k = 0; k < count && !capp; k++) {
        if (strcmp(parts[k].name, "cap") == 0 && parts[k].shape == 0) {
            capp = &parts[k];
        }
    }
    if (!sc_field_has_marks(c, i) || !capp) {
        return 0;
    }
    const sc_person *person = d->person;
    float h = person->build.head;
    // Seen from in front of the figure (which faces -z) the reader's right is -x; the box frame stays right-handed.
    sc_v3f right = neg(v3(capp->ax)), up = v3(capp->ay), outward = neg(v3(capp->az));
    sc_v3f centre = add(v3(capp->centre), mul(up, 0.11f * h));
    static const float band[5][4] = {{-0.5f, 0.07f, 0.31f, 0.31f}, {0.31f, 0.07f, 0.405f, 0.215f}, {0.405f, 0.07f, 0.5f, 0.12f},
                                     {-0.5f, -0.31f, 0.5f, -0.06f}, {-0.58f, -0.45f, 0.42f, -0.31f}};
    static const float sides[2][4] = {{-0.33f, -0.5f, -0.05f, 0.5f}, {0.05f, -0.5f, 0.33f, 0.5f}};
    bool home = person->look.pattern == FC_PATTERN_BAND;
    const float(*boxes)[4] = home ? band : sides;
    int n = home ? 5 : 2;
    float u = home ? 0.25f * h : 0.19f * h;
    int slot = home ? FC_PAINT_SHIRT : FC_PAINT_ACCENT;
    // Centre the device's own box on the cap point.
    float u0 = boxes[0][0], u1 = boxes[0][2], v0 = boxes[0][1], v1 = boxes[0][3];
    for (int k = 1; k < n; k++) {
        u0 = fmin_s(u0, boxes[k][0]);
        v0 = fmin_s(v0, boxes[k][1]);
        u1 = fmax_s(u1, boxes[k][2]);
        v1 = fmax_s(v1, boxes[k][3]);
    }
    float mu = (u0 + u1) / 2, mv = (v0 + v1) / 2;
    static const char *const names[] = {"cap"};
    int written = 0;
    for (int k = 0; k < n; k++) {
        const float *bx = boxes[k];
        float cu = ((bx[0] + bx[2]) / 2 - mu) * u, cv = ((bx[1] + bx[3]) / 2 - mv) * u;
        sc_v3f axis = add(add(centre, mul(right, cu)), mul(up, cv));
        sc_v3f hit, normal;
        if (!surface(capp, 1, names, 1, add(axis, mul(outward, 2)), neg(outward), &hit, &normal)) {
            continue;
        }
        sc_v3f ax = unit(sub(right, mul(normal, dot(right, normal))));
        sc_v3f ay = cross(normal, ax);
        if (written < cap) {
            out[written++] = box("cap-device", add(hit, mul(normal, 0.004f)), ax, ay, normal, V((bx[2] - bx[0]) / 2 * u, (bx[3] - bx[1]) / 2 * u, 0.003f), slot);
        }
    }
    return written;
}
