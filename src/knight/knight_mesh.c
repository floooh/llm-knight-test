// LLM maintained
// builds the skinned knight and helmet meshes in the rest pose (facing +Z)
#include "procgen/shapes.h"
#include "procgen/logo.h"
#include "knight/knight_mesh.h"

#define STEEL   (0xB9C4D6)
#define STEEL_D (0x7F8BA3)
#define BLADE   (0xDCE8F5)
#define GOLD    (0xF2B632)
#define BLUE    (0x2B62C9)
#define BLUE_D  (0x1C3F8F)
#define RED     (0xD8302F)
#define MAIL    (0x4A5068)
#define LEATHER (0x7A4526)
#define DARK    (0x14131F)
#define EYE     (0xFFF6D8)

#define SMOOTH (0.3f)
#define HARD (0.85f)

static style_t cloth(uint32_t c) {
    return (style_t){ c, MAT_CLOTH, 1.0f, SMOOTH };
}
static style_t metal(uint32_t c) {
    return (style_t){ c, MAT_METAL, 1.0f, SMOOTH };
}
static style_t unlit(uint32_t c) {
    return (style_t){ c, MAT_UNLIT, 0.0f, SMOOTH };
}
static style_t trim(uint32_t c) {
    return (style_t){ c, MAT_METAL, 0.6f, SMOOTH };
}

//=== helmet ==================================================================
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

// height and distance of the eyes from the center, must match knight_joints.eye
#define EYE_Y (1.255f)
#define EYE_X (0.125f)

// small dark hole for breathing
static void helm_hole(mesh_t* m, const profile_t* helm, float angle, float y, float half_angle, float half_height) {
    shape_patch(m, &(patch_t){
        .style = unlit(DARK),
        .profile = helm,
        .angle = angle,
        .y = y,
        .half_angle = half_angle,
        .half_height = half_height,
        .offset = 0.004f,
        .bone = BONE_HEAD,
    });
}

