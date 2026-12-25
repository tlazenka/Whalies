// The Shapes people (see stadium/stacked.h): FigureRig's and FigureConstruction's stacked paths, ported from the Swift
// line by line, in float and in the Swift's order of operations.

#include "stadium/stacked.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/// Swift's Float.pi, rounded toward zero.
#define FPI 3.14159250f

typedef struct v3 {
    float x, y, z;
} v3;

static v3 V(float x, float y, float z) {
    v3 v = {x, y, z};
    return v;
}
static v3 add(v3 a, v3 b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static v3 sub(v3 a, v3 b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static v3 mul(v3 a, float k) { return V(a.x * k, a.y * k, a.z * k); }
static v3 divs(v3 a, float k) { return V(a.x / k, a.y / k, a.z / k); }
static v3 of(const float p[3]) { return V(p[0], p[1], p[2]); }
static void put(float out[3], v3 v) { out[0] = v.x, out[1] = v.y, out[2] = v.z; }

/// FigureRig.dot and .length: SIMD's sum, in lane order.
static float dot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float length(v3 v) { return sqrtf(dot(v, v)); }
static v3 unit(v3 v) {
    float n = length(v);
    return n > 1e-6f ? divs(v, n) : V(0, 1, 0);
}
static v3 cross(v3 a, v3 b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }

/// Swift's min and max: the second argument when it orders first (min) or not after (max).
static float smin(float x, float y) { return y < x ? y : x; }
static float smax(float x, float y) { return y >= x ? y : x; }

static const v3 up = {0, 1, 0};

// MARK: FigureRig

/// FigureRig.reach: two bones from a root toward a target, no further than `limit` of their length.
static void reach(v3 a, v3 target, float l1, float l2, v3 hint, float limit, v3 *middle, v3 *end) {
    v3 d = sub(target, a);
    float full = length(d);
    float dist = smin(smax(full, 1e-4f), (l1 + l2) * limit);
    v3 u = unit(d);
    float cosine = smin(1, smax(-1, (l1 * l1 + dist * dist - l2 * l2) / (2 * l1 * dist)));
    float along = l1 * cosine;
    float out = sqrtf(smax(0, l1 * l1 - along * along));
    v3 side = unit(sub(hint, mul(u, dot(hint, u))));
    *middle = add(add(a, mul(u, along)), mul(side, out));
    *end = add(a, mul(u, dist));
}

typedef struct trunk_pose {
    v3 hip, neck, head;
    float nod;
} trunk_pose;

/// FigureRig.trunk: the hip, the neck along the lean, the head on the neck with its nod.
static trunk_pose trunk(const fc_figure_build *b, int pose) {
    float h = b->head;
    trunk_pose t;
    t.hip = V(0, 0.2f * h, 0);
    float lean = b->lean + (pose == FC_POSE_STRUCK ? 0.42f : 0);
    v3 trunk_dir = V(0, cosf(lean), -sinf(lean));
    t.neck = add(t.hip, mul(trunk_dir, b->torso * h));
    float nod = lean * 0.4f;
    if (pose == FC_POSE_PHONE) {
        nod += 0.38f;
    }
    if (pose == FC_POSE_STRUCK) {
        nod += 0.25f;
    }
    v3 head_dir = V(0, cosf(nod), -sinf(nod));
    t.head = add(add(t.neck, mul(up, b->neck * h)), mul(head_dir, 0.5f * h));
    t.nod = nod;
    return t;
}

float sc_stacked_seat_height(const fc_figure_build *b, float head_height) { return head_height - trunk(b, FC_POSE_SEATED).head.y; }

void sc_stacked_seated(const fc_figure_build *b, int pose, float head_height, const float *seat, const fc_hand_targets *targets,
                       fc_skeleton *out) {
    memset(out, 0, sizeof *out);
    float h = b->head, w = b->width * b->head;
    trunk_pose t = trunk(b, pose);
    float seat_height = seat ? *seat : sc_stacked_seat_height(b, head_height);
    float reach_down = (b->shin + b->foot) * h;
    float need = (t.hip.y + seat_height - reach_down) / (b->thigh * h);
    float lowest = 8 * FPI / 180, highest = 24 * FPI / 180;
    float drop = smin(highest, smax(lowest, asinf(smin(1, smax(-1, need))) + 0.004f));
    put(out->hip, t.hip), put(out->neck, t.neck), put(out->head, t.head);
    out->nod = t.nod;
    out->seatHeight = seat_height;
    out->planted = 1;
    float span = b->shoulders * w, hip_span = b->hips * w;
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        v3 hj = add(t.hip, V(sx * hip_span / 2, 0, 0));
        v3 knee = add(hj, mul(V(0, -sinf(drop), -cosf(drop)), b->thigh * h));
        float shin = b->shin * h;
        float ankle_y = -seat_height + b->foot * h;
        float gap = knee.y - ankle_y;
        v3 ankle;
        if (shin >= gap) {
            float forward = sqrtf(smax(0, shin * shin - gap * gap));
            ankle = add(knee, V(0, -gap, -forward));
        } else {
            float a = 10 * FPI / 180;
            ankle = add(knee, V(0, -shin * cosf(a), -shin * sinf(a)));
            out->planted = 0;
        }
        v3 toe = add(ankle, V(0, -b->foot * h * 0.6f, -0.62f * h));
        v3 shoulder = add(t.neck, V(sx * span / 2, -0.1f * h, 0.02f * h));
        bool left = sx < 0;
        v3 target, hint;
        if (pose == FC_POSE_REQUEST && !left) {
            target = add(t.head, V(0.45f * h, 0.9f * h, -0.2f * h));
            hint = V(1, -0.2f, 0.4f);
        } else if (pose == FC_POSE_RECEIVING && left) {
            target = add(t.head, V(-0.62f * h, 0.75f * h, -0.45f * h));
            hint = V(-1, -0.3f, 0.3f);
        } else if (pose == FC_POSE_RECEIVING) {
            target = add(t.neck, V(0.2f * h, -0.1f * h, -0.75f * h));
            hint = V(1, -0.6f, 0);
        } else if (pose == FC_POSE_STRUCK) {
            target = add(t.head, V(sx * 0.12f * h, 0.25f * h, -0.6f * h));
            hint = V(sx, -0.5f, 0);
        } else if (pose == FC_POSE_PHONE) {
            target = add(t.neck, V(sx * 0.12f * h, -0.45f * h, -0.95f * h));
            hint = V(sx, -0.8f, 0.2f);
        } else {
            target = add(hj, V(-sx * 0.02f * h, 0.24f * h, -0.5f * b->thigh * h));
            hint = V(sx * 0.5f, -0.2f, 1);
        }
        bool fixed = targets && targets->set[side];
        if (fixed) {
            target = of(targets->at[side]);
        }
        // Chapter 21: a grip keeps the elbow bent; only the raised request arm may straighten.
        float limit = pose == FC_POSE_REQUEST && !left && !fixed ? 0.999f : FC_GRIP_REACH;
        v3 elbow, hand;
        reach(shoulder, target, b->upperArm * h, b->forearm * h, hint, limit, &elbow, &hand);
        put(out->shoulders[side], shoulder), put(out->elbows[side], elbow), put(out->hands[side], hand);
        put(out->hips[side], hj), put(out->knees[side], knee), put(out->ankles[side], ankle), put(out->toes[side], toe);
    }
}

void sc_stacked_standing(const fc_figure_build *b, int pose, float crouch, float side_lean, const fc_hand_targets *targets, fc_skeleton *out) {
    memset(out, 0, sizeof *out);
    float h = b->head, w = b->width * b->head;
    float bend = smin(1.1f, smax(0, crouch + (pose == FC_POSE_STANCE ? 0.12f : 0.05f)));
    float thigh = b->thigh * h, shin = b->shin * h, foot = b->foot * h;
    float hip_span = b->hips * w, span = b->shoulders * w;
    // Knees bend forward; the hip drops by the folded leg's lost height.
    v3 knee = V(0, foot + shin * cosf(bend * 0.5f), -shin * sinf(bend * 0.5f));
    float hip_y = knee.y + thigh * cosf(bend * 0.9f);
    v3 hip = V(0, hip_y, thigh * sinf(bend * 0.9f) * 0.5f);
    float lean = b->lean + bend * 0.35f + smax(0, crouch - 1);
    v3 trunk_dir = V(cosf(lean) * sinf(side_lean), cosf(lean) * cosf(side_lean), -sinf(lean));
    v3 neck = add(hip, mul(trunk_dir, b->torso * h));
    float nod = lean * 0.3f;
    v3 head_dir = V(0, cosf(nod), -sinf(nod));
    v3 head = add(add(neck, mul(up, b->neck * h)), mul(head_dir, 0.5f * h));
    put(out->hip, hip), put(out->neck, neck), put(out->head, head);
    out->nod = nod;
    out->planted = 1;
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        v3 hj = add(hip, V(sx * hip_span / 2, 0, 0));
        v3 k = V(sx * hip_span * 0.55f, knee.y, knee.z);
        v3 ankle = V(sx * hip_span * 0.6f, foot, 0);
        v3 toe = add(ankle, V(0, -foot * 0.6f, -0.62f * h));
        v3 shoulder = add(neck, V(sx * span / 2, -0.1f * h, 0.02f * h));
        v3 target, hint;
        if (pose == FC_POSE_REACT) {
            target = add(head, V(sx * 0.55f * h, 0.8f * h, -0.15f * h));
            hint = V(sx, -0.3f, 0.3f);
        } else if (pose == FC_POSE_TRACK) {
            target = add(neck, V(sx * 0.35f * h, -0.55f * h, -0.65f * h));
            hint = V(sx, -0.5f, 0.4f);
        } else {
            // The resting hands travel across with a side-leaning trunk, so the arms keep their shape.
            target = add(hj, V(sx * 0.35f * h + neck.x - hip.x, 0.15f * h, -0.45f * h));
            hint = V(sx, 0, 0.6f);
        }
        if (targets && targets->set[side]) {
            target = of(targets->at[side]);
        }
        v3 elbow, hand;
        reach(shoulder, target, b->upperArm * h, b->forearm * h, hint, 0.999f, &elbow, &hand);
        put(out->shoulders[side], shoulder), put(out->elbows[side], elbow), put(out->hands[side], hand);
        put(out->hips[side], hj), put(out->knees[side], k), put(out->ankles[side], ankle), put(out->toes[side], toe);
    }
}

