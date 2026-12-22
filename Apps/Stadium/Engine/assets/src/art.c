// Meshes built as StadiumKit builds art without FieldConstruction (see stadium/art.h).

#include "stadium/art.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/people.h"

/// Double.pi.
#define ART_PI 3.141592653589793

// MARK: Batches

void sc_art_free(sc_art *a) {
    for (int i = 0; i < a->count; i++) {
        free(a->batch[i].positions);
        free(a->batch[i].normals);
        free(a->batch[i].indices);
    }
    free(a->batch);
    memset(a, 0, sizeof *a);
}

static bool same_material(const sc_art_material *x, const sc_art_material *y) {
    return strcmp(x->name, y->name) == 0 && x->srgb[0] == y->srgb[0] && x->srgb[1] == y->srgb[1] && x->srgb[2] == y->srgb[2] &&
           x->roughness == y->roughness && x->metallic == y->metallic && x->unlit == y->unlit && x->from_package == y->from_package;
}

int sc_art_material_index(sc_art *a, const sc_art_material *m) {
    for (int i = 0; i < a->count; i++) {
        if (same_material(&a->batch[i].material, m)) {
            return i;
        }
    }
    if (a->count == a->capacity) {
        a->capacity = a->capacity ? 2 * a->capacity : 16;
        a->batch = realloc(a->batch, sizeof(sc_art_batch) * (size_t)a->capacity);
    }
    sc_art_batch *b = &a->batch[a->count];
    memset(b, 0, sizeof *b);
    b->material = *m;
    return a->count++;
}

static int material_of(sc_art *a, const char *name, const double srgb[3], bool metallic, bool unlit, bool from_package) {
    sc_art_material m;
    memset(&m, 0, sizeof m);
    strncpy(m.name, name, sizeof m.name - 1);
    memcpy(m.srgb, srgb, sizeof m.srgb);
    m.metallic = metallic;
    m.unlit = unlit;
    m.from_package = from_package;
    return sc_art_material_index(a, &m);
}

int sc_art_simple(sc_art *a, const char *name, const double srgb[3], bool metallic, bool from_package) {
    return material_of(a, name, srgb, metallic, false, from_package);
}

int sc_art_unlit(sc_art *a, const char *name, const double srgb[3], bool from_package) {
    return material_of(a, name, srgb, false, true, from_package);
}

uint32_t sc_art_triangles(const sc_art *a) {
    uint32_t n = 0;
    for (int i = 0; i < a->count; i++) {
        n += a->batch[i].index_count / 3;
    }
    return n;
}

static void reserve(sc_art_batch *b, uint32_t vertices, uint32_t indices) {
    if (b->vertex_count + vertices > b->vertex_capacity) {
        while (b->vertex_count + vertices > b->vertex_capacity) {
            b->vertex_capacity = b->vertex_capacity ? 2 * b->vertex_capacity : 256;
        }
        b->positions = realloc(b->positions, sizeof(float) * 3 * b->vertex_capacity);
        b->normals = realloc(b->normals, sizeof(float) * 3 * b->vertex_capacity);
    }
    if (b->index_count + indices > b->index_capacity) {
        while (b->index_count + indices > b->index_capacity) {
            b->index_capacity = b->index_capacity ? 2 * b->index_capacity : 512;
        }
        b->indices = realloc(b->indices, sizeof(uint32_t) * b->index_capacity);
    }
}

static uint32_t vertex(sc_art_batch *b, const float p[3], const float n[3]) {
    reserve(b, 1, 0);
    memcpy(b->positions + 3 * b->vertex_count, p, 12);
    memcpy(b->normals + 3 * b->vertex_count, n, 12);
    return b->vertex_count++;
}

static void triangle(sc_art_batch *b, uint32_t i, uint32_t j, uint32_t k) {
    reserve(b, 0, 3);
    b->indices[b->index_count++] = i, b->indices[b->index_count++] = j, b->indices[b->index_count++] = k;
}

