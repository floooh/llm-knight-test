// DISCLAIMER: this file is LLM generated
// builds the skinned knight and helmet meshes in the rest pose (facing +Z)
#include "knight/knight_mesh.h"
#include "knight/knight.h"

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

// a body-of-revolution row: height, half extents, z offset
typedef struct { float y, rx, rz, z; } lathe_t;

static void lathe(mesh_t* m, style_t st, float x, const lathe_t* pts, int num, float power, uint8_t bone) {
    ring_t rings[32];
    knot_t kx[16], kz[16], ko[16];
    for (int i = 0; i < num; i++) {
        kx[i] = (knot_t){ (float)i, pts[i].rx };
        kz[i] = (knot_t){ (float)i, pts[i].rz };
        ko[i] = (knot_t){ (float)i, pts[i].z };
    }
    knot_t ky[16];
    for (int i = 0; i < num; i++) {
        ky[i] = (knot_t){ (float)i, pts[i].y };
    }
    const int n = COUNTOF(rings);
    for (int i = 0; i < n; i++) {
        const float t = (float)i * (float)(num - 1) / (float)(n - 1);
        rings[i] = (ring_t){
            .c = vec3(x, curve(ky, num, t), curve(ko, num, t)),
            .u = vec3(curve(kx, num, t), 0, 0),
            .v = vec3(0, 0, curve(kz, num, t)),
            .power = power,
            .b0 = bone,
            .b1 = bone,
        };
    }
    mesh_tube(m, st, rings, n, 32, 0, false);
}

//=== helmet ==================================================================
// radius over height
typedef struct { const knot_t* knots; int num; } helm_t;

static const knot_t round_profile[] = {
    { 1.00f, 0.315f }, { 1.05f, 0.350f }, { 1.14f, 0.388f }, { 1.26f, 0.405f }, { 1.38f, 0.395f },
    { 1.48f, 0.352f }, { 1.57f, 0.275f }, { 1.64f, 0.170f }, { 1.68f, 0.0f },
};
static const helm_t round_helm = { round_profile, COUNTOF(round_profile) };
#define ROUND_TOP (1.68f)

static const knot_t bucket_profile[] = {
    { 1.00f, 0.305f }, { 1.05f, 0.326f }, { 1.15f, 0.347f }, { 1.255f, 0.352f }, { 1.39f, 0.345f },
    { 1.57f, 0.316f },
};
static const helm_t bucket_helm = { bucket_profile, COUNTOF(bucket_profile) };

// height and distance of the eyes from the center, must match joint_eye
#define EYE_Y (1.255f)
#define EYE_X (0.125f)

// point on the helmet surface, angle 0 is the front
static vec3_t helm_point(const helm_t* h, float angle, float y, float offset) {
    const float r = curve(h->knots, h->num, y) + offset;
    return vec3(sinf(angle) * r, y, cosf(angle) * r);
}

// flat patch which hugs the helmet surface, outline is a superellipse in (angle, height) space
static void helm_patch(
    mesh_t* m, const helm_t* h, style_t st, float angle, float y, float ha, float hy, float power,
    float offset, float dome, uint8_t bone
) {
    enum { ROWS = 7, SEGS = 40 };
    pvert_t v[ROWS * SEGS];
    for (int r = 0; r < ROWS; r++) {
        const float t = (float)r / (float)(ROWS - 1);
        for (int s = 0; s < SEGS; s++) {
            const vec3_t e = superellipse(
                vec3(angle, y, 0), vec3(ha * t, 0, 0), vec3(0, hy * t, 0), power,
                2.0f * VECMATH_PI * (float)s / SEGS
            );
            v[r * SEGS + s] = (pvert_t){ helm_point(h, e.x, e.y, offset + dome * (1.0f - t * t)), bone, bone, 0 };
        }
    }
    mesh_grid(m, st, v, ROWS, SEGS, 0, false);
}