void sc_stacked_support_feet(const fc_figure_build *b, fc_skeleton *s) {
    float h = b->head;
    // SupportArt.wheelchairSeat.
    float ground = smax(-s->seatHeight, -0.48f);
    float lowest_ankle = ground + 0.05f + b->foot * h;
    for (int side = 0; side < 2; side++) {
        v3 knee = of(s->knees[side]);
        float shin = b->shin * h;
        float drop = smin(shin * 0.94f, smax(shin * 0.05f, knee.y - lowest_ankle));
        float forward = sqrtf(smax(0, shin * shin - drop * drop));
        v3 ankle = add(knee, V(0, -drop, -forward));
        put(s->ankles[side], ankle);
        put(s->toes[side], add(ankle, V(0, -b->foot * h * 0.6f, -0.62f * h)));
    }
    s->planted = 1;
}

// MARK: FigureConstruction

typedef struct axes {
    v3 x, y, z;
} axes;

/// FigureConstruction.headFrame: ay tips forward with the nod, az points backward.
static axes head_frame(float nod) {
    axes f = {V(1, 0, 0), V(0, cosf(nod), -sinf(nod)), V(0, sinf(nod), cosf(nod))};
    return f;
}

/// FigureConstruction.along: ay from a to b, ax near the person's right.
static axes along(v3 a, v3 b) {
    v3 y = unit(sub(b, a));
    v3 ref = fabsf(y.x) < 0.9f ? V(1, 0, 0) : V(0, 0, 1);
    v3 x = unit(sub(ref, mul(y, dot(ref, y))));
    axes f = {x, y, cross(x, y)};
    return f;
}

