// The flame driver, Whaley and Whaley's motion (see stadium/mascots.h), ported from FlameMascot.swift,
// WhaleyMascot.swift and WhaleyMotion.swift line by line, in Float and in the Swift's order of operations.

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

static sc_v3f mesh_position(const sc_mascot_mesh *m, uint32_t i) { return V(m->positions[3 * i], m->positions[3 * i + 1], m->positions[3 * i + 2]); }

/// SIMD's sum, in lane order, and the mascots' own unit vector.
static sc_v3f unit(sc_v3f v) { return divs(v, sqrtf(dot(v, v))); }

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

static void flame_triangle(sc_mascot_mesh *parts, const sc_v3f *v, int a, int b, int c, int band) {
    sc_v3f u = sub(v[b], v[a]), w = sub(v[c], v[a]);
    sc_v3f x = V(u.y * w.z - u.z * w.y, u.z * w.x - u.x * w.z, u.x * w.y - u.y * w.x);
    sc_v3f normal = divs(x, sqrtf(dot(x, x)));
    // Separate corners keep each face's flat normal at its edges.
    int corners[3] = {a, b, c};
    for (int k = 0; k < 3; k++) {
        mesh_index(&parts[band], (uint32_t)mesh_vertex(&parts[band], v[corners[k]], normal));
    }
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
                flame_triangle(out, vertices, a, d, c, colour);
            } else if (ring == FLAME_RINGS - 1) {
                flame_triangle(out, vertices, a, b, c, colour);
            } else {
                flame_triangle(out, vertices, a, b, c, colour);
                flame_triangle(out, vertices, b, d, c, colour);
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

#define BODY_RADII V(0.36f, 0.37f, 0.32f)
#define EYE_RADII V(0.125f, 0.18f, 0.085f)

const sc_v3f sc_whaley_blowhole = {0, 0.32f, -0.17f};
const sc_v3f sc_whaley_tail_root = {0, -0.015f, 0.28f};

static sc_v3f eye_centre(float side) { return V(side * 0.13f, 0.13f, -0.285f); }
static sc_v3f pupil_centre(float side) { return V(side * 0.12f, 0.13f, -0.362f); }

// The murumüts (Mihkli's cloth wedges, linen binding and top button), tilted back over the blowhole.
#define HAT_CENTRE V(0, 0.27f, 0.075f)
#define HAT_RADII V(0.24f, 0.14f, 0.20f)
#define HAT_TILT (25 * FPI / 180)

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
    out[n++] = part("blowhole", sc_whaley_blowhole, V(0.046f, 0.009f, 0.032f), black);
    out[n++] = part("hat-button", hat_point(V(0, HAT_RADII.y, 0)), V(0.026f, 0.018f, 0.026f), linen);
    for (int k = 0; k < 2; k++) {
        float side = k == 0 ? -1.0f : 1.0f;
        out[n++] = part("fin", V(side * 0.32f, -0.09f, 0.04f), V(0.14f, 0.065f, 0.15f), grey);
        out[n++] = part("tail", V(side * 0.13f, -0.015f, 0.36f), V(0.19f, 0.07f, 0.14f), grey);
        out[n++] = part("eye", eye_centre(side), EYE_RADII, pale);
        out[n++] = part("pupil", pupil_centre(side), V(0.058f, 0.11f, 0.022f), black);
        out[n++] = part("eye-glint", V(side * 0.12f - 0.015f, 0.18f, -0.383f), V(0.017f, 0.026f, 0.008f), pale);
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
    float side = part->centre.x < 0 ? -1.0f : 1.0f;
    sc_v3f rest = sub(pupil_centre(side), eye_centre(side));
    sc_v3f r = EYE_RADII;
    float u0 = (rest.x + x) / r.x, v0 = (rest.y + y) / r.y;
    float u1 = rest.x / r.x, v1 = rest.y / r.y;
    float front_moved = -r.z * sqrtf(fmax_s(0, 1 - u0 * u0 - v0 * v0));
    float front_rest = -r.z * sqrtf(fmax_s(0, 1 - u1 * u1 - v1 * v1));
    return V(x, y, front_moved - front_rest);
}

#define SPHERE_SLICES 32
#define SPHERE_BANDS 24

static uint32_t sphere_at(int band, int slice) { return (uint32_t)(1 + (band - 1) * SPHERE_SLICES + slice % SPHERE_SLICES); }

void sc_whaley_unit_sphere(sc_mascot_mesh *out) {
    mesh_named(out, "WhaleyRoundedUnitSphere", grey);
    sc_v3f top = V(0, 1, 0);
    mesh_vertex(out, top, unit(top));
    for (int band = 1; band < SPHERE_BANDS; band++) {
        float phi = (float)band / (float)SPHERE_BANDS * FPI;
        for (int slice = 0; slice < SPHERE_SLICES; slice++) {
            float theta = (float)slice / (float)SPHERE_SLICES * 2 * FPI;
            sc_v3f p = V(sinf(phi) * cosf(theta), cosf(phi), sinf(phi) * sinf(theta));
            mesh_vertex(out, p, unit(p));
        }
    }
    uint32_t bottom = (uint32_t)out->vertex_count;
    sc_v3f low = V(0, -1, 0);
    mesh_vertex(out, low, unit(low));
    for (int slice = 0; slice < SPHERE_SLICES; slice++) {
        mesh_index(out, 0), mesh_index(out, sphere_at(1, slice + 1)), mesh_index(out, sphere_at(1, slice));
        for (int band = 1; band < SPHERE_BANDS - 1; band++) {
            uint32_t a = sphere_at(band, slice), b = sphere_at(band, slice + 1);
            uint32_t c = sphere_at(band + 1, slice), d = sphere_at(band + 1, slice + 1);
            uint32_t six[6] = {a, b, c, b, d, c};
            for (int k = 0; k < 6; k++) {
                mesh_index(out, six[k]);
            }
        }
        mesh_index(out, sphere_at(SPHERE_BANDS - 1, slice)), mesh_index(out, sphere_at(SPHERE_BANDS - 1, slice + 1)), mesh_index(out, bottom);
    }
}

// MARK: The grin

typedef struct v2 {
    float x, y;
} v2;

static v2 V2(float x, float y) {
    v2 v = {x, y};
    return v;
}
static v2 sub2(v2 a, v2 b) { return V2(a.x - b.x, a.y - b.y); }
static float cross2(v2 a, v2 b) { return a.x * b.y - a.y * b.x; }

/// appendTriangle: a triangle with its face normal, or the given vertex normals; degenerate ones are dropped.
static void append_triangle(sc_mascot_mesh *m, sc_v3f a, sc_v3f b, sc_v3f c, const sc_v3f *normals) {
    sc_v3f n = cross(sub(b, a), sub(c, a));
    float squared = dot(n, n);
    if (!(isfinite(squared) && squared > 1e-20f)) {
        return;
    }
    sc_v3f normal = divs(n, sqrtf(squared));
    sc_v3f corners[3] = {a, b, c};
    for (int k = 0; k < 3; k++) {
        mesh_index(m, (uint32_t)mesh_vertex(m, corners[k], normals ? normals[k] : normal));
    }
}

/// Sutherland-Hodgman: a convex polygon clipped to a triangle's projection on z; returns the new count.
static int clip(const v2 *polygon, int count, const sc_v3f face[3], v2 *out) {
    v2 triangle[3] = {V2(face[0].x, face[0].y), V2(face[1].x, face[1].y), V2(face[2].x, face[2].y)};
    float sign = cross2(sub2(triangle[1], triangle[0]), sub2(triangle[2], triangle[0])) < 0 ? -1.0f : 1.0f;
    v2 result[16], input[16];
    int n = count;
    memcpy(result, polygon, sizeof(v2) * (size_t)count);
    for (int edge = 0; edge < 3; edge++) {
        if (n == 0) {
            break;
        }
        v2 a = triangle[edge], b = triangle[(edge + 1) % 3];
        int m = n;
        memcpy(input, result, sizeof(v2) * (size_t)m);
        n = 0;
        v2 previous = input[m - 1];
        float before = sign * cross2(sub2(b, a), sub2(previous, a));
        for (int i = 0; i < m; i++) {
            v2 current = input[i];
            float after = sign * cross2(sub2(b, a), sub2(current, a));
            if ((before >= -0.00000001f) != (after >= -0.00000001f)) {
                float t = fmin_s(1, fmax_s(0, before / (before - after)));
                result[n++] = V2(previous.x + (current.x - previous.x) * t, previous.y + (current.y - previous.y) * t);
            }
            if (after >= -0.00000001f) {
                result[n++] = current;
            }
            previous = current;
            before = after;
        }
    }
    memcpy(out, result, sizeof(v2) * (size_t)n);
    return n;
}

/// The legacy sprite's 32 red mouth pixels, row by row from the top; image right is Whaley's -x.
static const int grin_rows[6][12] = {{10, 11, -1}, {10, 11, -1}, {6, 7, 10, 11, -1}, {0, 2, 3, 5, 6, 7, 8, 9, 10, -1}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, -1},
                                     {2, 3, 7, 8, 9, -1}};

