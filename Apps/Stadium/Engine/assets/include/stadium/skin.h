// The skin contract (milestone 4a), ported from StadiumKit's Skin folder and the figure recipes it reads:
//
//   SkinRole, SkinService, FigurePoseKind,   the roles a package binds, the app's services, the poses and anchors
//   FigureAnchorKind, FaceSignal             people publish, and the six mouth signals
//   SkinStyle, SkinGenerator, SkinRecipe     recipes: a built-in generator, a style and data parameters
//   FigureBuild, FigureLook, FigureRecipe,   a person's construction, appearance, poses and anchors, and the
//   FaceSheet                                expression sheet, read from their recipes
//   JSONValue, SkinPath, SkinDirectory,      a package's files: strict JSON, confined relative paths, a directory or an
//   SkinMemory                               in-memory package
//   SkinIssue, SkinBudget, ResolvedSkin,     the validator, which resolves a package as a unit or rejects it with every
//   SkinValidator, SkinRejection             issue it finds
//   SkinPins, SkinLibrary, SkinStaging       the bundled packages' pins, staging and the fallback to Field
//
// SHA-256 is the writer's (stadium/glb.h), which SkinTests' vectors check. SkinCache, SkinStager and SkinPreference
// are the app's: a process cache, background staging on the main actor and a stored choice (DD-ENG-49).

#ifndef STADIUM_SKIN_H
#define STADIUM_SKIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "FieldConstruction.h"
#include "stadium/json.h"
#include "stadium/presentation.h"

