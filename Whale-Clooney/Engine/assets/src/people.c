// The people as rigged assets (see stadium/people.h).
//
// The joints' transforms come straight from the parts: each joint takes its rotation from one part whose frame it
// shares (the chest or the first band for the spine, the hand for the forearm, ...) and its origin from the posed
// skeleton or that part's centre. Field uses its own cheek, cloth and detail meshes in the same part frames.

#include "stadium/people.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/features.h"
#include "stadium/shirt.h"
#include "stadium/stacked.h"

const char *const sc_person_joint_names[SC_PERSON_MAX_JOINTS] = {
    "hips",       "spine",      "neck",      "head",      "eye.L",   "eye.R",   "scarf",  "shoulder.L",
    "shoulder.R", "upperarm.L", "upperarm.R", "forearm.L", "forearm.R", "thumb.L", "thumb.R", "thigh.L",
    "thigh.R",    "shin.L",     "shin.R",    "foot.L",    "foot.R",  "sole.L",  "sole.R", "skirt",
    "hinge.elbow.L", "hinge.elbow.R", "hinge.knee.L", "hinge.knee.R"};

const int sc_person_joint_parents[SC_PERSON_MAX_JOINTS] = {
    -1,                                                       // hips
    SC_JOINT_HIPS,                                            // spine
    SC_JOINT_SPINE,       SC_JOINT_SPINE,                     // neck, head
    SC_JOINT_HEAD,        SC_JOINT_HEAD,                      // eyes
    SC_JOINT_SPINE,                                           // scarf
    SC_JOINT_SPINE,       SC_JOINT_SPINE,                     // shoulders
    SC_JOINT_SPINE,       SC_JOINT_SPINE,                     // upper arms
    SC_JOINT_UPPERARM_L,  SC_JOINT_UPPERARM_R,                // forearms
    SC_JOINT_FOREARM_L,   SC_JOINT_FOREARM_R,                 // thumbs
    SC_JOINT_HIPS,        SC_JOINT_HIPS,                      // thighs
    SC_JOINT_HIPS,        SC_JOINT_HIPS,                      // shins
    SC_JOINT_SHIN_L,      SC_JOINT_SHIN_R,                    // feet
    SC_JOINT_FOOT_L,      SC_JOINT_FOOT_R,                    // soles
    SC_JOINT_HIPS,                                            // skirt
    SC_JOINT_HIPS,        SC_JOINT_HIPS,                      // elbow hinges
    SC_JOINT_HIPS,        SC_JOINT_HIPS,                      // knee hinges
};

int sc_person_joint_count(const sc_person *p) { return p->stacked ? SC_PERSON_MAX_JOINTS : SC_PERSON_JOINTS; }

const char *const sc_person_paint_names[SC_PERSON_PAINTS] = {"skin", "shirt", "lower", "shoes", "hair", "accent", "ink", "open", "tongue", "sole"};

bool sc_person_joint_stretches(int joint) {
    return joint == SC_JOINT_NECK || joint == SC_JOINT_THIGH_L || joint == SC_JOINT_THIGH_R || joint == SC_JOINT_SKIRT;
}

// MARK: Reading a person from a package

static const char *string_at(const sc_json *o, const char *key) {
    const sc_json *v = o ? sc_json_get(o, key) : NULL;
    return v && v->type == SC_JSON_STRING ? v->string : NULL;
}

static bool failf(char *error, size_t size, const char *message, const char *detail) {
    if (error && size) {
        snprintf(error, size, "%s%s%s", message, detail ? ": " : "", detail ? detail : "");
    }
    return false;
}

