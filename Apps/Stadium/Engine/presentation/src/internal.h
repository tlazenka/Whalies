// Shared by the presentation's sources: SIMD3<Float> arithmetic as the Swift does it (lane by lane, sums in lane order,
// StadiumKit's Linux simd shim for normalize), Swift's min and max, and the fan pose the cameras start from.

#ifndef STADIUM_PRESENTATION_INTERNAL_H
#define STADIUM_PRESENTATION_INTERNAL_H

#include <math.h>

#include "stadium/presentation.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/// Swift's Float.pi, rounded toward zero.
#define FPI 3.14159250f

/// Look.head: a fan's head radius as the crew shots and the eyes' camera take it.
#define LOOK_HEAD 0.25f

/// The bearing stays level as the suspension moves. Both the cart and the presenter
/// use it to place the barrel, including ticks when no frame is rendered.
sc_v3f sc_cart_turret_centre(const sc_snapshot *s, const sc_stadium_parameters *p);
sc_v3f sc_cart_launch(const sc_snapshot *s, const sc_stadium_parameters *p, sc_v3f target);

static inline sc_v3f V(float x, float y, float z) {
    sc_v3f v = {x, y, z};
    return v;
}
static inline sc_v3f add(sc_v3f a, sc_v3f b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline sc_v3f sub(sc_v3f a, sc_v3f b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline sc_v3f mul(sc_v3f a, float k) { return V(a.x * k, a.y * k, a.z * k); }
static inline sc_v3f mulv(sc_v3f a, sc_v3f b) { return V(a.x * b.x, a.y * b.y, a.z * b.z); }
static inline sc_v3f divs(sc_v3f a, float k) { return V(a.x / k, a.y / k, a.z / k); }
static inline sc_v3f divv(sc_v3f a, sc_v3f b) { return V(a.x / b.x, a.y / b.y, a.z / b.z); }
static inline float dot(sc_v3f a, sc_v3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float length(sc_v3f v) { return sqrtf(dot(v, v)); }
/// simd_normalize, as StadiumKit's Linux shim computes it.
static inline sc_v3f normalize(sc_v3f v) { return divs(v, length(v)); }
static inline sc_v3f cross(sc_v3f a, sc_v3f b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline bool finite3(sc_v3f v) { return isfinite(v.x) && isfinite(v.y) && isfinite(v.z); }

/// Swift's min and max: the second argument when it orders first (min) or not after (max).
static inline double dmin(double x, double y) { return y < x ? y : x; }
static inline double dmax(double x, double y) { return y >= x ? y : x; }
static inline float fmin_s(float x, float y) { return y < x ? y : x; }
static inline float fmax_s(float x, float y) { return y >= x ? y : x; }

#endif
