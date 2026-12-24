// LLM maintained
// the body with armour and clothes
#include "procgen/logo.h"
#include "knight/knight_mesh.h"
#include "knight/knight_parts.h"

#define HARD (0.85f)

//=== shared by all parts =====================================================
void knight_apply_shape(mesh_t* m, int first_vert, const deform_t* deform, int side) {
    deform_t d = *deform;
    d.from = mirror_x(d.from, side);
    d.to = mirror_x(d.to, side);
    mesh_deform(m, first_vert, &d);
}

// a darker version of the tabard
static uint32_t hem_color(uint32_t c) {
    const uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    return ((r * 0x1C / 0x2B) << 16) | ((g * 0x3F / 0x62) << 8) | (b * 0x8F / 0xC9);
}

// The parts with a placeholder get their color from the instance data, the vertex color is only used for
// their outlines.
void knight_resolve_colors(mesh_t* m, int first_vert) {
    const uint32_t tabard = mesh_pack_color(TABARD), hem = mesh_pack_color(HEM);
    const uint32_t color = knight_params()->tabard;
    for (int i = first_vert; i < m->num_verts; i++) {
        vertex_t* v = &m->verts[i];
        if (v->color == tabard) {
            v->color = mesh_pack_color(color);
            v->normal[3] = mesh_pack_snorm(1.0f);
        } else if (v->color == hem) {
            v->color = mesh_pack_color(hem_color(color));
            v->normal[3] = mesh_pack_snorm(0.4f);
        }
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

static void build_torso(mesh_t* m, const knight_params_t* p) {
    const int first = m->num_verts;
    shape_lathe(m, &(lathe_t){
        .style = style_cloth(TABARD),
        .rows = torso,
        .num_rows = COUNTOF(torso),
        .power = TORSO_POWER,
        .bone = BONE_CHEST,
    });
    shape_hoop(m, &(hoop_t){
        .style = style_metal(p->steel),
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
        .style = style_cloth(p->leather),
        .pos = { 0, 0.555f, 0 },
        .radius = 0.207f,
        .radius_z = 0.175f,
        .width = 0.020f,
        .height = 0.036f,
        .power = 5,
        .bone = BONE_HIPS,
    });
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { 0, 0.555f, 0.192f },
        .size = { 0.052f, 0.046f, 0.018f },
        .power_xz = 5,
        .power_y = 5,
        .res = 8,
        .bone = BONE_HIPS,
    });
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->leather),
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
        colors[r] = r >= ROWS - 3 ? HEM : (r >= ROWS - 4 ? p->gold : TABARD);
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
    mesh_grid(m, style_cloth(TABARD), v, ROWS, SEGS, colors, false);
    knight_apply_shape(m, first, &knight_shape()->torso, 0);
}

//=== limbs ===================================================================
static ring_t limb_ring(vec3_t p, float r, uint8_t b0, uint8_t b1, float w) {
    ring_t ring = ring_xz(p, r, r, b0);
    ring.b1 = b1;
    ring.w = w;
    return ring;
}