// MARK: Transforms

sc_affine sc_affine_identity(void) {
    sc_affine a;
    memset(&a, 0, sizeof a);
    a.m[0][0] = a.m[1][1] = a.m[2][2] = 1;
    return a;
}

sc_affine sc_affine_translation(double x, double y, double z) {
    sc_affine a = sc_affine_identity();
    a.t[0] = x, a.t[1] = y, a.t[2] = z;
    return a;
}

sc_affine sc_affine_turn_y(double radians) {
    sc_affine a = sc_affine_identity();
    double c = cos(radians), s = sin(radians);
    a.m[0][0] = c, a.m[0][2] = s, a.m[2][0] = -s, a.m[2][2] = c;
    return a;
}

sc_affine sc_affine_turn_x(double radians) {
    sc_affine a = sc_affine_identity();
    double c = cos(radians), s = sin(radians);
    a.m[1][1] = c, a.m[1][2] = -s, a.m[2][1] = s, a.m[2][2] = c;
    return a;
}

sc_affine sc_affine_turn_z(double radians) {
    sc_affine a = sc_affine_identity();
    double c = cos(radians), s = sin(radians);
    a.m[0][0] = c, a.m[0][1] = -s, a.m[1][0] = s, a.m[1][1] = c;
    return a;
}

sc_affine sc_affine_scale(double x, double y, double z) {
    sc_affine a = sc_affine_identity();
    a.m[0][0] = x, a.m[1][1] = y, a.m[2][2] = z;
    return a;
}

sc_affine sc_affine_compose(const sc_affine *parent, const sc_affine *child) {
    sc_affine out;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            out.m[i][j] = parent->m[i][0] * child->m[0][j] + parent->m[i][1] * child->m[1][j] + parent->m[i][2] * child->m[2][j];
        }
        out.t[i] = parent->m[i][0] * child->t[0] + parent->m[i][1] * child->t[1] + parent->m[i][2] * child->t[2] + parent->t[i];
    }
    return out;
}

void sc_affine_point(const sc_affine *a, const double p[3], double out[3]) {
    for (int i = 0; i < 3; i++) {
        out[i] = a->m[i][0] * p[0] + a->m[i][1] * p[1] + a->m[i][2] * p[2] + a->t[i];
    }
}

/// A normal through the transform's inverse transpose (the cofactor matrix, which has the same direction), made unit.
static void transform_normal(const sc_affine *a, const double n[3], float out[3]) {
    const double(*m)[3] = (const double(*)[3])a->m;
    double c[3][3] = {{m[1][1] * m[2][2] - m[1][2] * m[2][1], m[1][2] * m[2][0] - m[1][0] * m[2][2], m[1][0] * m[2][1] - m[1][1] * m[2][0]},
                      {m[0][2] * m[2][1] - m[0][1] * m[2][2], m[0][0] * m[2][2] - m[0][2] * m[2][0], m[0][1] * m[2][0] - m[0][0] * m[2][1]},
                      {m[0][1] * m[1][2] - m[0][2] * m[1][1], m[0][2] * m[1][0] - m[0][0] * m[1][2], m[0][0] * m[1][1] - m[0][1] * m[1][0]}};
    double det = m[0][0] * c[0][0] + m[0][1] * c[0][1] + m[0][2] * c[0][2];
    double v[3];
    for (int i = 0; i < 3; i++) {
        v[i] = (c[i][0] * n[0] + c[i][1] * n[1] + c[i][2] * n[2]) * (det < 0 ? -1 : 1);
    }
    double l = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    for (int i = 0; i < 3; i++) {
        out[i] = (float)(l > 0 ? v[i] / l : (i == 1));
    }
}

/// A transformed vertex: the position rounded once, from double.
static uint32_t put(sc_art_batch *b, const sc_affine *at, const double p[3], const double n[3]) {
    double q[3];
    sc_affine_point(at, p, q);
    float fp[3] = {(float)q[0], (float)q[1], (float)q[2]}, fn[3];
    transform_normal(at, n, fn);
    return vertex(b, fp, fn);
}

