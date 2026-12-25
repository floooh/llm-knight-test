// LLM maintained
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "cloth/cloth.h"
#include "cloth.glsl.h"

#define NUM_PASSES (10)         // more passes: less stretching
#define MAX_DT (1.0f / 30.0f)
#define FLOOR (0.02f)           // keep in sync with cloth.glsl
// one row per piece in the data texture: transposed 4x3 matrix, acceleration and time, two texels per capsule
#define DATA_WIDTH(num_capsules) (4 + 2 * (num_capsules))

static struct {
    sg_pipeline reset, integrate, solve;
    sg_sampler smp;
} state;    // shared by all cloths

//=== setup ===================================================================
static sg_pipeline make_pipeline(const sg_shader_desc* shader, const char* label) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(shader),
        .colors[0].pixel_format = SG_PIXELFORMAT_RGBA32F,
        .depth.pixel_format = SG_PIXELFORMAT_NONE,
        .sample_count = 1,
        .label = label,
    });
}

static void init_shared(void) {
    if (state.smp.id != SG_INVALID_ID) {
        return;
    }
    state.smp = sg_make_sampler(&(sg_sampler_desc){ .label = "cloth-sampler" });
    state.reset = make_pipeline(cloth_reset_shader_desc(sg_query_backend()), "cloth-reset");
    state.integrate = make_pipeline(cloth_integrate_shader_desc(sg_query_backend()), "cloth-integrate");
    state.solve = make_pipeline(cloth_solve_shader_desc(sg_query_backend()), "cloth-solve");
}

typedef struct {
    char str[32];
} label_t;

static label_t make_label(const cloth_t* cloth, const char* suffix) {
    label_t res = { 0 };
    const size_t len = strlen(cloth->desc.label), suffix_len = strlen(suffix);
    assert(len + suffix_len < sizeof(res.str));
    memcpy(res.str, cloth->desc.label, len);
    memcpy(res.str + len, suffix, suffix_len);
    return res;
}

static vec4_t* alloc_pixels(int num) {
    vec4_t* res = calloc((size_t)num, sizeof(vec4_t));
    assert(res);
    return res;
}

// creates the texture which is written on the CPU
static sg_view init_upload(cloth_t* cloth, int width, int height, const char* label_suffix) {
    const label_t label = make_label(cloth, label_suffix);
    cloth->upload = alloc_pixels(width * height);
    cloth->upload_img = sg_make_image(&(sg_image_desc){
        .usage.write_transient = true,
        .width = width,
        .height = height,
        .pixel_format = SG_PIXELFORMAT_RGBA32F,
        .label = label.str,
    });
    return sg_make_view(&(sg_view_desc){ .texture.image = cloth->upload_img, .label = label.str });
}

static void init_rest_texture(cloth_t* cloth, const vec3_t* rest) {
    const label_t label = make_label(cloth, "-rest");
    const int num = cloth->desc.cols * cloth->desc.rows;
    vec4_t* pixels = alloc_pixels(num);
    for (int i = 0; i < num; i++) {
        const vec3_t p = rest[i];
        pixels[i] = vec4(p.x, p.y, p.z, 1);
    }
    cloth->rest_img = sg_make_image(&(sg_image_desc){
        .width = cloth->desc.cols,
        .height = cloth->desc.rows,
        .pixel_format = SG_PIXELFORMAT_RGBA32F,
        .data = { pixels, (size_t)num * sizeof(vec4_t) },
        .label = label.str,
    });
    free(pixels);
    cloth->rest_tex = sg_make_view(&(sg_view_desc){ .texture.image = cloth->rest_img, .label = label.str });
}

