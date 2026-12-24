// LLM maintained
#include <string.h>
#include "character/character.h"

static const vec3_t v_zero = { 0, 0, 0 };

void character_type_init(const character_type_t* type) {
    memcpy(type->params, type->params_desc->defaults, type->params_desc->size);
    character_update_shape(type);
    type->init_clips();
}

void character_update_shape(const character_type_t* type) {
    *type->shape = shape_compute(type->sizes, type->rest);
}

void character_randomize_items(const character_type_t* type, look_t* look, rng_t* rng) {
    for (int i = 0; i < MAX_SLOTS; i++) {
        look->items[i] = (int)(rng_float(rng) * (float)type->slots[i].num_items);
    }
}

//=== skeleton ================================================================
static void solve_shoulder_armour(mat44_t* f) {
    const vec3_t chest_y = vec4_xyz(f[BONE_CHEST].y), chest_z = vec4_xyz(f[BONE_CHEST].z);
    for (int side = 0; side < 2; side++) {
        // it follows the arm partway without its twist
        const vec3_t shoulder = vec4_xyz(f[BONE_ARM + side].w), elbow = vec4_xyz(f[BONE_FOREARM + side].w);
        const vec3_t upper_arm_dir = vm_normalize(vm_sub(shoulder, elbow));
        f[BONE_SHOULDER_ARMOUR + side] = frame_yz44(vm_lerp(chest_y, upper_arm_dir, 0.38f), chest_z, shoulder);
    }
}

// the weapon in the right hand, its edge follows the forearm
static void solve_weapon(mat44_t* f, const pose_t* p) {
    const vec3_t hand = vec4_xyz(f[BONE_HAND_R].w);
    const vec3_t fore_dir = vm_normalize(vm_sub(hand, vec4_xyz(f[BONE_FOREARM_R].w)));
    const vec3_t blade = vm_normalize(vec3_transform_normal(p->aim_r, f[BONE_CHEST]));
    f[BONE_HAND_R] = frame_yz44(blade, mad3(fore_dir, blade, -0.2f), mad3(hand, fore_dir, 0.03f));
}

// all directly animated bones
static void solve_frames(character_t* c) {
    pose_t pose = shape_adapt_pose(c->type->shape, c->type->rest, &c->pose);
    if (c->type->clearance) {
        clearance_apply(c->type->clearance, c->type->shape, c->type->rest, &pose);
    }
    pose.eye_open *= c->blink_timer < 0.14f ? fabsf(c->blink_timer / 0.07f - 1.0f) : 1.0f;
    mat44_t f[NUM_BONES];
    skeleton_solve(f, &c->type->shape->joints, &pose);
    solve_shoulder_armour(f);
    solve_weapon(f, &pose);
    c->type->solve_props(f, &pose);
    const mat44_t transform = skeleton_transform(&pose, c->pos, c->yaw);
    for (int i = BONE_HIPS; i < BONE_TAIL; i++) {
        c->frames[i] = vm_mul(f[i], transform);
    }
}

static void solve_skin(character_t* c) {
    const shape_t* shape = c->type->shape;
    skeleton_skin_body(c->skin, c->frames, &shape->joints);
    for (int side = 0; side < 2; side++) {
        const int bone = BONE_SHOULDER_ARMOUR + side;
        c->skin[bone] = skeleton_skin_bone(&c->frames[bone], mirror_x(shape->joints.arm, side));
    }
    c->skin[BONE_PROP] = skeleton_skin_bone(&c->frames[BONE_PROP], v_zero);
    for (int i = 0; i < NUM_TAIL; i++) {
        c->skin[BONE_TAIL + i] = skeleton_skin_bone(&c->frames[BONE_TAIL + i], shape->tail[i]);
    }
    for (int i = 0; i < NUM_PUFFS; i++) {
        const float t = c->puffs[i].life > 0 ? c->puffs[i].age / c->puffs[i].life : 1.0f;
        const float s = t < 1.0f
            ? c->puffs[i].size * vm_smoothstep(-0.1f, 0.25f, t) * (1.0f - vm_smoothstep(0.35f, 1.0f, t))
            : 0.0f;
        c->skin[BONE_PUFF + i] = vm_mul(mat44_scaling(s, s, s), trans44(c->puffs[i].p));
    }
}

