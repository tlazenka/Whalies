// Recordings and parameters in the Swift app's JSON (see stadium/record.h).

#include "stadium/record.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// MARK: Decoding helpers

typedef struct dec {
    char *error;
    size_t size;
    bool failed;
} dec;

static void dfail(dec *d, const char *format, ...) {
    if (d->failed) {
        return;
    }
    d->failed = true;
    if (d->error && d->size) {
        va_list args;
        va_start(args, format);
        vsnprintf(d->error, d->size, format, args);
        va_end(args);
    }
}

static const sc_json *field(dec *d, const sc_json *object, const char *key) {
    if (d->failed) {
        return NULL;
    }
    if (!object || object->type != SC_JSON_OBJECT) {
        dfail(d, "expected an object holding '%s'", key);
        return NULL;
    }
    const sc_json *v = sc_json_get(object, key);
    if (!v) {
        dfail(d, "missing '%s'", key);
    }
    return v;
}

static int64_t as_int(dec *d, const sc_json *v, const char *what) {
    if (d->failed || !v) {
        return 0;
    }
    if (v->type != SC_JSON_NUMBER || !v->is_integer) {
        dfail(d, "'%s' is not an integer", what);
        return 0;
    }
    return v->integer;
}

static int64_t d_int(dec *d, const sc_json *object, const char *key) { return as_int(d, field(d, object, key), key); }

static int d_count(dec *d, const sc_json *object, const char *key) {
    int64_t v = d_int(d, object, key);
    if (v < -2147483647 || v > 2147483647) {
        dfail(d, "'%s' is out of range", key);
        return 0;
    }
    return (int)v;
}

static bool d_bool(dec *d, const sc_json *object, const char *key) {
    const sc_json *v = field(d, object, key);
    if (!v) {
        return false;
    }
    if (v->type != SC_JSON_BOOL) {
        dfail(d, "'%s' is not a Boolean", key);
        return false;
    }
    return v->boolean;
}

static double d_double(dec *d, const sc_json *object, const char *key) {
    const sc_json *v = field(d, object, key);
    if (!v) {
        return 0;
    }
    if (v->type != SC_JSON_NUMBER) {
        dfail(d, "'%s' is not a number", key);
        return 0;
    }
    return v->is_integer ? (double)v->integer : v->number;
}

static const sc_json *d_array(dec *d, const sc_json *object, const char *key, int min, int max) {
    const sc_json *v = field(d, object, key);
    if (!v) {
        return NULL;
    }
    if (v->type != SC_JSON_ARRAY) {
        dfail(d, "'%s' is not an array", key);
        return NULL;
    }
    if (v->count < min || v->count > max) {
        dfail(d, "'%s' holds %d values; this build accepts %d to %d", key, v->count, min, max);
        return NULL;
    }
    return v;
}

static sc_vec3 as_vec3(dec *d, const sc_json *v, const char *what) {
    if (d->failed || !v || v->type != SC_JSON_ARRAY || v->count != 3) {
        dfail(d, "'%s' is not [x, y, z]", what);
        return sc_v3(0, 0, 0);
    }
    return sc_v3(as_int(d, v->items[0], what), as_int(d, v->items[1], what), as_int(d, v->items[2], what));
}

static sc_vec3 d_vec3(dec *d, const sc_json *object, const char *key) { return as_vec3(d, field(d, object, key), key); }

static sc_ground as_ground(dec *d, const sc_json *v, const char *what) {
    if (d->failed || !v || v->type != SC_JSON_ARRAY || v->count != 2) {
        dfail(d, "'%s' is not [x, z]", what);
        return sc_g(0, 0);
    }
    return sc_g(as_int(d, v->items[0], what), as_int(d, v->items[1], what));
}

static int d_fixed_list(dec *d, const sc_json *object, const char *key, sc_fixed *out, int min, int cap) {
    const sc_json *a = d_array(d, object, key, min, cap);
    if (!a) {
        return 0;
    }
    for (int i = 0; i < a->count; i++) {
        out[i] = as_int(d, a->items[i], key);
    }
    return a->count;
}

static int d_int_list(dec *d, const sc_json *object, const char *key, int *out, int min, int cap) {
    const sc_json *a = d_array(d, object, key, min, cap);
    if (!a) {
        return 0;
    }
    for (int i = 0; i < a->count; i++) {
        out[i] = (int)as_int(d, a->items[i], key);
    }
    return a->count;
}

static const sc_json *d_object(dec *d, const sc_json *object, const char *key) {
    const sc_json *v = field(d, object, key);
    if (v && v->type != SC_JSON_OBJECT) {
        dfail(d, "'%s' is not an object", key);
        return NULL;
    }
    return v;
}

// MARK: Encoding helpers

static void set_int(sc_json *o, const char *key, int64_t v) { sc_json_set(o, key, sc_json_int(v)); }

static void set_bool(sc_json *o, const char *key, bool v) { sc_json_set(o, key, sc_json_bool(v)); }

static sc_json *vec3_json(sc_vec3 v) {
    sc_json *a = sc_json_array();
    sc_json_append(a, sc_json_int(v.x));
    sc_json_append(a, sc_json_int(v.y));
    sc_json_append(a, sc_json_int(v.z));
    return a;
}

static sc_json *ground_json(sc_ground g) {
    sc_json *a = sc_json_array();
    sc_json_append(a, sc_json_int(g.x));
    sc_json_append(a, sc_json_int(g.z));
    return a;
}

static sc_json *fixed_list_json(const sc_fixed *v, int count) {
    sc_json *a = sc_json_array();
    for (int i = 0; i < count; i++) {
        sc_json_append(a, sc_json_int(v[i]));
    }
    return a;
}

static sc_json *int_list_json(const int *v, int count) {
    sc_json *a = sc_json_array();
    for (int i = 0; i < count; i++) {
        sc_json_append(a, sc_json_int(v[i]));
    }
    return a;
}

// MARK: Kart

static void kart_parameters(dec *d, const sc_json *j, sc_kart_parameters *p) {
    memset(p, 0, sizeof(*p));
    p->hitch_count = d_fixed_list(d, j, "hitches", p->hitches, 1, SC_KART_MAX_HITCHES);
    p->cans = d_count(d, j, "cans");
    if (!d->failed && (p->cans < 1 || p->cans > SC_KART_MAX_CANS_PER_STRING)) {
        dfail(d, "'cans' must be 1 to %d in this build", SC_KART_MAX_CANS_PER_STRING);
    }
    p->segment = d_int(d, j, "segment");
    p->can_radius = d_int(d, j, "canRadius");
    p->hitch_offset = d_int(d, j, "hitchOffset");
    p->dt = d_int(d, j, "dt");
    p->gravity = d_int(d, j, "gravity");
    p->damping = d_int(d, j, "damping");
    p->ground_friction = d_int(d, j, "groundFriction");
    p->taut_eps = d_int(d, j, "tautEps");
    p->iterations = d_count(d, j, "iterations");
    p->toss_up = d_int(d, j, "tossUp");
    p->airborne_ticks = d_count(d, j, "airborneTicks");
    p->cruise_speed = d_int(d, j, "cruiseSpeed");
    p->accel = d_int(d, j, "accel");
    p->decel = d_int(d, j, "decel");
    p->lookahead = d_int(d, j, "lookahead");
    p->steer_gain = d_int(d, j, "steerGain");
    p->yaw_max = d_int(d, j, "yawMax");
    p->road_half = d_int(d, j, "roadHalf");
    const sc_json *points = d_array(d, j, "trackPoints", 2, SC_TRACK_MAX_POINTS);
    for (int i = 0; points && i < points->count; i++) {
        p->track_points[i] = as_ground(d, points->items[i], "trackPoints");
    }
    p->track_count = points ? points->count : 0;
}