/// A triangle wound counterclockwise about its vertices' normal, as RealityKit's outward faces are.
static void facing(sc_art_batch *b, uint32_t i, uint32_t j, uint32_t k) {
    const float *p = b->positions, *n = b->normals;
    double e1[3], e2[3], g[3];
    for (int c = 0; c < 3; c++) {
        e1[c] = (double)p[3 * j + c] - p[3 * i + c], e2[c] = (double)p[3 * k + c] - p[3 * i + c];
    }
    g[0] = e1[1] * e2[2] - e1[2] * e2[1], g[1] = e1[2] * e2[0] - e1[0] * e2[2], g[2] = e1[0] * e2[1] - e1[1] * e2[0];
    double towards = 0;
    for (int c = 0; c < 3; c++) {
        towards += g[c] * ((double)n[3 * i + c] + n[3 * j + c] + n[3 * k + c]);
    }
    if (towards < 0) {
        triangle(b, i, k, j);
    } else {
        triangle(b, i, j, k);
    }
}

// MARK: RealityKit's primitives

void sc_art_box(sc_art *a, int material, const sc_affine *at, double width, double height, double depth) {
    sc_art_batch *b = &a->batch[material];
    double half[3] = {width / 2, height / 2, depth / 2};
    // Each face: its normal axis and the two axes across it, four corners.
    for (int axis = 0; axis < 3; axis++) {
        for (int sign = 1; sign >= -1; sign -= 2) {
            int u = (axis + 1) % 3, v = (axis + 2) % 3;
            double n[3] = {0, 0, 0};
            n[axis] = sign;
            uint32_t corner[4];
            static const int us[4] = {-1, 1, 1, -1}, vs[4] = {-1, -1, 1, 1};
            for (int c = 0; c < 4; c++) {
                double p[3];
                p[axis] = sign * half[axis], p[u] = us[c] * half[u], p[v] = vs[c] * half[v];
                corner[c] = put(b, at, p, n);
            }
            facing(b, corner[0], corner[1], corner[2]);
            facing(b, corner[0], corner[2], corner[3]);
        }
    }
}

void sc_art_cylinder(sc_art *a, int material, const sc_affine *at, double height, double radius) {
    sc_art_batch *b = &a->batch[material];
    const int n = SC_ART_CYLINDER_SIDES;
    uint32_t top[SC_ART_CYLINDER_SIDES], bottom[SC_ART_CYLINDER_SIDES];
    // The side, smooth; the caps, flat fans.
    for (int k = 0; k < n; k++) {
        double t = 2 * ART_PI * k / n, c = cos(t), s = sin(t);
        double normal[3] = {c, 0, s}, up[3] = {radius * c, height / 2, radius * s}, down[3] = {radius * c, -height / 2, radius * s};
        top[k] = put(b, at, up, normal);
        bottom[k] = put(b, at, down, normal);
    }
    for (int k = 0; k < n; k++) {
        int l = (k + 1) % n;
        facing(b, bottom[k], top[k], top[l]);
        facing(b, bottom[k], top[l], bottom[l]);
    }
    for (int cap = 0; cap < 2; cap++) {
        double y = cap == 0 ? height / 2 : -height / 2, normal[3] = {0, cap == 0 ? 1 : -1, 0}, centre[3] = {0, y, 0};
        uint32_t middle = put(b, at, centre, normal), rim[SC_ART_CYLINDER_SIDES];
        for (int k = 0; k < n; k++) {
            double t = 2 * ART_PI * k / n, p[3] = {radius * cos(t), y, radius * sin(t)};
            rim[k] = put(b, at, p, normal);
        }
        for (int k = 0; k < n; k++) {
            facing(b, middle, rim[k], rim[(k + 1) % n]);
        }
    }
}

