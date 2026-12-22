// CrowdCore in C: the stands and their figures, the framing camera, relative aiming, the crowd's states,
// fan thoughts and the hot dog's ray test. Matches the Swift module and python/whaley_tools/stadium/crowd.py.

#ifndef STADIUM_CROWD_H
#define STADIUM_CROWD_H

#include "stadium/base.h"

#ifdef __cplusplus
extern "C" {
#endif

// MARK: Stands

typedef struct sc_figure {
    sc_fixed x, base, z, head_y, torso_y, head_r, torso_r;
} sc_figure;

static inline sc_vec3 sc_figure_head(const sc_figure *f) { return sc_v3(f->x, f->head_y, f->z); }
static inline sc_vec3 sc_figure_torso(const sc_figure *f) { return sc_v3(f->x, f->torso_y, f->z); }
static inline sc_vec3 sc_figure_seat(const sc_figure *f) { return sc_v3(f->x, f->base, f->z); }

/// Encodes as [radius, base].
typedef struct sc_stand_row {
    sc_fixed radius, base;
} sc_stand_row;

#define SC_STANDS_MAX_ROWS 16

typedef struct sc_stands {
    sc_ground centre;
    int row_count;
    sc_stand_row rows[SC_STANDS_MAX_ROWS];
    int seats;
    /// The first seat's bearing; subsequent seats run counterclockwise.
    sc_fixed start;
    sc_fixed head_height, torso_height, head_r, torso_r;
} sc_stands;

/// StandsParameters.stadium.
void sc_stands_stadium(sc_stands *out);
bool sc_stands_equal(const sc_stands *a, const sc_stands *b);
sc_fixed sc_stands_bearing(const sc_stands *s, int seat);
/// Every row's seats in order; returns rows * seats. With a NULL out only counts.
int sc_stands_figures(const sc_stands *s, sc_figure *out, int cap);
static inline void sc_stands_place(const sc_stands *s, int figure, int *row, int *seat) {
    *row = figure / s->seats;
    *seat = figure % s->seats;
}

// MARK: Camera

typedef struct sc_camera_basis {
    sc_vec3 forward, right, up;
} sc_camera_basis;

typedef struct sc_camera {
    sc_vec3 eye;
    /// Tangents of the horizontal and vertical half-fields of view.
    sc_fixed tan_half_h, tan_half_v;
    sc_fixed range;
} sc_camera;

sc_camera_basis sc_camera_basis_looking_at(const sc_camera *c, sc_vec3 target);
bool sc_camera_frames(const sc_camera *c, sc_vec3 point, const sc_camera_basis *b);

// MARK: Relative aiming

typedef enum sc_aim_phase {
    SC_AIM_NONE = 0,
    SC_AIM_BEGAN = 1,
    SC_AIM_MOVED = 2,
    SC_AIM_ENDED = 3,
    /// Cancellation ends the hold without firing.
    SC_AIM_CANCELLED = 4
} sc_aim_phase;

/// Displacement is in screen points with y down; mag indexes the magnification list.
typedef struct sc_aim_input {
    sc_aim_phase phase;
    sc_fixed dx, dy;
    int mag;
} sc_aim_input;

/// Invert fixed-point multiplication so (drag(k, s) * s).raw == k.
sc_fixed sc_aim_drag(int64_t k, sc_fixed sensitivity);
sc_aim_input sc_aim_move(int64_t k_yaw, int64_t k_pitch, sc_fixed sensitivity, int mag);

#define SC_AIM_MAX_MAGNIFICATIONS 8

typedef struct sc_aim_parameters {
    int magnification_count;
    int magnifications[SC_AIM_MAX_MAGNIFICATIONS];
    /// Raw turn units per screen point, indexed by magnification.
    int sensitivity_count;
    sc_fixed sensitivity[SC_AIM_MAX_MAGNIFICATIONS];
    sc_fixed pitch_limit;
} sc_aim_parameters;

/// Yaw and pitch are turns: zero yaw faces +z, positive yaw turns right, positive pitch looks up.
typedef struct sc_scope {
    sc_fixed yaw, pitch;
    bool holding;
    int mag;
} sc_scope;

/// Returns true only on the tick that fires.
bool sc_scope_step(sc_scope *s, const sc_aim_parameters *p, const sc_aim_input *input);
static inline sc_vec3 sc_scope_direction(const sc_scope *s) { return sc_direction(s->yaw, s->pitch); }

// MARK: Thoughts

typedef enum sc_thought_symbol {
    SC_SYMBOL_HOT_DOG = 0,
    SC_SYMBOL_BASEBALL = 1,
    SC_SYMBOL_MUSIC = 2,
    SC_SYMBOL_MUSTARD = 3
} sc_thought_symbol;

static inline bool sc_symbol_requires_hot_dog(int symbol) { return symbol == SC_SYMBOL_HOT_DOG; }
const char *sc_symbol_label(int symbol);
/// One RNG draw per thought so cosmetic variation cannot change replay randomness.
int sc_symbol_draw(sc_rng *rng, int variation, int hot_dog_percent);

#define SC_HOT_DOG_PERCENT 40
#define SC_V6_HOT_DOG_PERCENT 50

/// Raw values; nil is -1 wherever a phase is optional.
typedef enum sc_thought_phase {
    SC_PHASE_SPINNING = 0,
    SC_PHASE_REQUESTING = 1,
    SC_PHASE_WATCHING = 2
} sc_thought_phase;

/// A stopped reel has identical symbols and zero progress.
typedef struct sc_thought_frame {
    int symbol, next_symbol;
    double progress;
    bool spinning;
} sc_thought_frame;

/// The reel spins before start; the final symbol remains visible until end.
typedef struct sc_fan_thought {
    int figure, start, end, spin_ticks;
    int symbol;
} sc_fan_thought;

sc_fan_thought sc_fan_thought_make(int figure, int start, int end, int spin_ticks, int symbol);
/// The phase at a tick, or -1 when the thought is not showing.
int sc_fan_thought_phase(const sc_fan_thought *t, int tick);
/// The reel at a tick; false when the thought is not showing.
bool sc_fan_thought_frame(const sc_fan_thought *t, int tick, sc_thought_frame *out);
bool sc_fan_thought_called_off(const sc_fan_thought *t, int tick, int duration);

// MARK: Crowd

typedef enum sc_crowd_state {
    SC_CROWD_SEATED = 0,
    SC_CROWD_THINKING = 1,
    SC_CROWD_WANTING_HOT_DOG = 2,
    SC_CROWD_WATCHING = 3,
    SC_CROWD_CATCHING = 4,
    SC_CROWD_STRUCK = 5
} sc_crowd_state;

const char *sc_crowd_state_title(int state);

typedef struct sc_crowd_parameters {
    int catch_ticks, strike_ticks, hot_dog_percent;
} sc_crowd_parameters;

static inline sc_crowd_parameters sc_crowd_parameters_stadium(void) {
    sc_crowd_parameters p = {90, 120, SC_V6_HOT_DOG_PERCENT};
    return p;
}

typedef struct sc_crowd {
    sc_crowd_parameters parameters;
    int count;
    int *states;
    int *remaining;
} sc_crowd;

void sc_crowd_init(sc_crowd *c, int count, const sc_crowd_parameters *p);
void sc_crowd_free(sc_crowd *c);
/// Strike and catch reactions override the thought schedule until their timers expire. struck and caught are
/// flags per figure (either may be NULL); phase returns a figure's thought phase or -1.
void sc_crowd_step(sc_crowd *c, const bool *struck, const bool *caught, int (*phase)(void *context, int figure), void *context);

/// Keep field order aligned with Crowd.mix in python/whaley_tools/stadium/crowd.py.
void sc_crowd_digest_mix(sc_digest *d, const int *states, int count);

// MARK: Hot dogs

typedef enum sc_body_part {
    SC_PART_HEAD = 0,
    SC_PART_TORSO = 1
} sc_body_part;

/// Requires a unit direction; returns false for a miss. The miss vector is measured directly, because subtracting
/// large squared distances loses precision in 16.16 arithmetic.
bool sc_ray_sphere(sc_vec3 origin, sc_vec3 direction, sc_vec3 centre, sc_fixed radius, sc_fixed *distance);

typedef struct sc_hit {
    int figure;
    int part;
    sc_fixed distance;
} sc_hit;

/// The nearest head or torso along the ray, each grown by `grow`; ties favour the lower figure index, then the head.
/// skip flags figures to ignore and may be NULL. Returns false for a miss.
bool sc_first_hit(sc_vec3 origin, sc_vec3 direction, const sc_figure *figures, int count, sc_fixed grow, const bool *skip, sc_hit *out);

#ifdef __cplusplus
}
#endif

#endif
