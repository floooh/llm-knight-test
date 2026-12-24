// DISCLAIMER: this file is LLM generated
#include <stdlib.h>
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_log.h"
#include "sokol_glue.h"
#include "sokol_debugtext.h"
#include "gfx/gfx.h"
#include "knight/cape.h"
#include "knight/knight_mesh.h"
#include "scenery/scene_mesh.h"
#include "knight.glsl.h"

#define SHADOWMAP_SIZE (2048)
#define TRAIL_SUBDIV (6)
#define TRAIL_MAX_VERTS (((TRAIL_SAMPLES - 1) * TRAIL_SUBDIV + 1) * 2)

typedef struct { float pos[3], alpha, across; } trail_vertex_t;
typedef struct { sg_buffer vbuf, ibuf; int num_indices, num_shadow_indices; } drawable_t;
// one pipeline for the static scenery, and one for the knights
typedef struct { sg_pipeline scene, knights; } pipelines_t;

static struct {
    gfx_frame_t frame;      // what is currently drawn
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
    bool warmed_up;
} state;

static bool is_crowd(void) {
    return state.frame.num_knights > 1;
}

//=== setup ===================================================================
// vertex attributes of vertex_t, each shader only uses some of them
static const sg_vertex_attr_state attr_pos = { .offset = offsetof(vertex_t, pos), .format = SG_VERTEXFORMAT_FLOAT3 };
static const sg_vertex_attr_state attr_normal = {
    .offset = offsetof(vertex_t, normal),
    .format = SG_VERTEXFORMAT_BYTE4N,
};
static const sg_vertex_attr_state attr_onormal = {
    .offset = offsetof(vertex_t, outline),
    .format = SG_VERTEXFORMAT_BYTE4N,
};
static const sg_vertex_attr_state attr_color = {
    .offset = offsetof(vertex_t, color),
    .format = SG_VERTEXFORMAT_UBYTE4N,
};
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
        .vbuf = sg_make_buffer(&(sg_buffer_desc){
            .data = { mesh.verts, (size_t)mesh.num_verts * sizeof(vertex_t) },
            .label = vertices_label,
        }),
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
    if (helmet == HELMET_BUCKET) {
        knight_bucket_helmet_build(&mesh);
    } else {
        knight_round_helmet_build(&mesh);
    }
    mesh_set_lod(0);
    cape_mesh_build(&mesh, lod);
    return make_drawable(mesh, "knight-lod-vertices", "knight-lod-indices");
}

static void full_cape_build(mesh_t* m) {
    cape_mesh_build(m, 0);
}

