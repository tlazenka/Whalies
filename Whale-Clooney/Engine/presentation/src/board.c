// The board's overlays: RideRig.balkCall, .balkName, .BoardOverlays, .overlays and .BoardLayout
// (StadiumKit/Model/RideRig.swift), and JumbotronFace's badge and caption, HomeBadge and HomeMarkShape
// (Views/StadiumViews.swift), painted on the engine's canvas and lettered in the venue's alphabet (stadium/art.h).

#include "stadium/board.h"

#include <math.h>
#include <string.h>

#include "stadium/art.h"
#include "stadium/shots.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static inline double dmin_s(double x, double y) { return y < x ? y : x; }
static inline double dmax_s(double x, double y) { return y >= x ? y : x; }

sc_board_overlays sc_ride_board_overlays(const sc_snapshot *s, const sc_stadium_parameters *p) {
    sc_board_overlays o;
    memset(&o, 0, sizeof o);
    bool carries;
    sc_alarm_result carried;
    int shows = sc_ride_jumbotron(s, p, &carries, &carried);
    o.has_result = sc_ride_result_on_jumbotron(s, p, &o.result);
    const char *name = o.has_result ? NULL : sc_ride_balk_call(s, p);
    if (name) {
        switch (shows) {
        case SC_BOARD_CREW:
        case SC_BOARD_FAN: o.caption = NULL; break;
        default: o.caption = name; break;
        }
    }
    bool field = shows == SC_BOARD_BALL || shows == SC_BOARD_PITCHER || shows == SC_BOARD_RESULT || shows == SC_BOARD_BOARD;
    o.badge = field && !o.has_result;
    return o;
}

static bool result_equal(const sc_alarm_result *a, const sc_alarm_result *b) {
    return a->beep == b->beep && a->figure == b->figure && a->garden == b->garden && a->symbol == b->symbol && a->item == b->item &&
           a->result == b->result && a->end_tick == b->end_tick && a->shot == b->shot;
}

bool sc_board_overlays_equal(const sc_board_overlays *a, const sc_board_overlays *b) {
    bool captions = (a->caption == NULL) == (b->caption == NULL) && (!a->caption || strcmp(a->caption, b->caption) == 0);
    return a->has_result == b->has_result && (!a->has_result || result_equal(&a->result, &b->result)) && captions && a->badge == b->badge;
}

const char *sc_ride_balk_name(const sc_snapshot *s, const sc_stadium_parameters *p) { return sc_ride_board_overlays(s, p).caption; }

double sc_board_caption_width(bool beside_badge) {
    return (double)SC_CREW_W - 2 * (beside_badge ? SC_BOARD_BADGE_REACH + SC_BOARD_GAP : SC_BOARD_MARGIN);
}

// MARK: The lettering

#define LETTERING_QUADS 512

double sc_board_text_width(const char *utf8, double size) { return sc_art_lettering_width(utf8, size * SC_LETTERING_CAP); }

void sc_board_text_draw(sc_canvas *c, const char *utf8, double x, double y, double size, sc_rgba colour) {
    sc_lettering_draw(c, utf8, x, y, size, colour, (float)c->w / SC_CREW_W);
}

void sc_lettering_draw(sc_canvas *c, const char *utf8, double x, double y, double size, sc_rgba colour, float pixels) {
    float k = pixels;
    double cap = size * SC_LETTERING_CAP, line = size * SC_LETTERING_LINE;
    // The capitals stand centred on the line, as SF Pro's do.
    double baseline = y + (line - cap) / 2 + cap;
    float quads[LETTERING_QUADS][8];
    int n = sc_art_lettering_quads(utf8, cap, quads, LETTERING_QUADS);
    n = n < LETTERING_QUADS ? n : LETTERING_QUADS;
    sc_v2f points[LETTERING_QUADS * 4];
    int counts[LETTERING_QUADS];
    for (int q = 0; q < n; q++) {
        sc_v2f corner[4];
        for (int i = 0; i < 4; i++) {
            corner[i].x = (float)(x + quads[q][2 * i]) * k;
            corner[i].y = (float)(baseline - quads[q][2 * i + 1]) * k;
        }
        // Every quad wound the same way, so the non-zero rule joins the strokes where they overlap.
        float area = 0;
        for (int i = 0; i < 4; i++) {
            const sc_v2f *a = &corner[i], *b = &corner[(i + 1) % 4];
            area += a->x * b->y - b->x * a->y;
        }
        for (int i = 0; i < 4; i++) {
            points[q * 4 + i] = area < 0 ? corner[3 - i] : corner[i];
        }
        counts[q] = 4;
    }
    sc_canvas_paint paint = sc_canvas_solid(colour);
    sc_canvas_fill(c, points, counts, n, &paint);
}

// MARK: The badge and the caption

