// LLM maintained
#include <assert.h>
#include "cloth/cloth_mesh.h"

#define MAX_ROWS (64)

static vertex_t make_vertex(int point, bool border, float side, float thickness, uint32_t color) {
    return (vertex_t){
        .pos = { border ? 0.0f : thickness * side, side, 0 },
        .outline = { 0, 0, 0, 127 },
        .color = mesh_pack_color(color),
        .skin = { CLOTH_BONE, (uint8_t)point, 0, MAT_CLOTH },
    };
}

void cloth_mesh_build(mesh_t* m, const cloth_mesh_desc_t* desc) {
    assert(desc->cols * desc->rows <= 256 && desc->rows <= MAX_ROWS);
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
                const bool border = r == 0 || r == rows - 1 || c == 0 || c == cols - 1;
                const int col = (c * (desc->cols - 1) + (cols - 1) / 2) / (cols - 1);
                const int point = row_index[r] * desc->cols + col;
                const float side = layer ? -1.0f : 1.0f;
                m->verts[m->num_verts++] = make_vertex(point, border, side, desc->thickness, color);
            }
        }
    }
    for (int layer = 0; layer < 2; layer++) {
        for (int r = 0; r < rows - 1; r++) {
            const int row = layer ? rows + r + (r == rows - 2 ? 1 : 0) : r;
            for (int c = 0; c < cols - 1; c++) {
                const int i0 = base + row * cols + c, i1 = i0 + 1, i2 = i1 + cols, i3 = i0 + cols;
                const int quad[2][6] = { { i0, i3, i2, i0, i2, i1 }, { i0, i1, i2, i0, i2, i3 } };
                for (int q = 0; q < 6; q++) {
                    m->indices[m->num_indices++] = (uint16_t)quad[layer][q];
                }
            }
        }
    }
}
