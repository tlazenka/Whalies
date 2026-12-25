// stadium: the Swift StadiumCLI in C. Generates a deterministic scenario or replays a saved app/CLI recording and
// prints the same usage, errors, status lines, events, tally and replay digest, byte for byte.

#include "stadium/stadium.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli.h"

#define MAXIMUM_SEED (INT64_MAX - 1000000)

static void print_usage(void) {
    printf(
        "Usage: stadium [--hand KIND | --pitcher KIND | --repeat N] [options]\n"
        "       stadium --replay FILE [--every N]\n"
        "\n"
        "Generate a deterministic Stadium scenario, or replay a saved app/CLI recording.\n"
        "  --hand KIND     ride, right, wrong, early, cancel, none (default: ride)\n"
        "  --pitcher KIND  plate, base, pickoff, wild, drop, hold, self, cancel\n"
        "  --repeat N      0 normal, 1 cannon, 2 Whaley, 3 pitcher, 4 interlude\n"
        "  --static        Park the cart; requires --repeat 1 through 4\n"
        "  --ticks N       Nonnegative scenario length in 60 Hz ticks\n"
        "                  Defaults: %d ride, %d other hands,\n"
        "                  %d pitcher, 6000 repeat\n"
        "  --seed N        Signed 64-bit seed, at most %lld\n"
        "  --every N       Positive interval for status lines (default: 600 ticks)\n"
        "  --record FILE   Write the generated input recording\n"
        "  --replay FILE   Read a recording; cannot combine with scenario options or --record\n"
        "  --help, -h      Show this help without running a scenario\n"
        "\n"
        "Events, the final tally and a replay digest are printed. --every only limits\n"
        "status lines. Native Whaley outcomes require --replay with an app recording;\n"
        "--whaley does not run a headless copy of the native game.\n",
        SC_SCRIPT_RIDE_TICKS, SC_SCRIPT_VARIANT_TICKS, SC_SCRIPT_BALK_TICKS, (long long)MAXIMUM_SEED);
}

static void unknown(const char *name) {
    if (strcmp(name, "--whaley") == 0) {
        cli_fail(2, "Use --replay with a Stadium recording to replay observed Whaley outcomes.");
    }
    cli_fail(2, "Unknown argument '%s'. Use --help for usage.", name);
}

static cli_options options;

/// integer(name): absent is false; text that is not an Int fails.
static bool integer(const char *name, int64_t *out) {
    const char *text = cli_get(&options, name);
    if (!text) {
        return false;
    }
    if (!cli_int(text, out)) {
        cli_fail(2, "%s requires an integer, got '%s'.", name, text);
    }
    return true;
}

/// TextFormat.fmt and its unsigned form u().
static const char *f(double v, int places, char *out) {
    sc_text_fmt(v, places, out, 48);
    return out;
}

static const char *u(double v, int places, char *out) {
    sc_text_fmt(v, places, out, 48);
    if (out[0] == '+') {
        memmove(out, out + 1, strlen(out));
    }
    return out;
}

static double d(sc_fixed v) { return sc_fixed_to_double(v); }

static void point(sc_fixed x, sc_fixed y, char *out, size_t size) {
    char a[48], b[48];
    snprintf(out, size, "(%s, %s)", f(d(x), 1, a), f(d(y), 1, b));
}

static const char *wheel_names[4] = {"rear left", "rear right", "front left", "front right"};