#ifdef __cplusplus
extern "C" {
#endif

// MARK: Roles and services (SkinRole.swift)

/// SkinRole, in its declaration order (allCases), which the validator walks.
typedef enum sc_skin_role {
    SC_SKIN_ROLE_VENUE_SHELL,
    SC_SKIN_ROLE_VENUE_TIER,
    SC_SKIN_ROLE_VENUE_SEAT,
    SC_SKIN_ROLE_VENUE_AISLE,
    SC_SKIN_ROLE_VENUE_ACCESSIBLE_BAY,
    SC_SKIN_ROLE_VENUE_GARDEN,
    SC_SKIN_ROLE_VENUE_BOARD,
    SC_SKIN_ROLE_VENUE_IDENTITY,
    SC_SKIN_ROLE_SURFACE_TURF,
    SC_SKIN_ROLE_SURFACE_DIRT,
    SC_SKIN_ROLE_SURFACE_LINE,
    SC_SKIN_ROLE_SURFACE_BASE,
    SC_SKIN_ROLE_SURFACE_BOUNDARY,
    SC_SKIN_ROLE_RIDE_VEHICLE,
    SC_SKIN_ROLE_RIDE_WHEEL,
    SC_SKIN_ROLE_RIDE_OUTLET,
    SC_SKIN_ROLE_RIDE_DELIVERY_MOUNT,
    SC_SKIN_ROLE_RIDE_BUBBLE,
    SC_SKIN_ROLE_PERFORMER_MASCOT,
    SC_SKIN_ROLE_PERFORMER_DRIVER,
    SC_SKIN_ROLE_SPECTATOR_CHILD,
    SC_SKIN_ROLE_SPECTATOR_TEEN,
    SC_SKIN_ROLE_SPECTATOR_ADULT,
    SC_SKIN_ROLE_SPECTATOR_OLDER_ADULT,
    SC_SKIN_ROLE_SUPPORT_SEAT,
    SC_SKIN_ROLE_SUPPORT_WHEELCHAIR,
    SC_SKIN_ROLE_FIELD_PITCHER,
    SC_SKIN_ROLE_FIELD_CATCHER,
    SC_SKIN_ROLE_FIELD_BATTER,
    SC_SKIN_ROLE_FIELD_INFIELDER,
    SC_SKIN_ROLE_FIELD_OUTFIELDER,
    SC_SKIN_ROLE_FIELD_RUNNER,
    SC_SKIN_ROLE_FIELD_OFFICIAL,
    SC_SKIN_ROLE_TEAM_HOME,
    SC_SKIN_ROLE_TEAM_VISITOR,
    SC_SKIN_ROLE_PROP_HOT_DOG,
    SC_SKIN_ROLE_PROP_BUN,
    SC_SKIN_ROLE_PROP_MUSTARD,
    SC_SKIN_ROLE_PROP_BALL,
    SC_SKIN_ROLE_PROP_PHONE,
    SC_SKIN_ROLE_PROP_COLLECTIBLE,
    SC_SKIN_ROLE_PROP_GLOVE,
    SC_SKIN_ROLE_PROP_BAT,
    SC_SKIN_ROLE_SIGNAL_THOUGHT,
    SC_SKIN_ROLE_SIGNAL_HOT_DOG,
    SC_SKIN_ROLE_SIGNAL_BASEBALL,
    SC_SKIN_ROLE_SIGNAL_MUSIC,
    SC_SKIN_ROLE_SIGNAL_STAR,
    SC_SKIN_ROLE_SIGNAL_CORRECT,
    SC_SKIN_ROLE_SIGNAL_INCORRECT,
    SC_SKIN_ROLE_SIGNAL_BEAT,
    SC_SKIN_ROLE_SIGNAL_LOCK,
    SC_SKIN_ROLE_SIGNAL_CALL,
    SC_SKIN_ROLE_EFFECT_RESIDUE,
    SC_SKIN_ROLE_EFFECT_WEAR,
    SC_SKIN_ROLE_EFFECT_SPRAY,
    SC_SKIN_ROLE_EFFECT_LENS,
    SC_SKIN_ROLE_DISPLAY_FIELD,
    SC_SKIN_ROLE_DISPLAY_PORTRAIT,
    SC_SKIN_ROLE_DISPLAY_NATIVE_GAME,
    SC_SKIN_ROLE_DISPLAY_PHONE,
    SC_SKIN_ROLE_DISPLAY_OVERLAY,
    SC_SKIN_ROLE_AUDIO_BEAT,
    SC_SKIN_ROLE_AUDIO_CROWD,
    SC_SKIN_ROLE_AUDIO_REQUEST,
    SC_SKIN_ROLE_AUDIO_CONTACT,
    SC_SKIN_ROLE_AUDIO_DECISION,
    SC_SKIN_ROLE_AUDIO_ACTIVITY,
    SC_SKIN_ROLES
} sc_skin_role;

/// The roles' raw values, the manifest keys ("venue.shell", ..., "audio.activity").
extern const char *const sc_skin_role_names[SC_SKIN_ROLES];
/// The role a manifest key names, or -1.
int sc_skin_role_named(const char *name);
/// SkinRole.prefix: the raw value up to its dot ("venue", "spectator", ...).
const char *sc_skin_role_prefix(sc_skin_role role);
/// SkinRole.isActor: people bind to a nonempty list of variants; every other role binds one resource or service.
bool sc_skin_role_is_actor(sc_skin_role role);
/// SkinRole.spectators and SkinRole.fieldRoles.
extern const sc_skin_role sc_skin_spectator_roles[4], sc_skin_field_roles[7];

/// SkinService: app-owned services a package may bind instead of a resource.
typedef enum sc_skin_service {
    SC_SKIN_SERVICE_ACCEPTED_WHALEY,
    SC_SKIN_SERVICE_ACCEPTED_FLAME,
    SC_SKIN_SERVICE_NATIVE_GAME,
    SC_SKIN_SERVICE_PHONE_EXPLORER,
    SC_SKIN_SERVICE_WATER_LENS,
    SC_SKIN_SERVICES
} sc_skin_service;

/// Their raw values: "baseline.whaley", "baseline.flame", "whaley.embedded", "phone.explorer", "baseline.waterLens".
extern const char *const sc_skin_service_names[SC_SKIN_SERVICES];
/// The service named, or -1.
int sc_skin_service_named(const char *name);
/// SkinService.roles: whether the service may fill the role (each fills exactly one).
bool sc_skin_service_fills(sc_skin_service service, sc_skin_role role);

/// FigurePoseKind is fc_pose; these are its raw values in that order ("seated", ..., "react").
extern const char *const sc_skin_pose_names[8];
/// FigurePoseKind.spectator and .field.
extern const fc_pose sc_skin_spectator_poses[5], sc_skin_field_poses[3];

/// FigureAnchorKind, in its declaration order.
typedef enum sc_skin_anchor {
    SC_SKIN_ANCHOR_SEAT,
    SC_SKIN_ANCHOR_HEAD,
    SC_SKIN_ANCHOR_CROWN,
    SC_SKIN_ANCHOR_GAZE,
    SC_SKIN_ANCHOR_FACE,
    SC_SKIN_ANCHOR_TORSO,
    SC_SKIN_ANCHOR_LEFT_GRIP,
    SC_SKIN_ANCHOR_RIGHT_GRIP,
    SC_SKIN_ANCHOR_THOUGHT,
    SC_SKIN_ANCHOR_LEFT_FOOT,
    SC_SKIN_ANCHOR_RIGHT_FOOT,
    SC_SKIN_ANCHORS
} sc_skin_anchor;

extern const char *const sc_skin_anchor_names[SC_SKIN_ANCHORS];
/// FigureAnchorKind.spectator (every anchor) and .field (all but the seat and the thought).
extern const sc_skin_anchor sc_skin_spectator_anchors[11], sc_skin_field_anchors[9];

/// FaceSignal is fc_signal; these are its raw values in that order ("pensive", ..., "exasperated").
extern const char *const sc_skin_signal_names[6];

// MARK: Recipes (SkinRecipe.swift)

/// SkinStyle is sc_skin_style (stadium/presentation.h); these are its raw values ("rounded", "stacked").
extern const char *const sc_skin_style_names[SC_SKIN_STYLES];

typedef enum sc_skin_generator {
    SC_SKIN_GENERATOR_FIGURE,
    SC_SKIN_GENERATOR_FACES,
    SC_SKIN_GENERATOR_PORTRAIT,
    SC_SKIN_GENERATOR_PROP,
    SC_SKIN_GENERATOR_SUPPORT,
    SC_SKIN_GENERATOR_VENUE,
    SC_SKIN_GENERATOR_SURFACE,
    SC_SKIN_GENERATOR_RIDE,
    SC_SKIN_GENERATOR_TEAM,
    SC_SKIN_GENERATOR_SIGNAL,
    SC_SKIN_GENERATOR_EFFECT,
    SC_SKIN_GENERATOR_DISPLAY,
    SC_SKIN_GENERATOR_AUDIO,
    SC_SKIN_GENERATOR_PALETTE,
    SC_SKIN_GENERATORS
} sc_skin_generator;

extern const char *const sc_skin_generator_names[SC_SKIN_GENERATORS];
/// SkinGenerator.fills: whether a resource of the generator may fill the role directly.
bool sc_skin_generator_fills(sc_skin_generator generator, sc_skin_role role);
/// SkinGenerator.required and .allowed: the parameter keys, NULL-terminated.
const char *const *sc_skin_generator_required(sc_skin_generator generator);
const char *const *sc_skin_generator_allowed(sc_skin_generator generator);

/// SkinRecipe: a generator, a style and its parameters, an object owned by the package that parsed it.
typedef struct sc_skin_recipe {
    sc_skin_generator generator;
    sc_skin_style style;
    const sc_json *parameters;
} sc_skin_recipe;

/// SkinRecipe.value, .number, .string, .object and .color, with their fallbacks. object() is NULL for none.
const sc_json *sc_skin_recipe_value(const sc_skin_recipe *r, const char *key);
float sc_skin_recipe_number(const sc_skin_recipe *r, const char *key, float fallback);
const char *sc_skin_recipe_string(const sc_skin_recipe *r, const char *key, const char *fallback);
const sc_json *sc_skin_recipe_object(const sc_skin_recipe *r, const char *key);
sc_paint sc_skin_recipe_color(const sc_skin_recipe *r, const char *key, sc_paint fallback);
/// SkinRecipe.paint: three numbers in 0...1, else false.
bool sc_skin_paint(const sc_json *value, sc_paint *out);
/// SkinRecipe ==: the same generator, style and parameters (objects compared key by key).
bool sc_skin_recipe_equal(const sc_skin_recipe *a, const sc_skin_recipe *b);
/// JSONValue ==, for parameters: objects compare key by key whatever their order, arrays in order.
bool sc_skin_json_equal(const sc_json *a, const sc_json *b);

// MARK: People (FigureBuild.swift)

/// FigureBuild.keys and .ranges: the fifteen proportions, in fc_figure_build's order, and each one's closed range.
extern const char *const sc_skin_build_keys[15];
extern const double sc_skin_build_ranges[15][2];
/// FigureBuild(json): every key present, in its range, and no other; false otherwise.
bool sc_skin_build_read(const sc_json *object, fc_figure_build *out);

/// FigureLook: six colour regions (FigureLook.colourKeys' order: skin, shirt, lower, shoes, hair, accent) and the
/// library's enums for hair, sleeves, legwear, accessory and pattern.
typedef struct sc_skin_look {
    sc_paint colours[6];
    fc_figure_look look;
} sc_skin_look;

extern const char *const sc_skin_look_colour_keys[6];
/// FigureLook(json): false for a missing or invalid colour, an unknown enum value or an unknown key.
bool sc_skin_look_read(const sc_json *object, sc_skin_look *out);

/// A recipe's own name for a pose or anchor and the kind it selects.
typedef struct sc_skin_named {
    char *name;
    int kind;
} sc_skin_named;

/// FigureRecipe: construction, appearance, and the poses and anchors it publishes under its own names.
typedef struct sc_skin_figure {
    sc_skin_style style;
    fc_figure_build build;
    sc_skin_look look;
    int pose_count, anchor_count;
    sc_skin_named *poses, *anchors;
} sc_skin_figure;

/// FigureRecipe(recipe): false unless a figure recipe with a valid build and look, and poses and anchors that each
/// name a kind. Free with sc_skin_figure_free.
bool sc_skin_figure_read(const sc_skin_recipe *recipe, sc_skin_figure *out);
void sc_skin_figure_free(sc_skin_figure *f);
/// The kind a recipe's pose or anchor name selects, or -1.
int sc_skin_figure_pose(const sc_skin_figure *f, const char *name);
int sc_skin_figure_anchor(const sc_skin_figure *f, const char *name);

/// FaceSheet: the signals (a bit per fc_signal), the pupil and face numbers, and the ink, open and tongue paints.
typedef struct sc_skin_face {
    sc_skin_style style;
    unsigned signals;
    fc_face_sheet sheet;
    sc_paint ink, open, tongue;
} sc_skin_face;

/// FaceSheet(recipe): false unless a faces recipe whose signals are all known, whose colours are valid where present,
/// and whose numbers are in bounds.
bool sc_skin_face_read(const sc_skin_recipe *recipe, sc_skin_face *out);

// MARK: Packages (SkinPackage.swift)

/// JSONValue.parse: valid UTF-8 and strict JSON (RFC 8259: no comments, trailing commas, leading zeros, bare control
/// characters, lone surrogates, non-finite numbers or byte order mark), and no key twice in an object (DD-ENG-48).
/// NULL, with a message, for anything else.
sc_json *sc_skin_json_parse(const unsigned char *bytes, size_t size, char *error, size_t error_size);
/// JSONValue.int: a finite whole number below 1e15 in magnitude.
bool sc_skin_json_int(const sc_json *value, int64_t *out);

/// SkinPath.isConfined: a plain relative path inside the package (no scheme, absolute path, parent or empty step).
bool sc_skin_path_confined(const char *path);

/// SkinFileSource: a package's files read by relative path, confined to the package. A directory (SkinDirectory)
/// refuses a path that resolves outside its root, symbolic links included; a memory package (SkinMemory) holds copies.
typedef struct sc_skin_source {
    char label[64];
    char *root;
    int count, capacity;
    char **paths;
    unsigned char **files;
    size_t *sizes;
} sc_skin_source;

/// A directory package; its label is the root's last component.
void sc_skin_directory(sc_skin_source *s, const char *root);
/// An empty memory package, and a file put into it (replacing one at the same path).
void sc_skin_memory(sc_skin_source *s, const char *label);
void sc_skin_memory_put(sc_skin_source *s, const char *path, const unsigned char *bytes, size_t size);
/// The bytes at a path (malloc'd, freed by the caller) and their size, or NULL.
unsigned char *sc_skin_source_read(const sc_skin_source *s, const char *path, size_t *size);
/// A copy of a source: a memory package holding every file the other one holds, or the same directory.
void sc_skin_source_copy(sc_skin_source *out, const sc_skin_source *from);
void sc_skin_source_free(sc_skin_source *s);

// MARK: Validation (SkinValidator.swift)

/// SkinIssue.Reason.
typedef enum sc_skin_reason {
    SC_SKIN_UNREADABLE,
    SC_SKIN_UNKNOWN_SCHEMA,
    SC_SKIN_BAD_IDENTITY,
    SC_SKIN_UNKNOWN_ROLE,
    SC_SKIN_MISSING_ROLE,
    SC_SKIN_EMPTY_BINDING,
    SC_SKIN_DUPLICATE_ID,
    SC_SKIN_UNRESOLVED_REFERENCE,
    SC_SKIN_CYCLIC_REFERENCE,
    SC_SKIN_BAD_DIGEST,
    SC_SKIN_UNSUPPORTED_RESOURCE,
    SC_SKIN_PATH_OUTSIDE_BUNDLE,
    SC_SKIN_MISSING_POSE,
    SC_SKIN_MISSING_ANCHOR,
    SC_SKIN_MISSING_EXPRESSION,
    SC_SKIN_OUT_OF_BOUNDS,
    SC_SKIN_OVER_BUDGET,
    SC_SKIN_WRONG_GENERATOR,
    SC_SKIN_REASONS
} sc_skin_reason;

/// The Swift cases' names ("unreadable", ..., "wrongGenerator").
extern const char *const sc_skin_reason_names[SC_SKIN_REASONS];

/// SkinIssue: the package and revision being read, the role and resource it concerns (-1 and NULL for none), the
/// reason and its value: text for most reasons, number for unknownSchema, expected and actual for badDigest, the
/// cycle's members for cyclicReference, nothing for missingRole and emptyBinding.
typedef struct sc_skin_issue {
    char *package;
    int64_t revision;
    int role;
    char *resource;
    sc_skin_reason reason;
    char *text;
    int64_t number;
    char *expected, *actual;
    int cycle_count;
    char **cycle;
} sc_skin_issue;

/// SkinIssue.description: "<package> r<revision>[ <role>][ [<resource>]]: <reason>", the reason as Swift writes an
/// enum case with its values, unreadable("manifest.json") or badDigest(expected: "…", actual: "…"). Returns the
/// length it needed, as snprintf does.
int sc_skin_issue_describe(const sc_skin_issue *issue, char *out, size_t size);

/// SkinRejection: the package and revision as far as the validator read them, and every issue.
typedef struct sc_skin_rejection {
    char *package;
    int64_t revision;
    int count, capacity;
    sc_skin_issue *issues;
} sc_skin_rejection;

/// SkinRejection.description: "<package> r<revision> rejected: " and the issues joined with "; ". malloc'd.
char *sc_skin_rejection_describe(const sc_skin_rejection *r);
/// Adds an issue of no role, as SkinLibrary's own issues are, for the package and revision given (the rejection's
/// own when it has none yet); resource, message, expected and actual are copied and may be NULL.
void sc_skin_rejection_add(sc_skin_rejection *r, const char *package, int64_t revision, sc_skin_reason reason, const char *resource,
                           const char *message, const char *expected, const char *actual);
/// Whether any issue has the reason.
bool sc_skin_rejection_has(const sc_skin_rejection *r, sc_skin_reason reason);
void sc_skin_rejection_free(sc_skin_rejection *r);

/// SkinBudget: resource budgets per device tier, enforced before activation.
typedef struct sc_skin_budget {
    const char *tier;
    int64_t max_package_bytes, max_resource_bytes, max_texture_bytes, max_instances;
} sc_skin_budget;

extern const sc_skin_budget sc_skin_budget_phone, sc_skin_budget_tablet, sc_skin_budget_desktop;

/// PersonVariant: a variant resolved against its recipes, with the recipe's name for each pose and anchor the role
/// needs (NULL for kinds the role does not use).
typedef struct sc_skin_person {
    char *id;
    sc_skin_role role;
    sc_skin_figure figure;
    sc_skin_face face;
    sc_skin_recipe portrait;
    const char *poses[8];
    const char *anchors[SC_SKIN_ANCHORS];
} sc_skin_person;

/// PersonVariant ==.
bool sc_skin_person_equal(const sc_skin_person *a, const sc_skin_person *b);

/// A resource's provenance record.
typedef struct sc_skin_provenance {
    char *id, *record;
} sc_skin_provenance;

/// ResolvedSkin: a validated package. Every role is bound: its people, its recipe or its service. It owns the
/// documents its recipes point into.
typedef struct sc_skin {
    char *id, *name;
    int64_t revision;
    /// SHA-256 over the manifest's bytes, a zero byte and the catalog's: the catalog carries every resource's digest.
    char digest[65];
    int people_count[SC_SKIN_ROLES];
    sc_skin_person *people[SC_SKIN_ROLES];
    /// The recipe bound to each role; has_recipe says which are.
    bool has_recipe[SC_SKIN_ROLES];
    sc_skin_recipe recipes[SC_SKIN_ROLES];
    /// The service bound to each role, or -1.
    int services[SC_SKIN_ROLES];
    /// Every catalog resource's provenance, sorted by resource.
    int provenance_count;
    sc_skin_provenance *provenance;
    /// Bytes read from the package, and SkinValidator.estimateInstances.
    int64_t bytes, estimated_instances;
    int document_count;
    sc_json **documents;
} sc_skin;

/// ResolvedSkin.recipe: the role's recipe, or NULL.
const sc_skin_recipe *sc_skin_recipe_for(const sc_skin *skin, sc_skin_role role);
/// A resource's provenance record, or NULL.
const char *sc_skin_provenance_of(const sc_skin *skin, const char *resource);
/// ResolvedSkin.variant: among the role's variants in their stable order, the one Variation.pick gives the seed and
/// instance on channel "variant." + namespace; NULL for a role with none.
const sc_skin_person *sc_skin_variant(const sc_skin *skin, sc_skin_role role, int64_t seed, int64_t instance, const char *ns);
void sc_skin_free(sc_skin *skin);

/// SkinValidator.manifestFile.
#define SC_SKIN_MANIFEST "manifest.json"

/// SkinValidator.validate: the package resolved as a unit, or NULL with every issue in rejection (which the caller
/// frees). The issues come in the Swift's order, and where the Swift walks a dictionary, in its keys' order.
sc_skin *sc_skin_validate(const sc_skin_source *source, const sc_skin_budget *budget, sc_skin_rejection *rejection);

// MARK: The bundled packages (SkinPins.swift, SkinLibrary.swift)

/// SkinLibrary.defaultID.
#define SC_SKIN_DEFAULT_ID "field"
#define SC_SKIN_BUNDLED 2

/// SkinLibrary.pinned: a bundled id and revision may only ever carry these contents (SkinPins: SHA-256 over
/// manifest.json, a zero byte and the catalog file). In SkinLibrary.ids' order, sorted.
typedef struct sc_skin_pin {
    const char *id;
    int revision;
    const char *digest;
} sc_skin_pin;

extern const sc_skin_pin sc_skin_pins[SC_SKIN_BUNDLED];
/// The pin for an id, or NULL.
const sc_skin_pin *sc_skin_pin_for(const char *id);
/// SkinLibrary.displayName.
const char *sc_skin_display_name(const char *id);
/// SkinLibrary.source: the bundled package id in the Skins folder root, false for an id that is not pinned.
bool sc_skin_bundled(const char *root, const char *id, sc_skin_source *out);

/// SkinLibrary.stage: validates a package and checks its identity against the pin; NULL with the rejection otherwise.
/// With no source the bundled package is read from root.
sc_skin *sc_skin_stage(const char *root, const char *id, const sc_skin_budget *budget, const sc_skin_source *source,
                       sc_skin_rejection *rejection);

/// Where stage_with_fallback finds a package: the source for an id, or NULL for none.
typedef const sc_skin_source *(*sc_skin_lookup)(void *context, const char *id);

/// SkinStaging: the staged package (NULL if none could be), the id asked for and every rejected candidate.
typedef struct sc_skin_staging {
    sc_skin *skin;
    char requested[65];
    int failure_count;
    sc_skin_rejection failures[2];
} sc_skin_staging;

/// SkinStaging.fellBack: a package was staged, but not the one asked for.
bool sc_skin_staging_fell_back(const sc_skin_staging *s);
void sc_skin_staging_free(sc_skin_staging *s);

/// SkinLibrary.stageWithFallback: the chosen package, else Field, else nothing, never a partial mix. With no lookup
/// the bundled packages are read from root.
void sc_skin_stage_with_fallback(const char *root, const char *id, const sc_skin_budget *budget, sc_skin_lookup lookup,
                                 void *context, sc_skin_staging *out);

#ifdef __cplusplus
}
#endif

#endif
