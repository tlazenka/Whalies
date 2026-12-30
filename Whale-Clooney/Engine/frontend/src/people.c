// The people in the raylib front end (milestone 3b): the spectators and their neighbours in the stands, with their
// chairs and wheelchairs, the seating (Field), the athletes with their kit and club marks, the ball, the collectible in
// the featured fan's hand and the phone in the visitor's, as StadiumKit's PeopleScene, VenueEntities.mirrorSeating and
// StadiumScene draw them; and (milestone 3c) the deliveries' pieces, the condiment marks on the fans they reached and
// the featured fan's thought cloud. The presentation (stadium/cast.h, stadium/field_cast.h, stadium/fans.h) decides
// the cast and poses. Field also seats background pairs and lets neighbours clap in close-ups.
//
// Each person is posed on the CPU from its skinned file: the joints' transforms for its skeleton (sc_person_pose) times
// the file's inverse bind matrices move every vertex, which rides wholly on one joint. A person's mesh (body, mouth,
// support, kit) is built in its figure frame and lit there, as the cart's pieces are (frontend.c), and rebuilt only when
// what decides its look changes: its key, its distance band, or for an athlete his state. The seating is placed once per
// game and lit in the scene.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

#include "raymath.h"
#include "rlgl.h"
#include "stadium/cast.h"
#include "stadium/fans.h"
#include "stadium/field_cast.h"
#include "stadium/places.h"

// MARK: Geometry read from the files

/// One primitive's triangles on the CPU, in its file's frame (node transforms applied), with its paint.
typedef struct fe_prim {
    int vertex_count, index_count;
    float *positions, *normals;
    /// The joint each vertex rides on, for a skinned file; NULL otherwise.
    uint8_t *joints;
    unsigned short *indices;
    float srgb[3];
    /// The paint's index among the person paints (skin, shirt, ...), or -1.
    int paint;
    bool two_sided;
} fe_prim;

typedef struct fe_geometry {
    char name[48];
    int count;
    fe_prim *prims;
} fe_geometry;

#define FE_NODES 12

/// A file's mesh nodes, each a geometry, and the skin's inverse bind matrices for a person file.
typedef struct fe_file {
    bool loaded;
    int node_count;
    fe_geometry nodes[FE_NODES];
    int joint_count;
    float inverse_bind[SC_PERSON_MAX_JOINTS][16];
    /// A person's paints by name (sRGB), for the marks built at run time.
    float paint[SC_PERSON_PAINTS][3];
    /// The root node's extras (the seating's parameters), kept for the loader.
    sc_json *extras;
} fe_file;

static void geometry_free(fe_geometry *g) {
    for (int i = 0; i < g->count; i++) {
        free(g->prims[i].positions), free(g->prims[i].normals), free(g->prims[i].joints), free(g->prims[i].indices);
    }
    free(g->prims);
    memset(g, 0, sizeof *g);
}

static void file_free(fe_file *f) {
    for (int i = 0; i < f->node_count; i++) {
        geometry_free(&f->nodes[i]);
    }
    sc_json_free(f->extras);
    memset(f, 0, sizeof *f);
}

static const fe_geometry *node_named(const fe_file *f, const char *name) {
    for (int i = 0; i < f->node_count; i++) {
        if (strcmp(f->nodes[i].name, name) == 0) {
            return &f->nodes[i];
        }
    }
    return NULL;
}

static bool load_failed(char *error, size_t size, const char *path, const char *why) {
    snprintf(error, size, "%s: %s", path, why);
    return false;
}

/// Reads a file's mesh nodes (and for a person file its skin), with its node transforms applied at rest.
static bool file_load(fe_file *out, const char *dir, const char *name, char *error, size_t size) {
    memset(out, 0, sizeof *out);
    char path[1024], why[256];
    snprintf(path, sizeof path, "%s/%s.glb", dir, name);
    size_t n = 0;
    unsigned char *bytes = fe_read_file(path, &n);
    sc_glb_file g;
    if (!bytes || !sc_glb_read(bytes, n, &g, why, sizeof why)) {
        free(bytes);
        return load_failed(error, size, path, bytes ? why : "cannot read it");
    }
    const sc_json *nodes = sc_json_get(g.json, "nodes"), *meshes = sc_json_get(g.json, "meshes"), *materials = sc_json_get(g.json, "materials");
    bool ok = nodes && meshes && materials && nodes->count <= 64;
    int parent[64];
    for (int i = 0; i < 64; i++) {
        parent[i] = -1;
    }
    for (int i = 0; ok && i < nodes->count; i++) {
        const sc_json *children = sc_json_get(nodes->items[i], "children");
        for (int c = 0; children && c < children->count; c++) {
            int k = (int)children->items[c]->integer;
            if (k >= 0 && k < 64) {
                parent[k] = i;
            }
        }
    }
    const sc_json *root_extras = ok && nodes->count > 0 ? sc_json_get(nodes->items[0], "extras") : NULL;
    if (root_extras) {
        char *text = sc_json_write(root_extras);
        out->extras = sc_json_parse(text, strlen(text), NULL, 0);
        free(text);
    }
    // The person paints by material name.
    for (int m = 0; ok && m < materials->count; m++) {
        const sc_json *nm = sc_json_get(materials->items[m], "name");
        const sc_json *base = sc_json_get(sc_json_get(materials->items[m], "pbrMetallicRoughness"), "baseColorFactor");
        for (int k = 0; nm && base && k < SC_PERSON_PAINTS; k++) {
            if (strcmp(nm->string, sc_person_paint_names[k]) == 0) {
                for (int c = 0; c < 3; c++) {
                    out->paint[k][c] = fe_to_srgb((float)base->items[c]->number);
                }
            }
        }
    }
    // A skinned file's joints, which come first and in sc_person_joint_names' order, and their inverse bind matrices.
    const sc_json *skins = sc_json_get(g.json, "skins");
    if (ok && skins && skins->count > 0) {
        const sc_json *joints = sc_json_get(skins->items[0], "joints"), *ibm = sc_json_get(skins->items[0], "inverseBindMatrices");
        uint32_t count = 0;
        float *matrices = ibm ? sc_glb_matrices(&g, (int)ibm->integer, &count) : NULL;
        ok = joints && matrices && joints->count == (int)count && count <= SC_PERSON_MAX_JOINTS;
        for (uint32_t j = 0; ok && j < count; j++) {
            ok = joints->items[j]->integer == (int64_t)j;
            memcpy(out->inverse_bind[j], matrices + 16 * j, sizeof(float) * 16);
        }
        out->joint_count = ok ? (int)count : 0;
        free(matrices);
    }
    for (int i = 0; ok && i < nodes->count; i++) {
        const sc_json *mesh = sc_json_get(nodes->items[i], "mesh");
        if (!mesh || out->node_count >= FE_NODES) {
            continue;
        }
        sc_frame world = fe_node_frame(nodes->items[i]);
        for (int p = parent[i]; p >= 0; p = parent[p]) {
            sc_frame up = fe_node_frame(nodes->items[p]);
            world = sc_frame_compose(&up, &world);
        }
        // A skinned mesh is bound in the model's frame, whatever its node.
        bool skinned = sc_json_get(nodes->items[i], "skin") != NULL;
        if (skinned) {
            world = sc_frame_at(sc_v3f_make(0, 0, 0));
        }
        fe_geometry *geo = &out->nodes[out->node_count++];
        const sc_json *nm = sc_json_get(nodes->items[i], "name");
        snprintf(geo->name, sizeof geo->name, "%s", nm ? nm->string : "");
        const sc_json *prims = sc_json_get(meshes->items[mesh->integer], "primitives");
        geo->prims = calloc((size_t)prims->count, sizeof(fe_prim));
        for (int k = 0; ok && k < prims->count; k++) {
            const sc_json *prim = prims->items[k], *attributes = sc_json_get(prim, "attributes");
            uint32_t vc = 0, nc = 0, ic = 0, jc = 0;
            float *positions = sc_glb_floats(&g, (int)sc_json_get(attributes, "POSITION")->integer, &vc);
            float *normals = sc_glb_floats(&g, (int)sc_json_get(attributes, "NORMAL")->integer, &nc);
            uint32_t *indices = sc_glb_indices(&g, (int)sc_json_get(prim, "indices")->integer, &ic);
            const sc_json *joint_accessor = sc_json_get(attributes, "JOINTS_0");
            uint8_t *joints4 = joint_accessor ? sc_glb_bytes4(&g, (int)joint_accessor->integer, &jc) : NULL;
            ok = positions && normals && indices && vc == nc && vc <= 65535 && ic % 3 == 0 && (!joint_accessor || (joints4 && jc == vc));
            if (ok) {
                fe_prim *q = &geo->prims[geo->count++];
                q->vertex_count = (int)vc;
                q->index_count = (int)ic;
                q->positions = malloc(sizeof(float) * 3 * vc);
                q->normals = malloc(sizeof(float) * 3 * vc);
                q->indices = malloc(sizeof(unsigned short) * ic);
                sc_frame axes = world;
                axes.origin = sc_v3f_make(0, 0, 0);
                for (uint32_t v = 0; v < vc; v++) {
                    sc_v3f pt = sc_frame_point(&world, sc_v3f_make(positions[3 * v], positions[3 * v + 1], positions[3 * v + 2]));
                    sc_v3f nn = sc_frame_point(&axes, sc_v3f_make(normals[3 * v], normals[3 * v + 1], normals[3 * v + 2]));
                    float l = sqrtf(nn.x * nn.x + nn.y * nn.y + nn.z * nn.z);
                    q->positions[3 * v] = pt.x, q->positions[3 * v + 1] = pt.y, q->positions[3 * v + 2] = pt.z;
                    q->normals[3 * v] = nn.x / l, q->normals[3 * v + 1] = nn.y / l, q->normals[3 * v + 2] = nn.z / l;
                }
                for (uint32_t t = 0; t < ic; t++) {
                    q->indices[t] = (unsigned short)indices[t];
                }
                if (joints4) {
                    q->joints = malloc(vc);
                    for (uint32_t v = 0; v < vc; v++) {
                        q->joints[v] = joints4[4 * v];
                    }
                }
                const sc_json *material = materials->items[sc_json_get(prim, "material")->integer];
                const sc_json *base = sc_json_get(sc_json_get(material, "pbrMetallicRoughness"), "baseColorFactor");
                for (int c = 0; c < 3; c++) {
                    q->srgb[c] = fe_to_srgb(base ? (float)base->items[c]->number : 1);
                }
                const sc_json *two = sc_json_get(material, "doubleSided"), *mname = sc_json_get(material, "name");
                q->two_sided = two && two->boolean;
                q->paint = -1;
                for (int pi = 0; mname && pi < SC_PERSON_PAINTS; pi++) {
                    q->paint = strcmp(mname->string, sc_person_paint_names[pi]) == 0 ? pi : q->paint;
                }
            }
            free(positions), free(normals), free(indices), free(joints4);
        }
    }
    sc_glb_file_free(&g);
    free(bytes);
    out->loaded = ok;
    if (!ok) {
        file_free(out);
        return load_failed(error, size, path, "not art this front end reads");
    }
    return true;
}