void sc_art_sphere(sc_art *a, int material, const sc_affine *at, double radius) {
    sc_art_batch *b = &a->batch[material];
    const int slices = SC_ART_SPHERE_SLICES, bands = SC_ART_SPHERE_BANDS;
    double pole[3] = {0, 1, 0}, south[3] = {0, -1, 0};
    double p[3] = {0, radius, 0};
    uint32_t north = put(b, at, p, pole);
    uint32_t ring[SC_ART_SPHERE_BANDS][SC_ART_SPHERE_SLICES];
    for (int band = 1; band < bands; band++) {
        double phi = ART_PI * band / bands;
        for (int k = 0; k < slices; k++) {
            double theta = 2 * ART_PI * k / slices;
            double n[3] = {sin(phi) * cos(theta), cos(phi), sin(phi) * sin(theta)}, q[3] = {radius * n[0], radius * n[1], radius * n[2]};
            ring[band][k] = put(b, at, q, n);
        }
    }
    p[1] = -radius;
    uint32_t bottom = put(b, at, p, south);
    for (int k = 0; k < slices; k++) {
        int l = (k + 1) % slices;
        facing(b, north, ring[1][l], ring[1][k]);
        for (int band = 1; band + 1 < bands; band++) {
            facing(b, ring[band][k], ring[band][l], ring[band + 1][l]);
            facing(b, ring[band][k], ring[band + 1][l], ring[band + 1][k]);
        }
        facing(b, ring[bands - 1][k], ring[bands - 1][l], bottom);
    }
}

// MARK: MeshBuilder

void sc_art_part(sc_art *a, int material, const fc_part *part, bool coarse) {
    // The people's own tessellation, so the arithmetic is MeshBuilder's (people.c).
    sc_person_batches one = {0};
    sc_person_tessellate(part, 1, NULL, coarse, &one);
    sc_art_batch *b = &a->batch[material];
    for (int i = 0; i < one.count; i++) {
        const sc_person_batch *p = &one.batch[i];
        uint32_t first = b->vertex_count;
        for (uint32_t v = 0; v < p->vertex_count; v++) {
            vertex(b, p->positions + 3 * v, p->normals + 3 * v);
        }
        for (uint32_t k = 0; k + 2 < p->index_count; k += 3) {
            triangle(b, first + p->indices[k], first + p->indices[k + 1], first + p->indices[k + 2]);
        }
    }
    sc_person_batches_free(&one);
}

void sc_art_triangle(sc_art *a, int material, const float points[3][3], const float normal[3]) {
    sc_art_batch *b = &a->batch[material];
    uint32_t first = b->vertex_count;
    for (int i = 0; i < 3; i++) {
        vertex(b, points[i], normal);
    }
    facing(b, first, first + 1, first + 2);
}

void sc_art_quad(sc_art *a, int material, const float points[4][3], const float normal[3]) {
    sc_art_batch *b = &a->batch[material];
    uint32_t first = b->vertex_count;
    for (int k = 0; k < 4; k++) {
        vertex(b, points[k], normal);
    }
    facing(b, first, first + 1, first + 2);
    facing(b, first, first + 2, first + 3);
}

