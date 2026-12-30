// The raylib front end (see stadium/frontend.h): the ride as StadiumKit's RideView composes it, drawn from a session.

#include "stadium/frontend.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raymath.h"
#include "rlgl.h"
#include "stadium/glb.h"
#include "stadium/jumbotron.h"
#include "stadium/mascots.h"
#include "stadium/ride_scene.h"
#include "stadium/shots.h"
#include "stadium/skin.h"
#include "stadium/board.h"
#include "stadium/coverage.h"
#include "stadium/handset.h"

#include "billboard.h"
#include "saturn_board.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// MARK: Art

unsigned char *fe_read_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *data = malloc(n > 0 ? (size_t)n : 1);
    *size = n > 0 ? fread(data, 1, (size_t)n, f) : 0;
    fclose(f);
    return data;
}

float fe_to_srgb(float linear) { return linear <= 0.0031308f ? 12.92f * linear : 1.055f * powf(linear, 1 / 2.4f) - 0.055f; }

static sc_v3f quat_rotate(const float q[4], sc_v3f v) {
    sc_v3f u = {q[0], q[1], q[2]};
    float w = q[3];
    sc_v3f t = {2 * (u.y * v.z - u.z * v.y), 2 * (u.z * v.x - u.x * v.z), 2 * (u.x * v.y - u.y * v.x)};
    return sc_v3f_make(v.x + w * t.x + (u.y * t.z - u.z * t.y), v.y + w * t.y + (u.z * t.x - u.x * t.z), v.z + w * t.z + (u.x * t.y - u.y * t.x));
}

/// A node's own transform as a frame: translation, then rotation, then scale.
sc_frame fe_node_frame(const sc_json *node) {
    float t[3] = {0, 0, 0}, r[4] = {0, 0, 0, 1}, s[3] = {1, 1, 1};
    const sc_json *tj = sc_json_get(node, "translation"), *rj = sc_json_get(node, "rotation"), *sj = sc_json_get(node, "scale");
    for (int k = 0; tj && k < 3; k++) {
        t[k] = (float)tj->items[k]->number;
    }
    for (int k = 0; rj && k < 4; k++) {
        r[k] = (float)rj->items[k]->number;
    }
    for (int k = 0; sj && k < 3; k++) {
        s[k] = (float)sj->items[k]->number;
    }
    sc_frame f;
    f.origin = sc_v3f_make(t[0], t[1], t[2]);
    sc_v3f x = quat_rotate(r, sc_v3f_make(1, 0, 0)), y = quat_rotate(r, sc_v3f_make(0, 1, 0)), z = quat_rotate(r, sc_v3f_make(0, 0, 1));
    f.x = sc_v3f_make(x.x * s[0], x.y * s[0], x.z * s[0]);
    f.y = sc_v3f_make(y.x * s[1], y.y * s[1], y.z * s[1]);
    f.z = sc_v3f_make(z.x * s[2], z.y * s[2], z.z * s[2]);
    return f;
}

static bool fail(char *error, size_t size, const char *what, const char *path) {
    snprintf(error, size, "%s: %s", path, what);
    return false;
}

