// The Shapes skin's art (milestone 2d) against the Swift it ports. No Swift runs on Linux, so each expectation here is
// the Swift's own number or formula, read a second time from VenueScene, StadiumScene, Trees, DeliveryArt, Portraits,
// FieldCast, SupportArt and Wear, and the Swift itself is pinned declaration by declaration:
//
//   primitives   RealityKit's box, and the cylinder, sphere, fan and lettering the builder draws for it: counts,
//                sizes, unit normals, faces wound outward
//   venue        every entity VenueEntities.rebuild makes for a package that does not construct its venue, counted,
//                and the ones that place the field (ground, tiles, diamond, mound, bases, plate, lines, route,
//                boundary, seating, wall, trees, sign) where and how large the app makes them
//   board, cart, props, supports, wear
//                the same for the board's housing and posts in the scene, the cart's parts, the nine props and the
//                collectible's lit head, the chair placed from its unit shapes against SupportArt.chair, and the
//                wear's quads
//   bake         the files: their profile, paints, provenance and frames, every triangle the builder's bit for bit,
//                the collectible's face and the twenty people (milestone 2e, shared with the Field bake's checks),
//                the same bytes twice, and the committed Assets/shapes
//   ports        the Swift those follow, pinned

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "baked_file.h"
#include "check.h"
#include "stadium/bake.h"
#include "stadium/glb.h"
#include "stadium/people.h"
#include "stadium/places.h"
#include "stadium/shapes.h"
#include "swift_source.h"

extern const char *stadium_root, *scratch_root;

/// Double.pi.
#define PI_D 3.141592653589793

/// Metres: float rounding of positions up to a few hundred metres from the origin, and of the app's Float arithmetic.
#define NEAR 1e-4

static sc_package *load_package(const char *name) {
    char dir[1024], error[256];
    snprintf(dir, sizeof dir, "%s/Sources/StadiumKit/Resources/Skins/%s", stadium_root, name);
    sc_package *p = sc_package_load(dir, error, sizeof error);
    CHECK(p != NULL, "the %s package loads: %s", name, error);
    return p;
}

// MARK: Reading the builder's batches

static const sc_art_batch *batch_named(const sc_art *a, const char *name) {
    for (int i = 0; i < a->count; i++) {
        if (strcmp(a->batch[i].material.name, name) == 0) {
            return &a->batch[i];
        }
    }
    return NULL;
}

/// The k-th box sc_art_box put in a batch from vertex `first` on: its centre, its own axes in the batch's frame, and
/// its size along them (sc_art_box writes a face per axis and sign, + first, four corners each).
typedef struct box_seen {
    double centre[3], axis[3][3], size[3];
} box_seen;

static box_seen box_at(const sc_art_batch *b, uint32_t first, int k) {
    box_seen out;
    memset(&out, 0, sizeof out);
    uint32_t base = first + 24 * (uint32_t)k;
    if (!b || base + 24 > b->vertex_count) {
        return out;
    }
    double face[6][3] = {{0}};
    for (int f = 0; f < 6; f++) {
        for (int v = 0; v < 4; v++) {
            for (int c = 0; c < 3; c++) {
                face[f][c] += b->positions[3 * (base + 4 * f + v) + c] / 4;
                out.centre[c] += b->positions[3 * (base + 4 * f + v) + c] / 24;
            }
        }
    }
    for (int a = 0; a < 3; a++) {
        double d[3] = {face[2 * a][0] - face[2 * a + 1][0], face[2 * a][1] - face[2 * a + 1][1], face[2 * a][2] - face[2 * a + 1][2]};
        out.size[a] = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        for (int c = 0; c < 3; c++) {
            out.axis[a][c] = out.size[a] > 0 ? d[c] / out.size[a] : 0;
        }
    }
    return out;
}

static double gap3(const double a[3], const double b[3]) {
    return fmax(fabs(a[0] - b[0]), fmax(fabs(a[1] - b[1]), fabs(a[2] - b[2])));
}

/// A box where the app puts it: centre, size, and its x and y axes (y up unless given), z their cross product. The
/// axes are compared as the vectors between opposite faces' centres, so a thin box far out keeps a fair tolerance.
static bool box_is(const box_seen *s, const double centre[3], const double size[3], const double x[3], const double y[3], double tolerance) {
    static const double up[3] = {0, 1, 0};
    y = y ? y : up;
    double z[3] = {x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0]};
    const double *axes[3] = {x, y, z};
    bool ok = gap3(s->centre, centre) < tolerance;
    for (int a = 0; a < 3; a++) {
        double got[3], want[3];
        for (int c = 0; c < 3; c++) {
            got[c] = s->axis[a][c] * s->size[a], want[c] = axes[a][c] * size[a];
        }
        ok = ok && gap3(got, want) < tolerance;
    }
    return ok;
}

/// Every triangle wound counterclockwise about its corners' normals, every normal a unit vector.
static bool outward(const sc_art_batch *b, uint32_t first_index, uint32_t index_count) {
    for (uint32_t i = first_index; i + 2 < first_index + index_count && i + 2 < b->index_count; i += 3) {
        const uint32_t *t = b->indices + i;
        const float *p0 = b->positions + 3 * t[0], *p1 = b->positions + 3 * t[1], *p2 = b->positions + 3 * t[2];
        double e1[3], e2[3], g[3], s = 0;
        for (int c = 0; c < 3; c++) {
            e1[c] = (double)p1[c] - p0[c], e2[c] = (double)p2[c] - p0[c];
        }
        g[0] = e1[1] * e2[2] - e1[2] * e2[1], g[1] = e1[2] * e2[0] - e1[0] * e2[2], g[2] = e1[0] * e2[1] - e1[1] * e2[0];
        for (int c = 0; c < 3; c++) {
            s += g[c] * ((double)b->normals[3 * t[0] + c] + b->normals[3 * t[1] + c] + b->normals[3 * t[2] + c]);
        }
        if (!(s > 0)) {
            return false;
        }
    }
    for (uint32_t v = 0; v < b->vertex_count; v++) {
        const float *n = b->normals + 3 * v;
        if (fabs(sqrt((double)n[0] * n[0] + (double)n[1] * n[1] + (double)n[2] * n[2]) - 1) > 1e-6) {
            return false;
        }
    }
    return true;
}

/// The centroid of a run of vertices, and the largest distance of any from an axis through it.
static void run_shape(const sc_art_batch *b, uint32_t first, uint32_t count, int axis, double centre[3], double *radius, double *half_length) {
    memset(centre, 0, sizeof(double) * 3);
    for (uint32_t v = first; v < first + count; v++) {
        for (int c = 0; c < 3; c++) {
            centre[c] += b->positions[3 * v + c] / count;
        }
    }
    *radius = 0, *half_length = 0;
    for (uint32_t v = first; v < first + count; v++) {
        double d2 = 0;
        for (int c = 0; c < 3; c++) {
            double d = b->positions[3 * v + c] - centre[c];
            d2 += c == axis ? 0 : d * d;
            *half_length = c == axis ? fmax(*half_length, fabs(d)) : *half_length;
        }
        *radius = fmax(*radius, sqrt(d2));
    }
}

static bool paint_is(const sc_art_batch *b, double r, double g, double bl, bool metallic, bool from_package) {
    return b && fabs(b->material.srgb[0] - r) < 1e-12 && fabs(b->material.srgb[1] - g) < 1e-12 && fabs(b->material.srgb[2] - bl) < 1e-12 &&
           b->material.metallic == metallic && !b->material.unlit && b->material.roughness == 0 && b->material.from_package == from_package;
}

static double heading_x(double turns, int c) {
    // SceneMapping.orientation(headingTurns:) turns -h turns about +y; its x axis is (cos 2πh, 0, sin 2πh).
    double a = -turns * 2 * PI_D;
    return c == 0 ? cos(a) : c == 1 ? 0 : -sin(a);
}

// MARK: Primitives

