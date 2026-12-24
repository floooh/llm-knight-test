// LLM maintained
#pragma once
#include "character/character.h"

// plays all the animations in an endless loop, start with a zero-initialized demo_t
typedef struct { int step; float time; } demo_t;

// the character runs in circles around the center of the arena
void demo_input(demo_t* demo, const character_t* c, character_input_t* in, float face_yaw, float dt);
