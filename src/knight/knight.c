// LLM maintained
#include <string.h>
#include "knight/knight.h"
#include "knight/knight_moves.h"
#include "knight/knight_params.h"

#define WALK_SPEED (1.0f)
#define RUN_SPEED (2.9f)
#define GRAVITY (11.0f)
#define JUMP_SPEED (4.1f)

static const vec3_t v_zero = { 0, 0, 0 };

//=== skeleton ================================================================
// the armour and the things in the hands follow the arms
static void solve_armour(mat44_t* f, const pose_t* p) {
    const float hand_size = knight_shape()->hand.scale.x;
    const vec3_t chest_y = vec4_xyz(f[BONE_CHEST].y), chest_z = vec4_xyz(f[BONE_CHEST].z);
    for (int side = 0; side < 2; side++) {
        // the shoulder armour follows the arm partway without its twist
        const vec3_t shoulder = vec4_xyz(f[BONE_ARM + side].w), elbow = vec4_xyz(f[BONE_FOREARM + side].w);
        const vec3_t upper_arm_dir = vm_normalize(vm_sub(shoulder, elbow));
        f[BONE_PAULDRON + side] = frame_yz44(vm_lerp(chest_y, upper_arm_dir, 0.38f), chest_z, shoulder);
    }
    const vec3_t hand_l = vec4_xyz(f[BONE_HAND].w);
    const vec3_t n = vm_normalize(vec3_transform_normal(p->aim_l, f[BONE_CHEST]));
    const vec3_t up = vec3(0, 1, 0);
    const vec3_t y = vm_normalize(mad3(up, n, -vm_dot(up, n)));
    f[BONE_HAND] = frame44(vm_cross(y, n), y, n, hand_l);
    f[BONE_SHIELD] = frame44(vm_cross(y, n), y, n, mad3(hand_l, n, 0.07f * hand_size));
    // the edge of the blade follows the forearm
    const vec3_t hand_r = vec4_xyz(f[BONE_HAND_R].w);
    const vec3_t fore_dir = vm_normalize(vm_sub(hand_r, vec4_xyz(f[BONE_FOREARM_R].w)));
    const vec3_t blade = vm_normalize(vec3_transform_normal(p->aim_r, f[BONE_CHEST]));
    f[BONE_HAND_R] = frame_yz44(blade, mad3(fore_dir, blade, -0.2f), mad3(hand_r, fore_dir, 0.03f));
}

// the poses are made for the default proportions
static vec3_t adapt_hand(vec3_t hand, int side) {
    const knight_shape_t* s = knight_shape();
    const joints_t* def = &knight_default_joints;
    const vec3_t shoulder = mirror_x(vm_sub(def->arm, def->chest), side);
    const vec3_t reach = vm_mul(vm_sub(hand, shoulder), s->arm.scale.y - 1.0f);
    return vm_add(vm_add(hand, mirror_x(s->shoulder_offset, side)), reach);
}

static pose_t adapt_pose(const pose_t* p) {
    const knight_shape_t* s = knight_shape();
    pose_t res = *p;
    res.hips.y *= s->hips_height;
    res.hand_l = adapt_hand(p->hand_l, 0);
    res.hand_r = adapt_hand(p->hand_r, 1);
    res.look_x *= s->head.scale.x;
    res.look_y *= s->head.scale.y;
    return res;
}

// all directly animated bones
static void solve_frames(knight_t* k) {
    pose_t pose = adapt_pose(&k->pose);
    pose.eye_open *= k->blink_timer < 0.14f ? fabsf(k->blink_timer / 0.07f - 1.0f) : 1.0f;
    mat44_t f[NUM_BONES];
    skeleton_solve(f, &knight_shape()->joints, &pose);
    solve_armour(f, &pose);
    const mat44_t transform = skeleton_transform(&pose, k->pos, k->yaw);
    for (int i = BONE_HIPS; i < BONE_PLUME; i++) {
        k->frames[i] = vm_mul(f[i], transform);
    }
}