void cloth_init(cloth_t* cloth, const cloth_desc_t* desc) {
    assert(desc->num_capsules <= CLOTH_MAX_CAPSULES);
    *cloth = (cloth_t){
        .desc = *desc,
        .width = CLOTH_TILES_X * desc->cols,
        .height = (desc->max_pieces + CLOTH_TILES_X - 1) / CLOTH_TILES_X * desc->rows,
        .prev = 1,
        .reset = { 0, desc->max_pieces },
    };
    if (cloth->desc.wind == 0) {
        cloth->desc.wind = 1.0f;
    }
    if (cloth->desc.label == 0) {
        cloth->desc.label = "cloth";
    }
    if (!sg_query_pixelformat(SG_PIXELFORMAT_RGBA32F).render) {
        cloth->desc.simple = true;
    }
    if (cloth->desc.simple) {
        // the rest shape is still needed after this function
        cloth->rest = malloc((size_t)(desc->cols * desc->rows) * sizeof(vec3_t));
        assert(cloth->rest);
        cloth->desc.rest = 0;
        cloth_set_rest(cloth, desc->rest);
        cloth->pos[0].tex = init_upload(cloth, cloth->width, cloth->height, "-positions");
        return;
    }
    init_shared();
    cloth->desc.rest = 0;
    init_rest_texture(cloth, desc->rest);
    cloth->data_tex = init_upload(cloth, DATA_WIDTH(desc->num_capsules), desc->max_pieces, "-data");
    const label_t pos_label = make_label(cloth, "-positions"), attachment_label = make_label(cloth, "-attachment");
    for (int i = 0; i < COUNTOF(cloth->pos); i++) {
        const sg_image img = sg_make_image(&(sg_image_desc){
            .usage.color_attachment = true,
            .width = cloth->width,
            .height = cloth->height,
            .pixel_format = SG_PIXELFORMAT_RGBA32F,
            .sample_count = 1,
            .label = pos_label.str,
        });
        cloth->pos[i].tex = sg_make_view(&(sg_view_desc){ .texture.image = img, .label = pos_label.str });
        cloth->pos[i].attachment = sg_make_view(&(sg_view_desc){
            .color_attachment.image = img,
            .label = attachment_label.str,
        });
    }
}

void cloth_set_rest(cloth_t* cloth, const vec3_t* rest) {
    if (cloth->desc.simple) {
        memcpy(cloth->rest, rest, (size_t)(cloth->desc.cols * cloth->desc.rows) * sizeof(vec3_t));
        return;
    }
    sg_destroy_view(cloth->rest_tex);
    sg_destroy_image(cloth->rest_img);
    init_rest_texture(cloth, rest);
}

void cloth_reset(cloth_t* cloth, int first, int num) {
    // more than one reset per update only happens for neighbours, so a single range is enough
    cloth_range_t* r = &cloth->reset;
    const bool empty = r->first >= r->end;
    r->first = (empty || first < r->first) ? first : r->first;
    r->end = (empty || first + num > r->end) ? first + num : r->end;
}

sg_view cloth_texture(const cloth_t* cloth) {
    return cloth->pos[cloth->cur].tex;
}

//=== update ==================================================================
// height of the used part of the position textures
static int used_height(const cloth_t* cloth, int num) {
    return (num + CLOTH_TILES_X - 1) / CLOTH_TILES_X * cloth->desc.rows;
}

static void upload(const cloth_t* cloth, int width, int height) {
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { cloth->upload, (size_t)(width * height) * sizeof(vec4_t) },
        .dst.image = cloth->upload_img,
        .size = { .width = width, .height = height, .num_slices = 1 },
    });
}

