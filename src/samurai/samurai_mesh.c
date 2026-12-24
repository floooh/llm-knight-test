// LLM maintained
// the body with armour and clothes, and the scabbard
#include "samurai/samurai_mesh.h"

// Plates of layered armour have a colored lacing at the bottom.
static void build_plate(mesh_t* m, const samurai_params_t* p, const band_t* desc) {
    band_t plate = *desc;
    plate.style = style_metal(p->lacquer);
    plate.style.crease = 0.6f;
    shape_band(m, &plate);
    // the lacing covers the lower half
    band_t lacing = *desc;
    lacing.style = style_cloth(TINT);
    lacing.style.outline = 0.4f;
    lacing.thickness = (desc->thickness != 0 ? desc->thickness : 0.008f) + 0.005f;
    lacing.top.radius = vm_lerp(desc->top.radius, desc->bottom.radius, 0.52f);
    lacing.top.y = vm_lerp(desc->top.y, desc->bottom.y, 0.52f);
    lacing.bottom.radius = vm_lerp(desc->top.radius, desc->bottom.radius, 0.86f);
    lacing.bottom.y = vm_lerp(desc->top.y, desc->bottom.y, 0.86f);
    lacing.weight_top = vm_lerp(desc->weight_top, desc->weight_bottom, 0.52f);
    lacing.weight_bottom = vm_lerp(desc->weight_top, desc->weight_bottom, 0.86f);
    const float inset = 0.03f * (desc->to - desc->from);
    lacing.from += inset;
    lacing.to -= inset;
    shape_band(m, &lacing);
}

//=== torso ===================================================================
static void build_torso(mesh_t* m, const samurai_params_t* p) {
    const int first = m->num_verts;
    static const lathe_row_t torso[] = {
        { 0.58f, 0.0f, 0.0f, 0 }, { 0.585f, 0.165f, 0.145f, 0 }, { 0.66f, 0.178f, 0.152f, 0.002f },
        { 0.76f, 0.208f, 0.178f, 0.008f }, { 0.86f, 0.218f, 0.182f, 0.008f }, { 0.94f, 0.188f, 0.152f, 0 },
        { 1.00f, 0.135f, 0.120f, 0 }, { 1.06f, 0.110f, 0.110f, 0 },
    };
    style_t lacquer = style_metal(p->lacquer);
    shape_lathe(m, &(lathe_t){
        .style = lacquer,
        .rows = torso,
        .num_rows = COUNTOF(torso),
        .power = 2.3f,
        .bone = BONE_CHEST,
    });
    // rows of lacing around the chest
    static const struct { float y, rx, rz; } rows[] = {
        { 0.700f, 0.190f, 0.165f }, { 0.752f, 0.206f, 0.181f }, { 0.804f, 0.215f, 0.189f }, { 0.856f, 0.218f, 0.190f },
    };
    for (int i = 0; i < COUNTOF(rows); i++) {
        style_t lacing = style_cloth(TINT);
        lacing.outline = 0.3f;
        shape_hoop(m, &(hoop_t){
            .style = lacing,
            .pos = { 0, rows[i].y, 0.004f },
            .radius = rows[i].rx,
            .radius_z = rows[i].rz,
            .width = 0.014f,
            .height = 0.016f,
            .power = 3,
            .bone = BONE_CHEST,
        });
    }
    // golden upper edge, and the collar of the coat
    shape_hoop(m, &(hoop_t){
        .style = style_trim(p->gold),
        .pos = { 0, 0.925f, 0.002f },
        .radius = 0.196f,
        .radius_z = 0.160f,
        .width = 0.013f,
        .height = 0.013f,
        .bone = BONE_CHEST,
    });
    shape_hoop(m, &(hoop_t){
        .style = style_cloth(p->sash),
        .pos = { 0, 1.005f, 0 },
        .radius = 0.135f,
        .radius_z = 0.125f,
        .width = 0.026f,
        .height = 0.034f,
        .bone = BONE_CHEST,
    });

    // sash with a knot and two hanging ends
    shape_hoop(m, &(hoop_t){
        .style = style_cloth(p->sash),
        .pos = { 0, 0.632f, 0 },
        .radius = 0.180f,
        .radius_z = 0.158f,
        .width = 0.022f,
        .height = 0.040f,
        .power = 4,
        .bone = BONE_HIPS,
    });
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->sash),
        .pos = { 0, 0.632f, 0.182f },
        .size = { 0.038f, 0.032f, 0.026f },
        .power_xz = 3,
        .bone = BONE_HIPS,
    });
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        shape_blob(m, &(blob_t){
            .style = style_cloth(p->sash),
            .pos = { sx * 0.032f, 0.545f, 0.222f },
            .rot = { -0.35f, 0, sx * 0.22f },
            .size = { 0.021f, 0.075f, 0.009f },
            .power_xz = 4,
            .power_y = 5,
            .bone = BONE_HIPS,
        });
    }

    // the skirt has separate plates which follow the thighs
    enum { NUM_PANELS = 7, NUM_LAYERS = 3 };
    for (int panel = 0; panel < NUM_PANELS; panel++) {
        const float center = step_angle(panel, NUM_PANELS) + VECMATH_PI / NUM_PANELS;
        const float x = sinf(center);
        const float side = vm_smoothstep(0.0f, 0.5f, fabsf(x));
        for (int i = 0; i < NUM_LAYERS; i++) {
            const float t = (float)i;
            build_plate(m, p, &(band_t){
                .from = center - 0.40f,
                .to = center + 0.40f,
                .top = { 0.195f + 0.026f * t, 0.615f - 0.062f * t },
                .bottom = { 0.234f + 0.026f * t, 0.535f - 0.062f * t },
                .scale_z = 0.88f,
                .res = 8,
                .bone = BONE_HIPS,
                .bone2 = x > 0 ? BONE_LEG : BONE_LEG_R,
                .weight_top = 0.18f * t * side,
                .weight_bottom = 0.18f * (t + 1.0f) * side,
            });
        }
    }
    parts_apply_shape(m, first, &samurai_shape()->torso, 0);
}

