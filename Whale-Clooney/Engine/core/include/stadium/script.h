// StadiumScript in C: the scripted hands that sample game state before each tick, and the input schedules the
// fixtures and the stadium command record. The fixtures check that these hands still produce their recorded inputs.

#ifndef STADIUM_SCRIPT_H
#define STADIUM_SCRIPT_H

#include "stadium/game.h"
#include "stadium/record.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SC_SCRIPT_RIDE_TICKS 2400
#define SC_SCRIPT_VARIANT_TICKS 1300
#define SC_SCRIPT_BALK_TICKS 3700
#define SC_SCRIPT_REPEAT_TICKS 6000
#define SC_SCRIPT_WHALEY_TICKS 2400
#define SC_SCRIPT_WHALEY_VARIANT_TICKS 700

// MARK: The ride's hand

typedef enum sc_hand_kind {
    SC_HAND_RIDE = 0,
    SC_HAND_RIGHT,
    SC_HAND_WRONG,
    SC_HAND_EARLY,
    SC_HAND_CANCEL,
    SC_HAND_NONE,
    SC_HAND_KIND_COUNT
} sc_hand_kind;

const char *sc_hand_kind_name(int kind);
/// -1 for an unknown name.
int sc_hand_kind_parse(const char *name);

/// Seeds are the first at or above the stadium seed that produce each expected result.
typedef struct sc_script_variant {
    int kind;
    int64_t seed;
    int result;
} sc_script_variant;

#define SC_SCRIPT_VARIANT_COUNT 5
extern const sc_script_variant sc_script_variants[SC_SCRIPT_VARIANT_COUNT];
/// The variant for a hand kind, or NULL.
const sc_script_variant *sc_script_variant_for(int kind);

typedef struct sc_hand {
    int kind, stage, at;
    sc_fixed x, y;
    int dolls, pumps, wheel_index;
} sc_hand;

void sc_hand_init(sc_hand *h, int kind);
sc_input sc_hand_input(sc_hand *h, const sc_game *g, int t);

// MARK: The pitcher's hand

typedef enum sc_pitcher_kind {
    SC_PITCH_PLATE = 0,
    SC_PITCH_BASE,
    SC_PITCH_PICKOFF,
    SC_PITCH_WILD,
    SC_PITCH_DROP,
    SC_PITCH_HOLD,
    /// "self": the minimum flick toward the eye, so the pitcher can pick up the settled ball.
    SC_PITCH_OWN,
    SC_PITCH_CANCEL,
    SC_PITCH_KIND_COUNT
} sc_pitcher_kind;

const char *sc_pitcher_kind_name(int kind);
int sc_pitcher_kind_parse(const char *name);

#define SC_BALK_STORY_KIND SC_PITCH_PLATE
#define SC_BALK_STORY_SEED ((int64_t)20261101)

typedef struct sc_balk_variant {
    int kind, outcome;
} sc_balk_variant;

#define SC_BALK_VARIANT_COUNT 7
extern const sc_balk_variant sc_balk_variants[SC_BALK_VARIANT_COUNT];

/// Spawn above the ball to clear the wheels, then carry the bubble onto it.
typedef struct sc_pitcher_hand {
    int kind, stage, at;
    sc_fixed x, y;
    bool has_flick;
    sc_fixed flick_ux, flick_uy, flick_per_tick;
    int step_index;
} sc_pitcher_hand;

void sc_pitcher_hand_init(sc_pitcher_hand *h, int kind);
sc_input sc_pitcher_hand_input(sc_pitcher_hand *h, const sc_game *g, int t);

// MARK: The Whaley hand

typedef enum sc_whaley_kind {
    SC_WHALEY_STORY = 0,
    /// Landing without carrying does not trigger the zoom needed to share the bubble.
    SC_WHALEY_LAND,
    SC_WHALEY_LIFT,
    SC_WHALEY_PUSH,
    SC_WHALEY_MIDDLE,
    SC_WHALEY_RELEASE,
    SC_WHALEY_FLAME,
    SC_WHALEY_ONCE,
    SC_WHALEY_NONE,
    SC_WHALEY_KIND_COUNT
} sc_whaley_kind;

const char *sc_whaley_kind_name(int kind);

#define SC_WHALEY_MAX_ACTS 8

/// Drives a held bubble against the native game on the Jumbotron; needs live native observations.
typedef struct sc_whaley_hand {
    int kind, stage, at;
    sc_fixed x, y;
    int side;
    int act_count;
    int acts[SC_WHALEY_MAX_ACTS];
    int step, jumps, room, flame_side, still;
    sc_fixed last_x;
} sc_whaley_hand;

void sc_whaley_hand_init(sc_whaley_hand *h, int kind);
bool sc_whaley_hand_is_done(const sc_whaley_hand *h);
sc_input sc_whaley_hand_input(sc_whaley_hand *h, const sc_game *g, int t);

// MARK: Schedules

/// One repeat-toggle run: the toggles and parks at their ticks.
typedef struct sc_repeat_run {
    const char *kind;
    int toggle_count;
    int toggle_ticks[3];
    int toggle_states[3];
    int park_count;
    int park_ticks[3];
    bool park_on[3];
    int ticks;
} sc_repeat_run;

#define SC_REPEAT_RUN_COUNT 8
extern const sc_repeat_run sc_repeat_runs[SC_REPEAT_RUN_COUNT];

/// Inputs carrying only toggles, parks and Done at their ticks. Free with sc_inputs_free.
sc_input *sc_script_repeat_inputs(const sc_repeat_run *run, const int *dones, int done_count, int ticks);
/// The ride hand's inputs; ticks < 0 picks the default for the kind.
sc_input *sc_script_inputs(int kind, const sc_stadium_parameters *p, int ticks, int *count);
sc_input *sc_script_pitcher_inputs(int kind, const sc_stadium_parameters *p, int ticks);
void sc_inputs_free(sc_input *inputs, int count);

/// The stadium parameters with the variant's seed, or the balk story's.
void sc_script_variant_parameters(const sc_script_variant *v, const sc_stadium_parameters *base, sc_stadium_parameters *out);
void sc_script_balk_parameters(const sc_stadium_parameters *base, sc_stadium_parameters *out);

/// Moves (x, y) up to step points toward (tx, ty).
void sc_script_toward(sc_fixed x, sc_fixed y, sc_fixed tx, sc_fixed ty, sc_fixed step, sc_fixed *ox, sc_fixed *oy);

#ifdef __cplusplus
}
#endif

#endif
