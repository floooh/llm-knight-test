// LLM maintained
#pragma once
// All the poses and animations of the knight.
#include "knight/knight.h"

void knight_moves_init(void);
const clip_t* knight_clip(action_t action);
pose_t knight_idle_pose(float time);
pose_t knight_gait_pose(const gait_t* gait);
// the pose of the current action, not for ACTION_NONE
pose_t knight_action_pose(const knight_t* k);
