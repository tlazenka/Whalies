// A fan's thought cloud (milestone 3c): ThoughtArtwork's glyphs and ThoughtCloud's layout, ported from
// Model/ThoughtArtwork.swift and Figures/ThoughtCloud.swift. The cloud is polygons in metres on a camera-facing plane
// whose origin is the person's thought anchor, x right and y up: the puffs and their trail, each outlined by a rim
// beneath it, and the reel's symbols clipped to the cloud's interior. The world draws them unlit, turned to the
// camera; the board projects the same shapes (3d).

#ifndef STADIUM_THOUGHT_H
#define STADIUM_THOUGHT_H

#include <stdbool.h>

#include "stadium/presentation.h"
#include "stadium/stadium.h"

#ifdef __cplusplus
extern "C" {
#endif

/// ThoughtArtwork.Layer.
typedef enum sc_thought_layer { SC_THOUGHT_BUBBLE, SC_THOUGHT_SYMBOL } sc_thought_layer;

#define SC_THOUGHT_POINTS 64
#define SC_THOUGHT_SHAPES 96

/// A board-only symbol. The gameplay reel draws only from sc_thought_symbol.
#define SC_THOUGHT_QUESTION '?'

/// ThoughtArtwork.Shape: one flat polygon.
typedef struct sc_thought_shape {
    int layer;
    int count;
    sc_v2f points[SC_THOUGHT_POINTS];
    sc_paint paint;
} sc_thought_shape;

/// ThoughtArtwork.Key: the reel quantized to twelve positions per symbol.
typedef struct sc_thought_key {
    int symbol, next, step;
} sc_thought_key;

sc_thought_key sc_thought_key_of(const sc_thought_frame *f);
sc_thought_key sc_thought_key_make(int symbol, int next, int step);
static inline bool sc_thought_key_equal(sc_thought_key a, sc_thought_key b) { return a.symbol == b.symbol && a.next == b.next && a.step == b.step; }

/// ThoughtPalette: the cloud's fill and its rim.
typedef struct sc_thought_palette {
    sc_paint fill, ink;
} sc_thought_palette;

/// ThoughtArtwork.ink and .paper, the defaults.
extern const sc_paint sc_thought_ink, sc_thought_paper;

/// ThoughtCloud's measurements.
#define SC_THOUGHT_RADII_X 0.5f
#define SC_THOUGHT_RADII_Y 0.3f
#define SC_THOUGHT_LIFT 0.42f
#define SC_THOUGHT_SYMBOL_SCALE 0.27f
#define SC_THOUGHT_REEL_TRAVEL 0.56f

/// ThoughtCloud.Layout: the cloud's centre and radii from the trail's origin, and the trail's two elements (x, y and
/// a radius in z), the first on the origin.
typedef struct sc_thought_layout {
    sc_v2f centre, radii;
    sc_v3f trail[2];
} sc_thought_layout;

sc_thought_layout sc_thought_layout_make(float shift);
/// ThoughtArtwork.glyph and ThoughtCloud.glyph: a symbol's shapes in its own unit square, Field's drawn glyphs or
/// Shapes' geometric ones; returns the count.
int sc_thought_glyph(int symbol, int style, sc_thought_shape *out, int cap);
/// ThoughtCloud.interior: the convex region every symbol is clipped to (an ellipse of 24 points for Field, an octagon
/// for Shapes); returns the point count.
int sc_thought_interior(const sc_thought_layout *l, int style, sc_v2f out[24]);
/// ThoughtCloud.clip: Sutherland-Hodgman against a convex, counterclockwise region; returns the count left.
int sc_thought_clip(const sc_v2f *subject, int count, const sc_v2f *region, int region_count, sc_v2f *out, int cap);
/// ThoughtCloud.shapes: the rims, then the fills, then the reel's symbols clipped inside; returns the count.
int sc_thought_shapes(sc_thought_key key, int style, const sc_thought_palette *palette, float shift, sc_thought_shape out[SC_THOUGHT_SHAPES]);
/// ThoughtCloud.bounds: the cloud and its trail, rims included, from the origin.
void sc_thought_bounds(int style, float shift, sc_v2f *lower, sc_v2f *upper);

#ifdef __cplusplus
}
#endif

#endif
