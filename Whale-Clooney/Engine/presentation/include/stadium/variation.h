// Variation (Presentation/Variation.swift): every cosmetic choice StadiumKit makes from the seed (a person's variant,
// a companion's turn, a delivery's grip, a mark's place) without drawing from the game's random numbers.

#ifndef STADIUM_VARIATION_H
#define STADIUM_VARIATION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/// Variation.value: FNV-1a 64 over the role's UTF-8 bytes, 0x1F and the channel's, then SplitMix64's finalizer of
/// key ^ seed * 0x9E3779B97F4A7C15 ^ index * 0xD1B54A32D192ED03.
uint64_t sc_variation_value(int64_t seed, const char *role, int64_t index, const char *channel);
/// A value in 0..<1 (the top 53 bits).
double sc_variation_unit(int64_t seed, const char *role, int64_t index, const char *channel);
/// An index in 0..<n (n at least 1).
int sc_variation_pick(int n, int64_t seed, const char *role, int64_t index, const char *channel);

#ifdef __cplusplus
}
#endif

#endif
