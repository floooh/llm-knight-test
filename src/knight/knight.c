// LLM maintained
#include "cloth/cloth_mesh.h"
#include "knight/knight.h"
#include "knight/knight_mesh.h"
#include "knight/knight_moves.h"
#include "knight/knight_parts.h"

//=== proportions and colors ==================================================
const rest_shape_t knight_rest = {
    .joints = {
        .hips = { 0, 0.48f, 0 },
        .chest = { 0, 0.62f, 0 },
        .head = { 0, 0.97f, 0 },
        .arm = { 0.27f, 0.87f, 0 },
        .elbow = { 0.27f, 0.68f, 0 },
        .wrist = { 0.27f, 0.50f, 0 },
        .leg = { 0.125f, 0.47f, 0 },
        .knee = { 0.125f, 0.29f, 0 },
        .ankle = { 0.125f, 0.10f, 0 },
        .eye = { 0.125f, 1.255f, 0.385f },
        .elbow_dir = { 0.6f, -0.45f, -0.7f },
    },
    .waist = 0.555f,
    .tail = {
        { 0, 1.67f, -0.03f }, { 0, 1.83f, -0.08f }, { 0, 1.92f, -0.21f }, { 0, 1.88f, -0.37f }, { 0, 1.74f, -0.49f },
    },
    .weapon_base = { 0, 0.09f, 0 },
};

static const knight_params_t defaults = {
    .sizes = DEFAULT_SIZES,
    .steel = 0xB9C4D6, .dark_steel = 0x7F8BA3, .gold = 0xF2B632,
    .tabard = 0x2B62C9, .mail = 0x4A5068, .leather = 0x7A4526,
    .blade = 0xDCE8F5, .plume = 0xD8302F, .eyes = 0xFFF6D8,
    .cape = 0xD8302F, .cape_lining = 0x8E1F35,
};

#define SIZE(member, lo, hi) SIZE_PARAM(knight_params_t, member, lo, hi)
#define COLOR(member) .type = PARAM_COLOR, .offset = offsetof(knight_params_t, member)

static const param_t param_items[] = {
    BODY_SIZE_PARAMS(knight_params_t),
    { "Equipment", "Plume Size", SIZE(tail, 0.4f, 1.8f) },
    { 0, "Pauldron Size", SIZE(shoulder_armour, 0.6f, 1.6f) },
    { 0, "Weapon Length", SIZE(weapon_length, 0.5f, 1.8f) },
    { 0, "Weapon Width", SIZE(weapon_width, 0.5f, 2.0f) },
    { 0, "Shield Width", SIZE(prop_width, 0.6f, 1.5f) },
    { 0, "Shield Height", SIZE(prop_height, 0.6f, 1.5f) },
    { 0, "Cape Length", SIZE(cloth_length, 0.4f, 1.2f) },
    { 0, "Cape Width", SIZE(cloth_width, 0.6f, 1.4f) },
    { "Colors", "Tabard", COLOR(tabard) },
    { 0, "Cape", COLOR(cape) },
    { 0, "Cape Lining", COLOR(cape_lining) },
    { 0, "Plume", COLOR(plume) },
    { 0, "Steel", COLOR(steel) },
    { 0, "Dark Steel", COLOR(dark_steel) },
    { 0, "Gold", COLOR(gold) },
    { 0, "Blade", COLOR(blade) },
    { 0, "Mail", COLOR(mail) },
    { 0, "Leather", COLOR(leather) },
    { 0, "Eyes", COLOR(eyes) },
};

static const params_desc_t params_desc = {
    .items = param_items,
    .num = COUNTOF(param_items),
    .defaults = &defaults,
    .size = sizeof(knight_params_t),
};

static knight_params_t params;
static shape_t shape;

const knight_params_t* knight_params(void) {
    return &params;
}

const shape_t* knight_shape(void) {
    return &shape;
}

//=== shield ==================================================================
// aim_l is the normal of the shield
static void solve_props(mat44_t* f, const pose_t* p) {
    const vec3_t hand = vec4_xyz(f[BONE_HAND].w);
    const vec3_t n = vm_normalize(vec3_transform_normal(p->aim_l, f[BONE_CHEST]));
    const vec3_t up = vec3(0, 1, 0);
    const vec3_t y = vm_normalize(mad3(up, n, -vm_dot(up, n)));
    f[BONE_HAND] = frame44(vm_cross(y, n), y, n, hand);
    f[BONE_PROP] = frame44(vm_cross(y, n), y, n, mad3(hand, n, 0.07f * shape.hand.scale.x));
}

//=== cape ====================================================================
#define CAPE_COLS (16)
#define CAPE_ROWS (14)

static vec3_t default_cape_pos(int r, int c) {
    const float u = 2.0f * step01(c, CAPE_COLS) - 1.0f, t = step01(r, CAPE_ROWS);
    const float half_w = vm_lerp(0.245f, 0.46f, t);
    const float folds = 0.035f * t * cosf(u * VECMATH_PI * 3.0f);
    return vec3(u * half_w, 0.925f - 0.68f * t, -0.115f - 0.09f * (1.0f - u*u) - 0.13f * t + folds);
}