//=== arms ====================================================================
static void build_arm(mesh_t* m, const samurai_params_t* p, int side) {
    const joints_t* joints = &samurai_rest.joints;
    const shape_t* shape = samurai_shape();
    const float sx = side ? -1.0f : 1.0f;
    const uint8_t arm = (uint8_t)(BONE_ARM + side);
    const uint8_t fore = (uint8_t)(BONE_FOREARM + side);
    const uint8_t hand = (uint8_t)(BONE_HAND + side);
    const uint8_t armour = (uint8_t)(BONE_SHOULDER_ARMOUR + side);

    // sleeve with a round shoulder, wider at the elbow
    int first = m->num_verts;
    enum { N = 16 };
    static const knot_t radius[] = { { 0, 0.066f }, { 0.45f, 0.074f }, { 0.75f, 0.062f }, { 1, 0.048f } };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N);
        const float y = vm_lerp(joints->arm.y + 0.02f, joints->wrist.y, t);
        rings[i] = parts_limb_ring(
            vec3(sx * joints->arm.x, y, 0), curve(radius, COUNTOF(radius), t), arm, fore,
            vm_smoothstep(joints->elbow.y + 0.06f, joints->elbow.y - 0.06f, y)
        );
    }
    mesh_tube(m, style_cloth(p->sleeves), rings, N, 18, 0, false);
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->sleeves),
        .pos = { sx * joints->arm.x, joints->arm.y, 0 },
        .size = vec3f(0.074f),
        .res = 12,
        .bone = arm,
    });
    // splinted forearm guard
    static const lathe_row_t guard[] = {
        { 0.515f, 0.0f, 0.0f, 0 }, { 0.517f, 0.058f, 0.058f, 0 }, { 0.60f, 0.068f, 0.068f, 0 },
        { 0.675f, 0.076f, 0.076f, 0 }, { 0.672f, 0.04f, 0.04f, 0 },
    };
    shape_lathe(m, &(lathe_t){
        .style = style_metal(p->lacquer),
        .pos = { sx * joints->wrist.x, 0, 0 },
        .rows = guard,
        .num_rows = COUNTOF(guard),
        .bone = fore,
    });
    static const struct { float y, radius; } trims[] = { { 0.527f, 0.061f }, { 0.665f, 0.077f } };
    for (int i = 0; i < COUNTOF(trims); i++) {
        shape_hoop(m, &(hoop_t){
            .style = style_trim(p->gold),
            .pos = { sx * joints->wrist.x, trims[i].y, 0 },
            .radius = trims[i].radius,
            .width = 0.008f,
            .height = 0.011f,
            .bone = fore,
        });
    }
    parts_apply_shape(m, first, &shape->arm, side);

    first = m->num_verts;
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->gloves),
        .pos = { 0, 0, 0.005f },
        .size = { 0.056f, 0.058f, 0.062f },
        .power_xz = 2.8f,
        .power_y = 2.8f,
        .res = 14,
        .bone = hand,
    });
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->gloves),
        .pos = { -sx * 0.042f, 0.024f, 0.040f },
        .size = { 0.024f, 0.022f, 0.036f },
        .bone = hand,
    });
    parts_apply_shape(m, first, &shape->hand, side);

    // large shoulder plates, hanging down on the outside of the arms
    first = m->num_verts;
    enum { NUM_LAYERS = 4 };
    for (int i = 0; i < NUM_LAYERS; i++) {
        const float t = (float)i, center = sx * VECMATH_PI * 0.5f;
        build_plate(m, p, &(band_t){
            .pos = { sx * (joints->arm.x - 0.015f), joints->arm.y, 0 },
            .from = center - 0.92f,
            .to = center + 0.92f,
            .top = { 0.098f + 0.012f * t, 0.050f - 0.054f * t },
            .bottom = { 0.120f + 0.012f * t, -0.022f - 0.054f * t },
            .scale_z = 1.25f,
            .res = 10,
            .bone = armour,
        });
    }
    shape_band(m, &(band_t){
        .style = style_trim(p->gold),
        .pos = { sx * (joints->arm.x - 0.015f), joints->arm.y, 0 },
        .from = sx * VECMATH_PI * 0.5f - 0.98f,
        .to = sx * VECMATH_PI * 0.5f + 0.98f,
        .top = { 0.062f, 0.082f },
        .bottom = { 0.104f, 0.040f },
        .scale_z = 1.25f,
        .thickness = 0.012f,
        .res = 10,
        .bone = armour,
    });
    parts_apply_shape(m, first, &shape->shoulder_armour, side);
}

