// LLM maintained
@include ../render/common.glsl
@include ../render/toon.glsl
@include ../cloth/cloth_vertex.glsl

// Skinning for the characters. The pose texture has a row for each character with 3 texels per bone (a transposed
// 4x3 matrix, to world space). With USE_COMPUTE, the tail bones are in a separate buffer, see tail_compute.glsl.
// NOTE: only has the vertex attributes which are needed by all shaders, GL drops unused
// attributes, and sokol-gfx then warns that they are missing
@block vs_character
@image_sample_type pose_tex unfilterable_float
layout(binding=1) uniform texture2D pose_tex;
in vec3 pos;
in uvec4 skin;
in vec4 inst;       // x: index of the character, or its piece of cloth, yzw: tint color
layout(binding=2) uniform cloth_params {
    vec4 cloth_size;    // xy: columns and rows
};

#if defined(USE_COMPUTE)
const int BONE_TAIL = 21;       // keep in sync with character.h
const int NUM_TAIL = 4;
struct tail_row { vec4 value; };
layout(binding=3) readonly buffer tail_bones { tail_row tail_rows[]; };
#endif

vec4 bone_row(int index, int bone, int row) {
    vec4 res;
#if defined(USE_COMPUTE)
    if (bone >= BONE_TAIL) {
        res = tail_rows[(index * NUM_TAIL + bone - BONE_TAIL) * 3 + row].value;
    } else
#endif
    {
        res = texelFetch(sampler2D(pose_tex, data_smp), ivec2(bone * 3 + row, index), 0);
    }
    return res;
}

// returns the world space position, and transforms the normal
vec3 animate(inout vec3 n) {
    int index = int(inst.x);
    // only one return, otherwise the HLSL compiler warns about an uninitialized result
    vec3 res;
    if (int(skin.x) == CLOTH_BONE) {
        res = cloth_vertex(index, ivec2(cloth_size.xy), pos, skin.y, n);
    } else {
        vec4 rows[3];
        float w = float(skin.z) / 255.0;
        for (int i = 0; i < 3; i++) {
            rows[i] = bone_row(index, int(skin.x), i);
            if (w > 0.0) {
                rows[i] = mix(rows[i], bone_row(index, int(skin.y), i), w);
            }
        }
        n = vec3(dot(rows[0].xyz, n), dot(rows[1].xyz, n), dot(rows[2].xyz, n));
        vec4 v = vec4(pos, 1.0);
        res = vec3(dot(rows[0], v), dot(rows[1], v), dot(rows[2], v));
    }
    return res;
}
@end

//=== toon shading with outlines and shadows ==================================
@vs vs_character_shadow
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_cloth
@include_block vs_character
@include_block vs_animated_shadow
@end
@program character_shadow vs_character_shadow fs_shadow

@vs vs_character_toon
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_shadowpos
@include_block vs_cloth
@include_block vs_character
@include_block vs_animated_toon
@end
@program character_toon vs_character_toon fs_toon

@vs vs_character_outline
@glsl_options fixup_clipspace
@include_block vs_common
@include_block vs_outline_color
@include_block vs_cloth
@include_block vs_character
@include_block vs_animated_outline
@end
@program character_outline vs_character_outline fs_outline

//=== weapon trail ============================================================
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
