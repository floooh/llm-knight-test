// LLM maintained
// Everything is slow, heavy and a bit too much: the weapon pulls the body along, the head follows late,
// and when it falls, it falls over like a plank.
#include "zombie/zombie_moves.h"
#include "zombie/zombie_parts.h"
#include "zombie/zombie.h"

clip_t zombie_clips[NUM_ACTIONS];

//=== helpers =================================================================
// Points the weapon into a direction in character space. The rotations of the body must be set before.
static void aim_weapon(pose_t* p, vec3_t dir) {
    const mat44_t hips = vm_transpose(euler44(p->hips_rot)), chest = vm_transpose(euler44(p->chest_rot));
    p->aim_r = vec3_transform_normal(vec3_transform_normal(dir, hips), chest);
}

static vec3_t tip_point(vec3_t rest, vec3_t offset, float pivot, float pitch) {
    const vec3_t p = vm_add(rest, offset);
    const float s = sinf(pitch), c = cosf(pitch), z = p.z - pivot;
    return vm_sub(vec3(p.x, p.y * c - z * s, pivot + p.y * s + z * c), rest);
}

// tips the stiff body over its heels (pitch < 0), or over its toes
static pose_t tip_over(pose_t p, float pitch) {
    const joints_t* joints = &zombie_rest.joints;
    const float pivot = pitch < 0 ? -0.06f : 0.14f;
    p.hips = tip_point(joints->hips, p.hips, pivot, pitch);
    p.foot_l = tip_point(joints->ankle, p.foot_l, pivot, pitch);
    p.foot_r = tip_point(joints->ankle, p.foot_r, pivot, pitch);
    p.hips_rot.x += pitch;
    p.foot_l_rot.x += pitch;
    p.foot_r_rot.x += pitch;
    return p;
}

// 0..1..0, a short jerk in every period
static float twitch(float t, float period, float duration) {
    const float u = fmodf(t, period) / duration;
    return u < 1.0f ? sinf(u * VECMATH_PI) : 0.0f;
}

//=== procedural poses ========================================================
// hunched, with dangling arms and the head on one side
static pose_t pose_stand(void) {
    pose_t p = {
        .hips = { 0.015f, -0.045f, -0.02f },
        .hips_rot = { 0.10f, 0.05f, 0.05f },
        .foot_l = { 0.01f, 0, 0.04f },
        .foot_r = { -0.03f, 0, -0.04f },
        .foot_l_rot = { 0, 0.20f, 0 },
        .foot_r_rot = { 0, -0.70f, 0 },
        .chest_rot = { 0.22f, -0.04f, -0.09f },
        .head_rot = { -0.20f, 0, 0.20f },
        .hand_l = { 0.30f, -0.12f, 0.24f },
        .hand_r = { -0.36f, -0.14f, 0.12f },
        .aim_l = { 0, 0, 1 },
        .eye_open = 0.95f,
    };
    aim_weapon(&p, vec3(-0.55f, -0.30f, 0.78f));
    return p;
}

pose_t zombie_idle_pose(float t) {
    pose_t p = pose_stand();
    // always about to fall over
    const float s = sinf(t * 1.1f), s2 = sinf(t * 1.1f - 0.8f), c = cosf(t * 0.83f);
    p.hips = vm_add(p.hips, vec3(0.022f * s, -0.006f * fabsf(s), 0.012f * c));
    p.hips_rot.z -= 0.05f * s;
    p.chest_rot = vm_add(p.chest_rot, vec3(0.04f * c, 0.05f * s2, 0.07f * s2));
    p.head_rot = vm_add(p.head_rot, vec3(0.06f * s2, 0.12f * sinf(t * 0.6f), -0.14f * sinf(t * 1.1f - 1.5f)));
    p.hand_l = vm_add(p.hand_l, vec3(0.02f * s2, 0.015f * c, 0.03f * s2));
    p.hand_r = vm_add(p.hand_r, vec3(0.015f * s2, 0.010f * c, 0.02f * s2));
    // the head snaps to the side, and an arm jerks
    const float head = twitch(t, 4.3f, 0.34f), arm = twitch(t + 1.7f, 3.1f, 0.26f);
    p.head_rot = vm_add(p.head_rot, vec3(-0.10f * head, 0.28f * head, -0.42f * head));
    p.hand_l = vm_add(p.hand_l, vec3(0.05f * arm, 0.14f * arm, 0.05f * arm));
    p.eye_open -= 0.55f * head;
    return p;
}

