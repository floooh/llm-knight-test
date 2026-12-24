// LLM maintained
#pragma once
// Proportions: the meshes of a character are built with its default proportions, and each part is then
// moved and scaled together with its joints.
#include "base/params.h"
#include "procgen/mesh.h"
#include "character/skeleton.h"

#define NUM_TAIL (4)            // segments of the springy chain on the head: a plume, hair, ...

// relative to the default proportions
typedef struct {
    float torso_width, torso_height, chest_width;
    float arm_length, arm_width, hand_size;
    float leg_length, leg_width, foot_size;
    float head_size, head_width, head_height;
    float eye_size, eye_distance;
    float tail, shoulder_armour;
    float weapon_length, weapon_width;
    float prop_width, prop_height;
    float cloth_length, cloth_width;
} sizes_t;

// How the meshes are modelled. This is the rest pose, facing +Z.
typedef struct {
    joints_t joints;
    float waist;                // height of the belt, the torso is scaled from here
    vec3_t tail[NUM_TAIL + 1];
    vec3_t weapon_base;         // where the blade starts, relative to the hand
} rest_shape_t;

// everything which is computed from the sizes
typedef struct {
    joints_t joints;
    vec3_t tail[NUM_TAIL + 1];
    // left side for paired parts
    deform_t torso, head, tail_deform, arm, shoulder_armour, hand, leg, foot, weapon, prop;
    vec3_t shoulder_offset;     // how far the shoulder has moved relative to the chest
    float hips_height, head_height;     // relative to the default
} shape_t;

#define DEFAULT_SIZES { \
    .torso_width = 1, .torso_height = 1, .chest_width = 1, \
    .arm_length = 1, .arm_width = 1, .hand_size = 1, \
    .leg_length = 1, .leg_width = 1, .foot_size = 1, \
    .head_size = 1, .head_width = 1, .head_height = 1, \
    .eye_size = 1, .eye_distance = 1, \
    .tail = 1, .shoulder_armour = 1, \
    .weapon_length = 1, .weapon_width = 1, \
    .prop_width = 1, .prop_height = 1, \
    .cloth_length = 1, .cloth_width = 1, \
}

shape_t shape_compute(const sizes_t* sizes, const rest_shape_t* rest);
// The poses are made for the default proportions, this adapts them to the current ones.
pose_t shape_adapt_pose(const shape_t* shape, const rest_shape_t* rest, const pose_t* pose);

// For the params_desc_t of a character, 'params_t' is a struct with a member 'sizes'.
#define SIZE_PARAM(params_t, member, lo, hi) \
    .type = PARAM_FLOAT, .offset = offsetof(params_t, sizes) + offsetof(sizes_t, member), .min = lo, .max = hi
#define BODY_SIZE_PARAMS(params_t) \
    { "Body", "Torso Width", SIZE_PARAM(params_t, torso_width, 0.7f, 1.8f) }, \
    { 0, "Torso Height", SIZE_PARAM(params_t, torso_height, 0.7f, 1.6f) }, \
    { 0, "Chest Width", SIZE_PARAM(params_t, chest_width, 0.6f, 1.6f) }, \
    { 0, "Arm Length", SIZE_PARAM(params_t, arm_length, 0.7f, 1.5f) }, \
    { 0, "Arm Width", SIZE_PARAM(params_t, arm_width, 0.6f, 1.6f) }, \
    { 0, "Hand Size", SIZE_PARAM(params_t, hand_size, 0.6f, 1.8f) }, \
    { 0, "Leg Length", SIZE_PARAM(params_t, leg_length, 0.6f, 1.8f) }, \
    { 0, "Leg Width", SIZE_PARAM(params_t, leg_width, 0.6f, 1.6f) }, \
    { 0, "Foot Size", SIZE_PARAM(params_t, foot_size, 0.7f, 1.6f) }, \
    { "Head", "Head Size", SIZE_PARAM(params_t, head_size, 0.6f, 1.6f) }, \
    { 0, "Head Width", SIZE_PARAM(params_t, head_width, 0.7f, 1.4f) }, \
    { 0, "Head Height", SIZE_PARAM(params_t, head_height, 0.7f, 1.4f) }, \
    { 0, "Eye Size", SIZE_PARAM(params_t, eye_size, 0.5f, 1.4f) }, \
    { 0, "Eye Distance", SIZE_PARAM(params_t, eye_distance, 0.7f, 1.3f) }
