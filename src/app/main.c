// LLM maintained
//------------------------------------------------------------------------------
//  Cartoony animated characters, everything is procedural: mesh, animation,
//  shading. The command line args are described in args.h.
//------------------------------------------------------------------------------
#include <string.h>
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_log.h"
#include "sokol_glue.h"
#include "sokol_debugtext.h"
#include "dbgui/dbgui.h"
#include "character/character_render.h"
#include "game/cast.h"
#include "game/demo.h"
#include "game/crowd.h"
#include "app/args.h"
#include "app/camera.h"
#include "app/debug_windows.h"
#include "app/input.h"
#include "gfx/gfx.h"

#define TICK (1.0f / 120.0f)
#define ARENA_RADIUS (5.8f)
#define DEFAULT_CROWD_SIZE (400)
#define CAM_HEIGHT (0.95f)              // the camera looks at this height, relative to the neck
#define DEMO_MIN_VIEW_TIME (20.0f)      // see tick()

#if defined(__EMSCRIPTEN__)
#define IS_WEB (true)
#else
#define IS_WEB (false)
#endif

#if defined(USE_COMPUTE)
#define WINDOW_TITLE "Sokol Knight (compute shaders)"
#else
#define WINDOW_TITLE "Sokol Knight"
#endif

typedef enum {
    MODE_ARENA,             // a single character
    MODE_CROWD,
    MODE_DESIGNER,          // the character stays in the center, for looking at it from all sides
    NUM_MODES,
} game_mode_t;

static struct {
    args_t args;
    game_mode_t mode;
    character_t* player;
    character_input_t input;
    camera_t cam;
    bool frozen, demo, help;
    int character;                      // type of the player, index into cast_types
    look_t looks[NUM_CAST];             // of the player
    float accum;
    int freeze_tick;                    // see tick_freeze_frame()
    float draw_dt;                      // simulation time since the last frame was drawn
    demo_t script;
    int crowd_size;
    struct { float pitch, dist; } arena_cam;    // for returning to the arena
    struct { game_mode_t mode; bool demo; } before_designer;
    float view_time;                    // time since the last switch to another mode
} state;

static bool is_crowd(void) {
    return state.mode == MODE_CROWD;
}

static float camera_height(void) {
    return CAM_HEIGHT * cast_types[state.character]->shape->joints.head.y;
}

