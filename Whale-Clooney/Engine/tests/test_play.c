// Milestone 4b, held to StadiumKit's own tests: the turf's wear as play accumulates it (SceneTests' wear,
// RevisionThreeFieldTests' wheel tracing, ReliabilityTests' restarts, RevisionThreeReleaseTests' ten minutes of wear),
// each ported with the expectations it states. No Swift runs here, so the Swift each port follows is pinned (sources
// suite).

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "FieldConstruction.h"
#include "check.h"
#include "stadium/access.h"
#include "stadium/audio.h"
#include "stadium/jumbotron.h"
#include "stadium/places.h"
#include "stadium/presentation.h"
#include "stadium/script.h"
#include "stadium/record.h"
#include "stadium/session.h"
#include "stadium/variation.h"
#include "stadium/view.h"
#include "stadium/wear.h"
#include "swift_source.h"

extern const char *stadium_root;

#define WEAR_FILE "Sources/StadiumKit/Presentation/Wear.swift"
#define SESSION_FILE "Sources/StadiumKit/Model/StadiumSession.swift"
#define OVERLAYS_FILE "Sources/StadiumKit/Views/Overlays.swift"
#define VIEWS_FILE "Sources/StadiumKit/Views/StadiumViews.swift"
#define PORT_FILE "Engine/presentation/src/wear.c"

// MARK: Helpers

static sc_stadium_parameters stadium(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return p;
}

/// A game stepped once, whose first snapshot synthetic drives copy (SceneTests.drive, RevisionThreeFieldTests.route).
typedef struct drive {
    sc_stadium_parameters p;
    sc_game game;
    sc_snapshot start;
} drive;

static void drive_init(drive *d) {
    d->p = stadium();
    sc_game_init(&d->game, &d->p);
    sc_input none = sc_input_none();
    d->start = sc_game_step(&d->game, &none);
}

static void drive_free(drive *d) { sc_game_free(&d->game); }

/// The accepted cart pose moved to a place, with the wheels' hop countdowns and the pitcher's fade, and no events.
static sc_snapshot drive_at(const drive *d, int tick, double x, double z, double heading, const int hops[4], double fade) {
    sc_snapshot s = d->start;
    s.tick = tick;
    s.car.x = sc_fixed_from_double(x);
    s.car.z = sc_fixed_from_double(z);
    s.car.heading = sc_fixed_from_double(heading);
    static const int ground[4] = {0, 0, 0, 0};
    memcpy(s.ride.hops, hops ? hops : ground, sizeof s.ride.hops);
    s.ride.pitcher.fade = sc_fixed_from_double(fade);
    s.ride.event_count = 0;
    return s;
}

typedef struct place {
    double x, z, heading;
} place;

/// SceneTests.wear(after:): a presenter that has consumed a drive along a path, lifted as lifts says.
static void wear_after(const drive *d, const place *path, int count, void (*lifts)(int n, int hops[4]), double (*fade)(int n), sc_presenter *out) {
    sc_presenter_init(out, 0, d->p.seed, d->game.figure_count);
    for (int n = 0; n < count; n++) {
        int hops[4] = {0, 0, 0, 0};
        if (lifts) {
            lifts(n, hops);
        }
        sc_snapshot s = drive_at(d, n + 1, path[n].x, path[n].z, path[n].heading, hops, fade ? fade(n) : 0);
        sc_presenter_consume(out, &s, &d->p, d->game.figures, d->game.figure_count);
    }
}

/// The cells whose level differs from another grid's (a new cell included).
static int changed_from(const sc_turf_wear *w, const sc_turf_wear *before, sc_turf_level *out, int cap) {
    int total = sc_turf_levels(w, NULL, NULL, 0);
    sc_turf_level *all = malloc(sizeof(sc_turf_level) * (size_t)(total > 0 ? total : 1));
    sc_turf_levels(w, NULL, all, total);
    int n = 0;
    for (int i = 0; i < total; i++) {
        sc_turf_cell c = {all[i].x, all[i].z};
        if (!sc_turf_has(before, c) || sc_turf_level_of(before, c) != all[i].level) {
            if (n < cap) {
                out[n] = all[i];
            }
            n++;
        }
    }
    free(all);
    return n;
}

static int has_stage(const sc_turf_wear *w, int stage) {
    int total = sc_turf_levels(w, NULL, NULL, 0), found = 0;
    sc_turf_level *all = malloc(sizeof(sc_turf_level) * (size_t)(total > 0 ? total : 1));
    sc_turf_levels(w, NULL, all, total);
    for (int i = 0; i < total; i++) {
        found += sc_turf_stage(all[i].level) == stage;
    }
    free(all);
    return found;
}

static sc_turf_level *all_levels(const sc_turf_wear *w, int *count) {
    *count = sc_turf_levels(w, NULL, NULL, 0);
    sc_turf_level *all = malloc(sizeof(sc_turf_level) * (size_t)(*count > 0 ? *count : 1));
    sc_turf_levels(w, NULL, all, *count);
    return all;
}

// MARK: Ground and the grid

static void check_ground(void) {
    double cx, cz;
    sc_ground_field_centre(&cx, &cz);
    double ring = sc_ground_route_radius(), half = sc_ground_route_half();
    sc_stadium_parameters p = stadium();
    CHECK(ring == sc_fixed_to_double(p.ride.ring_radius) && half > 0 && cz > 0, "the ring %g, its road's half width %g, the centre %g, %g", ring,
          half, cx, cz);
    // Second base; the plate, first and third lie on the foul lines, which Ground.at reads first, so they are markings.
    CHECK(sc_ground_at(0, 38.8) == SC_GROUND_BASE && sc_ground_at(0.34, 38.8 - 0.34) == SC_GROUND_BASE && sc_ground_at(0.36, 38.8) != SC_GROUND_BASE,
          "second base, 0.35 m about it");
    CHECK(sc_ground_at(0, 0) == SC_GROUND_MARKING && sc_ground_at(19.4, 19.4) == SC_GROUND_MARKING && sc_ground_at(-19.4, 19.4) == SC_GROUND_MARKING &&
              sc_ground_at(19.4 + 0.1, 19.4 - 0.1) == SC_GROUND_BASE,
          "the plate, first and third on the foul lines; first base beside its line");
    CHECK(sc_ground_at(0, 18.44) == SC_GROUND_DIRT && sc_ground_at(2.6, 18.44) == SC_GROUND_DIRT && sc_ground_at(2.8, 18.44) == SC_GROUND_TURF,
          "the mound's 2.7 m");
    CHECK(sc_ground_at(0, 19.4 + 12 * sqrt(2.0)) == SC_GROUND_DIRT && sc_ground_at(0, 19.4 + 9 * sqrt(2.0) - 0.01) == SC_GROUND_TURF &&
              sc_ground_at(0, 19.4 + 15 * sqrt(2.0) + 0.01) == SC_GROUND_TURF,
          "the infield's dirt ring between 9 and 15 times the square root of two");
    // The foul lines and the route's rails are markings; past the field's edge is outside.
    CHECK(sc_ground_at(30, 30) == SC_GROUND_MARKING && sc_ground_at(-30, 30.05) == SC_GROUND_MARKING && sc_ground_at(30, 30.2) == SC_GROUND_TURF,
          "the foul lines, 0.06 m either side");
    CHECK(sc_ground_at(30, -0.05) != SC_GROUND_MARKING, "no foul line behind the plate");
    double edge_x = cx, edge_z = cz + ring + half;
    CHECK(sc_ground_at(edge_x, edge_z) == SC_GROUND_MARKING && sc_ground_at(edge_x, edge_z + 0.1) != SC_GROUND_MARKING &&
              sc_ground_at(edge_x, cz + ring) == SC_GROUND_TURF,
          "the route's rails at its half width, and the road between them turf");
    CHECK(sc_ground_at(cx + 66, cz) == SC_GROUND_OUTSIDE && sc_ground_at(cx + 65.9, cz) != SC_GROUND_OUTSIDE && sc_ground_at(NAN, 0) == SC_GROUND_OUTSIDE,
          "the field's edge at 66 m");
    double inner = cz + ring - half;
    CHECK(sc_ground_at(cx, inner) == SC_GROUND_MARKING && sc_ground_at(cx, inner - 0.1) != SC_GROUND_MARKING && sc_ground_at(cx, inner + 0.1) == SC_GROUND_TURF,
          "the inner rail too");
    // The dirt ring's edges at 9.5 and 14.5 times the square root of two from the diamond's centre.
    CHECK(sc_ground_at(0, 19.4 + 9.5 * sqrt(2.0)) == SC_GROUND_DIRT && sc_ground_at(0, 19.4 + 14.5 * sqrt(2.0)) == SC_GROUND_DIRT &&
              sc_ground_at(-9.5 * sqrt(2.0), 19.4) == SC_GROUND_DIRT && sc_ground_at(-14.5 * sqrt(2.0) + 0.1, 19.4) == SC_GROUND_DIRT,
          "the dirt ring, on both axes");
}

static void check_grid(void) {
    // Cells and tiles round down, also below zero.
    sc_turf_cell c = sc_turf_cell_at(-0.01, 0.39);
    CHECK(c.x == -1 && c.z == 1, "cellAt rounds down: %d, %d", c.x, c.z);
    const int32_t at[6] = {-41, -40, -1, 0, 39, 40}, tiles[6] = {-2, -1, -1, 0, 0, 1};
    for (int i = 0; i < 6; i++) {
        sc_turf_cell t = sc_turf_tile_of((sc_turf_cell){at[i], at[5 - i]});
        CHECK(t.x == tiles[i] && t.z == tiles[5 - i], "cell %d, %d is in tile %d, %d", at[i], at[5 - i], t.x, t.z);
    }
    double x, z;
    sc_turf_centre((sc_turf_cell){-3, 4}, &x, &z);
    CHECK(x == -2.5 * 0.2 && z == 4.5 * 0.2, "a cell's centre: %g, %g", x, z);
    // The stages and their paints.
    const int levels[8] = {0, 1, 80, 81, 180, 181, 254, 255}, stages[8] = {0, 1, 1, 2, 2, 3, 3, 3};
    for (int i = 0; i < 8; i++) {
        CHECK(sc_turf_stage((uint8_t)levels[i]) == stages[i] && sc_wear_stage((uint8_t)levels[i]) == stages[i], "level %d", levels[i]);
    }
    const double worn[3] = {0.45, 0.4, 0.22};
    double scuff[3], own[3], backing[3];
    sc_turf_paint(1, worn, scuff), sc_turf_paint(2, worn, own), sc_turf_paint(3, worn, backing);
    CHECK(scuff[0] == 0.2 && scuff[1] == 0.42 && scuff[2] == 0.18 && own[0] == 0.45 && own[2] == 0.22 && backing[0] == 0.16 && backing[1] == 0.15 &&
              backing[2] == 0.14,
          "TurfWear.paint");
    CHECK(SC_TURF_CELL == SC_WEAR_CELL, "the grid the places' cells read is this one");

    // A footprint covers the turf cells whose centres it reaches, and raises each once.
    sc_turf_wear w;
    sc_turf_wear_init(&w);
    // Out in centre field: cell (50, 350), its centre at (10.1, 70.1).
    sc_turf_stamp(&w, 0.1 + 0.2 * 50, 0.1 + 0.2 * 350, SC_TURF_FOOTPRINT, SC_TURF_PER_STAMP);
    CHECK(w.count == 1 && sc_turf_level_at(&w, 10.1, 70.1) == 18, "a footprint on a cell's centre takes that cell alone: %d", w.count);
    sc_turf_stamp(&w, 10.2, 70.2, SC_TURF_FOOTPRINT, SC_TURF_PER_STAMP);
    CHECK(w.count == 1, "one on the corner of four reaches none of their centres (0.141 m off)");
    sc_turf_stamp(&w, 10.2, 70.2, 0.15, 10);
    CHECK(w.count == 4 && sc_turf_level_at(&w, 10.1, 70.1) == 28 && sc_turf_level_at(&w, 10.3, 70.3) == 10, "a wider one reaches all four");
    // Every add that changes a cell raises its tile's version once; a saturated cell changes nothing.
    sc_turf_cell tile = sc_turf_tile_of(sc_turf_cell_at(10.1, 70.1));
    int version = sc_turf_version_of(&w, tile);
    CHECK(version == 5, "five changes so far in the tile: %d", version);
    for (int k = 0; k < 20; k++) {
        sc_turf_add(&w, sc_turf_cell_at(10.1, 70.1), 18);
    }
    CHECK(sc_turf_level_at(&w, 10.1, 70.1) == 255 && sc_turf_version_of(&w, tile) == version + 13, "saturated at 255 after 13 more raises: %d",
          sc_turf_version_of(&w, tile) - version);
    // Not on dirt, a marking or outside the field.
    sc_turf_add(&w, sc_turf_cell_at(0, 18.44), 50);
    sc_turf_add(&w, sc_turf_cell_at(30, 30), 50);
    sc_turf_add(&w, sc_turf_cell_at(0, 140), 50);
    CHECK(w.count == 4, "only turf wears");
    // The bound: past 60,000 cells a new cell is dropped and counted, while a worn one still raises.
    sc_turf_wear full;
    sc_turf_wear_init(&full);
    int added = 0;
    for (int32_t ix = -250; ix < 250 && full.count < SC_TURF_MAXIMUM_CELLS; ix++) {
        for (int32_t iz = 200; iz < 600 && full.count < SC_TURF_MAXIMUM_CELLS; iz++) {
            double fx, fz;
            sc_turf_centre((sc_turf_cell){ix, iz}, &fx, &fz);
            if (sc_ground_at(fx, fz) == SC_GROUND_TURF) {
                sc_turf_add(&full, (sc_turf_cell){ix, iz}, 1);
                added++;
            }
        }
    }
    sc_turf_cell worn_cell = {0, 0}, fresh = {0, 0};
    bool found_worn = false, found_fresh = false;
    for (int32_t ix = -250; ix < 250 && !(found_worn && found_fresh); ix++) {
        for (int32_t iz = 200; iz < 700 && !(found_worn && found_fresh); iz++) {
            double fx, fz;
            sc_turf_centre((sc_turf_cell){ix, iz}, &fx, &fz);
            if (sc_ground_at(fx, fz) != SC_GROUND_TURF) {
                continue;
            }
            if (!found_worn && sc_turf_has(&full, (sc_turf_cell){ix, iz})) {
                worn_cell = (sc_turf_cell){ix, iz}, found_worn = true;
            } else if (!found_fresh && !sc_turf_has(&full, (sc_turf_cell){ix, iz})) {
                fresh = (sc_turf_cell){ix, iz}, found_fresh = true;
            }
        }
    }
    CHECK(full.count == SC_TURF_MAXIMUM_CELLS && added == SC_TURF_MAXIMUM_CELLS && found_worn && found_fresh, "the grid filled: %d", full.count);
    sc_turf_add(&full, fresh, 18);
    sc_turf_add(&full, worn_cell, 18);
    CHECK(full.dropped == 1 && full.count == SC_TURF_MAXIMUM_CELLS && !sc_turf_has(&full, fresh) && sc_turf_level_of(&full, worn_cell) == 19,
          "a new cell past the bound is dropped; a worn one raises");
    // Copies are equal, and a change makes them differ.
    sc_turf_wear copy;
    sc_turf_wear_copy(&copy, &w);
    CHECK(sc_turf_wear_equal(&copy, &w) && sc_turf_wear_equal(&w, &copy), "a copy is equal");
    sc_turf_stamp(&copy, 10.1, 70.1 + 0.4, SC_TURF_FOOTPRINT, 1);
    CHECK(!sc_turf_wear_equal(&copy, &w), "and a footprint makes them differ");
    // The walks are in the cells' order, a tile's alone when asked.
    sc_turf_level listed[8];
    int n = sc_turf_levels(&w, NULL, listed, 8);
    bool ordered = n == 4;
    for (int i = 1; i < n; i++) {
        ordered = ordered && (listed[i - 1].x < listed[i].x || (listed[i - 1].x == listed[i].x && listed[i - 1].z < listed[i].z));
    }
    sc_turf_cell other = {tile.x + 1, tile.z};
    CHECK(ordered && sc_turf_levels(&w, &tile, NULL, 0) == 4 && sc_turf_levels(&w, &other, NULL, 0) == 0, "the walk in order, by tile");
    sc_turf_version versions[4];
    CHECK(sc_turf_versions(&w, versions, 4) == 1 && versions[0].x == tile.x && versions[0].z == tile.z && versions[0].version == version + 13,
          "one tile with its version");
    sc_turf_wear_free(&copy);
    sc_turf_wear_free(&full);
    sc_turf_wear_free(&w);
}

