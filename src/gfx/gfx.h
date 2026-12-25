// LLM maintained
#pragma once
// Draws the game: decides what is visible, and in which order everything is drawn.
#include "render/render.h"
#include "character/character.h"
#include "base/params.h"

// switches for everything that is drawn or computed on the GPU
typedef struct {
    bool cloth;             // only pauses the simulation
    bool shadows;
    bool meshes, outlines, ground, sky, trail, dust;
} gfx_params_t;

typedef struct {
    render_view_t view;
    int num_characters;        // 1: only the player, >1: the crowd
    look_t look;            // of the player
    float dt;               // simulation time since the last frame
} gfx_frame_t;

// after sg_setup(), 'simple_cloth' doesn't simulate cloth, see cloth.h
void gfx_init(bool simple_cloth);
// also draws the text which has been printed with sokol_debugtext.h, and the debug UI
void gfx_draw(const gfx_frame_t* frame);
void gfx_shutdown(void);

extern const params_desc_t gfx_params_desc;
const gfx_params_t* gfx_params(void);
void gfx_set_params(const gfx_params_t* params);
