// BallgameCore in C: a recorded Marlins 2026 game replayed on a compressed clock. Recorded runs are credited at each
// half-inning's end and recorded errors are spaced evenly within that half; nothing is invented. Matches the Swift
// module and python/whaley_tools/stadium/ballgame.py bit for bit.

#ifndef STADIUM_BALLGAME_H
#define STADIUM_BALLGAME_H

#include "stadium/base.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sc_error_record {
    int inning;
    /// 0 = top, 1 = bottom.
    int half;
    bool charged_to_home;
    const char *fielder;
    /// Index into sc_ballgame_positions, or -1 when unknown.
    int position;
    /// Index into sc_ballgame_kinds.
    int kind;
    bool run_scored;
} sc_error_record;

typedef struct sc_ballgame_record {
    int game_pk;
    const char *date, *away, *home;
    int away_score, home_score;
    /// Each inning is {away runs, home runs}; -1 means the bottom was not played.
    int inning_count;
    const int (*innings)[2];
    int error_count;
    const sc_error_record *errors;
} sc_ballgame_record;

extern const char *const sc_ballgame_kinds[7];
extern const char *const sc_ballgame_positions[9];
#define SC_MARLINS "Miami Marlins"

/// The generated season table (season2026.c).
extern const sc_ballgame_record sc_season2026[];
extern const int sc_season2026_count;

/// The record with this gamePk, or NULL.
const sc_ballgame_record *sc_ballgame_record_find(int game_pk);

#define SC_BALLGAME_MAX_HALVES 64

typedef struct sc_half {
    int inning, half, runs;
} sc_half;

/// The halves played, top then bottom; returns the count. With a NULL out only counts.
int sc_ballgame_halves(const sc_ballgame_record *r, sc_half *out, int cap);
/// The indices of the errors recorded in one half; returns the count.
int sc_ballgame_errors_in(const sc_ballgame_record *r, int inning, int half, int *out, int cap);
void sc_ballgame_score_before(const sc_ballgame_record *r, int half_index, int *away, int *home);
/// The index of a half among the halves played, or -1.
int sc_ballgame_half_index(const sc_ballgame_record *r, int inning, int half);
/// "top of the 2nd"; out holds at least 32 bytes.
void sc_half_inning_title(int inning, int half, char *out, size_t size);
void sc_ballgame_ordinal(int n, char *out, size_t size);

typedef struct sc_ballgame_parameters {
    int half_inning_ticks, break_ticks;
    /// startHalf indexes the halves played; startTick is the tick offset within that half.
    int start_half, start_tick;
} sc_ballgame_parameters;

static inline sc_ballgame_parameters sc_ballgame_parameters_demo(void) {
    sc_ballgame_parameters p = {140, 20, 0, 0};
    return p;
}

typedef enum sc_ballgame_event_kind {
    SC_BALLGAME_START = 0,
    /// index identifies the error in the recorded list.
    SC_BALLGAME_ERROR = 1,
    /// team: 0 = away, 1 = home.
    SC_BALLGAME_RUNS = 2,
    SC_BALLGAME_FINAL = 3,
    SC_BALLGAME_END = 5
} sc_ballgame_event_kind;

typedef struct sc_ballgame_event {
    sc_ballgame_event_kind kind;
    int inning, half;
    int index;
    bool charged_to_home, run_scored;
    int team, count;
    int away, home;
    int errors;
} sc_ballgame_event;

#define SC_BALLGAME_MAX_EVENTS 40

typedef struct sc_ballgame_snapshot {
    int tick, half_index, ticks_into_half, inning, half, away_score, home_score;
    bool over;
    int event_count;
    sc_ballgame_event events[SC_BALLGAME_MAX_EVENTS];
} sc_ballgame_snapshot;

typedef struct sc_ballgame {
    const sc_ballgame_record *record;
    sc_ballgame_parameters parameters;
    int half_count;
    sc_half halves[SC_BALLGAME_MAX_HALVES];
    int tick, half_index, ticks_into_half, away_score, home_score;
    bool over;
    int fired_errors, errors_this_half;
} sc_ballgame;

/// Starts at parameters.startHalf and startTick, matching a replay from the first pitch.
void sc_ballgame_init(sc_ballgame *g, const sc_ballgame_record *record, const sc_ballgame_parameters *parameters);
void sc_ballgame_step(sc_ballgame *g, sc_ballgame_snapshot *out);
/// The current inning and half; keeps the last half after the game ends.
void sc_ballgame_current(const sc_ballgame *g, int *inning, int *half);
static inline bool sc_ballgame_in_play(const sc_ballgame *g) { return !g->over && g->ticks_into_half < g->parameters.half_inning_ticks; }

/// Keep field order aligned with Ballgame.digest_tick in python/whaley_tools/stadium/ballgame.py.
void sc_ballgame_digest_mix(sc_digest *d, const sc_ballgame_snapshot *s);

#ifdef __cplusplus
}
#endif

#endif