// MARK: Building a person's mesh

/// A mesh being built: positions, normals and sRGB paints per vertex, 16-bit indices.
typedef struct fe_builder {
    int vertex_count, vertex_capacity, index_count, index_capacity;
    float *positions, *normals, *srgb;
    unsigned char *two_sided;
    unsigned short *indices;
    bool overflow;
} fe_builder;

static void builder_reset(fe_builder *b) {
    b->vertex_count = b->index_count = 0;
    b->overflow = false;
}

static void builder_free(fe_builder *b) {
    free(b->positions), free(b->normals), free(b->srgb), free(b->two_sided), free(b->indices);
    memset(b, 0, sizeof *b);
}

static bool builder_reserve(fe_builder *b, int vertices, int indices) {
    if (b->vertex_count + vertices > 65535) {
        b->overflow = true;
        return false;
    }
    if (b->vertex_count + vertices > b->vertex_capacity) {
        int cap = b->vertex_capacity ? b->vertex_capacity : 4096;
        while (cap < b->vertex_count + vertices) {
            cap *= 2;
        }
        b->positions = realloc(b->positions, sizeof(float) * 3 * (size_t)cap);
        b->normals = realloc(b->normals, sizeof(float) * 3 * (size_t)cap);
        b->srgb = realloc(b->srgb, sizeof(float) * 3 * (size_t)cap);
        b->two_sided = realloc(b->two_sided, (size_t)cap);
        b->vertex_capacity = cap;
    }
    if (b->index_count + indices > b->index_capacity) {
        int cap = b->index_capacity ? b->index_capacity : 8192;
        while (cap < b->index_count + indices) {
            cap *= 2;
        }
        b->indices = realloc(b->indices, sizeof(unsigned short) * (size_t)cap);
        b->index_capacity = cap;
    }
    return true;
}

/// A 3 x 4 transform for points (columns x, y, z, then the translation) and the 3 x 3 for normals.
typedef struct fe_xform {
    float m[12], n[9];
} fe_xform;

static fe_xform xform_frame(const sc_frame *f) {
    fe_xform x = {{f->x.x, f->x.y, f->x.z, f->y.x, f->y.y, f->y.z, f->z.x, f->z.y, f->z.z, f->origin.x, f->origin.y, f->origin.z}, {0}};
    // Normals by the inverse transpose, here the cofactor matrix by columns (the length is restored after).
    const float *a = x.m;
    float c[9] = {a[4] * a[8] - a[5] * a[7], a[5] * a[6] - a[3] * a[8], a[3] * a[7] - a[4] * a[6], a[7] * a[2] - a[8] * a[1], a[8] * a[0] - a[6] * a[2],
                  a[6] * a[1] - a[7] * a[0], a[1] * a[5] - a[2] * a[4], a[2] * a[3] - a[0] * a[5], a[0] * a[4] - a[1] * a[3]};
    memcpy(x.n, c, sizeof c);
    return x;
}

static fe_xform xform_identity(void) {
    sc_frame f = sc_frame_at(sc_v3f_make(0, 0, 0));
    return xform_frame(&f);
}

/// glTF's TRS as a transform: translation, rotation (x, y, z, w), scale.
static fe_xform xform_trs(const sc_glb_trs *t) {
    float x = t->rotation[0], y = t->rotation[1], z = t->rotation[2], w = t->rotation[3];
    sc_frame f;
    f.x = sc_v3f_make((1 - 2 * (y * y + z * z)) * t->scale[0], (2 * (x * y + z * w)) * t->scale[0], (2 * (x * z - y * w)) * t->scale[0]);
    f.y = sc_v3f_make((2 * (x * y - z * w)) * t->scale[1], (1 - 2 * (x * x + z * z)) * t->scale[1], (2 * (y * z + x * w)) * t->scale[1]);
    f.z = sc_v3f_make((2 * (x * z + y * w)) * t->scale[2], (2 * (y * z - x * w)) * t->scale[2], (1 - 2 * (x * x + y * y)) * t->scale[2]);
    f.origin = sc_v3f_make(t->translation[0], t->translation[1], t->translation[2]);
    return xform_frame(&f);
}

/// A joint's pose times its inverse bind matrix, as a transform.
static fe_xform xform_joint(const sc_joint_pose *p, const float ibm[16]) {
    sc_glb_trs t;
    memcpy(t.translation, p->translation, sizeof t.translation);
    memcpy(t.rotation, p->rotation, sizeof t.rotation);
    memcpy(t.scale, p->scale, sizeof t.scale);
    fe_xform j = xform_trs(&t);
    // (J * IBM) for a 3 x 4 J and a column-major 4 x 4 IBM whose last row is (0, 0, 0, 1).
    float m[12];
    for (int col = 0; col < 4; col++) {
        for (int row = 0; row < 3; row++) {
            float v = col == 3 ? j.m[9 + row] : 0;
            for (int k = 0; k < 3; k++) {
                v += j.m[3 * k + row] * ibm[4 * col + k];
            }
            m[3 * col + row] = v;
        }
    }
    sc_frame f = {sc_v3f_make(m[9], m[10], m[11]), sc_v3f_make(m[0], m[1], m[2]), sc_v3f_make(m[3], m[4], m[5]), sc_v3f_make(m[6], m[7], m[8])};
    return xform_frame(&f);
}

