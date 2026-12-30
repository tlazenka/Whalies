// The play session (see stadium/session.h): StadiumSession's game, recording, finger queue, picture, the ride's
// presentation state, VoiceOver's scripted strokes, the fan's finger on his phone and the count of the cues voiced,
// ported from Model/StadiumSession.swift without the phone's feed, the audio engine or the skins. The billboard is only here.

#include "stadium/session.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/audio.h"
#include "stadium/jumbotron.h"
#include "stadium/record.h"
#include "stadium/view.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static void inputs_clear(sc_session *s) {
    for (int i = 0; i < s->input_count; i++) {
        sc_input_free(&s->inputs[i]);
    }
    s->input_count = 0;
}

static void record(sc_session *s, const sc_input *in) {
    if (s->input_count == s->input_capacity) {
        s->input_capacity = s->input_capacity ? s->input_capacity * 2 : 1024;
        s->inputs = realloc(s->inputs, sizeof(sc_input) * (size_t)s->input_capacity);
    }
    s->inputs[s->input_count++] = sc_input_copy(in);
}

/// StadiumPresenter.consume: the wheels' track and the wear once for each new snapshot, then the deliveries and residue.
static void consume(sc_session *s) { sc_presenter_consume(&s->presenter, &s->snapshot, &s->parameters, s->game.figures, s->game.figure_count); }

static void start(sc_session *s, const sc_stadium_parameters *p) {
    s->parameters = *p;
    sc_game_init(&s->game, p);
    s->jumbotron = sc_jumbotron_create(&p->ride.whaley);
    sc_input none = sc_input_none();
    s->snapshot = sc_game_step(&s->game, &none);
    inputs_clear(s);
    record(s, &none);
    s->queue_count = 0;
    s->finger_down = false;
    s->finger_x = s->finger_y = 0;
    s->scripted = s->has_assist = s->has_whaley_assist = s->has_billboard_assist = false;
    s->pending_repeat = s->pending_parked = -1;
    s->pending_done = false;
    s->film_phase = 0;
    s->pop_count = 0;
    // A new play clears the deliveries, residue, wheels and wear (the presenter's generation is the play count).
    sc_presenter_free(&s->presenter);
    sc_presenter_init(&s->presenter, s->play_id, p->seed, s->game.figure_count);
    memset(&s->last_flight, 0, sizeof s->last_flight);
    sc_phone_hand_init(&s->phone_hand);
    s->reader = (sc_rule_reader){0};
    s->billboard = (sc_billboard){.leads = s->billboard.leads};
    s->cues_voiced = 0;
    consume(s);
}

/// The last game's number in the process (sc_session.serial).
static uint64_t last_serial;

void sc_session_init(sc_session *s, const sc_stadium_parameters *p) {
    memset(s, 0, sizeof *s);
    s->serial = ++last_serial;
    s->profile = SC_VIEW_NEW_SESSIONS;
    s->audio_output = SC_AUDIO_HEADPHONES;
    s->view_w = (float)sc_fixed_to_double(p->picture.width);
    s->view_h = (float)sc_fixed_to_double(p->picture.height);
    start(s, p);
}

void sc_session_free(sc_session *s) {
    inputs_clear(s);
    free(s->inputs);
    free(s->queue);
    sc_jumbotron_free(s->jumbotron);
    sc_game_free(&s->game);
    sc_presenter_free(&s->presenter);
    memset(s, 0, sizeof *s);
}

void sc_session_reset(sc_session *s, const sc_stadium_parameters *p) {
    sc_jumbotron_free(s->jumbotron);
    sc_game_free(&s->game);
    s->play_id += 1;
    start(s, p);
    s->serial = ++last_serial;
}

void sc_session_base(float view_w, float view_h, int64_t seed, sc_stadium_parameters *out) {
    sc_stadium_parameters_default(out);
    out->crowd.hot_dog_percent = SC_HOT_DOG_PERCENT;
    out->ride.alarm.quiet_in_pitcher_view = true;
    out->ride.alarm.protect_balk = true;
    out->picture.width = sc_fixed_from_double((double)view_w);
    out->picture.height = sc_fixed_from_double((double)view_h);
    out->seed = seed;
}

