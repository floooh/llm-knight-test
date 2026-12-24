// LLM maintained
@include ../render/common.glsl

//=== ground: stone arena surrounded by grass =================================
@vs vs_ground
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_shadowpos
out vec3 world_pos;
out vec4 light_pos;
void main() {
    vec2 p = vec2(gl_VertexIndex & 1, (gl_VertexIndex >> 1) & 1) * 2.0 - 1.0;
    vec4 wp = vec4(p.x * 160.0, 0.0, p.y * 160.0, 1.0);
    world_pos = wp.xyz;
    light_pos = shadow_pos(wp);
    gl_Position = view_proj * wp;
}
@end
@fs fs_ground
@include_block fs_common
in vec3 world_pos;
in vec4 light_pos;
out vec4 frag_color;

float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1,0)), f.x), mix(hash(i + vec2(0,1)), hash(i + vec2(1,1)), f.x), f.y);
}

// concentric rings of stone tiles
vec3 stone(vec2 p, float r, float px) {
    const float ring_w = 0.62;
    float ring = floor(r / ring_w);
    float rc = (ring + 0.5) * ring_w;
    float tiles = max(floor(6.2831853 * rc / 0.85), 1.0);
    float a = (atan(p.y, p.x) / 6.2831853 + 0.5 + hash(vec2(ring, 7.0))) * tiles;
    float dr = min(fract(r / ring_w), 1.0 - fract(r / ring_w)) * ring_w;
    float da = min(fract(a), 1.0 - fract(a)) / tiles * 6.2831853 * max(r, 0.05);
    if (ring < 0.5) { a = 0.0; da = 1.0; dr = ring_w - r; }   // single round center stone
    // rounded tile corners
    vec2 q = max(vec2(0.07) - vec2(dr, da), 0.0);
    float edge = 0.07 - length(q);
    float tint = hash(vec2(ring, mod(floor(a), tiles)) + 3.0);
    vec3 c = mix(vec3(0.42, 0.37, 0.32), vec3(0.56, 0.50, 0.42), tint);
    c *= 0.94 + 0.12 * noise(p * 9.0);
    c *= mix(0.86, 1.0, smoothstep(0.035, 0.045 + px, edge));
    vec3 grout = vec3(0.20, 0.17, 0.16);
    return mix(grout, c, smoothstep(0.018 - px * 0.5, 0.018 + px * 0.5, edge));
}

void main() {
    vec2 p = world_pos.xz;
    float r = length(p);
    float px = max(length(fwidth(p)), 0.0001);
    const float arena_r = 6.2;
    // the border between stone and grass is irregular, but always within these limits,
    // everywhere else only one of them needs to be computed
    const float border_min = arena_r - 0.18, border_max = arena_r + 0.18, edge_w = 0.08;
    vec3 c = vec3(0.0);
    if (r < border_max + px) { c = stone(p, r, px); }
    if (r > border_min - edge_w) {
        // grass with two-tone patches
        float gn = noise(p * 0.7) * 0.65 + noise(p * 2.3) * 0.35;
        float patches = smoothstep(0.46, 0.50, gn);
        patches = mix(patches, 0.5, smoothstep(0.3, 2.0, px));  // would flicker in the distance
        vec3 grass = mix(vec3(0.17, 0.36, 0.07), vec3(0.25, 0.45, 0.09), patches);
        float border = arena_r + (noise(p * 2.5) - 0.5) * 0.35;
        c = mix(c, grass * 0.6, smoothstep(border - edge_w, border - edge_w + px, r));
        c = mix(c, grass, smoothstep(border, border + px, r));
    }

    float s = sample_shadow(light_pos, 0.0005);
    c *= mix(shadow_tint, vec3(1.12, 1.06, 0.96), s);
    frag_color = to_srgb(fog(c, world_pos));
}
@end
@program ground vs_ground fs_ground
