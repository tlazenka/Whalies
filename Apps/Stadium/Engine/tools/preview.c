// stadium-preview: loads the baked assets through raylib's own glTF loader, checks that raylib sees every primitive,
// vertex, triangle and material the files hold, and renders review images: each asset on its own, the venue with its
// board from home plate and from above centre field, and the people. Each person is posed through raylib's own
// skinning (a one-keyframe ModelAnimation of the rig's joint transforms) in the app's poses, and raylib's skinned
// vertices must be the library's body in each pose. Built with raylib's software renderer (PLATFORM=Memory) it needs
// no window or GPU, so it runs in CI.
//
// The places (2c) are drawn as a runtime would draw them, from the files alone: the seating's parameters come from
// seat-chair.glb's extras, each person from its file's, and every part goes where sc_seating_place and
// sc_wheelchair_place put it, through raylib's own matrices, which must agree with the engine's placements.
//
//   stadium-preview ASSET_DIR OUT_DIR [WIDTH HEIGHT]
//
// A Shapes package (stadium-glb-4, milestone 2d) is drawn the same way, from its files: each asset, the venue with its
// board, the venue's sign up close, and (milestone 2e) its people, posed through raylib's skinning on the shared
// skeleton and the hinges, seated on the chairs and in the wheelchairs sc_chair_place and sc_wheelchair_place build for
// them. Both packages' collectibles are drawn as the scene draws them: the body, lit and not, the head turning on its
// pivot with the face and a signal's mouth.
//
// raylib draws a material's base colour without lighting, so the preview shades each vertex itself: the base colour
// back in sRGB, times ambient plus a key light. Field's static art is double-sided, which raylib ignores, so it is
// drawn with culling off and lit on both sides; people, supports and Shapes' art keep culling on, as the app draws
// them. Unlit materials keep their colour.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "stadium/bake.h"
#include "stadium/game.h"
#include "stadium/glb.h"
#include "stadium/people.h"
#include "stadium/places.h"

/// A person file's meshes in raylib's order (nodes in file order, a raylib mesh per primitive): the body (Field's distant
/// body too), then the mouths in signal order; a face file's pupils, then its mouths.
enum { PERSON_MESHES = 8 };

typedef struct preview_paint {
    float srgb[3];
    bool unlit;
} preview_paint;

typedef struct loaded {
    const char *name;
    Model model;
    preview_paint *paints; // per raylib material
    bool person, support;
    /// Back faces culled, as the app draws them: people, supports and Revision 1 art (stadium-glb-4).
    bool culled;
    sc_person who;
    int first[PERSON_MESHES], count[PERSON_MESHES];
    /// Where the collectible's head turns, for a file that turns with it.
    bool turns;
    float pivot[3];
} loaded;

static unsigned char *read_all(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *data = malloc(n > 0 ? (size_t)n : 1);
    *size = fread(data, 1, n > 0 ? (size_t)n : 0, f);
    fclose(f);
    return data;
}

static float to_srgb(float linear) { return linear <= 0.0031308f ? 12.92f * linear : 1.055f * powf(linear, 1 / 2.4f) - 0.055f; }

/// raylib quantizes the linear base colour to bytes. For unlit inks, use the file's full
/// precision through the sRGB conversion, just as the ride does. Round only in shade().
static preview_paint material_paint(const sc_json *material, Color base) {
    preview_paint paint;
    paint.unlit = sc_json_get(sc_json_get(material, "extensions"), "KHR_materials_unlit") != NULL;
    const sc_json *factor = sc_json_get(sc_json_get(material, "pbrMetallicRoughness"), "baseColorFactor");
    bool full = paint.unlit && factor && factor->type == SC_JSON_ARRAY && factor->count == 4;
    const unsigned char bytes[3] = {base.r, base.g, base.b};
    for (int c = 0; c < 3; c++) {
        const sc_json *channel = full ? factor->items[c] : NULL;
        bool valid = channel && channel->type == SC_JSON_NUMBER && channel->number >= 0 && channel->number <= 1;
        paint.srgb[c] = to_srgb(valid ? (float)channel->number : bytes[c] / 255.0f);
    }
    return paint;
}

/// Per-vertex colours: the material's base colour back in sRGB, lit by a key light from above and behind the camera,
/// through the skinned normals when there are any. `sided` lights both faces alike (culling off).
static void shade(loaded *l, Vector3 light, bool sided) {
    Model *m = &l->model;
    for (int i = 0; i < m->meshCount; i++) {
        Mesh *mesh = &m->meshes[i];
        int material = m->meshMaterial[i];
        const preview_paint *paint = &l->paints[material];
        unsigned char alpha = m->materials[material].maps[MATERIAL_MAP_DIFFUSE].color.a;
        const float *normals = mesh->animNormals ? mesh->animNormals : mesh->normals;
        if (!mesh->colors) {
            mesh->colors = malloc((size_t)mesh->vertexCount * 4);
        }
        for (int v = 0; v < mesh->vertexCount; v++) {
            float lit = 1;
            if (!paint->unlit && normals) {
                const float *n = normals + 3 * v;
                float d = n[0] * light.x + n[1] * light.y + n[2] * light.z;
                lit = 0.42f + 0.58f * (sided ? fabsf(d) : fmaxf(0, d));
            }
            for (int c = 0; c < 3; c++) {
                float value = paint->srgb[c] * lit * 255.0f + 0.5f;
                mesh->colors[4 * v + c] = (unsigned char)(value > 255 ? 255 : value);
            }
            mesh->colors[4 * v + 3] = alpha;
        }
    }
}

