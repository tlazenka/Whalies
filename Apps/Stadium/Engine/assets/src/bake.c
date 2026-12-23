// Baking the Field package's static art to .glb (see stadium/bake.h).
//
// The inputs follow StadiumKit's FieldGeometry: venueParameters, rideParameters, propParameters and the
// colour lookup in parts(colours:), with the presentation constants they read (Ground.fieldEdge, SceneMapping.mound,
// VenueLayout, CrowdCast.accessibleSeats, Cameras.jumbotronHeading, FlameMascot.radius, StadiumRideFit.rideHeight
// and FigureBuild.standingHeads). The materials follow ConstructedModels.material.

#include "stadium/bake.h"

#include <errno.h>
#if !defined(_WIN32)
#include <dirent.h>
#endif
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "FieldConstruction.h"
#include "stadium/audio.h"
#include "stadium/collectible.h"
#include "stadium/game.h"
#include "stadium/daylight.h"
#include "stadium/people.h"
#include "stadium/places.h"
#include "stadium/shapes.h"

#define BAKE_GENERATOR "Stadium engine stadium-bake (" SC_GLB_PROFILE ")"
#define BAKE_GENERATOR_PRIMITIVES "Stadium engine stadium-bake (" SC_GLB_PROFILE_PRIMITIVES ")"
#define BAKE_GENERATOR_PEOPLE "Stadium engine stadium-bake (" SC_GLB_PROFILE_PEOPLE ")"
#define BAKE_GENERATOR_SUPPORT "Stadium engine stadium-bake (" SC_GLB_PROFILE_SUPPORT ")"
#define BAKE_GENERATOR_STACKED "Stadium engine stadium-bake (" SC_GLB_PROFILE_STACKED ")"
/// Double.pi, which Swift's FieldGeometry and SceneMapping use.
#define PI 3.141592653589793

static bool failf(char *error, size_t size, const char *format, ...) {
    if (error && size) {
        va_list args;
        va_start(args, format);
        vsnprintf(error, size, format, args);
        va_end(args);
    }
    return false;
}

static unsigned char *read_all(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    size_t capacity = 65536, used = 0;
    unsigned char *data = malloc(capacity);
    size_t n;
    while (data && (n = fread(data + used, 1, capacity - used, f)) > 0) {
        used += n;
        if (used == capacity) {
            unsigned char *grown = realloc(data, capacity * 2);
            if (!grown) {
                free(data);
                data = NULL;
                break;
            }
            data = grown;
            capacity *= 2;
        }
    }
    bool failed = ferror(f) != 0;
    fclose(f);
    if (failed) {
        free(data);
        return NULL;
    }
    *size = used;
    return data;
}

// MARK: Packages

typedef struct recipe {
    char *id;
    char sha256[65];
    sc_json *json;
} recipe;

struct sc_package {
    sc_json *manifest, *catalog;
    char id[64];
    int revision;
    char digest[65];
    int count;
    recipe *recipes;
};

static const char *string_at(const sc_json *o, const char *key) {
    const sc_json *v = sc_json_get(o, key);
    return v && v->type == SC_JSON_STRING ? v->string : NULL;
}

sc_package *sc_package_load(const char *dir, char *error, size_t size) {
    char path[1024];
    snprintf(path, sizeof path, "%s/manifest.json", dir);
    size_t manifest_size, catalog_size;
    unsigned char *manifest = read_all(path, &manifest_size);
    if (!manifest) {
        failf(error, size, "cannot read %s: %s", path, strerror(errno));
        return NULL;
    }
    char message[256];
    sc_package *p = calloc(1, sizeof(sc_package));
    p->manifest = sc_json_parse((const char *)manifest, manifest_size, message, sizeof message);
    const char *catalog = p->manifest ? string_at(p->manifest, "catalog") : NULL;
    const char *id = p->manifest ? string_at(p->manifest, "id") : NULL;
    const sc_json *revision = p->manifest ? sc_json_get(p->manifest, "revision") : NULL;
    if (!catalog || !id || !revision || !revision->is_integer) {
        failf(error, size, "%s: not a package manifest%s%s", path, p->manifest ? "" : ": ", p->manifest ? "" : message);
        free(manifest);
        sc_package_free(p);
        return NULL;
    }
    snprintf(p->id, sizeof p->id, "%s", id);
    p->revision = (int)revision->integer;
    snprintf(path, sizeof path, "%s/%s.json", dir, catalog);
    unsigned char *catalog_bytes = read_all(path, &catalog_size);
    if (!catalog_bytes) {
        failf(error, size, "cannot read %s: %s", path, strerror(errno));
        free(manifest);
        sc_package_free(p);
        return NULL;
    }
    sc_sha256 h;
    unsigned char d[32], zero = 0;
    sc_sha256_init(&h);
    sc_sha256_update(&h, manifest, manifest_size);
    sc_sha256_update(&h, &zero, 1);
    sc_sha256_update(&h, catalog_bytes, catalog_size);
    sc_sha256_final(&h, d);
    for (int i = 0; i < 32; i++) {
        snprintf(p->digest + 2 * i, 3, "%02x", d[i]);
    }
    p->catalog = sc_json_parse((const char *)catalog_bytes, catalog_size, message, sizeof message);
    free(manifest);
    free(catalog_bytes);
    const sc_json *resources = p->catalog ? sc_json_get(p->catalog, "resources") : NULL;
    if (!resources || resources->type != SC_JSON_ARRAY) {
        failf(error, size, "%s: not a catalog", path);
        sc_package_free(p);
        return NULL;
    }
    p->recipes = calloc((size_t)(resources->count > 0 ? resources->count : 1), sizeof(recipe));
    for (int i = 0; i < resources->count; i++) {
        const sc_json *r = resources->items[i];
        const char *rid = string_at(r, "id"), *kind = string_at(r, "kind"), *rpath = string_at(r, "path"), *pin = string_at(r, "sha256");
        if (!rid || !kind || strcmp(kind, "recipe") != 0) {
            continue;
        }
        if (!rpath || !pin) {
            failf(error, size, "%s: resource %s has no path or digest", path, rid);
            sc_package_free(p);
            return NULL;
        }
        char file[1024];
        snprintf(file, sizeof file, "%s/%s", dir, rpath);
        size_t n;
        unsigned char *bytes = read_all(file, &n);
        if (!bytes) {
            failf(error, size, "cannot read %s: %s", file, strerror(errno));
            sc_package_free(p);
            return NULL;
        }
        recipe *e = &p->recipes[p->count];
        sc_sha256_hex(bytes, n, e->sha256);
        if (strcmp(e->sha256, pin) != 0) {
            free(bytes);
            failf(error, size, "%s does not match its catalog digest", file);
            sc_package_free(p);
            return NULL;
        }
        e->json = sc_json_parse((const char *)bytes, n, message, sizeof message);
        free(bytes);
        if (!e->json) {
            failf(error, size, "%s: %s", file, message);
            sc_package_free(p);
            return NULL;
        }
        size_t len = strlen(rid);
        e->id = malloc(len + 1);
        memcpy(e->id, rid, len + 1);
        p->count++;
    }
    return p;
}

void sc_package_free(sc_package *p) {
    if (!p) {
        return;
    }
    for (int i = 0; i < p->count; i++) {
        free(p->recipes[i].id);
        sc_json_free(p->recipes[i].json);
    }
    free(p->recipes);
    sc_json_free(p->manifest);
    sc_json_free(p->catalog);
    free(p);
}

const char *sc_package_id(const sc_package *p) { return p->id; }
int sc_package_revision(const sc_package *p) { return p->revision; }
const char *sc_package_digest(const sc_package *p) { return p->digest; }

static const recipe *recipe_named(const sc_package *p, const char *id) {
    for (int i = 0; id && i < p->count; i++) {
        if (strcmp(p->recipes[i].id, id) == 0) {
            return &p->recipes[i];
        }
    }
    return NULL;
}

const sc_json *sc_package_recipe_named(const sc_package *p, const char *id, const char **sha256) {
    const recipe *r = recipe_named(p, id);
    if (sha256) {
        *sha256 = r ? r->sha256 : NULL;
    }
    return r ? r->json : NULL;
}

const sc_json *sc_package_manifest(const sc_package *p) { return p->manifest; }

const sc_json *sc_package_recipe(const sc_package *p, const char *role, const char **id) {
    const char *name = string_at(sc_json_get(p->manifest, "roles"), role);
    const recipe *r = recipe_named(p, name);
    if (id) {
        *id = r ? r->id : NULL;
    }
    return r ? r->json : NULL;
}

static const sc_json *parameters(const sc_json *recipe_json) { return recipe_json ? sc_json_get(recipe_json, "parameters") : NULL; }

const char *sc_package_home_badge(const sc_package *p) {
    const char *name = string_at(parameters(sc_package_recipe(p, "team.home", NULL)), "short");
    return name && *name && strcmp(p->id, "field") == 0 ? "MAR" : name;
}

// MARK: The library's inputs

/// FieldGeometry.adultHeight's person: the first adult variant named adult-cap, else the first adult; NULL for none.
static const char *adult_world(const sc_package *p) {
    const sc_json *adults = sc_json_get(sc_json_get(p->manifest, "roles"), "spectator.adult");
    if (!adults || adults->type != SC_JSON_ARRAY || adults->count == 0) {
        return NULL;
    }
    for (int i = 0; i < adults->count; i++) {
        const char *variant = string_at(adults->items[i], "variant");
        if (variant && strstr(variant, "adult-cap")) {
            return string_at(adults->items[i], "world");
        }
    }
    return string_at(adults->items[0], "world");
}

/// FigureBuild.standingHeads times the bare head height, in Float as Swift computes it; 1.832 without an adult.
static double adult_height(const sc_package *p) {
    const recipe *world = recipe_named(p, adult_world(p));
    const sc_json *build = world ? sc_json_get(parameters(world->json), "build") : NULL;
    const char *keys[6] = {"foot", "shin", "thigh", "torso", "neck", "head"};
    float v[6];
    for (int i = 0; i < 6; i++) {
        const sc_json *n = sc_json_get(build, keys[i]);
        if (!n || n->type != SC_JSON_NUMBER) {
            return 1.832;
        }
        v[i] = (float)n->number;
    }
    float heads = v[0] + v[1] + v[2] + v[3] + v[4] + 1;
    return (double)(heads * v[5]);
}

/// VenueLayout.rightward: whether a member's right runs toward increasing arc positions along the first row.
static float rightward(const sc_stands *st) {
    double r = sc_fixed_to_double(st->rows[0].radius), cx = sc_fixed_to_double(st->centre.x), cz = sc_fixed_to_double(st->centre.z);
    double ax = 0, az = 0, bx = 0, bz = 0;
    for (int k = 0; k < 2; k++) {
        double turns = sc_fixed_to_double(st->start) - (double)k / (2 * PI * r), a = turns * 2 * PI;
        double x = cx + r * sin(a), z = cz + r * cos(a);
        *(k ? &bx : &ax) = x;
        *(k ? &bz : &az) = z;
    }
    float fx = (float)(cx - ax), fz = -(float)(cz - az), n = sqrtf(fx * fx + fz * fz);
    fx /= n, fz /= n;
    float rx = -fz, rz = fx;
    float along_x = (float)bx - (float)ax, along_z = -(float)bz - -(float)az;
    return along_x * rx + along_z * rz >= 0 ? 1.0f : -1.0f;
}

/// SceneMapping.heading: a bearing in turns, 0 along +z.
static double heading(double dx, double dz) {
    double a = atan2(dx, dz) / (2 * PI);
    return a < 0 ? a + 1 : a;
}

static double jumbotron_heading(const sc_stadium_parameters *p) {
    return heading(-sc_fixed_to_double(p->jumbotron.x), sc_fixed_to_double(sc_field_centre().z) - sc_fixed_to_double(p->jumbotron.z));
}

static void set(fc_params *q, const char *key, double v) {
    if (isfinite(v)) {
        fc_params_set(q, key, v);
    }
}

/// ConstructionParameters.apply: every number in the recipe's size object.
static void apply_sizes(fc_params *q, const sc_json *recipe_json) {
    const sc_json *size = sc_json_get(parameters(recipe_json), "size");
    if (!size || size->type != SC_JSON_OBJECT) {
        return;
    }
    for (int i = 0; i < size->count; i++) {
        if (size->items[i]->type == SC_JSON_NUMBER) {
            set(q, size->keys[i], size->items[i]->number);
        }
    }
}

typedef struct used {
    int count;
    const char *roles[16];
} used;

static void use(used *u, const char *role) {
    for (int i = 0; i < u->count; i++) {
        if (strcmp(u->roles[i], role) == 0) {
            return;
        }
    }
    if (u->count < 16) {
        u->roles[u->count++] = role;
    }
}

static const char *const venue_size_roles[] = {"venue.shell", "venue.tier", "venue.seat", "venue.aisle", "venue.accessibleBay", "venue.garden",
                                               "surface.turf", "venue.board", NULL};
static const char *const venue_colour_roles[] = {"venue.shell",  "venue.tier",   "venue.seat",   "venue.aisle",  "venue.accessibleBay",
                                                 "venue.garden", "venue.identity", "venue.board", "team.home",   "surface.turf",
                                                 "surface.dirt", "surface.line",  "surface.base", "surface.boundary", NULL};
static const char *const ride_roles[] = {"ride.vehicle", "ride.wheel", "ride.outlet", "ride.deliveryMount", NULL};
/// FieldGeometry.seating's colours: the chairs, the support's, and the home club's for the seat-end plates.
static const char *const seat_roles[] = {"venue.seat", "support.seat", "team.home", NULL};
/// FieldGeometry.wear's.
static const char *const wear_roles[] = {"effect.wear", "surface.turf", NULL};

/// FieldGeometry.venueParameters.
static fc_params *venue_parameters(const sc_package *pkg, const sc_stadium_parameters *p, const sc_kart_parameters *kart, used *u) {
    fc_params *q = fc_params_create();
    sc_ground centre = sc_field_centre();
    set(q, "field.cx", sc_fixed_to_double(centre.x));
    set(q, "field.cz", sc_fixed_to_double(centre.z));
    set(q, "field.edge", 66.0);
    set(q, "field.moundZ", 18.44);
    set(q, "field.moundY", 0.25);
    set(q, "route.radius", sc_fixed_to_double(p->ride.ring_radius));
    set(q, "route.half", sc_fixed_to_double(kart->road_half));
    const sc_stands *st = &p->stands;
    set(q, "rows", st->row_count);
    char key[64];
    for (int i = 0; i < st->row_count; i++) {
        snprintf(key, sizeof key, "row%d.radius", i);
        set(q, key, sc_fixed_to_double(st->rows[i].radius));
        snprintf(key, sizeof key, "row%d.floor", i);
        set(q, key, sc_fixed_to_double(st->rows[i].base));
    }
    set(q, "seats", st->seats);
    set(q, "start", sc_fixed_to_double(st->start));
    set(q, "aisle.every", 8);
    set(q, "aisle.half", (double)0.8f);
    set(q, "seat.pitch", (double)0.62f);
    static const int bays[] = {6, 38};
    set(q, "bay.count", (double)SC_COUNT(bays));
    for (size_t i = 0; i < SC_COUNT(bays); i++) {
        snprintf(key, sizeof key, "bay%zu.seat", i);
        set(q, key, bays[i]);
    }
    set(q, "bay.clear", (double)1.6f);
    set(q, "bay.rightward", (double)rightward(st));
    set(q, "garden.first", p->ride.garden.first_seat);
    set(q, "garden.seats", p->ride.garden.seats);
    set(q, "A", adult_height(pkg));
    set(q, "board.x", sc_fixed_to_double(p->jumbotron.x));
    set(q, "board.y", sc_fixed_to_double(p->jumbotron.y));
    set(q, "board.z", sc_fixed_to_double(p->jumbotron.z));
    set(q, "board.width", sc_fixed_to_double(p->jumbotron_width));
    set(q, "board.height", sc_fixed_to_double(p->jumbotron_height));
    set(q, "board.facing", jumbotron_heading(p));
    // The home club's name for the clubhouse lettering, as character codes: uppercased, ASCII only, at most 40.
    // Field supplies its own freestanding lettering in terrace.glb. Leave the wall behind it blank.
    const char *name = NULL;
    if (strcmp(pkg->id, "field") == 0) {
        set(q, "fascia.mark", 0);
        set(q, "seat.fieldFinish", 1);
    } else {
        name = string_at(parameters(sc_package_recipe(pkg, "team.home", NULL)), "name");
    }
    int letters = 0;
    for (const unsigned char *c = (const unsigned char *)(name ? name : ""); *c && letters < 40; c++) {
        if (*c < 128) {
            snprintf(key, sizeof key, "fascia.text.%d", letters++);
            set(q, key, *c >= 'a' && *c <= 'z' ? *c - 'a' + 'A' : *c);
        }
    }
    set(q, "fascia.text.length", letters);
    use(u, "team.home");
    use(u, "spectator.adult");
    for (int i = 0; venue_size_roles[i]; i++) {
        apply_sizes(q, sc_package_recipe(pkg, venue_size_roles[i], NULL));
        use(u, venue_size_roles[i]);
    }
    return q;
}

