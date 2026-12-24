// LLM maintained
#include "samurai/samurai_mesh.h"

// height and distance of the eyes from the center, must match samurai_rest.joints.eye
#define EYE_Y (1.300f)
#define EYE_ANGLE (0.345f)

static const knot_t head_knots[] = {
    { 1.030f, 0.0f }, { 1.035f, 0.200f }, { 1.10f, 0.285f }, { 1.20f, 0.332f }, { 1.30f, 0.348f },
    { 1.42f, 0.338f }, { 1.54f, 0.280f }, { 1.62f, 0.190f }, { 1.665f, 0.0f },
};
static const profile_t head = { head_knots, COUNTOF(head_knots) };

static void build_head(mesh_t* m, style_t style) {
    enum { N = 26 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        // more rows at the top and bottom
        const float y = vm_lerp(1.030f, 1.665f, 0.5f - 0.5f * cosf(step01(i, N) * VECMATH_PI));
        const float r = profile_radius(&head, y);
        rings[i] = ring_xz(vec3(0, y, 0), r, r, BONE_HEAD);
    }
    mesh_tube(m, style, rings, N, 40, 0, false);
}

// The same eyes as the knight, 'offset' is the distance from the head.
static void build_eyes(mesh_t* m, const samurai_params_t* p, float offset) {
    for (int side = 0; side < 2; side++) {
        shape_patch(m, &(patch_t){
            .style = style_unlit(p->eyes),
            .profile = &head,
            .angle = (side ? -1.0f : 1.0f) * EYE_ANGLE * p->sizes.eye_distance,
            .y = EYE_Y,
            .half_angle = 0.140f * p->sizes.eye_size,
            .half_height = 0.076f * p->sizes.eye_size,
            .power = 2.3f,
            .offset = offset,
            .dome = 0.005f,
            .bone = (uint8_t)(BONE_EYE + side),
        });
    }
}

// The head is wrapped in cloth. It's only dark in the narrow opening for the eyes, a completely dark
// head would look like skin.
static void build_hood(mesh_t* m, const samurai_params_t* p) {
    build_head(m, style_cloth(p->hood));
    shape_patch(m, &(patch_t){
        .style = style_unlit(DARK),
        .profile = &head,
        .y = EYE_Y,
        .half_angle = 0.74f,
        .half_height = 0.096f,
        .power = 3.2f,
        .offset = 0.007f,
        .bone = BONE_HEAD,
    });
    shape_patch_frame(m, &(patch_frame_t){
        .style = style_cloth(p->hood),
        .profile = &head,
        .y = EYE_Y,
        .half_angle = 0.76f,
        .half_height = 0.102f,
        .power = 3.2f,
        .offset = 0.004f,
        .radius = 0.018f,
        .bone = BONE_HEAD,
    });
    build_eyes(m, p, 0.013f);
}

// A cloth in front of the lower half of the head, with folds.
static void build_scarf(mesh_t* m) {
    static const struct { float y, radius, height; } folds[] = {
        { 1.185f, 0.338f, 0.036f }, { 1.125f, 0.318f, 0.040f }, { 1.062f, 0.276f, 0.040f },
    };
    for (int i = 0; i < COUNTOF(folds); i++) {
        shape_hoop(m, &(hoop_t){
            .style = style_cloth(i == 1 ? TINT_DARK : TINT),
            .pos = { 0, folds[i].y, 0 },
            .radius = folds[i].radius,
            .width = 0.026f,
            .height = folds[i].height,
            .bone = BONE_HEAD,
        });
    }
}

