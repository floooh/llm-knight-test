// LLM maintained
#pragma once
// Finds the visible knights and their level of detail.
#include "render/render.h"
#include "knight/knight_render.h"

typedef struct {
    visible_knight_t knights[MAX_KNIGHTS];
    int num;
} visible_knights_t;

// The player is always visible.
void cull_knights(visible_knights_t* out, const render_view_t* view, int num, const equipment_t* player_equipment);
