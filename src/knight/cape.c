// DISCLAIMER: this file is LLM generated
#include <stdlib.h>
#include <assert.h>
#include "knight/cape.h"
#include "cape.glsl.h"

#define WIDTH (CAPE_TILES_X * CAPE_COLS)
#define HEIGHT (CAPE_TILES_Y * CAPE_ROWS)
#define NUM_PASSES (10)         // more passes: less stretching
#define MAX_DT (1.0f / 30.0f)

_Static_assert(CAPE_TILES_X * CAPE_TILES_Y >= MAX_KNIGHTS, "not enough space for all capes");

static struct {
    bool simple;
    sg_pipeline integrate, solve;
    sg_view rest_tex;
    sg_sampler smp;
    // current and previous positions, and one for ping-ponging
    struct { sg_view tex, attachment; } pos[3];
    int cur, prev;
    int num_reset;              // knights starting here need a reset...
    int num_still;              // ...and these had a reset in the last update
    float prev_dt;
    // fallback
    sg_image simple_img;
    texel_t* simple_pixels;
} cape;

static vec3_t rest_pos(int r, int c) {
    const float u = 2.0f * (float)c / (CAPE_COLS - 1) - 1.0f, t = (float)r / (CAPE_ROWS - 1);
    const float half_w = vm_lerp(0.245f, 0.46f, t);
    const float folds = 0.035f * t * cosf(u * VECMATH_PI * 3.0f);
    return vec3(u * half_w, 0.925f - 0.68f * t, -0.115f - 0.09f * (1.0f - u*u) - 0.13f * t + folds);
}

static sg_pipeline make_pipeline(const sg_shader_desc* shader, const char* label) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(shader),
        .colors[0].pixel_format = SG_PIXELFORMAT_RGBA32F,
        .depth.pixel_format = SG_PIXELFORMAT_NONE,
        .sample_count = 1,
        .label = label,
    });
}

void cape_init(bool simple) {
    cape.simple = simple || !sg_query_pixelformat(SG_PIXELFORMAT_RGBA32F).render;
    if (cape.simple) {
        cape.simple_img = sg_make_image(&(sg_image_desc){
            .usage.write_transient = true,
            .width = WIDTH,
            .height = HEIGHT,
            .pixel_format = SG_PIXELFORMAT_RGBA32F,
            .label = "cape-positions",
        });
        cape.pos[0].tex = sg_make_view(&(sg_view_desc){ .texture.image = cape.simple_img, .label = "cape-positions" });
        cape.simple_pixels = malloc(WIDTH * HEIGHT * sizeof(texel_t));
        assert(cape.simple_pixels);
        return;
    }
    texel_t rest[CAPE_ROWS][CAPE_COLS];
    for (int r = 0; r < CAPE_ROWS; r++) {
        for (int c = 0; c < CAPE_COLS; c++) {
            const vec3_t p = rest_pos(r, c);
            rest[r][c] = (texel_t){ p.x, p.y, p.z, 1 };
        }
    }
    cape.rest_tex = sg_make_view(&(sg_view_desc){
        .texture.image = sg_make_image(&(sg_image_desc){
            .width = CAPE_COLS,
            .height = CAPE_ROWS,
            .pixel_format = SG_PIXELFORMAT_RGBA32F,
            .data = SG_RANGE(rest),
            .label = "cape-rest",
        }),
        .label = "cape-rest",
    });
    for (int i = 0; i < COUNTOF(cape.pos); i++) {
        const sg_image img = sg_make_image(&(sg_image_desc){
            .usage.color_attachment = true,
            .width = WIDTH,
            .height = HEIGHT,
            .pixel_format = SG_PIXELFORMAT_RGBA32F,
            .sample_count = 1,
            .label = "cape-positions",
        });
        cape.pos[i].tex = sg_make_view(&(sg_view_desc){ .texture.image = img, .label = "cape-positions" });
        cape.pos[i].attachment = sg_make_view(&(sg_view_desc){
            .color_attachment.image = img,
            .label = "cape-attachment",
        });
    }
    cape.smp = sg_make_sampler(&(sg_sampler_desc){ .label = "cape-sampler" });
    cape.integrate = make_pipeline(cape_integrate_shader_desc(sg_query_backend()), "cape-integrate");
    cape.solve = make_pipeline(cape_solve_shader_desc(sg_query_backend()), "cape-solve");
    cape.prev = 1;
    cape.num_still = MAX_KNIGHTS;
}

