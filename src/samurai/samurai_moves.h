// LLM maintained
#pragma once
// All the poses and animations of the samurai.
#include "character/character.h"

extern clip_t samurai_clips[NUM_ACTIONS];

void samurai_moves_init(void);
pose_t samurai_idle_pose(float time);
pose_t samurai_gait_pose(const gait_t* gait);
pose_t samurai_action_pose(const character_t* c);
