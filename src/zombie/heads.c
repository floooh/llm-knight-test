// LLM maintained
// What the zombie has on its head. The face is always hidden, and one eye is bigger than the other.
#include "zombie/zombie_mesh.h"

// height and angle of the eyes, must match zombie_rest.joints.eye
#define EYE_Y (1.260f)
#define EYE_ANGLE (0.340f)

static void build_eyes(mesh_t* m, const zombie_params_t* p, const profile_t* head, float offset) {
    for (int side = 0; side < 2; side++) {
        const float size = p->sizes.eye_size * (side ? 0.68f : 1.0f);
        shape_patch(m, &(patch_t){
            .style = style_unlit(p->eyes),
            .profile = head,
            .angle = (side ? -1.0f : 1.0f) * EYE_ANGLE * p->sizes.eye_distance,
            .y = EYE_Y,
            .half_angle = 0.150f * size,
            .half_height = 0.080f * size,
            .power = 2.3f,
            .offset = offset,
            .dome = 0.005f,
            .bone = (uint8_t)(BONE_EYE + side),
        });
    }
}

static void build_shell(mesh_t* m, const profile_t* head, style_t style) {
    enum { N = 26 };
    const float bottom = head->knots[0].x, top = head->knots[head->num - 1].x;
    ring_t rings[N + 1];
    for (int i = 0; i < N; i++) {
        // more rows at the top and bottom
        const float y = vm_lerp(bottom, top, 0.5f - 0.5f * cosf(step01(i, N) * VECMATH_PI));
        const float r = profile_radius(head, y);
        rings[i] = ring_xz(vec3(0, y, 0), r, r, BONE_HEAD);
    }
    // closes the top if it's flat
    rings[N] = ring_xz(vec3(0, top, 0), 0, 0, BONE_HEAD);
    mesh_tube(m, style, rings, N + 1, 40, 0, false);
}

// short thread across a seam
static void build_stitch(mesh_t* m, const profile_t* head, float angle, float y, float tilt) {
    const float half = 0.028f;
    shape_rod(m, &(rod_t){
        .style = { DARK, MAT_CLOTH, 0.0f, 0.3f },
        .from = profile_point(head, angle - half / 0.36f, y - half * tilt, 0.007f),
        .to = profile_point(head, angle + half / 0.36f, y + half * tilt, 0.007f),
        .radius = 0.0075f,
        .bone = BONE_HEAD,
    });
}

//=== sack ====================================================================
static const knot_t sack_knots[] = {
    { 1.000f, 0.165f }, { 1.030f, 0.215f }, { 1.080f, 0.300f }, { 1.160f, 0.355f }, { 1.270f, 0.375f },
    { 1.380f, 0.362f }, { 1.490f, 0.305f }, { 1.580f, 0.215f }, { 1.650f, 0.110f }, { 1.680f, 0.0f },
};
static const profile_t sack = { sack_knots, COUNTOF(sack_knots) };

