// The turf's wear in the front end (milestone 4b): the presenter's grid (stadium/wear.h) drawn as VenueScene.mirrorWear
// and mirrorConstructedWear draw it, one set of meshes per tile of 40 by 40 cells, rebuilt only when the tile's version
// changes. Field's wear is built by the library (fc_build_wear, from sc_wear_cells), a Revision 1 package's as flat
// quads (sc_wear_quads); either way the paints are the package's wear.glb's, whose reference patch is not drawn.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "FieldConstruction.h"
#include "internal.h"
#include "raymath.h"
#include "rlgl.h"
#include "stadium/art.h"
#include "stadium/places.h"
#include "stadium/wear.h"

typedef struct fe_wear_look {
    char name[48];
    float srgb[3], alpha;
    bool unlit;
} fe_wear_look;

typedef struct fe_wear_tile {
    int32_t x, z;
    int version;
    int mesh_count;
    fe_mesh *meshes;
} fe_wear_tile;

struct fe_wear {
    bool constructed;
    const fe_daylight *day;
    int look_count;
    fe_wear_look looks[8];
    /// What fc_build_wear reads (Field), from wear.glb's root node.
    fc_params *params;
    /// The worn colour sc_wear_quads paints with (Revision 1), the package's effect.wear.
    double worn[3];
    /// The game the tiles were built for (sc_session.serial).
    uint64_t game;
    int tile_count, tile_capacity;
    fe_wear_tile *tiles;
    /// Scratch for a tile's cells.
    sc_turf_level *levels;
    sc_wear_level *cells;
    fc_wear_cell *library;
    int scratch;
};

fe_wear *fe_wear_load(const char *package_dir, bool constructed, const fe_daylight *day, char *error, size_t size) {
    char path[1024];
    snprintf(path, sizeof path, "%s/wear.glb", package_dir);
    size_t n = 0;
    unsigned char *bytes = fe_read_file(path, &n);
    sc_glb_file g;
    char why[256];
    if (!bytes || !sc_glb_read(bytes, n, &g, why, sizeof why)) {
        snprintf(error, size, "%s: %s", path, bytes ? why : "cannot read it");
        free(bytes);
        return NULL;
    }
    fe_wear *w = calloc(1, sizeof *w);
    w->constructed = constructed;
    w->day = day;
    const sc_json *materials = sc_json_get(g.json, "materials");
    for (int i = 0; materials && i < materials->count && w->look_count < 8; i++) {
        const sc_json *m = materials->items[i];
        fe_wear_look *look = &w->looks[w->look_count++];
        const sc_json *name = sc_json_get(m, "name");
        snprintf(look->name, sizeof look->name, "%s", name ? name->string : "");
        const sc_json *base = sc_json_get(sc_json_get(m, "pbrMetallicRoughness"), "baseColorFactor");
        for (int c = 0; c < 3; c++) {
            look->srgb[c] = fe_to_srgb(base ? (float)base->items[c]->number : 1);
        }
        const sc_json *mode = sc_json_get(m, "alphaMode");
        look->alpha = base && mode && strcmp(mode->string, "BLEND") == 0 ? (float)base->items[3]->number : 1;
        look->unlit = sc_json_get(sc_json_get(m, "extensions"), "KHR_materials_unlit") != NULL;
        // The worn colour as the package authored it, which sc_wear_quads paints with.
        const sc_json *srgb = sc_json_get(sc_json_get(m, "extras"), "srgb");
        if (strcmp(look->name, "effect.wear.worn") == 0 && srgb && srgb->count == 3) {
            for (int c = 0; c < 3; c++) {
                w->worn[c] = srgb->items[c]->number;
            }
        }
    }
    w->params = fc_params_create();
    const sc_json *nodes = sc_json_get(g.json, "nodes");
    const sc_json *wear = nodes && nodes->count > 0 ? sc_json_get(sc_json_get(nodes->items[0], "extras"), "wear") : NULL;
    const sc_json *parameters = sc_json_get(wear, "parameters");
    for (int i = 0; parameters && i < parameters->count; i++) {
        fc_params_set(w->params, parameters->keys[i], parameters->items[i]->number);
    }
    bool ok = w->look_count > 0 && wear && sc_json_get(wear, "cell") && sc_json_get(wear, "cell")->number == SC_TURF_CELL;
    sc_glb_file_free(&g);
    free(bytes);
    if (!ok) {
        snprintf(error, size, "%s: not the wear's look this front end reads", path);
        fe_wear_unload(w);
        return NULL;
    }
    return w;
}

