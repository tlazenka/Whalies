// The Field bake: the package as the app pins it, every baked mesh against FieldConstruction's own, the profile's
// materials and provenance, the props the scene draws with its people and the collectible's face (shared with the
// Shapes bake), the check that guards the committed assets, and that check's verdicts.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "FieldConstruction.h"
#include "check.h"
#include "baked_file.h"
#include "swift_source.h"
#include "stadium/bake.h"
#include "stadium/collectible.h"
#include "stadium/glb.h"
#include "stadium/people.h"
#include "stadium/places.h"
#include "stadium/presentation.h"
#include "stadium/stacked.h"

/// Whale-Clooney, and a folder of the build's that the tests may write in (assets_main.c).
extern const char *stadium_root, *scratch_root;

/// The digest SkinPins.swift pins for the Field package, read from the Swift source as the package audit reads it.
static char field_digest[65];

/// base/relative in one of a few rotating buffers: copy a path that must outlive the next calls.
static const char *in_root(const char *base, const char *relative) {
    static char paths[4][1024];
    static int next = 0;
    char *out = paths[next++ % 4];
    int n = snprintf(out, sizeof paths[0], "%s/%s", base, relative);
    if (n < 0 || (size_t)n >= sizeof paths[0]) {
        fprintf(stderr, "path too long: %s/%s\n", base, relative);
        exit(2);
    }
    return out;
}

static bool write_file(const char *path, const void *data, size_t size) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        return false;
    }
    bool ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

/// Reads `static let <package> = "<64 hex digits>"` from Sources/StadiumKit/Skin/SkinPins.swift.

static sc_package *field_package(void) {
    char error[512];
    sc_package *p = sc_package_load(in_root(stadium_root, "Sources/StadiumKit/Resources/Skins/field"), error, sizeof error);
    CHECK(p != NULL, "the Field package loads: %s", error);
    return p;
}

static void package_pins(void) {
    sc_package *p = field_package();
    if (!p) {
        return;
    }
    CHECK(strcmp(sc_package_id(p), "field") == 0, "package id %s", sc_package_id(p));
    CHECK(swift_package_pin("field", field_digest), "SkinPins.swift pins the Field package");
    CHECK(strcmp(sc_package_digest(p), field_digest) == 0, "the loader hashes the package as SkinPins pins it: %s, pinned %s", sc_package_digest(p),
          field_digest);
    const char *id = NULL;
    const sc_json *shell = sc_package_recipe(p, "venue.shell", &id);
    CHECK(shell && id && sc_json_get(shell, "parameters"), "venue.shell names a recipe with parameters");
    CHECK(sc_package_recipe(p, "no.such.role", NULL) == NULL, "an unknown role has no recipe");
    sc_package_free(p);

    // Refusals: a recipe whose bytes differ from the catalog's digest, a catalog that is not one, no manifest.
    char error[512], dir[1024];
    snprintf(dir, sizeof dir, "%s", in_root(scratch_root, "package"));
    const char *manifest = "{\"id\": \"tiny\", \"revision\": 1, \"catalog\": \"tiny-resources\", \"roles\": {\"venue.shell\": \"shell\"}}";
    const char *catalog = "{\"resources\": [{\"id\": \"shell\", \"kind\": \"recipe\", \"path\": \"shell.json\", \"sha256\": "
                          "\"0000000000000000000000000000000000000000000000000000000000000000\"}]}";
    bool written = write_file(in_root(dir, "manifest.json"), manifest, strlen(manifest)) &&
                   write_file(in_root(dir, "tiny-resources.json"), catalog, strlen(catalog)) &&
                   write_file(in_root(dir, "shell.json"), "{}", 2);
    CHECK(written, "the scratch package is written to %s", dir);
    p = sc_package_load(dir, error, sizeof error);
    CHECK(p == NULL && strstr(error, "does not match its catalog digest"), "a recipe that differs from its pin is refused: %s", error);
    sc_package_free(p);
    write_file(in_root(dir, "tiny-resources.json"), "[]", 2);
    p = sc_package_load(dir, error, sizeof error);
    CHECK(p == NULL && strstr(error, "not a catalog"), "a catalog without resources is refused: %s", error);
    sc_package_free(p);
    p = sc_package_load(in_root(scratch_root, "no-such-package"), error, sizeof error);
    CHECK(p == NULL && strstr(error, "manifest.json"), "a folder without a manifest is refused: %s", error);
    sc_package_free(p);
}

/// Check each finish's metallic and roughness values and the 0.42 blend factor for glass.
static void expect_material(const sc_json *m, int slot) {
    static const float metallic[] = {0, 0, 0, 0.85f, 0, 0, 0.85f}, roughness[] = {0.9f, 0.55f, 0.22f, 0.35f, 0.18f, 1, 0.6f};
    int finish = fc_slot_finish(slot);
    const sc_json *pbr = sc_json_get(m, "pbrMetallicRoughness");
    const sc_json *colour = pbr ? sc_json_get(pbr, "baseColorFactor") : NULL;
    const sc_json *metal = pbr ? sc_json_get(pbr, "metallicFactor") : NULL, *rough = pbr ? sc_json_get(pbr, "roughnessFactor") : NULL;
    bool ok = colour && colour->count == 4 && metal && rough && (float)metal->number == metallic[finish] && (float)rough->number == roughness[finish];
    bool glass = finish == FC_FINISH_GLASS, unlit = finish == FC_FINISH_EMISSIVE;
    const sc_json *mode = sc_json_get(m, "alphaMode"), *sided = sc_json_get(m, "doubleSided");
    ok = ok && (glass ? mode && strcmp(mode->string, "BLEND") == 0 && (float)colour->items[3]->number == 0.42f : !mode && colour->items[3]->number == 1);
    ok = ok && (unlit == (sc_json_get(sc_json_get(m, "extensions"), "KHR_materials_unlit") != NULL)) && sided && sided->boolean;
    const sc_json *extras = sc_json_get(m, "extras");
    const sc_json *srgb = extras ? sc_json_get(extras, "srgb") : NULL;
    for (int c = 0; ok && c < 3; c++) {
        // sRGB paint to linear, as RealityKit's material colour does.
        double s = srgb && srgb->count == 3 ? srgb->items[c]->number : -1;
        float linear = (float)(s <= 0.04045 ? s / 12.92 : pow((s + 0.055) / 1.055, 2.4));
        ok = s >= 0 && s <= 1 && (float)colour->items[c]->number == linear;
    }
    CHECK(ok, "slot %s's material follows the profile (%s finish, sRGB paint to linear)", fc_slot_name(slot),
          extras && sc_json_get(extras, "finish") ? sc_json_get(extras, "finish")->string : "(none)");
}

/// A primitive decoded: its corners' positions and normals by index.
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
    CHECK(d.positions && d.normals && d.indices && nn == d.vertices, "a primitive decodes");
    return d;
}

static void release(decoded *d) {
    free(d->positions);
    free(d->normals);
    free(d->indices);
}

// Panels can share corners within a face, but each triangle has a single normal.
static bool flat_cart_panels(const fc_mesh *mesh) {
    for (int slot = 0; slot < fc_slot_count(); ++slot) {
        const float *n = fc_mesh_normals(mesh, slot);
        const uint32_t *ix = fc_mesh_indices(mesh, slot);
        uint32_t count = fc_mesh_index_count(mesh, slot);
        for (uint32_t i = 0; i < count; i += 3) {
            const float *a = n + 3 * ix[i];
            if (memcmp(a, n + 3 * ix[i + 1], 3 * sizeof(float)) || memcmp(a, n + 3 * ix[i + 2], 3 * sizeof(float))) {
                return false;
            }
        }
    }
    return true;
}

/// The paint on the moving parts stays within their original envelopes.
static void expect_cart_trim(const fc_mesh *mesh, const char *name) {
    float lo[3], hi[3];
    bool trim = fc_mesh_index_count(mesh, FC_SLOT_SPLASH) && fc_mesh_bounds(mesh, FC_SLOT_LAMP, lo, hi);
    if (!strcmp(name, "cart-detail")) {
        CHECK(trim && lo[0] >= -0.86f && lo[0] < -0.5f && hi[0] > 0.5f && hi[0] <= 0.86f && lo[2] > 1,
              "both flashes stay on the wing, clear of the centre stripes");
    } else if (!strcmp(name, "cart-barrel")) {
        CHECK(trim && fabsf(lo[2] + 0.50f) < 1e-6f && fc_mesh_bounds(mesh, FC_SLOT_RECESS, lo, hi) && hi[2] < 0 && lo[2] > -0.50f,
              "the ivory muzzle meets the pitch envelope and the dark bore stays recessed");
    } else if (!strcmp(name, "cart-turntable")) {
        CHECK(trim && lo[1] > 0 && hi[1] < 0.03f && hi[0] <= 0.13f, "the inlay rides above the race and below the socket");
    } else if (!strncmp(name, "cart-strut-", 11)) {
        fc_fitting fitting = fc_mount_fitting(NULL, 0);
        int stage = !strcmp(name, "cart-strut-lower") ? 0 : !strcmp(name, "cart-strut-middle") ? 1 : 2;
        float start = stage == 2 ? -fitting.stage[stage] : 0;
        CHECK(trim && lo[1] > start && hi[1] < start + fitting.stage[stage] && fabsf(hi[0] - fitting.radius[stage]) < 1e-6f,
              "%s carries its bands flush with the sliding tube and clear of both ends", name);
    }
}

/// Check the geometry that meets the ride rig, independently of the round trip through glTF.
static void expect_cart_fit(const fc_mesh *mesh, const sc_bullpen_cart_parameters *cart, bool wheel) {
    if (wheel) {
        double radius = sc_fixed_to_double(cart->wheel_radius);
        bool inside = true;
        for (int s = 0; s < fc_slot_count(); s++) {
            const float *v = fc_mesh_positions(mesh, s);
            for (uint32_t i = 0; i < fc_mesh_vertex_count(mesh, s); i++, v += 3) {
                inside &= hypot(v[1], v[2]) <= radius + 1e-6;
            }
        }
        float lo[3], hi[3];
        CHECK(inside && fc_mesh_bounds(mesh, FC_SLOT_TYRE, lo, hi) && fabs(lo[1] + radius) < 1e-6 && fabs(hi[1] - radius) < 1e-6,
              "the tyre reaches the rolling radius and no trim projects beyond it");
        CHECK(fc_mesh_bounds(mesh, FC_SLOT_SPOKE, lo, hi) && lo[0] > 0 && fc_mesh_bounds(mesh, FC_SLOT_LAMP, lo, hi) && lo[0] > 0,
              "the wheel's spokes and ivory details face out along +x");
        return;
    }
    CHECK(fc_mesh_index_count(mesh, FC_SLOT_PAINT) && fc_mesh_index_count(mesh, FC_SLOT_TRIM) && fc_mesh_index_count(mesh, FC_SLOT_GLAZING),
          "the cart's paint, trim and glass have separate surfaces");
    // At the grille, -x is the viewer's right and +z points up the artwork toward the windscreen.
    const int inks[] = {FC_SLOT_HOOD_BLACK, FC_SLOT_HOOD_GOLD, FC_SLOT_HOOD_GREEN, FC_SLOT_HOOD_WHITE, FC_SLOT_HOOD_CYAN, FC_SLOT_HOOD_RED};
    for (size_t i = 0; i < sizeof inks / sizeof inks[0]; i++) {
        float lo[3], hi[3];
        CHECK(fc_mesh_bounds(mesh, inks[i], lo, hi) && lo[0] > -0.56f && hi[0] < 0.56f && lo[2] > -1.716f && hi[2] < -0.906f,
              "%s stays between the hood seams", fc_slot_name(inks[i]));
    }
    bool sprout = false, left_boot = false, right_boot = false;
    const float *green = fc_mesh_positions(mesh, FC_SLOT_HOOD_GREEN);
    for (uint32_t i = 0; i < fc_mesh_vertex_count(mesh, FC_SLOT_HOOD_GREEN); i++, green += 3) {
        sprout |= green[2] > -1.05f && fabsf(green[0]) < 0.07f;
        left_boot |= green[2] < -1.5f && green[0] > 0.1f;
        right_boot |= green[2] < -1.5f && green[0] < -0.1f;
    }
    CHECK(sprout && left_boot && right_boot, "the hood character stands upright when viewed from the grille");
    double y = sc_fixed_to_double(cart->pipe_height) - sc_fixed_to_double(cart->wheel_height) - SC_RIDE_HEIGHT;
    for (int side = -1; side <= 1; side += 2) {
        double x = side * sc_fixed_to_double(cart->pipe_side), z = sc_fixed_to_double(cart->pipe_back);
        const float *v = fc_mesh_positions(mesh, FC_SLOT_RIM);
        unsigned quadrants = 0;
        for (uint32_t i = 0; i < fc_mesh_vertex_count(mesh, FC_SLOT_RIM); i++, v += 3) {
            double dx = v[0] - x, dy = v[1] - y;
            if (fabs(v[2] - z) < 0.005 && fabs(hypot(dx, dy) - 0.055) < 0.005) {
                quadrants |= 1u << ((dx > 0) + 2 * (dy > 0));
            }
        }
        CHECK(quadrants == 15, "a metal lip surrounds the bubble emission point on side %d", side);
    }
}

