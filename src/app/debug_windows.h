// LLM maintained
#pragma once
// Windows of the debug UI for the renderer and the character designer.
#include "base/common.h"
#include "knight/knight.h"

typedef struct {
    // the windows can be opened and closed from the outside too
    bool* help;
    bool* designer;
    equipment_t* equipment;     // of the player
} debug_windows_t;

// Call between dbgui_begin_frame() and dbgui_end_frame(). Returns the center of the area next to the character
// designer: (0,0) is the center of the screen, (1,1) is top right.
vec2_t debug_windows_draw(const debug_windows_t* desc);
