// LLM maintained
#include "knight/knight_mesh.h"
#include "knight/knight_parts.h"

static const knot_t round_profile[] = {
    { 1.00f, 0.315f }, { 1.05f, 0.350f }, { 1.14f, 0.388f }, { 1.26f, 0.405f }, { 1.38f, 0.395f },
    { 1.48f, 0.352f }, { 1.57f, 0.275f }, { 1.64f, 0.170f }, { 1.68f, 0.0f },
};
static const profile_t round_helm = { round_profile, COUNTOF(round_profile) };
#define ROUND_TOP (1.68f)

static const knot_t bucket_profile[] = {
    { 1.00f, 0.305f }, { 1.05f, 0.326f }, { 1.15f, 0.347f }, { 1.255f, 0.352f }, { 1.39f, 0.345f },
    { 1.57f, 0.316f },
};
static const profile_t bucket_helm = { bucket_profile, COUNTOF(bucket_profile) };

// height and distance of the eyes from the center, must match knight_default_joints.eye
#define EYE_Y (1.255f)
#define EYE_X (0.125f)

// small dark hole for breathing
static void helm_hole(mesh_t* m, const profile_t* helm, float angle, float y, float half_angle, float half_height) {
    shape_patch(m, &(patch_t){
        .style = style_unlit(DARK),
        .profile = helm,
        .angle = angle,
        .y = y,
        .half_angle = half_angle,
        .half_height = half_height,
        .offset = 0.004f,
        .bone = BONE_HEAD,
    });
}

static void helm_rivet(mesh_t* m, uint32_t color, const profile_t* helm, float angle, float y, float offset) {
    shape_blob(m, &(blob_t){
        .style = style_trim(color),
        .pos = profile_point(helm, angle, y, offset),
        .size = vec3f(0.015f),
        .res = 6,
        .bone = BONE_HEAD,
    });
}

// center line of the plume, 's' is the position in the bone chain
static vec3_t plume_point(float s) {
    knot_t ky[NUM_PLUME + 1], kz[NUM_PLUME + 1];
    for (int i = 0; i <= NUM_PLUME; i++) {
        ky[i] = (knot_t){ (float)i, knight_default_plume[i].y };
        kz[i] = (knot_t){ (float)i, knight_default_plume[i].z };
    }
    return vec3(0, curve(ky, NUM_PLUME + 1, s), curve(kz, NUM_PLUME + 1, s));
}

// plumes and feathers are attached to the helmet at 'base'
static void apply_plume_shape(mesh_t* m, int first_vert, vec3_t base) {
    const knight_shape_t* shape = knight_shape();
    knight_apply_shape(m, first_vert, &(deform_t){
        .from = base,
        .to = deform_point(&shape->head, base),
        .scale = shape->crest.scale,
    }, 0);
}

// the end of plumes and feathers is a bit lighter
static uint32_t plume_tip_color(uint32_t c) {
    const uint32_t r = ((c >> 16) & 0xFF) + 0x1A, g = ((c >> 8) & 0xFF) + 0x34, b = (c & 0xFF) + 0x0D;
    #define CLAMP_BYTE(v) ((v) > 0xFF ? 0xFF : (v))
    return (CLAMP_BYTE(r) << 16) | (CLAMP_BYTE(g) << 8) | CLAMP_BYTE(b);
    #undef CLAMP_BYTE
}

// a cross section of the plume at t = 0..1, skinned along the bone chain
static ring_t plume_ring(float t, float half_x, float half_up) {
    const float s = t * NUM_PLUME;
    const vec3_t tangent = vm_normalize(vm_sub(plume_point(s + 0.05f), plume_point(s - 0.05f)));
    const vec3_t up = vm_cross(tangent, vec3(1, 0, 0));
    // each vertex blends between the two bones whose segment centers it lies in between
    const float bs = vm_clamp(s - 0.5f, 0.0f, NUM_PLUME - 1.001f);
    const int b = (int)bs;
    return (ring_t){
        .c = plume_point(s),
        .u = vec3(half_x, 0, 0),
        .v = vm_mul(up, half_up),
        .b0 = (uint8_t)(BONE_PLUME + b),
        .b1 = (uint8_t)(BONE_PLUME + b + 1),
        .w = bs - (float)b,
    };
}

