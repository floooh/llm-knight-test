// LLM maintained
#pragma once
// A debug UI for sokol-gfx and sokol-app with Dear ImGui. Only exists in targets which are built with
// USE_DBG_UI (see fibs.ts), otherwise all functions do nothing.
#include <stdbool.h>
#include "sokol_app.h"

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
static inline bool dbgui_event(const sapp_event* ev) {
    (void)ev;
    return false;
}
#endif
