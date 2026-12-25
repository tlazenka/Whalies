// Baking a skin package's static art to .glb using the Stadium profiles.
//
// The package stays what it is, recipes and nothing else. The baker reads its manifest, catalog and recipes, gathers
// the inputs StadiumKit's FieldGeometry hands FieldConstruction (the accepted game parameters, the presentation
// constants and the package's study values and colours) and writes one .glb per asset, welded, with an
// assets.json that pins each file by SHA-256 and names the package digest it came from.

#ifndef STADIUM_BAKE_H
#define STADIUM_BAKE_H

#include <stdbool.h>
#include <stddef.h>

#include "stadium/glb.h"

#ifdef __cplusplus
extern "C" {
#endif

/// The baked files declare profiles for static art and rigged people. A change to how assets
/// of a kind are written gives that kind a new profile name.
#define SC_GLB_PROFILE "stadium-glb-1"
#define SC_GLB_PROFILE_PEOPLE "stadium-glb-2"
/// The supports a person brings: the wheelchair's parts, in the people's paints, near and distant, with no skin.
#define SC_GLB_PROFILE_SUPPORT "stadium-glb-3"
/// Static art built as StadiumKit builds it without FieldConstruction (Shapes): RealityKit's primitives and SimpleMaterials.
#define SC_GLB_PROFILE_PRIMITIVES "stadium-glb-4"
/// Shapes' rigged people: the stacked figures on the shared skeleton and four hinges, one body and six mouths.
#define SC_GLB_PROFILE_STACKED "stadium-glb-5"
/// The cart's occupants, the same in every package: the flame driver and Whaley, his moving parts on their own nodes.
#define SC_GLB_PROFILE_MASCOTS "stadium-glb-6"

typedef struct sc_package sc_package;

/// Reads manifest.json, its catalog and every catalogued recipe; checks each recipe against the catalog's SHA-256.
sc_package *sc_package_load(const char *dir, char *error, size_t size);
void sc_package_free(sc_package *p);
const char *sc_package_id(const sc_package *p);
int sc_package_revision(const sc_package *p);
/// SHA-256 over manifest.json, a zero byte and the catalog file, as SkinPins pins it.
const char *sc_package_digest(const sc_package *p);
/// The recipe a role binds to, or NULL for a service, a list of people or an unbound role; id receives its name.
const sc_json *sc_package_recipe(const sc_package *p, const char *role, const char **id);
/// A recipe by its catalog id, or NULL; sha256 receives the digest the catalog pins for it.
const sc_json *sc_package_recipe_named(const sc_package *p, const char *id, const char **sha256);
/// The parsed manifest.json.
const sc_json *sc_package_manifest(const sc_package *p);
/// Raylib's short home club name for the board badge. NULL if absent.
const char *sc_package_home_badge(const sc_package *p);

/// One baked file.
typedef struct sc_baked {
    char name[64], file[72], frame[24];
    unsigned char *data;
    size_t size;
    char sha256[65];
    unsigned vertices, triangles;
} sc_baked;

typedef struct sc_bake {
    int count;
    sc_baked assets[64];
    /// assets.json, pretty-printed; the caller frees it with the rest through sc_bake_free.
    char *manifest;
} sc_bake;

/// Bakes the Field package's art in memory: the static art (venue, board, the cart's body, fine paint, wheel and mount
/// parts, the props, the seating's five parts and the wear's look), the wheelchair's three parts and every person,
/// rigged. Fails for a package whose venue, ride and props are not constructed.
bool sc_bake_field(const sc_package *p, sc_bake *out, char *error, size_t size);

/// Bakes a package StadiumKit draws without FieldConstruction (Shapes): the venue, the board, the cart's body, wheel,
/// turret and barrel, the nine props and the wear's look as stadium-glb-4, and the chair's and wheelchair's parts as
/// stadium-glb-3. Fails for a package that constructs its venue, ride or props.
bool sc_bake_shapes(const sc_package *p, sc_bake *out, char *error, size_t size);

/// sc_bake_field or sc_bake_shapes, as the package's venue is built.
bool sc_bake_package(const sc_package *p, sc_bake *out, char *error, size_t size);

/// Bakes the cart's occupants, which no package restyles, into their own folder (Whale-Clooney/Assets/mascots): the
/// flame driver and Whaley as StadiumKit builds them (stadium/mascots.h), as stadium-glb-6.
bool sc_bake_mascots(sc_bake *out, char *error, size_t size);
void sc_bake_free(sc_bake *b);

struct sc_art;
struct sc_roles;
/// Rebuilds one Revision 1 asset's art by name (venue, board, cart-body, ..., wear), as sc_bake_shapes builds it, and
/// the roles it read (roles may be NULL); false for another name.
bool sc_bake_shapes_art(const sc_package *p, const char *name, struct sc_art *art, struct sc_roles *roles);

struct fc_mesh;
/// Rebuilds one baked static asset's mesh by name (venue, board, cart-body, ..., prop-phone, seat-chair, ..., wear) with
/// the same inputs the bake uses, so tests can compare a file's triangles with the library's; false for another name.
bool sc_bake_field_mesh(const sc_package *p, const char *name, struct fc_mesh *mesh);

struct fc_params;
/// FieldGeometry.venueParameters for the shipped game parameters: what the bake builds the venue, the board and the
/// seating's parameters from. The caller destroys it with fc_params_destroy.
struct fc_params *sc_bake_venue_parameters(const sc_package *p);

struct sc_stadium_parameters;
/// Where the board's frame sits in the scene (the root node of board.glb): the centre of the active plane, 0.55 m in
/// front of the board's centre, turned to face the field.
sc_glb_trs sc_bake_board_placement(const struct sc_stadium_parameters *p);

/// Writes every file and assets.json into dir, which must exist.
bool sc_bake_write(const sc_bake *b, const char *dir, char *error, size_t size);

/// Compares a bake with the files in dir. Identical bytes pass as "same". A .glb whose bytes differ passes as "close"
/// when its materials, nodes and extras agree, floats within tolerance, and every triangle's corners lie within
/// tolerance of the committed ones (another platform's maths library rounds a little differently, and welding then
/// joins more or fewer corners); the manifest passes as close when only close files' sizes, digests and vertex counts
/// differ. Anything else is "different"; a file the bake makes but dir lacks is "missing", and a .glb in dir the bake
/// does not make is "extra". Writes one line per file to report. A check passes with no different, missing or extra.
typedef struct sc_bake_check {
    int same, close, different, missing, extra;
    char report[4096];
} sc_bake_check;

void sc_bake_compare(const sc_bake *b, const char *dir, float tolerance, sc_bake_check *out);

#ifdef __cplusplus
}
#endif

#endif
