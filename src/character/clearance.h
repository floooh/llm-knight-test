// LLM maintained
#pragma once
// Keeps the hands and the weapon out of the torso and head. The animations are made with this in mind,
// but blending between them and other proportions would still move the arms through the body.
#include "character/shape.h"

// in the rest pose, relative to the chest joint
typedef struct {
    struct { float x, z, top, bottom; } torso;  // elliptic cylinder: radius and height
    struct { vec3_t pos; float radius; } head;  // with the helmet, moves with the head joint
    float hand;             // radius
    float grip;             // length of the weapon below the hand
    float weapon;           // length of the weapon above the hand
} clearance_t;

// Changes the hands and the direction of the weapon, call after shape_adapt_pose().
void clearance_apply(const clearance_t* c, const shape_t* shape, const rest_shape_t* rest, pose_t* pose);
