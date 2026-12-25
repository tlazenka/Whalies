// The .glb writer: SHA-256 vectors, the container's layout and padding, accessors and materials read back,
// welding, wide indices, determinism and the reader's refusals.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "stadium/glb.h"

static void sha256_vectors(void) {
    char hex[65];
    sc_sha256_hex("", 0, hex);
    CHECK(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0, "SHA-256 of nothing: %s", hex);
    sc_sha256_hex("abc", 3, hex);
    CHECK(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0, "SHA-256 of abc: %s", hex);
    const char *two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    sc_sha256_hex(two, strlen(two), hex);
    CHECK(strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0, "SHA-256 across two blocks: %s", hex);
    sc_sha256 h;
    sc_sha256_init(&h);
    char a[1000];
    memset(a, 'a', sizeof a);
    for (int i = 0; i < 1000; i++) {
        sc_sha256_update(&h, a, sizeof a);
    }
    unsigned char d[32];
    sc_sha256_final(&h, d);
    char million[65];
    for (int i = 0; i < 32; i++) {
        snprintf(million + 2 * i, 3, "%02x", d[i]);
    }
    CHECK(strcmp(million, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0, "SHA-256 of a million a's: %s", million);
}

// A unit cube's faces as 12 unwelded triangles: 36 vertices, each face with its own normal.
static void cube(float positions[108], float normals[108], uint32_t indices[36]) {
    static const int faces[6][4][3] = {{{1, 0, 0}, {1, 1, 0}, {1, 1, 1}, {1, 0, 1}}, {{0, 0, 1}, {0, 1, 1}, {0, 1, 0}, {0, 0, 0}},
                                       {{0, 1, 0}, {0, 1, 1}, {1, 1, 1}, {1, 1, 0}}, {{0, 0, 1}, {0, 0, 0}, {1, 0, 0}, {1, 0, 1}},
                                       {{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}}, {{1, 0, 0}, {0, 0, 0}, {0, 1, 0}, {1, 1, 0}}};
    static const float n[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    static const int corners[6] = {0, 1, 2, 0, 2, 3};
    int v = 0;
    for (int f = 0; f < 6; f++) {
        for (int c = 0; c < 6; c++, v++) {
            for (int k = 0; k < 3; k++) {
                positions[3 * v + k] = (float)faces[f][corners[c]][k] - 0.5f;
                normals[3 * v + k] = n[f][k];
            }
            indices[v] = (uint32_t)v;
        }
    }
}

static unsigned char *two_cubes(size_t *size) {
    float p[108], n[108];
    uint32_t idx[36];
    cube(p, n, idx);
    float wp[108], wn[108];
    uint32_t wi[36];
    uint32_t welded = sc_glb_weld(p, n, 36, idx, 36, wp, wn, wi);
    sc_glb *g = sc_glb_create("test");
    sc_glb_material paint = {"paint", {0.8f, 0.2f, 0.1f, 1}, 0, 0.55f, false, false, true, NULL};
    sc_glb_material glass = {"glass", {0.6f, 0.8f, 0.9f, 0.42f}, 0, 0.18f, false, true, true, NULL};
    sc_glb_material lamp = {"lamp", {1, 1, 0.9f, 1}, 0, 1, true, false, true, NULL};
    int m0 = sc_glb_add_material(g, &paint), m1 = sc_glb_add_material(g, &glass), m2 = sc_glb_add_material(g, &lamp);
    sc_glb_primitive prims[4] = {{.material = m0, .vertex_count = welded, .positions = wp, .normals = wn, .index_count = 18, .indices = wi},
                                 {.material = m1, .vertex_count = welded, .positions = wp, .normals = wn, .index_count = 18, .indices = wi + 18},
                                 {.material = m2},
                                 {.material = m2, .vertex_count = welded, .positions = wp, .index_count = 3, .indices = wi}};
    int mesh = sc_glb_add_mesh(g, "cube", prims, 4);
    int root = sc_glb_add_node(g, "root", mesh, -1, NULL);
    sc_glb_trs t = {{0, 1.5f, -2}, {0, 0.70710677f, 0, 0.70710677f}, {1, 1, 1}};
    int child = sc_glb_add_node(g, "child", mesh, root, &t);
    sc_json *extras = sc_json_object();
    sc_json_set(extras, "frame", sc_json_string("car"));
    sc_glb_set_extras(g, child, extras);
    sc_json *asset = sc_json_object();
    sc_json_set(asset, "source", sc_json_string("unit test"));
    sc_glb_set_extras(g, -1, asset);
    return sc_glb_finish(g, size);
}

static void writer(void) {
    size_t size;
    unsigned char *data = two_cubes(&size);
    CHECK(size % 4 == 0 && memcmp(data, "glTF", 4) == 0, "a padded glTF container");
    sc_glb_file f;
    char error[256];
    CHECK(sc_glb_read(data, size, &f, error, sizeof error), "reads back: %s", error);
    if (!f.json) {
        free(data);
        return;
    }
    uint32_t json_size = (uint32_t)data[12] | (uint32_t)data[13] << 8;
    CHECK(data[20 + json_size - 1] == ' ' || data[20 + json_size - 1] == '}', "the JSON chunk is padded with spaces");
    const sc_json *asset = sc_json_get(f.json, "asset");
    CHECK(strcmp(sc_json_get(asset, "version")->string, "2.0") == 0 && strcmp(sc_json_get(sc_json_get(asset, "extras"), "source")->string, "unit test") == 0,
          "asset version and extras");
    const sc_json *used = sc_json_get(f.json, "extensionsUsed");
    CHECK(used && used->count == 1 && strcmp(used->items[0]->string, "KHR_materials_unlit") == 0, "the unlit extension is declared");
    const sc_json *materials = sc_json_get(f.json, "materials");
    CHECK(materials->count == 3 && sc_json_get(materials->items[1], "alphaMode") && sc_json_get(materials->items[0], "doubleSided")->boolean
              && sc_json_get(sc_json_get(materials->items[2], "extensions"), "KHR_materials_unlit"),
          "materials: blend, double-sided, unlit");
    const sc_json *factor = sc_json_get(sc_json_get(materials->items[1], "pbrMetallicRoughness"), "baseColorFactor");
    CHECK(factor->count == 4 && (float)factor->items[3]->number == 0.42f && (float)factor->items[0]->number == 0.6f, "colour factors in single precision");
    const sc_json *meshes = sc_json_get(f.json, "meshes");
    const sc_json *prims = sc_json_get(meshes->items[0], "primitives");
    CHECK(meshes->count == 1 && prims->count == 3, "the empty primitive is skipped");
    const sc_json *views = sc_json_get(f.json, "bufferViews");
    bool aligned = true;
    for (int i = 0; i < views->count; i++) {
        aligned = aligned && sc_json_get(views->items[i], "byteOffset")->integer % 4 == 0;
    }
    CHECK(aligned, "every buffer view starts on four bytes");
    CHECK(sc_json_get(sc_json_get(f.json, "buffers")->items[0], "byteLength")->integer <= (int64_t)f.bin_size, "the buffer fits the BIN chunk");
    const sc_json *p0 = prims->items[0];
    int pos = (int)sc_json_get(sc_json_get(p0, "attributes"), "POSITION")->integer, ind = (int)sc_json_get(p0, "indices")->integer;
    const sc_json *a = sc_json_get(f.json, "accessors")->items[pos];
    CHECK(sc_json_get(a, "min")->items[0]->number == -0.5 && sc_json_get(a, "max")->items[2]->number == 0.5, "position bounds");
    uint32_t count, icount;
    float *v = sc_glb_floats(&f, pos, &count);
    uint32_t *idx = sc_glb_indices(&f, ind, &icount);
    CHECK(v && idx && count == 24 && icount == 18 && sc_json_get(sc_json_get(f.json, "accessors")->items[ind], "componentType")->integer == 5123,
          "24 welded corners, 16-bit indices");
    float p[108], n[108];
    uint32_t raw[36];
    cube(p, n, raw);
    bool same = v && idx;
    for (uint32_t i = 0; same && i < icount; i++) {
        same = memcmp(&v[3 * idx[i]], &p[3 * i], 12) == 0;
    }
    CHECK(same, "the welded triangles are the cube's, in order");
    free(v);
    free(idx);
    const sc_json *nodes = sc_json_get(f.json, "nodes");
    const sc_json *roots = sc_json_get(sc_json_get(f.json, "scenes")->items[0], "nodes");
    CHECK(nodes->count == 2 && roots->count == 1 && roots->items[0]->integer == 0 && sc_json_get(nodes->items[0], "children")->items[0]->integer == 1,
          "the hierarchy");
    CHECK(sc_json_get(nodes->items[1], "rotation") && !sc_json_get(nodes->items[1], "scale") && !sc_json_get(nodes->items[0], "translation"),
          "identity parts of a transform are omitted");
    CHECK(strcmp(sc_json_get(sc_json_get(nodes->items[1], "extras"), "frame")->string, "car") == 0, "node extras");
    sc_glb_file_free(&f);
    size_t again_size;
    unsigned char *again = two_cubes(&again_size);
    CHECK(again_size == size && memcmp(again, data, size) == 0, "the same calls give the same bytes");
    free(again);

    unsigned char bad[64];
    memcpy(bad, data, sizeof bad);
    bad[0] = 'x';
    CHECK(!sc_glb_read(bad, size, &f, error, sizeof error), "a bad magic is refused");
    CHECK(!sc_glb_read(data, size - 4, &f, error, sizeof error), "a truncated file is refused");
    free(data);
}

static void wide_indices(void) {
    uint32_t n = 70002;
    float *p = malloc(sizeof(float) * 3 * n);
    uint32_t *idx = malloc(sizeof(uint32_t) * n);
    for (uint32_t i = 0; i < n; i++) {
        p[3 * i] = (float)i, p[3 * i + 1] = (float)(i % 7), p[3 * i + 2] = 0;
        idx[i] = i;
    }
    sc_glb *g = sc_glb_create("test");
    sc_glb_material m = {"m", {1, 1, 1, 1}, 0, 1, false, false, false, NULL};
    sc_glb_primitive prim = {.material = sc_glb_add_material(g, &m), .vertex_count = n, .positions = p, .index_count = n, .indices = idx};
    sc_glb_add_node(g, "big", sc_glb_add_mesh(g, "big", &prim, 1), -1, NULL);
    size_t size;
    unsigned char *data = sc_glb_finish(g, &size);
    sc_glb_file f;
    char error[128];
    bool ok = sc_glb_read(data, size, &f, error, sizeof error);
    uint32_t count = 0;
    // No normals: the positions are accessor 0 and the indices accessor 1.
    uint32_t *back = ok ? sc_glb_indices(&f, 1, &count) : NULL;
    bool wide = ok && sc_json_get(sc_json_get(f.json, "accessors")->items[1], "componentType")->integer == 5125;
    CHECK(wide && back && count == n && back[n - 1] == n - 1, "more than 65,535 vertices use 32-bit indices");
    free(back);
    if (ok) {
        sc_glb_file_free(&f);
    }
    free(data);
    free(p);
    free(idx);
    sc_glb *empty = sc_glb_create("test");
    sc_glb_primitive none = {.material = 0};
    CHECK(sc_glb_add_mesh(empty, "nothing", &none, 1) == -1, "a mesh with nothing to draw is not added");
    sc_glb_add_node(empty, "marker", -1, -1, NULL);
    data = sc_glb_finish(empty, &size);
    ok = sc_glb_read(data, size, &f, error, sizeof error);
    CHECK(ok && f.bin_size == 0 && !sc_json_get(f.json, "buffers") && !sc_json_get(f.json, "meshes"), "a file of nodes alone has no buffer");
    if (ok) {
        sc_glb_file_free(&f);
    }
    free(data);
}

/// The parts' triangles, corner by corner, are the original's, and no part has more vertices than the limit.
static bool parts_match(const float *p, const float *n, const uint32_t *idx, uint32_t index_count, const sc_glb_part *parts, int count,
                        uint32_t limit) {
    uint32_t i = 0;
    for (int k = 0; k < count; k++) {
        if (parts[k].vertex_count > limit || parts[k].index_count % 3 != 0 || parts[k].index_count == 0) {
            return false;
        }
        for (uint32_t c = 0; c < parts[k].index_count; c++, i++) {
            uint32_t v = parts[k].indices[c];
            if (i >= index_count || v >= parts[k].vertex_count || memcmp(parts[k].positions + 3 * v, p + 3 * idx[i], 12) != 0 ||
                (n && memcmp(parts[k].normals + 3 * v, n + 3 * idx[i], 12) != 0)) {
                return false;
            }
        }
    }
    return i == index_count;
}

static void split(void) {
    // A fan round vertex 0: every triangle shares it, so each part repeats it.
    enum { FAN = 40 };
    float p[3 * (FAN + 2)], n[3 * (FAN + 2)];
    uint32_t idx[3 * FAN];
    for (int v = 0; v < FAN + 2; v++) {
        p[3 * v] = (float)v, p[3 * v + 1] = (float)(v * v), p[3 * v + 2] = -1;
        n[3 * v] = 0, n[3 * v + 1] = 1, n[3 * v + 2] = (float)v;
    }
    for (int t = 0; t < FAN; t++) {
        idx[3 * t] = 0, idx[3 * t + 1] = (uint32_t)t + 1, idx[3 * t + 2] = (uint32_t)t + 2;
    }
    sc_glb_part *parts;
    int count = sc_glb_split(p, n, FAN + 2, idx, 3 * FAN, 1000, &parts);
    CHECK(count == 1 && parts[0].vertex_count == FAN + 2 && parts_match(p, n, idx, 3 * FAN, parts, count, 1000), "within the limit: one part");
    sc_glb_parts_free(parts, count);
    count = sc_glb_split(p, n, FAN + 2, idx, 3 * FAN, 5, &parts);
    // Each part of five vertices holds three triangles (the hub and four rim vertices): ceil(40 / 3) parts.
    CHECK(count == 14 && parts_match(p, n, idx, 3 * FAN, parts, count, 5), "a limit of five: %d parts, the triangles in order", count);
    CHECK(count > 1 && memcmp(parts[1].positions, p, 12) == 0 && parts[1].indices[0] == 0, "the shared hub opens each part");
    sc_glb_parts_free(parts, count);
    count = sc_glb_split(p, NULL, FAN + 2, idx, 3 * FAN, 1, &parts);
    CHECK(count == FAN && parts[0].normals == NULL && parts_match(p, NULL, idx, 3 * FAN, parts, count, 3), "a limit under three is three");
    sc_glb_parts_free(parts, count);

    // Beyond 16 bits: 70,002 vertices in separate triangles split at 65,535 into 21,845 and 1,489 triangles.
    uint32_t big = 70002;
    float *bp = malloc(sizeof(float) * 3 * big);
    uint32_t *bi = malloc(sizeof(uint32_t) * big);
    for (uint32_t i = 0; i < big; i++) {
        bp[3 * i] = (float)i, bp[3 * i + 1] = (float)(i % 7), bp[3 * i + 2] = 0;
        bi[i] = i;
    }
    count = sc_glb_split(bp, NULL, big, bi, big, SC_GLB_MAX_VERTICES_16, &parts);
    CHECK(count == 2 && parts[0].index_count == 3 * 21845 && parts[1].index_count == 3 * 1489 && parts_match(bp, NULL, bi, big, parts, count, 65535),
          "70,002 vertices split at 65,535");
    sc_glb_parts_free(parts, count);
    count = sc_glb_split(bp, NULL, big, bi, 0, SC_GLB_MAX_VERTICES_16, &parts);
    CHECK(count == 0, "no triangles, no parts");
    sc_glb_parts_free(parts, count);
    free(bp);
    free(bi);
}

/// A two-joint skin: joint and weight bytes per vertex, inverse bind matrices without a view target, a skinned node.
static void skin(void) {
    float p[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0}, n[9] = {0, 0, 1, 0, 0, 1, 0, 0, 1};
    uint32_t idx[3] = {0, 1, 2};
    uint8_t joints[12] = {0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}, weights[12] = {255, 0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0};
    sc_glb *g = sc_glb_create("test");
    sc_glb_material m = {"m", {1, 1, 1, 1}, 0, 1, false, false, false, NULL};
    sc_glb_primitive prim = {.material = sc_glb_add_material(g, &m), .vertex_count = 3, .positions = p, .normals = n, .index_count = 3,
                             .indices = idx, .joints = joints, .weights = weights};
    int root = sc_glb_add_node(g, "root", -1, -1, NULL);
    sc_glb_trs up = {{0, 1, 0}, {0, 0, 0, 1}, {1, 1, 1}};
    int arm = sc_glb_add_node(g, "arm", -1, root, &up);
    int body = sc_glb_add_node(g, "body", sc_glb_add_mesh(g, "body", &prim, 1), -1, NULL);
    float ibm[32] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -1, 0, 1};
    int list[2] = {root, arm};
    int k = sc_glb_add_skin(g, "rig", list, 2, ibm, root);
    sc_glb_set_skin(g, body, k);
    size_t size;
    unsigned char *data = sc_glb_finish(g, &size);
    sc_glb_file f;
    char error[128];
    bool ok = sc_glb_read(data, size, &f, error, sizeof error);
    CHECK(ok, "a skinned file reads back: %s", error);
    if (!ok) {
        free(data);
        return;
    }
    const sc_json *skins = sc_json_get(f.json, "skins"), *nodes = sc_json_get(f.json, "nodes");
    const sc_json *s0 = skins && skins->count == 1 ? skins->items[0] : NULL;
    CHECK(s0 && sc_json_get(s0, "joints")->count == 2 && sc_json_get(s0, "skeleton")->integer == root &&
              sc_json_get(nodes->items[body], "skin")->integer == 0,
          "the skin lists its joints and root, and the body node names it");
    uint32_t count = 0;
    float *back = s0 ? sc_glb_matrices(&f, (int)sc_json_get(s0, "inverseBindMatrices")->integer, &count) : NULL;
    CHECK(back && count == 2 && memcmp(back, ibm, sizeof ibm) == 0, "the inverse bind matrices read back");
    const sc_json *ibm_view = sc_json_get(f.json, "bufferViews")->items[sc_json_get(sc_json_get(f.json, "accessors")->items[sc_json_get(s0, "inverseBindMatrices")->integer], "bufferView")->integer];
    CHECK(!sc_json_get(ibm_view, "target"), "inverse bind matrices are not vertex data: their view has no target");
    const sc_json *attributes = sc_json_get(sc_json_get(sc_json_get(f.json, "meshes")->items[0], "primitives")->items[0], "attributes");
    uint8_t *j = sc_glb_bytes4(&f, (int)sc_json_get(attributes, "JOINTS_0")->integer, &count);
    uint8_t *w = sc_glb_bytes4(&f, (int)sc_json_get(attributes, "WEIGHTS_0")->integer, &count);
    const sc_json *wa = sc_json_get(f.json, "accessors")->items[sc_json_get(attributes, "WEIGHTS_0")->integer];
    CHECK(j && w && count == 3 && memcmp(j, joints, 12) == 0 && memcmp(w, weights, 12) == 0 && sc_json_get(wa, "normalized") &&
              sc_json_get(wa, "normalized")->boolean,
          "joints and normalized weights read back as bytes");
    free(back);
    free(j);
    free(w);
    sc_glb_file_free(&f);
    free(data);
}

void test_glb(void) {
    sha256_vectors();
    writer();
    wide_indices();
    split();
    skin();
}
