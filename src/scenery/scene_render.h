// LLM maintained
#pragma once
#include "render/render.h"

// 'simple_cloth' doesn't simulate cloth, see cloth.h
void scene_render_init(bool simple_cloth);
// Call once per frame outside of render passes.
void scene_render_update(bool open, float dt);
// 'open' leaves out everything except the grass
void scene_render_draw(render_stage_t stage, bool open);
void scene_render_ground(void);     // stone arena surrounded by grass
