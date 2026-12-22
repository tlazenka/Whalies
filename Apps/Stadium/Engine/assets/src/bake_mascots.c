// The cart's occupants use stadium-glb-6. The flame driver and Whaley are built as StadiumKit
// builds them (stadium/mascots.h) and as StadiumScene puts them together: each of Whaley's ellipsoids is the rounded
// unit sphere scaled by its radii about its centre, his cap and grin are their own meshes, and the parts that move,
// the fins, the tail and each eye's pupil with its glint, are on their own nodes.

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/bake.h"
#include "stadium/mascots.h"

#define GENERATOR "Stadium engine stadium-bake (" SC_GLB_PROFILE_MASCOTS ")"

static bool fail(char *error, size_t size, const char *format, ...) {
    va_list args;
    va_start(args, format);
    vsnprintf(error, size, format, args);
    va_end(args);
    return false;
}

static float linear(double srgb) { return (float)(srgb <= 0.04045 ? srgb / 12.92 : pow((srgb + 0.055) / 1.055, 2.4)); }

// MARK: A file's materials and nodes

typedef struct material {
    char name[48];
    double srgb[3];
    bool unlit;
} material;

typedef struct batch {
    int material;
    uint32_t vertex_count, index_count, vertex_capacity, index_capacity;
    float *positions, *normals;
    uint32_t *indices;
} batch;

typedef struct node {
    const char *name;
    float translation[3];
    bool translated;
    int count;
    batch batches[8];
    sc_json *extras;
} node;

typedef struct file {
    int material_count;
    material materials[16];
    int node_count;
    node nodes[8];
} file;

static int material_of(file *f, const char *name, const double srgb[3], bool unlit) {
    for (int i = 0; i < f->material_count; i++) {
        if (strcmp(f->materials[i].name, name) == 0) {
            return i;
        }
    }
    material *m = &f->materials[f->material_count];
    snprintf(m->name, sizeof m->name, "%s", name);
    memcpy(m->srgb, srgb, sizeof m->srgb);
    m->unlit = unlit;
    return f->material_count++;
}

static batch *batch_of(node *n, int mat) {
    for (int i = 0; i < n->count; i++) {
        if (n->batches[i].material == mat) {
            return &n->batches[i];
        }
    }
    batch *b = &n->batches[n->count++];
    memset(b, 0, sizeof *b);
    b->material = mat;
    return b;
}

static void push(batch *b, sc_v3f p, sc_v3f n) {
    if (b->vertex_count == b->vertex_capacity) {
        b->vertex_capacity = b->vertex_capacity ? b->vertex_capacity * 2 : 256;
        b->positions = realloc(b->positions, sizeof(float) * 3 * b->vertex_capacity);
        b->normals = realloc(b->normals, sizeof(float) * 3 * b->vertex_capacity);
    }
    float *q = b->positions + 3 * b->vertex_count, *r = b->normals + 3 * b->vertex_count;
    q[0] = p.x, q[1] = p.y, q[2] = p.z;
    r[0] = n.x, r[1] = n.y, r[2] = n.z;
    b->vertex_count++;
}

static void push_index(batch *b, uint32_t i) {
    if (b->index_count == b->index_capacity) {
        b->index_capacity = b->index_capacity ? b->index_capacity * 2 : 768;
        b->indices = realloc(b->indices, sizeof(uint32_t) * b->index_capacity);
    }
    b->indices[b->index_count++] = i;
}

/// A mesh's triangles appended to a batch, each point moved by `offset` (a part's place in its node's frame).
static void append_mesh(batch *b, const sc_mascot_mesh *m, sc_v3f offset) {
    uint32_t first = b->vertex_count;
    for (int v = 0; v < m->vertex_count; v++) {
        const float *p = m->positions + 3 * v, *n = m->normals + 3 * v;
        push(b, sc_v3f_make(p[0] - offset.x, p[1] - offset.y, p[2] - offset.z), sc_v3f_make(n[0], n[1], n[2]));
    }
    for (int i = 0; i < m->index_count; i++) {
        push_index(b, first + m->indices[i]);
    }
}

