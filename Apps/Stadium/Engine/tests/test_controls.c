// ControlTests: the eleven version 6 control recordings, each rebuilt from the scripts, replayed and compared with
// the events, tally and replay digest pinned in Fixtures/controls.json (measured on Xcode 27.1, macOS arm64).

#include <stdlib.h>
#include <string.h>

#include "check.h"

#define F(v) sc_fixed_from_double(v)

static const char *names[11] = {"ride", "hand-right", "hand-wrong", "hand-early", "hand-cancel", "hand-none",
                                "fielding", "pitcher-hold", "interlude-static", "phone-return", "native"};

static sc_whaley_observation native_observation(int sequence) {
    sc_whaley_observation o = sc_whaley_observation_default();
    o.ready = true;
    o.number = 1;
    o.game_time = (double)sequence * 0.25;
    o.x = F(100.0);
    o.y = F(200.0);
    o.width = F(32.0);
    o.height = F(32.0);
    o.layer.x = F(-30.0);
    o.layer.y = F(-120.0);
    return o;
}

static void add_frame(sc_input *in, const char *session, int sequence, const sc_whaley_event *events, int event_count) {
    in->frames = realloc(in->frames, sizeof(sc_jumbotron_frame) * (size_t)(in->frame_count + 1));
    sc_jumbotron_frame *f = &in->frames[in->frame_count++];
    memset(f, 0, sizeof(*f));
    f->session_id = malloc(strlen(session) + 1);
    strcpy(f->session_id, session);
    f->sequence = sequence;
    f->observation = native_observation(sequence);
    f->event_count = event_count;
    if (event_count > 0) {
        f->events = malloc(sizeof(sc_whaley_event) * (size_t)event_count);
        memcpy(f->events, events, sizeof(sc_whaley_event) * (size_t)event_count);
    }
}

/// Parked on the Whaley stretch: plain observations every tenth tick, one contact and coin, a duplicate batch, a frame
/// from another host, a goal, the bubble's native pop and a stale contact after it (ControlScenarios.nativeInputs).
static sc_input *native_inputs(int *count) {
    const char *session = "control-native";
    sc_whaley_event contact = {SC_WHALEY_BUBBLE_CONTACT, 1, 1, false, true};
    sc_whaley_event pop = {SC_WHALEY_BUBBLE_CONTACT, 1, 0, true, true};
    sc_whaley_event stale = {SC_WHALEY_BUBBLE_CONTACT, 1, 2, true, true};
    sc_whaley_event coin = {SC_WHALEY_COIN, 0, 0, false, false}, goal = {SC_WHALEY_GOAL, 0, 0, false, false};
    *count = 360;
    sc_input *inputs = calloc(360, sizeof(sc_input));
    for (int t = 0; t < 360; t++) {
        inputs[t] = sc_input_none();
    }
    inputs[0].repeat = SC_REPEAT_WHALEY;
    inputs[0].parked = 1;
    inputs[61] = sc_input_finger(SC_TOUCH_BEGAN, F(330.0), F(200.0));
    inputs[62] = sc_input_finger(SC_TOUCH_ENDED, F(330.0), F(200.0));
    int sequence = 0, previous = -1;
    sc_whaley_event previous_events[2];
    int previous_count = 0;
    for (int t = 0; t < 360; t++) {
        sc_whaley_event batch[2];
        int n = -1;
        if (t == 121) {
            batch[0] = contact, batch[1] = coin, n = 2;
        } else if (t == 241) {
            batch[0] = goal, n = 1;
        } else if (t == 301) {
            batch[0] = pop, n = 1;
        } else if (t == 302) {
            batch[0] = stale, batch[1] = coin, n = 2;
        }
        if (t == 122 && previous >= 0) {
            add_frame(&inputs[t], session, previous, previous_events, previous_count);
        }
        if ((t % 10 == 0 && t > 0) || n >= 0) {
            sequence += 1;
            int events = n > 0 ? n : 0;
            add_frame(&inputs[t], session, sequence, batch, events);
            previous = sequence;
            previous_count = events;
            memcpy(previous_events, batch, sizeof(sc_whaley_event) * (size_t)events);
        }
        if (t == 181) {
            add_frame(&inputs[t], "another-host", 999, &coin, 1);
        }
    }
    return inputs;
}

