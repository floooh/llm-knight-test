// DISCLAIMER: this file is LLM generated
#include <string.h>
#include <stddef.h>
#include "knight.h"

#define WALK_SPEED (1.0f)
#define RUN_SPEED (2.9f)
#define GRAVITY (11.0f)
#define JUMP_SPEED (4.1f)
#define NUM_POSE_FLOATS ((int)(sizeof(pose_t) / sizeof(float)))
#define NUM_LOWER_FLOATS ((int)(offsetof(pose_t, chest_rot) / sizeof(float)))

static const vec3_t v_zero = { 0, 0, 0 };

static float rnd(knight_t* k) {
    k->rng ^= k->rng << 13; k->rng ^= k->rng >> 17; k->rng ^= k->rng << 5;
    return (float)(k->rng & 0xFFFF) / 65535.0f;
}
static float wrap_angle(float a) { return remainderf(a, 2.0f * PI); }

//=== poses and clips =========================================================
static void pose_mix_range(pose_t* dst, const pose_t* a, const pose_t* b, float t, int from, int to) {
    const float* fa = (const float*)a;
    const float* fb = (const float*)b;
    float* fd = (float*)dst;
    for (int i = from; i < to; i++) { fd[i] = mixf(fa[i], fb[i], t); }
}

static pose_t pose_stand(void) {
    return (pose_t){
        .hips = { 0, -0.025f, 0 }, .hips_rot = { 0, -0.12f, 0 },
        .foot_l = { 0.025f, 0, 0.06f }, .foot_r = { -0.035f, 0, -0.05f },
        .foot_l_rot = { 0, 0.20f, 0 }, .foot_r_rot = { 0, -0.45f, 0 },
        .chest_rot = { 0, 0.06f, 0 }, .head_rot = { 0, 0.06f, 0 },
        .hand_l = { 0.34f, 0.03f, 0.17f }, .hand_r = { -0.38f, -0.02f, 0.13f },
        .shield = { 0.50f, 0.05f, 0.85f }, .blade = { -0.42f, 0.72f, 0.55f },
        .eye_open = 1.0f,
    };
}

static pose_t pose_idle(float t) {
    pose_t p = pose_stand();
    const float b = sinf(t * 2.4f), b2 = sinf(t * 2.4f - 0.7f);
    p.hips.y += 0.008f * b;
    p.hips.x += 0.012f * sinf(t * 0.9f);
    p.chest_rot.x += 0.025f * b;
    p.chest_rot.z += 0.02f * sinf(t * 0.9f);
    p.hand_l.y += 0.016f * b2; p.hand_r.y += 0.016f * b2;
    p.blade.x += 0.05f * b2;
    p.squash = 0.010f * b;
    // glance around every now and then
    const float look = smoothf(0.55f, 0.8f, sinf(t * 0.55f)) - smoothf(0.55f, 0.8f, sinf(t * 0.55f + 2.4f));
    p.head_rot.y += 0.55f * look;
    p.head_rot.z += 0.06f * look;
    p.look_x = 0.03f * look;
    return p;
}

// foot trajectory over one cycle: stance phase moves backward at constant speed, then swing
static void gait_foot(float phase, float stance, float travel, float lift, vec3_t* pos, vec3_t* rot) {
    phase -= floorf(phase);
    float pitch, y = 0, z;
    if (phase < stance) {
        const float u = phase / stance;
        z = travel * (0.5f - u);
        pitch = mixf(-0.38f, 0.0f, smoothf(0, 0.22f, u)) + 0.75f * smoothf(0.62f, 1.0f, u);
    } else {
        const float u = (phase - stance) / (1.0f - stance);
        z = travel * (-0.5f + smoothf(0, 1, u));
        y = lift * sinf(PI * powf(u, 0.8f));
        pitch = mixf(0.75f, -0.38f, smoothf(0.1f, 0.95f, u));
    }
    // keep toe or heel on the ground when the foot is pitched
    y += pitch > 0 ? 0.15f * sinf(pitch) : -0.08f * sinf(pitch);
    *pos = v3(pos->x, y, z);
    rot->x = pitch;
}

static void gait_params(float run, float* stance, float* travel) {
    *stance = mixf(0.60f, 0.38f, run);
    *travel = mixf(0.36f, 0.52f, run);
}

static pose_t pose_gait(float phase, float run) {
    float stance, travel;
    gait_params(run, &stance, &travel);
    pose_t p = pose_stand();
    const float w = 2.0f * PI, c = cosf(w * phase), s = sinf(w * phase);
    p.foot_l = v3(-0.02f, 0, 0); p.foot_r = v3(0.02f, 0, 0);
    p.foot_l_rot = v3(0, 0.12f, 0); p.foot_r_rot = v3(0, -0.12f, 0);
    const float lift = mixf(0.09f, 0.17f, run);
    gait_foot(phase, stance, travel, lift, &p.foot_l, &p.foot_l_rot);
    gait_foot(phase + 0.5f, stance, travel, lift, &p.foot_r, &p.foot_r_rot);

    // body is lowest at foot contact when walking, and lowest in mid-stance when running
    const float walk_bob = -0.018f * cosf(2.0f * w * phase);
    const float run_bob = -0.050f * cosf(2.0f * w * (phase - stance * 0.5f));
    p.hips = v3(mixf(0.028f, 0.012f, run) * s, mixf(-0.035f + walk_bob, -0.015f + run_bob, run), 0);
    p.squash = mixf(0.4f * walk_bob, 0.8f * run_bob, run);
    p.hips_rot = v3(mixf(0.03f, 0.20f, run), mixf(-0.16f, -0.24f, run) * c, mixf(-0.05f, -0.04f, run) * s);
    p.chest_rot = v3(mixf(0.03f, 0.10f, run), mixf(0.34f, 0.55f, run) * c, mixf(0.07f, 0.05f, run) * s);
    p.head_rot = v3(mixf(-0.03f, -0.20f, run) + 0.03f * sinf(2.0f * w * phase), mixf(-0.16f, -0.28f, run) * c, mixf(-0.05f, -0.03f, run) * s);
    const float swing = mixf(0.10f, 0.15f, run) * c;
    // shield arm hangs lower and swings less, to keep the shield's top edge away from shoulder and helmet
    p.hand_l = v3(mixf(0.36f, 0.40f, run), -0.02f - 0.25f * swing, 0.13f - mixf(0.8f, 0.65f, run) * swing);
    p.hand_r = v3(-0.37f, mixf(-0.01f, 0.05f, run) + 0.25f * swing, mixf(0.08f, 0.02f, run) + swing);
    p.shield = v3(mixf(0.75f, 0.85f, run), mixf(0.04f, 0.0f, run), mixf(0.60f, 0.45f, run));
    // sword points up when walking, and low and forward when running,
    // the torso twist is mostly removed so that the blade stays calm
    const vec3_t blade = v3(mixf(-0.35f, -0.28f, run), mixf(0.80f, -0.16f, run), mixf(0.45f + swing, 0.95f, run));
    p.blade = dir44(euler44(v3(0, -0.8f * run * (p.hips_rot.y + p.chest_rot.y), 0)), blade);
    return p;
}

