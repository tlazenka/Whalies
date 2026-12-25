// Parts the runtime places, against the geometry the app draws.
//
// Seating: for the shipped layout's parameters and a battery of occupied seats, the seating rebuilt piece by piece from
// the library's list (fc_seating_pieces, fc_build_seat_piece) is fc_build_seating bit for bit, and the five parts moved
// by their placements are fc_build_seating triangle by triangle, within float rounding.
//
// Wear: TurfWear's stages, FieldGeometry.wear's seeds and open sides, on the reference patch wear.glb carries.
//
// Wheelchair: for every Field spectator as its occupant, at a range of head heights and poses, the wheels and casters
// stand on one surface and the feet rest on the footplate (PersonTests), and the three parts moved by their placements
// are SupportArt.wheelchair's parts as MeshBuilder tessellates them, near and distant, vertex by vertex.
//
// Ports: the Swift that wheelchair.c and wear.c follow, pinned function by function, so a change there fails here
// until it is ported (no Swift runs on Linux to compare against).

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "swift_source.h"
#include "stadium/bake.h"
#include "stadium/people.h"
#include "stadium/places.h"

extern const char *stadium_root;

static uint64_t places_state = 0x9e3779b97f4a7c15ULL;
static float uniform(float lo, float hi) {
    places_state = places_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return lo + (hi - lo) * (float)((places_state >> 40) & 0xFFFFFF) / (float)0x1000000;
}

static sc_package *field_package(void) {
    char dir[1024], error[256];
    snprintf(dir, sizeof dir, "%s/Sources/StadiumKit/Resources/Skins/field", stadium_root);
    sc_package *p = sc_package_load(dir, error, sizeof error);
    CHECK(p != NULL, "the Field package loads: %s", error);
    return p;
}

/// Whether two meshes hold the same triangles, slot by slot, bit for bit.
static bool same_mesh(const fc_mesh *a, const fc_mesh *b, char *why, size_t size) {
    for (int s = 0; s < fc_slot_count(); s++) {
        uint32_t va = fc_mesh_vertex_count(a, s), vb = fc_mesh_vertex_count(b, s);
        uint32_t ia = fc_mesh_index_count(a, s), ib = fc_mesh_index_count(b, s);
        if (va != vb || ia != ib) {
            snprintf(why, size, "slot %s: %u/%u vertices, %u/%u indices", fc_slot_name(s), va, vb, ia, ib);
            return false;
        }
        if (va && (memcmp(fc_mesh_positions(a, s), fc_mesh_positions(b, s), sizeof(float) * 3 * va) != 0 ||
                   memcmp(fc_mesh_normals(a, s), fc_mesh_normals(b, s), sizeof(float) * 3 * va) != 0)) {
            snprintf(why, size, "slot %s: vertices differ", fc_slot_name(s));
            return false;
        }
        if (ia && memcmp(fc_mesh_indices(a, s), fc_mesh_indices(b, s), sizeof(uint32_t) * ia) != 0) {
            snprintf(why, size, "slot %s: indices differ", fc_slot_name(s));
            return false;
        }
    }
    return true;
}

/// How far placed parts lie from a library mesh, slot by slot in order.
typedef struct fit {
    double position, normal, part_normal[SC_SEAT_PARTS];
    long triangles;
    bool aligned;
    char why[160];
} fit;

