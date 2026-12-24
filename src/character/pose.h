// LLM maintained
#pragma once
// Poses for two-legged characters, and everything that's needed for blending them.
#include "base/common.h"

// An abstract pose, only made of floats so that it can be blended generically.
// Hands and feet are IK targets, whatever the hands hold is oriented by direction vectors.
typedef struct {
    // lower body
    vec3_t hips, hips_rot;      // offset from rest position, pitch/yaw/roll
    vec3_t foot_l, foot_r;      // offset of ankle from rest position in character space
    vec3_t foot_l_rot, foot_r_rot;
    float spin;                 // yaw of the entire character
    float squash;               // >0: stretch, <0: squash
    // upper body
    vec3_t chest_rot, head_rot;
    vec3_t hand_l, hand_r;      // relative to chest joint
    vec3_t aim_l, aim_r;        // direction of the things in the hands in chest space
    float eye_open, eye_angry;
    float look_x, look_y;
} pose_t;

pose_t pose_mix(const pose_t* a, const pose_t* b, float t);
// Only mixes the lower body, for walking during an upper body action. Keeps the spin of 'a'.
pose_t pose_mix_legs(const pose_t* a, const pose_t* legs, float t);

//=== crossfade: smoothly switches to another animation =======================
typedef struct {
    pose_t from;
    float time, duration;
} crossfade_t;

// starts with whatever is currently visible
void crossfade_start(crossfade_t* fade, const pose_t* current, float duration);
pose_t crossfade_update(crossfade_t* fade, const pose_t* target, float dt);

//=== clips: keyframe animations ==============================================
#define MAX_KEYS (9)
#define MAX_STRIKES (2)

typedef struct {
    const char* name;
    float duration;
    float blend_in;             // cross-fade durations
    float blend_out;
    float legs_free;            // time after which locomotion may take over the legs again
    float combo_time;           // earliest time to chain into the next attack
    // attacks: the moments when the weapon hits something
    struct { float time, strength; } strikes[MAX_STRIKES];
    float impact;               // dust and camera shake when it hits
    struct { float start, end, speed; } dash;   // moves forward
    int num_keys;               // 0: the poses are computed somewhere else
    struct { float t; pose_t p; } keys[MAX_KEYS];
} clip_t;

// the keys must be added in the right order
void clip_key(clip_t* clip, float t, pose_t pose);
pose_t clip_sample(const clip_t* clip, float t);