/// An ellipsoid: the rounded unit sphere scaled by its radii about its centre, as RealityKit's entity scale draws it,
/// its normals by the inverse transpose and made unit. `hinge` is its node's translation.
static void append_ellipsoid(batch *b, const sc_mascot_mesh *sphere, const sc_whaley_part *part, sc_v3f hinge) {
    uint32_t first = b->vertex_count;
    sc_v3f at = sc_v3f_make(part->centre.x - hinge.x, part->centre.y - hinge.y, part->centre.z - hinge.z);
    sc_v3f r = part->radii;
    for (int v = 0; v < sphere->vertex_count; v++) {
        const float *p = sphere->positions + 3 * v, *n = sphere->normals + 3 * v;
        sc_v3f q = sc_v3f_make(at.x + r.x * p[0], at.y + r.y * p[1], at.z + r.z * p[2]);
        sc_v3f d = sc_v3f_make(n[0] / r.x, n[1] / r.y, n[2] / r.z);
        float l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
        push(b, q, sc_v3f_make(d.x / l, d.y / l, d.z / l));
    }
    for (int i = 0; i < sphere->index_count; i++) {
        push_index(b, first + sphere->indices[i]);
    }
}

static void node_free(node *n) {
    for (int i = 0; i < n->count; i++) {
        free(n->batches[i].positions);
        free(n->batches[i].normals);
        free(n->batches[i].indices);
    }
    sc_json_free(n->extras);
}

static sc_json *vector_json(sc_v3f v) {
    sc_json *a = sc_json_array();
    sc_json_append(a, sc_json_float(v.x));
    sc_json_append(a, sc_json_float(v.y));
    sc_json_append(a, sc_json_float(v.z));
    return a;
}

static sc_json *node_extras(const char *frame, const char *about) {
    sc_json *e = sc_json_object();
    sc_json_set(e, "frame", sc_json_string(frame));
    sc_json_set(e, "about", sc_json_string(about));
    return e;
}

/// Writes one file: its materials in first use, a mesh per node (a primitive per material, welded, in first use), the
/// first node the root and the others its children.
static bool write_mascot(sc_bake *b, file *f, const char *name, const char *frame, const char *construction, char *error, size_t size) {
    if (b->count >= (int)SC_COUNT(b->assets)) {
        return fail(error, size, "too many assets");
    }
    sc_glb *g = sc_glb_create(GENERATOR);
    int glb_material[16];
    for (int i = 0; i < f->material_count; i++) {
        const material *m = &f->materials[i];
        sc_json *extras = sc_json_object();
        sc_json_set(extras, "paint", sc_json_string(m->name));
        sc_json *rgb = sc_json_array();
        for (int k = 0; k < 3; k++) {
            sc_json_append(rgb, sc_json_double(m->srgb[k]));
        }
        sc_json_set(extras, "srgb", rgb);
        sc_json_set(extras, "colour", sc_json_string("app"));
        sc_json_set(extras, "finish", sc_json_string(m->unlit ? "unlit" : "simple"));
        sc_glb_material gm = {m->name, {linear(m->srgb[0]), linear(m->srgb[1]), linear(m->srgb[2]), 1}, 0, m->unlit ? 1.0f : 0.0f, m->unlit, false, false,
                              extras};
        glb_material[i] = sc_glb_add_material(g, &gm);
    }
    unsigned vertices = 0, triangles = 0;
    int root = -1;
    for (int k = 0; k < f->node_count; k++) {
        node *n = &f->nodes[k];
        sc_glb_primitive prims[8];
        float *wp[8], *wn[8];
        uint32_t *wi[8];
        for (int i = 0; i < n->count; i++) {
            const batch *bt = &n->batches[i];
            wp[i] = malloc(sizeof(float) * 3 * bt->vertex_count);
            wn[i] = malloc(sizeof(float) * 3 * bt->vertex_count);
            wi[i] = malloc(sizeof(uint32_t) * bt->index_count);
            uint32_t welded = sc_glb_weld(bt->positions, bt->normals, bt->vertex_count, bt->indices, bt->index_count, wp[i], wn[i], wi[i]);
            if (welded > SC_GLB_MAX_VERTICES_16) {
                return fail(error, size, "%s: a batch of %u vertices needs splitting", n->name, welded);
            }
            prims[i] = (sc_glb_primitive){.material = glb_material[bt->material], .vertex_count = welded, .positions = wp[i], .normals = wn[i],
                                          .index_count = bt->index_count, .indices = wi[i]};
            vertices += welded;
            triangles += bt->index_count / 3;
        }
        int mesh = sc_glb_add_mesh(g, n->name, prims, n->count);
        for (int i = 0; i < n->count; i++) {
            free(wp[i]), free(wn[i]), free(wi[i]);
        }
        sc_glb_trs trs = {{n->translation[0], n->translation[1], n->translation[2]}, {0, 0, 0, 1}, {1, 1, 1}};
        int id = sc_glb_add_node(g, n->name, mesh, root, n->translated ? &trs : NULL);
        if (root < 0) {
            root = id;
        }
        sc_glb_set_extras(g, id, n->extras);
        n->extras = NULL;
    }
    sc_json *extras = sc_json_object();
    sc_json_set(extras, "profile", sc_json_string(SC_GLB_PROFILE_MASCOTS));
    sc_json_set(extras, "construction", sc_json_string(construction));
    sc_json_set(extras, "asset", sc_json_string(name));
    sc_glb_set_extras(g, -1, extras);
    sc_baked *out = &b->assets[b->count++];
    memset(out, 0, sizeof *out);
    snprintf(out->name, sizeof out->name, "%s", name);
    snprintf(out->file, sizeof out->file, "%s.glb", name);
    snprintf(out->frame, sizeof out->frame, "%s", frame);
    out->data = sc_glb_finish(g, &out->size);
    sc_sha256_hex(out->data, out->size, out->sha256);
    out->vertices = vertices;
    out->triangles = triangles;
    return true;
}

