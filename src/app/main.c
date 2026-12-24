// DISCLAIMER: this file is LLM generated
//------------------------------------------------------------------------------
//  A cartoony animated knight, everything is procedural: mesh, animation,
//  shading. Optional command line args (mainly for testing):
//
//  action=[slash|smash|spin|cheer|dance|block|jump|walk|run|hit|fall]  trigger an action...
//  freeze=[seconds]    ...and freeze the simulation at that time
//  yaw=, pitch=, dist= camera position in degrees and meters
//  helmet=[bucket|round]
//  crowd=[number]      start with many knights (up to 512)
//  cape=simple         no cloth simulation, for testing the fallback
//------------------------------------------------------------------------------
#include <string.h>
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_log.h"
#include "sokol_args.h"
#include "sokol_debugtext.h"
#include "knight/knight.h"
#include "game/demo.h"
#include "game/crowd.h"
#include "knight/cape.h"
#include "gfx/camera.h"
#include "app/input.h"
#include "gfx/gfx.h"

#define TICK (1.0f / 120.0f)
#define ARENA_RADIUS (5.8f)
#define DEFAULT_CROWD_SIZE (400)
#define CROWD_CAM_DIST (11.5f)
#define CROWD_CAM_PITCH (20.0f)
#define DEMO_MIN_VIEW_TIME (20.0f)      // see tick()

#if defined(__EMSCRIPTEN__)
#define IS_WEB (true)
#else
#define IS_WEB (false)
#endif

static struct {
    knight_t* player;
    knight_input_t input;
    camera_t cam;
    bool frozen, demo, help;
    helmet_t helmet;
    float accum;
    int freeze_tick;                    // see tick_freeze_frame()
    float cape_dt;                      // simulation time since the last cape update
    demo_t script;
    struct {
        bool on;
        int size;
        float old_pitch, old_dist;      // camera before the crowd was switched on
    } crowd;
    float view_time;                    // time since the last switch between single knight and crowd
} state;

static void draw_help(void) {
    sdtx_canvas(sapp_widthf() / (sapp_dpi_scale() * 1.5f), sapp_heightf() / (sapp_dpi_scale() * 1.5f));
    sdtx_origin(1.5f, 1.5f);
    sdtx_color3b(255, 255, 255);
    sdtx_puts(knight_state_name(state.player));
    sdtx_puts(state.demo ? "  (demo)\n\n" : "\n\n");
    sdtx_color3b(30, 50, 80);
    // the keyboard help neither fits nor makes sense on phones
    const bool narrow = sapp_widthf() / sapp_dpi_scale() < 560.0f;
    sdtx_puts(narrow ? "Drag: orbit\nPinch: zoom\nTap: switch helmet\nTwo-finger tap: many knights\n" :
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
              "H       hide help\n");
}

static void draw(void) {
    if (state.help) {
        draw_help();
    }
    gfx_draw(&(gfx_frame_t){
        .view = camera_view(&state.cam, state.player->shake, state.player->time),
        .num_knights = state.crowd.on ? state.crowd.size : 1,
        .helmet = state.helmet,
        .cape_dt = state.cape_dt,
    });
    state.cape_dt = 0;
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
    state.cape_dt += dt;
    state.input.jump = state.input.attack = state.input.spin = state.input.cheer = state.input.dance = false;
    camera_update(&state.cam, state.player->pos, dt);
}

// NOTE: atof() would add about 8 KB (gzipped) to the web version
static float float_arg(const char* name, float def) {
    if (!sargs_exists(name)) {
        return def;
    }
    const char* s = sargs_value(name);
    const float sign = *s == '-' ? -1.0f : 1.0f;
    if (*s == '-' || *s == '+') {
        s++;
    }
    float value = 0, scale = 1;
    for (; *s >= '0' && *s <= '9'; s++) {
        value = value * 10.0f + (float)(*s - '0');
    }
    if (*s == '.') {
        for (s++; *s >= '0' && *s <= '9'; s++) {
            scale *= 0.1f;
            value += (float)(*s - '0') * scale;
        }
    }
    return sign * value;
}

