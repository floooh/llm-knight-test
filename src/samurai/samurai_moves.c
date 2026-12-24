// LLM maintained
// Compared to the knight: a short anticipation, one fast cut, and then the last pose is held for a
// moment. The body stays low and calm instead of bouncing, squash and stretch is hardly used.
#include "samurai/samurai.h"
#include "samurai/samurai_moves.h"

// In all poses, aim_r is the direction of the blade. The arms are too short for holding the weapon with
// both hands, they would always go through the chest.

clip_t samurai_clips[NUM_ACTIONS];

//=== procedural poses ========================================================
// middle guard: the right foot is in front, the blade points at the throat of the opponent, and the left
// hand rests on the scabbard
static pose_t pose_stand(void) {
    return (pose_t){
        .hips = { 0, -0.035f, 0 },
        .hips_rot = { 0, 0.22f, 0 },
        .foot_l = { 0.015f, 0, -0.10f },
        .foot_r = { -0.015f, 0, 0.11f },
        .foot_l_rot = { 0, 0.55f, 0 },
        .foot_r_rot = { 0, 0.02f, 0 },
        .chest_rot = { 0.02f, -0.06f, 0 },
        .head_rot = { 0, -0.16f, 0 },
        .hand_l = { 0.33f, -0.10f, 0.12f },
        .hand_r = { -0.25f, 0.01f, 0.33f },
        .aim_l = { 0, 0, 1 },
        .aim_r = { 0.20f, 0.62f, 0.76f },
        .eye_open = 0.90f,
        .eye_angry = 0.12f,
    };
}

pose_t samurai_idle_pose(float t) {
    pose_t p = pose_stand();
    // slow and deep breaths, the blade follows a little later
    const float b = sinf(t * 1.5f), b2 = sinf(t * 1.5f - 0.9f);
    p.hips.y += 0.005f * b;
    p.chest_rot.x += 0.014f * b;
    p.hand_r.y += 0.010f * b2;
    p.aim_r.x += 0.05f * sinf(t * 0.7f);
    p.aim_r.y += 0.03f * b2;
    // only the eyes look around, and the head follows a bit
    const float look = vm_smoothstep(0.55f, 0.8f, sinf(t * 0.45f)) - vm_smoothstep(0.55f, 0.8f, sinf(t * 0.45f + 2.4f));
    p.head_rot.y += 0.30f * look;
    p.look_x = 0.03f * look;
    return p;
}

// one hand on the scabbard, the blade points down and trails behind the body when running
pose_t samurai_gait_pose(const gait_t* gait) {
    const float run = gait->run, c = cosf(2.0f * VECMATH_PI * gait->phase);
    pose_t p = pose_stand();
    gait_pose(&p, &samurai_type.gait, gait);
    p.hand_l = vec3(0.33f, -0.11f, vm_lerp(0.12f, 0.08f, run) - 0.015f * c);
    p.hand_r = vec3(
        vm_lerp(-0.34f, -0.38f, run), vm_lerp(-0.13f, -0.02f, run),
        vm_lerp(0.10f + 0.035f * c, -0.24f + 0.03f * c, run)
    );
    // the torso twist is removed so that the blade stays calm
    const vec3_t blade = vec3(vm_lerp(-0.22f, -0.30f, run), vm_lerp(-0.36f, -0.22f, run), vm_lerp(0.90f, -0.92f, run));
    p.aim_r = vec3_transform_normal(blade, euler44(vec3(0, -(p.hips_rot.y + p.chest_rot.y), 0)));
    return p;
}

