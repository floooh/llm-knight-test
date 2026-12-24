// LLM maintained
// Weapons are modelled around the origin of the right hand, they point along +Y with the edges along Z.
#include "knight/knight_mesh.h"
#include "knight/knight_parts.h"

#define GEM (0xD8302F)

static void build_sword(mesh_t* m, const knight_params_t* p) {
    const uint8_t bone = BONE_HAND_R;
    static const lathe_row_t grip[] = {
        { -0.12f, 0.024f, 0.028f }, { -0.02f, 0.028f, 0.032f }, { 0.09f, 0.024f, 0.028f },
    };
    shape_lathe(m, &(lathe_t){
        .style = style_cloth(p->leather),
        .rows = grip,
        .num_rows = COUNTOF(grip),
        .straight = true,
        .segs = 12,
        .bone = bone,
    });
    static const lathe_row_t blade[] = {
        { 0.09f, 0.022f, 0.058f }, { 0.12f, 0.022f, 0.058f }, { 0.50f, 0.020f, 0.066f },
        { 0.72f, 0.018f, 0.070f }, { 0.90f, 0.0f, 0.0f },
    };
    const int first = m->num_verts;
    shape_lathe(m, &(lathe_t){
        .style = { p->blade, MAT_METAL, 1.0f, 0.97f },
        .rows = blade,
        .num_rows = COUNTOF(blade),
        .straight = true,
        .segs = 4,
        .power = 1,     // diamond
        .bone = bone,
    });
    knight_apply_shape(m, first, &knight_shape()->weapon, 0);
    // cross guard with round ends
    const style_t gold = style_trim(p->gold);
    shape_blob(m, &(blob_t){
        .style = gold,
        .pos = { 0, 0.098f, 0 },
        .size = { 0.034f, 0.026f, 0.145f },
        .power_xz = 3.5f,
        .power_y = 3,
        .res = 12,
        .bone = bone,
    });
    shape_blob(m, &(blob_t){ .style = gold, .pos = { 0, 0.098f, 0.140f }, .size = vec3f(0.034f), .bone = bone });
    shape_blob(m, &(blob_t){ .style = gold, .pos = { 0, 0.098f, -0.140f }, .size = vec3f(0.034f), .bone = bone });
    // pommel
    shape_blob(m, &(blob_t){ .style = gold, .pos = { 0, -0.135f, 0 }, .size = vec3f(0.042f), .res = 12, .bone = bone });
    // a gem on both sides
    for (int side = 0; side < 2; side++) {
        shape_blob(m, &(blob_t){
            .style = style_cloth(GEM),
            .pos = { side ? -0.034f : 0.034f, 0.098f, 0 },
            .size = { 0.012f, 0.020f, 0.020f },
            .res = 8,
            .bone = bone,
        });
    }
}

// cone on a sphere, 'dir' has the length 1
static void build_spike(mesh_t* m, uint32_t color, vec3_t center, float radius, vec3_t dir) {
    static const struct { float height, radius; } rows[] = { { -0.02f, 0.040f }, { 0.040f, 0.020f }, { 0.080f, 0.0f } };
    const vec3_t side = fabsf(dir.y) > 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0);
    const vec3_t u = vm_normalize(vm_cross(dir, side)), v = vm_cross(dir, u);
    ring_t rings[COUNTOF(rows)];
    for (int i = 0; i < COUNTOF(rows); i++) {
        rings[i] = (ring_t){
            .c = mad3(center, dir, radius + rows[i].height),
            .u = vm_mul(u, rows[i].radius),
            .v = vm_mul(v, rows[i].radius),
            .b0 = BONE_HAND_R,
        };
    }
    mesh_tube(m, style_metal(color), rings, COUNTOF(rows), 8, 0, false);
}

static void build_morning_star(mesh_t* m, const knight_params_t* p) {
    const uint8_t bone = BONE_HAND_R;
    const vec3_t center = vec3(0, 0.70f, 0);
    const float radius = 0.115f;

    int first = m->num_verts;
    static const lathe_row_t shaft[] = {
        { -0.20f, 0.026f, 0.026f }, { 0.09f, 0.026f, 0.026f }, { 0.62f, 0.032f, 0.032f },
    };
    shape_lathe(m, &(lathe_t){
        .style = style_cloth(p->leather),
        .rows = shaft,
        .num_rows = COUNTOF(shaft),
        .straight = true,
        .segs = 12,
        .bone = bone,
    });
    // two rings which protect the hand, and one below the head
    static const struct { float y, radius; } hoops[] = { { 0.10f, 0.040f }, { -0.10f, 0.034f }, { 0.585f, 0.046f } };
    for (int i = 0; i < COUNTOF(hoops); i++) {
        shape_hoop(m, &(hoop_t){
            .style = style_trim(p->gold),
            .pos = { 0, hoops[i].y, 0 },
            .radius = hoops[i].radius,
            .width = 0.020f,
            .height = 0.022f,
            .power = 3,
            .bone = bone,
        });
    }
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { 0, -0.205f, 0 },
        .size = vec3f(0.040f),
        .res = 12,
        .bone = bone,
    });
    deform_t deform = knight_shape()->weapon;
    deform.scale = vec3(1, deform.scale.y, 1);
    knight_apply_shape(m, first, &deform, 0);

    // the head moves with the end of the shaft, but isn't stretched
    first = m->num_verts;
    shape_blob(m, &(blob_t){
        .style = style_metal(p->dark_steel),
        .pos = center,
        .size = vec3f(radius),
        .res = 14,
        .bone = bone,
    });
    // like the corners of an icosahedron, except for the one where the shaft is
    build_spike(m, p->blade, center, radius, vec3(0, 1, 0));
    for (int i = 0; i < 10; i++) {
        const float a = step_angle(i, 10), y = (i & 1) ? -0.447f : 0.447f;
        build_spike(m, p->blade, center, radius, vec3(0.894f * sinf(a), y, 0.894f * cosf(a)));
    }
    knight_apply_shape(m, first, &(deform_t){
        .from = center,
        .to = deform_point(&deform, center),
        .scale = vec3f(knight_shape()->weapon.scale.x),
    }, 0);
}

void knight_weapon_build(mesh_t* m, weapon_t weapon) {
    const knight_params_t* p = knight_params();
    switch (weapon) {
        case WEAPON_SWORD: build_sword(m, p); break;
        case WEAPON_MORNING_STAR: build_morning_star(m, p); break;
        default: break;
    }
}
