// LLM maintained
#pragma once
// Draws many knights with instanced rendering, including their capes and the weapon trail.
#include "render/render.h"
#include "knight/knight.h"

typedef struct {
    int index;
    int lod;                    // level of detail, 0 is the best
    equipment_t equipment;
    vec3_t tint;                // color of tabard and shield (linear)
} visible_knight_t;

typedef struct {
    const knight_t* knights;    // the first one has a weapon trail
    int num_knights;
    const visible_knight_t* visible;
    int num_visible;
    float dt;                   // simulation time since the last frame
} knight_frame_t;

void knight_render_init(void);
// Rebuilds the meshes, call after knight_set_params() and outside of render passes.
void knight_render_update_shape(void);
// Uploads everything the shaders need to know, call once per frame outside of render passes.
void knight_render_update(const knight_frame_t* frame);
void knight_render_draw(render_stage_t stage);
void knight_render_trail(void);
