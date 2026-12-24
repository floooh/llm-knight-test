// LLM maintained
#include <stdlib.h>
#include <assert.h>
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_log.h"
#include "sokol_glue.h"
#include "render/render.h"
#include "render.glsl.h"

#define SHADOWMAP_SIZE (2048)

static struct {
    vs_params_t vs_params;
    fs_params_t fs_params;
    sg_pass shadow_pass;
    sg_view shadow_tex;
    sg_sampler shadow_smp;
    sg_pipeline meshes[NUM_STAGES];
    sg_pipeline sky;
} state;

static vec4_t v4(vec3_t v, float w) {
    return (vec4_t){ v.x, v.y, v.z, w };
}

//=== setup ===================================================================
static void init_shadow_map(void) {
    const sg_image img = sg_make_image(&(sg_image_desc){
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
            .depth_stencil_attachment.image = img,
            .label = "shadow-attachment",
        }),
        .label = "shadow-pass",
    };
    state.shadow_tex = sg_make_view(&(sg_view_desc){ .texture.image = img, .label = "shadow-texture" });
    state.shadow_smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_LINEAR,
        .mag_filter = SG_FILTER_LINEAR,
        .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
        .wrap_v = SG_WRAP_CLAMP_TO_EDGE,
        .compare = SG_COMPAREFUNC_LESS,
        .label = "shadow-sampler",
    });
}

void render_init(void) {
    sg_setup(&(sg_desc){ .environment = sglue_environment(), .logger.func = slog_func });
    init_shadow_map();
    const sg_backend backend = sg_query_backend();
    state.meshes[STAGE_SHADOW] = render_make_pipeline(STAGE_SHADOW, &(sg_pipeline_desc){
        .shader = sg_make_shader(shadow_shader_desc(backend)),
        .layout.attrs[ATTR_shadow_pos] = render_attr_pos,
        .label = "static-shadow-pipeline",
    });
    state.meshes[STAGE_TOON] = render_make_pipeline(STAGE_TOON, &(sg_pipeline_desc){
        .shader = sg_make_shader(toon_shader_desc(backend)),
        .layout.attrs = {
            [ATTR_toon_pos] = render_attr_pos,
            [ATTR_toon_normal] = render_attr_normal,
            [ATTR_toon_color0] = render_attr_color,
            [ATTR_toon_skin] = render_attr_skin,
        },
        .label = "static-toon-pipeline",
    });
    state.meshes[STAGE_OUTLINE] = render_make_pipeline(STAGE_OUTLINE, &(sg_pipeline_desc){
        .shader = sg_make_shader(outline_shader_desc(backend)),
        .layout.attrs = {
            [ATTR_outline_pos] = render_attr_pos,
            [ATTR_outline_onormal] = render_attr_onormal,
            [ATTR_outline_color0] = render_attr_color,
        },
        .label = "static-outline-pipeline",
    });
    state.sky = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(sky_shader_desc(backend)),
        .depth.compare = SG_COMPAREFUNC_LESS_EQUAL,
        .label = "sky-pipeline",
    });
}

void render_shutdown(void) {
    sg_shutdown();
}

