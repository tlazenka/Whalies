// The ride's sound (milestone 5d), against StadiumKit's own expectations.
//
// cues: StadiumAudio.cues (RevisionThreeDisplayTests.theNativeGamesPopsAreItsOwnAndEveryOtherPopIsTheRides under its
// name, and every event's cue), the groove's rate and slices, the packages' palettes
// (ViewTests.fieldKeepsTheBaselineCuesAndShapesPlaysItsOwnVoices under its name, and AudioPalette(skin:) written again),
// and the cues a session voices (RevisionThreeReleaseTests' "each tick's cues voiced once" and
// tenResetsLeaveNothingOfTheGamesBefore; ViewTests.aPackageChangesHowCuesSoundNeverHowManyPlay as it holds here).
// tones: every sound StadiumAudio synthesizes, in both packages' palettes, written again from the Swift's lines in its
// closures' own shape and compared sample by sample.
// mixer: the players as the app's AVAudioEngine runs them, the distance model and the panner, the frames rendered, and
// the front end's continuous music loop and the session's voices after a tick.
// soundtrack: the Swift they follow, by digest, value and literal (named so that no other suite's name holds it).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "swift_source.h"
#include "stadium/audio.h"
#include "stadium/cast.h"
#include "stadium/session.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

const sc_cast_package *test_cast_package(int which);

static sc_stadium_parameters stadium(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return p;
}

static void ticks(sc_session *s, int n) {
    for (int i = 0; i < n; i++) {
        sc_session_advance(s);
    }
}

/// The two packages' palettes, from their baked audio recipes (test_cast_package holds those to the packages').
static sc_audio_palette package_palette(int which) {
    const sc_cast_package *c = test_cast_package(which);
    return c ? sc_audio_palette_make(c->audio) : sc_audio_palette_baseline();
}

static sc_ride_event event(sc_ride_event_kind kind) {
    sc_ride_event e;
    memset(&e, 0, sizeof e);
    e.kind = kind;
    return e;
}

static int cues_of(const sc_ride_event *events, int count, const sc_whaley_event *native, int native_count, int out[16]) {
    return sc_audio_cues(events, count, native, native_count, out, 16);
}

// MARK: StadiumAudio.cues

/// RevisionThreeDisplayTests.theNativeGamesPopsAreItsOwnAndEveryOtherPopIsTheRides
static void the_native_games_pops_are_its_own_and_every_other_pop_is_the_rides(void) {
    sc_ride_event delivery = event(SC_EVENT_FIRED);
    delivery.item = SC_ITEM_HOT_DOG, delivery.figure = 3, delivery.part = 0, delivery.distance = sc_fixed_from_double(40.0);
    // Bubble 4 popped in the native game (its host plays that pop); bubble 7 popped on the ride.
    sc_ride_event events[3] = {event(SC_EVENT_POPPED), event(SC_EVENT_POPPED), delivery};
    events[0].id = 4, events[1].id = 7;
    sc_whaley_event native = {SC_WHALEY_BUBBLE_CONTACT, 4, 0, true, false};
    int out[16];
    int n = cues_of(events, 3, &native, 1, out);
    CHECK(n == 2 && out[0] == SC_CUE_POP && out[1] == SC_CUE_HOT_DOG, "a pop and a hot dog (%d cues)", n);
    // A native contact that leaves the bubble whole takes nothing from the ride's own pop.
    sc_whaley_event bounced = {SC_WHALEY_BUBBLE_CONTACT, 4, 1, false, true};
    n = cues_of(events, 1, &bounced, 1, out);
    CHECK(n == 1 && out[0] == SC_CUE_POP, "the ride's own pop");
    // One item cue for one delivery, whatever its arrivals.
    n = cues_of(&delivery, 1, NULL, 0, out);
    CHECK(n == 1 && out[0] == SC_CUE_HOT_DOG, "one hot dog");
    CHECK(cues_of(NULL, 0, &native, 1, out) == 0, "no events, no cues");
    // Only a bubble contact that popped is the native game's pop: its other events take nothing.
    sc_whaley_event others[3] = {{SC_WHALEY_COIN, 4, 0, true, false}, {SC_WHALEY_DIED, 4, 0, true, false}, {SC_WHALEY_GOAL, 4, 0, true, false}};
    n = cues_of(events, 1, others, 3, out);
    CHECK(n == 1 && out[0] == SC_CUE_POP, "a coin, a death and a goal are not pops");
}

/// Chapter 08's sound table, event by event.
static void every_event_has_its_cue(void) {
    static const struct {
        sc_ride_event_kind kind;
        int cue;
    } plain[] = {{SC_EVENT_BUBBLE, SC_CUE_BLOOP},   {SC_EVENT_GRABBED, SC_CUE_SWELL},   {SC_EVENT_RELEASED, -1},          {SC_EVENT_POPPED, SC_CUE_POP},
                 {SC_EVENT_BEEP, -1},               {SC_EVENT_LOCKED, SC_CUE_LOCK},     {SC_EVENT_UNLOCKED, -1},          {SC_EVENT_LAP, -1},
                 {SC_EVENT_CAPTURED, SC_CUE_LOCK},  {SC_EVENT_FIELDED, SC_CUE_BLOOP},   {SC_EVENT_BALK, SC_CUE_CHEER},    {SC_EVENT_NEW_BALL, -1},
                 {SC_EVENT_REPEAT, -1},             {SC_EVENT_TURNAROUND, -1},          {SC_EVENT_CREW, -1},              {SC_EVENT_PARKED, -1},
                 {SC_EVENT_ZOOM, -1},               {SC_EVENT_INTERLUDE, -1}};
    int out[16];
    for (size_t i = 0; i < sizeof plain / sizeof plain[0]; i++) {
        sc_ride_event e = event(plain[i].kind);
        int n = cues_of(&e, 1, NULL, 0, out);
        CHECK(plain[i].cue < 0 ? n == 0 : n == 1 && out[0] == plain[i].cue, "event %d: cue %d (%d cues)", plain[i].kind, plain[i].cue, n);
    }
    for (int beat = 0; beat < 2; beat++) {
        sc_ride_event hop = event(SC_EVENT_HOP);
        hop.flag = beat == 1;
        CHECK(cues_of(&hop, 1, NULL, 0, out) == 1 && out[0] == (beat ? SC_CUE_BOING_ON_BEAT : SC_CUE_BOING), "a hop %s the beat", beat ? "on" : "off");
    }
    static const int items[3] = {SC_CUE_HOT_DOG, SC_CUE_BUN, SC_CUE_MUSTARD};
    for (int item = 0; item < 3; item++) {
        sc_ride_event fired = event(SC_EVENT_FIRED);
        fired.item = item, fired.figure = -1;
        CHECK(cues_of(&fired, 1, NULL, 0, out) == 1 && out[0] == items[item], "a %s fired, at no one too", sc_item_name(item));
    }
    for (int result = SC_SHOT_SERVED; result <= SC_SHOT_HELD_FIRE; result++) {
        sc_ride_event r = event(SC_EVENT_RESULT);
        r.value = result;
        bool success = result == SC_SHOT_SERVED || result == SC_SHOT_HELD_FIRE;
        CHECK(cues_of(&r, 1, NULL, 0, out) == 1 && out[0] == (success ? SC_CUE_CHEER : SC_CUE_GROAN), "%s: %s", sc_shot_headline(result),
              success ? "a cheer" : "a groan");
    }
    for (int how = 0; how < 3; how++) {
        sc_ride_event thrown = event(SC_EVENT_THROWN);
        thrown.how = how;
        CHECK(cues_of(&thrown, 1, NULL, 0, out) == 1 && out[0] == (how == SC_RELEASE_THROWN ? SC_CUE_HOT_DOG : SC_CUE_POP), "a release %d", how);
    }
    // The tick's cues keep the events' order; a short list takes the first, and the count is every cue.
    sc_ride_event tick[5] = {event(SC_EVENT_BALK), event(SC_EVENT_RELEASED), event(SC_EVENT_BUBBLE), event(SC_EVENT_LOCKED), event(SC_EVENT_GRABBED)};
    int two[3] = {-1, -1, -1};
    int n = sc_audio_cues(tick, 5, NULL, 0, two, 2);
    CHECK(n == 4 && two[0] == SC_CUE_CHEER && two[1] == SC_CUE_BLOOP && two[2] == -1, "in order, four of them, two written (%d)", n);
    CHECK(sc_audio_cues(tick, 5, NULL, 0, NULL, 0) == 4, "counted without a list");
    CHECK(SC_CUES == 11 && strcmp(sc_cue_names[SC_CUE_BOING_ON_BEAT], "boingOnBeat") == 0 && strcmp(sc_cue_names[SC_CUE_GROAN], "groan") == 0,
          "StadiumAudio.Cue's eleven cases");
}

static void the_groove_follows_the_tempo(void) {
    CHECK(sc_groove_rate(90) == 1.0f && sc_groove_rate(45) == 0.5f && sc_groove_rate(180) == 2.0f, "the line's own tempo plays at 1");
    CHECK(sc_groove_rate(120) == (float)(120.0 / 90.0) && sc_groove_rate(72.5) == (float)(72.5 / 90.0), "Float of the Double rate");
    CHECK(sc_groove_rate(10) == 0.25f && sc_groove_rate(0) == 0.25f && sc_groove_rate(-60) == 0.25f && sc_groove_rate(1000) == 4.0f, "0.25 to 4");
    CHECK(sc_groove_segment(0) == 0 && sc_groove_segment(13) == 5 && sc_groove_segment(8) == 0 && sc_groove_segment(-1) == 7 && sc_groove_segment(-9) == 7 &&
              sc_groove_segment(INT64_MIN) == 0 && sc_groove_segment(INT64_MAX) == 7,
          "a beat's slice, from negative beats too");
}

// MARK: AudioPalette

/// AudioPalette(skin:) written again: each recipe's pitch and level as Float, against Field's.
static sc_audio_palette palette_again(const sc_audio_recipe recipes[SC_AUDIO_ROLES]) {
    static const double pitches[SC_AUDIO_ROLES] = {57, 0, 76, 45, 69, 64}, levels[SC_AUDIO_ROLES] = {0.5, 0.3, 0.6, 0.7, 0.6, 0.5};
    sc_audio_palette p;
    for (int role = 0; role < SC_AUDIO_ROLES; role++) {
        p.waves[role] = SC_WAVE_BASELINE, p.ratios[role] = 1, p.levels[role] = 1;
        if (!recipes[role].present) {
            continue;
        }
        double pitch = recipes[role].pitch, level = recipes[role].level;
        double ratio = pitches[role] > 0 && pitch > 0 ? pow(2, (pitch - pitches[role]) / 12) : 1;
        double gain = 1;
        if (levels[role] > 0) {
            double over = level / levels[role];
            gain = over < 0 ? 0 : over;
            gain = 2 < gain ? 2 : gain;
        }
        p.ratios[role] = fabs(ratio - 1) > 1e-5 ? ratio : 1;
        p.levels[role] = fabs(gain - 1) > 1e-5 ? gain : 1;
        const char *v = recipes[role].voice;
        p.waves[role] = strcmp(v, "square") == 0 ? SC_WAVE_SQUARE : strcmp(v, "triangle") == 0 ? SC_WAVE_TRIANGLE : SC_WAVE_BASELINE;
    }
    return p;
}

