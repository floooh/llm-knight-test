// LLM maintained
#pragma once
// Shared by the files which build the meshes of the knight.
#include "procgen/shapes.h"
#include "knight/knight_params.h"

#define DARK    (0x14131F)
#define CREAM   (0xF4EEE0)
// placeholders for the parts which have a different color in the crowd, see knight_resolve_colors()
#define TABARD  (0x010203)
#define HEM     (0x010204)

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
void knight_apply_shape(mesh_t* m, int first_vert, const deform_t* deform, int side);
// replaces the placeholder colors of 'first_vert' and all following vertices
void knight_resolve_colors(mesh_t* m, int first_vert);
