// Reads every committed asset with cgltf, the glTF parser raylib 6.2 embeds and loads models through, and checks the
// Stadium profiles from that side: the container, the accessors and their bounds, triangles with 16-bit indices, the
// finishes' materials, the scene and the provenance; for people, the skin over the shared skeleton (and a Shapes
// person's four hinges), each vertex on one joint with its whole weight, the meshes and paints (Field's eight on matte
// cloth, Shapes' seven as SimpleMaterial draws them); for parts drawn with the people (supports, the collectible's
// face, Field's glove, bat and collectible), their meshes on untransformed roots and the package's people's paints,
// with no skin; for Revision 1 art and Field's daylight additions (stadium-glb-4), SimpleMaterial and UnlitMaterial
// paints, culled, on one root; for the cart's occupants (stadium-glb-6), the same paints, and Whaley's moving parts
// on their own child nodes, each hinge at its node's translation.
//
//   stadium_gltf_check ASSET_DIR

#define CGLTF_IMPLEMENTATION
#include "cgltf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/json.h"

static int failures = 0, checks = 0;

#define EXPECT(cond, ...)                         \
    do {                                          \
        checks++;                                 \
        if (!(cond)) {                            \
            failures++;                           \
            fprintf(stderr, "FAIL %s: ", file);   \
            fprintf(stderr, __VA_ARGS__);         \
            fputc('\n', stderr);                  \
        }                                         \
    } while (0)

/// The asset's extras as JSON, parsed with the core's reader; NULL when there are none.
static sc_json *extras_of(const cgltf_data *data, const cgltf_extras *extras) {
    cgltf_size size = 0;
    if (!extras->data && cgltf_copy_extras_json(data, extras, NULL, &size) != cgltf_result_success) {
        return NULL;
    }
    const char *text = extras->data;
    char *copy = NULL;
    if (!text) {
        copy = malloc(size + 1);
        cgltf_copy_extras_json(data, extras, copy, &size);
        copy[size] = 0;
        text = copy;
    }
    char error[128];
    sc_json *j = text && *text ? sc_json_parse(text, strlen(text), error, sizeof error) : NULL;
    free(copy);
    return j;
}

