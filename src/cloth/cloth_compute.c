// LLM maintained
#include <stdlib.h>
#include <assert.h>
#include "cloth/cloth_impl.h"
#include "cloth_compute.glsl.h"

#define MAX_POINTS (256)        // per piece, keep in sync with cloth_compute.glsl

static sg_pipeline pip;         // shared by all cloths

//=== setup ===================================================================
static void init_rest_buffer(cloth_t* cloth, const vec3_t* rest) {
    const cloth_label_t label = cloth_make_label(cloth, "-rest");
    vec4_t* points = cloth_pack_rest(cloth, rest);
    cloth->rest_buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.storage_buffer = true,
        .data = { points, (size_t)(cloth->desc.cols * cloth->desc.rows) * sizeof(vec4_t) },
        .label = label.str,
    });
    free(points);
    cloth->rest = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = cloth->rest_buf, .label = label.str });
}

// a buffer which is only written by the compute shader
static sg_view make_gpu_buffer(const cloth_t* cloth, size_t item_size, const char* label_suffix) {
    const cloth_label_t label = cloth_make_label(cloth, label_suffix);
    const sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.storage_buffer = true,
        .size = (size_t)(cloth->desc.max_pieces * cloth->desc.cols * cloth->desc.rows) * item_size,
        .label = label.str,
    });
    return sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = buf, .label = label.str });
}

void cloth_init(cloth_t* cloth, const cloth_desc_t* desc) {
    // there is no fallback, use the version with fragment shaders for this
    assert(sg_query_features().compute);
    assert(desc->cols * desc->rows <= MAX_POINTS);
    if (pip.id == SG_INVALID_ID) {
        pip = sg_make_pipeline(&(sg_pipeline_desc){
            .compute = true,
            .shader = sg_make_shader(cloth_simulate_shader_desc(sg_query_backend())),
            .label = "cloth-simulate",
        });
    }
    *cloth = (cloth_t){
        .desc = cloth_desc_defaults(desc),
        .reset = { 0, desc->max_pieces },
    };
    cloth->desc.rest = 0;
    init_rest_buffer(cloth, desc->rest);
    cloth->points = make_gpu_buffer(cloth, sizeof(sim_point_t), "-points");
    cloth->prev = make_gpu_buffer(cloth, sizeof(sim_vec4_t), "-prev-points");

    const cloth_label_t label = cloth_make_label(cloth, "-pieces");
    const int num_items = desc->max_pieces * CLOTH_DATA_WIDTH(desc->num_capsules);
    cloth->upload = cloth_alloc(num_items);
    cloth->upload_buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .write_transient = true },
        .size = (size_t)num_items * sizeof(vec4_t),
        .label = label.str,
    });
    cloth->pieces = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = cloth->upload_buf, .label = label.str });
}

void cloth_set_rest(cloth_t* cloth, const vec3_t* rest) {
    sg_destroy_view(cloth->rest);
    sg_destroy_buffer(cloth->rest_buf);
    init_rest_buffer(cloth, rest);
}

sg_view cloth_points(const cloth_t* cloth) {
    return cloth->points;
}

//=== update ==================================================================
void cloth_update(cloth_t* cloth, const cloth_piece_t* pieces, int num, float dt) {
    assert(num <= cloth->desc.max_pieces);
    const bool paused = dt <= 0;
    if (paused && cloth->reset.first >= cloth->reset.end) {
        return;
    }
    dt = fminf(dt, CLOTH_MAX_DT);
    cloth_pack_pieces(cloth, pieces, num);
    const size_t size = (size_t)(num * CLOTH_DATA_WIDTH(cloth->desc.num_capsules)) * sizeof(vec4_t);
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { cloth->upload, size },
        .dst.buffer = cloth->upload_buf,
    });
    const simulate_params_t params = {
        .cols = cloth->desc.cols,
        .rows = cloth->desc.rows,
        .num_capsules = cloth->desc.num_capsules,
        .num_passes = paused ? 0 : CLOTH_NUM_PASSES,
        .first_reset = cloth->reset.first,
        .end_reset = cloth->reset.end,
        .dt = dt,
        .inv_prev_dt = 1.0f / fmaxf(cloth->prev_dt, 0.001f),
        .wind = cloth->desc.wind,
        .attach_side = cloth->desc.attach_side ? 1.0f : 0.0f,
    };
    sg_begin_pass(&(sg_pass){ .compute = true, .label = "cloth-pass" });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){
        .views = {
            [VIEW_sim_pieces] = cloth->pieces,
            [VIEW_sim_rest] = cloth->rest,
            [VIEW_sim_points] = cloth->points,
            [VIEW_sim_prev] = cloth->prev,
        },
    });
    sg_apply_uniforms(UB_simulate_params, &SG_RANGE(params));
    // one workgroup per piece
    sg_dispatch(num, 1, 1);
    sg_end_pass();
    cloth->reset = (cloth_range_t){ 0 };
    if (!paused) {
        cloth->prev_dt = dt;
    }
}
