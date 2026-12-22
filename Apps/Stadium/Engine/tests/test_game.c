// StadiumGameTests: ride.json, repeat.json and balk.json, recorded on the accepted Swift StadiumGame. Each replay must
// reproduce the recorded kart, camera, music, bubbles, crowd, aim and Bullpen Cart geometry, every event and every
// result, and the scripted hands must still produce the recorded inputs.

#include <stdlib.h>
#include <string.h>

#include "trace.h"

static bool ints_equal(const sc_json *row, const int64_t *v, int n) {
    if (!row || row->type != SC_JSON_ARRAY || row->count != n) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (fixture_int(row, i) != v[i]) {
            return false;
        }
    }
    return true;
}

static int64_t get_int(const sc_json *o, const char *key) {
    const sc_json *v = sc_json_get(o, key);
    return v ? (v->type == SC_JSON_BOOL ? (v->boolean ? 1 : 0) : v->integer) : -999999;
}

static void car_values(const sc_car *c, int64_t out[9]) {
    int64_t v[9] = {c->x, c->z, c->heading, c->yaw_rate, c->speed, c->progress, c->offset, c->side, c->off_track ? 1 : 0};
    memcpy(out, v, sizeof v);
}

/// Decodes a fixture's inputs; free them with sc_inputs_free.
static sc_input *decode_inputs(const sc_json *array, int *count) {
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

static bool inputs_equal(const sc_input *a, int na, const sc_input *b, int nb) {
    if (na != nb) {
        return false;
    }
    for (int i = 0; i < na; i++) {
        if (!sc_input_equal(&a[i], &b[i])) {
            return false;
        }
    }
    return true;
}

/// The ride samples shared by ride.json and balk.json.
static bool ride_sample(const sc_json *sample, const sc_snapshot *s, int fans) {
    const sc_ride_snapshot *r = &s->ride;
    int64_t car[9];
    car_values(&s->car, car);
    bool ok = ints_equal(sc_json_get(sample, "car"), car, 9);
    ok = ok && get_int(sample, "turret") == s->turret && get_int(sample, "zoom") == r->zoom && get_int(sample, "steer") == r->steer;
    int64_t hops[4] = {r->hops[0], r->hops[1], r->hops[2], r->hops[3]};
    ok = ok && ints_equal(sc_json_get(sample, "hops"), hops, 4);
    ok = ok && get_int(sample, "level") == r->level && get_int(sample, "tempo") == r->tempo && get_int(sample, "phase") == r->beat_phase;
    const sc_json *bubbles = sc_json_get(sample, "bubbles");
    ok = ok && bubbles->count == r->bubble_count;
    for (int i = 0; ok && i < r->bubble_count; i++) {
        int64_t b[4] = {r->bubbles[i].id, r->bubbles[i].x, r->bubbles[i].y, r->bubbles[i].scale};
        ok = ints_equal(bubbles->items[i], b, 4);
    }
    const sc_json *states = sc_json_get(sample, "states");
    if (states && states->type == SC_JSON_ARRAY) {
        ok = ok && states->count == fans;
        for (int i = 0; ok && i < fans; i++) {
            ok = fixture_int(states, i) == s->crowd[i];
        }
    }
    const sc_json *aim = sc_json_get(sample, "aim");
    ok = ok && (aim->type == SC_JSON_NULL ? !r->has_incident : (r->has_incident && aim->integer == r->incident.aim));
    const sc_json *wheels = sc_json_get(sample, "wheels"), *pipes = sc_json_get(sample, "pipes");
    ok = ok && wheels->count == 4 && pipes->count == 2;
    for (int k = 0; ok && k < 4; k++) {
        const sc_json *w = wheels->items[k];
        if (w->type == SC_JSON_NULL) {
            ok = !r->bullpen_cart.has_wheel[k];
        } else {
            sc_picture_rect rect = r->bullpen_cart.wheels[k];
            int64_t v[4] = {rect.x, rect.y, rect.w, rect.h};
            ok = r->bullpen_cart.has_wheel[k] && ints_equal(w, v, 4);
        }
    }
    for (int k = 0; ok && k < 2; k++) {
        const sc_json *p = pipes->items[k];
        if (p->type == SC_JSON_NULL) {
            ok = !r->bullpen_cart.has_pipe[k];
        } else {
            int64_t v[2] = {r->bullpen_cart.pipes[k].x, r->bullpen_cart.pipes[k].y};
            ok = r->bullpen_cart.has_pipe[k] && ints_equal(p, v, 2);
        }
    }
    return ok;
}

static bool pitcher_sample(const sc_json *f, const sc_snapshot *s) {
    const sc_pitcher_snapshot *pz = &s->ride.pitcher;
    bool ok = sc_json_get(f, "inView")->boolean == pz->in_view && get_int(f, "fade") == pz->fade && get_int(f, "crew") == pz->crew
              && get_int(f, "ball") == pz->ball.state;
    int64_t pos[3] = {pz->ball.pos.x, pz->ball.pos.y, pz->ball.pos.z};
    ok = ok && ints_equal(sc_json_get(f, "pos"), pos, 3);
    int64_t runners[3] = {0};
    for (int i = 0; i < pz->runner_count; i++) {
        runners[i] = pz->runners[i];
    }
    ok = ok && ints_equal(sc_json_get(f, "runners"), runners, pz->runner_count);
    ok = ok && get_int(f, "throw") == (pz->has_throw ? pz->throw_in_play.captured : -1) && get_int(f, "call") == (pz->has_throw ? pz->throw_in_play.call : -1);
    int64_t attention[2] = {pz->attention_from, pz->attention_until};
    return ok && ints_equal(sc_json_get(f, "attention"), attention, 2);
}

typedef struct event_cursor {
    const sc_json *rows;
    int at;
    bool ok;
    /// Skip result events (code 11), which the balk fixture leaves to the current reel rules.
    bool skip_results;
} event_cursor;

static void check_events(event_cursor *c, const sc_snapshot *s) {
    for (int i = 0; i < s->ride.event_count; i++) {
        int64_t code[9];
        code[0] = s->tick;
        int n = sc_ride_event_code(&s->ride.events[i], code + 1) + 1;
        if (c->skip_results && code[1] == SC_EVENT_RESULT) {
            continue;
        }
        if (c->ok && !(c->at < c->rows->count && ints_equal(c->rows->items[c->at], code, n))) {
            c->ok = false;
            CHECK(false, "the event %d at tick %d (code %lld)", c->at, s->tick, (long long)code[1]);
        }
        c->at++;
    }
}

typedef struct result_cursor {
    const sc_json *rows;
    int at;
    bool ok;
    int first;
} result_cursor;

static void check_results(result_cursor *c, const sc_snapshot *s) {
    for (int i = 0; i < s->ride.event_count; i++) {
        if (s->ride.events[i].kind != SC_EVENT_RESULT) {
            continue;
        }
        const sc_alarm_result *r = &s->ride.last_result;
        if (c->first < 0) {
            c->first = r->result;
        }
        const sc_json *e = c->at < c->rows->count ? c->rows->items[c->at] : NULL;
        bool ok = e && s->ride.has_last_result && get_int(e, "beep") == r->beep && get_int(e, "figure") == r->figure && get_int(e, "garden") == r->garden
                  && get_int(e, "symbol") == r->symbol && get_int(e, "item") == r->item && get_int(e, "result") == r->result
                  && get_int(e, "endTick") == r->end_tick && get_int(e, "shot") == r->shot;
        if (!ok && c->ok) {
            CHECK(false, "the result %d at tick %d", c->at, s->tick);
            c->ok = false;
        }
        c->at++;
        break;
    }
}

static bool tally_equal(const sc_json *t, const sc_ride_tally *y, bool balks) {
    bool ok = get_int(t, "laps") == y->laps && get_int(t, "alarms") == y->alarms && get_int(t, "served") == y->served && get_int(t, "tooSoon") == y->too_soon
              && get_int(t, "wrong") == y->wrong && get_int(t, "heldFire") == y->held_fire && get_int(t, "garden") == y->garden
              && get_int(t, "bounces") == y->bounces && get_int(t, "onBeat") == y->on_beat && get_int(t, "points") == y->points
              && get_int(t, "bestStreak") == y->best_streak;
    if (balks) {
        ok = ok && get_int(t, "balks") == y->balks && get_int(t, "balkPoints") == y->balk_points;
    }
    return ok;
}

/// Replays a ride run (ride.json's run and variants) and checks it whole; returns the first result.
static int replay_ride(const char *label, const sc_stadium_parameters *p, const sc_input *inputs, int count, const sc_json *run) {
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, p);
    const sc_json *samples = sc_json_get(run, "samples");
    event_cursor events = {sc_json_get(run, "events"), 0, true, false};
    result_cursor results = {sc_json_get(run, "results"), 0, true, -1};
    int sample = 0;
    bool samples_ok = true;
    sc_ride_tally tally = {0};
    decisions d;
    decisions_start(&d, label);
    for (int t = 0; t < count; t++) {
        sc_snapshot s = sc_game_step(g, &inputs[t]);
        check_events(&events, &s);
        check_results(&results, &s);
        decisions_add(&d, &s);
        if (sample < samples->count && get_int(samples->items[sample], "t") == t) {
            bool ok = ride_sample(samples->items[sample++], &s, p->stands.seats);
            if (!ok && samples_ok) {
                CHECK(false, "%s: the sample at tick %d", label, t);
                samples_ok = false;
            }
        }
        tally = s.ride.tally;
    }
    CHECK(count == get_int(run, "ticks"), "%s: %d ticks", label, count);
    CHECK(samples_ok && sample == samples->count, "%s: %d of %d samples", label, sample, samples->count);
    CHECK(events.ok && events.at == events.rows->count, "%s: %d of %d events", label, events.at, events.rows->count);
    CHECK(results.ok && results.at == results.rows->count, "%s: %d of %d results", label, results.at, results.rows->count);
    CHECK(tally_equal(sc_json_get(run, "tally"), &tally, false), "%s: the tally", label);
    decisions_finish(&d, &tally);
    sc_game_free(g);
    free(g);
    return results.first;
}