//=== legs ====================================================================
// wide pleated trousers which cover the knees
static void build_trouser_leg(mesh_t* m, const samurai_params_t* p, int side) {
    const joints_t* joints = &samurai_rest.joints;
    const float sx = side ? -1.0f : 1.0f;
    enum { ROWS = 16, SEGS = 40, HEM = ROWS - 3 };
    static const knot_t radius[] = { { 0, 0.105f }, { 0.35f, 0.122f }, { 0.75f, 0.146f }, { 1, 0.160f } };
    pvert_t v[ROWS * SEGS];
    uint32_t colors[ROWS];
    for (int r = 0; r < ROWS; r++) {
        // the last rows are the inside
        const float t = r <= HEM ? step01(r, HEM + 1) : 1.0f;
        const float y = vm_lerp(0.60f, 0.125f, t) + (r > HEM ? 0.02f * (float)(r - HEM) : 0.0f);
        const float shrink = r == HEM + 1 ? 0.025f : (r == HEM + 2 ? 0.110f : 0.0f);
        colors[r] = r > HEM ? DARK : p->trousers;
        for (int s = 0; s < SEGS; s++) {
            const float a = step_angle(s, SEGS);
            // sharp pleats: narrow valleys between wide ridges
            const float pleat = 1.0f - 0.10f * t * powf(0.5f + 0.5f * cosf(a * 8.0f), 3.0f);
            const float rad = curve(radius, COUNTOF(radius), t) * pleat - shrink;
            v[r * SEGS + s] = (pvert_t){
                .p = vec3(sx * joints->leg.x + cosf(a) * rad * 0.94f, y, sinf(a) * rad * 1.05f),
                .b0 = (uint8_t)(BONE_LEG + side),
                .b1 = (uint8_t)(BONE_SHIN + side),
                .w = vm_smoothstep(joints->knee.y + 0.10f, joints->knee.y - 0.10f, y),
            };
        }
    }
    style_t style = style_cloth(p->trousers);
    style.crease = 0.75f;
    mesh_grid(m, style, v, ROWS, SEGS, colors, false);
}