static bool grin_filled(int row, int column) {
    if (row < 0 || row >= 6) {
        return false;
    }
    for (int k = 0; grin_rows[row][k] >= 0; k++) {
        if (grin_rows[row][k] == column) {
            return true;
        }
    }
    return false;
}

static bool on_edge(float value, float other, float edge) { return fabsf(value - edge) < 0.000001f && fabsf(other - edge) < 0.000001f; }

void sc_whaley_mouth(sc_mascot_mesh *out) {
    const float cell_x = 0.035f, cell_y = 0.024f;
    const float image_left_x = 0.21f, top = -0.07f, relief = 0.002f;
    sc_mascot_mesh sphere;
    sc_whaley_unit_sphere(&sphere);
    sc_v3f radii = BODY_RADII;
    // The body's triangles that face the grin's side (-z).
    int face_count = 0;
    sc_v3f(*faces)[3] = malloc(sizeof *faces * (size_t)(sphere.index_count / 3));
    for (int i = 0; i < sphere.index_count; i += 3) {
        sc_v3f face[3];
        for (int k = 0; k < 3; k++) {
            face[k] = mulv(mesh_position(&sphere, sphere.indices[i + k]), radii);
        }
        if (cross(sub(face[1], face[0]), sub(face[2], face[0])).z < -0.000001f) {
            memcpy(faces[face_count++], face, sizeof face);
        }
    }
    mesh_named(out, "WhaleyGrin", red);
    for (int row = 0; row < 6; row++) {
        for (int k = 0; grin_rows[row][k] >= 0; k++) {
            int column = grin_rows[row][k];
            float x1 = image_left_x - (float)column * cell_x, x0 = x1 - cell_x;
            float y1 = top - (float)row * cell_y, y0 = y1 - cell_y;
            v2 rectangle[4] = {V2(x0, y0), V2(x1, y0), V2(x1, y1), V2(x0, y1)};
            for (int f = 0; f < face_count; f++) {
                const sc_v3f *face = faces[f];
                v2 polygon[16];
                int n = clip(rectangle, 4, face, polygon);
                if (n < 3) {
                    continue;
                }
                sc_v3f normal = cross(sub(face[1], face[0]), sub(face[2], face[0]));
                sc_v3f back[16], front[16], normals[16];
                for (int i = 0; i < n; i++) {
                    v2 p = polygon[i];
                    float z = face[0].z - (normal.x * (p.x - face[0].x) + normal.y * (p.y - face[0].y)) / normal.z;
                    back[i] = V(p.x, p.y, z);
                    front[i] = sub(back[i], V(0, 0, relief));
                    normals[i] = unit(divv(back[i], mulv(radii, radii)));
                }
                for (int i = 1; i < n - 1; i++) {
                    sc_v3f corner_normals[3] = {normals[0], normals[i + 1], normals[i]};
                    append_triangle(out, front[0], front[i + 1], front[i], corner_normals);
                }
                // Only the silhouette's edges need walls; shared edges already meet at the same depth.
                for (int i = 0; i < n; i++) {
                    int next = (i + 1) % n;
                    v2 a = polygon[i], b = polygon[next];
                    bool boundary = (on_edge(a.x, b.x, x0) && !grin_filled(row, column + 1)) || (on_edge(a.x, b.x, x1) && !grin_filled(row, column - 1)) ||
                                    (on_edge(a.y, b.y, y1) && !grin_filled(row - 1, column)) || (on_edge(a.y, b.y, y0) && !grin_filled(row + 1, column));
                    if (boundary) {
                        append_triangle(out, front[i], front[next], back[i], NULL);
                        append_triangle(out, front[next], back[next], back[i], NULL);
                    }
                }
            }
        }
    }
    free(faces);
    sc_mascot_mesh_free(&sphere);
}