/// Rebuilds a control from the accepted scripts (ControlScenarios.scripted).
static bool scripted(const char *name, sc_recording *out) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    out->version = SC_RECORDING_VERSION_SWIFT;
    if (strcmp(name, "ride") == 0) {
        out->parameters = p;
        out->inputs = sc_script_inputs(SC_HAND_RIDE, &p, -1, &out->count);
    } else if (strcmp(name, "fielding") == 0 || strcmp(name, "pitcher-hold") == 0) {
        sc_script_balk_parameters(&p, &out->parameters);
        int kind = strcmp(name, "fielding") == 0 ? SC_BALK_STORY_KIND : SC_PITCH_HOLD;
        out->count = SC_SCRIPT_BALK_TICKS;
        out->inputs = sc_script_pitcher_inputs(kind, &out->parameters, SC_SCRIPT_BALK_TICKS);
    } else if (strcmp(name, "interlude-static") == 0) {
        sc_script_balk_parameters(&p, &out->parameters);
        sc_repeat_run run = {"interlude-static", 1, {0}, {SC_REPEAT_INTERLUDE}, 1, {0}, {true}, 600};
        out->count = 600;
        out->inputs = sc_script_repeat_inputs(&run, NULL, 0, 600);
    } else if (strcmp(name, "phone-return") == 0) {
        out->parameters = p;
        int done = 4415;
        out->count = 4700;
        out->inputs = sc_script_repeat_inputs(NULL, &done, 1, 4700);
    } else if (strcmp(name, "native") == 0) {
        out->parameters = p;
        out->inputs = native_inputs(&out->count);
    } else {
        const sc_script_variant *v = NULL;
        for (int i = 0; i < SC_SCRIPT_VARIANT_COUNT; i++) {
            char label[32];
            snprintf(label, sizeof label, "hand-%s", sc_hand_kind_name(sc_script_variants[i].kind));
            if (strcmp(label, name) == 0) {
                v = &sc_script_variants[i];
            }
        }
        if (!v) {
            return false;
        }
        sc_script_variant_parameters(v, &p, &out->parameters);
        out->inputs = sc_script_inputs(v->kind, &out->parameters, -1, &out->count);
    }
    return true;
}

typedef struct summary {
    int ticks, events;
    char event_digest[17], digest[17];
    int tally[15];
} summary;