static void build_limbs(mesh_t* m, const knight_params_t* p, int side) {
    const joints_t* joints = &knight_default_joints;
    const knight_shape_t* shape = knight_shape();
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
    int first = m->num_verts;
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N);
        const float y = vm_lerp(joints->arm.y + 0.02f, joints->wrist.y, t);
        rings[i] = limb_ring(
            vec3(sx * joints->arm.x, y, 0), vm_lerp(0.075f, 0.058f, t), arm, fore,
            vm_smoothstep(joints->elbow.y + 0.06f, joints->elbow.y - 0.06f, y)
        );
    }
    mesh_tube(m, style_cloth(p->mail), rings, N, 18, 0, false);
    knight_apply_shape(m, first, &shape->arm, side);
    first = m->num_verts;
    for (int i = 0; i < N; i++) {
        const float t = step01(i, N);
        const float y = vm_lerp(joints->leg.y + 0.02f, joints->ankle.y, t);
        rings[i] = limb_ring(
            vec3(sx * joints->leg.x, y, 0), vm_lerp(0.095f, 0.07f, t), leg, shin,
            vm_smoothstep(joints->knee.y + 0.06f, joints->knee.y - 0.06f, y)
        );
    }
    mesh_tube(m, style_cloth(p->mail), rings, N, 18, 0, false);
    knight_apply_shape(m, first, &shape->leg, side);

    // pauldrons, and a round shoulder below
    const uint8_t pauldron = (uint8_t)(BONE_PAULDRON + side);
    first = m->num_verts;
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->mail),
        .pos = { sx * joints->arm.x, joints->arm.y, 0 },
        .size = vec3f(0.080f),
        .res = 12,
        .bone = arm,
    });
    knight_apply_shape(m, first, &shape->arm, side);
    first = m->num_verts;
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
            colors[i] = i < 2 ? p->gold : p->steel;
        }
        mesh_tube(m, style_metal(p->steel), dome, 12, 28, colors, false);
    }
    knight_apply_shape(m, first, &shape->pauldron, side);

    // gauntlet: flared cuff on the forearm, fist and thumb on the hand
    static const lathe_row_t cuff[] = {
        { 0.485f, 0.0f, 0.0f, 0 }, { 0.487f, 0.066f, 0.066f, 0 }, { 0.55f, 0.074f, 0.074f, 0 },
        { 0.62f, 0.092f, 0.092f, 0 }, { 0.635f, 0.092f, 0.092f, 0 }, { 0.63f, 0.05f, 0.05f, 0 },
    };
    first = m->num_verts;
    shape_lathe(m, &(lathe_t){
        .style = style_metal(p->steel),
        .pos = { sx * joints->wrist.x, 0, 0 },
        .rows = cuff,
        .num_rows = COUNTOF(cuff),
        .bone = fore,
    });
    shape_hoop(m, &(hoop_t){
        .style = style_trim(p->gold),
        .pos = { sx * joints->wrist.x, 0.625f, 0 },
        .radius = 0.093f,
        .width = 0.010f,
        .height = 0.014f,
        .bone = fore,
    });
    knight_apply_shape(m, first, &shape->arm, side);
    first = m->num_verts;
    shape_blob(m, &(blob_t){
        .style = style_metal(p->dark_steel),
        .pos = { 0, 0, 0.005f },
        .size = { 0.066f, 0.066f, 0.074f },
        .power_xz = 3,
        .power_y = 3,
        .res = 14,
        .bone = hand,
    });
    shape_blob(m, &(blob_t){
        .style = style_metal(p->dark_steel),
        .pos = { -sx * 0.05f, 0.028f, 0.045f },
        .size = { 0.028f, 0.026f, 0.042f },
        .bone = hand,
    });
    knight_apply_shape(m, first, &shape->hand, side);

    // greave, knee cop, boot and sole
    static const lathe_row_t greave[] = {
        { 0.09f, 0.0f, 0.0f, 0 }, { 0.092f, 0.086f, 0.088f, 0 }, { 0.16f, 0.084f, 0.088f, 0 },
        { 0.24f, 0.098f, 0.102f, 0.004f }, { 0.262f, 0.098f, 0.102f, 0.004f },
        { 0.258f, 0.05f, 0.05f, 0 },
    };
    first = m->num_verts;
    shape_lathe(m, &(lathe_t){
        .style = style_metal(p->steel),
        .pos = { sx * joints->ankle.x, 0, 0 },
        .rows = greave,
        .num_rows = COUNTOF(greave),
        .bone = shin,
    });
    shape_blob(m, &(blob_t){
        .style = style_trim(p->gold),
        .pos = { sx * joints->knee.x, joints->knee.y - 0.005f, 0.075f },
        .size = { 0.054f, 0.054f, 0.040f },
        .res = 12,
        .bone = shin,
    });
    knight_apply_shape(m, first, &shape->leg, side);
    first = m->num_verts;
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
            .c = vec3(sx * joints->ankle.x, 0.022f + h, vm_lerp(-0.105f, 0.205f, t)),
            .u = vec3(curve(boot_w, COUNTOF(boot_w), t), 0, 0),
            .v = vec3(0, h, 0),
            .power = 2.6f,
            .b0 = foot,
        };
    }
    mesh_tube(m, style_metal(p->dark_steel), boot, B, 20, 0, false);
    shape_blob(m, &(blob_t){
        .style = style_cloth(p->leather),
        .pos = { sx * joints->ankle.x, 0.017f, 0.05f },
        .size = { 0.095f, 0.017f, 0.158f },
        .power_xz = 2.8f,
        .power_y = 5,
        .res = 14,
        .bone = foot,
    });
    knight_apply_shape(m, first, &shape->foot, side);
}

void knight_body_build(mesh_t* m) {
    const knight_params_t* p = knight_params();
    const int first = m->num_verts;
    build_torso(m, p);
    build_limbs(m, p, 0);
    build_limbs(m, p, 1);
    for (int i = 0; i < NUM_PUFFS; i++) {
        shape_blob(m, &(blob_t){
            .style = { 0xE8DCC8, MAT_CLOTH, 0.5f, -1.0f },
            .size = vec3f(1),
            .bone = (uint8_t)(BONE_PUFF + i),
        });
    }
    knight_resolve_colors(m, first);
}
