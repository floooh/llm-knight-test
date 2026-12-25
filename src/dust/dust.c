// LLM maintained
#include "dust/dust_impl.h"
#include "procgen/shapes.h"
#include "dust.glsl.h"

static struct {
    render_mesh_t mesh;         // a single puff with the radius 1
    sg_pipeline pips[NUM_STAGES];
    dust_burst_t bursts[DUST_MAX_BURSTS];
    int num_bursts;
} state;

static mesh_t build_puff(int lod) {
    mesh_t mesh = { 0 };
    mesh_set_lod(lod);
    shape_blob(&mesh, &(blob_t){
        .style = { 0xE8DCC8, MAT_CLOTH, 0.5f, -1.0f },
        .size = vec3f(1),
    });
    mesh_set_lod(0);
    return mesh;
}

static void init_pipelines(void) {
    const sg_backend backend = sg_query_backend();
    const sg_vertex_buffer_layout_state inst_layout = {
        .stride = sizeof(dust_instance_t),
        .step_func = SG_VERTEXSTEP_PER_INSTANCE,
    };
    const sg_vertex_attr_state attr_inst = { .buffer_index = 1, .format = SG_VERTEXFORMAT_FLOAT4 };
    state.pips[STAGE_SHADOW] = render_make_pipeline(STAGE_SHADOW, &(sg_pipeline_desc){
        .shader = sg_make_shader(dust_shadow_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_dust_shadow_pos] = render_attr_pos,
                [ATTR_dust_shadow_inst] = attr_inst,
            },
        },
        .label = "dust-shadow-pipeline",
    });
    state.pips[STAGE_TOON] = render_make_pipeline(STAGE_TOON, &(sg_pipeline_desc){
        .shader = sg_make_shader(dust_toon_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_dust_toon_pos] = render_attr_pos,
                [ATTR_dust_toon_inst] = attr_inst,
                [ATTR_dust_toon_normal] = render_attr_normal,
                [ATTR_dust_toon_color0] = render_attr_color,
            },
        },
        .label = "dust-toon-pipeline",
    });
    state.pips[STAGE_OUTLINE] = render_make_pipeline(STAGE_OUTLINE, &(sg_pipeline_desc){
        .shader = sg_make_shader(dust_outline_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_dust_outline_pos] = render_attr_pos,
                [ATTR_dust_outline_inst] = attr_inst,
                [ATTR_dust_outline_onormal] = render_attr_onormal,
                [ATTR_dust_outline_color0] = render_attr_color,
            },
        },
        .label = "dust-outline-pipeline",
    });
}

void dust_init(void) {
    render_mesh_desc_t desc = { .vertices_label = "dust-vertices", .indices_label = "dust-indices" };
    for (int lod = 0; lod < NUM_LODS; lod++) {
        desc.lods[lod] = build_puff(lod);
    }
    state.mesh = render_make_mesh(&desc);
    init_pipelines();
    dust_sim_init(&state.mesh);
}

void dust_emit(const dust_burst_t* burst) {
    if (state.num_bursts < DUST_MAX_BURSTS) {
        state.bursts[state.num_bursts++] = *burst;
    }
}

void dust_update(const render_view_t* view, float dt) {
    dust_sim_update(state.bursts, state.num_bursts, view, dt);
    state.num_bursts = 0;
}

void dust_draw(render_stage_t stage) {
    sg_apply_pipeline(state.pips[stage]);
    dust_sim_draw(stage, &state.mesh);
}