static double sine(double c) { return sin(2 * M_PI * c); }

/// ViewTests.fieldKeepsTheBaselineCuesAndShapesPlaysItsOwnVoices
static void field_keeps_the_baseline_cues_and_shapes_plays_its_own_voices(void) {
    const sc_cast_package *field = test_cast_package(0), *shapes = test_cast_package(1);
    if (!field || !shapes) {
        CHECK(false, "both packages' casts");
        return;
    }
    sc_audio_palette f = sc_audio_palette_make(field->audio);
    CHECK(sc_audio_palette_is_baseline(&f), "Field's recipes restate the approved cues");
    sc_audio_recipe none[SC_AUDIO_ROLES];
    memset(none, 0, sizeof none);
    sc_audio_palette nil = sc_audio_palette_make(none);
    CHECK(sc_audio_palette_is_baseline(&nil), "no package, the baseline");
    sc_audio_palette palette = sc_audio_palette_make(shapes->audio);
    CHECK(!sc_audio_palette_is_baseline(&palette), "Shapes has its own");
    CHECK(palette.waves[SC_AUDIO_BEAT] == SC_WAVE_SQUARE && palette.waves[SC_AUDIO_REQUEST] == SC_WAVE_SQUARE && palette.waves[SC_AUDIO_DECISION] == SC_WAVE_SQUARE,
          "square beat, request and decision");
    CHECK(palette.waves[SC_AUDIO_CONTACT] == SC_WAVE_TRIANGLE && palette.waves[SC_AUDIO_ACTIVITY] == SC_WAVE_TRIANGLE, "triangle contact and activity");
    CHECK(fabs(palette.ratios[SC_AUDIO_BEAT] - pow(2, -2.0 / 12)) < 1e-9 && fabs(palette.ratios[SC_AUDIO_REQUEST] - pow(2, 3.0 / 12)) < 1e-9,
          "two semitones down and three up");
    CHECK(palette.ratios[SC_AUDIO_CROWD] == 1, "the crowd bed is unpitched");
    CHECK(fabs(palette.levels[SC_AUDIO_CROWD] - 0.25 / 0.3) < 1e-6, "the crowd's bed at %g", palette.levels[SC_AUDIO_CROWD]);
    // Voices stay bounded and periodic, so a cue keeps its length and envelope in every palette.
    for (int role = 0; role < SC_AUDIO_ROLES; role++) {
        bool held = true;
        for (int i = 0; i < 60; i++) {
            double k = 0.013 + 0.05 * (double)i;
            double v = sc_audio_tone(&palette, k, role, sine), next = sc_audio_tone(&palette, k + 1, role, sine);
            held = held && fabs(v) <= 1.2 + 1e-9 && fabs(v - next) < 1e-6;
        }
        CHECK(held, "%s bounded and periodic", sc_audio_role_names[role]);
    }
    // AudioPalette(skin:) written again for both, to the last bit.
    for (int which = 0; which < 2; which++) {
        const sc_cast_package *c = test_cast_package(which);
        sc_audio_palette made = sc_audio_palette_make(c->audio), again = palette_again(c->audio);
        CHECK(sc_audio_palette_equal(&made, &again), "%s's palette written again", which ? "Shapes" : "Field");
        for (int role = 0; role < SC_AUDIO_ROLES; role++) {
            CHECK(c->audio[role].present, "%s has %s", which ? "Shapes" : "Field", sc_audio_role_names[role]);
        }
    }
    // The recipes as the packages have them.
    static const float shapes_pitch[SC_AUDIO_ROLES] = {55, 0, 79, 43, 67, 62}, shapes_level[SC_AUDIO_ROLES] = {0.45f, 0.25f, 0.5f, 0.7f, 0.55f, 0.45f};
    static const char *const shapes_voice[SC_AUDIO_ROLES] = {"square", "noise", "square", "triangle", "square", "triangle"};
    static const char *const field_voice[SC_AUDIO_ROLES] = {"pluck", "noise", "chime", "thump", "chord", "arpeggio"};
    for (int role = 0; role < SC_AUDIO_ROLES; role++) {
        const sc_audio_recipe *s = &shapes->audio[role], *r = &field->audio[role];
        CHECK(s->pitch == shapes_pitch[role] && s->level == shapes_level[role] && strcmp(s->voice, shapes_voice[role]) == 0, "Shapes' %s",
              sc_audio_role_names[role]);
        CHECK(r->pitch == (float)sc_audio_reference_pitch[role] && r->level == (float)sc_audio_reference_level[role] && strcmp(r->voice, field_voice[role]) == 0,
              "Field's %s is the reference", sc_audio_role_names[role]);
    }
    // Shapes' contact keeps the baseline's level: 0.7 read as Float differs from it by rounding only.
    CHECK(palette.levels[SC_AUDIO_CONTACT] == 1 && palette.levels[SC_AUDIO_BEAT] == (double)0.45f / 0.5, "the contact's level kept, the beat's %g",
          palette.levels[SC_AUDIO_BEAT]);
}

/// SkinRecipe.number and .string, as AudioPalette reads a recipe.
static void a_recipe_reads_as_the_palette_reads_it(void) {
    char error[256];
    const char *text = "{\"pitch\": \"high\", \"level\": 1.5, \"voice\": 3}";
    sc_json *j = sc_json_parse(text, strlen(text), error, sizeof error);
    sc_audio_recipe r = sc_audio_recipe_read(SC_AUDIO_REQUEST, j);
    CHECK(j && r.present && r.pitch == 76.0f && r.level == 1.5f && r.voice[0] == 0, "a pitch that is no number keeps the reference; a voice no string is none");
    sc_json_free(j);
    r = sc_audio_recipe_read(SC_AUDIO_DECISION, NULL);
    CHECK(r.present && r.pitch == 69.0f && r.level == 0.6f && r.voice[0] == 0, "a recipe without parameters reads as the reference");
    sc_audio_recipe recipes[SC_AUDIO_ROLES];
    memset(recipes, 0, sizeof recipes);
    recipes[SC_AUDIO_DECISION] = r;
    sc_audio_palette p = sc_audio_palette_make(recipes);
    CHECK(sc_audio_palette_is_baseline(&p), "so the baseline");
    text = "{\"pitch\": 0, \"level\": 9, \"voice\": \"triangle\"}";
    j = sc_json_parse(text, strlen(text), error, sizeof error);
    recipes[SC_AUDIO_BEAT] = sc_audio_recipe_read(SC_AUDIO_BEAT, j);
    sc_json_free(j);
    p = sc_audio_palette_make(recipes);
    CHECK(p.ratios[SC_AUDIO_BEAT] == 1 && p.levels[SC_AUDIO_BEAT] == 2 && p.waves[SC_AUDIO_BEAT] == SC_WAVE_TRIANGLE, "no pitch keeps the spectrum; the level at most twice");
    text = "{\"level\": -1, \"voice\": \"a voice whose name is too long to keep\"}";
    j = sc_json_parse(text, strlen(text), error, sizeof error);
    recipes[SC_AUDIO_BEAT] = sc_audio_recipe_read(SC_AUDIO_BEAT, j);
    sc_json_free(j);
    p = sc_audio_palette_make(recipes);
    CHECK(p.levels[SC_AUDIO_BEAT] == 0 && p.waves[SC_AUDIO_BEAT] == SC_WAVE_BASELINE && recipes[SC_AUDIO_BEAT].pitch == 57.0f, "at least silence; a long name no wave");
    // A pitch a ten-thousandth of a semitone off, or a level as close, moves nothing: Float's rounding only.
    text = "{\"pitch\": 57.0001, \"level\": 0.500002}";
    j = sc_json_parse(text, strlen(text), error, sizeof error);
    memset(recipes, 0, sizeof recipes);
    recipes[SC_AUDIO_BEAT] = sc_audio_recipe_read(SC_AUDIO_BEAT, j);
    sc_json_free(j);
    p = sc_audio_palette_make(recipes);
    CHECK(sc_audio_palette_is_baseline(&p) && recipes[SC_AUDIO_BEAT].pitch != 57, "within 1e-5 of the baseline is the baseline");
    text = "{\"pitch\": 57.001}";
    j = sc_json_parse(text, strlen(text), error, sizeof error);
    recipes[SC_AUDIO_BEAT] = sc_audio_recipe_read(SC_AUDIO_BEAT, j);
    sc_json_free(j);
    p = sc_audio_palette_make(recipes);
    CHECK(p.ratios[SC_AUDIO_BEAT] == pow(2, ((double)57.001f - 57) / 12) && p.levels[SC_AUDIO_BEAT] == 1, "a thousandth of a semitone is heard");
    // The crowd's reference pitch is 0: whatever the recipe says, the bed keeps its spectrum.
    text = "{\"pitch\": 60}";
    j = sc_json_parse(text, strlen(text), error, sizeof error);
    memset(recipes, 0, sizeof recipes);
    recipes[SC_AUDIO_CROWD] = sc_audio_recipe_read(SC_AUDIO_CROWD, j);
    sc_json_free(j);
    p = sc_audio_palette_make(recipes);
    CHECK(sc_audio_palette_is_baseline(&p), "an unpitched layer stays unpitched");
}

// MARK: The cues a session voices

static int tick_cues(const sc_session *s) {
    const sc_whaley_snapshot *w = &s->snapshot.ride.whaley;
    return sc_audio_cues(s->snapshot.ride.events, s->snapshot.ride.event_count, w->events, w->event_count, NULL, 0);
}

