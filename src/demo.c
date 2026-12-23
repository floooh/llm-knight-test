// DISCLAIMER: this file is LLM generated
#include "demo.h"

typedef enum { DEMO_IDLE, DEMO_WALK, DEMO_RUN, DEMO_JUMP, DEMO_COMBO, DEMO_SPIN, DEMO_BLOCK, DEMO_CHEER, DEMO_DANCE } demo_action_t;

static const struct { demo_action_t what; float dur; } steps[] = {
    { DEMO_IDLE, 3.0f }, { DEMO_WALK, 4.5f }, { DEMO_RUN, 3.0f }, { DEMO_JUMP, 1.4f }, { DEMO_RUN, 1.8f }, { DEMO_IDLE, 1.0f },
    { DEMO_COMBO, 2.6f }, { DEMO_BLOCK, 1.8f }, { DEMO_SPIN, 2.0f }, { DEMO_IDLE, 0.8f }, { DEMO_CHEER, 2.4f }, { DEMO_DANCE, 6.9f },
};

demo_t demo_start_at(float t) {
    float total = 0;
    for (int i = 0; i < COUNTOF(steps); i++) { total += steps[i].dur; }
    demo_t res = { .time = t * total };
    while (res.time >= steps[res.step].dur) {
        res.time -= steps[res.step].dur;
        res.step = (res.step + 1) % COUNTOF(steps);
    }
    return res;
}

void demo_input(demo_t* demo, const knight_t* k, knight_input_t* in, vec3_t center, float radius, float face_yaw, float dt) {
    const bool start = demo->time == 0;
    const demo_action_t what = steps[demo->step].what;
    const float t = demo->time;
    demo->time += dt;
    if (demo->time >= steps[demo->step].dur) {
        demo->step = (demo->step + 1) % COUNTOF(steps);
        demo->time = 0;
    }
    *in = (knight_input_t){ .face = true, .face_yaw = face_yaw };
    switch (what) {
        case DEMO_WALK: case DEMO_RUN: case DEMO_JUMP: {
            // run in a circle
            const float want_r = (what == DEMO_WALK ? 1.1f : 2.2f) * radius;
            const vec3_t p = sub3(k->pos, center);
            const float r = sqrtf(p.x * p.x + p.z * p.z);
            const vec3_t out = r > 0.05f ? v3(p.x / r, 0, p.z / r) : v3(1, 0, 0);
            in->move = norm3(mad3(v3(out.z, 0, -out.x), out, clampf((want_r - r) * 1.5f, -1, 1)));
            in->run = what != DEMO_WALK;
            in->jump = start && what == DEMO_JUMP;
            break;
        }
        case DEMO_COMBO: in->attack = start || (t > 0.2f && t < 0.2f + dt) || (t > 0.6f && t < 0.6f + dt); break;
        case DEMO_SPIN: in->spin = start; break;
        case DEMO_BLOCK: in->block = true; break;
        case DEMO_CHEER: in->cheer = start; break;
        case DEMO_DANCE: in->dance = start || demo->time == 0; break;
        default: break;
    }
}