// one knee is pulled up, the blade is held behind the body
static pose_t pose_air(float vy) {
    pose_t p = pose_stand();
    const float up = vm_smoothstep(-3.0f, 3.0f, vy);
    p.hips = vec3(0, 0.02f, 0);
    p.hips_rot = vec3(vm_lerp(0.10f, 0.22f, up), 0.10f, 0);
    p.foot_l = vec3(0, vm_lerp(0.03f, 0.05f, up), vm_lerp(-0.10f, -0.24f, up));
    p.foot_l_rot = vec3(vm_lerp(0.35f, 1.0f, up), 0.1f, 0);
    p.foot_r = vec3(0, vm_lerp(0.06f, 0.25f, up), vm_lerp(0.14f, 0.12f, up));
    p.foot_r_rot = vec3(vm_lerp(-0.1f, 0.35f, up), 0, 0);
    p.chest_rot = vec3(vm_lerp(0.18f, 0.10f, up), -0.15f, 0);
    p.head_rot = vec3(vm_lerp(0.05f, -0.28f, up), 0.05f, 0);
    p.hand_l = vec3(0.36f, vm_lerp(0.24f, 0.10f, up), 0.14f);
    p.hand_r = vec3(-0.38f, vm_lerp(0.20f, 0.06f, up), -0.14f);
    p.aim_r = vec3(-0.40f, vm_lerp(0.60f, 0.05f, up), -0.80f);
    p.squash = 0.006f * fabsf(vy);
    return p;
}

// the left hand supports the back of the blade
static pose_t pose_block(float t) {
    pose_t p = pose_stand();
    p.hips = vec3(0, -0.10f + 0.003f * sinf(t * 3.0f), -0.03f);
    p.hips_rot = vec3(0.06f, 0.20f, 0);
    p.foot_l = vec3(0.05f, 0, -0.17f);
    p.foot_r = vec3(-0.03f, 0, 0.14f);
    p.chest_rot = vec3(0.04f, -0.12f, 0);
    p.head_rot = vec3(-0.04f, -0.08f, 0);
    p.hand_r = vec3(-0.27f, 0.13f, 0.28f);
    p.aim_r = vec3(0.90f, 0.34f, 0.10f);
    p.hand_l = vec3(0.16f, 0.27f, 0.30f);
    p.eye_open = 0.60f;
    p.eye_angry = 0.28f;
    return p;
}

// A flowing sword kata: the blade draws a slow figure of eight, while the weight moves from one leg
// to the other. Sometimes there is a turn on one leg.
static pose_t pose_dance(float t) {
    pose_t p = pose_stand();
    const float w = 2.0f * VECMATH_PI * 0.42f * t;
    const float s = sinf(w), c = cosf(w), s2 = sinf(2.0f * w);
    // one turn in every third cycle, while the weight is on the left leg
    const float cycle = fmodf(t * 0.42f / 3.0f, 1.0f);
    p.spin = 2.0f * VECMATH_PI * vm_smoothstep(0.68f, 0.92f, cycle);
    const float lift_r = vm_smoothstep(0.55f, 1.0f, s), lift_l = vm_smoothstep(0.75f, 1.0f, -s);
    p.hips = vec3(0.075f * s, -0.085f - 0.030f * cosf(2.0f * w), 0);
    p.hips_rot = vec3(0.02f, 0.22f * s, -0.04f * s);
    p.foot_l = vec3(0.09f, 0.05f * lift_l, -0.03f);
    p.foot_l_rot = vec3(0.3f * lift_l, 0.45f, 0);
    // crane stance
    p.foot_r = vec3(vm_lerp(-0.09f, 0.0f, lift_r), 0.24f * lift_r, vm_lerp(0.03f, 0.12f, lift_r));
    p.foot_r_rot = vec3(0.5f * lift_r, -0.30f, 0);
    p.chest_rot = vec3(0.02f, 0.30f * c, 0.05f * s);
    p.head_rot = vec3(0, -0.20f * c, -0.03f * s);
    p.hand_r = vec3(-0.20f - 0.13f * c, 0.10f + 0.13f * s2, 0.24f);
    p.aim_r = vec3(-0.85f * cosf(w - 0.55f), 0.25f + 0.55f * sinf(2.0f * w - 0.55f), 0.50f + 0.20f * s);
    p.hand_l = vec3(0.36f + 0.05f * s, 0.12f - 0.10f * s2, 0.16f - 0.10f * c);
    p.eye_open = 0.40f;
    p.eye_angry = 0;
    return p;
}