// One arm is stretched out, the other one drags the weapon over the ground. When running, both arms
// are stretched out.
pose_t zombie_gait_pose(const gait_t* gait) {
    const float run = gait->run, w = 2.0f * VECMATH_PI * gait->phase, s = sinf(w), c = cosf(w);
    pose_t p = pose_stand();
    gait_pose(&p, &zombie_type.gait, gait);
    // the bad leg is turned outwards and doesn't leave the ground, the body drops when it stands on it
    const float bad = vm_lerp(1.0f, 0.5f, run), weight = bad * fmaxf(-s, 0.0f);
    const float pitch = fmaxf(p.foot_r_rot.x, 0.0f) * vm_lerp(1.0f, 0.4f, bad);
    p.foot_r.x -= 0.03f * bad;
    p.foot_r.y = vm_lerp(p.foot_r.y, 0.15f * sinf(pitch), bad);
    p.foot_r_rot = vec3(vm_lerp(p.foot_r_rot.x, pitch, bad), -0.75f * bad, 0);
    p.hips.y -= 0.035f * weight;
    p.hips_rot.z += 0.10f * weight;
    p.head_rot.z += 0.12f * bad;
    p.hand_l = vec3(0.17f, vm_lerp(0.24f, 0.27f, run) + 0.03f * s, 0.44f + 0.02f * c);
    p.hand_r = vec3(
        vm_lerp(-0.39f, -0.20f, run), vm_lerp(-0.10f, 0.25f, run) - 0.03f * s, vm_lerp(-0.12f, 0.43f, run) + 0.02f * c
    );
    // points to the side when standing and walking, a blend between front and back would go through the ground
    const vec3_t drag = vec3(-0.65f, -0.22f - 0.03f * s, -0.72f), carry = vec3(-0.35f + 0.10f * s, 0.75f, 0.45f);
    aim_weapon(&p, vm_lerp(drag, carry, run));
    return p;
}

// flails with both arms, this doesn't help
static pose_t pose_air(float t, float vy) {
    pose_t p = pose_stand();
    const float up = vm_smoothstep(-3.0f, 3.0f, vy), w = t * 17.0f;
    p.hips = vec3(0, 0.02f, 0);
    p.hips_rot = vec3(vm_lerp(0.20f, -0.10f, up), 0, 0.08f * sinf(w * 0.5f));
    p.foot_l = vec3(0.04f, 0.08f + 0.05f * sinf(w), 0.12f * cosf(w));
    p.foot_r = vec3(-0.06f, 0.08f - 0.05f * sinf(w), -0.12f * cosf(w));
    p.foot_l_rot = vec3(0.4f, 0.2f, 0);
    p.foot_r_rot = vec3(0.4f, -0.6f, 0);
    p.chest_rot = vec3(vm_lerp(0.20f, -0.10f, up), 0, 0);
    p.head_rot = vec3(vm_lerp(0.05f, -0.25f, up), 0, 0.20f * sinf(w * 0.5f + 1.0f));
    p.hand_l = vec3(0.52f, 0.34f + 0.12f * sinf(w), 0.18f + 0.10f * cosf(w));
    p.hand_r = vec3(-0.52f, 0.34f - 0.12f * sinf(w), 0.18f - 0.10f * cosf(w));
    aim_weapon(&p, vec3(-0.60f, 0.75f, 0.25f));
    p.squash = 0.010f * fabsf(vy);
    return p;
}

