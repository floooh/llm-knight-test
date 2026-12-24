// LLM maintained
#pragma once
#include "base/common.h"
#include "base/rng.h"

#define MAX_KNIGHTS (512)
#define NUM_PUFFS (14)
#define NUM_PLUME (4)
#define TRAIL_SAMPLES (12)

enum {
    BONE_WORLD,     // always identity, only used in static scenery
    BONE_HIPS,
    BONE_CHEST,
    BONE_HEAD,
    // paired bones: left (+X) first, then right (-X)
    BONE_ARM, BONE_ARM_R,
    BONE_PAULDRON, BONE_PAULDRON_R,
    BONE_FOREARM, BONE_FOREARM_R,
    BONE_HAND, BONE_HAND_R,
    BONE_LEG, BONE_LEG_R,
    BONE_SHIN, BONE_SHIN_R,
    BONE_FOOT, BONE_FOOT_R,
    BONE_EYE, BONE_EYE_R,
    BONE_SHIELD,
    BONE_PLUME,
    BONE_PUFF = BONE_PLUME + NUM_PLUME,
    NUM_BONES = BONE_PUFF + NUM_PUFFS,
};

// Joint positions in the rest pose (left side for paired bones, mirror X for the right side).
// Hand and shield meshes are modelled around their own origin, and don't have a rest joint.
static const vec3_t joint_hips = { 0, 0.48f, 0 };
static const vec3_t joint_chest = { 0, 0.62f, 0 };
static const vec3_t joint_head = { 0, 0.97f, 0 };
static const vec3_t joint_arm = { 0.27f, 0.87f, 0 };
static const vec3_t joint_elbow = { 0.27f, 0.68f, 0 };
static const vec3_t joint_wrist = { 0.27f, 0.50f, 0 };
static const vec3_t joint_leg = { 0.125f, 0.47f, 0 };
static const vec3_t joint_knee = { 0.125f, 0.29f, 0 };
static const vec3_t joint_ankle = { 0.125f, 0.10f, 0 };
static const vec3_t joint_eye = { 0.125f, 1.255f, 0.385f };
static const vec3_t joint_plume[NUM_PLUME + 1] = {
    { 0, 1.67f, -0.03f }, { 0, 1.83f, -0.08f }, { 0, 1.92f, -0.21f }, { 0, 1.88f, -0.37f }, { 0, 1.74f, -0.49f },
};

typedef enum { HELMET_BUCKET, HELMET_ROUND, NUM_HELMETS } helmet_t;

typedef struct {
    helmet_t helmet;
    float tint[3];      // color of tabard and shield (linear)
} knight_look_t;

typedef enum {
    ACTION_NONE,
    ACTION_SLASH,
    ACTION_BACKHAND,
    ACTION_SMASH,
    ACTION_SPIN,
    ACTION_CHEER,
    ACTION_DANCE,
    ACTION_BLOCK,
    ACTION_CROUCH,      // jump anticipation
    ACTION_AIR,
    ACTION_LAND,
    ACTION_HIT,         // flinch
    ACTION_FALL,        // fall on the back and get up again
    NUM_ACTIONS,
} action_t;

// An abstract pose, only made of floats so that it can be blended generically.
// Hands and feet are IK targets, weapon and shield are oriented by direction vectors.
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
    vec3_t shield, blade;       // shield normal and blade direction in chest space
    float eye_open, eye_angry;
    float look_x, look_y;
} pose_t;

typedef struct {
    vec3_t move;                // desired movement direction in world space, length 0..1
    bool run;
    bool jump, attack, spin, cheer, dance;  // edge-triggered
    bool block;                 // held
    bool face;                  // turn towards face_yaw while standing
    float face_yaw;
} knight_input_t;

typedef struct {
    float max_radius;           // stays inside this distance from the world origin
    // locomotion
    vec3_t pos, vel;
    float yaw, yaw_vel, phase, time;
    // animation state
    action_t action;
    float action_time;
    bool combo_queued;
    float strike;               // strength of an attack at the moment when the weapon hits, otherwise 0
    int hits;                   // number of hits taken since the last fall
    pose_t pose, blend_from;
    float blend_time, blend_dur;
    float blink_timer;
    float shake;                // camera shake, set by impacts
    // skeleton
    mat44_t frames[NUM_BONES];  // world space bone frames
    mat44_t skin[NUM_BONES];
    // secondary motion
    struct { vec3_t p[NUM_PLUME + 1], v[NUM_PLUME + 1]; } plume;
    struct { vec3_t p, v; float age, life, size; } puffs[NUM_PUFFS];
    int next_puff;
    struct { vec3_t base, tip; float alpha; } trail[TRAIL_SAMPLES];
    vec3_t prev_tip;
    bool sim_valid;
    rng_t rng;
} knight_t;

// 'seed' makes the small random details different for each knight
void knight_init(knight_t* k, vec3_t pos, float yaw, uint32_t seed);
void knight_update(knight_t* k, const knight_input_t* in, float dt);
// Gets hit by an attack which comes from 'from', returns false if the knight wasn't hurt.
bool knight_hit(knight_t* k, vec3_t from, float strength);
const char* knight_state_name(const knight_t* k);
