// LLM maintained
#pragma once
// Meshes for cloth. The vertices only have a position in the cloth (column and row), and the distance
// from it: they get their real position in the vertex shader, see cloth_vertex.glsl.
#include "procgen/mesh.h"

#define CLOTH_BONE (255)        // vertices with this value in skin[0] belong to a cloth

typedef struct {
    int cols, rows;             // size of the cloth
    // less detail: only use some of the points
    int num_cols;               // evenly distributed, includes the first and last column
    int row_step;               // distance between rows, the last row is always used
    float thickness;            // half of it, the border is always thin
    uint32_t outer, lining;     // colors
    uint32_t hem;               // color of the last row on the outside
} cloth_mesh_desc_t;

// Two layers with opposite normals.
void cloth_mesh_build(mesh_t* m, const cloth_mesh_desc_t* desc);

// A colored rectangle for patterns, not larger than the distance between two points of the cloth.
typedef struct {
    float x0, y0, x1, y1;       // column and row, can be in between points
    uint32_t color;
} cloth_quad_t;

// Adds a rectangle to both sides of a cloth, only uses the size and thickness from 'desc'.
void cloth_quad_build(mesh_t* m, const cloth_mesh_desc_t* desc, cloth_quad_t quad);