// helmet with a visor and a plume
static void build_round_helmet(mesh_t* m, const knight_params_t* p) {
    const profile_t* helm = &round_helm;
    const deform_t* head = &knight_shape()->head;
    int first = m->num_verts;
    ring_t rings[28];
    for (int i = 0; i < COUNTOF(rings); i++) {
        // more rows near the top
        const float y = vm_lerp(1.0f, ROUND_TOP, sinf(step01(i, COUNTOF(rings)) * VECMATH_PI * 0.5f));
        const float r = profile_radius(helm, y);
        rings[i] = ring_xz(vec3(0, y, 0), r, r, BONE_HEAD);
    }
    mesh_tube(m, style_metal(p->steel), rings, COUNTOF(rings), 48, 0, false);
    shape_hoop(m, &(hoop_t){
        .style = style_trim(p->gold),
        .pos = { 0, 1.025f, 0 },
        .radius = 0.338f,
        .width = 0.022f,
        .height = 0.030f,
        .power = 3,
        .bone = BONE_HEAD,
    });

    // visor opening, eyes and breathing holes
    shape_patch(m, &(patch_t){
        .style = style_unlit(DARK),
        .profile = helm,
        .y = EYE_Y,
        .half_angle = 0.80f,
        .half_height = 0.118f,
        .power = 3.2f,
        .offset = 0.007f,
        .bone = BONE_HEAD,
    });
    shape_patch_frame(m, &(patch_frame_t){
        .style = style_trim(p->gold),
        .profile = helm,
        .y = EYE_Y,
        .half_angle = 0.82f,
        .half_height = 0.128f,
        .power = 3.2f,
        .offset = 0.006f,
        .radius = 0.020f,
        .bone = BONE_HEAD,
    });
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        shape_patch(m, &(patch_t){
            .style = style_unlit(p->eyes),
            .profile = helm,
            .angle = sx * 0.315f * p->eye_distance,
            .y = EYE_Y,
            .half_angle = 0.125f * p->eye_size,
            .half_height = 0.082f * p->eye_size,
            .power = 2.3f,
            .offset = 0.016f,
            .dome = 0.006f,
            .bone = (uint8_t)(BONE_EYE + side),
        });
        for (int i = 0; i < 3; i++) {
            helm_hole(m, helm, sx * (0.17f + 0.13f * (float)i), 1.083f + 0.004f * (float)i, 0.034f, 0.015f);
        }
    }

    // golden crest from the visor over the top to the back
    enum { N = 28 };
    ring_t crest[N];
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N);
        const float a = vm_lerp(0.28f, VECMATH_PI - 0.35f, t);   // angle in the YZ plane
        // project a ray from the helmet center onto the profile
        float r = 0.2f;
        for (int j = 0; j < 12; j++) {
            const float y = vm_clamp(1.26f + r * sinf(a), 1.0f, ROUND_TOP - 0.0005f);
            const float pr = profile_radius(helm, y);
            const float d = sqrtf(pr * pr + (y - 1.26f) * (y - 1.26f));
            r = vm_lerp(r, d, 0.5f);
        }
        const vec3_t dir = vec3(0, sinf(a), cosf(a));
        const float taper = 0.4f + 0.6f * sinf(VECMATH_PI * vm_clamp(t * 1.1f, 0.0f, 1.0f));
        crest[i] = (ring_t){
            .c = mad3(vec3(0, 1.26f, 0), dir, r),
            .u = vec3(0.038f * taper, 0, 0),
            .v = vm_mul(dir, 0.022f),
            .power = 2.5f,
            .b0 = BONE_HEAD,
        };
    }
    mesh_tube(m, style_trim(p->gold), crest, N, 12, 0, false);
    knight_apply_shape(m, first, head, 0);

    // plume, skinned along its bone chain
    first = m->num_verts;
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { 0, 1.69f, -0.03f },
        .size = { 0.05f, 0.035f, 0.05f },
        .power_y = 2.5f,
        .bone = BONE_HEAD,
    });
    enum { NUM_RINGS = 30 };
    ring_t plume[NUM_RINGS];
    uint32_t colors[NUM_RINGS];
    static const knot_t width[] = { { 0, 0.025f }, { 0.15f, 0.055f }, { 0.5f, 0.085f }, { 0.8f, 0.07f }, { 1, 0.0f } };
    for (int i = 0; i < NUM_RINGS; i++) {
        const float t = step01(i, NUM_RINGS);
        const float w = curve(width, COUNTOF(width), t);
        plume[i] = plume_ring(t, w * 0.75f, w * 1.15f);
        colors[i] = t < 0.72f ? p->plume : plume_tip_color(p->plume);
    }
    mesh_tube(m, style_cloth(p->plume), plume, NUM_RINGS, 18, colors, false);
    apply_plume_shape(m, first, plume_point(0));

    // the shadows of small details would look like mesh errors
    m->num_shadow_indices = m->num_indices;
    first = m->num_verts;
    for (int side = 0; side < 2; side++) {
        shape_blob(m, &(blob_t){
            .style = style_trim(p->gold),
            .pos = profile_point(helm, side ? -1.35f : 1.35f, EYE_Y, -0.005f),
            .size = vec3f(0.045f),
            .bone = BONE_HEAD,
        });
    }
    knight_apply_shape(m, first, head, 0);
}

