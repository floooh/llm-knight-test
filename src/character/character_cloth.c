// LLM maintained
#include <assert.h>
#include "cloth/cloth.h"
#include "character/character_cloth.h"

#define NUM_CAPSULES (7)
#define MAX_POINTS (400)        // of a piece of cloth

static struct {
    int num_types;
    struct { const character_type_t* type; cloth_t cloth; } types[MAX_TYPES];
    int pieces[MAX_CHARACTERS];
} state;

void character_cloth_init(const character_type_t* const* types, int num, bool simple) {
    assert(num <= MAX_TYPES);
    state.num_types = num;
    for (int i = 0; i < num; i++) {
        const character_cloth_t* desc = &types[i]->cloth;
        assert(desc->cols * desc->rows <= MAX_POINTS);
        vec3_t rest[MAX_POINTS];
        desc->rest(rest);
        state.types[i].type = types[i];
        cloth_init(&state.types[i].cloth, &(cloth_desc_t){
            .cols = desc->cols,
            .rows = desc->rows,
            .max_pieces = MAX_CHARACTERS,
            .num_capsules = NUM_CAPSULES,
            .rest = rest,
            .wind = desc->wind,
            .attach_side = desc->attach_side,
            .simple = simple,
            .label = types[i]->name.arg,
        });
    }
}

void character_cloth_update_shape(int type) {
    vec3_t rest[MAX_POINTS];
    state.types[type].type->cloth.rest(rest);
    cloth_set_rest(&state.types[type].cloth, rest);
}

void character_cloth_reset(int first, int num) {
    // see update_pieces(): only the first character always has the same piece
    for (int i = 0; i < state.num_types; i++) {
        if (first == 0) {
            cloth_reset(&state.types[i].cloth, 0, 1);
        }
        if (first + num > 1) {
            cloth_reset(&state.types[i].cloth, 1, MAX_CHARACTERS - 1);
        }
    }
}

int character_cloth_piece(int character) {
    return state.pieces[character];
}

sg_view character_cloth_texture(int type) {
    return cloth_texture(&state.types[type].cloth);
}

//=== update ==================================================================
static vec3_t bone_point(const character_t* c, int bone, float y) {
    return vec3_transform_coord(vec3(0, y, 0), c->frames[bone]);
}

static vec3_t bone_pos(const character_t* c, int bone) {
    return vec4_xyz(c->frames[bone].w);
}

static cloth_piece_t make_piece(const character_t* c, int bone) {
    const shape_t* s = c->type->shape;
    const body_radius_t* radius = &c->type->body_radius;
    const vec3_t hips = bone_point(c, BONE_HIPS, -0.08f * s->torso.scale.y);
    const vec3_t chest = bone_point(c, BONE_CHEST, 0.20f * s->torso.scale.y);
    const vec3_t head = bone_point(c, BONE_HEAD, 0.29f * s->head.scale.y);
    const float torso = s->torso.scale.x, legs = s->leg.scale.x;
    const vec3_t knee_l = bone_pos(c, BONE_SHIN), knee_r = bone_pos(c, BONE_SHIN_R);
    const vec3_t back = vm_normalize(vm_mul(vec4_xyz(c->frames[BONE_HIPS].z), -1.0f));
    return (cloth_piece_t){
        .xf = c->skin[bone],
        .accel = vm_mul(back, 0.7f),
        .time = c->time,
        .capsules = {
            { hips, chest, radius->torso * torso },
            { hips, hips, radius->hips * torso },
            { head, head, radius->head * s->head.scale.x },
            { bone_pos(c, BONE_LEG), knee_l, radius->leg * legs },
            { knee_l, bone_pos(c, BONE_FOOT), radius->shin * legs },
            { bone_pos(c, BONE_LEG_R), knee_r, radius->leg * legs },
            { knee_r, bone_pos(c, BONE_FOOT_R), radius->shin * legs },
        },
        .motion = {
            .pos = c->pos,
            .vel = vec3(c->vel.x, c->vel.y * 0.5f, c->vel.z),
            .yaw_vel = c->yaw_vel,
        },
    };
}

void character_cloth_update(const character_t* characters, int num, float dt) {
    static cloth_piece_t pieces[MAX_CHARACTERS];
    for (int i = 0; i < state.num_types; i++) {
        // The first character always has the first piece. When it switches to another type, this
        // doesn't change the pieces of the others.
        const int bone = state.types[i].type->cloth.bone;
        const bool is_first = characters[0].type == state.types[i].type;
        int num_pieces = 1;
        pieces[0] = make_piece(&characters[0], bone);
        for (int c = 0; c < num; c++) {
            if (characters[c].type == state.types[i].type) {
                state.pieces[c] = c == 0 ? 0 : num_pieces++;
                pieces[state.pieces[c]] = make_piece(&characters[c], bone);
            }
        }
        if (is_first || num_pieces > 1) {
            cloth_update(&state.types[i].cloth, pieces, num_pieces, dt);
        }
    }
}