static void describe(const sc_ride_event *e, char *out, size_t size) {
    char a[48], b[48], c[128];
    switch (e->kind) {
        case SC_EVENT_BUBBLE:
            point(e->x, e->y, c, sizeof c);
            snprintf(out, size, "bubble %d out of the %s exhaust pipe, to %s", e->id, e->pipe == 0 ? "left" : "right", c);
            break;
        case SC_EVENT_GRABBED:
            snprintf(out, size, "bubble %d taken", e->id);
            break;
        case SC_EVENT_RELEASED:
            snprintf(out, size, "bubble %d let go", e->id);
            break;
        case SC_EVENT_POPPED:
            snprintf(out, size, "bubble %d popped", e->id);
            break;
        case SC_EVENT_HOP:
            snprintf(out, size, "the %s wheel bounces off bubble %d%s", wheel_names[e->wheel & 3], e->bubble, e->flag ? ", on the beat" : "");
            break;
        case SC_EVENT_BEEP:
            snprintf(out, size, "the thought reel starts for fan %d%s", e->figure, e->flag ? ", in the garden section" : "");
            break;
        case SC_EVENT_LOCKED:
            snprintf(out, size, "bubble %d locks on the fan", e->id);
            break;
        case SC_EVENT_UNLOCKED:
            snprintf(out, size, "the lock let go, nothing fired");
            break;
        case SC_EVENT_FIRED:
            if (e->figure >= 0) {
                snprintf(out, size, "the %s on fan %d's %s, %s m off", sc_item_name(e->item), e->figure, e->part == 0 ? "head" : "torso",
                         u(d(e->distance), 1, a));
            } else {
                snprintf(out, size, "the %s on nobody", sc_item_name(e->item));
            }
            break;
        case SC_EVENT_RESULT:
            snprintf(out, size, "%s", sc_shot_headline(e->value));
            break;
        case SC_EVENT_LAP:
            snprintf(out, size, "lap %d", e->value);
            break;
        case SC_EVENT_CAPTURED:
            snprintf(out, size, "the pitcher's ball captured in bubble %d", e->id);
            break;
        case SC_EVENT_THROWN:
            switch (e->how) {
                case SC_RELEASE_THROWN:
                    snprintf(out, size, "the ball thrown, %s m/s heading %s degrees", u(d(e->speed), 1, a), u(d(e->way) * 360, 0, b));
                    break;
                case SC_RELEASE_DROPPED:
                    snprintf(out, size, "the ball dropped");
                    break;
                default:
                    snprintf(out, size, "the ball kept too long, dropped");
                    break;
            }
            break;
        case SC_EVENT_FIELDED:
            switch (e->who) {
                case SC_CATCHER_AT_PLATE:
                case SC_CATCHER_AT_BASE:
                case SC_CATCHER_OUTFIELD:
                    snprintf(out, size, "caught by the %s: %s", sc_fielders()[e->by].name, sc_outcome_headline(e->outcome));
                    break;
                case SC_CATCHER_FAN:
                    snprintf(out, size, "caught by fan %d: %s", e->by, sc_outcome_headline(e->outcome));
                    break;
                case SC_CATCHER_PITCHER:
                    snprintf(out, size, "the pitcher has it: %s", sc_outcome_headline(e->outcome));
                    break;
                default:
                    snprintf(out, size, "settled, nobody near: %s", sc_outcome_headline(e->outcome));
                    break;
            }
            break;
        case SC_EVENT_BALK:
            snprintf(out, size, "BALK, %s, %d points, every camera on the pitcher until t=%d", sc_outcome_headline(e->outcome), e->points, e->until);
            break;
        case SC_EVENT_NEW_BALL: {
            size_t n = (size_t)snprintf(out, size, "a new ball, runners on ");
            for (int r = 0; r < e->runner_count && n < size; r++) {
                n += (size_t)snprintf(out + n, size - n, "%s%s", r ? ", " : "", sc_base_name(e->runners[r]));
            }
            break;
        }
        case SC_EVENT_REPEAT:
            snprintf(out, size, "the debug toggle set to %d (%s)", e->value, sc_repeat_state_name(e->value));
            break;
        case SC_EVENT_TURNAROUND:
            snprintf(out, size, "the kart turns around, now driving %s", e->value > 0 ? "forward" : "back");
            break;
        case SC_EVENT_CREW:
            if (e->value == SC_CREW_FREE) {
                snprintf(out, size, "the Jumbotron back to its program");
            } else {
                snprintf(out, size, "the Jumbotron on %s", sc_crew_subject_name(e->value));
            }
            break;
        case SC_EVENT_PARKED:
            snprintf(out, size, "the debug toggle's static mode %s", e->flag ? "on" : "off");
            break;
        case SC_EVENT_ZOOM:
            if (e->flag) {
                snprintf(out, size, "the camera zooms in on the Jumbotron, bubble %d carried in", e->bubble);
            } else {
                snprintf(out, size, "the camera zooms back out");
            }
            break;
        case SC_EVENT_INTERLUDE:
            if (e->flag) {
                snprintf(out, size, "interlude %d begins, the ride paused, the camera turning to fan %d and his phone", e->number, e->fan);
            } else {
                snprintf(out, size, "interlude %d over, the ride on", e->number);
            }
            break;
        default:
            snprintf(out, size, "event %d", (int)e->kind);
            break;
    }
}

static void describe_whaley(const sc_whaley_event *e, char *out, size_t size) {
    switch (e->kind) {
        case SC_WHALEY_BUBBLE_CONTACT:
            snprintf(out, size, "bubble %d: %s, %d uses left%s", e->id, e->bounced ? "bounce" : "contact", e->remaining_uses, e->popped ? ", popped" : "");
            break;
        case SC_WHALEY_COIN:
            snprintf(out, size, "coin taken");
            break;
        case SC_WHALEY_DIED:
            snprintf(out, size, "Whaley dies");
            break;
        default:
            snprintf(out, size, "level completed");
            break;
    }
}