/// FieldGeometry.rideParameters.
static fc_params *ride_parameters(const sc_package *pkg, const sc_stadium_parameters *p, used *u) {
    fc_params *q = fc_params_create();
    const sc_bullpen_cart_parameters *h = &p->ride.bullpen_cart;
    set(q, "car.wheelBack", sc_fixed_to_double(h->wheel_back));
    set(q, "car.wheelFront", sc_fixed_to_double(h->wheel_front));
    set(q, "car.wheelSide", sc_fixed_to_double(h->wheel_side));
    set(q, "car.wheelRadius", sc_fixed_to_double(h->wheel_radius));
    set(q, "car.wheelHeight", sc_fixed_to_double(h->wheel_height));
    set(q, "car.rideHeight", (double)0.25f);
    set(q, "car.pipeBack", sc_fixed_to_double(h->pipe_back));
    set(q, "car.pipeSide", sc_fixed_to_double(h->pipe_side));
    set(q, "car.pipeHeight", sc_fixed_to_double(h->pipe_height));
    set(q, "car.driverRadius", (double)0.30f);
    set(q, "mount.height", sc_fixed_to_double(p->muzzle_height) - 0.15);
    for (int i = 0; ride_roles[i]; i++) {
        apply_sizes(q, sc_package_recipe(pkg, ride_roles[i], NULL));
        use(u, ride_roles[i]);
    }
    return q;
}

/// FieldGeometry.propParameters, without a unit: each prop keeps its accepted default.
static fc_params *prop_parameters(int detail, int rings, int segments) {
    fc_params *q = fc_params_create();
    set(q, "prop.detail", detail);
    set(q, "collectible.lit", 0);
    set(q, "prop.rings", rings);
    set(q, "prop.segments", segments);
    return q;
}

// MARK: Materials

static const char *const finish_names[] = {"matte", "satin", "gloss", "metal", "glass", "emissive", "brushed"};

static float linear(double srgb) { return (float)(srgb <= 0.04045 ? srgb / 12.92 : pow((srgb + 0.055) / 1.055, 2.4)); }

/// SkinRecipe.paint: three channels in 0...1, or false.
static bool paint(const sc_json *v, double out[3]) {
    if (!v || v->type != SC_JSON_ARRAY || v->count != 3) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        const sc_json *c = v->items[i];
        if (c->type != SC_JSON_NUMBER || !isfinite(c->number) || c->number < 0 || c->number > 1) {
            return false;
        }
        out[i] = c->number;
    }
    return true;
}

/// parts(colours:): the slot's colour from the first recipe that names it, else the library's first-study colour.
static void slot_paint(const sc_package *pkg, const char *const *roles, int slot, double out[3], bool *from_package) {
    const char *name = fc_slot_name(slot);
    for (int i = 0; roles[i]; i++) {
        const sc_json *colours = sc_json_get(parameters(sc_package_recipe(pkg, roles[i], NULL)), "colors");
        if (paint(sc_json_get(colours, name), out)) {
            *from_package = true;
            return;
        }
    }
    float rgb[3];
    fc_slot_default_color(slot, rgb);
    for (int i = 0; i < 3; i++) {
        out[i] = rgb[i];
    }
    *from_package = false;
}

/// ConstructedModels.material: the finish's metallic-roughness values; glass blends at 0.42, emissive is unlit.
static sc_glb_material material(int slot, const double srgb[3], bool from_package) {
    sc_glb_material m = {fc_slot_name(slot), {linear(srgb[0]), linear(srgb[1]), linear(srgb[2]), 1}, 0, 0.9f, false, false, true, NULL};
    int finish = fc_slot_finish(slot);
    switch (finish) {
        case FC_FINISH_SATIN:
            m.roughness = 0.55f;
            break;
        case FC_FINISH_GLOSS:
            m.roughness = 0.22f;
            break;
        case FC_FINISH_METAL:
            m.roughness = 0.35f, m.metallic = 0.85f;
            break;
        case FC_FINISH_BRUSHED:
            m.roughness = 0.6f, m.metallic = 0.85f;
            break;
        case FC_FINISH_GLASS:
            m.roughness = 0.18f, m.blend = true, m.base_color[3] = 0.42f;
            break;
        case FC_FINISH_EMISSIVE:
            m.unlit = true, m.roughness = 1;
            break;
        default:
            break;
    }
    sc_json *extras = sc_json_object();
    sc_json_set(extras, "slot", sc_json_string(fc_slot_name(slot)));
    sc_json_set(extras, "finish", sc_json_string(finish >= 0 && finish < 7 ? finish_names[finish] : "matte"));
    sc_json *rgb = sc_json_array();
    for (int i = 0; i < 3; i++) {
        sc_json_append(rgb, from_package ? sc_json_double(srgb[i]) : sc_json_float((float)srgb[i]));
    }
    sc_json_set(extras, "srgb", rgb);
    sc_json_set(extras, "colour", sc_json_string(from_package ? "package" : "library"));
    m.extras = extras;
    return m;
}

// MARK: Baking

static sc_json *provenance(const sc_package *pkg) {
    sc_json *o = sc_json_object();
    sc_json_set(o, "id", sc_json_string(pkg->id));
    sc_json_set(o, "revision", sc_json_int(pkg->revision));
    sc_json_set(o, "digest", sc_json_string(pkg->digest));
    return o;
}

static sc_json *library(void) {
    sc_json *o = sc_json_object();
    sc_json_set(o, "name", sc_json_string("FieldConstruction"));
    sc_json_set(o, "revision", sc_json_int(fc_revision()));
    return o;
}

typedef struct asset {
    const char *name, *frame, *about;
    fc_mesh *mesh;
    const char *const *colour_roles;
    used roles;
    const sc_glb_trs *placement;
    sc_json *node_extras;
} asset;

static bool bake_one(sc_bake *b, const sc_package *pkg, asset *a, char *error, size_t size) {
    if (b->count >= (int)SC_COUNT(b->assets)) {
        return failf(error, size, "too many assets");
    }
    sc_glb *g = sc_glb_create(BAKE_GENERATOR);
    // One primitive per slot the library fills, in slot order; a slot with more vertices than 16-bit indices reach
    // becomes several, its triangles still in order (the profile keeps every index 16-bit for raylib and WebGL 1).
    int n = 0, capacity = FC_SLOT_COUNT;
    sc_glb_primitive *prims = malloc(sizeof(sc_glb_primitive) * (size_t)capacity);
    sc_glb_part **owned = calloc((size_t)fc_slot_count(), sizeof(sc_glb_part *));
    int *owned_count = calloc((size_t)fc_slot_count(), sizeof(int));
    unsigned vertices = 0, triangles = 0;
    for (int slot = 0; slot < fc_slot_count(); slot++) {
        uint32_t vc = fc_mesh_vertex_count(a->mesh, slot), ic = fc_mesh_index_count(a->mesh, slot);
        if (vc == 0 || ic < 3) {
            continue;
        }
        float *wp = malloc(sizeof(float) * 3 * vc), *wn = malloc(sizeof(float) * 3 * vc);
        uint32_t *wi = malloc(sizeof(uint32_t) * ic);
        uint32_t welded = sc_glb_weld(fc_mesh_positions(a->mesh, slot), fc_mesh_normals(a->mesh, slot), vc, fc_mesh_indices(a->mesh, slot), ic, wp, wn, wi);
        double srgb[3];
        bool from_package;
        slot_paint(pkg, a->colour_roles, slot, srgb, &from_package);
        sc_glb_material m = material(slot, srgb, from_package);
        int index = sc_glb_add_material(g, &m);
        if (welded <= SC_GLB_MAX_VERTICES_16) {
            // Kept whole: one part that owns the welded arrays.
            owned[slot] = malloc(sizeof(sc_glb_part));
            owned[slot][0] = (sc_glb_part){welded, ic, wp, wn, wi};
            owned_count[slot] = 1;
        } else {
            owned_count[slot] = sc_glb_split(wp, wn, welded, wi, ic, SC_GLB_MAX_VERTICES_16, &owned[slot]);
            free(wp);
            free(wn);
            free(wi);
        }
        for (int k = 0; k < owned_count[slot]; k++) {
            const sc_glb_part *part = &owned[slot][k];
            if (n == capacity) {
                capacity *= 2;
                prims = realloc(prims, sizeof(sc_glb_primitive) * (size_t)capacity);
            }
            prims[n++] = (sc_glb_primitive){.material = index, .vertex_count = part->vertex_count, .positions = part->positions,
                                            .normals = part->normals, .index_count = part->index_count, .indices = part->indices};
            vertices += part->vertex_count;
        }
        triangles += ic / 3;
    }
    char name[sizeof pkg->id + 64];
    snprintf(name, sizeof name, "%s.%s", pkg->id, a->name);
    int mesh = sc_glb_add_mesh(g, name, prims, n);
    for (int slot = 0; slot < fc_slot_count(); slot++) {
        sc_glb_parts_free(owned[slot], owned_count[slot]);
    }
    free(owned);
    free(owned_count);
    free(prims);
    int root = sc_glb_add_node(g, name, mesh, -1, a->placement);
    sc_json *node_extras = a->node_extras ? a->node_extras : sc_json_object();
    sc_json_set(node_extras, "frame", sc_json_string(a->frame));
    sc_json_set(node_extras, "about", sc_json_string(a->about));
    sc_glb_set_extras(g, root, node_extras);
    a->node_extras = NULL;
    sc_json *extras = sc_json_object();
    sc_json_set(extras, "profile", sc_json_string(SC_GLB_PROFILE));
    sc_json_set(extras, "package", provenance(pkg));
    sc_json_set(extras, "library", library());
    sc_json_set(extras, "asset", sc_json_string(a->name));
    for (int i = 0; a->colour_roles[i]; i++) {
        use(&a->roles, a->colour_roles[i]);
    }
    sc_json *recipes = sc_json_array();
    for (int i = 0; i < a->roles.count; i++) {
        const char *rid = NULL;
        if (strcmp(a->roles.roles[i], "spectator.adult") == 0) {
            rid = adult_world(pkg);
        } else {
            sc_package_recipe(pkg, a->roles.roles[i], &rid);
        }
        const recipe *r = recipe_named(pkg, rid);
        if (!r) {
            continue;
        }
        sc_json *e = sc_json_object();
        sc_json_set(e, "role", sc_json_string(a->roles.roles[i]));
        sc_json_set(e, "id", sc_json_string(r->id));
        sc_json_set(e, "sha256", sc_json_string(r->sha256));
        sc_json_append(recipes, e);
    }
    sc_json_set(extras, "recipes", recipes);
    sc_glb_set_extras(g, -1, extras);
    sc_baked *out = &b->assets[b->count++];
    memset(out, 0, sizeof *out);
    snprintf(out->name, sizeof out->name, "%s", a->name);
    snprintf(out->file, sizeof out->file, "%s.glb", a->name);
    snprintf(out->frame, sizeof out->frame, "%s", a->frame);
    out->data = sc_glb_finish(g, &out->size);
    sc_sha256_hex(out->data, out->size, out->sha256);
    out->vertices = vertices;
    out->triangles = triangles;
    return true;
}

static sc_json *fitting_json(const fc_fitting *f) {
    sc_json *o = sc_json_object();
    sc_json_set(o, "turret", sc_json_float(f->turret));
    sc_json_set(o, "race", sc_json_float(f->race));
    sc_json_set(o, "lower", sc_json_float(f->lower));
    sc_json_set(o, "upper", sc_json_float(f->upper));
    sc_json *stage = sc_json_array(), *radius = sc_json_array();
    for (int i = 0; i < 3; i++) {
        sc_json_append(stage, sc_json_float(f->stage[i]));
        sc_json_append(radius, sc_json_float(f->radius[i]));
    }
    sc_json_set(o, "stage", stage);
    sc_json_set(o, "radius", radius);
    return o;
}

/// VenueScene: the housing at the mean of the board's scene corners, turned to its heading and half round.
sc_glb_trs sc_bake_board_placement(const sc_stadium_parameters *p) {
    double cx = sc_fixed_to_double(p->jumbotron.x), cy = sc_fixed_to_double(p->jumbotron.y), cz = sc_fixed_to_double(p->jumbotron.z);
    double tx = -cx, tz = sc_fixed_to_double(sc_field_centre().z) - cz, length = sqrt(tx * tx + tz * tz);
    double nx = tx / length, nz = tz / length;
    double h = heading(-nx, -nz);
    double rx = cos(h * 2 * PI), rz = -sin(h * 2 * PI);
    double fx = cx + nx * 0.55, fy = cy, fz = cz + nz * 0.55;
    double w = sc_fixed_to_double(p->jumbotron_width) / 2, ht = sc_fixed_to_double(p->jumbotron_height) / 2;
    double corners[4][3] = {{fx - rx * w, fy + ht, fz - rz * w}, {fx + rx * w, fy + ht, fz + rz * w}, {fx + rx * w, fy - ht, fz + rz * w},
                            {fx - rx * w, fy - ht, fz - rz * w}};
    float sum[3] = {0, 0, 0};
    for (int c = 0; c < 4; c++) {
        sum[0] += (float)corners[c][0];
        sum[1] += (float)corners[c][1];
        sum[2] += -(float)corners[c][2];
    }
    double angle = -jumbotron_heading(p) * 2 * PI + PI;
    sc_glb_trs t = {{sum[0] / 4, sum[1] / 4, sum[2] / 4}, {0, (float)sin(angle / 2), 0, (float)cos(angle / 2)}, {1, 1, 1}};
    return t;
}

static const char *const prop_roles[FC_PROP_COUNT] = {"prop.hotDog", "prop.bun", "prop.mustard", "prop.ball", "prop.glove",
                                                      "prop.bat", "prop.collectible", "prop.collectible", "prop.phone"};

typedef enum kind { VENUE, BOARD, CAR, CAR_DETAIL, WHEEL, MOUNT, PROP, DRAWN, SEAT, WEAR } kind;

/// The props the scene draws with its people (stadium-glb-3): the glove and bat in an athlete's mesh, the collectible
/// in the featured fan's hand.
typedef enum drawn_kind { DRAWN_GLOVE, DRAWN_BAT, DRAWN_BODY, DRAWN_BODY_LIT, DRAWN_HEAD, DRAWN_FACE } drawn_kind;