// MARK: The flame driver

static bool bake_flame(sc_bake *b, char *error, size_t size) {
    static const char *const names[SC_FLAME_BANDS] = {"flame.red", "flame.orange", "flame.yellow", "flame.white"};
    file f;
    memset(&f, 0, sizeof f);
    node *n = &f.nodes[f.node_count++];
    n->name = "flame";
    n->extras = node_extras("flame", "The flame driver: an orb 0.3 m in radius, origin at its centre; it rolls about -z, the shell's forward.");
    sc_mascot_mesh parts[SC_FLAME_BANDS];
    sc_flame_parts(parts);
    for (int i = 0; i < SC_FLAME_BANDS; i++) {
        // Unlit, as StadiumScene draws it, so the bright core reads from either side.
        append_mesh(batch_of(n, material_of(&f, names[i], parts[i].paint, true)), &parts[i], sc_v3f_make(0, 0, 0));
        sc_mascot_mesh_free(&parts[i]);
    }
    bool ok = write_mascot(b, &f, "flame", "flame", "StadiumKit's FlameMascot, ported to C (stadium/mascots.h)", error, size);
    for (int i = 0; i < f.node_count; i++) {
        node_free(&f.nodes[i]);
    }
    return ok;
}

// MARK: Whaley

static const char *paint_name(const double paint[3]) {
    static const struct {
        double rgb[3];
        const char *name;
    } paints[] = {{{0.81, 0.81, 0.81}, "whaley.grey"},     {{0.96, 0.96, 0.96}, "whaley.pale"},  {{1, 0.02, 0.03}, "whaley.red"},
                  {{0.02, 0.02, 0.02}, "whaley.black"},    {{0.64, 0.075, 0.10}, "whaley.hatRed"}, {{0.075, 0.13, 0.28}, "whaley.hatBlue"},
                  {{0.91, 0.88, 0.77}, "whaley.linen"}};
    for (size_t i = 0; i < SC_COUNT(paints); i++) {
        if (memcmp(paints[i].rgb, paint, sizeof paints[i].rgb) == 0) {
            return paints[i].name;
        }
    }
    return "whaley.paint";
}