static void test_ride(void) {
    sc_json *fixture = load_fixture("StadiumGameTests/Fixtures/ride.json");
    char error[256];
    sc_stadium_parameters p, stadium;
    CHECK(sc_stadium_parameters_decode(sc_json_get(fixture, "parameters"), &p, error, sizeof error), "ride parameters: %s", error);
    sc_stadium_parameters_default(&stadium);
    CHECK(sc_stadium_parameters_equal(&stadium, &p), "StadiumParameters.stadium is the fixture's");
    sc_kart_parameters kart, ride_kart, plain;
    CHECK(sc_kart_parameters_decode(sc_json_get(fixture, "kartParameters"), &kart, error, sizeof error), "kart parameters: %s", error);
    sc_stadium_kart(&stadium, &ride_kart);
    sc_kart_parameters_stadium(&plain);
    CHECK(sc_kart_parameters_equal(&ride_kart, &kart), "the ride's kart is the fixture's");
    CHECK(kart.cruise_speed == sc_fixed_from_double(6.0) && kart.track_count == 64 && !sc_kart_parameters_equal(&kart, &plain),
          "the ride's kart runs on the ride's ring");

    int count;
    sc_input *inputs = decode_inputs(sc_json_get(fixture, "inputs"), &count);
    int scripted_count;
    sc_input *scripted = sc_script_inputs(SC_HAND_RIDE, &stadium, -1, &scripted_count);
    CHECK(inputs_equal(scripted, scripted_count, inputs, count), "the ride hand produces the recorded inputs");
    sc_inputs_free(scripted, scripted_count);
    replay_ride("the ride", &p, inputs, count, sc_json_get(fixture, "run"));
    sc_inputs_free(inputs, count);

    const sc_json *variants = sc_json_get(fixture, "variants");
    CHECK(variants->count == SC_SCRIPT_VARIANT_COUNT, "five variants");
    for (int i = 0; i < SC_SCRIPT_VARIANT_COUNT; i++) {
        const sc_script_variant *v = &sc_script_variants[i];
        const char *kind = sc_hand_kind_name(v->kind);
        const sc_json *fv = sc_json_get(variants, kind);
        CHECK(fv && get_int(fv, "seed") == v->seed, "the %s variant's seed", kind);
        if (!fv) {
            continue;
        }
        sc_stadium_parameters q;
        sc_script_variant_parameters(v, &p, &q);
        int n;
        sc_input *vin = decode_inputs(sc_json_get(fv, "inputs"), &n);
        sc_stadium_parameters sq;
        sc_script_variant_parameters(v, &stadium, &sq);
        sc_input *hand = sc_script_inputs(v->kind, &sq, -1, &scripted_count);
        CHECK(inputs_equal(hand, scripted_count, vin, n), "the %s hand produces the recorded inputs", kind);
        sc_inputs_free(hand, scripted_count);
        char label[64];
        snprintf(label, sizeof label, "the %s variant", kind);
        int first = replay_ride(label, &q, vin, n, sc_json_get(fv, "run"));
        CHECK(first == v->result, "the %s variant's first doll: %d", kind, first);
        sc_inputs_free(vin, n);
    }
    sc_json_free(fixture);
}

