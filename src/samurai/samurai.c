// LLM maintained
#include "cloth/cloth_mesh.h"
#include "procgen/logo.h"
#include "samurai/samurai.h"
#include "samurai/samurai_mesh.h"
#include "samurai/samurai_moves.h"
#include "samurai/samurai_parts.h"

//=== proportions and colors ==================================================
// Longer arms and legs than the knight and a smaller head.
const rest_shape_t samurai_rest = {
    .joints = {
        .hips = { 0, 0.56f, 0 },
        .chest = { 0, 0.70f, 0 },
        .head = { 0, 1.045f, 0 },
        .arm = { 0.235f, 0.945f, 0 },
        .elbow = { 0.235f, 0.710f, 0 },
        .wrist = { 0.235f, 0.465f, 0 },
        .leg = { 0.105f, 0.55f, 0 },
        .knee = { 0.105f, 0.325f, 0 },
        .ankle = { 0.105f, 0.10f, 0 },
        .eye = { 0.115f, 1.300f, 0.330f },
        .elbow_dir = { 0.95f, -0.40f, -0.25f },
    },
    .waist = 0.635f,
    .tail = {
        { 0, 1.64f, -0.18f }, { 0, 1.72f, -0.30f }, { 0, 1.64f, -0.44f }, { 0, 1.46f, -0.52f }, { 0, 1.26f, -0.54f },
    },
    .weapon_base = { 0, 0.10f, 0 },
};

static const samurai_params_t defaults = {
    .sizes = DEFAULT_SIZES,
    .lacing = 0xC93A2B, .lacquer = 0x34384E, .gold = 0xF2B632,
    .trousers = 0x4C5588, .sleeves = 0x2B2E44, .sash = 0xF4EEE0,
    .hood = 0x46548C, .hair = 0x2B2636, .mask = 0x8E2A35, .fox = 0xF8F2E6,
    .gloves = 0x8A5A3A, .straw = 0xE0BC6C, .socks = 0xF4EEE0,
    .blade = 0xDCE8F5, .grip = 0x2B2E44, .eyes = 0xFFF6D8, .banner = 0xF4EEE0,
};

#define SIZE(member, lo, hi) SIZE_PARAM(samurai_params_t, member, lo, hi)
#define COLOR(member) .type = PARAM_COLOR, .offset = offsetof(samurai_params_t, member)

static const param_t param_items[] = {
    BODY_SIZE_PARAMS(samurai_params_t),
    { "Equipment", "Hair Size", SIZE(tail, 0.4f, 1.8f) },
    { 0, "Shoulder Plate Size", SIZE(shoulder_armour, 0.6f, 1.6f) },
    { 0, "Weapon Length", SIZE(weapon_length, 0.5f, 1.8f) },
    { 0, "Weapon Width", SIZE(weapon_width, 0.5f, 2.0f) },
    { 0, "Scabbard Width", SIZE(prop_width, 0.6f, 2.0f) },
    { 0, "Scabbard Length", SIZE(prop_height, 0.5f, 1.5f) },
    { 0, "Banner Length", SIZE(cloth_length, 0.4f, 1.3f) },
    { 0, "Banner Width", SIZE(cloth_width, 0.6f, 1.6f) },
    { "Colors", "Lacing", COLOR(lacing) },
    { 0, "Lacquer", COLOR(lacquer) },
    { 0, "Gold", COLOR(gold) },
    { 0, "Trousers", COLOR(trousers) },
    { 0, "Sleeves", COLOR(sleeves) },
    { 0, "Sash", COLOR(sash) },
    { 0, "Hood", COLOR(hood) },
    { 0, "Hair", COLOR(hair) },
    { 0, "Chin Guard", COLOR(mask) },
    { 0, "Fox Mask", COLOR(fox) },
    { 0, "Gloves", COLOR(gloves) },
    { 0, "Straw", COLOR(straw) },
    { 0, "Socks", COLOR(socks) },
    { 0, "Blade", COLOR(blade) },
    { 0, "Grip", COLOR(grip) },
    { 0, "Eyes", COLOR(eyes) },
    { 0, "Banner", COLOR(banner) },
};