/// Loads one file with raylib and checks it against the file's own JSON and the manifest's counts.
static bool load(const char *dir, const char *name, const sc_json *entry, loaded *out, int *failures) {
    char path[1024], error[256];
    snprintf(path, sizeof path, "%s/%s", dir, sc_json_get(entry, "file")->string);
    size_t size = 0;
    unsigned char *bytes = read_all(path, &size);
    sc_glb_file f;
    if (!bytes || !sc_glb_read(bytes, size, &f, error, sizeof error)) {
        fprintf(stderr, "FAIL %s: cannot read: %s\n", path, bytes ? error : "no file");
        free(bytes);
        ++*failures;
        return false;
    }
    const sc_json *meshes = sc_json_get(f.json, "meshes"), *materials = sc_json_get(f.json, "materials"), *nodes = sc_json_get(f.json, "nodes");
    int primitives = 0, material_count = materials ? materials->count : 0;
    for (int m = 0; meshes && m < meshes->count; m++) {
        primitives += sc_json_get(meshes->items[m], "primitives")->count;
    }
    out->name = name;
    const sc_json *who = sc_json_get(sc_json_get(sc_json_get(f.json, "asset"), "extras"), "person");
    out->person = who != NULL;
    if (who && !sc_person_from_extras(who, &out->who, error, sizeof error)) {
        fprintf(stderr, "FAIL %s: %s\n", path, error);
        ++*failures;
        out->person = false;
    }
    const sc_json *profile = sc_json_get(sc_json_get(sc_json_get(f.json, "asset"), "extras"), "profile");
    const sc_json *pivot = sc_json_get(sc_json_get(sc_json_get(f.json, "asset"), "extras"), "pivot");
    out->turns = pivot && pivot->type == SC_JSON_ARRAY && pivot->count == 3;
    for (int k = 0; out->turns && k < 3; k++) {
        out->pivot[k] = (float)pivot->items[k]->number;
    }
    out->support = profile && strcmp(profile->string, "stadium-glb-3") == 0;
    out->culled = out->person || out->support || (profile && strcmp(profile->string, "stadium-glb-4") == 0);
    if (out->person) {
        out->support = false;
    }
    if (out->person || out->support) {
        // raylib loads every node in file order and makes a mesh of each primitive.
        int at = 0, k = 0;
        for (int i = 0; nodes && i < nodes->count && k < PERSON_MESHES; i++) {
            const sc_json *mesh = sc_json_get(nodes->items[i], "mesh");
            if (mesh) {
                out->first[k] = at;
                out->count[k] = sc_json_get(meshes->items[mesh->integer], "primitives")->count;
                at += out->count[k++];
            }
        }
    }
    out->model = LoadModel(path);
    int vertices = 0, triangles = 0;
    for (int i = 0; i < out->model.meshCount; i++) {
        vertices += out->model.meshes[i].vertexCount;
        triangles += out->model.meshes[i].triangleCount;
    }
    // raylib adds a default material at index 0 and loads each glTF primitive as one mesh.
    bool ok = out->model.meshCount == primitives && out->model.materialCount == material_count + 1 &&
              vertices == (int)sc_json_get(entry, "vertices")->integer && triangles == (int)sc_json_get(entry, "triangles")->integer;
    if (out->person) {
        // The skeleton raylib reads: the rig's joints, names and parents, every mesh bound to it.
        int joints = sc_person_joint_count(&out->who);
        bool rig = (int)out->model.skeleton.boneCount == joints;
        for (int j = 0; rig && j < joints; j++) {
            rig = strcmp(out->model.skeleton.bones[j].name, sc_person_joint_names[j]) == 0 &&
                  out->model.skeleton.bones[j].parent == sc_person_joint_parents[j];
        }
        for (int i = 0; rig && i < out->model.meshCount; i++) {
            rig = out->model.meshes[i].boneIndices && out->model.meshes[i].boneWeights;
        }
        if (!rig) {
            fprintf(stderr, "FAIL %s: raylib does not read the rig's %d joints, or a mesh is not bound to them\n", path, joints);
        }
        ok = ok && rig;
    }
    if (!ok) {
        fprintf(stderr, "FAIL %s: raylib loads %d meshes, %d materials, %d vertices, %d triangles; the file holds %d, %d + 1, %lld, %lld\n", path,
                out->model.meshCount, out->model.materialCount, vertices, triangles, primitives, material_count,
                (long long)sc_json_get(entry, "vertices")->integer, (long long)sc_json_get(entry, "triangles")->integer);
        ++*failures;
    }
    // Keep each material's colour for the vertices, then draw it white with its original alpha.
    out->paints = calloc((size_t)out->model.materialCount, sizeof *out->paints);
    for (int i = 0; i < out->model.materialCount; i++) {
        const sc_json *material = i > 0 && i <= material_count ? materials->items[i - 1] : NULL;
        Color *base = &out->model.materials[i].maps[MATERIAL_MAP_DIFFUSE].color;
        out->paints[i] = material_paint(material, *base);
        // An unlit preview must recover the artist's sRGB paint from the linear glTF factors.
        const sc_json *ink = sc_json_get(sc_json_get(material, "extras"), "srgb");
        if (out->paints[i].unlit && ink && ink->type == SC_JSON_ARRAY && ink->count == 3) {
            for (int c = 0; c < 3; c++) {
                if (fabs(out->paints[i].srgb[c] - ink->items[c]->number) > 1e-5) {
                    fprintf(stderr, "FAIL %s: material %d changes unlit paint in preview\n", path, i - 1);
                    ++*failures;
                    break;
                }
            }
        }
        *base = (Color){255, 255, 255, base->a};
    }
    sc_glb_file_free(&f);
    free(bytes);
    return ok;
}

// MARK: People

/// One of the app's poses: the library's call that makes the skeleton, an expression and a gaze.
typedef struct person_pose {
    int pose;
    float crouch;
    int signal;
    float gaze[2];
} person_pose;

/// Spectators seated (CrowdPerformance's activities) and athletes standing (FieldCast's stances).
static const person_pose seated_poses[] = {{FC_POSE_SEATED, 0, FC_SIGNAL_HAPPY, {0, 0}},          {FC_POSE_REQUEST, 0, FC_SIGNAL_WHISTLING, {0, 0}},
                                           {FC_POSE_RECEIVING, 0, FC_SIGNAL_HAPPY, {0, 0.4f}},     {FC_POSE_STRUCK, 0, FC_SIGNAL_EXASPERATED, {0, 0}},
                                           {FC_POSE_PHONE, 0, FC_SIGNAL_PENSIVE, {0, -1}}};
static const person_pose standing_poses[] = {{FC_POSE_STANCE, 0.22f, FC_SIGNAL_PENSIVE, {0, 0}},
                                             {FC_POSE_TRACK, 0.95f, FC_SIGNAL_ALARMED, {0.4f, 0.2f}},
                                             {FC_POSE_REACT, 0.08f, FC_SIGNAL_HAPPY, {0, 0.3f}}};

/// The accepted head height above the row floor that every spectator's seat is fitted to.
static float accepted_head_height(void) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    return (float)sc_fixed_to_double(p.stands.head_height);
}

static void skeleton_for(const sc_person *p, const person_pose *pose, bool wheelchair, fc_skeleton *s) {
    if (p->standing) {
        sc_person_standing(p, pose->pose, pose->crouch, 0, NULL, s);
    } else {
        sc_person_seated(p, pose->pose, accepted_head_height(), NULL, NULL, s);
        if (wheelchair) {
            sc_person_support_feet(p, s);
        }
    }
}

