// Field people (Revision 3, DD-R3-1). The rounded construction moved here from StadiumKit's Swift so the app and the
// review renderer build the same figures: the seated and standing rigs, the parts in the Swift order and names, the
// mouths, the anchors, the sixteen resting slots, the grip and mark placement. Shapes keeps its own Swift figures.
//
// The port keeps the Revision 2 construction exactly, apart from the chapter 22 and 27 refinements marked here:
// registered mouths and resting slots that lie at their own angles.

#include "fc_internal.h"
#include <string.h>

// MARK: Vector helpers with the Swift rig's conventions

/// FigureRig.unit: a degenerate vector becomes +y.
static v3 unit6(v3 v) {
    float n = len(v);
    return n > 1e-6f ? scale(v, 1.0f / n) : V3(0, 1, 0);
}

static v3 load3(const float p[3]) { return V3(p[0], p[1], p[2]); }
static void store3(float p[3], v3 v) { p[0] = v.x; p[1] = v.y; p[2] = v.z; }

typedef struct { v3 x, y, z; } axes3;

/// FigureConstruction.headFrame: ay tips forward with the nod, az points backward.
static axes3 head_frame(float nod) {
    axes3 f = {V3(1, 0, 0), V3(0, cosf(nod), -sinf(nod)), V3(0, sinf(nod), cosf(nod))};
    return f;
}

/// FigureConstruction.along: ay runs from a to b, ax stays near the person's right.
static axes3 along_axes(v3 a, v3 b) {
    v3 y = unit6(sub(b, a));
    v3 ref = fabsf(y.x) < 0.9f ? V3(1, 0, 0) : V3(0, 0, 1);
    v3 x = unit6(sub(ref, scale(y, dot(ref, y))));
    axes3 f = {x, y, cross(x, y)};
    return f;
}

// MARK: Rig

typedef struct { v3 hip, neck, head; float nod; } trunk3;

static trunk3 trunk(const fc_figure_build *b, int pose) {
    float h = b->head;
    trunk3 t;
    t.hip = V3(0, 0.2f * h, 0);
    float lean = b->lean + (pose == FC_POSE_STRUCK ? 0.42f : 0);
    v3 trunkDir = V3(0, cosf(lean), -sinf(lean));
    t.neck = add(t.hip, scale(trunkDir, b->torso * h));
    float nod = lean * 0.4f;
    if (pose == FC_POSE_PHONE) nod += 0.38f;
    if (pose == FC_POSE_STRUCK) nod += 0.25f;
    v3 headDir = V3(0, cosf(nod), -sinf(nod));
    t.head = add(add(t.neck, V3(0, b->neck * h, 0)), scale(headDir, 0.5f * h));
    t.nod = nod;
    return t;
}

/// FigureRig.reach: two bones from a root toward a target, no further than `limit` of their length; the middle joint
/// bends toward the hint.
static void reach(v3 a, v3 target, float l1, float l2, v3 hint, float limit, v3 *middle, v3 *end) {
    v3 d = sub(target, a);
    float full = len(d);
    float dist = fminf(fmaxf(full, 1e-4f), (l1 + l2) * limit);
    v3 u = unit6(d);
    float cosine = fminf(1, fmaxf(-1, (l1 * l1 + dist * dist - l2 * l2) / (2 * l1 * dist)));
    float alongLen = l1 * cosine;
    float out = sqrtf(fmaxf(0, l1 * l1 - alongLen * alongLen));
    v3 side = unit6(sub(hint, scale(u, dot(hint, u))));
    *middle = add(add(a, scale(u, alongLen)), scale(side, out));
    *end = add(a, scale(u, dist));
}

float fc_figure_seat_height(const fc_figure_build *b, float headHeight) {
    return headHeight - trunk(b, FC_POSE_SEATED).head.y;
}

static void clear_skeleton(fc_skeleton *out) { memset(out, 0, sizeof *out); }

void fc_figure_seated(const fc_figure_build *b, int pose, float headHeight, const float *seat, const fc_hand_targets *targets,
                      fc_skeleton *out) {
    float h = b->head, w = b->width * b->head;
    trunk3 t = trunk(b, pose);
    float seatHeight = seat ? *seat : fc_figure_seat_height(b, headHeight);
    float reachDown = (b->shin + b->foot) * h;
    float need = (t.hip.y + seatHeight - reachDown) / (b->thigh * h);
    float lowest = 8 * (float)FC_PI / 180, highest = 24 * (float)FC_PI / 180;
    float drop = fminf(highest, fmaxf(lowest, asinf(fminf(1, fmaxf(-1, need))) + 0.004f));
    clear_skeleton(out);
    store3(out->hip, t.hip); store3(out->neck, t.neck); store3(out->head, t.head);
    out->nod = t.nod;
    out->seatHeight = seatHeight;
    out->planted = 1;
    float span = b->shoulders * w, hipSpan = b->hips * w;
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        v3 hj = add(t.hip, V3(sx * hipSpan / 2, 0, 0));
        v3 knee = add(hj, scale(V3(0, -sinf(drop), -cosf(drop)), b->thigh * h));
        float shin = b->shin * h;
        float ankleY = -seatHeight + b->foot * h;
        float gap = knee.y - ankleY;
        v3 ankle;
        if (shin >= gap) {
            float forward = sqrtf(fmaxf(0, shin * shin - gap * gap));
            ankle = add(knee, V3(0, -gap, -forward));
        } else {
            float a = 10 * (float)FC_PI / 180;
            ankle = add(knee, V3(0, -shin * cosf(a), -shin * sinf(a)));
            out->planted = 0;
        }
        v3 toe = add(ankle, V3(0, -b->foot * h * 0.6f, -0.62f * h));
        v3 shoulder = add(t.neck, V3(sx * span / 2, -0.1f * h, 0.02f * h));
        int left = sx < 0;
        v3 target, hint;
        if (pose == FC_POSE_REQUEST && !left) {
            target = add(t.head, V3(0.45f * h, 0.9f * h, -0.2f * h));
            hint = V3(1, -0.2f, 0.4f);
        } else if (pose == FC_POSE_RECEIVING && left) {
            target = add(t.head, V3(-0.62f * h, 0.75f * h, -0.45f * h));
            hint = V3(-1, -0.3f, 0.3f);
        } else if (pose == FC_POSE_RECEIVING) {
            target = add(t.neck, V3(0.2f * h, -0.1f * h, -0.75f * h));
            hint = V3(1, -0.6f, 0);
        } else if (pose == FC_POSE_STRUCK) {
            target = add(t.head, V3(sx * 0.12f * h, 0.25f * h, -0.6f * h));
            hint = V3(sx, -0.5f, 0);
        } else if (pose == FC_POSE_PHONE) {
            target = add(t.neck, V3(sx * 0.12f * h, -0.45f * h, -0.95f * h));
            hint = V3(sx, -0.8f, 0.2f);
        } else {
            target = add(hj, V3(-sx * 0.02f * h, 0.24f * h, -0.5f * b->thigh * h));
            hint = V3(sx * 0.5f, -0.2f, 1);
        }
        if (targets && targets->set[side]) target = load3(targets->at[side]);
        // Chapter 21: a grip at the lap, chest, phone or catch keeps the elbow bent (FC_GRIP_REACH of the arm at most);
        // only the raised request arm may straighten.
        float limit = (pose == FC_POSE_REQUEST && !left && !(targets && targets->set[side])) ? 0.999f : FC_GRIP_REACH;
        v3 elbow, hand;
        reach(shoulder, target, b->upperArm * h, b->forearm * h, hint, limit, &elbow, &hand);
        store3(out->shoulders[side], shoulder); store3(out->elbows[side], elbow); store3(out->hands[side], hand);
        store3(out->hips[side], hj); store3(out->knees[side], knee); store3(out->ankles[side], ankle); store3(out->toes[side], toe);
    }
}

