// LLM maintained
//------------------------------------------------------------------------------
//  A cartoony animated knight, everything is procedural: mesh, animation,
//  shading. The command line args are described in args.h.
//------------------------------------------------------------------------------
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_log.h"
#include "sokol_glue.h"
#include "sokol_debugtext.h"
#include "dbgui/dbgui.h"
#include "knight/knight.h"
#include "game/demo.h"
#include "game/crowd.h"
#include "knight/cape.h"
#include "app/args.h"
#include "app/camera.h"
#include "app/input.h"
#include "gfx/gfx.h"

#define TICK (1.0f / 120.0f)
#define ARENA_RADIUS (5.8f)
#define DEFAULT_CROWD_SIZE (400)
#define CAM_DIST (5.2f)
#define CAM_PITCH (12.0f)
#define CROWD_CAM_DIST (11.5f)
#define CROWD_CAM_PITCH (20.0f)
#define DEMO_MIN_VIEW_TIME (20.0f)      // see tick()

#if defined(__EMSCRIPTEN__)
#define IS_WEB (true)
#else
#define IS_WEB (false)
#endif

static struct {
    args_t args;
    knight_t* player;
    knight_input_t input;
    camera_t cam;
    bool frozen, demo, help;
    helmet_t helmet;
    float accum;
    int freeze_tick;                    // see tick_freeze_frame()
    float draw_dt;                      // simulation time since the last frame was drawn
    demo_t script;
    struct {
        bool on;
        int size;
        float old_pitch, old_dist;      // camera before the crowd was switched on
    } crowd;
    float view_time;                    // time since the last switch between single knight and crowd
} state;

static void draw_help(void) {
    const char* name = knight_state_name(state.player);
    const char* mode = state.demo ? "  (demo)" : "";
    // the keyboard help neither fits nor makes sense on phones
    const bool narrow = sapp_widthf() / sapp_dpi_scale() < 560.0f;
    const char* text = narrow ?
        "Drag: orbit\nPinch: zoom\nTap: switch helmet\nTwo-finger tap: many knights\n" :
        "WASD    run (Right Shift: walk)\n"
        "Space   jump\n"
        "LShift  attack, repeat for combo\n"
        "K       whirlwind\n"
        "L       block (hold)\n"
        "C / V   cheer / dance\n"
        "X       switch helmet\n"
        "M       many knights\n"
        "Mouse   orbit and zoom\n"
        "Tab     demo mode\n"
        "H       hide help\n";
    if (dbgui_text_panel("Help", &state.help, "%s%s\n\n%s", name, mode, text)) {
        return;
    }
    sdtx_canvas(sapp_widthf() / (sapp_dpi_scale() * 1.5f), sapp_heightf() / (sapp_dpi_scale() * 1.5f));
    sdtx_origin(1.5f, 1.5f);
    sdtx_color3b(255, 255, 255);
    sdtx_puts(name);
    sdtx_puts(mode);
    sdtx_puts("\n\n");
    sdtx_color3b(30, 50, 80);
    sdtx_puts(text);
}

static void draw(void) {
    dbgui_begin_frame();
    if (state.help) {
        draw_help();
    }
    dbgui_end_frame();
    gfx_draw(&(gfx_frame_t){
        .view = camera_view(&state.cam, state.player->shake, state.player->time),
        .num_knights = state.crowd.on ? state.crowd.size : 1,
        .helmet = state.helmet,
        .dt = state.draw_dt,
    });
    state.draw_dt = 0;
}

static void show_crowd_view(void) {
    state.crowd.old_pitch = state.cam.move.active ? state.cam.move.pitch : state.cam.pitch;
    state.crowd.old_dist = state.cam.move.active ? state.cam.move.dist : state.cam.dist;
    camera_move_to(&state.cam, vm_radians(CROWD_CAM_PITCH), CROWD_CAM_DIST);
}

static void toggle_crowd(void) {
    state.crowd.on = !state.crowd.on;
    state.view_time = 0;
    if (state.crowd.on) {
        cape_reset(1);
        state.player->max_radius = CROWD_RADIUS;
        show_crowd_view();
    } else {
        // back into the arena
        state.player->max_radius = ARENA_RADIUS;
        if (vm_length(state.player->pos) > ARENA_RADIUS) {
            cape_reset(0);
            state.cam.center = vec3(0, CAMERA_HEIGHT, 0);
            state.player->pos = vec3(0, 0, 0);
        }
        camera_move_to(&state.cam, state.crowd.old_pitch, state.crowd.old_dist);
    }
}

static void tick(float dt) {
    if (state.demo) {
        demo_input(&state.script, state.player, &state.input, state.cam.yaw + 0.35f, dt);
        state.view_time += dt;
        // switch between a single knight and the crowd at the end of the demo loop
        const bool loop_end = state.script.step == 0 && state.script.time == 0;
        if (loop_end && state.view_time > DEMO_MIN_VIEW_TIME) {
            toggle_crowd();
        }
    } else {
        input_held_keys(&state.input, state.cam.yaw);
    }
    // in the crowd, the AI plays the demo
    crowd_update(state.demo && state.crowd.on ? 0 : &state.input, state.crowd.on, dt);
    state.draw_dt += dt;
    state.input.jump = state.input.attack = state.input.spin = state.input.cheer = state.input.dance = false;
    camera_update(&state.cam, state.player->pos, dt);
}