// MARK: SceneTests · wear

static place *line(int count, double x0, double dx, double z, double heading) {
    place *path = malloc(sizeof(place) * (size_t)count);
    for (int n = 0; n < count; n++) {
        path[n] = (place){x0 + (double)n * dx, z, heading};
    }
    return path;
}

static void check_wear_grows_only_on_traversed_turf(void) {
    // SceneTests.wearGrowsOnlyOnTraversedTurfAndRestartsClean
    drive d;
    drive_init(&d);
    sc_turf_wear initial, again;
    sc_turf_wear_initial(&initial, d.p.seed);
    sc_turf_wear_initial(&again, d.p.seed);
    CHECK(initial.count > 0 && has_stage(&initial, 3) > 0, "older wear and some backing: %d cells", initial.count);
    CHECK(sc_turf_wear_equal(&initial, &again), "reproducible");
    // Across the route and on over the infield: turf, a foul line and dirt, heading toward +x.
    place *path = line(1200, -30, 0.05, 20, 0.25);
    sc_presenter presenter;
    wear_after(&d, path, 1200, NULL, NULL, &presenter);
    int added_count = changed_from(&presenter.wear, &initial, NULL, 0);
    sc_turf_level *added = malloc(sizeof(sc_turf_level) * (size_t)(added_count > 0 ? added_count : 1));
    changed_from(&presenter.wear, &initial, added, added_count);
    CHECK(added_count > 0, "the drive wears the turf it crosses");
    int off_turf = 0;
    for (int i = 0; i < added_count; i++) {
        double x, z;
        sc_turf_centre((sc_turf_cell){added[i].x, added[i].z}, &x, &z);
        off_turf += sc_ground_at(x, z) != SC_GROUND_TURF;
    }
    CHECK(off_turf == 0, "wear only on turf: %d of %d off it", off_turf, added_count);
    // Lines and dirt crossed by the path stay clean.
    CHECK(sc_turf_level_at(&presenter.wear, -19.98, 20) == sc_turf_level_at(&initial, -19.98, 20), "the third-base line stays clean");
    // A parked cart adds nothing.
    place *parked_path = malloc(sizeof(place) * 1500);
    memcpy(parked_path, path, sizeof(place) * 1200);
    for (int n = 1200; n < 1500; n++) {
        parked_path[n] = path[1199];
    }
    sc_presenter parked;
    wear_after(&d, parked_path, 1500, NULL, NULL, &parked);
    CHECK(sc_turf_wear_equal(&parked.wear, &presenter.wear), "a parked cart adds nothing");
    // Restart restores the initial surface; replaying the same path rebuilds the same wear.
    sc_presenter fresh, replayed;
    sc_presenter_init(&fresh, 1, d.p.seed, d.game.figure_count);
    CHECK(sc_turf_wear_equal(&fresh.wear, &initial), "a new presenter starts on the initial surface");
    wear_after(&d, path, 1200, NULL, NULL, &replayed);
    CHECK(sc_turf_wear_equal(&replayed.wear, &presenter.wear) && sc_presenter_equal(&replayed, &presenter), "the same path, the same wear");
    sc_presenter_free(&replayed), sc_presenter_free(&fresh), sc_presenter_free(&parked), sc_presenter_free(&presenter);
    free(parked_path), free(added), free(path);
    sc_turf_wear_free(&again), sc_turf_wear_free(&initial);
    drive_free(&d);
}

static void lift_middle(int n, int hops[4]) {
    if (n >= 150 && n < 250) {
        hops[0] = hops[1] = hops[2] = hops[3] = 5;
    }
}

static void check_lifts_and_relocations_never_bridge(void) {
    // SceneTests.liftsAndRelocationsNeverBridge
    drive d;
    drive_init(&d);
    sc_turf_wear initial;
    sc_turf_wear_initial(&initial, d.p.seed);
    // Out on the outfield grass, clear of the route's older patches.
    place *path = line(400, -20, 0.05, 80, 0.25);
    sc_presenter all, hopped, relocated;
    wear_after(&d, path, 400, NULL, NULL, &all);
    // Every wheel in the air for the middle stretch: nothing is drawn there.
    wear_after(&d, path, 400, lift_middle, NULL, &hopped);
    double gap_x = -20 + 200 * 0.05;
    CHECK(all.wear.count > initial.count, "the drive wears the outfield");
    int count;
    sc_turf_level *cells = all_levels(&hopped.wear, &count);
    int gap = 0;
    for (int i = 0; i < count; i++) {
        double x, z;
        sc_turf_centre((sc_turf_cell){cells[i].x, cells[i].z}, &x, &z);
        gap += x > gap_x - 1 && x < gap_x + 1 && !sc_turf_has(&initial, (sc_turf_cell){cells[i].x, cells[i].z});
    }
    CHECK(gap == 0, "no strip across the jump: %d cells", gap);
    free(cells);
    // A relocation mid-path draws no connector between the two places.
    place jumped[200];
    for (int n = 0; n < 100; n++) {
        jumped[n] = (place){-20 + (double)n * 0.05, 80, 0.25};
        jumped[100 + n] = (place){10 + (double)n * 0.05, 80, 0.25};
    }
    wear_after(&d, jumped, 200, NULL, NULL, &relocated);
    cells = all_levels(&relocated.wear, &count);
    int between = 0, after = 0;
    for (int i = 0; i < count; i++) {
        double x, z;
        sc_turf_centre((sc_turf_cell){cells[i].x, cells[i].z}, &x, &z);
        bool fresh = !sc_turf_has(&initial, (sc_turf_cell){cells[i].x, cells[i].z});
        between += x > -10 && x < 8 && fresh;
        after += x > 10.5 && fresh;
    }
    CHECK(between == 0 && after > 0, "no line across the relocation (%d), and the second stretch wears (%d)", between, after);
    free(cells);
    sc_presenter_free(&relocated), sc_presenter_free(&hopped), sc_presenter_free(&all);
    free(path);
    sc_turf_wear_free(&initial);
    drive_free(&d);
}

static void check_wear_stays_bounded(void) {
    // SceneTests.wearStaysBoundedOverALongRepeatedRoute: the scripted ride, folded into a presenter.
    sc_stadium_parameters p = stadium();
    int count = 0;
    sc_input *inputs = sc_script_inputs(SC_HAND_RIDE, &p, -1, &count);
    sc_game g;
    sc_game_init(&g, &p);
    sc_presenter presenter;
    sc_presenter_init(&presenter, 0, p.seed, g.figure_count);
    for (int t = 0; t < count; t++) {
        sc_snapshot s = sc_game_step(&g, &inputs[t]);
        sc_presenter_consume(&presenter, &s, &p, g.figures, g.figure_count);
    }
    sc_turf_wear initial;
    sc_turf_wear_initial(&initial, p.seed);
    CHECK(presenter.wear.count > initial.count, "the default ride wears its route: %d cells after %d ticks, %d before", presenter.wear.count, count,
          initial.count);
    CHECK(presenter.wear.count <= SC_TURF_MAXIMUM_CELLS && presenter.wear.dropped == 0, "bounded");
    // The Swift stamps 40 footprints at (0, 97) and expects saturated cells, but that point is a corner of four cells,
    // 0.141 m from each centre, beyond the footprint's 0.14 m: the Swift's own code wears nothing there, and so does the
    // port. At a cell's centre, local damage saturates.
    sc_turf_wear corner, saturated;
    sc_turf_wear_init(&corner);
    sc_turf_wear_init(&saturated);
    for (int k = 0; k < 40; k++) {
        sc_turf_stamp(&corner, 0, 97, SC_TURF_FOOTPRINT, SC_TURF_PER_STAMP);
        sc_turf_stamp(&saturated, 0.1, 97.1, SC_TURF_FOOTPRINT, SC_TURF_PER_STAMP);
    }
    CHECK(corner.count == 0, "a footprint on a corner of four cells reaches none of them: %d", corner.count);
    int n;
    sc_turf_level *cells = all_levels(&saturated, &n);
    bool all_full = n > 0;
    for (int i = 0; i < n; i++) {
        all_full = all_full && cells[i].level == 255;
    }
    CHECK(all_full && sc_turf_stage(255) == 3, "local damage saturates: %d cells", n);
    free(cells);
    sc_turf_wear_free(&corner);
    sc_turf_wear_free(&saturated), sc_turf_wear_free(&initial);
    sc_presenter_free(&presenter);
    sc_game_free(&g);
    sc_inputs_free(inputs, count);
}

// MARK: RevisionThreeFieldTests · park, lift a wheel, resume and cross a field line during the fade

static void lift_rear_left(int k, int hops[4]) {
    if ((k >= 60 && k < 80) || (k >= 160 && k < 180)) {
        hops[0] = 8;
    }
}

static double faded(int k) { return k >= 200 ? 0.6 : 0; }

static void check_wear_traces_each_wheel(void) {
    // RevisionThreeFieldTests.wearTracesEachWheelAndBothViewsShowTheSameCells, to the world's cells: the board's view of
    // them (RideRig.wearPieces) is the ball's coverage, milestone 5's.
    drive d;
    drive_init(&d);
    const sc_bullpen_cart_parameters *h = &d.p.ride.bullpen_cart;
    // Out on the left-field grass toward the third-base foul line (|x| = z), heading toward -x: drive, park, lift the
    // rear-left wheel while parked, resume, lift it again while driving, and cross the line with the cart faded.
    const double z = 40.0;
    place path[400];
    for (int k = 0; k < 60; k++) {
        path[k] = (place){-30 - (double)k * 0.05, z, 0.75};
    }
    for (int k = 60; k < 100; k++) {
        path[k] = path[59];
    }
    double resumed = path[99].x;
    for (int k = 0; k < 300; k++) {
        path[100 + k] = (place){resumed - (double)(k + 1) * 0.05, z, 0.75};
    }
    // Trace the wheels tick by tick on a clean surface, noting what each tick adds.
    sc_wheel_track track;
    memset(&track, 0, sizeof track);
    sc_turf_wear wear;
    sc_turf_wear_init(&wear);
    bool has_takeoff = false, has_landing = false;
    double tx = 0, tz = 0, lx = 0, lz = 0;
    int gap_stamps = 0, parked_adds = 0, under_lift = 0;
    sc_turf_level *added = malloc(sizeof(sc_turf_level) * 4096);
    for (int k = 0; k < 400; k++) {
        int hops[4] = {0, 0, 0, 0};
        lift_rear_left(k, hops);
        sc_snapshot s = drive_at(&d, k + 1, path[k].x, path[k].z, path[k].heading, hops, faded(k));
        sc_turf_wear before;
        sc_turf_wear_copy(&before, &wear);
        sc_wheel_track_step(&track, &s, &d.p, &wear);
        int n = changed_from(&wear, &before, added, 4096);
        n = n < 4096 ? n : 4096;
        sc_turf_wear_free(&before);
        double wx, wz;
        sc_wheel_contact(&s.car, SC_WHEEL_REAR_LEFT, h, &wx, &wz);
        if (k >= 60 && k < 100) {
            parked_adds += n;
        }
        if (k >= 160 && k < 180) {
            if (!has_takeoff) {
                has_takeoff = true, tx = wx, tz = wz;
            }
            // Nothing lands under the lifted wheel.
            for (int i = 0; i < n; i++) {
                double cx, cz;
                sc_turf_centre((sc_turf_cell){added[i].x, added[i].z}, &cx, &cz);
                under_lift += fabs(cx - wx) < 0.3 && fabs(cz - wz) < 0.3;
            }
        }
        if (k == 180) {
            has_landing = true, lx = wx, lz = wz;
        }
        // After the takeoff, no footprint ever falls between the takeoff and the landing on the lifted wheel's line.
        bool lifting = k >= 160 && k < 180;
        if (has_takeoff && (has_landing || lifting) && k >= 160) {
            double ex = has_landing ? lx : wx;
            double lo = fmin(tx, ex) + 0.15, hi = fmax(tx, ex) - 0.15;
            for (int i = 0; i < n; i++) {
                double cx, cz;
                sc_turf_centre((sc_turf_cell){added[i].x, added[i].z}, &cx, &cz);
                gap_stamps += fabs(cz - tz) < 0.15 && cx > lo && cx < hi;
            }
        }
    }
    (void)lz;
    CHECK(parked_adds == 0, "parked: nothing added, lifted or not (%d)", parked_adds);
    CHECK(under_lift == 0, "the lifted wheel adds nothing (%d)", under_lift);
    CHECK(has_takeoff && has_landing && gap_stamps == 0, "no connecting streak across the lift (%d)", gap_stamps);
    // The fade changes nothing on the ground, and the line stays clean while the turf on both sides wears.
    sc_presenter clear, dimmed;
    wear_after(&d, path, 400, lift_rear_left, NULL, &clear);
    wear_after(&d, path, 400, lift_rear_left, faded, &dimmed);
    CHECK(sc_turf_wear_equal(&clear.wear, &dimmed.wear), "the fade never touches the wear");
    int count;
    sc_turf_level *cells = all_levels(&wear, &count);
    int off_turf = 0;
    bool beyond = false, short_of = false;
    for (int i = 0; i < count; i++) {
        double cx, cz;
        sc_turf_centre((sc_turf_cell){cells[i].x, cells[i].z}, &cx, &cz);
        off_turf += sc_ground_at(cx, cz) != SC_GROUND_TURF;
        beyond = beyond || cx > -z + 0.5;
        short_of = short_of || cx < -z - 1.5;
    }
    CHECK(off_turf == 0, "wear only on eligible turf (%d off it)", off_turf);
    CHECK(beyond && short_of, "the turf on both sides of the line wears");
    free(cells);
    // The world builds the worn cells near the line as FieldGeometry.wear hands them to the library.
    cells = all_levels(&dimmed.wear, &count);
    sc_wear_level *near = malloc(sizeof(sc_wear_level) * (size_t)(count > 0 ? count : 1));
    int near_count = 0;
    for (int i = 0; i < count; i++) {
        double cx, cz;
        sc_turf_centre((sc_turf_cell){cells[i].x, cells[i].z}, &cx, &cz);
        if (fabs(cx + z) < 14 && fabs(cz - z) < 14 && sc_turf_stage(cells[i].level) != 0) {
            near[near_count++] = (sc_wear_level){cells[i].x, cells[i].z, cells[i].level};
        }
    }
    fc_wear_cell *library = malloc(sizeof(fc_wear_cell) * (size_t)(near_count > 0 ? near_count : 1));
    int built = sc_wear_cells(near, near_count, sc_turf_lookup, &dimmed.wear, library);
    fc_mesh *mesh = fc_mesh_create();
    fc_params *q = fc_params_create();
    fc_build_wear(mesh, q, library, built);
    CHECK(near_count > 0 && built == near_count && fc_mesh_triangle_total(mesh) > 0, "the world builds the %d worn cells near the line (%u triangles)",
          near_count, fc_mesh_triangle_total(mesh));
    fc_params_destroy(q);
    fc_mesh_destroy(mesh);
    free(library), free(near), free(cells), free(added);
    sc_presenter_free(&dimmed), sc_presenter_free(&clear);
    sc_turf_wear_free(&wear);
    drive_free(&d);
}

