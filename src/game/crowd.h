// LLM maintained
#pragma once
// All characters: the first one is controlled by the player, the others by a simple AI. Each one
// is fully simulated on the CPU (except the cloth) and gets its commands from a character_input_t.
#include "character/character.h"

#define CROWD_RADIUS (46.0f)    // the characters stay inside

void crowd_init(int num);       // including the player
character_t* crowd_characters(void);
const look_t* crowd_looks(void);
// The first character is also controlled by the AI if 'player_input' is 0, and the others
// are only updated if 'all' is true.
void crowd_update(const character_input_t* player_input, bool all, float dt);
// Characters which are far away or not visible are only updated half as often.
void crowd_set_distant(int index, bool distant);
