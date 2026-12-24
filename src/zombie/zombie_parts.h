// LLM maintained
#pragma once
// Shared by the files of the zombie.
#include "character/parts.h"

enum { SLOT_HEAD, SLOT_WEAPON, SLOT_BACK };
typedef enum { HEAD_SACK, HEAD_BUCKET, HEAD_BANDAGE, NUM_HEADS } head_t;
typedef enum { WEAPON_BONE, WEAPON_CLEAVER, WEAPON_SHOVEL, NUM_WEAPONS } weapon_t;
typedef enum { BACK_CAPE, BACK_GRAVESTONE, BACK_ARROWS, NUM_BACKS } back_t;

typedef struct {
    sizes_t sizes;
    uint32_t tunic, trousers, skin, bone, leather;
    uint32_t sack, bandage, rope, iron, rust;
    uint32_t wood, stone, moss, eyes, cape, cape_lining;
} zombie_params_t;

extern const rest_shape_t zombie_rest;
const zombie_params_t* zombie_params(void);
const shape_t* zombie_shape(void);
