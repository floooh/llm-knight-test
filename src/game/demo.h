// DISCLAIMER: this file is LLM generated
#pragma once
#include "knight/knight.h"

// plays all the animations in an endless loop, start with a zero-initialized demo_t
typedef struct { int step; float time; } demo_t;

// the knight runs in circles around the center of the arena
void demo_input(demo_t* demo, const knight_t* k, knight_input_t* in, float face_yaw, float dt);