static void placed_against(const fc_mesh *library, const sc_placement *placed, int n, fc_mesh *const *parts, fit *out) {
    memset(out, 0, sizeof *out);
    out->aligned = true;
    for (int s = 0; s < fc_slot_count(); s++) {
        const float *lp = fc_mesh_positions(library, s), *ln = fc_mesh_normals(library, s);
        const uint32_t *li = fc_mesh_indices(library, s);
        uint32_t lt = fc_mesh_index_count(library, s) / 3, cursor = 0;
        for (int k = 0; k < n && out->aligned; k++) {
            const fc_mesh *m = parts[placed[k].part];
            const float *pp = fc_mesh_positions(m, s), *pn = fc_mesh_normals(m, s);
            const uint32_t *pi = fc_mesh_indices(m, s);
            uint32_t pt = fc_mesh_index_count(m, s) / 3;
            for (uint32_t t = 0; t < pt; t++, cursor++) {
                if (cursor >= lt) {
                    snprintf(out->why, sizeof out->why, "slot %s: more placed triangles than the library's %u", fc_slot_name(s), lt);
                    out->aligned = false;
                    break;
                }
                for (int c = 0; c < 3; c++) {
                    double q[3], g[3];
                    sc_place_point(&placed[k].trs, pp + 3 * pi[3 * t + c], q);
                    sc_place_normal(&placed[k].trs, pn + 3 * pi[3 * t + c], g);
                    const float *want = lp + 3 * li[3 * cursor + c], *wn = ln + 3 * li[3 * cursor + c];
                    for (int i = 0; i < 3; i++) {
                        out->position = fmax(out->position, fabs(q[i] - want[i]));
                        out->normal = fmax(out->normal, fabs(g[i] - wn[i]));
                        if (placed[k].part < SC_SEAT_PARTS) {
                            out->part_normal[placed[k].part] = fmax(out->part_normal[placed[k].part], fabs(g[i] - wn[i]));
                        }
                    }
                }
                out->triangles++;
            }
        }
        if (out->aligned && cursor != lt) {
            snprintf(out->why, sizeof out->why, "slot %s: %u placed triangles, the library has %u", fc_slot_name(s), cursor, lt);
            out->aligned = false;
        }
    }
}

typedef struct layout_shape {
    int rows, seats;
    float radius[3], floor[3], start, cx, cz, pitch;
} layout_shape;

static layout_shape shape_of(const fc_params *q) {
    layout_shape l;
    l.rows = (int)fc_params_get(q, "rows", 3);
    for (int i = 0; i < l.rows && i < 3; i++) {
        char key[32];
        snprintf(key, sizeof key, "row%d.radius", i);
        l.radius[i] = (float)fc_params_get(q, key, 70);
        snprintf(key, sizeof key, "row%d.floor", i);
        l.floor[i] = (float)fc_params_get(q, key, 2);
    }
    l.seats = (int)fc_params_get(q, "seats", 64);
    l.start = (float)fc_params_get(q, "start", 0.5);
    l.cx = (float)fc_params_get(q, "field.cx", 0);
    l.cz = (float)fc_params_get(q, "field.cz", 45);
    l.pitch = (float)fc_params_get(q, "seat.pitch", 0.62);
    return l;
}

/// A seat point on a row at an arc position, as the library reads it back.
static fc_seat seat_at(const layout_shape *l, int row, float arc, float off, float contact, int kind) {
    float length = 2 * 3.14159265358979f * l->radius[row];
    float a = (l->start - arc / length) * 2 * 3.14159265358979f;
    float r = l->radius[row] + off;
    fc_seat s = {l->cx + r * sinf(a), l->floor[row], l->cz + r * cosf(a), 0, contact, kind};
    return s;
}

/// Occupied seats like a session's: members on logical seats with companions a pitch or two away, the accessible
/// bays' wheelchair users, children on high contacts, some off their row's floor or radius, and some crowded together.
static int battery_layout(const layout_shape *l, int which, fc_seat *out, int cap) {
    int n = 0;
    if (which == 0) {
        return 0;
    }
    int groups = 1 + (int)uniform(0, 40);
    for (int g = 0; g < groups && n < cap; g++) {
        int row = (int)uniform(0, (float)l->rows);
        float length = 2 * 3.14159265358979f * l->radius[row], seatPitch = length / l->seats;
        int seat = (int)uniform(0, (float)l->seats);
        float centre = seat * seatPitch + (uniform(0, 1) < 0.3f ? uniform(-1.5f, 1.5f) : 0);
        bool bay = row == 0 && (seat == 6 || seat == 38) && uniform(0, 1) < 0.7f;
        int members = 1 + (int)uniform(0, 4);
        for (int k = 0; k < members && n < cap; k++) {
            float arc = centre + (k == 0 ? 0 : (k % 2 ? 1 : -1) * ((k + 1) / 2) * l->pitch * uniform(0.95f, 1.6f));
            float contact = uniform(0, 1) < 0.25f ? uniform(0.56f, 0.82f) : uniform(0.44f, 0.55f);
            if (uniform(0, 1) < 0.05f) {
                contact = 0;
            }
            int kind = bay && k == 0 ? 2 : 1;
            float off = uniform(0, 1) < 0.1f ? uniform(-0.4f, 0.4f) : uniform(-0.02f, 0.02f);
            fc_seat s = seat_at(l, row, arc, off, contact, kind);
            if (uniform(0, 1) < 0.04f) {
                s.floor += uniform(0, 1) < 0.5f ? 0.8f : -0.3f;
            }
            out[n++] = s;
        }
    }
    return n;
}