static pose_t pose_air(float vy) {
    pose_t p = pose_stand();
    const float up = smoothf(-2.5f, 2.5f, vy);
    p.hips = v3(0, 0, 0);
    p.hips_rot = v3(mixf(0.10f, -0.08f, up), 0, 0);
    p.foot_l = v3(0.03f, mixf(0.04f, 0.17f, up), mixf(0.10f, 0.13f, up)); p.foot_l_rot = v3(mixf(-0.25f, 0.25f, up), 0.2f, 0);
    p.foot_r = v3(-0.03f, mixf(0.05f, 0.04f, up), mixf(-0.03f, -0.13f, up)); p.foot_r_rot = v3(mixf(0.1f, 0.9f, up), -0.2f, 0);
    p.chest_rot = v3(mixf(0.12f, -0.12f, up), 0, 0);
    p.head_rot = v3(mixf(0.20f, -0.20f, up), 0, 0);
    p.hand_l = v3(0.52f, mixf(0.42f, 0.26f, up), 0.10f);
    p.hand_r = v3(-0.52f, mixf(0.45f, 0.30f, up), 0.08f);
    p.shield = v3(0.9f, -0.1f, 0.45f);
    p.blade = v3(-0.75f, 0.75f, 0.1f);
    p.squash = 0.012f * fabsf(vy);
    p.eye_open = 1.15f;
    p.look_y = mixf(-0.015f, 0.015f, up);
    return p;
}

static pose_t pose_block(float t) {
    pose_t p = pose_stand();
    const float b = sinf(t * 5.0f);
    p.hips = v3(0, -0.095f + 0.005f * b, -0.02f);
    p.hips_rot = v3(0.12f, -0.35f, 0);
    p.foot_l = v3(0.03f, 0, 0.15f); p.foot_r = v3(-0.07f, 0, -0.13f);
    p.chest_rot = v3(0.12f, -0.15f, 0);
    p.head_rot = v3(-0.12f, 0.45f, 0);
    p.hand_l = v3(0.16f, 0.17f, 0.32f);
    p.shield = v3(0.48f, 0.12f, 0.85f);
    p.hand_r = v3(-0.42f, 0.10f, -0.02f);
    p.blade = v3(-0.25f, 0.55f, 0.75f);
    p.eye_open = 0.50f; p.eye_angry = 0.38f;
    return p;
}

static pose_t pose_dance(float t) {
    pose_t p = pose_stand();
    const float w = 2.0f * PI * 1.15f * t;
    const float s = sinf(w), bounce = fabsf(cosf(w));
    const float turn = smoothf(0.0f, 0.12f, fmodf(t * 1.15f / 4.0f, 1.0f) - 0.86f) * 2.0f * PI;   // a pirouette every four beats
    p.spin = turn;
    p.hips = v3(0.075f * s, -0.075f + 0.055f * bounce, 0);
    p.hips_rot = v3(0, 0.22f * s, -0.16f * s);
    p.foot_l = v3(0.045f, 0.09f * smoothf(0.3f, 1, -s), 0.02f); p.foot_r = v3(-0.045f, 0.09f * smoothf(0.3f, 1, s), 0.02f);
    p.foot_l_rot = v3(0.4f * smoothf(0.3f, 1, -s), 0.35f, 0); p.foot_r_rot = v3(0.4f * smoothf(0.3f, 1, s), -0.35f, 0);
    p.chest_rot = v3(0.04f, -0.20f * s, 0.24f * s);
    p.head_rot = v3(0.08f * cosf(2.0f * w), 0.1f * s, -0.26f * s);
    p.hand_l = v3(0.54f, 0.13f + 0.12f * s, 0.20f); p.hand_r = v3(-0.49f, 0.29f - 0.19f * s, 0.20f);
    p.shield = v3(0.55f, 0.15f, 0.85f);
    p.blade = v3(-0.35f + 0.35f * s, 1.0f, 0.25f);
    p.squash = 0.05f * (bounce - 0.6f);
    p.eye_open = 0.72f; p.eye_angry = -0.45f;
    return p;
}

#define MAX_KEYS (9)
typedef struct {
    const char* name;
    float duration;
    float blend_in;         // cross-fade durations
    float blend_out;
    float legs_free;        // time after which locomotion may take over the legs again
    float combo_time;       // earliest time to chain into the next attack
    int num_keys;
    struct { float t; pose_t p; } keys[MAX_KEYS];
} clip_t;

static clip_t clips[NUM_ACTIONS];

static void key(clip_t* c, float t, pose_t p) {
    c->keys[c->num_keys].t = t;
    c->keys[c->num_keys++].p = p;
}

static pose_t clip_sample(const clip_t* c, float t) {
    pose_t res;
    for (int i = 0; i < NUM_POSE_FLOATS; i++) {
        knot_t knots[MAX_KEYS];
        for (int j = 0; j < c->num_keys; j++) { knots[j] = (knot_t){ c->keys[j].t, ((const float*)&c->keys[j].p)[i] }; }
        ((float*)&res)[i] = curve(knots, c->num_keys, t);
    }
    return res;
}