/// ControlSummary: ordered native events are folded into the event digest.
static void replay(const sc_recording *r, summary *out, char running[17], int native_ticks[8], int *native_count, sc_snapshot *last_snapshot,
                   bool *popped_301, bool *popped_302, bool *quiet) {
    sc_game *g = malloc(sizeof(sc_game));
    sc_game_init(g, &r->parameters);
    sc_digest events = SC_DIGEST_INIT, digest = SC_DIGEST_INIT;
    memset(out, 0, sizeof(*out));
    *native_count = 0;
    *popped_301 = *popped_302 = false;
    *quiet = true;
    sc_ride_tally t = {0};
    for (int i = 0; i < r->count; i++) {
        sc_snapshot s = sc_game_step(g, &r->inputs[i]);
        sc_game_digest_mix(&digest, &s);
        for (int k = 0; k < s.ride.event_count; k++) {
            out->events++;
            sc_digest_mix(&events, s.tick);
            int64_t code[8];
            int n = sc_ride_event_code(&s.ride.events[k], code);
            for (int c = 0; c < n; c++) {
                sc_digest_mix(&events, code[c]);
            }
            if (s.ride.events[k].kind == SC_EVENT_POPPED && s.ride.events[k].id == 1) {
                *popped_301 = *popped_301 || s.tick == 301;
                *popped_302 = *popped_302 || s.tick == 302;
            }
        }
        for (int k = 0; k < s.ride.whaley.event_count; k++) {
            out->events++;
            sc_digest_mix(&events, s.tick);
            sc_digest_mix(&events, 100);
            int64_t ints[5];
            int n = sc_whaley_event_integers(&s.ride.whaley.events[k], ints);
            for (int c = 0; c < n; c++) {
                sc_digest_mix(&events, ints[c]);
            }
            if (*native_count < 8) {
                native_ticks[(*native_count)++] = s.tick;
            }
        }
        *quiet = *quiet && !s.ride.has_incident && !s.ride.interlude.has_on;
        t = s.ride.tally;
        *last_snapshot = s;
    }
    out->ticks = r->count;
    sc_digest_hex(&events, out->event_digest);
    sc_digest_hex(&digest, out->digest);
    sc_digest_hex(&g->digest, running);
    int tally[15] = {t.laps, t.alarms, t.served, t.too_soon, t.wrong, t.held_fire, t.garden, t.bounces, t.on_beat, t.points, t.best_streak,
                     t.balks, t.balk_points, t.coins, t.goals};
    memcpy(out->tally, tally, sizeof tally);
    // The last snapshot's pointers refer to the game's storage; copy what the caller reads before freeing it.
    last_snapshot->ride.events = NULL;
    last_snapshot->ride.bubbles = NULL;
    last_snapshot->crowd = NULL;
    last_snapshot->ride.whaley.events = NULL;
    last_snapshot->ride.whaley.over = NULL;
    sc_game_free(g);
    free(g);
}

