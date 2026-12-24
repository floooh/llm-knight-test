// LLM maintained
#include "dbgui/dbgui.h"
#include "render/render.h"
#include "knight/knight_params.h"
#include "knight/knight_render.h"
#include "gfx/gfx.h"
#include "app/debug_windows.h"

// on the webpage, there are buttons in the lower right corner
#define BOTTOM (0.92f)

static struct {
    bool renderer;      // is the window open?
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
        if (dbgui_params(&gfx_params_desc, &gfx)) {
            gfx_set_params(&gfx);
        }
        render_params_t render = *render_params();
        if (dbgui_params(&render_params_desc, &render)) {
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

static vec2_t draw_designer(const debug_windows_t* desc) {
    static const char* helmets[NUM_HELMETS] = {
        [HELMET_BUCKET] = "Bucket",
        [HELMET_ROUND] = "Round",
        [HELMET_HOUND] = "Hound",
    };
    static const char* weapons[NUM_WEAPONS] = { [WEAPON_SWORD] = "Sword", [WEAPON_MORNING_STAR] = "Morning Star" };
    static const char* shields[NUM_SHIELDS] = { [SHIELD_HEATER] = "Heater", [SHIELD_ROUND] = "Round" };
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
        int helmet = desc->equipment->helmet, weapon = desc->equipment->weapon, shield = desc->equipment->shield;
        dbgui_combo("Helmet", &helmet, helmets, COUNTOF(helmets));
        dbgui_combo("Weapon", &weapon, weapons, COUNTOF(weapons));
        dbgui_combo("Shield", &shield, shields, COUNTOF(shields));
        *desc->equipment = (equipment_t){ .helmet = helmet, .weapon = weapon, .shield = shield };
        knight_params_t params = *knight_params();
        if (dbgui_params(&knight_params_desc, &params)) {
            knight_set_params(&params);
            knight_render_update_shape();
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
    return *desc->designer ? draw_designer(desc) : vec2(0, 0);
}