bool sc_kart_parameters_decode(const sc_json *j, sc_kart_parameters *out, char *error, size_t size) {
    dec d = {error, size, false};
    kart_parameters(&d, j, out);
    return !d.failed;
}

sc_json *sc_kart_parameters_encode(const sc_kart_parameters *p) {
    sc_json *o = sc_json_object();
    sc_json_set(o, "hitches", fixed_list_json(p->hitches, p->hitch_count));
    set_int(o, "cans", p->cans);
    set_int(o, "segment", p->segment);
    set_int(o, "canRadius", p->can_radius);
    set_int(o, "hitchOffset", p->hitch_offset);
    set_int(o, "dt", p->dt);
    set_int(o, "gravity", p->gravity);
    set_int(o, "damping", p->damping);
    set_int(o, "groundFriction", p->ground_friction);
    set_int(o, "tautEps", p->taut_eps);
    set_int(o, "iterations", p->iterations);
    set_int(o, "tossUp", p->toss_up);
    set_int(o, "airborneTicks", p->airborne_ticks);
    set_int(o, "cruiseSpeed", p->cruise_speed);
    set_int(o, "accel", p->accel);
    set_int(o, "decel", p->decel);
    set_int(o, "lookahead", p->lookahead);
    set_int(o, "steerGain", p->steer_gain);
    set_int(o, "yawMax", p->yaw_max);
    set_int(o, "roadHalf", p->road_half);
    sc_json *points = sc_json_array();
    for (int i = 0; i < p->track_count; i++) {
        sc_json_append(points, ground_json(p->track_points[i]));
    }
    sc_json_set(o, "trackPoints", points);
    return o;
}

static void rope_input(dec *d, const sc_json *j, sc_rope_input *in) {
    in->held = d_count(d, j, "held");
    in->dx = d_int(d, j, "dx");
    in->dz = d_int(d, j, "dz");
    in->toss = d_bool(d, j, "toss");
    in->tvx = d_int(d, j, "tvx");
    in->tvz = d_int(d, j, "tvz");
}

bool sc_rope_input_decode(const sc_json *j, sc_rope_input *out, char *error, size_t size) {
    dec d = {error, size, false};
    rope_input(&d, j, out);
    return !d.failed;
}

sc_json *sc_rope_input_encode(const sc_rope_input *in) {
    sc_json *o = sc_json_object();
    set_int(o, "held", in->held);
    set_int(o, "dx", in->dx);
    set_int(o, "dz", in->dz);
    set_bool(o, "toss", in->toss);
    set_int(o, "tvx", in->tvx);
    set_int(o, "tvz", in->tvz);
    return o;
}

bool sc_kart_recording_decode(const sc_json *j, sc_kart_recording *out, char *error, size_t size) {
    dec d = {error, size, false};
    memset(out, 0, sizeof(*out));
    kart_parameters(&d, d_object(&d, j, "parameters"), &out->parameters);
    const sc_json *model = field(&d, j, "model");
    if (model && (model->type != SC_JSON_STRING || sc_rope_model_parse(model->string) < 0)) {
        dfail(&d, "'model' must be \"a\" or \"b\"");
    }
    if (!d.failed) {
        out->model = (sc_rope_model)sc_rope_model_parse(model->string);
    }
    const sc_json *inputs = d_array(&d, j, "inputs", 0, 1 << 30);
    if (inputs && !d.failed) {
        out->count = inputs->count;
        out->inputs = calloc((size_t)(inputs->count > 0 ? inputs->count : 1), sizeof(sc_rope_input));
        for (int i = 0; i < inputs->count && !d.failed; i++) {
            rope_input(&d, inputs->items[i], &out->inputs[i]);
        }
    }
    if (d.failed) {
        sc_kart_recording_free(out);
    }
    return !d.failed;
}

bool sc_kart_recording_read(const char *path, sc_kart_recording *out, char *error, size_t size) {
    sc_json *j = sc_json_read_file(path, error, size);
    if (!j) {
        return false;
    }
    bool ok = sc_kart_recording_decode(j, out, error, size);
    sc_json_free(j);
    return ok;
}

sc_json *sc_kart_recording_encode(const sc_kart_recording *r) {
    sc_json *o = sc_json_object();
    sc_json_set(o, "parameters", sc_kart_parameters_encode(&r->parameters));
    sc_json_set(o, "model", sc_json_string(sc_rope_model_name(r->model)));
    sc_json *inputs = sc_json_array();
    for (int i = 0; i < r->count; i++) {
        sc_json_append(inputs, sc_rope_input_encode(&r->inputs[i]));
    }
    sc_json_set(o, "inputs", inputs);
    return o;
}

static bool write_text(const char *path, const char *text, char *error, size_t size) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        snprintf(error, size, "cannot write '%s'", path);
        return false;
    }
    size_t n = strlen(text);
    bool ok = fwrite(text, 1, n, f) == n;
    ok = fclose(f) == 0 && ok;
    if (!ok) {
        snprintf(error, size, "cannot write '%s'", path);
    }
    return ok;
}

bool sc_kart_recording_write(const char *path, const sc_kart_recording *r, char *error, size_t size) {
    sc_json *j = sc_kart_recording_encode(r);
    char *text = sc_json_write(j);
    bool ok = write_text(path, text, error, size);
    free(text);
    sc_json_free(j);
    return ok;
}

// MARK: Stadium parameters

static void stands(dec *d, const sc_json *j, sc_stands *s) {
    memset(s, 0, sizeof(*s));
    s->centre = as_ground(d, field(d, j, "centre"), "centre");
    const sc_json *rows = d_array(d, j, "rows", 0, SC_STANDS_MAX_ROWS);
    for (int i = 0; rows && i < rows->count; i++) {
        sc_ground row = as_ground(d, rows->items[i], "rows");
        s->rows[i].radius = row.x;
        s->rows[i].base = row.z;
    }
    s->row_count = rows ? rows->count : 0;
    s->seats = d_count(d, j, "seats");
    s->start = d_int(d, j, "start");
    s->head_height = d_int(d, j, "headHeight");
    s->torso_height = d_int(d, j, "torsoHeight");
    s->head_r = d_int(d, j, "headR");
    s->torso_r = d_int(d, j, "torsoR");
}

