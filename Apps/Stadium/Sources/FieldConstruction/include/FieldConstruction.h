// FieldConstruction: portable C geometry for the Field package (Revision 2).
//
// Every builder turns bounded design parameters into triangle meshes grouped by material slot. StadiumKit
// hands the slots to RealityKit with the package's colours; the Records/Field preview renderer draws the
// same meshes for review. Nothing here reads files, allocates threads or touches the simulation.

#ifndef FIELD_CONSTRUCTION_H
#define FIELD_CONSTRUCTION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/// Material slots. Swift maps each slot to a package colour and a finish by its name.
typedef enum fc_slot {
    // Venue structure
    FC_SLOT_STRUCTURE = 0,
    FC_SLOT_STRUCTURE_SHADE,
    FC_SLOT_RECESS,
    FC_SLOT_STEEL,
    FC_SLOT_ROOF,
    FC_SLOT_ROOF_UNDER,
    FC_SLOT_WALL_GLASS,
    FC_SLOT_MULLION,
    FC_SLOT_LIT,
    FC_SLOT_RAIL,
    FC_SLOT_SEAT,
    FC_SLOT_SEAT_BAND,
    FC_SLOT_SEAT_BRACKET,
    FC_SLOT_LANDING,
    FC_SLOT_PLANTER,
    FC_SLOT_FOLIAGE,
    FC_SLOT_FOLIAGE_HIGH,
    FC_SLOT_STEM,
    FC_SLOT_DISTANT,
    FC_SLOT_DISTANT_FAR,
    FC_SLOT_RIDGE,
    FC_SLOT_FASCIA,
    // Field surfaces
    FC_SLOT_PILE,
    FC_SLOT_PILE_TURNED,
    FC_SLOT_PILE_JOINT,
    FC_SLOT_BACKING,
    FC_SLOT_CLAY,
    FC_SLOT_CLAY_EDGE,
    FC_SLOT_LINE,
    FC_SLOT_BASE,
    FC_SLOT_BOUNDARY,
    // Identity
    FC_SLOT_HOME,
    FC_SLOT_HOME_ACCENT,
    FC_SLOT_VISITOR,
    FC_SLOT_VISITOR_ACCENT,
    FC_SLOT_LETTERING,
    FC_SLOT_OVERPAINT,
    // Board housing
    FC_SLOT_BEZEL,
    FC_SLOT_CASE,
    FC_SLOT_CASE_SHADE,
    // Car
    FC_SLOT_PAINT,
    FC_SLOT_SPLASH,
    FC_SLOT_GLAZING,
    FC_SLOT_TRIM,
    FC_SLOT_LAMP,
    FC_SLOT_LAMP_REAR,
    FC_SLOT_RIM,
    FC_SLOT_TYRE,
    FC_SLOT_HUB,
    // Props
    FC_SLOT_BUN,
    FC_SLOT_BUN_CUT,
    FC_SLOT_SAUSAGE,
    FC_SLOT_SAUSAGE_TIP,
    FC_SLOT_MUSTARD,
    FC_SLOT_KETCHUP,
    FC_SLOT_BALL,
    FC_SLOT_SEAM,
    FC_SLOT_GLOVE,
    FC_SLOT_GLOVE_POCKET,
    FC_SLOT_GLOVE_WEB,
    FC_SLOT_BAT,
    FC_SLOT_BAT_GRIP,
    FC_SLOT_BONE,
    FC_SLOT_MARINE,
    FC_SLOT_SKIN,
    FC_SLOT_INK,
    FC_SLOT_PHONE_BACK,
    FC_SLOT_PHONE_BUMPER,
    FC_SLOT_SCREEN,
    FC_SLOT_DISH_TOP,
    FC_SLOT_DISH_EDGE,
    FC_SLOT_DISH_PANEL,
    // Turf wear
    FC_SLOT_WEAR_BRUSHED,
    FC_SLOT_WEAR_FLAT,
    FC_SLOT_FRINGE,
    // Car, added in Milestone K: the wheel's spokes apart from its ring (chapter 19)
    FC_SLOT_SPOKE,
    // Terraces, added in Revision 3 (chapter 24): the padded front face, the upper ring and the garden's paving
    FC_SLOT_PADDING,
    FC_SLOT_TIER_UPPER,
    FC_SLOT_GARDEN_PAVING,
    // Bullpen Cart hood graffiti, used only with car.fieldFinish.
    FC_SLOT_HOOD_BLACK,
    FC_SLOT_HOOD_GOLD,
    FC_SLOT_HOOD_GREEN,
    FC_SLOT_HOOD_WHITE,
    FC_SLOT_HOOD_CYAN,
    FC_SLOT_HOOD_RED,
    FC_SLOT_COUNT
} fc_slot;