static void solve_skin(knight_t* k) {
    const knight_shape_t* shape = knight_shape();
    skeleton_skin_body(k->skin, k->frames, &shape->joints);
    for (int side = 0; side < 2; side++) {
        const int bone = BONE_PAULDRON + side;
        k->skin[bone] = skeleton_skin_bone(&k->frames[bone], mirror_x(shape->joints.arm, side));
    }
    k->skin[BONE_SHIELD] = skeleton_skin_bone(&k->frames[BONE_SHIELD], v_zero);
    for (int i = 0; i < NUM_PLUME; i++) {
        k->skin[BONE_PLUME + i] = skeleton_skin_bone(&k->frames[BONE_PLUME + i], shape->plume[i]);
    }
    for (int i = 0; i < NUM_PUFFS; i++) {
        const float t = k->puffs[i].life > 0 ? k->puffs[i].age / k->puffs[i].life : 1.0f;
        const float s = t < 1.0f
            ? k->puffs[i].size * vm_smoothstep(-0.1f, 0.25f, t) * (1.0f - vm_smoothstep(0.35f, 1.0f, t))
            : 0.0f;
        k->skin[BONE_PUFF + i] = vm_mul(mat44_scaling(s, s, s), trans44(k->puffs[i].p));
    }
}

//=== secondary motion ========================================================
static void update_plume(knight_t* k, float dt) {
    const vec3_t* rest = knight_shape()->plume;
    const vec3_t head_joint = knight_shape()->joints.head;
    const mat44_t head = k->frames[BONE_HEAD];
    const vec3_t up = vm_normalize(vec4_xyz(head.y));
    const float min_height = rest[NUM_PLUME].y - head_joint.y;    // the tip is the lowest point
    for (int i = 0; i <= NUM_PLUME; i++) {
        const vec3_t goal = vec3_transform_coord(vm_sub(rest[i], head_joint), head);
        vec3_t* p = &k->plume.p[i];
        vec3_t* v = &k->plume.v[i];
        if (i == 0 || !k->sim_valid) {
            *p = goal;
            *v = v_zero;
            continue;
        }
        const float t = (float)i / NUM_PLUME;
        const float stiffness = vm_lerp(1500.0f, 420.0f, t), damping = vm_lerp(45.0f, 17.0f, t);
        const vec3_t to_goal = vm_sub(goal, *p);
        const vec3_t acc = vm_sub(vm_mul(to_goal, stiffness), vm_mul(*v, damping));
        *v = mad3(*v, acc, dt);
        vec3_t np = mad3(*p, *v, dt);
        // keep the segment length, and don't dip into the top of the helmet
        const float len = vm_length(vm_sub(rest[i], rest[i-1]));
        const float max_offset = 0.55f * vm_length(vm_sub(rest[i], rest[0]));
        for (int iter = 0; iter < 2; iter++) {
            // don't fold up when the knight gets hit
            const vec3_t offset = vm_sub(np, goal);
            np = mad3(goal, offset, fminf(1.0f, max_offset / fmaxf(vm_length(offset), 0.001f)));
            const float height = vm_dot(vm_sub(np, vec4_xyz(head.w)), up);
            np = mad3(np, up, fmaxf(min_height - height, 0.0f));
            np = mad3(k->plume.p[i-1], vm_normalize(vm_sub(np, k->plume.p[i-1])), len);
        }
        *v = vm_mul(vm_sub(np, *p), 1.0f / dt);
        *p = np;
    }
}

static void solve_plume_bones(knight_t* k) {
    const vec3_t* rest_pos = knight_shape()->plume;
    for (int i = 0; i < NUM_PLUME; i++) {
        // the rest frame of each segment doesn't line up with the bone axes, so map one segment frame to the other
        const vec3_t x_rest = vec3(1, 0, 0), x_cur = vec4_xyz(k->frames[BONE_HEAD].x);
        const mat44_t rest = frame_yz44(
            vm_sub(rest_pos[i+1], rest_pos[i]),
            vm_cross(x_rest, vm_sub(rest_pos[i+1], rest_pos[i])), v_zero
        );
        const vec3_t d = vm_sub(k->plume.p[i+1], k->plume.p[i]);
        const mat44_t cur = frame_yz44(d, vm_cross(x_cur, d), v_zero);
        k->frames[BONE_PLUME + i] = vm_mul(vm_mul(mat44_transpose(rest), cur), trans44(k->plume.p[i]));
    }
}

