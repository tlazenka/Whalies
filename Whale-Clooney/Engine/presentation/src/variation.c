// Variation (see stadium/variation.h), ported from Presentation/Variation.swift.

#include "stadium/variation.h"

uint64_t sc_variation_value(int64_t seed, const char *role, int64_t index, const char *channel) {
    uint64_t key = 0xcbf29ce484222325ULL;
    for (const unsigned char *c = (const unsigned char *)role; *c; c++) {
        key = (key ^ (uint64_t)*c) * 0x100000001b3ULL;
    }
    key = (key ^ 0x1F) * 0x100000001b3ULL;
    for (const unsigned char *c = (const unsigned char *)channel; *c; c++) {
        key = (key ^ (uint64_t)*c) * 0x100000001b3ULL;
    }
    uint64_t z = key ^ ((uint64_t)seed * 0x9E3779B97F4A7C15ULL) ^ ((uint64_t)index * 0xD1B54A32D192ED03ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

double sc_variation_unit(int64_t seed, const char *role, int64_t index, const char *channel) {
    return (double)(sc_variation_value(seed, role, index, channel) >> 11) / (double)(UINT64_C(1) << 53);
}

int sc_variation_pick(int n, int64_t seed, const char *role, int64_t index, const char *channel) {
    return (int)(sc_variation_value(seed, role, index, channel) % (uint64_t)(n > 1 ? n : 1));
}
