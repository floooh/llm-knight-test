// LLM maintained
#include <assert.h>
#include "procgen/shapes.h"

#define MAX_BLOB_RES (32)
#define MAX_LATHE_ROWS (16)
#define NUM_LATHE_RINGS (32)
#define NUM_HOOP_RINGS (40)
#define NUM_PATCH_ROWS (7)
#define NUM_PATCH_SEGS (40)
#define NUM_FRAME_RINGS (56)
#define NUM_STRIP_RINGS (24)

#define DEFAULT(val, def) (((val) == 0) ? (def) : (val))

ring_t ring_xz(vec3_t center, float rx, float rz, uint8_t bone) {
    return (ring_t){
        .c = center,
        .u = vec3(rx, 0, 0),
        .v = vec3(0, 0, rz),
        .b0 = bone,
    };
}

void shape_blob(mesh_t* m, const blob_t* desc) {
    const float power_y = DEFAULT(desc->power_y, 2.0f);
    const int res = DEFAULT(desc->res, 10);
    const vec3_t size = desc->size;
    const mat44_t xf = vm_mul(euler44(desc->rot), trans44(desc->pos));
    ring_t rings[MAX_BLOB_RES + 1];
    assert(res <= MAX_BLOB_RES);
    for (int i = 0; i <= res; i++) {
        const float a = VECMATH_PI * (step01(i, res + 1) - 0.5f);
        const float r = (i == 0 || i == res) ? 0.0f : powf(cosf(a), 2.0f / power_y);
        rings[i] = (ring_t){
            .c = vec3_transform_coord(vec3(0, size.y * spow(sinf(a), 2.0f / power_y), 0), xf),
            .u = vec3_transform_normal(vec3(size.x * r, 0, 0), xf),
            .v = vec3_transform_normal(vec3(0, 0, size.z * r), xf),
            .power = desc->power_xz,
            .b0 = desc->bone,
        };
    }
    mesh_tube(m, desc->style, rings, res + 1, res * 2, 0, false);
}

void shape_hoop(mesh_t* m, const hoop_t* desc) {
    const float rx = desc->radius;
    const float rz = DEFAULT(desc->radius_z, rx);
    ring_t rings[NUM_HOOP_RINGS];
    for (int i = 0; i < NUM_HOOP_RINGS; i++) {
        const float a = step_angle(i, NUM_HOOP_RINGS);
        const vec3_t out = vm_normalize(vec3(cosf(a) / rx, 0, sinf(a) / rz));
        rings[i] = (ring_t){
            .c = vm_add(desc->pos, vec3(rx * cosf(a), 0, rz * sinf(a))),
            .u = vm_mul(out, desc->width),
            .v = vec3(0, desc->height, 0),
            .power = desc->power,
            .b0 = desc->bone,
        };
    }
    mesh_tube(m, desc->style, rings, NUM_HOOP_RINGS, 10, 0, true);
}

void shape_lathe(mesh_t* m, const lathe_t* desc) {
    const int num = desc->num_rows;
    assert(num >= 2 && num <= MAX_LATHE_ROWS);
    knot_t y[MAX_LATHE_ROWS], rx[MAX_LATHE_ROWS], rz[MAX_LATHE_ROWS], z[MAX_LATHE_ROWS];
    for (int i = 0; i < num; i++) {
        const lathe_row_t* row = &desc->rows[i];
        y[i] = (knot_t){ (float)i, row->y };
        rx[i] = (knot_t){ (float)i, row->rx };
        rz[i] = (knot_t){ (float)i, row->rz };
        z[i] = (knot_t){ (float)i, row->z };
    }
    ring_t rings[NUM_LATHE_RINGS];
    const int num_rings = desc->straight ? num : NUM_LATHE_RINGS;
    for (int i = 0; i < num_rings; i++) {
        const float t = (float)i * (float)(num - 1) / (float)(num_rings - 1);
        const vec3_t center = vm_add(desc->pos, vec3(0, curve(y, num, t), curve(z, num, t)));
        rings[i] = ring_xz(center, curve(rx, num, t), curve(rz, num, t), desc->bone);
        rings[i].power = desc->power;
    }
    mesh_tube(m, desc->style, rings, num_rings, DEFAULT(desc->segs, 32), 0, false);
}

//=== shapes on a profile =====================================================
float profile_radius(const profile_t* p, float y) {
    return curve(p->knots, p->num, y);
}

vec3_t profile_point(const profile_t* p, float angle, float y, float offset) {
    const float r = profile_radius(p, y) + offset;
    return vec3(sinf(angle) * r, y, cosf(angle) * r);
}

void shape_patch(mesh_t* m, const patch_t* desc) {
    const float power = DEFAULT(desc->power, 2.0f);
    pvert_t v[NUM_PATCH_ROWS][NUM_PATCH_SEGS];
    for (int r = 0; r < NUM_PATCH_ROWS; r++) {
        const float t = step01(r, NUM_PATCH_ROWS);
        const float offset = desc->offset + desc->dome * (1.0f - t * t);
        for (int s = 0; s < NUM_PATCH_SEGS; s++) {
            // x: angle, y: height
            const vec3_t e = superellipse(
                vec3(desc->angle, desc->y, 0), vec3(desc->half_angle * t, 0, 0), vec3(0, desc->half_height * t, 0),
                power, step_angle(s, NUM_PATCH_SEGS)
            );
            v[r][s] = (pvert_t){ .p = profile_point(desc->profile, e.x, e.y, offset), .b0 = desc->bone };
        }
    }
    mesh_grid(m, desc->style, &v[0][0], NUM_PATCH_ROWS, NUM_PATCH_SEGS, 0, false);
}

