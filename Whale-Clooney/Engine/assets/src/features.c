// Original Field hairlines, eyes, frames and hand details, in the existing figure's local axes.
// Distances are in head heights. One silhouette follows the head through every nod and expression.
#include "stadium/features.h"

#include <math.h>
#include <string.h>

#include "stadium/hands.h"
#include "stadium/shirt.h"

/// atan2f(), but the same to the last bit whichever C library there is: glibc rounds its own correctly from 2.41 on only.
static float arctan(float y, float x) {
    return (float)atan2(y, x);
}

/// A rounded mass, or a short section of a frame. Turn around the vertical first, then slope
/// along that tangent. The resulting basis remains orthogonal when the head is tilted.
static fc_part detail(const fc_part *base, float h, const char *name, int slot, float x, float y, float z,
                      float rx, float ry, float rz, float yaw, float tilt) {
    fc_part f = {0};
    memcpy(f.name, name, strlen(name) + 1);
    f.slot = slot;
    f.radii[0] = h * rx;
    f.radii[1] = h * ry;
    f.radii[2] = h * rz;
    float c = cosf(yaw), s = sinf(yaw), a = cosf(tilt), b = sinf(tilt);
    for (int k = 0; k < 3; k++) {
        float u = base->ax[k], v = base->ay[k], w = base->az[k];
        f.centre[k] = base->centre[k] + h * (u * x + v * y + w * z);
        float tangent = c * u + s * w;
        f.ax[k] = a * tangent + b * v;
        f.ay[k] = -b * tangent + a * v;
        f.az[k] = c * w - s * u;
    }
    return f;
}

/// An open frame with rounded corners. At extreme diagonal gazes the corners leave more room
/// than an ellipse with the same width and height. The original bar sits 0.085 heads above the eye.
static int rim(const fc_part *bar, float h, fc_part *out) {
    _Static_assert(SC_FEATURE_PARTS >= 16, "each quarter rim uses four sections");
    static const float quarter[] = {0, 0.5271f, 0.7937f, 0.9486f, 1};
    float x = 0, y = 0.148f;
    for (int i = 1; i <= 16; i++) {
        int j = i % 8;
        float u = (i < 8 ? 1 : -1) * 0.132f * quarter[j <= 4 ? j : 8 - j];
        float v = (i < 4 || i >= 12 ? 1 : -1) * 0.148f * quarter[j <= 4 ? 4 - j : j - 4];
        float dx = u - x, dy = v - y;
        fc_part f = detail(bar, h, "rim~", bar->slot, (x + u) / 2, (y + v) / 2 - 0.085f, -0.008f,
                           0.5f * sqrtf(dx * dx + dy * dy) + 0.003f, 0.011f, 0.010f, 0, arctan(dy, dx));
        f.shape = 1;
        out[i - 1] = f;
        x = u;
        y = v;
    }
    return 16;
}

typedef struct cap_point {
    float x, y, z;
} cap_point;

/// Sample the crown from its button toward the brim. Zero longitude faces forward (-Z).
static cap_point crown(const fc_part *cap, float angle, float longitude) {
    return (cap_point){cap->radii[0] * sinf(angle) * sinf(longitude), cap->radii[1] * cosf(angle),
                       -cap->radii[2] * sinf(angle) * cosf(longitude)};
}