// Plays an action and then freezes the simulation. NOTE: this isn't a fast-forward because
// the capes are simulated on the GPU once per frame.
static void tick_freeze_frame(void) {
    const char* action = sargs_value("action");
    const int warmup = 60;
    const bool warm = state.freeze_tick >= warmup, start = state.freeze_tick == warmup;
    const bool walk = 0 == strcmp(action, "walk");
    const bool run = 0 == strcmp(action, "run");
    const bool smash = 0 == strcmp(action, "smash");
    const knight_input_t in = {
        .jump = start && 0 == strcmp(action, "jump"),
        .attack = (start && 0 == strcmp(action, "slash")) || (smash && warm),
        .spin = start && 0 == strcmp(action, "spin"),
        .cheer = start && 0 == strcmp(action, "cheer"),
        .dance = start && 0 == strcmp(action, "dance"),
        .block = 0 == strcmp(action, "block"),
        .move = (warm && (walk || run)) ? vec3(0, 0, 1) : vec3(0, 0, 0),
        .run = run,
    };
    crowd_update(&in, state.crowd.on, TICK);
    state.cape_dt += TICK;
    state.cam.center = vm_add(state.player->pos, vec3(0, CAMERA_HEIGHT, 0));
    const bool fall = 0 == strcmp(action, "fall");
    if (start && (fall || 0 == strcmp(action, "hit"))) {
        knight_hit(state.player, vec3(0, 0, 5), fall ? 3.0f : 1.0f);
    }
    state.freeze_tick++;
    state.frozen = state.freeze_tick >= warmup + (int)(float_arg("freeze", 0.5f) / TICK);
}

static void init(void) {
    gfx_init();
    cape_init(0 == strcmp(sargs_value("cape"), "simple"));
    state.crowd.on = sargs_exists("crowd");
    state.crowd.size = (int)float_arg("crowd", DEFAULT_CROWD_SIZE);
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
    state.demo = !sargs_exists("freeze");
    state.help = !sargs_exists("nohelp");
    state.helmet = 0 == strcmp(sargs_value("helmet"), "round") ? HELMET_ROUND : HELMET_BUCKET;
    state.cam.yaw = vm_radians(float_arg("yaw", 28.0f));
    state.cam.pitch = vm_radians(float_arg("pitch", 12.0f));
    state.cam.dist = float_arg("dist", 5.2f);
    state.cam.center = vec3(0, CAMERA_HEIGHT, 0);
    if (state.crowd.on) {
        state.crowd.old_pitch = vm_radians(12.0f);
        state.crowd.old_dist = 5.2f;
        if (!sargs_exists("dist")) {
            state.cam.dist = CROWD_CAM_DIST;
        }
        if (!sargs_exists("pitch")) {
            state.cam.pitch = vm_radians(CROWD_CAM_PITCH);
        }
    }
}

static void frame(void) {
    if (sargs_exists("freeze")) {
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
    sargs_shutdown();
}

// NOTE: the web version never quits, without the callback the cleanup code isn't linked
sapp_desc sokol_main(int argc, char* argv[]) {
    sargs_setup(&(sargs_desc){ .argc = argc, .argv = argv });
    return (sapp_desc){
        .init_cb = init,
        .frame_cb = frame,
        .cleanup_cb = IS_WEB ? 0 : cleanup,
        .event_cb = event,
        .width = 1024,
        .height = 768,
        .sample_count = 4,
        .depth_format = SAPP_PIXELFORMAT_DEPTH_STENCIL,     // stencil is used for the shadows of the crowd
        .high_dpi = true,
        .window_title = "Sokol Knight",
        .icon.sokol_default = true,
        .logger.func = slog_func,
    };
}