/// Reads one file of art with the engine's own reader and uploads each primitive as a mesh with a colour buffer.
/// The service fitting's measurements are read from a fitting file's root, when asked for.
bool fe_art_load(fe_art *a, const char *dir, const char *name, bool dynamic, fc_fitting *fitting, char *error, size_t size) {
    memset(a, 0, sizeof *a);
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.glb", dir, name);
    size_t n = 0;
    unsigned char *bytes = fe_read_file(path, &n);
    sc_glb_file g;
    char why[256];
    if (!bytes || !sc_glb_read(bytes, n, &g, why, sizeof why)) {
        free(bytes);
        return fail(error, size, bytes ? why : "cannot read it", path);
    }
    const sc_json *profile = sc_json_get(sc_json_get(sc_json_get(g.json, "asset"), "extras"), "profile");
    a->double_sided = profile && strcmp(profile->string, "stadium-glb-1") == 0;
    const sc_json *nodes = sc_json_get(g.json, "nodes"), *meshes = sc_json_get(g.json, "meshes"), *materials = sc_json_get(g.json, "materials");
    int node_count = nodes ? nodes->count : 0;
    int parent[64];
    for (int i = 0; i < 64; i++) {
        parent[i] = -1;
    }
    for (int i = 0; i < node_count && i < 64; i++) {
        const sc_json *children = sc_json_get(nodes->items[i], "children");
        for (int c = 0; children && c < children->count; c++) {
            int k = (int)children->items[c]->integer;
            if (k >= 0 && k < 64) {
                parent[k] = i;
            }
        }
    }
    sc_v3f lo = {1e30f, 1e30f, 1e30f}, hi = {-1e30f, -1e30f, -1e30f};
    bool ok = node_count > 0 && node_count <= 64 && meshes && materials;
    for (int i = 0; ok && i < node_count; i++) {
        const sc_json *mesh = sc_json_get(nodes->items[i], "mesh");
        if (!mesh) {
            continue;
        }
        // The node's place at rest: its own transform within its parents'.
        sc_frame world = fe_node_frame(nodes->items[i]);
        for (int p = parent[i]; p >= 0; p = parent[p]) {
            sc_frame up = fe_node_frame(nodes->items[p]);
            world = sc_frame_compose(&up, &world);
        }
        if (a->node_count < 8) {
            fe_node *nd = &a->nodes[a->node_count++];
            const sc_json *nm = sc_json_get(nodes->items[i], "name");
            snprintf(nd->name, sizeof nd->name, "%s", nm ? nm->string : "");
            nd->first = a->mesh_count;
            nd->count = 0;
        }
        const sc_json *prims = sc_json_get(meshes->items[mesh->integer], "primitives");
        for (int k = 0; ok && k < prims->count; k++) {
            const sc_json *prim = prims->items[k], *attributes = sc_json_get(prim, "attributes");
            const sc_json *material = materials->items[sc_json_get(prim, "material")->integer];
            const sc_json *paint = sc_json_get(material, "name");
            // Outfield supplies the crowns on Field's existing trunks and branches.
            if (a->double_sided && !strcmp(name, "venue") && paint && paint->string && !strcmp(paint->string, "foliageHigh")) {
                continue;
            }
            uint32_t vc = 0, nc = 0, ic = 0;
            float *positions = sc_glb_floats(&g, (int)sc_json_get(attributes, "POSITION")->integer, &vc);
            float *normals = sc_glb_floats(&g, (int)sc_json_get(attributes, "NORMAL")->integer, &nc);
            uint32_t *indices = sc_glb_indices(&g, (int)sc_json_get(prim, "indices")->integer, &ic);
            ok = positions && normals && indices && vc == nc && vc <= 65535 && ic % 3 == 0;
            if (ok) {
                if (a->mesh_count == a->mesh_capacity) {
                    a->mesh_capacity = a->mesh_capacity ? a->mesh_capacity * 2 : 16;
                    a->meshes = realloc(a->meshes, sizeof(fe_mesh) * (size_t)a->mesh_capacity);
                }
                fe_mesh *m = &a->meshes[a->mesh_count++];
                memset(m, 0, sizeof *m);
                const sc_json *base = sc_json_get(sc_json_get(material, "pbrMetallicRoughness"), "baseColorFactor");
                for (int c = 0; c < 3; c++) {
                    m->srgb[c] = fe_to_srgb(base ? (float)base->items[c]->number : 1);
                }
                m->alpha = base ? (float)base->items[3]->number : 1;
                const sc_json *mode = sc_json_get(material, "alphaMode");
                m->alpha = mode && strcmp(mode->string, "BLEND") == 0 ? m->alpha : 1;
                m->unlit = sc_json_get(sc_json_get(material, "extensions"), "KHR_materials_unlit") != NULL;
                Mesh *r = &m->mesh;
                r->vertexCount = (int)vc;
                r->triangleCount = (int)(ic / 3);
                r->vertices = MemAlloc(sizeof(float) * 3 * vc);
                r->normals = MemAlloc(sizeof(float) * 3 * vc);
                r->colors = MemAlloc(4 * vc);
                r->indices = MemAlloc(sizeof(unsigned short) * ic);
                for (uint32_t v = 0; v < vc; v++) {
                    sc_v3f q = sc_frame_point(&world, sc_v3f_make(positions[3 * v], positions[3 * v + 1], positions[3 * v + 2]));
                    sc_v3f o = sc_frame_point(&world, sc_v3f_make(0, 0, 0));
                    sc_v3f d = sc_frame_point(&world, sc_v3f_make(normals[3 * v], normals[3 * v + 1], normals[3 * v + 2]));
                    sc_v3f nn = {d.x - o.x, d.y - o.y, d.z - o.z};
                    float l = sqrtf(nn.x * nn.x + nn.y * nn.y + nn.z * nn.z);
                    r->vertices[3 * v] = q.x, r->vertices[3 * v + 1] = q.y, r->vertices[3 * v + 2] = q.z;
                    r->normals[3 * v] = nn.x / l, r->normals[3 * v + 1] = nn.y / l, r->normals[3 * v + 2] = nn.z / l;
                    lo = sc_v3f_make(fminf(lo.x, q.x), fminf(lo.y, q.y), fminf(lo.z, q.z));
                    hi = sc_v3f_make(fmaxf(hi.x, q.x), fmaxf(hi.y, q.y), fmaxf(hi.z, q.z));
                }
                memset(r->colors, 255, 4 * vc);
                for (uint32_t t = 0; t < ic; t++) {
                    r->indices[t] = (unsigned short)indices[t];
                }
                UploadMesh(r, dynamic);
                a->nodes[a->node_count - 1].count++;
            }
            free(positions), free(normals), free(indices);
        }
    }
    a->extent = hi.x >= lo.x ? fmaxf(fmaxf(hi.x - lo.x, hi.y - lo.y), hi.z - lo.z) : 0;
    if (ok && fitting) {
        const sc_json *t = sc_json_get(sc_json_get(nodes->items[0], "extras"), "fitting");
        ok = t && sc_json_get(t, "stage") && sc_json_get(t, "radius");
        if (ok) {
            memset(fitting, 0, sizeof *fitting);
            fitting->turret = (float)sc_json_get(t, "turret")->number;
            fitting->race = (float)sc_json_get(t, "race")->number;
            fitting->lower = (float)sc_json_get(t, "lower")->number;
            fitting->upper = (float)sc_json_get(t, "upper")->number;
            for (int k = 0; k < 3; k++) {
                fitting->stage[k] = (float)sc_json_get(t, "stage")->items[k]->number;
                fitting->radius[k] = (float)sc_json_get(t, "radius")->items[k]->number;
            }
        }
    }
    sc_glb_file_free(&g);
    free(bytes);
    a->loaded = ok;
    return ok ? true : fail(error, size, "not art this front end reads", path);
}

void fe_art_unload(fe_art *a) {
    for (int i = 0; i < a->mesh_count; i++) {
        UnloadMesh(a->meshes[i].mesh);
    }
    free(a->meshes);
    memset(a, 0, sizeof *a);
}

/// A mesh's colours for a light given in its own frame (unit, toward the sun) and an opacity: the paint times ambient
/// plus the sun, unless unlit.
void fe_light_mesh(fe_mesh *m, sc_v3f l, float opacity, bool two_sided) {
    if (m->lit_valid && m->lit[0] == l.x && m->lit[1] == l.y && m->lit[2] == l.z && m->lit_opacity == opacity) {
        return;
    }
    Mesh *r = &m->mesh;
    unsigned char alpha = (unsigned char)fminf(255, m->alpha * opacity * 255 + 0.5f);
    for (int v = 0; v < r->vertexCount; v++) {
        float lit = 1;
        if (!m->unlit) {
            const float *n = r->normals + 3 * v;
            float d = n[0] * l.x + n[1] * l.y + n[2] * l.z;
            lit = fe_diffuse(d, two_sided, m->sky_fill);
        }
        for (int c = 0; c < 3; c++) {
            float value = m->srgb[c] * lit * 255 + 0.5f;
            r->colors[4 * v + c] = (unsigned char)(value > 255 ? 255 : value);
        }
        r->colors[4 * v + 3] = alpha;
    }
    UpdateMeshBuffer(*r, RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, r->colors, r->vertexCount * 4, 0);
    m->lit_valid = true;
    m->lit[0] = l.x, m->lit[1] = l.y, m->lit[2] = l.z;
    m->lit_opacity = opacity;
}

Matrix fe_frame_matrix(const sc_frame *f) {
    Matrix m = {0};
    m.m0 = f->x.x, m.m1 = f->x.y, m.m2 = f->x.z;
    m.m4 = f->y.x, m.m5 = f->y.y, m.m6 = f->y.z;
    m.m8 = f->z.x, m.m9 = f->z.y, m.m10 = f->z.z;
    m.m12 = f->origin.x, m.m13 = f->origin.y, m.m14 = f->origin.z;
    m.m15 = 1;
    return m;
}

/// The sun in a frame's own axes (they are a rotation).
sc_v3f fe_light_in(const sc_frame *f, sc_v3f l) {
    return sc_v3f_make(f->x.x * l.x + f->x.y * l.y + f->x.z * l.z, f->y.x * l.x + f->y.y * l.y + f->y.z * l.z, f->z.x * l.x + f->z.y * l.y + f->z.z * l.z);
}

// MARK: The front end

