// CrowdCoreTests: Fixtures/crowd.json comes from python/whaley_tools/stadium/crowd.py.

#include <stdlib.h>
#include <string.h>

#include "check.h"

#define F(v) sc_fixed_from_double(v)

// Keep inputs aligned with scope_script in python/whaley_tools/stadium/crowd.py.
static sc_aim_input scope_script(int t, sc_fixed s) {
    sc_aim_input none = {SC_AIM_NONE, 0, 0, 0};
    if (t == 20) {
        sc_aim_input in = {SC_AIM_BEGAN, F(300.0), F(-200.0), 0};
        return in;
    }
    if (21 <= t && t < 60) {
        return sc_aim_move(7, -3, s, 0);
    }
    if (t == 60 || t == 100 || t == 301 || t == 380) {
        sc_aim_input in = {SC_AIM_ENDED, 0, 0, 0};
        return in;
    }
    if (t == 150 || t == 300 || t == 330) {
        sc_aim_input in = {SC_AIM_BEGAN, 0, 0, 0};
        return in;
    }
    if (151 <= t && t < 200) {
        return sc_aim_move(-11, 5, s, 0);
    }
    if (t == 200) {
        sc_aim_input in = {SC_AIM_CANCELLED, 0, 0, 0};
        return in;
    }
    if (250 <= t && t < 260) {
        return sc_aim_move(40, 40, s, 0);
    }
    if (331 <= t && t < 380) {
        return sc_aim_move(0, 70, s, 0);
    }
    return none;
}

static bool vec_row(const sc_json *row, sc_vec3 v) {
    return row && row->count == 3 && fixture_int(row, 0) == v.x && fixture_int(row, 1) == v.y && fixture_int(row, 2) == v.z;
}

typedef struct schedule {
    int count;
    sc_fan_thought *thoughts;
    bool *called;
    int tick;
} schedule;

static int schedule_phase(void *context, int figure) {
    const schedule *s = context;
    for (int k = 0; k < s->count; k++) {
        if (s->thoughts[k].figure == figure && !s->called[k]) {
            int phase = sc_fan_thought_phase(&s->thoughts[k], s->tick);
            if (phase >= 0) {
                return phase;
            }
        }
    }
    return -1;
}

static void flags_at(const sc_json *map, int t, bool *flags, int count) {
    memset(flags, 0, sizeof(bool) * (size_t)count);
    char key[16];
    snprintf(key, sizeof key, "%d", t);
    const sc_json *list = sc_json_get(map, key);
    for (int i = 0; list && i < list->count; i++) {
        flags[fixture_int(list, i)] = true;
    }
}

