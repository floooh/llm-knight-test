// LLM maintained
#include "gfx/culling.h"
#include "game/crowd.h"

static void add_character(visible_characters_t* out, int index, int lod, const look_t* look) {
    out->characters[out->num++] = (visible_character_t){ .index = index, .lod = lod, .look = *look };
}

static float bounding_radius(const character_type_t* type) {
    const shape_t* shape = type->shape;
    return type->radius * fmaxf(shape->head_height, fmaxf(shape->tail_deform.scale.y, shape->weapon.scale.y));
}

void cull_characters(visible_characters_t* out, const render_view_t* view, int num, const look_t* player_look) {
    static const float lod_dist[NUM_LODS - 1] = { 10.0f, 22.0f };
    const character_t* characters = crowd_characters();
    const look_t* looks = crowd_looks();
    out->num = 0;
    add_character(out, 0, 0, player_look);
    for (int i = 1; i < num; i++) {
        const character_type_t* type = characters[i].type;
        const vec3_t center = vm_add(characters[i].pos, vec3(0, 0.9f, 0));
        // the shadow can be visible when the character isn't
        const bool visible = render_is_visible(view, center, bounding_radius(type) + 1.0f);
        const float dist = vm_length(vm_sub(center, view->eye));
        const int lod = dist < lod_dist[0] ? 0 : (dist < lod_dist[1] ? 1 : 2);
        crowd_set_distant(i, !visible || lod > 0);
        if (visible) {
            // the player's helmet also switches the helmets of the crowd
            look_t look = looks[i];
            look.items[0] = (look.items[0] + player_look->items[0]) % type->slots[0].num_items;
            add_character(out, i, lod, &look);
        }
    }
}
