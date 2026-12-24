// LLM maintained
//------------------------------------------------------------------------------
//  Cloth simulation for the capes. Each knight has a tile in a float texture with
//  one texel per cloth point (world space position). There are no compute shaders in
//  WebGL2, so this happens in fragment shaders:
//
//  - one 'integrate' pass moves the points, and attaches the first row to the shoulders
//  - multiple 'solve' passes pull neighbours back to their distance, and push the points
//    out of the body
//------------------------------------------------------------------------------
@ctype vec4 vec4_t

@vs vs_fullscreen
void main() {
    vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2) * 2.0 - 1.0;
    gl_Position = vec4(p, 0.5, 1.0);
}
@end

@block fs_common
// keep in sync with cape.h, and the pose texture in knight_render.c
const ivec2 SIZE = ivec2(16, 14);
const int TILES_X = 32;
const int CHEST_X = 2 * 3;
const int BODY_X = 39 * 3;

@image_sample_type cape_tex unfilterable_float
layout(binding=0) uniform texture2D cape_tex;
@image_sample_type pose_tex unfilterable_float
layout(binding=2) uniform texture2D pose_tex;
@image_sample_type rest_tex unfilterable_float
layout(binding=3) uniform texture2D rest_tex;
@sampler_type smp nonfiltering
layout(binding=0) uniform sampler smp;

vec4 pose_texel(int x, int knight) { return texelFetch(sampler2D(pose_tex, smp), ivec2(x, knight), 0); }
vec3 rest_pos(ivec2 cr) { return texelFetch(sampler2D(rest_tex, smp), cr, 0).xyz; }
vec3 cape_pos(ivec2 texel) { return texelFetch(sampler2D(cape_tex, smp), texel, 0).xyz; }
@end

@fs fs_integrate
@include_block fs_common
layout(binding=0) uniform integrate_params {
    float dt;
    float inv_prev_dt;
    float first_reset;      // the capes of this and all following knights start in the rest pose...
    float first_still;      // ...without velocity
};
@image_sample_type prev_tex unfilterable_float
layout(binding=1) uniform texture2D prev_tex;
out vec4 frag_pos;

void main() {
    ivec2 texel = ivec2(gl_FragCoord.xy);
    ivec2 tile = texel / SIZE;
    ivec2 cr = texel - tile * SIZE;     // column and row in the cape
    int knight = tile.y * TILES_X + tile.x;
    if (cr.y == 0 || float(knight) >= first_reset) {
        vec4 v = vec4(rest_pos(cr), 1.0);
        frag_pos = vec4(dot(pose_texel(CHEST_X, knight), v), dot(pose_texel(CHEST_X + 1, knight), v), dot(pose_texel(CHEST_X + 2, knight), v), 1.0);
        return;
    }
    vec3 p = cape_pos(texel);
    vec3 vel = vec3(0.0);
    if (float(knight) < first_still) { vel = (p - texelFetch(sampler2D(prev_tex, smp), texel, 0).xyz) * inv_prev_dt; }
    vec4 back = pose_texel(BODY_X + 9, knight);     // w: time
    // gentle gusts plus air drag
    float gust = sin(back.w * 1.7 + p.x * 1.3) + 0.6 * sin(back.w * 4.1 + float(cr.x) * 0.6 + float(cr.y) * 0.35);
    vec3 acc = (vec3(0.25, 0.05, 0.12) * gust - vel) * 2.6;
    acc += vec3(0.0, -7.5, 0.0) + back.xyz * 0.7;
    frag_pos = vec4(p + vel * dt + acc * dt * dt, 1.0);
}
@end
@program cape_integrate vs_fullscreen fs_integrate

@fs fs_solve
@include_block fs_common
layout(binding=0) uniform solve_params {
    float collide;          // 1: also push the points out of the body
};
out vec4 frag_pos;

vec3 push_sphere(vec3 p, vec3 c, float r) {
    vec3 d = p - c;
    float l = length(d);
    return (l < r && l > 0.00001) ? c + d * (r / l) : p;
}

vec3 push_capsule(vec3 p, vec3 a, vec3 b, float r) {
    vec3 ab = b - a;
    float t = clamp(dot(p - a, ab) / max(dot(ab, ab), 0.000001), 0.0, 1.0);
    return push_sphere(p, a + ab * t, r);
}

void main() {
    ivec2 texel = ivec2(gl_FragCoord.xy);
    ivec2 tile = texel / SIZE;
    ivec2 origin = tile * SIZE;
    ivec2 cr = texel - origin;
    int knight = tile.y * TILES_X + tile.x;
    vec3 p = cape_pos(texel);
    if (cr.y == 0) {
        frag_pos = vec4(p, 1.0);
        return;
    }
    // Keep the distance to 12 neighbours. All points move at the same time, so each one only moves
    // by the weighted average of its corrections.
    vec3 rest = rest_pos(cr);
    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int i = 0; i < 12; i++) {
        // neighbours, diagonal neighbours, and against bending the second next neighbours
        ivec2 d;
        float weight;
        if (i < 4) { d = ivec2(i < 2 ? 1 : 0, i < 2 ? 0 : 1); weight = 1.0; }
        else if (i < 8) { d = ivec2(1, i < 6 ? 1 : -1); weight = 0.5; }
        else { d = ivec2(i < 10 ? 2 : 0, i < 10 ? 0 : 2); weight = i < 10 ? 0.35 : 0.12; }
        if ((i & 1) == 1) { d = -d; }
        ivec2 n = cr + d;
        if (n.x < 0 || n.y < 0 || n.x >= SIZE.x || n.y >= SIZE.y) { continue; }
        vec3 to = cape_pos(origin + n) - p;
        float dist = max(length(to), 0.00001);
        // the points in the first row don't move, their neighbours need to go the entire way
        float share = n.y == 0 ? 1.0 : 0.5;
        sum += to * (weight * share * (dist - distance(rest_pos(n), rest)) / dist);
        weights += weight;
    }
    p += sum * (2.4 / weights);
    // the distance to the shoulders is limited too, this prevents stretching with few passes
    vec3 top = cape_pos(ivec2(texel.x, origin.y));
    vec3 to_top = p - top;
    float max_dist = distance(rest, rest_pos(ivec2(cr.x, 0)));
    p = top + to_top * min(max_dist / max(length(to_top), 0.00001), 1.0);
    if (collide > 0.5) {
        vec3 hips = pose_texel(BODY_X, knight).xyz;
        p = push_capsule(p, hips, pose_texel(BODY_X + 1, knight).xyz, 0.245);
        p = push_sphere(p, hips, 0.285);
        p = push_sphere(p, pose_texel(BODY_X + 2, knight).xyz, 0.415);
        for (int i = 0; i < 2; i++) {
            vec3 knee = pose_texel(BODY_X + 4 + i * 3, knight).xyz;
            p = push_capsule(p, pose_texel(BODY_X + 3 + i * 3, knight).xyz, knee, 0.135);
            p = push_capsule(p, knee, pose_texel(BODY_X + 5 + i * 3, knight).xyz, 0.125);
        }
        p.y = max(p.y, 0.02);
    }
    frag_pos = vec4(p, 1.0);
}
@end
@program cape_solve vs_fullscreen fs_solve
