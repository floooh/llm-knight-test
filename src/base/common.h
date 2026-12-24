// LLM maintained
#pragma once
// vecmath.h with type-generic functions, and a few helpers which are missing there
// (row-vector convention: a*b means 'first a, then b')
//
// NOTE: each nesting level of the vm_*() macros makes the expanded code up to 14x bigger. Don't
// nest them deeper than two levels, use local variables instead.
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#define VECMATH_GENERICS
#include "vecmath.h"

#define COUNTOF(a) ((int)(sizeof(a) / sizeof((a)[0])))

// a + b * s
static inline vec3_t mad3(vec3_t a, vec3_t b, float s) {
    return vec3(a.x + b.x * s, a.y + b.y * s, a.z + b.z * s);
}

// framerate-independent exponential approach
static inline float dampf(float rate, float dt) {
    return 1.0f - expf(-rate * dt);
}

// for loops with 'num' steps: from 0 to 1, including both ends
static inline float step01(int i, int num) {
    return (float)i / (float)(num - 1);
}

// for loops with 'num' steps: once around the circle, without repeating the start
static inline float step_angle(int i, int num) {
    return 2.0f * VECMATH_PI * (float)i / (float)num;
}

// to -PI..PI
static inline float wrap_angle(float a) {
    return remainderf(a, 2.0f * VECMATH_PI);
}

// from 0xRRGGBB
static inline vec3_t srgb_to_linear(uint32_t rgb) {
    const vec3_t c = vec3((float)((rgb >> 16) & 0xFF), (float)((rgb >> 8) & 0xFF), (float)(rgb & 0xFF));
    return vec3(powf(c.x / 255.0f, 2.2f), powf(c.y / 255.0f, 2.2f), powf(c.z / 255.0f, 2.2f));
}

static inline mat44_t frame44(vec3_t x, vec3_t y, vec3_t z, vec3_t p) {
    return (mat44_t){
        .x = { x.x, x.y, x.z, 0.0f },
        .y = { y.x, y.y, y.z, 0.0f },
        .z = { z.x, z.y, z.z, 0.0f },
        .w = { p.x, p.y, p.z, 1.0f },
    };
}

static inline mat44_t trans44(vec3_t p) {
    return mat44_translation(p.x, p.y, p.z);
}

// x: pitch, y: yaw, z: roll
// positive pitch: lean towards +Z, positive yaw: turn from +Z to +X, positive roll: lift the +X side
static inline mat44_t euler44(vec3_t r) {
    return mat44_rotation_yaw_pitch_roll(r.y, r.x, r.z);
}

// orthonormal frame with exact Y axis and a Z axis as close as possible to the hint
static inline mat44_t frame_yz44(vec3_t y, vec3_t zhint, vec3_t p) {
    y = vm_normalize(y);
    vec3_t x = vm_cross(y, zhint);
    if (vm_length(x) < 1e-4f) {
        x = vm_cross(y, vec3(0.01f, 0.1f, 1.0f));
    }
    x = vm_normalize(x);
    return frame44(x, y, vm_cross(x, y), p);
}
