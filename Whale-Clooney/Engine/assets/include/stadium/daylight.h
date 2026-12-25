// Field's raylib additions to the static venue, baked with the engine's primitive writer.
#ifndef STADIUM_DAYLIGHT_H
#define STADIUM_DAYLIGHT_H

#include "stadium/shapes.h"

#ifdef __cplusplus
extern "C" {
#endif

/// Terrace and field details in scene coordinates. Foul lines sit above wear, turf and clay below.
void sc_field_terrace(const sc_package *pkg, sc_art *a, sc_roles *roles);
void sc_field_grounds(const sc_package *pkg, sc_art *a, sc_roles *roles);
void sc_field_outfield(const sc_package *pkg, sc_art *a, sc_roles *roles);

/// Outfield cloud banks in scene coordinates and the home ribbons in the board's own frame.
void sc_field_clouds(const sc_package *pkg, sc_art *a, sc_roles *roles);
void sc_field_board_trim(const sc_package *pkg, sc_art *a, sc_roles *roles);

#ifdef __cplusplus
}
#endif

#endif
