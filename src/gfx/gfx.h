// LLM maintained
#pragma once
// Draws the game: decides what is visible, and in which order everything is drawn.
#include "render/render.h"
#include "knight/knight.h"

typedef struct {
    render_view_t view;
    int num_knights;        // 1: only the player, >1: the crowd
    helmet_t helmet;
    float dt;               // simulation time since the last frame
} gfx_frame_t;

// after sg_setup(), 'simple_cloth' doesn't simulate cloth, see cloth.h
void gfx_init(bool simple_cloth);
// also draws the text which has been printed with sokol_debugtext.h, and the debug UI
void gfx_draw(const gfx_frame_t* frame);
void gfx_shutdown(void);
