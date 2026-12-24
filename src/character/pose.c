// LLM maintained
#include <assert.h>
#include <stddef.h>
#include "procgen/mesh.h"
#include "character/pose.h"

#define NUM_POSE_FLOATS ((int)(sizeof(pose_t) / sizeof(float)))
#define NUM_LOWER_FLOATS ((int)(offsetof(pose_t, chest_rot) / sizeof(float)))

static void mix(pose_t* dst, const pose_t* a, const pose_t* b, float t, int num) {
    const float* fa = (const float*)a;
    const float* fb = (const float*)b;
    float* fd = (float*)dst;
    for (int i = 0; i < num; i++) {
        fd[i] = vm_lerp(fa[i], fb[i], t);
    }
}

pose_t pose_mix(const pose_t* a, const pose_t* b, float t) {
    pose_t res;
    mix(&res, a, b, t, NUM_POSE_FLOATS);
    return res;
}

pose_t pose_mix_legs(const pose_t* a, const pose_t* legs, float t) {
    pose_t res = *a;
    mix(&res, a, legs, t, NUM_LOWER_FLOATS);
    res.spin = a->spin;
    return res;
}

void crossfade_start(crossfade_t* fade, const pose_t* current, float duration) {
    *fade = (crossfade_t){ .from = *current, .duration = fmaxf(duration, 0.01f) };
    // don't unwind all the turns of the last animation
    fade->from.spin = wrap_angle(fade->from.spin);
}

pose_t crossfade_update(crossfade_t* fade, const pose_t* target, float dt) {
    fade->time += dt;
    return pose_mix(&fade->from, target, vm_smoothstep(0.0f, 1.0f, fade->time / fade->duration));
}

void clip_key(clip_t* clip, float t, pose_t pose) {
    assert(clip->num_keys < MAX_KEYS);
    clip->keys[clip->num_keys].t = t;
    clip->keys[clip->num_keys++].p = pose;
}

pose_t clip_sample(const clip_t* clip, float t) {
    pose_t res;
    for (int i = 0; i < NUM_POSE_FLOATS; i++) {
        knot_t knots[MAX_KEYS];
        for (int k = 0; k < clip->num_keys; k++) {
            knots[k] = (knot_t){ clip->keys[k].t, ((const float*)&clip->keys[k].p)[i] };
        }
        ((float*)&res)[i] = curve(knots, clip->num_keys, t);
    }
    return res;
}
