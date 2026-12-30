// Count four-corner panels as authored, before raylib splits them. Never divide an
// arbitrary triangle soup by two. Both the 3D skyline and the crowd use this same pool.
#include "billboard.h"
#include "saturn_board.h"
#include "rlgl.h"
#include "stadium/wear.h"
#include <stdlib.h>

_Static_assert(SC_DRAW_PARK + SC_DRAW_CAR + SC_DRAW_WHALEY + SC_DRAW_CAST + SC_DRAW_WEAR + SC_DRAW_BOARD <= SC_DRAW_LIMIT,
               "the allocations must fit in one scene");

typedef struct patch {
    Texture2D texture;
    int x, z, version;
    bool used;
} patch;

struct fe_field {
    fe_park *park;
    fe_roster *roster;
    fe_racer *car;
    fe_art *whaley;
    const fe_billboard *billboard;
    patch grass[SC_DRAW_WEAR];
    uint64_t game;
    int indexed_bytes;
};

fe_field *fe_field_load(fe_art *const ride[], const fe_billboard *billboard) {
    fe_field *field = calloc(1, sizeof *field);
    if (!field) return NULL;
    field->whaley = ride[SC_PIECE_WHALEY];
    field->billboard = billboard;
    int total = 0;
    for (int i = 0; i < field->whaley->mesh_count; i++) {
        total += field->whaley->meshes[i].mesh.triangleCount;
    }
    if (total > SC_DRAW_WHALEY || !(field->park = fe_park_load()) || !(field->roster = fe_roster_load()) ||
        !(field->car = fe_racer_load(ride))) {
        fe_field_unload(field);
        return NULL;
    }
    // Charge the complete cache even on opening day. Two full drawing lists, each
    // with room for setup/clip/end records. Include the indexed board and reserve
    // two bytes per palette entry. The other textures assume palette conversion.
    field->indexed_bytes = 2 * (SC_DRAW_LIMIT + 4) * 32 + SC_BOARD_WIDTH * SC_BOARD_HEIGHT + 2 * SC_BOARD_COLORS +
                           SC_DRAW_WEAR * SC_TURF_TILE * SC_TURF_TILE + fe_park_texels(field->park) + fe_billboard_texels(billboard) +
                           fe_roster_texels() + fe_racer_texels(field->car);
    return field;
}

fe_roster *fe_field_roster(fe_field *field) { return field->roster; }

void fe_field_unload(fe_field *field) {
    if (!field) return;
    if (field->park) fe_park_unload(field->park);
    if (field->roster) fe_roster_unload(field->roster);
    if (field->car) fe_racer_unload(field->car);
    for (int i = 0; i < SC_DRAW_WEAR; i++) {
        if (field->grass[i].texture.id) UnloadTexture(field->grass[i].texture);
    }
    free(field);
}

static float dot(sc_v3f a, sc_v3f b) { return a.x*b.x + a.y*b.y + a.z*b.z; }

bool fe_visible(const fe_saturn *r, sc_v3f center, float radius) {
    sc_v3f eye = r->pin.position;
    sc_v3f v = {center.x-eye.x, center.y-eye.y, center.z-eye.z};
    float z = dot(v, r->forward);
    return z + radius >= FE_NEAR_PLANE && z - radius <= FE_FAR_PLANE &&
           fabsf(dot(v, r->right)) <= z * r->tan_x + radius * r->sec_x &&
           fabsf(dot(v, r->up)) <= z * r->tan_y + radius * r->sec_y;
}

static bool reserve(fe_saturn *r, int commands, int triangles) {
    if (commands > r->left) {
        r->refused += commands;
        return false;
    }
    r->left -= commands;
    r->triangles += triangles;
    return true;
}

static void vertex(sc_v3f p, float u, float v) {
    rlTexCoord2f(u, v);
    rlVertex3f(p.x, p.y, p.z);
}

bool fe_tri(fe_saturn *r, sc_v3f a, sc_v3f b, sc_v3f c, Color color) {
    if (!reserve(r, 1, 1)) return false;
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_TRIANGLES);
    rlColor4ub(color.r, color.g, color.b, color.a);
    vertex(a, 0, 0);
    vertex(b, 0, 0);
    vertex(c, 0, 0);
    rlEnd();
    return true;
}