static void build_clips(void) {
    memset(clips, 0, sizeof(clips));
    const pose_t stand = pose_stand();
    pose_t p;

    // diagonal slash from the upper right to the lower left
    clip_t* c = &clips[ACTION_SLASH];
    *c = (clip_t){ .name = "slash", .duration = 0.72f, .blend_in = 0.05f, .blend_out = 0.18f, .legs_free = 0.45f, .combo_time = 0.36f };
    key(c, 0, stand);
    p = stand;
    p.eye_open = 0.52f; p.eye_angry = 0.42f;
    p.hips = v3(-0.03f, -0.05f, -0.05f); p.hips_rot = v3(-0.05f, -0.45f, 0); p.chest_rot = v3(-0.10f, -0.60f, -0.08f); p.head_rot = v3(0.05f, 0.75f, 0);
    p.foot_l = v3(0.02f, 0, 0.08f); p.foot_r = v3(-0.05f, 0, -0.13f);
    p.hand_r = v3(-0.47f, 0.42f, -0.04f); p.blade = v3(-0.25f, 0.75f, -0.75f); p.hand_l = v3(0.30f, 0.12f, 0.24f); p.squash = 0.03f;
    key(c, 0.15f, p);
    p.hips = v3(0.01f, -0.06f, 0.06f); p.hips_rot = v3(0.12f, 0.05f, 0); p.chest_rot = v3(0.16f, 0.10f, 0.04f); p.head_rot = v3(-0.15f, -0.08f, 0);
    p.foot_l = v3(0.03f, 0.02f, 0.20f);
    p.hand_r = v3(-0.25f, 0.21f, 0.34f); p.blade = v3(-0.05f, 0.35f, 1.0f); p.hand_l = v3(0.38f, 0.06f, 0.06f); p.shield = v3(0.9f, 0.05f, 0.4f); p.squash = 0;
    key(c, 0.25f, p);
    p.hips = v3(0.03f, -0.09f, 0.08f); p.hips_rot = v3(0.14f, 0.35f, 0); p.chest_rot = v3(0.20f, 0.55f, 0.10f); p.head_rot = v3(-0.18f, -0.65f, 0);
    p.foot_l = v3(0.03f, 0, 0.20f); p.foot_r_rot.x = 0.35f; p.foot_r.y = 0.05f;
    p.hand_r = v3(0.08f, 0.07f, 0.35f); p.blade = v3(0.85f, -0.35f, 0.40f); p.squash = -0.03f;
    key(c, 0.32f, p);
    p.chest_rot.y = 0.66f; p.hand_r = v3(0.10f, 0.05f, 0.34f); p.blade = v3(0.95f, -0.42f, 0.10f);
    key(c, 0.46f, p);
    key(c, 0.72f, stand);

    // horizontal backhand, picks up where the slash ends
    c = &clips[ACTION_BACKHAND];
    *c = (clip_t){ .name = "backhand", .duration = 0.72f, .blend_in = 0.08f, .blend_out = 0.18f, .legs_free = 0.45f, .combo_time = 0.36f };
    p.hand_r = v3(0.04f, 0.14f, 0.34f); p.blade = v3(0.95f, 0.10f, 0.12f); p.chest_rot = v3(0.05f, 0.75f, 0); p.head_rot = v3(-0.05f, -0.80f, 0);
    p.foot_r_rot.x = 0; p.foot_r.y = 0; p.squash = 0.02f;
    key(c, 0, p);
    key(c, 0.12f, p);
    p.hips = v3(0, -0.07f, 0.09f); p.hips_rot = v3(0.08f, -0.05f, 0); p.chest_rot = v3(0.08f, 0, 0); p.head_rot = v3(-0.08f, 0.05f, 0);
    p.foot_r = v3(-0.03f, 0.03f, 0.06f); p.foot_l = v3(0.03f, 0, 0.10f);
    p.hand_r = v3(-0.14f, 0.20f, 0.36f); p.blade = v3(0.20f, 0.08f, 1.0f); p.squash = 0;
    key(c, 0.21f, p);
    p.hips_rot = v3(0.05f, -0.40f, 0); p.chest_rot = v3(0.02f, -0.55f, -0.10f); p.head_rot = v3(-0.05f, 0.75f, 0);
    p.foot_r = v3(-0.05f, 0, 0.14f); p.foot_l = v3(0.04f, 0, -0.02f);
    p.hand_r = v3(-0.58f, 0.26f, 0.10f); p.blade = v3(-1.0f, 0.15f, -0.05f); p.hand_l = v3(0.44f, 0.12f, 0.08f); p.squash = -0.02f;
    key(c, 0.29f, p);
    p.chest_rot.y = -0.64f; p.blade = v3(-0.95f, 0.22f, -0.35f);
    key(c, 0.45f, p);
    key(c, 0.72f, stand);

    // leaping overhead smash
    c = &clips[ACTION_SMASH];
    *c = (clip_t){ .name = "smash", .duration = 1.25f, .blend_in = 0.08f, .blend_out = 0.2f, .legs_free = 1.0f, .combo_time = 2.0f };
    p = stand;
    p.eye_open = 0.52f; p.eye_angry = 0.42f;
    p.hips = v3(0, -0.14f, -0.02f); p.hips_rot = v3(0.25f, 0, 0); p.chest_rot = v3(0.25f, -0.2f, 0); p.head_rot = v3(-0.25f, 0.15f, 0);
    p.hand_r = v3(-0.34f, 0.00f, -0.12f); p.blade = v3(-0.35f, 0.2f, -0.9f); p.hand_l = v3(0.47f, 0.08f, 0.10f); p.squash = -0.10f;
    key(c, 0, p);
    key(c, 0.12f, p);
    p.hips = v3(0, 0.42f, 0.02f); p.hips_rot = v3(-0.22f, 0, 0); p.chest_rot = v3(-0.30f, 0, 0); p.head_rot = v3(0.30f, 0, 0);
    p.foot_l = v3(0.04f, 0.50f, -0.02f); p.foot_r = v3(-0.04f, 0.42f, -0.16f); p.foot_l_rot = v3(0.5f, 0.2f, 0); p.foot_r_rot = v3(0.8f, -0.2f, 0);
    p.hand_r = v3(-0.49f, 0.53f, 0.08f); p.blade = v3(-0.08f, 0.45f, -0.9f); p.hand_l = v3(0.54f, 0.22f, 0.12f); p.squash = 0.10f;
    key(c, 0.34f, p);
    p.hips.y = 0.50f; p.hips_rot.x = -0.26f; p.blade = v3(-0.08f, 0.20f, -1.0f); p.squash = 0.02f;
    p.foot_l = v3(0.04f, 0.56f, 0.06f); p.foot_r = v3(-0.04f, 0.52f, -0.10f);
    key(c, 0.46f, p);
    p.hips = v3(0, 0.10f, 0.06f); p.hips_rot = v3(0.25f, 0, 0); p.chest_rot = v3(0.25f, 0.05f, 0); p.head_rot = v3(-0.1f, 0, 0);
    p.foot_l = v3(0.05f, 0.10f, 0.20f); p.foot_r = v3(-0.06f, 0.12f, -0.06f); p.foot_l_rot = v3(0, 0.2f, 0); p.foot_r_rot = v3(0.3f, -0.3f, 0);
    p.hand_r = v3(-0.40f, 0.36f, 0.34f); p.blade = v3(-0.05f, 0.70f, 0.80f); p.squash = 0.08f;
    key(c, 0.555f, p);
    p.hips = v3(0, -0.15f, 0.04f); p.hips_rot = v3(0.35f, 0, 0); p.chest_rot = v3(0.38f, 0.10f, 0); p.head_rot = v3(-0.45f, -0.05f, 0);
    p.foot_l = v3(0.05f, 0, 0.20f); p.foot_r = v3(-0.08f, 0, -0.12f); p.foot_r_rot = v3(0, -0.4f, 0);
    p.hand_r = v3(-0.08f, 0.14f, 0.34f); p.blade = v3(0.02f, 0.38f, 1.0f); p.hand_l = v3(0.46f, 0.16f, -0.02f); p.shield = v3(0.95f, 0, 0.2f); p.squash = -0.12f;
    key(c, 0.62f, p);
    p.squash = -0.02f; p.hips.y = -0.13f;
    key(c, 0.72f, p);
    key(c, 0.92f, p);
    key(c, 1.25f, stand);

    // whirlwind, two full turns with stretched out blade
    c = &clips[ACTION_SPIN];
    *c = (clip_t){ .name = "whirlwind", .duration = 1.45f, .blend_in = 0.08f, .blend_out = 0.2f, .legs_free = 1.25f, .combo_time = 2.0f };
    p = stand;
    p.eye_open = 0.52f; p.eye_angry = 0.42f;
    p.hips = v3(0, -0.11f, 0); p.hips_rot = v3(0.05f, -0.35f, 0); p.chest_rot = v3(0.05f, -0.75f, 0); p.head_rot = v3(0, 0.9f, 0);
    p.hand_r = v3(-0.52f, 0.12f, -0.12f); p.blade = v3(-0.7f, 0, -0.7f); p.spin = -0.35f; p.squash = -0.05f;
    key(c, 0, p);
    key(c, 0.20f, p);
    p.hips = v3(0, 0.02f, 0); p.hips_rot = v3(0, 0, 0.06f); p.chest_rot = v3(0, 0, 0.10f); p.head_rot = v3(0, 0.25f, 0);
    p.foot_l = v3(-0.05f, 0.06f, 0.02f); p.foot_l_rot = v3(0.45f, 0, 0); p.foot_r = v3(-0.02f, 0.18f, -0.10f); p.foot_r_rot = v3(0.8f, 0, 0);
    p.hand_r = v3(-0.62f, 0.26f, 0.06f); p.blade = v3(-1, 0.02f, 0.10f); p.hand_l = v3(0.60f, 0.17f, 0.06f); p.shield = v3(0.9f, 0, 0.35f);
    p.spin = 1.0f; p.squash = 0.04f;
    key(c, 0.34f, p);
    p.spin = 2.0f * 2.0f * PI - 0.8f;
    key(c, 0.94f, p);
    p = stand;
    p.hips = v3(0.01f, -0.10f, 0); p.chest_rot = v3(0.08f, 0.35f, 0.05f); p.head_rot = v3(0, -0.35f, 0); p.foot_l = v3(0.06f, 0, 0.10f); p.foot_r = v3(-0.08f, 0, -0.10f);
    p.hand_r = v3(-0.45f, 0.14f, 0.22f); p.blade = v3(-0.55f, 0.02f, 0.80f); p.hand_l = v3(0.50f, 0.02f, 0.14f);
    p.spin = 2.0f * 2.0f * PI; p.squash = -0.05f;
    key(c, 1.08f, p);
    p = stand; p.spin = 2.0f * 2.0f * PI;
    key(c, 1.45f, p);

    // victory hops with raised sword
    c = &clips[ACTION_CHEER];
    *c = (clip_t){ .name = "cheer", .duration = 1.9f, .blend_in = 0.1f, .blend_out = 0.2f, .legs_free = 1.7f, .combo_time = 3.0f };
    pose_t down = stand, up = stand;
    down.hips = v3(0, -0.10f, 0); down.hips_rot = v3(0.05f, 0, 0); down.squash = -0.08f; down.eye_open = 0.7f; down.eye_angry = -0.5f;
    down.foot_l = v3(0.03f, 0, 0.02f); down.foot_r = v3(-0.03f, 0, 0.02f);
    down.hand_r = v3(-0.50f, 0.34f, 0.18f); down.blade = v3(-0.25f, 1, 0.1f); down.hand_l = v3(0.46f, 0.12f, 0.10f); down.shield = v3(0.8f, 0, 0.6f);
    up.hips = v3(0, 0.24f, 0); up.hips_rot = v3(-0.08f, 0, 0); up.squash = 0.06f; up.eye_open = 0.7f; up.eye_angry = -0.5f;
    up.foot_l = v3(0.06f, 0.24f, 0.03f); up.foot_r = v3(-0.06f, 0.24f, -0.03f); up.foot_l_rot.x = up.foot_r_rot.x = 0.6f;
    up.chest_rot = v3(-0.12f, 0.1f, -0.12f); up.head_rot = v3(-0.12f, 0, -0.06f);
    up.hand_r = v3(-0.49f, 0.50f, 0.20f); up.blade = v3(-0.12f, 1, 0.10f); up.hand_l = v3(0.52f, 0.36f, 0.08f); up.shield = v3(0.75f, 0.2f, 0.6f);
    key(c, 0, stand);
    key(c, 0.20f, down);
    key(c, 0.42f, up);
    key(c, 0.64f, down);
    key(c, 0.86f, up);
    key(c, 1.08f, down);
    up.hips = v3(0, -0.01f, 0); up.foot_l = stand.foot_l; up.foot_r = stand.foot_r; up.foot_l_rot = stand.foot_l_rot; up.foot_r_rot = stand.foot_r_rot; up.squash = 0.03f;
    key(c, 1.24f, up);
    key(c, 1.60f, up);
    key(c, 1.90f, stand);

    // jump anticipation and landing
    c = &clips[ACTION_CROUCH];
    *c = (clip_t){ .name = "jump", .duration = 0.10f, .blend_in = 0.07f, .legs_free = 1.0f, .combo_time = 3.0f };
    p = stand;
    p.hips = v3(0, -0.15f, -0.02f); p.hips_rot = v3(0.25f, 0, 0); p.chest_rot = v3(0.15f, 0, 0); p.head_rot = v3(-0.25f, 0, 0);
    p.hand_l = v3(0.40f, 0.00f, -0.08f); p.hand_r = v3(-0.42f, 0.00f, -0.10f); p.shield = v3(1, 0, 0.1f); p.blade = v3(-0.4f, 0.3f, -0.8f); p.squash = -0.12f;
    key(c, 0, p); key(c, 0.10f, p);
    c = &clips[ACTION_LAND];
    *c = (clip_t){ .name = "land", .duration = 0.34f, .blend_in = 0.05f, .blend_out = 0.12f, .legs_free = 0.08f, .combo_time = 3.0f };
    p.hand_l = v3(0.50f, 0.18f, 0.12f); p.hand_r = v3(-0.50f, 0.18f, 0.12f); p.blade = v3(-0.6f, 0.6f, 0.4f); p.shield = v3(0.8f, 0, 0.5f); p.squash = -0.14f; p.eye_open = 0.5f;
    key(c, 0, p); key(c, 0.08f, p); key(c, 0.34f, stand);

    clips[ACTION_BLOCK] = (clip_t){ .name = "block", .blend_in = 0.10f, .blend_out = 0.15f, .combo_time = 3.0f };
    clips[ACTION_DANCE] = (clip_t){ .name = "dance", .blend_in = 0.20f, .blend_out = 0.20f, .combo_time = 3.0f };
    clips[ACTION_AIR] = (clip_t){ .name = "jump", .blend_in = 0.08f, .legs_free = 100.0f, .combo_time = 3.0f };
}