static void helm_frame(mesh_t* m, const helm_t* h, style_t st, float y, float ha, float hy, float power, float radius) {
    enum { N = 56 };
    ring_t rings[N];
    vec3_t p[N];
    for (int i = 0; i < N; i++) {
        const vec3_t e = superellipse(
            vec3(0, y, 0), vec3(ha, 0, 0), vec3(0, hy, 0), power, 2.0f * VECMATH_PI * (float)i / N
        );
        p[i] = helm_point(h, e.x, e.y, 0.006f);
    }
    for (int i = 0; i < N; i++) {
        const vec3_t tangent = vm_normalize(vm_sub(p[(i + 1) % N], p[(i + N - 1) % N]));
        const vec3_t out = vm_normalize(vec3(p[i].x, 0, p[i].z));
        const vec3_t side = vm_normalize(vm_cross(tangent, out));
        rings[i] = (ring_t){
            .c = p[i],
            .u = vm_mul(side, radius),
            .v = vm_mul(vm_cross(side, tangent), radius),
            .power = 2.0f,
            .b0 = BONE_HEAD,
            .b1 = BONE_HEAD,
        };
    }
    mesh_tube(m, st, rings, N, 10, 0, true);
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
        .power = 2,
        .b0 = (uint8_t)(BONE_PLUME + b),
        .b1 = (uint8_t)(BONE_PLUME + b + 1),
        .w = bs - (float)b,
    };
}

// helmet with a visor and a plume
void knight_round_helmet_build(mesh_t* m) {
    const helm_t* h = &round_helm;
    ring_t rings[28];
    for (int i = 0; i < COUNTOF(rings); i++) {
        const float t = (float)i / (float)(COUNTOF(rings) - 1);
        const float y = vm_lerp(1.0f, ROUND_TOP, sinf(t * VECMATH_PI * 0.5f));  // more rows near the top
        const float r = curve(h->knots, h->num, y);
        rings[i] = (ring_t){
            .c = vec3(0, y, 0),
            .u = vec3(r, 0, 0),
            .v = vec3(0, 0, r),
            .power = 2,
            .b0 = BONE_HEAD,
            .b1 = BONE_HEAD,
        };
    }
    mesh_tube(m, metal(STEEL), rings, COUNTOF(rings), 48, 0, false);
    mesh_hoop(m, trim(GOLD), vec3(0, 1.025f, 0), 0.338f, 0.338f, 0.022f, 0.030f, 3, BONE_HEAD);

    // visor opening, eyes and breathing holes
    const float vy = EYE_Y;
    helm_patch(m, h, unlit(DARK), 0, vy, 0.80f, 0.118f, 3.2f, 0.007f, 0, BONE_HEAD);
    helm_frame(m, h, trim(GOLD), vy, 0.82f, 0.128f, 3.2f, 0.020f);
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        helm_patch(m, h, unlit(EYE), sx * 0.315f, vy, 0.125f, 0.082f, 2.3f, 0.016f, 0.006f, (uint8_t)(BONE_EYE + side));
        for (int i = 0; i < 3; i++) {
            helm_patch(
                m, h, unlit(DARK), sx * (0.17f + 0.13f * (float)i), 1.083f + 0.004f * (float)i,
                0.034f, 0.015f, 2, 0.004f, 0, BONE_HEAD
            );
        }
    }

    // golden crest from the visor over the top to the back
    enum { N = 28 };
    ring_t crest[N];
    for (int i = 0; i < N; i++) {
        const float t = (float)i / (N - 1);
        const float a = vm_lerp(0.28f, VECMATH_PI - 0.35f, t);   // angle in the YZ plane
        // project a ray from the helmet center onto the profile
        float r = 0.2f;
        for (int j = 0; j < 12; j++) {
            const float y = vm_clamp(1.26f + r * sinf(a), 1.0f, ROUND_TOP - 0.0005f);
            const float pr = curve(h->knots, h->num, y);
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
            .b1 = BONE_HEAD,
        };
    }
    mesh_tube(m, trim(GOLD), crest, N, 12, 0, false);

    // plume, skinned along its bone chain
    mesh_blob(m, trim(GOLD), mat44_translation(0, 1.69f, -0.03f), vec3(0.05f, 0.035f, 0.05f), 2, 2.5f, 10, BONE_HEAD);
    enum { P = 30 };
    ring_t plume[P];
    uint32_t colors[P];
    static const knot_t width[] = { { 0, 0.025f }, { 0.15f, 0.055f }, { 0.5f, 0.085f }, { 0.8f, 0.07f }, { 1, 0.0f } };
    for (int i = 0; i < P; i++) {
        const float t = (float)i / (P - 1);
        const float w = curve(width, COUNTOF(width), t);
        plume[i] = plume_ring(t, w * 0.75f, w * 1.15f);
        colors[i] = t < 0.72f ? RED : 0xF2643C;
    }
    mesh_tube(m, cloth(RED), plume, P, 18, colors, false);

    // the shadows of small details would look like mesh errors
    m->num_shadow_indices = m->num_indices;
    mesh_blob(
        m, trim(GOLD), trans44(helm_point(h, 1.35f, vy, -0.005f)), vec3(0.045f, 0.045f, 0.045f), 2,
        2, 10, BONE_HEAD
    );
    mesh_blob(
        m, trim(GOLD), trans44(helm_point(h, -1.35f, vy, -0.005f)), vec3(0.045f, 0.045f, 0.045f), 2,
        2, 10, BONE_HEAD
    );
}

