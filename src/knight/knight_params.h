// LLM maintained
#pragma once
// Proportions, equipment sizes and colors of the knights, shared by all of them. The meshes are built
// with the default proportions, and each part is then deformed.
#include "base/params.h"
#include "procgen/mesh.h"
#include "character/skeleton.h"
#include "knight/knight.h"

// sizes are relative to the default knight
typedef struct {
    float torso_width, torso_height, chest_width;
    float arm_length, arm_width, hand_size;
    float leg_length, leg_width, foot_size;
    float head_size, head_width, head_height;
    float eye_size, eye_distance;
    float plume_size, pauldron_size;
    float weapon_length, weapon_width;
    float shield_width, shield_height;
    float cape_length, cape_width;
    uint32_t steel, dark_steel, gold, tabard, mail, leather;
    uint32_t blade, plume, eyes, cape, cape_lining;
} knight_params_t;

// everything which is computed from the parameters
typedef struct {
    joints_t joints;
    vec3_t plume[NUM_PLUME + 1];
    deform_t torso, head, crest, arm, pauldron, hand, leg, foot, weapon, shield;  // left side for paired parts
    vec3_t shoulder_offset;     // how far the shoulder has moved relative to the chest
    float hips_height, head_height;     // relative to the default
} knight_shape_t;

extern const params_desc_t knight_params_desc;
extern const joints_t knight_default_joints;
extern const vec3_t knight_default_plume[NUM_PLUME + 1];

const knight_params_t* knight_params(void);
const knight_shape_t* knight_shape(void);
// Afterwards the meshes must be updated with knight_render_update_shape(). The knights change with their next update.
void knight_set_params(const knight_params_t* params);