typedef struct part_list {
    fc_part *out;
    int cap, n;
} part_list;

static void part(part_list *l, const char *name, int shape, v3 centre, axes f, v3 radii, int paint) {
    if (l->out && l->n < l->cap) {
        fc_part *p = &l->out[l->n];
        memset(p, 0, sizeof *p);
        strncpy(p->name, name, sizeof p->name - 1);
        p->shape = shape;
        p->slot = paint;
        put(p->centre, centre), put(p->ax, f.x), put(p->ay, f.y), put(p->az, f.z), put(p->radii, radii);
    }
    l->n++;
}

enum { ELLIPSOID = 0, BOX = 1 };

/// FigureConstruction.segment: a part from a to b, its half length overlapping each end.
static void segment(part_list *l, const char *name, v3 a, v3 b, float r, float d, float overlap, int paint, int shape) {
    axes f = along(a, b);
    float half = length(sub(b, a)) / 2 + smin(r, d) * overlap;
    part(l, name, shape, divs(add(a, b), 2), f, V(r, half, d), paint);
}

/// FigureConstruction.facePoint: a stacked face is flat, every mark on the head box's front at its full depth; a
/// rounded one follows the head's curve.
static v3 face_point(const fc_figure_build *b, const fc_skeleton *s, bool rounded, float u, float v, float lift) {
    axes f = head_frame(s->nod);
    float w = b->width * b->head / 2, h = b->head / 2, d = b->depth * b->head / 2;
    float depth = rounded ? d * sqrtf(smax(0, 1 - u * u - v * v)) : d;
    return sub(add(add(of(s->head), mul(f.x, u * w)), mul(f.y, v * h)), mul(f.z, depth + lift));
}