void sc_session_play_again(sc_session *s, int64_t seed) {
    // StadiumSession.base: the new-session factory is the only place a view profile applies.
    sc_stadium_parameters base, p;
    sc_session_base(s->view_w, s->view_h, seed, &base);
    sc_view_profile_apply(s->profile, &base, &p);
    sc_session_reset(s, &p);
}

bool sc_session_view_resized(sc_session *s, float view_w, float view_h, int64_t seed) {
    if (!(view_w > 0 && view_h > 0) || (view_w == s->view_w && view_h == s->view_h)) {
        return false;
    }
    s->view_w = view_w;
    s->view_h = view_h;
    if (s->reader.active) {
        sc_rule_scroll(s, 0);
        return false;
    }
    sc_picture_parameters picture = {sc_fixed_from_double((double)view_w), sc_fixed_from_double((double)view_h)};
    bool untouched = true;
    for (int i = 0; i < s->input_count && untouched; i++) {
        const sc_input *in = &s->inputs[i];
        untouched = in->finger.phase == SC_TOUCH_NONE && in->repeat < 0 && in->parked < 0 && !in->done;
    }
    bool changed = picture.width != s->parameters.picture.width || picture.height != s->parameters.picture.height;
    if (changed && s->snapshot.tick < 120 && untouched) {
        sc_session_play_again(s, seed);
        return true;
    }
    return false;
}

// The core frames the board for the recorded picture. A narrower window or an unfinished zoom can
// still crop a panel. Widen only as much as needed and map touches through that same field of view.
static double split_fit(const sc_session *s, const sc_pinhole *camera) {
    float w = s->view_w, h = s->view_h;
    if (w <= 0 || h <= 0 || s->snapshot.ride.interlude.has_on || !sc_ride_balk_call(&s->snapshot, &s->parameters)) {
        return 1;
    }
    sc_v3f corners[4];
    float x[4], y[4];
    sc_camera_jumbotron_corners(&s->parameters, corners);
    if (!sc_screen_corners_on_view(corners, camera, w, h, x, y)) {
        return 1;
    }
    double fit = 1;
    for (int i = 0; i < 4; i++) {
        double extent = fmax(fabs(2 * x[i] / w - 1), fabs(2 * y[i] / h - 1));
        fit = fmax(fit, extent / 0.98);
    }
    return fit;
}

sc_picture_map sc_session_map(const sc_session *s) {
    const sc_picture_parameters *picture = &s->parameters.picture;
    sc_picture_map m = sc_picture_map_make(picture, s->view_w, s->view_h);
    if (!s->snapshot.ride.interlude.has_on && sc_ride_balk_call(&s->snapshot, &s->parameters)) {
        sc_pinhole camera = sc_camera_turret_at(&s->snapshot, &s->parameters);
        double fit = split_fit(s, &camera);
        if (fit > 1) {
            m.scale /= fit;
            m.offset_x = (s->view_w - sc_fixed_to_double(picture->width) * m.scale) / 2;
            m.offset_y = (s->view_h - sc_fixed_to_double(picture->height) * m.scale) / 2;
        }
    }
    return m;
}

sc_pinhole sc_session_camera(const sc_session *s) {
    sc_pinhole camera = sc_camera_view(&s->snapshot, &s->parameters, s->game.figures, s->game.figure_count);
    double fit = split_fit(s, &camera);
    if (fit > 1) {
        camera.fov_degrees = sc_camera_degrees(tan(camera.fov_degrees * M_PI / 360) * fit);
    }
    return camera;
}

// MARK: The finger

static sc_finger_input finger(const sc_session *s, int phase, double x, double y) {
    sc_picture_map m = sc_session_map(s);
    sc_finger_input f;
    f.phase = phase;
    sc_picture_map_picture(&m, x, y, &f.x, &f.y);
    return f;
}