static int index_of(const char *const *names, const char *name) {
    for (int i = 0; name && names[i]; i++) {
        if (strcmp(names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

/// SkinRecipe.paint: three numbers in 0...1.
static bool paint(const sc_json *v, float out[3]) {
    if (!v || v->type != SC_JSON_ARRAY || v->count != 3) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        const sc_json *c = v->items[i];
        if (c->type != SC_JSON_NUMBER || !isfinite(c->number) || c->number < 0 || c->number > 1) {
            return false;
        }
        out[i] = (float)c->number;
    }
    return true;
}

static const sc_json *people_list(const sc_package *p, const char *role) {
    const sc_json *list = sc_json_get(sc_json_get(sc_package_manifest(p), "roles"), role);
    return list && list->type == SC_JSON_ARRAY ? list : NULL;
}

int sc_person_count(const sc_package *p, const char *role) {
    const sc_json *list = people_list(p, role);
    return list ? list->count : 0;
}

void sc_person_seated(const sc_person *p, int pose, float head_height, const float *seat, const fc_hand_targets *targets, fc_skeleton *out) {
    if (p->stacked) {
        sc_stacked_seated(&p->build, pose, head_height, seat, targets, out);
    } else {
        fc_figure_seated(&p->build, pose, head_height, seat, targets, out);
    }
}

void sc_person_standing(const sc_person *p, int pose, float crouch, float side, const fc_hand_targets *targets, fc_skeleton *out) {
    if (p->stacked) {
        sc_stacked_standing(&p->build, pose, crouch, side, targets, out);
    } else {
        fc_figure_standing_leaning(&p->build, pose, crouch, side, targets, out);
    }
}

void sc_person_support_feet(const sc_person *p, fc_skeleton *s) {
    if (p->stacked) {
        sc_stacked_support_feet(&p->build, s);
    } else {
        // FieldFigures.supportFeet passes SupportArt.wheelchairSeat, 0.48 m (SC_WHEELCHAIR_SEAT).
        fc_figure_support_feet(&p->build, 0.48f, s);
    }
}

/// Sample a five-point lip at seven positions using a Catmull-Rom spline in face space.
/// Endpoints and the middle stay on the authored marks. Project after interpolation so that
/// even a wide smile follows the cheek instead of cutting a chord through it.
static void curved_lip(const sc_person *p, const fc_skeleton *s, const float lip[5][2], float shift, float out[][3]) {
    _Static_assert(FC_STRIP_POINTS >= 7, "a curved lip fits the mouth strip");
    for (int i = 0; i < 7; i++) {
        int j = i * 2 / 3;
        float t = (float)(i * 2 % 3) / 3, q[2];
        for (int k = 0; k < 2; k++) {
            float a = lip[j ? j - 1 : 0][k], b = lip[j][k], c = lip[j < 4 ? j + 1 : 4][k], d = lip[j < 3 ? j + 2 : 4][k];
            q[k] = b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
        }
        fc_figure_face_point(&p->build, s, q[0], q[1] + shift, 0.004f, out[i]);
    }
}

int sc_person_mouth(const sc_person *p, const fc_skeleton *s, int signal, fc_face_strip *out, int cap) {
    if (p->stacked) {
        return sc_stacked_mouth(&p->build, &p->face, s, signal, out, cap);
    }
    int count = fc_figure_mouth(&p->build, &p->face, s, signal, out, cap);
    if (count > 0 && out->upperCount == 5 && out->lowerCount == 5) {
        sc_mouth_shape shapes[2];
        sc_face_art_mouths(signal, true, shapes);
        const sc_mouth_shape *m = shapes;
        float shift = p->face.mouthHeight + 0.45f + fc_figure_mouth_shift(signal);
        curved_lip(p, s, m->upper, shift, out->upper);
        curved_lip(p, s, m->lower, shift, out->lower);
        out->upperCount = out->lowerCount = 7;
    }
    return count;
}

/// The rest pose for the files: seated at a 0.45 m seat, or standing in the stance.
static void rest_pose(const sc_person *p, fc_skeleton *out) {
    if (p->standing) {
        sc_person_standing(p, FC_POSE_STANCE, 0, 0, NULL, out);
    } else {
        float seat = 0.45f;
        sc_person_seated(p, FC_POSE_SEATED, 0, &seat, NULL, out);
    }
}

static bool rest_data(sc_person *p);

bool sc_person_load(const sc_package *pkg, const char *role, int index, sc_person *out, char *error, size_t size) {
    memset(out, 0, sizeof *out);
    const sc_json *list = people_list(pkg, role);
    if (!list || index < 0 || index >= list->count) {
        return failf(error, size, "no such person", role);
    }
    const sc_json *entry = list->items[index];
    const char *variant = string_at(entry, "variant"), *world = string_at(entry, "world"), *expressions = string_at(entry, "expressions");
    const sc_json *figure = sc_package_recipe_named(pkg, world, NULL), *faces = sc_package_recipe_named(pkg, expressions, NULL);
    if (!variant || !figure || !faces) {
        return failf(error, size, "a person without its world or expressions recipe", variant);
    }
    const char *generator = string_at(figure, "generator"), *style = string_at(figure, "style");
    if (!generator || strcmp(generator, "figure") != 0 || !style || (strcmp(style, "rounded") != 0 && strcmp(style, "stacked") != 0)) {
        return failf(error, size, "not a figure recipe in a style the rig knows", world);
    }
    out->stacked = strcmp(style, "stacked") == 0;
    snprintf(out->role, sizeof out->role, "%s", role);
    snprintf(out->variant, sizeof out->variant, "%s", variant);
    snprintf(out->world, sizeof out->world, "%s", world);
    snprintf(out->expressions, sizeof out->expressions, "%s", expressions);
    // Athletes rest standing; spectators sit.
    out->standing = strncmp(role, "field.", 6) == 0;

    const sc_json *parameters = sc_json_get(figure, "parameters");
    const sc_json *build = sc_json_get(parameters, "build"), *look = sc_json_get(parameters, "look");
    static const char *const keys[] = {"head",     "width",   "depth",     "neck", "torso", "thigh", "shin", "foot",
                                       "upperArm", "forearm", "shoulders", "hips", "chest", "limb",  "lean", NULL};
    float values[15];
    for (int i = 0; keys[i]; i++) {
        const sc_json *v = sc_json_get(build, keys[i]);
        if (!v || v->type != SC_JSON_NUMBER) {
            return failf(error, size, "a build without", keys[i]);
        }
        values[i] = (float)v->number;
    }
    out->build = (fc_figure_build){values[0], values[1], values[2],  values[3],  values[4],  values[5],  values[6], values[7],
                                   values[8], values[9], values[10], values[11], values[12], values[13], values[14]};
    // The library's enums follow the Swift declarations' order.
    static const char *const hair[] = {"crop", "short", "long", "bun", "curly", "bald", NULL};
    static const char *const sleeves[] = {"short", "long", NULL};
    static const char *const legwear[] = {"trousers", "shorts", "skirt", NULL};
    static const char *const accessory[] = {"none", "cap", "glasses", "sunhat", "headband", "scarf", NULL};
    static const char *const pattern[] = {"plain", "bands", "stripe", "panel", "band", "sides", NULL};
    out->look = (fc_figure_look){index_of(hair, string_at(look, "hairStyle")), index_of(sleeves, string_at(look, "sleeves")),
                                 index_of(legwear, string_at(look, "legwear")), index_of(accessory, string_at(look, "accessory")),
                                 index_of(pattern, string_at(look, "pattern"))};
    if (out->look.hair < 0 || out->look.sleeves < 0 || out->look.legwear < 0 || out->look.accessory < 0 || out->look.pattern < 0) {
        return failf(error, size, "a look the library does not know", world);
    }
    static const char *const colours[] = {"skin", "shirt", "lower", "shoes", "hair", "accent", NULL};
    for (int i = 0; colours[i]; i++) {
        if (!paint(sc_json_get(look, colours[i]), out->colours[i])) {
            return failf(error, size, "a look without the colour", colours[i]);
        }
    }

    // FaceSheet: its numbers and colours, with the app's defaults.
    const sc_json *fp = sc_json_get(faces, "parameters");
    const struct {
        const char *key;
        float fallback;
    } face[] = {{"pupil", 0.075f}, {"eyeSpacing", 0.34f}, {"eyeHeight", 0.1f}, {"mouthHeight", -0.45f}};
    float f[4];
    for (int i = 0; i < 4; i++) {
        const sc_json *v = sc_json_get(fp, face[i].key);
        f[i] = v && v->type == SC_JSON_NUMBER ? (float)v->number : face[i].fallback;
    }
    out->face = (fc_face_sheet){f[0], f[1], f[2], f[3]};
    static const float ink[3] = {0.07f, 0.07f, 0.07f}, open[3] = {0.36f, 0.11f, 0.11f}, tongue[3] = {0.88f, 0.38f, 0.48f};
    if (!paint(sc_json_get(fp, "ink"), out->colours[FC_PAINT_INK])) {
        memcpy(out->colours[FC_PAINT_INK], ink, sizeof ink);
    }
    if (!paint(sc_json_get(fp, "open"), out->colours[FC_PAINT_OPEN])) {
        memcpy(out->colours[FC_PAINT_OPEN], open, sizeof open);
    }
    if (!paint(sc_json_get(fp, "tongue"), out->colours[FC_PAINT_TONGUE])) {
        memcpy(out->colours[FC_PAINT_TONGUE], tongue, sizeof tongue);
    }
    fc_figure_sole_colour(out->colours[FC_PAINT_SHOES], out->colours[FC_PAINT_SOLE]);

    return rest_data(out) || failf(error, size, "a part the rig does not know", variant);
}

/// The rest skeleton and the stretching joints' rest lengths, for a person whose build, look and face are set.
static bool rest_data(sc_person *p) {
    rest_pose(p, &p->rest);
    fc_part parts[96];
    int joint_of[96];
    int n = sc_person_parts(p, &p->rest, 0, 0, parts, 96, joint_of);
    if (n < 0) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (sc_person_joint_stretches(joint_of[i])) {
            p->rest_stretch[joint_of[i]] = parts[i].radii[1];
        }
    }
    return true;
}

bool sc_person_from_extras(const sc_json *person, sc_person *out, char *error, size_t size) {
    memset(out, 0, sizeof *out);
    const char *role = string_at(person, "role"), *variant = string_at(person, "variant"), *rest = string_at(person, "rest");
    const sc_json *build = sc_json_get(person, "build"), *look = sc_json_get(person, "look"), *face = sc_json_get(person, "face");
    if (!role || !variant || !rest || !build || !look || !face) {
        return failf(error, size, "not a person's extras", variant);
    }
    snprintf(out->role, sizeof out->role, "%s", role);
    snprintf(out->variant, sizeof out->variant, "%s", variant);
    out->standing = strcmp(rest, "standing") == 0;
    // Field's files predate the style, which is rounded.
    const char *style = string_at(person, "style");
    if (style && strcmp(style, "stacked") != 0 && strcmp(style, "rounded") != 0) {
        return failf(error, size, "a style the rig does not know", style);
    }
    out->stacked = style && strcmp(style, "stacked") == 0;
    static const char *const build_keys[] = {"head", "width", "depth", "neck", "torso", "thigh", "shin", "foot", "upperArm", "forearm",
                                             "shoulders", "hips", "chest", "limb", "lean", NULL};
    float v[15];
    for (int i = 0; build_keys[i]; i++) {
        const sc_json *x = sc_json_get(build, build_keys[i]);
        if (!x || x->type != SC_JSON_NUMBER) {
            return failf(error, size, "a build without", build_keys[i]);
        }
        v[i] = (float)x->number;
    }
    out->build = (fc_figure_build){v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], v[13], v[14]};
    static const char *const hair[] = {"crop", "short", "long", "bun", "curly", "bald", NULL};
    static const char *const sleeves[] = {"short", "long", NULL};
    static const char *const legwear[] = {"trousers", "shorts", "skirt", NULL};
    static const char *const accessory[] = {"none", "cap", "glasses", "sunhat", "headband", "scarf", NULL};
    static const char *const pattern[] = {"plain", "bands", "stripe", "panel", "band", "sides", NULL};
    out->look = (fc_figure_look){index_of(hair, string_at(look, "hairStyle")), index_of(sleeves, string_at(look, "sleeves")),
                                 index_of(legwear, string_at(look, "legwear")), index_of(accessory, string_at(look, "accessory")),
                                 index_of(pattern, string_at(look, "pattern"))};
    if (out->look.hair < 0 || out->look.sleeves < 0 || out->look.legwear < 0 || out->look.accessory < 0 || out->look.pattern < 0) {
        return failf(error, size, "a look the library does not know", variant);
    }
    static const char *const face_keys[] = {"pupil", "eyeSpacing", "eyeHeight", "mouthHeight", NULL};
    float f[4];
    for (int i = 0; face_keys[i]; i++) {
        const sc_json *x = sc_json_get(face, face_keys[i]);
        if (!x || x->type != SC_JSON_NUMBER) {
            return failf(error, size, "a face without", face_keys[i]);
        }
        f[i] = (float)x->number;
    }
    out->face = (fc_face_sheet){f[0], f[1], f[2], f[3]};
    return rest_data(out) || failf(error, size, "a part the rig does not know", variant);
}

// MARK: Parts and joints

/// The joint a part rides on, from its name and side (0 left, 1 right, -1 neither); -1 for an unknown part.
static int joint_of_part(const char *name, int side, bool long_sleeves) {
    static const char *const head[] = {"head",     "jaw", "hair", "hair-top", "hair-side", "hair-back", "hair-bun", "ear", "nose",
                                       "cap",      "cap-band", "cap-brim", "hat", "hat-brim", "headband", "glasses", NULL};
    if (index_of(head, name) >= 0) {
        return SC_JOINT_HEAD;
    }
    static const char *const spine[] = {"collar", "chest", "belly", "stripe", "side-band", NULL};
    if (index_of(spine, name) >= 0) {
        return SC_JOINT_SPINE;
    }
    if (strcmp(name, "neck") == 0) {
        return SC_JOINT_NECK;
    }
    if (strcmp(name, "pelvis") == 0) {
        return SC_JOINT_HIPS;
    }
    if (strcmp(name, "scarf") == 0) {
        return SC_JOINT_SCARF;
    }
    if (strcmp(name, "skirt") == 0) {
        return SC_JOINT_SKIRT;
    }
    if (side < 0 || side > 1) {
        return -1;
    }
    if (strcmp(name, "pupil") == 0) {
        return SC_JOINT_EYE_L + side;
    }
    if (strcmp(name, "shoulder") == 0) {
        return SC_JOINT_SHOULDER_L + side;
    }
    if (strcmp(name, "arm") == 0 || strcmp(name, "upper-arm") == 0) {
        return SC_JOINT_UPPERARM_L + side;
    }
    // A short sleeve's opening rings the upper arm; a long one's rings the forearm.
    if (strcmp(name, "cuff") == 0 || strcmp(name, "sleeve-end") == 0) {
        return (long_sleeves ? SC_JOINT_FOREARM_L : SC_JOINT_UPPERARM_L) + side;
    }
    static const char *const forearm[] = {"forearm", "wrist", "hand", "fingers", NULL};
    if (index_of(forearm, name) >= 0) {
        return SC_JOINT_FOREARM_L + side;
    }
    static const struct {
        const char *name;
        int joint;
    } legs[] = {{"thumb", SC_JOINT_THUMB_L}, {"thigh", SC_JOINT_THIGH_L}, {"shin", SC_JOINT_SHIN_L}, {"hem", SC_JOINT_SHIN_L},
                {"foot", SC_JOINT_FOOT_L},   {"sole", SC_JOINT_SOLE_L}};
    for (size_t i = 0; i < sizeof legs / sizeof legs[0]; i++) {
        if (strcmp(name, legs[i].name) == 0) {
            return legs[i].joint + side;
        }
    }
    return -1;
}

/// A stacked figure's parts on their joints: sc_stacked_parts lists the head and its parts, the neck, the scarf, the
/// three bands and the pelvis, then each side from its upper arm (upper arm, forearm, hand, thigh, shin, foot and the
/// elbow's and knee's hinges), then the skirt, then the pupils left and right.
static int stacked_parts(const sc_person *p, const fc_skeleton *s, float gaze_x, float gaze_y, fc_part *parts, int cap, int *joint_of) {
    int n = sc_stacked_parts(&p->build, &p->look, &p->face, s, gaze_x, gaze_y, parts, cap);
    if (n > cap) {
        return -1;
    }
    static const struct {
        const char *name;
        int joint;
    } sided[] = {{"upper-arm", SC_JOINT_UPPERARM_L}, {"forearm", SC_JOINT_FOREARM_L}, {"hand", SC_JOINT_FOREARM_L},
                 {"thigh", SC_JOINT_THIGH_L},        {"shin", SC_JOINT_SHIN_L},       {"foot", SC_JOINT_FOOT_L}};
    static const char *const head[] = {"head", "hair", "hair-back", "hair-bun", "ear", "cap", "cap-brim", "hat", "hat-brim", "headband",
                                       "glasses", NULL};
    int side = -1, pupils = 0, hinges = 0;
    for (int i = 0; i < n; i++) {
        const char *name = parts[i].name;
        int joint = -1;
        if (index_of(head, name) >= 0) {
            joint = SC_JOINT_HEAD;
        } else if (strcmp(name, "neck") == 0) {
            joint = SC_JOINT_NECK;
        } else if (strcmp(name, "scarf") == 0) {
            joint = SC_JOINT_SCARF;
        } else if (strcmp(name, "band") == 0) {
            joint = SC_JOINT_SPINE;
        } else if (strcmp(name, "pelvis") == 0) {
            joint = SC_JOINT_HIPS;
        } else if (strcmp(name, "skirt") == 0) {
            joint = SC_JOINT_SKIRT;
        } else if (strcmp(name, "pupil") == 0 && pupils < 2) {
            joint = SC_JOINT_EYE_L + pupils++;
        } else if (strcmp(name, "hinge") == 0 && side >= 0 && side < 2) {
            // Each side's elbow, then its knee.
            joint = (hinges++ % 2 == 0 ? SC_JOINT_HINGE_ELBOW_L : SC_JOINT_HINGE_KNEE_L) + side;
        } else {
            if (strcmp(name, "upper-arm") == 0) {
                side++;
            }
            for (size_t k = 0; k < sizeof sided / sizeof sided[0] && side >= 0 && side < 2; k++) {
                joint = strcmp(name, sided[k].name) == 0 ? sided[k].joint + side : joint;
            }
        }
        joint_of[i] = joint;
        if (joint < 0) {
            return -1;
        }
    }
    return n;
}

int sc_person_parts(const sc_person *p, const fc_skeleton *s, float gaze_x, float gaze_y, fc_part *parts, int cap, int *joint_of) {
    if (p->stacked) {
        return stacked_parts(p, s, gaze_x, gaze_y, parts, cap, joint_of);
    }
    int n = fc_figure_parts(&p->build, &p->look, &p->face, s, gaze_x, gaze_y, parts, cap);
    if (n > cap) {
        return -1;
    }
    // fc_figure_parts lists the head, neck and trunk, then each side from its shoulder (left, then right), then the
    // skirt, then the pupils left and right.
    int side = -1, pupils = 0;
    bool long_sleeves = p->look.sleeves == FC_SLEEVES_LONG;
    for (int i = 0; i < n; i++) {
        const char *name = parts[i].name;
        int at = side;
        if (strcmp(name, "shoulder") == 0) {
            at = ++side;
        } else if (strcmp(name, "skirt") == 0) {
            at = -1;
        } else if (strcmp(name, "pupil") == 0) {
            at = pupils++;
        }
        joint_of[i] = joint_of_part(name, at, long_sleeves);
        if (joint_of[i] < 0) {
            return -1;
        }
    }
    return n;
}

typedef struct frame {
    double origin[3], axes[3][3];
    float stretch;
} frame;

static void from_part(const fc_part *part, frame *f) {
    for (int k = 0; k < 3; k++) {
        f->origin[k] = part->centre[k];
        f->axes[0][k] = part->ax[k];
        f->axes[1][k] = part->ay[k];
        f->axes[2][k] = part->az[k];
    }
    f->stretch = 1;
}

static void at_point(frame *f, const float p[3]) {
    for (int k = 0; k < 3; k++) {
        f->origin[k] = p[k];
    }
}

static void upright(frame *f, const float p[3]) {
    memset(f, 0, sizeof *f);
    at_point(f, p);
    f->axes[0][0] = f->axes[1][1] = f->axes[2][2] = 1;
    f->stretch = 1;
}

/// A frame's rotation as a unit quaternion (x, y, z, w); the axes are the rotation matrix's columns.
static void quaternion(const frame *f, float q[4]) {
    const double(*a)[3] = (const double(*)[3])f->axes;
    // m[row][column]: column k is axis k.
    double m00 = a[0][0], m11 = a[1][1], m22 = a[2][2], trace = m00 + m11 + m22, x, y, z, w;
    if (trace > 0) {
        double s = sqrt(trace + 1) * 2;
        w = s / 4, x = (a[1][2] - a[2][1]) / s, y = (a[2][0] - a[0][2]) / s, z = (a[0][1] - a[1][0]) / s;
    } else if (m00 > m11 && m00 > m22) {
        double s = sqrt(1 + m00 - m11 - m22) * 2;
        w = (a[1][2] - a[2][1]) / s, x = s / 4, y = (a[1][0] + a[0][1]) / s, z = (a[2][0] + a[0][2]) / s;
    } else if (m11 > m22) {
        double s = sqrt(1 + m11 - m00 - m22) * 2;
        w = (a[2][0] - a[0][2]) / s, x = (a[1][0] + a[0][1]) / s, y = s / 4, z = (a[2][1] + a[1][2]) / s;
    } else {
        double s = sqrt(1 + m22 - m00 - m11) * 2;
        w = (a[0][1] - a[1][0]) / s, x = (a[2][0] + a[0][2]) / s, y = (a[2][1] + a[1][2]) / s, z = s / 4;
    }
    double n = sqrt(x * x + y * y + z * z + w * w);
    // One sign for every quaternion, so equal rotations give equal numbers.
    if (w < 0) {
        n = -n;
    }
    q[0] = (float)(x / n), q[1] = (float)(y / n), q[2] = (float)(z / n), q[3] = (float)(w / n);
}

bool sc_person_pose(const sc_person *p, const fc_skeleton *s, float gaze_x, float gaze_y, sc_joint_pose out[SC_PERSON_MAX_JOINTS]) {
    fc_part parts[96];
    int joint_of[96];
    int n = sc_person_parts(p, s, gaze_x, gaze_y, parts, 96, joint_of);
    if (n < 0) {
        return false;
    }
    // The part that sets each joint's frame, by name: the first part of that name on the joint.
    const char *driver[SC_PERSON_MAX_JOINTS] = {NULL};
    driver[SC_JOINT_SPINE] = p->stacked ? "band" : "chest", driver[SC_JOINT_NECK] = "neck", driver[SC_JOINT_HEAD] = "head";
    driver[SC_JOINT_EYE_L] = driver[SC_JOINT_EYE_R] = "pupil";
    driver[SC_JOINT_SHOULDER_L] = driver[SC_JOINT_SHOULDER_R] = "shoulder";
    const char *upper = p->stacked || p->look.sleeves == FC_SLEEVES_LONG ? "upper-arm" : "arm";
    driver[SC_JOINT_UPPERARM_L] = driver[SC_JOINT_UPPERARM_R] = upper;
    driver[SC_JOINT_FOREARM_L] = driver[SC_JOINT_FOREARM_R] = "hand";
    driver[SC_JOINT_THUMB_L] = driver[SC_JOINT_THUMB_R] = "thumb";
    driver[SC_JOINT_THIGH_L] = driver[SC_JOINT_THIGH_R] = "thigh";
    driver[SC_JOINT_SHIN_L] = driver[SC_JOINT_SHIN_R] = "shin";
    driver[SC_JOINT_FOOT_L] = driver[SC_JOINT_FOOT_R] = "foot";
    driver[SC_JOINT_SOLE_L] = driver[SC_JOINT_SOLE_R] = "sole";
    driver[SC_JOINT_SKIRT] = "skirt";
    frame f[SC_PERSON_MAX_JOINTS];
    bool found[SC_PERSON_MAX_JOINTS] = {false};
    for (int i = 0; i < n; i++) {
        int j = joint_of[i];
        if (!found[j] && driver[j] && strcmp(parts[i].name, driver[j]) == 0) {
            from_part(&parts[i], &f[j]);
            found[j] = true;
            if (sc_person_joint_stretches(j)) {
                f[j].stretch = p->rest_stretch[j] > 0 ? parts[i].radii[1] / p->rest_stretch[j] : 1;
            }
        }
    }
    // Joints at the skeleton's own points, turned by their part.
    float h = p->build.head;
    upright(&f[SC_JOINT_HIPS], s->hip);
    found[SC_JOINT_HIPS] = true;
    at_point(&f[SC_JOINT_SPINE], s->hip);
    at_point(&f[SC_JOINT_HEAD], s->head);
    const float scarf[3] = {s->neck[0], s->neck[1] + 0.04f * h, s->neck[2]};
    upright(&f[SC_JOINT_SCARF], scarf);
    found[SC_JOINT_SCARF] = true;
    if (!found[SC_JOINT_SKIRT]) {
        f[SC_JOINT_SKIRT] = f[SC_JOINT_HIPS];
        found[SC_JOINT_SKIRT] = true;
    }
    for (int side = 0; side < 2; side++) {
        at_point(&f[SC_JOINT_UPPERARM_L + side], s->shoulders[side]);
        at_point(&f[SC_JOINT_FOREARM_L + side], s->elbows[side]);
        at_point(&f[SC_JOINT_SHIN_L + side], s->knees[side]);
        at_point(&f[SC_JOINT_FOOT_L + side], s->ankles[side]);
    }
    if (p->stacked) {
        // A stacked figure has no shoulder crowns, thumbs or soles: those joints follow their neighbours and hold
        // nothing. Its hinges stand square to the figure at the elbows and knees.
        for (int side = 0; side < 2; side++) {
            f[SC_JOINT_SHOULDER_L + side] = f[SC_JOINT_UPPERARM_L + side];
            f[SC_JOINT_THUMB_L + side] = f[SC_JOINT_FOREARM_L + side];
            f[SC_JOINT_SOLE_L + side] = f[SC_JOINT_FOOT_L + side];
            found[SC_JOINT_SHOULDER_L + side] = found[SC_JOINT_THUMB_L + side] = found[SC_JOINT_SOLE_L + side] = true;
            upright(&f[SC_JOINT_HINGE_ELBOW_L + side], s->elbows[side]);
            upright(&f[SC_JOINT_HINGE_KNEE_L + side], s->knees[side]);
            found[SC_JOINT_HINGE_ELBOW_L + side] = found[SC_JOINT_HINGE_KNEE_L + side] = true;
        }
    }
    for (int j = 0; j < sc_person_joint_count(p); j++) {
        if (!found[j]) {
            return false;
        }
        for (int k = 0; k < 3; k++) {
            out[j].translation[k] = (float)f[j].origin[k];
            out[j].scale[k] = k == 1 ? f[j].stretch : 1;
        }
        quaternion(&f[j], out[j].rotation);
    }
    return true;
}

static void conjugate_rotate(const float q[4], const double v[3], double out[3]) {
    // Rotate v by the inverse of the unit quaternion q: v + 2w(-u x v) + 2(-u) x (-u x v), u = (x, y, z).
    double ux = -q[0], uy = -q[1], uz = -q[2], w = q[3];
    double tx = 2 * (uy * v[2] - uz * v[1]), ty = 2 * (uz * v[0] - ux * v[2]), tz = 2 * (ux * v[1] - uy * v[0]);
    out[0] = v[0] + w * tx + (uy * tz - uz * ty);
    out[1] = v[1] + w * ty + (uz * tx - ux * tz);
    out[2] = v[2] + w * tz + (ux * ty - uy * tx);
}

void sc_person_local_pose(const sc_joint_pose *world, sc_joint_pose *local, int count) {
    for (int j = 0; j < count; j++) {
        int parent = sc_person_joint_parents[j];
        local[j] = world[j];
        if (parent < 0) {
            continue;
        }
        const float *p = world[parent].rotation, *q = world[j].rotation;
        // conj(p) * q
        double px = -p[0], py = -p[1], pz = -p[2], pw = p[3];
        double r[4] = {pw * q[0] + px * q[3] + py * q[2] - pz * q[1], pw * q[1] - px * q[2] + py * q[3] + pz * q[0],
                       pw * q[2] + px * q[1] - py * q[0] + pz * q[3], pw * q[3] - px * q[0] - py * q[1] - pz * q[2]};
        double n = sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3]);
        if (r[3] < 0) {
            n = -n;
        }
        double d[3] = {world[j].translation[0] - world[parent].translation[0], world[j].translation[1] - world[parent].translation[1],
                       world[j].translation[2] - world[parent].translation[2]}, t[3];
        conjugate_rotate(p, d, t);
        for (int k = 0; k < 4; k++) {
            local[j].rotation[k] = (float)(r[k] / n);
        }
        for (int k = 0; k < 3; k++) {
            local[j].translation[k] = (float)t[k];
        }
    }
}

