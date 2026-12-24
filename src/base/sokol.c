// LLM maintained
#define SOKOL_IMPL
#if defined(USE_DBG_UI)
// needed by sokol_gfx_imgui.h
#define SOKOL_TRACE_HOOKS
#endif
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_log.h"
#include "sokol_glue.h"
#include "sokol_args.h"
#include "sokol_debugtext.h"
#if defined(USE_DBG_UI)
#include "cimgui.h"
#include "sokol_imgui.h"
#include "sokol_gfx_imgui.h"
#include "sokol_app_imgui.h"
#endif
