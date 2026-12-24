// LLM maintained
#include "knight/knight.h"
#include "knight/knight_moves.h"

// In all poses, aim_l is the normal of the shield, and aim_r the direction of the blade.

clip_t knight_clips[NUM_ACTIONS];

//=== procedural poses ========================================================
static pose_t pose_stand(void) {
    return (pose_t){
        .hips = { 0, -0.025f, 0 },
        .hips_rot = { 0, -0.12f, 0 },
        .foot_l = { 0.025f, 0, 0.06f },
        .foot_r = { -0.035f, 0, -0.05f },
        .foot_l_rot = { 0, 0.20f, 0 },
        .foot_r_rot = { 0, -0.45f, 0 },
        .chest_rot = { 0, 0.06f, 0 },
        .head_rot = { 0, 0.06f, 0 },
        .hand_l = { 0.34f, 0.03f, 0.17f },
        .hand_r = { -0.38f, -0.02f, 0.13f },
        .aim_l = { 0.50f, 0.05f, 0.85f },
        .aim_r = { -0.42f, 0.72f, 0.55f },
        .eye_open = 1.0f,
    };
}

pose_t knight_idle_pose(float t) {
    pose_t p = pose_stand();
    const float b = sinf(t * 2.4f), b2 = sinf(t * 2.4f - 0.7f);
    p.hips.y += 0.008f * b;
    p.hips.x += 0.012f * sinf(t * 0.9f);
    p.chest_rot.x += 0.025f * b;
    p.chest_rot.z += 0.02f * sinf(t * 0.9f);
    p.hand_l.y += 0.016f * b2;
    p.hand_r.y += 0.016f * b2;
    p.aim_r.x += 0.05f * b2;
    p.squash = 0.010f * b;
    // glance around every now and then
    const float look = vm_smoothstep(0.55f, 0.8f, sinf(t * 0.55f)) - vm_smoothstep(0.55f, 0.8f, sinf(t * 0.55f + 2.4f));
    p.head_rot.y += 0.55f * look;
    p.head_rot.z += 0.06f * look;
    p.look_x = 0.03f * look;
    return p;
}

pose_t knight_gait_pose(const gait_t* gait) {
    const float run = gait->run, c = cosf(2.0f * VECMATH_PI * gait->phase);
    pose_t p = pose_stand();
    gait_pose(&p, &knight_type.gait, gait);
    const float swing = vm_lerp(0.10f, 0.15f, run) * c;
    // shield arm hangs lower and swings less, to keep the shield's top edge away from shoulder and helmet
    p.hand_l = vec3(vm_lerp(0.36f, 0.40f, run), -0.02f - 0.25f * swing, 0.13f - vm_lerp(0.8f, 0.65f, run) * swing);
    p.hand_r = vec3(-0.37f, vm_lerp(-0.01f, 0.05f, run) + 0.25f * swing, vm_lerp(0.08f, 0.02f, run) + swing);
    p.aim_l = vec3(vm_lerp(0.75f, 0.85f, run), vm_lerp(0.04f, 0.0f, run), vm_lerp(0.60f, 0.45f, run));
    // sword points up when walking, and low and forward when running,
    // the torso twist is mostly removed so that the blade stays calm
    const vec3_t blade = vec3(
        vm_lerp(-0.35f, -0.28f, run), vm_lerp(0.80f, -0.16f, run),
        vm_lerp(0.45f + swing, 0.95f, run)
    );
    p.aim_r = vec3_transform_normal(blade, euler44(vec3(0, -0.8f * run * (p.hips_rot.y + p.chest_rot.y), 0)));
    return p;
}

