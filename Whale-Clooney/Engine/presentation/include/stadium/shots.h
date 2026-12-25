// The board's coverage of the fans (milestone 3d): the close-ups StadiumKit projects into the board's 480 by 270 point
// picture, ported from the Swift with no renderer.
//
//   RideRig.CrewShot, .crewSize, Look            a picture: its backdrop, its pieces in painter's order, its outline
//   Projector                                    a camera's points, depths, ellipsoid outlines and visible box faces
//   Cameras.crew, .crewFan, .crewFocus, .portrait   the close-up's camera, widened to keep what it frames
//   PortraitDrawing.person, .marks, .hull        a posed person, its support and its marks, as pieces
//   SupportArt.constructedChair                  Field r2's chair in a close-up
//   ItemArt.parts, CollectibleArt.model          the food and the collectible, as parts
//   RideRig.cloudPieces, .itemPieces, .deliveryPieces, .collectiblePieces, .backdrop, .portraitBounds,
//   .neighbourPieces, .crewShot, .fanShot        the featured fan's close-up and the phone visitor's
//   RideRig.resultOnJumbotron, .ResultMark       the result the board carries, and its mark
//   ShotDrawing, ResultStrip                     the picture and the strip painted on the face (stadium/canvas.h)
//
// The arithmetic is the Swift's, Float where it uses Float and Double where it uses Double, in its order. A picture's
// points are the board's points, y down from its top left.

#ifndef STADIUM_SHOTS_H
#define STADIUM_SHOTS_H

#include <stdbool.h>

#include "stadium/canvas.h"
#include "stadium/cast.h"
#include "stadium/fans.h"
#include "stadium/field_cast.h"