// The cloth swings against the direction of movement, always with the same shape.
static void update_simple(cloth_t* cloth, const cloth_piece_t* pieces, int num) {
    const int cols = cloth->desc.cols, rows = cloth->desc.rows;
    const vec3_t* rest = cloth->rest;
    // there are no collisions, strong gusts would move the cloth through the capsules
    const float wind = fminf(cloth->desc.wind, 1.0f);
    for (int i = 0; i < num; i++) {
        const cloth_piece_t* piece = &pieces[i];
        const vec3_t vel = piece->motion.vel;
        const float yaw_vel = piece->motion.yaw_vel, time = piece->time;
        const float gust = wind * (0.03f * sinf(time * 1.7f) + 0.02f * sinf(time * 4.1f));
        vec4_t* tile = &cloth->upload[(i / CLOTH_TILES_X) * rows * cloth->width + (i % CLOTH_TILES_X) * cols];
        for (int c = 0; c < cols; c++) {
            const vec3_t top = vec3_transform_coord(rest[c], piece->xf);
            for (int r = 0; r < rows; r++) {
                const vec3_t d = vm_sub(vec3_transform_coord(rest[r * cols + c], piece->xf), top);
                const float t = step01(r, rows) * (cloth->desc.attach_side ? step01(c, cols) : 1.0f);
                // velocity of this point, including the rotation
                const vec3_t arm = vm_sub(vm_add(top, d), piece->motion.pos);
                const vec3_t point_vel = vec3(vel.x + yaw_vel * arm.z, vel.y, vel.z - yaw_vel * arm.x);
                const vec3_t swing = vm_mul(
                    point_vel,
                    -0.16f * t * (1.0f + 0.12f * sinf(time * 11.0f - 5.0f * t + (float)c * 0.4f))
                );
                const vec3_t dir = vm_add(vm_add(d, swing), vec3(gust * t, 0, gust * t));
                const vec3_t p = mad3(top, vm_normalize(dir), vm_length(d));
                tile[r * cloth->width + c] = vec4(p.x, fmaxf(p.y, FLOOR), p.z, 1);
            }
        }
    }
    upload(cloth, cloth->width, used_height(cloth, num));
}

static void upload_pieces(const cloth_t* cloth, const cloth_piece_t* pieces, int num) {
    vec4_t* t = cloth->upload;
    for (int i = 0; i < num; i++) {
        const cloth_piece_t* piece = &pieces[i];
        const mat44_t* m = &piece->xf;
        *t++ = vec4(m->x.x, m->y.x, m->z.x, m->w.x);
        *t++ = vec4(m->x.y, m->y.y, m->z.y, m->w.y);
        *t++ = vec4(m->x.z, m->y.z, m->z.z, m->w.z);
        *t++ = vec4(piece->accel.x, piece->accel.y, piece->accel.z, piece->time);
        for (int c = 0; c < cloth->desc.num_capsules; c++) {
            const cloth_capsule_t* capsule = &piece->capsules[c];
            *t++ = vec4(capsule->a.x, capsule->a.y, capsule->a.z, capsule->radius);
            *t++ = vec4(capsule->b.x, capsule->b.y, capsule->b.z, 0);
        }
    }
    upload(cloth, DATA_WIDTH(cloth->desc.num_capsules), num);
}

typedef struct {
    sg_pipeline pip;
    int dst;                    // index of the position texture
    sg_load_action load_action;
    int num;                    // number of pieces
    sg_bindings bind;
    int ub_slot;
    sg_range params;
} pass_t;

static void draw_pass(const cloth_t* cloth, const pass_t* pass) {
    const int num = pass->num;
    sg_begin_pass(&(sg_pass){
        .action.colors[0].load_action = pass->load_action,
        .attachments.colors[0] = cloth->pos[pass->dst].attachment,
        .label = "cloth-pass",
    });
    // only the used tiles
    const int w = (num < CLOTH_TILES_X ? num : CLOTH_TILES_X) * cloth->desc.cols;
    sg_apply_viewport(0, 0, w, used_height(cloth, num), sg_query_features().origin_top_left);
    sg_apply_pipeline(pass->pip);
    sg_apply_bindings(&pass->bind);
    sg_apply_uniforms(pass->ub_slot, &pass->params);
    sg_draw(0, 3, 1);
    sg_end_pass();
}

