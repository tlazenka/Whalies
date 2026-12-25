// The fan's phone over the ride on the canvas (stadium/handset.h): FanHandsView and FanPhone (Views/FanPhone.swift),
// with the placeholder on the screen.

#include "stadium/handset.h"

#include <math.h>
#include <string.h>

#include "stadium/board.h"

#define PIECE_POINTS 256

static double smax(double x, double y) { return y >= x ? y : x; }
static double smin(double x, double y) { return y < x ? y : x; }

static sc_v2f px(double x, double y, float k) {
    sc_v2f p = {(float)x * k, (float)y * k};
    return p;
}

int sc_limb_pieces(const sc_limb *l, double grow, float pixels, sc_v2f *out, int cap, int counts[3]) {
    double ax = l->from.x, ay = l->from.y, bx = l->to.x, by = l->to.y;
    double ra = l->from_radius + grow, rb = l->to_radius + grow;
    double length = smax(1e-9, hypot(bx - ax, by - ay));
    double nx = -(by - ay) / length, ny = (bx - ax) / length;
    int part = (cap - 4) / 2, n = 0;
    if (part < 4) {
        counts[0] = counts[1] = counts[2] = 0;
        return 0;
    }
    float k = pixels;
    counts[0] = sc_canvas_ellipse((float)(ax - ra) * k, (float)(ay - ra) * k, (float)(2 * ra) * k, (float)(2 * ra) * k, out, part);
    n += counts[0];
    counts[1] = sc_canvas_ellipse((float)(bx - rb) * k, (float)(by - rb) * k, (float)(2 * rb) * k, (float)(2 * rb) * k, out + n, part);
    n += counts[1];
    out[n++] = px(ax + nx * ra, ay + ny * ra, k);
    out[n++] = px(bx + nx * rb, by + ny * rb, k);
    out[n++] = px(bx - nx * rb, by - ny * rb, k);
    out[n++] = px(ax - nx * ra, ay - ny * ra, k);
    counts[2] = 4;
    return n;
}

int sc_hand_nail(const sc_fan_hands *f, float pixels, sc_v2f *out, int cap) {
    double along = f->unit * 0.3, across = f->unit * 0.25;
    double cx = f->tip.x - f->pointing.x * f->unit * 0.36, cy = f->tip.y - f->pointing.y * f->unit * 0.36;
    double angle = atan2(f->pointing.y, f->pointing.x);
    float k = pixels;
    int n = sc_canvas_ellipse((float)-along * k, (float)-across * k, (float)(2 * along) * k, (float)(2 * across) * k, out, cap);
    // CGAffineTransform(rotationAngle:) then the translation, on the ellipse's points.
    double c = cos(angle), s = sin(angle);
    for (int i = 0; i < n; i++) {
        double x = (double)out[i].x, y = (double)out[i].y;
        out[i].x = (float)(x * c - y * s + cx * (double)k);
        out[i].y = (float)(x * s + y * c + cy * (double)k);
    }
    return n;
}

static sc_canvas_paint solid(float r, float g, float b, float a) { return sc_canvas_solid(sc_rgba_make(r, g, b, a)); }

/// Fills one piece at a time, as GraphicsContext.fill takes each path, and widens the block by what it covered.
static void fill_pieces(sc_canvas *layer, const sc_v2f *points, const int counts[3], const sc_canvas_paint *paint, sc_canvas_block *block) {
    int start = 0;
    for (int i = 0; i < 3; i++) {
        if (counts[i] >= 3) {
            sc_canvas_fill(layer, points + start, &counts[i], 1, paint);
            *block = sc_canvas_block_union(*block, sc_canvas_block_round(layer, points + start, counts[i], 2));
        }
        start += counts[i];
    }
}

sc_canvas_block sc_hands_draw(sc_canvas *c, sc_canvas *layer, const sc_limb *limbs, int count, const sc_fan_hands *finger, float pixels) {
    sc_canvas_block block = {0, 0, 0, 0};
    sc_v2f points[2 * PIECE_POINTS + 4];
    int counts[3];
    sc_canvas_paint rim = solid(SC_HAND_RIM_R, SC_HAND_RIM_G, SC_HAND_RIM_B, 1), skin = solid(SC_HAND_SKIN_R, SC_HAND_SKIN_G, SC_HAND_SKIN_B, 1);
    // The layer: every limb's rim, then every limb's skin over the rims, then the nail; composited at the hands'
    // opacity, so where limbs overlap they do not darken.
    for (int i = 0; i < count; i++) {
        sc_limb_pieces(&limbs[i], SC_HAND_RIM_GROW, pixels, points, 2 * PIECE_POINTS + 4, counts);
        fill_pieces(layer, points, counts, &rim, &block);
    }
    for (int i = 0; i < count; i++) {
        sc_limb_pieces(&limbs[i], 0, pixels, points, 2 * PIECE_POINTS + 4, counts);
        fill_pieces(layer, points, counts, &skin, &block);
    }
    if (finger) {
        int n = sc_hand_nail(finger, pixels, points, PIECE_POINTS);
        sc_canvas_paint nail = solid(1, 1, 1, SC_HAND_NAIL_OPACITY);
        sc_canvas_fill(layer, points, &n, 1, &nail);
        block = sc_canvas_block_union(block, sc_canvas_block_round(layer, points, n, 2));
    }
    sc_canvas_composite(c, layer, SC_HAND_OPACITY, block);
    sc_canvas_clear_block(layer, block);
    if (finger && finger->pressed) {
        // The ring round the pressing tip: Path(ellipseIn:) stroked 2 points wide, white at 0.85.
        double r = finger->unit * 0.55;
        float k = pixels;
        int n = sc_canvas_ellipse((float)(finger->tip.x - r) * k, (float)(finger->tip.y - r) * k, (float)(2 * r) * k, (float)(2 * r) * k, points, PIECE_POINTS);
        sc_canvas_paint ring = solid(1, 1, 1, SC_HAND_RING_OPACITY);
        sc_canvas_stroke(c, points, n, true, SC_HAND_RING_WIDTH * k, false, &ring);
        block = sc_canvas_block_union(block, sc_canvas_block_round(c, points, n, SC_HAND_RING_WIDTH * k + 2));
    }
    return block;
}