/// The number of slots, for callers that cannot see the enum's last value.
int fc_slot_count(void);

/// How a slot is lit: Swift picks a RealityKit material from this, the preview renderer a shading model.
typedef enum fc_finish {
    FC_FINISH_MATTE = 0,
    FC_FINISH_SATIN,
    FC_FINISH_GLOSS,
    FC_FINISH_METAL,
    FC_FINISH_GLASS,
    FC_FINISH_EMISSIVE,
    /// Metal with a broader, softer reflection than FC_FINISH_METAL.
    FC_FINISH_BRUSHED
} fc_finish;

/// The slot's stable name, its project-authored first-study colour (sRGB 0...1) and its finish.
const char *fc_slot_name(int slot);
void fc_slot_default_color(int slot, float rgb[3]);
fc_finish fc_slot_finish(int slot);

// MARK: Parameters

/// Named numbers: package recipe values flattened to dotted keys, plus accepted-build measurements.
typedef struct fc_params fc_params;

fc_params *fc_params_create(void);
void fc_params_destroy(fc_params *params);
void fc_params_set(fc_params *params, const char *key, double value);
double fc_params_get(const fc_params *params, const char *key, double fallback);
int fc_params_count(const fc_params *params);

// MARK: Meshes

/// Triangles grouped by slot. Positions and normals are three floats per vertex; indices are triangles.
typedef struct fc_mesh fc_mesh;

fc_mesh *fc_mesh_create(void);
void fc_mesh_destroy(fc_mesh *mesh);
void fc_mesh_clear(fc_mesh *mesh);
uint32_t fc_mesh_vertex_count(const fc_mesh *mesh, int slot);
uint32_t fc_mesh_index_count(const fc_mesh *mesh, int slot);
const float *fc_mesh_positions(const fc_mesh *mesh, int slot);
const float *fc_mesh_normals(const fc_mesh *mesh, int slot);
const uint32_t *fc_mesh_indices(const fc_mesh *mesh, int slot);
uint32_t fc_mesh_triangle_total(const fc_mesh *mesh);
/// Axis-aligned bounds of every vertex, or of one slot when slot >= 0; returns 0 when empty.
int fc_mesh_bounds(const fc_mesh *mesh, int slot, float lo[3], float hi[3]);

// MARK: Builders

/// The library's revision; a construction change that alters any mesh bumps it.
int fc_revision(void);

/// The static Field venue in scene coordinates (stadium x, y and negated z): ground, markings, terraces,
/// shell, glazing, roof, outfield decks, overlooks, canopies, planting, signage panels and the distant layer.
void fc_build_venue(fc_mesh *mesh, const fc_params *params);

/// The drawn field's ground at stadium (x, z), in metres above the field's datum: the venue's mound around
/// (0, mound_z), its plateau at the accepted rubber height, and zero beyond it (chapter 25: the presented ball and a
/// fielder's step rest on what is drawn).
float fc_field_ground(float x, float z, float mound_z, float rubber);

/// One seat slot along a row, from the session's seating layout.
typedef struct fc_seat {
    /// Seat contact point on the row floor, in stadium coordinates.
    float x, floor, z;
    /// The direction the occupant faces, in stadium turns (0 faces +z).
    float heading;
    /// Seat surface above the row floor fitted to the occupant; 0 for an empty seat.
    float contact;
    /// 0 empty, 1 occupied chair, 2 wheelchair space (no pan or bracket).
    int kind;
} fc_seat;

/// Every chair along the three rows: fitted occupied chairs from the layout and empty chairs between them,
/// keeping aisles, accessible bays and their landings clear. Scene coordinates.
void fc_build_seating(fc_mesh *mesh, const fc_params *params, const fc_seat *occupied, int count);

