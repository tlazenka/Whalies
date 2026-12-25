// The shoulder line, side seams, collar and hem share vertices. A change of fabric is a change of
// paint on the same surface. The shape is independent of the camera, arm pose and team.
#include "stadium/shirt.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

bool sc_shirt_part(const char *name) {
    return !strcmp(name, "chest") || !strcmp(name, "belly") || !strcmp(name, "stripe") ||
           !strcmp(name, "side-band") || !strcmp(name, "collar");
}

void sc_fit_clothing(fc_part *part, int sleeves) {
    if (!strcmp(part->name, "shoulder")) {
        // Keep the rotating sleeve crown inside the shoulder line.
        for (int i = 0; i < 3; i++) {
            part->radii[i] *= 0.82f;
        }
    } else if (sleeves == FC_SLEEVES_SHORT && !strcmp(part->name, "upper-arm")) {
        // Widen the short sleeve at its opening. Hold the top fixed as it reaches the cuff.
        float extension = 0.22f * part->radii[1];
        for (int i = 0; i < 3; i++) {
            part->centre[i] += part->ay[i] * extension;
        }
        part->radii[1] += extension;
        part->radii[0] *= 1.06f;
        part->radii[2] *= 1.06f;
    } else if (!strcmp(part->name, "cuff")) {
        part->slot = FC_PAINT_ACCENT;
    } else if (!strcmp(part->name, "shin") && part->slot == FC_PAINT_LOWER) {
        // The trouser fabric overlaps the shoe and knee, even at the distant detail level.
        part->radii[1] *= 1.06f;
    }
}

sc_shirt sc_shirt_make(const fc_figure_build *build, bool coarse) {
    // Fractions of hip-to-neck height, half shoulder span and chest depth. Keep the contact
    // sections at 0.36 and 0.68. Round the hem into the pelvis and the shoulders up to the neck.
    static const struct { float at, span, depth; bool fine; } profile[] = {
        {0.000f, 0.60f, 0.385f, false}, {0.055f, 0.77f, 0.476f, true},
        {0.115f, 0.80f, 0.508f, false}, {0.222f, 0.79f, 0.536f, true},
        {0.360f, 0.80f, 0.560f, false}, {0.470f, 0.83f, 0.557f, false},
        {0.515f, 0.85f, 0.555f, true},  {0.570f, 0.88f, 0.553f, false},
        {0.680f, 0.93f, 0.550f, false}, {0.765f, 0.96f, 0.531f, false},
        {0.865f, 0.98f, 0.484f, true},  {0.915f, 0.96f, 0.408f, false},
        {0.950f, 0.81f, 0.340f, true},  {0.965f, 0.48f, 0.312f, false},
    };
    _Static_assert(sizeof profile / sizeof profile[0] + 1 <= SC_SHIRT_RINGS, "shirt ring capacity");
    sc_shirt shirt = {0};
    float length = build->head * build->torso;
    float span = build->head * build->width * build->shoulders * 0.5f;
    for (size_t i = 0; i < sizeof profile / sizeof profile[0]; i++) {
        if (!coarse || !profile[i].fine) {
            shirt.ring[shirt.count++] = (sc_shirt_ring){profile[i].at * length, profile[i].span * span,
                                                        profile[i].depth * build->chest * build->head, profile[i].at};
        }
    }
    shirt.ring[shirt.count++] = (sc_shirt_ring){length, 0.225f * build->head, 0.20f * build->head, 1};
    return shirt;
}

bool sc_shirt_accent(const sc_shirt *shirt, int pattern, int row, int slice) {
    float at = shirt->ring[row].at;
    if (row == shirt->count - 2) {
        return true; // Collar on every shirt.
    }
    if (pattern == FC_PATTERN_PANEL) {
        return at < 0.470f;
    }
    if (pattern == FC_PATTERN_STRIPE || pattern == FC_PATTERN_BAND) {
        // The home band stops at the back of each arm, leaving the number on plain fabric.
        if (pattern == FC_PATTERN_BAND && slice >= 5 && slice < 11) {
            return false;
        }
        // Only the fine profile includes the second, narrow stripe.
        return (at >= 0.570f && at < (pattern == FC_PATTERN_BAND ? 0.765f : 0.680f)) ||
               (at == 0.470f && shirt->ring[row + 1].at == 0.515f);
    }
    return pattern == FC_PATTERN_SIDES && at < 0.915f && (slice == 3 || slice == 4 || slice == 11 || slice == 12);
}

static void outward(float x, float y, float z, float n[3]) {
    float length = sqrtf(x * x + y * y + z * z);
    n[0] = x / length;
    n[1] = y / length;
    n[2] = z / length;
}

void sc_shirt_vertex(const sc_shirt *shirt, int row, int slice, float point[3], float normal[3]) {
    // One quarter turn, reflected exactly at the axes. Identical coordinates on both sides of a seam.
    static const float quarter[5] = {0, 0.38268343f, 0.70710678f, 0.92387953f, 1};
    int i = slice % 8;
    float x = (slice < 8 ? 1 : -1) * quarter[i <= 4 ? i : 8 - i];
    float z = (slice < 4 || slice >= 12 ? -1 : 1) * quarter[i <= 4 ? 4 - i : i - 4];
    const sc_shirt_ring *r = shirt->ring + row;
    point[0] = r->width * x;
    point[1] = r->y;
    point[2] = r->depth * z;
    if (normal) {
        const sc_shirt_ring *lo = row ? r - 1 : r;
        const sc_shirt_ring *hi = row + 1 < shirt->count ? r + 1 : r;
        float rise = (x * x * (hi->width - lo->width) / r->width + z * z * (hi->depth - lo->depth) / r->depth) / (hi->y - lo->y);
        outward(x / r->width, -rise, z / r->depth, normal);
    }
}

bool sc_shirt_surface(const sc_shirt *shirt, float x, float y, bool back, float *z, float normal[3]) {
    if (y < shirt->ring[0].y || y > shirt->ring[shirt->count - 1].y) {
        return false;
    }
    int row = 0;
    while (row + 2 < shirt->count && shirt->ring[row + 1].y < y) {
        row++;
    }
    const sc_shirt_ring *a = shirt->ring + row, *b = a + 1;
    float t = (y - a->y) / (b->y - a->y);
    float w = a->width + t * (b->width - a->width), d = a->depth + t * (b->depth - a->depth);
    if (fabsf(x) > w) {
        return false;
    }
    float u = x / w, v = (back ? 1 : -1) * sqrtf(fmaxf(0, 1 - u * u));
    *z = d * v;
    float rise = (u * u * (b->width - a->width) / w + v * v * (b->depth - a->depth) / d) / (b->y - a->y);
    outward(u / w, -rise, v / d, normal);
    return true;
}
