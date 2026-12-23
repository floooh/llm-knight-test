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
#include <stdlib.h>
#include <string.h>
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_log.h"
#include "sokol_glue.h"
#include "sokol_args.h"
#include "sokol_debugtext.h"
#include "knight.h"
#include "demo.h"
#include "crowd.h"
#include "cape.h"
#include "knight.glsl.h"

#define SHADOWMAP_SIZE (2048)
#define TRAIL_SUBDIV (6)
#define TRAIL_MAX_VERTS (((TRAIL_SAMPLES - 1) * TRAIL_SUBDIV + 1) * 2)
#define TICK (1.0f / 120.0f)
#define ARENA_RADIUS (5.8f)
#define DEFAULT_CROWD_SIZE (400)
#define CROWD_CAM_DIST (11.5f)
#define CROWD_CAM_PITCH (20.0f)
#define DEMO_MIN_VIEW_TIME (20.0f)      // see tick()

// in the browser, ESC and pointer lock are better left alone
#if defined(__EMSCRIPTEN__)
#define IS_WEB (true)
#else
#define IS_WEB (false)
#endif

typedef struct { float pos[3], alpha, across; } trail_vertex_t;
typedef struct { sg_buffer vbuf, ibuf; int num_indices, num_shadow_indices; } drawable_t;
// one pipeline for the static scenery, and one for the knights
typedef struct { sg_pipeline scene, knights; } pipelines_t;

typedef enum { HELMET_BUCKET, HELMET_ROUND } helmet_t;

static struct {
    struct {
        sg_pass shadow_pass;
        pipelines_t shadow, toon, outline;
        sg_pipeline ground_shadow, sky, ground, trail;
        sg_view shadow_tex, pose_tex;
        sg_sampler shadow_smp, data_smp;
        sg_image pose_img;
        sg_buffer instances, trail_buf;
        drawable_t grass, scene;
        // the full detail body and helmets are separate, the lower levels are combined into a single mesh
        drawable_t body, helmets[NUM_HELMETS], cape, combined[NUM_HELMETS][NUM_LODS - 1];
    } gfx;
    knight_t* player;
    knight_input_t input;
    struct { float yaw, pitch, dist; vec3_t center; } cam;
    struct { bool active; float pitch, dist; } cam_move;   // automatic camera movement
    struct { int num; float x, y, spread; } touch;  // center and spread of all active touches
    struct { bool active; int num; float x, y, spread; } tap;
    bool keys[SAPP_MAX_KEYCODES];
    bool frozen, demo, help, warmed_up;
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

// frees the mesh
static drawable_t make_drawable(mesh_t mesh, const char* vertices_label, const char* indices_label) {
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

static mesh_t build_mesh(void (*build)(mesh_t*)) {
    mesh_t mesh = { 0 };
    build(&mesh);
    return mesh;
}

static drawable_t make_combined_knight(int helmet, int lod) {
    mesh_t mesh = { 0 };
    mesh_set_lod(lod);
    knight_mesh_build(&mesh);
    if (helmet == HELMET_BUCKET) { knight_bucket_helmet_build(&mesh); } else { knight_round_helmet_build(&mesh); }
    mesh_set_lod(0);
    cape_mesh_build(&mesh, lod);
    return make_drawable(mesh, "knight-lod-vertices", "knight-lod-indices");
}

static void full_cape_build(mesh_t* m) { cape_mesh_build(m, 0); }

static void init_gfx(void) {
    const sg_backend backend = sg_query_backend();
    state.gfx.body = make_drawable(build_mesh(knight_mesh_build), "knight-vertices", "knight-indices");
    state.gfx.helmets[HELMET_BUCKET] = make_drawable(build_mesh(knight_bucket_helmet_build), "bucket-helmet-vertices", "bucket-helmet-indices");
    state.gfx.helmets[HELMET_ROUND] = make_drawable(build_mesh(knight_round_helmet_build), "round-helmet-vertices", "round-helmet-indices");
    state.gfx.cape = make_drawable(build_mesh(full_cape_build), "cape-vertices", "cape-indices");
    for (int i = 0; i < NUM_HELMETS; i++) {
        for (int lod = 1; lod < NUM_LODS; lod++) { state.gfx.combined[i][lod - 1] = make_combined_knight(i, lod); }
    }
    state.gfx.grass = make_drawable(build_mesh(grass_mesh_build), "grass-vertices", "grass-indices");
    state.gfx.scene = make_drawable(build_mesh(scene_mesh_build), "scene-vertices", "scene-indices");
    state.gfx.instances = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .size = MAX_KNIGHTS * sizeof(instance_t),
        .label = "knight-instances",
    });
    state.gfx.pose_img = sg_make_image(&(sg_image_desc){
        .usage.write_transient = true,
        .width = POSE_WIDTH, .height = MAX_KNIGHTS,
        .pixel_format = SG_PIXELFORMAT_RGBA32F,
        .label = "knight-poses",
    });
    state.gfx.pose_tex = sg_make_view(&(sg_view_desc){ .texture.image = state.gfx.pose_img, .label = "knight-poses" });
    state.gfx.data_smp = sg_make_sampler(&(sg_sampler_desc){ .label = "data-sampler" });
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

