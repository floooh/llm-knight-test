// LLM maintained
#pragma once
// A debug UI for sokol-gfx and sokol-app with Dear ImGui. Only exists in targets which are built with
// USE_DBG_UI (see fibs.ts), otherwise all functions do nothing.
#include <stdbool.h>
#include "sokol_app.h"
#include "base/params.h"

typedef struct { const char* label; bool* open; } dbgui_menu_item_t;

typedef struct {
    const char* title;
    bool* open;
    // Only the initial layout. Position 0: at the left or top border, 1: at the right or bottom border.
    float x, y;
    float width, height;    // relative to the app window
} dbgui_window_t;

// relative to the app window: from 0 at the left and top border, to 1
typedef struct { float x0, y0, x1, y1; } dbgui_rect_t;

#if defined(USE_DBG_UI)
// between sg_setup() and creating the first sokol-gfx object, otherwise the UI doesn't know about it
void dbgui_setup(void);
void dbgui_shutdown(void);
// Starts a frame with the menu bar and the windows of the sokol headers. The app can add its own
// panels until dbgui_end_frame(). Both must be called outside of render passes.
void dbgui_begin_frame(void);
void dbgui_end_frame(void);
// must be called inside the display pass
void dbgui_draw(void);
// A floating panel with a close button. Returns false if there is no debug UI, the app can draw the
// text in a different way then.
bool dbgui_text_panel(const char* title, bool* open, const char* fmt, ...);
// adds a menu for opening and closing windows to the menu bar
void dbgui_menu(const char* title, const dbgui_menu_item_t* items, int num);
// Always call dbgui_end_window(), but the content is only needed if this returns true.
bool dbgui_begin_window(const dbgui_window_t* desc);
void dbgui_end_window(void);
// where the current window is
dbgui_rect_t dbgui_window_rect(void);
// These return true if a value has changed. 'values' is the struct which is described by 'desc'.
bool dbgui_params(const params_desc_t* desc, void* values);
bool dbgui_combo(const char* label, int* value, const char* const* names, int num);
// returns true when it was clicked
bool dbgui_button(const char* label);
// the next item is on the right side of the previous one
void dbgui_same_line(void);
// returns true if the UI has used the event, the game should ignore it then
bool dbgui_event(const sapp_event* ev);
#else
static inline void dbgui_setup(void) { }
static inline void dbgui_shutdown(void) { }
static inline void dbgui_begin_frame(void) { }
static inline void dbgui_end_frame(void) { }
static inline void dbgui_draw(void) { }
static inline bool dbgui_text_panel(const char* title, bool* open, const char* fmt, ...) {
    (void)title;
    (void)open;
    (void)fmt;
    return false;
}
static inline void dbgui_menu(const char* title, const dbgui_menu_item_t* items, int num) {
    (void)title;
    (void)items;
    (void)num;
}
static inline bool dbgui_begin_window(const dbgui_window_t* desc) {
    (void)desc;
    return false;
}
static inline void dbgui_end_window(void) { }
static inline dbgui_rect_t dbgui_window_rect(void) {
    return (dbgui_rect_t){ 0 };
}
static inline bool dbgui_params(const params_desc_t* desc, void* values) {
    (void)desc;
    (void)values;
    return false;
}
static inline bool dbgui_combo(const char* label, int* value, const char* const* names, int num) {
    (void)label;
    (void)value;
    (void)names;
    (void)num;
    return false;
}
static inline bool dbgui_button(const char* label) {
    (void)label;
    return false;
}
static inline void dbgui_same_line(void) { }
static inline bool dbgui_event(const sapp_event* ev) {
    (void)ev;
    return false;
}
#endif