static const params_desc_t params_desc = {
    .items = param_items,
    .num = COUNTOF(param_items),
    .defaults = &defaults,
    .size = sizeof(samurai_params_t),
};

static samurai_params_t params;
static shape_t shape;

const samurai_params_t* samurai_params(void) {
    return &params;
}

const shape_t* samurai_shape(void) {
    return &shape;
}

//=== banner ==================================================================
#define BANNER_COLS (9)
#define BANNER_ROWS (17)
#define BANNER_LENGTH (0.80f)

static void solve_props(mat44_t* f, const pose_t* p) {
    (void)p;
    // The pole of the banner is so long that it would swing around wildly if it followed every turn
    // of the chest.
    const vec3_t torso = shape.torso.scale;
    const vec3_t pos = vec3(-0.19f * torso.x, -0.02f * torso.y, -0.245f * torso.z);
    const vec3_t up = vm_lerp(vec4_xyz(f[BONE_CHEST].y), vec3(0, 1, 0), 0.60f);
    const vec3_t front = vm_lerp(vec4_xyz(f[BONE_CHEST].z), vec3(0, 0, 1), 0.60f);
    f[BONE_PROP] = frame_yz44(up, front, vec3_transform_coord(pos, f[BONE_CHEST]));
}

static void banner_rest(vec3_t* points) {
    for (int r = 0; r < BANNER_ROWS; r++) {
        for (int c = 0; c < BANNER_COLS; c++) {
            const float x = BANNER_X * params.sizes.cloth_width * step01(c, BANNER_COLS);
            const float y = BANNER_TOP - BANNER_LENGTH * params.sizes.cloth_length * step01(r, BANNER_ROWS);
            points[r * BANNER_COLS + c] = vec3(x, y, BANNER_Z * y / BANNER_TOP);
        }
    }
}

static void banner_build(mesh_t* m, int lod) {
    static const struct { int num_cols, row_step; } lods[NUM_LODS] = { { BANNER_COLS, 1 }, { 5, 3 }, { 3, 6 } };
    cloth_mesh_desc_t desc = {
        .cols = BANNER_COLS,
        .rows = BANNER_ROWS,
        .num_cols = lods[lod].num_cols,
        .row_step = lods[lod].row_step,
        .thickness = 0.007f,
        .outer = params.banner,
        .lining = params.banner,
        .hem = params.lacing,
    };
    cloth_mesh_build(m, &desc);
    if (lod == NUM_LODS - 1) {
        return;
    }
    // the logo is slightly above the surface
    desc.thickness = 0.013f;
    for (int row = 0; row < LOGO_ROWS; row++) {
        for (int col = 0; col < LOGO_COLS; col++) {
            if (logo_pixels[row][col] != 0) {
                const float x = (float)(BANNER_COLS - 1 - LOGO_COLS) * 0.5f + (float)col, y = 3.0f + (float)row;
                cloth_quad_build(m, &desc, (cloth_quad_t){ x, y, x + 1.0f, y + 1.0f, logo_pixels[row][col] });
            }
        }
    }
}

static const clearance_t clearance = {
    .torso = { .x = 0.225f, .z = 0.195f, .top = 0.25f, .bottom = -0.25f },
    .head = { .pos = { 0, 0.610f, 0 }, .radius = 0.44f },
    .hand = 0.050f,
    .grip = 0.25f,
    .weapon = 0.95f,
};

//=== the type ================================================================
static void build_item(mesh_t* m, int slot, int item) {
    switch (slot) {
        case SLOT_HEADGEAR: samurai_headgear_build(m, item); break;
        case SLOT_WEAPON: samurai_weapon_build(m, item); break;
        case SLOT_BACK: samurai_back_build(m, item); break;
        default: break;
    }
}