// a slightly raised metal strip which follows the helmet surface, wider at the ends
static void helm_strip(
    mesh_t* m, const helm_t* h, style_t st, bool vertical, float from, float to, float half_w,
    float flare
) {
    enum { N = 24 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const float t = (float)i / (N - 1), s = vm_lerp(from, to, t);
        const float angle = vertical ? 0.0f : s, y = vertical ? s : EYE_Y;
        const float w = half_w + flare * powf(fabsf(2.0f * t - 1.0f), 5.0f);
        const vec3_t out = vec3(sinf(angle), 0, cosf(angle));
        rings[i] = (ring_t){
            .c = helm_point(h, angle, y, 0),
            .u = vertical ? vec3(w, 0, 0) : vec3(0, w, 0),
            .v = vm_mul(out, vertical ? 0.016f : 0.021f),
            .power = 6,
            .b0 = BONE_HEAD,
            .b1 = BONE_HEAD,
        };
    }
    mesh_tube(m, st, rings, N, 20, 0, false);
}

static void helm_rivet(mesh_t* m, const helm_t* h, uint32_t color, float angle, float y, float offset) {
    mesh_blob(
        m, trim(color), trans44(helm_point(h, angle, y, offset)), vec3(0.015f, 0.015f, 0.015f), 2,
        2, 6, BONE_HEAD
    );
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
            const float t = (float)i / (float)(num - 1), len = pass ? t * 0.88f : t;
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
void knight_bucket_helmet_build(mesh_t* m) {
    const helm_t* h = &bucket_helm;
    enum { SIDE = 16 };
    // the top plate has a beveled edge
    static const struct { float r, y; } top[] = {
        { 0.314f, 1.584f }, { 0.306f, 1.598f }, { 0.289f, 1.607f }, { 0.268f, 1.610f },
        { 0.140f, 1.618f }, { 0.0f, 1.620f },
    };
    ring_t rings[SIDE + COUNTOF(top)];
    for (int i = 0; i < COUNTOF(rings); i++) {
        const float y = i < SIDE ? vm_lerp(1.0f, 1.57f, (float)i / (SIDE - 1)) : top[i - SIDE].y;
        const float r = i < SIDE ? curve(h->knots, h->num, y) : top[i - SIDE].r;
        rings[i] = (ring_t){
            .c = vec3(0, y, 0),
            .u = vec3(r, 0, 0),
            .v = vec3(0, 0, r),
            .power = 2,
            .b0 = BONE_HEAD,
            .b1 = BONE_HEAD,
        };
    }
    mesh_tube(m, metal(STEEL), rings, COUNTOF(rings), 48, 0, false);

    // three feathers in a golden socket
    build_feather(m, RED, 0xF2643C, 0.0f, 1.0f);
    build_feather(m, 0xF4EEE0, 0xD5DCEB, 0.30f, 0.85f);
    build_feather(m, 0xF4EEE0, 0xD5DCEB, -0.30f, 0.85f);
    mesh_blob(
        m, trim(GOLD), mat44_translation(0, 1.632f, -0.03f), vec3(0.055f, 0.035f, 0.055f), 2, 2.5f,
        10, BONE_HEAD
    );

    // all the flat details don't cast shadows, these would look like mesh errors
    m->num_shadow_indices = m->num_indices;

    // riveted seams, and a golden rim at the bottom
    mesh_hoop(m, trim(STEEL_D), vec3(0, 1.547f, 0), 0.321f, 0.321f, 0.011f, 0.031f, 5, BONE_HEAD);
    mesh_hoop(m, trim(STEEL_D), vec3(0, EYE_Y, 0), 0.352f, 0.352f, 0.009f, 0.026f, 5, BONE_HEAD);
    mesh_hoop(m, trim(GOLD), vec3(0, 1.022f, 0), 0.318f, 0.318f, 0.020f, 0.027f, 3, BONE_HEAD);

    // the cross, the horizontal bar is thicker to cover the vertical bar
    helm_strip(m, h, trim(GOLD), true, 1.03f, 1.584f, 0.031f, 0.020f);
    helm_strip(m, h, trim(GOLD), false, -1.12f, 1.12f, 0.090f, 0.024f);

    for (int i = 0; i < 12; i++) {
        helm_rivet(m, h, STEEL, 2.0f * VECMATH_PI * ((float)i + 0.5f) / 12.0f, 1.547f, 0.013f);
    }
    for (int i = 0; i < 7; i++) {
        helm_rivet(m, h, STEEL, vm_lerp(1.45f, 2.0f * VECMATH_PI - 1.45f, (float)i / 6.0f), EYE_Y, 0.008f);
    }
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        const float angle = asinf(EYE_X / 0.352f);
        helm_patch(m, h, unlit(DARK), sx * (angle + 0.050f), EYE_Y, 0.30f, 0.068f, 3.5f, 0.028f, 0, BONE_HEAD);
        helm_patch(
            m, h, unlit(EYE), sx * angle, EYE_Y, 0.115f, 0.050f, 2.3f, 0.033f, 0.005f,
            (uint8_t)(BONE_EYE + side)
        );
        helm_rivet(m, h, STEEL, sx * 1.03f, EYE_Y + 0.066f, 0.019f);
        helm_rivet(m, h, STEEL, sx * 1.03f, EYE_Y - 0.066f, 0.019f);
        // breathing holes
        for (int i = 0; i < 7; i++) {
            const bool upper = i < 4;
            const float a = upper ? 0.20f + 0.13f * (float)i : 0.265f + 0.13f * (float)(i - 4);
            helm_patch(m, h, unlit(DARK), sx * a, upper ? 1.122f : 1.075f, 0.032f, 0.013f, 2, 0.004f, 0, BONE_HEAD);
        }
    }
}

