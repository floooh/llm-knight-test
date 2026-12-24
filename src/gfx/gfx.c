// LLM maintained
#include "sokol_gfx.h"
#include "sokol_log.h"
#include "sokol_debugtext.h"
#include "dbgui/dbgui.h"
#include "gfx/gfx.h"
#include "gfx/culling.h"
#include "render/render.h"
#include "knight/cape.h"
#include "knight/knight_render.h"
#include "scenery/scene_render.h"
#include "game/crowd.h"

#define SHADOW_RADIUS (21.0f)       // from the center of the arena up to the trees

void gfx_init(bool simple_cloth) {
    render_init();
    sdtx_setup(&(sdtx_desc_t){ .fonts[0] = sdtx_font_kc854(), .logger.func = slog_func });
    cape_init(simple_cloth);
    knight_render_init();
    scene_render_init(simple_cloth);
}

void gfx_draw(const gfx_frame_t* frame) {
    static visible_knights_t visible;
    const knight_t* knights = crowd_knights();
    const vec3_t player_pos = knights[0].pos;
    // everything around the arena would be in the way of the crowd
    const bool is_crowd = frame->num_knights > 1;

    cull_knights(&visible, &frame->view, frame->num_knights, frame->helmet);
    knight_render_update(&(knight_frame_t){
        .knights = knights,
        .num_knights = frame->num_knights,
        .instances = visible.instances,
        .num_instances = visible.num_instances,
        .dt = frame->dt,
    });
    scene_render_update(is_crowd, frame->dt);
    render_begin_frame(&(render_frame_t){
        .view = frame->view,
        // the crowd is larger than the shadow map: it follows the player, and there are no shadows in the distance
        .shadow_center = is_crowd ? vec3(player_pos.x, 0.8f, player_pos.z) : vec3(0, 0.8f, 0),
        .shadow_radius = SHADOW_RADIUS,
        // see through the fog when the camera is far away from the center of the crowd
        .fog_offset = is_crowd ? fmaxf(frame->view.dist - 5.0f, 0.0f) : 0.0f,
    });

    render_begin_shadow_pass();
    knight_render_draw(STAGE_SHADOW, visible.batches, visible.num_batches);
    scene_render_draw(STAGE_SHADOW, is_crowd);
    sg_end_pass();

    render_begin_display_pass();
    knight_render_draw(STAGE_TOON, visible.batches, visible.num_batches);
    scene_render_draw(STAGE_TOON, is_crowd);
    knight_render_draw(STAGE_OUTLINE, visible.batches, visible.num_batches);
    scene_render_draw(STAGE_OUTLINE, is_crowd);
    scene_render_ground();
    render_sky();
    knight_render_trail();
    sdtx_draw();
    dbgui_draw();
    sg_end_pass();
    sg_commit();
}

void gfx_shutdown(void) {
    sdtx_shutdown();
}
