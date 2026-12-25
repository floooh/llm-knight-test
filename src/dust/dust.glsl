// LLM maintained
// Draws the puffs with instancing. The instances are written on the CPU, or by dust_compute.glsl.
@include ../render/common.glsl
@include ../render/toon.glsl

@block vs_dust
in vec3 pos;
in vec4 inst;       // xyz: position, w: size

vec4 puff_pos() {
    return vec4(inst.xyz + pos * inst.w, 1.0);
}
@end

@vs vs_dust_shadow
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_dust
void main() {
    gl_Position = light_view_proj * puff_pos();
}
@end
@program dust_shadow vs_dust_shadow fs_shadow

@vs vs_dust_toon
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_shadowpos
@include_block vs_dust
in vec4 normal;
in vec4 color0;
out vec3 world_pos;
out vec3 world_normal;
out vec4 light_pos;
out vec3 color;
out float material;
void main() {
    vec4 wp = puff_pos();
    world_pos = wp.xyz;
    world_normal = normal.xyz;
    light_pos = shadow_pos(wp);
    color = to_linear(color0.xyz);
    material = 0.0;
    gl_Position = view_proj * wp;
}
@end
@program dust_toon vs_dust_toon fs_toon

@vs vs_dust_outline
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_outline_color
@include_block vs_dust
in vec4 onormal;
in vec4 color0;
out vec3 color;
void main() {
    vec4 wp = puff_pos();
    float dist = (view_proj * wp).w;
    wp.xyz += normalize(onormal.xyz) * outline_color.w * min(dist, 9.0) * onormal.w;
    color = shade_outline(color0.xyz, dist);
    gl_Position = view_proj * wp;
}
@end
@program dust_outline vs_dust_outline fs_outline