/// "each tick's cues voiced once" and tenResetsLeaveNothingOfTheGamesBefore: only a tick adds to the count, and a new
/// game starts it again.
static void each_ticks_cues_voiced_once(void) {
    sc_stadium_parameters p = stadium();
    sc_session *s = malloc(sizeof *s);
    sc_session_init(s, &p);
    CHECK(s->cues_voiced == 0 && s->audio_output == SC_AUDIO_HEADPHONES, "none yet, on headphones");
    int cues = 0, kinds[SC_CUES] = {0};
    // A bounce and an assisted shot at the fan: hops, bubbles, a lock, a delivery and its result.
    sc_session_accessible_bounce(s, true);
    for (int t = 0; t < 3600; t++) {
        if (t == 600 || t == 1500 || t == 2400) {
            sc_session_accessible_shot(s);
        }
        if (t % 400 == 200) {
            sc_session_accessible_bounce(s, t % 800 == 200);
        }
        sc_session_advance(s);
        int out[64];
        const sc_whaley_snapshot *w = &s->snapshot.ride.whaley;
        int n = sc_audio_cues(s->snapshot.ride.events, s->snapshot.ride.event_count, w->events, w->event_count, out, 64);
        for (int i = 0; i < n && i < 64; i++) {
            kinds[out[i]]++;
        }
        cues += n;
    }
    CHECK(s->cues_voiced == cues && cues > 0, "each tick's cues voiced once (%d and %d)", s->cues_voiced, cues);
    CHECK(kinds[SC_CUE_BLOOP] > 0 && kinds[SC_CUE_BOING] + kinds[SC_CUE_BOING_ON_BEAT] > 0, "bubbles and hops among them");
    // Reading the session draws nothing and voices nothing: the count is the ticks'.
    int voiced = s->cues_voiced;
    sc_audio a;
    sc_audio_init(&a);
    a.output = SC_AUDIO_OFF;
    sc_audio_voices(&a, s);
    sc_audio_voices(&a, s);
    CHECK(s->cues_voiced == voiced && !a.started, "voicing a tick again plays and counts nothing more while the Sound is off");
    sc_audio_free(&a);
    s->audio_output = SC_AUDIO_SPEAKERS;
    for (int k = 1; k <= 10; k++) {
        sc_session_play_again(s, 100 + k);
        CHECK(s->cues_voiced == 0 && s->audio_output == SC_AUDIO_SPEAKERS, "reset %d: no cues of the game before, the Sound kept", k);
        int again = 0;
        for (int t = 0; t < 240; t++) {
            sc_session_advance(s);
            again += tick_cues(s);
        }
        CHECK(s->cues_voiced == again, "reset %d: its own cues (%d)", k, again);
    }
    sc_session_free(s);
    free(s);
}

/// ViewTests.aPackageChangesHowCuesSoundNeverHowManyPlay, as it holds here: the cue table takes no palette, so both
/// packages hear the same cues at the same ticks; a palette changes each cue's sound and never its length, and a change
/// queues no cue.
static void a_package_changes_how_cues_sound_never_how_many_play(void) {
    sc_audio_palette palettes[2] = {package_palette(0), package_palette(1)};
    sc_audio_buffer a, b;
    for (int cue = 0; cue < SC_CUES; cue++) {
        bool made = sc_audio_cue(cue, &palettes[0], &a) && sc_audio_cue(cue, &palettes[1], &b);
        bool differs = false;
        for (int i = 0; made && i < a.frames && !differs; i++) {
            differs = a.samples[i] != b.samples[i];
        }
        // The bun's and the mustard's noise take only the contact's level, which Shapes keeps.
        bool own = cue != SC_CUE_BUN && cue != SC_CUE_MUSTARD;
        CHECK(made && a.frames == b.frames && differs == own, "%s: the same length (%d frames), %s", sc_cue_names[cue], a.frames,
              own ? "another sound" : "the same noise");
        sc_audio_buffer_free(&a);
        sc_audio_buffer_free(&b);
    }
    bool made = sc_audio_beep(&palettes[0], &a) && sc_audio_beep(&palettes[1], &b);
    CHECK(made && a.frames == b.frames && a.frames == SC_AUDIO_RATE, "the beep's second in both");
    sc_audio_buffer_free(&a);
    sc_audio_buffer_free(&b);
    sc_audio mixer;
    sc_audio_init(&mixer);
    sc_audio_set_palette(&mixer, &palettes[0]);
    sc_audio_start(&mixer);
    sc_audio_play_cue(&mixer, SC_CUE_CHEER);
    sc_audio_sound *playing = mixer.cue_players[0].sound, *old_beep = mixer.beep;
    int next = mixer.next_cue;
    sc_audio_set_palette(&mixer, &palettes[1]);
    bool queued = false;
    for (int i = 1; i < SC_AUDIO_CUE_PLAYERS; i++) {
        queued = queued || mixer.cue_players[i].playing;
    }
    CHECK(mixer.next_cue == next && !queued && mixer.cue_players[0].playing && mixer.cue_players[0].sound == playing && playing->refs == 1,
          "a new palette queues no cue: the cheer playing keeps its sound to its end");
    CHECK(mixer.cues[SC_CUE_CHEER] != playing && mixer.cues[SC_CUE_CHEER] && mixer.beep != old_beep && mixer.cues[SC_CUE_CHEER]->frames == playing->frames,
          "the next cheer is the new palette's, as long");
    sc_audio_palette same = palettes[1];
    sc_audio_sound *kept = mixer.beep;
    sc_audio_set_palette(&mixer, &same);
    CHECK(mixer.beep == kept, "the same palette makes nothing again");
    sc_audio_free(&mixer);
}

void test_sound_cues(void) {
    the_native_games_pops_are_its_own_and_every_other_pop_is_the_rides();
    every_event_has_its_cue();
    the_groove_follows_the_tempo();
    field_keeps_the_baseline_cues_and_shapes_plays_its_own_voices();
    a_recipe_reads_as_the_palette_reads_it();
    each_ticks_cues_voiced_once();
    a_package_changes_how_cues_sound_never_how_many_play();
}

// MARK: The sounds, written again

// The Swift's shapes: make takes a closure of the time and the noise, tone a closure of the cycles, and min and max are
// Swift's. Contexts stand in for the closures' captures.

static double swift_min(double x, double y) { return y < x ? y : x; }
static double swift_max(double x, double y) { return y >= x ? y : x; }

typedef double (*sample_closure)(double t, uint32_t *noise, void *captures);

/// StadiumAudio.make, again.
static bool make_again(double seconds, sample_closure sample, void *captures, sc_audio_buffer *out) {
    double rate = 44100;
    uint32_t frames = (uint32_t)(rate * seconds);
    out->frames = (int)frames;
    out->samples = malloc(sizeof(float) * (frames ? frames : 1));
    if (!out->samples) {
        return false;
    }
    uint32_t noise = 0x9E3779B9;
    for (uint32_t n = 0; n < frames; n++) {
        out->samples[n] = (float)sample((double)n / rate, &noise, captures);
    }
    return true;
}

static double white_again(uint32_t *noise) {
    *noise = *noise * 1664525u + 1013904223u;
    return (double)(*noise >> 8) / (double)(1 << 24) * 2 - 1;
}

typedef double (*cycle_closure)(double cycles);

/// AudioPalette.tone, again.
static double tone_again(const sc_audio_palette *p, double cycles, int role, cycle_closure baseline) {
    double k = cycles - floor(cycles);
    if (p->waves[role] == SC_WAVE_SQUARE) {
        return k < 0.5 ? 0.75 : -0.75;
    }
    if (p->waves[role] == SC_WAVE_TRIANGLE) {
        return 1.2 * (1 - 4 * fabs(k - 0.5));
    }
    return baseline(cycles);
}

typedef struct captures {
    const sc_audio_palette *palette;
    double a, b, c, d, low;
    int which;
    bool chime;
} captures;

static double beep_closure(double t, uint32_t *noise, void *v) {
    (void)noise;
    const captures *c = v;
    double hz = c->a, level = c->b;
    bool on = (t < 0.12) || (t >= 0.2 && t < 0.32);
    if (!on) {
        return 0;
    }
    double k = t < 0.12 ? t : t - 0.2;
    double amp = swift_min(1, k / 0.005) * swift_min(1, (0.12 - k) / 0.01);
    return amp * (sin(2 * M_PI * hz * t) >= 0 ? level : -level);
}

static double crowd_closure(double t, uint32_t *noise, void *v) {
    captures *c = v;
    c->low += (white_again(noise) - c->low) * 0.08;
    double swell = 0.7 + 0.3 * sin(2 * M_PI * t / 4);
    return c->low * swell * 1.6;
}

static const int kicks[] = {0, 6, 8, 11, 16, 22, 24, 27, 30}, snares[] = {4, 12, 20, 28}, ghosts[] = {15, 31};
static const struct {
    int step, length;
    double hz;
} bass[16] = {{0, 3, 41.20},  {3, 1, 82.41},  {6, 2, 49.00},  {8, 2, 55.00},  {10, 1, 41.20}, {11, 1, 41.20}, {14, 1, 73.42}, {15, 1, 61.74},
              {16, 3, 41.20}, {19, 1, 82.41}, {22, 2, 49.00}, {24, 2, 61.74}, {26, 1, 55.00}, {27, 1, 49.00}, {28, 2, 41.20}, {30, 2, 36.71}};

static bool in_set(const int *set, int n, int v) {
    for (int i = 0; i < n; i++) {
        if (set[i] == v) {
            return true;
        }
    }
    return false;
}

static double bass_baseline(double cycles) {
    double phase = 2 * M_PI * cycles;
    return sin(phase) + 0.35 * sin(2 * phase) + 0.12 * sin(3 * phase);
}

static double groove_closure(double t, uint32_t *noise, void *v) {
    const captures *c = v;
    double pitch = c->a, gain = c->b, step = c->c, bars = c->d;
    double s = t / step;
    int at = (int)floor(s) % 32;
    double into = (s - floor(s)) * step;
    double value = 0.0;
    int ks[2] = {0, 1};
    for (int j = 0; j < 2; j++) {
        int k = ks[j];
        int i = (at - k + 32) % 32;
        double dt = into + (double)k * step;
        if (in_set(kicks, 9, i) && dt < 0.25) {
            value += sin(2 * M_PI * (45 * dt + 75 * 0.04 * (1 - exp(-dt / 0.04)))) * exp(-dt / 0.09) * 0.9;
        }
    }
    if (in_set(snares, 4, at) || in_set(ghosts, 2, at)) {
        double level = in_set(snares, 4, at) ? 0.5 : 0.15;
        value += (0.7 * white_again(noise) + 0.3 * sin(2 * M_PI * 190 * into)) * exp(-into / 0.06) * level;
    }
    if (at % 2 == 0) {
        value += white_again(noise) * exp(-into / 0.012) * (at % 4 == 0 ? 0.12 : 0.07);
    }
    for (int b = 0; b < 16; b++) {
        double start = (double)bass[b].step * step, length = (double)bass[b].length * step;
        double dt = fmod(t, bars) - start;
        if (dt < 0) {
            dt += bars;
        }
        if (!(dt < length + 0.08)) {
            continue;
        }
        double release = dt < length ? 1 : exp(-(dt - length) / 0.025);
        double hz = bass[b].hz * pitch * (1 + 0.06 * exp(-dt / 0.03));
        double body = tone_again(c->palette, hz * dt, SC_AUDIO_BEAT, bass_baseline);
        value += body * swift_min(1, dt / 0.006) * (0.55 + 0.45 * exp(-dt / 0.18)) * release * 0.55;
    }
    return swift_max(-1, swift_min(1, value * 0.8 * gain));
}

static double glide_baseline(double c) { return sin(2 * M_PI * c) + 0.2 * sin(4 * M_PI * c); }

/// The glides' closures: their envelopes, by cue.
static double glide_envelope(int cue, double t) {
    switch (cue) {
    case SC_CUE_BLOOP: return swift_min(1, t / 0.01) * exp(-t / 0.08);
    case SC_CUE_SWELL: return swift_min(1, t / 0.06) * swift_min(1, (0.12 - t) / 0.03);
    case SC_CUE_LOCK: return swift_min(1, t / 0.004) * swift_min(1, (0.14 - t) / 0.04);
    case SC_CUE_HOT_DOG: return swift_min(1, t / 0.004) * exp(-t / 0.07);
    default: return swift_min(1, t / 0.03) * swift_min(1, (0.7 - t) / 0.25);
    }
}