static void helm_rivet(mesh_t* m, const profile_t* helm, float angle, float y, float offset) {
    shape_blob(m, &(blob_t){
        .style = trim(STEEL),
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
        ky[i] = (knot_t){ (float)i, joint_plume[i].y };
        kz[i] = (knot_t){ (float)i, joint_plume[i].z };
    }
    return vec3(0, curve(ky, NUM_PLUME + 1, s), curve(kz, NUM_PLUME + 1, s));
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
static void build_round_helmet(mesh_t* m) {
    const profile_t* helm = &round_helm;
    ring_t rings[28];
    for (int i = 0; i < COUNTOF(rings); i++) {
        // more rows near the top
        const float y = vm_lerp(1.0f, ROUND_TOP, sinf(step01(i, COUNTOF(rings)) * VECMATH_PI * 0.5f));
        const float r = profile_radius(helm, y);
        rings[i] = ring_xz(vec3(0, y, 0), r, r, BONE_HEAD);
    }
    mesh_tube(m, metal(STEEL), rings, COUNTOF(rings), 48, 0, false);
    shape_hoop(m, &(hoop_t){
        .style = trim(GOLD),
        .pos = { 0, 1.025f, 0 },
        .radius = 0.338f,
        .width = 0.022f,
        .height = 0.030f,
        .power = 3,
        .bone = BONE_HEAD,
    });

    // visor opening, eyes and breathing holes
    shape_patch(m, &(patch_t){
        .style = unlit(DARK),
        .profile = helm,
        .y = EYE_Y,
        .half_angle = 0.80f,
        .half_height = 0.118f,
        .power = 3.2f,
        .offset = 0.007f,
        .bone = BONE_HEAD,
    });
    shape_patch_frame(m, &(patch_frame_t){
        .style = trim(GOLD),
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
            .style = unlit(EYE),
            .profile = helm,
            .angle = sx * 0.315f,
            .y = EYE_Y,
            .half_angle = 0.125f,
            .half_height = 0.082f,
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
    mesh_tube(m, trim(GOLD), crest, N, 12, 0, false);

    // plume, skinned along its bone chain
    shape_blob(m, &(blob_t){
        .style = trim(GOLD),
        .pos = { 0, 1.69f, -0.03f },
        .size = { 0.05f, 0.035f, 0.05f },
        .power_y = 2.5f,
        .bone = BONE_HEAD,
    });
    enum { P = 30 };
    ring_t plume[P];
    uint32_t colors[P];
    static const knot_t width[] = { { 0, 0.025f }, { 0.15f, 0.055f }, { 0.5f, 0.085f }, { 0.8f, 0.07f }, { 1, 0.0f } };
    for (int i = 0; i < P; i++) {
        const float t = step01(i, P);
        const float w = curve(width, COUNTOF(width), t);
        plume[i] = plume_ring(t, w * 0.75f, w * 1.15f);
        colors[i] = t < 0.72f ? RED : 0xF2643C;
    }
    mesh_tube(m, cloth(RED), plume, P, 18, colors, false);

    // the shadows of small details would look like mesh errors
    m->num_shadow_indices = m->num_indices;
    for (int side = 0; side < 2; side++) {
        shape_blob(m, &(blob_t){
            .style = trim(GOLD),
            .pos = profile_point(helm, side ? -1.35f : 1.35f, EYE_Y, -0.005f),
            .size = vec3f(0.045f),
            .bone = BONE_HEAD,
        });
    }
}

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
            ring.c = vm_add(vec3(0, base.y - 0.055f, base.z), vec3(lean * len * (0.5f + 0.5f * len), d.y, d.z));
            ring.v = vm_add(ring.v, vec3(lean * 2.5f * vm_length(ring.v) * len, 0, 0));
            rings[i] = ring;
            colors[i] = t < 0.75f ? color : tip_color;
        }
        mesh_tube(m, pass ? trim(0xFFF0D0) : cloth(color), rings, num, pass ? 8 : 16, pass ? 0 : colors, false);
    }
}

// crusader style bucket helmet: flat top, a cross on the front and two eye slits
static void build_bucket_helmet(mesh_t* m) {
    const profile_t* helm = &bucket_helm;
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
    mesh_tube(m, metal(STEEL), rings, COUNTOF(rings), 48, 0, false);

    // three feathers in a golden socket
    build_feather(m, RED, 0xF2643C, 0.0f, 1.0f);
    build_feather(m, 0xF4EEE0, 0xD5DCEB, 0.30f, 0.85f);
    build_feather(m, 0xF4EEE0, 0xD5DCEB, -0.30f, 0.85f);
    shape_blob(m, &(blob_t){
        .style = trim(GOLD),
        .pos = { 0, 1.632f, -0.03f },
        .size = { 0.055f, 0.035f, 0.055f },
        .power_y = 2.5f,
        .bone = BONE_HEAD,
    });

    // all the flat details don't cast shadows, these would look like mesh errors
    m->num_shadow_indices = m->num_indices;

    // riveted seams, and a golden rim at the bottom
    static const struct { uint32_t color; float y, radius, width, height, power; } hoops[] = {
        { STEEL_D, 1.547f, 0.321f, 0.011f, 0.031f, 5 },
        { STEEL_D, EYE_Y, 0.352f, 0.009f, 0.026f, 5 },
        { GOLD, 1.022f, 0.318f, 0.020f, 0.027f, 3 },
    };
    for (int i = 0; i < COUNTOF(hoops); i++) {
        shape_hoop(m, &(hoop_t){
            .style = trim(hoops[i].color),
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
        .style = trim(GOLD),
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
        .style = trim(GOLD),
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
        helm_rivet(m, helm, 2.0f * VECMATH_PI * ((float)i + 0.5f) / 12.0f, 1.547f, 0.013f);
    }
    for (int i = 0; i < 7; i++) {
        helm_rivet(m, helm, vm_lerp(1.45f, 2.0f * VECMATH_PI - 1.45f, step01(i, 7)), EYE_Y, 0.008f);
    }
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        const float angle = asinf(EYE_X / 0.352f);
        shape_patch(m, &(patch_t){
            .style = unlit(DARK),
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
            .style = unlit(EYE),
            .profile = helm,
            .angle = sx * angle,
            .y = EYE_Y,
            .half_angle = 0.115f,
            .half_height = 0.050f,
            .power = 2.3f,
            .offset = 0.033f,
            .dome = 0.005f,
            .bone = (uint8_t)(BONE_EYE + side),
        });
        helm_rivet(m, helm, sx * 1.03f, EYE_Y + 0.066f, 0.019f);
        helm_rivet(m, helm, sx * 1.03f, EYE_Y - 0.066f, 0.019f);
        // breathing holes
        for (int i = 0; i < 7; i++) {
            const bool upper = i < 4;
            const float a = upper ? 0.20f + 0.13f * (float)i : 0.265f + 0.13f * (float)(i - 4);
            helm_hole(m, helm, sx * a, upper ? 1.122f : 1.075f, 0.032f, 0.013f);
        }
    }
}

void knight_helmet_build(mesh_t* m, helmet_t helmet) {
    if (helmet == HELMET_BUCKET) {
        build_bucket_helmet(m);
    } else {
        build_round_helmet(m);
    }
}

//=== torso ===================================================================
static const lathe_row_t torso[] = {
    { 0.52f, 0.0f, 0.0f, 0 }, { 0.525f, 0.18f, 0.15f, 0 }, { 0.60f, 0.215f, 0.180f, 0.004f },
    { 0.70f, 0.240f, 0.205f, 0.010f }, { 0.79f, 0.245f, 0.205f, 0.008f }, { 0.88f, 0.215f, 0.170f, 0 },
    { 0.95f, 0.15f, 0.13f, 0 }, { 1.0f, 0.12f, 0.12f, 0 },
};
#define TORSO_POWER (2.3f)

// the front side of the torso
static float torso_z(float x, float y) {
    knot_t kx[COUNTOF(torso)], kz[COUNTOF(torso)], ko[COUNTOF(torso)];
    for (int i = 0; i < COUNTOF(torso); i++) {
        kx[i] = (knot_t){ torso[i].y, torso[i].rx };
        kz[i] = (knot_t){ torso[i].y, torso[i].rz };
        ko[i] = (knot_t){ torso[i].y, torso[i].z };
    }
    const float u = fminf(fabsf(x) / curve(kx, COUNTOF(kx), y), 1.0f);
    return curve(ko, COUNTOF(ko), y)
        + curve(kz, COUNTOF(kz), y) * powf(1.0f - powf(u, TORSO_POWER), 1.0f / TORSO_POWER);
}

// a flat block on the chest, bent along the torso
static void chest_block(mesh_t* m, uint32_t color, float x0, float x1, float y0, float y1, float height) {
    enum { N = 9 };
    pvert_t v[N][4];
    for (int i = 0; i < N; i++) {
        const float x = vm_lerp(x0, x1, step01(i, N));
        for (int j = 0; j < 4; j++) {
            const float y = (j == 0 || j == 3) ? y0 : y1;
            v[i][j] = (pvert_t){ .p = vec3(x, y, torso_z(x, y) + (j < 2 ? height : -0.02f)), .b0 = BONE_CHEST };
        }
    }
    mesh_grid(m, (style_t){ color, MAT_CLOTH, 0.0f, HARD }, &v[0][0], N, 4, 0, false);
}

// the sokol logo with a drop shadow, neighbouring pixels are merged into a single block
static void build_logo(mesh_t* m) {
    const float size = 0.029f, left = -3.0f * size, top = 0.735f + 3.5f * size, shadow = size / 3.0f;
    for (int row = 0; row < LOGO_ROWS; row++) {
        const float y1 = top - (float)row * size, y0 = y1 - size;
        int num = 0;
        for (int col = 0; col < LOGO_COLS; col += num > 0 ? num : 1) {
            const uint32_t color = logo_pixels[row][col];
            num = 0;
            while (color != 0 && col + num < LOGO_COLS && logo_pixels[row][col + num] == color) {
                num++;
            }
            if (num > 0) {
                const float x0 = left + (float)col * size, x1 = x0 + (float)num * size;
                chest_block(m, color, x0, x1, y0, y1, 0.012f);
                chest_block(m, DARK, x0 + shadow, x1 + shadow, y0 - shadow, y1 - shadow, 0.005f);
            }
        }
    }
}

static void build_torso(mesh_t* m) {
    shape_lathe(m, &(lathe_t){
        .style = cloth(BLUE),
        .rows = torso,
        .num_rows = COUNTOF(torso),
        .power = TORSO_POWER,
        .bone = BONE_CHEST,
    });
    shape_hoop(m, &(hoop_t){
        .style = metal(STEEL),
        .pos = { 0, 0.935f, 0 },
        .radius = 0.175f,
        .radius_z = 0.15f,
        .width = 0.045f,
        .height = 0.035f,
        .power = 2.2f,
        .bone = BONE_CHEST,
    });

    build_logo(m);

    // belt with a buckle and a pouch
    shape_hoop(m, &(hoop_t){
        .style = cloth(LEATHER),
        .pos = { 0, 0.555f, 0 },
        .radius = 0.207f,
        .radius_z = 0.175f,
        .width = 0.020f,
        .height = 0.036f,
        .power = 5,
        .bone = BONE_HIPS,
    });
    shape_blob(m, &(blob_t){
        .style = trim(GOLD),
        .pos = { 0, 0.555f, 0.192f },
        .size = { 0.052f, 0.046f, 0.018f },
        .power_xz = 5,
        .power_y = 5,
        .res = 8,
        .bone = BONE_HIPS,
    });
    shape_blob(m, &(blob_t){
        .style = cloth(LEATHER),
        .pos = { 0.185f, 0.50f, 0.115f },
        .rot = { 0, 0.95f, 0 },
        .size = { 0.052f, 0.052f, 0.034f },
        .power_xz = 4,
        .power_y = 3.5f,
        .bone = BONE_HIPS,
    });

    // tabard skirt follows the thighs
    enum { ROWS = 10, SEGS = 40 };
    pvert_t v[ROWS * SEGS];
    uint32_t colors[ROWS];
    for (int r = 0; r < ROWS; r++) {
        const bool inside = r >= ROWS - 2;
        const float d = inside ? (r == ROWS - 1 ? 0.35f : 0.98f) : (float)r / (ROWS - 3);
        const float shrink = inside ? 0.022f : 0.0f;
        colors[r] = r >= ROWS - 3 ? BLUE_D : (r >= ROWS - 4 ? GOLD : BLUE);
        for (int s = 0; s < SEGS; s++) {
            const float a = step_angle(s, SEGS);
            const float ruffle = 1.0f + 0.045f * d * cosf(a * 8.0f);
            const float rx = vm_lerp(0.195f, 0.275f, d) * ruffle - shrink;
            const float rz = vm_lerp(0.165f, 0.235f, d) * ruffle - shrink;
            const float x = cosf(a) * rx, z = sinf(a) * rz;
            v[r * SEGS + s] = (pvert_t){
                .p = vec3(x, vm_lerp(0.555f, 0.335f, d), z),
                .b0 = BONE_HIPS,
                .b1 = x > 0 ? BONE_LEG : BONE_LEG_R,
                .w = 0.65f * d * vm_smoothstep(0.0f, 0.12f, fabsf(x)),
            };
        }
    }
    mesh_grid(m, cloth(BLUE), v, ROWS, SEGS, colors, false);
}

//=== limbs ===================================================================
static ring_t limb_ring(vec3_t p, float r, uint8_t b0, uint8_t b1, float w) {
    ring_t ring = ring_xz(p, r, r, b0);
    ring.b1 = b1;
    ring.w = w;
    return ring;
}

static void build_limbs(mesh_t* m, int side) {
    const float sx = side ? -1.0f : 1.0f;
    const uint8_t arm = (uint8_t)(BONE_ARM + side);
    const uint8_t fore = (uint8_t)(BONE_FOREARM + side);
    const uint8_t hand = (uint8_t)(BONE_HAND + side);
    const uint8_t leg = (uint8_t)(BONE_LEG + side);
    const uint8_t shin = (uint8_t)(BONE_SHIN + side);
    const uint8_t foot = (uint8_t)(BONE_FOOT + side);

    // chainmail sleeve and trousers with smooth skinning across the joint
    enum { N = 16 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N);
        const float y = vm_lerp(knight_joints.arm.y + 0.02f, knight_joints.wrist.y, t);
        rings[i] = limb_ring(
            vec3(sx * knight_joints.arm.x, y, 0), vm_lerp(0.075f, 0.058f, t), arm, fore,
            vm_smoothstep(knight_joints.elbow.y + 0.06f, knight_joints.elbow.y - 0.06f, y)
        );
    }
    mesh_tube(m, cloth(MAIL), rings, N, 18, 0, false);
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N);
        const float y = vm_lerp(knight_joints.leg.y + 0.02f, knight_joints.ankle.y, t);
        rings[i] = limb_ring(
            vec3(sx * knight_joints.leg.x, y, 0), vm_lerp(0.095f, 0.07f, t), leg, shin,
            vm_smoothstep(knight_joints.knee.y + 0.06f, knight_joints.knee.y - 0.06f, y)
        );
    }
    mesh_tube(m, cloth(MAIL), rings, N, 18, 0, false);

    // pauldrons, and a round shoulder below
    const uint8_t pauldron = (uint8_t)(BONE_PAULDRON + side);
    shape_blob(m, &(blob_t){
        .style = cloth(MAIL),
        .pos = { sx * knight_joints.arm.x, knight_joints.arm.y, 0 },
        .size = vec3f(0.080f),
        .res = 12,
        .bone = arm,
    });
    for (int layer = 0; layer < 2; layer++) {
        const float s = layer ? 1.0f : 0.90f, y = layer ? 0.885f : 0.835f;
        ring_t dome[12];
        uint32_t colors[12];
        for (int i = 0; i < 12; i++) {
            const float a = VECMATH_PI * 0.5f * (float)i / 11.0f - 0.25f;
            const float r = i == 11 ? 0 : cosf(a);
            const vec3_t axis = vm_normalize(vec3(sx * 0.42f, 1, 0));
            const vec3_t u = vm_normalize(vm_cross(axis, vec3(0, 0, 1)));
            dome[i] = (ring_t){
                .c = mad3(vec3(sx * 0.285f, y, 0), axis, 0.115f * s * sinf(a + (i == 11 ? 0.25f : 0))),
                .u = vm_mul(u, 0.132f * s * r),
                .v = vec3(0, 0, 0.145f * s * r),
                .power = 2.2f,
                .b0 = pauldron,
            };
            colors[i] = i < 2 ? GOLD : STEEL;
        }
        mesh_tube(m, metal(STEEL), dome, 12, 28, colors, false);
    }

    // gauntlet: flared cuff on the forearm, fist and thumb on the hand
    static const lathe_row_t cuff[] = {
        { 0.485f, 0.0f, 0.0f, 0 }, { 0.487f, 0.066f, 0.066f, 0 }, { 0.55f, 0.074f, 0.074f, 0 },
        { 0.62f, 0.092f, 0.092f, 0 }, { 0.635f, 0.092f, 0.092f, 0 }, { 0.63f, 0.05f, 0.05f, 0 },
    };
    shape_lathe(m, &(lathe_t){
        .style = metal(STEEL),
        .pos = { sx * knight_joints.wrist.x, 0, 0 },
        .rows = cuff,
        .num_rows = COUNTOF(cuff),
        .bone = fore,
    });
    shape_hoop(m, &(hoop_t){
        .style = trim(GOLD),
        .pos = { sx * knight_joints.wrist.x, 0.625f, 0 },
        .radius = 0.093f,
        .width = 0.010f,
        .height = 0.014f,
        .bone = fore,
    });
    shape_blob(m, &(blob_t){
        .style = metal(STEEL_D),
        .pos = { 0, 0, 0.005f },
        .size = { 0.066f, 0.066f, 0.074f },
        .power_xz = 3,
        .power_y = 3,
        .res = 14,
        .bone = hand,
    });
    shape_blob(m, &(blob_t){
        .style = metal(STEEL_D),
        .pos = { -sx * 0.05f, 0.028f, 0.045f },
        .size = { 0.028f, 0.026f, 0.042f },
        .bone = hand,
    });

    // greave, knee cop, boot and sole
    static const lathe_row_t greave[] = {
        { 0.09f, 0.0f, 0.0f, 0 }, { 0.092f, 0.086f, 0.088f, 0 }, { 0.16f, 0.084f, 0.088f, 0 },
        { 0.24f, 0.098f, 0.102f, 0.004f }, { 0.262f, 0.098f, 0.102f, 0.004f },
        { 0.258f, 0.05f, 0.05f, 0 },
    };
    shape_lathe(m, &(lathe_t){
        .style = metal(STEEL),
        .pos = { sx * knight_joints.ankle.x, 0, 0 },
        .rows = greave,
        .num_rows = COUNTOF(greave),
        .bone = shin,
    });
    shape_blob(m, &(blob_t){
        .style = trim(GOLD),
        .pos = { sx * knight_joints.knee.x, knight_joints.knee.y - 0.005f, 0.075f },
        .size = { 0.054f, 0.054f, 0.040f },
        .res = 12,
        .bone = shin,
    });
    enum { B = 14 };
    ring_t boot[B];
    static const knot_t boot_h[] = {
        { 0, 0.0f }, { 0.04f, 0.045f }, { 0.12f, 0.068f }, { 0.4f, 0.075f }, { 0.65f, 0.060f },
        { 0.88f, 0.046f }, { 0.97f, 0.025f }, { 1, 0.0f },
    };
    static const knot_t boot_w[] = {
        { 0, 0.0f }, { 0.04f, 0.050f }, { 0.12f, 0.076f }, { 0.4f, 0.086f }, { 0.7f, 0.098f },
        { 0.88f, 0.080f }, { 0.97f, 0.044f }, { 1, 0.0f },
    };
    for (int i = 0; i < B; i++) {
        const float t = 0.5f - 0.5f * cosf(VECMATH_PI * (float)i / (B - 1));
        const float h = curve(boot_h, COUNTOF(boot_h), t);
        boot[i] = (ring_t){
            .c = vec3(sx * knight_joints.ankle.x, 0.022f + h, vm_lerp(-0.105f, 0.205f, t)),
            .u = vec3(curve(boot_w, COUNTOF(boot_w), t), 0, 0),
            .v = vec3(0, h, 0),
            .power = 2.6f,
            .b0 = foot,
        };
    }
    mesh_tube(m, metal(STEEL_D), boot, B, 20, 0, false);
    shape_blob(m, &(blob_t){
        .style = cloth(LEATHER),
        .pos = { sx * knight_joints.ankle.x, 0.017f, 0.05f },
        .size = { 0.095f, 0.017f, 0.158f },
        .power_xz = 2.8f,
        .power_y = 5,
        .res = 14,
        .bone = foot,
    });
}

