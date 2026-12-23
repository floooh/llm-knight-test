// DISCLAIMER: this file is LLM generated
@ctype mat4 mat44_t
@ctype vec4 vec4_t

//=== shared code =============================================================
@block vs_common
layout(binding=0) uniform vs_params {
    mat4 view_proj;
    mat4 light_view_proj;
    vec4 outline;       // x: outline width relative to view distance, yz: fog range
    vec4 light;         // xyz: direction to light
    mat4 bones[40];
};
@end

// NOTE: only has the vertex attributes which are needed by all shaders, GL drops unused
// attributes, and sokol-gfx then warns that they are missing
@block vs_skin
in vec3 pos;
in uvec4 skin;

mat4 skin_matrix() {
    float w = float(skin.z) / 255.0;
    // NOTE: the int casts are needed for GLES3, where the flattened uniform array is indexed with 'skin.x * 4 + n'
    return bones[int(skin.x)] * (1.0 - w) + bones[int(skin.y)] * w;
}
@end

// Vertex animation for the crowd: the texture has one animation frame per row, each with 3 texels
// per bone (a transposed 4x3 matrix), followed by the cape positions (w: packed normal).
@block vs_crowd
@image_sample_type anim_tex unfilterable_float
layout(binding=1) uniform texture2D anim_tex;
@sampler_type anim_smp nonfiltering
layout(binding=1) uniform sampler anim_smp;
in vec3 pos;
in uvec4 skin;
in vec4 inst_pos;   // x, z, sin(yaw), cos(yaw)
in vec4 inst_anim;  // x: animation frame, yzw: tint color

const int CAPE_X = 117;

vec4 anim_texel(int x, int y) {
    return texelFetch(sampler2D(anim_tex, anim_smp), ivec2(x, y), 0);
}

vec3 unpack_normal(float f) {
    vec2 p = vec2(floor(f / 2048.0), mod(f, 2048.0)) / 2047.0 * 2.0 - 1.0;
    vec3 n = vec3(p, 1.0 - abs(p.x) - abs(p.y));
    if (n.z < 0.0) {
        n.xy = (1.0 - abs(p.yx)) * vec2(p.x < 0.0 ? -1.0 : 1.0, p.y < 0.0 ? -1.0 : 1.0);
    }
    return normalize(n);
}

vec3 rotate_instance(vec3 v) {
    return vec3(inst_pos.w * v.x + inst_pos.z * v.z, v.y, inst_pos.w * v.z - inst_pos.z * v.x);
}

// returns the world space position, and transforms the normal
vec3 animate(inout vec3 n) {
    int y0 = int(inst_anim.x);
    int y1 = (y0 + 1) % textureSize(sampler2D(anim_tex, anim_smp), 0).y;
    float t = fract(inst_anim.x);
    vec3 p;
    if (skin.x == 255u) {
        // cape vertex, pos.x: distance from the center of the cloth, pos.y: side
        vec4 a = anim_texel(CAPE_X + int(skin.y), y0);
        vec4 b = anim_texel(CAPE_X + int(skin.y), y1);
        n = mix(unpack_normal(a.w), unpack_normal(b.w), t);
        p = mix(a.xyz, b.xyz, t) + n * pos.x;
        n *= pos.y;
    } else {
        vec4 rows[3];
        float w = float(skin.z) / 255.0;
        for (int i = 0; i < 3; i++) {
            int x = int(skin.x) * 3 + i;
            rows[i] = mix(anim_texel(x, y0), anim_texel(x, y1), t);
            if (w > 0.0) {
                x = int(skin.y) * 3 + i;
                rows[i] = mix(rows[i], mix(anim_texel(x, y0), anim_texel(x, y1), t), w);
            }
        }
        vec4 v = vec4(pos, 1.0);
        p = vec3(dot(rows[0], v), dot(rows[1], v), dot(rows[2], v));
        n = vec3(dot(rows[0].xyz, n), dot(rows[1].xyz, n), dot(rows[2].xyz, n));
    }
    n = rotate_instance(n);
    return rotate_instance(p) + vec3(inst_pos.x, 0.0, inst_pos.y);
}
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

//=== shadow map pass =========================================================
@vs vs_shadow
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_skin
void main() {
    gl_Position = light_view_proj * (skin_matrix() * vec4(pos, 1.0));
}
@end
@fs fs_shadow
void main() { }
@end
@program shadow vs_shadow fs_shadow

//=== toon shaded characters and props ========================================
@vs vs_toon
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_skin
@include_block vs_shadowpos
in vec4 normal;
in vec4 color0;
out vec3 world_pos;
out vec3 world_normal;
out vec4 light_pos;
out vec3 color;
out float material;
void main() {
    mat4 m = skin_matrix();
    vec4 wp = m * vec4(pos, 1.0);
    world_pos = wp.xyz;
    world_normal = (m * vec4(normal.xyz, 0.0)).xyz;
    light_pos = shadow_pos(wp);
    color = pow(color0.xyz, vec3(2.2));
    material = float(skin.w);
    gl_Position = view_proj * wp;
}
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
@program toon vs_toon fs_toon

@vs vs_crowd_toon
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_crowd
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
    color = normal.w > 0.0 ? inst_anim.yzw * normal.w : pow(color0.xyz, vec3(2.2));
    material = float(skin.w);
    gl_Position = view_proj * wp;
}
@end
@program crowd_toon vs_crowd_toon fs_toon

//=== inverted hull outlines ==================================================
@vs vs_outline
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_skin
in vec4 onormal;
in vec4 color0;
out vec3 color;
void main() {
    mat4 m = skin_matrix();
    vec4 wp = m * vec4(pos, 1.0);
    float dist = (view_proj * wp).w;
    vec3 n = normalize((m * vec4(onormal.xyz, 0.0)).xyz);
    wp.xyz += n * outline.x * min(dist, 9.0) * onormal.w;
    color = pow(color0.xyz, vec3(2.2)) * vec3(0.10, 0.08, 0.14);
    gl_Position = view_proj * wp;
}
@end
@fs fs_outline
in vec3 color;
out vec4 frag_color;
void main() {
    frag_color = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
@end
@program outline vs_outline fs_outline

@vs vs_crowd_outline
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_crowd
in vec4 onormal;
in vec4 color0;
out vec3 color;
void main() {
    vec3 n = onormal.xyz;
    vec4 wp = vec4(animate(n), 1.0);
    float dist = (view_proj * wp).w;
    wp.xyz += normalize(n) * outline.x * min(dist, 9.0) * onormal.w;
    color = pow(color0.xyz, vec3(2.2)) * vec3(0.10, 0.08, 0.14);
    // same fog as in fs_common, without it the outlines would be very dominant in the distance
    color = mix(color, vec3(0.70, 0.83, 0.88), 0.9 * smoothstep(outline.y, outline.z, dist));
    gl_Position = view_proj * wp;
}
@end
@program crowd_outline vs_crowd_outline fs_outline

//=== crowd shadows, projected onto the ground and multiplied with its color ==
@vs vs_crowd_shadow
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_crowd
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
@fs fs_crowd_shadow
in float shade;
out vec4 frag_color;
void main() {
    // the ratio between shadow and light in fs_ground, disappears in the fog
    vec3 c = mix(vec3(1.0), vec3(0.339, 0.377, 0.646), shade);
    frag_color = vec4(pow(c, vec3(1.0 / 2.2)), 1.0);
}
@end
@program crowd_shadow vs_crowd_shadow fs_crowd_shadow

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