#ifdef __cplusplus
extern "C" {
#endif

/// RideRig.crewSize: the board's picture, points.
#define SC_CREW_W 480.0f
#define SC_CREW_H 270.0f

/// RideRig.CrewShot.Part, in the Swift's order.
typedef enum sc_shot_part {
    SC_SHOT_PART_TORSO,
    SC_SHOT_PART_HEAD,
    SC_SHOT_PART_HAND,
    SC_SHOT_PART_DOLL,
    SC_SHOT_PART_GLOW,
    SC_SHOT_PART_DOLL_HEAD,
    SC_SHOT_PART_THOUGHT_BUBBLE,
    SC_SHOT_PART_THOUGHT_SYMBOL,
    SC_SHOT_PART_HOT_DOG,
    SC_SHOT_PART_BALL,
    SC_SHOT_PART_PLAYER,
    SC_SHOT_PART_PLAYER_HEAD,
    SC_SHOT_PART_CAP,
    SC_SHOT_PART_LEGS,
    SC_SHOT_PART_PHONE,
    SC_SHOT_PART_PUPIL,
    SC_SHOT_PART_MOUTH,
    SC_SHOT_PART_ACCESSORY,
    SC_SHOT_PART_LIMB,
    SC_SHOT_PART_MARK,
    SC_SHOT_PART_SEAT,
    SC_SHOT_PART_BADGE,
    SC_SHOT_PART_NEIGHBOUR,
    SC_SHOT_PART_NEIGHBOUR_FACE,
    SC_SHOT_PART_WEAR,
    /// A link of a constructed chain (a seam, a ribbon, a sausage): shaded like its neighbours, without an outline.
    SC_SHOT_PART_TRACE,
    SC_SHOT_PARTS
} sc_shot_part;

extern const char *const sc_shot_part_names[SC_SHOT_PARTS];
/// Part.isFlat: flat parts draw without shading or an outline.
bool sc_shot_part_flat(int part);

/// The most points a piece holds: an outline of 18 segments merged with its joined forms, a cloud's clipped shape.
#define SC_SHOT_POINTS 96

/// RideRig.CrewShot.Piece: a polygon in the picture's points (or a disc, for a radius), its paint and light, and its
/// distance from the camera, by which the picture orders its pieces.
typedef struct sc_shot_piece {
    int part;
    int count;
    sc_v2f points[SC_SHOT_POINTS];
    float radius;
    sc_paint paint;
    double light;
    float depth;
    /// The field participant a piece of field coverage belongs to; -1 here.
    int athlete;
} sc_shot_piece;

/// The Field broadcast draws the diamond behind the depth-sorted artwork. The camera is inactive
/// (zero field of view) for fan portraits, shots into the stands and the Shapes package.
typedef struct sc_infield_view {
    sc_pinhole camera;
    sc_v3f rubber;
    int count;
    sc_v3f contacts[SC_FIELD_ATHLETES];
} sc_infield_view;

void sc_infield_draw(const sc_infield_view *view, sc_canvas *c);

/// RideRig.CrewShot: the backdrop, the pieces, farthest first, and the outline weight for shaded pieces.
typedef struct sc_shot {
    sc_paint backdrop;
    float outline;
    int count, capacity;
    sc_shot_piece *pieces;
    sc_infield_view infield;
} sc_shot;

void sc_shot_init(sc_shot *s);
void sc_shot_free(sc_shot *s);
void sc_shot_clear(sc_shot *s);
/// A new piece at the end, its points empty (NULL only when memory runs out).
sc_shot_piece *sc_shot_add(sc_shot *s, int part, sc_paint paint, double light, float depth);
/// CrewShot.parts(_:)'s count.
int sc_shot_count(const sc_shot *s, int part);
/// The pieces sorted farthest first, keeping the order of pieces at the same depth.
void sc_shot_sort(sc_shot *s);
bool sc_shot_equal(const sc_shot *a, const sc_shot *b);

/// Paint.lit: each channel times k, at most 1.
sc_paint sc_paint_lit(sc_paint p, double k);

// MARK: Projector

typedef struct sc_projector {
    sc_pinhole camera;
    float w, h, tan_half;
} sc_projector;

sc_projector sc_projector_make(const sc_pinhole *camera);
bool sc_projector_point(const sc_projector *p, sc_v3f q, sc_v2f *out);
float sc_projector_depth(const sc_projector *p, sc_v3f q);
/// The exact perspective outline of an ellipsoid; returns `segments`, or 0 when the camera is inside it or a point does
/// not project.
int sc_projector_ellipsoid(const sc_projector *p, sc_v3f centre, sc_v3f ax, sc_v3f ay, sc_v3f az, sc_v3f radii, int segments, sc_v2f *out);

typedef struct sc_box_face {
    sc_v2f points[4];
    sc_v3f normal, mid;
} sc_box_face;

/// A box's visible faces, each with its outward normal and centre; returns the count.
int sc_projector_box(const sc_projector *p, sc_v3f centre, sc_v3f ax, sc_v3f ay, sc_v3f az, sc_v3f radii, sc_box_face out[6]);

/// Look.light: the camera-side fill that keeps a face legible when the sun hits it edge-on.
double sc_look_light(sc_v3f normal, sc_v3f toward_eye);

// MARK: Cameras

/// Cameras.crewFocus: how far the crew's camera has closed in on the incident's fan, 0..1.
double sc_camera_crew_focus(const sc_snapshot *s);
/// Cameras.crew(on:focus:): above and in front of a fan, so the row behind cannot enter the shot.
sc_pinhole sc_camera_crew_on(const sc_figure *f, double focus);
/// Cameras.crew: the incident's fan with room for the thought reel; false without an incident.
bool sc_camera_crew(const sc_snapshot *s, const sc_figure *figures, int figure_count, sc_pinhole *out);
/// Cameras.crewFan: the phone visitor, closing in as the visit turns in; false without a visit.
bool sc_camera_crew_fan(const sc_snapshot *s, const sc_figure *figures, int figure_count, const sc_stadium_parameters *p, sc_pinhole *out);
/// Cameras.portrait: the field of view widened about the same target until every point fits inside the margin.
sc_pinhole sc_camera_portrait(const sc_pinhole *base, const sc_v3f *points, int count, float margin);

// MARK: PortraitDrawing

/// FigurePart: a primitive in a frame of its own, with its paint.
typedef struct sc_figure_part {
    char name[24];
    /// 0 an ellipsoid, 1 a box (fc_part's).
    int shape;
    sc_v3f centre, ax, ay, az, radii;
    sc_paint paint;
} sc_figure_part;

sc_figure_part sc_figure_part_from(const fc_part *p, sc_paint paint);

/// PortraitDrawing.Subject: who a drawing shows.
typedef enum sc_portrait_subject { SC_SUBJECT_SPECTATOR, SC_SUBJECT_NEIGHBOUR, SC_SUBJECT_ATHLETE } sc_portrait_subject;

/// PortraitDrawing.part(_:as:): what a part of a subject draws as.
int sc_portrait_part(const char *name, int subject);
/// PortraitDrawing.hull: the convex hull (Andrew's monotone chain), counterclockwise; returns the count.
int sc_portrait_hull(const sc_v2f *points, int count, sc_v2f *out);

/// The person's parts as FigureParts, in their figure frame, painted with their own colours; returns the count.
int sc_person_figure_parts(const sc_depiction *d, sc_figure_part *out, int cap);
/// SupportArt.constructedChair: Field r2's chair for close-ups, matching the seating mesh.
int sc_constructed_chair(const sc_depiction *d, const sc_support_look *look, sc_figure_part *out, int cap);
/// PortraitContext.support: what a person sits on in a close-up.
int sc_portrait_support(const sc_cast_package *pkg, const sc_depiction *d, sc_figure_part *out, int cap);

/// PortraitDrawing.person: every visible part of a person placed in the scene, with their support.
void sc_portrait_person(const sc_depiction *d, const sc_frame *frame, const sc_projector *p, const sc_figure_part *support, int support_count,
                        int subject, sc_shot *out);
/// PortraitDrawing.marks: condiment marks lifted above the receiving surfaces.
void sc_portrait_marks(const sc_mark *marks, int count, const sc_depiction *d, const sc_frame *frame, const sc_mark_style *style,
                       const sc_projector *p, sc_shot *out);

// MARK: Food and the collectible

/// ItemArt.parts: one food unit in item-local coordinates, long axis along x; returns the count.
int sc_item_parts(const sc_cast_package *pkg, int item, sc_figure_part *out, int cap);

#define SC_COLLECTIBLE_PARTS 96
#define SC_COLLECTIBLE_STRIPS 2

/// CollectibleArt.model: the collectible's parts and face, turned by its tilt, lit or not.
typedef struct sc_collectible_model {
    int count;
    sc_figure_part parts[SC_COLLECTIBLE_PARTS];
    int strip_count;
    fc_face_strip strips[SC_COLLECTIBLE_STRIPS];
    sc_paint strip_paints[SC_COLLECTIBLE_STRIPS];
} sc_collectible_model;

void sc_collectible_model_make(const sc_cast_package *pkg, int signal, float tilt, bool lit, sc_collectible_model *out);

// MARK: The close-ups

/// What the close-ups draw from: StadiumKit's PortraitContext.
typedef struct sc_shot_context {
    const sc_people *people;
    const sc_presenter *presenter;
    const sc_stadium_parameters *parameters;
    bool reduced_motion;
} sc_shot_context;

/// Look.tiers, .gardenSeat and .wall, which the close-ups' backdrops are lit from, and Look.phoneBox, the phone's size
/// where a package does not construct it.
extern const sc_paint sc_look_tiers[3], sc_look_garden_seat, sc_look_wall;
extern const float sc_look_phone_box[3];

/// RideRig.cloudPieces: a thought's cloud and symbols in the camera-facing plane through its anchor, moved inward
/// (never its origin) when the cloud would leave the picture sideways, within 4 points of either side; added to `out`.
void sc_cloud_pieces(const sc_thought_frame *frame, sc_v3f anchor, const sc_cast_package *pkg, const sc_projector *p, sc_shot *out);

/// RideRig.backdrop: the fan's tier behind the close-up.
sc_paint sc_shot_backdrop(const sc_stadium_parameters *p, int figure);

/// RideRig.crewShot: the featured person, their thought, held collectible, marks and food, framed together; false when
/// the board has no featured fan to show.
bool sc_crew_shot(const sc_shot_context *c, const sc_snapshot *s, sc_shot *out);
/// A seated fan with a question about the call. Uses the crew's portrait framing without starting a request.
bool sc_question_fan_shot(const sc_shot_context *c, const sc_snapshot *s, int fan, sc_shot *out);
/// RideRig.fanShot: the phone visitor, with the same hand, phone and marks as the world; false without a visit.
bool sc_fan_shot(const sc_shot_context *c, const sc_snapshot *s, sc_shot *out);
/// RideRig.liveShot for the fan's coverage: the phone visitor while the crew covers him; false otherwise (the ball's
/// and the pitcher's coverage are sc_live_shot's, stadium/coverage.h).
bool sc_live_fan_shot(const sc_shot_context *c, const sc_snapshot *s, sc_shot *out);

/// RideRig.resultOnJumbotron: the crew programme's result, else the last result while it shows.
bool sc_ride_result_on_jumbotron(const sc_snapshot *s, const sc_stadium_parameters *p, sc_alarm_result *out);

// MARK: The board's face (StadiumViews.swift)

/// ShotDrawing.draw: the backdrop over the whole canvas, then each piece in order: a glow's radial fade or a shaded
/// disc, else a polygon in its paint (lit by the piece's light unless flat) with an outline 1.5 points wide times the
/// shot's outline weight (none for flat pieces and traces). The canvas is the 480 by 270 face, or a multiple of it.
void sc_shot_draw(const sc_shot *shot, sc_canvas *c);

/// The result strip's height on the face: 48 points over Whaley's programme, else 57 (JumbotronFace).
#define SC_RESULT_STRIP_HEIGHT 57.0f
#define SC_RESULT_STRIP_HEIGHT_WHALEY 48.0f

/// ResultStrip: a band along the face's bottom edge in the mark's colour at 0.85 opacity, a white disc 0.8 of its height
/// across in the middle, and the mark itself in its colour, a check for a success and a cross otherwise, 0.44 of the
/// height in size (SF Symbols' checkmark and xmark at black weight, drawn as round-ended strokes).
void sc_result_strip_draw(sc_canvas *c, int result, float height, sc_paint correct, sc_paint incorrect);

#ifdef __cplusplus
}
#endif

#endif
