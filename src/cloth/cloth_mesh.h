// LLM maintained
#pragma once
#include "procgen/mesh.h"

#define CLOTH_BONE (255)        // vertices with this value in skin[0] belong to a cloth, see cloth_vertex.glsl

typedef struct {
    int cols, rows;             // size of the cloth
    // less detail: only use some of the points
    int num_cols;               // evenly distributed, includes the first and last column
    int row_step;               // distance between rows, the last row is always used
    float thickness;            // half of it, the border is always thin
    uint32_t outer, lining;     // colors
    uint32_t hem;               // color of the last row on the outside
} cloth_mesh_desc_t;

// Two layers with opposite normals. The vertices only have the index of a point in the cloth, and the
// distance from it: they get their position in the vertex shader.
void cloth_mesh_build(mesh_t* m, const cloth_mesh_desc_t* desc);
