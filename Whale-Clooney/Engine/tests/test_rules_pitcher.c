// The Swift RepeatTests and BalkTests behaviour tests, ported with their names and expectations. The fixture replays
// they share with the recordings (repeat.json, balk.json) live in test_game.c.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "trace.h"

#define F(v) sc_fixed_from_double(v)

static sc_stadium_parameters balk_parameters(void) {
    sc_stadium_parameters p, q;
    sc_stadium_parameters_default(&p);
    sc_script_balk_parameters(&p, &q);
    return q;
}

static sc_stadium_parameters stadium(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return p;
}

/// StadiumScript.repeatInputs(toggles:parks:ticks:) replayed.
static trace repeat_run(const sc_stadium_parameters *p, const sc_repeat_run *run) {
    sc_input *inputs = sc_script_repeat_inputs(run, NULL, 0, run->ticks);
    trace t = trace_run(p, inputs, run->ticks);
    sc_inputs_free(inputs, run->ticks);
    return t;
}

/// StadiumScript.pitcherInputs(kind:ticks:) from the stadium's parameters, replayed with these.
static trace pitcher_run(const sc_stadium_parameters *p, int kind, int ticks) {
    sc_stadium_parameters base = stadium();
    sc_input *inputs = sc_script_pitcher_inputs(kind, &base, ticks);
    trace t = trace_run(p, inputs, ticks);
    sc_inputs_free(inputs, ticks);
    return t;
}

/// The ticks with an event of this kind, and a value read from each such snapshot.
static int ticks_with(const trace *t, int kind, int *ticks, int *values, int (*value)(const sc_snapshot *), int cap) {
    int n = 0;
    for (int i = 0; i < t->count; i++) {
        if (has_event(&t->ticks[i], kind)) {
            if (n < cap) {
                ticks[n] = t->ticks[i].tick;
                if (values) {
                    values[n] = value(&t->ticks[i]);
                }
            }
            n++;
        }
    }
    return n;
}

static int direction_of(const sc_snapshot *s) { return s->ride.repeat.direction; }
static int lap_of(const sc_snapshot *s) { return s->ride.lap; }

static bool same(const int *a, int n, const int *b, int m) { return n == m && memcmp(a, b, sizeof(int) * (size_t)n) == 0; }

static const sc_ride_event *event_with(const sc_snapshot *s, int kind, int value) {
    for (int i = 0; i < s->ride.event_count; i++) {
        if ((int)s->ride.events[i].kind == kind && s->ride.events[i].value == value) {
            return &s->ride.events[i];
        }
    }
    return NULL;
}

static bool parked_event(const sc_snapshot *s, bool on) {
    for (int i = 0; i < s->ride.event_count; i++) {
        if (s->ride.events[i].kind == SC_EVENT_PARKED && s->ride.events[i].flag == on) {
            return true;
        }
    }
    return false;
}

static bool parked_at(const sc_repeat_snapshot *r, sc_fixed spot) { return r->has_parked_at && r->parked_at == spot; }

// MARK: RepeatTests

static void the_pitchers_stretch_repeats(void) {
    sc_stadium_parameters p = balk_parameters();
    const sc_stretch *rp = &p.ride.repeat.pitcher;
    sc_repeat_run run = {"pitcher", 1, {0}, {SC_REPEAT_PITCHER}, 0, {0}, {false}, 5400};
    trace t = repeat_run(&p, &run);
    int ticks[16], dirs[16];
    int n = ticks_with(&t, SC_EVENT_TURNAROUND, ticks, dirs, direction_of, 16);
    int want[6] = {3427, 3814, 4201, 4588, 4975, 5362}, want_dirs[6] = {-1, 1, -1, 1, -1, 1};
    CHECK(same(ticks, n, want, 6) && same(dirs, n, want_dirs, 6), "the pitcher's stretch turns at its ends");
    bool ends = true;
    for (int i = 0; i < n && i < 16; i++) {
        sc_fixed u = t.ticks[ticks[i]].ride.repeat.unwrapped;
        ends = ends && sc_abs(u - (dirs[i] < 0 ? rp->values[1] : rp->values[0])) < F(0.5);
    }
    CHECK(ends, "each turn at the stretch's end or beginning");
    const sc_repeat_snapshot *r0 = &t.ticks[0].ride.repeat;
    CHECK(r0->state == SC_REPEAT_PITCHER && r0->lo == rp->values[0] && r0->hi == rp->values[1], "the stretch from the start");
    CHECK(sc_repeat_is_turning(&t.ticks[3427].ride.repeat) && !sc_repeat_is_turning(&t.ticks[3490].ride.repeat), "turning, then turned");
    CHECK(t.ticks[3460].car.speed < F(4.5) && t.ticks[3600].car.speed == F(6.0), "slowed for the turn");
    CHECK(t.ticks[3600].ride.repeat.direction == -1 && t.ticks[3600].car.progress < t.ticks[3500].car.progress, "driving back");
    bool inside = true;
    int in_view = 0;
    for (int i = 3427; i < t.count; i++) {
        sc_fixed u = t.ticks[i].ride.repeat.unwrapped;
        inside = inside && rp->values[0] - F(2.0) <= u && u <= rp->values[1] + F(2.0);
        in_view += t.ticks[i].ride.pitcher.in_view;
    }
    CHECK(inside, "within the stretch");
    CHECK(in_view > (5400 - 3427) * 3 / 5, "in view %d of %d", in_view, 5400 - 3427);
    CHECK(t.ticks[t.count - 1].ride.tally.laps == 0 && t.ticks[t.count - 1].ride.repeat.ever, "no lap, the toggle used");
    trace_free(&t);
}

static void the_cannons_stretch_repeats(void) {
    sc_stadium_parameters p = balk_parameters();
    const sc_stretch *rp = &p.ride.repeat.cannon;
    sc_repeat_run run = {"cannon", 1, {0}, {SC_REPEAT_CANNON}, 0, {0}, {false}, 6600};
    trace t = repeat_run(&p, &run);
    int ticks[16], values[16];
    int n = ticks_with(&t, SC_EVENT_TURNAROUND, ticks, values, direction_of, 16);
    int turns[2] = {2622, 5306}, dirs[2] = {-1, 1};
    CHECK(same(ticks, n, turns, 2) && same(values, n, dirs, 2), "the cannon's stretch turns");
    bool away = true, inside = true;
    for (int i = 0; i < t.count; i++) {
        away = away && !t.ticks[i].ride.pitcher.in_view;
        sc_fixed u = t.ticks[i].ride.repeat.unwrapped;
        inside = inside && rp->values[0] - F(2.0) <= u && u <= rp->values[1] + F(2.0);
    }
    CHECK(away && inside, "the pitcher never in view, within the stretch");
    n = ticks_with(&t, SC_EVENT_LAP, ticks, values, lap_of, 16);
    int laps[2] = {5276, 5417}, lap_values[2] = {-1, 0};
    CHECK(same(ticks, n, laps, 2) && same(values, n, lap_values, 2), "back and forth across the lap's start");
    n = ticks_with(&t, SC_EVENT_BEEP, ticks, NULL, NULL, 16);
    int beeps[7] = {636, 1571, 2406, 3129, 3994, 4762, 5722};
    CHECK(same(ticks, n, beeps, 7), "the dolls go off");
    trace_free(&t);
}

