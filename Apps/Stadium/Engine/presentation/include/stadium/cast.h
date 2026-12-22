// The spectators (milestone 3b): who sits where and how each is posed, as StadiumKit casts, seats and depicts them,
// ported from the Swift with no renderer.
//
//   Variation (stadium/variation.h)            cosmetic choices from the seed, a role, an index and a channel
//   ResolvedSkin.variant                       a role's variant for an instance
//   CrowdCast                                  the interactive spectators: age role, accommodation and variant
//   VenueLayout                                the neighbours in family groups, aisles and bays kept clear
//   PersonFrame.seated                         where a seated person goes in the scene
//   CrowdPerformance.state                     each spectator's pose, signal and gaze at a tick
//   PortraitContext                            a spectator's key, frame, hand targets and collectible, a neighbour's
//                                              depiction, and the occupied seats the seating is built for
//   FigureAnchoring.anchors, .phoneHold        the anchors read off the posed parts, and the phone on the palms
//   CollectibleArt.tilt, PeopleScene           where the featured fan's collectible stands and how its head turns
//   StadiumScene.mirrorPhone                   the phone in the visitor's hands
//
// A person's figure frame is an sc_frame: x the person's right, y up, z backward (PersonFrame's right, up and back).
// The posing itself is stadium/people.h's: a depiction here is a skeleton, and sc_person_pose turns it into the joints
// of the baked file. The arithmetic is the Swift's, Float where it uses Float and Double where it uses Double.

#ifndef STADIUM_CAST_H
#define STADIUM_CAST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stadium/audio.h"
#include "stadium/deliveries.h"
#include "stadium/people.h"
#include "stadium/presentation.h"
#include "stadium/stadium.h"
#include "stadium/variation.h"

