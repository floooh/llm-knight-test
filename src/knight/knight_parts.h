// LLM maintained
#pragma once
// Shared by the files of the knight.
#include "character/parts.h"

enum { SLOT_HELMET, SLOT_WEAPON, SLOT_SHIELD };
typedef enum { HELMET_BUCKET, HELMET_ROUND, HELMET_HOUND, NUM_HELMETS } helmet_t;
typedef enum { WEAPON_SWORD, WEAPON_MORNING_STAR, NUM_WEAPONS } weapon_t;
typedef enum { SHIELD_HEATER, SHIELD_ROUND, NUM_SHIELDS } shield_t;

typedef struct {
    sizes_t sizes;
    uint32_t steel, dark_steel, gold, tabard, mail, leather;
    uint32_t blade, plume, eyes, cape, cape_lining;
} knight_params_t;

extern const rest_shape_t knight_rest;
const knight_params_t* knight_params(void);
const shape_t* knight_shape(void);
