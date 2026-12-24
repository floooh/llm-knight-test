// LLM maintained
// static meshes and the sky
@include common.glsl
@include toon.glsl

//=== static meshes ===========================================================
@vs vs_shadow
@glsl_options fixup_clipspace
@include_block vs_common
in vec3 pos;
void main() {
    gl_Position = light_view_proj * vec4(pos, 1.0);
}
@end
@program shadow vs_shadow fs_shadow

@vs vs_toon
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_shadowpos
in vec3 pos;
in vec4 normal;
in vec4 color0;
in uvec4 skin;     // w: material
out vec3 world_pos;
out vec3 world_normal;
out vec4 light_pos;
out vec3 color;
out float material;
void main() {
    vec4 wp = vec4(pos, 1.0);
    world_pos = pos;
    world_normal = normal.xyz;
    light_pos = shadow_pos(wp);
    color = pow(color0.xyz, vec3(2.2));
    material = float(skin.w);
    gl_Position = view_proj * wp;
}
@end
@program toon vs_toon fs_toon

@vs vs_outline
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_outline_color
in vec3 pos;
in vec4 onormal;
in vec4 color0;
out vec3 color;
void main() {
    vec4 wp = vec4(pos, 1.0);
    float dist = (view_proj * wp).w;
    wp.xyz += normalize(onormal.xyz) * outline_color.w * min(dist, 9.0) * onormal.w;
    color = shade_outline(color0.xyz, dist);
    gl_Position = view_proj * wp;
}
@end
@program outline vs_outline fs_outline

//=== sky =====================================================================
@vs vs_sky
out vec2 ndc;
void main() {
    ndc = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 1.0, 1.0);  // at the far plane
}
@end
@fs fs_sky
@include_block fs_common
in vec2 ndc;
out vec4 frag_color;
void main() {
    vec3 d = normalize(cam_fwd.xyz + cam_right.xyz * ndc.x + cam_up.xyz * ndc.y);
    vec3 c = mix(horizon.xyz, zenith.xyz, smoothstep(-0.02, 0.42, d.y));
    // sun with a hard cartoon disc and soft glow
    float s = max(dot(d, light_dir.xyz), 0.0);
    c += vec3(1.0, 0.85, 0.55) * (pow(s, 40.0) * 0.25 + smoothstep(0.9965, 0.9972, s));
    frag_color = to_srgb(c);
}
@end
@program sky vs_sky fs_sky