    // instanced rendering for the knights
    const sg_vertex_buffer_layout_state inst_layout = { .stride = sizeof(instance_t), .step_func = SG_VERTEXSTEP_PER_INSTANCE };
    const sg_vertex_attr_state attr_inst = { .buffer_index = 1, .format = SG_VERTEXFORMAT_FLOAT4 };

    sg_pipeline_desc desc = {
        .shader = sg_make_shader(shadow_shader_desc(backend)),
        .layout.attrs[ATTR_shadow_pos] = attr_pos,
        .cull_mode = SG_CULLMODE_FRONT,
        .sample_count = 1,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH,
        .colors[0].pixel_format = SG_PIXELFORMAT_NONE,
        .label = "scene-shadow-pipeline",
    };
    state.gfx.shadow.scene = make_mesh_pipeline(desc);
    desc.shader = sg_make_shader(knight_shadow_shader_desc(backend));
    desc.layout = (sg_vertex_layout_state){
        .buffers[1] = inst_layout,
        .attrs = { [ATTR_knight_shadow_pos] = attr_pos, [ATTR_knight_shadow_skin] = attr_skin, [ATTR_knight_shadow_inst] = attr_inst },
    };
    desc.label = "knight-shadow-pipeline";
    state.gfx.shadow.knights = make_mesh_pipeline(desc);

    desc = (sg_pipeline_desc){
        .shader = sg_make_shader(toon_shader_desc(backend)),
        .layout.attrs = { [ATTR_toon_pos] = attr_pos, [ATTR_toon_normal] = attr_normal, [ATTR_toon_color0] = attr_color },
        .cull_mode = SG_CULLMODE_BACK,
        .label = "scene-toon-pipeline",
    };
    state.gfx.toon.scene = make_mesh_pipeline(desc);
    desc.shader = sg_make_shader(knight_toon_shader_desc(backend));
    desc.layout = (sg_vertex_layout_state){
        .buffers[1] = inst_layout,
        .attrs = {
            [ATTR_knight_toon_pos] = attr_pos,
            [ATTR_knight_toon_skin] = attr_skin,
            [ATTR_knight_toon_inst] = attr_inst,
            [ATTR_knight_toon_normal] = attr_normal,
            [ATTR_knight_toon_color0] = attr_color,
        },
    };
    desc.label = "knight-toon-pipeline";
    state.gfx.toon.knights = make_mesh_pipeline(desc);

    desc = (sg_pipeline_desc){
        .shader = sg_make_shader(outline_shader_desc(backend)),
        .layout.attrs = { [ATTR_outline_pos] = attr_pos, [ATTR_outline_onormal] = attr_onormal, [ATTR_outline_color0] = attr_color },
        .cull_mode = SG_CULLMODE_FRONT,
        .label = "scene-outline-pipeline",
    };
    state.gfx.outline.scene = make_mesh_pipeline(desc);
    desc.shader = sg_make_shader(knight_outline_shader_desc(backend));
    desc.layout = (sg_vertex_layout_state){
        .buffers[1] = inst_layout,
        .attrs = {
            [ATTR_knight_outline_pos] = attr_pos,
            [ATTR_knight_outline_skin] = attr_skin,
            [ATTR_knight_outline_inst] = attr_inst,
            [ATTR_knight_outline_onormal] = attr_onormal,
            [ATTR_knight_outline_color0] = attr_color,
        },
    };
    desc.label = "knight-outline-pipeline";
    state.gfx.outline.knights = make_mesh_pipeline(desc);

