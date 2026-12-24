// DISCLAIMER: this file is LLM generated
#pragma once
// All knights: the first one is controlled by the player, the others by a simple AI. Each knight
// is fully simulated on the CPU (except the cape) and gets its commands from a knight_input_t.
#include "knight.h"

#define NUM_HELMETS (2)
#define CROWD_RADIUS (46.0f)    // the knights stay inside

// The current pose of a knight, one row in the pose texture (RGBA32F pixels):
//  - 3 texels per bone (transposed 4x3 matrix)
//  - points for the cape collision: hips, chest, head, left and right hip, knee and ankle
//  - direction behind the back, w: time
#define POSE_WIDTH (NUM_BONES * 3 + 10)
typedef struct { float x, y, z, w; } texel_t;

// per-instance vertex data
typedef struct {
    float knight;               // index
    float tint[3];              // color of tabard and shield (linear)
} instance_t;

typedef struct { int first, num; } batch_t;

typedef struct {
    vec3_t eye, right, up, fwd;
    float tan_x, tan_y;         // tan(fov/2)
} crowd_view_t;

void crowd_init(int num);       // including the player
knight_t* crowd_knights(void);
// The first knight is also controlled by the AI if 'player_input' is 0, and the others
// are only updated if 'all' is true.
void crowd_update(const knight_input_t* player_input, bool all, float dt);
void crowd_write_poses(int num, texel_t* out);
// Collects the visible knights sorted by helmet and level of detail. The player is always
// the first instance, and not part of the batches.
int crowd_visible(
    int num, int player_helmet, const crowd_view_t* view, instance_t out[MAX_KNIGHTS],
    batch_t batches[NUM_HELMETS][NUM_LODS]
);