// MARK: Restarts, and ten minutes on the route

static void check_restarts_restore_the_seeded_surface(void) {
    // ReliabilityTests' repeated restarts and RevisionThreeReleaseTests.tenResetsLeaveNothingOfTheGamesBefore: each new
    // play clears deliveries, residue, wear and wheels, and the input history.
    sc_stadium_parameters p = stadium();
    sc_session s;
    sc_session_init(&s, &p);
    int count = 0;
    sc_input *inputs = sc_script_inputs(SC_HAND_RIGHT, &p, 1400, &count);
    for (int t = 1; t < count; t++) {
        sc_session_advance_with(&s, &inputs[t]);
    }
    sc_inputs_free(inputs, count);
    sc_turf_wear initial;
    sc_turf_wear_initial(&initial, p.seed);
    CHECK(!sc_turf_wear_equal(&s.presenter.wear, &initial), "1,400 ticks of the right-hand script wear the turf");
    int before = s.play_id;
    for (int k = 1; k <= 10; k++) {
        sc_session_play_again(&s, 1000 + k);
        sc_turf_wear seeded;
        sc_turf_wear_initial(&seeded, 1000 + k);
        sc_wheel_track rest;
        memset(&rest, 0, sizeof rest);
        sc_wheel_track_step(&rest, &s.snapshot, &s.parameters, &seeded);
        CHECK(s.play_id == before + k && s.presenter.generation == s.play_id && s.presenter.delivery_count == 0 && s.input_count == 1,
              "reset %d starts again", k);
        CHECK(sc_turf_wear_equal(&s.presenter.wear, &seeded) && sc_wheel_track_equal(&s.presenter.wheels, &rest),
              "reset %d: only the seeded wear of the new field, and the wheels' first step", k);
        sc_turf_wear_free(&seeded);
        for (int t = 0; t < 240; t++) {
            sc_session_advance(&s);
        }
    }
    sc_turf_wear_free(&initial);
    sc_session_free(&s);
}

static void check_ten_minutes_saturate_the_route(void) {
    // RevisionThreeReleaseTests.tenMinutesOnTheRouteSaturateTheWearWithoutGrowingIt: one lap of the route as the core
    // drives it with no input (the lap ends at tick 3467), then the same lap again for ten minutes of ticks. Events are
    // left out: only the wheels and the wear are exercised.
    drive d;
    drive_init(&d);
    const int lap_count = 3467;
    sc_input *inputs = sc_script_repeat_inputs(NULL, NULL, 0, lap_count);
    sc_game g;
    sc_game_init(&g, &d.p);
    sc_car *cars = malloc(sizeof(sc_car) * lap_count);
    int (*hops)[4] = malloc(sizeof(int[4]) * lap_count);
    int *ticks = malloc(sizeof(int) * lap_count);
    for (int t = 0; t < lap_count; t++) {
        sc_snapshot s = sc_game_step(&g, &inputs[t]);
        cars[t] = s.car;
        memcpy(hops[t], s.ride.hops, sizeof hops[t]);
        ticks[t] = s.tick;
    }
    sc_presenter presenter;
    sc_presenter_init(&presenter, 0, d.p.seed, d.game.figure_count);
    sc_turf_wear initial, after_first;
    sc_turf_wear_copy(&initial, &presenter.wear);
    sc_turf_wear_init(&after_first);
    int laps = 0;
    while (laps * lap_count < 36000) {
        for (int t = 0; t < lap_count; t++) {
            sc_snapshot s = d.start;
            s.tick = ticks[t] + laps * lap_count;
            s.car = cars[t];
            memcpy(s.ride.hops, hops[t], sizeof s.ride.hops);
            s.ride.event_count = 0;
            sc_presenter_consume(&presenter, &s, &d.p, d.game.figures, d.game.figure_count);
        }
        laps += 1;
        if (laps == 1) {
            sc_turf_wear_free(&after_first);
            sc_turf_wear_copy(&after_first, &presenter.wear);
        }
    }
    const sc_turf_wear *wear = &presenter.wear;
    CHECK(laps == 11 && presenter.tick >= 36000, "eleven laps, %d ticks", presenter.tick);
    CHECK(wear->count <= SC_TURF_MAXIMUM_CELLS && wear->dropped == 0, "bounded: %d cells", wear->count);
    // The route's cells: those its first lap wore. Repeating the lap adds only a thin edge where the footprints fall
    // differently, and wears the route itself to the backing.
    int count;
    sc_turf_level *first = all_levels(&after_first, &count);
    int route = 0, backing = 0;
    for (int i = 0; i < count; i++) {
        sc_turf_cell c = {first[i].x, first[i].z};
        if (first[i].level > sc_turf_level_of(&initial, c)) {
            route++;
            backing += sc_turf_stage(sc_turf_level_of(wear, c)) == 3;
        }
    }
    int grown = wear->count - after_first.count;
    CHECK(route > 0 && grown * 10 <= route, "%d cells added after the first lap to %d", grown, route);
    CHECK(backing * 4 >= route * 3, "%d of %d route cells worn to the backing", backing, route);
    free(first);
    sc_turf_wear_free(&after_first), sc_turf_wear_free(&initial);
    sc_presenter_free(&presenter);
    free(ticks), free(hops), free(cars);
    sc_game_free(&g);
    sc_inputs_free(inputs, lap_count);
    drive_free(&d);
}

// MARK: SessionTests · VoiceOver's strokes and the menu

static sc_session *new_session(void) {
    sc_stadium_parameters p = stadium();
    sc_session *s = malloc(sizeof *s);
    sc_session_init(s, &p);
    return s;
}

static void end_session(sc_session *s) {
    sc_session_free(s);
    free(s);
}

static void ticks(sc_session *s, int n) {
    for (int i = 0; i < n; i++) {
        sc_session_advance(s);
    }
}

static bool has_event(const sc_session *s, int kind) {
    for (int i = 0; i < s->snapshot.ride.event_count; i++) {
        if ((int)s->snapshot.ride.events[i].kind == kind) {
            return true;
        }
    }
    return false;
}

/// SessionTests.playPitcher: the pitcher hand's finger through the session's own touch calls, a tick at a time.
static void play_pitcher(sc_session *s, sc_pitcher_hand *hand, int most, bool (*done)(const sc_session *s)) {
    for (int i = 0; i < most; i++) {
        sc_input in = sc_pitcher_hand_input(hand, &s->game, s->game.tick);
        double x = sc_fixed_to_double(in.finger.x), y = sc_fixed_to_double(in.finger.y);
        switch (in.finger.phase) {
        case SC_TOUCH_BEGAN:
            sc_session_finger_began(s, x, y);
            break;
        case SC_TOUCH_MOVED:
            sc_session_finger_moved(s, x, y);
            break;
        case SC_TOUCH_ENDED:
            sc_session_finger_ended(s, x, y);
            break;
        case SC_TOUCH_CANCELLED:
            sc_session_finger_cancelled(s);
            break;
        default:
            break;
        }
        sc_input_free(&in);
        sc_session_advance(s);
        if (done(s)) {
            return;
        }
    }
}

static bool thrown(const sc_session *s) { return s->snapshot.ride.has_last_throw; }

static void advance_to_live(sc_session *s) {
    while (!sc_ride_live(&s->snapshot) && s->snapshot.tick < 3000) {
        sc_session_advance(s);
    }
}

static void check_bounces_and_shots(void) {
    // SessionTests.voiceOversBouncesAndItsShotsAtTheDollsFan
    for (int side = 0; side < 2; side++) {
        bool left = side == 0;
        sc_session *a = new_session();
        ticks(a, 30);
        sc_session_accessible_bounce(a, left);
        CHECK(!sc_session_accepts_stroke(a) && !sc_session_finger_began(a, 10, 10), "no finger while a stroke runs");
        int first = -1;
        for (int t = 0; t < 24; t++) {
            sc_session_advance(a);
            for (int e = 0; e < a->snapshot.ride.event_count; e++) {
                if (a->snapshot.ride.events[e].kind == SC_EVENT_HOP && first < 0) {
                    first = a->snapshot.ride.events[e].wheel;
                }
            }
        }
        CHECK(first == (left ? SC_WHEEL_REAR_LEFT : SC_WHEEL_REAR_RIGHT) && sc_session_accepts_stroke(a), "the %s rear wheel (%d)", left ? "left" : "right",
              first);
        end_session(a);
    }
    sc_session *d = new_session();
    sc_session_accessible_shot(d);
    CHECK(sc_session_accepts_stroke(d), "no doll, no shot");
    advance_to_live(d);
    const sc_incident *live = sc_ride_live(&d->snapshot);
    CHECK(live != NULL, "a fan is choosing by tick 3000");
    if (!live) {
        end_session(d);
        return;
    }
    sc_incident inc = *live;
    sc_session_accessible_shot(d);
    CHECK(sc_session_accepts_stroke(d), "the spinning reel does not start an assisted shot");
    ticks(d, inc.start - d->snapshot.tick);
    sc_session_accessible_shot(d);
    CHECK(!sc_session_accepts_stroke(d), "the settled reel does");
    while (!has_event(d, SC_EVENT_RESULT) && d->snapshot.tick <= inc.end) {
        sc_session_advance(d);
    }
    const sc_alarm_result *r = &d->snapshot.ride.last_result;
    CHECK(d->snapshot.ride.has_last_result && r->figure == inc.figure && r->item == SC_ITEM_HOT_DOG && r->shot >= 0, "a hot dog fired at fan %d",
          inc.figure);
    CHECK(r->result == sc_shot_judge(inc.figure, inc.figure, inc.symbol, SC_ITEM_HOT_DOG, r->shot >= inc.start), "judged as a shot at him: %s",
          sc_shot_headline(r->result));
    CHECK(sc_session_accepts_stroke(d) && d->last_flight.has && d->last_flight.tick == r->shot && d->last_flight.item == SC_ITEM_HOT_DOG,
          "the stroke ends with the shot's flight");
    end_session(d);
}

/// The assisted shot's script, written again from assistInput: began 100 points below the fan's head (above it when the
/// cart's top would be under the finger), ended two ticks later; at step 14 take the newest bubble, then carry it 20
/// points a tick toward his head until it locks, then lift; at most 200 steps.
typedef struct script_again {
    bool on, down;
    int step;
    sc_fixed x, y;
    /// Whether the finger started above the fan's head.
    bool above;
} script_again;

static sc_finger_input assist_again(script_again *a, const sc_session *s) {
    sc_finger_input none = {SC_TOUCH_NONE, 0, 0};
    if (!a->on) {
        return none;
    }
    const sc_game *g = &s->game;
    sc_turret_camera camera = sc_game_camera(g);
    sc_picture_point head;
    if (!g->has_incident || !sc_incident_is_live(&g->incident) || !sc_turret_point(&camera, sc_figure_head(&g->figures[g->incident.figure]), &head)) {
        a->on = false;
        return a->down ? (sc_finger_input){SC_TOUCH_ENDED, a->x, a->y} : none;
    }
    bool has_result;
    sc_alarm_result result;
    if (sc_ride_jumbotron(&s->snapshot, &s->parameters, &has_result, &result) != SC_BOARD_CREW || g->tick < g->incident.start) {
        return none;
    }
    sc_finger_input out = none;
    if (a->step == 0) {
        sc_fixed tx, ty, depth;
        bool top = sc_turret_project(&camera, sc_kart_point(&g->car, 0, 0, s->parameters.ride.alarm.clear_height), &tx, &ty, &depth);
        a->x = head.x, a->y = head.y + sc_fixed_from_double(100.0);
        a->above = top && ty - sc_fixed_from_double(70.0) < a->y;
        if (a->above) {
            a->y = head.y - sc_fixed_from_double(100.0);
        }
        out = (sc_finger_input){SC_TOUCH_BEGAN, a->x, a->y};
    } else if (a->step == 2) {
        out = (sc_finger_input){SC_TOUCH_ENDED, a->x, a->y};
    } else if (a->step == 14) {
        if (g->bubble_count == 0) {
            a->on = false;
            return none;
        }
        a->x = g->bubbles[g->bubble_count - 1].x, a->y = g->bubbles[g->bubble_count - 1].y, a->down = true;
        out = (sc_finger_input){SC_TOUCH_BEGAN, a->x, a->y};
    } else if (a->step >= 15) {
        if (g->incident.locked < 0) {
            sc_script_toward(a->x, a->y, head.x, head.y, sc_fixed_from_double(20.0), &a->x, &a->y);
            out = (sc_finger_input){SC_TOUCH_MOVED, a->x, a->y};
        } else {
            a->on = false;
            return (sc_finger_input){SC_TOUCH_ENDED, a->x, a->y};
        }
    }
    a->step += 1;
    if (a->step > 200) {
        a->on = false;
        return a->down ? (sc_finger_input){SC_TOUCH_ENDED, a->x, a->y} : out;
    }
    return out;
}

/// The ride's first requests on a picture of this size, shot by VoiceOver: the session's finger is the script's at
/// every tick. From step `jump` on (when not 0) the script and the session both skip to step 190, to reach the bound.
static void assisted_on(float height, int64_t seed, int jump, int *shots_out, int *ticked_out, int *wrong_out, int *below_out) {
    sc_stadium_parameters p;
    sc_session_base(390, height, seed, &p);
    sc_session *s = malloc(sizeof *s);
    sc_session_init(s, &p);
    int shots = 0, ticked = 0, wrong = -1, below = 0;
    while (shots < 5 && s->snapshot.tick < 6000) {
        while (!sc_ride_live(&s->snapshot) && s->snapshot.tick < 6000) {
            // Skipping a reel at the pitcher can move the next request past the first phone visit.
            if (s->snapshot.ride.interlude.has_on && sc_interlude_is_browsing(&s->snapshot.ride.interlude.on)) {
                sc_session_done(s);
            }
            sc_session_advance(s);
        }
        const sc_incident *live = sc_ride_live(&s->snapshot);
        if (!live) {
            break;
        }
        int start = live->start, end = live->end;
        while (sc_ride_live(&s->snapshot) && s->snapshot.tick < start) {
            sc_session_advance(s);
        }
        if (!sc_ride_live(&s->snapshot)) {
            continue;
        }
        sc_session_accessible_shot(s);
        script_again a = {true, false, 0, 0, 0, false};
        while ((s->has_assist || a.on) && s->snapshot.tick <= end + 2) {
            if (jump > 0 && a.step == jump && s->has_assist && s->assist.step == jump) {
                a.step = s->assist.step = 190;
            }
            sc_finger_input want = assist_again(&a, s);
            sc_session_advance(s);
            sc_finger_input got = s->inputs[s->input_count - 1].finger;
            below += want.phase == SC_TOUCH_BEGAN && a.step == 1 && !a.above;
            if (wrong < 0 && (got.phase != want.phase || (want.phase != SC_TOUCH_NONE && (got.x != want.x || got.y != want.y)))) {
                wrong = s->snapshot.tick;
            }
            ticked++;
        }
        shots++;
        while (sc_ride_live(&s->snapshot) && s->snapshot.tick < 6000) {
            sc_session_advance(s);
        }
    }
    sc_session_free(s);
    free(s);
    *shots_out = shots, *ticked_out = ticked, *wrong_out = wrong, *below_out = below;
}

