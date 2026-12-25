// The fan's phone over the ride as InterludeOverlay draws it (Views/FanPhone.swift), on the canvas (milestone 5b): the
// hands behind the phone, the phone's shadow, body and screen, then the hands over it, the forefinger's nail and, while
// it presses, the ring round the tip. The screen shows a placeholder picture, fitted to it on black, and a Done at
// its top right, where the app shows the moments' feed and Wrapped under a toolbar with Done.
//
// Shapes are drawn as SwiftUI draws them, with two approximations: RoundedRectangle's corners are circular, where its
// default style is continuous, and the shadow's blur is SVG's three-box Gaussian with a standard deviation of half its
// radius.

#ifndef STADIUM_HANDSET_H
#define STADIUM_HANDSET_H

#include "stadium/canvas.h"
#include "stadium/phone.h"

#ifdef __cplusplus
extern "C" {
#endif

/// FanHandsView: the skin, the rim round it (1.6 points out) and the nail; the layer's and the ring's opacity.
#define SC_HAND_SKIN_R 0.9f
#define SC_HAND_SKIN_G 0.75f
#define SC_HAND_SKIN_B 0.6f
#define SC_HAND_RIM_R 0.42f
#define SC_HAND_RIM_G 0.3f
#define SC_HAND_RIM_B 0.22f
#define SC_HAND_RIM_GROW 1.6
#define SC_HAND_NAIL_OPACITY 0.7f
#define SC_HAND_OPACITY 0.36f
#define SC_HAND_RING_OPACITY 0.85f
#define SC_HAND_RING_WIDTH 2.0f

/// FanPhone: the body's grey, and its shadow (black at 0.5, radius 10, 6 points down).
#define SC_PHONE_BODY_WHITE 0.06f
#define SC_PHONE_SHADOW_OPACITY 0.5f
#define SC_PHONE_SHADOW_RADIUS 10.0
#define SC_PHONE_SHADOW_Y 6.0

/// The placeholder's Done: system blue, lettered in white at 15 points.
#define SC_PHONE_DONE_FONT 15.0

/// The picture on the phone's screen: RGBA bytes, straight alpha, rows top down.
typedef struct sc_phone_picture {
    const unsigned char *rgba;
    int w, h;
} sc_phone_picture;

/// FanHandsView.pieces: a limb as its two end discs and the band between them, `grow` points wider, in view points.
/// Writes the discs' and the band's outlines at `pixels` pixels a point (`counts`: three) and returns the points.
int sc_limb_pieces(const sc_limb *l, double grow, float pixels, sc_v2f *out, int cap, int counts[3]);
/// FanHandsView.nail: the forefinger's nail, an ellipse along the finger behind its tip, in pixels.
int sc_hand_nail(const sc_fan_hands *f, float pixels, sc_v2f *out, int cap);

/// FanHandsView: limbs on the canvas (`layer` a clear scratch canvas of its size, left clear), and with `finger` its
/// nail and, while it presses, the ring. Returns the block it drew in.
sc_canvas_block sc_hands_draw(sc_canvas *c, sc_canvas *layer, const sc_limb *limbs, int count, const sc_fan_hands *finger, float pixels);
/// FanPhone with the placeholder: the shadow, the body, the screen with the picture fitted to it (or black without
/// one) and the Done. Returns the block it drew in.
sc_canvas_block sc_phone_draw(sc_canvas *c, sc_canvas *layer, const sc_phone_overlay *o, const sc_phone_picture *picture, float pixels);
/// InterludeOverlay: the hands behind, the phone, the hands over it, for the overlay's phone (nothing without one).
sc_canvas_block sc_phone_overlay_draw(sc_canvas *c, sc_canvas *layer, const sc_phone_overlay *o, const sc_phone_picture *picture, float pixels);

#ifdef __cplusplus
}
#endif

#endif