static void emit_puffs(knight_t* k, vec3_t p, int num, float speed, float size) {
    for (int i = 0; i < num; i++) {
        const float a = 2.0f * VECMATH_PI * ((float)i + rng_float(&k->rng)) / (float)num;
        const int n = k->next_puff;
        k->next_puff = (n + 1) % NUM_PUFFS;
        const float s = speed * (0.7f + 0.6f * rng_float(&k->rng));
        k->puffs[n].p = vm_add(p, vec3(cosf(a) * 0.05f, 0.04f, sinf(a) * 0.05f));
        k->puffs[n].v = vec3(cosf(a) * s, 0.35f + 0.4f * rng_float(&k->rng), sinf(a) * s);
        k->puffs[n].age = 0;
        k->puffs[n].life = 0.40f + 0.25f * rng_float(&k->rng);
        k->puffs[n].size = size * (0.7f + 0.6f * rng_float(&k->rng));
    }
}

static void update_trail(knight_t* k, float dt) {
    memmove(&k->trail[1], &k->trail[0], sizeof(k->trail[0]) * (TRAIL_SAMPLES - 1));
    const mat44_t hand = k->frames[BONE_HAND_R];
    const deform_t* weapon = &knight_shape()->weapon;
    const vec3_t tip = vec3_transform_coord(deform_point(weapon, vec3(0, 0.90f, 0)), hand);
    // only visible when the blade is fast relative to the body
    const vec3_t tip_move = vm_sub(vm_sub(tip, k->prev_tip), vm_mul(k->vel, dt));
    const float speed = k->sim_valid ? vm_length(tip_move) / dt : 0.0f;
    k->prev_tip = tip;
    const bool attack = k->action >= ACTION_SLASH && k->action <= ACTION_SPIN;
    k->trail[0].base = vec3_transform_coord(deform_point(weapon, vec3(0, 0.30f, 0)), hand);
    k->trail[0].tip = tip;
    k->trail[0].alpha = attack ? vm_smoothstep(4.0f, 9.0f, speed) : 0.0f;
}

//=== game logic ==============================================================
static void set_action(knight_t* k, action_t a) {
    const float duration = a == ACTION_NONE ? knight_clip(k->action)->blend_out : knight_clip(a)->blend_in;
    crossfade_start(&k->fade, &k->pose, duration);
    k->action = a;
    k->action_time = 0;
    k->combo_queued = false;
}

