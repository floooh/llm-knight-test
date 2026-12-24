// LLM maintained
#pragma once
// The capes of all knights: their shape, and how they collide with the body.
#include "sokol_gfx.h"
#include "procgen/mesh.h"
#include "knight/knight.h"

#define CAPE_COLS (16)
#define CAPE_ROWS (14)

// 'simple' doesn't simulate the cloth, see cloth.h
void cape_init(bool simple);
// call after knight_set_params()
void cape_update_shape(void);
// The capes of 'first' and all following knights start in the rest shape with the next update.
void cape_reset(int first);
// Call once per frame outside of render passes.
void cape_update(const knight_t* knights, int num, float dt);
// texture with the current positions
sg_view cape_texture(void);
void cape_mesh_build(mesh_t* m, int lod);