static void test_primitives(void) {
    sc_art a = {0};
    static const double grey[3] = {0.5, 0.5, 0.5};
    int m = sc_art_simple(&a, "grey", grey, false, false);
    CHECK(sc_art_simple(&a, "grey", grey, false, false) == m && sc_art_simple(&a, "grey", grey, true, false) != m &&
              sc_art_unlit(&a, "grey", grey, false) != m && a.count == 3,
          "a paint is one batch, metal and unlit ones their own");
    sc_affine at = sc_affine_identity();
    sc_art_box(&a, m, &at, 2, 3, 4);
    const sc_art_batch *b = &a.batch[m];
    box_seen s = box_at(b, 0, 0);
    static const double origin[3] = {0, 0, 0}, x[3] = {1, 0, 0}, size[3] = {2, 3, 4};
    CHECK(b->vertex_count == 24 && b->index_count == 36 && box_is(&s, origin, size, x, NULL, 1e-12) && outward(b, 0, 36),
          "generateBox(width:height:depth:): 24 vertices, 12 triangles, centred, faces outward");
    // A box laid out: turned, stretched along z. Normals stay unit and perpendicular to their faces.
    sc_affine turn = sc_affine_turn_y(0.7), stretch = sc_affine_scale(1, 1, 9.5), position = sc_affine_translation(10, 2, -30);
    sc_affine placed = sc_affine_compose(&position, &turn);
    placed = sc_affine_compose(&placed, &stretch);
    sc_art_box(&a, m, &placed, 0.2, 1, 1);
    s = box_at(b, 0, 1);
    double centre[3] = {10, 2, -30}, sized[3] = {0.2, 1, 9.5}, turned[3] = {cos(0.7), 0, -sin(0.7)};
    CHECK(box_is(&s, centre, sized, turned, NULL, 1e-5) && outward(b, 36, 36), "a laid box: turned, stretched, its faces still outward");
    sc_art_free(&a);

    m = sc_art_simple(&a, "grey", grey, false, false);
    sc_art_cylinder(&a, m, &at, 0.25, 2.7);
    b = &a.batch[m];
    double c[3], radius, half;
    run_shape(b, 0, b->vertex_count, 1, c, &radius, &half);
    CHECK(b->vertex_count == 2 * SC_ART_CYLINDER_SIDES + 2 * (SC_ART_CYLINDER_SIDES + 1) && b->index_count == 3 * 4 * SC_ART_CYLINDER_SIDES &&
              gap3(c, origin) < 1e-6 && fabs(radius - 2.7) < 1e-6 && fabs(half - 0.125) < 1e-7 && outward(b, 0, b->index_count),
          "generateCylinder(height:radius:): about +y, centred, capped, %d sides, faces outward", SC_ART_CYLINDER_SIDES);
    sc_art_free(&a);

    m = sc_art_simple(&a, "grey", grey, false, false);
    sc_art_sphere(&a, m, &at, 0.12);
    b = &a.batch[m];
    bool round = true;
    for (uint32_t v = 0; v < b->vertex_count; v++) {
        const float *p = b->positions + 3 * v, *n = b->normals + 3 * v;
        double r = sqrt((double)p[0] * p[0] + (double)p[1] * p[1] + (double)p[2] * p[2]);
        round = round && fabs(r - 0.12) < 1e-7 && fabs(p[0] / r - n[0]) < 1e-6 && fabs(p[1] / r - n[1]) < 1e-6 && fabs(p[2] / r - n[2]) < 1e-6;
    }
    int bands = SC_ART_SPHERE_BANDS, slices = SC_ART_SPHERE_SLICES;
    CHECK(b->vertex_count == (uint32_t)(2 + (bands - 1) * slices) && b->index_count == (uint32_t)(3 * 2 * slices * (bands - 1)) && round &&
              outward(b, 0, b->index_count),
          "generateSphere(radius:): %d by %d, every vertex on the sphere with its radial normal, faces outward", slices, bands);
    sc_art_free(&a);

    // MeshBuilder.append(polygon:normal:): a two-sided fan, the front counterclockwise about the normal.
    m = sc_art_simple(&a, "grey", grey, false, false);
    float quad[4][3] = {{-1, 0, -1}, {1, 0, -1}, {1, 0, 1}, {-1, 0, 1}}, up[3] = {0, 2, 0};
    sc_art_polygon(&a, m, (const float (*)[3])quad, 4, up);
    b = &a.batch[m];
    CHECK(b->vertex_count == 10 && b->index_count == 24 && outward(b, 0, 24) && b->normals[1] == 1 && b->normals[3 * 5 + 1] == -1,
          "a quad: its centre and corners twice, front and back, eight triangles wound to their sides");
    // A part: MeshBuilder's tessellation, as the people's.
    fc_part box;
    memset(&box, 0, sizeof box);
    box.shape = 1, box.centre[1] = 0.11f, box.radii[0] = 0.05f, box.radii[1] = 0.075f, box.radii[2] = 0.04f;
    box.ax[0] = box.ay[1] = box.az[2] = 1;
    sc_art_part(&a, m, &box, false);
    sc_person_batches want = {0};
    sc_person_tessellate(&box, 1, NULL, false, &want);
    CHECK(want.count == 1 && b->vertex_count == 10 + want.batch[0].vertex_count &&
              memcmp(b->positions + 30, want.batch[0].positions, 12 * want.batch[0].vertex_count) == 0,
          "a part is MeshBuilder's, bit for bit");
    sc_person_batches_free(&want);
    sc_art_free(&a);

    // Lettering: every character the shipped package writes, flat on its plane, capitals the height asked.
    static const char *const texts[] = {"SHAPE YARD", "SQUARES  \xC2\xB7  CIRCLES"};
    for (int t = 0; t < 2; t++) {
        bool covered = true;
        for (const unsigned char *p = (const unsigned char *)texts[t]; *p;) {
            uint32_t code = *p;
            if (code == 0xC2) {
                code = ((uint32_t)(p[0] & 0x1F) << 6) | (p[1] & 0x3F);
                p += 2;
            } else {
                p++;
            }
            covered = covered && (code == ' ' || sc_art_has_glyph(code));
        }
        CHECK(covered, "the alphabet draws every character of \"%s\"", texts[t]);
        m = sc_art_unlit(&a, "ink", grey, false);
        sc_art_lettering(&a, m, &at, texts[t], 1.12);
        b = &a.batch[m];
        double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9};
        for (uint32_t v = 0; v < b->vertex_count; v++) {
            for (int k = 0; k < 3; k++) {
                lo[k] = fmin(lo[k], b->positions[3 * v + k]), hi[k] = fmax(hi[k], b->positions[3 * v + k]);
            }
        }
        double width = sc_art_lettering_width(texts[t], 1.12);
        CHECK(b->vertex_count > 0 && fabs(lo[0]) < 1e-6 && fabs(hi[0] - width) < 1e-5 && fabs(lo[1]) < 1e-6 && fabs(hi[1] - 1.12) < 1e-5 &&
                  lo[2] == 0 && hi[2] == 0 && outward(b, 0, b->index_count) && b->normals[2] == 1,
              "\"%s\": from the origin to its width (%.3f m) along x, capitals 1.12 m, flat, facing +z", texts[t], width);
        sc_art_free(&a);
    }
    CHECK(!sc_art_has_glyph('7') && sc_art_has_glyph('q'), "digits have no glyph; small letters draw as capitals");
}

// MARK: The venue

typedef struct venue_counts {
    int tiles, route, garden_seats;
} venue_counts;