// MARK: MeshBuilder

/// Swift's Float.pi, rounded toward zero.
#define SWIFT_FLOAT_PI 3.14159250f

// The largest template is the near head. Each intermediate ring uses one vertex per slice.
enum { HEAD_SLICES = 24, HEAD_BANDS = 16, MAX_RING_POINTS = HEAD_SLICES * (HEAD_BANDS - 1) };
typedef struct unit_shape {
    int vertex_count, index_count;
    float positions[3 * (MAX_RING_POINTS + 2)], normals[3 * (MAX_RING_POINTS + 2)];
    uint32_t indices[6 * MAX_RING_POINTS];
} unit_shape;

/// MeshBuilder.makeSphere: the poles and (bands - 1) rings of `slices` points.
static void make_sphere(int slices, int bands, unit_shape *u) {
    int n = 0;
    u->positions[n++] = 0, u->positions[n++] = 1, u->positions[n++] = 0;
    for (int band = 1; band < bands; band++) {
        float phi = (float)band / (float)bands * SWIFT_FLOAT_PI;
        for (int slice = 0; slice < slices; slice++) {
            float theta = (float)slice / (float)slices * 2 * SWIFT_FLOAT_PI;
            u->positions[n++] = sinf(phi) * cosf(theta);
            u->positions[n++] = cosf(phi);
            u->positions[n++] = sinf(phi) * sinf(theta);
        }
    }
    uint32_t bottom = (uint32_t)(n / 3);
    u->positions[n++] = 0, u->positions[n++] = -1, u->positions[n++] = 0;
    u->vertex_count = n / 3;
    memcpy(u->normals, u->positions, sizeof(float) * (size_t)n);
#define AT(band, slice) ((uint32_t)(1 + ((band) - 1) * slices + (slice) % slices))
    int k = 0;
    for (int slice = 0; slice < slices; slice++) {
        u->indices[k++] = 0, u->indices[k++] = AT(1, slice + 1), u->indices[k++] = AT(1, slice);
        for (int band = 1; band < bands - 1; band++) {
            uint32_t a = AT(band, slice), b = AT(band, slice + 1), c = AT(band + 1, slice), d = AT(band + 1, slice + 1);
            uint32_t quad[6] = {a, b, c, b, d, c};
            memcpy(u->indices + k, quad, sizeof quad);
            k += 6;
        }
        u->indices[k++] = AT(bands - 1, slice), u->indices[k++] = AT(bands - 1, slice + 1), u->indices[k++] = bottom;
    }
#undef AT
    u->index_count = k;
}

