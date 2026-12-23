// DISCLAIMER: this file is LLM generated
//------------------------------------------------------------------------------
//  A cartoony animated knight, everything is procedural: mesh, animation,
//  shading. Optional command line args (mainly for testing):
//
//  action=[slash|smash|spin|cheer|dance|block|jump|walk|run]  trigger an action...
//  freeze=[seconds]    ...and freeze the simulation at that time
//  yaw=, pitch=, dist= camera position in degrees and meters
//  helmet=[bucket|round]
//------------------------------------------------------------------------------
#include <stdlib.h>
#include <string.h>
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_log.h"
#include "sokol_glue.h"
#include "sokol_args.h"
#include "sokol_debugtext.h"
#include "knight.h"
#include "knight.glsl.h"

#define SHADOWMAP_SIZE (2048)
#define TRAIL_SUBDIV (6)
#define TRAIL_MAX_VERTS (((TRAIL_SAMPLES - 1) * TRAIL_SUBDIV + 1) * 2)
#define TICK (1.0f / 120.0f)

_Static_assert(NUM_BONES <= MAX_BONES, "too many bones");
_Static_assert(sizeof(((vs_params_t*)0)->bones) == sizeof(((knight_t*)0)->skin), "bone palette size mismatch");

// in the browser, ESC and pointer lock are better left alone
#if defined(__EMSCRIPTEN__)
#define IS_WEB (true)
#else
#define IS_WEB (false)
#endif

typedef struct { float pos[3], alpha, across; } trail_vertex_t;
typedef struct { sg_buffer vbuf, ibuf; int num_indices, num_shadow_indices; } drawable_t;

typedef enum { HELMET_BUCKET, HELMET_ROUND, NUM_HELMETS } helmet_t;

static struct {
    struct {
        sg_pass shadow_pass;
        sg_pipeline shadow, toon, outline, sky, ground, trail;
        sg_view shadow_tex;
        sg_sampler shadow_smp;
        drawable_t knight, helmets[NUM_HELMETS], scene, cape;
        sg_buffer trail_buf;
    } gfx;
    knight_t knight;
    knight_input_t input;
    struct { float yaw, pitch, dist; vec3_t center; } cam;
    struct { int num; float x, y, spread; } touch;  // center and spread of all active touches
    struct { bool active; float x, y; } tap;
    bool keys[SAPP_MAX_KEYCODES];
    bool frozen, demo, help;
    helmet_t helmet;
    float accum;
    struct { int step; float time; } script;
} state;

//=== rendering ===============================================================
// vertex attributes of vertex_t, each shader only uses some of them
static const sg_vertex_attr_state attr_pos = { .offset = offsetof(vertex_t, pos), .format = SG_VERTEXFORMAT_FLOAT3 };
static const sg_vertex_attr_state attr_normal = { .offset = offsetof(vertex_t, normal), .format = SG_VERTEXFORMAT_BYTE4N };
static const sg_vertex_attr_state attr_onormal = { .offset = offsetof(vertex_t, outline), .format = SG_VERTEXFORMAT_BYTE4N };
static const sg_vertex_attr_state attr_color = { .offset = offsetof(vertex_t, color), .format = SG_VERTEXFORMAT_UBYTE4N };
static const sg_vertex_attr_state attr_skin = { .offset = offsetof(vertex_t, skin), .format = SG_VERTEXFORMAT_UBYTE4 };

static sg_pipeline make_mesh_pipeline(sg_pipeline_desc desc) {
    desc.layout.buffers[0].stride = sizeof(vertex_t);
    desc.index_type = SG_INDEXTYPE_UINT16;
    desc.face_winding = SG_FACEWINDING_CCW;
    desc.depth.write_enabled = true;
    desc.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;
    return sg_make_pipeline(&desc);
}