#define FEATHER_DEPTH (0.055f)      // how much lower than the plume they are attached

// a flat feather with a notched edge, leaning sideways by 'lean'
static void build_feather(mesh_t* m, uint32_t color, uint32_t tip_color, float lean, float size) {
    enum { N = 48, Q = 20 };
    static const knot_t width[] = {
        { 0, 0.012f }, { 0.10f, 0.030f }, { 0.25f, 0.080f }, { 0.55f, 0.105f }, { 0.80f, 0.085f },
        { 0.93f, 0.045f }, { 1, 0.0f },
    };
    ring_t rings[N];
    uint32_t colors[N];
    for (int pass = 0; pass < 2; pass++) {
        // first the vane, then the quill
        const int num = pass ? Q : N;
        for (int i = 0; i < num; i++) {
            const float t = step01(i, num), len = pass ? t * 0.88f : t;
            const float notch = t * 6.0f - floorf(t * 6.0f);
            const float w = curve(width, COUNTOF(width), t)
                * (t > 0.2f && t < 0.95f ? 1.0f - 0.22f * notch * notch * notch : 1.0f)
                * size;
            const float q = 0.009f * (1.0f - 0.6f * t);
            ring_t ring = pass
                ? plume_ring(len, 0.026f * size + 0.004f, q)
                : plume_ring(len, fminf(w, 0.026f * size), w);
            if (pass == 0) {
                // narrower on the inside of the bend, otherwise the mesh would fold over there
                ring.c = vm_add(ring.c, vm_mul(ring.v, 0.35f));
                ring.v = vm_mul(ring.v, 0.80f);
            }
            // scale from the base, lean outwards, and move the base down to the flat top of the helmet
            const vec3_t base = plume_point(0), d = vm_mul(vm_sub(ring.c, base), size);
            ring.c = vm_add(vec3(0, base.y - FEATHER_DEPTH, base.z), vec3(lean * len * (0.5f + 0.5f * len), d.y, d.z));
            ring.v = vm_add(ring.v, vec3(lean * 2.5f * vm_length(ring.v) * len, 0, 0));
            rings[i] = ring;
            colors[i] = t < 0.75f ? color : tip_color;
        }
        const style_t style = pass ? style_trim(0xFFF0D0) : style_cloth(color);
        mesh_tube(m, style, rings, num, pass ? 8 : 16, pass ? 0 : colors, false);
    }
}