static void test_repeat(void) {
    sc_json *fixture = load_fixture("StadiumGameTests/Fixtures/repeat.json");
    char error[256];
    sc_stadium_parameters p, stadium, balk;
    CHECK(sc_stadium_parameters_decode(sc_json_get(fixture, "parameters"), &p, error, sizeof error), "repeat parameters: %s", error);
    sc_stadium_parameters_default(&stadium);
    sc_script_balk_parameters(&stadium, &balk);
    CHECK(sc_stadium_parameters_equal(&balk, &p), "the balk parameters are the fixture's");
    const sc_json *runs = sc_json_get(fixture, "runs");
    CHECK(runs->count == SC_REPEAT_RUN_COUNT, "eight repeat runs");
    for (int r = 0; r < SC_REPEAT_RUN_COUNT; r++) {
        const sc_repeat_run *run = &sc_repeat_runs[r];
        const sc_json *entry = sc_json_get(runs, run->kind);
        CHECK(entry != NULL, "the %s run", run->kind);
        if (!entry) {
            continue;
        }
        const sc_json *toggles = sc_json_get(entry, "toggles"), *parks = sc_json_get(entry, "parks");
        bool ok = toggles->count == run->toggle_count && parks->count == run->park_count;
        for (int i = 0; ok && i < run->toggle_count; i++) {
            char key[16];
            snprintf(key, sizeof key, "%d", run->toggle_ticks[i]);
            ok = get_int(toggles, key) == run->toggle_states[i];
        }
        for (int i = 0; ok && i < run->park_count; i++) {
            char key[16];
            snprintf(key, sizeof key, "%d", run->park_ticks[i]);
            const sc_json *on = sc_json_get(parks, key);
            ok = on && on->boolean == run->park_on[i];
        }
        CHECK(ok, "the %s run's toggles and parks", run->kind);
        int count;
        sc_input *inputs = decode_inputs(sc_json_get(entry, "inputs"), &count);
        sc_input *scripted = sc_script_repeat_inputs(run, NULL, 0, run->ticks);
        CHECK(inputs_equal(scripted, run->ticks, inputs, count), "the %s run's inputs", run->kind);
        sc_inputs_free(scripted, run->ticks);

        const sc_json *rj = sc_json_get(entry, "run");
        const sc_json *samples = sc_json_get(rj, "samples");
        event_cursor events = {sc_json_get(rj, "events"), 0, true, false};
        sc_game *g = malloc(sizeof(sc_game));
        sc_game_init(g, &p);
        int sample = 0;
        bool samples_ok = true;
        sc_ride_tally tally = {0};
        decisions d;
        decisions_start(&d, run->kind);
        for (int t = 0; t < count; t++) {
            sc_snapshot s = sc_game_step(g, &inputs[t]);
            check_events(&events, &s);
            decisions_add(&d, &s);
            tally = s.ride.tally;
            if (sample < samples->count && get_int(samples->items[sample], "t") == t) {
                const sc_json *f = samples->items[sample++];
                const sc_repeat_snapshot *rp = &s.ride.repeat;
                int64_t car[9];
                car_values(&s.car, car);
                bool sok = ints_equal(sc_json_get(f, "car"), car, 9) && get_int(f, "lap") == s.ride.lap && get_int(f, "state") == rp->state
                           && get_int(f, "direction") == rp->direction && get_int(f, "turning") == rp->turning && get_int(f, "lo") == rp->lo
                           && get_int(f, "hi") == rp->hi && get_int(f, "unwrapped") == rp->unwrapped && get_int(f, "railed") == s.ride.railed
                           && get_int(f, "pitcherInView") == s.ride.pitcher.in_view && get_int(f, "inQuadrant") == s.ride.whaley.in_quadrant
                           && get_int(f, "whaleyShown") == s.ride.whaley.shown && get_int(f, "parked") == rp->parked
                           && get_int(f, "held") == sc_repeat_is_held(rp);
                if (!sok && samples_ok) {
                    CHECK(false, "the %s run's sample at tick %d", run->kind, t);
                    samples_ok = false;
                }
            }
        }
        CHECK(count == get_int(rj, "ticks"), "the %s run's length", run->kind);
        CHECK(samples_ok && sample == samples->count, "the %s run: %d of %d samples", run->kind, sample, samples->count);
        CHECK(events.ok && events.at == events.rows->count, "the %s run: %d of %d events", run->kind, events.at, events.rows->count);
        const sc_json *t = sc_json_get(rj, "tally");
        CHECK(get_int(t, "laps") == tally.laps && get_int(t, "alarms") == tally.alarms, "the %s run's tally", run->kind);
        decisions_finish(&d, &tally);
        sc_game_free(g);
        free(g);
        sc_inputs_free(inputs, count);
    }
    sc_json_free(fixture);
}

