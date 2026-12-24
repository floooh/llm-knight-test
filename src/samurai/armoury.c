// LLM maintained
// Weapons, and the things on the back. Weapons are modelled around the origin of the right hand, they
// point along +Y with the edge along +Z.
#include "samurai/samurai_mesh.h"

#define WOOD (0x7A4526)

//=== weapons =================================================================
static void build_katana(mesh_t* m, const samurai_params_t* p) {
    const uint8_t bone = BONE_HAND_R;
    // grip with a diamond pattern
    static const lathe_row_t grip[] = {
        { -0.23f, 0.021f, 0.027f }, { -0.08f, 0.019f, 0.024f }, { 0.09f, 0.022f, 0.028f },
    };
    shape_lathe(m, &(lathe_t){
        .style = style_cloth(p->grip),
        .rows = grip,
        .num_rows = COUNTOF(grip),
        .straight = true,
        .segs = 12,
        .bone = bone,
    });
    for (int i = 0; i < 5; i++) {
        for (int side = 0; side < 2; side++) {
            shape_blob(m, &(blob_t){
                .style = { p->sash, MAT_CLOTH, 0.0f, 0.3f },
                .pos = { side ? -0.018f : 0.018f, -0.205f + 0.062f * (float)i, 0 },
                .size = { 0.006f, 0.022f, 0.014f },
                .power_y = 1.2f,
                .res = 6,
                .bone = bone,
            });
        }
    }
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { 0, -0.235f, 0 },
        .size = { 0.026f, 0.020f, 0.032f },
        .power_y = 3,
        .bone = bone,
    });

    // slightly curved blade, the tip is on the side of the back
    int first = m->num_verts;
    enum { N = 18 };
    ring_t blade[N];
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N), tip = vm_smoothstep(0.88f, 1.0f, t);
        const float half = 0.034f * (1.0f - 0.15f * t) * (1.0f - tip);
        blade[i] = (ring_t){
            .c = vec3(0, vm_lerp(0.10f, 1.0f, t), -0.075f * t * t - 0.026f * tip),
            .u = vec3(0.012f * (1.0f - tip), 0, 0),
            .v = vec3(0, 0, half),
            .power = 1.0f,
            .b0 = bone,
        };
    }
    mesh_tube(m, (style_t){ p->blade, MAT_METAL, 1.0f, 0.97f }, blade, N, 4, 0, false);
    parts_apply_shape(m, first, &samurai_shape()->weapon, 0);
    // round guard, and a collar below the blade
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { 0, 0.095f, 0 },
        .size = { 0.056f, 0.012f, 0.062f },
        .power_y = 5,
        .res = 12,
        .bone = bone,
    });
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { 0, 0.125f, 0 },
        .size = { 0.018f, 0.026f, 0.038f },
        .power_y = 5,
        .bone = bone,
    });
}

// a heavy wooden club with iron studs
static void build_kanabo(mesh_t* m, const samurai_params_t* p) {
    const uint8_t bone = BONE_HAND_R;
    int first = m->num_verts;
    static const lathe_row_t club[] = {
        { -0.25f, 0.026f, 0.026f }, { 0.08f, 0.028f, 0.028f }, { 0.22f, 0.044f, 0.044f },
        { 0.62f, 0.070f, 0.070f }, { 0.90f, 0.078f, 0.078f }, { 0.94f, 0.060f, 0.060f }, { 0.95f, 0.0f, 0.0f },
    };
    shape_lathe(m, &(lathe_t){
        .style = { WOOD, MAT_CLOTH, 1.0f, 0.75f },
        .rows = club,
        .num_rows = COUNTOF(club),
        .straight = true,
        .segs = 8,
        .bone = bone,
    });
    static const struct { float y, radius, height; } hoops[] = {
        { 0.20f, 0.046f, 0.018f }, { 0.55f, 0.070f, 0.018f }, { 0.89f, 0.081f, 0.022f },
    };
    for (int i = 0; i < COUNTOF(hoops); i++) {
        shape_hoop(m, &(hoop_t){
            .style = style_metal(p->lacquer),
            .pos = { 0, hoops[i].y, 0 },
            .radius = hoops[i].radius,
            .width = 0.012f,
            .height = hoops[i].height,
            .power = 4,
            .bone = bone,
        });
    }
    for (int row = 0; row < 4; row++) {
        for (int i = 0; i < 6; i++) {
            const float y = 0.29f + 0.085f * (float)row + (row > 1 ? 0.155f : 0.0f);
            const float a = step_angle(i, 6) + ((row & 1) ? VECMATH_PI / 6.0f : 0.0f);
            const float r = vm_lerp(0.044f, 0.078f, (y - 0.22f) / 0.68f) + 0.004f;
            shape_blob(m, &(blob_t){
                .style = style_metal(p->blade),
                .pos = { sinf(a) * r, y, cosf(a) * r },
                .size = vec3f(0.020f),
                .res = 6,
                .bone = bone,
            });
        }
    }
    parts_apply_shape(m, first, &samurai_shape()->weapon, 0);
    first = m->num_verts;
    shape_hoop(m, &(hoop_t){
        .style = style_trim(p->gold),
        .pos = { 0, -0.255f, 0 },
        .radius = 0.022f,
        .width = 0.014f,
        .height = 0.018f,
        .bone = bone,
    });
}

