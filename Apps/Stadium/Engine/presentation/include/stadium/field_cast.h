// The field population (milestone 3b): StadiumKit's FieldCast (Presentation/FieldCast.swift), ported from the Swift
// with no renderer. A pitcher, batter, catcher, plate official, four infielders, three outfielders and the runners the
// core's occupied bases call for; every pose follows the core's ball and call, and nothing here decides a play.
//
//   cast                         who stands where, facing what, crouched how far
//   isVisible, state             a runner only on an occupied base; each athlete's pose, signal, heading, gaze and the
//                                hands' part in the play (the pitcher's toss, set and follow-through, the selected
//                                fielder's catch, recovery and hold, the reactions to a call)
//   frame, depiction             where the athlete stands and the skeleton his hands' targets give
//   equipment                    the glove on the fielding hand and the bat in the batter's, as the files are framed
//   numeral, capDevice           Field r2's back numbers and cap devices, as parts to tessellate
//   ballPosition                 the one ball both views draw: the core's, riding in the glove after a catch
//
// Scene coordinates and figure frames as in stadium/cast.h.

#ifndef STADIUM_FIELD_CAST_H
#define STADIUM_FIELD_CAST_H

#include <stdbool.h>

#include "stadium/cast.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SC_FIELD_ATHLETES 14

typedef struct sc_athlete {
    char name[24];
    int role, variant;
    /// The ground under the athlete and his facing at rest, in the scene.
    sc_v3f ground, facing;
    float crouch;
    /// For a runner, the base whose occupancy shows him; -1 otherwise.
    int base;
} sc_athlete;

typedef struct sc_field_cast {
    const sc_cast_package *package;
    int count;
    sc_athlete athletes[SC_FIELD_ATHLETES];
    /// Field r2's batter holds a constructed bat with both hands (chapter 18).
    bool bat_gripped;
    sc_pitcher_parameters pitch;
    /// Chapter 25's clocks: the balk interval (the result caption's) and the completed coverage's.
    int balk_ticks, coverage_ticks;
} sc_field_cast;

/// FieldCast's constants.
#define SC_FIELD_REACT_TICKS 90
#define SC_FIELD_HEADINGS 16
#define SC_FIELD_TOSS_BIN 4
#define SC_FIELD_FOLLOW_BIN 5
#define SC_FIELD_FOLLOW_TICKS 30
#define SC_FIELD_LUNGE_TICKS 6
#define SC_FIELD_RECOVERY_BINS 6
#define SC_FIELD_RECOVERY_BIN 3
#define SC_FIELD_REACH_BIN 0.1f
#define SC_FIELD_OFFICIAL_LEAN -0.3f
#define SC_FIELD_LOW_GLOVE 0.12f
#define SC_FIELD_LEAP_MAX 0.6f
#define SC_FIELD_GROUND_CROUCH 1.7f
/// The accepted world ball's radius.
#define SC_FIELD_WORLD_BALL 0.12f
/// The bat's study unit: grip midpoint to tip spans the accepted 0.84 m, 181.5 units of the study.
#define SC_FIELD_BAT_LENGTH 0.84f
#define SC_FIELD_BAT_STUDY 181.5f
#define SC_FIELD_BAT_UNIT (SC_FIELD_BAT_LENGTH / SC_FIELD_BAT_STUDY)
/// The accepted bat direction (FieldCast.batDirection, before it is made a unit vector) and the grip's half length in
/// study units.
#define SC_FIELD_BAT_X 0.25f
#define SC_FIELD_BAT_Y 0.9f
#define SC_FIELD_BAT_Z 0.45f
#define SC_FIELD_BAT_GRIP 12.5f

/// FieldCast.cast: the athletes, cast from the package by the seed (namespace "field").
void sc_field_cast_make(sc_field_cast *out, const sc_cast_package *p, int64_t seed, const sc_stadium_parameters *parameters);
/// The athlete's person.
const sc_person *sc_field_person(const sc_field_cast *c, int i);
/// The athlete named, or -1.
int sc_field_athlete_named(const sc_field_cast *c, const char *name);

/// AthleteAction.
typedef enum sc_athlete_action {
    SC_ACTION_NONE,
    /// The pitcher's throwing hand through the toss cycle; `bin` counts SC_FIELD_TOSS_BIN ticks from the toss start.
    SC_ACTION_TOSS,
    /// The pitcher's empty hand at the set while the ball is in a bubble.
    SC_ACTION_SET,
    /// After the release; `bin` counts SC_FIELD_FOLLOW_BIN ticks.
    SC_ACTION_FOLLOW_THROUGH,
    /// The selected glove at the catch point (`reach`, the catch height bin) and the recovery (`phase`).
    SC_ACTION_CATCHING,
    /// The caught ball held in the glove before the chest.
    SC_ACTION_HOLDING
} sc_athlete_action;