struct sc_frontend {
    bool constructed;
    /// Toward the package's sun, in the scene.
    sc_v3f sun;
    fe_daylight *day;
    fe_field *field;
    sc_draw_stats stats;
    fe_art venue, board, clouds, outfield, board_trim, terrace, grounds, body, detail, wheel, turret, barrel, turntable, strut[3], flame, whaley;
    sc_cart_look look;
    /// The constructed car's longest extent, the size its fine paint is judged by.
    float cart_length;
    sc_detail_switch detail_switch;
    uint64_t detail_game;
    fe_screen *screen;
    RenderTexture2D face;
    /// The face's picture as the canvas paints it (stadium/shots.h), its bytes and the texture they go up in.
    sc_canvas canvas, mound;
    unsigned char *canvas_bytes;
    Texture2D canvas_texture;
    whaley_painter *painter;
    bool showing_game, direct_board;
    sc_shot shot;
    /// The board's detail switches between frames (FeedDetail, the session's in StadiumKit).
    sc_feed_detail feed_detail;
    Material material;
    /// The people, their supports and props (people.c); NULL for a package without people.
    fe_people *people;
    /// The turf's wear (wear.c).
    fe_wear *wear;
    fe_billboard billboard;
    /// The package's name as the menu shows it, and VoiceOver's caption (overlays.c).
    char package_name[32];
    fe_caption caption;
    /// The fan's phone (stadium/handset.h): the placeholder on its screen, the canvas of the view it is painted on with
    /// a scratch layer, the block last painted and what it was painted for, and the texture it goes up in.
    Image phone_picture;
    sc_canvas phone_canvas, phone_layer;
    unsigned char *phone_bytes;
    Texture2D phone_texture;
    sc_canvas_block phone_block;
    bool phone_painted;
    double phone_key[13];
};

sc_frontend_options sc_frontend_options_default(void) {
    sc_frontend_options o = {.pixel_scale = 1, .safe_top = 0, .reduced_motion = false, .show_tally = false, .appearance_next = NULL, .show_captions = false};
    return o;
}

bool sc_frontend_constructed(const sc_frontend *f) { return f->constructed; }

fe_billboard *fe_frontend_billboard(sc_frontend *f) { return &f->billboard; }

const sc_cast_package *fe_frontend_cast(const sc_frontend *f) { return f->people ? fe_people_package(f->people) : NULL; }

static sc_v3f sun_from(sc_v3f from) {
    // Toward the sun: from the field's centre (stadium (0, 0, 45)) to where it shines from (StadiumScene.mirrorDaylight).
    sc_v3f at = sc_scene_xyz(0, 0, 45);
    sc_v3f d = {from.x - at.x, from.y - at.y, from.z - at.z};
    float l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
    return sc_v3f_make(d.x / l, d.y / l, d.z / l);
}

// Only the reference and Shapes paths need the full-sized canvases and render target.
static bool reference_face(sc_frontend *f) {
    const int face_w = (int)SC_CREW_W, face_h = (int)SC_CREW_H;
    f->face = LoadRenderTexture(face_w, face_h);
    if (!f->face.id) return false;
    SetTextureFilter(f->face.texture, TEXTURE_FILTER_BILINEAR);
    sc_shot_init(&f->shot);
    sc_feed_detail_init(&f->feed_detail);
    f->canvas_bytes = malloc((size_t)face_w * (size_t)face_h * 4);
    if (!sc_canvas_init(&f->canvas, face_w, face_h) || !sc_canvas_init(&f->mound, face_w, face_h) || !f->canvas_bytes) {
        return false;
    }
    Image blank = GenImageColor(face_w, face_h, BLANK);
    if (!blank.data) return false;
    f->canvas_texture = LoadTextureFromImage(blank);
    UnloadImage(blank);
    if (!f->canvas_texture.id) return false;
    SetTextureFilter(f->canvas_texture, TEXTURE_FILTER_POINT);
    return true;
}