static void free_tile(fe_wear_tile *t) {
    for (int k = 0; k < t->mesh_count; k++) {
        UnloadMesh(t->meshes[k].mesh);
    }
    free(t->meshes);
    t->meshes = NULL;
    t->mesh_count = 0;
}

void fe_wear_unload(fe_wear *w) {
    if (!w) {
        return;
    }
    for (int i = 0; i < w->tile_count; i++) {
        free_tile(&w->tiles[i]);
    }
    free(w->tiles);
    free(w->levels), free(w->cells), free(w->library);
    if (w->params) {
        fc_params_destroy(w->params);
    }
    free(w);
}

static const fe_wear_look *look_named(const fe_wear *w, const char *name) {
    for (int i = 0; i < w->look_count; i++) {
        if (strcmp(w->looks[i].name, name) == 0) {
            return &w->looks[i];
        }
    }
    return &w->looks[0];
}

/// Uploads triangles as meshes of at most 65,535 vertices each (raylib's indices are 16-bit), lit once in the scene.
static void add_meshes(fe_wear_tile *t, const fe_wear_look *look, const float *positions, const float *normals, const uint32_t *indices,
                       uint32_t index_count, uint32_t vertex_count, sc_v3f sun, const fe_daylight *day) {
    int32_t *remap = malloc(sizeof(int32_t) * (vertex_count > 0 ? vertex_count : 1));
    uint32_t at = 0;
    while (at < index_count) {
        for (uint32_t v = 0; v < vertex_count; v++) {
            remap[v] = -1;
        }
        // Take whole triangles while their vertices fit.
        uint32_t end = at, used = 0;
        while (end < index_count) {
            uint32_t fresh = 0;
            for (int c = 0; c < 3; c++) {
                fresh += remap[indices[end + (uint32_t)c]] < 0;
            }
            if (used + fresh > 65535) {
                break;
            }
            for (int c = 0; c < 3; c++) {
                if (remap[indices[end + (uint32_t)c]] < 0) {
                    remap[indices[end + (uint32_t)c]] = (int32_t)used++;
                }
            }
            end += 3;
        }
        t->meshes = realloc(t->meshes, sizeof(fe_mesh) * (size_t)(t->mesh_count + 1));
        fe_mesh *m = &t->meshes[t->mesh_count++];
        memset(m, 0, sizeof *m);
        memcpy(m->srgb, look->srgb, sizeof m->srgb);
        m->alpha = look->alpha;
        m->unlit = look->unlit;
        Mesh *r = &m->mesh;
        r->vertexCount = (int)used;
        r->triangleCount = (int)((end - at) / 3);
        r->vertices = MemAlloc(sizeof(float) * 3 * used);
        r->normals = MemAlloc(sizeof(float) * 3 * used);
        r->colors = MemAlloc(4 * used);
        r->indices = MemAlloc(sizeof(unsigned short) * (end - at));
        for (uint32_t v = 0; v < vertex_count; v++) {
            if (remap[v] >= 0) {
                memcpy(r->vertices + 3 * remap[v], positions + 3 * v, sizeof(float) * 3);
                memcpy(r->normals + 3 * remap[v], normals + 3 * v, sizeof(float) * 3);
            }
        }
        for (uint32_t i = at; i < end; i++) {
            r->indices[i - at] = (unsigned short)remap[indices[i]];
        }
        memset(r->colors, 255, 4 * used);
        UploadMesh(r, false);
        fe_light_mesh(m, sun, 1, true);
        fe_shade_mesh(day, r);
        at = end;
    }
    free(remap);
}

