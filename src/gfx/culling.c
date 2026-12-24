// LLM maintained
#include "gfx/culling.h"
#include "game/crowd.h"
#include "knight/knight_params.h"

#define KNIGHT_RADIUS (1.3f)        // bounding sphere

static void add_knight(visible_knights_t* out, int index, int lod, equipment_t equipment) {
    const uint32_t color = crowd_looks()[index].color;
    out->knights[out->num++] = (visible_knight_t){
        .index = index,
        .lod = lod,
        .equipment = equipment,
        .tint = srgb_to_linear(color ? color : knight_params()->tabard),
    };
}

void cull_knights(visible_knights_t* out, const render_view_t* view, int num, const equipment_t* player_equipment) {
    static const float lod_dist[NUM_LODS - 1] = { 10.0f, 22.0f };
    const knight_t* knights = crowd_knights();
    const knight_look_t* looks = crowd_looks();
    const knight_shape_t* shape = knight_shape();
    const float radius = KNIGHT_RADIUS * fmaxf(shape->head_height, fmaxf(shape->crest.scale.y, shape->weapon.scale.y));
    out->num = 0;
    add_knight(out, 0, 0, *player_equipment);
    for (int i = 1; i < num; i++) {
        const vec3_t center = vm_add(knights[i].pos, vec3(0, 0.9f, 0));
        // the shadow can be visible when the knight isn't
        const bool visible = render_is_visible(view, center, radius + 1.0f);
        const float dist = vm_length(vm_sub(center, view->eye));
        const int lod = dist < lod_dist[0] ? 0 : (dist < lod_dist[1] ? 1 : 2);
        crowd_set_distant(i, !visible || lod > 0);
        if (visible) {
            // the player's helmet also switches the helmets of the crowd
            equipment_t equipment = looks[i].equipment;
            equipment.helmet = (equipment.helmet + player_equipment->helmet) % NUM_HELMETS;
            add_knight(out, i, lod, equipment);
        }
    }
}