// The current and previous positions are the same afterwards, so the pieces have no velocity.
static void reset_pieces(cloth_t* cloth, int num) {
    const cloth_range_t range = cloth->reset;
    const reset_params_t params = { .range = { (float)range.first, (float)range.end } };
    const bool all = range.first == 0 && range.end >= cloth->desc.max_pieces;
    const int dst[] = { cloth->cur, cloth->prev };
    for (int i = 0; i < COUNTOF(dst); i++) {
        draw_pass(cloth, &(pass_t){
            .pip = state.reset,
            .dst = dst[i],
            // the first reset is always for all pieces, there is nothing to load yet
            .load_action = all ? SG_LOADACTION_DONTCARE : SG_LOADACTION_LOAD,
            .num = num,
            .bind = {
                .views = { [VIEW_data_tex] = cloth->data_tex, [VIEW_rest_tex] = cloth->rest_tex },
                .samplers[SMP_smp] = state.smp,
            },
            .ub_slot = UB_reset_params,
            .params = SG_RANGE(params),
        });
    }
    cloth->reset = (cloth_range_t){ 0 };
}

void cloth_update(cloth_t* cloth, const cloth_piece_t* pieces, int num, float dt) {
    assert(num <= cloth->desc.max_pieces);
    if (cloth->desc.simple) {
        update_simple(cloth, pieces, num);
        return;
    }
    const bool needs_reset = cloth->reset.first < cloth->reset.end;
    if (dt <= 0 && !needs_reset) {
        return;
    }
    upload_pieces(cloth, pieces, num);
    // also when the simulation is paused, otherwise the textures would be drawn with undefined content
    if (needs_reset) {
        reset_pieces(cloth, num);
    }
    if (dt <= 0) {
        return;
    }
    dt = fminf(dt, MAX_DT);
    const integrate_params_t integrate_params = {
        .dt = dt,
        .inv_prev_dt = 1.0f / fmaxf(cloth->prev_dt, 0.001f),
        .wind = cloth->desc.wind,
        .attach_side = cloth->desc.attach_side ? 1.0f : 0.0f,
    };
    int src = cloth->cur, dst = 3 - cloth->cur - cloth->prev;
    draw_pass(cloth, &(pass_t){
        .pip = state.integrate,
        .dst = dst,
        .load_action = SG_LOADACTION_DONTCARE,
        .num = num,
        .bind = {
            .views = {
                [VIEW_cloth_tex] = cloth->pos[cloth->cur].tex,
                [VIEW_prev_tex] = cloth->pos[cloth->prev].tex,
                [VIEW_data_tex] = cloth->data_tex,
                [VIEW_rest_tex] = cloth->rest_tex,
            },
            .samplers[SMP_smp] = state.smp,
        },
        .ub_slot = UB_integrate_params,
        .params = SG_RANGE(integrate_params),
    });
    // the current positions become the previous ones, and the old previous ones aren't needed anymore
    const int new_prev = cloth->cur;
    src = dst;
    dst = cloth->prev;
    for (int i = 0; i < NUM_PASSES; i++) {
        const solve_params_t solve_params = {
            .collide = (i & 1) ? 1.0f : 0.0f,
            .attach_side = cloth->desc.attach_side ? 1.0f : 0.0f,
        };
        draw_pass(cloth, &(pass_t){
            .pip = state.solve,
            .dst = dst,
            .load_action = SG_LOADACTION_DONTCARE,
            .num = num,
            .bind = {
                .views = {
                    [VIEW_cloth_tex] = cloth->pos[src].tex,
                    [VIEW_data_tex] = cloth->data_tex,
                    [VIEW_rest_tex] = cloth->rest_tex,
                },
                .samplers[SMP_smp] = state.smp,
            },
            .ub_slot = UB_solve_params,
            .params = SG_RANGE(solve_params),
        });
        const int tmp = src;
        src = dst;
        dst = tmp;
    }
    cloth->cur = src;
    cloth->prev = new_prev;
    cloth->prev_dt = dt;
}
