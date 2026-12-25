// LLM maintained
#include <assert.h>
#include "character/tail.h"
#include "character.glsl.h"
#include "tail_compute.glsl.h"

#define WORKGROUP_SIZE (64)         // keep in sync with tail_compute.glsl
#define NUM_POINTS (NUM_TAIL + 1)

_Static_assert(NUM_TAIL == 4 && MAX_TYPES == 4, "also change tail_compute.glsl and character.glsl");
_Static_assert(BONE_TAIL == 21, "also change character.glsl");

static struct {
    sg_pipeline pip;
    sg_buffer heads_buf;
    sg_view heads, sims, bones;
    struct { int first, end; } reset;
} state;

void tail_update(character_t* c, float dt) {
    (void)c;
    (void)dt;
}

// a buffer which is only written by the compute shader
static sg_view make_gpu_buffer(size_t size, const char* label) {
    const sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.storage_buffer = true,
        .size = size,
        .label = label,
    });
    return sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = buf, .label = label });
}

void tail_render_init(void) {
    state.pip = sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = sg_make_shader(tail_simulate_shader_desc(sg_query_backend())),
        .label = "tail-simulate",
    });
    state.heads_buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .write_transient = true },
        .size = MAX_CHARACTERS * sizeof(tail_head_t),
        .label = "tail-heads",
    });
    state.heads = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = state.heads_buf, .label = "tail-heads" });
    state.sims = make_gpu_buffer(MAX_CHARACTERS * sizeof(tail_sim_t), "tail-sims");
    state.bones = make_gpu_buffer(MAX_CHARACTERS * NUM_TAIL * 3 * sizeof(tail_bone_row_t), "tail-bones");
    tail_render_reset(0, MAX_CHARACTERS);
}

void tail_render_reset(int first, int num) {
    // a single range is enough, like in cloth_reset()
    const bool empty = state.reset.first >= state.reset.end;
    state.reset.first = (empty || first < state.reset.first) ? first : state.reset.first;
    state.reset.end = (empty || first + num > state.reset.end) ? first + num : state.reset.end;
}

static int type_index(const character_type_t* const* types, int num_types, const character_type_t* type) {
    int res = 0;
    while (res < num_types && types[res] != type) {
        res++;
    }
    assert(res < num_types);
    return res;
}

static vec4_t v4(vec3_t v, float w) {
    return vec4(v.x, v.y, v.z, w);
}

static void upload_heads(
    const character_type_t* const* types, int num_types, const character_t* characters, int num
) {
    static tail_head_t heads[MAX_CHARACTERS];
    for (int i = 0; i < num; i++) {
        const mat44_t* m = &characters[i].frames[BONE_HEAD];
        const int type = type_index(types, num_types, characters[i].type);
        heads[i] = (tail_head_t){ .x = m->x, .y = m->y, .z = m->z, .pos = v4(vec4_xyz(m->w), (float)type) };
    }
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { heads, (size_t)num * sizeof(tail_head_t) },
        .dst.buffer = state.heads_buf,
    });
}

static tail_params_t make_params(const character_type_t* const* types, int num_types, int num, float dt) {
    // the springs are stiff and need small steps
    const int num_steps = dt > 0 ? (int)ceilf(dt * 240.0f - 0.01f) : 0;
    tail_params_t res = {
        .num_characters = num,
        .num_steps = num_steps,
        .first_reset = state.reset.first,
        .end_reset = state.reset.end,
        .dt = num_steps > 0 ? dt / (float)num_steps : 0,
    };
    for (int t = 0; t < num_types; t++) {
        const shape_t* shape = types[t]->shape;
        const tail_physics_t* physics = &types[t]->tail;
        for (int i = 0; i < NUM_POINTS; i++) {
            res.type_rest[t * NUM_POINTS + i] = v4(vm_sub(shape->tail[i], shape->joints.head), 0);
        }
        res.type_joint[t] = v4(shape->joints.head, 0);
        res.type_physics[t] = vec4(
            physics->stiffness[0], physics->stiffness[1], physics->damping[0], physics->damping[1]
        );
    }
    return res;
}

void tail_render_update(
    const character_type_t* const* types, int num_types, const character_t* characters, int num, float dt
) {
    if (dt <= 0 && state.reset.first >= state.reset.end) {
        return;
    }
    upload_heads(types, num_types, characters, num);
    const tail_params_t params = make_params(types, num_types, num, dt);
    sg_begin_pass(&(sg_pass){ .compute = true, .label = "tail-pass" });
    sg_apply_pipeline(state.pip);
    sg_apply_bindings(&(sg_bindings){
        .views = {
            [VIEW_tail_heads] = state.heads,
            [VIEW_tail_sims] = state.sims,
            [VIEW_tail_out] = state.bones,
        },
    });
    sg_apply_uniforms(UB_tail_params, &SG_RANGE(params));
    sg_dispatch((num + WORKGROUP_SIZE - 1) / WORKGROUP_SIZE, 1, 1);
    sg_end_pass();
    state.reset.first = state.reset.end = 0;
}

void tail_bind(sg_bindings* bindings) {
    bindings->views[VIEW_tail_bones] = state.bones;
}