//=== torso ===================================================================
static const lathe_t torso[] = {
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
        const float x = vm_lerp(x0, x1, (float)i / (N - 1));
        for (int j = 0; j < 4; j++) {
            const float y = (j == 0 || j == 3) ? y0 : y1;
            v[i][j] = (pvert_t){ vec3(x, y, torso_z(x, y) + (j < 2 ? height : -0.02f)), BONE_CHEST, BONE_CHEST, 0 };
        }
    }
    mesh_grid(m, (style_t){ color, MAT_CLOTH, 0.0f, HARD }, &v[0][0], N, 4, 0, false);
}

// the sokol logo: a pixelated 'S' with a drop shadow
static void build_logo(mesh_t* m) {
    static const struct { int row, col, num; uint32_t color; } runs[] = {
        { 0, 1, 4, 0xFF7043 },
        { 1, 0, 2, 0xFFA726 }, { 1, 4, 2, 0xFFA726 },
        { 2, 0, 2, 0xFFEE58 },
        { 3, 1, 4, 0xD4E157 },
        { 4, 4, 2, 0x9CCC65 },
        { 5, 0, 2, 0x66BB6A }, { 5, 4, 2, 0x66BB6A },
        { 6, 1, 4, 0x42A5F5 },
    };
    const float size = 0.029f, left = -3.0f * size, top = 0.735f + 3.5f * size, shadow = size / 3.0f;
    for (int i = 0; i < COUNTOF(runs); i++) {
        const float x0 = left + (float)runs[i].col * size, x1 = x0 + (float)runs[i].num * size;
        const float y1 = top - (float)runs[i].row * size, y0 = y1 - size;
        chest_block(m, runs[i].color, x0, x1, y0, y1, 0.012f);
        chest_block(m, DARK, x0 + shadow, x1 + shadow, y0 - shadow, y1 - shadow, 0.005f);
    }
}