void gfx_init(void) {
    sg_setup(&(sg_desc){ .environment = sglue_environment(), .logger.func = slog_func });
    sdtx_setup(&(sdtx_desc_t){ .fonts[0] = sdtx_font_kc854(), .logger.func = slog_func });
    const sg_backend backend = sg_query_backend();
    state.body = make_drawable(build_mesh(knight_mesh_build), "knight-vertices", "knight-indices");
    state.helmets[HELMET_BUCKET] = make_drawable(
        build_mesh(knight_bucket_helmet_build), "bucket-helmet-vertices", "bucket-helmet-indices"
    );
    state.helmets[HELMET_ROUND] = make_drawable(
        build_mesh(knight_round_helmet_build), "round-helmet-vertices", "round-helmet-indices"
    );
    state.cape = make_drawable(build_mesh(full_cape_build), "cape-vertices", "cape-indices");
    for (int i = 0; i < NUM_HELMETS; i++) {
        for (int lod = 1; lod < NUM_LODS; lod++) {
            state.combined[i][lod - 1] = make_combined_knight(i, lod);
        }
    }
    state.grass = make_drawable(build_mesh(grass_mesh_build), "grass-vertices", "grass-indices");
    state.scene = make_drawable(build_mesh(scene_mesh_build), "scene-vertices", "scene-indices");
    state.instances = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .size = MAX_KNIGHTS * sizeof(instance_t),
        .label = "knight-instances",
    });
    state.pose_img = sg_make_image(&(sg_image_desc){
        .usage.write_transient = true,
        .width = POSE_WIDTH,
        .height = MAX_KNIGHTS,
        .pixel_format = SG_PIXELFORMAT_RGBA32F,
        .label = "knight-poses",
    });
    state.pose_tex = sg_make_view(&(sg_view_desc){ .texture.image = state.pose_img, .label = "knight-poses" });
    state.data_smp = sg_make_sampler(&(sg_sampler_desc){ .label = "data-sampler" });
    state.trail_buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .size = TRAIL_MAX_VERTS * sizeof(trail_vertex_t),
        .label = "trail-vertices",
    });

    const sg_image shadow_img = sg_make_image(&(sg_image_desc){
        .usage.depth_stencil_attachment = true,
        .width = SHADOWMAP_SIZE,
        .height = SHADOWMAP_SIZE,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
        .sample_count = 1,
        .label = "shadow-map",
    });
    state.shadow_pass = (sg_pass){
        .action.depth = {
            .load_action = SG_LOADACTION_CLEAR,
            .store_action = SG_STOREACTION_STORE,
            .clear_value = 1.0f,
        },
        .attachments.depth_stencil = sg_make_view(&(sg_view_desc){
            .depth_stencil_attachment.image = shadow_img,
            .label = "shadow-attachment",
        }),
        .label = "shadow-pass",
    };
    state.shadow_tex = sg_make_view(&(sg_view_desc){ .texture.image = shadow_img, .label = "shadow-texture" });
    state.shadow_smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_LINEAR,
        .mag_filter = SG_FILTER_LINEAR,
        .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
        .wrap_v = SG_WRAP_CLAMP_TO_EDGE,
        .compare = SG_COMPAREFUNC_LESS,
        .label = "shadow-sampler",
    });

    // instanced rendering for the knights
    const sg_vertex_buffer_layout_state inst_layout = {
        .stride = sizeof(instance_t),
        .step_func = SG_VERTEXSTEP_PER_INSTANCE,
    };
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
    state.shadow.scene = make_mesh_pipeline(desc);
    desc.shader = sg_make_shader(knight_shadow_shader_desc(backend));
    desc.layout = (sg_vertex_layout_state){
        .buffers[1] = inst_layout,
        .attrs = {
            [ATTR_knight_shadow_pos] = attr_pos,
            [ATTR_knight_shadow_skin] = attr_skin,
            [ATTR_knight_shadow_inst] = attr_inst,
        },
    };
    desc.label = "knight-shadow-pipeline";
    state.shadow.knights = make_mesh_pipeline(desc);

    desc = (sg_pipeline_desc){
        .shader = sg_make_shader(toon_shader_desc(backend)),
        .layout.attrs = {
            [ATTR_toon_pos] = attr_pos,
            [ATTR_toon_normal] = attr_normal,
            [ATTR_toon_color0] = attr_color,
        },
        .cull_mode = SG_CULLMODE_BACK,
        .label = "scene-toon-pipeline",
    };
    state.toon.scene = make_mesh_pipeline(desc);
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
    state.toon.knights = make_mesh_pipeline(desc);

    desc = (sg_pipeline_desc){
        .shader = sg_make_shader(outline_shader_desc(backend)),
        .layout.attrs = {
            [ATTR_outline_pos] = attr_pos,
            [ATTR_outline_onormal] = attr_onormal,
            [ATTR_outline_color0] = attr_color,
        },
        .cull_mode = SG_CULLMODE_FRONT,
        .label = "scene-outline-pipeline",
    };
    state.outline.scene = make_mesh_pipeline(desc);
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
    state.outline.knights = make_mesh_pipeline(desc);

    // flat shadows on the ground for the crowd, the stencil test makes sure that each pixel is only darkened once
    const sg_stencil_face_state stencil = { .compare = SG_COMPAREFUNC_EQUAL, .pass_op = SG_STENCILOP_INCR_CLAMP };
    state.ground_shadow = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(ground_shadow_shader_desc(backend)),
        .layout = {
            .buffers = { [0].stride = sizeof(vertex_t), [1] = inst_layout },
            .attrs = {
                [ATTR_ground_shadow_pos] = attr_pos,
                [ATTR_ground_shadow_skin] = attr_skin,
                [ATTR_ground_shadow_inst] = attr_inst,
            },
        },
        .index_type = SG_INDEXTYPE_UINT16,
        .depth.compare = SG_COMPAREFUNC_LESS_EQUAL,
        .stencil = {
            .enabled = true,
            .front = stencil,
            .back = stencil,
            .read_mask = 0xFF,
            .write_mask = 0xFF,
            .ref = 0,
        },
        .colors[0].blend = {
            .enabled = true,
            .src_factor_rgb = SG_BLENDFACTOR_DST_COLOR,
            .dst_factor_rgb = SG_BLENDFACTOR_ZERO,
            .src_factor_alpha = SG_BLENDFACTOR_ZERO,
            .dst_factor_alpha = SG_BLENDFACTOR_ONE,
        },
        .label = "ground-shadow-pipeline",
    });
    state.sky = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(sky_shader_desc(backend)),
        .depth.compare = SG_COMPAREFUNC_LESS_EQUAL,
        .label = "sky-pipeline",
    });
    state.ground = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(ground_shader_desc(backend)),
        .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
        .depth = { .compare = SG_COMPAREFUNC_LESS_EQUAL, .write_enabled = true },
        .label = "ground-pipeline",
    });
    state.trail = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(trail_shader_desc(backend)),
        .layout.attrs = {
            [ATTR_trail_pos].format = SG_VERTEXFORMAT_FLOAT4,
            [ATTR_trail_across].format = SG_VERTEXFORMAT_FLOAT,
        },
        .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
        .depth.compare = SG_COMPAREFUNC_LESS_EQUAL,
        .colors[0].blend = {
            .enabled = true,
            .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
            .dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .src_factor_alpha = SG_BLENDFACTOR_ZERO,
            .dst_factor_alpha = SG_BLENDFACTOR_ONE,
        },
        .label = "trail-pipeline",
    });
}