static void the_toggle_switched_off_turns_the_kart_forward_again(void) {
    sc_stadium_parameters p = balk_parameters();
    sc_repeat_run run = {"toggle", 2, {0, 3600}, {SC_REPEAT_PITCHER, SC_REPEAT_OFF}, 0, {0}, {false}, 4800};
    trace t = repeat_run(&p, &run);
    const sc_snapshot *s3600 = &t.ticks[3600];
    const sc_repeat_snapshot *r = &s3600->ride.repeat;
    CHECK(r->state == SC_REPEAT_OFF && r->direction == 1 && sc_repeat_is_turning(r), "switched off, turning forward");
    CHECK(event_with(s3600, SC_EVENT_REPEAT, SC_REPEAT_OFF) && event_with(s3600, SC_EVENT_TURNAROUND, 1), "the toggle and the turn");
    CHECK(event_with(&t.ticks[3812], SC_EVENT_LAP, 1), "a lap");
    const sc_ride_event *e = find_event(&t.ticks[4291], SC_EVENT_INTERLUDE);
    CHECK(e && e->flag && e->fan == 153 && e->number == 1, "the interlude");
    const sc_snapshot *last = &t.ticks[t.count - 1];
    CHECK(last->ride.repeat.unwrapped >= p.ride.interlude.at && last->ride.interlude.has_on, "waiting at its point");
    trace_free(&t);
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, &p);
    sc_input none = sc_input_none();
    for (int i = 0; i < 2700; i++) {
        sc_game_step(g, &none);
    }
    sc_input cannon = sc_input_none();
    cannon.repeat = SC_REPEAT_CANNON;
    sc_snapshot s = sc_game_step(g, &cannon);
    sc_fixed total = sc_track_total(&g->track);
    CHECK(s.ride.repeat.lo == p.ride.repeat.cannon.values[0] + total && s.ride.repeat.hi == p.ride.repeat.cannon.values[1] + total,
          "the stretch's next instance ahead");
    CHECK(s.ride.repeat.direction == 1 && !sc_repeat_is_turning(&s.ride.repeat), "on forward");
    sc_game_free(g);
    free(g);
}

static char *encoded(const sc_input *in) {
    sc_json *j = sc_input_encode(in);
    char *text = sc_json_write(j);
    sc_json_free(j);
    return text;
}

static bool decoded(const char *text, sc_input *out) {
    char error[128];
    sc_json *j = sc_json_parse(text, strlen(text), error, sizeof error);
    bool ok = j && sc_input_decode(j, out, error, sizeof error);
    sc_json_free(j);
    return ok;
}

static void the_toggle_is_an_input(void) {
    sc_input none = sc_input_none(), set = sc_input_none(), parked = sc_input_none(), back;
    set.repeat = SC_REPEAT_PITCHER;
    parked.repeat = SC_REPEAT_WHALEY;
    parked.parked = 1;
    char *a = encoded(&none), *b = encoded(&set), *c = encoded(&parked);
    CHECK(strcmp(a, "{}") == 0 && strcmp(b, "{\"repeat\":3}") == 0, "the toggle encodes: %s %s", a, b);
    CHECK(decoded(b, &back) && back.repeat == SC_REPEAT_PITCHER && back.finger.phase == SC_TOUCH_NONE && back.parked == -1, "and decodes");
    CHECK(strcmp(c, "{\"parked\":true,\"repeat\":2}") == 0, "static mode encodes: %s", c);
    CHECK(decoded("{\"parked\":false}", &back) && back.parked == 0 && back.repeat == -1 && !sc_input_equal(&back, &none), "parked false is an input");
    free(a);
    free(b);
    free(c);
    CHECK(sc_repeat_state_next(SC_REPEAT_OFF) == SC_REPEAT_CANNON && sc_repeat_state_next(SC_REPEAT_CANNON) == SC_REPEAT_WHALEY
              && sc_repeat_state_next(SC_REPEAT_WHALEY) == SC_REPEAT_PITCHER && sc_repeat_state_next(SC_REPEAT_PITCHER) == SC_REPEAT_INTERLUDE
              && sc_repeat_state_next(SC_REPEAT_INTERLUDE) == SC_REPEAT_OFF,
          "the toggle cycles");
    const char *names[5] = {"normal", "cannon", "whaley", "pitcher", "interlude"};
    bool named = true;
    for (int i = 0; i < 5; i++) {
        named = named && strcmp(sc_repeat_state_name(i), names[i]) == 0;
    }
    CHECK(named, "the states' names");
}