typedef struct glide_captures {
    const sc_audio_palette *palette;
    double seconds, f0, f1, ratio, gain, phase;
    int role, cue;
} glide_captures;

static double glide_closure(double t, uint32_t *noise, void *v) {
    (void)noise;
    glide_captures *g = v;
    double k = t / g->seconds;
    g->phase += (g->f0 + (g->f1 - g->f0) * k) * g->ratio / 44100.0;
    g->phase -= floor(g->phase);
    return glide_envelope(g->cue, t) * g->gain * tone_again(g->palette, g->phase, g->role, glide_baseline);
}

static bool glide_again(double seconds, double f0, double f1, double level, const sc_audio_palette *p, int role, int cue, sc_audio_buffer *out) {
    glide_captures g = {p, seconds, f0, f1, p->ratios[role], level * p->levels[role], 0.0, role, cue};
    return make_again(seconds, glide_closure, &g, out);
}

static double pop_closure(double t, uint32_t *noise, void *v) {
    const captures *c = v;
    double activity = c->palette->ratios[SC_AUDIO_ACTIVITY], busy = c->palette->levels[SC_AUDIO_ACTIVITY];
    return swift_min(1, t / 0.002) * exp(-t / 0.015) * (0.6 * white_again(noise) + 0.4 * sin(2 * M_PI * 1400 * activity * t)) * 0.7 * busy;
}

static double boing_closure(double t, uint32_t *noise, void *v) {
    (void)noise;
    const captures *c = v;
    const sc_audio_palette *p = c->palette;
    double wobble = 1 + 0.25 * sin(2 * M_PI * 14 * t) * exp(-t / 0.12);
    double body = tone_again(p, 150 * p->ratios[SC_AUDIO_CONTACT] * wobble * t, SC_AUDIO_CONTACT, sine);
    double value = body * swift_min(1, t / 0.004) * exp(-t / 0.12) * 0.45 * p->levels[SC_AUDIO_CONTACT];
    if (c->chime) {
        double ring = tone_again(p, 1568 * p->ratios[SC_AUDIO_BEAT] * t, SC_AUDIO_BEAT, sine);
        value += ring * swift_min(1, t / 0.002) * exp(-t / 0.09) * 0.18 * p->levels[SC_AUDIO_BEAT];
    }
    return value;
}

static double bun_closure(double t, uint32_t *noise, void *v) {
    captures *c = v;
    c->low += (white_again(noise) - c->low) * 0.05;
    return swift_min(1, t / 0.01) * exp(-t / 0.06) * c->low * 2.2 * c->palette->levels[SC_AUDIO_CONTACT];
}

static double mustard_closure(double t, uint32_t *noise, void *v) {
    captures *c = v;
    c->low += (white_again(noise) - c->low) * (0.1 + 1.5 * t);
    return swift_min(1, t / 0.01) * swift_min(1, (0.3 - t) / 0.08) * c->low * 0.9 * c->palette->levels[SC_AUDIO_CONTACT];
}

static double cheer_closure(double t, uint32_t *noise, void *v) {
    (void)noise;
    const captures *c = v;
    const sc_audio_palette *p = c->palette;
    double env = swift_min(1, t / 0.02) * swift_min(1, (0.9 - t) / 0.3);
    static const double chord[3] = {523.25, 659.25, 783.99};
    double sum = 0.0;
    for (int i = 0; i < 3; i++) {
        sum = sum + tone_again(p, chord[i] * p->ratios[SC_AUDIO_DECISION] * t, SC_AUDIO_DECISION, sine);
    }
    return env * sum * 0.15 * p->levels[SC_AUDIO_DECISION];
}

/// StadiumAudio.cue, again.
static bool cue_again(int cue, const sc_audio_palette *p, sc_audio_buffer *out) {
    captures c = {p, 0, 0, 0, 0, 0.0, cue, cue == SC_CUE_BOING_ON_BEAT};
    switch (cue) {
    case SC_CUE_BLOOP: return glide_again(0.18, 300, 900, 0.35, p, SC_AUDIO_ACTIVITY, cue, out);
    case SC_CUE_SWELL: return glide_again(0.12, 500, 700, 0.25, p, SC_AUDIO_ACTIVITY, cue, out);
    case SC_CUE_POP: return make_again(0.08, pop_closure, &c, out);
    case SC_CUE_BOING:
    case SC_CUE_BOING_ON_BEAT: return make_again(0.35, boing_closure, &c, out);
    case SC_CUE_LOCK: return glide_again(0.14, 900, 1800, 0.22, p, SC_AUDIO_ACTIVITY, cue, out);
    case SC_CUE_HOT_DOG: return glide_again(0.25, 140, 50, 0.8, p, SC_AUDIO_CONTACT, cue, out);
    case SC_CUE_BUN: return make_again(0.22, bun_closure, &c, out);
    case SC_CUE_MUSTARD: return make_again(0.3, mustard_closure, &c, out);
    case SC_CUE_CHEER: return make_again(0.9, cheer_closure, &c, out);
    default: return glide_again(0.7, 330, 180, 0.3, p, SC_AUDIO_DECISION, cue, out);
    }
}

/// The first sample apart, or -1; -2 for buffers of different lengths.
static int apart(const sc_audio_buffer *a, const sc_audio_buffer *b) {
    if (a->frames != b->frames || !a->samples || !b->samples) {
        return -2;
    }
    for (int i = 0; i < a->frames; i++) {
        if (a->samples[i] != b->samples[i]) {
            return i;
        }
    }
    return -1;
}

static void every_sound_written_again(void) {
    static const char *const names[2] = {"Field", "Shapes"};
    for (int which = 0; which < 2; which++) {
        sc_audio_palette p = package_palette(which);
        sc_audio_buffer port, again;
        captures beep = {&p, 2400 * p.ratios[SC_AUDIO_REQUEST], 0.32 * p.levels[SC_AUDIO_REQUEST], 0, 0, 0.0, 0, false};
        bool made = sc_audio_beep(&p, &port) && make_again(1.0, beep_closure, &beep, &again);
        int first = made ? apart(&port, &again) : -3;
        CHECK(first == -1 && port.frames == 44100, "%s: the beep sample by sample (first apart %d)", names[which], first);
        // Two bursts: silent between them and after.
        bool quiet = made;
        for (int n = (int)(0.121 * 44100); quiet && n < port.frames; n++) {
            double t = (double)n / 44100;
            quiet = (t >= 0.2 && t < 0.32) || port.samples[n] == 0;
        }
        CHECK(quiet, "%s: two bursts in the second", names[which]);
        sc_audio_buffer_free(&port);
        sc_audio_buffer_free(&again);
        if (which == 0) {
            captures crowd = {&p, 0, 0, 0, 0, 0.0, 0, false};
            made = sc_audio_crowd(&port) && make_again(4, crowd_closure, &crowd, &again);
            first = made ? apart(&port, &again) : -3;
            CHECK(first == -1 && port.frames == 4 * 44100, "the crowd's bed sample by sample (first apart %d)", first);
            sc_audio_buffer_free(&port);
            sc_audio_buffer_free(&again);
        }
        // The groove: two bars rendered, the second sliced into its beats.
        double step = 60 / 90.0 / 4, bars = step * 32;
        captures groove = {&p, p.ratios[SC_AUDIO_BEAT], p.levels[SC_AUDIO_BEAT], step, bars, 0.0, 0, false};
        sc_audio_buffer whole, slices[SC_GROOVE_BEATS];
        made = sc_audio_groove(&p, slices) && make_again(bars * 2, groove_closure, &groove, &whole);
        uint32_t beat = (uint32_t)(44100 * step * 4);
        int from = (int)(44100 * bars);
        CHECK(made && beat == 29400 && from == 235200 && whole.frames == 470400, "%s: the beats are %u frames of the second pass from %d", names[which], beat,
              from);
        for (int b = 0; made && b < SC_GROOVE_BEATS; b++) {
            sc_audio_buffer slice = {(int)beat, whole.samples + from + b * (int)beat};
            first = apart(&slices[b], &slice);
            CHECK(first == -1, "%s: beat %d sample by sample (first apart %d)", names[which], b, first);
            sc_audio_buffer_free(&slices[b]);
        }
        sc_audio_buffer_free(&whole);
        for (int cue = 0; cue < SC_CUES; cue++) {
            made = sc_audio_cue(cue, &p, &port) && cue_again(cue, &p, &again);
            first = made ? apart(&port, &again) : -3;
            CHECK(first == -1, "%s: %s sample by sample (%d frames, first apart %d)", names[which], sc_cue_names[cue], port.frames, first);
            sc_audio_buffer_free(&port);
            sc_audio_buffer_free(&again);
        }
    }
    // The cues' lengths: AVAudioFrameCount(rate * seconds).
    static const double seconds[SC_CUES] = {0.18, 0.12, 0.08, 0.35, 0.35, 0.14, 0.25, 0.22, 0.3, 0.9, 0.7};
    sc_audio_palette baseline = sc_audio_palette_baseline();
    for (int cue = 0; cue < SC_CUES; cue++) {
        sc_audio_buffer b;
        bool made = sc_audio_cue(cue, &baseline, &b);
        CHECK(made && b.frames == (int)(uint32_t)(44100.0 * seconds[cue]), "%s lasts %g s", sc_cue_names[cue], seconds[cue]);
        sc_audio_buffer_free(&b);
    }
    sc_audio_buffer none;
    CHECK(!sc_audio_cue(SC_CUES, &baseline, &none) && !none.samples, "no twelfth cue");
}

/// What the sounds are, apart from how they are made: the chime is all that tells a boing on the beat from one off it,
/// the bed swells and never clips, and the groove stays within -1...1.
static void the_sounds_as_heard(void) {
    sc_audio_palette p = sc_audio_palette_baseline();
    sc_audio_buffer off, on;
    bool made = sc_audio_cue(SC_CUE_BOING, &p, &off) && sc_audio_cue(SC_CUE_BOING_ON_BEAT, &p, &on);
    bool chime = made;
    for (int n = 0; chime && n < on.frames; n++) {
        double t = (double)n / 44100;
        double ring = sin(2 * M_PI * 1568 * t) * swift_min(1, t / 0.002) * exp(-t / 0.09) * 0.18;
        double body = (double)on.samples[n] - ring;
        chime = fabs(body - (double)off.samples[n]) < 1e-6;
    }
    CHECK(chime, "a boing on the beat is the boing and the 1568 Hz chime");
    sc_audio_buffer_free(&off);
    sc_audio_buffer_free(&on);
    sc_audio_buffer crowd;
    made = sc_audio_crowd(&crowd);
    float peak = 0;
    for (int n = 0; made && n < crowd.frames; n++) {
        peak = fmaxf(peak, fabsf(crowd.samples[n]));
    }
    CHECK(made && peak > 0.05f && peak < 1, "the crowd's low noise peaks at %g", peak);
    sc_audio_buffer_free(&crowd);
    sc_audio_buffer beats[SC_GROOVE_BEATS];
    made = sc_audio_groove(&p, beats);
    peak = 0;
    for (int b = 0; made && b < SC_GROOVE_BEATS; b++) {
        for (int n = 0; n < beats[b].frames; n++) {
            peak = fmaxf(peak, fabsf(beats[b].samples[n]));
        }
        sc_audio_buffer_free(&beats[b]);
    }
    CHECK(made && peak > 0.3f && peak <= 1, "the groove peaks at %g", peak);
    // The noise: the linear congruence from its seed.
    uint32_t noise = 0x9E3779B9;
    double first = white_again(&noise);
    CHECK(noise == 0x9E3779B9u * 1664525u + 1013904223u && first == (double)(noise >> 8) / 16777216.0 * 2 - 1, "the noise's first step");
}

