// Field's background fans. The seating plan has already removed stairs, wheelchair bays and landings.
// Use the remaining companion budget without changing the cast used for targeting and board portraits.

#include "internal.h"

int fe_stand_pairs(const fc_chair *chairs, int count, int64_t seed, int *starts, int capacity) {
    if (capacity <= 0) {
        return 0;
    }
    // Count eligible runs first so the front row doesn't take all the spare places.
    int remaining = 0, pairs = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < count && pairs < capacity;) {
            if (chairs[i].occupied) {
                i++;
                continue;
            }
            int first = i++;
            while (i < count && !chairs[i].occupied && chairs[i].row == chairs[first].row &&
                   chairs[i].arc - chairs[i - 1].arc <= 1.5f * SC_VENUE_SEAT_PITCH) {
                i++;
            }
            // Keep an empty chair on either side of the pair, even beside an aisle.
            int length = i - first;
            if (length < 4) {
                continue;
            }
            if (!pass) {
                remaining++;
                continue;
            }
            if (sc_variation_pick(remaining, seed, "field.stands", first, "run") < capacity - pairs) {
                starts[pairs++] = first + 1 + sc_variation_pick(length - 3, seed, "field.stands", first, "seat");
            }
            remaining--;
        }
    }
    return pairs;
}

int fe_applause(int64_t beat_phase, int group, int position, bool reduced_motion) {
    if (reduced_motion) {
        return 0;
    }
    // Two claps, then back to the lap. Each neighbour starts on a different beat with a short
    // delay. Use the snapshot clock so a paused or replayed game holds the same pose.
    int offset = sc_variation_pick(8, position, "field.stands", group, "beat");
    int delay = sc_variation_pick(4, group, "field.stands", position, "delay");
    int phase = ((int)(beat_phase & (8 * SC_ONE - 1)) + (8 - offset) * SC_ONE - delay * (SC_ONE / 16)) % (8 * SC_ONE);
    int step = phase * 24 / SC_ONE;
    if (step >= 36) {
        return 0;
    }
    if (step < 6 || step >= 30) {
        return step < 6 ? step : 36 - step;
    }
    int close = step % 12;
    return close < 6 ? 12 - close : close;
}