void sc_art_polygon(sc_art *a, int material, const float (*points)[3], int count, const float normal[3]) {
    if (count < 3) {
        return;
    }
    sc_art_batch *b = &a->batch[material];
    // FigureRig.unit(normal).
    float n[3] = {normal[0], normal[1], normal[2]};
    float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l > 1e-6f) {
        n[0] /= l, n[1] /= l, n[2] /= l;
    } else {
        n[0] = 0, n[1] = 1, n[2] = 0;
    }
    float back_n[3] = {-n[0], -n[1], -n[2]};
    float centre[3] = {0, 0, 0};
    for (int k = 0; k < count; k++) {
        centre[0] += points[k][0], centre[1] += points[k][1], centre[2] += points[k][2];
    }
    centre[0] /= (float)count, centre[1] /= (float)count, centre[2] /= (float)count;
    uint32_t first = vertex(b, centre, n);
    for (int k = 0; k < count; k++) {
        vertex(b, points[k], n);
    }
    uint32_t back = vertex(b, centre, back_n);
    for (int k = 0; k < count; k++) {
        vertex(b, points[k], back_n);
    }
    for (int k = 0; k < count; k++) {
        uint32_t i = (uint32_t)k + 1, j = (uint32_t)((k + 1) % count) + 1;
        float ab[3], cb[3];
        for (int c = 0; c < 3; c++) {
            ab[c] = points[i - 1][c] - centre[c], cb[c] = points[j - 1][c] - centre[c];
        }
        float cross[3] = {ab[1] * cb[2] - ab[2] * cb[1], ab[2] * cb[0] - ab[0] * cb[2], ab[0] * cb[1] - ab[1] * cb[0]};
        float area = cross[0] * n[0] + cross[1] * n[1] + cross[2] * n[2];
        if (!(fabsf(area) > 1e-12f)) {
            continue;
        }
        // The front face counterclockwise about the normal, the back face the other way.
        if (area > 0) {
            triangle(b, first, first + i, first + j);
            triangle(b, back, back + j, back + i);
        } else {
            triangle(b, first, first + j, first + i);
            triangle(b, back, back + i, back + j);
        }
    }
}

// MARK: Lettering

/// One glyph: up to six quads in a 4 by 6 cell, x right and y up.
typedef struct glyph {
    uint32_t c;
    int n;
    float q[6][8];
} glyph;

