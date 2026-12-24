// LLM maintained
// Shared code for all shaders which use the parameters and the shadow map of the renderer, see render.c.
// NOTE: the slots used here (uniform blocks 0 and 1, texture 0, sampler 0) are reserved in all these shaders
@ctype mat4 mat44_t
@ctype vec4 vec4_t

@block vs_common
layout(binding=0) uniform vs_params {
    mat4 view_proj;
    mat4 light_view_proj;
    vec4 outline;       // x: outline width relative to view distance, yz: fog range
    vec4 light;         // xyz: direction to light
};
@end

@block vs_shadowpos
vec4 shadow_pos(vec4 world_pos) {
    vec4 p = light_view_proj * world_pos;
    #if !SOKOL_GLSL
        p.y = -p.y;
    #endif
    return p;
}
@end

@block fs_common
layout(binding=1) uniform fs_params {
    vec4 light_dir;     // xyz: direction to light
    vec4 eye_pos;
    vec4 fog_range;     // x: start, y: end
    vec4 horizon;       // horizon/fog color (linear)
    vec4 zenith;
    vec4 cam_right;     // scaled by tan(fov/2) * aspect
    vec4 cam_up;        // scaled by tan(fov/2)
    vec4 cam_fwd;
};
layout(binding=0) uniform texture2D shadow_map;
layout(binding=0) uniform sampler shadow_smp;

const vec3 shadow_tint = vec3(0.38, 0.40, 0.62);

float sample_shadow(vec4 light_proj_pos, float bias) {
    vec3 p = light_proj_pos.xyz / light_proj_pos.w;
    vec3 sm = vec3((p.xy + 1.0) * 0.5, p.z - bias);
    float s = 0.0;
    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            vec2 uv = sm.xy + vec2(float(x), float(y)) * (1.2 / 2048.0);
            s += texture(sampler2DShadow(shadow_map, shadow_smp), vec3(uv, sm.z));
        }
    }
    // fade out towards the shadow map border
    vec2 e = smoothstep(vec2(0.85), vec2(0.98), abs(p.xy));
    return mix(s / 9.0, 1.0, max(e.x, e.y));
}

vec3 fog(vec3 c, vec3 world_pos) {
    return mix(c, horizon.xyz, 0.9 * smoothstep(fog_range.x, fog_range.y, distance(world_pos, eye_pos.xyz)));
}

vec4 to_srgb(vec3 c) {
    return vec4(pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
@end
