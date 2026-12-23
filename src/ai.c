// DISCLAIMER: this file is LLM generated
#include "ai.h"

#define WANDER_RADIUS (3.5f)
#define SEARCH_RADIUS (8.0f)
#define ATTACK_DISTANCE (1.35f)

static float rnd(ai_t* ai) {
    ai->rng ^= ai->rng << 13; ai->rng ^= ai->rng >> 17; ai->rng ^= ai->rng << 5;
    return (float)(ai->rng & 0xFFFF) / 65536.0f;
}

static float rnd_range(ai_t* ai, float lo, float hi) { return mixf(lo, hi, rnd(ai)); }

static void set_state(ai_t* ai, ai_state_t state, float time) {
    ai->state = state;
    ai->timer = time;
    ai->decision_timer = 0;
    ai->combo = 0;
    ai->block = false;
}

void ai_init(ai_t* ai, vec3_t home, uint32_t seed) {
    *ai = (ai_t){ .home = home, .rng = 0x2545F491 ^ (seed * 0x9E3779B1) };
    set_state(ai, AI_IDLE, 4.0f * rnd(ai));
}

void ai_provoke(ai_t* ai, int attacker) {
    if (ai->state != AI_FIGHT) {
        set_state(ai, AI_FIGHT, 12.0f);
        ai->target = attacker;
    }
}

static vec3_t to_knight(const knight_t* from, const knight_t* to) {
    return v3(to->pos.x - from->pos.x, 0, to->pos.z - from->pos.z);
}

static bool is_attacking(const knight_t* k) { return k->action >= ACTION_SLASH && k->action <= ACTION_SPIN; }

// both knights agree to fight each other
static bool find_opponent(ai_t* ais, const knight_t* knights, int num, int self) {
    int best = -1;
    float best_dist = SEARCH_RADIUS;
    for (int i = 0; i < num; i++) {
        if (i == self || ais[i].state > AI_WANDER || knights[i].action == ACTION_FALL) { continue; }
        const float dist = len3(to_knight(&knights[self], &knights[i]));
        if (dist < best_dist) { best = i; best_dist = dist; }
    }
    if (best < 0) { return false; }
    const float time = rnd_range(&ais[self], 10.0f, 20.0f);
    set_state(&ais[self], AI_FIGHT, time);
    set_state(&ais[best], AI_FIGHT, time);
    ais[self].target = best;
    ais[best].target = self;
    return true;
}

static void walk_to(const knight_t* k, vec3_t goal, float run_dist, knight_input_t* in) {
    const vec3_t d = v3(goal.x - k->pos.x, 0, goal.z - k->pos.z);
    in->move = norm3(d);
    in->run = len3(d) > run_dist;
}

static void fight(ai_t* ai, const knight_t* k, const knight_t* opponent, knight_input_t* in, float dt) {
    const vec3_t d = to_knight(k, opponent);
    const float dist = len3(d);
    in->face = true;
    in->face_yaw = atan2f(d.x, d.z);
    if (opponent->action == ACTION_FALL) {
        // won!
        set_state(ai, AI_PERFORM, 2.2f);
        in->cheer = !is_attacking(k);
        return;
    }
    if (dist > ATTACK_DISTANCE) {
        ai->block = false;
        ai->combo = 0;
        ai->decision_timer = 0.25f * rnd(ai);
        if (!is_attacking(k)) { walk_to(k, opponent->pos, 2.5f, in); }
        return;
    }
    // sometimes react to an attack with a block
    const bool attacked = is_attacking(opponent);
    if (attacked && !ai->saw_attack && !is_attacking(k) && rnd(ai) < 0.6f) {
        ai->block = true;
        ai->decision_timer = rnd_range(ai, 0.5f, 1.1f);
    }
    ai->saw_attack = attacked;
    in->block = ai->block;
    ai->decision_timer -= dt;
    if (ai->decision_timer > 0) { return; }
    ai->block = false;
    in->block = false;
    if (ai->combo > 0) {
        ai->combo--;
        in->attack = true;
        ai->decision_timer = ai->combo > 0 ? 0.4f : rnd_range(ai, 0.9f, 1.8f);
        return;
    }
    const float what = rnd(ai);
    if (what < 0.55f) {
        ai->combo = rnd(ai) < 0.35f ? 3 : (rnd(ai) < 0.5f ? 2 : 1);
    } else if (what < 0.63f) {
        in->spin = true;
        ai->decision_timer = 1.8f;
    } else if (what < 0.80f) {
        ai->block = true;
        ai->decision_timer = rnd_range(ai, 0.4f, 1.0f);
    } else {
        ai->decision_timer = rnd_range(ai, 0.2f, 0.7f);
    }
}

void ai_update_player(ai_t* ais, int self, float dt) {
    // only keeps track of whether the player is available for a fight
    ai_t* ai = &ais[self];
    ai->timer -= dt;
    if (ai->state == AI_FIGHT) {
        const ai_t* opponent = &ais[ai->target];
        if (opponent->state != AI_FIGHT || opponent->target != self) { set_state(ai, AI_PERFORM, 4.0f); }
    } else if (ai->state != AI_IDLE && ai->timer <= 0) {
        set_state(ai, AI_IDLE, 0);
    }
}

void ai_update(ai_t* ais, const knight_t* knights, int num, int self, knight_input_t* in, float dt) {
    ai_t* ai = &ais[self];
    const knight_t* k = &knights[self];
    *in = (knight_input_t){ 0 };
    if (k->action == ACTION_FALL) {
        // take a break after getting up
        set_state(ai, AI_IDLE, rnd_range(ai, 0.5f, 2.0f));
        return;
    }
    ai->timer -= dt;
    switch (ai->state) {
        case AI_IDLE:
            if (ai->timer <= 0) {
                const float what = rnd(ai);
                if (what < 0.50f && find_opponent(ais, knights, num, self)) { break; }
                if (what < 0.86f) {
                    const float a = 2.0f * PI * rnd(ai), r = WANDER_RADIUS * sqrtf(rnd(ai));
                    set_state(ai, AI_WANDER, 6.0f);
                    ai->goal = add3(ai->home, v3(cosf(a) * r, 0, sinf(a) * r));
                } else if (what < 0.90f) {
                    set_state(ai, AI_PERFORM, 1.0f);
                    in->jump = true;
                } else if (what < 0.94f) {
                    set_state(ai, AI_PERFORM, 2.2f);
                    in->cheer = true;
                } else {
                    set_state(ai, AI_PERFORM, 6.9f);
                    in->dance = true;
                }
            }
            break;
        case AI_WANDER:
            walk_to(k, ai->goal, 3.0f, in);
            if (ai->timer <= 0 || len3(sub3(ai->goal, k->pos)) < 0.3f) { set_state(ai, AI_IDLE, rnd_range(ai, 0.5f, 3.5f)); }
            break;
        case AI_PERFORM:
            if (ai->timer <= 0) {
                in->dance = k->action == ACTION_DANCE;      // stops dancing
                set_state(ai, AI_IDLE, rnd_range(ai, 0.5f, 2.0f));
            }
            break;
        case AI_FIGHT:
            fight(ai, k, &knights[ai->target], in, dt);
            if (ai->state == AI_FIGHT && ai->timer <= 0) { set_state(ai, AI_IDLE, rnd_range(ai, 1.0f, 3.0f)); }
            break;
    }
}
