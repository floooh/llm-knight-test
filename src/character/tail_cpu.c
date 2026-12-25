// LLM maintained
#include "character/tail.h"

static const vec3_t v_zero = { 0, 0, 0 };

static void move_points(character_t* c, float dt) {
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

static void solve_bones(character_t* c) {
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
        c->skin[BONE_TAIL + i] = skeleton_skin_bone(&c->frames[BONE_TAIL + i], rest_pos[i]);
    }
}

void tail_update(character_t* c, float dt) {
    // the springs are stiff and need smaller steps
    const int num_steps = (int)ceilf(dt * 240.0f - 0.01f);
    for (int i = 0; i < num_steps; i++) {
        move_points(c, dt / (float)num_steps);
    }
    solve_bones(c);
}

//=== not needed, the tail bones are uploaded together with all others ========
void tail_render_init(void) {
}

void tail_render_reset(int first, int num) {
    (void)first;
    (void)num;
}

void tail_render_update(
    const character_type_t* const* types, int num_types, const character_t* characters, int num, float dt
) {
    (void)types;
    (void)num_types;
    (void)characters;
    (void)num;
    (void)dt;
}

void tail_bind(sg_bindings* bindings) {
    (void)bindings;
}
