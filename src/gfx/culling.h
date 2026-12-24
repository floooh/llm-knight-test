// LLM maintained
#pragma once
// Finds the visible characters and their level of detail.
#include "render/render.h"
#include "character/character_render.h"

typedef struct {
    visible_character_t characters[MAX_CHARACTERS];
    int num;
} visible_characters_t;

// The player is always visible.
void cull_characters(visible_characters_t* out, const render_view_t* view, int num, const look_t* player_look);