// hides behind its arms
static pose_t pose_block(float t) {
    pose_t p = pose_stand();
    const float shake = 0.006f * sinf(t * 31.0f);
    p.hips = vec3(shake, -0.12f, -0.05f);
    p.hips_rot = vec3(0.04f, 0, 0);
    p.foot_l = vec3(0.04f, 0, 0.09f);
    p.foot_r = vec3(-0.05f, 0, -0.12f);
    p.chest_rot = vec3(0.06f, 0, 0);
    p.head_rot = vec3(0.12f, 0.08f, 0.10f);
    p.hand_l = vec3(0.13f, 0.42f + shake, 0.45f);
    p.hand_r = vec3(-0.17f, 0.36f - shake, 0.45f);
    aim_weapon(&p, vec3(0.52f, 0.85f, 0.10f));
    p.eye_open = 0.45f;
    p.eye_angry = -0.25f;
    return p;
}

// The graveyard dance: first the claws swing from side to side, then a shuffle with stretched out arms
static pose_t pose_dance(float t) {
    const float beat = t * 2.1f, bar = fmodf(beat, 16.0f);
    const float w = VECMATH_PI * beat, s = sinf(w), bounce = fabsf(cosf(w));
    // snaps from one side to the other, and stays there for a moment
    const float side = vm_clamp(1.8f * s, -1.0f, 1.0f);
    const float shuffle = vm_smoothstep(7.5f, 8.0f, bar) * (1.0f - vm_smoothstep(15.5f, 16.0f, bar));

    pose_t claws = pose_stand();
    claws.hips = vec3(0.060f * side, -0.05f - 0.05f * bounce, 0);
    claws.hips_rot = vec3(0.05f, 0.25f * side, -0.08f * side);
    claws.chest_rot = vec3(0.06f, 0.30f * side, -0.12f * side);
    claws.head_rot = vec3(-0.04f, 0.25f * side, 0.30f * side);
    claws.foot_l = vec3(0.07f, 0.06f * fmaxf(-side, 0.0f) * (1.0f - bounce), 0);
    claws.foot_r = vec3(-0.07f, 0.06f * fmaxf(side, 0.0f) * (1.0f - bounce), 0);
    claws.foot_r_rot = vec3(0, -0.35f, 0);
    claws.hand_l = vec3(0.36f + 0.10f * side, 0.36f + 0.10f * side, 0.34f);
    claws.hand_r = vec3(-0.36f + 0.10f * side, 0.36f - 0.10f * side, 0.34f);
    aim_weapon(&claws, vec3(-0.45f + 0.35f * side, 0.85f, 0.25f));

    pose_t walk = pose_stand();
    const float step = sinf(w), nod = powf(bounce, 4.0f);
    walk.hips = vec3(-0.045f * step, -0.05f - 0.03f * bounce, 0);
    walk.hips_rot = vec3(0.02f, 0, 0.14f * step);
    walk.chest_rot = vec3(0.04f, 0, -0.20f * step);
    walk.head_rot = vec3(0.16f * nod - 0.08f, 0.55f * side, 0.12f * side);
    walk.foot_l = vec3(0.03f, 0.08f * fmaxf(step, 0.0f), 0.04f * step);
    walk.foot_r = vec3(-0.03f, 0.08f * fmaxf(-step, 0.0f), -0.04f * step);
    walk.foot_r_rot = vec3(0, -0.20f, 0);
    walk.hand_l = vec3(0.20f, 0.26f + 0.07f * step, 0.44f);
    walk.hand_r = vec3(-0.20f, 0.26f - 0.07f * step, 0.44f);
    aim_weapon(&walk, vec3(-0.30f, 0.90f, 0.30f));
    walk.eye_open = claws.eye_open = 0.75f;
    // turns around once in every shuffle
    walk.spin = claws.spin = 2.0f * VECMATH_PI * vm_smoothstep(10.0f, 14.0f, bar);
    return pose_mix(&claws, &walk, shuffle);
}

pose_t zombie_action_pose(const character_t* c) {
    switch (c->action) {
        case ACTION_BLOCK: return pose_block(c->time);
        case ACTION_DANCE: return pose_dance(c->action_time);
        case ACTION_AIR: return pose_air(c->time, c->vel.y);
        default: return clip_sample(&zombie_clips[c->action], c->action_time);
    }
}

