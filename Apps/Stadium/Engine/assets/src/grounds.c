// Field's cut pile and raked base paths. Work in stadium metres until the last step, then negate Z for the scene.

#include "stadium/daylight.h"
#include "stadium/diamond.h"
#include "stadium/variation.h"

#include <math.h>

static const float up[3] = {0, 1, 0};
static const float turn = 6.28318530718f;
static const float mown_height = 0.002f; // Between the bowl floor and the driving strip at .004.
static const float mown_limit = 21.84f; // Leave a little clearance around SC_DIAMOND_EDGE.
enum { rim_sides = 96 };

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
    if (fabsf(inner * x0) + fabsf(cz + inner * z0 - SC_DIAMOND_Z) < mown_limit ||
        fabsf(inner * x1) + fabsf(cz + inner * z1 - SC_DIAMOND_Z) < mown_limit) {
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

// Only the last few swaths reach the wall. Clip these diamonds to the inscribed 96-sided rim.
static void rim_cell(sc_art *a, int paint, float cz, float limit, const float cell[4][3]) {
    typedef struct { float x, z; } point;
    // A convex polygon gains at most one corner per clipping plane.
    point corners[2][rim_sides + 4];
    int n = 4;
    for (int i = 0; i < n; i++) {
        corners[0][i] = (point){cell[i][0], cell[i][2]};
    }
    for (int k = 0; k < rim_sides && n >= 3; k++) {
        float angle = turn * (k + 0.5f) / rim_sides, nx = sinf(angle), nz = cosf(angle);
        point *in = corners[k % 2], *out = corners[(k + 1) % 2];
        int count = 0;
        for (int j = 0; j < n; j++) {
            point p = in[j], q = in[(j + 1) % n];
            float dp = nx * p.x + nz * (p.z + cz) - limit;
            float dq = nx * q.x + nz * (q.z + cz) - limit;
            if (dp <= 0) {
                out[count++] = p;
            }
            if ((dp < 0 && dq > 0) || (dp > 0 && dq < 0)) {
                float t = dp / (dp - dq);
                out[count++] = (point){p.x + t * (q.x - p.x), p.z + t * (q.z - p.z)};
            }
        }
        n = count;
    }
    point *v = corners[rim_sides % 2];
    for (int i = 2; i < n; i++) {
        const float tri[][3] = {
            {v[0].x, mown_height, v[0].z}, {v[i - 1].x, mown_height, v[i - 1].z}, {v[i].x, mown_height, v[i].z},
        };
        sc_art_triangle(a, paint, tri, up);
    }
}

// Mow in two directions parallel to the baselines. In the rotated grid the clay occupies
// exactly six rows by six columns, and the two passes reinforce each other on alternate squares.
static void mow(sc_art *a, const int cuts[3], float cz, float radius) {
    float half = mown_limit / 6, limit = radius * cosf(turn / (2 * rim_sides));
    int span = (int)ceilf((radius * sqrtf(2) + fabsf(cz - SC_DIAMOND_Z)) / (2 * half));
    for (int i = -span; i < span; i++) {
        for (int j = -span; j < span; j++) {
            bool diamond = i >= -3 && i < 3 && j >= -3 && j < 3;
            // A narrower cut within the base paths, above the venue's .014 m infield grass.
            if (diamond && (i < -2 || i >= 2 || j < -2 || j >= 2)) {
                continue;
            }
            float size = diamond ? SC_DIAMOND_GRASS / 4 : half;
            float height = diamond ? 0.016f : mown_height;
            float x = size * (i - j), z = SC_DIAMOND_Z + size * (i + j + 1);
            float r = hypotf(x, z - cz);
            if (r > radius + half) {
                continue;
            }
            int paint = cuts[((i + span) % 2) + ((j + span) % 2)];
            const float cell[][3] = {
                {x, height, -z + size}, {x + size, height, -z},
                {x, height, -z - size}, {x - size, height, -z},
            };
            if (r + half < limit) {
                sc_art_quad(a, paint, cell, up);
            } else {
                rim_cell(a, paint, cz, limit, cell);
            }
        }
    }
}

static void turf(sc_art *a, const sc_package *pkg, sc_roles *roles, const fc_params *venue) {
    double pile[3], turned[3], joint[3];
    sc_recipe_colour(pkg, "surface.turf", "pile", (double[]){0.302, 0.573, 0.416}, pile, roles);
    sc_recipe_colour(pkg, "surface.turf", "pileTurned", (double[]){0.337, 0.6, 0.439}, turned, roles);
    sc_recipe_colour(pkg, "surface.turf", "pileJoint", (double[]){0.275, 0.529, 0.373}, joint, roles);
    const int cuts[3] = {
        tint(a, "turf.mown.away", pile, 0.76, 0.87, 0.69),
        tint(a, "turf.mown.cross", pile, 0.94, 0.97, 0.80),
        tint(a, "turf.mown.toward", turned, 1.02, 1.01, 0.86),
    };
    int cut = tint(a, "turf.cut", pile, 0.84, 0.87, 0.74);
    int shoulder = tint(a, "turf.shoulder", joint, 0.73, 0.82, 0.77);
    int blade = tint(a, "turf.blade", turned, 1.25, 1.03, 0.84);
    int fold = tint(a, "turf.fold", joint, 0.74, 0.80, 0.79);

    float cz = (float)fc_params_get(venue, "field.cz", 45);
    mow(a, cuts, cz, (float)fc_params_get(venue, "field.edge", 66) - 0.06f);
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

// The rake stops short of the bags. Short, wider scuffs follow the runner's stride on either
// side of the baseline. Work in metres along and across the path so the middle stays clear.
static void scuffs(sc_art *a, int dust, int track, int side, float sx, float sz) {
    for (int end = 0; end < 2; end++) {
        float x = end ? 0 : sx * SC_DIAMOND_Z;
        float z = end ? SC_DIAMOND_Z * (1 + sz) : SC_DIAMOND_Z;
        float dx = (end ? sx : -sx) * 0.70710678f;
        float dz = (end ? -sz : sz) * 0.70710678f;
        for (int k = 0; k < 12; k++) {
            int i = (2 * side + end) * 12 + k;
            float along = 1.04f + (k / 4) * 0.67f + sample(i, "pace") * 0.15f;
            float across = (k % 4 - 1.5f) * 0.38f;
            float length = 0.31f + sample(i, "slide") * 0.46f;
            stroke(a, sample(i, "scuff") < 0.7f ? dust : track, x + dx * along + dz * across, z + dz * along - dx * across,
                   0.012f, dx, dz, length, 0.13f + sample(i, "sole") * 0.11f);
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

    int border = tint(a, "clay.edge", edge, 1.06, 1.10, 1.08);
    int bed = tint(a, "clay.bed", dirt, 1.02, 1.01, 0.97);
    int rake = tint(a, "clay.rake", edge, 1.03, 1.05, 1.03);
    int track = tint(a, "clay.track", dirt, 0.85, 0.85, 0.86);
    int dust = tint(a, "clay.dust", edge, 1.11, 1.22, 1.24);

    // Run the rake along each baseline. Distances in |x| + |z - 19.4| leave a gap at the chalk (19.4)
    // and clear the grass, warm border and both bags at the ends of a pass.
    static const float passes[] = {13.45f, 14.7f, 16.4f, 17.85f, 18.74f, 20.45f};
    for (int side = 0; side < 4; side++) {
        float sx = side & 1 ? -1 : 1, sz = side & 2 ? -1 : 1;
        base_path(a, border, sx, sz, SC_DIAMOND_CLAY, SC_DIAMOND_EDGE, 1, 0.009f);
        base_path(a, bed, sx, sz, SC_DIAMOND_GRASS, SC_DIAMOND_CLAY, 4, 0.011f);
        scuffs(a, dust, track, side, sx, sz);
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