bool cape_is_simple(void) {
    return cape.simple;
}

void cape_reset(int first) {
    if (first < cape.num_reset) {
        cape.num_reset = first;
    }
}

sg_view cape_texture(void) {
    return cape.pos[cape.cur].tex;
}

// The cape swings against the direction of movement, always with the same shape.
static void update_simple(const knight_t* knights, int num) {
    for (int i = 0; i < num; i++) {
        const knight_t* k = &knights[i];
        const mat44_t m = k->skin[BONE_CHEST];
        const float gust = 0.03f * sinf(k->time * 1.7f) + 0.02f * sinf(k->time * 4.1f);
        texel_t* tile = &cape.simple_pixels[(i / CAPE_TILES_X) * CAPE_ROWS * WIDTH + (i % CAPE_TILES_X) * CAPE_COLS];
        for (int c = 0; c < CAPE_COLS; c++) {
            const vec3_t top = vec3_transform_coord(rest_pos(0, c), m);
            for (int r = 0; r < CAPE_ROWS; r++) {
                const vec3_t d = vm_sub(vec3_transform_coord(rest_pos(r, c), m), top);
                const float t = (float)r / (CAPE_ROWS - 1);
                // velocity of this point, including the rotation
                const vec3_t arm = vm_sub(vm_add(top, d), k->pos);
                const vec3_t vel = vec3(k->vel.x + k->yaw_vel * arm.z, k->vel.y * 0.5f, k->vel.z - k->yaw_vel * arm.x);
                const vec3_t swing = vm_mul(
                    vel,
                    -0.16f * t * (1.0f + 0.12f * sinf(k->time * 11.0f - 5.0f * t + (float)c * 0.4f))
                );
                const vec3_t dir = vm_add(vm_add(d, swing), vec3(gust * t, 0, gust * t));
                const vec3_t p = mad3(top, vm_normalize(dir), vm_length(d));
                tile[r * WIDTH + c] = (texel_t){ p.x, fmaxf(p.y, 0.02f), p.z, 1 };
            }
        }
    }
    const int rows = (num + CAPE_TILES_X - 1) / CAPE_TILES_X * CAPE_ROWS;
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { cape.simple_pixels, (size_t)(rows * WIDTH) * sizeof(texel_t) },
        .dst.image = cape.simple_img,
        .size = { .width = WIDTH, .height = rows, .num_slices = 1 },
    });
}

static void draw_pass(sg_pipeline pip, int dst, const sg_bindings* bind, int num, int ub_slot, sg_range params) {
    sg_begin_pass(&(sg_pass){
        .action.colors[0].load_action = SG_LOADACTION_DONTCARE,
        .attachments.colors[0] = cape.pos[dst].attachment,
        .label = "cape-pass",
    });
    // only the used tiles
    const int w = (num < CAPE_TILES_X ? num : CAPE_TILES_X) * CAPE_COLS;
    const int h = (num + CAPE_TILES_X - 1) / CAPE_TILES_X * CAPE_ROWS;
    sg_apply_viewport(0, 0, w, h, sg_query_features().origin_top_left);
    sg_apply_pipeline(pip);
    sg_apply_bindings(bind);
    sg_apply_uniforms(ub_slot, &params);
    sg_draw(0, 3, 1);
    sg_end_pass();
}