void knight_init(knight_t* k, vec3_t pos, float yaw, uint32_t seed) {
    knight_moves_init();
    const pose_t pose = knight_idle_pose(0);
    *k = (knight_t){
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

bool knight_hit(knight_t* k, vec3_t from, float strength) {
    if (k->action == ACTION_FALL) {
        return false;
    }
    const vec3_t d = vec3(from.x - k->pos.x, 0, from.z - k->pos.z), dir = vm_normalize(d);
    const bool in_front = dir.x * sinf(k->yaw) + dir.z * cosf(k->yaw) > 0.2f;
    const bool blocked = k->action == ACTION_BLOCK && in_front;
    const float push = blocked ? 1.0f + 0.5f * strength : 1.8f + 0.7f * strength;
    k->vel.x = -dir.x * push;
    k->vel.z = -dir.z * push;
    emit_puffs(k, vm_add(k->pos, vec3(dir.x * 0.4f, 0.75f, dir.z * 0.4f)), blocked ? 3 : 5, 1.0f, 0.06f);
    if (blocked) {
        return false;
    }
    k->hits += (int)strength;
    if (k->hits >= 3 || k->action == ACTION_AIR) {
        k->hits = 0;
        // always falls backwards
        if (in_front) {
            k->yaw = atan2f(dir.x, dir.z);
        }
        k->pos.y = 0;
        k->vel.y = 0;
        set_action(k, ACTION_FALL);
    } else {
        set_action(k, ACTION_HIT);
    }
    return true;
}

const char* knight_state_name(const knight_t* k) {
    if (k->action != ACTION_NONE) {
        return knight_clip(k->action)->name;
    }
    const float speed = sqrtf(k->vel.x * k->vel.x + k->vel.z * k->vel.z);
    return speed < 0.15f ? "idle" : (speed < 1.8f ? "walk" : "run");
}

static void update_actions(knight_t* k, const knight_input_t* in, float dt) {
    k->strike = 0;
    const float prev_time = k->action_time;
    k->action_time += dt;
    const clip_t* clip = knight_clip(k->action);
    const bool airborne = k->action == ACTION_AIR || k->action == ACTION_CROUCH;
    const bool interruptible = k->action == ACTION_NONE
        || k->action == ACTION_DANCE
        || k->action == ACTION_BLOCK
        || k->action == ACTION_LAND
        || k->action == ACTION_CHEER;

    if (k->action == ACTION_SMASH && prev_time < 0.62f && k->action_time >= 0.62f) {
        const vec3_t hit = vm_add(k->pos, vec3(sinf(k->yaw) * 0.7f, 0, cosf(k->yaw) * 0.7f));
        emit_puffs(k, hit, 9, 1.8f, 0.13f);
        k->shake = 1.0f;
    }
    // the moments when the weapon hits something
    static const struct { action_t action; float time, strength; } strikes[] = {
        { ACTION_SLASH, 0.26f, 1.0f }, { ACTION_BACKHAND, 0.23f, 1.0f },
        { ACTION_SMASH, 0.62f, 3.0f }, { ACTION_SPIN, 0.45f, 1.0f }, { ACTION_SPIN, 0.75f, 1.0f },
    };
    for (int i = 0; i < COUNTOF(strikes); i++) {
        if (k->action == strikes[i].action && prev_time < strikes[i].time && k->action_time >= strikes[i].time) {
            k->strike = strikes[i].strength;
        }
    }
    if (airborne) {
        if (k->action == ACTION_CROUCH && k->action_time >= clip->duration) {
            k->vel.y = JUMP_SPEED;
            emit_puffs(k, k->pos, 5, 0.9f, 0.08f);
            set_action(k, ACTION_AIR);
        } else if (k->action == ACTION_AIR && k->pos.y <= 0 && k->vel.y <= 0) {
            emit_puffs(k, k->pos, 7, 1.3f, 0.10f);
            k->shake = fmaxf(k->shake, 0.25f);
            set_action(k, ACTION_LAND);
        }
        return;
    }
    if (in->attack && (k->action == ACTION_SLASH || k->action == ACTION_BACKHAND)) {
        k->combo_queued = true;
    }
    if (k->combo_queued && k->action_time >= clip->combo_time) {
        set_action(k, k->action == ACTION_SLASH ? ACTION_BACKHAND : ACTION_SMASH);
        return;
    }
    if (interruptible) {
        if (in->jump) {
            set_action(k, ACTION_CROUCH);
            return;
        }
        if (in->attack) {
            set_action(k, ACTION_SLASH);
            return;
        }
        if (in->spin) {
            set_action(k, ACTION_SPIN);
            return;
        }
        if (in->cheer) {
            set_action(k, ACTION_CHEER);
            return;
        }
        if (in->dance) {
            set_action(k, k->action == ACTION_DANCE ? ACTION_NONE : ACTION_DANCE);
            return;
        }
        if (in->block && k->action != ACTION_BLOCK) {
            set_action(k, ACTION_BLOCK);
            return;
        }
        if (!in->block && k->action == ACTION_BLOCK) {
            set_action(k, ACTION_NONE);
            return;
        }
        if (k->action == ACTION_DANCE && vm_length(in->move) > 0.1f) {
            set_action(k, ACTION_NONE);
            return;
        }
    }
    if (clip->num_keys > 0 && k->action_time >= clip->duration) {
        set_action(k, ACTION_NONE);
    }
}

static void update_movement(knight_t* k, const knight_input_t* in, float dt) {
    float max_speed = in->run ? RUN_SPEED : WALK_SPEED;
    switch (k->action) {
        case ACTION_SLASH:
        case ACTION_BACKHAND:
            max_speed = k->action_time < knight_clip(k->action)->legs_free ? 0.0f : max_speed * 0.5f;
            break;
        case ACTION_SMASH:
        case ACTION_CHEER:
        case ACTION_SPIN:
        case ACTION_HIT:
        case ACTION_FALL: max_speed = 0.0f; break;
        case ACTION_BLOCK: max_speed = WALK_SPEED * 0.8f; break;
        default: break;
    }
    const float stick = fminf(vm_length(in->move), 1.0f);
    const vec3_t target = vm_mul(vm_normalize(in->move), stick * max_speed);
    const float rate = dampf(k->action == ACTION_AIR ? 1.5f : 9.0f, dt);
    k->vel.x = vm_lerp(k->vel.x, target.x, rate);
    k->vel.z = vm_lerp(k->vel.z, target.z, rate);
    if (k->action == ACTION_AIR) {
        k->vel.y -= GRAVITY * dt;
    }
    k->pos = mad3(k->pos, k->vel, dt);
    if (k->pos.y < 0) {
        k->pos.y = 0;
    }
    if (k->action != ACTION_AIR && k->action != ACTION_CROUCH) {
        k->vel.y = 0;
        k->pos.y = 0;
    }
    const float r = sqrtf(k->pos.x * k->pos.x + k->pos.z * k->pos.z);
    if (r > k->max_radius) {
        k->pos.x *= k->max_radius / r;
        k->pos.z *= k->max_radius / r;
    }

    float want_yaw = k->yaw;
    if (stick * max_speed > 0.05f) {
        want_yaw = atan2f(in->move.x, in->move.z);
    } else if (in->face) {
        want_yaw = in->face_yaw;
    }
    const float turn = wrap_angle(want_yaw - k->yaw) * dampf(10.0f, dt);
    k->yaw = wrap_angle(k->yaw + turn);
    k->yaw_vel = vm_lerp(k->yaw_vel, turn / dt, dampf(8.0f, dt));
}

static void update_pose(knight_t* k, float dt) {
    const float speed = sqrtf(k->vel.x * k->vel.x + k->vel.z * k->vel.z);
    const bool step = gait_update(&k->gait, speed, dt);
    const float moving = k->gait.moving, run = k->gait.run;
    if (step && run > 0.6f && k->action != ACTION_AIR) {
        emit_puffs(k, k->pos, 1, 0.3f, 0.07f);
    }
    const pose_t idle = knight_idle_pose(k->time);
    pose_t walk = knight_gait_pose(&k->gait);
    walk.hips_rot.z -= vm_clamp(k->yaw_vel * 0.05f, -0.25f, 0.25f) * run;     // lean into turns
    walk.head_rot.y += vm_clamp(k->yaw_vel * 0.08f, -0.4f, 0.4f);
    const pose_t base = pose_mix(&idle, &walk, moving);

    pose_t target = base;
    if (k->action != ACTION_NONE) {
        // let the legs keep on walking below an upper body action
        const float legs_free = knight_clip(k->action)->legs_free;
        const float legs = moving * vm_smoothstep(legs_free - 0.1f, legs_free, k->action_time);
        const pose_t action = knight_action_pose(k);
        target = pose_mix_legs(&action, &base, legs);
    }
    k->pose = crossfade_update(&k->fade, &target, dt);
}

void knight_update(knight_t* k, const knight_input_t* in, float dt) {
    k->time += dt;
    k->blink_timer -= dt;
    if (k->blink_timer < 0) {
        k->blink_timer = rng_float(&k->rng) < 0.2f ? 0.25f : 1.5f + 3.0f * rng_float(&k->rng);
    }
    k->shake *= 1.0f - dampf(7.0f, dt);

    update_actions(k, in, dt);
    update_movement(k, in, dt);
    update_pose(k, dt);

    solve_frames(k);
    // the springs of the plume are stiff and need smaller steps
    const int num_steps = (int)ceilf(dt * 240.0f - 0.01f);
    for (int i = 0; i < num_steps; i++) {
        update_plume(k, dt / (float)num_steps);
    }
    update_trail(k, dt);
    k->sim_valid = true;
    for (int i = 0; i < NUM_PUFFS; i++) {
        k->puffs[i].age += dt;
        k->puffs[i].v = vm_mul(k->puffs[i].v, 1.0f - dampf(4.0f, dt));
        k->puffs[i].p = mad3(k->puffs[i].p, k->puffs[i].v, dt);
    }
    solve_plume_bones(k);
    solve_skin(k);
}