//=== skeleton ================================================================
// two-bone IK, slightly stretches the limb when the target is out of reach
static void solve_ik(vec3_t root, vec3_t* target, float l1, float l2, vec3_t pole, float max_stretch, vec3_t* out_mid) {
    const vec3_t d = sub3(*target, root);
    const vec3_t dir = norm3(d);
    float len = fmaxf(len3(d), 0.08f);
    const float reach = (l1 + l2) * 0.997f;
    const float stretch = clampf(len / reach, 1.0f, max_stretch);
    l1 *= stretch; l2 *= stretch;
    len = fminf(len, reach * stretch);
    const vec3_t perp = norm3(mad3(pole, dir, -dot3(pole, dir)));
    const float c = clampf((l1*l1 + len*len - l2*l2) / (2.0f * l1 * len), -1, 1);
    *out_mid = mad3(mad3(root, dir, l1 * c), perp, l1 * sqrtf(1.0f - c*c));
    *target = mad3(root, dir, len);
}

static vec3_t mirror_x(vec3_t v, int side) { return side ? v3(-v.x, v.y, v.z) : v; }

// model matrix and all directly animated bones, everything ends up in world space
static void solve_skeleton(knight_t* k) {
    const pose_t* p = &k->pose;
    const float sy = 1.0f + p->squash, sxz = 1.0f / sqrtf(sy);
    const mat44_t model = mul44(mul44(scale44(sxz, sy, sxz), euler44(v3(0, k->yaw + p->spin, 0))), trans44(k->pos));
    mat44_t f[NUM_BONES];

    f[BONE_HIPS] = euler44(p->hips_rot);
    // the hips pivot around the leg joints
    f[BONE_HIPS] = mul44(f[BONE_HIPS], trans44(add3(joint_hips, p->hips)));
    f[BONE_CHEST] = mul44(mul44(euler44(p->chest_rot), trans44(sub3(joint_chest, joint_hips))), f[BONE_HIPS]);
    f[BONE_HEAD] = mul44(mul44(euler44(p->head_rot), trans44(sub3(joint_head, joint_chest))), f[BONE_CHEST]);

    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        // arms
        const vec3_t shoulder = point44(f[BONE_CHEST], sub3(mirror_x(joint_arm, side), joint_chest));
        vec3_t hand = point44(f[BONE_CHEST], side ? p->hand_r : p->hand_l), elbow;
        const vec3_t arm_pole = dir44(f[BONE_CHEST], v3(sx * 0.6f, -0.45f, -0.7f));
        solve_ik(shoulder, &hand, joint_arm.y - joint_elbow.y, joint_elbow.y - joint_wrist.y, arm_pole, 1.08f, &elbow);
        const vec3_t arm_z = mul3(arm_pole, -1);
        f[BONE_ARM + side] = frame_yz44(sub3(shoulder, elbow), arm_z, shoulder);
        // shoulder armour follows the arm partway without its twist
        const vec3_t chest_y = row3(f[BONE_CHEST].y), chest_z = row3(f[BONE_CHEST].z);
        f[BONE_PAULDRON + side] = frame_yz44(mix3(chest_y, norm3(sub3(shoulder, elbow)), 0.38f), chest_z, shoulder);
        f[BONE_FOREARM + side] = frame_yz44(sub3(elbow, hand), arm_z, elbow);
        const vec3_t fore_dir = norm3(sub3(hand, elbow));
        if (side) {
            // the blade direction is given, its edge follows the forearm
            const vec3_t blade = norm3(dir44(f[BONE_CHEST], p->blade));
            f[BONE_HAND + side] = frame_yz44(blade, mad3(fore_dir, blade, -0.2f), mad3(hand, fore_dir, 0.03f));
        } else {
            const vec3_t n = norm3(dir44(f[BONE_CHEST], p->shield));
            const vec3_t up = v3(0, 1, 0);
            const vec3_t y = norm3(mad3(up, n, -dot3(up, n)));
            const mat44_t shield = frame44(cross3(y, n), y, n, mad3(hand, n, 0.07f));
            f[BONE_SHIELD] = shield;
            f[BONE_HAND] = shield;
            f[BONE_HAND].w = (vec4_t){ hand.x, hand.y, hand.z, 1 };
        }
        // legs
        const vec3_t foot_rot = side ? p->foot_r_rot : p->foot_l_rot;
        const vec3_t hip = point44(f[BONE_HIPS], sub3(mirror_x(joint_leg, side), joint_hips));
        vec3_t ankle = add3(mirror_x(joint_ankle, side), side ? p->foot_r : p->foot_l), knee;
        const vec3_t leg_pole = v3(sinf(foot_rot.y) + sx * 0.12f, 0.15f, cosf(foot_rot.y));
        solve_ik(hip, &ankle, joint_leg.y - joint_knee.y, joint_knee.y - joint_ankle.y, leg_pole, 1.18f, &knee);
        f[BONE_LEG + side] = frame_yz44(sub3(hip, knee), leg_pole, hip);
        f[BONE_SHIN + side] = frame_yz44(sub3(knee, ankle), leg_pole, knee);
        f[BONE_FOOT + side] = mul44(euler44(foot_rot), trans44(ankle));
        // eyes only scale, tilt and slide on the visor
        const float blink = k->blink_timer < 0.14f ? fabsf(k->blink_timer / 0.07f - 1.0f) : 1.0f;
        const vec3_t eye = mirror_x(joint_eye, side);
        mat44_t e = mul44(scale44(1.0f, fmaxf(p->eye_open * blink, 0.06f), 1.0f), euler44(v3(0, 0, sx * p->eye_angry)));
        e = mul44(e, trans44(add3(sub3(eye, joint_head), v3(p->look_x, p->look_y, -fabsf(p->look_x) * 0.25f))));
        f[BONE_EYE + side] = mul44(e, f[BONE_HEAD]);
    }
    for (int i = BONE_HIPS; i < BONE_PLUME; i++) { k->frames[i] = mul44(f[i], model); }
}