bool sc_stands_decode(const sc_json *j, sc_stands *out, char *error, size_t size) {
    dec d = {error, size, false};
    stands(&d, j, out);
    return !d.failed;
}

static sc_json *stands_json(const sc_stands *s) {
    sc_json *o = sc_json_object();
    sc_json_set(o, "centre", ground_json(s->centre));
    sc_json *rows = sc_json_array();
    for (int i = 0; i < s->row_count; i++) {
        sc_json_append(rows, ground_json(sc_g(s->rows[i].radius, s->rows[i].base)));
    }
    sc_json_set(o, "rows", rows);
    set_int(o, "seats", s->seats);
    set_int(o, "start", s->start);
    set_int(o, "headHeight", s->head_height);
    set_int(o, "torsoHeight", s->torso_height);
    set_int(o, "headR", s->head_r);
    set_int(o, "torsoR", s->torso_r);
    return o;
}

static void crowd_parameters(dec *d, const sc_json *j, sc_crowd_parameters *out) {
    out->catch_ticks = d_count(d, j, "catchTicks");
    out->strike_ticks = d_count(d, j, "strikeTicks");
    out->hot_dog_percent = j && sc_json_get(j, "hotDogPercent") ? d_count(d, j, "hotDogPercent") : SC_V6_HOT_DOG_PERCENT;
    if (out->hot_dog_percent < 0 || out->hot_dog_percent > 100) {
        dfail(d, "'hotDogPercent' must be in 0...100");
    }
}

bool sc_crowd_parameters_decode(const sc_json *j, sc_crowd_parameters *out, char *error, size_t size) {
    dec d = {error, size, false};
    crowd_parameters(&d, j, out);
    return !d.failed;
}

bool sc_aim_parameters_decode(const sc_json *j, sc_aim_parameters *out, char *error, size_t size) {
    dec d = {error, size, false};
    memset(out, 0, sizeof(*out));
    out->magnification_count = d_int_list(&d, j, "magnifications", out->magnifications, 1, SC_AIM_MAX_MAGNIFICATIONS);
    out->sensitivity_count = d_fixed_list(&d, j, "sensitivity", out->sensitivity, 1, SC_AIM_MAX_MAGNIFICATIONS);
    out->pitch_limit = d_int(&d, j, "pitchLimit");
    return !d.failed;
}

bool sc_camera_decode(const sc_json *j, sc_camera *out, char *error, size_t size) {
    dec d = {error, size, false};
    out->eye = d_vec3(&d, j, "eye");
    out->tan_half_h = d_int(&d, j, "tanHalfH");
    out->tan_half_v = d_int(&d, j, "tanHalfV");
    out->range = d_int(&d, j, "range");
    return !d.failed;
}

bool sc_fan_thought_decode(const sc_json *j, sc_fan_thought *out, char *error, size_t size) {
    dec d = {error, size, false};
    // Synthesized decoding sets every stored property as recorded, without init's clamp.
    out->figure = d_count(&d, j, "figure");
    out->start = d_count(&d, j, "start");
    out->end = d_count(&d, j, "end");
    out->spin_ticks = d_count(&d, j, "spinTicks");
    out->symbol = d_count(&d, j, "symbol");
    if (!d.failed && (out->symbol < 0 || out->symbol > 3)) {
        dfail(&d, "'symbol' is not a thought symbol");
    }
    return !d.failed;
}

bool sc_ballgame_parameters_decode(const sc_json *j, sc_ballgame_parameters *out, char *error, size_t size) {
    dec d = {error, size, false};
    out->half_inning_ticks = d_count(&d, j, "halfInningTicks");
    out->break_ticks = d_count(&d, j, "breakTicks");
    out->start_half = sc_json_get(j, "startHalf") ? d_count(&d, j, "startHalf") : 0;
    out->start_tick = sc_json_get(j, "startTick") ? d_count(&d, j, "startTick") : 0;
    return !d.failed;
}

static void stretch_decode(dec *d, const sc_json *j, const char *key, sc_stretch *s) { s->count = d_fixed_list(d, j, key, s->values, 2, SC_STRETCH_MAX_VALUES); }

