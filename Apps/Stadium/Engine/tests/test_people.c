// The person rig against the figures it rigs: for every Field person (the library's) and every Shapes person (the
// stacked port's) and a battery of poses (seated, standing, crouching, leaning, wheelchair feet, hand targets, gaze),
// the rest body moved by the joints' transforms is the figure's body in that pose, near and distant, and so is every
// mouth. The stacked port also keeps what StadiumKit's PersonTests ask of the Shapes people.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "swift_source.h"
#include "stadium/features.h"
#include "stadium/people.h"
#include "stadium/shirt.h"
#include "stadium/stacked.h"

extern const char *stadium_root;

/// A small deterministic generator for the battery.
static uint64_t battery_state = 0x5eed5eedULL;
static float uniform(float lo, float hi) {
    battery_state = battery_state * 6364136223846793005ULL + 1442695040888963407ULL;
    return lo + (hi - lo) * (float)((battery_state >> 40) & 0xFFFFFF) / (float)0x1000000;
}

typedef struct affine {
    double r[3][3], t[3];
} affine;

/// A joint pose as a matrix: translation after rotation after scale (r[row][column]).
static affine matrix(const sc_joint_pose *p) {
    double x = p->rotation[0], y = p->rotation[1], z = p->rotation[2], w = p->rotation[3];
    double m[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
                      {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
                      {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
    affine a;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            a.r[i][j] = m[i][j] * p->scale[j];
        }
        a.t[i] = p->translation[i];
    }
    return a;
}

/// The inverse of a rest pose (rotation and translation only).
static affine inverse_rigid(const sc_joint_pose *p) {
    affine m = matrix(p), out;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            out.r[i][j] = m.r[j][i];
        }
    }
    for (int i = 0; i < 3; i++) {
        out.t[i] = -(out.r[i][0] * m.t[0] + out.r[i][1] * m.t[1] + out.r[i][2] * m.t[2]);
    }
    return out;
}

static affine compose(const affine *a, const affine *b) {
    affine out;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            out.r[i][j] = a->r[i][0] * b->r[0][j] + a->r[i][1] * b->r[1][j] + a->r[i][2] * b->r[2][j];
        }
        out.t[i] = a->r[i][0] * b->t[0] + a->r[i][1] * b->t[1] + a->r[i][2] * b->t[2] + a->t[i];
    }
    return out;
}

/// The skinning matrices: posed joint times the inverse of its rest.
static void skinning(const sc_joint_pose *rest, const sc_joint_pose *posed, affine *out, int count) {
    for (int j = 0; j < count; j++) {
        affine p = matrix(&posed[j]), r = inverse_rigid(&rest[j]);
        out[j] = compose(&p, &r);
    }
}

/// The largest position error (metres) and normal error (1 - cosine) of rest batches skinned by m against expected
/// batches; -1 when the layouts differ.
static double compare(const sc_person_batches *rest, const affine *m, const sc_person_batches *expected, double *normal_error) {
    double worst = 0;
    *normal_error = 0;
    if (rest->count != expected->count) {
        return -1;
    }
    for (int b = 0; b < rest->count; b++) {
        const sc_person_batch *r = &rest->batch[b], *e = &expected->batch[b];
        if (r->paint != e->paint || r->vertex_count != e->vertex_count || r->index_count != e->index_count ||
            memcmp(r->indices, e->indices, sizeof(uint32_t) * r->index_count) != 0) {
            return -1;
        }
        for (uint32_t v = 0; v < r->vertex_count; v++) {
            const affine *a = &m[r->joints[v]];
            const float *p = r->positions + 3 * v, *n = r->normals + 3 * v;
            double q[3], nn[3], len = 0, cosine = 0;
            for (int i = 0; i < 3; i++) {
                q[i] = a->r[i][0] * p[0] + a->r[i][1] * p[1] + a->r[i][2] * p[2] + a->t[i];
                worst = fmax(worst, fabs(q[i] - e->positions[3 * v + i]));
            }
            // Normals through the inverse transpose, up to scale: its columns are the cross products of the matrix's.
            double c[3][3];
            for (int j = 0; j < 3; j++) {
                for (int i = 0; i < 3; i++) {
                    c[j][i] = a->r[i][j];
                }
            }
            double k0[3], k1[3], k2[3];
            for (int i = 0; i < 3; i++) {
                int i1 = (i + 1) % 3, i2 = (i + 2) % 3;
                k0[i] = c[1][i1] * c[2][i2] - c[1][i2] * c[2][i1];
                k1[i] = c[2][i1] * c[0][i2] - c[2][i2] * c[0][i1];
                k2[i] = c[0][i1] * c[1][i2] - c[0][i2] * c[1][i1];
            }
            for (int i = 0; i < 3; i++) {
                nn[i] = k0[i] * n[0] + k1[i] * n[1] + k2[i] * n[2];
                len += nn[i] * nn[i];
            }
            for (int i = 0; i < 3; i++) {
                cosine += nn[i] / sqrt(len) * e->normals[3 * v + i];
            }
            *normal_error = fmax(*normal_error, 1 - cosine);
        }
    }
    return worst;
}

static void mouths(const sc_person *p, const fc_skeleton *s, sc_person_batches *out) {
    for (int signal = 0; signal < 6; signal++) {
        fc_face_strip strips[2];
        int n = sc_person_mouth(p, s, signal, strips, 2);
        sc_person_append_strips(strips, n < 2 ? n : 2, SC_JOINT_HEAD, out);
    }
}

