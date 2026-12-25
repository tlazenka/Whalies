// Parts the runtime places (milestone 2c): the seating, the wheelchair and the wear, which the app rebuilds for each
// session, each occupant or as the wheels pass, so no file can hold them in place.
//
// The seating and the wheelchair become a few small parts, each in its own frame, and these functions say where every
// part goes. The tests hold the placed parts to the app's own geometry: to fc_build_seating for the seating, and for
// the wheelchair to SupportArt.wheelchair, which is Swift and is ported here. The wear is not parts: every cell's
// outline and fringe come from its own seed, so the runtime builds it as the app does, with fc_build_wear, from the
// cells sc_wear_cells gives it.

#ifndef STADIUM_PLACES_H
#define STADIUM_PLACES_H

#include <stdbool.h>
#include <stdint.h>

#include "FieldConstruction.h"
#include "stadium/glb.h"

#ifdef __cplusplus
extern "C" {
#endif

/// One part in place: the part's points p go to translation + rotation (scale * p), glTF's order. Normals go by the
/// inverse transpose: rotation (n / scale), made unit.
typedef struct sc_placement {
    int part;
    sc_glb_trs trs;
} sc_placement;

/// A placement's point and normal, in double precision (the tests' reference for what a renderer does in float).
void sc_place_point(const sc_glb_trs *t, const float p[3], double out[3]);
void sc_place_normal(const sc_glb_trs *t, const float n[3], double out[3]);

// MARK: Seating

/// The seating's parts, in fc_build_seating's frame for each: a chair's pan and back, the booster on the pan, the
/// foot step in front of it, a bracket, and the seat-end plate on a bracket at an aisle.
typedef enum sc_seat_part { SC_SEAT_CHAIR, SC_SEAT_BOOSTER, SC_SEAT_STEP, SC_SEAT_BRACKET, SC_SEAT_END_PLATE, SC_SEAT_PARTS } sc_seat_part;

/// The parts' asset names: seat-chair, seat-booster, seat-step, seat-bracket and seat-end-plate.
extern const char *const sc_seat_part_names[SC_SEAT_PARTS];

/// The standard pan's height above the row floor, which a booster raises to the occupant's contact.
#define SC_SEAT_STANDARD 0.50f

/// A part in its own frame ("seat"): x the occupant's left, y up, z toward the field (the occupant faces +z, glTF's
/// front), origin on the row floor under the seat point. The booster and the step stand one metre tall on y = 0 and
/// are placed scaled to the occupant. The end plate is the one on the occupant's right; the left one is the same
/// plate turned half round.
void sc_seat_part_build(int part, fc_mesh *mesh);

/// The numbers fc_build_seating reads from the venue's parameters, under the library's own keys, with the values it
/// reads (its defaults where the venue sets none). A front end keeps these instead of a package.
sc_json *sc_seating_parameters_json(const fc_params *venue);

/// A parameter set holding every number of such an object, for sc_seating_place and fc_seating_chairs; NULL unless
/// the object holds only numbers.
fc_params *sc_seating_parameters(const sc_json *o);

/// Every part fc_build_seating draws for these occupied seats, in the order it draws them, placed in scene
/// coordinates. Returns the count, which can exceed cap; a NULL out only counts.
int sc_seating_place(const fc_params *venue, const fc_seat *occupied, int count, sc_placement *out, int cap);

/// fc_build_seating, rebuilt piece by piece from the library's own list and builders (fc_seating_pieces,
/// fc_build_seat_piece), whose frames sc_seating_place turns into placements: the same mesh bit for bit, which is what
/// the tests check.
void sc_seating_draw(fc_mesh *mesh, const fc_params *venue, const fc_seat *occupied, int count);

// MARK: Wheelchair

/// The wheelchair's parts: the chair (seat, back and the upright frame), the wheels (two wheels, their hand rims and
/// two casters) and the frame box that is the deck, the footplate and each lower tube.
typedef enum sc_wheelchair_part { SC_WHEELCHAIR_CHAIR, SC_WHEELCHAIR_WHEELS, SC_WHEELCHAIR_BOX, SC_WHEELCHAIR_PARTS } sc_wheelchair_part;

/// The parts' asset names: wheelchair, wheelchair-wheels and wheelchair-box.
extern const char *const sc_wheelchair_part_names[SC_WHEELCHAIR_PARTS];

/// SupportLook's paints, as fc_part.slot holds them in the wheelchair's parts.
typedef enum sc_support_paint { SC_SUPPORT_FRAME, SC_SUPPORT_CUSHION, SC_SUPPORT_TYRE, SC_SUPPORT_PAINTS } sc_support_paint;
extern const char *const sc_support_paint_names[SC_SUPPORT_PAINTS];
/// SupportLook.field: the colours a package without its own keeps.
extern const float sc_support_field_colours[SC_SUPPORT_PAINTS][3];

/// SupportArt.wheelchairSeat and wheelRadius.
#define SC_WHEELCHAIR_SEAT 0.48f
#define SC_WHEELCHAIR_WHEEL_RADIUS 0.3f

/// SupportArt.wheelchair: the parts the app draws with a wheelchair user, in the occupant's figure frame (the seat
/// surface at y = 0, the row floor at y = -seatHeight), from the occupant's build and skeleton (posed with
/// fc_figure_support_feet). `rounded` is the package's style: ellipsoids for the seat and back (Field) or boxes.
/// asset_of, when not NULL, receives the asset that draws each part. Returns the count, which can exceed cap.
int sc_wheelchair_parts(const fc_figure_build *b, const fc_skeleton *s, bool rounded, fc_part *out, int *asset_of, int cap);

/// One asset's parts in its own frame: the chair in the figure frame, the wheels standing on y = 0 (the deck's top),
/// the box with half extents of one about its centre.
int sc_wheelchair_asset_parts(int part, bool rounded, fc_part *out, int cap);
struct sc_person_batches;
/// Bake the Field finish in the existing seat, wheel or frame-box coordinates.
void sc_field_wheelchair_mesh(int part, bool distant, struct sc_person_batches *out);

/// Where each asset goes in the occupant's figure frame, in SupportArt's order: the deck when there is one, the chair,
/// the wheels, the four lower tubes and the footplate. Returns the count, which can exceed cap.
int sc_wheelchair_place(const fc_figure_build *b, const fc_skeleton *s, sc_placement *out, int cap);

/// PersonDepiction.footplate: the footplate's height under the soles, in figure-local y.
float sc_wheelchair_footplate(const fc_figure_build *b, const fc_skeleton *s);

// MARK: Chair

/// A seated person's chair where the venue has no seating of its own (Shapes): SupportArt.chair travels with its
/// occupant. Every part is an axis-aligned block, so it is two assets, each one unit shape (a box for the stacked style,
/// a sphere for the rounded): the cushion's (the pan and the back) and the frame's (the two sides, or the pedestal and
/// the foot).
typedef enum sc_chair_part { SC_CHAIR_CUSHION, SC_CHAIR_FRAME, SC_CHAIR_PARTS } sc_chair_part;

/// The parts' asset names: chair-cushion and chair-frame.
extern const char *const sc_chair_part_names[SC_CHAIR_PARTS];

/// SupportArt.chair: the parts the app draws under a seated person, in the occupant's figure frame, from their build and
/// skeleton. `rounded` is the seat support recipe's style: ellipsoids with a pedestal and a foot, or boxes with two
/// sides. asset_of, when not NULL, receives each part's asset. Returns the count, which can exceed cap.
int sc_chair_parts(const fc_figure_build *b, const fc_skeleton *s, bool rounded, fc_part *out, int *asset_of, int cap);

/// Where the chair's two unit shapes go in the occupant's figure frame, each scaled to its part's half extents: for a
/// stacked style, unit boxes as the pan, the back and the two sides (4); for a rounded one, unit spheres as the pan,
/// the back, the pedestal and the foot (4). Returns the count, which can exceed cap.
int sc_chair_place(const fc_figure_build *b, const fc_skeleton *s, bool rounded, sc_placement *out, int cap);

// MARK: Wear

/// TurfWear.cell: the wear grid's side, in metres.
#define SC_WEAR_CELL 0.2

/// TurfWear.stage, as fc_wear_cell holds it: 0 unworn, 1 scuffed (1 to 80), 2 worn (81 to 180), 3 the backing.
int sc_wear_stage(uint8_t level);

/// FieldGeometry.wear's seed for a cell: x * 73,856,093 xor z * 19,349,663 in 64 bits, its low 32 bits kept.
uint32_t sc_wear_seed(int32_t x, int32_t z);

/// One cell of the wear grid and its level (0 to 255).
typedef struct sc_wear_level {
    int32_t x, z;
    uint8_t level;
} sc_wear_level;

/// The level of any cell of the grid, 0 where there is none.
typedef uint8_t (*sc_wear_lookup)(const void *grid, int32_t x, int32_t z);

/// FieldGeometry.wear: the library's cells for these grid cells (a tile's, or any set), in their order, with each cell's
/// stage, the sides whose neighbour is less worn and its seed. Unworn cells are skipped; returns the count written.
int sc_wear_cells(const sc_wear_level *cells, int count, sc_wear_lookup level, const void *grid, fc_wear_cell *out);

struct sc_turf_wear;
/// mirrorConstructedWear's tile: FieldGeometry.wear for the cells of one tile of the play's grid (stadium/wear.h), in
/// the cells' order, each cell's neighbours looked up in the whole grid. Returns the count written, at most cap.
int sc_wear_tile_cells(const struct sc_turf_wear *grid, int32_t tile_x, int32_t tile_z, fc_wear_cell *out, int cap);

/// A grid as a plain list of cells, looked up one by one: enough for a small patch.
typedef struct sc_wear_list {
    const sc_wear_level *cells;
    int count;
} sc_wear_list;
uint8_t sc_wear_list_level(const void *list, int32_t x, int32_t z);

/// The reference patch wear.glb carries: 24 by 8 cells about the origin, worn most along its middle, with every stage
/// and fringe. Writes at most cap cells; returns the count (192).
int sc_wear_reference(sc_wear_level *out, int cap);

struct sc_art;
/// The wear of a package that does not build it with the library (Shapes), as VenueEntities.mirrorWear draws it: each
/// worn cell a flat square, 0.1 m and a jitter of up to 0.042 m from its centre to its sides, a little higher the more
/// worn, two-sided, in one batch per stage (scuffed, worn, backing), in scene coordinates. `worn` is effect.wear's colour.
void sc_wear_quads(const sc_wear_level *cells, int count, const double worn[3], bool worn_from_package, struct sc_art *out);

#ifdef __cplusplus
}
#endif

#endif
