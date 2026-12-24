// LLM maintained
#include "character/clearance.h"

typedef struct {
    float x, z, top, bottom;    // torso
    vec3_t head;
    float head_radius;
} body_t;

// how far a point must move to be outside of the body
static vec3_t push_out(const body_t* b, vec3_t p, float radius) {
    vec3_t res = p;
    if (p.y > b->bottom && p.y < b->top) {
        const float rx = b->x + radius, rz = b->z + radius;
        const float len = hypotf(p.x / rx, p.z / rz);
        if (len < 0.01f) {
            res.z = rz;
        } else if (len < 1.0f) {
            res.x /= len;
            res.z /= len;
        }
    }
    const vec3_t d = vm_sub(res, b->head);
    const float len = vm_length(d), min_len = b->head_radius + radius;
    if (len < min_len) {
        res = mad3(b->head, d, min_len / fmaxf(len, 0.01f));
    }
    return vm_sub(res, p);
}

// turns a line which starts at 'p' away from a sphere
static vec3_t turn_away(vec3_t p, vec3_t dir, float length, vec3_t center, float radius) {
    const vec3_t d = vm_sub(center, p);
    const float dist = fmaxf(vm_length(d), radius * 1.001f);
    if (dist - radius > length) {
        return dir;
    }
    const vec3_t to_center = vm_normalize(d);
    const float s = radius / dist, c = sqrtf(1.0f - s * s), cur = vm_dot(dir, to_center);
    if (cur <= c) {
        return dir;
    }
    const vec3_t side = vm_normalize(mad3(dir, to_center, -cur));
    return vm_add(vm_mul(to_center, c), vm_mul(side, s));
}

void clearance_apply(const clearance_t* c, const shape_t* shape, const rest_shape_t* rest, pose_t* pose) {
    const vec3_t torso = shape->torso.scale, head = shape->head.scale;
    const vec3_t neck = vm_sub(shape->joints.head, shape->joints.chest);
    const vec3_t head_pos = vm_sub(c->head.pos, vm_sub(rest->joints.head, rest->joints.chest));
    const body_t b = {
        .x = c->torso.x * torso.x,
        .z = c->torso.z * torso.z,
        .top = c->torso.top * torso.y,
        .bottom = c->torso.bottom * torso.y,
        .head = vm_add(neck, vec3_transform_normal(vm_mul(head_pos, head), euler44(pose->head_rot))),
        .head_radius = c->head.radius * fmaxf(head.x, head.y),
    };
    const float hand_radius = c->hand * shape->hand.scale.x;
    const vec3_t torso_center = vec3(0, 0.5f * (b.top + b.bottom), 0);
    vec3_t dir = vm_normalize(pose->aim_r), hand = pose->hand_r;
    // the hands move the weapon out of the way, and turning it moves the grip again
    for (int i = 0; i < 3; i++) {
        hand = vm_add(hand, push_out(&b, hand, hand_radius));
        for (int k = 1; k <= 2; k++) {
            const float t = 0.5f * (float)k;
            hand = vm_add(hand, push_out(&b, mad3(hand, dir, -c->grip * t), vm_lerp(hand_radius, 0.03f, t)));
        }
        const float length = c->weapon * shape->weapon.scale.y;
        dir = turn_away(hand, dir, length, torso_center, fminf(b.x, b.z) + 0.03f);
        dir = turn_away(hand, dir, length, b.head, b.head_radius + 0.03f);
    }
    pose->hand_r = hand;
    pose->aim_r = dir;
    pose->hand_l = vm_add(pose->hand_l, push_out(&b, pose->hand_l, hand_radius));
}