static drawable_t make_drawable(void (*build)(mesh_t*), const char* vertices_label, const char* indices_label) {
    mesh_t mesh = { 0 };
    build(&mesh);
    const drawable_t res = {
        .vbuf = sg_make_buffer(&(sg_buffer_desc){ .data = { mesh.verts, (size_t)mesh.num_verts * sizeof(vertex_t) }, .label = vertices_label }),
        .ibuf = sg_make_buffer(&(sg_buffer_desc){
            .usage.index_buffer = true,
            .data = { mesh.indices, (size_t)mesh.num_indices * sizeof(uint16_t) },
            .label = indices_label,
        }),
        .num_indices = mesh.num_indices,
        .num_shadow_indices = mesh.num_shadow_indices > 0 ? mesh.num_shadow_indices : mesh.num_indices,
    };
    free(mesh.verts);
    free(mesh.indices);
    return res;
}

static void init_gfx(void) {
    const sg_backend backend = sg_query_backend();
    state.gfx.knight = make_drawable(knight_mesh_build, "knight-vertices", "knight-indices");
    state.gfx.helmets[HELMET_BUCKET] = make_drawable(knight_bucket_helmet_build, "bucket-helmet-vertices", "bucket-helmet-indices");
    state.gfx.helmets[HELMET_ROUND] = make_drawable(knight_round_helmet_build, "round-helmet-vertices", "round-helmet-indices");
    state.gfx.scene = make_drawable(scene_mesh_build, "scene-vertices", "scene-indices");
    uint16_t cape_indices[CAPE_NUM_INDICES];
    knight_cape_indices(cape_indices);
    state.gfx.cape = (drawable_t){
        .vbuf = sg_make_buffer(&(sg_buffer_desc){ .usage.write_transient = true, .size = CAPE_NUM_VERTS * sizeof(vertex_t), .label = "cape-vertices" }),
        .ibuf = sg_make_buffer(&(sg_buffer_desc){ .usage.index_buffer = true, .data = SG_RANGE(cape_indices), .label = "cape-indices" }),
        .num_indices = CAPE_NUM_INDICES,
        .num_shadow_indices = CAPE_NUM_INDICES,
    };
    state.gfx.trail_buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .size = TRAIL_MAX_VERTS * sizeof(trail_vertex_t),
        .label = "trail-vertices",
    });

    const sg_image shadow_img = sg_make_image(&(sg_image_desc){
        .usage.depth_stencil_attachment = true,
        .width = SHADOWMAP_SIZE, .height = SHADOWMAP_SIZE,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
        .sample_count = 1,
        .label = "shadow-map",
    });
    state.gfx.shadow_pass = (sg_pass){
        .action.depth = { .load_action = SG_LOADACTION_CLEAR, .store_action = SG_STOREACTION_STORE, .clear_value = 1.0f },
        .attachments.depth_stencil = sg_make_view(&(sg_view_desc){ .depth_stencil_attachment.image = shadow_img, .label = "shadow-attachment" }),
        .label = "shadow-pass",
    };
    state.gfx.shadow_tex = sg_make_view(&(sg_view_desc){ .texture.image = shadow_img, .label = "shadow-texture" });
    state.gfx.shadow_smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_LINEAR, .mag_filter = SG_FILTER_LINEAR,
        .wrap_u = SG_WRAP_CLAMP_TO_EDGE, .wrap_v = SG_WRAP_CLAMP_TO_EDGE,
        .compare = SG_COMPAREFUNC_LESS,
        .label = "shadow-sampler",
    });

    state.gfx.shadow = make_mesh_pipeline((sg_pipeline_desc){
        .shader = sg_make_shader(shadow_shader_desc(backend)),
        .layout.attrs = {
            [ATTR_shadow_pos] = attr_pos,
            [ATTR_shadow_skin] = attr_skin,
        },
        .cull_mode = SG_CULLMODE_FRONT,
        .sample_count = 1,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH,
        .colors[0].pixel_format = SG_PIXELFORMAT_NONE,
        .label = "shadow-pipeline",
    });
    state.gfx.toon = make_mesh_pipeline((sg_pipeline_desc){
        .shader = sg_make_shader(toon_shader_desc(backend)),
        .layout.attrs = {
            [ATTR_toon_pos] = attr_pos,
            [ATTR_toon_skin] = attr_skin,
            [ATTR_toon_normal] = attr_normal,
            [ATTR_toon_color0] = attr_color,
        },
        .cull_mode = SG_CULLMODE_BACK,
        .label = "toon-pipeline",
    });
    state.gfx.outline = make_mesh_pipeline((sg_pipeline_desc){
        .shader = sg_make_shader(outline_shader_desc(backend)),
        .layout.attrs = {
            [ATTR_outline_pos] = attr_pos,
            [ATTR_outline_skin] = attr_skin,
            [ATTR_outline_onormal] = attr_onormal,
            [ATTR_outline_color0] = attr_color,
        },
        .cull_mode = SG_CULLMODE_FRONT,
        .label = "outline-pipeline",
    });
    state.gfx.sky = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(sky_shader_desc(backend)),
        .depth.compare = SG_COMPAREFUNC_LESS_EQUAL,
        .label = "sky-pipeline",
    });
    state.gfx.ground = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(ground_shader_desc(backend)),
        .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
        .depth = { .compare = SG_COMPAREFUNC_LESS_EQUAL, .write_enabled = true },
        .label = "ground-pipeline",
    });
    state.gfx.trail = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(trail_shader_desc(backend)),
        .layout.attrs = {
            [ATTR_trail_pos].format = SG_VERTEXFORMAT_FLOAT4,
            [ATTR_trail_across].format = SG_VERTEXFORMAT_FLOAT,
        },
        .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
        .depth.compare = SG_COMPAREFUNC_LESS_EQUAL,
        .colors[0].blend = {
            .enabled = true,
            .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA, .dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .src_factor_alpha = SG_BLENDFACTOR_ZERO, .dst_factor_alpha = SG_BLENDFACTOR_ONE,
        },
        .label = "trail-pipeline",
    });
}