void test_controls(void) {
    sc_json *pins = load_fixture("StadiumGameTests/Fixtures/controls.json");
    CHECK(strcmp(sc_json_get(pins, "baseline")->string, "e240de2b5b0bf5b1382dc289675dbba8c4e1c791") == 0, "the pins' baseline");
    const sc_json *controls = sc_json_get(pins, "controls");
    char error[512];
    for (int i = 0; i < 11; i++) {
        const char *name = names[i];
        char path[1024];
        snprintf(path, sizeof path, "%s/StadiumGameTests/Fixtures/Controls/%s.json", fixtures_root, name);
        sc_recording file;
        if (!sc_recording_read(path, &file, error, sizeof error)) {
            CHECK(false, "%s: %s", name, error);
            continue;
        }
        CHECK(file.version == 6, "%s is a version 6 recording", name);
        sc_recording script = {0};
        CHECK(scripted(name, &script), "%s has a script", name);
        CHECK(sc_stadium_parameters_equal(&file.parameters, &script.parameters), "%s keeps the scripted parameters", name);
        bool same = file.count == script.count;
        for (int k = 0; same && k < file.count; k++) {
            same = sc_input_equal(&file.inputs[k], &script.inputs[k]);
        }
        CHECK(same, "%s keeps the scripted inputs (%d and %d)", name, file.count, script.count);

        summary s;
        char running[17];
        int native_ticks[8], native_count;
        sc_snapshot last;
        bool popped_301, popped_302, quiet;
        replay(&file, &s, running, native_ticks, &native_count, &last, &popped_301, &popped_302, &quiet);
        CHECK(strcmp(running, s.digest) == 0, "%s: the running digest is the replay's", name);
        const sc_json *pin = sc_json_get(controls, name);
        CHECK(pin != NULL, "%s is pinned", name);
        if (pin) {
            const sc_json *tally = sc_json_get(pin, "tally");
            bool tally_ok = tally->count == 15;
            for (int k = 0; tally_ok && k < 15; k++) {
                tally_ok = fixture_int(tally, k) == s.tally[k];
            }
            CHECK(sc_json_get(pin, "ticks")->integer == s.ticks && sc_json_get(pin, "events")->integer == s.events, "%s: %d ticks, %d events", name,
                  s.ticks, s.events);
            CHECK(strcmp(sc_json_get(pin, "eventDigest")->string, s.event_digest) == 0, "%s: event digest %s, pinned %s", name, s.event_digest,
                  sc_json_get(pin, "eventDigest")->string);
            CHECK(tally_ok, "%s: the tally", name);
            CHECK(strcmp(sc_json_get(pin, "digest")->string, s.digest) == 0, "%s: replay digest %s, pinned %s", name, s.digest,
                  sc_json_get(pin, "digest")->string);
        }
        printf("CONTROL-PIN %s ticks %d events %d eventDigest %s digest %s\n", name, s.ticks, s.events, s.event_digest, s.digest);

        // A JSON round trip keeps the recording and its replay.
        sc_json *encoded = sc_recording_encode(&file);
        char *text = sc_json_write(encoded);
        sc_json *parsed = sc_json_parse(text, strlen(text), error, sizeof error);
        sc_recording again;
        bool decoded = parsed && sc_recording_decode(parsed, &again, error, sizeof error);
        CHECK(decoded && sc_recording_equal(&again, &file), "%s survives a JSON round trip", name);
        if (decoded) {
            summary s2;
            char running2[17];
            int nt[8], nc;
            sc_snapshot l2;
            bool a, b, c;
            replay(&again, &s2, running2, nt, &nc, &l2, &a, &b, &c);
            CHECK(strcmp(s2.digest, s.digest) == 0, "%s replays the same after a round trip", name);
            sc_recording_free(&again);
        }
        sc_json_free(parsed);
        sc_json_free(encoded);
        free(text);

        if (strcmp(name, "ride") == 0) {
            const int *t = s.tally;
            CHECK(s.ticks == 2400 && t[1] == 3 && t[7] == 7 && t[8] == 4 && t[2] == 1 && t[4] == 1 && t[10] == 3 && t[9] == 70,
                  "the default ride keeps chapter one's assertions");
        }
        if (strcmp(name, "native") == 0) {
            int want[5] = {121, 121, 241, 301, 302};
            CHECK(native_count == 5 && memcmp(native_ticks, want, sizeof want) == 0, "the native control consumes each observation once");
            CHECK(s.tally[13] == 2 && s.tally[14] == 1, "two coins and a goal");
            CHECK(popped_301 && !popped_302, "the native pop at 301, nothing at 302");
            CHECK(last.ride.whaley.observation.game_time == 39 * 0.25, "the last accepted frame is the 39th");
            CHECK(quiet, "no fan or phone visit in the stretch");
        }
        sc_recording_free(&script);
        sc_recording_free(&file);
    }
    sc_json_free(pins);

    // Other recording versions are refused without migration.
    char path[1024];
    snprintf(path, sizeof path, "%s/StadiumGameTests/Fixtures/Controls/ride.json", fixtures_root);
    sc_json *ride = sc_json_read_file(path, error, sizeof error);
    int versions[4] = {1, 5, 7, -1};
    for (int i = 0; ride && i < 4; i++) {
        for (int k = 0; k < ride->count; k++) {
            if (strcmp(ride->keys[k], "version") == 0) {
                sc_json_free(ride->items[k]);
                ride->items[k] = versions[i] >= 0 ? sc_json_int(versions[i]) : sc_json_null();
            }
        }
        if (versions[i] < 0) {
            for (int k = 0; k < ride->count; k++) {
                if (strcmp(ride->keys[k], "version") == 0) {
                    ride->keys[k][0] = '_';
                }
            }
        }
        sc_recording r;
        CHECK(!sc_recording_decode(ride, &r, error, sizeof error), "version %d is refused", versions[i]);
    }
    sc_json_free(ride);
}
