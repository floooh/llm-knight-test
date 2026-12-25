// LLM maintained
#include "dust/dust_impl.h"
#include "base/rng.h"

#define MAX_PUFFS (2048)

typedef struct {
    vec3_t pos, vel;
    float age, life, size;
} puff_t;

static struct {
    puff_t puffs[MAX_PUFFS];
    int next;                   // the oldest puff is replaced first
    rng_t rng;
    sg_buffer instances;
    struct { int first, num; } batches[NUM_LODS];
} state;

void dust_sim_init(const render_mesh_t* mesh) {
    (void)mesh;
    state.rng = rng_init(0x87654321);
    state.instances = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .size = MAX_PUFFS * sizeof(dust_instance_t),
        .label = "dust-instances",
    });
}

static void emit(const dust_burst_t* burst) {
    rng_t* rng = &state.rng;
    for (int i = 0; i < burst->num; i++) {
        const float a = 2.0f * VECMATH_PI * ((float)i + rng_float(rng)) / (float)burst->num;
        const float speed = burst->speed * rng_range(rng, 0.7f, 1.3f);
        state.puffs[state.next] = (puff_t){
            .pos = vm_add(burst->pos, vec3(cosf(a) * 0.05f, 0.04f, sinf(a) * 0.05f)),
            .vel = vec3(cosf(a) * speed, rng_range(rng, 0.35f, 0.75f), sinf(a) * speed),
            .life = rng_range(rng, 0.40f, 0.65f),
            .size = burst->size * rng_range(rng, 0.7f, 1.3f),
        };
        state.next = (state.next + 1) % MAX_PUFFS;
    }
}

static void upload_instances(const render_view_t* view) {
    static dust_instance_t instances[NUM_LODS][MAX_PUFFS], sorted[MAX_PUFFS];
    int num[NUM_LODS] = { 0 };
    for (int i = 0; i < MAX_PUFFS; i++) {
        const puff_t* puff = &state.puffs[i];
        const vec3_t p = puff->pos;
        if (puff->age >= puff->life || !render_is_visible(view, p, puff->size + DUST_CULL_MARGIN)) {
            continue;
        }
        const float t = puff->age / puff->life;
        const float size = puff->size * vm_smoothstep(-0.1f, 0.25f, t) * (1.0f - vm_smoothstep(0.35f, 1.0f, t));
        const float dist = vm_length(vm_sub(p, view->eye));
        const int lod = dist < dust_lod_dist[0] ? 0 : (dist < dust_lod_dist[1] ? 1 : 2);
        instances[lod][num[lod]++] = (dust_instance_t){ .pos = { p.x, p.y, p.z }, .size = size };
    }
    int total = 0;
    for (int lod = 0; lod < NUM_LODS; lod++) {
        state.batches[lod].first = total;
        state.batches[lod].num = num[lod];
        for (int i = 0; i < num[lod]; i++) {
            sorted[total++] = instances[lod][i];
        }
    }
    if (total > 0) {
        sg_write_buffer_transient(&(sg_write_buffer_desc){
            .src.data = { sorted, (size_t)total * sizeof(dust_instance_t) },
            .dst.buffer = state.instances,
        });
    }
}

void dust_sim_update(const dust_burst_t* bursts, int num_bursts, const render_view_t* view, float dt) {
    for (int i = 0; i < num_bursts; i++) {
        emit(&bursts[i]);
    }
    for (int i = 0; i < MAX_PUFFS; i++) {
        puff_t* puff = &state.puffs[i];
        if (puff->age < puff->life) {
            puff->age += dt;
            puff->vel = vm_mul(puff->vel, 1.0f - dampf(4.0f, dt));
            puff->pos = mad3(puff->pos, puff->vel, dt);
        }
    }
    upload_instances(view);
}

void dust_sim_draw(render_stage_t stage, const render_mesh_t* mesh) {
    for (int lod = 0; lod < NUM_LODS; lod++) {
        if (state.batches[lod].num > 0) {
            render_mesh(stage, mesh, lod, &(sg_bindings){
                .vertex_buffers[1] = state.instances,
                .vertex_buffer_offsets[1] = state.batches[lod].first * (int)sizeof(dust_instance_t),
            }, state.batches[lod].num);
        }
    }
}
