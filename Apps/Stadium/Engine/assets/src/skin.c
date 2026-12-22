// The skin contract (stadium/skin.h), ported from StadiumKit's Skin folder (SkinRole, SkinRecipe, SkinPackage,
// SkinValidator, SkinPins, SkinLibrary) and the recipe readers in Figures/FigureBuild.swift.

#if !defined(_WIN32)
#define _XOPEN_SOURCE 700
#endif

#include "stadium/skin.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/deliveries.h"
#include "stadium/glb.h"
#include "stadium/variation.h"

// MARK: Text

typedef struct text {
    char *s;
    size_t length, capacity;
} text;

static void text_append(text *t, const char *s, size_t n) {
    if (t->length + n + 1 > t->capacity) {
        size_t next = t->capacity ? t->capacity * 2 : 64;
        while (next < t->length + n + 1) {
            next *= 2;
        }
        char *grown = realloc(t->s, next);
        if (!grown) {
            abort();
        }
        t->s = grown;
        t->capacity = next;
    }
    memcpy(t->s + t->length, s, n);
    t->length += n;
    t->s[t->length] = '\0';
}

static void text_put(text *t, const char *s) { text_append(t, s, strlen(s)); }

static void text_format(text *t, const char *format, ...) {
    char small[256];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(small, sizeof small, format, args);
    va_end(args);
    if (n < 0) {
        return;
    }
    if ((size_t)n < sizeof small) {
        text_append(t, small, (size_t)n);
        return;
    }
    char *big = malloc((size_t)n + 1);
    if (!big) {
        abort();
    }
    va_start(args, format);
    vsnprintf(big, (size_t)n + 1, format, args);
    va_end(args);
    text_append(t, big, (size_t)n);
    free(big);
}

/// The text's buffer, for the caller to own ("" for an empty text).
static char *text_take(text *t) {
    if (!t->s) {
        text_append(t, "", 0);
    }
    char *s = t->s;
    t->s = NULL;
    t->length = t->capacity = 0;
    return s;
}

static char *copy(const char *s) {
    if (!s) {
        return NULL;
    }
    size_t n = strlen(s);
    char *out = malloc(n + 1);
    if (!out) {
        abort();
    }
    memcpy(out, s, n + 1);
    return out;
}

/// String.debugDescription: quoted, with Unicode.Scalar.escaped(asASCII: false)'s escapes for each scalar.
static void swift_quote(text *t, const char *s) {
    text_put(t, "\"");
    for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
        char hex[8];
        switch (*c) {
            case '\\':
                text_put(t, "\\\\");
                break;
            case '\'':
                text_put(t, "\\'");
                break;
            case '"':
                text_put(t, "\\\"");
                break;
            case '\n':
                text_put(t, "\\n");
                break;
            case '\r':
                text_put(t, "\\r");
                break;
            case '\t':
                text_put(t, "\\t");
                break;
            default:
                if (*c >= 0x20 && *c < 0x7f) {
                    text_append(t, (const char *)c, 1);
                } else if (*c < 0x80) {
                    snprintf(hex, sizeof hex, "\\u{%X%X}", (unsigned)(*c >> 4), (unsigned)(*c & 15));
                    text_put(t, hex);
                } else {
                    text_append(t, (const char *)c, 1);
                }
                break;
        }
    }
    text_put(t, "\"");
}

/// An array of strings as Swift describes it: ["a", "b"].
static void swift_array(text *t, char *const *items, int count) {
    text_put(t, "[");
    for (int i = 0; i < count; i++) {
        if (i) {
            text_put(t, ", ");
        }
        swift_quote(t, items[i]);
    }
    text_put(t, "]");
}

