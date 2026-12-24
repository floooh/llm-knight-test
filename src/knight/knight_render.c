// LLM maintained
#include "knight/knight_render.h"
#include "knight/knight_mesh.h"
#include "knight/cape.h"
#include "knight.glsl.h"

// one row per knight in the pose texture: 3 texels per bone (transposed 4x3 matrix)
#define POSE_WIDTH (NUM_BONES * 3)
#define TRAIL_SUBDIV (6)
#define TRAIL_MAX_VERTS (((TRAIL_SAMPLES - 1) * TRAIL_SUBDIV + 1) * 2)

typedef struct { float pos[3], alpha, across; } trail_vertex_t;

// Each part has its own mesh and list of instances. This way, the number of meshes and draw calls
// doesn't grow with the number of possible combinations.
enum {
    PART_BODY,
    PART_HELMET,
    PART_WEAPON = PART_HELMET + NUM_HELMETS,
    PART_SHIELD = PART_WEAPON + NUM_WEAPONS,
    NUM_PARTS = PART_SHIELD + NUM_SHIELDS,
};
#define PARTS_PER_KNIGHT (4)

// per-instance vertex data
typedef struct {
    float knight;               // index
    float tint[3];              // color of tabard and shield (linear)
} instance_t;

static struct {
    render_mesh_t parts[NUM_LODS][NUM_PARTS];
    render_mesh_t capes[NUM_LODS];          // drawn with the instances of the body
    bool is_built[NUM_LODS][NUM_PARTS];
    struct { int first, num; } batches[NUM_LODS][NUM_PARTS];
    sg_pipeline pips[NUM_STAGES];
    sg_buffer instances;
    sg_image pose_img;
    sg_view pose_tex;
    sg_sampler data_smp;
    struct { sg_pipeline pip; sg_buffer buf; int num_verts; } trail;
} state;

//=== setup ===================================================================
// the resolution of the shadow map is too low for the full detail
static int shadow_lod(int lod) {
    return lod == 0 ? 1 : lod;
}

static mesh_t build_part(int part) {
    mesh_t mesh = { 0 };
    if (part >= PART_SHIELD) {
        knight_shield_build(&mesh, part - PART_SHIELD);
    } else if (part >= PART_WEAPON) {
        knight_weapon_build(&mesh, part - PART_WEAPON);
    } else if (part >= PART_HELMET) {
        knight_helmet_build(&mesh, part - PART_HELMET);
    } else {
        knight_body_build(&mesh);
    }
    return mesh;
}

static void build_meshes(int lod, int part) {
    if (state.is_built[lod][part]) {
        return;
    }
    state.is_built[lod][part] = true;
    mesh_set_lod(lod);
    state.parts[lod][part] = render_make_mesh(build_part(part), "knight-vertices", "knight-indices");
    mesh_set_lod(0);
    if (part == PART_BODY) {
        mesh_t cape = { 0 };
        cape_mesh_build(&cape, lod);
        state.capes[lod] = render_make_mesh(cape, "cape-vertices", "cape-indices");
    }
}

// The meshes are built when they are needed for the first time. This is important for the character
// designer, which can only rebuild a few of them per frame.
static void build_needed_meshes(void) {
    for (int lod = 0; lod < NUM_LODS; lod++) {
        for (int part = 0; part < NUM_PARTS; part++) {
            if (state.batches[lod][part].num > 0) {
                build_meshes(lod, part);
                build_meshes(shadow_lod(lod), part);
            }
        }
    }
}

static void init_pipelines(void) {
    const sg_backend backend = sg_query_backend();
    const sg_vertex_buffer_layout_state inst_layout = {
        .stride = sizeof(instance_t),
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
    init_pipelines();
    state.instances = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .size = MAX_KNIGHTS * PARTS_PER_KNIGHT * sizeof(instance_t),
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

void knight_render_update_shape(void) {
    for (int lod = 0; lod < NUM_LODS; lod++) {
        for (int part = 0; part < NUM_PARTS; part++) {
            if (state.is_built[lod][part]) {
                render_destroy_mesh(&state.parts[lod][part]);
                state.is_built[lod][part] = false;
            }
        }
        render_destroy_mesh(&state.capes[lod]);
    }
    cape_update_shape();
}

//=== update ==================================================================
static void upload_poses(const knight_t* knights, int num) {
    static vec4_t poses[MAX_KNIGHTS * POSE_WIDTH];
    vec4_t* t = poses;
    for (int i = 0; i < num; i++) {
        const knight_t* k = &knights[i];
        for (int b = 0; b < NUM_BONES; b++) {
            const mat44_t* m = &k->skin[b];
            *t++ = vec4(m->x.x, m->y.x, m->z.x, m->w.x);
            *t++ = vec4(m->x.y, m->y.y, m->z.y, m->w.y);
            *t++ = vec4(m->x.z, m->y.z, m->z.z, m->w.z);
        }
    }
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { poses, (size_t)(num * POSE_WIDTH) * sizeof(vec4_t) },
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

// sorts the instances by level of detail and part
static void upload_instances(const visible_knight_t* knights, int num) {
    static instance_t instances[MAX_KNIGHTS * PARTS_PER_KNIGHT];
    int total = 0;
    for (int lod = 0; lod < NUM_LODS; lod++) {
        for (int part = 0; part < NUM_PARTS; part++) {
            const int first = total;
            for (int i = 0; i < num; i++) {
                const visible_knight_t* k = &knights[i];
                const equipment_t* e = &k->equipment;
                const bool has_part = part == PART_BODY
                    || part == PART_HELMET + (int)e->helmet
                    || part == PART_WEAPON + (int)e->weapon
                    || part == PART_SHIELD + (int)e->shield;
                if (k->lod == lod && has_part) {
                    instances[total++] = (instance_t){
                        .knight = (float)k->index,
                        .tint = { k->tint.x, k->tint.y, k->tint.z },
                    };
                }
            }
            state.batches[lod][part].first = first;
            state.batches[lod][part].num = total - first;
        }
    }
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { instances, (size_t)total * sizeof(instance_t) },
        .dst.buffer = state.instances,
    });
}

void knight_render_update(const knight_frame_t* frame) {
    upload_poses(frame->knights, frame->num_knights);
    upload_instances(frame->visible, frame->num_visible);
    build_needed_meshes();
    cape_update(frame->knights, frame->num_knights, frame->dt);
    update_trail(&frame->knights[0]);
}

//=== drawing =================================================================
static void draw_mesh(render_stage_t stage, const render_mesh_t* mesh, int first, int num) {
    render_mesh(stage, mesh, &(sg_bindings){
        .vertex_buffers[1] = state.instances,
        .vertex_buffer_offsets[1] = first * (int)sizeof(instance_t),
        .views = { [VIEW_pose_tex] = state.pose_tex, [VIEW_cloth_tex] = cape_texture() },
        .samplers[SMP_data_smp] = state.data_smp,
    }, num);
}

void knight_render_draw(render_stage_t stage) {
    sg_apply_pipeline(state.pips[stage]);
    for (int lod = 0; lod < NUM_LODS; lod++) {
        const int mesh_lod = stage == STAGE_SHADOW ? shadow_lod(lod) : lod;
        for (int part = 0; part < NUM_PARTS; part++) {
            const int first = state.batches[lod][part].first, num = state.batches[lod][part].num;
            if (num == 0) {
                continue;
            }
            draw_mesh(stage, &state.parts[mesh_lod][part], first, num);
            if (part == PART_BODY) {
                draw_mesh(stage, &state.capes[mesh_lod], first, num);
            }
        }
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
