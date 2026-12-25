// LLM maintained
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "render/render.h"
#include "render.glsl.h"

#define SHADOWMAP_SIZE (2048)

static const render_params_t default_params = {
    .light_yaw = -42.5f,
    .light_pitch = 49.4f,
    .light_color = { 1.12f, 1.06f, 0.96f },
    .shadow_color = { 0.38f, 0.40f, 0.62f },
    .shadow_softness = 1.2f,
    .shading_softness = 0.10f,
    .highlights = 1.0f,
    .reflections = 1.0f,
    .rim_light = 1.0f,
    .outline_width = 2.6f,
    .outline_color = { 0.10f, 0.08f, 0.14f },
    .fog_start = 25.0f,
    .fog_end = 110.0f,
    .fog_density = 0.9f,
    .horizon = { 0.70f, 0.83f, 0.88f },
    .zenith = { 0.10f, 0.36f, 0.78f },
};

#define VALUE(member, lo, hi) .type = PARAM_FLOAT, .offset = offsetof(render_params_t, member), .min = lo, .max = hi
#define COLOR(member) .type = PARAM_COLOR_LINEAR, .offset = offsetof(render_params_t, member)

static const param_t param_items[] = {
    { "Light and Shadow", "Light Yaw", VALUE(light_yaw, -180.0f, 180.0f) },
    { 0, "Light Pitch", VALUE(light_pitch, 15.0f, 85.0f) },
    { 0, "Light Color", COLOR(light_color) },
    { 0, "Shadow Color", COLOR(shadow_color) },
    { 0, "Shadow Softness", VALUE(shadow_softness, 0.0f, 4.0f) },
    { "Toon Shading", "Softness", VALUE(shading_softness, 0.01f, 1.0f) },
    { 0, "Highlights", VALUE(highlights, 0.0f, 2.0f) },
    { 0, "Reflections", VALUE(reflections, 0.0f, 1.0f) },
    { 0, "Rim Light", VALUE(rim_light, 0.0f, 3.0f) },
    { "Outlines", "Width", VALUE(outline_width, 0.0f, 10.0f) },
    { 0, "Tint", COLOR(outline_color) },
    { "Fog and Sky", "Fog Start", VALUE(fog_start, 0.0f, 100.0f) },
    { 0, "Fog End", VALUE(fog_end, 1.0f, 200.0f) },
    { 0, "Fog Density", VALUE(fog_density, 0.0f, 1.0f) },
    { 0, "Horizon", COLOR(horizon) },
    { 0, "Zenith", COLOR(zenith) },
};

const params_desc_t render_params_desc = {
    .items = param_items,
    .num = COUNTOF(param_items),
    .defaults = &default_params,
    .size = sizeof(render_params_t),
};

static struct {
    render_params_t params;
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
    state.params = default_params;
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

const render_params_t* render_params(void) {
    return &state.params;
}

void render_set_params(const render_params_t* params) {
    state.params = *params;
}

render_mesh_t render_make_mesh(const render_mesh_desc_t* desc) {
    render_mesh_t res = { 0 };
    int num_verts = 0, num_indices = 0;
    for (int i = 0; i < NUM_LODS; i++) {
        const mesh_t* mesh = &desc->lods[i];
        res.lods[i].vbuf_offset = num_verts * (int)sizeof(vertex_t);
        res.lods[i].first_index = num_indices;
        res.lods[i].num_indices = mesh->num_indices;
        res.lods[i].num_shadow_indices = mesh->num_shadow_indices > 0 ? mesh->num_shadow_indices : mesh->num_indices;
        num_verts += mesh->num_verts;
        num_indices += mesh->num_indices;
    }
    if (num_indices == 0) {
        return res;
    }
    mesh_t all = { 0 };
    mesh_reserve(&all, num_verts, num_indices);
    for (int i = 0; i < NUM_LODS; i++) {
        const mesh_t* mesh = &desc->lods[i];
        if (mesh->num_indices > 0) {
            memcpy(&all.verts[all.num_verts], mesh->verts, (size_t)mesh->num_verts * sizeof(vertex_t));
            memcpy(&all.indices[all.num_indices], mesh->indices, (size_t)mesh->num_indices * sizeof(uint16_t));
            all.num_verts += mesh->num_verts;
            all.num_indices += mesh->num_indices;
        }
        free(mesh->verts);
        free(mesh->indices);
    }
    res.vbuf = sg_make_buffer(&(sg_buffer_desc){
        .data = { all.verts, (size_t)num_verts * sizeof(vertex_t) },
        .label = desc->vertices_label,
    });
    res.ibuf = sg_make_buffer(&(sg_buffer_desc){
        .usage.index_buffer = true,
        .data = { all.indices, (size_t)num_indices * sizeof(uint16_t) },
        .label = desc->indices_label,
    });
    free(all.verts);
    free(all.indices);
    return res;
}

void render_destroy_mesh(render_mesh_t* mesh) {
    sg_destroy_buffer(mesh->vbuf);
    sg_destroy_buffer(mesh->ibuf);
    *mesh = (render_mesh_t){ 0 };
}

sg_pipeline render_make_pipeline(render_stage_t stage, const sg_pipeline_desc* desc) {
    sg_pipeline_desc res = *desc;
    res.layout.buffers[0].stride = sizeof(vertex_t);
    res.index_type = SG_INDEXTYPE_UINT16;
    res.face_winding = SG_FACEWINDING_CCW;
    res.depth.write_enabled = true;
    res.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;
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
        default:
            assert(false);
            break;
    }
    return sg_make_pipeline(&res);
}

