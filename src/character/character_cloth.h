// LLM maintained
#pragma once
// Capes and banners on the backs of the characters, and how they collide with the body.
#include "sokol_gfx.h"
#include "character/character.h"

#define MAX_TYPES (4)

// 'simple' doesn't simulate the cloth, see cloth.h
void character_cloth_init(const character_type_t* const* types, int num, bool simple);
// call after character_update_shape()
void character_cloth_update_shape(int type);
// The cloth of these characters starts in the rest shape with the next update.
void character_cloth_reset(int first, int num);
// Call once per frame outside of render passes.
void character_cloth_update(const character_t* characters, int num, float dt);
// Each type has its own pieces of cloth, this is the one of a character.
int character_cloth_piece(int character);
// texture with the current positions
sg_view character_cloth_texture(int type);
