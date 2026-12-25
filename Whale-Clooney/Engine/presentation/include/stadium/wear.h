// The turf's wear in play (milestone 4b), ported from StadiumKit's Presentation/Wear.swift:
//
//   Ground      what lies under a point of the field: turf, dirt, a base, a marking, or outside it
//   TurfWear    the wear grid: a level (0 to 255) per 0.2 m cell, bounded at 60,000 cells, a version per tile of 40 by
//               40 cells so a view redraws only what changed, the seeded older wear a new game starts on
//   WheelTrack  the four wheels' contacts: each grounded wheel stamps a footprint every 0.1 m it travels, a lifted
//               wheel or a jump breaks its path, and the wheels roll with their signed travel
//
// The wear changes nothing in the game. Its arithmetic is the Swift's, in Double and in its order of operations; the
// grid is a hash table where the Swift keeps a dictionary, and every walk over it is in the cells' order (x, then z)
// where the Swift's would be in the dictionary's.

#ifndef STADIUM_WEAR_H
#define STADIUM_WEAR_H

#include <stdbool.h>
#include <stdint.h>

#include "stadium/game.h"

#ifdef __cplusplus
extern "C" {
#endif

// MARK: Ground

typedef enum sc_ground_kind { SC_GROUND_TURF, SC_GROUND_DIRT, SC_GROUND_BASE, SC_GROUND_MARKING, SC_GROUND_OUTSIDE } sc_ground_kind;

/// Ground.railHalfWidth and Ground.fieldEdge, metres.
#define SC_GROUND_RAIL_HALF_WIDTH 0.08
#define SC_GROUND_FIELD_EDGE 66.0

/// Ground.fieldCentre (stadium x and z), routeRadius (the ride's ring) and routeHalf (the road's half width), from the
/// shipped parameters as the Swift's statics take them.
void sc_ground_field_centre(double *x, double *z);
double sc_ground_route_radius(void);
double sc_ground_route_half(void);

/// Ground.at: what lies under (x, z), stadium metres.
sc_ground_kind sc_ground_at(double x, double z);

// MARK: TurfWear

#define SC_TURF_CELL 0.2
#define SC_TURF_TILE 40
#define SC_TURF_MAXIMUM_CELLS 60000
#define SC_TURF_SAMPLE_SPACING 0.1
#define SC_TURF_FOOTPRINT 0.14
#define SC_TURF_PER_STAMP 18
/// TurfWear.relocation: a contact that jumps farther than this in one tick was relocated, not driven, metres.
#define SC_TURF_RELOCATION 2.5

/// WearCell: a cell of the grid, or a tile of cells.
typedef struct sc_turf_cell {
    int32_t x, z;
} sc_turf_cell;

/// A cell and its level.
typedef struct sc_turf_level {
    int32_t x, z;
    uint8_t level;
} sc_turf_level;

/// A tile and its version.
typedef struct sc_turf_version {
    int32_t x, z;
    int version;
} sc_turf_version;

typedef struct sc_turf_slot {
    int32_t x, z;
    int value;
    bool used;
} sc_turf_slot;

typedef struct sc_turf_wear {
    /// TurfWear.levels: the cells with a level, in an open-addressed table.
    int count, capacity;
    sc_turf_slot *cells;
    /// TurfWear.versions: a counter per tile, raised whenever a cell in it changes.
    int tile_count, tile_capacity;
    sc_turf_slot *tiles;
    /// Footprints that fell outside the bounded grid once it was full.
    int dropped;
} sc_turf_wear;

/// TurfWear(): no wear.
void sc_turf_wear_init(sc_turf_wear *w);
void sc_turf_wear_free(sc_turf_wear *w);
void sc_turf_wear_copy(sc_turf_wear *out, const sc_turf_wear *from);
/// The same levels, versions and drops, as TurfWear's == compares them.
bool sc_turf_wear_equal(const sc_turf_wear *a, const sc_turf_wear *b);
/// TurfWear.initial: the reproducible starting surface, older patches along the route, a few worn to the backing.
void sc_turf_wear_initial(sc_turf_wear *w, int64_t seed);

/// TurfWear.cellAt, tile(of:) and centre.
sc_turf_cell sc_turf_cell_at(double x, double z);
sc_turf_cell sc_turf_tile_of(sc_turf_cell c);
void sc_turf_centre(sc_turf_cell c, double *x, double *z);

/// TurfWear.stage: 0 none, 1 a scuff (1 to 80), 2 worn (81 to 180), 3 the backing.
int sc_turf_stage(uint8_t level);
/// TurfWear.paint: the scuff's and the backing's own paints, or the package's worn colour.
void sc_turf_paint(int stage, const double worn[3], double out[3]);

/// Whether the grid has the cell, and its level (0 where it has none).
bool sc_turf_has(const sc_turf_wear *w, sc_turf_cell c);
uint8_t sc_turf_level_of(const sc_turf_wear *w, sc_turf_cell c);
/// TurfWear.level(x:z:).
uint8_t sc_turf_level_at(const sc_turf_wear *w, double x, double z);
/// The level of any cell, for sc_wear_cells' lookup (stadium/places.h): `grid` is an sc_turf_wear.
uint8_t sc_turf_lookup(const void *grid, int32_t x, int32_t z);
/// A tile's version, 0 for a tile no change has reached.
int sc_turf_version_of(const sc_turf_wear *w, sc_turf_cell tile);

/// TurfWear.add: raises one turf cell by an amount, saturating at 255; a new cell past the bound is dropped.
void sc_turf_add(sc_turf_wear *w, sc_turf_cell c, uint8_t amount);
/// TurfWear.stamp: one footprint, every turf cell whose centre lies within the patch.
void sc_turf_stamp(sc_turf_wear *w, double x, double z, double radius, uint8_t amount);

/// Every cell with its level, in the cells' order, or only a tile's (tile not NULL). Returns the count, which can exceed
/// cap; at most cap are written.
int sc_turf_levels(const sc_turf_wear *w, const sc_turf_cell *tile, sc_turf_level *out, int cap);
/// Every tile with its version, in the tiles' order. Returns the count, which can exceed cap.
int sc_turf_versions(const sc_turf_wear *w, sc_turf_version *out, int cap);

// MARK: WheelTrack

/// The four wheels' contacts, paths and roll.
typedef struct sc_wheel_track {
    /// The last sampled contact per wheel on a continuous ground path, stadium x and z.
    bool has_last[4];
    double last_x[4], last_z[4];
    /// The distance travelled since the last footprint, per wheel.
    double pending[4];
    /// The wheel's roll in radians, from its signed travel along the cart's heading.
    float roll[4];
    bool has_previous[4];
    double previous_x[4], previous_z[4];
} sc_wheel_track;

/// TurfWear.relocation, as WheelTrack takes it.
#define SC_WHEEL_RELOCATION SC_TURF_RELOCATION

/// WheelTrack.contact: where a wheel (sc_wheel order) meets the ground, stadium x and z.
void sc_wheel_contact(const sc_car *car, int wheel, const sc_bullpen_cart_parameters *h, double *x, double *z);
/// WheelTrack.step: one simulation step. A wheel in the air has no contact and breaks its path; so does a jump.
void sc_wheel_track_step(sc_wheel_track *t, const sc_snapshot *s, const sc_stadium_parameters *p, sc_turf_wear *wear);
bool sc_wheel_track_equal(const sc_wheel_track *a, const sc_wheel_track *b);

#ifdef __cplusplus
}
#endif

#endif