static void check_assisted_script(void) {
    CHECK(swift_occurrences(SESSION_FILE, "            a.y = head.y + Fixed(100.0)") == 1 &&
              swift_occurrences(SESSION_FILE, "            if let top, top.y - Fixed(70.0) < a.y { a.y = head.y - Fixed(100.0) }") == 1 &&
              swift_occurrences(SESSION_FILE, "        case 14:") == 1 && swift_occurrences(SESSION_FILE, "        case 15...:") == 1 &&
              swift_occurrences(SESSION_FILE, "(a.x, a.y) = StadiumScript.toward(a.x, a.y, head.x, head.y, Fixed(20.0))") == 1 &&
              swift_occurrences(SESSION_FILE, "        if a.step > 200 {") == 1,
          "assistInput reads as written again here");
    // The ride's requests up to tick 6000 on the standard picture, where the finger always starts above the fan (the
    // cart's top is within 170 points below his head), and on one twice as tall (seed 2), where it also starts below.
    int shots, ticked, wrong, below;
    assisted_on(844, stadium().seed, 0, &shots, &ticked, &wrong, &below);
    CHECK(shots >= 4 && ticked > 80 && wrong < 0 && below == 0, "%d assisted shots, %d ticks of the script, the first difference at tick %d, %d below",
          shots, ticked, wrong, below);
    assisted_on(1688, 2, 0, &shots, &ticked, &wrong, &below);
    CHECK(shots >= 4 && ticked > 80 && wrong < 0 && below > 0, "on a taller picture: %d shots, %d ticks, the first difference at tick %d, %d below",
          shots, ticked, wrong, below);
    // The bound: a carry that reaches step 200 lifts the finger.
    assisted_on(844, stadium().seed, 16, &shots, &ticked, &wrong, &below);
    CHECK(shots >= 4 && wrong < 0, "carried to the 200-step bound: the first difference at tick %d", wrong);
}

static void park_at_pitcher(sc_session *s) {
    sc_ride_tally before = s->snapshot.ride.tally;
    sc_session_set_repeat(s, SC_REPEAT_PITCHER);
    sc_session_set_parked(s, true);
    sc_session_advance(s);
    const sc_ride_snapshot *r = &s->snapshot.ride;
    CHECK(r->repeat.has_parked_at && r->cannon_quiet && !r->has_incident && !r->lit && !r->interlude.has_on &&
              sc_ride_reticle(&s->snapshot) < 0 && !sc_game_held_bubble(&s->game), "parking at the pitcher clears the fan and lock");
    CHECK(!has_event(s, SC_EVENT_FIRED) && !has_event(s, SC_EVENT_RESULT) && !r->has_last_result && !s->last_flight.has &&
              s->presenter.delivery_count == 0, "no new shot or reaction, and no waves left in flight");
    CHECK(r->tally.points == before.points && r->tally.served == before.served && r->tally.wrong == before.wrong &&
              r->tally.held_fire == before.held_fire, "the switch neither judges a request nor undoes a completed shot");
}

static void check_balk_zone_entry(void) {
    sc_stadium_parameters p;
    sc_session_base(390, 844, 20261101, &p);
    sc_session *s = malloc(sizeof *s);
    sc_session_init(s, &p);
    advance_to_live(s);
    CHECK(!s->game.in_view && s->snapshot.tick < s->game.incident.start, "a reel is spinning away from the pitcher");
    sc_session_set_repeat(s, SC_REPEAT_PITCHER);
    bool silent = true;
    for (int i = 0; i < 3600; i++) {
        sc_session_advance(s);
        const sc_ride_snapshot *r = &s->snapshot.ride;
        silent &= r->cannon_quiet && !r->has_incident && !r->has_last_result && !r->lit && !r->interlude.has_on &&
                  !has_event(s, SC_EVENT_BEEP) && !has_event(s, SC_EVENT_FIRED) && !has_event(s, SC_EVENT_RESULT);
    }
    CHECK(silent, "selecting Balk cancels the reel immediately and keeps the approach and turns clear");
    sc_session_set_repeat(s, SC_REPEAT_CANNON);
    sc_session_set_parked(s, true);
    for (int i = 0; i < 1800 && !sc_ride_live(&s->snapshot); i++) {
        sc_session_advance(s);
    }
    CHECK(!s->snapshot.ride.cannon_quiet && sc_ride_live(&s->snapshot), "a fresh request is available back at the cannon");
    sc_session_free(s);
    for (int fired = 0; fired <= 1; fired++) {
        sc_session_init(s, &p);
        advance_to_live(s);
        sc_incident inc = s->snapshot.ride.incident;
        ticks(s, inc.start - s->snapshot.tick);
        sc_session_accessible_shot(s);
        while (s->has_assist && s->snapshot.tick < inc.end && !sc_incident_is_locked(&s->game.incident)) {
            sc_session_advance(s);
        }
        CHECK(s->has_assist && sc_incident_is_locked(&s->game.incident), "the next assisted input releases a locked reticle");
        if (fired) {
            sc_session_advance(s);
            CHECK(has_event(s, SC_EVENT_FIRED) && s->last_flight.has && s->presenter.delivery_count > 0, "a launch one tick before entry");
        }
        park_at_pitcher(s);
        if (!fired) {
            CHECK(s->inputs[s->input_count - 1].finger.phase == SC_TOUCH_ENDED && sc_session_accepts_stroke(s), "release lands on the entry tick");
        }
        sc_session_free(s);
    }
    sc_session_init(s, &p);
    sc_session_set_repeat(s, SC_REPEAT_INTERLUDE);
    sc_session_set_parked(s, true);
    ticks(s, p.ride.interlude.turn_ticks + 1);
    sc_session_done(s);
    CHECK(s->pending_done, "Done is queued during a scheduled phone visit");
    park_at_pitcher(s);
    CHECK(s->inputs[s->input_count - 1].done && !s->pending_done, "the switch consumes Done without a departure shot");
    end_session(s);
}

static void check_assisted_shot_beside_the_balk_feed(void) {
    // SessionTests.assistedFanShotsProceedWhileTheBalkFeedWaits
    sc_session *s = new_session();
    sc_pitcher_hand hand;
    sc_pitcher_hand_init(&hand, SC_PITCH_PLATE);
    play_pitcher(s, &hand, 3700, thrown);
    CHECK(s->snapshot.ride.has_incident, "a request after the throw");
    if (!s->snapshot.ride.has_incident) {
        end_session(s);
        return;
    }
    sc_incident request = s->snapshot.ride.incident;
    ticks(s, request.start - s->snapshot.tick);
    bool has_result;
    sc_alarm_result result;
    int shows = sc_ride_jumbotron(&s->snapshot, &s->parameters, &has_result, &result);
    CHECK(s->snapshot.ride.pitcher.crew == SC_CREW_PITCHER && request.symbol == SC_SYMBOL_HOT_DOG && shows == SC_BOARD_CREW && !has_result,
          "the fan on the board while the crew is on the pitcher");
    sc_session_accessible_shot(s);
    CHECK(!sc_session_accepts_stroke(s), "the assisted shot starts");
    while (s->snapshot.ride.has_incident && sc_incident_is_live(&s->snapshot.ride.incident) && s->snapshot.tick <= request.end) {
        sc_session_advance(s);
    }
    const sc_alarm_result *r = &s->snapshot.ride.last_result;
    CHECK(s->snapshot.ride.has_last_result && r->beep == request.beep && r->shot >= request.start && r->shot < request.end,
          "the queued shot must run during the visible fan window despite the active balk");
    CHECK(s->last_flight.has && s->last_flight.tick == r->shot && s->last_flight.item == SC_ITEM_HOT_DOG, "its flight");
    CHECK(sc_session_accepts_stroke(s) && s->snapshot.ride.pitcher.crew == SC_CREW_PITCHER, "and the crew still on the pitcher");
    end_session(s);
}

/// accessibleBounce's spot, written again: the first of sixteen points round the wheel, alternately either side of the
/// direction away from the wheels' centre, clear of the pipes and the other wheels; else the point straight away.
static bool bounce_again(const sc_session *s, bool left, double *ox, double *oy) {
    sc_turret_camera camera = sc_game_camera(&s->game);
    sc_bullpen_cart_on_picture on;
    sc_bullpen_cart_on_picture_make(&on, &camera, &s->game.car, &s->parameters.ride.bullpen_cart);
    int k = left ? SC_WHEEL_REAR_LEFT : SC_WHEEL_REAR_RIGHT;
    if (!on.has_wheel[k]) {
        return false;
    }
    double cx = 0, cy = 0;
    int present = 0;
    for (int j = 0; j < 4; j++) {
        if (on.has_wheel[j]) {
            cx += sc_fixed_to_double(sc_rect_mid_x(on.wheels[j])), cy += sc_fixed_to_double(sc_rect_mid_y(on.wheels[j]));
            present++;
        }
    }
    cx /= present, cy /= present;
    double mx = sc_fixed_to_double(sc_rect_mid_x(on.wheels[k])), my = sc_fixed_to_double(sc_rect_mid_y(on.wheels[k]));
    double away = atan2(my - cy, mx - cx), small = sc_fixed_to_double(sc_bubble_small(&s->parameters.ride.bubbles));
    double reach = sc_fixed_to_double(on.wheels[k].w) / 2 + 8;
    for (int i = 0; i < 16; i++) {
        double a = away + (double)((i + 1) / 2) * 3.141592653589793 / 8 * (i % 2 == 0 ? 1 : -1);
        double x = mx + cos(a) * reach, y = my + sin(a) * reach;
        bool clear = true;
        for (int q = 0; q < 2; q++) {
            if (on.has_pipe[q]) {
                double dx = sc_fixed_to_double(on.pipes[q].x) - x, dy = sc_fixed_to_double(on.pipes[q].y) - y;
                clear = clear && sqrt(dx * dx + dy * dy) > small + 4;
            }
        }
        for (int j = 0; j < 4; j++) {
            if (j != k && on.has_wheel[j]) {
                sc_picture_rect r = on.wheels[j];
                double gx = fmax(fmax(sc_fixed_to_double(r.x) - x, 0), x - sc_fixed_to_double(r.x + r.w));
                double gy = fmax(fmax(sc_fixed_to_double(r.y) - y, 0), y - sc_fixed_to_double(r.y + r.h));
                clear = clear && sqrt(gx * gx + gy * gy) > small / 2 + 4;
            }
        }
        if (clear) {
            *ox = x, *oy = y;
            return true;
        }
    }
    *ox = mx + cos(away) * reach, *oy = my + sin(away) * reach;
    return true;
}

static void check_bounce_spots(void) {
    CHECK(swift_occurrences(SESSION_FILE, "let small = parameters.ride.bubbles.small.double, reach = wheel.w.double / 2 + 8") == 1 &&
              swift_occurrences(SESSION_FILE, "let a = away + Double((i + 1) / 2) * Double.pi / 8 * (i % 2 == 0 ? 1 : -1)") == 1 &&
              swift_occurrences(SESSION_FILE, "return (dx * dx + dy * dy).squareRoot() > small + 4") == 1 &&
              swift_occurrences(SESSION_FILE, "return gap(r, x, y) > small / 2 + 4") == 1,
          "accessibleBounce reads as written again here");
    // Through a lap, both rear wheels: the tap the session queues is the spot, and its stroke is a tap.
    sc_session *s = new_session();
    int checked = 0, wrong = 0;
    for (int t = 0; t < 3400; t += 7) {
        while (s->snapshot.tick < t) {
            sc_session_advance(s);
        }
        for (int side = 0; side < 2; side++) {
            double x, y;
            bool has = bounce_again(s, side == 0, &x, &y);
            if (!sc_session_accepts_stroke(s)) {
                // The phone visit has the ride: no stroke.
                sc_session_accessible_bounce(s, side == 0);
                wrong += s->queue_count != 0;
                continue;
            }
            sc_session_accessible_bounce(s, side == 0);
            if (!has) {
                wrong += s->queue_count != 0;
                continue;
            }
            bool tap = s->queue_count == 3 && s->queue[0].phase == SC_TOUCH_BEGAN && s->queue[1].phase == SC_TOUCH_NONE && s->queue[2].phase == SC_TOUCH_ENDED &&
                       s->queue[0].x == sc_fixed_from_double(x) && s->queue[0].y == sc_fixed_from_double(y) && s->queue[2].x == s->queue[0].x &&
                       s->queue[2].y == s->queue[0].y;
            wrong += !tap;
            checked++;
            // Let the stroke run before the other side's.
            for (int k = 0; k < 4; k++) {
                sc_session_advance(s);
            }
        }
    }
    CHECK(checked > 400 && wrong == 0, "%d taps where the Swift puts them, %d wrong", checked, wrong);
    end_session(s);
}

static sc_picture_rect rect(double x, double y, double w, double h) {
    return (sc_picture_rect){sc_fixed_from_double(x), sc_fixed_from_double(y), sc_fixed_from_double(w), sc_fixed_from_double(h)};
}

