// BallgameCoreTests: the fixtures come from python/whaley_tools/stadium/ballgame.py.

#include <stdlib.h>
#include <string.h>

#include "check.h"

static bool event_row(const sc_json *row, int tick, const sc_ballgame_event *e) {
    const char *names[6] = {"start", "error", "runs", "final", "", "end"};
    if (!row || row->count < 2 || fixture_int(row, 0) != tick || row->items[1]->type != SC_JSON_STRING || strcmp(row->items[1]->string, names[e->kind]) != 0) {
        return false;
    }
    int64_t v[5];
    int n = 0;
    switch (e->kind) {
        case SC_BALLGAME_START:
            v[n++] = e->inning, v[n++] = e->half;
            break;
        case SC_BALLGAME_ERROR:
            v[n++] = e->index, v[n++] = e->inning, v[n++] = e->half, v[n++] = e->charged_to_home ? 1 : 0, v[n++] = e->run_scored ? 1 : 0;
            break;
        case SC_BALLGAME_RUNS:
            v[n++] = e->team, v[n++] = e->count, v[n++] = e->inning, v[n++] = e->half;
            break;
        case SC_BALLGAME_FINAL:
            v[n++] = e->away, v[n++] = e->home;
            break;
        case SC_BALLGAME_END:
            v[n++] = e->inning, v[n++] = e->half, v[n++] = e->errors;
            break;
    }
    if (row->count != n + 2) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (fixture_int(row, i + 2) != v[i]) {
            return false;
        }
    }
    return true;
}

static bool same_events(const sc_ballgame_snapshot *a, const sc_ballgame_snapshot *b) {
    if (a->event_count != b->event_count) {
        return false;
    }
    for (int i = 0; i < a->event_count; i++) {
        const sc_ballgame_event *x = &a->events[i], *y = &b->events[i];
        if (x->kind != y->kind || x->inning != y->inning || x->half != y->half || x->index != y->index || x->charged_to_home != y->charged_to_home
            || x->run_scored != y->run_scored || x->team != y->team || x->count != y->count || x->away != y->away || x->home != y->home
            || x->errors != y->errors) {
            return false;
        }
    }
    return true;
}