static void replay_balk(const char *label, const sc_stadium_parameters *p, const sc_input *inputs, int count, const sc_json *run, int want_outcome) {
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, p);
    const sc_json *samples = sc_json_get(run, "samples"), *balks = sc_json_get(run, "balks");
    event_cursor events = {sc_json_get(run, "events"), 0, true, true};
    int sample = 0, balk = 0, first_outcome = -1, balk_points = 0;
    bool samples_ok = true, balks_ok = true;
    sc_ride_tally tally = {0};
    decisions d;
    decisions_start(&d, label);
    for (int t = 0; t < count; t++) {
        sc_snapshot s = sc_game_step(g, &inputs[t]);
        check_events(&events, &s);
        decisions_add(&d, &s);
        tally = s.ride.tally;
        for (int i = 0; i < s.ride.event_count; i++) {
            const sc_ride_event *e = &s.ride.events[i];
            if (e->kind == SC_EVENT_FIELDED && first_outcome < 0) {
                first_outcome = e->outcome;
            }
            if (e->kind == SC_EVENT_BALK) {
                const sc_json *b = balk < balks->count ? balks->items[balk] : NULL;
                int released = s.ride.pitcher.has_throw ? s.ride.pitcher.throw_in_play.released : -1;
                balks_ok = balks_ok && b && get_int(b, "type") == e->outcome && get_int(b, "released") == released && get_int(b, "call") == s.tick
                           && get_int(b, "points") == e->points && get_int(b, "until") == e->until;
                balk_points += b ? (int)get_int(b, "points") : 0;
                balk++;
            }
        }
        if (sample < samples->count && get_int(samples->items[sample], "t") == t) {
            const sc_json *f = samples->items[sample++];
            bool ok = ride_sample(f, &s, p->stands.seats) && pitcher_sample(sc_json_get(f, "pitcher"), &s);
            if (!ok && samples_ok) {
                CHECK(false, "%s: the sample at tick %d", label, t);
                samples_ok = false;
            }
        }
    }
    CHECK(count == get_int(run, "ticks"), "%s: %d ticks", label, count);
    CHECK(samples_ok && sample == samples->count, "%s: %d of %d samples", label, sample, samples->count);
    CHECK(events.ok && events.at == events.rows->count, "%s: %d of %d events", label, events.at, events.rows->count);
    CHECK(balks_ok && balk == balks->count, "%s: %d of %d balks", label, balk, balks->count);
    CHECK(tally.balks == balks->count && tally.balk_points == balk_points && tally.points == tally.balk_points, "%s: the balk tally", label);
    decisions_finish(&d, &tally);
    if (want_outcome >= 0) {
        CHECK(first_outcome == want_outcome, "%s: the first throw is %d, not %d", label, first_outcome, want_outcome);
    }
    sc_game_free(g);
    free(g);
}

