// Work in each part's own axes so the raised hand, the throwing hand and the lap pose share
// one rest mesh. The original volumes still determine phone, bat and collectible placement.
#include "stadium/hands.h"

#include <string.h>

int sc_hand_parts(const fc_part *original, fc_part out[SC_HAND_PARTS]) {
    if (original->shape != 0 || original->slot != FC_PAINT_SKIN) {
        return 0;
    }
    if (strcmp(original->name, "hand") == 0) {
        // Bring in the sides of the heel. Preserve the grip centre, wrist overlap and both
        // supporting faces of the palm, since either face can turn up toward a held item.
        out[0] = *original;
        out[0].radii[0] *= 0.91f;
        return 1;
    }
    if (strcmp(original->name, "thumb") == 0) {
        // Shorten the thumb on its own axis, keeping the thumb joint and its rounded pad.
        out[0] = *original;
        out[0].radii[1] *= 0.84f;
        return 1;
    }
    if (strcmp(original->name, "fingers") != 0) {
        return 0;
    }

    // Group the middle two fingers for a readable tip. Curl the two shorter outer fingers
    // inward by 12 degrees in the palm plane. All three pads fit inside the original finger
    // ellipsoid, so their knuckles cannot reach farther into a prop in any pose.
    out[0] = *original;
    out[0].radii[0] *= 0.38f;
    for (int i = 1; i <= 2; i++) {
        fc_part *pad = &out[i];
        *pad = *original;
        float side = i == 1 ? -1.0f : 1.0f;
        float c = 0.97814760f, s = side * 0.20791169f;
        for (int k = 0; k < 3; k++) {
            float x = original->ax[k], y = original->ay[k];
            pad->centre[k] += side * 0.58f * original->radii[0] * x + 0.04f * original->radii[1] * y;
            pad->ax[k] = c * x + s * y;
            pad->ay[k] = c * y - s * x;
        }
        pad->radii[0] *= 0.36f;
        pad->radii[1] *= 0.70f;
        pad->radii[2] *= 0.65f;
    }
    return SC_HAND_PARTS;
}