static vec3_t catmull_rom(vec3_t a, vec3_t b, vec3_t c, vec3_t d, float t) {
    const vec3_t m0 = mul3(sub3(c, a), 0.5f), m1 = mul3(sub3(d, b), 0.5f);
    const float t2 = t*t, t3 = t2*t;
    return add3(add3(mul3(b, 2*t3-3*t2+1), mul3(m0, t3-2*t2+t)), add3(mul3(c, -2*t3+3*t2), mul3(m1, t3-t2)));
}

// returns number of vertices
static int update_trail_buffer(void) {
    static trail_vertex_t verts[TRAIL_MAX_VERTS];
    const knight_t* k = &state.knight;
    const int last = TRAIL_SAMPLES - 1;
    int num = 0;
    float visible = 0;
    for (int i = 0; i < last * TRAIL_SUBDIV + 1; i++) {
        const int s = i / TRAIL_SUBDIV;
        const float t = (float)(i % TRAIL_SUBDIV) / TRAIL_SUBDIV;
        const int i0 = s > 0 ? s - 1 : 0, i2 = s < last ? s + 1 : last, i3 = s + 2 <= last ? s + 2 : last;
        const float fade = 1.0f - (float)i / (float)(last * TRAIL_SUBDIV);
        const float alpha = mixf(k->trail[s].alpha, k->trail[i2].alpha, t) * fade;
        const vec3_t base = catmull_rom(k->trail[i0].base, k->trail[s].base, k->trail[i2].base, k->trail[i3].base, t);
        const vec3_t tip = catmull_rom(k->trail[i0].tip, k->trail[s].tip, k->trail[i2].tip, k->trail[i3].tip, t);
        verts[num++] = (trail_vertex_t){ { base.x, base.y, base.z }, alpha, 0 };
        verts[num++] = (trail_vertex_t){ { tip.x, tip.y, tip.z }, alpha, 1 };
        visible += alpha;
    }
    if (visible <= 0) { return 0; }
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(verts), .dst.buffer = state.gfx.trail_buf });
    return num;
}

