// StadiumCore in C: 16.16 replay arithmetic, the shared sine table, SplitMix64, the FNV-1a replay digest and the
// text helpers the command-line tools print with. Every integer result matches the Swift StadiumCore and
// python/whaley_tools/stadium/math.py bit for bit.
//
// Swift traps on integer overflow; recorded runs never overflow, so the C helpers wrap instead of invoking
// undefined behaviour and keep the same results wherever Swift would have kept running.

#ifndef STADIUM_BASE_H
#define STADIUM_BASE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// MARK: Fixed point

/// A 16.16 fixed-point value, stored as its raw integer (Fixed.raw in Swift).
typedef int64_t sc_fixed;

/// The number of elements in an array (not a pointer).
#define SC_COUNT(array) (sizeof(array) / sizeof((array)[0]))
/// A compile-time check that a shipped list fits the capacity this build reserves for it.
#define SC_FITS(count, capacity, what) _Static_assert((count) <= (capacity), what " must fit its capacity in this build")

#define SC_FRACTION_BITS 16
#define SC_ONE ((sc_fixed)65536)
#define SC_HALF ((sc_fixed)32768)

/// Wrapping multiplication: the product Swift computes whenever it does not trap.
static inline int64_t sc_wmul(int64_t a, int64_t b) { return (int64_t)((uint64_t)a * (uint64_t)b); }

/// Arithmetic right shift that floors negative values, like Swift's >> on Int64, on every compiler.
static inline int64_t sc_asr(int64_t v, int s) { return v >= 0 ? v >> s : ~(~v >> s); }

/// Left shift with Swift's smart-shift semantics (bits shifted out are discarded).
static inline int64_t sc_shl(int64_t v, int s) { return (int64_t)((uint64_t)v << s); }

/// Fixed * Fixed: the arithmetic right shift floors negative products, matching Python.
static inline sc_fixed sc_mul(sc_fixed a, sc_fixed b) { return sc_asr(sc_wmul(a, b), SC_FRACTION_BITS); }

/// Fixed * Int.
static inline sc_fixed sc_muli(sc_fixed a, int64_t n) { return sc_wmul(a, n); }

static inline sc_fixed sc_abs(sc_fixed a) { return a < 0 ? -a : a; }

static inline sc_fixed sc_min(sc_fixed a, sc_fixed b) { return b < a ? b : a; }
static inline sc_fixed sc_max(sc_fixed a, sc_fixed b) { return a < b ? b : a; }

/// Fixed.clamped(lo, hi).
static inline sc_fixed sc_clamp(sc_fixed v, sc_fixed lo, sc_fixed hi) { return v < lo ? lo : (hi < v ? hi : v); }

/// Fixed / Fixed: divide magnitudes, then restore the sign so the quotient truncates toward zero.
sc_fixed sc_div(sc_fixed a, sc_fixed b);

/// Fixed(Double): reserved for parameters and input quantization; rounds half away from zero.
sc_fixed sc_fixed_from_double(double value);
double sc_fixed_to_double(sc_fixed f);

/// Integer square root, free of platform floating-point rounding.
int64_t sc_isqrt(int64_t n);
sc_fixed sc_sqrt(sc_fixed a);

/// Python's // and % for signed operands (floorMod requires a positive modulus).
int64_t sc_floor_div(int64_t a, int64_t b);
int64_t sc_floor_mod(int64_t a, int64_t b);

// MARK: Vectors

/// Coordinates use y up and encode as [x, y, z].
typedef struct sc_vec3 {
    sc_fixed x, y, z;
} sc_vec3;

/// Ground coordinates encode as [x, z].
typedef struct sc_ground {
    sc_fixed x, z;
} sc_ground;