static void ride(dec *d, const sc_json *j, sc_ride_parameters *r) {
    r->cruise_speed = d_int(d, j, "cruiseSpeed");
    r->ring_radius = d_int(d, j, "ringRadius");
    r->rail_half = d_int(d, j, "railHalf");
    r->steer = d_int(d, j, "steer");

    const sc_json *v = d_object(d, j, "view");
    r->view.behind = d_int(d, v, "behind");
    r->view.up = d_int(d, v, "up");
    r->view.tan_half_v = d_int(d, v, "tanHalfV");
    r->view.yaw_offset = d_int(d, v, "yawOffset");
    r->view.pitch_below = d_int(d, v, "pitchBelow");
    r->view.pitch_min = d_int(d, v, "pitchMin");
    r->view.pitch_max = d_int(d, v, "pitchMax");
    r->view.zoom_margin_x = d_int(d, v, "zoomMarginX");
    r->view.zoom_margin_y = d_int(d, v, "zoomMarginY");
    r->view.zoom_max = d_int(d, v, "zoomMax");
    r->view.zoom_ease = d_int(d, v, "zoomEase");
    r->view.zoom_snap = d_int(d, v, "zoomSnap");

    const sc_json *c = d_object(d, j, "bullpenCart");
    r->bullpen_cart.wheel_back = d_int(d, c, "wheelBack");
    r->bullpen_cart.wheel_front = d_int(d, c, "wheelFront");
    r->bullpen_cart.wheel_side = d_int(d, c, "wheelSide");
    r->bullpen_cart.wheel_height = d_int(d, c, "wheelHeight");
    r->bullpen_cart.wheel_radius = d_int(d, c, "wheelRadius");
    r->bullpen_cart.pipe_back = d_int(d, c, "pipeBack");
    r->bullpen_cart.pipe_side = d_int(d, c, "pipeSide");
    r->bullpen_cart.pipe_height = d_int(d, c, "pipeHeight");

    const sc_json *b = d_object(d, j, "bubbles");
    r->bubbles.image = d_int(d, b, "image");
    r->bubbles.small_scale = d_int(d, b, "smallScale");
    r->bubbles.normal_scale = d_int(d, b, "normalScale");
    r->bubbles.action_ticks = d_count(d, b, "actionTicks");
    r->bubbles.touch_fudge = d_count(d, b, "touchFudge");
    r->bubbles.uses = d_count(d, b, "uses");
    r->bubbles.max_bubbles = d_count(d, b, "maxBubbles");

    const sc_json *h = d_object(d, j, "hop");
    r->hop.ticks = d_count(d, h, "ticks");
    r->hop.rise = d_int(d, h, "rise");
    r->hop.fall = d_int(d, h, "fall");

    const sc_json *bt = d_object(d, j, "beat");
    r->beat.slow_bpm = d_int(d, bt, "slowBPM");
    r->beat.fast_bpm = d_int(d, bt, "fastBPM");
    r->beat.window = d_int(d, bt, "window");
    r->beat.base_points = d_count(d, bt, "basePoints");
    r->beat.streak_cap = d_count(d, bt, "streakCap");

    const sc_json *a = d_object(d, j, "alarm");
    r->alarm.first_lo = d_count(d, a, "firstLo");
    r->alarm.first_hi = d_count(d, a, "firstHi");
    r->alarm.gap_lo = d_count(d, a, "gapLo");
    r->alarm.gap_hi = d_count(d, a, "gapHi");
    r->alarm.lead = d_count(d, a, "lead");
    r->alarm.fit = d_count(d, a, "fit");
    r->alarm.leniency = d_count(d, a, "leniency");
    r->alarm.flash_ticks = d_count(d, a, "flashTicks");
    r->alarm.max_depth = d_int(d, a, "maxDepth");
    r->alarm.band_left = d_int(d, a, "bandLeft");
    r->alarm.band_right = d_int(d, a, "bandRight");
    r->alarm.band_top = d_int(d, a, "bandTop");
    r->alarm.band_bottom = d_int(d, a, "bandBottom");
    r->alarm.clear_height = d_int(d, a, "clearHeight");
    r->alarm.clear_margin = d_int(d, a, "clearMargin");
    r->alarm.lock_radius = d_int(d, a, "lockRadius");
    r->alarm.item_radius = d_int(d, a, "itemRadius");
    r->alarm.result_shown = d_count(d, a, "resultShown");
    r->alarm.quiet_in_pitcher_view = a && sc_json_get(a, "quietInPitcherView") && d_bool(d, a, "quietInPitcherView");
    r->alarm.protect_balk = a && sc_json_get(a, "protectBalk") && d_bool(d, a, "protectBalk");
    if (r->alarm.protect_balk && !r->alarm.quiet_in_pitcher_view) {
        dfail(d, "The three-second balk display requires a quiet pitcher view.");
    }

    const sc_json *g = d_object(d, j, "garden");
    r->garden.first_seat = d_count(d, g, "firstSeat");
    r->garden.seats = d_count(d, g, "seats");
    r->garden.one_in = d_count(d, g, "oneIn");

    const sc_json *p = d_object(d, j, "pitcher");
    sc_pitcher_parameters *pz = &r->pitcher;
    pz->rubber = d_vec3(d, p, "rubber");
    pz->head = d_vec3(d, p, "head");
    pz->middle = d_vec3(d, p, "middle");
    pz->feet = d_vec3(d, p, "feet");
    pz->glove = d_vec3(d, p, "glove");
    pz->head_r = d_int(d, p, "headR");
    pz->torso_r = d_int(d, p, "torsoR");
    pz->toss_height = d_int(d, p, "tossHeight");
    pz->toss_air = d_count(d, p, "tossAir");
    pz->toss_held = d_count(d, p, "tossHeld");
    pz->fade_ease = d_int(d, p, "fadeEase");
    pz->fade_snap = d_int(d, p, "fadeSnap");
    pz->on_him_behind = d_int(d, p, "onHimBehind");
    pz->on_him_up = d_int(d, p, "onHimUp");
    pz->zoom_in = d_int(d, p, "zoomIn");
    pz->garden_margin = d_int(d, p, "gardenMargin");
    pz->doll_reach = d_int(d, p, "dollReach");
    pz->capture_radius = d_int(d, p, "captureRadius");
    pz->hold_limit = d_count(d, p, "holdLimit");
    pz->flick_ticks = d_count(d, p, "flickTicks");
    if (!d->failed && (pz->flick_ticks < 0 || pz->flick_ticks > SC_TRAIL_MAX - 2)) {
        dfail(d, "'flickTicks' must be 0 to %d in this build", SC_TRAIL_MAX - 2);
    }
    pz->flick_min = d_int(d, p, "flickMin");
    pz->speed_per_point = d_int(d, p, "speedPerPoint");
    pz->max_speed = d_int(d, p, "maxSpeed");
    pz->depth_gain = d_int(d, p, "depthGain");
    pz->launch = d_int(d, p, "launch");
    pz->gravity = d_int(d, p, "gravity");
    pz->ball_radius = d_int(d, p, "ballRadius");
    pz->restitution = d_int(d, p, "restitution");
    pz->bounce_keep = d_int(d, p, "bounceKeep");
    pz->roll_keep = d_int(d, p, "rollKeep");
    pz->settle_speed = d_int(d, p, "settleSpeed");
    pz->flight_max = d_count(d, p, "flightMax");
    pz->wall_radius = d_int(d, p, "wallRadius");
    pz->wall_height = d_int(d, p, "wallHeight");
    pz->stands_back = d_int(d, p, "standsBack");
    pz->stands_rise = d_int(d, p, "standsRise");
    pz->field_range = d_int(d, p, "fieldRange");
    pz->field_height = d_int(d, p, "fieldHeight");
    pz->fan_reach = d_int(d, p, "fanReach");
    pz->own_after = d_count(d, p, "ownAfter");
    pz->pick_up = d_int(d, p, "pickUp");
    pz->crew_after_call = d_count(d, p, "crewAfterCall");
    pz->point_count = d_int_list(d, p, "points", pz->points, 4, SC_PITCHER_MAX_OUTCOME_VALUES);
    pz->hold_count = d_int_list(d, p, "hold", pz->hold, 4, SC_PITCHER_MAX_OUTCOME_VALUES);
    pz->call_delay = d_count(d, p, "callDelay");
    pz->reset = d_count(d, p, "reset");

    const sc_json *w = d_object(d, j, "whaley");
    sc_whaley_parameters *wp = &r->whaley;
    wp->quadrant_count = d_fixed_list(d, w, "quadrant", wp->quadrant, 2, SC_WHALEY_MAX_QUADRANT);
    wp->face = d_int(d, w, "face");
    wp->screen_width = d_count(d, w, "screenWidth");
    wp->screen_height = d_count(d, w, "screenHeight");
    wp->coin_points = d_count(d, w, "coinPoints");
    wp->goal_points = d_count(d, w, "goalPoints");
    wp->zoom_width = d_int(d, w, "zoomWidth");
    wp->zoom_ticks = d_count(d, w, "zoomTicks");
    wp->zoom_side = d_int(d, w, "zoomSide");
    wp->zoom_top = d_int(d, w, "zoomTop");
    wp->zoom_bottom = d_int(d, w, "zoomBottom");

    const sc_json *rp = d_object(d, j, "repeat");
    stretch_decode(d, rp, "cannon", &r->repeat.cannon);
    stretch_decode(d, rp, "pitcher", &r->repeat.pitcher);
    stretch_decode(d, rp, "whaley", &r->repeat.whaley);
    const sc_json *spots = d_object(d, rp, "spots");
    r->repeat.spots.cannon = d_int(d, spots, "cannon");
    r->repeat.spots.pitcher = d_int(d, spots, "pitcher");
    r->repeat.spots.whaley = d_int(d, spots, "whaley");
    r->repeat.spots.interlude = d_int(d, spots, "interlude");
    r->repeat.turn_yaw = d_int(d, rp, "turnYaw");
    r->repeat.turn_speed = d_int(d, rp, "turnSpeed");

    const sc_json *il = d_object(d, j, "interlude");
    r->interlude.at = d_int(d, il, "at");
    r->interlude.turn_ticks = d_count(d, il, "turnTicks");
    r->interlude.hold_ticks = d_count(d, il, "holdTicks");
    r->interlude.gap_ticks = d_count(d, il, "gapTicks");
    r->interlude.head_radius = d_int(d, il, "headRadius");
    r->interlude.head_at = d_int(d, il, "headAt");
}

