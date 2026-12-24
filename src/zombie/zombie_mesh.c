// LLM maintained
// The body with torn clothes. Both sides are different on purpose: one arm is only bones, and one leg
// has lost its boot.
#include "base/rng.h"
#include "zombie/zombie_mesh.h"

//=== rags ====================================================================
// 0 at the tears, 1 at the tips
static float hem_shape(const rag_t* desc, int seg, int num_segs) {
    const float s = (float)(seg * desc->teeth) / (float)num_segs;
    const int tooth = (int)s;
    rng_t rng = rng_init((uint32_t)(tooth + 1) * 0x9E3779B1u);
    rng_float(&rng);
    const float tip = rng_range(&rng, 0.35f, 1.0f);
    return tip * (1.0f - fabsf(2.0f * (s - (float)tooth) - 1.0f));
}

void zombie_rag_build(mesh_t* m, const rag_t* desc) {
    // the last rows are the inside
    enum { ROWS = 10, SEGS = 48, HEM = ROWS - 3 };
    pvert_t v[ROWS * SEGS];
    uint32_t colors[ROWS];
    for (int r = 0; r < ROWS; r++) {
        const float t = r <= HEM ? step01(r, HEM + 1) : 1.0f;
        const float up = r > HEM ? 0.03f * (float)(r - HEM) : 0.0f;
        colors[r] = r > HEM ? DARK : desc->color;
        for (int s = 0; s < SEGS; s++) {
            const float a = step_angle(s, SEGS);
            const float bottom = desc->bottom.y + desc->tear * (0.5f - hem_shape(desc, s, SEGS));
            const float fold = 1.0f + 0.05f * t * cosf(a * 5.0f + 1.0f);
            const float shrink = r == ROWS - 1 ? 0.6f : (r > HEM ? 0.90f : 1.0f);
            const float radius = vm_lerp(desc->top.radius, desc->bottom.radius, t) * fold * shrink;
            const float y = vm_lerp(desc->top.y, bottom, t) + up;
            pvert_t* p = &v[r * SEGS + s];
            *p = (pvert_t){ .p = vec3(desc->x + sinf(a) * radius, y, cosf(a) * radius), .b0 = desc->bone };
            if (desc->bone2) {
                p->b1 = desc->bone2;
                p->w = vm_smoothstep(desc->joint + 0.07f, desc->joint - 0.07f, y);
            }
        }
    }
    style_t style = style_cloth(desc->color);
    style.crease = 0.6f;
    mesh_grid(m, style, v, ROWS, SEGS, colors, false);
}

//=== torso ===================================================================
static const knot_t torso_knots[] = {
    { 0.555f, 0.165f }, { 0.62f, 0.172f }, { 0.72f, 0.190f }, { 0.81f, 0.200f }, { 0.89f, 0.178f },
    { 0.945f, 0.125f }, { 0.965f, 0.090f },
};
static const profile_t torso = { torso_knots, COUNTOF(torso_knots) };

// a hole in the tunic, and the ribs behind it
static void build_ribs(mesh_t* m, const zombie_params_t* p) {
    const float angle = 0.52f, y = 0.768f;
    shape_patch(m, &(patch_t){
        .style = style_unlit(DARK),
        .profile = &torso,
        .angle = angle,
        .y = y,
        .half_angle = 0.47f,
        .half_height = 0.088f,
        .power = 2.6f,
        .offset = 0.004f,
        .bone = BONE_CHEST,
    });
    for (int i = 0; i < 3; i++) {
        const float half = i == 1 ? 0.45f : 0.37f;
        style_t style = style_cloth(p->bone);
        style.outline = 0.4f;
        shape_strip(m, &(strip_t){
            .style = style,
            .profile = &torso,
            .y = y + 0.050f * (float)(i - 1),
            .from = angle - half,
            .to = angle + half,
            .width = 0.013f,
            .height = 0.013f,
            .bone = BONE_CHEST,
        });
    }
    shape_patch_frame(m, &(patch_frame_t){
        .style = style_cloth(TINT_DARK),
        .profile = &torso,
        .angle = angle,
        .y = y,
        .half_angle = 0.49f,
        .half_height = 0.093f,
        .power = 2.6f,
        .offset = 0.003f,
        .radius = 0.012f,
        .bone = BONE_CHEST,
    });
}