static void the_whaley_section_repeats(void) {
    sc_stadium_parameters p = balk_parameters();
    const sc_repeat_parameters *rp = &p.ride.repeat;
    sc_game *probe = malloc(sizeof(sc_game));
    sc_game_init(probe, &p);
    sc_fixed total = sc_track_total(&probe->track);
    sc_game_free(probe);
    free(probe);
    CHECK(rp->whaley.values[0] == F(312.0) && rp->whaley.values[1] == F(351.0) && rp->pitcher.values[1] < rp->whaley.values[0], "the stretch");
    sc_repeat_run run = {"whaley", 1, {0}, {SC_REPEAT_WHALEY}, 0, {0}, {false}, 3000};
    trace t = repeat_run(&p, &run);
    CHECK(t.ticks[0].ride.repeat.lo == rp->whaley.values[0] - total && t.ticks[0].ride.repeat.hi == rp->whaley.values[1] - total,
          "the instance round the lap's start");
    int ticks[16], values[16];
    int n = ticks_with(&t, SC_EVENT_TURNAROUND, ticks, values, direction_of, 16);
    int turns[6] = {454, 960, 1466, 1972, 2478, 2984}, dirs[6] = {-1, 1, -1, 1, -1, 1};
    CHECK(same(ticks, n, turns, 6) && same(values, n, dirs, 6), "the turns");
    n = ticks_with(&t, SC_EVENT_LAP, ticks, values, lap_of, 16);
    int laps[5] = {939, 1060, 1951, 2073, 2963}, lap_values[5] = {-1, 0, -1, 0, -1};
    CHECK(same(ticks, n, laps, 5) && same(values, n, lap_values, 5), "back and forth across the lap's start");
    bool quadrant = true, away = true, shown = true;
    int spans[16], span_count = 0, last = -1;
    for (int i = 0; i < t.count; i++) {
        const sc_snapshot *s = &t.ticks[i];
        quadrant = quadrant && s->ride.whaley.in_quadrant;
        away = away && !s->ride.pitcher.in_view;
        bool doll = s->ride.has_incident && sc_incident_on_jumbotron(&s->ride.incident, s->tick);
        shown = shown && s->ride.whaley.shown == !doll;
        if ((int)s->ride.whaley.shown != last) {
            if (span_count < 16) {
                spans[span_count] = s->tick;
            }
            span_count++;
            last = s->ride.whaley.shown;
        }
    }
    CHECK(quadrant, "never out of the quadrant");
    CHECK(away, "the pitcher never on the picture, even through a turn");
    n = ticks_with(&t, SC_EVENT_BEEP, ticks, NULL, NULL, 16);
    int beeps[3] = {636, 1571, 2351};
    CHECK(same(ticks, n, beeps, 3), "the dolls");
    CHECK(shown, "the game shown but for the dolls' fans");
    int want_spans[7] = {0, 636, 1026, 1571, 1961, 2351, 2741};
    CHECK(same(spans, span_count, want_spans, 7), "the Jumbotron's game on and off");
    trace_free(&t);
}

static void the_static_mode_holds_the_kart(void) {
    sc_stadium_parameters p = balk_parameters();
    const sc_repeat_spots *spots = &p.ride.repeat.spots;
    CHECK(spots->cannon == F(42.0) && spots->pitcher == F(298.0) && spots->whaley == F(30.0) && spots->interlude == F(40.0), "the spots");
    struct {
        int state;
        sc_fixed spot;
        int ticks;
    } levels[3] = {{SC_REPEAT_CANNON, spots->cannon, 1800}, {SC_REPEAT_WHALEY, spots->whaley, 1200}, {SC_REPEAT_PITCHER, spots->pitcher, 1500}};
    for (int k = 0; k < 3; k++) {
        const char *name = sc_repeat_state_name(levels[k].state);
        sc_repeat_run run = {name, 1, {0}, {levels[k].state}, 1, {0}, {true}, levels[k].ticks};
        trace t = repeat_run(&p, &run);
        sc_car at = t.ticks[0].car;
        bool held = true, unrailed = true, still = true, quadrant = true, outside = true, in_view = true, shown = true;
        for (int i = 0; i < t.count; i++) {
            const sc_snapshot *s = &t.ticks[i];
            held = held && sc_car_equal(&s->car, &at) && parked_at(&s->ride.repeat, levels[k].spot);
            unrailed = unrailed && !s->ride.railed;
            still = still && !has_event(s, SC_EVENT_TURNAROUND) && !has_event(s, SC_EVENT_LAP);
            quadrant = quadrant && s->ride.whaley.in_quadrant;
            outside = outside && !s->ride.whaley.in_quadrant;
            in_view = in_view && s->ride.pitcher.in_view;
            shown = shown && s->ride.whaley.shown == !(s->tick >= 636 && s->tick < 1026);
        }
        CHECK(held, "the %s level held at its spot", name);
        CHECK(at.speed == 0 && sc_abs(at.progress - levels[k].spot) < F(0.01) && at.offset < F(0.01), "the %s level set down on the ring at rest", name);
        CHECK(parked_event(&t.ticks[0], true) && unrailed, "the %s level parked, off the rails", name);
        CHECK(still, "the %s level: no turn and no lap", name);
        int beeps[8];
        int n = ticks_with(&t, SC_EVENT_BEEP, beeps, NULL, NULL, 8);
        bool none_in_view = true;
        for (int i = 0; i < t.count; i++) {
            none_in_view = none_in_view && !t.ticks[i].ride.pitcher.in_view;
        }
        const sc_snapshot *last = &t.ticks[t.count - 1];
        switch (levels[k].state) {
            case SC_REPEAT_CANNON: {
                int want[2] = {636, 1571};
                CHECK(outside && none_in_view && same(beeps, n, want, 2), "the Jumbotron on the doll's fan, the dolls going off");
                break;
            }
            case SC_REPEAT_WHALEY: {
                int want[1] = {636};
                CHECK(quadrant && none_in_view && same(beeps, n, want, 1), "the whaley level's quadrant and doll");
                CHECK(shown, "the game shown but for the doll's fan's while");
                break;
            }
            default:
                CHECK(in_view && last->ride.pitcher.fade == SC_ONE && last->ride.zoom < F(0.9), "on the pitcher, the Bullpen Cart faded, the view zoomed in");
                CHECK(n == 0, "zoomed in on him, no fan on the dolls' band");
                break;
        }
        trace_free(&t);
    }
    sc_repeat_run run = {"static", 3, {0, 600, 1800}, {SC_REPEAT_CANNON, SC_REPEAT_PITCHER, SC_REPEAT_OFF}, 3, {0, 900, 1500}, {true, false, true}, 2400};
    trace t = repeat_run(&p, &run);
    CHECK(parked_at(&t.ticks[599].ride.repeat, spots->cannon) && parked_at(&t.ticks[600].ride.repeat, spots->pitcher), "a new level, a new spot");
    CHECK(t.ticks[600].ride.repeat.lo == p.ride.repeat.pitcher.values[0] && t.ticks[600].ride.repeat.hi == p.ride.repeat.pitcher.values[1],
          "the pitcher's stretch");
    CHECK(parked_event(&t.ticks[900], false) && !sc_repeat_is_held(&t.ticks[900].ride.repeat) && t.ticks[900].car.speed > 0, "let go, on from the spot");
    int ticks[8], values[8];
    int n = ticks_with(&t, SC_EVENT_TURNAROUND, ticks, values, direction_of, 8);
    int turns[2] = {1083, 1451}, dirs[2] = {-1, 1};
    CHECK(same(ticks, n, turns, 2) && same(values, n, dirs, 2), "the pitcher's stretch repeated");
    CHECK(parked_at(&t.ticks[1500].ride.repeat, spots->pitcher) && sc_car_equal(&t.ticks[1500].car, &t.ticks[1799].car), "held again");
    const sc_repeat_snapshot *r1800 = &t.ticks[1800].ride.repeat;
    CHECK(r1800->state == SC_REPEAT_OFF && r1800->parked && !sc_repeat_is_held(r1800), "normal play keeps static mode but holds nothing");
    n = ticks_with(&t, SC_EVENT_LAP, ticks, values, lap_of, 8);
    int laps[1] = {2025}, lap_values[1] = {1};
    CHECK(same(ticks, n, laps, 1) && same(values, n, lap_values, 1), "normal play: on round the ring, the set-downs counting no lap");
    CHECK(t.ticks[t.count - 1].ride.repeat.parked_ever, "static mode used");
    trace_free(&t);
}

