// WhaleKartCoreTests: Fixtures/ring-3600.json comes from python/whaley_tools/stadium/kart.py.

#include <stdlib.h>
#include <string.h>

#include "check.h"

#define F(v) sc_fixed_from_double(v)

static void car_values(const sc_car *c, int64_t out[9]) {
    int64_t v[9] = {c->x, c->z, c->heading, c->yaw_rate, c->speed, c->progress, c->offset, c->side, c->off_track ? 1 : 0};
    memcpy(out, v, sizeof v);
}

static bool row_equal(const sc_json *row, const int64_t *values, int n) {
    if (!row || row->type != SC_JSON_ARRAY || row->count != n) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (fixture_int(row, i) != values[i]) {
            return false;
        }
    }
    return true;
}

static void replay_model(const sc_json *fixture, const sc_kart_parameters *p, const sc_rope_input *inputs, int count, sc_rope_model model) {
    const sc_json *run = sc_json_get(sc_json_get(fixture, "models"), sc_rope_model_name(model));
    const sc_json *samples = sc_json_get(run, "samples");
    const sc_json *events = sc_json_get(run, "events");
    sc_world *w = malloc(sizeof(sc_world));
    sc_world_init(w, p, model);
    sc_digest digest = SC_DIGEST_INIT;
    int sample = 0, event = 0;
    bool samples_ok = true, events_ok = true;
    for (int t = 0; t < count; t++) {
        sc_world_snapshot s = sc_world_step(w, &inputs[t]);
        sc_kart_digest_mix(&digest, &s);
        for (int e = 0; e < s.report->event_count; e++, event++) {
            const sc_json *row = event < events->count ? events->items[event] : NULL;
            bool ok = row && row->count == 3 && fixture_int(row, 0) == t && row->items[1]->type == SC_JSON_STRING
                      && strcmp(row->items[1]->string, "clink") == 0 && fixture_int(row, 2) == s.report->events[e];
            if (!ok && events_ok) {
                CHECK(false, "model %s: event %d at tick %d", sc_rope_model_name(model), event, t);
                events_ok = false;
            }
        }
        if (sample < samples->count && sc_json_get(samples->items[sample], "t")->integer == t) {
            const sc_json *row = samples->items[sample++];
            int64_t car[9];
            car_values(&s.car, car);
            bool ok = row_equal(sc_json_get(row, "car"), car, 9);
            const sc_json *cans = sc_json_get(row, "cans"), *strain = sc_json_get(row, "strain");
            ok = ok && cans->count == s.report->count && strain->count == s.report->count;
            for (int i = 0; ok && i < s.report->count; i++) {
                int64_t pos[3] = {s.report->cans[i].position.x, s.report->cans[i].position.y, s.report->cans[i].position.z};
                ok = row_equal(cans->items[i], pos, 3) && fixture_int(strain, i) == s.report->strain[i];
            }
            if (!ok && samples_ok) {
                CHECK(false, "model %s: the sample at tick %d", sc_rope_model_name(model), t);
                samples_ok = false;
            }
        }
    }
    CHECK(samples_ok && sample == samples->count, "model %s: %d of %d samples", sc_rope_model_name(model), sample, samples->count);
    CHECK(events_ok && event == events->count, "model %s: %d of %d events", sc_rope_model_name(model), event, events->count);
    int64_t car[9];
    car_values(&w->car, car);
    CHECK(row_equal(sc_json_get(run, "car"), car, 9), "model %s: the final kart", sc_rope_model_name(model));
    CHECK(w->off_track_ticks == sc_json_get(run, "offTrackTicks")->integer, "model %s: off-track ticks", sc_rope_model_name(model));
    char hex[17];
    sc_digest_hex(&digest, hex);
    CHECK(strcmp(hex, sc_json_get(run, "digest")->string) == 0, "model %s: digest %s, pinned %s", sc_rope_model_name(model), hex,
          sc_json_get(run, "digest")->string);
    free(w);
}