static float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void cross3(const float a[3], const float b[3], float out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

/// FigureRig.unit: a degenerate vector becomes +y.
static void unit3(float v[3]) {
    float n = sqrtf(dot3(v, v));
    if (n > 1e-6f) {
        v[0] /= n, v[1] /= n, v[2] /= n;
    } else {
        v[0] = 0, v[1] = 1, v[2] = 0;
    }
}

/// MeshBuilder.makeBox: four corners per face, wound counterclockwise seen from outside.
static void make_box(unit_shape *u, bool flat) {
    static const float axes[6][3][3] = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},  {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
                                        {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},  {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
                                        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}}};
    static const float corners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    int v = 0, k = 0;
    // At crowd distance each section of the glasses rim needs just its two visible faces.
    for (int f = flat ? 4 : 0; f < 6; f++) {
        const float *n = axes[f][0], *a = axes[f][1], *b = axes[f][2];
        uint32_t first = (uint32_t)v;
        for (int c = 0; c < 4; c++, v++) {
            for (int i = 0; i < 3; i++) {
                u->positions[3 * v + i] = (flat ? 0 : n[i]) + a[i] * corners[c][0] + b[i] * corners[c][1];
                u->normals[3 * v + i] = n[i];
            }
        }
        float uv[3];
        cross3(a, b, uv);
        bool flip = dot3(uv, n) < 0;
        uint32_t keep[6] = {first, first + 1, first + 2, first, first + 2, first + 3};
        uint32_t flipped[6] = {first, first + 2, first + 1, first, first + 3, first + 2};
        memcpy(u->indices + k, flip ? flipped : keep, sizeof keep);
        k += 6;
    }
    u->vertex_count = v;
    u->index_count = k;
}

