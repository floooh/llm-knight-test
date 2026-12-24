// LLM maintained
// Weapons, and the things on the back. Weapons are modelled around the origin of the right hand, they
// point along +Y with the edge along +Z.
#include "zombie/zombie_mesh.h"

//=== weapons =================================================================
static void build_bone(mesh_t* m, const zombie_params_t* p) {
    const int first = m->num_verts;
    const style_t style = style_cloth(p->bone);
    static const lathe_row_t shaft[] = {
        { -0.17f, 0.0f, 0.0f, 0 }, { -0.16f, 0.040f, 0.034f, 0 }, { -0.10f, 0.032f, 0.030f, 0 },
        { 0.10f, 0.030f, 0.030f, 0 }, { 0.40f, 0.036f, 0.034f, 0 }, { 0.60f, 0.054f, 0.046f, 0 },
        { 0.70f, 0.070f, 0.055f, 0 }, { 0.74f, 0.0f, 0.0f, 0 },
    };
    shape_lathe(m, &(lathe_t){
        .style = style,
        .rows = shaft,
        .num_rows = COUNTOF(shaft),
        .segs = 16,
        .bone = BONE_HAND_R,
    });
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        shape_blob(m, &(blob_t){
            .style = style,
            .pos = { sx * 0.062f, 0.745f, 0 },
            .size = { 0.080f, 0.076f, 0.078f },
            .res = 14,
            .bone = BONE_HAND_R,
        });
        shape_blob(m, &(blob_t){
            .style = style,
            .pos = { sx * 0.034f, -0.175f, 0 },
            .size = { 0.044f, 0.042f, 0.044f },
            .bone = BONE_HAND_R,
        });
    }
    parts_apply_shape(m, first, &zombie_shape()->weapon, 0);
}

static void build_cleaver(mesh_t* m, const zombie_params_t* p) {
    shape_rod(m, &(rod_t){
        .style = style_cloth(p->wood),
        .from = { 0, -0.15f, 0 },
        .to = { 0, 0.14f, 0 },
        .radius = 0.030f,
        .radius_to = 0.026f,
        .bone = BONE_HAND_R,
    });
    const int first = m->num_verts;
    // seen from the side: the back is straight, and the edge is notched
    static const struct { float y, back, edge; } rows[] = {
        { 0.120f, -0.030f, 0.030f }, { 0.200f, -0.040f, 0.050f }, { 0.235f, -0.050f, 0.170f },
        { 0.360f, -0.055f, 0.190f }, { 0.385f, -0.055f, 0.150f }, { 0.415f, -0.056f, 0.196f },
        { 0.560f, -0.060f, 0.205f }, { 0.590f, -0.060f, 0.172f }, { 0.615f, -0.060f, 0.208f },
        { 0.700f, -0.060f, 0.200f }, { 0.740f, -0.045f, 0.160f },
    };
    enum { N = COUNTOF(rows) + 2 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const int r = i == 0 ? 0 : (i > COUNTOF(rows) ? COUNTOF(rows) - 1 : i - 1);
        const float open = i == 0 || i == N - 1 ? 0.0f : 1.0f;
        rings[i] = (ring_t){
            .c = { 0, rows[r].y, 0.5f * (rows[r].back + rows[r].edge) },
            .u = { 0.018f * open, 0, 0 },
            .v = { 0, 0, 0.5f * (rows[r].edge - rows[r].back) * open },
            .power = 1.4f,
            .b0 = BONE_HAND_R,
        };
    }
    mesh_tube(m, (style_t){ p->iron, MAT_METAL, 1.0f, 0.8f }, rings, N, 12, 0, false);
    // spots of rust on both sides
    static const struct { float y, z, w, h; } spots[] = {
        { 0.31f, 0.010f, 0.045f, 0.040f }, { 0.49f, 0.060f, 0.052f, 0.052f }, { 0.65f, 0.010f, 0.038f, 0.034f },
    };
    for (int i = 0; i < COUNTOF(spots); i++) {
        shape_blob(m, &(blob_t){
            .style = { p->rust, MAT_CLOTH, 0.0f, 0.3f },
            .pos = { 0, spots[i].y, spots[i].z },
            .size = { 0.0205f, spots[i].h, spots[i].w },
            .power_y = 2.6f,
            .bone = BONE_HAND_R,
        });
    }
    parts_apply_shape(m, first, &zombie_shape()->weapon, 0);
}