void rules_repeat(void) {
    the_pitchers_stretch_repeats();
    the_cannons_stretch_repeats();
    the_toggle_switched_off_turns_the_kart_forward_again();
    the_toggle_is_an_input();
    the_whaley_section_repeats();
    the_static_mode_holds_the_kart();
}

// MARK: BalkTests

static const char *release_case_name(int how) {
    static const char *names[3] = {"thrown", "dropped", "held"};
    return how >= 0 && how < 3 ? names[how] : "?";
}

static void append(char *story, size_t size, const char *line) {
    strncat(story, line, size - strlen(story) - 1);
    strncat(story, "|", size - strlen(story) - 1);
}

static void the_balk_story_tells_its_story(void) {
    sc_stadium_parameters p = balk_parameters();
    trace t = pitcher_run(&p, SC_PITCH_PLATE, SC_SCRIPT_BALK_TICKS);
    char story[2048] = "";
    for (int i = 3100; i < t.count; i++) {
        const sc_snapshot *s = &t.ticks[i];
        for (int k = 0; k < s->ride.event_count; k++) {
            const sc_ride_event *e = &s->ride.events[k];
            char line[160] = "";
            switch (e->kind) {
                case SC_EVENT_BEEP:
                    snprintf(line, sizeof line, "beep %d%s", e->figure, e->flag ? " in garden" : "");
                    break;
                case SC_EVENT_BUBBLE:
                    snprintf(line, sizeof line, "bubble %d", e->id);
                    break;
                case SC_EVENT_GRABBED:
                    snprintf(line, sizeof line, "grabbed %d", e->id);
                    break;
                case SC_EVENT_RELEASED:
                    snprintf(line, sizeof line, "released %d", e->id);
                    break;
                case SC_EVENT_CAPTURED:
                    snprintf(line, sizeof line, "captured %d", e->id);
                    break;
                case SC_EVENT_CREW:
                    snprintf(line, sizeof line, "Jumbotron %s", sc_crew_subject_name(e->value));
                    break;
                case SC_EVENT_THROWN:
                    snprintf(line, sizeof line, "thrown %s", release_case_name(e->how));
                    break;
                case SC_EVENT_FIELDED:
                    snprintf(line, sizeof line, "%s %d: %s", sc_catcher_name(e->who), e->by, sc_outcome_headline(e->outcome));
                    break;
                case SC_EVENT_BALK:
                    snprintf(line, sizeof line, "BALK %s %d until %d", sc_outcome_headline(e->outcome), e->points, e->until);
                    break;
                case SC_EVENT_NEW_BALL: {
                    char runners[64] = "[";
                    for (int r = 0; r < e->runner_count; r++) {
                        char name[24];
                        snprintf(name, sizeof name, "%s\"%s\"", r ? ", " : "", sc_base_name(e->runners[r]));
                        strncat(runners, name, sizeof runners - strlen(runners) - 1);
                    }
                    snprintf(line, sizeof line, "new ball %s]", runners);
                    break;
                }
                case SC_EVENT_RESULT:
                    snprintf(line, sizeof line, "%s", sc_shot_headline(e->value));
                    break;
                case SC_EVENT_LAP:
                    snprintf(line, sizeof line, "lap %d", e->value);
                    break;
                default:
                    continue;
            }
            append(story, sizeof story, line);
        }
    }
    const char *want =
        "beep 20 in garden|bubble 1|grabbed 1|captured 1|Jumbotron the ball|released 1|thrown thrown|at the plate 1: ILLEGAL PITCH|"
        "BALK ILLEGAL PITCH 100 until 3609|Jumbotron the pitcher|new ball [\"first\", \"second\"]|lap 1|HOT DOG MISSED|Jumbotron free|";
    CHECK(strcmp(story, want) == 0, "the balk story: %s", story);
    const sc_pitcher_snapshot *p3200 = &t.ticks[3200].ride.pitcher, *p3470 = &t.ticks[3470].ride.pitcher;
    CHECK(p3200->runner_count == 2 && p3200->runners[0] == SC_BASE_FIRST && p3200->runners[1] == SC_BASE_THIRD && p3470->runner_count == 2
              && p3470->runners[0] == SC_BASE_FIRST && p3470->runners[1] == SC_BASE_SECOND,
          "the runners");
#define BALL(t_) t.ticks[t_].ride.pitcher.ball.state
    CHECK(BALL(3200) == SC_BALL_TOSSING && BALL(3260) == SC_BALL_CAPTURED && BALL(3290) == SC_BALL_FLYING && BALL(3330) == SC_BALL_SETTLED
              && BALL(3350) == SC_BALL_DEAD && BALL(3470) == SC_BALL_TOSSING,
          "the ball's states");
#undef BALL
#define PZ(t_) t.ticks[t_].ride.pitcher
    CHECK(!PZ(3136).in_view && PZ(3137).in_view && PZ(3416).in_view && !PZ(3417).in_view, "the pitcher on the picture");
    CHECK(PZ(3136).fade == 0 && PZ(3140).fade > F(0.3) && PZ(3189).fade < SC_ONE && PZ(3190).fade == SC_ONE && PZ(3300).fade == SC_ONE
              && PZ(3430).fade < F(0.3) && PZ(3469).fade > 0 && PZ(3470).fade == 0,
          "the Bullpen Cart's fade");
#define ZOOM(t_) t.ticks[t_].ride.zoom
    CHECK(ZOOM(3136) == SC_ONE && ZOOM(3137) < SC_ONE && ZOOM(3200) < F(0.85) && ZOOM(3200) > F(0.83) && ZOOM(3416) < F(0.85) && ZOOM(3470) == SC_ONE,
          "the view's zoom");
#undef ZOOM
    bool cannon = true;
    for (int i = 0; i < t.count; i++) {
        if (t.ticks[i].ride.pitcher.fade == 0) {
            cannon = cannon && sc_abs(t.ticks[i].ride.zoom - SC_ONE) <= p.ride.view.zoom_snap;
        }
    }
    CHECK(cannon, "the cannon's zoom with him off");
    CHECK(PZ(3248).crew == SC_CREW_FREE && PZ(3249).crew == SC_CREW_BALL && PZ(3330).crew == SC_CREW_BALL && PZ(3338).crew == SC_CREW_BALL
              && PZ(3339).crew == SC_CREW_PITCHER && PZ(3608).crew == SC_CREW_PITCHER && PZ(3609).crew == SC_CREW_FREE,
          "the crew's subjects");
#undef PZ
    const sc_ride_snapshot *s3339 = &t.ticks[3339].ride;
    CHECK(s3339->pitcher.attention_from == 3339 && s3339->pitcher.attention_until == 3609 && sc_pitcher_cameras_on_him(&s3339->pitcher, 3437),
          "every camera on the pitcher");
    const sc_throw_status *status = &s3339->last_throw;
    CHECK(s3339->has_last_throw && status->outcome == SC_OUTCOME_ILLEGAL_PITCH && status->points == 100 && status->who == SC_CATCHER_AT_PLATE
              && status->by == 1 && status->call == 3339 && status->released == 3265 && status->captured == 3249 && s3339->last_throw_tick == 3339,
          "the last throw's status");
    int results = 0;
    sc_alarm_result last_result = {0};
    for (int i = 0; i < t.count; i++) {
        if (has_event(&t.ticks[i], SC_EVENT_RESULT) && t.ticks[i].ride.has_last_result) {
            results++;
            last_result = t.ticks[i].ride.last_result;
        }
    }
    CHECK(results == 4 && last_result.result == SC_SHOT_MISSED_REQUEST && last_result.beep == 3137 && last_result.end_tick == 3497, "the decisions");
    const sc_ride_tally *ty = &t.ticks[t.count - 1].ride.tally;
    CHECK(ty->balks == 1 && ty->balk_points == 100 && ty->points == 100 && ty->wrong == 3 && ty->bounces == 0, "the tally");
    CHECK(t.ticks[t.count - 1].ride.pitcher.engaged, "the pitcher engaged");
    trace_free(&t);
}

