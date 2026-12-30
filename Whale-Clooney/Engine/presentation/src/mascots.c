// The flame driver and Whaley's motion follow StadiumKit. Whaley is modeled for the ride
// with flat panels, a stepped face and the original moving parts (see stadium/mascots.h).

#include "stadium/mascots.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

// MARK: Meshes

void sc_mascot_mesh_free(sc_mascot_mesh *m) {
    free(m->positions);
    free(m->normals);
    free(m->indices);
    memset(m, 0, sizeof *m);
}

static void mesh_named(sc_mascot_mesh *m, const char *name, const double paint[3]) {
    memset(m, 0, sizeof *m);
    snprintf(m->name, sizeof m->name, "%s", name);
    memcpy(m->paint, paint, sizeof m->paint);
}

static int mesh_vertex(sc_mascot_mesh *m, sc_v3f p, sc_v3f n) {
    if (m->vertex_count == m->vertex_capacity) {
        m->vertex_capacity = m->vertex_capacity ? m->vertex_capacity * 2 : 64;
        m->positions = realloc(m->positions, sizeof(float) * 3 * (size_t)m->vertex_capacity);
        m->normals = realloc(m->normals, sizeof(float) * 3 * (size_t)m->vertex_capacity);
    }
    float *a = m->positions + 3 * m->vertex_count, *b = m->normals + 3 * m->vertex_count;
    a[0] = p.x, a[1] = p.y, a[2] = p.z;
    b[0] = n.x, b[1] = n.y, b[2] = n.z;
    return m->vertex_count++;
}

static void mesh_index(sc_mascot_mesh *m, uint32_t i) {
    if (m->index_count == m->index_capacity) {
        m->index_capacity = m->index_capacity ? m->index_capacity * 2 : 192;
        m->indices = realloc(m->indices, sizeof(uint32_t) * (size_t)m->index_capacity);
    }
    m->indices[m->index_count++] = i;
}

static void flat_triangle(sc_mascot_mesh *m, sc_v3f a, sc_v3f b, sc_v3f c) {
    sc_v3f normal = normalize(cross(sub(b, a), sub(c, a)));
    // Separate corners keep each face's flat normal at its edges.
    sc_v3f corners[3] = {a, b, c};
    for (int k = 0; k < 3; k++) {
        mesh_index(m, (uint32_t)mesh_vertex(m, corners[k], normal));
    }
}

// MARK: The flame driver

const double sc_flame_palette[SC_FLAME_BANDS][3] = {{1, 0.2, 0}, {1, 0.6, 0}, {1, 1, 0.2}, {1, 1, 1}};

float sc_flame_roll(int tick) {
    int remainder = tick % 360;
    int phase = remainder < 0 ? remainder + 360 : remainder;
    return (float)phase * (2 * FPI / 360);
}

/// The colour band a point of the orb falls in, from the original 24 by 24 sprite's positive quadrant.
static int flame_band(sc_v3f point) {
    int x = (int)(fabsf(point.x / SC_FLAME_RADIUS) * 12), y = (int)(fabsf(point.y / SC_FLAME_RADIUS) * 12);
    x = x < 11 ? x : 11;
    y = y < 11 ? y : 11;
    if (x < 2 && y < 2) {
        return 3;
    }
    static const int yellow[12] = {6, 6, 6, 3, 3, 3, 0, 0, 0, 0, 0, 0};
    if (x < yellow[y]) {
        return 2;
    }
    static const int orange[12] = {9, 9, 9, 7, 6, 6, 4, 3, 3, 0, 0, 0};
    return x < orange[y] ? 1 : 0;
}

#define FLAME_RINGS 12
#define FLAME_SLICES 24

static sc_v3f flame_point(float ring, float slice) {
    float latitude = ring / (float)FLAME_RINGS * FPI;
    float longitude = slice / (float)FLAME_SLICES * 2 * FPI;
    return mul(V(sinf(latitude) * cosf(longitude), sinf(latitude) * sinf(longitude), -cosf(latitude)), SC_FLAME_RADIUS);
}

