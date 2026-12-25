// LLM maintained
#include <assert.h>
#include <stdlib.h>
#include "dust/dust_impl.h"
#include "dust_compute.glsl.h"

#define MAX_PUFFS (16384)           // keep in sync with dust_compute.glsl
#define MAX_PUFFS_PER_BURST (64)    // size of the workgroups
#define AMOUNT (5)                  // so many times more dust than on the CPU

static struct {
    struct { sg_pipeline clear, emit, move; } pips;
    struct { sg_buffer buf; sg_view view; } bursts, puffs, instances, args;
    dust_clear_params_t clear_params;
    uint32_t next;                  // the oldest puff is replaced first
} state;

static sg_pipeline make_pipeline(const sg_shader_desc* shader, const char* label) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = sg_make_shader(shader),
        .label = label,
    });
}

static sg_view make_view(sg_buffer buf, const char* label) {
    return sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = buf, .label = label });
}

void dust_sim_init(const render_mesh_t* mesh) {
    const sg_backend backend = sg_query_backend();
    state.pips.clear = make_pipeline(dust_clear_shader_desc(backend), "dust-clear");
    state.pips.emit = make_pipeline(dust_emit_shader_desc(backend), "dust-emit");
    state.pips.move = make_pipeline(dust_move_shader_desc(backend), "dust-move");

    state.bursts.buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .write_transient = true },
        .size = DUST_MAX_BURSTS * sizeof(dust_gpu_burst_t),
        .label = "dust-bursts",
    });
    // all puffs are dead at the start
    void* zero = calloc(MAX_PUFFS, sizeof(dust_puff_t));
    assert(zero);
    state.puffs.buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.storage_buffer = true,
        .data = { zero, MAX_PUFFS * sizeof(dust_puff_t) },
        .label = "dust-puffs",
    });
    free(zero);
    // each level of detail has its own part of this buffer
    state.instances.buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .vertex_buffer = true },
        .size = NUM_LODS * MAX_PUFFS * sizeof(dust_instance_t),
        .label = "dust-instances",
    });
    state.args.buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .indirect_buffer = true },
        .size = NUM_LODS * sizeof(sg_draw_indirect_indexed_args),
        .label = "dust-args",
    });
    state.bursts.view = make_view(state.bursts.buf, "dust-bursts");
    state.puffs.view = make_view(state.puffs.buf, "dust-puffs");
    state.instances.view = make_view(state.instances.buf, "dust-instances");
    state.args.view = make_view(state.args.buf, "dust-args");

    for (int lod = 0; lod < NUM_LODS; lod++) {
        state.clear_params.elements[lod][0] = mesh->lods[lod].first_index;
        state.clear_params.elements[lod][1] = mesh->lods[lod].num_indices;
    }
}

static void upload_bursts(const dust_burst_t* bursts, int num) {
    static dust_gpu_burst_t items[DUST_MAX_BURSTS];
    for (int i = 0; i < num; i++) {
        const dust_burst_t* burst = &bursts[i];
        const int num_puffs = burst->num * AMOUNT;
        items[i] = (dust_gpu_burst_t){
            .pos = { burst->pos.x, burst->pos.y, burst->pos.z, burst->speed },
            .size = burst->size,
            .first = state.next % MAX_PUFFS,
            .num = (uint32_t)(num_puffs < MAX_PUFFS_PER_BURST ? num_puffs : MAX_PUFFS_PER_BURST),
            .seed = state.next,
        };
        state.next += items[i].num;
    }
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { items, (size_t)num * sizeof(dust_gpu_burst_t) },
        .dst.buffer = state.bursts.buf,
    });
}

static vec4_t v4(vec3_t v, float w) {
    return vec4(v.x, v.y, v.z, w);
}

void dust_sim_update(const dust_burst_t* bursts, int num_bursts, const render_view_t* view, float dt) {
    if (num_bursts > 0) {
        upload_bursts(bursts, num_bursts);
    }
    const dust_move_params_t move_params = {
        .eye = v4(view->eye, 1),
        .right = v4(view->right, view->tan_x),
        .up = v4(view->up, view->tan_y),
        .fwd = v4(view->fwd, 0),
        .shift = { view->shift.x, view->shift.y },
        .lod_dist = { dust_lod_dist[0], dust_lod_dist[1] },
        .cull_margin = DUST_CULL_MARGIN,
        .dt = dt,
    };
    sg_begin_pass(&(sg_pass){ .compute = true, .label = "dust-pass" });
    sg_apply_pipeline(state.pips.clear);
    sg_apply_bindings(&(sg_bindings){ .views[VIEW_dust_args] = state.args.view });
    sg_apply_uniforms(UB_dust_clear_params, &SG_RANGE(state.clear_params));
    sg_dispatch(1, 1, 1);
    if (num_bursts > 0) {
        sg_apply_pipeline(state.pips.emit);
        sg_apply_bindings(&(sg_bindings){
            .views = { [VIEW_dust_bursts] = state.bursts.view, [VIEW_dust_puffs] = state.puffs.view },
        });
        sg_dispatch(num_bursts, 1, 1);
    }
    sg_apply_pipeline(state.pips.move);
    sg_apply_bindings(&(sg_bindings){
        .views = {
            [VIEW_dust_args] = state.args.view,
            [VIEW_dust_puffs] = state.puffs.view,
            [VIEW_dust_instances] = state.instances.view,
        },
    });
    sg_apply_uniforms(UB_dust_move_params, &SG_RANGE(move_params));
    sg_dispatch(MAX_PUFFS / 64, 1, 1);
    sg_end_pass();
}

void dust_sim_draw(render_stage_t stage, const render_mesh_t* mesh) {
    for (int lod = 0; lod < NUM_LODS; lod++) {
        render_mesh_indirect(stage, mesh, lod, &(sg_bindings){
            .vertex_buffers[1] = state.instances.buf,
            .vertex_buffer_offsets[1] = lod * MAX_PUFFS * (int)sizeof(dust_instance_t),
        }, state.args.buf, lod * (int)sizeof(sg_draw_indirect_indexed_args));
    }
}
