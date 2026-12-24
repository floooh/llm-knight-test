// LLM maintained
#pragma once
// A two-legged character with a weapon: actions, movement and secondary motion. What makes a knight
// different from other characters is described by its character_type_t.
#include "base/common.h"
#include "base/params.h"
#include "base/rng.h"
#include "procgen/mesh.h"
#include "character/gait.h"
#include "character/pose.h"
#include "character/clearance.h"
#include "character/shape.h"
#include "character/skeleton.h"

#define MAX_CHARACTERS (512)
#define NUM_PUFFS (14)
#define TRAIL_SAMPLES (12)

// all types have the same bones, so that they can share a pose texture
enum {
    BONE_SHOULDER_ARMOUR = NUM_BODY_BONES, BONE_SHOULDER_ARMOUR_R,
    BONE_PROP,                  // up to the character type, modelled around its own origin
    BONE_TAIL,
    BONE_PUFF = BONE_TAIL + NUM_TAIL,
    NUM_BONES = BONE_PUFF + NUM_PUFFS,
};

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
    ACTION_FALL,        // gets knocked down and stands up again
    NUM_ACTIONS,
} action_t;

//=== looks: this doesn't change what a character does ========================
#define MAX_SLOTS (3)

typedef struct {
    const char* arg;            // name of the command line arg, or its value
    const char* name;           // for the UI
} item_name_t;

// one kind of equipment, the characters have exactly one of the items
typedef struct {
    item_name_t name;
    const item_name_t* items;
    int num_items;
} slot_t;

typedef struct {
    int items[MAX_SLOTS];
    uint32_t color;             // of the tinted parts, 0: the regular color of this type
} look_t;

//=== character types =========================================================
typedef struct character_t character_t;

typedef struct {
    float walk_speed, run_speed;
    float acceleration, turn_rate;      // damping factors
    float jump_speed, gravity;
    float lean;                         // into turns
} movement_t;

// from the root to the tip of the tail
typedef struct {
    float stiffness[2], damping[2];
} tail_physics_t;

// A piece of cloth on the back, its first row is attached to a bone.
typedef struct {
    int cols, rows;
    float wind;                         // see cloth.h
    bool attach_side;
    int slot, item;                     // only visible with this item (slot -1: always)
    int bone;
    void (*rest)(vec3_t* points);       // writes rows * cols points
    void (*build)(mesh_t* m, int lod);
} character_cloth_t;

// with the default proportions, for the collision with the cloth
typedef struct {
    float torso, hips, head, leg, shin;
} body_radius_t;

typedef struct {
    item_name_t name;
    slot_t slots[MAX_SLOTS];
    float radius;                       // of the bounding sphere with the default proportions

    // The current proportions and colors, call character_update_shape() after changing them.
    void* params;
    const params_desc_t* params_desc;
    const sizes_t* sizes;               // these are part of the params
    const uint32_t* tint;
    const rest_shape_t* rest;
    shape_t* shape;                     // computed from the sizes

    // animation, aim_r is the direction of the weapon in all poses
    movement_t movement;
    gait_style_t gait;
    tail_physics_t tail;
    float trail_from, trail_to;         // part of the weapon which has a trail
    const clip_t* clips;                // for all actions
    void (*init_clips)(void);
    pose_t (*idle_pose)(float time);
    pose_t (*gait_pose)(const gait_t* gait);
    pose_t (*action_pose)(const character_t* c);    // not for ACTION_NONE
    const clearance_t* clearance;       // optional
    // Sets the frames of the left hand and the prop, everything else is already solved.
    void (*solve_props)(mat44_t* frames, const pose_t* pose);

    // meshes, built with the current params
    void (*build_body)(mesh_t* m);
    void (*build_item)(mesh_t* m, int slot, int item);
    character_cloth_t cloth;
    body_radius_t body_radius;
} character_type_t;

// must be called once per type before using it
void character_type_init(const character_type_t* type);
// The characters change with their next update, the meshes with character_render_update_shape().
void character_update_shape(const character_type_t* type);
// picks a random item for each slot, the color stays the same
void character_randomize_items(const character_type_t* type, look_t* look, rng_t* rng);

//=== characters ==============================================================
typedef struct {
    vec3_t move;                // desired movement direction in world space, length 0..1
    bool run;
    bool jump, attack, spin, cheer, dance;  // edge-triggered
    bool block;                 // held
    bool face;                  // turn towards face_yaw while standing
    float face_yaw;
} character_input_t;

struct character_t {
    const character_type_t* type;
    float max_radius;           // stays inside this distance from the world origin
    // locomotion
    vec3_t pos, vel;
    float yaw, yaw_vel, time;
    gait_t gait;
    // animation state
    action_t action;
    float action_time;
    bool combo_queued;
    float strike;               // strength of an attack at the moment when the weapon hits, otherwise 0
    int hits;                   // number of hits taken since the last fall
    pose_t pose;
    crossfade_t fade;
    float blink_timer;
    float shake;                // camera shake, set by impacts
    // skeleton
    mat44_t frames[NUM_BONES];  // world space bone frames
    mat44_t skin[NUM_BONES];
    // secondary motion
    struct { vec3_t p[NUM_TAIL + 1], v[NUM_TAIL + 1]; } tail;
    struct { vec3_t p, v; float age, life, size; } puffs[NUM_PUFFS];
    int next_puff;
    struct { vec3_t base, tip; float alpha; } trail[TRAIL_SAMPLES];
    vec3_t prev_tip;
    bool sim_valid;
    rng_t rng;
};

// 'seed' makes the small random details different for each character
void character_init(character_t* c, const character_type_t* type, vec3_t pos, float yaw, uint32_t seed);
void character_update(character_t* c, const character_input_t* in, float dt);
// Gets hit by an attack which comes from 'from', returns false if the character wasn't hurt.
bool character_hit(character_t* c, vec3_t from, float strength);
bool character_is_attacking(const character_t* c);
const char* character_state_name(const character_t* c);
