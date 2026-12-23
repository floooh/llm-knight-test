// DISCLAIMER: this file is LLM generated
#pragma once
// shared math shortcuts on top of vecmath.h (row-vector convention: a*b means 'first a, then b')
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include "vecmath.h"

#define PI 3.14159265f
#define COUNTOF(a) ((int)(sizeof(a) / sizeof((a)[0])))

static inline vec3_t v3(float x, float y, float z) { return (vec3_t){ x, y, z }; }
static inline vec3_t add3(vec3_t a, vec3_t b) { return v3(a.x+b.x, a.y+b.y, a.z+b.z); }
static inline vec3_t sub3(vec3_t a, vec3_t b) { return v3(a.x-b.x, a.y-b.y, a.z-b.z); }
static inline vec3_t mul3(vec3_t a, float s) { return v3(a.x*s, a.y*s, a.z*s); }
static inline vec3_t mad3(vec3_t a, vec3_t b, float s) { return v3(a.x+b.x*s, a.y+b.y*s, a.z+b.z*s); }
static inline float dot3(vec3_t a, vec3_t b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static inline float len3(vec3_t a) { return sqrtf(dot3(a, a)); }
static inline vec3_t cross3(vec3_t a, vec3_t b) { return v3(a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x); }
static inline vec3_t norm3(vec3_t a) { const float l = len3(a); return l > 1e-8f ? mul3(a, 1.0f/l) : a; }
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
static inline vec3_t mix3(vec3_t a, vec3_t b, float t) { return mad3(a, sub3(b, a), t); }
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float smoothf(float lo, float hi, float v) { const float t = clampf((v-lo)/(hi-lo), 0, 1); return t*t*(3.0f-2.0f*t); }
// framerate-independent exponential approach
static inline float dampf(float rate, float dt) { return 1.0f - expf(-rate * dt); }

static inline vec3_t row3(vec4_t v) { return v3(v.x, v.y, v.z); }
static inline mat44_t mul44(mat44_t a, mat44_t b) { return mat44_mul_mat44(a, b); }
static inline mat44_t frame44(vec3_t x, vec3_t y, vec3_t z, vec3_t p) {
    return (mat44_t){
        { x.x, x.y, x.z, 0 }, { y.x, y.y, y.z, 0 }, { z.x, z.y, z.z, 0 }, { p.x, p.y, p.z, 1 }
    };
}
static inline mat44_t trans44(vec3_t p) { return frame44(v3(1,0,0), v3(0,1,0), v3(0,0,1), p); }
static inline mat44_t scale44(float x, float y, float z) { return frame44(v3(x,0,0), v3(0,y,0), v3(0,0,z), v3(0,0,0)); }
// positive pitch: lean towards +Z, positive yaw: turn from +Z to +X, positive roll: lift the +X side
static inline mat44_t euler44(vec3_t r) {
    const float cx = cosf(r.x), sx = sinf(r.x), cy = cosf(r.y), sy = sinf(r.y), cz = cosf(r.z), sz = sinf(r.z);
    const vec3_t o = { 0, 0, 0 };
    const mat44_t rx = frame44(v3(1,0,0), v3(0,cx,sx), v3(0,-sx,cx), o);
    const mat44_t ry = frame44(v3(cy,0,-sy), v3(0,1,0), v3(sy,0,cy), o);
    const mat44_t rz = frame44(v3(cz,sz,0), v3(-sz,cz,0), v3(0,0,1), o);
    return mul44(mul44(rz, rx), ry);
}
static inline vec3_t dir44(mat44_t m, vec3_t v) {
    return v3(v.x*m.x.x + v.y*m.y.x + v.z*m.z.x, v.x*m.x.y + v.y*m.y.y + v.z*m.z.y, v.x*m.x.z + v.y*m.y.z + v.z*m.z.z);
}
static inline vec3_t point44(mat44_t m, vec3_t v) { return add3(dir44(m, v), row3(m.w)); }
// orthonormal frame with exact Y axis and a Z axis as close as possible to the hint
static inline mat44_t frame_yz44(vec3_t y, vec3_t zhint, vec3_t p) {
    y = norm3(y);
    vec3_t x = cross3(y, zhint);
    if (len3(x) < 1e-4f) { x = cross3(y, v3(0.01f, 0.1f, 1.0f)); }
    x = norm3(x);
    return frame44(x, y, cross3(x, y), p);
}