static void build_leg(mesh_t* m, const samurai_params_t* p, int side) {
    const joints_t* joints = &samurai_rest.joints;
    const shape_t* shape = samurai_shape();
    const float sx = side ? -1.0f : 1.0f;
    const uint8_t foot = (uint8_t)(BONE_FOOT + side);
    int first = m->num_verts;
    build_trouser_leg(m, p, side);
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->socks),
        .pos = { sx * joints->ankle.x, 0.13f, 0 },
        .size = { 0.052f, 0.075f, 0.055f },
        .power_y = 3,
        .bone = (uint8_t)(BONE_SHIN + side),
    });
    parts_apply_shape(m, first, &shape->leg, side);

    // socks and straw sandals
    first = m->num_verts;
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->socks),
        .pos = { sx * joints->ankle.x, 0.062f, 0.045f },
        .size = { 0.068f, 0.046f, 0.130f },
        .power_xz = 2.5f,
        .res = 14,
        .bone = foot,
    });
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->straw),
        .pos = { sx * joints->ankle.x, 0.017f, 0.048f },
        .size = { 0.080f, 0.017f, 0.146f },
        .power_xz = 2.8f,
        .power_y = 5,
        .res = 14,
        .bone = foot,
    });
    for (int i = 0; i < 2; i++) {
        // two straps which form a V
        const float dir = i ? -1.0f : 1.0f;
        shape_blob(m, &(blob_t){
            .style = style_cloth(TINT),
            .pos = { sx * joints->ankle.x + dir * 0.032f, 0.088f, 0.088f },
            .rot = { 0.42f, dir * 0.55f, -dir * 0.55f },
            .size = { 0.012f, 0.012f, 0.056f },
            .res = 8,
            .bone = foot,
        });
    }
    parts_apply_shape(m, first, &shape->foot, side);
}

//=== scabbard ================================================================
// hangs on the left side of the sash, and points backwards
static void build_scabbard(mesh_t* m, const samurai_params_t* p) {
    const vec3_t pos = deform_point(&samurai_shape()->torso, vec3(0.215f, 0.615f, 0.10f));
    const vec3_t dir = vm_normalize(vec3(0.10f, -0.42f, -0.90f)), side = vm_normalize(vm_cross(dir, vec3(0, 1, 0)));
    const vec3_t up = vm_cross(side, dir);
    const float width = p->sizes.prop_width, length = p->sizes.prop_height;
    // distance from the sash, size and upward bend of the cross sections
    enum { N = 14, NUM_TRIMS = 2 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N), bend = 0.12f * t * t;
        const float size = width * (i == 0 || i == N - 1 ? 0.0f : (i == N - 2 ? 0.75f : 1.0f));
        const float dist = i == 0 ? -0.13f : vm_lerp(-0.13f, 0.62f * length, (i == N - 2) ? 0.99f : t);
        rings[i] = (ring_t){
            .c = mad3(mad3(pos, dir, dist), up, bend * length),
            .u = vm_mul(side, 0.022f * size),
            .v = vm_mul(up, 0.034f * size),
            .power = 2.4f,
            .b0 = BONE_HIPS,
        };
    }
    mesh_tube(m, style_metal(p->lacquer), rings, N, 16, 0, false);
    static const struct { float from, to; } trims[NUM_TRIMS] = { { -0.145f, -0.110f }, { -0.025f, 0.030f } };
    for (int i = 0; i < NUM_TRIMS; i++) {
        ring_t trim[4];
        for (int k = 0; k < 4; k++) {
            const float size = (k == 0 || k == 3) ? 0.0f : 1.25f * width;
            trim[k] = (ring_t){
                .c = mad3(pos, dir, k < 2 ? trims[i].from : trims[i].to),
                .u = vm_mul(side, 0.022f * size),
                .v = vm_mul(up, 0.034f * size),
                .power = 2.4f,
                .b0 = BONE_HIPS,
            };
        }
        mesh_tube(m, i ? style_cloth(TINT) : style_trim(p->gold), trim, 4, 14, 0, false);
    }
}

void samurai_body_build(mesh_t* m) {
    const samurai_params_t* p = samurai_params();
    const int first = m->num_verts;
    build_torso(m, p);
    for (int side = 0; side < 2; side++) {
        build_arm(m, p, side);
        build_leg(m, p, side);
    }
    build_scabbard(m, p);
    parts_build_puffs(m);
    parts_resolve_colors(m, first, p->lacing);
}
