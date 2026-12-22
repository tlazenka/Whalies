// The view profiles (milestone 4b), ported from StadiumKit's Model/ViewProfile.swift: the accepted view new games use,
// and the proposed centered portrait view (chapter 07), kept as a measured candidate. Changing the recorded view would
// change who the camera can select, so enabling the candidate is a decision for review (DD-D3), not a default.

#ifndef STADIUM_VIEW_H
#define STADIUM_VIEW_H

#include <stdbool.h>
#include <stddef.h>

#include "stadium/presentation.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum sc_view_profile { SC_VIEW_ACCEPTED, SC_VIEW_CENTERED, SC_VIEW_PROFILES } sc_view_profile;

/// ViewProfile's raw values: accepted, centered.
extern const char *const sc_view_profile_names[SC_VIEW_PROFILES];

/// ViewProfile.newSessions: the profile the new-session factory applies, disabled pending review.
#define SC_VIEW_NEW_SESSIONS SC_VIEW_ACCEPTED

/// ViewProfile.apply: the candidate centres the board above the cart and widens the vertical lens a little, changing
/// only recorded view fields; the accepted profile changes nothing.
void sc_view_profile_apply(int profile, const sc_stadium_parameters *p, sc_stadium_parameters *out);

/// ViewProfile.usableTop: the system inset and the menu bar above the standard 390 by 844 portrait picture, points.
#define SC_VIEW_USABLE_TOP (47.0f + 45.0f)

/// ViewProfile.housingCorners: the board housing's front corners, the active surface plus its half-metre frame.
void sc_view_housing_corners(const sc_stadium_parameters *p, sc_v3f out[4]);

/// ViewProfile.Composition: how the board sits in the ride's picture at one tick.
typedef struct sc_view_composition {
    int tick;
    /// The board's midpoint off the picture's centre, a fraction of the width.
    double offset;
    /// The highest projected corner of the active surface or its housing, points from the top.
    double top;
    /// All four active corners and the housing inside the usable picture, below the inset and menu.
    bool inside;
    /// The board's projected area, a fraction of the picture.
    double share;
} sc_view_composition;

/// ViewProfile.measure; false when a corner cannot be projected.
bool sc_view_measure(const sc_snapshot *s, const sc_stadium_parameters *p, float width, float height, float top_inset, sc_view_composition *out);
/// Composition.description: "tick 0: midpoint 0.323 of the width off centre, top corner at 140 pt, corners cut, 3.1% of
/// the picture".
void sc_view_describe(const sc_view_composition *c, char *out, size_t size);

/// ViewProfile.isOrdinary: unzoomed, with no phone visit, board zoom, field cut or pitcher fade under way.
bool sc_view_is_ordinary(const sc_snapshot *s);
/// ViewProfile.boardDistance: the ground distance from the cart to the board, metres.
double sc_view_board_distance(const sc_snapshot *s, const sc_stadium_parameters *p);
/// ViewProfile.wheelCentres: the picture centres of the cart's wheels the core reports this tick. Returns the count.
int sc_view_wheel_centres(const sc_snapshot *s, sc_v2f out[4]);

#ifdef __cplusplus
}
#endif

#endif
