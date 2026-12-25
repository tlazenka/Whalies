// The .glb writer and reader, and SHA-256 (see stadium/glb.h).

#include "stadium/glb.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// MARK: SHA-256 (FIPS 180-4)

static const uint32_t sha_k[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
    0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
    0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
    0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
    0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
    0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

static void sha_block(sc_sha256 *h, const unsigned char *p) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | (uint32_t)p[4 * i + 3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h->state[0], b = h->state[1], c = h->state[2], d = h->state[3], e = h->state[4], f = h->state[5], g = h->state[6],
             k = h->state[7];
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = k + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + sha_k[i] + w[i];
        uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        k = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
    }
    h->state[0] += a, h->state[1] += b, h->state[2] += c, h->state[3] += d;
    h->state[4] += e, h->state[5] += f, h->state[6] += g, h->state[7] += k;
}

void sc_sha256_init(sc_sha256 *h) {
    static const uint32_t start[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(h->state, start, sizeof start);
    h->length = 0;
    h->used = 0;
}

void sc_sha256_update(sc_sha256 *h, const void *data, size_t size) {
    const unsigned char *p = data;
    h->length += size;
    while (size > 0) {
        size_t take = 64 - h->used < size ? 64 - h->used : size;
        memcpy(h->block + h->used, p, take);
        h->used += take, p += take, size -= take;
        if (h->used == 64) {
            sha_block(h, h->block);
            h->used = 0;
        }
    }
}

void sc_sha256_final(sc_sha256 *h, unsigned char digest[32]) {
    uint64_t bits = h->length * 8;
    unsigned char pad = 0x80;
    sc_sha256_update(h, &pad, 1);
    unsigned char zero = 0;
    while (h->used != 56) {
        sc_sha256_update(h, &zero, 1);
    }
    unsigned char length[8];
    for (int i = 0; i < 8; i++) {
        length[i] = (unsigned char)(bits >> (56 - 8 * i));
    }
    sc_sha256_update(h, length, 8);
    for (int i = 0; i < 8; i++) {
        digest[4 * i] = (unsigned char)(h->state[i] >> 24), digest[4 * i + 1] = (unsigned char)(h->state[i] >> 16);
        digest[4 * i + 2] = (unsigned char)(h->state[i] >> 8), digest[4 * i + 3] = (unsigned char)h->state[i];
    }
}

void sc_sha256_hex(const void *data, size_t size, char hex[65]) {
    sc_sha256 h;
    unsigned char d[32];
    sc_sha256_init(&h);
    sc_sha256_update(&h, data, size);
    sc_sha256_final(&h, d);
    for (int i = 0; i < 32; i++) {
        snprintf(hex + 2 * i, 3, "%02x", d[i]);
    }
}

// MARK: Byte buffers

typedef struct bytes {
    unsigned char *data;
    size_t size, capacity;
} bytes;

static void grow(bytes *b, size_t more) {
    if (b->size + more <= b->capacity) {
        return;
    }
    size_t capacity = b->capacity ? b->capacity : 4096;
    while (capacity < b->size + more) {
        capacity *= 2;
    }
    unsigned char *data = realloc(b->data, capacity);
    if (!data) {
        fprintf(stderr, "glb: out of memory\n");
        abort();
    }
    b->data = data;
    b->capacity = capacity;
}

static void put_u32(bytes *b, uint32_t v) {
    grow(b, 4);
    for (int i = 0; i < 4; i++) {
        b->data[b->size++] = (unsigned char)(v >> (8 * i));
    }
}

static void put_u16(bytes *b, uint16_t v) {
    grow(b, 2);
    b->data[b->size++] = (unsigned char)v;
    b->data[b->size++] = (unsigned char)(v >> 8);
}

static void put_f32(bytes *b, float v) {
    uint32_t u;
    memcpy(&u, &v, 4);
    put_u32(b, u);
}

static void pad(bytes *b, unsigned char with) {
    while (b->size % 4 != 0) {
        grow(b, 1);
        b->data[b->size++] = with;
    }
}

static uint32_t get_u32(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

// MARK: Writing

typedef struct node {
    char *name;
    int mesh, parent, skin;
    bool has_trs;
    sc_glb_trs trs;
    sc_json *extras;
} node;

struct sc_glb {
    char *generator;
    bytes bin;
    sc_json *accessors, *views, *materials, *meshes, *skins;
    bool unlit;
    int node_count, node_capacity;
    node *nodes;
    sc_json *asset_extras;
};

static char *dup(const char *s) {
    size_t n = strlen(s ? s : "");
    char *c = malloc(n + 1);
    memcpy(c, s ? s : "", n + 1);
    return c;
}

sc_glb *sc_glb_create(const char *generator) {
    sc_glb *g = calloc(1, sizeof(sc_glb));
    g->generator = dup(generator);
    g->accessors = sc_json_array();
    g->views = sc_json_array();
    g->materials = sc_json_array();
    g->meshes = sc_json_array();
    g->skins = sc_json_array();
    return g;
}

void sc_glb_destroy(sc_glb *g) {
    if (!g) {
        return;
    }
    free(g->generator);
    free(g->bin.data);
    sc_json_free(g->accessors);
    sc_json_free(g->views);
    sc_json_free(g->materials);
    sc_json_free(g->meshes);
    sc_json_free(g->skins);
    for (int i = 0; i < g->node_count; i++) {
        free(g->nodes[i].name);
        sc_json_free(g->nodes[i].extras);
    }
    free(g->nodes);
    sc_json_free(g->asset_extras);
    free(g);
}

static sc_json *floats(const float *v, int n) {
    sc_json *a = sc_json_array();
    for (int i = 0; i < n; i++) {
        sc_json_append(a, sc_json_float(v[i]));
    }
    return a;
}

int sc_glb_add_material(sc_glb *g, const sc_glb_material *m) {
    sc_json *o = sc_json_object();
    sc_json_set(o, "name", sc_json_string(m->name ? m->name : ""));
    sc_json *pbr = sc_json_object();
    sc_json_set(pbr, "baseColorFactor", floats(m->base_color, 4));
    sc_json_set(pbr, "metallicFactor", sc_json_float(m->metallic));
    sc_json_set(pbr, "roughnessFactor", sc_json_float(m->roughness));
    sc_json_set(o, "pbrMetallicRoughness", pbr);
    if (m->double_sided) {
        sc_json_set(o, "doubleSided", sc_json_bool(true));
    }
    if (m->blend) {
        sc_json_set(o, "alphaMode", sc_json_string("BLEND"));
    }
    if (m->unlit) {
        sc_json *ext = sc_json_object();
        sc_json_set(ext, "KHR_materials_unlit", sc_json_object());
        sc_json_set(o, "extensions", ext);
        g->unlit = true;
    }
    if (m->extras) {
        sc_json_set(o, "extras", m->extras);
    }
    sc_json_append(g->materials, o);
    return g->materials->count - 1;
}

/// Appends a buffer view for the bytes from start, aligned to four, and returns its index; target 0 names none (data
/// that is not drawn, such as inverse bind matrices).
static int view(sc_glb *g, size_t start, int target) {
    sc_json *v = sc_json_object();
    sc_json_set(v, "buffer", sc_json_int(0));
    sc_json_set(v, "byteOffset", sc_json_int((int64_t)start));
    sc_json_set(v, "byteLength", sc_json_int((int64_t)(g->bin.size - start)));
    if (target) {
        sc_json_set(v, "target", sc_json_int(target));
    }
    sc_json_append(g->views, v);
    pad(&g->bin, 0);
    return g->views->count - 1;
}

static int accessor(sc_glb *g, int view_index, int component, uint32_t count, const char *type) {
    sc_json *a = sc_json_object();
    sc_json_set(a, "bufferView", sc_json_int(view_index));
    sc_json_set(a, "componentType", sc_json_int(component));
    sc_json_set(a, "count", sc_json_int(count));
    sc_json_set(a, "type", sc_json_string(type));
    sc_json_append(g->accessors, a);
    return g->accessors->count - 1;
}

enum { GL_FLOAT = 5126, GL_UNSIGNED_BYTE = 5121, GL_UNSIGNED_SHORT = 5123, GL_UNSIGNED_INT = 5125, ARRAY_BUFFER = 34962,
       ELEMENT_ARRAY_BUFFER = 34963 };

/// Four unsigned bytes per vertex: joint indices, or weights normalized so that 255 is 1.
static int bytes4_accessor(sc_glb *g, const uint8_t *v, uint32_t count, bool normalized) {
    size_t start = g->bin.size;
    grow(&g->bin, 4 * (size_t)count);
    memcpy(g->bin.data + g->bin.size, v, 4 * (size_t)count);
    g->bin.size += 4 * (size_t)count;
    int a = accessor(g, view(g, start, ARRAY_BUFFER), GL_UNSIGNED_BYTE, count, "VEC4");
    if (normalized) {
        sc_json_set(g->accessors->items[a], "normalized", sc_json_bool(true));
    }
    return a;
}

static int vec3_accessor(sc_glb *g, const float *v, uint32_t count, bool bounds) {
    size_t start = g->bin.size;
    float lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (uint32_t i = 0; i < count; i++) {
        for (int k = 0; k < 3; k++) {
            float x = v[3 * i + k];
            put_f32(&g->bin, x);
            lo[k] = x < lo[k] ? x : lo[k];
            hi[k] = x > hi[k] ? x : hi[k];
        }
    }
    int a = accessor(g, view(g, start, ARRAY_BUFFER), GL_FLOAT, count, "VEC3");
    if (bounds) {
        sc_json *o = g->accessors->items[a];
        sc_json_set(o, "min", floats(lo, 3));
        sc_json_set(o, "max", floats(hi, 3));
    }
    return a;
}

int sc_glb_add_mesh(sc_glb *g, const char *name, const sc_glb_primitive *primitives, int count) {
    sc_json *list = sc_json_array();
    for (int i = 0; i < count; i++) {
        const sc_glb_primitive *p = &primitives[i];
        if (p->vertex_count == 0 || p->index_count < 3) {
            continue;
        }
        sc_json *prim = sc_json_object();
        sc_json *attributes = sc_json_object();
        sc_json_set(attributes, "POSITION", sc_json_int(vec3_accessor(g, p->positions, p->vertex_count, true)));
        if (p->normals) {
            sc_json_set(attributes, "NORMAL", sc_json_int(vec3_accessor(g, p->normals, p->vertex_count, false)));
        }
        if (p->joints && p->weights) {
            sc_json_set(attributes, "JOINTS_0", sc_json_int(bytes4_accessor(g, p->joints, p->vertex_count, false)));
            sc_json_set(attributes, "WEIGHTS_0", sc_json_int(bytes4_accessor(g, p->weights, p->vertex_count, true)));
        }
        sc_json_set(prim, "attributes", attributes);
        // 65535 is the restart value for 16-bit indices, which glTF forbids; larger meshes use 32 bits.
        bool small = p->vertex_count <= 65535;
        size_t start = g->bin.size;
        for (uint32_t k = 0; k < p->index_count; k++) {
            if (small) {
                put_u16(&g->bin, (uint16_t)p->indices[k]);
            } else {
                put_u32(&g->bin, p->indices[k]);
            }
        }
        int v = view(g, start, ELEMENT_ARRAY_BUFFER);
        sc_json_set(prim, "indices", sc_json_int(accessor(g, v, small ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, p->index_count, "SCALAR")));
        sc_json_set(prim, "material", sc_json_int(p->material));
        sc_json_append(list, prim);
    }
    if (list->count == 0) {
        sc_json_free(list);
        return -1;
    }
    sc_json *mesh = sc_json_object();
    sc_json_set(mesh, "name", sc_json_string(name ? name : ""));
    sc_json_set(mesh, "primitives", list);
    sc_json_append(g->meshes, mesh);
    return g->meshes->count - 1;
}

int sc_glb_add_node(sc_glb *g, const char *name, int mesh, int parent, const sc_glb_trs *trs) {
    if (g->node_count == g->node_capacity) {
        g->node_capacity = g->node_capacity ? 2 * g->node_capacity : 8;
        g->nodes = realloc(g->nodes, sizeof(node) * (size_t)g->node_capacity);
    }
    node *n = &g->nodes[g->node_count];
    memset(n, 0, sizeof *n);
    n->name = dup(name);
    n->mesh = mesh;
    n->parent = parent;
    n->skin = -1;
    if (trs) {
        n->has_trs = true;
        n->trs = *trs;
    }
    return g->node_count++;
}

int sc_glb_add_skin(sc_glb *g, const char *name, const int *joints, int count, const float *inverse_bind, int skeleton) {
    size_t start = g->bin.size;
    for (int i = 0; i < 16 * count; i++) {
        put_f32(&g->bin, inverse_bind[i]);
    }
    sc_json *skin = sc_json_object();
    sc_json_set(skin, "name", sc_json_string(name ? name : ""));
    sc_json_set(skin, "inverseBindMatrices", sc_json_int(accessor(g, view(g, start, 0), GL_FLOAT, (uint32_t)count, "MAT4")));
    sc_json *list = sc_json_array();
    for (int i = 0; i < count; i++) {
        sc_json_append(list, sc_json_int(joints[i]));
    }
    sc_json_set(skin, "joints", list);
    if (skeleton >= 0) {
        sc_json_set(skin, "skeleton", sc_json_int(skeleton));
    }
    sc_json_append(g->skins, skin);
    return g->skins->count - 1;
}

void sc_glb_set_skin(sc_glb *g, int node_index, int skin) { g->nodes[node_index].skin = skin; }

void sc_glb_set_extras(sc_glb *g, int node_index, sc_json *extras) {
    sc_json **slot = node_index < 0 ? &g->asset_extras : &g->nodes[node_index].extras;
    sc_json_free(*slot);
    *slot = extras;
}

static bool identity(const float *v, const float *one, int n) {
    for (int i = 0; i < n; i++) {
        if (v[i] != one[i]) {
            return false;
        }
    }
    return true;
}

unsigned char *sc_glb_finish(sc_glb *g, size_t *size) {
    sc_json *doc = sc_json_object();
    sc_json *asset = sc_json_object();
    sc_json_set(asset, "version", sc_json_string("2.0"));
    sc_json_set(asset, "generator", sc_json_string(g->generator));
    if (g->asset_extras) {
        sc_json_set(asset, "extras", g->asset_extras);
        g->asset_extras = NULL;
    }
    sc_json_set(doc, "asset", asset);
    if (g->unlit) {
        sc_json *used = sc_json_array();
        sc_json_append(used, sc_json_string("KHR_materials_unlit"));
        sc_json_set(doc, "extensionsUsed", used);
    }
    sc_json *nodes = sc_json_array(), *roots = sc_json_array();
    for (int i = 0; i < g->node_count; i++) {
        node *n = &g->nodes[i];
        sc_json *o = sc_json_object();
        sc_json_set(o, "name", sc_json_string(n->name));
        if (n->mesh >= 0) {
            sc_json_set(o, "mesh", sc_json_int(n->mesh));
        }
        if (n->skin >= 0) {
            sc_json_set(o, "skin", sc_json_int(n->skin));
        }
        if (n->has_trs) {
            static const float zero[3] = {0, 0, 0}, unit[4] = {0, 0, 0, 1}, ones[3] = {1, 1, 1};
            if (!identity(n->trs.translation, zero, 3)) {
                sc_json_set(o, "translation", floats(n->trs.translation, 3));
            }
            if (!identity(n->trs.rotation, unit, 4)) {
                sc_json_set(o, "rotation", floats(n->trs.rotation, 4));
            }
            if (!identity(n->trs.scale, ones, 3)) {
                sc_json_set(o, "scale", floats(n->trs.scale, 3));
            }
        }
        sc_json *children = sc_json_array();
        for (int c = 0; c < g->node_count; c++) {
            if (g->nodes[c].parent == i) {
                sc_json_append(children, sc_json_int(c));
            }
        }
        if (children->count > 0) {
            sc_json_set(o, "children", children);
        } else {
            sc_json_free(children);
        }
        if (n->extras) {
            sc_json_set(o, "extras", n->extras);
            n->extras = NULL;
        }
        sc_json_append(nodes, o);
        if (n->parent < 0) {
            sc_json_append(roots, sc_json_int(i));
        }
    }
    sc_json *scene = sc_json_object();
    sc_json_set(scene, "nodes", roots);
    sc_json *scenes = sc_json_array();
    sc_json_append(scenes, scene);
    sc_json_set(doc, "scene", sc_json_int(0));
    sc_json_set(doc, "scenes", scenes);
    sc_json_set(doc, "nodes", nodes);
    if (g->meshes->count > 0) {
        sc_json_set(doc, "meshes", g->meshes);
        sc_json_set(doc, "accessors", g->accessors);
        sc_json_set(doc, "bufferViews", g->views);
        sc_json *buffer = sc_json_object(), *buffers = sc_json_array();
        sc_json_set(buffer, "byteLength", sc_json_int((int64_t)g->bin.size));
        sc_json_append(buffers, buffer);
        sc_json_set(doc, "buffers", buffers);
    } else {
        sc_json_free(g->meshes);
        sc_json_free(g->accessors);
        sc_json_free(g->views);
    }
    g->meshes = g->accessors = g->views = NULL;
    if (g->skins->count > 0) {
        sc_json_set(doc, "skins", g->skins);
    } else {
        sc_json_free(g->skins);
    }
    g->skins = NULL;
    if (g->materials->count > 0) {
        sc_json_set(doc, "materials", g->materials);
    } else {
        sc_json_free(g->materials);
    }
    g->materials = NULL;
    char *text = sc_json_write(doc);
    sc_json_free(doc);

    bytes out = {0};
    size_t json_size = strlen(text), json_padded = (json_size + 3) / 4 * 4, bin_padded = (g->bin.size + 3) / 4 * 4;
    bool has_bin = g->bin.size > 0;
    put_u32(&out, 0x46546C67u);
    put_u32(&out, 2);
    put_u32(&out, (uint32_t)(12 + 8 + json_padded + (has_bin ? 8 + bin_padded : 0)));
    put_u32(&out, (uint32_t)json_padded);
    put_u32(&out, 0x4E4F534Au);
    grow(&out, json_size);
    memcpy(out.data + out.size, text, json_size);
    out.size += json_size;
    pad(&out, ' ');
    free(text);
    if (has_bin) {
        put_u32(&out, (uint32_t)bin_padded);
        put_u32(&out, 0x004E4942u);
        grow(&out, g->bin.size);
        memcpy(out.data + out.size, g->bin.data, g->bin.size);
        out.size += g->bin.size;
        pad(&out, 0);
    }
    *size = out.size;
    sc_glb_destroy(g);
    return out.data;
}

// MARK: Welding

typedef struct weld_key {
    uint32_t bits[6];
} weld_key;

static uint64_t weld_hash(const weld_key *k) {
    uint64_t h = 0xcbf29ce484222325ull;
    const unsigned char *p = (const unsigned char *)k->bits;
    for (size_t i = 0; i < sizeof k->bits; i++) {
        h = (h ^ p[i]) * 0x100000001b3ull;
    }
    return h;
}

uint32_t sc_glb_weld(const float *positions, const float *normals, uint32_t vertex_count, const uint32_t *indices, uint32_t index_count,
                     float *out_positions, float *out_normals, uint32_t *out_indices) {
    size_t slots = 16;
    while (slots < 2 * (size_t)vertex_count) {
        slots *= 2;
    }
    int64_t *table = malloc(sizeof(int64_t) * slots);
    weld_key *keys = malloc(sizeof(weld_key) * (vertex_count ? vertex_count : 1));
    uint32_t *remap = malloc(sizeof(uint32_t) * (vertex_count ? vertex_count : 1));
    for (size_t i = 0; i < slots; i++) {
        table[i] = -1;
    }
    uint32_t unique = 0;
    for (uint32_t v = 0; v < vertex_count; v++) {
        weld_key k;
        memcpy(k.bits, positions + 3 * v, 12);
        if (normals) {
            memcpy(k.bits + 3, normals + 3 * v, 12);
        } else {
            memset(k.bits + 3, 0, 12);
        }
        size_t at = (size_t)(weld_hash(&k) & (slots - 1));
        while (table[at] >= 0 && memcmp(&keys[table[at]], &k, sizeof k) != 0) {
            at = (at + 1) & (slots - 1);
        }
        if (table[at] < 0) {
            table[at] = unique;
            keys[unique] = k;
            memcpy(out_positions + 3 * unique, positions + 3 * v, 12);
            if (normals) {
                memcpy(out_normals + 3 * unique, normals + 3 * v, 12);
            }
            unique++;
        }
        remap[v] = (uint32_t)table[at];
    }
    for (uint32_t i = 0; i < index_count; i++) {
        out_indices[i] = remap[indices[i]];
    }
    free(table);
    free(keys);
    free(remap);
    return unique;
}

int sc_glb_split(const float *positions, const float *normals, uint32_t vertex_count, const uint32_t *indices, uint32_t index_count, uint32_t limit,
                 sc_glb_part **parts) {
    int count = 0, capacity = 1;
    limit = limit < 3 ? 3 : limit;
    *parts = calloc(1, sizeof(sc_glb_part));
    // local[v]: the vertex's index in the part being built, or UINT32_MAX; used: the part's vertices, to reset.
    uint32_t *local = malloc(sizeof(uint32_t) * (vertex_count ? vertex_count : 1));
    uint32_t *used = malloc(sizeof(uint32_t) * (limit ? limit : 1));
    for (uint32_t v = 0; v < vertex_count; v++) {
        local[v] = UINT32_MAX;
    }
    uint32_t t = 0, triangles = index_count / 3;
    while (t < triangles) {
        // The longest run of triangles from t whose vertices fit the limit.
        uint32_t first = t, n = 0;
        for (; t < triangles; t++) {
            uint32_t fresh = 0;
            for (int c = 0; c < 3; c++) {
                uint32_t v = indices[3 * t + c];
                bool repeated = local[v] != UINT32_MAX;
                for (int e = 0; e < c && !repeated; e++) {
                    repeated = indices[3 * t + e] == v;
                }
                fresh += !repeated;
            }
            if (n + fresh > limit) {
                break;
            }
            for (int c = 0; c < 3; c++) {
                uint32_t v = indices[3 * t + c];
                if (local[v] == UINT32_MAX) {
                    local[v] = n;
                    used[n++] = v;
                }
            }
        }
        if (count == capacity) {
            capacity *= 2;
            *parts = realloc(*parts, sizeof(sc_glb_part) * (size_t)capacity);
        }
        sc_glb_part *p = &(*parts)[count++];
        p->vertex_count = n;
        p->index_count = 3 * (t - first);
        p->positions = malloc(sizeof(float) * 3 * (n ? n : 1));
        p->normals = normals ? malloc(sizeof(float) * 3 * (n ? n : 1)) : NULL;
        p->indices = malloc(sizeof(uint32_t) * (p->index_count ? p->index_count : 1));
        for (uint32_t i = 0; i < n; i++) {
            memcpy(p->positions + 3 * i, positions + 3 * used[i], 12);
            if (normals) {
                memcpy(p->normals + 3 * i, normals + 3 * used[i], 12);
            }
        }
        for (uint32_t i = 0; i < p->index_count; i++) {
            p->indices[i] = local[indices[3 * first + i]];
        }
        for (uint32_t i = 0; i < n; i++) {
            local[used[i]] = UINT32_MAX;
        }
    }
    free(local);
    free(used);
    return count;
}

void sc_glb_parts_free(sc_glb_part *parts, int count) {
    for (int i = 0; parts && i < count; i++) {
        free(parts[i].positions);
        free(parts[i].normals);
        free(parts[i].indices);
    }
    free(parts);
}

// MARK: Reading

static bool fail(char *error, size_t size, const char *message) {
    if (error && size) {
        snprintf(error, size, "%s", message);
    }
    return false;
}

bool sc_glb_read(const unsigned char *data, size_t size, sc_glb_file *out, char *error, size_t error_size) {
    memset(out, 0, sizeof *out);
    if (size < 20 || get_u32(data) != 0x46546C67u) {
        return fail(error, error_size, "not a .glb file");
    }
    if (get_u32(data + 4) != 2) {
        return fail(error, error_size, "not glTF 2.0");
    }
    if (get_u32(data + 8) != size) {
        return fail(error, error_size, "the header's length is not the file's");
    }
    uint32_t json_size = get_u32(data + 12);
    if (get_u32(data + 16) != 0x4E4F534Au || json_size % 4 != 0 || 20 + (size_t)json_size > size) {
        return fail(error, error_size, "the first chunk is not a padded JSON chunk");
    }
    char message[256];
    out->json = sc_json_parse((const char *)data + 20, json_size, message, sizeof message);
    if (!out->json) {
        return fail(error, error_size, message);
    }
    size_t at = 20 + (size_t)json_size;
    if (at < size) {
        if (at + 8 > size) {
            sc_glb_file_free(out);
            return fail(error, error_size, "a truncated chunk header");
        }
        uint32_t bin_size = get_u32(data + at);
        if (get_u32(data + at + 4) != 0x004E4942u || bin_size % 4 != 0 || at + 8 + (size_t)bin_size != size) {
            sc_glb_file_free(out);
            return fail(error, error_size, "the second chunk is not the padded BIN chunk that ends the file");
        }
        out->bin = data + at + 8;
        out->bin_size = bin_size;
    }
    return true;
}

void sc_glb_file_free(sc_glb_file *f) {
    sc_json_free(f->json);
    f->json = NULL;
}

static int64_t integer_at(const sc_json *o, const char *key, int64_t fallback) {
    const sc_json *v = sc_json_get(o, key);
    return v && v->type == SC_JSON_NUMBER && v->is_integer ? v->integer : fallback;
}

/// The bytes an accessor reads: its view's offset plus its own, checked against the binary chunk.
static const unsigned char *accessor_bytes(const sc_glb_file *f, int index, int64_t *component, uint32_t *count, const char **type,
                                           size_t element) {
    const sc_json *accessors = sc_json_get(f->json, "accessors"), *views = sc_json_get(f->json, "bufferViews");
    if (!accessors || !views || index < 0 || index >= accessors->count) {
        return NULL;
    }
    const sc_json *a = accessors->items[index];
    int64_t v = integer_at(a, "bufferView", -1);
    if (v < 0 || v >= views->count) {
        return NULL;
    }
    const sc_json *view = views->items[v];
    int64_t offset = integer_at(view, "byteOffset", 0) + integer_at(a, "byteOffset", 0), length = integer_at(view, "byteLength", -1);
    *component = integer_at(a, "componentType", 0);
    *count = (uint32_t)integer_at(a, "count", 0);
    const sc_json *t = sc_json_get(a, "type");
    *type = t && t->type == SC_JSON_STRING ? t->string : "";
    size_t needed = (size_t)*count * element;
    if (offset < 0 || length < 0 || (size_t)offset + needed > f->bin_size || needed > (size_t)length) {
        return NULL;
    }
    return f->bin + offset;
}

float *sc_glb_floats(const sc_glb_file *f, int index, uint32_t *count) {
    int64_t component;
    const char *type;
    const unsigned char *p = accessor_bytes(f, index, &component, count, &type, 12);
    if (!p || component != GL_FLOAT || strcmp(type, "VEC3") != 0) {
        return NULL;
    }
    float *out = malloc(sizeof(float) * 3 * (*count ? *count : 1));
    for (uint32_t i = 0; i < 3 * *count; i++) {
        uint32_t u = get_u32(p + 4 * i);
        memcpy(&out[i], &u, 4);
    }
    return out;
}

float *sc_glb_matrices(const sc_glb_file *f, int index, uint32_t *count) {
    int64_t component;
    const char *type;
    const unsigned char *p = accessor_bytes(f, index, &component, count, &type, 64);
    if (!p || component != GL_FLOAT || strcmp(type, "MAT4") != 0) {
        return NULL;
    }
    float *out = malloc(sizeof(float) * 16 * (*count ? *count : 1));
    for (uint32_t i = 0; i < 16 * *count; i++) {
        uint32_t u = get_u32(p + 4 * i);
        memcpy(&out[i], &u, 4);
    }
    return out;
}

uint8_t *sc_glb_bytes4(const sc_glb_file *f, int index, uint32_t *count) {
    int64_t component;
    const char *type;
    const unsigned char *p = accessor_bytes(f, index, &component, count, &type, 4);
    if (!p || component != GL_UNSIGNED_BYTE || strcmp(type, "VEC4") != 0) {
        return NULL;
    }
    uint8_t *out = malloc(4 * (*count ? *count : 1));
    memcpy(out, p, 4 * (size_t)*count);
    return out;
}

uint32_t *sc_glb_indices(const sc_glb_file *f, int index, uint32_t *count) {
    int64_t component;
    const char *type;
    const sc_json *accessors = sc_json_get(f->json, "accessors");
    if (!accessors || index < 0 || index >= accessors->count) {
        return NULL;
    }
    size_t element = integer_at(accessors->items[index], "componentType", 0) == GL_UNSIGNED_SHORT ? 2 : 4;
    const unsigned char *p = accessor_bytes(f, index, &component, count, &type, element);
    if (!p || strcmp(type, "SCALAR") != 0 || (component != GL_UNSIGNED_SHORT && component != GL_UNSIGNED_INT)) {
        return NULL;
    }
    uint32_t *out = malloc(sizeof(uint32_t) * (*count ? *count : 1));
    for (uint32_t i = 0; i < *count; i++) {
        out[i] = element == 2 ? (uint32_t)(p[2 * i] | p[2 * i + 1] << 8) : get_u32(p + 4 * i);
    }
    return out;
}
