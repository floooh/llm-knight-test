// LLM maintained
#include "cloth/cloth.h"
#include "cloth/cloth_mesh.h"
#include "knight/cape.h"
#include "knight/knight_params.h"

#define NUM_CAPSULES (7)

static cloth_t cape;

typedef struct {
    vec3_t points[CAPE_ROWS][CAPE_COLS];
} rest_shape_t;

static vec3_t default_pos(int r, int c) {
    const float u = 2.0f * step01(c, CAPE_COLS) - 1.0f, t = step01(r, CAPE_ROWS);
    const float half_w = vm_lerp(0.245f, 0.46f, t);
    const float folds = 0.035f * t * cosf(u * VECMATH_PI * 3.0f);
    return vec3(u * half_w, 0.925f - 0.68f * t, -0.115f - 0.09f * (1.0f - u*u) - 0.13f * t + folds);
}

static rest_shape_t rest_shape(void) {
    const knight_params_t* p = knight_params();
    const knight_shape_t* s = knight_shape();
    // the first row is attached to the torso, everything else hangs down from it
    const vec3_t scale = vec3(s->torso.scale.x, p->cape_length * s->head_height, s->torso.scale.z);
    rest_shape_t res;
    for (int r = 0; r < CAPE_ROWS; r++) {
        for (int c = 0; c < CAPE_COLS; c++) {
            vec3_t top = default_pos(0, c), pos = default_pos(r, c);
            top.x *= p->cape_width;
            pos.x *= p->cape_width;
            const deform_t deform = { .from = top, .to = deform_point(&s->torso, top), .scale = scale };
            res.points[r][c] = deform_point(&deform, pos);
        }
    }
    return res;
}

void cape_init(bool simple) {
    const rest_shape_t rest = rest_shape();
    cloth_init(&cape, &(cloth_desc_t){
        .cols = CAPE_COLS,
        .rows = CAPE_ROWS,
        .max_pieces = MAX_KNIGHTS,
        .num_capsules = NUM_CAPSULES,
        .rest = &rest.points[0][0],
        .simple = simple,
        .label = "cape",
    });
}

void cape_update_shape(void) {
    const rest_shape_t rest = rest_shape();
    cloth_set_rest(&cape, &rest.points[0][0]);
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
    const knight_shape_t* s = knight_shape();
    const vec3_t hips = bone_point(k, BONE_HIPS, -0.08f * s->torso.scale.y);
    const vec3_t chest = bone_point(k, BONE_CHEST, 0.20f * s->torso.scale.y);
    const vec3_t head = bone_point(k, BONE_HEAD, 0.29f * s->head.scale.y);
    const float torso = s->torso.scale.x, legs = s->leg.scale.x;
    const vec3_t knee_l = bone_pos(k, BONE_SHIN), knee_r = bone_pos(k, BONE_SHIN_R);
    const vec3_t back = vm_normalize(vm_mul(vec4_xyz(k->frames[BONE_HIPS].z), -1.0f));
    return (cloth_piece_t){
        .xf = k->skin[BONE_CHEST],
        .accel = vm_mul(back, 0.7f),
        .time = k->time,
        .capsules = {
            { hips, chest, 0.245f * torso },
            { hips, hips, 0.285f * torso },
            { head, head, 0.415f * s->head.scale.x },
            { bone_pos(k, BONE_LEG), knee_l, 0.135f * legs },
            { knee_l, bone_pos(k, BONE_FOOT), 0.125f * legs },
            { bone_pos(k, BONE_LEG_R), knee_r, 0.135f * legs },
            { knee_r, bone_pos(k, BONE_FOOT_R), 0.125f * legs },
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
        .outer = knight_params()->cape,
        .lining = knight_params()->cape_lining,
        .hem = knight_params()->gold,
    });
}
