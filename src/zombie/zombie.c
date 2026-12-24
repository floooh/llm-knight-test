// LLM maintained
#include "cloth/cloth_mesh.h"
#include "zombie/zombie.h"
#include "zombie/zombie_mesh.h"
#include "zombie/zombie_moves.h"

//=== proportions and colors ==================================================
// Thin, with long arms.
const rest_shape_t zombie_rest = {
    .joints = {
        .hips = { 0, 0.50f, 0 },
        .chest = { 0, 0.635f, 0 },
        .head = { 0, 0.985f, 0 },
        .arm = { 0.235f, 0.885f, 0 },
        .elbow = { 0.235f, 0.655f, 0 },
        .wrist = { 0.235f, 0.415f, 0 },
        .leg = { 0.110f, 0.49f, 0 },
        .knee = { 0.110f, 0.295f, 0 },
        .ankle = { 0.110f, 0.10f, 0 },
        .eye = { 0.122f, 1.260f, 0.350f },
        .elbow_dir = { 0.60f, -0.75f, -0.25f },
    },
    .waist = 0.575f,
    .tail = {
        { 0, 1.60f, -0.10f }, { 0, 1.74f, -0.19f }, { 0, 1.72f, -0.34f }, { 0, 1.58f, -0.43f }, { 0, 1.40f, -0.46f },
    },
    .weapon_base = { 0, 0.09f, 0 },
};

static const zombie_params_t defaults = {
    .sizes = DEFAULT_SIZES,
    .tunic = 0x8E55B0, .trousers = 0x6A5140, .skin = 0x86BE58, .bone = 0xF2E8CC, .leather = 0x5A3A28,
    .sack = 0xBFB08A, .bandage = 0xE9DFC2, .rope = 0x9C7440, .iron = 0x8E8F9C, .rust = 0xB8622F,
    .wood = 0x7A4F2E, .stone = 0x9AA3B4, .moss = 0x6E9C38, .eyes = 0xE6FF66, .cape = 0x3F6B62, .cape_lining = 0x284640,
};

#define SIZE(member, lo, hi) SIZE_PARAM(zombie_params_t, member, lo, hi)
#define COLOR(member) .type = PARAM_COLOR, .offset = offsetof(zombie_params_t, member)

static const param_t param_items[] = {
    BODY_SIZE_PARAMS(zombie_params_t),
    { "Equipment", "Sack Tip Size", SIZE(tail, 0.4f, 1.8f) },
    { 0, "Pauldron Size", SIZE(shoulder_armour, 0.6f, 1.6f) },
    { 0, "Weapon Length", SIZE(weapon_length, 0.5f, 1.6f) },
    { 0, "Weapon Width", SIZE(weapon_width, 0.5f, 2.0f) },
    { 0, "Gravestone Width", SIZE(prop_width, 0.6f, 1.5f) },
    { 0, "Gravestone Height", SIZE(prop_height, 0.6f, 1.4f) },
    { 0, "Cape Length", SIZE(cloth_length, 0.4f, 1.2f) },
    { 0, "Cape Width", SIZE(cloth_width, 0.6f, 1.4f) },
    { "Colors", "Tunic", COLOR(tunic) },
    { 0, "Trousers", COLOR(trousers) },
    { 0, "Skin", COLOR(skin) },
    { 0, "Bone", COLOR(bone) },
    { 0, "Leather", COLOR(leather) },
    { 0, "Sack", COLOR(sack) },
    { 0, "Bandage", COLOR(bandage) },
    { 0, "Rope", COLOR(rope) },
    { 0, "Iron", COLOR(iron) },
    { 0, "Rust", COLOR(rust) },
    { 0, "Wood", COLOR(wood) },
    { 0, "Stone", COLOR(stone) },
    { 0, "Moss", COLOR(moss) },
    { 0, "Eyes", COLOR(eyes) },
    { 0, "Cape", COLOR(cape) },
    { 0, "Cape Lining", COLOR(cape_lining) },
};

static const params_desc_t params_desc = {
    .items = param_items,
    .num = COUNTOF(param_items),
    .defaults = &defaults,
    .size = sizeof(zombie_params_t),
};

static zombie_params_t params;
static shape_t shape;

const zombie_params_t* zombie_params(void) {
    return &params;
}

const shape_t* zombie_shape(void) {
    return &shape;
}

static void solve_props(mat44_t* f, const pose_t* p) {
    (void)p;
    // the gravestone is tied to the back
    f[BONE_PROP] = f[BONE_CHEST];
    f[BONE_PROP].w = vec4(0, 0, 0, 1);
    const vec3_t pos = vec3_transform_coord(vec3(0, 0.02f, -0.27f * shape.torso.scale.z), f[BONE_CHEST]);
    f[BONE_PROP] = vm_mul(f[BONE_PROP], trans44(pos));
}

//=== torn cape ===============================================================
#define CAPE_COLS (14)
#define CAPE_ROWS (13)

