// The Shapes skin's art (see stadium/shapes.h): StadiumKit's Revision 1 construction, ported from the Swift.

#include "stadium/shapes.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/people.h"

/// Double.pi.
#define PI 3.141592653589793

// MARK: Recipes

void sc_roles_use(sc_roles *r, const char *role) {
    if (!r) {
        return;
    }
    for (int i = 0; i < r->count; i++) {
        if (strcmp(r->role[i], role) == 0) {
            return;
        }
    }
    if (r->count < (int)(sizeof r->role / sizeof r->role[0])) {
        r->role[r->count++] = role;
    }
}

static const sc_json *recipe_parameters(const sc_package *pkg, const char *role) {
    const sc_json *recipe = sc_package_recipe(pkg, role, NULL);
    return recipe ? sc_json_get(recipe, "parameters") : NULL;
}

bool sc_recipe_colour(const sc_package *pkg, const char *role, const char *key, const double fallback[3], double out[3], sc_roles *roles) {
    memcpy(out, fallback, sizeof(double) * 3);
    const sc_json *recipe = sc_package_recipe(pkg, role, NULL);
    if (!recipe) {
        return false;
    }
    sc_roles_use(roles, role);
    const sc_json *v = sc_json_get(sc_json_get(sc_json_get(recipe, "parameters"), "colors"), key);
    if (!v || v->type != SC_JSON_ARRAY || v->count != 3) {
        return false;
    }
    double c[3];
    for (int i = 0; i < 3; i++) {
        const sc_json *x = v->items[i];
        if (x->type != SC_JSON_NUMBER || !isfinite(x->number) || x->number < 0 || x->number > 1) {
            return false;
        }
        c[i] = x->number;
    }
    memcpy(out, c, sizeof c);
    return true;
}

const char *sc_recipe_string(const sc_package *pkg, const char *role, const char *key, const char *fallback, sc_roles *roles) {
    const sc_json *parameters = recipe_parameters(pkg, role);
    if (!parameters) {
        return fallback;
    }
    sc_roles_use(roles, role);
    const sc_json *v = sc_json_get(parameters, key);
    return v && v->type == SC_JSON_STRING ? v->string : fallback;
}

bool sc_recipe_rounded(const sc_package *pkg, const char *role, sc_roles *roles) {
    const sc_json *recipe = sc_package_recipe(pkg, role, NULL);
    if (!recipe) {
        return true;
    }
    sc_roles_use(roles, role);
    const sc_json *style = sc_json_get(recipe, "style");
    return !(style && style->type == SC_JSON_STRING && strcmp(style->string, "stacked") == 0);
}

/// A SimpleMaterial for a recipe's colour, named "<role>.<key>".
static int recipe_material(sc_art *a, const sc_package *pkg, const char *role, const char *key, const double fallback[3], bool metallic,
                           sc_roles *roles) {
    double c[3];
    bool own = sc_recipe_colour(pkg, role, key, fallback, c, roles);
    char name[64];
    snprintf(name, sizeof name, "%s.%s", role, key);
    return sc_art_simple(a, name, c, metallic, own);
}

/// Paint.lit(k): each channel times k, at most 1.
static void lit(const double in[3], double k, double out[3]) {
    for (int i = 0; i < 3; i++) {
        out[i] = fmin(1, in[i] * k);
    }
}

const double sc_uikit_dark_gray[3] = {1.0 / 3, 1.0 / 3, 1.0 / 3}, sc_uikit_light_gray[3] = {2.0 / 3, 2.0 / 3, 2.0 / 3}, sc_uikit_white[3] = {1, 1, 1};
const double sc_uikit_system_teal[3] = {48.0 / 255, 176.0 / 255, 199.0 / 255}, sc_uikit_system_yellow[3] = {1, 204.0 / 255, 0};

// MARK: Placement helpers

/// SceneMapping.scene(x:y:z:): stadium x, y and z negated.
static sc_affine at_scene(double x, double y, double z) { return sc_affine_translation(x, y, -z); }

/// SceneMapping.orientation(headingTurns:): a turn of -h turns about +y.
static sc_affine heading(double turns) { return sc_affine_turn_y(-turns * 2 * PI); }

static sc_affine placed(sc_affine position, sc_affine turn) { return sc_affine_compose(&position, &turn); }

