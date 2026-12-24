// LLM maintained
#include <stdarg.h>
#include <string.h>
#include "sokol_gfx.h"
#include "sokol_app.h"
#include "sokol_log.h"
#include "cimgui.h"
#include "sokol_imgui.h"
#include "sokol_gfx_imgui.h"
#include "sokol_app_imgui.h"
#include "dbgui/dbgui.h"

void dbgui_setup(void) {
    sappimgui_setup();
    sgimgui_setup(&(sgimgui_desc_t){ 0 });
    simgui_setup(&(simgui_desc_t){ .logger.func = slog_func });
    igGetIO()->ConfigFlags |= ImGuiConfigFlags_DockingEnable;
}

void dbgui_shutdown(void) {
    sgimgui_shutdown();
    sappimgui_shutdown();
    simgui_shutdown();
}

void dbgui_begin_frame(void) {
    simgui_new_frame(&(simgui_frame_desc_t){
        .width = sapp_width(),
        .height = sapp_height(),
        .delta_time = sapp_frame_duration(),
        .dpi_scale = sapp_dpi_scale(),
    });
    sappimgui_track_frame();
    if (igBeginMainMenuBar()) {
        if (igBeginMenu("Sokol")) {
            sgimgui_draw_menu("Gfx");
            sappimgui_draw_menu("App");
            igEndMenu();
        }
        igEndMainMenuBar();
    }
    // windows can be docked to the borders, the game stays visible in the center
    igDockSpaceOverViewportEx(0, 0, ImGuiDockNodeFlags_PassthruCentralNode, 0);
    sappimgui_draw();
    sgimgui_draw();
}

void dbgui_end_frame(void) {
    simgui_flush();
}

void dbgui_draw(void) {
    simgui_draw();
}

bool dbgui_text_panel(const char* title, bool* open, const char* fmt, ...) {
    // only the initial position, below the menu bar
    igSetNextWindowPos((ImVec2){ 10.0f, igGetFrameHeight() + 10.0f }, ImGuiCond_FirstUseEver);
    igSetNextWindowBgAlpha(0.75f);
    if (igBegin(title, open, ImGuiWindowFlags_AlwaysAutoResize)) {
        va_list args;
        va_start(args, fmt);
        igTextV(fmt, args);
        va_end(args);
    }
    igEnd();
    return true;
}

void dbgui_menu(const char* title, const dbgui_menu_item_t* items, int num) {
    // this continues the menu bar from dbgui_begin_frame()
    if (!igBeginMainMenuBar()) {
        return;
    }
    if (igBeginMenu(title)) {
        for (int i = 0; i < num; i++) {
            igMenuItemBoolPtr(items[i].label, 0, items[i].open, true);
        }
        igEndMenu();
    }
    igEndMainMenuBar();
}

bool dbgui_begin_window(const dbgui_window_t* desc) {
    // the work area is the app window without the menu bar
    const ImGuiViewport* vp = igGetMainViewport();
    const float border = 10.0f, w = vp->WorkSize.x - 2.0f * border, h = vp->WorkSize.y - 2.0f * border;
    const ImVec2 pos = { vp->WorkPos.x + border + desc->x * w, vp->WorkPos.y + border + desc->y * h };
    igSetNextWindowPosEx(pos, ImGuiCond_FirstUseEver, (ImVec2){ desc->x, desc->y });
    igSetNextWindowSize((ImVec2){ desc->width * w, desc->height * h }, ImGuiCond_FirstUseEver);
    igSetNextWindowBgAlpha(0.85f);
    return igBegin(desc->title, desc->open, 0);
}

void dbgui_end_window(void) {
    igEnd();
}