//=== attacks =================================================================
static pose_t pose_attack(void) {
    pose_t p = pose_stand();
    p.eye_open = 1.15f;
    p.eye_angry = 0.22f;
    return p;
}

// a big swing which nearly throws it over
static void init_slash(void) {
    clip_t* c = &zombie_clips[ACTION_SLASH];
    *c = (clip_t){
        .name = "swing",
        .duration = 1.10f,
        .blend_in = 0.08f,
        .blend_out = 0.2f,
        .legs_free = 0.85f,
        .combo_time = 0.58f,
        .strikes = { { 0.42f, 1.3f } },
        .dash = { 0.30f, 0.52f, 1.5f },
    };
    clip_key(c, 0, pose_stand());
    pose_t p = pose_attack();
    p.hips = vec3(-0.03f, -0.05f, -0.05f);
    p.hips_rot = vec3(-0.06f, -0.35f, 0.04f);
    p.chest_rot = vec3(-0.10f, -0.65f, 0.10f);
    p.head_rot = vec3(0.04f, 0.65f, 0.26f);
    p.hand_l = vec3(0.24f, 0.18f, 0.42f);
    p.hand_r = vec3(-0.50f, 0.32f, -0.02f);
    aim_weapon(&p, vec3(-0.45f, 0.55f, -0.75f));
    clip_key(c, 0.24f, p);
    aim_weapon(&p, vec3(-0.35f, 0.40f, -0.90f));
    clip_key(c, 0.33f, p);
    p.hips = vec3(0, -0.07f, 0.05f);
    p.hips_rot = vec3(0.14f, 0.10f, 0);
    p.chest_rot = vec3(0.16f, 0.10f, 0);
    p.head_rot = vec3(-0.10f, -0.05f, 0.05f);
    p.foot_l = vec3(0.03f, 0.03f, 0.20f);
    p.foot_r = vec3(-0.03f, 0, -0.10f);
    p.hand_l = vec3(0.44f, 0.10f, 0.05f);
    p.hand_r = vec3(-0.22f, 0.18f, 0.44f);
    aim_weapon(&p, vec3(-0.15f, 0.05f, 1.0f));
    clip_key(c, 0.42f, p);
    // the weapon wants to go further
    p.hips = vec3(0.05f, -0.10f, 0.09f);
    p.hips_rot = vec3(0.20f, 0.50f, -0.10f);
    p.chest_rot = vec3(0.20f, 0.65f, -0.12f);
    p.head_rot = vec3(-0.12f, -0.45f, -0.30f);
    p.foot_l = vec3(0.04f, 0, 0.24f);
    p.foot_r = vec3(-0.02f, 0.10f, -0.20f);
    p.foot_r_rot = vec3(0.80f, -0.20f, 0);
    p.hand_l = vec3(0.45f, 0.14f, -0.16f);
    p.hand_r = vec3(-0.02f, 0.08f, 0.44f);
    aim_weapon(&p, vec3(0.95f, -0.10f, 0.10f));
    clip_key(c, 0.54f, p);
    p.hips.x = 0.08f;
    p.hips_rot.y = 0.62f;
    p.chest_rot.y = 0.72f;
    p.foot_r = vec3(0.08f, 0.10f, 0.02f);
    aim_weapon(&p, vec3(0.85f, -0.18f, -0.40f));
    clip_key(c, 0.68f, p);
    clip_key(c, 1.10f, pose_stand());
}