/// One pose of the battery: seated or standing by the person, with hand targets that keep both arm bones whole.
static void battery_pose(const sc_person *p, int trial, fc_skeleton *s, float *gx, float *gy) {
    const fc_figure_build *b = &p->build;
    fc_hand_targets t;
    memset(&t, 0, sizeof t);
    fc_skeleton base;
    if (p->standing) {
        sc_person_standing(p, FC_POSE_STANCE, 0, 0, NULL, &base);
    } else {
        sc_person_seated(p, FC_POSE_SEATED, 1.2f, NULL, NULL, &base);
    }
    if (trial % 3 != 0) {
        float clear = fabsf(b->upperArm - b->forearm) * b->head + 0.02f;
        for (int k = 0; k < 2; k++) {
            if (uniform(0, 1) < 0.5f) {
                continue;
            }
            for (int tries = 0; tries < 20; tries++) {
                float at[3] = {uniform(-1.2f, 1.2f), uniform(-0.8f, 2.2f), uniform(-1.2f, 1.2f)};
                float dx = at[0] - base.shoulders[k][0], dy = at[1] - base.shoulders[k][1], dz = at[2] - base.shoulders[k][2];
                if (sqrtf(dx * dx + dy * dy + dz * dz) > clear + 0.1f) {
                    t.set[k] = 1;
                    memcpy(t.at[k], at, sizeof at);
                    break;
                }
            }
        }
    }
    if (p->standing) {
        static const int poses[] = {FC_POSE_STANCE, FC_POSE_TRACK, FC_POSE_REACT, FC_POSE_RECEIVING};
        sc_person_standing(p, poses[trial % 4], uniform(0, 1.4f), uniform(-0.3f, 0.3f), &t, s);
    } else {
        static const int poses[] = {FC_POSE_SEATED, FC_POSE_REQUEST, FC_POSE_RECEIVING, FC_POSE_STRUCK, FC_POSE_PHONE};
        sc_person_seated(p, poses[trial % 5], uniform(0.9f, 1.5f), NULL, &t, s);
        if (trial % 4 == 3) {
            sc_person_support_feet(p, s);
        }
    }
    *gx = uniform(-1, 1), *gy = uniform(-1, 1);
}

/// Match seam vertices across paint batches and flat caps in the spine's rest frame.
static int shirt_corner(const affine *inverse, const float *v, float points[][3], int count) {
    double q[3];
    for (int k = 0; k < 3; k++) {
        q[k] = inverse->t[k] + inverse->r[k][0] * v[0] + inverse->r[k][1] * v[1] + inverse->r[k][2] * v[2];
    }
    for (int i = 0; i < count; i++) {
        if (fabs(q[0] - points[i][0]) < 1e-6 && fabs(q[1] - points[i][1]) < 1e-6 && fabs(q[2] - points[i][2]) < 1e-6) {
            return i;
        }
    }
    return -1;
}

/// The Field shirt forms a single closed surface from the hip to the neck. Check the actual
/// triangles, including the shared edges where the band, collar and side panels change paint.
static void shirt_check(const sc_person *p, const sc_person_batches *body, const sc_joint_pose *spine, bool coarse) {
    enum { N = SC_SHIRT_SIDES, MAX_POINTS = SC_SHIRT_RINGS * N + 2 };
    const char *view = coarse ? "distant" : "near";
    sc_shirt shirt = sc_shirt_make(&p->build, coarse);
    affine inverse = inverse_rigid(spine);
    float length = p->build.torso * p->build.head, points[MAX_POINTS][3] = {{0}};
    int count = shirt.count * N + 2, triangles = 0;
    points[count - 1][1] = length;
    for (int i = 0; i < count - 2; i++) {
        sc_shirt_vertex(&shirt, i / N, i % N, points[i], NULL);
    }
    unsigned char edge[MAX_POINTS][MAX_POINTS] = {{0}};
    bool closed = true, outward = true, pattern = true;
    for (int b = 0; b < body->count; b++) {
        const sc_person_batch *batch = &body->batch[b];
        for (uint32_t t = 0; t + 2 < batch->index_count; t += 3) {
            const uint32_t *v = batch->indices + t;
            if (batch->joints[v[0]] != SC_JOINT_SPINE) {
                continue;
            }
            int id[3];
            for (int i = 0; i < 3; i++) {
                id[i] = shirt_corner(&inverse, batch->positions + 3 * v[i], points, count);
                if (id[i] < 0 || batch->joints[v[i]] != SC_JOINT_SPINE) {
                    CHECK(false, "%s %s: shirt vertex outside the spine profile", p->variant, view);
                    return;
                }
            }
            const float *a = points[id[0]], *m = points[id[1]], *c = points[id[2]];
            float dot = 0;
            for (int k = 0; k < 3; k++) {
                int u = (k + 1) % 3, w = (k + 2) % 3;
                float cross = (m[u] - a[u]) * (c[w] - a[w]) - (m[w] - a[w]) * (c[u] - a[u]);
                dot += cross * (a[k] - (k == 1 ? length * 0.5f : 0));
                closed = closed && !edge[id[k]][id[u]];
                edge[id[k]][id[u]] = (unsigned char)batch->paint;
            }
            outward = outward && dot > 0;
            triangles++;
        }
    }
    for (int i = 0; i < count; i++) {
        for (int j = 0; j < i; j++) {
            closed = closed && !!edge[i][j] == !!edge[j][i];
        }
    }
    for (int row = 0; row + 1 < shirt.count; row++) {
        int base = row * N;
        for (int s = 0; s < N; s++) {
            int a = base + s, b = base + (s + 1) % N;
            closed = closed && edge[a][a + N] && edge[b][a] && edge[a + N][b + N];
            int paint = sc_shirt_accent(&shirt, p->look.pattern, row, s) ? FC_PAINT_ACCENT : FC_PAINT_SHIRT;
            pattern = pattern && edge[b][a] == paint && edge[a + N][b + N] == paint;
        }
        float bottom = shirt.ring[row].y / length, top = shirt.ring[row + 1].y / length;
        bool home = p->look.pattern == FC_PATTERN_BAND;
        if (home || p->look.pattern == FC_PATTERN_SIDES) {
            // The number occupies a third of the torso about 0.64, on unbroken fabric at the back.
            if (bottom < 0.81f && top > 0.47f) {
                for (int s = 6; s < 10; s++) {
                    pattern = pattern && edge[base + s + 1][base + s] == FC_PAINT_SHIRT;
                }
            }
            if (bottom <= 0.64f && top > 0.64f) {
                pattern = pattern && edge[base + 1][base] == (home ? FC_PAINT_ACCENT : FC_PAINT_SHIRT) &&
                          edge[base + 4][base + 3] == FC_PAINT_ACCENT && edge[base + 13][base + 12] == FC_PAINT_ACCENT;
            }
        }
    }
    CHECK(closed && triangles == 2 * count - 4 && points[0][1] == 0 && points[count - 3][1] == length, "%s %s: closed shirt from hem to neck", p->variant, view);
    CHECK(outward, "%s %s: nondegenerate outward shirt triangles", p->variant, view);
    CHECK(pattern, "%s %s: panels match the shirt and leave the number clear", p->variant, view);
}