static inline sc_vec3 sc_v3(sc_fixed x, sc_fixed y, sc_fixed z) {
    sc_vec3 v = {x, y, z};
    return v;
}
static inline sc_ground sc_g(sc_fixed x, sc_fixed z) {
    sc_ground g = {x, z};
    return g;
}
static inline sc_vec3 sc_v3_add(sc_vec3 a, sc_vec3 b) { return sc_v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline sc_vec3 sc_v3_sub(sc_vec3 a, sc_vec3 b) { return sc_v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline sc_vec3 sc_v3_scaled(sc_vec3 v, sc_fixed s) { return sc_v3(sc_mul(v.x, s), sc_mul(v.y, s), sc_mul(v.z, s)); }
static inline sc_fixed sc_v3_dot(sc_vec3 a, sc_vec3 b) { return sc_mul(a.x, b.x) + sc_mul(a.y, b.y) + sc_mul(a.z, b.z); }
static inline bool sc_v3_equal(sc_vec3 a, sc_vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
sc_fixed sc_v3_length(sc_vec3 v);
/// Multiply before dividing to preserve fixed-point rounding.
sc_vec3 sc_v3_scaled_to(sc_vec3 v, sc_fixed length, sc_fixed target);
/// Multiplication floors negative components; integer division would truncate.
sc_vec3 sc_v3_half(sc_vec3 v);

// MARK: Turns

/// Angles use 16.16 turns: zero faces +z; positive turns rotate toward +x.
#define SC_TURN ((int64_t)65536)
#define SC_QUARTER ((int64_t)16384)

int64_t sc_turn_normalize(int64_t raw);
sc_fixed sc_sin(sc_fixed turns);
sc_fixed sc_cos(sc_fixed turns);
sc_vec3 sc_forward(sc_fixed heading);
sc_vec3 sc_right(sc_fixed heading);
sc_vec3 sc_direction(sc_fixed yaw, sc_fixed pitch);
sc_vec3 sc_up(sc_fixed yaw, sc_fixed pitch);
/// The turn from +z toward (dx, dz), found by bisecting the shared sine table.
sc_fixed sc_bearing(sc_fixed dx, sc_fixed dz);
sc_fixed sc_elevation(sc_fixed dy, sc_fixed horizontal);

// MARK: Random numbers

/// SplitMix64 with wrapping arithmetic; the recorded seed reproduces each draw.
typedef struct sc_rng {
    uint64_t state;
} sc_rng;

sc_rng sc_rng_seeded(int64_t seed);
uint64_t sc_rng_next(sc_rng *rng);
/// Requires n > 0; returns a value in 0..<n.
int64_t sc_rng_below(sc_rng *rng, int64_t n);
/// Both endpoints are inclusive.
int64_t sc_rng_between(sc_rng *rng, int64_t lo, int64_t hi);

// MARK: Replay digest

/// FNV-1a over 64-bit integers, low byte first.
typedef struct sc_digest {
    uint64_t value;
} sc_digest;

#define SC_DIGEST_INIT \
    { 0xcbf29ce484222325ULL }

void sc_digest_mix(sc_digest *d, int64_t v);
static inline void sc_digest_mix_bool(sc_digest *d, bool v) { sc_digest_mix(d, v ? 1 : 0); }
static inline void sc_digest_mix_vec3(sc_digest *d, sc_vec3 v) {
    sc_digest_mix(d, v.x);
    sc_digest_mix(d, v.y);
    sc_digest_mix(d, v.z);
}
/// Lowercase hexadecimal without leading zeros, like String(value, radix: 16); out holds at least 17 bytes.
void sc_digest_hex(const sc_digest *d, char out[17]);

// MARK: Text

/// Formats 60 Hz ticks as mm:ss.cc; out holds at least 32 bytes.
void sc_text_clock(int tick, char *out, size_t size);
/// A signed decimal with a fixed number of places: "+1.5", "-0.25", "0.0" (TextFormat.fmt).
void sc_text_fmt(double value, int places, char *out, size_t size);
/// Rounding here affects text placement only, never replay state.
int sc_text_round(double value);
static inline double sc_text_degrees(sc_fixed turns) { return sc_fixed_to_double(turns) * 360.0; }

/// A grid of characters joined by newlines (TextGrid).
typedef struct sc_text_grid {
    int cols, rows;
    char *cells;
} sc_text_grid;

void sc_text_grid_init(sc_text_grid *g, int cols, int rows);
void sc_text_grid_free(sc_text_grid *g);
void sc_text_grid_put(sc_text_grid *g, char c, int row, int col);
/// A newly allocated string; the caller frees it.
char *sc_text_grid_text(const sc_text_grid *g);

#ifdef __cplusplus
}
#endif

#endif