// high ponytail, or the mane of the helmet
static void build_tail(mesh_t* m, uint32_t color, uint32_t tie_color, float size) {
    enum { N = 26 };
    static const knot_t width[] = { { 0, 0.030f }, { 0.12f, 0.050f }, { 0.45f, 0.082f }, { 0.80f, 0.056f }, { 1, 0 } };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N), w = size * curve(width, COUNTOF(width), t);
        rings[i] = parts_tail_ring(&samurai_rest, t, w, w * 0.80f);
        rings[i].power = 1.6f;
    }
    mesh_tube(m, style_cloth(color), rings, N, 16, 0, false);
    shape_blob(m, &(blob_t){
        .style = style_cloth(tie_color),
        .pos = vm_lerp(samurai_rest.tail[0], samurai_rest.tail[1], 0.12f),
        .rot = { -0.9f, 0, 0 },
        .size = { 0.052f, 0.026f, 0.052f },
        .power_y = 3,
        .bone = BONE_TAIL,
    });
}

static void apply_tail_shape(mesh_t* m, int first) {
    parts_apply_tail_shape(m, first, samurai_shape(), samurai_rest.tail[0]);
}

//=== kabuto ==================================================================
static const knot_t dome_knots[] = {
    { 1.36f, 0.390f }, { 1.44f, 0.384f }, { 1.54f, 0.345f }, { 1.63f, 0.270f }, { 1.70f, 0.150f }, { 1.725f, 0.0f },
};
static const profile_t dome = { dome_knots, COUNTOF(dome_knots) };

// plain plates in front of the chin and neck
static void build_chin_guard(mesh_t* m, const samurai_params_t* p) {
    for (int i = 0; i < 3; i++) {
        const float t = (float)i;
        shape_band(m, &(band_t){
            .style = style_metal(i == 0 ? p->mask : p->lacquer),
            .from = -1.25f,
            .to = 1.25f,
            .top = { 0.360f - 0.016f * t, 1.215f - 0.066f * t },
            .bottom = { 0.338f - 0.026f * t, 1.135f - 0.062f * t },
            .thickness = 0.011f,
            .res = 22,
            .bone = BONE_HEAD,
        });
    }
}