static void test_balk(void) {
    sc_json *fixture = load_fixture("StadiumGameTests/Fixtures/balk.json");
    char error[256];
    sc_stadium_parameters p, stadium, balk;
    CHECK(sc_stadium_parameters_decode(sc_json_get(fixture, "parameters"), &p, error, sizeof error), "balk parameters: %s", error);
    sc_stadium_parameters_default(&stadium);
    sc_script_balk_parameters(&stadium, &balk);
    CHECK(sc_stadium_parameters_equal(&balk, &p), "the balk parameters are the fixture's");
    const sc_json *story = sc_json_get(fixture, "story");
    CHECK(strcmp(sc_json_get(story, "kind")->string, sc_pitcher_kind_name(SC_BALK_STORY_KIND)) == 0 && get_int(story, "seed") == SC_BALK_STORY_SEED,
          "the balk story");
    int count;
    sc_input *inputs = decode_inputs(sc_json_get(story, "inputs"), &count);
    sc_input *scripted = sc_script_pitcher_inputs(SC_BALK_STORY_KIND, &stadium, SC_SCRIPT_BALK_TICKS);
    CHECK(inputs_equal(scripted, SC_SCRIPT_BALK_TICKS, inputs, count), "the pitcher hand produces the story's inputs");
    sc_inputs_free(scripted, SC_SCRIPT_BALK_TICKS);
    replay_balk("the balk story", &p, inputs, count, sc_json_get(story, "run"), -1);
    sc_inputs_free(inputs, count);

    const sc_json *variants = sc_json_get(fixture, "variants");
    CHECK(variants->count == SC_BALK_VARIANT_COUNT, "seven balk variants");
    for (int i = 0; i < SC_BALK_VARIANT_COUNT; i++) {
        const sc_balk_variant *v = &sc_balk_variants[i];
        const char *kind = sc_pitcher_kind_name(v->kind);
        const sc_json *fv = sc_json_get(variants, kind);
        CHECK(fv && get_int(fv, "seed") == SC_BALK_STORY_SEED, "the %s variant", kind);
        if (!fv) {
            continue;
        }
        sc_input *vin = decode_inputs(sc_json_get(fv, "inputs"), &count);
        sc_input *hand = sc_script_pitcher_inputs(v->kind, &stadium, SC_SCRIPT_BALK_TICKS);
        CHECK(inputs_equal(hand, SC_SCRIPT_BALK_TICKS, vin, count), "the %s hand produces the recorded inputs", kind);
        sc_inputs_free(hand, SC_SCRIPT_BALK_TICKS);
        char label[64];
        snprintf(label, sizeof label, "the %s balk variant", kind);
        replay_balk(label, &p, vin, count, sc_json_get(fv, "run"), v->outcome);
        sc_inputs_free(vin, count);
    }

    // The throws are judged as the rules read.
    struct {
        int who, base, runners[2], runner_count, want;
    } cases[] = {
        {SC_CATCHER_AT_PLATE, -1, {SC_BASE_FIRST}, 1, SC_OUTCOME_ILLEGAL_PITCH},
        {SC_CATCHER_AT_BASE, SC_BASE_FIRST, {SC_BASE_FIRST}, 1, SC_OUTCOME_PICKOFF},
        {SC_CATCHER_AT_BASE, SC_BASE_SECOND, {SC_BASE_FIRST}, 1, SC_OUTCOME_UNOCCUPIED_BASE},
        {SC_CATCHER_AT_BASE, SC_BASE_THIRD, {SC_BASE_FIRST, SC_BASE_SECOND}, 2, SC_OUTCOME_UNOCCUPIED_BASE},
        {SC_CATCHER_AT_BASE, SC_BASE_THIRD, {SC_BASE_FIRST, SC_BASE_THIRD}, 2, SC_OUTCOME_PICKOFF},
        {SC_CATCHER_AT_BASE, SC_BASE_FIRST, {SC_BASE_SECOND}, 1, SC_OUTCOME_UNOCCUPIED_BASE},
        {SC_CATCHER_OUTFIELD, -1, {SC_BASE_FIRST}, 1, SC_OUTCOME_NO_BALL},
        {SC_CATCHER_FAN, -1, {SC_BASE_FIRST}, 1, SC_OUTCOME_NO_BALL},
        {SC_CATCHER_NOBODY, -1, {SC_BASE_FIRST}, 1, SC_OUTCOME_NO_BALL},
        {SC_CATCHER_PITCHER, -1, {SC_BASE_FIRST}, 1, SC_OUTCOME_HIS_OWN},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        CHECK(sc_outcome_judge(cases[i].who, cases[i].base, cases[i].runners, cases[i].runner_count) == cases[i].want, "judging case %zu", i);
    }
    sc_json_free(fixture);
}

