#include "trace.h"

#include <stdlib.h>
#include <string.h>

static void *copy(const void *p, size_t n) {
    if (!p || n == 0) {
        return NULL;
    }
    void *c = malloc(n);
    memcpy(c, p, n);
    return c;
}

sc_snapshot snapshot_keep(const sc_snapshot *s) {
    sc_snapshot k = *s;
    k.crowd = copy(s->crowd, sizeof(int) * (size_t)s->crowd_count);
    k.ride.events = copy(s->ride.events, sizeof(sc_ride_event) * (size_t)s->ride.event_count);
    sc_bubble *bubbles = copy(s->ride.bubbles, sizeof(sc_bubble) * (size_t)s->ride.bubble_count);
    for (int i = 0; i < s->ride.bubble_count; i++) {
        bubbles[i].tracks = NULL;
        bubbles[i].track_count = bubbles[i].track_capacity = 0;
    }
    k.ride.bubbles = bubbles;
    k.ride.whaley.events = copy(s->ride.whaley.events, sizeof(sc_whaley_event) * (size_t)s->ride.whaley.event_count);
    k.ride.whaley.over = copy(s->ride.whaley.over, sizeof(sc_whaley_over) * (size_t)s->ride.whaley.over_count);
    return k;
}

void snapshot_release(sc_snapshot *s) {
    free((void *)s->crowd);
    free((void *)s->ride.events);
    free((void *)s->ride.bubbles);
    free((void *)s->ride.whaley.events);
    free((void *)s->ride.whaley.over);
}

void trace_step(trace *t, sc_game *g, const sc_input *input) {
    sc_snapshot s = sc_game_step(g, input);
    t->ticks = realloc(t->ticks, sizeof(sc_snapshot) * (size_t)(t->count + 1));
    t->cameras = realloc(t->cameras, sizeof(sc_turret_camera) * (size_t)(t->count + 1));
    t->ticks[t->count] = snapshot_keep(&s);
    t->cameras[t->count] = sc_game_camera(g);
    t->count++;
}

trace trace_run(const sc_stadium_parameters *p, const sc_input *inputs, int count) {
    trace t = {0, NULL, NULL};
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, p);
    t.ticks = malloc(sizeof(sc_snapshot) * (size_t)(count > 0 ? count : 1));
    t.cameras = malloc(sizeof(sc_turret_camera) * (size_t)(count > 0 ? count : 1));
    for (int i = 0; i < count; i++) {
        sc_snapshot s = sc_game_step(g, &inputs[i]);
        t.ticks[i] = snapshot_keep(&s);
        t.cameras[i] = sc_game_camera(g);
        t.count++;
    }
    sc_game_free(g);
    free(g);
    return t;
}

void trace_free(trace *t) {
    for (int i = 0; i < t->count; i++) {
        snapshot_release(&t->ticks[i]);
    }
    free(t->ticks);
    free(t->cameras);
    t->ticks = NULL;
    t->cameras = NULL;
    t->count = 0;
}

void decisions_start(decisions *d, const char *label) {
    memset(d, 0, sizeof *d);
    d->label = label;
    d->ok = true;
}

static void decision_fails(decisions *d, int tick, const char *what) {
    if (d->ok) {
        snprintf(d->failure, sizeof d->failure, "%s at tick %d", what, tick);
        d->ok = false;
    }
}

void decisions_add(decisions *d, const sc_snapshot *s) {
    if (!has_event(s, SC_EVENT_RESULT)) {
        return;
    }
    if (!s->ride.has_last_result || !s->ride.has_incident) {
        decision_fails(d, s->tick, "a decision must publish its incident and result");
        return;
    }
    const sc_alarm_result *r = &s->ride.last_result;
    const sc_incident *inc = &s->ride.incident;
    if (!(r->end_tick == s->tick && inc->ended == s->tick)) {
        decision_fails(d, s->tick, "the decision's end");
    }
    if (!(r->symbol == inc->symbol && r->result == inc->result)) {
        decision_fails(d, s->tick, "the decision's symbol and result");
    }
    bool ok = true;
    switch (r->result) {
        case SC_SHOT_SERVED:
            ok = r->symbol == SC_SYMBOL_HOT_DOG && r->item == SC_ITEM_HOT_DOG && r->shot >= inc->start && r->shot < inc->end;
            break;
        case SC_SHOT_HELD_FIRE:
            ok = !sc_symbol_requires_hot_dog(r->symbol) && r->shot == -1 && s->tick == inc->end;
            break;
        case SC_SHOT_MISSED_REQUEST:
            ok = sc_symbol_requires_hot_dog(r->symbol) && r->shot == -1 && s->tick == inc->end;
            break;
        case SC_SHOT_TOO_SOON:
            ok = r->shot >= inc->beep && r->shot < inc->start && !sc_shot_success(r->result);
            break;
        case SC_SHOT_UNWANTED:
            ok = !sc_symbol_requires_hot_dog(r->symbol) && !sc_shot_success(r->result);
            break;
        case SC_SHOT_WRONG_ITEM:
            ok = sc_symbol_requires_hot_dog(r->symbol) && r->item != SC_ITEM_HOT_DOG && !sc_shot_success(r->result);
            break;
        default:
            ok = !sc_shot_success(r->result);
            break;
    }
    if (!ok) {
        decision_fails(d, s->tick, "the decision's rule");
    }
    int seen = d->count < 256 ? d->count : 256;
    for (int k = 0; k < seen; k++) {
        if (d->beeps[k] == r->beep) {
            decision_fails(d, s->tick, "a request decided twice");
        }
    }
    if (d->count < 256) {
        d->beeps[d->count] = r->beep;
    }
    d->count++;
    d->served += r->result == SC_SHOT_SERVED;
    d->too_soon += r->result == SC_SHOT_TOO_SOON;
    d->held_fire += r->result == SC_SHOT_HELD_FIRE;
    d->wrong += !sc_shot_success(r->result);
}