static void the_balk_variants_keep_their_baseball_calls(void) {
    sc_stadium_parameters p = balk_parameters();
    struct {
        int kind;
        const char *line;
    } want[SC_BALK_VARIANT_COUNT] = {
        {SC_PITCH_BASE, "at a base: UNOCCUPIED BASE, 150"},
        {SC_PITCH_PICKOFF, "at a base: PICKOFF, 0"},
        {SC_PITCH_WILD, "nobody: NO BALL ON THE RUBBER, 50"},
        {SC_PITCH_DROP, "the pitcher: DROPPED BALL, 50"},
        {SC_PITCH_HOLD, "the pitcher: NO BALL ON THE RUBBER, 50"},
        {SC_PITCH_OWN, "the pitcher: HIS OWN, 0"},
        {SC_PITCH_CANCEL, "the pitcher: DROPPED BALL, 50"},
    };
    for (int v = 0; v < SC_BALK_VARIANT_COUNT; v++) {
        int kind = sc_balk_variants[v].kind;
        const char *name = sc_pitcher_kind_name(kind);
        trace t = pitcher_run(&p, kind, 4300);
        const char *who = "", *outcome = "";
        int points = 0;
        bool found = false, decided = false;
        for (int i = 0; i < t.count; i++) {
            const sc_snapshot *s = &t.ticks[i];
            for (int k = 0; k < s->ride.event_count; k++) {
                const sc_ride_event *e = &s->ride.events[k];
                if (e->kind == SC_EVENT_FIELDED && !found) {
                    who = sc_catcher_name(e->who);
                    outcome = sc_outcome_headline(e->outcome);
                    found = true;
                }
                if (e->kind == SC_EVENT_BALK) {
                    points += e->points;
                }
            }
            if (!decided && s->ride.has_last_result && s->ride.last_result.beep == 3137) {
                decided = true;
                CHECK(s->ride.last_result.result == SC_SHOT_MISSED_REQUEST && s->ride.last_result.shot == -1, "the %s variant's first decision", name);
            }
        }
        char line[128];
        snprintf(line, sizeof line, "%s: %s, %d", who, outcome, points);
        const char *expected = NULL;
        for (int k = 0; k < SC_BALK_VARIANT_COUNT; k++) {
            if (want[k].kind == kind) {
                expected = want[k].line;
            }
        }
        CHECK(decided, "the %s variant decides the first doll", name);
        CHECK(expected && strcmp(line, expected) == 0, "the %s variant: %s", name, line);
        CHECK(t.ticks[t.count - 1].ride.tally.served == 0, "the %s variant never serves a hot dog", name);
        expect_thought_decisions(&t, name);
        trace_free(&t);
    }
}

static void baseball_coverage_cannot_postpone_the_fan_reel(void) {
    sc_stadium_parameters p = balk_parameters();
    trace t = pitcher_run(&p, SC_PITCH_PLATE, SC_SCRIPT_BALK_TICKS);
    sc_incident first = t.ticks[3137].ride.incident;
    CHECK(t.ticks[3137].ride.has_incident && first.start == 3437 && first.end == 3497 && first.symbol == SC_SYMBOL_HOT_DOG, "the reel");
    bool kept = true, fan = true, spinning = true, undecided = true;
    for (int tick = 3249; tick < 3497; tick++) {
        const sc_snapshot *s = &t.ticks[tick];
        const sc_incident *inc = &s->ride.incident;
        kept = kept && s->ride.has_incident && inc->start == first.start && inc->end == first.end && sc_incident_is_live(inc);
        fan = fan && sc_shows_fan(s->ride.pitcher.crew, sc_incident_on_jumbotron(inc, tick), s->ride.jumbo.has_zoom);
        sc_thought_frame f;
        spinning = spinning && sc_incident_thought(inc, tick, &f) && f.spinning == (tick < first.start);
        undecided = undecided && !has_event(s, SC_EVENT_RESULT);
    }
    CHECK(kept && fan && spinning && undecided, "capture, flight and the call overlap the reel and its response window");
    sc_thought_frame f;
    CHECK(t.ticks[3437].ride.pitcher.crew == SC_CREW_PITCHER && sc_incident_thought(&t.ticks[3437].ride.incident, 3437, &f)
              && f.symbol == SC_SYMBOL_HOT_DOG,
          "the hot dog shown with every camera on the pitcher");
    CHECK(t.ticks[3497].ride.last_result.result == SC_SHOT_MISSED_REQUEST && t.ticks[3497].ride.tally.points == 100
              && t.ticks[3497].ride.tally.served == 0,
          "missed on time");
    CHECK(sc_incident_on_jumbotron(&t.ticks[3526].ride.incident, 3526) && !sc_incident_on_jumbotron(&t.ticks[3527].ride.incident, 3527),
          "the result held on the Jumbotron");
    trace_free(&t);
}