/// `field`: the package is built with FieldConstruction (its manifest's profile is stadium-glb-1), so its people and
/// supports are matte cloth with distant meshes; otherwise they are drawn as RealityKit's SimpleMaterial makes them.
static void check_file(const char *dir, const char *name, const sc_json *entry, bool field) {
    char path[1024];
    const char *file = sc_json_get(entry, "file")->string;
    snprintf(path, sizeof path, "%s/%s", dir, file);
    cgltf_options options;
    memset(&options, 0, sizeof options);
    cgltf_data *data = NULL;
    cgltf_result parsed = cgltf_parse_file(&options, path, &data);
    EXPECT(parsed == cgltf_result_success, "cgltf parses it (result %d)", (int)parsed);
    if (parsed != cgltf_result_success) {
        return;
    }
    EXPECT(data->file_type == cgltf_file_type_glb, "a binary glTF");
    cgltf_result loaded = cgltf_load_buffers(&options, data, path);
    EXPECT(loaded == cgltf_result_success, "its buffer loads (result %d)", (int)loaded);
    cgltf_result valid = loaded == cgltf_result_success ? cgltf_validate(data) : loaded;
    EXPECT(valid == cgltf_result_success, "cgltf validates it (result %d)", (int)valid);
    if (valid != cgltf_result_success) {
        cgltf_free(data);
        return;
    }
    EXPECT(data->asset.version && strcmp(data->asset.version, "2.0") == 0 && data->asset.generator &&
               strncmp(data->asset.generator, "Stadium engine", 14) == 0,
           "glTF 2.0 from the Stadium engine");
    sc_json *asset = extras_of(data, &data->asset.extras);
    const sc_json *profile = asset ? sc_json_get(asset, "profile") : NULL, *asset_name = asset ? sc_json_get(asset, "asset") : NULL;
    bool field_person = profile && strcmp(profile->string, "stadium-glb-2") == 0;
    bool stacked_person = profile && strcmp(profile->string, "stadium-glb-5") == 0;
    bool person = field_person || stacked_person;
    bool support = profile && strcmp(profile->string, "stadium-glb-3") == 0;
    bool primitives = profile && strcmp(profile->string, "stadium-glb-4") == 0;
    bool constructed = profile && strcmp(profile->string, "stadium-glb-1") == 0;
    bool mascot = profile && strcmp(profile->string, "stadium-glb-6") == 0;
    bool whaley = mascot && strcmp(name, "whaley") == 0;
    // Parts drawn with the people take the package's people's paints; their meshes stand on their own untransformed
    // roots: a Field wheelchair part's near and distant, the face's pupils and six mouths, else one.
    bool painted = person || support;
    bool face = strcmp(name, "prop-collectible-face") == 0;
    cgltf_size support_meshes = support ? (face ? 7 : field && strncmp(name, "wheelchair", 10) == 0 && strcmp(name, "wheelchair-box") != 0 ? 2 : 1) : 0;
    bool trim = strcmp(name, "board-trim") == 0;
    bool daylight = trim || !strcmp(name, "clouds") || !strcmp(name, "terrace") || !strcmp(name, "grounds") || !strcmp(name, "outfield");
    if (daylight) {
        EXPECT(field && primitives && data->materials_count > 0, "Field's daylight art in stadium-glb-4");
    } else {
        EXPECT(person || support || mascot || (field ? constructed : primitives), "a %s package's static art in stadium-glb-%s",
               field ? "FieldConstruction" : "Revision 1", field ? "1" : "4");
    }
    EXPECT(!person || field_person == field, "a %s package's people in stadium-glb-%s", field ? "FieldConstruction" : "Revision 1", field ? "2" : "5");
    bool library = sc_json_get(asset, "library") != NULL, construction = sc_json_get(asset, "construction") != NULL;
    const sc_json *pivot = asset ? sc_json_get(asset, "pivot") : NULL;
    EXPECT(profile && (person || support || constructed || primitives || mascot) && asset_name && strcmp(asset_name->string, name) == 0 &&
               (mascot ? construction && !library && !sc_json_get(asset, "package") && !sc_json_get(asset, "recipes")
                       : sc_json_get(asset, "package") && sc_json_get(asset, "recipes") &&
                             (primitives || stacked_person ? construction && !library : support ? library != construction : library && !construction)) &&
               (!person || sc_json_get(asset, "person")) &&
               ((face || strcmp(name, "prop-collectible-head") == 0) == (pivot != NULL) || primitives || mascot),
           "the profile and the provenance in the asset's extras");

    // Triangle meshes: positions with bounds, normals, 16-bit indices, a material per primitive; one mesh for static
    // art; for a person the body (Field's distant body too) and six mouths, every vertex on one joint.
    cgltf_size want_meshes = person ? (field_person ? 8u : 7u) : support ? support_meshes : whaley ? 6u : 1u;
    EXPECT(data->meshes_count == want_meshes, "%zu mesh(es), %zu", (size_t)want_meshes, (size_t)data->meshes_count);
    const cgltf_skin *skin = data->skins_count == 1 ? &data->skins[0] : NULL;
    cgltf_size joint_count = field_person ? 24 : 28;
    if (person) {
        EXPECT(skin && skin->joints_count == joint_count && skin->inverse_bind_matrices && skin->inverse_bind_matrices->count == joint_count &&
                   skin->inverse_bind_matrices->type == cgltf_type_mat4 && skin->skeleton && skin->skeleton == skin->joints[0] &&
                   skin->joints[0]->name && strcmp(skin->joints[0]->name, "hips") == 0 &&
                   (field_person || (skin->joints[24]->name && strcmp(skin->joints[24]->name, "hinge.elbow.L") == 0 &&
                                     skin->joints[24]->parent == skin->joints[0])),
               "one skin over %zu joints rooted at the hips, with their inverse bind matrices", (size_t)joint_count);
        for (cgltf_size i = 0; i < data->nodes_count; i++) {
            const cgltf_node *node = &data->nodes[i];
            if (node->mesh) {
                EXPECT(node->skin == skin && !node->parent && !node->has_translation && !node->has_rotation,
                       "mesh node %s: at the root, untransformed, bound to the skin", node->name ? node->name : "(unnamed)");
            }
        }
    } else {
        EXPECT(data->skins_count == 0, "static art has no skin");
    }
    cgltf_size vertices = 0, triangles = 0;
    for (cgltf_size m = 0; m < data->meshes_count; m++) {
        for (cgltf_size p = 0; p < data->meshes[m].primitives_count; p++) {
            const cgltf_primitive *prim = &data->meshes[m].primitives[p];
            const cgltf_accessor *position = NULL, *normal = NULL, *joints = NULL, *weights = NULL;
            for (cgltf_size a = 0; a < prim->attributes_count; a++) {
                position = prim->attributes[a].type == cgltf_attribute_type_position ? prim->attributes[a].data : position;
                normal = prim->attributes[a].type == cgltf_attribute_type_normal ? prim->attributes[a].data : normal;
                joints = prim->attributes[a].type == cgltf_attribute_type_joints ? prim->attributes[a].data : joints;
                weights = prim->attributes[a].type == cgltf_attribute_type_weights ? prim->attributes[a].data : weights;
            }
            if (person && skin && joints && weights && position) {
                // Joints as unsigned bytes within the skin, weights as normalized bytes, the whole weight on one joint.
                bool bound = joints->component_type == cgltf_component_type_r_8u && joints->type == cgltf_type_vec4 &&
                             weights->component_type == cgltf_component_type_r_8u && weights->normalized && weights->type == cgltf_type_vec4 &&
                             joints->count == position->count && weights->count == position->count;
                for (cgltf_size v = 0; bound && v < position->count; v++) {
                    cgltf_uint j[4] = {0};
                    float w[4] = {0};
                    bound = cgltf_accessor_read_uint(joints, v, j, 4) && cgltf_accessor_read_float(weights, v, w, 4) && j[0] < skin->joints_count && w[0] == 1 && w[1] == 0 && w[2] == 0 && w[3] == 0;
                }
                EXPECT(bound, "mesh %zu primitive %zu: every vertex wholly on one of the skin's joints", (size_t)m, (size_t)p);
            } else {
                EXPECT(!person && !joints && !weights, "mesh %zu primitive %zu: joints and weights exactly where a skin binds them", (size_t)m,
                       (size_t)p);
            }
            bool ok = prim->type == cgltf_primitive_type_triangles && prim->material && prim->indices && position && normal &&
                      position->has_min && position->has_max && position->type == cgltf_type_vec3 && normal->count == position->count &&
                      prim->indices->component_type == cgltf_component_type_r_16u && prim->indices->count % 3 == 0 && position->count <= 65535;
            EXPECT(ok, "primitive %zu: triangles, bounded positions, normals, 16-bit indices and a material", (size_t)p);
            if (ok) {
                vertices += position->count;
                triangles += prim->indices->count / 3;
                // Every normal is a unit vector, every position inside its accessor's bounds.
                bool unit = true, inside = true;
                for (cgltf_size v = 0; v < position->count; v++) {
                    float n[3], q[3];
                    cgltf_accessor_read_float(normal, v, n, 3);
                    cgltf_accessor_read_float(position, v, q, 3);
                    float length = n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
                    unit = unit && length > 0.999f && length < 1.001f;
                    for (int c = 0; c < 3; c++) {
                        inside = inside && q[c] >= position->min[c] && q[c] <= position->max[c];
                    }
                }
                EXPECT(unit && inside, "primitive %zu: unit normals, positions within bounds", (size_t)p);
            }
        }
    }
    EXPECT((double)vertices == sc_json_get(entry, "vertices")->number && (double)triangles == sc_json_get(entry, "triangles")->number,
           "%zu vertices and %zu triangles, as assets.json says", (size_t)vertices, (size_t)triangles);

    // The finishes: metallic-roughness everywhere, emissive slots unlit, glass blended, every face double-sided. People's
    // paints are matte cloth with back faces culled, as the app draws them; a Revision 1 package's are SimpleMaterials
    // (roughness 0), culled too.
    float people_roughness = field && !stacked_person ? 0.82f : 0.0f;
    for (cgltf_size i = 0; painted && i < data->materials_count; i++) {
        const cgltf_material *m = &data->materials[i];
        EXPECT(m->name && m->has_pbr_metallic_roughness && !m->double_sided && !m->unlit && m->alpha_mode == cgltf_alpha_mode_opaque &&
                   m->pbr_metallic_roughness.roughness_factor == people_roughness && m->pbr_metallic_roughness.metallic_factor == 0,
               "paint %s: roughness %g, opaque, culled", m->name ? m->name : "(unnamed)", (double)people_roughness);
    }
    for (cgltf_size i = 0; (primitives || mascot) && i < data->materials_count; i++) {
        // SimpleMaterial (roughness 0, metallic 0 or 1) or UnlitMaterial, opaque, culled, the paint's sRGB in the extras.
        const cgltf_material *m = &data->materials[i];
        sc_json *extras = extras_of(data, &m->extras);
        const sc_json *finish = extras ? sc_json_get(extras, "finish") : NULL, *srgb = extras ? sc_json_get(extras, "srgb") : NULL;
        bool unlit = finish && strcmp(finish->string, "unlit") == 0, metal = finish && strcmp(finish->string, "metal") == 0;
        bool simple = finish && strcmp(finish->string, "simple") == 0;
        bool painted_as = srgb && srgb->type == SC_JSON_ARRAY && srgb->count == 3 && sc_json_get(extras, "paint") && sc_json_get(extras, "colour");
        EXPECT(m->name && m->has_pbr_metallic_roughness && !m->double_sided && m->alpha_mode == cgltf_alpha_mode_opaque && m->unlit == unlit &&
                   (daylight ? unlit : unlit || metal || simple) && painted_as && m->pbr_metallic_roughness.metallic_factor == (metal ? 1.0f : 0.0f) &&
                   (unlit || m->pbr_metallic_roughness.roughness_factor == 0),
               "material %s: a %s paint as RealityKit makes it, culled", m->name ? m->name : "(unnamed)", finish ? finish->string : "(none)");
        sc_json_free(extras);
    }
    for (cgltf_size i = 0; !painted && !primitives && !mascot && i < data->materials_count; i++) {
        const cgltf_material *m = &data->materials[i];
        sc_json *extras = extras_of(data, &m->extras);
        const sc_json *finish = extras ? sc_json_get(extras, "finish") : NULL;
        bool emissive = finish && strcmp(finish->string, "emissive") == 0, glass = finish && strcmp(finish->string, "glass") == 0;
        EXPECT(m->name && m->has_pbr_metallic_roughness && m->double_sided && m->unlit == emissive &&
                   (m->alpha_mode == cgltf_alpha_mode_blend) == glass && finish,
               "material %s: its %s finish as the profile writes it", m->name ? m->name : "(unnamed)", finish ? finish->string : "(none)");
        sc_json_free(extras);
    }

    if (support) {
        // One scene of the mesh nodes, untransformed, in mesh order; the frame in the asset's extras.
        const sc_json *frame = asset ? sc_json_get(asset, "frame") : NULL;
        bool roots = data->scenes_count == 1 && data->scenes[0].nodes_count == support_meshes && frame &&
                     strcmp(frame->string, sc_json_get(entry, "frame")->string) == 0;
        for (cgltf_size i = 0; roots && i < support_meshes; i++) {
            const cgltf_node *node = data->scenes[0].nodes[i];
            roots = node->mesh == &data->meshes[i] && !node->parent && !node->has_translation && !node->has_rotation && !node->skin;
        }
        EXPECT(roots, "one scene: the %zu mesh nodes, untransformed, in the %s frame", (size_t)support_meshes, sc_json_get(entry, "frame")->string);
    } else if (mascot) {
        // One scene with one root holding the body's mesh; Whaley's five moving parts are its children, a mesh each, the
        // fins' and the tail's hinges at their translations, the eyes untransformed. Every node names its frame.
        const cgltf_node *root = data->scenes_count == 1 && data->scenes[0].nodes_count == 1 ? data->scenes[0].nodes[0] : NULL;
        bool tree = root && root->mesh == &data->meshes[0] && root->name && strcmp(root->name, name) == 0 && !root->has_translation &&
                    !root->has_rotation && root->children_count == (whaley ? 5u : 0u);
        for (cgltf_size i = 0; tree && i < root->children_count; i++) {
            const cgltf_node *c = root->children[i];
            sc_json *e = extras_of(data, &c->extras);
            const sc_json *motion = e ? sc_json_get(e, "motion") : NULL, *pivot_at = e ? sc_json_get(e, "pivot") : NULL;
            bool hinge = motion && (strcmp(motion->string, "fin") == 0 || strcmp(motion->string, "tail") == 0);
            tree = c->mesh == &data->meshes[i + 1] && !c->has_rotation && !c->has_scale && c->has_translation == hinge && e && sc_json_get(e, "frame") &&
                   (!hinge || (pivot_at && pivot_at->count == 3 && (float)pivot_at->items[0]->number == c->translation[0] &&
                               (float)pivot_at->items[1]->number == c->translation[1] && (float)pivot_at->items[2]->number == c->translation[2]));
            sc_json_free(e);
        }
        sc_json *node_extras = root ? extras_of(data, &root->extras) : NULL;
        const sc_json *frame = node_extras ? sc_json_get(node_extras, "frame") : NULL;
        EXPECT(tree && frame && strcmp(frame->string, sc_json_get(entry, "frame")->string) == 0,
               "one scene: the %s root and its moving parts, each hinge at its translation", name);
        sc_json_free(node_extras);
    } else if (person) {
        // One scene: the skeleton's root and the mesh nodes; the frame in the asset's extras.
        const sc_json *frame = asset ? sc_json_get(asset, "frame") : NULL;
        EXPECT(data->scenes_count == 1 && data->scenes[0].nodes_count == want_meshes + 1 && frame &&
                   strcmp(frame->string, sc_json_get(entry, "frame")->string) == 0,
               "one scene: the skeleton and the %zu meshes, in the %s frame", (size_t)want_meshes, sc_json_get(entry, "frame")->string);
    } else {
        // One scene with one root, named for the asset, whose extras name its frame.
        const cgltf_node *root = data->scenes_count == 1 && data->scenes[0].nodes_count == 1 ? data->scenes[0].nodes[0] : NULL;
        sc_json *node_extras = root ? extras_of(data, &root->extras) : NULL;
        const sc_json *frame = node_extras ? sc_json_get(node_extras, "frame") : NULL;
        EXPECT(root && root->mesh == &data->meshes[0] && frame && strcmp(frame->string, sc_json_get(entry, "frame")->string) == 0,
               "one scene whose root holds the mesh in the %s frame", sc_json_get(entry, "frame")->string);
        bool placed = strcmp(name, "board") == 0 || trim;
        EXPECT(root && root->has_translation == placed && root->has_rotation == placed && !root->has_scale && !root->has_matrix,
               "only the board and its trim are placed");
        sc_json_free(node_extras);
    }
    sc_json_free(asset);
    cgltf_free(data);
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: stadium_gltf_check ASSET_DIR\n");
        return 2;
    }
    char path[1024], error[256];
    snprintf(path, sizeof path, "%s/assets.json", argv[1]);
    sc_json *manifest = sc_json_read_file(path, error, sizeof error);
    const sc_json *assets = manifest ? sc_json_get(manifest, "assets") : NULL;
    if (!assets || assets->type != SC_JSON_OBJECT || assets->count == 0) {
        fprintf(stderr, "stadium_gltf_check: %s: %s\n", path, manifest ? "no assets" : error);
        sc_json_free(manifest);
        return 1;
    }
    const sc_json *profile = sc_json_get(manifest, "profile");
    bool field = profile && profile->type == SC_JSON_STRING && strcmp(profile->string, "stadium-glb-1") == 0;
    for (int i = 0; i < assets->count; i++) {
        int before = failures;
        check_file(argv[1], assets->keys[i], assets->items[i], field);
        printf("%-9s %s\n", failures == before ? "ok" : "FAIL", sc_json_get(assets->items[i], "file")->string);
    }
    printf("cgltf %s: %d files, %d checks, %d failed\n", "1.15", assets->count, checks, failures);
    sc_json_free(manifest);
    return failures == 0 ? 0 : 1;
}
