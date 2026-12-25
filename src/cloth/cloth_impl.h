// LLM maintained
#pragma once
// Shared by the fragment and compute shader versions of the cloth simulation, only for these.
#include "cloth/cloth.h"

#define CLOTH_NUM_PASSES (10)       // more passes: less stretching
#define CLOTH_MAX_DT (1.0f / 30.0f)
// size of a piece in cloth_pack_pieces(): transposed 4x3 matrix, acceleration and time, two items per capsule
#define CLOTH_DATA_WIDTH(num_capsules) (4 + 2 * (num_capsules))

typedef struct {
    char str[32];
} cloth_label_t;

cloth_label_t cloth_make_label(const cloth_t* cloth, const char* suffix);
// replaces zero values with their defaults
cloth_desc_t cloth_desc_defaults(const cloth_desc_t* desc);
vec4_t* cloth_alloc(int num);
// Returns the points of the rest shape, must be freed by the caller.
vec4_t* cloth_pack_rest(const cloth_t* cloth, const vec3_t* rest);
// writes the data for the shaders to cloth->upload
void cloth_pack_pieces(const cloth_t* cloth, const cloth_piece_t* pieces, int num);