static void enqueue(sc_session *s, sc_finger_input f) {
    if (s->queue_count == s->queue_capacity) {
        s->queue_capacity = s->queue_capacity ? s->queue_capacity * 2 : 16;
        s->queue = realloc(s->queue, sizeof(sc_finger_input) * (size_t)s->queue_capacity);
    }
    s->queue[s->queue_count++] = f;
}

bool sc_session_accepts_stroke(const sc_session *s) {
    return !s->finger_down && !s->scripted && !s->has_assist && !s->has_whaley_assist && !s->has_billboard_assist &&
           !s->snapshot.ride.interlude.has_on;
}

bool sc_session_finger_began(sc_session *s, double x, double y) {
    if (!sc_session_accepts_stroke(s)) {
        return false;
    }
    s->finger_down = true;
    s->finger_x = x, s->finger_y = y;
    enqueue(s, finger(s, SC_TOUCH_BEGAN, x, y));
    return true;
}

void sc_session_finger_moved(sc_session *s, double x, double y) {
    if (!s->finger_down) {
        return;
    }
    s->finger_x = x, s->finger_y = y;
    sc_finger_input move = finger(s, SC_TOUCH_MOVED, x, y);
    if (s->queue_count > 0 && s->queue[s->queue_count - 1].phase == SC_TOUCH_MOVED) {
        s->queue[s->queue_count - 1] = move;
    } else {
        enqueue(s, move);
    }
}

void sc_session_finger_ended(sc_session *s, double x, double y) {
    if (!s->finger_down) {
        return;
    }
    s->finger_down = false;
    enqueue(s, finger(s, SC_TOUCH_ENDED, x, y));
}

void sc_session_finger_cancelled(sc_session *s) {
    if (!s->finger_down) {
        return;
    }
    s->finger_down = false;
    enqueue(s, finger(s, SC_TOUCH_CANCELLED, s->finger_x, s->finger_y));
}

void sc_session_set_repeat(sc_session *s, int state) { s->pending_repeat = state; }

void sc_session_set_parked(sc_session *s, bool on) { s->pending_parked = on ? 1 : 0; }

void sc_touch_began(sc_touch_model *m, sc_session *s, long id, double x, double y) {
    if (m->has_touch || !sc_session_finger_began(s, x, y)) {
        return;
    }
    m->has_touch = true;
    m->touch = id;
}

void sc_touch_moved(sc_touch_model *m, sc_session *s, long id, double x, double y) {
    if (!m->has_touch || id != m->touch) {
        return;
    }
    sc_session_finger_moved(s, x, y);
}

void sc_touch_ended(sc_touch_model *m, sc_session *s, long id, double x, double y) {
    if (!m->has_touch || id != m->touch) {
        return;
    }
    m->has_touch = false;
    sc_session_finger_ended(s, x, y);
}

void sc_touch_cancelled(sc_touch_model *m, sc_session *s, long id) {
    if (!m->has_touch || id != m->touch) {
        return;
    }
    m->has_touch = false;
    sc_session_finger_cancelled(s);
}

int sc_session_repeat_state(const sc_session *s) { return s->pending_repeat >= 0 ? s->pending_repeat : s->snapshot.ride.repeat.state; }

bool sc_session_parked(const sc_session *s) { return s->pending_parked >= 0 ? s->pending_parked == 1 : s->snapshot.ride.repeat.parked; }

// MARK: VoiceOver's strokes

static sc_finger_input touch(int phase, sc_fixed x, sc_fixed y) {
    sc_finger_input f = {phase, x, y};
    return f;
}

static sc_finger_input no_finger(void) { return touch(SC_TOUCH_NONE, 0, 0); }

