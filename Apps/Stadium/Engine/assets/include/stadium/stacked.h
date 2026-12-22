// The Shapes people (milestone 2e): StadiumKit's stacked figures, which the app builds in Swift, ported to C.
//
//   FigureRig.seated, .standing, .seatHeight (their stacked paths)   the posed skeleton
//   PersonDepiction.supportFeet                                      a wheelchair user's feet on the footplate
//   FigureConstruction.swiftModel (stacked)                          the parts: boxes on the skeleton, the torso in
//                                                                    three bands, a hinge cube at each elbow and knee
//                                                                    (and its rounded reading, for the tests)
//   FaceArt.mouths                                                   the six mouths, in either style (the collectible
//                                                                    wears them too)
//
// The types are FieldConstruction's (fc_figure_build, fc_figure_look, fc_face_sheet, fc_skeleton, fc_part,
// fc_face_strip), so a stacked person goes through the same rig and tessellation as a Field one (stadium/people.h).
// Figure-local coordinates: x to the person's right, y up, z backward, so the face looks along -z. The arithmetic is
// the Swift's, in float, in its order.

#ifndef STADIUM_STACKED_H
#define STADIUM_STACKED_H

#include <stdbool.h>

#include "FieldConstruction.h"

#ifdef __cplusplus
extern "C" {
#endif

/// FigureRig.seatHeight: the seat that puts the bare head centre at `head_height` above the row floor at rest.
float sc_stacked_seat_height(const fc_figure_build *b, float head_height);

/// FigureRig.seated: the seat fitted unless given (seat may be NULL), the thighs sloped between 8 and 24 degrees to
/// plant both soles where the legs reach. targets may be NULL.
void sc_stacked_seated(const fc_figure_build *b, int pose, float head_height, const float *seat, const fc_hand_targets *targets,
                       fc_skeleton *out);

/// FigureRig.standing: soles on the ground at y = 0, the knees bent by `crouch`, the trunk tipped sideways by `side`
/// radians. targets may be NULL.
void sc_stacked_standing(const fc_figure_build *b, int pose, float crouch, float side, const fc_hand_targets *targets, fc_skeleton *out);

/// PersonDepiction.supportFeet: a wheelchair user's shins hang nearly upright and the feet rest on the footplate.
void sc_stacked_support_feet(const fc_figure_build *b, fc_skeleton *s);

/// FigureConstruction.swiftModel's parts for a stacked figure, in its order, `slot` holding an fc_figure_paint; the
/// gaze moves the pupils (-1...1 each axis). Returns the count, which can exceed cap.
int sc_stacked_parts(const fc_figure_build *b, const fc_figure_look *look, const fc_face_sheet *face, const fc_skeleton *s, float gaze_x,
                     float gaze_y, fc_part *out, int cap);

/// The same construction's rounded reading: a Field person as the Swift built them before the library (Revision 2),
/// which StadiumKit keeps so its tests can hold the library's untouched parts against it
/// (RevisionThreeDeliveryTests). The engine's tests do the same, to check the port's shared code against the library.
int sc_swift_rounded_parts(const fc_figure_build *b, const fc_figure_look *look, const fc_face_sheet *face, const fc_skeleton *s, float gaze_x,
                           float gaze_y, fc_part *out, int cap);

/// A mouth in face space (FaceArt's MouthShape): x across the face from -1 to 1, y from the chin (-1) to the crown
/// (1); `fill` is FC_PAINT_INK, FC_PAINT_OPEN or FC_PAINT_TONGUE.
typedef struct sc_mouth_shape {
    int upper_count, lower_count;
    float upper[5][2], lower[5][2];
    int fill;
} sc_mouth_shape;

/// FaceArt.mouths: a signal's mouth in either style, one shape or two for tongue out. Returns the count.
int sc_face_art_mouths(int signal, bool rounded, sc_mouth_shape out[2]);

/// The stacked mouth for a signal, flat on the face: one strip, or two for tongue out. Returns the count.
int sc_stacked_mouth(const fc_figure_build *b, const fc_face_sheet *face, const fc_skeleton *s, int signal, fc_face_strip *out, int cap);

/// FigureConstruction.facePoint for a stacked (flat) face: u across, v from chin (-1) to crown (1), lifted off it.
void sc_stacked_face_point(const fc_figure_build *b, const fc_skeleton *s, float u, float v, float lift, float out[3]);

#ifdef __cplusplus
}
#endif

#endif
