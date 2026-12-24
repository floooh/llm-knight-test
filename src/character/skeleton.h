// LLM maintained
#pragma once
// The skeleton of a two-legged character: different characters only have different joint positions.
// Arms and legs are moved with inverse kinematics, see pose.h.
#include "base/common.h"
#include "character/pose.h"

// characters can append their own bones after NUM_BODY_BONES
enum {
    BONE_WORLD,     // always identity
    BONE_HIPS,
    BONE_CHEST,
    BONE_HEAD,
    // paired bones: left (+X) first, then right (-X)
    BONE_ARM, BONE_ARM_R,
    BONE_FOREARM, BONE_FOREARM_R,
    BONE_HAND, BONE_HAND_R,
    BONE_LEG, BONE_LEG_R,
    BONE_SHIN, BONE_SHIN_R,
    BONE_FOOT, BONE_FOOT_R,
    BONE_EYE, BONE_EYE_R,
    NUM_BODY_BONES,
};

// Joint positions in the rest pose (left side for paired bones, mirror X for the right side).
// Hand meshes are modelled around their own origin, the wrist is only used for the arm length.
typedef struct {
    vec3_t hips, chest, head;
    vec3_t arm, elbow, wrist;
    vec3_t leg, knee, ankle;
    vec3_t eye;
    vec3_t elbow_dir;       // the elbows point into this direction, relative to the chest
} joints_t;

static inline vec3_t mirror_x(vec3_t v, int side) {
    return side ? vec3(-v.x, v.y, v.z) : v;
}

// Writes the frames of all body bones in character space, except for BONE_WORLD. The hands continue the
// direction of the forearms, characters which hold something need to replace their orientation.
void skeleton_solve(mat44_t* frames, const joints_t* joints, const pose_t* pose);
// from character space to world space
mat44_t skeleton_transform(const pose_t* pose, vec3_t pos, float yaw);
// 'joint' is the position of the bone in the rest pose
mat44_t skeleton_skin_bone(const mat44_t* frame, vec3_t joint);
void skeleton_skin_body(mat44_t* skin, const mat44_t* frames, const joints_t* joints);