void fc_figure_standing(const fc_figure_build *b, int pose, float crouch, const fc_hand_targets *targets, fc_skeleton *out) {
    fc_figure_standing_leaning(b, pose, crouch, 0, targets, out);
}

void fc_figure_standing_leaning(const fc_figure_build *b, int pose, float crouch, float side, const fc_hand_targets *targets,
                                fc_skeleton *out) {
    float h = b->head, w = b->width * b->head;
    float bend = fminf(1.1f, fmaxf(0, crouch + (pose == FC_POSE_STANCE ? 0.12f : 0.05f)));
    float thigh = b->thigh * h, shin = b->shin * h, foot = b->foot * h;
    float hipSpan = b->hips * w, span = b->shoulders * w;
    v3 knee = V3(0, foot + shin * cosf(bend * 0.5f), -shin * sinf(bend * 0.5f));
    float hipY = knee.y + thigh * cosf(bend * 0.9f);
    v3 hip = V3(0, hipY, thigh * sinf(bend * 0.9f) * 0.5f);
    // A crouch past 1 also stoops: the trunk folds forward at the hip by the excess, so a glove can meet a ground ball.
    float lean = b->lean + bend * 0.35f + fmaxf(0, crouch - 1.0f);
    // Chapter 25: a side lean tips the trunk toward the figure's right (positive) or left about the hip, the feet staying
    // in the stance; the neck and head stay upright on it.
    v3 trunkDir = V3(cosf(lean) * sinf(side), cosf(lean) * cosf(side), -sinf(lean));
    v3 neck = add(hip, scale(trunkDir, b->torso * h));
    float nod = lean * 0.3f;
    v3 headDir = V3(0, cosf(nod), -sinf(nod));
    v3 head = add(add(neck, V3(0, b->neck * h, 0)), scale(headDir, 0.5f * h));
    clear_skeleton(out);
    store3(out->hip, hip); store3(out->neck, neck); store3(out->head, head);
    out->nod = nod;
    out->seatHeight = 0;
    out->planted = 1;
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        v3 hj = add(hip, V3(sx * hipSpan / 2, 0, 0));
        v3 k = V3(sx * hipSpan * 0.55f, knee.y, knee.z);
        v3 ankle = V3(sx * hipSpan * 0.6f, foot, 0);
        v3 toe = add(ankle, V3(0, -foot * 0.6f, -0.62f * h));
        v3 shoulder = add(neck, V3(sx * span / 2, -0.1f * h, 0.02f * h));
        v3 target, hint;
        if (pose == FC_POSE_REACT) {
            target = add(head, V3(sx * 0.55f * h, 0.8f * h, -0.15f * h));
            hint = V3(sx, -0.3f, 0.3f);
        } else if (pose == FC_POSE_TRACK) {
            target = add(neck, V3(sx * 0.35f * h, -0.55f * h, -0.65f * h));
            hint = V3(sx, -0.5f, 0.4f);
        } else {
            // The hands at rest before the thighs travel across with a side-leaning trunk, so the arms keep their shape.
            target = add(hj, V3(sx * 0.35f * h + neck.x - hip.x, 0.15f * h, -0.45f * h));
            hint = V3(sx, 0, 0.6f);
        }
        if (targets && targets->set[side]) target = load3(targets->at[side]);
        v3 elbow, hand;
        reach(shoulder, target, b->upperArm * h, b->forearm * h, hint, 0.999f, &elbow, &hand);
        store3(out->shoulders[side], shoulder); store3(out->elbows[side], elbow); store3(out->hands[side], hand);
        store3(out->hips[side], hj); store3(out->knees[side], k); store3(out->ankles[side], ankle); store3(out->toes[side], toe);
    }
}

void fc_figure_support_feet(const fc_figure_build *b, float wheelchairSeat, fc_skeleton *s) {
    float h = b->head;
    float ground = fmaxf(-s->seatHeight, -wheelchairSeat);
    float lowestAnkle = ground + 0.05f + b->foot * h;
    for (int side = 0; side < 2; side++) {
        v3 knee = load3(s->knees[side]);
        float shin = b->shin * h;
        float drop = fminf(shin * 0.94f, fmaxf(shin * 0.05f, knee.y - lowestAnkle));
        float forward = sqrtf(fmaxf(0, shin * shin - drop * drop));
        v3 ankle = add(knee, V3(0, -drop, -forward));
        store3(s->ankles[side], ankle);
        store3(s->toes[side], add(ankle, V3(0, -b->foot * h * 0.6f, -0.62f * h)));
    }
    s->planted = 1;
}

// MARK: Parts

typedef struct {
    fc_part *out;
    int cap, n;
} figure_list;

static void part(figure_list *L, const char *name, int shape, v3 c, axes3 f, v3 r, int paint) {
    if (L->out && L->n < L->cap) {
        fc_part *p = &L->out[L->n];
        memset(p, 0, sizeof *p);
        strncpy(p->name, name, sizeof p->name - 1);
        p->shape = shape;
        p->slot = paint;
        store3(p->centre, c);
        store3(p->ax, f.x); store3(p->ay, f.y); store3(p->az, f.z);
        store3(p->radii, r);
    }
    L->n++;
}

static axes3 identity_axes(void) {
    axes3 f = {V3(1, 0, 0), V3(0, 1, 0), V3(0, 0, 1)};
    return f;
}

/// FigureConstruction.segment: a limb between two joints, overlapping its neighbours.
static void segment(figure_list *L, const char *name, v3 a, v3 b, float r, float d, float overlap, int paint) {
    axes3 f = along_axes(a, b);
    float half = len(sub(b, a)) / 2 + fminf(r, d) * overlap;
    part(L, name, 0, scale(add(a, b), 0.5f), f, V3(r, half, d), paint);
}

void fc_figure_face_point(const fc_figure_build *b, const fc_skeleton *s, float u, float v, float lift, float out[3]) {
    axes3 f = head_frame(s->nod);
    float w = b->width * b->head / 2, h = b->head / 2, d = b->depth * b->head / 2;
    float depth = d * sqrtf(fmaxf(0, 1 - u * u - v * v));
    v3 p = add(add(load3(s->head), scale(f.x, u * w)), scale(f.y, v * h));
    store3(out, sub(p, scale(f.z, depth + lift)));
}

static v3 face_point(const fc_figure_build *b, const fc_skeleton *s, float u, float v, float lift) {
    float p[3];
    fc_figure_face_point(b, s, u, v, lift, p);
    return load3(p);
}

/// A segment from `a` toward `b`, covering the share `from` to `to` of the way (0 at `a`, 1 at `b`).
static void partial(figure_list *L, const char *name, v3 a, v3 b, float from, float to, float r, float d, float overlap, int paint) {
    v3 p = add(a, scale(sub(b, a), from)), q = add(a, scale(sub(b, a), to));
    segment(L, name, p, q, r, d, overlap, paint);
}

/// Widen a band's footprint to an ellipsoid's horizontal cross-section at height y, all in the head frame (z backward):
/// the half width *x and the front and back limits. A height the ellipsoid does not reach changes nothing.
static void cross_section(float y, float oy, float oz, float rx, float ry, float rz, float *x, float *front, float *back) {
    if (ry <= 0) return;
    float t = (y - oy) / ry;
    if (t <= -1 || t >= 1) return;
    float k = sqrtf(1 - t * t);
    *x = fmaxf(*x, k * rx);
    *front = fminf(*front, oz - k * rz);
    *back = fmaxf(*back, oz + k * rz);
}

