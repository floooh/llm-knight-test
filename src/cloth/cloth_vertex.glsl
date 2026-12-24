// LLM maintained
// For vertex shaders which draw a cloth with the vertices from cloth_mesh_build().
// NOTE: uses the slots texture 2 and sampler 1
@block vs_cloth
@image_sample_type cloth_tex unfilterable_float
layout(binding=2) uniform texture2D cloth_tex;
@sampler_type data_smp nonfiltering
layout(binding=1) uniform sampler data_smp;

const int CLOTH_BONE = 255;     // keep in sync with cloth_mesh.h
const int CLOTH_TILES_X = 32;   // keep in sync with cloth.h

vec3 cloth_pos(ivec2 origin, ivec2 size, ivec2 cr) {
    return texelFetch(sampler2D(cloth_tex, data_smp), origin + clamp(cr, ivec2(0), size - 1), 0).xyz;
}

// 'size' is the number of columns and rows, 'point' is skin.y. Returns the world space position.
vec3 cloth_vertex(int piece, ivec2 size, int point, vec3 pos, out vec3 n) {
    ivec2 origin = ivec2(piece % CLOTH_TILES_X, piece / CLOTH_TILES_X) * size;
    ivec2 cr = ivec2(point % size.x, point / size.x);
    vec3 down = cloth_pos(origin, size, cr + ivec2(0, 1)) - cloth_pos(origin, size, cr - ivec2(0, 1));
    vec3 side = cloth_pos(origin, size, cr + ivec2(1, 0)) - cloth_pos(origin, size, cr - ivec2(1, 0));
    n = normalize(cross(down, side));
    // pos.x: distance from the center of the cloth, pos.y: side
    vec3 p = cloth_pos(origin, size, cr) + n * pos.x;
    n *= pos.y;
    return p;
}
@end