static void check_bounce_layouts(void) {
    // The rear-left wheel at (100, 500), 40 points square, the others round it; its first spot is 28 points straight away
    // from the wheels' centre, down and left.
    sc_bullpen_cart_on_picture on;
    memset(&on, 0, sizeof on);
    for (int k = 0; k < 4; k++) {
        on.has_wheel[k] = true;
    }
    on.wheels[SC_WHEEL_REAR_LEFT] = rect(100, 500, 40, 40);
    on.wheels[SC_WHEEL_REAR_RIGHT] = rect(200, 500, 40, 40);
    on.wheels[SC_WHEEL_FRONT_LEFT] = rect(100, 400, 40, 40);
    on.wheels[SC_WHEEL_FRONT_RIGHT] = rect(200, 400, 40, 40);
    const double small = 20, reach = 28, away = atan2(520.0 - 470.0, 120.0 - 170.0);
    double x, y;
    CHECK(sc_bounce_spot(&on, SC_WHEEL_REAR_LEFT, small, &x, &y) && fabs(x - (120 + cos(away) * reach)) < 1e-9 && fabs(y - (520 + sin(away) * reach)) < 1e-9,
          "the first spot, straight away: %.2f, %.2f", x, y);
    // Another wheel over it: the next spot round, clear of that wheel.
    on.wheels[SC_WHEEL_FRONT_RIGHT] = rect(80, 525, 40, 40);
    double cx = (120 + 220 + 120 + 100) / 4.0, cy = (520 + 520 + 420 + 545) / 4.0, tilt = atan2(520 - cy, 120 - cx);
    CHECK(sc_bounce_spot(&on, SC_WHEEL_REAR_LEFT, small, &x, &y), "a spot");
    int found = -1;
    for (int i = 0; i < 16 && found < 0; i++) {
        double a = tilt + (double)((i + 1) / 2) * 3.141592653589793 / 8 * (i % 2 == 0 ? 1 : -1);
        if (fabs(x - (120 + cos(a) * reach)) < 1e-9 && fabs(y - (520 + sin(a) * reach)) < 1e-9) {
            found = i;
        }
    }
    double gx = fmax(fmax(80 - x, 0), x - 120), gy = fmax(fmax(525 - y, 0), y - 565);
    CHECK(found > 0 && sqrt(gx * gx + gy * gy) > small / 2 + 4, "a wheel over the first spot: spot %d, %.1f points clear of it", found,
          sqrt(gx * gx + gy * gy));
    // A pipe there instead.
    on.wheels[SC_WHEEL_FRONT_RIGHT] = rect(200, 400, 40, 40);
    on.has_pipe[0] = true;
    on.pipes[0] = (sc_picture_point){sc_fixed_from_double(120 + cos(away) * reach), sc_fixed_from_double(520 + sin(away) * reach)};
    double px, py;
    CHECK(sc_bounce_spot(&on, SC_WHEEL_REAR_LEFT, small, &px, &py) && hypot(px - (120 + cos(away) * reach), py - (520 + sin(away) * reach)) > small + 4,
          "a pipe over the first spot: a spot clear of it");
    // Everywhere blocked: straight away all the same.
    on.wheels[SC_WHEEL_FRONT_RIGHT] = rect(60, 460, 120, 120);
    double fx, fy;
    // The wheels' centre is now (145, 495): straight away is down and left again.
    double fallback = atan2(520.0 - 495.0, 120.0 - 145.0);
    CHECK(sc_bounce_spot(&on, SC_WHEEL_REAR_LEFT, small, &fx, &fy) && fabs(fx - (120 + cos(fallback) * reach)) < 1e-9 &&
              fabs(fy - (520 + sin(fallback) * reach)) < 1e-9,
          "blocked all round: straight away all the same");
    on.has_wheel[SC_WHEEL_REAR_LEFT] = false;
    CHECK(!sc_bounce_spot(&on, SC_WHEEL_REAR_LEFT, small, &fx, &fy), "no wheel on the picture, no spot");
}

static void check_whaley_lift(void) {
    // StadiumSession.accessibleWhaley: only while Whaley is on the board; ten seconds at most. The ride starts in the
    // Whaley quadrant; once it leaves, there is no lift to start.
    sc_session *s = new_session();
    while (s->game.whaley_shown && s->snapshot.tick < 3000) {
        sc_session_advance(s);
    }
    sc_session_accessible_whaley(s);
    CHECK(!s->game.whaley_shown && sc_session_accepts_stroke(s) && !s->has_whaley_assist, "no Whaley on the board at tick %d, no lift",
          s->snapshot.tick);
    int stopped = s->jumbotron->tick;
    ticks(s, 10);
    CHECK(s->jumbotron->tick == stopped && !s->inputs[s->input_count - 1].frame_count, "Whaley waits off the board");
    sc_session_set_repeat(s, SC_REPEAT_WHALEY);
    sc_session_set_parked(s, true);
    for (int t = 0; t < 400 && !s->game.whaley_shown; t++) {
        sc_session_advance(s);
    }
    CHECK(s->game.whaley_shown, "parked where Whaley's game is on");
    int from = s->game.tick;
    sc_session_accessible_whaley(s);
    CHECK(!sc_session_accepts_stroke(s) && !sc_session_finger_began(s, 10, 10), "the lift runs, and no finger meanwhile");
    CHECK(s->has_whaley_assist && s->whaley_assist.until == from + 600 && s->whaley_assist.hand.kind == SC_WHALEY_ONCE,
          "WhaleyHand(.once), until ten seconds on");
    int began = 0, released = 0, jumps = 0;
    bool zoomed = false;
    while (s->has_whaley_assist && s->game.tick < from + 700) {
        sc_session_advance(s);
        int phase = s->inputs[s->input_count - 1].finger.phase;
        began += phase == SC_TOUCH_BEGAN;
        released += phase == SC_TOUCH_ENDED || phase == SC_TOUCH_CANCELLED;
        zoomed |= s->game.has_jumbo && s->game.whaley_engaged && s->game.whaley_over_count > 0;
        const sc_whaley_snapshot *w = &s->snapshot.ride.whaley;
        for (int i = 0; i < w->event_count; i++) {
            jumps += w->events[i].kind == SC_WHALEY_BUBBLE_CONTACT && w->events[i].bounced;
        }
    }
    CHECK(!s->has_whaley_assist && s->game.tick < from + 600 && sc_session_accepts_stroke(s),
          "lift finished in %d ticks", s->game.tick - from);
    CHECK(began == 2 && released == 2 && s->game.whaley.ready && zoomed && jumps > 0,
          "tap, carry and lift (%d presses, %d releases, %d jumps)", began, released, jumps);
    ticks(s, s->parameters.ride.whaley.zoom_ticks + 1);
    CHECK(!s->game.has_jumbo, "releasing the bubble returns to the ride");

    sc_session *replay = new_session();
    for (int i = 1; i < s->input_count; i++) sc_session_advance_with(replay, &s->inputs[i]);
    CHECK(replay->game.digest.value == s->game.digest.value && replay->jumbotron->tick == s->jumbotron->tick &&
              replay->jumbotron->frame.observation.x == s->jumbotron->frame.observation.x &&
              replay->jumbotron->frame.observation.y == s->jumbotron->frame.observation.y,
          "replay keeps the game and picture in step");
    sc_session_play_again(replay, 1);
    CHECK(replay->jumbotron->tick == 1 && !replay->jumbotron->frame.sequence && !replay->game.whaley.ready,
          "a fresh ride clears the board game");
    end_session(replay);
    end_session(s);
}

/// How many fans' beepers the mixer plays, and whether a bubble is aimed at a fan.
static int beepers(const sc_session *s) {
    sc_audio a;
    sc_audio_init(&a);
    sc_audio_voices(&a, s);
    int playing = 0;
    for (int i = 0; i < SC_AUDIO_BEEPERS; i++) {
        playing += a.beepers[i].voice.playing;
    }
    sc_audio_free(&a);
    return playing;
}

static bool aiming(const sc_session *s) {
    sc_picture_map map = sc_session_map(s);
    sc_bubble_mark marks[16];
    int n = sc_ride_bubbles(&s->snapshot, &s->parameters, &map, marks, 16);
    bool aimed = false;
    for (int i = 0; i < n; i++) {
        aimed |= marks[i].has_aim;
    }
    return aimed;
}

static void check_whaley_play(void) {
    // One finger plays Whaley: it presses on the board and holds. The bubble under it lasts until it lifts.
    sc_session *s = new_session();
    sc_session_set_repeat(s, SC_REPEAT_WHALEY);
    sc_session_set_parked(s, true);
    ticks(s, 30);
    sc_turret_camera cam = sc_game_camera(&s->game);
    sc_vec3 corners[4];
    sc_screen_corners(&s->game.screen, corners);
    sc_picture_point top, bottom;
    bool seen = sc_turret_point(&cam, corners[1], &top) && sc_turret_point(&cam, corners[2], &bottom);
    CHECK(seen && sc_session_finger_began(s, sc_fixed_to_double(bottom.x) - 60, sc_fixed_to_double(top.y + bottom.y) / 2), "a press on the board");
    ticks(s, 40);
    const sc_bubble *held = sc_game_held_bubble(&s->game);
    CHECK(held && s->game.has_jumbo && s->game.jumbo.bubble == held->id && s->game.jumbo.k == s->parameters.ride.whaley.zoom_ticks,
          "the camera goes to the board, with a bubble under the finger");
    int id = held ? held->id : -1, uses = held ? held->uses_left : 0, jumps = 0, popped = 0, side = -1;
    whaley_set_invincible(s->jumbotron->game, true);
    for (int t = 0; t < 1200; t++) {
        // Under Whaley, now on one side of him and now on the other.
        cam = sc_game_camera(&s->game);
        const sc_whaley_observation *w = &s->game.whaley;
        sc_picture_point q;
        if (sc_game_screen_point(&s->game, &cam, sc_whaley_centre_x(w) + sc_fixed_from_double(36 * side), sc_whaley_centre_y(w) - sc_fixed_from_double(70), &q)) {
            sc_session_finger_moved(s, sc_fixed_to_double(q.x), sc_fixed_to_double(q.y));
        }
        sc_session_advance(s);
        const sc_whaley_snapshot *o = &s->snapshot.ride.whaley;
        for (int i = 0; i < o->event_count; i++) {
            if (o->events[i].kind == SC_WHALEY_BUBBLE_CONTACT) {
                popped += o->events[i].popped;
                jumps += o->events[i].bounced;
                side = o->events[i].bounced ? -side : side;
            }
        }
    }
    held = sc_game_held_bubble(&s->game);
    CHECK(jumps > 20 && !popped && held && held->id == id && held->uses_left == uses && s->game.has_jumbo, "%d jumps off one bubble, which lasts", jumps);
    // A fan has called meanwhile, and waits.
    CHECK(sc_ride_live(&s->snapshot) && !aiming(s) && s->film_phase == 0 && !beepers(s), "a request keeps quiet, and the bubble is not aimed at it");
    sc_session_finger_ended(s, s->finger_x, s->finger_y);
    ticks(s, s->parameters.ride.whaley.zoom_ticks + 1);
    CHECK(!s->game.has_jumbo && sc_ride_live(&s->snapshot) && beepers(s) == 1, "and is heard once the camera is back on the ride");
    end_session(s);
}

static void check_menu(void) {
    // SessionTests.theBarsMenuSetsTheDebugLevelAndTheStaticMode
    static const char *const titles[5] = {"Normal", "Hot dog cannon", "Whaley 2D", "Balk", "Interlude"};
    for (int k = 0; k < 5; k++) {
        CHECK(strcmp(sc_ride_debug_title(k), titles[k]) == 0, "debugTitle(%d) is %s", k, titles[k]);
    }
    sc_session *s = new_session();
    ticks(s, 1);
    sc_menu_line lines[5];
    int n = sc_ride_menu_tally(&s->snapshot, &s->parameters, lines);
    CHECK(n == 3 && strcmp(lines[0].text, "Points 0") == 0 && strcmp(lines[1].text, "Called right 0") == 0 && strcmp(lines[2].text, "Called wrong 0") == 0,
          "the tally at the start");
    sc_session_set_repeat(s, SC_REPEAT_WHALEY);
    sc_session_set_parked(s, true);
    CHECK(sc_session_repeat_state(s) == SC_REPEAT_WHALEY && sc_session_parked(s), "as picked, before the tick");
    ticks(s, 1);
    const sc_repeat_snapshot *r = &s->snapshot.ride.repeat;
    sc_fixed spot;
    bool has_spot = sc_repeat_spot(&s->parameters.ride.repeat, SC_REPEAT_WHALEY, &spot);
    CHECK(s->snapshot.tick == 2 && r->state == SC_REPEAT_WHALEY && r->parked && has_spot && r->has_parked_at && r->parked_at == spot,
          "held at the Whaley spot");
    const sc_input *in = &s->inputs[s->input_count - 1];
    CHECK(in->finger.phase == SC_TOUCH_NONE && in->repeat == SC_REPEAT_WHALEY && in->parked == 1 && !in->done, "recorded as one input");
    sc_car at = s->snapshot.car;
    ticks(s, 120);
    CHECK(memcmp(&s->snapshot.car, &at, sizeof at) == 0 && s->snapshot.ride.whaley.shown, "held where the Jumbotron's game is on");
    CHECK(sc_session_repeat_state(s) == SC_REPEAT_WHALEY && sc_session_parked(s), "the menu's state is the game's");
    sc_menu_line before[5], after[5];
    int nb = sc_ride_menu_tally(&s->snapshot, &s->parameters, before);
    ticks(s, 1);
    int na = sc_ride_menu_tally(&s->snapshot, &s->parameters, after);
    bool same = nb == na;
    for (int i = 0; i < nb && same; i++) {
        same = strcmp(before[i].text, after[i].text) == 0 && strcmp(before[i].symbol, after[i].symbol) == 0;
    }
    CHECK(same && sc_session_repeat_state(s) == SC_REPEAT_WHALEY && sc_session_parked(s), "the menu left alone by a tick that changes nothing in it");
    sc_session_set_repeat(s, SC_REPEAT_PITCHER);
    ticks(s, 60);
    has_spot = sc_repeat_spot(&s->parameters.ride.repeat, SC_REPEAT_PITCHER, &spot);
    CHECK(has_spot && s->snapshot.ride.repeat.parked_at == spot && s->snapshot.ride.pitcher.in_view, "held at the pitcher's spot, him in view");
    sc_session_set_parked(s, false);
    ticks(s, 60);
    CHECK(!sc_repeat_is_held(&s->snapshot.ride.repeat) && s->snapshot.car.speed > sc_fixed_from_double(2.9), "driving again");
    sc_session_set_repeat(s, SC_REPEAT_OFF);
    ticks(s, 1);
    CHECK(s->snapshot.tick == 244 && sc_session_repeat_state(s) == SC_REPEAT_OFF && !sc_session_parked(s) && !sc_repeat_is_held(&s->snapshot.ride.repeat),
          "back to normal at tick %d", s->snapshot.tick);
    end_session(s);
    sc_session *d = new_session();
    advance_to_live(d);
    n = sc_ride_menu_tally(&d->snapshot, &d->parameters, lines);
    CHECK(d->snapshot.tick == 636 && n > 0 && strcmp(lines[0].text, "A fan is choosing") == 0, "a fan is choosing at tick %d", d->snapshot.tick);
    end_session(d);
}

// MARK: Overlays · raylib captions and announcements

