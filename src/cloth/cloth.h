// LLM maintained
#pragma once
// Cloth simulation on the GPU, for many pieces of cloth with the same size and rest shape. There are two
// versions: cloth_compute.c in the targets with USE_COMPUTE, otherwise cloth_fragment.c.
#include "sokol_gfx.h"
#include "base/common.h"

#define CLOTH_TILES_X (32)          // pieces per row in the position texture
#define CLOTH_MAX_CAPSULES (8)

// the cloth collides with these, it's a sphere when both ends are the same
typedef struct {
    vec3_t a, b;
    float radius;
} cloth_capsule_t;

// what a single piece of cloth needs to know about the world
typedef struct {
    mat44_t xf;                     // from rest shape to world space, the first row is attached to it
    vec3_t accel;                   // additional acceleration
    float time;                     // for the wind
    cloth_capsule_t capsules[CLOTH_MAX_CAPSULES];
    struct { vec3_t pos, vel; float yaw_vel; } motion;      // of the owner, only for the simple version
} cloth_piece_t;

typedef struct {
    int cols, rows;
    int max_pieces;
    int num_capsules;               // per piece
    const vec3_t* rest;             // rows * cols points
    float wind;                     // strength of the gusts (default: 1)
    bool attach_side;               // the first column is attached too, like a flag on a pole
    // Doesn't simulate the cloth, this is also the fallback when the GPU can't render to float textures.
    // Ignored by the compute shader version.
    bool simple;
    const char* label;              // prefix for the labels of the sokol-gfx objects (default: "cloth")
} cloth_desc_t;

typedef struct { int first, end; } cloth_range_t;

typedef struct {
    cloth_desc_t desc;
    cloth_range_t reset;            // these pieces need a reset
    float prev_dt;
    vec4_t* upload;                 // data of all pieces, or their positions in the simple version
#if defined(USE_COMPUTE)
    sg_buffer rest_buf, upload_buf;
    sg_view rest, pieces;
    sg_view points, prev;           // only on the GPU
#else
    int width, height;              // of the position textures
    // current and previous positions, and one for ping-ponging
    struct { sg_view tex, attachment; } pos[3];
    int cur, prev;
    sg_image rest_img;
    sg_view rest_tex, data_tex;
    sg_image upload_img;
    vec3_t* rest;                   // only in the simple version
#endif
} cloth_t;

void cloth_init(cloth_t* cloth, const cloth_desc_t* desc);
// Changes the shape, 'rest' has the same number of points as in cloth_init().
void cloth_set_rest(cloth_t* cloth, const vec3_t* rest);
// These pieces start in the rest shape with the next update, also if its 'dt' is 0.
void cloth_reset(cloth_t* cloth, int first, int num);
// Call once per frame outside of render passes.
void cloth_update(cloth_t* cloth, const cloth_piece_t* pieces, int num, float dt);
// Texture or storage buffer with the current points, see cloth_vertex.glsl.
sg_view cloth_points(const cloth_t* cloth);