static int flame_vertex(int ring, int slice, int back) {
    if (ring == 0) {
        return 0;
    }
    if (ring == FLAME_RINGS) {
        return back;
    }
    return 1 + (ring - 1) * FLAME_SLICES + slice % FLAME_SLICES;
}

void sc_flame_parts(sc_mascot_mesh out[SC_FLAME_BANDS]) {
    // Share the poles and the seam to avoid degenerate faces and a crack at 2 pi.
    sc_v3f vertices[2 + (FLAME_RINGS - 1) * FLAME_SLICES];
    int count = 0;
    vertices[count++] = V(0, 0, -SC_FLAME_RADIUS);
    for (int ring = 1; ring < FLAME_RINGS; ring++) {
        for (int slice = 0; slice < FLAME_SLICES; slice++) {
            vertices[count++] = flame_point((float)ring, (float)slice);
        }
    }
    int back = count;
    vertices[count++] = V(0, 0, SC_FLAME_RADIUS);
    for (int b = 0; b < SC_FLAME_BANDS; b++) {
        char name[32] = "flame-band-0";
        name[11] = (char)('0' + b);
        mesh_named(&out[b], name, sc_flame_palette[b]);
    }
    for (int ring = 0; ring < FLAME_RINGS; ring++) {
        for (int slice = 0; slice < FLAME_SLICES; slice++) {
            int colour = flame_band(flame_point((float)ring + 0.5f, (float)slice + 0.5f));
            int a = flame_vertex(ring, slice, back), b = flame_vertex(ring, slice + 1, back);
            int c = flame_vertex(ring + 1, slice, back), d = flame_vertex(ring + 1, slice + 1, back);
            if (ring == 0) {
                flat_triangle(&out[colour], vertices[a], vertices[d], vertices[c]);
            } else if (ring == FLAME_RINGS - 1) {
                flat_triangle(&out[colour], vertices[a], vertices[b], vertices[c]);
            } else {
                flat_triangle(&out[colour], vertices[a], vertices[b], vertices[c]);
                flat_triangle(&out[colour], vertices[b], vertices[d], vertices[c]);
            }
        }
    }
}

// MARK: Whaley

static const double grey[3] = {0.81, 0.81, 0.81};
static const double pale[3] = {0.96, 0.96, 0.96};
static const double red[3] = {1, 0.02, 0.03};
static const double black[3] = {0.02, 0.02, 0.02};
static const double hat_red[3] = {0.64, 0.075, 0.10};
static const double hat_blue[3] = {0.075, 0.13, 0.28};
static const double linen[3] = {0.91, 0.88, 0.77};

#define BODY_RADII V(0.36f, 0.37f, 0.30f)
#define FACE_Z (-BODY_RADII.z)
#define EYE_RADII V(0.108f, 0.15f, 0)

const sc_v3f sc_whaley_blowhole = {0, 0.32f, -0.17f};
const sc_v3f sc_whaley_tail_root = {0, -0.015f, 0.28f};

static sc_v3f eye_centre(float side) { return V(side * 0.115f, 0.106f, FACE_Z - 0.004f); }
static sc_v3f pupil_centre(float side) { return V(side * 0.115f, 0.106f, FACE_Z - 0.008f); }

// The murumüts (Mihkli's cloth wedges, linen binding and top button), tilted back over the blowhole.
#define HAT_CENTRE V(0, 0.285f, 0.048f)
#define HAT_RADII V(0.252f, 0.16f, 0.21f)
#define HAT_TILT (17 * FPI / 180)

static sc_v3f hat_direction(sc_v3f v) {
    float c = cosf(HAT_TILT), s = sinf(HAT_TILT);
    return V(v.x, v.y * c - v.z * s, v.y * s + v.z * c);
}

static sc_v3f hat_point(sc_v3f p) { return add(HAT_CENTRE, hat_direction(p)); }

sc_v3f sc_whaley_fin_root(const sc_whaley_part *fin) {
    float side = fin->centre.x < 0 ? -1.0f : 1.0f;
    return V(side * 0.24f, fin->centre.y, fin->centre.z);
}