/// FigureRig.dot over a part's frame: whether a point lies inside a box (or an ellipsoid).
static bool inside(const fc_part *part, const float p[3]) {
    float d[3] = {p[0] - part->centre[0], p[1] - part->centre[1], p[2] - part->centre[2]};
    const float *axes[3] = {part->ax, part->ay, part->az};
    float u[3], sum = 0;
    for (int k = 0; k < 3; k++) {
        u[k] = (d[0] * axes[k][0] + d[1] * axes[k][1] + d[2] * axes[k][2]) / part->radii[k];
        sum += u[k] * u[k];
    }
    return part->shape == 1 ? fabsf(u[0]) <= 1 && fabsf(u[1]) <= 1 && fabsf(u[2]) <= 1 : sum <= 1;
}

static float gap(const float a[3], const float b[3]) {
    float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    return sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
}

static float feature_dot(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/// Check the indexed vertices, not just the authored pupil. Its visible front and both axes
/// must span the original solid ink ellipse, including on the distant body.
static bool pupil_mesh(const sc_person_batches *body, const fc_part *eye, int joint, float radius) {
    float span[5] = {0};
    for (int i = 0; i < body->count; i++) {
        const sc_person_batch *b = body->batch + i;
        for (uint32_t j = 0; j < b->index_count; j++) {
            uint32_t v = b->indices[j];
            if (b->joints[v] != joint) {
                continue;
            }
            const float *at = b->positions + 3 * v;
            float d[3] = {at[0] - eye->centre[0], at[1] - eye->centre[1], at[2] - eye->centre[2]};
            float x = feature_dot(d, eye->ax) / radius, y = feature_dot(d, eye->ay) / (1.25f * radius);
            float z = feature_dot(d, eye->az) / (0.5f * radius);
            if (b->paint != FC_PAINT_INK || fabsf(x * x + y * y + z * z - 1) > 1e-4f) {
                return false;
            }
            float extent[] = {x, -x, y, -y, -z};
            for (int k = 0; k < 5; k++) {
                span[k] = fmaxf(span[k], extent[k]);
            }
        }
    }
    for (int k = 0; k < 5; k++) {
        if (span[k] < 0.90f) {
            return false;
        }
    }
    return true;
}

/// Half the projected width of a box along (x,y) in the eye's plane.
static float rim_extent(const fc_part *box, const fc_part *eye, float x, float y) {
    const float *axes[] = {box->ax, box->ay, box->az};
    float extent = 0;
    for (int k = 0; k < 3; k++) {
        extent += box->radii[k] * fabsf(x * feature_dot(axes[k], eye->ax) + y * feature_dot(axes[k], eye->ay));
    }
    return extent;
}

static void check_rim(const sc_person *p, const fc_part *glasses, const fc_part *eye, bool coarse) {
    fc_part pieces[SC_FEATURE_PARTS];
    int count = sc_field_features(p, glasses, coarse, pieces);
    enum { RAYS = 64 };
    bool covered[RAYS] = {false};
    float margin = p->build.head;
    for (int i = 0; i < count; i++) {
        const fc_part *box = pieces + i;
        if (strcmp(box->name, "rim~") != 0) {
            continue;
        }
        const float *a = box->centre, *b = eye->centre;
        float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
        float x = feature_dot(d, eye->ax), y = feature_dot(d, eye->ay);
        // Project the whole rim segment onto its normal. The swept pupil is its ellipse
        // plus the full gaze rectangle. This catches clipping between a segment's corners.
        const float *tangent = box->ax;
        float nx = -feature_dot(tangent, eye->ay), ny = feature_dot(tangent, eye->ax);
        float inner = fabsf(nx * x + ny * y) - rim_extent(box, eye, nx, ny);
        float sweep = p->build.head * (0.045f * p->build.width * fabsf(nx) + 0.035f * fabsf(ny));
        margin = fminf(margin, inner - sweep - hypotf(eye->radii[0] * nx, eye->radii[1] * ny));
        for (int r = 0; r < RAYS; r++) {
            float angle = 6.2831853f * r / RAYS, u = cosf(angle), v = sinf(angle);
            covered[r] |= x * u + y * v > 0 && fabsf(x * v - y * u) <= rim_extent(box, eye, v, -u);
        }
    }
    int holes = 0;
    for (int r = 0; r < RAYS; r++) {
        holes += !covered[r];
    }
    CHECK(!holes && margin > 0, "%s %s: full rim clear of moving eye (%d gaps, %.3f mm clearance)", p->variant,
          coarse ? "distant" : "near", holes, 1000 * margin);
}

static void check_features(const sc_person *p, const fc_part *parts, int n, const sc_person_batches *body, bool coarse) {
    const char *view = coarse ? "distant" : "near";
    const fc_part *eye[2] = {NULL}, *glasses[2] = {NULL};
    int pupils = 0, frames = 0, palms = 0, fingers = 0, thumbs = 0;
    bool held = true;
    for (int i = 0; i < n; i++) {
        const fc_part *part = parts + i;
        if (strcmp(part->name, "pupil") == 0) {
            eye[pupils++ % 2] = part;
        } else if (strcmp(part->name, "glasses") == 0) {
            glasses[frames++ % 2] = part;
        } else if (!strcmp(part->name, "hand") || !strcmp(part->name, "fingers") || !strcmp(part->name, "thumb")) {
            fc_part pads[SC_FEATURE_PARTS];
            int count = sc_field_features(p, part, coarse, pads);
            if (!strcmp(part->name, "hand")) {
                palms++;
                // The grip sits 40% along the palm. Both supporting faces must remain in reach.
                for (int side = -1; side <= 1; side += 2) {
                    float contact[3];
                    for (int k = 0; k < 3; k++) {
                        contact[k] = part->centre[k] + 0.4f * part->radii[1] * part->ay[k] + side * 0.9f * part->radii[2] * part->az[k];
                    }
                    held = held && count == 1 && inside(pads, contact);
                }
            } else if (!strcmp(part->name, "fingers")) {
                fingers++;
                held = held && count == (coarse ? 1 : 3);
            } else {
                thumbs++;
                held = held && (coarse || (count == 1 && inside(pads, part->centre)));
            }
            for (int k = 0; k < count; k++) {
                held = held && pads[k].slot == FC_PAINT_SKIN && inside(part, pads[k].centre);
            }
        }
    }
    CHECK(held && palms == 2 && fingers == 2 && thumbs == 2, "%s %s: palms keep the grip and the fingers stay on the hand", p->variant, view);
    CHECK(pupils == 2 && frames == (p->look.accessory == FC_ACCESSORY_GLASSES ? 2 : 0), "%s %s: two eyes and the intended eyewear", p->variant, view);
    for (int side = 0; side < 2 && side < pupils; side++) {
        CHECK(pupil_mesh(body, eye[side], SC_JOINT_EYE_L + side, p->build.head * p->face.pupil), "%s %s: ink pupil %d", p->variant, view, side);
        if (glasses[side]) {
            check_rim(p, glasses[side], eye[side], coarse);
        }
    }
}

/// Each signal keeps its authored centre and both corners, including the tongue on its own layer.
static void check_field_mouths(const sc_person *p) {
    for (int signal = FC_SIGNAL_PENSIVE; signal <= FC_SIGNAL_EXASPERATED; signal++) {
        fc_face_strip original[2], drawn[2];
        int count = fc_figure_mouth(&p->build, &p->face, &p->rest, signal, original, 2);
        int n = sc_person_mouth(p, &p->rest, signal, drawn, 2);
        bool registered = count == n && n == (signal == FC_SIGNAL_TONGUE_OUT ? 2 : 1);
        for (int j = 0; registered && j < n; j++) {
            int a = original[j].upperCount, b = drawn[j].upperCount;
            registered = original[j].paint == drawn[j].paint && a == original[j].lowerCount &&
                         b == drawn[j].lowerCount && b == (a == 5 ? 7 : a);
            for (int i = 0; registered && i < 3; i++) {
                int src = (a - 1) * i / 2, dst = (b - 1) * i / 2;
                registered = gap(original[j].upper[src], drawn[j].upper[dst]) < 1e-6f &&
                             gap(original[j].lower[src], drawn[j].lower[dst]) < 1e-6f;
            }
        }
        CHECK(registered, "%s: signal %d retains lip registration and paint", p->variant, signal);
    }
}

static void person_battery(const sc_person *p) {
    fc_part parts[96];
    int joint_of[96];
    int n = sc_person_parts(p, &p->rest, 0, 0, parts, 96, joint_of);
    CHECK(n > 0, "%s: every part rides on a joint", p->variant);
    if (n <= 0) {
        return;
    }
    const int joints = sc_person_joint_count(p);
    sc_person_batches near = {0}, distant = {0}, faces = {0};
    sc_person_body(p, parts, n, joint_of, false, &near);
    sc_person_body(p, parts, n, joint_of, true, &distant);
    mouths(p, &p->rest, &faces);
    sc_joint_pose rest[SC_PERSON_MAX_JOINTS], posed[SC_PERSON_MAX_JOINTS];
    CHECK(sc_person_pose(p, &p->rest, 0, 0, rest), "%s: the rest pose has every joint", p->variant);
    if (!p->stacked) {
        check_field_mouths(p);
        check_features(p, parts, n, &near, false);
        check_features(p, parts, n, &distant, true);
        shirt_check(p, &near, &rest[SC_JOINT_SPINE], false);
        shirt_check(p, &distant, &rest[SC_JOINT_SPINE], true);
    }
    bool unit_scale = true;
    for (int j = 0; j < joints; j++) {
        unit_scale = unit_scale && rest[j].scale[0] == 1 && rest[j].scale[1] == 1 && rest[j].scale[2] == 1;
    }
    CHECK(unit_scale, "%s: nothing stretches at rest", p->variant);
    double worst = 0, worst_normal = 0, worst_far = 0, worst_face = 0;
    bool layouts = true, stretched = false, gaze = true;
    enum { POSES = 300 };
    for (int trial = 0; trial < POSES; trial++) {
        fc_skeleton s;
        float gx, gy;
        battery_pose(p, trial, &s, &gx, &gy);
        fc_part posed_parts[96];
        int posed_joints[96];
        int m = sc_person_parts(p, &s, gx, gy, posed_parts, 96, posed_joints);
        if (m != n || !sc_person_pose(p, &s, gx, gy, posed)) {
            layouts = false;
            continue;
        }
        if (!p->stacked) {
            for (int side = 0; side < 2; side++) {
                float point[3], u = (side ? 1 : -1) * p->face.eyeSpacing + gx * 0.09f;
                fc_figure_face_point(&p->build, &s, u, p->face.eyeHeight + gy * 0.07f, 0, point);
                gaze = gaze && gap(point, posed[SC_JOINT_EYE_L + side].translation) < 1e-6f;
            }
        }
        for (int j = 0; j < joints; j++) {
            stretched = stretched || posed[j].scale[1] != 1;
        }
        affine skin[SC_PERSON_MAX_JOINTS];
        skinning(rest, posed, skin, joints);
        sc_person_batches e_near = {0}, e_far = {0}, e_face = {0};
        sc_person_body(p, posed_parts, m, posed_joints, false, &e_near);
        sc_person_body(p, posed_parts, m, posed_joints, true, &e_far);
        mouths(p, &s, &e_face);
        double normal, normal_far, normal_face;
        double d = compare(&near, skin, &e_near, &normal), f = compare(&distant, skin, &e_far, &normal_far);
        double g = compare(&faces, skin, &e_face, &normal_face);
        layouts = layouts && d >= 0 && f >= 0 && g >= 0;
        worst = fmax(worst, d), worst_far = fmax(worst_far, f), worst_face = fmax(worst_face, g);
        worst_normal = fmax(worst_normal, fmax(normal, fmax(normal_far, normal_face)));
        sc_person_batches_free(&e_near);
        sc_person_batches_free(&e_far);
        sc_person_batches_free(&e_face);
    }
    if (!p->stacked) {
        CHECK(gaze, "%s: both pupils keep their positions as the gaze and pose change", p->variant);
    }
    CHECK(layouts, "%s: every pose keeps the parts, paints and triangles of the rest body", p->variant);
    CHECK(worst < 5e-6 && worst_far < 5e-6 && worst_face < 5e-6,
          "%s: the posed rig is the %s body to 5 micrometres in %d poses (near %.2g m, distant %.2g m, mouths %.2g m)", p->variant,
          p->stacked ? "stacked figure's" : "library's", POSES, worst, worst_far, worst_face);
    CHECK(worst_normal < 2e-6, "%s: and its normals (1 - cosine %.2g)", p->variant, worst_normal);
    CHECK(!p->standing || stretched, "%s: a crouch stretches the thighs", p->variant);
    sc_person_batches_free(&near);
    sc_person_batches_free(&distant);
    sc_person_batches_free(&faces);
}

static void skeleton_shape(void) {
    bool leaves = true, parents = true, hinges = true;
    for (int j = 0; j < SC_PERSON_MAX_JOINTS; j++) {
        parents = parents && (j == 0 ? sc_person_joint_parents[j] == -1 : sc_person_joint_parents[j] >= 0 && sc_person_joint_parents[j] < j);
        for (int c = 0; c < SC_PERSON_MAX_JOINTS; c++) {
            leaves = leaves && !(sc_person_joint_stretches(j) && sc_person_joint_parents[c] == j);
            // The hinges come after the shared skeleton, hang from the hips and hold no other joint.
            hinges = hinges && !(j >= SC_PERSON_JOINTS && sc_person_joint_parents[c] == j);
        }
        hinges = hinges && (j < SC_PERSON_JOINTS || (sc_person_joint_parents[j] == SC_JOINT_HIPS && !sc_person_joint_stretches(j)));
    }
    CHECK(parents, "every joint's parent comes before it, and hips is the root");
    CHECK(leaves, "no joint hangs from one that stretches, so a stretch never shears a child");
    CHECK(hinges && SC_PERSON_MAX_JOINTS == SC_PERSON_JOINTS + 4 && strcmp(sc_person_joint_names[SC_JOINT_HINGE_KNEE_R], "hinge.knee.R") == 0,
          "four hinges after the %d shared joints, leaves of the hips", SC_PERSON_JOINTS);
}

// MARK: The Shapes people, as StadiumKit's PersonTests hold them

/// The head, trunk and pelvis parts PersonTests holds still through spin, settle and reveal.
static bool trunk_part(const char *name) {
    static const char *const names[] = {"head", "hair", "hair-back", "hair-bun", "ear",  "cap",  "cap-brim", "hat",   "hat-brim",
                                        "headband", "glasses", "neck",   "scarf", "chest", "belly", "stripe",   "band", "pelvis"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (strcmp(names[i], name) == 0) {
            return true;
        }
    }
    return false;
}

static int trunk_parts(const fc_part *parts, int n, fc_part *out) {
    int k = 0;
    for (int i = 0; i < n; i++) {
        if (trunk_part(parts[i].name)) {
            out[k++] = parts[i];
        }
    }
    return k;
}

/// The accepted head height above the row floor (StandsParameters.stadium.headHeight).
static float accepted_head_height(void) {
    sc_stadium_parameters game;
    sc_stadium_parameters_default(&game);
    return (float)sc_fixed_to_double(game.stands.head_height);
}

/// everyStudyFitsItsSeatItsRangeAndTheLogicalTargets, headAndTorsoHoldStillThroughSpinSettleAndReveal: the build's
/// range for its role, soles planted (adults) or hanging (children), the head target inside the head, the wheelchair
/// footplate under the soles, the trunk still through the poses and signals, one pupil size and six distinct mouths.
static void stacked_invariants(const sc_person *p, const char *role) {
    const fc_figure_build *b = &p->build;
    float heads = b->foot + b->shin + b->thigh + b->torso + b->neck + 1;
    bool ranged;
    if (strcmp(role, "spectator.child") == 0) {
        ranged = heads >= 3.0f && heads <= 4.0f && b->shoulders >= 0.95f && b->shoulders <= 1.35f;
    } else if (strcmp(role, "spectator.teen") == 0) {
        ranged = heads >= 4.1f && heads <= 4.7f && b->shoulders >= 1.15f && b->shoulders <= 1.45f;
    } else {
        ranged = heads >= 4.0f && heads <= 4.6f && b->shoulders >= 1.4f && b->shoulders <= 1.8f;
    }
    CHECK(ranged, "%s: %.2f heads and shoulders %.2f, in range for a %s", p->variant, heads, b->shoulders, role);
    float head_height = accepted_head_height();
    fc_skeleton rest;
    sc_stacked_seated(b, FC_POSE_SEATED, head_height, NULL, NULL, &rest);
    bool child = strcmp(role, "spectator.child") == 0, adult = strcmp(role, "spectator.adult") == 0 || strcmp(role, "spectator.olderAdult") == 0;
    CHECK((!child || (!rest.planted && rest.seatHeight > 0.6f)) && (!adult || rest.planted),
          "%s: %s on the fitted %.3f m seat", p->variant, rest.planted ? "both soles planted" : "air below both soles", rest.seatHeight);
    CHECK(fabsf(rest.seatHeight + rest.head[1] - head_height) < 1e-5f && fabsf(sc_stacked_seat_height(b, head_height) - rest.seatHeight) < 1e-7f,
          "%s: the bare head centre sits on the logical head", p->variant);
    fc_part parts[96];
    int n = sc_stacked_parts(b, &p->look, &p->face, &rest, 0, 0, parts, 96);
    bool head_hit = false;
    for (int i = 0; i < n; i++) {
        head_hit = head_hit || (strcmp(parts[i].name, "head") == 0 && inside(&parts[i], rest.head));
    }
    CHECK(head_hit, "%s: aiming at the head hits the head", p->variant);
    // The wheelchair's footplate under the soles, above the surface the chair stands on.
    fc_skeleton wheeled = rest;
    sc_stacked_support_feet(b, &wheeled);
    float surface = fmaxf(-wheeled.seatHeight, -0.48f);
    float footplate = fminf(wheeled.toes[0][1], wheeled.toes[1][1]) - b->foot * b->head * 0.4f;
    CHECK(wheeled.planted && footplate > surface && wheeled.toes[0][1] >= footplate - 1e-4f && wheeled.toes[1][1] >= footplate - 1e-4f,
          "%s: on a wheelchair the soles rest on the footplate, %.3f m above the deck", p->variant, footplate - surface);
    // Head and trunk hold still through the seated and request poses and every signal; one pupil size; six mouths.
    fc_part rest_trunk[96];
    int rt = trunk_parts(parts, n, rest_trunk);
    bool still = rt > 0, pupils = true;
    for (int pose = 0; pose < 2; pose++) {
        fc_skeleton s;
        sc_stacked_seated(b, pose == 0 ? FC_POSE_SEATED : FC_POSE_REQUEST, head_height, NULL, NULL, &s);
        fc_part posed[96], posed_trunk[96];
        int m = sc_stacked_parts(b, &p->look, &p->face, &s, 0, 0.3f, posed, 96);
        still = still && trunk_parts(posed, m, posed_trunk) == rt && memcmp(posed_trunk, rest_trunk, sizeof(fc_part) * (size_t)rt) == 0;
        for (int i = 0; i < m; i++) {
            if (strcmp(posed[i].name, "pupil") == 0) {
                float pupil = p->face.pupil * b->head;
                pupils = pupils && posed[i].radii[0] == pupil && posed[i].radii[1] == pupil * 1.25f && posed[i].radii[2] == pupil * 0.5f;
            }
        }
    }
    CHECK(still && pupils, "%s: the head and trunk hold still through the poses, and the pupils keep one size", p->variant);
    fc_face_strip strips[6][2];
    int counts[6];
    for (int k = 0; k < 6; k++) {
        counts[k] = sc_stacked_mouth(b, &p->face, &rest, k, strips[k], 2);
    }
    bool distinct = true;
    for (int i = 0; i < 6; i++) {
        for (int j = i + 1; j < 6; j++) {
            distinct = distinct && !(counts[i] == counts[j] && memcmp(strips[i], strips[j], sizeof(fc_face_strip) * (size_t)counts[i]) == 0);
        }
    }
    CHECK(distinct && counts[FC_SIGNAL_TONGUE_OUT] == 2, "%s: six distinct mouths, the tongue out in two strips", p->variant);
}

/// MeshBuilder's unit shapes, counted: a 14 by 9 sphere has 114 points and 224 triangles, a 10 by 6 one 52 and 100,
/// a box 24 and 12, and each is closed with its triangles facing out.
static void unit_shapes(void) {
    fc_part sphere = {"ball", 0, FC_PAINT_SKIN, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 1}};
    fc_part box = {"box", 1, FC_PAINT_SHIRT, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 1}};
    sc_person_batches near = {0}, far = {0};
    fc_part both[2] = {sphere, box};
    sc_person_tessellate(both, 2, NULL, false, &near);
    sc_person_tessellate(both, 2, NULL, true, &far);
    CHECK(near.count == 2 && near.batch[0].vertex_count == 114 && near.batch[0].index_count == 3 * 224 && near.batch[1].vertex_count == 24 &&
              near.batch[1].index_count == 36 && far.batch[0].vertex_count == 52 && far.batch[0].index_count == 3 * 100,
          "unit shapes: %u, %u, %u points", near.batch[0].vertex_count, far.batch[0].vertex_count, near.batch[1].vertex_count);
    bool outward = true;
    for (int b = 0; b < 2; b++) {
        const sc_person_batch *s = &near.batch[b];
        for (uint32_t t = 0; t < s->index_count; t += 3) {
            const float *a = s->positions + 3 * s->indices[t], *m = s->positions + 3 * s->indices[t + 1], *c = s->positions + 3 * s->indices[t + 2];
            float u[3] = {m[0] - a[0], m[1] - a[1], m[2] - a[2]}, v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
            float n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
            float centre[3] = {(a[0] + m[0] + c[0]) / 3, (a[1] + m[1] + c[1]) / 3, (a[2] + m[2] + c[2]) / 3};
            outward = outward && n[0] * centre[0] + n[1] * centre[1] + n[2] * centre[2] > 0;
        }
    }
    CHECK(outward, "every unit triangle faces out");
    sc_person_batches_free(&near);
    sc_person_batches_free(&far);
}

