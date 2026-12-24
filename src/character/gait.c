// LLM maintained
#include "character/gait.h"

static float gait_stance(float run) {
    return vm_lerp(0.60f, 0.38f, run);
}

static float gait_travel(float run) {
    return vm_lerp(0.36f, 0.52f, run);
}

bool gait_update(gait_t* g, float speed, float dt) {
    g->moving = vm_smoothstep(0.05f, 0.7f, speed);
    g->run = vm_smoothstep(1.1f, 2.5f, speed);
    // the cycle speed is derived from the ground speed so that feet don't slide
    const float old_phase = g->phase;
    g->phase += dt * speed * gait_stance(g->run) / gait_travel(g->run);
    const bool step = floorf(g->phase * 2.0f) != floorf(old_phase * 2.0f);
    g->phase -= floorf(g->phase);
    if (g->moving <= 0) {
        g->phase = 0;
    }
    return step;
}

// foot trajectory over one cycle: stance phase moves backward at constant speed, then swing
static void gait_foot(float phase, float stance, float travel, float lift, vec3_t* pos, vec3_t* rot) {
    phase -= floorf(phase);
    float pitch, y = 0, z;
    if (phase < stance) {
        const float u = phase / stance;
        z = travel * (0.5f - u);
        pitch = vm_lerp(-0.38f, 0.0f, vm_smoothstep(0.0f, 0.22f, u)) + 0.75f * vm_smoothstep(0.62f, 1.0f, u);
    } else {
        const float u = (phase - stance) / (1.0f - stance);
        z = travel * (-0.5f + vm_smoothstep(0.0f, 1.0f, u));
        y = lift * sinf(VECMATH_PI * powf(u, 0.8f));
        pitch = vm_lerp(0.75f, -0.38f, vm_smoothstep(0.1f, 0.95f, u));
    }
    // keep toe or heel on the ground when the foot is pitched
    y += pitch > 0 ? 0.15f * sinf(pitch) : -0.08f * sinf(pitch);
    *pos = vec3(pos->x, y, z);
    rot->x = pitch;
}

void gait_pose(pose_t* p, const gait_t* g) {
    const float phase = g->phase, run = g->run;
    const float stance = gait_stance(run), travel = gait_travel(run);
    const float w = 2.0f * VECMATH_PI, c = cosf(w * phase), s = sinf(w * phase);
    p->foot_l = vec3(-0.02f, 0, 0);
    p->foot_r = vec3(0.02f, 0, 0);
    p->foot_l_rot = vec3(0, 0.12f, 0);
    p->foot_r_rot = vec3(0, -0.12f, 0);
    const float lift = vm_lerp(0.09f, 0.17f, run);
    gait_foot(phase, stance, travel, lift, &p->foot_l, &p->foot_l_rot);
    gait_foot(phase + 0.5f, stance, travel, lift, &p->foot_r, &p->foot_r_rot);

    // body is lowest at foot contact when walking, and lowest in mid-stance when running
    const float walk_bob = -0.018f * cosf(2.0f * w * phase);
    const float run_bob = -0.050f * cosf(2.0f * w * (phase - stance * 0.5f));
    p->hips = vec3(vm_lerp(0.028f, 0.012f, run) * s, vm_lerp(-0.035f + walk_bob, -0.015f + run_bob, run), 0);
    p->squash = vm_lerp(0.4f * walk_bob, 0.8f * run_bob, run);
    p->hips_rot = vec3(vm_lerp(0.03f, 0.20f, run), vm_lerp(-0.16f, -0.24f, run) * c, vm_lerp(-0.05f, -0.04f, run) * s);
    p->chest_rot = vec3(vm_lerp(0.03f, 0.10f, run), vm_lerp(0.34f, 0.55f, run) * c, vm_lerp(0.07f, 0.05f, run) * s);
    p->head_rot = vec3(
        vm_lerp(-0.03f, -0.20f, run) + 0.03f * sinf(2.0f * w * phase),
        vm_lerp(-0.16f, -0.28f, run) * c, vm_lerp(-0.05f, -0.03f, run) * s
    );
}