void test_sound_tones(void) {
    every_sound_written_again();
    the_sounds_as_heard();
}

// MARK: The players

static bool same_v3(sc_v3f a, sc_v3f b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

static void the_players_as_the_engine_runs_them(void) {
    sc_audio a;
    sc_audio_init(&a);
    float out[64];
    sc_audio_render(&a, out, 32);
    bool zero = true;
    for (int i = 0; i < 64; i++) {
        zero = zero && out[i] == 0;
    }
    CHECK(!a.started && a.output == SC_AUDIO_HEADPHONES && sc_audio_palette_is_baseline(&a.palette) && zero, "not started: silence");
    // Off: nothing starts.
    sc_audio_set_output(&a, SC_AUDIO_OFF);
    sc_audio_update(&a, sc_v3f_make(0, 2, 0), sc_v3f_make(0, 0, -1), 1);
    sc_audio_groove_at(&a, 90, true, 3);
    sc_audio_play_cue(&a, SC_CUE_POP);
    int fig = 7;
    sc_v3f head = sc_v3f_make(1, 1, 1);
    sc_audio_beeps(&a, sc_v3f_make(0, 0, 0), sc_v3f_make(0, 0, -1), &fig, &head, 1);
    CHECK(!a.started && a.next_cue == 0 && !a.beepers[0].used, "with the Sound off nothing plays");
    sc_audio_set_output(&a, SC_AUDIO_SPEAKERS);
    // No beeping and no beeper playing: beeps returns before starting.
    sc_audio_beeps(&a, sc_v3f_make(0, 0, 0), sc_v3f_make(0, 0, -1), NULL, NULL, 0);
    CHECK(!a.started, "no beeps start nothing");
    // The first update starts it: the crowd's loop silent from its start, the groove player with nothing scheduled.
    sc_audio_update(&a, sc_v3f_make(3, 4, 5), sc_v3f_make(0, -10, 2), 0.15f);
    CHECK(a.started && a.crowd && a.beep && a.crowd_player.playing && a.crowd_player.looping && a.crowd_player.sound == a.crowd && a.groove_player.playing &&
              !a.groove_player.sound,
          "started");
    CHECK(same_v3(a.listener, sc_v3f_make(3, 4, 5)) && same_v3(a.forward, sc_v3f_make(0, 0, 1)), "the listener facing the level part of the camera's look");
    sc_audio_update(&a, sc_v3f_make(3, 4, 5), sc_v3f_make(0, -1, 0), 0.15f);
    CHECK(same_v3(a.forward, sc_v3f_make(0, 0, 1)), "looking straight down keeps the last heading");
    // The bed steps toward its volume by at most 0.05 a tick, in Float.
    sc_audio b;
    sc_audio_init(&b);
    float volume = 0, bed = 1;
    bool stepped = true;
    for (int t = 0; t < 30; t++) {
        float crowd = t < 20 ? 1.0f : 0.15f;
        sc_audio_update(&b, sc_v3f_make(0, 0, 0), sc_v3f_make(0, 0, -1), crowd);
        float to = (crowd < 0 ? 0 : crowd > 1 ? 1 : crowd) * 0.55f * bed - volume;
        volume += to < -0.05f ? -0.05f : to > 0.05f ? 0.05f : to;
        stepped = stepped && b.crowd_volume == volume;
    }
    CHECK(stepped && b.crowd_volume < 0.15f, "the bed up to 0.55 and down again, a step a tick (%g)", b.crowd_volume);
    for (int t = 0; t < 30; t++) {
        sc_audio_update(&b, sc_v3f_make(0, 0, 0), sc_v3f_make(0, 0, -1), -1);
    }
    float silent = b.crowd_volume;
    for (int t = 0; t < 30; t++) {
        sc_audio_update(&b, sc_v3f_make(0, 0, 0), sc_v3f_make(0, 0, -1), 3);
    }
    CHECK(silent == 0 && b.crowd_volume == 0.55f, "a crowd below 0 is silence and above 1 is 1 (%g, %g)", silent, b.crowd_volume);
    sc_audio_free(&b);
    // A figure's beeper loops at his head while he beeps.
    sc_audio_beeps(&a, sc_v3f_make(0, 2, 0), sc_v3f_make(1, 0, 0), &fig, &head, 1);
    const sc_audio_beeper *beeper = NULL;
    for (int i = 0; i < SC_AUDIO_BEEPERS && !beeper; i++) {
        beeper = a.beepers[i].used && a.beepers[i].figure == fig ? &a.beepers[i] : NULL;
    }
    CHECK(beeper && beeper->voice.playing && beeper->voice.looping && beeper->voice.sound == a.beep && same_v3(beeper->at, head) &&
              same_v3(a.forward, sc_v3f_make(1, 0, 0)),
          "his beeper at his head");
    if (beeper) {
        sc_audio_beeper *mut = (sc_audio_beeper *)beeper;
        mut->voice.position = 1234;
        sc_v3f moved = sc_v3f_make(2, 1, 1);
        sc_audio_beeps(&a, sc_v3f_make(0, 2, 0), sc_v3f_make(1, 0, 0), &fig, &moved, 1);
        CHECK(beeper->voice.position == 1234 && same_v3(beeper->at, moved), "a beeper playing goes on where it was, where he is");
        int other = 9;
        sc_audio_beeps(&a, sc_v3f_make(0, 2, 0), sc_v3f_make(1, 0, 0), &other, &moved, 1);
        int playing = 0, his = 0, theirs = 0;
        for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
            playing += a.beepers[i].voice.playing;
            his += a.beepers[i].voice.playing && a.beepers[i].used && a.beepers[i].figure == fig;
            theirs += a.beepers[i].voice.playing && a.beepers[i].used && a.beepers[i].figure == other && a.beepers[i].voice.position == 0;
        }
        CHECK(his == 0 && theirs == 1 && playing == 1, "another fan's beep stops his, and starts from its start");
        sc_audio_beeps(&a, sc_v3f_make(0, 2, 0), sc_v3f_make(1, 0, 0), NULL, NULL, 0);
        playing = 0;
        for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
            playing += a.beepers[i].voice.playing;
        }
        CHECK(playing == 0, "no one beeping, no beeper");
    }
    // Every fan can have a beeper in turn.
    for (int f = 0; f < 3 * SC_AUDIO_BEEPERS; f++) {
        sc_audio_beeps(&a, sc_v3f_make(0, 2, 0), sc_v3f_make(1, 0, 0), &f, &head, 1);
    }
    int playing = 0;
    for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
        playing += a.beepers[i].voice.playing && a.beepers[i].figure == 3 * SC_AUDIO_BEEPERS - 1;
    }
    CHECK(playing == 1, "the last of many fans beeps");
    // The groove: the tempo's rate always, and a beat's slice on the beat, from its start.
    sc_audio_groove_at(&a, 45, false, 13);
    CHECK(a.groove_rate == 0.5f && !a.groove_player.sound, "off the beat, the rate only");
    sc_audio_groove_at(&a, 120, true, 13);
    CHECK(a.groove_rate == (float)(120.0 / 90) && a.groove_player.sound == a.groove[5] && a.groove_player.position == 0 && a.groove_player.playing &&
              !a.groove_player.looping,
          "beat 13 plays the sixth slice");
    a.groove_player.position = 500;
    sc_audio_groove_at(&a, 120, true, 14);
    CHECK(a.groove_player.sound == a.groove[6] && a.groove_player.position == 0, "the next beat interrupts it");
    // Four cue players in turn: a fifth cue stops the first's.
    for (int c = 0; c < 5; c++) {
        sc_audio_play_cue(&a, c);
        a.cue_players[c % 4].position = 10;
    }
    sc_audio_play_cue(&a, SC_CUES);
    sc_audio_play_cue(&a, -1);
    CHECK(a.next_cue == 5 && a.cue_players[0].sound == a.cues[4] && a.cue_players[1].sound == a.cues[1] && a.cue_players[3].sound == a.cues[3] &&
              a.cue_players[0].playing,
          "the fifth cue on the first player");
    // Silence: every player but the crowd's loop stopped, and the bed down.
    sc_audio_silence(&a);
    bool still = a.groove_player.playing;
    for (int i = 0; i < SC_AUDIO_CUE_PLAYERS; i++) {
        still = still || a.cue_players[i].playing || a.cue_players[i].sound;
    }
    for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
        still = still || a.beepers[i].voice.playing;
    }
    CHECK(!still && a.crowd_volume == 0 && a.crowd_player.playing && a.started, "silence");
    sc_audio_groove_at(&a, 90, true, 16);
    CHECK(a.groove_player.playing && a.groove_player.sound == a.groove[0], "the groove again at its next beat");
    sc_audio_set_output(&a, SC_AUDIO_OFF);
    CHECK(!a.groove_player.playing && a.output == SC_AUDIO_OFF, "Off silences");
    sc_audio_free(&a);
}

