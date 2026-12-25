// whalekart: the Swift WhaleKartCLI in C. Runs the deterministic kart and rope demo, or replays recorded inputs, and
// prints the same usage, errors, ASCII frames, trace, summary, events and replay digest, byte for byte.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli.h"
#include "stadium/stadium.h"

static void print_usage(void) {
    printf(
        "Usage: whalekart [--model a|b] [--ticks N] [--record FILE] [output options]\n"
        "       whalekart --replay FILE [--model a|b] [output options]\n"
        "\n"
        "Run the deterministic kart/rope demo, or replay recorded inputs.\n"
        "  --model a|b    a: rules-chain rope; b: position-based dynamics (default: b)\n"
        "                 With --replay, explicitly overrides the recorded model\n"
        "  --ticks N      Demo prefix length, 0...%d (default: %d)\n"
        "  --record FILE  Write the generated input recording\n"
        "  --replay FILE  Read a recording; cannot combine with --ticks or --record\n"
        "  --ascii        Print status lines and ASCII frames\n"
        "  --every N      Positive ASCII frame interval (default: 60); requires --ascii\n"
        "  --trace        Print every tick's raw fixed-point CSV trace\n"
        "  --help, -h     Show this help without running the demo\n"
        "\n"
        "ASCII and trace output may be combined. A summary, events and replay digest\n"
        "are printed for every run.\n",
        SC_DEMO_TICKS, SC_DEMO_TICKS);
}

static void unknown(const char *name) { cli_fail(2, "Unknown argument '%s'. Use --help for usage.", name); }

static cli_options options;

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