void test_ballgame(void) {
    sc_json *season = load_fixture("BallgameCoreTests/Fixtures/season-2026.json");
    const sc_json *games = sc_json_get(season, "games");
    CHECK(games->count == sc_season2026_count && sc_season2026_count == 162, "162 games");
    int errors = 0, halves = 0;
    bool table_ok = true;
    for (int i = 0; i < sc_season2026_count && i < games->count; i++) {
        const sc_ballgame_record *r = &sc_season2026[i];
        const sc_json *g = games->items[i];
        errors += r->error_count;
        halves += sc_ballgame_halves(r, NULL, 0);
        bool ok = sc_json_get(g, "gamePk")->integer == r->game_pk && strcmp(sc_json_get(g, "date")->string, r->date) == 0
                  && strcmp(sc_json_get(g, "away")->string, r->away) == 0 && strcmp(sc_json_get(g, "home")->string, r->home) == 0
                  && sc_json_get(g, "awayScore")->integer == r->away_score && sc_json_get(g, "homeScore")->integer == r->home_score;
        const sc_json *innings = sc_json_get(g, "innings");
        ok = ok && innings->count == r->inning_count;
        for (int k = 0; ok && k < r->inning_count; k++) {
            ok = fixture_int(innings->items[k], 0) == r->innings[k][0] && fixture_int(innings->items[k], 1) == r->innings[k][1];
        }
        const sc_json *errs = sc_json_get(g, "errors");
        ok = ok && errs->count == r->error_count;
        for (int k = 0; ok && k < r->error_count; k++) {
            const sc_json *e = errs->items[k];
            const sc_error_record *x = &r->errors[k];
            ok = sc_json_get(e, "inning")->integer == x->inning && sc_json_get(e, "half")->integer == x->half
                 && sc_json_get(e, "chargedToHome")->boolean == x->charged_to_home && strcmp(sc_json_get(e, "fielder")->string, x->fielder) == 0
                 && sc_json_get(e, "position")->integer == x->position && sc_json_get(e, "kind")->integer == x->kind
                 && sc_json_get(e, "runScored")->boolean == x->run_scored;
        }
        int away = 0, home = 0;
        for (int k = 0; k < r->inning_count; k++) {
            away += r->innings[k][0];
            home += r->innings[k][1] > 0 ? r->innings[k][1] : 0;
        }
        ok = ok && away == r->away_score && home == r->home_score && r->inning_count >= 9;
        if (!ok && table_ok) {
            CHECK(false, "game %d (%d) differs from the dataset", i, r->game_pk);
            table_ok = false;
        }
    }
    CHECK(table_ok, "the season table is the dataset");
    CHECK(errors == 198 && halves == 2865, "%d errors and %d halves", errors, halves);
    const sc_ballgame_record *r = sc_ballgame_record_find(823884);
    CHECK(r && strcmp(r->date, "2026-04-09") == 0 && !sc_ballgame_record_find(1), "finding records");
    sc_json_free(season);

    int away, home;
    sc_ballgame_score_before(r, 0, &away, &home);
    CHECK(away == 0 && home == 0, "the score before the first half");
    int seventh = sc_ballgame_half_index(r, 7, 1);
    CHECK(seventh == 13, "the bottom of the 7th is half 13");
    sc_ballgame_score_before(r, seventh, &away, &home);
    CHECK(away == 1 && home == 5, "the score before the bottom of the 7th");
    sc_ballgame_score_before(r, sc_ballgame_halves(r, NULL, 0), &away, &home);
    CHECK(away == r->away_score && home == r->home_score, "the score after the last half");
    CHECK(sc_ballgame_half_index(r, 9, 1) < 0, "the bottom of the 9th was not played");
    char title[48];
    sc_half_inning_title(2, 0, title, sizeof title);
    CHECK(strcmp(title, "top of the 2nd") == 0, "%s", title);
    sc_half_inning_title(11, 1, title, sizeof title);
    CHECK(strcmp(title, "bottom of the 11th") == 0, "%s", title);

    sc_json *fixture = load_fixture("BallgameCoreTests/Fixtures/ballgame-823884.json");
    char error[256];
    sc_ballgame_parameters p;
    CHECK(sc_ballgame_parameters_decode(sc_json_get(fixture, "parameters"), &p, error, sizeof error), "parameters: %s", error);
    sc_ballgame_parameters demo = sc_ballgame_parameters_demo();
    CHECK(memcmp(&p, &demo, sizeof p) == 0, "BallgameParameters.demo is the fixture's");
    int ticks = (int)sc_json_get(fixture, "ticks")->integer;
    const sc_json *run = sc_json_get(fixture, "run");
    const sc_json *samples = sc_json_get(run, "samples"), *events = sc_json_get(run, "events");
    sc_ballgame game;
    sc_ballgame_init(&game, sc_ballgame_record_find((int)sc_json_get(fixture, "gamePk")->integer), &p);
    sc_digest digest = SC_DIGEST_INIT;
    int sample = 0, event = 0;
    bool ok = true;
    for (int t = 0; t < ticks; t++) {
        sc_ballgame_snapshot s;
        sc_ballgame_step(&game, &s);
        sc_ballgame_digest_mix(&digest, &s);
        for (int e = 0; e < s.event_count; e++, event++) {
            ok = ok && event < events->count && event_row(events->items[event], t, &s.events[e]);
        }
        if (sample < samples->count && fixture_int(samples->items[sample], 0) == t) {
            const sc_json *row = samples->items[sample++];
            int64_t v[8] = {s.tick, s.half_index, s.ticks_into_half, s.inning, s.half, s.away_score, s.home_score, s.over ? 1 : 0};
            for (int i = 0; i < 8; i++) {
                ok = ok && fixture_int(row, i) == v[i];
            }
        }
    }
    CHECK(ok && sample == samples->count && event == events->count, "the replay matches the Python reference");
    CHECK(game.away_score == sc_json_get(run, "awayScore")->integer && game.home_score == sc_json_get(run, "homeScore")->integer
              && game.over == sc_json_get(run, "over")->boolean && game.fired_errors == sc_json_get(run, "firedErrors")->integer,
          "the final state");
    char hex[17];
    sc_digest_hex(&digest, hex);
    CHECK(strcmp(hex, sc_json_get(run, "digest")->string) == 0, "ballgame digest %s", hex);
    sc_json_free(fixture);

    // A game started part of the way is the replay's.
    int starts[7][2] = {{12, 140}, {2, 0}, {1, 69}, {1, 70}, {1, 71}, {5, 139}, {16, 100}};
    for (int i = 0; i < 7; i++) {
        sc_ballgame replayed, started;
        sc_ballgame_init(&replayed, r, &demo);
        sc_ballgame_snapshot a, b;
        while (replayed.half_index != starts[i][0] || replayed.ticks_into_half != starts[i][1]) {
            sc_ballgame_step(&replayed, &a);
        }
        sc_ballgame_parameters q = {140, 20, starts[i][0], starts[i][1]};
        sc_ballgame_init(&started, r, &q);
        CHECK(started.half_index == starts[i][0] && started.ticks_into_half == starts[i][1] && started.tick == 0, "start %d", i);
        CHECK(started.away_score == replayed.away_score && started.home_score == replayed.home_score && started.fired_errors == replayed.fired_errors,
              "start %d: the score", i);
        bool same = true;
        for (int t = 0; t < 600; t++) {
            sc_ballgame_step(&replayed, &a);
            sc_ballgame_step(&started, &b);
            same = same && same_events(&a, &b) && a.half_index == b.half_index && a.ticks_into_half == b.ticks_into_half && a.away_score == b.away_score
                   && a.home_score == b.home_score && a.over == b.over;
        }
        CHECK(same, "start %d plays on like the replay", i);
    }
    sc_json *old = sc_json_parse("{\"halfInningTicks\": 140, \"breakTicks\": 20}", 42, error, sizeof error);
    sc_ballgame_parameters older;
    CHECK(old && sc_ballgame_parameters_decode(old, &older, error, sizeof error) && memcmp(&older, &demo, sizeof older) == 0,
          "older parameter files start from the first pitch");
    sc_json_free(old);
}
