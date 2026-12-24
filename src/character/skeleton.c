// LLM maintained
#include "character/skeleton.h"

// two-bone IK, slightly stretches the limb when the target is out of reach
static void solve_ik(vec3_t root, vec3_t* target, float l1, float l2, vec3_t pole, float max_stretch, vec3_t* out_mid) {
    const vec3_t d = vm_sub(*target, root);
    const vec3_t dir = vm_normalize(d);
    float len = fmaxf(vm_length(d), 0.08f);
    const float reach = (l1 + l2) * 0.997f;
    const float stretch = vm_clamp(len / reach, 1.0f, max_stretch);
    l1 *= stretch;
    l2 *= stretch;
    len = fminf(len, reach * stretch);
    const vec3_t perp = vm_normalize(mad3(pole, dir, -vm_dot(pole, dir)));
    const float c = vm_clamp((l1*l1 + len*len - l2*l2) / (2.0f * l1 * len), -1.0f, 1.0f);
    *out_mid = mad3(mad3(root, dir, l1 * c), perp, l1 * sqrtf(1.0f - c*c));
    *target = mad3(root, dir, len);
}

// Frame for one of the two bones of a limb, 'hinge' is the axis of the elbow or knee. Both bones
// must use the same axis, otherwise they would flip when they point into the direction of the pole.
static mat44_t limb_frame(vec3_t hinge, vec3_t y, vec3_t p) {
    y = vm_normalize(y);
    return frame44(hinge, y, vm_cross(hinge, y), p);
}

static void solve_arm(mat44_t* f, const joints_t* j, const pose_t* p, int side) {
    const float sx = side ? -1.0f : 1.0f;
    const vec3_t shoulder = vec3_transform_coord(vm_sub(mirror_x(j->arm, side), j->chest), f[BONE_CHEST]);
    vec3_t hand = vec3_transform_coord(side ? p->hand_r : p->hand_l, f[BONE_CHEST]), elbow;
    const vec3_t pole = vec3_transform_normal(vec3(sx * 0.6f, -0.45f, -0.7f), f[BONE_CHEST]);
    solve_ik(shoulder, &hand, j->arm.y - j->elbow.y, j->elbow.y - j->wrist.y, pole, 1.08f, &elbow);
    const vec3_t hinge = vm_normalize(vm_cross(pole, vm_sub(shoulder, hand)));
    f[BONE_ARM + side] = limb_frame(hinge, vm_sub(shoulder, elbow), shoulder);
    f[BONE_FOREARM + side] = limb_frame(hinge, vm_sub(elbow, hand), elbow);
    f[BONE_HAND + side] = limb_frame(hinge, vm_sub(elbow, hand), hand);
}

static void solve_leg(mat44_t* f, const joints_t* j, const pose_t* p, int side) {
    const float sx = side ? -1.0f : 1.0f;
    const vec3_t foot_rot = side ? p->foot_r_rot : p->foot_l_rot;
    const vec3_t hip = vec3_transform_coord(vm_sub(mirror_x(j->leg, side), j->hips), f[BONE_HIPS]);
    vec3_t ankle = vm_add(mirror_x(j->ankle, side), side ? p->foot_r : p->foot_l), knee;
    const vec3_t pole = vec3(sinf(foot_rot.y) + sx * 0.12f, 0.15f, cosf(foot_rot.y));
    solve_ik(hip, &ankle, j->leg.y - j->knee.y, j->knee.y - j->ankle.y, pole, 1.18f, &knee);
    const vec3_t hinge = vm_normalize(vm_cross(vm_sub(hip, ankle), pole));
    f[BONE_LEG + side] = limb_frame(hinge, vm_sub(hip, knee), hip);
    f[BONE_SHIN + side] = limb_frame(hinge, vm_sub(knee, ankle), knee);
    f[BONE_FOOT + side] = vm_mul(euler44(foot_rot), trans44(ankle));
}

// eyes only scale, tilt and slide around the head
static void solve_eye(mat44_t* f, const joints_t* j, const pose_t* p, int side) {
    const float sx = side ? -1.0f : 1.0f;
    mat44_t e = vm_mul(
        mat44_scaling(1.0f, fmaxf(p->eye_open, 0.06f), 1.0f),
        euler44(vec3(0, 0, sx * p->eye_angry))
    );
    const vec3_t offset = vm_add(vm_sub(mirror_x(j->eye, side), j->head), vec3(0, p->look_y, 0));
    e = vm_mul(e, trans44(offset));
    e = vm_mul(e, euler44(vec3(0, p->look_x / j->eye.z, 0)));
    f[BONE_EYE + side] = vm_mul(e, f[BONE_HEAD]);
}

void skeleton_solve(mat44_t* f, const joints_t* j, const pose_t* p) {
    // the hips pivot around the leg joints
    f[BONE_HIPS] = vm_mul(euler44(p->hips_rot), trans44(vm_add(j->hips, p->hips)));
    const mat44_t chest_offset = trans44(vm_sub(j->chest, j->hips));
    const mat44_t head_offset = trans44(vm_sub(j->head, j->chest));
    f[BONE_CHEST] = vm_mul(vm_mul(euler44(p->chest_rot), chest_offset), f[BONE_HIPS]);
    f[BONE_HEAD] = vm_mul(vm_mul(euler44(p->head_rot), head_offset), f[BONE_CHEST]);
    for (int side = 0; side < 2; side++) {
        solve_arm(f, j, p, side);
        solve_leg(f, j, p, side);
        solve_eye(f, j, p, side);
    }
}

mat44_t skeleton_transform(const pose_t* p, vec3_t pos, float yaw) {
    const float sy = 1.0f + p->squash, sxz = 1.0f / sqrtf(sy);
    return vm_mul(vm_mul(mat44_scaling(sxz, sy, sxz), euler44(vec3(0, yaw + p->spin, 0))), trans44(pos));
}

mat44_t skeleton_skin_bone(const mat44_t* frame, vec3_t joint) {
    return vm_mul(trans44(vm_mul(joint, -1.0f)), *frame);
}

void skeleton_skin_body(mat44_t* skin, const mat44_t* frames, const joints_t* j) {
    const struct { int bone; vec3_t joint; } paired[] = {
        { BONE_ARM, j->arm }, { BONE_FOREARM, j->elbow }, { BONE_HAND, vec3(0, 0, 0) },
        { BONE_LEG, j->leg }, { BONE_SHIN, j->knee }, { BONE_FOOT, j->ankle },
        { BONE_EYE, j->eye },
    };
    skin[BONE_WORLD] = mat44_identity();
    skin[BONE_HIPS] = skeleton_skin_bone(&frames[BONE_HIPS], j->hips);
    skin[BONE_CHEST] = skeleton_skin_bone(&frames[BONE_CHEST], j->chest);
    skin[BONE_HEAD] = skeleton_skin_bone(&frames[BONE_HEAD], j->head);
    for (int i = 0; i < COUNTOF(paired); i++) {
        for (int side = 0; side < 2; side++) {
            const int bone = paired[i].bone + side;
            skin[bone] = skeleton_skin_bone(&frames[bone], mirror_x(paired[i].joint, side));
        }
    }
}
