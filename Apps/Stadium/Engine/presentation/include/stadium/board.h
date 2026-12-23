// The board's overlays (milestone 5a): what JumbotronFace draws over the board's programme, decided once a tick after
// the picture (StadiumKit/Model/RideRig.swift), and painted on the board's face by the engine's canvas
// (Views/StadiumViews.swift).
//
//   RideRig.balkCall, .balkName, .BoardOverlays, .overlays   the call's own clock; the result, the caption and the badge
//   RideRig.BoardLayout                                      where they sit on the 480 by 270 point face
//   HomeBadge, HomeMarkShape                                 the home side's badge, Field r2's device beside its name
//   JumbotronFace's caption                                  the call in a capsule along the top, scaled to its room
//
// SwiftUI letters the badge and the caption in the rounded system face (SF Pro Rounded), which only Apple platforms
// have. The engine letters them in the venue's own alphabet, the board header's (stadium/art.h, DD-ENG-57): capitals
// 0.7 of the point size on a line 1.2 of it, as SF Pro's capitals stand on its line, so every build paints the same
// face.

#ifndef STADIUM_BOARD_H
#define STADIUM_BOARD_H

#include <stdbool.h>

#include "stadium/canvas.h"
#include "stadium/cast.h"
#include "stadium/presentation.h"

#ifdef __cplusplus
extern "C" {
#endif

/// RideRig.BoardOverlays: the result the board carries, the call's caption and whether the home badge shows (on live
/// ball, pitcher or infield coverage while no result shows, beside a call too).
typedef struct sc_board_overlays {
    bool has_result;
    sc_alarm_result result;
    /// The headline, or NULL.
    const char *caption;
    bool badge;
} sc_board_overlays;

/// RideRig.overlays: decided once a tick over the programme sc_ride_jumbotron picks.
sc_board_overlays sc_ride_board_overlays(const sc_snapshot *s, const sc_stadium_parameters *p);
bool sc_board_overlays_equal(const sc_board_overlays *a, const sc_board_overlays *b);
/// RideRig.balkName: the caption as drawn, or NULL.
const char *sc_ride_balk_name(const sc_snapshot *s, const sc_stadium_parameters *p);

// MARK: BoardLayout, points on the face

#define SC_BOARD_MARGIN 8.0
/// How far from the face's left edge the badge may reach: its margin, device and short name.
#define SC_BOARD_BADGE_REACH 112.0
#define SC_BOARD_GAP 6.0
#define SC_BOARD_BADGE_DEVICE_W 32.0
#define SC_BOARD_BADGE_DEVICE_H 22.5
#define SC_BOARD_BADGE_SPACING 5.0
#define SC_BOARD_BADGE_FONT 15.0
#define SC_BOARD_BADGE_PADDING_H 8.0
#define SC_BOARD_BADGE_PADDING_V 3.0
#define SC_BOARD_CAPTION_FONT 22.0
#define SC_BOARD_CAPTION_PADDING_H 10.0
#define SC_BOARD_CAPTION_PADDING_V 4.0
#define SC_BOARD_CAPTION_MINIMUM_SCALE 0.5
#define SC_BOARD_CAPTION_TOP 6.0

/// BoardLayout.captionWidth: the widest the caption's capsule may draw, centred, beside the badge or not.
double sc_board_caption_width(bool beside_badge);

// MARK: The lettering

/// The venue alphabet's capitals as a fraction of the point size, and the line's height.
#define SC_LETTERING_CAP 0.7
#define SC_LETTERING_LINE 1.2

/// A line's width at a point size.
double sc_board_text_width(const char *utf8, double size);
/// A line lettered on the canvas (face points, scaled to the canvas), its line's top left corner at (x, y).
void sc_board_text_draw(sc_canvas *c, const char *utf8, double x, double y, double size, sc_rgba colour);
/// The same lettering on any canvas at `pixels` pixels a point (the board's face is 480 points across).
void sc_lettering_draw(sc_canvas *c, const char *utf8, double x, double y, double size, sc_rgba colour, float pixels);

// MARK: The badge and the caption

/// HomeMarkShape.Layer: the tab with its clipped corner, the stripe across it, and the return below.
typedef enum sc_home_mark_layer { SC_HOME_MARK_TAB, SC_HOME_MARK_STRIPE, SC_HOME_MARK_BACK } sc_home_mark_layer;

/// HomeMarkShape.path(in:): a layer's corners in a rectangle, y down; returns the count (4 or 5).
int sc_home_mark(int layer, double x, double y, double w, double h, sc_v2f out[5]);

/// How far from the face's left edge a badge reaches: its margin, device and capsule.
double sc_board_badge_reach(const sc_board_badge *b);
/// HomeBadge: the device (Field r2's) and the short name in its capsule, in the top left corner.
void sc_board_badge_draw(sc_canvas *c, const sc_board_badge *b);
/// The caption's scale (the text's, between the minimum and 1) beside the badge or not.
double sc_board_caption_scale(const char *text, bool beside_badge);
/// The caption: the call in yellow in a capsule along the top, black at 0.7, scaled down to its room.
void sc_board_caption_draw(sc_canvas *c, const char *text, bool beside_badge);

/// JumbotronFace's overlays over whichever programme shows (sc_board_shows), in its order: the result strip (48 points
/// over Whaley's programme, else 57), the badge where the overlays and the package have one, and the caption beside
/// it or not.
void sc_board_overlays_draw(sc_canvas *c, const sc_board_overlays *o, int shows, const sc_board_looks *looks);

/// Combine two equal-size board pictures after painting the fan's own overlays. Preserve the scale of both cameras.
void sc_board_split_draw(sc_canvas *fan, const sc_canvas *pitcher, const char *call);

#ifdef __cplusplus
}
#endif

#endif