/// The Revision 2 parts the library's refit left where they were (RevisionThreeDeliveryTests.untouchedByTheRefit).
static bool untouched_by_the_refit(const char *name) {
    static const char *const names[] = {"head",  "hair",  "hair-back", "hair-bun", "ear",    "cap",   "cap-brim", "hat",   "hat-brim", "glasses", "scarf",
                                        "neck",  "chest", "belly",     "stripe",   "pelvis", "thigh", "shin",     "foot",  "skirt",    "pupil"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (strcmp(names[i], name) == 0) {
            return true;
        }
    }
    return false;
}

/// fieldPeopleFromTheLibraryKeepTheRevisionTwoRigAndThePartsTheRefitLeftAlone, against the port: the Swift rig (the
/// stacked path, which StadiumKit's test runs on Field builds) is the library's to 0.1 mm in every pose, and the Swift
/// construction's rounded reading builds every part as often as the library does, those the refit left alone where
/// the library puts them. The library was ported from the same Swift, so the two ports check each other.
static void field_cross_check(const sc_person *p, double *worst_joint, double *worst_part, int *models) {
    const fc_figure_build *b = &p->build;
    float head_height = accepted_head_height();
    CHECK(fabsf(fc_figure_seat_height(b, head_height) - sc_stacked_seat_height(b, head_height)) < 1e-5f, "%s: one fitted seat", p->variant);
    static const int spectator[] = {FC_POSE_SEATED, FC_POSE_REQUEST, FC_POSE_RECEIVING, FC_POSE_STRUCK, FC_POSE_PHONE};
    static const int field[] = {FC_POSE_STANCE, FC_POSE_TRACK, FC_POSE_REACT};
    int count = p->standing ? 3 : 5;
    bool rigs = true, built = true, placed = true;
    for (int k = 0; k < count; k++) {
        fc_skeleton swift, library;
        if (p->standing) {
            sc_stacked_standing(b, field[k], 0.2f, 0, NULL, &swift);
            fc_figure_standing(b, field[k], 0.2f, NULL, &library);
        } else {
            sc_stacked_seated(b, spectator[k], head_height, NULL, NULL, &swift);
            fc_figure_seated(b, spectator[k], head_height, NULL, NULL, &library);
        }
        double joint = fmax(gap(swift.hip, library.hip), fmax(gap(swift.neck, library.neck), gap(swift.head, library.head)));
        for (int side = 0; side < 2; side++) {
            joint = fmax(joint, fmax(gap(swift.shoulders[side], library.shoulders[side]), gap(swift.elbows[side], library.elbows[side])));
            joint = fmax(joint, fmax(gap(swift.hands[side], library.hands[side]), gap(swift.knees[side], library.knees[side])));
            joint = fmax(joint, fmax(gap(swift.ankles[side], library.ankles[side]), gap(swift.toes[side], library.toes[side])));
        }
        *worst_joint = fmax(*worst_joint, joint);
        rigs = rigs && joint < 1e-4 && fabsf(swift.nod - library.nod) < 1e-5f && swift.planted == library.planted;
        // The construction on the library's skeleton, with a gaze.
        fc_part reading[96], after[96];
        int nr = sc_swift_rounded_parts(b, &p->look, &p->face, &library, 0.5f, -0.5f, reading, 96);
        int na = fc_figure_parts(b, &p->look, &p->face, &library, 0.5f, -0.5f, after, 96);
        for (int i = 0; i < nr && i < 96; i++) {
            const char *name = reading[i].name;
            int before_count = 0, after_count = 0, seen = 0;
            for (int j = 0; j < nr; j++) {
                before_count += strcmp(reading[j].name, name) == 0;
                seen += j < i && strcmp(reading[j].name, name) == 0;
            }
            int match = -1;
            for (int j = 0; j < na && j < 96; j++) {
                if (strcmp(after[j].name, name) == 0) {
                    match = after_count == seen ? j : match;
                    after_count++;
                }
            }
            built = built && after_count == before_count;
            if (!untouched_by_the_refit(name) || match < 0) {
                continue;
            }
            const fc_part *a = &reading[i], *c = &after[match];
            double centre = gap(a->centre, c->centre), radii = gap(a->radii, c->radii);
            double axes = fmax(gap(a->ax, c->ax), fmax(gap(a->ay, c->ay), gap(a->az, c->az)));
            *worst_part = fmax(*worst_part, fmax(centre, radii));
            placed = placed && a->shape == c->shape && a->slot == c->slot && centre < 1e-4 && radii < 1e-4 && axes < 1e-3;
        }
        (*models)++;
    }
    // Beyond the app's own inputs, the two ports agree wherever the rig branches: seats high and low (soles planted or
    // hanging, the thighs' slope clamped at either end), crouches past the stoop, side leans, hands aimed anywhere.
    for (int trial = 0; trial < 200; trial++) {
        fc_skeleton swift, library;
        fc_hand_targets t;
        memset(&t, 0, sizeof t);
        for (int k = 0; k < 2; k++) {
            t.set[k] = trial % 3 == k;
            t.at[k][0] = uniform(-1, 1), t.at[k][1] = uniform(-0.5f, 2), t.at[k][2] = uniform(-1, 1);
        }
        if (p->standing) {
            static const int poses[] = {FC_POSE_STANCE, FC_POSE_TRACK, FC_POSE_REACT, FC_POSE_RECEIVING};
            float crouch = uniform(0, 1.6f), side = uniform(-0.35f, 0.35f);
            sc_stacked_standing(b, poses[trial % 4], crouch, side, &t, &swift);
            fc_figure_standing_leaning(b, poses[trial % 4], crouch, side, &t, &library);
        } else {
            float head = uniform(0.6f, 1.8f);
            sc_stacked_seated(b, trial % 5, head, NULL, &t, &swift);
            fc_figure_seated(b, trial % 5, head, NULL, &t, &library);
            if (trial % 2) {
                sc_stacked_support_feet(b, &swift);
                fc_figure_support_feet(b, 0.48f, &library);
            }
        }
        double joint = fmax(gap(swift.hip, library.hip), fmax(gap(swift.neck, library.neck), gap(swift.head, library.head)));
        for (int side = 0; side < 2; side++) {
            joint = fmax(joint, fmax(gap(swift.shoulders[side], library.shoulders[side]), gap(swift.elbows[side], library.elbows[side])));
            joint = fmax(joint, fmax(gap(swift.hands[side], library.hands[side]), gap(swift.knees[side], library.knees[side])));
            joint = fmax(joint, fmax(gap(swift.ankles[side], library.ankles[side]), gap(swift.toes[side], library.toes[side])));
        }
        *worst_joint = fmax(*worst_joint, joint);
        rigs = rigs && joint < 1e-4 && fabsf(swift.nod - library.nod) < 1e-5f && swift.planted == library.planted &&
               swift.seatHeight == library.seatHeight;
    }
    CHECK(rigs, "%s: the Swift rig is the library's, within 0.1 mm, in every %s pose and 200 more", p->variant, p->standing ? "field" : "spectator");
    CHECK(built && placed, "%s: every Revision 2 part is built as often as before; those the refit left alone keep their place", p->variant);
}

