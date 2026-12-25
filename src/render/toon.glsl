// LLM maintained
// The look of all meshes: toon shading with outlines. The vertex shaders are up to the content, needs common.glsl.
@fs fs_shadow
void main() { }
@end

@fs fs_toon
@include_block fs_common
in vec3 world_pos;
in vec3 world_normal;
in vec4 light_pos;
in vec3 color;
in float material;
out vec4 frag_color;
void main() {
    vec3 n = normalize(world_normal);
    vec3 v = normalize(eye_pos.xyz - world_pos);
    vec3 l = light_dir.xyz;
    float ndl = dot(n, l);
    float shadow = sample_shadow(light_pos, 0.0015);
    // two-tone ramp with a softer third step
    float lit = min(smoothstep(0.0, shadow_color.w, ndl), shadow);
    float ramp = lit * (0.82 + 0.18 * smoothstep(0.55, 0.65, ndl));
    vec3 sky = mix(vec3(0.75, 0.70, 0.62), vec3(1.0), n.y * 0.5 + 0.5);
    vec3 c = color * mix(shadow_color.xyz * sky, light_color.xyz, ramp);

    float metal = (material > 0.5 && material < 1.5) ? 1.0 : 0.0;
    vec3 h = normalize(l + v);
    float ndh = max(dot(n, h), 0.0);
    // painted-on environment reflection: dark band below the horizon, bright sky above
    vec3 r = reflect(-v, n);
    float band = smoothstep(-0.05, 0.12, r.y) - 0.55 * smoothstep(0.35, 0.60, r.y) + 0.35 * smoothstep(0.80, 0.90, r.y);
    c *= mix(1.0, 0.72 + 0.50 * band, metal * effects.y);
    float spec_metal = smoothstep(0.955, 0.975, ndh) * 0.9 + smoothstep(0.80, 0.95, ndh) * 0.18;
    float spec_cloth = smoothstep(0.90, 1.0, ndh) * 0.06;
    c += mix(vec3(spec_cloth), (color * 0.5 + 0.5) * spec_metal, metal) * lit * effects.x;
    // rim light
    float fresnel = 1.0 - max(dot(n, v), 0.0);
    float rim = smoothstep(0.62, 0.78, fresnel) * smoothstep(-0.4, 0.5, n.y + ndl * 0.5);
    c += rim * mix(color, vec3(0.8, 0.9, 1.0), 0.35) * (0.16 + 0.20 * lit) * effects.z;

    if (material > 1.5) { c = color; }
    frag_color = to_srgb(fog(c, world_pos));
}
@end

//=== inverted hull outlines ==================================================
@block vs_outline_color
vec3 shade_outline(vec3 srgb, float dist) {
    vec3 c = to_linear(srgb) * outline_color.xyz;
    // same fog as in fs_common, without it the outlines would be very dominant in the distance
    vec4 range = outline_fog_range;
    return mix(c, outline_fog_color.xyz, range.z * smoothstep(range.x, range.y, dist));
}
@end
@fs fs_outline
in vec3 color;
out vec4 frag_color;
void main() {
    // abs() for the same reason as in to_linear()
    frag_color = vec4(pow(abs(color), vec3(1.0 / 2.2)), 1.0);
}
@end

//=== vertex shaders for animated meshes ======================================
// These need a block with:
//  - in vec3 pos, in uvec4 skin (w: material, not needed for shadows), in vec4 inst (yzw: tint color)
//  - vec3 animate(inout vec3 n), which returns the world space position and transforms the normal
@block vs_animated_shadow
void main() {
    vec3 n = vec3(0.0);
    gl_Position = light_view_proj * vec4(animate(n), 1.0);
}
@end

@block vs_animated_toon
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
    color = normal.w > 0.0 ? inst.yzw * normal.w : to_linear(color0.xyz);
    material = float(skin.w);
    gl_Position = view_proj * wp;
}
@end

@block vs_animated_outline
in vec4 onormal;
in vec4 color0;
out vec3 color;
void main() {
    vec3 n = onormal.xyz;
    vec4 wp = vec4(animate(n), 1.0);
    float dist = (view_proj * wp).w;
    wp.xyz += normalize(n) * outline_color.w * min(dist, 9.0) * onormal.w;
    color = shade_outline(color0.xyz, dist);
    gl_Position = view_proj * wp;
}
@end