static void check_captions(void) {
    sc_session *s = new_session();
    sc_access a;
    sc_access_init(&a);
    char said[128];
    // The ride starts in the Whaley quadrant.
    CHECK(s->snapshot.ride.whaley.shown && sc_access_refresh(&a, &s->snapshot, true, said, sizeof said) &&
              strcmp(a.label, "Bullpen Car on the track. Whaley on the Jumbotron") == 0 && !said[0],
          "the ride: %s", a.label);
    CHECK(a.action_count == 3 && a.actions[0] == SC_ACTION_WHALEY && a.actions[1] == SC_ACTION_BOUNCE_LEFT && a.actions[2] == SC_ACTION_BOUNCE_RIGHT,
          "the lift and two bounces offered");
    ticks(s, 1);
    CHECK(!sc_access_refresh(&a, &s->snapshot, true, said, sizeof said), "nothing changes while nothing it says changes");
    while (s->snapshot.ride.whaley.shown && s->snapshot.tick < 3000) {
        sc_session_advance(s);
    }
    CHECK(sc_access_refresh(&a, &s->snapshot, true, said, sizeof said) && strcmp(a.label, "Bullpen Car on the track") == 0 && a.action_count == 2 &&
              a.actions[0] == SC_ACTION_BOUNCE_LEFT,
          "out of the quadrant: %s", a.label);
    advance_to_live(s);
    const sc_incident *inc = sc_ride_live(&s->snapshot);
    CHECK(inc && s->snapshot.tick < inc->start, "the reel spins first");
    if (!inc) {
        end_session(s);
        return;
    }
    sc_incident request = *inc;
    CHECK(sc_access_refresh(&a, &s->snapshot, true, said, sizeof said) && !said[0], "the reel: %s", a.label);
    char expected[256];
    snprintf(expected, sizeof expected, "Bullpen Car on the track. Fan %d. Waiting for thought bubble to settle", request.figure);
    CHECK(strcmp(a.label, expected) == 0 && a.action_count == 2, "%s", a.label);
    ticks(s, request.start - s->snapshot.tick);
    CHECK(sc_access_refresh(&a, &s->snapshot, true, said, sizeof said), "the reveal changes the label");
    static const char *const words[] = {"Hot dog", "baseball. Not hot dog", "music. Not hot dog", "mustard. Not hot dog"};
    snprintf(expected, sizeof expected, "Bullpen Car on the track. Fan %d. %s", request.figure, words[request.symbol]);
    CHECK(strcmp(a.label, expected) == 0 && strcmp(said, words[request.symbol]) == 0, "%s; announced: %s", a.label, said);
    CHECK(a.action_count == 3 && a.actions[0] == SC_ACTION_SHOT, "the shot offered first");
    // Announced once: the same reveal again says nothing, nor does a run without a screen reader.
    sc_access b = a;
    b.has_key = false;
    CHECK(sc_access_refresh(&b, &s->snapshot, true, said, sizeof said) && !said[0], "one announcement per reveal");
    sc_access quiet;
    sc_access_init(&quiet);
    CHECK(sc_access_refresh(&quiet, &s->snapshot, false, said, sizeof said) && !said[0], "none without a screen reader");
    // The result, in the headline's words.
    sc_session_accessible_shot(s);
    while (!has_event(s, SC_EVENT_RESULT) && s->snapshot.tick <= request.end) {
        sc_session_advance(s);
    }
    sc_session_advance(s);
    const sc_incident *after = sc_ride_crew_doll(&s->snapshot);
    if (after && after->result >= 0) {
        sc_access_refresh(&a, &s->snapshot, true, said, sizeof said);
        char headline[64];
        snprintf(headline, sizeof headline, "%s", sc_shot_headline(after->result));
        for (char *c = headline; *c; c++) {
            *c = (char)(*c >= 'A' && *c <= 'Z' ? *c - 'A' + 'a' : *c);
        }
        snprintf(expected, sizeof expected, "Bullpen Car on the track. Fan %d. %s", after->figure, headline);
        CHECK(strcmp(a.label, expected) == 0 && a.action_count == 2, "the result: %s", a.label);
    } else {
        CHECK(false, "the crew's doll keeps its result after the shot");
    }
    // Exercise every reveal while a garden fan and the temporary board picture are both present.
    s->snapshot.ride.incident = request;
    s->snapshot.tick = request.start;
    s->snapshot.ride.whaley.shown = true;
    s->snapshot.ride.incident.garden = true;
    for (int symbol = SC_SYMBOL_HOT_DOG; symbol <= SC_SYMBOL_MUSTARD; symbol++) {
        s->snapshot.ride.incident.symbol = symbol;
        sc_access_init(&a);
        snprintf(expected, sizeof expected, "Bullpen Car on the track. Whaley on the Jumbotron. Fan %d. %s", request.figure, words[symbol]);
        CHECK(sc_access_refresh(&a, &s->snapshot, true, said, sizeof said) && !strcmp(a.label, expected) && !strcmp(said, words[symbol]),
              "garden reveal %d: %s, announced %s", symbol, a.label, said);
    }
    end_session(s);
    // The board announces Whaley and offers the lift.
    sc_session *w = new_session();
    sc_session_set_repeat(w, SC_REPEAT_WHALEY);
    sc_session_set_parked(w, true);
    for (int t = 0; t < 400 && !w->snapshot.ride.whaley.shown; t++) {
        sc_session_advance(w);
    }
    sc_access_init(&a);
    sc_access_refresh(&a, &w->snapshot, true, said, sizeof said);
    CHECK(strcmp(a.label, "Bullpen Car on the track. Whaley on the Jumbotron") == 0 && a.action_count == 3 && a.actions[0] == SC_ACTION_WHALEY,
          "%s", a.label);
    sc_access_perform(w, a.actions[0]);
    CHECK(w->has_whaley_assist, "the action starts the lift");
    end_session(w);
    // The interlude: the ride waits, and nothing is offered.
    sc_session *i = new_session();
    sc_session_set_repeat(i, SC_REPEAT_INTERLUDE);
    for (int t = 0; t < 3000 && !i->snapshot.ride.interlude.has_on; t++) {
        sc_session_advance(i);
    }
    sc_access_init(&a);
    sc_access_refresh(&a, &i->snapshot, true, said, sizeof said);
    CHECK(i->snapshot.ride.interlude.has_on &&
              strcmp(a.label, "The interlude: the ride waits while a fan looks at the game's stats on his phone; its Done goes back to the ride") == 0 &&
              a.action_count == 0,
          "%s", a.label);
    end_session(i);
}

// MARK: ViewTests · the proposed centered view, measured and left off for new games

static bool same_view(const sc_view_parameters *a, const sc_view_parameters *b) { return memcmp(a, b, sizeof *a) == 0; }

// The same seed reaches the same first spectator before the pitcher comes into view.
static void check_request_odds(void) {
    sc_stadium_parameters p = stadium();
    p.seed = 9;
    sc_session *s = malloc(sizeof *s);
    sc_session_init(s, &p);
    ticks(s, 940);
    sc_recording old = sc_session_recording(s);
    const sc_incident *inc = sc_ride_live(&s->snapshot);
    CHECK(old.version == 6 && inc && inc->figure == 25 && inc->symbol == SC_SYMBOL_HOT_DOG, "the version 6 draw at tick 940");
    sc_session_play_again(s, 9);
    ticks(s, 940);
    sc_recording fresh = sc_session_recording(s);
    inc = sc_ride_live(&s->snapshot);
    CHECK(fresh.version == 9 && fresh.parameters.ride.alarm.quiet_in_pitcher_view && fresh.parameters.ride.alarm.protect_balk &&
              fresh.parameters.crowd.hot_dog_percent == 40 && inc && inc->figure == 25 && inc->symbol == SC_SYMBOL_MUSTARD &&
              !sc_symbol_requires_hot_dog(inc->symbol),
          "play again records the new fan rules and fan 25 reveals mustard at tick 940");
    end_session(s);
}

static void check_views(void) {
    // ViewTests.theCenteredViewIsMeasuredAndNewGamesKeepTheAcceptedView
    sc_stadium_parameters shipped = stadium(), applied, others, base;
    // Only the factory could apply a profile, and it applies the accepted view.
    CHECK(SC_VIEW_NEW_SESSIONS == SC_VIEW_ACCEPTED && strcmp(sc_view_profile_names[SC_VIEW_NEW_SESSIONS], "accepted") == 0, "new sessions: accepted");
    sc_view_profile_apply(SC_VIEW_ACCEPTED, &shipped, &applied);
    CHECK(sc_stadium_parameters_equal(&applied, &shipped), "the accepted view changes nothing");
    sc_session_base(390, 844, shipped.seed, &base);
    CHECK(base.crowd.hot_dog_percent == 40 && shipped.crowd.hot_dog_percent == 50, "new games use 40%% and version 6 retains its draw");
    base.crowd.hot_dog_percent = shipped.crowd.hot_dog_percent;
    CHECK(base.ride.alarm.protect_balk && !shipped.ride.alarm.protect_balk, "new games reserve three seconds for each balk");
    base.ride.alarm.protect_balk = shipped.ride.alarm.protect_balk;
    CHECK(base.ride.alarm.quiet_in_pitcher_view && !shipped.ride.alarm.quiet_in_pitcher_view && !sc_stadium_parameters_equal(&base, &shipped),
          "new games suppress requests around the pitcher and version 6 retains its timing");
    base.ride.alarm.quiet_in_pitcher_view = shipped.ride.alarm.quiet_in_pitcher_view;
    CHECK(sc_stadium_parameters_equal(&base, &shipped), "the standard picture keeps the other stadium parameters");
    sc_view_profile_apply(SC_VIEW_CENTERED, &shipped, &others);
    CHECK(!same_view(&others.ride.view, &shipped.ride.view), "the candidate changes the view");
    others.ride.view = shipped.ride.view;
    CHECK(sc_stadium_parameters_equal(&others, &shipped), "the candidate changes recorded view fields only");
    // Resizing before play restarts with the accepted view; resizing during interaction changes nothing.
    sc_session *r = new_session();
    sc_session_view_resized(r, 393, 852, 7);
    CHECK(r->parameters.crowd.hot_dog_percent == 40 && r->parameters.ride.alarm.quiet_in_pitcher_view && r->parameters.ride.alarm.protect_balk,
          "an early resize keeps the new fan rules and balk hold");
    CHECK(same_view(&r->parameters.ride.view, &shipped.ride.view) && r->snapshot.tick == 0, "a resize before play keeps the accepted view");
    ticks(r, 10);
    CHECK(sc_session_finger_began(r, 120, 300), "a finger");
    ticks(r, 2);
    sc_stadium_parameters during = r->parameters;
    sc_session_view_resized(r, 430, 932, 8);
    CHECK(sc_stadium_parameters_equal(&r->parameters, &during) && r->snapshot.tick == 12, "a resize while touched changes nothing");
    sc_session_finger_ended(r, 120, 300);
    end_session(r);

    const float w = 390, h = 844;
    char seen[SC_VIEW_PROFILES][2048];
    for (int profile = 0; profile < SC_VIEW_PROFILES; profile++) {
        sc_stadium_parameters p;
        sc_view_profile_apply(profile, &shipped, &p);
        sc_session s;
        sc_session_init(&s, &p);
        sc_view_composition opening, close;
        sc_snapshot first = s.snapshot;
        sc_v2f first_wheels[4];
        int first_count = sc_view_wheel_centres(&first, first_wheels);
        bool measured = sc_view_measure(&first, &p, w, h, SC_VIEW_USABLE_TOP, &opening);
        CHECK(measured, "%s: the opening view measures", sc_view_profile_names[profile]);
        double nearest = -1;
        sc_view_composition pass = {0};
        sc_v2f pass_wheels[4];
        int pass_count = 0;
        seen[profile][0] = 0;
        int last_start = -1, last_figure = -1;
        for (int t = 0; t < 3200; t++) {
            sc_session_advance(&s);
            const sc_snapshot *snap = &s.snapshot;
            if (snap->ride.has_incident && (snap->ride.incident.start != last_start || snap->ride.incident.figure != last_figure)) {
                last_start = snap->ride.incident.start, last_figure = snap->ride.incident.figure;
                char item[32];
                snprintf(item, sizeof item, "%s%d:%d", seen[profile][0] ? " " : "", last_start, last_figure);
                if (strlen(seen[profile]) + strlen(item) + 1 < sizeof seen[profile]) {
                    strcat(seen[profile], item);
                }
            }
            if (!sc_view_is_ordinary(snap)) {
                continue;
            }
            double d = sc_view_board_distance(snap, &p);
            if (nearest < 0 || d < nearest) {
                nearest = d;
                if (sc_view_measure(snap, &p, w, h, SC_VIEW_USABLE_TOP, &pass)) {
                    pass_count = sc_view_wheel_centres(snap, pass_wheels);
                }
            }
        }
        close = pass;
        CHECK(nearest >= 0, "%s: an ordinary pass", sc_view_profile_names[profile]);
        // The archive: the measured composition of each profile on the standard portrait picture.
        char a_text[160], b_text[160];
        sc_view_describe(&opening, a_text, sizeof a_text);
        sc_view_describe(&close, b_text, sizeof b_text);
        printf("%s view, opening: %s\n", sc_view_profile_names[profile], a_text);
        printf("%s view, nearest ordinary pass at %.1f m: %s\n", sc_view_profile_names[profile], nearest, b_text);
        printf("%s view, incidents: %s\n", sc_view_profile_names[profile], seen[profile]);
        if (profile == SC_VIEW_CENTERED) {
            CHECK(opening.offset < 0.05 && close.offset < 0.05, "the board's midpoint in the central tenth (%.3f, %.3f)", opening.offset, close.offset);
            CHECK(opening.inside && close.inside, "all four corners and the housing below the inset and menu");
            CHECK(close.share > opening.share, "the board grows as the distance closes (%.3f to %.3f)", opening.share, close.share);
            int outside = 0;
            for (int k = 0; k < pass_count + first_count; k++) {
                sc_v2f q = k < pass_count ? pass_wheels[k] : first_wheels[k - pass_count];
                outside += !(q.x >= 0 && q.x <= w && q.y >= SC_VIEW_USABLE_TOP && q.y <= h);
            }
            CHECK(pass_count + first_count > 0 && outside == 0, "every wheel centre in the usable picture (%d outside)", outside);
        }
        sc_session_free(&s);
    }
    // A different view may choose different people with the same seed; the difference is recorded, not hidden.
    if (strcmp(seen[SC_VIEW_ACCEPTED], seen[SC_VIEW_CENTERED]) != 0) {
        printf("The centered view changes the selected spectators with the same seed\n");
    }
    // The candidate's numbers, as the Swift writes them.
    CHECK(swift_occurrences("Sources/StadiumKit/Model/ViewProfile.swift", "        q.ride.view.yawOffset = .zero") == 1 &&
              swift_occurrences("Sources/StadiumKit/Model/ViewProfile.swift", "        q.ride.view.pitchBelow = Fixed(17.0 / 360.0)") == 1 &&
              swift_occurrences("Sources/StadiumKit/Model/ViewProfile.swift", "        q.ride.view.tanHalfV = Fixed(0.67)") == 1,
          "ViewProfile.centered's three fields");
    sc_stadium_parameters centered;
    sc_view_profile_apply(SC_VIEW_CENTERED, &shipped, &centered);
    CHECK(centered.ride.view.yaw_offset == 0 && centered.ride.view.pitch_below == sc_fixed_from_double(17.0 / 360.0) &&
              centered.ride.view.tan_half_v == sc_fixed_from_double(0.67),
          "and the port's");
    // The measure, written again: the corners projected, their midpoint, top and area, and the inset.
    sc_session *m = new_session();
    int measured = 0, wrong = 0;
    for (int profile = 0; profile < SC_VIEW_PROFILES; profile++) {
        sc_stadium_parameters q;
        sc_view_profile_apply(profile, &shipped, &q);
        for (int t = 0; t < 1600; t += 97) {
            while (m->snapshot.tick < t) {
                sc_session_advance(m);
            }
            sc_pinhole cam = sc_camera_ride_view(&m->snapshot, &q);
            sc_v3f display[4], housing[4];
            sc_camera_jumbotron_corners(&q, display);
            sc_view_housing_corners(&q, housing);
            float px[8], py[8];
            bool all = true;
            for (int k = 0; k < 8; k++) {
                all = all && sc_pinhole_project(&cam, k < 4 ? display[k] : housing[k - 4], w, h, &px[k], &py[k]);
            }
            sc_view_composition c;
            bool got = sc_view_measure(&m->snapshot, &q, w, h, SC_VIEW_USABLE_TOP, &c);
            if (got != all) {
                wrong++;
                continue;
            }
            if (!all) {
                continue;
            }
            float mxs = (((0 + px[0]) + px[1]) + px[2]) + px[3], area = 0, top = py[0];
            bool inside = true;
            for (int k = 0; k < 4; k++) {
                area += px[k] * py[(k + 1) % 4] - px[(k + 1) % 4] * py[k];
            }
            for (int k = 0; k < 8; k++) {
                top = py[k] < top ? py[k] : top;
                inside = inside && px[k] >= 0 && px[k] <= w && py[k] >= SC_VIEW_USABLE_TOP && py[k] <= h;
            }
            double offset = (double)(fabsf(mxs / 4 - w / 2) / w), share = (double)(fabsf(area) / 2 / (w * h));
            wrong += c.offset != offset || c.top != (double)top || c.inside != inside || c.share != share || c.tick != m->snapshot.tick;
            // A higher inset than the board's top corner cuts it.
            sc_view_composition high;
            sc_view_measure(&m->snapshot, &q, w, h, (float)c.top + 1, &high);
            wrong += high.inside;
            measured++;
        }
        sc_session_free(m);
        sc_session_init(m, &shipped);
    }
    CHECK(measured > 20 && wrong == 0, "%d compositions measured as written again, %d wrong", measured, wrong);
    end_session(m);
    // Ordinary: no zoom, phone visit, board zoom, field cut or pitcher fade.
    sc_session *o = new_session();
    sc_snapshot plain = o->snapshot;
    CHECK(sc_view_is_ordinary(&plain), "the opening view is ordinary");
    sc_snapshot faded = plain, zoomed = plain, cut = plain;
    faded.ride.pitcher.fade = sc_fixed_from_double(0.5);
    zoomed.ride.zoom = sc_fixed_from_double(1.2);
    cut.ride.pitcher.crew = SC_CREW_BALL;
    CHECK(!sc_view_is_ordinary(&faded) && !sc_view_is_ordinary(&zoomed) && !sc_view_is_ordinary(&cut), "a fade, a zoom or a cut is not");
    sc_v2f centres[4];
    int nc = sc_view_wheel_centres(&plain, centres), off = 0;
    for (int k = 0, j = 0; k < 4; k++) {
        if (plain.ride.bullpen_cart.has_wheel[k]) {
            sc_picture_rect wheel = plain.ride.bullpen_cart.wheels[k];
            off += fabs(centres[j].x - (sc_fixed_to_double(wheel.x) + sc_fixed_to_double(wheel.w) / 2)) > 1e-3 ||
                   fabs(centres[j].y - (sc_fixed_to_double(wheel.y) + sc_fixed_to_double(wheel.h) / 2)) > 1e-3;
            j++;
        }
    }
    CHECK(nc > 0 && off == 0, "the wheels' centres are their rectangles' (%d of %d off)", off, nc);
    end_session(o);
    // The housing's corners are the board's, each half a metre out along its axes and 5 cm back.
    sc_v3f display[4], housing[4];
    sc_camera_jumbotron_corners(&shipped, display);
    sc_view_housing_corners(&shipped, housing);
    for (int k = 0; k < 4; k++) {
        float dx = housing[k].x - display[k].x, dy = housing[k].y - display[k].y, dz = housing[k].z - display[k].z;
        float l = sqrtf(dx * dx + dy * dy + dz * dz);
        CHECK(fabsf(l - sqrtf(0.5f * 0.5f + 0.5f * 0.5f + 0.05f * 0.05f)) < 1e-4f, "housing corner %d is %.4f m out", k, l);
    }
}

