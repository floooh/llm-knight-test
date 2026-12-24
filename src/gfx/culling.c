// LLM maintained
#include "gfx/culling.h"
#include "game/crowd.h"

#define KNIGHT_RADIUS (1.3f)        // bounding sphere

static void add_instance(visible_knights_t* out, int knight) {
    const float* tint = crowd_looks()[knight].tint;
    out->instances[out->num_instances++] = (knight_instance_t){
        .knight = (float)knight,
        .tint = { tint[0], tint[1], tint[2] },
    };
}

void cull_knights(visible_knights_t* out, const render_view_t* view, int num, helmet_t player_helmet) {
    static int8_t bucket[MAX_KNIGHTS];
    static const float lod_dist[NUM_LODS - 1] = { 10.0f, 22.0f };
    const knight_t* knights = crowd_knights();
    const knight_look_t* looks = crowd_looks();
    for (int i = 1; i < num; i++) {
        const vec3_t center = vm_add(knights[i].pos, vec3(0, 0.9f, 0));
        // the shadow can be visible when the knight isn't
        const bool visible = render_is_visible(view, center, KNIGHT_RADIUS + 1.0f);
        const float dist = vm_length(vm_sub(center, view->eye));
        const int lod = dist < lod_dist[0] ? 0 : (dist < lod_dist[1] ? 1 : 2);
        // the player's helmet also switches the helmets of the crowd
        const int helmet = (looks[i].helmet + player_helmet) % NUM_HELMETS;
        bucket[i] = (int8_t)(visible ? helmet * NUM_LODS + lod : -1);
        crowd_set_distant(i, !visible || lod > 0);
    }
    out->num_instances = 0;
    add_instance(out, 0);
    out->batches[0] = (knight_batch_t){ .helmet = player_helmet, .num = 1 };
    out->num_batches = 1;
    for (int b = 0; b < NUM_HELMETS * NUM_LODS; b++) {
        const int first = out->num_instances;
        for (int i = 1; i < num; i++) {
            if (bucket[i] == b) {
                add_instance(out, i);
            }
        }
        if (out->num_instances > first) {
            out->batches[out->num_batches++] = (knight_batch_t){
                .helmet = b / NUM_LODS,
                .lod = b % NUM_LODS,
                .first = first,
                .num = out->num_instances - first,
            };
        }
    }
}