//=== frame ===================================================================
static mat44_t light_view_proj(vec3_t light_dir, vec3_t center, float radius) {
    const mat44_t view = mat44_look_at_rh(mad3(center, light_dir, 20.0f), center, vec3(0, 1, 0));
    mat44_t res = vm_mul(view, mat44_ortho_off_center_rh(-radius, radius, -radius, radius, 1.0f, 40.0f));
    // only move in steps of whole pixels, otherwise the edges of the shadows would flicker
    const float half_size = 0.5f * SHADOWMAP_SIZE;
    res.w.x = roundf(res.w.x * half_size) / half_size;
    res.w.y = roundf(res.w.y * half_size) / half_size;
    return res;
}

// direction through the center of the screen
static vec3_t center_dir(const render_view_t* view) {
    return mad3(mad3(view->fwd, view->right, -view->shift.x * view->tan_x), view->up, -view->shift.y * view->tan_y);
}

void render_begin_frame(const render_frame_t* frame) {
    const render_view_t* view = &frame->view;
    const render_params_t* p = &state.params;
    const float yaw = vm_radians(p->light_yaw), pitch = vm_radians(p->light_pitch);
    const vec3_t light_dir = vec3(sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch));
    // the range must not be empty, or smoothstep() is undefined
    const vec4_t fog_range = {
        p->fog_start + frame->fog_offset,
        fmaxf(p->fog_end, p->fog_start + 1.0f) + frame->fog_offset,
        p->fog_density,
        0,
    };
    state.vs_params = (vs_params_t){
        .view_proj = view->view_proj,
        .light_view_proj = light_view_proj(light_dir, frame->shadow_center, frame->shadow_radius),
        .outline_color = v4(p->outline_color, p->outline_width * 0.001f),
        .outline_fog_range = fog_range,
        .outline_fog_color = v4(p->horizon, 0),
    };
    state.fs_params = (fs_params_t){
        .light_dir = v4(light_dir, 0),
        .eye_pos = v4(view->eye, 1),
        .fog_range = fog_range,
        .horizon = v4(p->horizon, 1),
        .zenith = v4(p->zenith, 1),
        .light_color = v4(p->light_color, p->shadow_softness / SHADOWMAP_SIZE),
        .shadow_color = v4(p->shadow_color, p->shading_softness),
        .effects = { p->highlights, p->reflections, p->rim_light, 0 },
        .cam_right = v4(vm_mul(view->right, view->tan_x), 0),
        .cam_up = v4(vm_mul(view->up, view->tan_y), 0),
        .cam_fwd = v4(center_dir(view), 0),
    };
}

void render_begin_shadow_pass(void) {
    sg_begin_pass(&state.shadow_pass);
}

void render_begin_display_pass(bool clear) {
    const vec4_t c = state.fs_params.horizon;
    sg_begin_pass(&(sg_pass){
        .action.colors[0] = {
            .load_action = clear ? SG_LOADACTION_CLEAR : SG_LOADACTION_DONTCARE,
            .clear_value = { powf(c.x, 1.0f / 2.2f), powf(c.y, 1.0f / 2.2f), powf(c.z, 1.0f / 2.2f), 1.0f },
        },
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
        && fabsf(vm_dot(d, view->right) + view->shift.x * z * view->tan_x) < z * view->tan_x + pad_x
        && fabsf(vm_dot(d, view->up) + view->shift.y * z * view->tan_y) < z * view->tan_y + pad_y;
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

static void apply_mesh(render_stage_t stage, const render_mesh_t* mesh, int lod, const sg_bindings* bind) {
    sg_bindings all = *bind;
    all.vertex_buffers[0] = mesh->vbuf;
    all.vertex_buffer_offsets[0] = mesh->lods[lod].vbuf_offset;
    all.index_buffer = mesh->ibuf;
    if (stage == STAGE_TOON) {
        render_bind_shadow_map(&all);
    }
    sg_apply_bindings(&all);
    render_apply_vs_params();
    if (stage == STAGE_TOON) {
        render_apply_fs_params();
    }
}

void render_mesh(
    render_stage_t stage, const render_mesh_t* mesh, int lod, const sg_bindings* bind, int num_instances
) {
    apply_mesh(stage, mesh, lod, bind);
    const int num_indices = stage == STAGE_SHADOW ? mesh->lods[lod].num_shadow_indices : mesh->lods[lod].num_indices;
    sg_draw(mesh->lods[lod].first_index, num_indices, num_instances);
}

void render_mesh_indirect(
    render_stage_t stage, const render_mesh_t* mesh, int lod, const sg_bindings* bind, sg_buffer args, int args_offset
) {
    apply_mesh(stage, mesh, lod, bind);
    sg_draw_indirect(args, args_offset);
}

void render_static_meshes(render_stage_t stage, const render_mesh_t* meshes, int num) {
    sg_apply_pipeline(state.meshes[stage]);
    for (int i = 0; i < num; i++) {
        render_mesh(stage, &meshes[i], 0, &(sg_bindings){ 0 }, 1);
    }
}

void render_sky(void) {
    sg_apply_pipeline(state.sky);
    render_apply_fs_params();
    sg_draw(0, 3, 1);
}