static pose_t pose_air(float vy) {
    pose_t p = pose_stand();
    const float up = vm_smoothstep(-2.5f, 2.5f, vy);
    p.hips = vec3(0, 0, 0);
    p.hips_rot = vec3(vm_lerp(0.10f, -0.08f, up), 0, 0);
    p.foot_l = vec3(0.03f, vm_lerp(0.04f, 0.17f, up), vm_lerp(0.10f, 0.13f, up));
    p.foot_l_rot = vec3(vm_lerp(-0.25f, 0.25f, up), 0.2f, 0);
    p.foot_r = vec3(-0.03f, vm_lerp(0.05f, 0.04f, up), vm_lerp(-0.03f, -0.13f, up));
    p.foot_r_rot = vec3(vm_lerp(0.1f, 0.9f, up), -0.2f, 0);
    p.chest_rot = vec3(vm_lerp(0.12f, -0.12f, up), 0, 0);
    p.head_rot = vec3(vm_lerp(0.20f, -0.20f, up), 0, 0);
    p.hand_l = vec3(0.52f, vm_lerp(0.42f, 0.26f, up), 0.10f);
    p.hand_r = vec3(-0.52f, vm_lerp(0.45f, 0.30f, up), 0.08f);
    p.aim_l = vec3(0.9f, -0.1f, 0.45f);
    p.aim_r = vec3(-0.75f, 0.75f, 0.1f);
    p.squash = 0.012f * fabsf(vy);
    p.eye_open = 1.15f;
    p.look_y = vm_lerp(-0.015f, 0.015f, up);
    return p;
}

static pose_t pose_block(float t) {
    pose_t p = pose_stand();
    const float b = sinf(t * 5.0f);
    p.hips = vec3(0, -0.095f + 0.005f * b, -0.02f);
    p.hips_rot = vec3(0.12f, -0.35f, 0);
    p.foot_l = vec3(0.03f, 0, 0.15f);
    p.foot_r = vec3(-0.07f, 0, -0.13f);
    p.chest_rot = vec3(0.12f, -0.15f, 0);
    p.head_rot = vec3(-0.12f, 0.45f, 0);
    p.hand_l = vec3(0.16f, 0.17f, 0.32f);
    p.aim_l = vec3(0.48f, 0.12f, 0.85f);
    p.hand_r = vec3(-0.42f, 0.10f, -0.02f);
    p.aim_r = vec3(-0.25f, 0.55f, 0.75f);
    p.eye_open = 0.50f;
    p.eye_angry = 0.38f;
    return p;
}

static pose_t pose_dance(float t) {
    pose_t p = pose_stand();
    const float w = 2.0f * VECMATH_PI * 1.15f * t;
    const float s = sinf(w), bounce = fabsf(cosf(w));
    // a pirouette every four beats
    const float turn = vm_smoothstep(0.0f, 0.12f, fmodf(t * 1.15f / 4.0f, 1.0f) - 0.86f) * 2.0f * VECMATH_PI;
    p.spin = turn;
    p.hips = vec3(0.075f * s, -0.075f + 0.055f * bounce, 0);
    p.hips_rot = vec3(0, 0.22f * s, -0.16f * s);
    p.foot_l = vec3(0.045f, 0.09f * vm_smoothstep(0.3f, 1.0f, -s), 0.02f);
    p.foot_r = vec3(-0.045f, 0.09f * vm_smoothstep(0.3f, 1.0f, s), 0.02f);
    p.foot_l_rot = vec3(0.4f * vm_smoothstep(0.3f, 1.0f, -s), 0.35f, 0);
    p.foot_r_rot = vec3(0.4f * vm_smoothstep(0.3f, 1.0f, s), -0.35f, 0);
    p.chest_rot = vec3(0.04f, -0.20f * s, 0.24f * s);
    p.head_rot = vec3(0.08f * cosf(2.0f * w), 0.1f * s, -0.26f * s);
    p.hand_l = vec3(0.54f, 0.13f + 0.12f * s, 0.20f);
    p.hand_r = vec3(-0.49f, 0.29f - 0.19f * s, 0.20f);
    p.aim_l = vec3(0.55f, 0.15f, 0.85f);
    p.aim_r = vec3(-0.35f + 0.35f * s, 1.0f, 0.25f);
    p.squash = 0.05f * (bounce - 0.6f);
    p.eye_open = 0.72f;
    p.eye_angry = -0.45f;
    return p;
}

