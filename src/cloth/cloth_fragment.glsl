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
@include cloth_physics.glsl

@vs vs_fullscreen
void main() {
    vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2) * 2.0 - 1.0;
    gl_Position = vec4(p, 0.5, 1.0);
}
@end

@block fs_data
const int TILES_X = 32;     // keep in sync with cloth.h

// positions of all pieces
@image_sample_type cloth_tex unfilterable_float
layout(binding=0) uniform texture2D cloth_tex;
// one row per piece, see cloth_pack_pieces()
@image_sample_type data_tex unfilterable_float
layout(binding=2) uniform texture2D data_tex;
// rest shape, one texel per point
@image_sample_type rest_tex unfilterable_float
layout(binding=3) uniform texture2D rest_tex;
@sampler_type smp nonfiltering
layout(binding=0) uniform sampler smp;

// the current piece, and the first texel of its tile
int piece = 0;
ivec2 origin = ivec2(0);

vec4 piece_data(int x) { return texelFetch(sampler2D(data_tex, smp), ivec2(x, piece), 0); }
vec3 rest_pos(ivec2 cr) { return texelFetch(sampler2D(rest_tex, smp), cr, 0).xyz; }
vec3 cloth_pos(ivec2 cr) { return texelFetch(sampler2D(cloth_tex, smp), origin + cr, 0).xyz; }
ivec2 cloth_size() { return textureSize(sampler2D(rest_tex, smp), 0); }

// returns the column and row of the current point
ivec2 find_point() {
    ivec2 size = cloth_size();
    ivec2 texel = ivec2(gl_FragCoord.xy);
    // unsigned, because the HLSL compiler warns about slow signed divisions
    ivec2 tile = ivec2(uvec2(texel) / uvec2(size));
    piece = tile.y * TILES_X + tile.x;
    origin = tile * size;
    return texel - origin;
}
@end

@fs fs_reset
@include_block fs_data
@include_block cloth_physics
layout(binding=0) uniform reset_params {
    vec2 range;             // first and end of the pieces, all others are not changed
};
out vec4 frag_pos;

void main() {
    ivec2 cr = find_point();
    if (float(piece) < range.x || float(piece) >= range.y) { discard; }
    frag_pos = vec4(attached_pos(cr), 1.0);
}
@end
@program cloth_reset vs_fullscreen fs_reset

@fs fs_integrate
@include_block fs_data
@include_block cloth_physics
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
    ivec2 cr = find_point();
    if (is_attached(cr, attach_side)) {
        frag_pos = vec4(attached_pos(cr), 1.0);
        return;
    }
    vec3 p = cloth_pos(cr);
    vec3 vel = (p - texelFetch(sampler2D(prev_tex, smp), origin + cr, 0).xyz) * inv_prev_dt;
    frag_pos = vec4(integrate_point(cr, p, vel, dt, wind), 1.0);
}
@end
@program cloth_integrate vs_fullscreen fs_integrate

@fs fs_solve
@include_block fs_data
@include_block cloth_physics
layout(binding=0) uniform solve_params {
    float collide;          // 1: also push the points out of the capsules
    float attach_side;
};
out vec4 frag_pos;

void main() {
    ivec2 cr = find_point();
    if (is_attached(cr, attach_side)) {
        frag_pos = vec4(cloth_pos(cr), 1.0);
        return;
    }
    vec3 p = solve_point(cr, cloth_size(), attach_side);
    if (collide > 0.5) {
        int num_capsules = (textureSize(sampler2D(data_tex, smp), 0).x - 4) >> 1;
        p = collide_point(p, num_capsules);
    }
    frag_pos = vec4(p, 1.0);
}
@end
@program cloth_solve vs_fullscreen fs_solve