sc_frontend *sc_frontend_load(const char *package_dir, const char *mascots_dir, char *error, size_t size) {
    sc_frontend *f = calloc(1, sizeof *f);
    bool ok = fe_art_load(&f->venue, package_dir, "venue", false, NULL, error, size) && fe_art_load(&f->board, package_dir, "board", false, NULL, error, size) &&
              fe_art_load(&f->body, package_dir, "cart-body", true, NULL, error, size) && fe_art_load(&f->wheel, package_dir, "cart-wheel", true, NULL, error, size) &&
              fe_art_load(&f->turret, package_dir, "cart-turret", true, NULL, error, size) &&
              fe_art_load(&f->barrel, package_dir, "cart-barrel", true, NULL, error, size) && fe_art_load(&f->flame, mascots_dir, "flame", true, NULL, error, size) &&
              fe_art_load(&f->whaley, mascots_dir, "whaley", true, NULL, error, size);
    if (!ok) {
        sc_frontend_unload(f);
        return NULL;
    }
    fe_billboard_load(&f->billboard, TextFormat("%s/../billboard", mascots_dir));
    // Field r2 draws its venue, cart and props with the library (a stadium-glb-1 venue); Revision 1 packages do not.
    f->constructed = f->venue.double_sided;
    if (f->constructed) {
        static const char *const struts[3] = {"cart-strut-lower", "cart-strut-middle", "cart-strut-upper"};
        ok = fe_art_load(&f->clouds, package_dir, "clouds", false, NULL, error, size) &&
             fe_art_load(&f->outfield, package_dir, "outfield", false, NULL, error, size) &&
             fe_art_load(&f->board_trim, package_dir, "board-trim", false, NULL, error, size) &&
             fe_art_load(&f->terrace, package_dir, "terrace", false, NULL, error, size) &&
             fe_art_load(&f->grounds, package_dir, "grounds", false, NULL, error, size) &&
             fe_art_load(&f->detail, package_dir, "cart-detail", true, NULL, error, size) &&
             fe_art_load(&f->turntable, package_dir, "cart-turntable", true, &f->look.fitting, error, size);
        for (int k = 0; ok && k < 3; k++) {
            ok = fe_art_load(&f->strut[k], package_dir, struts[k], true, NULL, error, size);
        }
        if (!ok) {
            sc_frontend_unload(f);
            return NULL;
        }
        fe_art *ride[] = {&f->body, &f->detail, &f->wheel, &f->turret, &f->barrel, &f->turntable,
                          &f->strut[0], &f->strut[1], &f->strut[2], &f->flame, &f->whaley};
        f->field = fe_field_load(ride, &f->billboard);
        if (!f->field) {
            snprintf(error, size, "cannot load Field's budgeted models or Whaley exceeds the triangle budget");
            sc_frontend_unload(f);
            return NULL;
        }
        for (size_t i = 0; i < sizeof ride / sizeof ride[0]; i++) {
            for (int k = 0; k < ride[i]->mesh_count; k++) {
                ride[i]->meshes[k].sky_fill = true;
            }
        }
    }
    f->look.constructed = f->constructed;
    f->cart_length = fmaxf(0.5f, f->body.extent);
    f->sun = f->constructed ? sun_from(sc_scene_xyz(62, 118, 112)) : sun_from(sc_scene_xyz(40, 90, -30));
    if (f->constructed) {
        f->day = fe_daylight_make(f->sun, &f->venue, &f->board);
    }
    // The static art is lit once, in the scene.
    fe_art *statics[] = {&f->venue, &f->board, &f->clouds, &f->outfield, &f->board_trim, &f->terrace, &f->grounds};
    for (size_t i = 0; i < sizeof statics / sizeof statics[0]; i++) {
        for (int k = 0; k < statics[i]->mesh_count; k++) {
            fe_light_mesh(&statics[i]->meshes[k], f->sun, 1, statics[i]->double_sided);
            if (statics[i] == &f->venue || statics[i] == &f->grounds || statics[i] == &f->terrace) {
                fe_shade_mesh(f->day, &statics[i]->meshes[k].mesh);
            }
        }
    }
    f->people = fe_people_load(package_dir, f->constructed, f->day, error, size);
    if (!f->people) {
        sc_frontend_unload(f);
        return NULL;
    }
    f->wear = fe_wear_load(package_dir, f->constructed, f->day, error, size);
    if (!f->wear) {
        sc_frontend_unload(f);
        return NULL;
    }
    // The package's folder is named after its id (Whale-Clooney/Assets/<id>).
    const char *base = strrchr(package_dir, '/');
    base = base && base[1] ? base + 1 : package_dir;
    snprintf(f->package_name, sizeof f->package_name, "%s", sc_skin_display_name(base));
    if (f->field) {
        f->screen = fe_screen_load();
        f->direct_board = true;
    }
    f->painter = whaley_painter_create(fe_whaley_resources(GetDirectoryPath(mascots_dir)));
    if (!f->painter || (f->field ? !f->screen : !reference_face(f))) {
        snprintf(error, size, "cannot allocate the board's face");
        sc_frontend_unload(f);
        return NULL;
    }
    f->material = LoadMaterialDefault();
    // The phone keeps its own construction sign.
    char picture[1024];
    snprintf(picture, sizeof picture, "%s/../phone/screen.png", mascots_dir);
    if (FileExists(picture)) {
        f->phone_picture = LoadImage(picture);
        if (f->phone_picture.data) {
            ImageFormat(&f->phone_picture, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        }
    }
    return f;
}

void sc_frontend_unload(sc_frontend *f) {
    if (!f) {
        return;
    }
    whaley_painter_destroy(f->painter);
    fe_screen_unload(f->screen);
    fe_field_unload(f->field);
    fe_art *all[] = {&f->venue, &f->board, &f->clouds, &f->outfield, &f->board_trim, &f->terrace, &f->grounds,
                     &f->body, &f->detail, &f->wheel, &f->turret,
                     &f->barrel, &f->turntable, &f->strut[0], &f->strut[1], &f->strut[2], &f->flame, &f->whaley};
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) {
        fe_art_unload(all[i]);
    }
    fe_people_unload(f->people);
    fe_wear_unload(f->wear);
    fe_billboard_unload(&f->billboard);
    free(f->day);
    if (f->face.id) {
        UnloadRenderTexture(f->face);
    }
    if (f->canvas_texture.id) {
        UnloadTexture(f->canvas_texture);
    }
    sc_canvas_free(&f->canvas);
    sc_canvas_free(&f->mound);
    free(f->canvas_bytes);
    if (f->phone_picture.data) {
        UnloadImage(f->phone_picture);
    }
    if (f->phone_texture.id) {
        UnloadTexture(f->phone_texture);
    }
    sc_canvas_free(&f->phone_canvas);
    sc_canvas_free(&f->phone_layer);
    free(f->phone_bytes);
    sc_shot_free(&f->shot);
    if (f->material.maps) {
        UnloadMaterial(f->material);
    }
    free(f);
}

/// Draws a node's meshes (or the whole art for node -1) in a frame: the opaque ones on pass 0, the translucent ones
/// (glass, or everything while faded) on pass 1.
void fe_draw_art(fe_art *a, int node, const sc_frame *frame, float opacity, int pass, sc_v3f sun, Material material) {
    if (!a->loaded) {
        return;
    }
    int first = node < 0 ? 0 : a->nodes[node].first, count = node < 0 ? a->mesh_count : a->nodes[node].count;
    sc_v3f l = frame ? fe_light_in(frame, sun) : sun;
    Matrix m = frame ? fe_frame_matrix(frame) : MatrixIdentity();
    if (a->double_sided) {
        rlDisableBackfaceCulling();
    } else {
        rlEnableBackfaceCulling();
    }
    for (int k = first; k < first + count; k++) {
        fe_mesh *mesh = &a->meshes[k];
        bool translucent = mesh->alpha * opacity < 1;
        if (translucent != (pass == 1)) {
            continue;
        }
        if (frame) {
            fe_light_mesh(mesh, l, opacity, a->double_sided);
        }
        DrawMesh(mesh->mesh, material, m);
    }
    rlEnableBackfaceCulling();
}

static void draw_art(sc_frontend *f, fe_art *a, int node, const sc_frame *frame, float opacity, int pass) {
    fe_draw_art(a, node, frame, opacity, pass, f->sun, f->material);
}

static fe_art *piece_art(sc_frontend *f, int piece, int *node) {
    *node = -1;
    switch (piece) {
    case SC_PIECE_BODY:
        return &f->body;
    case SC_PIECE_DETAIL:
        return &f->detail;
    case SC_PIECE_WHEEL:
        return &f->wheel;
    case SC_PIECE_TURRET:
        return &f->turret;
    case SC_PIECE_BARREL:
        return &f->barrel;
    case SC_PIECE_TURNTABLE:
        return &f->turntable;
    case SC_PIECE_STRUT_LOWER:
    case SC_PIECE_STRUT_MIDDLE:
    case SC_PIECE_STRUT_UPPER:
        return &f->strut[piece - SC_PIECE_STRUT_LOWER];
    case SC_PIECE_FLAME:
        return &f->flame;
    default:
        // Whaley's nodes: his body, the fins, the tail and the eyes, as whaley.glb orders them.
        *node = piece == SC_PIECE_WHALEY ? 0 : piece == SC_PIECE_WHALEY_FIN_LEFT ? 1 : piece == SC_PIECE_WHALEY_FIN_RIGHT ? 2 : piece == SC_PIECE_WHALEY_TAIL ? 3
                : piece == SC_PIECE_WHALEY_EYES_LEFT                                                                       ? 4
                                                                                                                            : 5;
        return &f->whaley;
    }
}

// MARK: The board's face

static Color paint(float r, float g, float b, float a) {
    Color c = {(unsigned char)(r * 255 + 0.5f), (unsigned char)(g * 255 + 0.5f), (unsigned char)(b * 255 + 0.5f), (unsigned char)(fminf(1, fmaxf(0, a)) * 255 + 0.5f)};
    return c;
}

