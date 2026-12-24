// LLM maintained
#pragma once
// Renders the knights and the scenery.
#include "base/common.h"
#include "game/crowd.h"

typedef enum { HELMET_BUCKET, HELMET_ROUND } helmet_t;

typedef struct {
    vec3_t eye, right, up, fwd;
    float tan_x, tan_y;             // tan(fov/2)
    float dist;                     // distance from eye to center
    mat44_t view_proj;
} gfx_view_t;

typedef struct {
    gfx_view_t view;
    int num_knights;        // 1: only the player, >1: the crowd
    helmet_t helmet;
    float cape_dt;          // simulation time since the last frame
} gfx_frame_t;

void gfx_init(void);
// also draws the text which has been printed with sokol_debugtext.h
void gfx_draw(const gfx_frame_t* frame);
void gfx_shutdown(void);
