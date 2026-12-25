// LLM maintained
//------------------------------------------------------------------------------
//  Cloth simulation in a compute shader. There is one workgroup per piece of cloth and one
//  invocation per point, so that all steps can happen in the shared memory of the workgroup:
//
//  - move the points, and attach the first row
//  - multiple 'solve' passes, see cloth_physics.glsl
//  - compute the normals, so that the vertex shaders don't need to do this
//------------------------------------------------------------------------------
@ctype vec4 vec4_t
@include cloth_physics.glsl

@cs cs_simulate
#define MAX_POINTS 256      // keep in sync with cloth_compute.c
layout(local_size_x=MAX_POINTS, local_size_y=1, local_size_z=1) in;

layout(binding=0) uniform simulate_params {
    int cols;
    int rows;
    int num_capsules;
    int num_passes;         // 0: the simulation is paused, only reset pieces
    int first_reset;        // these pieces start in the rest shape
    int end_reset;
    float dt;
    float inv_prev_dt;
    float wind;
    float attach_side;
};

struct sim_vec4 { vec4 value; };
struct sim_point { vec4 pos; vec4 normal; };    // same as in cloth_vertex.glsl

// see cloth_pack_pieces()
layout(binding=0) readonly buffer sim_pieces { sim_vec4 pieces[]; };
layout(binding=1) readonly buffer sim_rest { sim_vec4 rest[]; };
// current and previous points of all pieces
layout(binding=2) buffer sim_points { sim_point points[]; };
layout(binding=3) buffer sim_prev { sim_vec4 prev[]; };

// the solver reads from one half and writes to the other
shared vec3 shared_pos[2 * MAX_POINTS];
shared vec3 shared_rest[MAX_POINTS];

int src = 0;

int point_index(ivec2 cr) { return cr.y * cols + cr.x; }
vec4 piece_data(int x) { return pieces[int(gl_WorkGroupID.x) * (4 + 2 * num_capsules) + x].value; }
vec3 rest_pos(ivec2 cr) { return shared_rest[point_index(cr)]; }
vec3 cloth_pos(ivec2 cr) { return shared_pos[src + point_index(cr)]; }

@include_block cloth_physics

vec3 clamped_pos(ivec2 cr) { return cloth_pos(clamp(cr, ivec2(0), ivec2(cols, rows) - 1)); }

void main() {
    int piece = int(gl_WorkGroupID.x);
    int idx = int(gl_LocalInvocationIndex);
    int num_points = cols * rows;
    // Workgroups always have the same size. The invocations without a point must still take part in the barriers.
    bool has_point = idx < num_points;
    int global_idx = piece * num_points + idx;
    // unsigned, because the HLSL compiler warns about slow signed divisions
    ivec2 cr = ivec2(uint(idx) % uint(cols), uint(idx) / uint(cols));

    if (has_point) {
        shared_rest[idx] = rest[idx].value.xyz;
    }
    barrier();

    bool attached = is_attached(cr, attach_side);
    if (has_point) {
        bool reset = piece >= first_reset && piece < end_reset;
        vec3 p = points[global_idx].pos.xyz;
        vec3 vel = (p - prev[global_idx].value.xyz) * inv_prev_dt;
        if (reset) {
            p = attached_pos(cr);
            vel = vec3(0.0);
        }
        if (reset || num_passes > 0) {
            prev[global_idx].value = vec4(p, 1.0);
        }
        if (num_passes > 0) {
            p = attached ? attached_pos(cr) : integrate_point(cr, p, vel, dt, wind);
        }
        shared_pos[idx] = p;
    }
    barrier();

    for (int i = 0; i < num_passes; i++) {
        src = (i & 1) * MAX_POINTS;
        if (has_point) {
            vec3 p;
            if (attached) {
                p = cloth_pos(cr);
            } else {
                p = solve_point(cr, ivec2(cols, rows), attach_side);
                // not in each pass, this is enough
                if ((i & 1) == 1) {
                    p = collide_point(p, num_capsules);
                }
            }
            shared_pos[MAX_POINTS - src + idx] = p;
        }
        barrier();
    }

    src = (num_passes & 1) * MAX_POINTS;
    if (has_point) {
        vec3 down = clamped_pos(cr + ivec2(0, 1)) - clamped_pos(cr - ivec2(0, 1));
        vec3 side = clamped_pos(cr + ivec2(1, 0)) - clamped_pos(cr - ivec2(1, 0));
        points[global_idx].pos = vec4(cloth_pos(cr), 1.0);
        points[global_idx].normal = vec4(normalize(cross(down, side)), 0.0);
    }
}
@end
@program cloth_simulate cs_simulate
