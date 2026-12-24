// LLM maintained
#pragma once
// Finds the visible knights, and sorts them by helmet and level of detail.
#include "render/render.h"
#include "knight/knight_render.h"

typedef struct {
    knight_instance_t instances[MAX_KNIGHTS];
    int num_instances;
    knight_batch_t batches[1 + NUM_HELMETS * NUM_LODS];
    int num_batches;
} visible_knights_t;

// The first batch only has the player, who is always visible.
void cull_knights(visible_knights_t* out, const render_view_t* view, int num, helmet_t player_helmet);