static void stadium_parameters(dec *d, const sc_json *j, sc_stadium_parameters *p) {
    memset(p, 0, sizeof(*p));
    p->jumbotron = d_vec3(d, j, "jumbotron");
    p->jumbotron_width = d_int(d, j, "jumbotronWidth");
    p->jumbotron_height = d_int(d, j, "jumbotronHeight");
    p->muzzle_height = d_int(d, j, "muzzleHeight");
    p->seed = d_int(d, j, "seed");
    const sc_json *sponsor = field(d, j, "sponsor");
    if (sponsor && sponsor->type != SC_JSON_STRING) {
        dfail(d, "'sponsor' is not a string");
    } else if (sponsor && strlen(sponsor->string) >= SC_SPONSOR_MAX) {
        dfail(d, "'sponsor' is longer than %d bytes in this build", SC_SPONSOR_MAX - 1);
    } else if (sponsor) {
        snprintf(p->sponsor, sizeof p->sponsor, "%s", sponsor->string);
    }
    stands(d, d_object(d, j, "stands"), &p->stands);
    crowd_parameters(d, d_object(d, j, "crowd"), &p->crowd);
    const sc_json *picture = d_object(d, j, "picture");
    p->picture.width = d_int(d, picture, "width");
    p->picture.height = d_int(d, picture, "height");
    ride(d, d_object(d, j, "ride"), &p->ride);
}

bool sc_stadium_parameters_decode(const sc_json *j, sc_stadium_parameters *out, char *error, size_t size) {
    dec d = {error, size, false};
    stadium_parameters(&d, j, out);
    return !d.failed;
}

static sc_json *stretch_json(const sc_stretch *s) { return fixed_list_json(s->values, s->count); }

