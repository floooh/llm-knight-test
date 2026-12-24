// LLM maintained
#pragma once
// Describes the tweakable values in a struct, so that a generic UI can edit them (see dbgui_params()).
#include <stddef.h>
#include "base/common.h"
#include "base/rng.h"

typedef enum {
    PARAM_FLOAT,
    PARAM_BOOL,
    PARAM_COLOR,            // uint32_t, 0xRRGGBB
    PARAM_COLOR_LINEAR,     // vec3_t, can be brighter than 1
} param_type_t;

typedef struct {
    const char* group;      // only set for the first item of a group
    const char* name;
    param_type_t type;
    size_t offset;
    float min, max;         // only for floats
} param_t;

typedef struct {
    const param_t* items;
    int num;
    const void* defaults;   // struct with the default values
    size_t size;            // of the struct
} params_desc_t;

void params_reset(const params_desc_t* desc, void* values);
// Random values around the defaults, and the default colors with a random hue. Linear colors don't change.
void params_randomize(const params_desc_t* desc, void* values, rng_t* rng);
