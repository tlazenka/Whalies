// Field's cut pile and raked base paths. Work in stadium metres until the last step, then negate Z for the scene.

#include "stadium/daylight.h"
#include "stadium/diamond.h"
#include "stadium/variation.h"

#include <math.h>

static const float up[3] = {0, 1, 0};
static const float turn = 6.28318530718f;

// Stable positions baked into the surface, independent of a game's seed and the presenter's live wear grid.
static float sample(int i, const char *channel) {
    return (float)sc_variation_unit(0, "field.grounds", i, channel);
}

// Unlit pigments derived from the recipe, adjusted for the light on the adjacent, upward-facing venue mesh.
static int tint(sc_art *a, const char *name, const double rgb[3], double r, double g, double b) {
    const double ink[3] = {fmin(1, r * rgb[0]), fmin(1, g * rgb[1]), fmin(1, b * rgb[2])};
    return sc_art_unlit(a, name, ink, false);
}

// Cross-cuts in the driving strip and a darker close cut outside both painted edges. Keep the venue's
// staggered panel joints (.006) and the first wheel impressions (.0135) above these broad shapes.
static void band(sc_art *a, int paint, float cz, float inner, float outer, float start, float end) {
    float x0 = sinf(start), z0 = cosf(start), x1 = sinf(end), z1 = cosf(end);
    // The inner edge passes the clay behind home plate. Leave the entire warm border visible.
    if (fabsf(inner * x0) + fabsf(cz + inner * z0 - SC_DIAMOND_Z) < 21.84f ||
        fabsf(inner * x1) + fabsf(cz + inner * z1 - SC_DIAMOND_Z) < 21.84f) {
        return;
    }
    const float q[][3] = {
        {inner * x0, 0.005f, -cz - inner * z0}, {outer * x0, 0.005f, -cz - outer * z0},
        {outer * x1, 0.005f, -cz - outer * z1}, {inner * x1, 0.005f, -cz - inner * z1},
    };
    sc_art_quad(a, paint, q, up);
}

// A broad root and a narrow tip. Length and width are full dimensions in the direction (dx,dz) and across it.
static void stroke(sc_art *a, int paint, float x, float z, float y, float dx, float dz, float length, float width) {
    float u = dx * length * 0.5f, v = dz * length * 0.5f;
    float p = dz * width * 0.5f, q = -dx * width * 0.5f;
    const float points[][3] = {
        {x - u - p, y, -(z - v - q)}, {x - u + p, y, -(z - v + q)},
        {x + u + p * 0.34f, y, -(z + v + q * 0.34f)}, {x + u - p * 0.34f, y, -(z + v - q * 0.34f)},
    };
    sc_art_quad(a, paint, points, up);
}