static void build_torso(mesh_t* m, const zombie_params_t* p) {
    const int first = m->num_verts;
    enum { N = 18 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const float y = vm_lerp(0.555f, 0.965f, vm_clamp((float)(i - 1) / (float)(N - 3), 0.0f, 1.0f));
        const float r = i == 0 || i == N - 1 ? 0.0f : profile_radius(&torso, y);
        rings[i] = ring_xz(vec3(0, y, 0), r, r, BONE_CHEST);
    }
    mesh_tube(m, style_cloth(TINT), rings, N, 32, 0, false);
    build_ribs(m, p);
    // a sewn on patch
    shape_patch(m, &(patch_t){
        .style = style_cloth(TINT_DARK),
        .profile = &torso,
        .angle = -0.62f,
        .y = 0.715f,
        .half_angle = 0.27f,
        .half_height = 0.048f,
        .power = 5,
        .offset = 0.006f,
        .bone = BONE_CHEST,
    });
    // neck
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->skin),
        .pos = { 0, 0.975f, 0 },
        .size = { 0.082f, 0.085f, 0.082f },
        .power_y = 4,
        .bone = BONE_CHEST,
    });
    // trousers, and the lower part of the tunic
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->trousers),
        .pos = { 0, 0.515f, 0 },
        .size = { 0.185f, 0.100f, 0.150f },
        .power_xz = 2.4f,
        .bone = BONE_HIPS,
    });
    zombie_rag_build(m, &(rag_t){
        .color = TINT,
        .top = { 0.625f, 0.172f },
        .bottom = { 0.425f, 0.250f },
        .teeth = 9,
        .tear = 0.12f,
        .bone = BONE_HIPS,
    });
    // rope belt
    shape_hoop(m, &(hoop_t){
        .style = style_cloth(p->rope),
        .pos = { 0, 0.600f, 0 },
        .radius = 0.186f,
        .width = 0.020f,
        .height = 0.022f,
        .bone = BONE_HIPS,
    });
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->rope),
        .pos = { -0.050f, 0.597f, 0.196f },
        .size = { 0.034f, 0.032f, 0.026f },
        .bone = BONE_HIPS,
    });
    for (int i = 0; i < 2; i++) {
        shape_rod(m, &(rod_t){
            .style = style_cloth(p->rope),
            .from = { -0.050f, 0.595f, 0.205f },
            .to = { i ? -0.095f : -0.030f, i ? 0.480f : 0.450f, 0.262f },
            .radius = 0.013f,
            .radius_to = 0.018f,
            .bone = BONE_HIPS,
        });
    }
    parts_apply_shape(m, first, &zombie_shape()->torso, 0);
}

//=== arms ====================================================================
// two thin bones between the elbow and the wrist
static void build_forearm_bones(mesh_t* m, const zombie_params_t* p, float x) {
    const joints_t* joints = &zombie_rest.joints;
    const float elbow = joints->elbow.y, wrist = joints->wrist.y;
    for (int i = 0; i < 2; i++) {
        const float dx = i ? 0.024f : -0.024f;
        shape_rod(m, &(rod_t){
            .style = style_cloth(p->bone),
            .from = { x + 0.5f * dx, elbow, 0 },
            .to = { x + dx, wrist + 0.02f, 0 },
            .radius = 0.018f,
            .bone = BONE_FOREARM,
        });
    }
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->bone),
        .pos = { x, elbow - 0.005f, 0 },
        .size = { 0.047f, 0.040f, 0.044f },
        .bone = BONE_FOREARM,
    });
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->bone),
        .pos = { x, wrist + 0.035f, 0 },
        .size = { 0.047f, 0.026f, 0.034f },
        .bone = BONE_FOREARM,
    });
}

