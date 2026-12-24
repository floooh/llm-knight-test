// LLM maintained
#pragma once
// Builds the skinned meshes of the knight in the rest pose (facing +Z), with the current parameters.
#include "procgen/mesh.h"
#include "knight/knight.h"

void knight_body_build(mesh_t* m);                          // knight_mesh.c
void knight_helmet_build(mesh_t* m, helmet_t helmet);       // helmets.c
void knight_weapon_build(mesh_t* m, weapon_t weapon);       // weapons.c
void knight_shield_build(mesh_t* m, shield_t shield);       // shields.c