/// A short ring round a limb at the share `at` of the way from `a` to `b`: a sleeve opening, a cuff or a hem.
static void ring(figure_list *L, const char *name, v3 a, v3 b, float at, float radius, float halfLength, int paint) {
    axes3 f = along_axes(a, b);
    part(L, name, 0, add(a, scale(sub(b, a), at)), f, V3(radius, halfLength, radius), paint);
}

void fc_figure_sole_colour(const float shoes[3], float out[3]) {
    float y = 0.2126f * shoes[0] + 0.7152f * shoes[1] + 0.0722f * shoes[2];
    // Toward a warm off-white under darker shoes, toward the ink under lighter ones. The switch sits where both mixes
    // give the same contrast, so every shoe's sole differs from it by at least 0.28 in luminance (chapter 23).
    const float light[3] = {0.86f, 0.84f, 0.8f}, dark[3] = {0.12f, 0.11f, 0.11f};
    int lighter = y < 0.465f;
    const float *toward = lighter ? light : dark;
    float k = lighter ? 0.75f : 0.8f;
    for (int i = 0; i < 3; i++) out[i] = shoes[i] + (toward[i] - shoes[i]) * k;
}

int fc_figure_fine_part(const char *name) {
    static const char *fine[] = {"nose", "thumb", "cuff", "hem", "sole", "collar", "cap-band", "hair-side", "hair-top"};
    for (size_t i = 0; i < sizeof fine / sizeof *fine; i++)
        if (strcmp(name, fine[i]) == 0) return 1;
    return 0;
}

int fc_figure_parts(const fc_figure_build *b, const fc_figure_look *look, const fc_face_sheet *face, const fc_skeleton *s,
                    float gazeX, float gazeY, fc_part *out, int cap) {
    figure_list L = {out, cap, 0};
    float h = b->head, w = b->width * b->head, d = b->depth * b->head;
    axes3 hf = head_frame(s->nod);
    v3 head = load3(s->head);
#define HEAD_PART(name, ox, oy, oz, rx, ry, rz, paint, shape) \
    part(&L, name, shape, add(add(add(head, scale(hf.x, ox)), scale(hf.y, oy)), scale(hf.z, oz)), hf, V3(rx, ry, rz), paint)
    // Head. Chapter 21: the cheek rounds into the jaw. The jaw stays behind the face surface wherever the eyes, mouth
    // and cheek marks sit, and no lower than the head, so it fills out the lower face and keeps the chin clear of the
    // collar.
    HEAD_PART("head", 0, 0, 0, w / 2, h / 2, d / 2, FC_PAINT_SKIN, 0);
    HEAD_PART("jaw", 0, -0.24f * h, 0.05f * d, 0.43f * w, 0.26f * h, 0.42f * d, FC_PAINT_SKIN, 0);
    // Hair in a few broad masses (chapter 23): the crown mass, then side masses over the temples above the ears, clear of
    // the eyes, and, for curls, two top lobes. The back mass and bun are unchanged.
    // The main hair mass in the head frame (offset y and z, radii), for seating a band over it.
    float hairY, hairZ, hairR[3];
#define HAIR_MASS(oy, oz, rx, ry, rz) \
    hairY = (oy); hairZ = (oz); hairR[0] = (rx); hairR[1] = (ry); hairR[2] = (rz); \
    HEAD_PART("hair", 0, hairY, hairZ, hairR[0], hairR[1], hairR[2], FC_PAINT_HAIR, 0)
    switch (look->hair) {
    case FC_HAIR_BALD:
        HAIR_MASS(-0.08f * h, 0.2f * h, w / 2 + 0.01f * h, 0.16f * h, d * 0.32f);
        break;
    case FC_HAIR_CROP:
        HAIR_MASS(0.17f * h, 0.06f * h, w / 2 + 0.02f * h, 0.36f * h, d / 2 + 0.01f * h);
        break;
    case FC_HAIR_CURLY:
        HAIR_MASS(0.16f * h, 0.1f * h, w / 2 + 0.07f * h, 0.46f * h, d / 2 + 0.03f * h);
        for (int side = 0; side < 2; side++) {
            float sx = side == 0 ? -1.0f : 1.0f;
            HEAD_PART("hair-top", sx * 0.22f * w, 0.4f * h, 0.08f * d, 0.3f * w, 0.2f * h, 0.36f * d, FC_PAINT_HAIR, 0);
        }
        break;
    default:  // short, long, bun
        HAIR_MASS(0.13f * h, 0.08f * h, w / 2 + 0.035f * h, 0.43f * h, d / 2 + 0.02f * h);
        break;
    }
#undef HAIR_MASS
    if (look->hair != FC_HAIR_BALD && look->hair != FC_HAIR_CROP)
        for (int side = 0; side < 2; side++) {
            float sx = side == 0 ? -1.0f : 1.0f;
            HEAD_PART("hair-side", sx * 0.42f * w, 0.22f * h, 0.02f * d, 0.07f * w, 0.15f * h, 0.16f * d, FC_PAINT_HAIR, 0);
        }
    if (look->hair == FC_HAIR_LONG) HEAD_PART("hair-back", 0, -0.3f * h, 0.3f * h, w * 0.47f, 0.55f * h, 0.2f * h, FC_PAINT_HAIR, 0);
    if (look->hair == FC_HAIR_BUN) HEAD_PART("hair-bun", 0, 0.4f * h, 0.36f * h, 0.2f * h, 0.2f * h, 0.2f * h, FC_PAINT_HAIR, 0);
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        HEAD_PART("ear", sx * w / 2, -0.02f * h, 0.02f * h, 0.06f * h, 0.11f * h, 0.08f * h, FC_PAINT_SKIN, 0);
    }
    // A simple projecting nose between the eyes and the mouth, so the profile reads (chapter 21).
    {
        float nose[3];
        fc_figure_face_point(b, s, 0, -0.1f, 0, nose);
        part(&L, "nose", 0, add(load3(nose), scale(hf.z, -0.025f * h)), hf, V3(0.065f * h, 0.07f * h, 0.06f * h), FC_PAINT_SKIN);
    }
    switch (look->accessory) {
    case FC_ACCESSORY_CAP:
        // Visitors' caps take the shirt colour with a contrasting bill (chapter 17). The band seats the crown on the
        // head in the cap's own colour (chapter 23).
        HEAD_PART("cap", 0, 0.24f * h, 0.04f * h, w / 2 + 0.04f * h, 0.3f * h, d / 2 + 0.04f * h,
                  look->pattern == FC_PATTERN_SIDES ? FC_PAINT_SHIRT : FC_PAINT_ACCENT, 0);
        {
            // The band rings the cap's lower edge, hugging the head, the hair and the cap at its height and just proud
            // of them, so it seats the crown rather than floating as a disc.
            float y = 0.13f * h, x = 0, front = 0, back = 0, proud = 0.015f * h;
            cross_section(y, 0, 0, w / 2, h / 2, d / 2, &x, &front, &back);
            cross_section(y, hairY, hairZ, hairR[0], hairR[1], hairR[2], &x, &front, &back);
            cross_section(y, 0.24f * h, 0.04f * h, w / 2 + 0.04f * h, 0.3f * h, d / 2 + 0.04f * h, &x, &front, &back);
            HEAD_PART("cap-band", 0, y, (front + back) / 2, x + proud, 0.045f * h, (back - front) / 2 + proud,
                      look->pattern == FC_PATTERN_SIDES ? FC_PAINT_SHIRT : FC_PAINT_ACCENT, 0);
        }
        HEAD_PART("cap-brim", 0, 0.2f * h, -d / 2 - 0.08f * h, w * 0.36f, 0.025f * h, 0.16f * h, FC_PAINT_ACCENT, 1);
        break;
    case FC_ACCESSORY_SUNHAT:
        HEAD_PART("hat", 0, 0.3f * h, 0.03f * h, w / 2 + 0.03f * h, 0.26f * h, d / 2 + 0.03f * h, FC_PAINT_ACCENT, 0);
        HEAD_PART("hat-brim", 0, 0.18f * h, 0.03f * h, w * 0.85f, 0.03f * h, d * 0.82f, FC_PAINT_ACCENT, 0);
        break;
    case FC_ACCESSORY_HEADBAND: {
        // Chapter 23: the band seated round the head at the hairline, over the hair. Its ring hugs the head and the hair
        // mass at its height and stands 0.03 head heights proud of them, so it reads as a band about 2 cm deep rather than
        // the Revision 2 disc standing off the forehead.
        float y = 0.27f * h, x = 0, front = 0, back = 0, proud = 0.03f * h;
        cross_section(y, 0, 0, w / 2, h / 2, d / 2, &x, &front, &back);
        cross_section(y, hairY, hairZ, hairR[0], hairR[1], hairR[2], &x, &front, &back);
        HEAD_PART("headband", 0, y, (front + back) / 2, x + proud, 0.07f * h, (back - front) / 2 + proud, FC_PAINT_ACCENT, 0);
        break;
    }
    case FC_ACCESSORY_GLASSES:
        for (int side = 0; side < 2; side++) {
            float sx = side == 0 ? -1.0f : 1.0f;
            HEAD_PART("glasses", sx * face->eyeSpacing * w / 2, (face->eyeHeight + 0.17f) * h / 2, -d / 2 - 0.02f * h, 0.13f * h,
                      0.025f * h, 0.02f * h, FC_PAINT_ACCENT, 1);
        }
        break;
    default:
        break;
    }
