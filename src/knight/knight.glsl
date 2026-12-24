// LLM maintained
@include ../render/common.glsl
@include ../render/toon.glsl

// Skinning for the knights. The pose texture has a row for each knight with 3 texels per bone (a transposed
// 4x3 matrix), the cape texture a tile with one position per cloth point, both are in world space.
// NOTE: only has the vertex attributes which are needed by all shaders, GL drops unused
// attributes, and sokol-gfx then warns that they are missing
@block vs_knight
@image_sample_type pose_tex unfilterable_float
layout(binding=1) uniform texture2D pose_tex;
@image_sample_type cape_tex unfilterable_float
layout(binding=2) uniform texture2D cape_tex;
@sampler_type data_smp nonfiltering
layout(binding=1) uniform sampler data_smp;
in vec3 pos;
in uvec4 skin;
in vec4 inst;       // x: index of the knight, yzw: tint color

// keep in sync with cape.h
const ivec2 CAPE_SIZE = ivec2(16, 14);
const int CAPE_TILES_X = 32;

vec3 cape_pos(ivec2 origin, ivec2 cr) {
    return texelFetch(sampler2D(cape_tex, data_smp), origin + clamp(cr, ivec2(0), CAPE_SIZE - 1), 0).xyz;
}

// returns the world space position, and transforms the normal
vec3 animate(inout vec3 n) {
    int knight = int(inst.x);
    if (skin.x == 255u) {
        // cape vertex, pos.x: distance from the center of the cloth, pos.y: side
        ivec2 origin = ivec2(knight % CAPE_TILES_X, knight / CAPE_TILES_X) * CAPE_SIZE;
        ivec2 cr = ivec2(int(skin.y) % CAPE_SIZE.x, int(skin.y) / CAPE_SIZE.x);
        vec3 down = cape_pos(origin, cr + ivec2(0, 1)) - cape_pos(origin, cr - ivec2(0, 1));
        vec3 side = cape_pos(origin, cr + ivec2(1, 0)) - cape_pos(origin, cr - ivec2(1, 0));
        n = normalize(cross(down, side));
        vec3 p = cape_pos(origin, cr) + n * pos.x;
        n *= pos.y;
        return p;
    }
    vec4 rows[3];
    float w = float(skin.z) / 255.0;
    for (int i = 0; i < 3; i++) {
        rows[i] = texelFetch(sampler2D(pose_tex, data_smp), ivec2(int(skin.x) * 3 + i, knight), 0);
        if (w > 0.0) { rows[i] = mix(rows[i], texelFetch(sampler2D(pose_tex, data_smp), ivec2(int(skin.y) * 3 + i, knight), 0), w); }
    }
    n = vec3(dot(rows[0].xyz, n), dot(rows[1].xyz, n), dot(rows[2].xyz, n));
    vec4 v = vec4(pos, 1.0);
    return vec3(dot(rows[0], v), dot(rows[1], v), dot(rows[2], v));
}
@end

//=== toon shading with outlines and shadows ==================================
@vs vs_knight_shadow
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_knight
void main() {
    vec3 n = vec3(0.0);
    gl_Position = light_view_proj * vec4(animate(n), 1.0);
}
@end
@program knight_shadow vs_knight_shadow fs_shadow

@vs vs_knight_toon
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_knight
@include_block vs_shadowpos
in vec4 normal;
in vec4 color0;
out vec3 world_pos;
out vec3 world_normal;
out vec4 light_pos;
out vec3 color;
out float material;
void main() {
    vec3 n = normal.xyz;
    world_pos = animate(n);
    world_normal = n;
    vec4 wp = vec4(world_pos, 1.0);
    light_pos = shadow_pos(wp);
    color = normal.w > 0.0 ? inst.yzw * normal.w : pow(color0.xyz, vec3(2.2));
    material = float(skin.w);
    gl_Position = view_proj * wp;
}
@end
@program knight_toon vs_knight_toon fs_toon

@vs vs_knight_outline
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_outline_color
@include_block vs_knight
in vec4 onormal;
in vec4 color0;
out vec3 color;
void main() {
    vec3 n = onormal.xyz;
    vec4 wp = vec4(animate(n), 1.0);
    float dist = (view_proj * wp).w;
    wp.xyz += normalize(n) * outline.x * min(dist, 9.0) * onormal.w;
    color = outline_color(color0.xyz, dist);
    gl_Position = view_proj * wp;
}
@end
@program knight_outline vs_knight_outline fs_outline

//=== crowd shadows, projected onto the ground and multiplied with its color ==
@vs vs_ground_shadow
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_knight
out float shade;
void main() {
    vec3 n = vec3(0.0);
    vec3 p = animate(n);
    p.xz -= light.xz * (max(p.y, 0.0) / light.y);
    gl_Position = view_proj * vec4(p.x, 0.0, p.z, 1.0);
    shade = 1.0 - smoothstep(outline.y, outline.z, gl_Position.w);
    gl_Position.z -= 0.00003 * gl_Position.w;   // in front of the ground
}
@end
@fs fs_ground_shadow
in float shade;
out vec4 frag_color;
void main() {
    // the ratio between shadow and light in fs_ground, disappears in the fog
    vec3 c = mix(vec3(1.0), vec3(0.339, 0.377, 0.646), shade);
    frag_color = vec4(pow(c, vec3(1.0 / 2.2)), 1.0);
}
@end
@program ground_shadow vs_ground_shadow fs_ground_shadow

//=== sword trail =============================================================
@vs vs_trail
@glsl_options fixup_clipspace
@include_block vs_common
in vec4 pos;    // w: alpha
in float across;
out vec2 uv;
void main() {
    gl_Position = view_proj * vec4(pos.xyz, 1.0);
    uv = vec2(pos.w, across);
}
@end
@fs fs_trail
in vec2 uv;
out vec4 frag_color;
void main() {
    float a = uv.x * smoothstep(0.0, 0.9, uv.y);
    vec3 c = mix(vec3(0.45, 0.75, 1.0), vec3(1.0), smoothstep(0.45, 0.8, a));
    frag_color = vec4(c, a * 0.85);
}
@end
@program trail vs_trail fs_trail