/// VenueEntities.lay: a unit-deep box between two stadium points at a height, along the line, stretched to its length
/// and `extra`. Returns false where the points meet (the app hides the box).
static bool lay(sc_art *a, int material, double ax, double az, double bx, double bz, double y, double width, double height, double extra) {
    double pa[3] = {ax, y, -az}, pb[3] = {bx, y, -bz};
    double d[3] = {pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]};
    double length = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(length > 0.001)) {
        return false;
    }
    // simd_quatf(from: +z, to: d): the turn about +y that takes +z onto the horizontal direction.
    sc_affine turn = sc_affine_identity();
    double s = d[0] / length, c = d[2] / length;
    turn.m[0][0] = c, turn.m[0][2] = s, turn.m[2][0] = -s, turn.m[2][2] = c;
    sc_affine position = sc_affine_translation((pa[0] + pb[0]) / 2, (pa[1] + pb[1]) / 2, (pa[2] + pb[2]) / 2);
    sc_affine stretch = sc_affine_scale(1, 1, length + extra);
    sc_affine at = sc_affine_compose(&position, &turn);
    at = sc_affine_compose(&at, &stretch);
    sc_art_box(a, material, &at, width, height, 1);
    return true;
}

// MARK: Venue

static const double look_tiers[3][3] = {{0.15, 0.35, 0.55}, {0.2, 0.42, 0.62}, {0.25, 0.5, 0.7}};
static const double look_garden_seat[3] = {0.95, 0.55, 0.1}, look_wall[3] = {0.35, 0.35, 0.35};

/// RideRig.wallBehind, wallThickness and wallHeight.
#define WALL_BEHIND 2.6
#define WALL_THICKNESS 0.6
#define WALL_HEIGHT 12.0

/// VenueEntities.route: the accepted road as wear-eligible turf, its rail edges and a panel join at every vertex.
static void route(sc_art *a, const sc_kart_parameters *kart, int turf, int edge, int joint) {
    double half = sc_fixed_to_double(kart->road_half);
    int n = kart->track_count;
    for (int i = 0; i < n; i++) {
        double ax = sc_fixed_to_double(kart->track_points[i].x), az = sc_fixed_to_double(kart->track_points[i].z);
        double bx = sc_fixed_to_double(kart->track_points[(i + 1) % n].x), bz = sc_fixed_to_double(kart->track_points[(i + 1) % n].z);
        lay(a, turf, ax, az, bx, bz, 0, half * 2, 0.03, 0.4);
        double ex = bx - ax, ez = bz - az, l = sqrt(ex * ex + ez * ez);
        double nx = ez / l, nz = -ex / l;
        for (int k = 0; k < 2; k++) {
            double side = k == 0 ? -1 : 1;
            lay(a, edge, ax + nx * side * half, az + nz * side * half, bx + nx * side * half, bz + nz * side * half, 0.005, 0.12, 0.035, 0.4);
        }
        lay(a, joint, ax - nx * half * 0.96, az - nz * half * 0.96, ax + nx * half * 0.96, az + nz * half * 0.96, 0.001, 0.05, 0.032, 0);
    }
}

/// RideRig.gardenTrees and StadiumEntities.tree: a trunk and four crown balls behind the garden section's seats.
static void trees(sc_art *a, const sc_stadium_parameters *p) {
    const sc_stands *st = &p->stands;
    const sc_garden_parameters *section = &p->ride.garden;
    if (st->row_count < 1 || section->seats <= 0) {
        return;
    }
    static const double bark[3] = {0.36, 0.24, 0.14}, leaves[3][3] = {{0.13, 0.4, 0.17}, {0.18, 0.5, 0.22}, {0.24, 0.58, 0.27}};
    static const float radii[7] = {2.9f, 3.3f, 2.7f, 3.5f, 3.0f, 3.2f, 2.8f}, lifts[7] = {0.4f, 1.0f, 0.6f, 1.3f, 0.7f, 1.1f, 0.5f};
    int trunk = sc_art_simple(a, "tree.bark", bark, false, false);
    double cx = sc_fixed_to_double(st->centre.x), cz = sc_fixed_to_double(st->centre.z);
    double wall = sc_fixed_to_double(st->rows[st->row_count - 1].radius) + WALL_BEHIND + WALL_THICKNESS / 2;
    double first = section->first_seat, last = section->first_seat + section->seats - 1;
    for (int i = 0; i < 7; i++) {
        double seat = first + (last - first) * i / 6.0;
        double turn = sc_fixed_to_double(st->start) - seat / st->seats;
        double angle = turn * 2 * PI;
        double r = wall + 2.5 + (i % 2 == 0 ? 0 : 1.0);
        float foot[3] = {(float)(cx + r * sin(angle)), 0, -(float)(cz + r * cos(angle))};
        float along[3] = {(float)cos(angle), 0, (float)sin(angle)};
        float big = radii[i];
        float middle[3] = {foot[0], foot[1] + (float)WALL_HEIGHT + lifts[i] + big, foot[2]};
        float height = middle[1] - foot[1];
        char name[32];
        snprintf(name, sizeof name, "tree.leaves.%d", i % 3);
        int green = sc_art_simple(a, name, leaves[i % 3], false, false);
        sc_affine stem = sc_affine_translation(foot[0], foot[1] + height / 2, foot[2]);
        sc_art_cylinder(a, trunk, &stem, height, 0.35);
        float crown[4][4] = {{middle[0], middle[1], middle[2], big},
                             {middle[0] + along[0] * (0.62f * big), middle[1] - 0.15f * big, middle[2] + along[2] * (0.62f * big), 0.68f * big},
                             {middle[0] - along[0] * (0.62f * big), middle[1] - 0.15f * big, middle[2] - along[2] * (0.62f * big), 0.68f * big},
                             {middle[0], middle[1] + 0.72f * big, middle[2], 0.55f * big}};
        for (int k = 0; k < 4; k++) {
            sc_affine ball = sc_affine_translation(crown[k][0], crown[k][1], crown[k][2]);
            sc_art_sphere(a, green, &ball, crown[k][3]);
        }
    }
}