#undef HEAD_PART
    // Neck, neckline, trunk and pelvis. The shirt fabric returns inside a neckline ring round the base of the neck
    // (chapter 23).
    v3 neckFrom = sub(load3(s->neck), V3(0, 0.05f * h, 0));
    v3 neckTo = sub(head, scale(hf.y, 0.35f * h));
    segment(&L, "neck", neckFrom, neckTo, 0.17f * h, 0.17f * h, 0.2f, FC_PAINT_SKIN);
    v3 hip = load3(s->hip), neck = load3(s->neck);
    axes3 tf = along_axes(hip, neck);
    part(&L, "collar", 0, add(neck, scale(tf.y, 0.005f * h)), tf, V3(0.21f * h, 0.04f * h, 0.19f * h), FC_PAINT_SHIRT);
    if (look->accessory == FC_ACCESSORY_SCARF)
        part(&L, "scarf", 0, add(neck, V3(0, 0.04f * h, 0)), identity_axes(), V3(0.3f * h, 0.1f * h, 0.27f * h), FC_PAINT_ACCENT);
    float torsoLength = len(sub(neck, hip));
    float chestHalf = b->shoulders * w / 2;
    v3 chest = add(hip, scale(sub(neck, hip), 0.68f));
    v3 belly = add(hip, scale(sub(neck, hip), 0.36f));
    v3 chestR = V3(chestHalf * 0.92f, torsoLength * 0.36f, b->chest * h * 0.55f);
    v3 bellyR = V3(chestHalf * 0.78f, torsoLength * 0.32f, b->chest * h * 0.56f);
    part(&L, "chest", 0, chest, tf, chestR, FC_PAINT_SHIRT);
    part(&L, "belly", 0, belly, tf, bellyR, look->pattern == FC_PATTERN_PANEL ? FC_PAINT_ACCENT : FC_PAINT_SHIRT);
    if (look->pattern == FC_PATTERN_STRIPE)
        part(&L, "stripe", 0, add(chest, scale(tf.z, -0.02f * h)), tf, V3(chestHalf * 0.93f, torsoLength * 0.07f, b->chest * h * 0.56f),
             FC_PAINT_ACCENT);
    if (look->pattern == FC_PATTERN_BAND) {
        // One broad band across the chest and round the sides, set forward so it stops at the back and leaves the
        // panel between the shoulder blades to the number (chapter 17).
        v3 at = add(add(hip, scale(sub(neck, hip), 0.74f)), scale(tf.z, -0.025f * h));
        part(&L, "stripe", 0, at, tf, V3(chestHalf * 0.95f, torsoLength * 0.12f, b->chest * h * 0.565f), FC_PAINT_ACCENT);
    }
    if (look->pattern == FC_PATTERN_SIDES) {
        // The visitors' paired light sides follow the chest and belly: each band shares its section's centre and frame,
        // a little wider and shallower, so it shows only along the two sides and never stands off the body (L08).
        part(&L, "side-band", 0, chest, tf, V3(chestR.x * 1.06f, chestR.y * 0.94f, chestR.z * 0.75f), FC_PAINT_ACCENT);
        part(&L, "side-band", 0, belly, tf, V3(bellyR.x * 1.07f, bellyR.y * 0.94f, bellyR.z * 0.75f), FC_PAINT_ACCENT);
    }
    part(&L, "pelvis", 0, add(hip, V3(0, -0.02f * h, 0.04f * h)), identity_axes(),
         V3(b->hips * w / 2 + b->limb * h * 1.15f, 0.24f * h, b->chest * h * 0.5f), FC_PAINT_LOWER);
    // Arms and legs, dressed from the body outward (chapter 23). A short sleeve ends partway down the upper arm and a
    // long one just above the wrist; the sleeve joins the shoulder, its opening hugs the arm and the cuff stops short of
    // the palm. Field's band pattern keeps its dark sleeve ends at the opening.
    float r = b->limb * h, overlap = 0.65f;
    int longSleeves = look->sleeves == FC_SLEEVES_LONG;
    int trousers = look->legwear == FC_LEGWEAR_TROUSERS;
    int shinPaint = trousers ? FC_PAINT_LOWER : FC_PAINT_SKIN;
    int openingPaint = look->pattern == FC_PATTERN_BAND ? FC_PAINT_ACCENT : FC_PAINT_SHIRT;
    const char *opening = look->pattern == FC_PATTERN_BAND ? "sleeve-end" : "cuff";
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        v3 shoulder = load3(s->shoulders[side]), elbow = load3(s->elbows[side]), hand = load3(s->hands[side]);
        v3 hj = load3(s->hips[side]), knee = load3(s->knees[side]), ankle = load3(s->ankles[side]), toe = load3(s->toes[side]);
        float upper = len(sub(elbow, shoulder)), fore = len(sub(hand, elbow));
        // The shoulder: the sleeve's crown, a little in from the joint toward the neck, joins the shirt's body at every
        // reach, so a raised arm never opens a gap.
        v3 crown = add(shoulder, scale(sub(neck, shoulder), 0.12f));
        part(&L, "shoulder", 0, crown, along_axes(shoulder, elbow), V3(r * 1.12f, r * 1.16f, r * 1.12f), FC_PAINT_SHIRT);
        if (longSleeves) {
            segment(&L, "upper-arm", shoulder, elbow, r * 1.06f, r * 1.06f, overlap, FC_PAINT_SHIRT);
            partial(&L, "forearm", elbow, hand, 0, 0.84f, r * 0.9f, r * 0.9f, overlap, FC_PAINT_SHIRT);
            partial(&L, "wrist", elbow, hand, 0.7f, 1.0f, r * 0.68f, r * 0.68f, 0.3f, FC_PAINT_SKIN);
            ring(&L, opening, elbow, hand, 0.82f, r * 0.98f, fore * 0.07f, openingPaint);
        } else {
            segment(&L, "arm", shoulder, elbow, r * 0.94f, r * 0.94f, overlap, FC_PAINT_SKIN);
            partial(&L, "upper-arm", shoulder, elbow, -0.08f, 0.56f, r * 1.1f, r * 1.1f, 0.2f, FC_PAINT_SHIRT);
            ring(&L, opening, shoulder, elbow, 0.55f, r * 1.17f, upper * 0.06f, openingPaint);
            segment(&L, "forearm", elbow, hand, r * 0.82f, r * 0.82f, overlap, FC_PAINT_SKIN);
        }
        // The hand: a rounded heel, fingers tapering beyond it and the thumb on its own side, out from the palm's inner
        // edge in the palm's plane and toward the fingers, so a phone, an item or a miniature resting on the palm lies
        // beside it, never through it. "hand" stays the palm and keeps its centre, the grip anchor.
        axes3 hf2 = along_axes(elbow, hand);
        part(&L, "hand", 0, add(hand, scale(hf2.y, 0.08f * h)), hf2, V3(0.115f * h, 0.095f * h, 0.075f * h), FC_PAINT_SKIN);
        part(&L, "fingers", 0, add(hand, scale(hf2.y, 0.18f * h)), hf2, V3(0.1f * h, 0.075f * h, 0.055f * h), FC_PAINT_SKIN);
        v3 medial = scale(hf2.x, -sx);
        v3 thumbBase = add(add(hand, scale(hf2.y, 0.04f * h)), scale(medial, 0.07f * h));
        v3 thumbTip = add(add(hand, scale(hf2.y, 0.14f * h)), scale(medial, 0.16f * h));
        part(&L, "thumb", 0, scale(add(thumbBase, thumbTip), 0.5f), along_axes(thumbBase, thumbTip), V3(0.034f * h, 0.07f * h, 0.034f * h),
             FC_PAINT_SKIN);
        // Legs: a hem marks the change from trouser to shoe; a distinct sole runs under the rounded shoe upper.
        segment(&L, "thigh", hj, knee, r * 1.3f, r * 1.3f, overlap, FC_PAINT_LOWER);
        segment(&L, "shin", knee, ankle, r * 1.05f, r * 1.05f, overlap, shinPaint);
        if (trousers) ring(&L, "hem", knee, ankle, 0.9f, r * 1.2f, len(sub(ankle, knee)) * 0.05f, FC_PAINT_LOWER);
        axes3 ff = along_axes(sub(ankle, V3(0, 0.03f * h, 0)), toe);
        v3 footAt = sub(scale(add(ankle, toe), 0.5f), V3(0, 0.02f * h, 0));
        part(&L, "foot", 0, footAt, ff, V3(0.13f * h, 0.34f * h, 0.09f * h), FC_PAINT_SHOES);
        // A planted sole lies flat on its support, underside on the floor, the ground or the footplate (the plane the toe
        // joint stands 0.4 foot lengths above), so it stays on it through a turn. A hanging sole follows the shoe, its
        // underside the shoe's own.
        v3 soleR = V3(0.136f * h, 0.348f * h, 0.024f * h);
        if (s->planted) {
            float plane = toe.y - 0.4f * b->foot * h;
            axes3 sf = along_axes(V3(ankle.x, plane, ankle.z), V3(toe.x, plane, toe.z));
            part(&L, "sole", 0, V3(footAt.x, plane + soleR.z, footAt.z), sf, soleR, FC_PAINT_SOLE);
        } else {
            part(&L, "sole", 0, sub(footAt, scale(ff.z, 0.09f * h - soleR.z)), ff, soleR, FC_PAINT_SOLE);
        }
    }
    if (look->legwear == FC_LEGWEAR_SKIRT) {
        v3 mid = scale(add(add(load3(s->hips[0]), load3(s->hips[1])), add(load3(s->knees[0]), load3(s->knees[1]))), 0.25f);
        axes3 lap = along_axes(hip, scale(add(load3(s->knees[0]), load3(s->knees[1])), 0.5f));
        part(&L, "skirt", 0, mid, lap, V3(b->hips * w / 2 + r * 1.7f, len(sub(load3(s->knees[0]), load3(s->hips[0]))) * 0.55f, r * 1.6f),
             FC_PAINT_LOWER);
    }
    // Pupils keep one size in normalized face space; only the mouth carries the expression.
    float pupil = face->pupil * h;
    float gx = fmaxf(-1, fminf(1, gazeX)) * 0.09f, gy = fmaxf(-1, fminf(1, gazeY)) * 0.07f;
    for (int side = 0; side < 2; side++) {
        float sx = side == 0 ? -1.0f : 1.0f;
        v3 p = face_point(b, s, sx * face->eyeSpacing + gx, face->eyeHeight + gy, 0);
        part(&L, "pupil", 0, p, hf, V3(pupil, pupil * 1.25f, pupil * 0.5f), FC_PAINT_INK);
    }
    return L.n;
}