static sc_whaley_part part(const char *name, sc_v3f centre, sc_v3f radii, const double paint[3]) {
    sc_whaley_part p = {name, centre, radii, {paint[0], paint[1], paint[2]}};
    return p;
}

void sc_whaley_parts(sc_whaley_part out[SC_WHALEY_PARTS]) {
    int n = 0;
    out[n++] = part("body", V(0, 0, 0), BODY_RADII, grey);
    out[n++] = part("blowhole", sc_whaley_blowhole, V(0.046f, 0, 0.032f), black);
    out[n++] = part("hat-button", hat_point(V(0, HAT_RADII.y, 0)), V(0.026f, 0, 0.026f), linen);
    for (int k = 0; k < 2; k++) {
        float side = k == 0 ? -1.0f : 1.0f;
        out[n++] = part("fin", V(side * 0.32f, -0.09f, 0.04f), V(0.14f, 0.075f, 0.115f), grey);
        out[n++] = part("tail", V(side * 0.13f, -0.015f, 0.36f), V(0.125f, 0.085f, 0.14f), grey);
        out[n++] = part("eye", eye_centre(side), EYE_RADII, pale);
        out[n++] = part("pupil", pupil_centre(side), V(0.037f, 0.078f, 0), black);
        out[n++] = part("eye-glint", add(pupil_centre(side), V(-0.013f, 0.047f, -0.002f)), V(0.014f, 0.014f, 0), pale);
    }
}

sc_v3f sc_whaley_gaze_offset(const sc_whaley_part *part, sc_v3f direction) {
    if (!(strcmp(part->name, "pupil") == 0 || strcmp(part->name, "eye-glint") == 0) || !finite3(direction)) {
        return V(0, 0, 0);
    }
    float length_squared = dot(direction, direction);
    if (!(isfinite(length_squared) && length_squared > 0.00000001f)) {
        return V(0, 0, 0);
    }
    sc_v3f d = divs(direction, sqrtf(length_squared));
    float yaw_limit = 40 * FPI / 180, pitch_limit = 35 * FPI / 180;
    float yaw = fmin_s(yaw_limit, fmax_s(-yaw_limit, atan2f(d.x, -d.z)));
    float pitch = fmin_s(pitch_limit, fmax_s(-pitch_limit, atan2f(d.y, sqrtf(d.x * d.x + d.z * d.z))));
    float x = 0.035f * sinf(yaw) / sinf(yaw_limit);
    float y = 0.04f * sinf(pitch) / sinf(pitch_limit);
    return V(x, y, 0);
}

// MARK: Whaley's faceted model

// 70 faces (58 quads, 12 triangles): 20 body, 16 fins and tail, 15 cap,
// 10 eyes, 8 grin and 1 blowhole. Each quad becomes two triangles in glTF.

// Each panel has its own normal. Use perimeter order so both triangles of a quad light as a single face.
static void panel(sc_mascot_mesh *m, sc_v3f a, sc_v3f b, sc_v3f c, sc_v3f d) {
    sc_v3f normal = normalize(cross(sub(b, a), sub(c, a)));
    uint32_t base = (uint32_t)m->vertex_count;
    mesh_vertex(m, a, normal);
    mesh_vertex(m, b, normal);
    mesh_vertex(m, c, normal);
    mesh_vertex(m, d, normal);
    const uint32_t order[] = {0, 1, 2, 0, 2, 3};
    for (size_t i = 0; i < SC_COUNT(order); i++) {
        mesh_index(m, base + order[i]);
    }
}

static void pixel_rect(sc_mascot_mesh *m, float left, float bottom, float right, float top, float z) {
    panel(m, V(left, bottom, z), V(left, top, z), V(right, top, z), V(right, bottom, z));
}

// The front and belt start on their top edge, with the long sides parallel to the axes.
// Cutting equal distances along x and y keeps the diagonal panels planar between rings.
static void octagon(sc_v3f v[8], float x, float y, float cut, float z) {
    v[0] = V(-x + cut, y, z);
    v[1] = V(x - cut, y, z);
    v[2] = V(x, y - cut, z);
    v[3] = V(x, -y + cut, z);
    v[4] = V(x - cut, -y, z);
    v[5] = V(-x + cut, -y, z);
    v[6] = V(-x, -y + cut, z);
    v[7] = V(-x, y - cut, z);
}

