// The board's field coverage: Cameras.fromPressBox and the crew's field cameras (StadiumKit/Model/Cameras.swift),
// RideRig.Shot, .field, .seamPieces, .wearPieces, .standsRow, .ballShot, .pitcherShot, .InfieldCut and .infieldShot
// (Model/BallShot.swift), RideRig.liveShot (Model/Portraits.swift), FeedDetail and DetailBands
// (Model/FieldGeometry.swift), FieldCast.equipment and .marks as parts (Presentation/FieldCast.swift) and
// StadiumSession.crewLive (Model/StadiumSession.swift).

#include "stadium/coverage.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/wear.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static inline sc_v3f V(float x, float y, float z) { return sc_v3f_make(x, y, z); }
static inline sc_v3f add(sc_v3f a, sc_v3f b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline sc_v3f sub(sc_v3f a, sc_v3f b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline sc_v3f mul(sc_v3f a, float k) { return V(a.x * k, a.y * k, a.z * k); }
static inline sc_v3f divs(sc_v3f a, float k) { return V(a.x / k, a.y / k, a.z / k); }
static inline sc_v3f neg(sc_v3f a) { return V(-a.x, -a.y, -a.z); }
static inline float dot(sc_v3f a, sc_v3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline sc_v3f cross(sc_v3f a, sc_v3f b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
/// simd_length and simd_normalize as LinuxSimd defines them.
static inline float length(sc_v3f a) { return sqrtf(dot(a, a)); }
static inline sc_v3f normalize(sc_v3f a) { return divs(a, length(a)); }
/// FigureRig.unit: a zero vector becomes up.
static inline sc_v3f unit(sc_v3f v) {
    float n = length(v);
    return n > 1e-6f ? divs(v, n) : V(0, 1, 0);
}
static inline sc_v3f v3(const float p[3]) { return V(p[0], p[1], p[2]); }
/// Swift's max and min: max(x, y) is y >= x ? y : x.
static inline float fmax_s(float x, float y) { return y >= x ? y : x; }
static inline int imin(int x, int y) { return y < x ? y : x; }
static inline int imax(int x, int y) { return y >= x ? y : x; }

const sc_paint sc_look_field = {0.24, 0.52, 0.24}, sc_look_dirt = {0.62, 0.47, 0.33};

/// SceneMapping.mound's place on the ground.
#define SCENE_MOUND_X 0.0
#define SCENE_MOUND_Z 18.44

/// Look's paints and sizes the coverage draws a fan with where the package has no person for him.
static const sc_paint look_skin = {0.9, 0.75, 0.6};
static const sc_paint look_shirts[8] = {{0.19, 0.69, 0.78}, {1, 0.584, 0}, {1, 1, 1},         {0, 0.478, 1},
                                        {1, 0.176, 0.333},  {1, 0.8, 0},   {0.204, 0.78, 0.349}, {0.686, 0.322, 0.871}};
#define LOOK_TORSO_X 0.5f
#define LOOK_TORSO_Y 0.9f
#define LOOK_TORSO_Z 0.35f
#define LOOK_HEAD 0.25f
#define LOOK_HAND 0.08f

static sc_paint look_shirt(int figure) { return look_shirts[(figure * 5 + figure / 7) % 8]; }

// MARK: The press box's cameras

sc_v3f sc_camera_press_box(void) { return sc_scene_xyz(0, 14, -30); }

sc_pinhole sc_camera_from_press_box(sc_v3f target, float picture_height) {
    sc_v3f box = sc_camera_press_box();
    float distance = fmax_s(1, length(sub(target, box)));
    sc_pinhole c = {box, target, sc_camera_degrees((double)(picture_height / 2 / distance))};
    return c;
}

sc_pinhole sc_camera_crew_ball(const sc_snapshot *s) { return sc_camera_from_press_box(sc_scene(s->ride.pitcher.ball.pos), SC_BALL_PICTURE_HEIGHT); }

sc_pinhole sc_camera_crew_pitcher(const sc_stadium_parameters *p) {
    const sc_pitcher_parameters *pz = &p->ride.pitcher;
    return sc_camera_from_press_box(sc_scene(sc_pitcher_point(pz, pz->middle)), SC_PITCHER_PICTURE_HEIGHT);
}

const char *const sc_infield_cut_names[SC_INFIELD_CUTS] = {"mound", "plate", "first", "second", "third"};

sc_v3f sc_infield_cut_target(int cut, const sc_stadium_parameters *p) {
    switch (cut) {
    case SC_CUT_MOUND: {
        const sc_pitcher_parameters *pz = &p->ride.pitcher;
        return sc_scene(sc_pitcher_point(pz, pz->middle));
    }
    case SC_CUT_PLATE: return sc_scene_xyz(-0.3, 0.85, -0.3);
    case SC_CUT_FIRST: return sc_scene_xyz(18.45, 1.0, 19.7);
    case SC_CUT_SECOND: return sc_scene_xyz(0, 1.0, 35.0);
    default: return sc_scene_xyz(-18.4, 1.0, 18.3);
    }
}

float sc_infield_cut_picture_height(int cut) {
    switch (cut) {
    case SC_CUT_MOUND:
    case SC_CUT_PLATE: return 3.5f;
    case SC_CUT_FIRST:
    case SC_CUT_THIRD: return 4.5f;
    default: return 8;
    }
}

int sc_infield_cut_at(int tick) { return (imax(0, tick) / SC_INFIELD_CUT_TICKS) % SC_INFIELD_CUTS; }

sc_pinhole sc_camera_crew_infield(int cut, const sc_stadium_parameters *p) {
    if (cut == SC_CUT_MOUND) {
        return sc_camera_crew_pitcher(p);
    }
    return sc_camera_from_press_box(sc_infield_cut_target(cut, p), sc_infield_cut_picture_height(cut));
}

bool sc_crew_live(const sc_snapshot *s, const sc_figure *figures, int figure_count, const sc_stadium_parameters *p, sc_pinhole *out) {
    switch (s->ride.pitcher.crew) {
    case SC_CREW_BALL: *out = sc_camera_crew_ball(s); return true;
    case SC_CREW_PITCHER: *out = sc_camera_crew_pitcher(p); return true;
    case SC_CREW_FAN: return sc_camera_crew_fan(s, figures, figure_count, p, out);
    default: return false;
    }
}

// MARK: FeedDetail

void sc_feed_detail_init(sc_feed_detail *f) { memset(f, 0, sizeof *f); }

void sc_feed_detail_begin(sc_feed_detail *f, int shot) {
    if (f->has_shot && f->shot == shot) {
        return;
    }
    f->has_shot = true;
    f->shot = shot;
    f->count = 0;
}

bool sc_feed_detail_update(sc_feed_detail *f, int key, float pixels, float cutoff) {
    int k = 0;
    while (k < f->count && f->keys[k] != key) {
        k++;
    }
    if (k == f->count) {
        if (f->count == SC_FEED_SWITCHES) {
            // More keys than a picture holds: decide by the cutoff alone, as a first frame does.
            return pixels >= cutoff;
        }
        // DetailSwitch(cutoff:startingAt:): the first frame decides by the cutoff alone.
        f->keys[k] = key;
        f->switches[k] = sc_detail_switch_make(cutoff);
        f->switches[k].shown = pixels >= cutoff;
        f->count++;
    }
    return sc_detail_switch_update(&f->switches[k], pixels);
}

// MARK: The athletes' kit as parts

static const fc_part *first_named(const fc_part *parts, int count, const char *name) {
    for (int i = 0; i < count; i++) {
        if (strcmp(parts[i].name, name) == 0) {
            return &parts[i];
        }
    }
    return NULL;
}

/// FieldCast.placed: a prop part carried into a figure-space frame.
static sc_figure_part placed(sc_figure_part part, sc_v3f origin, sc_v3f x, sc_v3f y, sc_v3f z) {
    sc_figure_part p = part;
    p.centre = add(origin, add(add(mul(x, part.centre.x), mul(y, part.centre.y)), mul(z, part.centre.z)));
    p.ax = add(add(mul(x, part.ax.x), mul(y, part.ax.y)), mul(z, part.ax.z));
    p.ay = add(add(mul(x, part.ay.x), mul(y, part.ay.y)), mul(z, part.ay.z));
    p.az = add(add(mul(x, part.az.x), mul(y, part.az.y)), mul(z, part.az.z));
    return p;
}

/// FieldGeometry.propParts at a unit, painted by slot from the package, each placed in the frame.
static int prop_placed(const sc_cast_package *pkg, int board_prop, double unit_length, sc_v3f origin, sc_v3f x, sc_v3f y, sc_v3f z,
                       sc_figure_part *out, int cap) {
    fc_part parts[96];
    int n = sc_board_prop_parts_at(board_prop, unit_length, 0, false, parts, 96), k = 0;
    for (int i = 0; i < n && i < 96 && k < cap; i++) {
        out[k++] = placed(sc_figure_part_from(&parts[i], sc_prop_paint(&pkg->board, board_prop, parts[i].slot)), origin, x, y, z);
    }
    return k;
}

/// FieldCast.bat: the constructed bat through both palms, its axis from the lower grip to the upper, the knob 28.5
/// study units below their midpoint.
static int bat_parts(const sc_cast_package *pkg, const sc_anchors *anchors, sc_figure_part *out, int cap) {
    sc_v3f lower = anchors->left_grip, upper = anchors->right_grip;
    sc_v3f span = sub(upper, lower);
    sc_v3f along = length(span) > 0.02f ? unit(span) : unit(V(SC_FIELD_BAT_X, SC_FIELD_BAT_Y, SC_FIELD_BAT_Z));
    sc_v3f knob = sub(divs(add(lower, upper), 2), mul(along, 28.5f * SC_FIELD_BAT_UNIT));
    sc_v3f ref = fabsf(along.z) < 0.9f ? V(0, 0, 1) : V(1, 0, 0);
    sc_v3f x = unit(cross(along, ref));
    sc_v3f z = cross(x, along);
    return prop_placed(pkg, SC_BOARD_BAT, (double)SC_FIELD_BAT_UNIT, knob, x, along, z, out, cap);
}

/// FieldCast.glove: the constructed glove on the fielding hand, the heel at the wrist, the fingers along the hand and
/// the pocket on the palm side, sized to the accepted glove.
static int glove_parts(const sc_cast_package *pkg, const sc_depiction *d, const fc_part *hand, float h, sc_figure_part *out, int cap) {
    if (!hand) {
        return 0;
    }
    sc_v3f f[3];
    sc_field_glove_frame(v3(hand->ax), v3(hand->ay), v3(hand->az), f);
    return prop_placed(pkg, SC_BOARD_GLOVE, (double)(0.4f * h / 43), v3(d->skeleton.hands[0]), f[0], f[1], f[2], out, cap);
}

int sc_field_equipment_parts(const sc_field_cast *c, int i, const sc_depiction *d, sc_figure_part *out, int cap) {
    const sc_athlete *a = &c->athletes[i];
    const sc_cast_package *pkg = c->package;
    float h = d->person->build.head;
    if (a->role == SC_ROLE_OFFICIAL || a->role == SC_ROLE_RUNNER || cap <= 0) {
        return 0;
    }
    fc_part parts[SC_DEPICTION_PARTS];
    int count = sc_depiction_parts(d, parts, SC_DEPICTION_PARTS, NULL);
    count = count < 0 ? 0 : imin(count, SC_DEPICTION_PARTS);
    sc_anchors anchors;
    sc_anchors_from_parts(d, parts, count, &anchors);
    const fc_part *hand = first_named(parts, count, "hand");
    if (pkg->constructed_props && !d->person->stacked) {
        return a->role == SC_ROLE_BATTER ? bat_parts(pkg, &anchors, out, cap) : glove_parts(pkg, d, hand, h, out, cap);
    }
    if (a->role == SC_ROLE_BATTER) {
        // FigureConstruction.segment("bat", grip, tip, radius: 0.028, depth: 0.028, overlap: 0, shape: .ellipsoid), in the
        // package's wood.
        sc_v3f grip = divs(add(anchors.left_grip, anchors.right_grip), 2);
        sc_v3f tip = add(grip, mul(unit(V(SC_FIELD_BAT_X, SC_FIELD_BAT_Y, SC_FIELD_BAT_Z)), SC_FIELD_BAT_LENGTH));
        sc_v3f along[3];
        sc_figure_along(grip, tip, along);
        sc_figure_part bat;
        memset(&bat, 0, sizeof bat);
        snprintf(bat.name, sizeof bat.name, "bat");
        bat.shape = 0;
        bat.centre = divs(add(grip, tip), 2);
        bat.ax = along[0], bat.ay = along[1], bat.az = along[2];
        bat.radii = V(0.028f, length(sub(tip, grip)) / 2, 0.028f);
        bat.paint = pkg->board.bat_wood;
        out[0] = bat;
        return 1;
    }
    // One glove on the left grip, on the hand's axes, in the package's leather: an ellipsoid, a box for a stacked figure.
    sc_figure_part glove;
    memset(&glove, 0, sizeof glove);
    snprintf(glove.name, sizeof glove.name, "glove");
    glove.shape = d->person->stacked ? 1 : 0;
    glove.centre = anchors.left_grip;
    glove.ax = hand ? v3(hand->ax) : V(1, 0, 0);
    glove.ay = hand ? v3(hand->ay) : V(0, 1, 0);
    glove.az = hand ? v3(hand->az) : V(0, 0, 1);
    glove.radii = V(0.2f * h, 0.27f * h, 0.12f * h);
    glove.paint = pkg->board.glove_leather;
    out[0] = glove;
    return 1;
}

int sc_field_marks_parts(const sc_field_cast *c, int i, const sc_depiction *d, sc_figure_part *out, int cap) {
    fc_part parts[SC_DEPICTION_PARTS];
    int count = sc_depiction_parts(d, parts, SC_DEPICTION_PARTS, NULL);
    count = count < 0 ? 0 : imin(count, SC_DEPICTION_PARTS);
    fc_part marks[96];
    int n = sc_field_numeral(c, i, d, parts, count, marks, 96);
    n += sc_field_cap_device(c, i, d, parts, count, marks + n, 96 - n);
    int k = 0;
    for (int m = 0; m < n && k < cap; m++) {
        // Look.accent and Look.shirt, the athlete's own colours.
        const float *rgb = d->person->colours[marks[m].slot];
        out[k++] = sc_figure_part_from(&marks[m], sc_paint_make(rgb[0], rgb[1], rgb[2]));
    }
    return k;
}

// MARK: RideRig.Shot

static void set_points(sc_shot_piece *piece, const sc_v2f *points, int count) {
    if (!piece) {
        return;
    }
    piece->count = count < SC_SHOT_POINTS ? count : SC_SHOT_POINTS;
    memcpy(piece->points, points, sizeof(sc_v2f) * (size_t)piece->count);
}

static bool project(const sc_pinhole *cam, sc_v3f q, sc_v2f *out) { return sc_pinhole_project(cam, q, SC_CREW_W, SC_CREW_H, &out->x, &out->y); }

/// Shot.box: the visible faces of a box, each lit toward the camera, at its middle's distance less `bias`.
static void shot_box(const sc_pinhole *cam, int part, sc_v3f c, const sc_v3f axes[3], sc_v3f half, sc_paint paint, float bias, sc_shot *out) {
    sc_v3f x = mul(axes[0], half.x), y = mul(axes[1], half.y), z = mul(axes[2], half.z);
    const sc_v3f faces[6][3] = {{x, y, z}, {neg(x), y, z}, {y, x, z}, {neg(y), x, z}, {z, x, y}, {neg(z), x, y}};
    for (int f = 0; f < 6; f++) {
        sc_v3f o = faces[f][0], u = faces[f][1], v = faces[f][2];
        sc_v3f mid = add(c, o), n = normalize(o);
        if (!(dot(n, sub(cam->position, mid)) > 0)) {
            continue;
        }
        sc_v3f corners[4] = {add(add(mid, u), v), add(sub(mid, u), v), sub(sub(mid, u), v), sub(add(mid, u), v)};
        sc_v2f points[4];
        int k = 0;
        for (int i = 0; i < 4; i++) {
            k += project(cam, corners[i], &points[k]);
        }
        if (k != 4) {
            continue;
        }
        set_points(sc_shot_add(out, part, paint, sc_look_light(n, sub(cam->position, mid)), length(sub(mid, cam->position)) - bias), points, 4);
    }
}

/// Shot.ball: a disc whose radius is the ball's at its distance ahead; `depth` NaN for its own.
static void shot_ball(const sc_pinhole *cam, int part, sc_v3f c, float r, sc_paint paint, float depth, sc_shot *out) {
    float tan_half = (float)tan((double)cam->fov_degrees * M_PI / 360);
    float ahead = dot(sub(c, cam->position), sc_pinhole_forward(cam));
    sc_v2f q;
    if (!(ahead > 0.05f) || !project(cam, c, &q)) {
        return;
    }
    float own = isnan(depth) ? length(sub(c, cam->position)) - r : depth;
    sc_shot_piece *piece = sc_shot_add(out, part, paint, 1, own);
    if (piece) {
        set_points(piece, &q, 1);
        piece->radius = r * SC_CREW_H / 2 / (ahead * tan_half);
    }
}

/// RideRig.pose: a seated fan's head, torso and (catching) hand, dropped when struck.
static void fan_pose(const sc_figure *f, int state, sc_v3f *head, sc_v3f *torso, bool *has_hand, sc_v3f *hand, sc_v3f axes[3]) {
    sc_v3f fwd = sc_fan_facing(f), side = cross(fwd, V(0, 1, 0));
    sc_v3f rest = sc_scene(sc_figure_head(f));
    float drop = state == SC_CROWD_STRUCK ? -0.25f : 0;
    *head = add(rest, V(0, drop, 0));
    *torso = add(sc_scene(sc_figure_torso(f)), V(0, drop / 2, 0));
    *has_hand = state == SC_CROWD_CATCHING;
    *hand = add(add(add(rest, mul(fwd, 0.2f)), mul(side, -0.25f)), V(0, 0.35f, 0));
    // FanPose.torsoAxes.
    axes[0] = side, axes[1] = V(0, 1, 0), axes[2] = neg(fwd);
}

/// Shot.fan: a fan without a person of the package's, as a shirt, a head and a hand.
static void shot_fan(const sc_pinhole *cam, const sc_figure *f, int state, int figure, sc_shot *out) {
    sc_v3f head, torso, hand, axes[3];
    bool has_hand;
    fan_pose(f, state, &head, &torso, &has_hand, &hand, axes);
    shot_box(cam, SC_SHOT_PART_TORSO, torso, axes, V(LOOK_TORSO_X / 2, LOOK_TORSO_Y / 2, LOOK_TORSO_Z / 2), look_shirt(figure), 0, out);
    shot_ball(cam, SC_SHOT_PART_HEAD, head, LOOK_HEAD, look_skin, NAN, out);
    if (has_hand) {
        shot_ball(cam, SC_SHOT_PART_HAND, hand, LOOK_HAND, look_skin, NAN, out);
    }
}

// MARK: Field coverage

bool sc_stands_row(sc_vec3 point, const sc_stadium_parameters *p, int *row) {
    double dx = sc_fixed_to_double(point.x) - sc_fixed_to_double(p->stands.centre.x);
    double dz = sc_fixed_to_double(point.z) - sc_fixed_to_double(p->stands.centre.z);
    double radius = sqrt(dx * dx + dz * dz);
    if (!(radius >= sc_fixed_to_double(p->ride.pitcher.wall_radius))) {
        return false;
    }
    int r = 0;
    for (int k = 0; k < p->stands.row_count; k++) {
        if (radius >= sc_fixed_to_double(p->stands.rows[k].radius)) {
            r = k;
        }
    }
    *row = r;
    return true;
}

void sc_wear_pieces(const sc_turf_wear *wear, sc_v3f target, float radius, sc_paint worn, const sc_projector *p, sc_shot *out) {
    // SceneMapping.stadium(target): the scene's -z is the stadium's z.
    double centre_x = (double)target.x, centre_z = -(double)target.z;
    float half = (float)(SC_TURF_CELL / 2);
    int cap = wear->count;
    sc_turf_level *levels = cap > 0 ? malloc(sizeof(sc_turf_level) * (size_t)cap) : NULL;
    int n = levels ? imin(sc_turf_levels(wear, NULL, levels, cap), cap) : 0;
    const double tint[3] = {worn.r, worn.g, worn.b};
    for (int i = 0; i < n; i++) {
        sc_turf_cell cell = {levels[i].x, levels[i].z};
        double x, z;
        sc_turf_centre(cell, &x, &z);
        int stage = sc_turf_stage(levels[i].level);
        if (!(fabs(x - centre_x) < (double)radius) || !(fabs(z - centre_z) < (double)radius) || stage == 0) {
            continue;
        }
        sc_v3f mid = sc_scene_xyz(x, 0.012, z);
        const sc_v3f corners[4] = {V(-half, 0, -half), V(half, 0, -half), V(half, 0, half), V(-half, 0, half)};
        sc_v2f points[4];
        int k = 0;
        for (int c = 0; c < 4; c++) {
            k += sc_projector_point(p, add(mid, corners[c]), &points[k]);
        }
        if (k != 4) {
            continue;
        }
        double paint[3];
        sc_turf_paint(stage, tint, paint);
        set_points(sc_shot_add(out, SC_SHOT_PART_WEAR, sc_paint_make(paint[0], paint[1], paint[2]), 1, sc_projector_depth(p, mid) + 50), points, 4);
    }
    free(levels);
}

/// RideRig.seamPieces: Field r2's seams on the enlarged ball, on the hemisphere toward the camera, as broad arcs.
static void seam_pieces(const sc_cast_package *pkg, sc_v3f centre, const sc_projector *p, float depth, sc_shot *out) {
    sc_v3f toward = normalize(sub(p->camera.position, centre));
    fc_part parts[96];
    int n = sc_board_prop_parts_at(SC_BOARD_BASEBALL, (double)SC_LOOK_BASEBALL / 11.5, 1, false, parts, 96);
    for (int i = 0; i < n && i < 96; i++) {
        size_t len = strlen(parts[i].name);
        if (len == 0 || parts[i].name[len - 1] != '~') {
            continue;
        }
        sc_figure_part part = sc_figure_part_from(&parts[i], sc_prop_paint(&pkg->board, SC_BOARD_BASEBALL, parts[i].slot));
        if (!(dot(normalize(part.centre), toward) > 0.2f)) {
            continue;
        }
        sc_v2f outline[8];
        int k = sc_projector_ellipsoid(p, add(centre, part.centre), part.ax, part.ay, part.az, part.radii, 8, outline);
        if (k == 0) {
            continue;
        }
        set_points(sc_shot_add(out, SC_SHOT_PART_TRACE, part.paint, 1, depth - 0.002f), outline, k);
    }
}

/// RideRig.field: the same participants, teams, equipment, wear and ball as the world, through a press box camera;
/// `program` names the camera for the detail switches.
static void field(const sc_coverage_context *c, const sc_snapshot *s, const sc_pinhole *cam, int program, sc_shot *out) {
    sc_shot_clear(out);
    sc_projector p = sc_projector_make(cam);
    const sc_cast_package *pkg = c->shot.people ? c->shot.people->package : (c->field ? c->field->package : NULL);
    if (pkg && pkg->constructed_venue) {
        out->infield.camera = *cam;
        out->infield.rubber = sc_scene(c->shot.parameters->ride.pitcher.rubber);
    }
    if (c->feed_detail) {
        sc_feed_detail_begin(c->feed_detail, program);
    }
    // Sizes on the display's smaller rendition, in physical pixels (chapter 19, DD-K2).
    float display = SC_CREW_H * SC_DETAIL_FEED_SCALE;
    // FieldGeometry.adultHeight: the package's standing adult, 1.832 m without one.
    float height = pkg ? pkg->adult_height : 1.832f;
    for (int i = 0; c->field && i < c->field->count; i++) {
        if (!sc_field_is_visible(c->field, i, s)) {
            continue;
        }
        sc_athlete_state state = sc_field_state(c->field, i, s);
        sc_depiction person;
        sc_field_depiction(c->field, i, &state, &person);
        sc_frame frame = sc_field_frame(c->field, i, &state);
        if (out->infield.camera.fov_degrees > 0) {
            // Follow a fielder laterally but keep the shadow grounded through a leap.
            out->infield.contacts[out->infield.count++] = V(frame.origin.x, c->field->athletes[i].ground.y, frame.origin.z);
        }
        // The same number and cap device as the world, from the same band, judged on the display.
        float size = sc_detail_pixels(height, length(sub(frame.origin, cam->position)), cam->fov_degrees, display);
        bool legible = c->feed_detail ? sc_feed_detail_update(c->feed_detail, i, size, SC_DETAIL_FINE) : size >= SC_DETAIL_FINE;
        sc_figure_part kit[160];
        int nk = sc_field_equipment_parts(c->field, i, &person, kit, 160);
        if (legible) {
            nk += sc_field_marks_parts(c->field, i, &person, kit + nk, 160 - nk);
        }
        int first = out->count;
        sc_portrait_person(&person, &frame, &p, kit, nk, SC_SUBJECT_ATHLETE, out);
        for (int k = first; k < out->count; k++) {
            out->pieces[k].athlete = i;
        }
    }
    sc_wear_pieces(&c->shot.presenter->wear, cam->target, 14, pkg ? pkg->board.worn : sc_board_looks_default().worn, &p, out);
    // The world's ball: the core's, riding in the selected glove after a catch (chapter 25).
    sc_v3f ball = c->field ? sc_field_ball_position(c->field, s) : sc_scene(s->ride.pitcher.ball.pos);
    sc_paint leather = pkg ? pkg->board.ball : sc_board_looks_default().ball;
    float depth = length(sub(ball, cam->position)) - SC_LOOK_BASEBALL;
    shot_ball(cam, SC_SHOT_PART_GLOW, ball, SC_LOOK_BALL_GLOW, leather, depth + 0.001f, out);
    shot_ball(cam, SC_SHOT_PART_BALL, ball, SC_LOOK_BASEBALL, leather, depth, out);
    if (pkg && pkg->constructed_props) {
        // Broad seam arcs belong to the middle band; under it the ball keeps its silhouette alone.
        float size = sc_detail_pixels(2 * SC_LOOK_BASEBALL, length(sub(ball, cam->position)), cam->fov_degrees, display);
        bool seams = c->feed_detail ? sc_feed_detail_update(c->feed_detail, SC_FEED_BALL_SEAMS, size, SC_DETAIL_COARSE) : size >= SC_DETAIL_COARSE;
        if (seams) {
            seam_pieces(pkg, ball, &p, depth, out);
        }
    }
}

static void finish(const sc_coverage_context *c, sc_paint backdrop, sc_shot *out) {
    out->backdrop = backdrop;
    const sc_cast_package *pkg = c->shot.people ? c->shot.people->package : (c->field ? c->field->package : NULL);
    out->outline = pkg ? pkg->board.outline : 1;
    sc_shot_sort(out);
}

/// PortraitContext.depiction(_:snapshot:): a spectator as drawn at this tick, with the frame that places it.
static bool depicted(const sc_people *people, const sc_snapshot *s, int figure, sc_depiction *d, sc_frame *frame) {
    sc_person_key key;
    return sc_spectator_key(people, s, figure, &key) && sc_spectator_depiction(people, figure, &key, d) && sc_spectator_frame(people, figure, frame);
}

void sc_ball_shot(const sc_coverage_context *c, const sc_snapshot *s, sc_shot *out) {
    const sc_stadium_parameters *p = c->shot.parameters;
    sc_pinhole cam = sc_camera_crew_ball(s);
    field(c, s, &cam, 0, out);
    sc_vec3 pos = s->ride.pitcher.ball.pos;
    sc_v3f ball = sc_scene(pos);
    sc_paint backdrop = sc_look_field;
    int row;
    if (sc_stands_row(pos, p, &row)) {
        out->infield = (sc_infield_view){0};
        backdrop = sc_paint_lit(sc_look_tiers[imin(row, 2)], 0.8);
        sc_projector projector = sc_projector_make(&cam);
        const sc_people *people = c->shot.people;
        for (int k = 0; people && k < people->figure_count; k++) {
            const sc_figure *f = &people->figures[k];
            if (k >= s->crowd_count || !(length(sub(sc_scene(sc_figure_torso(f)), ball)) < 4)) {
                continue;
            }
            sc_depiction person;
            sc_frame frame;
            if (depicted(people, s, k, &person, &frame)) {
                sc_figure_part support[64];
                int ns = sc_portrait_support(people->package, &person, support, 64);
                sc_portrait_person(&person, &frame, &projector, support, ns, SC_SUBJECT_SPECTATOR, out);
            } else {
                shot_fan(&cam, f, s->crowd[k], k, out);
            }
        }
    } else {
        sc_v3f mound = sc_scene_xyz(SCENE_MOUND_X, 0, SCENE_MOUND_Z), plate = V(0, 0, 0);
        sc_v3f flat = V(ball.x, 0, ball.z);
        if (length(sub(flat, mound)) < SC_LOOK_DIRT_REACH || length(sub(flat, plate)) < SC_LOOK_DIRT_REACH) {
            backdrop = sc_look_dirt;
        }
    }
    finish(c, backdrop, out);
}

void sc_pitcher_shot(const sc_coverage_context *c, const sc_snapshot *s, sc_shot *out) {
    sc_pinhole cam = sc_camera_crew_pitcher(c->shot.parameters);
    field(c, s, &cam, 1, out);
    finish(c, sc_look_dirt, out);
}

void sc_infield_shot(const sc_coverage_context *c, const sc_snapshot *s, sc_shot *out) {
    int cut = sc_infield_cut_at(s->tick);
    sc_pinhole cam = sc_camera_crew_infield(cut, c->shot.parameters);
    field(c, s, &cam, 2 + cut, out);
    finish(c, sc_look_dirt, out);
}

bool sc_live_shot(const sc_coverage_context *c, const sc_snapshot *s, sc_shot *out) {
    switch (s->ride.pitcher.crew) {
    case SC_CREW_BALL: sc_ball_shot(c, s, out); return true;
    case SC_CREW_PITCHER: sc_pitcher_shot(c, s, out); return true;
    case SC_CREW_FAN: return sc_live_fan_shot(&c->shot, s, out);
    default: sc_shot_clear(out); return false;
    }
}
