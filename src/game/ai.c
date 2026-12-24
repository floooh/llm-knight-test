// LLM maintained
#include "game/ai.h"

#define WANDER_RADIUS (12.0f)
#define AVOID_DISTANCE (2.2f)
#define SEARCH_RADIUS (8.0f)
#define ATTACK_DISTANCE (1.35f)

static void set_state(ai_t* ai, ai_state_t state, float time) {
    ai->state = state;
    ai->timer = time;
    ai->decision_timer = 0;
    ai->combo = 0;
    ai->num_moves = 0;
    ai->block = false;
}

void ai_init(ai_t* ai, vec3_t home, uint32_t seed) {
    *ai = (ai_t){ .home = home, .rng = rng_init(0x2545F491 ^ (seed * 0x9E3779B1)) };
    set_state(ai, AI_IDLE, 4.0f * rng_float(&ai->rng));
}

void ai_provoke(ai_t* ai, int attacker) {
    if (ai->state != AI_FIGHT) {
        set_state(ai, AI_FIGHT, 12.0f);
        ai->target = attacker;
    }
}

static vec3_t direction(const character_t* from, const character_t* to) {
    return vec3(to->pos.x - from->pos.x, 0, to->pos.z - from->pos.z);
}

// both characters agree to fight each other
static bool find_opponent(ai_t* ais, const character_t* characters, int num, int self) {
    int best = -1;
    float best_dist = SEARCH_RADIUS;
    for (int i = 0; i < num; i++) {
        if (i == self || ais[i].state > AI_WANDER || characters[i].action == ACTION_FALL) {
            continue;
        }
        const float dist = vm_length(direction(&characters[self], &characters[i]));
        if (dist < best_dist) {
            best = i;
            best_dist = dist;
        }
    }
    if (best < 0) {
        return false;
    }
    const float time = rng_range(&ais[self].rng, 6.0f, 12.0f);
    set_state(&ais[self], AI_FIGHT, time);
    set_state(&ais[best], AI_FIGHT, time);
    ais[self].target = best;
    ais[best].target = self;
    return true;
}

// Looks for somebody who is in the way, and returns the angle for walking around them.
static float find_way_around(const character_t* characters, int num, int self, vec3_t dir) {
    float best = AVOID_DISTANCE, angle = 0;
    for (int i = 0; i < num; i++) {
        const vec3_t d = direction(&characters[self], &characters[i]);
        const float ahead = vm_dot(d, dir), side = d.x * dir.z - d.z * dir.x;
        if (i == self || ahead <= 0 || ahead >= best || fabsf(side) > 1.1f) {
            continue;
        }
        best = ahead;
        // when it's a tie, everybody goes to the same side
        angle = (side > -0.1f ? -1.0f : 1.0f) * vm_lerp(1.2f, 0.4f, ahead / AVOID_DISTANCE);
    }
    return angle;
}

static void start_moves(ai_t* ai) {
    set_state(ai, AI_PERFORM, 0);
    ai->num_moves = 1 + (int)(rng_float(&ai->rng) * 3.0f);
}

// one of the animations, just for fun
static void random_move(ai_t* ai, character_input_t* in) {
    const float what = rng_float(&ai->rng);
    ai->num_moves--;
    ai->combo = 0;
    ai->block = false;
    if (what < 0.30f) {
        ai->combo = 1 + (int)(rng_float(&ai->rng) * 3.0f);
        ai->decision_timer = 0;
        ai->timer = 0.5f * (float)ai->combo + (ai->combo == 3 ? 0.9f : 0.3f);
    } else if (what < 0.48f) {
        in->spin = true;
        ai->timer = 1.6f;
    } else if (what < 0.66f) {
        in->jump = true;
        ai->timer = 1.0f;
    } else if (what < 0.80f) {
        in->cheer = true;
        ai->timer = 2.2f;
    } else if (what < 0.92f) {
        in->dance = true;
        ai->timer = rng_range(&ai->rng, 3.5f, 7.0f);
    } else {
        ai->block = true;
        ai->timer = rng_range(&ai->rng, 0.6f, 1.4f);
    }
}

static void walk_to(const character_t* c, vec3_t goal, float run_dist, character_input_t* in) {
    const vec3_t d = vec3(goal.x - c->pos.x, 0, goal.z - c->pos.z);
    in->move = vm_normalize(d);
    in->run = vm_length(d) > run_dist;
}

