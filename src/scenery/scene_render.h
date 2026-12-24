// LLM maintained
#pragma once
#include "render/render.h"

void scene_render_init(void);
// 'open' leaves out the rocks and trees
void scene_render_draw(render_stage_t stage, bool open);
void scene_render_ground(void);     // stone arena surrounded by grass