static void build_shovel(mesh_t* m, const zombie_params_t* p) {
    const int first = m->num_verts;
    const style_t wood = style_cloth(p->wood);
    shape_rod(m, &(rod_t){
        .style = wood,
        .from = { 0, -0.22f, 0 },
        .to = { 0, 0.60f, 0 },
        .radius = 0.022f,
        .bone = BONE_HAND_R,
    });
    shape_rod(m, &(rod_t){
        .style = wood,
        .from = { -0.070f, -0.22f, 0 },
        .to = { 0.070f, -0.22f, 0 },
        .radius = 0.024f,
        .bone = BONE_HAND_R,
    });
    // slightly bent blade
    static const struct { float y, w, z; } rows[] = {
        { 0.500f, 0.032f, 0.0f }, { 0.570f, 0.036f, 0.0f }, { 0.600f, 0.120f, -0.010f },
        { 0.700f, 0.134f, -0.026f }, { 0.800f, 0.124f, -0.020f }, { 0.880f, 0.080f, 0.0f },
        { 0.930f, 0.0f, 0.020f },
    };
    enum { N = COUNTOF(rows) + 1 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const int r = i == 0 ? 0 : (i > COUNTOF(rows) ? COUNTOF(rows) - 1 : i - 1);
        const float w = i == 0 ? 0.0f : rows[r].w;
        rings[i] = (ring_t){
            .c = { 0, rows[r].y, rows[r].z },
            .u = { w, 0, 0 },
            .v = { 0, 0, vm_min(w, r < 2 ? 0.034f : 0.018f) },
            .power = 2.4f,
            .b0 = BONE_HAND_R,
        };
    }
    mesh_tube(m, (style_t){ p->iron, MAT_METAL, 1.0f, 0.7f }, rings, N, 16, 0, false);
    shape_blob(m, &(blob_t){
        .style = { p->rust, MAT_CLOTH, 0.0f, 0.3f },
        .pos = { 0.030f, 0.755f, -0.022f },
        .size = { 0.056f, 0.060f, 0.0215f },
        .bone = BONE_HAND_R,
    });
    parts_apply_shape(m, first, &zombie_shape()->weapon, 0);
}

void zombie_weapon_build(mesh_t* m, weapon_t weapon) {
    const zombie_params_t* p = zombie_params();
    switch (weapon) {
        case WEAPON_BONE: build_bone(m, p); break;
        case WEAPON_CLEAVER: build_cleaver(m, p); break;
        case WEAPON_SHOVEL: build_shovel(m, p); break;
        default: break;
    }
}

//=== back ====================================================================
// around the origin of BONE_PROP, the front is at z = 0
static void build_gravestone(mesh_t* m, const zombie_params_t* p) {
    const uint8_t bone = BONE_PROP;
    const float depth = 0.055f, bottom = -0.30f, shoulder = 0.10f, half_width = 0.215f;
    enum { ARCH = 12, N = ARCH + 4 };
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        // straight sides with a round arch on top
        const float a = 0.5f * VECMATH_PI * vm_clamp((float)(i - 3) / (float)ARCH, 0.0f, 1.0f);
        const float y = i < 2 ? bottom : (i == 2 ? 0.5f * (bottom + shoulder) : shoulder + 0.200f * sinf(a));
        const float w = i == 0 ? 0.0f : half_width * fmaxf(cosf(a), 0.0f);
        rings[i] = (ring_t){
            .c = { 0, y, -depth },
            .u = { w, 0, 0 },
            .v = { 0, 0, fminf(w, depth) },
            .power = 6,
            .b0 = bone,
        };
    }
    mesh_tube(m, style_cloth(p->stone), rings, N, 28, 0, false);
    // cross
    const style_t engraving = { DARK, MAT_CLOTH, 0.0f, 0.3f };
    shape_blob(m, &(blob_t){
        .style = engraving,
        .pos = { 0, 0.050f, -2.0f * depth },
        .size = { 0.021f, 0.145f, 0.008f },
        .power_xz = 6,
        .power_y = 6,
        .bone = bone,
    });
    shape_blob(m, &(blob_t){
        .style = engraving,
        .pos = { 0, 0.095f, -2.0f * depth },
        .size = { 0.085f, 0.021f, 0.008f },
        .power_xz = 6,
        .power_y = 6,
        .bone = bone,
    });
    static const struct { float x, y, size; } moss[] = {
        { -0.150f, -0.265f, 0.075f }, { -0.050f, -0.290f, 0.055f }, { 0.185f, -0.150f, 0.050f },
        { 0.150f, 0.205f, 0.055f }, { 0.085f, 0.262f, 0.048f },
    };
    for (int i = 0; i < COUNTOF(moss); i++) {
        shape_blob(m, &(blob_t){
            .style = style_cloth(p->moss),
            .pos = { moss[i].x, moss[i].y, -depth },
            .size = { moss[i].size, 0.65f * moss[i].size, depth + 0.014f },
            .power_xz = 3,
            .bone = bone,
        });
    }
}