/// VenueEntities.seating: a platform under every seat of every row in its tier's colour (the garden's seats in the
/// garden's), the wall behind the back row, and the garden's trees.
static void seating(sc_art *a, const sc_package *pkg, const sc_stadium_parameters *p, sc_roles *roles) {
    const sc_stands *st = &p->stands;
    sc_ground centre = sc_field_centre();
    double cx = sc_fixed_to_double(centre.x), cz = sc_fixed_to_double(centre.z);
    static const char *const tier_keys[3] = {"front", "middle", "back"};
    int tiers[3];
    for (int i = 0; i < 3; i++) {
        tiers[i] = recipe_material(a, pkg, "venue.tier", tier_keys[i], look_tiers[i], false, roles);
    }
    int garden_seat = recipe_material(a, pkg, "venue.garden", "seat", look_garden_seat, false, roles);
    for (int r = 0; r < st->row_count; r++) {
        double radius = sc_fixed_to_double(st->rows[r].radius), base = sc_fixed_to_double(st->rows[r].base);
        float length = (float)(2 * PI * radius / st->seats) + 0.15f;
        for (int k = 0; k < st->seats; k++) {
            double bearing = sc_fixed_to_double(sc_stands_bearing(st, k)), angle = bearing * 2 * PI;
            bool garden = sc_garden_contains(&p->ride.garden, k, st->seats);
            sc_affine at = placed(at_scene(cx + radius * sin(angle), base / 2, cz + radius * cos(angle)), heading(bearing));
            sc_art_box(a, garden ? garden_seat : tiers[r % 3], &at, length, (float)fmax(0.05, base), 4.0);
        }
    }
    int wall = recipe_material(a, pkg, "venue.shell", "wall", look_wall, false, roles);
    if (st->row_count > 0) {
        double radius = sc_fixed_to_double(st->rows[st->row_count - 1].radius) + WALL_BEHIND;
        float length = (float)(2 * PI * radius / st->seats) + 0.2f;
        for (int k = 0; k < st->seats; k++) {
            double bearing = sc_fixed_to_double(sc_stands_bearing(st, k)), angle = bearing * 2 * PI;
            sc_affine at = placed(at_scene(cx + radius * sin(angle), WALL_HEIGHT / 2, cz + radius * cos(angle)), heading(bearing));
            sc_art_box(a, wall, &at, length, (float)WALL_HEIGHT, (float)WALL_THICKNESS);
        }
    }
    trees(a, p);
}

/// Cameras.jumbotronHeading: SceneMapping.heading toward the field's centre line from the board.
static double board_heading(const sc_stadium_parameters *p) {
    double dx = -sc_fixed_to_double(p->jumbotron.x), dz = sc_fixed_to_double(sc_field_centre().z) - sc_fixed_to_double(p->jumbotron.z);
    double h = atan2(dx, dz) / (2 * PI);
    return h < 0 ? h + 1 : h;
}

