// A whole run's snapshots kept for later inspection: each tick's snapshot with its events, bubbles, crowd and native
// events copied out of the game, so tests can look back at any tick as the Swift tests do with [StadiumSnapshot].

#ifndef STADIUM_TRACE_H
#define STADIUM_TRACE_H

#include "check.h"

typedef struct trace {
    int count;
    sc_snapshot *ticks;
    /// The camera after each step (sc_game_camera), as InterludeTests records it.
    sc_turret_camera *cameras;
} trace;

/// Copies a snapshot's referenced storage so it outlives the game's next step.
sc_snapshot snapshot_keep(const sc_snapshot *s);
void snapshot_release(sc_snapshot *s);

/// Steps a new game through the inputs and keeps every snapshot.
trace trace_run(const sc_stadium_parameters *p, const sc_input *inputs, int count);
/// Steps an existing game, appending to a trace.
void trace_step(trace *t, sc_game *g, const sc_input *input);
void trace_free(trace *t);

/// ThoughtRulesTests.expectThoughtDecisions, fed one snapshot at a time so long replays need not keep them.
typedef struct decisions {
    const char *label;
    int count, served, too_soon, held_fire, wrong;
    int beeps[256];
    bool ok;
    char failure[160];
} decisions;

void decisions_start(decisions *d, const char *label);
void decisions_add(decisions *d, const sc_snapshot *s);
/// Checks the run's final tally against the decisions seen.
void decisions_finish(decisions *d, const sc_ride_tally *last);
void expect_thought_decisions(const trace *t, const char *label);

/// The rules suite's other parts: RepeatTests and BalkTests.
void rules_repeat(void);
void rules_balk(void);

bool has_event(const sc_snapshot *s, int kind);
/// The first event of this kind in a snapshot, or NULL.
const sc_ride_event *find_event(const sc_snapshot *s, int kind);
/// The first tick at or after `from` with an event of this kind, or -1.
int first_with(const trace *t, int kind, int from);
bool events_are(const sc_snapshot *s, const sc_ride_event *want, int count);
/// A fixture's array of sparse inputs; free with sc_inputs_free.
sc_input *fixture_inputs(const sc_json *array, int *count);
/// The digest of one snapshot: equal snapshots mix to the same value.
uint64_t snapshot_digest(const sc_snapshot *s);
bool observation_equal(const sc_whaley_observation *a, const sc_whaley_observation *b);
/// A recording through JSON and back, replayed; the trace of the decoded recording.
trace replay_through_json(const sc_stadium_parameters *p, const sc_input *inputs, int count);

sc_ride_event ev(int kind);
sc_ride_event ev_id(int kind, int id);

#endif
