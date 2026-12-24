// LLM maintained
#pragma once
// Poses and animations of the zombie.
#include "character/character.h"

extern clip_t zombie_clips[NUM_ACTIONS];

void zombie_moves_init(void);
pose_t zombie_idle_pose(float t);
pose_t zombie_gait_pose(const gait_t* gait);
pose_t zombie_action_pose(const character_t* c);
