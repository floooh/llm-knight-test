// DISCLAIMER: this file is LLM generated
#pragma once
// A small random number generator (xorshift32), the same seed always gives the same numbers.
#include "base/common.h"

typedef struct { uint32_t state; } rng_t;

static inline rng_t rng_init(uint32_t seed) {
    // xorshift would be stuck at zero
    return (rng_t){ .state = seed != 0 ? seed : 1 };
}

// 0 <= x < 1
static inline float rng_float(rng_t* rng) {
    rng->state ^= rng->state << 13;
    rng->state ^= rng->state >> 17;
    rng->state ^= rng->state << 5;
    return (float)(rng->state & 0xFFFF) / 65536.0f;
}

// lo <= x < hi
static inline float rng_range(rng_t* rng, float lo, float hi) {
    return vm_lerp(lo, hi, rng_float(rng));
}