//=== secondary motion ========================================================
static void update_tail(character_t* c, float dt) {
    const tail_physics_t* physics = &c->type->tail;
    const vec3_t* rest = c->type->shape->tail;
    const vec3_t head_joint = c->type->shape->joints.head;
    const mat44_t head = c->frames[BONE_HEAD];
    const vec3_t up = vm_normalize(vec4_xyz(head.y));
    const float min_height = rest[NUM_TAIL].y - head_joint.y;    // the tip is the lowest point
    for (int i = 0; i <= NUM_TAIL; i++) {
        const vec3_t goal = vec3_transform_coord(vm_sub(rest[i], head_joint), head);
        vec3_t* p = &c->tail.p[i];
        vec3_t* v = &c->tail.v[i];
        if (i == 0 || !c->sim_valid) {
            *p = goal;
            *v = v_zero;
            continue;
        }
        const float t = (float)i / NUM_TAIL;
        const float stiffness = vm_lerp(physics->stiffness[0], physics->stiffness[1], t);
        const float damping = vm_lerp(physics->damping[0], physics->damping[1], t);
        const vec3_t to_goal = vm_sub(goal, *p);
        const vec3_t acc = vm_sub(vm_mul(to_goal, stiffness), vm_mul(*v, damping));
        *v = mad3(*v, acc, dt);
        vec3_t np = mad3(*p, *v, dt);
        // keep the segment length, and don't dip into the head
        const float len = vm_length(vm_sub(rest[i], rest[i-1]));
        const float max_offset = 0.55f * vm_length(vm_sub(rest[i], rest[0]));
        for (int iter = 0; iter < 2; iter++) {
            // don't fold up when the character gets hit
            const vec3_t offset = vm_sub(np, goal);
            np = mad3(goal, offset, fminf(1.0f, max_offset / fmaxf(vm_length(offset), 0.001f)));
            const float height = vm_dot(vm_sub(np, vec4_xyz(head.w)), up);
            np = mad3(np, up, fmaxf(min_height - height, 0.0f));
            np = mad3(c->tail.p[i-1], vm_normalize(vm_sub(np, c->tail.p[i-1])), len);
        }
        *v = vm_mul(vm_sub(np, *p), 1.0f / dt);
        *p = np;
    }
}

static void solve_tail_bones(character_t* c) {
    const vec3_t* rest_pos = c->type->shape->tail;
    for (int i = 0; i < NUM_TAIL; i++) {
        // the rest frame of each segment doesn't line up with the bone axes, so map one segment frame to the other
        const vec3_t x_rest = vec3(1, 0, 0), x_cur = vec4_xyz(c->frames[BONE_HEAD].x);
        const mat44_t rest = frame_yz44(
            vm_sub(rest_pos[i+1], rest_pos[i]),
            vm_cross(x_rest, vm_sub(rest_pos[i+1], rest_pos[i])), v_zero
        );
        const vec3_t d = vm_sub(c->tail.p[i+1], c->tail.p[i]);
        const mat44_t cur = frame_yz44(d, vm_cross(x_cur, d), v_zero);
        c->frames[BONE_TAIL + i] = vm_mul(vm_mul(mat44_transpose(rest), cur), trans44(c->tail.p[i]));
    }
}

static void emit_puffs(character_t* c, vec3_t p, int num, float speed, float size) {
    for (int i = 0; i < num; i++) {
        const float a = 2.0f * VECMATH_PI * ((float)i + rng_float(&c->rng)) / (float)num;
        const int n = c->next_puff;
        c->next_puff = (n + 1) % NUM_PUFFS;
        const float s = speed * (0.7f + 0.6f * rng_float(&c->rng));
        c->puffs[n].p = vm_add(p, vec3(cosf(a) * 0.05f, 0.04f, sinf(a) * 0.05f));
        c->puffs[n].v = vec3(cosf(a) * s, 0.35f + 0.4f * rng_float(&c->rng), sinf(a) * s);
        c->puffs[n].age = 0;
        c->puffs[n].life = 0.40f + 0.25f * rng_float(&c->rng);
        c->puffs[n].size = size * (0.7f + 0.6f * rng_float(&c->rng));
    }
}