static sc_fixed ground_distance(sc_vec3 eye, const sc_car *car) {
    sc_fixed dx = eye.x - car->x, dz = eye.z - car->z;
    return sc_sqrt(sc_mul(dx, dx) + sc_mul(dz, dz));
}

static void the_view_is_the_cannons_and_the_crew_follows_the_ball(void) {
    sc_stadium_parameters p = balk_parameters();
    int kinds[1 + SC_BALK_VARIANT_COUNT];
    kinds[0] = SC_BALK_STORY_KIND;
    for (int v = 0; v < SC_BALK_VARIANT_COUNT; v++) {
        kinds[1 + v] = sc_balk_variants[v].kind;
    }
    struct {
        int kind;
        int count;
        int cuts[4][2];
    } want[8] = {
        {SC_PITCH_PLATE, 3, {{3249, 1}, {3339, 2}, {3609, 0}}},
        {SC_PITCH_BASE, 3, {{3249, 1}, {3357, 2}, {3627, 0}}},
        {SC_PITCH_PICKOFF, 2, {{3249, 1}, {3417, 0}}},
        {SC_PITCH_WILD, 2, {{3249, 1}, {3632, 2}}},
        {SC_PITCH_DROP, 3, {{3249, 1}, {3287, 2}, {3467, 0}}},
        {SC_PITCH_HOLD, 2, {{3249, 1}, {3454, 2}}},
        {SC_PITCH_OWN, 2, {{3249, 1}, {3355, 0}}},
        {SC_PITCH_CANCEL, 3, {{3249, 1}, {3287, 2}, {3467, 0}}},
    };
    for (int k = 0; k < 1 + SC_BALK_VARIANT_COUNT; k++) {
        const char *label = sc_pitcher_kind_name(kinds[k]);
        trace t = pitcher_run(&p, kinds[k], SC_SCRIPT_BALK_TICKS);
        char wrong[160] = "";
        int cuts[8][2], cut_count = 0;
#define WRONG(...)                                      \
    do {                                                \
        if (!wrong[0]) {                                \
            snprintf(wrong, sizeof wrong, __VA_ARGS__); \
        }                                               \
    } while (0)
        for (int i = 0; i < t.count; i++) {
            const sc_snapshot *s = &t.ticks[i];
            const sc_pitcher_snapshot *pz = &s->ride.pitcher;
            sc_fixed zoom = s->ride.zoom;
            if (pz->fade == 0 && sc_abs(zoom - SC_ONE) > p.ride.view.zoom_snap) {
                WRONG("the view zoomed with the fade gone at %d", s->tick);
            }
            if (zoom > SC_ONE) {
                WRONG("the view zoomed out at %d", s->tick);
            }
            if (pz->fade == SC_ONE && zoom > F(0.9) && s->tick > 3200) {
                WRONG("the view not in with the fade full at %d", s->tick);
            }
            if (pz->fade == SC_ONE && !pz->in_view) {
                WRONG("the Bullpen Cart faded with him off the picture at %d", s->tick);
            }
            if (pz->fade == 0 && pz->in_view && s->tick > 3140) {
                WRONG("the Bullpen Cart not faded with him on the picture at %d", s->tick);
            }
            if (s->tick % 100 == 0) {
                sc_turret_camera plain = sc_turret_camera_make(s->car.x, s->car.z, &p, SC_ONE, 0, NULL);
                sc_turret_camera now = sc_turret_camera_make(s->car.x, s->car.z, &p, zoom, pz->fade, NULL);
                bool same_eye = now.eye.x == plain.eye.x && now.eye.y == plain.eye.y && now.eye.z == plain.eye.z;
                if (pz->fade == 0 && !same_eye) {
                    WRONG("the eye off the cannon's spot at %d", s->tick);
                }
                if (pz->fade > 0 && ground_distance(now.eye, &s->car) >= ground_distance(plain.eye, &s->car)) {
                    WRONG("the eye not nearer the turret with the fade up at %d", s->tick);
                }
                if (now.yaw != plain.yaw) {
                    WRONG("the view turned at %d", s->tick);
                }
            }
            bool on_him = sc_pitcher_cameras_on_him(pz, s->tick);
            bool away = pz->ball.state == SC_BALL_CAPTURED || pz->ball.state == SC_BALL_FLYING || pz->ball.state == SC_BALL_SETTLED;
            bool after = s->ride.has_last_throw && !sc_outcome_is_balk(s->ride.last_throw.outcome)
                         && s->tick < s->ride.last_throw_tick + p.ride.pitcher.crew_after_call;
            int crew = on_him ? SC_CREW_PITCHER : (away || after ? SC_CREW_BALL : SC_CREW_FREE);
            if (pz->crew != crew) {
                WRONG("the crew on %s, not %s, at %d", sc_crew_subject_name(pz->crew), sc_crew_subject_name(crew), s->tick);
            }
            for (int e = 0; e < s->ride.event_count; e++) {
                if (s->ride.events[e].kind == SC_EVENT_CREW && cut_count < 8) {
                    cuts[cut_count][0] = s->tick;
                    cuts[cut_count][1] = s->ride.events[e].value;
                    cut_count++;
                }
            }
        }
#undef WRONG
        CHECK(!wrong[0], "%s: %s", label, wrong);
        for (int w = 0; w < 8; w++) {
            if (want[w].kind == kinds[k]) {
                CHECK(cut_count == want[w].count && memcmp(cuts, want[w].cuts, sizeof(int) * 2 * (size_t)cut_count) == 0, "%s: the crew's cuts", label);
            }
        }
        trace_free(&t);
    }
}

static void the_bullpen_cart_fades_and_the_view_zooms_in(void) {
    sc_stadium_parameters p = balk_parameters();
    const sc_view_parameters *v = &p.ride.view;
    const sc_pitcher_parameters *pp = &p.ride.pitcher;
    sc_fixed w = p.picture.width, h = p.picture.height;
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, &p);
    int first_in = -1, last_in = -1, in_count = 0, full_at = -1, gone_at = -1;
    sc_fixed last = 0, closest = SC_ONE;
    char wrong[160] = "";