static vec3_t default_cape_pos(int r, int c) {
    // the columns have different lengths, this makes the hem look torn
    static const float length[CAPE_COLS] = {
        0.62f, 0.86f, 0.70f, 1.00f, 0.92f, 0.60f, 0.88f, 0.74f, 1.02f, 0.80f, 0.56f, 0.90f, 0.98f, 0.66f,
    };
    const float u = 2.0f * step01(c, CAPE_COLS) - 1.0f, t = step01(r, CAPE_ROWS);
    const float half_w = vm_lerp(0.200f, 0.37f, t);
    const float folds = 0.030f * t * cosf(u * VECMATH_PI * 3.0f);
    const float y = 0.915f - 0.66f * t * length[c];
    return vec3(u * half_w, y, -0.105f - 0.085f * (1.0f - u * u) - 0.12f * t + folds);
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
    static const struct { int num_cols, row_step; } lods[NUM_LODS] = { { CAPE_COLS, 1 }, { 7, 3 }, { 4, 6 } };
    cloth_mesh_build(m, &(cloth_mesh_desc_t){
        .cols = CAPE_COLS,
        .rows = CAPE_ROWS,
        .num_cols = lods[lod].num_cols,
        .row_step = lods[lod].row_step,
        .thickness = 0.009f,
        .outer = params.cape,
        .lining = params.cape_lining,
        .hem = params.cape_lining,
    });
}

//=== the type ================================================================
static const clearance_t clearance = {
    .torso = { .x = 0.205f, .z = 0.205f, .top = 0.23f, .bottom = -0.20f },
    .head = { .pos = { 0, 0.620f, 0 }, .radius = 0.40f },
    .hand = 0.050f,
    .grip = 0.20f,
    .weapon = 0.90f,
};

static void build_item(mesh_t* m, int slot, int item) {
    switch (slot) {
        case SLOT_HEAD: zombie_head_build(m, item); break;
        case SLOT_WEAPON: zombie_weapon_build(m, item); break;
        case SLOT_BACK: zombie_back_build(m, item); break;
        default: break;
    }
}

static const item_name_t heads[NUM_HEADS] = {
    [HEAD_SACK] = { "sack", "Sack" },
    [HEAD_BUCKET] = { "bucket", "Rusty Bucket" },
    [HEAD_BANDAGE] = { "bandage", "Bandage" },
};
static const item_name_t weapons[NUM_WEAPONS] = {
    [WEAPON_BONE] = { "bone", "Bone" },
    [WEAPON_CLEAVER] = { "cleaver", "Cleaver" },
    [WEAPON_SHOVEL] = { "shovel", "Shovel" },
};
static const item_name_t backs[NUM_BACKS] = {
    [BACK_CAPE] = { "cape", "Torn Cape" },
    [BACK_GRAVESTONE] = { "grave", "Gravestone" },
    [BACK_ARROWS] = { "arrows", "Arrows" },
};

const character_type_t zombie_type = {
    .name = { "zombie", "Zombie" },
    .slots = {
        [SLOT_HEAD] = { { "helmet", "Head" }, heads, NUM_HEADS },
        [SLOT_WEAPON] = { { "weapon", "Weapon" }, weapons, NUM_WEAPONS },
        [SLOT_BACK] = { { "back", "Back" }, backs, NUM_BACKS },
    },
    .radius = 1.5f,
    .params = &params,
    .params_desc = &params_desc,
    .sizes = &params.sizes,
    .tint = &params.tunic,
    .rest = &zombie_rest,
    .shape = &shape,
    .movement = {
        .walk_speed = 0.62f,
        .run_speed = 1.95f,
        .acceleration = 4.5f,
        .turn_rate = 4.5f,
        .jump_speed = 3.3f,
        .gravity = 11.0f,
        .lean = 0.10f,
    },
    // Falls from one step into the next. See zombie_gait_pose() for the bad leg.
    .gait = {
        .walk = {
            .stance = 0.66f,
            .travel = 0.30f,
            .lift = 0.07f,
            .foot_pitch = 0.6f,
            .height = -0.050f,
            .bob = 0.016f,
            .sway = 0.050f,
            .squash = 0.3f,
            .hips = { .lean = 0.08f, .twist = 0.14f, .roll = 0.08f },
            .chest = { .lean = 0.16f, .twist = 0.16f, .roll = 0.13f },
            .head = { .lean = -0.10f, .twist = 0.10f, .roll = 0.18f },
        },
        .run = {
            .stance = 0.48f,
            .travel = 0.44f,
            .lift = 0.13f,
            .foot_pitch = 0.8f,
            .height = -0.060f,
            .bob = 0.035f,
            .sway = 0.045f,
            .squash = 0.5f,
            .hips = { .lean = 0.22f, .twist = 0.22f, .roll = 0.10f },
            .chest = { .lean = 0.20f, .twist = 0.26f, .roll = 0.14f },
            .head = { .lean = -0.26f, .twist = 0.16f, .roll = 0.24f },
        },
        .run_start = 0.8f,
        .run_full = 1.8f,
        .nod = 0.07f,
    },
    .tail = { .stiffness = { 700.0f, 160.0f }, .damping = { 26.0f, 9.0f } },
    .trail_from = 0.40f,
    .trail_to = 0.85f,
    .clips = zombie_clips,
    .init_clips = zombie_moves_init,
    .idle_pose = zombie_idle_pose,
    .gait_pose = zombie_gait_pose,
    .action_pose = zombie_action_pose,
    .clearance = &clearance,
    .solve_props = solve_props,
    .build_body = zombie_body_build,
    .build_item = build_item,
    .cloth = {
        .cols = CAPE_COLS,
        .rows = CAPE_ROWS,
        .slot = SLOT_BACK,
        .item = BACK_CAPE,
        .bone = BONE_CHEST,
        .rest = cape_rest,
        .build = cape_build,
    },
    .body_radius = { .torso = 0.225f, .hips = 0.265f, .head = 0.395f, .leg = 0.125f, .shin = 0.115f },
};
