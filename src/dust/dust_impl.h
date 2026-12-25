// LLM maintained
#pragma once
// What the CPU and the compute shader version must implement, only used by dust.c.
#include "dust/dust.h"

#define DUST_MAX_BURSTS (1024)      // per frame
#define DUST_CULL_MARGIN (1.0f)     // the shadow can be visible when the puff isn't

// a puff is drawn with the next lower level of detail beyond these distances
static const float dust_lod_dist[NUM_LODS - 1] = { 10.0f, 22.0f };

// per-instance vertex data
typedef struct {
    float pos[3], size;
} dust_instance_t;

void dust_sim_init(const render_mesh_t* mesh);
void dust_sim_update(const dust_burst_t* bursts, int num_bursts, const render_view_t* view, float dt);
// the pipeline is already set
void dust_sim_draw(render_stage_t stage, const render_mesh_t* mesh);