#ifdef __cplusplus
extern "C" {
#endif

// MARK: A package's people

/// The people roles (SkinRole), spectators first.
typedef enum sc_cast_role {
    SC_ROLE_CHILD,
    SC_ROLE_TEEN,
    SC_ROLE_ADULT,
    SC_ROLE_OLDER_ADULT,
    SC_ROLE_PITCHER,
    SC_ROLE_CATCHER,
    SC_ROLE_BATTER,
    SC_ROLE_OFFICIAL,
    SC_ROLE_INFIELDER,
    SC_ROLE_OUTFIELDER,
    SC_ROLE_RUNNER,
    SC_CAST_ROLES
} sc_cast_role;

/// SkinRole's raw values: "spectator.child", "spectator.teen", "spectator.adult", "spectator.olderAdult",
/// "field.pitcher", ..., "field.runner".
extern const char *const sc_cast_role_names[SC_CAST_ROLES];
/// The role named, or -1.
int sc_cast_role_named(const char *name);

#define SC_CAST_VARIANTS 8

// MARK: The board's looks

/// SupportLook: a seat's or a wheelchair's style and paints.
typedef struct sc_support_look {
    int style;
    sc_paint frame, cushion, tyre;
} sc_support_look;

/// SupportLook.field: the look a package without a support recipe keeps.
extern const sc_support_look sc_support_look_field;

/// The constructed props the board draws (FieldGeometry.Prop): the close-ups' foods, the phone's shell and the
/// collectible's body and head, and field coverage's ball, glove and bat (milestone 5a).
typedef enum sc_board_prop {
    SC_BOARD_HOT_DOG,
    SC_BOARD_BUN,
    SC_BOARD_MUSTARD,
    SC_BOARD_PHONE,
    SC_BOARD_COLLECTIBLE_BODY,
    SC_BOARD_COLLECTIBLE_HEAD,
    /// The baseball (SC_BOARD_BALL is the board's programme of the ball).
    SC_BOARD_BASEBALL,
    SC_BOARD_GLOVE,
    SC_BOARD_BAT,
    SC_BOARD_PROPS
} sc_board_prop;

/// Each one's library prop (fc_prop) and its name in assets.json (hotDog, bun, mustard, phone, collectibleBody,
/// collectibleHead, ball, glove and bat).
extern const int sc_board_prop_library[SC_BOARD_PROPS];
extern const char *const sc_board_prop_names[SC_BOARD_PROPS];

#define SC_PROP_SLOTS 24
/// A constructed prop's paints by library slot (fc_slot), as FieldGeometry.propParts colours its parts by slot name.
typedef struct sc_prop_paints {
    int count;
    int slots[SC_PROP_SLOTS];
    sc_paint paints[SC_PROP_SLOTS];
} sc_prop_paints;

/// RideRig.BoardBadge: the fictional home side's badge on field coverage, its short name and colours from the
/// package's team.home recipe, and whether it draws Field r2's folded tab beside the name. Not shown without the recipe
/// or with an empty short name.
typedef struct sc_board_badge {
    bool shown;
    char short_name[64];
    sc_paint primary, secondary;
    bool folded_tab;
} sc_board_badge;

/// The board's looks (DD-ENG-41), as PortraitContext, CollectibleArt.art and the result strip read them from a
/// package: the close-up's outline weight, the seat's and the wheelchair's looks, ItemArt's style and paints, the
/// phone's back and screen, the collectible's style and paints, the result marks' paints, and, where the props are
/// constructed, each prop's paints by slot. Milestone 5a adds field coverage's: the ball's paint, the bat's and the
/// glove's where they are not constructed, the worn turf's and the home badge.
typedef struct sc_board_looks {
    float outline;
    sc_support_look seat, wheelchair;
    int item_style;
    sc_paint bun, filling, stripe;
    sc_paint phone_back, phone_screen;
    int collectible_style;
    sc_paint collectible_body, collectible_head, collectible_cap, collectible_lit;
    sc_paint correct, incorrect;
    sc_prop_paints props[SC_BOARD_PROPS];
    /// PortraitContext.ballPaint (prop.ball's leather, Look.white without), FieldCast.equipment's prop.bat wood and
    /// prop.glove leather, and RideRig.wearPieces' effect.wear worn colour.
    sc_paint ball, bat_wood, glove_leather, worn;
    sc_board_badge badge;
} sc_board_looks;

/// The looks with no recipe at all: PortraitContext's, CollectibleArt's and the result strip's defaults.
sc_board_looks sc_board_looks_default(void);
bool sc_board_looks_equal(const sc_board_looks *a, const sc_board_looks *b);
/// A constructed prop's paint for a slot: the package's, else the library's first-study colour.
sc_paint sc_prop_paint(const sc_board_looks *l, int board_prop, int slot);
/// FieldGeometry.propParts' primitives for a board prop (the library's unit, the near detail, eight rings and fourteen
/// segments); `lit` builds the collectible's rim lit. Returns the count, which can exceed cap.
int sc_board_prop_parts(int board_prop, bool lit, fc_part *out, int cap);
/// The same at a unit of its own (none when not positive) and a detail (0 near, 1 middle), as field coverage asks for
/// its ball, glove and bat.
int sc_board_prop_parts_at(int board_prop, double unit, int detail, bool lit, fc_part *out, int cap);
/// The board's looks from a package's recipes (what stadium-bake records).
void sc_board_looks_load(const sc_package *p, bool constructed_props, sc_board_looks *out);
/// PortraitContext.outline from display.portrait's "outline" number (NULL or not a number: 1), bounded to 0.5...3.
float sc_portrait_outline(const sc_json *number);

/// What the presentation reads from a package to cast and seat its people: each role's variants in the manifest's
/// order, the neighbours' budget, ConstructedStyle's switches, the seat support's style and the standing adult height.
typedef struct sc_cast_package {
    int count[SC_CAST_ROLES];
    sc_person people[SC_CAST_ROLES][SC_CAST_VARIANTS];
    /// venue.seat's count: how many neighbours VenueLayout may seat.
    int companions;
    /// ConstructedStyle: the library builds the venue (and so the chairs), the ride, and the props.
    bool constructed_venue, constructed_ride, constructed_props;
    /// SupportLook.style for a seat: rounded (ellipsoids) or stacked (boxes).
    bool rounded_seat;
    /// FieldGeometry.adultHeight: the first adult named adult-cap (else the first adult), standing, in metres.
    float adult_height;
    /// PortraitContext.markStyle (effect.residue), and the thought cloud's palette and style (signal.thought).
    sc_mark_style marks;
    sc_thought_palette thought;
    int thought_style;
    /// What the board's close-ups draw with besides the people's own colours.
    sc_board_looks board;
    /// What AudioPalette reads from each audio role's recipe (milestone 5d): sc_audio_palette_make makes the palette.
    sc_audio_recipe audio[SC_AUDIO_ROLES];
} sc_cast_package;

/// A baked package's cast (Apps/Stadium/Assets/<package>): assets.json's "cast", "board" and "audio", and each person
/// file's extras.
bool sc_cast_package_read(const char *assets_dir, sc_cast_package *out, char *error, size_t size);
/// The same from a skin package itself (what the bake reads).
bool sc_cast_package_load(const sc_package *p, sc_cast_package *out, char *error, size_t size);

/// FigureBuild.standingHeads times the bare head height.
float sc_cast_standing_height(const fc_figure_build *b);

/// ResolvedSkin.variant: the variant of a role an instance takes in a namespace ("interactive", "companion",
/// "field"), or -1 when the package has none for the role.
int sc_cast_variant(const sc_cast_package *p, int role, int64_t seed, int64_t instance, const char *name_space);

// MARK: CrowdCast

/// CrowdCast.accessibleSeats: the front-row seats with a seat-free bay, each holding one wheelchair user.
#define SC_ACCESSIBLE_SEATS 2
extern const int sc_accessible_seats[SC_ACCESSIBLE_SEATS];

typedef struct sc_cast_member {
    /// The figure index; -1 for a figure the package cannot cast.
    int index;
    int role, variant;
    bool wheelchair;
} sc_cast_member;

typedef struct sc_crowd_cast {
    int count;
    /// One per figure, in figure order.
    sc_cast_member *members;
} sc_crowd_cast;

/// CrowdCast.ageRole's bounds on the spectator's age unit: a child below the first, a teen below the second, an adult
/// below the third and an older adult above it.
#define SC_CAST_CHILD_BELOW 0.2
#define SC_CAST_TEEN_BELOW 0.34
#define SC_CAST_ADULT_BELOW 0.82
/// FieldGeometry.adultHeight with no adult in the package, in metres.
#define SC_CAST_ADULT_HEIGHT 1.832f
/// CrowdCast.ageRole: child, teen, adult or older adult, in a stable mix.
int sc_crowd_age_role(int64_t seed, int index);
/// CrowdCast.cast: every figure of the stands, cast.
void sc_crowd_cast_make(sc_crowd_cast *out, const sc_cast_package *p, int64_t seed, const sc_stands *stands);
void sc_crowd_cast_free(sc_crowd_cast *c);
/// CrowdCast.member: the figure's member, or NULL.
const sc_cast_member *sc_crowd_cast_member(const sc_crowd_cast *c, int index);
/// The member's person in its package.
const sc_person *sc_cast_person(const sc_cast_package *p, int role, int variant);

// MARK: VenueLayout

/// FamilyConfiguration, in its order.
typedef enum sc_family {
    SC_FAMILY_ADULT_AND_CHILD,
    SC_FAMILY_SIBLINGS_WITH_CARER,
    SC_FAMILY_ADULTS,
    SC_FAMILY_MULTIGENERATIONAL,
    SC_FAMILY_LARGE,
    SC_FAMILIES
} sc_family;
/// The configurations' raw values: "adultAndChild", ..., "largeFamily".
extern const char *const sc_family_names[SC_FAMILIES];

/// FamilyConfiguration.companions: the companions' roles for a member's role, or -1 when the mix cannot include it.
int sc_family_companions(int configuration, int member_role, int variety, int out[4]);

/// VenueLayout's measurements.
#define SC_VENUE_SEAT_PITCH 0.62f
#define SC_VENUE_GROUP_GAP 0.9f
#define SC_VENUE_AISLE_HALF_WIDTH 0.8f
#define SC_VENUE_BAY_CLEAR 1.6f
#define SC_VENUE_AISLE_EVERY 8
/// A bay's reach beyond the clear space: it runs from the wheelchair user's seat (0.45 + bayClear) to their right.
#define SC_VENUE_BAY_CHAIR 0.45f
/// A companion's turn toward their member: 0.08 rad and up to 0.08 more from the seed (twice that for a repeat).
#define SC_VENUE_TURN_BASE 0.08f
#define SC_VENUE_TURN_SPREAD 0.08f

typedef struct sc_companion {
    /// CompanionID: the group (its member's figure index) and the place in the group.
    int group, position;
    int role, variant;
    /// A stand-in figure at the neighbour's own seat, for the shared seated fit.
    sc_figure seat;
    /// Along the row from the member, metres, positive to the member's right; a small turn toward the member, radians,
    /// positive to the left; where the neighbour looks at rest, in face space.
    float offset, yaw, gaze[2];
} sc_companion;

typedef struct sc_seating_group {
    int member, configuration;
    bool two_sided;
    int companion_count;
    sc_companion companions[4];
    /// Companions the plan wanted but a reserved space, the next group's gap or the budget ruled out.
    int skipped;
} sc_seating_group;

typedef enum sc_reservation_kind { SC_RESERVATION_AISLE, SC_RESERVATION_BAY } sc_reservation_kind;

/// A reserved stretch of a row, as arc positions in metres from the row's seat 0.
typedef struct sc_reservation {
    int kind, row;
    float from, to;
} sc_reservation;

typedef struct sc_venue_layout {
    int group_count;
    sc_seating_group *groups;
    int reservation_count;
    sc_reservation *reservations;
} sc_venue_layout;

/// VenueLayout.pitch: one interactive seat's share of a row's arc.
float sc_venue_pitch(const sc_stands *stands, int row);
/// VenueLayout.seat: a stand-in figure at an arc position of a row.
sc_figure sc_venue_seat(const sc_stands *stands, int row, float arc);
/// VenueLayout.rightward: 1 when a member's right runs toward increasing arc positions, else -1.
float sc_venue_rightward(const sc_stands *stands);
/// VenueLayout.reservations: the aisles of every row, then each accessible bay; returns the count (out may be NULL).
int sc_venue_reservations(const sc_stands *stands, const int *accessible, int accessible_count, sc_reservation *out, int cap);
/// VenueLayout.build: every member's group, from the seed.
void sc_venue_layout_make(sc_venue_layout *out, const sc_cast_package *p, const sc_crowd_cast *cast, int64_t seed, const sc_stands *stands);
void sc_venue_layout_free(sc_venue_layout *v);
/// The group of a member, or NULL.
const sc_seating_group *sc_venue_group(const sc_venue_layout *v, int member);
/// VenueLayout.companions' count.
int sc_venue_companion_count(const sc_venue_layout *v);

// MARK: People at a tick

/// PersonState: the pose (fc_pose), the signal (fc_signal) and the pupils' offset in face space.
typedef struct sc_person_state {
    int pose, signal;
    float gaze[2];
} sc_person_state;

bool sc_person_state_equal(const sc_person_state *a, const sc_person_state *b);

/// A resolved depiction: the person, its accommodation, its state and its posed skeleton (in the figure frame).
typedef struct sc_depiction {
    const sc_person *person;
    bool wheelchair;
    sc_person_state state;
    fc_skeleton skeleton;
} sc_depiction;

/// PersonDepiction.seated: the skeleton for a state and hand targets (NULL for none), the feet on a wheelchair's
/// footplate for a wheelchair user.
void sc_depiction_seated(sc_depiction *out, const sc_person *person, bool wheelchair, const sc_person_state *state, float head_height,
                         const fc_hand_targets *targets);
/// PersonDepiction.standing, with FieldCast's side lean (the official's).
void sc_depiction_standing(sc_depiction *out, const sc_person *person, const sc_person_state *state, float crouch, float side,
                           const fc_hand_targets *targets);

/// FigureAnchors.
typedef struct sc_anchors {
    sc_v3f seat, head, crown, gaze, face, torso, left_grip, right_grip, thought, left_foot, right_foot;
} sc_anchors;

#define SC_DEPICTION_PARTS 160
/// The depiction's parts (FigureConstruction.build: the library's for Field, the stacked port's for Shapes), and the
/// joint each rides on (joint_of may be NULL); returns the count, or -1.
int sc_depiction_parts(const sc_depiction *d, fc_part *out, int cap, int *joint_of);
/// FigureAnchoring.anchors, from the posed parts.
void sc_depiction_anchors(const sc_depiction *d, sc_anchors *out);
/// The same from parts already built.
void sc_anchors_from_parts(const sc_depiction *d, const fc_part *parts, int count, sc_anchors *out);
/// FigureConstruction.facePoint in the person's style.
sc_v3f sc_depiction_face_point(const sc_depiction *d, float u, float v, float lift);

/// PersonFrame.seated: facing the field, turned by yaw, so the bare head centre lands on the figure's head target.
sc_frame sc_person_frame_seated(const sc_figure *f, const sc_person *person, float head_height, float yaw);

/// What a view needs to depict the spectators consistently: StadiumKit's PortraitContext.
typedef struct sc_people {
    const sc_cast_package *package;
    int64_t seed;
    sc_stands stands;
    int figure_count;
    const sc_figure *figures;
    sc_crowd_cast cast;
    sc_venue_layout venue;
    /// The stands' head height, metres.
    float head_height;
} sc_people;

/// Casts and seats a session's spectators (the figures must outlive the context).
void sc_people_make(sc_people *out, const sc_cast_package *p, const sc_stadium_parameters *parameters, const sc_figure *figures, int figure_count);
void sc_people_free(sc_people *c);

/// RideRig.onHisPhone: the phone visitor while he is not catching.
bool sc_on_his_phone(const sc_snapshot *s, int figure);
/// CrowdPerformance.state: one resolved activity per person and tick.
sc_person_state sc_crowd_performance_state(const sc_snapshot *s, int figure);
/// PortraitContext.holdsCollectible: the featured fan holds the collectible until a receiving pose frees the hand.
bool sc_holds_collectible(const sc_snapshot *s, int figure);

/// PersonKey: everything that decides a spectator's posed appearance; equal keys draw identical geometry.
typedef struct sc_person_key {
    int role, variant;
    bool wheelchair;
    sc_person_state state;
    bool holding;
} sc_person_key;

bool sc_person_key_equal(const sc_person_key *a, const sc_person_key *b);
/// PortraitContext.key: false for a figure with no member.
bool sc_spectator_key(const sc_people *c, const sc_snapshot *s, int figure, sc_person_key *out);
/// PortraitContext.frame: false for a figure with no member.
bool sc_spectator_frame(const sc_people *c, int figure, sc_frame *out);
/// PortraitContext.depiction: the hands go to the phone or the collectible in figure-local space.
bool sc_spectator_depiction(const sc_people *c, int figure, const sc_person_key *key, sc_depiction *out);

/// PortraitContext.fieldPhoneSpread.
#define SC_FIELD_PHONE_SPREAD 0.2f
/// RideRig.phoneTilt: Shapes' phone leans back toward the face by this angle about the fan's side.
#define SC_PHONE_TILT 0.6f
/// PortraitContext.collectibleTarget: where the left hand holds the collectible, in figure space.
sc_v3f sc_collectible_target(const fc_figure_build *b);

/// A decorative neighbour's state (seated, happy, its own gaze), depiction and frame: PortraitContext.depiction(_:).
sc_person_state sc_companion_state(const sc_companion *c);
void sc_companion_depiction(const sc_people *c, const sc_companion *companion, sc_depiction *out);
sc_frame sc_companion_frame(const sc_people *c, const sc_companion *companion);

/// FieldGeometry.occupiedSeats: every member on its fitted contact (a wheelchair user's kind 2), then every
/// neighbour. Returns the count (out may be NULL).
int sc_people_occupied_seats(const sc_people *c, fc_seat *out, int cap);

// MARK: The collectible and the phone

/// CollectibleArt.tilt: the head's turn about the frame's back axis, ticks after the hand lift.
float sc_collectible_tilt(int ticks_since_lift);
/// PortraitContext.collectibleBase: the pedestal in the holding palm, in the scene.
sc_v3f sc_collectible_base(const sc_anchors *a, const sc_frame *placed);

/// Where the featured fan's collectible stands, PeopleScene.mirrorCollectible: the body's frame in the scene, the head's
/// turn (a frame within the body's, which the head and face take), the holder's signal and whether the cue is lit.
typedef struct sc_collectible_shown {
    sc_frame body, head;
    int signal;
    bool lit;
} sc_collectible_shown;

/// false while no fan holds it. reduced_motion keeps the head upright and lights the cue while a request is live.
bool sc_people_collectible(const sc_people *c, const sc_snapshot *s, bool reduced_motion, sc_collectible_shown *out);

/// The phone in the visitor's hands (StadiumScene.mirrorPhone), its frame in the scene: x across the screen, y along
/// it, the screen toward +z (prop-phone's frame). false while no visitor holds one.
bool sc_people_phone(const sc_people *c, const sc_snapshot *s, sc_frame *out);

#ifdef __cplusplus
}
#endif

#endif