//=== drawing =================================================================
static vec3_t catmull_rom(vec3_t a, vec3_t b, vec3_t c, vec3_t d, float t) {
    const vec3_t m0 = vm_mul(vm_sub(c, a), 0.5f), m1 = vm_mul(vm_sub(d, b), 0.5f);
    const float t2 = t*t, t3 = t2*t;
    const vec3_t from = vm_add(vm_mul(b, 2*t3-3*t2+1), vm_mul(m0, t3-2*t2+t));
    const vec3_t to = vm_add(vm_mul(c, -2*t3+3*t2), vm_mul(m1, t3-t2));
    return vm_add(from, to);
}

// returns number of vertices
static int update_trail_buffer(void) {
    static trail_vertex_t verts[TRAIL_MAX_VERTS];
    const knight_t* k = &crowd_knights()[0];
    const int last = TRAIL_SAMPLES - 1;
    int num = 0;
    float visible = 0;
    for (int i = 0; i < last * TRAIL_SUBDIV + 1; i++) {
        const int s = i / TRAIL_SUBDIV;
        const float t = (float)(i % TRAIL_SUBDIV) / TRAIL_SUBDIV;
        const int i0 = s > 0 ? s - 1 : 0, i2 = s < last ? s + 1 : last, i3 = s + 2 <= last ? s + 2 : last;
        const float fade = 1.0f - (float)i / (float)(last * TRAIL_SUBDIV);
        const float alpha = vm_lerp(k->trail[s].alpha, k->trail[i2].alpha, t) * fade;
        const vec3_t base = catmull_rom(k->trail[i0].base, k->trail[s].base, k->trail[i2].base, k->trail[i3].base, t);
        const vec3_t tip = catmull_rom(k->trail[i0].tip, k->trail[s].tip, k->trail[i2].tip, k->trail[i3].tip, t);
        verts[num++] = (trail_vertex_t){ { base.x, base.y, base.z }, alpha, 0 };
        verts[num++] = (trail_vertex_t){ { tip.x, tip.y, tip.z }, alpha, 1 };
        visible += alpha;
    }
    if (visible <= 0) {
        return 0;
    }
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(verts), .dst.buffer = state.trail_buf });
    return num;
}

typedef batch_t batches_t[NUM_HELMETS][NUM_LODS];
typedef struct { const vs_params_t* vs; const fs_params_t* fs; } params_t;     // fs is optional

static void apply_params(params_t params) {
    sg_apply_uniforms(UB_vs_params, &(sg_range){ params.vs, sizeof(*params.vs) });
    if (params.fs) {
        sg_apply_uniforms(UB_fs_params, &(sg_range){ params.fs, sizeof(*params.fs) });
    }
}

