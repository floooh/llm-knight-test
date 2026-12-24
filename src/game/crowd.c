// LLM maintained
#include <string.h>
#include "game/crowd.h"
#include "game/ai.h"

#define SPACING (4.1f)
#define FREE_RADIUS (3.9f)          // the middle belongs to the player
#define MIN_DISTANCE (0.95f)        // between knights
#define STRIKE_DISTANCE (1.65f)

static struct {
    int num;
    int tick;
    knight_t knights[MAX_KNIGHTS];
    knight_look_t looks[MAX_KNIGHTS];
    bool distant[MAX_KNIGHTS];
    ai_t ais[MAX_KNIGHTS];
} crowd;

void crowd_init(int num) {
    // the first one is the regular color, see knight_mesh.c
    static const uint32_t tints[] = { 0x2B62C9, 0xC93A2B, 0x2E9A4B, 0x7A3FC0, 0xE08A1E, 0x1E9FA8, 0x3A3F55 };
    crowd.num = num < MAX_KNIGHTS ? num : MAX_KNIGHTS;
    rng_t rng = rng_init(0x2F6E2B1);
    // rings around the center, with the same distance between knights everywhere
    int ring = 0, ring_pos = 0;
    float ring_offset = 0;
    for (int i = 0; i < crowd.num; i++) {
        knight_look_t* look = &crowd.looks[i];
        uint32_t tint = tints[0];
        vec3_t pos = vec3(0, 0, 0);
        float yaw = 0;
        if (i > 0) {
            const float r = FREE_RADIUS + (float)ring * SPACING * 0.88f;
            const int max_num = (int)(2.0f * VECMATH_PI * r / SPACING);
            const float a = 2.0f * VECMATH_PI * ((float)ring_pos + ring_offset) / (float)max_num;
            pos = vec3(sinf(a) * r, 0, cosf(a) * r);
            yaw = 2.0f * VECMATH_PI * rng_float(&rng);
            look->helmet = rng_float(&rng) < 0.5f ? HELMET_BUCKET : HELMET_ROUND;
            tint = tints[(int)(rng_float(&rng) * COUNTOF(tints))];
            if (++ring_pos == max_num) {
                ring++;
                ring_pos = 0;
                ring_offset = rng_float(&rng);
            }
        }
        for (int c = 0; c < 3; c++) {
            look->tint[c] = powf((float)((tint >> (16 - c * 8)) & 0xFF) / 255.0f, 2.2f);
        }
        knight_init(&crowd.knights[i], pos, yaw, (uint32_t)i);
        ai_init(&crowd.ais[i], pos, (uint32_t)i);
        crowd.knights[i].max_radius = CROWD_RADIUS;
        knight_update(&crowd.knights[i], &(knight_input_t){ 0 }, 1.0f / 60.0f);
    }
}

knight_t* crowd_knights(void) {
    return crowd.knights;
}

const knight_look_t* crowd_looks(void) {
    return crowd.looks;
}

void crowd_set_distant(int index, bool distant) {
    crowd.distant[index] = distant;
}

//=== simulation ==============================================================
// pushes knights apart which are too close to each other, a grid is used for finding them
static void separate_knights(void) {
    enum { GRID_SIZE = 64 };
    static int16_t cells[GRID_SIZE][GRID_SIZE], next[MAX_KNIGHTS];
    const float cell_size = 2.0f * CROWD_RADIUS / (GRID_SIZE - 2);
    _Static_assert(2.0f * CROWD_RADIUS / (GRID_SIZE - 2) > MIN_DISTANCE, "grid cells are too small");
    const float max_cell = (float)(GRID_SIZE - 3);
    memset(cells, -1, sizeof(cells));
    for (int i = 0; i < crowd.num; i++) {
        vec3_t* a = &crowd.knights[i].pos;
        const int x = 1 + (int)vm_clamp((a->x + CROWD_RADIUS) / cell_size, 0.0f, max_cell);
        const int z = 1 + (int)vm_clamp((a->z + CROWD_RADIUS) / cell_size, 0.0f, max_cell);
        for (int c = 0; c < 9; c++) {
            for (int j = cells[z - 1 + c / 3][x - 1 + c % 3]; j >= 0; j = next[j]) {
                vec3_t* b = &crowd.knights[j].pos;
                const vec3_t d = vec3(b->x - a->x, 0, b->z - a->z);
                const float dist = vm_length(d);
                if (dist >= MIN_DISTANCE || dist < 0.001f) {
                    continue;
                }
                const float push = 0.5f * (MIN_DISTANCE - dist) / dist;
                a->x -= d.x * push;
                a->z -= d.z * push;
                b->x += d.x * push;
                b->z += d.z * push;
            }
        }
        next[i] = cells[z][x];
        cells[z][x] = (int16_t)i;
    }
}

// finds out who was hit by the attacks in this tick
static void resolve_strikes(bool has_player) {
    for (int i = 0; i < crowd.num; i++) {
        knight_t* k = &crowd.knights[i];
        if (k->strike <= 0) {
            continue;
        }
        for (int j = 0; j < crowd.num; j++) {
            // the player hits everybody, the others only their opponent
            if (j == i || ((i > 0 || !has_player) && (crowd.ais[i].state != AI_FIGHT || crowd.ais[i].target != j))) {
                continue;
            }
            const vec3_t d = vec3(crowd.knights[j].pos.x - k->pos.x, 0, crowd.knights[j].pos.z - k->pos.z);
            const float dist = vm_length(d);
            const bool in_front = d.x * sinf(k->yaw) + d.z * cosf(k->yaw) > 0.4f * dist;
            if (dist > STRIKE_DISTANCE || (!in_front && k->action != ACTION_SPIN)) {
                continue;
            }
            knight_hit(&crowd.knights[j], k->pos, k->strike);
            ai_provoke(&crowd.ais[j], i);
        }
        k->strike = 0;
    }
}

void crowd_update(const knight_input_t* player_input, bool all, float dt) {
    if (player_input) {
        knight_update(&crowd.knights[0], player_input, dt);
    }
    if (!all) {
        return;
    }
    crowd.tick++;
    if (player_input) {
        ai_update_player(crowd.ais, 0, dt);
    }
    for (int i = player_input ? 1 : 0; i < crowd.num; i++) {
        const int rate = crowd.distant[i] ? 2 : 1;
        if (rate == 2 && ((crowd.tick + i) & 1)) {
            continue;
        }
        const float step = dt * (float)rate;
        knight_input_t in;
        ai_update(crowd.ais, crowd.knights, crowd.num, i, &in, step);
        knight_update(&crowd.knights[i], &in, step);
    }
    resolve_strikes(player_input != 0);
    separate_knights();
}
