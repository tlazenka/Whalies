// The collectible as the app's scene draws it (milestone 2e): StadiumKit's CollectibleArt at rest, split the way
// PeopleScene splits it. The body stays on its pedestal; the head, the face on it and (for Field) the visible neck turn
// together about the collar. The illumination cue lights the pedestal's rim (Field, whose scorekeeper the library
// builds) or the head (Shapes, whose miniature is the Revision 1 one).
//
//   CollectibleArt.constructed, .constructedModel   Field r2: the library's parts (fc_prop_parts), the neck moved to
//                                                   the head, eyes and mouth on its "doll-head" part
//   CollectibleArt.model                            the Revision 1 miniature, its eyes and mouth on its head
//   CollectibleArt.pivot                            where the head turns
//   PeopleScene.collectibleBase, .mirrorCollectible what the scene draws as the body and as the head
//
// Coordinates are the collectible's frame: the pedestal's underside at the origin, y up, facing -z.

#ifndef STADIUM_COLLECTIBLE_H
#define STADIUM_COLLECTIBLE_H

#include <stdbool.h>

#include "FieldConstruction.h"

#ifdef __cplusplus
extern "C" {
#endif

/// The constructed collectible's body as the scene draws it (PeopleScene.collectibleBase): the library's body parts
/// but the neck, which turns with the head; `lit` builds the rim in the lit slot. Slots are the library's. Returns the
/// count, which can exceed cap.
int sc_collectible_body_parts(bool lit, fc_part *out, int cap);

/// The constructed collectible's head as the scene draws it, without its face: the neck, then the head's parts
/// (PeopleScene.headParts but the glow, which only close-ups draw). Slots are the library's.
int sc_collectible_head_parts(fc_part *out, int cap);

/// CollectibleArt.pivot: the top of the constructed collar, else (0, 0.15, 0).
void sc_collectible_pivot(bool constructed, float out[3]);

/// The face at rest: the two pupils (ellipsoids where the face is rounded, boxes on a stacked miniature), slot
/// FC_PAINT_INK. `rounded` is the collectible recipe's style; a constructed face is always rounded. Returns 2.
int sc_collectible_pupils(bool constructed, bool rounded, fc_part out[2]);

/// The mouth for a signal at rest (FaceArt's, a Field mouth registered on one face point): one strip, or two for
/// tongue out, painted FC_PAINT_INK, FC_PAINT_OPEN or FC_PAINT_TONGUE. Returns the count.
int sc_collectible_mouth(bool constructed, bool rounded, int signal, fc_face_strip out[2]);

/// The face's colours, which CollectibleArt fixes whatever the package: ink, open mouth and tongue, sRGB.
extern const float sc_collectible_ink[3], sc_collectible_open[3], sc_collectible_tongue[3];

#ifdef __cplusplus
}
#endif

#endif