const char *fe_whaley_resources(const char *assets) {
    // A distribution can stage the board next to the field and shapes packages. The web page and the app for a Mac always
    // do, and are built with no other place to look.
#if defined(SC_WHALEY_ASSETS)
    if (!FileExists(TextFormat("%s/whaley/level1.png", assets))) return SC_WHALEY_ASSETS;
#endif
    return TextFormat("%s/whaley", assets);
}

void sc_frontend_prepare(sc_frontend *f, const sc_session *s, const sc_frontend_options *o) {
    whaley_look_set_reduced_motion(s->jumbotron->look, o->reduced_motion);
    if (f->field && !o->reference_geometry) {
        f->direct_board = true;
        fe_screen_prepare(f->screen, fe_field_roster(f->field), f->people, s, f->painter, o->reduced_motion);
        return;
    }
    if (f->direct_board) {
        // A caller may change geometry on a loaded Field package.
        if (!f->canvas_texture.id && (f->face.id || !reference_face(f))) return;
        f->direct_board = false;
    }
    const sc_snapshot *snap = &s->snapshot;
    bool has_result;
    sc_alarm_result result;
    int shows = sc_ride_jumbotron(snap, &s->parameters, &has_result, &result);
    const sc_people *people = fe_people_cast_for(f->people, s);
    sc_board_overlays overlays = sc_ride_board_overlays(snap, &s->parameters);
    const char *call = sc_board_split_call(snap, &s->parameters, shows);
    int fan = call ? sc_rule_fan(s) : -1;
    f->showing_game = shows == SC_BOARD_WHALEY && !call && !s->reader.active;
    bool drawn = false;
    sc_coverage_context c = {{people, &s->presenter, &s->parameters, o->reduced_motion}, fe_people_field(f->people), &f->feed_detail};
    if (people && s->reader.active) {
        drawn = sc_fan_shot(&c.shot, snap, &f->shot);
    } else if (people && fan >= 0) {
        drawn = sc_question_fan_shot(&c.shot, snap, fan, &f->shot);
    } else if (!f->showing_game && people) {
        switch (shows) {
        case SC_BOARD_CREW: drawn = sc_crew_shot(&c.shot, snap, &f->shot); break;
        case SC_BOARD_BALL:
        case SC_BOARD_PITCHER:
        case SC_BOARD_FAN: drawn = sc_live_shot(&c, snap, &f->shot); break;
        default:
            sc_infield_shot(&c, snap, &f->shot);
            drawn = true;
            break;
        }
    }
    if (call && !drawn) {
        sc_infield_shot(&c, snap, &f->shot);
        drawn = true;
    }
    if (f->showing_game) {
        whaley_painter_render(f->painter, f->face, s->jumbotron->game, s->jumbotron->look);
        if (!overlays.has_result && !overlays.caption && !overlays.badge) return;
        sc_canvas_clear(&f->canvas, sc_rgba_make(0, 0, 0, 0));
    } else if (drawn) {
        sc_shot_draw(&f->shot, &f->canvas);
    } else {
        sc_canvas_clear(&f->canvas, sc_rgba_make(0, 0, 0, 0));
    }
    // The result strip, home badge and call caption stay above the programme.
    const sc_board_looks *looks = &fe_people_package(f->people)->board;
    if ((!call || shows == SC_BOARD_CREW) && !s->reader.active) {
        sc_board_overlays_draw(&f->canvas, &overlays, shows, looks);
    }
    if (call) {
        // Reuse the shot storage once the fan is painted. Leave the primary feed's detail switches alone.
        c.feed_detail = NULL;
        sc_pitcher_shot(&c, snap, &f->shot);
        sc_shot_draw(&f->shot, &f->mound);
        sc_board_split_draw(&f->canvas, &f->mound, call);
    }
    sc_canvas_bytes(&f->canvas, true, f->canvas_bytes);
    UpdateTexture(f->canvas_texture, f->canvas_bytes);
    BeginTextureMode(f->face);
    if (!f->showing_game) ClearBackground(BLANK);
    // The canvas's premultiplied pixels over the programme, so the face keeps its own opacity.
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    DrawTexture(f->canvas_texture, 0, 0, WHITE);
    EndBlendMode();
    EndTextureMode();
}

// MARK: The overlays

/// SwiftUI's system colours the aiming film turns through.
static const float film[8][3] = {{1, 0.176f, 0.333f}, {1, 0.584f, 0},          {1, 0.8f, 0},        {0.204f, 0.78f, 0.349f},
                                 {0.196f, 0.678f, 0.902f}, {0, 0.478f, 1}, {0.686f, 0.322f, 0.871f}, {1, 0.176f, 0.333f}};

static Color film_at(float t, float alpha) {
    t -= floorf(t);
    float x = t * 7;
    int i = (int)x;
    i = i > 6 ? 6 : i;
    float u = x - (float)i;
    return paint(film[i][0] + (film[i + 1][0] - film[i][0]) * u, film[i][1] + (film[i + 1][1] - film[i][1]) * u, film[i][2] + (film[i + 1][2] - film[i][2]) * u,
                 alpha);
}

static Vector2 at(double x, double y, float scale) { return (Vector2){(float)x * scale, (float)y * scale}; }

