// LLM maintained
#include <assert.h>
#include "cloth/cloth_mesh.h"

#define MAX_ROWS (64)

// triangles for both layers
static const int quad_indices[2][6] = { { 0, 3, 2, 0, 2, 1 }, { 0, 1, 2, 0, 2, 3 } };

static vertex_t make_vertex(const cloth_mesh_desc_t* desc, float col, float row, int layer, uint32_t color) {
    const bool border = row <= 0 || row >= (float)(desc->rows - 1) || col <= 0 || col >= (float)(desc->cols - 1);
    const float dist = layer ? -desc->thickness : desc->thickness;
    return (vertex_t){
        .pos = { col, row, border ? 0.0f : dist },
        .outline = { 0, 0, 0, 127 },
        .color = mesh_pack_color(color),
        .skin = { CLOTH_BONE, (uint8_t)layer, 0, MAT_CLOTH },
    };
}

void cloth_quad_build(mesh_t* m, const cloth_mesh_desc_t* desc, cloth_quad_t quad) {
    mesh_reserve(m, 8, 12);
    for (int layer = 0; layer < 2; layer++) {
        const int base = m->num_verts;
        m->verts[m->num_verts++] = make_vertex(desc, quad.x0, quad.y0, layer, quad.color);
        m->verts[m->num_verts++] = make_vertex(desc, quad.x1, quad.y0, layer, quad.color);
        m->verts[m->num_verts++] = make_vertex(desc, quad.x1, quad.y1, layer, quad.color);
        m->verts[m->num_verts++] = make_vertex(desc, quad.x0, quad.y1, layer, quad.color);
        for (int i = 0; i < 6; i++) {
            m->indices[m->num_indices++] = (uint16_t)(base + quad_indices[layer][i]);
        }
    }
}

void cloth_mesh_build(mesh_t* m, const cloth_mesh_desc_t* desc) {
    assert(desc->rows <= MAX_ROWS);
    const int cols = desc->num_cols;
    int row_index[MAX_ROWS], rows = 0;
    for (int r = 0; r < desc->rows - 1; r += desc->row_step) {
        row_index[rows++] = r;
    }
    row_index[rows++] = desc->rows - 1;

    mesh_reserve(m, (2 * rows + 1) * cols, 2 * 6 * (rows - 1) * (cols - 1));
    const int base = m->num_verts;
    for (int layer = 0; layer < 2; layer++) {
        // the second last row of the outer layer exists twice, because the hem has a different color
        for (int i = 0; i < rows + layer; i++) {
            const bool is_hem = layer == 1 && i >= rows - 1;
            const int r = is_hem ? i - 1 : i;
            const uint32_t color = layer ? (is_hem ? desc->hem : desc->outer) : desc->lining;
            for (int c = 0; c < cols; c++) {
                const int col = (c * (desc->cols - 1) + (cols - 1) / 2) / (cols - 1);
                m->verts[m->num_verts++] = make_vertex(desc, (float)col, (float)row_index[r], layer, color);
            }
        }
    }
    for (int layer = 0; layer < 2; layer++) {
        for (int r = 0; r < rows - 1; r++) {
            const int row = layer ? rows + r + (r == rows - 2 ? 1 : 0) : r;
            for (int c = 0; c < cols - 1; c++) {
                const int i0 = base + row * cols + c;
                const int corners[4] = { i0, i0 + 1, i0 + 1 + cols, i0 + cols };
                for (int i = 0; i < 6; i++) {
                    m->indices[m->num_indices++] = (uint16_t)corners[quad_indices[layer][i]];
                }
            }
        }
    }
}
