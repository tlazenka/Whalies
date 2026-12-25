// The wear's cells (milestone 2c): FieldGeometry.wear, which hands the library a tile of the wear grid.
//
// The wear is not parts. Each worn cell is an octagon whose corners and broken fringe come from the cell's own seed,
// and the grid changes as the wheels pass, so the runtime builds it as the app does, with fc_build_wear. What the
// app adds in Swift is how a grid cell becomes the library's cell: its stage by the accepted thresholds, the sides
// that border less worn turf, and a seed from its coordinates. That is ported here.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/art.h"
#include "stadium/places.h"
#include "stadium/wear.h"

int sc_wear_stage(uint8_t level) {
    if (level == 0) {
        return 0;
    }
    return level <= 80 ? 1 : level <= 180 ? 2 : 3;
}

uint32_t sc_wear_seed(int32_t x, int32_t z) {
    // UInt32(truncatingIfNeeded: Int(x) &* 73_856_093 ^ Int(z) &* 19_349_663), in wrapping 64-bit arithmetic.
    uint64_t a = (uint64_t)(int64_t)x * UINT64_C(73856093), b = (uint64_t)(int64_t)z * UINT64_C(19349663);
    return (uint32_t)(a ^ b);
}

/// Int32's wrapping addition, as WearCell's &+.
static int32_t wrap_add(int32_t a, int32_t b) { return (int32_t)(uint32_t)((uint32_t)a + (uint32_t)b); }

int sc_wear_cells(const sc_wear_level *cells, int count, sc_wear_lookup level, const void *grid, fc_wear_cell *out) {
    static const int32_t sides[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    // TurfWear.cell / 2 as a Float.
    const float half = (float)(SC_WEAR_CELL / 2);
    int n = 0;
    for (int i = 0; i < count; i++) {
        int stage = sc_wear_stage(cells[i].level);
        if (stage == 0) {
            continue;
        }
        uint8_t open = 0;
        for (int k = 0; k < 4; k++) {
            int32_t nx = wrap_add(cells[i].x, sides[k][0]), nz = wrap_add(cells[i].z, sides[k][1]);
            if (sc_wear_stage(level ? level(grid, nx, nz) : 0) < stage) {
                open |= (uint8_t)(1 << k);
            }
        }
        // TurfWear.centre in Double, then Float.
        fc_wear_cell c = {(float)(((double)cells[i].x + 0.5) * SC_WEAR_CELL), (float)(((double)cells[i].z + 0.5) * SC_WEAR_CELL), half,
                          (uint8_t)stage, open, sc_wear_seed(cells[i].x, cells[i].z)};
        out[n++] = c;
    }
    return n;
}

int sc_wear_tile_cells(const sc_turf_wear *grid, int32_t tile_x, int32_t tile_z, fc_wear_cell *out, int cap) {
    sc_turf_cell tile = {tile_x, tile_z};
    int n = sc_turf_levels(grid, &tile, NULL, 0);
    sc_turf_level *levels = malloc(sizeof(sc_turf_level) * (size_t)(n > 0 ? n : 1));
    sc_wear_level *cells = malloc(sizeof(sc_wear_level) * (size_t)(n > 0 ? n : 1));
    fc_wear_cell *all = malloc(sizeof(fc_wear_cell) * (size_t)(n > 0 ? n : 1));
    sc_turf_levels(grid, &tile, levels, n);
    for (int i = 0; i < n; i++) {
        cells[i] = (sc_wear_level){levels[i].x, levels[i].z, levels[i].level};
    }
    int count = sc_wear_cells(cells, n, sc_turf_lookup, grid, all);
    int written = count < cap ? count : cap;
    if (written > 0) {
        memcpy(out, all, sizeof(fc_wear_cell) * (size_t)written);
    }
    free(all), free(cells), free(levels);
    return written;
}

uint8_t sc_wear_list_level(const void *list, int32_t x, int32_t z) {
    const sc_wear_list *l = (const sc_wear_list *)list;
    for (int i = 0; i < l->count; i++) {
        if (l->cells[i].x == x && l->cells[i].z == z) {
            return l->cells[i].level;
        }
    }
    return 0;
}

int sc_wear_reference(sc_wear_level *out, int cap) {
    int n = 0;
    for (int ix = 0; ix < 24; ix++) {
        for (int iz = 0; iz < 8; iz++) {
            // Worn most along the middle two rows and toward the patch's middle.
            int across = abs(2 * iz - 7), along = abs(2 * ix - 23), level = 230 - 30 * across - 3 * along;
            if (n < cap) {
                out[n] = (sc_wear_level){ix - 12, iz - 4, (uint8_t)(level < 0 ? 0 : level)};
            }
            n++;
        }
    }
    return n;
}

void sc_wear_quads(const sc_wear_level *cells, int count, const double worn[3], bool worn_from_package, sc_art *out) {
    // TurfWear.paint: scuffs darken the turf, worn patches take the package's colour, the backing shows through last.
    static const double scuff[3] = {0.2, 0.42, 0.18}, backing[3] = {0.16, 0.15, 0.14};
    int batch[4] = {-1, -1, -1, -1};
    const float half = (float)(SC_WEAR_CELL / 2), up[3] = {0, 1, 0};
    // The batches go in stage order, whichever stage a tile meets first.
    batch[1] = sc_art_simple(out, "wear.scuff", scuff, false, false);
    batch[2] = sc_art_simple(out, "effect.wear.worn", worn, false, worn_from_package);
    batch[3] = sc_art_simple(out, "wear.backing", backing, false, false);
    for (int i = 0; i < count; i++) {
        int stage = sc_wear_stage(cells[i].level);
        if (stage == 0) {
            continue;
        }
        // TurfWear.centre in Double; SceneMapping.scene rounds to Float and negates z.
        double x = ((double)cells[i].x + 0.5) * SC_WEAR_CELL, z = ((double)cells[i].z + 0.5) * SC_WEAR_CELL;
        float mid[3] = {(float)x, (float)(0.021 + (double)cells[i].level * 0.00002), -(float)z};
        // Int32 arithmetic, wrapping: cell.x &* 73_856_093 ^ cell.z &* 19_349_663, its low three bits.
        int32_t mix = (int32_t)((uint32_t)cells[i].x * 73856093u) ^ (int32_t)((uint32_t)cells[i].z * 19349663u);
        float jitter = (float)((int64_t)mix & 7) * 0.006f;
        float r = half + jitter;
        float quad[4][3] = {{mid[0] + -r, mid[1] + 0, mid[2] + -r}, {mid[0] + r, mid[1] + 0, mid[2] + -r}, {mid[0] + r, mid[1] + 0, mid[2] + r},
                            {mid[0] + -r, mid[1] + 0, mid[2] + r}};
        sc_art_polygon(out, batch[stage], (const float (*)[3])quad, 4, up);
    }
}