static void test_venue(void) {
    sc_package *pkg = load_package("shapes");
    if (!pkg) {
        return;
    }
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    sc_kart_parameters kart;
    sc_stadium_kart(&p, &kart);
    sc_art a = {0};
    sc_roles roles = {0};
    sc_shapes_venue(pkg, &p, &kart, &a, &roles);
    const sc_stands *st = &p.stands;
    sc_ground fc = sc_field_centre();
    double cx = sc_fixed_to_double(fc.x), cz = sc_fixed_to_double(fc.z), half = sc_fixed_to_double(kart.road_half);
    int S = st->seats, R = st->row_count, G = 0, T = 0;
    for (int k = 0; k < S; k++) {
        G += sc_garden_contains(&p.ride.garden, k, S);
    }
    for (int i = 0; i < kart.track_count; i++) {
        sc_ground u = kart.track_points[i], w = kart.track_points[(i + 1) % kart.track_count];
        double dx = sc_fixed_to_double(w.x) - sc_fixed_to_double(u.x), dz = sc_fixed_to_double(w.z) - sc_fixed_to_double(u.z);
        T += sqrt(dx * dx + dz * dz) > 0.001;
    }
    CHECK(T == kart.track_count && T > 10 && R >= 3 && G > 0 && G < S, "the shipped layout: %d route points, %d rows of %d seats, %d in the garden",
          T, R, S, G);

    // VenueEntities.rebuild's entities, by paint: the Shapes package's colours where it gives them, the app's else.
    static const struct {
        const char *name;
        int boxes, cylinders, spheres;
        double srgb[3];
        bool package;
    } want[] = {
        {"surface.turf.grass", 1, 0, 0, {0.26, 0.58, 0.3}, true},
        {"surface.turf.grass.lit", 113, 0, 0, {0.26 * 1.08, 0.58 * 1.08, 0.3 * 1.08}, true},
        {"surface.dirt.dirt", 1, 1, 0, {0.72, 0.5, 0.32}, true},
        {"surface.base.base", 3, 0, 0, {0.96, 0.96, 0.98}, true},
        {"surface.base.plate", 1, 0, 0, {0.96, 0.96, 0.98}, true},
        {"surface.boundary.wall", 96, 0, 0, {0.08, 0.1, 0.22}, true},
        {"venue.garden.seat", -1, 0, 0, {0.58, 0.82, 0.22}, true},
        {"venue.shell.wall", -2, 0, 0, {0.36, 0.4, 0.48}, true},
        {"tree.bark", 0, 7, 0, {0.36, 0.24, 0.14}, false},
        {"tree.leaves.0", 0, 0, 12, {0.13, 0.4, 0.17}, false},
        {"tree.leaves.1", 0, 0, 8, {0.18, 0.5, 0.22}, false},
        {"tree.leaves.2", 0, 0, 8, {0.24, 0.58, 0.27}, false},
        {"venue.identity.banner", 1, 0, 0, {0.46, 0.3, 0.86}, true},
    };
    int cylinder = 2 * SC_ART_CYLINDER_SIDES + 2 * (SC_ART_CYLINDER_SIDES + 1), sphere = 2 + (SC_ART_SPHERE_BANDS - 1) * SC_ART_SPHERE_SLICES;
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++) {
        const sc_art_batch *b = batch_named(&a, want[i].name);
        int boxes = want[i].boxes == -1 ? R * G : want[i].boxes == -2 ? S : want[i].boxes;
        uint32_t vertices = (uint32_t)(24 * boxes + cylinder * want[i].cylinders + sphere * want[i].spheres);
        CHECK(b && b->vertex_count == vertices && paint_is(b, want[i].srgb[0], want[i].srgb[1], want[i].srgb[2], false, want[i].package) &&
                  outward(b, 0, b->index_count),
              "%s: %d boxes, %d cylinders, %d spheres, in its paint, outward (%u vertices)", want[i].name, boxes, want[i].cylinders,
              want[i].spheres, b ? b->vertex_count : 0);
    }
    // The route's turf and joins, the lines, and the tiers' platforms.
    const sc_art_batch *turf = batch_named(&a, "surface.turf.infield"), *joins = batch_named(&a, "surface.turf.infield.lit");
    const sc_art_batch *lines = batch_named(&a, "surface.line.line");
    CHECK(turf && turf->vertex_count == 24u * (1 + T) && paint_is(turf, 0.3, 0.64, 0.34, false, true), "the infield and %d route strips", T);
    CHECK(joins && joins->vertex_count == 24u * T && paint_is(joins, 0.3 * 0.82, 0.64 * 0.82, 0.34 * 0.82, false, true), "%d panel joins", T);
    CHECK(lines && lines->vertex_count == 24u * (2 + 2 * T) && paint_is(lines, 0.96, 0.96, 0.98, false, true), "two foul lines and %d rail edges",
          2 * T);
    static const char *const tiers[3] = {"venue.tier.front", "venue.tier.middle", "venue.tier.back"};
    static const double tier_paint[3][3] = {{0.12, 0.32, 0.8}, {0.46, 0.3, 0.86}, {0.08, 0.1, 0.22}};
    for (int t = 0; t < 3; t++) {
        int rows = 0;
        for (int r = 0; r < R; r++) {
            rows += r % 3 == t;
        }
        const sc_art_batch *b = batch_named(&a, tiers[t]);
        CHECK(b && b->vertex_count == 24u * (uint32_t)(rows * (S - G)) &&
                  paint_is(b, tier_paint[t][0], tier_paint[t][1], tier_paint[t][2], false, true),
              "%s: %d rows' platforms outside the garden", tiers[t], rows);
    }

    // Where the app puts them (VenueEntities.rebuild, scene coordinates: stadium z negated).
    static const double x1[3] = {1, 0, 0};
    double quarter[3] = {cos(PI_D / 4), 0, -sin(PI_D / 4)};
    box_seen s = box_at(batch_named(&a, "surface.turf.grass"), 0, 0);
    double at[3] = {cx, -0.02, -cz}, size[3] = {300, 0.02, 300};
    CHECK(box_is(&s, at, size, x1, NULL, NEAR), "the ground: 300 m square under the field centre");
    s = box_at(batch_named(&a, "surface.turf.grass.lit"), 0, 0);
    double tile[3] = {cx - 140, -0.008, -(cz - 140)}, tile_size[3] = {19.6, 0.004, 19.6};
    CHECK(box_is(&s, tile, tile_size, x1, NULL, NEAR), "the first tile, at (-7, -7) twenty-metre steps");
    s = box_at(batch_named(&a, "surface.dirt.dirt"), 0, 0);
    double dirt[3] = {0, -0.005, -19.4}, dirt_size[3] = {30, 0.02, 30};
    CHECK(box_is(&s, dirt, dirt_size, quarter, NULL, NEAR), "the dirt diamond, turned an eighth");
    s = box_at(turf, 0, 0);
    double infield[3] = {0, 0, -19.4}, infield_size[3] = {18, 0.02, 18};
    CHECK(box_is(&s, infield, infield_size, quarter, NULL, NEAR), "the infield's grass inside it");
    double c[3], radius, length;
    run_shape(batch_named(&a, "surface.dirt.dirt"), 24, (uint32_t)cylinder, 1, c, &radius, &length);
    double mound[3] = {0, 0.12, -18.44};
    CHECK(gap3(c, mound) < NEAR && fabs(radius - 2.7) < NEAR && fabs(length - 0.125) < NEAR, "the mound: 2.7 m across, 0.25 m tall, on the rubber");
    static const double bases[3][3] = {{19.4, 0.04, -19.4}, {0, 0.04, -38.8}, {-19.4, 0.04, -19.4}}, base_size[3] = {0.4, 0.08, 0.4};
    for (int k = 0; k < 3; k++) {
        s = box_at(batch_named(&a, "surface.base.base"), 0, k);
        CHECK(box_is(&s, bases[k], base_size, x1, NULL, NEAR), "base %d", k + 1);
    }
    s = box_at(batch_named(&a, "surface.base.plate"), 0, 0);
    double plate[3] = {0, 0.015, 0}, plate_size[3] = {0.43, 0.03, 0.43};
    CHECK(box_is(&s, plate, plate_size, x1, NULL, NEAR), "the plate");
    for (int k = 0; k < 2; k++) {
        double side = k == 0 ? -1 : 1, d = 64 * sqrt(2.0);
        s = box_at(lines, 0, k);
        // Toward (side 64, 64): the scene direction (side, 0, -1)/sqrt 2, so x is (-1, 0, -side)/sqrt 2.
        double mid[3] = {side * 32, 0.01, -32}, line_size[3] = {0.1, 0.02, d}, across[3] = {-cos(PI_D / 4), 0, -side * sin(PI_D / 4)};
        CHECK(box_is(&s, mid, line_size, across, NULL, NEAR), "the %s foul line, from the plate to (%+.0f, 64)", k ? "right" : "left", side * 64);
    }
    // The route: a strip per segment, its rail edges either side, a join across it at every point.
    int route_wrong = 0;
    for (int i = 0; i < T; i++) {
        double ax = sc_fixed_to_double(kart.track_points[i].x), az = sc_fixed_to_double(kart.track_points[i].z);
        double bx = sc_fixed_to_double(kart.track_points[(i + 1) % T].x), bz = sc_fixed_to_double(kart.track_points[(i + 1) % T].z);
        double ex = bx - ax, ez = bz - az, l = sqrt(ex * ex + ez * ez), nx = ez / l, nz = -ex / l;
        // lay() turns +z onto the scene direction d, so a laid box's x is (d.z, 0, -d.x).
        double d[3] = {ex / l, 0, -ez / l}, x_axis[3] = {d[2], 0, -d[0]};
        s = box_at(turf, 0, 1 + i);
        double strip[3] = {(ax + bx) / 2, 0, -(az + bz) / 2}, strip_size[3] = {2 * half, 0.03, l + 0.4};
        route_wrong += !box_is(&s, strip, strip_size, x_axis, NULL, NEAR);
        for (int k = 0; k < 2; k++) {
            double side = k == 0 ? -1 : 1;
            s = box_at(lines, 0, 2 + 2 * i + k);
            double edge[3] = {(ax + bx) / 2 + nx * side * half, 0.005, -((az + bz) / 2 + nz * side * half)}, edge_size[3] = {0.12, 0.035, l + 0.4};
            route_wrong += !box_is(&s, edge, edge_size, x_axis, NULL, NEAR);
        }
        // The join runs across the road at the point, from -n to +n: its z across, so its x along the road.
        s = box_at(joins, 0, i);
        double join[3] = {ax, 0.001, -az}, join_size[3] = {0.05, 0.032, 2 * half * 0.96};
        route_wrong += !box_is(&s, join, join_size, d, NULL, NEAR);
    }
    CHECK(route_wrong == 0, "the route: %d strips with their edges and joins where the road runs (%d wrong)", T, route_wrong);
    // The boundary: 96 panels on the 66 m circle about the field centre.
    int boundary_wrong = 0;
    for (int k = 0; k < 96; k++) {
        double a0 = k / 96.0 * 2 * PI_D, a1 = (k + 1) / 96.0 * 2 * PI_D;
        double ux = cx + 66 * sin(a0), uz = cz + 66 * cos(a0), vx = cx + 66 * sin(a1), vz = cz + 66 * cos(a1);
        double chord = sqrt((vx - ux) * (vx - ux) + (vz - uz) * (vz - uz));
        s = box_at(batch_named(&a, "surface.boundary.wall"), 0, k);
        double mid[3] = {(ux + vx) / 2, 0.5, -(uz + vz) / 2}, panel[3] = {0.2, 1.0, chord};
        boundary_wrong += !(gap3(s.centre, mid) < NEAR && gap3(s.size, panel) < NEAR);
    }
    CHECK(boundary_wrong == 0, "the boundary: 96 panels a metre tall on the field's edge (%d wrong)", boundary_wrong);
    // Seating: every row's platform under every seat, in its tier or the garden; the wall behind the back row.
    int seat_wrong = 0, seen[4] = {0, 0, 0, 0};
    for (int r = 0; r < R; r++) {
        double rr = sc_fixed_to_double(st->rows[r].radius), base = sc_fixed_to_double(st->rows[r].base);
        for (int k = 0; k < S; k++) {
            bool garden = sc_garden_contains(&p.ride.garden, k, S);
            int which = garden ? 3 : r % 3;
            s = box_at(batch_named(&a, garden ? "venue.garden.seat" : tiers[r % 3]), 0, seen[which]++);
            double bearing = sc_fixed_to_double(sc_stands_bearing(st, k)), angle = bearing * 2 * PI_D;
            double centre[3] = {cx + rr * sin(angle), base / 2, -(cz + rr * cos(angle))};
            double platform[3] = {2 * PI_D * rr / S + 0.15, fmax(0.05, base), 4.0}, x[3] = {heading_x(bearing, 0), 0, heading_x(bearing, 2)};
            seat_wrong += !box_is(&s, centre, platform, x, NULL, NEAR);
        }
    }
    double back = sc_fixed_to_double(st->rows[R - 1].radius);
    for (int k = 0; k < S; k++) {
        double bearing = sc_fixed_to_double(sc_stands_bearing(st, k)), angle = bearing * 2 * PI_D, rr = back + 2.6;
        s = box_at(batch_named(&a, "venue.shell.wall"), 0, k);
        double centre[3] = {cx + rr * sin(angle), 6, -(cz + rr * cos(angle))}, wall[3] = {2 * PI_D * rr / S + 0.2, 12, 0.6};
        double x[3] = {heading_x(bearing, 0), 0, heading_x(bearing, 2)};
        seat_wrong += !box_is(&s, centre, wall, x, NULL, NEAR);
    }
    CHECK(seat_wrong == 0, "every platform and wall piece where VenueEntities.seating puts it (%d wrong)", seat_wrong);
    // RideRig.gardenTrees: seven trees behind the garden's seats, past the wall, alternately a metre farther.
    static const double radii[7] = {2.9, 3.3, 2.7, 3.5, 3.0, 3.2, 2.8}, lifts[7] = {0.4, 1.0, 0.6, 1.3, 0.7, 1.1, 0.5};
    double scx = sc_fixed_to_double(st->centre.x), scz = sc_fixed_to_double(st->centre.z), wall = back + 2.6 + 0.6 / 2;
    double first = p.ride.garden.first_seat, last = p.ride.garden.first_seat + p.ride.garden.seats - 1;
    int tree_wrong = 0, ball[3] = {0, 0, 0};
    for (int i = 0; i < 7; i++) {
        double seat = first + (last - first) * i / 6, turn = sc_fixed_to_double(st->start) - seat / S, angle = turn * 2 * PI_D;
        double r = wall + 2.5 + (i % 2 == 0 ? 0 : 1.0), big = radii[i], height = 12 + lifts[i] + big;
        double foot[3] = {scx + r * sin(angle), 0, -(scz + r * cos(angle))};
        run_shape(batch_named(&a, "tree.bark"), (uint32_t)(cylinder * i), (uint32_t)cylinder, 1, c, &radius, &length);
        double trunk[3] = {foot[0], height / 2, foot[2]};
        tree_wrong += !(gap3(c, trunk) < NEAR && fabs(radius - 0.35) < NEAR && fabs(length - height / 2) < NEAR);
        double along[3] = {cos(angle), 0, sin(angle)}, middle[3] = {foot[0], height, foot[2]};
        double crown[4][4] = {{middle[0], middle[1], middle[2], big},
                              {middle[0] + along[0] * 0.62 * big, middle[1] - 0.15 * big, middle[2] + along[2] * 0.62 * big, 0.68 * big},
                              {middle[0] - along[0] * 0.62 * big, middle[1] - 0.15 * big, middle[2] - along[2] * 0.62 * big, 0.68 * big},
                              {middle[0], middle[1] + 0.72 * big, middle[2], 0.55 * big}};
        char name[32];
        snprintf(name, sizeof name, "tree.leaves.%d", i % 3);
        for (int k = 0; k < 4; k++) {
            run_shape(batch_named(&a, name), (uint32_t)(sphere * ball[i % 3]++), (uint32_t)sphere, 1, c, &radius, &length);
            tree_wrong += !(gap3(c, crown[k]) < NEAR && fabs(radius - crown[k][3]) < NEAR && fabs(length - crown[k][3]) < NEAR);
        }
    }
    CHECK(tree_wrong == 0, "seven garden trees, a trunk and four crown balls each, where RideRig puts them (%d wrong)", tree_wrong);
    // The sign: over the seats three quarters of the way round the row, opposite the board's side, its face toward the
    // field, both lines on it.
    double turns = sc_fixed_to_double(sc_stands_bearing(st, S * 3 / 4)), angle = turns * 2 * PI_D, rr = back + 2.6 - 0.5;
    s = box_at(batch_named(&a, "venue.identity.banner"), 0, 0);
    double sign[3] = {cx + rr * sin(angle), 14.2, -(cz + rr * cos(angle))}, banner[3] = {22, 4.4, 0.3};
    // The sign's own x and z in the scene (z toward the field).
    double sx[3] = {heading_x(turns, 0), 0, heading_x(turns, 2)}, sz[3] = {-sx[2], 0, sx[0]};
    CHECK(box_is(&s, sign, banner, sx, NULL, NEAR), "the banner, 22 by 4.4 m, 14.2 m up behind the wall");
    const sc_art_batch *ink = batch_named(&a, "venue.identity.lettering");
    double lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9}, depth = 0;
    for (uint32_t v = 0; ink && v < ink->vertex_count; v++) {
        double d[3] = {ink->positions[3 * v] - sign[0], ink->positions[3 * v + 1] - sign[1], ink->positions[3 * v + 2] - sign[2]};
        double u = d[0] * sx[0] + d[2] * sx[2], w = d[0] * sz[0] + d[2] * sz[2];
        lo[0] = fmin(lo[0], u), hi[0] = fmax(hi[0], u), lo[1] = fmin(lo[1], d[1]), hi[1] = fmax(hi[1], d[1]);
        depth = fmax(depth, fabs(w - 0.17));
    }
    double w0 = sc_art_lettering_width("SHAPE YARD", 0.7 * 1.6);
    CHECK(ink && ink->material.unlit && ink->material.srgb[0] == 0.96 && ink->material.srgb[1] == 0.96 && ink->material.srgb[2] == 0.98 &&
              ink->material.from_package && depth < NEAR && fabs(lo[0] + w0 / 2) < NEAR &&
              fabs(hi[0] - w0 / 2) < NEAR && fabs(hi[1] - (0.1 + 1.12)) < NEAR && fabs(lo[1] + 1.6) < NEAR,
          "the lettering: unlit, 0.17 m in front of the banner, the name centred over the teams' line");
    // The provenance: every role the app reads for the venue.
    static const char *const read[] = {"surface.turf", "surface.dirt", "surface.line", "surface.base", "surface.boundary", "venue.tier",
                                       "venue.garden", "venue.shell", "venue.identity", "team.home", "team.visitor"};
    int missing = 0;
    for (size_t i = 0; i < sizeof read / sizeof read[0]; i++) {
        bool found = false;
        for (int k = 0; k < roles.count; k++) {
            found = found || strcmp(roles.role[k], read[i]) == 0;
        }
        missing += !found;
    }
    CHECK(missing == 0 && roles.count == (int)(sizeof read / sizeof read[0]), "the venue reads its eleven roles (%d read, %d missing)", roles.count,
          missing);
    printf("  venue: %d materials, %u triangles\n", a.count, sc_art_triangles(&a));
    sc_art_free(&a);
    sc_package_free(pkg);
}