/// StadiumSession.stroke: a scripted stroke, queued whole, only while a stroke is accepted.
static void stroke(sc_session *s, const sc_finger_input *inputs, int count) {
    if (!sc_session_accepts_stroke(s) || count == 0) {
        return;
    }
    for (int i = 0; i < count; i++) {
        enqueue(s, inputs[i]);
    }
    s->scripted = true;
}

/// A picture rectangle's gap to a point, zero inside it.
static double gap(sc_picture_rect r, double x, double y) {
    double dx = fmax(fmax(sc_fixed_to_double(r.x) - x, 0), x - sc_fixed_to_double(r.x + r.w));
    double dy = fmax(fmax(sc_fixed_to_double(r.y) - y, 0), y - sc_fixed_to_double(r.y + r.h));
    return sqrt(dx * dx + dy * dy);
}

bool sc_bounce_spot(const sc_bullpen_cart_on_picture *on, int k, double small, double *x, double *y) {
    if (!on->has_wheel[k]) {
        return false;
    }
    sc_picture_rect wheel = on->wheels[k];
    double sum_x = 0, sum_y = 0;
    int present = 0;
    for (int j = 0; j < 4; j++) {
        if (on->has_wheel[j]) {
            sum_x += sc_fixed_to_double(sc_rect_mid_x(on->wheels[j]));
            present++;
        }
    }
    for (int j = 0; j < 4; j++) {
        if (on->has_wheel[j]) {
            sum_y += sc_fixed_to_double(sc_rect_mid_y(on->wheels[j]));
        }
    }
    double cx = sum_x / (double)present, cy = sum_y / (double)present;
    double mx = sc_fixed_to_double(sc_rect_mid_x(wheel)), my = sc_fixed_to_double(sc_rect_mid_y(wheel));
    double away = atan2(my - cy, mx - cx);
    double reach = sc_fixed_to_double(wheel.w) / 2 + 8;
    for (int i = 0; i < 16; i++) {
        double a = away + (double)((i + 1) / 2) * M_PI / 8 * (i % 2 == 0 ? 1 : -1);
        double px = mx + cos(a) * reach, py = my + sin(a) * reach;
        bool clear_of_pipes = true, clear_of_wheels = true;
        for (int q = 0; q < 2; q++) {
            if (on->has_pipe[q]) {
                double dx = sc_fixed_to_double(on->pipes[q].x) - px, dy = sc_fixed_to_double(on->pipes[q].y) - py;
                clear_of_pipes = clear_of_pipes && sqrt(dx * dx + dy * dy) > small + 4;
            }
        }
        for (int j = 0; j < 4; j++) {
            if (j != k && on->has_wheel[j]) {
                clear_of_wheels = clear_of_wheels && gap(on->wheels[j], px, py) > small / 2 + 4;
            }
        }
        if (clear_of_pipes && clear_of_wheels) {
            *x = px, *y = py;
            return true;
        }
    }
    *x = mx + cos(away) * reach, *y = my + sin(away) * reach;
    return true;
}

void sc_session_accessible_bounce(sc_session *s, bool left) {
    // Avoid pipes and other wheels so the assisted bubble bounces only the selected rear wheel.
    sc_turret_camera camera = sc_game_camera(&s->game);
    sc_bullpen_cart_on_picture on;
    sc_bullpen_cart_on_picture_make(&on, &camera, &s->game.car, &s->parameters.ride.bullpen_cart);
    double x, y;
    if (!sc_bounce_spot(&on, left ? SC_WHEEL_REAR_LEFT : SC_WHEEL_REAR_RIGHT, sc_fixed_to_double(sc_bubble_small(&s->parameters.ride.bubbles)), &x, &y)) {
        return;
    }
    sc_fixed fx = sc_fixed_from_double(x), fy = sc_fixed_from_double(y);
    const sc_finger_input inputs[3] = {touch(SC_TOUCH_BEGAN, fx, fy), no_finger(), touch(SC_TOUCH_ENDED, fx, fy)};
    stroke(s, inputs, 3);
}