static sc_json *ride_json(const sc_ride_parameters *r) {
    sc_json *o = sc_json_object();
    set_int(o, "cruiseSpeed", r->cruise_speed);
    set_int(o, "ringRadius", r->ring_radius);
    set_int(o, "railHalf", r->rail_half);
    set_int(o, "steer", r->steer);

    sc_json *v = sc_json_object();
    set_int(v, "behind", r->view.behind);
    set_int(v, "up", r->view.up);
    set_int(v, "tanHalfV", r->view.tan_half_v);
    set_int(v, "yawOffset", r->view.yaw_offset);
    set_int(v, "pitchBelow", r->view.pitch_below);
    set_int(v, "pitchMin", r->view.pitch_min);
    set_int(v, "pitchMax", r->view.pitch_max);
    set_int(v, "zoomMarginX", r->view.zoom_margin_x);
    set_int(v, "zoomMarginY", r->view.zoom_margin_y);
    set_int(v, "zoomMax", r->view.zoom_max);
    set_int(v, "zoomEase", r->view.zoom_ease);
    set_int(v, "zoomSnap", r->view.zoom_snap);
    sc_json_set(o, "view", v);

    sc_json *c = sc_json_object();
    set_int(c, "wheelBack", r->bullpen_cart.wheel_back);
    set_int(c, "wheelFront", r->bullpen_cart.wheel_front);
    set_int(c, "wheelSide", r->bullpen_cart.wheel_side);
    set_int(c, "wheelHeight", r->bullpen_cart.wheel_height);
    set_int(c, "wheelRadius", r->bullpen_cart.wheel_radius);
    set_int(c, "pipeBack", r->bullpen_cart.pipe_back);
    set_int(c, "pipeSide", r->bullpen_cart.pipe_side);
    set_int(c, "pipeHeight", r->bullpen_cart.pipe_height);
    sc_json_set(o, "bullpenCart", c);

    sc_json *b = sc_json_object();
    set_int(b, "image", r->bubbles.image);
    set_int(b, "smallScale", r->bubbles.small_scale);
    set_int(b, "normalScale", r->bubbles.normal_scale);
    set_int(b, "actionTicks", r->bubbles.action_ticks);
    set_int(b, "touchFudge", r->bubbles.touch_fudge);
    set_int(b, "uses", r->bubbles.uses);
    set_int(b, "maxBubbles", r->bubbles.max_bubbles);
    sc_json_set(o, "bubbles", b);

    sc_json *h = sc_json_object();
    set_int(h, "ticks", r->hop.ticks);
    set_int(h, "rise", r->hop.rise);
    set_int(h, "fall", r->hop.fall);
    sc_json_set(o, "hop", h);

    sc_json *bt = sc_json_object();
    set_int(bt, "slowBPM", r->beat.slow_bpm);
    set_int(bt, "fastBPM", r->beat.fast_bpm);
    set_int(bt, "window", r->beat.window);
    set_int(bt, "basePoints", r->beat.base_points);
    set_int(bt, "streakCap", r->beat.streak_cap);
    sc_json_set(o, "beat", bt);

    sc_json *a = sc_json_object();
    set_int(a, "firstLo", r->alarm.first_lo);
    set_int(a, "firstHi", r->alarm.first_hi);
    set_int(a, "gapLo", r->alarm.gap_lo);
    set_int(a, "gapHi", r->alarm.gap_hi);
    set_int(a, "lead", r->alarm.lead);
    set_int(a, "fit", r->alarm.fit);
    set_int(a, "leniency", r->alarm.leniency);
    set_int(a, "flashTicks", r->alarm.flash_ticks);
    set_int(a, "maxDepth", r->alarm.max_depth);
    set_int(a, "bandLeft", r->alarm.band_left);
    set_int(a, "bandRight", r->alarm.band_right);
    set_int(a, "bandTop", r->alarm.band_top);
    set_int(a, "bandBottom", r->alarm.band_bottom);
    set_int(a, "clearHeight", r->alarm.clear_height);
    set_int(a, "clearMargin", r->alarm.clear_margin);
    set_int(a, "lockRadius", r->alarm.lock_radius);
    set_int(a, "itemRadius", r->alarm.item_radius);
    set_int(a, "resultShown", r->alarm.result_shown);
    if (r->alarm.quiet_in_pitcher_view) {
        set_bool(a, "quietInPitcherView", true);
    }
    if (r->alarm.protect_balk) {
        set_bool(a, "protectBalk", true);
    }
    sc_json_set(o, "alarm", a);

    sc_json *g = sc_json_object();
    set_int(g, "firstSeat", r->garden.first_seat);
    set_int(g, "seats", r->garden.seats);
    set_int(g, "oneIn", r->garden.one_in);
    sc_json_set(o, "garden", g);

    const sc_pitcher_parameters *pz = &r->pitcher;
    sc_json *p = sc_json_object();
    sc_json_set(p, "rubber", vec3_json(pz->rubber));
    sc_json_set(p, "head", vec3_json(pz->head));
    sc_json_set(p, "middle", vec3_json(pz->middle));
    sc_json_set(p, "feet", vec3_json(pz->feet));
    sc_json_set(p, "glove", vec3_json(pz->glove));
    set_int(p, "headR", pz->head_r);
    set_int(p, "torsoR", pz->torso_r);
    set_int(p, "tossHeight", pz->toss_height);
    set_int(p, "tossAir", pz->toss_air);
    set_int(p, "tossHeld", pz->toss_held);
    set_int(p, "fadeEase", pz->fade_ease);
    set_int(p, "fadeSnap", pz->fade_snap);
    set_int(p, "onHimBehind", pz->on_him_behind);
    set_int(p, "onHimUp", pz->on_him_up);
    set_int(p, "zoomIn", pz->zoom_in);
    set_int(p, "gardenMargin", pz->garden_margin);
    set_int(p, "dollReach", pz->doll_reach);
    set_int(p, "captureRadius", pz->capture_radius);
    set_int(p, "holdLimit", pz->hold_limit);
    set_int(p, "flickTicks", pz->flick_ticks);
    set_int(p, "flickMin", pz->flick_min);
    set_int(p, "speedPerPoint", pz->speed_per_point);
    set_int(p, "maxSpeed", pz->max_speed);
    set_int(p, "depthGain", pz->depth_gain);
    set_int(p, "launch", pz->launch);
    set_int(p, "gravity", pz->gravity);
    set_int(p, "ballRadius", pz->ball_radius);
    set_int(p, "restitution", pz->restitution);
    set_int(p, "bounceKeep", pz->bounce_keep);
    set_int(p, "rollKeep", pz->roll_keep);
    set_int(p, "settleSpeed", pz->settle_speed);
    set_int(p, "flightMax", pz->flight_max);
    set_int(p, "wallRadius", pz->wall_radius);
    set_int(p, "wallHeight", pz->wall_height);
    set_int(p, "standsBack", pz->stands_back);
    set_int(p, "standsRise", pz->stands_rise);
    set_int(p, "fieldRange", pz->field_range);
    set_int(p, "fieldHeight", pz->field_height);
    set_int(p, "fanReach", pz->fan_reach);
    set_int(p, "ownAfter", pz->own_after);
    set_int(p, "pickUp", pz->pick_up);
    set_int(p, "crewAfterCall", pz->crew_after_call);
    sc_json_set(p, "points", int_list_json(pz->points, pz->point_count));
    sc_json_set(p, "hold", int_list_json(pz->hold, pz->hold_count));
    set_int(p, "callDelay", pz->call_delay);
    set_int(p, "reset", pz->reset);
    sc_json_set(o, "pitcher", p);

    const sc_whaley_parameters *wp = &r->whaley;
    sc_json *w = sc_json_object();
    sc_json_set(w, "quadrant", fixed_list_json(wp->quadrant, wp->quadrant_count));
    set_int(w, "face", wp->face);
    set_int(w, "screenWidth", wp->screen_width);
    set_int(w, "screenHeight", wp->screen_height);
    set_int(w, "coinPoints", wp->coin_points);
    set_int(w, "goalPoints", wp->goal_points);
    set_int(w, "zoomWidth", wp->zoom_width);
    set_int(w, "zoomTicks", wp->zoom_ticks);
    set_int(w, "zoomSide", wp->zoom_side);
    set_int(w, "zoomTop", wp->zoom_top);
    set_int(w, "zoomBottom", wp->zoom_bottom);
    sc_json_set(o, "whaley", w);

    sc_json *rp = sc_json_object();
    sc_json_set(rp, "cannon", stretch_json(&r->repeat.cannon));
    sc_json_set(rp, "pitcher", stretch_json(&r->repeat.pitcher));
    sc_json_set(rp, "whaley", stretch_json(&r->repeat.whaley));
    sc_json *spots = sc_json_object();
    set_int(spots, "cannon", r->repeat.spots.cannon);
    set_int(spots, "pitcher", r->repeat.spots.pitcher);
    set_int(spots, "whaley", r->repeat.spots.whaley);
    set_int(spots, "interlude", r->repeat.spots.interlude);
    sc_json_set(rp, "spots", spots);
    set_int(rp, "turnYaw", r->repeat.turn_yaw);
    set_int(rp, "turnSpeed", r->repeat.turn_speed);
    sc_json_set(o, "repeat", rp);

    sc_json *il = sc_json_object();
    set_int(il, "at", r->interlude.at);
    set_int(il, "turnTicks", r->interlude.turn_ticks);
    set_int(il, "holdTicks", r->interlude.hold_ticks);
    set_int(il, "gapTicks", r->interlude.gap_ticks);
    set_int(il, "headRadius", r->interlude.head_radius);
    set_int(il, "headAt", r->interlude.head_at);
    sc_json_set(o, "interlude", il);
    return o;
}

sc_json *sc_stadium_parameters_encode(const sc_stadium_parameters *p) {
    sc_json *o = sc_json_object();
    sc_json_set(o, "jumbotron", vec3_json(p->jumbotron));
    set_int(o, "jumbotronWidth", p->jumbotron_width);
    set_int(o, "jumbotronHeight", p->jumbotron_height);
    set_int(o, "muzzleHeight", p->muzzle_height);
    set_int(o, "seed", p->seed);
    sc_json_set(o, "sponsor", sc_json_string(p->sponsor));
    sc_json_set(o, "stands", stands_json(&p->stands));
    sc_json *crowd = sc_json_object();
    set_int(crowd, "catchTicks", p->crowd.catch_ticks);
    set_int(crowd, "strikeTicks", p->crowd.strike_ticks);
    if (p->crowd.hot_dog_percent != SC_V6_HOT_DOG_PERCENT) {
        set_int(crowd, "hotDogPercent", p->crowd.hot_dog_percent);
    }
    sc_json_set(o, "crowd", crowd);
    sc_json *picture = sc_json_object();
    set_int(picture, "width", p->picture.width);
    set_int(picture, "height", p->picture.height);
    sc_json_set(o, "picture", picture);
    sc_json_set(o, "ride", ride_json(&p->ride));
    return o;
}

bool sc_stadium_parameters_equal(const sc_stadium_parameters *a, const sc_stadium_parameters *b) {
    sc_json *ja = sc_stadium_parameters_encode(a), *jb = sc_stadium_parameters_encode(b);
    char *ta = sc_json_write(ja), *tb = sc_json_write(jb);
    bool equal = strcmp(ta, tb) == 0;
    free(ta);
    free(tb);
    sc_json_free(ja);
    sc_json_free(jb);
    return equal;
}

