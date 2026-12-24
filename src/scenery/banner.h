// LLM maintained
#pragma once
// Heraldic banners around the arena, the cloth hangs from a crossbar.
#include "render/render.h"

// 'simple' doesn't simulate the cloth, see cloth.h
void banner_init(bool simple);
// Call once per frame outside of render passes.
void banner_update(float dt);
void banner_draw(render_stage_t stage);     // not for STAGE_GROUND_SHADOW