void test_crowd(void) {
    sc_json *fixture = load_fixture("CrowdCoreTests/Fixtures/crowd.json");
    char error[256];
    sc_stands stands, stadium;
    CHECK(sc_stands_decode(sc_json_get(fixture, "stands"), &stands, error, sizeof error), "stands: %s", error);
    sc_stands_stadium(&stadium);
    CHECK(sc_stands_equal(&stands, &stadium), "StandsParameters.stadium is the fixture's");
    int n = sc_stands_figures(&stadium, NULL, 0);
    CHECK(n == 192, "192 figures");
    sc_figure *figures = calloc((size_t)n, sizeof(sc_figure));
    sc_stands_figures(&stadium, figures, n);
    const sc_json *rows = sc_json_get(fixture, "figures");
    bool same = rows->count == n;
    for (int i = 0; same && i < n; i++) {
        const sc_json *r = rows->items[i];
        same = fixture_int(r, 0) == figures[i].x && fixture_int(r, 1) == figures[i].base && fixture_int(r, 2) == figures[i].z
               && fixture_int(r, 3) == figures[i].head_y && fixture_int(r, 4) == figures[i].torso_y;
    }
    CHECK(same, "the figures are the Python's");
    CHECK(figures[0].x == 0 && figures[0].z == F(45.0) - F(70.0), "figure 0");
    CHECK(sc_abs(figures[32].x) < F(0.01) && F(114.0) < figures[32].z, "figure 32");
    int row, seat;
    sc_stands_place(&stadium, 72, &row, &seat);
    CHECK(row == 1 && seat == 8, "the place of figure 72");

    sc_camera camera;
    CHECK(sc_camera_decode(sc_json_get(fixture, "camera"), &camera, error, sizeof error), "camera: %s", error);
    const sc_json *views = sc_json_get(fixture, "cameraViews");
    for (int v = 0; v < views->count; v++) {
        const sc_json *view = views->items[v];
        int target = (int)sc_json_get(view, "target")->integer;
        sc_camera_basis b = sc_camera_basis_looking_at(&camera, sc_figure_head(&figures[target]));
        const sc_json *basis = sc_json_get(view, "basis");
        CHECK(vec_row(basis->items[0], b.forward) && vec_row(basis->items[1], b.right) && vec_row(basis->items[2], b.up), "basis on %d", target);
        const sc_json *framed = sc_json_get(view, "framed");
        int at = 0;
        bool ok = true;
        for (int i = 0; i < n; i++) {
            if (sc_camera_frames(&camera, sc_figure_head(&figures[i]), &b)) {
                ok = ok && at < framed->count && fixture_int(framed, at) == i;
                at++;
            }
        }
        CHECK(ok && at == framed->count, "framed on %d", target);
    }

    sc_aim_parameters aim;
    CHECK(sc_aim_parameters_decode(sc_json_get(fixture, "aim"), &aim, error, sizeof error), "aim: %s", error);
    sc_scope scope = {F(0.25), 0, false, 0};
    const sc_json *expected = sc_json_get(fixture, "scope");
    bool scope_ok = true;
    int fires[8], fire_count = 0;
    for (int t = 0; t < expected->count; t++) {
        sc_aim_input in = scope_script(t, aim.sensitivity[0]);
        bool fire = sc_scope_step(&scope, &aim, &in);
        const sc_json *r = expected->items[t];
        scope_ok = scope_ok && fixture_int(r, 0) == scope.yaw && fixture_int(r, 1) == scope.pitch && fixture_int(r, 2) == (scope.holding ? 1 : 0)
                   && fixture_int(r, 3) == (fire ? 1 : 0);
        if (fire && fire_count < 8) {
            fires[fire_count++] = t;
        }
    }
    CHECK(scope_ok, "relative aiming through the scripted run");
    CHECK(fire_count == 3 && fires[0] == 60 && fires[1] == 301 && fires[2] == 380, "the scope fires at 60, 301 and 380");

    sc_vec3 muzzle = sc_v3(0, 0, 0);
    const sc_json *mj = sc_json_get(fixture, "muzzle");
    muzzle = sc_v3(fixture_int(mj, 0), fixture_int(mj, 1), fixture_int(mj, 2));
    const sc_json *rays = sc_json_get(fixture, "rays");
    for (int i = 0; i < rays->count; i++) {
        const sc_json *ray = rays->items[i];
        int figure = (int)sc_json_get(ray, "figure")->integer;
        int64_t yaw = sc_json_get(ray, "yaw")->integer, pitch = sc_json_get(ray, "pitch")->integer;
        int64_t dyaw = sc_json_get(ray, "dyaw")->integer, dpitch = sc_json_get(ray, "dpitch")->integer;
        sc_vec3 d = sc_direction(sc_turn_normalize(yaw + dyaw), pitch + dpitch);
        sc_hit hit;
        bool found = sc_first_hit(muzzle, d, figures, n, 0, NULL, &hit);
        const sc_json *want = sc_json_get(ray, "hit");
        bool ok = want->type == SC_JSON_NULL ? !found
                                             : found && fixture_int(want, 0) == hit.figure && fixture_int(want, 1) == hit.part && fixture_int(want, 2) == hit.distance;
        CHECK(ok, "the ray at %d", figure);
        sc_vec3 h = sc_figure_head(&figures[figure]);
        sc_fixed dx = h.x - muzzle.x, dy = h.y - muzzle.y, dz = h.z - muzzle.z;
        CHECK(sc_bearing(dx, dz) == yaw && sc_elevation(dy, sc_sqrt(sc_mul(dx, dx) + sc_mul(dz, dz))) == pitch, "the aim at %d", figure);
    }
    const sc_json *first = rays->items[0];
    int skipped = (int)sc_json_get(first, "figure")->integer;
    bool *skip = calloc((size_t)n, sizeof(bool));
    skip[skipped] = true;
    sc_hit hit;
    bool found = sc_first_hit(muzzle, sc_direction(sc_json_get(first, "yaw")->integer, sc_json_get(first, "pitch")->integer), figures, n, 0, skip, &hit);
    CHECK(!found || hit.figure != skipped, "a skipped figure is never hit");
    free(skip);

    sc_crowd_parameters cp;
    CHECK(sc_crowd_parameters_decode(sc_json_get(fixture, "crowd"), &cp, error, sizeof error), "crowd parameters: %s", error);
    const sc_json *sched = sc_json_get(fixture, "schedule");
    schedule s = {sched->count, calloc((size_t)sched->count, sizeof(sc_fan_thought)), calloc((size_t)sched->count, sizeof(bool)), 0};
    for (int k = 0; k < sched->count; k++) {
        CHECK(sc_fan_thought_decode(sched->items[k], &s.thoughts[k], error, sizeof error), "thought: %s", error);
    }
    sc_crowd crowd;
    sc_crowd_init(&crowd, n, &cp);
    sc_digest digest = SC_DIGEST_INIT;
    const sc_json *strikes = sc_json_get(fixture, "strikes"), *catches = sc_json_get(fixture, "catches");
    const sc_json *run = sc_json_get(fixture, "crowdRun");
    const sc_json *samples = sc_json_get(run, "samples");
    bool *struck = calloc((size_t)n, sizeof(bool)), *caught = calloc((size_t)n, sizeof(bool));
    int sample = 0;
    bool samples_ok = true;
    for (int t = 0; t < 400; t++) {
        flags_at(strikes, t, struck, n);
        flags_at(catches, t, caught, n);
        for (int k = 0; k < s.count; k++) {
            for (int i = 0; i < n; i++) {
                if (struck[i] && s.thoughts[k].figure == i && sc_fan_thought_called_off(&s.thoughts[k], t, cp.strike_ticks)) {
                    s.called[k] = true;
                }
            }
            for (int i = 0; i < n; i++) {
                if (caught[i] && s.thoughts[k].figure == i && sc_fan_thought_called_off(&s.thoughts[k], t, cp.catch_ticks)) {
                    s.called[k] = true;
                }
            }
        }
        s.tick = t;
        sc_crowd_step(&crowd, struck, caught, schedule_phase, &s);
        sc_crowd_digest_mix(&digest, crowd.states, crowd.count);
        if (t % 10 == 0) {
            const sc_json *r = samples->items[sample++];
            samples_ok = samples_ok && fixture_int(r, 0) == t && fixture_int(r, 1) == crowd.states[3] && fixture_int(r, 2) == crowd.states[5]
                         && fixture_int(r, 3) == crowd.states[9] && fixture_int(r, 4) == crowd.states[64];
        }
    }
    CHECK(samples_ok && sample == samples->count, "the crowd's states");
    const sc_json *called = sc_json_get(run, "called");
    int at = 0;
    bool called_ok = true;
    for (int k = 0; k < s.count; k++) {
        if (s.called[k]) {
            called_ok = called_ok && at < called->count && fixture_int(called, at) == k;
            at++;
        }
    }
    CHECK(called_ok && at == called->count, "the thoughts called off");
    char hex[17];
    sc_digest_hex(&digest, hex);
    CHECK(strcmp(hex, sc_json_get(run, "digest")->string) == 0, "crowd digest %s", hex);
    sc_crowd_free(&crowd);
    free(struck);
    free(caught);
    free(s.thoughts);
    free(s.called);

    // Thought phases reveal only the final picture, and the reel lands on every symbol.
    sc_fan_thought request = sc_fan_thought_make(4, 300, 360, 90, SC_SYMBOL_HOT_DOG);
    sc_fan_thought other = sc_fan_thought_make(4, 500, 560, 90, SC_SYMBOL_MUSTARD);
    CHECK(sc_fan_thought_phase(&request, 209) < 0 && sc_fan_thought_phase(&request, 210) == SC_PHASE_SPINNING
              && sc_fan_thought_phase(&request, 299) == SC_PHASE_SPINNING,
          "the reel spins before the reveal");
    CHECK(sc_fan_thought_phase(&request, 300) == SC_PHASE_REQUESTING && sc_fan_thought_phase(&request, 359) == SC_PHASE_REQUESTING
              && sc_fan_thought_phase(&request, 360) < 0,
          "a request shows until the end");
    CHECK(sc_fan_thought_phase(&other, 410) == SC_PHASE_SPINNING && sc_fan_thought_phase(&other, 500) == SC_PHASE_WATCHING
              && sc_fan_thought_phase(&other, 560) < 0,
          "other symbols are watched");
    CHECK(sc_fan_thought_called_off(&request, 100, 120) && !sc_fan_thought_called_off(&request, 90, 120), "calling off");
    CHECK(sc_fan_thought_called_off(&request, 359, 1) && !sc_fan_thought_called_off(&request, 360, 1), "calling off at the end");
    for (int symbol = 0; symbol < 4; symbol++) {
        sc_fan_thought thought = sc_fan_thought_make(4, 300, 390, 300, symbol);
        bool seen[4] = {false}, ok = true;
        for (int t = 0; t < 300; t++) {
            sc_thought_frame f;
            ok = ok && sc_fan_thought_frame(&thought, t, &f) && f.spinning && 0 <= f.progress && f.progress < 1;
            if (ok) {
                seen[f.symbol] = true;
            }
        }
        CHECK(ok && seen[0] && seen[1] && seen[2] && seen[3], "symbol %d: the reel shows every symbol", symbol);
        sc_thought_frame slot, last;
        sc_fan_thought_frame(&thought, 276, &slot);
        sc_fan_thought_frame(&thought, 299, &last);
        CHECK(slot.progress == 0 && slot.next_symbol == symbol, "symbol %d: the last slot", symbol);
        CHECK(last.symbol == slot.symbol && last.progress == 23.0 / 24.0, "symbol %d: the last frame", symbol);
        int ticks[3] = {300, 301, 389};
        for (int i = 0; i < 3; i++) {
            sc_thought_frame settled;
            CHECK(sc_fan_thought_frame(&thought, ticks[i], &settled) && !settled.spinning && settled.symbol == symbol && settled.next_symbol == symbol
                      && settled.progress == 0,
                  "symbol %d settled at %d", symbol, ticks[i]);
        }
        sc_thought_frame none;
        CHECK(!sc_fan_thought_frame(&thought, -1, &none) && !sc_fan_thought_frame(&thought, 390, &none), "symbol %d outside", symbol);
    }

    // Relative aiming promises.
    sc_aim_parameters p = {1, {4}, 1, {3}, F(0.1)};
    sc_fixed sens = p.sensitivity[0];
    sc_scope sc = {F(0.25), 0, false, 0};
    sc_aim_input down = {SC_AIM_BEGAN, F(300), F(-200), 0};
    bool fired = sc_scope_step(&sc, &p, &down);
    CHECK(!fired && sc.yaw == F(0.25) && sc.pitch == 0 && sc.holding, "a press only holds");
    int64_t yaw = F(0.25), pitch = 0;
    int64_t ks[5] = {3, -5, 11, 0, -2};
    for (int i = 0; i < 5; i++) {
        sc_aim_input mv = sc_aim_move(ks[i], -ks[i], sens, 0);
        sc_scope_step(&sc, &p, &mv);
        yaw += ks[i];
        pitch -= ks[i];
        CHECK(sc.yaw == sc_turn_normalize(yaw) && sc.pitch == pitch, "drag %lld", (long long)ks[i]);
    }
    CHECK(sc_mul(sc_aim_drag(7, sens), sens) == 7 && sc_mul(sc_aim_drag(-7, sens), sens) == -7, "drag inverts multiplication");
    sc_aim_input lift = {SC_AIM_ENDED, 0, 0, 0};
    bool a = sc_scope_step(&sc, &p, &lift), b2 = sc_scope_step(&sc, &p, &lift);
    CHECK(a && !b2, "a lift fires once");

    free(figures);
    sc_json_free(fixture);
}