// Plays an action and then freezes the simulation. NOTE: this isn't a fast-forward because
// the capes are simulated on the GPU once per frame.
static void tick_freeze_frame(void) {
    const arg_action_t action = state.args.action;
    const int warmup = 60;
    const bool warm = state.freeze_tick >= warmup, start = state.freeze_tick == warmup;
    const bool walk = action == ARG_ACTION_WALK, run = action == ARG_ACTION_RUN;
    const knight_input_t in = {
        .jump = start && action == ARG_ACTION_JUMP,
        .attack = (start && action == ARG_ACTION_SLASH) || (warm && action == ARG_ACTION_SMASH),
        .spin = start && action == ARG_ACTION_SPIN,
        .cheer = start && action == ARG_ACTION_CHEER,
        .dance = start && action == ARG_ACTION_DANCE,
        .block = action == ARG_ACTION_BLOCK,
        .move = (warm && (walk || run)) ? vec3(0, 0, 1) : vec3(0, 0, 0),
        .run = run,
    };
    crowd_update(&in, state.crowd.on, TICK);
    state.draw_dt += TICK;
    state.cam.center = vm_add(state.player->pos, vec3(0, CAMERA_HEIGHT, 0));
    const bool fall = action == ARG_ACTION_FALL;
    if (start && (fall || action == ARG_ACTION_HIT)) {
        knight_hit(state.player, vec3(0, 0, 5), fall ? 3.0f : 1.0f);
    }
    state.freeze_tick++;
    state.frozen = state.freeze_tick >= warmup + (int)(state.args.freeze.value / TICK);
}

static void init(void) {
    const args_t* args = &state.args;
    sg_setup(&(sg_desc){ .environment = sglue_environment(), .logger.func = slog_func });
    dbgui_setup();
    gfx_init(args->simple_cloth);
    state.crowd.on = args->crowd.is_set;
    state.crowd.size = (int)args->crowd.value;
    if (state.crowd.size < 2) {
        state.crowd.size = DEFAULT_CROWD_SIZE;
    }
    if (state.crowd.size > MAX_KNIGHTS) {
        state.crowd.size = MAX_KNIGHTS;
    }
    crowd_init(state.crowd.size);
    cape_reset(0);
    state.player = &crowd_knights()[0];
    state.player->max_radius = state.crowd.on ? CROWD_RADIUS : ARENA_RADIUS;
    state.demo = !args->freeze.is_set;
    state.help = !args->no_help;
    state.helmet = args->helmet;
    state.crowd.old_pitch = vm_radians(CAM_PITCH);
    state.crowd.old_dist = CAM_DIST;
    state.cam = (camera_t){
        .yaw = vm_radians(args_number(args->yaw, 28.0f)),
        .pitch = vm_radians(args_number(args->pitch, state.crowd.on ? CROWD_CAM_PITCH : CAM_PITCH)),
        .dist = args_number(args->dist, state.crowd.on ? CROWD_CAM_DIST : CAM_DIST),
        .center = vec3(0, CAMERA_HEIGHT, 0),
    };
}

static void frame(void) {
    if (state.args.freeze.is_set) {
        // always the same number of steps per frame, so that the result is always the same
        for (int i = 0; i < 2 && !state.frozen; i++) {
            tick_freeze_frame();
        }
    } else {
        state.accum += fminf((float)sapp_frame_duration(), 0.1f);
        while (state.accum >= TICK) {
            tick(TICK);
            state.accum -= TICK;
        }
    }
    draw();
}

static void event(const sapp_event* ev) {
    if (dbgui_event(ev)) {
        // the UI only knows that a touch is for itself after the game has already seen the start of it
        input_cancel_touch();
        return;
    }
    // in the browser, pointer lock is better left alone
    if (!IS_WEB && ev->type == SAPP_EVENTTYPE_MOUSE_DOWN) {
        sapp_lock_mouse(true);
    } else if (!IS_WEB && ev->type == SAPP_EVENTTYPE_MOUSE_UP) {
        sapp_lock_mouse(false);
    }
    const input_actions_t act = input_event(ev);
    // ...the same is true for ESC
    if (act.quit && !IS_WEB) {
        sapp_request_quit();
    }
    if (act.toggle_help) {
        state.help = !state.help;
    }
    if (act.toggle_demo) {
        state.demo = !state.demo;
        state.script = (demo_t){ 0 };
        state.input = (knight_input_t){ 0 };
    }
    if (act.toggle_crowd) {
        toggle_crowd();
    }
    if (act.switch_helmet) {
        state.helmet = (state.helmet + 1) % NUM_HELMETS;
    }
    if (act.orbit.active) {
        camera_orbit(&state.cam, act.orbit.dx, act.orbit.dy);
    }
    if (act.zoom.active) {
        const float max_dist = state.crowd.on ? 30.0f * powf(camera_portrait_factor(), 0.7f) : 12.0f;
        camera_zoom(&state.cam, act.zoom.scale, max_dist);
    }
    if (act.take_over && state.demo) {
        state.demo = false;
        state.input = (knight_input_t){ 0 };
    }
    // these stay set until the next tick
    state.input.jump |= act.jump;
    state.input.attack |= act.attack;
    state.input.spin |= act.spin;
    state.input.cheer |= act.cheer;
    state.input.dance |= act.dance;
}

static void cleanup(void) {
    gfx_shutdown();
    dbgui_shutdown();
    sg_shutdown();
}

sapp_desc sokol_main(int argc, char* argv[]) {
    state.args = args_parse(argc, argv);
    return (sapp_desc){
        .init_cb = init,
        .frame_cb = frame,
        .cleanup_cb = cleanup,
        .event_cb = event,
        .width = 1024,
        .height = 768,
        .sample_count = 4,
        .high_dpi = true,
        .window_title = "Sokol Knight",
        .icon.sokol_default = true,
        .logger.func = slog_func,
    };
}
