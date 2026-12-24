// LLM maintained
#pragma once
#include "base/common.h"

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

// vertex skinned to up to two bones, only bound to b0 when b1 and w are both 0
typedef struct {
    vec3_t p;
    uint8_t b0, b1;
    float w;            // weight of b1
} pvert_t;

// a superellipse-shaped loop spanned by two half-axis vectors, bones: see pvert_t
typedef struct {
    vec3_t c, u, v;
    float power;        // 2: ellipse, >2: boxy, 1: diamond (default: 2)
    uint8_t b0, b1;
    float w;
} ring_t;

typedef struct { float x, y; } knot_t;

float curve(const knot_t* knots, int num, float x);     // monotone cubic interpolation
float spow(float v, float e);                           // power function which keeps the sign
vec3_t superellipse(vec3_t c, vec3_t u, vec3_t v, float power, float angle);
int8_t mesh_pack_snorm(float v);
uint32_t mesh_pack_color(uint32_t rgb);

// Scales around 'from', and then moves 'from' to 'to'. With the scale 1, nothing changes.
typedef struct {
    vec3_t from, to;
    vec3_t scale;
    float taper;        // additional horizontal scale per unit of height above 'from'
} deform_t;
vec3_t deform_point(const deform_t* d, vec3_t p);
// deforms 'first_vert' and all following vertices
void mesh_deform(mesh_t* m, int first_vert, const deform_t* d);

#define NUM_LODS (3)
// All following meshes are built with less detail, 0 is full detail.
void mesh_set_lod(int lod);
// make room for more vertices and indices
void mesh_reserve(mesh_t* m, int num_verts, int num_indices);
// row_colors is optional, 'closed' connects the last row with the first (torus topology)
void mesh_grid(mesh_t* m, style_t st, const pvert_t* v, int rows, int segs, const uint32_t* row_colors, bool closed);
void mesh_tube(mesh_t* m, style_t st, const ring_t* rings, int num, int segs, const uint32_t* row_colors, bool closed);