void test_kart(void) {
    sc_json *fixture = load_fixture("WhaleKartCoreTests/Fixtures/ring-3600.json");
    char error[256];
    sc_kart_parameters p, stadium;
    CHECK(sc_kart_parameters_decode(sc_json_get(fixture, "parameters"), &p, error, sizeof error), "kart parameters: %s", error);
    sc_kart_parameters_stadium(&stadium);
    CHECK(sc_kart_parameters_equal(&stadium, &p), "KartParameters.stadium is the fixture's");
    CHECK(stadium.track_count == 64, "64 ring points");
    CHECK(stadium.track_points[0].x == 0 && stadium.track_points[0].z == F(45.0) - F(62.0), "the ring starts at home plate's side");
    for (int i = 0; i < stadium.track_count; i++) {
        sc_fixed dx = stadium.track_points[i].x, dz = stadium.track_points[i].z - F(45.0);
        CHECK(sc_abs(sc_sqrt(sc_mul(dx, dx) + sc_mul(dz, dz)) - F(62.0)) < F(0.01), "ring point %d on the circle", i);
    }

    const sc_json *inputs = sc_json_get(fixture, "inputs");
    int count = inputs->count;
    sc_rope_input *rope = calloc((size_t)count, sizeof(sc_rope_input));
    bool script_ok = true;
    for (int t = 0; t < count; t++) {
        const sc_json *in = inputs->items[t];
        rope[t].held = (int)sc_json_get(in, "held")->integer;
        rope[t].dx = sc_json_get(in, "dx")->integer;
        rope[t].dz = sc_json_get(in, "dz")->integer;
        rope[t].toss = sc_json_get(in, "toss")->boolean;
        rope[t].tvx = sc_json_get(in, "tvx")->integer;
        rope[t].tvz = sc_json_get(in, "tvz")->integer;
        sc_rope_input demo = sc_demo_input(t);
        script_ok = script_ok && sc_rope_input_equal(&demo, &rope[t]);
    }
    CHECK(count == SC_DEMO_TICKS && script_ok, "the demo script is the fixture's inputs");
    replay_model(fixture, &p, rope, count, SC_ROPE_RULES);
    replay_model(fixture, &p, rope, count, SC_ROPE_PBD);

    // Nothing on the strings moves the kart, and the kart reaches cruising speed on time.
    sc_world *played = malloc(sizeof(sc_world)), *alone = malloc(sizeof(sc_world));
    for (int m = 0; m < 2; m++) {
        sc_world_init(played, &stadium, (sc_rope_model)m);
        sc_world_init(alone, &stadium, (sc_rope_model)m);
        sc_rope_input none = sc_rope_input_none();
        bool same = true;
        for (int t = 0; t < SC_DEMO_TICKS && same; t++) {
            sc_rope_input in = sc_demo_input(t);
            sc_world_snapshot a = sc_world_step(played, &in), b = sc_world_step(alone, &none);
            same = sc_car_equal(&a.car, &b.car);
        }
        CHECK(same, "model %d: the strings never move the kart", m);
    }
    sc_world_init(played, &stadium, SC_ROPE_PBD);
    int reached = -1;
    sc_rope_input none = sc_rope_input_none();
    for (int t = 0; t < 600; t++) {
        sc_world_snapshot s = sc_world_step(played, &none);
        if (reached < 0 && s.car.speed == stadium.cruise_speed) {
            reached = t;
        }
    }
    CHECK(reached >= 115 && reached <= 125, "cruising after %d ticks", reached);
    free(played);
    free(alone);

    sc_fixed dx, dz;
    sc_kart_reach(&stadium, 0, 2, F(-6.0), F(-4.0), &dx, &dz);
    sc_fixed ex = dx - stadium.hitches[0];
    CHECK(sc_abs(sc_sqrt(sc_mul(ex, ex) + sc_mul(dz, dz)) - sc_muli(stadium.segment, 3)) < F(0.001), "reach is clamped");
    CHECK(sc_kart_is_right(&stadium, 3) && sc_kart_is_right(&stadium, 5) && !sc_kart_is_right(&stadium, 0) && !sc_kart_is_right(&stadium, 2)
              && !sc_kart_is_right(&stadium, 6) && !sc_kart_is_right(&stadium, -1),
          "left and right strings");

    // Recordings survive JSON in both directions.
    sc_kart_recording demo, back;
    sc_demo_recording(&demo, SC_ROPE_RULES, NULL);
    sc_json *encoded = sc_kart_recording_encode(&demo);
    char *text = sc_json_write(encoded);
    sc_json *parsed = sc_json_parse(text, strlen(text), error, sizeof error);
    CHECK(parsed && sc_kart_recording_decode(parsed, &back, error, sizeof error), "the demo recording decodes: %s", error);
    bool same = back.count == demo.count && back.model == demo.model && sc_kart_parameters_equal(&back.parameters, &demo.parameters);
    for (int i = 0; same && i < demo.count; i++) {
        same = sc_rope_input_equal(&back.inputs[i], &demo.inputs[i]);
    }
    CHECK(same, "the demo recording survives JSON");
    sc_kart_recording_free(&back);
    sc_kart_recording_free(&demo);
    sc_json_free(parsed);
    sc_json_free(encoded);
    free(text);
    free(rope);
    sc_json_free(fixture);
}