int sc_home_mark(int layer, double x, double y, double w, double h, sc_v2f out[5]) {
    double s = dmin_s(w / 1.08, h / 0.76);
#define PT(u, v) ((sc_v2f){(float)(x + ((u) + 0.58) * s), (float)(y + (0.31 - (v)) * s)})
    switch (layer) {
    case SC_HOME_MARK_TAB:
        out[0] = PT(-0.5, -0.31), out[1] = PT(0.5, -0.31), out[2] = PT(0.5, 0.12), out[3] = PT(0.31, 0.31), out[4] = PT(-0.5, 0.31);
        return 5;
    case SC_HOME_MARK_STRIPE:
        out[0] = PT(-0.5, -0.06), out[1] = PT(0.5, -0.06), out[2] = PT(0.5, 0.07), out[3] = PT(-0.5, 0.07);
        return 4;
    default:
        out[0] = PT(-0.5, -0.31), out[1] = PT(0.5, -0.31), out[2] = PT(0.42, -0.45), out[3] = PT(-0.58, -0.45);
        return 4;
    }
#undef PT
}

static sc_rgba rgba(sc_paint p, float a) { return sc_rgba_make((float)p.r, (float)p.g, (float)p.b, a); }

/// Capsule(): a rectangle whose short sides are half circles, as a polygon in canvas pixels.
static int capsule(double x, double y, double w, double h, float k, sc_v2f *out) {
    double r = dmin_s(w, h) / 2;
    int n = 0, segments = 24;
    // The right end from the top down, then the left end from the bottom up (y down).
    for (int i = 0; i <= segments; i++) {
        double a = -M_PI / 2 + M_PI * i / segments;
        out[n++] = (sc_v2f){(float)(x + w - r + r * cos(a)) * k, (float)(y + r + r * sin(a)) * k};
    }
    for (int i = 0; i <= segments; i++) {
        double a = M_PI / 2 + M_PI * i / segments;
        out[n++] = (sc_v2f){(float)(x + r + r * cos(a)) * k, (float)(y + r + r * sin(a)) * k};
    }
    return n;
}

static double badge_capsule_width(const sc_board_badge *b) { return sc_board_text_width(b->short_name, SC_BOARD_BADGE_FONT) + 2 * SC_BOARD_BADGE_PADDING_H; }

double sc_board_badge_reach(const sc_board_badge *b) {
    return SC_BOARD_MARGIN + (b->folded_tab ? SC_BOARD_BADGE_DEVICE_W + SC_BOARD_BADGE_SPACING : 0) + badge_capsule_width(b);
}

void sc_board_badge_draw(sc_canvas *c, const sc_board_badge *b) {
    if (!b->shown) {
        return;
    }
    float k = (float)c->w / SC_CREW_W;
    double capsule_h = SC_BOARD_BADGE_FONT * SC_LETTERING_LINE + 2 * SC_BOARD_BADGE_PADDING_V;
    double row = dmax_s(b->folded_tab ? SC_BOARD_BADGE_DEVICE_H : 0, capsule_h);
    double x = SC_BOARD_MARGIN, y = SC_BOARD_MARGIN;
    if (b->folded_tab) {
        // One solid device beside the short name: the return, the tab and the stripe, over a one-point shadow.
        double dy = y + (row - SC_BOARD_BADGE_DEVICE_H) / 2;
        sc_v2f layer[3][5];
        int counts[3];
        const int order[3] = {SC_HOME_MARK_BACK, SC_HOME_MARK_TAB, SC_HOME_MARK_STRIPE};
        for (int l = 0; l < 3; l++) {
            counts[l] = sc_home_mark(order[l], x, dy, SC_BOARD_BADGE_DEVICE_W, SC_BOARD_BADGE_DEVICE_H, layer[l]);
            for (int i = 0; i < counts[l]; i++) {
                layer[l][i].x *= k, layer[l][i].y *= k;
            }
        }
        // .shadow(color: .black.opacity(0.35), radius: 1): a one-point halo round the return and the tab at half its
        // opacity.
        sc_canvas_paint shadow = sc_canvas_solid(sc_rgba_make(0, 0, 0, 0.35f * 0.5f));
        sc_canvas_stroke(c, layer[0], counts[0], true, 2 * k, true, &shadow);
        sc_canvas_stroke(c, layer[1], counts[1], true, 2 * k, true, &shadow);
        const sc_paint paints[3] = {b->primary, b->secondary, b->primary};
        for (int l = 0; l < 3; l++) {
            sc_canvas_paint fill = sc_canvas_solid(rgba(paints[l], 1));
            sc_canvas_fill(c, layer[l], &counts[l], 1, &fill);
        }
        x += SC_BOARD_BADGE_DEVICE_W + SC_BOARD_BADGE_SPACING;
    }
    double w = badge_capsule_width(b), cy = y + (row - capsule_h) / 2;
    sc_v2f outline[64];
    int n = capsule(x, cy, w, capsule_h, k, outline);
    sc_canvas_paint fill = sc_canvas_solid(rgba(b->primary, 1)), line = sc_canvas_solid(rgba(b->secondary, 1));
    sc_canvas_fill(c, outline, &n, 1, &fill);
    sc_board_text_draw(c, b->short_name, x + SC_BOARD_BADGE_PADDING_H, cy + SC_BOARD_BADGE_PADDING_V, SC_BOARD_BADGE_FONT, rgba(b->secondary, 1));
    sc_canvas_stroke(c, outline, n, true, 2 * k, false, &line);
}