/// Appends to a growing line.
static void add(char *line, size_t size, const char *format, ...) {
    size_t n = strlen(line);
    if (n >= size) {
        return;
    }
    va_list args;
    va_start(args, format);
    vsnprintf(line + n, size - n, format, args);
    va_end(args);
}

static void status_line(const sc_snapshot *s, const sc_stadium_parameters *p, char *line, size_t size) {
    const sc_car *c = &s->car;
    const sc_ride_snapshot *r = &s->ride;
    char clock[32], a[48], b[48], e[48], t[48];
    sc_text_clock(s->tick, clock, sizeof clock);
    snprintf(line, size, "t=%d %s kart (%s, %s) %s m/s, lap %d, %d bubbles, %s bpm, %d points", s->tick, clock, f(d(c->x), 1, a), f(d(c->z), 1, b),
             u(d(c->speed), 1, e), r->lap + 1, r->bubble_count, u(d(r->tempo), 0, t), r->tally.points);
    if (r->zoom != SC_ONE) {
        if (r->zoom > SC_ONE) {
            add(line, size, ", zoomed out %s", u(d(r->zoom), 2, a));
        } else {
            add(line, size, ", zoomed in %s", u(1 / d(r->zoom), 2, a));
        }
    }
    if (r->has_incident && sc_incident_is_live(&r->incident)) {
        const sc_incident *inc = &r->incident;
        if (s->tick < inc->start) {
            add(line, size, ", fan %d reel spinning%s", inc->figure, sc_incident_is_locked(inc) ? ", locked on" : "");
        } else {
            add(line, size, ", fan %d thinking of %s%s", inc->figure, sc_symbol_label(inc->symbol), sc_incident_is_locked(inc) ? ", locked on" : "");
        }
    }
    const sc_pitcher_snapshot *pz = &r->pitcher;
    if (pz->in_view || pz->fade > 0) {
        add(line, size, ", the pitcher %s", pz->in_view ? "on the picture" : "leaving");
        add(line, size, ", the Bullpen Cart faded %.2f, the view in %.2f", d(pz->fade), 1 / d(r->zoom));
    }
    if (pz->ball.state != SC_BALL_TOSSING) {
        add(line, size, ", the ball %s", sc_ball_state_case_name(pz->ball.state));
    }
    if (pz->crew != SC_CREW_FREE) {
        add(line, size, ", the Jumbotron on %s", sc_crew_subject_name(pz->crew));
    }
    if (sc_pitcher_cameras_on_him(pz, s->tick)) {
        add(line, size, ", every camera on the pitcher");
    }
    if (r->repeat.state == SC_REPEAT_INTERLUDE) {
        add(line, size, ", the interlude's level");
    } else if (r->repeat.state != SC_REPEAT_OFF) {
        add(line, size, ", the %s's stretch repeated, driving %s", sc_repeat_state_name(r->repeat.state), r->repeat.direction > 0 ? "forward" : "back");
    }
    if (r->interlude.has_on) {
        const sc_interlude *i = &r->interlude.on;
        switch (i->phase) {
            case SC_INTERLUDE_TURNING_IN:
                add(line, size, ", the camera turning to fan %d", i->fan);
                break;
            case SC_INTERLUDE_BROWSING:
                add(line, size, ", fan %d on his phone, waiting for Done", i->fan);
                break;
            case SC_INTERLUDE_CATCH_WATCHED:
                add(line, size, ", the hot dog fired at fan %d", i->fan);
                break;
            default:
                add(line, size, ", the camera turning back");
                break;
        }
    } else if (r->interlude.pending) {
        add(line, size, ", the interlude due, waiting for the ride to be quiet");
    }
    if (r->jumbo.has_zoom) {
        const sc_jumbo_zoom *j = &r->jumbo.zoom;
        add(line, size, "%s",
            j->out ? ", the camera on its way back from the Jumbotron"
                   : (sc_jumbo_zoom_is_in(j, p->ride.whaley.zoom_ticks) ? ", the camera on the Jumbotron" : ", the camera on its way to the Jumbotron"));
    }
    if (r->whaley.shown) {
        const sc_whaley_observation *g = &r->whaley.observation;
        add(line, size, ", Gray Whale 2010 on the Jumbotron: level %d, Whaley at (%s, %s)%s, %d stadium bubbles over the screen", g->number,
            u(d(g->x), 0, a), u(d(g->y), 0, b), g->dead ? ", dead" : "", r->whaley.over_count);
    }
}