// crusader style bucket helmet: flat top, a cross on the front and two eye slits
static void build_bucket_helmet(mesh_t* m, const knight_params_t* p) {
    const profile_t* helm = &bucket_helm;
    const deform_t* head = &knight_shape()->head;
    int first = m->num_verts;
    enum { SIDE = 16 };
    // the top plate has a beveled edge
    static const struct { float r, y; } top[] = {
        { 0.314f, 1.584f }, { 0.306f, 1.598f }, { 0.289f, 1.607f }, { 0.268f, 1.610f },
        { 0.140f, 1.618f }, { 0.0f, 1.620f },
    };
    ring_t rings[SIDE + COUNTOF(top)];
    for (int i = 0; i < COUNTOF(rings); i++) {
        const float y = i < SIDE ? vm_lerp(1.0f, 1.57f, step01(i, SIDE)) : top[i - SIDE].y;
        const float r = i < SIDE ? profile_radius(helm, y) : top[i - SIDE].r;
        rings[i] = ring_xz(vec3(0, y, 0), r, r, BONE_HEAD);
    }
    mesh_tube(m, style_metal(p->steel), rings, COUNTOF(rings), 48, 0, false);

    knight_apply_shape(m, first, head, 0);

    // three feathers in a golden socket
    first = m->num_verts;
    build_feather(m, p->plume, plume_tip_color(p->plume), 0.0f, 1.0f);
    build_feather(m, CREAM, 0xD5DCEB, 0.30f, 0.85f);
    build_feather(m, CREAM, 0xD5DCEB, -0.30f, 0.85f);
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { 0, 1.632f, -0.03f },
        .size = { 0.055f, 0.035f, 0.055f },
        .power_y = 2.5f,
        .bone = BONE_HEAD,
    });
    const vec3_t plume_base = plume_point(0);
    apply_plume_shape(m, first, vec3(0, plume_base.y - FEATHER_DEPTH, plume_base.z));

    // all the flat details don't cast shadows, these would look like mesh errors
    m->num_shadow_indices = m->num_indices;

    // riveted seams, and a golden rim at the bottom
    first = m->num_verts;
    const struct { uint32_t color; float y, radius, width, height, power; } hoops[] = {
        { p->dark_steel, 1.547f, 0.321f, 0.011f, 0.031f, 5 },
        { p->dark_steel, EYE_Y, 0.352f, 0.009f, 0.026f, 5 },
        { p->gold, 1.022f, 0.318f, 0.020f, 0.027f, 3 },
    };
    for (int i = 0; i < COUNTOF(hoops); i++) {
        shape_hoop(m, &(hoop_t){
            .style = style_trim(hoops[i].color),
            .pos = { 0, hoops[i].y, 0 },
            .radius = hoops[i].radius,
            .width = hoops[i].width,
            .height = hoops[i].height,
            .power = hoops[i].power,
            .bone = BONE_HEAD,
        });
    }

    // the cross, the horizontal bar is thicker to cover the vertical bar
    shape_strip(m, &(strip_t){
        .style = style_trim(p->gold),
        .profile = helm,
        .vertical = true,
        .from = 1.03f,
        .to = 1.584f,
        .width = 0.031f,
        .flare = 0.020f,
        .height = 0.016f,
        .bone = BONE_HEAD,
    });
    shape_strip(m, &(strip_t){
        .style = style_trim(p->gold),
        .profile = helm,
        .y = EYE_Y,
        .from = -1.12f,
        .to = 1.12f,
        .width = 0.090f,
        .flare = 0.024f,
        .height = 0.021f,
        .bone = BONE_HEAD,
    });

    for (int i = 0; i < 12; i++) {
        helm_rivet(m, p->steel, helm, 2.0f * VECMATH_PI * ((float)i + 0.5f) / 12.0f, 1.547f, 0.013f);
    }
    for (int i = 0; i < 7; i++) {
        helm_rivet(m, p->steel, helm, vm_lerp(1.45f, 2.0f * VECMATH_PI - 1.45f, step01(i, 7)), EYE_Y, 0.008f);
    }
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        const float angle = asinf(EYE_X / 0.352f), eye_angle = asinf(EYE_X * p->eye_distance / 0.352f);
        shape_patch(m, &(patch_t){
            .style = style_unlit(DARK),
            .profile = helm,
            .angle = sx * (angle + 0.050f),
            .y = EYE_Y,
            .half_angle = 0.30f,
            .half_height = 0.068f,
            .power = 3.5f,
            .offset = 0.028f,
            .bone = BONE_HEAD,
        });
        shape_patch(m, &(patch_t){
            .style = style_unlit(p->eyes),
            .profile = helm,
            .angle = sx * eye_angle,
            .y = EYE_Y,
            .half_angle = 0.115f * p->eye_size,
            .half_height = 0.050f * p->eye_size,
            .power = 2.3f,
            .offset = 0.033f,
            .dome = 0.005f,
            .bone = (uint8_t)(BONE_EYE + side),
        });
        helm_rivet(m, p->steel, helm, sx * 1.03f, EYE_Y + 0.066f, 0.019f);
        helm_rivet(m, p->steel, helm, sx * 1.03f, EYE_Y - 0.066f, 0.019f);
        // breathing holes
        for (int i = 0; i < 7; i++) {
            const bool upper = i < 4;
            const float a = upper ? 0.20f + 0.13f * (float)i : 0.265f + 0.13f * (float)(i - 4);
            helm_hole(m, helm, sx * a, upper ? 1.122f : 1.075f, 0.032f, 0.013f);
        }
    }
    knight_apply_shape(m, first, head, 0);
}