/// BubblesOverlay: each bubble's film, its aiming ring and lock, its shine, the final use's broken ring, and the pops.
static void draw_bubbles(const sc_session *s, const sc_frontend_options *o) {
    const sc_snapshot *snap = &s->snapshot;
    sc_picture_map map = sc_session_map(s);
    sc_bubble_mark marks[128];
    int n = sc_ride_bubbles(snap, &s->parameters, &map, marks, 128);
    double glow = sc_ride_film_glow(s->film_phase);
    // Hidden while the camera leaves the ride's picture, where their coordinates are defined.
    float shown = (float)(1 - sc_ride_interlude_share(snap, &s->parameters));
    float k = o->pixel_scale;
    if (shown <= 0) {
        return;
    }
    for (int i = 0; i < n; i++) {
        const sc_bubble_mark *m = &marks[i];
        float r = (float)m->radius * k;
        Vector2 c = at(m->x, m->y, k);
        float tint[3] = {0.72f, 0.48f, 1};
        if (m->tint == 1) {
            tint[0] = 1, tint[1] = 0.32f, tint[2] = 0.36f;
        }
        DrawCircleV(c, r, paint(tint[0], tint[1], tint[2], (m->held ? 0.22f : 0.18f) * shown));
        if (m->has_aim) {
            sc_ring_style style = sc_ride_ring_style(m->aim, m->locked, glow, o->reduced_motion);
            float w = (float)style.width * k;
            float turn = (float)fmod((double)snap->tick * style.turn, 360.0);
            for (int a = 0; a < 72; a++) {
                float from = (float)a * 5, to = from + 5;
                DrawRing(c, fmaxf(0, r - w), r, from, to, 2, film_at((from + 2.5f - turn) / 360, shown));
            }
            DrawCircleV(c, r, paint(1, 1, 1, (float)(0.06 + 0.12 * style.level * m->aim) * shown));
            if (m->locked) {
                Color white = paint(1, 1, 1, 0.9f * shown);
                DrawLineEx((Vector2){c.x - r * 0.35f, c.y}, (Vector2){c.x + r * 0.35f, c.y}, 1.5f * k, white);
                DrawLineEx((Vector2){c.x, c.y - r * 0.35f}, (Vector2){c.x, c.y + r * 0.35f}, 1.5f * k, white);
            }
        } else {
            float w = (m->held ? 3 : 2) * k;
            DrawRing(c, r - w / 2, r + w / 2, 0, 360, 48, paint(tint[0], tint[1], tint[2], (m->frozen ? 0.95f : 0.6f) * shown));
        }
        DrawEllipseV((Vector2){c.x - r * 0.34f, c.y - r * 0.48f}, r * 0.21f, r * 0.14f, paint(1, 1, 1, 0.55f * shown));
        if (m->final_use) {
            // The last use in shape as well as colour: a broken ring, light over dark.
            double xs[49], ys[49];
            sc_ride_final_use_points(m->x, m->y, m->radius * SC_FINAL_USE_RING, 48, xs, ys);
            Vector2 points[49];
            for (int p = 0; p < 49; p++) {
                points[p] = at(xs[p], ys[p], k);
            }
            float line = fminf(3, fmaxf(1.5f, (float)m->radius * 0.045f)) * k;
            Color dark = paint(0, 0, 0, 0.45f * shown), light = paint(1, 1, 1, 0.9f * shown);
            DrawSplineLinear(points, 49, line + 1.5f * k, dark);
            DrawCircleV(points[0], (line + 1.5f * k) / 2, dark);
            DrawCircleV(points[48], (line + 1.5f * k) / 2, dark);
            DrawSplineLinear(points, 49, line, light);
            DrawCircleV(points[0], line / 2, light);
            DrawCircleV(points[48], line / 2, light);
        }
    }
    for (int i = 0; i < s->pop_count; i++) {
        const sc_pop *pop = &s->pops[i];
        float age = (float)(snap->tick - pop->tick) / 12;
        float r = (float)pop->radius * (1 + 0.7f * age) * k;
        DrawRing(at(pop->x, pop->y, k), r - 1 * k, r + 1 * k, 0, 360, 48, paint(1, 1, 1, fmaxf(0, 0.8f - age) * shown));
    }
}

/// TopBar and RideTempo: the beat's light and the tempo in a capsule at the top left.
static void draw_top_bar(const sc_session *s, const sc_frontend_options *o, const char *package_name) {
    float k = o->pixel_scale;
    Font font = GetFontDefault();
    char text[32];
    snprintf(text, sizeof text, "%d bpm", (int)round(sc_fixed_to_double(s->snapshot.ride.tempo)));
    float size = 20 * k, spacing = 2 * k;
    Vector2 m = MeasureTextEx(font, text, size, spacing);
    float x = 10 * k, y = (4 + o->safe_top) * k, h = m.y + 16 * k, w = 14 * k + 9 * k + 6 * k + m.x + 14 * k;
    DrawRectangleRounded((Rectangle){x, y, w, h}, 1, 16, paint(0, 0, 0, 0.55f));
    DrawCircleV((Vector2){x + 14 * k + 4.5f * k, y + h / 2}, 4.5f * k, paint(1, 0.8f, 0, (float)(0.25 + 0.75 * sc_ride_beat_glow(&s->snapshot))));
    DrawTextEx(font, text, (Vector2){x + 14 * k + 9 * k + 6 * k, y + 8 * k}, size, spacing, WHITE);
    if (o->show_tally) {
        fe_draw_menu(s, o, x, y + h + 6 * k, package_name);
    }
}

/// InterludeOverlay: the fan's phone over the ride, painted on the CPU (stadium/handset.h) when it changes and drawn
/// over the bubbles.
static bool phone_canvas_for(sc_frontend *f, int w, int h) {
    if (f->phone_canvas.w == w && f->phone_canvas.h == h && f->phone_texture.id) {
        return true;
    }
    sc_canvas_free(&f->phone_canvas);
    sc_canvas_free(&f->phone_layer);
    free(f->phone_bytes);
    f->phone_bytes = NULL;
    if (f->phone_texture.id) {
        UnloadTexture(f->phone_texture);
        f->phone_texture.id = 0;
    }
    f->phone_painted = false;
    f->phone_block = (sc_canvas_block){0, 0, 0, 0};
    if (!sc_canvas_init(&f->phone_canvas, w, h) || !sc_canvas_init(&f->phone_layer, w, h)) {
        sc_canvas_free(&f->phone_canvas);
        sc_canvas_free(&f->phone_layer);
        return false;
    }
    f->phone_bytes = malloc((size_t)w * (size_t)h * 4);
    if (!f->phone_bytes) {
        sc_canvas_free(&f->phone_canvas);
        sc_canvas_free(&f->phone_layer);
        return false;
    }
    Image blank = GenImageColor(w, h, BLANK);
    f->phone_texture = LoadTextureFromImage(blank);
    UnloadImage(blank);
    SetTextureFilter(f->phone_texture, TEXTURE_FILTER_POINT);
    return true;
}

static void draw_phone(sc_frontend *f, const sc_session *s, const sc_frontend_options *o) {
    sc_phone_overlay overlay;
    sc_phone_overlay_make(s, &overlay);
    if (!overlay.shown) {
        return;
    }
    float k = o->pixel_scale;
    int w = (int)ceilf(s->view_w * k), h = (int)ceilf(s->view_h * k);
    if (w <= 0 || h <= 0 || !phone_canvas_for(f, w, h)) {
        return;
    }
    // The page can scroll even when the user is not moving the finger (wheel and keyboard).
    const sc_throw_status *play = &s->snapshot.ride.last_throw;
    double key[] = {overlay.offset, overlay.hands.tip.x, overlay.hands.tip.y, overlay.hands.pressed, overlay.hands_shown, (double)k,
                    overlay.frame.screen_w, overlay.frame.screen_h, s->reader.active, s->reader.scroll, play->outcome, play->how, play->who};
    _Static_assert(sizeof key == sizeof f->phone_key, "phone image cache must include the full key");
    if (!f->phone_painted || memcmp(key, f->phone_key, sizeof key) != 0) {
        sc_canvas_block old = f->phone_block;
        sc_canvas_clear_block(&f->phone_canvas, old);
        Image screen = s->reader.active ? fe_rule_screen(s, &overlay) : f->phone_picture;
        sc_phone_picture picture = {screen.data, screen.width, screen.height};
        f->phone_block = sc_phone_overlay_draw(&f->phone_canvas, &f->phone_layer, &overlay, screen.data ? &picture : NULL, k);
        if (s->reader.active && screen.data) {
            UnloadImage(screen);
        }
        sc_canvas_block both = f->phone_painted ? sc_canvas_block_union(old, f->phone_block) : (sc_canvas_block){0, 0, w, h};
        if (both.x1 > both.x0 && both.y1 > both.y0) {
            // Straight alpha, which raylib's software renderer composites as the GPU does: it leaves blend modes to
            // OpenGL, so a premultiplied texture would come out darker there wherever it is see-through.
            sc_canvas_block_bytes(&f->phone_canvas, both, false, f->phone_bytes);
            UpdateTextureRec(f->phone_texture, (Rectangle){(float)both.x0, (float)both.y0, (float)(both.x1 - both.x0), (float)(both.y1 - both.y0)}, f->phone_bytes);
        }
        memcpy(f->phone_key, key, sizeof key);
        f->phone_painted = true;
    }
    DrawTexture(f->phone_texture, 0, 0, WHITE);
}

