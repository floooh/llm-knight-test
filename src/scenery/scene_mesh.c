// DISCLAIMER: this file is LLM generated
// static scenery around the arena, everything is attached to the identity bone
#include "scenery/scene_mesh.h"
#include "knight/knight.h"

static void tuft(mesh_t* m, vec3_t p, rng_t* rng) {
    const int blades = 4 + (int)(rng_float(rng) * 3.0f);
    for (int i = 0; i < blades; i++) {
        const float a = 2.0f * VECMATH_PI * ((float)i + rng_float(rng)) / (float)blades;
        const float h = 0.14f + 0.16f * rng_float(rng);
        const float lean = 0.05f + 0.10f * rng_float(rng);
        const vec3_t d = vec3(cosf(a), 0, sinf(a)), side = vec3(-d.z * 0.022f, 0, d.x * 0.022f);
        const ring_t r[] = {
            {
                .c = mad3(p, d, 0.02f),
                .u = side,
                .v = vm_mul(d, 0.012f),
                .power = 2,
            },
            {
                .c = vm_add(mad3(p, d, 0.02f + lean * 0.4f), vec3(0, h * 0.6f, 0)),
                .u = vm_mul(side, 0.8f),
                .v = vm_mul(d, 0.01f),
                .power = 2,
            },
            {
                .c = vm_add(mad3(p, d, 0.02f + lean), vec3(0, h, 0)),
                .power = 2,
            },
        };
        mesh_tube(m, (style_t){ (i & 1) ? 0x7DB341 : 0x669C35, MAT_CLOTH, 0.4f, -1 }, r, 3, 5, 0, false);
    }
}

static void tree(mesh_t* m, vec3_t p, float size, rng_t* rng) {
    const ring_t trunk[] = {
        { vm_add(p, vec3(0, -0.05f, 0)), vec3(0.24f*size, 0, 0), vec3(0, 0, 0.24f*size), 2, 0, 0, 0 },
        { vm_add(p, vec3(0, 0.25f*size, 0)), vec3(0.14f*size, 0, 0), vec3(0, 0, 0.14f*size), 2, 0, 0, 0 },
        { vm_add(p, vec3(0, 1.4f*size, 0)), vec3(0.10f*size, 0, 0), vec3(0, 0, 0.10f*size), 2, 0, 0, 0 },
    };
    mesh_tube(m, (style_t){ 0x8A5A3A, MAT_CLOTH, 0.8f, 0 }, trunk, 3, 12, 0, false);
    static const uint32_t greens[] = { 0x5FA03A, 0x6DB040, 0x7FC04A };
    for (int i = 0; i < 4; i++) {
        const float a = 2.1f * (float)i + rng_float(rng), r = i == 3 ? 0 : 0.42f * size;
        const vec3_t c = vm_add(p, vec3(cosf(a) * r, (i == 3 ? 2.15f : 1.5f + 0.25f * rng_float(rng)) * size, sinf(a) * r));
        const float b = (i == 3 ? 0.62f : 0.60f) * size;
        mesh_blob(
            m, (style_t){ greens[i % 3], MAT_CLOTH, 1, -1 }, trans44(c), vec3(b, b * 0.88f, b), 2,
            2.2f, 14, BONE_WORLD
        );
    }
}

void grass_mesh_build(mesh_t* m) {
    rng_t rng = rng_init(0x1234567);
    for (int i = 0; i < 170; i++) {
        const float a = 2.0f * VECMATH_PI * rng_float(&rng), r = 6.5f + 9.0f * rng_float(&rng);
        tuft(m, vec3(cosf(a) * r, 0, sinf(a) * r), &rng);
    }
}

void scene_mesh_build(mesh_t* m) {
    rng_t rng = rng_init(0x31CC1D2B);
    for (int i = 0; i < 16; i++) {
        const float a = 2.0f * VECMATH_PI * ((float)i + 0.7f * rng_float(&rng)) / 16.0f;
        const float r = 6.7f + 4.0f * rng_float(&rng);
        const float b = 0.14f + 0.28f * rng_float(&rng);
        const mat44_t xf = vm_mul(
            euler44(vec3(0.3f * rng_float(&rng), 6.0f * rng_float(&rng), 0.3f * rng_float(&rng))),
            mat44_translation(cosf(a) * r, b * 0.35f, sinf(a) * r)
        );
        mesh_blob(
            m, (style_t){ 0xA39C94, MAT_CLOTH, 1, 0.93f }, xf, vec3(b * 1.2f, b * 0.8f, b), 2.6f,
            2.6f, 5, BONE_WORLD
        );
    }
    for (int i = 0; i < 13; i++) {
        const float a = 2.0f * VECMATH_PI * ((float)i + 0.6f * rng_float(&rng)) / 13.0f, r = 11.5f + 5.0f * rng_float(&rng);
        tree(m, vec3(cosf(a) * r, 0, sinf(a) * r), 1.0f + 0.6f * rng_float(&rng), &rng);
    }
}