static void build_sack(mesh_t* m, const zombie_params_t* p) {
    int first = m->num_verts;
    const style_t burlap = style_cloth(p->sack);
    build_shell(m, &sack, burlap);
    // tied around the neck
    shape_hoop(m, &(hoop_t){
        .style = style_cloth(p->rope),
        .pos = { 0, 1.018f, 0 },
        .radius = 0.200f,
        .width = 0.024f,
        .height = 0.026f,
        .bone = BONE_HEAD,
    });
    zombie_rag_build(m, &(rag_t){
        .color = p->sack,
        .top = { 1.020f, 0.185f },
        .bottom = { 0.925f, 0.270f },
        .teeth = 8,
        .tear = 0.06f,
        .bone = BONE_HEAD,
    });
    // cut out holes for the eyes
    for (int side = 0; side < 2; side++) {
        const float size = side ? 0.80f : 1.0f, angle = (side ? -1.0f : 1.0f) * EYE_ANGLE * p->sizes.eye_distance;
        shape_patch(m, &(patch_t){
            .style = style_unlit(DARK),
            .profile = &sack,
            .angle = angle,
            .y = EYE_Y,
            .half_angle = 0.262f * size,
            .half_height = 0.112f * size,
            .power = 2.2f,
            .offset = 0.006f,
            .bone = BONE_HEAD,
        });
        shape_patch_frame(m, &(patch_frame_t){
            .style = burlap,
            .profile = &sack,
            .angle = angle,
            .y = EYE_Y,
            .half_angle = 0.270f * size,
            .half_height = 0.116f * size,
            .power = 2.2f,
            .offset = 0.003f,
            .radius = 0.012f,
            .bone = BONE_HEAD,
        });
    }
    build_eyes(m, p, &sack, 0.012f);
    // seam from the forehead to the top, and a patch
    for (int i = 0; i < 4; i++) {
        build_stitch(m, &sack, 0.10f - 0.02f * (float)i, 1.405f + 0.042f * (float)i, (i & 1) ? 0.4f : -0.3f);
    }
    shape_patch(m, &(patch_t){
        .style = style_cloth(TINT),
        .profile = &sack,
        .angle = -0.80f,
        .y = 1.435f,
        .half_angle = 0.30f,
        .half_height = 0.070f,
        .power = 5,
        .offset = 0.007f,
        .bone = BONE_HEAD,
    });
    for (int i = 0; i < 4; i++) {
        const float a = (i & 1) ? -0.52f : -1.08f, y = i < 2 ? 1.400f : 1.468f;
        build_stitch(m, &sack, a, y, 0.1f);
    }
    parts_apply_shape(m, first, &zombie_shape()->head, 0);

    // the corner of the sack is hanging down
    first = m->num_verts;
    enum { N = 24 };
    static const knot_t width[] = {
        { 0, 0.150f }, { 0.25f, 0.110f }, { 0.60f, 0.062f }, { 0.74f, 0.030f }, { 0.86f, 0.055f },
        { 0.97f, 0.040f }, { 1, 0 },
    };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N), w = curve(width, COUNTOF(width), t);
        rings[i] = parts_tail_ring(&zombie_rest, t, w, w * 0.85f);
    }
    mesh_tube(m, burlap, rings, N, 18, 0, false);
    ring_t rope[4];
    for (int i = 0; i < 4; i++) {
        const float w = i == 0 || i == 3 ? 0.0f : 0.040f;
        rope[i] = parts_tail_ring(&zombie_rest, i < 2 ? 0.71f : 0.77f, w, w);
    }
    mesh_tube(m, style_cloth(p->rope), rope, 4, 14, 0, false);
    parts_apply_tail_shape(m, first, zombie_shape(), zombie_rest.tail[0]);
}

//=== rusty bucket ============================================================
static const knot_t bucket_knots[] = {
    { 0.995f, 0.318f }, { 1.10f, 0.342f }, { 1.27f, 0.358f }, { 1.42f, 0.350f }, { 1.56f, 0.330f },
};
static const profile_t bucket = { bucket_knots, COUNTOF(bucket_knots) };