static void test_seating(void) {
    sc_package *pkg = field_package();
    if (!pkg) {
        return;
    }
    fc_params *venue = sc_bake_venue_parameters(pkg);
    layout_shape l = shape_of(venue);
    fc_mesh *parts[SC_SEAT_PARTS];
    for (int k = 0; k < SC_SEAT_PARTS; k++) {
        parts[k] = fc_mesh_create();
        sc_seat_part_build(k, parts[k]);
        CHECK(fc_mesh_triangle_total(parts[k]) > 0, "%s has triangles", sc_seat_part_names[k]);
    }
    CHECK(fc_mesh_triangle_total(parts[SC_SEAT_CHAIR]) <= 56 && fc_mesh_triangle_total(parts[SC_SEAT_BRACKET]) <= 20,
          "the Field seat shell and shared bracket fit their original triangle budgets");
    CHECK(fc_mesh_index_count(parts[SC_SEAT_CHAIR], FC_SLOT_HOME) && fc_mesh_index_count(parts[SC_SEAT_CHAIR], FC_SLOT_HOME_ACCENT),
          "the seat crest carries the two home colours");
    for (int k = SC_SEAT_BOOSTER; k <= SC_SEAT_STEP; k++) {
        float lo[3], hi[3];
        CHECK(fc_mesh_bounds(parts[k], FC_SLOT_SEAT_BRACKET, lo, hi) && fabsf(lo[1]) < 1e-6f &&
              fc_mesh_bounds(parts[k], k == SC_SEAT_STEP ? FC_SLOT_HOME : FC_SLOT_SEAT, lo, hi) && fabsf(hi[1] - 1) < 1e-6f,
              "%s scales from its base to the fitted contact", sc_seat_part_names[k]);
    }
    // The parameters a front end keeps instead of the package give the same seating.
    sc_json *kept = sc_seating_parameters_json(venue);
    char *text = sc_json_write(kept);
    sc_json *read = sc_json_parse(text, strlen(text), NULL, 0);
    fc_params *again = sc_seating_parameters(read);
    CHECK(again != NULL && sc_json_get(kept, "bay1.seat") && sc_json_get(kept, "row2.floor") && !sc_json_get(kept, "board.x"),
          "the seating's parameters: %s", text);

    fc_mesh *library = fc_mesh_create(), *drawn = fc_mesh_create(), *kept_drawn = fc_mesh_create();
    enum { CAP = 512 };
    fc_seat *seats = malloc(sizeof(fc_seat) * CAP);
    int capacity = 1 << 14;
    sc_placement *placed = malloc(sizeof(sc_placement) * (size_t)capacity);
    int layouts = 0, exact = 0, aligned = 0, counts[SC_SEAT_PARTS] = {0};
    long triangles = 0;
    double worst_position = 0, worst_normal = 0, part_worst[SC_SEAT_PARTS] = {0};
    for (int which = 0; which < 160; which++) {
        int n = battery_layout(&l, which, seats, CAP);
        fc_mesh_clear(library);
        fc_mesh_clear(drawn);
        fc_build_seating(library, venue, seats, n);
        sc_seating_draw(drawn, venue, seats, n);
        layouts++;
        char why[160] = "";
        bool same = same_mesh(library, drawn, why, sizeof why);
        exact += same;
        CHECK(same, "layout %d (%d occupied): the seating rebuilt from its parts is fc_build_seating: %s", which, n, why);
        if (which % 16 == 0 && again) {
            fc_mesh_clear(kept_drawn);
            sc_seating_draw(kept_drawn, again, seats, n);
            CHECK(same_mesh(library, kept_drawn, why, sizeof why), "layout %d from the kept parameters: %s", which, why);
        }
        int placements = sc_seating_place(venue, seats, n, placed, capacity);
        CHECK(placements <= capacity, "layout %d: %d placements fit", which, placements);
        for (int k = 0; k < placements && k < capacity; k++) {
            counts[placed[k].part]++;
        }
        fit f;
        placed_against(library, placed, placements < capacity ? placements : capacity, parts, &f);
        aligned += f.aligned;
        CHECK(f.aligned, "layout %d: the placed parts follow fc_build_seating's triangles: %s", which, f.why);
        // Float rounding at 70 to 80 m from the origin, where floats lie 7.6 um apart. The library takes the seat-end
        // plate's normal from two points 1 cm apart out there, so its own plate normals are off by up to about 1e-3;
        // the part, built at the origin, is the truer of the two.
        bool normals = true;
        for (int k = 0; k < SC_SEAT_PARTS; k++) {
            normals = normals && f.part_normal[k] < (k == SC_SEAT_END_PLATE ? 2e-3 : 1e-6);
        }
        CHECK(f.position < 2e-5 && normals, "layout %d: placed parts within %.2g m and %.2g of the library's", which, f.position, f.normal);
        for (int k = 0; k < SC_SEAT_PARTS; k++) {
            part_worst[k] = fmax(part_worst[k], f.part_normal[k]);
        }
        worst_position = fmax(worst_position, f.position);
        worst_normal = fmax(worst_normal, f.normal);
        triangles += f.triangles;
    }
    printf("  seating: %d layouts, %d bit for bit, %d placed alike (%ld triangles; worst %.3g m, normals %.3g); parts placed: "
           "%d chairs, %d boosters, %d steps, %d brackets, %d plates\n",
           layouts, exact, aligned, triangles, worst_position, worst_normal, counts[0], counts[1], counts[2], counts[3], counts[4]);
    printf("  normals by part: %.3g %.3g %.3g %.3g %.3g\n", part_worst[0], part_worst[1], part_worst[2], part_worst[3], part_worst[4]);
    CHECK(counts[SC_SEAT_BOOSTER] > 0 && counts[SC_SEAT_STEP] > 0 && counts[SC_SEAT_END_PLATE] > 0, "the battery places every part");

    free(seats);
    free(placed);
    fc_mesh_destroy(library);
    fc_mesh_destroy(drawn);
    fc_mesh_destroy(kept_drawn);
    for (int k = 0; k < SC_SEAT_PARTS; k++) {
        fc_mesh_destroy(parts[k]);
    }
    if (again) {
        fc_params_destroy(again);
    }
    sc_json_free(read);
    free(text);
    sc_json_free(kept);
    fc_params_destroy(venue);
    sc_package_free(pkg);
}