    // flat shadows on the ground for the crowd, the stencil test makes sure that each pixel is only darkened once
    const sg_stencil_face_state stencil = { .compare = SG_COMPAREFUNC_EQUAL, .pass_op = SG_STENCILOP_INCR_CLAMP };
    state.gfx.ground_shadow = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(ground_shadow_shader_desc(backend)),
        .layout = {
            .buffers = { [0].stride = sizeof(vertex_t), [1] = inst_layout },
            .attrs = { [ATTR_ground_shadow_pos] = attr_pos, [ATTR_ground_shadow_skin] = attr_skin, [ATTR_ground_shadow_inst] = attr_inst },
        },
        .index_type = SG_INDEXTYPE_UINT16,
        .depth.compare = SG_COMPAREFUNC_LESS_EQUAL,
        .stencil = { .enabled = true, .front = stencil, .back = stencil, .read_mask = 0xFF, .write_mask = 0xFF, .ref = 0 },
        .colors[0].blend = {
            .enabled = true,
            .src_factor_rgb = SG_BLENDFACTOR_DST_COLOR, .dst_factor_rgb = SG_BLENDFACTOR_ZERO,
            .src_factor_alpha = SG_BLENDFACTOR_ZERO, .dst_factor_alpha = SG_BLENDFACTOR_ONE,
        },
        .label = "ground-shadow-pipeline",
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
    const knight_t* k = state.player;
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

typedef batch_t batches_t[NUM_HELMETS][NUM_LODS];
typedef struct { const vs_params_t* vs; const fs_params_t* fs; } params_t;     // fs is optional

static void apply_params(params_t params) {
    sg_apply_uniforms(UB_vs_params, &(sg_range){ params.vs, sizeof(*params.vs) });
    if (params.fs) { sg_apply_uniforms(UB_fs_params, &(sg_range){ params.fs, sizeof(*params.fs) }); }
}

static void bind_shadow_map(sg_bindings* bind) {
    bind->views[VIEW_shadow_map] = state.gfx.shadow_tex;
    bind->samplers[SMP_shadow_smp] = state.gfx.shadow_smp;
}

static void draw_scene(sg_pipeline pip, bool textured, params_t params) {
    sg_apply_pipeline(pip);
    const drawable_t* items[] = { &state.gfx.grass, &state.gfx.scene };
    // rocks and trees would be in the way of the crowd
    for (int i = 0; i < (state.crowd.on ? 1 : 2); i++) {
        sg_bindings bind = { .vertex_buffers[0] = items[i]->vbuf, .index_buffer = items[i]->ibuf };
        if (textured) { bind_shadow_map(&bind); }
        sg_apply_bindings(&bind);
        if (i == 0) { apply_params(params); }
        sg_draw(0, items[i]->num_indices, 1);
    }
}

// expects that a pipeline has been set
static void draw_batch(const drawable_t* mesh, bool textured, bool shadow_pass, batch_t batch, params_t params) {
    sg_bindings bind = {
        .vertex_buffers = { mesh->vbuf, state.gfx.instances },
        .vertex_buffer_offsets[1] = batch.first * (int)sizeof(instance_t),
        .index_buffer = mesh->ibuf,
        .views = { [VIEW_pose_tex] = state.gfx.pose_tex, [VIEW_cape_tex] = cape_texture() },
        .samplers[SMP_data_smp] = state.gfx.data_smp,
    };
    if (textured) { bind_shadow_map(&bind); }
    sg_apply_bindings(&bind);
    apply_params(params);
    sg_draw(0, shadow_pass ? mesh->num_shadow_indices : mesh->num_indices, batch.num);
}

static void draw_full_detail(int helmet, bool textured, bool shadow_pass, batch_t batch, params_t params) {
    draw_batch(&state.gfx.body, textured, shadow_pass, batch, params);
    draw_batch(&state.gfx.helmets[helmet], textured, shadow_pass, batch, params);
    draw_batch(&state.gfx.cape, textured, shadow_pass, batch, params);
}

static void draw_player(sg_pipeline pip, bool textured, bool shadow_pass, params_t params) {
    sg_apply_pipeline(pip);
    draw_full_detail(state.helmet, textured, shadow_pass, (batch_t){ .first = 0, .num = 1 }, params);
}

static void draw_crowd(sg_pipeline pip, bool textured, int min_lod, batches_t batches, params_t params) {
    if (!state.crowd.on) { return; }
    sg_apply_pipeline(pip);
    for (int helmet = 0; helmet < NUM_HELMETS; helmet++) {
        for (int i = 0; i < NUM_LODS; i++) {
            const batch_t batch = batches[helmet][i];
            const int lod = i > min_lod ? i : min_lod;
            if (batch.num == 0) { continue; }
            if (lod == 0) { draw_full_detail(helmet, textured, false, batch, params); }
            else { draw_batch(&state.gfx.combined[helmet][lod - 1], textured, false, batch, params); }
        }
    }
}

static int num_knights(void) { return state.crowd.on ? state.crowd.size : 1; }

// everything the shaders need to know about the current state of the knights
static void upload_knights(const crowd_view_t* view, batches_t batches) {
    static texel_t poses[MAX_KNIGHTS * POSE_WIDTH];
    const int num = num_knights();
    crowd_write_poses(num, poses);
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { poses, (size_t)(num * POSE_WIDTH) * sizeof(texel_t) },
        .dst.image = state.gfx.pose_img,
        .size = { .width = POSE_WIDTH, .height = num, .num_slices = 1 },
    });
    static instance_t instances[MAX_KNIGHTS];
    const int num_instances = crowd_visible(num, state.helmet, view, instances, batches);
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { instances, (size_t)num_instances * sizeof(instance_t) },
        .dst.buffer = state.gfx.instances,
    });
    cape_update(crowd_knights(), num, state.gfx.pose_tex, state.cape_dt);
    state.cape_dt = 0;
}