#define WRONG(...)                                      \
    do {                                                \
        if (!wrong[0]) {                                \
            snprintf(wrong, sizeof wrong, __VA_ARGS__); \
        }                                               \
    } while (0)
    sc_input none = sc_input_none();
    for (int i = 0; i < 3700; i++) {
        sc_snapshot s = sc_game_step(g, &none);
        const sc_pitcher_snapshot *pz = &s.ride.pitcher;
        if (pz->in_view) {
            if (first_in < 0) {
                first_in = s.tick;
            }
            last_in = s.tick;
            in_count++;
        }
        if (pz->in_view && pz->fade < last) {
            WRONG("the fade falling with him on the picture at %d", s.tick);
        }
        if (!pz->in_view && pz->fade > last) {
            WRONG("the fade rising with him off the picture at %d", s.tick);
        }
        if (pz->fade == SC_ONE && full_at < 0) {
            full_at = s.tick;
        }
        if (full_at >= 0 && !pz->in_view && pz->fade == 0 && gone_at < 0) {
            gone_at = s.tick;
        }
        if (pz->fade == 0 && sc_abs(s.ride.zoom - SC_ONE) > v->zoom_snap) {
            WRONG("the view zoomed with the fade gone at %d", s.tick);
        }
        closest = sc_min(closest, s.ride.zoom);
        if (pz->fade == SC_ONE) {
            sc_turret_camera cam = sc_game_camera(g);
            sc_fixed jx, jy, jd;
            if (!sc_turret_project(&cam, p.jumbotron, &jx, &jy, &jd)) {
                WRONG("the Jumbotron behind the eye at %d", s.tick);
                continue;
            }
            if (jx < sc_mul(w, v->zoom_margin_x) - F(0.5) || jy < sc_mul(h, v->zoom_margin_y) - F(0.5)) {
                WRONG("the Jumbotron out of its margin at %d", s.tick);
            }
            for (int f = 0; f < g->figure_count; f++) {
                if (!sc_game_is_in_garden(g, f)) {
                    continue;
                }
                sc_fixed qx, qy, qd;
                if (!sc_turret_project(&cam, sc_figure_head(&g->figures[f]), &qx, &qy, &qd)) {
                    WRONG("a garden seat behind the eye at %d", s.tick);
                    continue;
                }
                if (qx < 0 || qx > w || qy < 0 || qy > h) {
                    WRONG("garden seat %d off the picture at %d", f, s.tick);
                }
            }
            if (sc_abs(ground_distance(cam.eye, &s.car) - pp->on_him_behind) > F(0.05) || cam.eye.y != pp->on_him_up) {
                WRONG("the eye off the gunner's shoulder at %d", s.tick);
            }
            if (!s.ride.bullpen_cart.has_pipe[0] || !s.ride.bullpen_cart.has_pipe[1]) {
                WRONG("a pipe behind the eye at %d", s.tick);
            }
        }
        last = pz->fade;
    }
#undef WRONG
    CHECK(!wrong[0], "%s", wrong);
    CHECK(first_in == 3137 && last_in == 3416 && in_count == 3416 - 3137 + 1, "on the picture without a break");
    CHECK(full_at == 3190 && gone_at == 3470, "full at %d, gone at %d", full_at, gone_at);
    CHECK(closest > F(0.83) && closest < F(0.85), "in 1.19 times at the most: %f", 1 / sc_fixed_to_double(closest));
    sc_turret_camera base = sc_game_base_camera(g), cam = sc_game_camera(g);
    CHECK(!g->in_view && g->fade == 0 && !sc_game_pitcher_in_view(g, &base), "off the picture at the end");
    CHECK(base.eye.y == v->up && cam.eye.x == base.eye.x && cam.eye.y == base.eye.y && cam.eye.z == base.eye.z, "the cannon's eye with the fade gone");
    sc_game_free(g);
    free(g);
}

static void the_captured_ball_rides_in_the_bubble(void) {
    sc_stadium_parameters p = balk_parameters(), base = stadium();
    sc_input *inputs = sc_script_pitcher_inputs(SC_PITCH_HOLD, &base, SC_SCRIPT_BALK_TICKS);
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, &p);
    bool captured = false, riding = true;
    int captured_tick = -1, captured_bubble = -1, throw_captured = -2;
    sc_vec3 captured_pos = {0, 0, 0};
    for (int i = 0; i < 3300; i++) {
        sc_snapshot s = sc_game_step(g, &inputs[i]);
        if (has_event(&s, SC_EVENT_CAPTURED)) {
            captured = true;
            captured_tick = s.tick;
            captured_bubble = s.ride.pitcher.ball.bubble;
            captured_pos = s.ride.pitcher.ball.pos;
            throw_captured = s.ride.pitcher.has_throw ? s.ride.pitcher.throw_in_play.captured : -1;
        }
        if (captured && s.tick > captured_tick && s.ride.pitcher.ball.state == SC_BALL_CAPTURED) {
            const sc_bubble *b = NULL;
            for (int k = 0; k < s.ride.bubble_count; k++) {
                if (s.ride.bubbles[k].id == s.ride.pitcher.ball.bubble) {
                    b = &s.ride.bubbles[k];
                }
            }
            sc_turret_camera cam = sc_game_camera(g);
            sc_picture_point q;
            riding = riding && b && sc_turret_point(&cam, s.ride.pitcher.ball.pos, &q) && b->x == q.x && b->y == q.y && b->is_being_moved && b->is_frozen;
        }
    }
    CHECK(riding, "the bubble's middle on the ball, held");
    CHECK(captured_tick == 3249 && captured_bubble == 1 && throw_captured == 3249, "captured at %d", captured_tick);
    sc_vec3 d = sc_v3(g->ball.pos.x - captured_pos.x, g->ball.pos.y - captured_pos.y, g->ball.pos.z - captured_pos.z);
    CHECK(sc_v3_length(d) < F(3.0), "the ball near where it was captured");
    sc_game_free(g);
    free(g);
    sc_inputs_free(inputs, SC_SCRIPT_BALK_TICKS);
}