void sc_stacked_face_point(const fc_figure_build *b, const fc_skeleton *s, float u, float v, float lift, float out[3]) {
    put(out, face_point(b, s, false, u, v, lift));
}

/// FigureConstruction.swiftModel's parts, in either style.
static int swift_parts(const fc_figure_build *b, const fc_figure_look *look, const fc_face_sheet *face, const fc_skeleton *s, float gaze_x,
                       float gaze_y, bool rounded, fc_part *out, int cap) {
    part_list l = {out, cap, 0};
    float h = b->head, w = b->width * b->head, d = b->depth * b->head;
    const int shape = rounded ? ELLIPSOID : BOX;
    axes hf = head_frame(s->nod);
    v3 head = of(s->head);
#define HEAD_PART(name, ox, oy, oz, radii, paint, form) \
    part(&l, name, form, add(add(add(head, mul(hf.x, ox)), mul(hf.y, oy)), mul(hf.z, oz)), hf, radii, paint)
    // Head, hair and headwear.
    HEAD_PART("head", 0, 0, 0, V(w / 2, h / 2, d / 2), FC_PAINT_SKIN, shape);
    switch (look->hair) {
        case FC_HAIR_BALD:
            HEAD_PART("hair", 0, -0.08f * h, 0.2f * h, V(w / 2 + 0.01f * h, 0.16f * h, d * 0.32f), FC_PAINT_HAIR, shape);
            break;
        case FC_HAIR_CROP:
            HEAD_PART("hair", 0, 0.17f * h, 0.06f * h, V(w / 2 + 0.02f * h, 0.36f * h, d / 2 + 0.01f * h), FC_PAINT_HAIR, shape);
            break;
        case FC_HAIR_CURLY:
            HEAD_PART("hair", 0, 0.16f * h, 0.1f * h, V(w / 2 + 0.07f * h, 0.46f * h, d / 2 + 0.03f * h), FC_PAINT_HAIR, shape);
            break;
        default:
            HEAD_PART("hair", 0, 0.13f * h, 0.08f * h, V(w / 2 + 0.035f * h, 0.43f * h, d / 2 + 0.02f * h), FC_PAINT_HAIR, shape);
            break;
    }
    if (look->hair == FC_HAIR_LONG) {
        HEAD_PART("hair-back", 0, -0.3f * h, 0.3f * h, V(w * 0.47f, 0.55f * h, 0.2f * h), FC_PAINT_HAIR, shape);
    }
    if (look->hair == FC_HAIR_BUN) {
        HEAD_PART("hair-bun", 0, 0.4f * h, 0.36f * h, V(0.2f * h, 0.2f * h, 0.2f * h), FC_PAINT_HAIR, shape);
    }
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        HEAD_PART("ear", sx * w / 2, -0.02f * h, 0.02f * h, V(0.06f * h, 0.11f * h, 0.08f * h), FC_PAINT_SKIN, shape);
    }
    switch (look->accessory) {
        case FC_ACCESSORY_CAP:
            // Visitors' caps take the shirt colour with a contrasting bill (chapter 17).
            HEAD_PART("cap", 0, 0.24f * h, 0.04f * h, V(w / 2 + 0.04f * h, 0.3f * h, d / 2 + 0.04f * h),
                      look->pattern == FC_PATTERN_SIDES ? FC_PAINT_SHIRT : FC_PAINT_ACCENT, shape);
            HEAD_PART("cap-brim", 0, 0.2f * h, -d / 2 - 0.08f * h, V(w * 0.36f, 0.025f * h, 0.16f * h), FC_PAINT_ACCENT, BOX);
            break;
        case FC_ACCESSORY_SUNHAT:
            HEAD_PART("hat", 0, 0.3f * h, 0.03f * h, V(w / 2 + 0.03f * h, 0.26f * h, d / 2 + 0.03f * h), FC_PAINT_ACCENT, shape);
            HEAD_PART("hat-brim", 0, 0.18f * h, 0.03f * h, V(w * 0.85f, 0.03f * h, d * 0.82f), FC_PAINT_ACCENT, shape);
            break;
        case FC_ACCESSORY_HEADBAND:
            HEAD_PART("headband", 0, 0.27f * h, 0, V(w / 2 + 0.012f * h, 0.06f * h, d / 2 + 0.012f * h), FC_PAINT_ACCENT, shape);
            break;
        case FC_ACCESSORY_GLASSES:
            for (int side = 0; side < 2; side++) {
                float sx = side == 0 ? -1.0f : 1.0f;
                HEAD_PART("glasses", sx * face->eyeSpacing * w / 2, (face->eyeHeight + 0.17f) * h / 2, -d / 2 - 0.02f * h,
                          V(0.13f * h, 0.025f * h, 0.02f * h), FC_PAINT_ACCENT, BOX);
            }
            break;
        default:
            break;
    }
