// LLM maintained
@include ../render/common.glsl
@include ../render/toon.glsl
@include ../cloth/cloth_vertex.glsl

@block vs_banner
in vec3 pos;
in uvec4 skin;
in vec4 inst;       // x: index of the banner, yzw: tint color

const ivec2 BANNER_SIZE = ivec2(13, 19);    // keep in sync with banner.c

vec3 animate(inout vec3 n) {
    return cloth_vertex(int(inst.x), BANNER_SIZE, pos, skin.y, n);
}
@end

@vs vs_banner_shadow
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_cloth
@include_block vs_banner
@include_block vs_animated_shadow
@end
@program banner_shadow vs_banner_shadow fs_shadow

@vs vs_banner_toon
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_shadowpos
@include_block vs_cloth
@include_block vs_banner
@include_block vs_animated_toon
@end
@program banner_toon vs_banner_toon fs_toon

@vs vs_banner_outline
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_outline_color
@include_block vs_cloth
@include_block vs_banner
@include_block vs_animated_outline
@end
@program banner_outline vs_banner_outline fs_outline