static void build_kabuto(mesh_t* m, const samurai_params_t* p) {
    const deform_t* deform = &samurai_shape()->head;
    int first = m->num_verts;
    build_hood(m, p);
    build_chin_guard(m, p);

    // dome with ribs
    enum { N = 18, NUM_RIBS = 10 };
    ring_t rings[N + 1];
    for (int i = 0; i <= N; i++) {
        const float t = i == 0 ? 0.0f : step01(i - 1, N);
        const float y = vm_lerp(1.36f, 1.725f, sinf(t * VECMATH_PI * 0.5f));
        const float r = i == 0 ? 0.30f : profile_radius(&dome, y);
        rings[i] = ring_xz(vec3(0, y, 0), r, r, BONE_HEAD);
    }
    mesh_tube(m, style_metal(p->lacquer), rings, N + 1, 44, 0, false);
    for (int i = 0; i < NUM_RIBS; i++) {
        shape_strip(m, &(strip_t){
            .style = style_trim(p->lacquer),
            .profile = &dome,
            .vertical = true,
            .angle = step_angle(i, NUM_RIBS) + VECMATH_PI / NUM_RIBS,
            .from = 1.40f,
            .to = 1.712f,
            .width = 0.012f,
            .height = 0.011f,
            .bone = BONE_HEAD,
        });
    }
    shape_hoop(m, &(hoop_t){
        .style = style_trim(p->gold),
        .pos = { 0, 1.385f, 0 },
        .radius = 0.392f,
        .width = 0.015f,
        .height = 0.022f,
        .power = 4,
        .bone = BONE_HEAD,
    });
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { 0, 1.728f, 0 },
        .size = { 0.062f, 0.026f, 0.062f },
        .bone = BONE_HEAD,
    });
    // brim above the eyes
    shape_band(m, &(band_t){
        .style = style_metal(p->lacquer),
        .from = -1.02f,
        .to = 1.02f,
        .top = { 0.385f, 1.392f },
        .bottom = { 0.482f, 1.372f },
        .thickness = 0.011f,
        .res = 20,
        .bone = BONE_HEAD,
    });

    // neck guard, open at the front
    enum { NUM_LAYERS = 3 };
    for (int i = 0; i < NUM_LAYERS; i++) {
        const float t = (float)i;
        const band_t plate = {
            .style = style_metal(p->lacquer),
            .from = 1.02f + 0.06f * t,
            .to = 2.0f * VECMATH_PI - 1.02f - 0.06f * t,
            .top = { 0.388f + 0.024f * t, 1.372f - 0.078f * t },
            .bottom = { 0.428f + 0.024f * t, 1.272f - 0.078f * t },
            .thickness = 0.010f,
            .res = 30,
            .bone = BONE_HEAD,
        };
        shape_band(m, &plate);
        band_t lacing = plate;
        lacing.style = style_cloth(TINT);
        lacing.style.outline = 0.4f;
        lacing.top.radius = 0.410f + 0.024f * t;
        lacing.top.y = 1.318f - 0.078f * t;
        lacing.bottom.radius = 0.422f + 0.024f * t;
        lacing.bottom.y = 1.286f - 0.078f * t;
        lacing.thickness = 0.016f;
        shape_band(m, &lacing);
    }
    // the front ends of the neck guard are turned outwards
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        shape_blob(m, &(blob_t){
            .style = style_cloth(TINT),
            .pos = { sx * 0.425f, 1.318f, 0.235f },
            .rot = { 0, sx * 0.55f, sx * 0.10f },
            .size = { 0.082f, 0.066f, 0.014f },
            .power_xz = 3,
            .power_y = 2.6f,
            .bone = BONE_HEAD,
        });
        shape_blob(m, &(blob_t){
            .style = style_trim(p->gold),
            .pos = { sx * 0.430f, 1.318f, 0.250f },
            .rot = { 0, sx * 0.55f, 0 },
            .size = { 0.030f, 0.030f, 0.014f },
            .res = 8,
            .bone = BONE_HEAD,
        });
    }

    // golden crescent above the forehead
    enum { NUM_CRESCENT = 30 };
    ring_t crescent[NUM_CRESCENT];
    for (int i = 0; i < NUM_CRESCENT; i++) {
        const float t = step01(i, NUM_CRESCENT), a = vm_lerp(-3.55f, 0.41f, t);
        const vec3_t dir = vec3(cosf(a), sinf(a), 0);
        const float w = 0.052f * powf(fmaxf(sinf(VECMATH_PI * t), 0.0f), 0.8f);
        // the outer edge is a circle
        crescent[i] = (ring_t){
            .c = mad3(vec3(0, 1.755f, 0.415f), dir, 0.285f - w),
            .u = vm_mul(dir, w),
            .v = vec3(0, 0, i == 0 || i == NUM_CRESCENT - 1 ? 0.0f : 0.5f * w + 0.004f),
            .b0 = BONE_HEAD,
        };
    }
    mesh_tube(m, style_trim(p->gold), crescent, NUM_CRESCENT, 12, 0, false);
    parts_apply_shape(m, first, deform, 0);

    first = m->num_verts;
    build_tail(m, p->sash, p->gold, 0.9f);
    apply_tail_shape(m, first);
}