static void solve_skin(knight_t* k) {
    for (int i = 0; i < MAX_BONES; i++) { k->skin[i] = mat44_identity(); }
    #define SKIN(bone, joint) k->skin[bone] = mul44(trans44(mul3(joint, -1)), k->frames[bone])
    SKIN(BONE_HIPS, joint_hips);
    SKIN(BONE_CHEST, joint_chest);
    SKIN(BONE_HEAD, joint_head);
    for (int s = 0; s < 2; s++) {
        SKIN(BONE_ARM + s, mirror_x(joint_arm, s));
        SKIN(BONE_PAULDRON + s, mirror_x(joint_arm, s));
        SKIN(BONE_FOREARM + s, mirror_x(joint_elbow, s));
        SKIN(BONE_HAND + s, v_zero);
        SKIN(BONE_LEG + s, mirror_x(joint_leg, s));
        SKIN(BONE_SHIN + s, mirror_x(joint_knee, s));
        SKIN(BONE_FOOT + s, mirror_x(joint_ankle, s));
        SKIN(BONE_EYE + s, mirror_x(joint_eye, s));
    }
    SKIN(BONE_SHIELD, v_zero);
    for (int i = 0; i < NUM_PLUME; i++) { SKIN(BONE_PLUME + i, joint_plume[i]); }
    #undef SKIN
    for (int i = 0; i < NUM_PUFFS; i++) {
        const float t = k->puffs[i].life > 0 ? k->puffs[i].age / k->puffs[i].life : 1.0f;
        const float s = t < 1.0f ? k->puffs[i].size * smoothf(-0.1f, 0.25f, t) * (1.0f - smoothf(0.35f, 1.0f, t)) : 0.0f;
        k->skin[BONE_PUFF + i] = mul44(scale44(s, s, s), trans44(k->puffs[i].p));
    }
}

//=== secondary motion ========================================================
static void update_plume(knight_t* k, float dt) {
    const mat44_t head = k->frames[BONE_HEAD];
    for (int i = 0; i <= NUM_PLUME; i++) {
        const vec3_t goal = point44(head, sub3(joint_plume[i], joint_head));
        vec3_t* p = &k->plume.p[i];
        vec3_t* v = &k->plume.v[i];
        if (i == 0 || !k->sim_valid) {
            *p = goal; *v = v_zero;
            continue;
        }
        const float t = (float)i / NUM_PLUME;
        const float stiffness = mixf(1500.0f, 420.0f, t), damping = mixf(45.0f, 17.0f, t);
        const vec3_t acc = sub3(mul3(sub3(goal, *p), stiffness), mul3(*v, damping));
        *v = mad3(*v, acc, dt);
        vec3_t np = mad3(*p, *v, dt);
        // keep segment length
        const float len = len3(sub3(joint_plume[i], joint_plume[i-1]));
        np = mad3(k->plume.p[i-1], norm3(sub3(np, k->plume.p[i-1])), len);
        *v = mul3(sub3(np, *p), 1.0f / dt);
        *p = np;
    }
}

static void solve_plume_bones(knight_t* k) {
    for (int i = 0; i < NUM_PLUME; i++) {
        // the rest frame of each segment doesn't line up with the bone axes, so map one segment frame to the other
        const vec3_t x_rest = v3(1, 0, 0), x_cur = row3(k->frames[BONE_HEAD].x);
        const mat44_t rest = frame_yz44(sub3(joint_plume[i+1], joint_plume[i]), cross3(x_rest, sub3(joint_plume[i+1], joint_plume[i])), v_zero);
        const vec3_t d = sub3(k->plume.p[i+1], k->plume.p[i]);
        const mat44_t cur = frame_yz44(d, cross3(x_cur, d), v_zero);
        k->frames[BONE_PLUME + i] = mul44(mul44(mat44_transpose(rest), cur), trans44(k->plume.p[i]));
    }
}

static vec3_t cape_rest(int r, int c) {
    const float u = 2.0f * (float)c / (CAPE_COLS - 1) - 1.0f, t = (float)r / (CAPE_ROWS - 1);
    const float half_w = mixf(0.245f, 0.46f, t);
    const float folds = 0.035f * t * cosf(u * PI * 3.0f);
    return v3(u * half_w, 0.925f - 0.68f * t, -0.115f - 0.09f * (1.0f - u*u) - 0.13f * t + folds);
}

static vec3_t push_sphere(vec3_t p, vec3_t c, float r) {
    const vec3_t d = sub3(p, c);
    const float l = len3(d);
    return (l < r && l > 1e-5f) ? mad3(c, d, r / l) : p;
}