// MARK: Mouths

typedef struct { int fill, upperCount, lowerCount; float upper[5][2], lower[5][2]; } mouth_shape;

enum { FILL_INK, FILL_OPEN, FILL_TONGUE };

/// FaceArt.mouths for the rounded style, in face space (x -1...1 across, y chin -1 to crown 1). The first shape of each
/// signal is its visible mouth; tongue out adds the tongue.
static int rounded_mouth(int signal, mouth_shape out[2]) {
    static const mouth_shape pensive = {FILL_INK, 3, 3, {{-0.22f, -0.42f}, {0, -0.43f}, {0.22f, -0.42f}},
                                        {{-0.22f, -0.48f}, {0, -0.49f}, {0.22f, -0.48f}}};
    static const mouth_shape happy = {FILL_INK, 5, 5, {{-0.32f, -0.34f}, {-0.16f, -0.46f}, {0, -0.49f}, {0.16f, -0.46f}, {0.32f, -0.34f}},
                                      {{-0.3f, -0.39f}, {-0.16f, -0.55f}, {0, -0.59f}, {0.16f, -0.55f}, {0.3f, -0.39f}}};
    static const mouth_shape alarmed = {FILL_OPEN, 5, 5, {{-0.15f, -0.44f}, {-0.1f, -0.36f}, {0, -0.33f}, {0.1f, -0.36f}, {0.15f, -0.44f}},
                                        {{-0.15f, -0.5f}, {-0.1f, -0.58f}, {0, -0.62f}, {0.1f, -0.58f}, {0.15f, -0.5f}}};
    static const mouth_shape whistling = {FILL_INK, 5, 5,
                                          {{-0.075f, -0.46f}, {-0.05f, -0.41f}, {0, -0.39f}, {0.05f, -0.41f}, {0.075f, -0.46f}},
                                          {{-0.075f, -0.46f}, {-0.05f, -0.51f}, {0, -0.53f}, {0.05f, -0.51f}, {0.075f, -0.46f}}};
    static const mouth_shape tongueLips = {FILL_INK, 3, 3, {{-0.24f, -0.4f}, {0, -0.41f}, {0.24f, -0.4f}},
                                           {{-0.24f, -0.46f}, {0, -0.47f}, {0.24f, -0.46f}}};
    static const mouth_shape tongue = {FILL_TONGUE, 3, 3, {{0.02f, -0.46f}, {0.09f, -0.46f}, {0.17f, -0.46f}},
                                       {{0.03f, -0.56f}, {0.1f, -0.63f}, {0.16f, -0.56f}}};
    static const mouth_shape exasperated = {FILL_INK, 5, 5,
                                            {{-0.27f, -0.5f}, {-0.14f, -0.42f}, {0, -0.39f}, {0.14f, -0.42f}, {0.27f, -0.5f}},
                                            {{-0.27f, -0.56f}, {-0.14f, -0.48f}, {0, -0.45f}, {0.14f, -0.48f}, {0.27f, -0.56f}}};
    switch (signal) {
    case FC_SIGNAL_HAPPY: out[0] = happy; return 1;
    case FC_SIGNAL_ALARMED: out[0] = alarmed; return 1;
    case FC_SIGNAL_WHISTLING: out[0] = whistling; return 1;
    case FC_SIGNAL_TONGUE_OUT: out[0] = tongueLips; out[1] = tongue; return 2;
    case FC_SIGNAL_EXASPERATED: out[0] = exasperated; return 1;
    default: out[0] = pensive; return 1;
    }
}