/// Every static asset of a constructed package, in bake order.
static const struct {
    const char *name, *frame;
    kind kind;
    int part;
    const char *about;
} assets[] = {
    {"venue", "scene", VENUE, 0, "The static venue in scene coordinates: metres, y up, stadium x, z negated."},
    {"board", "board", BOARD, 0,
     "The board housing: x along the active width, y up, z toward the viewer, origin at the active plane's centre; the root node "
     "places it in the scene."},
    {"cart-body", "car", CAR, 0, "The car's body: x right, y up, z aft, origin at the resting body point."},
    {"cart-detail", "car", CAR_DETAIL, 0, "The body's fine paint, shown at close range only (chapter 19); the body's frame."},
    {"cart-wheel", "wheel", WHEEL, 0, "One road wheel: the axle along x, the outer face toward +x, origin at the hub."},
    {"cart-turret", "turret", MOUNT, 0, "The mount's housing, bearing and cradle: origin at the turret centre, -z along its heading."},
    {"cart-barrel", "barrel", MOUNT, 1, "The barrel, centred on its pitch pivot with the muzzle toward -z."},
    {"cart-turntable", "deck", MOUNT, 2, "The turntable on the deck's race: origin at the race centre, the strut's lower ball on top."},
    {"cart-strut-lower", "strut", MOUNT, 3, "The strut's lower sleeve along +y of its own frame."},
    {"cart-strut-middle", "strut", MOUNT, 4, "The strut's middle stage along +y of its own frame."},
    {"cart-strut-upper", "strut", MOUNT, 5, "The strut's upper tube along +y of its own frame."},
    {"prop-hot-dog", "item", PROP, FC_PROP_HOT_DOG, "The hot dog: centred, x along the long axis, y up, z across (the delivery item frame)."},
    {"prop-bun", "item", PROP, FC_PROP_BUN, "The bun: centred, x along the long axis, y up, z across (the delivery item frame)."},
    {"prop-mustard", "item", PROP, FC_PROP_MUSTARD, "The mustard: centred, x along the long axis, y up, z across (the delivery item frame)."},
    {"prop-ball", "ball", PROP, FC_PROP_BALL, "The ball, centred."},
    {"prop-glove", "glove", DRAWN, DRAWN_GLOVE,
     "The glove as an athlete's mesh carries it (FieldCast.glove): the heel at the wrist, y toward the fingertips, z out of the pocket, "
     "for a head height of 0.38 m; placed on the fielding hand in FieldCast.gloveFrame."},
    {"prop-bat", "bat", DRAWN, DRAWN_BAT,
     "The bat as the batter's mesh carries it (FieldCast.bat): the knob at the origin, y toward the barrel's end; placed along the "
     "palms, the knob 28.5 study units below their midpoint."},
    {"prop-collectible-body", "collectible", DRAWN, DRAWN_BODY,
     "The collectible's pedestal and body as the scene draws them (PeopleScene.collectibleBase): the pedestal's underside at the "
     "origin, y up, facing -z. The neck turns with the head."},
    {"prop-collectible-body-lit", "collectible", DRAWN, DRAWN_BODY_LIT,
     "The same body with its illumination cue: the pedestal's rim lit, for while a request is live."},
    {"prop-collectible-head", "collectible", DRAWN, DRAWN_HEAD,
     "The collectible's neck, head, jaw, hair and cap in the body's frame; they turn with the face about the collar's top (the "
     "root's pivot), and keep their colours when the body is lit."},
    {"prop-collectible-face", "collectible", DRAWN, DRAWN_FACE,
     "The collectible's face in the body's frame: the pupils, and the mouth for each signal (show the holder's), turning with the "
     "head about the pivot."},
    {"prop-phone", "phone", PROP, FC_PROP_PHONE, "The phone: centred, x across the screen, y along it, the live screen facing +z."},
    {"seat-chair", "seat", SEAT, SC_SEAT_CHAIR,
     "One chair's pan and back: x the occupant's left, y up, z toward the field (the occupant faces +z), origin on the row floor under the "
     "seat point. sc_seating_place puts one at every chair of the rows; the root node's extras hold the seating's parameters."},
    {"seat-booster", "seat", SEAT, SC_SEAT_BOOSTER,
     "The booster on a pan, one metre tall on y = 0 in the seat frame: placed raised 0.50 m and scaled in y to the occupant's contact "
     "above the standard pan."},
    {"seat-step", "seat", SEAT, SC_SEAT_STEP,
     "The foot step in front of a booster, one metre tall on y = 0 in the seat frame: placed scaled in y to the contact less 0.46 m."},
    {"seat-bracket", "seat", SEAT, SC_SEAT_BRACKET,
     "A side bracket on the row floor, its top the armrest, in the seat frame of the gap it stands in."},
    {"seat-end-plate", "seat", SEAT, SC_SEAT_END_PLATE,
     "The seat-end plate with the home mark, on an end bracket facing an aisle on the occupant's right, in that bracket's seat frame; "
     "placed turned half round for an aisle on the left."},
    {"wear", "scene", WEAR, 0,
     "The worn turf's look: its four materials on a reference patch of 24 by 8 cells about the origin (sc_wear_reference). The runtime "
     "builds the wear itself with fc_build_wear, from sc_wear_cells and the root node's extras."},
};

// Use the same centre and finish for the reference patch and all tiles rebuilt during play.
static fc_params *wear_parameters(const sc_package *pkg) {
    fc_params *q = fc_params_create();
    apply_sizes(q, sc_package_recipe(pkg, "effect.wear", NULL));
    sc_ground centre = sc_field_centre();
    set(q, "field.cx", sc_fixed_to_double(centre.x));
    set(q, "field.cz", sc_fixed_to_double(centre.z));
    set(q, "wear.fieldFinish", 1);
    return q;
}

/// Builds one asset's mesh with the inputs FieldGeometry hands the library; returns its colour roles.
static const char *const *build_asset(const sc_package *pkg, int index, fc_mesh *mesh, used *roles, const char *prop_colours[4]) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    sc_kart_parameters kart;
    sc_stadium_kart(&p, &kart);
    switch (assets[index].kind) {
        case VENUE:
        case BOARD: {
            fc_params *q = venue_parameters(pkg, &p, &kart, roles);
            if (assets[index].kind == VENUE) {
                fc_build_venue(mesh, q);
            } else {
                fc_params_set(q, "board.fieldFinish", 1);
                fc_build_board(mesh, q);
            }
            fc_params_destroy(q);
            return venue_colour_roles;
        }
        case CAR:
        case CAR_DETAIL:
        case WHEEL:
        case MOUNT: {
            fc_params *q = ride_parameters(pkg, &p, roles);
            fc_params_set(q, "car.fieldFinish", 1);
            if (assets[index].kind == WHEEL) {
                fc_build_wheel(mesh, q);
            } else if (assets[index].kind == MOUNT) {
                fc_build_mount(mesh, q, assets[index].part);
            } else {
                // FieldGeometry.carDetail: the same build with car.part 1.
                if (assets[index].kind == CAR_DETAIL) {
                    fc_params_set(q, "car.part", 1);
                }
                fc_build_car(mesh, q);
            }
            fc_params_destroy(q);
            return ride_roles;
        }
        case SEAT:
            sc_seat_part_build(assets[index].part, mesh);
            return seat_roles;
        case DRAWN:
            return NULL;
        case WEAR: {
            // The reference patch, as FieldGeometry.wear hands a tile to the library, with the effect's study values.
            fc_params *q = wear_parameters(pkg);
            use(roles, "effect.wear");
            sc_wear_level patch[192];
            fc_wear_cell cells[192];
            int n = sc_wear_reference(patch, 192);
            sc_wear_list grid = {patch, n};
            fc_build_wear(mesh, q, cells, sc_wear_cells(patch, n, sc_wear_list_level, &grid, cells));
            fc_params_destroy(q);
            return wear_roles;
        }
        case PROP:
        default: {
            // The world's props: far detail and a coarse tessellation, the ball finer (StadiumScene, PeopleScene).
            int k = assets[index].part;
            bool ball = k == FC_PROP_BALL;
            fc_params *q = prop_parameters(1, ball ? 10 : 6, ball ? 16 : 10);
            fc_params_set(q, "prop.fieldFinish", 1);
            fc_build_prop(mesh, k, q);
            fc_params_destroy(q);
            prop_colours[0] = prop_roles[k], prop_colours[1] = "prop.hotDog", prop_colours[2] = "team.home", prop_colours[3] = NULL;
            return prop_colours;
        }
    }
}

/// Whether a role's recipe builds with FieldConstruction (pattern "constructed").
static bool constructed(const sc_package *p, const char *role) {
    const char *pattern = string_at(parameters(sc_package_recipe(p, role, NULL)), "pattern");
    return pattern && strcmp(pattern, "constructed") == 0;
}

fc_params *sc_bake_venue_parameters(const sc_package *pkg) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    sc_kart_parameters kart;
    sc_stadium_kart(&p, &kart);
    used roles = {0};
    return venue_parameters(pkg, &p, &kart, &roles);
}

bool sc_bake_field_mesh(const sc_package *pkg, const char *name, fc_mesh *mesh) {
    for (int i = 0; i < (int)SC_COUNT(assets); i++) {
        if (strcmp(assets[i].name, name) == 0 && assets[i].kind != DRAWN) {
            used roles = {0};
            const char *prop_colours[4];
            fc_mesh_clear(mesh);
            build_asset(pkg, i, mesh, &roles, prop_colours);
            return true;
        }
    }
    return false;
}

// MARK: People

/// FaceSignal's order, which fc_figure_mouth's signals follow.
static const char *const signal_names[6] = {"pensive", "happy", "alarmed", "whistling", "tongueOut", "exasperated"};

static sc_json *float_object(const char *const *keys, const float *values, int count) {
    sc_json *o = sc_json_object();
    for (int i = 0; i < count; i++) {
        sc_json_set(o, keys[i], sc_json_float(values[i]));
    }
    return o;
}

/// What a front end needs to pose the person: the build, look and face it passes the library (Field) or the stacked
/// port (Shapes, whose files say so with "style"; Field's predate the key, and read as rounded).
static sc_json *person_json(const sc_person *p) {
    sc_json *o = sc_json_object();
    sc_json_set(o, "role", sc_json_string(p->role));
    sc_json_set(o, "variant", sc_json_string(p->variant));
    sc_json_set(o, "rest", sc_json_string(p->standing ? "standing" : "seated"));
    if (p->stacked) {
        sc_json_set(o, "style", sc_json_string("stacked"));
    }
    static const char *const build_keys[] = {"head", "width", "depth", "neck", "torso", "thigh", "shin", "foot", "upperArm", "forearm",
                                             "shoulders", "hips", "chest", "limb", "lean"};
    const fc_figure_build *b = &p->build;
    const float build[15] = {b->head,    b->width,   b->depth,     b->neck, b->torso, b->thigh, b->shin, b->foot,
                             b->upperArm, b->forearm, b->shoulders, b->hips, b->chest, b->limb,  b->lean};
    sc_json_set(o, "build", float_object(build_keys, build, 15));
    static const char *const hair[] = {"crop", "short", "long", "bun", "curly", "bald"};
    static const char *const sleeves[] = {"short", "long"};
    static const char *const legwear[] = {"trousers", "shorts", "skirt"};
    static const char *const accessory[] = {"none", "cap", "glasses", "sunhat", "headband", "scarf"};
    static const char *const pattern[] = {"plain", "bands", "stripe", "panel", "band", "sides"};
    sc_json *look = sc_json_object();
    sc_json_set(look, "hairStyle", sc_json_string(hair[p->look.hair]));
    sc_json_set(look, "sleeves", sc_json_string(sleeves[p->look.sleeves]));
    sc_json_set(look, "legwear", sc_json_string(legwear[p->look.legwear]));
    sc_json_set(look, "accessory", sc_json_string(accessory[p->look.accessory]));
    sc_json_set(look, "pattern", sc_json_string(pattern[p->look.pattern]));
    sc_json_set(o, "look", look);
    static const char *const face_keys[] = {"pupil", "eyeSpacing", "eyeHeight", "mouthHeight"};
    const float face[4] = {p->face.pupil, p->face.eyeSpacing, p->face.eyeHeight, p->face.mouthHeight};
    sc_json_set(o, "face", float_object(face_keys, face, 4));
    return o;
}

