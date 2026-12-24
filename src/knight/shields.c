// LLM maintained
// Shields are modelled around the origin of their bone, facing +Z.
#include "knight/knight_mesh.h"
#include "knight/knight_parts.h"

static float heater_z(float x, float y) {
    return 0.05f - 1.1f * x * x - 0.25f * y * y;
}

static void build_heater_shield(mesh_t* m, const knight_params_t* p) {
    // defined by its half width over the height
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
    const struct { float s, z; uint32_t c; } loops[ROWS] = {
        { 0.0f, 0, TABARD }, { 0.3f, 0, TABARD }, { 0.6f, 0, TABARD }, { 0.86f, 0, p->steel },
        { 0.87f, 0.018f, p->steel }, { 0.93f, 0.024f, p->steel }, { 0.985f, 0.018f, p->steel },
        { 1.0f, 0, p->steel }, { 0.985f, -0.022f, p->leather }, { 0.6f, -0.022f, p->leather },
        { 0.0f, -0.022f, p->leather },
    };
    pvert_t v[ROWS * SEGS];
    uint32_t colors[ROWS];
    for (int r = 0; r < ROWS; r++) {
        colors[r] = loops[r].c;
        for (int s = 0; s < SEGS; s++) {
            const float x = outline[s].x * loops[r].s, y = outline[s].y * loops[r].s;
            v[r * SEGS + s] = (pvert_t){ .p = vec3(x, y, heater_z(x, y) + loops[r].z), .b0 = BONE_SHIELD };
        }
    }
    style_t st = style_metal(p->steel);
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
                .c = vec3(x, y, heater_z(x, y)),
                .u = axis ? vec3(0, w, 0) : vec3(w, 0, 0),
                .v = vec3(0, 0, 0.012f),
                .power = 5,
                .b0 = BONE_SHIELD,
            };
        }
        mesh_tube(m, style_trim(p->gold), bar, N, 16, 0, false);
    }
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { 0, 0.06f, heater_z(0, 0.06f) + 0.005f },
        .size = { 0.066f, 0.066f, 0.036f },
        .res = 14,
        .bone = BONE_SHIELD,
    });
}

static float round_z(float r) {
    return 0.055f - 1.0f * r * r;
}

// a quarter of the field in a second color, slightly above the surface
static void build_quarter(mesh_t* m, uint32_t color, float start) {
    enum { N = 12, K = 5 };
    pvert_t v[N][2 * K];
    for (int i = 0; i < N; i++) {
        const float a = start + 0.5f * VECMATH_PI * step01(i, N);
        for (int j = 0; j < 2 * K; j++) {
            // outwards on the front side, and back on the back side
            const bool front = j < K;
            const float r = vm_lerp(0.05f, 0.245f, step01(front ? j : 2 * K - 1 - j, K));
            v[i][j] = (pvert_t){
                .p = vec3(cosf(a) * r, sinf(a) * r, round_z(r) + (front ? 0.006f : -0.010f)),
                .b0 = BONE_SHIELD,
            };
        }
    }
    mesh_grid(m, (style_t){ color, MAT_CLOTH, 0.0f, 0.85f }, &v[0][0], N, 2 * K, 0, false);
}

static void build_round_shield(mesh_t* m, const knight_params_t* p) {
    enum { SEGS = 40 };
    // radius, z offset and color of the concentric loops, front to back
    const struct { float r, z; uint32_t c; } loops[] = {
        { 0.0f, 0, TABARD }, { 0.08f, 0, TABARD }, { 0.16f, 0, TABARD }, { 0.245f, 0, p->steel },
        { 0.248f, 0.020f, p->steel }, { 0.268f, 0.028f, p->steel }, { 0.288f, 0.020f, p->steel },
        { 0.293f, 0, p->steel }, { 0.285f, -0.022f, p->leather }, { 0.15f, -0.022f, p->leather },
        { 0.0f, -0.022f, p->leather },
    };
    ring_t rings[COUNTOF(loops)];
    uint32_t colors[COUNTOF(loops)];
    for (int i = 0; i < COUNTOF(loops); i++) {
        const float r = loops[i].r;
        rings[i] = (ring_t){
            .c = vec3(0, 0, round_z(r) + loops[i].z),
            .u = vec3(r, 0, 0),
            .v = vec3(0, r, 0),
            .b0 = BONE_SHIELD,
        };
        colors[i] = loops[i].c;
    }
    style_t st = style_metal(p->steel);
    st.crease = 0.6f;
    mesh_tube(m, st, rings, COUNTOF(loops), SEGS, colors, false);
    build_quarter(m, CREAM, 0.0f);
    build_quarter(m, CREAM, VECMATH_PI);

    // boss in the center, and rivets on the rim
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { 0, 0, round_z(0) },
        .size = { 0.096f, 0.096f, 0.020f },
        .bone = BONE_SHIELD,
    });
    shape_blob(m, &(blob_t){
        .style = style_metal(p->steel),
        .pos = { 0, 0, round_z(0) + 0.008f },
        .size = { 0.070f, 0.070f, 0.058f },
        .res = 14,
        .bone = BONE_SHIELD,
    });
    for (int i = 0; i < 8; i++) {
        const float a = step_angle(i, 8), r = 0.268f;
        shape_blob(m, &(blob_t){
            .style = style_trim(p->gold),
            .pos = { cosf(a) * r, sinf(a) * r, round_z(r) + 0.030f },
            .size = vec3f(0.016f),
            .res = 6,
            .bone = BONE_SHIELD,
        });
    }
}

void knight_shield_build(mesh_t* m, shield_t shield) {
    const knight_params_t* p = knight_params();
    const int first = m->num_verts;
    switch (shield) {
        case SHIELD_HEATER: build_heater_shield(m, p); break;
        case SHIELD_ROUND: build_round_shield(m, p); break;
        default: break;
    }
    knight_apply_shape(m, first, &knight_shape()->shield, 0);
    knight_resolve_colors(m, first);
}