/// One chair of the seating: its ring, arc position from seat 0 (metres), seat contact, radius and whether a person sits in it.
typedef struct fc_chair {
    int row;
    float arc, contact, radius;
    int occupied;
} fc_chair;

/// The chairs fc_build_seating builds, ring by ring in arc order (chapter 24's occupancy record counts the empty ones).
/// Returns the count; with a NULL `out` only counts.
int fc_seating_chairs(const fc_params *params, const fc_seat *occupied, int count, fc_chair *out, int cap);

/// The pieces fc_build_seating draws the seating from, so that it can also be drawn from pieces built once: the
/// standard chair (the dished pan and the back), the booster and foot step under a higher contact, the side brackets,
/// and the seat-end plates at the aisles.
typedef enum fc_seat_piece_kind {
    FC_SEAT_PIECE_CHAIR,
    FC_SEAT_PIECE_BOOSTER,
    FC_SEAT_PIECE_STEP,
    FC_SEAT_PIECE_BRACKET,
    FC_SEAT_PIECE_END_PLATE,
} fc_seat_piece_kind;

/// One piece at its seat frame, in stadium coordinates: the origin on the row floor at the seat point, y up, z behind
/// the occupant and x = cross(y, forward), as fc_build_seating builds its chairs before it turns the seating into
/// scene coordinates.
typedef struct fc_seat_piece {
    int kind;
    float origin[3], x[3], y[3], z[3];
    /// The booster's base above the origin (0.50, the standard pan, in the stands) and its height; the step's height.
    float base, height;
    /// The plate's side: +1 with the aisle on the occupant's right (increasing arc), -1 on the left.
    float side;
    /// Raylib Field's mouldings and trim, selected by seat.fieldFinish. Other callers keep the plain shell.
    int field_finish;
} fc_seat_piece;

/// Every piece fc_build_seating draws for the occupants, in its order: ring by ring, each chair followed by its booster
/// and step, then the brackets and plates chair by chair. Returns the count; with a NULL `out` only counts.
int fc_seating_pieces(const fc_params *params, const fc_seat *occupied, int count, fc_seat_piece *out, int cap);

/// One piece as fc_build_seating draws it, added to the mesh in scene coordinates. Every piece fc_seating_pieces
/// lists, built in its order into an empty mesh, is fc_build_seating's mesh bit for bit.
void fc_build_seat_piece(fc_mesh *mesh, const fc_seat_piece *piece);

/// Set car.fieldFinish to 1 for the raylib Field livery on the body, road wheel and delivery housing.
/// The ride car's body in car-local coordinates (x right, y up, z aft; origin at the resting body point).
void fc_build_car(fc_mesh *mesh, const fc_params *params);

/// One road wheel in wheel-local coordinates: the axle runs along x, the outer face toward +x.
void fc_build_wheel(fc_mesh *mesh, const fc_params *params);

/// The delivery mount's decorative housing. Part 0: housing, bearing and Whaley's cradle in turret-local coordinates
/// (origin at the turret centre, -z along the turret heading). Part 1: the barrel in its own frame, centred on its
/// pitch pivot with the muzzle toward -z. Neither moves an accepted anchor or effect origin. Parts 2 to 5, the service
/// fitting (chapter 28) that keeps the serving dish joined to the rocking deck: 2 the turntable on the deck's race (deck
/// frame, origin at the race centre, the strut's lower ball on top); 3, 4 and 5 the telescoping strut's lower sleeve,
/// middle stage and upper tube, each along +y of its own frame (fc_fitting says where each one starts).
void fc_build_mount(fc_mesh *mesh, const fc_params *params, int part);

/// The service fitting's measurements. The strut runs from its lower pivot, `lower` above the race centre on the deck,
/// to its upper pivot, `upper` below the turret centre; `turret` and `race` are their heights above the ground at rest.
/// Stage 0 (the lower sleeve) starts at the lower pivot, stage 2 (the upper tube) ends at the upper pivot, and stage 1
/// starts `middle` along the strut from the lower pivot, for the pivots `distance` apart.
typedef struct fc_fitting {
    float turret, race, lower, upper;
    float stage[3], radius[3];
    float middle;
} fc_fitting;