dbgui_rect_t dbgui_window_rect(void) {
    const ImGuiViewport* vp = igGetMainViewport();
    const ImVec2 pos = igGetWindowPos(), size = igGetWindowSize();
    const float x = pos.x - vp->Pos.x, y = pos.y - vp->Pos.y;
    return (dbgui_rect_t){
        .x0 = x / vp->Size.x,
        .y0 = y / vp->Size.y,
        .x1 = (x + size.x) / vp->Size.x,
        .y1 = (y + size.y) / vp->Size.y,
    };
}

static bool edit_color(const char* name, uint32_t* color) {
    float c[3];
    for (int i = 0; i < 3; i++) {
        c[i] = (float)((*color >> (16 - i * 8)) & 0xFF) / 255.0f;
    }
    if (!igColorEdit3(name, c, 0)) {
        return false;
    }
    *color = 0;
    for (int i = 0; i < 3; i++) {
        *color |= (uint32_t)lroundf(vm_clamp(c[i], 0.0f, 1.0f) * 255.0f) << (16 - i * 8);
    }
    return true;
}

// the color picker works with sRGB colors
static bool edit_color_linear(const char* name, vec3_t* color) {
    const float to_srgb = 1.0f / 2.2f;
    float c[3] = { powf(color->x, to_srgb), powf(color->y, to_srgb), powf(color->z, to_srgb) };
    if (!igColorEdit3(name, c, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR)) {
        return false;
    }
    *color = vec3(powf(fmaxf(c[0], 0.0f), 2.2f), powf(fmaxf(c[1], 0.0f), 2.2f), powf(fmaxf(c[2], 0.0f), 2.2f));
    return true;
}

static bool edit_param(const param_t* param, void* values) {
    void* value = (uint8_t*)values + param->offset;
    switch (param->type) {
        case PARAM_FLOAT:
            // also clamps the numbers which are typed in
            return igSliderFloatEx(param->name, value, param->min, param->max, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        case PARAM_BOOL: return igCheckbox(param->name, value);
        case PARAM_COLOR: return edit_color(param->name, value);
        case PARAM_COLOR_LINEAR: return edit_color_linear(param->name, value);
        default: return false;
    }
}

bool dbgui_params(const params_desc_t* desc, void* values) {
    bool changed = false, open = true;
    igPushIDPtr(desc);
    igPushItemWidth(igGetContentRegionAvail().x * 0.55f);
    for (int i = 0; i < desc->num; i++) {
        const param_t* param = &desc->items[i];
        if (param->group) {
            open = igCollapsingHeader(param->group, ImGuiTreeNodeFlags_DefaultOpen);
        }
        if (open) {
            changed |= edit_param(param, values);
        }
    }
    igPopItemWidth();
    if (igButton("Reset")) {
        memcpy(values, desc->defaults, desc->size);
        changed = true;
    }
    igPopID();
    return changed;
}

bool dbgui_combo(const char* label, int* value, const char* const* names, int num) {
    igSetNextItemWidth(igGetContentRegionAvail().x * 0.55f);
    return igComboChar(label, value, names, num);
}

bool dbgui_event(const sapp_event* ev) {
    sappimgui_track_event(ev);
    // the result would also be true for key presses while the mouse is over a window
    simgui_handle_event(ev);
    const ImGuiIO* io = igGetIO();
    switch (ev->type) {
        case SAPP_EVENTTYPE_KEY_DOWN:
            return io->WantCaptureKeyboard;
        case SAPP_EVENTTYPE_MOUSE_DOWN:
        case SAPP_EVENTTYPE_MOUSE_MOVE:
        case SAPP_EVENTTYPE_MOUSE_SCROLL:
        case SAPP_EVENTTYPE_TOUCHES_BEGAN:
        case SAPP_EVENTTYPE_TOUCHES_MOVED:
        case SAPP_EVENTTYPE_TOUCHES_ENDED:
        case SAPP_EVENTTYPE_TOUCHES_CANCELLED:
            return io->WantCaptureMouse;
        default:
            // also when keys and mouse buttons are released, otherwise they would get stuck in the game
            return false;
    }
}
