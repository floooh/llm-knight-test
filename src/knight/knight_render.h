// LLM maintained
#pragma once
// Draws many knights with instanced rendering, including their capes and the sword trail.
#include "render/render.h"
#include "knight/knight.h"

// per-instance vertex data
typedef struct {
    float knight;               // index
    float tint[3];              // color of tabard and shield (linear)
} knight_instance_t;

// instances with the same helmet and level of detail
typedef struct {
    helmet_t helmet;
    int lod;
    int first, num;
} knight_batch_t;

typedef struct {
    const knight_t* knights;    // the first one has a sword trail
    int num_knights;
    const knight_instance_t* instances;
    int num_instances;
    float dt;                   // simulation time since the last frame
} knight_frame_t;

void knight_render_init(void);
// Uploads everything the shaders need to know, call once per frame outside of render passes.
void knight_render_update(const knight_frame_t* frame);
void knight_render_draw(render_stage_t stage, const knight_batch_t* batches, int num);
void knight_render_trail(void);