static bool bake_whaley(sc_bake *b, char *error, size_t size) {
    file f;
    memset(&f, 0, sizeof f);
    sc_whaley_part parts[SC_WHALEY_PARTS];
    sc_whaley_parts(parts);
    sc_mascot_mesh sphere, hat[SC_WHALEY_HAT_PARTS], grin;
    sc_whaley_unit_sphere(&sphere);
    sc_whaley_hat_parts(hat);
    sc_whaley_mouth(&grin);
    node *body = &f.nodes[f.node_count++];
    body->name = "whaley";
    body->extras = node_extras("whaley", "Whaley at rest: origin at the body's centre, forward -z, y up. The fins, the tail and each eye's pupil and glint are "
                                         "this node's children, each hinge at its node's translation.");
    node *fins[2], *eyes[2];
    for (int side = 0; side < 2; side++) {
        fins[side] = &f.nodes[f.node_count++];
        fins[side]->name = side == 0 ? "whaley-fin.L" : "whaley-fin.R";
    }
    node *tail = &f.nodes[f.node_count++];
    tail->name = "whaley-tail";
    for (int side = 0; side < 2; side++) {
        eyes[side] = &f.nodes[f.node_count++];
        eyes[side]->name = side == 0 ? "whaley-eyes.L" : "whaley-eyes.R";
    }
    int fin = 0, pupil = 0, glint = 0;
    for (int i = 0; i < SC_WHALEY_PARTS; i++) {
        const sc_whaley_part *q = &parts[i];
        int mat = material_of(&f, paint_name(q->paint), q->paint, false);
        if (strcmp(q->name, "fin") == 0) {
            node *n = fins[fin++];
            sc_v3f root = sc_whaley_fin_root(q);
            n->translation[0] = root.x, n->translation[1] = root.y, n->translation[2] = root.z;
            n->translated = true;
            n->extras = node_extras("whaley-fin", "A fin about its root (this node's translation); it turns about +z by the fin angle, the left fin the other way.");
            sc_json_set(n->extras, "motion", sc_json_string("fin"));
            sc_json_set(n->extras, "side", sc_json_int(q->centre.x < 0 ? -1 : 1));
            sc_json_set(n->extras, "pivot", vector_json(root));
            sc_json_set(n->extras, "axis", vector_json(sc_v3f_make(0, 0, 1)));
            append_ellipsoid(batch_of(n, mat), &sphere, q, root);
        } else if (strcmp(q->name, "tail") == 0) {
            if (!tail->translated) {
                tail->translation[0] = sc_whaley_tail_root.x, tail->translation[1] = sc_whaley_tail_root.y, tail->translation[2] = sc_whaley_tail_root.z;
                tail->translated = true;
                tail->extras = node_extras("whaley-tail", "The tail's two lobes about their root (this node's translation); they turn about +x by the tail angle.");
                sc_json_set(tail->extras, "motion", sc_json_string("tail"));
                sc_json_set(tail->extras, "pivot", vector_json(sc_whaley_tail_root));
                sc_json_set(tail->extras, "axis", vector_json(sc_v3f_make(1, 0, 0)));
            }
            append_ellipsoid(batch_of(tail, mat), &sphere, q, sc_whaley_tail_root);
        } else if (strcmp(q->name, "pupil") == 0 || strcmp(q->name, "eye-glint") == 0) {
            int side = strcmp(q->name, "pupil") == 0 ? pupil++ : glint++;
            node *n = eyes[side];
            if (!n->extras) {
                n->extras = node_extras("whaley-eyes", "An eye's pupil and glint in Whaley's frame; they move together along the eye toward the gaze "
                                                       "(sc_whaley_gaze_offset).");
                sc_json_set(n->extras, "motion", sc_json_string("gaze"));
                sc_json_set(n->extras, "side", sc_json_int(side == 0 ? -1 : 1));
            }
            append_ellipsoid(batch_of(n, mat), &sphere, q, sc_v3f_make(0, 0, 0));
        } else {
            append_ellipsoid(batch_of(body, mat), &sphere, q, sc_v3f_make(0, 0, 0));
        }
    }
    for (int i = 0; i < SC_WHALEY_HAT_PARTS; i++) {
        append_mesh(batch_of(body, material_of(&f, paint_name(hat[i].paint), hat[i].paint, false)), &hat[i], sc_v3f_make(0, 0, 0));
        sc_mascot_mesh_free(&hat[i]);
    }
    append_mesh(batch_of(body, material_of(&f, paint_name(grin.paint), grin.paint, false)), &grin, sc_v3f_make(0, 0, 0));
    sc_mascot_mesh_free(&grin);
    sc_mascot_mesh_free(&sphere);
    bool ok = write_mascot(b, &f, "whaley", "whaley", "StadiumKit's WhaleyMascot, ported to C (stadium/mascots.h)", error, size);
    for (int i = 0; i < f.node_count; i++) {
        node_free(&f.nodes[i]);
    }
    return ok;
}

bool sc_bake_mascots(sc_bake *b, char *error, size_t size) {
    memset(b, 0, sizeof *b);
    if (!bake_flame(b, error, size) || !bake_whaley(b, error, size)) {
        sc_bake_free(b);
        return false;
    }
    sc_json *m = sc_json_object();
    sc_json_set(m, "profile", sc_json_string(SC_GLB_PROFILE_MASCOTS));
    sc_json_set(m, "generator", sc_json_string(GENERATOR));
    sc_json_set(m, "construction", sc_json_string("StadiumKit's FlameMascot and WhaleyMascot, ported to C (stadium/mascots.h)"));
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
    return true;
}
