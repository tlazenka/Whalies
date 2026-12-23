// The fans' thoughts, deliveries and marks in the world (milestone 3c), as StadiumKit places them, ported from the
// Swift with no renderer:
//
//   FigureAnchoring.slot, .grip, .mark     where a delivered piece rests on its recipient, the receiving hand's grip,
//                                          and a condiment mark on its receiving surface, in figure space
//   DeliveryArt.travel, .placements        every visible piece along its lob, resting, held or falling, in the scene
//   PeopleScene.mirrorDeliveries           every piece of every delivery under way
//   PeopleScene.mirrorMarks                a marked person's marks as polygons on their body
//   PeopleScene.mirrorThought              the featured fan's thought cloud above their crown
//   RideRig.billboard                      the camera-facing plane the cloud is drawn on
//
// A placement is an sc_frame: origin the centre, x along the piece (Placement.ax), y up from it, z across. Field's
// slots and the settle into them come from the library (fc_figure_slot, fc_delivery_rest, fc_delivery_settle), as the
// Swift takes them.

#ifndef STADIUM_FANS_H
#define STADIUM_FANS_H

#include <stdbool.h>

#include "stadium/cast.h"
#include "stadium/deliveries.h"
#include "stadium/thought.h"

#ifdef __cplusplus
extern "C" {
#endif

// MARK: FigureAnchoring

/// The sixteen recipient-relative resting places (lap and chest first, then the shoulders, the head's top and sides,
/// and last across the face), each at its own angle: the library's for Field, the Swift's spots for Shapes.
sc_frame sc_figure_slot(int index, const sc_depiction *d);
/// The receiving hand's grip: the left hand, the item across the palm; a Field item rests on the palm's face turned
/// forward and up, FC_GRIP_LIFT off it.
sc_frame sc_figure_grip(const sc_depiction *d, const fc_part *parts, int count);
/// FigureAnchoring.surface: the point on a part whose outward normal best matches a direction, and that normal.
void sc_figure_surface(const fc_part *part, sc_v3f direction, sc_v3f *point, sc_v3f *normal);
/// A mark on its receiving surface, lifted just above it, z facing outward; false when the surface is absent.
bool sc_figure_mark(const sc_mark *m, const sc_depiction *d, const fc_part *parts, int count, sc_frame *out);

// MARK: DeliveryArt

/// DeliveryArt.spread and .gravity.
#define SC_DELIVERY_SPREAD 0.42f
#define SC_DELIVERY_GRAVITY 9.8f

/// The path from the mount: a lob with a lateral spread per wave and position, matching the waves' launch order.
sc_frame sc_delivery_travel(sc_v3f from, sc_v3f to, int wave, int position, float k);
/// FieldFigures.rest: the resting frame end for end as a piece arrives from the mount (fc_delivery_rest).
sc_frame sc_delivery_rest(sc_v3f from, const sc_frame *resting, int wave, int position);
/// FieldFigures.settle: over the last quarter of a flight, the path frame turned into the resting frame
/// (fc_delivery_settle).
sc_frame sc_delivery_settle(const sc_frame *flight, const sc_frame *resting, float k);

/// One visible piece: its id, the item it is (sc_item) and its placement in the scene.
typedef struct sc_piece_placement {
    sc_piece_id id;
    int item;
    sc_frame frame;
} sc_piece_placement;

/// DeliveryArt.placements: every visible piece of a delivery at this tick, the recipient's depiction and frame NULL
/// for a miss. Reduced motion drops the loose pieces' spin; the arrivals, their order and their count are unchanged.
/// Returns the count written.
int sc_delivery_placements(const sc_delivery *d, const sc_piece_view *pieces, int count, const sc_depiction *recipient,
                           const sc_frame *frame, bool reduced_motion, sc_piece_placement *out, int cap);

#define SC_PEOPLE_PIECES (SC_PRESENTER_DELIVERIES * SC_DELIVERY_PIECES)
/// One delivery as seen from the field and by the crew's cameras.
int sc_people_delivery(const sc_people *c, const sc_presenter *pr, const sc_snapshot *s, const sc_delivery *d, bool reduced_motion,
                       sc_piece_placement *out, int cap);
/// PeopleScene.mirrorDeliveries: every visible piece of every delivery the presenter has under way; returns the count.
int sc_people_deliveries(const sc_people *c, const sc_presenter *pr, const sc_snapshot *s, bool reduced_motion, sc_piece_placement *out,
                         int cap);

// MARK: Marks

#define SC_PEOPLE_MARKS 8

/// One mark on its original anchor, in figure space.
typedef struct sc_mark_polygon {
    int count;
    sc_v3f points[SC_MARK_OUTLINE];
    sc_v3f normal;
    int condiment, region;
} sc_mark_polygon;

/// PeopleScene.mirrorMarks: a figure's marks, arranged in the package's style and laid on its depiction for the key;
/// returns the count (0 for an unmarked figure).
int sc_people_mark_polygons(const sc_people *c, const sc_presenter *pr, int figure, const sc_person_key *key, sc_mark_polygon *out, int cap);

/// Fit a Field torso mark to the visible jersey for drawing, returning its fan centre. The board can omit the normal.
/// All other marks keep their original outline, normal and centre.
sc_v3f sc_drape_mark(const sc_depiction *d, int region, sc_v3f *points, int count, sc_v3f *normal, bool coarse);

// MARK: The thought cloud

/// The featured fan's thought cloud while it shows (PeopleScene.mirrorThought): the reel's key and the trail's origin
/// in the scene, just above the visible crown.
typedef struct sc_thought_shown {
    int figure;
    sc_thought_key key;
    sc_v3f anchor;
} sc_thought_shown;

bool sc_people_thought(const sc_people *c, const sc_snapshot *s, sc_thought_shown *out);
/// RideRig.billboard: the camera-facing plane through an anchor, right and up.
void sc_ride_billboard(sc_v3f anchor, sc_v3f eye, sc_v3f *right, sc_v3f *up);

#ifdef __cplusplus
}
#endif

#endif