fc_fitting fc_mount_fitting(const fc_params *params, float distance);

/// Chapter 28: the moving shell on four independently lifted wheels. `lift` is each hub's rise in the core's wheel
/// order (rear left, rear right, front left, front right), `side`, `front` and `back` the hubs' accepted offsets.
/// Writes the least-squares plane through the lifted hubs: out[0] its rise at the car's centre, out[1] the roll (a
/// positive angle about the forward axis lifts the left side) and out[2] the pitch (a positive angle about the right
/// axis lifts the nose), in radians.
void fc_car_pose(float side, float front, float back, const float lift[4], float out[3]);

/// The board housing in board-local coordinates: x along the active width, y up, z toward the viewer,
/// origin at the centre of the active plane, which the housing never covers.
void fc_build_board(fc_mesh *mesh, const fc_params *params);

/// Hand props (chapter 18), each in its own frame, metres:
/// - hot dog, bun, mustard: centred, x along the long axis, y up, z across (the delivery item frame);
/// - ball: centred; glove: the heel at the wrist, y toward the fingertips, z out of the pocket;
/// - bat: the knob at the origin, y toward the barrel's end (grip centres 16 and 41 study units along);
/// - collectible body and head: the pedestal's underside at the origin, y up, facing -z (the head rides the collar);
/// - phone: centred, x across the screen, y along it, the live screen facing +z.
/// Parameters: "prop.unit" (metres per study unit; each prop has an accepted default), "prop.detail" (0 close,
/// 1 far: drops stitches, cut faces and fine ribbon segments), "collectible.lit" (the pedestal rim carries the cue).
typedef enum fc_prop {
    FC_PROP_HOT_DOG = 0,
    FC_PROP_BUN,
    FC_PROP_MUSTARD,
    FC_PROP_BALL,
    FC_PROP_GLOVE,
    FC_PROP_BAT,
    FC_PROP_COLLECTIBLE_BODY,
    FC_PROP_COLLECTIBLE_HEAD,
    FC_PROP_PHONE,
    FC_PROP_COUNT
} fc_prop;

/// One primitive of a prop: an ellipsoid (shape 0) or a box (shape 1) with its own right-handed axes and radii (half
/// extents for a box), in the prop's frame. Names ending in "~" belong to a chain that close-ups draw without outlines.
typedef struct fc_part {
    char name[16];
    int shape;
    int slot;
    float centre[3], ax[3], ay[3], az[3], radii[3];
} fc_part;

/// The prop's primitives; returns how many it has. With a NULL `out` only the count is returned; otherwise at most
/// `cap` are written.
int fc_prop_parts(int prop, const fc_params *params, fc_part *out, int cap);

/// Tessellate the same primitives by default. With prop.fieldFinish set to 1 the raylib Field bake fits
/// continuous surfaces to the food, ball and phone. The board still uses fc_prop_parts in the same frame.
void fc_build_prop(fc_mesh *mesh, int prop, const fc_params *params);

/// One worn cell of the accepted wear grid (stadium x and z of its centre, half its side).
typedef struct fc_wear_cell {
    float x, z, half;
    /// 1 brushed pile, 2 flattened pile, 3 exposed backing (the accepted level thresholds).
    uint8_t stage;
    /// Sides whose neighbour is less worn, where a broken fringe of fibres stands: 1 -x, 2 +x, 4 -z, 8 +z.
    uint8_t open;
    /// Stable per cell, so the same wear always draws the same fringe.
    uint32_t seed;
} fc_wear_cell;

/// Worn turf: brushed and flattened pile, exposed backing inside a broken fringe. Scene coordinates, above the
/// pile and below every marking.
void fc_build_wear(fc_mesh *mesh, const fc_params *params, const fc_wear_cell *cells, int count);

// MARK: Field figures (Revision 3)
//
// The Field (rounded) people: skeleton, parts, mouths, anchors, resting slots, grip and mark placement. StadiumKit
// builds Field people from these, and the review renderer draws the same ones. Figure-local coordinates: x to the
// person's right, y up, z backward, so the face looks along -z. Lengths are in bare-head heights unless noted.
// Pairs are [left, right].