/// One continuous lower cheek and jaw. Above the smile the face remains the rig's
/// ellipsoid. Below it the silhouette widens toward the chin, which recedes slightly.
/// Transform each normal by the inverse transpose of the local deformation.
static void make_head(int slices, int bands, unit_shape *u) {
    make_sphere(slices, bands, u);
    for (int i = 0; i < u->vertex_count; i++) {
        float *p = u->positions + 3 * i, *n = u->normals + 3 * i;
        float t = fmaxf(0, (-p[1] - 0.40f) / 0.60f);
        float width = 1 + 0.36f * t * t;
        n[0] /= width;
        n[1] += (2 * t / 0.60f) * (0.36f * p[0] * n[0] + 0.10f * n[2]);
        unit3(n);
        p[0] *= width;
        p[2] += 0.10f * t * t;
    }
}

/// A surface of revolution, from top to bottom in the part's local y frame.
static void make_profile(int slices, const float *radius, const float *height, int count, unit_shape *u) {
    make_sphere(slices, count + 1, u);
    for (int i = 1; i + 1 < u->vertex_count; i++) {
        int r = (i - 1) / slices;
        float *p = u->positions + 3 * i, *n = u->normals + 3 * i;
        float inv = 1 / sqrtf(p[0] * p[0] + p[2] * p[2]);
        float slope = (r ? radius[r - 1] : 0) - (r + 1 < count ? radius[r + 1] : 0);
        float rise = (r ? height[r - 1] : 1) - (r + 1 < count ? height[r + 1] : -1);
        n[0] = p[0] * inv;
        n[1] = -slope / rise;
        n[2] = p[2] * inv;
        p[0] = n[0] * radius[r];
        p[1] = height[r];
        p[2] = n[2] * radius[r];
        unit3(n);
    }
}