static void whaley_body(sc_mascot_mesh *m, sc_v3f r) {
    sc_v3f front[8], belt[8];
    octagon(front, 0.245f, 0.28f, 0.076f, -r.z);
    octagon(belt, r.x, r.y, 0.16f, 0);
    for (int i = 0; i < 8; i++) {
        int j = (i + 1) % 8;
        panel(m, front[j], front[i], belt[i], belt[j]);
    }
    for (int i = 0; i < 3; i++) {
        panel(m, front[i], front[i + 1], front[6 - i], front[7 - i]);
    }
    // The four rear bevels taper into a small, square tail mount.
    sc_v3f back[] = {V(-0.162f, 0.17f, 0.27f), V(0.162f, 0.17f, 0.27f), V(0.162f, -0.17f, 0.27f), V(-0.162f, -0.17f, 0.27f)};
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        panel(m, belt[2 * i + 1], belt[2 * i], back[i], back[j]);
        flat_triangle(m, belt[2 * j], belt[2 * i + 1], back[j]);
    }
    panel(m, back[3], back[2], back[1], back[0]);
}

// Taper from a rectangular root inside the body to a swept, blunt edge.
static void flipper(sc_mascot_mesh *m, sc_v3f root, sc_v3f across, float thickness, sc_v3f tip) {
    sc_v3f up = V(0, thickness, 0), edge = mul(across, 0.64f);
    sc_v3f a = add(add(root, across), up), b = add(sub(root, across), up);
    sc_v3f c = sub(sub(root, across), up), d = sub(add(root, across), up);
    sc_v3f e = add(tip, edge), f = sub(tip, edge);
    panel(m, a, b, f, e);
    panel(m, c, d, e, f);
    flat_triangle(m, b, c, f);
    flat_triangle(m, d, a, e);
}

void sc_whaley_part_mesh(const sc_whaley_part *part, sc_mascot_mesh *out) {
    mesh_named(out, part->name, part->paint);
    sc_v3f p = part->centre, r = part->radii;
    float side = p.x < 0 ? -1.0f : 1.0f;
    if (!strcmp(part->name, "body")) {
        whaley_body(out, r);
    } else if (!strcmp(part->name, "blowhole")) {
        // The top panel runs from y=.28 at z=-.30 to y=.37 at z=0.
        sc_v3f a = V(r.x, 0, 0), b = V(0, 0.3f * r.z, r.z);
        panel(out, sub(sub(p, a), b), add(sub(p, a), b), add(add(p, a), b), sub(add(p, a), b));
    } else if (!strcmp(part->name, "hat-button")) {
        sc_v3f a = hat_direction(V(r.x, 0, 0)), b = hat_direction(V(0, 0, r.z));
        panel(out, sub(p, a), add(p, b), add(p, a), sub(p, b));
    } else if (!strcmp(part->name, "fin")) {
        flipper(out, sc_whaley_fin_root(part), V(0, 0, -side * r.z), r.y, add(p, V(side * r.x, -0.04f, 0.055f)));
    } else if (!strcmp(part->name, "tail")) {
        flipper(out, V(side * 0.065f, p.y, 0.17f), V(r.x, side * 0.052f, 0), r.y, add(p, V(side * 0.10f, 0.09f, r.z)));
    } else if (!strcmp(part->name, "eye")) {
        // A stepped white surround leaves room for the full gaze travel.
        float inset = 0.034f;
        pixel_rect(out, p.x - r.x, p.y - r.y + inset, p.x + r.x, p.y + r.y - inset, p.z);
        pixel_rect(out, p.x - r.x + inset, p.y + r.y - inset, p.x + r.x - inset, p.y + r.y, p.z);
        pixel_rect(out, p.x - r.x + inset, p.y - r.y, p.x + r.x - inset, p.y - r.y + inset, p.z);
    } else if (!strcmp(part->name, "pupil") || !strcmp(part->name, "eye-glint")) {
        pixel_rect(out, p.x - r.x, p.y - r.y, p.x + r.x, p.y + r.y, p.z);
    }
}