void decisions_finish(decisions *d, const sc_ride_tally *last) {
    CHECK(d->ok, "%s: thought decisions: %s", d->label, d->failure);
    if (last) {
        CHECK(last->served == d->served && last->too_soon == d->too_soon && last->held_fire == d->held_fire && last->wrong == d->wrong,
              "%s: the tally matches the %d decisions", d->label, d->count);
    }
}

void expect_thought_decisions(const trace *t, const char *label) {
    decisions d;
    decisions_start(&d, label);
    for (int i = 0; i < t->count; i++) {
        decisions_add(&d, &t->ticks[i]);
    }
    decisions_finish(&d, t->count > 0 ? &t->ticks[t->count - 1].ride.tally : NULL);
}

const sc_ride_event *find_event(const sc_snapshot *s, int kind) {
    for (int i = 0; i < s->ride.event_count; i++) {
        if ((int)s->ride.events[i].kind == kind) {
            return &s->ride.events[i];
        }
    }
    return NULL;
}

bool has_event(const sc_snapshot *s, int kind) {
    for (int i = 0; i < s->ride.event_count; i++) {
        if ((int)s->ride.events[i].kind == kind) {
            return true;
        }
    }
    return false;
}

int first_with(const trace *t, int kind, int from) {
    for (int i = from < 0 ? 0 : from; i < t->count; i++) {
        if (has_event(&t->ticks[i], kind)) {
            return i;
        }
    }
    return -1;
}

sc_input *fixture_inputs(const sc_json *array, int *count) {
    char error[256];
    *count = array->count;
    sc_input *inputs = calloc((size_t)(array->count > 0 ? array->count : 1), sizeof(sc_input));
    for (int i = 0; i < array->count; i++) {
        if (!sc_input_decode(array->items[i], &inputs[i], error, sizeof error)) {
            CHECK(false, "input %d: %s", i, error);
        }
    }
    return inputs;
}

uint64_t snapshot_digest(const sc_snapshot *s) {
    sc_digest d = SC_DIGEST_INIT;
    sc_game_digest_mix(&d, s);
    return d.value;
}

bool observation_equal(const sc_whaley_observation *a, const sc_whaley_observation *b) {
    return a->ready == b->ready && a->number == b->number && a->game_time == b->game_time && a->x == b->x && a->y == b->y && a->width == b->width
           && a->height == b->height && a->layer.x == b->layer.x && a->layer.y == b->layer.y && a->dead == b->dead && a->won == b->won;
}

trace replay_through_json(const sc_stadium_parameters *p, const sc_input *inputs, int count) {
    sc_recording r = {sc_recording_version(p), *p, count, (sc_input *)inputs};
    sc_json *j = sc_recording_encode(&r);
    char *text = sc_json_write(j);
    char error[256];
    sc_json *back = sc_json_parse(text, strlen(text), error, sizeof error);
    sc_recording decoded;
    bool ok = back && sc_recording_decode(back, &decoded, error, sizeof error);
    CHECK(ok, "the recording survives JSON: %s", error);
    trace t = {0, NULL, NULL};
    if (ok) {
        CHECK(sc_recording_equal(&decoded, &r) && decoded.version == r.version, "the decoded recording is the recording");
        t = trace_run(&decoded.parameters, decoded.inputs, decoded.count);
        sc_recording_free(&decoded);
    }
    sc_json_free(back);
    free(text);
    sc_json_free(j);
    return t;
}

sc_ride_event ev(int kind) {
    sc_ride_event e;
    memset(&e, 0, sizeof(e));
    e.kind = (sc_ride_event_kind)kind;
    return e;
}

sc_ride_event ev_id(int kind, int id) {
    sc_ride_event e = ev(kind);
    e.id = id;
    return e;
}

bool events_are(const sc_snapshot *s, const sc_ride_event *want, int count) {
    if (s->ride.event_count != count) {
        return false;
    }
    for (int i = 0; i < count; i++) {
        int64_t a[8], b[8];
        int na = sc_ride_event_code(&s->ride.events[i], a), nb = sc_ride_event_code(&want[i], b);
        if (na != nb || memcmp(a, b, sizeof(int64_t) * (size_t)na) != 0) {
            return false;
        }
    }
    return true;
}