#define R(x0, y0, x1, y1) {x0, y0, x1, y0, x1, y1, x0, y1}
/// fc_marks.c's alphabet, unchanged, then the letters it lacks and a middle dot, drawn in its style: broad strokes of
/// 0.8 units, squared corners with chamfers, open counters.
static const glyph glyphs[] = {
    {'A', 4, {{0, 0, 0.9f, 0, 2.3f, 6, 1.5f, 6}, {3.1f, 0, 4, 0, 2.5f, 6, 1.7f, 6}, R(1.0f, 1.9f, 3.0f, 2.7f), R(1.6f, 5.2f, 2.4f, 6)}},
    {'C', 5,
     {R(1.0f, 5.2f, 4, 6), R(0, 1.0f, 0.8f, 5.0f), R(1.0f, 0, 4, 0.8f), {0, 5.0f, 0.8f, 5.0f, 1.0f, 6, 1.0f, 5.2f},
      {0, 1.0f, 1.0f, 0, 1.0f, 0.8f, 0.8f, 1.0f}}},
    {'E', 4, {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.8f, 6), R(0.8f, 2.6f, 3.2f, 3.4f), R(0.8f, 0, 3.8f, 0.8f)}},
    {'K', 3, {R(0, 0, 0.8f, 6), {0.8f, 2.6f, 1.8f, 2.6f, 4, 6, 3.0f, 6}, {1.7f, 3.3f, 1.2f, 2.6f, 3.0f, 0, 4, 0}}},
    {'L', 2, {R(0, 0, 0.8f, 6), R(0.8f, 0, 3.8f, 0.8f)}},
    {'N', 3, {R(0, 0, 0.8f, 6), R(3.2f, 0, 4, 6), {0.8f, 6, 0.8f, 4.6f, 3.2f, 0, 3.2f, 1.4f}}},
    {'P', 5,
     {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.0f, 6), R(3.2f, 3.6f, 4, 5.0f), R(0.8f, 2.6f, 3.0f, 3.4f), {3.0f, 5.2f, 3.2f, 5.0f, 4, 5.0f, 3.0f, 6}}},
    {'R', 6, {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.0f, 6), R(3.2f, 3.6f, 4, 5.0f), R(0.8f, 2.6f, 3.0f, 3.4f), {3.0f, 5.2f, 3.2f, 5.0f, 4, 5.0f, 3.0f, 6},
              {2.0f, 2.6f, 3.0f, 2.6f, 4, 0, 3.0f, 0}}},
    {'S', 5, {R(1.0f, 5.2f, 4, 6), R(0, 3.4f, 0.8f, 5.0f), R(0.8f, 2.6f, 3.2f, 3.4f), R(3.2f, 1.0f, 4, 2.6f), R(0, 0, 3.0f, 0.8f)}},
    {'T', 2, {R(0, 5.2f, 4, 6), R(1.6f, 0, 2.4f, 5.2f)}},
    {'U', 4, {R(0, 1.0f, 0.8f, 6), R(3.2f, 1.0f, 4, 6), R(1.0f, 0, 3.0f, 0.8f), {0, 1.0f, 1.0f, 0, 1.0f, 0.8f, 0.8f, 1.0f}}},
    {'O', 4, {R(0, 1.0f, 0.8f, 5.0f), R(3.2f, 1.0f, 4, 5.0f), R(1.0f, 0, 3.0f, 0.8f), R(1.0f, 5.2f, 3.0f, 6)}},
    {'I', 1, {R(1.6f, 0, 2.4f, 6)}},
    {'H', 3, {R(0, 0, 0.8f, 6), R(3.2f, 0, 4, 6), R(0.8f, 2.6f, 3.2f, 3.4f)}},
    {'B', 5, {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.2f, 6), R(0.8f, 0, 3.2f, 0.8f), R(0.8f, 2.6f, 3.2f, 3.4f), R(3.2f, 0.8f, 4, 5.2f)}},
    {'D', 4, {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.0f, 6), R(0.8f, 0, 3.0f, 0.8f), R(3.2f, 1.0f, 4, 5.0f)}},
    {'M', 4, {R(0, 0, 0.8f, 6), R(3.2f, 0, 4, 6), {0.8f, 6, 0.8f, 4.8f, 2.0f, 2.6f, 2.0f, 3.9f}, {3.2f, 6, 2.0f, 3.9f, 2.0f, 2.6f, 3.2f, 4.8f}}},
    {'G', 5, {R(1.0f, 5.2f, 4, 6), R(0, 1.0f, 0.8f, 5.0f), R(1.0f, 0, 4, 0.8f), R(3.2f, 0.8f, 4, 2.9f), R(2.2f, 2.3f, 3.2f, 2.9f)}},
    {'W', 4, {R(0, 0, 0.8f, 6), R(3.2f, 0, 4, 6), {0.8f, 0, 0.8f, 1.2f, 2.0f, 3.4f, 2.0f, 2.1f}, {3.2f, 0, 2.0f, 2.1f, 2.0f, 3.4f, 3.2f, 1.2f}}},
    // The engine's additions.
    {'F', 3, {R(0, 0, 0.8f, 6), R(0.8f, 5.2f, 3.8f, 6), R(0.8f, 2.6f, 3.2f, 3.4f)}},
    {'J', 5, {R(3.2f, 1.0f, 4, 6), R(1.0f, 0, 3.0f, 0.8f), {3.0f, 0, 4, 1.0f, 3.2f, 1.0f, 3.0f, 0.8f}, R(0, 1.0f, 0.8f, 2.2f),
              {0, 1.0f, 1.0f, 0, 1.0f, 0.8f, 0.8f, 1.0f}}},
    {'Q', 5,
     {R(0, 1.0f, 0.8f, 5.0f), R(3.2f, 1.0f, 4, 5.0f), R(1.0f, 0, 3.0f, 0.8f), R(1.0f, 5.2f, 3.0f, 6), {2.0f, 2.0f, 2.8f, 2.0f, 4, 0, 3.2f, 0}}},
    {'V', 2, {{0, 6, 1.5f, 0, 2.3f, 0, 0.9f, 6}, {3.1f, 6, 1.7f, 0, 2.5f, 0, 4, 6}}},
    {'X', 2, {{0, 0, 0.9f, 0, 4, 6, 3.1f, 6}, {3.1f, 0, 4, 0, 0.9f, 6, 0, 6}}},
    {'Y', 3, {{0, 6, 1.6f, 3.0f, 2.4f, 3.0f, 0.9f, 6}, {3.1f, 6, 1.6f, 3.0f, 2.4f, 3.0f, 4, 6}, R(1.6f, 0, 2.4f, 3.0f)}},
    {'Z', 3, {R(0, 5.2f, 4, 6), R(0, 0, 4, 0.8f), {3.1f, 5.2f, 4, 5.2f, 0.9f, 0.8f, 0, 0.8f}}},
    {0x00B7, 1, {R(1.6f, 2.6f, 2.4f, 3.4f)}},
};
#undef R