// scratches with the claw
static void init_backhand(void) {
    clip_t* c = &zombie_clips[ACTION_BACKHAND];
    *c = (clip_t){
        .name = "claw",
        .duration = 0.95f,
        .blend_in = 0.10f,
        .blend_out = 0.2f,
        .legs_free = 0.70f,
        .combo_time = 0.52f,
        .strikes = { { 0.32f, 1.0f } },
        .dash = { 0.20f, 0.42f, 1.7f },
    };
    pose_t p = pose_attack();
    p.hips = vec3(0.03f, -0.06f, -0.02f);
    p.hips_rot = vec3(0, 0.40f, -0.04f);
    p.chest_rot = vec3(-0.06f, 0.55f, -0.10f);
    p.head_rot = vec3(0, -0.60f, -0.20f);
    p.hand_l = vec3(0.52f, 0.50f, 0.06f);
    p.hand_r = vec3(-0.38f, -0.06f, 0.12f);
    aim_weapon(&p, vec3(-0.75f, -0.15f, 0.45f));
    clip_key(c, 0, p);
    clip_key(c, 0.22f, p);
    p.hips = vec3(0, -0.08f, 0.06f);
    p.hips_rot = vec3(0.16f, 0, 0);
    p.chest_rot = vec3(0.18f, 0, 0);
    p.head_rot = vec3(-0.12f, 0, 0.10f);
    p.foot_r = vec3(-0.03f, 0.03f, 0.18f);
    p.foot_l = vec3(0.02f, 0, -0.10f);
    p.hand_l = vec3(0.26f, 0.30f, 0.48f);
    p.hand_r = vec3(-0.44f, 0.02f, -0.06f);
    aim_weapon(&p, vec3(-0.75f, -0.05f, -0.45f));
    clip_key(c, 0.32f, p);
    p.hips = vec3(-0.04f, -0.10f, 0.08f);
    p.hips_rot = vec3(0.20f, -0.40f, 0.08f);
    p.chest_rot = vec3(0.24f, -0.50f, 0.10f);
    p.head_rot = vec3(-0.16f, 0.50f, 0.34f);
    p.foot_r = vec3(-0.03f, 0, 0.22f);
    p.foot_l = vec3(0.02f, 0.08f, -0.18f);
    p.foot_l_rot = vec3(0.60f, 0.10f, 0);
    p.hand_l = vec3(-0.02f, 0.02f, 0.44f);
    p.hand_r = vec3(-0.42f, 0.06f, -0.14f);
    aim_weapon(&p, vec3(-0.45f, 0.05f, -0.85f));
    clip_key(c, 0.42f, p);
    p.chest_rot.y -= 0.06f;
    clip_key(c, 0.56f, p);
    clip_key(c, 0.95f, pose_stand());
}

// simply falls onto the opponent, and gets up again without bending its body
static void init_smash(void) {
    clip_t* c = &zombie_clips[ACTION_SMASH];
    *c = (clip_t){
        .name = "belly flop",
        .duration = 2.05f,
        .blend_in = 0.10f,
        .blend_out = 0.25f,
        .legs_free = 1.95f,
        .combo_time = 3.0f,
        .strikes = { { 0.80f, 3.0f } },
        .impact = 0.6f,
        .dash = { 0.42f, 0.78f, 0.9f },
    };
    // leans back on its heels first
    pose_t p = pose_attack();
    p.hips = vec3(0, 0, 0);
    p.hips_rot = vec3(0, 0, 0);
    p.chest_rot = vec3(-0.06f, 0, 0);
    p.head_rot = vec3(-0.10f, 0, 0.06f);
    p.foot_l = vec3(0.02f, 0, 0);
    p.foot_r = vec3(-0.02f, 0, 0);
    p.foot_l_rot = vec3(0, 0.10f, 0);
    p.foot_r_rot = vec3(0, -0.10f, 0);
    p.hand_l = vec3(0.50f, 0.60f, 0.10f);
    p.hand_r = vec3(-0.50f, 0.60f, 0.10f);
    p.aim_r = vec3(-0.15f, 1.0f, 0.05f);
    clip_key(c, 0, pose_stand());
    clip_key(c, 0.26f, tip_over(p, -0.24f));
    clip_key(c, 0.38f, tip_over(p, -0.27f));
    clip_key(c, 0.60f, tip_over(p, 0.30f));
    clip_key(c, 0.72f, tip_over(p, 0.85f));
    p.aim_r = vec3(-0.10f, 1.0f, 0.22f);
    p.eye_open = 0.10f;
    pose_t flat = tip_over(p, 1.26f);
    flat.squash = -0.05f;
    clip_key(c, 0.80f, flat);
    flat.squash = 0;
    clip_key(c, 1.25f, flat);
    p.eye_open = 0.95f;
    clip_key(c, 1.62f, tip_over(p, 0.55f));
    clip_key(c, 2.05f, pose_stand());
}