static vec4_t v4(vec3_t v, float w) { return (vec4_t){ v.x, v.y, v.z, w }; }

// 1.0 in landscape mode, and less the narrower the window gets in portrait mode
static float portrait_factor(void) { return fminf(sapp_widthf() / sapp_heightf(), 1.0f); }

static void render(void) {
    const float aspect = sapp_widthf() / sapp_heightf();
    const float tan_fov = tanf(vecmath_radians(36.0f) * 0.5f);
    const float shake = state.player->shake * 0.05f, st = state.player->time;
    const vec3_t center = add3(state.cam.center, v3(shake * sinf(st * 71.0f), shake * sinf(st * 83.0f), shake * sinf(st * 67.0f)));
    const vec3_t back = v3(sinf(state.cam.yaw) * cosf(state.cam.pitch), sinf(state.cam.pitch), cosf(state.cam.yaw) * cosf(state.cam.pitch));
    // move the camera back in portrait mode, otherwise the knight doesn't fit into the frame
    const float cam_dist = state.cam.dist * powf(portrait_factor(), -0.7f);
    const vec3_t eye = mad3(center, back, cam_dist);
    const vec3_t right = norm3(cross3(v3(0, 1, 0), back)), up = cross3(back, right);
    const mat44_t view = mat44_look_at_rh(eye, center, v3(0, 1, 0));
    const mat44_t proj = mat44_perspective_fov_rh(vecmath_radians(36.0f), aspect, 0.1f, 250.0f);

    // the shadow map follows the knight
    const vec3_t light_dir = norm3(v3(-0.55f, 0.95f, 0.60f));
    const vec3_t focus = v3(state.player->pos.x, 0.8f, state.player->pos.z);
    const mat44_t light_view = mat44_look_at_rh(mad3(focus, light_dir, 20.0f), focus, v3(0, 1, 0));
    const mat44_t light_proj = mat44_ortho_off_center_rh(-3.6f, 3.6f, -3.6f, 3.6f, 1.0f, 40.0f);

    static vs_params_t vs_params;
    vs_params.view_proj = mul44(view, proj);
    vs_params.light_view_proj = mul44(light_view, light_proj);
    // see through the fog when the camera is far away from the center of the crowd
    const float extra_view = state.crowd.on ? fmaxf(cam_dist - 5.0f, 0.0f) : 0.0f;
    const vec4_t fog_range = { 25.0f + extra_view, 110.0f + extra_view, 0, 0 };
    vs_params.outline = (vec4_t){ 0.0026f, fog_range.x, fog_range.y, 0 };
    vs_params.light = v4(light_dir, 0);
    const fs_params_t fs_params = {
        .light_dir = v4(light_dir, 0),
        .eye_pos = v4(eye, 1),
        .fog_range = fog_range,
        .horizon = { 0.70f, 0.83f, 0.88f, 1 },
        .zenith = { 0.10f, 0.36f, 0.78f, 1 },
        .cam_right = v4(mul3(right, tan_fov * aspect), 0),
        .cam_up = v4(mul3(up, tan_fov), 0),
        .cam_fwd = v4(mul3(back, -1), 0),
    };
    const sg_bindings shadow_bind = { .views[VIEW_shadow_map] = state.gfx.shadow_tex, .samplers[SMP_shadow_smp] = state.gfx.shadow_smp };

    batches_t batches;
    upload_knights(&(crowd_view_t){ .eye = eye, .right = right, .up = up, .fwd = mul3(back, -1), .tan_x = tan_fov * aspect, .tan_y = tan_fov }, batches);
    const int num_trail_verts = update_trail_buffer();

    if (state.help) {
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

    sg_begin_pass(&state.gfx.shadow_pass);
    const params_t params = { &vs_params, &fs_params }, vs_only = { &vs_params, 0 };
    draw_player(state.gfx.shadow.knights, false, true, vs_only);
    draw_scene(state.gfx.shadow.scene, false, vs_only);
    sg_end_pass();

    sg_begin_pass(&(sg_pass){ .action.colors[0].load_action = SG_LOADACTION_DONTCARE, .swapchain = sglue_swapchain(), .label = "display-pass" });
    draw_player(state.gfx.toon.knights, true, false, params);
    draw_crowd(state.gfx.toon.knights, true, 0, batches, params);
    draw_scene(state.gfx.toon.scene, true, params);
    draw_player(state.gfx.outline.knights, false, false, vs_only);
    draw_crowd(state.gfx.outline.knights, false, 0, batches, vs_only);
    draw_scene(state.gfx.outline.scene, false, vs_only);
    sg_apply_pipeline(state.gfx.ground);
    sg_apply_bindings(&shadow_bind);
    sg_apply_uniforms(UB_vs_params, &SG_RANGE(vs_params));
    sg_apply_uniforms(UB_fs_params, &SG_RANGE(fs_params));
    sg_draw(0, 4, 1);
    draw_crowd(state.gfx.ground_shadow, false, 1, batches, vs_only);
    if (!state.warmed_up) {
        // browsers compile shaders when they are used for the first time, do this before the crowd is needed
        state.warmed_up = true;
        sg_apply_pipeline(state.gfx.ground_shadow);
        draw_batch(&state.gfx.cape, false, false, (batch_t){ .first = 0, .num = 1 }, vs_only);
    }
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

//=== input ==================================================================
static void player_input(knight_input_t* in) {
    const float x = (float)(state.keys[SAPP_KEYCODE_D] || state.keys[SAPP_KEYCODE_RIGHT]) - (float)(state.keys[SAPP_KEYCODE_A] || state.keys[SAPP_KEYCODE_LEFT]);
    const float y = (float)(state.keys[SAPP_KEYCODE_W] || state.keys[SAPP_KEYCODE_UP]) - (float)(state.keys[SAPP_KEYCODE_S] || state.keys[SAPP_KEYCODE_DOWN]);
    const vec3_t right = v3(cosf(state.cam.yaw), 0, -sinf(state.cam.yaw)), fwd = v3(-sinf(state.cam.yaw), 0, -cosf(state.cam.yaw));
    in->move = norm3(add3(mul3(right, x), mul3(fwd, y)));
    in->run = !state.keys[SAPP_KEYCODE_RIGHT_SHIFT];
    in->block = state.keys[SAPP_KEYCODE_L];
    in->face = false;
}

static void move_camera(float pitch, float dist) {
    state.cam_move.active = true;
    state.cam_move.pitch = pitch;
    state.cam_move.dist = dist;
}

static void show_crowd_view(void) {
    state.crowd.old_pitch = state.cam_move.active ? state.cam_move.pitch : state.cam.pitch;
    state.crowd.old_dist = state.cam_move.active ? state.cam_move.dist : state.cam.dist;
    move_camera(vecmath_radians(CROWD_CAM_PITCH), CROWD_CAM_DIST);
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
        if (len3(state.player->pos) > ARENA_RADIUS) {
            cape_reset(0);
            state.cam.center = v3(0, 0.92f, 0);
            state.player->pos = v3(0, 0, 0);
        }
        move_camera(state.crowd.old_pitch, state.crowd.old_dist);
    }
}

static void tick(float dt) {
    if (state.demo) {
        demo_input(&state.script, state.player, &state.input, state.cam.yaw + 0.35f, dt);
        state.view_time += dt;
        // switch between a single knight and the crowd at the end of the demo loop
        const bool loop_end = state.script.step == 0 && state.script.time == 0;
        if (loop_end && state.view_time > DEMO_MIN_VIEW_TIME) { toggle_crowd(); }
    } else {
        player_input(&state.input);
    }
    // in the crowd, the AI plays the demo
    crowd_update(state.demo && state.crowd.on ? 0 : &state.input, state.crowd.on, dt);
    state.cape_dt += dt;
    state.input.jump = state.input.attack = state.input.spin = state.input.cheer = state.input.dance = false;
    const vec3_t target = add3(state.player->pos, v3(0, 0.92f - state.player->pos.y * 0.6f, 0));
    // there's less room for trailing behind in portrait mode
    state.cam.center = mix3(state.cam.center, target, dampf(5.0f * powf(portrait_factor(), -1.5f), dt));
    if (state.cam_move.active) {
        const float f = dampf(3.0f, dt);
        state.cam.pitch = mixf(state.cam.pitch, state.cam_move.pitch, f);
        state.cam.dist = mixf(state.cam.dist, state.cam_move.dist, f);
        if (fabsf(state.cam.dist - state.cam_move.dist) < 0.005f) { state.cam_move.active = false; }
    }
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

// Plays an action and then freezes the simulation. NOTE: this isn't a fast-forward because
// the capes are simulated on the GPU once per frame.
static void tick_freeze_frame(void) {
    const char* action = sargs_value("action");
    const int warmup = 60;
    const bool warm = state.freeze_tick >= warmup, start = state.freeze_tick == warmup;
    const bool walk = 0 == strcmp(action, "walk"), run = 0 == strcmp(action, "run"), smash = 0 == strcmp(action, "smash");
    const knight_input_t in = {
        .jump = start && 0 == strcmp(action, "jump"),
        .attack = (start && 0 == strcmp(action, "slash")) || (smash && warm),
        .spin = start && 0 == strcmp(action, "spin"),
        .cheer = start && 0 == strcmp(action, "cheer"),
        .dance = start && 0 == strcmp(action, "dance"),
        .block = 0 == strcmp(action, "block"),
        .move = (warm && (walk || run)) ? v3(0, 0, 1) : v3(0, 0, 0),
        .run = run,
    };
    crowd_update(&in, state.crowd.on, TICK);
    state.cape_dt += TICK;
    state.cam.center = add3(state.player->pos, v3(0, 0.92f, 0));
    const bool fall = 0 == strcmp(action, "fall");
    if (start && (fall || 0 == strcmp(action, "hit"))) { knight_hit(state.player, v3(0, 0, 5), fall ? 3.0f : 1.0f); }
    state.freeze_tick++;
    state.frozen = state.freeze_tick >= warmup + (int)(float_arg("freeze", 0.5f) / TICK);
}

static void init(void) {
    sg_setup(&(sg_desc){ .environment = sglue_environment(), .logger.func = slog_func });
    sdtx_setup(&(sdtx_desc_t){ .fonts[0] = sdtx_font_kc854(), .logger.func = slog_func });
    init_gfx();
    cape_init(0 == strcmp(sargs_value("cape"), "simple"));
    state.crowd.on = sargs_exists("crowd");
    state.crowd.size = (int)float_arg("crowd", DEFAULT_CROWD_SIZE);
    if (state.crowd.size < 2) { state.crowd.size = DEFAULT_CROWD_SIZE; }
    if (state.crowd.size > MAX_KNIGHTS) { state.crowd.size = MAX_KNIGHTS; }
    crowd_init(state.crowd.size);
    cape_reset(0);
    state.player = &crowd_knights()[0];
    state.player->max_radius = state.crowd.on ? CROWD_RADIUS : ARENA_RADIUS;
    state.demo = !sargs_exists("freeze");
    state.help = !sargs_exists("nohelp");
    state.helmet = 0 == strcmp(sargs_value("helmet"), "round") ? HELMET_ROUND : HELMET_BUCKET;
    state.cam.yaw = vecmath_radians(float_arg("yaw", 28.0f));
    state.cam.pitch = vecmath_radians(float_arg("pitch", 12.0f));
    state.cam.dist = float_arg("dist", 5.2f);
    state.cam.center = v3(0, 0.92f, 0);
    if (state.crowd.on) {
        state.crowd.old_pitch = vecmath_radians(12.0f);
        state.crowd.old_dist = 5.2f;
        if (!sargs_exists("dist")) { state.cam.dist = CROWD_CAM_DIST; }
        if (!sargs_exists("pitch")) { state.cam.pitch = vecmath_radians(CROWD_CAM_PITCH); }
    }
}

static void frame(void) {
    if (sargs_exists("freeze")) {
        // always the same number of steps per frame, so that the result is always the same
        for (int i = 0; i < 2 && !state.frozen; i++) { tick_freeze_frame(); }
    } else {
        state.accum += fminf((float)sapp_frame_duration(), 0.1f);
        while (state.accum >= TICK) { tick(TICK); state.accum -= TICK; }
    }
    render();
}

static void orbit_camera(float dx, float dy) {
    state.cam_move.active = false;
    state.cam.yaw -= dx * 0.005f;
    state.cam.pitch = clampf(state.cam.pitch + dy * 0.005f, 0.01f, 1.4f);
}

static void zoom_camera(float scale) {
    state.cam_move.active = false;
    state.cam.dist = clampf(state.cam.dist * scale, 1.8f, state.crowd.on ? 30.0f * powf(portrait_factor(), 0.7f) : 12.0f);
}

static void switch_helmet(void) { state.helmet = (state.helmet + 1) % NUM_HELMETS; }

// drag to orbit, pinch to zoom, tap to switch the helmet, two-finger tap for many knights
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
    // in a tap the fingers hardly move, it ends when all fingers are lifted
    if (ev->type == SAPP_EVENTTYPE_TOUCHES_MOVED) {
        const float max_move = 10.0f * sapp_dpi_scale();
        if (hypotf(x - state.tap.x, y - state.tap.y) > max_move || fabsf(spread - state.tap.spread) > max_move) { state.tap.active = false; }
    } else {
        if (ev->type == SAPP_EVENTTYPE_TOUCHES_BEGAN && state.touch.num == 0) { state.tap.active = true; state.tap.num = 0; }
        if (ev->type == SAPP_EVENTTYPE_TOUCHES_CANCELLED) { state.tap.active = false; }
        if (num > state.tap.num) { state.tap.num = num; }
        state.tap.x = x; state.tap.y = y; state.tap.spread = spread;
        if (num == 0 && state.tap.active) {
            state.tap.active = false;
            if (state.tap.num == 1) { switch_helmet(); }
            if (state.tap.num == 2) { toggle_crowd(); }
        }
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
                case SAPP_KEYCODE_M: toggle_crowd(); return;
                case SAPP_KEYCODE_TAB:
                    state.demo = !state.demo;
                    state.script = (demo_t){ 0 };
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
        .depth_format = SAPP_PIXELFORMAT_DEPTH_STENCIL,     // stencil is used for the shadows of the crowd
        .high_dpi = true,
        .window_title = "Sokol Knight",
        .icon.sokol_default = true,
        .logger.func = slog_func,
    };
}