void sc_session_accessible_whaley(sc_session *s) {
    // Limit the scripted lift to ten seconds; release it if another program takes the Jumbotron.
    if (!sc_session_accepts_stroke(s) || !s->game.whaley_shown || s->reader.active ||
        sc_board_split_call(&s->snapshot, &s->parameters, SC_BOARD_WHALEY)) {
        return;
    }
    memset(&s->whaley_assist, 0, sizeof s->whaley_assist);
    sc_whaley_hand_init(&s->whaley_assist.hand, SC_WHALEY_ONCE);
    s->whaley_assist.until = s->game.tick + 600;
    s->has_whaley_assist = true;
}

static sc_finger_input whaley_assist_input(sc_session *s) {
    if (!s->has_whaley_assist) {
        return no_finger();
    }
    sc_whaley_assist a = s->whaley_assist;
    if (!(s->game.tick < a.until) || !(s->game.has_jumbo || s->game.whaley_shown)) {
        s->has_whaley_assist = false;
        return a.down ? touch(SC_TOUCH_ENDED, a.x, a.y) : no_finger();
    }
    sc_finger_input f = sc_whaley_hand_input(&a.hand, &s->game, s->game.tick).finger;
    switch (f.phase) {
    case SC_TOUCH_BEGAN:
    case SC_TOUCH_MOVED:
        a.x = f.x, a.y = f.y, a.down = true;
        break;
    case SC_TOUCH_ENDED:
    case SC_TOUCH_CANCELLED:
        a.down = false;
        break;
    default:
        break;
    }
    if (!sc_whaley_hand_is_done(&a.hand)) {
        s->whaley_assist = a;
        return f;
    }
    // The script may finish with its finger down after losing its bubble.
    s->has_whaley_assist = false;
    return a.down && f.phase == SC_TOUCH_NONE ? touch(SC_TOUCH_ENDED, a.x, a.y) : f;
}

void sc_session_accessible_shot(sc_session *s) {
    const sc_game *g = &s->game;
    if (!sc_session_accepts_stroke(s) || !g->has_incident || !sc_incident_is_live(&g->incident) || !(s->snapshot.tick >= g->incident.start) ||
        !(g->tick < g->incident.end)) {
        return;
    }
    memset(&s->assist, 0, sizeof s->assist);
    s->has_assist = true;
}

static sc_finger_input assist_input(sc_session *s) {
    if (!s->has_assist) {
        return no_finger();
    }
    sc_assist a = s->assist;
    const sc_game *g = &s->game;
    sc_turret_camera camera = sc_game_camera(g);
    sc_picture_point head;
    if (!g->has_incident || !sc_incident_is_live(&g->incident) || !sc_turret_point(&camera, sc_figure_head(&g->figures[g->incident.figure]), &head)) {
        s->has_assist = false;
        // The first tap can also be interrupted, before the assist starts dragging its bubble.
        return a.down || (s->snapshot.ride.cannon_quiet && g->finger_down) ? touch(SC_TOUCH_ENDED, a.x, a.y) : no_finger();
    }
    const sc_incident *inc = &g->incident;
    // Gate assistance on the visible program; background baseball must not block a fan response.
    bool has_result;
    sc_alarm_result result;
    if (sc_ride_jumbotron(&s->snapshot, &s->parameters, &has_result, &result) != SC_BOARD_CREW || g->tick < inc->start) {
        return no_finger();
    }
    sc_finger_input out = no_finger();
    if (a.step == 0) {
        sc_fixed top_x, top_y, depth;
        bool top = sc_turret_project(&camera, sc_kart_point(&g->car, 0, 0, s->parameters.ride.alarm.clear_height), &top_x, &top_y, &depth);
        a.x = head.x;
        a.y = head.y + sc_fixed_from_double(100.0);
        if (top && top_y - sc_fixed_from_double(70.0) < a.y) {
            a.y = head.y - sc_fixed_from_double(100.0);
        }
        out = touch(SC_TOUCH_BEGAN, a.x, a.y);
    } else if (a.step == 2) {
        out = touch(SC_TOUCH_ENDED, a.x, a.y);
    } else if (a.step == 14) {
        if (g->bubble_count == 0) {
            s->has_assist = false;
            return no_finger();
        }
        const sc_bubble *b = &g->bubbles[g->bubble_count - 1];
        a.x = b->x, a.y = b->y, a.down = true;
        out = touch(SC_TOUCH_BEGAN, a.x, a.y);
    } else if (a.step >= 15) {
        if (inc->locked < 0) {
            sc_script_toward(a.x, a.y, head.x, head.y, sc_fixed_from_double(20.0), &a.x, &a.y);
            out = touch(SC_TOUCH_MOVED, a.x, a.y);
        } else {
            s->has_assist = false;
            return touch(SC_TOUCH_ENDED, a.x, a.y);
        }
    }
    a.step += 1;
    if (a.step > 200) {
        s->has_assist = false;
        return a.down ? touch(SC_TOUCH_ENDED, a.x, a.y) : out;
    }
    s->assist = a;
    return out;
}

