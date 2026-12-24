// LLM maintained
#include "scenery/scene_render.h"
#include "scenery/scene_mesh.h"
#include "scenery/banner.h"
#include "ground.glsl.h"

static struct {
    render_mesh_t meshes[2];    // grass, rocks and trees
    sg_pipeline ground;
} state;

void scene_render_init(bool simple_cloth) {
    banner_init(simple_cloth);
    mesh_t grass = { 0 }, scene = { 0 };
    grass_mesh_build(&grass);
    scene_mesh_build(&scene);
    state.meshes[0] = render_make_mesh(&(render_mesh_desc_t){
        .lods[0] = grass,
        .vertices_label = "grass-vertices",
        .indices_label = "grass-indices",
    });
    state.meshes[1] = render_make_mesh(&(render_mesh_desc_t){
        .lods[0] = scene,
        .vertices_label = "scene-vertices",
        .indices_label = "scene-indices",
    });
    state.ground = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(ground_shader_desc(sg_query_backend())),
        .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
        .depth = { .compare = SG_COMPAREFUNC_LESS_EQUAL, .write_enabled = true },
        .label = "ground-pipeline",
    });
}

void scene_render_update(bool open, float dt) {
    if (!open) {
        banner_update(dt);
    }
}

void scene_render_draw(render_stage_t stage, bool open) {
    render_static_meshes(stage, state.meshes, open ? 1 : COUNTOF(state.meshes));
    if (!open) {
        banner_draw(stage);
    }
}

void scene_render_ground(void) {
    sg_bindings bind = { 0 };
    render_bind_shadow_map(&bind);
    sg_apply_pipeline(state.ground);
    sg_apply_bindings(&bind);
    render_apply_vs_params();
    render_apply_fs_params();
    sg_draw(0, 4, 1);
}