#undef HEAD_PART
    // Neck, trunk and pelvis.
    v3 neck = of(s->neck), hip = of(s->hip);
    v3 neck_from = sub(neck, V(0, 0.05f * h, 0));
    v3 neck_to = sub(head, mul(hf.y, 0.35f * h));
    segment(&l, "neck", neck_from, neck_to, 0.17f * h, 0.17f * h, 0.2f, FC_PAINT_SKIN, shape);
    static const axes upright = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    if (look->accessory == FC_ACCESSORY_SCARF) {
        part(&l, "scarf", shape, add(neck, V(0, 0.04f * h, 0)), upright, V(0.3f * h, 0.1f * h, 0.27f * h), FC_PAINT_ACCENT);
    }
    axes tf = along(hip, neck);
    float torso_length = length(sub(neck, hip));
    float chest_half = b->shoulders * w / 2;
    if (rounded) {
        v3 chest = add(hip, mul(sub(neck, hip), 0.68f)), belly = add(hip, mul(sub(neck, hip), 0.36f));
        part(&l, "chest", ELLIPSOID, chest, tf, V(chest_half * 0.92f, torso_length * 0.36f, b->chest * h * 0.55f), FC_PAINT_SHIRT);
        part(&l, "belly", ELLIPSOID, belly, tf, V(chest_half * 0.78f, torso_length * 0.32f, b->chest * h * 0.56f),
             look->pattern == FC_PATTERN_PANEL ? FC_PAINT_ACCENT : FC_PAINT_SHIRT);
        if (look->pattern == FC_PATTERN_STRIPE) {
            part(&l, "stripe", ELLIPSOID, add(chest, mul(tf.z, -0.02f * h)), tf, V(chest_half * 0.93f, torso_length * 0.07f, b->chest * h * 0.56f),
                 FC_PAINT_ACCENT);
        }
        if (look->pattern == FC_PATTERN_BAND) {
            v3 at = add(add(hip, mul(sub(neck, hip), 0.74f)), mul(tf.z, -0.025f * h));
            part(&l, "stripe", ELLIPSOID, at, tf, V(chest_half * 0.95f, torso_length * 0.12f, b->chest * h * 0.565f), FC_PAINT_ACCENT);
        }
        if (look->pattern == FC_PATTERN_SIDES) {
            for (int side = 0; side < 2; side++) {
                float sx = side == 0 ? -1.0f : 1.0f;
                v3 c = add(add(belly, mul(sub(chest, belly), 0.5f)), mul(tf.x, sx * chest_half * 0.78f));
                part(&l, "side-band", ELLIPSOID, c, tf, V(chest_half * 0.16f, torso_length * 0.5f, b->chest * h * 0.5f), FC_PAINT_ACCENT);
            }
        }
    } else {
        // Stacked: the torso in three bands, the middle one in the accent unless the shirt is plain.
        const int bands = 3;
        for (int k = 0; k < bands; k++) {
            float t0 = (float)k / (float)bands, t1 = (float)(k + 1) / (float)bands;
            v3 c = add(hip, mul(sub(neck, hip), (t0 + t1) / 2));
            float widen = 0.82f + 0.1f * (float)k;
            part(&l, "band", BOX, c, tf, V(chest_half * widen, torso_length / (float)bands / 2 * 0.98f, b->chest * h * 0.5f),
                 k % 2 == 1 && look->pattern != FC_PATTERN_PLAIN ? FC_PAINT_ACCENT : FC_PAINT_SHIRT);
        }
    }
    v3 pelvis_radii = V(b->hips * w / 2 + b->limb * h * 1.15f, 0.24f * h, b->chest * h * 0.5f);
    part(&l, "pelvis", shape, add(hip, V(0, -0.02f * h, 0.04f * h)), upright, pelvis_radii, FC_PAINT_LOWER);
    // Arms and legs; a stacked figure has a hinge cube at each elbow and knee.
    float r = b->limb * h;
    float overlap = rounded ? 0.65f : 0.1f;
    int fore_arm = look->sleeves == FC_SLEEVES_LONG ? FC_PAINT_SHIRT : FC_PAINT_SKIN;
    int shin_paint = look->legwear == FC_LEGWEAR_TROUSERS ? FC_PAINT_LOWER : FC_PAINT_SKIN;
    for (int side = 0; side < 2; side++) {
        v3 shoulder = of(s->shoulders[side]), elbow = of(s->elbows[side]), hand = of(s->hands[side]);
        v3 hj = of(s->hips[side]), knee = of(s->knees[side]), ankle = of(s->ankles[side]), toe = of(s->toes[side]);
        segment(&l, "upper-arm", shoulder, elbow, r, r, overlap, FC_PAINT_SHIRT, shape);
        segment(&l, "forearm", elbow, hand, r * 0.82f, r * 0.82f, overlap, fore_arm, shape);
        if (look->pattern == FC_PATTERN_BAND && rounded) {
            // Dark sleeve ends: at the elbow for short sleeves, at the wrist for long ones.
            bool long_sleeves = look->sleeves == FC_SLEEVES_LONG;
            v3 from = long_sleeves ? elbow : shoulder, to = long_sleeves ? hand : elbow;
            v3 end = add(from, mul(sub(to, from), 0.86f));
            axes cuff = along(from, to);
            part(&l, "sleeve-end", ELLIPSOID, end, cuff, V(r * 1.12f, length(sub(to, from)) * 0.12f, r * 1.12f), FC_PAINT_ACCENT);
        }
        axes hand_axes = along(elbow, hand);
        part(&l, "hand", shape, add(hand, mul(hand_axes.y, 0.08f * h)), hand_axes, V(0.12f * h, 0.15f * h, 0.08f * h), FC_PAINT_SKIN);
        segment(&l, "thigh", hj, knee, r * 1.3f, r * 1.3f, overlap, FC_PAINT_LOWER, shape);
        segment(&l, "shin", knee, ankle, r * 1.05f, r * 1.05f, overlap, shin_paint, shape);
        axes foot = along(sub(ankle, V(0, 0.03f * h, 0)), toe);
        part(&l, "foot", shape, sub(divs(add(ankle, toe), 2), V(0, 0.02f * h, 0)), foot, V(0.13f * h, 0.34f * h, 0.09f * h), FC_PAINT_SHOES);
        if (!rounded) {
            const v3 joints[2] = {elbow, knee};
            for (int k = 0; k < 2; k++) {
                part(&l, "hinge", BOX, joints[k], upright, V(r * 1.15f, r * 1.15f, r * 1.15f), FC_PAINT_ACCENT);
            }
        }
    }
    if (look->legwear == FC_LEGWEAR_SKIRT) {
        v3 h0 = of(s->hips[0]), h1 = of(s->hips[1]), k0 = of(s->knees[0]), k1 = of(s->knees[1]);
        v3 mid = divs(add(add(add(h0, h1), k0), k1), 4);
        axes lap = along(hip, divs(add(k0, k1), 2));
        part(&l, "skirt", shape, mid, lap, V(b->hips * w / 2 + r * 1.7f, length(sub(k0, h0)) * 0.55f, r * 1.6f), FC_PAINT_LOWER);
    }
    // Pupils keep one size in normalized face space; only the mouth carries the expression.
    float pupil = face->pupil * h;
    float gx = smax(-1, smin(1, gaze_x)) * 0.09f, gy = smax(-1, smin(1, gaze_y)) * 0.07f;
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        v3 p = face_point(b, s, rounded, sx * face->eyeSpacing + gx, face->eyeHeight + gy, 0);
        part(&l, "pupil", shape, p, hf, V(pupil, pupil * 1.25f, pupil * 0.5f), FC_PAINT_INK);
    }
    return l.n;
}