bool fe_tex(fe_saturn *r, Texture2D t, Rectangle uv, sc_v3f a, sc_v3f b, sc_v3f c, sc_v3f d, Color color) {
    if (!reserve(r, 1, 2)) return false;
    float u = uv.x / t.width, v = uv.y / t.height, x = (uv.x + uv.width) / t.width, y = (uv.y + uv.height) / t.height;
    rlSetTexture(t.id);
    rlBegin(RL_QUADS);
    rlColor4ub(color.r, color.g, color.b, color.a);
    vertex(a, u, v);
    vertex(b, x, v);
    vertex(c, x, y);
    vertex(d, u, y);
    rlEnd();
    return true;
}

bool fe_quad(fe_saturn *r, sc_v3f a, sc_v3f b, sc_v3f c, sc_v3f d, Color color) {
    Texture2D solid = {.id = rlGetTextureIdDefault(), .width = 1, .height = 1};
    return fe_tex(r, solid, (Rectangle){0}, a,b,c,d, color);
}

// One 8 m square per visible tile, regardless of how many times the wheels have
// crossed it. Refresh changed tiles only. Preserve the complete simulation grid.
typedef struct visible_tile {
    sc_turf_slot tile;
    float distance2;
} visible_tile;

static void tracks(fe_field *field, fe_saturn *r, const sc_session *s) {
    const sc_turf_wear *grid = &s->presenter.wear;
    const float size = SC_TURF_TILE * SC_TURF_CELL;
    visible_tile near[SC_DRAW_WEAR];
    int n = 0;
    for (int i = 0; i < grid->tile_capacity; i++) {
        sc_turf_slot tile = grid->tiles[i];
        if (!tile.used) continue;
        sc_v3f mid = sc_scene_xyz((tile.x + .5f)*size, 0, (tile.z + .5f)*size);
        float dx = mid.x - r->pin.position.x, dz = mid.z - r->pin.position.z;
        float d = dx*dx + dz*dz;
        if (d > 36*36 || !fe_visible(r, mid, .71f*size)) continue;
        int j = n;
        while (j > 0 && d < near[j-1].distance2) {
            if (j < SC_DRAW_WEAR) near[j] = near[j-1];
            j--;
        }
        if (j < SC_DRAW_WEAR) near[j] = (visible_tile){tile,d};
        if (n < SC_DRAW_WEAR) n++;
    }
    for (int i = 0; i < SC_DRAW_WEAR; i++) {
        field->grass[i].used = false;
        if (field->game != s->serial) field->grass[i].version = -1;
    }
    field->game = s->serial;
    for (int i = 0; i < n; i++) {
        sc_turf_slot tile = near[i].tile;
        patch *p = NULL;
        for (int j = 0; j < SC_DRAW_WEAR; j++) {
            patch *q = &field->grass[j];
            if (q->used) continue;
            if (q->texture.id && q->x == tile.x && q->z == tile.z) {
                p = q;
                break;
            }
            if (!p || !q->texture.id) p = q;
        }
        if (!p) break;
        p->used = true;
        if (!p->texture.id || p->x != tile.x || p->z != tile.z || p->version != tile.value) {
            Color ink[] = {BLANK, {28,52,43,55}, {153,116,80,100}, {128,86,57,155}};
            Color pixels[SC_TURF_TILE*SC_TURF_TILE];
            for (int z = 0; z < SC_TURF_TILE; z++) {
                for (int x = 0; x < SC_TURF_TILE; x++) {
                    sc_turf_cell cell = {tile.x*SC_TURF_TILE + x, tile.z*SC_TURF_TILE + z};
                    pixels[z*SC_TURF_TILE+x] = ink[sc_turf_stage(sc_turf_level_of(grid, cell))];
                }
            }
            if (!p->texture.id) {
                p->texture = LoadTextureFromImage((Image){pixels, SC_TURF_TILE, SC_TURF_TILE, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
            } else UpdateTexture(p->texture, pixels);
            p->x = tile.x;
            p->z = tile.z;
            p->version = tile.value;
        }
        float x = tile.x*size, z = tile.z*size;
        if (p->texture.id) fe_tex(r, p->texture, (Rectangle){0,0,SC_TURF_TILE,SC_TURF_TILE},
            sc_scene_xyz(x,.012,z), sc_scene_xyz(x+size,.012,z), sc_scene_xyz(x+size,.012,z+size), sc_scene_xyz(x,.012,z+size), WHITE);
    }
}

static void flush(void) {
    rlSetTexture(0);
    rlDrawRenderBatchActive();
}

// Transparent sprite corners must not mask the next player. Depth-test against
// opaque geometry but draw the sprites in painter's order without depth writes.
static int sprites(fe_field *field, fe_saturn *r, const sc_session *s, fe_people *people, bool reduced_motion) {
    rlDisableBackfaceCulling();
    rlDisableDepthMask();
    r->left = SC_DRAW_CAST;
    const sc_people *fans = fe_people_cast_for(people, s);
    fe_roster_draw(field->roster, r, s, fans, fe_people_field(people), reduced_motion);
    flush();
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
    return SC_DRAW_CAST - r->left;
}

fe_saturn fe_saturn_for(sc_pinhole pin, const sc_session *s, sc_v3f sun) {
    fe_saturn r = {.pin = pin, .aspect = s->view_w / fmaxf(s->view_h, 1), .sun = sun};
    sc_pinhole_basis(&pin, &r.forward, &r.right, &r.up);
    r.tan_y = tanf(.5f * DEG2RAD * pin.fov_degrees);
    r.tan_x = r.tan_y * r.aspect;
    r.sec_x = sqrtf(1 + r.tan_x*r.tan_x);
    r.sec_y = sqrtf(1 + r.tan_y*r.tan_y);
    return r;
}

sc_draw_stats fe_field_draw(fe_field *field, fe_people *people, const sc_session *s, const sc_cart_placement *placed, int count,
                            float opacity, sc_pinhole pin, sc_v3f sun, Material material, bool reduced_motion) {
    sc_draw_stats stats = {.active = true, .indexed_bytes = field->indexed_bytes};
    fe_saturn r = fe_saturn_for(pin, s, sun);
    rlDisableBackfaceCulling();
    r.left = SC_DRAW_PARK;
    fe_park_draw(field->park, &r, s);
    fe_billboard_draw(field->billboard, &r, s);
    stats.park = SC_DRAW_PARK - r.left;
    flush();

    rlDisableDepthMask();
    r.left = SC_DRAW_WEAR;
    tracks(field, &r, s);
    stats.wear = SC_DRAW_WEAR - r.left;
    flush();
    rlEnableDepthMask();

    // In the balk camera the pitcher must show through the dimmed cart.
    if (opacity < 1) {
        stats.cast = sprites(field, &r, s, people, reduced_motion);
        rlDisableBackfaceCulling();
    }
    r.left = SC_DRAW_CAR;
    int pulse = reduced_motion ? -1 : sc_cannon_pulse_age(&s->last_flight, s->snapshot.tick);
    fe_racer_draw(field->car, &r, placed, count, opacity, pulse);
    stats.car = SC_DRAW_CAR - r.left;
    flush();
    rlEnableBackfaceCulling();

    // Reserve complete nodes, including the whites, moving pupils and glints. Charge
    // both front- and back-facing triangles on the original, animated Whaley mesh.
    r.left = SC_DRAW_WHALEY;
    fe_art *a = field->whaley;
    for (int i = 0; i < count; i++) {
        int node = placed[i].piece - SC_PIECE_WHALEY;
        if (node < 0 || node >= a->node_count || opacity <= 0 || !fe_visible(&r, placed[i].frame.origin, 1.4f)) continue;
        const fe_node *group = &a->nodes[node];
        int cost = 0;
        for (int j = 0; j < group->count; j++) cost += a->meshes[group->first+j].mesh.triangleCount;
        if (reserve(&r, cost, cost)) {
            for (int pass = 0; pass < 2; pass++) fe_draw_art(a, node, &placed[i].frame, opacity, pass, sun, material);
        }
    }
    stats.whaley = SC_DRAW_WHALEY - r.left;
    flush();

    if (opacity >= 1) stats.cast = sprites(field, &r, s, people, reduced_motion);
    stats.triangles = r.triangles;
    stats.refused = r.refused;
    stats.commands = stats.park + stats.car + stats.cast + stats.whaley + stats.wear;
    return stats;
}