static void update_trail(character_t* c, float dt) {
    memmove(&c->trail[1], &c->trail[0], sizeof(c->trail[0]) * (TRAIL_SAMPLES - 1));
    const mat44_t hand = c->frames[BONE_HAND_R];
    const deform_t* weapon = &c->type->shape->weapon;
    const vec3_t tip = vec3_transform_coord(deform_point(weapon, vec3(0, c->type->trail_to, 0)), hand);
    // only visible when the blade is fast relative to the body
    const vec3_t tip_move = vm_sub(vm_sub(tip, c->prev_tip), vm_mul(c->vel, dt));
    const float speed = c->sim_valid ? vm_length(tip_move) / dt : 0.0f;
    c->prev_tip = tip;
    c->trail[0].base = vec3_transform_coord(deform_point(weapon, vec3(0, c->type->trail_from, 0)), hand);
    c->trail[0].tip = tip;
    c->trail[0].alpha = character_is_attacking(c) ? vm_smoothstep(4.0f, 9.0f, speed) : 0.0f;
}

//=== game logic ==============================================================
static void set_action(character_t* c, action_t a) {
    const float duration = a == ACTION_NONE ? c->type->clips[c->action].blend_out : c->type->clips[a].blend_in;
    crossfade_start(&c->fade, &c->pose, duration);
    c->action = a;
    c->action_time = 0;
    c->combo_queued = false;
}

void character_init(character_t* c, const character_type_t* type, vec3_t pos, float yaw, uint32_t seed) {
    const pose_t pose = type->idle_pose(0);
    *c = (character_t){
        .type = type,
        .pos = pos,
        .yaw = yaw,
        .rng = rng_init(0x87654321 ^ (seed * 0x9E3779B1)),
        .blink_timer = 2.0f,
        .time = (float)(seed % 97),
        .max_radius = 5.8f,
        .pose = pose,
        .fade = { .from = pose, .time = 1.0f, .duration = 1.0f },
    };
}

bool character_is_attacking(const character_t* c) {
    return c->action >= ACTION_SLASH && c->action <= ACTION_SPIN;
}

bool character_hit(character_t* c, vec3_t from, float strength) {
    if (c->action == ACTION_FALL) {
        return false;
    }
    const vec3_t d = vec3(from.x - c->pos.x, 0, from.z - c->pos.z), dir = vm_normalize(d);
    const bool in_front = dir.x * sinf(c->yaw) + dir.z * cosf(c->yaw) > 0.2f;
    const bool blocked = c->action == ACTION_BLOCK && in_front;
    const float push = blocked ? 1.0f + 0.5f * strength : 1.8f + 0.7f * strength;
    c->vel.x = -dir.x * push;
    c->vel.z = -dir.z * push;
    emit_puffs(c, vm_add(c->pos, vec3(dir.x * 0.4f, 0.75f, dir.z * 0.4f)), blocked ? 3 : 5, 1.0f, 0.06f);
    if (blocked) {
        return false;
    }
    c->hits += (int)strength;
    if (c->hits >= 3 || c->action == ACTION_AIR) {
        c->hits = 0;
        // always falls backwards
        if (in_front) {
            c->yaw = atan2f(dir.x, dir.z);
        }
        c->pos.y = 0;
        c->vel.y = 0;
        set_action(c, ACTION_FALL);
    } else {
        set_action(c, ACTION_HIT);
    }
    return true;
}

const char* character_state_name(const character_t* c) {
    if (c->action != ACTION_NONE) {
        return c->type->clips[c->action].name;
    }
    const float speed = sqrtf(c->vel.x * c->vel.x + c->vel.z * c->vel.z);
    return speed < 0.15f ? "idle" : (speed < 1.8f ? "walk" : "run");
}