/// The face-space height every visible mouth is centred on: the whistle's, which the Revision 2 faces were drawn around.
#define MOUTH_CENTRE (-0.46f)

float fc_figure_mouth_shift(int signal) {
    mouth_shape m[2];
    rounded_mouth(signal, m);
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < m[0].upperCount; i++) { lo = fminf(lo, m[0].upper[i][1]); hi = fmaxf(hi, m[0].upper[i][1]); }
    for (int i = 0; i < m[0].lowerCount; i++) { lo = fminf(lo, m[0].lower[i][1]); hi = fmaxf(hi, m[0].lower[i][1]); }
    return MOUTH_CENTRE - (lo + hi) / 2;
}

int fc_figure_mouth(const fc_figure_build *b, const fc_face_sheet *face, const fc_skeleton *s, int signal, fc_face_strip *out, int cap) {
    mouth_shape m[2];
    int n = rounded_mouth(signal, m);
    // Chapter 22: the visible mouth's centre stays on one face point for every signal; a tongue moves with its lips.
    float offset = face->mouthHeight + 0.45f + fc_figure_mouth_shift(signal);
    for (int k = 0; k < n && k < cap; k++) {
        fc_face_strip *strip = &out[k];
        memset(strip, 0, sizeof *strip);
        strncpy(strip->name, m[k].fill == FILL_TONGUE ? "tongue" : "mouth", sizeof strip->name - 1);
        strip->paint = m[k].fill == FILL_INK ? FC_PAINT_INK : (m[k].fill == FILL_OPEN ? FC_PAINT_OPEN : FC_PAINT_TONGUE);
        float lift = m[k].fill == FILL_TONGUE ? 0.006f : 0.004f;
        strip->upperCount = m[k].upperCount;
        strip->lowerCount = m[k].lowerCount;
        for (int i = 0; i < m[k].upperCount; i++) fc_figure_face_point(b, s, m[k].upper[i][0], m[k].upper[i][1] + offset, lift, strip->upper[i]);
        for (int i = 0; i < m[k].lowerCount; i++) fc_figure_face_point(b, s, m[k].lower[i][0], m[k].lower[i][1] + offset, lift, strip->lower[i]);
    }
    return n < cap ? n : cap;
}

// MARK: Anchors, slots, grip and marks

static int named(const fc_part *p, const char *name) { return strncmp(p->name, name, sizeof p->name) == 0; }

static v3 part_point(const fc_part *p, v3 local) {
    return add(add(add(load3(p->centre), scale(load3(p->ax), local.x)), scale(load3(p->ay), local.y)), scale(load3(p->az), local.z));
}

/// FigureAnchoring.top: the highest point of a part.
static float part_top(const fc_part *p) {
    float ex = p->ax[1] * p->radii[0], ey = p->ay[1] * p->radii[1], ez = p->az[1] * p->radii[2];
    if (p->shape == 1) return p->centre[1] + fabsf(ex) + fabsf(ey) + fabsf(ez);
    return p->centre[1] + sqrtf(ex * ex + ey * ey + ez * ez);
}

void fc_figure_anchor_points(const fc_part *parts, int count, const fc_figure_build *b, const fc_skeleton *s, fc_figure_anchors *out) {
    static const char *headwear[] = {"head",     "hair", "hair-back", "hair-bun", "hair-side", "hair-top", "cap", "cap-band",
                                     "cap-brim", "hat",  "hat-brim",  "headband"};
    memset(out, 0, sizeof *out);
    float crownY = s->head[1] + b->head / 2;
    v3 pupils[2];
    int npupils = 0;
    const fc_part *chest = NULL;
    const fc_part *hands[2] = {NULL, NULL}, *feet[2] = {NULL, NULL};
    int nhands = 0, nfeet = 0;
    for (int i = 0; i < count; i++) {
        const fc_part *p = &parts[i];
        for (size_t k = 0; k < sizeof headwear / sizeof *headwear; k++)
            if (named(p, headwear[k])) crownY = fmaxf(crownY, part_top(p));
        if (named(p, "pupil") && npupils < 2) pupils[npupils++] = load3(p->centre);
        else if (named(p, "pupil")) npupils++;
        if (!chest && (named(p, "chest") || named(p, "band"))) chest = p;
        if (named(p, "hand")) { if (nhands == 0) hands[0] = p; hands[1] = p; nhands++; }
        if (named(p, "foot")) { if (nfeet == 0) feet[0] = p; feet[1] = p; nfeet++; }
    }
    store3(out->head, load3(s->head));
    store3(out->crown, V3(s->head[0], crownY, s->head[2]));
    store3(out->gaze, npupils == 2 ? scale(add(pupils[0], pupils[1]), 0.5f) : load3(s->head));
    store3(out->face, face_point(b, s, 0, 0, 0));
    store3(out->torso, chest ? sub(load3(chest->centre), scale(load3(chest->az), chest->radii[2]))
                             : scale(add(load3(s->hip), load3(s->neck)), 0.5f));
    store3(out->leftGrip, hands[0] ? load3(hands[0]->centre) : load3(s->hands[0]));
    store3(out->rightGrip, hands[1] ? load3(hands[1]->centre) : load3(s->hands[1]));
    store3(out->thought, V3(s->head[0], crownY + 0.05f, s->head[2]));
    store3(out->leftFoot, feet[0] ? sub(load3(feet[0]->centre), V3(0, feet[0]->radii[2], 0)) : load3(s->ankles[0]));
    store3(out->rightFoot, feet[1] ? sub(load3(feet[1]->centre), V3(0, feet[1]->radii[2], 0)) : load3(s->ankles[1]));
}

static void store_placement(fc_placement *out, v3 c, v3 ax, v3 ay, v3 az) {
    store3(out->centre, c); store3(out->ax, ax); store3(out->ay, ay); store3(out->az, az);
}

/// Each slot's turn about the vertical, degrees: lap pieces fan out, shoulder pieces lie along the shoulder line,
/// head pieces cross at an angle, so the pile never reads as a stack of parallel units (chapter 27, DD-R3-4).
static const float slotTurn[FC_DELIVERY_PIECES] = {28, -34, 12, -18, 68, -68, -24, 24, 38, -38, 0, 0, 9, -14, 52, -58};

float fc_figure_slot_turn(int index) {
    int i = index < 0 ? 0 : (index > FC_DELIVERY_PIECES - 1 ? FC_DELIVERY_PIECES - 1 : index);
    return i == 10 || i == 11 ? 0 : slotTurn[i];
}

