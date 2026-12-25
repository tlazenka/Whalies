// The Shapes skin's art (milestone 2d): what StadiumKit draws for a package that does not build its art with
// FieldConstruction, ported from the Swift.
//
//   VenueEntities.rebuild (its Revision 1 path)   the venue: ground and tiles, diamond, mound, bases, foul lines, the
//                                                  route, the boundary, seating platforms, the back wall, garden trees,
//                                                  the board's housing and posts, and the sign
//   StadiumEntities.bullpenCart and build         the cart's body, a wheel, the turret and the barrel
//   StadiumEntities (ball, phone), ItemArt,       the props
//     CollectibleArt, FieldCast.equipment
//
// Each builder reads the colours the app reads, from the same recipes and with the same fallbacks, and nothing else:
// a recipe colour the app ignores is ignored here too. RealityKit's primitives come from stadium/art.h.

#ifndef STADIUM_SHAPES_H
#define STADIUM_SHAPES_H

#include <stdbool.h>

#include "stadium/art.h"
#include "stadium/bake.h"
#include "stadium/game.h"

#ifdef __cplusplus
extern "C" {
#endif

/// The recipes a build read, by role, for the provenance in a file's extras.
typedef struct sc_roles {
    int count;
    const char *role[24];
} sc_roles;

void sc_roles_use(sc_roles *r, const char *role);

/// SkinRecipe.color(key, fallback) for the recipe a role binds to: the package's paint when the recipe has a valid one,
/// else the fallback. Returns whether the package's was used; notes the role as read.
bool sc_recipe_colour(const sc_package *pkg, const char *role, const char *key, const double fallback[3], double out[3], sc_roles *roles);
/// SkinRecipe.string(key, fallback) for a role's recipe parameters.
const char *sc_recipe_string(const sc_package *pkg, const char *role, const char *key, const char *fallback, sc_roles *roles);
/// The role's recipe style ("rounded" or "stacked"), "rounded" without one, as SkinRecipe.style.
bool sc_recipe_rounded(const sc_package *pkg, const char *role, sc_roles *roles);

/// The venue in scene coordinates.
void sc_shapes_venue(const sc_package *pkg, const sc_stadium_parameters *p, const sc_kart_parameters *kart, sc_art *out, sc_roles *roles);
/// The board's housing and posts in the board frame: x along the active width, y up, z toward the viewer, origin at
/// the centre of the active plane, 0.55 m in front of the board's centre (the frame of Field's board).
void sc_shapes_board(const sc_package *pkg, const sc_stadium_parameters *p, sc_art *out, sc_roles *roles);

/// The cart's parts, each in its own frame (Field's cart frames).
typedef enum sc_shapes_cart_part { SC_SHAPES_CART_BODY, SC_SHAPES_CART_WHEEL, SC_SHAPES_CART_TURRET, SC_SHAPES_CART_BARREL } sc_shapes_cart_part;
void sc_shapes_cart(const sc_package *pkg, const sc_stadium_parameters *p, int part, sc_art *out, sc_roles *roles);

/// A prop (fc_prop numbering) in its own frame; SC_SHAPES_COLLECTIBLE_HEAD_LIT is the collectible's head with its
/// illumination cue (the head in the lit colour).
#define SC_SHAPES_COLLECTIBLE_HEAD_LIT FC_PROP_COUNT
void sc_shapes_prop(const sc_package *pkg, int prop, sc_art *out, sc_roles *roles);

/// Whether the fielders who wear a glove are rounded figures (FieldCast.equipment shapes the glove as its wearer).
bool sc_shapes_fielders_rounded(const sc_package *pkg);

/// UIKit's light-appearance colours the Revision 1 cart uses, sRGB.
extern const double sc_uikit_dark_gray[3], sc_uikit_light_gray[3], sc_uikit_white[3], sc_uikit_system_teal[3], sc_uikit_system_yellow[3];

#ifdef __cplusplus
}
#endif

#endif
