// LLM maintained
#pragma once
// Translates keyboard, mouse and touch events into actions, doesn't know what the actions do.
#include "sokol_app.h"
#include "knight/knight.h"

// what a single event has triggered
typedef struct {
    bool quit;
    bool toggle_help, toggle_demo, toggle_crowd;
    bool switch_helmet, switch_weapon, switch_shield;
    bool take_over;         // the player wants to control the knight
    bool jump, attack, spin, cheer, dance;
    struct { bool active; float dx, dy; } orbit;
    struct { bool active; float scale; } zoom;
} input_actions_t;

input_actions_t input_event(const sapp_event* ev);
// forget the current touches, when they are used by something else
void input_cancel_touch(void);
// Writes the state of the movement and block keys, relative to the camera direction.
void input_held_keys(knight_input_t* in, float cam_yaw);