static void turf(sc_art *a, const sc_package *pkg, sc_roles *roles, const fc_params *venue) {
    double pile[3], turned[3], joint[3];
    sc_recipe_colour(pkg, "surface.turf", "pile", (double[]){0.302, 0.573, 0.416}, pile, roles);
    sc_recipe_colour(pkg, "surface.turf", "pileTurned", (double[]){0.337, 0.6, 0.439}, turned, roles);
    sc_recipe_colour(pkg, "surface.turf", "pileJoint", (double[]){0.275, 0.529, 0.373}, joint, roles);
    int cut = tint(a, "turf.cut", pile, 0.85, 0.83, 0.82);
    int shoulder = tint(a, "turf.shoulder", joint, 0.79, 0.84, 0.87);
    int blade = tint(a, "turf.blade", turned, 1.11, 0.96, 0.87);
    int fold = tint(a, "turf.fold", joint, 0.84, 0.82, 0.86);

    float cz = (float)fc_params_get(venue, "field.cz", 45);
    float radius = (float)fc_params_get(venue, "route.radius", 50);
    float half = (float)fc_params_get(venue, "route.half", 5);
    float inside = radius - half, outside = radius + half;
    for (int i = 0; i < 320; i++) {
        float start = turn * i / 320, end = turn * (i + 1) / 320;
        band(a, shoulder, cz, inside - 0.84f, inside - 0.10f, start, end);
        band(a, shoulder, cz, outside + 0.10f, outside + 0.84f, start, end);
        if (i % 10 >= 3 && i % 10 <= 6) {
            band(a, cut, cz, inside + 0.12f, outside - 0.12f, start, end);
        }
    }

    // Paired highlights and folds, denser along the ride. Jitter within each strip so the tips never form a line.
    for (int i = 0; i < 1760; i++) {
        float angle = turn * (i / 10 + sample(i, "along")) / 176;
        float r = radius + (i % 10 + sample(i, "across") - 5) * 1.76f;
        float x = r * sinf(angle), z = cz + r * cosf(angle);
        if (fabsf(fabsf(r - radius) - half) < 0.41f || fabsf(x) + fabsf(z - SC_DIAMOND_Z) < 22.33f ||
            (z > -0.35f && fabsf(fabsf(x) - z) < 0.58f)) {
            continue;
        }
        float lean = sample(i, "lean") - 0.5f;
        float dx = sinf(lean), dz = cosf(lean);
        float length = 0.15f + 0.16f * sample(i, "length"), width = length * 0.25f;
        float cluster = sample(i, "cluster");
        stroke(a, cluster < 0.26f ? fold : blade, x, z, 0.010f, dx, dz, length, width);
        if (cluster > 0.37f) {
            stroke(a, fold, x - dz * width * 1.55f, z + dx * width * 1.55f, 0.010f, sinf(lean - 0.32f), cosf(lean - 0.32f),
                   length * 0.72f, width * 0.85f);
        }
        if (cluster > 0.80f) {
            stroke(a, blade, x + dz * width * 1.32f, z - dx * width * 1.32f, 0.010f, sinf(lean + 0.38f), cosf(lean + 0.38f),
                   length * 0.56f, width * 0.78f);
        }
    }
}

// A narrow bed under the rake marks. Small faces keep the full base paths visible on software
// renderers that lose depth precision across the venue's two diamond-sized clay triangles.
static void base_path(sc_art *a, int paint, float sx, float sz, float inner, float outer, int rows, float y) {
    for (int row = 0; row < rows; row++) {
        float d0 = inner + (outer - inner) * row / rows, d1 = inner + (outer - inner) * (row + 1) / rows;
        for (int section = 0; section < 16; section++) {
            float u = section / 16.0f, v = (section + 1) / 16.0f;
            const float q[][3] = {
                {sx * d0 * (1 - u), y, -SC_DIAMOND_Z - sz * d0 * u}, {sx * d1 * (1 - u), y, -SC_DIAMOND_Z - sz * d1 * u},
                {sx * d1 * (1 - v), y, -SC_DIAMOND_Z - sz * d1 * v}, {sx * d0 * (1 - v), y, -SC_DIAMOND_Z - sz * d0 * v},
            };
            sc_art_quad(a, paint, q, up);
        }
    }
}

// Same width and endpoints as fc_venue.c. Short sections prevent the long chalk triangles
// from breaking up at a grazing angle. The chalk stays above wear and below the plate.
static void foul_lines(sc_art *a, int paint) {
    const float reach = SC_DIAMOND_FOUL_REACH, offset = SC_DIAMOND_FOUL_OFFSET;
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < 32; i++) {
            float lo = i * reach / 32, hi = (i + 1) * reach / 32;
            const float mark[][3] = {
                {side * (lo - offset), 0.031f, -lo - offset}, {side * (lo + offset), 0.031f, -lo + offset},
                {side * (hi + offset), 0.031f, -hi + offset}, {side * (hi - offset), 0.031f, -hi - offset},
            };
            sc_art_quad(a, paint, mark, up);
        }
    }
}