void fc_figure_slot(int index, const fc_figure_build *b, const fc_skeleton *s, fc_placement *out) {
    float h = b->head, w = b->width * b->head, d = b->depth * b->head;
    axes3 hf = head_frame(s->nod);
    v3 across = V3(1, 0, 0), up = V3(0, 1, 0), back = V3(0, 0, 1);
    v3 lap = add(scale(add(add(load3(s->knees[0]), load3(s->knees[1])), add(load3(s->hips[0]), load3(s->hips[1]))), 0.25f),
                 scale(up, b->limb * h * 1.4f));
    v3 hip = load3(s->hip), neck = load3(s->neck), head = load3(s->head);
    v3 chest = sub(add(hip, scale(sub(neck, hip), 0.62f)), scale(back, b->chest * h * 0.62f));
#define ON_HEAD(ox, oy, oz) add(add(add(head, scale(hf.x, ox)), scale(hf.y, oy)), scale(hf.z, oz))
    v3 spots[FC_DELIVERY_PIECES] = {
        sub(lap, scale(across, b->hips * w * 0.3f)), add(lap, scale(across, b->hips * w * 0.3f)), add(chest, scale(up, 0.05f * h)),
        sub(lap, scale(back, b->thigh * h * 0.25f)),
        add(load3(s->shoulders[0]), scale(up, b->limb * h * 1.2f)), add(load3(s->shoulders[1]), scale(up, b->limb * h * 1.2f)),
        add(sub(chest, scale(across, w * 0.32f)), scale(up, 0.25f * h)), add(add(chest, scale(across, w * 0.32f)), scale(up, 0.25f * h)),
        ON_HEAD(-w * 0.22f, h * 0.56f, 0), ON_HEAD(w * 0.22f, h * 0.56f, 0), ON_HEAD(-w * 0.62f, h * 0.05f, 0),
        ON_HEAD(w * 0.62f, h * 0.05f, 0), ON_HEAD(0, h * 0.12f, -d * 0.62f), ON_HEAD(0, -h * 0.2f, -d * 0.6f),
        ON_HEAD(0, h * 0.72f, -d * 0.1f), ON_HEAD(0, h * 0.62f, d * 0.3f),
    };
#undef ON_HEAD
    int i = index < 0 ? 0 : (index > FC_DELIVERY_PIECES - 1 ? FC_DELIVERY_PIECES - 1 : index);
    int sideways = i == 10 || i == 11;
    v3 ax = sideways ? up : across, ay = sideways ? scale(across, -1) : up;
    if (!sideways) {
        float a = fc_figure_slot_turn(i) * (float)FC_PI / 180;
        ax = V3(cosf(a), 0, sinf(a));
    }
    store_placement(out, spots[i], ax, ay, cross(ax, ay));
}

/// How far a part reaches from its centre along a unit direction.
static float support(const fc_part *p, v3 d) {
    float a = p->radii[0] * dot(load3(p->ax), d), b = p->radii[1] * dot(load3(p->ay), d), c = p->radii[2] * dot(load3(p->az), d);
    return p->shape == 1 ? fabsf(a) + fabsf(b) + fabsf(c) : sqrtf(a * a + b * b + c * c);
}

void fc_figure_grip(const fc_part *parts, int count, const fc_skeleton *s, fc_placement *out) {
    const fc_part *hand = NULL;
    for (int i = 0; i < count && !hand; i++)
        if (named(&parts[i], "hand")) hand = &parts[i];
    v3 centre = hand ? part_point(hand, V3(0, 0.4f * hand->radii[1], 0)) : load3(s->hands[0]);
    axes3 f = along_axes(load3(s->elbows[0]), load3(s->hands[0]));
    if (hand) {
        // Chapter 23: the item rests on the open palm's face, the one turned forward and up, so the hand never passes
        // through it and the thumb stays beside it.
        v3 d = dot(f.z, V3(0, 0.6f, -1)) >= 0 ? f.z : scale(f.z, -1);
        centre = add(centre, scale(d, support(hand, d) + FC_GRIP_LIFT));
    }
    store_placement(out, centre, f.x, f.y, f.z);
}

/// The highest point of a part along `z` among its surface samples inside a rectangle round `mid` (half sizes hx along
/// x, hy along y): where a palm can carry a phone of that footprint. Without a sample inside, its plain top along z.
static float footprint_top(const fc_part *p, v3 mid, v3 x, v3 y, v3 z, float hx, float hy) {
    float best = -1e9f, any = -1e9f;
    for (int i = 0; i <= 12; i++)
        for (int j = 0; j < 24; j++) {
            float u = (float)FC_PI * (float)i / 12, w = 2 * (float)FC_PI * (float)j / 24;
            v3 q = part_point(p, V3(sinf(u) * cosf(w) * p->radii[0], cosf(u) * p->radii[1], sinf(u) * sinf(w) * p->radii[2]));
            v3 d = sub(q, mid);
            any = fmaxf(any, dot(d, z));
            if (fabsf(dot(d, x)) <= hx && fabsf(dot(d, y)) <= hy) best = fmaxf(best, dot(d, z));
        }
    return best > -1e8f ? best : any;
}

void fc_figure_phone_hold(const fc_part *parts, int count, fc_placement *out) {
    const float tilt = 0.6f, back = 0.006f, into = 0.003f, hx = 0.044f, hy = 0.084f;
    v3 x = V3(1, 0, 0), y = V3(0, cosf(tilt), -sinf(tilt)), z = V3(0, sinf(tilt), cosf(tilt));
    const fc_part *hands[2] = {NULL, NULL};
    int n = 0;
    for (int i = 0; i < count; i++)
        if (named(&parts[i], "hand")) { if (n == 0) hands[0] = &parts[i]; hands[1] = &parts[i]; n++; }
    if (!hands[0]) { store_placement(out, V3(0, 0, 0), x, y, z); return; }
    v3 mid = scale(add(load3(hands[0]->centre), load3(hands[1]->centre)), 0.5f);
    float top = fmaxf(footprint_top(hands[0], mid, x, y, z, hx, hy), footprint_top(hands[1], mid, x, y, z, hx, hy));
    store_placement(out, add(mid, scale(z, top + back - into)), x, y, z);
}

/// FigureAnchoring.facing: a frame whose az is the normal, turned by `angle` about it.
static void facing(v3 p, v3 n, float angle, fc_placement *out) {
    v3 ref = fabsf(n.y) < 0.9f ? V3(0, 1, 0) : V3(1, 0, 0);
    v3 t0 = unit6(cross(ref, n));
    v3 t1 = cross(n, t0);
    v3 ax = add(scale(t0, cosf(angle)), scale(t1, sinf(angle)));
    store_placement(out, p, ax, cross(n, ax), n);
}

/// FigureAnchoring.surface: the point on a part whose outward normal best matches a direction.
static void surface(const fc_part *p, v3 dir, v3 *point, v3 *normal) {
    v3 n = V3(dot(dir, load3(p->ax)), dot(dir, load3(p->ay)), dot(dir, load3(p->az)));
    v3 r = load3(p->radii);
    if (p->shape != 1) {
        v3 scaled = V3(r.x * r.x * n.x, r.y * r.y * n.y, r.z * r.z * n.z);
        float k = sqrtf(r.x * r.x * n.x * n.x + r.y * r.y * n.y * n.y + r.z * r.z * n.z * n.z);
        *point = part_point(p, scale(scaled, 1.0f / fmaxf(k, 1e-6f)));
        *normal = unit6(dir);
        return;
    }
    v3 a = V3(fabsf(n.x), fabsf(n.y), fabsf(n.z));
    v3 local = V3(n.x * r.x * 0.5f, n.y * r.y * 0.5f, n.z * r.z * 0.5f);
    if (a.x >= a.y && a.x >= a.z) {
        local.x = n.x < 0 ? -r.x : r.x;
        *normal = scale(load3(p->ax), n.x < 0 ? -1.0f : 1.0f);
    } else if (a.y >= a.z) {
        local.y = n.y < 0 ? -r.y : r.y;
        *normal = scale(load3(p->ay), n.y < 0 ? -1.0f : 1.0f);
    } else {
        local.z = n.z < 0 ? -r.z : r.z;
        *normal = scale(load3(p->az), n.z < 0 ? -1.0f : 1.0f);
    }
    *point = part_point(p, local);
}

