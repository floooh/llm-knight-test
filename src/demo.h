// DISCLAIMER: this file is LLM generated
#pragma once
#include "knight.h"

// plays all the animations in an endless loop, start with a zero-initialized demo_t
typedef struct { int step; float time; } demo_t;

// starts somewhere in the loop, 't' is 0..1
demo_t demo_start_at(float t);

// the knight runs in circles around 'center', 'radius' scales the size of the circles
void demo_input(demo_t* demo, const knight_t* k, knight_input_t* in, vec3_t center, float radius, float face_yaw, float dt);