// MARK: FingerTouchModel · the one touch the session follows

static void check_touches(void) {
    sc_session *s = new_session();
    sc_touch_model m = {false, 0};
    ticks(s, 30);
    sc_touch_began(&m, s, 7, 100, 400);
    sc_touch_began(&m, s, 8, 300, 400);
    CHECK(m.has_touch && m.touch == 7 && s->finger_down && s->finger_x == 100, "the first touch is the finger; a second is ignored");
    sc_touch_moved(&m, s, 8, 310, 410);
    CHECK(s->finger_x == 100 && s->finger_y == 400, "another touch's move moves nothing");
    sc_touch_moved(&m, s, 7, 120, 420);
    CHECK(s->finger_x == 120 && s->finger_y == 420, "only the finger moves it");
    sc_touch_ended(&m, s, 8, 310, 410);
    CHECK(m.has_touch && s->finger_down, "the other touch lifting ends nothing");
    sc_touch_cancelled(&m, s, 7);
    CHECK(!m.has_touch && !s->finger_down, "the finger's cancel releases it");
    ticks(s, 3);
    int cancelled = 0, began = 0;
    for (int i = 0; i < s->input_count; i++) {
        cancelled += s->inputs[i].finger.phase == SC_TOUCH_CANCELLED;
        began += s->inputs[i].finger.phase == SC_TOUCH_BEGAN;
    }
    CHECK(began == 1 && cancelled == 1, "one stroke recorded, cancelled once");
    // A touch the session refuses (a stroke VoiceOver scripted is running) is not followed.
    sc_session_accessible_bounce(s, true);
    sc_touch_began(&m, s, 9, 100, 400);
    CHECK(!m.has_touch && !s->finger_down, "no finger while a stroke runs");
    sc_touch_ended(&m, s, 9, 100, 400);
    ticks(s, 4);
    sc_touch_began(&m, s, 10, 100, 400);
    sc_touch_ended(&m, s, 10, 100, 400);
    CHECK(!m.has_touch && !s->finger_down, "a touch after the stroke is followed and lifts");
    // While the first touch is held, a release the session makes itself (the app leaving the foreground) leaves it
    // the finger until it lifts: a second touch is still ignored.
    ticks(s, 2);
    sc_touch_began(&m, s, 11, 100, 400);
    sc_session_finger_cancelled(s);
    sc_touch_began(&m, s, 12, 200, 400);
    CHECK(m.has_touch && m.touch == 11 && !s->finger_down, "the held touch keeps the model until it lifts");
    sc_touch_ended(&m, s, 11, 100, 400);
    CHECK(!m.has_touch, "and then it lifts");
    end_session(s);
}

// MARK: The Swift's lines, written again

/// TurfWear.initial, line for line from the Swift's text (each line is checked to be there).
static void check_initial_again(void) {
    static const char *const lines[] = {
        "        let role = SkinRole.effectWear.rawValue",
        "        for n in 0..<28 {",
        "            let angle = 2 * Double.pi * Variation.unit(seed: seed, role: role, index: n, channel: \"arc\")",
        "            let across = (Variation.unit(seed: seed, role: role, index: n, channel: \"across\") * 2 - 1) * (Ground.routeHalf - 0.8)",
        "            let radius = 0.35 + 0.9 * Variation.unit(seed: seed, role: role, index: n, channel: \"size\")",
        "            let deep = Variation.pick(4, seed: seed, role: role, index: n, channel: \"depth\")",
        "            let r = Ground.routeRadius + across",
        "            let x = Ground.fieldCentre.x + r * sin(angle), z = Ground.fieldCentre.y + r * cos(angle)",
        "            wear.stamp(x: x, z: z, radius: radius, amount: deep == 0 ? 220 : UInt8(30 + 40 * deep))",
    };
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++) {
        CHECK(swift_occurrences(WEAR_FILE, lines[i]) == 1, "TurfWear.initial reads %s", lines[i]);
    }
    double cx, cz;
    sc_ground_field_centre(&cx, &cz);
    const int64_t seeds[3] = {stadium().seed, 1, 20261220};
    for (int k = 0; k < 3; k++) {
        int64_t seed = seeds[k];
        sc_turf_wear again, port;
        sc_turf_wear_init(&again);
        for (int n = 0; n < 28; n++) {
            double angle = 2 * 3.141592653589793 * sc_variation_unit(seed, "effect.wear", n, "arc");
            double across = (sc_variation_unit(seed, "effect.wear", n, "across") * 2 - 1) * (sc_ground_route_half() - 0.8);
            double radius = 0.35 + 0.9 * sc_variation_unit(seed, "effect.wear", n, "size");
            int deep = sc_variation_pick(4, seed, "effect.wear", n, "depth");
            double r = sc_ground_route_radius() + across;
            double x = cx + r * sin(angle), z = cz + r * cos(angle);
            sc_turf_stamp(&again, x, z, radius, deep == 0 ? 220 : (uint8_t)(30 + 40 * deep));
        }
        sc_turf_wear_initial(&port, seed);
        CHECK(sc_turf_wear_equal(&again, &port), "the initial wear for seed %lld, written again (%d cells, the port %d)", (long long)seed, again.count,
              port.count);
        sc_turf_wear_free(&port), sc_turf_wear_free(&again);
    }
}

/// WheelTrack.step's footprints, written again from the Swift: every grounded wheel, every 0.1 m of its path, a footprint
/// of 0.14 m raising each turf cell by 18; a lift or a jump of 2.5 m or more breaks the path.
typedef struct track_again {
    bool has_last[4];
    double last_x[4], last_z[4], pending[4];
} track_again;

static void step_again(track_again *t, const sc_snapshot *s, const sc_stadium_parameters *p, sc_turf_wear *wear) {
    for (int k = 0; k < 4; k++) {
        double x, z;
        sc_wheel_contact(&s->car, k, &p->ride.bullpen_cart, &x, &z);
        bool grounded = s->ride.hops[k] <= 0;
        if (!grounded || !t->has_last[k]) {
            t->has_last[k] = grounded, t->last_x[k] = x, t->last_z[k] = z, t->pending[k] = 0;
            continue;
        }
        double dx = x - t->last_x[k], dz = z - t->last_z[k];
        double distance = sqrt(dx * dx + dz * dz);
        if (distance >= 2.5) {
            t->last_x[k] = x, t->last_z[k] = z, t->pending[k] = 0;
            continue;
        }
        double travelled = t->pending[k] + distance, along = 0.1 - t->pending[k];
        while (travelled >= 0.1 && distance > 0) {
            double u = along / distance;
            sc_turf_stamp(wear, t->last_x[k] + dx * u, t->last_z[k] + dz * u, 0.14, 18);
            travelled -= 0.1;
            along += 0.1;
        }
        t->pending[k] = travelled;
        t->last_x[k] = x, t->last_z[k] = z;
    }
}

typedef struct leg {
    int steps;
    double dx, dz, heading;
    int hops[4];
} leg;

static void check_footprints_again(void) {
    static const char *const lines[] = {
        "            let grounded = k < s.ride.hops.count ? s.ride.hops[k] <= 0 : true",
        "            if distance >= WheelTrack.relocation {",
        "            var travelled = pending[k] + distance",
        "            var along = TurfWear.sampleSpacing - pending[k]",
        "            while travelled >= TurfWear.sampleSpacing && distance > 0 {",
        "                let at = from + delta * t",
        "                wear.stamp(x: at.x, z: at.y)",
        "    mutating func stamp(x: Double, z: Double, radius: Double = footprint, amount: UInt8 = perStamp) {",
    };
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++) {
        CHECK(swift_occurrences(WEAR_FILE, lines[i]) == 1, "WheelTrack.step reads %s", lines[i]);
    }
    // Drives on the outfield grass: steady and uneven steps, a hop countdown of one, a parked stretch, a 3 m jump, a
    // wheel lifted alone, a turn.
    const leg legs[] = {
        {40, 0.05, 0, 0.25, {0, 0, 0, 0}},   {30, 0.13, 0.02, 0.24, {0, 0, 0, 0}}, {12, 0.07, 0, 0.25, {1, 1, 1, 1}},
        {20, 0.05, 0, 0.25, {0, 0, 0, 0}},   {15, 0, 0, 0.25, {0, 0, 0, 0}},       {1, 3.0, 0, 0.25, {0, 0, 0, 0}},
        {25, 0.031, 0, 0.25, {0, 0, 0, 0}},  {18, 0.05, 0.01, 0.25, {0, 2, 0, 0}}, {1, 2.4, 0, 0.25, {0, 0, 0, 0}},
        {30, 0.04, 0.03, 0.3, {0, 0, 0, 0}}, {1, 0.2, 0, 0.3, {0, 0, 1, 0}},       {20, 0.17, -0.02, 0.32, {0, 0, 0, 0}},
    };
    drive d;
    drive_init(&d);
    sc_wheel_track port;
    memset(&port, 0, sizeof port);
    track_again again;
    memset(&again, 0, sizeof again);
    sc_turf_wear wear_port, wear_again;
    sc_turf_wear_init(&wear_port);
    sc_turf_wear_init(&wear_again);
    double x = -20, z = 80;
    int tick = 1, mismatch = -1;
    for (size_t l = 0; l < sizeof legs / sizeof legs[0]; l++) {
        for (int n = 0; n < legs[l].steps; n++) {
            x += legs[l].dx, z += legs[l].dz;
            sc_snapshot s = drive_at(&d, tick++, x, z, legs[l].heading, legs[l].hops, 0);
            sc_wheel_track_step(&port, &s, &d.p, &wear_port);
            step_again(&again, &s, &d.p, &wear_again);
            if (mismatch < 0 && !sc_turf_wear_equal(&wear_port, &wear_again)) {
                mismatch = tick - 1;
            }
        }
    }
    CHECK(mismatch < 0 && wear_port.count > 100, "the footprints written again agree at every tick (first difference at %d; %d cells)", mismatch,
          wear_port.count);
    bool same_paths = true;
    for (int k = 0; k < 4; k++) {
        same_paths = same_paths && port.has_last[k] == again.has_last[k] && port.pending[k] == again.pending[k] &&
                     (!port.has_last[k] || (port.last_x[k] == again.last_x[k] && port.last_z[k] == again.last_z[k]));
    }
    CHECK(same_paths, "and so do the paths and their pending distances");
    sc_turf_wear_free(&wear_again), sc_turf_wear_free(&wear_port);
    drive_free(&d);
}

static void check_presenter_ticks(void) {
    // Presenter.swift: consuming the same tick twice changes nothing; the presenter compares its wear too.
    drive d;
    drive_init(&d);
    sc_presenter once, twice;
    sc_presenter_init(&once, 0, d.p.seed, d.game.figure_count);
    sc_presenter_init(&twice, 0, d.p.seed, d.game.figure_count);
    for (int n = 0; n < 60; n++) {
        sc_snapshot s = drive_at(&d, n + 1, -20 + n * 0.05, 80, 0.25, NULL, 0);
        sc_presenter_consume(&once, &s, &d.p, d.game.figures, d.game.figure_count);
        sc_presenter_consume(&twice, &s, &d.p, d.game.figures, d.game.figure_count);
        sc_presenter_consume(&twice, &s, &d.p, d.game.figures, d.game.figure_count);
        sc_snapshot older = drive_at(&d, n, -20 + n * 0.05 + 1, 80, 0.25, NULL, 0);
        sc_presenter_consume(&twice, &older, &d.p, d.game.figures, d.game.figure_count);
    }
    CHECK(sc_presenter_equal(&once, &twice), "a tick consumed twice, or an older one, changes nothing");
    sc_turf_stamp(&twice.wear, 10.1, 70.1, SC_TURF_FOOTPRINT, 1);
    CHECK(!sc_presenter_equal(&once, &twice), "two presenters differing in their wear differ");
    sc_presenter_free(&twice), sc_presenter_free(&once);
    drive_free(&d);
}