static void build_hand(mesh_t* m, const zombie_params_t* p, int side) {
    const float sx = side ? -1.0f : 1.0f;
    const uint8_t bone = (uint8_t)(BONE_HAND + side);
    const style_t skin = style_cloth(p->skin);
    if (side) {
        // holds the weapon
        shape_blob(m, &(blob_t){
            .style = skin,
            .pos = { 0, 0, 0.005f },
            .size = { 0.060f, 0.060f, 0.064f },
            .power_xz = 2.6f,
            .power_y = 2.6f,
            .res = 14,
            .bone = bone,
        });
        shape_blob(m, &(blob_t){
            .style = skin,
            .pos = { 0.044f, 0.024f, 0.040f },
            .size = { 0.024f, 0.022f, 0.038f },
            .bone = bone,
        });
        return;
    }
    // a claw, the fingers point away from the arm
    shape_blob(m, &(blob_t){
        .style = skin,
        .pos = { 0, -0.010f, 0 },
        .size = { 0.064f, 0.056f, 0.044f },
        .power_xz = 2.5f,
        .power_y = 2.5f,
        .res = 14,
        .bone = bone,
    });
    for (int i = 0; i < 3; i++) {
        const float x = 0.040f * (float)(i - 1);
        const vec3_t knuckle = vec3(x, -0.045f, 0), joint = vec3(1.55f * x, -0.100f, 0.018f);
        shape_rod(m, &(rod_t){ .style = skin, .from = knuckle, .to = joint, .radius = 0.021f, .bone = bone });
        shape_rod(m, &(rod_t){
            .style = skin,
            .from = vm_lerp(knuckle, joint, 0.85f),
            .to = vm_add(joint, vec3(0.1f * x, -0.030f, -0.040f)),
            .radius = 0.020f,
            .radius_to = 0.007f,
            .bone = bone,
        });
    }
    shape_rod(m, &(rod_t){
        .style = skin,
        .from = { -sx * 0.045f, 0.000f, 0 },
        .to = { -sx * 0.098f, -0.045f, -0.015f },
        .radius = 0.022f,
        .radius_to = 0.009f,
        .bone = bone,
    });
}

static void build_arm(mesh_t* m, const zombie_params_t* p, int side) {
    const joints_t* joints = &zombie_rest.joints;
    const shape_t* shape = zombie_shape();
    const float x = side ? -joints->arm.x : joints->arm.x;
    const uint8_t arm = (uint8_t)(BONE_ARM + side), fore = (uint8_t)(BONE_FOREARM + side);
    int first = m->num_verts;
    enum { N = 14 };
    static const knot_t radius[] = {
        { 0, 0.052f }, { 0.35f, 0.053f }, { 0.5f, 0.049f }, { 0.75f, 0.051f }, { 1, 0.040f },
    };
    ring_t rings[N];
    const float bottom = side ? joints->wrist.y : joints->elbow.y + 0.02f;
    for (int i = 0; i < N; i++) {
        const float t = vm_min(step01(i, N - 1), 1.0f);
        const float y = vm_lerp(joints->arm.y, bottom, t);
        const float r = i == N - 1 ? 0.0f : curve(radius, COUNTOF(radius), side ? t : 0.5f * t);
        const float w = side ? vm_smoothstep(joints->elbow.y + 0.05f, joints->elbow.y - 0.05f, y) : 0.0f;
        rings[i] = parts_limb_ring(vec3(x, y, 0), r, arm, fore, w);
    }
    mesh_tube(m, style_cloth(p->skin), rings, N, 16, 0, false);
    if (side == 0) {
        build_forearm_bones(m, p, x);
    }
    // sleeve
    shape_blob(m, &(blob_t){
        .style = style_cloth(TINT),
        .pos = { x, joints->arm.y, 0 },
        .size = vec3f(0.080f),
        .res = 12,
        .bone = arm,
    });
    zombie_rag_build(m, &(rag_t){
        .color = TINT,
        .x = x,
        .top = { joints->arm.y + 0.005f, 0.077f },
        .bottom = { side ? 0.700f : 0.760f, 0.094f },
        .teeth = 5,
        .tear = 0.09f,
        .bone = arm,
    });
    parts_apply_shape(m, first, &shape->arm, side);

    first = m->num_verts;
    build_hand(m, p, side);
    parts_apply_shape(m, first, &shape->hand, side);

    if (side == 0) {
        // the last piece of an old armour
        first = m->num_verts;
        shape_blob(m, &(blob_t){
            .style = style_metal(p->rust),
            .pos = { x + 0.005f, joints->arm.y + 0.012f, 0 },
            .rot = { 0, 0, -0.35f },
            .size = { 0.112f, 0.088f, 0.118f },
            .power_y = 2.4f,
            .res = 14,
            .bone = BONE_SHOULDER_ARMOUR,
        });
        for (int i = 0; i < 3; i++) {
            const float a = 0.9f * (float)(i - 1);
            shape_blob(m, &(blob_t){
                .style = style_trim(p->iron),
                .pos = { x + 0.005f + 0.108f * cosf(a), joints->arm.y - 0.015f, 0.112f * sinf(a) },
                .size = vec3f(0.017f),
                .res = 6,
                .bone = BONE_SHOULDER_ARMOUR,
            });
        }
        parts_apply_shape(m, first, &shape->shoulder_armour, 0);
    }
}