static void build_bucket(mesh_t* m, const zombie_params_t* p) {
    int first = m->num_verts;
    build_shell(m, &bucket, style_metal(p->iron));
    static const struct { float y, radius, height; } bands[] = {
        { 1.005f, 0.322f, 0.024f }, { 1.420f, 0.352f, 0.024f }, { 1.560f, 0.332f, 0.022f },
    };
    for (int i = 0; i < COUNTOF(bands); i++) {
        shape_hoop(m, &(hoop_t){
            .style = style_metal(p->rust),
            .pos = { 0, bands[i].y, 0 },
            .radius = bands[i].radius,
            .width = 0.014f,
            .height = bands[i].height,
            .power = 4,
            .bone = BONE_HEAD,
        });
    }
    // spots of rust
    static const struct { float angle, y, w, h; } spots[] = {
        { 0.92f, 1.10f, 0.20f, 0.050f }, { 1.16f, 1.15f, 0.13f, 0.040f }, { -0.55f, 1.370f, 0.15f, 0.024f },
        { -1.40f, 1.20f, 0.24f, 0.075f }, { 2.30f, 1.31f, 0.30f, 0.060f }, { -2.55f, 1.12f, 0.26f, 0.065f },
        { 0.42f, 1.495f, 0.17f, 0.030f },
    };
    for (int i = 0; i < COUNTOF(spots); i++) {
        shape_patch(m, &(patch_t){
            .style = { p->rust, MAT_CLOTH, 0.0f, 0.3f },
            .profile = &bucket,
            .angle = spots[i].angle,
            .y = spots[i].y,
            .half_angle = spots[i].w,
            .half_height = spots[i].h,
            .offset = 0.004f,
            .bone = BONE_HEAD,
        });
    }
    // slit
    shape_patch(m, &(patch_t){
        .style = style_unlit(DARK),
        .profile = &bucket,
        .y = EYE_Y,
        .half_angle = 0.76f,
        .half_height = 0.092f,
        .power = 4,
        .offset = 0.007f,
        .bone = BONE_HEAD,
    });
    shape_patch_frame(m, &(patch_frame_t){
        .style = style_metal(p->rust),
        .profile = &bucket,
        .y = EYE_Y,
        .half_angle = 0.78f,
        .half_height = 0.098f,
        .power = 4,
        .offset = 0.004f,
        .radius = 0.017f,
        .bone = BONE_HEAD,
    });
    build_eyes(m, p, &bucket, 0.013f);
    for (int i = 0; i < 6; i++) {
        shape_patch(m, &(patch_t){
            .style = style_unlit(DARK),
            .profile = &bucket,
            .angle = 0.14f * ((float)(i % 3) - 1.0f),
            .y = i < 3 ? 1.110f : 1.062f,
            .half_angle = 0.036f,
            .half_height = 0.014f,
            .offset = 0.005f,
            .bone = BONE_HEAD,
        });
    }
    // somebody has already tried to stop it
    const vec3_t tip = vec3(-0.60f, 1.440f, 0.10f), end = vec3(0.66f, 1.530f, -0.12f);
    const vec3_t dir = vm_normalize(vm_sub(end, tip));
    shape_rod(m, &(rod_t){
        .style = style_cloth(p->wood),
        .from = tip,
        .to = end,
        .radius = 0.015f,
        .bone = BONE_HEAD,
    });
    shape_rod(m, &(rod_t){
        .style = style_metal(p->iron),
        .from = mad3(tip, dir, 0.02f),
        .to = mad3(tip, dir, -0.10f),
        .radius = 0.042f,
        .radius_to = 0.002f,
        .bone = BONE_HEAD,
    });
    for (int i = 0; i < 2; i++) {
        shape_blob(m, &(blob_t){
            .style = style_cloth(TINT),
            .pos = mad3(end, dir, -0.075f),
            .rot = { i ? 0.0f : VECMATH_PI * 0.5f, 0.17f, 0.07f },
            .size = { 0.080f, 0.050f, 0.008f },
            .power_y = 4,
            .bone = BONE_HEAD,
        });
    }
    parts_apply_shape(m, first, &zombie_shape()->head, 0);

    // what is left of the plume
    first = m->num_verts;
    enum { N = 22 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N);

        const float ragged = 0.72f + 0.28f * cosf(t * 34.0f);
        const float w = i == N - 1 ? 0.0f : (0.020f + 0.045f * sinf(t * VECMATH_PI)) * ragged;
        rings[i] = parts_tail_ring(&zombie_rest, t, w, 0.45f * w);
    }
    mesh_tube(m, style_cloth(TINT_DARK), rings, N, 12, 0, false);
    parts_apply_tail_shape(m, first, zombie_shape(), zombie_rest.tail[0]);
}

