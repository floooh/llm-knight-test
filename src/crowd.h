// DISCLAIMER: this file is LLM generated
#pragma once
// A crowd of knights: a single knight is simulated through the entire demo loop, and the
// result is stored in a texture. The vertex shader then animates each instance from this
// texture, so that the knights can all be in a different part of the loop.
#include "knight.h"

#define CROWD_CAPE_X (NUM_BONES * 3)        // must match CAPE_X in knight.glsl
#define CROWD_TEX_WIDTH (CROWD_CAPE_X + CAPE_ROWS * CAPE_COLS)
#define CROWD_MAX_INSTANCES (512)
#define CROWD_NUM_LODS (3)
#define CROWD_NUM_HELMETS (2)

// per-instance vertex data
typedef struct {
    float x, z, sin_yaw, cos_yaw;
    float frame;                            // position in the animation loop
    float tint[3];                          // color of tabard and shield (linear)
} crowd_instance_t;

typedef struct { int first, num; } crowd_batch_t;

typedef struct {
    vec3_t eye, right, up, fwd;
    float tan_x, tan_y;                     // tan(fov/2)
} crowd_view_t;

typedef struct { int width, height; const float* pixels; } crowd_anim_t;

// Simulates for a number of ticks, returns the progress (0..1). The animation is complete at 1.
float crowd_bake(int num_ticks, float dt);
crowd_anim_t crowd_animation(void);         // RGBA32F pixels
void crowd_free_animation(void);

// adds the next knight (up to CROWD_MAX_INSTANCES), call this after the animation is complete
void crowd_add_knight(void);
int crowd_size(void);
// moves a position away from the knights in the crowd
vec3_t crowd_push(vec3_t pos, float time);
// Collects all visible instances, sorted by helmet and level of detail
int crowd_visible(float time, bool swap_helmets, const crowd_view_t* view, crowd_instance_t out[CROWD_MAX_INSTANCES],
    crowd_batch_t batches[CROWD_NUM_HELMETS][CROWD_NUM_LODS]);
// Body, helmet and cape in a single mesh, but only the cape for the highest level of detail (0).
// The other parts are the same as in the regular knight.
void crowd_mesh_build(mesh_t* m, int helmet, int lod);