render_mesh_t render_make_mesh(mesh_t mesh, const char* vertices_label, const char* indices_label) {
    const render_mesh_t res = {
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

sg_pipeline render_make_pipeline(render_stage_t stage, const sg_pipeline_desc* desc) {
    sg_pipeline_desc res = *desc;
    res.layout.buffers[0].stride = sizeof(vertex_t);
    res.index_type = SG_INDEXTYPE_UINT16;
    res.face_winding = SG_FACEWINDING_CCW;
    res.depth.write_enabled = stage != STAGE_GROUND_SHADOW;
    res.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;
    // each pixel is only darkened once
    const sg_stencil_face_state once = { .compare = SG_COMPAREFUNC_EQUAL, .pass_op = SG_STENCILOP_INCR_CLAMP };
    switch (stage) {
        case STAGE_SHADOW:
            res.cull_mode = SG_CULLMODE_FRONT;
            res.sample_count = 1;
            res.depth.pixel_format = SG_PIXELFORMAT_DEPTH;
            res.colors[0].pixel_format = SG_PIXELFORMAT_NONE;
            break;
        case STAGE_TOON:
            res.cull_mode = SG_CULLMODE_BACK;
            break;
        case STAGE_OUTLINE:
            res.cull_mode = SG_CULLMODE_FRONT;
            break;
        case STAGE_GROUND_SHADOW:
            res.stencil = (sg_stencil_state){
                .enabled = true,
                .front = once,
                .back = once,
                .read_mask = 0xFF,
                .write_mask = 0xFF,
            };
            res.colors[0].blend = (sg_blend_state){
                .enabled = true,
                .src_factor_rgb = SG_BLENDFACTOR_DST_COLOR,
                .dst_factor_rgb = SG_BLENDFACTOR_ZERO,
                .src_factor_alpha = SG_BLENDFACTOR_ZERO,
                .dst_factor_alpha = SG_BLENDFACTOR_ONE,
            };
            break;
        default:
            assert(false);
            break;
    }
    return sg_make_pipeline(&res);
}

//=== frame ===================================================================
void render_begin_frame(const render_frame_t* frame) {
    const render_view_t* view = &frame->view;
    const vec3_t focus = frame->shadow_focus;
    const vec3_t light_dir = vm_normalize(vec3(-0.55f, 0.95f, 0.60f));
    const mat44_t light_view = mat44_look_at_rh(mad3(focus, light_dir, 20.0f), focus, vec3(0, 1, 0));
    const mat44_t light_proj = mat44_ortho_off_center_rh(-3.6f, 3.6f, -3.6f, 3.6f, 1.0f, 40.0f);
    const vec4_t fog_range = { 25.0f + frame->fog_offset, 110.0f + frame->fog_offset, 0, 0 };
    state.vs_params = (vs_params_t){
        .view_proj = view->view_proj,
        .light_view_proj = vm_mul(light_view, light_proj),
        .outline = { 0.0026f, fog_range.x, fog_range.y, 0 },
        .light = v4(light_dir, 0),
    };
    state.fs_params = (fs_params_t){
        .light_dir = v4(light_dir, 0),
        .eye_pos = v4(view->eye, 1),
        .fog_range = fog_range,
        .horizon = { 0.70f, 0.83f, 0.88f, 1 },
        .zenith = { 0.10f, 0.36f, 0.78f, 1 },
        .cam_right = v4(vm_mul(view->right, view->tan_x), 0),
        .cam_up = v4(vm_mul(view->up, view->tan_y), 0),
        .cam_fwd = v4(view->fwd, 0),
    };
}

void render_begin_shadow_pass(void) {
    sg_begin_pass(&state.shadow_pass);
}

void render_begin_display_pass(void) {
    sg_begin_pass(&(sg_pass){
        .action.colors[0].load_action = SG_LOADACTION_DONTCARE,
        .swapchain = sglue_swapchain(),
        .label = "display-pass",
    });
}

bool render_is_visible(const render_view_t* view, vec3_t center, float radius) {
    const vec3_t d = vm_sub(center, view->eye);
    const float z = vm_dot(d, view->fwd);
    const float pad_x = radius * sqrtf(1.0f + view->tan_x * view->tan_x);
    const float pad_y = radius * sqrtf(1.0f + view->tan_y * view->tan_y);
    return z > -radius
        && fabsf(vm_dot(d, view->right)) < z * view->tan_x + pad_x
        && fabsf(vm_dot(d, view->up)) < z * view->tan_y + pad_y;
}

//=== drawing =================================================================
void render_apply_vs_params(void) {
    sg_apply_uniforms(UB_vs_params, &SG_RANGE(state.vs_params));
}

void render_apply_fs_params(void) {
    sg_apply_uniforms(UB_fs_params, &SG_RANGE(state.fs_params));
}

void render_bind_shadow_map(sg_bindings* bind) {
    bind->views[VIEW_shadow_map] = state.shadow_tex;
    bind->samplers[SMP_shadow_smp] = state.shadow_smp;
}

void render_mesh(render_stage_t stage, const render_mesh_t* mesh, const sg_bindings* bind, int num_instances) {
    sg_bindings all = *bind;
    all.vertex_buffers[0] = mesh->vbuf;
    all.index_buffer = mesh->ibuf;
    if (stage == STAGE_TOON) {
        render_bind_shadow_map(&all);
    }
    sg_apply_bindings(&all);
    render_apply_vs_params();
    if (stage == STAGE_TOON) {
        render_apply_fs_params();
    }
    sg_draw(0, stage == STAGE_SHADOW ? mesh->num_shadow_indices : mesh->num_indices, num_instances);
}

void render_static_meshes(render_stage_t stage, const render_mesh_t* meshes, int num) {
    assert(stage != STAGE_GROUND_SHADOW);
    sg_apply_pipeline(state.meshes[stage]);
    for (int i = 0; i < num; i++) {
        render_mesh(stage, &meshes[i], &(sg_bindings){ 0 }, 1);
    }
}

void render_sky(void) {
    sg_apply_pipeline(state.sky);
    render_apply_fs_params();
    sg_draw(0, 3, 1);
}