//=== weapons =================================================================
static void build_sword(mesh_t* m) {
    // blade along +Y, edges along Z
    const uint8_t bone = BONE_HAND_R;
    static const lathe_row_t grip[] = {
        { -0.12f, 0.024f, 0.028f }, { -0.02f, 0.028f, 0.032f }, { 0.09f, 0.024f, 0.028f },
    };
    shape_lathe(m, &(lathe_t){
        .style = cloth(LEATHER),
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
    shape_lathe(m, &(lathe_t){
        .style = { BLADE, MAT_METAL, 1.0f, 0.97f },
        .rows = blade,
        .num_rows = COUNTOF(blade),
        .straight = true,
        .segs = 4,
        .power = 1,     // diamond
        .bone = bone,
    });
    // cross guard with round ends
    const style_t gold = trim(GOLD);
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
            .style = cloth(RED),
            .pos = { side ? -0.034f : 0.034f, 0.098f, 0 },
            .size = { 0.012f, 0.020f, 0.020f },
            .res = 8,
            .bone = bone,
        });
    }
}

static float shield_z(float x, float y) {
    return 0.05f - 1.1f * x * x - 0.25f * y * y;
}

static void build_shield(mesh_t* m) {
    // heater shape facing +Z, defined by its half width over the height
    static const knot_t half_width[] = {
        { -0.36f, 0.0f }, { -0.33f, 0.055f }, { -0.25f, 0.135f }, { -0.12f, 0.208f },
        { 0.02f, 0.240f }, { 0.20f, 0.245f }, { 0.27f, 0.240f },
    };
    enum { SIDE = 20, TOP = 12, SEGS = 2 * SIDE + TOP, ROWS = 11 };
    vec3_t outline[SEGS];
    int n = 0;
    for (int i = 0; i < SIDE; i++) {    // bottom tip to top right
        const float t = (float)i / SIDE, y = vm_lerp(-0.36f, 0.27f, t * (0.4f + 0.6f * t));
        outline[n++] = vec3(curve(half_width, COUNTOF(half_width), y), y, 0);
    }
    for (int i = 0; i < TOP; i++) {     // top edge with a slight arch
        const float x = vm_lerp(0.24f, -0.24f, (float)i / TOP);
        outline[n++] = vec3(x, 0.27f + 0.03f * cosf(x / 0.24f * VECMATH_PI * 0.5f), 0);
    }
    for (int i = SIDE; i > 0; i--) {
        const float t = (float)i / SIDE, y = vm_lerp(-0.36f, 0.27f, t * (0.4f + 0.6f * t));
        outline[n++] = vec3(-curve(half_width, COUNTOF(half_width), y), y, 0);
    }
    // scale, z offset and color of the concentric loops, front to back
    static const struct { float s, z; uint32_t c; } loops[ROWS] = {
        { 0.0f, 0, BLUE }, { 0.3f, 0, BLUE }, { 0.6f, 0, BLUE }, { 0.86f, 0, STEEL },
        { 0.87f, 0.018f, STEEL }, { 0.93f, 0.024f, STEEL }, { 0.985f, 0.018f, STEEL },
        { 1.0f, 0, STEEL }, { 0.985f, -0.022f, LEATHER }, { 0.6f, -0.022f, LEATHER },
        { 0.0f, -0.022f, LEATHER },
    };
    pvert_t v[ROWS * SEGS];
    uint32_t colors[ROWS];
    for (int r = 0; r < ROWS; r++) {
        colors[r] = loops[r].c;
        for (int s = 0; s < SEGS; s++) {
            const float x = outline[s].x * loops[r].s, y = outline[s].y * loops[r].s;
            v[r * SEGS + s] = (pvert_t){ .p = vec3(x, y, shield_z(x, y) + loops[r].z), .b0 = BONE_SHIELD };
        }
    }
    style_t st = metal(STEEL);
    st.crease = 0.6f;
    mesh_grid(m, st, v, ROWS, SEGS, colors, false);

    // heraldic cross, bent along the shield surface
    enum { N = 14 };
    ring_t bar[N];
    for (int axis = 0; axis < 2; axis++) {
        for (int i = 0; i < N; i++) {
            const float t = step01(i, N);
            const float x = axis ? vm_lerp(-0.195f, 0.195f, t) : 0.0f, y = axis ? 0.06f : vm_lerp(-0.285f, 0.235f, t);
            const float w = 0.034f + 0.022f * powf(fabsf(2.0f * t - 1.0f), 3.0f);   // flared ends
            bar[i] = (ring_t){
                .c = vec3(x, y, shield_z(x, y)),
                .u = axis ? vec3(0, w, 0) : vec3(w, 0, 0),
                .v = vec3(0, 0, 0.012f),
                .power = 5,
                .b0 = BONE_SHIELD,
            };
        }
        mesh_tube(m, trim(GOLD), bar, N, 16, 0, false);
    }
    shape_blob(m, &(blob_t){
        .style = trim(GOLD),
        .pos = { 0, 0.06f, shield_z(0, 0.06f) + 0.005f },
        .size = { 0.066f, 0.066f, 0.036f },
        .res = 14,
        .bone = BONE_SHIELD,
    });
}

void knight_mesh_build(mesh_t* m) {
    const int first = m->num_verts;
    build_torso(m);
    build_limbs(m, 0);
    build_limbs(m, 1);
    build_sword(m);
    build_shield(m);
    for (int i = 0; i < NUM_PUFFS; i++) {
        shape_blob(m, &(blob_t){
            .style = { 0xE8DCC8, MAT_CLOTH, 0.5f, -1.0f },
            .size = vec3f(1),
            .bone = (uint8_t)(BONE_PUFF + i),
        });
    }
    // the blue parts have a different color in the crowd
    const uint32_t blue = mesh_pack_color(BLUE), blue_dark = mesh_pack_color(BLUE_D);
    for (int i = first; i < m->num_verts; i++) {
        vertex_t* v = &m->verts[i];
        v->normal[3] = mesh_pack_snorm(v->color == blue ? 1.0f : (v->color == blue_dark ? 0.4f : 0.0f));
    }
}