static void fight(ai_t* ai, const character_t* c, const character_t* opponent, character_input_t* in, float dt) {
    const vec3_t d = direction(c, opponent);
    const float dist = vm_length(d);
    in->face = true;
    in->face_yaw = atan2f(d.x, d.z);
    if (opponent->action == ACTION_FALL) {
        // won!
        set_state(ai, AI_PERFORM, 2.2f);
        in->cheer = !character_is_attacking(c);
        return;
    }
    if (dist > ATTACK_DISTANCE) {
        ai->block = false;
        ai->combo = 0;
        ai->decision_timer = 0.25f * rng_float(&ai->rng);
        if (!character_is_attacking(c)) {
            walk_to(c, opponent->pos, 2.5f, in);
        }
        return;
    }
    // sometimes react to an attack with a block
    const bool attacked = character_is_attacking(opponent);
    if (attacked && !ai->saw_attack && !character_is_attacking(c) && rng_float(&ai->rng) < 0.6f) {
        ai->block = true;
        ai->decision_timer = rng_range(&ai->rng, 0.5f, 1.1f);
    }
    ai->saw_attack = attacked;
    in->block = ai->block;
    ai->decision_timer -= dt;
    if (ai->decision_timer > 0) {
        return;
    }
    ai->block = false;
    in->block = false;
    if (ai->combo > 0) {
        ai->combo--;
        in->attack = true;
        ai->decision_timer = ai->combo > 0 ? 0.4f : rng_range(&ai->rng, 0.9f, 1.8f);
        return;
    }
    const float what = rng_float(&ai->rng);
    if (what < 0.55f) {
        ai->combo = rng_float(&ai->rng) < 0.35f ? 3 : (rng_float(&ai->rng) < 0.5f ? 2 : 1);
    } else if (what < 0.63f) {
        in->spin = true;
        ai->decision_timer = 1.8f;
    } else if (what < 0.80f) {
        ai->block = true;
        ai->decision_timer = rng_range(&ai->rng, 0.4f, 1.0f);
    } else {
        ai->decision_timer = rng_range(&ai->rng, 0.2f, 0.7f);
    }
}

void ai_update_player(ai_t* ais, int self, float dt) {
    // only keeps track of whether the player is available for a fight
    ai_t* ai = &ais[self];
    ai->timer -= dt;
    if (ai->state == AI_FIGHT) {
        const ai_t* opponent = &ais[ai->target];
        if (opponent->state != AI_FIGHT || opponent->target != self) {
            set_state(ai, AI_PERFORM, 4.0f);
        }
    } else if (ai->state != AI_IDLE && ai->timer <= 0) {
        set_state(ai, AI_IDLE, 0);
    }
}

void ai_update(ai_t* ais, const character_t* characters, int num, int self, character_input_t* in, float dt) {
    ai_t* ai = &ais[self];
    const character_t* c = &characters[self];
    *in = (character_input_t){ 0 };
    if (c->action == ACTION_FALL) {
        // take a break after getting up
        set_state(ai, AI_IDLE, rng_range(&ai->rng, 0.5f, 2.0f));
        return;
    }
    ai->timer -= dt;
    switch (ai->state) {
        case AI_IDLE:
            if (ai->timer <= 0) {
                const float what = rng_float(&ai->rng);
                if (what < 0.02f && find_opponent(ais, characters, num, self)) {
                    break;
                }
                if (what < 0.70f) {
                    const float a = 2.0f * VECMATH_PI * rng_float(&ai->rng);
                    const float r = WANDER_RADIUS * sqrtf(rng_float(&ai->rng));
                    set_state(ai, AI_WANDER, 12.0f);
                    ai->goal = vm_add(ai->home, vec3(cosf(a) * r, 0, sinf(a) * r));
                    ai->goal = vm_mul(
                        ai->goal,
                        fminf(1.0f, (c->max_radius - 1.0f) / fmaxf(vm_length(ai->goal), 0.001f))
                    );
                    ai->run = rng_float(&ai->rng) < 0.45f;
                    ai->decision_timer = rng_range(&ai->rng, 0.8f, 3.0f);
                } else {
                    start_moves(ai);
                }
            }
            break;
        case AI_WANDER: {
            walk_to(c, ai->goal, ai->run ? 1.0f : 100.0f, in);
            ai->avoid_timer -= dt;
            if (ai->avoid_timer <= 0) {
                ai->avoid_timer = rng_range(&ai->rng, 0.10f, 0.20f);
                ai->avoid = find_way_around(characters, num, self, in->move);
            }
            const float sa = sinf(ai->avoid), ca = cosf(ai->avoid);
            in->move = vec3(in->move.x * ca + in->move.z * sa, 0, in->move.z * ca - in->move.x * sa);
            // sometimes jump or swing the weapon on the way
            ai->decision_timer -= dt;
            if (ai->decision_timer <= 0) {
                ai->decision_timer = rng_range(&ai->rng, 1.0f, 4.0f);
                const float what = rng_float(&ai->rng);
                in->jump = what < 0.30f;
                in->attack = what > 0.75f;
            }
            if (ai->timer <= 0 || vm_length(vm_sub(ai->goal, c->pos)) < 0.5f) {
                if (rng_float(&ai->rng) < 0.55f) {
                    start_moves(ai);
                } else {
                    set_state(ai, AI_IDLE, rng_range(&ai->rng, 0.1f, 1.5f));
                }
            }
            break;
        }
        case AI_PERFORM:
            if (ai->timer <= 0) {
                if (c->action == ACTION_DANCE) {
                    in->dance = true;       // stops dancing
                    ai->timer = 0.3f;
                } else if (ai->num_moves > 0) {
                    random_move(ai, in);
                } else {
                    set_state(ai, AI_IDLE, rng_range(&ai->rng, 0.1f, 1.0f));
                    break;
                }
            }
            in->block = ai->block;
            ai->decision_timer -= dt;
            if (ai->combo > 0 && ai->decision_timer <= 0) {
                in->attack = true;
                ai->combo--;
                ai->decision_timer = 0.4f;
            }
            break;
        case AI_FIGHT:
            fight(ai, c, &characters[ai->target], in, dt);
            if (ai->state == AI_FIGHT && ai->timer <= 0) {
                set_state(ai, AI_IDLE, rng_range(&ai->rng, 1.0f, 3.0f));
            }
            break;
    }
}