/// Round both edges of the cloth band and keep its middle broad enough to meet the crown.
static void make_band(int slices, unit_shape *u) {
    static const float radius[] = {0.86f, 0.985f, 1, 0.985f, 0.86f};
    static const float height[] = {0.97f, 0.78f, 0, -0.78f, -0.97f};
    make_profile(slices, radius, height, 5, u);
}

/// The Field bat's flat end rounds into the barrel, then tapers down to the grip.
static void make_barrel(unit_shape *u) {
    static const float radius[] = {0.76f, 0.93f, 0.99f, 1, 1, 0.94f, 0.87f, 0.77f, 0.61f, 0.49f, 0.43f, 0.42f};
    static const float height[] = {0.999f, 0.989f, 0.97f, 0.92f, 0.55f, 0.31f, 0.10f, -0.10f, -0.40f, -0.65f, -0.91f, -0.995f};
    make_profile(20, radius, height, 12, u);
}

enum { BARREL, SPHERE, DISTANT, BOX, HEAD, DISTANT_HEAD, DETAIL, DISTANT_DETAIL, BAND, DISTANT_BAND, HAIR, FLAT_RIM, SHAPES };
static const unit_shape *shape(int which) {
    static unit_shape shapes[SHAPES];
    static bool ready = false;
    if (!ready) {
        make_barrel(&shapes[BARREL]);
        make_sphere(14, 9, &shapes[SPHERE]);
        make_sphere(10, 6, &shapes[DISTANT]);
        make_box(&shapes[BOX], false);
        make_box(&shapes[FLAT_RIM], true);
        make_head(HEAD_SLICES, HEAD_BANDS, &shapes[HEAD]);
        make_head(12, 8, &shapes[DISTANT_HEAD]);
        make_sphere(8, 5, &shapes[DETAIL]);
        make_sphere(6, 4, &shapes[DISTANT_DETAIL]);
        make_band(24, &shapes[BAND]);
        make_band(10, &shapes[DISTANT_BAND]);
        make_sphere(20, 12, &shapes[HAIR]);
        ready = true;
    }
    return &shapes[which];
}

