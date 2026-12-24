// LLM maintained
#pragma once
// Walking and running, the steps have the right length for the short legs of our characters.
#include "character/pose.h"

// how to walk or run, all rotations are amplitudes except for 'lean'
typedef struct {
    float stance;                       // part of the cycle where the foot is on the ground
    float travel;                       // length of a step while the foot is on the ground
    float lift;                         // of the swinging foot
    float foot_pitch;                   // 1: rolls from the heel to the toes, 0: flat
    float height;                       // of the hips, relative to standing
    float bob, sway;                    // vertical and sideways movement of the hips
    float squash;                       // relative to 'bob'
    struct { float lean, twist, roll; } hips, chest, head;
} gait_params_t;

typedef struct {
    gait_params_t walk, run;
    float run_start, run_full;          // the speeds between walking and running
    float nod;                          // of the head
} gait_style_t;

typedef struct {
    float phase;            // 0..1, position in a cycle of two steps
    float moving, run;      // 0: standing..1: moving, 0: walking..1: running
} gait_t;

// Returns true when a foot hits the ground.
bool gait_update(gait_t* gait, const gait_style_t* style, float speed, float dt);
// Overwrites everything in a pose except for the hands and eyes.
void gait_pose(pose_t* pose, const gait_style_t* style, const gait_t* gait);
