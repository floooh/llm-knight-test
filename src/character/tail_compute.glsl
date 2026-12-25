// LLM maintained
//------------------------------------------------------------------------------
//  Simulates the tails in a compute shader, with one invocation per character. This is the same as in
//  tail_cpu.c, but it runs once per frame. The small steps in between follow the head from its last
//  position to the new one.
//------------------------------------------------------------------------------
@ctype vec4 vec4_t

@cs cs_tail
#define NUM_TAIL 4          // keep in sync with shape.h
#define NUM_POINTS 5
#define MAX_TYPES 4         // keep in sync with character.h
layout(local_size_x=64, local_size_y=1, local_size_z=1) in;

layout(binding=0) uniform tail_params {
    int num_characters;
    int num_steps;          // 0: the simulation is paused, only reset tails
    int first_reset;        // these tails start in the rest shape
    int end_reset;
    float dt;               // of a single step
    // for each character type
    vec4 type_rest[MAX_TYPES * NUM_POINTS];     // relative to the head
    vec4 type_joint[MAX_TYPES];                 // position of the head in the rest pose
    vec4 type_physics[MAX_TYPES];               // xy: stiffness, zw: damping, from the root to the tip
};

// bone frame of the head, and the character type in pos.w
struct tail_head {
    vec4 x;
    vec4 y;
    vec4 z;
    vec4 pos;
};
struct tail_sim {
    tail_head head;         // in the last frame
    vec4 pos[NUM_POINTS];
    vec4 vel[NUM_POINTS];
};
struct tail_bone_row { vec4 value; };           // same as tail_row in character.glsl

layout(binding=0) readonly buffer tail_heads { tail_head heads[]; };
layout(binding=1) buffer tail_sims { tail_sim sims[]; };
layout(binding=2) buffer tail_out { tail_bone_row out_rows[]; };

vec3 pos[NUM_POINTS];
vec3 vel[NUM_POINTS];

vec3 safe_normalize(vec3 v) {
    return v / max(length(v), 0.000001);
}

vec3 rest_pos(int type, int i) {
    return type_rest[type * NUM_POINTS + i].xyz;
}

vec3 to_world(tail_head head, vec3 p) {
    return head.x.xyz * p.x + head.y.xyz * p.y + head.z.xyz * p.z + head.pos.xyz;
}

tail_head mix_heads(tail_head a, tail_head b, float t) {
    tail_head res;
    res.x = mix(a.x, b.x, t);
    res.y = mix(a.y, b.y, t);
    res.z = mix(a.z, b.z, t);
    res.pos = mix(a.pos, b.pos, t);
    return res;
}

void move_points(tail_head head, int type) {
    vec3 up = safe_normalize(head.y.xyz);
    float min_height = rest_pos(type, NUM_TAIL).y;      // the tip is the lowest point
    pos[0] = to_world(head, rest_pos(type, 0));
    vel[0] = vec3(0.0);
    for (int i = 1; i < NUM_POINTS; i++) {
        vec3 goal = to_world(head, rest_pos(type, i));
        float t = float(i) / float(NUM_TAIL);
        float stiffness = mix(type_physics[type].x, type_physics[type].y, t);
        float damping = mix(type_physics[type].z, type_physics[type].w, t);
        vec3 v = vel[i] + ((goal - pos[i]) * stiffness - vel[i] * damping) * dt;
        vec3 p = pos[i] + v * dt;
        // keep the segment length, and don't dip into the head
        float len = distance(rest_pos(type, i), rest_pos(type, i - 1));
        float max_offset = 0.55 * distance(rest_pos(type, i), rest_pos(type, 0));
        for (int k = 0; k < 2; k++) {
            // don't fold up when the character gets hit
            vec3 offset = p - goal;
            p = goal + offset * min(1.0, max_offset / max(length(offset), 0.001));
            float height = dot(p - head.pos.xyz, up);
            p += up * max(min_height - height, 0.0);
            p = pos[i - 1] + safe_normalize(p - pos[i - 1]) * len;
        }
        vel[i] = (p - pos[i]) / dt;
        pos[i] = p;
    }
}

// orthonormal frame with the Y axis along the segment
mat3 segment_frame(vec3 x_hint, vec3 d) {
    vec3 y = safe_normalize(d);
    vec3 x = cross(y, cross(x_hint, d));
    if (length(x) < 0.0001) {
        x = cross(y, vec3(0.01, 0.1, 1.0));
    }
    x = normalize(x);
    return mat3(x, y, cross(x, y));
}

void main() {
    int idx = int(gl_GlobalInvocationID.x);
    if (idx < num_characters) {
        tail_head head = heads[idx];
        tail_head prev_head = sims[idx].head;
        int type = int(head.pos.w);
        bool reset = idx >= first_reset && idx < end_reset;
        for (int i = 0; i < NUM_POINTS; i++) {
            pos[i] = reset ? to_world(head, rest_pos(type, i)) : sims[idx].pos[i].xyz;
            vel[i] = reset ? vec3(0.0) : sims[idx].vel[i].xyz;
        }
        if (reset) {
            prev_head = head;
        }
        for (int i = 0; i < num_steps; i++) {
            move_points(mix_heads(prev_head, head, float(i + 1) / float(num_steps)), type);
        }
        sims[idx].head = head;
        for (int i = 0; i < NUM_POINTS; i++) {
            sims[idx].pos[i] = vec4(pos[i], 1.0);
            sims[idx].vel[i] = vec4(vel[i], 0.0);
        }
        // from the rest pose to world space, as transposed 4x3 matrices
        for (int i = 0; i < NUM_TAIL; i++) {
            // The rest frame of each segment doesn't line up with the bone axes, so map one segment frame to the
            // other. The meshes are relative to the feet, not to the head.
            mat3 rest = segment_frame(vec3(1.0, 0.0, 0.0), rest_pos(type, i + 1) - rest_pos(type, i));
            mat3 cur = segment_frame(head.x.xyz, pos[i + 1] - pos[i]);
            mat3 rot = cur * transpose(rest);
            vec3 joint = rest_pos(type, i) + type_joint[type].xyz;
            vec3 offset = pos[i] - rot * joint;
            for (int row = 0; row < 3; row++) {
                out_rows[(idx * NUM_TAIL + i) * 3 + row].value =
                    vec4(rot[0][row], rot[1][row], rot[2][row], offset[row]);
            }
        }
    }
}
@end
@program tail_simulate cs_tail