static uint32_t upper(uint32_t c) { return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c; }

static const glyph *find_glyph(uint32_t c) {
    c = upper(c);
    for (size_t i = 0; i < sizeof glyphs / sizeof glyphs[0]; i++) {
        if (glyphs[i].c == c) {
            return &glyphs[i];
        }
    }
    return NULL;
}

bool sc_art_has_glyph(uint32_t codepoint) { return find_glyph(codepoint) != NULL; }

/// The next code point of UTF-8 text (a malformed byte stands for itself).
static uint32_t next_codepoint(const unsigned char **p) {
    const unsigned char *s = *p;
    uint32_t c = s[0];
    if (c >= 0xC0 && c < 0xE0 && (s[1] & 0xC0) == 0x80) {
        *p += 2;
        return ((c & 0x1F) << 6) | (s[1] & 0x3F);
    }
    if (c >= 0xE0 && c < 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        *p += 3;
        return ((c & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) | (s[2] & 0x3F);
    }
    *p += 1;
    return c;
}

double sc_art_lettering_width(const char *utf8, double cap) {
    double unit = cap / 6, w = 0;
    int n = 0;
    for (const unsigned char *p = (const unsigned char *)utf8; *p; n++) {
        w += next_codepoint(&p) == ' ' ? 3 : 4;
    }
    return (w + (n > 1 ? (n - 1) * 1.2 : 0)) * unit;
}

int sc_art_lettering_quads(const char *utf8, double cap, float (*out)[8], int max) {
    double unit = cap / 6, x = 0;
    int n = 0;
    for (const unsigned char *p = (const unsigned char *)utf8; *p;) {
        uint32_t c = next_codepoint(&p);
        const glyph *g = find_glyph(c);
        for (int i = 0; g && i < g->n; i++, n++) {
            for (int k = 0; n < max && k < 4; k++) {
                out[n][2 * k] = (float)(x + g->q[i][2 * k] * unit);
                out[n][2 * k + 1] = (float)(g->q[i][2 * k + 1] * unit);
            }
        }
        x += (c == ' ' ? 3 : 4) * unit + 1.2 * unit;
    }
    return n;
}

void sc_art_lettering(sc_art *a, int material, const sc_affine *at, const char *utf8, double cap) {
    sc_art_batch *b = &a->batch[material];
    double unit = cap / 6, x = 0, n[3] = {0, 0, 1};
    for (const unsigned char *p = (const unsigned char *)utf8; *p;) {
        uint32_t c = next_codepoint(&p);
        const glyph *g = find_glyph(c);
        for (int i = 0; g && i < g->n; i++) {
            uint32_t corner[4];
            for (int k = 0; k < 4; k++) {
                double q[3] = {x + g->q[i][2 * k] * unit, g->q[i][2 * k + 1] * unit, 0};
                corner[k] = put(b, at, q, n);
            }
            facing(b, corner[0], corner[1], corner[2]);
            facing(b, corner[0], corner[2], corner[3]);
        }
        x += (c == ' ' ? 3 : 4) * unit + 1.2 * unit;
    }
}