// MARK: The billboard

bool sc_session_billboard(const sc_session *s, float x[4], float y[4]) {
    sc_pinhole camera = sc_session_camera(s);
    sc_v3f corners[4];
    sc_billboard_corners(corners);
    return sc_screen_corners_on_view(corners, &camera, s->view_w, s->view_h, x, y);
}

bool sc_session_on_billboard(const sc_session *s) {
    const sc_ride_snapshot *ride = &s->snapshot.ride;
    if (s->reader.active || ride->interlude.has_on || ride->jumbo.has_zoom) {
        return false;
    }
    const sc_bubble *held = sc_game_held_bubble(&s->game);
    if (!held || (ride->pitcher.ball.state == SC_BALL_CAPTURED && ride->pitcher.ball.bubble == held->id) ||
        (ride->has_incident && sc_incident_is_locked(&ride->incident))) {
        return false;
    }
    float x[4], y[4];
    if (!sc_session_billboard(s, x, y)) {
        return false;
    }
    sc_picture_map m = sc_session_map(s);
    double at_x, at_y;
    sc_picture_map_view(&m, held->x, held->y, &at_x, &at_y);
    return sc_quad_distance(x, y, (float)at_x, (float)at_y) <= SC_BILLBOARD_BESIDE;
}

/// The middle of the billboard on the picture, where a finger would go for it; false when that is out of the view.
static bool billboard_middle(const sc_session *s, sc_fixed *px, sc_fixed *py) {
    float x[4], y[4];
    if (!sc_session_billboard(s, x, y)) {
        return false;
    }
    double at_x = (x[0] + x[1] + x[2] + x[3]) / 4, at_y = (y[0] + y[1] + y[2] + y[3]) / 4;
    sc_picture_map m = sc_session_map(s);
    sc_picture_map_picture(&m, at_x, at_y, px, py);
    return at_x > 0 && at_x < s->view_w && at_y > 0 && at_y < s->view_h;
}

void sc_session_accessible_billboard(sc_session *s) {
    if (!s->billboard.leads || s->reader.active || !sc_session_accepts_stroke(s)) {
        return;
    }
    sc_fixed x, y;
    if (!billboard_middle(s, &x, &y)) {
        s->billboard.chosen = true;
        return;
    }
    memset(&s->billboard_assist, 0, sizeof s->billboard_assist);
    s->has_billboard_assist = true;
}