static void the_ball_kept_too_long_is_called(void) {
    sc_stadium_parameters p = balk_parameters();
    trace t = pitcher_run(&p, SC_PITCH_HOLD, SC_SCRIPT_BALK_TICKS);
    int thrown = first_with(&t, SC_EVENT_THROWN, 0);
    CHECK(thrown == 3249 + p.ride.pitcher.hold_limit, "thrown at %d", thrown);
    if (thrown >= 0) {
        const sc_ride_event *e = find_event(&t.ticks[thrown], SC_EVENT_THROWN);
        CHECK(e->how == SC_RELEASE_HELD, "held too long");
        bool released = false;
        for (int k = 0; k < t.ticks[thrown].ride.event_count; k++) {
            released = released || (t.ticks[thrown].ride.events[k].kind == SC_EVENT_RELEASED && t.ticks[thrown].ride.events[k].id == 1);
        }
        CHECK(released, "the bubble let go of");
    }
    int called = first_with(&t, SC_EVENT_BALK, 0);
    CHECK(called >= 0, "a balk");
    if (called >= 0) {
        const sc_ride_event *e = find_event(&t.ticks[called], SC_EVENT_BALK);
        CHECK(e->outcome == SC_OUTCOME_NO_BALL && e->points == 50, "no ball on the rubber");
        CHECK(t.ticks[called].ride.pitcher.attention_until - called == p.ride.pitcher.hold[SC_OUTCOME_NO_BALL], "the cameras' hold");
    }
    trace_free(&t);
}

// The Swift control below retains its fourth request. New raylib sessions skip that slot entirely.
static void the_dolls_reach_across_the_field_while_the_pitcher_is_in_view(void) {
    sc_stadium_parameters p = balk_parameters();
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, &p);
    int ticks[8], figures[8], n = 0;
    bool in_view[8];
    sc_fixed depth[8];
    sc_input none = sc_input_none();
    for (int i = 0; i < 3700; i++) {
        sc_snapshot s = sc_game_step(g, &none);
        for (int k = 0; k < s.ride.event_count; k++) {
            const sc_ride_event *e = &s.ride.events[k];
            if (e->kind != SC_EVENT_BEEP || n >= 8) {
                continue;
            }
            sc_turret_camera cam = sc_game_camera(g);
            sc_fixed hx, hy, hd;
            bool on = sc_turret_project(&cam, sc_figure_head(&g->figures[e->figure]), &hx, &hy, &hd);
            CHECK(on, "the fan's head in front of the eye");
            ticks[n] = s.tick, figures[n] = e->figure, in_view[n] = s.ride.pitcher.in_view, depth[n] = hd;
            n++;
        }
    }
    int want_ticks[4] = {636, 1571, 2406, 3137}, want_figures[4] = {85, 26, 26, 20};
    CHECK(same(ticks, n, want_ticks, 4) && same(figures, n, want_figures, 4), "the dolls");
    if (n == 4) {
        CHECK(in_view[3], "the fourth doll goes off as the pitcher comes into view");
        CHECK(!in_view[0] && !in_view[1] && !in_view[2], "the others with the pitcher out of view");
        CHECK(p.ride.alarm.max_depth < depth[3] && depth[3] <= p.ride.pitcher.doll_reach, "the fourth fan needs the expanded reach");
        CHECK(depth[0] <= p.ride.alarm.max_depth && depth[1] <= p.ride.alarm.max_depth && depth[2] <= p.ride.alarm.max_depth,
              "the other fans use the ordinary reach");
    }
    sc_game_free(g);
    free(g);
}

static void the_throws_are_judged_as_the_rules_read(void) {
    int balks[8], n = 0;
    for (int o = 0; o <= SC_OUTCOME_HIS_OWN; o++) {
        if (sc_outcome_is_balk(o)) {
            balks[n++] = o;
        }
    }
    int want[4] = {0, 1, 2, 3};
    CHECK(same(balks, n, want, 4), "the four balks are the first four outcomes");
}

static void the_cannon_stays_quiet_through_the_balk_zone(void) {
    for (int wide = 0; wide <= 1; wide++) {
        sc_stadium_parameters p = balk_parameters();
        p.ride.alarm.quiet_in_pitcher_view = true;
        p.ride.alarm.protect_balk = true;
        p.crowd.hot_dog_percent = SC_HOT_DOG_PERCENT;
        if (wide) {
            p.picture = (sc_picture_parameters){F(844), F(390)};
        }
        sc_game g;
        sc_game_init(&g, &p);
        sc_input in = sc_input_none();
        bool live = false, cancelled = false, left = false, resumed = false, silent = true;
        int entries = 0;
        bool quiet = false;
        for (int t = 0; t < 7800; t++) {
            in.done = g.has_interlude && sc_interlude_is_browsing(&g.interlude);
            sc_snapshot s = sc_game_step(&g, &in);
            const sc_ride_snapshot *r = &s.ride;
            sc_turret_camera ride = sc_turret_camera_make(s.car.x, s.car.z, &p, r->zoom, r->pitcher.fade, NULL);
            bool zone = r->pitcher.in_view || sc_game_pitcher_in_view(&g, &ride) || (s.car.progress >= F(282) && s.car.progress <= F(310));
            if (zone && !quiet) {
                entries++;
                cancelled |= live;
            }
            left |= quiet && !zone && t > 3000;
            resumed |= left && !zone && has_event(&s, SC_EVENT_BEEP);
            live = r->has_incident && sc_incident_is_live(&r->incident);
            quiet = zone;
            silent &= r->cannon_quiet == zone;
            if (zone) {
                silent &= !r->lit && !r->has_incident && !r->has_last_result && !r->interlude.has_on && g.thought_count == 0 &&
                          !has_event(&s, SC_EVENT_BEEP) && !has_event(&s, SC_EVENT_LOCKED) && !has_event(&s, SC_EVENT_FIRED) &&
                          !has_event(&s, SC_EVENT_RESULT);
            }
        }
        CHECK(silent && entries >= 2, "no fan activity on repeated passes through the balk zone (wide %d)", wide);
        CHECK(!wide || cancelled, "a spinning request cancels on entering the wider pitcher view");
        CHECK(resumed, "fresh requests resume after leaving the zone (wide %d)", wide);
        sc_game_free(&g);
    }
}

void rules_balk(void) {
    the_throws_are_judged_as_the_rules_read();
    the_balk_story_tells_its_story();
    the_balk_variants_keep_their_baseball_calls();
    baseball_coverage_cannot_postpone_the_fan_reel();
    the_view_is_the_cannons_and_the_crew_follows_the_ball();
    the_bullpen_cart_fades_and_the_view_zooms_in();
    the_captured_ball_rides_in_the_bubble();
    the_ball_kept_too_long_is_called();
    the_dolls_reach_across_the_field_while_the_pitcher_is_in_view();
    the_cannon_stays_quiet_through_the_balk_zone();
}