/// The inverse of a rest joint's rigid transform, column-major as glTF stores matrices.
static void inverse_bind(const sc_joint_pose *j, float out[16]) {
    double x = j->rotation[0], y = j->rotation[1], z = j->rotation[2], w = j->rotation[3];
    double r[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
                      {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
                      {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
    // Rows of R are the inverse's columns; the translation is -R^T t.
    for (int c = 0; c < 3; c++) {
        for (int k = 0; k < 3; k++) {
            out[4 * c + k] = (float)r[c][k];
        }
        out[4 * c + 3] = 0;
    }
    for (int k = 0; k < 3; k++) {
        out[12 + k] = (float)-(r[0][k] * j->translation[0] + r[1][k] * j->translation[1] + r[2][k] * j->translation[2]);
    }
    out[15] = 1;
}

/// One rigged person: the joints at rest, the bodies (near and distant for Field, one for Shapes) and the six mouths,
/// every vertex on one joint.
static bool bake_person(sc_bake *b, const sc_package *pkg, const sc_person *person, char *error, size_t size) {
    if (b->count >= (int)SC_COUNT(b->assets)) {
        return failf(error, size, "too many assets");
    }
    fc_part parts[96];
    int joint_of[96];
    int n = sc_person_parts(person, &person->rest, 0, 0, parts, 96, joint_of);
    const int joint_count = sc_person_joint_count(person);
    sc_joint_pose world[SC_PERSON_MAX_JOINTS], local[SC_PERSON_MAX_JOINTS];
    if (n < 0 || !sc_person_pose(person, &person->rest, 0, 0, world)) {
        return failf(error, size, "%s: parts the rig does not know", person->variant);
    }
    sc_person_local_pose(world, local, joint_count);
    // Field's people have a distant body (chapter 19); Shapes' keep one body at every distance (PeopleScene).
    const int bodies = person->stacked ? 1 : 2, mesh_count = bodies + 6;
    sc_person_batches meshes[2 + 6];
    memset(meshes, 0, sizeof meshes);
    sc_person_body(person, parts, n, joint_of, false, &meshes[0]);
    if (bodies == 2) {
        sc_person_body(person, parts, n, joint_of, true, &meshes[1]);
    }
    for (int k = 0; k < 6; k++) {
        fc_face_strip strips[2];
        int count = sc_person_mouth(person, &person->rest, k, strips, 2);
        sc_person_append_strips(strips, count < 2 ? count : 2, SC_JOINT_HEAD, &meshes[bodies + k]);
    }

    sc_glb *g = sc_glb_create(person->stacked ? BAKE_GENERATOR_STACKED : BAKE_GENERATOR_PEOPLE);
    // Materials: one per paint used anywhere, in paint order. Field holds cloth and skin nearly matte (chapter 19);
    // Shapes keeps SimpleMaterial's, roughness 0.
    const float roughness = person->stacked ? 0.0f : 0.82f;
    int material_of[SC_PERSON_PAINTS];
    for (int paint = 0; paint < SC_PERSON_PAINTS; paint++) {
        bool painted = false;
        for (int m = 0; m < mesh_count && !painted; m++) {
            for (int i = 0; i < meshes[m].count; i++) {
                painted = painted || meshes[m].batch[i].paint == paint;
            }
        }
        material_of[paint] = -1;
        if (!painted) {
            continue;
        }
        const float *srgb = person->colours[paint];
        sc_json *extras = sc_json_object();
        sc_json_set(extras, "paint", sc_json_string(sc_person_paint_names[paint]));
        sc_json *rgb = sc_json_array();
        for (int k = 0; k < 3; k++) {
            sc_json_append(rgb, sc_json_float(srgb[k]));
        }
        sc_json_set(extras, "srgb", rgb);
        sc_glb_material m = {sc_person_paint_names[paint], {linear(srgb[0]), linear(srgb[1]), linear(srgb[2]), 1}, 0, roughness, false, false,
                             false, extras};
        material_of[paint] = sc_glb_add_material(g, &m);
    }
    // The joints at rest, as nodes in the skeleton's order, then the skin over them.
    int joints[SC_PERSON_MAX_JOINTS];
    float ibm[16 * SC_PERSON_MAX_JOINTS];
    for (int j = 0; j < joint_count; j++) {
        sc_glb_trs trs = {{local[j].translation[0], local[j].translation[1], local[j].translation[2]},
                          {local[j].rotation[0], local[j].rotation[1], local[j].rotation[2], local[j].rotation[3]},
                          {1, 1, 1}};
        int parent = sc_person_joint_parents[j];
        joints[j] = sc_glb_add_node(g, sc_person_joint_names[j], -1, parent < 0 ? -1 : joints[parent], &trs);
        inverse_bind(&world[j], ibm + 16 * j);
    }
    char name[sizeof pkg->id + 64], asset_name[sizeof person->variant + 8];
    snprintf(asset_name, sizeof asset_name, "person-%s", person->variant);
    snprintf(name, sizeof name, "%s.%s", pkg->id, asset_name);
    int skin = sc_glb_add_skin(g, name, joints, joint_count, ibm, joints[SC_JOINT_HIPS]);
    // The meshes, each on its own node at the root, bound to the skin: the bodies, then the six mouths.
    unsigned vertices = 0, triangles = 0;
    for (int m = 0; m < mesh_count; m++) {
        char mesh_name[32];
        snprintf(mesh_name, sizeof mesh_name, "%s", m == 0 ? "body" : "body-distant");
        if (m >= bodies) {
            snprintf(mesh_name, sizeof mesh_name, "mouth.%s", signal_names[m - bodies]);
        }
        sc_glb_primitive prims[SC_PERSON_PAINTS];
        uint8_t *joint_bytes[SC_PERSON_PAINTS], *weight_bytes[SC_PERSON_PAINTS];
        for (int i = 0; i < meshes[m].count; i++) {
            const sc_person_batch *batch = &meshes[m].batch[i];
            joint_bytes[i] = calloc(4 * (size_t)(batch->vertex_count ? batch->vertex_count : 1), 1);
            weight_bytes[i] = calloc(4 * (size_t)(batch->vertex_count ? batch->vertex_count : 1), 1);
            for (uint32_t v = 0; v < batch->vertex_count; v++) {
                joint_bytes[i][4 * v] = batch->joints[v];
                weight_bytes[i][4 * v] = 255;
            }
            prims[i] = (sc_glb_primitive){.material = material_of[batch->paint], .vertex_count = batch->vertex_count, .positions = batch->positions,
                                          .normals = batch->normals, .index_count = batch->index_count, .indices = batch->indices,
                                          .joints = joint_bytes[i], .weights = weight_bytes[i]};
            vertices += batch->vertex_count;
            triangles += batch->index_count / 3;
        }
        int mesh = sc_glb_add_mesh(g, mesh_name, prims, meshes[m].count);
        for (int i = 0; i < meshes[m].count; i++) {
            free(joint_bytes[i]);
            free(weight_bytes[i]);
        }
        if (mesh >= 0) {
            sc_glb_set_skin(g, sc_glb_add_node(g, mesh_name, mesh, -1, NULL), skin);
        }
        sc_person_batches_free(&meshes[m]);
    }
    sc_json *extras = sc_json_object();
    sc_json_set(extras, "profile", sc_json_string(person->stacked ? SC_GLB_PROFILE_STACKED : SC_GLB_PROFILE_PEOPLE));
    sc_json_set(extras, "package", provenance(pkg));
    if (person->stacked) {
        sc_json_set(extras, "construction", sc_json_string("StadiumKit's stacked figures, ported to C (stadium/stacked.h)"));
    } else {
        sc_json_set(extras, "library", library());
    }
    sc_json_set(extras, "asset", sc_json_string(asset_name));
    sc_json_set(extras, "frame", sc_json_string("figure"));
    sc_json_set(extras, "about",
                sc_json_string(person->stacked
                                   ? "A Shapes person on the shared skeleton and its four hinges, at rest in the figure frame: x the person's "
                                     "right, y up, z backward (the face looks along -z), the seat contact or the ground under the soles at y = 0."
                                   : "A Field person with a fitted shirt (stadium/shirt.h) on the shared skeleton, at rest in the library's figure frame: x the person's right, y up, z "
                                     "backward (the face looks along -z), the seat contact or the ground under the soles at y = 0."));
    sc_json *recipes = sc_json_array();
    const char *ids[2] = {person->world, person->expressions};
    for (int i = 0; i < 2; i++) {
        const char *sha = NULL;
        sc_package_recipe_named(pkg, ids[i], &sha);
        sc_json *e = sc_json_object();
        sc_json_set(e, "role", sc_json_string(person->role));
        sc_json_set(e, "id", sc_json_string(ids[i]));
        sc_json_set(e, "sha256", sc_json_string(sha ? sha : ""));
        sc_json_append(recipes, e);
    }
    sc_json_set(extras, "recipes", recipes);
    sc_json_set(extras, "person", person_json(person));
    sc_glb_set_extras(g, -1, extras);
    sc_baked *out = &b->assets[b->count++];
    memset(out, 0, sizeof *out);
    snprintf(out->name, sizeof out->name, "%s", asset_name);
    snprintf(out->file, sizeof out->file, "%s.glb", asset_name);
    snprintf(out->frame, sizeof out->frame, "figure");
    out->data = sc_glb_finish(g, &out->size);
    sc_sha256_hex(out->data, out->size, out->sha256);
    out->vertices = vertices;
    out->triangles = triangles;
    return true;
}

// MARK: Supports

static const struct {
    const char *frame, *about;
} support_about[SC_WHEELCHAIR_PARTS] = {
    {"figure",
     "The wheelchair's fixed part (seat, back and upright frame) in its occupant's figure frame: x the occupant's right, y up, z backward, "
     "the seat surface at y = 0. sc_wheelchair_place keeps it where it is."},
    {"deck-top",
     "The wheelchair's wheels, hand rims and casters standing on y = 0: the figure frame lowered to the deck's top, where "
     "sc_wheelchair_place puts it."},
    {"box", "One frame box with half extents of one about its centre: sc_wheelchair_place makes it the deck, the footplate and each "
            "lower tube, in the figure frame."},
};

/// A support file: its parts in their asset's frame and how the package's people are drawn.
typedef struct support_file {
    const char *role, *name, *frame, *about;
    const fc_part *parts;
    int count;
    /// A distant mesh (Field's people have one) and the paints' roughness (Field's matte cloth 0.82, else RealityKit's 0).
    bool distant;
    float roughness;
    int field_chair;  // Field wheelchair part index, or -1 for the standard parts tessellation.
} support_file;

/// A support as the app draws it with its occupant (DD-ENG-13): MeshBuilder's batches, near and, where the package's
/// people have one, distant, in the support's paints.
static bool bake_support_file(sc_bake *b, const sc_package *pkg, const support_file *f, char *error, size_t size) {
    if (b->count >= (int)SC_COUNT(b->assets)) {
        return failf(error, size, "too many assets");
    }
    const char *id = NULL;
    const sc_json *support = sc_package_recipe(pkg, f->role, &id);
    sc_person_batches meshes[2];
    memset(meshes, 0, sizeof meshes);
    int mesh_count = f->distant ? 2 : 1;
    for (int m = 0; m < mesh_count; m++) {
        if (f->field_chair >= 0) {
            sc_field_wheelchair_mesh(f->field_chair, m == 1, &meshes[m]);
        } else {
            sc_person_tessellate(f->parts, f->count, NULL, m == 1, &meshes[m]);
        }
    }
    sc_glb *g = sc_glb_create(BAKE_GENERATOR_SUPPORT);
    // SupportLook: the package's frame, cushion and tyre colours, else SupportLook.field's; the people's paint.
    int material_of[SC_SUPPORT_PAINTS];
    const sc_json *colours = sc_json_get(parameters(support), "colors");
    for (int which = 0; which < SC_SUPPORT_PAINTS; which++) {
        material_of[which] = -1;
        bool painted = false;
        for (int i = 0; i < meshes[0].count; i++) {
            painted = painted || meshes[0].batch[i].paint == which;
        }
        if (!painted) {
            continue;
        }
        double srgb[3];
        bool from_package = paint(sc_json_get(colours, sc_support_paint_names[which]), srgb);
        if (!from_package) {
            for (int k = 0; k < 3; k++) {
                srgb[k] = sc_support_field_colours[which][k];
            }
        }
        sc_json *extras = sc_json_object();
        sc_json_set(extras, "paint", sc_json_string(sc_support_paint_names[which]));
        sc_json *rgb = sc_json_array();
        for (int k = 0; k < 3; k++) {
            sc_json_append(rgb, from_package ? sc_json_double(srgb[k]) : sc_json_float((float)srgb[k]));
        }
        sc_json_set(extras, "srgb", rgb);
        sc_json_set(extras, "colour", sc_json_string(from_package ? "package" : "app"));
        sc_glb_material m = {sc_support_paint_names[which], {linear(srgb[0]), linear(srgb[1]), linear(srgb[2]), 1}, 0, f->roughness, false, false,
                             false, extras};
        material_of[which] = sc_glb_add_material(g, &m);
    }
    unsigned vertices = 0, triangles = 0;
    for (int m = 0; m < mesh_count; m++) {
        char mesh_name[48];
        snprintf(mesh_name, sizeof mesh_name, "%s%s", f->name, m == 1 ? "-distant" : "");
        sc_glb_primitive prims[SC_SUPPORT_PAINTS];
        for (int i = 0; i < meshes[m].count; i++) {
            const sc_person_batch *batch = &meshes[m].batch[i];
            prims[i] = (sc_glb_primitive){.material = material_of[batch->paint], .vertex_count = batch->vertex_count, .positions = batch->positions,
                                          .normals = batch->normals, .index_count = batch->index_count, .indices = batch->indices};
            vertices += batch->vertex_count;
            triangles += batch->index_count / 3;
        }
        int mesh = sc_glb_add_mesh(g, mesh_name, prims, meshes[m].count);
        if (mesh >= 0) {
            sc_glb_add_node(g, mesh_name, mesh, -1, NULL);
        }
        sc_person_batches_free(&meshes[m]);
    }
    sc_json *extras = sc_json_object();
    sc_json_set(extras, "profile", sc_json_string(SC_GLB_PROFILE_SUPPORT));
    sc_json_set(extras, "package", provenance(pkg));
    sc_json_set(extras, "library", library());
    sc_json_set(extras, "asset", sc_json_string(f->name));
    sc_json_set(extras, "frame", sc_json_string(f->frame));
    sc_json_set(extras, "about", sc_json_string(f->about));
    sc_json *recipes = sc_json_array();
    const recipe *r = id ? recipe_named(pkg, id) : NULL;
    if (r) {
        sc_json *e = sc_json_object();
        sc_json_set(e, "role", sc_json_string(f->role));
        sc_json_set(e, "id", sc_json_string(r->id));
        sc_json_set(e, "sha256", sc_json_string(r->sha256));
        sc_json_append(recipes, e);
    }
    sc_json_set(extras, "recipes", recipes);
    sc_glb_set_extras(g, -1, extras);
    sc_baked *out = &b->assets[b->count++];
    memset(out, 0, sizeof *out);
    snprintf(out->name, sizeof out->name, "%s", f->name);
    snprintf(out->file, sizeof out->file, "%s.glb", f->name);
    snprintf(out->frame, sizeof out->frame, "%s", f->frame);
    out->data = sc_glb_finish(g, &out->size);
    sc_sha256_hex(out->data, out->size, out->sha256);
    out->vertices = vertices;
    out->triangles = triangles;
    return true;
}

// MARK: Props drawn with the people

/// A paint of a drawn file: its name, sRGB and where the colour came from ("package", "library" or "app").
typedef struct drawn_paint {
    const char *name;
    double srgb[3];
    const char *colour;
} drawn_paint;

/// A file of parts the scene draws as it draws its people (stadium-glb-3): MeshBuilder's batches, one mesh per entry,
/// each on its own untransformed root, painted by the batches' paint values.
typedef struct drawn_file {
    const char *name, *frame, *about;
    int mesh_count;
    char mesh_names[8][32];
    sc_person_batches meshes[8];
    drawn_paint paints[96];
    float roughness;
    /// The recipes it reads, NULL-terminated, for the provenance.
    const char *const *roles;
    /// The construction it follows when FieldConstruction does not build it.
    const char *construction;
    /// Whether it turns with the collectible's head, and that head's pivot.
    bool turns;
    float pivot[3];
} drawn_file;

static bool bake_drawn(sc_bake *b, const sc_package *pkg, drawn_file *f, char *error, size_t size) {
    if (b->count >= (int)SC_COUNT(b->assets)) {
        return failf(error, size, "too many assets");
    }
    sc_glb *g = sc_glb_create(BAKE_GENERATOR_SUPPORT);
    // One material per paint, in the order the meshes first use them.
    int material_of[96];
    for (int i = 0; i < 96; i++) {
        material_of[i] = -1;
    }
    for (int m = 0; m < f->mesh_count; m++) {
        for (int i = 0; i < f->meshes[m].count; i++) {
            int paint = f->meshes[m].batch[i].paint;
            if (paint < 0 || paint >= 96 || material_of[paint] >= 0) {
                continue;
            }
            const drawn_paint *d = &f->paints[paint];
            sc_json *extras = sc_json_object();
            sc_json_set(extras, "paint", sc_json_string(d->name));
            sc_json *rgb = sc_json_array();
            bool package = strcmp(d->colour, "package") == 0;
            for (int k = 0; k < 3; k++) {
                sc_json_append(rgb, package ? sc_json_double(d->srgb[k]) : sc_json_float((float)d->srgb[k]));
            }
            sc_json_set(extras, "srgb", rgb);
            sc_json_set(extras, "colour", sc_json_string(d->colour));
            sc_glb_material mat = {d->name, {linear(d->srgb[0]), linear(d->srgb[1]), linear(d->srgb[2]), 1}, 0, f->roughness, false, false, false,
                                   extras};
            material_of[paint] = sc_glb_add_material(g, &mat);
        }
    }
    unsigned vertices = 0, triangles = 0;
    for (int m = 0; m < f->mesh_count; m++) {
        sc_glb_primitive prims[SC_PERSON_PAINTS];
        for (int i = 0; i < f->meshes[m].count; i++) {
            const sc_person_batch *batch = &f->meshes[m].batch[i];
            prims[i] = (sc_glb_primitive){.material = material_of[batch->paint], .vertex_count = batch->vertex_count, .positions = batch->positions,
                                          .normals = batch->normals, .index_count = batch->index_count, .indices = batch->indices};
            vertices += batch->vertex_count;
            triangles += batch->index_count / 3;
        }
        int mesh = sc_glb_add_mesh(g, f->mesh_names[m], prims, f->meshes[m].count);
        if (mesh >= 0) {
            sc_glb_add_node(g, f->mesh_names[m], mesh, -1, NULL);
        }
        sc_person_batches_free(&f->meshes[m]);
    }
    sc_json *extras = sc_json_object();
    sc_json_set(extras, "profile", sc_json_string(SC_GLB_PROFILE_SUPPORT));
    sc_json_set(extras, "package", provenance(pkg));
    if (f->construction) {
        sc_json_set(extras, "construction", sc_json_string(f->construction));
    } else {
        sc_json_set(extras, "library", library());
    }
    sc_json_set(extras, "asset", sc_json_string(f->name));
    sc_json_set(extras, "frame", sc_json_string(f->frame));
    sc_json_set(extras, "about", sc_json_string(f->about));
    if (f->turns) {
        sc_json *at = sc_json_array();
        for (int k = 0; k < 3; k++) {
            sc_json_append(at, sc_json_float(f->pivot[k]));
        }
        sc_json_set(extras, "pivot", at);
    }
    sc_json *recipes = sc_json_array();
    for (int i = 0; f->roles && f->roles[i]; i++) {
        const char *id = NULL;
        sc_package_recipe(pkg, f->roles[i], &id);
        const recipe *r = id ? recipe_named(pkg, id) : NULL;
        if (r) {
            sc_json *e = sc_json_object();
            sc_json_set(e, "role", sc_json_string(f->roles[i]));
            sc_json_set(e, "id", sc_json_string(r->id));
            sc_json_set(e, "sha256", sc_json_string(r->sha256));
            sc_json_append(recipes, e);
        }
    }
    sc_json_set(extras, "recipes", recipes);
    sc_glb_set_extras(g, -1, extras);
    sc_baked *out = &b->assets[b->count++];
    memset(out, 0, sizeof *out);
    snprintf(out->name, sizeof out->name, "%s", f->name);
    snprintf(out->file, sizeof out->file, "%s.glb", f->name);
    snprintf(out->frame, sizeof out->frame, "%s", f->frame);
    out->data = sc_glb_finish(g, &out->size);
    sc_sha256_hex(out->data, out->size, out->sha256);
    out->vertices = vertices;
    out->triangles = triangles;
    return true;
}

/// The face's three paints, which CollectibleArt fixes whatever the package.
static void face_paints(drawn_file *f) {
    const float *colours[3] = {sc_collectible_ink, sc_collectible_open, sc_collectible_tongue};
    const int paints[3] = {FC_PAINT_INK, FC_PAINT_OPEN, FC_PAINT_TONGUE};
    for (int k = 0; k < 3; k++) {
        drawn_paint *d = &f->paints[paints[k]];
        d->name = sc_person_paint_names[paints[k]];
        d->colour = "app";
        for (int c = 0; c < 3; c++) {
            d->srgb[c] = colours[k][c];
        }
    }
}

/// The collectible's face: the pupils, then the mouth for each signal, in fc_signal order.
static void face_meshes(drawn_file *f, bool constructed, bool rounded) {
    fc_part pupils[2];
    sc_collectible_pupils(constructed, rounded, pupils);
    snprintf(f->mesh_names[0], sizeof f->mesh_names[0], "pupils");
    sc_person_tessellate(pupils, 2, NULL, false, &f->meshes[0]);
    for (int k = 0; k < 6; k++) {
        fc_face_strip strips[2];
        int n = sc_collectible_mouth(constructed, rounded, k, strips);
        snprintf(f->mesh_names[1 + k], sizeof f->mesh_names[0], "mouth.%s", signal_names[k]);
        sc_person_append_strips(strips, n, 0, &f->meshes[1 + k]);
    }
    f->mesh_count = 7;
}

/// A Field prop the scene draws with its people: the library's parts, MeshBuilder's tessellation, the package's
/// slot colours (FieldGeometry.propParts) on the people's matte cloth.
static bool bake_drawn_field(sc_bake *b, const sc_package *pkg, int index, char *error, size_t size) {
    drawn_file *f = calloc(1, sizeof *f);
    f->name = assets[index].name, f->frame = assets[index].frame, f->about = assets[index].about, f->roughness = 0.82f;
    sc_collectible_pivot(true, f->pivot);
    fc_part parts[64];
    int n = 0, prop = FC_PROP_COLLECTIBLE_BODY;
    switch (assets[index].part) {
        case DRAWN_GLOVE:
        case DRAWN_BAT: {
            prop = assets[index].part == DRAWN_GLOVE ? FC_PROP_GLOVE : FC_PROP_BAT;
            fc_params *q = prop_parameters(0, 8, 14);
            fc_params_set(q, "prop.fieldFinish", 1);
            n = fc_prop_parts(prop, q, parts, 64);
            fc_params_destroy(q);
            break;
        }
        case DRAWN_BODY:
        case DRAWN_BODY_LIT:
            n = sc_collectible_body_parts(assets[index].part == DRAWN_BODY_LIT, parts, 64);
            break;
        case DRAWN_HEAD:
            n = sc_collectible_head_parts(parts, 64);
            f->turns = true;
            break;
        default:
            face_meshes(f, true, true);
            face_paints(f);
            f->turns = true;
            break;
    }
    const char *colour_roles[4] = {prop_roles[prop], "prop.hotDog", "team.home", NULL};
    if (assets[index].part != DRAWN_FACE) {
        snprintf(f->mesh_names[0], sizeof f->mesh_names[0], "%s", f->name);
        sc_person_tessellate(parts, n < 64 ? n : 64, NULL, false, &f->meshes[0]);
        f->mesh_count = 1;
        for (int i = 0; i < f->meshes[0].count; i++) {
            int slot = f->meshes[0].batch[i].paint;
            drawn_paint *d = &f->paints[slot];
            bool from_package = false;
            slot_paint(pkg, colour_roles, slot, d->srgb, &from_package);
            d->name = fc_slot_name(slot);
            d->colour = from_package ? "package" : "library";
        }
        f->roles = colour_roles;
    } else {
        static const char *const face_roles[] = {"prop.collectible", NULL};
        f->roles = face_roles;
    }
    bool ok = bake_drawn(b, pkg, f, error, size);
    free(f);
    return ok;
}

/// The wheelchair's three files, in the package's support style; `field` keeps Field's distant meshes and matte cloth.
static bool bake_supports(sc_bake *b, const sc_package *pkg, bool field, char *error, size_t size) {
    const char *style = string_at(sc_package_recipe(pkg, "support.wheelchair", NULL), "style");
    bool rounded = !style || strcmp(style, "rounded") == 0;
    for (int part = 0; part < SC_WHEELCHAIR_PARTS; part++) {
        fc_part parts[16];
        int n = sc_wheelchair_asset_parts(part, rounded, parts, 16);
        support_file f = {"support.wheelchair", sc_wheelchair_part_names[part], support_about[part].frame, support_about[part].about, parts, n,
                          field && part != SC_WHEELCHAIR_BOX, field ? 0.82f : 0.0f, field ? part : -1};
        if (!bake_support_file(b, pkg, &f, error, size)) {
            return false;
        }
    }
    return true;
}

/// Every person the manifest lists, role by role in its order.
static bool bake_people(sc_bake *b, const sc_package *pkg, char *error, size_t size) {
    const sc_json *roles = sc_json_get(sc_package_manifest(pkg), "roles");
    for (int r = 0; roles && r < roles->count; r++) {
        for (int i = 0; i < sc_person_count(pkg, roles->keys[r]); i++) {
            sc_person person;
            if (!sc_person_load(pkg, roles->keys[r], i, &person, error, size) || !bake_person(b, pkg, &person, error, size)) {
                return false;
            }
        }
    }
    return true;
}

/// Whether a role's recipe opts into the library's construction (ConstructedStyle: the "constructed" pattern).
static bool constructed_role(const sc_package *pkg, const char *role) {
    const char *pattern = string_at(parameters(sc_package_recipe(pkg, role, NULL)), "pattern");
    return pattern && strcmp(pattern, "constructed") == 0;
}

/// SkinRecipe.color: a recipe's colour if it is three numbers in 0...1, else the fallback.
static void recipe_colour(const sc_json *from, const char *name, const double fallback[3], double out[3]) {
    const sc_json *a = sc_json_get(sc_json_get(parameters(from), "colors"), name);
    bool ok = a && a->type == SC_JSON_ARRAY && a->count == 3;
    for (int c = 0; ok && c < 3; c++) {
        const sc_json *v = a->items[c];
        ok = v->type == SC_JSON_NUMBER && isfinite(v->number) && v->number >= 0 && v->number <= 1;
    }
    for (int c = 0; c < 3; c++) {
        out[c] = ok ? a->items[c]->number : fallback[c];
    }
}

static sc_json *colour_json(const double c[3]) {
    sc_json *a = sc_json_array();
    for (int k = 0; k < 3; k++) {
        sc_json_append(a, sc_json_double(c[k]));
    }
    return a;
}

/// A recipe's style, rounded unless it says stacked (the SkinStyle a missing recipe defaults to).
static const char *recipe_style(const sc_json *from) {
    const char *style = string_at(from, "style");
    return style && strcmp(style, "stacked") == 0 ? "stacked" : "rounded";
}

/// PortraitContext.markStyle and .thoughtPalette/.thoughtStyle, as the cast's looks (DD-ENG-35): the marks' paints,
/// pattern and style from effect.residue, the cloud's fill, ink and style from signal.thought.
static void looks_json(const sc_package *pkg, sc_json *cast) {
    const sc_json *residue = sc_package_recipe(pkg, "effect.residue", NULL);
    static const double ketchup[3] = {0.78, 0.1, 0.08}, mustard[3] = {0.98, 0.78, 0.08};
    double k[3], m[3];
    recipe_colour(residue, "ketchup", ketchup, k);
    recipe_colour(residue, "mustard", mustard, m);
    sc_json *marks = sc_json_object();
    sc_json_set(marks, "ketchup", colour_json(k));
    sc_json_set(marks, "mustard", colour_json(m));
    const char *pattern = string_at(parameters(residue), "pattern");
    sc_json_set(marks, "streakAndDrops", sc_json_bool(pattern && strcmp(pattern, "streak and drops") == 0));
    sc_json_set(marks, "style", sc_json_string(recipe_style(residue)));
    sc_json_set(cast, "marks", marks);
    const sc_json *thought = sc_package_recipe(pkg, "signal.thought", NULL);
    static const double paper[3] = {1, 1, 1}, ink[3] = {0.11, 0.18, 0.25};
    double fill[3], rim[3];
    recipe_colour(thought, "fill", paper, fill);
    recipe_colour(thought, "ink", ink, rim);
    sc_json *cloud = sc_json_object();
    sc_json_set(cloud, "fill", colour_json(fill));
    sc_json_set(cloud, "ink", colour_json(rim));
    sc_json_set(cloud, "style", sc_json_string(recipe_style(thought)));
    sc_json_set(cast, "thought", cloud);
}

static sc_json *support_json(const sc_package *pkg, const char *role) {
    // PortraitContext.supportLook: SupportLook.field without a recipe, else the recipe's style and colours.
    static const double frame[3] = {0.32, 0.36, 0.42}, cushion[3] = {0.2, 0.42, 0.62}, tyre[3] = {0.1, 0.1, 0.11};
    const sc_json *r = sc_package_recipe(pkg, role, NULL);
    double f[3], c[3], t[3];
    recipe_colour(r, "frame", frame, f);
    recipe_colour(r, "cushion", cushion, c);
    recipe_colour(r, "tyre", tyre, t);
    sc_json *o = sc_json_object();
    sc_json_set(o, "style", sc_json_string(recipe_style(r)));
    sc_json_set(o, "frame", colour_json(f));
    sc_json_set(o, "cushion", colour_json(c));
    sc_json_set(o, "tyre", colour_json(t));
    return o;
}

/// The board's looks (DD-ENG-41): what the close-ups draw with besides the people's own colours. PortraitContext's
/// outline weight (display.portrait, bounded to 0.5...3), the seat's and the wheelchair's SupportLook, ItemArt's style
/// and paints (prop.hotDog), the phone's back and screen (prop.phone), CollectibleArt.art (prop.collectible), the result
/// strip's marks (signal.correct and signal.incorrect), and where the props are constructed, the slots' paints
/// FieldGeometry.propParts gives the foods, the phone's shell and the collectible's body and head.
static sc_json *board_json(const sc_package *pkg) {
    sc_json *board = sc_json_object();
    const sc_json *portrait = parameters(sc_package_recipe(pkg, "display.portrait", NULL));
    const sc_json *outline = sc_json_get(portrait, "outline");
    double weight = outline && outline->type == SC_JSON_NUMBER && isfinite(outline->number) ? (double)(float)outline->number : 1;
    sc_json_set(board, "outline", sc_json_double(weight < 0.5 ? 0.5 : weight > 3 ? 3 : weight));
    sc_json_set(board, "seat", support_json(pkg, "support.seat"));
    sc_json_set(board, "wheelchair", support_json(pkg, "support.wheelchair"));
    const sc_json *food = sc_package_recipe(pkg, "prop.hotDog", NULL);
    static const double bun[3] = {0.92, 0.67, 0.34}, filling[3] = {0.72, 0.22, 0.13}, stripe[3] = {1, 0.84, 0.1};
    double c[3];
    sc_json *items = sc_json_object();
    sc_json_set(items, "style", sc_json_string(recipe_style(food)));
    recipe_colour(food, "bun", bun, c);
    sc_json_set(items, "bun", colour_json(c));
    recipe_colour(food, "filling", filling, c);
    sc_json_set(items, "filling", colour_json(c));
    recipe_colour(food, "stripe", stripe, c);
    sc_json_set(items, "stripe", colour_json(c));
    sc_json_set(board, "items", items);
    const sc_json *phone_recipe = sc_package_recipe(pkg, "prop.phone", NULL);
    static const double back[3] = {0.1, 0.1, 0.12}, screen[3] = {0.3, 0.55, 0.85};
    sc_json *phone = sc_json_object();
    recipe_colour(phone_recipe, "back", back, c);
    sc_json_set(phone, "back", colour_json(c));
    recipe_colour(phone_recipe, "screen", screen, c);
    sc_json_set(phone, "screen", colour_json(c));
    sc_json_set(board, "phone", phone);
    const sc_json *doll = sc_package_recipe(pkg, "prop.collectible", NULL);
    static const double body[3] = {0.2, 0.45, 0.75}, head[3] = {0.96, 0.9, 0.82}, cap[3] = {0.85, 0.2, 0.2}, lit[3] = {1, 0.231, 0.188};
    sc_json *collectible = sc_json_object();
    sc_json_set(collectible, "style", sc_json_string(recipe_style(doll)));
    recipe_colour(doll, "body", body, c);
    sc_json_set(collectible, "body", colour_json(c));
    recipe_colour(doll, "head", head, c);
    sc_json_set(collectible, "head", colour_json(c));
    recipe_colour(doll, "cap", cap, c);
    sc_json_set(collectible, "cap", colour_json(c));
    recipe_colour(doll, "lit", lit, c);
    sc_json_set(collectible, "lit", colour_json(c));
    sc_json_set(board, "collectible", collectible);
    // ResultStrip's mark colours: the recipe's, its own default where the recipe has none, Color.green and Color.red (the
    // light system colours) without the recipe.
    static const double correct[3] = {0.2, 0.7, 0.3}, incorrect[3] = {0.86, 0.2, 0.18};
    static const double green[3] = {0.204, 0.78, 0.349}, red[3] = {1, 0.231, 0.188};
    sc_json *results = sc_json_object();
    const sc_json *right = sc_package_recipe(pkg, "signal.correct", NULL), *wrong = sc_package_recipe(pkg, "signal.incorrect", NULL);
    recipe_colour(right, "mark", right ? correct : green, c);
    sc_json_set(results, "correct", colour_json(c));
    recipe_colour(wrong, "mark", wrong ? incorrect : red, c);
    sc_json_set(results, "incorrect", colour_json(c));
    sc_json_set(board, "results", results);
    // Field coverage's (milestone 5a): PortraitContext.ballPaint, FieldCast.equipment's wood and leather where the props
    // are not constructed, and RideRig.wearPieces' worn turf.
    static const double white[3] = {1, 1, 1}, wood[3] = {0.82, 0.66, 0.42}, leather[3] = {0.55, 0.32, 0.16}, worn[3] = {0.45, 0.4, 0.22};
    sc_json *field = sc_json_object();
    recipe_colour(sc_package_recipe(pkg, "prop.ball", NULL), "leather", white, c);
    sc_json_set(field, "ball", colour_json(c));
    recipe_colour(sc_package_recipe(pkg, "prop.bat", NULL), "wood", wood, c);
    sc_json_set(field, "batWood", colour_json(c));
    recipe_colour(sc_package_recipe(pkg, "prop.glove", NULL), "leather", leather, c);
    sc_json_set(field, "gloveLeather", colour_json(c));
    recipe_colour(sc_package_recipe(pkg, "effect.wear", NULL), "worn", worn, c);
    sc_json_set(field, "worn", colour_json(c));
    sc_json_set(board, "field", field);
    // RideRig.BoardBadge: the home side's short name, its colours and Field r2's folded tab; none without a short name.
    const sc_json *home = sc_package_recipe(pkg, "team.home", NULL);
    const char *short_name = sc_package_home_badge(pkg), *pattern = string_at(parameters(home), "pattern");
    if (short_name && short_name[0] && strlen(short_name) < 64) {
        static const double primary[3] = {1, 1, 1}, secondary[3] = {0, 0, 0};
        sc_json *badge = sc_json_object();
        sc_json_set(badge, "short", sc_json_string(short_name));
        recipe_colour(home, "primary", primary, c);
        sc_json_set(badge, "primary", colour_json(c));
        recipe_colour(home, "secondary", secondary, c);
        sc_json_set(badge, "secondary", colour_json(c));
        sc_json_set(badge, "foldedTab", sc_json_bool(pattern && strcmp(pattern, "folded tab") == 0));
        sc_json_set(board, "badge", badge);
    }
    if (!constructed_role(pkg, "prop.hotDog")) {
        return board;
    }
    static const struct {
        const char *name;
        int prop;
    } props[] = {{"hotDog", FC_PROP_HOT_DOG},
                 {"bun", FC_PROP_BUN},
                 {"mustard", FC_PROP_MUSTARD},
                 {"phone", FC_PROP_PHONE},
                 {"collectibleBody", FC_PROP_COLLECTIBLE_BODY},
                 {"collectibleHead", FC_PROP_COLLECTIBLE_HEAD},
                 {"ball", FC_PROP_BALL},
                 {"glove", FC_PROP_GLOVE},
                 {"bat", FC_PROP_BAT}};
    sc_json *paints = sc_json_object();
    for (size_t k = 0; k < SC_COUNT(props); k++) {
        const char *roles[4] = {prop_roles[props[k].prop], "prop.hotDog", "team.home", NULL};
        sc_json *slots = sc_json_object();
        // propParameters(unit: nil, detail: 0, lit:, rings: 8, segments: 14), unlit and lit (the collectible's rim).
        for (int lit_rim = 0; lit_rim < 2; lit_rim++) {
            fc_params *q = fc_params_create();
            fc_params_set(q, "prop.detail", 0);
            fc_params_set(q, "prop.fieldFinish", 1);
            fc_params_set(q, "collectible.lit", lit_rim);
            fc_params_set(q, "prop.rings", 8);
            fc_params_set(q, "prop.segments", 14);
            fc_part parts[96];
            int n = fc_prop_parts(props[k].prop, q, parts, 96);
            fc_params_destroy(q);
            for (int i = 0; i < n && i < 96; i++) {
                const char *name = fc_slot_name(parts[i].slot);
                if (sc_json_get(slots, name)) {
                    continue;
                }
                double srgb[3];
                bool from_package = false;
                slot_paint(pkg, roles, parts[i].slot, srgb, &from_package);
                sc_json_set(slots, name, colour_json(srgb));
            }
        }
        sc_json_set(paints, props[k].name, slots);
    }
    sc_json_set(board, "props", paints);
    return board;
}

/// What the presentation reads from a package to cast and seat its people, so a front end needs no package (DD-ENG-29):
/// each people role's variants in the manifest's order (ResolvedSkin.variant picks by index), the neighbours' budget
/// (venue.seat's count, VenueLayout.build), ConstructedStyle's three switches, and the seat support's style
/// (SupportLook.style, which sc_chair_place takes). NULL for a package without people.
static sc_json *cast_json(const sc_package *pkg) {
    const sc_json *roles = sc_json_get(sc_package_manifest(pkg), "roles");
    sc_json *people = sc_json_object();
    int listed = 0;
    for (int r = 0; roles && r < roles->count; r++) {
        int n = sc_person_count(pkg, roles->keys[r]);
        if (n == 0) {
            continue;
        }
        sc_json *list = sc_json_array();
        const sc_json *entries = roles->items[r];
        for (int i = 0; i < n; i++) {
            const char *variant = string_at(entries->items[i], "variant");
            sc_json_append(list, sc_json_string(variant ? variant : ""));
        }
        sc_json_set(people, roles->keys[r], list);
        listed++;
    }
    if (listed == 0) {
        sc_json_free(people);
        return NULL;
    }
    sc_json *cast = sc_json_object();
    const sc_json *seat_row = parameters(sc_package_recipe(pkg, "venue.seat", NULL));
    const sc_json *count = seat_row ? sc_json_get(seat_row, "count") : NULL;
    // Int(recipe.number("count", 480)), truncated as Swift converts it.
    sc_json_set(cast, "companions", sc_json_int((int64_t)(count && count->type == SC_JSON_NUMBER ? count->number : 480)));
    sc_json *constructed = sc_json_object();
    sc_json_set(constructed, "props", sc_json_bool(constructed_role(pkg, "prop.hotDog")));
    sc_json_set(constructed, "ride", sc_json_bool(constructed_role(pkg, "ride.vehicle")));
    sc_json_set(constructed, "venue", sc_json_bool(constructed_role(pkg, "venue.shell")));
    sc_json_set(cast, "constructed", constructed);
    sc_json_set(cast, "people", people);
    // A recipe always names its style; without a seat support recipe the app keeps SupportLook.field, which is rounded.
    const char *style = string_at(sc_package_recipe(pkg, "support.seat", NULL), "style");
    sc_json_set(cast, "seat", sc_json_string(style && strcmp(style, "stacked") == 0 ? "stacked" : "rounded"));
    looks_json(pkg, cast);
    return cast;
}

/// What AudioPalette reads from a package (DD-ENG-66): each audio role's recipe pitch, level and voice as the recipe has
/// them (numbers and strings only, which is all SkinRecipe.number and .string read), so a front end makes the palette
/// with no package. NULL for a package with no audio recipes.
static sc_json *audio_json(const sc_package *pkg) {
    sc_json *audio = sc_json_object();
    int listed = 0;
    for (int r = 0; r < SC_AUDIO_ROLES; r++) {
        const sc_json *bound = sc_package_recipe(pkg, sc_audio_role_names[r], NULL);
        if (!bound) {
            continue;
        }
        const sc_json *ps = parameters(bound);
        sc_json *entry = sc_json_object();
        static const char *const numbers[2] = {"pitch", "level"};
        for (int k = 0; k < 2; k++) {
            const sc_json *v = ps ? sc_json_get(ps, numbers[k]) : NULL;
            if (v && v->type == SC_JSON_NUMBER) {
                sc_json_set(entry, numbers[k], sc_json_double(v->number));
            }
        }
        const char *voice = string_at(ps, "voice");
        if (voice) {
            sc_json_set(entry, "voice", sc_json_string(voice));
        }
        sc_json_set(audio, sc_audio_role_names[r], entry);
        listed++;
    }
    if (listed == 0) {
        sc_json_free(audio);
        return NULL;
    }
    return audio;
}

/// assets.json: the bake's profile, generator and package, and each file's frame, size, digest and counts.
static void finish_manifest(sc_bake *b, const sc_package *pkg, const char *profile, const char *generator, bool with_library) {
    sc_json *m = sc_json_object();
    sc_json_set(m, "profile", sc_json_string(profile));
    sc_json_set(m, "generator", sc_json_string(generator));
    sc_json_set(m, "package", provenance(pkg));
    if (with_library) {
        sc_json_set(m, "library", library());
    }
    sc_json *cast = cast_json(pkg);
    if (cast) {
        sc_json_set(m, "cast", cast);
        sc_json_set(m, "board", board_json(pkg));
    }
    sc_json *audio = audio_json(pkg);
    if (audio) {
        sc_json_set(m, "audio", audio);
    }
    sc_json *list = sc_json_object();
    for (int i = 0; i < b->count; i++) {
        sc_json *e = sc_json_object();
        sc_json_set(e, "file", sc_json_string(b->assets[i].file));
        sc_json_set(e, "frame", sc_json_string(b->assets[i].frame));
        sc_json_set(e, "bytes", sc_json_int((int64_t)b->assets[i].size));
        sc_json_set(e, "sha256", sc_json_string(b->assets[i].sha256));
        sc_json_set(e, "vertices", sc_json_int(b->assets[i].vertices));
        sc_json_set(e, "triangles", sc_json_int(b->assets[i].triangles));
        sc_json_set(list, b->assets[i].name, e);
    }
    sc_json_set(m, "assets", list);
    b->manifest = sc_json_write_pretty(m);
    sc_json_free(m);
}

static bool bake_daylight(sc_bake *b, const sc_package *pkg, const sc_stadium_parameters *p, char *error, size_t size);

bool sc_bake_field(const sc_package *pkg, sc_bake *b, char *error, size_t size) {
    memset(b, 0, sizeof *b);
    if (!constructed(pkg, "venue.shell") || !constructed(pkg, "ride.vehicle") || !constructed(pkg, "prop.hotDog")) {
        return failf(error, size, "package %s does not construct its venue, ride and props with FieldConstruction", pkg->id);
    }
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    fc_mesh *mesh = fc_mesh_create();
    bool ok = true;
    for (int i = 0; ok && i < (int)SC_COUNT(assets); i++) {
        used roles = {0};
        const char *prop_colours[4];
        const char *const *colours = build_asset(pkg, i, mesh, &roles, prop_colours);
        sc_glb_trs placement = sc_bake_board_placement(&p);
        sc_json *extras = NULL;
        if (assets[i].kind == MOUNT && assets[i].part >= 2) {
            // The service fitting's measurements at rest, for posing the turntable and the strut (chapter 28).
            used ride_used = {0};
            fc_params *q = ride_parameters(pkg, &p, &ride_used);
            fc_fitting fitting = fc_mount_fitting(q, 0);
            fc_params_destroy(q);
            extras = sc_json_object();
            sc_json_set(extras, "fitting", fitting_json(&fitting));
        }
        if (assets[i].kind == SEAT && assets[i].part == SC_SEAT_CHAIR) {
            // What sc_seating_place needs: the numbers fc_build_seating reads from the venue's parameters.
            used venue_used = {0};
            sc_kart_parameters kart;
            sc_stadium_kart(&p, &kart);
            fc_params *q = venue_parameters(pkg, &p, &kart, &venue_used);
            extras = sc_json_object();
            sc_json_set(extras, "seating", sc_seating_parameters_json(q));
            fc_params_destroy(q);
            for (int k = 0; k < venue_used.count; k++) {
                use(&roles, venue_used.roles[k]);
            }
        } else if (assets[i].kind == WEAR) {
            // What fc_build_wear reads (the effect's study values) and the grid's cell.
            fc_params *q = wear_parameters(pkg);
            sc_json *wear = sc_json_object(), *parameters = sc_json_object();
            sc_json_set(parameters, "wear.height", sc_json_double(fc_params_get(q, "wear.height", 0.012)));
            sc_json_set(parameters, "wear.fieldFinish", sc_json_double(fc_params_get(q, "wear.fieldFinish", 0)));
            sc_json_set(parameters, "field.cx", sc_json_double(fc_params_get(q, "field.cx", 0)));
            sc_json_set(parameters, "field.cz", sc_json_double(fc_params_get(q, "field.cz", 0)));
            sc_json_set(wear, "parameters", parameters);
            sc_json_set(wear, "cell", sc_json_double(SC_WEAR_CELL));
            extras = sc_json_object();
            sc_json_set(extras, "wear", wear);
            fc_params_destroy(q);
        }
        if (assets[i].kind == DRAWN) {
            ok = bake_drawn_field(b, pkg, i, error, size);
            fc_mesh_clear(mesh);
            continue;
        }
        asset a = {assets[i].name, assets[i].frame, assets[i].about, mesh, colours, roles, assets[i].kind == BOARD ? &placement : NULL, extras};
        ok = bake_one(b, pkg, &a, error, size);
        sc_json_free(a.node_extras);
        fc_mesh_clear(mesh);
    }
    fc_mesh_destroy(mesh);
    ok = ok && bake_daylight(b, pkg, &p, error, size) && bake_supports(b, pkg, true, error, size) && bake_people(b, pkg, error, size);
    if (!ok) {
        sc_bake_free(b);
        return false;
    }

    finish_manifest(b, pkg, SC_GLB_PROFILE, BAKE_GENERATOR, true);
    return true;
}

// MARK: Primitive art (Field daylight and Shapes)

/// A batch of triangles as parts: welded where bit for bit equal, split past 65,535 vertices (bake_one's rules).
static int art_parts(const sc_art_batch *batch, sc_glb_part **owned) {
    uint32_t vc = batch->vertex_count, ic = batch->index_count;
    float *wp = malloc(sizeof(float) * 3 * vc), *wn = malloc(sizeof(float) * 3 * vc);
    uint32_t *wi = malloc(sizeof(uint32_t) * ic);
    uint32_t welded = sc_glb_weld(batch->positions, batch->normals, vc, batch->indices, ic, wp, wn, wi);
    if (welded <= SC_GLB_MAX_VERTICES_16) {
        *owned = malloc(sizeof(sc_glb_part));
        (*owned)[0] = (sc_glb_part){welded, ic, wp, wn, wi};
        return 1;
    }
    int count = sc_glb_split(wp, wn, welded, wi, ic, SC_GLB_MAX_VERTICES_16, owned);
    free(wp);
    free(wn);
    free(wi);
    return count;
}

typedef struct art_asset {
    const char *name, *frame, *about;
    const sc_art *art;
    const sc_roles *roles;
    const sc_glb_trs *placement;
    sc_json *node_extras;
} art_asset;

/// One file of art built from RealityKit's primitives and MeshBuilder's parts (stadium-glb-4).
static bool bake_art(sc_bake *b, const sc_package *pkg, art_asset *a, const char *construction, char *error, size_t size) {
    if (b->count >= (int)SC_COUNT(b->assets)) {
        return failf(error, size, "too many assets");
    }
    sc_glb *g = sc_glb_create(BAKE_GENERATOR_PRIMITIVES);
    // One material per paint, in the order the builder first uses them, and its triangles as one primitive (or several
    // past 16-bit indices).
    int n = 0, capacity = a->art->count + 4;
    sc_glb_primitive *prims = malloc(sizeof(sc_glb_primitive) * (size_t)capacity);
    sc_glb_part **owned = calloc((size_t)a->art->count + 1, sizeof(sc_glb_part *));
    int *owned_count = calloc((size_t)a->art->count + 1, sizeof(int));
    unsigned vertices = 0, triangles = 0;
    for (int i = 0; i < a->art->count; i++) {
        const sc_art_batch *batch = &a->art->batch[i];
        if (batch->vertex_count == 0 || batch->index_count < 3) {
            continue;
        }
        const sc_art_material *mat = &batch->material;
        sc_json *extras = sc_json_object();
        sc_json_set(extras, "paint", sc_json_string(mat->name));
        sc_json *rgb = sc_json_array();
        for (int k = 0; k < 3; k++) {
            sc_json_append(rgb, sc_json_double(mat->srgb[k]));
        }
        sc_json_set(extras, "srgb", rgb);
        sc_json_set(extras, "colour", sc_json_string(mat->from_package ? "package" : "app"));
        sc_json_set(extras, "finish", sc_json_string(mat->unlit ? "unlit" : mat->metallic ? "metal" : "simple"));
        sc_glb_material m = {mat->name, {linear(mat->srgb[0]), linear(mat->srgb[1]), linear(mat->srgb[2]), 1}, mat->metallic ? 1.0f : 0.0f,
                             mat->unlit ? 1.0f : mat->roughness, mat->unlit, false, false, extras};
        int material = sc_glb_add_material(g, &m);
        owned_count[i] = art_parts(batch, &owned[i]);
        for (int k = 0; k < owned_count[i]; k++) {
            const sc_glb_part *part = &owned[i][k];
            if (n == capacity) {
                capacity *= 2;
                prims = realloc(prims, sizeof(sc_glb_primitive) * (size_t)capacity);
            }
            prims[n++] = (sc_glb_primitive){.material = material, .vertex_count = part->vertex_count, .positions = part->positions,
                                            .normals = part->normals, .index_count = part->index_count, .indices = part->indices};
            vertices += part->vertex_count;
        }
        triangles += batch->index_count / 3;
    }
    char name[sizeof pkg->id + 64];
    snprintf(name, sizeof name, "%s.%s", pkg->id, a->name);
    int mesh = sc_glb_add_mesh(g, name, prims, n);
    for (int i = 0; i < a->art->count; i++) {
        sc_glb_parts_free(owned[i], owned_count[i]);
    }
    free(owned);
    free(owned_count);
    free(prims);
    int root = sc_glb_add_node(g, name, mesh, -1, a->placement);
    sc_json *node_extras = a->node_extras ? a->node_extras : sc_json_object();
    sc_json_set(node_extras, "frame", sc_json_string(a->frame));
    sc_json_set(node_extras, "about", sc_json_string(a->about));
    sc_glb_set_extras(g, root, node_extras);
    a->node_extras = NULL;
    sc_json *extras = sc_json_object();
    sc_json_set(extras, "profile", sc_json_string(SC_GLB_PROFILE_PRIMITIVES));
    sc_json_set(extras, "package", provenance(pkg));
    sc_json_set(extras, "construction", sc_json_string(construction));
    sc_json_set(extras, "asset", sc_json_string(a->name));
    sc_json *recipes = sc_json_array();
    for (int i = 0; a->roles && i < a->roles->count; i++) {
        const char *rid = NULL;
        sc_package_recipe(pkg, a->roles->role[i], &rid);
        const recipe *r = rid ? recipe_named(pkg, rid) : NULL;
        if (!r) {
            continue;
        }
        sc_json *e = sc_json_object();
        sc_json_set(e, "role", sc_json_string(a->roles->role[i]));
        sc_json_set(e, "id", sc_json_string(r->id));
        sc_json_set(e, "sha256", sc_json_string(r->sha256));
        sc_json_append(recipes, e);
    }
    sc_json_set(extras, "recipes", recipes);
    sc_glb_set_extras(g, -1, extras);
    sc_baked *out = &b->assets[b->count++];
    memset(out, 0, sizeof *out);
    snprintf(out->name, sizeof out->name, "%s", a->name);
    snprintf(out->file, sizeof out->file, "%s.glb", a->name);
    snprintf(out->frame, sizeof out->frame, "%s", a->frame);
    out->data = sc_glb_finish(g, &out->size);
    sc_sha256_hex(out->data, out->size, out->sha256);
    out->vertices = vertices;
    out->triangles = triangles;
    return true;
}

static bool bake_daylight(sc_bake *b, const sc_package *pkg, const sc_stadium_parameters *p, char *error, size_t size) {
    sc_glb_trs placement = sc_bake_board_placement(p);
    sc_art clouds = {0}, trim = {0}, terrace = {0}, grounds = {0}, outfield = {0};
    sc_roles sky_roles = {0}, trim_roles = {0}, terrace_roles = {0}, ground_roles = {0}, outfield_roles = {0};
    sc_field_clouds(pkg, &clouds, &sky_roles);
    sc_field_board_trim(pkg, &trim, &trim_roles);
    art_asset sky = {"clouds", "scene", "Cloud banks beyond the ridge, in scene coordinates.", &clouds, &sky_roles, NULL, NULL};
    art_asset header = {"board-trim", "board", "Folded home ribbons above the picture, on the housing's frame.", &trim, &trim_roles, &placement, NULL};
    sc_field_terrace(pkg, &terrace, &terrace_roles);
    sc_field_grounds(pkg, &grounds, &ground_roles);
    sc_field_outfield(pkg, &outfield, &outfield_roles);
    art_asset stands = {"terrace", "scene", "Seating tiers, awnings and clubhouse trim.", &terrace, &terrace_roles, NULL, NULL};
    art_asset field = {"grounds", "scene", "Cross-mown turf and raked clay under the wheel wear, with raised foul lines.", &grounds, &ground_roles, NULL, NULL};
    art_asset skyline = {"outfield", "scene", "Park trees, brick blocks and the distant skyline.", &outfield, &outfield_roles, NULL, NULL};
    const char *origin = "Field daylight (stadium/daylight.h)";
    bool ok = bake_art(b, pkg, &sky, origin, error, size) && bake_art(b, pkg, &header, origin, error, size) &&
              bake_art(b, pkg, &stands, origin, error, size) && bake_art(b, pkg, &field, origin, error, size) &&
              bake_art(b, pkg, &skyline, origin, error, size);
    sc_art_free(&outfield);
    sc_art_free(&grounds);
    sc_art_free(&terrace);
    sc_art_free(&clouds);
    sc_art_free(&trim);
    return ok;
}

typedef enum shapes_kind { S_VENUE, S_BOARD, S_CART, S_PROP, S_FACE, S_WEAR } shapes_kind;

/// Every Revision 1 asset, in bake order, with Field's names and frames where they do the same job.
static const struct {
    const char *name, *frame;
    shapes_kind kind;
    int part;
    const char *about;
} shapes_assets[] = {
    {"venue", "scene", S_VENUE, 0, "The static venue in scene coordinates: metres, y up, stadium x, z negated."},
    {"board", "board", S_BOARD, 0,
     "The board's housing and posts: x along the active width, y up, z toward the viewer, origin at the active plane's centre; the root node "
     "places it in the scene."},
    {"cart-body", "car", S_CART, SC_SHAPES_CART_BODY,
     "The cart's body with its cabin, glass, door, bumpers, pipes and ring: x right, y up, z aft, origin at the resting body point."},
    {"cart-wheel", "wheel", S_CART, SC_SHAPES_CART_WHEEL, "One road wheel with its hub and spoke: the axle along x, origin at the hub."},
    {"cart-turret", "turret", S_CART, SC_SHAPES_CART_TURRET, "The turret: origin at the turret centre, -z along its heading."},
    {"cart-barrel", "barrel", S_CART, SC_SHAPES_CART_BARREL, "The barrel, centred on its pitch pivot with the muzzle toward -z."},
    {"prop-hot-dog", "item", S_PROP, FC_PROP_HOT_DOG, "The hot dog: centred, x along the long axis, y up, z across (the delivery item frame)."},
    {"prop-bun", "item", S_PROP, FC_PROP_BUN, "The bun: centred, x along the long axis, y up, z across (the delivery item frame)."},
    {"prop-mustard", "item", S_PROP, FC_PROP_MUSTARD, "The mustard: centred, y up (the delivery item frame)."},
    {"prop-ball", "ball", S_PROP, FC_PROP_BALL, "The ball, centred."},
    {"prop-glove", "grip", S_PROP, FC_PROP_GLOVE,
     "The glove for a head height of one, centred on the fielding hand's grip (the leftGrip anchor) on the hand's own axes: placed there "
     "scaled by the athlete's head height (FieldCast.equipment). Field's glove instead hangs from the wrist."},
    {"prop-bat", "bat", S_PROP, FC_PROP_BAT,
     "The bat: its handle end at the origin, y toward the tip, 0.84 m long. FieldCast.equipment puts the handle end between the hands, the "
     "bat along (0.25, 0.9, 0.45) in the batter's frame."},
    {"prop-collectible-body", "collectible", S_PROP, FC_PROP_COLLECTIBLE_BODY, "The collectible's pedestal and body: the pedestal's underside at the "
                                                                              "origin, y up, facing -z."},
    {"prop-collectible-head", "collectible", S_PROP, FC_PROP_COLLECTIBLE_HEAD,
     "The collectible's neck, head and cap in the body's frame (the pedestal's underside at the origin, y up, facing -z); they turn on the "
     "collar, about (0, 0.15, 0)."},
    {"prop-collectible-head-lit", "collectible", S_PROP, SC_SHAPES_COLLECTIBLE_HEAD_LIT,
     "The same head with its illumination cue, the head in the lit colour, for while a request is live."},
    {"prop-collectible-face", "collectible", S_FACE, 0,
     "The collectible's face in the body's frame: the pupils, and the mouth for each signal (show the holder's), turning with the "
     "head about the pivot."},
    {"prop-phone", "phone", S_PROP, FC_PROP_PHONE, "The phone: centred, x across the screen, y along it, the screen facing +z."},
    {"wear", "scene", S_WEAR, 0,
     "The worn turf's look: its three materials on a reference patch of 24 by 8 cells about the origin (sc_wear_reference). The runtime "
     "builds the wear itself with sc_wear_quads, from the grid."},
};

/// Builds one Revision 1 asset's art; false for an unknown index.
static bool build_shapes_asset(const sc_package *pkg, int index, sc_art *art, sc_roles *roles) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    sc_kart_parameters kart;
    sc_stadium_kart(&p, &kart);
    switch (shapes_assets[index].kind) {
        case S_VENUE:
            sc_shapes_venue(pkg, &p, &kart, art, roles);
            return true;
        case S_BOARD:
            sc_shapes_board(pkg, &p, art, roles);
            return true;
        case S_CART:
            sc_shapes_cart(pkg, &p, shapes_assets[index].part, art, roles);
            return true;
        case S_PROP:
            sc_shapes_prop(pkg, shapes_assets[index].part, art, roles);
            return true;
        case S_FACE:
            return false;
        case S_WEAR: {
            static const double worn_default[3] = {0.45, 0.4, 0.22};
            double worn[3];
            bool own = sc_recipe_colour(pkg, "effect.wear", "worn", worn_default, worn, roles);
            sc_wear_level patch[192];
            int n = sc_wear_reference(patch, 192);
            sc_wear_quads(patch, n, worn, own, art);
            return true;
        }
    }
    return false;
}

bool sc_bake_shapes_art(const sc_package *pkg, const char *name, sc_art *art, sc_roles *roles) {
    for (int i = 0; i < (int)SC_COUNT(shapes_assets); i++) {
        if (strcmp(shapes_assets[i].name, name) == 0) {
            sc_roles unused = {0};
            return build_shapes_asset(pkg, i, art, roles ? roles : &unused);
        }
    }
    return false;
}

/// The Revision 1 collectible's face as the scene draws it with its people: SimpleMaterial's paints, near only.
static bool bake_shapes_face(sc_bake *b, const sc_package *pkg, int index, char *error, size_t size) {
    drawn_file *f = calloc(1, sizeof *f);
    f->name = shapes_assets[index].name, f->frame = shapes_assets[index].frame, f->about = shapes_assets[index].about, f->roughness = 0;
    f->construction = "StadiumKit's Revision 1 collectible (CollectibleArt.model), ported to C (stadium/collectible.h)";
    f->turns = true;
    sc_collectible_pivot(false, f->pivot);
    face_meshes(f, false, sc_recipe_rounded(pkg, "prop.collectible", NULL));
    face_paints(f);
    static const char *const roles[] = {"prop.collectible", NULL};
    f->roles = roles;
    bool ok = bake_drawn(b, pkg, f, error, size);
    free(f);
    return ok;
}

static const struct {
    const char *frame, *about;
} chair_about[SC_CHAIR_PARTS] = {
    {"unit", "The chair's cushion: one unit box (a unit sphere where the seat support is rounded) about the origin, half extents of one, in "
             "the seat support's cushion colour. sc_chair_place scales it into the pan and the back, in the occupant's figure frame."},
    {"unit", "The chair's frame: one unit box (a unit sphere where the seat support is rounded) about the origin, half extents of one, in the "
             "seat support's frame colour. sc_chair_place scales it into the two sides (the pedestal and the foot), in the occupant's figure "
             "frame."},
};

/// The chair's two unit shapes in the seat support's style and colours (SupportArt.chair, every part a scaled block).
static bool bake_chairs(sc_bake *b, const sc_package *pkg, char *error, size_t size) {
    const char *style = string_at(sc_package_recipe(pkg, "support.seat", NULL), "style");
    bool rounded = !style || strcmp(style, "rounded") == 0;
    for (int part = 0; part < SC_CHAIR_PARTS; part++) {
        fc_part unit;
        memset(&unit, 0, sizeof unit);
        snprintf(unit.name, sizeof unit.name, "%s", part == SC_CHAIR_CUSHION ? "cushion" : "frame");
        unit.shape = rounded ? 0 : 1;
        unit.slot = part == SC_CHAIR_CUSHION ? SC_SUPPORT_CUSHION : SC_SUPPORT_FRAME;
        unit.ax[0] = unit.ay[1] = unit.az[2] = 1;
        unit.radii[0] = unit.radii[1] = unit.radii[2] = 1;
        support_file f = {"support.seat", sc_chair_part_names[part], chair_about[part].frame, chair_about[part].about, &unit, 1, false, 0.0f, -1};
        if (!bake_support_file(b, pkg, &f, error, size)) {
            return false;
        }
    }
    return true;
}

bool sc_bake_shapes(const sc_package *pkg, sc_bake *b, char *error, size_t size) {
    memset(b, 0, sizeof *b);
    if (constructed(pkg, "venue.shell") || constructed(pkg, "ride.vehicle") || constructed(pkg, "prop.hotDog")) {
        return failf(error, size, "package %s builds its art with FieldConstruction; bake it with sc_bake_field", pkg->id);
    }
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    bool ok = true;
    for (int i = 0; ok && i < (int)SC_COUNT(shapes_assets); i++) {
        if (shapes_assets[i].kind == S_FACE) {
            ok = bake_shapes_face(b, pkg, i, error, size);
            continue;
        }
        sc_art art = {0};
        sc_roles roles = {0};
        build_shapes_asset(pkg, i, &art, &roles);
        sc_glb_trs placement = sc_bake_board_placement(&p);
        sc_json *extras = NULL;
        if (shapes_assets[i].kind == S_WEAR) {
            extras = sc_json_object();
            sc_json *wear = sc_json_object();
            sc_json_set(wear, "cell", sc_json_double(SC_WEAR_CELL));
            sc_json_set(extras, "wear", wear);
        }
        art_asset a = {shapes_assets[i].name, shapes_assets[i].frame, shapes_assets[i].about, &art, &roles,
                       shapes_assets[i].kind == S_BOARD ? &placement : NULL, extras};
        ok = bake_art(b, pkg, &a, "StadiumKit's Revision 1 construction, ported to C (stadium/shapes.h)", error, size);
        sc_json_free(a.node_extras);
        sc_art_free(&art);
    }
    ok = ok && bake_chairs(b, pkg, error, size) && bake_supports(b, pkg, false, error, size) && bake_people(b, pkg, error, size);
    if (!ok) {
        sc_bake_free(b);
        return false;
    }
    finish_manifest(b, pkg, SC_GLB_PROFILE_PRIMITIVES, BAKE_GENERATOR_PRIMITIVES, false);
    return true;
}

bool sc_bake_package(const sc_package *pkg, sc_bake *b, char *error, size_t size) {
    return constructed(pkg, "venue.shell") ? sc_bake_field(pkg, b, error, size) : sc_bake_shapes(pkg, b, error, size);
}

void sc_bake_free(sc_bake *b) {
    for (int i = 0; i < b->count; i++) {
        free(b->assets[i].data);
    }
    free(b->manifest);
    memset(b, 0, sizeof *b);
}

static bool write_file(const char *path, const void *data, size_t size, char *error, size_t error_size) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        return failf(error, error_size, "cannot write %s: %s", path, strerror(errno));
    }
    bool ok = fwrite(data, 1, size, f) == size;
    ok = fclose(f) == 0 && ok;
    return ok ? true : failf(error, error_size, "cannot write %s", path);
}

