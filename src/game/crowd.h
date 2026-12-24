// LLM maintained
#pragma once
// All knights: the first one is controlled by the player, the others by a simple AI. Each knight
// is fully simulated on the CPU (except the cape) and gets its commands from a knight_input_t.
#include "knight/knight.h"

#define CROWD_RADIUS (46.0f)    // the knights stay inside

void crowd_init(int num);       // including the player
knight_t* crowd_knights(void);
const knight_look_t* crowd_looks(void);
// The first knight is also controlled by the AI if 'player_input' is 0, and the others
// are only updated if 'all' is true.
void crowd_update(const knight_input_t* player_input, bool all, float dt);
// Knights which are far away or not visible are only updated half as often.
void crowd_set_distant(int index, bool distant);
