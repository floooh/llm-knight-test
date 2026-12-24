// LLM maintained
#include "character/parts.h"

void parts_apply_shape(mesh_t* m, int first_vert, const deform_t* deform, int side) {
    deform_t d = *deform;
    d.from = mirror_x(d.from, side);
    d.to = mirror_x(d.to, side);
    mesh_deform(m, first_vert, &d);
}

static uint32_t dark_color(uint32_t c) {
    const uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    return ((r * 0x1C / 0x2B) << 16) | ((g * 0x3F / 0x62) << 8) | (b * 0x8F / 0xC9);
}

// The parts with a placeholder get their color from the instance data, the vertex color is only used for
// their outlines.
void parts_resolve_colors(mesh_t* m, int first_vert, uint32_t tint) {
    const uint32_t regular = mesh_pack_color(TINT), dark = mesh_pack_color(TINT_DARK);
    for (int i = first_vert; i < m->num_verts; i++) {
        vertex_t* v = &m->verts[i];
        if (v->color == regular) {
            v->color = mesh_pack_color(tint);
            v->normal[3] = mesh_pack_snorm(1.0f);
        } else if (v->color == dark) {
            v->color = mesh_pack_color(dark_color(tint));
            v->normal[3] = mesh_pack_snorm(0.4f);
        }
    }
}

ring_t parts_limb_ring(vec3_t p, float r, uint8_t b0, uint8_t b1, float w) {
    ring_t ring = ring_xz(p, r, r, b0);
    ring.b1 = b1;
    ring.w = w;
    return ring;
}

void parts_build_puffs(mesh_t* m) {
    for (int i = 0; i < NUM_PUFFS; i++) {
        shape_blob(m, &(blob_t){
            .style = { 0xE8DCC8, MAT_CLOTH, 0.5f, -1.0f },
            .size = vec3f(1),
            .bone = (uint8_t)(BONE_PUFF + i),
        });
    }
}

//=== tail ====================================================================
// 's' is the position in the bone chain
static vec3_t tail_point(const rest_shape_t* rest, float s) {
    knot_t ky[NUM_TAIL + 1], kz[NUM_TAIL + 1];
    for (int i = 0; i <= NUM_TAIL; i++) {
        ky[i] = (knot_t){ (float)i, rest->tail[i].y };
        kz[i] = (knot_t){ (float)i, rest->tail[i].z };
    }
    return vec3(0, curve(ky, NUM_TAIL + 1, s), curve(kz, NUM_TAIL + 1, s));
}

vec3_t parts_tail_point(const rest_shape_t* rest, float t) {
    return tail_point(rest, t * NUM_TAIL);
}

ring_t parts_tail_ring(const rest_shape_t* rest, float t, float half_x, float half_up) {
    const float s = t * NUM_TAIL;
    const vec3_t tangent = vm_normalize(vm_sub(tail_point(rest, s + 0.05f), tail_point(rest, s - 0.05f)));
    const vec3_t up = vm_cross(tangent, vec3(1, 0, 0));
    // each vertex blends between the two bones whose segment centers it lies in between
    const float bs = vm_clamp(s - 0.5f, 0.0f, NUM_TAIL - 1.001f);
    const int b = (int)bs;
    return (ring_t){
        .c = tail_point(rest, s),
        .u = vec3(half_x, 0, 0),
        .v = vm_mul(up, half_up),
        .b0 = (uint8_t)(BONE_TAIL + b),
        .b1 = (uint8_t)(BONE_TAIL + b + 1),
        .w = bs - (float)b,
    };
}

void parts_apply_tail_shape(mesh_t* m, int first_vert, const shape_t* shape, vec3_t base) {
    parts_apply_shape(m, first_vert, &(deform_t){
        .from = base,
        .to = deform_point(&shape->head, base),
        .scale = shape->tail_deform.scale,
    }, 0);
}