static bool same_cells(const fc_wear_cell *a, const fc_wear_cell *b, int n) {
    for (int i = 0; i < n; i++) {
        if (a[i].x != b[i].x || a[i].z != b[i].z || a[i].half != b[i].half || a[i].stage != b[i].stage || a[i].open != b[i].open || a[i].seed != b[i].seed) {
            return false;
        }
    }
    return true;
}

static void check_tile_cells(void) {
    // mirrorConstructedWear hands the library each tile's cells with the whole grid to look their neighbours up in.
    sc_stadium_parameters p = stadium();
    int count = 0;
    sc_input *inputs = sc_script_inputs(SC_HAND_RIDE, &p, 1200, &count);
    sc_game g;
    sc_game_init(&g, &p);
    sc_presenter pr;
    sc_presenter_init(&pr, 0, p.seed, g.figure_count);
    for (int t = 0; t < count; t++) {
        sc_snapshot s = sc_game_step(&g, &inputs[t]);
        sc_presenter_consume(&pr, &s, &p, g.figures, g.figure_count);
    }
    int tiles = sc_turf_versions(&pr.wear, NULL, 0), checked = 0, bordering = 0;
    sc_turf_version *v = malloc(sizeof(sc_turf_version) * (size_t)(tiles > 0 ? tiles : 1));
    sc_turf_versions(&pr.wear, v, tiles);
    for (int i = 0; i < tiles; i++) {
        sc_turf_cell tile = {v[i].x, v[i].z};
        int n = sc_turf_levels(&pr.wear, &tile, NULL, 0);
        sc_turf_level *levels = malloc(sizeof(sc_turf_level) * (size_t)(n > 0 ? n : 1));
        sc_wear_level *cells = malloc(sizeof(sc_wear_level) * (size_t)(n > 0 ? n : 1));
        fc_wear_cell *want = malloc(sizeof(fc_wear_cell) * (size_t)(n > 0 ? n : 1)), *got = malloc(sizeof(fc_wear_cell) * (size_t)(n > 0 ? n : 1)),
                     *alone = malloc(sizeof(fc_wear_cell) * (size_t)(n > 0 ? n : 1));
        sc_turf_levels(&pr.wear, &tile, levels, n);
        for (int k = 0; k < n; k++) {
            cells[k] = (sc_wear_level){levels[k].x, levels[k].z, levels[k].level};
        }
        int w = sc_wear_cells(cells, n, sc_turf_lookup, &pr.wear, want);
        int h = sc_wear_tile_cells(&pr.wear, tile.x, tile.z, got, n);
        sc_wear_list list = {cells, n};
        int a = sc_wear_cells(cells, n, sc_wear_list_level, &list, alone);
        checked += w == h && same_cells(want, got, w);
        // Cells on the tile's edge look across it: alone, their open sides would differ.
        bordering += a == w && !same_cells(want, alone, w);
        free(alone), free(got), free(want), free(cells), free(levels);
    }
    CHECK(tiles > 0 && checked == tiles, "every tile's cells as FieldGeometry.wear hands them over (%d of %d)", checked, tiles);
    CHECK(bordering > 0, "and their neighbours looked up across the tiles' edges (%d tiles)", bordering);
    free(v);
    sc_presenter_free(&pr);
    sc_game_free(&g);
    sc_inputs_free(inputs, count);
}

// MARK: Suites

void test_play_turf(void) {
    check_ground();
    check_grid();
    check_initial_again();
    sc_turf_wear a, b, c;
    sc_turf_wear_initial(&a, 1), sc_turf_wear_initial(&b, 2), sc_turf_wear_initial(&c, 1);
    CHECK(!sc_turf_wear_equal(&a, &b) && sc_turf_wear_equal(&a, &c), "the seed decides the older wear");
    int count;
    sc_turf_level *cells = all_levels(&a, &count);
    int off = 0;
    for (int i = 0; i < count; i++) {
        double x, z;
        sc_turf_centre((sc_turf_cell){cells[i].x, cells[i].z}, &x, &z);
        off += sc_ground_at(x, z) != SC_GROUND_TURF;
    }
    CHECK(off == 0 && count > 500 && has_stage(&a, 1) > 0 && has_stage(&a, 2) > 0 && has_stage(&a, 3) > 0,
          "28 older patches along the route: %d cells on turf, every stage", count);
    free(cells);
    sc_turf_wear_free(&c), sc_turf_wear_free(&b), sc_turf_wear_free(&a);
}

void test_play_footprints(void) {
    check_footprints_again();
    check_presenter_ticks();
    check_tile_cells();
    check_wear_grows_only_on_traversed_turf();
    check_lifts_and_relocations_never_bridge();
    check_wear_stays_bounded();
    check_wear_traces_each_wheel();
    check_restarts_restore_the_seeded_surface();
    check_ten_minutes_saturate_the_route();
}

void test_play_assists(void) {
    check_bounces_and_shots();
    check_bounce_spots();
    check_bounce_layouts();
    check_balk_zone_entry();
    check_assisted_shot_beside_the_balk_feed();
    check_assisted_script();
    check_whaley_lift();
    check_whaley_play();
}

void test_play_menus(void) { check_menu(); }

void test_play_views(void) {
    check_request_odds();
    check_views();
}

void test_play_touches(void) { check_touches(); }

void test_play_captions(void) { check_captions(); }

void test_play_sources(void) {
    static const swift_pin pins[] = {
        {WEAR_FILE, "enum Ground: Equatable, Sendable {", "5bcd48928488df76aa4982b8e954dc374a4fa586a78c8822400ce06cae5b4fd2"},
        {WEAR_FILE, "struct WearCell: Hashable, Comparable, Sendable {", "04de2cd0e288e701c983f1c3306b09617f7c9929b4ac50ecdbe5e9221b3a3055"},
        {WEAR_FILE, "struct TurfWear: Equatable, Sendable {", "450cde68955798cf5644897adbf64b6e4d0515a1570859ad557164425cb27c2e"},
        {"Sources/StadiumKit/Presentation/Presenter.swift", "struct StadiumPresenter: Equatable, Sendable {", "0d6fc45a3fecf6288b903f74715fb5fd67d3ffe3430be68790bee4e9e805070f"},
        {SESSION_FILE, "    private func stroke(_ inputs", "9c857529da825699f5ca01e21959f3ea5c36a766ea4a935a267425d22a3bb431"},
        {SESSION_FILE, "    func accessibleBounce(left: Bool) {", "a19f4af70a5f89f46eb3c4c355ee9aee63215fd0451542429b0a85c63c81bddc"},
        {SESSION_FILE, "    func accessibleWhaley() {", "8ab6c9fdd8022b8b07595cea63adf53a6db1986adce6f7d8f2290c70773dcb2d"},
        {SESSION_FILE, "    private struct WhaleyAssist {", "710d0dd3faeedfa1798b48a4beca5bb5bbb87b4d83a70bfcba1af404bcbf943a"},
        {SESSION_FILE, "    private func whaleyAssistInput() -> FingerInput {", "f8fcab75cdb57d241c5fddd3e3c87904ee6a79fca0dfc33d13ad75538e63b809"},
        {SESSION_FILE, "    func accessibleShot() {", "844a6b5c5ace6467c7e459169873a8791ea8fc9ed07ddb252d301a4df4953c27"},
        {SESSION_FILE, "    private struct Assist {", "1935ca660d7c649d04420f726397433c05f0f75d930badc603613f83a8c3fe0b"},
        {SESSION_FILE, "    private func assistInput() -> FingerInput {", "8b567f2b2c3c75067bf084e15d2e391c942b41fddd59c443e9caadcb81584e36"},
        {SESSION_FILE, "    private func refreshMenu() {", "ce6a15015bc8798b389e51bc0d65ae6c92a1dc2571e10b30c19c053c2ec2b03a"},
        {SESSION_FILE, "    func setRepeat(_ state", "97ecd2ae8a6635bdbcba2376d9d71367660a38a7fa60e130f29619b46f34d64c"},
        {SESSION_FILE, "    func setParked(_ on", "ac7e60645be8f1dd7869c84df9783bf79f76f2a92cea5166e4b4dd86d20d6ac9"},
        {SESSION_FILE, "    private func touch(_ phase", "f1a3613d51d03cfda510c8398f60cf6f9104b3d3b40dfe3761162cd1aa24cf40"},
        {"Sources/StadiumKit/Model/RideRig.swift", "    static func debugTitle(_ state: RepeatState) -> String {", "13aa8ef848b1440ad83eb604da00a19c63a5fb4b4c0a7862e0f5bcff2d60df4e"},
        {OVERLAYS_FILE, "        func refreshAccessibility() {", "50e595498820a523f2c0190c9559a83bf510cc6531011065dbf04cb34f294cbf"},
        {"Sources/StadiumKit/Model/ViewProfile.swift", "enum ViewProfile: String, CaseIterable, Sendable {", "143c3fb9abea0d9a685d891f9dd6a84f5781cec9bb93f392147b84124d1a28b1"},
        {"Sources/StadiumKit/Model/FingerTouchModel.swift", "final class FingerTouchModel {", "df300033188bea72b058e1446e999b8bfb1ea73892a288dee33d342c5bbaf307"},
        {VIEWS_FILE, "struct TopBar: View {", "64187d7e787f18012fe3b0eb27a7ec961fd42f8270e8f43fd5f761b89476d588"},
        {VIEWS_FILE, "struct MenuLabel: View {", "9b3a23010f84fac7dec8a22e0f36b93266efc0846b8a8da2fc5fdb17feb39837"},
        {VIEWS_FILE, "struct RideTallySection: View {", "03daf1acadb0702476a011f7da3fb9cf4ad76c721eef1b4c7e0b96abaae83ded"},
        {VIEWS_FILE, "struct DebugSection: View {", "589b04b9307474c56951b35b5e3847fbf115eb5ce2a0cf4798a856dcec37c5a9"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
    const literal_pair pairs[] = {
        {WEAR_FILE, "    static func at(x: Double, z: Double) -> Ground {", PORT_FILE, "sc_ground_kind sc_ground_at("},
        {WEAR_FILE, "    static func initial(seed: Int64) -> TurfWear {", PORT_FILE, "void sc_turf_wear_initial("},
        {WEAR_FILE, "    static func paint(_ stage: Stage, worn: Paint) -> Paint {", PORT_FILE, "void sc_turf_paint("},
    };
    swift_literal_parity(pairs, (int)(sizeof pairs / sizeof pairs[0]));
    const literal_pair more[] = {
        {SESSION_FILE, "    private func assistInput() -> FingerInput {", "Engine/presentation/src/session.c", "static sc_finger_input assist_input("},
        {"Sources/StadiumKit/Model/ViewProfile.swift", "    func apply(_ p: StadiumParameters) -> StadiumParameters {", "Engine/presentation/src/view.c",
         "void sc_view_profile_apply("},
        {"Sources/StadiumKit/Model/ViewProfile.swift", "    static func housingCorners(parameters p: StadiumParameters)", "Engine/presentation/src/view.c",
         "void sc_view_housing_corners("},
        {"Sources/StadiumKit/Model/ViewProfile.swift", "    static func wheelCentres(_ s: StadiumSnapshot)", "Engine/presentation/src/view.c",
         "int sc_view_wheel_centres("},
    };
    swift_literal_parity(more, (int)(sizeof more / sizeof more[0]));
    // The constants, as the Swift states them.
    const swift_value values[] = {
        {WEAR_FILE, "    static let cell = %g", {SC_TURF_CELL}},
        {WEAR_FILE, "    static let tile = %d", {SC_TURF_TILE}},
        {WEAR_FILE, "    static let sampleSpacing = %g", {SC_TURF_SAMPLE_SPACING}},
        {WEAR_FILE, "    static let footprint = %g", {SC_TURF_FOOTPRINT}},
        {WEAR_FILE, "    static let perStamp: UInt8 = %d", {SC_TURF_PER_STAMP}},
        {WEAR_FILE, "    static let relocation = %g", {SC_TURF_RELOCATION}},
        {WEAR_FILE, "    static let railHalfWidth = %g", {SC_GROUND_RAIL_HALF_WIDTH}},
        {WEAR_FILE, "    static let fieldEdge = %g.0", {SC_GROUND_FIELD_EDGE}},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static let mound = (x: %g.0, y: 0.25, z: %g)", {0, 18.44}},
    };
    swift_check_values(values, (int)(sizeof values / sizeof values[0]));
    CHECK(swift_occurrences(WEAR_FILE, "    static let maximumCells = 60_000") == 1 && SC_TURF_MAXIMUM_CELLS == 60000, "TurfWear.maximumCells");
    CHECK(swift_occurrences(WEAR_FILE, "        let role = SkinRole.effectWear.rawValue") == 1 &&
              swift_occurrences("Sources/StadiumKit/Skin/SkinRole.swift", "effectWear = \"effect.wear\"") == 1,
          "the initial wear's variation role is effect.wear");
    CHECK(swift_occurrences("Sources/StadiumKit/Model/ViewProfile.swift", "    static let usableTop: Float = 47 + 45") == 1 && SC_VIEW_USABLE_TOP == 92.0f,
          "ViewProfile.usableTop");
    CHECK(swift_occurrences(SESSION_FILE, "whaleyAssist = WhaleyAssist(hand: StadiumScript.WhaleyHand(.once), until: game.tick + 600)") == 1,
          "the lift's script and its ten seconds");
    // Pin the Swift reference copy independently of the shorter raylib captions in check_captions.
    for (int i = 0; i < SC_ACTIONS; i++) {
        char text[160];
        snprintf(text, sizeof text, "action(\"%s\")", sc_access_action_names[i]);
        CHECK(swift_occurrences(OVERLAYS_FILE, text) == 1, "the action %s", text);
    }
    static const char *const words[] = {
        "accessibilityLabel = \"The interlude: the ride waits while a fan looks at the game's stats on his phone; its Done goes back to the ride\"",
        "words = \"Thought bubble spinning. Wait for the final symbol\"",
        "? \"Hot dog. Fire a hot dog at this fan\"",
        ": \"\\(shown.symbol.label). Hold fire\"",
        "let jumbotron = whaley ? \". Whaley on the Jumbotron\" : \"\"",
        "accessibilityLabel = \"The Bullpen Cart round the ring\\(jumbotron). Fan \\(shown.figure)\\(shown.garden ? \" in the garden section\" : \"\"). \\(words)\"",
        "accessibilityLabel = \"The Bullpen Cart round the ring. Whaley on the Jumbotron\"",
        "accessibilityLabel = \"The Bullpen Cart round the ring\"",
        "words = result.headline.lowercased()",
    };
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        CHECK(swift_occurrences(OVERLAYS_FILE, words[i]) == 1, "Overlays.swift reads %s", words[i]);
    }
    static const char *const titles[] = {"case .off: \"Normal\"", "case .cannon: \"Hot dog cannon\"", "case .whaley: \"Whaley 2D\"", "case .pitcher: \"Balk\"",
                                         "case .interlude: \"Interlude\""};
    for (int i = 0; i < 5; i++) {
        CHECK(swift_occurrences("Sources/StadiumKit/Model/RideRig.swift", titles[i]) == 1 && strstr(titles[i], sc_ride_debug_title(i)), "RideRig.debugTitle: %s",
              titles[i]);
    }
}