static vec3_t push_capsule(vec3_t p, vec3_t a, vec3_t b, float r) {
    const vec3_t ab = sub3(b, a);
    const float t = clampf(dot3(sub3(p, a), ab) / fmaxf(dot3(ab, ab), 1e-6f), 0, 1);
    return push_sphere(p, mad3(a, ab, t), r);
}

static void cape_link(knight_t* k, int r0, int c0, int r1, int c1, float stiffness) {
    vec3_t* a = &k->cape.p[r0][c0];
    vec3_t* b = &k->cape.p[r1][c1];
    const float rest = len3(sub3(k->cape.rest[r0][c0], k->cape.rest[r1][c1]));
    const vec3_t d = sub3(*b, *a);
    const float l = fmaxf(len3(d), 1e-5f);
    const float wa = r0 == 0 ? 0.0f : 1.0f, wb = r1 == 0 ? 0.0f : 1.0f;
    if (wa + wb == 0) { return; }
    const vec3_t corr = mul3(d, stiffness * (l - rest) / (l * (wa + wb)));
    *a = mad3(*a, corr, wa);
    *b = mad3(*b, corr, -wb);
}

static void update_cape(knight_t* k, float dt) {
    const mat44_t chest = k->frames[BONE_CHEST];
    const vec3_t back = norm3(mul3(row3(k->frames[BONE_HIPS].z), -1));
    for (int r = 0; r < CAPE_ROWS; r++) {
        for (int c = 0; c < CAPE_COLS; c++) {
            vec3_t* p = &k->cape.p[r][c];
            vec3_t* prev = &k->cape.prev[r][c];
            if (r == 0 || !k->sim_valid) {
                *p = *prev = point44(chest, sub3(k->cape.rest[r][c], joint_chest));
                continue;
            }
            const vec3_t vel = mul3(sub3(*p, *prev), 1.0f / dt);
            // gentle gusts plus air drag
            const float gust = sinf(k->time * 1.7f + p->x * 1.3f) + 0.6f * sinf(k->time * 4.1f + (float)c * 0.6f + (float)r * 0.35f);
            const vec3_t wind = v3(0.25f * gust, 0.05f * gust, 0.12f * gust);
            vec3_t acc = mul3(sub3(wind, vel), 2.6f);
            acc.y -= 7.5f;
            acc = mad3(acc, back, 0.7f);
            *prev = *p;
            *p = mad3(mad3(*p, vel, dt), acc, dt * dt);
        }
    }
    const vec3_t hips = point44(k->frames[BONE_HIPS], v3(0, -0.08f, 0));
    const vec3_t chest_top = point44(chest, v3(0, 0.20f, 0));
    const vec3_t head = point44(k->frames[BONE_HEAD], v3(0, 0.29f, 0));
    for (int iter = 0; iter < 8; iter++) {
        for (int r = 0; r < CAPE_ROWS; r++) {
            for (int c = 0; c < CAPE_COLS; c++) {
                if (r + 1 < CAPE_ROWS) { cape_link(k, r, c, r + 1, c, 1.0f); }
                if (c + 1 < CAPE_COLS) { cape_link(k, r, c, r, c + 1, 1.0f); }
                if (r + 1 < CAPE_ROWS && c + 1 < CAPE_COLS) {
                    cape_link(k, r, c, r + 1, c + 1, 0.5f);
                    cape_link(k, r + 1, c, r, c + 1, 0.5f);
                }
                if (r + 2 < CAPE_ROWS) { cape_link(k, r, c, r + 2, c, 0.12f); }
                if (c + 2 < CAPE_COLS) { cape_link(k, r, c, r, c + 2, 0.35f); }
            }
        }
        for (int r = 1; r < CAPE_ROWS; r++) {
            for (int c = 0; c < CAPE_COLS; c++) {
                vec3_t* p = &k->cape.p[r][c];
                *p = push_capsule(*p, hips, chest_top, 0.245f);
                *p = push_sphere(*p, hips, 0.285f);
                *p = push_sphere(*p, head, 0.415f);
                for (int s = 0; s < 2; s++) {
                    const vec3_t hip = row3(k->frames[BONE_LEG + s].w), knee = row3(k->frames[BONE_SHIN + s].w), ankle = row3(k->frames[BONE_FOOT + s].w);
                    *p = push_capsule(*p, hip, knee, 0.135f);
                    *p = push_capsule(*p, knee, ankle, 0.125f);
                }
                if (p->y < 0.02f) { p->y = 0.02f; }
            }
        }
    }
}

void knight_cape_vertices(const knight_t* k, vertex_t out[CAPE_NUM_VERTS]) {
    // layer 0 faces the body, layer 1 faces outward
    static vec3_t pos[2][CAPE_ROWS][CAPE_COLS], nrm[CAPE_ROWS][CAPE_COLS];
    #define P(r, c) k->cape.p[(int)clampf((float)(r), 0, CAPE_ROWS-1)][(int)clampf((float)(c), 0, CAPE_COLS-1)]
    for (int r = 0; r < CAPE_ROWS; r++) {
        for (int c = 0; c < CAPE_COLS; c++) {
            const vec3_t n = norm3(cross3(sub3(P(r+1, c), P(r-1, c)), sub3(P(r, c+1), P(r, c-1))));
            nrm[r][c] = n;
            pos[0][r][c] = mad3(P(r, c), n, 0.009f);
            pos[1][r][c] = mad3(P(r, c), n, -0.009f);
        }
    }
    #undef P
    int num = 0;
    #define VTX(layer, r, c, n, col) { \
        const vec3_t vp = pos[layer][r][c], vn = n, on = mul3(nrm[r][c], (layer) ? -1.0f : 1.0f); \
        out[num++] = (vertex_t){ \
            .pos = { vp.x, vp.y, vp.z }, \
            .normal = { mesh_pack_snorm(vn.x), mesh_pack_snorm(vn.y), mesh_pack_snorm(vn.z), 0 }, \
            .outline = { mesh_pack_snorm(on.x), mesh_pack_snorm(on.y), mesh_pack_snorm(on.z), 127 }, \
            .color = col, .skin = { BONE_WORLD, BONE_WORLD, 0, MAT_CLOTH }, \
        }; }
    const uint32_t outer = mesh_pack_color(0xD8302F), lining = mesh_pack_color(0x8E1F35), hem = mesh_pack_color(0xF2B632);
    for (int r = 0; r < CAPE_ROWS - 1; r++) {
        for (int c = 0; c < CAPE_COLS - 1; c++) {
            const uint32_t col1 = r == CAPE_ROWS - 2 ? hem : outer;
            const int rc[4][2] = { { r, c }, { r+1, c }, { r+1, c+1 }, { r, c+1 } };
            static const int front[6] = { 0, 1, 2, 0, 2, 3 }, rear[6] = { 0, 2, 1, 0, 3, 2 };
            for (int i = 0; i < 6; i++) { const int* q = rc[front[i]]; VTX(0, q[0], q[1], nrm[q[0]][q[1]], lining); }
            for (int i = 0; i < 6; i++) { const int* q = rc[rear[i]]; VTX(1, q[0], q[1], mul3(nrm[q[0]][q[1]], -1), col1); }
        }
    }
    // close the borders
    #define EDGE(r0, c0, r1, c1, col) { \
        const vec3_t en = norm3(cross3(sub3(pos[0][r1][c1], pos[0][r0][c0]), nrm[r0][c0])); \
        VTX(0, r0, c0, en, col); VTX(1, r0, c0, en, col); VTX(1, r1, c1, en, col); \
        VTX(0, r0, c0, en, col); VTX(1, r1, c1, en, col); VTX(0, r1, c1, en, col); }
    for (int c = 0; c < CAPE_COLS - 1; c++) {
        EDGE(0, c + 1, 0, c, outer);
        EDGE(CAPE_ROWS - 1, c, CAPE_ROWS - 1, c + 1, hem);
    }
    for (int r = 0; r < CAPE_ROWS - 1; r++) {
        EDGE(r, 0, r + 1, 0, outer);
        EDGE(r + 1, CAPE_COLS - 1, r, CAPE_COLS - 1, outer);
    }
    #undef EDGE
    #undef VTX
}

