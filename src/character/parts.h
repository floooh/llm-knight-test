// LLM maintained
#pragma once
// Helpers for building the meshes of characters.
#include "procgen/shapes.h"
#include "character/character.h"

#define DARK    (0x14131F)
#define CREAM   (0xF4EEE0)
// placeholders for the parts which have a different color in the crowd, see parts_resolve_colors()
#define TINT        (0x010203)
#define TINT_DARK   (0x010204)

static inline style_t style_cloth(uint32_t c) {
    return (style_t){ c, MAT_CLOTH, 1.0f, 0.3f };
}
static inline style_t style_metal(uint32_t c) {
    return (style_t){ c, MAT_METAL, 1.0f, 0.3f };
}
static inline style_t style_unlit(uint32_t c) {
    return (style_t){ c, MAT_UNLIT, 0.0f, 0.3f };
}
// metal with a thin outline
static inline style_t style_trim(uint32_t c) {
    return (style_t){ c, MAT_METAL, 0.6f, 0.3f };
}

// Everything is built with the default proportions. This changes 'first_vert' and all following vertices
// to the current ones, 'deform' is for the left side.
void parts_apply_shape(mesh_t* m, int first_vert, const deform_t* deform, int side);
// Replaces the placeholder colors of 'first_vert' and all following vertices, 'tint' is the regular color.
void parts_resolve_colors(mesh_t* m, int first_vert, uint32_t tint);
// Ring of an arm or a leg, bends smoothly at the elbow or knee. 'w' is the weight of 'b1'.
ring_t parts_limb_ring(vec3_t p, float r, uint8_t b0, uint8_t b1, float w);
// every body needs these
void parts_build_puffs(mesh_t* m);

// The springy tail on the head: its center line and cross section at t = 0..1, skinned along the bones.
vec3_t parts_tail_point(const rest_shape_t* rest, float t);
ring_t parts_tail_ring(const rest_shape_t* rest, float t, float half_x, float half_up);
// Like parts_apply_shape(), 'base' is where the tail is attached to the head.
void parts_apply_tail_shape(mesh_t* m, int first_vert, const shape_t* shape, vec3_t base);