/// The food shares a drawing scale and palm contact. The phone and ball have their own physical sizes.
static void expect_prop_fit(const fc_mesh *mesh, const char *name) {
    const double unit = 0.34 / 76;
    float lo[3], hi[3];
    if (!strcmp(name, "prop-hot-dog") || !strcmp(name, "prop-bun")) {
        CHECK(fc_mesh_bounds(mesh, FC_SLOT_BUN, lo, hi) && fabs(lo[0] + 32 * unit) < 1e-6 && fabs(hi[0] - 32 * unit) < 1e-6 &&
                  fabs(lo[1] + 9.8 * unit) < 1e-6 && fc_mesh_index_count(mesh, FC_SLOT_BUN_CUT),
              "%s: split bread sits on the palm and runs along x", name);
        if (!strcmp(name, "prop-hot-dog")) {
            CHECK(fc_mesh_bounds(mesh, FC_SLOT_SAUSAGE_TIP, lo, hi) && fabs(lo[0] + 0.17) < 1e-6 && fabs(hi[0] - 0.17) < 1e-6 &&
                      fc_mesh_index_count(mesh, FC_SLOT_SAUSAGE) && fc_mesh_index_count(mesh, FC_SLOT_MUSTARD) && fc_mesh_index_count(mesh, FC_SLOT_KETCHUP),
                  "the 34 cm filling and both sauces travel on the hot dog");
        }
    } else if (!strcmp(name, "prop-mustard")) {
        CHECK(fc_mesh_bounds(mesh, FC_SLOT_MUSTARD, lo, hi) && lo[0] < 0 && hi[0] > 0 && fabs(lo[1] + 7.2 * unit) < 1e-6 && hi[1] > 0,
              "the loose mustard spans the grip with its base on the palm");
    } else if (!strcmp(name, "prop-phone")) {
        CHECK(fc_mesh_bounds(mesh, FC_SLOT_SCREEN, lo, hi) && fabs(lo[0] + 0.04) < 1e-6 && fabs(hi[0] - 0.04) < 1e-6 &&
                  fabs(lo[1] + 0.08) < 1e-6 && fabs(hi[1] - 0.08) < 1e-6 && fabs(hi[2] - 1.1 * 0.08 / 30) < 1e-6 &&
                  fc_mesh_bounds(mesh, FC_SLOT_PHONE_BACK, lo, hi) && lo[2] < 0,
              "the centred 8 by 16 cm screen faces +z, separate from the back");
    } else if (!strcmp(name, "prop-ball")) {
        CHECK(fc_mesh_bounds(mesh, FC_SLOT_BALL, lo, hi) && fabs(lo[1] + 0.12) < 1e-6 && fabs(hi[1] - 0.12) < 1e-6 &&
                  fc_mesh_index_count(mesh, FC_SLOT_SEAM), "the ball retains its 12 cm radius under the seam");
    }
}

/// Every triangle of the file is the library's, corner by corner, bit for bit, slot by slot in the library's order;
/// a slot is one primitive, or several in a row when it needs more vertices than 16-bit indices reach.
static void expect_library_mesh(const sc_package *p, const sc_baked *a) {
    sc_glb_file f;
    char error[256];
    if (!sc_glb_read(a->data, a->size, &f, error, sizeof error)) {
        CHECK(false, "%s reads back: %s", a->file, error);
        return;
    }
    fc_mesh *mesh = fc_mesh_create();
    CHECK(sc_bake_field_mesh(p, a->name, mesh), "%s rebuilds", a->name);
    if (!strncmp(a->name, "cart-", 5)) {
        CHECK(flat_cart_panels(mesh), "%s uses flat panels", a->name);
    }
    if (!strcmp(a->name, "cart-body") || !strcmp(a->name, "cart-wheel")) {
        sc_stadium_parameters params;
        sc_stadium_parameters_default(&params);
        expect_cart_fit(mesh, &params.ride.bullpen_cart, !strcmp(a->name, "cart-wheel"));
    } else if (!strncmp(a->name, "cart-", 5)) {
        expect_cart_trim(mesh, a->name);
    } else if (!strncmp(a->name, "prop-", 5)) {
        expect_prop_fit(mesh, a->name);
    }
    const sc_json *meshes = sc_json_get(f.json, "meshes"), *materials = sc_json_get(f.json, "materials");
    const sc_json *prims = meshes && meshes->count == 1 ? sc_json_get(meshes->items[0], "primitives") : NULL;
    const sc_json *accessors = sc_json_get(f.json, "accessors");
    int k = 0, slots = 0, mismatched = 0;
    uint32_t triangles = 0;
    for (int slot = 0; prims && slot < fc_slot_count(); slot++) {
        uint32_t ic = fc_mesh_index_count(mesh, slot);
        if (fc_mesh_vertex_count(mesh, slot) == 0 || ic < 3) {
            continue;
        }
        slots++;
        const float *lp = fc_mesh_positions(mesh, slot), *ln = fc_mesh_normals(mesh, slot);
        const uint32_t *li = fc_mesh_indices(mesh, slot);
        bool same = k < prims->count, named = same;
        int64_t material = same ? sc_json_get(prims->items[k], "material")->integer : -1;
        if (same) {
            const sc_json *m = materials->items[material];
            named = strcmp(sc_json_get(m, "name")->string, fc_slot_name(slot)) == 0;
            expect_material(m, slot);
        }
        // Walk the library's corners through this slot's primitives in order.
        uint32_t i = 0;
        while (same && i < ic && k < prims->count && sc_json_get(prims->items[k], "material")->integer == material) {
            decoded d = decode(&f, prims->items[k]);
            const sc_json *index_accessor = accessors->items[sc_json_get(prims->items[k], "indices")->integer];
            same = d.vertices <= SC_GLB_MAX_VERTICES_16 && sc_json_get(index_accessor, "componentType")->integer == 5123;
            for (uint32_t c = 0; same && c < d.corners && i < ic; c++, i++) {
                uint32_t v = d.indices[c];
                same = v < d.vertices && memcmp(d.positions + 3 * v, lp + 3 * li[i], 12) == 0 && memcmp(d.normals + 3 * v, ln + 3 * li[i], 12) == 0;
            }
            release(&d);
            k++;
        }
        same = same && i == ic;
        mismatched += !same || !named;
        CHECK(named, "%s: the next primitive's material is slot %s", a->name, fc_slot_name(slot));
        CHECK(same, "%s: slot %s's triangles are the library's bit for bit, with 16-bit indices", a->name, fc_slot_name(slot));
        triangles += ic / 3;
    }
    CHECK(prims && k == prims->count && mismatched == 0, "%s: the primitives are the library's slots in order: %d slots, %d of %d primitives used",
          a->name, slots, k, prims ? prims->count : -1);
    CHECK(triangles == fc_mesh_triangle_total(mesh) && triangles == a->triangles, "%s: %u triangles, the library builds %u", a->name, triangles,
          fc_mesh_triangle_total(mesh));

    // Provenance: the profile, the package as pinned, the library's revision; the root node's frame.
    const sc_json *extras = sc_json_get(sc_json_get(f.json, "asset"), "extras");
    const sc_json *package = extras ? sc_json_get(extras, "package") : NULL, *library = extras ? sc_json_get(extras, "library") : NULL;
    CHECK(extras && strcmp(sc_json_get(extras, "profile")->string, SC_GLB_PROFILE) == 0 && strcmp(sc_json_get(extras, "asset")->string, a->name) == 0 &&
              package && strcmp(sc_json_get(package, "digest")->string, field_digest) == 0 && library &&
              sc_json_get(library, "revision")->integer == fc_revision() && sc_json_get(extras, "recipes")->count > 0,
          "%s carries its provenance", a->name);
    const sc_json *nodes = sc_json_get(f.json, "nodes"), *scenes = sc_json_get(f.json, "scenes");
    const sc_json *root = nodes && nodes->count > 0 ? nodes->items[0] : NULL;
    const sc_json *node_extras = root ? sc_json_get(root, "extras") : NULL;
    CHECK(node_extras && strcmp(sc_json_get(node_extras, "frame")->string, a->frame) == 0 && sc_json_get(node_extras, "about") && scenes &&
              scenes->count == 1,
          "%s: one scene whose root node names its frame", a->name);
    const sc_json *rotation = root ? sc_json_get(root, "rotation") : NULL;
    if (strcmp(a->name, "board") == 0) {
        // The housing stands in the scene where VenueScene puts it: turned about y only, a unit quaternion.
        const sc_json *t = sc_json_get(root, "translation");
        double x = rotation ? rotation->items[0]->number : 1, y = rotation ? rotation->items[1]->number : 0;
        double z = rotation ? rotation->items[2]->number : 1, w = rotation ? rotation->items[3]->number : 0;
        CHECK(t && rotation && x == 0 && z == 0 && fabs(y * y + w * w - 1) < 1e-6 && t->items[1]->number > 5, "the board's root node places it");
    } else {
        CHECK(!rotation && !sc_json_get(root, "translation"), "%s sits at its frame's origin", a->name);
    }
    fc_mesh_destroy(mesh);
    sc_glb_file_free(&f);
}

// MARK: People files

static const sc_baked *baked_named(const sc_bake *b, const char *name) {
    for (int i = 0; i < b->count; i++) {
        if (strcmp(b->assets[i].name, name) == 0) {
            return &b->assets[i];
        }
    }
    return NULL;
}

/// A node's local transform as a row-major 3 by 4 matrix (rotation, then translation).
static void node_matrix(const sc_json *node, double m[3][4]) {
    const sc_json *t = sc_json_get(node, "translation"), *r = sc_json_get(node, "rotation");
    double x = r ? r->items[0]->number : 0, y = r ? r->items[1]->number : 0, z = r ? r->items[2]->number : 0, w = r ? r->items[3]->number : 1;
    double rot[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
                        {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
                        {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            m[i][j] = rot[i][j];
        }
        m[i][3] = t ? t->items[i]->number : 0;
    }
}

static void multiply(double a[3][4], double b[3][4], double out[3][4]) {
    double r[3][4];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + (j == 3 ? a[i][3] : 0);
        }
    }
    memcpy(out, r, sizeof r);
}