static void emit_puffs(knight_t* k, vec3_t p, int num, float speed, float size) {
    for (int i = 0; i < num; i++) {
        const float a = 2.0f * PI * ((float)i + rnd(k)) / (float)num;
        const int n = k->next_puff;
        k->next_puff = (n + 1) % NUM_PUFFS;
        const float s = speed * (0.7f + 0.6f * rnd(k));
        k->puffs[n].p = add3(p, v3(cosf(a) * 0.05f, 0.04f, sinf(a) * 0.05f));
        k->puffs[n].v = v3(cosf(a) * s, 0.35f + 0.4f * rnd(k), sinf(a) * s);
        k->puffs[n].age = 0;
        k->puffs[n].life = 0.40f + 0.25f * rnd(k);
        k->puffs[n].size = size * (0.7f + 0.6f * rnd(k));
    }
}

static void emit_sound(knight_t* k, sound_t sound, float gain, float pitch) {
    if (k->num_sounds < MAX_SOUND_EVENTS) {
        k->sounds[k->num_sounds].sound = sound;
        k->sounds[k->num_sounds].gain = gain;
        k->sounds[k->num_sounds++].pitch = pitch;
    }
}

// sounds which are tied to a specific time in an animation clip
static void emit_clip_sounds(knight_t* k, float prev_time) {
    static const struct { action_t action; float time; sound_t sound; float gain, pitch; } cues[] = {
        { ACTION_SLASH, 0.13f, SOUND_WHOOSH, 1.0f, 1.0f },
        { ACTION_BACKHAND, 0.10f, SOUND_WHOOSH, 1.0f, 1.15f },
        { ACTION_SMASH, 0.12f, SOUND_JUMP, 0.8f, 0.85f },
        { ACTION_SMASH, 0.44f, SOUND_WHOOSH, 1.2f, 0.8f },
        { ACTION_SMASH, 0.62f, SOUND_SMASH, 1.0f, 1.0f },
        { ACTION_SPIN, 0.24f, SOUND_WHOOSH, 0.9f, 0.75f },
        { ACTION_SPIN, 0.48f, SOUND_WHOOSH, 1.0f, 0.85f },
        { ACTION_SPIN, 0.72f, SOUND_WHOOSH, 0.9f, 0.75f },
        { ACTION_BLOCK, 0.06f, SOUND_SHIELD, 1.0f, 1.0f },
        // victory fanfare, pitches are relative to C5
        { ACTION_CHEER, 0.28f, SOUND_HORN, 0.8f, 0.7492f },     // G4
        { ACTION_CHEER, 0.42f, SOUND_HORN, 0.8f, 0.7492f },     // G4
        { ACTION_CHEER, 0.56f, SOUND_HORN, 0.9f, 1.0f },        // C5
        { ACTION_CHEER, 0.86f, SOUND_HORN, 0.9f, 1.1225f },     // D5
        { ACTION_CHEER, 1.24f, SOUND_HORN, 0.8f, 0.7492f },     // C major chord
        { ACTION_CHEER, 1.24f, SOUND_HORN, 0.8f, 1.0f },
        { ACTION_CHEER, 1.24f, SOUND_HORN, 0.9f, 1.2599f },
        { ACTION_CHEER, 0.64f, SOUND_LAND, 0.5f, 1.2f },        // touching down between hops
        { ACTION_CHEER, 1.08f, SOUND_LAND, 0.5f, 1.2f },
    };
    for (int i = 0; i < COUNTOF(cues); i++) {
        if (cues[i].action == k->action && prev_time < cues[i].time && k->action_time >= cues[i].time) {
            emit_sound(k, cues[i].sound, cues[i].gain, cues[i].pitch);
        }
    }
    // foot taps while dancing
    if (k->action == ACTION_DANCE && floorf(k->action_time * 2.3f) != floorf(prev_time * 2.3f)) { emit_sound(k, SOUND_STEP, 0.9f, 1.1f); }
}

static void update_trail(knight_t* k, float dt) {
    memmove(&k->trail[1], &k->trail[0], sizeof(k->trail[0]) * (TRAIL_SAMPLES - 1));
    const mat44_t hand = k->frames[BONE_HAND_R];
    const vec3_t tip = point44(hand, v3(0, 0.90f, 0));
    // only visible when the blade is fast relative to the body
    const float speed = k->sim_valid ? len3(sub3(sub3(tip, k->prev_tip), mul3(k->vel, dt))) / dt : 0.0f;
    k->prev_tip = tip;
    const bool attack = k->action >= ACTION_SLASH && k->action <= ACTION_SPIN;
    k->trail[0].base = point44(hand, v3(0, 0.30f, 0));
    k->trail[0].tip = tip;
    k->trail[0].alpha = attack ? smoothf(4.0f, 9.0f, speed) : 0.0f;
}

//=== game logic ==============================================================
static void set_action(knight_t* k, action_t a) {
    // fade out from whatever is currently visible
    const float dur = a == ACTION_NONE ? clips[k->action].blend_out : clips[a].blend_in;
    k->blend_from = k->pose;
    k->blend_from.spin = wrap_angle(k->blend_from.spin);
    k->blend_time = 0;
    k->blend_dur = fmaxf(dur, 0.01f);
    k->action = a;
    k->action_time = 0;
    k->combo_queued = false;
}

void knight_init(knight_t* k) {
    *k = (knight_t){ .rng = 0x87654321, .blink_timer = 2.0f };
    build_clips();
    for (int r = 0; r < CAPE_ROWS; r++) {
        for (int c = 0; c < CAPE_COLS; c++) { k->cape.rest[r][c] = cape_rest(r, c); }
    }
    k->pose = pose_idle(0);
    k->blend_from = k->pose;
    k->blend_time = k->blend_dur = 1.0f;
}

const char* knight_state_name(const knight_t* k) {
    if (k->action != ACTION_NONE) { return clips[k->action].name; }
    const float speed = sqrtf(k->vel.x * k->vel.x + k->vel.z * k->vel.z);
    return speed < 0.15f ? "idle" : (speed < 1.8f ? "walk" : "run");
}