/// A tile's meshes from its cells, in the cells' order.
static void build_tile(fe_wear *w, fe_wear_tile *t, const sc_turf_wear *grid, sc_v3f sun) {
    free_tile(t);
    sc_turf_cell tile = {t->x, t->z};
    int n = sc_turf_levels(grid, &tile, NULL, 0);
    if (n > w->scratch) {
        w->scratch = n;
        w->levels = realloc(w->levels, sizeof(sc_turf_level) * (size_t)n);
        w->cells = realloc(w->cells, sizeof(sc_wear_level) * (size_t)n);
        w->library = realloc(w->library, sizeof(fc_wear_cell) * (size_t)n);
    }
    sc_turf_levels(grid, &tile, w->levels, n);
    for (int i = 0; i < n; i++) {
        w->cells[i] = (sc_wear_level){w->levels[i].x, w->levels[i].z, w->levels[i].level};
    }
    if (w->constructed) {
        int count = sc_wear_tile_cells(grid, t->x, t->z, w->library, n);
        fc_mesh *mesh = fc_mesh_create();
        fc_build_wear(mesh, w->params, w->library, count);
        for (int slot = 0; slot < fc_slot_count(); slot++) {
            uint32_t vc = fc_mesh_vertex_count(mesh, slot), ic = fc_mesh_index_count(mesh, slot);
            if (ic > 0) {
                add_meshes(t, look_named(w, fc_slot_name(slot)), fc_mesh_positions(mesh, slot), fc_mesh_normals(mesh, slot), fc_mesh_indices(mesh, slot), ic, vc,
                           sun, w->day);
            }
        }
        fc_mesh_destroy(mesh);
    } else {
        sc_art art = {0};
        sc_wear_quads(w->cells, n, w->worn, true, &art);
        for (int b = 0; b < art.count; b++) {
            const sc_art_batch *batch = &art.batch[b];
            if (batch->index_count > 0) {
                add_meshes(t, look_named(w, batch->material.name), batch->positions, batch->normals, batch->indices, batch->index_count,
                           batch->vertex_count, sun, NULL);
            }
        }
        sc_art_free(&art);
    }
}

void fe_wear_update(fe_wear *w, const sc_session *s, sc_v3f sun) {
    if (!w) {
        return;
    }
    if (w->game != s->serial) {
        // A new game starts again on its own seeded surface.
        for (int i = 0; i < w->tile_count; i++) {
            free_tile(&w->tiles[i]);
        }
        w->tile_count = 0;
        w->game = s->serial;
    }
    const sc_turf_wear *grid = &s->presenter.wear;
    int count = sc_turf_versions(grid, NULL, 0);
    sc_turf_version *versions = malloc(sizeof(sc_turf_version) * (size_t)(count > 0 ? count : 1));
    sc_turf_versions(grid, versions, count);
    for (int i = 0; i < count; i++) {
        fe_wear_tile *t = NULL;
        for (int k = 0; k < w->tile_count && !t; k++) {
            if (w->tiles[k].x == versions[i].x && w->tiles[k].z == versions[i].z) {
                t = &w->tiles[k];
            }
        }
        if (t && t->version == versions[i].version) {
            continue;
        }
        if (!t) {
            if (w->tile_count == w->tile_capacity) {
                w->tile_capacity = w->tile_capacity ? 2 * w->tile_capacity : 64;
                w->tiles = realloc(w->tiles, sizeof(fe_wear_tile) * (size_t)w->tile_capacity);
            }
            t = &w->tiles[w->tile_count++];
            memset(t, 0, sizeof *t);
            t->x = versions[i].x, t->z = versions[i].z;
        }
        t->version = versions[i].version;
        build_tile(w, t, grid, sun);
    }
    free(versions);
}

void fe_wear_draw(const fe_wear *w, Material material) {
    if (!w) {
        return;
    }
    // Flat on the ground: drawn from either side, as Field's double-sided art and the quads' two faces are.
    rlDisableBackfaceCulling();
    for (int i = 0; i < w->tile_count; i++) {
        for (int k = 0; k < w->tiles[i].mesh_count; k++) {
            DrawMesh(w->tiles[i].meshes[k].mesh, material, MatrixIdentity());
        }
    }
    rlEnableBackfaceCulling();
}

int fe_wear_triangles(const fe_wear *w) {
    int n = 0;
    for (int i = 0; w && i < w->tile_count; i++) {
        for (int k = 0; k < w->tiles[i].mesh_count; k++) {
            n += w->tiles[i].meshes[k].mesh.triangleCount;
        }
    }
    return n;
}