bool sc_bake_write(const sc_bake *b, const char *dir, char *error, size_t size) {
    char path[1024];
    for (int i = 0; i < b->count; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, b->assets[i].file);
        if (!write_file(path, b->assets[i].data, b->assets[i].size, error, size)) {
            return false;
        }
    }
    snprintf(path, sizeof path, "%s/assets.json", dir);
    return write_file(path, b->manifest, strlen(b->manifest), error, size);
}

// MARK: Comparing bakes

/// The same JSON value: types, text, integers and every float's bits (as the writer printed them).
static bool same_json(const sc_json *a, const sc_json *b) {
    if (a->type != b->type) {
        return false;
    }
    switch (a->type) {
        case SC_JSON_NUMBER:
            return a->is_integer == b->is_integer && (a->is_integer ? a->integer == b->integer : a->number == b->number);
        case SC_JSON_STRING:
            return strcmp(a->string, b->string) == 0;
        case SC_JSON_BOOL:
            return a->boolean == b->boolean;
        case SC_JSON_ARRAY:
        case SC_JSON_OBJECT:
            if (a->count != b->count) {
                return false;
            }
            for (int i = 0; i < a->count; i++) {
                const sc_json *other = a->type == SC_JSON_OBJECT ? sc_json_get(b, a->keys[i]) : b->items[i];
                if (!other || !same_json(a->items[i], other)) {
                    return false;
                }
            }
            return true;
        default:
            return true;
    }
}