int main(int argc, char **argv) {
    cli_name("whalekart");
    if (cli_wants_help(argc, argv)) {
        print_usage();
        return 0;
    }
    static const char *const values[] = {"--model", "--ticks", "--every", "--record", "--replay", NULL};
    static const char *const flags[] = {"--ascii", "--trace", NULL};
    cli_parse(argc, argv, values, flags, unknown, &options);

    const char *model_text = cli_get(&options, "--model");
    const char *model_name = model_text ? model_text : "b";
    sc_rope_model model;
    if (strcmp(model_name, "a") == 0) {
        model = SC_ROPE_RULES;
    } else if (strcmp(model_name, "b") == 0) {
        model = SC_ROPE_PBD;
    } else {
        cli_fail(2, "--model must be a or b.");
    }
    int64_t ticks = SC_DEMO_TICKS, every = 60;
    bool has_ticks = integer("--ticks", &ticks);
    if (ticks < 0 || ticks > SC_DEMO_TICKS) {
        cli_fail(2, "--ticks must be in 0...%d, the available demo length.", SC_DEMO_TICKS);
    }
    bool has_every = integer("--every", &every);
    if (every <= 0) {
        cli_fail(2, "--every must be positive.");
    }
    bool ascii = cli_get(&options, "--ascii") != NULL, trace = cli_get(&options, "--trace") != NULL;
    if (has_every && !ascii) {
        cli_fail(2, "--every requires --ascii.");
    }
    const char *replay_path = cli_get(&options, "--replay"), *record_path = cli_get(&options, "--record");
    if (replay_path) {
        if (record_path) {
            cli_fail(2, "--record and --replay cannot be combined.");
        }
        if (has_ticks) {
            cli_fail(2, "--ticks selects a generated demo prefix and cannot be combined with --replay.");
        }
    }

    sc_kart_recording recording;
    memset(&recording, 0, sizeof recording);
    if (replay_path) {
        char message[512];
        cli_read_error read_error;
        sc_json *j = cli_read_json(replay_path, &read_error, message, sizeof message);
        if (!j) {
            // Foundation describes every JSON decoding failure, invalid JSON included, by its error domain.
            cli_fail(2, "Cannot read this kart recording: %s",
                     read_error == CLI_READ_JSON ? "The data couldn\u2019t be read because it isn\u2019t in the correct format." : message);
        }
        char error[512];
        if (!sc_kart_recording_decode(j, &recording, error, sizeof error)) {
            cli_fail(2, "Cannot read this kart recording: %s", cli_decoding_description(error));
        }
        sc_json_free(j);
        if (model_text) {
            recording.model = model;
        }
    } else {
        sc_demo_recording(&recording, model, NULL);
        if (ticks < recording.count) {
            recording.count = (int)ticks;
        }
    }

    if (record_path) {
        char error[512];
        if (!sc_kart_recording_write(record_path, &recording, error, sizeof error)) {
            cli_write_description(record_path, error, sizeof error);
            cli_fail(1, "Cannot write the recording to '%s': %s", record_path, error);
        }
        printf("recorded %d ticks of model %s to %s\n", recording.count, sc_rope_model_name(recording.model), record_path);
    }

    sc_world *world = malloc(sizeof(sc_world));
    if (!world) {
        cli_fail(1, "Not enough memory.");
    }
    sc_world_init(world, &recording.parameters, recording.model);
    int n = recording.count;
    sc_car *cars = cli_alloc((size_t)n, sizeof(sc_car));
    int *held = cli_alloc((size_t)n, sizeof(int));
    int *event_ticks = NULL, *event_cans = NULL, event_count = 0, event_capacity = 0;
    sc_digest digest = SC_DIGEST_INIT;
    char line[512];
    // The Swift command replays first and then prints the ASCII frames, then the trace; frames print as they come.
    for (int t = 0; t < n; t++) {
        sc_world_snapshot s = sc_world_step(world, &recording.inputs[t]);
        sc_kart_digest_mix(&digest, &s);
        cars[t] = s.car;
        held[t] = sc_world_snapshot_held(&s);
        for (int e = 0; e < s.report->event_count; e++) {
            if (event_count == event_capacity) {
                event_capacity = event_capacity ? event_capacity * 2 : 64;
                int *grown_ticks = realloc(event_ticks, sizeof(int) * (size_t)event_capacity);
                int *grown_cans = realloc(event_cans, sizeof(int) * (size_t)event_capacity);
                if (!grown_ticks || !grown_cans) {
                    cli_fail(1, "Not enough memory.");
                }
                event_ticks = grown_ticks;
                event_cans = grown_cans;
            }
            event_ticks[event_count] = s.tick;
            event_cans[event_count] = s.report->events[e];
            event_count++;
        }
        if (ascii && s.tick % every == 0) {
            sc_kart_text_status(&s, line, sizeof line);
            puts(line);
            char *frame = sc_kart_text_frame(&s, &world->track, 61, 25, 2.0);
            puts(frame);
            free(frame);
        }
    }
    if (trace) {
        puts("tick,x,z,heading,yawRate,speed,progress,offset,side,held");
        for (int t = 0; t < n; t++) {
            const sc_car *c = &cars[t];
            printf("%d,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%d\n", t, (long long)c->x, (long long)c->z, (long long)c->heading, (long long)c->yaw_rate,
                   (long long)c->speed, (long long)c->progress, (long long)c->offset, (long long)c->side, held[t]);
        }
    }

    double total = sc_fixed_to_double(sc_track_total(&world->track));
    sc_fixed worst = 0;
    bool any = false;
    int off_track = 0;
    double travelled = 0.0;
    for (int t = 0; t < n; t++) {
        if (t >= 180 && (!any || cars[t].offset > worst)) {
            worst = cars[t].offset;
            any = true;
        }
        off_track += cars[t].off_track;
        if (t > 0) {
            double step = sc_fixed_to_double(cars[t].progress) - sc_fixed_to_double(cars[t - 1].progress);
            if (step < -total / 2) {
                step += total;
            }
            travelled += step;
        }
    }
    char laps[48], furthest[48], hex[17];
    sc_text_fmt(travelled / total, 2, laps, sizeof laps);
    sc_text_fmt(sc_fixed_to_double(worst), 3, furthest, sizeof furthest);
    printf("model %s: %d ticks, %s laps, furthest from the line once under way %s m, off the road %d ticks, events %d\n", sc_rope_model_name(recording.model),
           n, laps, furthest, off_track, event_count);
    for (int e = 0; e < event_count; e++) {
        printf("  t=%d clink(can: %d)\n", event_ticks[e], event_cans[e]);
    }
    sc_digest_hex(&digest, hex);
    printf("digest %s\n", hex);
    free(held);
    free(event_ticks);
    free(event_cans);
    free(cars);
    free(world);
    sc_kart_recording_free(&recording);
    return 0;
}