pose_t samurai_action_pose(const character_t* c) {
    switch (c->action) {
        case ACTION_BLOCK: return pose_block(c->time);
        case ACTION_DANCE: return pose_dance(c->action_time);
        case ACTION_AIR: return pose_air(c->vel.y);
        default: return clip_sample(&samurai_clips[c->action], c->action_time);
    }
}

//=== clips ===================================================================
static pose_t pose_attack(void) {
    pose_t p = pose_stand();
    p.eye_open = 0.60f;
    p.eye_angry = 0.30f;
    return p;
}

void samurai_moves_init(void) {
    const pose_t stand = pose_stand();

    // quick step forward with a diagonal cut from the upper right to the lower left
    clip_t* c = &samurai_clips[ACTION_SLASH];
    *c = (clip_t){
        .name = "slash",
        .duration = 0.66f,
        .blend_in = 0.04f,
        .blend_out = 0.16f,
        .legs_free = 0.42f,
        .combo_time = 0.30f,
        .strikes = { { 0.17f, 1.0f } },
        .dash = { 0.07f, 0.20f, 2.4f },
    };
    clip_key(c, 0, stand);
    pose_t p = pose_attack();
    p.hips = vec3(-0.01f, -0.07f, -0.03f);
    p.hips_rot = vec3(0, -0.10f, 0);
    p.chest_rot = vec3(-0.04f, -0.45f, -0.04f);
    p.head_rot = vec3(0.02f, 0.46f, 0);
    p.hand_l = vec3(0.24f, 0.10f, 0.34f);
    p.hand_r = vec3(-0.42f, 0.33f, 0.14f);
    p.aim_r = vec3(-0.22f, 0.80f, -0.55f);
    clip_key(c, 0.09f, p);
    p.hips = vec3(0, -0.10f, 0.05f);
    p.hips_rot = vec3(0.10f, 0.12f, 0);
    p.chest_rot = vec3(0.08f, 0.05f, 0.02f);
    p.head_rot = vec3(-0.10f, -0.12f, 0);
    p.foot_r = vec3(-0.02f, 0.02f, 0.24f);
    p.foot_l = vec3(0.03f, 0, -0.16f);
    p.hand_l = vec3(0.35f, 0.02f, 0.14f);
    p.hand_r = vec3(-0.18f, 0.16f, 0.42f);
    p.aim_r = vec3(0.05f, 0.40f, 0.92f);
    clip_key(c, 0.165f, p);
    p.hips = vec3(0.01f, -0.13f, 0.08f);
    p.hips_rot = vec3(0.14f, 0.35f, 0);
    p.chest_rot = vec3(0.12f, 0.42f, 0.05f);
    p.head_rot = vec3(-0.14f, -0.68f, 0);
    p.foot_r = vec3(-0.02f, 0, 0.27f);
    p.foot_l = vec3(0.04f, 0.03f, -0.20f);
    p.foot_l_rot = vec3(0.35f, 0.45f, 0);
    p.hand_l = vec3(0.37f, 0.00f, -0.12f);
    p.hand_r = vec3(-0.07f, 0.01f, 0.40f);
    p.aim_r = vec3(0.72f, -0.48f, 0.50f);
    clip_key(c, 0.215f, p);
    // the last pose is held, and only moves a tiny bit further
    p.chest_rot.y += 0.05f;
    p.aim_r = vec3(0.76f, -0.50f, 0.42f);
    clip_key(c, 0.42f, p);
    clip_key(c, 0.66f, stand);

    // rising cut back to the upper right, starts where the first cut ends
    c = &samurai_clips[ACTION_BACKHAND];
    *c = (clip_t){
        .name = "rising cut",
        .duration = 0.68f,
        .blend_in = 0.06f,
        .blend_out = 0.16f,
        .legs_free = 0.42f,
        .combo_time = 0.30f,
        .strikes = { { 0.15f, 1.0f } },
        .dash = { 0.05f, 0.18f, 2.0f },
    };
    p.chest_rot.y += 0.08f;
    p.hips.y = -0.15f;
    clip_key(c, 0, p);
    clip_key(c, 0.07f, p);
    p.hips = vec3(0, -0.10f, 0.05f);
    p.hips_rot = vec3(0.08f, 0.10f, 0);
    p.chest_rot = vec3(0.04f, 0.05f, 0);
    p.head_rot = vec3(-0.06f, -0.12f, 0);
    p.foot_l = vec3(0.03f, 0.03f, 0.08f);
    p.foot_l_rot = vec3(0, 0.30f, 0);
    p.foot_r = vec3(-0.03f, 0, 0.06f);
    p.hand_r = vec3(-0.18f, 0.10f, 0.42f);
    p.aim_r = vec3(0.12f, 0.02f, 1.0f);
    clip_key(c, 0.145f, p);
    p.hips = vec3(-0.01f, -0.07f, 0.05f);
    p.hips_rot = vec3(0.02f, -0.30f, 0);
    p.chest_rot = vec3(-0.04f, -0.42f, -0.05f);
    p.head_rot = vec3(0.02f, 0.62f, 0);
    p.foot_l = vec3(0.03f, 0, 0.23f);
    p.foot_r = vec3(-0.05f, 0, -0.14f);
    p.foot_r_rot = vec3(0, -0.45f, 0);
    p.hand_l = vec3(0.34f, -0.06f, 0.10f);
    p.hand_r = vec3(-0.46f, 0.32f, 0.22f);
    p.aim_r = vec3(-0.66f, 0.72f, 0.22f);
    clip_key(c, 0.20f, p);
    p.chest_rot.y -= 0.05f;
    p.aim_r = vec3(-0.68f, 0.72f, 0.12f);
    clip_key(c, 0.42f, p);
    clip_key(c, 0.68f, stand);

    // long leap with a vertical cut, ends in a deep lunge
    c = &samurai_clips[ACTION_SMASH];
    *c = (clip_t){
        .name = "leaping cut",
        .duration = 1.12f,
        .blend_in = 0.06f,
        .blend_out = 0.2f,
        .legs_free = 0.95f,
        .combo_time = 2.0f,
        .strikes = { { 0.47f, 3.0f } },
        .impact = 0.5f,
        .dash = { 0.08f, 0.46f, 2.3f },
    };
    p = pose_attack();
    p.hips = vec3(0, -0.17f, 0);
    p.hips_rot = vec3(0.22f, 0.10f, 0);
    p.chest_rot = vec3(0.14f, -0.10f, 0);
    p.head_rot = vec3(-0.28f, 0, 0);
    p.hand_r = vec3(-0.34f, 0.12f, 0.28f);
    p.aim_r = vec3(-0.60f, 0.75f, 0.05f);
    clip_key(c, 0, p);
    clip_key(c, 0.08f, p);
    p.hips = vec3(0, 0.36f, 0);
    p.hips_rot = vec3(-0.06f, 0.10f, 0);
    p.chest_rot = vec3(-0.16f, -0.05f, 0);
    p.head_rot = vec3(0.16f, -0.05f, 0);
    p.foot_r = vec3(0, 0.56f, 0.12f);
    p.foot_r_rot = vec3(0.3f, 0, 0);
    p.foot_l = vec3(0, 0.38f, -0.26f);
    p.foot_l_rot = vec3(1.0f, 0.1f, 0);
    // the helmet is too big for raising both hands above it, so the right hand swings back beside it
    p.hand_r = vec3(-0.53f, 0.38f, 0.02f);
    p.aim_r = vec3(-0.35f, 0.75f, -0.55f);
    p.hand_l = vec3(0.24f, 0.20f, 0.36f);
    p.squash = 0.03f;
    clip_key(c, 0.26f, p);
    p.hips.y = 0.38f;
    p.aim_r = vec3(-0.38f, 0.60f, -0.75f);
    clip_key(c, 0.36f, p);
    p.hips = vec3(0, 0.06f, 0.05f);
    p.hips_rot = vec3(0.20f, 0.10f, 0);
    p.chest_rot = vec3(0.16f, -0.02f, 0);
    p.head_rot = vec3(-0.14f, -0.08f, 0);
    p.foot_r = vec3(0, 0.12f, 0.28f);
    p.foot_r_rot = vec3(0, 0, 0);
    p.foot_l = vec3(0.02f, 0.10f, -0.24f);
    p.hand_r = vec3(-0.26f, 0.24f, 0.36f);
    p.aim_r = vec3(-0.18f, 0.80f, 0.56f);
    p.hand_l = vec3(0.02f, 0.14f, 0.38f);
    p.squash = 0.02f;
    clip_key(c, 0.43f, p);
    p.hips = vec3(0, -0.23f, 0.05f);
    p.hips_rot = vec3(0.26f, 0.16f, 0);
    p.chest_rot = vec3(0.20f, -0.02f, 0);
    p.head_rot = vec3(-0.38f, -0.14f, 0);
    p.foot_r = vec3(-0.02f, 0, 0.32f);
    p.foot_l = vec3(0.05f, 0.05f, -0.30f);
    p.foot_l_rot = vec3(0.70f, 0.35f, 0);
    p.hand_l = vec3(0.40f, 0.12f, -0.14f);
    p.hand_r = vec3(-0.05f, 0.04f, 0.42f);
    p.aim_r = vec3(0.02f, 0.22f, 1.0f);
    p.squash = -0.04f;
    clip_key(c, 0.48f, p);
    p.squash = 0;
    clip_key(c, 0.56f, p);
    clip_key(c, 0.80f, p);
    clip_key(c, 1.12f, stand);

    // low spinning cut with a single hand
    c = &samurai_clips[ACTION_SPIN];
    *c = (clip_t){
        .name = "whirlwind",
        .duration = 1.25f,
        .blend_in = 0.06f,
        .blend_out = 0.2f,
        .legs_free = 1.05f,
        .combo_time = 2.0f,
        .strikes = { { 0.34f, 1.0f }, { 0.58f, 1.0f } },
    };
    p = pose_attack();
    p.hips = vec3(0, -0.15f, 0);
    p.hips_rot = vec3(0.08f, -0.25f, 0);
    p.chest_rot = vec3(0.06f, -0.55f, 0);
    p.head_rot = vec3(-0.04f, 0.70f, 0);
    p.hand_r = vec3(-0.37f, 0.02f, -0.12f);
    p.aim_r = vec3(-0.55f, -0.10f, -0.82f);
    p.hand_l = vec3(0.10f, 0.12f, 0.32f);
    p.spin = -0.25f;
    clip_key(c, 0, p);
    clip_key(c, 0.12f, p);
    p.hips = vec3(0, -0.08f, 0);
    p.hips_rot = vec3(0.06f, 0, 0);
    p.chest_rot = vec3(0.06f, 0, 0.06f);
    p.head_rot = vec3(-0.02f, 0.20f, 0);
    p.foot_l = vec3(-0.06f, 0.01f, 0);
    p.foot_l_rot = vec3(0.15f, 0, 0);
    p.foot_r = vec3(-0.12f, 0.12f, -0.16f);
    p.foot_r_rot = vec3(0.7f, 0, 0);
    p.hand_r = vec3(-0.50f, 0.15f, 0.16f);
    p.aim_r = vec3(-0.97f, -0.02f, 0.22f);
    p.hand_l = vec3(0.50f, 0.16f, -0.04f);
    p.spin = 1.1f;
    clip_key(c, 0.25f, p);
    p.spin = 2.0f * 2.0f * VECMATH_PI - 0.7f;
    clip_key(c, 0.66f, p);
    // ends in a low stance with a stretched out blade
    p.hips = vec3(0.03f, -0.21f, 0.01f);
    p.hips_rot = vec3(0.12f, 0.10f, 0);
    p.chest_rot = vec3(0.12f, -0.05f, 0.04f);
    p.head_rot = vec3(-0.16f, -0.05f, 0);
    p.foot_l = vec3(0.08f, 0, 0.12f);
    p.foot_l_rot = vec3(0, 0.45f, 0);
    p.foot_r = vec3(-0.22f, 0, -0.12f);
    p.foot_r_rot = vec3(0, -0.45f, 0);
    p.hand_r = vec3(-0.47f, 0.10f, 0.16f);
    p.aim_r = vec3(-0.90f, -0.06f, 0.42f);
    p.hand_l = vec3(0.30f, 0.20f, 0.24f);
    p.spin = 2.0f * 2.0f * VECMATH_PI;
    clip_key(c, 0.78f, p);
    clip_key(c, 0.98f, p);
    p = stand;
    p.spin = 2.0f * 2.0f * VECMATH_PI;
    clip_key(c, 1.25f, p);

    // salute with the blade, a flick to the side, and a bow
    c = &samurai_clips[ACTION_CHEER];
    *c = (clip_t){
        .name = "bow",
        .duration = 2.35f,
        .blend_in = 0.12f,
        .blend_out = 0.2f,
        .legs_free = 2.1f,
        .combo_time = 3.0f,
    };
    clip_key(c, 0, stand);
    p = stand;
    p.hips = vec3(0, 0, 0);
    p.hips_rot = vec3(0, 0, 0);
    p.chest_rot = vec3(-0.03f, 0, 0);
    p.head_rot = vec3(0, 0, 0);
    p.foot_l = p.foot_r = vec3(0, 0, 0);
    p.foot_l_rot = vec3(0, 0.25f, 0);
    p.foot_r_rot = vec3(0, -0.25f, 0);
    p.hand_r = vec3(-0.16f, 0.12f, 0.38f);
    p.aim_r = vec3(0.10f, 1.0f, 0.10f);
    p.eye_open = 0.35f;
    p.eye_angry = 0;
    clip_key(c, 0.32f, p);
    clip_key(c, 0.62f, p);
    p.chest_rot = vec3(0, -0.12f, 0);
    p.hand_r = vec3(-0.44f, -0.06f, 0.12f);
    p.aim_r = vec3(-0.68f, -0.52f, 0.45f);
    p.hand_l = vec3(0.33f, -0.12f, 0.12f);
    p.eye_open = 0.80f;
    clip_key(c, 0.74f, p);
    clip_key(c, 0.98f, p);
    p.hips = vec3(0, -0.01f, -0.05f);
    p.hips_rot = vec3(0.34f, 0, 0);
    p.chest_rot = vec3(0.30f, 0, 0);
    p.head_rot = vec3(0.18f, 0, 0);
    p.hand_r = vec3(-0.32f, -0.14f, 0.10f);
    p.aim_r = vec3(-0.20f, -0.45f, 0.85f);
    p.eye_open = 0.06f;
    clip_key(c, 1.36f, p);
    clip_key(c, 1.80f, p);
    clip_key(c, 2.35f, stand);

    // jump anticipation and landing
    c = &samurai_clips[ACTION_CROUCH];
    *c = (clip_t){ .name = "jump", .duration = 0.07f, .blend_in = 0.05f, .legs_free = 1.0f, .combo_time = 3.0f };
    p = stand;
    p.hips = vec3(0, -0.17f, 0);
    p.hips_rot = vec3(0.28f, 0.10f, 0);
    p.chest_rot = vec3(0.20f, -0.10f, 0);
    p.head_rot = vec3(-0.34f, 0, 0);
    p.hand_l = vec3(0.30f, -0.06f, 0.06f);
    p.hand_r = vec3(-0.36f, -0.05f, -0.12f);
    p.aim_r = vec3(-0.35f, -0.10f, -0.90f);
    clip_key(c, 0, p);
    clip_key(c, 0.07f, p);
    c = &samurai_clips[ACTION_LAND];
    *c = (clip_t){
        .name = "land",
        .duration = 0.36f,
        .blend_in = 0.04f,
        .blend_out = 0.12f,
        .legs_free = 0.10f,
        .combo_time = 3.0f,
    };
    p.hips = vec3(0, -0.22f, 0);
    p.foot_r = vec3(-0.02f, 0, 0.20f);
    p.foot_l = vec3(0.04f, 0.05f, -0.20f);
    p.foot_l_rot = vec3(0.6f, 0.2f, 0);
    p.hand_l = vec3(0.24f, 0.02f, 0.28f);
    p.hand_r = vec3(-0.40f, 0.12f, -0.12f);
    p.aim_r = vec3(-0.55f, 0.40f, -0.75f);
    clip_key(c, 0, p);
    clip_key(c, 0.09f, p);
    clip_key(c, 0.36f, stand);

    // hit by a weapon: slides back, but keeps the guard
    c = &samurai_clips[ACTION_HIT];
    *c = (clip_t){
        .name = "ouch",
        .duration = 0.40f,
        .blend_in = 0.03f,
        .blend_out = 0.15f,
        .legs_free = 0.25f,
        .combo_time = 3.0f,
    };
    p = stand;
    p.eye_open = 0.25f;
    p.eye_angry = -0.2f;
    p.hips = vec3(0, -0.12f, -0.07f);
    p.hips_rot = vec3(-0.10f, 0.25f, 0);
    p.chest_rot = vec3(-0.12f, 0.12f, 0.05f);
    p.head_rot = vec3(0.22f, -0.20f, -0.08f);
    p.foot_l = vec3(0.04f, 0, -0.24f);
    p.foot_r = vec3(-0.02f, 0, 0.14f);
    p.hand_l = vec3(0.40f, 0.10f, 0.14f);
    p.hand_r = vec3(-0.30f, 0.08f, 0.32f);
    p.aim_r = vec3(-0.25f, 0.90f, 0.40f);
    clip_key(c, 0, p);
    clip_key(c, 0.10f, p);
    clip_key(c, 0.40f, stand);

    // sinks down on one knee, leaning on the weapon
    c = &samurai_clips[ACTION_FALL];
    *c = (clip_t){
        .name = "knocked down",
        .duration = 2.3f,
        .blend_in = 0.05f,
        .blend_out = 0.15f,
        .legs_free = 100.0f,
        .combo_time = 100.0f,
    };
    p.hips = vec3(0, -0.10f, -0.10f);
    p.hips_rot = vec3(-0.24f, 0.15f, 0);
    p.chest_rot = vec3(-0.24f, 0, 0);
    p.head_rot = vec3(0.34f, 0, -0.10f);
    p.hand_l = vec3(0.42f, 0.16f, 0.12f);
    p.hand_r = vec3(-0.36f, 0.14f, 0.24f);
    p.aim_r = vec3(-0.70f, 0.65f, 0.10f);
    clip_key(c, 0, p);
    clip_key(c, 0.14f, p);
    p.hips = vec3(0, -0.285f, 0);
    p.hips_rot = vec3(0.16f, 0.05f, 0);
    p.chest_rot = vec3(0.24f, 0, 0);
    p.head_rot = vec3(0.26f, 0, 0);
    p.foot_l = vec3(0.03f, 0, 0.17f);
    p.foot_l_rot = vec3(0, 0.15f, 0);
    p.foot_r = vec3(-0.02f, 0.02f, -0.25f);
    p.foot_r_rot = vec3(1.25f, -0.1f, 0);
    p.hand_l = vec3(0.32f, -0.10f, 0.20f);
    p.hand_r = vec3(-0.12f, 0.20f, 0.42f);
    p.aim_r = vec3(0.02f, -1.0f, 0.42f);
    p.eye_open = 0.06f;
    p.squash = -0.04f;
    clip_key(c, 0.42f, p);
    p.squash = 0;
    p.hips.y = -0.27f;
    clip_key(c, 0.60f, p);
    p.chest_rot.x = 0.30f;
    clip_key(c, 1.10f, p);
    p.chest_rot.x = 0.22f;
    p.head_rot = vec3(-0.18f, 0, 0);
    p.eye_open = 0.70f;
    p.eye_angry = 0.30f;
    clip_key(c, 1.55f, p);
    clip_key(c, 2.30f, stand);

    samurai_clips[ACTION_BLOCK] = (clip_t){
        .name = "block",
        .blend_in = 0.07f,
        .blend_out = 0.12f,
        .combo_time = 3.0f,
    };
    samurai_clips[ACTION_DANCE] = (clip_t){ .name = "kata", .blend_in = 0.30f, .blend_out = 0.25f, .combo_time = 3.0f };
    samurai_clips[ACTION_AIR] = (clip_t){ .name = "jump", .blend_in = 0.10f, .legs_free = 100.0f, .combo_time = 3.0f };
}
