// LLM maintained
#include <string.h>
#include "base/params.h"

void params_reset(const params_desc_t* desc, void* values) {
    memcpy(values, desc->defaults, desc->size);
}

static float random_size(const param_t* param, float def, rng_t* rng) {
    // most values are close to the default, extreme ones are rare
    const float t = rng_range(rng, -1.0f, 1.0f);
    return def + t * fabsf(t) * (t < 0 ? def - param->min : param->max - def);
}

// Only changes the hue. Light, dark and gray things stay like this, so that everything still fits together.
static uint32_t random_hue(uint32_t color, rng_t* rng) {
    const float r = (float)((color >> 16) & 0xFF), g = (float)((color >> 8) & 0xFF), b = (float)(color & 0xFF);
    const float hi = fmaxf(r, fmaxf(g, b)), lo = fminf(r, fminf(g, b));
    const float hue = rng_range(rng, 0.0f, 6.0f);
    uint32_t res = 0;
    for (int i = 0; i < 3; i++) {
        // distance on the color wheel from pure red, green or blue
        const float d = fabsf(remainderf(hue - 2.0f * (float)i, 6.0f));
        const float c = vm_lerp(lo, hi, vm_clamp(2.0f - d, 0.0f, 1.0f));
        res |= (uint32_t)lroundf(c) << (16 - i * 8);
    }
    return res;
}

void params_randomize(const params_desc_t* desc, void* values, rng_t* rng) {
    for (int i = 0; i < desc->num; i++) {
        const param_t* param = &desc->items[i];
        const void* def = (const uint8_t*)desc->defaults + param->offset;
        void* value = (uint8_t*)values + param->offset;
        switch (param->type) {
            case PARAM_FLOAT: *(float*)value = random_size(param, *(const float*)def, rng); break;
            case PARAM_BOOL: *(bool*)value = rng_float(rng) < 0.5f; break;
            case PARAM_COLOR: *(uint32_t*)value = random_hue(*(const uint32_t*)def, rng); break;
            default: break;
        }
    }
}
