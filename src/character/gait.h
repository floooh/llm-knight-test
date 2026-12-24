// LLM maintained
#pragma once
// Walking and running, the steps have the right length for the short legs of our characters.
#include "character/pose.h"

typedef struct {
    float phase;            // 0..1, position in a cycle of two steps
    float moving, run;      // 0: standing..1: moving, 0: walking..1: running
} gait_t;

// Returns true when a foot hits the ground.
bool gait_update(gait_t* gait, float speed, float dt);
// Overwrites everything in a pose except for the hands and eyes.
void gait_pose(pose_t* pose, const gait_t* gait);
