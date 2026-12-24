// DISCLAIMER: this file is LLM generated
#pragma once
#include "common.h"

// Procedural mesh builder: everything is a closed 'grid' surface (stacked loops of
// vertices), normals are derived from the geometry with a crease angle.

typedef enum { MAT_CLOTH = 0, MAT_METAL = 1, MAT_UNLIT = 2 } material_t;

typedef struct {
    float pos[3];
    int8_t normal[4];   // w: how much of the color is replaced with the tint color in the crowd
    int8_t outline[4];  // xyz: smooth extrusion normal, w: outline width scale
    uint32_t color;     // sRGB
    uint8_t skin[4];    // bone0, bone1, bone1 weight, material
} vertex_t;

// indexed triangle list
typedef struct {
    vertex_t* verts;
    uint16_t* indices;
    int num_verts, cap_verts;
    int num_indices, cap_indices;
    int num_shadow_indices; // everything after this doesn't cast a shadow, 0 means that everything does
} mesh_t;

typedef struct {
    uint32_t color;     // 0xRRGGBB
    material_t mat;
    float outline;      // 0..1
    float crease;       // cosine of crease angle, -1 for all-smooth
} style_t;

// vertex skinned to up to two bones
typedef struct {
    vec3_t p;
    uint8_t b0, b1;
    float w;            // weight of b1
} pvert_t;

// a superellipse-shaped loop spanned by two half-axis vectors
typedef struct {
    vec3_t c, u, v;
    float power;        // 2: ellipse, >2: boxy
    uint8_t b0, b1;
    float w;
} ring_t;

typedef struct { float x, y; } knot_t;

float curve(const knot_t* knots, int num, float x);     // monotone cubic interpolation
vec3_t superellipse(vec3_t c, vec3_t u, vec3_t v, float power, float angle);
int8_t mesh_pack_snorm(float v);
uint32_t mesh_pack_color(uint32_t rgb);

#define NUM_LODS (3)
// All following meshes are built with less detail, 0 is full detail.
void mesh_set_lod(int lod);
// make room for more vertices and indices
void mesh_reserve(mesh_t* m, int num_verts, int num_indices);
// row_colors is optional, 'closed' connects the last row with the first (torus topology)
void mesh_grid(mesh_t* m, style_t st, const pvert_t* v, int rows, int segs, const uint32_t* row_colors, bool closed);
void mesh_tube(mesh_t* m, style_t st, const ring_t* rings, int num, int segs, const uint32_t* row_colors, bool closed);
// superellipsoid, 'xf' positions the shape in the rest pose
void mesh_blob(mesh_t* m, style_t st, mat44_t xf, vec3_t half, float pow_xz, float pow_y, int res, uint8_t bone);
// horizontal ring around the Y axis
void mesh_hoop(
    mesh_t* m, style_t st, vec3_t c, float rx, float rz, float half_w, float half_h, float power,
    uint8_t bone
);

void knight_mesh_build(mesh_t* m);              // without a helmet
void knight_round_helmet_build(mesh_t* m);
void knight_bucket_helmet_build(mesh_t* m);
void grass_mesh_build(mesh_t* m);
void scene_mesh_build(mesh_t* m);              // rocks and trees