static void draw_meshes(sg_pipeline pip, bool shadow_pass, bool textured, const vs_params_t* vs_params, const fs_params_t* fs_params) {
    sg_apply_pipeline(pip);
    const drawable_t* items[] = { &state.gfx.knight, &state.gfx.helmets[state.helmet], &state.gfx.cape, &state.gfx.scene };
    for (int i = 0; i < COUNTOF(items); i++) {
        sg_bindings bind = { .vertex_buffers[0] = items[i]->vbuf, .index_buffer = items[i]->ibuf };
        if (textured) {
            bind.views[VIEW_shadow_map] = state.gfx.shadow_tex;
            bind.samplers[SMP_shadow_smp] = state.gfx.shadow_smp;
        }
        sg_apply_bindings(&bind);
        if (i == 0) {
            sg_apply_uniforms(UB_vs_params, &(sg_range){ vs_params, sizeof(*vs_params) });
            if (fs_params) { sg_apply_uniforms(UB_fs_params, &(sg_range){ fs_params, sizeof(*fs_params) }); }
        }
        sg_draw(0, shadow_pass ? items[i]->num_shadow_indices : items[i]->num_indices, 1);
    }
}

static vec4_t v4(vec3_t v, float w) { return (vec4_t){ v.x, v.y, v.z, w }; }

// 1.0 in landscape mode, and less the narrower the window gets in portrait mode
static float portrait_factor(void) { return fminf(sapp_widthf() / sapp_heightf(), 1.0f); }