static void apply(const fe_xform *x, const float p[3], const float n[3], float out_p[3], float out_n[3]) {
    for (int r = 0; r < 3; r++) {
        out_p[r] = x->m[r] * p[0] + x->m[3 + r] * p[1] + x->m[6 + r] * p[2] + x->m[9 + r];
    }
    // The cofactor matrix is the inverse transpose times the determinant; its columns are y x z, z x x and x x y.
    float q[3];
    for (int r = 0; r < 3; r++) {
        q[r] = x->n[r] * n[0] + x->n[3 + r] * n[1] + x->n[6 + r] * n[2];
    }
    float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
    l = l > 0 ? l : 1;
    out_n[0] = q[0] / l, out_n[1] = q[1] / l, out_n[2] = q[2] / l;
}

/// Appends a primitive moved by one transform, or for a skinned one by its vertices' joints.
static void append(fe_builder *b, const fe_prim *p, const fe_xform *x, const fe_xform *joints, int joint_count) {
    if (!builder_reserve(b, p->vertex_count, p->index_count)) {
        return;
    }
    int base = b->vertex_count;
    for (int v = 0; v < p->vertex_count; v++) {
        const fe_xform *by = x;
        if (p->joints && joints) {
            int j = p->joints[v];
            by = j < joint_count ? &joints[j] : x;
        }
        int at = base + v;
        apply(by, p->positions + 3 * v, p->normals + 3 * v, b->positions + 3 * at, b->normals + 3 * at);
        memcpy(b->srgb + 3 * at, p->srgb, sizeof p->srgb);
        b->two_sided[at] = p->two_sided;
    }
    for (int i = 0; i < p->index_count; i++) {
        b->indices[b->index_count + i] = (unsigned short)(base + p->indices[i]);
    }
    b->vertex_count += p->vertex_count;
    b->index_count += p->index_count;
}

static void append_geometry(fe_builder *b, const fe_geometry *g, const fe_xform *x, const fe_xform *joints, int joint_count) {
    for (int i = 0; g && i < g->count; i++) {
        append(b, &g->prims[i], x, joints, joint_count);
    }
}

/// The built mesh, lit for a light given in its own frame, as a raylib mesh (static: it is rebuilt, not updated).
static Mesh builder_mesh(const fe_builder *b, sc_v3f l, bool sky_fill) {
    Mesh m = {0};
    m.vertexCount = b->vertex_count;
    m.triangleCount = b->index_count / 3;
    m.vertices = MemAlloc(sizeof(float) * 3 * (unsigned int)b->vertex_count);
    m.normals = MemAlloc(sizeof(float) * 3 * (unsigned int)b->vertex_count);
    m.colors = MemAlloc(4 * (unsigned int)b->vertex_count);
    m.indices = MemAlloc(sizeof(unsigned short) * (unsigned int)b->index_count);
    memcpy(m.vertices, b->positions, sizeof(float) * 3 * (size_t)b->vertex_count);
    memcpy(m.normals, b->normals, sizeof(float) * 3 * (size_t)b->vertex_count);
    memcpy(m.indices, b->indices, sizeof(unsigned short) * (size_t)b->index_count);
    for (int v = 0; v < b->vertex_count; v++) {
        const float *n = b->normals + 3 * v;
        float d = n[0] * l.x + n[1] * l.y + n[2] * l.z;
        float lit = fe_diffuse(d, b->two_sided[v], sky_fill);
        for (int c = 0; c < 3; c++) {
            float value = b->srgb[3 * v + c] * lit * 255 + 0.5f;
            m.colors[4 * v + c] = (unsigned char)(value > 255 ? 255 : value);
        }
        m.colors[4 * v + 3] = 255;
    }
    UploadMesh(&m, false);
    return m;
}