static void the_distance_model_and_the_panner(void) {
    CHECK(sc_audio_distance_gain(0) == 1 && sc_audio_distance_gain(10) == 1 && sc_audio_distance_gain(5) == 1, "full volume to the front row");
    CHECK(sc_audio_distance_gain(20) == 10.0f / (10.0f + 0.7f * 10.0f) && sc_audio_distance_gain(150) == 10.0f / (10.0f + 0.7f * 140.0f) &&
              sc_audio_distance_gain(1000) == sc_audio_distance_gain(150),
          "inverse, clamped: %g at 20 m, %g past 150 m", sc_audio_distance_gain(20), sc_audio_distance_gain(150));
    sc_v3f ear = sc_v3f_make(1, 2, 3), ahead = sc_v3f_make(0, 0, -1);
    struct {
        sc_v3f at;
        double left, right;
        const char *where;
    } cases[] = {
        {{1, 2, -7}, cos(M_PI / 4), sin(M_PI / 4), "ahead"},
        {{1, 2, 13}, cos(M_PI / 4), sin(M_PI / 4), "behind"},
        {{11, 2, 3}, 0, 1, "on the right"},
        {{-9, 2, 3}, 1, 0, "on the left"},
        {{11, 2, -7}, cos(0.75 * M_PI / 2), sin(0.75 * M_PI / 2), "ahead on the right"},
        {{11, 2, 13}, cos(0.75 * M_PI / 2), sin(0.75 * M_PI / 2), "behind on the right"},
        {{-9, 2, 13}, cos(0.25 * M_PI / 2), sin(0.25 * M_PI / 2), "behind on the left"},
        {{(float)(1 + 10 * cos(M_PI / 36)), 2, (float)(3 + 10 * sin(M_PI / 36))}, cos(175.0 / 180 * M_PI / 2), sin(175.0 / 180 * M_PI / 2),
         "five degrees behind the right, folded to five ahead"},
        {{(float)(1 - 10 * cos(M_PI / 36)), 2, (float)(3 + 10 * sin(M_PI / 36))}, cos(5.0 / 180 * M_PI / 2), sin(5.0 / 180 * M_PI / 2),
         "five degrees behind the left"},
        {{11, 12, 3}, 0, 1, "on the right and above: the level azimuth"},
        {{1, 22, 3}, cos(M_PI / 4), sin(M_PI / 4), "straight up"},
        {{1, 2, 3}, cos(M_PI / 4), sin(M_PI / 4), "at the ear"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        float l, r;
        sc_audio_pan(ear, ahead, cases[i].at, &l, &r);
        CHECK(fabs(l - cases[i].left) < 1e-6 && fabs(r - cases[i].right) < 1e-6 && fabs((double)l * l + (double)r * r - 1) < 1e-6, "%s: %g and %g",
              cases[i].where, l, r);
    }
    // Facing east, north is on the left.
    float l, r;
    sc_audio_pan(ear, sc_v3f_make(1, 0, 0), sc_v3f_make(1, 2, -7), &l, &r);
    CHECK(fabs(l - 1) < 1e-6 && fabs(r) < 1e-6, "facing east, -z is on the left");
}

static void the_frames_rendered(void) {
    sc_audio a;
    sc_audio_init(&a);
    sc_audio_start(&a);
    // The crowd's bed alone, in both channels at its volume, round its loop.
    a.crowd_volume = 0.3f;
    a.crowd_player.position = a.crowd->frames - 10;
    float out[2 * 64];
    sc_audio_render(&a, out, 64);
    bool bed = true;
    for (int f = 0; f < 64; f++) {
        float s = a.crowd->samples[(a.crowd->frames - 10 + f) % a.crowd->frames] * 0.3f;
        bed = bed && out[2 * f] == s && out[2 * f + 1] == s;
    }
    CHECK(bed && a.crowd_player.position == 54 && a.crowd_player.playing, "the bed in both channels, round its loop");
    // The groove at twice its tempo reads every other frame, and stops at its slice's end.
    a.crowd_volume = 0;
    sc_audio_groove_at(&a, 180, true, 2);
    int frames = a.groove[2]->frames / 2 + 8;
    float *long_out = malloc(sizeof(float) * 2 * (size_t)frames);
    sc_audio_render(&a, long_out, frames);
    bool groove = true;
    for (int f = 0; f < frames; f++) {
        float s = f < a.groove[2]->frames / 2 ? a.groove[2]->samples[2 * f] * SC_AUDIO_GROOVE_VOLUME : 0;
        groove = groove && long_out[2 * f] == s && long_out[2 * f + 1] == s;
    }
    CHECK(groove && !a.groove_player.playing, "the groove's slice at rate 2, then nothing");
    free(long_out);
    // Halfway between frames, the varispeed's reading is between them.
    sc_audio_groove_at(&a, 135, true, 3);
    sc_audio_render(&a, out, 4);
    const float *g = a.groove[3]->samples;
    float between = (float)((double)g[1] + ((double)g[2] - (double)g[1]) * 0.5) * SC_AUDIO_GROOVE_VOLUME;
    CHECK(a.groove_rate == 1.5f && out[2 * 1] == between, "at 1.5, the second frame reads halfway between the slice's second and third");
    sc_audio_silence(&a);
    // A cue at its volume, then silence: the player stops at its end.
    sc_audio_play_cue(&a, SC_CUE_POP);
    frames = a.cues[SC_CUE_POP]->frames + 4;
    long_out = malloc(sizeof(float) * 2 * (size_t)frames);
    sc_audio_render(&a, long_out, frames);
    bool cue = true;
    for (int f = 0; f < frames; f++) {
        float s = f < a.cues[SC_CUE_POP]->frames ? a.cues[SC_CUE_POP]->samples[f] * SC_AUDIO_CUE_VOLUME : 0;
        cue = cue && long_out[2 * f] == s && long_out[2 * f + 1] == s;
    }
    CHECK(cue && !a.cue_players[0].playing, "the pop at 0.7, then nothing");
    free(long_out);
    // A beeper: its volume, its distance and its pan.
    int fig = 1;
    sc_v3f ear = sc_v3f_make(0, 2, 0), at = sc_v3f_make(20, 2, -20);
    sc_audio_beeps(&a, ear, sc_v3f_make(0, 0, -1), &fig, &at, 1);
    sc_audio_render(&a, out, 64);
    float l, r;
    sc_audio_pan(ear, sc_v3f_make(0, 0, -1), at, &l, &r);
    float gain = SC_AUDIO_BEEPER_VOLUME * sc_audio_distance_gain(sqrtf(800));
    bool beeped = true;
    for (int f = 0; f < 64; f++) {
        float s = a.beep->samples[f];
        beeped = beeped && out[2 * f] == s * (l * gain) && out[2 * f + 1] == s * (r * gain);
    }
    CHECK(beeped && r > l, "the beep ahead on the right, at %g and %g", l * gain, r * gain);
    sc_audio_silence(&a);
    // Loud enough to clip.
    a.crowd_volume = 100;
    sc_audio_render(&a, out, 64);
    bool clipped = false, within = true;
    for (int i = 0; i < 128; i++) {
        clipped = clipped || fabsf(out[i]) == 1;
        within = within && fabsf(out[i]) <= 1;
    }
    CHECK(clipped && within, "clipped to -1...1");
    sc_audio_free(&a);
}

/// A short, asymmetric loop makes skipped, repeated or interpolated samples visible in either channel.
static void the_front_ends_music(void) {
    sc_audio a;
    sc_audio_init(&a);
    static const float loop[] = {0.25f, -0.5f, 0.125f, 0.5f, -0.25f};
    float source[5], out[2 * 13];
    memcpy(source, loop, sizeof source);
    CHECK(!sc_audio_set_music(&a, NULL, 5) && !sc_audio_set_music(&a, source, 0), "music requires a nonempty buffer");
    CHECK(sc_audio_set_music(&a, source, 5), "a loop before startup");
    memset(source, 0, sizeof source);
    sc_audio_set_output(&a, SC_AUDIO_OFF);
    sc_audio_groove_at(&a, 90, true, 1);
    CHECK(!a.started && a.music, "Off keeps the selection without starting the mixer");

    sc_audio_set_output(&a, SC_AUDIO_HEADPHONES);
    sc_audio_start(&a);
    CHECK(!sc_audio_set_music(&a, source, 5) && !a.groove[0], "the chosen music replaces the beat slices for this launch");
    sc_audio_groove_at(&a, 45, false, 0);
    sc_audio_render(&a, out, 2);
    sc_audio_palette shapes = package_palette(1);
    sc_audio_set_palette(&a, &shapes);
    sc_audio_groove_at(&a, 180, true, 1);
    sc_audio_render(&a, out + 4, 11);
    bool exact = true;
    for (int f = 0; f < 13; f++) {
        float sample = loop[f % 5] * SC_AUDIO_GROOVE_VOLUME;
        exact = exact && out[2 * f] == sample && out[2 * f + 1] == sample;
    }
    CHECK(exact && a.groove_player.position == 3 && a.groove_rate == 1 && !a.groove[0], "music wraps at its own rate across beats and palettes");

    sc_audio_play_cue(&a, SC_CUE_POP);
    sc_audio_render(&a, out, 2);
    float mixed = loop[4] * SC_AUDIO_GROOVE_VOLUME + a.cues[SC_CUE_POP]->samples[1] * SC_AUDIO_CUE_VOLUME;
    CHECK(out[2] == mixed && out[3] == mixed, "the pop and the music share the mix");
    sc_audio_mute_music(&a, true);
    sc_audio_render(&a, out, 2);
    float pop = a.cues[SC_CUE_POP]->samples[3] * SC_AUDIO_CUE_VOLUME;
    CHECK(out[2] == pop && out[3] == pop, "without the music only the pop is heard");
    sc_audio_mute_music(&a, false);
    sc_audio_render(&a, out, 1);
    CHECK(out[0] == loop[2] * SC_AUDIO_GROOVE_VOLUME + a.cues[SC_CUE_POP]->samples[4] * SC_AUDIO_CUE_VOLUME && a.groove_player.position == 3,
          "and it is back at the place that it would have come to");
    sc_audio_set_output(&a, SC_AUDIO_OFF);
    sc_audio_groove_at(&a, 90, true, 2);
    sc_audio_render(&a, out, 2);
    CHECK(out[0] == 0 && out[1] == 0 && out[2] == 0 && out[3] == 0 && !a.groove_player.sound, "Off silences both players");
    sc_audio_set_output(&a, SC_AUDIO_SPEAKERS);
    sc_audio_groove_at(&a, 100, false, 2);
    sc_audio_render(&a, out, 2);
    CHECK(out[0] == loop[0] * SC_AUDIO_GROOVE_VOLUME && a.groove_player.position == 2, "re-enabling sound starts the same loop");
    sc_audio_silence(&a);
    sc_audio_groove_at(&a, 120, false, 0);
    sc_audio_render(&a, out, 1);
    CHECK(out[0] == loop[0] * SC_AUDIO_GROOVE_VOLUME && a.groove_player.position == 1, "a new game restarts the selected loop");
    sc_audio_free(&a);
}

static void changing_songs(void) {
    sc_audio a;
    sc_audio_init(&a);
    enum { fade = SC_AUDIO_RATE / 100, length = fade + 8 };
    float loop[length], out[2 * length];
    for (int i = 0; i < length; i++) {
        loop[i] = 0.25f;
    }
    CHECK(!sc_audio_rotate_music(&a, length) && sc_audio_set_music(&a, loop, length), "rotation requires a loop");
    if (!sc_audio_rotate_music(&a, length)) {
        CHECK(false, "reserve the second loop");
        sc_audio_free(&a);
        return;
    }
    sc_audio_groove_at(&a, 110, false, 0);
    sc_audio_render(&a, out, length);
    CHECK(a.rotation.remaining == length && out[2 * length - 1] == 0.25f * SC_AUDIO_GROOVE_VOLUME,
          "a late producer leaves the current phrase playing");
    for (int i = 0; i < length; i++) {
        a.rotation.next[i] = -0.25f;
    }
    a.rotation.ready = true;
    sc_audio_render(&a, out, 3);
    sc_audio_set_output(&a, SC_AUDIO_OFF);
    sc_audio_render(&a, out, length);
    CHECK(a.rotation.remaining == length - 3 && a.rotation.ready && out[0] == 0, "muting pauses the playlist");
    sc_audio_set_output(&a, SC_AUDIO_SPEAKERS);
    sc_audio_groove_at(&a, 75, true, 1);
    sc_audio_palette shapes = package_palette(1);
    sc_audio_set_palette(&a, &shapes);
    CHECK(a.groove_player.position == 3, "the same song resumes through a palette change");
    sc_audio_render(&a, out, length);
    bool smooth = true;
    for (int i = 0; i < fade; i++) {
        float expected = 0.25f * (float)(fade - i - 1) / fade * SC_AUDIO_GROOVE_VOLUME;
        smooth = smooth && fabsf(out[2 * (5 + i)] - expected) < 1e-6f;
    }
    int gap = 5 * SC_AUDIO_RATE - 3;
    CHECK(smooth && !a.rotation.ready && a.groove_player.position == 0 && a.rotation.gap_remaining == gap && out[2 * length - 1] == 0,
          "the final 10 ms fade out before the five-second gap");
    sc_audio_set_output(&a, SC_AUDIO_OFF);
    sc_audio_render(&a, out, length);
    CHECK(a.rotation.gap_remaining == gap, "mute pauses the gap between songs");
    sc_audio_set_output(&a, SC_AUDIO_SPEAKERS);
    sc_audio_groove_at(&a, 75, true, 2);
    sc_audio_play_cue(&a, SC_CUE_POP);
    sc_audio_render(&a, out, length);
    bool heard = false;
    for (int i = 0; i < 2 * length; i++) {
        heard = heard || out[i] != 0;
    }
    CHECK(heard && a.rotation.gap_remaining == gap - length && a.groove_player.position == 0,
          "game cues play during the gap without advancing the new song");
    sc_audio_free(&a);
}

/// A session whose assisted shot at the featured fan is served: the crowd cheers while the result shows.
static sc_session *served_session(void) {
    for (int64_t seed = 1; seed < 40; seed++) {
        sc_stadium_parameters p = stadium();
        p.seed = seed;
        sc_session *s = malloc(sizeof *s);
        sc_session_init(s, &p);
        while (!sc_ride_live(&s->snapshot) && s->snapshot.tick < 3000) {
            sc_session_advance(s);
        }
        const sc_incident *live = sc_ride_live(&s->snapshot);
        if (live) {
            sc_incident inc = *live;
            ticks(s, inc.start - s->snapshot.tick);
            sc_session_accessible_shot(s);
            while (!s->snapshot.ride.has_last_result && s->snapshot.tick <= inc.end + 2) {
                sc_session_advance(s);
            }
            if (s->snapshot.ride.has_last_result && sc_shot_success(s->snapshot.ride.last_result.result)) {
                return s;
            }
        }
        sc_session_free(s);
        free(s);
    }
    return NULL;
}

/// StadiumSession.voices, after each tick.
static void the_sessions_voices(void) {
    sc_stadium_parameters p = stadium();
    sc_session *s = malloc(sizeof *s);
    sc_session_init(s, &p);
    sc_audio a;
    sc_audio_init(&a);
    sc_audio_palette shapes = package_palette(1);
    sc_audio_set_palette(&a, &shapes);
    bool listened = true, beeped = false, grooved = true, cued = false, quiet = true, bed = true;
    int beats = 0, groans = 0;
    float volume = 0, level = (float)shapes.levels[SC_AUDIO_CROWD];
    for (int t = 0; t < 2400; t++) {
        sc_session_advance(s);
        int next = a.next_cue;
        sc_audio_voices(&a, s);
        // The bed: toward 0.55 of its level while a successful result shows, else 0.15 of that.
        bool showing = sc_ride_showing_result(&s->snapshot, &s->parameters), success = s->snapshot.ride.has_last_result &&
                                                                                          sc_shot_success(s->snapshot.ride.last_result.result);
        groans += showing && !success;
        float to = (showing && success ? 1.0f : 0.15f) * 0.55f * level - volume;
        volume += to < -0.05f ? -0.05f : to > 0.05f ? 0.05f : to;
        bed = bed && a.crowd_volume == volume;
        sc_pinhole c = sc_session_camera(s);
        sc_v3f f = sc_pinhole_forward(&c);
        float flat = sqrtf(f.x * f.x + f.z * f.z);
        listened = listened && same_v3(a.listener, c.position) && (flat <= 0.0001f || same_v3(a.forward, sc_v3f_make(f.x / flat, 0, f.z / flat)));
        const sc_incident *live = sc_ride_live(&s->snapshot);
        int beeping = 0;
        for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
            const sc_audio_beeper *b = &a.beepers[i];
            if (b->voice.playing) {
                beeping++;
                bool his = live && b->figure == live->figure && same_v3(b->at, sc_scene(sc_figure_head(&s->game.figures[live->figure])));
                beeped = beeped || his;
                quiet = quiet && his;
            }
        }
        quiet = quiet && beeping == (live ? 1 : 0);
        if (s->snapshot.ride.beat) {
            beats++;
            grooved = grooved && a.groove_player.sound == a.groove[sc_groove_segment(s->snapshot.ride.beat_phase >> 16)] &&
                      a.groove_player.position == 0 && a.groove_rate == sc_groove_rate(sc_fixed_to_double(s->snapshot.ride.tempo));
        }
        int cues[64];
        int n = sc_audio_cues(s->snapshot.ride.events, s->snapshot.ride.event_count, s->snapshot.ride.whaley.events, s->snapshot.ride.whaley.event_count, cues, 64);
        bool these = a.next_cue == next + n;
        for (int i = 0; i < n && i < SC_AUDIO_CUE_PLAYERS; i++) {
            int k = n - 1 - i, player = (next + k) % SC_AUDIO_CUE_PLAYERS;
            these = these && a.cue_players[player].sound == a.cues[cues[k]];
        }
        cued = cued || (n > 0 && these);
        if (n > 0 && !these) {
            CHECK(false, "tick %d's %d cues on the players in turn", s->snapshot.tick, n);
        }
    }
    CHECK(listened, "the listener at the camera, facing its level look");
    CHECK(bed && groans > 0, "the bed tick by tick, quiet while %d ticks of a failure show", groans);
    CHECK(beeped && quiet, "the live fan's beeper at his head, and no other");
    CHECK(beats > 0 && grooved, "the groove on each of %d beats: its slice, at the tempo's rate", beats);
    CHECK(cued, "each tick's cues, on the players in turn");
    CHECK(a.crowd_volume == 0.15f * 0.55f * (float)shapes.levels[SC_AUDIO_CROWD] || fabsf(a.crowd_volume - 0.15f * 0.55f * (float)shapes.levels[SC_AUDIO_CROWD]) < 1e-6f,
          "the bed at 0.15 of Shapes' (%g)", a.crowd_volume);
    sc_audio_free(&a);
    sc_session_free(s);
    free(s);
    // While a successful result shows, the crowd cheers: the bed climbs to 0.55 of its level.
    sc_session *won = served_session();
    CHECK(won != NULL, "a served shot in the first forty seeds");
    if (won) {
        sc_audio_init(&a);
        sc_audio_set_output(&a, SC_AUDIO_SPEAKERS);
        bool cheering = true, climbing = true;
        for (int t = 0; t < 14; t++) {
            float before = a.crowd_volume;
            cheering = cheering && sc_ride_showing_result(&won->snapshot, &won->parameters);
            sc_audio_voices(&a, won);
            float want = before + 0.05f < 0.55f ? before + 0.05f : 0.55f;
            climbing = climbing && fabsf(a.crowd_volume - want) < 1e-6f;
            sc_session_advance(won);
        }
        CHECK(cheering && climbing && fabsf(a.crowd_volume - 0.55f) < 1e-6f, "the crowd cheers the served shot: the bed up to 0.55 (%g)", a.crowd_volume);
        sc_audio_free(&a);
        sc_session_free(won);
        free(won);
    }
}