static void render(void) {
    const float aspect = sapp_widthf() / sapp_heightf();
    const float tan_fov = tanf(vecmath_radians(36.0f) * 0.5f);
    const float shake = state.knight.shake * 0.05f, st = state.knight.time;
    const vec3_t center = add3(state.cam.center, v3(shake * sinf(st * 71.0f), shake * sinf(st * 83.0f), shake * sinf(st * 67.0f)));
    const vec3_t back = v3(sinf(state.cam.yaw) * cosf(state.cam.pitch), sinf(state.cam.pitch), cosf(state.cam.yaw) * cosf(state.cam.pitch));
    // move the camera back in portrait mode, otherwise the knight doesn't fit into the frame
    const vec3_t eye = mad3(center, back, state.cam.dist * powf(portrait_factor(), -0.7f));
    const vec3_t right = norm3(cross3(v3(0, 1, 0), back)), up = cross3(back, right);
    const mat44_t view = mat44_look_at_rh(eye, center, v3(0, 1, 0));
    const mat44_t proj = mat44_perspective_fov_rh(vecmath_radians(36.0f), aspect, 0.1f, 120.0f);

    // the shadow map follows the knight
    const vec3_t light_dir = norm3(v3(-0.55f, 0.95f, 0.60f));
    const vec3_t focus = v3(state.knight.pos.x, 0.8f, state.knight.pos.z);
    const mat44_t light_view = mat44_look_at_rh(mad3(focus, light_dir, 20.0f), focus, v3(0, 1, 0));
    const mat44_t light_proj = mat44_ortho_off_center_rh(-3.6f, 3.6f, -3.6f, 3.6f, 1.0f, 40.0f);

    static vs_params_t vs_params;
    vs_params.view_proj = mul44(view, proj);
    vs_params.light_view_proj = mul44(light_view, light_proj);
    vs_params.outline = (vec4_t){ 0.0026f, 0, 0, 0 };
    memcpy(vs_params.bones, state.knight.skin, sizeof(vs_params.bones));
    const fs_params_t fs_params = {
        .light_dir = v4(light_dir, 0),
        .eye_pos = v4(eye, 1),
        .horizon = { 0.70f, 0.83f, 0.88f, 1 },
        .zenith = { 0.10f, 0.36f, 0.78f, 1 },
        .cam_right = v4(mul3(right, tan_fov * aspect), 0),
        .cam_up = v4(mul3(up, tan_fov), 0),
        .cam_fwd = v4(mul3(back, -1), 0),
    };
    const sg_bindings shadow_bind = { .views[VIEW_shadow_map] = state.gfx.shadow_tex, .samplers[SMP_shadow_smp] = state.gfx.shadow_smp };

    static vertex_t cape[CAPE_NUM_VERTS];
    knight_cape_vertices(&state.knight, cape);
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(cape), .dst.buffer = state.gfx.cape.vbuf });
    const int num_trail_verts = update_trail_buffer();

    if (state.help) {
        sdtx_canvas(sapp_widthf() / (sapp_dpi_scale() * 1.5f), sapp_heightf() / (sapp_dpi_scale() * 1.5f));
        sdtx_origin(1.5f, 1.5f);
        sdtx_color3b(255, 255, 255);
        sdtx_puts(knight_state_name(&state.knight));
        sdtx_puts(state.demo ? "  (demo)\n\n" : "\n\n");
        sdtx_color3b(30, 50, 80);
        // the keyboard help neither fits nor makes sense on phones
        const bool narrow = sapp_widthf() / sapp_dpi_scale() < 560.0f;
        sdtx_puts(narrow ? "Drag: orbit\nPinch: zoom\nTap: switch helmet\n" :
                  "WASD    run (Right Shift: walk)\n"
                  "Space   jump\n"
                  "LShift  attack, repeat for combo\n"
                  "K       whirlwind\n"
                  "L       block (hold)\n"
                  "C / V   cheer / dance\n"
                  "X       switch helmet\n"
                  "Mouse   orbit and zoom\n"
                  "Tab     demo mode\n"
                  "H       hide help\n");
    }

    sg_begin_pass(&state.gfx.shadow_pass);
    draw_meshes(state.gfx.shadow, true, false, &vs_params, 0);
    sg_end_pass();

    sg_begin_pass(&(sg_pass){ .action.colors[0].load_action = SG_LOADACTION_DONTCARE, .swapchain = sglue_swapchain(), .label = "display-pass" });
    draw_meshes(state.gfx.toon, false, true, &vs_params, &fs_params);
    draw_meshes(state.gfx.outline, false, false, &vs_params, 0);
    sg_apply_pipeline(state.gfx.ground);
    sg_apply_bindings(&shadow_bind);
    sg_apply_uniforms(UB_vs_params, &SG_RANGE(vs_params));
    sg_apply_uniforms(UB_fs_params, &SG_RANGE(fs_params));
    sg_draw(0, 4, 1);
    sg_apply_pipeline(state.gfx.sky);
    sg_apply_uniforms(UB_fs_params, &SG_RANGE(fs_params));
    sg_draw(0, 3, 1);
    if (num_trail_verts > 0) {
        sg_apply_pipeline(state.gfx.trail);
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = state.gfx.trail_buf });
        sg_apply_uniforms(UB_vs_params, &SG_RANGE(vs_params));
        sg_draw(0, num_trail_verts, 1);
    }
    sdtx_draw();
    sg_end_pass();
    sg_commit();
}

//=== input and demo mode =====================================================
typedef enum { DEMO_IDLE, DEMO_WALK, DEMO_RUN, DEMO_JUMP, DEMO_COMBO, DEMO_SPIN, DEMO_BLOCK, DEMO_CHEER, DEMO_DANCE } demo_t;