/// Short overlapping lengths of piping, measured in the cap's own frame.
static fc_part piping(const fc_part *cap, cap_point a, cap_point b, float radius) {
    float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, run = hypotf(dx, dz);
    fc_part f = detail(cap, 1, "piping~", FC_PAINT_SHIRT, (a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2,
                       (hypotf(run, dy) + radius) / 2, radius, radius, arctan(dz, dx), arctan(dy, run));
    f.shape = 1;
    return f;
}

/// Frame the front panel between two seams and sew a diamond into it. Players have
/// their own club marks. At crowd distance just the contrasting bill remains.
static int fan_cap(const fc_part *cap, float h, fc_part *out) {
    enum { STEPS = 5 };
    _Static_assert(SC_FEATURE_PARTS >= 2 + 2 * (STEPS + 2), "crown, button, seams and diamond");
    int n = 1;
    out[n++] = detail(cap, h, "button~", FC_PAINT_SHIRT, 0, cap->radii[1] / h, 0, 0.054f, 0.032f, 0.054f, 0, 0);
    const float quarter = 1.5707963f;
    for (int side = -1; side <= 1; side += 2) {
        cap_point last = crown(cap, 0, 0);
        // Continue just past the equator to meet the band.
        for (int i = 1; i <= STEPS; i++) {
            cap_point next = crown(cap, 1.10f * quarter * i / STEPS, side * 0.4f * quarter);
            out[n++] = piping(cap, last, next, 0.011f * h);
            last = next;
        }
        cap_point corner = crown(cap, 0.75f * quarter, side * 0.18f * quarter);
        out[n++] = piping(cap, crown(cap, 0.55f * quarter, 0), corner, 0.019f * h);
        out[n++] = piping(cap, corner, crown(cap, 0.95f * quarter, 0), 0.019f * h);
    }
    return n;
}

static int head_details(const sc_person *p, const fc_part *head, bool coarse, fc_part *out) {
    float h = p->build.head, w = p->build.width, d = p->build.depth;
    int hair = p->look.hair, accessory = p->look.accessory, n = 0;
    bool cap = accessory == FC_ACCESSORY_CAP, hat = accessory == FC_ACCESSORY_SUNHAT;
    if (accessory == FC_ACCESSORY_GLASSES) {
        float y = p->face.eyeHeight / 2 + 0.035f, z = -d / 2 - 0.028f;
        float edge = p->face.eyeSpacing * w / 2 + 0.13f;
        out[n++] = detail(head, h, "bridge~", FC_PAINT_ACCENT, 0, y, z, 0.020f, 0.013f, 0.012f, 0, 0);
        for (int side = -1; side <= 1; side += 2) {
            float x = w / 2 + 0.014f;
            float dx = x - edge, dz = -z - 0.22f;
            out[n++] = detail(head, h, "temple~", FC_PAINT_ACCENT, side * (edge + x) / 2, y, z + dz / 2,
                              0.5f * sqrtf(dx * dx + dz * dz) + 0.005f, 0.012f, 0.010f, side * arctan(dz, dx), 0);
            out[n++] = detail(head, h, "temple~", FC_PAINT_ACCENT, side * x, y - 0.012f, -0.10f,
                              0.133f, 0.012f, 0.010f, 1.5707963f, -0.105f);
        }
    } else if (!coarse && !cap && !hat && accessory != FC_ACCESSORY_HEADBAND) {
        // Stationary brows follow the forehead, clear of the pupil at the highest gaze.
        float x = p->face.eyeSpacing * w / 2, y = p->face.eyeHeight / 2 + 0.161f;
        float z = -d / 2 * sqrtf(1 - 4 * (x * x / (w * w) + y * y)) - 0.007f;
        for (int side = -1; side <= 1; side += 2) {
            out[n++] = detail(head, h, "brow~", FC_PAINT_HAIR, side * x, y, z, 0.084f, 0.016f, 0.012f,
                              side * 0.41f, -side * 0.09f);
        }
    }

    // Overlapping locks break the straight edge of the crown. Keep the hairline low at the
    // temples, high over the eyes and under the hat. Broad masses survive at crowd distance.
    if (hair == FC_HAIR_BALD) {
        for (int side = -1; side <= 1; side += 2) {
            out[n++] = detail(head, h, "tuft~", FC_PAINT_HAIR, side * w * 0.465f, 0.075f, 0.090f,
                              0.193f, 0.110f, 0.065f, side * 1.40f, -side * 0.38f);
        }
    } else if (hair == FC_HAIR_LONG) {
        for (int side = -1; side <= 1; side += 2) {
            out[n++] = detail(head, h, "tress~", FC_PAINT_HAIR, side * 0.345f, -0.182f, 0.157f,
                              0.115f, 0.43f, 0.178f, side * 0.3f, side * 0.14f);
        }
    }
    if (cap || hat || accessory == FC_ACCESSORY_HEADBAND || hair == FC_HAIR_BALD) {
        return n;
    }
    if (hair == FC_HAIR_CURLY) {
        // A high, side-swept wave on one spectator and a pair of low curls on the other.
        if (!strcmp(p->variant, "f-teen-curl")) {
            out[n++] = detail(head, h, "curl~", FC_PAINT_HAIR, -0.152f, 0.407f, -0.246f, 0.210f, 0.146f, 0.155f, -0.41f, 0.37f);
            out[n++] = detail(head, h, "curl~", FC_PAINT_HAIR, 0.096f, 0.458f, -0.218f, 0.211f, 0.155f, 0.188f, 0.25f, -0.25f);
        } else {
            out[n++] = detail(head, h, "curl~", FC_PAINT_HAIR, -0.095f, 0.399f, -0.270f, 0.175f, 0.152f, 0.171f, -0.3f, -0.2f);
            out[n++] = detail(head, h, "curl~", FC_PAINT_HAIR, 0.157f, 0.410f, -0.240f, 0.161f, 0.145f, 0.170f, 0.46f, 0.22f);
        }
        for (int side = -1; side <= 1; side += 2) {
            out[n++] = detail(head, h, "curl~", FC_PAINT_HAIR, side * 0.325f, 0.289f, -0.164f,
                              0.172f, 0.138f, 0.139f, side * 0.96f, -side * 0.58f);
        }
    } else if (hair == FC_HAIR_CROP) {
        out[n++] = detail(head, h, "fringe~", FC_PAINT_HAIR, -0.062f, 0.395f, -0.260f, 0.225f, 0.089f, 0.121f, -0.24f, 0.12f);
    } else {
        float side = hair == FC_HAIR_BUN ? -1 : 1;
        out[n++] = detail(head, h, "fringe~", FC_PAINT_HAIR, side * 0.098f, 0.378f, -0.260f,
                          0.276f, 0.103f, 0.147f, side * 0.35f, -side * 0.37f);
        out[n++] = detail(head, h, "fringe~", FC_PAINT_HAIR, -side * 0.242f, 0.339f, -0.209f,
                          0.19f, 0.105f, 0.143f, -side * 0.78f, side * 0.58f);
    }
    return n;
}

int sc_field_features(const sc_person *p, const fc_part *part, bool coarse, fc_part out[SC_FEATURE_PARTS]) {
    if (coarse && fc_figure_fine_part(part->name) && strcmp(part->name, "cap-band")) {
        return 0;
    }
    if (!coarse || strcmp(part->name, "fingers") != 0) {
        int count = sc_hand_parts(part, out);
        if (count) {
            return count;
        }
    }
    float h = p->build.head;
    *out = *part;
    if (!strcmp(part->name, "head")) {
        return 1 + head_details(p, part, coarse, out + 1);
    }
    if (!strcmp(part->name, "glasses")) {
        return rim(part, h, out);
    }
    if (!strcmp(part->name, "nose")) {
        out->radii[0] *= 1.10f;
        out->radii[1] *= 0.74f;
    } else if (!strcmp(part->name, "hair") && p->look.hair == FC_HAIR_BALD) {
        *out = detail(part, h, "hair", part->slot, 0, 0.055f, -0.020f,
                      p->build.width / 2 + 0.024f, 0.165f, p->build.depth * 0.35f, 0, 0);
    } else if (!strcmp(part->name, "cap") && !p->standing && !coarse) {
        return fan_cap(part, h, out);
    } else if (!strcmp(part->name, "cap-band")) {
        // Join the crown and bill along the forehead. Keep the cap device on its old surface.
        *out = detail(part, h, "cap-band", part->slot, 0, 0.044f, -0.015f,
                      p->build.width / 2 + 0.051f, 0.041f, p->build.depth / 2 + 0.060f, 0, 0);
    } else if (!strcmp(part->name, "hat")) {
        out[1] = detail(part, h, "hat-ribbon~", FC_PAINT_SHIRT, 0, -0.076f, 0,
                        p->build.width / 2 + 0.045f, 0.031f, p->build.depth / 2 + 0.045f, 0, 0);
        return 2;
    } else if (!strcmp(part->name, "cap-brim")) {
        out->shape = 0;
        if (!p->standing) {
            out->slot = FC_PAINT_SHIRT;
        }
        out->radii[0] = 0.415f * p->build.width * h;
        out->radii[2] = 0.218f * h;
        for (int k = 0; k < 3; k++) {
            out->centre[k] -= 0.013f * h * part->ay[k];
        }
    } else if (p->look.accessory == FC_ACCESSORY_CAP || p->look.accessory == FC_ACCESSORY_SUNHAT) {
        // A fitted crown, with the hair kept inside it even for curls.
        if (!strcmp(part->name, "hair-top")) {
            return 0;
        }
        if (!strcmp(part->name, "hair")) {
            out->radii[0] = (0.5f * p->build.width + 0.018f) * h;
            out->radii[1] = 0.325f * h;
            for (int k = 0; k < 3; k++) {
                out->centre[k] -= 0.054f * h * part->ay[k];
            }
        }
    }
    sc_fit_clothing(out, p->look.sleeves);
    return 1;
}