// The original sprite's 32 red cells grouped into eight rectangles. Image right points along -x.
void sc_whaley_mouth(sc_mascot_mesh *out) {
    static const struct { int column, row, width, height; } runs[] = {
        {10, 0, 2, 3}, {6, 2, 2, 1}, {0, 3, 1, 1}, {2, 3, 2, 1}, {5, 3, 6, 1}, {0, 4, 10, 1}, {2, 5, 2, 1}, {7, 5, 3, 1}};
    mesh_named(out, "WhaleyGrin", red);
    for (size_t i = 0; i < SC_COUNT(runs); i++) {
        float x = 0.21f - (float)runs[i].column * 0.035f, y = -0.07f - (float)runs[i].row * 0.024f;
        pixel_rect(out, x - (float)runs[i].width * 0.035f, y - (float)runs[i].height * 0.024f, x, y, FACE_Z - 0.004f);
    }
}

// The six cloth wedges share their seam positions, but each catches the light separately.
void sc_whaley_hat_parts(sc_mascot_mesh out[SC_WHALEY_HAT_PARTS]) {
    sc_v3f lower[6], upper[6], crown[6];
    for (int i = 0; i < 6; i++) {
        float angle = (float)(i - 2) * FPI / 3;
        float x = HAT_RADII.x * cosf(angle), z = HAT_RADII.z * sinf(angle);
        lower[i] = hat_point(V(0.85f * x, -0.026f, 0.85f * z));
        upper[i] = hat_point(V(x, 0.033f, z));
        crown[i] = hat_point(V(0.43f * x, HAT_RADII.y - 0.005f, 0.43f * z));
    }
    mesh_named(&out[6], "hat-rim", linen);
    for (int i = 0; i < 6; i++) {
        char name[32];
        snprintf(name, sizeof name, "hat-panel-%d", i);
        mesh_named(&out[i], name, i % 2 == 0 ? hat_red : hat_blue);
        int j = (i + 1) % 6;
        panel(&out[i], upper[i], crown[i], crown[j], upper[j]);
        panel(&out[6], lower[i], upper[i], upper[j], lower[j]);
    }
    panel(&out[0], crown[0], crown[5], crown[4], crown[1]);
    panel(&out[3], crown[1], crown[4], crown[3], crown[2]);
}

// MARK: Whaley's motion

#define FULL_TURN (2 * FPI)
#define BODY_YAW_REMAINDER (12 * FPI / 180)
#define BODY_PITCH_LIMIT (25 * FPI / 180)
#define EYE_YAW_LIMIT (40 * FPI / 180)
#define EYE_PITCH_LIMIT (35 * FPI / 180)
#define IDLE_HOP 0.05f
#define IDLE_FIN_ANGLE (6 * FPI / 180)
#define IDLE_TAIL_ANGLE (4 * FPI / 180)
#define IDLE_BLEND_TICKS 6.0f

static float eased(float value) {
    float t = fmin_s(1, fmax_s(0, value));
    return t * t * (3 - 2 * t);
}

/// Ry(yaw) Rx(pitch), as the entity's quaternions compose.
static sc_v3f turn(sc_v3f v, float yaw, float pitch) {
    float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    sc_v3f pitched = V(v.x, cp * v.y - sp * v.z, sp * v.y + cp * v.z);
    return V(cy * pitched.x + sy * pitched.z, pitched.y, -sy * pitched.x + cy * pitched.z);
}

static sc_v3f unturn(sc_v3f v, float yaw, float pitch) {
    float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    sc_v3f unturned = V(cy * v.x - sy * v.z, v.y, sy * v.x + cy * v.z);
    return V(unturned.x, cp * unturned.y + sp * unturned.z, -sp * unturned.y + cp * unturned.z);
}

/// WhaleyMotion.unit: scaled before squaring so a large finite target cannot overflow; false for none.
static bool motion_unit(sc_v3f v, sc_v3f *out) {
    if (!finite3(v)) {
        return false;
    }
    float magnitude = fmax_s(fmax_s(fabsf(v.x), fabsf(v.y)), fabsf(v.z));
    if (!(magnitude > 0.000001f)) {
        return false;
    }
    sc_v3f scaled = divs(v, magnitude);
    *out = divs(scaled, sqrtf(dot(scaled, scaled)));
    return true;
}

