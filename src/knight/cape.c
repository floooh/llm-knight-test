// LLM maintained
#include "cloth/cloth.h"
#include "cloth/cloth_mesh.h"
#include "knight/cape.h"

#define NUM_CAPSULES (7)

static cloth_t cape;

static vec3_t rest_pos(int r, int c) {
    const float u = 2.0f * step01(c, CAPE_COLS) - 1.0f, t = step01(r, CAPE_ROWS);
    const float half_w = vm_lerp(0.245f, 0.46f, t);
    const float folds = 0.035f * t * cosf(u * VECMATH_PI * 3.0f);
    return vec3(u * half_w, 0.925f - 0.68f * t, -0.115f - 0.09f * (1.0f - u*u) - 0.13f * t + folds);
}

void cape_init(bool simple) {
    vec3_t rest[CAPE_ROWS][CAPE_COLS];
    for (int r = 0; r < CAPE_ROWS; r++) {
        for (int c = 0; c < CAPE_COLS; c++) {
            rest[r][c] = rest_pos(r, c);
        }
    }
    cloth_init(&cape, &(cloth_desc_t){
        .cols = CAPE_COLS,
        .rows = CAPE_ROWS,
        .max_pieces = MAX_KNIGHTS,
        .num_capsules = NUM_CAPSULES,
        .rest = &rest[0][0],
        .simple = simple,
        .label = "cape",
    });
}

void cape_reset(int first) {
    cloth_reset(&cape, first);
}

sg_view cape_texture(void) {
    return cloth_texture(&cape);
}

static vec3_t bone_point(const knight_t* k, int bone, float y) {
    return vec3_transform_coord(vec3(0, y, 0), k->frames[bone]);
}

static vec3_t bone_pos(const knight_t* k, int bone) {
    return vec4_xyz(k->frames[bone].w);
}

static cloth_piece_t make_piece(const knight_t* k) {
    const vec3_t hips = bone_point(k, BONE_HIPS, -0.08f);
    const vec3_t chest = bone_point(k, BONE_CHEST, 0.20f);
    const vec3_t head = bone_point(k, BONE_HEAD, 0.29f);
    const vec3_t knee_l = bone_pos(k, BONE_SHIN), knee_r = bone_pos(k, BONE_SHIN_R);
    const vec3_t back = vm_normalize(vm_mul(vec4_xyz(k->frames[BONE_HIPS].z), -1.0f));
    return (cloth_piece_t){
        .xf = k->skin[BONE_CHEST],
        .accel = vm_mul(back, 0.7f),
        .time = k->time,
        .capsules = {
            { hips, chest, 0.245f },
            { hips, hips, 0.285f },
            { head, head, 0.415f },
            { bone_pos(k, BONE_LEG), knee_l, 0.135f },
            { knee_l, bone_pos(k, BONE_FOOT), 0.125f },
            { bone_pos(k, BONE_LEG_R), knee_r, 0.135f },
            { knee_r, bone_pos(k, BONE_FOOT_R), 0.125f },
        },
        .motion = {
            .pos = k->pos,
            .vel = vec3(k->vel.x, k->vel.y * 0.5f, k->vel.z),
            .yaw_vel = k->yaw_vel,
        },
    };
}

void cape_update(const knight_t* knights, int num, float dt) {
    static cloth_piece_t pieces[MAX_KNIGHTS];
    for (int i = 0; i < num; i++) {
        pieces[i] = make_piece(&knights[i]);
    }
    cloth_update(&cape, pieces, num, dt);
}

void cape_mesh_build(mesh_t* m, int lod) {
    static const struct { int num_cols, row_step; } lods[NUM_LODS] = { { CAPE_COLS, 1 }, { 8, 3 }, { 5, 6 } };
    cloth_mesh_build(m, &(cloth_mesh_desc_t){
        .cols = CAPE_COLS,
        .rows = CAPE_ROWS,
        .num_cols = lods[lod].num_cols,
        .row_step = lods[lod].row_step,
        .thickness = 0.009f,
        .outer = 0xD8302F,
        .lining = 0x8E1F35,
        .hem = 0xF2B632,
    });
}