static void demo_input(knight_input_t* in, float dt) {
    static const struct { demo_t what; float dur; } steps[] = {
        { DEMO_IDLE, 3.0f }, { DEMO_WALK, 4.5f }, { DEMO_RUN, 3.0f }, { DEMO_JUMP, 1.4f }, { DEMO_RUN, 1.8f }, { DEMO_IDLE, 1.0f },
        { DEMO_COMBO, 2.6f }, { DEMO_BLOCK, 1.8f }, { DEMO_SPIN, 2.0f }, { DEMO_IDLE, 0.8f }, { DEMO_CHEER, 2.4f }, { DEMO_DANCE, 6.9f },
    };
    const bool start = state.script.time == 0;
    const demo_t what = steps[state.script.step].what;
    const float t = state.script.time;
    state.script.time += dt;
    if (state.script.time >= steps[state.script.step].dur) {
        state.script.step = (state.script.step + 1) % COUNTOF(steps);
        state.script.time = 0;
    }
    *in = (knight_input_t){ .face = true, .face_yaw = state.cam.yaw + 0.35f };
    switch (what) {
        case DEMO_WALK: case DEMO_RUN: case DEMO_JUMP: {
            // run in a circle
            const float radius = what == DEMO_WALK ? 1.1f : 2.2f;
            const vec3_t p = state.knight.pos;
            const float r = sqrtf(p.x * p.x + p.z * p.z);
            const vec3_t out = r > 0.05f ? v3(p.x / r, 0, p.z / r) : v3(1, 0, 0);
            in->move = norm3(mad3(v3(out.z, 0, -out.x), out, clampf((radius - r) * 1.5f, -1, 1)));
            in->run = what != DEMO_WALK;
            in->jump = start && what == DEMO_JUMP;
            break;
        }
        case DEMO_COMBO: in->attack = start || (t > 0.2f && t < 0.2f + dt) || (t > 0.6f && t < 0.6f + dt); break;
        case DEMO_SPIN: in->spin = start; break;
        case DEMO_BLOCK: in->block = true; break;
        case DEMO_CHEER: in->cheer = start; break;
        case DEMO_DANCE: in->dance = start || state.script.time == 0; break;
        default: break;
    }
}

static void player_input(knight_input_t* in) {
    const float x = (float)(state.keys[SAPP_KEYCODE_D] || state.keys[SAPP_KEYCODE_RIGHT]) - (float)(state.keys[SAPP_KEYCODE_A] || state.keys[SAPP_KEYCODE_LEFT]);
    const float y = (float)(state.keys[SAPP_KEYCODE_W] || state.keys[SAPP_KEYCODE_UP]) - (float)(state.keys[SAPP_KEYCODE_S] || state.keys[SAPP_KEYCODE_DOWN]);
    const vec3_t right = v3(cosf(state.cam.yaw), 0, -sinf(state.cam.yaw)), fwd = v3(-sinf(state.cam.yaw), 0, -cosf(state.cam.yaw));
    in->move = norm3(add3(mul3(right, x), mul3(fwd, y)));
    in->run = !state.keys[SAPP_KEYCODE_RIGHT_SHIFT];
    in->block = state.keys[SAPP_KEYCODE_L];
    in->face = false;
}

static void tick(float dt) {
    if (state.demo) { demo_input(&state.input, dt); } else { player_input(&state.input); }
    knight_update(&state.knight, &state.input, dt);
    state.input.jump = state.input.attack = state.input.spin = state.input.cheer = state.input.dance = false;
    const vec3_t target = add3(state.knight.pos, v3(0, 0.92f - state.knight.pos.y * 0.6f, 0));
    // there's less room for trailing behind in portrait mode
    state.cam.center = mix3(state.cam.center, target, dampf(5.0f * powf(portrait_factor(), -1.5f), dt));
}

// NOTE: atof() would add about 8 KB (gzipped) to the web version
static float float_arg(const char* name, float def) {
    if (!sargs_exists(name)) { return def; }
    const char* s = sargs_value(name);
    const float sign = *s == '-' ? -1.0f : 1.0f;
    if (*s == '-' || *s == '+') { s++; }
    float value = 0, scale = 1;
    for (; *s >= '0' && *s <= '9'; s++) { value = value * 10.0f + (float)(*s - '0'); }
    if (*s == '.') {
        for (s++; *s >= '0' && *s <= '9'; s++) { scale *= 0.1f; value += (float)(*s - '0') * scale; }
    }
    return sign * value;
}