static void draw_help(void) {
    const char* name = character_state_name(state.player);
    const char* mode = state.demo ? "  (demo)" : "";
    // the keyboard help neither fits nor makes sense on phones
    const bool narrow = sapp_widthf() / sapp_dpi_scale() < 560.0f;
    const char* text = narrow ?
        "Drag: orbit\nPinch: zoom\nTap: switch helmet\nTwo-finger tap: crowd\nThree-finger tap: next character\n" :
        "WASD    run (Right Shift: walk)\n"
        "Space   jump\n"
        "LShift  attack, repeat for combo\n"
        "K       whirlwind\n"
        "L       block (hold)\n"
        "C / V   cheer / dance\n"
        "X/G/B   switch helmet, weapon, shield\n"
        "N       next character\n"
        "M       crowd\n"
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

// after the character was moved to the center of the arena
static void center_camera(void) {
    character_render_reset_cloth(0, 1);
    state.cam.center = vec3(0, camera_height(), 0);
}

static void set_mode(game_mode_t mode) {
    static const struct { float pitch, dist; } cams[NUM_MODES] = {
        [MODE_CROWD] = { 20.0f, 11.5f },
        [MODE_DESIGNER] = { 8.0f, 5.2f },
    };
    const game_mode_t old = state.mode;
    if (mode == old) {
        return;
    }
    camera_t* cam = &state.cam;
    if (old == MODE_ARENA) {
        state.arena_cam.pitch = cam->move.active ? cam->move.pitch : cam->pitch;
        state.arena_cam.dist = cam->move.active ? cam->move.dist : cam->dist;
    }
    if (old == MODE_DESIGNER) {
        state.demo = state.before_designer.demo;
        state.script = (demo_t){ 0 };
        state.input = (character_input_t){ 0 };
    }
    switch (mode) {
        case MODE_CROWD:
            character_render_reset_cloth(1, MAX_CHARACTERS - 1);
            break;
        case MODE_DESIGNER:
            state.before_designer.mode = old;
            state.before_designer.demo = state.demo;
            // the demo would move the character around, and turn it towards the camera
            state.demo = false;
            state.input = (character_input_t){ 0 };
            state.args.freeze.is_set = false;
            // once, afterwards only the camera moves
            character_init(state.player, cast_types[state.character], vec3(0, 0, 0), cam->yaw + 0.35f, 0);
            // the first update initializes the animation
            character_update(state.player, &state.input, TICK);
            center_camera();
            break;
        default:
            if (vm_length(state.player->pos) > ARENA_RADIUS) {
                state.player->pos = vec3(0, 0, 0);
                center_camera();
            }
            break;
    }
    static const float radius[NUM_MODES] = { ARENA_RADIUS, CROWD_RADIUS, 0.0f };
    state.player->max_radius = radius[mode];
    if (mode == MODE_ARENA) {
        camera_move_to(cam, state.arena_cam.pitch, state.arena_cam.dist);
    } else {
        camera_move_to(cam, vm_radians(cams[mode].pitch), cams[mode].dist);
    }
    state.mode = mode;
    state.view_time = 0;
}

// the player continues as somebody else at the same place
static void set_character(int character) {
    character_t* player = state.player;
    const float max_radius = player->max_radius;
    state.character = character;
    character_init(player, cast_types[character], player->pos, player->yaw, 0);
    player->max_radius = max_radius;
    // the first update initializes the animation
    character_update(player, &(character_input_t){ 0 }, TICK);
    character_render_reset_cloth(0, 1);
}

// A demo round shows one character, first alone and then in the crowd. When all characters
// had their turn, they start again with other equipment.
static void next_demo_round(void) {
    const int next = (state.character + 1) % NUM_CAST;
    if (next == 0) {
        rng_t rng = rng_init((uint32_t)sapp_frame_count());
        for (int i = 0; i < NUM_CAST; i++) {
            look_t* look = &state.looks[i];
            const look_t old = *look;
            // there are few combinations, so the same one is sometimes picked again
            do {
                character_randomize_items(cast_types[i], look, &rng);
            } while (memcmp(look, &old, sizeof(old)) == 0);
        }
    }
    set_character(next);
    set_mode(MODE_ARENA);
    // the last input was for the previous character
    state.input = (character_input_t){ 0 };
}

static void draw(void) {
    dbgui_begin_frame();
    bool designer = state.mode == MODE_DESIGNER;
    int character = state.character;
    state.cam.want_shift = debug_windows_draw(&(debug_windows_t){
        .help = &state.help,
        .designer = &designer,
        .character = &character,
        .looks = state.looks,
    });
    if (state.help) {
        draw_help();
    }
    dbgui_end_frame();
    if (designer != (state.mode == MODE_DESIGNER)) {
        set_mode(designer ? MODE_DESIGNER : state.before_designer.mode);
    }
    if (character != state.character) {
        set_character(character);
    }
    gfx_draw(&(gfx_frame_t){
        .view = camera_view(&state.cam, state.player->shake, state.player->time),
        .num_characters = is_crowd() ? state.crowd_size : 1,
        .look = state.looks[state.character],
        .dt = state.draw_dt,
    });
    state.draw_dt = 0;
}

static void tick(float dt) {
    if (state.demo) {
        demo_input(&state.script, state.player, &state.input, state.cam.yaw + 0.35f, dt);
        state.view_time += dt;
        // switch between a single character and the crowd at the end of the demo loop
        const bool loop_end = state.script.step == 0 && state.script.time == 0;
        if (loop_end && state.view_time > DEMO_MIN_VIEW_TIME) {
            if (is_crowd()) {
                next_demo_round();
            } else {
                set_mode(MODE_CROWD);
            }
        }
    } else {
        input_held_keys(&state.input, state.cam.yaw);
    }
    // in the crowd, the AI plays the demo
    crowd_update(state.demo && is_crowd() ? 0 : &state.input, is_crowd(), dt);
    state.draw_dt += dt;
    state.input.jump = state.input.attack = state.input.spin = state.input.cheer = state.input.dance = false;
    camera_update(&state.cam, state.player->pos, camera_height(), dt);
}

// Plays an action and then freezes the simulation. NOTE: this isn't a fast-forward because
// the capes are simulated on the GPU once per frame.
static void tick_freeze_frame(void) {
    const arg_action_t action = state.args.action;
    const int warmup = 60;
    const bool warm = state.freeze_tick >= warmup, start = state.freeze_tick == warmup;
    const bool walk = action == ARG_ACTION_WALK, run = action == ARG_ACTION_RUN;
    const character_input_t in = {
        .jump = start && action == ARG_ACTION_JUMP,
        .attack = (start && action == ARG_ACTION_SLASH) || (warm && action == ARG_ACTION_SMASH),
        .spin = start && action == ARG_ACTION_SPIN,
        .cheer = start && action == ARG_ACTION_CHEER,
        .dance = start && action == ARG_ACTION_DANCE,
        .block = action == ARG_ACTION_BLOCK,
        .move = (warm && (walk || run)) ? vec3(0, 0, 1) : vec3(0, 0, 0),
        .run = run,
    };
    crowd_update(&in, is_crowd(), TICK);
    state.draw_dt += TICK;
    state.cam.center = vm_add(state.player->pos, vec3(0, camera_height(), 0));
    const bool fall = action == ARG_ACTION_FALL;
    if (start && (fall || action == ARG_ACTION_HIT)) {
        character_hit(state.player, vec3(0, 0, 5), fall ? 3.0f : 1.0f);
    }
    state.freeze_tick++;
    state.frozen = state.freeze_tick >= warmup + (int)(state.args.freeze.value / TICK);
}

static void init(void) {
    const args_t* args = &state.args;
    sg_setup(&(sg_desc){ .environment = sglue_environment(), .logger.func = slog_func });
    dbgui_setup();
    cast_init();
    gfx_init(args->simple_cloth);
    state.crowd_size = (int)args->crowd.value;
    if (state.crowd_size < 2) {
        state.crowd_size = DEFAULT_CROWD_SIZE;
    }
    if (state.crowd_size > MAX_CHARACTERS) {
        state.crowd_size = MAX_CHARACTERS;
    }
    crowd_init(state.crowd_size);
    state.player = &crowd_characters()[0];
    state.player->max_radius = ARENA_RADIUS;
    set_character(args->character);
    state.demo = !args->freeze.is_set;
    state.help = !args->no_help;
    state.looks[args->character] = args->look;
    state.cam = (camera_t){
        .yaw = vm_radians(28.0f),
        .pitch = vm_radians(12.0f),
        .dist = 5.2f,
        .center = vec3(0, camera_height(), 0),
    };
    if (args->crowd.is_set) {
        set_mode(MODE_CROWD);
    } else if (args->designer) {
        set_mode(MODE_DESIGNER);
    }
    // start directly at the final position
    camera_t* cam = &state.cam;
    cam->yaw = args->yaw.is_set ? vm_radians(args->yaw.value) : cam->yaw;
    cam->pitch = args->pitch.is_set ? vm_radians(args->pitch.value) : (cam->move.active ? cam->move.pitch : cam->pitch);
    cam->dist = args->dist.is_set ? args->dist.value : (cam->move.active ? cam->move.dist : cam->dist);
    cam->move.active = false;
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
    if (act.toggle_demo && state.mode != MODE_DESIGNER) {
        state.demo = !state.demo;
        state.script = (demo_t){ 0 };
        state.input = (character_input_t){ 0 };
    }
    if (act.toggle_crowd) {
        set_mode(is_crowd() ? MODE_ARENA : MODE_CROWD);
    }
    if (act.next_character) {
        set_character((state.character + 1) % NUM_CAST);
    }
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (act.next_item[i]) {
            int* item = &state.looks[state.character].items[i];
            *item = (*item + 1) % cast_types[state.character]->slots[i].num_items;
        }
    }
    if (act.orbit.active) {
        camera_orbit(&state.cam, act.orbit.dx, act.orbit.dy);
    }
    if (act.zoom.active) {
        const float max_dist = is_crowd() ? 30.0f * powf(camera_portrait_factor(), 0.7f) : 12.0f;
        camera_zoom(&state.cam, act.zoom.scale, max_dist);
    }
    if (act.take_over && state.demo) {
        state.demo = false;
        state.input = (character_input_t){ 0 };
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
        .window_title = WINDOW_TITLE,
        .html5.update_document_title = true,
        .icon.sokol_default = true,
        .logger.func = slog_func,
    };
}