// spins until it's dizzy
static void init_spin(void) {
    const float turns = 2.0f * 2.0f * VECMATH_PI;
    clip_t* c = &zombie_clips[ACTION_SPIN];
    *c = (clip_t){
        .name = "dizzy spin",
        .duration = 2.10f,
        .blend_in = 0.10f,
        .blend_out = 0.2f,
        .legs_free = 1.85f,
        .combo_time = 3.0f,
        .strikes = { { 0.50f, 1.0f }, { 0.85f, 1.0f } },
    };
    pose_t p = pose_attack();
    p.hips = vec3(-0.02f, -0.10f, 0);
    p.hips_rot = vec3(0.04f, -0.35f, 0);
    p.chest_rot = vec3(0.10f, -0.55f, 0.08f);
    p.head_rot = vec3(0, 0.60f, 0.24f);
    p.hand_l = vec3(0.30f, 0.12f, 0.38f);
    p.hand_r = vec3(-0.46f, 0.12f, -0.12f);
    aim_weapon(&p, vec3(-0.40f, 0.05f, -0.90f));
    p.spin = -0.4f;
    clip_key(c, 0, pose_stand());
    clip_key(c, 0.24f, p);
    p.hips = vec3(0.03f, -0.05f, 0);
    p.hips_rot = vec3(0.02f, 0, 0.14f);
    p.chest_rot = vec3(-0.06f, 0, 0.12f);
    p.head_rot = vec3(-0.12f, -0.30f, -0.34f);
    p.foot_l = vec3(-0.04f, 0.02f, 0);
    p.foot_r = vec3(-0.12f, 0.12f, -0.06f);
    p.foot_r_rot = vec3(0.4f, -0.3f, 0.2f);
    p.hand_l = vec3(0.62f, 0.32f, 0.12f);
    p.hand_r = vec3(-0.62f, 0.24f, 0.12f);
    aim_weapon(&p, vec3(-0.98f, 0.05f, 0.10f));
    p.spin = 1.4f;
    clip_key(c, 0.42f, p);
    p.hips_rot.z = -0.10f;
    p.chest_rot.z = -0.06f;
    p.spin = turns - 0.6f;
    clip_key(c, 1.02f, p);
    // staggers to one side and back
    p = pose_stand();
    p.eye_open = 0.35f;
    p.eye_angry = -0.30f;
    p.spin = turns;
    p.hips = vec3(0.10f, -0.09f, 0.02f);
    p.hips_rot = vec3(0.05f, 0.10f, -0.22f);
    p.chest_rot = vec3(0.10f, 0, -0.14f);
    p.head_rot = vec3(-0.05f, 0.10f, -0.40f);
    p.foot_l = vec3(0.16f, 0, 0.03f);
    p.foot_r = vec3(0.00f, 0.07f, -0.02f);
    p.hand_l = vec3(0.52f, 0.06f, 0.14f);
    p.hand_r = vec3(-0.50f, 0.16f, 0.08f);
    aim_weapon(&p, vec3(-0.90f, 0.10f, 0.30f));
    clip_key(c, 1.24f, p);
    p.hips = vec3(-0.08f, -0.09f, -0.02f);
    p.hips_rot = vec3(0.05f, -0.10f, 0.20f);
    p.chest_rot = vec3(0.12f, 0, 0.14f);
    p.head_rot = vec3(0.10f, -0.10f, 0.42f);
    p.foot_l = vec3(0.06f, 0.05f, 0);
    p.foot_r = vec3(-0.14f, 0, 0.02f);
    aim_weapon(&p, vec3(-0.80f, -0.10f, 0.55f));
    clip_key(c, 1.60f, p);
    p = pose_stand();
    p.spin = turns;
    clip_key(c, 2.10f, p);
}

