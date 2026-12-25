// LLM maintained
#include "sokol_gfx.h"
#include "sokol_log.h"
#include "sokol_debugtext.h"
#include "dbgui/dbgui.h"
#include "gfx/gfx.h"
#include "gfx/culling.h"
#include "render/render.h"
#include "character/character_render.h"
#include "dust/dust.h"
#include "scenery/scene_render.h"
#include "game/cast.h"
#include "game/crowd.h"

#define SHADOW_RADIUS (21.0f)       // from the center of the arena up to the trees

static const gfx_params_t default_params = {
    .cloth = true,
    .shadows = true,
    .meshes = true,
    .outlines = true,
    .ground = true,
    .sky = true,
    .trail = true,
    .dust = true,
};

#define TOGGLE(member) .type = PARAM_BOOL, .offset = offsetof(gfx_params_t, member)

static const param_t param_items[] = {
    { "Passes", "Cloth Simulation", TOGGLE(cloth) },
    { 0, "Shadow Map", TOGGLE(shadows) },
    { 0, "Meshes", TOGGLE(meshes) },
    { 0, "Outlines", TOGGLE(outlines) },
    { 0, "Ground", TOGGLE(ground) },
    { 0, "Sky", TOGGLE(sky) },
    { 0, "Weapon Trail", TOGGLE(trail) },
    { 0, "Dust", TOGGLE(dust) },
};

const params_desc_t gfx_params_desc = {
    .items = param_items,
    .num = COUNTOF(param_items),
    .defaults = &default_params,
    .size = sizeof(gfx_params_t),
};

static struct {
    gfx_params_t params;
} state;

const gfx_params_t* gfx_params(void) {
    return &state.params;
}

void gfx_set_params(const gfx_params_t* params) {
    state.params = *params;
}

void gfx_init(bool simple_cloth) {
    state.params = default_params;
    render_init();
    sdtx_setup(&(sdtx_desc_t){ .fonts[0] = sdtx_font_kc854(), .logger.func = slog_func });
    dust_init();
    character_render_init(cast_types, NUM_CAST, simple_cloth);
    scene_render_init(simple_cloth);
}

static void draw_stage(render_stage_t stage, bool is_crowd) {
    character_render_draw(stage);
    scene_render_draw(stage, is_crowd);
    if (state.params.dust) {
        dust_draw(stage);
    }
}

void gfx_draw(const gfx_frame_t* frame) {
    static visible_characters_t visible;
    const gfx_params_t* show = &state.params;
    const float cloth_dt = show->cloth ? frame->dt : 0.0f;
    const character_t* characters = crowd_characters();
    const vec3_t player_pos = characters[0].pos;
    // everything around the arena would be in the way of the crowd
    const bool is_crowd = frame->num_characters > 1;

    cull_characters(&visible, &frame->view, frame->num_characters, &frame->look);
    character_render_update(&(character_frame_t){
        .characters = characters,
        .num_characters = frame->num_characters,
        .visible = visible.characters,
        .num_visible = visible.num,
        .dt = frame->dt,
        .cloth_dt = cloth_dt,
    });
    scene_render_update(is_crowd, cloth_dt);
    dust_update(&frame->view, frame->dt);
    render_begin_frame(&(render_frame_t){
        .view = frame->view,
        // the crowd is larger than the shadow map: it follows the player, and there are no shadows in the distance
        .shadow_center = is_crowd ? vec3(player_pos.x, 0.8f, player_pos.z) : vec3(0, 0.8f, 0),
        .shadow_radius = SHADOW_RADIUS,
        // see through the fog when the camera is far away from the center of the crowd
        .fog_offset = is_crowd ? fmaxf(frame->view.dist - 5.0f, 0.0f) : 0.0f,
    });

    // an empty pass is still needed for clearing the shadow map
    render_begin_shadow_pass();
    if (show->shadows) {
        draw_stage(STAGE_SHADOW, is_crowd);
    }
    sg_end_pass();

    render_begin_display_pass(!show->sky);
    if (show->meshes) {
        draw_stage(STAGE_TOON, is_crowd);
    }
    if (show->outlines) {
        draw_stage(STAGE_OUTLINE, is_crowd);
    }
    if (show->ground) {
        scene_render_ground();
    }
    if (show->sky) {
        render_sky();
    }
    if (show->trail) {
        character_render_trail();
    }
    sdtx_draw();
    dbgui_draw();
    sg_end_pass();
    sg_commit();
}

void gfx_shutdown(void) {
    sdtx_shutdown();
}