/// The largest gap between placed batches and the app's, which must hold the same vertices in the same order.
static bool batches_against(const sc_person_batches *want, const sc_person_batches *got, const sc_glb_trs *t, double *position,
                            double *normal) {
    if (want->count != got->count) {
        return false;
    }
    for (int i = 0; i < want->count; i++) {
        const sc_person_batch *a = &want->batch[i], *b = &got->batch[i];
        if (a->paint != b->paint || a->vertex_count != b->vertex_count || a->index_count != b->index_count ||
            memcmp(a->indices, b->indices, sizeof(uint32_t) * a->index_count) != 0) {
            return false;
        }
        for (uint32_t v = 0; v < a->vertex_count; v++) {
            double q[3], g[3];
            sc_place_point(t, b->positions + 3 * v, q);
            sc_place_normal(t, b->normals + 3 * v, g);
            for (int k = 0; k < 3; k++) {
                *position = fmax(*position, fabs(q[k] - a->positions[3 * v + k]));
                *normal = fmax(*normal, fabs(g[k] - a->normals[3 * v + k]));
            }
        }
    }
    return true;
}

static void test_wheelchair(void) {
    sc_package *pkg = field_package();
    if (!pkg) {
        return;
    }
    // The assets, near and distant.
    fc_part asset_parts[SC_WHEELCHAIR_PARTS][16];
    int asset_count[SC_WHEELCHAIR_PARTS];
    sc_person_batches assets[SC_WHEELCHAIR_PARTS][2];
    memset(assets, 0, sizeof assets);
    for (int k = 0; k < SC_WHEELCHAIR_PARTS; k++) {
        asset_count[k] = sc_wheelchair_asset_parts(k, true, asset_parts[k], 16);
        CHECK(asset_count[k] == (k == SC_WHEELCHAIR_CHAIR ? 4 : k == SC_WHEELCHAIR_WHEELS ? 6 : 1), "%s: %d parts", sc_wheelchair_part_names[k],
              asset_count[k]);
        for (int far = 0; far < 2; far++) {
            sc_person_tessellate(asset_parts[k], asset_count[k], NULL, far, &assets[k][far]);
        }
    }
    // The accepted head height above the row floor, which seats every spectator; the battery also tries others.
    sc_stadium_parameters game;
    sc_stadium_parameters_default(&game);
    float accepted = (float)sc_fixed_to_double(game.stands.head_height);
    const sc_json *roles = sc_json_get(sc_package_manifest(pkg), "roles");
    int occupants = 0, poses = 0, decks = 0, aligned = 0;
    double worst = 0, worst_normal = 0;
    for (int r = 0; roles && r < roles->count; r++) {
        if (strncmp(roles->keys[r], "spectator.", 10) != 0) {
            continue;
        }
        for (int i = 0; i < sc_person_count(pkg, roles->keys[r]); i++) {
            sc_person person;
            char error[256];
            if (!sc_person_load(pkg, roles->keys[r], i, &person, error, sizeof error)) {
                CHECK(false, "%s %d: %s", roles->keys[r], i, error);
                continue;
            }
            occupants++;
            const fc_figure_build *b = &person.build;
            for (int trial = 0; trial < 24; trial++) {
                static const int kinds[] = {FC_POSE_SEATED, FC_POSE_REQUEST, FC_POSE_RECEIVING, FC_POSE_STRUCK, FC_POSE_PHONE};
                fc_skeleton s;
                bool app = trial < 5;
                fc_figure_seated(b, kinds[trial % 5], app ? accepted : uniform(0.9f, 1.5f), NULL, NULL, &s);
                fc_figure_support_feet(b, SC_WHEELCHAIR_SEAT, &s);
                poses++;
                fc_part parts[32];
                int asset_of[32];
                int n = sc_wheelchair_parts(b, &s, true, parts, asset_of, 32);
                // PersonTests: a mobility device, its wheels and casters on one surface and the feet on the footplate.
                float surface = fmaxf(-s.seatHeight, -SC_WHEELCHAIR_SEAT), footplate = sc_wheelchair_footplate(b, &s);
                int contacts = 0;
                bool level = true, deck = false;
                for (int k = 0; k < n; k++) {
                    if (strcmp(parts[k].name, "wheel") == 0 || strcmp(parts[k].name, "caster") == 0) {
                        contacts++;
                        level = level && fabsf(parts[k].centre[1] - parts[k].radii[1] - surface) < 1e-4f;
                    }
                    deck = deck || strcmp(parts[k].name, "deck") == 0;
                }
                decks += deck;
                CHECK(contacts == 4 && level, "%s: wheels and casters on the surface", person.variant);
                CHECK(!app || (s.planted && footplate > surface && s.toes[0][1] >= footplate - 1e-4f && s.toes[1][1] >= footplate - 1e-4f),
                      "%s: the feet rest on the footplate", person.variant);
                CHECK(n == (deck ? 16 : 15), "%s: SupportArt's parts (%d)", person.variant, n);
                // The placed assets are the app's parts.
                sc_placement placed[16];
                int m = sc_wheelchair_place(b, &s, placed, 16);
                CHECK(m == (deck ? 8 : 7), "%s: %d placements", person.variant, m);
                bool fits = m <= 16;
                int box = 0;
                for (int k = 0; k < m && k < 16 && fits; k++) {
                    int a = placed[k].part;
                    fc_part group[16];
                    int g = 0;
                    if (a == SC_WHEELCHAIR_BOX) {
                        // The box's turn among the app's boxes, in order.
                        int seen = 0;
                        for (int j = 0; j < n; j++) {
                            if (asset_of[j] == SC_WHEELCHAIR_BOX && seen++ == box) {
                                group[g++] = parts[j];
                                break;
                            }
                        }
                        box++;
                    } else {
                        for (int j = 0; j < n && g < 16; j++) {
                            if (asset_of[j] == a) {
                                group[g++] = parts[j];
                            }
                        }
                    }
                    for (int far = 0; far < 2; far++) {
                        sc_person_batches want = {0};
                        sc_person_tessellate(group, g, NULL, far, &want);
                        fits = fits && batches_against(&want, &assets[a][far], &placed[k].trs, &worst, &worst_normal);
                        sc_person_batches_free(&want);
                    }
                }
                aligned += fits;
                CHECK(fits, "%s: the placed parts hold the app's vertices in its order", person.variant);
            }
        }
    }
    CHECK(worst < 1e-6 && worst_normal < 1e-6, "the placed wheelchair within %.3g m and %.3g of the app's", worst, worst_normal);
    CHECK(occupants >= 10 && decks > 0 && decks < poses, "every spectator sits in it, with and without a deck (%d occupants, %d of %d decks)",
          occupants, decks, poses);
    printf("  wheelchair: %d occupants, %d poses (%d on a deck), %d placed alike; worst %.3g m, normals %.3g\n", occupants, poses, decks,
           aligned, worst, worst_normal);
    for (int k = 0; k < SC_WHEELCHAIR_PARTS; k++) {
        sc_person_batches_free(&assets[k][0]);
        sc_person_batches_free(&assets[k][1]);
    }
    sc_package_free(pkg);
}

