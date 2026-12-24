// LLM maintained
#pragma once
// Capes for all knights, the cloth is simulated on the GPU (see cape.glsl).
#include "sokol_gfx.h"
#include "procgen/mesh.h"
#include "knight/knight.h"

#define CAPE_COLS (16)
#define CAPE_ROWS (14)
#define CAPE_TILES_X (32)
#define CAPE_TILES_Y (16)       // enough for MAX_KNIGHTS

// one pixel in the RGBA32F textures for the poses and capes
typedef struct { float x, y, z, w; } texel_t;

// 'simple' doesn't simulate the cloth, this is the fallback when the GPU can't render to float textures
void cape_init(bool simple);
bool cape_is_simple(void);
// The capes of 'first' and all following knights start in the rest pose with the next update.
void cape_reset(int first);
// Call once per frame outside of render passes, after the poses have been written into the pose texture.
void cape_update(const knight_t* knights, int num, sg_view pose_tex, float dt);
// texture with the current positions
sg_view cape_texture(void);
void cape_mesh_build(mesh_t* m, int lod);