// MARK: The board, the cart and the props

static void test_board(void) {
    sc_package *pkg = load_package("shapes");
    if (!pkg) {
        return;
    }
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    sc_art a = {0};
    sc_roles roles = {0};
    sc_shapes_board(pkg, &p, &a, &roles);
    // Into the scene through the board file's placement, as a runtime places it.
    sc_glb_trs place = sc_bake_board_placement(&p);
    for (int i = 0; i < a.count; i++) {
        for (uint32_t v = 0; v < a.batch[i].vertex_count; v++) {
            double q[3];
            sc_place_point(&place, a.batch[i].positions + 3 * v, q);
            for (int k = 0; k < 3; k++) {
                a.batch[i].positions[3 * v + k] = (float)q[k];
            }
        }
    }
    double jx = sc_fixed_to_double(p.jumbotron.x), jy = sc_fixed_to_double(p.jumbotron.y), jz = sc_fixed_to_double(p.jumbotron.z);
    double h = atan2(-jx, sc_fixed_to_double(sc_field_centre().z) - jz) / (2 * PI_D);
    h = h < 0 ? h + 1 : h;
    double x[3] = {heading_x(h, 0), 0, heading_x(h, 2)};
    box_seen s = box_at(batch_named(&a, "venue.board.housing"), 0, 0);
    double centre[3] = {jx, jy, -jz}, housing[3] = {sc_fixed_to_double(p.jumbotron_width) + 1, sc_fixed_to_double(p.jumbotron_height) + 1, 1};
    CHECK(box_is(&s, centre, housing, x, NULL, NEAR) && paint_is(batch_named(&a, "venue.board.housing"), 0.08, 0.1, 0.22, false, true),
          "the housing: at the board's centre, turned to the field, a metre larger than the screen");
    static const double posts[3] = {0.8, 17, 0.8}, world_x[3] = {1, 0, 0};
    for (int k = 0; k < 2; k++) {
        double side = k == 0 ? -9 : 9;
        s = box_at(batch_named(&a, "venue.board.post"), 0, k);
        double at[3] = {jx + x[0] * side, 8.5, -jz + x[2] * side};
        CHECK(box_is(&s, at, posts, world_x, NULL, NEAR), "post %d: 9 m to the side along the board, upright and square to the scene", k + 1);
    }
    CHECK(paint_is(batch_named(&a, "venue.board.post"), 0.36, 0.4, 0.48, false, true) && roles.count == 1, "the posts' paint; one role read");
    sc_art_free(&a);
    sc_package_free(pkg);
}

static void test_cart(void) {
    sc_package *pkg = load_package("shapes");
    if (!pkg) {
        return;
    }
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    const sc_bullpen_cart_parameters *h = &p.ride.bullpen_cart;
    double w = sc_fixed_to_double(h->wheel_side) * 2 + 0.1, length = sc_fixed_to_double(h->wheel_back + h->wheel_front) + 1.9;
    double centre = sc_fixed_to_double(h->wheel_height) + 0.25, r = sc_fixed_to_double(h->wheel_radius);
    static const double x[3] = {1, 0, 0};
    sc_art a = {0};
    sc_roles roles = {0};
    sc_shapes_cart(pkg, &p, SC_SHAPES_CART_BODY, &a, &roles);
    static const struct {
        const char *name;
        double at[3], size[3], srgb[3];
        bool metal, package;
    } body[] = {
        {"ride.vehicle.body", {0, 0, 0}, {-1, 0.5, -1}, {0.98, 0.7, 0.1}, false, true},
        {"ride.vehicle.cabin", {0, 0.49, 0.15}, {-0.86, 0.48, -0.45}, {0.12, 0.32, 0.8}, false, true},
        {"cart.glass", {0, 0.52, 0.15}, {-0.88, 0.3, -0.4}, {0.2, 0.25, 0.3}, false, false},
        {"cart.door", {-2, 0.02, 0.1}, {0.03, 0.42, 1.0}, {48 / 255.0, 176 / 255.0, 199 / 255.0}, false, false},
        {"cart.bumper", {0, -0.12, -3}, {-1.02, 0.12, 0.12}, {2 / 3.0, 2 / 3.0, 2 / 3.0}, true, false},
    };
    for (size_t i = 0; i < sizeof body / sizeof body[0]; i++) {
        // Negative sizes are fractions of the cart's width and length; -2 and -3 the door's side and the bumpers' ends.
        double size[3] = {body[i].size[0] < 0 ? -body[i].size[0] * w : body[i].size[0], body[i].size[1],
                          body[i].size[2] < 0 ? -body[i].size[2] * length : body[i].size[2]};
        double at[3] = {body[i].at[0] == -2 ? w / 2 + 0.01 : body[i].at[0], body[i].at[1], body[i].at[2] == -3 ? -length / 2 - 0.05 : body[i].at[2]};
        const sc_art_batch *b = batch_named(&a, body[i].name);
        box_seen s = box_at(b, 0, 0);
        CHECK(box_is(&s, at, size, x, NULL, 1e-6) && paint_is(b, body[i].srgb[0], body[i].srgb[1], body[i].srgb[2], body[i].metal, body[i].package),
              "the body's %s", body[i].name);
    }
    box_seen s = box_at(batch_named(&a, "cart.bumper"), 0, 1);
    double rear[3] = {0, -0.12, length / 2 + 0.05}, bumper[3] = {w * 1.02, 0.12, 0.12};
    CHECK(box_is(&s, rear, bumper, x, NULL, 1e-6), "the rear bumper");
    const sc_art_batch *pipes = batch_named(&a, "cart.pipe"), *ring = batch_named(&a, "cart.ring");
    int cylinder = 2 * SC_ART_CYLINDER_SIDES + 2 * (SC_ART_CYLINDER_SIDES + 1);
    double c[3], radius, half;
    for (int k = 0; k < 2; k++) {
        double side = sc_fixed_to_double(h->pipe_side) * (k == 0 ? -1 : 1);
        run_shape(pipes, (uint32_t)(cylinder * k), (uint32_t)cylinder, 2, c, &radius, &half);
        double at[3] = {side, sc_fixed_to_double(h->pipe_height) - centre, sc_fixed_to_double(h->pipe_back) - 0.2};
        CHECK(gap3(c, at) < 1e-6 && fabs(radius - 0.06) < 1e-6 && fabs(half - 0.2) < 1e-6, "outlet %d: along z, 0.4 m long, 0.06 m round", k + 1);
    }
    run_shape(ring, 0, (uint32_t)cylinder, 1, c, &radius, &half);
    double ring_at[3] = {0, 0.88, 0};
    CHECK(paint_is(pipes, 1 / 3.0, 1 / 3.0, 1 / 3.0, true, false) && paint_is(ring, 1 / 3.0, 1 / 3.0, 1 / 3.0, true, false) &&
              gap3(c, ring_at) < 1e-6 && fabs(radius - 0.4) < 1e-6 && fabs(half - 0.15) < 1e-6 && roles.count == 1,
          "the outlets and the ring in dark grey metal; the body reads ride.vehicle alone");
    sc_art_free(&a);

    // The wheel: the cylinders' axis turned onto x (a quarter turn about z), the spoke across the hub.
    roles.count = 0;
    sc_shapes_cart(pkg, &p, SC_SHAPES_CART_WHEEL, &a, &roles);
    const sc_art_batch *tyre = batch_named(&a, "ride.wheel.tyre"), *hub = batch_named(&a, "ride.wheel.hub"), *spoke = batch_named(&a, "wheel.spoke");
    run_shape(tyre, 0, (uint32_t)cylinder, 0, c, &radius, &half);
    static const double origin[3] = {0, 0, 0};
    bool tyre_ok = gap3(c, origin) < 1e-6 && fabs(radius - r) < 1e-6 && fabs(half - 0.13) < 1e-6;
    run_shape(hub, 0, (uint32_t)cylinder, 0, c, &radius, &half);
    bool hub_ok = gap3(c, origin) < 1e-6 && fabs(radius - r * 0.45) < 1e-6 && fabs(half - 0.14) < 1e-6;
    s = box_at(spoke, 0, 0);
    double spoke_size[3] = {r * 1.7, 0.3, r * 0.22}, along_y[3] = {0, 1, 0}, against_x[3] = {-1, 0, 0};
    CHECK(tyre_ok && hub_ok && box_is(&s, origin, spoke_size, along_y, against_x, 1e-6) && paint_is(tyre, 0.08, 0.1, 0.22, false, true) &&
              paint_is(hub, 0.96, 0.96, 0.98, true, true) && paint_is(spoke, 1, 1, 1, false, false),
          "the wheel: tyre %.2f m round and 0.26 m wide about x, hub 0.45 of it in metal, a white spoke", r);
    sc_art_free(&a);
    sc_shapes_cart(pkg, &p, SC_SHAPES_CART_TURRET, &a, &roles);
    s = box_at(batch_named(&a, "cart.turret"), 0, 0);
    double turret[3] = {0.6, 0.4, 0.7};
    CHECK(box_is(&s, origin, turret, x, NULL, 1e-6) && paint_is(batch_named(&a, "cart.turret"), 1 / 3.0, 1 / 3.0, 1 / 3.0, true, false),
          "the turret in dark grey metal, whatever ride.deliveryMount says");
    sc_art_free(&a);
    sc_shapes_cart(pkg, &p, SC_SHAPES_CART_BARREL, &a, &roles);
    s = box_at(batch_named(&a, "cart.barrel"), 0, 0);
    double barrel[3] = {0.2, 0.2, 1.0};
    CHECK(box_is(&s, origin, barrel, x, NULL, 1e-6) && paint_is(batch_named(&a, "cart.barrel"), 1, 204 / 255.0, 0, true, false),
          "the barrel in system yellow metal, centred on its pivot");
    sc_art_free(&a);
    sc_package_free(pkg);
}