static void test_wear(void) {
    static const uint8_t levels[] = {0, 1, 80, 81, 180, 181, 255};
    static const int stages[] = {0, 1, 1, 2, 2, 3, 3};
    for (size_t i = 0; i < sizeof levels; i++) {
        CHECK(sc_wear_stage(levels[i]) == stages[i], "level %d is stage %d", levels[i], stages[i]);
    }
    // FieldGeometry.wear's seed, worked in Python from the Swift expression (64-bit wrapping, the low 32 bits kept).
    static const struct {
        int32_t x, z;
        uint32_t seed;
    } seeds[] = {{0, 0, 0u},           {1, 0, 73856093u},         {0, 1, 19349663u},
                 {1, 1, 88192194u},    {-1, 0, 4221111203u},      {-5, 7, 3790601846u},
                 {300, -200, 838065972u}, {INT32_MIN, INT32_MAX, 4275617633u}};
    for (size_t i = 0; i < sizeof seeds / sizeof seeds[0]; i++) {
        CHECK(sc_wear_seed(seeds[i].x, seeds[i].z) == seeds[i].seed, "seed of (%d, %d)", seeds[i].x, seeds[i].z);
    }
    sc_wear_level patch[256];
    int n = sc_wear_reference(patch, 256);
    CHECK(n == 192, "the reference patch has %d cells", n);
    sc_wear_list grid = {patch, n};
    fc_wear_cell cells[256];
    int m = sc_wear_cells(patch, n, sc_wear_list_level, &grid, cells);
    int by_stage[4] = {0}, fringed = 0, unworn = 0, wrong = 0;
    for (int i = 0, k = 0; i < n; i++) {
        int stage = sc_wear_stage(patch[i].level);
        if (stage == 0) {
            unworn++;
            continue;
        }
        const fc_wear_cell *c = &cells[k++];
        by_stage[stage]++;
        fringed += stage == 3 && c->open != 0;
        // In order, at the cell's centre, its stage, the sides toward less worn turf (or off the patch) and its seed.
        uint8_t open = 0;
        int32_t dx[4] = {-1, 1, 0, 0}, dz[4] = {0, 0, -1, 1};
        for (int side = 0; side < 4; side++) {
            open |= (uint8_t)((sc_wear_stage(sc_wear_list_level(&grid, patch[i].x + dx[side], patch[i].z + dz[side])) < stage) << side);
        }
        wrong += c->stage != stage || c->open != open || c->seed != sc_wear_seed(patch[i].x, patch[i].z) || c->half != 0.1f ||
                 c->x != (float)((patch[i].x + 0.5) * 0.2) || c->z != (float)((patch[i].z + 0.5) * 0.2);
    }
    CHECK(m == n - unworn && wrong == 0, "every worn cell, in order: %d of %d, %d wrong", m, n - unworn, wrong);
    CHECK(by_stage[1] > 0 && by_stage[2] > 0 && by_stage[3] == 12 && fringed == 12 && unworn > 0,
          "the patch holds every stage (%d, %d, %d) and a fringe on every backing cell (%d)", by_stage[1], by_stage[2], by_stage[3], fringed);
    fc_mesh *mesh = fc_mesh_create();
    fc_params *q = fc_params_create();
    fc_build_wear(mesh, q, cells, m);
    CHECK(fc_mesh_index_count(mesh, FC_SLOT_WEAR_BRUSHED) && fc_mesh_index_count(mesh, FC_SLOT_WEAR_FLAT) &&
              fc_mesh_index_count(mesh, FC_SLOT_BACKING) && fc_mesh_index_count(mesh, FC_SLOT_FRINGE),
          "the library draws all four of the wear's slots");
    fc_params_set(q, "wear.fieldFinish", 1);
    fc_mesh_clear(mesh);
    fc_wear_cell pair[] = {{-0.1f, 0, 0.1f, 1, 1, 11}, {0.1f, 0, 0.1f, 1, 2, 12}};
    fc_build_wear(mesh, q, pair, 2);
    const float *pile = fc_mesh_positions(mesh, FC_SLOT_WEAR_BRUSHED);
    int joins[2] = {0};
    for (uint32_t i = 0; i < fc_mesh_vertex_count(mesh, FC_SLOT_WEAR_BRUSHED); i++) {
        const float *v = pile + i * 3;
        if (v[0] == 0 && fabsf(v[2]) == 0.1f) joins[v[2] > 0]++;
    }
    CHECK(joins[0] >= 2 && joins[1] >= 2 && fc_mesh_index_count(mesh, FC_SLOT_WEAR_FLAT) == 6,
          "the cells meet at both shared corners with one stroke of grain each");
    fc_mesh_clear(mesh);
    fc_wear_cell bare = {0, 45, 0.1f, 3, 0, 11};
    fc_build_wear(mesh, q, &bare, 1);
    CHECK(fc_mesh_index_count(mesh, FC_SLOT_BACKING) == 6 && fc_mesh_index_count(mesh, FC_SLOT_FRINGE) == 6,
          "two woven threads cross the exposed backing even without a frayed edge");
    fc_params_destroy(q);
    fc_mesh_destroy(mesh);
}