// MARK: The frame

static void field_sky(float fov, sc_v3f forward, sc_v3f up) {
    // A level horizon follows the camera pitch through the turn into the stands.
    float slope = tanf(fov * DEG2RAD * 0.5f);
    int h = GetScreenHeight();
    float horizon = 0.5f + forward.y / (2 * slope * fmaxf(up.y, 0.001f));
    int bottom = (int)roundf(fminf(2, fmaxf(0, horizon)) * h);
    int top = bottom - (int)roundf(0.27f * h / slope);
    Color haze = {238, 247, 230, 255}, blue = {59, 159, 219, 255};
    ClearBackground(haze);
    if (top > 0) {
        DrawRectangle(0, 0, GetScreenWidth(), top, blue);
    }
    DrawRectangleGradientV(0, top, GetScreenWidth(), bottom - top, blue, haze);
}

/// The cart's broad shadow follows the sun. Each smaller contact patch follows its own hub and
/// weakens on lift. These are transient lighting only, independent of the persistent wear grid.
static void cart_shadow(const sc_cart_pose *pose, const sc_bullpen_cart_parameters *cart, sc_v3f sun, float opacity, const fe_daylight *day) {
    float side = (float)sc_fixed_to_double(cart->wheel_side);
    float axle = (float)sc_fixed_to_double(cart->wheel_height);
    float length = (float)(sc_fixed_to_double(cart->wheel_front) + sc_fixed_to_double(cart->wheel_back));
    sc_v3f at = pose->body;
    at.x -= sun.x * at.y / sun.y;
    at.z -= sun.z * at.y / sun.y;
    at.y = 0.026f;
    float shade = fe_shade_at(day, (float[]){at.x, at.y, at.z});
    fe_shadow(at, pose->right, pose->aft, side + 0.56f, 0.5f * length + 1.00f, (0.72f - 0.27f * shade) * opacity);
    for (int k = 0; k < 4; k++) {
        at = pose->wheels[k];
        float lift = fmaxf(at.y - axle, 0);
        at.y = 0.028f;
        fe_shadow(at, pose->right, pose->aft, 0.30f, 0.46f, 0.74f * opacity / (1 + 14 * lift));
    }
}