void test_sound_mixer(void) {
    the_players_as_the_engine_runs_them();
    the_distance_model_and_the_panner();
    the_frames_rendered();
    the_front_ends_music();
    changing_songs();
    the_sessions_voices();
}

// MARK: The Swift

#define AUDIO_FILE "Sources/StadiumKit/Model/StadiumAudio.swift"
#define PALETTE_FILE "Sources/StadiumKit/Model/AudioPalette.swift"
#define SESSION_FILE "Sources/StadiumKit/Model/StadiumSession.swift"
#define RIG_FILE "Sources/StadiumKit/Model/RideRig.swift"
#define VIEWS_FILE "Sources/StadiumKit/Views/StadiumViews.swift"
#define ROLE_FILE "Sources/StadiumKit/Skin/SkinRole.swift"
#define PORT_FILE "Engine/presentation/src/audio.c"

void test_sound_pins(void) {
    static const swift_pin pins[] = {
        {AUDIO_FILE, "enum AudioOutput:", "80b968b8b77c4473ab642462bf6a3af0aef23939a57c581716951d579352cb95"},
        {AUDIO_FILE, "enum Groove {", "50a390c6d939973a534ab145b07640f49948ed9013c2a61ef08a42437130345e"},
        {AUDIO_FILE, "    static func cues(", "be89633bb740a44349c7488f4531dcc472ede9550351c12d2d5faf2e2e9603d6"},
        {AUDIO_FILE, "    enum Cue: CaseIterable", "3de350f3252f82995301ed204fe4b287e96be44d492568cfaa158d47ed6ef262"},
        {AUDIO_FILE, "    var output: AudioOutput = .headphones {", "ec898f6680e34702b2ad38e8b55caeeb29a1379698a30065d14d3ed2e910ba94"},
        {AUDIO_FILE, "    var palette: AudioPalette = .baseline {", "a51ba1a98f4784458b6b2c3da5ccdec026a8696bebd70f54280608aa79cc2c7e"},
        {AUDIO_FILE, "    private var algorithm:", "2dae3cd2399bfe4ca0edbfeca6321339f776b1860f7d9aa511e516c3736352f7"},
        {AUDIO_FILE, "    private func startIfNeeded() -> Bool {", "0caed8133183636081ad2be8f4fc54b008a7b2e601fdb0aa9dde0875d5a675ae"},
        {AUDIO_FILE, "    private func spatialPlayer()", "15e46be1e722a7ecb6dc33531e0d9cc2c41f5ffa9cbfb88e0eb454bd9293deb7"},
        {AUDIO_FILE, "    private func face(", "05c470244c3bc1c5c5e4e2312a911058c9fdf2fa79820d01f1ea695670405342"},
        {AUDIO_FILE, "    func update(listener", "3c7de9d91addef9eb17be3d54b2e60a8b97822c6f245e8947fbea8991486aff2"},
        {AUDIO_FILE, "    func beeps(listener", "3316c6ccba0f3506aad61742d2bb15c5995bddd402bb7036e0d0b449eb19ddbe"},
        {AUDIO_FILE, "    func groove(tempo", "62331b3d43385f85d1b91b14e610f60f3c5a0a5e6a0dbafa8325940849ae94ea"},
        {AUDIO_FILE, "    func cue(_ cue: Cue) {", "c1e1709ed0320e6447acdc7d94c89bbabb4da02b89cbecc1489c595915ff7224"},
        {AUDIO_FILE, "    func silence() {", "25e7940e7d259313c0b1dc75392eb92b46d4deff39a3613f8013aeb438839087"},
        {AUDIO_FILE, "    private static func make(", "e63631188e602d5ed93ad8ab0c376acb1cdbe02dcec0ef859c34b56266b0515a"},
        {AUDIO_FILE, "    private static func white(", "64bdcdd6ad4414a4bf1581723090129e0ba240be3d769b1eef946625b82dfda3"},
        {AUDIO_FILE, "    static func beep(", "642b15fdba04ead18bcf23e23bd313e4246be8fe9b3a0e67152e02aa242dfca0"},
        {AUDIO_FILE, "    static func crowd(", "f3787d20946e28c3717fe9c5c5e95cf03ab305cb600b21fdbcd8514d8337998c"},
        {AUDIO_FILE, "    static func groove(format", "c7c3e04b9254968833f8f365ddf5582918ea3b88b0f597ca7b2db64f498d5cea"},
        {AUDIO_FILE, "    private static func glide(", "b8259583f0cce4fd98d9fa25f5bedc19024603906e4324358463be337f08d1f4"},
        {AUDIO_FILE, "    static func cue(_ cue: Cue, format", "40f74730a3130d73a2ed879e682300b13a5b6f6206ce51cd6e0911f5d4882ecf"},
        {PALETTE_FILE, "struct AudioPalette: Equatable, Sendable {", "4987f3302bc2922e8cb911bbd266a8c82e4cad1a1665e88039d327c95adf06e2"},
        {SESSION_FILE, "    private func voices() {", "685135cfe9440b89a0d028c63d4c2f5f73457e39ffa3cab1a2502897d69b7535"},
        {SESSION_FILE, "    var audioOutput: AudioOutput {", "0f8da722694f9089f2a5e89e2cadd28d4919e724380397ac35bc5bda69bc9241"},
        {SESSION_FILE, "    func stop() {", "f7c912d16c3b9b04c21214bb701e5624f94f0c2d88fdd1fea54d3cb643e7eeab"},
        {RIG_FILE, "    static func beatIndex(", "65bc38fc01111fa490bca0f5703bdab08d32b4789bca86aff7682fc78db3e5bf"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
    // The reference's values are the port's own array, so these are made where they are checked.
    const swift_value values[] = {
        {AUDIO_FILE, "        groovePlayer.volume = %g\n", {SC_AUDIO_GROOVE_VOLUME}},
        {AUDIO_FILE, "        for _ in 0..<%d {", {SC_AUDIO_CUE_PLAYERS}},
        {AUDIO_FILE, "            p.volume = %g\n", {SC_AUDIO_CUE_VOLUME}},
        {AUDIO_FILE, "        p.volume = %g\n", {SC_AUDIO_BEEPER_VOLUME}},
        {AUDIO_FILE, "        distance.referenceDistance = %g          // Full volume at the front row.", {SC_AUDIO_REFERENCE_DISTANCE}},
        {AUDIO_FILE, "        distance.maximumDistance = %g\n", {SC_AUDIO_MAXIMUM_DISTANCE}},
        {AUDIO_FILE, "        distance.rolloffFactor = %g\n", {SC_AUDIO_ROLLOFF}},
        {AUDIO_FILE, "        crowdPlayer.volume += max(-%g, min(%g, max(0, min(1, crowd)) * %g * bed - crowdPlayer.volume))\n",
         {SC_AUDIO_CROWD_STEP, SC_AUDIO_CROWD_STEP, SC_AUDIO_CROWD_SHARE}},
        {AUDIO_FILE, "    private let format = AVAudioFormat(standardFormatWithSampleRate: 44_%d, channels: 1)!", {SC_AUDIO_RATE - 44000}},
        {AUDIO_FILE, "    static let steps = %d\n", {SC_GROOVE_STEPS}},
        {AUDIO_FILE, "        for b in 0..<%d {", {SC_GROOVE_BEATS}},
        {PALETTE_FILE, "        .audioBeat: (%g, %g), .audioCrowd: (%g, %g), .audioRequest: (%g, %g),",
         {sc_audio_reference_pitch[SC_AUDIO_BEAT], sc_audio_reference_level[SC_AUDIO_BEAT], sc_audio_reference_pitch[SC_AUDIO_CROWD],
          sc_audio_reference_level[SC_AUDIO_CROWD], sc_audio_reference_pitch[SC_AUDIO_REQUEST], sc_audio_reference_level[SC_AUDIO_REQUEST]}},
        {PALETTE_FILE, " .audioContact: (%g, %g), .audioDecision: (%g, %g),",
         {sc_audio_reference_pitch[SC_AUDIO_CONTACT], sc_audio_reference_level[SC_AUDIO_CONTACT], sc_audio_reference_pitch[SC_AUDIO_DECISION],
          sc_audio_reference_level[SC_AUDIO_DECISION]}},
        {PALETTE_FILE, "        .audioActivity: (%g, %g),", {sc_audio_reference_pitch[SC_AUDIO_ACTIVITY], sc_audio_reference_level[SC_AUDIO_ACTIVITY]}},
    };
    swift_check_values(values, (int)(sizeof values / sizeof values[0]));
    static const literal_pair pairs[] = {
        {AUDIO_FILE, "    static func rate(bpm", PORT_FILE, "float sc_groove_rate("},
        {AUDIO_FILE, "    private func face(", PORT_FILE, "static void face("},
        {AUDIO_FILE, "    static func beep(", PORT_FILE, "bool sc_audio_beep("},
        {AUDIO_FILE, "    static func crowd(", PORT_FILE, "bool sc_audio_crowd("},
        {AUDIO_FILE, "    static func groove(format", PORT_FILE, "bool sc_audio_groove("},
        {AUDIO_FILE, "    private static func glide(", PORT_FILE, "static double glide_body("},
        {AUDIO_FILE, "    static func cue(_ cue: Cue, format", PORT_FILE, "bool sc_audio_cue("},
        {PALETTE_FILE, "    func tone(", PORT_FILE, "static bool voiced("},
        {PALETTE_FILE, "    init(skin: ResolvedSkin?) {", PORT_FILE, "sc_audio_palette sc_audio_palette_make("},
        {SESSION_FILE, "    private func voices() {", PORT_FILE, "void sc_audio_voices("},
    };
    swift_literal_parity(pairs, (int)(sizeof pairs / sizeof pairs[0]));
    // The groove's drums and line, as the Swift lists them.
    char line[512];
    int at = snprintf(line, sizeof line, "    static let kicks: Set<Int> = [");
    for (int i = 0; i < 9; i++) {
        at += snprintf(line + at, sizeof line - (size_t)at, "%s%d", i ? ", " : "", sc_groove_kicks[i]);
    }
    snprintf(line + at, sizeof line - (size_t)at, "]");
    CHECK(swift_occurrences(AUDIO_FILE, line) == 1, "the kicks: %s", line);
    snprintf(line, sizeof line, "    static let snares: Set<Int> = [%d, %d, %d, %d]", sc_groove_snares[0], sc_groove_snares[1], sc_groove_snares[2], sc_groove_snares[3]);
    CHECK(swift_occurrences(AUDIO_FILE, line) == 1, "the snares");
    snprintf(line, sizeof line, "    static let ghosts: Set<Int> = [%d, %d]", sc_groove_ghosts[0], sc_groove_ghosts[1]);
    CHECK(swift_occurrences(AUDIO_FILE, line) == 1, "the ghosts");
    for (int half = 0; half < 2; half++) {
        at = snprintf(line, sizeof line, "        ");
        for (int i = 0; i < 8; i++) {
            const sc_groove_note *n = &sc_groove_bass[half * 8 + i];
            at += snprintf(line + at, sizeof line - (size_t)at, "%s(%d, %d, %.2f),", i ? " " : "", n->step, n->length, n->hz);
        }
        CHECK(swift_occurrences(AUDIO_FILE, line) == 1, "the bass line's %s half", half ? "second" : "first");
    }
    CHECK(swift_occurrences(AUDIO_FILE, "    static let tempo = 90.0") == 1 && SC_GROOVE_TEMPO == 90.0, "the groove's own tempo");
    CHECK(swift_occurrences(AUDIO_FILE, "        var noise: UInt32 = 0x9E37_79B9") == 1, "the noise's seed");
    CHECK(swift_occurrences(AUDIO_FILE, "        noise = noise &* 1_664_525 &+ 1_013_904_223") == 1, "the noise's congruence");
    // The cues' and outputs' names, the roles' raw values.
    CHECK(swift_occurrences(AUDIO_FILE, "    enum Cue: CaseIterable { case bloop, swell, pop, boing, boingOnBeat, lock, hotDog, bun, mustard, cheer, groan }") == 2,
          "the cues in order, in both of the Swift's StadiumAudio");
    for (int o = 0; o < SC_AUDIO_OUTPUTS; o++) {
        char want[96];
        snprintf(want, sizeof want, " = \"%s\"", sc_audio_output_names[o]);
        CHECK(swift_occurrences(AUDIO_FILE, want) == 1, "the output %s", sc_audio_output_names[o]);
    }
    CHECK(swift_occurrences(ROLE_FILE, "    case audioBeat = \"audio.beat\", audioCrowd = \"audio.crowd\", audioRequest = \"audio.request\", audioContact = \"audio.contact\"") == 1 &&
              swift_occurrences(ROLE_FILE, "    case audioDecision = \"audio.decision\", audioActivity = \"audio.activity\"") == 1,
          "the audio roles' raw values");
    // Where the session voices and counts, and where the palette and the output come from.
    CHECK(swift_occurrences(SESSION_FILE, "        refreshMenu()\n        voices()\n    }") == 1, "voices after every tick");
    CHECK(swift_occurrences(SESSION_FILE, "        cuesVoiced = 0") == 1, "a new game counts again");
    CHECK(swift_occurrences(SESSION_FILE, "        audio.palette = AudioPalette(skin: skin)") == 1, "the package's palette");
    CHECK(swift_occurrences(SESSION_FILE, "    private var outputChosen: AudioOutput = .headphones") == 1, "Headphones until chosen");
    CHECK(swift_occurrences(VIEWS_FILE, "                Picker(selection: Binding(get: { session.audioOutput }, set: { session.audioOutput = $0 })) {") == 1 &&
              swift_occurrences(VIEWS_FILE, "                    Label(\"Sound\", systemImage: \"speaker.wave.2\")") == 1 &&
              swift_occurrences(VIEWS_FILE, "                Button(\"Play again\", systemImage: \"arrow.counterclockwise\") { session.playAgain() }") == 1,
          "the menu's last section: Play again and the Sound");
}
