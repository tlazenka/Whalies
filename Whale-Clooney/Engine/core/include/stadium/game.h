// StadiumGame in C: the ride, the bubbles, the fan thoughts and shots, the pitcher's ball and balk calls, the
// repeat toggle, the Jumbotron's native game exchange, the phone interlude and the water spray. One step per
// 60 Hz tick; the same parameters and inputs give the same snapshots and replay digest as the Swift StadiumGame.
//
// Optional values in Swift are a `has_` flag beside the value, or -1 for an optional index or raw value.

#ifndef STADIUM_GAME_H
#define STADIUM_GAME_H

#include "stadium/base.h"
#include "stadium/crowd.h"
#include "stadium/kart.h"

#ifdef __cplusplus
extern "C" {
#endif

// MARK: Parameters

/// Viewport dimensions are recorded because bubbles and touch input use screen points.
typedef struct sc_picture_parameters {
    sc_fixed width, height;
} sc_picture_parameters;

typedef struct sc_view_parameters {
    sc_fixed behind, up, tan_half_v, yaw_offset, pitch_below, pitch_min, pitch_max, zoom_margin_x, zoom_margin_y, zoom_max, zoom_ease,
        zoom_snap;
} sc_view_parameters;

typedef struct sc_bullpen_cart_parameters {
    sc_fixed wheel_back, wheel_front, wheel_side, wheel_height, wheel_radius, pipe_back, pipe_side, pipe_height;
} sc_bullpen_cart_parameters;

/// Keep bubble dimensions and action timing aligned with WhaleyScene.m and Projectile.m.
typedef struct sc_bubble_parameters {
    sc_fixed image, small_scale, normal_scale;
    int action_ticks, touch_fudge, uses, max_bubbles;
} sc_bubble_parameters;

static inline sc_fixed sc_bubble_small(const sc_bubble_parameters *p) { return sc_mul(p->image, p->small_scale); }

typedef struct sc_hop_parameters {
    int ticks;
    sc_fixed rise, fall;
} sc_hop_parameters;

typedef struct sc_beat_parameters {
    sc_fixed slow_bpm, fast_bpm, window;
    int base_points, streak_cap;
} sc_beat_parameters;

/// lead is reel duration, fit is settled-picture duration, and leniency is the response window.
typedef struct sc_alarm_parameters {
    int first_lo, first_hi, gap_lo, gap_hi, lead, fit, leniency, flash_ticks;
    sc_fixed max_depth, band_left, band_right, band_top, band_bottom, clear_height, clear_margin, lock_radius, item_radius;
    int result_shown;
    /// Suppress fan requests in the Balk stretch and pitcher view. Older recordings allow both at once.
    bool quiet_in_pitcher_view;
    /// Keep each balk on the board and delay the next cannon request until it clears.
    bool protect_balk;
} sc_alarm_parameters;

/// Three seconds at 60 Hz, starting on the tick of the call.
#define SC_BALK_DISPLAY_TICKS 180

typedef struct sc_garden_parameters {
    int first_seat, seats, one_in;
} sc_garden_parameters;

static inline bool sc_garden_contains(const sc_garden_parameters *g, int figure, int seats_a_row) {
    int seat = figure % seats_a_row;
    return g->first_seat <= seat && seat < g->first_seat + g->seats;
}

#define SC_PITCHER_MAX_OUTCOME_VALUES 8

/// Local coordinates point toward third base (+x), up (+y), and home plate (+z).
typedef struct sc_pitcher_parameters {
    sc_vec3 rubber, head, middle, feet, glove;
    sc_fixed head_r, torso_r, toss_height;
    int toss_air, toss_held;
    sc_fixed fade_ease, fade_snap, on_him_behind, on_him_up, zoom_in, garden_margin, doll_reach, capture_radius;
    int hold_limit;
    /// Measure flicks in screen points per tick; speedPerPoint converts to metres per second.
    int flick_ticks;
    sc_fixed flick_min, speed_per_point, max_speed, depth_gain, launch;
    /// gravity is the velocity decrement per tick; bounceKeep and rollKeep retain horizontal speed.
    sc_fixed gravity, ball_radius, restitution, bounce_keep, roll_keep, settle_speed;
    int flight_max;
    sc_fixed wall_radius, wall_height, stands_back, stands_rise, field_range, field_height, fan_reach;
    int own_after;
    sc_fixed pick_up;
    /// Keep the ball on screen briefly after calls that do not turn the crew toward the pitcher.
    int crew_after_call;
    /// points and hold are indexed by the first four ThrowOutcome raw values.
    int point_count;
    int points[SC_PITCHER_MAX_OUTCOME_VALUES];
    int hold_count;
    int hold[SC_PITCHER_MAX_OUTCOME_VALUES];
    int call_delay, reset;
} sc_pitcher_parameters;

#define SC_WHALEY_MAX_QUADRANT 4

typedef struct sc_whaley_parameters {
    int quadrant_count;
    sc_fixed quadrant[SC_WHALEY_MAX_QUADRANT];
    sc_fixed face;
    int screen_width, screen_height, coin_points, goal_points;
    sc_fixed zoom_width;
    int zoom_ticks;
    sc_fixed zoom_side, zoom_top, zoom_bottom;
} sc_whaley_parameters;

/// Parking positions are arc lengths in metres from the start of the ring.
typedef struct sc_repeat_spots {
    sc_fixed cannon, pitcher, whaley, interlude;
} sc_repeat_spots;

#define SC_STRETCH_MAX_VALUES 4

/// A stretch is {start, end} arc lengths in metres; endpoints may extend past a lap.
typedef struct sc_stretch {
    int count;
    sc_fixed values[SC_STRETCH_MAX_VALUES];
} sc_stretch;

typedef struct sc_repeat_parameters {
    sc_stretch cannon, pitcher, whaley;
    sc_repeat_spots spots;
    sc_fixed turn_yaw, turn_speed;
} sc_repeat_parameters;

/// The stretch a level repeats, or NULL for normal play and the interlude.
const sc_stretch *sc_repeat_stretch(const sc_repeat_parameters *rp, int state);
/// The spot a level parks at; false for normal play.
bool sc_repeat_spot(const sc_repeat_parameters *rp, int state, sc_fixed *spot);
/// The toggle's next state: normal, cannon, whaley, pitcher, interlude, then normal again.
static inline int sc_repeat_state_next(int state) { return state >= 4 ? 0 : state + 1; }

/// The normal interlude begins after the first lap, once play is quiet, and waits for Done; debug mode repeats it.
typedef struct sc_interlude_parameters {
    sc_fixed at;
    int turn_ticks, hold_ticks, gap_ticks;
    sc_fixed head_radius, head_at;
} sc_interlude_parameters;

typedef struct sc_ride_parameters {
    /// Metres per second.
    sc_fixed cruise_speed, ring_radius, rail_half;
    /// A fraction of the kart yawMax.
    sc_fixed steer;
    sc_view_parameters view;
    sc_bullpen_cart_parameters bullpen_cart;
    sc_bubble_parameters bubbles;
    sc_hop_parameters hop;
    sc_beat_parameters beat;
    sc_alarm_parameters alarm;
    sc_garden_parameters garden;
    sc_pitcher_parameters pitcher;
    sc_whaley_parameters whaley;
    sc_repeat_parameters repeat;
    sc_interlude_parameters interlude;
} sc_ride_parameters;

#define SC_SPONSOR_MAX 128

typedef struct sc_stadium_parameters {
    sc_vec3 jumbotron;
    sc_fixed jumbotron_width, jumbotron_height, muzzle_height;
    int64_t seed;
    char sponsor[SC_SPONSOR_MAX];
    sc_stands stands;
    sc_crowd_parameters crowd;
    sc_picture_parameters picture;
    sc_ride_parameters ride;
} sc_stadium_parameters;

/// StadiumParameters.stadium.
void sc_stadium_parameters_default(sc_stadium_parameters *out);
/// The kart for these parameters: the stadium's kart on the ride's ring, at the ride's cruise.
void sc_stadium_kart(const sc_stadium_parameters *p, sc_kart_parameters *out);
/// degrees(d): d / 360 turns.
static inline sc_fixed sc_degrees(double d) { return sc_fixed_from_double(d / 360.0); }

// MARK: Enumerations

typedef enum sc_repeat_state {
    SC_REPEAT_OFF = 0,
    SC_REPEAT_CANNON = 1,
    SC_REPEAT_WHALEY = 2,
    SC_REPEAT_PITCHER = 3,
    SC_REPEAT_INTERLUDE = 4
} sc_repeat_state;

const char *sc_repeat_state_name(int state);

typedef enum sc_touch_phase {
    SC_TOUCH_NONE = 0,
    SC_TOUCH_BEGAN = 1,
    SC_TOUCH_MOVED = 2,
    SC_TOUCH_ENDED = 3,
    SC_TOUCH_CANCELLED = 4
} sc_touch_phase;

typedef enum sc_wheel {
    SC_WHEEL_REAR_LEFT = 0,
    SC_WHEEL_REAR_RIGHT = 1,
    SC_WHEEL_FRONT_LEFT = 2,
    SC_WHEEL_FRONT_RIGHT = 3
} sc_wheel;

/// A left wheel bounce steers right; a right wheel bounce steers left.
static inline int sc_wheel_steer(int wheel) { return wheel == SC_WHEEL_REAR_LEFT || wheel == SC_WHEEL_FRONT_LEFT ? 1 : -1; }
const char *sc_wheel_case_name(int wheel);

typedef enum sc_item {
    SC_ITEM_HOT_DOG = 0,
    SC_ITEM_BUN = 1,
    SC_ITEM_MUSTARD = 2
} sc_item;

const char *sc_item_name(int item);

typedef enum sc_shot_result {
    SC_SHOT_SERVED = 0,
    SC_SHOT_TOO_SOON = 1,
    SC_SHOT_UNWANTED = 2,
    SC_SHOT_WRONG_ITEM = 3,
    SC_SHOT_WRONG_FAN = 4,
    SC_SHOT_MISS = 5,
    SC_SHOT_MISSED_REQUEST = 6,
    SC_SHOT_HELD_FIRE = 7
} sc_shot_result;

const char *sc_shot_headline(int result);
static inline bool sc_shot_success(int result) { return result == SC_SHOT_SERVED || result == SC_SHOT_HELD_FIRE; }
/// Judge only the settled symbol; non-hot-dog symbols require holding fire. hit is -1 for a miss.
int sc_shot_judge(int hit, int figure, int symbol, int item, bool revealed);

typedef enum sc_base {
    SC_BASE_FIRST = 0,
    SC_BASE_SECOND = 1,
    SC_BASE_THIRD = 2
} sc_base;

const char *sc_base_name(int base);

typedef enum sc_catcher {
    SC_CATCHER_AT_PLATE = 0,
    SC_CATCHER_AT_BASE = 1,
    SC_CATCHER_OUTFIELD = 2,
    SC_CATCHER_PITCHER = 3,
    SC_CATCHER_FAN = 4,
    SC_CATCHER_NOBODY = 5
} sc_catcher;

const char *sc_catcher_name(int who);

typedef enum sc_ball_state {
    SC_BALL_TOSSING = 0,
    SC_BALL_CAPTURED = 1,
    SC_BALL_FLYING = 2,
    SC_BALL_SETTLED = 3,
    SC_BALL_DEAD = 4
} sc_ball_state;

const char *sc_ball_state_case_name(int state);

/// held means an automatic drop after the hold limit; cancelled touches use dropped.
typedef enum sc_release_kind {
    SC_RELEASE_THROWN = 0,
    SC_RELEASE_DROPPED = 1,
    SC_RELEASE_HELD = 2
} sc_release_kind;

/// Raw values 0...3 index the balk points and camera holds; keep their order stable.
typedef enum sc_throw_outcome {
    /// The simulation treats a catch at an empty base as a balk.
    SC_OUTCOME_UNOCCUPIED_BASE = 0,
    /// A delivery to the plate while off the rubber is an illegal pitch.
    SC_OUTCOME_ILLEGAL_PITCH = 1,
    /// Holding the ball too long or throwing it out of play leaves the pitcher without it.
    SC_OUTCOME_NO_BALL = 2,
    /// A release without a flick.
    SC_OUTCOME_DROPPED = 3,
    SC_OUTCOME_PICKOFF = 4,
    SC_OUTCOME_HIS_OWN = 5
} sc_throw_outcome;

static inline bool sc_outcome_is_balk(int outcome) { return outcome < SC_OUTCOME_PICKOFF; }
const char *sc_outcome_headline(int outcome);
/// Baseball Reference's balk number and the Official Baseball Rule, or NULL.
const char *sc_outcome_number(int outcome);
const char *sc_outcome_rule(int outcome);
/// base is -1 when the catcher has none; runners lists the bases occupied.
int sc_outcome_judge(int who, int base, const int *runners, int runner_count);

typedef enum sc_crew_subject {
    SC_CREW_FREE = 0,
    SC_CREW_BALL = 1,
    SC_CREW_PITCHER = 2,
    SC_CREW_FAN = 3
} sc_crew_subject;

const char *sc_crew_subject_name(int subject);

typedef enum sc_interlude_phase {
    SC_INTERLUDE_TURNING_IN = 1,
    SC_INTERLUDE_BROWSING = 2,
    SC_INTERLUDE_CATCH_WATCHED = 3,
    SC_INTERLUDE_TURNING_BACK = 4
} sc_interlude_phase;

// MARK: The picture

/// Screen points with y down; encodes as [x, y, width, height].
typedef struct sc_picture_rect {
    sc_fixed x, y, w, h;
} sc_picture_rect;

static inline sc_fixed sc_rect_mid_x(sc_picture_rect r) { return r.x + sc_asr(r.w, 1); }
static inline sc_fixed sc_rect_mid_y(sc_picture_rect r) { return r.y + sc_asr(r.h, 1); }

typedef struct sc_picture_point {
    sc_fixed x, y;
} sc_picture_point;

static inline sc_picture_point sc_pp(sc_fixed x, sc_fixed y) {
    sc_picture_point p = {x, y};
    return p;
}

/// Fixed(16384.0): beyond it, the larger offset stands for the distance so squaring cannot overflow.
#define SC_PICTURE_FAR ((sc_fixed)1073741824)
sc_fixed sc_picture_distance(sc_picture_point p, sc_picture_point q);

/// Match legacy Helpers.m: inset the far rectangle edges by one point.
bool sc_rect_intersects_circle(sc_picture_rect r, sc_fixed cx, sc_fixed cy, sc_fixed diameter, int radius_offset, int width_offset,
                               int height_offset);

// MARK: Cameras

typedef struct sc_jumbo_aim {
    sc_fixed share, yaw, pitch, zoom;
} sc_jumbo_aim;

/// Use the same pinhole projection for rendering and hit testing. zoom > 1 widens the view; zoom < 1 narrows it.
typedef struct sc_turret_camera {
    sc_fixed turret;
    sc_vec3 eye, target;
    sc_camera_basis basis;
    sc_fixed half_width, half_height;
    /// tan_half is the zoomed half-field tangent; focal is screen points per unit tangent.
    sc_fixed tan_half, focal;
    sc_fixed yaw, pitch;
} sc_turret_camera;

sc_turret_camera sc_turret_camera_make(sc_fixed x, sc_fixed z, const sc_stadium_parameters *p, sc_fixed zoom, sc_fixed on_him,
                                       const sc_jumbo_aim *jumbo);
/// Reject points less than one metre in front of the camera plane.
bool sc_turret_project(const sc_turret_camera *c, sc_vec3 p, sc_fixed *x, sc_fixed *y, sc_fixed *depth);
bool sc_turret_point(const sc_turret_camera *c, sc_vec3 p, sc_picture_point *out);
bool sc_turret_rect(const sc_turret_camera *c, sc_vec3 centre, sc_fixed radius, sc_picture_rect *out);
sc_vec3 sc_turret_ray(const sc_turret_camera *c, sc_fixed x, sc_fixed y);
/// The flick compass projects camera directions onto the ground plane.
void sc_turret_compass(const sc_turret_camera *c, sc_fixed *right_x, sc_fixed *right_z, sc_fixed *forward_x, sc_fixed *forward_z);

sc_vec3 sc_kart_point(const sc_car *car, sc_fixed right, sc_fixed forward, sc_fixed up);
/// The shortest signed turn, within half a turn either way.
sc_fixed sc_turn_between(sc_fixed a, sc_fixed b);
/// Smoothstep has zero slope at both ends, keeping camera transitions continuous.
sc_fixed sc_ease(int k, int n);

/// k counts zoom ticks; out reverses the same transition.
typedef struct sc_jumbo_zoom {
    int bubble, k;
    bool out;
    sc_fixed yaw, pitch, zoom;
} sc_jumbo_zoom;

static inline sc_jumbo_aim sc_jumbo_zoom_aim(const sc_jumbo_zoom *z, int ticks) {
    sc_jumbo_aim a = {sc_ease(z->k, ticks), z->yaw, z->pitch, z->zoom};
    return a;
}
static inline bool sc_jumbo_zoom_is_in(const sc_jumbo_zoom *z, int ticks) { return !z->out && z->k >= ticks; }

typedef struct sc_jumbo_snapshot {
    bool has_zoom;
    sc_jumbo_zoom zoom;
    bool on, ever;
} sc_jumbo_snapshot;

/// Wheel rectangles follow sc_wheel order; pipe points are left, then right.
typedef struct sc_bullpen_cart_on_picture {
    bool has_wheel[4];
    sc_picture_rect wheels[4];
    bool has_pipe[2];
    sc_picture_point pipes[2];
} sc_bullpen_cart_on_picture;

void sc_bullpen_cart_on_picture_make(sc_bullpen_cart_on_picture *out, const sc_turret_camera *cam, const sc_car *car,
                                     const sc_bullpen_cart_parameters *h);

// MARK: Bubbles

typedef enum sc_bubble_callback {
    SC_CALLBACK_MOVE_DONE = 0,
    SC_CALLBACK_ENLARGE_OR_REMOVE = 1
} sc_bubble_callback;

typedef enum sc_action_kind {
    SC_ACTION_SCALE = 0,
    SC_ACTION_MOVE = 1,
    SC_ACTION_CALLBACK = 2
} sc_action_kind;

/// scale(to, from?, step), move(toX, toY, fromX?, fromY?, step) or callback; a move sets both origins at once.
typedef struct sc_bubble_action {
    sc_action_kind kind;
    sc_fixed to, to_y;
    bool has_from;
    sc_fixed from, from_y;
    int step;
    int callback;
} sc_bubble_action;

#define SC_TRACK_MAX_ACTIONS 4

typedef struct sc_bubble_track {
    int count;
    sc_bubble_action actions[SC_TRACK_MAX_ACTIONS];
} sc_bubble_track;

typedef struct sc_bubble {
    int id;
    sc_fixed x, y, scale;
    bool is_frozen, is_being_moved;
    int uses_left;
    sc_fixed offset_x, offset_y;
    /// Tracks run in insertion order; later tracks win when writing the same property.
    int track_count, track_capacity;
    sc_bubble_track *tracks;
} sc_bubble;

static inline sc_fixed sc_bubble_size(const sc_bubble *b, const sc_bubble_parameters *p) { return sc_mul(p->image, b->scale); }
/// An action's value after step of total ticks; the fraction truncates toward zero to match replay fixtures.
sc_fixed sc_bubble_interpolate(sc_fixed from, sc_fixed to, int step, int total);
/// purple 0, red 1: the last use draws red.
static inline int sc_bubble_tint(const sc_bubble *b) { return b->uses_left == 1 ? 1 : 0; }

// MARK: Fans

/// start is the reveal tick; end is the exclusive end of the response window.
typedef struct sc_incident {
    int beep, figure;
    bool garden;
    int symbol, start, end;
    sc_fixed aim;
    int locked, lock_tick, item, shot, ended;
    /// A shot result, or -1.
    int result;
} sc_incident;

#define SC_INCIDENT_CREW_REVEAL 90
#define SC_INCIDENT_CREW_CATCH 60

static inline bool sc_incident_is_live(const sc_incident *i) { return i->ended < 0; }
static inline bool sc_incident_is_locked(const sc_incident *i) { return i->ended < 0 && i->locked >= 0; }
/// Includes catches made before the reel stops, even when the shot is scored too soon; -1 for none.
int sc_incident_caught_tick(const sc_incident *i);
int sc_incident_crew_end(const sc_incident *i);
static inline bool sc_incident_on_jumbotron(const sc_incident *i, int tick) { return sc_incident_is_live(i) || tick < sc_incident_crew_end(i); }
/// Keep the final picture visible through the camera result hold.
bool sc_incident_thought(const sc_incident *i, int tick, sc_thought_frame *out);

typedef struct sc_alarm_result {
    int beep, figure;
    bool garden;
    int symbol, item, result, end_tick, shot;
} sc_alarm_result;

typedef struct sc_ride_tally {
    int laps, alarms, served, too_soon, wrong, held_fire, garden, bounces, on_beat, points, best_streak, balks, balk_points, coins, goals;
} sc_ride_tally;

// MARK: The pitcher

typedef struct sc_fielder {
    const char *name;
    int who;
    /// -1 for none.
    int base;
    sc_fixed x, z, head_y, torso_y;
} sc_fielder;

#define SC_FIELDER_COUNT 10
/// Fielder.all, in order.
const sc_fielder *sc_fielders(void);
sc_figure sc_fielder_figure(const sc_fielder *f, const sc_pitcher_parameters *pz);
/// Runners are presentation only and never field a ball.
sc_vec3 sc_runner_spot(int base);
#define SC_RUNNER_SETS 4
/// Fielder.runnerSets[index]; returns the count.
int sc_runner_set(int index, int out[3]);

/// Third base is -x from the rubber; home plate is -z.
static inline sc_vec3 sc_pitcher_point(const sc_pitcher_parameters *pz, sc_vec3 local) {
    return sc_v3(pz->rubber.x - local.x, pz->rubber.y + local.y, pz->rubber.z - local.z);
}
sc_figure sc_pitcher_figure(const sc_pitcher_parameters *pz);
bool sc_near_figure(const sc_figure *f, sc_vec3 point, sc_fixed reach, sc_fixed ball_radius);
bool sc_within_steps(const sc_figure *f, sc_vec3 point, sc_fixed steps, sc_fixed height);

typedef struct sc_ball {
    int state;
    sc_vec3 pos, vel;
    int bubble;
    sc_fixed depth;
    int since;
    bool rolling;
} sc_ball;

#define SC_TRAIL_MAX 64

/// Unreached event ticks and an absent catcher index use -1.
typedef struct sc_throw {
    int captured, released;
    /// A release kind, or -1.
    int how;
    sc_fixed speed, way;
    int ended, who, by;
    /// -1 for none.
    int base, outcome;
    int call;
    int trail_count;
    sc_picture_point trail[SC_TRAIL_MAX];
    sc_picture_point finger;
} sc_throw;

typedef struct sc_balk_call {
    int type, released, call, points, until;
} sc_balk_call;

typedef struct sc_throw_status {
    int captured, released, how, who, by, base, outcome, points, call;
} sc_throw_status;

typedef struct sc_pitcher_snapshot {
    bool in_view;
    sc_fixed fade;
    int crew;
    bool engaged;
    int toss_start;
    sc_ball ball;
    int runner_count;
    int runners[3];
    bool has_throw;
    sc_throw throw_in_play;
    int attention_from, attention_until;
} sc_pitcher_snapshot;

static inline bool sc_pitcher_cameras_on_him(const sc_pitcher_snapshot *p, int t) { return p->attention_from <= t && t < p->attention_until; }

// MARK: Jumbotron

typedef struct sc_level_spot {
    sc_fixed x, y;
} sc_level_spot;

typedef struct sc_whaley_observation {
    bool ready;
    int number;
    double game_time;
    sc_fixed x, y, width, height;
    sc_level_spot layer;
    bool dead, won;
} sc_whaley_observation;

sc_whaley_observation sc_whaley_observation_default(void);
static inline sc_fixed sc_whaley_centre_x(const sc_whaley_observation *o) { return o->x + o->width / 2; }
static inline sc_fixed sc_whaley_centre_y(const sc_whaley_observation *o) { return o->y + o->height / 2; }

/// Bubble centres use native screen points with a bottom-left origin.
typedef struct sc_whaley_over {
    int id;
    sc_fixed screen_x, screen_y, size;
    bool moved;
    int uses;
    bool fixed;
} sc_whaley_over;

typedef enum sc_whaley_event_kind {
    SC_WHALEY_BUBBLE_CONTACT = 1,
    SC_WHALEY_COIN = 2,
    SC_WHALEY_DIED = 3,
    SC_WHALEY_GOAL = 4
} sc_whaley_event_kind;

typedef struct sc_whaley_event {
    sc_whaley_event_kind kind;
    int id, remaining_uses;
    bool popped, bounced;
} sc_whaley_event;

/// The integers the digest folds: [1, id, uses, popped, bounced], [2], [3] or [4]; returns the count.
int sc_whaley_event_integers(const sc_whaley_event *e, int64_t out[5]);

/// Sequence numbers increase within a session. Each batch is saved with the consuming Stadium tick so headless replay
/// reproduces native outcomes.
typedef struct sc_jumbotron_frame {
    char *session_id;
    int sequence;
    sc_whaley_observation observation;
    int event_count;
    sc_whaley_event *events;
} sc_jumbotron_frame;

typedef struct sc_whaley_snapshot {
    bool in_quadrant, shown, engaged;
    int over_count;
    const sc_whaley_over *over;
    int event_count;
    const sc_whaley_event *events;
    sc_whaley_observation observation;
} sc_whaley_snapshot;

typedef struct sc_screen_geometry {
    sc_vec3 face, normal, right;
    sc_fixed half_width, half_height, pixels_per_metre, metres_per_pixel;
} sc_screen_geometry;

void sc_screen_geometry_make(sc_screen_geometry *out, const sc_stadium_parameters *p);
/// Clockwise from top-left, as viewed from the field.
void sc_screen_corners(const sc_screen_geometry *s, sc_vec3 out[4]);

// MARK: The interlude and the water

/// number starts at 1; shot is -1 until the hot dog fires.
typedef struct sc_interlude {
    int fan, number, phase, k;
    /// Ticks remaining in the catch animation; browsing itself has no timer.
    int left;
    int shot;
    sc_fixed yaw, pitch, zoom;
} sc_interlude;

sc_jumbo_aim sc_interlude_aim(const sc_interlude *i, int ticks);
/// The phone remains interactive until the player selects Done.
static inline bool sc_interlude_is_browsing(const sc_interlude *i) { return i->phase == SC_INTERLUDE_BROWSING; }

typedef struct sc_interlude_snapshot {
    bool pending;
    int count;
    bool has_on;
    sc_interlude on;
    sc_fixed next;
    int gap_until;
    bool ever;
} sc_interlude_snapshot;

/// An interlude closes its numbered round; the next begins when it ends.
static inline int sc_interlude_round(const sc_interlude_snapshot *s) { return s->has_on ? s->on.number : s->count + 1; }

/// Renderers derive spray and lens effects from the same simulation start tick.
typedef struct sc_water_spray {
    int round, start_tick;
} sc_water_spray;

#define SC_WATER_LEAD_TICKS 90
#define SC_WATER_SPRAY_TICKS 45
#define SC_WATER_IMPACT_DELAY_TICKS 18
#define SC_WATER_WET_TICKS 180
#define SC_WATER_TOTAL_TICKS 198

static inline int sc_water_impact_tick(const sc_water_spray *w) { return w->start_tick + SC_WATER_IMPACT_DELAY_TICKS; }
static inline int sc_water_end_tick(const sc_water_spray *w) { return w->start_tick + SC_WATER_TOTAL_TICKS; }
/// The spray's progress 0..<1, or a negative value when it is not spraying.
double sc_water_spray_progress(const sc_water_spray *w, int tick);
double sc_water_lens_strength(const sc_water_spray *w, int tick);
static inline bool sc_water_is_active(const sc_water_spray *w, int tick) { return tick >= w->start_tick && tick < sc_water_end_tick(w); }

/// Retain the last spray after it dries to prevent a second spray in the same round. Blocked starts leave gameplay
/// randomness unchanged.
typedef struct sc_water_schedule {
    int round, round_start_tick;
    bool has_latest;
    sc_water_spray latest;
} sc_water_schedule;

/// A new schedule starts in round 1 at tick 0 with no spray.
static inline sc_water_schedule sc_water_schedule_new(void) {
    sc_water_schedule w = {1, 0, false, {0, 0}};
    return w;
}
void sc_water_schedule_advance(sc_water_schedule *w, int tick, int round, bool can_begin);

// MARK: Events

typedef enum sc_ride_event_kind {
    SC_EVENT_BUBBLE = 1,
    SC_EVENT_GRABBED = 2,
    SC_EVENT_RELEASED = 3,
    SC_EVENT_POPPED = 4,
    SC_EVENT_HOP = 5,
    SC_EVENT_BEEP = 6,
    SC_EVENT_LOCKED = 7,
    SC_EVENT_UNLOCKED = 8,
    // Code 9 is reserved for the removed facet selection input.
    SC_EVENT_FIRED = 10,
    SC_EVENT_RESULT = 11,
    SC_EVENT_LAP = 12,
    SC_EVENT_CAPTURED = 13,
    SC_EVENT_THROWN = 14,
    SC_EVENT_FIELDED = 15,
    SC_EVENT_BALK = 16,
    SC_EVENT_NEW_BALL = 17,
    SC_EVENT_REPEAT = 19,
    SC_EVENT_TURNAROUND = 20,
    SC_EVENT_CREW = 21,
    SC_EVENT_PARKED = 22,
    SC_EVENT_ZOOM = 23,
    SC_EVENT_INTERLUDE = 24
} sc_ride_event_kind;

/// One RideEvent. The fields each kind uses, in the order its digest code lists them:
/// bubble (id, pipe 0 left 1 right, x, y); grabbed, released, popped, locked, captured (id); unlocked;
/// hop (wheel, bubble, flag on beat); beep (figure, flag garden); fired (item, figure -1 for a miss, part, distance);
/// result (value); lap (value); thrown (how, speed, way); fielded (who, by, base -1, outcome);
/// balk (outcome, points, until); newBall (runner_count, runners); repeat (value); turnaround (value direction);
/// crew (value); parked (flag); zoom (flag inward, bubble); interlude (flag begun, fan, number).
typedef struct sc_ride_event {
    sc_ride_event_kind kind;
    int id, pipe, wheel, bubble, figure, part, item, value, how, who, by, base, outcome, points, until, fan, number;
    bool flag;
    sc_fixed x, y, distance, speed, way;
    int runner_count;
    int runners[3];
} sc_ride_event;

/// The integers the digest folds for an event; returns the count (at most 8).
int sc_ride_event_code(const sc_ride_event *e, int64_t out[8]);

// MARK: Snapshots

typedef struct sc_repeat_snapshot {
    int state;
    sc_fixed lo, hi;
    int direction;
    sc_fixed turning, unwrapped;
    bool ever, parked;
    bool has_parked_at;
    sc_fixed parked_at;
    bool parked_ever;
} sc_repeat_snapshot;

static inline bool sc_repeat_is_turning(const sc_repeat_snapshot *r) { return r->turning > 0; }
static inline bool sc_repeat_is_held(const sc_repeat_snapshot *r) { return r->has_parked_at; }

/// A tick's ride. Pointers refer to the game's own storage and stay valid until its next step.
typedef struct sc_ride_snapshot {
    int bubble_count;
    const sc_bubble *bubbles;
    /// Geometry from the start of the tick, before the kart moves.
    sc_bullpen_cart_on_picture bullpen_cart;
    /// 1 is the base view; larger values widen it.
    sc_fixed zoom;
    int steer;
    bool railed;
    int hops[4];
    /// level is 0...1, tempo is beats per minute, and beat_phase counts 16.16 beats.
    sc_fixed level, tempo;
    int64_t beat_phase;
    bool beat;
    int streak;
    int64_t last_beat;
    int lap, next_alarm;
    /// Cancel outstanding cannon effects as well as fan requests in the balk zone.
    bool cannon_quiet;
    /// Outside the balk zone a resolved incident is retained until the next one so presentation can finish.
    bool has_incident;
    sc_incident incident;
    bool lit;
    sc_ride_tally tally;
    bool has_last_result;
    sc_alarm_result last_result;
    int last_result_tick;
    int event_count;
    const sc_ride_event *events;
    sc_pitcher_snapshot pitcher;
    bool has_last_throw;
    sc_throw_status last_throw;
    int last_throw_tick;
    sc_repeat_snapshot repeat;
    sc_whaley_snapshot whaley;
    sc_jumbo_snapshot jumbo;
    sc_interlude_snapshot interlude;
    bool has_water_spray;
    sc_water_spray water_spray;
} sc_ride_snapshot;

typedef struct sc_snapshot {
    int tick;
    sc_car car;
    int crowd_count;
    const int *crowd;
    /// Yaw in turns in stadium coordinates, toward the Jumbotron.
    sc_fixed turret;
    sc_ride_snapshot ride;
} sc_snapshot;

// MARK: Input

typedef struct sc_finger_input {
    int phase;
    sc_fixed x, y;
} sc_finger_input;

/// Optional toggles change state only on the tick they are present.
typedef struct sc_input {
    sc_finger_input finger;
    /// A repeat state, or -1 for no change.
    int repeat;
    /// 1 or 0, or -1 for no change.
    int parked;
    bool done;
    int frame_count;
    sc_jumbotron_frame *frames;
} sc_input;

static inline sc_input sc_input_none(void) {
    sc_input in = {{SC_TOUCH_NONE, 0, 0}, -1, -1, false, 0, 0};
    return in;
}
static inline sc_input sc_input_finger(int phase, sc_fixed x, sc_fixed y) {
    sc_input in = sc_input_none();
    in.finger.phase = phase;
    in.finger.x = x;
    in.finger.y = y;
    return in;
}

// MARK: The game

typedef struct sc_touching {
    int bubble, wheel;
} sc_touching;

typedef struct sc_game {
    sc_stadium_parameters parameters;
    sc_kart_parameters kart;
    sc_track track;
    int figure_count;
    sc_figure *figures;
    sc_car car;
    sc_crowd crowd;
    sc_rng rng;
    int tick;
    int bubble_count, bubble_capacity;
    sc_bubble *bubbles;
    int next_bubble_id;
    bool touch_sustained;
    sc_fixed current_x, current_y, finger_x, finger_y;
    /// Unlike the bubble hold, this stays true after movement so an interlude waits for finger lift.
    bool finger_down;
    sc_bullpen_cart_on_picture bullpen_cart;
    /// Previous-tick contacts prevent the same overlap from starting another bounce.
    int touching_count, touching_capacity;
    sc_touching *touching;
    int hops[4];
    sc_fixed level, tempo;
    int64_t beat_phase;
    int streak;
    int64_t last_beat;
    int next_alarm;
    bool alarm_deferred;
    bool has_incident;
    sc_incident incident;
    /// The scheduled thoughts (at most one) and whether each is called off.
    int thought_count;
    sc_fan_thought thoughts[2];
    bool called[2];
    sc_ride_tally tally;
    bool has_last_result;
    sc_alarm_result last_result;
    int last_result_tick;
    int lap;
    sc_fixed last_progress, turret;
    sc_fixed zoom;
    bool in_view;
    sc_fixed fade;
    int crew;
    bool engaged;
    sc_rng pitcher_rng;
    int runner_count;
    int runners[3];
    int toss_start;
    sc_ball ball;
    bool has_throw;
    sc_throw throw_in_play;
    int attention_from, attention_until;
    int balk_count, balk_capacity;
    sc_balk_call *balks;
    bool has_last_throw;
    sc_throw_status last_throw;
    int last_throw_tick;
    int repeat_state;
    sc_fixed repeat_lo, repeat_hi;
    int direction;
    sc_fixed turning, unwrapped;
    bool repeat_ever, parked;
    bool has_parked_at;
    sc_fixed parked_at;
    bool parked_ever;
    sc_whaley_observation whaley;
    char *whaley_session_id;
    int whaley_sequence;
    bool in_quadrant, whaley_shown, whaley_engaged;
    int whaley_over_count, whaley_over_capacity;
    sc_whaley_over *whaley_over;
    int whaley_event_count, whaley_event_capacity;
    sc_whaley_event *whaley_events;
    sc_screen_geometry screen;
    bool has_jumbo;
    sc_jumbo_zoom jumbo;
    bool jumbo_on, jumbo_ever;
    bool has_interlude;
    sc_interlude interlude;
    bool interlude_pending;
    sc_fixed interlude_next;
    int interlude_gap_until, interlude_count;
    bool interlude_ever;
    sc_water_schedule water;
    bool done_asked;
    /// Figures caught this tick, one flag per figure.
    bool *caught;
    /// Which fan's catch pose belongs to the cannon rather than a baseball, or -1.
    int cannon_catcher;
    int event_count, event_capacity;
    sc_ride_event *events;
    sc_digest digest;
} sc_game;

/// Allocates the game's storage; free it with sc_game_free.
void sc_game_init(sc_game *g, const sc_stadium_parameters *p);
void sc_game_free(sc_game *g);
/// One 60 Hz tick. The snapshot's pointers stay valid until the next step.
sc_snapshot sc_game_step(sc_game *g, const sc_input *input);

static inline sc_vec3 sc_game_muzzle(const sc_game *g) { return sc_v3(g->car.x, g->parameters.muzzle_height, g->car.z); }
sc_turret_camera sc_game_camera(const sc_game *g);
/// Visibility is measured without zoom or fade to avoid feedback that repeatedly hides the pitcher.
sc_turret_camera sc_game_base_camera(const sc_game *g);
bool sc_game_jumbo_aim(const sc_game *g, sc_jumbo_aim *out);
bool sc_game_interlude_aim(const sc_game *g, sc_jumbo_aim *out);
bool sc_game_is_in_garden(const sc_game *g, int figure);
/// A figure's thought phase at a tick, or -1.
int sc_game_phase(const sc_game *g, int figure, int tick);
/// The bubble being carried, or NULL.
const sc_bubble *sc_game_held_bubble(const sc_game *g);
/// The bubble with this id, or NULL.
const sc_bubble *sc_game_bubble(const sc_game *g, int id);
sc_vec3 sc_game_toss_point(const sc_game *g, int tick);
bool sc_game_ball_on_picture(const sc_game *g, const sc_turret_camera *cam, sc_picture_point *out);
bool sc_game_pitcher_in_view(const sc_game *g, const sc_turret_camera *cam);
bool sc_game_kart_in_quadrant(const sc_game *g);
/// Metres right and up from the screen centre, plus camera depth; false for rays away from the plane or within a metre.
bool sc_game_plane_cast(const sc_game *g, const sc_turret_camera *cam, sc_fixed x, sc_fixed y, sc_fixed *u, sc_fixed *v, sc_fixed *depth);
bool sc_game_screen_cast(const sc_game *g, const sc_turret_camera *cam, sc_fixed x, sc_fixed y, sc_fixed *u, sc_fixed *v, sc_fixed *depth);
/// Native screen coordinates use points from the bottom-left corner.
void sc_game_screen_spot(const sc_game *g, sc_fixed u, sc_fixed v, sc_fixed *x, sc_fixed *y);
sc_vec3 sc_game_screen_world(const sc_game *g, sc_fixed lx, sc_fixed ly);
bool sc_game_screen_point(const sc_game *g, const sc_turret_camera *cam, sc_fixed lx, sc_fixed ly, sc_picture_point *out);
sc_whaley_snapshot sc_game_whaley_snapshot(const sc_game *g);

/// Fan presentation outranks baseball coverage; explicit Whaley zoom and phone visits keep control.
static inline bool sc_shows_fan(int crew, bool doll_on_jumbotron, bool zoomed) { return doll_on_jumbotron && !zoomed && crew != SC_CREW_FAN; }
static inline bool sc_shows_game(bool in_quadrant, int crew, bool doll_on_jumbotron, bool zoomed) {
    return in_quadrant && crew == SC_CREW_FREE && !sc_shows_fan(crew, doll_on_jumbotron, zoomed);
}

/// Field order is part of the replay digest contract.
void sc_game_digest_mix(sc_digest *d, const sc_snapshot *s);

#ifdef __cplusplus
}
#endif

#endif