void cape_update(const knight_t* knights, int num, sg_view pose_tex, float dt) {
    if (cape.simple) {
        update_simple(knights, num);
        return;
    }
    if (dt <= 0) {
        return;
    }
    dt = fminf(dt, MAX_DT);
    const integrate_params_t integrate_params = {
        .dt = dt,
        .inv_prev_dt = 1.0f / fmaxf(cape.prev_dt, 0.001f),
        .first_reset = (float)cape.num_reset,
        .first_still = (float)cape.num_still,
    };
    int src = cape.cur, dst = 3 - cape.cur - cape.prev;
    draw_pass(cape.integrate, dst, &(sg_bindings){
        .views = {
            [VIEW_cape_tex] = cape.pos[cape.cur].tex,
            [VIEW_prev_tex] = cape.pos[cape.prev].tex,
            [VIEW_pose_tex] = pose_tex,
            [VIEW_rest_tex] = cape.rest_tex,
        },
        .samplers[SMP_smp] = cape.smp,
    }, num, UB_integrate_params, SG_RANGE(integrate_params));
    // the current positions become the previous ones, and the old previous ones aren't needed anymore
    const int new_prev = cape.cur;
    src = dst;
    dst = cape.prev;
    for (int i = 0; i < NUM_PASSES; i++) {
        const solve_params_t solve_params = { .collide = (i & 1) ? 1.0f : 0.0f };
        draw_pass(cape.solve, dst, &(sg_bindings){
            .views = {
                [VIEW_cape_tex] = cape.pos[src].tex,
                [VIEW_pose_tex] = pose_tex,
                [VIEW_rest_tex] = cape.rest_tex,
            },
            .samplers[SMP_smp] = cape.smp,
        }, num, UB_solve_params, SG_RANGE(solve_params));
        const int tmp = src;
        src = dst;
        dst = tmp;
    }
    cape.cur = src;
    cape.prev = new_prev;
    cape.prev_dt = dt;
    cape.num_still = cape.num_reset;
    cape.num_reset = MAX_KNIGHTS;
}

//=== mesh ====================================================================
// The cape vertices only have an index into the tile of the knight and a distance from the center of the cloth.
void cape_mesh_build(mesh_t* m, int lod) {
    // the last row is the hem
    static const uint8_t lod_rows[NUM_LODS][CAPE_ROWS] = {
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13 }, { 0, 3, 6, 9, 12, 13 }, { 0, 6, 12, 13 },
    };
    static const int num_rows[NUM_LODS] = { CAPE_ROWS, 6, 4 }, num_cols[NUM_LODS] = { CAPE_COLS, 8, 5 };
    const int rows = num_rows[lod], cols = num_cols[lod];
    const uint32_t outer = mesh_pack_color(0xD8302F);
    const uint32_t lining = mesh_pack_color(0x8E1F35);
    const uint32_t hem = mesh_pack_color(0xF2B632);
    mesh_reserve(m, (2 * rows + 1) * cols, 2 * 6 * (rows - 1) * (cols - 1));
    const int base = m->num_verts;
    for (int layer = 0; layer < 2; layer++) {
        // the second last row of the outer layer exists twice, because the hem has a different color
        for (int i = 0; i < rows + layer; i++) {
            const bool is_hem = layer == 1 && i >= rows - 1;
            const int r = is_hem ? i - 1 : i;
            for (int c = 0; c < cols; c++) {
                const bool border = r == 0 || r == rows - 1 || c == 0 || c == cols - 1;
                const int col = (c * (CAPE_COLS - 1) + (cols - 1) / 2) / (cols - 1);
                const float side = layer ? -1.0f : 1.0f;
                m->verts[m->num_verts++] = (vertex_t){
                    .pos = { border ? 0.0f : 0.009f * side, side, 0 },
                    .outline = { 0, 0, 0, 127 },
                    .color = layer ? (is_hem ? hem : outer) : lining,
                    .skin = { 255, (uint8_t)(lod_rows[lod][r] * CAPE_COLS + col), 0, MAT_CLOTH },
                };
            }
        }
    }
    for (int layer = 0; layer < 2; layer++) {
        for (int r = 0; r < rows - 1; r++) {
            const int row = layer ? rows + r + (r == rows - 2 ? 1 : 0) : r;
            for (int c = 0; c < cols - 1; c++) {
                const int i0 = base + row * cols + c, i1 = i0 + 1, i2 = i1 + cols, i3 = i0 + cols;
                const int quad[2][6] = { { i0, i3, i2, i0, i2, i1 }, { i0, i1, i2, i0, i2, i3 } };
                for (int q = 0; q < 6; q++) {
                    m->indices[m->num_indices++] = (uint16_t)quad[layer][q];
                }
            }
        }
    }
}