// MARK: Inputs

static void observation(dec *d, const sc_json *j, sc_whaley_observation *o) {
    o->ready = d_bool(d, j, "ready");
    o->number = d_count(d, j, "number");
    o->game_time = d_double(d, j, "gameTime");
    o->x = d_int(d, j, "x");
    o->y = d_int(d, j, "y");
    o->width = d_int(d, j, "width");
    o->height = d_int(d, j, "height");
    const sc_json *layer = d_object(d, j, "layer");
    o->layer.x = d_int(d, layer, "x");
    o->layer.y = d_int(d, layer, "y");
    o->dead = d_bool(d, j, "dead");
    o->won = d_bool(d, j, "won");
}

static void whaley_event(dec *d, const sc_json *j, sc_whaley_event *e) {
    memset(e, 0, sizeof(*e));
    if (!j || j->type != SC_JSON_OBJECT || j->count != 1) {
        dfail(d, "a native event must be an object with one case");
        return;
    }
    const char *name = j->keys[0];
    const sc_json *payload = j->items[0];
    if (strcmp(name, "bubbleContact") == 0) {
        e->kind = SC_WHALEY_BUBBLE_CONTACT;
        e->id = d_count(d, payload, "id");
        e->remaining_uses = d_count(d, payload, "remainingUses");
        e->popped = d_bool(d, payload, "popped");
        e->bounced = d_bool(d, payload, "bounced");
    } else if (strcmp(name, "coin") == 0) {
        e->kind = SC_WHALEY_COIN;
    } else if (strcmp(name, "died") == 0) {
        e->kind = SC_WHALEY_DIED;
    } else if (strcmp(name, "goal") == 0) {
        e->kind = SC_WHALEY_GOAL;
    } else {
        dfail(d, "unknown native event '%s'", name);
    }
}

static char *copy_text(const char *s) {
    size_t n = strlen(s);
    char *c = malloc(n + 1);
    memcpy(c, s, n + 1);
    return c;
}

static void input(dec *d, const sc_json *j, sc_input *in) {
    *in = sc_input_none();
    if (!j || j->type != SC_JSON_OBJECT) {
        dfail(d, "an input must be an object");
        return;
    }
    const sc_json *finger = sc_json_get(j, "finger");
    if (finger) {
        in->finger.phase = d_count(d, finger, "phase");
        in->finger.x = d_int(d, finger, "x");
        in->finger.y = d_int(d, finger, "y");
        if (!d->failed && (in->finger.phase < SC_TOUCH_NONE || in->finger.phase > SC_TOUCH_CANCELLED)) {
            dfail(d, "'phase' is not a touch phase");
        }
    }
    if (sc_json_get(j, "repeat")) {
        in->repeat = d_count(d, j, "repeat");
        if (!d->failed && (in->repeat < SC_REPEAT_OFF || in->repeat > SC_REPEAT_INTERLUDE)) {
            dfail(d, "'repeat' is not a repeat state");
        }
    }
    if (sc_json_get(j, "parked")) {
        in->parked = d_bool(d, j, "parked") ? 1 : 0;
    }
    if (sc_json_get(j, "done")) {
        in->done = d_bool(d, j, "done");
    }
    if (sc_json_get(j, "whaleyFrames")) {
        const sc_json *frames = d_array(d, j, "whaleyFrames", 0, 1 << 20);
        if (frames && frames->count > 0) {
            in->frames = calloc((size_t)frames->count, sizeof(sc_jumbotron_frame));
            in->frame_count = frames->count;
            for (int i = 0; i < frames->count && !d->failed; i++) {
                const sc_json *fj = frames->items[i];
                sc_jumbotron_frame *f = &in->frames[i];
                const sc_json *session = field(d, fj, "sessionID");
                if (session && session->type != SC_JSON_STRING) {
                    dfail(d, "'sessionID' is not a string");
                }
                f->session_id = copy_text(session && session->type == SC_JSON_STRING ? session->string : "");
                f->sequence = d_count(d, fj, "sequence");
                observation(d, d_object(d, fj, "observation"), &f->observation);
                const sc_json *events = d_array(d, fj, "events", 0, 1 << 20);
                if (events && events->count > 0) {
                    f->events = calloc((size_t)events->count, sizeof(sc_whaley_event));
                    f->event_count = events->count;
                    for (int k = 0; k < events->count; k++) {
                        whaley_event(d, events->items[k], &f->events[k]);
                    }
                }
            }
        }
    }
}

bool sc_input_decode(const sc_json *j, sc_input *out, char *error, size_t size) {
    dec d = {error, size, false};
    input(&d, j, out);
    if (d.failed) {
        sc_input_free(out);
    }
    return !d.failed;
}

void sc_input_free(sc_input *in) {
    for (int i = 0; i < in->frame_count; i++) {
        free(in->frames[i].session_id);
        free(in->frames[i].events);
    }
    free(in->frames);
    in->frames = NULL;
    in->frame_count = 0;
}

sc_input sc_input_copy(const sc_input *in) {
    sc_input c = *in;
    if (in->frame_count > 0) {
        c.frames = calloc((size_t)in->frame_count, sizeof(sc_jumbotron_frame));
        for (int i = 0; i < in->frame_count; i++) {
            c.frames[i] = in->frames[i];
            c.frames[i].session_id = copy_text(in->frames[i].session_id ? in->frames[i].session_id : "");
            if (in->frames[i].event_count > 0) {
                c.frames[i].events = malloc(sizeof(sc_whaley_event) * (size_t)in->frames[i].event_count);
                memcpy(c.frames[i].events, in->frames[i].events, sizeof(sc_whaley_event) * (size_t)in->frames[i].event_count);
            } else {
                c.frames[i].events = NULL;
            }
        }
    } else {
        c.frames = NULL;
    }
    return c;
}

static bool observation_equal(const sc_whaley_observation *a, const sc_whaley_observation *b) {
    return a->ready == b->ready && a->number == b->number && a->game_time == b->game_time && a->x == b->x && a->y == b->y
           && a->width == b->width && a->height == b->height && a->layer.x == b->layer.x && a->layer.y == b->layer.y && a->dead == b->dead
           && a->won == b->won;
}