// Pointed helmet with a visor like the snout of a dog ('hounskull'), and a chainmail collar.
static const knot_t hound_profile[] = {
    { 1.00f, 0.318f }, { 1.05f, 0.352f }, { 1.14f, 0.386f }, { 1.26f, 0.400f }, { 1.38f, 0.378f },
    { 1.50f, 0.320f }, { 1.60f, 0.235f }, { 1.68f, 0.125f }, { 1.74f, 0.0f },
};
static const profile_t hound_helm = { hound_profile, COUNTOF(hound_profile) };
#define HOUND_TOP (1.74f)

// cross section of the snout at t = 0..1, from inside of the helmet to the tip
static ring_t snout_ring(float t) {
    static const knot_t width[] = {
        { 0, 0.250f }, { 0.35f, 0.225f }, { 0.58f, 0.150f }, { 0.80f, 0.118f }, { 0.93f, 0.098f }, { 1, 0 },
    };
    static const knot_t height[] = {
        { 0, 0.160f }, { 0.35f, 0.150f }, { 0.58f, 0.118f }, { 0.80f, 0.094f }, { 0.93f, 0.076f }, { 1, 0 },
    };
    return (ring_t){
        .c = vec3(0, 1.125f - 0.015f * t, vm_lerp(0.18f, 0.70f, t)),
        .u = vec3(curve(width, COUNTOF(width), t), 0, 0),
        .v = vec3(0, curve(height, COUNTOF(height), t), 0),
        .power = 1.9f,      // with a slight ridge
        .b0 = BONE_HEAD,
    };
}

static void build_snout(mesh_t* m, const knight_params_t* p) {
    enum { N = 26 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        // more rows at the tip
        const float t = sinf(step01(i, N) * VECMATH_PI * 0.5f);
        rings[i] = snout_ring(t);
    }
    mesh_tube(m, style_metal(p->steel), rings, N, 32, 0, false);
    // the nose
    shape_blob(m, &(blob_t){
        .style = style_metal(p->dark_steel),
        .pos = { 0, 1.158f, 0.672f },
        .size = { 0.062f, 0.046f, 0.044f },
        .power_xz = 2.4f,
        .bone = BONE_HEAD,
    });
}

// breathing holes on both sides of the snout
static void build_snout_holes(mesh_t* m) {
    static const struct { float t, angle; } holes[] = {
        { 0.50f, 0.30f }, { 0.62f, 0.30f }, { 0.74f, 0.30f }, { 0.55f, -0.25f }, { 0.67f, -0.25f },
    };
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < COUNTOF(holes); i++) {
            const ring_t ring = snout_ring(holes[i].t);
            const vec3_t pos = superellipse(ring.c, ring.u, ring.v, ring.power, holes[i].angle);
            shape_blob(m, &(blob_t){
                .style = style_unlit(DARK),
                .pos = mirror_x(pos, side),
                .size = vec3f(0.014f),
                .res = 6,
                .bone = BONE_HEAD,
            });
        }
    }
}