/// Construction proportions (the Swift FigureBuild).
typedef struct fc_figure_build {
    float head, width, depth, neck, torso, thigh, shin, foot, upperArm, forearm, shoulders, hips, chest, limb, lean;
} fc_figure_build;

/// In the order of the Swift FigurePoseKind.
typedef enum { FC_POSE_SEATED, FC_POSE_REQUEST, FC_POSE_RECEIVING, FC_POSE_STRUCK, FC_POSE_PHONE, FC_POSE_STANCE, FC_POSE_TRACK,
               FC_POSE_REACT } fc_pose;
/// In the order of the Swift FaceSignal.
typedef enum { FC_SIGNAL_PENSIVE, FC_SIGNAL_HAPPY, FC_SIGNAL_ALARMED, FC_SIGNAL_WHISTLING, FC_SIGNAL_TONGUE_OUT,
               FC_SIGNAL_EXASPERATED } fc_signal;
typedef enum { FC_HAIR_CROP, FC_HAIR_SHORT, FC_HAIR_LONG, FC_HAIR_BUN, FC_HAIR_CURLY, FC_HAIR_BALD } fc_hair;
typedef enum { FC_SLEEVES_SHORT, FC_SLEEVES_LONG } fc_sleeves;
typedef enum { FC_LEGWEAR_TROUSERS, FC_LEGWEAR_SHORTS, FC_LEGWEAR_SKIRT } fc_legwear;
typedef enum { FC_ACCESSORY_NONE, FC_ACCESSORY_CAP, FC_ACCESSORY_GLASSES, FC_ACCESSORY_SUNHAT, FC_ACCESSORY_HEADBAND,
               FC_ACCESSORY_SCARF } fc_accessory;
typedef enum { FC_PATTERN_PLAIN, FC_PATTERN_BANDS, FC_PATTERN_STRIPE, FC_PATTERN_PANEL, FC_PATTERN_BAND, FC_PATTERN_SIDES } fc_pattern;
/// A figure part's colour region; the look supplies the colours. Carried in fc_part.slot for figure parts.
typedef enum { FC_PAINT_SKIN, FC_PAINT_SHIRT, FC_PAINT_LOWER, FC_PAINT_SHOES, FC_PAINT_HAIR, FC_PAINT_ACCENT, FC_PAINT_INK,
               FC_PAINT_OPEN, FC_PAINT_TONGUE, FC_PAINT_SOLE } fc_figure_paint;

/// The sole's colour for a shoe colour (FC_PAINT_SOLE): a light sole under a darker shoe and a dark one under a lighter
/// shoe, switching at luminance 0.465 where both give the same contrast, so the sole differs from the upper by at least
/// 0.28 in luminance whatever the variant (chapter 23).
void fc_figure_sole_colour(const float shoes[3], float out[3]);

typedef struct fc_figure_look {
    int hair, sleeves, legwear, accessory, pattern;
} fc_figure_look;

/// The face sheet: pupil radius per bare head height, eye spacing and height and the mouth height in face space.
typedef struct fc_face_sheet {
    float pupil, eyeSpacing, eyeHeight, mouthHeight;
} fc_face_sheet;

/// A posed skeleton (the Swift FigureSkeleton); `seatHeight` is the seat above the floor, zero for standing people.
typedef struct fc_skeleton {
    float hip[3], neck[3], head[3];
    /// Head pitch about local x; positive tips the chin down.
    float nod;
    float shoulders[2][3], elbows[2][3], hands[2][3], hips[2][3], knees[2][3], ankles[2][3], toes[2][3];
    float seatHeight;
    /// Both soles rest on the floor or a support.
    int planted;
} fc_skeleton;

/// Hand targets that override a pose's own reach, figure-local.
typedef struct fc_hand_targets {
    int set[2];
    float at[2][3];
} fc_hand_targets;

/// The seat height that puts the bare head centre at `headHeight` above the row floor in the resting pose.
/// The largest share of an arm's length a seated grip may use (chapter 21: the elbow stays bent at the lap, chest, phone
/// and catch, and the palm reaches without stretching). The raised request arm alone may straighten.
#define FC_GRIP_REACH 0.94f

float fc_figure_seat_height(const fc_figure_build *b, float headHeight);