static void test_tables(void) {
    // Fielder.all and the runner spots, written as raw values in C, are the Swift decimals.
    struct {
        double x, z, head, torso;
    } fielders[SC_FIELDER_COUNT] = {{0.0, -1.5, 1.0, 0.55}, {-0.9, -0.4, 1.7, 1.0}, {0.0, -2.6, 1.6, 1.0}, {18.9, 18.6, 1.75, 1.0}, {6.0, 33.0, 1.75, 1.0}, {-6.0, 33.0, 1.75, 1.0}, {-18.9, 18.6, 1.75, 1.0}, {-30.0, 85.0, 1.75, 1.0}, {0.0, 102.0, 1.75, 1.0}, {30.0, 85.0, 1.75, 1.0}};
    const sc_fielder *all = sc_fielders();
    for (int i = 0; i < SC_FIELDER_COUNT; i++) {
        CHECK(all[i].x == sc_fixed_from_double(fielders[i].x) && all[i].z == sc_fixed_from_double(fielders[i].z)
                  && all[i].head_y == sc_fixed_from_double(fielders[i].head) && all[i].torso_y == sc_fixed_from_double(fielders[i].torso),
              "fielder %s", all[i].name);
    }
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    CHECK(p.ride.pitcher.point_count == 4 && p.ride.pitcher.hold_count == 4, "points and holds cover the four balks");
}

void test_game(void) {
    test_tables();
    test_ride();
    test_repeat();
    test_balk();
}