/// Poses the model through raylib's own skinning and returns the largest distance from the figure's body (metres): the
/// library's for Field, the stacked port's for Shapes.
static double pose_person_in(loaded *l, const person_pose *pose, bool wheelchair, Vector3 light) {
    fc_skeleton s;
    skeleton_for(&l->who, pose, wheelchair, &s);
    int count = sc_person_joint_count(&l->who);
    sc_joint_pose joints[SC_PERSON_MAX_JOINTS];
    if (!sc_person_pose(&l->who, &s, pose->gaze[0], pose->gaze[1], joints)) {
        return INFINITY;
    }
    Transform frame[SC_PERSON_MAX_JOINTS];
    for (int j = 0; j < count; j++) {
        frame[j].translation = (Vector3){joints[j].translation[0], joints[j].translation[1], joints[j].translation[2]};
        frame[j].rotation = (Quaternion){joints[j].rotation[0], joints[j].rotation[1], joints[j].rotation[2], joints[j].rotation[3]};
        frame[j].scale = (Vector3){joints[j].scale[0], joints[j].scale[1], joints[j].scale[2]};
    }
    ModelAnimPose keyframe = frame;
    ModelAnimation animation = {"pose", (unsigned)count, 1, &keyframe};
    UpdateModelAnimation(l->model, animation, 0);
    shade(l, light, false);
    // The library's body in the same pose, primitive for primitive.
    fc_part parts[96];
    int joint_of[96];
    int n = sc_person_parts(&l->who, &s, pose->gaze[0], pose->gaze[1], parts, 96, joint_of);
    sc_person_batches expected = {0};
    sc_person_body(&l->who, parts, n, joint_of, false, &expected);
    double worst = expected.count == l->count[0] ? 0 : INFINITY;
    for (int k = 0; k < expected.count && k < l->count[0]; k++) {
        const Mesh *mesh = &l->model.meshes[l->first[0] + k];
        const sc_person_batch *b = &expected.batch[k];
        if (!mesh->animVertices || (uint32_t)mesh->vertexCount != b->vertex_count) {
            worst = INFINITY;
            break;
        }
        for (uint32_t v = 0; v < 3 * b->vertex_count; v++) {
            worst = fmax(worst, fabs((double)mesh->animVertices[v] - b->positions[v]));
        }
    }
    sc_person_batches_free(&expected);
    return worst;
}

static double pose_person(loaded *l, const person_pose *pose, Vector3 light) { return pose_person_in(l, pose, false, light); }

/// The near body and the pose's mouth at a transform, culled as the app draws people.
static void draw_person_at(const loaded *l, int signal, Matrix place) {
    rlEnableBackfaceCulling();
    for (int k = 0; k < l->count[0]; k++) {
        int i = l->first[0] + k;
        DrawMesh(l->model.meshes[i], l->model.materials[l->model.meshMaterial[i]], place);
    }
    // The mouths follow the bodies: Field's two, Shapes' one.
    int mouth = (l->who.stacked ? 1 : 2) + signal;
    for (int k = 0; k < l->count[mouth]; k++) {
        int i = l->first[mouth] + k;
        DrawMesh(l->model.meshes[i], l->model.materials[l->model.meshMaterial[i]], place);
    }
}

static void draw_person(const loaded *l, int signal, Vector3 at) { draw_person_at(l, signal, MatrixTranslate(at.x, at.y, at.z)); }

/// near and far bound the depth range: the venue spans kilometres, and turf and infield dirt lie close together.
static bool finish_shot(const char *out_dir, const char *file);

// MARK: Places

/// A placement as raylib composes a model's transform: scale, then rotation, then translation.
static Matrix placement_matrix(const sc_glb_trs *t) {
    Quaternion q = {t->rotation[0], t->rotation[1], t->rotation[2], t->rotation[3]};
    return MatrixMultiply(MatrixMultiply(MatrixScale(t->scale[0], t->scale[1], t->scale[2]), QuaternionToMatrix(q)),
                          MatrixTranslate(t->translation[0], t->translation[1], t->translation[2]));
}

/// How far raylib's matrix puts a model's vertices from the engine's placement, in metres.
static double placed_by_raylib(const Model *m, int first, int count, const sc_glb_trs *t) {
    Matrix place = placement_matrix(t);
    double worst = 0;
    for (int i = first; i < first + count && i < m->meshCount; i++) {
        const Mesh *mesh = &m->meshes[i];
        for (int v = 0; v < mesh->vertexCount; v++) {
            const float *p = mesh->vertices + 3 * v;
            Vector3 r = Vector3Transform((Vector3){p[0], p[1], p[2]}, place);
            double e[3];
            sc_place_point(t, p, e);
            worst = fmax(worst, fmax(fabs(r.x - e[0]), fmax(fabs(r.y - e[1]), fabs(r.z - e[2]))));
        }
    }
    return worst;
}

/// The near meshes of a model (a person's or support's first node, everything of static art) at a transform.
static void draw_near(const loaded *l, Matrix place) {
    int first = l->person || l->support ? l->first[0] : 0, count = l->person || l->support ? l->count[0] : l->model.meshCount;
    for (int k = 0; k < count; k++) {
        int i = first + k;
        DrawMesh(l->model.meshes[i], l->model.materials[l->model.meshMaterial[i]], place);
    }
}

static bool render(const char *out_dir, const char *file, Camera3D camera, double near, double far, const loaded *models, int count, Color sky) {
    rlSetClipPlanes(near, far);
    BeginDrawing();
    ClearBackground(sky);
    BeginMode3D(camera);
    for (int i = 0; i < count; i++) {
        if (models[i].culled) {
            rlEnableBackfaceCulling();
        } else {
            rlDisableBackfaceCulling();
        }
        DrawModel(models[i].model, (Vector3){0, 0, 0}, 1, WHITE);
    }
    rlEnableBackfaceCulling();
    EndMode3D();
    return finish_shot(out_dir, file);
}