//=== everything else =========================================================
// "Braaains!"
static void init_cheer(void) {
    clip_t* c = &zombie_clips[ACTION_CHEER];
    *c = (clip_t){
        .name = "braaains",
        .duration = 2.10f,
        .blend_in = 0.12f,
        .blend_out = 0.2f,
        .legs_free = 1.8f,
        .combo_time = 3.0f,
    };
    clip_key(c, 0, pose_stand());
    pose_t p = pose_stand();
    p.hips = vec3(0, -0.13f, 0);
    p.hips_rot = vec3(0.16f, 0, 0);
    p.chest_rot = vec3(0.30f, 0, 0);
    p.head_rot = vec3(0.12f, 0, 0);
    p.hand_l = vec3(0.30f, -0.06f, 0.26f);
    p.hand_r = vec3(-0.32f, -0.06f, 0.24f);
    aim_weapon(&p, vec3(-0.40f, 0.10f, 0.90f));
    p.eye_open = 0.20f;
    p.squash = -0.04f;
    clip_key(c, 0.30f, p);
    p.foot_l = vec3(0.05f, 0, 0.03f);
    p.foot_r = vec3(-0.06f, 0, -0.03f);
    p.squash = 0.04f;
    p.eye_open = 1.25f;
    // shakes the arms and the head
    for (int i = 0; i < 5; i++) {
        const float s = (i & 1) ? -1.0f : 1.0f;
        p.hips = vec3(0.012f * s, 0.01f, 0);
        p.hips_rot = vec3(-0.12f, 0.05f * s, 0);
        p.chest_rot = vec3(-0.20f, 0.08f * s, 0.05f * s);
        p.head_rot = vec3(-0.24f, -0.10f * s, 0.16f * s);
        p.hand_l = vec3(0.50f, 0.52f + 0.04f * s, 0.26f);
        p.hand_r = vec3(-0.50f, 0.52f - 0.04f * s, 0.26f);
        aim_weapon(&p, vec3(-0.45f + 0.12f * s, 0.90f, 0.20f));
        clip_key(c, 0.52f + 0.22f * (float)i, p);
        p.squash = 0.02f;
    }
    clip_key(c, 2.10f, pose_stand());
}

static void init_jump(void) {
    clip_t* c = &zombie_clips[ACTION_CROUCH];
    *c = (clip_t){ .name = "jump", .duration = 0.12f, .blend_in = 0.07f, .legs_free = 1.0f, .combo_time = 3.0f };
    pose_t p = pose_stand();
    p.hips = vec3(0, -0.19f, 0);
    p.hips_rot = vec3(0.24f, 0, 0);
    p.chest_rot = vec3(0.22f, 0, 0);
    p.head_rot = vec3(-0.36f, 0, 0.10f);
    p.hand_l = vec3(0.38f, 0.00f, -0.12f);
    p.hand_r = vec3(-0.38f, 0.00f, -0.12f);
    aim_weapon(&p, vec3(-0.60f, -0.05f, -0.80f));
    p.squash = -0.06f;
    clip_key(c, 0, p);
    clip_key(c, 0.12f, p);

    c = &zombie_clips[ACTION_LAND];
    *c = (clip_t){
        .name = "land",
        .duration = 0.55f,
        .blend_in = 0.05f,
        .blend_out = 0.15f,
        .legs_free = 0.25f,
        .combo_time = 3.0f,
    };
    p.hips = vec3(0.03f, -0.22f, 0.03f);
    p.hips_rot = vec3(0.30f, 0, -0.06f);
    p.chest_rot = vec3(0.30f, 0, -0.06f);
    p.head_rot = vec3(0.05f, 0, -0.24f);
    p.foot_l = vec3(0.05f, 0, 0.12f);
    p.foot_r = vec3(-0.08f, 0, -0.10f);
    p.hand_l = vec3(0.50f, 0.20f, 0.16f);
    p.hand_r = vec3(-0.50f, 0.20f, 0.10f);
    aim_weapon(&p, vec3(-0.80f, 0.30f, 0.35f));
    p.squash = -0.12f;
    clip_key(c, 0, p);
    clip_key(c, 0.12f, p);
    clip_key(c, 0.55f, pose_stand());
}