/// The joint's matrix for a pose: translation, rotation, then scale on its own axes.
static void pose_matrix(const sc_joint_pose *p, double m[3][4]) {
    double x = p->rotation[0], y = p->rotation[1], z = p->rotation[2], w = p->rotation[3];
    double rot[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
                        {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
                        {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            m[i][j] = rot[i][j] * p->scale[j];
        }
        m[i][3] = p->translation[i];
    }
}

/// A person file: the shared skeleton (and a Shapes person's hinges) with consistent rest nodes and inverse bind
/// matrices, the meshes in order with the figure's rest body (Field's distant body too) and mouths bit for bit, the
/// paints, the provenance; and the file posed by the rig's joints is the figure's body in a handful of poses.
void expect_person_file(const sc_package *pkg, const sc_person *person, const sc_baked *a) {
    sc_glb_file f;
    char error[256];
    if (!a || !sc_glb_read(a->data, a->size, &f, error, sizeof error)) {
        CHECK(false, "person-%s is baked and reads back", person->variant);
        return;
    }
    const sc_json *nodes = sc_json_get(f.json, "nodes"), *skins = sc_json_get(f.json, "skins"), *meshes = sc_json_get(f.json, "meshes");
    const sc_json *skin = skins && skins->count == 1 ? skins->items[0] : NULL;
    const sc_json *joints = skin ? sc_json_get(skin, "joints") : NULL;
    const int joint_count = sc_person_joint_count(person);
    bool named = joints && joints->count == joint_count;
    for (int j = 0; named && j < joint_count; j++) {
        const sc_json *node = nodes->items[joints->items[j]->integer];
        named = strcmp(sc_json_get(node, "name")->string, sc_person_joint_names[j]) == 0;
        // Its parent lists it as a child.
        int parent = sc_person_joint_parents[j];
        if (parent >= 0) {
            const sc_json *children = sc_json_get(nodes->items[joints->items[parent]->integer], "children");
            bool listed = false;
            for (int c = 0; children && c < children->count; c++) {
                listed = listed || children->items[c]->integer == joints->items[j]->integer;
            }
            named = named && listed;
        }
    }
    CHECK(named && sc_json_get(skin, "skeleton")->integer == joints->items[SC_JOINT_HIPS]->integer,
          "%s: one skin over the shared skeleton%s, its root the hips", person->variant, person->stacked ? " and the four hinges" : "");
    if (!named) {
        sc_glb_file_free(&f);
        return;
    }
    // The rest nodes composed down the hierarchy, times the inverse bind matrices, are the identity.
    uint32_t count = 0;
    float *ibm = sc_glb_matrices(&f, (int)sc_json_get(skin, "inverseBindMatrices")->integer, &count);
    double world[SC_PERSON_MAX_JOINTS][3][4], worst = 0;
    for (int j = 0; ibm && j < joint_count; j++) {
        double local[3][4];
        node_matrix(nodes->items[joints->items[j]->integer], local);
        if (sc_person_joint_parents[j] < 0) {
            memcpy(world[j], local, sizeof local);
        } else {
            multiply(world[sc_person_joint_parents[j]], local, world[j]);
        }
        double inv[3][4], product[3][4];
        for (int i = 0; i < 3; i++) {
            for (int k = 0; k < 4; k++) {
                inv[i][k] = ibm[16 * j + 4 * k + i];
            }
        }
        multiply(world[j], inv, product);
        for (int i = 0; i < 3; i++) {
            for (int k = 0; k < 4; k++) {
                worst = fmax(worst, fabs(product[i][k] - (i == k ? 1 : 0)));
            }
        }
    }
    CHECK(ibm && count == (uint32_t)joint_count && worst < 1e-5, "%s: the rest nodes and the inverse bind matrices agree (%.2g)",
          person->variant, worst);

    // The meshes, in order, against the figure at rest: Field's two bodies, Shapes' one, and the six mouths.
    fc_part parts[96];
    int joint_of[96];
    int n = sc_person_parts(person, &person->rest, 0, 0, parts, 96, joint_of);
    enum { MAX_MESHES = 8 };
    static const char *const signal_names[6] = {"pensive", "happy", "alarmed", "whistling", "tongueOut", "exasperated"};
    const int bodies = person->stacked ? 1 : 2, MESHES = bodies + 6;
    char mesh_names[MAX_MESHES][32];
    sc_person_batches expected[MAX_MESHES];
    memset(expected, 0, sizeof expected);
    snprintf(mesh_names[0], sizeof mesh_names[0], "body");
    snprintf(mesh_names[1], sizeof mesh_names[1], "body-distant");
    sc_person_body(person, parts, n, joint_of, false, &expected[0]);
    if (bodies == 2) {
        sc_person_body(person, parts, n, joint_of, true, &expected[1]);
    }
    for (int k = 0; k < 6; k++) {
        fc_face_strip strips[2];
        int c = sc_person_mouth(person, &person->rest, k, strips, 2);
        sc_person_append_strips(strips, c < 2 ? c : 2, SC_JOINT_HEAD, &expected[bodies + k]);
        snprintf(mesh_names[bodies + k], sizeof mesh_names[0], "mouth.%s", signal_names[k]);
    }
    const sc_json *materials = sc_json_get(f.json, "materials");
    const float roughness = person->stacked ? 0.0f : 0.82f;
    bool layout = meshes && meshes->count == MESHES, rest = layout, painted = true;
    // Every mesh node sits at the root with no transform and names the skin.
    for (int i = 0; layout && i < nodes->count; i++) {
        const sc_json *mesh = sc_json_get(nodes->items[i], "mesh");
        if (mesh) {
            layout = sc_json_get(nodes->items[i], "skin") && sc_json_get(nodes->items[i], "skin")->integer == 0 &&
                     !sc_json_get(nodes->items[i], "translation") && !sc_json_get(nodes->items[i], "rotation");
        }
    }
    for (int m = 0; layout && m < MESHES; m++) {
        const sc_json *prims = sc_json_get(meshes->items[m], "primitives");
        layout = strcmp(sc_json_get(meshes->items[m], "name")->string, mesh_names[m]) == 0 && prims->count == expected[m].count;
        for (int k = 0; layout && k < prims->count; k++) {
            const sc_person_batch *e = &expected[m].batch[k];
            const sc_json *attributes = sc_json_get(prims->items[k], "attributes");
            const sc_json *material = materials->items[sc_json_get(prims->items[k], "material")->integer];
            uint32_t np = 0, nn = 0, ni = 0, nj = 0, nw = 0;
            float *pos = sc_glb_floats(&f, (int)sc_json_get(attributes, "POSITION")->integer, &np);
            float *nor = sc_glb_floats(&f, (int)sc_json_get(attributes, "NORMAL")->integer, &nn);
            uint32_t *idx = sc_glb_indices(&f, (int)sc_json_get(prims->items[k], "indices")->integer, &ni);
            uint8_t *jb = sc_glb_bytes4(&f, (int)sc_json_get(attributes, "JOINTS_0")->integer, &nj);
            uint8_t *wb = sc_glb_bytes4(&f, (int)sc_json_get(attributes, "WEIGHTS_0")->integer, &nw);
            bool same = pos && nor && idx && jb && wb && np == e->vertex_count && nn == np && nj == np && nw == np && ni == e->index_count &&
                        memcmp(pos, e->positions, 12 * (size_t)np) == 0 && memcmp(nor, e->normals, 12 * (size_t)np) == 0 &&
                        memcmp(idx, e->indices, 4 * (size_t)ni) == 0;
            for (uint32_t v = 0; same && v < np; v++) {
                same = jb[4 * v] == e->joints[v] && jb[4 * v + 1] == 0 && wb[4 * v] == 255 && wb[4 * v + 1] == 0 && wb[4 * v + 2] == 0 &&
                       wb[4 * v + 3] == 0;
            }
            rest = rest && same;
            // The paint: its name, the person's colour in linear light, matte cloth, culled back faces.
            const float *srgb = person->colours[e->paint];
            const sc_json *pbr = sc_json_get(material, "pbrMetallicRoughness");
            const sc_json *base = sc_json_get(pbr, "baseColorFactor");
            bool paint_ok = strcmp(sc_json_get(material, "name")->string, sc_person_paint_names[e->paint]) == 0 &&
                            (float)sc_json_get(pbr, "roughnessFactor")->number == roughness && sc_json_get(pbr, "metallicFactor")->number == 0 &&
                            !sc_json_get(material, "doubleSided");
            for (int c = 0; c < 3; c++) {
                double l = srgb[c] <= 0.04045 ? srgb[c] / 12.92 : pow((srgb[c] + 0.055) / 1.055, 2.4);
                paint_ok = paint_ok && (float)base->items[c]->number == (float)l;
            }
            painted = painted && paint_ok;
            free(pos);
            free(nor);
            free(idx);
            free(jb);
            free(wb);
        }
    }
    CHECK(layout, "%s: %s and the six mouths, each on a skinned node at the root", person->variant,
          person->stacked ? "the body" : "the body, the distant body");
    CHECK(rest, "%s: at rest, every mesh is the %s, bit for bit, each vertex on its part's joint", person->variant,
          person->stacked ? "stacked figure's" : "library's");
    CHECK(painted, "%s: each paint is the person's colour, %s", person->variant,
          person->stacked ? "in SimpleMaterial's roughness 0" : "on matte cloth");

    // Posed from the file's own data: rest vertices through its inverse bind matrices and the rig's joints.
    double pose_worst = 0;
    for (int trial = 0; layout && ibm && trial < 12; trial++) {
        fc_skeleton s;
        fc_hand_targets t = {{trial % 2, 0}, {{0.15f * (trial % 3), 1.1f, -0.4f}, {0, 0, 0}}};
        if (person->standing) {
            sc_person_standing(person, FC_POSE_STANCE + trial % 3, 0.2f * (float)trial, 0.05f * (float)(trial % 5 - 2), &t, &s);
        } else {
            sc_person_seated(person, trial % 5, 1.0f + 0.04f * (float)trial, NULL, &t, &s);
        }
        float gx = 0.3f * (float)(trial % 4) - 0.5f, gy = 0.2f * (float)(trial % 3) - 0.2f;
        sc_joint_pose posed[SC_PERSON_MAX_JOINTS];
        fc_part pp[96];
        int pj[96];
        int m = sc_person_parts(person, &s, gx, gy, pp, 96, pj);
        if (m != n || !sc_person_pose(person, &s, gx, gy, posed)) {
            pose_worst = 1;
            break;
        }
        sc_person_batches e = {0};
        sc_person_body(person, pp, m, pj, false, &e);
        double skin_m[SC_PERSON_MAX_JOINTS][3][4];
        for (int j = 0; j < joint_count; j++) {
            double pm[3][4], inv[3][4];
            pose_matrix(&posed[j], pm);
            for (int i = 0; i < 3; i++) {
                for (int k = 0; k < 4; k++) {
                    inv[i][k] = ibm[16 * j + 4 * k + i];
                }
            }
            multiply(pm, inv, skin_m[j]);
        }
        const sc_json *prims = sc_json_get(meshes->items[0], "primitives");
        for (int k = 0; k < prims->count && k < e.count; k++) {
            const sc_json *attributes = sc_json_get(prims->items[k], "attributes");
            uint32_t np = 0, nj = 0;
            float *pos = sc_glb_floats(&f, (int)sc_json_get(attributes, "POSITION")->integer, &np);
            uint8_t *jb = sc_glb_bytes4(&f, (int)sc_json_get(attributes, "JOINTS_0")->integer, &nj);
            for (uint32_t v = 0; pos && jb && v < np && v < e.batch[k].vertex_count; v++) {
                double(*sm)[4] = skin_m[jb[4 * v]];
                for (int i = 0; i < 3; i++) {
                    double q = sm[i][0] * pos[3 * v] + sm[i][1] * pos[3 * v + 1] + sm[i][2] * pos[3 * v + 2] + sm[i][3];
                    pose_worst = fmax(pose_worst, fabs(q - e.batch[k].positions[3 * v + i]));
                }
            }
            free(pos);
            free(jb);
        }
        sc_person_batches_free(&e);
    }
    CHECK(pose_worst < 5e-6, "%s: the file, posed by the rig, is the %s body (%.2g m)", person->variant,
          person->stacked ? "stacked figure's" : "library's", pose_worst);

    // What a front end needs to pose it: the person's build, look and face in the asset's extras.
    const sc_json *extras = sc_json_get(sc_json_get(f.json, "asset"), "extras");
    const sc_json *who = extras ? sc_json_get(extras, "person") : NULL;
    const sc_json *build = who ? sc_json_get(who, "build") : NULL;
    const sc_json *style = who ? sc_json_get(who, "style") : NULL;
    bool carried = who && strcmp(sc_json_get(extras, "profile")->string, person->stacked ? SC_GLB_PROFILE_STACKED : SC_GLB_PROFILE_PEOPLE) == 0 &&
                   strcmp(sc_json_get(who, "variant")->string, person->variant) == 0 && build &&
                   (float)sc_json_get(build, "head")->number == person->build.head &&
                   (float)sc_json_get(build, "lean")->number == person->build.lean &&
                   (float)sc_json_get(sc_json_get(who, "face"), "mouthHeight")->number == person->face.mouthHeight &&
                   strcmp(sc_json_get(sc_json_get(extras, "package"), "id")->string, sc_package_id(pkg)) == 0 &&
                   (person->stacked ? style && strcmp(style->string, "stacked") == 0 && sc_json_get(extras, "construction") &&
                                          !sc_json_get(extras, "library")
                                    : !style && sc_json_get(extras, "library") && !sc_json_get(extras, "construction"));
    CHECK(carried, "%s: the asset's extras carry the profile, the provenance and the build, look and face", person->variant);
    // A front end rebuilds the same person from them, rest pose and all.
    sc_person again;
    bool rebuilt = who && sc_person_from_extras(who, &again, error, sizeof error);
    CHECK(rebuilt && memcmp(&again.build, &person->build, sizeof again.build) == 0 && memcmp(&again.look, &person->look, sizeof again.look) == 0 &&
              memcmp(&again.face, &person->face, sizeof again.face) == 0 && memcmp(&again.rest, &person->rest, sizeof again.rest) == 0 &&
              memcmp(again.rest_stretch, person->rest_stretch, sizeof again.rest_stretch) == 0 && again.standing == person->standing &&
              again.stacked == person->stacked,
          "%s: the extras rebuild the person exactly: %s", person->variant, rebuilt ? "" : error);
    for (int m = 0; m < MESHES; m++) {
        sc_person_batches_free(&expected[m]);
    }
    free(ibm);
    sc_glb_file_free(&f);
}

// MARK: Drawn files

void expect_drawn_file(const sc_package *pkg, const sc_baked *a, drawn_expectation *e) {
    sc_glb_file f;
    char error[256];
    if (!a || !sc_glb_read(a->data, a->size, &f, error, sizeof error)) {
        CHECK(false, "a drawn file is baked and reads back");
        for (int m = 0; m < e->mesh_count; m++) {
            sc_person_batches_free(&e->meshes[m]);
        }
        return;
    }
    const sc_json *meshes = sc_json_get(f.json, "meshes"), *nodes = sc_json_get(f.json, "nodes"), *materials = sc_json_get(f.json, "materials");
    bool layout = meshes && meshes->count == e->mesh_count && nodes && nodes->count == e->mesh_count && !sc_json_get(f.json, "skins");
    bool same = layout, painted = layout;
    for (int m = 0; layout && m < e->mesh_count; m++) {
        const sc_json *node = nodes->items[m];
        layout = strcmp(sc_json_get(meshes->items[m], "name")->string, e->mesh_names[m]) == 0 &&
                 strcmp(sc_json_get(node, "name")->string, e->mesh_names[m]) == 0 && sc_json_get(node, "mesh")->integer == m &&
                 !sc_json_get(node, "translation") && !sc_json_get(node, "rotation") && !sc_json_get(node, "skin");
        const sc_json *prims = sc_json_get(meshes->items[m], "primitives");
        same = same && layout && prims->count == e->meshes[m].count;
        for (int k = 0; same && k < prims->count; k++) {
            const sc_person_batch *b = &e->meshes[m].batch[k];
            const sc_json *attributes = sc_json_get(prims->items[k], "attributes");
            uint32_t np = 0, nn = 0, ni = 0;
            float *pos = sc_glb_floats(&f, (int)sc_json_get(attributes, "POSITION")->integer, &np);
            float *nor = sc_glb_floats(&f, (int)sc_json_get(attributes, "NORMAL")->integer, &nn);
            uint32_t *idx = sc_glb_indices(&f, (int)sc_json_get(prims->items[k], "indices")->integer, &ni);
            same = pos && nor && idx && np == b->vertex_count && nn == np && ni == b->index_count && memcmp(pos, b->positions, 12 * (size_t)np) == 0 &&
                   memcmp(nor, b->normals, 12 * (size_t)np) == 0 && memcmp(idx, b->indices, 4 * (size_t)ni) == 0 && !sc_json_get(attributes, "JOINTS_0");
            free(pos);
            free(nor);
            free(idx);
            // The paint: its name and colour, the people's roughness, opaque and culled.
            const sc_json *mat = materials->items[sc_json_get(prims->items[k], "material")->integer];
            const sc_json *pbr = sc_json_get(mat, "pbrMetallicRoughness"), *srgb = sc_json_get(sc_json_get(mat, "extras"), "srgb");
            bool paint_ok = e->paint_names[b->paint] && strcmp(sc_json_get(mat, "name")->string, e->paint_names[b->paint]) == 0 &&
                            (float)sc_json_get(pbr, "roughnessFactor")->number == e->roughness && sc_json_get(pbr, "metallicFactor")->number == 0 &&
                            !sc_json_get(mat, "doubleSided") && !sc_json_get(mat, "alphaMode") && srgb && srgb->count == 3;
            for (int c = 0; paint_ok && c < 3; c++) {
                double want = e->srgb[b->paint][c];
                double l = want <= 0.04045 ? want / 12.92 : pow((want + 0.055) / 1.055, 2.4);
                paint_ok = (float)srgb->items[c]->number == (float)want &&
                           (float)sc_json_get(pbr, "baseColorFactor")->items[c]->number == (float)l;
            }
            painted = painted && paint_ok;
        }
    }
    CHECK(layout, "%s: no skin; its %d mesh(es) in order, each on an untransformed root", a->name, e->mesh_count);
    CHECK(same, "%s: every mesh is MeshBuilder's batches of its parts, bit for bit", a->name);
    CHECK(painted, "%s: each paint's colour, at roughness %g as the package's people are drawn, culled", a->name, (double)e->roughness);
    const sc_json *extras = sc_json_get(sc_json_get(f.json, "asset"), "extras");
    const sc_json *pivot = extras ? sc_json_get(extras, "pivot") : NULL;
    bool turns = e->pivot ? pivot && pivot->count == 3 : !pivot;
    for (int k = 0; e->pivot && turns && k < 3; k++) {
        turns = (float)pivot->items[k]->number == e->pivot[k];
    }
    CHECK(extras && strcmp(sc_json_get(extras, "profile")->string, SC_GLB_PROFILE_SUPPORT) == 0 &&
              strcmp(sc_json_get(extras, "asset")->string, a->name) == 0 && strcmp(sc_json_get(extras, "frame")->string, a->frame) == 0 &&
              sc_json_get(extras, "about") && sc_json_get(extras, "recipes") && sc_json_get(extras, "recipes")->count >= 1 &&
              strcmp(sc_json_get(sc_json_get(extras, "package"), "id")->string, sc_package_id(pkg)) == 0 &&
              (e->library ? sc_json_get(extras, "library") && !sc_json_get(extras, "construction")
                          : sc_json_get(extras, "construction") && !sc_json_get(extras, "library")) &&
              turns,
          "%s: the profile, frame, provenance%s in the asset's extras", a->name, e->pivot ? " and the head's pivot" : "");
    for (int m = 0; m < e->mesh_count; m++) {
        sc_person_batches_free(&e->meshes[m]);
    }
    sc_glb_file_free(&f);
}

/// A slot's colour as FieldGeometry.propParts finds it: the first of the prop's own role, the food's and the home
/// club's recipes that names it, else the library's.
static void prop_slot_colour(const sc_package *pkg, const char *own, int slot, double out[3]) {
    const char *roles[3] = {own, "prop.hotDog", "team.home"};
    for (int r = 0; r < 3; r++) {
        const sc_json *c = sc_json_get(sc_json_get(sc_json_get(sc_package_recipe(pkg, roles[r], NULL), "parameters"), "colors"), fc_slot_name(slot));
        if (c && c->type == SC_JSON_ARRAY && c->count == 3) {
            for (int k = 0; k < 3; k++) {
                out[k] = c->items[k]->number;
            }
            return;
        }
    }
    float rgb[3];
    fc_slot_default_color(slot, rgb);
    for (int k = 0; k < 3; k++) {
        out[k] = rgb[k];
    }
}

static void face_expectation(drawn_expectation *e, bool constructed, bool rounded) {
    static const char *const signals[6] = {"pensive", "happy", "alarmed", "whistling", "tongueOut", "exasperated"};
    static char names[6][24];
    fc_part pupils[2];
    sc_collectible_pupils(constructed, rounded, pupils);
    e->mesh_names[0] = "pupils";
    sc_person_tessellate(pupils, 2, NULL, false, &e->meshes[0]);
    for (int k = 0; k < 6; k++) {
        fc_face_strip strips[2];
        int n = sc_collectible_mouth(constructed, rounded, k, strips);
        snprintf(names[k], sizeof names[k], "mouth.%s", signals[k]);
        e->mesh_names[1 + k] = names[k];
        sc_person_append_strips(strips, n, 0, &e->meshes[1 + k]);
    }
    e->mesh_count = 7;
    const float *colours[3] = {sc_collectible_ink, sc_collectible_open, sc_collectible_tongue};
    const int paints[3] = {FC_PAINT_INK, FC_PAINT_OPEN, FC_PAINT_TONGUE};
    for (int k = 0; k < 3; k++) {
        e->paint_names[paints[k]] = sc_person_paint_names[paints[k]];
        for (int c = 0; c < 3; c++) {
            e->srgb[paints[k]][c] = colours[k][c];
        }
    }
}

/// The face's file, and the face itself: the pupils on the head's surface, one size apart from the expression, the
/// mouths lifted off it, Field's registered on one face point (chapter 22), six distinct mouths.
void expect_collectible_face(const sc_package *pkg, const sc_baked *a, bool constructed, bool rounded, float roughness) {
    drawn_expectation *e = calloc(1, sizeof *e);
    face_expectation(e, constructed, rounded);
    float pivot[3];
    sc_collectible_pivot(constructed, pivot);
    e->roughness = roughness, e->library = constructed, e->pivot = pivot;
    expect_drawn_file(pkg, a, e);
    free(e);
    // The head the face sits on.
    float centre[3] = {0, 0.25f, 0}, r[3] = {0.085f, 0.085f, 0.085f};
    if (constructed) {
        fc_part head[16];
        int n = sc_collectible_head_parts(head, 16);
        for (int i = 0; i < n; i++) {
            if (strcmp(head[i].name, "doll-head") == 0) {
                memcpy(centre, head[i].centre, sizeof centre);
                memcpy(r, head[i].radii, sizeof r);
            }
        }
    }
    bool curved = constructed || rounded;
    fc_part pupils[2];
    sc_collectible_pupils(constructed, rounded, pupils);
    double surface = 0;
    for (int k = 0; k < 2; k++) {
        double u[3];
        for (int c = 0; c < 3; c++) {
            u[c] = (pupils[k].centre[c] - centre[c]) / r[c];
        }
        // On the ellipsoid where the face curves, on the box's front (z = -1) where it is flat.
        surface = fmax(surface, curved ? fabs(u[0] * u[0] + u[1] * u[1] + u[2] * u[2] - 1) : fabs(u[2] + 1));
    }
    CHECK(surface < 1e-5 && pupils[0].centre[0] < 0 && pupils[1].centre[0] > 0 && pupils[0].radii[0] == pupils[1].radii[0] &&
              pupils[0].shape == (curved ? 0 : 1),
          "%s: a pupil each side, on the head's front (%.2g off)", a->name, surface);
    double lifted = 1, centres[6];
    bool distinct = true;
    fc_face_strip mouths[6][2];
    int counts[6];
    for (int s = 0; s < 6; s++) {
        counts[s] = sc_collectible_mouth(constructed, rounded, s, mouths[s]);
        float lo = 1e9f, hi = -1e9f;
        for (int k = 0; k < counts[s]; k++) {
            const fc_face_strip *m = &mouths[s][k];
            for (int i = 0; i < m->upperCount + m->lowerCount; i++) {
                const float *p = i < m->upperCount ? m->upper[i] : m->lower[i - m->upperCount];
                if (k == 0) {
                    lo = fminf(lo, p[1]), hi = fmaxf(hi, p[1]);
                }
                // In front of the face by the lift: Field's on the ellipsoid's front, Shapes' off the box's.
                double z = curved ? centre[2] - r[2] * sqrt(fmax(0, 1 - pow((p[0] - centre[0]) / r[0], 2) - pow((p[1] - centre[1]) / r[1], 2)))
                                  : centre[2] - r[2];
                lifted = fmin(lifted, z - p[2]);
            }
        }
        centres[s] = (lo + hi) / 2;
        for (int t = 0; t < s; t++) {
            distinct = distinct && !(counts[s] == counts[t] && memcmp(mouths[s], mouths[t], sizeof(fc_face_strip) * (size_t)counts[s]) == 0);
        }
    }
    double spread = 0;
    for (int s = 1; s < 6; s++) {
        spread = fmax(spread, fabs(centres[s] - centres[0]));
    }
    CHECK(lifted > 0.0015 && distinct && counts[FC_SIGNAL_TONGUE_OUT] == 2,
          "%s: six distinct mouths, every point at least 1.5 mm in front of the face (%.2g m)", a->name, lifted);
    CHECK(!curved || spread < 1e-6, "%s: every visible mouth centred on one height (spread %.2g m)", a->name, spread);
}

/// The Field finish must still fit the wrist and both hands in the original poses.
static void expect_field_gear(int prop, const fc_part *parts, int n) {
    if (prop == FC_PROP_GLOVE) {
        bool pocket = false, front = false, back = false;
        for (int k = 0; k < n; k++) {
            const fc_part *p = &parts[k];
            pocket |= p->slot == FC_SLOT_GLOVE_POCKET && p->centre[2] > 0;
            if (strcmp(p->name, "glove-lace") == 0) {
                front |= p->centre[2] > 0;
                back |= p->centre[2] < 0;
            }
        }
        fc_part heel;
        fc_prop_parts(prop, NULL, &heel, 1);
        CHECK(n > 0 && !memcmp(&heel, parts, sizeof heel) && pocket && front && back,
              "the glove keeps its wrist anchor, forward pocket and laces on both faces");
    } else {
        const float u = 0.84f / 181.5f;
        bool knob = false, grip = false, tip = false;
        for (int k = 0; k < n; k++) {
            const fc_part *p = &parts[k];
            float low = p->centre[1] - p->radii[1], high = p->centre[1] + p->radii[1];
            knob |= !strcmp(p->name, "bat-knob") && fabsf(low) < 1e-6f;
            grip |= p->slot == FC_SLOT_BAT_GRIP && low < 16 * u && high > 41 * u;
            tip |= !strcmp(p->name, "bat-barrel") && fabsf(high - 210 * u) < 1e-6f;
        }
        CHECK(knob && grip && tip, "the wrap covers both hand centres and the bat keeps its knob-to-tip span");
    }
}

/// The Field props drawn with the people: the library's parts as the scene takes them, MeshBuilder's tessellation,
/// the package's slot colours on matte cloth.
static void expect_drawn_field(const sc_package *pkg, const sc_bake *b) {
    float pivot[3];
    sc_collectible_pivot(true, pivot);
    static const struct {
        const char *name;
        int prop;
    } props[] = {{"prop-glove", FC_PROP_GLOVE},
                 {"prop-bat", FC_PROP_BAT},
                 {"prop-collectible-body", FC_PROP_COLLECTIBLE_BODY},
                 {"prop-collectible-body-lit", FC_PROP_COLLECTIBLE_BODY},
                 {"prop-collectible-head", FC_PROP_COLLECTIBLE_HEAD}};
    const char *own[] = {"prop.glove", "prop.bat", "prop.collectible", "prop.collectible", "prop.collectible"};
    for (size_t i = 0; i < sizeof props / sizeof props[0]; i++) {
        const sc_baked *a = NULL;
        for (int k = 0; k < b->count; k++) {
            a = strcmp(b->assets[k].name, props[i].name) == 0 ? &b->assets[k] : a;
        }
        fc_part parts[64];
        int n;
        fc_params *q = fc_params_create();
        fc_params_set(q, "collectible.lit", i == 3);
        fc_params_set(q, "prop.fieldFinish", 1);
        if (i < 2) {
            n = fc_prop_parts(props[i].prop, q, parts, 64);
            expect_field_gear(props[i].prop, parts, n);
        } else if (i < 4) {
            n = sc_collectible_body_parts(i == 3, parts, 64);
        } else {
            n = sc_collectible_head_parts(parts, 64);
        }
        // The split as the scene makes it: the body is the library's body but its neck; the head is that neck and the
        // library's head; lit, only the rim changes slot.
        fc_part library[64], head[64];
        int nl = fc_prop_parts(i < 2 ? props[i].prop : FC_PROP_COLLECTIBLE_BODY, q, library, 64);
        int nh = fc_prop_parts(FC_PROP_COLLECTIBLE_HEAD, q, head, 64);
        fc_params_destroy(q);
        bool split = true;
        if (i == 2 || i == 3) {
            int k = 0;
            for (int j = 0; j < nl; j++) {
                if (strcmp(library[j].name, "doll-neck") != 0) {
                    split = split && k < n && memcmp(&parts[k], &library[j], sizeof(fc_part)) == 0;
                    k++;
                }
            }
            split = split && k == n && n == nl - 1;
            for (int j = 0; i == 3 && j < n; j++) {
                split = split && (strcmp(parts[j].name, "doll-rim") == 0) == (parts[j].slot == FC_SLOT_LIT);
            }
        } else if (i == 4) {
            split = n == nh + 1 && strcmp(parts[0].name, "doll-neck") == 0 && memcmp(&parts[1], head, sizeof(fc_part) * (size_t)nh) == 0;
            for (int j = 0; j < nl; j++) {
                split = split && (strcmp(library[j].name, "doll-neck") != 0 || memcmp(&library[j], &parts[0], sizeof(fc_part)) == 0);
            }
        } else {
            split = n == nl && memcmp(parts, library, sizeof(fc_part) * (size_t)n) == 0;
        }
        CHECK(split, "%s: the library's parts, as the scene splits them", props[i].name);
        drawn_expectation *e = calloc(1, sizeof *e);
        e->mesh_count = 1, e->mesh_names[0] = props[i].name, e->roughness = 0.82f, e->library = true, e->pivot = i == 4 ? pivot : NULL;
        sc_person_tessellate(parts, n, NULL, false, &e->meshes[0]);
        for (int k = 0; k < e->meshes[0].count; k++) {
            int slot = e->meshes[0].batch[k].paint;
            e->paint_names[slot] = fc_slot_name(slot);
            prop_slot_colour(pkg, own[i], slot, e->srgb[slot]);
        }
        expect_drawn_file(pkg, a, e);
        free(e);
    }
    const sc_baked *face = NULL;
    for (int k = 0; k < b->count; k++) {
        face = strcmp(b->assets[k].name, "prop-collectible-face") == 0 ? &b->assets[k] : face;
    }
    expect_collectible_face(pkg, face, true, true, 0.82f);
    // The pivot: the top of the ribbed collar, where the neck meets it.
    fc_part body[64];
    int n = sc_collectible_body_parts(false, body, 64);
    float top = -1;
    for (int i = 0; i < n; i++) {
        top = strcmp(body[i].name, "doll-collar") == 0 ? fmaxf(top, body[i].centre[1] + body[i].radii[1]) : top;
    }
    CHECK(pivot[0] == 0 && pivot[1] == top && pivot[2] == 0 && top > 0, "the head turns about the collar's top, %.4f m up", (double)top);
    // The neck and skull turn as a unit. Check the join at both ends of the neck.
    fc_part head[64];
    n = sc_collectible_head_parts(head, 64);
    const fc_part *neck = NULL, *skull = NULL;
    for (int i = 0; i < n; i++) {
        if (strcmp(head[i].name, "doll-neck") == 0) {
            neck = &head[i];
        } else if (strcmp(head[i].name, "doll-head") == 0) {
            skull = &head[i];
        }
    }
    CHECK(neck && skull && neck->centre[1] - neck->radii[1] < top &&
              neck->centre[1] + neck->radii[1] > skull->centre[1] - skull->radii[1],
          "the tilted miniature stays connected from collar to head");
}

/// FaceArt's rounded mouths are the library's: rebuilt on a Field person with fc_figure_mouth's registration, they
/// are its strips bit for bit.
static void face_art_is_the_library(const sc_package *pkg) {
    sc_person person;
    char error[256];
    if (!sc_person_load(pkg, "spectator.adult", 0, &person, error, sizeof error)) {
        CHECK(false, "a Field adult loads: %s", error);
        return;
    }
    bool same = true;
    for (int s = 0; s < 6; s++) {
        fc_face_strip library[2], mine[2];
        int n = fc_figure_mouth(&person.build, &person.face, &person.rest, s, library, 2);
        sc_mouth_shape shapes[2];
        int m = sc_face_art_mouths(s, true, shapes);
        float offset = person.face.mouthHeight + 0.45f + fc_figure_mouth_shift(s);
        same = same && n == m;
        for (int k = 0; same && k < m; k++) {
            memset(&mine[k], 0, sizeof mine[k]);
            float lift = shapes[k].fill == FC_PAINT_TONGUE ? 0.006f : 0.004f;
            mine[k].upperCount = shapes[k].upper_count, mine[k].lowerCount = shapes[k].lower_count;
            for (int i = 0; i < shapes[k].upper_count; i++) {
                fc_figure_face_point(&person.build, &person.rest, shapes[k].upper[i][0], shapes[k].upper[i][1] + offset, lift, mine[k].upper[i]);
            }
            for (int i = 0; i < shapes[k].lower_count; i++) {
                fc_figure_face_point(&person.build, &person.rest, shapes[k].lower[i][0], shapes[k].lower[i][1] + offset, lift, mine[k].lower[i]);
            }
            same = shapes[k].fill == library[k].paint && mine[k].upperCount == library[k].upperCount && mine[k].lowerCount == library[k].lowerCount &&
                   memcmp(mine[k].upper, library[k].upper, sizeof mine[k].upper) == 0 && memcmp(mine[k].lower, library[k].lower, sizeof mine[k].lower) == 0;
        }
    }
    CHECK(same, "FaceArt's rounded mouths, as the collectible wears them, are the library's");
}

/// The Swift the drawn props and the collectible's face follow, pinned (no Swift runs on Linux).
static void drawn_pins(void) {
    static const swift_pin pins[] = {
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func turned(_ p",
         "6776c41f7c1bf6d3083c152af9f09d5968eb811dc8708f74796484466f060aca"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func mouthShift(_ signal",
         "85f4b2715b05718b9cc6ffb44856fe1398a1b468cc39ec9b28986dbebf9b17b1"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func constructed(_ skin",
         "13de2dea46d2cc62e08e7d94e0a5163978e9b5ff89e0ccfed6d39d5ebdafe1d8"},
        {"Sources/StadiumKit/Model/Portraits.swift", "    static func constructedModel(_ built",
         "2040b33a2682af219dd3c58354f58b06a50e54395b5dec385219142ac53b38eb"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "    static func propParts(_ prop: Prop",
         "0a676b24ee1e0c021c7623ba7c8034ce2be59e212829a404c3972004f12636b7"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "    static func propColours(_ prop: Prop",
         "de5e604f0487ae8cac5a1ed52bf61df1f763e334e1fb754deb113b55319ab27c"},
        {"Sources/StadiumKit/Model/FieldGeometry.swift", "    private static func propParameters(unit",
         "3bb6c591309e4ea76f4ab70a3b5cb076fdd0d055d8c6be4170c933688215123b"},
        {"Sources/StadiumKit/Presentation/FieldCast.swift", "    static func bat(through d",
         "93276207c10c078c77ca8e34604965fe17d19920e15853a2071fd0423d783b25"},
        {"Sources/StadiumKit/Presentation/FieldCast.swift", "    static func glove(on d",
         "4059072fb00d9929678eab192e8ad538651a289169c24b6c3f505cb9f00886c0"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
}

// MARK: Support files

/// A wheelchair part's file: no skin; its near and distant meshes (the box has one), each on an untransformed root
/// node, the Field finish bit for bit; the support's paints as matte, culled cloth in
/// the package's colours; the profile, frame and provenance in the asset's extras.
static void expect_support_file(const sc_package *pkg, int part, const sc_baked *a) {
    const char *name = sc_wheelchair_part_names[part];
    sc_glb_file f;
    char error[256];
    if (!a || !sc_glb_read(a->data, a->size, &f, error, sizeof error)) {
        CHECK(false, "%s is baked and reads back", name);
        return;
    }
    int count = part == SC_WHEELCHAIR_BOX ? 1 : 2;
    const sc_json *meshes = sc_json_get(f.json, "meshes"), *nodes = sc_json_get(f.json, "nodes"), *materials = sc_json_get(f.json, "materials");
    const sc_json *colours = sc_json_get(sc_json_get(sc_package_recipe(pkg, "support.wheelchair", NULL), "parameters"), "colors");
    bool layout = meshes && meshes->count == count && nodes && nodes->count == count && !sc_json_get(f.json, "skins");
    bool same = layout, painted = layout;
    for (int m = 0; layout && m < count; m++) {
        char mesh_name[48];
        snprintf(mesh_name, sizeof mesh_name, "%s%s", name, m == 1 ? "-distant" : "");
        const sc_json *node = nodes->items[m];
        layout = layout && strcmp(sc_json_get(meshes->items[m], "name")->string, mesh_name) == 0 &&
                 strcmp(sc_json_get(node, "name")->string, mesh_name) == 0 && sc_json_get(node, "mesh")->integer == m &&
                 !sc_json_get(node, "translation") && !sc_json_get(node, "rotation") && !sc_json_get(node, "skin");
        sc_person_batches expected = {0};
        sc_field_wheelchair_mesh(part, m == 1, &expected);
        if (part == SC_WHEELCHAIR_WHEELS) {
            unsigned contacts = 0;
            bool bounds = true;
            for (int k = 0; k < expected.count; k++) {
                const sc_person_batch *e = &expected.batch[k];
                for (uint32_t j = 0; j < e->vertex_count; j++) {
                    const float *v = e->positions + 3 * j;
                    bounds = bounds && v[1] >= -1e-6f && fabsf(v[0]) <= 0.3381f;
                    if (e->paint == SC_SUPPORT_TYRE && fabsf(v[1]) < 1e-6f) {
                        contacts |= 1u << ((v[0] > 0 ? 1 : 0) + (v[2] < 0 ? 2 : 0));
                    }
                }
            }
            CHECK(bounds && contacts == 15, "%s: both tyres and both casters meet the deck within the hand rims", mesh_name);
        }
        const sc_json *prims = sc_json_get(meshes->items[m], "primitives");
        same = same && prims->count == expected.count;
        for (int k = 0; same && k < prims->count; k++) {
            const sc_person_batch *e = &expected.batch[k];
            const sc_json *attributes = sc_json_get(prims->items[k], "attributes");
            uint32_t np = 0, nn = 0, ni = 0;
            float *pos = sc_glb_floats(&f, (int)sc_json_get(attributes, "POSITION")->integer, &np);
            float *nor = sc_glb_floats(&f, (int)sc_json_get(attributes, "NORMAL")->integer, &nn);
            uint32_t *idx = sc_glb_indices(&f, (int)sc_json_get(prims->items[k], "indices")->integer, &ni);
            same = pos && nor && idx && np == e->vertex_count && nn == np && ni == e->index_count &&
                   memcmp(pos, e->positions, 12 * (size_t)np) == 0 && memcmp(nor, e->normals, 12 * (size_t)np) == 0 &&
                   memcmp(idx, e->indices, 4 * (size_t)ni) == 0 && !sc_json_get(attributes, "JOINTS_0");
            free(pos);
            free(nor);
            free(idx);
            const sc_json *material = materials->items[sc_json_get(prims->items[k], "material")->integer];
            const sc_json *pbr = sc_json_get(material, "pbrMetallicRoughness"), *base = sc_json_get(pbr, "baseColorFactor");
            const sc_json *srgb = sc_json_get(colours, sc_support_paint_names[e->paint]);
            bool ok = strcmp(sc_json_get(material, "name")->string, sc_support_paint_names[e->paint]) == 0 &&
                      (float)sc_json_get(pbr, "roughnessFactor")->number == 0.82f && sc_json_get(pbr, "metallicFactor")->number == 0 &&
                      !sc_json_get(material, "doubleSided") && srgb && srgb->count == 3;
            for (int c = 0; ok && c < 3; c++) {
                double v = srgb->items[c]->number, l = v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
                ok = (float)base->items[c]->number == (float)l;
            }
            painted = painted && ok;
        }
        sc_person_batches_free(&expected);
    }
    CHECK(layout, "%s: %d mesh(es), each on an untransformed root node, no skin", name, count);
    CHECK(same, "%s: Field support batches, bit for bit, near and distant", name);
    CHECK(painted, "%s: the package's support colours on matte, culled cloth", name);
    const sc_json *extras = sc_json_get(sc_json_get(f.json, "asset"), "extras");
    const sc_json *recipes = extras ? sc_json_get(extras, "recipes") : NULL;
    CHECK(extras && strcmp(sc_json_get(extras, "profile")->string, SC_GLB_PROFILE_SUPPORT) == 0 &&
              strcmp(sc_json_get(extras, "asset")->string, name) == 0 &&
              strcmp(sc_json_get(extras, "frame")->string, a->frame) == 0 && sc_json_get(extras, "about") && recipes && recipes->count == 1 &&
              strcmp(sc_json_get(recipes->items[0], "role")->string, "support.wheelchair") == 0 &&
              strcmp(sc_json_get(sc_json_get(extras, "package"), "digest")->string, field_digest) == 0,
          "%s carries its profile, frame and provenance", name);
    sc_glb_file_free(&f);
}

/// The chair and turf carry the same placement and finish parameters as the baked models.
static void expect_place_extras(const sc_package *pkg, const sc_bake *b) {
    const sc_baked *chair = baked_named(b, "seat-chair"), *wear = baked_named(b, "wear");
    sc_glb_file f;
    char error[256];
    if (!chair || !sc_glb_read(chair->data, chair->size, &f, error, sizeof error)) {
        CHECK(false, "seat-chair reads back");
        return;
    }
    const sc_json *seating = sc_json_get(sc_json_get(sc_json_get(f.json, "nodes")->items[0], "extras"), "seating");
    fc_params *kept = sc_seating_parameters(seating), *venue = sc_bake_venue_parameters(pkg);
    CHECK(fc_params_get(venue, "fascia.text.length", -1) == 0, "Field omits the old lettering behind the painted clubhouse sign");
    CHECK(fc_params_get(venue, "fascia.mark", 1) == 0, "Field omits the old home mark behind MarVES");
    fc_mesh *a = fc_mesh_create(), *c = fc_mesh_create();
    fc_seat member = {0, 2.0f, 0, 0, 0.7f, 1};
    fc_build_seating(a, venue, &member, 1);
    if (kept) {
        sc_seating_draw(c, kept, &member, 1);
    }
    bool same = kept && fc_mesh_triangle_total(a) == fc_mesh_triangle_total(c) && fc_mesh_triangle_total(a) > 1000;
    for (int s = 0; same && s < fc_slot_count(); s++) {
        uint32_t vertices = fc_mesh_vertex_count(a, s);
        same = vertices == fc_mesh_vertex_count(c, s) &&
               (vertices == 0 || memcmp(fc_mesh_positions(a, s), fc_mesh_positions(c, s), 12 * (size_t)vertices) == 0);
    }
    CHECK(same, "seat-chair's seating parameters rebuild the bake's seating");
    fc_mesh_destroy(a);
    fc_mesh_destroy(c);
    fc_params_destroy(venue);
    if (kept) {
        fc_params_destroy(kept);
    }
    sc_glb_file_free(&f);
    if (!wear || !sc_glb_read(wear->data, wear->size, &f, error, sizeof error)) {
        CHECK(false, "wear reads back");
        return;
    }
    const sc_json *w = sc_json_get(sc_json_get(sc_json_get(f.json, "nodes")->items[0], "extras"), "wear");
    const sc_json *parameters = sc_json_get(w, "parameters");
    const sc_json *height = sc_json_get(parameters, "wear.height");
    CHECK(height && height->number == 0.012 && sc_json_get(w, "cell")->number == 0.2, "wear carries the effect's height and the grid's cell");
    const sc_json *finish = sc_json_get(parameters, "wear.fieldFinish");
    const sc_json *cx = sc_json_get(parameters, "field.cx"), *cz = sc_json_get(parameters, "field.cz");
    sc_ground centre = sc_field_centre();
    CHECK(finish && finish->number == 1 && cx && cz && cx->number == sc_fixed_to_double(centre.x) &&
              cz->number == sc_fixed_to_double(centre.z), "runtime wear follows the baked ring tangent");
    sc_glb_file_free(&f);
}

/// The diamond in fc_venue.c uses |x| + |z - 19.4|. Its infield grass, clay and edging sit at
/// different heights. Coordinates in the file have stadium z negated.
typedef enum field_surface { GRASS, MOWN, INFIELD, CLAY_BED, CLAY_EDGE, RAKE, CHALK, LEFT_BOX, RIGHT_BOX, RUBBER } field_surface;

static bool on_ground(const float *v, field_surface surface, double radius) {
    double x = fabs(v[0]), z = -v[2], d = x + fabs(z - 19.4);
    if (surface == GRASS) {
        return radius >= 40 && radius <= 61 && d > 21.82 && v[1] > 0.004f && v[1] < 0.012f;
    }
    if (surface == MOWN) {
        return radius < 66 && d > 21.82 && v[1] == 0.002f;
    }
    if (surface == INFIELD) {
        return d <= 12.7279 + 1e-5 && v[1] == 0.016f;
    }
    if (surface == RUBBER) {
        return fabs(x - 0.305) < 1e-5 && fabs(fabs(z - 18.44) - 0.076) < 1e-5 && fabs(v[1] - 0.254) < 1e-5;
    }
    if (surface == LEFT_BOX || surface == RIGHT_BOX) {
        // The boxes flank home plate. Keep the interiors open and the chalk clear of the foul lines.
        double margin = fmin(fmin(x - 0.40, 1.36 - x), fmin(z + 1.04, 0.30 - z));
        return (v[0] < 0) == (surface == LEFT_BOX) && margin >= -1e-5 && margin <= 0.06501 &&
               x - z >= 0.09 && d < 21.8132 && v[1] == 0.031f;
    }
    if (surface == CHALK) {
        // At home one corner of each line falls across x = 0. Try the two baselines independently.
        for (int side = -1; side <= 1; side += 2) {
            double along = side * v[0] + z, across = side * v[0] - z;
            if (along >= -1e-5 && along <= 2 * 66 * 0.7071 + 1e-5 && fabs(fabs(across) - 0.07071068) < 1e-5) {
                return v[1] == 0.031f;
            }
        }
        return false;
    }
    if (surface == CLAY_EDGE) {
        return d >= 21.2132 - 1e-5 && d <= 21.8132 + 1e-5 && v[1] == 0.009f;
    }
    if (surface == CLAY_BED) {
        return d >= 12.7279 - 1e-5 && d <= 21.2132 + 1e-5 && v[1] == 0.011f;
    }
    bool base = (x < 0.35 && (fabs(z) < 0.35 || fabs(z - 38.8) < 0.35)) || (fabs(x - 19.4) < 0.35 && fabs(z - 19.4) < 0.35);
    return d > 12.73 && d < 21.21 && v[1] == 0.012f && !base && (z < 0 || fabs(x - z) > 0.085);
}

/// Each stair runs midway between two occupied seat positions, starting between seats 3 and 4.
/// All three corners must stay on the same side of the full 1.6 m opening. Opposite stairs share an axis.
static bool clear_stairs(const sc_stands *s, const float *a, const float *b, const float *c) {
    double cx = sc_fixed_to_double(s->centre.x), cz = sc_fixed_to_double(s->centre.z);
    for (int seat = 3; seat < s->seats / 2; seat += 8) {
        double angle = (sc_fixed_to_double(sc_stands_bearing(s, seat)) - 0.5 / s->seats) * 6.283185307179586;
        double x = cos(angle), z = sin(angle);
        double da = (a[0] - cx) * x + (a[2] + cz) * z;
        double db = (b[0] - cx) * x + (b[2] + cz) * z;
        double dc = (c[0] - cx) * x + (c[2] + cz) * z;
        if (!(da > 0.8 && db > 0.8 && dc > 0.8) && !(da < -0.8 && db < -0.8 && dc < -0.8)) {
            return false;
        }
    }
    return true;
}

/// Verify the scene additions after export. A ribbon spanning the badge would have safe endpoints,
/// so check that each triangle stays on one side of the plate.
static void expect_daylight(const sc_package *pkg, const sc_bake *b, const char *name) {
    const sc_baked *a = baked_named(b, name);
    sc_glb_file f;
    char error[256];
    if (!a || !sc_glb_read(a->data, a->size, &f, error, sizeof error)) {
        CHECK(false, "%s reads back", name);
        return;
    }
    bool trim = strcmp(name, "board-trim") == 0, terrace = strcmp(name, "terrace") == 0, grounds = strcmp(name, "grounds") == 0;
    bool outfield = !strcmp(name, "outfield"), trees = false, buildings = false;
    const sc_json *nodes = sc_json_get(f.json, "nodes"), *meshes = sc_json_get(f.json, "meshes");
    const sc_json *root = nodes && nodes->count == 1 ? nodes->items[0] : NULL;
    const sc_json *prims = meshes && meshes->count == 1 ? sc_json_get(meshes->items[0], "primitives") : NULL;
    const sc_json *t = sc_json_get(root, "translation"), *r = sc_json_get(root, "rotation");
    const sc_json *extras = sc_json_get(sc_json_get(f.json, "asset"), "extras");
    const sc_json *digest = sc_json_get(sc_json_get(extras, "package"), "digest"), *recipes = sc_json_get(extras, "recipes");
    CHECK(digest && strcmp(digest->string, field_digest) == 0 && recipes && recipes->count > 0, "%s carries Field's pin and recipe sources", name);
    bool placed = root && !sc_json_get(root, "scale") && !sc_json_get(root, "matrix");
    float lo[3] = {0}, hi[3] = {0};
    if (trim) {
        sc_stadium_parameters p;
        sc_stadium_parameters_default(&p);
        sc_glb_trs board = sc_bake_board_placement(&p);
        placed = placed && !strcmp(a->frame, "board") && t && t->count == 3 && r && r->count == 4;
        for (int k = 0; placed && k < 4; k++) {
            placed = (float)r->items[k]->number == board.rotation[k] && (k == 3 || (float)t->items[k]->number == board.translation[k]);
        }
        fc_mesh *housing = fc_mesh_create();
        CHECK(sc_bake_field_mesh(pkg, "board", housing) && fc_mesh_bounds(housing, FC_SLOT_HOME_ACCENT, lo, hi), "the housing's badge plate");
        float hw = (float)sc_fixed_to_double(p.jumbotron_width) / 2, hh = (float)sc_fixed_to_double(p.jumbotron_height) / 2;
        const int accents[] = {FC_SLOT_HOOD_RED, FC_SLOT_FASCIA};
        for (int i = 0; i < 2; i++) {
            int slot = accents[i];
            const float *pos = fc_mesh_positions(housing, slot);
            const uint32_t *idx = fc_mesh_indices(housing, slot);
            uint32_t n = fc_mesh_index_count(housing, slot);
            bool outside = n > 0 && n % 3 == 0;
            for (uint32_t j = 0; outside && j < n; j += 3) {
                const float *v0 = pos + 3 * idx[j], *v1 = pos + 3 * idx[j + 1], *v2 = pos + 3 * idx[j + 2];
                outside = (v0[0] < -hw && v1[0] < -hw && v2[0] < -hw) || (v0[0] > hw && v1[0] > hw && v2[0] > hw) ||
                          (v0[1] < -hh && v1[1] < -hh && v2[1] < -hh);
            }
            CHECK(outside, "housing accent %d stays clear of the live screen", slot);
        }
        fc_mesh_destroy(housing);
    } else {
        placed = placed && !strcmp(a->frame, "scene") && !t && !r;
    }
    CHECK(placed, "%s uses the %s frame", name, trim ? "housing's" : "scene's");
    sc_ground centre = sc_field_centre();
    sc_stands stands;
    sc_stands_stadium(&stands);
    double area_by_surface[RUBBER + 1] = {0};
    bool tiers[SC_STANDS_MAX_ROWS] = {false}, high = false, passages = true;
    static const char *const inks[] = {"margoBlack", "margoCyan", "margoRed", "vesPaint", "vesBlue"};
    bool letters_only = true;
    const sc_json *materials = sc_json_get(f.json, "materials");
    bool clear = prims && prims->count > 0, left = false, right = false;
    for (int i = 0; clear && i < prims->count; i++) {
        decoded d = decode(&f, prims->items[i]);
        clear = d.positions && d.indices && d.corners >= 3 && d.corners % 3 == 0;
        field_surface surface = GRASS;
        bool ink = false, city = false;
        if (grounds || terrace || outfield) {
            const sc_json *m = sc_json_get(prims->items[i], "material");
            const sc_json *material = m && materials && m->integer >= 0 && m->integer < materials->count ? materials->items[m->integer] : NULL;
            const sc_json *paint = sc_json_get(material, "name");
            const char *key = paint && paint->string ? paint->string : "";
            if (outfield) {
                city = !strncmp(key, "city.", 5);
                clear = clear && (city || !strncmp(key, "grove.", 6));
            } else if (terrace) {
                for (int j = 0; j < 5; j++) {
                    ink |= !strcmp(key, inks[j]);
                }
            } else if (!strcmp(key, "chalk")) {
                surface = CHALK;
            } else if (!strcmp(key, "clay.edge")) {
                surface = CLAY_EDGE;
            } else if (!strcmp(key, "clay.bed")) {
                surface = CLAY_BED;
            } else if (!strncmp(key, "clay.", 5)) {
                surface = RAKE;
            } else if (!strncmp(key, "turf.mown.", 10)) {
                surface = MOWN;
            } else if (strncmp(key, "turf.", 5)) {
                clear = false;
            }
        }
        for (uint32_t k = 0; clear && k < d.corners; k++) {
            if (d.indices[k] >= d.vertices) {
                clear = false;
                break;
            }
            const float *v = d.positions + 3 * d.indices[k];
            double radius = hypot(v[0] - sc_fixed_to_double(centre.x), v[2] + sc_fixed_to_double(centre.z));
            if (trim) {
                float first = d.positions[3 * d.indices[k - k % 3]];
                clear = (first < 0 ? v[0] < lo[0] : v[0] > hi[0]) && v[1] > lo[1] && v[1] < hi[1] && v[2] > lo[2] && v[2] <= 0.25f;
                left |= first < 0;
                right |= first > 0;
            } else if (terrace) {
                clear = radius > 67 && radius < 86 && v[1] >= 1 && v[1] <= 15;
                high |= radius > 80 && v[1] > 9;
                // The clubhouse is set back beyond the awnings. Only the five inks belong there.
                if (radius > 82) {
                    letters_only &= ink;
                }
                // Exclude the continuous front coping and the concourse beyond the rear seats.
                if (k % 3 == 2 && radius > 69 && radius < 79) {
                    passages &= clear_stairs(&stands, d.positions + 3 * d.indices[k - 2], d.positions + 3 * d.indices[k - 1], v);
                }
                for (int row = 0; row < stands.row_count; row++) {
                    double lift = v[1] - sc_fixed_to_double(stands.rows[row].base);
                    tiers[row] |= fabs(radius - sc_fixed_to_double(stands.rows[row].radius)) < 1 && lift >= 0 && lift < 0.025;
                }
            } else if (grounds) {
                // All white markings share one material. Classify by the triangle's first vertex.
                field_surface part = surface;
                if (surface == MOWN && d.positions[3 * d.indices[k - k % 3] + 1] > 0.01f) {
                    part = INFIELD;
                } else if (surface == CHALK) {
                    const float *first = d.positions + 3 * d.indices[k - k % 3];
                    if (first[1] > 0.2f) {
                        part = RUBBER;
                    } else if (fabsf(first[0]) + first[2] > 0.09f) {
                        part = first[0] < 0 ? LEFT_BOX : RIGHT_BOX;
                    }
                }
                clear = on_ground(v, part, radius);
                // Single-sided marks must be visible from above, even with backface culling enabled.
                if (k % 3 == 2) {
                    const float *a0 = d.positions + 3 * d.indices[k - 2], *a1 = d.positions + 3 * d.indices[k - 1];
                    double area = 0.5 * ((a1[2] - a0[2]) * (v[0] - a0[0]) - (a1[0] - a0[0]) * (v[2] - a0[2]));
                    clear = clear && area > 0;
                    area_by_surface[part] += area;
                }
            } else if (outfield) {
                clear = radius > (city ? 103 : 82) && radius < 330 && v[1] >= 0 && v[1] <= 72;
                trees |= !city && v[1] > 17;
                buildings |= city && v[1] > 40;
            } else {
                clear = radius > 820 && v[1] > 0 && hypot(radius, v[1]) < 3000;
            }
        }
        release(&d);
    }
    if (terrace) {
        // The ink is unlit so the colours on the sign survive the lighting pass.
        CHECK(letters_only, "MarVES has no backing or end stripes");
        // The sign brief specifies CMYK percentages, in the same order as inks above.
        // Quantize once in sRGB, then check the paint and its linear glTF representation.
        static const int cmyk[][4] = {{0, 0, 0, 100}, {86, 8, 0, 0}, {0, 86, 63, 0}, {0, 100, 63, 12}, {100, 67, 0, 23}};
        for (int k = 0; k < 5; k++) {
            bool found = false;
            for (int j = 0; materials && j < materials->count; j++) {
                const sc_json *m = materials->items[j], *key = sc_json_get(m, "name");
                if (!key || !key->string || strcmp(key->string, inks[k])) {
                    continue;
                }
                const sc_json *paint = sc_json_get(sc_json_get(m, "extras"), "srgb");
                const sc_json *base = sc_json_get(sc_json_get(m, "pbrMetallicRoughness"), "baseColorFactor");
                found = paint && paint->count == 3 && base && base->count == 4 && base->items[3]->number == 1 &&
                        sc_json_get(sc_json_get(m, "extensions"), "KHR_materials_unlit");
                for (int c = 0; found && c < 3; c++) {
                    double want = round(255.0 * (100 - cmyk[k][c]) * (100 - cmyk[k][3]) / 10000) / 255;
                    double linear = want <= 0.04045 ? want / 12.92 : pow((want + 0.055) / 1.055, 2.4);
                    found = (float)paint->items[c]->number == (float)want && (float)base->items[c]->number == (float)linear;
                }
            }
            CHECK(found, "MarVES sign ink %s", inks[k]);
        }
        CHECK(clear && high, "terrace trim reaches the concourse, outside the field and below the board");
        CHECK(passages, "the bunting, risers and shade strips stay out of the eight stairways");
        for (int row = 0; row < stands.row_count; row++) {
            CHECK(tiers[row], "the ground shading follows seating tier %d", row);
        }
    } else if (grounds) {
        double diamond = 2 * (21.2132 * 21.2132 - 12.7279 * 12.7279);
        double border = 2 * (21.8132 * 21.8132 - 21.2132 * 21.2132);
        CHECK(fabs(area_by_surface[CLAY_BED] - diamond) < 0.001 && fabs(area_by_surface[CLAY_EDGE] - border) < 0.001,
              "clay and border cover the full base paths");
        CHECK(fabs(area_by_surface[CHALK] - 2 * 66 * 0.10) < 0.001, "two full length foul lines above wear");
        double outline = 0.96 * 1.34 - (0.96 - 0.13) * (1.34 - 0.13);
        CHECK(fabs(area_by_surface[LEFT_BOX] - outline) < 1e-5 && fabs(area_by_surface[RIGHT_BOX] - outline) < 1e-5,
              "both batter's boxes have a continuous 65 mm chalk outline");
        CHECK(fabs(area_by_surface[RUBBER] - 0.61 * 0.152) < 1e-5, "the full pitching rubber lies on the mound's plateau");
        CHECK(clear && area_by_surface[GRASS] > 0 && area_by_surface[RAKE] > 0,
              "ground detail faces up, with grass and rake marks below wear and clear of the bases and diamond edges");
        CHECK(area_by_surface[MOWN] > 12600 && area_by_surface[MOWN] < 12800, "mowing covers the outfield up to the clay border");
        CHECK(fabs(area_by_surface[INFIELD] - 2 * 12.7279 * 12.7279) < 0.001, "the infield cut fits inside the base paths");
    } else if (outfield) {
        CHECK(clear && trees && buildings, "trees clear the seating bowl and the skyline stands beyond the trees");
    } else if (trim) {
        CHECK(clear && left && right, "both ribbons flank the badge above the display and under the canopy");
    } else {
        CHECK(clear, "cloud banks stand beyond the ridge and inside the preview's far plane");
    }
    sc_glb_file_free(&f);
}

static void bake_and_round_trip(void) {
    sc_package *p = field_package();
    if (!p) {
        return;
    }
    sc_bake b, again;
    char error[512];
    bool baked = sc_bake_field(p, &b, error, sizeof error);
    CHECK(baked, "the Field package bakes: %s", error);
    if (!baked) {
        sc_package_free(p);
        return;
    }
    CHECK(b.count == 56, "twenty-seven static assets, six props drawn with the people, three supports and twenty people, %d", b.count);
    // Budget the fully assembled car. The wheel mesh is baked once and drawn four times.
    unsigned cart_triangles = 0;
    int cart_files = 0;
    for (int i = 0; i < b.count; ++i) {
        const sc_baked *a = &b.assets[i];
        if (!strncmp(a->name, "cart-", 5)) {
            ++cart_files;
            cart_triangles += a->triangles * (!strcmp(a->name, "cart-wheel") ? 4u : 1u);
        }
    }
    CHECK(cart_files == 9 && cart_triangles <= 1120, "Field car with close-up trim and four wheels: %d files, %u triangles", cart_files, cart_triangles);
    static const char *const daylight[] = {"clouds", "board-trim", "grounds", "terrace", "outfield"};
    for (size_t k = 0; k < SC_COUNT(daylight); k++) {
        expect_daylight(p, &b, daylight[k]);
    }
    static const char *const drawn[] = {"prop-glove", "prop-bat", "prop-collectible-body", "prop-collectible-body-lit", "prop-collectible-head",
                                        "prop-collectible-face"};
    for (int i = 0; i < b.count; i++) {
        bool addition = false;
        for (size_t k = 0; k < SC_COUNT(daylight); k++) {
            addition = addition || strcmp(b.assets[i].name, daylight[k]) == 0;
        }
        if (addition) {
            continue;
        }
        bool with_people = false;
        for (size_t k = 0; k < sizeof drawn / sizeof drawn[0]; k++) {
            with_people = with_people || strcmp(b.assets[i].name, drawn[k]) == 0;
        }
        if (!with_people && strncmp(b.assets[i].name, "person-", 7) != 0 && strncmp(b.assets[i].name, "wheelchair", 10) != 0) {
            expect_library_mesh(p, &b.assets[i]);
        }
    }
    expect_drawn_field(p, &b);
    face_art_is_the_library(p);
    drawn_pins();
    for (int k = 0; k < SC_WHEELCHAIR_PARTS; k++) {
        expect_support_file(p, k, baked_named(&b, sc_wheelchair_part_names[k]));
    }
    expect_place_extras(p, &b);
    const sc_json *roles = sc_json_get(sc_package_manifest(p), "roles");
    for (int r = 0; roles && r < roles->count; r++) {
        for (int i = 0; i < sc_person_count(p, roles->keys[r]); i++) {
            sc_person person;
            char who[64];
            if (sc_person_load(p, roles->keys[r], i, &person, error, sizeof error)) {
                snprintf(who, sizeof who, "person-%s", person.variant);
                expect_person_file(p, &person, baked_named(&b, who));
            }
        }
    }
    CHECK(sc_bake_field(p, &again, error, sizeof error), "a second bake");
    bool same = again.count == b.count && strcmp(again.manifest, b.manifest) == 0;
    for (int i = 0; same && i < b.count; i++) {
        same = again.assets[i].size == b.assets[i].size && memcmp(again.assets[i].data, b.assets[i].data, b.assets[i].size) == 0;
    }
    CHECK(same, "baking twice gives the same bytes");
    sc_bake_free(&again);

    // The committed assets are this bake: byte for byte where the maths library rounds as the baking machine's did
    // (Linux, glibc), else within STADIUM_BAKE_TOLERANCE.
    sc_bake_check c;
    sc_bake_compare(&b, in_root(stadium_root, "Assets/field"), STADIUM_BAKE_TOLERANCE, &c);
    CHECK(c.different == 0 && c.missing == 0 && c.extra == 0,
          "Whale-Clooney/Assets/field is not the bake of the Field package; rebake it with\n"
          "  build/stadium-bake Whale-Clooney/Sources/StadiumKit/Resources/Skins/field Whale-Clooney/Assets/field\n%s",
          c.report);
    sc_bake_free(&b);
    sc_package_free(p);
}

/// The first position float's offset in a .glb, from its JSON.
static size_t first_position(const unsigned char *data, size_t size) {
    sc_glb_file f;
    char error[128];
    if (!sc_glb_read(data, size, &f, error, sizeof error)) {
        return 0;
    }
    const sc_json *prim = sc_json_get(sc_json_get(f.json, "meshes")->items[0], "primitives")->items[0];
    const sc_json *accessor = sc_json_get(f.json, "accessors")->items[sc_json_get(sc_json_get(prim, "attributes"), "POSITION")->integer];
    const sc_json *view = sc_json_get(f.json, "bufferViews")->items[sc_json_get(accessor, "bufferView")->integer];
    const sc_json *offset = sc_json_get(view, "byteOffset");
    size_t at = (size_t)(f.bin - data) + (offset ? (size_t)offset->integer : 0);
    sc_glb_file_free(&f);
    return at;
}

static void check_verdicts(void) {
    sc_package *p = field_package();
    sc_bake b;
    char error[512];
    if (!p || !sc_bake_field(p, &b, error, sizeof error)) {
        CHECK(false, "the Field package bakes");
        sc_package_free(p);
        return;
    }
    char dir[1024];
    snprintf(dir, sizeof dir, "%s", in_root(scratch_root, "bake"));
    CHECK(sc_bake_write(&b, dir, error, sizeof error), "the bake writes to %s: %s", dir, error);
    sc_bake_check c;
    sc_bake_compare(&b, dir, 0, &c);
    CHECK(c.same == b.count + 1 && c.close == 0 && c.different == 0 && c.missing == 0 && c.extra == 0, "a fresh bake is the same:\n%s", c.report);

    // One position's lowest bit: different exactly, close within a tolerance. (The manifest here is the fresh one.)
    const sc_baked *wheel = NULL;
    for (int i = 0; i < b.count; i++) {
        wheel = strcmp(b.assets[i].name, "cart-wheel") == 0 ? &b.assets[i] : wheel;
    }
    unsigned char *copy = malloc(wheel->size);
    memcpy(copy, wheel->data, wheel->size);
    size_t at = first_position(copy, wheel->size);
    CHECK(at > 0, "the wheel's first position is found");
    copy[at] ^= 1;
    write_file(in_root(dir, "cart-wheel.glb"), copy, wheel->size);
    sc_bake_compare(&b, dir, 0, &c);
    CHECK(c.different == 1 && c.same == b.count, "a changed bit is different without a tolerance:\n%s", c.report);
    sc_bake_compare(&b, dir, 1e-5f, &c);
    CHECK(c.close == 1 && c.different == 0 && c.same == b.count, "and close within one:\n%s", c.report);

    // A moved corner beyond the tolerance, a broken container, a missing file, a stale extra file.
    memcpy(copy, wheel->data, wheel->size);
    float moved;
    memcpy(&moved, copy + at, 4);
    moved += 0.01f;
    memcpy(copy + at, &moved, 4);
    write_file(in_root(dir, "cart-wheel.glb"), copy, wheel->size);
    sc_bake_compare(&b, dir, 1e-5f, &c);
    CHECK(c.different == 1 && c.close == 0, "a centimetre is different even within a tolerance:\n%s", c.report);
    memcpy(copy, wheel->data, wheel->size);
    copy[0] = 'X';
    write_file(in_root(dir, "cart-wheel.glb"), copy, wheel->size);
    sc_bake_compare(&b, dir, 1e-5f, &c);
    CHECK(c.different == 1 && c.close == 0, "a file that is not a .glb is different:\n%s", c.report);
    free(copy);
    remove(in_root(dir, "cart-wheel.glb"));
    sc_bake_compare(&b, dir, 0, &c);
    CHECK(c.missing == 1 && c.different == 0 && c.same == b.count, "a removed file is missing:\n%s", c.report);
#if !defined(_WIN32)
    write_file(in_root(dir, "cart-wheel.glb"), wheel->data, wheel->size);
    write_file(in_root(dir, "stale.glb"), wheel->data, wheel->size);
    sc_bake_compare(&b, dir, 0, &c);
    CHECK(c.extra == 1 && c.same == b.count + 1 && strstr(c.report, "extra     stale.glb"), "a .glb no recipe makes is extra:\n%s", c.report);
    remove(in_root(dir, "stale.glb"));
#endif
    sc_bake_free(&b);
    sc_package_free(p);
}

void test_bake(void) {
    package_pins();
    bake_and_round_trip();
    check_verdicts();
}
