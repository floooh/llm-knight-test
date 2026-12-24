// LLM maintained
#include <string.h>
#include "app/input.h"

static struct {
    bool keys[SAPP_MAX_KEYCODES];
    struct { int num; float x, y, spread; } touch;  // center and spread of all active touches
    struct { bool active; int num; float x, y, spread; } tap;
} state;

void input_held_keys(character_input_t* in, float cam_yaw) {
    const float x = (float)(state.keys[SAPP_KEYCODE_D] || state.keys[SAPP_KEYCODE_RIGHT])
        - (float)(state.keys[SAPP_KEYCODE_A] || state.keys[SAPP_KEYCODE_LEFT]);
    const float y = (float)(state.keys[SAPP_KEYCODE_W] || state.keys[SAPP_KEYCODE_UP])
        - (float)(state.keys[SAPP_KEYCODE_S] || state.keys[SAPP_KEYCODE_DOWN]);
    const vec3_t right = vec3(cosf(cam_yaw), 0, -sinf(cam_yaw)), fwd = vec3(-sinf(cam_yaw), 0, -cosf(cam_yaw));
    const vec3_t move = vm_add(vm_mul(right, x), vm_mul(fwd, y));
    in->move = vm_normalize(move);
    in->run = !state.keys[SAPP_KEYCODE_RIGHT_SHIFT];
    in->block = state.keys[SAPP_KEYCODE_L];
    in->face = false;
}

static void orbit(input_actions_t* act, float dx, float dy) {
    act->orbit.active = true;
    act->orbit.dx = dx;
    act->orbit.dy = dy;
}

static void zoom(input_actions_t* act, float scale) {
    act->zoom.active = true;
    act->zoom.scale = scale;
}

static void key_down(const sapp_event* ev, input_actions_t* act) {
    state.keys[ev->key_code] = true;
    if (ev->key_repeat) {
        return;
    }
    switch (ev->key_code) {
        case SAPP_KEYCODE_ESCAPE:
            act->quit = true;
            return;
        case SAPP_KEYCODE_H:
            act->toggle_help = true;
            return;
        case SAPP_KEYCODE_N:
            act->next_character = true;
            return;
        case SAPP_KEYCODE_X:
            act->next_item[0] = true;
            return;
        case SAPP_KEYCODE_G:
            act->next_item[1] = true;
            return;
        case SAPP_KEYCODE_B:
            act->next_item[2] = true;
            return;
        case SAPP_KEYCODE_M:
            act->toggle_crowd = true;
            return;
        case SAPP_KEYCODE_TAB:
            act->toggle_demo = true;
            return;
        case SAPP_KEYCODE_SPACE: act->jump = true; break;
        case SAPP_KEYCODE_LEFT_SHIFT:
        case SAPP_KEYCODE_J: act->attack = true; break;
        case SAPP_KEYCODE_K: act->spin = true; break;
        case SAPP_KEYCODE_C: act->cheer = true; break;
        case SAPP_KEYCODE_V: act->dance = true; break;
        default: break;
    }
    // any other key hands control over to the player
    act->take_over = true;
}

// drag to orbit, pinch to zoom, tap to switch the helmet, two-finger tap for the crowd,
// three-finger tap to switch the character
static void touch_event(const sapp_event* ev, input_actions_t* act) {
    const bool ended = ev->type == SAPP_EVENTTYPE_TOUCHES_ENDED || ev->type == SAPP_EVENTTYPE_TOUCHES_CANCELLED;
    int num = 0;
    float x = 0, y = 0, spread = 0;
    // in an 'ended' event, the changed touches are the ones that have just been lifted
    #define IS_ACTIVE(t) (!(ended && (t).changed))
    for (int i = 0; i < ev->num_touches; i++) {
        if (IS_ACTIVE(ev->touches[i])) {
            x += ev->touches[i].pos_x;
            y += ev->touches[i].pos_y;
            num++;
        }
    }
    if (num > 0) {
        x /= (float)num;
        y /= (float)num;
    }
    for (int i = 0; i < ev->num_touches; i++) {
        if (IS_ACTIVE(ev->touches[i])) {
            spread += hypotf(ev->touches[i].pos_x - x, ev->touches[i].pos_y - y);
        }
    }
    #undef IS_ACTIVE
    // only apply movement while the number of fingers stays the same, otherwise the center would jump
    if (ev->type == SAPP_EVENTTYPE_TOUCHES_MOVED && num == state.touch.num) {
        const float to_points = 1.0f / sapp_dpi_scale();
        orbit(act, (x - state.touch.x) * to_points, (y - state.touch.y) * to_points);
        if (num > 1 && spread > 1.0f) {
            zoom(act, state.touch.spread / spread);
        }
    }
    // in a tap the fingers hardly move, it ends when all fingers are lifted
    if (ev->type == SAPP_EVENTTYPE_TOUCHES_MOVED) {
        const float max_move = 10.0f * sapp_dpi_scale();
        if (hypotf(x - state.tap.x, y - state.tap.y) > max_move || fabsf(spread - state.tap.spread) > max_move) {
            state.tap.active = false;
        }
    } else {
        if (ev->type == SAPP_EVENTTYPE_TOUCHES_BEGAN && state.touch.num == 0) {
            state.tap.active = true;
            state.tap.num = 0;
        }
        if (ev->type == SAPP_EVENTTYPE_TOUCHES_CANCELLED) {
            state.tap.active = false;
        }
        if (num > state.tap.num) {
            state.tap.num = num;
        }
        state.tap.x = x;
        state.tap.y = y;
        state.tap.spread = spread;
        if (num == 0 && state.tap.active) {
            state.tap.active = false;
            if (state.tap.num == 1) {
                act->next_item[0] = true;
            }
            if (state.tap.num == 2) {
                act->toggle_crowd = true;
            }
            if (state.tap.num == 3) {
                act->next_character = true;
            }
        }
    }
    state.touch.num = num;
    state.touch.x = x;
    state.touch.y = y;
    state.touch.spread = spread;
}

void input_cancel_touch(void) {
    state.touch.num = 0;
    state.tap.active = false;
}

input_actions_t input_event(const sapp_event* ev) {
    input_actions_t act = { 0 };
    switch (ev->type) {
        case SAPP_EVENTTYPE_KEY_DOWN: key_down(ev, &act); break;
        case SAPP_EVENTTYPE_KEY_UP: state.keys[ev->key_code] = false; break;
        case SAPP_EVENTTYPE_UNFOCUSED: memset(state.keys, 0, sizeof(state.keys)); break;
        case SAPP_EVENTTYPE_MOUSE_MOVE:
            if (ev->modifiers & (SAPP_MODIFIER_LMB | SAPP_MODIFIER_RMB)) {
                orbit(&act, ev->mouse_dx, ev->mouse_dy);
            }
            break;
        case SAPP_EVENTTYPE_MOUSE_SCROLL: zoom(&act, 1.0f - ev->scroll_y * 0.02f); break;
        case SAPP_EVENTTYPE_TOUCHES_BEGAN:
        case SAPP_EVENTTYPE_TOUCHES_MOVED:
        case SAPP_EVENTTYPE_TOUCHES_ENDED:
        case SAPP_EVENTTYPE_TOUCHES_CANCELLED: touch_event(ev, &act); break;
        default: break;
    }
    return act;
}
