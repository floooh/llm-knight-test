// LLM maintained
#include "knight/knight_render.h"
#include "knight/knight_mesh.h"
#include "knight/cape.h"
#include "knight.glsl.h"

// The current pose of a knight, one row in the pose texture (RGBA32F pixels):
//  - 3 texels per bone (transposed 4x3 matrix)
//  - points for the cape collision: hips, chest, head, left and right hip, knee and ankle
//  - direction behind the back, w: time
#define POSE_WIDTH (NUM_BONES * 3 + 10)
#define TRAIL_SUBDIV (6)
#define TRAIL_MAX_VERTS (((TRAIL_SAMPLES - 1) * TRAIL_SUBDIV + 1) * 2)

typedef struct { float pos[3], alpha, across; } trail_vertex_t;

static struct {
    // the full detail body and helmets are separate, the lower levels are combined into a single mesh
    render_mesh_t body, helmets[NUM_HELMETS], cape, combined[NUM_HELMETS][NUM_LODS - 1];
    sg_pipeline pips[NUM_STAGES];
    sg_buffer instances;
    sg_image pose_img;
    sg_view pose_tex;
    sg_sampler data_smp;
    struct { sg_pipeline pip; sg_buffer buf; int num_verts; } trail;
    bool warmed_up;
} state;

//=== setup ===================================================================
static mesh_t build_helmet(helmet_t helmet) {
    mesh_t mesh = { 0 };
    knight_helmet_build(&mesh, helmet);
    return mesh;
}

static render_mesh_t make_combined_mesh(helmet_t helmet, int lod) {
    mesh_t mesh = { 0 };
    mesh_set_lod(lod);
    knight_mesh_build(&mesh);
    knight_helmet_build(&mesh, helmet);
    mesh_set_lod(0);
    cape_mesh_build(&mesh, lod);
    return render_make_mesh(mesh, "knight-lod-vertices", "knight-lod-indices");
}

static void init_meshes(void) {
    mesh_t body = { 0 }, cape = { 0 };
    knight_mesh_build(&body);
    cape_mesh_build(&cape, 0);
    state.body = render_make_mesh(body, "knight-vertices", "knight-indices");
    state.cape = render_make_mesh(cape, "cape-vertices", "cape-indices");
    for (int i = 0; i < NUM_HELMETS; i++) {
        state.helmets[i] = render_make_mesh(build_helmet(i), "helmet-vertices", "helmet-indices");
        for (int lod = 1; lod < NUM_LODS; lod++) {
            state.combined[i][lod - 1] = make_combined_mesh(i, lod);
        }
    }
}

static void init_pipelines(void) {
    const sg_backend backend = sg_query_backend();
    const sg_vertex_buffer_layout_state inst_layout = {
        .stride = sizeof(knight_instance_t),
        .step_func = SG_VERTEXSTEP_PER_INSTANCE,
    };
    const sg_vertex_attr_state attr_inst = { .buffer_index = 1, .format = SG_VERTEXFORMAT_FLOAT4 };
    state.pips[STAGE_SHADOW] = render_make_pipeline(STAGE_SHADOW, &(sg_pipeline_desc){
        .shader = sg_make_shader(knight_shadow_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_knight_shadow_pos] = render_attr_pos,
                [ATTR_knight_shadow_skin] = render_attr_skin,
                [ATTR_knight_shadow_inst] = attr_inst,
            },
        },
        .label = "knight-shadow-pipeline",
    });
    state.pips[STAGE_TOON] = render_make_pipeline(STAGE_TOON, &(sg_pipeline_desc){
        .shader = sg_make_shader(knight_toon_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_knight_toon_pos] = render_attr_pos,
                [ATTR_knight_toon_skin] = render_attr_skin,
                [ATTR_knight_toon_inst] = attr_inst,
                [ATTR_knight_toon_normal] = render_attr_normal,
                [ATTR_knight_toon_color0] = render_attr_color,
            },
        },
        .label = "knight-toon-pipeline",
    });
    state.pips[STAGE_OUTLINE] = render_make_pipeline(STAGE_OUTLINE, &(sg_pipeline_desc){
        .shader = sg_make_shader(knight_outline_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_knight_outline_pos] = render_attr_pos,
                [ATTR_knight_outline_skin] = render_attr_skin,
                [ATTR_knight_outline_inst] = attr_inst,
                [ATTR_knight_outline_onormal] = render_attr_onormal,
                [ATTR_knight_outline_color0] = render_attr_color,
            },
        },
        .label = "knight-outline-pipeline",
    });
    state.pips[STAGE_GROUND_SHADOW] = render_make_pipeline(STAGE_GROUND_SHADOW, &(sg_pipeline_desc){
        .shader = sg_make_shader(ground_shadow_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_ground_shadow_pos] = render_attr_pos,
                [ATTR_ground_shadow_skin] = render_attr_skin,
                [ATTR_ground_shadow_inst] = attr_inst,
            },
        },
        .label = "knight-ground-shadow-pipeline",
    });
    state.trail.pip = sg_make_pipeline(&(sg_pipeline_desc){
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

void knight_render_init(void) {
    init_meshes();
    init_pipelines();
    state.instances = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .size = MAX_KNIGHTS * sizeof(knight_instance_t),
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
    state.trail.buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .size = TRAIL_MAX_VERTS * sizeof(trail_vertex_t),
        .label = "trail-vertices",
    });
}