static int compare_strings(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

/// An object's keys outside an allowed set (NULL-terminated), sorted; the caller frees the array, not the keys.
static int extra_keys(const sc_json *object, const char *const *allowed, char ***out) {
    *out = NULL;
    if (!object || object->type != SC_JSON_OBJECT) {
        return 0;
    }
    char **keys = malloc(sizeof(char *) * (size_t)(object->count > 0 ? object->count : 1));
    if (!keys) {
        abort();
    }
    int n = 0;
    for (int i = 0; i < object->count; i++) {
        bool known = false;
        for (int k = 0; allowed[k]; k++) {
            known = known || strcmp(object->keys[i], allowed[k]) == 0;
        }
        if (!known) {
            keys[n++] = object->keys[i];
        }
    }
    qsort(keys, (size_t)n, sizeof *keys, compare_strings);
    *out = keys;
    return n;
}

// MARK: Roles and services (SkinRole.swift)

const char *const sc_skin_role_names[SC_SKIN_ROLES] = {
    "venue.shell",         "venue.tier",           "venue.seat",        "venue.aisle",       "venue.accessibleBay",
    "venue.garden",        "venue.board",          "venue.identity",    "surface.turf",      "surface.dirt",
    "surface.line",        "surface.base",         "surface.boundary",  "ride.vehicle",      "ride.wheel",
    "ride.outlet",         "ride.deliveryMount",   "ride.bubble",       "performer.mascot",  "performer.driver",
    "spectator.child",     "spectator.teen",       "spectator.adult",   "spectator.olderAdult",
    "support.seat",        "support.wheelchair",   "field.pitcher",     "field.catcher",     "field.batter",
    "field.infielder",     "field.outfielder",     "field.runner",      "field.official",    "team.home",
    "team.visitor",        "prop.hotDog",          "prop.bun",          "prop.mustard",      "prop.ball",
    "prop.phone",          "prop.collectible",     "prop.glove",        "prop.bat",          "signal.thought",
    "signal.hotDog",       "signal.baseball",      "signal.music",      "signal.star",       "signal.correct",
    "signal.incorrect",    "signal.beat",          "signal.lock",       "signal.call",       "effect.residue",
    "effect.wear",         "effect.spray",         "effect.lens",       "display.field",     "display.portrait",
    "display.nativeGame",  "display.phone",        "display.overlay",   "audio.beat",        "audio.crowd",
    "audio.request",       "audio.contact",        "audio.decision",    "audio.activity"};

int sc_skin_role_named(const char *name) {
    for (int r = 0; name && r < SC_SKIN_ROLES; r++) {
        if (strcmp(sc_skin_role_names[r], name) == 0) {
            return r;
        }
    }
    return -1;
}

const char *sc_skin_role_prefix(sc_skin_role role) {
    static const char *const prefixes[] = {"venue", "surface", "ride", "performer", "spectator", "support", "field",
                                           "team",  "prop",    "signal", "effect", "display",   "audio"};
    const char *name = sc_skin_role_names[role];
    size_t n = strcspn(name, ".");
    for (size_t i = 0; i < sizeof prefixes / sizeof prefixes[0]; i++) {
        if (strlen(prefixes[i]) == n && strncmp(prefixes[i], name, n) == 0) {
            return prefixes[i];
        }
    }
    return "";
}

static bool has_prefix(sc_skin_role role, const char *prefix) { return strcmp(sc_skin_role_prefix(role), prefix) == 0; }

bool sc_skin_role_is_actor(sc_skin_role role) { return has_prefix(role, "spectator") || has_prefix(role, "field"); }

const sc_skin_role sc_skin_spectator_roles[4] = {SC_SKIN_ROLE_SPECTATOR_CHILD, SC_SKIN_ROLE_SPECTATOR_TEEN,
                                                 SC_SKIN_ROLE_SPECTATOR_ADULT, SC_SKIN_ROLE_SPECTATOR_OLDER_ADULT};
const sc_skin_role sc_skin_field_roles[7] = {SC_SKIN_ROLE_FIELD_PITCHER,   SC_SKIN_ROLE_FIELD_CATCHER,
                                             SC_SKIN_ROLE_FIELD_BATTER,    SC_SKIN_ROLE_FIELD_INFIELDER,
                                             SC_SKIN_ROLE_FIELD_OUTFIELDER, SC_SKIN_ROLE_FIELD_RUNNER,
                                             SC_SKIN_ROLE_FIELD_OFFICIAL};

const char *const sc_skin_service_names[SC_SKIN_SERVICES] = {"baseline.whaley", "baseline.flame", "whaley.embedded",
                                                             "phone.explorer", "baseline.waterLens"};

int sc_skin_service_named(const char *name) {
    for (int i = 0; name && i < SC_SKIN_SERVICES; i++) {
        if (strcmp(sc_skin_service_names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

bool sc_skin_service_fills(sc_skin_service service, sc_skin_role role) {
    switch (service) {
        case SC_SKIN_SERVICE_ACCEPTED_WHALEY:
            return role == SC_SKIN_ROLE_PERFORMER_MASCOT;
        case SC_SKIN_SERVICE_ACCEPTED_FLAME:
            return role == SC_SKIN_ROLE_PERFORMER_DRIVER;
        case SC_SKIN_SERVICE_NATIVE_GAME:
            return role == SC_SKIN_ROLE_DISPLAY_NATIVE_GAME;
        case SC_SKIN_SERVICE_PHONE_EXPLORER:
            return role == SC_SKIN_ROLE_DISPLAY_PHONE;
        case SC_SKIN_SERVICE_WATER_LENS:
            return role == SC_SKIN_ROLE_EFFECT_LENS;
        default:
            return false;
    }
}

const char *const sc_skin_pose_names[8] = {"seated", "request", "receiving", "struck", "phone", "stance", "track", "react"};
const fc_pose sc_skin_spectator_poses[5] = {FC_POSE_SEATED, FC_POSE_REQUEST, FC_POSE_RECEIVING, FC_POSE_STRUCK, FC_POSE_PHONE};
const fc_pose sc_skin_field_poses[3] = {FC_POSE_STANCE, FC_POSE_TRACK, FC_POSE_REACT};

const char *const sc_skin_anchor_names[SC_SKIN_ANCHORS] = {"seat",     "head",      "crown",   "gaze",     "face",     "torso",
                                                           "leftGrip", "rightGrip", "thought", "leftFoot", "rightFoot"};
const sc_skin_anchor sc_skin_spectator_anchors[11] = {
    SC_SKIN_ANCHOR_SEAT,      SC_SKIN_ANCHOR_HEAD,       SC_SKIN_ANCHOR_CROWN,   SC_SKIN_ANCHOR_GAZE,
    SC_SKIN_ANCHOR_FACE,      SC_SKIN_ANCHOR_TORSO,      SC_SKIN_ANCHOR_LEFT_GRIP, SC_SKIN_ANCHOR_RIGHT_GRIP,
    SC_SKIN_ANCHOR_THOUGHT,   SC_SKIN_ANCHOR_LEFT_FOOT,  SC_SKIN_ANCHOR_RIGHT_FOOT};
const sc_skin_anchor sc_skin_field_anchors[9] = {SC_SKIN_ANCHOR_HEAD,      SC_SKIN_ANCHOR_CROWN,      SC_SKIN_ANCHOR_GAZE,
                                                 SC_SKIN_ANCHOR_FACE,      SC_SKIN_ANCHOR_TORSO,      SC_SKIN_ANCHOR_LEFT_GRIP,
                                                 SC_SKIN_ANCHOR_RIGHT_GRIP, SC_SKIN_ANCHOR_LEFT_FOOT, SC_SKIN_ANCHOR_RIGHT_FOOT};

const char *const sc_skin_signal_names[6] = {"pensive", "happy", "alarmed", "whistling", "tongueOut", "exasperated"};

static int index_named(const char *const *names, int count, const char *name) {
    for (int i = 0; name && i < count; i++) {
        if (strcmp(names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

// MARK: Recipes (SkinRecipe.swift)

const char *const sc_skin_style_names[SC_SKIN_STYLES] = {"rounded", "stacked"};

const char *const sc_skin_generator_names[SC_SKIN_GENERATORS] = {"figure", "faces",  "portrait", "prop",   "support",
                                                                 "venue",  "surface", "ride",    "team",   "signal",
                                                                 "effect", "display", "audio",   "palette"};

bool sc_skin_generator_fills(sc_skin_generator generator, sc_skin_role role) {
    switch (generator) {
        case SC_SKIN_GENERATOR_FIGURE:
            return sc_skin_role_is_actor(role);
        case SC_SKIN_GENERATOR_FACES:
        case SC_SKIN_GENERATOR_PALETTE:
            return false;
        case SC_SKIN_GENERATOR_PORTRAIT:
            return role == SC_SKIN_ROLE_DISPLAY_PORTRAIT;
        case SC_SKIN_GENERATOR_PROP:
            return has_prefix(role, "prop");
        case SC_SKIN_GENERATOR_SUPPORT:
            return has_prefix(role, "support");
        case SC_SKIN_GENERATOR_VENUE:
            return has_prefix(role, "venue");
        case SC_SKIN_GENERATOR_SURFACE:
            return has_prefix(role, "surface");
        case SC_SKIN_GENERATOR_RIDE:
            return has_prefix(role, "ride") || role == SC_SKIN_ROLE_PERFORMER_DRIVER || role == SC_SKIN_ROLE_PERFORMER_MASCOT;
        case SC_SKIN_GENERATOR_TEAM:
            return has_prefix(role, "team");
        case SC_SKIN_GENERATOR_SIGNAL:
            return has_prefix(role, "signal");
        case SC_SKIN_GENERATOR_EFFECT:
            return has_prefix(role, "effect");
        case SC_SKIN_GENERATOR_DISPLAY:
            return role == SC_SKIN_ROLE_DISPLAY_FIELD || role == SC_SKIN_ROLE_DISPLAY_OVERLAY;
        case SC_SKIN_GENERATOR_AUDIO:
            return has_prefix(role, "audio");
        default:
            return false;
    }
}

static const char *const required_figure[] = {"build", "look", "poses", "anchors", NULL};
static const char *const required_faces[] = {"signals", "pupil", "ink", NULL};
static const char *const required_portrait[] = {"outline", NULL};
static const char *const required_part[] = {"part", "colors", NULL};
static const char *const required_team[] = {"side", "colors", "pattern", NULL};
static const char *const required_audio[] = {"cue", "voice", NULL};
static const char *const required_palette[] = {"colors", NULL};

const char *const *sc_skin_generator_required(sc_skin_generator generator) {
    switch (generator) {
        case SC_SKIN_GENERATOR_FIGURE:
            return required_figure;
        case SC_SKIN_GENERATOR_FACES:
            return required_faces;
        case SC_SKIN_GENERATOR_PORTRAIT:
            return required_portrait;
        case SC_SKIN_GENERATOR_TEAM:
            return required_team;
        case SC_SKIN_GENERATOR_AUDIO:
            return required_audio;
        case SC_SKIN_GENERATOR_PALETTE:
            return required_palette;
        default:
            return required_part;
    }
}

static const char *const allowed_figure[] = {"build", "look", "poses", "anchors", NULL};
static const char *const allowed_faces[] = {"signals", "pupil", "ink", "open", "tongue", "eyeSpacing", "eyeHeight", "mouthHeight", NULL};
static const char *const allowed_portrait[] = {"outline", "backdrop", "light", NULL};
static const char *const allowed_part[] = {"part", "colors", "size", "count", "pattern", "text", NULL};
static const char *const allowed_team[] = {"side", "colors", "pattern", "name", "short", NULL};
static const char *const allowed_audio[] = {"cue", "voice", "pitch", "length", "level", NULL};
static const char *const allowed_palette[] = {"colors", NULL};

const char *const *sc_skin_generator_allowed(sc_skin_generator generator) {
    switch (generator) {
        case SC_SKIN_GENERATOR_FIGURE:
            return allowed_figure;
        case SC_SKIN_GENERATOR_FACES:
            return allowed_faces;
        case SC_SKIN_GENERATOR_PORTRAIT:
            return allowed_portrait;
        case SC_SKIN_GENERATOR_TEAM:
            return allowed_team;
        case SC_SKIN_GENERATOR_AUDIO:
            return allowed_audio;
        case SC_SKIN_GENERATOR_PALETTE:
            return allowed_palette;
        default:
            return allowed_part;
    }
}

const sc_json *sc_skin_recipe_value(const sc_skin_recipe *r, const char *key) {
    return r && r->parameters ? sc_json_get(r->parameters, key) : NULL;
}

float sc_skin_recipe_number(const sc_skin_recipe *r, const char *key, float fallback) {
    const sc_json *v = sc_skin_recipe_value(r, key);
    if (!v || v->type != SC_JSON_NUMBER || !isfinite(v->number)) {
        return fallback;
    }
    return (float)v->number;
}

const char *sc_skin_recipe_string(const sc_skin_recipe *r, const char *key, const char *fallback) {
    const sc_json *v = sc_skin_recipe_value(r, key);
    return v && v->type == SC_JSON_STRING ? v->string : fallback;
}

const sc_json *sc_skin_recipe_object(const sc_skin_recipe *r, const char *key) {
    const sc_json *v = sc_skin_recipe_value(r, key);
    return v && v->type == SC_JSON_OBJECT ? v : NULL;
}

bool sc_skin_paint(const sc_json *value, sc_paint *out) {
    if (!value || value->type != SC_JSON_ARRAY || value->count != 3) {
        return false;
    }
    double c[3];
    for (int i = 0; i < 3; i++) {
        const sc_json *n = value->items[i];
        if (n->type != SC_JSON_NUMBER || !isfinite(n->number) || !(n->number >= 0) || !(n->number <= 1)) {
            return false;
        }
        c[i] = n->number;
    }
    if (out) {
        *out = sc_paint_make(c[0], c[1], c[2]);
    }
    return true;
}

sc_paint sc_skin_recipe_color(const sc_skin_recipe *r, const char *key, sc_paint fallback) {
    sc_paint p;
    return sc_skin_paint(sc_json_get(sc_skin_recipe_object(r, "colors"), key), &p) ? p : fallback;
}

bool sc_skin_json_equal(const sc_json *a, const sc_json *b) {
    if (!a || !b) {
        return a == b;
    }
    if (a->type != b->type) {
        return false;
    }
    switch (a->type) {
        case SC_JSON_NULL:
            return true;
        case SC_JSON_BOOL:
            return a->boolean == b->boolean;
        case SC_JSON_NUMBER:
            return a->number == b->number;
        case SC_JSON_STRING:
            return strcmp(a->string, b->string) == 0;
        case SC_JSON_ARRAY:
            if (a->count != b->count) {
                return false;
            }
            for (int i = 0; i < a->count; i++) {
                if (!sc_skin_json_equal(a->items[i], b->items[i])) {
                    return false;
                }
            }
            return true;
        case SC_JSON_OBJECT:
            if (a->count != b->count) {
                return false;
            }
            for (int i = 0; i < a->count; i++) {
                if (!sc_skin_json_equal(a->items[i], sc_json_get(b, a->keys[i]))) {
                    return false;
                }
            }
            return true;
    }
    return false;
}

bool sc_skin_recipe_equal(const sc_skin_recipe *a, const sc_skin_recipe *b) {
    return a->generator == b->generator && a->style == b->style && sc_skin_json_equal(a->parameters, b->parameters);
}

/// SkinRecipe.parse: the recipe, or false with the first problem's reason and text.
static bool recipe_parse(const sc_json *json, sc_skin_recipe *out, sc_skin_reason *reason, char **message) {
    text t = {0};
    *reason = SC_SKIN_UNSUPPORTED_RESOURCE;
    if (!json || json->type != SC_JSON_OBJECT) {
        text_put(&t, "a recipe must be an object");
        *message = text_take(&t);
        return false;
    }
    static const char *const top[] = {"generator", "style", "parameters", NULL};
    char **extra;
    int n = extra_keys(json, top, &extra);
    if (n > 0) {
        text_put(&t, "unknown recipe keys ");
        swift_array(&t, extra, n);
        free(extra);
        *message = text_take(&t);
        return false;
    }
    free(extra);
    const sc_json *g = sc_json_get(json, "generator"), *s = sc_json_get(json, "style");
    int generator = g && g->type == SC_JSON_STRING ? index_named(sc_skin_generator_names, SC_SKIN_GENERATORS, g->string) : -1;
    if (generator < 0) {
        text_format(&t, "unknown generator %s", g && g->type == SC_JSON_STRING ? g->string : "none");
        *message = text_take(&t);
        return false;
    }
    int style = s && s->type == SC_JSON_STRING ? index_named(sc_skin_style_names, SC_SKIN_STYLES, s->string) : -1;
    if (style < 0) {
        text_format(&t, "unknown style %s", s && s->type == SC_JSON_STRING ? s->string : "none");
        *message = text_take(&t);
        return false;
    }
    const sc_json *parameters = sc_json_get(json, "parameters");
    if (!parameters || parameters->type != SC_JSON_OBJECT) {
        text_put(&t, "missing parameters");
        *message = text_take(&t);
        return false;
    }
    for (const char *const *key = sc_skin_generator_required((sc_skin_generator)generator); *key; key++) {
        if (!sc_json_get(parameters, *key)) {
            text_format(&t, "%s recipe without %s", sc_skin_generator_names[generator], *key);
            *message = text_take(&t);
            return false;
        }
    }
    n = extra_keys(parameters, sc_skin_generator_allowed((sc_skin_generator)generator), &extra);
    if (n > 0) {
        text_format(&t, "unknown %s parameters ", sc_skin_generator_names[generator]);
        swift_array(&t, extra, n);
        free(extra);
        *message = text_take(&t);
        return false;
    }
    free(extra);
    // The Swift walks the colours in its dictionary's order; this walks them by name.
    const sc_json *colors = sc_json_get(parameters, "colors");
    if (colors && colors->type == SC_JSON_OBJECT) {
        static const char *const none[] = {NULL};
        char **names;
        int count = extra_keys(colors, none, &names);
        for (int i = 0; i < count; i++) {
            if (!sc_skin_paint(sc_json_get(colors, names[i]), NULL)) {
                *reason = SC_SKIN_OUT_OF_BOUNDS;
                text_format(&t, "colour %s is not three channels in 0...1", names[i]);
                free(names);
                *message = text_take(&t);
                return false;
            }
        }
        free(names);
    }
    *out = (sc_skin_recipe){(sc_skin_generator)generator, (sc_skin_style)style, parameters};
    return true;
}

// MARK: People (FigureBuild.swift)

const char *const sc_skin_build_keys[15] = {"head",     "width",   "depth",     "neck", "torso", "thigh", "shin", "foot",
                                            "upperArm", "forearm", "shoulders", "hips", "chest", "limb",  "lean"};
const double sc_skin_build_ranges[15][2] = {{0.15, 0.7}, {0.5, 1.2}, {0.5, 1.3}, {0.02, 0.5}, {0.5, 2.2},
                                            {0.3, 1.6},  {0.3, 1.6}, {0.05, 0.4}, {0.3, 1.4}, {0.3, 1.3},
                                            {0.6, 2.4},  {0.3, 1.4}, {0.3, 1.2}, {0.05, 0.3}, {-0.3, 0.5}};

bool sc_skin_build_read(const sc_json *object, fc_figure_build *out) {
    float v[15];
    for (int i = 0; i < 15; i++) {
        const sc_json *n = sc_json_get(object, sc_skin_build_keys[i]);
        if (!n || n->type != SC_JSON_NUMBER || !(n->number >= sc_skin_build_ranges[i][0]) ||
            !(n->number <= sc_skin_build_ranges[i][1])) {
            return false;
        }
        v[i] = (float)n->number;
    }
    // Every key is present (no key appears twice), so another would be an extra one.
    if (object->count != 15) {
        return false;
    }
    *out = (fc_figure_build){v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], v[13], v[14]};
    return true;
}

const char *const sc_skin_look_colour_keys[6] = {"skin", "shirt", "lower", "shoes", "hair", "accent"};

bool sc_skin_look_read(const sc_json *object, sc_skin_look *out) {
    sc_skin_look look;
    for (int i = 0; i < 6; i++) {
        if (!sc_skin_paint(sc_json_get(object, sc_skin_look_colour_keys[i]), &look.colours[i])) {
            return false;
        }
    }
    static const char *const hair[] = {"crop", "short", "long", "bun", "curly", "bald"};
    static const char *const sleeves[] = {"short", "long"};
    static const char *const legwear[] = {"trousers", "shorts", "skirt"};
    static const char *const accessory[] = {"none", "cap", "glasses", "sunhat", "headband", "scarf"};
    static const char *const pattern[] = {"plain", "bands", "stripe", "panel", "band", "sides"};
    const sc_json *h = sc_json_get(object, "hairStyle"), *s = sc_json_get(object, "sleeves"), *l = sc_json_get(object, "legwear"),
                  *a = sc_json_get(object, "accessory"), *p = sc_json_get(object, "pattern");
#define STRING_OF(v) ((v) && (v)->type == SC_JSON_STRING ? (v)->string : "")
    look.look = (fc_figure_look){index_named(hair, 6, STRING_OF(h)), index_named(sleeves, 2, STRING_OF(s)),
                                 index_named(legwear, 3, STRING_OF(l)), index_named(accessory, 6, STRING_OF(a)),
                                 index_named(pattern, 6, STRING_OF(p))};
#undef STRING_OF
    if (look.look.hair < 0 || look.look.sleeves < 0 || look.look.legwear < 0 || look.look.accessory < 0 || look.look.pattern < 0) {
        return false;
    }
    static const char *const allowed[] = {"skin",      "shirt",   "lower",   "shoes",     "hair",   "accent",
                                          "hairStyle", "sleeves", "legwear", "accessory", "pattern", NULL};
    char **extra;
    int n = extra_keys(object, allowed, &extra);
    free(extra);
    if (n > 0) {
        return false;
    }
    *out = look;
    return true;
}

void sc_skin_figure_free(sc_skin_figure *f) {
    for (int i = 0; i < f->pose_count; i++) {
        free(f->poses[i].name);
    }
    for (int i = 0; i < f->anchor_count; i++) {
        free(f->anchors[i].name);
    }
    free(f->poses);
    free(f->anchors);
    f->poses = f->anchors = NULL;
    f->pose_count = f->anchor_count = 0;
}

/// A recipe's map of its own names to kinds, every value one of the kind names; false otherwise.
static bool read_named(const sc_json *object, const char *const *kinds, int kind_count, sc_skin_named **out, int *count) {
    *out = NULL;
    *count = 0;
    if (!object) {
        return true;
    }
    *out = calloc((size_t)(object->count > 0 ? object->count : 1), sizeof(sc_skin_named));
    if (!*out) {
        abort();
    }
    for (int i = 0; i < object->count; i++) {
        const sc_json *v = object->items[i];
        int kind = v->type == SC_JSON_STRING ? index_named(kinds, kind_count, v->string) : -1;
        if (kind < 0) {
            return false;
        }
        (*out)[*count] = (sc_skin_named){copy(object->keys[i]), kind};
        (*count)++;
    }
    return true;
}

bool sc_skin_figure_read(const sc_skin_recipe *recipe, sc_skin_figure *out) {
    memset(out, 0, sizeof *out);
    if (recipe->generator != SC_SKIN_GENERATOR_FIGURE) {
        return false;
    }
    const sc_json *build = sc_skin_recipe_object(recipe, "build"), *look = sc_skin_recipe_object(recipe, "look");
    sc_skin_figure f = {0};
    f.style = recipe->style;
    if (!build || !sc_skin_build_read(build, &f.build) || !look || !sc_skin_look_read(look, &f.look)) {
        return false;
    }
    bool ok = read_named(sc_skin_recipe_object(recipe, "poses"), sc_skin_pose_names, 8, &f.poses, &f.pose_count) &&
              read_named(sc_skin_recipe_object(recipe, "anchors"), sc_skin_anchor_names, SC_SKIN_ANCHORS, &f.anchors, &f.anchor_count);
    if (!ok) {
        sc_skin_figure_free(&f);
        return false;
    }
    *out = f;
    return true;
}

static int named_kind(const sc_skin_named *list, int count, const char *name) {
    for (int i = 0; name && i < count; i++) {
        if (strcmp(list[i].name, name) == 0) {
            return list[i].kind;
        }
    }
    return -1;
}

int sc_skin_figure_pose(const sc_skin_figure *f, const char *name) { return named_kind(f->poses, f->pose_count, name); }
int sc_skin_figure_anchor(const sc_skin_figure *f, const char *name) { return named_kind(f->anchors, f->anchor_count, name); }

bool sc_skin_face_read(const sc_skin_recipe *recipe, sc_skin_face *out) {
    const sc_json *list = sc_skin_recipe_value(recipe, "signals");
    if (recipe->generator != SC_SKIN_GENERATOR_FACES || !list || list->type != SC_JSON_ARRAY) {
        return false;
    }
    sc_skin_face face = {0};
    for (int i = 0; i < list->count; i++) {
        const sc_json *s = list->items[i];
        int signal = s->type == SC_JSON_STRING ? index_named(sc_skin_signal_names, 6, s->string) : -1;
        if (signal < 0) {
            return false;
        }
        face.signals |= 1u << signal;
    }
    face.style = recipe->style;
    face.sheet = (fc_face_sheet){sc_skin_recipe_number(recipe, "pupil", 0.075f), sc_skin_recipe_number(recipe, "eyeSpacing", 0.34f),
                                 sc_skin_recipe_number(recipe, "eyeHeight", 0.1f), sc_skin_recipe_number(recipe, "mouthHeight", -0.45f)};
    // A colour that is present must be valid; an absent optional one takes the default.
    static const char *const keys[] = {"ink", "open", "tongue"};
    for (int i = 0; i < 3; i++) {
        if (sc_skin_recipe_value(recipe, keys[i]) && !sc_skin_paint(sc_skin_recipe_value(recipe, keys[i]), NULL)) {
            return false;
        }
    }
    if (!sc_skin_paint(sc_skin_recipe_value(recipe, "ink"), &face.ink)) {
        face.ink = sc_paint_make(0.07, 0.07, 0.07);
    }
    if (!sc_skin_paint(sc_skin_recipe_value(recipe, "open"), &face.open)) {
        face.open = sc_paint_make(0.36, 0.11, 0.11);
    }
    if (!sc_skin_paint(sc_skin_recipe_value(recipe, "tongue"), &face.tongue)) {
        face.tongue = sc_paint_make(0.88, 0.38, 0.48);
    }
    const fc_face_sheet *f = &face.sheet;
    if (!(f->pupil > 0.02f && f->pupil < 0.2f && fabsf(f->eyeSpacing) < 0.9f && fabsf(f->eyeHeight) < 0.6f &&
          f->mouthHeight > -0.85f && f->mouthHeight < -0.1f)) {
        return false;
    }
    *out = face;
    return true;
}

// MARK: Strict JSON (JSONValue.parse)

typedef struct scan {
    const unsigned char *at, *end;
    int depth;
    const char *problem;
} scan;

static bool scan_value(scan *s);

static void scan_space(scan *s) {
    while (s->at < s->end && (*s->at == ' ' || *s->at == '\t' || *s->at == '\n' || *s->at == '\r')) {
        s->at++;
    }
}

static bool scan_fail(scan *s, const char *problem) {
    if (!s->problem) {
        s->problem = problem;
    }
    return false;
}

static int scan_hex4(scan *s) {
    if (s->end - s->at < 4) {
        return -1;
    }
    int v = 0;
    for (int i = 0; i < 4; i++) {
        unsigned char c = s->at[i];
        v <<= 4;
        if (c >= '0' && c <= '9') {
            v |= c - '0';
        } else if (c >= 'a' && c <= 'f') {
            v |= c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            v |= c - 'A' + 10;
        } else {
            return -1;
        }
    }
    s->at += 4;
    return v;
}

static bool scan_string(scan *s) {
    s->at++;  // the opening quote
    while (s->at < s->end) {
        unsigned char c = *s->at++;
        if (c == '"') {
            return true;
        }
        if (c < 0x20) {
            return scan_fail(s, "a control character in a string");
        }
        if (c != '\\') {
            continue;
        }
        if (s->at >= s->end) {
            break;
        }
        unsigned char e = *s->at++;
        if (e == 'u') {
            int u = scan_hex4(s);
            if (u < 0) {
                return scan_fail(s, "a bad \\u escape");
            }
            if (u == 0) {
                return scan_fail(s, "a NUL character in a string");
            }
            if (u >= 0xDC00 && u < 0xE000) {
                return scan_fail(s, "a lone low surrogate");
            }
            if (u >= 0xD800 && u < 0xDC00) {
                if (s->end - s->at < 2 || s->at[0] != '\\' || s->at[1] != 'u') {
                    return scan_fail(s, "a lone high surrogate");
                }
                s->at += 2;
                int low = scan_hex4(s);
                if (low < 0xDC00 || low >= 0xE000) {
                    return scan_fail(s, "a lone high surrogate");
                }
            }
        } else if (!strchr("\"\\/bfnrt", e) || e == '\0') {
            return scan_fail(s, "a bad escape");
        }
    }
    return scan_fail(s, "an unterminated string");
}

static bool scan_digits(scan *s) {
    const unsigned char *start = s->at;
    while (s->at < s->end && *s->at >= '0' && *s->at <= '9') {
        s->at++;
    }
    return s->at > start;
}

static bool scan_number(scan *s) {
    const unsigned char *start = s->at;
    if (*s->at == '-') {
        s->at++;
    }
    if (s->at < s->end && *s->at == '0') {
        s->at++;
    } else if (!scan_digits(s)) {
        return scan_fail(s, "a bad number");
    }
    if (s->at < s->end && *s->at == '.') {
        s->at++;
        if (!scan_digits(s)) {
            return scan_fail(s, "a bad number");
        }
    }
    if (s->at < s->end && (*s->at == 'e' || *s->at == 'E')) {
        s->at++;
        if (s->at < s->end && (*s->at == '+' || *s->at == '-')) {
            s->at++;
        }
        if (!scan_digits(s)) {
            return scan_fail(s, "a bad number");
        }
    }
    size_t n = (size_t)(s->at - start);
    char number[512];
    if (n >= sizeof number) {
        return scan_fail(s, "a number too long to read");
    }
    memcpy(number, start, n);
    number[n] = '\0';
    if (!isfinite(strtod(number, NULL))) {
        return scan_fail(s, "a number no Double holds");
    }
    return true;
}

static bool scan_literal(scan *s, const char *word) {
    size_t n = strlen(word);
    if ((size_t)(s->end - s->at) >= n && memcmp(s->at, word, n) == 0) {
        s->at += n;
        return true;
    }
    return scan_fail(s, "an unexpected character");
}

static bool scan_value(scan *s) {
    scan_space(s);
    if (s->at >= s->end) {
        return scan_fail(s, "an unexpected end");
    }
    if (++s->depth > 200) {
        return scan_fail(s, "values nested too deeply");
    }
    bool ok;
    unsigned char c = *s->at;
    if (c == '{' || c == '[') {
        unsigned char close = c == '{' ? '}' : ']';
        s->at++;
        scan_space(s);
        if (s->at < s->end && *s->at == close) {
            s->at++;
            ok = true;
        } else {
            for (;;) {
                if (c == '{') {
                    scan_space(s);
                    if (s->at >= s->end || *s->at != '"') {
                        ok = scan_fail(s, "an object key that is not a string");
                        break;
                    }
                    if (!scan_string(s)) {
                        ok = false;
                        break;
                    }
                    scan_space(s);
                    if (s->at >= s->end || *s->at != ':') {
                        ok = scan_fail(s, "a key without a value");
                        break;
                    }
                    s->at++;
                }
                if (!scan_value(s)) {
                    ok = false;
                    break;
                }
                scan_space(s);
                if (s->at < s->end && *s->at == ',') {
                    s->at++;
                    continue;
                }
                if (s->at < s->end && *s->at == close) {
                    s->at++;
                    ok = true;
                    break;
                }
                ok = scan_fail(s, c == '{' ? "an object not closed" : "an array not closed");
                break;
            }
        }
    } else if (c == '"') {
        ok = scan_string(s);
    } else if (c == 't') {
        ok = scan_literal(s, "true");
    } else if (c == 'f') {
        ok = scan_literal(s, "false");
    } else if (c == 'n') {
        ok = scan_literal(s, "null");
    } else if (c == '-' || (c >= '0' && c <= '9')) {
        ok = scan_number(s);
    } else {
        ok = scan_fail(s, "an unexpected character");
    }
    s->depth--;
    return ok;
}

/// Strict UTF-8: no overlong forms, surrogates or values past U+10FFFF.
static bool valid_utf8(const unsigned char *b, size_t n) {
    size_t i = 0;
    while (i < n) {
        unsigned char c = b[i];
        if (c < 0x80) {
            i++;
            continue;
        }
        int extra;
        uint32_t cp, minimum;
        if (c >= 0xC2 && c <= 0xDF) {
            extra = 1, cp = c & 0x1F, minimum = 0x80;
        } else if (c >= 0xE0 && c <= 0xEF) {
            extra = 2, cp = c & 0x0F, minimum = 0x800;
        } else if (c >= 0xF0 && c <= 0xF4) {
            extra = 3, cp = c & 0x07, minimum = 0x10000;
        } else {
            return false;
        }
        for (int k = 1; k <= extra; k++) {
            if (i + (size_t)k >= n || (b[i + (size_t)k] & 0xC0) != 0x80) {
                return false;
            }
            cp = (cp << 6) | (b[i + (size_t)k] & 0x3F);
        }
        if (cp < minimum || cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000)) {
            return false;
        }
        i += (size_t)extra + 1;
    }
    return true;
}

/// Whether any object in the tree holds a key twice.
static bool repeats_a_key(const sc_json *j) {
    if (!j || (j->type != SC_JSON_OBJECT && j->type != SC_JSON_ARRAY)) {
        return false;
    }
    for (int i = 0; i < j->count; i++) {
        if (j->type == SC_JSON_OBJECT) {
            for (int k = 0; k < i; k++) {
                if (strcmp(j->keys[k], j->keys[i]) == 0) {
                    return true;
                }
            }
        }
        if (repeats_a_key(j->items[i])) {
            return true;
        }
    }
    return false;
}

static void say(char *error, size_t size, const char *message) {
    if (error && size) {
        snprintf(error, size, "%s", message);
    }
}

sc_json *sc_skin_json_parse(const unsigned char *bytes, size_t size, char *error, size_t error_size) {
    if (!bytes || !valid_utf8(bytes, size)) {
        say(error, error_size, "not UTF-8");
        return NULL;
    }
    if (size >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
        say(error, error_size, "a byte order mark");
        return NULL;
    }
    scan s = {bytes, bytes + size, 0, NULL};
    bool ok = scan_value(&s);
    scan_space(&s);
    if (ok && s.at != s.end) {
        ok = scan_fail(&s, "text after the value");
    }
    if (!ok) {
        say(error, error_size, s.problem ? s.problem : "not JSON");
        return NULL;
    }
    char message[128];
    sc_json *j = sc_json_parse((const char *)bytes, size, message, sizeof message);
    if (!j) {
        say(error, error_size, message);
        return NULL;
    }
    if (repeats_a_key(j)) {
        sc_json_free(j);
        say(error, error_size, "a key twice in one object");
        return NULL;
    }
    return j;
}

bool sc_skin_json_int(const sc_json *value, int64_t *out) {
    if (!value || value->type != SC_JSON_NUMBER) {
        return false;
    }
    double n = value->number;
    if (!isfinite(n) || n != round(n) || !(fabs(n) < 1e15)) {
        return false;
    }
    *out = (int64_t)n;
    return true;
}

static int64_t int_or(const sc_json *object, const char *key, int64_t fallback) {
    int64_t v;
    return sc_skin_json_int(sc_json_get(object, key), &v) ? v : fallback;
}

static const char *string_of(const sc_json *object, const char *key) {
    const sc_json *v = sc_json_get(object, key);
    return v && v->type == SC_JSON_STRING ? v->string : NULL;
}

// MARK: Sources (SkinPath, SkinDirectory, SkinMemory)

bool sc_skin_path_confined(const char *path) {
    size_t n = path ? strlen(path) : 0;
    if (n == 0 || n > 160) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        char c = path[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '/';
        if (!ok) {
            return false;
        }
    }
    // Every step is a name: not empty, "." or "..".
    const char *step = path;
    for (;;) {
        size_t len = strcspn(step, "/");
        if (len == 0 || (len == 1 && step[0] == '.') || (len == 2 && step[0] == '.' && step[1] == '.')) {
            return false;
        }
        if (step[len] == '\0') {
            return true;
        }
        step += len + 1;
    }
}

void sc_skin_directory(sc_skin_source *s, const char *root) {
    memset(s, 0, sizeof *s);
    s->root = copy(root);
    size_t n = strlen(root);
    while (n > 1 && root[n - 1] == '/') {
        n--;
    }
    size_t start = n;
    while (start > 0 && root[start - 1] != '/') {
        start--;
    }
    snprintf(s->label, sizeof s->label, "%.*s", (int)(n - start), root + start);
}

void sc_skin_memory(sc_skin_source *s, const char *label) {
    memset(s, 0, sizeof *s);
    snprintf(s->label, sizeof s->label, "%s", label);
}

void sc_skin_memory_put(sc_skin_source *s, const char *path, const unsigned char *bytes, size_t size) {
    unsigned char *data = malloc(size > 0 ? size : 1);
    if (!data) {
        abort();
    }
    if (size) {
        memcpy(data, bytes, size);
    }
    for (int i = 0; i < s->count; i++) {
        if (strcmp(s->paths[i], path) == 0) {
            free(s->files[i]);
            s->files[i] = data;
            s->sizes[i] = size;
            return;
        }
    }
    if (s->count == s->capacity) {
        s->capacity = s->capacity ? s->capacity * 2 : 64;
        s->paths = realloc(s->paths, sizeof(char *) * (size_t)s->capacity);
        s->files = realloc(s->files, sizeof(unsigned char *) * (size_t)s->capacity);
        s->sizes = realloc(s->sizes, sizeof(size_t) * (size_t)s->capacity);
        if (!s->paths || !s->files || !s->sizes) {
            abort();
        }
    }
    s->paths[s->count] = copy(path);
    s->files[s->count] = data;
    s->sizes[s->count++] = size;
}

/// The whole of a regular file, or NULL.
static unsigned char *read_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    size_t used = 0, capacity = 4096;
    unsigned char *data = malloc(capacity);
    if (!data) {
        abort();
    }
    for (;;) {
        size_t n = fread(data + used, 1, capacity - used, f);
        used += n;
        if (n == 0) {
            break;
        }
        if (used == capacity) {
            capacity *= 2;
            unsigned char *grown = realloc(data, capacity);
            if (!grown) {
                abort();
            }
            data = grown;
        }
    }
    bool failed = ferror(f) != 0;
    fclose(f);
    if (failed) {
        free(data);
        return NULL;
    }
    *size = used;
    return data;
}

/// A path with every symbolic link, "." and ".." resolved, malloc'd; NULL if it does not exist.
static char *resolved(const char *path) {
#if defined(_WIN32)
    return _fullpath(NULL, path, 0);
#else
    return realpath(path, NULL);
#endif
}

unsigned char *sc_skin_source_read(const sc_skin_source *s, const char *path, size_t *size) {
    if (!sc_skin_path_confined(path)) {
        return NULL;
    }
    if (!s->root) {
        for (int i = 0; i < s->count; i++) {
            if (strcmp(s->paths[i], path) == 0) {
                unsigned char *data = malloc(s->sizes[i] > 0 ? s->sizes[i] : 1);
                if (!data) {
                    abort();
                }
                if (s->sizes[i]) {
                    memcpy(data, s->files[i], s->sizes[i]);
                }
                *size = s->sizes[i];
                return data;
            }
        }
        return NULL;
    }
    // SkinDirectory: the file must resolve inside the root, symbolic links and all.
    char *base = resolved(s->root);
    text joined = {0};
    text_format(&joined, "%s/%s", s->root, path);
    char *full = resolved(joined.s);
    free(joined.s);
    unsigned char *data = NULL;
    if (base && full) {
        size_t n = strlen(base);
        if (strncmp(full, base, n) == 0 && full[n] == '/') {
            data = read_file(full, size);
        }
    }
    free(base);
    free(full);
    return data;
}

void sc_skin_source_copy(sc_skin_source *out, const sc_skin_source *from) {
    if (from->root) {
        sc_skin_directory(out, from->root);
        snprintf(out->label, sizeof out->label, "%s", from->label);
        return;
    }
    sc_skin_memory(out, from->label);
    for (int i = 0; i < from->count; i++) {
        sc_skin_memory_put(out, from->paths[i], from->files[i], from->sizes[i]);
    }
}

void sc_skin_source_free(sc_skin_source *s) {
    for (int i = 0; i < s->count; i++) {
        free(s->paths[i]);
        free(s->files[i]);
    }
    free(s->paths);
    free(s->files);
    free(s->sizes);
    free(s->root);
    memset(s, 0, sizeof *s);
}

// MARK: Issues (SkinIssue, SkinRejection)

const char *const sc_skin_reason_names[SC_SKIN_REASONS] = {
    "unreadable",          "unknownSchema",   "badIdentity",       "unknownRole",    "missingRole",  "emptyBinding",
    "duplicateID",         "unresolvedReference", "cyclicReference", "badDigest",    "unsupportedResource",
    "pathOutsideBundle",   "missingPose",     "missingAnchor",     "missingExpression", "outOfBounds", "overBudget",
    "wrongGenerator"};

static void describe_reason(text *t, const sc_skin_issue *issue) {
    text_put(t, sc_skin_reason_names[issue->reason]);
    switch (issue->reason) {
        case SC_SKIN_MISSING_ROLE:
        case SC_SKIN_EMPTY_BINDING:
            break;
        case SC_SKIN_UNKNOWN_SCHEMA:
            text_format(t, "(%lld)", (long long)issue->number);
            break;
        case SC_SKIN_BAD_DIGEST:
            text_put(t, "(expected: ");
            swift_quote(t, issue->expected ? issue->expected : "");
            text_put(t, ", actual: ");
            swift_quote(t, issue->actual ? issue->actual : "");
            text_put(t, ")");
            break;
        case SC_SKIN_CYCLIC_REFERENCE:
            text_put(t, "(");
            swift_array(t, issue->cycle, issue->cycle_count);
            text_put(t, ")");
            break;
        default:
            text_put(t, "(");
            swift_quote(t, issue->text ? issue->text : "");
            text_put(t, ")");
            break;
    }
}

static char *issue_text(const sc_skin_issue *issue) {
    text t = {0};
    text_format(&t, "%s r%lld", issue->package, (long long)issue->revision);
    if (issue->role >= 0) {
        text_format(&t, " %s", sc_skin_role_names[issue->role]);
    }
    if (issue->resource) {
        text_format(&t, " [%s]", issue->resource);
    }
    text_put(&t, ": ");
    describe_reason(&t, issue);
    return text_take(&t);
}

int sc_skin_issue_describe(const sc_skin_issue *issue, char *out, size_t size) {
    char *s = issue_text(issue);
    int n = snprintf(out, size, "%s", s);
    free(s);
    return n;
}

char *sc_skin_rejection_describe(const sc_skin_rejection *r) {
    text t = {0};
    text_format(&t, "%s r%lld rejected: ", r->package ? r->package : "unknown", (long long)r->revision);
    for (int i = 0; i < r->count; i++) {
        char *s = issue_text(&r->issues[i]);
        if (i) {
            text_put(&t, "; ");
        }
        text_put(&t, s);
        free(s);
    }
    return text_take(&t);
}

bool sc_skin_rejection_has(const sc_skin_rejection *r, sc_skin_reason reason) {
    for (int i = 0; i < r->count; i++) {
        if (r->issues[i].reason == reason) {
            return true;
        }
    }
    return false;
}

static void issue_free(sc_skin_issue *i) {
    free(i->package);
    free(i->resource);
    free(i->text);
    free(i->expected);
    free(i->actual);
    for (int k = 0; k < i->cycle_count; k++) {
        free(i->cycle[k]);
    }
    free(i->cycle);
}

void sc_skin_rejection_free(sc_skin_rejection *r) {
    for (int i = 0; i < r->count; i++) {
        issue_free(&r->issues[i]);
    }
    free(r->issues);
    free(r->package);
    memset(r, 0, sizeof *r);
}

/// Appends an issue for the package and revision given; the text, expected and actual are copied.
static sc_skin_issue *add_issue(sc_skin_rejection *r, const char *package, int64_t revision, sc_skin_reason reason, int role,
                                const char *resource, const char *message) {
    if (r->count == r->capacity) {
        r->capacity = r->capacity ? r->capacity * 2 : 8;
        r->issues = realloc(r->issues, sizeof(sc_skin_issue) * (size_t)r->capacity);
        if (!r->issues) {
            abort();
        }
    }
    sc_skin_issue *i = &r->issues[r->count++];
    memset(i, 0, sizeof *i);
    i->package = copy(package);
    i->revision = revision;
    i->reason = reason;
    i->role = role;
    i->resource = copy(resource);
    i->text = copy(message);
    return i;
}

/// A rejection of one issue, as SkinLibrary makes them.
static void reject(sc_skin_rejection *r, const char *package, int64_t revision, sc_skin_reason reason, const char *message,
                   const char *expected, const char *actual) {
    memset(r, 0, sizeof *r);
    sc_skin_rejection_add(r, package, revision, reason, NULL, message, expected, actual);
}

void sc_skin_rejection_add(sc_skin_rejection *r, const char *package, int64_t revision, sc_skin_reason reason, const char *resource,
                           const char *message, const char *expected, const char *actual) {
    if (!r->package) {
        r->package = copy(package);
        r->revision = revision;
    }
    sc_skin_issue *i = add_issue(r, package, revision, reason, -1, resource, message);
    i->expected = copy(expected);
    i->actual = copy(actual);
}

// MARK: Budgets and resolution (SkinBudget, ResolvedSkin)

const sc_skin_budget sc_skin_budget_phone = {"phone", 1 << 20, 64 << 10, 0, 6000};
const sc_skin_budget sc_skin_budget_tablet = {"tablet", 2 << 20, 64 << 10, 0, 9000};
const sc_skin_budget sc_skin_budget_desktop = {"desktop", 4 << 20, 64 << 10, 0, 12000};

const sc_skin_recipe *sc_skin_recipe_for(const sc_skin *skin, sc_skin_role role) {
    return skin->has_recipe[role] ? &skin->recipes[role] : NULL;
}

const char *sc_skin_provenance_of(const sc_skin *skin, const char *resource) {
    for (int i = 0; i < skin->provenance_count; i++) {
        if (strcmp(skin->provenance[i].id, resource) == 0) {
            return skin->provenance[i].record;
        }
    }
    return NULL;
}

const sc_skin_person *sc_skin_variant(const sc_skin *skin, sc_skin_role role, int64_t seed, int64_t instance, const char *ns) {
    int n = skin->people_count[role];
    if (n == 0) {
        return NULL;
    }
    text channel = {0};
    text_format(&channel, "variant.%s", ns);
    int i = sc_variation_pick(n, seed, sc_skin_role_names[role], instance, channel.s);
    free(channel.s);
    return &skin->people[role][i];
}

bool sc_skin_person_equal(const sc_skin_person *a, const sc_skin_person *b) {
    bool same = strcmp(a->id, b->id) == 0 && a->role == b->role && a->figure.style == b->figure.style &&
                memcmp(&a->figure.build, &b->figure.build, sizeof a->figure.build) == 0 &&
                memcmp(&a->figure.look.look, &b->figure.look.look, sizeof a->figure.look.look) == 0 &&
                a->figure.pose_count == b->figure.pose_count && a->figure.anchor_count == b->figure.anchor_count &&
                a->face.style == b->face.style && a->face.signals == b->face.signals &&
                memcmp(&a->face.sheet, &b->face.sheet, sizeof a->face.sheet) == 0 && sc_paint_equal(a->face.ink, b->face.ink) &&
                sc_paint_equal(a->face.open, b->face.open) && sc_paint_equal(a->face.tongue, b->face.tongue) &&
                sc_skin_recipe_equal(&a->portrait, &b->portrait);
    for (int i = 0; same && i < 6; i++) {
        same = sc_paint_equal(a->figure.look.colours[i], b->figure.look.colours[i]);
    }
    // The recipe's own names, as dictionaries: the same name to the same kind.
    for (int i = 0; same && i < a->figure.pose_count; i++) {
        same = sc_skin_figure_pose(&b->figure, a->figure.poses[i].name) == a->figure.poses[i].kind;
    }
    for (int i = 0; same && i < a->figure.anchor_count; i++) {
        same = sc_skin_figure_anchor(&b->figure, a->figure.anchors[i].name) == a->figure.anchors[i].kind;
    }
    for (int k = 0; same && k < 8; k++) {
        same = (a->poses[k] == NULL) == (b->poses[k] == NULL) && (!a->poses[k] || strcmp(a->poses[k], b->poses[k]) == 0);
    }
    for (int k = 0; same && k < SC_SKIN_ANCHORS; k++) {
        same = (a->anchors[k] == NULL) == (b->anchors[k] == NULL) && (!a->anchors[k] || strcmp(a->anchors[k], b->anchors[k]) == 0);
    }
    return same;
}

static void person_free(sc_skin_person *p) {
    free(p->id);
    sc_skin_figure_free(&p->figure);
}

void sc_skin_free(sc_skin *skin) {
    if (!skin) {
        return;
    }
    for (int r = 0; r < SC_SKIN_ROLES; r++) {
        for (int i = 0; i < skin->people_count[r]; i++) {
            person_free(&skin->people[r][i]);
        }
        free(skin->people[r]);
    }
    for (int i = 0; i < skin->provenance_count; i++) {
        free(skin->provenance[i].id);
        free(skin->provenance[i].record);
    }
    free(skin->provenance);
    for (int i = 0; i < skin->document_count; i++) {
        sc_json_free(skin->documents[i]);
    }
    free(skin->documents);
    free(skin->id);
    free(skin->name);
    free(skin);
}

// MARK: Validation (SkinValidator.swift)

/// SkinCatalogEntry.
typedef struct entry {
    char *id, *kind, *path, *sha256, *provenance, *fallback;
    int use_count;
    char **uses;
} entry;

/// SkinVariant, pointing into the manifest.
typedef struct variant {
    const char *id, *world, *close_up, *expressions;
    const sc_json *poses, *anchors;
} variant;

/// SkinBinding.
typedef struct binding {
    enum { NONE, RESOURCE, SERVICE, VARIANTS } kind;
    const char *resource;
    int service;
    int count;
    variant *variants;
} binding;

/// A recipe that parsed, by its resource.
typedef struct parsed {
    const char *id;
    sc_skin_recipe recipe;
} parsed;

typedef struct pass {
    const sc_skin_source *source;
    const sc_skin_budget *budget;
    char *id;
    int64_t revision;
    sc_skin_rejection issues;
    int64_t bytes;
    int entry_count;
    entry *entries;
    int parsed_count;
    parsed *recipes;
    int document_count;
    sc_json **documents;
    binding roles[SC_SKIN_ROLES];
} pass;

static sc_skin_issue *issue(pass *p, sc_skin_reason reason, int role, const char *resource, const char *message) {
    return add_issue(&p->issues, p->id, p->revision, reason, role, resource, message);
}

/// Pass.read: a confined path's bytes, counted against the package's budget, or NULL with an issue.
static unsigned char *pass_read(pass *p, const char *path, const char *resource, size_t *size) {
    if (!sc_skin_path_confined(path)) {
        issue(p, SC_SKIN_PATH_OUTSIDE_BUNDLE, -1, resource, path);
        return NULL;
    }
    unsigned char *b = sc_skin_source_read(p->source, path, size);
    if (!b) {
        issue(p, SC_SKIN_UNREADABLE, -1, resource, path);
        return NULL;
    }
    p->bytes += (int64_t)*size;
    return b;
}

static void keep(pass *p, sc_json *document) {
    p->documents = realloc(p->documents, sizeof(sc_json *) * (size_t)(p->document_count + 1));
    if (!p->documents) {
        abort();
    }
    p->documents[p->document_count++] = document;
}

/// Pass.isIdentifier: 1 to 64 of a-z, 0-9 and the hyphen.
static bool is_identifier(const char *s) {
    size_t n = s ? strlen(s) : 0;
    if (n == 0 || n > 64) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '-')) {
            return false;
        }
    }
    return true;
}

/// Character.isHexDigit && !isUppercase for one scalar: an ASCII or a fullwidth digit or lowercase letter a-f.
static bool lowercase_hex(uint32_t cp) {
    return (cp >= '0' && cp <= '9') || (cp >= 'a' && cp <= 'f') || (cp >= 0xFF10 && cp <= 0xFF19) || (cp >= 0xFF41 && cp <= 0xFF46);
}

/// The catalog's digest check: 64 characters, each a hex digit that is not uppercase.
static bool digest_shaped(const char *s) {
    const unsigned char *b = (const unsigned char *)s;
    int characters = 0;
    while (*b) {
        uint32_t cp;
        int n;
        if (b[0] < 0x80) {
            cp = b[0], n = 1;
        } else if ((b[0] & 0xE0) == 0xC0 && b[1]) {
            cp = ((uint32_t)(b[0] & 0x1F) << 6) | (b[1] & 0x3F), n = 2;
        } else if ((b[0] & 0xF0) == 0xE0 && b[1] && b[2]) {
            cp = ((uint32_t)(b[0] & 0x0F) << 12) | ((uint32_t)(b[1] & 0x3F) << 6) | (b[2] & 0x3F), n = 3;
        } else {
            return false;
        }
        if (!lowercase_hex(cp)) {
            return false;
        }
        b += n;
        characters++;
    }
    return characters == 64;
}

static const entry *entry_named(const pass *p, const char *id) {
    for (int i = 0; id && i < p->entry_count; i++) {
        if (strcmp(p->entries[i].id, id) == 0) {
            return &p->entries[i];
        }
    }
    return NULL;
}

static const sc_skin_recipe *parsed_named(const pass *p, const char *id) {
    for (int i = 0; id && i < p->parsed_count; i++) {
        if (strcmp(p->recipes[i].id, id) == 0) {
            return &p->recipes[i].recipe;
        }
    }
    return NULL;
}

static int compare_entries(const void *a, const void *b) { return strcmp(((const entry *)a)->id, ((const entry *)b)->id); }

/// Pass.catalog: the catalog's entries, each checked, sorted by identifier.
static void read_catalog(pass *p, const sc_json *list) {
    int n = list && list->type == SC_JSON_ARRAY ? list->count : 0;
    p->entries = calloc((size_t)(n > 0 ? n : 1), sizeof(entry));
    if (!p->entries) {
        abort();
    }
    static const char *const allowed[] = {"id", "kind", "path", "sha256", "provenance", "uses", "fallback", NULL};
    for (int i = 0; i < n; i++) {
        const sc_json *o = list->items[i];
        const char *rid = o->type == SC_JSON_OBJECT ? string_of(o, "id") : NULL;
        if (!rid || !is_identifier(rid)) {
            issue(p, SC_SKIN_BAD_IDENTITY, -1, NULL, "catalog entry without an identifier");
            continue;
        }
        if (entry_named(p, rid)) {
            issue(p, SC_SKIN_DUPLICATE_ID, -1, rid, rid);
            continue;
        }
        char **extra;
        int count = extra_keys(o, allowed, &extra);
        if (count > 0) {
            text t = {0};
            text_put(&t, "unknown entry keys ");
            swift_array(&t, extra, count);
            issue(p, SC_SKIN_UNSUPPORTED_RESOURCE, -1, rid, t.s);
            free(t.s);
        }
        free(extra);
        const char *kind = string_of(o, "kind") ? string_of(o, "kind") : "";
        if (strcmp(kind, "recipe") != 0) {
            text t = {0};
            text_format(&t, "kind %s", kind);
            issue(p, SC_SKIN_UNSUPPORTED_RESOURCE, -1, rid, t.s);
            free(t.s);
            continue;
        }
        const char *path = string_of(o, "path");
        if (!path) {
            issue(p, SC_SKIN_UNREADABLE, -1, rid, "no path");
            continue;
        }
        if (!sc_skin_path_confined(path)) {
            issue(p, SC_SKIN_PATH_OUTSIDE_BUNDLE, -1, rid, path);
            continue;
        }
        const char *sha = string_of(o, "sha256");
        if (!sha || !digest_shaped(sha)) {
            sc_skin_issue *x = issue(p, SC_SKIN_BAD_DIGEST, -1, rid, NULL);
            x->expected = copy(sha ? sha : "none");
            x->actual = copy("not computed");
            continue;
        }
        const char *provenance = string_of(o, "provenance");
        if (!provenance || !*provenance) {
            issue(p, SC_SKIN_UNSUPPORTED_RESOURCE, -1, rid, "no provenance record");
            continue;
        }
        entry *e = &p->entries[p->entry_count++];
        e->id = copy(rid);
        e->kind = copy(kind);
        e->path = copy(path);
        e->sha256 = copy(sha);
        e->provenance = copy(provenance);
        e->fallback = copy(string_of(o, "fallback"));
        const sc_json *uses = sc_json_get(o, "uses");
        if (uses && uses->type == SC_JSON_ARRAY) {
            e->uses = calloc((size_t)(uses->count > 0 ? uses->count : 1), sizeof(char *));
            if (!e->uses) {
                abort();
            }
            for (int u = 0; u < uses->count; u++) {
                if (uses->items[u]->type == SC_JSON_STRING) {
                    e->uses[e->use_count++] = copy(uses->items[u]->string);
                }
            }
        }
    }
    qsort(p->entries, (size_t)p->entry_count, sizeof(entry), compare_entries);
}

// Pass.references: unresolved uses and fallbacks, then each cycle once.

typedef struct walk {
    int *state;
    int *stack, depth;
    int reported_count;
    char **reported;
} walk;

static int entry_index(const pass *p, const char *id) {
    const entry *e = entry_named(p, id);
    return e ? (int)(e - p->entries) : -1;
}

/// A cycle's members sorted and joined, the key it is reported under.
static char *cycle_key(const pass *p, const int *members, int count) {
    char **names = malloc(sizeof(char *) * (size_t)count);
    if (!names) {
        abort();
    }
    for (int i = 0; i < count; i++) {
        names[i] = p->entries[members[i]].id;
    }
    qsort(names, (size_t)count, sizeof *names, compare_strings);
    text t = {0};
    for (int i = 0; i < count; i++) {
        text_format(&t, i ? ",%s" : "%s", names[i]);
    }
    free(names);
    return text_take(&t);
}

static void visit(pass *p, walk *w, int id) {
    w->state[id] = 1;
    w->stack[w->depth++] = id;
    const entry *e = &p->entries[id];
    for (int k = 0; k <= e->use_count; k++) {
        const char *name = k < e->use_count ? e->uses[k] : e->fallback;
        int n = name ? entry_index(p, name) : -1;
        if (n < 0) {
            continue;
        }
        if (w->state[n] == 1) {
            int start = w->depth - 1;
            while (start > 0 && w->stack[start] != n) {
                start--;
            }
            char *key = cycle_key(p, &w->stack[start], w->depth - start);
            bool seen = false;
            for (int r = 0; r < w->reported_count && !seen; r++) {
                seen = strcmp(w->reported[r], key) == 0;
            }
            if (seen) {
                free(key);
                continue;
            }
            w->reported = realloc(w->reported, sizeof(char *) * (size_t)(w->reported_count + 1));
            if (!w->reported) {
                abort();
            }
            w->reported[w->reported_count++] = key;
            sc_skin_issue *x = issue(p, SC_SKIN_CYCLIC_REFERENCE, -1, p->entries[n].id, NULL);
            x->cycle_count = w->depth - start;
            x->cycle = malloc(sizeof(char *) * (size_t)x->cycle_count);
            if (!x->cycle) {
                abort();
            }
            for (int i = 0; i < x->cycle_count; i++) {
                x->cycle[i] = copy(p->entries[w->stack[start + i]].id);
            }
        } else if (w->state[n] == 0) {
            visit(p, w, n);
        }
    }
    w->depth--;
    w->state[id] = 2;
}

static void references(pass *p) {
    for (int i = 0; i < p->entry_count; i++) {
        const entry *e = &p->entries[i];
        for (int u = 0; u < e->use_count; u++) {
            if (!entry_named(p, e->uses[u])) {
                issue(p, SC_SKIN_UNRESOLVED_REFERENCE, -1, e->id, e->uses[u]);
            }
        }
        if (e->fallback && !entry_named(p, e->fallback)) {
            issue(p, SC_SKIN_UNRESOLVED_REFERENCE, -1, e->id, e->fallback);
        }
    }
    int n = p->entry_count > 0 ? p->entry_count : 1;
    walk w = {calloc((size_t)n, sizeof(int)), calloc((size_t)n, sizeof(int)), 0, 0, NULL};
    if (!w.state || !w.stack) {
        abort();
    }
    for (int i = 0; i < p->entry_count; i++) {
        if (w.state[i] == 0) {
            visit(p, &w, i);
        }
    }
    for (int i = 0; i < w.reported_count; i++) {
        free(w.reported[i]);
    }
    free(w.reported);
    free(w.state);
    free(w.stack);
}

static bool role_has_issue(const pass *p, int role) {
    for (int i = 0; i < p->issues.count; i++) {
        if (p->issues.issues[i].role == role) {
            return true;
        }
    }
    return false;
}

/// Pass.bindings: each role's binding, walked by key (the Swift walks its dictionary in no set order).
static void bindings(pass *p, const sc_json *roles) {
    static const char *const none[] = {NULL};
    char **keys;
    int count = extra_keys(roles, none, &keys);
    for (int k = 0; k < count; k++) {
        const char *key = keys[k];
        const sc_json *value = sc_json_get(roles, key);
        int role = sc_skin_role_named(key);
        if (role < 0) {
            issue(p, SC_SKIN_UNKNOWN_ROLE, -1, NULL, key);
            continue;
        }
        binding *b = &p->roles[role];
        if (value->type == SC_JSON_STRING) {
            if (!*value->string) {
                issue(p, SC_SKIN_EMPTY_BINDING, role, NULL, NULL);
            } else {
                b->kind = RESOURCE;
                b->resource = value->string;
            }
        } else if (value->type == SC_JSON_OBJECT) {
            int service = sc_skin_service_named(string_of(value, "service"));
            if (service < 0 || value->count != 1) {
                // The Swift writes the object as its dictionary describes itself; this writes it as JSON.
                char *json = sc_json_write(value);
                text t = {0};
                text_format(&t, "service binding %s", json);
                issue(p, SC_SKIN_UNSUPPORTED_RESOURCE, role, NULL, t.s);
                free(t.s);
                free(json);
                continue;
            }
            b->kind = SERVICE;
            b->service = service;
        } else if (value->type == SC_JSON_ARRAY) {
            if (value->count == 0) {
                issue(p, SC_SKIN_EMPTY_BINDING, role, NULL, NULL);
                continue;
            }
            b->variants = calloc((size_t)value->count, sizeof(variant));
            if (!b->variants) {
                abort();
            }
            for (int i = 0; i < value->count; i++) {
                const sc_json *o = value->items[i];
                variant v = {string_of(o, "variant"), string_of(o, "world"), string_of(o, "closeUp"), string_of(o, "expressions"),
                             sc_json_get(o, "poses"), sc_json_get(o, "anchors")};
                if (!v.id || !v.world || !v.close_up || !v.expressions || !v.poses || v.poses->type != SC_JSON_OBJECT || !v.anchors ||
                    v.anchors->type != SC_JSON_OBJECT) {
                    issue(p, SC_SKIN_UNSUPPORTED_RESOURCE, role, NULL, "incomplete variant");
                    continue;
                }
                b->variants[b->count++] = v;
            }
            b->kind = VARIANTS;
        } else {
            issue(p, SC_SKIN_EMPTY_BINDING, role, NULL, NULL);
        }
    }
    free(keys);
    for (int role = 0; role < SC_SKIN_ROLES; role++) {
        if (p->roles[role].kind == NONE && !role_has_issue(p, role)) {
            issue(p, SC_SKIN_MISSING_ROLE, role, NULL, NULL);
        }
    }
}

/// A variant's name for a kind: the string its poses or anchors object gives, else NULL (compactMapValues drops the
/// rest).
static const char *mapped(const sc_json *object, const char *kind) {
    const sc_json *v = sc_json_get(object, kind);
    return v && v->type == SC_JSON_STRING ? v->string : NULL;
}

/// Pass.person: a variant resolved against its recipes, or false with its issues.
static bool person(pass *p, const variant *v, int role, sc_skin_person *out) {
    bool ok = true;
    const char *ids[3] = {v->world, v->close_up, v->expressions};
    for (int i = 0; i < 3; i++) {
        if (!entry_named(p, ids[i])) {
            issue(p, SC_SKIN_UNRESOLVED_REFERENCE, role, v->id, ids[i]);
            ok = false;
        }
    }
    const sc_skin_recipe *world = parsed_named(p, v->world), *close_up = parsed_named(p, v->close_up),
                         *faces = parsed_named(p, v->expressions);
    if (!ok || !world || !close_up || !faces) {
        return false;
    }
    memset(out, 0, sizeof *out);
    text t = {0};
    if (!sc_skin_figure_read(world, &out->figure)) {
        text_format(&t, "world %s", v->world);
        issue(p, SC_SKIN_WRONG_GENERATOR, role, v->id, t.s);
        free(t.s);
        return false;
    }
    if (close_up->generator != SC_SKIN_GENERATOR_PORTRAIT) {
        text_format(&t, "close-up %s", v->close_up);
        issue(p, SC_SKIN_WRONG_GENERATOR, role, v->id, t.s);
        free(t.s);
        sc_skin_figure_free(&out->figure);
        return false;
    }
    if (!sc_skin_face_read(faces, &out->face)) {
        text_format(&t, "expressions %s", v->expressions);
        issue(p, SC_SKIN_WRONG_GENERATOR, role, v->id, t.s);
        free(t.s);
        sc_skin_figure_free(&out->figure);
        return false;
    }
    for (int s = 0; s < 6; s++) {
        if (!(out->face.signals & (1u << s))) {
            issue(p, SC_SKIN_MISSING_EXPRESSION, role, v->id, sc_skin_signal_names[s]);
            ok = false;
        }
    }
    bool spectator = has_prefix((sc_skin_role)role, "spectator");
    const fc_pose *poses = spectator ? sc_skin_spectator_poses : sc_skin_field_poses;
    int pose_count = spectator ? 5 : 3;
    for (int i = 0; i < pose_count; i++) {
        const char *name = mapped(v->poses, sc_skin_pose_names[poses[i]]);
        if (!name || sc_skin_figure_pose(&out->figure, name) != (int)poses[i]) {
            issue(p, SC_SKIN_MISSING_POSE, role, v->id, sc_skin_pose_names[poses[i]]);
            ok = false;
            continue;
        }
        out->poses[poses[i]] = name;
    }
    const sc_skin_anchor *anchors = spectator ? sc_skin_spectator_anchors : sc_skin_field_anchors;
    int anchor_count = spectator ? 11 : 9;
    for (int i = 0; i < anchor_count; i++) {
        const char *name = mapped(v->anchors, sc_skin_anchor_names[anchors[i]]);
        if (!name || sc_skin_figure_anchor(&out->figure, name) != (int)anchors[i]) {
            issue(p, SC_SKIN_MISSING_ANCHOR, role, v->id, sc_skin_anchor_names[anchors[i]]);
            ok = false;
            continue;
        }
        out->anchors[anchors[i]] = name;
    }
    if (!ok) {
        sc_skin_figure_free(&out->figure);
        return false;
    }
    out->id = copy(v->id);
    out->role = (sc_skin_role)role;
    out->portrait = *close_up;
    return true;
}

/// Pass.resolve: every binding against the catalog and its recipes, into the skin; false if any issue was found.
static bool resolve(pass *p, sc_skin *skin) {
    char **variant_ids = NULL;
    int variant_count = 0;
    float pupils[64];
    int pupil_count = 0;
    bool pupils_overflow = false;
    for (int role = 0; role < SC_SKIN_ROLES; role++) {
        skin->services[role] = -1;
        const binding *b = &p->roles[role];
        text t = {0};
        switch (b->kind) {
            case NONE:
                break;
            case SERVICE:
                if (!sc_skin_service_fills((sc_skin_service)b->service, (sc_skin_role)role)) {
                    text_format(&t, "service %s", sc_skin_service_names[b->service]);
                    issue(p, SC_SKIN_WRONG_GENERATOR, role, NULL, t.s);
                    free(t.s);
                    break;
                }
                skin->services[role] = b->service;
                break;
            case RESOURCE: {
                if (sc_skin_role_is_actor((sc_skin_role)role)) {
                    issue(p, SC_SKIN_UNSUPPORTED_RESOURCE, role, NULL, "a person role needs variants");
                    break;
                }
                if (!entry_named(p, b->resource)) {
                    issue(p, SC_SKIN_UNRESOLVED_REFERENCE, role, NULL, b->resource);
                    break;
                }
                const sc_skin_recipe *recipe = parsed_named(p, b->resource);
                if (!recipe) {
                    break;
                }
                if (!sc_skin_generator_fills(recipe->generator, (sc_skin_role)role)) {
                    issue(p, SC_SKIN_WRONG_GENERATOR, role, b->resource, sc_skin_generator_names[recipe->generator]);
                    break;
                }
                skin->has_recipe[role] = true;
                skin->recipes[role] = *recipe;
                break;
            }
            case VARIANTS: {
                if (!sc_skin_role_is_actor((sc_skin_role)role)) {
                    issue(p, SC_SKIN_UNSUPPORTED_RESOURCE, role, NULL, "variants for a single role");
                    break;
                }
                sc_skin_person *list = calloc((size_t)(b->count > 0 ? b->count : 1), sizeof(sc_skin_person));
                if (!list) {
                    abort();
                }
                int n = 0;
                for (int i = 0; i < b->count; i++) {
                    const variant *v = &b->variants[i];
                    if (!is_identifier(v->id)) {
                        text_format(&t, "variant %s", v->id);
                        issue(p, SC_SKIN_BAD_IDENTITY, role, NULL, t.s);
                        free(text_take(&t));
                        continue;
                    }
                    bool repeated = false;
                    for (int k = 0; k < variant_count && !repeated; k++) {
                        repeated = strcmp(variant_ids[k], v->id) == 0;
                    }
                    if (repeated) {
                        issue(p, SC_SKIN_DUPLICATE_ID, role, NULL, v->id);
                        continue;
                    }
                    variant_ids = realloc(variant_ids, sizeof(char *) * (size_t)(variant_count + 1));
                    if (!variant_ids) {
                        abort();
                    }
                    variant_ids[variant_count++] = (char *)v->id;
                    if (person(p, v, role, &list[n])) {
                        bool known = false;
                        for (int k = 0; k < pupil_count && !known; k++) {
                            known = pupils[k] == list[n].face.sheet.pupil;
                        }
                        if (!known) {
                            if (pupil_count < 64) {
                                pupils[pupil_count++] = list[n].face.sheet.pupil;
                            } else {
                                pupils_overflow = true;
                            }
                        }
                        n++;
                    }
                }
                if (n > 0) {
                    skin->people[role] = list;
                    skin->people_count[role] = n;
                } else {
                    free(list);
                }
                break;
            }
        }
    }
    free(variant_ids);
    if (pupil_count > 1 || pupils_overflow) {
        text t = {0};
        text_format(&t, "face sheets use %d different pupil sizes", pupil_count);
        issue(p, SC_SKIN_OUT_OF_BOUNDS, -1, NULL, t.s);
        free(t.s);
    }
    return p->issues.count == 0;
}

/// SkinValidator.estimateInstances: every person once, five articulated people, three deliveries, residue on every
/// interactive figure and the venue's pieces.
static int64_t estimate_instances(const sc_skin *skin) {
    int64_t companions = 0;
    if (skin->has_recipe[SC_SKIN_ROLE_VENUE_SEAT]) {
        companions = int_or(skin->recipes[SC_SKIN_ROLE_VENUE_SEAT].parameters, "count", 0);
    }
    int64_t venue = 1200, articulated = 5 * 40, deliveries = 3 * 16, residue = 192 * SC_RESIDUE_MAX_MARKS;
    return 192 + companions + articulated + deliveries + residue + venue;
}

static void pass_free(pass *p) {
    for (int i = 0; i < p->entry_count; i++) {
        entry *e = &p->entries[i];
        free(e->id);
        free(e->kind);
        free(e->path);
        free(e->sha256);
        free(e->provenance);
        free(e->fallback);
        for (int u = 0; u < e->use_count; u++) {
            free(e->uses[u]);
        }
        free(e->uses);
    }
    free(p->entries);
    free(p->recipes);
    for (int r = 0; r < SC_SKIN_ROLES; r++) {
        free(p->roles[r].variants);
    }
    for (int i = 0; i < p->document_count; i++) {
        sc_json_free(p->documents[i]);
    }
    free(p->documents);
    free(p->id);
}

static bool any_unreadable(const pass *p) { return sc_skin_rejection_has(&p->issues, SC_SKIN_UNREADABLE); }

/// Pass.run.
static sc_skin *run(pass *p) {
    size_t manifest_size = 0, catalog_size = 0;
    unsigned char *manifest_bytes = pass_read(p, SC_SKIN_MANIFEST, NULL, &manifest_size);
    sc_json *manifest = manifest_bytes ? sc_skin_json_parse(manifest_bytes, manifest_size, NULL, 0) : NULL;
    if (!manifest || manifest->type != SC_JSON_OBJECT) {
        if (p->issues.count == 0) {
            issue(p, SC_SKIN_UNREADABLE, -1, NULL, SC_SKIN_MANIFEST);
        }
        sc_json_free(manifest);
        free(manifest_bytes);
        return NULL;
    }
    keep(p, manifest);
    int64_t schema = int_or(manifest, "schema", -1);
    free(p->id);
    p->id = copy(string_of(manifest, "id") ? string_of(manifest, "id") : "unknown");
    p->revision = int_or(manifest, "revision", 0);
    if (schema != 1) {
        issue(p, SC_SKIN_UNKNOWN_SCHEMA, -1, NULL, NULL)->number = schema;
        free(manifest_bytes);
        return NULL;
    }
    static const char *const allowed[] = {"schema", "id", "revision", "name", "catalog", "roles", NULL};
    char **extra;
    int count = extra_keys(manifest, allowed, &extra);
    if (count > 0) {
        text t = {0};
        text_put(&t, "unknown manifest keys ");
        swift_array(&t, extra, count);
        issue(p, SC_SKIN_UNSUPPORTED_RESOURCE, -1, NULL, t.s);
        free(t.s);
    }
    free(extra);
    text t = {0};
    if (!is_identifier(p->id)) {
        text_format(&t, "package id %s", p->id);
        issue(p, SC_SKIN_BAD_IDENTITY, -1, NULL, t.s);
        free(text_take(&t));
    }
    if (p->revision <= 0) {
        text_format(&t, "revision %lld", (long long)p->revision);
        issue(p, SC_SKIN_BAD_IDENTITY, -1, NULL, t.s);
        free(text_take(&t));
    }
    const char *name = string_of(manifest, "name") ? string_of(manifest, "name") : p->id;
    const char *catalog_id = string_of(manifest, "catalog");
    if (!catalog_id || !is_identifier(catalog_id)) {
        issue(p, SC_SKIN_BAD_IDENTITY, -1, NULL, "catalog");
        free(manifest_bytes);
        return NULL;
    }
    text_format(&t, "%s.json", catalog_id);
    char *catalog_path = text_take(&t);
    unsigned char *catalog_bytes = pass_read(p, catalog_path, NULL, &catalog_size);
    sc_json *catalog = catalog_bytes ? sc_skin_json_parse(catalog_bytes, catalog_size, NULL, 0) : NULL;
    if (!catalog || catalog->type != SC_JSON_OBJECT) {
        if (!any_unreadable(p)) {
            issue(p, SC_SKIN_UNREADABLE, -1, NULL, catalog_path);
        }
        sc_json_free(catalog);
        free(catalog_path);
        free(catalog_bytes);
        free(manifest_bytes);
        return NULL;
    }
    free(catalog_path);
    keep(p, catalog);
    int64_t catalog_schema;
    if (!sc_skin_json_int(sc_json_get(catalog, "schema"), &catalog_schema) || catalog_schema != 1) {
        issue(p, SC_SKIN_UNKNOWN_SCHEMA, -1, NULL, NULL)->number = int_or(catalog, "schema", -1);
        free(catalog_bytes);
        free(manifest_bytes);
        return NULL;
    }
    const char *catalog_own = string_of(catalog, "id");
    if (!catalog_own || strcmp(catalog_own, catalog_id) != 0) {
        text_format(&t, "catalog id %s", catalog_own ? catalog_own : "none");
        issue(p, SC_SKIN_BAD_IDENTITY, -1, NULL, t.s);
        free(text_take(&t));
    }
    read_catalog(p, sc_json_get(catalog, "resources"));

    // Each resource in identifier order: its size, its digest, its JSON and its recipe.
    p->recipes = calloc((size_t)(p->entry_count > 0 ? p->entry_count : 1), sizeof(parsed));
    if (!p->recipes) {
        abort();
    }
    for (int i = 0; i < p->entry_count; i++) {
        const entry *e = &p->entries[i];
        size_t size;
        unsigned char *data = pass_read(p, e->path, e->id, &size);
        if (!data) {
            continue;
        }
        if ((int64_t)size > p->budget->max_resource_bytes) {
            text_format(&t, "%zu bytes exceeds %lld", size, (long long)p->budget->max_resource_bytes);
            issue(p, SC_SKIN_OVER_BUDGET, -1, e->id, t.s);
            free(text_take(&t));
            free(data);
            continue;
        }
        char actual[65];
        sc_sha256_hex(data, size, actual);
        if (strcmp(actual, e->sha256) != 0) {
            sc_skin_issue *x = issue(p, SC_SKIN_BAD_DIGEST, -1, e->id, NULL);
            x->expected = copy(e->sha256);
            x->actual = copy(actual);
            free(data);
            continue;
        }
        sc_json *json = sc_skin_json_parse(data, size, NULL, 0);
        free(data);
        if (!json) {
            issue(p, SC_SKIN_UNREADABLE, -1, e->id, e->path);
            continue;
        }
        keep(p, json);
        sc_skin_reason reason;
        char *message = NULL;
        sc_skin_recipe recipe;
        if (recipe_parse(json, &recipe, &reason, &message)) {
            p->recipes[p->parsed_count++] = (parsed){e->id, recipe};
        } else {
            issue(p, reason, -1, e->id, message);
        }
        free(message);
    }
    references(p);
    const sc_json *roles = sc_json_get(manifest, "roles");
    sc_json *no_roles = NULL;
    if (!roles || roles->type != SC_JSON_OBJECT) {
        roles = no_roles = sc_json_object();
    }
    bindings(p, roles);

    sc_skin *skin = calloc(1, sizeof(sc_skin));
    if (!skin) {
        abort();
    }
    bool resolved = resolve(p, skin);
    sc_json_free(no_roles);
    if (p->bytes > p->budget->max_package_bytes) {
        text_format(&t, "package %lld bytes exceeds %lld", (long long)p->bytes, (long long)p->budget->max_package_bytes);
        issue(p, SC_SKIN_OVER_BUDGET, -1, NULL, t.s);
        free(text_take(&t));
    }
    if (!resolved) {
        sc_skin_free(skin);
        free(catalog_bytes);
        free(manifest_bytes);
        return NULL;
    }
    skin->estimated_instances = estimate_instances(skin);
    if (skin->estimated_instances > p->budget->max_instances) {
        text_format(&t, "about %lld instances exceeds %lld", (long long)skin->estimated_instances, (long long)p->budget->max_instances);
        issue(p, SC_SKIN_OVER_BUDGET, -1, NULL, t.s);
        free(text_take(&t));
    }
    // The identity digest: the manifest's bytes, a zero byte and the catalog's.
    sc_sha256 h;
    unsigned char d[32], zero = 0;
    sc_sha256_init(&h);
    sc_sha256_update(&h, manifest_bytes, manifest_size);
    sc_sha256_update(&h, &zero, 1);
    sc_sha256_update(&h, catalog_bytes, catalog_size);
    sc_sha256_final(&h, d);
    for (int i = 0; i < 32; i++) {
        snprintf(skin->digest + 2 * i, 3, "%02x", d[i]);
    }
    free(catalog_bytes);
    free(manifest_bytes);
    skin->id = copy(p->id);
    skin->revision = p->revision;
    skin->name = copy(name);
    skin->bytes = p->bytes;
    skin->provenance = calloc((size_t)(p->entry_count > 0 ? p->entry_count : 1), sizeof(sc_skin_provenance));
    if (!skin->provenance) {
        abort();
    }
    for (int i = 0; i < p->entry_count; i++) {
        skin->provenance[skin->provenance_count++] = (sc_skin_provenance){copy(p->entries[i].id), copy(p->entries[i].provenance)};
    }
    // The skin keeps the documents its recipes and names point into.
    skin->documents = p->documents;
    skin->document_count = p->document_count;
    p->documents = NULL;
    p->document_count = 0;
    return skin;
}

sc_skin *sc_skin_validate(const sc_skin_source *source, const sc_skin_budget *budget, sc_skin_rejection *rejection) {
    pass p;
    memset(&p, 0, sizeof p);
    p.source = source;
    p.budget = budget ? budget : &sc_skin_budget_phone;
    p.id = copy("unknown");
    sc_skin *skin = run(&p);
    if (skin && p.issues.count == 0) {
        pass_free(&p);
        sc_skin_rejection_free(&p.issues);
        if (rejection) {
            memset(rejection, 0, sizeof *rejection);
        }
        return skin;
    }
    sc_skin_free(skin);
    p.issues.package = copy(p.id);
    p.issues.revision = p.revision;
    if (rejection) {
        *rejection = p.issues;
    } else {
        sc_skin_rejection_free(&p.issues);
    }
    pass_free(&p);
    return NULL;
}

// MARK: The bundled packages (SkinPins.swift, SkinLibrary.swift)

const sc_skin_pin sc_skin_pins[SC_SKIN_BUNDLED] = {
    {"field", 3, "ff59a839f878d065c8506f463f4ecf52f51b971887a5df581bbb882b6ac1291f"},
    {"shapes", 1, "13dad03a740bfd6d942481c57352df9c05159b13c5cfd4c783516eec2f4a507a"},
};

const sc_skin_pin *sc_skin_pin_for(const char *id) {
    for (int i = 0; id && i < SC_SKIN_BUNDLED; i++) {
        if (strcmp(sc_skin_pins[i].id, id) == 0) {
            return &sc_skin_pins[i];
        }
    }
    return NULL;
}

const char *sc_skin_display_name(const char *id) {
    if (strcmp(id, "field") == 0) {
        return "Field";
    }
    if (strcmp(id, "shapes") == 0) {
        return "Shapes";
    }
    return id;
}

bool sc_skin_bundled(const char *root, const char *id, sc_skin_source *out) {
    if (!sc_skin_pin_for(id) || !root) {
        return false;
    }
    text t = {0};
    text_format(&t, "%s/%s", root, id);
    sc_skin_directory(out, t.s);
    free(t.s);
    return true;
}

sc_skin *sc_skin_stage(const char *root, const char *id, const sc_skin_budget *budget, const sc_skin_source *source,
                       sc_skin_rejection *rejection) {
    sc_skin_rejection none;
    sc_skin_rejection *r = rejection ? rejection : &none;
    memset(r, 0, sizeof *r);
    sc_skin_source bundled;
    bool own = false;
    if (!source) {
        if (!sc_skin_bundled(root, id, &bundled)) {
            text t = {0};
            text_format(&t, "no bundled package %s", id);
            reject(r, id, 0, SC_SKIN_UNREADABLE, t.s, NULL, NULL);
            free(t.s);
            if (!rejection) {
                sc_skin_rejection_free(r);
            }
            return NULL;
        }
        source = &bundled;
        own = true;
    }
    sc_skin *skin = sc_skin_validate(source, budget, r);
    if (own) {
        sc_skin_source_free(&bundled);
    }
    if (skin && strcmp(skin->id, id) != 0) {
        text t = {0};
        text_format(&t, "package %s staged as %s", skin->id, id);
        reject(r, skin->id, skin->revision, SC_SKIN_BAD_IDENTITY, t.s, NULL, NULL);
        free(t.s);
        sc_skin_free(skin);
        skin = NULL;
    }
    const sc_skin_pin *pin = skin ? sc_skin_pin_for(skin->id) : NULL;
    if (pin && pin->revision == skin->revision && strcmp(pin->digest, skin->digest) != 0) {
        reject(r, skin->id, skin->revision, SC_SKIN_BAD_DIGEST, NULL, pin->digest, skin->digest);
        sc_skin_free(skin);
        skin = NULL;
    }
    if (!rejection) {
        sc_skin_rejection_free(r);
    }
    return skin;
}

bool sc_skin_staging_fell_back(const sc_skin_staging *s) { return s->skin && strcmp(s->skin->id, s->requested) != 0; }

void sc_skin_staging_free(sc_skin_staging *s) {
    sc_skin_free(s->skin);
    for (int i = 0; i < s->failure_count; i++) {
        sc_skin_rejection_free(&s->failures[i]);
    }
    memset(s, 0, sizeof *s);
}

/// stageWithFallback's attempt: the bundled package, or the one the lookup gives (a missing one is a rejection).
static sc_skin *attempt(const char *root, const char *id, const sc_skin_budget *budget, sc_skin_lookup lookup, void *context,
                        sc_skin_rejection *rejection) {
    if (!lookup) {
        return sc_skin_stage(root, id, budget, NULL, rejection);
    }
    const sc_skin_source *package = lookup(context, id);
    if (!package) {
        text t = {0};
        text_format(&t, "no package %s", id);
        reject(rejection, id, 0, SC_SKIN_UNREADABLE, t.s, NULL, NULL);
        free(t.s);
        return NULL;
    }
    return sc_skin_stage(root, id, budget, package, rejection);
}

void sc_skin_stage_with_fallback(const char *root, const char *id, const sc_skin_budget *budget, sc_skin_lookup lookup,
                                 void *context, sc_skin_staging *out) {
    memset(out, 0, sizeof *out);
    snprintf(out->requested, sizeof out->requested, "%s", id);
    out->skin = attempt(root, id, budget, lookup, context, &out->failures[0]);
    if (out->skin) {
        return;
    }
    out->failure_count = 1;
    if (strcmp(id, SC_SKIN_DEFAULT_ID) == 0) {
        return;
    }
    out->skin = attempt(root, SC_SKIN_DEFAULT_ID, budget, lookup, context, &out->failures[1]);
    if (!out->skin) {
        out->failure_count = 2;
    }
}