/// AthleteState: equal states draw identical athletes.
typedef struct sc_athlete_state {
    int pose, signal;
    /// The facing in sixteenths of a turn.
    int heading;
    float gaze[2];
    int action, bin, reach, phase;
    /// The selected fielder's step and leap toward the catch point, scene metres.
    sc_v3f offset;
} sc_athlete_state;

bool sc_athlete_state_equal(const sc_athlete_state *a, const sc_athlete_state *b);

bool sc_field_is_visible(const sc_field_cast *c, int i, const sc_snapshot *s);
int sc_field_heading(sc_v3f v);
sc_v3f sc_field_facing(int heading);
/// FieldCast.selected: the athlete the core's fielding names from the tick it ends the throw; false for none.
bool sc_field_selected(const sc_field_cast *c, const sc_snapshot *s, int *athlete, int *at);
/// FieldCast.fielding: the selected athlete when he carries a glove.
bool sc_field_fielding(const sc_field_cast *c, const sc_snapshot *s, int *athlete, int *at);
bool sc_field_carries_glove(const sc_field_cast *c, int i);
/// FieldCast.homeSide: the defending club.
bool sc_field_home_side(int role);
/// The expression table (chapter 25).
int sc_field_signal(const sc_field_cast *c, int i, const sc_snapshot *s);
sc_athlete_state sc_field_state(const sc_field_cast *c, int i, const sc_snapshot *s);
/// FieldCast.gaze: the pupils toward a point, in tenths.
void sc_field_gaze(sc_v3f ground, sc_v3f facing, sc_v3f point, float out[2]);

float sc_field_glove_top(const sc_field_cast *c, int i);
int sc_field_catch_reach(const sc_field_cast *c, int i, float height);
/// The drawn field's ground under a scene point (the library's mound), and a ball on it.
float sc_field_ground_height(sc_v3f p);
sc_v3f sc_field_on_ground(sc_v3f p);

sc_frame sc_field_frame(const sc_field_cast *c, int i, const sc_athlete_state *state);
void sc_field_depiction(const sc_field_cast *c, int i, const sc_athlete_state *state, sc_depiction *out);
/// FieldCast.pocket: a ball seated in the glove's pocket, in figure space.
sc_v3f sc_field_pocket(const sc_field_cast *c, int i, const fc_skeleton *s);
/// FieldCast.gloveFrame: the palm's frame, turned half a turn about the hand when its pocket would face the wearer.
void sc_field_glove_frame(sc_v3f x, sc_v3f y, sc_v3f z, sc_v3f out[3]);
/// FigureConstruction.along: a frame whose y runs from a to b, x near the person's right.
void sc_figure_along(sc_v3f a, sc_v3f b, sc_v3f out[3]);
/// The ball as both views draw it.
sc_v3f sc_field_ball_position(const sc_field_cast *c, const sc_snapshot *s);

/// What an athlete carries, as its file is framed: the glove (prop-glove) or the bat (prop-bat), in his figure frame
/// with the file's units in its axes' lengths.
typedef enum sc_kit { SC_KIT_NONE, SC_KIT_GLOVE, SC_KIT_BAT } sc_kit;

typedef struct sc_equipment {
    int kit;
    sc_frame frame;
} sc_equipment;

/// FieldCast.equipment, from the depiction's parts (sc_depiction_parts).
sc_equipment sc_field_equipment(const sc_field_cast *c, int i, const sc_depiction *d, const fc_part *parts, int count);

/// The back number (none for the official) and whether the athlete wears numbered Field r2 club marks.
int sc_field_number(const sc_field_cast *c, int i);
bool sc_field_has_marks(const sc_field_cast *c, int i);
/// The marks as boxes on the posed parts, slot FC_PAINT_ACCENT or FC_PAINT_SHIRT; each returns the count written.
int sc_field_numeral(const sc_field_cast *c, int i, const sc_depiction *d, const fc_part *parts, int count, fc_part *out, int cap);
int sc_field_cap_device(const sc_field_cast *c, int i, const sc_depiction *d, const fc_part *parts, int count, fc_part *out, int cap);

#ifdef __cplusplus
}
#endif

#endif
