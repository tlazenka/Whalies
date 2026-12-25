// A deterministic glTF 2.0 binary (.glb) writer with no dependencies, and the SHA-256 the asset pins use.
//
// The writer copies every mesh into one binary buffer as it is added and emits the JSON chunk with sorted keys and
// the shortest float text, so the same calls give the same bytes on every platform. The Stadium profiles
// support triangle meshes with positions and normals, metallic-roughness materials,
// KHR_materials_unlit, alpha blending, double-sided faces, a node hierarchy with transforms, skins with their joints
// and inverse bind matrices, and JSON extras.

#ifndef STADIUM_GLB_H
#define STADIUM_GLB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stadium/json.h"

#ifdef __cplusplus
extern "C" {
#endif

// MARK: SHA-256

typedef struct sc_sha256 {
    uint32_t state[8];
    uint64_t length;
    unsigned char block[64];
    size_t used;
} sc_sha256;

void sc_sha256_init(sc_sha256 *h);
void sc_sha256_update(sc_sha256 *h, const void *data, size_t size);
void sc_sha256_final(sc_sha256 *h, unsigned char digest[32]);
/// The digest of one buffer as 64 lowercase hex digits.
void sc_sha256_hex(const void *data, size_t size, char hex[65]);

// MARK: Writing

typedef struct sc_glb sc_glb;

/// One material. Colours are linear; base_color[3] is the alpha that blend uses. extras, if any, passes to the writer.
typedef struct sc_glb_material {
    const char *name;
    float base_color[4];
    float metallic, roughness;
    bool unlit, blend, double_sided;
    sc_json *extras;
} sc_glb_material;

/// Triangles: three floats per position and normal, three indices per triangle. normals may be NULL. A skinned
/// primitive also has four joint indices (into its skin's joint list) and four weights per vertex, the weights as
/// unsigned bytes where 255 is 1; joints and weights are NULL otherwise.
typedef struct sc_glb_primitive {
    int material;
    uint32_t vertex_count;
    const float *positions;
    const float *normals;
    uint32_t index_count;
    const uint32_t *indices;
    const uint8_t *joints;
    const uint8_t *weights;
} sc_glb_primitive;

/// A node's local transform; rotation is a unit quaternion (x, y, z, w).
typedef struct sc_glb_trs {
    float translation[3], rotation[4], scale[3];
} sc_glb_trs;

sc_glb *sc_glb_create(const char *generator);
void sc_glb_destroy(sc_glb *g);
/// Returns the material's index.
int sc_glb_add_material(sc_glb *g, const sc_glb_material *m);
/// Copies the primitives' data, skipping empty ones; returns the mesh's index, or -1 when every primitive was empty.
int sc_glb_add_mesh(sc_glb *g, const char *name, const sc_glb_primitive *primitives, int count);
/// A node with an optional mesh (-1 for none) under parent (-1 for a root of the scene); trs NULL is the identity.
int sc_glb_add_node(sc_glb *g, const char *name, int mesh, int parent, const sc_glb_trs *trs);
/// Attaches extras to a node, or to the asset with node -1; takes ownership.
void sc_glb_set_extras(sc_glb *g, int node, sc_json *extras);
/// A skin over the given joint nodes, with one inverse bind matrix per joint (16 floats each, column-major, as glTF
/// stores them) and its skeleton's root node; returns the skin's index.
int sc_glb_add_skin(sc_glb *g, const char *name, const int *joints, int count, const float *inverse_bind, int skeleton);
/// Binds the mesh on a node to a skin.
void sc_glb_set_skin(sc_glb *g, int node, int skin);
/// The finished file, which the caller frees. The writer cannot be used afterwards.
unsigned char *sc_glb_finish(sc_glb *g, size_t *size);

/// Merges vertices whose position and normal are bit-identical, keeping each vertex's first appearance in order and
/// every triangle in order. Writes up to vertex_count vertices and index_count indices; returns the new vertex count.
uint32_t sc_glb_weld(const float *positions, const float *normals, uint32_t vertex_count, const uint32_t *indices, uint32_t index_count,
                     float *out_positions, float *out_normals, uint32_t *out_indices);

/// The most vertices a primitive with 16-bit indices can address.
#define SC_GLB_MAX_VERTICES_16 65535u

/// One part of a split primitive: its own vertices, in the order its triangles first use them, and its triangles.
typedef struct sc_glb_part {
    uint32_t vertex_count, index_count;
    float *positions, *normals;
    uint32_t *indices;
} sc_glb_part;

/// Splits triangles into parts of at most `limit` (at least 3) vertices each, keeping the triangles in order; a
/// vertex that triangles on both sides of a split use appears in both parts. normals may be NULL. Returns the number
/// of parts, allocated in *parts (free with sc_glb_parts_free).
int sc_glb_split(const float *positions, const float *normals, uint32_t vertex_count, const uint32_t *indices, uint32_t index_count, uint32_t limit,
                 sc_glb_part **parts);
void sc_glb_parts_free(sc_glb_part *parts, int count);

// MARK: Reading back

/// What a .glb holds, read without any third-party code: the parsed JSON chunk and the binary chunk. For tests and
/// for comparing bakes; the front ends load through their own loaders.
typedef struct sc_glb_file {
    sc_json *json;
    const unsigned char *bin;
    size_t bin_size;
} sc_glb_file;

/// Checks the container (magic, version, lengths, chunk types and padding) and parses the JSON. The file keeps
/// pointing into data, which must outlive it.
bool sc_glb_read(const unsigned char *data, size_t size, sc_glb_file *out, char *error, size_t error_size);
void sc_glb_file_free(sc_glb_file *f);
/// An accessor's VEC3 floats (count is the number of vectors), or its indices widened to 32 bits, decoded from
/// little-endian into a new array the caller frees; NULL when the accessor is not of that kind.
float *sc_glb_floats(const sc_glb_file *f, int accessor, uint32_t *count);
uint32_t *sc_glb_indices(const sc_glb_file *f, int accessor, uint32_t *count);
/// An accessor's MAT4 floats, 16 per matrix; or its VEC4 unsigned bytes, 4 per element. NULL when not of that kind.
float *sc_glb_matrices(const sc_glb_file *f, int accessor, uint32_t *count);
uint8_t *sc_glb_bytes4(const sc_glb_file *f, int accessor, uint32_t *count);

#ifdef __cplusplus
}
#endif

#endif