/// A part's bounds as MeshBuilder draws it: a box's corners, an ellipsoid's poles and equator.
static bool part_bounds(const sc_art_batch *b, uint32_t first, const double centre[3], const double radii[3], bool box) {
    if (!b || first + (box ? 24 : 114) > b->vertex_count) {
        return false;
    }
    double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9};
    for (uint32_t v = first; v < first + (box ? 24u : 114u); v++) {
        for (int k = 0; k < 3; k++) {
            lo[k] = fmin(lo[k], b->positions[3 * v + k]), hi[k] = fmax(hi[k], b->positions[3 * v + k]);
        }
    }
    bool ok = true;
    for (int k = 0; k < 3; k++) {
        // The 14 by 9 sphere reaches its radius at the y poles only: 0.985 of it on x, 0.96 on z.
        double slack = box || k == 1 ? 1e-6 : radii[k] * 0.05;
        ok = ok && fabs(lo[k] - (centre[k] - radii[k])) <= slack && fabs(hi[k] - (centre[k] + radii[k])) <= slack;
    }
    return ok;
}

static void test_props(void) {
    sc_package *pkg = load_package("shapes");
    if (!pkg) {
        return;
    }
    sc_art a = {0};
    sc_roles roles = {0};
    sc_shapes_prop(pkg, FC_PROP_BALL, &a, &roles);
    const sc_art_batch *b = batch_named(&a, "prop.ball.leather");
    double c[3], radius, half;
    run_shape(b, 0, b ? b->vertex_count : 0, 1, c, &radius, &half);
    static const double origin[3] = {0, 0, 0}, x[3] = {1, 0, 0};
    CHECK(b && fabs(radius - 0.12) < 1e-6 && fabs(half - 0.12) < 1e-6 && gap3(c, origin) < 1e-6 && paint_is(b, 0.96, 0.96, 0.98, false, true),
          "the ball: FieldCast.worldBall, 0.12 m, in the package's leather");
    sc_art_free(&a);
    sc_shapes_prop(pkg, FC_PROP_PHONE, &a, &roles);
    box_seen s = box_at(batch_named(&a, "phone"), 0, 0);
    double phone[3] = {0.08, 0.16, 0.012};
    CHECK(box_is(&s, origin, phone, x, NULL, 1e-7) && paint_is(batch_named(&a, "phone"), 0.1, 0.1, 0.12, false, false),
          "the phone: Look.phoneBox in Look.phone, whatever prop.phone says");
    sc_art_free(&a);
    // ItemArt.parts, stacked (prop.hotDog's style), in prop.hotDog's colours for all three items.
    static const struct {
        int prop;
        const char *paint;
        double centre[3], radii[3];
    } items[] = {
        {FC_PROP_HOT_DOG, "prop.hotDog.bun", {0, -0.012, 0.03}, {0.15, 0.04, 0.035}},
        {FC_PROP_HOT_DOG, "prop.hotDog.bun", {0, -0.012, -0.03}, {0.15, 0.04, 0.035}},
        {FC_PROP_HOT_DOG, "prop.hotDog.filling", {0, 0.02, 0}, {0.17, 0.028, 0.028}},
        {FC_PROP_HOT_DOG, "prop.hotDog.stripe", {0, 0.047, 0}, {0.12, 0.006, 0.012}},
        {FC_PROP_BUN, "prop.hotDog.bun", {0, 0, 0}, {0.15, 0.05, 0.07}},
        {FC_PROP_MUSTARD, "prop.hotDog.stripe", {0, 0, 0}, {0.04, 0.09, 0.04}},
        {FC_PROP_MUSTARD, "prop.hotDog.filling", {0, 0.11, 0}, {0.02, 0.03, 0.02}},
        {FC_PROP_COLLECTIBLE_BODY, "prop.collectible.cap", {0, 0.02, 0}, {0.07, 0.02, 0.07}},
        {FC_PROP_COLLECTIBLE_BODY, "prop.collectible.body", {0, 0.11, 0}, {0.05, 0.075, 0.04}},
        {FC_PROP_COLLECTIBLE_HEAD, "prop.collectible.head", {0, 0.18, 0}, {0.012, 0.03, 0.012}},
        {FC_PROP_COLLECTIBLE_HEAD, "prop.collectible.head", {0, 0.25, 0}, {0.085, 0.085, 0.085}},
        {FC_PROP_COLLECTIBLE_HEAD, "prop.collectible.cap", {0, 0.25 + 0.085 * 0.55, 0.085 * 0.1}, {0.085 * 1.02, 0.085 * 0.5, 0.085 * 1.02}},
        {FC_PROP_GLOVE, "prop.glove.leather", {0, 0, 0}, {0.2, 0.27, 0.12}},
    };
    static const struct {
        const char *paint;
        double srgb[3];
    } paints[] = {{"prop.hotDog.bun", {0.98, 0.72, 0.3}},          {"prop.hotDog.filling", {0.8, 0.2, 0.14}},
                  {"prop.hotDog.stripe", {0.98, 0.7, 0.1}},        {"prop.collectible.cap", {0.98, 0.7, 0.1}},
                  {"prop.collectible.body", {0.46, 0.3, 0.86}},    {"prop.collectible.head", {0.96, 0.96, 0.98}},
                  {"prop.glove.leather", {0.6, 0.36, 0.2}}};
    int last = -1, wrong = 0, painted = 0;
    uint32_t first[8] = {0};
    for (size_t i = 0; i < sizeof items / sizeof items[0]; i++) {
        if (items[i].prop != last) {
            sc_art_free(&a);
            sc_shapes_prop(pkg, items[i].prop, &a, &roles);
            last = items[i].prop;
            memset(first, 0, sizeof first);
        }
        int k = -1;
        for (int j = 0; j < a.count; j++) {
            k = strcmp(a.batch[j].material.name, items[i].paint) == 0 ? j : k;
        }
        if (k < 0 || k >= 8) {
            wrong++;
            continue;
        }
        wrong += !part_bounds(&a.batch[k], first[k], items[i].centre, items[i].radii, true);
        first[k] += 24;
        for (size_t j = 0; j < sizeof paints / sizeof paints[0]; j++) {
            if (strcmp(paints[j].paint, items[i].paint) == 0) {
                painted += paint_is(&a.batch[k], paints[j].srgb[0], paints[j].srgb[1], paints[j].srgb[2], false, true);
            }
        }
    }
    CHECK(wrong == 0 && painted == (int)(sizeof items / sizeof items[0]),
          "the items, the collectible and the glove: each part a box where ItemArt, CollectibleArt and FieldCast put it, in its paint (%d wrong, "
          "%d painted)",
          wrong, painted);
    // The lit head: the same three boxes, the head itself in the package's lit colour.
    sc_art_free(&a);
    sc_shapes_prop(pkg, SC_SHAPES_COLLECTIBLE_HEAD_LIT, &a, &roles);
    const sc_art_batch *neck = batch_named(&a, "prop.collectible.head"), *lit = batch_named(&a, "prop.collectible.lit");
    const sc_art_batch *cap = batch_named(&a, "prop.collectible.cap");
    double neck_c[3] = {0, 0.18, 0}, neck_r[3] = {0.012, 0.03, 0.012}, head_c[3] = {0, 0.25, 0}, head_r[3] = {0.085, 0.085, 0.085};
    CHECK(a.count == 3 && neck && lit && cap && neck->vertex_count == 24 && lit->vertex_count == 24 && part_bounds(neck, 0, neck_c, neck_r, true) &&
              part_bounds(lit, 0, head_c, head_r, true) && paint_is(lit, 0.98, 0.44, 0.36, false, true) && paint_is(neck, 0.96, 0.96, 0.98, false, true),
          "the lit head: the neck and cap as before, the head in the package's lit colour");
    CHECK(!sc_shapes_fielders_rounded(pkg), "the fielders are stacked, so the glove is a box");
    sc_art_free(&a);
    sc_shapes_prop(pkg, FC_PROP_BAT, &a, &roles);
    double bat_centre[3] = {0, 0.42, 0}, bat_radii[3] = {0.028, 0.42, 0.028};
    b = batch_named(&a, "prop.bat.wood");
    CHECK(b && b->vertex_count == 114 && part_bounds(b, 0, bat_centre, bat_radii, false) && paint_is(b, 0.86, 0.7, 0.45, false, true),
          "the bat: FigureConstruction.segment's ellipsoid from the grip, 0.84 m along y, 0.028 m round");
    sc_art_free(&a);
    sc_package_free(pkg);
}

// MARK: Supports and wear

/// A Shapes spectator's build, read from its world recipe as FigureBuild reads it.
static bool shapes_build(const sc_package *pkg, const char *world, fc_figure_build *out) {
    const sc_json *recipe = sc_package_recipe_named(pkg, world, NULL);
    const sc_json *build = recipe ? sc_json_get(sc_json_get(recipe, "parameters"), "build") : NULL;
    static const char *const keys[] = {"head", "width", "depth", "neck", "torso", "thigh", "shin", "foot",
                                       "upperArm", "forearm", "shoulders", "hips", "chest", "limb", "lean"};
    float v[15];
    for (int i = 0; i < 15; i++) {
        const sc_json *n = sc_json_get(build, keys[i]);
        if (!n || n->type != SC_JSON_NUMBER) {
            return false;
        }
        v[i] = (float)n->number;
    }
    *out = (fc_figure_build){v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], v[13], v[14]};
    return true;
}