static int rounded(sc_rectd r, double radius, double dy, float k, sc_v2f *out, int cap) {
    return sc_canvas_rounded_rect((float)r.x * k, (float)(r.y + dy) * k, (float)r.w * k, (float)r.h * k, (float)radius * k, out, cap);
}

sc_canvas_block sc_phone_draw(sc_canvas *c, sc_canvas *layer, const sc_phone_overlay *o, const sc_phone_picture *picture, float pixels) {
    float k = pixels;
    sc_v2f outline[1024];
    sc_canvas_block block = {0, 0, 0, 0};
    // .shadow(color: .black.opacity(0.5), radius: 10, y: 6): the body's shape in black, blurred, at half opacity.
    float sigma = (float)(SC_PHONE_SHADOW_RADIUS / 2) * k;
    int n = rounded(o->body, SC_PHONE_BODY_CORNER, SC_PHONE_SHADOW_Y, k, outline, 1024);
    sc_canvas_paint black = solid(0, 0, 0, 1);
    sc_canvas_fill(layer, outline, &n, 1, &black);
    sc_canvas_block shadow = sc_canvas_block_round(layer, outline, n, ceilf(3 * sigma) + 2);
    sc_canvas_blur(layer, sigma, shadow);
    sc_canvas_composite(c, layer, SC_PHONE_SHADOW_OPACITY, shadow);
    sc_canvas_clear_block(layer, shadow);
    block = sc_canvas_block_union(block, shadow);
    // RoundedRectangle(cornerRadius: 30).fill(Color(white: 0.06)).
    n = rounded(o->body, SC_PHONE_BODY_CORNER, 0, k, outline, 1024);
    sc_canvas_paint body = solid(SC_PHONE_BODY_WHITE, SC_PHONE_BODY_WHITE, SC_PHONE_BODY_WHITE, 1);
    sc_canvas_fill(c, outline, &n, 1, &body);
    block = sc_canvas_block_union(block, sc_canvas_block_round(c, outline, n, 2));
    // The screen, clipped to RoundedRectangle(cornerRadius: 20): black, the picture fitted to it.
    n = rounded(o->screen, SC_PHONE_SCREEN_CORNER, 0, k, outline, 1024);
    sc_canvas_fill(c, outline, &n, 1, &black);
    if (picture && picture->rgba && picture->w > 0 && picture->h > 0) {
        double fit = smin(o->screen.w / (double)picture->w, o->screen.h / (double)picture->h);
        double pw = (double)picture->w * fit, ph = (double)picture->h * fit;
        double x = o->screen.x + (o->screen.w - pw) / 2, y = o->screen.y + (o->screen.h - ph) / 2;
        sc_canvas_image(c, picture->rgba, picture->w, picture->h, (float)x * k, (float)y * k, (float)pw * k, (float)ph * k);
    }
    // The placeholder's Done in the toolbar's place.
    n = rounded(o->done, SC_PHONE_DONE_H / 2, 0, k, outline, 1024);
    sc_canvas_paint blue = solid(0, 0.478f, 1, 1);
    sc_canvas_fill(c, outline, &n, 1, &blue);
    double width = sc_board_text_width("DONE", SC_PHONE_DONE_FONT);
    sc_lettering_draw(c, "DONE", o->done.x + (o->done.w - width) / 2, o->done.y + (o->done.h - SC_PHONE_DONE_FONT * SC_LETTERING_LINE) / 2, SC_PHONE_DONE_FONT,
                      sc_rgba_make(1, 1, 1, 1), k);
    return block;
}

sc_canvas_block sc_phone_overlay_draw(sc_canvas *c, sc_canvas *layer, const sc_phone_overlay *o, const sc_phone_picture *picture, float pixels) {
    sc_canvas_block block = {0, 0, 0, 0};
    if (!o->shown) {
        return block;
    }
    if (o->hands_shown) {
        block = sc_canvas_block_union(block, sc_hands_draw(c, layer, o->hands.behind, SC_HANDS_BEHIND, NULL, pixels));
    }
    block = sc_canvas_block_union(block, sc_phone_draw(c, layer, o, picture, pixels));
    if (o->hands_shown) {
        block = sc_canvas_block_union(block, sc_hands_draw(c, layer, o->hands.over, SC_HANDS_OVER, &o->hands, pixels));
    }
    return block;
}
