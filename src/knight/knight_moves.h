// LLM maintained
#pragma once
// All the poses and animations of the knight.
#include "character/character.h"

extern clip_t knight_clips[NUM_ACTIONS];

void knight_moves_init(void);
pose_t knight_idle_pose(float time);
pose_t knight_gait_pose(const gait_t* gait);
pose_t knight_action_pose(const character_t* k);