static void test_supports(void) {
    sc_package *pkg = load_package("shapes");
    if (!pkg) {
        return;
    }
    const sc_json *roles = sc_json_get(sc_package_manifest(pkg), "roles");
    int people = 0, wrong = 0, formula = 0;
    double worst = 0;
    for (int r = 0; roles && r < roles->count; r++) {
        if (strncmp(roles->keys[r], "spectator.", 10) != 0) {
            continue;
        }
        for (int i = 0; i < roles->items[r]->count; i++) {
            fc_figure_build b;
            const sc_json *world = sc_json_get(roles->items[r]->items[i], "world");
            if (!world || !shapes_build(pkg, world->string, &b)) {
                wrong++;
                continue;
            }
            people++;
            for (int trial = 0; trial < 6; trial++) {
                fc_skeleton s;
                memset(&s, 0, sizeof s);
                s.seatHeight = 0.3f + 0.06f * (float)trial;
                for (int rounded = 0; rounded < 2; rounded++) {
                    fc_part parts[8];
                    int asset_of[8];
                    int n = sc_chair_parts(&b, &s, rounded, parts, asset_of, 8);
                    // SupportArt.chair, read again: the pan and back fitted to the occupant, the stem to the floor.
                    float h = b.head, floor = -s.seatHeight, thigh = b.thigh * h;
                    float half = fmaxf(0.2f, b.hips * (b.width * b.head) / 2 + b.limb * h * 2.2f), stem = fmaxf(0.02f, (-0.06f - floor) / 2);
                    formula += n == 4 && parts[0].centre[2] == -thigh * 0.3f + 0.06f && parts[0].radii[0] == half &&
                               parts[0].radii[2] == thigh * 0.48f + 0.06f && parts[1].centre[1] == 0.24f &&
                               parts[1].centre[2] == 0.2f + b.chest * h * 0.3f && parts[1].radii[1] == 0.22f &&
                               (rounded ? parts[2].centre[1] == floor + stem && parts[2].radii[0] == 0.06f && parts[3].radii[1] == 0.015f
                                        : parts[2].centre[0] == -(half - 0.02f) && parts[2].centre[1] == floor + stem &&
                                              parts[3].radii[2] == thigh * 0.4f);
                    sc_placement placed[8];
                    int m = sc_chair_place(&b, &s, rounded, placed, 8);
                    // Each unit shape moved by its placement is the part MeshBuilder draws, vertex for vertex.
                    for (int k = 0; k < m && k < n; k++) {
                        fc_part unit = parts[k];
                        memset(unit.centre, 0, sizeof unit.centre);
                        unit.radii[0] = unit.radii[1] = unit.radii[2] = 1;
                        sc_person_batches mine = {0}, app = {0};
                        sc_person_tessellate(&unit, 1, NULL, false, &mine);
                        sc_person_tessellate(&parts[k], 1, NULL, false, &app);
                        bool same = placed[k].part == asset_of[k] && mine.count == 1 && app.count == 1 &&
                                    mine.batch[0].vertex_count == app.batch[0].vertex_count;
                        for (uint32_t v = 0; same && v < app.batch[0].vertex_count; v++) {
                            double q[3], g[3];
                            sc_place_point(&placed[k].trs, mine.batch[0].positions + 3 * v, q);
                            sc_place_normal(&placed[k].trs, mine.batch[0].normals + 3 * v, g);
                            for (int c = 0; c < 3; c++) {
                                worst = fmax(worst, fabs(q[c] - app.batch[0].positions[3 * v + c]));
                                worst = fmax(worst, fabs(g[c] - app.batch[0].normals[3 * v + c]));
                            }
                        }
                        wrong += !same;
                        sc_person_batches_free(&mine);
                        sc_person_batches_free(&app);
                    }
                    wrong += m != n;
                }
            }
        }
    }
    CHECK(people >= 10 && wrong == 0 && worst < 1e-6 && formula == people * 12,
          "the chair for every Shapes spectator at six seat heights, stacked and rounded: SupportArt.chair's parts, and its unit shapes placed "
          "on them within %.2g (%d people, %d wrong, %d of %d by the formula)",
          worst, people, wrong, formula, people * 12);
    sc_package_free(pkg);
}

static void test_wear_quads(void) {
    sc_wear_level patch[256];
    int n = sc_wear_reference(patch, 256);
    static const double worn[3] = {0.5, 0.45, 0.25};
    sc_art a = {0};
    sc_wear_quads(patch, n, worn, true, &a);
    const sc_art_batch *stages[4] = {NULL, batch_named(&a, "wear.scuff"), batch_named(&a, "effect.wear.worn"), batch_named(&a, "wear.backing")};
    CHECK(a.count == 3 && paint_is(stages[1], 0.2, 0.42, 0.18, false, false) && paint_is(stages[2], 0.5, 0.45, 0.25, false, true) &&
              paint_is(stages[3], 0.16, 0.15, 0.14, false, false),
          "TurfWear.paint: scuffs, the package's worn colour, the backing");
    int count[4] = {0}, wrong = 0;
    for (int i = 0; i < n; i++) {
        int stage = sc_wear_stage(patch[i].level);
        if (stage == 0 || !stages[stage]) {
            continue;
        }
        // Its fan: the centre at the cell's middle a hair above the turf, the corners half a cell and a jitter out.
        const float *q = stages[stage]->positions + 3 * (10 * count[stage]++);
        int64_t mix = ((int64_t)patch[i].x * 73856093) ^ ((int64_t)patch[i].z * 19349663);
        double r = 0.1 + (double)(float)((float)(mix & 7) * 0.006f);
        double mid[3] = {(patch[i].x + 0.5) * 0.2, 0.021 + patch[i].level * 0.00002, -(patch[i].z + 0.5) * 0.2};
        double corner[3] = {mid[0] - r, mid[1], mid[2] - r};
        double got_mid[3] = {q[0], q[1], q[2]}, got_corner[3] = {q[3], q[4], q[5]};
        wrong += !(gap3(got_mid, mid) < 1e-6 && gap3(got_corner, corner) < 1e-6);
    }
    bool sized = true;
    for (int k = 1; k < 4; k++) {
        sized = sized && stages[k] && stages[k]->vertex_count == 10u * (uint32_t)count[k] && stages[k]->index_count == 24u * (uint32_t)count[k] &&
                outward(stages[k], 0, stages[k]->index_count);
    }
    CHECK(wrong == 0 && sized && count[1] && count[2] && count[3],
          "every worn cell's quad, two-sided, where mirrorWear puts it (%d, %d, %d; %d wrong)", count[1], count[2], count[3], wrong);
    sc_art_free(&a);
}

// MARK: The bake

typedef struct decoded {
    uint32_t vertices, corners;
    float *positions, *normals;
    uint32_t *indices;
} decoded;

static decoded decode(const sc_glb_file *f, const sc_json *prim) {
    decoded d = {0, 0, NULL, NULL, NULL};
    const sc_json *attributes = sc_json_get(prim, "attributes");
    uint32_t nn = 0;
    d.positions = sc_glb_floats(f, (int)sc_json_get(attributes, "POSITION")->integer, &d.vertices);
    d.normals = sc_glb_floats(f, (int)sc_json_get(attributes, "NORMAL")->integer, &nn);
    d.indices = sc_glb_indices(f, (int)sc_json_get(prim, "indices")->integer, &d.corners);
    return d;
}

static void release(decoded *d) {
    free(d->positions);
    free(d->normals);
    free(d->indices);
}

static const sc_baked *baked_named(const sc_bake *b, const char *name) {
    for (int i = 0; i < b->count; i++) {
        if (strcmp(b->assets[i].name, name) == 0) {
            return &b->assets[i];
        }
    }
    return NULL;
}

/// A Revision 1 file holds the builder's art: a material per paint in order, as RealityKit makes it, and every
/// triangle's corners bit for bit; its provenance names the package and each role the builder read.
static void expect_art_file(const sc_package *pkg, const sc_baked *a) {
    sc_glb_file f;
    char error[256];
    if (!a || !sc_glb_read(a->data, a->size, &f, error, sizeof error)) {
        CHECK(false, "%s reads back", a ? a->file : "(missing)");
        return;
    }
    sc_art art = {0};
    sc_roles roles = {0};
    CHECK(sc_bake_shapes_art(pkg, a->name, &art, &roles), "%s rebuilds", a->name);
    const sc_json *meshes = sc_json_get(f.json, "meshes"), *materials = sc_json_get(f.json, "materials");
    const sc_json *prims = meshes && meshes->count == 1 ? sc_json_get(meshes->items[0], "primitives") : NULL;
    int k = 0, mismatched = 0, batches = 0;
    for (int i = 0; prims && i < art.count; i++) {
        const sc_art_batch *b = &art.batch[i];
        if (b->vertex_count == 0 || b->index_count < 3) {
            continue;
        }
        batches++;
        int64_t material = k < prims->count ? sc_json_get(prims->items[k], "material")->integer : -1;
        const sc_json *m = material >= 0 ? materials->items[material] : NULL;
        const sc_json *pbr = m ? sc_json_get(m, "pbrMetallicRoughness") : NULL, *extras = m ? sc_json_get(m, "extras") : NULL;
        const sc_json *base = pbr ? sc_json_get(pbr, "baseColorFactor") : NULL, *srgb = extras ? sc_json_get(extras, "srgb") : NULL;
        bool unlit = m && sc_json_get(sc_json_get(m, "extensions"), "KHR_materials_unlit") != NULL;
        const sc_json *metallic = pbr ? sc_json_get(pbr, "metallicFactor") : NULL, *rough = pbr ? sc_json_get(pbr, "roughnessFactor") : NULL;
        bool paint = m && strcmp(sc_json_get(m, "name")->string, b->material.name) == 0 && !sc_json_get(m, "doubleSided") && base && srgb &&
                     unlit == b->material.unlit && srgb->items[0]->number == b->material.srgb[0] && srgb->items[1]->number == b->material.srgb[1] &&
                     srgb->items[2]->number == b->material.srgb[2] && (metallic ? metallic->number : 1) == (b->material.metallic ? 1 : 0) &&
                     (unlit || (rough ? rough->number : 1) == 0) &&
                     strcmp(sc_json_get(extras, "colour")->string, b->material.from_package ? "package" : "app") == 0;
        // The batch's corners through its primitives in order.
        uint32_t corner = 0;
        bool same = paint;
        while (same && corner < b->index_count && k < prims->count && sc_json_get(prims->items[k], "material")->integer == material) {
            decoded d = decode(&f, prims->items[k]);
            same = d.positions && d.normals && d.indices && d.vertices <= SC_GLB_MAX_VERTICES_16;
            for (uint32_t c = 0; same && c < d.corners && corner < b->index_count; c++, corner++) {
                uint32_t v = d.indices[c], w = b->indices[corner];
                same = v < d.vertices && memcmp(d.positions + 3 * v, b->positions + 3 * w, 12) == 0 &&
                       memcmp(d.normals + 3 * v, b->normals + 3 * w, 12) == 0;
            }
            release(&d);
            k++;
        }
        same = same && corner == b->index_count;
        mismatched += !same;
        CHECK(paint, "%s: %s is a %s paint as RealityKit makes it, culled", a->name, b->material.name,
              b->material.unlit ? "unlit" : b->material.metallic ? "metal" : "simple");
        CHECK(same, "%s: %s's triangles are the builder's, bit for bit", a->name, b->material.name);
    }
    CHECK(prims && k == prims->count && mismatched == 0 && sc_art_triangles(&art) == a->triangles,
          "%s: the primitives are the builder's %d paints in order (%d of %d primitives)", a->name, batches, k, prims ? prims->count : -1);
    // Provenance: the profile, the package, each role read with its recipe's pin; the root node's frame.
    const sc_json *extras = sc_json_get(sc_json_get(f.json, "asset"), "extras");
    const sc_json *recipes = extras ? sc_json_get(extras, "recipes") : NULL, *package = extras ? sc_json_get(extras, "package") : NULL;
    int listed = 0;
    for (int i = 0; recipes && i < roles.count; i++) {
        const char *id = NULL;
        if (!sc_package_recipe(pkg, roles.role[i], &id)) {
            continue;
        }
        const char *sha = NULL;
        sc_package_recipe_named(pkg, id, &sha);
        const sc_json *e = listed < recipes->count ? recipes->items[listed] : NULL;
        listed += e && strcmp(sc_json_get(e, "role")->string, roles.role[i]) == 0 && strcmp(sc_json_get(e, "id")->string, id) == 0 && sha &&
                  strcmp(sc_json_get(e, "sha256")->string, sha) == 0;
    }
    CHECK(extras && strcmp(sc_json_get(extras, "profile")->string, SC_GLB_PROFILE_PRIMITIVES) == 0 &&
              strcmp(sc_json_get(extras, "asset")->string, a->name) == 0 && package && strcmp(sc_json_get(package, "id")->string, "shapes") == 0 &&
              strcmp(sc_json_get(package, "digest")->string, sc_package_digest(pkg)) == 0 && sc_json_get(extras, "construction") &&
              !sc_json_get(extras, "library") && recipes && listed == recipes->count && listed == roles.count,
          "%s carries its provenance: profile, package and the %d roles it read", a->name, roles.count);
    const sc_json *root = sc_json_get(f.json, "nodes")->items[0];
    const sc_json *node_extras = sc_json_get(root, "extras");
    CHECK(node_extras && strcmp(sc_json_get(node_extras, "frame")->string, a->frame) == 0 && sc_json_get(node_extras, "about"),
          "%s: its root names its %s frame", a->name, a->frame);
    sc_art_free(&art);
    sc_glb_file_free(&f);
}