/// VenueEntities.identity: the venue's name and both sides' over the seats opposite the board, facing the field.
static void identity(sc_art *a, const sc_package *pkg, const sc_stadium_parameters *p, sc_roles *roles) {
    static const double banner_default[3] = {0.16, 0.2, 0.36}, lettering_default[3] = {0.95, 0.92, 0.84};
    const char *name = sc_recipe_string(pkg, "venue.identity", "text", "", roles);
    const char *home = sc_recipe_string(pkg, "team.home", "name", "", roles);
    const char *visitor = sc_recipe_string(pkg, "team.visitor", "name", "", roles);
    const sc_stands *st = &p->stands;
    if (!*name || st->row_count < 1) {
        return;
    }
    int banner = recipe_material(a, pkg, "venue.identity", "banner", banner_default, false, roles);
    double ink[3];
    bool own = sc_recipe_colour(pkg, "venue.identity", "lettering", lettering_default, ink, roles);
    int lettering = sc_art_unlit(a, "venue.identity.lettering", ink, own);
    sc_ground centre = sc_field_centre();
    double cx = sc_fixed_to_double(centre.x), cz = sc_fixed_to_double(centre.z);
    double radius = sc_fixed_to_double(st->rows[st->row_count - 1].radius) + WALL_BEHIND - 0.5;
    int seat = st->seats * 3 / 4;
    double turns = sc_fixed_to_double(sc_stands_bearing(st, seat)), angle = turns * 2 * PI;
    sc_affine sign = placed(at_scene(cx + radius * sin(angle), WALL_HEIGHT + 2.2, cz + radius * cos(angle)), heading(turns));
    sc_art_box(a, banner, &sign, 22, 4.4, 0.3);
    // The second line: both names, upper case, about a middle dot.
    char second[256] = "";
    if (*home) {
        char up_home[96], up_visitor[96];
        snprintf(up_home, sizeof up_home, "%s", home);
        snprintf(up_visitor, sizeof up_visitor, "%s", visitor);
        for (char *c = up_home; *c; c++) {
            *c = (char)(*c >= 'a' && *c <= 'z' ? *c - 'a' + 'A' : *c);
        }
        for (char *c = up_visitor; *c; c++) {
            *c = (char)(*c >= 'a' && *c <= 'z' ? *c - 'a' + 'A' : *c);
        }
        snprintf(second, sizeof second, "%s  \xC2\xB7  %s", up_home, up_visitor);
    }
    const char *lines[2] = {name, second};
    // The app's text meshes: bold system type 1.6 and 0.8 tall (em), their left ends at minus half their width, the
    // baseline 0.1 above the banner's centre and 1.6 below it, 0.17 in front. Capitals here are 0.7 em.
    const double size[2] = {1.6, 0.8}, baseline[2] = {0.1, -1.6};
    for (int line = 0; line < 2; line++) {
        if (!*lines[line]) {
            continue;
        }
        double cap = 0.7 * size[line], width = sc_art_lettering_width(lines[line], cap);
        sc_affine offset = sc_affine_translation(-width / 2, baseline[line], 0.17);
        sc_affine at = sc_affine_compose(&sign, &offset);
        sc_art_lettering(a, lettering, &at, lines[line], cap);
    }
}