static void test_ports(void) {
    static const swift_pin pins[] = {
        {"Sources/StadiumKit/Figures/SupportArt.swift", "struct SupportLook",
         "d27fcb641653586dbf252b12ab8058e37d9ee2a60c56f7ee34214fc8261729e4"},
        {"Sources/StadiumKit/Figures/SupportArt.swift", "    static let wheelchairSeat",
         "9176a228a459c066ba9d26caaeb417c8d59bd5e3d6bf9b93c72513a1ffa109ee"},
        {"Sources/StadiumKit/Figures/SupportArt.swift", "    static let wheelRadius",
         "f64e1d120fda93f68ff0f433d0f4ffaab006063514f84e56d81c0d643f6858b4"},
        {"Sources/StadiumKit/Figures/SupportArt.swift", "    private static func block(",
         "5b9df80cc774ed99317c14bcd3e66117cdd75d3c85e27a70ea272c8eb2c8c402"},
        {"Sources/StadiumKit/Figures/SupportArt.swift", "    static func wheelchair(",
         "8cd4b49276e7fe1f48e0ee6bddd8789109ce83a307a9c3754deafff3bcf873f7"},
        {"Sources/StadiumKit/Figures/PersonDepiction.swift", "    var footplate: Float {",
         "123dbd4b67854b2e8d5eafa9ddc055776b43bd7cba2a4cd3ae54f953eb304927"},
        {"Sources/StadiumKit/Figures/FigureModel.swift", "    static func along(",
         "698c91251cd4aa097bc47945ae9261a46de67aa231885cd8f434ce393c6a7e91"},
        {"Sources/StadiumKit/Figures/FigureModel.swift", "    static func segment(",
         "59317036c7f0f14100aa73c1a45458505a65e9507d54a14f2e1b89e2e37b5390"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "    static func seating(",
         "788a4c542418ea35efcd1cd0179e5e32837ac5a34e55546a04e766c2b05dc6f6"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "    static func wear(",
         "e8f58e716884256c64261b5df675821a25943b7f78cfa0a55bbe30827418a71c"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    func worldSupport(",
         "b9a05b743b8031775e24c45fb5da390e88b7561737f4ac8624af1fa0d4ada38d"},
        {"Sources/StadiumKit/Presentation/Wear.swift", "    static let cell =",
         "9b7fda7aaaad5141b400b0a2889055243f633c15952325a59d2eb8c23457af4a"},
        {"Sources/StadiumKit/Presentation/Wear.swift", "    static func stage(",
         "0e980fc687eedab4b0ca6ccf44e984a2cde9db34e95f43ddae84805b6a61c9c9"},
        {"Sources/StadiumKit/Presentation/Wear.swift", "    static func centre(",
         "2e74662ab177183792238215bf75596b1d4ce41d5e352968c562da6f04a096a0"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
}

void test_places(void) {
    test_seating();
    test_wheelchair();
    test_wear();
    test_ports();
}
