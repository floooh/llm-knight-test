// LLM maintained
#include "dbgui/dbgui.h"
#include "render/render.h"
#include "character/character_render.h"
#include "game/cast.h"
#include "gfx/gfx.h"
#include "app/debug_windows.h"

// on the webpage, there are buttons in the lower right corner
#define BOTTOM (0.92f)
#define MAX_ITEMS (8)           // in a combo box
#define SHUFFLE_TIME (0.5f)

static struct {
    bool renderer;      // is the window open?
    struct { bool active; float time_left; rng_t rng; } shuffle;
} state;

// relative to the app window, the windows take the whole width on phones
static float window_width(void) {
    return fminf(340.0f * sapp_dpi_scale() / sapp_widthf(), 1.0f);
}

static void draw_renderer(void) {
    const bool visible = dbgui_begin_window(&(dbgui_window_t){
        .title = "Renderer",
        .open = &state.renderer,
        .y = BOTTOM,
        .width = window_width(),
        .height = 0.50f,
    });
    if (visible) {
        gfx_params_t gfx = *gfx_params();
        render_params_t render = *render_params();
        const bool reset = dbgui_button("Reset");
        if (reset) {
            params_reset(&gfx_params_desc, &gfx);
            params_reset(&render_params_desc, &render);
        }
        if (dbgui_params(&gfx_params_desc, &gfx) || reset) {
            gfx_set_params(&gfx);
        }
        if (dbgui_params(&render_params_desc, &render) || reset) {
            render_set_params(&render);
        }
    }
    dbgui_end_window();
}

// center of the largest area on one of the four sides of a window
static vec2_t free_center(dbgui_rect_t r) {
    const dbgui_rect_t sides[] = {
        { 0, 0, r.x0, 1 },
        { r.x1, 0, 1, 1 },
        { 0, 0, 1, r.y0 },
        { 0, r.y1, 1, 1 },
    };
    dbgui_rect_t best = { 0, 0, 1, 1 };
    float max_area = 0;
    for (int i = 0; i < COUNTOF(sides); i++) {
        const float w = sides[i].x1 - sides[i].x0, h = sides[i].y1 - sides[i].y0;
        if (w > 0 && h > 0 && w * h > max_area) {
            max_area = w * h;
            best = sides[i];
        }
    }
    return vec2(vm_clamp(best.x0 + best.x1 - 1.0f, -0.8f, 0.8f), vm_clamp(1.0f - best.y0 - best.y1, -0.8f, 0.8f));
}

static void update_shape(const character_type_t* type) {
    character_update_shape(type);
    character_render_update_shape(type);
}

// switches to another random look of the same character from time to time
static void update_shuffle(const character_type_t* type, look_t* look) {
    state.shuffle.time_left -= (float)sapp_frame_duration();
    if (!state.shuffle.active || state.shuffle.time_left > 0) {
        return;
    }
    state.shuffle.time_left = SHUFFLE_TIME;
    rng_t* rng = &state.shuffle.rng;
    for (int i = 0; i < MAX_SLOTS; i++) {
        look->items[i] = (int)(rng_float(rng) * (float)type->slots[i].num_items);
    }
    params_randomize(type->params_desc, type->params, rng);
    update_shape(type);
}

static void draw_designer_buttons(const character_type_t* type) {
    if (dbgui_button("Reset")) {
        state.shuffle.active = false;
        params_reset(type->params_desc, type->params);
        update_shape(type);
    }
    dbgui_same_line();
    if (dbgui_button(state.shuffle.active ? "Stop Shuffle" : "Random Shuffle")) {
        state.shuffle.active = !state.shuffle.active;
        state.shuffle.time_left = 0;
        state.shuffle.rng = rng_init((uint32_t)sapp_frame_count());
    }
}

static vec2_t draw_designer(const debug_windows_t* desc) {
    update_shuffle(cast_types[*desc->character], &desc->looks[*desc->character]);
    // next to the character, or below it on phones
    const bool portrait = sapp_width() < sapp_height();
    const bool visible = dbgui_begin_window(&(dbgui_window_t){
        .title = "Character Designer",
        .open = desc->designer,
        .x = 1.0f,
        .y = portrait ? BOTTOM : 0.0f,
        .width = window_width(),
        .height = portrait ? 0.42f : BOTTOM,
    });
    if (visible) {
        draw_designer_buttons(cast_types[*desc->character]);
        const char* names[MAX_ITEMS];
        for (int i = 0; i < NUM_CAST; i++) {
            names[i] = cast_types[i]->name.name;
        }
        dbgui_combo("Character", desc->character, names, NUM_CAST);
        const character_type_t* type = cast_types[*desc->character];
        for (int s = 0; s < MAX_SLOTS; s++) {
            const slot_t* slot = &type->slots[s];
            for (int i = 0; i < slot->num_items; i++) {
                names[i] = slot->items[i].name;
            }
            dbgui_combo(slot->name.name, &desc->looks[*desc->character].items[s], names, slot->num_items);
        }
        if (dbgui_params(type->params_desc, type->params)) {
            update_shape(type);
        }
    }
    const vec2_t center = free_center(dbgui_window_rect());
    dbgui_end_window();
    return center;
}

vec2_t debug_windows_draw(const debug_windows_t* desc) {
    const dbgui_menu_item_t items[] = {
        { "Renderer", &state.renderer },
        { "Character Designer", desc->designer },
        { "Help", desc->help },
    };
    dbgui_menu("Windows", items, COUNTOF(items));
    if (state.renderer) {
        draw_renderer();
    }
    if (!*desc->designer) {
        state.shuffle.active = false;
        return vec2(0, 0);
    }
    return draw_designer(desc);
}
