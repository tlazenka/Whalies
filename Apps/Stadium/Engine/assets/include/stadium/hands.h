// Field's display geometry for the existing palm, fingers and thumb.
#ifndef STADIUM_HANDS_H
#define STADIUM_HANDS_H

#include "FieldConstruction.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { SC_HAND_PARTS = 3 };

/// Return the number of display parts, or zero to use the original. Each inherits the source
/// part's joint. Use the original single finger mass for the distant body.
int sc_hand_parts(const fc_part *original, fc_part out[SC_HAND_PARTS]);

#ifdef __cplusplus
}
#endif
#endif
