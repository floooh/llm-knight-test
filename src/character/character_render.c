// LLM maintained
#include <assert.h>
#include "character/character_render.h"
#include "character/character_cloth.h"
#include "character/tail.h"
#include "character.glsl.h"

// one row per character in the pose texture: 3 texels per bone (transposed 4x3 matrix)
#define POSE_WIDTH (NUM_POSE_BONES * 3)
#define TRAIL_SUBDIV (6)
#define TRAIL_MAX_VERTS (((TRAIL_SAMPLES - 1) * TRAIL_SUBDIV + 1) * 2)

typedef struct { float pos[3], alpha, across; } trail_vertex_t;

// Each part has its own mesh and list of instances. This way, the number of meshes and draw calls
// doesn't grow with the number of possible combinations.
enum {
    PART_BODY,
    PART_CLOTH,
    PART_ITEMS,                 // the items of all slots
    MAX_PARTS = 16,
};
#define PARTS_PER_CHARACTER (PART_ITEMS + MAX_SLOTS)

// per-instance vertex data
typedef struct {
    float index;                // of the character, or of its piece of cloth
    float tint[3];              // linear
} instance_t;

typedef struct {
    render_mesh_t mesh;
    bool is_built;
    struct { int first, num; } batches[NUM_LODS];
} part_t;

static struct {
    int num_types;
    struct {
        const character_type_t* type;
        int num_parts;
        part_t parts[MAX_PARTS];
    } types[MAX_TYPES];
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

static int item_part(const character_type_t* type, int slot, int item) {
    int part = PART_ITEMS + item;
    for (int i = 0; i < slot; i++) {
        part += type->slots[i].num_items;
    }
    return part;
}

static mesh_t build_part(const character_type_t* type, int lod, int part) {
    mesh_t mesh = { 0 };
    if (part == PART_CLOTH) {
        type->cloth.build(&mesh, lod);
        return mesh;
    }
    mesh_set_lod(lod);
    if (part == PART_BODY) {
        type->build_body(&mesh);
    }
    for (int slot = 0; slot < MAX_SLOTS; slot++) {
        for (int item = 0; item < type->slots[slot].num_items; item++) {
            if (part == item_part(type, slot, item)) {
                type->build_item(&mesh, slot, item);
            }
        }
    }
    mesh_set_lod(0);
    return mesh;
}

static void build_mesh(int type, int part) {
    render_mesh_desc_t desc = { .vertices_label = "character-vertices", .indices_label = "character-indices" };
    for (int lod = 0; lod < NUM_LODS; lod++) {
        desc.lods[lod] = build_part(state.types[type].type, lod, part);
    }
    state.types[type].parts[part].mesh = render_make_mesh(&desc);
    state.types[type].parts[part].is_built = true;
}

// The meshes are built when they are needed for the first time. This is important for the character
// designer, which can only rebuild a few of them per frame.
static void build_needed_meshes(void) {
    for (int type = 0; type < state.num_types; type++) {
        for (int part = 0; part < state.types[type].num_parts; part++) {
            const part_t* p = &state.types[type].parts[part];
            for (int lod = 0; lod < NUM_LODS; lod++) {
                if (!p->is_built && p->batches[lod].num > 0) {
                    build_mesh(type, part);
                }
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
        .shader = sg_make_shader(character_shadow_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_character_shadow_pos] = render_attr_pos,
                [ATTR_character_shadow_skin] = render_attr_skin,
                [ATTR_character_shadow_inst] = attr_inst,
            },
        },
        .label = "character-shadow-pipeline",
    });
    state.pips[STAGE_TOON] = render_make_pipeline(STAGE_TOON, &(sg_pipeline_desc){
        .shader = sg_make_shader(character_toon_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_character_toon_pos] = render_attr_pos,
                [ATTR_character_toon_skin] = render_attr_skin,
                [ATTR_character_toon_inst] = attr_inst,
                [ATTR_character_toon_normal] = render_attr_normal,
                [ATTR_character_toon_color0] = render_attr_color,
            },
        },
        .label = "character-toon-pipeline",
    });
    state.pips[STAGE_OUTLINE] = render_make_pipeline(STAGE_OUTLINE, &(sg_pipeline_desc){
        .shader = sg_make_shader(character_outline_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_character_outline_pos] = render_attr_pos,
                [ATTR_character_outline_skin] = render_attr_skin,
                [ATTR_character_outline_inst] = attr_inst,
                [ATTR_character_outline_onormal] = render_attr_onormal,
                [ATTR_character_outline_color0] = render_attr_color,
            },
        },
        .label = "character-outline-pipeline",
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