/// Reads the picture back, ends the frame and writes the image.
static bool finish_shot(const char *out_dir, const char *file) {
    Image shot;
    if (rlGetVersion() == RL_OPENGL_SOFTWARE) {
        // raylib 6.2's software framebuffer reads back top-down in BGRA order whatever format is asked for
        // (RLSW_FRAMEBUFFER_OUTPUT_BGRA), and LoadImageFromScreen then flips it as if it were OpenGL's.
        int w = GetScreenWidth(), h = GetScreenHeight();
        unsigned char *pixels = RL_CALLOC((size_t)w * (size_t)h, 4);
        rlCopyFramebuffer(0, 0, w, h, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, pixels);
        for (int i = 0; i < w * h; i++) {
            unsigned char blue = pixels[4 * i];
            pixels[4 * i] = pixels[4 * i + 2], pixels[4 * i + 2] = blue, pixels[4 * i + 3] = 255;
        }
        shot = (Image){pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    } else {
        shot = LoadImageFromScreen();
    }
    EndDrawing();
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", out_dir, file);
    bool written = ExportImage(shot, path);
    UnloadImage(shot);
    if (!written) {
        fprintf(stderr, "FAIL cannot write %s\n", path);
    }
    return written;
}

/// A camera that frames the model's bounds from a direction.
static Camera3D framing(const Model *m, Vector3 from, float fovy) {
    BoundingBox b = GetModelBoundingBox(*m);
    Vector3 c = {(b.min.x + b.max.x) / 2, (b.min.y + b.max.y) / 2, (b.min.z + b.max.z) / 2};
    float dx = b.max.x - b.min.x, dy = b.max.y - b.min.y, dz = b.max.z - b.min.z;
    float radius = sqrtf(dx * dx + dy * dy + dz * dz) / 2;
    float length = sqrtf(from.x * from.x + from.y * from.y + from.z * from.z);
    float distance = radius / sinf(fovy * DEG2RAD / 2) * 1.02f;
    Camera3D camera = {{c.x + from.x / length * distance, c.y + from.y / length * distance, c.z + from.z / length * distance}, c, {0, 1, 0}, fovy,
                       CAMERA_PERSPECTIVE};
    return camera;
}

/// A row of people, each in a pose, their floors level: seated people stand on the floor under their seat.
static void lineup(loaded *const *row, const person_pose *const *poses, int n, Vector3 light) {
    for (int i = 0; i < n; i++) {
        fc_skeleton s;
        skeleton_for(&row[i]->who, poses[i], false, &s);
        pose_person(row[i], poses[i], light);
        draw_person(row[i], poses[i]->signal, (Vector3){-0.8f * (float)i, s.seatHeight, 0});
    }
}

static bool shoot_lineup(const char *out_dir, const char *file, loaded *const *row, const person_pose *const *poses, int n, Color sky) {
    // Faces look along -z, so the camera stands on that side with the light over its left shoulder.
    Vector3 light = {0.4f, 0.75f, -0.55f};
    float length = sqrtf(light.x * light.x + light.y * light.y + light.z * light.z);
    light = (Vector3){light.x / length, light.y / length, light.z / length};
    float centre = -0.4f * (float)(n - 1), distance = fmaxf(4.2f, 0.95f * (float)n + 1.2f);
    Camera3D camera = {{centre, 1.35f, -distance}, {centre, 0.8f, 0}, {0, 1, 0}, 26, CAMERA_PERSPECTIVE};
    rlSetClipPlanes(0.05, 100);
    BeginDrawing();
    ClearBackground(sky);
    BeginMode3D(camera);
    lineup(row, poses, n, light);
    EndMode3D();
    return finish_shot(out_dir, file);
}

/// Poses every person in each of its app poses through raylib's skinning, checks raylib's vertices against the
/// library's body, and renders the spectators, the athletes, and one of each in all their poses. Returns failures.
static int people(const char *out_dir, loaded *models, int count, Color sky) {
    Vector3 light = {0.4f, 0.75f, -0.55f};
    int failures = 0, spectators = 0, athletes = 0;
    loaded *seated[32], *standing[32];
    double worst = 0;
    for (int i = 0; i < count; i++) {
        loaded *l = &models[i];
        if (!l->person || l->model.meshCount == 0) {
            continue;
        }
        const person_pose *poses = l->who.standing ? standing_poses : seated_poses;
        int n = l->who.standing ? (int)(sizeof standing_poses / sizeof *standing_poses) : (int)(sizeof seated_poses / sizeof *seated_poses);
        for (int k = 0; k < n; k++) {
            double d = pose_person(l, &poses[k], light);
            worst = fmax(worst, d);
            if (!(d < 1e-4)) {
                fprintf(stderr, "FAIL %s: raylib's skinning in pose %d is %.3g m from the figure's body\n", l->name, k, d);
                failures++;
            }
        }
        if (l->who.standing && athletes < 32) {
            standing[athletes++] = l;
        } else if (!l->who.standing && spectators < 32) {
            seated[spectators++] = l;
        }
    }
    printf("raylib skinning: %d people in the app's poses, at most %.2g m from the figures' bodies\n", spectators + athletes, worst);
    const person_pose *pick[32];
    for (int i = 0; i < spectators; i++) {
        pick[i] = &seated_poses[i % 5];
    }
    failures += spectators && !shoot_lineup(out_dir, "people-spectators.png", seated, pick, spectators, sky);
    for (int i = 0; i < athletes; i++) {
        pick[i] = &standing_poses[i % 3];
    }
    failures += athletes && !shoot_lineup(out_dir, "people-athletes.png", standing, pick, athletes, sky);
    if (spectators && athletes) {
        loaded *row[8];
        for (int k = 0; k < 5; k++) {
            row[k] = seated[0], pick[k] = &seated_poses[k];
        }
        for (int k = 0; k < 3; k++) {
            row[5 + k] = standing[0], pick[5 + k] = &standing_poses[k];
        }
        failures += !shoot_lineup(out_dir, "people-poses.png", row, pick, 8, sky);
    }
    return failures;
}

// MARK: Seating and wheelchairs, from the files alone

static loaded *named(loaded *models, int count, const char *name) {
    for (int i = 0; i < count; i++) {
        if (strcmp(models[i].name, name) == 0 && models[i].model.meshCount > 0) {
            return &models[i];
        }
    }
    return NULL;
}

/// The seating's parameters, from seat-chair.glb's root node, as a front end without the package reads them.
static fc_params *seating_parameters(const char *dir) {
    char path[1024], error[256];
    snprintf(path, sizeof path, "%s/seat-chair.glb", dir);
    size_t size = 0;
    unsigned char *bytes = read_all(path, &size);
    sc_glb_file f;
    fc_params *q = NULL;
    if (bytes && sc_glb_read(bytes, size, &f, error, sizeof error)) {
        q = sc_seating_parameters(sc_json_get(sc_json_get(sc_json_get(f.json, "nodes")->items[0], "extras"), "seating"));
        sc_glb_file_free(&f);
    }
    free(bytes);
    return q;
}

/// A seat point on a row (stadium coordinates) and its arc angle, as fc_build_seating reads an occupant.
static fc_seat seat_on(const fc_params *q, int row, float arc, float contact, int kind, float *angle) {
    char key[32];
    snprintf(key, sizeof key, "row%d.radius", row);
    float r = (float)fc_params_get(q, key, 70);
    snprintf(key, sizeof key, "row%d.floor", row);
    float floor = (float)fc_params_get(q, key, 2);
    float length = 2 * PI * r, a = ((float)fc_params_get(q, "start", 0.5) - arc / length) * 2 * PI;
    *angle = a;
    float cx = (float)fc_params_get(q, "field.cx", 0), cz = (float)fc_params_get(q, "field.cz", 45);
    fc_seat s = {cx + r * sinf(a), floor, cz + r * cosf(a), 0, contact, kind};
    return s;
}

/// The figure frame on a seat point: the seat surface at the contact, facing the field (the figure looks along -z).
static sc_glb_trs figure_on(const fc_seat *s, float angle) {
    float turn = PI - angle;
    sc_glb_trs t = {{s->x, s->floor + s->contact, -s->z}, {0, sinf(turn / 2), 0, cosf(turn / 2)}, {1, 1, 1}};
    return t;
}

/// A world light in a placed model's own frame, for the preview's per-vertex shading.
static Vector3 light_in(const sc_glb_trs *t, Vector3 light) {
    Quaternion q = {-t->rotation[0], -t->rotation[1], -t->rotation[2], t->rotation[3]};
    return Vector3RotateByQuaternion(light, q);
}

typedef struct occupant {
    int row;
    float arc;
    int kind, pose, person;
} occupant;

/// A stretch of the stands with people seated as a session seats them: the chairs, boosters, steps, brackets and
/// plates where sc_seating_place puts them, each person on their seat point, a wheelchair user's chair in their figure
/// frame. Checks raylib's matrices against the engine's placements. Returns failures.
static int seating_shot(const char *out_dir, const char *file, const fc_params *q, loaded *models, int count, loaded *const *people, int npeople,
                        const occupant *who, int n, float look_arc, Color sky, double *worst_raylib) {
    loaded *parts[SC_SEAT_PARTS], *chair[SC_WHEELCHAIR_PARTS];
    for (int k = 0; k < SC_SEAT_PARTS; k++) {
        parts[k] = named(models, count, sc_seat_part_names[k]);
    }
    for (int k = 0; k < SC_WHEELCHAIR_PARTS; k++) {
        chair[k] = named(models, count, sc_wheelchair_part_names[k]);
    }
    loaded *venue = named(models, count, "venue");
    fc_seat seats[32];
    float angles[32];
    fc_skeleton skeletons[32];
    float head = accepted_head_height();
    for (int i = 0; i < n; i++) {
        const sc_person *p = &people[who[i].person % npeople]->who;
        sc_person_seated(p, who[i].pose, head, NULL, NULL, &skeletons[i]);
        if (who[i].kind == 2) {
            sc_person_support_feet(p, &skeletons[i]);
        }
        seats[i] = seat_on(q, who[i].row, who[i].arc, skeletons[i].seatHeight, who[i].kind, &angles[i]);
    }
    int placements = sc_seating_place(q, seats, n, NULL, 0);
    sc_placement *placed = malloc(sizeof(sc_placement) * (size_t)(placements > 0 ? placements : 1));
    sc_seating_place(q, seats, n, placed, placements);
    float look_angle;
    fc_seat look = seat_on(q, 0, look_arc, 0, 0, &look_angle);
    // The camera on the field, looking up at the rows over the front row's seat at look_arc.
    Vector3 at = {look.x, look.floor + 1.6f, -look.z}, toward = {-sinf(look_angle), 0, cosf(look_angle)};
    Camera3D camera = {{at.x + toward.x * 7.5f, at.y + 1.2f, at.z + toward.z * 7.5f}, {at.x - toward.x * 1.5f, at.y + 0.6f, at.z - toward.z * 1.5f},
                       {0, 1, 0}, 50, CAMERA_PERSPECTIVE};
    Vector3 light = Vector3Normalize((Vector3){toward.x * 0.6f + 0.3f, 0.8f, toward.z * 0.6f});
    sc_glb_trs facing = figure_on(&look, look_angle);
    int failures = 0;
    for (int k = 0; k < SC_SEAT_PARTS; k++) {
        if (parts[k]) {
            shade(parts[k], light_in(&facing, light), true);
        }
    }
    rlSetClipPlanes(0.05, 2000);
    BeginDrawing();
    ClearBackground(sky);
    BeginMode3D(camera);
    rlDisableBackfaceCulling();
    if (venue) {
        DrawModel(venue->model, (Vector3){0, 0, 0}, 1, WHITE);
    }
    for (int i = 0; i < placements; i++) {
        loaded *l = parts[placed[i].part];
        if (!l) {
            continue;
        }
        if (i % 97 == 0) {
            *worst_raylib = fmax(*worst_raylib, placed_by_raylib(&l->model, 0, l->model.meshCount, &placed[i].trs));
        }
        draw_near(l, placement_matrix(&placed[i].trs));
    }
    for (int i = 0; i < n; i++) {
        loaded *l = people[who[i].person % npeople];
        sc_glb_trs frame = figure_on(&seats[i], angles[i]);
        Matrix figure = placement_matrix(&frame);
        // Posed through raylib's skinning, lit in the figure's own frame.
        person_pose pose = {who[i].pose, 0, FC_SIGNAL_HAPPY, {0, 0}};
        pose_person_in(l, &pose, who[i].kind == 2, light_in(&frame, light));
        draw_person_at(l, pose.signal, figure);
        if (who[i].kind != 2) {
            continue;
        }
        sc_placement wheel[16];
        int m = sc_wheelchair_place(&l->who.build, &skeletons[i], wheel, 16);
        for (int k = 0; k < m && k < 16; k++) {
            loaded *c = chair[wheel[k].part];
            if (!c) {
                continue;
            }
            *worst_raylib = fmax(*worst_raylib, placed_by_raylib(&c->model, c->first[0], c->count[0], &wheel[k].trs));
            shade(c, light_in(&frame, light), false);
            draw_near(c, MatrixMultiply(placement_matrix(&wheel[k].trs), figure));
        }
    }
    EndMode3D();
    failures += !finish_shot(out_dir, file);
    free(placed);
    return failures;
}

/// Spectators in wheelchairs, in a row facing the camera: posed with their feet on the footplate through raylib's
/// skinning (which must be the library's body), each with the chair sc_wheelchair_place builds for them.
static int wheelchair_lineup(const char *out_dir, loaded *models, int count, loaded *const *people, int n, Color sky, double *worst_raylib) {
    loaded *chair[SC_WHEELCHAIR_PARTS];
    for (int k = 0; k < SC_WHEELCHAIR_PARTS; k++) {
        chair[k] = named(models, count, sc_wheelchair_part_names[k]);
        if (!chair[k]) {
            return 1;
        }
    }
    Vector3 light = Vector3Normalize((Vector3){0.4f, 0.75f, -0.55f});
    float spacing = 1.3f, centre = -spacing / 2 * (float)(n - 1), distance = fmaxf(5.0f, 1.4f * (float)n + 1.5f);
    Camera3D camera = {{centre - 1.5f, 1.9f, -distance}, {centre, 0.7f, 0}, {0, 1, 0}, 26, CAMERA_PERSPECTIVE};
    int failures = 0;
    rlSetClipPlanes(0.05, 100);
    BeginDrawing();
    ClearBackground(sky);
    BeginMode3D(camera);
    for (int i = 0; i < n; i++) {
        loaded *l = people[i];
        const person_pose *pose = &seated_poses[i % 5];
        double d = pose_person_in(l, pose, true, light);
        if (!(d < 1e-4)) {
            fprintf(stderr, "FAIL %s: raylib's skinning with wheelchair feet is %.3g m from the figure's body\n", l->name, d);
            failures++;
        }
        fc_skeleton s;
        skeleton_for(&l->who, pose, true, &s);
        Matrix figure = MatrixTranslate(-spacing * (float)i, s.seatHeight, 0);
        draw_person_at(l, pose->signal, figure);
        sc_placement wheel[16];
        int m = sc_wheelchair_place(&l->who.build, &s, wheel, 16);
        for (int k = 0; k < m && k < 16; k++) {
            loaded *c = chair[wheel[k].part];
            *worst_raylib = fmax(*worst_raylib, placed_by_raylib(&c->model, c->first[0], c->count[0], &wheel[k].trs));
            shade(c, light, false);
            rlEnableBackfaceCulling();
            draw_near(c, MatrixMultiply(placement_matrix(&wheel[k].trs), figure));
        }
    }
    EndMode3D();
    failures += !finish_shot(out_dir, "people-wheelchairs.png");
    return failures;
}

/// The places' review images and checks. Returns failures.
static int places(const char *dir, const char *out_dir, loaded *models, int count, Color sky) {
    fc_params *q = seating_parameters(dir);
    if (!q) {
        fprintf(stderr, "FAIL seat-chair.glb holds no seating parameters\n");
        return 1;
    }
    loaded *spectators[32];
    int n = 0;
    for (int i = 0; i < count && n < 32; i++) {
        if (models[i].person && !models[i].who.standing && models[i].model.meshCount > 0) {
            spectators[n++] = &models[i];
        }
    }
    int failures = 0;
    double worst = 0;
    if (n == 0) {
        fc_params_destroy(q);
        return 1;
    }
    float seat_pitch = 2 * PI * (float)fc_params_get(q, "row0.radius", 70) / (float)fc_params_get(q, "seats", 64);
    float pitch = (float)fc_params_get(q, "seat.pitch", 0.62);
    // The accessible bay at seat 6: its wheelchair user, neighbours either side and the row behind.
    float bay = 6 * seat_pitch;
    occupant at_bay[] = {{0, bay, 2, FC_POSE_SEATED, 0},
                         {0, bay - 1.1f, 1, FC_POSE_REQUEST, 4},
                         {0, bay - 1.1f - pitch, 1, FC_POSE_SEATED, 7},
                         {0, bay + 2.6f, 1, FC_POSE_PHONE, 9},
                         {1, bay - 0.6f, 1, FC_POSE_RECEIVING, 2},
                         {1, bay + 0.7f, 1, FC_POSE_SEATED, 11},
                         {2, bay + 0.1f, 1, FC_POSE_STRUCK, 6}};
    failures += seating_shot(out_dir, "seating-bay.png", q, models, count, spectators, n, at_bay, (int)(sizeof at_bay / sizeof *at_bay), bay,
                             sky, &worst);
    // The aisle between seats 3 and 4: plates on its end brackets, a child on a booster and step beside it.
    float aisle = 3.5f * seat_pitch;
    occupant at_aisle[] = {{0, aisle - 1.4f, 1, FC_POSE_SEATED, 5},    {0, aisle - 1.4f - pitch, 1, FC_POSE_REQUEST, 0},
                           {0, aisle + 1.5f, 1, FC_POSE_PHONE, 8},     {1, aisle + 1.4f, 1, FC_POSE_SEATED, 6},
                           {1, aisle - 1.5f, 1, FC_POSE_RECEIVING, 3}, {2, aisle + 1.6f, 1, FC_POSE_SEATED, 10}};
    failures += seating_shot(out_dir, "seating-aisle.png", q, models, count, spectators, n, at_aisle, (int)(sizeof at_aisle / sizeof *at_aisle),
                             aisle, sky, &worst);
    failures += wheelchair_lineup(out_dir, models, count, spectators, n < 6 ? n : 6, sky, &worst);
    printf("raylib placements: seating and wheelchairs drawn from the files alone, raylib's matrices within %.2g m of the engine's\n", worst);
    if (!(worst < 2e-5)) {
        fprintf(stderr, "FAIL raylib's matrices put the parts %.3g m from the engine's placements\n", worst);
        failures++;
    }
    fc_params_destroy(q);
    return failures;
}

/// Shapes spectators on the chairs that travel with them (SupportArt.chair): posed through raylib's skinning, each
/// chair's two unit shapes where sc_chair_place puts them; then in wheelchairs. Returns failures.
static int chair_places(const char *out_dir, loaded *models, int count, bool rounded, Color sky) {
    loaded *spectators[32], *parts[SC_CHAIR_PARTS];
    int n = 0;
    for (int i = 0; i < count && n < 32; i++) {
        if (models[i].person && !models[i].who.standing && models[i].model.meshCount > 0) {
            spectators[n++] = &models[i];
        }
    }
    for (int k = 0; k < SC_CHAIR_PARTS; k++) {
        parts[k] = named(models, count, sc_chair_part_names[k]);
        if (!parts[k]) {
            return 1;
        }
    }
    if (n == 0) {
        return 1;
    }
    Vector3 light = Vector3Normalize((Vector3){0.4f, 0.75f, -0.55f});
    float spacing = 1.05f, centre = -spacing / 2 * (float)(n - 1), distance = fmaxf(5.0f, 1.0f * (float)n + 1.5f);
    Camera3D camera = {{centre - 1.2f, 1.8f, -distance}, {centre, 0.6f, 0}, {0, 1, 0}, 26, CAMERA_PERSPECTIVE};
    int failures = 0;
    double worst = 0;
    rlSetClipPlanes(0.05, 100);
    BeginDrawing();
    ClearBackground(sky);
    BeginMode3D(camera);
    for (int i = 0; i < n; i++) {
        loaded *l = spectators[i];
        const person_pose *pose = &seated_poses[i % 5];
        double d = pose_person_in(l, pose, false, light);
        if (!(d < 1e-4)) {
            fprintf(stderr, "FAIL %s: raylib's skinning on a chair is %.3g m from the figure's body\n", l->name, d);
            failures++;
        }
        fc_skeleton s;
        skeleton_for(&l->who, pose, false, &s);
        Matrix figure = MatrixTranslate(-spacing * (float)i, s.seatHeight, 0);
        draw_person_at(l, pose->signal, figure);
        sc_placement chair[8];
        int m = sc_chair_place(&l->who.build, &s, rounded, chair, 8);
        for (int k = 0; k < m && k < 8; k++) {
            loaded *c = parts[chair[k].part];
            worst = fmax(worst, placed_by_raylib(&c->model, c->first[0], c->count[0], &chair[k].trs));
            shade(c, light, false);
            rlEnableBackfaceCulling();
            draw_near(c, MatrixMultiply(placement_matrix(&chair[k].trs), figure));
        }
    }
    EndMode3D();
    failures += !finish_shot(out_dir, "people-chairs.png");
    failures += wheelchair_lineup(out_dir, models, count, spectators, n < 6 ? n : 6, sky, &worst);
    printf("raylib placements: chairs and wheelchairs drawn from the files alone, raylib's matrices within %.2g m of the engine's\n", worst);
    if (!(worst < 2e-5)) {
        fprintf(stderr, "FAIL raylib's matrices put the parts %.3g m from the engine's placements\n", worst);
        failures++;
    }
    return failures;
}

/// The collectible as the scene draws it, in a row: at rest, smiling; lit while a request is live (Field lights the
/// rim, Shapes the head), whistling; and its head turned 7 degrees about the pivot with its face (the study's tilt
/// after a hand lift), alarmed. Returns failures.
static int collectible_shot(const char *out_dir, loaded *models, int count, Color sky) {
    loaded *body = named(models, count, "prop-collectible-body"), *head = named(models, count, "prop-collectible-head");
    loaded *face = named(models, count, "prop-collectible-face");
    loaded *body_lit = named(models, count, "prop-collectible-body-lit"), *head_lit = named(models, count, "prop-collectible-head-lit");
    if (!body || !head || !face || (!body_lit && !head_lit) || !face->turns) {
        fprintf(stderr, "FAIL the collectible's body, head and face (and a lit body or head) are not all baked\n");
        return 1;
    }
    Vector3 light = Vector3Normalize((Vector3){0.4f, 0.75f, -0.55f});
    loaded *all[5] = {body, head, face, body_lit, head_lit};
    for (int k = 0; k < 5; k++) {
        if (all[k]) {
            shade(all[k], light, false);
        }
    }
    static const struct {
        bool lit;
        float tilt;
        int signal;
    } shots[3] = {{false, 0, FC_SIGNAL_HAPPY}, {true, 0, FC_SIGNAL_WHISTLING}, {false, 7, FC_SIGNAL_ALARMED}};
    const float *p = face->pivot;
    Camera3D camera = {{-0.25f, 0.3f, -1.3f}, {-0.25f, 0.2f, 0}, {0, 1, 0}, 30, CAMERA_PERSPECTIVE};
    rlSetClipPlanes(0.01, 20);
    BeginDrawing();
    ClearBackground(sky);
    BeginMode3D(camera);
    rlEnableBackfaceCulling();
    for (int i = 0; i < 3; i++) {
        Matrix at = MatrixTranslate(-0.25f * (float)i, 0, 0);
        draw_near(shots[i].lit && body_lit ? body_lit : body, at);
        // PeopleScene turns the head about the pivot: position = pivot - q(pivot), q a turn about z.
        Matrix turn = MatrixMultiply(MatrixMultiply(MatrixTranslate(-p[0], -p[1], -p[2]), MatrixRotateZ(shots[i].tilt * DEG2RAD)),
                                     MatrixTranslate(p[0], p[1], p[2]));
        Matrix on = MatrixMultiply(turn, at);
        draw_near(shots[i].lit && head_lit ? head_lit : head, on);
        for (int part = 0; part < 2; part++) {
            int mesh = part == 0 ? 0 : 1 + shots[i].signal;
            for (int k = 0; k < face->count[mesh]; k++) {
                int m = face->first[mesh] + k;
                DrawMesh(face->model.meshes[m], face->model.materials[face->model.meshMaterial[m]], on);
            }
        }
    }
    EndMode3D();
    return !finish_shot(out_dir, "collectible.png");
}

/// The Shapes venue's sign from the field, where VenueEntities.identity hangs it: over the seats opposite the board's
/// side of the field (three quarters of the way round the row), its face toward the field.
static int sign_shot(const char *out_dir, const loaded *venue, Color sky) {
    sc_stadium_parameters p;
    sc_stadium_parameters_default(&p);
    const sc_stands *st = &p.stands;
    if (st->row_count < 1) {
        return 1;
    }
    double radius = sc_fixed_to_double(st->rows[st->row_count - 1].radius) + 2.6 - 0.5;
    double turns = sc_fixed_to_double(sc_stands_bearing(st, st->seats * 3 / 4)), a = turns * 2 * PI;
    sc_ground centre = sc_field_centre();
    double cx = sc_fixed_to_double(centre.x), cz = sc_fixed_to_double(centre.z);
    Vector3 sign = {(float)(cx + radius * sin(a)), 14.2f, (float)-(cz + radius * cos(a))};
    Vector3 toward = {(float)(cx - sign.x), 0, (float)(-cz - sign.z)};
    float l = sqrtf(toward.x * toward.x + toward.z * toward.z);
    Vector3 eye = {sign.x + toward.x / l * 30, 9, sign.z + toward.z / l * 30};
    Camera3D camera = {eye, sign, {0, 1, 0}, 45, CAMERA_PERSPECTIVE};
    return !render(out_dir, "venue-sign.png", camera, 0.5, 1000, venue, 1, sky);
}

int main(int argc, char **argv) {
    if (argc != 3 && argc != 5) {
        fprintf(stderr, "usage: stadium-preview ASSET_DIR OUT_DIR [WIDTH HEIGHT]\n");
        return 2;
    }
    int width = argc == 5 ? atoi(argv[3]) : 960, height = argc == 5 ? atoi(argv[4]) : 540;
    char path[1024], error[256];
    snprintf(path, sizeof path, "%s/assets.json", argv[1]);
    sc_json *manifest = sc_json_read_file(path, error, sizeof error);
    const sc_json *assets = manifest ? sc_json_get(manifest, "assets") : NULL;
    if (!assets || assets->type != SC_JSON_OBJECT) {
        fprintf(stderr, "stadium-preview: %s: %s\n", path, manifest ? "no assets" : error);
        return 1;
    }
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(width, height, "Stadium preview");
    loaded *models = calloc((size_t)assets->count, sizeof(loaded));
    int failures = 0, venue = -1, board = -1;
    Vector3 light = {-0.45f, 0.8f, 0.4f};
    float length = sqrtf(light.x * light.x + light.y * light.y + light.z * light.z);
    light = (Vector3){light.x / length, light.y / length, light.z / length};
    for (int i = 0; i < assets->count; i++) {
        if (load(argv[1], assets->keys[i], assets->items[i], &models[i], &failures) && !models[i].person) {
            shade(&models[i], light, !models[i].culled);
        }
        venue = strcmp(assets->keys[i], "venue") == 0 ? i : venue;
        board = strcmp(assets->keys[i], "board") == 0 ? i : board;
    }
    loaded *clouds = named(models, assets->count, "clouds"), *trim = named(models, assets->count, "board-trim");
    loaded *skyline = named(models, assets->count, "outfield");
    loaded *terrace = named(models, assets->count, "terrace"), *grounds = named(models, assets->count, "grounds");
    Color sky = {196, 214, 232, 255};
    Color daylight = {110, 186, 227, 255};
    for (int i = 0; i < assets->count; i++) {
        if (i == venue || models[i].model.meshCount == 0 || models[i].person) {
            continue;
        }
        snprintf(path, sizeof path, "%s.png", models[i].name);
        // From the front left and above: the car's frames put its nose and a prop's face toward -z, the seat parts'
        // their front toward +z, and the end plate faces its aisle, toward -x. A support draws its near meshes, culled.
        Vector3 from = strncmp(models[i].name, "seat-", 5) == 0 ? (Vector3){1.3f, 0.8f, 1.6f} : (Vector3){-1.3f, 0.8f, -1.6f};
        if (strcmp(models[i].name, "seat-end-plate") == 0) {
            from = (Vector3){-1.6f, 0.5f, 0.9f};
        }
        // The Field wheel's spokes and sidewall stripe face along the positive axle.
        if (strcmp(models[i].name, "cart-wheel") == 0) {
            from = (Vector3){1.8f, 0.4f, -0.7f};
        }
        if (&models[i] == clouds) {
            // A ring at field scale. Look out from the centre instead of framing its bounding box.
            Camera3D outfield = {{0, 2, -40}, {0, 32, -150}, {0, 1, 0}, 50, CAMERA_PERSPECTIVE};
            failures += !render(argv[2], path, outfield, 0.5, 3000, clouds, 1, daylight);
        } else if (&models[i] == skyline) {
            Camera3D view = {{0, 7, -45}, {40, 19, -140}, {0, 1, 0}, 45, CAMERA_PERSPECTIVE};
            failures += !render(argv[2], path, view, 0.5, 3000, skyline, 1, daylight);
        } else if (&models[i] == terrace || &models[i] == grounds) {
            Camera3D study = &models[i] == terrace ? (Camera3D){{20, 4, -79}, {42, 7, -115}, {0, 1, 0}, 32, CAMERA_PERSPECTIVE}
                                                   : (Camera3D){{24, 102, -50}, {0, 0, -45}, {0, 1, 0}, 66, CAMERA_PERSPECTIVE};
            failures += !render(argv[2], path, study, 0.5, 300, &models[i], 1, sky);
        } else if (models[i].support) {
            Camera3D view = framing(&models[i].model, from, 35);
            if (trim && strcmp(models[i].name, "prop-glove") == 0) {
                // The wrist strap faces -z. Look into the pocket from the other side.
                view = framing(&models[i].model, (Vector3){-0.5f, 0.45f, 2}, 35);
            } else if (trim && strcmp(models[i].name, "prop-bat") == 0) {
                // Fit the whole taper along the diagonal of the landscape frame.
                view = framing(&models[i].model, (Vector3){0, 0, 1}, 35);
                view.position.z = view.target.z + (view.position.z - view.target.z) * 0.60f;
                view.up = (Vector3){-0.91f, 0.41f, 0};
            }
            rlSetClipPlanes(0.01, 200);
            BeginDrawing();
            ClearBackground(sky);
            BeginMode3D(view);
            rlEnableBackfaceCulling();
            draw_near(&models[i], MatrixIdentity());
            EndMode3D();
            failures += !finish_shot(argv[2], path);
        } else {
            failures += !render(argv[2], path, framing(&models[i].model, from, 35), 0.01, 200, &models[i], 1, sky);
        }
    }
    loaded *body = named(models, assets->count, "cart-body"), *detail = named(models, assets->count, "cart-detail");
    if (body && detail) {
        // Field's hood from just above the grille. Show the decal and the original fender badge together.
        loaded car[2] = {*body, *detail};
        Camera3D hood = {{0, 3.0f, -2.7f}, {0, 0, -1.31f}, {0, 1, 0}, 20, CAMERA_PERSPECTIVE};
        failures += !render(argv[2], "cart-hood.png", hood, 0.05, 30, car, 2, sky);
    }
    if (venue >= 0 && board >= 0) {
        // Scene coordinates: home plate at the origin, the field toward -z (stadium z negated).
        loaded scene[7] = {models[venue], models[board]};
        int count = 2;
        if (trim) {
            scene[count++] = *trim;
            // Inspect the lip and the header together, looking out from the field.
            sc_stadium_parameters p;
            sc_stadium_parameters_default(&p);
            sc_glb_trs t = sc_bake_board_placement(&p);
            Matrix place = placement_matrix(&t);
            Camera3D face = {Vector3Transform((Vector3){6, -4, 32}, place),
                             Vector3Transform((Vector3){0, 0.55f, 0}, place), {0, 1, 0}, 32, CAMERA_PERSPECTIVE};
            failures += !render(argv[2], "board-housing.png", face, 0.5, 150, &scene[1], 2, sky);
        }
        if (clouds) {
            scene[count++] = *clouds;
        }
        if (skyline) {
            scene[count++] = *skyline;
        }
        if (terrace) {
            scene[count++] = *terrace;
        }
        if (grounds) {
            scene[count++] = *grounds;
        }
        if (terrace) {
            // Look straight at the clubhouse lettering below the board.
            Camera3D sign = {{30.1f, 10.5f, -101.8f}, {39.0f, 10.65f, -118.6f}, {0, 1, 0}, 29, CAMERA_PERSPECTIVE};
            failures += !render(argv[2], "venue-sign.png", sign, 0.5, 1000, scene, count, daylight);
        }
        Camera3D plate = {{0, 2.2f, 9}, {0, 9, -110}, {0, 1, 0}, 60, CAMERA_PERSPECTIVE};
        failures += !render(argv[2], "venue-plate.png", plate, 0.5, 3000, scene, count, clouds ? daylight : sky);
        Camera3D above = {{55, 150, -250}, {0, 0, -40}, {0, 1, 0}, 50, CAMERA_PERSPECTIVE};
        failures += !render(argv[2], "venue-above.png", above, 20, 3000, scene, count, clouds ? daylight : sky);
    }
    failures += people(argv[2], models, assets->count, sky);
    if (named(models, assets->count, "seat-chair")) {
        failures += places(argv[1], argv[2], models, assets->count, sky);
    } else if (named(models, assets->count, "chair-cushion")) {
        // The chair's unit shapes are boxes for a stacked seat support, spheres for a rounded one (the files' own).
        loaded *cushion = named(models, assets->count, "chair-cushion");
        bool rounded = cushion->model.meshCount > 0 && cushion->model.meshes[0].vertexCount != 24;
        failures += chair_places(argv[2], models, assets->count, rounded, sky);
    }
    failures += collectible_shot(argv[2], models, assets->count, sky);
    const sc_json *profile = sc_json_get(manifest, "profile");
    if (venue >= 0 && profile && strcmp(profile->string, "stadium-glb-4") == 0) {
        failures += sign_shot(argv[2], &models[venue], sky);
    }
    for (int i = 0; i < assets->count; i++) {
        UnloadModel(models[i].model);
        free(models[i].paints);
    }
    free(models);
    CloseWindow();
    printf("raylib %s: %d assets loaded and drawn, %d failures\n", RAYLIB_VERSION, assets->count, failures);
    sc_json_free(manifest);
    return failures == 0 ? 0 : 1;
}