static void update_actions(character_t* c, const character_input_t* in, float dt) {
    c->strike = 0;
    const float prev_time = c->action_time;
    c->action_time += dt;
    const clip_t* clip = &c->type->clips[c->action];
    const bool airborne = c->action == ACTION_AIR || c->action == ACTION_CROUCH;
    const bool interruptible = c->action == ACTION_NONE
        || c->action == ACTION_DANCE
        || c->action == ACTION_BLOCK
        || c->action == ACTION_LAND
        || c->action == ACTION_CHEER;

    for (int i = 0; i < MAX_STRIKES; i++) {
        const float time = clip->strikes[i].time;
        if (clip->strikes[i].strength > 0 && prev_time < time && c->action_time >= time) {
            c->strike = clip->strikes[i].strength;
            if (clip->impact > 0) {
                const vec3_t hit = vm_add(c->pos, vec3(sinf(c->yaw) * 0.7f, 0, cosf(c->yaw) * 0.7f));
                emit_puffs(c, hit, 9, 1.8f * clip->impact, 0.13f * clip->impact);
                c->shake = clip->impact;
            }
        }
    }
    if (airborne) {
        if (c->action == ACTION_CROUCH && c->action_time >= clip->duration) {
            c->vel.y = c->type->movement.jump_speed;
            emit_puffs(c, c->pos, 5, 0.9f, 0.08f);
            set_action(c, ACTION_AIR);
        } else if (c->action == ACTION_AIR && c->pos.y <= 0 && c->vel.y <= 0) {
            emit_puffs(c, c->pos, 7, 1.3f, 0.10f);
            c->shake = fmaxf(c->shake, 0.25f);
            set_action(c, ACTION_LAND);
        }
        return;
    }
    if (in->attack && (c->action == ACTION_SLASH || c->action == ACTION_BACKHAND)) {
        c->combo_queued = true;
    }
    if (c->combo_queued && c->action_time >= clip->combo_time) {
        set_action(c, c->action == ACTION_SLASH ? ACTION_BACKHAND : ACTION_SMASH);
        return;
    }
    if (interruptible) {
        if (in->jump) {
            set_action(c, ACTION_CROUCH);
            return;
        }
        if (in->attack) {
            set_action(c, ACTION_SLASH);
            return;
        }
        if (in->spin) {
            set_action(c, ACTION_SPIN);
            return;
        }
        if (in->cheer) {
            set_action(c, ACTION_CHEER);
            return;
        }
        if (in->dance) {
            set_action(c, c->action == ACTION_DANCE ? ACTION_NONE : ACTION_DANCE);
            return;
        }
        if (in->block && c->action != ACTION_BLOCK) {
            set_action(c, ACTION_BLOCK);
            return;
        }
        if (!in->block && c->action == ACTION_BLOCK) {
            set_action(c, ACTION_NONE);
            return;
        }
        if (c->action == ACTION_DANCE && vm_length(in->move) > 0.1f) {
            set_action(c, ACTION_NONE);
            return;
        }
    }
    if (clip->num_keys > 0 && c->action_time >= clip->duration) {
        set_action(c, ACTION_NONE);
    }
}