static void test_shapes_bake(void) {
    sc_package *pkg = load_package("shapes"), *field = load_package("field");
    if (!pkg || !field) {
        sc_package_free(pkg);
        sc_package_free(field);
        return;
    }
    char pin[65] = "";
    CHECK(swift_package_pin("shapes", pin) && strcmp(pin, sc_package_digest(pkg)) == 0, "SkinPins.swift pins the Shapes package as loaded: %s",
          sc_package_digest(pkg));
    sc_bake b, again;
    char error[512];
    CHECK(!sc_bake_field(pkg, &b, error, sizeof error) && strstr(error, "FieldConstruction"), "Shapes does not bake as Field: %s", error);
    CHECK(!sc_bake_shapes(field, &b, error, sizeof error) && strstr(error, "sc_bake_field"), "nor Field as Shapes: %s", error);
    bool baked = sc_bake_package(pkg, &b, error, sizeof error);
    CHECK(baked, "the Shapes package bakes: %s", error);
    if (!baked) {
        sc_package_free(pkg);
        sc_package_free(field);
        return;
    }
    static const char *const names[] = {"venue",        "board",         "cart-body",    "cart-wheel",   "cart-turret",
                                        "cart-barrel",  "prop-hot-dog",  "prop-bun",     "prop-mustard", "prop-ball",
                                        "prop-glove",   "prop-bat",      "prop-collectible-body", "prop-collectible-head",
                                        "prop-collectible-head-lit", "prop-collectible-face", "prop-phone", "wear", "chair-cushion",
                                        "chair-frame",  "wheelchair",    "wheelchair-wheels", "wheelchair-box"};
    const int listed_count = (int)(sizeof names / sizeof names[0]);
    bool listed = b.count == listed_count + 20;
    for (int i = 0; listed && i < listed_count; i++) {
        listed = strcmp(b.assets[i].name, names[i]) == 0;
    }
    for (int i = listed_count; listed && i < b.count; i++) {
        listed = strncmp(b.assets[i].name, "person-s-", 9) == 0;
    }
    CHECK(listed, "seventeen Revision 1 assets, the collectible's face, two chair parts, three wheelchair parts and twenty people, in order (%d)",
          b.count);
    for (int i = 0; i < 18 && i < b.count; i++) {
        if (strcmp(b.assets[i].name, "prop-collectible-face") != 0) {
            expect_art_file(pkg, &b.assets[i]);
        }
    }
    expect_collectible_face(pkg, baked_named(&b, "prop-collectible-face"), false, sc_recipe_rounded(pkg, "prop.collectible", NULL), 0.0f);
    // The people: stacked, on the shared skeleton and the hinges.
    const sc_json *people_roles = sc_json_get(sc_package_manifest(pkg), "roles");
    int people = 0;
    for (int r = 0; people_roles && r < people_roles->count; r++) {
        for (int i = 0; i < sc_person_count(pkg, people_roles->keys[r]); i++) {
            sc_person person;
            char who[64];
            if (sc_person_load(pkg, people_roles->keys[r], i, &person, error, sizeof error)) {
                snprintf(who, sizeof who, "person-%s", person.variant);
                expect_person_file(pkg, &person, baked_named(&b, who));
                people++;
            }
        }
    }
    CHECK(people == 20, "twenty Shapes people baked, %d", people);
    // Field's names keep Field's frames, so the runtime treats both skins alike.
    char path[1024];
    snprintf(path, sizeof path, "%s/Assets/field/assets.json", stadium_root);
    sc_json *field_manifest = sc_json_read_file(path, error, sizeof error);
    const sc_json *field_assets = field_manifest ? sc_json_get(field_manifest, "assets") : NULL;
    int shared = 0, same_frame = 0;
    for (int i = 0; field_assets && i < b.count; i++) {
        const sc_json *e = sc_json_get(field_assets, b.assets[i].name);
        if (e) {
            shared++;
            same_frame += strcmp(sc_json_get(e, "frame")->string, b.assets[i].frame) == 0;
        }
    }
    // The glove hangs from another point (the grip, not the wrist), so it has its own frame.
    CHECK(field_assets && shared == 20 && same_frame == shared - 1 && strcmp(baked_named(&b, "prop-glove")->frame, "grip") == 0,
          "the %d files Field also has keep its frames, but the glove's (%d same)", shared, same_frame);
    sc_json_free(field_manifest);
    // The board's root: Field's placement, in front of the board.
    sc_glb_file f;
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    sc_glb_trs place = sc_bake_board_placement(&p);
    const sc_baked *board = baked_named(&b, "board");
    if (board && sc_glb_read(board->data, board->size, &f, error, sizeof error)) {
        const sc_json *root = sc_json_get(f.json, "nodes")->items[0];
        const sc_json *t = sc_json_get(root, "translation"), *r = sc_json_get(root, "rotation");
        bool placed = t && r;
        for (int k = 0; placed && k < 3; k++) {
            placed = (float)t->items[k]->number == place.translation[k];
        }
        for (int k = 0; placed && k < 4; k++) {
            placed = (float)r->items[k]->number == place.rotation[k];
        }
        CHECK(placed, "the board's root places it where Field's does");
        sc_glb_file_free(&f);
    }
    // The supports: near only, in SimpleMaterial's paint, the chair a unit box in the seat support's colours.
    static const struct {
        const char *name, *paint;
        double srgb[3];
    } supports[] = {{"chair-cushion", "cushion", {0.98, 0.7, 0.1}}, {"chair-frame", "frame", {0.08, 0.1, 0.22}},
                    {"wheelchair", "frame", {0.96, 0.96, 0.98}},  {"wheelchair-wheels", "tyre", {0.08, 0.1, 0.22}},
                    {"wheelchair-box", "frame", {0.96, 0.96, 0.98}}};
    for (size_t i = 0; i < sizeof supports / sizeof supports[0]; i++) {
        const sc_baked *s = baked_named(&b, supports[i].name);
        bool ok = s && sc_glb_read(s->data, s->size, &f, error, sizeof error);
        if (!ok) {
            CHECK(false, "%s reads back", supports[i].name);
            continue;
        }
        const sc_json *meshes = sc_json_get(f.json, "meshes"), *materials = sc_json_get(f.json, "materials");
        const sc_json *extras = sc_json_get(sc_json_get(f.json, "asset"), "extras");
        bool found = false, matte = materials && materials->count > 0;
        for (int m = 0; materials && m < materials->count; m++) {
            const sc_json *mat = materials->items[m], *srgb = sc_json_get(sc_json_get(mat, "extras"), "srgb");
            const sc_json *rough = sc_json_get(sc_json_get(mat, "pbrMetallicRoughness"), "roughnessFactor");
            matte = matte && rough && rough->number == 0 && !sc_json_get(mat, "doubleSided");
            if (strcmp(sc_json_get(mat, "name")->string, supports[i].paint) == 0) {
                found = srgb->items[0]->number == supports[i].srgb[0] && srgb->items[1]->number == supports[i].srgb[1] &&
                        srgb->items[2]->number == supports[i].srgb[2];
            }
        }
        CHECK(meshes && meshes->count == 1 && found && matte && strcmp(sc_json_get(extras, "profile")->string, SC_GLB_PROFILE_SUPPORT) == 0 &&
                  (strncmp(supports[i].name, "chair", 5) != 0 || s->vertices == 24),
              "%s: one near mesh, its %s the package's, roughness 0 and culled as Shapes' people are drawn", supports[i].name, supports[i].paint);
        sc_glb_file_free(&f);
    }
    // Deterministic, and committed.
    CHECK(sc_bake_package(pkg, &again, error, sizeof error), "a second bake");
    bool same = again.count == b.count && strcmp(again.manifest, b.manifest) == 0;
    for (int i = 0; same && i < b.count; i++) {
        same = again.assets[i].size == b.assets[i].size && memcmp(again.assets[i].data, b.assets[i].data, b.assets[i].size) == 0;
    }
    CHECK(same, "baking twice gives the same bytes");
    sc_bake_free(&again);
    sc_bake_check c;
    snprintf(path, sizeof path, "%s/Assets/shapes", stadium_root);
    sc_bake_compare(&b, path, STADIUM_BAKE_TOLERANCE, &c);
    CHECK(c.different == 0 && c.missing == 0 && c.extra == 0,
          "Apps/Stadium/Assets/shapes is not the bake of the Shapes package; rebake it with\n"
          "  build/stadium-bake Apps/Stadium/Sources/StadiumKit/Resources/Skins/shapes Apps/Stadium/Assets/shapes\n%s",
          c.report);
    unsigned total = 0;
    for (int i = 0; i < b.count; i++) {
        total += (unsigned)b.assets[i].size;
    }
    printf("  shapes: %d files, %u bytes\n", b.count, total);
    sc_bake_free(&b);
    sc_package_free(pkg);
    sc_package_free(field);
}