int sc_stacked_parts(const fc_figure_build *b, const fc_figure_look *look, const fc_face_sheet *face, const fc_skeleton *s, float gaze_x,
                     float gaze_y, fc_part *out, int cap) {
    return swift_parts(b, look, face, s, gaze_x, gaze_y, false, out, cap);
}

int sc_swift_rounded_parts(const fc_figure_build *b, const fc_figure_look *look, const fc_face_sheet *face, const fc_skeleton *s, float gaze_x,
                           float gaze_y, fc_part *out, int cap) {
    return swift_parts(b, look, face, s, gaze_x, gaze_y, true, out, cap);
}

// MARK: FaceArt

#define P(x, y) {x, y}

/// FaceArt.mouths: six distinct mouths per style, in face space, in fc_signal order.
int sc_face_art_mouths(int signal, bool rounded, sc_mouth_shape out[2]) {
    static const sc_mouth_shape round_pensive = {3, 3, {P(-0.22f, -0.42f), P(0, -0.43f), P(0.22f, -0.42f)},
                                                 {P(-0.22f, -0.48f), P(0, -0.49f), P(0.22f, -0.48f)}, FC_PAINT_INK};
    static const sc_mouth_shape round_happy = {5, 5, {P(-0.32f, -0.34f), P(-0.16f, -0.46f), P(0, -0.49f), P(0.16f, -0.46f), P(0.32f, -0.34f)},
                                               {P(-0.3f, -0.39f), P(-0.16f, -0.55f), P(0, -0.59f), P(0.16f, -0.55f), P(0.3f, -0.39f)}, FC_PAINT_INK};
    static const sc_mouth_shape round_alarmed = {5, 5, {P(-0.15f, -0.44f), P(-0.1f, -0.36f), P(0, -0.33f), P(0.1f, -0.36f), P(0.15f, -0.44f)},
                                                 {P(-0.15f, -0.5f), P(-0.1f, -0.58f), P(0, -0.62f), P(0.1f, -0.58f), P(0.15f, -0.5f)}, FC_PAINT_OPEN};
    static const sc_mouth_shape round_whistling = {
        5, 5, {P(-0.075f, -0.46f), P(-0.05f, -0.41f), P(0, -0.39f), P(0.05f, -0.41f), P(0.075f, -0.46f)},
        {P(-0.075f, -0.46f), P(-0.05f, -0.51f), P(0, -0.53f), P(0.05f, -0.51f), P(0.075f, -0.46f)}, FC_PAINT_INK};
    static const sc_mouth_shape round_tongue_line = {3, 3, {P(-0.24f, -0.4f), P(0, -0.41f), P(0.24f, -0.4f)},
                                                     {P(-0.24f, -0.46f), P(0, -0.47f), P(0.24f, -0.46f)}, FC_PAINT_INK};
    static const sc_mouth_shape round_tongue = {3, 3, {P(0.02f, -0.46f), P(0.09f, -0.46f), P(0.17f, -0.46f)},
                                                {P(0.03f, -0.56f), P(0.1f, -0.63f), P(0.16f, -0.56f)}, FC_PAINT_TONGUE};
    static const sc_mouth_shape round_exasperated = {
        5, 5, {P(-0.27f, -0.5f), P(-0.14f, -0.42f), P(0, -0.39f), P(0.14f, -0.42f), P(0.27f, -0.5f)},
        {P(-0.27f, -0.56f), P(-0.14f, -0.48f), P(0, -0.45f), P(0.14f, -0.48f), P(0.27f, -0.56f)}, FC_PAINT_INK};
    static const sc_mouth_shape pensive = {2, 2, {P(-0.26f, -0.42f), P(0.26f, -0.42f)}, {P(-0.26f, -0.48f), P(0.26f, -0.48f)}, FC_PAINT_INK};
    static const sc_mouth_shape happy = {3, 3, {P(-0.32f, -0.34f), P(0, -0.5f), P(0.32f, -0.34f)}, {P(-0.32f, -0.42f), P(0, -0.6f), P(0.32f, -0.42f)},
                                         FC_PAINT_INK};
    static const sc_mouth_shape alarmed = {2, 2, {P(-0.16f, -0.34f), P(0.16f, -0.34f)}, {P(-0.16f, -0.6f), P(0.16f, -0.6f)}, FC_PAINT_OPEN};
    static const sc_mouth_shape whistling = {3, 3, {P(-0.07f, -0.46f), P(0, -0.39f), P(0.07f, -0.46f)},
                                             {P(-0.07f, -0.46f), P(0, -0.53f), P(0.07f, -0.46f)}, FC_PAINT_INK};
    static const sc_mouth_shape tongue_line = {2, 2, {P(-0.26f, -0.4f), P(0.26f, -0.4f)}, {P(-0.26f, -0.46f), P(0.26f, -0.46f)}, FC_PAINT_INK};
    static const sc_mouth_shape tongue = {2, 2, {P(0.02f, -0.46f), P(0.18f, -0.46f)}, {P(0.02f, -0.6f), P(0.18f, -0.6f)}, FC_PAINT_TONGUE};
    static const sc_mouth_shape exasperated = {4, 4, {P(-0.3f, -0.5f), P(-0.1f, -0.4f), P(0.1f, -0.5f), P(0.3f, -0.4f)},
                                               {P(-0.3f, -0.57f), P(-0.1f, -0.47f), P(0.1f, -0.57f), P(0.3f, -0.47f)}, FC_PAINT_INK};
    switch (signal) {
        case FC_SIGNAL_PENSIVE:
            out[0] = rounded ? round_pensive : pensive;
            return 1;
        case FC_SIGNAL_HAPPY:
            out[0] = rounded ? round_happy : happy;
            return 1;
        case FC_SIGNAL_ALARMED:
            out[0] = rounded ? round_alarmed : alarmed;
            return 1;
        case FC_SIGNAL_WHISTLING:
            out[0] = rounded ? round_whistling : whistling;
            return 1;
        case FC_SIGNAL_TONGUE_OUT:
            out[0] = rounded ? round_tongue_line : tongue_line, out[1] = rounded ? round_tongue : tongue;
            return 2;
        default:
            out[0] = rounded ? round_exasperated : exasperated;
            return 1;
    }
}

