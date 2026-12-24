// DISCLAIMER: this file is LLM generated
#pragma once
// Renders the knights and the scenery.
#include "gfx/camera.h"
#include "game/crowd.h"

typedef enum { HELMET_BUCKET, HELMET_ROUND } helmet_t;

typedef struct {
    camera_view_t view;
    int num_knights;        // 1: only the player, >1: the crowd
    helmet_t helmet;
    float cape_dt;          // simulation time since the last frame
} gfx_frame_t;

void gfx_init(void);
// also draws the text which has been printed with sokol_debugtext.h
void gfx_draw(const gfx_frame_t* frame);
void gfx_shutdown(void);