static float clamped(float value, float limit) { return fmin_s(limit, fmax_s(-limit, value)); }

sc_whaley_pose sc_whaley_motion(sc_v3f origin, double heading_turns, const sc_v3f *target, const sc_water_spray *spray, int tick, int64_t beat_phase) {
    sc_v3f rest = finite3(origin) ? origin : V(0, 0, 0);
    double heading = isfinite(heading_turns) ? fmod(heading_turns, 1) : 0;
    float road_yaw = (float)(-heading * 2 * M_PI);
    sc_v3f position = rest;
    float spin = 0, idle_weight = 1;
    double progress = spray ? sc_water_spray_progress(spray, tick) : -1;
    if (progress >= 0) {
        float t = (float)progress;
        float rise = sinf(FPI * t);
        position.y += 0.9f * rise * rise;
        spin = FULL_TURN * t * t * (3 - 2 * t);
        // Blend the idle motion back in at both ends with no velocity at the joins.
        float age = t * (float)SC_WATER_SPRAY_TICKS;
        float out = eased(age / IDLE_BLEND_TICKS);
        float back = eased((age - (float)SC_WATER_SPRAY_TICKS + IDLE_BLEND_TICKS) / IDLE_BLEND_TICKS);
        idle_weight = 1 - out + back;
    }
    // Mask before converting, to keep the fractional beat in long recordings.
    float beat = (float)(beat_phase & 0xFFFF) / 65536;
    float bounce = sinf(FPI * beat);
    float stroke = sinf(FULL_TURN * beat) * idle_weight;
    position.y += IDLE_HOP * bounce * bounce * idle_weight;
    sc_whaley_pose pose;
    pose.fin_angle = IDLE_FIN_ANGLE * stroke;
    pose.tail_angle = -IDLE_TAIL_ANGLE * stroke;
    float yaw = road_yaw, pitch = 0;
    sc_v3f toward;
    bool has_toward = target && finite3(*target) && motion_unit(sub(*target, position), &toward);
    if (has_toward) {
        float horizontal = sqrtf(toward.x * toward.x + toward.z * toward.z);
        // A target straight up or down gives no new heading.
        if (horizontal > 0.0001f) {
            float target_yaw = atan2f(-toward.x, -toward.z);
            float change = atan2f(sinf(target_yaw - road_yaw), cosf(target_yaw - road_yaw));
            // A periodic share for the eyes avoids a jump as the target crosses the heading's +-pi boundary.
            float eye_share = sinf(change) * BODY_YAW_REMAINDER;
            yaw += change - eye_share;
        }
        pitch = clamped(atan2f(toward.y, horizontal) * 0.65f, BODY_PITCH_LIMIT);
    }
    yaw += spin;
    if (has_toward) {
        sc_v3f local = unturn(toward, yaw, pitch);
        float eye_yaw = clamped(atan2f(-local.x, -local.z), EYE_YAW_LIMIT);
        float horizontal = sqrtf(local.x * local.x + local.z * local.z);
        float eye_pitch = clamped(atan2f(local.y, horizontal), EYE_PITCH_LIMIT);
        pose.gaze = turn(V(0, 0, -1), eye_yaw, eye_pitch);
    } else {
        pose.gaze = V(0, 0, -1);
    }
    pose.position = position;
    pose.yaw = yaw;
    pose.pitch = pitch;
    return pose;
}

sc_v3f sc_whaley_world_point(const sc_whaley_pose *p, sc_v3f local) { return add(p->position, turn(local, p->yaw, p->pitch)); }

sc_frame sc_whaley_frame(const sc_whaley_pose *p) {
    sc_frame f;
    f.origin = p->position;
    f.x = turn(V(1, 0, 0), p->yaw, p->pitch);
    f.y = turn(V(0, 1, 0), p->yaw, p->pitch);
    f.z = turn(V(0, 0, 1), p->yaw, p->pitch);
    return f;
}
