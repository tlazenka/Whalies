// The presentation the ride needs (milestone 3a), ported from StadiumKit: what a front end draws from a snapshot, and
// nothing it draws feeds back into the game. The rest of StadiumKit's presentation model followed in milestone 4.
//
//   SceneMapping, PinholeCamera, Cameras   the scene's coordinates and the cameras: the turret's ride view, a fan's
//                                          eyes and the interlude's moves into them and back, the board's corners
//   RideRig                                the picture map, the bubbles as drawn, the aiming ring, the final use's
//                                          broken ring, a wheel's hop, the barrel's pitch, the cart's fade, what the
//                                          board shows, the top bar's tally, where Whaley looks
//   CartPose                               the cart on its four lifted wheels, the driver's seat, the dish and the
//                                          service fitting's strut
//   WheelTrack                             the wheels' roll from their travel (stadium/wear.h, with their footprints)
//   DetailSwitch, DetailBands              a projected-size switch with a hold band
//   ScreenCorners                          the board's corners on the view, or none when they cannot be drawn
//
// Scene coordinates are RealityKit's: metres, y up, stadium x, stadium z negated, so home plate is at the origin and
// the field lies toward -z. The arithmetic follows the Swift's: Float where it uses Float and Double where it uses
// Double, in its order of operations, so a port of each function gives the app's numbers on the same maths library.

#ifndef STADIUM_PRESENTATION_H
#define STADIUM_PRESENTATION_H

#include <stdbool.h>

#include "FieldConstruction.h"
#include "stadium/game.h"
#include "stadium/wear.h"