/// A short burst of air around the bore. The open centre leaves the departing food visible.
static void cannon_pop(sc_frame barrel, int age, float opacity) {
    if (age < 0 || opacity <= 0) {
        return;
    }
    barrel.origin = sc_cart_barrel_tip(&barrel);
    float t = (float)age / SC_DELIVERY_WAVE_DELAY;
    float alpha = opacity * (1 - t * t);
    float start = 0.09f + 0.26f * t, width = 0.034f * (1 - 0.6f * t);
    float z = -0.025f - 0.42f * t;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    rlBegin(RL_QUADS);
    for (int i = 0; i < 8; i++) {
        float angle = (float)M_PI * (i + 0.5f) / 4;
        float x = cosf(angle), y = sinf(angle), length = (i % 2 ? 0.15f : 0.24f) * (1 - 0.6f * t);
        float mid = start + 0.4f * length, tip = start + length;
        sc_v3f rays[] = {{x * start, y * start, z},
                         {x * mid - y * width, y * mid + x * width, z - 0.3f * length},
                         {x * tip, y * tip, z - length},
                         {x * mid + y * width, y * mid - x * width, z - 0.3f * length}};
        rlColor4ub(255, i % 2 ? 209 : 252, i % 2 ? 79 : 221, (unsigned char)(235 * alpha));
        for (int j = 0; j < 4; j++) {
            sc_v3f v = sc_frame_point(&barrel, rays[j]);
            rlVertex3f(v.x, v.y, v.z);
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

/// The billboard beside the baked art, with commands of its own
static void draw_billboard(sc_frontend *f, const sc_session *s, const sc_pinhole *pin) {
    fe_saturn r = fe_saturn_for(*pin, s, f->sun);
    r.left = FE_BILLBOARD_COMMANDS;
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    fe_billboard_draw(&f->billboard, &r, s);
    rlSetTexture(0);
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}

void sc_frontend_draw(sc_frontend *f, const sc_session *s, const sc_frontend_options *o) {
    const sc_snapshot *snap = &s->snapshot;
    const sc_stadium_parameters *p = &s->parameters;
    sc_pinhole pin = sc_session_camera(s);
    sc_v3f forward, right, up;
    sc_pinhole_basis(&pin, &forward, &right, &up);
    if (f->constructed) {
        field_sky(pin.fov_degrees, forward, up);
    } else {
        ClearBackground(BLACK);
    }
    Camera3D camera = {{pin.position.x, pin.position.y, pin.position.z}, {pin.target.x, pin.target.y, pin.target.z}, {up.x, up.y, up.z}, pin.fov_degrees,
                       CAMERA_PERSPECTIVE};
    // The fine paint, from the cart's projected size in physical pixels (StadiumEntities.place).
    float view_pixels = s->view_h * o->pixel_scale;
    sc_cart_pose pose = sc_cart_pose_make(snap, p, &f->look.fitting);
    float distance;
    {
        float dx = pin.position.x - pose.body.x, dy = pin.position.y - pose.body.y, dz = pin.position.z - pose.body.z;
        distance = sqrtf(dx * dx + dy * dy + dz * dz);
    }
    float pixels = sc_detail_pixels(f->cart_length, distance, pin.fov_degrees, view_pixels > 0 ? view_pixels : SC_DETAIL_REFERENCE_PIXELS);
    if (f->detail_game != s->serial) {
        // A new switch for a new game, hidden until the cart is near enough, as StadiumEntities starts it.
        f->detail_switch = sc_detail_switch_make(SC_DETAIL_FINE);
        f->detail_game = s->serial;
    }
    f->look.detail = sc_detail_switch_update(&f->detail_switch, pixels) && f->constructed;
    f->look.reduced_motion = o->reduced_motion;
    sc_cart_placement placed[SC_CART_PLACEMENTS];
    int n = sc_cart_scene(snap, p, &f->look, s->presenter.wheels.roll, s->game.figures, s->game.figure_count, &s->last_flight, placed);
    float opacity = (float)sc_ride_cart_opacity(snap);
    bool budgeted = f->field && !o->reference_geometry;
    f->stats = (sc_draw_stats){0};
    if (!budgeted) {
        fe_people_update(f->people, s, &pin, view_pixels, f->sun, o->reduced_motion);
        fe_wear_update(f->wear, s, f->sun);
    }
    // The grass, clay and wheel tracks are millimetres apart. Reserve depth precision on the open
    // field, keeping the short near plane for the eyes in the stands and close passes by the cart.
    double near_plane = FE_NEAR_PLANE;
    if (f->constructed) {
        float wall = 66 - hypotf(pin.position.x, pin.position.z + 45);
        float clearance = fminf(wall - 1, distance - 3);
        float above = fminf(2, 0.25f * pin.position.y);
        near_plane = fmax(near_plane, fminf(clearance, above));
    }
    rlSetClipPlanes(near_plane, FE_FAR_PLANE);
    BeginMode3D(camera);
    if (budgeted) {
        f->stats = fe_field_draw(f->field, f->people, s, placed, n, opacity, pin, f->sun, f->material, o->reduced_motion);
        fe_screen_stats(f->screen, &f->stats);
    } else {
        if (f->constructed) {
            draw_art(f, &f->clouds, -1, NULL, 1, 0);
            draw_art(f, &f->outfield, -1, NULL, 1, 0);
        }
        for (int pass = 0; pass < 2; pass++) {
            draw_art(f, &f->venue, -1, NULL, 1, pass);
            draw_art(f, &f->board, -1, NULL, 1, pass);
            if (pass == 0) {
                if (f->constructed) {
                    draw_art(f, &f->terrace, -1, NULL, 1, 0);
                    draw_art(f, &f->grounds, -1, NULL, 1, 0);
                }
                fe_wear_draw(f->wear, f->material);
                draw_billboard(f, s, &pin);
                if (f->constructed) {
                    draw_art(f, &f->board_trim, -1, NULL, 1, 0);
                    rlDisableDepthMask();
                    rlBegin(RL_TRIANGLES);
                    cart_shadow(&pose, &p->ride.bullpen_cart, f->sun, opacity, f->day);
                    fe_athlete_shadows(f->people, f->sun);
                    rlEnd();
                    rlDrawRenderBatchActive();
                    rlEnableDepthMask();
                }
                fe_people_draw(f->people, f->sun, f->material);
            }
            for (int i = 0; i < n; i++) {
                int node;
                fe_art *a = piece_art(f, placed[i].piece, &node);
                draw_art(f, a, node, &placed[i].frame, opacity, pass);
                if (pass == 1 && placed[i].piece == SC_PIECE_BARREL && f->constructed && !o->reduced_motion) {
                    cannon_pop(placed[i].frame, sc_cannon_pulse_age(&s->last_flight, snap->tick), opacity);
                }
            }
        }
    }
    // The board's face over the scene: no scene geometry occludes it (ScreenFace), on its corners when they can be drawn.
    sc_v3f corners[4];
    float cx[4], cy[4];
    sc_camera_jumbotron_corners(p, corners);
    if (sc_screen_corners_on_view(corners, &pin, s->view_w, s->view_h, cx, cy)) {
        rlDrawRenderBatchActive();
        rlDisableDepthTest();
        rlDisableBackfaceCulling();
        if (!f->direct_board && f->showing_game) rlDisableColorBlend();
        rlSetTexture(f->direct_board ? fe_screen_texture(f->screen).id : f->face.texture.id);
        rlBegin(RL_QUADS);
        rlColor4ub(255, 255, 255, 255);
        // A render texture's rows run bottom up. The canvas itself is top down.
        int order[4] = {0, 3, 2, 1};
        for (int k = 0; k < 4; k++) {
            int c = order[k];
            float v = c < 2 ? 0 : 1;
            rlTexCoord2f(c == 0 || c == 3 ? 0 : 1, f->direct_board ? v : 1 - v);
            rlVertex3f(corners[c].x, corners[c].y, corners[c].z);
        }
        if (budgeted) {
            f->stats.board = 1;
            f->stats.commands++;
            f->stats.triangles += 2;
        }
        rlEnd();
        rlSetTexture(0);
        rlDrawRenderBatchActive();
        if (!f->direct_board && f->showing_game) rlEnableColorBlend();
        rlEnableBackfaceCulling();
        rlEnableDepthTest();
    }
    EndMode3D();
    fe_billboard_glow(s, o);
    draw_bubbles(s, o);
    draw_phone(f, s, o);
    if (s->reader.active) {
        return;
    }
    draw_top_bar(s, o, f->package_name);
    fe_caption_update(&f->caption, s, o->show_captions);
    if (o->show_captions) {
        fe_caption_draw(&f->caption, s, o);
    } else {
        fe_billboard_caption(s, o);
    }
}

sc_draw_stats sc_frontend_stats(const sc_frontend *f) { return f->stats; }

Image sc_frontend_face(const sc_frontend *f) {
    if (f->direct_board) return fe_screen_face(f->screen);
    if (f->showing_game) return fe_target_image(f->face);
    Image face = GenImageColor(f->canvas.w, f->canvas.h, BLANK);
    sc_canvas_bytes(&f->canvas, false, face.data);
    return face;
}

const char *fe_package_name(const sc_frontend *f) { return f->package_name; }

static Image framebuffer(int w, int h) {
    rlDrawRenderBatchActive();
    if (rlGetVersion() == RL_OPENGL_SOFTWARE) {
        // The software backend reads top-down BGRA, including inside a render texture.
        unsigned char *pixels = MemAlloc((unsigned int)w * (unsigned int)h * 4);
        rlCopyFramebuffer(0, 0, w, h, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, pixels);
        for (int i = 0; i < w * h; i++) {
            unsigned char blue = pixels[4 * i];
            pixels[4 * i] = pixels[4 * i + 2];
            pixels[4 * i + 2] = blue;
            pixels[4 * i + 3] = 255;
        }
        return (Image){pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    }
    return (Image){rlReadScreenPixels(w, h), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
}

Image fe_target_image(RenderTexture2D target) {
    BeginTextureMode(target);
    Image picture = framebuffer(target.texture.width, target.texture.height);
    EndTextureMode();
    return picture;
}

Image sc_frontend_capture(void) {
    if (rlGetVersion() == RL_OPENGL_SOFTWARE) return framebuffer(GetScreenWidth(), GetScreenHeight());
    rlDrawRenderBatchActive();
    return LoadImageFromScreen();
}