void sc_shapes_venue(const sc_package *pkg, const sc_stadium_parameters *p, const sc_kart_parameters *kart, sc_art *a, sc_roles *roles) {
    sc_ground centre = sc_field_centre();
    double cx = sc_fixed_to_double(centre.x), cz = sc_fixed_to_double(centre.z);
    static const double grass_default[3] = {0.22, 0.5, 0.2}, infield_default[3] = {0.25, 0.55, 0.22}, dirt_default[3] = {0.6, 0.42, 0.28};
    static const double white[3] = {1, 1, 1}, boundary_default[3] = {0.2, 0.3, 0.22};
    bool tiled = strcmp(sc_recipe_string(pkg, "surface.turf", "pattern", "stripes", roles), "tiles") == 0;
    double grass[3], infield[3], band[3], joint[3];
    bool own_grass = sc_recipe_colour(pkg, "surface.turf", "grass", grass_default, grass, roles);
    bool own_infield = sc_recipe_colour(pkg, "surface.turf", "infield", infield_default, infield, roles);
    lit(grass, 1.08, band);
    lit(infield, 0.82, joint);
    int ground = sc_art_simple(a, "surface.turf.grass", grass, false, own_grass);
    int lighter = sc_art_simple(a, "surface.turf.grass.lit", band, false, own_grass);
    int turf = sc_art_simple(a, "surface.turf.infield", infield, false, own_infield);
    int dirt = recipe_material(a, pkg, "surface.dirt", "dirt", dirt_default, false, roles);
    int line = recipe_material(a, pkg, "surface.line", "line", white, false, roles);
    int base = recipe_material(a, pkg, "surface.base", "base", white, false, roles);
    // Ground: the field's footprint, and mowing stripes (Field's look) or a checkerboard of tiles (Shapes').
    sc_affine at = at_scene(cx, -0.02, cz);
    sc_art_box(a, ground, &at, 300, 0.02, 300);
    for (int n = -7; n <= 7; n++) {
        if (tiled) {
            for (int m = -7; m <= 7; m++) {
                if ((n + m) % 2 == 0) {
                    at = at_scene(cx + n * 20.0, -0.008, cz + m * 20.0);
                    sc_art_box(a, lighter, &at, 19.6, 0.004, 19.6);
                }
            }
        } else if (n % 2 == 0) {
            at = at_scene(cx + n * 20.0, -0.008, cz);
            sc_art_box(a, lighter, &at, 10, 0.004, 300);
        }
    }
    // The dirt diamond with the infield's grass inside it, the mound, the bases and the plate.
    sc_affine quarter = sc_affine_turn_y(PI / 4);
    at = placed(at_scene(0, -0.005, 19.4), quarter);
    sc_art_box(a, dirt, &at, 30, 0.02, 30);
    at = placed(at_scene(0, 0, 19.4), quarter);
    sc_art_box(a, turf, &at, 18, 0.02, 18);
    at = at_scene(0.0, 0.12, 18.44);
    sc_art_cylinder(a, dirt, &at, 0.25, 2.7);
    static const double bases[3][2] = {{19.4, 19.4}, {0.0, 38.8}, {-19.4, 19.4}};
    for (int k = 0; k < 3; k++) {
        at = at_scene(bases[k][0], 0.04, bases[k][1]);
        sc_art_box(a, base, &at, 0.4, 0.08, 0.4);
    }
    int plate = recipe_material(a, pkg, "surface.base", "plate", white, false, roles);
    at = at_scene(0, 0.015, 0);
    sc_art_box(a, plate, &at, 0.43, 0.03, 0.43);
    for (int k = 0; k < 2; k++) {
        double side = k == 0 ? -1 : 1;
        lay(a, line, 0, 0, side * 64, 64, 0.01, 0.1, 0.02, 0);
    }
    int joints = sc_art_simple(a, "surface.turf.infield.lit", joint, false, own_infield);
    route(a, kart, turf, line, joints);
    // VenueEntities.boundary: a low wall at the field's edge, 96 straight panels.
    int boundary = recipe_material(a, pkg, "surface.boundary", "wall", boundary_default, false, roles);
    for (int k = 0; k < 96; k++) {
        double a0 = k / 96.0 * 2 * PI, a1 = (k + 1) / 96.0 * 2 * PI, edge = 66.0;
        lay(a, boundary, cx + edge * sin(a0), cz + edge * cos(a0), cx + edge * sin(a1), cz + edge * cos(a1), 0.5, 0.2, 1.0, 0);
    }
    seating(a, pkg, p, roles);
    identity(a, pkg, p, roles);
}

// MARK: Board