/// A two-sided fan. A curved decal supplies its centre on the fabric, a flat polygon uses its mean.
static void append_polygon(fe_builder *b, const sc_v3f *points, int count, sc_v3f normal, const float srgb[3], const sc_v3f *hub) {
    if (count < 3 || !builder_reserve(b, 2 * (count + 1), 6 * count)) {
        return;
    }
    float l = sqrtf(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
    sc_v3f n = l > 1e-6f ? sc_v3f_make(normal.x / l, normal.y / l, normal.z / l) : sc_v3f_make(0, 1, 0);
    sc_v3f centre = hub ? *hub : sc_v3f_make(0, 0, 0);
    if (!hub) {
        for (int k = 0; k < count; k++) {
            centre = sc_v3f_make(centre.x + points[k].x, centre.y + points[k].y, centre.z + points[k].z);
        }
        centre = sc_v3f_make(centre.x / (float)count, centre.y / (float)count, centre.z / (float)count);
    }
    int first = b->vertex_count;
    for (int side = 0; side < 2; side++) {
        float s = side ? -1.0f : 1.0f;
        for (int k = -1; k < count; k++) {
            sc_v3f q = k < 0 ? centre : points[k];
            int at = b->vertex_count++;
            b->positions[3 * at] = q.x, b->positions[3 * at + 1] = q.y, b->positions[3 * at + 2] = q.z;
            b->normals[3 * at] = s * n.x, b->normals[3 * at + 1] = s * n.y, b->normals[3 * at + 2] = s * n.z;
            memcpy(b->srgb + 3 * at, srgb, sizeof(float) * 3);
            b->two_sided[at] = 0;
        }
    }
    int back = first + count + 1;
    for (int k = 0; k < count; k++) {
        int a = k + 1, c = (k + 1) % count + 1;
        sc_v3f ab = sc_v3f_make(points[a - 1].x - centre.x, points[a - 1].y - centre.y, points[a - 1].z - centre.z);
        sc_v3f cb = sc_v3f_make(points[c - 1].x - centre.x, points[c - 1].y - centre.y, points[c - 1].z - centre.z);
        sc_v3f x = sc_v3f_make(ab.y * cb.z - ab.z * cb.y, ab.z * cb.x - ab.x * cb.z, ab.x * cb.y - ab.y * cb.x);
        float area = x.x * n.x + x.y * n.y + x.z * n.z;
        if (!(fabsf(area) > 1e-12f)) {
            continue;
        }
        int tri[6] = {first, first + a, first + c, back, back + c, back + a};
        if (!(area > 0)) {
            int swapped[6] = {first, first + c, first + a, back, back + a, back + c};
            memcpy(tri, swapped, sizeof tri);
        }
        for (int t = 0; t < 6; t++) {
            b->indices[b->index_count++] = (unsigned short)tri[t];
        }
    }
}

/// The built mesh in its paints alone (UnlitMaterial), so it reads the same from every side.
static Mesh builder_mesh_unlit(const fe_builder *b) {
    Mesh m = {0};
    m.vertexCount = b->vertex_count;
    m.triangleCount = b->index_count / 3;
    m.vertices = MemAlloc(sizeof(float) * 3 * (unsigned int)b->vertex_count);
    m.normals = MemAlloc(sizeof(float) * 3 * (unsigned int)b->vertex_count);
    m.colors = MemAlloc(4 * (unsigned int)b->vertex_count);
    m.indices = MemAlloc(sizeof(unsigned short) * (unsigned int)b->index_count);
    memcpy(m.vertices, b->positions, sizeof(float) * 3 * (size_t)b->vertex_count);
    memcpy(m.normals, b->normals, sizeof(float) * 3 * (size_t)b->vertex_count);
    memcpy(m.indices, b->indices, sizeof(unsigned short) * (size_t)b->index_count);
    for (int v = 0; v < b->vertex_count; v++) {
        for (int c = 0; c < 3; c++) {
            float value = b->srgb[3 * v + c] * 255 + 0.5f;
            m.colors[4 * v + c] = (unsigned char)(value > 255 ? 255 : value);
        }
        m.colors[4 * v + 3] = 255;
    }
    UploadMesh(&m, false);
    return m;
}

// MARK: The people

/// One person drawn: the mesh built for what it shows, in its figure frame.
typedef struct fe_instance {
    bool built, near, visible;
    sc_frame frame;
    sc_detail_switch detail;
    Mesh mesh;
    /// What the mesh was built for.
    sc_person_key key;
    sc_athlete_state state;
    /// An athlete's club marks, shown from the fine band.
    bool marks_built;
    sc_detail_switch marks_detail;
    Mesh marks;
    /// A spectator's condiment marks, rebuilt when the key or the marks change (PeopleScene.mirrorMarks).
    bool residue_built;
    int residue_count;
    sc_person_key residue_key;
    Mesh residue;
} fe_instance;

typedef struct fe_neighbour {
    sc_companion companion;
    fe_instance body;
    float contact; // The existing pan height for a background seat, zero for a fitted chair.
    int applause;
} fe_neighbour;

static void instance_release(fe_instance *in) {
    if (in->built) {
        UnloadMesh(in->mesh);
    }
    if (in->marks_built) {
        UnloadMesh(in->marks);
    }
    if (in->residue_built) {
        UnloadMesh(in->residue);
    }
    in->built = in->marks_built = in->residue_built = false;
    in->residue_count = 0;
}

struct fe_people {
    sc_cast_package cast;
    bool constructed;
    /// Each role's variants' files.
    fe_file figures[SC_CAST_ROLES][SC_CAST_VARIANTS];
    fe_file wheelchair[SC_WHEELCHAIR_PARTS], chair[SC_CHAIR_PARTS], seat[SC_SEAT_PARTS], glove, bat;
    fe_art ball, phone, collectible_body, collectible_body_lit, collectible_head, collectible_head_lit, collectible_face;
    /// The delivered items (prop-hot-dog, -bun, -mustard), in sc_item order.
    fe_art items[3];
    fc_params *seating;
    const fe_daylight *day;
    /// The game the people are cast for (sc_session.serial; 0 before the first) and whether they are.
    uint64_t game;
    bool cast_made, meshes_ready;
    sc_people people;
    sc_field_cast field;
    int spectator_count, neighbour_count;
    fe_instance *spectators, athletes[SC_FIELD_ATHLETES];
    sc_v3f athlete_heads[SC_FIELD_ATHLETES];
    fe_neighbour *neighbours;
    /// The seating, placed for the game's occupied seats and lit in the scene, in meshes of at most 65,535 vertices.
    int seating_count, seating_capacity;
    Mesh *seating_meshes;
    /// The ball, the collectible and the phone this tick.
    sc_v3f ball_at;
    bool collectible_shown, phone_shown;
    sc_collectible_shown collectible;
    sc_frame phone_frame;
    /// The deliveries' visible pieces this tick.
    int piece_count;
    sc_piece_placement pieces[SC_PEOPLE_PIECES];
    /// The featured fan's thought cloud: its mesh for the reel's key, and where it stands turned to the camera.
    bool cloud_built, cloud_shown;
    sc_thought_key cloud_key;
    Mesh cloud;
    sc_frame cloud_frame;
    fe_builder builder;
};

static const char *const signal_names[6] = {"pensive", "happy", "alarmed", "whistling", "tongueOut", "exasperated"};

fe_people *fe_people_load(const char *package_dir, bool constructed, const fe_daylight *day, char *error, size_t size) {
    fe_people *p = calloc(1, sizeof *p);
    p->day = day;
    p->constructed = constructed;
    bool ok = sc_cast_package_read(package_dir, &p->cast, error, size);
    for (int r = 0; ok && r < SC_CAST_ROLES; r++) {
        for (int v = 0; ok && v < p->cast.count[r]; v++) {
            char name[96];
            snprintf(name, sizeof name, "person-%s", p->cast.people[r][v].variant);
            ok = file_load(&p->figures[r][v], package_dir, name, error, size);
        }
    }
    for (int k = 0; ok && k < SC_WHEELCHAIR_PARTS; k++) {
        ok = file_load(&p->wheelchair[k], package_dir, sc_wheelchair_part_names[k], error, size);
    }
    if (ok && constructed) {
        for (int k = 0; ok && k < SC_SEAT_PARTS; k++) {
            ok = file_load(&p->seat[k], package_dir, sc_seat_part_names[k], error, size);
        }
        const sc_json *kept = ok && p->seat[SC_SEAT_CHAIR].extras ? sc_json_get(p->seat[SC_SEAT_CHAIR].extras, "seating") : NULL;
        p->seating = kept ? sc_seating_parameters(kept) : NULL;
        if (ok && !p->seating) {
            ok = load_failed(error, size, package_dir, "seat-chair.glb carries no seating parameters");
        }
    } else {
        for (int k = 0; ok && k < SC_CHAIR_PARTS; k++) {
            ok = file_load(&p->chair[k], package_dir, sc_chair_part_names[k], error, size);
        }
    }
    ok = ok && file_load(&p->glove, package_dir, "prop-glove", error, size) && file_load(&p->bat, package_dir, "prop-bat", error, size);
    ok = ok && fe_art_load(&p->ball, package_dir, "prop-ball", true, NULL, error, size) && fe_art_load(&p->phone, package_dir, "prop-phone", true, NULL, error, size) &&
         fe_art_load(&p->collectible_body, package_dir, "prop-collectible-body", true, NULL, error, size) &&
         fe_art_load(&p->collectible_head, package_dir, "prop-collectible-head", true, NULL, error, size) &&
         fe_art_load(&p->collectible_face, package_dir, "prop-collectible-face", true, NULL, error, size);
    static const char *const items[3] = {"prop-hot-dog", "prop-bun", "prop-mustard"};
    for (int k = 0; ok && k < 3; k++) {
        ok = fe_art_load(&p->items[k], package_dir, items[k], true, NULL, error, size);
    }
    // The cue: Field lights the pedestal's rim, Shapes the head.
    ok = ok && (constructed ? fe_art_load(&p->collectible_body_lit, package_dir, "prop-collectible-body-lit", true, NULL, error, size)
                            : fe_art_load(&p->collectible_head_lit, package_dir, "prop-collectible-head-lit", true, NULL, error, size));
    if (!ok) {
        fe_people_unload(p);
        return NULL;
    }
    return p;
}

static void release_cast(fe_people *p) {
    for (int i = 0; i < p->spectator_count; i++) {
        instance_release(&p->spectators[i]);
    }
    for (int i = 0; i < p->neighbour_count; i++) {
        instance_release(&p->neighbours[i].body);
    }
    for (int i = 0; i < SC_FIELD_ATHLETES; i++) {
        instance_release(&p->athletes[i]);
    }
    for (int i = 0; i < p->seating_count; i++) {
        UnloadMesh(p->seating_meshes[i]);
    }
    free(p->seating_meshes);
    p->seating_meshes = NULL;
    p->seating_capacity = 0;
    free(p->spectators), free(p->neighbours);
    p->spectators = NULL;
    p->neighbours = NULL;
    p->spectator_count = p->neighbour_count = p->seating_count = 0;
    if (p->cast_made) {
        sc_people_free(&p->people);
    }
    p->cast_made = p->meshes_ready = false;
    if (p->cloud_built) {
        UnloadMesh(p->cloud);
    }
    p->cloud_built = p->cloud_shown = false;
    p->piece_count = 0;
}

void fe_people_unload(fe_people *p) {
    if (!p) {
        return;
    }
    release_cast(p);
    for (int r = 0; r < SC_CAST_ROLES; r++) {
        for (int v = 0; v < SC_CAST_VARIANTS; v++) {
            file_free(&p->figures[r][v]);
        }
    }
    for (int k = 0; k < SC_WHEELCHAIR_PARTS; k++) {
        file_free(&p->wheelchair[k]);
    }
    for (int k = 0; k < SC_CHAIR_PARTS; k++) {
        file_free(&p->chair[k]);
    }
    for (int k = 0; k < SC_SEAT_PARTS; k++) {
        file_free(&p->seat[k]);
    }
    file_free(&p->glove), file_free(&p->bat);
    fe_art *arts[] = {&p->ball,        &p->phone,          &p->collectible_body, &p->collectible_body_lit, &p->collectible_head,
                      &p->collectible_head_lit, &p->collectible_face, &p->items[0], &p->items[1], &p->items[2]};
    for (size_t i = 0; i < sizeof arts / sizeof arts[0]; i++) {
        fe_art_unload(arts[i]);
    }
    if (p->seating) {
        fc_params_destroy(p->seating);
    }
    builder_free(&p->builder);
    free(p);
}

/// Closes the seating mesh being built and starts the next.
static void add_seating_mesh(fe_people *p, sc_v3f sun) {
    if (p->seating_count == p->seating_capacity) {
        p->seating_capacity = p->seating_capacity ? 2 * p->seating_capacity : 4;
        p->seating_meshes = realloc(p->seating_meshes, sizeof(Mesh) * (size_t)p->seating_capacity);
    }
    Mesh chairs = builder_mesh(&p->builder, sun, false);
    fe_shade_mesh(p->day, &chairs);
    p->seating_meshes[p->seating_count++] = chairs;
    builder_reset(&p->builder);
}

/// Shade the baked enamel and metal in the part's own frame, before the row turns into the sun.
/// The chair GLB faces +z. The booster and step are one metre tall until fitted to the occupant.
static void seat_finish(int part, const float q[3], const float normal[3], float rgb[3]) {
    float y = q[1], shade, reflection;
    if (part == SC_SEAT_CHAIR) {
        float side = Clamp(fabsf(q[0]) / 0.275f, 0, 1);
        if (y > SC_SEAT_STANDARD + 0.05f) {
            // The opening leaves the bottom of the shell in shade. Its crest catches the sky.
            float rise = Clamp((y - 0.61f) / 0.40f, 0, 1);
            shade = 0.84f + 0.50f * rise - 0.18f * side * side;
            reflection = normal[1] > 0.8f ? 0.40f : 0.12f * rise * rise;
        } else {
            // Carry a narrow highlight over the roll and down into the darker underside.
            float nose = y > 0.46f ? Clamp((q[2] + 0.17f) / 0.42f, 0, 1) : 0;
            shade = 0.72f + 0.46f * nose - 0.12f * side * side;
            reflection = 0.20f * nose * nose;
        }
    } else if (part == SC_SEAT_BRACKET) {
        shade = 0.51f + 0.70f * Clamp(y, 0, 1);
        reflection = normal[1] > 0.8f ? 0.31f : 0;
    } else if (part == SC_SEAT_STEP || part == SC_SEAT_BOOSTER) {
        shade = 0.60f + 0.42f * Clamp(y, 0, 1);
        reflection = normal[1] > 0.8f ? 0.16f : 0;
    } else {
        return; // Keep the mark at the aisle in its own colours.
    }
    const float sky[3] = {0.68f, 0.94f, 1};
    for (int c = 0; c < 3; c++) {
        rgb[c] = rgb[c] * shade * (1 - reflection) + sky[c] * reflection;
    }
}

enum { TOWEL_STRIPS = 7 };

/// Team towels over a few empty chair backs. Trace the rolled crest from behind the seat,
/// then let the striped hem hang just above the opening in the back. The chair faces +Z.
static void seat_towel(fe_builder *b, const fe_xform *x, bool gold) {
    static const float profile[TOWEL_STRIPS + 1][2] = {
        {0.82f, -0.36f}, {1.028f, -0.344f}, {1.028f, -0.276f}, {0.96f, -0.244f},
        {0.77f, -0.205f}, {0.73f, -0.196f}, {0.70f, -0.19f}, {0.66f, -0.18f},
    };
    static const float fabric[][3] = {{0.08f, 0.67f, 0.76f}, {1, 0.72f, 0.18f}, {1, 0.96f, 0.84f}};
    unsigned short indices[] = {0, 1, 2, 0, 2, 3};
    for (int i = 0; i < TOWEL_STRIPS; i++) {
        const float *a = profile[i], *z = profile[i + 1];
        float vertices[] = {-0.145f, a[0], a[1], 0.145f, a[0], a[1], 0.145f, z[0], z[1], -0.145f, z[0], z[1]};
        float normals[12];
        for (int k = 0; k < 4; k++) {
            normals[k * 3] = 0;
            normals[k * 3 + 1] = z[1] - a[1];
            normals[k * 3 + 2] = a[0] - z[0];
        }
        fe_prim strip = {.positions = vertices, .normals = normals, .indices = indices, .vertex_count = 4, .index_count = 6, .two_sided = true};
        memcpy(strip.srgb, fabric[i == 4 ? 2 : i == 6 ? !gold : gold], sizeof strip.srgb);
        append(b, &strip, x, NULL, 0);
    }
}

/// The chairs in sc_seating_place follow fc_seating_chairs in row order. Brackets, steps,
/// and the other pieces in between share their lighting and buffers.
static void build_seating(fe_people *p, sc_v3f sun, const fc_seat *occupied, int seats, const fc_chair *chairs, int count) {
    int n = sc_seating_place(p->seating, occupied, seats, NULL, 0);
    sc_placement *placed = malloc(sizeof(sc_placement) * (size_t)(n > 0 ? n : 1));
    sc_seating_place(p->seating, occupied, seats, placed, n);
    fe_builder *b = &p->builder;
    builder_reset(b);
    int chair = -1;
    for (int i = 0; i < n; i++) {
        const fe_file *part = &p->seat[placed[i].part];
        bool towel = false;
        if (placed[i].part == SC_SEAT_CHAIR) {
            chair++;
            towel = chair < count && !chairs[chair].occupied && sc_variation_pick(4, p->people.seed, "field.stands", chair, "towel") == 0;
        }
        int need = towel ? 4 * TOWEL_STRIPS : 0;
        for (int k = 0; k < part->node_count; k++) {
            for (int q = 0; q < part->nodes[k].count; q++) {
                need += part->nodes[k].prims[q].vertex_count;
            }
        }
        if (b->vertex_count > 0 && b->vertex_count + need > 65535) {
            add_seating_mesh(p, sun);
        }
        fe_xform x = xform_trs(&placed[i].trs);
        if (towel) {
            seat_towel(b, &x, sc_variation_pick(2, p->people.seed, "field.stands", chair, "gold") != 0);
        }
        for (int k = 0; k < part->node_count; k++) {
            const fe_geometry *g = &part->nodes[k];
            for (int q = 0; q < g->count; q++) {
                const fe_prim *prim = &g->prims[q];
                int first = b->vertex_count;
                append(b, prim, &x, NULL, 0);
                for (int v = first; v < b->vertex_count; v++) {
                    int at = 3 * (v - first);
                    seat_finish(placed[i].part, prim->positions + at, prim->normals + at, b->srgb + 3 * v);
                }
            }
        }
    }
    if (b->vertex_count > 0) {
        add_seating_mesh(p, sun);
    }
    free(placed);
}

static void add_neighbour(fe_people *p, const sc_companion *c, float contact) {
    fe_neighbour *n = &p->neighbours[p->neighbour_count++];
    n->companion = *c;
    n->body.detail = sc_detail_switch_make(SC_DETAIL_FINE);
    n->body.frame = sc_companion_frame(&p->people, c);
    n->body.visible = true;
    n->contact = contact;
    if (contact > 0) {
        // A background fan sits on an existing pan. There is no target to align their head with.
        n->body.frame.origin = sc_scene(sc_figure_seat(&c->seat));
        n->body.frame.origin.y += contact;
    }
}

static void build_stands(fe_people *p, sc_v3f sun) {
    const sc_people *people = &p->people;
    int families = sc_venue_companion_count(&people->venue);
    int room = (p->cast.companions - families) / 2;
    int *starts = NULL, pairs = 0;
    fc_chair *chairs = NULL;
    if (p->constructed && p->seating) {
        int seats = sc_people_occupied_seats(people, NULL, 0);
        fc_seat *occupied = malloc(sizeof(fc_seat) * (size_t)(seats > 0 ? seats : 1));
        sc_people_occupied_seats(people, occupied, seats);
        int count = fc_seating_chairs(p->seating, occupied, seats, NULL, 0);
        chairs = malloc(sizeof *chairs * (size_t)count);
        if (!chairs || fc_seating_chairs(p->seating, occupied, seats, chairs, count) != count) {
            count = 0;
        }
        // Only adult builds fit the ordinary pans without a booster or footrest.
        if (room > count / 4) {
            room = count / 4;
        }
        if (room > 0 && p->cast.count[SC_ROLE_ADULT] && p->cast.count[SC_ROLE_OLDER_ADULT]) {
            starts = malloc(sizeof *starts * (size_t)room);
            if (starts) {
                pairs = fe_stand_pairs(chairs, count, people->seed, starts, room);
                for (int i = 0; i < pairs; i++) {
                    chairs[starts[i]].occupied = chairs[starts[i] + 1].occupied = 1;
                }
            }
        }
        build_seating(p, sun, occupied, seats, chairs, count);
        free(occupied);
    }
    p->neighbours = calloc((size_t)(families + 2 * pairs), sizeof *p->neighbours);
    if (!p->neighbours) {
        free(starts);
        free(chairs);
        return;
    }
    for (int g = 0; g < people->venue.group_count; g++) {
        const sc_seating_group *group = &people->venue.groups[g];
        for (int c = 0; c < group->companion_count; c++) {
            add_neighbour(p, &group->companions[c], 0);
        }
    }
    float direction = sc_venue_rightward(&people->stands);
    for (int i = 0; i < pairs; i++) {
        int first = starts[i];
        for (int side = 0; side < 2; side++) {
            const fc_chair *chair = &chairs[first + side];
            int role = sc_variation_pick(3, people->seed, "field.stands", first + side, "age") ? SC_ROLE_ADULT : SC_ROLE_OLDER_ADULT;
            sc_companion c = {.group = people->figure_count + i, .position = side, .role = role};
            c.variant = sc_cast_variant(&p->cast, role, people->seed, first + side, "stands");
            const sc_companion *other = side ? &p->neighbours[p->neighbour_count - 1].companion : NULL;
            if (other && other->role == role && other->variant == c.variant) {
                c.variant = (c.variant + 1) % p->cast.count[role];
            }
            c.seat = sc_venue_seat(&people->stands, chair->row, chair->arc);
            c.yaw = (side ? 1 : -1) * direction * SC_VENUE_TURN_BASE;
            add_neighbour(p, &c, chair->contact);
        }
    }
    free(starts);
    free(chairs);
}

/// The sprite roster and the board both need the cast, even when no skinned meshes are drawn.
static void recast(fe_people *p, const sc_session *s) {
    release_cast(p);
    sc_people_make(&p->people, &p->cast, &s->parameters, s->game.figures, s->game.figure_count);
    p->cast_made = true;
    sc_field_cast_make(&p->field, &p->cast, s->parameters.seed, &s->parameters);
}

static void seat_cast(fe_people *p, const sc_session *s, sc_v3f sun) {
    p->spectator_count = s->game.figure_count;
    p->spectators = calloc((size_t)(p->spectator_count > 0 ? p->spectator_count : 1), sizeof(fe_instance));
    for (int i = 0; i < p->spectator_count; i++) {
        p->spectators[i].detail = sc_detail_switch_make(SC_DETAIL_FINE);
        p->spectators[i].visible = sc_spectator_frame(&p->people, i, &p->spectators[i].frame);
    }
    for (int i = 0; i < SC_FIELD_ATHLETES; i++) {
        memset(&p->athletes[i], 0, sizeof p->athletes[i]);
        p->athletes[i].marks_detail = sc_detail_switch_make(SC_DETAIL_FINE);
    }
    build_stands(p, sun);
    p->meshes_ready = true;
}

static const fe_file *figure_file(const fe_people *p, const sc_person *person) {
    int role = sc_cast_role_named(person->role);
    for (int v = 0; role >= 0 && v < p->cast.count[role]; v++) {
        if (strcmp(p->cast.people[role][v].variant, person->variant) == 0) {
            return &p->figures[role][v];
        }
    }
    return NULL;
}

/// A posed person, near or distant, with the mouth for its signal, into the builder.
static bool append_person(fe_people *p, const sc_depiction *d, bool near) {
    const fe_file *file = figure_file(p, d->person);
    sc_joint_pose poses[SC_PERSON_MAX_JOINTS];
    if (!file || !sc_person_pose(d->person, &d->skeleton, d->state.gaze[0], d->state.gaze[1], poses)) {
        return false;
    }
    fe_xform joints[SC_PERSON_MAX_JOINTS];
    int count = sc_person_joint_count(d->person);
    count = count < file->joint_count ? count : file->joint_count;
    for (int j = 0; j < count; j++) {
        joints[j] = xform_joint(&poses[j], file->inverse_bind[j]);
    }
    fe_xform none = xform_identity();
    const fe_geometry *body = near ? node_named(file, "body") : node_named(file, "body-distant");
    if (!body) {
        body = node_named(file, "body");
    }
    char mouth[32];
    snprintf(mouth, sizeof mouth, "mouth.%s", signal_names[d->state.signal >= 0 && d->state.signal < 6 ? d->state.signal : 0]);
    append_geometry(&p->builder, body, &none, joints, count);
    append_geometry(&p->builder, node_named(file, mouth), &none, joints, count);
    return true;
}

/// A seated person's support, in the figure frame: the wheelchair, or (where the venue has no seating) the chair.
static void append_support(fe_people *p, const sc_depiction *d, bool near) {
    sc_placement placed[16];
    if (d->wheelchair) {
        int n = sc_wheelchair_place(&d->person->build, &d->skeleton, placed, 16);
        for (int i = 0; i < n && i < 16; i++) {
            const fe_file *file = &p->wheelchair[placed[i].part];
            const fe_geometry *g = near || file->node_count < 2 ? &file->nodes[0] : &file->nodes[1];
            fe_xform x = xform_trs(&placed[i].trs);
            append_geometry(&p->builder, g, &x, NULL, 0);
        }
    } else if (!p->constructed) {
        int n = sc_chair_place(&d->person->build, &d->skeleton, p->cast.rounded_seat, placed, 16);
        for (int i = 0; i < n && i < 16; i++) {
            fe_xform x = xform_trs(&placed[i].trs);
            append_geometry(&p->builder, &p->chair[placed[i].part].nodes[0], &x, NULL, 0);
        }
    }
}

static void finish_instance(fe_people *p, fe_instance *in, sc_v3f sun) {
    if (in->built) {
        UnloadMesh(in->mesh);
        in->built = false;
    }
    if (p->builder.vertex_count > 0 && !p->builder.overflow) {
        in->mesh = builder_mesh(&p->builder, fe_light_in(&in->frame, sun), p->constructed);
        in->built = true;
    }
}

static float pixels_at(const fe_people *p, const sc_pinhole *camera, sc_v3f at, float view_pixels) {
    float dx = camera->position.x - at.x, dy = camera->position.y - at.y, dz = camera->position.z - at.z;
    return sc_detail_pixels(p->cast.adult_height, sqrtf(dx * dx + dy * dy + dz * dz), camera->fov_degrees, view_pixels);
}

/// A spectator's condiment marks, as children of the person in their frame and lit with them (PeopleScene.mirrorMarks):
/// rebuilt when the person's key, shirt detail or marks change.
static void update_residue(fe_people *p, const sc_presenter *pr, int figure, fe_instance *in, const sc_person_key *key, bool near, sc_v3f sun) {
    sc_mark marks[SC_RESIDUE_MAX_MARKS];
    int count = sc_residue_marks(&pr->residue, figure, marks);
    if (in->residue_built && in->near == near && in->residue_count == count && sc_person_key_equal(&in->residue_key, key)) {
        return;
    }
    if (in->residue_built) {
        UnloadMesh(in->residue);
        in->residue_built = false;
    }
    in->residue_count = count;
    in->residue_key = *key;
    sc_mark_polygon polygons[SC_PEOPLE_MARKS];
    int n = count ? sc_people_mark_polygons(&p->people, pr, figure, key, polygons, SC_PEOPLE_MARKS) : 0;
    sc_depiction d;
    if (n == 0 || !sc_spectator_depiction(&p->people, figure, key, &d)) {
        return;
    }
    builder_reset(&p->builder);
    // One batch per condiment, ketchup first (Condiment.allCases).
    for (int condiment = SC_CONDIMENT_KETCHUP; condiment <= SC_CONDIMENT_MUSTARD; condiment++) {
        sc_paint paint = sc_mark_paint(&p->cast.marks, condiment);
        float srgb[3] = {(float)paint.r, (float)paint.g, (float)paint.b};
        for (int k = 0; k < n; k++) {
            sc_mark_polygon *poly = &polygons[k];
            if (poly->condiment == condiment) {
                sc_v3f hub = sc_drape_mark(&d, poly->region, poly->points, poly->count, &poly->normal, !near);
                append_polygon(&p->builder, poly->points, poly->count, poly->normal, srgb, &hub);
            }
        }
    }
    if (p->builder.vertex_count > 0 && !p->builder.overflow) {
        in->residue = builder_mesh(&p->builder, fe_light_in(&in->frame, sun), p->constructed);
        in->residue_built = true;
    }
}

/// Bring both hands up from the lap and together at chest height. Keep the existing seated
/// skeleton's elbow limits and foot contacts, including on a child's raised seat.
static void neighbour_pose(const sc_people *people, const fe_neighbour *n, int applause, sc_depiction *d) {
    sc_companion_depiction(people, &n->companion, d);
    if (!n->contact && !applause) {
        return;
    }
    fc_hand_targets hands = {0};
    if (applause) {
        float h = d->person->build.head;
        float lift = fminf(applause / 6.0f, 1), close = fmaxf((applause - 6) / 6.0f, 0);
        for (int i = 0; i < 2; i++) {
            float goal[3] = {(i ? 1 : -1) * (0.58f - 0.35f * close) * h, d->skeleton.neck[1] - (0.36f - 0.12f * close) * h,
                             d->skeleton.neck[2] - 0.83f * h};
            hands.set[i] = 1;
            for (int j = 0; j < 3; j++) {
                float lap = d->skeleton.hands[i][j];
                hands.at[i][j] = lap + lift * (goal[j] - lap);
            }
        }
    }
    sc_person_seated(d->person, FC_POSE_SEATED, people->head_height, n->contact ? &n->contact : NULL, &hands, &d->skeleton);
}

static void update_spectators(fe_people *p, const sc_session *session, const sc_pinhole *camera, float view_pixels, sc_v3f sun, bool reduced_motion) {
    const sc_snapshot *s = &session->snapshot;
    for (int i = 0; i < p->spectator_count; i++) {
        fe_instance *in = &p->spectators[i];
        sc_person_key key;
        if (!in->visible || !sc_spectator_key(&p->people, s, i, &key)) {
            continue;
        }
        // Field's people swap to their distant bodies below the fine band; the others keep one body.
        bool near = sc_detail_switch_update(&in->detail, pixels_at(p, camera, in->frame.origin, view_pixels)) || p->cast.people[key.role][key.variant].stacked;
        update_residue(p, &session->presenter, i, in, &key, near, sun);
        if (in->built && in->near == near && sc_person_key_equal(&in->key, &key)) {
            continue;
        }
        sc_depiction d;
        if (!sc_spectator_depiction(&p->people, i, &key, &d)) {
            continue;
        }
        builder_reset(&p->builder);
        if (append_person(p, &d, near)) {
            append_support(p, &d, near);
        }
        finish_instance(p, in, sun);
        in->key = key;
        in->near = near;
    }
    for (int k = 0; k < p->neighbour_count; k++) {
        fe_neighbour *n = &p->neighbours[k];
        fe_instance *in = &n->body;
        const sc_companion *c = &n->companion;
        bool near = sc_detail_switch_update(&in->detail, pixels_at(p, camera, in->frame.origin, view_pixels)) ||
                    p->cast.people[c->role][c->variant].stacked;
        int applause = p->constructed && near ? fe_applause(s->ride.beat_phase, c->group, c->position, reduced_motion) : 0;
        if (in->built && in->near == near && n->applause == applause) {
            continue;
        }
        sc_depiction d;
        neighbour_pose(&p->people, n, applause, &d);
        builder_reset(&p->builder);
        if (append_person(p, &d, near)) {
            append_support(p, &d, near);
        }
        finish_instance(p, in, sun);
        in->near = near;
        n->applause = applause;
    }
}

/// An athlete's glove or bat, from its file's frame into his figure frame.
static void append_kit(fe_people *p, const sc_equipment *e) {
    if (e->kit == SC_KIT_NONE) {
        return;
    }
    fe_xform x = xform_frame(&e->frame);
    const fe_file *file = e->kit == SC_KIT_GLOVE ? &p->glove : &p->bat;
    for (int k = 0; k < file->node_count; k++) {
        append_geometry(&p->builder, &file->nodes[k], &x, NULL, 0);
    }
}

/// An athlete's back number and cap device, tessellated as MeshBuilder draws parts, in his paints.
static void build_marks(fe_people *p, fe_instance *in, int i, const sc_depiction *d, const fc_part *parts, int count, sc_v3f sun) {
    if (in->marks_built) {
        UnloadMesh(in->marks);
        in->marks_built = false;
    }
    if (!sc_field_has_marks(&p->field, i)) {
        return;
    }
    fc_part marks[96];
    int n = sc_field_numeral(&p->field, i, d, parts, count, marks, 96);
    n += sc_field_cap_device(&p->field, i, d, parts, count, marks + n, 96 - n);
    if (n == 0) {
        return;
    }
    int joint_of[96] = {0};
    sc_person_batches batches;
    memset(&batches, 0, sizeof batches);
    sc_person_tessellate(marks, n, joint_of, false, &batches);
    const fe_file *file = figure_file(p, d->person);
    builder_reset(&p->builder);
    fe_xform none = xform_identity();
    for (int k = 0; file && k < batches.count; k++) {
        const sc_person_batch *batch = &batches.batch[k];
        fe_prim prim = {(int)batch->vertex_count, (int)batch->index_count, batch->positions, batch->normals, NULL, NULL, {0}, batch->paint, false};
        unsigned short *indices = malloc(sizeof(unsigned short) * (batch->index_count > 0 ? batch->index_count : 1));
        for (uint32_t t = 0; t < batch->index_count; t++) {
            indices[t] = (unsigned short)batch->indices[t];
        }
        prim.indices = indices;
        memcpy(prim.srgb, file->paint[batch->paint >= 0 && batch->paint < SC_PERSON_PAINTS ? batch->paint : 0], sizeof prim.srgb);
        append(&p->builder, &prim, &none, NULL, 0);
        free(indices);
    }
    sc_person_batches_free(&batches);
    if (p->builder.vertex_count > 0) {
        in->marks = builder_mesh(&p->builder, fe_light_in(&in->frame, sun), p->constructed);
        in->marks_built = true;
    }
}

static void update_athletes(fe_people *p, const sc_snapshot *s, const sc_pinhole *camera, float view_pixels, sc_v3f sun) {
    for (int i = 0; i < p->field.count; i++) {
        fe_instance *in = &p->athletes[i];
        in->visible = sc_field_is_visible(&p->field, i, s);
        if (!in->visible) {
            continue;
        }
        sc_athlete_state st = sc_field_state(&p->field, i, s);
        sc_frame frame = sc_field_frame(&p->field, i, &st);
        sc_detail_switch_update(&in->marks_detail, pixels_at(p, camera, frame.origin, view_pixels));
        if (in->built && sc_athlete_state_equal(&in->state, &st)) {
            continue;
        }
        sc_depiction d;
        sc_field_depiction(&p->field, i, &st, &d);
        const float *head = d.skeleton.head;
        p->athlete_heads[i] = sc_frame_point(&frame, sc_v3f_make(head[0], head[1], head[2]));
        fc_part parts[SC_DEPICTION_PARTS];
        int n = sc_depiction_parts(&d, parts, SC_DEPICTION_PARTS, NULL);
        in->frame = frame;
        builder_reset(&p->builder);
        if (n > 0 && append_person(p, &d, true)) {
            sc_equipment e = sc_field_equipment(&p->field, i, &d, parts, n);
            append_kit(p, &e);
        }
        finish_instance(p, in, sun);
        build_marks(p, in, i, &d, parts, n > 0 ? n : 0, sun);
        in->state = st;
    }
}

/// The thought cloud for a key: ThoughtCloud's shapes as two-sided fans in their paints, unlit (PeopleScene.mirrorThought).
/// Each run of shapes in one paint is a level, its z the level's number; the frame scales the levels apart.
static void build_cloud(fe_people *p, sc_thought_key key) {
    if (p->cloud_built) {
        UnloadMesh(p->cloud);
        p->cloud_built = false;
    }
    sc_thought_shape shapes[SC_THOUGHT_SHAPES];
    int n = sc_thought_shapes(key, p->cast.thought_style, &p->cast.thought, 0, shapes);
    builder_reset(&p->builder);
    int level = 0;
    for (int i = 0; i < n; i++) {
        if (i > 0 && !sc_paint_equal(shapes[i].paint, shapes[i - 1].paint)) {
            level++;
        }
        sc_v3f points[SC_THOUGHT_POINTS];
        for (int k = 0; k < shapes[i].count; k++) {
            points[k] = sc_v3f_make(shapes[i].points[k].x, shapes[i].points[k].y, (float)level);
        }
        float srgb[3] = {(float)shapes[i].paint.r, (float)shapes[i].paint.g, (float)shapes[i].paint.b};
        append_polygon(&p->builder, points, shapes[i].count, sc_v3f_make(0, 0, 1), srgb, NULL);
    }
    if (p->builder.vertex_count > 0 && !p->builder.overflow) {
        p->cloud = builder_mesh_unlit(&p->builder);
        p->cloud_built = true;
        p->cloud_key = key;
    }
}

/// How far apart the cloud's paint levels stand toward the camera: the Swift's 2 mm a layer, or more where a 24-bit
/// or float depth buffer (raylib's near plane 5 cm) cannot tell 2 mm apart, so the fill never shows through its rim.
static float cloud_level_gap(float distance) { return fmaxf(0.002f, 4.0f / 16777216.0f * distance * distance / (float)FE_NEAR_PLANE); }

void fe_people_update(fe_people *p, const sc_session *s, const sc_pinhole *camera, float view_pixels, sc_v3f sun, bool reduced_motion) {
    if (p->game != s->serial) {
        recast(p, s);
        p->game = s->serial;
    }
    const sc_snapshot *snap = &s->snapshot;
    if (!p->meshes_ready) {
        seat_cast(p, s, sun);
    }
    float pixels = view_pixels > 0 ? view_pixels : SC_DETAIL_REFERENCE_PIXELS;
    update_spectators(p, s, camera, pixels, sun, reduced_motion);
    update_athletes(p, snap, camera, pixels, sun);
    p->ball_at = sc_field_ball_position(&p->field, snap);
    p->collectible_shown = sc_people_collectible(&p->people, snap, reduced_motion, &p->collectible);
    p->phone_shown = sc_people_phone(&p->people, snap, &p->phone_frame);
    p->piece_count = sc_people_deliveries(&p->people, &s->presenter, snap, reduced_motion, p->pieces, SC_PEOPLE_PIECES);
    sc_thought_shown thought;
    p->cloud_shown = sc_people_thought(&p->people, snap, &thought);
    if (p->cloud_shown) {
        if (!p->cloud_built || !sc_thought_key_equal(p->cloud_key, thought.key)) {
            build_cloud(p, thought.key);
        }
        // Turned to the camera (PeopleScene.place, RideRig.billboard).
        sc_v3f right, up;
        sc_ride_billboard(thought.anchor, camera->position, &right, &up);
        sc_v3f toward = sc_v3f_make(right.y * up.z - right.z * up.y, right.z * up.x - right.x * up.z, right.x * up.y - right.y * up.x);
        float dx = camera->position.x - thought.anchor.x, dy = camera->position.y - thought.anchor.y, dz = camera->position.z - thought.anchor.z;
        float gap = cloud_level_gap(sqrtf(dx * dx + dy * dy + dz * dz));
        p->cloud_frame.origin = thought.anchor;
        p->cloud_frame.x = right;
        p->cloud_frame.y = up;
        p->cloud_frame.z = sc_v3f_make(toward.x * gap, toward.y * gap, toward.z * gap);
        p->cloud_shown = p->cloud_built;
    }
}

const sc_people *fe_people_cast_for(fe_people *p, const sc_session *s) {
    if (p->game != s->serial) {
        recast(p, s);
        p->game = s->serial;
    }
    return p->cast_made ? &p->people : NULL;
}

const sc_cast_package *fe_people_package(const fe_people *p) { return &p->cast; }

const sc_field_cast *fe_people_field(const fe_people *p) { return p->cast_made ? &p->field : NULL; }

static void draw_instance(const fe_instance *in, Material material) {
    if (in->built && in->visible) {
        DrawMesh(in->mesh, material, fe_frame_matrix(&in->frame));
    }
}

// Project each pose from its feet to its head. Crouching shortens the cast, and under
// the roof it contracts to the soft contact patch beneath the player.
void fe_athlete_shadows(const fe_people *p, sc_v3f sun) {
    for (int i = 0; i < p->field.count; i++) {
        const fe_instance *in = &p->athletes[i];
        if (!in->visible || !in->built) {
            continue;
        }
        sc_v3f foot = in->frame.origin, head = p->athlete_heads[i];
        float shade = fe_shade_at(p->day, (float[]){foot.x, foot.y, foot.z});
        float h = (head.y - foot.y) / sun.y;
        float dx = head.x - foot.x - h * sun.x, dz = head.z - foot.z - h * sun.z;
        float len = hypotf(dx, dz);
        sc_v3f aft = len > 0.001f ? sc_v3f_make(dx / len, 0, dz / len) : in->frame.z;
        sc_v3f right = sc_v3f_make(aft.z, 0, -aft.x);
        float half = 0.5f * len * (1 - 0.85f * shade);
        sc_v3f at = sc_v3f_make(foot.x + half * aft.x, 0.025f, foot.z + half * aft.z);
        fe_shadow(at, right, aft, 0.42f, half + 0.38f, 0.58f - 0.19f * shade);
    }
}

void fe_people_draw(fe_people *p, sc_v3f sun, Material material) {
    if (!p->cast_made) {
        return;
    }
    // The seating is double-sided, as the venue is.
    rlDisableBackfaceCulling();
    for (int i = 0; i < p->seating_count; i++) {
        DrawMesh(p->seating_meshes[i], material, MatrixIdentity());
    }
    // People are culled, as the app draws them; their mouths carry their own back faces.
    rlEnableBackfaceCulling();
    for (int i = 0; i < p->spectator_count; i++) {
        const fe_instance *in = &p->spectators[i];
        draw_instance(in, material);
        if (in->visible && in->residue_built) {
            DrawMesh(in->residue, material, fe_frame_matrix(&in->frame));
        }
    }
    for (int i = 0; i < p->neighbour_count; i++) {
        draw_instance(&p->neighbours[i].body, material);
    }
    for (int i = 0; i < p->field.count; i++) {
        const fe_instance *in = &p->athletes[i];
        draw_instance(in, material);
        if (in->visible && in->marks_built && in->marks_detail.shown) {
            DrawMesh(in->marks, material, fe_frame_matrix(&in->frame));
        }
    }
    // One ball for both views: the core's, riding in the selected glove after a catch.
    sc_frame ball = sc_frame_at(p->ball_at);
    fe_draw_art(&p->ball, -1, &ball, 1, 0, sun, material);
    if (p->collectible_shown) {
        const sc_collectible_shown *c = &p->collectible;
        fe_art *body = c->lit && p->constructed ? &p->collectible_body_lit : &p->collectible_body;
        fe_art *head = c->lit && !p->constructed ? &p->collectible_head_lit : &p->collectible_head;
        sc_frame turned = sc_frame_compose(&c->body, &c->head);
        fe_draw_art(body, -1, &c->body, 1, 0, sun, material);
        fe_draw_art(head, -1, &turned, 1, 0, sun, material);
        // The face: the pupils, and the holder's mouth.
        char mouth[32];
        snprintf(mouth, sizeof mouth, "mouth.%s", signal_names[c->signal >= 0 && c->signal < 6 ? c->signal : 0]);
        for (int k = 0; k < p->collectible_face.node_count; k++) {
            const char *name = p->collectible_face.nodes[k].name;
            if (strcmp(name, "pupils") == 0 || strcmp(name, mouth) == 0) {
                fe_draw_art(&p->collectible_face, k, &turned, 1, 0, sun, material);
            }
        }
    }
    if (p->phone_shown) {
        fe_draw_art(&p->phone, -1, &p->phone_frame, 1, 0, sun, material);
    }
    // The deliveries' pieces: each item at its placement, lit as it turns.
    for (int i = 0; i < p->piece_count; i++) {
        const sc_piece_placement *piece = &p->pieces[i];
        if (piece->item >= 0 && piece->item < 3) {
            fe_draw_art(&p->items[piece->item], -1, &piece->frame, 1, 0, sun, material);
        }
    }
    // The cloud last, culled, unlit and turned to the camera: its levels stand apart toward the viewer.
    if (p->cloud_shown) {
        rlEnableBackfaceCulling();
        DrawMesh(p->cloud, material, fe_frame_matrix(&p->cloud_frame));
    }
}
