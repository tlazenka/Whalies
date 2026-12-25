// WhaleKartCore in C: the kart, its ring track, the two can-rope models, the world that steps them and the
// demo script. Matches the Swift module and python/whaley_tools/stadium/kart.py bit for bit.

#ifndef STADIUM_KART_H
#define STADIUM_KART_H

#include "stadium/base.h"

#ifdef __cplusplus
extern "C" {
#endif

// Capacities. Recordings beyond them are refused when decoded rather than silently cut.
#define SC_KART_MAX_HITCHES 8
#define SC_KART_MAX_CANS_PER_STRING 16
#define SC_KART_MAX_CANS (SC_KART_MAX_HITCHES * SC_KART_MAX_CANS_PER_STRING)
#define SC_TRACK_MAX_POINTS 256
/// The points of the stadium's ring track (KartParameters.stadium and the ride's ring).
#define SC_KART_STADIUM_RING_POINTS 64

typedef struct sc_kart_parameters {
    /// Hitch offsets are metres right of the kart axis; left is negative.
    int hitch_count;
    sc_fixed hitches[SC_KART_MAX_HITCHES];
    /// Cans per string, ordered from the hitch outward.
    int cans;
    sc_fixed segment, can_radius, hitch_offset, dt, gravity, damping, ground_friction, taut_eps;
    int iterations;
    sc_fixed toss_up;
    int airborne_ticks;
    sc_fixed cruise_speed, accel, decel;
    /// Pure pursuit uses a lookahead distance in metres and a steerGain of 1/pi for turns.
    sc_fixed lookahead, steer_gain, yaw_max, road_half;
    int track_count;
    sc_ground track_points[SC_TRACK_MAX_POINTS];
} sc_kart_parameters;

/// Home plate is the origin; +z points to center field and +x to right field.
sc_ground sc_field_centre(void);

/// KartParameters.stadium.
void sc_kart_parameters_stadium(sc_kart_parameters *out);
bool sc_kart_parameters_equal(const sc_kart_parameters *a, const sc_kart_parameters *b);

static inline int sc_kart_can_count(const sc_kart_parameters *p) { return p->hitch_count * p->cans; }
static inline int sc_kart_string_of(const sc_kart_parameters *p, int can) { return can / p->cans; }
static inline int sc_kart_place_of(const sc_kart_parameters *p, int can) { return can % p->cans; }
bool sc_kart_is_right(const sc_kart_parameters *p, int can);

/// Counterclockwise points from start, in fixed-point arithmetic; returns count.
int sc_kart_ring_points(sc_ground centre, sc_fixed radius, int count, sc_fixed start, sc_ground *out);
/// Near and far arcs joined through outward semicircles, starting at the near midpoint (arc must be odd).
/// Returns the number of points (arc * 2 + (turn - 1) * 2); with a NULL out only counts.
int sc_kart_loop_points(sc_ground centre, sc_fixed toward, sc_fixed near, sc_fixed far, sc_fixed span, int arc, int turn,
                        sc_ground *out, int cap);

// MARK: Track

/// Progress is arc length from point zero; side is signed right of the travel direction.
typedef struct sc_track {
    int count;
    sc_ground points[SC_TRACK_MAX_POINTS];
    sc_fixed road_half;
    sc_ground segment[SC_TRACK_MAX_POINTS];
    sc_fixed segment_length[SC_TRACK_MAX_POINTS];
    /// cumulative[i] is the length to point i; the final entry closes the loop.
    sc_fixed cumulative[SC_TRACK_MAX_POINTS + 1];
} sc_track;

typedef struct sc_track_location {
    sc_fixed progress, offset, side;
    int segment;
} sc_track_location;

void sc_track_init(sc_track *t, const sc_ground *points, int count, sc_fixed road_half);
void sc_track_init_parameters(sc_track *t, const sc_kart_parameters *p);
static inline sc_fixed sc_track_total(const sc_track *t) { return t->cumulative[t->count]; }
sc_track_location sc_track_locate(const sc_track *t, sc_fixed x, sc_fixed z);
sc_ground sc_track_point(const sc_track *t, sc_fixed s);
sc_ground sc_track_direction(const sc_track *t, sc_fixed s);

// MARK: Car

typedef struct sc_car {
    sc_fixed x, z;
    /// Turns: zero faces +z; positive turns rotate toward +x.
    sc_fixed heading;
    /// Turns per second.
    sc_fixed yaw_rate;
    sc_fixed speed;
    sc_fixed progress, offset, side;
    int segment;
    bool off_track;
} sc_car;

void sc_car_init(sc_car *c, const sc_kart_parameters *p, const sc_track *t);
bool sc_car_equal(const sc_car *a, const sc_car *b);
static inline sc_vec3 sc_car_position(const sc_car *c) { return sc_v3(c->x, 0, c->z); }
sc_vec3 sc_car_hitch(const sc_car *c, const sc_kart_parameters *p, int string);
/// Car-relative coordinates: dx points right; dz points forward from the rear.
sc_vec3 sc_car_local_to_world(const sc_car *c, const sc_kart_parameters *p, sc_fixed dx, sc_fixed dz);
sc_vec3 sc_car_local_velocity_to_world(const sc_car *c, sc_fixed vx, sc_fixed vz);
void sc_car_world_to_local(const sc_car *c, const sc_kart_parameters *p, sc_fixed wx, sc_fixed wz, sc_fixed *dx, sc_fixed *dz);
/// The demo's pure-pursuit driver.
void sc_car_step(sc_car *c, const sc_kart_parameters *p, const sc_track *t);
/// Steered driving held within railHalf of the centreline; returns whether the rail corrected the car.
bool sc_car_step_steered(sc_car *c, const sc_kart_parameters *p, const sc_track *t, sc_fixed steer, sc_fixed rail_half);

// MARK: Ropes

/// Raw values are the recording's "a" and "b".
typedef enum sc_rope_model {
    SC_ROPE_RULES = 0,
    SC_ROPE_PBD = 1
} sc_rope_model;

const char *sc_rope_model_name(sc_rope_model m);
/// Parses "a" or "b"; returns -1 otherwise.
int sc_rope_model_parse(const char *s);

/// Input is car-relative: dx points right; dz points forward from the rear.
typedef struct sc_rope_input {
    /// Can index, or -1; left-string cans precede right-string cans.
    int held;
    sc_fixed dx, dz;
    bool toss;
    sc_fixed tvx, tvz;
} sc_rope_input;

static inline sc_rope_input sc_rope_input_none(void) {
    sc_rope_input in = {-1, 0, 0, false, 0, 0};
    return in;
}
bool sc_rope_input_equal(const sc_rope_input *a, const sc_rope_input *b);

typedef struct sc_can_state {
    sc_vec3 position;
    bool grounded, held, taut;
} sc_can_state;

typedef struct sc_rope_report {
    int count;
    sc_can_state cans[SC_KART_MAX_CANS];
    /// Segment overstretch, ordered from each hitch outward; zero when slack.
    sc_fixed strain[SC_KART_MAX_CANS];
    /// The only world event: a can lands (clink), by can index.
    int event_count;
    int events[SC_KART_MAX_CANS];
} sc_rope_report;

typedef struct sc_rope {
    sc_rope_model model;
    sc_vec3 pos[SC_KART_MAX_CANS];
    bool taut[SC_KART_MAX_CANS];
    int held;
    // Rules chain
    int air[SC_KART_MAX_CANS];
    sc_vec3 airvel[SC_KART_MAX_CANS];
    // Position-based dynamics
    sc_vec3 prev[SC_KART_MAX_CANS];
    sc_fixed tension[SC_KART_MAX_CANS];
    bool grounded[SC_KART_MAX_CANS];
} sc_rope;

void sc_rope_init(sc_rope *r, sc_rope_model model, const sc_kart_parameters *p, const sc_car *car);
void sc_rope_step(sc_rope *r, const sc_kart_parameters *p, const sc_car *car, const sc_rope_input *input, sc_rope_report *out);

/// Clamp the held can to its string's reach from the hitch.
void sc_kart_reach(const sc_kart_parameters *p, int string, int place, sc_fixed dx, sc_fixed dz, sc_fixed *out_dx, sc_fixed *out_dz);

// MARK: World

typedef struct sc_world_snapshot {
    int tick;
    sc_car car;
    const sc_rope_report *report;
} sc_world_snapshot;

/// The first held can, or -1.
int sc_world_snapshot_held(const sc_world_snapshot *s);

/// Step the rope before the kart; rope forces never feed back into the kart.
typedef struct sc_world {
    sc_kart_parameters parameters;
    sc_rope_model model;
    sc_track track;
    sc_car car;
    sc_rope rope;
    int tick;
    int off_track_ticks;
    sc_rope_report report;
} sc_world;

void sc_world_init(sc_world *w, const sc_kart_parameters *p, sc_rope_model model);
/// The snapshot points at the world's report and stays valid until the next step.
sc_world_snapshot sc_world_step(sc_world *w, const sc_rope_input *input);

/// Keep field order aligned with mix in python/whaley_tools/stadium/kart.py.
void sc_kart_digest_mix(sc_digest *d, const sc_world_snapshot *s);

// MARK: Recordings and the demo

/// Store inputs so the same run can be replayed through either rope model.
typedef struct sc_kart_recording {
    sc_kart_parameters parameters;
    sc_rope_model model;
    int count;
    sc_rope_input *inputs;
} sc_kart_recording;

void sc_kart_recording_free(sc_kart_recording *r);

#define SC_DEMO_TICKS 3600
sc_rope_input sc_demo_input(int t);
/// DemoScript.recording: the parameters given (or the stadium's with NULL) and 3,600 inputs.
void sc_demo_recording(sc_kart_recording *out, sc_rope_model model, const sc_kart_parameters *p);

// MARK: Text

/// TextRenderer.frame: a newly allocated ASCII picture around the kart; the caller frees it.
char *sc_kart_text_frame(const sc_world_snapshot *s, const sc_track *t, int cols, int rows, double metres_per_cell);
/// TextRenderer.status.
void sc_kart_text_status(const sc_world_snapshot *s, char *out, size_t size);

#ifdef __cplusplus
}
#endif

#endif