static void update_actions(knight_t* k, const knight_input_t* in, float dt) {
    const float prev_time = k->action_time;
    k->action_time += dt;
    emit_clip_sounds(k, prev_time);
    const clip_t* clip = &clips[k->action];
    const bool airborne = k->action == ACTION_AIR || k->action == ACTION_CROUCH;
    const bool interruptible = k->action == ACTION_NONE || k->action == ACTION_DANCE || k->action == ACTION_BLOCK || k->action == ACTION_LAND || k->action == ACTION_CHEER;

    if (k->action == ACTION_SMASH && prev_time < 0.62f && k->action_time >= 0.62f) {
        const vec3_t hit = add3(k->pos, v3(sinf(k->yaw) * 0.7f, 0, cosf(k->yaw) * 0.7f));
        emit_puffs(k, hit, 9, 1.8f, 0.13f);
        k->shake = 1.0f;
    }
    if (airborne) {
        if (k->action == ACTION_CROUCH && k->action_time >= clip->duration) {
            k->vel.y = JUMP_SPEED;
            emit_sound(k, SOUND_JUMP, 1.0f, 1.0f);
            emit_puffs(k, k->pos, 5, 0.9f, 0.08f);
            set_action(k, ACTION_AIR);
        } else if (k->action == ACTION_AIR && k->pos.y <= 0 && k->vel.y <= 0) {
            emit_puffs(k, k->pos, 7, 1.3f, 0.10f);
            emit_sound(k, SOUND_LAND, 1.0f, 1.0f);
            k->shake = fmaxf(k->shake, 0.25f);
            set_action(k, ACTION_LAND);
        }
        return;
    }
    if (in->attack && (k->action == ACTION_SLASH || k->action == ACTION_BACKHAND)) { k->combo_queued = true; }
    if (k->combo_queued && k->action_time >= clip->combo_time) {
        set_action(k, k->action == ACTION_SLASH ? ACTION_BACKHAND : ACTION_SMASH);
        return;
    }
    if (interruptible) {
        if (in->jump) { set_action(k, ACTION_CROUCH); return; }
        if (in->attack) { set_action(k, ACTION_SLASH); return; }
        if (in->spin) { set_action(k, ACTION_SPIN); return; }
        if (in->cheer) { set_action(k, ACTION_CHEER); return; }
        if (in->dance) { set_action(k, k->action == ACTION_DANCE ? ACTION_NONE : ACTION_DANCE); return; }
        if (in->block && k->action != ACTION_BLOCK) { set_action(k, ACTION_BLOCK); return; }
        if (!in->block && k->action == ACTION_BLOCK) { set_action(k, ACTION_NONE); return; }
        if (k->action == ACTION_DANCE && len3(in->move) > 0.1f) { set_action(k, ACTION_NONE); return; }
    }
    if (clip->num_keys > 0 && k->action_time >= clip->duration) { set_action(k, ACTION_NONE); }
}

static void update_movement(knight_t* k, const knight_input_t* in, float dt) {
    float max_speed = in->run ? RUN_SPEED : WALK_SPEED;
    switch (k->action) {
        case ACTION_SLASH: case ACTION_BACKHAND: max_speed = k->action_time < clips[k->action].legs_free ? 0.0f : max_speed * 0.5f; break;
        case ACTION_SMASH: case ACTION_CHEER: case ACTION_SPIN: max_speed = 0.0f; break;
        case ACTION_BLOCK: max_speed = WALK_SPEED * 0.8f; break;
        default: break;
    }
    const float stick = fminf(len3(in->move), 1.0f);
    const vec3_t target = mul3(norm3(in->move), stick * max_speed);
    const float rate = dampf(k->action == ACTION_AIR ? 1.5f : 9.0f, dt);
    k->vel.x = mixf(k->vel.x, target.x, rate);
    k->vel.z = mixf(k->vel.z, target.z, rate);
    if (k->action == ACTION_AIR) { k->vel.y -= GRAVITY * dt; }
    k->pos = mad3(k->pos, k->vel, dt);
    if (k->pos.y < 0) { k->pos.y = 0; }
    if (k->action != ACTION_AIR && k->action != ACTION_CROUCH) { k->vel.y = 0; k->pos.y = 0; }
    // stay inside the arena
    const float r = sqrtf(k->pos.x * k->pos.x + k->pos.z * k->pos.z);
    if (r > 5.8f) { k->pos.x *= 5.8f / r; k->pos.z *= 5.8f / r; }

    float want_yaw = k->yaw;
    if (stick * max_speed > 0.05f) { want_yaw = atan2f(in->move.x, in->move.z); }
    else if (in->face) { want_yaw = in->face_yaw; }
    const float turn = wrap_angle(want_yaw - k->yaw) * dampf(10.0f, dt);
    k->yaw = wrap_angle(k->yaw + turn);
    k->yaw_vel = mixf(k->yaw_vel, turn / dt, dampf(8.0f, dt));
}

static void update_pose(knight_t* k, float dt) {
    // locomotion layer, the cycle speed is derived from the ground speed so that feet don't slide
    const float speed = sqrtf(k->vel.x * k->vel.x + k->vel.z * k->vel.z);
    const float moving = smoothf(0.05f, 0.7f, speed), run = smoothf(1.1f, 2.5f, speed);
    float stance, travel;
    gait_params(run, &stance, &travel);
    const float old_phase = k->phase;
    k->phase += dt * speed * stance / travel;
    // a foot touches the ground twice per cycle
    if (k->action != ACTION_AIR && moving > 0.3f && floorf(k->phase * 2.0f) != floorf(old_phase * 2.0f)) {
        if (run > 0.6f) { emit_puffs(k, k->pos, 1, 0.3f, 0.07f); }
        emit_sound(k, SOUND_STEP, mixf(0.55f, 1.0f, run), mixf(1.1f, 0.95f, run));
    }
    k->phase -= floorf(k->phase);
    if (moving <= 0) { k->phase = 0; }

    pose_t base, idle = pose_idle(k->time), gait = pose_gait(k->phase, run);
    gait.hips_rot.z -= clampf(k->yaw_vel * 0.05f, -0.25f, 0.25f) * run;     // lean into turns
    gait.head_rot.y += clampf(k->yaw_vel * 0.08f, -0.4f, 0.4f);
    pose_mix_range(&base, &idle, &gait, moving, 0, NUM_POSE_FLOATS);

    pose_t target = base;
    if (k->action != ACTION_NONE) {
        const clip_t* clip = &clips[k->action];
        switch (k->action) {
            case ACTION_BLOCK: target = pose_block(k->time); break;
            case ACTION_DANCE: target = pose_dance(k->action_time); break;
            case ACTION_AIR: target = pose_air(k->vel.y); break;
            default: target = clip_sample(clip, k->action_time); break;
        }
        // let the legs keep on walking below an upper body action
        const float legs = moving * smoothf(clip->legs_free - 0.1f, clip->legs_free, k->action_time);
        const float spin = target.spin;
        pose_mix_range(&target, &target, &base, legs, 0, NUM_LOWER_FLOATS);
        target.spin = spin;
    }
    k->blend_time += dt;
    const float t = smoothf(0, 1, k->blend_time / k->blend_dur);
    pose_mix_range(&k->pose, &k->blend_from, &target, t, 0, NUM_POSE_FLOATS);
}

void knight_update(knight_t* k, const knight_input_t* in, float dt) {
    k->time += dt;
    k->num_sounds = 0;
    k->blink_timer -= dt;
    if (k->blink_timer < 0) { k->blink_timer = rnd(k) < 0.2f ? 0.25f : 1.5f + 3.0f * rnd(k); }
    k->shake *= 1.0f - dampf(7.0f, dt);

    update_actions(k, in, dt);
    update_movement(k, in, dt);
    update_pose(k, dt);

    // the springy bits run at a fixed subdivision, interpolating the body between frames
    // isn't needed because the constraints are solved against the new body pose
    solve_skeleton(k);
    enum { SUBSTEPS = 2 };
    for (int i = 0; i < SUBSTEPS; i++) {
        update_plume(k, dt / SUBSTEPS);
        update_cape(k, dt / SUBSTEPS);
    }
    update_trail(k, dt);
    k->sim_valid = true;
    for (int i = 0; i < NUM_PUFFS; i++) {
        k->puffs[i].age += dt;
        k->puffs[i].v = mul3(k->puffs[i].v, 1.0f - dampf(4.0f, dt));
        k->puffs[i].p = mad3(k->puffs[i].p, k->puffs[i].v, dt);
    }
    solve_plume_bones(k);
    solve_skin(k);
}