// two ropes from the shoulders to the hips
static void build_ropes(mesh_t* m, const zombie_params_t* p) {
    enum { N = 30 };
    for (int side = 0; side < 2; side++) {
        const float sx = side ? -1.0f : 1.0f;
        ring_t rings[N];
        for (int i = 0; i < N; i++) {
            const float a = step_angle(i, N);
            // a loop around the shoulder, seen from the side
            const vec3_t out = vec3(0, cosf(a), sinf(a));
            rings[i] = (ring_t){
                .c = { sx * (0.128f - 0.018f * cosf(a)), 0.775f + 0.170f * out.y, 0.205f * out.z },
                .u = { 0.017f, 0, 0 },
                .v = vm_mul(out, 0.013f),
                .b0 = BONE_CHEST,
            };
        }
        mesh_tube(m, style_cloth(p->rope), rings, N, 10, 0, true);
    }
}

static void build_arrows(mesh_t* m, const zombie_params_t* p) {
    static const struct { vec3_t from, dir; } arrows[] = {
        { { 0.060f, 0.860f, -0.100f }, { 0.20f, 0.42f, -1.0f } },
        { { -0.100f, 0.740f, -0.110f }, { -0.50f, 0.10f, -1.0f } },
        { { 0.030f, 0.660f, -0.110f }, { 0.35f, -0.16f, -1.0f } },
        { { -0.100f, 0.860f, 0.080f }, { -0.42f, 0.42f, 1.0f } },
    };
    for (int i = 0; i < COUNTOF(arrows); i++) {
        const vec3_t dir = vm_normalize(arrows[i].dir), from = arrows[i].from;
        const float length = i == 3 ? 0.36f : 0.44f;
        shape_rod(m, &(rod_t){
            .style = style_cloth(p->wood),
            .from = from,
            .to = mad3(from, dir, length),
            .radius = 0.012f,
            .bone = BONE_CHEST,
        });
        // crossed feathers
        const vec3_t side = vm_normalize(vm_cross(dir, vec3(0, 1, 0))), up = vm_cross(side, dir);
        for (int k = 0; k < 2; k++) {
            enum { N = 5 };
            static const float width[N] = { 0, 0.034f, 0.040f, 0.040f, 0 };
            ring_t rings[N];
            for (int r = 0; r < N; r++) {
                rings[r] = (ring_t){
                    .c = mad3(from, dir, length - 0.105f + 0.030f * (float)r),
                    .u = vm_mul(k ? side : up, width[r]),
                    .v = vm_mul(k ? up : side, width[r] > 0 ? 0.006f : 0.0f),
                    .b0 = BONE_CHEST,
                };
            }
            mesh_tube(m, style_cloth(TINT), rings, N, 8, 0, false);
        }
    }
}

void zombie_back_build(mesh_t* m, back_t back) {
    const zombie_params_t* p = zombie_params();
    const int start = m->num_verts;
    int first = start;
    switch (back) {
        case BACK_CAPE:
            // the cape is a piece of cloth, this is only its collar
            shape_hoop(m, &(hoop_t){
                .style = style_cloth(p->cape),
                .pos = { 0, 0.925f, -0.012f },
                .radius = 0.165f,
                .radius_z = 0.170f,
                .width = 0.030f,
                .height = 0.030f,
                .bone = BONE_CHEST,
            });
            parts_apply_shape(m, first, &zombie_shape()->torso, 0);
            break;
        case BACK_GRAVESTONE:
            build_gravestone(m, p);
            parts_apply_shape(m, first, &zombie_shape()->prop, 0);
            first = m->num_verts;
            build_ropes(m, p);
            parts_apply_shape(m, first, &zombie_shape()->torso, 0);
            break;
        case BACK_ARROWS:
            build_arrows(m, p);
            parts_apply_shape(m, first, &zombie_shape()->torso, 0);
            break;
        default: break;
    }
    parts_resolve_colors(m, start, p->tunic);
}