//=== legs ====================================================================
static void build_boot(mesh_t* m, const zombie_params_t* p, float x) {
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->leather),
        .pos = { x, 0.055f, 0.045f },
        .size = { 0.080f, 0.056f, 0.138f },
        .power_xz = 2.4f,
        .power_y = 2.6f,
        .res = 14,
        .bone = BONE_FOOT,
    });
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->leather),
        .pos = { x, 0.120f, -0.010f },
        .size = { 0.070f, 0.080f, 0.072f },
        .power_y = 4,
        .bone = BONE_FOOT,
    });
}

static void build_bare_foot(mesh_t* m, const zombie_params_t* p, float x) {
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->skin),
        .pos = { x, 0.045f, 0.030f },
        .size = { 0.066f, 0.045f, 0.112f },
        .power_xz = 2.4f,
        .res = 14,
        .bone = BONE_FOOT_R,
    });
    for (int i = 0; i < 3; i++) {
        const float size = i == 2 ? 0.034f : 0.025f;
        shape_blob(m, &(blob_t){
            .style = style_cloth(p->skin),
            .pos = { x - 0.046f + 0.046f * (float)i, 0.028f, 0.140f - (i == 0 ? 0.015f : 0.0f) },
            .size = { size, 0.028f, 0.036f },
            .res = 8,
            .bone = BONE_FOOT_R,
        });
    }
}

static void build_leg(mesh_t* m, const zombie_params_t* p, int side) {
    const joints_t* joints = &zombie_rest.joints;
    const shape_t* shape = zombie_shape();
    const float x = side ? -joints->leg.x : joints->leg.x;
    const uint8_t leg = (uint8_t)(BONE_LEG + side), shin = (uint8_t)(BONE_SHIN + side);
    int first = m->num_verts;
    enum { N = 12 };
    static const knot_t radius[] = {
        { 0, 0.062f }, { 0.45f, 0.052f }, { 0.52f, 0.058f }, { 0.75f, 0.050f }, { 1, 0.042f },
    };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N), y = vm_lerp(joints->leg.y, 0.065f, t);
        const float w = vm_smoothstep(joints->knee.y + 0.05f, joints->knee.y - 0.05f, y);
        rings[i] = parts_limb_ring(vec3(x, y, 0), curve(radius, COUNTOF(radius), t), leg, shin, w);
    }
    mesh_tube(m, style_cloth(p->skin), rings, N, 16, 0, false);
    zombie_rag_build(m, &(rag_t){
        .color = p->trousers,
        .x = x,
        .top = { 0.545f, 0.100f },
        .bottom = { side ? 0.335f : 0.205f, side ? 0.108f : 0.112f },
        .teeth = 6,
        .tear = 0.09f,
        .bone = leg,
        .bone2 = shin,
        .joint = joints->knee.y,
    });
    parts_apply_shape(m, first, &shape->leg, side);

    first = m->num_verts;
    if (side == 0) {
        build_boot(m, p, x);
    } else {
        build_bare_foot(m, p, x);
    }
    parts_apply_shape(m, first, &shape->foot, side);
}

void zombie_body_build(mesh_t* m) {
    const zombie_params_t* p = zombie_params();
    const int first = m->num_verts;
    build_torso(m, p);
    for (int side = 0; side < 2; side++) {
        build_arm(m, p, side);
        build_leg(m, p, side);
    }
    parts_build_puffs(m);
    parts_resolve_colors(m, first, p->tunic);
}