//=== straw hat ===============================================================
static void build_straw_hat(mesh_t* m, const samurai_params_t* p) {
    const int first = m->num_verts;
    build_hood(m, p);
    build_scarf(m);
    // tilted back, otherwise the brim hides the eyes from the usual camera height
    const float tilt = 0.17f;
    static const struct { float radius, y; } rows[] = {
        { 0.0f, 1.630f }, { 0.30f, 1.500f }, { 0.525f, 1.412f }, { 0.552f, 1.406f }, { 0.546f, 1.432f },
        { 0.41f, 1.520f }, { 0.27f, 1.616f }, { 0.13f, 1.712f }, { 0.055f, 1.752f }, { 0.0f, 1.762f },
    };
    enum { STEPS = 3, N = (COUNTOF(rows) - 1) * STEPS + 1 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const int a = i / STEPS < COUNTOF(rows) - 1 ? i / STEPS : COUNTOF(rows) - 2;
        const float t = (float)(i - a * STEPS) / STEPS;
        const float r = vm_lerp(rows[a].radius, rows[a + 1].radius, t), y = vm_lerp(rows[a].y, rows[a + 1].y, t);
        rings[i] = (ring_t){
            .c = { 0, y, 0.015f },
            .u = { r, 0, 0 },
            .v = { 0, tilt * r, r },
            .b0 = BONE_HEAD,
        };
    }
    mesh_tube(m, style_cloth(p->straw), rings, N, 44, 0, false);
    // woven rings
    static const struct { float radius, y; } weave[] = {
        { 0.480f, 1.477f }, { 0.410f, 1.522f }, { 0.335f, 1.572f }, { 0.255f, 1.628f }, { 0.165f, 1.690f },
    };
    for (int i = 0; i < COUNTOF(weave); i++) {
        enum { SEGS = 40 };
        ring_t hoop[SEGS];
        for (int s = 0; s < SEGS; s++) {
            const float a = step_angle(s, SEGS), r = weave[i].radius;
            const vec3_t out = vec3(sinf(a), 0, cosf(a));
            hoop[s] = (ring_t){
                .c = { out.x * r, weave[i].y + tilt * r * cosf(a), 0.015f + out.z * r },
                .u = vm_mul(out, 0.011f),
                .v = { 0, 0.011f, 0 },
                .b0 = BONE_HEAD,
            };
        }
        style_t style = style_cloth(i == 4 ? TINT : p->straw);
        style.outline = 0.45f;
        mesh_tube(m, style, hoop, SEGS, 8, 0, true);
    }
    parts_apply_shape(m, first, &samurai_shape()->head, 0);
}

//=== fox mask ================================================================
#define MASK_OFFSET (0.030f)

static void build_fox_ear(mesh_t* m, const samurai_params_t* p, float sx) {
    enum { N = 9 };
    const vec3_t bottom = vec3(sx * 0.185f, 1.500f, 0.225f), top = vec3(sx * 0.275f, 1.800f, 0.205f);
    for (int inner = 0; inner < 2; inner++) {
        ring_t rings[N];
        for (int i = 0; i < N; i++) {
            const float t = step01(i, N), w = (inner ? 0.056f : 0.100f) * powf(1.0f - t, 0.75f);
            // the inner part is in front of the outer one
            const vec3_t c = vm_lerp(bottom, top, inner ? 0.12f + 0.66f * t : t);
            rings[i] = (ring_t){
                .c = vm_add(c, vec3(0, 0, inner ? 0.026f * (1.0f - 0.6f * t) : 0.0f)),
                .u = { w, 0, -0.35f * sx * w },
                .v = { 0, 0, (inner ? 0.30f : 0.38f) * w },
                .b0 = BONE_HEAD,
            };
        }
        mesh_tube(m, style_cloth(inner ? TINT : p->fox), rings, N, 14, 0, false);
    }
}

static void build_fox_snout(mesh_t* m, const samurai_params_t* p) {
    static const struct { float y, z, w, h; } rows[] = {
        { 1.190f, 0.300f, 0.165f, 0.105f }, { 1.182f, 0.370f, 0.140f, 0.086f }, { 1.172f, 0.430f, 0.100f, 0.064f },
        { 1.166f, 0.485f, 0.066f, 0.046f }, { 1.164f, 0.515f, 0.036f, 0.028f }, { 1.164f, 0.526f, 0.0f, 0.0f },
    };
    ring_t rings[COUNTOF(rows)];
    for (int i = 0; i < COUNTOF(rows); i++) {
        rings[i] = (ring_t){
            .c = { 0, rows[i].y, rows[i].z },
            .u = { rows[i].w, 0, 0 },
            .v = { 0, rows[i].h, 0 },
            .b0 = BONE_HEAD,
        };
    }
    mesh_tube(m, style_cloth(p->fox), rings, COUNTOF(rows), 20, 0, false);
    shape_blob(m, &(blob_t){
        .style = style_cloth(DARK),
        .pos = { 0, 1.186f, 0.512f },
        .size = { 0.034f, 0.024f, 0.024f },
        .res = 8,
        .bone = BONE_HEAD,
    });
}