static void build_torso(mesh_t* m) {
    lathe(m, cloth(BLUE), 0, torso, COUNTOF(torso), TORSO_POWER, BONE_CHEST);
    mesh_hoop(m, metal(STEEL), vec3(0, 0.935f, 0), 0.175f, 0.15f, 0.045f, 0.035f, 2.2f, BONE_CHEST);

    build_logo(m);

    // belt and buckle
    const style_t gold = trim(GOLD);
    mesh_hoop(m, cloth(LEATHER), vec3(0, 0.555f, 0), 0.207f, 0.175f, 0.020f, 0.036f, 5, BONE_HIPS);
    mesh_blob(m, gold, mat44_translation(0, 0.555f, 0.192f), vec3(0.052f, 0.046f, 0.018f), 5, 5, 8, BONE_HIPS);
    mesh_blob(
        m, cloth(LEATHER),
        vm_mul(euler44(vec3(0, 0.95f, 0)), mat44_translation(0.185f, 0.50f, 0.115f)),
        vec3(0.052f, 0.052f, 0.034f), 4, 3.5f, 10, BONE_HIPS
    );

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
            const float a = 2.0f * VECMATH_PI * (float)s / SEGS;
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
    return (ring_t){ .c = p, .u = vec3(r, 0, 0), .v = vec3(0, 0, r), .power = 2, .b0 = b0, .b1 = b1, .w = w };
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
        const float t = (float)i / (N - 1);
        const float y = vm_lerp(joint_arm.y + 0.02f, joint_wrist.y, t);
        rings[i] = limb_ring(
            vec3(sx * joint_arm.x, y, 0), vm_lerp(0.075f, 0.058f, t), arm, fore,
            vm_smoothstep(joint_elbow.y + 0.06f, joint_elbow.y - 0.06f, y)
        );
    }
    mesh_tube(m, cloth(MAIL), rings, N, 18, 0, false);
    for (int i = 0; i < N; i++) {
        const float t = (float)i / (N - 1);
        const float y = vm_lerp(joint_leg.y + 0.02f, joint_ankle.y, t);
        rings[i] = limb_ring(
            vec3(sx * joint_leg.x, y, 0), vm_lerp(0.095f, 0.07f, t), leg, shin,
            vm_smoothstep(joint_knee.y + 0.06f, joint_knee.y - 0.06f, y)
        );
    }
    mesh_tube(m, cloth(MAIL), rings, N, 18, 0, false);

    // pauldrons, and a round shoulder below
    const uint8_t pauldron = (uint8_t)(BONE_PAULDRON + side);
    mesh_blob(
        m, cloth(MAIL), mat44_translation(sx * joint_arm.x, joint_arm.y, 0),
        vec3(0.080f, 0.080f, 0.080f), 2, 2, 12, arm
    );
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
                .b1 = pauldron,
            };
            colors[i] = i < 2 ? GOLD : STEEL;
        }
        mesh_tube(m, metal(STEEL), dome, 12, 28, colors, false);
    }

    // gauntlet: flared cuff on the forearm, fist and thumb on the hand
    const lathe_t cuff[] = {
        { 0.485f, 0.0f, 0.0f, 0 }, { 0.487f, 0.066f, 0.066f, 0 }, { 0.55f, 0.074f, 0.074f, 0 },
        { 0.62f, 0.092f, 0.092f, 0 }, { 0.635f, 0.092f, 0.092f, 0 }, { 0.63f, 0.05f, 0.05f, 0 },
    };
    lathe(m, metal(STEEL), sx * joint_wrist.x, cuff, COUNTOF(cuff), 2, fore);
    mesh_hoop(m, trim(GOLD), vec3(sx * joint_wrist.x, 0.625f, 0), 0.093f, 0.093f, 0.010f, 0.014f, 2, fore);
    mesh_blob(m, metal(STEEL_D), mat44_translation(0, 0, 0.005f), vec3(0.066f, 0.066f, 0.074f), 3, 3, 14, hand);
    mesh_blob(
        m, metal(STEEL_D), mat44_translation(-sx * 0.05f, 0.028f, 0.045f),
        vec3(0.028f, 0.026f, 0.042f), 2, 2, 10, hand
    );

    // greave, knee cop, boot and sole
    const lathe_t greave[] = {
        { 0.09f, 0.0f, 0.0f, 0 }, { 0.092f, 0.086f, 0.088f, 0 }, { 0.16f, 0.084f, 0.088f, 0 },
        { 0.24f, 0.098f, 0.102f, 0.004f }, { 0.262f, 0.098f, 0.102f, 0.004f },
        { 0.258f, 0.05f, 0.05f, 0 },
    };
    lathe(m, metal(STEEL), sx * joint_ankle.x, greave, COUNTOF(greave), 2, shin);
    mesh_blob(
        m, trim(GOLD), mat44_translation(sx * joint_knee.x, joint_knee.y - 0.005f, 0.075f),
        vec3(0.054f, 0.054f, 0.040f), 2, 2, 12, shin
    );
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
            .c = vec3(sx * joint_ankle.x, 0.022f + h, vm_lerp(-0.105f, 0.205f, t)),
            .u = vec3(curve(boot_w, COUNTOF(boot_w), t), 0, 0),
            .v = vec3(0, h, 0),
            .power = 2.6f,
            .b0 = foot,
            .b1 = foot,
        };
    }
    mesh_tube(m, metal(STEEL_D), boot, B, 20, 0, false);
    mesh_blob(
        m, cloth(LEATHER), mat44_translation(sx * joint_ankle.x, 0.017f, 0.05f),
        vec3(0.095f, 0.017f, 0.158f), 2.8f, 5, 14, foot
    );
}