//=== update ==================================================================
static void upload_poses(const knight_t* knights, int num) {
    static texel_t poses[MAX_KNIGHTS * POSE_WIDTH];
    texel_t* t = poses;
    for (int i = 0; i < num; i++) {
        const knight_t* k = &knights[i];
        for (int b = 0; b < NUM_BONES; b++) {
            const mat44_t* m = &k->skin[b];
            *t++ = (texel_t){ m->x.x, m->y.x, m->z.x, m->w.x };
            *t++ = (texel_t){ m->x.y, m->y.y, m->z.y, m->w.y };
            *t++ = (texel_t){ m->x.z, m->y.z, m->z.z, m->w.z };
        }
        #define POINT(p) { const vec3_t v = p; *t++ = (texel_t){ v.x, v.y, v.z, 1 }; }
        POINT(vec3_transform_coord(vec3(0, -0.08f, 0), k->frames[BONE_HIPS]));
        POINT(vec3_transform_coord(vec3(0, 0.20f, 0), k->frames[BONE_CHEST]));
        POINT(vec3_transform_coord(vec3(0, 0.29f, 0), k->frames[BONE_HEAD]));
        for (int s = 0; s < 2; s++) {
            POINT(vec4_xyz(k->frames[BONE_LEG + s].w));
            POINT(vec4_xyz(k->frames[BONE_SHIN + s].w));
            POINT(vec4_xyz(k->frames[BONE_FOOT + s].w));
        }
        #undef POINT
        const vec3_t back = vm_normalize(vm_mul(vec4_xyz(k->frames[BONE_HIPS].z), -1.0f));
        *t++ = (texel_t){ back.x, back.y, back.z, k->time };
    }
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { poses, (size_t)(num * POSE_WIDTH) * sizeof(texel_t) },
        .dst.image = state.pose_img,
        .size = { .width = POSE_WIDTH, .height = num, .num_slices = 1 },
    });
}

static vec3_t catmull_rom(vec3_t a, vec3_t b, vec3_t c, vec3_t d, float t) {
    const vec3_t m0 = vm_mul(vm_sub(c, a), 0.5f), m1 = vm_mul(vm_sub(d, b), 0.5f);
    const float t2 = t*t, t3 = t2*t;
    const vec3_t from = vm_add(vm_mul(b, 2*t3-3*t2+1), vm_mul(m0, t3-2*t2+t));
    const vec3_t to = vm_add(vm_mul(c, -2*t3+3*t2), vm_mul(m1, t3-t2));
    return vm_add(from, to);
}

static void update_trail(const knight_t* k) {
    static trail_vertex_t verts[TRAIL_MAX_VERTS];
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
    state.trail.num_verts = visible > 0 ? num : 0;
    if (state.trail.num_verts == 0) {
        return;
    }
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(verts), .dst.buffer = state.trail.buf });
}

void knight_render_update(const knight_frame_t* frame) {
    upload_poses(frame->knights, frame->num_knights);
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { frame->instances, (size_t)frame->num_instances * sizeof(knight_instance_t) },
        .dst.buffer = state.instances,
    });
    cape_update(frame->knights, frame->num_knights, state.pose_tex, frame->cape_dt);
    update_trail(&frame->knights[0]);
}

//=== drawing =================================================================
static void draw_mesh(render_stage_t stage, const render_mesh_t* mesh, int first, int num) {
    render_mesh(stage, mesh, &(sg_bindings){
        .vertex_buffers[1] = state.instances,
        .vertex_buffer_offsets[1] = first * (int)sizeof(knight_instance_t),
        .views = { [VIEW_pose_tex] = state.pose_tex, [VIEW_cape_tex] = cape_texture() },
        .samplers[SMP_data_smp] = state.data_smp,
    }, num);
}

void knight_render_draw(render_stage_t stage, const knight_batch_t* batches, int num) {
    // browsers compile shaders when they are used for the first time, do this before the crowd is needed
    const bool warm_up = stage == STAGE_GROUND_SHADOW && !state.warmed_up;
    if (num == 0 && !warm_up) {
        return;
    }
    sg_apply_pipeline(state.pips[stage]);
    for (int i = 0; i < num; i++) {
        const knight_batch_t* b = &batches[i];
        // the shadows on the ground don't need the full detail
        const int lod = (stage == STAGE_GROUND_SHADOW && b->lod == 0) ? 1 : b->lod;
        if (lod == 0) {
            draw_mesh(stage, &state.body, b->first, b->num);
            draw_mesh(stage, &state.helmets[b->helmet], b->first, b->num);
            draw_mesh(stage, &state.cape, b->first, b->num);
        } else {
            draw_mesh(stage, &state.combined[b->helmet][lod - 1], b->first, b->num);
        }
    }
    if (warm_up) {
        state.warmed_up = true;
        draw_mesh(stage, &state.cape, 0, 1);
    }
}

void knight_render_trail(void) {
    if (state.trail.num_verts == 0) {
        return;
    }
    sg_apply_pipeline(state.trail.pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = state.trail.buf });
    render_apply_vs_params();
    sg_draw(0, state.trail.num_verts, 1);
}
