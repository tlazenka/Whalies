// The board's field coverage (milestone 5a): the ball's, the pitcher's and the infield's pictures StadiumKit projects
// into the board's 480 by 270 point picture from the press box, ported from the Swift with no renderer.
//
//   Cameras.pressBox, .fromPressBox, .crewBall, .crewPitcher, .crewInfield   the press box's cameras
//   RideRig.InfieldCut, .infieldCutTicks, .infieldCut                        the infield's five cuts on the tick's clock
//   FeedDetail, DetailBands.coarse, .feedScale                               the display's detail switches
//   FieldCast.equipment, as parts                                            the glove and the bat the board draws
//   RideRig.Shot, .field, .seamPieces, .wearPieces, .standsRow               field coverage, its ball and its turf
//   RideRig.ballShot, .pitcherShot, .infieldShot, .liveShot                  the programmes
//   StadiumSession.crewLive                                                  the live coverage's camera
//
// The arithmetic is the Swift's (Model/BallShot.swift, Model/Cameras.swift, Model/FieldGeometry.swift,
// Presentation/FieldCast.swift), Float where it uses Float and Double where it uses Double, in its order. A picture's
// points are the board's points, y down from its top left.

#ifndef STADIUM_COVERAGE_H
#define STADIUM_COVERAGE_H

#include <stdbool.h>

#include "stadium/field_cast.h"
#include "stadium/shots.h"

#ifdef __cplusplus
extern "C" {
#endif

/// Look's field coverage paints and sizes: the grass and the dirt behind the subject, and the ball enlarged with its
/// glow so they stay visible on the board; the dirt reaches this far round the mound and the plate.
extern const sc_paint sc_look_field, sc_look_dirt;
#define SC_LOOK_BASEBALL 0.2f
#define SC_LOOK_BALL_GLOW 0.5f
#define SC_LOOK_DIRT_REACH 5.0f

// MARK: The press box's cameras

/// Cameras.pressBox: the scene point every field camera looks from.
sc_v3f sc_camera_press_box(void);
#define SC_BALL_PICTURE_HEIGHT 6.0f
#define SC_PITCHER_PICTURE_HEIGHT 3.5f
/// Cameras.fromPressBox: the press box's camera on a target, framing `picture_height` metres across the picture there.
sc_pinhole sc_camera_from_press_box(sc_v3f target, float picture_height);
/// Cameras.crewBall: the ball where the core has it.
sc_pinhole sc_camera_crew_ball(const sc_snapshot *s);
/// Cameras.crewPitcher: the pitcher's middle.
sc_pinhole sc_camera_crew_pitcher(const sc_stadium_parameters *p);

/// RideRig.InfieldCut: the infield's places in the order the board cuts between them.
typedef enum sc_infield_cut { SC_CUT_MOUND, SC_CUT_PLATE, SC_CUT_FIRST, SC_CUT_SECOND, SC_CUT_THIRD, SC_INFIELD_CUTS } sc_infield_cut;

extern const char *const sc_infield_cut_names[SC_INFIELD_CUTS];
/// InfieldCut.target and .pictureHeight.
sc_v3f sc_infield_cut_target(int cut, const sc_stadium_parameters *p);
float sc_infield_cut_picture_height(int cut);
/// RideRig.infieldCutTicks and .infieldCut: each cut holds 240 ticks, on the simulation's tick so a replay cuts alike.
#define SC_INFIELD_CUT_TICKS 240
int sc_infield_cut_at(int tick);
/// Cameras.crewInfield: the mound is the pitcher's camera; the rest frame their places from the press box.
sc_pinhole sc_camera_crew_infield(int cut, const sc_stadium_parameters *p);

/// StadiumSession.crewLive: the camera of the coverage the crew has on: the ball's, the pitcher's or the phone
/// visitor's; false while the crew is free.
bool sc_crew_live(const sc_snapshot *s, const sc_figure *figures, int figure_count, const sc_stadium_parameters *p, sc_pinhole *out);

// MARK: The display's detail switches

/// DetailBands.coarse: under this projected size, in physical pixels, small marks merge into larger ones.
#define SC_DETAIL_COARSE 24.0f
/// DetailBands.feedScale: physical pixels per feed pixel on the board's smaller rendition (75 points tall at 146 m).
#define SC_DETAIL_FEED_SCALE 0.835f

#define SC_FEED_SWITCHES 32
/// FeedDetail.ballSeams: the ball's seams' key among the athletes' indices.
#define SC_FEED_BALL_SEAMS (-1)

/// FeedDetail: the board's detail switches kept between frames, one per athlete for his marks and one for the ball's
/// seams; a cut to another programme starts them afresh.
typedef struct sc_feed_detail {
    bool has_shot;
    int shot;
    int count;
    int keys[SC_FEED_SWITCHES];
    sc_detail_switch switches[SC_FEED_SWITCHES];
} sc_feed_detail;

void sc_feed_detail_init(sc_feed_detail *f);
/// FeedDetail.begin: a frame of programme `shot`.
void sc_feed_detail_begin(sc_feed_detail *f, int shot);
/// FeedDetail.update: whether detail `key` shows at this projected size; its first frame sets its cutoff and decides
/// by it alone.
bool sc_feed_detail_update(sc_feed_detail *f, int key, float pixels, float cutoff);

// MARK: Field coverage

/// What field coverage draws from besides the close-ups' context: the field's athletes, and the board's detail
/// switches (NULL decides each frame alone, as a PortraitContext without them does).
typedef struct sc_coverage_context {
    sc_shot_context shot;
    const sc_field_cast *field;
    sc_feed_detail *feed_detail;
} sc_coverage_context;

/// FieldCast.equipment as the board draws it, in the athlete's figure frame: Field r2's constructed glove or bat, else
/// one glove or one bat in the package's leather or wood; nothing for an official or a runner. Returns the count.
int sc_field_equipment_parts(const sc_field_cast *c, int i, const sc_depiction *d, sc_figure_part *out, int cap);
/// FieldCast.marks as parts in the athlete's own colours: the back number and the cap device. Returns the count.
int sc_field_marks_parts(const sc_field_cast *c, int i, const sc_depiction *d, sc_figure_part *out, int cap);

/// RideRig.standsRow: the stands' row whose ring a point has reached; false inside the wall.
bool sc_stands_row(sc_vec3 point, const sc_stadium_parameters *p, int *row);
/// RideRig.wearPieces: the worn turf within `radius` metres of what the camera looks at, flat on the ground, in the
/// grid's cells' order (the Swift walks its dictionary), behind everything standing on it.
void sc_wear_pieces(const sc_turf_wear *wear, sc_v3f target, float radius, sc_paint worn, const sc_projector *p, sc_shot *out);

/// RideRig.ballShot: the ball from the press box, the athletes, the turf and, in the stands, the fans round it, over
/// the grass, the dirt or the tier it is over.
void sc_ball_shot(const sc_coverage_context *c, const sc_snapshot *s, sc_shot *out);
/// RideRig.pitcherShot: the pitcher's middle, over the dirt.
void sc_pitcher_shot(const sc_coverage_context *c, const sc_snapshot *s, sc_shot *out);
/// RideRig.infieldShot: this tick's infield cut, over the dirt.
void sc_infield_shot(const sc_coverage_context *c, const sc_snapshot *s, sc_shot *out);
/// RideRig.liveShot: the ball's, the pitcher's or the phone visitor's coverage; false while the crew is free.
bool sc_live_shot(const sc_coverage_context *c, const sc_snapshot *s, sc_shot *out);

#ifdef __cplusplus
}
#endif

#endif
