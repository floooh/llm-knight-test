// LLM maintained
//------------------------------------------------------------------------------
//  Dust simulation in compute shaders:
//
//  - 'dust_clear' starts new lists of visible puffs, one per level of detail
//  - 'dust_emit' creates new puffs, with one workgroup per burst
//  - 'dust_move' moves all puffs, and adds the visible ones to the lists
//
//  The lists are used as instance buffers. Only the GPU knows how long they are, this goes into the
//  arguments of the indirect draw calls.
//------------------------------------------------------------------------------
@ctype vec4 vec4_t

@block cs_dust
const int NUM_LODS = 3;         // keep in sync with mesh.h
const int MAX_PUFFS = 16384;    // keep in sync with dust_compute.c

// dead when age >= life
struct dust_puff {
    vec4 pos;               // w: age
    vec4 vel;               // w: life
    vec4 look;              // x: size, y: random number for the turbulence
};
struct dust_visible { vec4 pos; };      // w: size, same as dust_instance_t

// same as sg_draw_indirect_indexed_args
struct dust_draw_args {
    uint num_elements;
    uint num_instances;
    uint base_element;
    int base_vertex;
    uint base_instance;
};
@end

@cs cs_dust_clear
@include_block cs_dust
layout(local_size_x=32, local_size_y=1, local_size_z=1) in;  // sokol-shdc needs a multiple of 32
layout(binding=0) uniform dust_clear_params {
    ivec4 elements[3];      // for each level of detail, x: first index, y: number of indices
};
layout(binding=0) buffer dust_args { dust_draw_args args[]; };

void main() {
    uint i = gl_GlobalInvocationID.x;
    if (i < uint(NUM_LODS)) {
        args[i].num_elements = uint(elements[i].y);
        args[i].num_instances = 0u;
        args[i].base_element = uint(elements[i].x);
        args[i].base_vertex = 0;
        args[i].base_instance = 0u;
    }
}
@end
@program dust_clear cs_dust_clear

@cs cs_dust_emit
@include_block cs_dust
layout(local_size_x=64, local_size_y=1, local_size_z=1) in;   // max number of puffs per burst
struct dust_gpu_burst {
    vec4 pos;               // w: speed
    float size;
    uint first;             // index of the first puff
    uint num;
    uint seed;
};
layout(binding=0) readonly buffer dust_bursts { dust_gpu_burst bursts[]; };
layout(binding=1) buffer dust_puffs { dust_puff puffs[]; };

uint rng;
void next_random() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
}

float random(float lo, float hi) {
    next_random();
    return mix(lo, hi, float(rng & 0xFFFFu) / 65536.0);
}

void main() {
    dust_gpu_burst burst = bursts[gl_WorkGroupID.x];
    uint i = gl_LocalInvocationIndex;
    if (i < burst.num) {
        // must not be zero
        rng = ((burst.seed + i) * 0x9E3779B1u) | 1u;
        next_random();
        float a = 6.2831853 * (float(i) + random(0.0, 1.0)) / float(burst.num);
        vec3 dir = vec3(cos(a), 0.0, sin(a));
        // a few big puffs between many small ones
        float big = random(0.0, 1.0);
        big = big * big * big;
        dust_puff puff;
        puff.pos = vec4(burst.pos.xyz + dir * 0.05 + vec3(0.0, 0.04, 0.0), 0.0);
        vec3 vel = dir * burst.pos.w * mix(random(0.4, 1.7), 0.8, big);
        vel.y = random(0.2, 1.0);
        puff.vel = vec4(vel, random(0.45, 0.9));
        puff.look = vec4(burst.size * mix(0.3, 1.3, big), random(0.0, 6.28), 0.0, 0.0);
        puffs[(burst.first + i) % uint(MAX_PUFFS)] = puff;
    }
}
@end
@program dust_emit cs_dust_emit

@cs cs_dust_move
@include_block cs_dust
layout(local_size_x=64, local_size_y=1, local_size_z=1) in;
layout(binding=0) uniform dust_move_params {
    // the same view as in render_is_visible()
    vec4 eye;
    vec4 right;             // w: tan(fov/2) * aspect
    vec4 up;                // w: tan(fov/2)
    vec4 fwd;
    vec2 shift;
    vec2 lod_dist;
    float cull_margin;
    float dt;
};
layout(binding=0) buffer dust_args { dust_draw_args args[]; };
layout(binding=1) buffer dust_puffs { dust_puff puffs[]; };
layout(binding=2) buffer dust_instances { dust_visible instances[]; };

// the part of the view on the axis with the direction 'axis.xyz'
bool is_inside(vec3 d, float z, vec4 axis, float axis_shift, float radius) {
    float pad = radius * sqrt(1.0 + axis.w * axis.w);
    return abs(dot(d, axis.xyz) + axis_shift * z * axis.w) < z * axis.w + pad;
}

void main() {
    uint idx = gl_GlobalInvocationID.x;
    dust_puff puff = puffs[idx];
    if (puff.pos.w < puff.vel.w) {
        puff.pos.w += dt;
        puff.vel.xyz *= exp(-4.0 * dt);
        // swirls around a bit, and rises slowly
        float phase = puff.look.y + puff.pos.w * 7.0;
        puff.vel.xyz += vec3(sin(phase), 0.35, cos(phase * 1.3)) * dt * 1.2;
        puff.pos.xyz += puff.vel.xyz * dt;
        puffs[idx] = puff;

        float t = puff.pos.w / puff.vel.w;
        float size = puff.look.x * smoothstep(-0.1, 0.25, t) * (1.0 - smoothstep(0.35, 1.0, t));
        vec3 d = puff.pos.xyz - eye.xyz;
        float z = dot(d, fwd.xyz);
        float radius = puff.look.x + cull_margin;
        bool visible = z > -radius && is_inside(d, z, right, shift.x, radius) && is_inside(d, z, up, shift.y, radius);
        if (t < 1.0 && visible) {
            float dist = length(d);
            int lod = dist < lod_dist.x ? 0 : (dist < lod_dist.y ? 1 : 2);
            uint slot = atomicAdd(args[lod].num_instances, 1u);
            instances[uint(lod * MAX_PUFFS) + slot].pos = vec4(puff.pos.xyz, size);
        }
    }
}
@end
@program dust_move cs_dust_move