static void bind_shadow_map(sg_bindings* bind) {
    bind->views[VIEW_shadow_map] = state.shadow_tex;
    bind->samplers[SMP_shadow_smp] = state.shadow_smp;
}

static void draw_scene(sg_pipeline pip, bool textured, params_t params) {
    sg_apply_pipeline(pip);
    const drawable_t* items[] = { &state.grass, &state.scene };
    // rocks and trees would be in the way of the crowd
    for (int i = 0; i < (is_crowd() ? 1 : 2); i++) {
        sg_bindings bind = { .vertex_buffers[0] = items[i]->vbuf, .index_buffer = items[i]->ibuf };
        if (textured) {
            bind_shadow_map(&bind);
        }
        sg_apply_bindings(&bind);
        if (i == 0) {
            apply_params(params);
        }
        sg_draw(0, items[i]->num_indices, 1);
    }
}

// expects that a pipeline has been set
static void draw_batch(const drawable_t* mesh, bool textured, bool shadow_pass, batch_t batch, params_t params) {
    sg_bindings bind = {
        .vertex_buffers = { mesh->vbuf, state.instances },
        .vertex_buffer_offsets[1] = batch.first * (int)sizeof(instance_t),
        .index_buffer = mesh->ibuf,
        .views = { [VIEW_pose_tex] = state.pose_tex, [VIEW_cape_tex] = cape_texture() },
        .samplers[SMP_data_smp] = state.data_smp,
    };
    if (textured) {
        bind_shadow_map(&bind);
    }
    sg_apply_bindings(&bind);
    apply_params(params);
    sg_draw(0, shadow_pass ? mesh->num_shadow_indices : mesh->num_indices, batch.num);
}

static void draw_full_detail(int helmet, bool textured, bool shadow_pass, batch_t batch, params_t params) {
    draw_batch(&state.body, textured, shadow_pass, batch, params);
    draw_batch(&state.helmets[helmet], textured, shadow_pass, batch, params);
    draw_batch(&state.cape, textured, shadow_pass, batch, params);
}

static void draw_player(sg_pipeline pip, bool textured, bool shadow_pass, params_t params) {
    sg_apply_pipeline(pip);
    draw_full_detail(state.frame.helmet, textured, shadow_pass, (batch_t){ .first = 0, .num = 1 }, params);
}

static void draw_crowd(sg_pipeline pip, bool textured, int min_lod, batches_t batches, params_t params) {
    if (!is_crowd()) {
        return;
    }
    sg_apply_pipeline(pip);
    for (int helmet = 0; helmet < NUM_HELMETS; helmet++) {
        for (int i = 0; i < NUM_LODS; i++) {
            const batch_t batch = batches[helmet][i];
            const int lod = i > min_lod ? i : min_lod;
            if (batch.num == 0) {
                continue;
            }
            if (lod == 0) {
                draw_full_detail(helmet, textured, false, batch, params);
            } else {
                draw_batch(&state.combined[helmet][lod - 1], textured, false, batch, params);
            }
        }
    }
}

// everything the shaders need to know about the current state of the knights
static void upload_knights(batches_t batches) {
    static texel_t poses[MAX_KNIGHTS * POSE_WIDTH];
    const int num = state.frame.num_knights;
    crowd_write_poses(num, poses);
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { poses, (size_t)(num * POSE_WIDTH) * sizeof(texel_t) },
        .dst.image = state.pose_img,
        .size = { .width = POSE_WIDTH, .height = num, .num_slices = 1 },
    });
    const camera_view_t* cam = &state.frame.view;
    const crowd_view_t view = {
        .eye = cam->eye,
        .right = cam->right,
        .up = cam->up,
        .fwd = cam->fwd,
        .tan_x = cam->tan_x,
        .tan_y = cam->tan_y,
    };
    static instance_t instances[MAX_KNIGHTS];
    const int num_instances = crowd_visible(num, state.frame.helmet, &view, instances, batches);
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { instances, (size_t)num_instances * sizeof(instance_t) },
        .dst.buffer = state.instances,
    });
    cape_update(crowd_knights(), num, state.pose_tex, state.frame.cape_dt);
}

static vec4_t v4(vec3_t v, float w) {
    return (vec4_t){ v.x, v.y, v.z, w };
}