double sc_board_caption_scale(const char *text, bool beside_badge) {
    double room = sc_board_caption_width(beside_badge) - 2 * SC_BOARD_CAPTION_PADDING_H;
    double width = sc_board_text_width(text, SC_BOARD_CAPTION_FONT);
    double scale = width > 0 ? dmin_s(1, room / width) : 1;
    return dmax_s(SC_BOARD_CAPTION_MINIMUM_SCALE, scale);
}

void sc_board_caption_draw(sc_canvas *c, const char *text, bool beside_badge) {
    float k = (float)c->w / SC_CREW_W;
    double size = SC_BOARD_CAPTION_FONT * sc_board_caption_scale(text, beside_badge);
    double w = sc_board_text_width(text, size) + 2 * SC_BOARD_CAPTION_PADDING_H;
    double h = size * SC_LETTERING_LINE + 2 * SC_BOARD_CAPTION_PADDING_V;
    double x = ((double)SC_CREW_W - w) / 2, y = SC_BOARD_CAPTION_TOP;
    sc_v2f outline[64];
    int n = capsule(x, y, w, h, k, outline);
    sc_canvas_paint panel = sc_canvas_solid(sc_rgba_make(0, 0, 0, 0.7f));
    sc_canvas_fill(c, outline, &n, 1, &panel);
    // Color.yellow, SwiftUI's light system yellow.
    sc_board_text_draw(c, text, x + SC_BOARD_CAPTION_PADDING_H, y + SC_BOARD_CAPTION_PADDING_V, size, sc_rgba_make(1, 0.8f, 0, 1));
}

void sc_board_overlays_draw(sc_canvas *c, const sc_board_overlays *o, int shows, const sc_board_looks *looks) {
    if (o->has_result) {
        float height = shows == SC_BOARD_WHALEY ? SC_RESULT_STRIP_HEIGHT_WHALEY : SC_RESULT_STRIP_HEIGHT;
        sc_result_strip_draw(c, o->result.result, height, looks->correct, looks->incorrect);
    }
    bool badge = o->badge && looks->badge.shown;
    if (badge) {
        sc_board_badge_draw(c, &looks->badge);
    }
    if (o->caption) {
        sc_board_caption_draw(c, o->caption, badge);
    }
}

// MARK: Simultaneous fan and mound coverage

static void band(sc_canvas *c, float x, float y, float w, float h, sc_rgba colour) {
    float k = c->w / SC_CREW_W;
    sc_v2f rect[] = {{x * k, y * k}, {(x + w) * k, y * k}, {(x + w) * k, (y + h) * k}, {x * k, (y + h) * k}};
    int n = 4;
    sc_canvas_paint fill = sc_canvas_solid(colour);
    sc_canvas_fill(c, rect, &n, 1, &fill);
}

static void panel_title(sc_canvas *c, const char *text, double y, double size, sc_rgba colour) {
    double room = SC_CREW_W / 2 - 16;
    size = dmin_s(size, room / sc_board_text_width(text, 1));
    double x = SC_CREW_W * 0.75 - sc_board_text_width(text, size) / 2;
    sc_board_text_draw(c, text, x, y - size * SC_LETTERING_LINE / 2, size, colour);
}

void sc_board_split_draw(sc_canvas *fan, const sc_canvas *pitcher, const char *call) {
    if (!call || !*call || fan->w != pitcher->w || fan->h != pitcher->h) {
        return;
    }
    // Both feeds frame their subject on the centre line. Crop the sides, keeping the thought and the result strip at full height.
    int left = fan->w / 2, right = fan->w - left;
    for (int y = 0; y < fan->h; y++) {
        float *row = fan->pixels + 4 * y * fan->w;
        const float *other = pitcher->pixels + 4 * y * fan->w;
        memmove(row, row + 4 * (right / 2), (size_t)left * 4 * sizeof(float));
        memcpy(row + 4 * left, other + 4 * (left / 2), (size_t)right * 4 * sizeof(float));
    }
    const sc_rgba navy = {0.04f, 0.13f, 0.21f, 1}, gold = {1, 0.80f, 0.25f, 1}, cream = {1, 0.98f, 0.88f, 1};
    const float half = SC_CREW_W / 2;
    band(fan, half, 0, half, 41, navy);
    band(fan, half, 41, half, 3, gold);
    band(fan, half, SC_CREW_H - 45, half, 45, gold);
    band(fan, half - 3, 0, 6, SC_CREW_H, navy);
    band(fan, half - 1, 0, 2, SC_CREW_H, cream);
    panel_title(fan, "BALK", 20.5, 37, cream);
    panel_title(fan, call, SC_CREW_H - 22.5, 30, navy);
}