static const item_name_t headgears[NUM_HEADGEARS] = {
    [HEADGEAR_KABUTO] = { "kabuto", "Kabuto" },
    [HEADGEAR_STRAW_HAT] = { "hat", "Straw Hat" },
    [HEADGEAR_FOX_MASK] = { "fox", "Fox Mask" },
};
static const item_name_t weapons[NUM_WEAPONS] = {
    [WEAPON_KATANA] = { "katana", "Katana" },
    [WEAPON_KANABO] = { "kanabo", "Kanabo" },
};
static const item_name_t backs[NUM_BACKS] = {
    [BACK_BANNER] = { "banner", "Banner" },
    [BACK_QUIVER] = { "quiver", "Quiver" },
};

const character_type_t samurai_type = {
    .name = { "samurai", "Samurai" },
    .slots = {
        [SLOT_HEADGEAR] = { { "helmet", "Headgear" }, headgears, NUM_HEADGEARS },
        [SLOT_WEAPON] = { { "weapon", "Weapon" }, weapons, NUM_WEAPONS },
        [SLOT_BACK] = { { "back", "Back" }, backs, NUM_BACKS },
    },
    .radius = 1.6f,
    .params = &params,
    .params_desc = &params_desc,
    .sizes = &params.sizes,
    .tint = &params.lacing,
    .rest = &samurai_rest,
    .shape = &shape,
    .movement = {
        .walk_speed = 1.25f,
        .run_speed = 3.7f,
        .acceleration = 15.0f,
        .turn_rate = 15.0f,
        .jump_speed = 4.9f,
        .gravity = 12.0f,
        .lean = 0.06f,
    },
    // glides over the ground: long flat steps, and the upper body hardly moves
    .gait = {
        .walk = {
            .stance = 0.62f,
            .travel = 0.46f,
            .lift = 0.045f,
            .foot_pitch = 0.5f,
            .height = -0.045f,
            .bob = 0.005f,
            .sway = 0.008f,
            .hips = { .lean = 0.02f, .twist = 0.10f, .roll = 0.01f },
            .chest = { .lean = 0.03f, .twist = 0.13f, .roll = 0.01f },
            .head = { .lean = -0.03f, .twist = 0.03f },
        },
        .run = {
            .stance = 0.40f,
            .travel = 0.64f,
            .lift = 0.17f,
            .foot_pitch = 0.85f,
            .height = -0.075f,
            .bob = 0.016f,
            .sway = 0.006f,
            .hips = { .lean = 0.28f, .twist = 0.16f, .roll = 0.02f },
            .chest = { .lean = 0.22f, .twist = 0.20f, .roll = 0.02f },
            .head = { .lean = -0.42f, .twist = 0.04f },
        },
        .run_start = 1.4f,
        .run_full = 3.2f,
    },
    .tail = { .stiffness = { 700.0f, 130.0f }, .damping = { 30.0f, 9.0f } },
    .trail_from = 0.35f,
    .trail_to = 0.98f,
    .clips = samurai_clips,
    .init_clips = samurai_moves_init,
    .idle_pose = samurai_idle_pose,
    .gait_pose = samurai_gait_pose,
    .action_pose = samurai_action_pose,
    .clearance = &clearance,
    .solve_props = solve_props,
    .build_body = samurai_body_build,
    .build_item = build_item,
    .cloth = {
        .cols = BANNER_COLS,
        .rows = BANNER_ROWS,
        .slot = SLOT_BACK,
        .item = BACK_BANNER,
        .bone = BONE_PROP,
        .attach_side = true,
        .wind = 2.0f,
        .rest = banner_rest,
        .build = banner_build,
    },
    .body_radius = { .torso = 0.23f, .hips = 0.27f, .head = 0.42f, .leg = 0.16f, .shin = 0.16f },
};