static void cape_rest(vec3_t* points) {
    // the first row is attached to the torso, everything else hangs down from it
    const deform_t* torso = &shape.torso;
    const vec3_t scale = vec3(torso->scale.x, params.sizes.cloth_length * shape.head_height, torso->scale.z);
    for (int r = 0; r < CAPE_ROWS; r++) {
        for (int c = 0; c < CAPE_COLS; c++) {
            vec3_t top = default_cape_pos(0, c), pos = default_cape_pos(r, c);
            top.x *= params.sizes.cloth_width;
            pos.x *= params.sizes.cloth_width;
            const deform_t deform = { .from = top, .to = deform_point(torso, top), .scale = scale };
            points[r * CAPE_COLS + c] = deform_point(&deform, pos);
        }
    }
}

static void cape_build(mesh_t* m, int lod) {
    static const struct { int num_cols, row_step; } lods[NUM_LODS] = { { CAPE_COLS, 1 }, { 8, 3 }, { 5, 6 } };
    cloth_mesh_build(m, &(cloth_mesh_desc_t){
        .cols = CAPE_COLS,
        .rows = CAPE_ROWS,
        .num_cols = lods[lod].num_cols,
        .row_step = lods[lod].row_step,
        .thickness = 0.009f,
        .outer = params.cape,
        .lining = params.cape_lining,
        .hem = params.gold,
    });
}

//=== the type ================================================================
static void build_item(mesh_t* m, int slot, int item) {
    switch (slot) {
        case SLOT_HELMET: knight_helmet_build(m, item); break;
        case SLOT_WEAPON: knight_weapon_build(m, item); break;
        case SLOT_SHIELD: knight_shield_build(m, item); break;
        default: break;
    }
}

static const item_name_t helmets[NUM_HELMETS] = {
    [HELMET_BUCKET] = { "bucket", "Bucket" },
    [HELMET_ROUND] = { "round", "Round" },
    [HELMET_HOUND] = { "hound", "Hound" },
};
static const item_name_t weapons[NUM_WEAPONS] = {
    [WEAPON_SWORD] = { "sword", "Sword" },
    [WEAPON_MORNING_STAR] = { "star", "Morning Star" },
};
static const item_name_t shields[NUM_SHIELDS] = {
    [SHIELD_HEATER] = { "heater", "Heater" },
    [SHIELD_ROUND] = { "round", "Round" },
};

const character_type_t knight_type = {
    .name = { "knight", "Knight" },
    .slots = {
        [SLOT_HELMET] = { { "helmet", "Helmet" }, helmets, NUM_HELMETS },
        [SLOT_WEAPON] = { { "weapon", "Weapon" }, weapons, NUM_WEAPONS },
        [SLOT_SHIELD] = { { "shield", "Shield" }, shields, NUM_SHIELDS },
    },
    .radius = 1.3f,
    .params = &params,
    .params_desc = &params_desc,
    .sizes = &params.sizes,
    .tint = &params.tabard,
    .rest = &knight_rest,
    .shape = &shape,
    .movement = {
        .walk_speed = 1.0f,
        .run_speed = 2.9f,
        .acceleration = 9.0f,
        .turn_rate = 10.0f,
        .jump_speed = 4.1f,
        .gravity = 11.0f,
        .lean = 0.05f,
    },
    // heavy steps: the whole body bounces and twists
    .gait = {
        .walk = {
            .stance = 0.60f,
            .travel = 0.36f,
            .lift = 0.09f,
            .foot_pitch = 1.0f,
            .height = -0.035f,
            .bob = 0.018f,
            .sway = 0.028f,
            .squash = 0.4f,
            .hips = { .lean = 0.03f, .twist = 0.16f, .roll = 0.05f },
            .chest = { .lean = 0.03f, .twist = 0.34f, .roll = 0.07f },
            .head = { .lean = -0.03f, .twist = 0.16f, .roll = 0.05f },
        },
        .run = {
            .stance = 0.38f,
            .travel = 0.52f,
            .lift = 0.17f,
            .foot_pitch = 1.0f,
            .height = -0.015f,
            .bob = 0.050f,
            .sway = 0.012f,
            .squash = 0.8f,
            .hips = { .lean = 0.20f, .twist = 0.24f, .roll = 0.04f },
            .chest = { .lean = 0.10f, .twist = 0.55f, .roll = 0.05f },
            .head = { .lean = -0.20f, .twist = 0.28f, .roll = 0.03f },
        },
        .run_start = 1.1f,
        .run_full = 2.5f,
        .nod = 0.03f,
    },
    .tail = { .stiffness = { 1500.0f, 420.0f }, .damping = { 45.0f, 17.0f } },
    .trail_from = 0.30f,
    .trail_to = 0.90f,
    .clips = knight_clips,
    .init_clips = knight_moves_init,
    .idle_pose = knight_idle_pose,
    .gait_pose = knight_gait_pose,
    .action_pose = knight_action_pose,
    .solve_props = solve_props,
    .build_body = knight_body_build,
    .build_item = build_item,
    .cloth = {
        .cols = CAPE_COLS,
        .rows = CAPE_ROWS,
        .slot = -1,
        .bone = BONE_CHEST,
        .rest = cape_rest,
        .build = cape_build,
    },
    .body_radius = { .torso = 0.245f, .hips = 0.285f, .head = 0.415f, .leg = 0.135f, .shin = 0.125f },
};