void shape_patch_frame(mesh_t* m, const patch_frame_t* desc) {
    enum { N = NUM_FRAME_RINGS };
    const float power = DEFAULT(desc->power, 2.0f);
    vec3_t p[N];
    for (int i = 0; i < N; i++) {
        // x: angle, y: height
        const vec3_t e = superellipse(
            vec3(desc->angle, desc->y, 0), vec3(desc->half_angle, 0, 0), vec3(0, desc->half_height, 0),
            power, step_angle(i, N)
        );
        p[i] = profile_point(desc->profile, e.x, e.y, desc->offset);
    }
    ring_t rings[N];
    for (int i = 0; i < N; i++) {
        const vec3_t tangent = vm_normalize(vm_sub(p[(i + 1) % N], p[(i + N - 1) % N]));
        const vec3_t out = vm_normalize(vec3(p[i].x, 0, p[i].z));
        const vec3_t side = vm_normalize(vm_cross(tangent, out));
        rings[i] = (ring_t){
            .c = p[i],
            .u = vm_mul(side, desc->radius),
            .v = vm_mul(vm_cross(side, tangent), desc->radius),
            .b0 = desc->bone,
        };
    }
    mesh_tube(m, desc->style, rings, N, 10, 0, true);
}

void shape_strip(mesh_t* m, const strip_t* desc) {
    ring_t rings[NUM_STRIP_RINGS];
    for (int i = 0; i < NUM_STRIP_RINGS; i++) {
        const float t = step01(i, NUM_STRIP_RINGS);
        const float s = vm_lerp(desc->from, desc->to, t);
        const float angle = desc->vertical ? desc->angle : s;
        const float y = desc->vertical ? s : desc->y;
        const float w = desc->width + desc->flare * powf(fabsf(2.0f * t - 1.0f), 5.0f);
        const vec3_t out = vec3(sinf(angle), 0, cosf(angle));
        const vec3_t side = vec3(cosf(angle), 0, -sinf(angle));
        rings[i] = (ring_t){
            .c = profile_point(desc->profile, angle, y, 0),
            .u = desc->vertical ? vm_mul(side, w) : vec3(0, w, 0),
            .v = vm_mul(out, desc->height),
            .power = 6,
            .b0 = desc->bone,
        };
    }
    mesh_tube(m, desc->style, rings, NUM_STRIP_RINGS, 20, 0, false);
}

void shape_band(mesh_t* m, const band_t* desc) {
    enum { MAX_ROWS = 64 };
    const int num = desc->res ? desc->res : 16;
    assert(num + 2 <= MAX_ROWS);
    const float scale_z = desc->scale_z != 0 ? desc->scale_z : 1.0f;
    const float thickness = desc->thickness != 0 ? desc->thickness : 0.008f;
    // from the center of the plate to its surface
    const float dr = desc->bottom.radius - desc->top.radius, dy = desc->top.y - desc->bottom.y;
    const float len = sqrtf(dr * dr + dy * dy);
    const float nr = thickness * dy / len, ny = thickness * dr / len;
    pvert_t v[MAX_ROWS][4];
    for (int i = 0; i < num + 2; i++) {
        // the first and last row close the ends
        const bool is_end = i == 0 || i == num + 1;
        const float t = vm_clamp((float)(i - 1) / (float)(num - 1), 0.0f, 1.0f);
        const float a = vm_lerp(desc->from, desc->to, t);
        for (int j = 0; j < 4; j++) {
            // outside bottom, outside top, inside top, inside bottom
            const bool top = j == 1 || j == 2;
            const float side = is_end ? 0.0f : (j < 2 ? 1.0f : -1.0f);
            const float r = (top ? desc->top.radius : desc->bottom.radius) + side * nr;
            const float y = (top ? desc->top.y : desc->bottom.y) + side * ny;
            v[i][j] = (pvert_t){
                .p = vm_add(desc->pos, vec3(sinf(a) * r, y, cosf(a) * r * scale_z)),
                .b0 = desc->bone,
                .b1 = desc->bone2,
                .w = top ? desc->weight_top : desc->weight_bottom,
            };
        }
    }
    mesh_grid(m, desc->style, &v[0][0], num + 2, 4, 0, false);
}

void shape_rod(mesh_t* m, const rod_t* desc) {
    const vec3_t dir = vm_normalize(vm_sub(desc->to, desc->from));
    const vec3_t side = fabsf(dir.y) > 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0);
    const vec3_t u = vm_normalize(vm_cross(dir, side)), v = vm_cross(dir, u);
    const float radius_to = DEFAULT(desc->radius_to, desc->radius);
    const float radius[4] = { 0, desc->radius, radius_to, 0 };
    ring_t rings[4];
    for (int i = 0; i < 4; i++) {
        rings[i] = (ring_t){
            .c = i < 2 ? desc->from : desc->to,
            .u = vm_mul(u, radius[i]),
            .v = vm_mul(v, radius[i]),
            .b0 = desc->bone,
        };
    }
    mesh_tube(m, desc->style, rings, 4, 10, 0, false);
}