// MARK: Ports

static void test_shapes_ports(void) {
    static const swift_pin pins[] = {
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func material(_ paint: Paint) -> SimpleMaterial {",
         "033c737b0815526ad06ce68f5ab4286c71de5566d0f6990524c82587f17571bb"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func box(",
         "97aafd4cc1c4ae91684bd48709772f737dfb0b129d8cc38a97634f1faec467f8"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func lay(",
         "d9ad2797cee114738e0752876af4f1c91a93873d7e205c043385e9e89c7f8adc"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private static func colour(",
         "ffcb8f06c6f14438673603384bef6c9df273b90a573f4b3af9a7890ddc0cd252"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func rebuild(",
         "b9fa0ce87ba113364cb63913e316f25fc45bc1f45e26a20506641503c06d511b"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func route(",
         "a7c0e32fd077924380bb1bb591fc1bb934ddd7fcca51bfa3ac9c44e97ddd4dff"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func boundary(",
         "aedaadb54e959f230cce7216bae91668b86a9882fe0dc6ad2fe1113c940c6e6f"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func seating(",
         "7ba4d744df3b5baad26cafcdf77bd608241c6a6016f1cc95d3611856b31230d1"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func board(",
         "e9dfe7533e728a08067aadbf44def02dd6248096fa1d2ee9e8e2fffc63f1eb6a"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func identity(",
         "9af299b5acb2ac230fb87454eeb6b41df43c5e54d00461cbd9ff875ee94c3889"},
        {"Sources/StadiumKit/Views/VenueScene.swift", "    private func mirrorWear(",
         "469a30d239ccd7481850af3776eec28dc4c4f2d0650238b874d2d41b584867ee"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    static func colour(_ p: Paint)",
         "9ae4977f256a6f66984db4d100f4827eb0fc61bea341df804ed127fa56c578eb"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    static let primer",
         "3cfbeebd2367b69df1da98e6057150f0d1335da2daa7a9e36253ee313b52738d"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private static func box(",
         "271fc4f2a2506a7f190de19b1af6b505f28ad027e1f9b24b92d44b275a1e3fae"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private static func ball(",
         "adbfececedc8a6773bde48eeaf4d0304bb6ba3d720fdcd1ef1b4baf73ce12ca9"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    static func tree(",
         "a1426c35ae61540be8797ca6f9a55703c85e9288abeae2da4811707da99fed0c"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    static let bark",
         "ce5e2842c3b43eda54b2cd14d6f713d2ce2d99178b5597d7effa7a883c2650d2"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    static let leaves",
         "b7a271ccbd313649b6f99a8dee4968ee1e3396a1a0061d99eb1aa128def9e689"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    static let ride: Float",
         "255fe47e1c27d43ddf7a838355ac40abe42833cceb4ca48bf19cdc5e43514500"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private static func bullpenCart(",
         "0180143f8c67fbc878456e44e821a816265db8a2314c4a145b6d864a440dfe5d"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    func build(game: StadiumGame, context: PortraitContext) {",
         "dcca9f3a821843567865a1dbf341fe604e740ad315d4121cebf80cd52da14e87"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    func mirror(game: StadiumGame, snapshot s: StadiumSnapshot",
         "fb82c9ef08f357554cf5ccffd639ff93db16f8c1fe82ed55468da02450c2c7cd"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private func mirrorCartLook(",
         "ceb5376afdd3fec4269c3015359874b52a2867e4e1abba4dcca32e62318cbf95"},
        {"Sources/StadiumKit/Views/StadiumScene.swift", "    private func mirrorPropLook(",
         "6bcd28dd524acaa6c941007ebd8af2852e0407ca5aef81ef65be18bdb183a00f"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func material(_ paint: Paint) -> SimpleMaterial {",
         "86da3d2838df5d19520941f6ff5f9e8776cb8925ee9d09713284cbe39d6a03f7"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func collectibleBase(",
         "0fac0001d2ea71da16ce7646c42b182efbfc16da006a69fe3cde40d1f6c405d6"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func itemModel(",
         "02ff614124d98314e0a4f3eca61b5290ea422702853bb0ae955b7734423fa4d6"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    static let headParts",
         "20356cf7659748e838e5c734746f2797eaa67b0bb509e121538f66fcca46c8ac"},
        {"Sources/StadiumKit/Model/Trees.swift", "    static let wallBehind",
         "c4b133e68f4e1d3f4a4a58459c663e8a3a0cc71655d8dc76b0925c50d1c757b4"},
        {"Sources/StadiumKit/Model/Trees.swift", "    static func gardenTrees(",
         "731ce409be0ca9da3095e27c02d44ab7bc8f4f8f2e61459d5a357d4cd7f6a5ac"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func scene(x: Double",
         "36c087b734044d82a5a514a2654e7764cab7d91b003ba631a9e06c07a79ebca4"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func orientation(headingTurns: Double)",
         "8119d4169a80303ba355bd1da865127e45bdabec802dd57cd64eacaecfb6404e"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func heading(dx: Double",
         "3b01fed8d9b89c0aa9f24bd868ef38da875d56d534b2564a16557f16cff8ce46"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static let mound",
         "481edc923e64205e84cba421eae8e1658f64e93acea77dd45edb2b3cafcd41bc"},
        {"Sources/StadiumKit/Model/Cameras.swift", "    static func jumbotronHeading(",
         "4004c54d7ea37dd205186d54c4f08ff32026ac25c3c4b2088a6bb0dbce55af06"},
        {"Sources/StadiumKit/Model/CrewShot.swift", "    func lit(_ k: Double)",
         "61b4ed5fa4efa501828a61eb8b2f581507ac74685335125b04b870fc1ca4f39e"},
        {"Sources/StadiumKit/Model/CrewShot.swift", "enum Look {",
         "2c482bc02968320f19776e6c6a59b0b28e37d92c409ba232b3f80fb28a2152be"},
        {"Sources/StadiumKit/Model/BallShot.swift", "    static let white",
         "d96d5dee18d9f35c73563a7e320a7841e6d158a7178dbb587f54dec8b1bf2fe5"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "struct ConstructedStyle",
         "0c6c681c44049a8386bfa0ad0facc80ebfd1145215b062393709b1d2b249cc45"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    var items: ItemArt {",
         "6e46888b15cc06f63c9e1d4b595ad6485f1168dd61325fccd5d0169e32e080da"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    func supportLook(",
         "36774ae8cfd2d2977ac198593befb30bc8307329f5eaa3917be75ed7057a7a50"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    func support(_ d: PersonDepiction)",
         "7641e84380712752f8d740d1523d028bbd416e670fb1d2a6f6ee45a9327fc1d7"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func pivot(",
         "897f96b9205fab01d273044a427122e0b550cf9326bb3573860482177c7030fd"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func model(style: SkinStyle",
         "077e4867b9b825102d5bea690e590cf64a6eef95f9a2c07c878c8e30c5339126"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func art(_ skin: ResolvedSkin?)",
         "9ceb392aeb905962024963bc8b448df2f7b5572e7075c06705ab9caf0b9b3f68"},
        {"Sources/StadiumKit/Figures/DeliveryArt.swift", "    func parts(_ item: ItemKind)",
         "ecab5b1b7c25b3071e3bbea2eafb81c5b2bd872ff7307f0e66eb942bce58a4b3"},
        {"Sources/StadiumKit/Figures/SupportArt.swift", "    static func parts(_ d: PersonDepiction",
         "1e9e4eda6036fff18d57859ba5ff56c153b6597a7adaf319d1f631d2d688eaad"},
        {"Sources/StadiumKit/Figures/SupportArt.swift", "    static func chair(",
         "ada75f15c783dbb5c8915569eddf761c3792292211b8ccd190d1c02b81d51476"},
        {"Sources/StadiumKit/Figures/MeshBuilder.swift", "    static let sphere",
         "d8cf2a0f71f4f946fcfef27cddebab2cada3fcd5d10a1707d559cde230594a3a"},
        {"Sources/StadiumKit/Figures/MeshBuilder.swift", "    static let box",
         "18530939bc8a42f43535aca9bd50794c26b36a143010d294727738673f2d8206"},
        {"Sources/StadiumKit/Figures/MeshBuilder.swift", "    static func makeSphere(",
         "4bce92f07942ed97120e162b0331e5c1f7cd6af852880f78398a997b5c08a875"},
        {"Sources/StadiumKit/Figures/MeshBuilder.swift", "    static func makeBox(",
         "49fe137f24801a551045fd283cc816b71d263897be72fe66b287e665d3d9a7a0"},
        {"Sources/StadiumKit/Figures/MeshBuilder.swift", "    static func batches(_ model: FigureModel",
         "9f8e97cf0ac5e75b58d2e65d872112e460a9a1361c8294642d9cb63e8e6f1a35"},
        {"Sources/StadiumKit/Figures/MeshBuilder.swift", "    static func append(polygon points:",
         "e4dd23cedee5dc76376d76acce776e3f0f208b2137e694575e08b0eba25c3090"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static func unit(",
         "5dfbe4485ccab3a1fced814b3a72841bf742a29c00faef91faeee224d13e905d"},
        {"Sources/StadiumKit/Presentation/FieldCast.swift", "    static let worldBall",
         "ad2109983a1f44e701e46fb89c77858c5841e18fae0a3e40f90e5d0b37a89d5e"},
        {"Sources/StadiumKit/Presentation/FieldCast.swift", "    func equipment(",
         "48dd44a2ea8062574fce2ecb4a70c25b3164b6e2eb5a621b6a601356536e703a"},
        {"Sources/StadiumKit/Presentation/Wear.swift", "    static let fieldEdge",
         "de17f0ea67523461ed835ef9994897c800b1124144db14dd0a3c31018883f387"},
        {"Sources/StadiumKit/Presentation/Wear.swift", "    static func paint(",
         "1b7f212d2a5e529811696cfec539763fe4804f31d1540a0fb312584f1420f935"},
        {"Sources/StadiumKit/Skin/SkinRecipe.swift", "    func string(_ key: String",
         "0d4e88cb763c0822d9cf0e831367658ea81be3656ab2e011513d7b7ec978d146"},
        {"Sources/StadiumKit/Skin/SkinRecipe.swift", "    func color(_ key: String",
         "737050775c95b73023d4a9e6e37168b1627a0a0ffa27be9ff21573b59e22d5d5"},
        {"Sources/StadiumKit/Skin/SkinRecipe.swift", "    static func paint(_ value: JSONValue?)",
         "2ff661392743ffd55d8635d750ee96b6c358dc902d69de0a72d566348efac243"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
}

void test_shapes(void) {
    test_primitives();
    test_venue();
    test_board();
    test_cart();
    test_props();
    test_supports();
    test_wear_quads();
    test_shapes_bake();
    test_shapes_ports();
}
