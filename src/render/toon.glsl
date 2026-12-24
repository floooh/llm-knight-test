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
    float lit = min(smoothstep(0.0, 0.10, ndl), shadow);
    float ramp = lit * (0.82 + 0.18 * smoothstep(0.55, 0.65, ndl));
    vec3 sky = mix(vec3(0.75, 0.70, 0.62), vec3(1.0), n.y * 0.5 + 0.5);
    vec3 c = color * mix(shadow_tint * sky, vec3(1.12, 1.06, 0.96), ramp);

    float metal = (material > 0.5 && material < 1.5) ? 1.0 : 0.0;
    vec3 h = normalize(l + v);
    float ndh = max(dot(n, h), 0.0);
    // painted-on environment reflection: dark band below the horizon, bright sky above
    vec3 r = reflect(-v, n);
    float band = smoothstep(-0.05, 0.12, r.y) - 0.55 * smoothstep(0.35, 0.60, r.y) + 0.35 * smoothstep(0.80, 0.90, r.y);
    c *= mix(1.0, 0.72 + 0.50 * band, metal);
    float spec_metal = smoothstep(0.955, 0.975, ndh) * 0.9 + smoothstep(0.80, 0.95, ndh) * 0.18;
    float spec_cloth = smoothstep(0.90, 1.0, ndh) * 0.06;
    c += mix(vec3(spec_cloth), (color * 0.5 + 0.5) * spec_metal, metal) * lit;
    // rim light
    float fresnel = 1.0 - max(dot(n, v), 0.0);
    float rim = smoothstep(0.62, 0.78, fresnel) * smoothstep(-0.4, 0.5, n.y + ndl * 0.5);
    c += rim * mix(color, vec3(0.8, 0.9, 1.0), 0.35) * (0.16 + 0.20 * lit);

    if (material > 1.5) { c = color; }
    frag_color = to_srgb(fog(c, world_pos));
}
@end

//=== inverted hull outlines ==================================================
@block vs_outline_color
vec3 outline_color(vec3 srgb, float dist) {
    vec3 c = pow(srgb, vec3(2.2)) * vec3(0.10, 0.08, 0.14);
    // same fog as in fs_common, without it the outlines would be very dominant in the distance
    return mix(c, vec3(0.70, 0.83, 0.88), 0.9 * smoothstep(outline.y, outline.z, dist));
}
@end
@fs fs_outline
in vec3 color;
out vec4 frag_color;
void main() {
    frag_color = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
@end
