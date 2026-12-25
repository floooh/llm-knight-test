// LLM maintained
#pragma once
// Dust clouds made of small round puffs. There are two versions: dust_compute.c simulates and culls them on
// the GPU in the targets with USE_COMPUTE, and has a lot more of them. Otherwise, dust_cpu.c does this on the CPU.
#include "render/render.h"

// puffs which fly away from a point in all directions
typedef struct {
    vec3_t pos;
    int num;                    // the version with compute shaders creates a multiple of this
    float speed;
    float size;                 // radius of a puff
} dust_burst_t;

void dust_init(void);
// can be called at any time, the puffs appear with the next update
void dust_emit(const dust_burst_t* burst);
// Call once per frame outside of render passes, also when 'dt' is 0.
void dust_update(const render_view_t* view, float dt);
void dust_draw(render_stage_t stage);