bool sc_input_equal(const sc_input *a, const sc_input *b) {
    // An absent finger decodes as the none phase at the origin; compare what the encoding keeps.
    bool fa = a->finger.phase != SC_TOUCH_NONE, fb = b->finger.phase != SC_TOUCH_NONE;
    if (fa != fb || (fa && (a->finger.phase != b->finger.phase || a->finger.x != b->finger.x || a->finger.y != b->finger.y))) {
        return false;
    }
    if (a->repeat != b->repeat || a->parked != b->parked || a->done != b->done || a->frame_count != b->frame_count) {
        return false;
    }
    for (int i = 0; i < a->frame_count; i++) {
        const sc_jumbotron_frame *x = &a->frames[i], *y = &b->frames[i];
        if (strcmp(x->session_id ? x->session_id : "", y->session_id ? y->session_id : "") != 0 || x->sequence != y->sequence
            || !observation_equal(&x->observation, &y->observation) || x->event_count != y->event_count) {
            return false;
        }
        for (int k = 0; k < x->event_count; k++) {
            const sc_whaley_event *e = &x->events[k], *f = &y->events[k];
            if (e->kind != f->kind || e->id != f->id || e->remaining_uses != f->remaining_uses || e->popped != f->popped || e->bounced != f->bounced) {
                return false;
            }
        }
    }
    return true;
}

static sc_json *observation_json(const sc_whaley_observation *o) {
    sc_json *j = sc_json_object();
    set_bool(j, "ready", o->ready);
    set_int(j, "number", o->number);
    sc_json_set(j, "gameTime", sc_json_double(o->game_time));
    set_int(j, "x", o->x);
    set_int(j, "y", o->y);
    set_int(j, "width", o->width);
    set_int(j, "height", o->height);
    sc_json *layer = sc_json_object();
    set_int(layer, "x", o->layer.x);
    set_int(layer, "y", o->layer.y);
    sc_json_set(j, "layer", layer);
    set_bool(j, "dead", o->dead);
    set_bool(j, "won", o->won);
    return j;
}

static sc_json *whaley_event_json(const sc_whaley_event *e) {
    sc_json *j = sc_json_object();
    sc_json *payload = sc_json_object();
    switch (e->kind) {
        case SC_WHALEY_BUBBLE_CONTACT:
            set_int(payload, "id", e->id);
            set_int(payload, "remainingUses", e->remaining_uses);
            set_bool(payload, "popped", e->popped);
            set_bool(payload, "bounced", e->bounced);
            sc_json_set(j, "bubbleContact", payload);
            break;
        case SC_WHALEY_COIN:
            sc_json_set(j, "coin", payload);
            break;
        case SC_WHALEY_DIED:
            sc_json_set(j, "died", payload);
            break;
        case SC_WHALEY_GOAL:
            sc_json_set(j, "goal", payload);
            break;
    }
    return j;
}

sc_json *sc_input_encode(const sc_input *in) {
    sc_json *o = sc_json_object();
    if (in->finger.phase != SC_TOUCH_NONE) {
        sc_json *finger = sc_json_object();
        set_int(finger, "phase", in->finger.phase);
        set_int(finger, "x", in->finger.x);
        set_int(finger, "y", in->finger.y);
        sc_json_set(o, "finger", finger);
    }
    if (in->repeat >= 0) {
        set_int(o, "repeat", in->repeat);
    }
    if (in->parked >= 0) {
        set_bool(o, "parked", in->parked != 0);
    }
    if (in->done) {
        set_bool(o, "done", true);
    }
    if (in->frame_count > 0) {
        sc_json *frames = sc_json_array();
        for (int i = 0; i < in->frame_count; i++) {
            const sc_jumbotron_frame *f = &in->frames[i];
            sc_json *fj = sc_json_object();
            sc_json_set(fj, "sessionID", sc_json_string(f->session_id ? f->session_id : ""));
            set_int(fj, "sequence", f->sequence);
            sc_json_set(fj, "observation", observation_json(&f->observation));
            sc_json *events = sc_json_array();
            for (int k = 0; k < f->event_count; k++) {
                sc_json_append(events, whaley_event_json(&f->events[k]));
            }
            sc_json_set(fj, "events", events);
            sc_json_append(frames, fj);
        }
        sc_json_set(o, "whaleyFrames", frames);
    }
    return o;
}

// MARK: Recordings

bool sc_recording_decode(const sc_json *j, sc_recording *out, char *error, size_t size) {
    dec d = {error, size, false};
    memset(out, 0, sizeof(*out));
    if (!j || j->type != SC_JSON_OBJECT) {
        dfail(&d, "a Stadium recording must be an object");
        return false;
    }
    const sc_json *version = sc_json_get(j, "version");
    int recorded = version ? (int)as_int(&d, version, "version") : 1;
    if (!d.failed && (recorded < SC_RECORDING_VERSION_SWIFT || recorded > SC_RECORDING_VERSION)) {
        dfail(&d, "This Stadium recording uses different gameplay rules. Record a new run with this version of Stadium.");
    }
    out->version = recorded;
    stadium_parameters(&d, d_object(&d, j, "parameters"), &out->parameters);
    if (!d.failed && recorded != sc_recording_version(&out->parameters)) {
        dfail(&d, "The fan request rules do not match this Stadium recording version.");
    }
    const sc_json *inputs = d_array(&d, j, "inputs", 0, 1 << 30);
    if (inputs && !d.failed) {
        out->inputs = calloc((size_t)(inputs->count > 0 ? inputs->count : 1), sizeof(sc_input));
        for (int i = 0; i < inputs->count && !d.failed; i++) {
            input(&d, inputs->items[i], &out->inputs[i]);
            out->count = i + 1;
        }
    }
    if (d.failed) {
        sc_recording_free(out);
    }
    return !d.failed;
}

bool sc_recording_read(const char *path, sc_recording *out, char *error, size_t size) {
    sc_json *j = sc_json_read_file(path, error, size);
    if (!j) {
        memset(out, 0, sizeof(*out));
        return false;
    }
    bool ok = sc_recording_decode(j, out, error, size);
    sc_json_free(j);
    return ok;
}

sc_json *sc_recording_encode(const sc_recording *r) {
    sc_json *o = sc_json_object();
    set_int(o, "version", r->version);
    sc_json_set(o, "parameters", sc_stadium_parameters_encode(&r->parameters));
    sc_json *inputs = sc_json_array();
    for (int i = 0; i < r->count; i++) {
        sc_json_append(inputs, sc_input_encode(&r->inputs[i]));
    }
    sc_json_set(o, "inputs", inputs);
    return o;
}

bool sc_recording_write(const char *path, const sc_recording *r, char *error, size_t size) {
    sc_json *j = sc_recording_encode(r);
    char *text = sc_json_write(j);
    bool ok = write_text(path, text, error, size);
    free(text);
    sc_json_free(j);
    return ok;
}

void sc_recording_free(sc_recording *r) {
    for (int i = 0; i < r->count; i++) {
        sc_input_free(&r->inputs[i]);
    }
    free(r->inputs);
    r->inputs = NULL;
    r->count = 0;
}

bool sc_recording_equal(const sc_recording *a, const sc_recording *b) {
    if (a->version != b->version || a->count != b->count || !sc_stadium_parameters_equal(&a->parameters, &b->parameters)) {
        return false;
    }
    for (int i = 0; i < a->count; i++) {
        if (!sc_input_equal(&a->inputs[i], &b->inputs[i])) {
            return false;
        }
    }
    return true;
}