void gfx_draw(const gfx_frame_t* frame) {
    state.frame = *frame;
    const camera_view_t* view = &state.frame.view;

    // the shadow map follows the knight
    const vec3_t player_pos = crowd_knights()[0].pos;
    const vec3_t light_dir = vm_normalize(vec3(-0.55f, 0.95f, 0.60f));
    const vec3_t focus = vec3(player_pos.x, 0.8f, player_pos.z);
    const mat44_t light_view = mat44_look_at_rh(mad3(focus, light_dir, 20.0f), focus, vec3(0, 1, 0));
    const mat44_t light_proj = mat44_ortho_off_center_rh(-3.6f, 3.6f, -3.6f, 3.6f, 1.0f, 40.0f);

    // see through the fog when the camera is far away from the center of the crowd
    const float extra_view = is_crowd() ? fmaxf(view->dist - 5.0f, 0.0f) : 0.0f;
    const vec4_t fog_range = { 25.0f + extra_view, 110.0f + extra_view, 0, 0 };
    const vs_params_t vs_params = {
        .view_proj = view->view_proj,
        .light_view_proj = vm_mul(light_view, light_proj),
        .outline = { 0.0026f, fog_range.x, fog_range.y, 0 },
        .light = v4(light_dir, 0),
    };
    const fs_params_t fs_params = {
        .light_dir = v4(light_dir, 0),
        .eye_pos = v4(view->eye, 1),
        .fog_range = fog_range,
        .horizon = { 0.70f, 0.83f, 0.88f, 1 },
        .zenith = { 0.10f, 0.36f, 0.78f, 1 },
        .cam_right = v4(vm_mul(view->right, view->tan_x), 0),
        .cam_up = v4(vm_mul(view->up, view->tan_y), 0),
        .cam_fwd = v4(view->fwd, 0),
    };
    const sg_bindings shadow_bind = {
        .views[VIEW_shadow_map] = state.shadow_tex,
        .samplers[SMP_shadow_smp] = state.shadow_smp,
    };

    batches_t batches;
    upload_knights(batches);
    const int num_trail_verts = update_trail_buffer();

    sg_begin_pass(&state.shadow_pass);
    const params_t params = { &vs_params, &fs_params }, vs_only = { &vs_params, 0 };
    draw_player(state.shadow.knights, false, true, vs_only);
    draw_scene(state.shadow.scene, false, vs_only);
    sg_end_pass();

    sg_begin_pass(&(sg_pass){
        .action.colors[0].load_action = SG_LOADACTION_DONTCARE,
        .swapchain = sglue_swapchain(),
        .label = "display-pass",
    });
    draw_player(state.toon.knights, true, false, params);
    draw_crowd(state.toon.knights, true, 0, batches, params);
    draw_scene(state.toon.scene, true, params);
    draw_player(state.outline.knights, false, false, vs_only);
    draw_crowd(state.outline.knights, false, 0, batches, vs_only);
    draw_scene(state.outline.scene, false, vs_only);
    sg_apply_pipeline(state.ground);
    sg_apply_bindings(&shadow_bind);
    sg_apply_uniforms(UB_vs_params, &SG_RANGE(vs_params));
    sg_apply_uniforms(UB_fs_params, &SG_RANGE(fs_params));
    sg_draw(0, 4, 1);
    draw_crowd(state.ground_shadow, false, 1, batches, vs_only);
    if (!state.warmed_up) {
        // browsers compile shaders when they are used for the first time, do this before the crowd is needed
        state.warmed_up = true;
        sg_apply_pipeline(state.ground_shadow);
        draw_batch(&state.cape, false, false, (batch_t){ .first = 0, .num = 1 }, vs_only);
    }
    sg_apply_pipeline(state.sky);
    sg_apply_uniforms(UB_fs_params, &SG_RANGE(fs_params));
    sg_draw(0, 3, 1);
    if (num_trail_verts > 0) {
        sg_apply_pipeline(state.trail);
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = state.trail_buf });
        sg_apply_uniforms(UB_vs_params, &SG_RANGE(vs_params));
        sg_draw(0, num_trail_verts, 1);
    }
    sdtx_draw();
    sg_end_pass();
    sg_commit();
}

void gfx_shutdown(void) {
    sdtx_shutdown();
    sg_shutdown();
}