pose_t knight_action_pose(const character_t* k) {
    switch (k->action) {
        case ACTION_BLOCK: return pose_block(k->time);
        case ACTION_DANCE: return pose_dance(k->action_time);
        case ACTION_AIR: return pose_air(k->vel.y);
        default: return clip_sample(&knight_clips[k->action], k->action_time);
    }
}

//=== clips ===================================================================
void knight_moves_init(void) {
    const pose_t stand = pose_stand();
    pose_t p;

    // diagonal slash from the upper right to the lower left
    clip_t* c = &knight_clips[ACTION_SLASH];
    *c = (clip_t){
        .name = "slash",
        .duration = 0.72f,
        .blend_in = 0.05f,
        .blend_out = 0.18f,
        .legs_free = 0.45f,
        .combo_time = 0.36f,
        .strikes = { { 0.26f, 1.0f } },
    };
    clip_key(c, 0, stand);
    p = stand;
    p.eye_open = 0.52f;
    p.eye_angry = 0.42f;
    p.hips = vec3(-0.03f, -0.05f, -0.05f);
    p.hips_rot = vec3(-0.05f, -0.45f, 0);
    p.chest_rot = vec3(-0.10f, -0.60f, -0.08f);
    p.head_rot = vec3(0.05f, 0.75f, 0);
    p.foot_l = vec3(0.02f, 0, 0.08f);
    p.foot_r = vec3(-0.05f, 0, -0.13f);
    p.hand_r = vec3(-0.47f, 0.42f, -0.04f);
    p.aim_r = vec3(-0.25f, 0.75f, -0.75f);
    p.hand_l = vec3(0.30f, 0.12f, 0.24f);
    p.squash = 0.03f;
    clip_key(c, 0.15f, p);
    p.hips = vec3(0.01f, -0.06f, 0.06f);
    p.hips_rot = vec3(0.12f, 0.05f, 0);
    p.chest_rot = vec3(0.16f, 0.10f, 0.04f);
    p.head_rot = vec3(-0.15f, -0.08f, 0);
    p.foot_l = vec3(0.03f, 0.02f, 0.20f);
    p.hand_r = vec3(-0.25f, 0.21f, 0.34f);
    p.aim_r = vec3(-0.05f, 0.35f, 1.0f);
    p.hand_l = vec3(0.38f, 0.06f, 0.06f);
    p.aim_l = vec3(0.9f, 0.05f, 0.4f);
    p.squash = 0;
    clip_key(c, 0.25f, p);
    p.hips = vec3(0.03f, -0.09f, 0.08f);
    p.hips_rot = vec3(0.14f, 0.35f, 0);
    p.chest_rot = vec3(0.20f, 0.55f, 0.10f);
    p.head_rot = vec3(-0.18f, -0.65f, 0);
    p.foot_l = vec3(0.03f, 0, 0.20f);
    p.foot_r_rot.x = 0.35f;
    p.foot_r.y = 0.05f;
    p.hand_r = vec3(0.08f, 0.07f, 0.35f);
    p.aim_r = vec3(0.85f, -0.35f, 0.40f);
    p.squash = -0.03f;
    clip_key(c, 0.32f, p);
    p.chest_rot.y = 0.66f;
    p.hand_r = vec3(0.10f, 0.05f, 0.34f);
    p.aim_r = vec3(0.95f, -0.42f, 0.10f);
    clip_key(c, 0.46f, p);
    clip_key(c, 0.72f, stand);

    // horizontal backhand, picks up where the slash ends
    c = &knight_clips[ACTION_BACKHAND];
    *c = (clip_t){
        .name = "backhand",
        .duration = 0.72f,
        .blend_in = 0.08f,
        .blend_out = 0.18f,
        .legs_free = 0.45f,
        .combo_time = 0.36f,
        .strikes = { { 0.23f, 1.0f } },
    };
    p.hand_r = vec3(0.04f, 0.14f, 0.34f);
    p.aim_r = vec3(0.95f, 0.10f, 0.12f);
    p.chest_rot = vec3(0.05f, 0.75f, 0);
    p.head_rot = vec3(-0.05f, -0.80f, 0);
    p.foot_r_rot.x = 0;
    p.foot_r.y = 0;
    p.squash = 0.02f;
    clip_key(c, 0, p);
    clip_key(c, 0.12f, p);
    p.hips = vec3(0, -0.07f, 0.09f);
    p.hips_rot = vec3(0.08f, -0.05f, 0);
    p.chest_rot = vec3(0.08f, 0, 0);
    p.head_rot = vec3(-0.08f, 0.05f, 0);
    p.foot_r = vec3(-0.03f, 0.03f, 0.06f);
    p.foot_l = vec3(0.03f, 0, 0.10f);
    p.hand_r = vec3(-0.14f, 0.20f, 0.36f);
    p.aim_r = vec3(0.20f, 0.08f, 1.0f);
    p.squash = 0;
    clip_key(c, 0.21f, p);
    p.hips_rot = vec3(0.05f, -0.40f, 0);
    p.chest_rot = vec3(0.02f, -0.55f, -0.10f);
    p.head_rot = vec3(-0.05f, 0.75f, 0);
    p.foot_r = vec3(-0.05f, 0, 0.14f);
    p.foot_l = vec3(0.04f, 0, -0.02f);
    p.hand_r = vec3(-0.58f, 0.26f, 0.10f);
    p.aim_r = vec3(-1.0f, 0.15f, -0.05f);
    p.hand_l = vec3(0.44f, 0.12f, 0.08f);
    p.squash = -0.02f;
    clip_key(c, 0.29f, p);
    p.chest_rot.y = -0.64f;
    p.aim_r = vec3(-0.95f, 0.22f, -0.35f);
    clip_key(c, 0.45f, p);
    clip_key(c, 0.72f, stand);

    // leaping overhead smash
    c = &knight_clips[ACTION_SMASH];
    *c = (clip_t){
        .name = "smash",
        .duration = 1.25f,
        .blend_in = 0.08f,
        .blend_out = 0.2f,
        .legs_free = 1.0f,
        .combo_time = 2.0f,
        .strikes = { { 0.62f, 3.0f } },
        .impact = 1.0f,
    };
    p = stand;
    p.eye_open = 0.52f;
    p.eye_angry = 0.42f;
    p.hips = vec3(0, -0.14f, -0.02f);
    p.hips_rot = vec3(0.25f, 0, 0);
    p.chest_rot = vec3(0.25f, -0.2f, 0);
    p.head_rot = vec3(-0.25f, 0.15f, 0);
    p.hand_r = vec3(-0.34f, 0.00f, -0.12f);
    p.aim_r = vec3(-0.35f, 0.2f, -0.9f);
    p.hand_l = vec3(0.47f, 0.08f, 0.10f);
    p.squash = -0.10f;
    clip_key(c, 0, p);
    clip_key(c, 0.12f, p);
    p.hips = vec3(0, 0.42f, 0.02f);
    p.hips_rot = vec3(-0.22f, 0, 0);
    p.chest_rot = vec3(-0.30f, 0, 0);
    p.head_rot = vec3(0.30f, 0, 0);
    p.foot_l = vec3(0.04f, 0.50f, -0.02f);
    p.foot_r = vec3(-0.04f, 0.42f, -0.16f);
    p.foot_l_rot = vec3(0.5f, 0.2f, 0);
    p.foot_r_rot = vec3(0.8f, -0.2f, 0);
    p.hand_r = vec3(-0.49f, 0.53f, 0.08f);
    p.aim_r = vec3(-0.08f, 0.45f, -0.9f);
    p.hand_l = vec3(0.54f, 0.22f, 0.12f);
    p.squash = 0.10f;
    clip_key(c, 0.34f, p);
    p.hips.y = 0.50f;
    p.hips_rot.x = -0.26f;
    p.aim_r = vec3(-0.08f, 0.20f, -1.0f);
    p.squash = 0.02f;
    p.foot_l = vec3(0.04f, 0.56f, 0.06f);
    p.foot_r = vec3(-0.04f, 0.52f, -0.10f);
    clip_key(c, 0.46f, p);
    p.hips = vec3(0, 0.10f, 0.06f);
    p.hips_rot = vec3(0.25f, 0, 0);
    p.chest_rot = vec3(0.25f, 0.05f, 0);
    p.head_rot = vec3(-0.1f, 0, 0);
    p.foot_l = vec3(0.05f, 0.10f, 0.20f);
    p.foot_r = vec3(-0.06f, 0.12f, -0.06f);
    p.foot_l_rot = vec3(0, 0.2f, 0);
    p.foot_r_rot = vec3(0.3f, -0.3f, 0);
    p.hand_r = vec3(-0.40f, 0.36f, 0.34f);
    p.aim_r = vec3(-0.05f, 0.70f, 0.80f);
    p.squash = 0.08f;
    clip_key(c, 0.555f, p);
    p.hips = vec3(0, -0.15f, 0.04f);
    p.hips_rot = vec3(0.35f, 0, 0);
    p.chest_rot = vec3(0.38f, 0.10f, 0);
    p.head_rot = vec3(-0.45f, -0.05f, 0);
    p.foot_l = vec3(0.05f, 0, 0.20f);
    p.foot_r = vec3(-0.08f, 0, -0.12f);
    p.foot_r_rot = vec3(0, -0.4f, 0);
    p.hand_r = vec3(-0.08f, 0.14f, 0.34f);
    p.aim_r = vec3(0.02f, 0.38f, 1.0f);
    p.hand_l = vec3(0.46f, 0.16f, -0.02f);
    p.aim_l = vec3(0.95f, 0, 0.2f);
    p.squash = -0.12f;
    clip_key(c, 0.62f, p);
    p.squash = -0.02f;
    p.hips.y = -0.13f;
    clip_key(c, 0.72f, p);
    clip_key(c, 0.92f, p);
    clip_key(c, 1.25f, stand);

    // whirlwind, two full turns with stretched out blade
    c = &knight_clips[ACTION_SPIN];
    *c = (clip_t){
        .name = "whirlwind",
        .duration = 1.45f,
        .blend_in = 0.08f,
        .blend_out = 0.2f,
        .legs_free = 1.25f,
        .combo_time = 2.0f,
        .strikes = { { 0.45f, 1.0f }, { 0.75f, 1.0f } },
    };
    p = stand;
    p.eye_open = 0.52f;
    p.eye_angry = 0.42f;
    p.hips = vec3(0, -0.11f, 0);
    p.hips_rot = vec3(0.05f, -0.35f, 0);
    p.chest_rot = vec3(0.05f, -0.75f, 0);
    p.head_rot = vec3(0, 0.9f, 0);
    p.hand_r = vec3(-0.52f, 0.12f, -0.12f);
    p.aim_r = vec3(-0.7f, 0, -0.7f);
    p.spin = -0.35f;
    p.squash = -0.05f;
    clip_key(c, 0, p);
    clip_key(c, 0.20f, p);
    p.hips = vec3(0, 0.02f, 0);
    p.hips_rot = vec3(0, 0, 0.06f);
    p.chest_rot = vec3(0, 0, 0.10f);
    p.head_rot = vec3(0, 0.25f, 0);
    p.foot_l = vec3(-0.05f, 0.06f, 0.02f);
    p.foot_l_rot = vec3(0.45f, 0, 0);
    p.foot_r = vec3(-0.02f, 0.18f, -0.10f);
    p.foot_r_rot = vec3(0.8f, 0, 0);
    p.hand_r = vec3(-0.62f, 0.26f, 0.06f);
    p.aim_r = vec3(-1, 0.02f, 0.10f);
    p.hand_l = vec3(0.60f, 0.17f, 0.06f);
    p.aim_l = vec3(0.9f, 0, 0.35f);
    p.spin = 1.0f;
    p.squash = 0.04f;
    clip_key(c, 0.34f, p);
    p.spin = 2.0f * 2.0f * VECMATH_PI - 0.8f;
    clip_key(c, 0.94f, p);
    p = stand;
    p.hips = vec3(0.01f, -0.10f, 0);
    p.chest_rot = vec3(0.08f, 0.35f, 0.05f);
    p.head_rot = vec3(0, -0.35f, 0);
    p.foot_l = vec3(0.06f, 0, 0.10f);
    p.foot_r = vec3(-0.08f, 0, -0.10f);
    p.hand_r = vec3(-0.45f, 0.14f, 0.22f);
    p.aim_r = vec3(-0.55f, 0.02f, 0.80f);
    p.hand_l = vec3(0.50f, 0.02f, 0.14f);
    p.spin = 2.0f * 2.0f * VECMATH_PI;
    p.squash = -0.05f;
    clip_key(c, 1.08f, p);
    p = stand;
    p.spin = 2.0f * 2.0f * VECMATH_PI;
    clip_key(c, 1.45f, p);

    // victory hops with raised sword
    c = &knight_clips[ACTION_CHEER];
    *c = (clip_t){
        .name = "cheer",
        .duration = 1.9f,
        .blend_in = 0.1f,
        .blend_out = 0.2f,
        .legs_free = 1.7f,
        .combo_time = 3.0f,
    };
    pose_t down = stand, up = stand;
    down.hips = vec3(0, -0.10f, 0);
    down.hips_rot = vec3(0.05f, 0, 0);
    down.squash = -0.08f;
    down.eye_open = 0.7f;
    down.eye_angry = -0.5f;
    down.foot_l = vec3(0.03f, 0, 0.02f);
    down.foot_r = vec3(-0.03f, 0, 0.02f);
    down.hand_r = vec3(-0.50f, 0.34f, 0.18f);
    down.aim_r = vec3(-0.25f, 1, 0.1f);
    down.hand_l = vec3(0.46f, 0.12f, 0.10f);
    down.aim_l = vec3(0.8f, 0, 0.6f);
    up.hips = vec3(0, 0.24f, 0);
    up.hips_rot = vec3(-0.08f, 0, 0);
    up.squash = 0.06f;
    up.eye_open = 0.7f;
    up.eye_angry = -0.5f;
    up.foot_l = vec3(0.06f, 0.24f, 0.03f);
    up.foot_r = vec3(-0.06f, 0.24f, -0.03f);
    up.foot_l_rot.x = up.foot_r_rot.x = 0.6f;
    up.chest_rot = vec3(-0.12f, 0.1f, -0.12f);
    up.head_rot = vec3(-0.12f, 0, -0.06f);
    up.hand_r = vec3(-0.49f, 0.50f, 0.20f);
    up.aim_r = vec3(-0.12f, 1, 0.10f);
    up.hand_l = vec3(0.52f, 0.36f, 0.08f);
    up.aim_l = vec3(0.75f, 0.2f, 0.6f);
    clip_key(c, 0, stand);
    clip_key(c, 0.20f, down);
    clip_key(c, 0.42f, up);
    clip_key(c, 0.64f, down);
    clip_key(c, 0.86f, up);
    clip_key(c, 1.08f, down);
    up.hips = vec3(0, -0.01f, 0);
    up.foot_l = stand.foot_l;
    up.foot_r = stand.foot_r;
    up.foot_l_rot = stand.foot_l_rot;
    up.foot_r_rot = stand.foot_r_rot;
    up.squash = 0.03f;
    clip_key(c, 1.24f, up);
    clip_key(c, 1.60f, up);
    clip_key(c, 1.90f, stand);

    // jump anticipation and landing
    c = &knight_clips[ACTION_CROUCH];
    *c = (clip_t){ .name = "jump", .duration = 0.10f, .blend_in = 0.07f, .legs_free = 1.0f, .combo_time = 3.0f };
    p = stand;
    p.hips = vec3(0, -0.15f, -0.02f);
    p.hips_rot = vec3(0.25f, 0, 0);
    p.chest_rot = vec3(0.15f, 0, 0);
    p.head_rot = vec3(-0.25f, 0, 0);
    p.hand_l = vec3(0.40f, 0.00f, -0.08f);
    p.hand_r = vec3(-0.42f, 0.00f, -0.10f);
    p.aim_l = vec3(1, 0, 0.1f);
    p.aim_r = vec3(-0.4f, 0.3f, -0.8f);
    p.squash = -0.12f;
    clip_key(c, 0, p);
    clip_key(c, 0.10f, p);
    c = &knight_clips[ACTION_LAND];
    *c = (clip_t){
        .name = "land",
        .duration = 0.34f,
        .blend_in = 0.05f,
        .blend_out = 0.12f,
        .legs_free = 0.08f,
        .combo_time = 3.0f,
    };
    p.hand_l = vec3(0.50f, 0.18f, 0.12f);
    p.hand_r = vec3(-0.50f, 0.18f, 0.12f);
    p.aim_r = vec3(-0.6f, 0.6f, 0.4f);
    p.aim_l = vec3(0.8f, 0, 0.5f);
    p.squash = -0.14f;
    p.eye_open = 0.5f;
    clip_key(c, 0, p);
    clip_key(c, 0.08f, p);
    clip_key(c, 0.34f, stand);

    // hit by a weapon
    c = &knight_clips[ACTION_HIT];
    *c = (clip_t){
        .name = "ouch",
        .duration = 0.42f,
        .blend_in = 0.04f,
        .blend_out = 0.15f,
        .legs_free = 0.25f,
        .combo_time = 3.0f,
    };
    p = stand;
    p.eye_open = 0.25f;
    p.eye_angry = -0.5f;
    p.hips = vec3(0, -0.07f, -0.07f);
    p.hips_rot = vec3(-0.22f, 0.10f, 0);
    p.chest_rot = vec3(-0.30f, 0.30f, 0.08f);
    p.head_rot = vec3(0.35f, -0.15f, -0.12f);
    p.foot_l = vec3(0.03f, 0, 0.10f);
    p.foot_r = vec3(-0.05f, 0, -0.17f);
    p.hand_l = vec3(0.52f, 0.10f, 0.10f);
    p.hand_r = vec3(-0.52f, 0.16f, 0.06f);
    p.aim_r = vec3(-0.7f, 0.7f, 0.1f);
    p.aim_l = vec3(0.9f, 0.1f, 0.4f);
    p.squash = -0.05f;
    clip_key(c, 0, p);
    clip_key(c, 0.10f, p);
    clip_key(c, 0.42f, stand);

    // The helmet is so large that the body doesn't lie flat on the ground.
    c = &knight_clips[ACTION_FALL];
    *c = (clip_t){
        .name = "knocked down",
        .duration = 2.7f,
        .blend_in = 0.06f,
        .blend_out = 0.15f,
        .legs_free = 100.0f,
        .combo_time = 100.0f,
    };
    p.hips = vec3(0, 0.03f, -0.12f);
    p.hips_rot = vec3(-0.65f, 0, 0);
    p.chest_rot = vec3(-0.10f, 0, 0);
    p.head_rot = vec3(0.35f, 0, 0);
    p.foot_l = vec3(0.04f, 0.18f, 0.14f);
    p.foot_r = vec3(-0.04f, 0.10f, 0.08f);
    p.foot_l_rot = vec3(-0.7f, 0.2f, 0);
    p.foot_r_rot = vec3(-0.5f, -0.2f, 0);
    p.hand_l = vec3(0.55f, 0.30f, 0.18f);
    p.hand_r = vec3(-0.55f, 0.32f, 0.18f);
    p.aim_r = vec3(-0.8f, 0.6f, 0.3f);
    p.squash = 0.04f;
    clip_key(c, 0, p);
    clip_key(c, 0.12f, p);
    p.hips = vec3(0, -0.27f, -0.24f);
    p.hips_rot = vec3(-1.25f, 0, 0);
    p.chest_rot = vec3(-0.02f, 0, 0);
    p.head_rot = vec3(0.05f, 0, 0);
    p.foot_l = vec3(0.07f, 0.00f, 0.14f);
    p.foot_r = vec3(-0.07f, -0.01f, 0.10f);
    p.foot_l_rot = vec3(-1.15f, 0.3f, 0);
    p.foot_r_rot = vec3(-1.15f, -0.3f, 0);
    p.hand_l = vec3(0.56f, 0.06f, 0.06f);
    p.hand_r = vec3(-0.56f, 0.10f, 0.02f);
    p.aim_r = vec3(-0.95f, 0.25f, 0.12f);
    p.aim_l = vec3(0.35f, 0, 1.0f);
    p.squash = -0.06f;
    p.eye_open = 0.08f;
    clip_key(c, 0.36f, p);
    p.squash = 0;
    p.head_rot.z = 0.10f;
    clip_key(c, 0.50f, p);
    p.head_rot.z = -0.08f;
    clip_key(c, 1.35f, p);
    // sit up, and then get up from a crouch
    p.eye_open = 0.7f;
    p.hips = vec3(0, -0.29f, -0.18f);
    p.hips_rot = vec3(-0.35f, 0, 0);
    p.chest_rot = vec3(0.30f, 0.15f, 0);
    p.head_rot = vec3(-0.05f, -0.1f, 0);
    p.foot_l = vec3(0.06f, 0, 0.14f);
    p.foot_r = vec3(-0.06f, 0, 0.05f);
    p.foot_l_rot = vec3(-0.3f, 0.3f, 0);
    p.foot_r_rot = vec3(0, -0.3f, 0);
    p.hand_l = vec3(0.46f, -0.05f, 0.12f);
    p.hand_r = vec3(-0.48f, -0.06f, 0.08f);
    p.aim_r = vec3(-0.6f, 0.35f, 0.7f);
    p.aim_l = vec3(0.8f, 0, 0.6f);
    clip_key(c, 1.80f, p);
    p.hips = vec3(0, -0.20f, 0.02f);
    p.hips_rot = vec3(0.35f, 0, 0);
    p.chest_rot = vec3(0.20f, 0, 0);
    p.head_rot = vec3(-0.35f, 0, 0);
    p.foot_l = vec3(0.03f, 0, 0.10f);
    p.foot_l_rot = vec3(0, 0.2f, 0);
    p.foot_r = vec3(-0.05f, 0, -0.06f);
    p.squash = -0.04f;
    clip_key(c, 2.20f, p);
    clip_key(c, 2.70f, stand);

    knight_clips[ACTION_BLOCK] = (clip_t){ .name = "block", .blend_in = 0.10f, .blend_out = 0.15f, .combo_time = 3.0f };
    knight_clips[ACTION_DANCE] = (clip_t){ .name = "dance", .blend_in = 0.20f, .blend_out = 0.20f, .combo_time = 3.0f };
    knight_clips[ACTION_AIR] = (clip_t){ .name = "jump", .blend_in = 0.08f, .legs_free = 100.0f, .combo_time = 3.0f };
}
