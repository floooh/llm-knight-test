// LLM maintained
#pragma once
// Draws many characters with instanced rendering, including their cloth and the weapon trail.
#include "render/render.h"
#include "character/character.h"

typedef struct {
    int index;
    int lod;                    // level of detail, 0 is the best
    look_t look;
} visible_character_t;

typedef struct {
    const character_t* characters;  // the first one has a weapon trail
    int num_characters;
    const visible_character_t* visible;
    int num_visible;
    float dt;                   // simulation time since the last frame
    float cloth_dt;             // 0: the cloth is paused
} character_frame_t;

// 'types' are all types which can be drawn, 'simple_cloth' doesn't simulate the cloth, see cloth.h
void character_render_init(const character_type_t* const* types, int num_types, bool simple_cloth);
// Rebuilds the meshes, call after character_update_shape() and outside of render passes.
void character_render_update_shape(const character_type_t* type);
// The cloth and tails of these characters start in the rest shape, for example after moving them somewhere else.
void character_render_reset(int first, int num);
// Uploads everything the shaders need to know, call once per frame outside of render passes.
void character_render_update(const character_frame_t* frame);
void character_render_draw(render_stage_t stage);
void character_render_trail(void);