void character_render_init(const character_type_t* const* types, int num_types, bool simple_cloth) {
    assert(num_types <= MAX_TYPES);
    state.num_types = num_types;
    for (int i = 0; i < num_types; i++) {
        state.types[i].type = types[i];
        state.types[i].num_parts = item_part(types[i], MAX_SLOTS, 0);
        assert(state.types[i].num_parts <= MAX_PARTS);
    }
    character_cloth_init(types, num_types, simple_cloth);
    tail_render_init();
    init_pipelines();
    state.instances = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .size = MAX_CHARACTERS * PARTS_PER_CHARACTER * sizeof(instance_t),
        .label = "character-instances",
    });
    state.pose_img = sg_make_image(&(sg_image_desc){
        .usage.write_transient = true,
        .width = POSE_WIDTH,
        .height = MAX_CHARACTERS,
        .pixel_format = SG_PIXELFORMAT_RGBA32F,
        .label = "character-poses",
    });
    state.pose_tex = sg_make_view(&(sg_view_desc){ .texture.image = state.pose_img, .label = "character-poses" });
    state.data_smp = sg_make_sampler(&(sg_sampler_desc){ .label = "data-sampler" });
    state.trail.buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .size = TRAIL_MAX_VERTS * sizeof(trail_vertex_t),
        .label = "trail-vertices",
    });
}

void character_render_update_shape(const character_type_t* type) {
    for (int i = 0; i < state.num_types; i++) {
        if (state.types[i].type != type) {
            continue;
        }
        for (int part = 0; part < state.types[i].num_parts; part++) {
            part_t* p = &state.types[i].parts[part];
            if (p->is_built) {
                render_destroy_mesh(&p->mesh);
                p->is_built = false;
            }
        }
        character_cloth_update_shape(i);
    }
}

void character_render_reset(int first, int num) {
    character_cloth_reset(first, num);
    tail_render_reset(first, num);
}

