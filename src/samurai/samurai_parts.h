// LLM maintained
#pragma once
// Shared by the files of the samurai.
#include "character/parts.h"

enum { SLOT_HEADGEAR, SLOT_WEAPON, SLOT_BACK };
typedef enum { HEADGEAR_KABUTO, HEADGEAR_STRAW_HAT, HEADGEAR_FOX_MASK, NUM_HEADGEARS } headgear_t;
typedef enum { WEAPON_KATANA, WEAPON_KANABO, NUM_WEAPONS } weapon_t;
typedef enum { BACK_BANNER, BACK_QUIVER, NUM_BACKS } back_t;

typedef struct {
    sizes_t sizes;
    uint32_t lacing, lacquer, gold, trousers, sleeves, sash;
    uint32_t hood, hair, mask, fox, gloves, straw, socks;
    uint32_t blade, grip, eyes, banner;
} samurai_params_t;

// The banner pole is modelled around the origin of BONE_PROP, where it's attached to the back.
#define BANNER_X (0.36f)            // width of the banner, the pole is at 0
#define BANNER_TOP (1.42f)
#define BANNER_Z (-0.42f)           // the pole leans backwards

extern const rest_shape_t samurai_rest;
const samurai_params_t* samurai_params(void);
const shape_t* samurai_shape(void);