static void build_hound_helmet(mesh_t* m, const knight_params_t* p) {
    const profile_t* helm = &hound_helm;
    const deform_t* head = &knight_shape()->head;
    int first = m->num_verts;
    ring_t rings[28];
    for (int i = 0; i < COUNTOF(rings); i++) {
        // more rows near the top
        const float y = vm_lerp(1.0f, HOUND_TOP, sinf(step01(i, COUNTOF(rings)) * VECMATH_PI * 0.5f));
        const float r = profile_radius(helm, y);
        rings[i] = ring_xz(vec3(0, y, 0), r, r, BONE_HEAD);
    }
    mesh_tube(m, style_metal(p->steel), rings, COUNTOF(rings), 48, 0, false);
    shape_hoop(m, &(hoop_t){
        .style = style_cloth(p->mail),
        .pos = { 0, 1.022f, 0 },
        .radius = 0.330f,
        .width = 0.034f,
        .height = 0.046f,
        .power = 3,
        .bone = BONE_HEAD,
    });
    build_snout(m, p);
    knight_apply_shape(m, first, head, 0);

    // a thin tail instead of a plume
    first = m->num_verts;
    enum { NUM_RINGS = 24 };
    static const knot_t width[] = { { 0, 0.022f }, { 0.2f, 0.040f }, { 0.6f, 0.056f }, { 0.85f, 0.040f }, { 1, 0 } };
    ring_t tail[NUM_RINGS];
    uint32_t colors[NUM_RINGS];
    for (int i = 0; i < NUM_RINGS; i++) {
        const float t = step01(i, NUM_RINGS), w = curve(width, COUNTOF(width), t);
        tail[i] = plume_ring(t, w, w);
        colors[i] = t < 0.65f ? p->plume : plume_tip_color(p->plume);
    }
    mesh_tube(m, style_cloth(p->plume), tail, NUM_RINGS, 14, colors, false);
    shape_hoop(m, &(hoop_t){
        .style = style_trim(p->gold),
        .pos = { 0, 1.700f, -0.03f },
        .radius = 0.034f,
        .width = 0.018f,
        .height = 0.026f,
        .bone = BONE_HEAD,
    });
    apply_plume_shape(m, first, plume_point(0));

    // the shadows of small details would look like mesh errors
    m->num_shadow_indices = m->num_indices;
    first = m->num_verts;
    build_snout_holes(m);
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        const float slit_angle = sx * 0.33f;
        shape_patch(m, &(patch_t){
            .style = style_unlit(DARK),
            .profile = helm,
            .angle = slit_angle,
            .y = EYE_Y + 0.010f,
            .half_angle = 0.245f,
            .half_height = 0.086f,
            .power = 2.6f,
            .offset = 0.007f,
            .bone = BONE_HEAD,
        });
        shape_patch_frame(m, &(patch_frame_t){
            .style = style_trim(p->gold),
            .profile = helm,
            .angle = slit_angle,
            .y = EYE_Y + 0.010f,
            .half_angle = 0.255f,
            .half_height = 0.092f,
            .power = 2.6f,
            .offset = 0.006f,
            .radius = 0.015f,
            .bone = BONE_HEAD,
        });
        shape_patch(m, &(patch_t){
            .style = style_unlit(p->eyes),
            .profile = helm,
            .angle = sx * 0.315f * p->eye_distance,
            .y = EYE_Y + 0.010f,
            .half_angle = 0.110f * p->eye_size,
            .half_height = 0.064f * p->eye_size,
            .power = 2.3f,
            .offset = 0.016f,
            .dome = 0.006f,
            .bone = (uint8_t)(BONE_EYE + side),
        });
        // the hinges of the visor
        shape_blob(m, &(blob_t){
            .style = style_trim(p->gold),
            .pos = profile_point(helm, sx * 1.30f, EYE_Y, -0.005f),
            .size = vec3f(0.045f),
            .bone = BONE_HEAD,
        });
    }
    knight_apply_shape(m, first, head, 0);
}

void knight_helmet_build(mesh_t* m, helmet_t helmet) {
    const knight_params_t* p = knight_params();
    switch (helmet) {
        case HELMET_BUCKET: build_bucket_helmet(m, p); break;
        case HELMET_ROUND: build_round_helmet(m, p); break;
        case HELMET_HOUND: build_hound_helmet(m, p); break;
        default: break;
    }
}