#undef P

int sc_stacked_mouth(const fc_figure_build *b, const fc_face_sheet *face, const fc_skeleton *s, int signal, fc_face_strip *out, int cap) {
    sc_mouth_shape shapes[2];
    int n = sc_face_art_mouths(signal, false, shapes);
    float offset = face->mouthHeight + 0.45f;
    for (int i = 0; i < n && i < cap; i++) {
        const sc_mouth_shape *m = &shapes[i];
        fc_face_strip *strip = &out[i];
        memset(strip, 0, sizeof *strip);
        bool tongue = m->fill == FC_PAINT_TONGUE;
        snprintf(strip->name, sizeof strip->name, "%s", tongue ? "tongue" : "mouth");
        strip->paint = m->fill;
        float lift = tongue ? 0.006f : 0.004f;
        strip->upperCount = m->upper_count, strip->lowerCount = m->lower_count;
        for (int k = 0; k < m->upper_count; k++) {
            sc_stacked_face_point(b, s, m->upper[k][0], m->upper[k][1] + offset, lift, strip->upper[k]);
        }
        for (int k = 0; k < m->lower_count; k++) {
            sc_stacked_face_point(b, s, m->lower[k][0], m->lower[k][1] + offset, lift, strip->lower[k]);
        }
    }
    return n;
}