// deterministic fast-forward into a specific animation frame
static void setup_freeze_frame(void) {
    const char* action = sargs_value("action");
    const float freeze = float_arg("freeze", 0.5f);
    const bool walk = 0 == strcmp(action, "walk"), run = 0 == strcmp(action, "run"), smash = 0 == strcmp(action, "smash");
    const int warmup = 60;
    for (int i = 0; i < warmup + (int)(freeze / TICK); i++) {
        const bool start = i == warmup;
        knight_input_t in = {
            .jump = start && 0 == strcmp(action, "jump"),
            .attack = (start && 0 == strcmp(action, "slash")) || (smash && i >= warmup),
            .spin = start && 0 == strcmp(action, "spin"),
            .cheer = start && 0 == strcmp(action, "cheer"),
            .dance = start && 0 == strcmp(action, "dance"),
            .block = 0 == strcmp(action, "block"),
            .move = (i >= warmup && (walk || run)) ? v3(0, 0, 1) : v3(0, 0, 0),
            .run = run,
        };
        knight_update(&state.knight, &in, TICK);
    }
    state.cam.center = add3(state.knight.pos, v3(0, 0.92f, 0));
    state.frozen = true;
    state.demo = false;
}

static void init(void) {
    sg_setup(&(sg_desc){ .environment = sglue_environment(), .logger.func = slog_func });
    sdtx_setup(&(sdtx_desc_t){ .fonts[0] = sdtx_font_kc854(), .logger.func = slog_func });
    init_gfx();
    knight_init(&state.knight);
    state.demo = true;
    state.help = !sargs_exists("nohelp");
    state.helmet = 0 == strcmp(sargs_value("helmet"), "round") ? HELMET_ROUND : HELMET_BUCKET;
    state.cam.yaw = vecmath_radians(float_arg("yaw", 28.0f));
    state.cam.pitch = vecmath_radians(float_arg("pitch", 12.0f));
    state.cam.dist = float_arg("dist", 5.2f);
    state.cam.center = v3(0, 0.92f, 0);
    knight_update(&state.knight, &(knight_input_t){ 0 }, TICK);
    if (sargs_exists("freeze")) { setup_freeze_frame(); }
}

static void frame(void) {
    if (!state.frozen) {
        state.accum += fminf((float)sapp_frame_duration(), 0.1f);
        while (state.accum >= TICK) { tick(TICK); state.accum -= TICK; }
    }
    render();
}

static void orbit_camera(float dx, float dy) {
    state.cam.yaw -= dx * 0.005f;
    state.cam.pitch = clampf(state.cam.pitch + dy * 0.005f, 0.01f, 1.4f);
}

static void zoom_camera(float scale) {
    state.cam.dist = clampf(state.cam.dist * scale, 1.8f, 12.0f);
}

static void switch_helmet(void) { state.helmet = (state.helmet + 1) % NUM_HELMETS; }

// drag to orbit, pinch to zoom, tap to switch the helmet
static void touch_camera(const sapp_event* ev) {
    const bool ended = ev->type == SAPP_EVENTTYPE_TOUCHES_ENDED || ev->type == SAPP_EVENTTYPE_TOUCHES_CANCELLED;
    int num = 0;
    float x = 0, y = 0, spread = 0;
    // in an 'ended' event, the changed touches are the ones that have just been lifted
    #define IS_ACTIVE(t) (!(ended && (t).changed))
    for (int i = 0; i < ev->num_touches; i++) {
        if (IS_ACTIVE(ev->touches[i])) { x += ev->touches[i].pos_x; y += ev->touches[i].pos_y; num++; }
    }
    if (num > 0) { x /= (float)num; y /= (float)num; }
    for (int i = 0; i < ev->num_touches; i++) {
        if (IS_ACTIVE(ev->touches[i])) { spread += hypotf(ev->touches[i].pos_x - x, ev->touches[i].pos_y - y); }
    }
    #undef IS_ACTIVE
    // only apply movement while the number of fingers stays the same, otherwise the center would jump
    if (ev->type == SAPP_EVENTTYPE_TOUCHES_MOVED && num == state.touch.num) {
        const float to_points = 1.0f / sapp_dpi_scale();
        orbit_camera((x - state.touch.x) * to_points, (y - state.touch.y) * to_points);
        if (num > 1 && spread > 1.0f) { zoom_camera(state.touch.spread / spread); }
    }
    // a tap is a single finger which hardly moves
    if (ev->type == SAPP_EVENTTYPE_TOUCHES_BEGAN) {
        state.tap.active = num == 1; state.tap.x = x; state.tap.y = y;
    } else if (ev->type == SAPP_EVENTTYPE_TOUCHES_MOVED) {
        if (hypotf(x - state.tap.x, y - state.tap.y) > 10.0f * sapp_dpi_scale()) { state.tap.active = false; }
    } else {
        if (state.tap.active && ev->type == SAPP_EVENTTYPE_TOUCHES_ENDED) { switch_helmet(); }
        state.tap.active = false;
    }
    state.touch.num = num; state.touch.x = x; state.touch.y = y; state.touch.spread = spread;
}