static bool close_float(double a, double b, float tolerance) { return fabs(a - b) <= tolerance * (1 + fabs(a)); }

/// Floats within tolerance, everything else the same; the keys in skip (NULL-terminated) are left out of objects at
/// the top level only.
static bool close_json(const sc_json *a, const sc_json *b, float tolerance, const char *const *skip) {
    if (a->type != b->type) {
        return false;
    }
    switch (a->type) {
        case SC_JSON_NUMBER:
            if (!a->is_integer && !b->is_integer) {
                return close_float(a->number, b->number, tolerance);
            }
            return a->is_integer == b->is_integer && a->integer == b->integer;
        case SC_JSON_ARRAY:
        case SC_JSON_OBJECT: {
            int counted = 0;
            for (int i = 0; i < a->count; i++) {
                bool skipped = false;
                for (int k = 0; a->type == SC_JSON_OBJECT && skip && skip[k]; k++) {
                    skipped = skipped || strcmp(a->keys[i], skip[k]) == 0;
                }
                if (skipped) {
                    continue;
                }
                counted++;
                const sc_json *other = a->type == SC_JSON_OBJECT ? sc_json_get(b, a->keys[i]) : b->items[i];
                if (!other || !close_json(a->items[i], other, tolerance, NULL)) {
                    return false;
                }
            }
            int skipped_in_b = 0;
            for (int k = 0; a->type == SC_JSON_OBJECT && skip && skip[k]; k++) {
                skipped_in_b += sc_json_get(b, skip[k]) != NULL;
            }
            return b->count - skipped_in_b == counted;
        }
        default:
            return same_json(a, b);
    }
}

