// LLM maintained
#include "character/gait.h"

// a parameter between walking and running
#define MIX(member) vm_lerp(style->walk.member, style->run.member, run)

bool gait_update(gait_t* g, const gait_style_t* style, float speed, float dt) {
    g->moving = vm_smoothstep(0.05f, 0.7f, speed);
    g->run = vm_smoothstep(style->run_start, style->run_full, speed);
    // the cycle speed is derived from the ground speed so that feet don't slide
    const float run = g->run, old_phase = g->phase;
    g->phase += dt * speed * MIX(stance) / MIX(travel);
    const bool step = floorf(g->phase * 2.0f) != floorf(old_phase * 2.0f);
    g->phase -= floorf(g->phase);
    if (g->moving <= 0) {
        g->phase = 0;
    }
    return step;
}

// foot trajectory over one cycle: stance phase moves backward at constant speed, then swing
static void gait_foot(
    float phase, float stance, float travel, float lift, float pitch_scale, vec3_t* pos, vec3_t* rot
) {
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
    pitch *= pitch_scale;
    // keep toe or heel on the ground when the foot is pitched
    y += pitch > 0 ? 0.15f * sinf(pitch) : -0.08f * sinf(pitch);
    *pos = vec3(pos->x, y, z);
    rot->x = pitch;
}

void gait_pose(pose_t* p, const gait_style_t* style, const gait_t* g) {
    const float phase = g->phase, run = g->run;
    const float stance = MIX(stance), travel = MIX(travel), lift = MIX(lift), foot_pitch = MIX(foot_pitch);
    const float w = 2.0f * VECMATH_PI, c = cosf(w * phase), s = sinf(w * phase);
    p->foot_l = vec3(-0.02f, 0, 0);
    p->foot_r = vec3(0.02f, 0, 0);
    p->foot_l_rot = vec3(0, 0.12f, 0);
    p->foot_r_rot = vec3(0, -0.12f, 0);
    gait_foot(phase, stance, travel, lift, foot_pitch, &p->foot_l, &p->foot_l_rot);
    gait_foot(phase + 0.5f, stance, travel, lift, foot_pitch, &p->foot_r, &p->foot_r_rot);

    // body is lowest at foot contact when walking, and lowest in mid-stance when running
    const gait_params_t* a = &style->walk;
    const gait_params_t* b = &style->run;
    const float walk_bob = -a->bob * cosf(2.0f * w * phase);
    const float run_bob = -b->bob * cosf(2.0f * w * (phase - stance * 0.5f));
    p->hips = vec3(MIX(sway) * s, vm_lerp(a->height + walk_bob, b->height + run_bob, run), 0);
    p->squash = vm_lerp(a->squash * walk_bob, b->squash * run_bob, run);
    p->hips_rot = vec3(MIX(hips.lean), -MIX(hips.twist) * c, -MIX(hips.roll) * s);
    p->chest_rot = vec3(MIX(chest.lean), MIX(chest.twist) * c, MIX(chest.roll) * s);
    p->head_rot = vec3(
        MIX(head.lean) + style->nod * sinf(2.0f * w * phase),
        -MIX(head.twist) * c,
        -MIX(head.roll) * s
    );
}