int fc_figure_mark(int region, float u, float v, float angle, const fc_part *parts, int count, const fc_figure_build *b,
                   const fc_skeleton *s, fc_placement *out) {
    if (region == FC_MARK_LEFT_CHEEK || region == FC_MARK_RIGHT_CHEEK) {
        float side = region == FC_MARK_LEFT_CHEEK ? -1.0f : 1.0f;
        float fu = side * (0.56f + 0.08f * u), fv = -0.22f + 0.12f * v;
        v3 p = face_point(b, s, fu, fv, 0.003f), q = face_point(b, s, fu, fv, 0.02f);
        facing(p, unit6(sub(q, p)), angle, out);
        return 1;
    }
    const char *name;
    int index = 0;
    v3 outward;
    switch (region) {
    case FC_MARK_CHEST_LEFT: name = "chest"; outward = V3(-0.38f, 0.12f, -1); break;
    case FC_MARK_CHEST_RIGHT: name = "chest"; outward = V3(0.38f, 0.12f, -1); break;
    case FC_MARK_BELLY: name = "belly"; outward = V3(0, -0.1f, -1); break;
    case FC_MARK_LEFT_SHOULDER: name = "upper-arm"; outward = V3(-0.35f, 1, -0.45f); break;
    case FC_MARK_RIGHT_SHOULDER: name = "upper-arm"; outward = V3(0.35f, 1, -0.45f); index = 1; break;
    case FC_MARK_LEFT_SLEEVE: name = "upper-arm"; outward = V3(-1, 0.1f, -0.6f); break;
    case FC_MARK_RIGHT_SLEEVE: name = "upper-arm"; outward = V3(1, 0.1f, -0.6f); index = 1; break;
    case FC_MARK_LAP_LEFT: name = "thigh"; outward = V3(-0.1f, 1, -0.3f); break;
    case FC_MARK_LAP_RIGHT: name = "thigh"; outward = V3(0.1f, 1, -0.3f); index = 1; break;
    default: return 0;
    }
    // Vary the spot within the region without turning it away from view.
    outward = unit6(outward);
    v3 t0 = unit6(add(cross(V3(0, 1, 0), outward), V3(0.0001f, 0, 0)));
    v3 t1 = cross(outward, t0);
    v3 dir = unit6(add(outward, add(scale(t0, 0.22f * u), scale(t1, 0.22f * v))));
    const fc_part *candidates[2] = {NULL, NULL};
    int n = 0;
    for (int i = 0; i < count; i++)
        if (named(&parts[i], name)) { if (n < 2) candidates[n] = &parts[i]; n++; }
    if (!n) return 0;
    const fc_part *p = candidates[index < n && index < 2 ? index : (n < 2 ? n - 1 : 1)];
    v3 point, normal;
    surface(p, dir, &point, &normal);
    facing(add(point, scale(normal, 0.004f)), normal, angle, out);
    return 1;
}

// MARK: Deliveries

int fc_delivery_pieces(int age, int hotDogs, int hasRecipient, int gripPosition, int holdsGrip, fc_piece_state *out, int cap) {
    if (!hotDogs) {
        if (cap > 0) {
            memset(out, 0, sizeof *out);
            if (age < 0) out->kind = FC_PIECE_WAITING;
            else if (age < FC_DELIVERY_SINGLE_TRAVEL) { out->kind = FC_PIECE_TRAVELLING; out->progress = (float)age / FC_DELIVERY_SINGLE_TRAVEL; }
            else out->kind = FC_PIECE_CLEARED;
        }
        return 1;
    }
    int n = 0;
    for (int wave = 0; wave < FC_DELIVERY_WAVES; wave++) {
        int start = wave * FC_DELIVERY_WAVE_DELAY, arrival = start + FC_DELIVERY_TRAVEL;
        for (int position = 0; position < FC_DELIVERY_PER_WAVE; position++, n++) {
            if (n >= cap) continue;
            fc_piece_state *p = &out[n];
            memset(p, 0, sizeof *p);
            p->slot = n;
            if (age < start) p->kind = FC_PIECE_WAITING;
            else if (age < arrival) { p->kind = FC_PIECE_TRAVELLING; p->progress = (float)(age - start) / FC_DELIVERY_TRAVEL; }
            else if (!hasRecipient) p->kind = FC_PIECE_CLEARED;
            else if (wave == 0 && position == gripPosition && holdsGrip) p->kind = FC_PIECE_HELD;
            // Not (or no longer) in the hand: the piece lies with its own loose group while that group settles, and
            // is retired after (chapter 27). A displaced grip piece goes back the same way.
            else if (age <= FC_DELIVERY_MARK_AGE) p->kind = FC_PIECE_ATTACHED;
            else if (age < FC_DELIVERY_CLEANUP_AGE) {
                p->kind = FC_PIECE_FALLING;
                p->progress = (float)(age - FC_DELIVERY_MARK_AGE) / (FC_DELIVERY_CLEANUP_AGE - FC_DELIVERY_MARK_AGE);
            } else p->kind = FC_PIECE_CLEARED;
        }
    }
    return n;
}

void fc_delivery_travel(const float from[3], const float to[3], int wave, int position, float k, fc_placement *out) {
    const float spread = 0.42f;
    v3 a = load3(from), b = load3(to);
    v3 delta = sub(b, a);
    float distance = fmaxf(0.001f, len(delta));
    v3 forward = scale(delta, 1.0f / distance);
    v3 ref = fabsf(forward.y) < 0.95f ? V3(0, 1, 0) : V3(1, 0, 0);
    v3 side = unit6(cross(ref, forward));
    v3 lift = cross(forward, side);
    // Four paths per wave a quarter turn apart around the centre path, each wave turned an eighth from the last:
    // balanced either side, opening after launch and closing on the destination.
    float angle = (float)position * (float)FC_PI / 2 + (float)wave * (float)FC_PI / 4;
    v3 radial = scale(add(scale(side, cosf(angle)), scale(lift, sinf(angle))), spread);
    v3 arc = V3(0, 2.5f * k * (1 - k), 0);
    v3 centre = add(add(add(a, scale(delta, k)), arc), scale(radial, sinf((float)FC_PI * k)));
    v3 tangent = add(add(delta, V3(0, 2.5f * (1 - 2 * k), 0)), scale(radial, (float)FC_PI * cosf((float)FC_PI * k)));
    v3 alongDir = unit6(tangent);
    v3 acrossDir = unit6(add(cross(V3(0, 1, 0), alongDir), V3(0, 0.001f, 0)));
    v3 upDir = cross(alongDir, acrossDir);
    store_placement(out, centre, alongDir, upDir, cross(alongDir, upDir));
}

void fc_delivery_rest(const float from[3], const fc_placement *rest, int wave, int position, fc_placement *out) {
    fc_placement path;
    fc_delivery_travel(from, rest->centre, wave, position, 0.75f, &path);
    *out = *rest;
    if (dot(load3(path.ax), load3(rest->ax)) < 0) {
        store3(out->ax, scale(load3(rest->ax), -1));
        store3(out->az, scale(load3(rest->az), -1));
    }
}

void fc_delivery_settle(const fc_placement *flight, const fc_placement *rest, float k, fc_placement *out) {
    *out = *flight;
    float w = smooth01((k - 0.75f) / 0.25f);
    if (w <= 0) return;
    v3 ax = unit6(lerp3(load3(flight->ax), load3(rest->ax), w));
    v3 ay = lerp3(load3(flight->ay), load3(rest->ay), w);
    ay = unit6(sub(ay, scale(ax, dot(ay, ax))));
    store_placement(out, load3(flight->centre), ax, ay, cross(ax, ay));
}