/// A material's triangles in one file: the corners of its consecutive primitives in order (a slot split for 16-bit
/// indices is one run).
typedef struct run {
    int64_t material;
    uint32_t corners;
    float *positions, *normals;
    /// Skinned primitives: four joint indices and four weights per corner; NULL otherwise.
    uint8_t *joints, *weights;
} run;

static void free_runs(run *runs, int count) {
    for (int i = 0; runs && i < count; i++) {
        free(runs[i].positions);
        free(runs[i].normals);
        free(runs[i].joints);
        free(runs[i].weights);
    }
    free(runs);
}

/// Every primitive of one mesh, expanded corner by corner and merged into runs by material; -1 when a primitive lacks
/// an attribute, has joints without weights, or an index is out of range.
static int expand_runs(const sc_glb_file *f, int mesh, run **out) {
    *out = NULL;
    const sc_json *meshes = sc_json_get(f->json, "meshes");
    const sc_json *prims = meshes && mesh < meshes->count ? sc_json_get(meshes->items[mesh], "primitives") : NULL;
    int count = 0;
    run *runs = calloc(prims && prims->count > 0 ? (size_t)prims->count : 1, sizeof(run));
    for (int k = 0; prims && k < prims->count; k++) {
        const sc_json *attributes = sc_json_get(prims->items[k], "attributes"), *material = sc_json_get(prims->items[k], "material");
        const sc_json *ip = attributes ? sc_json_get(attributes, "POSITION") : NULL, *in = attributes ? sc_json_get(attributes, "NORMAL") : NULL;
        const sc_json *ij = attributes ? sc_json_get(attributes, "JOINTS_0") : NULL, *iw = attributes ? sc_json_get(attributes, "WEIGHTS_0") : NULL;
        const sc_json *ii = sc_json_get(prims->items[k], "indices");
        uint32_t np = 0, nn = 0, ni = 0, nj = 0, nw = 0;
        float *pos = ip ? sc_glb_floats(f, (int)ip->integer, &np) : NULL, *nor = in ? sc_glb_floats(f, (int)in->integer, &nn) : NULL;
        uint8_t *jb = ij ? sc_glb_bytes4(f, (int)ij->integer, &nj) : NULL, *wb = iw ? sc_glb_bytes4(f, (int)iw->integer, &nw) : NULL;
        uint32_t *idx = ii ? sc_glb_indices(f, (int)ii->integer, &ni) : NULL;
        bool skinned = ij != NULL;
        bool ok = material && pos && nor && idx && np == nn && (ij == NULL) == (iw == NULL) && (!skinned || (jb && wb && nj == np && nw == np));
        for (uint32_t i = 0; ok && i < ni; i++) {
            ok = idx[i] < np;
        }
        if (ok && (count == 0 || runs[count - 1].material != material->integer || (runs[count - 1].joints != NULL) != skinned)) {
            runs[count++] = (run){material->integer, 0, NULL, NULL, NULL, NULL};
        }
        run *r = ok ? &runs[count - 1] : NULL;
        if (r) {
            r->positions = realloc(r->positions, sizeof(float) * 3 * (r->corners + ni + 1));
            r->normals = realloc(r->normals, sizeof(float) * 3 * (r->corners + ni + 1));
            if (skinned) {
                r->joints = realloc(r->joints, 4 * (size_t)(r->corners + ni + 1));
                r->weights = realloc(r->weights, 4 * (size_t)(r->corners + ni + 1));
            }
            for (uint32_t i = 0; i < ni; i++, r->corners++) {
                memcpy(r->positions + 3 * r->corners, pos + 3 * idx[i], 12);
                memcpy(r->normals + 3 * r->corners, nor + 3 * idx[i], 12);
                if (skinned) {
                    memcpy(r->joints + 4 * r->corners, jb + 4 * idx[i], 4);
                    memcpy(r->weights + 4 * r->corners, wb + 4 * idx[i], 4);
                }
            }
        }
        free(pos);
        free(nor);
        free(jb);
        free(wb);
        free(idx);
        if (!ok) {
            free_runs(runs, count);
            return -1;
        }
    }
    *out = runs;
    return count;
}