static void fox_mark(mesh_t* m, float angle, float y, float half_angle, float half_height) {
    shape_patch(m, &(patch_t){
        .style = style_cloth(TINT),
        .profile = &head,
        .angle = angle,
        .y = y,
        .half_angle = half_angle,
        .half_height = half_height,
        .offset = MASK_OFFSET + 0.007f,
        .bone = BONE_HEAD,
    });
}

static void build_fox_mask(mesh_t* m, const samurai_params_t* p) {
    int first = m->num_verts;
    build_head(m, style_cloth(p->hood));
    build_scarf(m);
    shape_patch(m, &(patch_t){
        .style = style_cloth(p->fox),
        .profile = &head,
        .y = 1.320f,
        .half_angle = 1.12f,
        .half_height = 0.225f,
        .power = 2.6f,
        .offset = MASK_OFFSET,
        .bone = BONE_HEAD,
    });
    shape_patch_frame(m, &(patch_frame_t){
        .style = style_cloth(p->fox),
        .profile = &head,
        .y = 1.320f,
        .half_angle = 1.12f,
        .half_height = 0.225f,
        .power = 2.6f,
        .offset = 0.5f * MASK_OFFSET,
        .radius = 0.022f,
        .bone = BONE_HEAD,
    });
    build_fox_snout(m, p);
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        build_fox_ear(m, p, sx);
        shape_patch(m, &(patch_t){
            .style = style_unlit(DARK),
            .profile = &head,
            .angle = sx * (EYE_ANGLE * p->sizes.eye_distance + 0.03f),
            .y = EYE_Y,
            .half_angle = 0.235f,
            .half_height = 0.098f,
            .power = 2.3f,
            .offset = MASK_OFFSET + 0.010f,
            .bone = BONE_HEAD,
        });
        // painted marks: brows and whiskers
        fox_mark(m, sx * 0.30f, 1.452f, 0.105f, 0.022f);
        fox_mark(m, sx * 0.80f, 1.215f, 0.150f, 0.015f);
        fox_mark(m, sx * 0.74f, 1.168f, 0.120f, 0.013f);
    }
    fox_mark(m, 0, 1.468f, 0.050f, 0.046f);
    build_eyes(m, p, MASK_OFFSET + 0.016f);
    // the cord which holds the mask
    shape_band(m, &(band_t){
        .style = style_cloth(TINT),
        .from = 1.05f,
        .to = 2.0f * VECMATH_PI - 1.05f,
        .top = { 0.350f, 1.400f },
        .bottom = { 0.356f, 1.350f },
        .thickness = 0.014f,
        .res = 26,
        .bone = BONE_HEAD,
    });
    parts_apply_shape(m, first, &samurai_shape()->head, 0);

    first = m->num_verts;
    build_tail(m, p->hair, TINT, 1.0f);
    apply_tail_shape(m, first);
}

void samurai_headgear_build(mesh_t* m, headgear_t headgear) {
    const samurai_params_t* p = samurai_params();
    const int first = m->num_verts;
    switch (headgear) {
        case HEADGEAR_KABUTO: build_kabuto(m, p); break;
        case HEADGEAR_STRAW_HAT: build_straw_hat(m, p); break;
        case HEADGEAR_FOX_MASK: build_fox_mask(m, p); break;
        default: break;
    }
    parts_resolve_colors(m, first, p->lacing);
}