int main(int argc, char **argv) {
    cli_name("stadium");
    if (cli_wants_help(argc, argv)) {
        print_usage();
        return 0;
    }
    static const char *const values[] = {"--hand", "--pitcher", "--repeat", "--ticks", "--seed", "--every", "--record", "--replay", NULL};
    static const char *const flags[] = {"--static", NULL};
    cli_parse(argc, argv, values, flags, unknown, &options);

    int64_t ticks = -1, every = 600, seed = 0, repeat_value = 0;
    bool has_ticks = integer("--ticks", &ticks);
    if (has_ticks && ticks < 0) {
        cli_fail(2, "--ticks must be nonnegative.");
    }
    integer("--every", &every);
    if (every <= 0) {
        cli_fail(2, "--every must be positive.");
    }
    const char *seed_text = cli_get(&options, "--seed");
    bool has_seed = seed_text != NULL;
    if (has_seed && !cli_int(seed_text, &seed)) {
        cli_fail(2, "--seed requires a signed 64-bit integer.");
    }
    if (has_seed && seed > MAXIMUM_SEED) {
        cli_fail(2, "--seed must be at most %lld to leave room for the pitcher seed.", (long long)MAXIMUM_SEED);
    }
    const char *hand_text = cli_get(&options, "--hand");
    int hand = hand_text ? sc_hand_kind_parse(hand_text) : -1;
    if (hand_text && hand < 0) {
        cli_fail(2, "--hand must be one of: ride, right, wrong, early, cancel, none.");
    }
    const char *pitcher_text = cli_get(&options, "--pitcher");
    int pitcher = pitcher_text ? sc_pitcher_kind_parse(pitcher_text) : -1;
    if (pitcher_text && pitcher < 0) {
        cli_fail(2, "--pitcher must be one of: plate, base, pickoff, wild, drop, hold, self, cancel.");
    }
    bool has_repeat = integer("--repeat", &repeat_value);
    if (has_repeat && (repeat_value < 0 || repeat_value > 4)) {
        cli_fail(2, "--repeat must be in 0...4. Use --help for the sections.");
    }
    const char *replay_path = cli_get(&options, "--replay"), *record_path = cli_get(&options, "--record");
    int modes = (hand_text != NULL) + (pitcher_text != NULL) + has_repeat + (replay_path != NULL);
    if (modes > 1) {
        cli_fail(2, "Choose only one of --hand, --pitcher, --repeat or --replay.");
    }
    bool parked = cli_get(&options, "--static") != NULL;
    if (parked && (!has_repeat || repeat_value == SC_REPEAT_OFF)) {
        cli_fail(2, "--static requires --repeat 1 through 4.");
    }
    if (replay_path) {
        if (record_path) {
            cli_fail(2, "--record and --replay cannot be combined.");
        }
        if (has_ticks || has_seed) {
            cli_fail(2, "--ticks and --seed apply only to generated scenarios, not --replay.");
        }
    }
    if (has_ticks && ticks > 100000000) {
        cli_fail(2, "--ticks must be at most 100000000 in this build.");
    }

    sc_recording recording;
    memset(&recording, 0, sizeof recording);
    sc_stadium_parameters stadium;
    sc_stadium_parameters_default(&stadium);
    recording.version = sc_recording_version(&stadium);
    if (replay_path) {
        char message[512];
        cli_read_error read_error;
        sc_json *j = cli_read_json(replay_path, &read_error, message, sizeof message);
        if (!j) {
            if (read_error == CLI_READ_JSON) {
                cli_fail(2, "Cannot replay this Stadium recording: %s", message);
            }
            cli_fail(2, "Cannot read this Stadium recording: %s", message);
        }
        char error[512];
        if (!sc_recording_decode(j, &recording, error, sizeof error)) {
            if (strstr(error, "different gameplay rules")) {
                cli_fail(2, "Cannot replay this Stadium recording: %s", error);
            }
            cli_fail(2, "Cannot read this Stadium recording: %s", cli_decoding_description(error));
        }
        sc_json_free(j);
        if (recording.parameters.seed > MAXIMUM_SEED) {
            cli_fail(2, "The recording's seed exceeds %lld.", (long long)MAXIMUM_SEED);
        }
    } else if (has_repeat) {
        sc_script_balk_parameters(&stadium, &recording.parameters);
        if (has_seed) {
            recording.parameters.seed = seed;
        }
        int n = has_ticks ? (int)ticks : 6000;
        sc_repeat_run run = {"stadium", 1, {0}, {(int)repeat_value}, parked ? 1 : 0, {0}, {true}, n};
        recording.inputs = sc_script_repeat_inputs(&run, NULL, 0, n);
        recording.count = n;
    } else if (pitcher_text) {
        sc_script_balk_parameters(&stadium, &recording.parameters);
        if (has_seed) {
            recording.parameters.seed = seed;
        }
        int n = has_ticks ? (int)ticks : SC_SCRIPT_BALK_TICKS;
        recording.inputs = sc_script_pitcher_inputs(pitcher, &recording.parameters, n);
        recording.count = n;
    } else {
        int kind = hand >= 0 ? hand : SC_HAND_RIDE;
        recording.parameters = stadium;
        const sc_script_variant *v = sc_script_variant_for(kind);
        if (v) {
            sc_script_variant_parameters(v, &stadium, &recording.parameters);
        }
        if (has_seed) {
            recording.parameters.seed = seed;
        }
        recording.inputs = sc_script_inputs(kind, &recording.parameters, has_ticks ? (int)ticks : -1, &recording.count);
    }
    if (!recording.inputs && recording.count > 0) {
        cli_fail(1, "Not enough memory for %d ticks.", recording.count);
    }

    if (record_path) {
        char error[512];
        if (!sc_recording_write(record_path, &recording, error, sizeof error)) {
            cli_write_description(record_path, error, sizeof error);
            cli_fail(1, "Cannot write the recording to '%s': %s", record_path, error);
        }
        printf("recorded %d ticks to %s\n", recording.count, record_path);
    }

    const sc_stadium_parameters *p = &recording.parameters;
    char a[48], b[48];
    printf("the Bullpen Cart: %d ticks, seed %lld, picture %s by %s, %s Stadium\n", recording.count, (long long)p->seed, u(d(p->picture.width), 0, a),
           u(d(p->picture.height), 0, b), p->sponsor);
    sc_game *game = malloc(sizeof(sc_game));
    if (!game) {
        cli_fail(1, "Not enough memory.");
    }
    sc_game_init(game, p);
    sc_digest digest = SC_DIGEST_INIT;
    sc_ride_tally tally;
    memset(&tally, 0, sizeof tally);
    static char line[4096];
    for (int i = 0; i < recording.count; i++) {
        sc_snapshot s = sc_game_step(game, &recording.inputs[i]);
        sc_game_digest_mix(&digest, &s);
        tally = s.ride.tally;
        if (s.tick % every == 0) {
            status_line(&s, p, line, sizeof line);
            puts(line);
        }
        for (int k = 0; k < s.ride.event_count; k++) {
            describe(&s.ride.events[k], line, sizeof line);
            printf("  t=%d %s\n", s.tick, line);
        }
        for (int k = 0; k < s.ride.whaley.event_count; k++) {
            describe_whaley(&s.ride.whaley.events[k], line, sizeof line);
            printf("  t=%d the Jumbotron's game: %s\n", s.tick, line);
        }
        for (int k = 0; k < s.ride.event_count; k++) {
            if (s.ride.events[k].kind != SC_EVENT_RESULT || !s.ride.has_last_result) {
                continue;
            }
            const sc_alarm_result *q = &s.ride.last_result;
            char fired[96];
            if (q->shot >= 0) {
                snprintf(fired, sizeof fired, ", the %s at t=%d", sc_item_name(q->item), q->shot);
            } else {
                snprintf(fired, sizeof fired, ", nothing fired");
            }
            printf("result at t=%d: %s: fan %d%s, %s, beeped at t=%d%s\n", q->end_tick, sc_shot_headline(q->result), q->figure, q->garden ? " (garden)" : "",
                   sc_symbol_label(q->symbol), q->beep, fired);
        }
    }
    snprintf(line, sizeof line, "tally: laps %d, fan thoughts %d (%d in the garden section), hot dogs served %d, correct holds %d", tally.laps,
             tally.alarms, tally.garden, tally.served, tally.held_fire);
    if (tally.too_soon > 0) {
        add(line, sizeof line, ", early shots %d", tally.too_soon);
    }
    add(line, sizeof line, ", wrong calls %d; bounces %d, on the beat %d, points %d, best streak %d", tally.wrong, tally.bounces, tally.on_beat,
        tally.points, tally.best_streak);
    if (tally.balks > 0) {
        add(line, sizeof line, "; balks %d, %d points", tally.balks, tally.balk_points);
    }
    if (tally.coins > 0 || tally.goals > 0) {
        add(line, sizeof line, "; the Jumbotron's game: coins %d, goals %d", tally.coins, tally.goals);
    }
    puts(line);
    char hex[17];
    sc_digest_hex(&digest, hex);
    printf("digest %s\n", hex);
    sc_game_free(game);
    free(game);
    sc_recording_free(&recording);
    return 0;
}
