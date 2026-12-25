// LLM maintained
//------------------------------------------------------------------------------
//  Cloth simulation. Each piece of cloth has a tile in a float texture with one texel
//  per point (world space position). There are no compute shaders in WebGL2, so this
//  happens in fragment shaders:
//
//  - a 'reset' pass moves new pieces into the rest shape, only when needed
//  - one 'integrate' pass moves the points, and attaches the first row
//  - multiple 'solve' passes pull neighbours back to their distance, and push the points
//    out of the capsules
//------------------------------------------------------------------------------
@ctype vec4 vec4_t

@vs vs_fullscreen
void main() {
    vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2) * 2.0 - 1.0;
    gl_Position = vec4(p, 0.5, 1.0);
}
@end

@block fs_common
const int TILES_X = 32;     // keep in sync with cloth.h

// positions of all pieces
@image_sample_type cloth_tex unfilterable_float
layout(binding=0) uniform texture2D cloth_tex;
// one row per piece, see upload_pieces() in cloth.c
@image_sample_type data_tex unfilterable_float
layout(binding=2) uniform texture2D data_tex;
// rest shape, one texel per point
@image_sample_type rest_tex unfilterable_float
layout(binding=3) uniform texture2D rest_tex;
@sampler_type smp nonfiltering
layout(binding=0) uniform sampler smp;

vec4 piece_data(int x, int piece) { return texelFetch(sampler2D(data_tex, smp), ivec2(x, piece), 0); }
vec3 rest_pos(ivec2 cr) { return texelFetch(sampler2D(rest_tex, smp), cr, 0).xyz; }
// rest position in world space
vec3 attached_pos(ivec2 cr, int piece) {
    vec4 v = vec4(rest_pos(cr), 1.0);
    return vec3(dot(piece_data(0, piece), v), dot(piece_data(1, piece), v), dot(piece_data(2, piece), v));
}
vec3 cloth_pos(ivec2 texel) { return texelFetch(sampler2D(cloth_tex, smp), texel, 0).xyz; }
// unsigned, because the HLSL compiler warns about slow signed divisions
ivec2 tile_at(ivec2 texel, ivec2 size) { return ivec2(uvec2(texel) / uvec2(size)); }
// the first row doesn't move freely, and optionally the first column
bool is_attached(ivec2 cr, float attach_side) { return cr.y == 0 || (cr.x == 0 && attach_side > 0.5); }
@end

@fs fs_reset
@include_block fs_common
layout(binding=0) uniform reset_params {
    vec2 range;             // first and end of the pieces, all others are not changed
};
out vec4 frag_pos;

void main() {
    ivec2 size = textureSize(sampler2D(rest_tex, smp), 0);
    ivec2 texel = ivec2(gl_FragCoord.xy);
    ivec2 tile = tile_at(texel, size);
    int piece = tile.y * TILES_X + tile.x;
    if (float(piece) < range.x || float(piece) >= range.y) { discard; }
    frag_pos = vec4(attached_pos(texel - tile * size, piece), 1.0);
}
@end
@program cloth_reset vs_fullscreen fs_reset

@fs fs_integrate
@include_block fs_common
layout(binding=0) uniform integrate_params {
    float dt;
    float inv_prev_dt;
    float wind;
    float attach_side;
};
@image_sample_type prev_tex unfilterable_float
layout(binding=1) uniform texture2D prev_tex;
out vec4 frag_pos;

void main() {
    ivec2 size = textureSize(sampler2D(rest_tex, smp), 0);
    ivec2 texel = ivec2(gl_FragCoord.xy);
    ivec2 tile = tile_at(texel, size);
    ivec2 cr = texel - tile * size;     // column and row in the cloth
    int piece = tile.y * TILES_X + tile.x;
    if (is_attached(cr, attach_side)) {
        frag_pos = vec4(attached_pos(cr, piece), 1.0);
        return;
    }
    vec3 p = cloth_pos(texel);
    vec3 vel = (p - texelFetch(sampler2D(prev_tex, smp), texel, 0).xyz) * inv_prev_dt;
    vec4 accel_time = piece_data(3, piece);
    float time = accel_time.w;
    // gentle gusts plus air drag
    float gust = sin(time * 1.7 + p.x * 1.3) + 0.6 * sin(time * 4.1 + float(cr.x) * 0.6 + float(cr.y) * 0.35);
    vec3 acc = (vec3(0.25, 0.05, 0.12) * gust * wind - vel) * 2.6;
    acc += vec3(0.0, -7.5, 0.0) + accel_time.xyz;
    frag_pos = vec4(p + vel * dt + acc * dt * dt, 1.0);
}
@end
@program cloth_integrate vs_fullscreen fs_integrate

@fs fs_solve
@include_block fs_common
layout(binding=0) uniform solve_params {
    float collide;          // 1: also push the points out of the capsules
    float attach_side;
};
out vec4 frag_pos;

vec3 push_capsule(vec3 p, vec3 a, vec3 b, float r) {
    vec3 ab = b - a;
    vec3 c = a + ab * clamp(dot(p - a, ab) / max(dot(ab, ab), 0.000001), 0.0, 1.0);
    vec3 d = p - c;
    float l = length(d);
    return (l < r && l > 0.00001) ? c + d * (r / l) : p;
}

void main() {
    ivec2 size = textureSize(sampler2D(rest_tex, smp), 0);
    ivec2 texel = ivec2(gl_FragCoord.xy);
    ivec2 tile = tile_at(texel, size);
    ivec2 origin = tile * size;
    ivec2 cr = texel - origin;
    int piece = tile.y * TILES_X + tile.x;
    vec3 p = cloth_pos(texel);
    if (is_attached(cr, attach_side)) {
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
        if (n.x < 0 || n.y < 0 || n.x >= size.x || n.y >= size.y) { continue; }
        vec3 to = cloth_pos(origin + n) - p;
        float dist = max(length(to), 0.00001);
        // attached points don't move, their neighbours need to go the entire way
        float share = is_attached(n, attach_side) ? 1.0 : 0.5;
        sum += to * (weight * share * (dist - distance(rest_pos(n), rest)) / dist);
        weights += weight;
    }
    p += sum * (2.4 / weights);
    // the distance to the first row is limited too, this prevents stretching with few passes
    vec3 top = cloth_pos(ivec2(texel.x, origin.y));
    vec3 to_top = p - top;
    float max_dist = distance(rest, rest_pos(ivec2(cr.x, 0)));
    p = top + to_top * min(max_dist / max(length(to_top), 0.00001), 1.0);
    if (collide > 0.5) {
        int num_capsules = (textureSize(sampler2D(data_tex, smp), 0).x - 4) >> 1;
        for (int i = 0; i < num_capsules; i++) {
            vec4 a = piece_data(4 + i * 2, piece);  // w: radius
            p = push_capsule(p, a.xyz, piece_data(5 + i * 2, piece).xyz, a.w);
        }
        p.y = max(p.y, 0.02);  // the floor
    }
    frag_pos = vec4(p, 1.0);
}
@end
@program cloth_solve vs_fullscreen fs_solve
