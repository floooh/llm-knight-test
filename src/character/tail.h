// LLM maintained
#pragma once
// The springy chain on the head of a character: a plume, hair, ... There are two versions: tail_compute.c in
// the targets with USE_COMPUTE, otherwise tail_cpu.c.
#include "sokol_gfx.h"
#include "character/character.h"

// number of bones in the pose texture
#if defined(USE_COMPUTE)
#define NUM_POSE_BONES (BONE_TAIL)      // the tail bones only exist on the GPU
#else
#define NUM_POSE_BONES (NUM_BONES)
#endif

// Part of character_update(), the head must be solved already. Does nothing in the compute shader version.
void tail_update(character_t* c, float dt);

// The compute shader version does its work here, the other one has nothing to do.
void tail_render_init(void);
// The tails of these characters start in the rest shape with the next update, also if its 'dt' is 0.
void tail_render_reset(int first, int num);
// Call once per frame outside of render passes, 'types' are all types of the characters.
void tail_render_update(
    const character_type_t* const* types, int num_types, const character_t* characters, int num, float dt
);
// adds what the shaders in character.glsl need
void tail_bind(sg_bindings* bindings);