/// A seated person. A NULL `seat` fits the seat to the head target; thighs slope between 8 and 24 degrees to plant
/// both soles where the legs reach, otherwise the feet hang. `targets` may be NULL.
void fc_figure_seated(const fc_figure_build *b, int pose, float headHeight, const float *seat, const fc_hand_targets *targets,
                      fc_skeleton *out);

/// A standing athlete or official with soles at y = 0; crouch bends the knees.
void fc_figure_standing(const fc_figure_build *b, int pose, float crouch, const fc_hand_targets *targets, fc_skeleton *out);

/// The same stance with the trunk tipped sideways by `side` radians about the hip, toward the figure's right when positive
/// (chapter 25: the plate official's upper body offset within the accepted stance). Feet, neck and head stay upright.
void fc_figure_standing_leaning(const fc_figure_build *b, int pose, float crouch, float side, const fc_hand_targets *targets,
                                fc_skeleton *out);

/// A wheelchair user's feet on the footplate, whatever their stature, clear of the chair's own deck.
void fc_figure_support_feet(const fc_figure_build *b, float wheelchairSeat, fc_skeleton *s);

/// The Field figure's parts in the Swift construction's order and names; `slot` holds an fc_figure_paint. `gaze` moves
/// the pupils in face space (-1...1 each axis). Returns the count; with a NULL `out` only counts.
int fc_figure_parts(const fc_figure_build *b, const fc_figure_look *look, const fc_face_sheet *face, const fc_skeleton *s,
                    float gazeX, float gazeY, fc_part *out, int cap);

/// Whether a figure part is fine detail: shown only while the person is at least DetailBands.fine tall in the picture
/// (chapter 19). The nose, thumbs, cuffs, hems, soles, neckline, cap band and side hair masses stay inside or close to the
/// silhouette, so leaving them out at a distance keeps the silhouette, the colour breaks, the team bands and every anchor.
int fc_figure_fine_part(const char *name);

#define FC_STRIP_POINTS 8
/// One flat face mark: a strip between an upper and a lower row of points, lifted just off the skin.
typedef struct fc_face_strip {
    char name[8];
    int paint;
    int upperCount, lowerCount;
    float upper[FC_STRIP_POINTS][3], lower[FC_STRIP_POINTS][3];
} fc_face_strip;

/// The mouth for a signal, each shape registered so its visible centre sits on the face's mouth point (chapter 22).
/// Returns the number of strips (one, or two for tongue out).
int fc_figure_mouth(const fc_figure_build *b, const fc_face_sheet *face, const fc_skeleton *s, int signal, fc_face_strip *out,
                    int cap);

/// The registration shift, in face space, that centres a signal's visible mouth on the mouth point.
float fc_figure_mouth_shift(int signal);

/// A point on the rounded face from face space (u across, v chin -1 to crown 1); `lift` raises marks off the skin.
void fc_figure_face_point(const fc_figure_build *b, const fc_skeleton *s, float u, float v, float lift, float out[3]);

/// Attachment points (the Swift FigureAnchors).
typedef struct fc_figure_anchors {
    float seat[3], head[3], crown[3], gaze[3], face[3], torso[3], leftGrip[3], rightGrip[3], thought[3], leftFoot[3], rightFoot[3];
} fc_figure_anchors;

void fc_figure_anchor_points(const fc_part *parts, int count, const fc_figure_build *b, const fc_skeleton *s, fc_figure_anchors *out);

/// A placed item: a centre and a right-handed frame whose ax runs along the item.
typedef struct fc_placement {
    float centre[3], ax[3], ay[3], az[3];
} fc_placement;

/// One of the sixteen recipient-relative resting places: lap and chest, the shoulders, the head's top and sides,
/// last across the face. Each lies at its own angle so the pile reads as loose food (chapter 27).
void fc_figure_slot(int index, const fc_figure_build *b, const fc_skeleton *s, fc_placement *out);

/// A slot's turn about the vertical in degrees; zero for the two sideways slots beside the head. Shared with Shapes,
/// which keeps its own slot positions but lays its arrivals at the same angles (chapter 27 is a shared rule).
float fc_figure_slot_turn(int index);

/// How far a delivered item's centre stands off the palm's face: the hot dog's half depth (56 mm) less 6 mm of contact.
#define FC_GRIP_LIFT 0.05f