static sc_person_batch *batch_for(sc_person_batches *b, int paint) {
    for (int i = 0; i < b->count; i++) {
        if (b->batch[i].paint == paint) {
            return &b->batch[i];
        }
    }
    sc_person_batch *out = &b->batch[b->count++];
    memset(out, 0, sizeof *out);
    out->paint = paint;
    return out;
}

static void reserve(sc_person_batch *b, uint32_t vertices, uint32_t indices) {
    if (b->vertex_count + vertices > b->vertex_capacity) {
        while (b->vertex_count + vertices > b->vertex_capacity) {
            b->vertex_capacity = b->vertex_capacity ? 2 * b->vertex_capacity : 256;
        }
        b->positions = realloc(b->positions, sizeof(float) * 3 * b->vertex_capacity);
        b->normals = realloc(b->normals, sizeof(float) * 3 * b->vertex_capacity);
        b->joints = realloc(b->joints, b->vertex_capacity);
    }
    if (b->index_count + indices > b->index_capacity) {
        while (b->index_count + indices > b->index_capacity) {
            b->index_capacity = b->index_capacity ? 2 * b->index_capacity : 512;
        }
        b->indices = realloc(b->indices, sizeof(uint32_t) * b->index_capacity);
    }
}

static void append_part(const fc_part *part, int joint, int form, sc_person_batches *out) {
    bool ellipsoid = form != BOX && form != FLAT_RIM;
    const unit_shape *u = shape(form);
    sc_person_batch *b = batch_for(out, part->slot);
    reserve(b, (uint32_t)u->vertex_count, (uint32_t)u->index_count);
    uint32_t first = b->vertex_count;
    for (int v = 0; v < u->vertex_count; v++) {
        const float *p = u->positions + 3 * v, *n = u->normals + 3 * v;
        float local[3] = {p[0] * part->radii[0], p[1] * part->radii[1], p[2] * part->radii[2]};
        float *pos = b->positions + 3 * b->vertex_count, *nor = b->normals + 3 * b->vertex_count;
        for (int k = 0; k < 3; k++) {
            pos[k] = part->centre[k] + part->ax[k] * local[0] + part->ay[k] * local[1] + part->az[k] * local[2];
        }
        float g[3] = {n[0], n[1], n[2]};
        if (ellipsoid) {
            g[0] /= part->radii[0], g[1] /= part->radii[1], g[2] /= part->radii[2];
        }
        for (int k = 0; k < 3; k++) {
            nor[k] = part->ax[k] * g[0] + part->ay[k] * g[1] + part->az[k] * g[2];
        }
        unit3(nor);
        b->joints[b->vertex_count++] = (uint8_t)joint;
    }
    for (int k = 0; k < u->index_count; k++) {
        b->indices[b->index_count++] = first + u->indices[k];
    }
}

void sc_person_tessellate(const fc_part *parts, int count, const int *joint_of, bool coarse, sc_person_batches *out) {
    for (int i = 0; i < count; i++) {
        const fc_part *part = &parts[i];
        if (!coarse || !fc_figure_fine_part(part->name)) {
            int form = part->shape == 1 ? BOX : (coarse ? DISTANT : SPHERE);
            if (!strcmp(part->name, "bat-barrel")) {
                form = BARREL;
            } else if (!strcmp(part->name, "bat-band") || !strcmp(part->name, "bat-wrap") || !strcmp(part->name, "bat-knob")) {
                form = BAND;
            } else if (!strcmp(part->name, "glove-lace")) {
                form = DETAIL;
            }
            append_part(part, joint_of ? joint_of[i] : 0, form, out);
        }
    }
}