static void init_hit(void) {
    clip_t* c = &zombie_clips[ACTION_HIT];
    *c = (clip_t){
        .name = "ugh",
        .duration = 0.62f,
        .blend_in = 0.04f,
        .blend_out = 0.18f,
        .legs_free = 0.40f,
        .combo_time = 3.0f,
    };
    // the head is thrown around
    pose_t p = pose_stand();
    p.eye_open = 0.30f;
    p.eye_angry = -0.30f;
    p.hips = vec3(-0.03f, -0.07f, -0.08f);
    p.hips_rot = vec3(-0.16f, -0.20f, 0.06f);
    p.chest_rot = vec3(-0.20f, -0.25f, 0.12f);
    p.head_rot = vec3(-0.20f, -0.35f, 0.50f);
    p.foot_l = vec3(0.03f, 0.05f, 0.10f);
    p.foot_r = vec3(-0.05f, 0, -0.18f);
    p.hand_l = vec3(0.50f, 0.24f, 0.18f);
    p.hand_r = vec3(-0.50f, 0.14f, 0.16f);
    aim_weapon(&p, vec3(-0.85f, 0.30f, 0.35f));
    clip_key(c, 0, p);
    clip_key(c, 0.10f, p);
    p.head_rot = vec3(0.16f, 0.20f, -0.36f);
    clip_key(c, 0.30f, p);
    clip_key(c, 0.62f, pose_stand());
}

// falls onto its back like a plank, and rises again the same way
static void init_fall(void) {
    clip_t* c = &zombie_clips[ACTION_FALL];
    *c = (clip_t){
        .name = "knocked down",
        .duration = 2.9f,
        .blend_in = 0.06f,
        .blend_out = 0.2f,
        .legs_free = 100.0f,
        .combo_time = 100.0f,
    };
    pose_t p = pose_stand();
    p.hips = vec3(0, 0, 0);
    p.hips_rot = vec3(0, 0, 0);
    p.chest_rot = vec3(0, 0, 0);
    p.head_rot = vec3(0, 0, 0.10f);
    p.foot_l = vec3(0, 0, 0);
    p.foot_r = vec3(0, 0, 0);
    p.foot_l_rot = vec3(0, 0.15f, 0);
    p.foot_r_rot = vec3(0, -0.25f, 0);
    p.hand_l = vec3(0.22f, 0.27f, 0.47f);
    p.hand_r = vec3(-0.22f, 0.27f, 0.47f);
    p.aim_r = vec3(-0.25f, 0.55f, 0.80f);
    p.eye_open = 1.2f;
    p.eye_angry = -0.25f;
    clip_key(c, 0, tip_over(p, -0.10f));
    clip_key(c, 0.22f, tip_over(p, -0.24f));
    clip_key(c, 0.42f, tip_over(p, -0.72f));
    p.eye_open = 0.06f;
    pose_t flat = tip_over(p, -1.17f);
    flat.squash = -0.05f;
    clip_key(c, 0.56f, flat);
    flat.squash = 0;
    clip_key(c, 0.70f, flat);
    clip_key(c, 1.60f, flat);
    p.eye_open = 1.1f;
    p.eye_angry = 0.15f;
    clip_key(c, 2.10f, tip_over(p, -0.60f));
    clip_key(c, 2.45f, tip_over(p, -0.02f));
    clip_key(c, 2.90f, pose_stand());
}

void zombie_moves_init(void) {
    init_slash();
    init_backhand();
    init_smash();
    init_spin();
    init_cheer();
    init_jump();
    init_hit();
    init_fall();
    zombie_clips[ACTION_BLOCK] = (clip_t){
        .name = "block",
        .blend_in = 0.10f,
        .blend_out = 0.15f,
        .combo_time = 3.0f,
    };
    zombie_clips[ACTION_DANCE] = (clip_t){
        .name = "graveyard dance",
        .blend_in = 0.30f,
        .blend_out = 0.25f,
        .combo_time = 3.0f,
    };
    zombie_clips[ACTION_AIR] = (clip_t){ .name = "jump", .blend_in = 0.12f, .legs_free = 100.0f, .combo_time = 3.0f };
}
