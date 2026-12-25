// A small antialiased painter for the board's face: the subset of SwiftUI's GraphicsContext that ShotDrawing and
// ResultStrip draw with (StadiumViews.swift). Paths fill by the non-zero rule with a colour or a radial gradient, and
// strokes are filled outlines (miter joins limited at 10 and butt caps, as StrokeStyle's defaults, or round joins and
// caps). Everything is rasterized by exact area coverage, in plain float arithmetic in a fixed order, so every build
// and platform paints the same pixels; the front end only uploads them.

#ifndef STADIUM_CANVAS_H
#define STADIUM_CANVAS_H

#include <stdbool.h>
#include <stddef.h>

#include "stadium/presentation.h"

/// A colour with its opacity, straight (not premultiplied), components in 0...1.
typedef struct sc_rgba {
    float r, g, b, a;
} sc_rgba;

static inline sc_rgba sc_rgba_make(float r, float g, float b, float a) {
    sc_rgba c = {r, g, b, a};
    return c;
}

typedef enum sc_canvas_paint_kind { SC_CANVAS_SOLID, SC_CANVAS_RADIAL } sc_canvas_paint_kind;

#define SC_CANVAS_STOPS 4

/// What a path fills with: one colour, or a radial gradient (GraphicsContext.Shading.radialGradient with a start radius
/// of 0) from its centre out to `radius`, its colours spread evenly as Gradient(colors:) spreads them, the last colour
/// beyond the radius.
typedef struct sc_canvas_paint {
    int kind;
    int stops;
    sc_rgba colours[SC_CANVAS_STOPS];
    float cx, cy, radius;
} sc_canvas_paint;

sc_canvas_paint sc_canvas_solid(sc_rgba c);
sc_canvas_paint sc_canvas_radial(float cx, float cy, float radius, const sc_rgba *colours, int stops);

typedef struct sc_canvas {
    int w, h;
    /// Premultiplied RGBA, rows top down.
    float *pixels;
    /// Each row's signed area, w + 2 cells a row, left at zero between fills.
    float *cover;
    /// The outline being built by a stroke.
    int point_count, point_capacity, contour_count, contour_capacity;
    sc_v2f *points;
    int *contours;
} sc_canvas;

bool sc_canvas_init(sc_canvas *c, int w, int h);
void sc_canvas_free(sc_canvas *c);
/// Every pixel to this colour (fully transparent is {0, 0, 0, 0}).
void sc_canvas_clear(sc_canvas *c, sc_rgba colour);
/// Fills contours (their points in order, `counts` points each) by the non-zero rule. A contour with a point that is not
/// finite is left out.
void sc_canvas_fill(sc_canvas *c, const sc_v2f *points, const int *counts, int contours, const sc_canvas_paint *paint);
/// Strokes a closed polygon or an open polyline `width` wide, centred on it: miter joins (limit 10, else bevelled) and
/// butt caps, or with `round` round joins and caps.
void sc_canvas_stroke(sc_canvas *c, const sc_v2f *points, int count, bool closed, float width, bool round, const sc_canvas_paint *paint);
/// Path(ellipseIn:): the ellipse in a rectangle as a polygon fine enough for its size (at most `cap` points; 4 to 256).
/// Returns the count.
int sc_canvas_ellipse(float x, float y, float w, float h, sc_v2f *out, int cap);
/// The pixels as bytes, RGBA rows top down: premultiplied (for a premultiplied blend) or straight.
void sc_canvas_bytes(const sc_canvas *c, bool premultiplied, unsigned char *out);

// MARK: Layers, shadows and images (milestone 5b)

/// A block of pixels: columns x0 up to x1 and rows y0 up to y1, clamped to the canvas by the calls that take one.
typedef struct sc_canvas_block {
    int x0, y0, x1, y1;
} sc_canvas_block;

/// The block that holds every point of a set, widened by `margin` pixels and clamped to the canvas.
sc_canvas_block sc_canvas_block_round(const sc_canvas *c, const sc_v2f *points, int count, float margin);
/// The block that holds both.
sc_canvas_block sc_canvas_block_union(sc_canvas_block a, sc_canvas_block b);
/// The block's pixels to transparent.
void sc_canvas_clear_block(sc_canvas *c, sc_canvas_block b);
/// The block's pixels as sc_canvas_bytes gives them, its rows one after another.
void sc_canvas_block_bytes(const sc_canvas *c, sc_canvas_block b, bool premultiplied, unsigned char *out);
/// GraphicsContext.drawLayer under an opacity: another canvas of the same size, its pixels times `opacity`, over these,
/// within the block.
void sc_canvas_composite(sc_canvas *c, const sc_canvas *layer, float opacity, sc_canvas_block b);
/// A Gaussian blur of standard deviation `sigma` pixels within the block, transparent beyond it: three box blurs each
/// way, as SVG's feGaussianBlur approximates one (a box of d = floor(sigma * 3 * sqrt(2 pi) / 4 + 0.5) pixels; for an
/// even d, two boxes either side of the pixel and one of d + 1 centred on it).
void sc_canvas_blur(sc_canvas *c, float sigma, sc_canvas_block b);
/// An image, `iw` by `ih` RGBA bytes with straight alpha in rows top down, over the canvas in the rectangle from (x, y)
/// `w` by `h` pixels: each pixel the average of the image over the part of the rectangle in it, so the rectangle's
/// edges are antialiased as a fill's are.
void sc_canvas_image(sc_canvas *c, const unsigned char *rgba, int iw, int ih, float x, float y, float w, float h);
/// Path(roundedRect:cornerRadius:) with circular corners (RoundedCornerStyle.circular): a polygon fine enough for its
/// size, at most `cap` points (at least 16). Returns the count.
int sc_canvas_rounded_rect(float x, float y, float w, float h, float radius, sc_v2f *out, int cap);

#endif