/// Two runs' corners: each position within tolerance times (1 + extent) of the committed one, each normal turned so
/// little that its cosine to the committed one drops by at most tolerance. (Rounding moves a corner by a fraction of
/// the coordinates it was computed from, and turns the normals of the smallest triangles, such as fine lettering's,
/// far more than it moves their corners.)
static bool close_run(const run *a, const run *b, double extent, float tolerance) {
    // Joints and weights are counts and shares, so they must match exactly.
    bool ok = a->material == b->material && a->corners == b->corners && (a->joints == NULL) == (b->joints == NULL) &&
              (!a->joints || (memcmp(a->joints, b->joints, 4 * (size_t)a->corners) == 0 && memcmp(a->weights, b->weights, 4 * (size_t)a->corners) == 0));
    for (uint32_t i = 0; ok && i < a->corners; i++) {
        const float *u = a->positions + 3 * i, *v = b->positions + 3 * i;
        for (int c = 0; ok && c < 3; c++) {
            ok = fabs((double)u[c] - v[c]) <= tolerance * (1 + extent);
        }
        u = a->normals + 3 * i, v = b->normals + 3 * i;
        ok = ok && 1 - ((double)u[0] * v[0] + (double)u[1] * v[1] + (double)u[2] * v[2]) <= tolerance;
    }
    return ok;
}

/// The largest coordinate's size over every position accessor's bounds.
static double extent_of(const sc_glb_file *f) {
    double extent = 0;
    const sc_json *meshes = sc_json_get(f->json, "meshes"), *accessors = sc_json_get(f->json, "accessors");
    for (int m = 0; meshes && accessors && m < meshes->count; m++) {
        const sc_json *prims = sc_json_get(meshes->items[m], "primitives");
        for (int k = 0; prims && k < prims->count; k++) {
            const sc_json *position = sc_json_get(sc_json_get(prims->items[k], "attributes"), "POSITION");
            if (!position || position->integer < 0 || position->integer >= accessors->count) {
                continue;
            }
            const sc_json *a = accessors->items[position->integer];
            for (int b = 0; b < 2; b++) {
                const sc_json *bound = sc_json_get(a, b == 0 ? "min" : "max");
                for (int c = 0; bound && bound->type == SC_JSON_ARRAY && c < bound->count; c++) {
                    extent = fmax(extent, fabs(bound->items[c]->number));
                }
            }
        }
    }
    return extent;
}

/// Every skin's inverse bind matrices within tolerance, their translations scaled by (1 + extent).
static bool close_skins(const sc_glb_file *fa, const sc_glb_file *fb, double extent, float tolerance) {
    const sc_json *sa = sc_json_get(fa->json, "skins"), *sb = sc_json_get(fb->json, "skins");
    if ((sa == NULL) != (sb == NULL) || (sa && sa->count != sb->count)) {
        return false;
    }
    bool ok = true;
    for (int i = 0; ok && sa && i < sa->count; i++) {
        const sc_json *ia = sc_json_get(sa->items[i], "inverseBindMatrices"), *ib = sc_json_get(sb->items[i], "inverseBindMatrices");
        uint32_t ca = 0, cb = 0;
        float *ma = ia ? sc_glb_matrices(fa, (int)ia->integer, &ca) : NULL, *mb = ib ? sc_glb_matrices(fb, (int)ib->integer, &cb) : NULL;
        ok = ma && mb && ca == cb;
        for (uint32_t k = 0; ok && k < 16 * ca; k++) {
            double scale = k % 16 >= 12 ? 1 + extent : 1;
            ok = fabs((double)ma[k] - mb[k]) <= tolerance * scale;
        }
        free(ma);
        free(mb);
    }
    return ok;
}

/// Two bakes of one asset agree within tolerance: the same materials, nodes, skins and extras (floats within
/// tolerance), the same meshes by name, and, mesh by mesh and material by material, the same triangles corner by
/// corner, with the same joints and weights. The buffers' layout may differ: welding joins corners whose bits are
/// equal, so rounding that differs joins more or fewer of them, and a slot near 65,535 vertices may split differently.
static bool close_glb(const unsigned char *a, size_t na, const unsigned char *b, size_t nb, float tolerance) {
    sc_glb_file fa, fb;
    char e[128];
    if (!sc_glb_read(a, na, &fa, e, sizeof e)) {
        return false;
    }
    if (!sc_glb_read(b, nb, &fb, e, sizeof e)) {
        sc_glb_file_free(&fa);
        return false;
    }
    static const char *const layout[] = {"accessors", "bufferViews", "buffers", "meshes", NULL};
    bool ok = close_json(fa.json, fb.json, tolerance, layout);
    const sc_json *ma = sc_json_get(fa.json, "meshes"), *mb = sc_json_get(fb.json, "meshes");
    ok = ok && (ma == NULL) == (mb == NULL) && (!ma || ma->count == mb->count);
    double extent = extent_of(&fb);
    for (int m = 0; ok && ma && m < ma->count; m++) {
        const sc_json *name_a = sc_json_get(ma->items[m], "name"), *name_b = sc_json_get(mb->items[m], "name");
        ok = (name_a == NULL) == (name_b == NULL) && (!name_a || same_json(name_a, name_b));
        run *ra = NULL, *rb = NULL;
        int ca = ok ? expand_runs(&fa, m, &ra) : -1, cb = ok ? expand_runs(&fb, m, &rb) : -1;
        ok = ok && ca >= 0 && ca == cb;
        for (int i = 0; ok && i < ca; i++) {
            ok = close_run(&ra[i], &rb[i], extent, tolerance);
        }
        free_runs(ra, ca);
        free_runs(rb, cb);
    }
    ok = ok && close_skins(&fa, &fb, extent, tolerance);
    sc_glb_file_free(&fa);
    sc_glb_file_free(&fb);
    return ok;
}

/// The committed manifest names the same package, library and assets as the fresh one. Each asset's file, frame and
/// triangle count must match; its bytes, digest and vertex count must match too unless the file itself was close.
static bool close_manifest(const char *fresh, const unsigned char *committed, size_t n, const sc_bake *b, const char *const *verdicts) {
    char e[128];
    sc_json *a = sc_json_parse(fresh, strlen(fresh), e, sizeof e), *c = sc_json_parse((const char *)committed, n, e, sizeof e);
    static const char *const listed[] = {"assets", NULL};
    bool ok = a && c && close_json(a, c, 0, listed);
    const sc_json *la = a ? sc_json_get(a, "assets") : NULL, *lc = c ? sc_json_get(c, "assets") : NULL;
    ok = ok && la && lc && la->count == lc->count;
    for (int i = 0; ok && i < b->count; i++) {
        const sc_json *ea = sc_json_get(la, b->assets[i].name), *ec = sc_json_get(lc, b->assets[i].name);
        bool close = strcmp(verdicts[i], "close") == 0;
        static const char *const exact[] = {"file", "frame", "triangles"}, *const pinned[] = {"bytes", "sha256", "vertices"};
        ok = ea && ec && ec->count == ea->count;
        for (int k = 0; ok && k < 3; k++) {
            const sc_json *x = sc_json_get(ea, exact[k]), *y = sc_json_get(ec, exact[k]);
            ok = x && y && same_json(x, y);
        }
        for (int k = 0; ok && k < 3; k++) {
            const sc_json *x = sc_json_get(ea, pinned[k]), *y = sc_json_get(ec, pinned[k]);
            ok = x && y && (close ? x->type == y->type : same_json(x, y));
        }
    }
    sc_json_free(a);
    sc_json_free(c);
    return ok;
}

void sc_bake_compare(const sc_bake *b, const char *dir, float tolerance, sc_bake_check *out) {
    memset(out, 0, sizeof *out);
    size_t at = 0;
    char path[1024];
    const char *verdicts[SC_COUNT(b->assets)];
    for (int i = 0; i <= b->count; i++) {
        const char *file = i < b->count ? b->assets[i].file : "assets.json";
        const unsigned char *data = i < b->count ? b->assets[i].data : (const unsigned char *)b->manifest;
        size_t size = i < b->count ? b->assets[i].size : strlen(b->manifest);
        snprintf(path, sizeof path, "%s/%s", dir, file);
        size_t n;
        unsigned char *committed = read_all(path, &n);
        const char *verdict;
        if (!committed) {
            out->missing++;
            verdict = "missing";
        } else if (n == size && memcmp(committed, data, n) == 0) {
            out->same++;
            verdict = "same";
        } else if (i < b->count ? close_glb(data, size, committed, n, tolerance) : close_manifest(b->manifest, committed, n, b, verdicts)) {
            out->close++;
            verdict = "close";
        } else {
            out->different++;
            verdict = "different";
        }
        if (i < b->count) {
            verdicts[i] = verdict;
        }
        free(committed);
        int w = snprintf(out->report + at, sizeof out->report - at, "%-9s %s\n", verdict, file);
        at += w > 0 && (size_t)w < sizeof out->report - at ? (size_t)w : 0;
    }
#if !defined(_WIN32)
    // A .glb the bake no longer makes is stale: it would ship art no recipe describes.
    DIR *d = opendir(dir);
    for (struct dirent *entry; d && (entry = readdir(d));) {
        size_t len = strlen(entry->d_name);
        if (len < 4 || strcmp(entry->d_name + len - 4, ".glb") != 0) {
            continue;
        }
        bool baked = false;
        for (int i = 0; i < b->count && !baked; i++) {
            baked = strcmp(b->assets[i].file, entry->d_name) == 0;
        }
        if (!baked) {
            out->extra++;
            int w = snprintf(out->report + at, sizeof out->report - at, "%-9s %s\n", "extra", entry->d_name);
            at += w > 0 && (size_t)w < sizeof out->report - at ? (size_t)w : 0;
        }
    }
    if (d) {
        closedir(d);
    }
#endif
}