void samurai_weapon_build(mesh_t* m, weapon_t weapon) {
    const samurai_params_t* p = samurai_params();
    switch (weapon) {
        case WEAPON_KATANA: build_katana(m, p); break;
        case WEAPON_KANABO: build_kanabo(m, p); break;
        default: break;
    }
}

//=== back ====================================================================
static void build_rod(mesh_t* m, style_t style, uint8_t bone, vec3_t from, vec3_t to, float radius) {
    const vec3_t dir = vm_normalize(vm_sub(to, from));
    const vec3_t side = fabsf(dir.y) > 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0);
    const vec3_t u = vm_normalize(vm_cross(dir, side)), v = vm_cross(dir, u);
    ring_t rings[4];
    for (int i = 0; i < 4; i++) {
        // closed at both ends
        const float r = i == 0 || i == 3 ? 0.0f : radius;
        rings[i] = (ring_t){ .c = i < 2 ? from : to, .u = vm_mul(u, r), .v = vm_mul(v, r), .b0 = bone };
    }
    mesh_tube(m, style, rings, 4, 10, 0, false);
}

// the cloth is attached to the crossbar, see samurai.c
static void build_banner_pole(mesh_t* m, const samurai_params_t* p) {
    const uint8_t bone = BONE_PROP;
    const float width = BANNER_X * p->sizes.cloth_width;
    const vec3_t bottom = vec3(0, -0.06f, 0), top = vec3(0, BANNER_TOP + 0.02f, BANNER_Z);
    const vec3_t dir = vm_normalize(vm_sub(top, bottom));
    build_rod(m, style_cloth(WOOD), bone, bottom, mad3(top, dir, 0.05f), 0.016f);
    build_rod(m, style_cloth(WOOD), bone, top, vm_add(top, vec3(width + 0.02f, 0, 0)), 0.013f);
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = mad3(top, dir, 0.08f),
        .size = vec3f(0.034f),
        .bone = bone,
    });
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { width + 0.025f, top.y, top.z },
        .size = vec3f(0.022f),
        .bone = bone,
    });
    // socket on the back of the armour
    shape_blob(m, &(blob_t){
        .style = style_metal(p->lacquer),
        .size = { 0.034f, 0.075f, 0.034f },
        .rot = { -0.28f, 0, 0 },
        .power_y = 5,
        .bone = bone,
    });
    shape_blob(m, &(blob_t){
        .style = style_metal(p->lacquer),
        .pos = { 0.025f, 0, 0.040f },
        .size = { 0.045f, 0.030f, 0.055f },
        .power_xz = 4,
        .power_y = 4,
        .bone = bone,
    });
}

static void build_quiver(mesh_t* m, const samurai_params_t* p) {
    // diagonal, with the arrows behind the right shoulder
    const vec3_t bottom = vec3(0.10f, 0.62f, -0.235f), top = vec3(-0.15f, 0.98f, -0.275f);
    const vec3_t dir = vm_normalize(vm_sub(top, bottom));
    build_rod(m, style_cloth(p->lacquer), BONE_CHEST, bottom, top, 0.066f);
    build_rod(m, style_cloth(TINT), BONE_CHEST, vm_lerp(bottom, top, 0.80f), vm_lerp(bottom, top, 1.02f), 0.072f);
    build_rod(m, style_trim(p->gold), BONE_CHEST, vm_lerp(bottom, top, -0.02f), vm_lerp(bottom, top, 0.06f), 0.070f);
    static const struct { float x, z, length; } arrows[] = {
        { 0.0f, 0.0f, 0.24f }, { 0.040f, 0.012f, 0.20f }, { -0.038f, 0.010f, 0.21f }, { 0.004f, -0.040f, 0.27f },
    };
    for (int i = 0; i < COUNTOF(arrows); i++) {
        const vec3_t from = vm_add(top, vec3(arrows[i].x, 0, arrows[i].z));
        const vec3_t to = mad3(from, dir, arrows[i].length);
        build_rod(m, style_cloth(p->straw), BONE_CHEST, from, to, 0.008f);
        const vec3_t fletching = mad3(from, dir, arrows[i].length - 0.045f);
        shape_blob(m, &(blob_t){
            .style = style_cloth(p->sash),
            .pos = fletching,
            .rot = { -0.08f, 0.3f * (float)i, 0.60f },
            .size = { 0.026f, 0.055f, 0.026f },
            .power_xz = 0.9f,
            .power_y = 2.5f,
            .bone = BONE_CHEST,
        });
    }
}

void samurai_back_build(mesh_t* m, back_t back) {
    const samurai_params_t* p = samurai_params();
    const int first = m->num_verts;
    switch (back) {
        case BACK_BANNER: build_banner_pole(m, p); break;
        case BACK_QUIVER: build_quiver(m, p); break;
        default: break;
    }
    if (back == BACK_QUIVER) {
        // stays at the same distance from the chest
        const vec3_t chest = samurai_rest.joints.chest;
        parts_apply_shape(m, first, &(deform_t){
            .from = chest,
            .to = deform_point(&samurai_shape()->torso, chest),
            .scale = vec3f(1),
        }, 0);
    }
    parts_resolve_colors(m, first, p->lacing);
}
