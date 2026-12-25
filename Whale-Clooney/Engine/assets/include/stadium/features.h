// Field display parts. The GLB and the Jumbotron use the same head frame and grip.
#ifndef STADIUM_FEATURES_H
#define STADIUM_FEATURES_H

#include "stadium/people.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { SC_FEATURE_PARTS = 16 };

/// Replacements for a single Field part, possibly empty. All inherit its joint.
/// Do not use display parts to place an item or solve a pose.
int sc_field_features(const sc_person *p, const fc_part *part, bool coarse, fc_part out[SC_FEATURE_PARTS]);

#ifdef __cplusplus
}
#endif
#endif