/// The Swift the stacked port follows (stadium/stacked.h) and the rig's choices for Shapes rest on, pinned: no Swift
/// runs on Linux, so a change there fails here until it is ported.
static void stacked_pins(void) {
    static const swift_pin pins[] = {
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static func length(_ v: SIMD3<Float>) -> Float",
         "45d313d7c626eef6c470b5871d04710785ad99fcea5ce636a31850fdd007daa0"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static func dot(_ a: SIMD3<Float>, _ b: SIMD3<Float>) -> Float",
         "f38188cd8063966a77d89e7cf8ed03bb4a8a1520f36319f72cc6ecf247181c08"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static func cross(_ a: SIMD3<Float>, _ b: SIMD3<Float>) -> SIMD3<Float> {",
         "0256e0298f40f3e9ba226c9506446183d7da39f5aebc831a5a399dd99eda51f3"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static let gripReach: Float = 0.94",
         "c0dcd3a2ceba7abdaf1347b8726dae6d4fa6448374ae321fc2e42a6ec1c3dc58"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static func reach(from a: SIMD3<Float>",
         "4ba3e164e29580f5b344a5ecb240c9cc9a748139415ac8466fdbeba464bbcad1"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static func seatHeight(_ b: FigureBuild",
         "f151e036e1324e2a0c6d05256bae5f698fc51bf820f25c68e5bd5ccfa2c8ae62"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    private static func trunk(_ b: FigureBuild",
         "0829b78fa332a7bab342da4a3421a18f2f03e9102122837a9af1efa7205f22c1"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static func seated(_ b: FigureBuild",
         "de2d34a61f3323079d97fe3f9ff8c15109113f764129f4da31ff6211331ffc56"},
        {"Sources/StadiumKit/Figures/FigureRig.swift", "    static func standing(_ b: FigureBuild",
         "9476d2fe613de6d6922044d13714e7cb4a0dfcde981308ca586178a294357928"},
        {"Sources/StadiumKit/Figures/PersonDepiction.swift", "    static func supportFeet(_ s: FigureSkeleton",
         "30bd5352a5e4af2896eee05b2970b6a5d25160e887b09f0ccf654dd479368810"},
        {"Sources/StadiumKit/Figures/PersonDepiction.swift", "    static func seated(_ v: PersonVariant",
         "fe93cc69aaad6ebd98d414a7ff33910f91477c1363c0650d0ddc7a50a6942596"},
        {"Sources/StadiumKit/Figures/FigureModel.swift", "    static func mouths(_ signal: FaceSignal, style: SkinStyle)",
         "7cf48340c35e365968f0d755100527ef9200b9c918eaafeed0cf5fb7f16248e6"},
        {"Sources/StadiumKit/Figures/FigureModel.swift", "    static func headFrame(_ nod: Float)",
         "d022af767163c9aae713c36761c7b56ceb8075bb6f0dbd8ff809c69bd00a8845"},
        {"Sources/StadiumKit/Figures/FigureModel.swift", "    static func facePoint(_ b: FigureBuild",
         "5849de9ab0decf6eaa860692125915388acf49469162655c5d1491a6ce8cb364"},
        {"Sources/StadiumKit/Figures/FigureModel.swift", "    static func build(_ recipe: FigureRecipe",
         "fa569af4e0bba7a4defbd042437375f7dfb553aa3ab7c51b96dcd5b922cf0d90"},
        {"Sources/StadiumKit/Figures/FigureModel.swift", "    static func swiftModel(_ recipe: FigureRecipe",
         "fc095925537f147faab3d2dcf72b7dfd578e9dfed05b46a0bab04e95a702e072"},
        {"Sources/StadiumKit/Figures/FigureBuild.swift", "    var headWidth: Float",
         "c64fd6966b8155716e4b710bd985d3e7e184b1ac077897d6c964248cb7912db1"},
        {"Sources/StadiumKit/Figures/FigureBuild.swift", "    var standingHeads: Float",
         "d68454d19f8a4ecf2c5901fe1eacc14e675b34603fb95543c2c530250b584f49"},
        {"Sources/StadiumKit/Figures/MeshBuilder.swift", "    static func append(_ strip: FaceStrip",
         "f1659fafaea60f906c8f022425f8a5386ac9448701a14ebb44249aa4ac25366a"},
        {"Sources/StadiumKit/Views/PeopleScene.swift", "    private func prepare(_ key: PersonKey",
         "7655b8e64e66b35f7a7601b2506bfe14d8ab94c17694c611656f6814213b98df"},
    };
    swift_check_pins(pins, (int)(sizeof pins / sizeof pins[0]));
}

void test_people(void) {
    skeleton_shape();
    unit_shapes();
    stacked_pins();
    static const struct {
        const char *package, *label;
        bool stacked;
    } packages[] = {{"field", "Field", false}, {"shapes", "Shapes", true}};
    for (size_t k = 0; k < sizeof packages / sizeof packages[0]; k++) {
        char error[512], dir[1024];
        snprintf(dir, sizeof dir, "%s/Sources/StadiumKit/Resources/Skins/%s", stadium_root, packages[k].package);
        sc_package *pkg = sc_package_load(dir, error, sizeof error);
        CHECK(pkg != NULL, "the %s package loads: %s", packages[k].label, error);
        if (!pkg) {
            continue;
        }
        const sc_json *roles = sc_json_get(sc_package_manifest(pkg), "roles");
        int people = 0, styled = 0, models = 0;
        double worst_joint = 0, worst_part = 0;
        for (int r = 0; roles && r < roles->count; r++) {
            for (int i = 0; i < sc_person_count(pkg, roles->keys[r]); i++) {
                sc_person p;
                bool ok = sc_person_load(pkg, roles->keys[r], i, &p, error, sizeof error);
                CHECK(ok, "%s %d loads: %s", roles->keys[r], i, error);
                if (ok) {
                    person_battery(&p);
                    if (p.stacked && strncmp(roles->keys[r], "spectator.", 10) == 0) {
                        stacked_invariants(&p, roles->keys[r]);
                    }
                    if (!p.stacked) {
                        field_cross_check(&p, &worst_joint, &worst_part, &models);
                    }
                    people++;
                    styled += p.stacked == packages[k].stacked;
                }
            }
        }
        CHECK(people == 20 && styled == 20, "twenty %s people, %d, all %s", packages[k].label, people, packages[k].stacked ? "stacked" : "rounded");
        CHECK(packages[k].stacked || models >= 60, "the port and the library agree in %d Field models (joints within %.2g m, parts within %.2g m)",
              models, worst_joint, worst_part);
        sc_package_free(pkg);
    }
}