static void event(const sapp_event* ev) {
    switch (ev->type) {
        case SAPP_EVENTTYPE_KEY_DOWN:
            state.keys[ev->key_code] = true;
            if (ev->key_repeat) { break; }
            switch (ev->key_code) {
                case SAPP_KEYCODE_ESCAPE: if (!IS_WEB) { sapp_request_quit(); } return;
                case SAPP_KEYCODE_H: state.help = !state.help; return;
                case SAPP_KEYCODE_X: switch_helmet(); return;
                case SAPP_KEYCODE_TAB:
                    state.demo = !state.demo;
                    state.script.step = 0; state.script.time = 0;
                    state.input = (knight_input_t){ 0 };
                    return;
                default: break;
            }
            // any other key hands control over to the player
            if (state.demo) { state.demo = false; state.input = (knight_input_t){ 0 }; }
            switch (ev->key_code) {
                case SAPP_KEYCODE_SPACE: state.input.jump = true; break;
                case SAPP_KEYCODE_LEFT_SHIFT:
                case SAPP_KEYCODE_J: state.input.attack = true; break;
                case SAPP_KEYCODE_K: state.input.spin = true; break;
                case SAPP_KEYCODE_C: state.input.cheer = true; break;
                case SAPP_KEYCODE_V: state.input.dance = true; break;
                default: break;
            }
            break;
        case SAPP_EVENTTYPE_KEY_UP: state.keys[ev->key_code] = false; break;
        case SAPP_EVENTTYPE_UNFOCUSED: memset(state.keys, 0, sizeof(state.keys)); break;
        case SAPP_EVENTTYPE_MOUSE_DOWN: if (!IS_WEB) { sapp_lock_mouse(true); } break;
        case SAPP_EVENTTYPE_MOUSE_UP: if (!IS_WEB) { sapp_lock_mouse(false); } break;
        case SAPP_EVENTTYPE_MOUSE_MOVE:
            if (ev->modifiers & (SAPP_MODIFIER_LMB | SAPP_MODIFIER_RMB)) { orbit_camera(ev->mouse_dx, ev->mouse_dy); }
            break;
        case SAPP_EVENTTYPE_MOUSE_SCROLL: zoom_camera(1.0f - ev->scroll_y * 0.02f); break;
        case SAPP_EVENTTYPE_TOUCHES_BEGAN:
        case SAPP_EVENTTYPE_TOUCHES_MOVED:
        case SAPP_EVENTTYPE_TOUCHES_ENDED:
        case SAPP_EVENTTYPE_TOUCHES_CANCELLED: touch_camera(ev); break;
        default: break;
    }
}

static void cleanup(void) {
    sdtx_shutdown();
    sg_shutdown();
    sargs_shutdown();
}

// NOTE: the web version never quits, without the callback the cleanup code isn't linked
sapp_desc sokol_main(int argc, char* argv[]) {
    sargs_setup(&(sargs_desc){ .argc = argc, .argv = argv });
    return (sapp_desc){
        .init_cb = init, .frame_cb = frame, .cleanup_cb = IS_WEB ? 0 : cleanup, .event_cb = event,
        .width = 1024, .height = 768,
        .sample_count = 4,
        .high_dpi = true,
        .window_title = "Sokol Knight",
        .icon.sokol_default = true,
        .logger.func = slog_func,
    };
}