#ifdef __cplusplus
extern "C" {
#endif

/// SIMD3<Float>.
typedef struct sc_v3f {
    float x, y, z;
} sc_v3f;

/// SIMD2<Float>.
typedef struct sc_v2f {
    float x, y;
} sc_v2f;

/// SkinStyle: rounded volumes, clothing panels and drawn faces (Field), or stacked solids, hinged limbs, patterned
/// bands and geometric faces (Shapes).
typedef enum sc_skin_style { SC_STYLE_ROUNDED, SC_STYLE_STACKED } sc_skin_style;
#define SC_SKIN_STYLES 2

/// Paint: the scene's and the board's RGB channels in 0...1, as the Swift keeps them (Double).
typedef struct sc_paint {
    double r, g, b;
} sc_paint;

static inline sc_paint sc_paint_make(double r, double g, double b) {
    sc_paint p = {r, g, b};
    return p;
}
static inline bool sc_paint_equal(sc_paint a, sc_paint b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

static inline sc_v3f sc_v3f_make(float x, float y, float z) {
    sc_v3f v = {x, y, z};
    return v;
}

/// A placed frame: a point p of the piece's own frame goes to origin + x p.x + y p.y + z p.z, so the axes carry the
/// rotation and the scale. It is what an entity's transform does to its mesh.
typedef struct sc_frame {
    sc_v3f origin, x, y, z;
} sc_frame;

sc_v3f sc_frame_point(const sc_frame *f, sc_v3f p);
/// The frame of a child placed in a parent: parent then child.
sc_frame sc_frame_compose(const sc_frame *parent, const sc_frame *child);
/// simd_quatf(angle:axis:) as a frame at the origin: a right-handed turn about a unit axis.
sc_frame sc_frame_turn(sc_v3f axis, float angle);
sc_frame sc_frame_at(sc_v3f origin);

// MARK: SceneMapping

/// A core point in the scene: (x, y, -z).
sc_v3f sc_scene(sc_vec3 v);
sc_v3f sc_scene_xyz(double x, double y, double z);
/// The unit vectors a heading in turns faces and has on its right, in stadium x and z.
void sc_scene_forward(double heading_turns, double *x, double *z);
void sc_scene_right(double heading_turns, double *x, double *z);
/// The heading in turns, 0..<1, of a stadium direction.
double sc_scene_heading(double dx, double dz);
/// SceneMapping.orientation: a heading of h turns is -h turns about scene +y.
sc_frame sc_scene_orientation(double heading_turns);

// MARK: PinholeCamera

typedef struct sc_pinhole {
    sc_v3f position, target;
    float fov_degrees;
} sc_pinhole;

/// The camera's unit forward, right and up: right is level unless the camera looks straight up or down.
void sc_pinhole_basis(const sc_pinhole *c, sc_v3f *forward, sc_v3f *right, sc_v3f *up);
sc_v3f sc_pinhole_forward(const sc_pinhole *c);
/// A scene point on a view (points, y down, origin at the top left); false within a centimetre of the camera plane.
bool sc_pinhole_project(const sc_pinhole *c, sc_v3f p, float view_w, float view_h, float *x, float *y);

// MARK: Cameras

/// smoothstep: 0 to 1 with zero slope at both ends, from a Double, in Float.
float sc_smoothstep(double k);
/// Cameras.degrees: the vertical field of view, in degrees, of a half-height tangent.
float sc_camera_degrees(double tan_half);
/// Cameras.muzzle: where the core aims and launches from.
sc_v3f sc_camera_muzzle(const sc_car *car, const sc_stadium_parameters *p);
/// Cameras.turret: the core's turret camera in the scene, so scene geometry stays on its bubbles' coordinates.
sc_pinhole sc_camera_turret(const sc_car *car, const sc_stadium_parameters *p, sc_fixed zoom, sc_fixed on_him, const sc_jumbo_aim *jumbo);
/// The turret camera a snapshot shows: zoomed, faded toward the pitcher, and aimed at the board or a fan.
sc_pinhole sc_camera_turret_at(const sc_snapshot *s, const sc_stadium_parameters *p);
/// Cameras.rideView: the turret camera without the board's or a fan's aim.
sc_pinhole sc_camera_ride_view(const sc_snapshot *s, const sc_stadium_parameters *p);
/// Cameras.eyes: a seated fan's eyes, looking down at the phone.
sc_pinhole sc_camera_eyes(const sc_figure *f, const sc_stadium_parameters *p);
/// Cameras.view: the picture the ride shows, through the interlude's moves into a fan's eyes and back.
sc_pinhole sc_camera_view(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_figure *figures, int figure_count);
/// Cameras.jumbotronCorners: the board's active surface in viewer order (top left, top right, bottom right, bottom
/// left).
void sc_camera_jumbotron_corners(const sc_stadium_parameters *p, sc_v3f out[4]);

/// ScreenCorners.project: the board's corners on the view, clockwise; false when one is behind the camera or the face
/// is turned away, edge on or under 2 square points.
bool sc_screen_corners_on_view(const sc_v3f corners[4], const sc_pinhole *camera, float view_w, float view_h, float out_x[4], float out_y[4]);

/// RideRig.facing: a seated fan's level forward, toward the field's centre.
sc_v3f sc_fan_facing(const sc_figure *f);

/// RideRig.FanPose for a seated fan (the eyes' camera and the phone need no hand): the head, the torso, the level
/// forward and the side.
typedef struct sc_fan_pose {
    sc_v3f head, torso, forward, side;
} sc_fan_pose;

sc_fan_pose sc_fan_pose_seated(const sc_figure *f);
/// RideRig.lookingDown: the head bowed toward the phone.
sc_fan_pose sc_fan_looking_down(sc_fan_pose p);
/// RideRig.phoneInHand: where the phone and its hand are.
void sc_fan_phone_in_hand(const sc_fan_pose *p, sc_v3f *phone, sc_v3f *hand);

// MARK: RideRig

/// The core's logical picture centred on the view, including any extra room for a split Jumbotron.
typedef struct sc_picture_map {
    double scale, offset_x, offset_y;
} sc_picture_map;

sc_picture_map sc_picture_map_make(const sc_picture_parameters *picture, float view_w, float view_h);
void sc_picture_map_view(const sc_picture_map *m, sc_fixed x, sc_fixed y, double *vx, double *vy);
/// A view point in the picture's points, as the core takes a finger.
void sc_picture_map_picture(const sc_picture_map *m, double vx, double vy, sc_fixed *x, sc_fixed *y);
double sc_picture_map_length(const sc_picture_map *m, sc_fixed v);

/// A bubble as the overlay draws it, on the view.
typedef struct sc_bubble_mark {
    int id;
    double x, y, radius;
    /// Bubble.Tint: purple 0, red 1 (the last use).
    int tint;
    bool held, frozen;
    /// The aiming ring's progress, on the reticle's bubble only.
    bool has_aim;
    double aim;
    bool locked;
    /// The last use is drawn with a second, broken ring as well, so it reads without colour (chapter 32).
    bool final_use;
} sc_bubble_mark;

/// The live incident, or NULL.
const sc_incident *sc_ride_live(const sc_snapshot *s);
/// The reticle's bubble id: the locked one, else the frozen bubble being moved; -1 for none, as while Whaley has it.
int sc_ride_reticle(const sc_snapshot *s);
/// The incident on the board (live, or its result held), or NULL.
const sc_incident *sc_ride_crew_doll(const sc_snapshot *s);
/// RideRig.bubbles: every bubble, in the snapshot's order; returns the count written (at most cap).
int sc_ride_bubbles(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_picture_map *m, sc_bubble_mark *out, int cap);

double sc_ride_film_rate(double aim);
double sc_ride_film_glow(double phase);

/// How the aiming ring draws: its width, brightness and how far its colours turn each tick.
typedef struct sc_ring_style {
    double width, level, turn;
} sc_ring_style;

sc_ring_style sc_ride_ring_style(double aim, bool locked, double glow, bool reduced_motion);
/// The acquisition cue: once when a lock begins.
static inline bool sc_ride_lock_acquired(int from, int to) { return from < 0 && to >= 0; }

/// The final use's broken ring, as a fraction of the bubble's radius, and its break (centre and width, degrees).
#define SC_FINAL_USE_RING 0.62
#define SC_FINAL_USE_BREAK_CENTRE -45.0
#define SC_FINAL_USE_BREAK_WIDTH 34.0
/// The broken ring on the view (y down), from one side of the break round to the other: segments + 1 points.
void sc_ride_final_use_points(double cx, double cy, double radius, int segments, double *xs, double *ys);

/// A wheel's lift while it hops, metres.
float sc_ride_hop_lift(int left, int ticks);
/// The barrel's pitch toward the board, or the locked fan's head, radians.
float sc_ride_barrel_pitch(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_figure *figures, int figure_count);
/// RideRig.bullpenCartDimmed: the cart fades this far so the pitcher shows through it.
#define SC_CART_DIMMED 0.4
double sc_ride_cart_opacity(const sc_snapshot *s);
/// The beat's glow: 1 on the beat, 0 a quarter beat later.
double sc_ride_beat_glow(const sc_snapshot *s);
/// Whether the last result still shows.
bool sc_ride_showing_result(const sc_snapshot *s, const sc_stadium_parameters *p);
/// A balk's headline for the three seconds starting on the call tick.
const char *sc_ride_balk_call(const sc_snapshot *s, const sc_stadium_parameters *p);
/// A live call alongside a request, its reaction or a fan with a question. Phone visits keep the whole board.
const char *sc_board_split_call(const sc_snapshot *s, const sc_stadium_parameters *p, int shows);
/// How far the screen-space bubbles have faded for the interlude, 0..1.
double sc_ride_interlude_share(const sc_snapshot *s, const sc_stadium_parameters *p);
/// The phone's offset from 0 (raised) to 1 (hidden); false outside the interlude.
bool sc_ride_phone_down(const sc_snapshot *s, const sc_stadium_parameters *p, double *out);

/// RideRig.JumbotronShows: what the board shows.
typedef enum sc_board_shows {
    SC_BOARD_CREW = 0,
    SC_BOARD_BALL,
    SC_BOARD_PITCHER,
    SC_BOARD_FAN,
    SC_BOARD_WHALEY,
    SC_BOARD_RESULT,
    SC_BOARD_BOARD
} sc_board_shows;

const char *sc_board_shows_name(int shows);
/// RideRig.jumbotron: the programme, and for the crew, Whaley and result programmes the result they carry, if any.
int sc_ride_jumbotron(const sc_snapshot *s, const sc_stadium_parameters *p, bool *has_result, sc_alarm_result *result);

/// One line of the top bar's menu (RideRig.menuTally): its text, UTF-8, and its symbol's name.
typedef struct sc_menu_line {
    char text[48];
    const char *symbol;
} sc_menu_line;

/// Returns the line count, at most five.
int sc_ride_menu_tally(const sc_snapshot *s, const sc_stadium_parameters *p, sc_menu_line out[5]);
/// RideRig.debugTitle: the debug menu's name for a level (sc_repeat_state): Normal, Hot dog cannon, Whaley 2D, Balk,
/// Interlude.
const char *sc_ride_debug_title(int state);

struct sc_flight;
/// RideRig.whaleyAimTarget: a fired shot owns Whaley's gaze until its last arrival (sc_flight_active_age, the flight
/// may be NULL); otherwise he looks where a held or locked reticle aims. False for neither.
bool sc_ride_whaley_aim(const sc_snapshot *s, const sc_stadium_parameters *p, const sc_figure *figures, int figure_count,
                        const struct sc_flight *flight, sc_v3f *out);

// MARK: CartPose

/// The cart as drawn on its four independently lifted wheels (chapter 28).
typedef struct sc_cart_pose {
    /// The shell's resting body point and its axes: x right, y up, z aft.
    sc_v3f body, right, up, aft;
    /// The plane through the lifted hubs: its rise at the car's centre, the roll (left side up) and the pitch (nose
    /// up), radians.
    float rise, roll, pitch;
    /// The hub centres at their lifts, in the core's wheel order.
    sc_v3f wheels[4];
    sc_v3f driver;
    /// The turret centre: the dish, barrel and cradle stay where the core aims and launches from.
    sc_v3f turret;
    /// The turntable's seat on the deck's race (it follows the shell) and the strut's two pivots.
    sc_v3f race, lower, upper;
    /// Where the shell carries the two bubble outlets.
    sc_v3f outlets[2];
} sc_cart_pose;

/// RideRig.driverSeat: the flame driver's seat in the shell's frame.
extern const sc_v3f sc_cart_driver_seat;
/// StadiumRideFit.rideHeight: the body above its wheel centres.
#define SC_RIDE_HEIGHT 0.25f

sc_cart_pose sc_cart_pose_make(const sc_snapshot *s, const sc_stadium_parameters *p, const fc_fitting *fitting);
sc_v3f sc_cart_on_body(const sc_cart_pose *pose, sc_v3f local);
/// The strut's unit axis and length.
sc_v3f sc_cart_strut(const sc_cart_pose *pose, float *length);
/// Where the strut's three stages start along it from the lower pivot.
void sc_cart_strut_stages(const sc_cart_pose *pose, const fc_fitting *fitting, float out[3]);
/// RideRig.rotate: v about a unit axis by an angle, right-handed.
sc_v3f sc_rotate(sc_v3f v, sc_v3f axis, float angle);

// MARK: DetailSwitch

/// DetailBands.fine: from this projected size, in physical pixels, the fine detail shows (chapter 19).
#define SC_DETAIL_FINE 96.0f
/// DetailBands.referenceDisplayPixels: the accepted ride view on a phone, 844 points at 3x.
#define SC_DETAIL_REFERENCE_PIXELS 2532.0f

typedef struct sc_detail_switch {
    float cutoff, band;
    bool shown;
} sc_detail_switch;

sc_detail_switch sc_detail_switch_make(float cutoff);
bool sc_detail_switch_update(sc_detail_switch *d, float pixels);
/// DetailBands.pixels: the projected size, in physical pixels, of `length` metres at `distance`.
float sc_detail_pixels(float length, float distance, float fov_degrees, float display_pixels);

#ifdef __cplusplus
}
#endif

#endif