/// A tap makes a bubble below the billboard. Once it is there, the hand takes hold of it, carries it up, keeps it there until
/// the green can be seen, and lets go.
static sc_finger_input billboard_assist_input(sc_session *s) {
    if (!s->has_billboard_assist) {
        return no_finger();
    }
    enum { TAKES = 14, LETS_GO = 60 };
    sc_assist a = s->billboard_assist;
    const sc_game *g = &s->game;
    sc_fixed x, y;
    sc_finger_input out = no_finger();
    if (!billboard_middle(s, &x, &y) || (a.step >= TAKES && (g->bubble_count == 0 || (a.step > TAKES && !sc_game_held_bubble(g))))) {
        // It has gone out of the picture, or the bubble is lost. It leads in all the same.
        s->has_billboard_assist = false;
        s->billboard.chosen = true;
        return a.down || (a.step > 0 && a.step <= 2) ? touch(SC_TOUCH_CANCELLED, a.x, a.y) : no_finger();
    }
    if (a.step == 0) {
        a.x = x;
        a.y = y + sc_mul(s->parameters.picture.height, sc_fixed_from_double(0.16));
        out = touch(SC_TOUCH_BEGAN, a.x, a.y);
    } else if (a.step == 2) {
        out = touch(SC_TOUCH_ENDED, a.x, a.y);
    } else if (a.step == TAKES) {
        const sc_bubble *b = &g->bubbles[g->bubble_count - 1];
        a.x = b->x, a.y = b->y, a.down = true;
        out = touch(SC_TOUCH_BEGAN, a.x, a.y);
    } else if (a.step == LETS_GO) {
        s->has_billboard_assist = false;
        s->billboard.chosen = true;
        return touch(SC_TOUCH_ENDED, a.x, a.y);
    } else if (a.step > TAKES) {
        sc_script_toward(a.x, a.y, x, y, sc_fixed_from_double(8.0), &a.x, &a.y);
        out = touch(SC_TOUCH_MOVED, a.x, a.y);
    }
    a.step += 1;
    s->billboard_assist = a;
    return out;
}

// MARK: The phone

void sc_session_phone_touch(sc_session *s, int phase, double x, double y) {
    sc_phone_frame f = sc_phone_frame_for(s);
    sc_phone_hand_touch(&s->phone_hand, phase, sc_point_make(x, y), s->reader.active ? s->reader.tick : s->snapshot.tick,
                        sc_hand_rest(f.screen_w, f.screen_h));
}

void sc_session_done(sc_session *s) {
    const sc_interlude_snapshot *i = &s->snapshot.ride.interlude;
    if (!i->has_on || !sc_interlude_is_browsing(&i->on) || s->pending_done) {
        return;
    }
    if (s->reader.active) {
        s->snapshot.ride.interlude.on.phase = SC_INTERLUDE_CATCH_WATCHED;
        s->snapshot.ride.interlude.on.left = s->parameters.ride.interlude.hold_ticks;
        return;
    }
    s->pending_done = true;
}

// MARK: Stepping

/// A bubble before the step, enough to draw its pop.
typedef struct before_bubble {
    int id;
    sc_fixed x, y, size;
} before_bubble;