/// The receiving hand's grip: the left hand, the item across the palm and resting on its face (FigureAnchoring.grip).
void fc_figure_grip(const fc_part *parts, int count, const fc_skeleton *s, fc_placement *out);

/// The phone visitor's phone (RideRig.phoneTilt and FigureAnchoring.phoneHold): between both palms, tilted 0.6 radians
/// toward the face, its back (6 mm behind its centre) resting 3 mm into the higher palm within the phone's 88 by 168 mm
/// footprint, so the hands always hold it and neither pokes through the screen.
void fc_figure_phone_hold(const fc_part *parts, int count, fc_placement *out);

/// In the order of the Swift MarkRegion.
typedef enum { FC_MARK_LEFT_CHEEK, FC_MARK_RIGHT_CHEEK, FC_MARK_CHEST_LEFT, FC_MARK_CHEST_RIGHT, FC_MARK_BELLY, FC_MARK_LEFT_SHOULDER,
               FC_MARK_RIGHT_SHOULDER, FC_MARK_LEFT_SLEEVE, FC_MARK_RIGHT_SLEEVE, FC_MARK_LAP_LEFT, FC_MARK_LAP_RIGHT } fc_mark_region;

/// A mark on its receiving surface, lifted just above it, az facing outward. Returns 0 if the surface is absent.
int fc_figure_mark(int region, float u, float v, float angle, const fc_part *parts, int count, const fc_figure_build *b,
                   const fc_skeleton *s, fc_placement *out);

// MARK: Deliveries (Revision 3)
//
// One hot-dog delivery: four waves of four pieces. Ages count 60 Hz simulation ticks from the delivery event. Both skins
// draw these states and paths.

enum {
    FC_DELIVERY_WAVES = 4, FC_DELIVERY_PER_WAVE = 4, FC_DELIVERY_PIECES = 16, FC_DELIVERY_WAVE_DELAY = 6, FC_DELIVERY_TRAVEL = 30,
    /// The last wave arrives; the mark set is committed on the same tick.
    FC_DELIVERY_MARK_AGE = 48,
    /// Loose pieces have fallen away by here.
    FC_DELIVERY_CLEANUP_AGE = 72,
    /// A standalone bun or mustard: one piece, one flight, no residue.
    FC_DELIVERY_SINGLE_TRAVEL = 20
};

typedef enum { FC_PIECE_WAITING, FC_PIECE_TRAVELLING, FC_PIECE_ATTACHED, FC_PIECE_HELD, FC_PIECE_FALLING, FC_PIECE_CLEARED } fc_piece_kind;

typedef struct fc_piece_state {
    int kind;
    /// The resting slot for attached and falling pieces.
    int slot;
    /// Travel from 0 at launch, or the fall from 0 at the mark age.
    float progress;
} fc_piece_state;

/// Every piece of one delivery at an age, in wave and position order. `hotDogs` 0 gives the single item. A piece in the
/// grip is held while the delivery owns the grip; otherwise it lies with its own loose group while that group settles,
/// and is retired after. Returns the number of pieces (16, or 1).
int fc_delivery_pieces(int age, int hotDogs, int hasRecipient, int gripPosition, int holdsGrip, fc_piece_state *out, int cap);

/// The path from the mount: a lob whose four paths per wave open around the centre path and close on the destination.
void fc_delivery_travel(const float from[3], const float to[3], int wave, int position, float k, fc_placement *out);

/// The frame a piece rests in, end for end as it arrives: a piece reads the same either way along its length, so the
/// resting frame is turned half round its own up axis when its length points against the path at the start of the
/// settle. Decided from fixed endpoints, once for the whole flight, and used for every state after arrival as well, so
/// neither the settle nor contact ever flips a piece (chapter 27).
void fc_delivery_rest(const float from[3], const fc_placement *rest, int wave, int position, fc_placement *out);

/// Over the last quarter of a flight, turn the piece from its path frame into its resting frame (from
/// fc_delivery_rest), eased, so contact never snaps its orientation (chapter 27). Before that the flight frame is
/// returned unchanged; at arrival the result is the resting frame.
void fc_delivery_settle(const fc_placement *flight, const fc_placement *rest, float k, fc_placement *out);

#ifdef __cplusplus
}
#endif

#endif
