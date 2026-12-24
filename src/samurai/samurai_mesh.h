// LLM maintained
#pragma once
// Builds the skinned meshes of the samurai in the rest pose, with the current parameters.
#include "samurai/samurai_parts.h"

void samurai_body_build(mesh_t* m);                             // samurai_mesh.c
void samurai_headgear_build(mesh_t* m, headgear_t headgear);    // headgear.c
void samurai_weapon_build(mesh_t* m, weapon_t weapon);          // armoury.c
void samurai_back_build(mesh_t* m, back_t back);                // armoury.c