// MARK: The cap

void sc_whaley_hat_parts(sc_mascot_mesh out[SC_WHALEY_HAT_PARTS]) {
    const int panels = 6, rings = 8, slices = 6;
    float sector = 2 * FPI / (float)panels;
    sc_v3f r = HAT_RADII;
    for (int panel = 0; panel < panels; panel++) {
        float first_angle = -FPI / 2 - sector / 2 + (float)panel * sector;
        char name[32] = "hat-panel-0";
        name[10] = (char)('0' + panel);
        mesh_named(&out[panel], name, panel % 2 == 0 ? hat_red : hat_blue);
        mesh_vertex(&out[panel], hat_point(V(0, r.y, 0)), hat_direction(V(0, 1, 0)));
        for (int ring = 1; ring <= rings; ring++) {
            float phi = (float)ring / (float)rings * FPI / 2;
            for (int slice = 0; slice <= slices; slice++) {
                float theta = first_angle + (float)slice / (float)slices * sector;
                sc_v3f p = V(r.x * sinf(phi) * cosf(theta), r.y * cosf(phi), r.z * sinf(phi) * sinf(theta));
                mesh_vertex(&out[panel], hat_point(p), hat_direction(unit(divv(p, mulv(r, r)))));
            }
        }
        for (int slice = 0; slice < slices; slice++) {
            mesh_index(&out[panel], 0), mesh_index(&out[panel], (uint32_t)(slice + 2)), mesh_index(&out[panel], (uint32_t)(slice + 1));
        }
        for (int ring = 0; ring < rings - 1; ring++) {
            for (int slice = 0; slice < slices; slice++) {
                uint32_t a = (uint32_t)(1 + ring * (slices + 1) + slice);
                uint32_t b = a + 1, c = a + (uint32_t)(slices + 1), d = c + 1;
                uint32_t six[6] = {a, b, c, b, d, c};
                for (int k = 0; k < 6; k++) {
                    mesh_index(&out[panel], six[k]);
                }
            }
        }
    }
    sc_mascot_mesh *rim = &out[panels];
    mesh_named(rim, "hat-rim", linen);
    int segments = panels * slices;
    for (int segment = 0; segment <= segments; segment++) {
        float theta = (float)segment / (float)segments * 2 * FPI;
        float x = r.x * 1.015f * cosf(theta);
        float z = r.z * 1.015f * sinf(theta);
        sc_v3f n = hat_direction(unit(V(cosf(theta) / r.x, 0, sinf(theta) / r.z)));
        mesh_vertex(rim, hat_point(V(x, -0.014f, z)), n);
        mesh_vertex(rim, hat_point(V(x, 0.006f, z)), n);
        if (segment < segments) {
            uint32_t a = (uint32_t)(segment * 2), b = a + 1, c = a + 2, d = a + 3;
            uint32_t six[6] = {a, b, c, b, d, c};
            for (int k = 0; k < 6; k++) {
                mesh_index(rim, six[k]);
            }
        }
    }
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