static void step(sc_session *s, const sc_input *input) {
    int n = s->snapshot.ride.bubble_count;
    before_bubble *before = malloc(sizeof(before_bubble) * (size_t)(n ? n : 1));
    for (int i = 0; i < n; i++) {
        const sc_bubble *b = &s->snapshot.ride.bubbles[i];
        before[i].id = b->id, before[i].x = b->x, before[i].y = b->y, before[i].size = sc_bubble_size(b, &s->parameters.ride.bubbles);
    }
    record(s, input);
    s->snapshot = sc_game_step(&s->game, input);
    consume(s);
    if (s->snapshot.ride.cannon_quiet) {
        s->last_flight.has = false;
        s->film_phase = 0;
    }
    sc_picture_map m = sc_session_map(s);
    for (int e = 0; e < s->snapshot.ride.event_count; e++) {
        const sc_ride_event *ev = &s->snapshot.ride.events[e];
        if (ev->kind == SC_EVENT_INTERLUDE) {
            // A new phone when the interlude begins, and none once it ends: the finger starts again at rest.
            sc_phone_hand_init(&s->phone_hand);
        }
        if (ev->kind == SC_EVENT_FIRED) {
            sc_flight *f = &s->last_flight;
            sc_ride_item_flight(&s->snapshot, &s->parameters, s->game.figures, s->game.figure_count, ev->figure, ev->part, &f->from, &f->to);
            f->has = true;
            f->tick = s->snapshot.tick;
            f->item = ev->item;
        }
        if (ev->kind != SC_EVENT_POPPED) {
            continue;
        }
        for (int i = 0; i < n; i++) {
            if (before[i].id == ev->id) {
                if (s->pop_count == SC_SESSION_POPS) {
                    memmove(s->pops, s->pops + 1, sizeof(sc_pop) * (SC_SESSION_POPS - 1));
                    s->pop_count--;
                }
                sc_pop *pop = &s->pops[s->pop_count++];
                pop->tick = s->snapshot.tick;
                sc_picture_map_view(&m, before[i].x, before[i].y, &pop->x, &pop->y);
                pop->radius = sc_picture_map_length(&m, before[i].size) / 2;
                break;
            }
        }
    }
    free(before);
    int kept = 0;
    for (int i = 0; i < s->pop_count; i++) {
        if (!(s->snapshot.tick - s->pops[i].tick > 12)) {
            s->pops[kept++] = s->pops[i];
        }
    }
    s->pop_count = kept;
    const sc_incident *inc = sc_ride_live(&s->snapshot);
    if (inc && inc->locked < 0 && sc_ride_reticle(&s->snapshot) >= 0) {
        s->film_phase += sc_ride_film_rate(sc_fixed_to_double(inc->aim)) / 60;
    }
    s->billboard.lit = sc_session_on_billboard(s) ? s->billboard.lit + (s->billboard.lit < SC_BILLBOARD_GLOW) : s->billboard.lit / 2;
    // StadiumSession.voices: the tick's cues, counted whether or not anything plays them.
    const sc_whaley_snapshot *w = &s->snapshot.ride.whaley;
    s->cues_voiced += sc_audio_cues(s->snapshot.ride.events, s->snapshot.ride.event_count, w->events, w->event_count, NULL, 0);
}

void sc_session_advance(sc_session *s) {
    if (s->reader.active) {
        sc_rule_advance(s);
        return;
    }
    sc_input input = sc_input_none();
    if (s->queue_count > 0) {
        input.finger = s->queue[0];
        memmove(s->queue, s->queue + 1, sizeof(sc_finger_input) * (size_t)(s->queue_count - 1));
        s->queue_count--;
        if (s->queue_count == 0) {
            s->scripted = false;
        }
    } else if (s->has_assist) {
        input.finger = assist_input(s);
    } else if (s->has_whaley_assist) {
        input.finger = whaley_assist_input(s);
    } else if (s->has_billboard_assist) {
        input.finger = billboard_assist_input(s);
    }
    // The bubble is where the last tick has left it, as it was seen when somebody let go.
    if (input.finger.phase == SC_TOUCH_ENDED && s->billboard.leads && sc_session_on_billboard(s)) {
        s->billboard.chosen = true;
    }
    input.repeat = s->pending_repeat;
    input.parked = s->pending_parked;
    input.done = s->pending_done;
    s->pending_repeat = s->pending_parked = -1;
    s->pending_done = false;
    input.frames = sc_jumbotron_step(s->jumbotron, &s->snapshot, &s->parameters);
    input.frame_count = input.frames ? 1 : 0;
    step(s, &input);
}

void sc_session_advance_with(sc_session *s, const sc_input *input) {
    if (s->reader.active) {
        sc_rule_advance(s);
    } else {
        // Animate the same picture on replay, but only recorded frames may affect Stadium.
        sc_jumbotron_step(s->jumbotron, &s->snapshot, &s->parameters);
        step(s, input);
    }
}

sc_recording sc_session_recording(const sc_session *s) {
    sc_recording r;
    r.version = sc_recording_version(&s->parameters);
    r.parameters = s->parameters;
    r.count = s->input_count;
    r.inputs = s->inputs;
    return r;
}