static void clay(sc_art *a, const sc_package *pkg, sc_roles *roles, const fc_params *venue) {
    double dirt[3], edge[3];
    sc_recipe_colour(pkg, "surface.dirt", "clay", (double[]){0.659, 0.365, 0.22}, dirt, roles);
    sc_recipe_colour(pkg, "surface.dirt", "clayEdge", (double[]){0.718, 0.42, 0.263}, edge, roles);
    // fe_diffuse on the horizontal clay, with Field's sun at (62,118,112) relative to the centre (0,0,45).
    double sun = 0.42 + 0.58 * 118 / sqrt(62 * 62 + 118 * 118 + 67 * 67);
    double line[3];
    sc_recipe_colour(pkg, "surface.line", "line", (double[]){0.957, 0.949, 0.918}, line, roles);
    int chalk = tint(a, "chalk", line, sun, sun, sun);
    foul_lines(a, chalk);
    sc_diamond_mark marks[SC_DIAMOND_MARKS];
    sc_diamond_marks((float)fc_params_get(venue, "field.moundZ", 18.44), (float)fc_params_get(venue, "field.moundY", 0.25), marks);
    for (int i = 0; i < SC_DIAMOND_MARKS; i++) {
        const sc_diamond_mark *mark = &marks[i];
        sc_art_quad(a, chalk, mark->corners, up);
    }

    int border = tint(a, "clay.edge", edge, sun, sun, sun);
    int bed = tint(a, "clay.bed", dirt, sun, sun, sun);
    int rake = tint(a, "clay.rake", edge, 0.88, 0.86, 0.85);
    int track = tint(a, "clay.track", dirt, 0.81, 0.82, 0.84);

    // Run the rake along each baseline. Distances in |x| + |z - 19.4| leave a gap at the chalk (19.4)
    // and clear the grass, warm border and both bags at the ends of a pass.
    static const float passes[] = {13.45f, 14.7f, 16.4f, 17.85f, 18.74f, 20.45f};
    for (int side = 0; side < 4; side++) {
        float sx = side & 1 ? -1 : 1, sz = side & 2 ? -1 : 1;
        base_path(a, border, sx, sz, SC_DIAMOND_CLAY, SC_DIAMOND_EDGE, 1, 0.009f);
        base_path(a, bed, sx, sz, SC_DIAMOND_GRASS, SC_DIAMOND_CLAY, 4, 0.011f);
        float dx = -sx * 0.70710678f, dz = sz * 0.70710678f;
        for (int k = 0; k < 24; k++) {
            int i = 24 * side + k;
            float d = passes[k / 4] + 0.32f * (sample(i, "pass") - 0.5f);
            float u = 0.15f + (k % 4 + sample(i, "drag")) * 0.175f;
            float x = sx * d * (1 - u), z = SC_DIAMOND_Z + sz * d * u;
            float len = 0.62f + 1.94f * sample(i, "reach");
            stroke(a, track, x, z, 0.012f, dx, dz, len, 0.074f);
            stroke(a, rake, x + sx * 0.09f, z + sz * 0.09f, 0.012f, dx, dz, len * 0.79f, 0.085f);
        }
        for (int k = 0; k < 96; k++) {
            int i = 96 * side + k;
            float d = 13.05f + 7.9f * sample(i, "grain");
            if (fabsf(d - SC_DIAMOND_Z) < 0.25f) {
                continue;
            }
            float u = 0.12f + 0.76f * sample(i, "grit");
            stroke(a, k & 1 ? track : rake, sx * d * (1 - u), SC_DIAMOND_Z + sz * d * u, 0.012f, dx, dz,
                   0.08f + 0.32f * sample(i, "chip"), 0.09f);
        }
    }
}

void sc_field_grounds(const sc_package *pkg, sc_art *a, sc_roles *roles) {
    fc_params *venue = sc_bake_venue_parameters(pkg);
    turf(a, pkg, roles, venue);
    clay(a, pkg, roles, venue);
    fc_params_destroy(venue);
}