//=== update ==================================================================
static void upload_poses(const character_t* characters, int num) {
    static vec4_t poses[MAX_CHARACTERS * POSE_WIDTH];
    vec4_t* t = poses;
    for (int i = 0; i < num; i++) {
        const character_t* c = &characters[i];
        for (int b = 0; b < NUM_POSE_BONES; b++) {
            const mat44_t* m = &c->skin[b];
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

static void update_trail(const character_t* c) {
    static trail_vertex_t verts[TRAIL_MAX_VERTS];
    const int last = TRAIL_SAMPLES - 1;
    int num = 0;
    float visible = 0;
    for (int i = 0; i < last * TRAIL_SUBDIV + 1; i++) {
        const int s = i / TRAIL_SUBDIV;
        const float t = (float)(i % TRAIL_SUBDIV) / TRAIL_SUBDIV;
        const int i0 = s > 0 ? s - 1 : 0, i2 = s < last ? s + 1 : last, i3 = s + 2 <= last ? s + 2 : last;
        const float fade = 1.0f - (float)i / (float)(last * TRAIL_SUBDIV);
        const float alpha = vm_lerp(c->trail[s].alpha, c->trail[i2].alpha, t) * fade;
        const vec3_t base = catmull_rom(c->trail[i0].base, c->trail[s].base, c->trail[i2].base, c->trail[i3].base, t);
        const vec3_t tip = catmull_rom(c->trail[i0].tip, c->trail[s].tip, c->trail[i2].tip, c->trail[i3].tip, t);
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

static bool has_part(const character_type_t* type, const look_t* look, int part) {
    if (part == PART_BODY) {
        return true;
    }
    if (part == PART_CLOTH) {
        const int slot = type->cloth.slot;
        return slot < 0 || look->items[slot] == type->cloth.item;
    }
    for (int slot = 0; slot < MAX_SLOTS; slot++) {
        if (part == item_part(type, slot, look->items[slot])) {
            return true;
        }
    }
    return false;
}

// sorts the instances by type, level of detail and part
static void upload_instances(const character_frame_t* frame) {
    static instance_t instances[MAX_CHARACTERS * PARTS_PER_CHARACTER];
    static vec3_t tints[MAX_CHARACTERS];
    for (int i = 0; i < frame->num_visible; i++) {
        const visible_character_t* c = &frame->visible[i];
        const uint32_t color = c->look.color;
        tints[i] = srgb_to_linear(color ? color : *frame->characters[c->index].type->tint);
    }
    int total = 0;
    for (int t = 0; t < state.num_types; t++) {
        const character_type_t* type = state.types[t].type;
        for (int lod = 0; lod < NUM_LODS; lod++) {
            for (int part = 0; part < state.types[t].num_parts; part++) {
                const int first = total;
                for (int i = 0; i < frame->num_visible; i++) {
                    const visible_character_t* c = &frame->visible[i];
                    if (c->lod != lod || frame->characters[c->index].type != type || !has_part(type, &c->look, part)) {
                        continue;
                    }
                    const int index = part == PART_CLOTH ? character_cloth_piece(c->index) : c->index;
                    instances[total++] = (instance_t){
                        .index = (float)index,
                        .tint = { tints[i].x, tints[i].y, tints[i].z },
                    };
                }
                state.types[t].parts[part].batches[lod].first = first;
                state.types[t].parts[part].batches[lod].num = total - first;
            }
        }
    }
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { instances, (size_t)total * sizeof(instance_t) },
        .dst.buffer = state.instances,
    });
}

static void update_tails(const character_frame_t* frame) {
    const character_type_t* types[MAX_TYPES];
    for (int i = 0; i < state.num_types; i++) {
        types[i] = state.types[i].type;
    }
    tail_render_update(types, state.num_types, frame->characters, frame->num_characters, frame->dt);
}

void character_render_update(const character_frame_t* frame) {
    upload_poses(frame->characters, frame->num_characters);
    character_cloth_update(frame->characters, frame->num_characters, frame->cloth_dt);
    update_tails(frame);
    upload_instances(frame);
    build_needed_meshes();
    update_trail(&frame->characters[0]);
}

//=== drawing =================================================================
static void draw_type(render_stage_t stage, int t) {
    const character_cloth_t* cloth = &state.types[t].type->cloth;
    const cloth_params_t cloth_params = { .cloth_size = { (float)cloth->cols, (float)cloth->rows } };
    sg_apply_uniforms(UB_cloth_params, &SG_RANGE(cloth_params));
    for (int lod = 0; lod < NUM_LODS; lod++) {
        const int mesh_lod = stage == STAGE_SHADOW ? shadow_lod(lod) : lod;
        for (int part = 0; part < state.types[t].num_parts; part++) {
            const part_t* p = &state.types[t].parts[part];
            const int first = p->batches[lod].first, num = p->batches[lod].num;
            // some items don't have a mesh
            if (num == 0 || p->mesh.lods[mesh_lod].num_indices == 0) {
                continue;
            }
            sg_bindings bindings = {
                .vertex_buffers[1] = state.instances,
                .vertex_buffer_offsets[1] = first * (int)sizeof(instance_t),
                .views = { [VIEW_pose_tex] = state.pose_tex, [VIEW_cloth_points] = character_cloth_points(t) },
                .samplers[SMP_data_smp] = state.data_smp,
            };
            tail_bind(&bindings);
            render_mesh(stage, &p->mesh, mesh_lod, &bindings, num);
        }
    }
}

void character_render_draw(render_stage_t stage) {
    sg_apply_pipeline(state.pips[stage]);
    for (int i = 0; i < state.num_types; i++) {
        draw_type(stage, i);
    }
}

void character_render_trail(void) {
    if (state.trail.num_verts == 0) {
        return;
    }
    sg_apply_pipeline(state.trail.pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = state.trail.buf });
    render_apply_vs_params();
    sg_draw(0, state.trail.num_verts, 1);
}