static void update_movement(character_t* c, const character_input_t* in, float dt) {
    const movement_t* m = &c->type->movement;
    const clip_t* clip = &c->type->clips[c->action];
    float max_speed = in->run ? m->run_speed : m->walk_speed;
    switch (c->action) {
        case ACTION_SLASH:
        case ACTION_BACKHAND:
            max_speed = c->action_time < clip->legs_free ? 0.0f : max_speed * 0.5f;
            break;
        case ACTION_SMASH:
        case ACTION_CHEER:
        case ACTION_SPIN:
        case ACTION_HIT:
        case ACTION_FALL: max_speed = 0.0f; break;
        case ACTION_BLOCK: max_speed = m->walk_speed * 0.8f; break;
        default: break;
    }
    const float stick = fminf(vm_length(in->move), 1.0f);
    vec3_t target = vm_mul(vm_normalize(in->move), stick * max_speed);
    float rate = dampf(c->action == ACTION_AIR ? 1.5f : m->acceleration, dt);
    if (clip->dash.speed > 0 && c->action_time >= clip->dash.start && c->action_time < clip->dash.end) {
        target = vm_mul(vec3(sinf(c->yaw), 0, cosf(c->yaw)), clip->dash.speed);
        rate = dampf(30.0f, dt);
    }
    c->vel.x = vm_lerp(c->vel.x, target.x, rate);
    c->vel.z = vm_lerp(c->vel.z, target.z, rate);
    if (c->action == ACTION_AIR) {
        c->vel.y -= m->gravity * dt;
    }
    c->pos = mad3(c->pos, c->vel, dt);
    if (c->pos.y < 0) {
        c->pos.y = 0;
    }
    if (c->action != ACTION_AIR && c->action != ACTION_CROUCH) {
        c->vel.y = 0;
        c->pos.y = 0;
    }
    const float r = sqrtf(c->pos.x * c->pos.x + c->pos.z * c->pos.z);
    if (r > c->max_radius) {
        c->pos.x *= c->max_radius / r;
        c->pos.z *= c->max_radius / r;
    }

    float want_yaw = c->yaw;
    if (stick * max_speed > 0.05f) {
        want_yaw = atan2f(in->move.x, in->move.z);
    } else if (in->face) {
        want_yaw = in->face_yaw;
    }
    const float turn = wrap_angle(want_yaw - c->yaw) * dampf(m->turn_rate, dt);
    c->yaw = wrap_angle(c->yaw + turn);
    c->yaw_vel = vm_lerp(c->yaw_vel, turn / dt, dampf(8.0f, dt));
}

static void update_pose(character_t* c, float dt) {
    const float speed = sqrtf(c->vel.x * c->vel.x + c->vel.z * c->vel.z);
    const bool step = gait_update(&c->gait, &c->type->gait, speed, dt);
    const float moving = c->gait.moving, run = c->gait.run;
    if (step && run > 0.6f && c->action != ACTION_AIR) {
        emit_puffs(c, c->pos, 1, 0.3f, 0.07f);
    }
    const pose_t idle = c->type->idle_pose(c->time);
    pose_t walk = c->type->gait_pose(&c->gait);
    walk.hips_rot.z -= vm_clamp(c->yaw_vel * c->type->movement.lean, -0.25f, 0.25f) * run;     // lean into turns
    walk.head_rot.y += vm_clamp(c->yaw_vel * 0.08f, -0.4f, 0.4f);
    const pose_t base = pose_mix(&idle, &walk, moving);

    pose_t target = base;
    if (c->action != ACTION_NONE) {
        // let the legs keep on walking below an upper body action
        const float legs_free = c->type->clips[c->action].legs_free;
        const float legs = moving * vm_smoothstep(legs_free - 0.1f, legs_free, c->action_time);
        const pose_t action = c->type->action_pose(c);
        target = pose_mix_legs(&action, &base, legs);
    }
    c->pose = crossfade_update(&c->fade, &target, dt);
}

void character_update(character_t* c, const character_input_t* in, float dt) {
    c->time += dt;
    c->blink_timer -= dt;
    if (c->blink_timer < 0) {
        c->blink_timer = rng_float(&c->rng) < 0.2f ? 0.25f : 1.5f + 3.0f * rng_float(&c->rng);
    }
    c->shake *= 1.0f - dampf(7.0f, dt);

    update_actions(c, in, dt);
    update_movement(c, in, dt);
    update_pose(c, dt);

    solve_frames(c);
    // the springs of the tail are stiff and need smaller steps
    const int num_steps = (int)ceilf(dt * 240.0f - 0.01f);
    for (int i = 0; i < num_steps; i++) {
        update_tail(c, dt / (float)num_steps);
    }
    update_trail(c, dt);
    c->sim_valid = true;
    for (int i = 0; i < NUM_PUFFS; i++) {
        c->puffs[i].age += dt;
        c->puffs[i].v = vm_mul(c->puffs[i].v, 1.0f - dampf(4.0f, dt));
        c->puffs[i].p = mad3(c->puffs[i].p, c->puffs[i].v, dt);
    }
    solve_tail_bones(c);
    solve_skin(c);
}