/// The inverse of a placement (translation, unit quaternion, unit scale).
static sc_affine inverse_placement(const sc_glb_trs *t) {
    double x = t->rotation[0], y = t->rotation[1], z = t->rotation[2], w = t->rotation[3];
    double m[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
                      {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
                      {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
    sc_affine out;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            out.m[i][j] = m[j][i];
        }
    }
    for (int i = 0; i < 3; i++) {
        out.t[i] = -(out.m[i][0] * t->translation[0] + out.m[i][1] * t->translation[1] + out.m[i][2] * t->translation[2]);
    }
    return out;
}

void sc_shapes_board(const sc_package *pkg, const sc_stadium_parameters *p, sc_art *a, sc_roles *roles) {
    // VenueEntities.board places the housing at the board's centre, turned to its heading, and two posts beside it,
    // upright in the scene; here both go into the board frame through the inverse of the board's placement.
    sc_glb_trs place = sc_bake_board_placement(p);
    sc_affine into = inverse_placement(&place);
    static const double housing_default[3] = {0.08, 0.08, 0.08}, post_default[3] = {0.25, 0.25, 0.25};
    int housing = recipe_material(a, pkg, "venue.board", "housing", housing_default, false, roles);
    sc_affine facing = heading(board_heading(p));
    double jx = sc_fixed_to_double(p->jumbotron.x), jy = sc_fixed_to_double(p->jumbotron.y), jz = sc_fixed_to_double(p->jumbotron.z);
    sc_affine scene = placed(at_scene(jx, jy, jz), facing);
    sc_affine at = sc_affine_compose(&into, &scene);
    sc_art_box(a, housing, &at, (float)sc_fixed_to_double(p->jumbotron_width) + 1, (float)sc_fixed_to_double(p->jumbotron_height) + 1, 1.0);
    int post = recipe_material(a, pkg, "venue.board", "post", post_default, false, roles);
    for (int k = 0; k < 2; k++) {
        double side = k == 0 ? -9 : 9, offset[3] = {side, 0, 0}, along[3];
        sc_affine turn = facing;
        sc_affine_point(&turn, offset, along);
        scene = sc_affine_translation(jx + along[0], 8.5 + along[1], -jz + along[2]);
        at = sc_affine_compose(&into, &scene);
        sc_art_box(a, post, &at, 0.8, 17, 0.8);
    }
}

// MARK: Cart

/// StadiumEntities.ride: the body's height above its wheels' centres.
#define RIDE 0.25f

void sc_shapes_cart(const sc_package *pkg, const sc_stadium_parameters *p, int part, sc_art *a, sc_roles *roles) {
    const sc_bullpen_cart_parameters *h = &p->ride.bullpen_cart;
    if (part == SC_SHAPES_CART_BODY) {
        // StadiumEntities.bullpenCart, in the body's frame (x right, y up, z aft), with mirrorCartLook's colours.
        static const double primer[3] = {0.42, 0.43, 0.4}, cabin_default[3] = {0.45, 0.12, 0.12}, glass[3] = {0.2, 0.25, 0.3};
        float w = (float)sc_fixed_to_double(h->wheel_side) * 2 + 0.1f, centre = (float)sc_fixed_to_double(h->wheel_height) + RIDE;
        float length = (float)sc_fixed_to_double(h->wheel_back + h->wheel_front) + 1.9f;
        int body = recipe_material(a, pkg, "ride.vehicle", "body", primer, false, roles);
        sc_affine at = sc_affine_identity();
        sc_art_box(a, body, &at, w, 0.5, length);
        int cabin = recipe_material(a, pkg, "ride.vehicle", "cabin", cabin_default, false, roles);
        at = sc_affine_translation(0, 0.49f, 0.15f);
        sc_art_box(a, cabin, &at, w * 0.86f, 0.48f, length * 0.45f);
        int pane = sc_art_simple(a, "cart.glass", glass, false, false);
        at = sc_affine_translation(0, 0.52f, 0.15f);
        sc_art_box(a, pane, &at, w * 0.88f, 0.3f, length * 0.4f);
        int door = sc_art_simple(a, "cart.door", sc_uikit_system_teal, false, false);
        at = sc_affine_translation(w / 2 + 0.01f, 0.02f, 0.1f);
        sc_art_box(a, door, &at, 0.03f, 0.42f, 1.0f);
        int bumper = sc_art_simple(a, "cart.bumper", sc_uikit_light_gray, true, false);
        float ends[2] = {-length / 2 - 0.05f, length / 2 + 0.05f};
        for (int k = 0; k < 2; k++) {
            at = sc_affine_translation(0, -0.12f, ends[k]);
            sc_art_box(a, bumper, &at, w * 1.02f, 0.12f, 0.12f);
        }
        int pipe = sc_art_simple(a, "cart.pipe", sc_uikit_dark_gray, true, false);
        float side = (float)sc_fixed_to_double(h->pipe_side);
        for (int k = 0; k < 2; k++) {
            sc_affine position = sc_affine_translation(k == 0 ? -side : side, (float)sc_fixed_to_double(h->pipe_height) - centre,
                                                       (float)sc_fixed_to_double(h->pipe_back) - 0.2f);
            at = placed(position, sc_affine_turn_x(PI / 2));
            sc_art_cylinder(a, pipe, &at, 0.4f, 0.06f);
        }
        int ring = sc_art_simple(a, "cart.ring", sc_uikit_dark_gray, true, false);
        at = sc_affine_translation(0, 0.88f, 0);
        sc_art_cylinder(a, ring, &at, 0.3f, 0.4f);
    } else if (part == SC_SHAPES_CART_WHEEL) {
        // The tyre, its hub and a spoke across the hub, the cylinder's axis turned onto x as the app turns the wheel
        // (a quarter turn about z), so the frame is Field's wheel frame: the axle along x, origin at the hub.
        static const double tyre_default[3] = {0.08, 0.08, 0.08}, hub_default[3] = {0.75, 0.75, 0.75};
        float r = (float)sc_fixed_to_double(h->wheel_radius);
        sc_affine axle = sc_affine_turn_z(PI / 2);
        int tyre = recipe_material(a, pkg, "ride.wheel", "tyre", tyre_default, false, roles);
        sc_art_cylinder(a, tyre, &axle, 0.26f, r);
        int hub = recipe_material(a, pkg, "ride.wheel", "hub", hub_default, true, roles);
        sc_art_cylinder(a, hub, &axle, 0.28f, r * 0.45f);
        int spoke = sc_art_simple(a, "wheel.spoke", sc_uikit_white, false, false);
        sc_art_box(a, spoke, &axle, r * 1.7f, 0.3f, r * 0.22f);
    } else if (part == SC_SHAPES_CART_TURRET) {
        int turret = sc_art_simple(a, "cart.turret", sc_uikit_dark_gray, true, false);
        sc_affine at = sc_affine_identity();
        sc_art_box(a, turret, &at, 0.6f, 0.4f, 0.7f);
    } else {
        int barrel = sc_art_simple(a, "cart.barrel", sc_uikit_system_yellow, true, false);
        sc_affine at = sc_affine_identity();
        sc_art_box(a, barrel, &at, 0.2f, 0.2f, 1.0f);
    }
}

// MARK: Props

/// A part on the item's (or prop's) own axes.
static fc_part item_part(const char *name, bool rounded, float cx, float cy, float cz, float rx, float ry, float rz) {
    fc_part p;
    memset(&p, 0, sizeof p);
    strncpy(p.name, name, sizeof p.name - 1);
    p.shape = rounded ? 0 : 1;
    float c[3] = {cx, cy, cz}, r[3] = {rx, ry, rz};
    memcpy(p.centre, c, sizeof c);
    memcpy(p.radii, r, sizeof r);
    p.ax[0] = p.ay[1] = p.az[2] = 1;
    return p;
}

/// FieldCast.equipment shapes the glove as its wearer is built: the figure style of the first fielder who wears one
/// (catcher, infielder, outfielder, pitcher), rounded where the package lists none.
bool sc_shapes_fielders_rounded(const sc_package *pkg) {
    static const char *const fielders[4] = {"field.catcher", "field.infielder", "field.outfielder", "field.pitcher"};
    const sc_json *roles = sc_json_get(sc_package_manifest(pkg), "roles");
    for (int i = 0; i < 4; i++) {
        const sc_json *entries = sc_json_get(roles, fielders[i]);
        for (int k = 0; entries && entries->type == SC_JSON_ARRAY && k < entries->count; k++) {
            const sc_json *world = sc_json_get(entries->items[k], "world");
            const sc_json *recipe = world && world->type == SC_JSON_STRING ? sc_package_recipe_named(pkg, world->string, NULL) : NULL;
            const sc_json *style = recipe ? sc_json_get(recipe, "style") : NULL;
            if (style && style->type == SC_JSON_STRING) {
                return strcmp(style->string, "stacked") != 0;
            }
        }
    }
    return true;
}

void sc_shapes_prop(const sc_package *pkg, int prop, sc_art *a, sc_roles *roles) {
    sc_affine at = sc_affine_identity();
    switch (prop) {
        case FC_PROP_BALL: {
            // StadiumEntities.ball(FieldCast.worldBall) in the ball's leather (mirrorPropLook).
            static const double white[3] = {1, 1, 1};
            sc_art_sphere(a, recipe_material(a, pkg, "prop.ball", "leather", white, false, roles), &at, 0.12f);
            return;
        }
        case FC_PROP_PHONE: {
            // The Revision 1 phone: Look.phoneBox in Look.phone, whatever the package (its colours are for close-ups).
            static const double phone[3] = {0.1, 0.1, 0.12};
            sc_art_box(a, sc_art_simple(a, "phone", phone, false, false), &at, 0.08f, 0.16f, 0.012f);
            return;
        }
        case FC_PROP_HOT_DOG:
        case FC_PROP_BUN:
        case FC_PROP_MUSTARD: {
            // ItemArt.parts in the food's colours (PortraitContext.items reads prop.hotDog for all three).
            static const double bun_default[3] = {0.92, 0.67, 0.34}, filling_default[3] = {0.72, 0.22, 0.13}, stripe_default[3] = {1, 0.84, 0.1};
            bool rounded = sc_recipe_rounded(pkg, "prop.hotDog", roles);
            fc_part parts[4];
            int paint[4], n = 0;
            int bun = -1, filling = -1, stripe = -1;
#define BUN (bun < 0 ? (bun = recipe_material(a, pkg, "prop.hotDog", "bun", bun_default, false, roles)) : bun)
#define FILLING (filling < 0 ? (filling = recipe_material(a, pkg, "prop.hotDog", "filling", filling_default, false, roles)) : filling)
#define STRIPE (stripe < 0 ? (stripe = recipe_material(a, pkg, "prop.hotDog", "stripe", stripe_default, false, roles)) : stripe)
            if (prop == FC_PROP_HOT_DOG) {
                parts[n] = item_part("bun", rounded, 0, -0.012f, 0.03f, 0.15f, 0.04f, 0.035f), paint[n++] = BUN;
                parts[n] = item_part("bun", rounded, 0, -0.012f, -0.03f, 0.15f, 0.04f, 0.035f), paint[n++] = BUN;
                parts[n] = item_part("filling", rounded, 0, 0.02f, 0, 0.17f, 0.028f, 0.028f), paint[n++] = FILLING;
                parts[n] = item_part("stripe", rounded, 0, 0.047f, 0, 0.12f, 0.006f, 0.012f), paint[n++] = STRIPE;
            } else if (prop == FC_PROP_BUN) {
                parts[n] = item_part("bun", rounded, 0, 0, 0, 0.15f, 0.05f, 0.07f), paint[n++] = BUN;
            } else {
                parts[n] = item_part("bottle", rounded, 0, 0, 0, 0.04f, 0.09f, 0.04f), paint[n++] = STRIPE;
                parts[n] = item_part("cap", rounded, 0, 0.11f, 0, 0.02f, 0.03f, 0.02f), paint[n++] = FILLING;
            }
#undef BUN
#undef FILLING
#undef STRIPE
            for (int k = 0; k < n; k++) {
                sc_art_part(a, paint[k], &parts[k], false);
            }
            return;
        }
        case FC_PROP_COLLECTIBLE_BODY:
        case FC_PROP_COLLECTIBLE_HEAD:
        case SC_SHAPES_COLLECTIBLE_HEAD_LIT: {
            // CollectibleArt.model at rest (no tilt): the pedestal and body; the neck, head and cap that turn on the
            // collar, the head in the lit colour while the cue is on. The eyes and mouth are the face's own file.
            static const double body_default[3] = {0.2, 0.45, 0.75}, head_default[3] = {0.96, 0.9, 0.82}, cap_default[3] = {0.85, 0.2, 0.2};
            static const double lit_default[3] = {1, 0.231, 0.188};
            bool rounded = sc_recipe_rounded(pkg, "prop.collectible", roles);
            const float r = 0.085f;
            if (prop == FC_PROP_COLLECTIBLE_BODY) {
                fc_part base = item_part("doll-base", rounded, 0, 0.02f, 0, 0.07f, 0.02f, 0.07f);
                fc_part body = item_part("doll-body", rounded, 0, 0.11f, 0, 0.05f, 0.075f, 0.04f);
                sc_art_part(a, recipe_material(a, pkg, "prop.collectible", "cap", cap_default, false, roles), &base, false);
                sc_art_part(a, recipe_material(a, pkg, "prop.collectible", "body", body_default, false, roles), &body, false);
            } else {
                fc_part neck = item_part("doll-neck", rounded, 0, 0.18f, 0, 0.012f, 0.03f, 0.012f);
                fc_part head = item_part("doll-head", rounded, 0, 0.25f, 0, r, r, r);
                fc_part cap = item_part("doll-cap", rounded, 0, 0.25f + r * 0.55f, r * 0.1f, r * 1.02f, r * 0.5f, r * 1.02f);
                int skin = recipe_material(a, pkg, "prop.collectible", "head", head_default, false, roles);
                sc_art_part(a, skin, &neck, false);
                if (prop == SC_SHAPES_COLLECTIBLE_HEAD_LIT) {
                    sc_art_part(a, recipe_material(a, pkg, "prop.collectible", "lit", lit_default, false, roles), &head, false);
                } else {
                    sc_art_part(a, skin, &head, false);
                }
                sc_art_part(a, recipe_material(a, pkg, "prop.collectible", "cap", cap_default, false, roles), &cap, false);
            }
            return;
        }
        case FC_PROP_GLOVE: {
            // FieldCast.equipment's glove for a head height of one: on the fielding hand's axes, centred on its grip, in
            // its wearer's style.
            static const double leather[3] = {0.55, 0.32, 0.16};
            fc_part glove = item_part("glove", sc_shapes_fielders_rounded(pkg), 0, 0, 0, 0.2f, 0.27f, 0.12f);
            sc_art_part(a, recipe_material(a, pkg, "prop.glove", "leather", leather, false, roles), &glove, false);
            return;
        }
        case FC_PROP_BAT:
        default: {
            // FieldCast.equipment's bat: an ellipsoid 0.84 long and 0.028 thick, from the grip at the origin along +y.
            static const double wood[3] = {0.82, 0.66, 0.42};
            fc_part bat = item_part("bat", true, 0, 0.42f, 0, 0.028f, 0.42f, 0.028f);
            sc_art_part(a, recipe_material(a, pkg, "prop.bat", "wood", wood, false, roles), &bat, false);
            return;
        }
    }
}