//=== weapons =================================================================
static void build_sword(mesh_t* m) {
    // blade along +Y, edges along Z
    const uint8_t b = BONE_HAND_R;
    #define SWORD_RING(y, x, z, p) { { 0, y, 0 }, { x, 0, 0 }, { 0, 0, z }, p, b, b, 0 }
    const ring_t grip[] = {
        SWORD_RING(-0.12f, 0.024f, 0.028f, 2), SWORD_RING(-0.02f, 0.028f, 0.032f, 2),
        SWORD_RING(0.09f, 0.024f, 0.028f, 2),
    };
    mesh_tube(m, cloth(LEATHER), grip, COUNTOF(grip), 12, 0, false);
    // superellipse power 1 is a diamond
    const ring_t blade[] = {
        SWORD_RING(0.09f, 0.022f, 0.058f, 1), SWORD_RING(0.12f, 0.022f, 0.058f, 1),
        SWORD_RING(0.50f, 0.020f, 0.066f, 1), SWORD_RING(0.72f, 0.018f, 0.070f, 1),
        SWORD_RING(0.90f, 0.0f, 0.0f, 1),
    };
    #undef SWORD_RING
    style_t st = metal(BLADE);
    st.crease = 0.97f;
    mesh_tube(m, st, blade, COUNTOF(blade), 4, 0, false);
    mesh_blob(m, trim(GOLD), mat44_translation(0, 0.098f, 0), vec3(0.034f, 0.026f, 0.145f), 3.5f, 3, 12, b);
    mesh_blob(m, trim(GOLD), mat44_translation(0, 0.098f, 0.140f), vec3(0.034f, 0.034f, 0.034f), 2, 2, 10, b);
    mesh_blob(m, trim(GOLD), mat44_translation(0, 0.098f, -0.140f), vec3(0.034f, 0.034f, 0.034f), 2, 2, 10, b);
    mesh_blob(m, trim(GOLD), mat44_translation(0, -0.135f, 0), vec3(0.042f, 0.042f, 0.042f), 2, 2, 12, b);
    mesh_blob(m, cloth(RED), mat44_translation(0.034f, 0.098f, 0), vec3(0.012f, 0.020f, 0.020f), 2, 2, 8, b);
    mesh_blob(m, cloth(RED), mat44_translation(-0.034f, 0.098f, 0), vec3(0.012f, 0.020f, 0.020f), 2, 2, 8, b);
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
            v[r * SEGS + s] = (pvert_t){ vec3(x, y, shield_z(x, y) + loops[r].z), BONE_SHIELD, BONE_SHIELD, 0 };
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
            const float t = (float)i / (N - 1);
            const float x = axis ? vm_lerp(-0.195f, 0.195f, t) : 0.0f, y = axis ? 0.06f : vm_lerp(-0.285f, 0.235f, t);
            const float w = 0.034f + 0.022f * powf(fabsf(2.0f * t - 1.0f), 3.0f);   // flared ends
            bar[i] = (ring_t){
                .c = vec3(x, y, shield_z(x, y)),
                .u = axis ? vec3(0, w, 0) : vec3(w, 0, 0),
                .v = vec3(0, 0, 0.012f),
                .power = 5,
                .b0 = BONE_SHIELD,
                .b1 = BONE_SHIELD,
            };
        }
        mesh_tube(m, trim(GOLD), bar, N, 16, 0, false);
    }
    mesh_blob(
        m, trim(GOLD), mat44_translation(0, 0.06f, shield_z(0, 0.06f) + 0.005f),
        vec3(0.066f, 0.066f, 0.036f), 2, 2, 14, BONE_SHIELD
    );
}

void knight_mesh_build(mesh_t* m) {
    const int first = m->num_verts;
    build_torso(m);
    build_limbs(m, 0);
    build_limbs(m, 1);
    build_sword(m);
    build_shield(m);
    for (int i = 0; i < NUM_PUFFS; i++) {
        const style_t st = { 0xE8DCC8, MAT_CLOTH, 0.5f, -1.0f };
        mesh_blob(m, st, mat44_identity(), vec3(1, 1, 1), 2, 2, 10, (uint8_t)(BONE_PUFF + i));
    }
    // the blue parts have a different color in the crowd
    const uint32_t blue = mesh_pack_color(BLUE), blue_dark = mesh_pack_color(BLUE_D);
    for (int i = first; i < m->num_verts; i++) {
        vertex_t* v = &m->verts[i];
        v->normal[3] = mesh_pack_snorm(v->color == blue ? 1.0f : (v->color == blue_dark ? 0.4f : 0.0f));
    }
}
