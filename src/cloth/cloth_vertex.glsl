// LLM maintained
// For vertex shaders which draw a cloth with the vertices from cloth_mesh.c.
// NOTE: uses the slots view 2 and sampler 1
@block vs_cloth
@sampler_type data_smp nonfiltering
layout(binding=1) uniform sampler data_smp;

const int CLOTH_BONE = 255;     // keep in sync with cloth_mesh.h

#if defined(USE_COMPUTE)
struct cloth_item { vec4 pos; vec4 normal; };
layout(binding=2) readonly buffer cloth_points { cloth_item points[]; };

// position of a point which is moved along the normal
vec3 cloth_point(int piece, ivec2 size, ivec2 cr, float dist, out vec3 n) {
    ivec2 c = clamp(cr, ivec2(0), size - 1);
    int idx = (piece * size.y + c.y) * size.x + c.x;
    n = points[idx].normal.xyz;
    return points[idx].pos.xyz + n * dist;
}
#else
@image_sample_type cloth_points unfilterable_float
layout(binding=2) uniform texture2D cloth_points;
const uint CLOTH_TILES_X = 32u; // keep in sync with cloth.h

vec3 cloth_pos(ivec2 origin, ivec2 size, ivec2 cr) {
    return texelFetch(sampler2D(cloth_points, data_smp), origin + clamp(cr, ivec2(0), size - 1), 0).xyz;
}

// position of a point which is moved along the normal
vec3 cloth_point(int piece, ivec2 size, ivec2 cr, float dist, out vec3 n) {
    // unsigned, because the HLSL compiler warns about slow signed divisions
    uint idx = uint(piece);
    ivec2 origin = ivec2(idx % CLOTH_TILES_X, idx / CLOTH_TILES_X) * size;
    vec3 down = cloth_pos(origin, size, cr + ivec2(0, 1)) - cloth_pos(origin, size, cr - ivec2(0, 1));
    vec3 side = cloth_pos(origin, size, cr + ivec2(1, 0)) - cloth_pos(origin, size, cr - ivec2(1, 0));
    n = normalize(cross(down, side));
    return cloth_pos(origin, size, cr) + n * dist;
}
#endif

// 'size' is the number of columns and rows, 'pos' has the column, row and distance from the center of the
// cloth, 'side' is skin.y. Returns the world space position.
vec3 cloth_vertex(int piece, ivec2 size, vec3 pos, uint side, out vec3 n) {
    ivec2 cr = ivec2(pos.xy);
    vec2 f = pos.xy - vec2(cr);
    vec3 p = cloth_point(piece, size, cr, pos.z, n);
    if (f.x > 0.0 || f.y > 0.0) {
        // in between four points
        vec3 n10, n01, n11;
        vec3 p10 = cloth_point(piece, size, cr + ivec2(1, 0), pos.z, n10);
        vec3 p01 = cloth_point(piece, size, cr + ivec2(0, 1), pos.z, n01);
        vec3 p11 = cloth_point(piece, size, cr + ivec2(1, 1), pos.z, n11);
        p = mix(mix(p, p10, f.x), mix(p01, p11, f.x), f.y);
        n = normalize(mix(mix(n, n10, f.x), mix(n01, n11, f.x), f.y));
    }
    n *= side == 0u ? 1.0 : -1.0;
    return p;
}
@end