/// Build one skin on the existing spine joint. Each paint reuses its own vertices across rows
/// and at the wrap. Different paints meet exactly on the same edge.
static void shirt_mesh(const sc_person *person, const fc_part *chest, bool coarse, sc_person_batches *out) {
    const sc_shirt shirt = sc_shirt_make(&person->build, coarse);
    float origin[3];
    for (int k = 0; k < 3; k++) {
        origin[k] = chest->centre[k] - chest->ay[k] * (0.68f * person->build.torso * person->build.head);
    }
    enum { SIDES = SC_SHIRT_SIDES };
    for (int accent = 0; accent <= 1; accent++) {
        sc_person_batch *b = batch_for(out, accent ? FC_PAINT_ACCENT : FC_PAINT_SHIRT);
        uint32_t index[SC_SHIRT_RINGS][SIDES] = {0};
        reserve(b, (uint32_t)shirt.count * SIDES + 2, (uint32_t)shirt.count * SIDES * 6);
        for (int row = 0; row + 1 < shirt.count; row++) {
            for (int s = 0; s < SIDES; s++) {
                if (sc_shirt_accent(&shirt, person->look.pattern, row, s) != accent) {
                    continue;
                }
                uint32_t corners[4];
                for (int q = 0; q < 4; q++) {
                    int r = row + (q == 1 || q == 2), i = (s + (q >= 2)) % SIDES;
                    if (!index[r][i]) {
                        float p[3], n[3];
                        sc_shirt_vertex(&shirt, r, i, p, n);
                        uint32_t v = b->vertex_count++;
                        for (int k = 0; k < 3; k++) {
                            b->positions[3 * v + k] = origin[k] + chest->ax[k] * p[0] + chest->ay[k] * p[1] + chest->az[k] * p[2];
                            b->normals[3 * v + k] = chest->ax[k] * n[0] + chest->ay[k] * n[1] + chest->az[k] * n[2];
                        }
                        b->joints[v] = SC_JOINT_SPINE;
                        index[r][i] = v + 1;
                    }
                    corners[q] = index[r][i] - 1;
                }
                const uint32_t triangles[] = {corners[0], corners[1], corners[2], corners[0], corners[2], corners[3]};
                memcpy(b->indices + b->index_count, triangles, sizeof triangles);
                b->index_count += 6;
            }
        }
    }
    // Close both ends with flat normals so the cap does not round off the visible hem.
    for (int top = 0; top <= 1; top++) {
        int row = top ? shirt.count - 1 : 0;
        int paint = top ? FC_PAINT_ACCENT : FC_PAINT_SHIRT;
        sc_person_batch *b = batch_for(out, paint);
        reserve(b, SIDES + 1, 3 * SIDES);
        uint32_t first = b->vertex_count;
        for (int i = -1; i < SIDES; i++) {
            float p[3] = {0, shirt.ring[row].y, 0};
            if (i >= 0) {
                sc_shirt_vertex(&shirt, row, i, p, NULL);
            }
            uint32_t v = b->vertex_count++;
            for (int k = 0; k < 3; k++) {
                b->positions[3 * v + k] = origin[k] + chest->ax[k] * p[0] + chest->ay[k] * p[1] + chest->az[k] * p[2];
                b->normals[3 * v + k] = top ? chest->ay[k] : -chest->ay[k];
            }
            b->joints[v] = SC_JOINT_SPINE;
        }
        for (int i = 0; i < SIDES; i++) {
            b->indices[b->index_count++] = first;
            b->indices[b->index_count++] = first + 1 + (i + top) % SIDES;
            b->indices[b->index_count++] = first + 1 + (i + 1 - top) % SIDES;
        }
    }
}

/// Use fewer samples for the smallest parts than for the cheek and hair silhouettes.
static int field_form(const fc_part *part, bool coarse) {
    const char *name = part->name;
    if (part->shape == 1) {
        return coarse && !strcmp(name, "rim~") ? FLAT_RIM : BOX;
    }
    if (!strcmp(name, "head")) {
        return coarse ? DISTANT_HEAD : HEAD;
    }
    if (!strcmp(name, "hat-ribbon~") || !strcmp(name, "cap-band") || !strcmp(name, "headband")) {
        return coarse ? DISTANT_BAND : BAND;
    }
    if (!strcmp(name, "hair") || !strcmp(name, "hat") || !strcmp(name, "cap")) {
        return coarse ? DISTANT : HAIR;
    }
    if (!strcmp(name, "fingers") || !strcmp(name, "temple~") || !strcmp(name, "bridge~") || !strcmp(name, "brow~")) {
        return coarse ? DISTANT_DETAIL : DETAIL;
    }
    if (strchr(name, '~')) {
        return coarse ? DISTANT_DETAIL : DISTANT;
    }
    if (coarse && (!strcmp(name, "ear") || !strcmp(name, "hand"))) {
        return DETAIL;
    }
    return coarse ? DISTANT : SPHERE;
}

void sc_person_body(const sc_person *person, const fc_part *parts, int count, const int *joint_of, bool coarse, sc_person_batches *out) {
    if (person->stacked) {
        sc_person_tessellate(parts, count, joint_of, coarse, out);
        return;
    }
    for (int i = 0; i < count; i++) {
        if (strcmp(parts[i].name, "chest") == 0) {
            shirt_mesh(person, parts + i, coarse, out);
        } else if (!sc_shirt_part(parts[i].name) && strcmp(parts[i].name, "jaw")) {
            fc_part shown[SC_FEATURE_PARTS];
            int n = sc_field_features(person, parts + i, coarse, shown);
            for (int k = 0; k < n; k++) {
                const fc_part *part = shown + k;
                int form = field_form(part, coarse);
                append_part(part, joint_of ? joint_of[i] : 0, form, out);
            }
        }
    }
}

void sc_person_append_strips(const fc_face_strip *strips, int count, int joint, sc_person_batches *out) {
    for (int s = 0; s < count; s++) {
        const fc_face_strip *strip = &strips[s];
        int n = strip->upperCount < strip->lowerCount ? strip->upperCount : strip->lowerCount;
        if (n < 2) {
            continue;
        }
        sc_person_batch *b = batch_for(out, strip->paint);
        for (int k = 0; k < n - 1; k++) {
            const float *tri[2][3] = {{strip->upper[k], strip->lower[k], strip->upper[k + 1]},
                                      {strip->upper[k + 1], strip->lower[k], strip->lower[k + 1]}};
            for (int t = 0; t < 2; t++) {
                const float *a = tri[t][0], *m = tri[t][1], *c = tri[t][2];
                float am[3] = {m[0] - a[0], m[1] - a[1], m[2] - a[2]}, ac[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]}, raw[3];
                cross3(am, ac, raw);
                if (sqrtf(dot3(raw, raw)) <= 1e-10f) {
                    continue;
                }
                unit3(raw);
                // Front then back: a, m, c with the normal; a, c, m against it.
                const float *corners[6] = {a, m, c, a, c, m};
                reserve(b, 6, 6);
                for (int v = 0; v < 6; v++) {
                    float sign = v < 3 ? 1.0f : -1.0f;
                    for (int i = 0; i < 3; i++) {
                        b->positions[3 * b->vertex_count + i] = corners[v][i];
                        b->normals[3 * b->vertex_count + i] = sign * raw[i];
                    }
                    b->joints[b->vertex_count] = (uint8_t)joint;
                    b->indices[b->index_count++] = b->vertex_count++;
                }
            }
        }
    }
}

void sc_person_batches_free(sc_person_batches *b) {
    for (int i = 0; i < b->count; i++) {
        free(b->batch[i].positions);
        free(b->batch[i].normals);
        free(b->batch[i].indices);
        free(b->batch[i].joints);
    }
    memset(b, 0, sizeof *b);
}
