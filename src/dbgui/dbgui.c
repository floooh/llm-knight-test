// LLM maintained
#include <stdarg.h>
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
        sgimgui_draw_menu("sokol-gfx");
        sappimgui_draw_menu("sokol-app");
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