//=== bandage =================================================================
static const knot_t bandage_knots[] = {
    { 0.990f, 0.0f }, { 1.000f, 0.180f }, { 1.060f, 0.285f }, { 1.150f, 0.340f }, { 1.270f, 0.362f },
    { 1.390f, 0.350f }, { 1.500f, 0.290f }, { 1.590f, 0.185f }, { 1.645f, 0.0f },
};
static const profile_t bandage = { bandage_knots, COUNTOF(bandage_knots) };

// one turn around the head, 'gap' is the half angle of an opening at the front
static void build_wrap(mesh_t* m, const zombie_params_t* p, float y, float tilt, float phase, float gap) {
    enum { SEGS = 40 };
    ring_t rings[SEGS];
    for (int i = 0; i < SEGS; i++) {
        const bool open = gap > 0;
        const float a = open ? vm_lerp(gap, 2.0f * VECMATH_PI - gap, step01(i, SEGS)) : step_angle(i, SEGS);
        const float h = y + tilt * sinf(a + phase);
        const bool is_end = open && (i == 0 || i == SEGS - 1);
        rings[i] = (ring_t){
            .c = profile_point(&bandage, a, h, 0.004f),
            .u = vm_mul(vec3(sinf(a), 0, cosf(a)), is_end ? 0.0f : 0.014f),
            .v = { 0, is_end ? 0.0f : 0.040f, 0 },
            .power = 3,
            .b0 = BONE_HEAD,
        };
    }
    mesh_tube(m, style_cloth(p->bandage), rings, SEGS, 10, 0, gap <= 0);
}

static void build_bandage(mesh_t* m, const zombie_params_t* p) {
    int first = m->num_verts;
    build_shell(m, &bandage, style_cloth(p->bandage));
    shape_patch(m, &(patch_t){
        .style = style_unlit(DARK),
        .profile = &bandage,
        .y = EYE_Y,
        .half_angle = 0.80f,
        .half_height = 0.105f,
        .power = 3,
        .offset = 0.005f,
        .bone = BONE_HEAD,
    });
    build_eyes(m, p, &bandage, 0.012f);
    static const struct { float y, tilt, phase, gap; } wraps[] = {
        { 1.055f, 0.012f, 0.5f, 0 }, { 1.120f, 0.020f, 2.6f, 0 }, { 1.205f, 0.015f, 1.0f, 0.74f },
        { 1.285f, 0.022f, 0.2f, 0.80f }, { 1.385f, 0.022f, 2.2f, 0 }, { 1.450f, 0.028f, 0.6f, 0 },
        { 1.525f, 0.022f, 2.9f, 0 }, { 1.585f, 0.012f, 1.2f, 0 },
    };
    for (int i = 0; i < COUNTOF(wraps); i++) {
        build_wrap(m, p, wraps[i].y, wraps[i].tilt, wraps[i].phase, wraps[i].gap);
    }
    parts_apply_shape(m, first, &zombie_shape()->head, 0);

    // the loose end
    first = m->num_verts;
    enum { N = 20 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const bool is_end = i == 0 || i == N - 1;
        rings[i] = parts_tail_ring(&zombie_rest, step01(i, N), is_end ? 0.0f : 0.046f, is_end ? 0.0f : 0.013f);
        rings[i].power = 3;
    }
    mesh_tube(m, style_cloth(p->bandage), rings, N, 12, 0, false);
    parts_apply_tail_shape(m, first, zombie_shape(), zombie_rest.tail[0]);
}

void zombie_head_build(mesh_t* m, head_t head) {
    const zombie_params_t* p = zombie_params();
    const int first = m->num_verts;
    switch (head) {
        case HEAD_SACK: build_sack(m, p); break;
        case HEAD_BUCKET: build_bucket(m, p); break;
        case HEAD_BANDAGE: build_bandage(m, p); break;
        default: break;
    }
    parts_resolve_colors(m, first, p->tunic);
}
