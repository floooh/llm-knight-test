// LLM maintained
#include "character/shape.h"

// NOTE: with the default sizes, the result must be exactly the rest shape
shape_t shape_compute(const sizes_t* p, const rest_shape_t* rest) {
    const joints_t* def = &rest->joints;
    const float waist = rest->waist;
    shape_t s = { 0 };
    joints_t* j = &s.joints;
    j->elbow_dir = def->elbow_dir;

    // from the ground upwards: foot, leg, torso
    s.foot = (deform_t){ .scale = vec3f(p->foot_size) };
    s.leg = (deform_t){
        .from = def->ankle,
        .to = deform_point(&s.foot, def->ankle),
        .scale = { p->leg_width, p->leg_length, p->leg_width },
    };
    const float lift = deform_point(&s.leg, def->leg).y - def->leg.y;
    const float hips = def->hips.y - waist;
    s.torso = (deform_t){
        .from = { 0, waist, 0 },
        .to = { 0, waist + lift - (p->torso_height - 1.0f) * hips, 0 },
        .scale = { p->torso_width, p->torso_height, p->torso_width },
        .taper = (p->chest_width - 1.0f) / (def->arm.y - waist),
    };
    const float leg_x = deform_point(&s.torso, def->leg).x;
    s.foot.from.x = def->leg.x;
    s.foot.to.x = s.leg.to.x = leg_x;
    j->hips = deform_point(&s.torso, def->hips);
    j->chest = deform_point(&s.torso, def->chest);
    j->leg = deform_point(&s.leg, def->leg);
    j->knee = deform_point(&s.leg, def->knee);
    j->ankle = deform_point(&s.leg, def->ankle);
    s.hips_height = j->hips.y / def->hips.y;

    s.arm = (deform_t){
        .from = def->arm,
        .to = deform_point(&s.torso, def->arm),
        .scale = { p->arm_width, p->arm_length, p->arm_width },
    };
    s.shoulder_armour = (deform_t){ .from = s.arm.from, .to = s.arm.to, .scale = vec3f(p->shoulder_armour) };
    j->arm = deform_point(&s.arm, def->arm);
    j->elbow = deform_point(&s.arm, def->elbow);
    j->wrist = deform_point(&s.arm, def->wrist);
    s.shoulder_offset = vm_sub(vm_sub(j->arm, j->chest), vm_sub(def->arm, def->chest));

    j->head = deform_point(&s.torso, def->head);
    const float head_width = p->head_size * p->head_width;
    s.head = (deform_t){
        .from = def->head,
        .to = j->head,
        .scale = { head_width, p->head_size * p->head_height, head_width },
    };
    j->eye = deform_point(&s.head, vec3(def->eye.x * p->eye_distance, def->eye.y, def->eye.z));
    s.tail_deform = (deform_t){
        .from = rest->tail[0],
        .to = deform_point(&s.head, rest->tail[0]),
        .scale = vec3f(p->head_size * p->tail),
    };
    for (int i = 0; i <= NUM_TAIL; i++) {
        s.tail[i] = deform_point(&s.tail_deform, rest->tail[i]);
    }
    s.head_height = j->head.y / def->head.y;

    // these are modelled around the origin of their bones
    s.hand = (deform_t){ .scale = vec3f(p->hand_size) };
    s.weapon = (deform_t){
        .from = rest->weapon_base,
        .to = rest->weapon_base,
        .scale = { p->weapon_width, p->weapon_length, p->weapon_width },
    };
    s.prop = (deform_t){ .scale = { p->prop_width, p->prop_height, 1 } };
    return s;
}

static vec3_t adapt_hand(const shape_t* s, const joints_t* rest, vec3_t hand, int side) {
    const vec3_t shoulder = mirror_x(vm_sub(rest->arm, rest->chest), side);
    const vec3_t reach = vm_mul(vm_sub(hand, shoulder), s->arm.scale.y - 1.0f);
    return vm_add(vm_add(hand, mirror_x(s->shoulder_offset, side)), reach);
}

pose_t shape_adapt_pose(const shape_t* s, const rest_shape_t* rest, const pose_t* p) {
    pose_t res = *p;
    res.hips.y *= s->hips_height;
    res.hand_l = adapt_hand(s, &rest->joints, p->hand_l, 0);
    res.hand_r = adapt_hand(s, &rest->joints, p->hand_r, 1);
    res.look_x *= s->head.scale.x;
    res.look_y *= s->head.scale.y;
    return res;
}
