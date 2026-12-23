// The board's coverage of the fans (stadium/shots.h): StadiumKit's Projector and PortraitDrawing
// (Figures/PortraitDrawing.swift), the crew's cameras (Model/Cameras.swift, Model/Portraits.swift), SupportArt's
// constructed chair (Figures/SupportArt.swift), ItemArt (Figures/DeliveryArt.swift), CollectibleArt and the close-ups'
// pieces (Model/Portraits.swift), Look and the crew shot (Model/CrewShot.swift), ported line by line, Float where the
// Swift uses Float and Double where it uses Double, in its order of operations.

#include "stadium/shots.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/collectible.h"
#include "stadium/places.h"
#include "stadium/features.h"
#include "stadium/shirt.h"
#include "stadium/stacked.h"

// Swift's Float.pi, which rounds toward zero (the library's FC_PI is the double rounded to nearest), and Double.pi.
#define FPI 3.14159250f
#define DPI 3.141592653589793

static inline sc_v3f V(float x, float y, float z) { return sc_v3f_make(x, y, z); }
static inline sc_v3f add(sc_v3f a, sc_v3f b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline sc_v3f sub(sc_v3f a, sc_v3f b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline sc_v3f mul(sc_v3f a, float k) { return V(a.x * k, a.y * k, a.z * k); }
static inline sc_v3f neg(sc_v3f a) { return V(-a.x, -a.y, -a.z); }
static inline float dot(sc_v3f a, sc_v3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline sc_v3f cross(sc_v3f a, sc_v3f b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float length(sc_v3f a) { return sqrtf(dot(a, a)); }
/// simd_normalize as the repository's Linux shim computes it: v / length(v).
static inline sc_v3f normalize(sc_v3f a) {
    float n = length(a);
    return V(a.x / n, a.y / n, a.z / n);
}
static inline sc_v3f v3(const float p[3]) { return V(p[0], p[1], p[2]); }
/// Swift's min and max: the second argument when it orders first.
static inline float fmin_s(float x, float y) { return y < x ? y : x; }
static inline float fmax_s(float x, float y) { return y >= x ? y : x; }
static inline double dmin_s(double x, double y) { return y < x ? y : x; }
static inline double dmax_s(double x, double y) { return y >= x ? y : x; }

/// RideRig.turn: Rodrigues' rotation about a unit axis, in the Swift's order.
static inline sc_v3f rodrigues(sc_v3f v, sc_v3f k, float a) {
    return add(add(mul(v, cosf(a)), mul(cross(k, v), sinf(a))), mul(mul(k, dot(k, v)), 1 - cosf(a)));
}

/// PersonFrame.world and .direction.
static inline sc_v3f world(const sc_frame *f, sc_v3f p) { return sc_frame_point(f, p); }
static inline sc_v3f direction(const sc_frame *f, sc_v3f d) {
    sc_frame axes = *f;
    axes.origin = V(0, 0, 0);
    return sc_frame_point(&axes, d);
}

// MARK: The picture

const char *const sc_shot_part_names[SC_SHOT_PARTS] = {
    "torso",  "head",  "hand", "doll",  "glow",   "dollHead", "thoughtBubble", "thoughtSymbol", "hotDog",    "ball",          "player", "playerHead", "cap",
    "legs",   "phone", "pupil", "mouth", "accessory", "limb",  "mark",          "seat",          "badge",     "neighbour", "neighbourFace", "wear",   "trace"};

bool sc_shot_part_flat(int part) {
    switch (part) {
    case SC_SHOT_PART_THOUGHT_BUBBLE:
    case SC_SHOT_PART_THOUGHT_SYMBOL:
    case SC_SHOT_PART_PUPIL:
    case SC_SHOT_PART_MOUTH:
    case SC_SHOT_PART_MARK:
    case SC_SHOT_PART_BADGE:
    case SC_SHOT_PART_NEIGHBOUR_FACE:
    case SC_SHOT_PART_WEAR:
        return true;
    default:
        return false;
    }
}

void sc_shot_init(sc_shot *s) {
    memset(s, 0, sizeof *s);
    s->outline = 1;
}

void sc_shot_free(sc_shot *s) {
    free(s->pieces);
    sc_shot_init(s);
}

void sc_shot_clear(sc_shot *s) {
    s->count = 0;
    s->infield = (sc_infield_view){0};
}

sc_shot_piece *sc_shot_add(sc_shot *s, int part, sc_paint paint, double light, float depth) {
    if (s->count == s->capacity) {
        int capacity = s->capacity ? s->capacity * 2 : 256;
        sc_shot_piece *grown = realloc(s->pieces, sizeof(sc_shot_piece) * (size_t)capacity);
        if (!grown) {
            return NULL;
        }
        s->pieces = grown;
        s->capacity = capacity;
    }
    sc_shot_piece *p = &s->pieces[s->count++];
    p->part = part;
    p->count = 0;
    p->radius = 0;
    p->paint = paint;
    p->light = light;
    p->depth = depth;
    p->athlete = -1;
    return p;
}

int sc_shot_count(const sc_shot *s, int part) {
    int n = 0;
    for (int i = 0; i < s->count; i++) {
        n += s->pieces[i].part == part;
    }
    return n;
}

/// `pieces.sorted { $0.depth > $1.depth }`: a merge sort, so pieces at the same depth keep their order, as Swift's
/// sort keeps them in practice.
void sc_shot_sort(sc_shot *s) {
    int n = s->count;
    if (n < 2) {
        return;
    }
    int *order = malloc(sizeof(int) * (size_t)n), *scratch = malloc(sizeof(int) * (size_t)n);
    sc_shot_piece *sorted = malloc(sizeof(sc_shot_piece) * (size_t)n);
    if (!order || !scratch || !sorted) {
        free(order), free(scratch), free(sorted);
        return;
    }
    for (int i = 0; i < n; i++) {
        order[i] = i;
    }
    for (int width = 1; width < n; width *= 2) {
        for (int lo = 0; lo < n; lo += 2 * width) {
            int mid = lo + width < n ? lo + width : n, hi = lo + 2 * width < n ? lo + 2 * width : n;
            int a = lo, b = mid, k = lo;
            while (a < mid && b < hi) {
                // Take the right run's piece only when it is strictly farther.
                scratch[k++] = s->pieces[order[b]].depth > s->pieces[order[a]].depth ? order[b++] : order[a++];
            }
            while (a < mid) {
                scratch[k++] = order[a++];
            }
            while (b < hi) {
                scratch[k++] = order[b++];
            }
        }
        int *swap = order;
        order = scratch, scratch = swap;
    }
    for (int i = 0; i < n; i++) {
        sorted[i] = s->pieces[order[i]];
    }
    memcpy(s->pieces, sorted, sizeof(sc_shot_piece) * (size_t)n);
    free(order), free(scratch), free(sorted);
}

static bool same_position(sc_v3f a, sc_v3f b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

bool sc_shot_equal(const sc_shot *a, const sc_shot *b) {
    const sc_infield_view *u = &a->infield, *v = &b->infield;
    if (u->camera.fov_degrees != v->camera.fov_degrees || !same_position(u->camera.position, v->camera.position) ||
        !same_position(u->camera.target, v->camera.target) || !same_position(u->rubber, v->rubber) || u->count != v->count) {
        return false;
    }
    for (int i = 0; i < u->count; i++) {
        if (!same_position(u->contacts[i], v->contacts[i])) {
            return false;
        }
    }
    if (a->count != b->count || !sc_paint_equal(a->backdrop, b->backdrop) || a->outline != b->outline) {
        return false;
    }
    for (int i = 0; i < a->count; i++) {
        const sc_shot_piece *p = &a->pieces[i], *q = &b->pieces[i];
        if (p->part != q->part || p->count != q->count || p->radius != q->radius || !sc_paint_equal(p->paint, q->paint) || p->light != q->light ||
            p->depth != q->depth || p->athlete != q->athlete) {
            return false;
        }
        for (int k = 0; k < p->count; k++) {
            if (p->points[k].x != q->points[k].x || p->points[k].y != q->points[k].y) {
                return false;
            }
        }
    }
    return true;
}

sc_paint sc_paint_lit(sc_paint p, double k) { return sc_paint_make(dmin_s(1, p.r * k), dmin_s(1, p.g * k), dmin_s(1, p.b * k)); }

/// A piece's points, at most SC_SHOT_POINTS of them.
static void set_points(sc_shot_piece *piece, const sc_v2f *points, int count) {
    if (!piece) {
        return;
    }
    piece->count = count < SC_SHOT_POINTS ? count : SC_SHOT_POINTS;
    memcpy(piece->points, points, sizeof(sc_v2f) * (size_t)piece->count);
}

// MARK: Projector

sc_projector sc_projector_make(const sc_pinhole *camera) {
    sc_projector p;
    p.camera = *camera;
    p.w = SC_CREW_W, p.h = SC_CREW_H;
    p.tan_half = (float)tan((double)camera->fov_degrees * DPI / 360);
    return p;
}

bool sc_projector_point(const sc_projector *p, sc_v3f q, sc_v2f *out) {
    float x, y;
    if (!sc_pinhole_project(&p->camera, q, p->w, p->h, &x, &y)) {
        return false;
    }
    out->x = x, out->y = y;
    return true;
}

float sc_projector_depth(const sc_projector *p, sc_v3f q) { return length(sub(q, p->camera.position)); }

int sc_projector_ellipsoid(const sc_projector *p, sc_v3f centre, sc_v3f ax, sc_v3f ay, sc_v3f az, sc_v3f radii, int segments, sc_v2f *out) {
    // In unit-sphere space the tangency is the circle u . eye = 1.
    sc_v3f eye = sub(p->camera.position, centre);
    sc_v3f local = V(dot(eye, ax) / radii.x, dot(eye, ay) / radii.y, dot(eye, az) / radii.z);
    float squared = dot(local, local);
    if (!(isfinite(squared) && squared > 1.0001f)) {
        return 0;
    }
    float root = sqrtf(squared);
    sc_v3f normal = V(local.x / root, local.y / root, local.z / root);
    sc_v3f reference = fabsf(normal.y) < 0.95f ? V(0, 1, 0) : V(1, 0, 0);
    sc_v3f s0 = normalize(cross(reference, normal));
    sc_v3f s1 = cross(normal, s0);
    sc_v3f circle = V(local.x / squared, local.y / squared, local.z / squared);
    float r = sqrtf(1 - 1 / squared);
    for (int i = 0; i < segments; i++) {
        float a = (float)i * 2 * FPI / (float)segments;
        sc_v3f u = add(circle, mul(add(mul(s0, cosf(a)), mul(s1, sinf(a))), r));
        sc_v3f w = add(add(add(centre, mul(ax, u.x * radii.x)), mul(ay, u.y * radii.y)), mul(az, u.z * radii.z));
        sc_v2f q;
        if (!sc_projector_point(p, w, &q) || !isfinite(q.x) || !isfinite(q.y)) {
            return 0;
        }
        out[i] = q;
    }
    return segments;
}

int sc_projector_box(const sc_projector *p, sc_v3f centre, sc_v3f ax, sc_v3f ay, sc_v3f az, sc_v3f radii, sc_box_face out[6]) {
    sc_v3f x = mul(ax, radii.x), y = mul(ay, radii.y), z = mul(az, radii.z);
    const sc_v3f faces[6][3] = {{x, y, z}, {neg(x), y, z}, {y, x, z}, {neg(y), x, z}, {z, x, y}, {neg(z), x, y}};
    int n = 0;
    for (int f = 0; f < 6; f++) {
        sc_v3f o = faces[f][0], u = faces[f][1], v = faces[f][2];
        sc_v3f mid = add(centre, o);
        sc_v3f normal = normalize(o);
        if (!(dot(normal, sub(p->camera.position, mid)) > 0)) {
            continue;
        }
        const sc_v3f corners[4] = {add(add(mid, u), v), add(sub(mid, u), v), sub(sub(mid, u), v), sub(add(mid, u), v)};
        int k = 0;
        for (int c = 0; c < 4; c++) {
            k += sc_projector_point(p, corners[c], &out[n].points[k]);
        }
        if (k != 4) {
            continue;
        }
        out[n].normal = normal;
        out[n].mid = mid;
        n++;
    }
    return n;
}

double sc_look_light(sc_v3f normal, sc_v3f toward_eye) { return 0.78 + 0.22 * (double)fmax_s(0, dot(normal, normalize(toward_eye))); }

// MARK: Cameras

double sc_camera_crew_focus(const sc_snapshot *s) {
    if (!s->ride.has_incident) {
        return 0;
    }
    return (double)sc_smoothstep((double)(s->tick - s->ride.incident.beep) / 90);
}

sc_pinhole sc_camera_crew_on(const sc_figure *f, double focus) {
    sc_ground c = sc_field_centre();
    double dx = sc_fixed_to_double(c.x) - sc_fixed_to_double(f->x), dz = sc_fixed_to_double(c.z) - sc_fixed_to_double(f->z);
    double length2 = dmax_s(0.001, sqrt(dx * dx + dz * dz));
    double away = 10 - 4 * dmin_s(1, dmax_s(0, focus));
    sc_pinhole camera;
    camera.position = sc_scene_xyz(sc_fixed_to_double(f->x) + dx / length2 * away, sc_fixed_to_double(f->head_y) + 0.2,
                                   sc_fixed_to_double(f->z) + dz / length2 * away);
    camera.target = sc_scene(sc_figure_head(f));
    camera.fov_degrees = 12;
    return camera;
}

static sc_pinhole thought_camera(const sc_figure *fan, double focus) {
    sc_pinhole camera = sc_camera_crew_on(fan, focus);
    camera.target = add(camera.target, V(0, 0.27f, 0));
    camera.fov_degrees = 16;
    return camera;
}

bool sc_camera_crew(const sc_snapshot *s, const sc_figure *figures, int figure_count, sc_pinhole *out) {
    if (!s->ride.has_incident || s->ride.incident.figure < 0 || s->ride.incident.figure >= figure_count) {
        return false;
    }
    *out = thought_camera(&figures[s->ride.incident.figure], sc_camera_crew_focus(s));
    return true;
}

bool sc_camera_crew_fan(const sc_snapshot *s, const sc_figure *figures, int figure_count, const sc_stadium_parameters *p, sc_pinhole *out) {
    const sc_interlude_snapshot *in = &s->ride.interlude;
    if (!in->has_on || in->on.fan < 0 || in->on.fan >= figure_count) {
        return false;
    }
    int turn = p->ride.interlude.turn_ticks;
    double focus = in->on.phase == SC_INTERLUDE_TURNING_IN ? (double)sc_smoothstep((double)in->on.k / (double)(turn > 1 ? turn : 1)) : 1;
    *out = sc_camera_crew_on(&figures[in->on.fan], focus);
    return true;
}

sc_pinhole sc_camera_portrait(const sc_pinhole *base, const sc_v3f *points, int count, float margin) {
    float worst = 0;
    for (int i = 0; i < count; i++) {
        float x, y;
        if (!sc_pinhole_project(base, points[i], SC_CREW_W, SC_CREW_H, &x, &y)) {
            continue;
        }
        float dx = fabsf(x - SC_CREW_W / 2) / (SC_CREW_W / 2 - margin);
        float dy = fabsf(y - SC_CREW_H / 2) / (SC_CREW_H / 2 - margin);
        worst = fmax_s(worst, fmax_s(dx, dy));
    }
    if (!(worst > 1)) {
        return *base;
    }
    sc_pinhole camera = *base;
    double half = (double)base->fov_degrees * DPI / 360;
    camera.fov_degrees = (float)(2 * atan(tan(half) * (double)fmin_s(worst * 1.02f, 3)) * 180 / DPI);
    return camera;
}

// MARK: PortraitDrawing

sc_figure_part sc_figure_part_from(const fc_part *p, sc_paint paint) {
    sc_figure_part f;
    memset(&f, 0, sizeof f);
    memcpy(f.name, p->name, sizeof p->name < sizeof f.name ? sizeof p->name : sizeof f.name);
    f.name[sizeof f.name - 1] = 0;
    f.shape = p->shape;
    f.centre = v3(p->centre), f.ax = v3(p->ax), f.ay = v3(p->ay), f.az = v3(p->az), f.radii = v3(p->radii);
    f.paint = paint;
    return f;
}

static bool named(const char *name, const char *const *names, int count) {
    for (int i = 0; i < count; i++) {
        if (strcmp(name, names[i]) == 0) {
            return true;
        }
    }
    return false;
}

#define NAMES(...) ((const char *const[]){__VA_ARGS__}), (int)(sizeof((const char *const[]){__VA_ARGS__}) / sizeof(const char *))

static int spectator_part(const char *name) {
    if (named(name, NAMES("head", "jaw"))) {
        return SC_SHOT_PART_HEAD;
    }
    if (named(name, NAMES("chest", "belly", "band", "stripe", "side-band", "collar"))) {
        return SC_SHOT_PART_TORSO;
    }
    if (named(name, NAMES("hand", "fingers", "thumb"))) {
        return SC_SHOT_PART_HAND;
    }
    // The shoulder's crown joins sleeve and chest without a line between them (chapter 23).
    if (strcmp(name, "shoulder") == 0) {
        return SC_SHOT_PART_TRACE;
    }
    if (strcmp(name, "pupil") == 0) {
        return SC_SHOT_PART_PUPIL;
    }
    // The nose and ears are features of their own on the head's one contour (chapter 21).
    if (named(name, NAMES("hair", "hair-back", "hair-bun", "hair-side", "hair-top", "cap", "cap-band", "cap-brim", "hat", "hat-brim", "headband",
                          "glasses", "scarf", "ear", "nose"))) {
        return SC_SHOT_PART_ACCESSORY;
    }
    if (named(name, NAMES("seat-pan", "seat-back", "seat-pedestal", "seat-foot", "seat-side", "seat-bracket", "seat-booster", "seat-step", "deck",
                          "wheelchair-seat", "wheelchair-back", "wheel", "hand-rim", "caster", "frame", "footplate"))) {
        return SC_SHOT_PART_SEAT;
    }
    return SC_SHOT_PART_LIMB;
}

int sc_portrait_part(const char *name, int subject) {
    size_t len = strlen(name);
    if (len && name[len - 1] == '~') {
        return SC_SHOT_PART_TRACE;
    }
    switch (subject) {
    case SC_SUBJECT_NEIGHBOUR:
        return strcmp(name, "pupil") == 0 ? SC_SHOT_PART_NEIGHBOUR_FACE : SC_SHOT_PART_NEIGHBOUR;
    case SC_SUBJECT_ATHLETE:
        if (named(name, NAMES("head", "jaw"))) {
            return SC_SHOT_PART_PLAYER_HEAD;
        }
        if (named(name, NAMES("chest", "belly", "band", "stripe", "side-band", "numeral", "collar"))) {
            return SC_SHOT_PART_PLAYER;
        }
        if (named(name, NAMES("cap", "cap-band", "cap-brim", "cap-device"))) {
            return SC_SHOT_PART_CAP;
        }
        if (named(name, NAMES("thigh", "shin", "foot", "pelvis", "hem", "sole"))) {
            return SC_SHOT_PART_LEGS;
        }
        if (strcmp(name, "shoulder") == 0) {
            return SC_SHOT_PART_TRACE;
        }
        if (strcmp(name, "pupil") == 0) {
            return SC_SHOT_PART_PUPIL;
        }
        if (named(name, NAMES("glove", "bat"))) {
            return SC_SHOT_PART_ACCESSORY;
        }
        return spectator_part(name);
    default:
        return spectator_part(name);
    }
}

/// PortraitDrawing.mergedForms: the jaw rounds out the head and the fingers taper from the palm, so the close-up keeps
/// one contour round the face and the hand (chapters 21, 23).
static const char *merged_owner(const char *name) {
    if (strcmp(name, "jaw") == 0) {
        return "head";
    }
    if (strcmp(name, "fingers") == 0) {
        return "hand";
    }
    return NULL;
}

static float turn2(sc_v2f o, sc_v2f a, sc_v2f b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); }

static int point_order(const void *pa, const void *pb) {
    const sc_v2f *a = pa, *b = pb;
    if (a->x < b->x || (a->x == b->x && a->y < b->y)) {
        return -1;
    }
    if (b->x < a->x || (b->x == a->x && b->y < a->y)) {
        return 1;
    }
    return 0;
}

int sc_portrait_hull(const sc_v2f *points, int count, sc_v2f *out) {
    sc_v2f *sorted = malloc(sizeof(sc_v2f) * (size_t)(count > 0 ? count : 1));
    sc_v2f *lower = malloc(sizeof(sc_v2f) * (size_t)(count > 0 ? count : 1)), *upper = malloc(sizeof(sc_v2f) * (size_t)(count > 0 ? count : 1));
    if (!sorted || !lower || !upper) {
        free(sorted), free(lower), free(upper);
        return 0;
    }
    if (count > 0) {
        memcpy(sorted, points, sizeof(sc_v2f) * (size_t)count);
    }
    // Equal points are the same point, so any sort gives the Swift's order.
    qsort(sorted, (size_t)count, sizeof(sc_v2f), point_order);
    if (count <= 2) {
        memcpy(out, sorted, sizeof(sc_v2f) * (size_t)count);
        free(sorted), free(lower), free(upper);
        return count;
    }
    int nl = 0, nu = 0;
    for (int i = 0; i < count; i++) {
        while (nl >= 2 && turn2(lower[nl - 2], lower[nl - 1], sorted[i]) <= 0) {
            nl--;
        }
        lower[nl++] = sorted[i];
    }
    for (int i = count - 1; i >= 0; i--) {
        while (nu >= 2 && turn2(upper[nu - 2], upper[nu - 1], sorted[i]) <= 0) {
            nu--;
        }
        upper[nu++] = sorted[i];
    }
    int n = 0;
    for (int i = 0; i < nl - 1; i++) {
        out[n++] = lower[i];
    }
    for (int i = 0; i < nu - 1; i++) {
        out[n++] = upper[i];
    }
    free(sorted), free(lower), free(upper);
    return n;
}

int sc_person_figure_parts(const sc_depiction *d, sc_figure_part *out, int cap) {
    fc_part parts[SC_DEPICTION_PARTS];
    int n = sc_depiction_parts(d, parts, SC_DEPICTION_PARTS, NULL), k = 0;
    for (int i = 0; i < n && i < SC_DEPICTION_PARTS && k < cap; i++) {
        fc_part shown[SC_FEATURE_PARTS];
        int count = d->person->stacked ? 1 : sc_field_features(d->person, parts + i, false, shown);
        for (int j = 0; j < count && k < cap; j++) {
            const fc_part *part = d->person->stacked ? parts + i : shown + j;
            int slot = part->slot >= 0 && part->slot < SC_PERSON_PAINTS ? part->slot : FC_PAINT_INK;
            const float *c = d->person->colours[slot];
            out[k++] = sc_figure_part_from(part, sc_paint_make(c[0], c[1], c[2]));
        }
    }
    return k;
}

/// SupportArt.block: an axis-aligned part.
static sc_figure_part block(const char *name, sc_v3f centre, sc_v3f radii, sc_paint paint, int shape) {
    sc_figure_part f;
    memset(&f, 0, sizeof f);
    strncpy(f.name, name, sizeof f.name - 1);
    f.shape = shape;
    f.centre = centre, f.ax = V(1, 0, 0), f.ay = V(0, 1, 0), f.az = V(0, 0, 1), f.radii = radii;
    f.paint = paint;
    return f;
}

int sc_constructed_chair(const sc_depiction *d, const sc_support_look *look, sc_figure_part *out, int cap) {
    sc_figure_part parts[8];
    int n = 0;
    float floor = -d->skeleton.seatHeight;
    const float standard = 0.5f;
    float pan_top = fmin_s(0, floor + standard);
    parts[n++] = block("seat-pan", V(0, pan_top - 0.025f, -0.04f), V(0.275f, 0.025f, 0.22f), look->cushion, 0);
    parts[n++] = block("seat-back", V(0, pan_top + 0.31f, 0.26f), V(0.265f, 0.2f, 0.02f), look->cushion, 0);
    float bracket_half = (pan_top + 0.2f - floor) / 2;
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        parts[n++] = block("seat-bracket", V(sx * 0.31f, floor + bracket_half, 0.02f), V(0.014f, bracket_half, 0.2f), look->frame, 1);
    }
    if (pan_top < -0.02f) {
        float lift = -pan_top;
        parts[n++] = block("seat-booster", V(0, pan_top + lift / 2, -0.02f), V(0.18f, lift / 2, 0.19f), look->cushion, 1);
        if (d->skeleton.seatHeight > 0.56f) {
            float step = d->skeleton.seatHeight - 0.46f;
            parts[n++] = block("seat-step", V(0, floor + step / 2, -0.42f), V(0.19f, step / 2, 0.13f), look->frame, 1);
        }
    }
    for (int i = 0; i < n && i < cap; i++) {
        out[i] = parts[i];
    }
    return n;
}

/// A SupportArt part (stadium/places.h's, its slot a support paint) in its look's paint.
static sc_paint support_paint(const sc_support_look *look, int slot) {
    switch (slot) {
    case SC_SUPPORT_FRAME:
        return look->frame;
    case SC_SUPPORT_CUSHION:
        return look->cushion;
    default:
        return look->tyre;
    }
}

int sc_portrait_support(const sc_cast_package *pkg, const sc_depiction *d, sc_figure_part *out, int cap) {
    const sc_board_looks *l = &pkg->board;
    if (!d->wheelchair && pkg->constructed_venue) {
        return sc_constructed_chair(d, &l->seat, out, cap);
    }
    const sc_support_look *look = d->wheelchair ? &l->wheelchair : &l->seat;
    fc_part parts[64];
    bool rounded = look->style == SC_STYLE_ROUNDED;
    int n = d->wheelchair ? sc_wheelchair_parts(&d->person->build, &d->skeleton, rounded, parts, NULL, 64)
                          : sc_chair_parts(&d->person->build, &d->skeleton, rounded, parts, NULL, 64);
    int k = 0;
    for (int i = 0; i < n && i < 64 && k < cap; i++) {
        out[k++] = sc_figure_part_from(&parts[i], support_paint(look, parts[i].slot));
    }
    return k;
}

/// Projector.box's visible faces as pieces, each lit by Look.light toward the camera, at its middle's depth less `bias`.
static void box_pieces(const sc_projector *p, int kind, sc_paint paint, sc_v3f c, sc_v3f ax, sc_v3f ay, sc_v3f az, sc_v3f radii, float bias,
                       sc_shot *out) {
    sc_box_face faces[6];
    int nf = sc_projector_box(p, c, ax, ay, az, radii, faces);
    for (int f = 0; f < nf; f++) {
        double light = sc_look_light(faces[f].normal, sub(p->camera.position, faces[f].mid));
        set_points(sc_shot_add(out, kind, paint, light, sc_projector_depth(p, faces[f].mid) - bias), faces[f].points, 4);
    }
}

/// FaceStrip.outline projected: the upper row then the lower reversed; false when a point does not project.
static int strip_outline(const fc_face_strip *strip, const sc_frame *frame, const sc_projector *p, sc_v2f *out) {
    int n = 0;
    for (int i = 0; i < strip->upperCount; i++) {
        if (!sc_projector_point(p, world(frame, v3(strip->upper[i])), &out[n])) {
            return 0;
        }
        n++;
    }
    for (int i = strip->lowerCount - 1; i >= 0; i--) {
        if (!sc_projector_point(p, world(frame, v3(strip->lower[i])), &out[n])) {
            return 0;
        }
        n++;
    }
    return n;
}

/// One outline around the shirt. Project only the camera-facing panels, so a visitor's two sides
/// stay separate and a home number never has a band behind it. The stable painter's order keeps
/// the patches on their own shirt without bringing them in front of a hand or prop.
static void portrait_shirt(const sc_depiction *d, const sc_frame *frame, const sc_projector *p, const sc_figure_part *chest,
                           int kind, sc_shot *out) {
    const sc_person *person = d->person;
    sc_shirt shirt = sc_shirt_make(&person->build, false);
    sc_v3f hip = world(frame, v3(d->skeleton.hip));
    sc_v3f x = direction(frame, chest->ax), y = direction(frame, chest->ay), z = direction(frame, chest->az);
    enum { SIDES = SC_SHIRT_SIDES, CAP = SC_SHIRT_RINGS * SIDES };
    _Static_assert(2 * (SIDES + 1) <= SC_SHOT_POINTS, "a full row fits one portrait patch");
    sc_v2f points[CAP], hull[CAP];
    for (int r = 0; r < shirt.count; r++) {
        for (int i = 0; i < SIDES; i++) {
            float q[3];
            sc_shirt_vertex(&shirt, r, i, q, NULL);
            sc_v3f at = add(hip, add(mul(x, q[0]), add(mul(y, q[1]), mul(z, q[2]))));
            if (!sc_projector_point(p, at, &points[r * SIDES + i])) {
                return;
            }
        }
    }
    float depth = sc_projector_depth(p, world(frame, chest->centre)) - 0.6f * fmaxf(chest->radii.x, chest->radii.z);
    const float *rgb = person->colours[FC_PAINT_SHIRT], *trim = person->colours[FC_PAINT_ACCENT];
    int outline = sc_portrait_hull(points, shirt.count * SIDES, hull);
    set_points(sc_shot_add(out, kind, sc_paint_make(rgb[0], rgb[1], rgb[2]), 1, depth), hull, outline);

    // Trace each visible run along the lower edge and back along the upper edge. A convex hull
    // here would bridge the gap between stripes in a high shot or across a player's back.
    sc_paint accent = sc_paint_make(trim[0], trim[1], trim[2]);
    for (int r = 0; r + 1 < shirt.count; r++) {
        const sc_v2f *lo = points + r * SIDES, *hi = lo + SIDES;
        bool visible[SIDES];
        int start = 0;
        for (int i = 0; i < SIDES; i++) {
            visible[i] = sc_shirt_accent(&shirt, person->look.pattern, r, i) &&
                         turn2(lo[i], hi[i], lo[(i + 1) % SIDES]) < 0;
            if (!visible[i]) {
                start = i + 1;
            }
        }
        for (int i = start; i < start + SIDES;) {
            if (!visible[i % SIDES]) {
                i++;
                continue;
            }
            int first = i;
            while (i < start + SIDES && visible[i % SIDES]) {
                i++;
            }
            sc_v2f patch[2 * (SIDES + 1)];
            int n = i - first + 1;
            for (int j = 0; j < n; j++) {
                patch[j] = lo[(first + j) % SIDES];
                patch[n + j] = hi[(i - j) % SIDES];
            }
            set_points(sc_shot_add(out, SC_SHOT_PART_TRACE, accent, 1, depth), patch, 2 * n);
        }
    }
}

void sc_portrait_person(const sc_depiction *d, const sc_frame *frame, const sc_projector *p, const sc_figure_part *support, int support_count,
                        int subject, sc_shot *out) {
    sc_figure_part all[SC_DEPICTION_PARTS + 64];
    int n = sc_person_figure_parts(d, all, SC_DEPICTION_PARTS);
    for (int i = 0; i < support_count && n < SC_DEPICTION_PARTS + 64; i++) {
        all[n++] = support[i];
    }
    // Each merged form joins the nearest earlier ellipsoid it belongs to.
    int owner_of[SC_DEPICTION_PARTS + 64];
    for (int i = 0; i < n; i++) {
        owner_of[i] = -1;
        const char *owner = all[i].shape == 0 ? merged_owner(all[i].name) : NULL;
        for (int j = i - 1; owner && j >= 0; j--) {
            if (strcmp(all[j].name, owner) == 0 && all[j].shape == 0) {
                owner_of[i] = j;
                break;
            }
        }
    }
    for (int i = 0; i < n; i++) {
        if (owner_of[i] >= 0) {
            continue;
        }
        const sc_figure_part *part = &all[i];
        sc_v3f c = world(frame, part->centre);
        sc_v3f ax = direction(frame, part->ax), ay = direction(frame, part->ay), az = direction(frame, part->az);
        int kind = sc_portrait_part(part->name, subject);
        if (!d->person->stacked && sc_shirt_part(part->name)) {
            if (strcmp(part->name, "chest") == 0) {
                portrait_shirt(d, frame, p, part, kind, out);
            }
            continue;
        }
        if (part->shape == 0) {
            sc_v2f outline[SC_SHOT_POINTS];
            int count = sc_projector_ellipsoid(p, c, ax, ay, az, part->radii, 18, outline);
            if (count == 0) {
                continue;
            }
            for (int e = i + 1; e < n; e++) {
                if (owner_of[e] != i) {
                    continue;
                }
                const sc_figure_part *extra = &all[e];
                sc_v2f both[SC_SHOT_POINTS + 18], more[18];
                int m = sc_projector_ellipsoid(p, world(frame, extra->centre), direction(frame, extra->ax), direction(frame, extra->ay),
                                               direction(frame, extra->az), extra->radii, 18, more);
                if (m == 0) {
                    continue;
                }
                memcpy(both, outline, sizeof(sc_v2f) * (size_t)count);
                memcpy(both + count, more, sizeof(sc_v2f) * (size_t)m);
                sc_v2f hull[SC_SHOT_POINTS + 18];
                int h = sc_portrait_hull(both, count + m, hull);
                count = h < SC_SHOT_POINTS ? h : SC_SHOT_POINTS;
                memcpy(outline, hull, sizeof(sc_v2f) * (size_t)count);
            }
            float reach = fmax_s(part->radii.x, fmax_s(part->radii.y, part->radii.z));
            float bias = kind == SC_SHOT_PART_PUPIL || kind == SC_SHOT_PART_NEIGHBOUR_FACE ? 0.02f : 0;
            set_points(sc_shot_add(out, kind, part->paint, 1, sc_projector_depth(p, c) - reach * 0.6f - bias), outline, count);
        } else {
            float bias = kind == SC_SHOT_PART_PUPIL || kind == SC_SHOT_PART_NEIGHBOUR_FACE ? 0.02f : 0;
            box_pieces(p, kind, part->paint, c, ax, ay, az, part->radii, bias, out);
        }
    }
    fc_face_strip strips[4];
    int ns = sc_person_mouth(d->person, &d->skeleton, d->state.signal, strips, 4);
    for (int i = 0; i < ns && i < 4; i++) {
        sc_v2f points[FC_STRIP_POINTS * 2];
        int count = strip_outline(&strips[i], frame, p, points);
        if (count == 0 || count != strips[i].upperCount + strips[i].lowerCount || strips[i].upperCount == 0) {
            continue;
        }
        int slot = strips[i].paint >= 0 && strips[i].paint < SC_PERSON_PAINTS ? strips[i].paint : FC_PAINT_INK;
        const float *rgb = d->person->colours[slot];
        float depth = sc_projector_depth(p, world(frame, v3(strips[i].upper[0]))) - 0.03f;
        set_points(sc_shot_add(out, subject == SC_SUBJECT_NEIGHBOUR ? SC_SHOT_PART_NEIGHBOUR_FACE : SC_SHOT_PART_MOUTH, sc_paint_make(rgb[0], rgb[1], rgb[2]),
                               1, depth),
                   points, count);
    }
}

void sc_portrait_marks(const sc_mark *marks, int count, const sc_depiction *d, const sc_frame *frame, const sc_mark_style *style,
                       const sc_projector *p, sc_shot *out) {
    sc_mark arranged[SC_RESIDUE_MAX_MARKS * 2];
    int n = sc_mark_arranged(style, marks, count, arranged, SC_RESIDUE_MAX_MARKS * 2);
    fc_part parts[SC_DEPICTION_PARTS];
    int pn = sc_depiction_parts(d, parts, SC_DEPICTION_PARTS, NULL);
    for (int i = 0; i < n; i++) {
        sc_frame place;
        if (!sc_figure_mark(&arranged[i], d, parts, pn, &place)) {
            continue;
        }
        sc_v2f outline[SC_MARK_OUTLINE], points[SC_MARK_OUTLINE];
        int k = sc_mark_outline(style, &arranged[i], outline), m = 0;
        sc_v3f local[SC_MARK_OUTLINE];
        for (int j = 0; j < k; j++) {
            local[j] = add(add(place.origin, mul(place.x, outline[j].x)), mul(place.y, outline[j].y));
        }
        sc_drape_mark(d, arranged[i].region, local, k, NULL, false);
        for (int j = 0; j < k; j++) {
            m += sc_projector_point(p, world(frame, local[j]), &points[m]);
        }
        if (m != k) {
            continue;
        }
        float depth = sc_projector_depth(p, world(frame, place.origin)) - 0.025f;
        set_points(sc_shot_add(out, SC_SHOT_PART_MARK, sc_mark_paint(style, arranged[i].condiment), 1, depth), points, k);
    }
}

// MARK: Food and the collectible

/// A part of a constructed prop, painted by slot from the package (FieldGeometry.propParts).
static int prop_figure_parts(const sc_cast_package *pkg, int board_prop, bool lit, sc_figure_part *out, int cap) {
    fc_part parts[96];
    int n = sc_board_prop_parts(board_prop, lit, parts, 96), k = 0;
    for (int i = 0; i < n && i < 96 && k < cap; i++) {
        out[k++] = sc_figure_part_from(&parts[i], sc_prop_paint(&pkg->board, board_prop, parts[i].slot));
    }
    return k;
}

int sc_item_parts(const sc_cast_package *pkg, int item, sc_figure_part *out, int cap) {
    const sc_board_looks *l = &pkg->board;
    if (pkg->constructed_props) {
        int prop = item == SC_ITEM_BUN ? SC_BOARD_BUN : item == SC_ITEM_MUSTARD ? SC_BOARD_MUSTARD : SC_BOARD_HOT_DOG;
        int n = prop_figure_parts(pkg, prop, false, out, cap);
        if (n > 0) {
            return n;
        }
    }
    int shape = l->item_style == SC_STYLE_ROUNDED ? 0 : 1;
    sc_figure_part parts[4];
    int n = 0;
    if (item != SC_ITEM_BUN && item != SC_ITEM_MUSTARD) {
        parts[n++] = block("bun", V(0, -0.012f, 0.03f), V(0.15f, 0.04f, 0.035f), l->bun, shape);
        parts[n++] = block("bun", V(0, -0.012f, -0.03f), V(0.15f, 0.04f, 0.035f), l->bun, shape);
        parts[n++] = block("filling", V(0, 0.02f, 0), V(0.17f, 0.028f, 0.028f), l->filling, shape);
        parts[n++] = block("stripe", V(0, 0.047f, 0), V(0.12f, 0.006f, 0.012f), l->stripe, shape);
    } else if (item == SC_ITEM_BUN) {
        parts[n++] = block("bun", V(0, 0, 0), V(0.15f, 0.05f, 0.07f), l->bun, shape);
    } else {
        parts[n++] = block("bottle", V(0, 0, 0), V(0.04f, 0.09f, 0.04f), l->stripe, shape);
        parts[n++] = block("cap", V(0, 0.11f, 0), V(0.02f, 0.03f, 0.02f), l->filling, shape);
    }
    for (int i = 0; i < n && i < cap; i++) {
        out[i] = parts[i];
    }
    return n;
}

/// CollectibleArt.turned: about the pivot by `a` about the back axis, the head leaning toward a shoulder.
static sc_v3f turned(sc_v3f p, sc_v3f pivot, float a) {
    sc_v3f d = sub(p, pivot);
    float c = cosf(a), s = sinf(a);
    return add(pivot, V(d.x * c - d.y * s, d.x * s + d.y * c, d.z));
}

static void add_part(sc_collectible_model *m, sc_figure_part part) {
    if (m->count < SC_COLLECTIBLE_PARTS) {
        m->parts[m->count++] = part;
    }
}

static sc_figure_part placed(const char *name, int shape, sc_v3f c, sc_v3f ax, sc_v3f ay, sc_v3f az, sc_v3f r, sc_paint paint) {
    sc_figure_part f = block(name, c, r, paint, shape);
    f.ax = ax, f.ay = ay, f.az = az;
    return f;
}

/// CollectibleArt.pivot: the top of the constructed scorekeeper's collar, the base of the neck otherwise.
static sc_v3f collectible_pivot(const sc_figure_part *body, int count) {
    float top = 0;
    bool collar = false;
    for (int i = 0; i < count; i++) {
        if (strcmp(body[i].name, "doll-collar") == 0) {
            float t = body[i].centre.y + body[i].radii.y;
            top = !collar || t > top ? t : top;
            collar = true;
        }
    }
    return collar ? V(0, top, 0) : V(0, 0.15f, 0);
}

/// A mouth strip on the collectible's face from FaceArt's shape, through `face`.
static void collectible_mouth(sc_collectible_model *m, const sc_mouth_shape *shape, float shift, float lift, sc_paint paint,
                              sc_v3f (*face)(const void *, float, float, float), const void *frame) {
    if (m->strip_count >= SC_COLLECTIBLE_STRIPS) {
        return;
    }
    fc_face_strip *strip = &m->strips[m->strip_count];
    memset(strip, 0, sizeof *strip);
    snprintf(strip->name, sizeof strip->name, "%s", shape->fill == FC_PAINT_TONGUE ? "tongue" : "mouth");
    strip->paint = shape->fill;
    strip->upperCount = shape->upper_count, strip->lowerCount = shape->lower_count;
    for (int k = 0; k < shape->upper_count; k++) {
        sc_v3f q = face(frame, shape->upper[k][0], shape->upper[k][1] + shift, lift);
        strip->upper[k][0] = q.x, strip->upper[k][1] = q.y, strip->upper[k][2] = q.z;
    }
    for (int k = 0; k < shape->lower_count; k++) {
        sc_v3f q = face(frame, shape->lower[k][0], shape->lower[k][1] + shift, lift);
        strip->lower[k][0] = q.x, strip->lower[k][1] = q.y, strip->lower[k][2] = q.z;
    }
    m->strip_paints[m->strip_count++] = paint;
}

/// The Revision 1 miniature's face frame: its head, the turned axes, whether the face curves.
typedef struct miniature_face {
    sc_v3f centre, hx, hy, z;
    float r;
    bool rounded;
} miniature_face;

static sc_v3f miniature_point(const void *frame, float u, float v, float lift) {
    const miniature_face *f = frame;
    float depth = f->rounded ? sqrtf(fmax_s(0, 1 - u * u - v * v)) : 1;
    return sub(add(add(f->centre, mul(f->hx, u * f->r)), mul(f->hy, v * f->r)), mul(f->z, depth * f->r + lift));
}

/// CollectibleArt.model (Revision 1): a pedestal, a body, a neck and a head with its cap, the face on the head; the
/// cue lights the head.
static void collectible_model(const sc_board_looks *l, int signal, float tilt, bool lit, sc_collectible_model *out) {
    bool rounded = l->collectible_style == SC_STYLE_ROUNDED;
    int shape = rounded ? 0 : 1;
    const sc_v3f x = V(1, 0, 0), y = V(0, 1, 0), z = V(0, 0, 1), zero = V(0, 0, 0);
    sc_v3f pivot = collectible_pivot(NULL, 0);
    sc_v3f hx = turned(x, zero, tilt), hy = turned(y, zero, tilt);
    sc_v3f head_centre = turned(V(0, 0.25f, 0), pivot, tilt);
    const float r = 0.085f;
    add_part(out, placed("doll-base", shape, V(0, 0.02f, 0), x, y, z, V(0.07f, 0.02f, 0.07f), l->collectible_cap));
    add_part(out, placed("doll-body", shape, V(0, 0.11f, 0), x, y, z, V(0.05f, 0.075f, 0.04f), l->collectible_body));
    add_part(out, placed("doll-neck", shape, turned(V(0, 0.18f, 0), pivot, tilt), hx, hy, z, V(0.012f, 0.03f, 0.012f), l->collectible_head));
    if (lit) {
        add_part(out, placed("doll-glow", 0, add(head_centre, V(0, 0, 0.02f)), x, y, z, V(r * 1.7f, r * 1.7f, r * 1.7f), l->collectible_lit));
    }
    add_part(out, placed("doll-head", shape, head_centre, hx, hy, z, V(r, r, r), lit ? l->collectible_lit : l->collectible_head));
    add_part(out, placed("doll-cap", shape, add(add(head_centre, mul(hy, r * 0.55f)), mul(z, r * 0.1f)), hx, hy, z, V(r * 1.02f, r * 0.5f, r * 1.02f),
                         l->collectible_cap));
    miniature_face face = {head_centre, hx, hy, z, r, rounded};
    const sc_paint ink = sc_paint_make(0.06, 0.06, 0.08);
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        add_part(out, placed("pupil", shape, miniature_point(&face, sx * 0.36f, 0.12f, 0), hx, hy, z, V(0.075f * r * 2, 0.094f * r * 2, 0.03f * r * 2), ink));
    }
    // CollectibleArt.mouthShift: Field's mouths sit on one face point whatever the signal (chapter 22).
    float shift = rounded ? fc_figure_mouth_shift(signal) : 0;
    sc_mouth_shape mouths[2];
    int n = sc_face_art_mouths(signal, rounded, mouths);
    for (int i = 0; i < n && i < 2; i++) {
        float lift = mouths[i].fill == FC_PAINT_TONGUE ? 0.003f : 0.002f;
        sc_paint paint = mouths[i].fill == FC_PAINT_TONGUE ? sc_paint_make(0.88, 0.38, 0.48)
                                                           : (mouths[i].fill == FC_PAINT_OPEN ? sc_paint_make(0.36, 0.1, 0.1) : ink);
        collectible_mouth(out, &mouths[i], shift, lift, paint, miniature_point, &face);
    }
}

/// The constructed scorekeeper's face frame: its skull's centre and radii, the turned axes.
typedef struct scorekeeper_face {
    sc_v3f centre, hx, hy, z, r;
} scorekeeper_face;

static sc_v3f scorekeeper_point(const void *frame, float u, float v, float lift) {
    const scorekeeper_face *f = frame;
    float depth = sqrtf(fmax_s(0, 1 - u * u - v * v));
    return sub(add(add(f->centre, mul(f->hx, u * f->r.x)), mul(f->hy, v * f->r.y)), mul(f->z, depth * f->r.z + lift));
}

static sc_figure_part turned_part(sc_figure_part part, sc_v3f pivot, float tilt) {
    const sc_v3f zero = V(0, 0, 0);
    part.centre = turned(part.centre, pivot, tilt);
    part.ax = turned(part.ax, zero, tilt), part.ay = turned(part.ay, zero, tilt), part.az = turned(part.az, zero, tilt);
    return part;
}

/// CollectibleArt.constructedModel: Field r2's scorekeeper from the library (chapter 18). The body stays with the
/// pedestal (its rim lit or not); the visible neck, the head, face, hair and cap turn together about the collar; the
/// eyes and mouth sit on its "doll-head" part, and the head keeps its own colours when lit.
static void constructed_model(const sc_figure_part *body, int nb, const sc_figure_part *head, int nh, sc_paint lit_paint, int signal, float tilt,
                              bool lit, sc_collectible_model *out) {
    sc_v3f pivot = collectible_pivot(body, nb);
    for (int i = 0; i < nb; i++) {
        add_part(out, strcmp(body[i].name, "doll-neck") == 0 ? turned_part(body[i], pivot, tilt) : body[i]);
    }
    const sc_figure_part *skull = NULL;
    for (int i = 0; i < nh && !skull; i++) {
        skull = strcmp(head[i].name, "doll-head") == 0 ? &head[i] : NULL;
    }
    if (!skull) {
        return;
    }
    const sc_v3f x = V(1, 0, 0), y = V(0, 1, 0), z = V(0, 0, 1), zero = V(0, 0, 0);
    sc_v3f hx = turned(x, zero, tilt), hy = turned(y, zero, tilt);
    sc_v3f centre = turned(skull->centre, pivot, tilt);
    sc_v3f r = skull->radii;
    if (lit) {
        add_part(out, placed("doll-glow", 0, add(centre, V(0, 0, 0.02f)), hx, hy, z, V(r.y * 1.7f, r.y * 1.7f, r.y * 1.7f), lit_paint));
    }
    for (int i = 0; i < nh; i++) {
        add_part(out, turned_part(head[i], pivot, tilt));
    }
    scorekeeper_face face = {centre, hx, hy, z, r};
    const sc_paint ink = sc_paint_make(0.06, 0.06, 0.08);
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        add_part(out, placed("pupil", 0, scorekeeper_point(&face, sx * 0.36f, 0.12f, 0), hx, hy, z, V(0.075f * r.x * 2, 0.094f * r.x * 2, 0.03f * r.x * 2),
                             ink));
    }
    float shift = fc_figure_mouth_shift(signal);
    sc_mouth_shape mouths[2];
    int n = sc_face_art_mouths(signal, true, mouths);
    for (int i = 0; i < n && i < 2; i++) {
        float lift = mouths[i].fill == FC_PAINT_TONGUE ? 0.003f : 0.002f;
        sc_paint paint = mouths[i].fill == FC_PAINT_TONGUE ? sc_paint_make(0.88, 0.38, 0.48)
                                                           : (mouths[i].fill == FC_PAINT_OPEN ? sc_paint_make(0.36, 0.1, 0.1) : ink);
        collectible_mouth(out, &mouths[i], shift, lift, paint, scorekeeper_point, &face);
    }
}

void sc_collectible_model_make(const sc_cast_package *pkg, int signal, float tilt, bool lit, sc_collectible_model *out) {
    memset(out, 0, sizeof *out);
    if (!pkg->constructed_props) {
        collectible_model(&pkg->board, signal, tilt, lit, out);
        return;
    }
    // CollectibleArt.constructed: the body (its rim lit or not) and the head from the library.
    sc_figure_part *body = malloc(sizeof(sc_figure_part) * 2 * SC_COLLECTIBLE_PARTS);
    if (!body) {
        return;
    }
    sc_figure_part *head = body + SC_COLLECTIBLE_PARTS;
    int nb = prop_figure_parts(pkg, SC_BOARD_COLLECTIBLE_BODY, lit, body, SC_COLLECTIBLE_PARTS);
    int nh = prop_figure_parts(pkg, SC_BOARD_COLLECTIBLE_HEAD, false, head, SC_COLLECTIBLE_PARTS);
    constructed_model(body, nb, head, nh, pkg->board.collectible_lit, signal, tilt, lit, out);
    free(body);
}

// MARK: The close-ups' pieces

const sc_paint sc_look_tiers[3] = {{0.15, 0.35, 0.55}, {0.2, 0.42, 0.62}, {0.25, 0.5, 0.7}};
const sc_paint sc_look_garden_seat = {0.95, 0.55, 0.1}, sc_look_wall = {0.35, 0.35, 0.35};
const float sc_look_phone_box[3] = {0.08f, 0.16f, 0.012f};

sc_paint sc_shot_backdrop(const sc_stadium_parameters *p, int figure) {
    int seats = p->stands.seats;
    int row = figure / (seats > 1 ? seats : 1);
    bool garden = sc_garden_contains(&p->ride.garden, figure, seats);
    sc_paint base = row + 1 < 3 ? (garden ? sc_look_garden_seat : sc_look_tiers[row + 1]) : sc_look_wall;
    return sc_paint_lit(base, 0.8);
}

// Its first pass measures the cloud's sides, its second draws it.
void sc_cloud_pieces(const sc_thought_frame *frame, sc_v3f anchor, const sc_cast_package *pkg, const sc_projector *p, sc_shot *out) {
    sc_thought_key key = sc_thought_key_of(frame);
    sc_v3f right, up;
    sc_ride_billboard(anchor, p->camera.position, &right, &up);
    sc_thought_shape shapes[SC_THOUGHT_SHAPES];
    int n = sc_thought_shapes(key, pkg->thought_style, &pkg->thought, 0, shapes);
    for (int pass = 0; pass < 2; pass++) {
        float lo = INFINITY, hi = -INFINITY;
        for (int layer = 0; layer < n; layer++) {
            const sc_thought_shape *shape = &shapes[layer];
            sc_v2f corners[SC_THOUGHT_POINTS];
            int k = 0;
            for (int i = 0; i < shape->count; i++) {
                sc_v3f q = add(add(anchor, mul(right, shape->points[i].x)), mul(up, shape->points[i].y));
                k += sc_projector_point(p, q, &corners[k]);
            }
            if (k != shape->count) {
                continue;
            }
            int part = shape->layer == SC_THOUGHT_BUBBLE ? SC_SHOT_PART_THOUGHT_BUBBLE : SC_SHOT_PART_THOUGHT_SYMBOL;
            if (pass == 1) {
                float depth = sc_projector_depth(p, anchor) - 0.3f - (float)layer * 0.0001f;
                set_points(sc_shot_add(out, part, shape->paint, 1, depth), corners, k);
                continue;
            }
            for (int i = 0; part == SC_SHOT_PART_THOUGHT_BUBBLE && i < k; i++) {
                lo = corners[i].x < lo ? corners[i].x : lo;
                hi = corners[i].x > hi ? corners[i].x : hi;
            }
        }
        if (pass == 1 || !(lo <= hi)) {
            continue;
        }
        sc_v2f a = {0, 0}, b = {0, 0};
        bool ha = sc_projector_point(p, add(anchor, right), &a), hb = sc_projector_point(p, anchor, &b);
        float metres_per_point = 1 / fmax_s(1e-3f, (ha ? a.x : 0) - (hb ? b.x : 0));
        float shift = 0;
        if (hi > SC_CREW_W - 4) {
            shift = -(hi - (SC_CREW_W - 4)) * metres_per_point;
        }
        if (lo < 4) {
            shift = (4 - lo) * metres_per_point;
        }
        if (shift != 0) {
            n = sc_thought_shapes(key, pkg->thought_style, &pkg->thought, shift, shapes);
        }
    }
}

/// RideRig.itemPieces: one food unit at its placement.
static void item_pieces(const sc_frame *placement, const sc_figure_part *parts, int n, const sc_projector *p, sc_shot *out) {
    for (int i = 0; i < n; i++) {
        const sc_figure_part *part = &parts[i];
        // turn(v) = ax v.x + ay v.y + az v.z
        sc_v3f c = add(placement->origin, add(add(mul(placement->x, part->centre.x), mul(placement->y, part->centre.y)), mul(placement->z, part->centre.z)));
        sc_v3f ax = add(add(mul(placement->x, part->ax.x), mul(placement->y, part->ax.y)), mul(placement->z, part->ax.z));
        sc_v3f ay = add(add(mul(placement->x, part->ay.x), mul(placement->y, part->ay.y)), mul(placement->z, part->ay.z));
        sc_v3f az = add(add(mul(placement->x, part->az.x), mul(placement->y, part->az.y)), mul(placement->z, part->az.z));
        // Chain links (the sausage, the mustard ribbon) read as one form, so they carry no outline of their own.
        size_t len = strlen(part->name);
        int kind = len > 0 && part->name[len - 1] == '~' ? SC_SHOT_PART_TRACE : SC_SHOT_PART_HOT_DOG;
        if (part->shape == 0) {
            sc_v2f outline[14];
            int k = sc_projector_ellipsoid(p, c, ax, ay, az, part->radii, 14, outline);
            if (k > 0) {
                set_points(sc_shot_add(out, kind, part->paint, 1, sc_projector_depth(p, c) - 0.05f), outline, k);
            }
            continue;
        }
        box_pieces(p, kind, part->paint, c, ax, ay, az, part->radii, 0, out);
    }
}

/// RideRig.deliveryPieces: every visible delivery piece through a camera, in flight, resting, held or falling.
static void delivery_pieces(const sc_shot_context *c, const sc_snapshot *s, const sc_projector *p, sc_shot *out) {
    const sc_presenter *pr = c->presenter;
    const sc_cast_package *pkg = c->people->package;
    for (int k = 0; k < pr->delivery_count; k++) {
        const sc_delivery *d = &pr->deliveries[k];
        sc_figure_part parts[96];
        int np = sc_item_parts(pkg, d->item, parts, 96);
        sc_piece_placement places[SC_DELIVERY_PIECES];
        int n = sc_people_delivery(c->people, pr, s, d, c->reduced_motion, places, SC_DELIVERY_PIECES);
        for (int i = 0; i < n; i++) {
            item_pieces(&places[i].frame, parts, np, p, out);
        }
    }
}

/// RideRig.collectiblePieces: the held collectible with the world's tilt and its holder's signal (chapter 26).
static void collectible_pieces(const sc_shot_context *c, const sc_depiction *person, const sc_frame *placed_frame, const sc_snapshot *s,
                               const sc_projector *p, sc_shot *out) {
    sc_anchors a;
    sc_depiction_anchors(person, &a);
    sc_v3f base = sc_collectible_base(&a, placed_frame);
    const sc_incident *doll = sc_ride_crew_doll(s);
    int lift = doll ? doll->beep : s->tick;
    float tilt = c->reduced_motion ? 0 : sc_collectible_tilt(s->tick - lift);
    bool lit = s->ride.lit || (c->reduced_motion && sc_ride_live(s) != NULL);
    sc_collectible_model *model = malloc(sizeof *model);
    if (!model) {
        return;
    }
    sc_collectible_model_make(c->people->package, person->state.signal, tilt, lit, model);
    sc_frame frame = *placed_frame;
    frame.origin = base;
    sc_v3f forward;
    sc_v3f right_axis, up_axis;
    sc_pinhole_basis(&p->camera, &forward, &right_axis, &up_axis);
    for (int i = 0; i < model->count; i++) {
        const sc_figure_part *part = &model->parts[i];
        sc_v3f w = world(&frame, part->centre);
        sc_v3f ax = direction(&frame, part->ax), ay = direction(&frame, part->ay), az = direction(&frame, part->az);
        int kind = SC_SHOT_PART_DOLL;
        if (strcmp(part->name, "doll-glow") == 0) {
            kind = SC_SHOT_PART_GLOW;
        } else if (named(part->name, NAMES("doll-head", "doll-cap", "doll-jaw", "doll-hair", "doll-brim", "doll-ear", "doll-nose"))) {
            kind = SC_SHOT_PART_DOLL_HEAD;
        } else if (strcmp(part->name, "pupil") == 0) {
            kind = SC_SHOT_PART_PUPIL;
        }
        if (kind == SC_SHOT_PART_GLOW) {
            sc_v2f q;
            if (!sc_projector_point(p, w, &q)) {
                continue;
            }
            float ahead = dot(sub(w, p->camera.position), forward);
            float radius = part->radii.x * SC_CREW_H / 2 / fmax_s(0.05f, ahead * p->tan_half);
            sc_shot_piece *piece = sc_shot_add(out, SC_SHOT_PART_GLOW, part->paint, 1, sc_projector_depth(p, w) + 0.001f);
            if (piece) {
                set_points(piece, &q, 1);
                piece->radius = radius;
            }
            continue;
        }
        if (part->shape == 0) {
            sc_v2f outline[14];
            int k = sc_projector_ellipsoid(p, w, ax, ay, az, part->radii, 14, outline);
            if (k == 0) {
                continue;
            }
            float reach = fmax_s(part->radii.x, fmax_s(part->radii.y, part->radii.z));
            set_points(sc_shot_add(out, kind, part->paint, 1, sc_projector_depth(p, w) - reach * 0.6f - (kind == SC_SHOT_PART_PUPIL ? 0.01f : 0)),
                       outline, k);
            continue;
        }
        box_pieces(p, kind, part->paint, w, ax, ay, az, part->radii, kind == SC_SHOT_PART_PUPIL ? 0.01f : 0, out);
    }
    for (int i = 0; i < model->strip_count; i++) {
        sc_v2f points[FC_STRIP_POINTS * 2];
        int count = strip_outline(&model->strips[i], &frame, p, points);
        if (count == 0 || count != model->strips[i].upperCount + model->strips[i].lowerCount || model->strips[i].upperCount == 0) {
            continue;
        }
        float depth = sc_projector_depth(p, world(&frame, v3(model->strips[i].upper[0]))) - 0.015f;
        set_points(sc_shot_add(out, SC_SHOT_PART_MOUTH, model->strip_paints[i], 1, depth), points, count);
    }
    free(model);
}

/// RideRig.portraitBounds: what the close-up keeps in view. The raised request hand and the cloud top count from the
/// first reel tick, so the framing, head and torso stay still through spin, settle and reveal.
static int portrait_bounds(const sc_depiction *person, const sc_frame *frame, bool holds, bool cloud, const sc_shot_context *c, sc_v3f out[5]) {
    sc_anchors a;
    sc_depiction_anchors(person, &a);
    int n = 0;
    out[n++] = world(frame, add(a.crown, V(0, 0.03f, 0)));
    const fc_figure_build *b = &person->person->build;
    fc_skeleton request;
    sc_person_seated(person->person, FC_POSE_REQUEST, c->people->head_height, NULL, NULL, &request);
    out[n++] = world(frame, add(v3(request.hands[1]), V(0, b->head * 0.25f, 0)));
    if (person->state.pose == FC_POSE_RECEIVING) {
        out[n++] = world(frame, add(a.left_grip, V(0, b->head * 0.25f, 0)));
    }
    if (holds) {
        out[n++] = add(sc_collectible_base(&a, frame), V(0, 0.38f, 0));
    }
    if (cloud) {
        sc_v2f lower, upper;
        sc_thought_bounds(c->people->package->thought_style, 0, &lower, &upper);
        out[n++] = add(world(frame, a.thought), V(0, upper.y + 0.02f, 0));
    }
    return n;
}

/// RideRig.neighbourPieces: the neighbours of one group, as the close-up's background shares the ride's seating.
static void neighbour_pieces(const sc_shot_context *c, int member, const sc_projector *p, sc_shot *out) {
    const sc_seating_group *group = sc_venue_group(&c->people->venue, member);
    if (!group) {
        return;
    }
    for (int i = 0; i < group->companion_count; i++) {
        sc_depiction d;
        sc_companion_depiction(c->people, &group->companions[i], &d);
        sc_frame frame = sc_companion_frame(c->people, &group->companions[i]);
        sc_figure_part support[64];
        int ns = sc_portrait_support(c->people->package, &d, support, 64);
        sc_portrait_person(&d, &frame, p, support, ns, SC_SUBJECT_NEIGHBOUR, out);
    }
}

/// PortraitContext.depiction(_:snapshot:): a spectator as drawn at this tick, with the frame that places it.
static bool depicted(const sc_shot_context *c, const sc_snapshot *s, int figure, sc_depiction *d, sc_frame *frame) {
    sc_person_key key;
    return sc_spectator_key(c->people, s, figure, &key) && sc_spectator_depiction(c->people, figure, &key, d) && sc_spectator_frame(c->people, figure, frame);
}

static void person_with_marks(const sc_shot_context *c, int figure, const sc_depiction *person, const sc_frame *frame, const sc_projector *p,
                              sc_shot *out) {
    sc_figure_part support[64];
    int ns = sc_portrait_support(c->people->package, person, support, 64);
    sc_portrait_person(person, frame, p, support, ns, SC_SUBJECT_SPECTATOR, out);
    sc_mark marks[SC_RESIDUE_MAX_MARKS];
    int nm = sc_residue_marks(&c->presenter->residue, figure, marks);
    sc_portrait_marks(marks, nm, person, frame, &c->people->package->marks, p, out);
}

static bool fan_portrait(const sc_shot_context *c, const sc_snapshot *s, int fan, double focus, const sc_thought_frame *thought, sc_shot *out) {
    sc_shot_clear(out);
    if (fan < 0 || fan >= c->people->figure_count || fan >= s->crowd_count) {
        return false;
    }
    sc_depiction person;
    sc_frame frame;
    if (!depicted(c, s, fan, &person, &frame)) {
        return false;
    }
    sc_pinhole base = thought_camera(&c->people->figures[fan], focus);
    bool holds = sc_holds_collectible(s, fan);
    sc_v3f keep[5];
    int nk = portrait_bounds(&person, &frame, holds, thought != NULL, c, keep);
    sc_pinhole camera = sc_camera_portrait(&base, keep, nk, 6);
    sc_projector p = sc_projector_make(&camera);
    neighbour_pieces(c, fan, &p, out);
    person_with_marks(c, fan, &person, &frame, &p, out);
    if (holds) {
        collectible_pieces(c, &person, &frame, s, &p, out);
    }
    delivery_pieces(c, s, &p, out);
    if (thought) {
        sc_anchors a;
        sc_depiction_anchors(&person, &a);
        sc_cloud_pieces(thought, world(&frame, a.thought), c->people->package, &p, out);
    }
    out->backdrop = sc_shot_backdrop(c->parameters, fan);
    out->outline = c->people->package->board.outline;
    sc_shot_sort(out);
    return true;
}

bool sc_crew_shot(const sc_shot_context *c, const sc_snapshot *s, sc_shot *out) {
    const sc_incident *inc = sc_ride_crew_doll(s);
    if (!inc) {
        sc_shot_clear(out);
        return false;
    }
    sc_thought_frame thought;
    bool shown = sc_incident_thought(inc, s->tick, &thought);
    return fan_portrait(c, s, inc->figure, sc_camera_crew_focus(s), shown ? &thought : NULL, out);
}

bool sc_question_fan_shot(const sc_shot_context *c, const sc_snapshot *s, int fan, sc_shot *out) {
    const sc_thought_frame question = {SC_THOUGHT_QUESTION, SC_THOUGHT_QUESTION, 1, false};
    return fan_portrait(c, s, fan, 1, &question, out);
}

/// The phone in the visitor's hands as the fan's close-up draws it: its centre and its axes (x across, y along, z the
/// screen's normal).
static void shot_phone(const sc_shot_context *c, int fan, const sc_depiction *person, const sc_frame *frame, sc_v3f *at, sc_v3f axes[3]) {
    sc_fan_pose pose = sc_fan_looking_down(sc_fan_pose_seated(&c->people->figures[fan]));
    sc_v3f hand;
    sc_fan_phone_in_hand(&pose, at, &hand);
    axes[0] = pose.side;
    axes[1] = rodrigues(V(0, 1, 0), pose.side, -SC_PHONE_TILT);
    axes[2] = rodrigues(neg(pose.forward), pose.side, -SC_PHONE_TILT);
    if (!person->person->stacked) {
        // Field's phone lies on the visitor's palms, as in the world (chapter 23, L07).
        fc_part parts[SC_DEPICTION_PARTS];
        int n = sc_depiction_parts(person, parts, SC_DEPICTION_PARTS, NULL);
        fc_placement hold;
        fc_figure_phone_hold(parts, n > 0 ? n : 0, &hold);
        *at = world(frame, v3(hold.centre));
        axes[0] = direction(frame, v3(hold.ax)), axes[1] = direction(frame, v3(hold.ay)), axes[2] = direction(frame, v3(hold.az));
    }
}

static void phone_pieces(const sc_shot_context *c, int fan, const sc_depiction *person, const sc_frame *frame, const sc_projector *p, sc_shot *out) {
    const sc_cast_package *pkg = c->people->package;
    sc_v3f at, t[3];
    shot_phone(c, fan, person, frame, &at, t);
    if (pkg->constructed_props) {
        // Field r2's shell round the same screen rectangle (chapter 18): back, rib, bumper and the live screen.
        sc_figure_part parts[96];
        int n = prop_figure_parts(pkg, SC_BOARD_PHONE, false, parts, 96);
        for (int i = 0; i < n; i++) {
            const sc_figure_part *part = &parts[i];
            sc_v3f centre = add(at, add(add(mul(t[0], part->centre.x), mul(t[1], part->centre.y)), mul(t[2], part->centre.z)));
            sc_v3f ax = add(add(mul(t[0], part->ax.x), mul(t[1], part->ax.y)), mul(t[2], part->ax.z));
            sc_v3f ay = add(add(mul(t[0], part->ay.x), mul(t[1], part->ay.y)), mul(t[2], part->ay.z));
            sc_v3f az = add(add(mul(t[0], part->az.x), mul(t[1], part->az.y)), mul(t[2], part->az.z));
            size_t len = strlen(part->name);
            int kind = len > 0 && part->name[len - 1] == '~' ? SC_SHOT_PART_TRACE : SC_SHOT_PART_PHONE;
            if (part->shape == 0) {
                sc_v2f outline[10];
                int k = sc_projector_ellipsoid(p, centre, ax, ay, az, part->radii, 10, outline);
                if (k > 0) {
                    set_points(sc_shot_add(out, kind, part->paint, 1, sc_projector_depth(p, centre)), outline, k);
                }
                continue;
            }
            box_pieces(p, kind, part->paint, centre, ax, ay, az, part->radii, 0, out);
        }
        return;
    }
    // Look.phoneBox, its front face carrying the screen and the rest the case.
    sc_box_face faces[6];
    int nf = sc_projector_box(p, at, t[0], t[1], t[2], V(sc_look_phone_box[0] / 2, sc_look_phone_box[1] / 2, sc_look_phone_box[2] / 2), faces);
    for (int f = 0; f < nf; f++) {
        bool front = dot(faces[f].normal, t[2]) > 0.9f;
        double light = sc_look_light(faces[f].normal, sub(p->camera.position, faces[f].mid));
        set_points(sc_shot_add(out, SC_SHOT_PART_PHONE, front ? pkg->board.phone_screen : pkg->board.phone_back, light, sc_projector_depth(p, faces[f].mid)),
                   faces[f].points, 4);
    }
}

bool sc_fan_shot(const sc_shot_context *c, const sc_snapshot *s, sc_shot *out) {
    sc_shot_clear(out);
    const sc_interlude_snapshot *in = &s->ride.interlude;
    sc_pinhole camera;
    if (!in->has_on || in->on.fan < 0 || in->on.fan >= c->people->figure_count || in->on.fan >= s->crowd_count ||
        !sc_camera_crew_fan(s, c->people->figures, c->people->figure_count, c->parameters, &camera)) {
        return false;
    }
    int fan = in->on.fan;
    sc_depiction person;
    sc_frame frame;
    if (!depicted(c, s, fan, &person, &frame)) {
        return false;
    }
    sc_projector p = sc_projector_make(&camera);
    neighbour_pieces(c, fan, &p, out);
    person_with_marks(c, fan, &person, &frame, &p, out);
    if (person.state.pose == FC_POSE_PHONE) {
        phone_pieces(c, fan, &person, &frame, &p, out);
    }
    delivery_pieces(c, s, &p, out);
    out->backdrop = sc_shot_backdrop(c->parameters, fan);
    out->outline = c->people->package->board.outline;
    sc_shot_sort(out);
    return true;
}

bool sc_live_fan_shot(const sc_shot_context *c, const sc_snapshot *s, sc_shot *out) {
    sc_shot_clear(out);
    return s->ride.pitcher.crew == SC_CREW_FAN && sc_fan_shot(c, s, out);
}

bool sc_ride_result_on_jumbotron(const sc_snapshot *s, const sc_stadium_parameters *p, sc_alarm_result *out) {
    bool has = false;
    sc_alarm_result result;
    int shows = sc_ride_jumbotron(s, p, &has, &result);
    if (shows == SC_BOARD_CREW && has) {
        *out = result;
        return true;
    }
    if (sc_ride_showing_result(s, p) && s->ride.has_last_result) {
        *out = s->ride.last_result;
        return true;
    }
    return false;
}

// MARK: The board's face

static sc_rgba rgba(sc_paint p, float a) { return sc_rgba_make((float)p.r, (float)p.g, (float)p.b, a); }

void sc_shot_draw(const sc_shot *shot, sc_canvas *c) {
    float sx = (float)c->w / (float)SC_CREW_W, sy = (float)c->h / (float)SC_CREW_H;
    if (shot->infield.camera.fov_degrees > 0) {
        sc_infield_draw(&shot->infield, c);
    } else {
        sc_canvas_clear(c, rgba(shot->backdrop, 1));
    }
    sc_v2f points[256];
    for (int i = 0; i < shot->count; i++) {
        const sc_shot_piece *piece = &shot->pieces[i];
        if (piece->radius > 0 && piece->count > 0) {
            float r = piece->radius;
            sc_v2f at = {piece->points[0].x * sx, piece->points[0].y * sy};
            float x = at.x - r * sx, y = at.y - r * sy, w = 2 * r * sx, h = 2 * r * sy;
            int n = sc_canvas_ellipse(x, y, w, h, points, 256);
            if (piece->part == SC_SHOT_PART_GLOW) {
                sc_rgba fade[2] = {rgba(piece->paint, 0.75f), rgba(piece->paint, 0)};
                sc_canvas_paint glow = sc_canvas_radial(at.x, at.y, r * sx, fade, 2);
                sc_canvas_fill(c, points, &n, 1, &glow);
            } else {
                sc_rgba shading[3] = {rgba(sc_paint_lit(piece->paint, 1.2), 1), rgba(piece->paint, 1), rgba(sc_paint_lit(piece->paint, 0.75), 1)};
                sc_canvas_paint disc = sc_canvas_radial(x + w * 0.36f, y + h * 0.3f, r * sx * 1.9f, shading, 3);
                sc_canvas_fill(c, points, &n, 1, &disc);
                sc_canvas_paint rim = sc_canvas_solid(rgba(sc_paint_lit(piece->paint, 0.45), 1));
                sc_canvas_stroke(c, points, n, true, 1.5f * sx, false, &rim);
            }
        } else if (piece->count >= 3) {
            int n = piece->count;
            for (int k = 0; k < n; k++) {
                points[k].x = piece->points[k].x * sx, points[k].y = piece->points[k].y * sy;
            }
            bool flat = sc_shot_part_flat(piece->part);
            sc_canvas_paint fill = sc_canvas_solid(rgba(flat ? piece->paint : sc_paint_lit(piece->paint, piece->light), 1));
            sc_canvas_fill(c, points, &n, 1, &fill);
            if (!flat && piece->part != SC_SHOT_PART_TRACE) {
                sc_canvas_paint outline = sc_canvas_solid(rgba(sc_paint_lit(piece->paint, 0.45), 1));
                sc_canvas_stroke(c, points, n, true, 1.5f * sx * shot->outline, false, &outline);
            }
        }
    }
}

void sc_result_strip_draw(sc_canvas *c, int result, float height, sc_paint correct, sc_paint incorrect) {
    bool check = sc_shot_success(result);
    sc_paint colour = check ? correct : incorrect;
    float w = (float)c->w, bottom = (float)c->h, top = bottom - height;
    sc_v2f band[4] = {{0, top}, {w, top}, {w, bottom}, {0, bottom}};
    int four = 4;
    sc_canvas_paint strip = sc_canvas_solid(rgba(colour, 0.85f));
    sc_canvas_fill(c, band, &four, 1, &strip);
    float cx = w / 2, cy = top + height / 2, d = height * 0.8f;
    sc_v2f ring[256];
    int n = sc_canvas_ellipse(cx - d / 2, cy - d / 2, d, d, ring, 256);
    sc_canvas_paint white = sc_canvas_solid(sc_rgba_make(1, 1, 1, 1));
    sc_canvas_fill(c, ring, &n, 1, &white);
    // The mark's strokes in units of its point size, y down, about the disc's centre.
    float s = height * 0.44f, weight = s * 0.19f;
    sc_canvas_paint mark = sc_canvas_solid(rgba(colour, 1));
    if (check) {
        sc_v2f tick[3] = {{cx - 0.40f * s, cy + 0.02f * s}, {cx - 0.12f * s, cy + 0.32f * s}, {cx + 0.42f * s, cy - 0.36f * s}};
        sc_canvas_stroke(c, tick, 3, false, weight, true, &mark);
    } else {
        sc_v2f one[2] = {{cx - 0.3f * s, cy - 0.3f * s}, {cx + 0.3f * s, cy + 0.3f * s}};
        sc_v2f other[2] = {{cx + 0.3f * s, cy - 0.3f * s}, {cx - 0.3f * s, cy + 0.3f * s}};
        sc_canvas_stroke(c, one, 2, false, weight, true, &mark);
        sc_canvas_stroke(c, other, 2, false, weight, true, &mark);
    }
}
