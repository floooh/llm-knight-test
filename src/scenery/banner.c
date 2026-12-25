// LLM maintained
#include "procgen/shapes.h"
#include "procgen/logo.h"
#include "cloth/cloth.h"
#include "cloth/cloth_mesh.h"
#include "scenery/banner.h"
#include "banner.glsl.h"

#define NUM_BANNERS (6)
#define DISTANCE (7.2f)             // from the center of the arena
#define COLS (13)                   // keep in sync with banner.glsl
#define ROWS (19)
#define WIND (3.0f)

#define POLE_HEIGHT (2.75f)
#define POLE_RADIUS (0.055f)
#define BAR_Y (2.50f)
#define BAR_Z (0.10f)               // the crossbar is in front of the pole
#define CLOTH_Z (0.15f)
#define HALF_WIDTH (0.46f)
#define LENGTH (1.40f)
#define TAIL (0.32f)                // the sides are longer than the middle

#define LOGO_TOP (3)                // first row of the logo
#define LOGO_OUTLINE (0.25f)        // relative to a pixel of the logo

#define WOOD (0x7A4526)
#define STONE (0xA39C94)
#define GOLD (0xF2B632)
#define DARK (0x14131F)
#define FIELD (0x2B62C9)            // replaced with the tint color

// per-instance vertex data
typedef struct {
    float index;
    float tint[3];                  // linear
} instance_t;

static struct {
    cloth_t cloth;
    render_mesh_t poles, mesh;
    sg_pipeline pips[NUM_STAGES];
    sg_buffer instances;
    sg_sampler data_smp;
    float time;
} state;

//=== shape ===================================================================
static float banner_yaw(int i) {
    // the default camera looks in between two banners
    return step_angle(i, NUM_BANNERS) + vm_radians(28.0f) + VECMATH_PI / NUM_BANNERS;
}

// +Z looks at the center of the arena
static mat44_t banner_transform(int i) {
    const float yaw = banner_yaw(i);
    const mat44_t pos = mat44_translation(-sinf(yaw) * DISTANCE, 0, -cosf(yaw) * DISTANCE);
    return vm_mul(euler44(vec3(0, yaw, 0)), pos);
}

static vec3_t rest_pos(int r, int c) {
    const float u = 2.0f * step01(c, COLS) - 1.0f, t = step01(r, ROWS);
    // swallowtail, only the lower part is stretched
    const float tail = TAIL * fabsf(u) * vm_smoothstep(0.6f, 1.0f, t);
    const float folds = 0.02f * t * cosf(u * VECMATH_PI * 2.0f);
    return vec3(u * HALF_WIDTH, BAR_Y - LENGTH * t - tail, CLOTH_Z + folds);
}

static void build_pole(mesh_t* m, int i) {
    const mat44_t xf = banner_transform(i);
    const vec3_t foot = vec4_xyz(xf.w), rot = vec3(0, banner_yaw(i), 0);
    const style_t gold = { GOLD, MAT_METAL, 0.6f, 0.3f };
    const style_t wood = { WOOD, MAT_CLOTH, 0.8f, 0.3f };
    static const lathe_row_t pole[] = {
        { 0, POLE_RADIUS * 1.2f, POLE_RADIUS * 1.2f }, { POLE_HEIGHT, POLE_RADIUS, POLE_RADIUS },
    };
    shape_blob(m, &(blob_t){
        .style = { STONE, MAT_CLOTH, 1.0f, 0.93f },
        .pos = vm_add(foot, vec3(0, 0.05f, 0)),
        .rot = rot,
        .size = { 0.26f, 0.15f, 0.22f },
        .power_xz = 2.6f,
        .power_y = 2.6f,
        .res = 5,
    });
    shape_lathe(m, &(lathe_t){
        .style = wood,
        .pos = foot,
        .rows = pole,
        .num_rows = COUNTOF(pole),
        .straight = true,
        .segs = 12,
    });
    shape_blob(m, &(blob_t){
        .style = gold,
        .pos = vm_add(foot, vec3(0, POLE_HEIGHT + 0.05f, 0)),
        .size = vec3f(0.10f),
    });
    shape_blob(m, &(blob_t){
        .style = wood,
        .pos = vec3_transform_coord(vec3(0, BAR_Y, BAR_Z), xf),
        .rot = rot,
        .size = { HALF_WIDTH + 0.07f, 0.045f, 0.045f },
        .power_xz = 8,
    });
    for (int side = -1; side <= 1; side += 2) {
        shape_blob(m, &(blob_t){
            .style = gold,
            .pos = vec3_transform_coord(vec3((float)side * (HALF_WIDTH + 0.09f), BAR_Y, BAR_Z), xf),
            .size = vec3f(0.07f),
        });
    }
}

static uint32_t logo_pixel(int cell_x, int cell_y) {
    const int col = cell_x - (COLS - 1 - LOGO_COLS) / 2, row = cell_y - LOGO_TOP;
    const bool inside = col >= 0 && col < LOGO_COLS && row >= 0 && row < LOGO_ROWS;
    return inside ? logo_pixels[row][col] : 0;
}

// A field with a golden border and the sokol logo, which has a thin outline at the top and left.
static void build_cloth(mesh_t* m) {
    const cloth_mesh_desc_t desc = { .cols = COLS, .rows = ROWS, .thickness = 0.009f };
    for (int y = 0; y < ROWS - 1; y++) {
        for (int x = 0; x < COLS - 1; x++) {
            const bool border = x == 0 || x == COLS - 2 || y == ROWS - 2;
            const uint32_t logo = logo_pixel(x, y);
            const uint32_t color = logo ? logo : (border ? GOLD : FIELD);
            // the outline is in the cells next to the logo
            const bool right = !logo && logo_pixel(x + 1, y);
            const bool below = !logo && logo_pixel(x, y + 1);
            const bool corner = !logo && (right || below || logo_pixel(x + 1, y + 1));
            const float x0 = (float)x, x1 = x0 + 1.0f, y0 = (float)y, y1 = y0 + 1.0f;
            if (!corner) {
                cloth_quad_build(m, &desc, (cloth_quad_t){ x0, y0, x1, y1, color });
                continue;
            }
            const float xm = x1 - LOGO_OUTLINE, ym = y1 - LOGO_OUTLINE;
            cloth_quad_build(m, &desc, (cloth_quad_t){ x0, y0, xm, ym, color });
            cloth_quad_build(m, &desc, (cloth_quad_t){ xm, y0, x1, ym, right ? DARK : color });
            cloth_quad_build(m, &desc, (cloth_quad_t){ x0, ym, xm, y1, below ? DARK : color });
            cloth_quad_build(m, &desc, (cloth_quad_t){ xm, ym, x1, y1, DARK });
        }
    }
    const uint32_t field = mesh_pack_color(FIELD);
    for (int i = 0; i < m->num_verts; i++) {
        m->verts[i].normal[3] = m->verts[i].color == field ? 127 : 0;
    }
}

//=== setup ===================================================================
static void init_pipelines(void) {
    const sg_backend backend = sg_query_backend();
    const sg_vertex_buffer_layout_state inst_layout = {
        .stride = sizeof(instance_t),
        .step_func = SG_VERTEXSTEP_PER_INSTANCE,
    };
    const sg_vertex_attr_state attr_inst = { .buffer_index = 1, .format = SG_VERTEXFORMAT_FLOAT4 };
    state.pips[STAGE_SHADOW] = render_make_pipeline(STAGE_SHADOW, &(sg_pipeline_desc){
        .shader = sg_make_shader(banner_shadow_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_banner_shadow_pos] = render_attr_pos,
                [ATTR_banner_shadow_inst] = attr_inst,
            },
        },
        .label = "banner-shadow-pipeline",
    });
    state.pips[STAGE_TOON] = render_make_pipeline(STAGE_TOON, &(sg_pipeline_desc){
        .shader = sg_make_shader(banner_toon_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_banner_toon_pos] = render_attr_pos,
                [ATTR_banner_toon_skin] = render_attr_skin,
                [ATTR_banner_toon_inst] = attr_inst,
                [ATTR_banner_toon_normal] = render_attr_normal,
                [ATTR_banner_toon_color0] = render_attr_color,
            },
        },
        .label = "banner-toon-pipeline",
    });
    state.pips[STAGE_OUTLINE] = render_make_pipeline(STAGE_OUTLINE, &(sg_pipeline_desc){
        .shader = sg_make_shader(banner_outline_shader_desc(backend)),
        .layout = {
            .buffers[1] = inst_layout,
            .attrs = {
                [ATTR_banner_outline_pos] = render_attr_pos,
                [ATTR_banner_outline_skin] = render_attr_skin,
                [ATTR_banner_outline_inst] = attr_inst,
                [ATTR_banner_outline_onormal] = render_attr_onormal,
                [ATTR_banner_outline_color0] = render_attr_color,
            },
        },
        .label = "banner-outline-pipeline",
    });
}

static void init_instances(void) {
    static const uint32_t tints[] = { 0xC93A2B, 0x2B62C9, 0x2E9A4B };
    instance_t instances[NUM_BANNERS];
    for (int i = 0; i < NUM_BANNERS; i++) {
        const vec3_t tint = srgb_to_linear(tints[i % COUNTOF(tints)]);
        instances[i] = (instance_t){ .index = (float)i, .tint = { tint.x, tint.y, tint.z } };
    }
    state.instances = sg_make_buffer(&(sg_buffer_desc){ .data = SG_RANGE(instances), .label = "banner-instances" });
}

void banner_init(bool simple) {
    vec3_t rest[ROWS][COLS];
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            rest[r][c] = rest_pos(r, c);
        }
    }
    cloth_init(&state.cloth, &(cloth_desc_t){
        .cols = COLS,
        .rows = ROWS,
        .max_pieces = NUM_BANNERS,
        .num_capsules = 1,
        .rest = &rest[0][0],
        .wind = WIND,
        .simple = simple,
        .label = "banner",
    });
    mesh_t poles = { 0 }, cloth = { 0 };
    for (int i = 0; i < NUM_BANNERS; i++) {
        build_pole(&poles, i);
    }
    build_cloth(&cloth);
    state.poles = render_make_mesh(&(render_mesh_desc_t){
        .lods[0] = poles,
        .vertices_label = "banner-pole-vertices",
        .indices_label = "banner-pole-indices",
    });
    state.mesh = render_make_mesh(&(render_mesh_desc_t){
        .lods[0] = cloth,
        .vertices_label = "banner-vertices",
        .indices_label = "banner-indices",
    });
    state.data_smp = sg_make_sampler(&(sg_sampler_desc){ .label = "banner-sampler" });
    init_instances();
    init_pipelines();
}

//=== frame ===================================================================
void banner_update(float dt) {
    state.time += dt;
    cloth_piece_t pieces[NUM_BANNERS];
    for (int i = 0; i < NUM_BANNERS; i++) {
        const mat44_t xf = banner_transform(i);
        pieces[i] = (cloth_piece_t){
            .xf = xf,
            .time = state.time + (float)i * 1.7f,      // not all of them move the same way
            .capsules[0] = {
                .a = vec3_transform_coord(vec3(0, 0, 0), xf),
                .b = vec3_transform_coord(vec3(0, POLE_HEIGHT, 0), xf),
                .radius = POLE_RADIUS * 1.2f + 0.02f,
            },
        };
    }
    cloth_update(&state.cloth, pieces, NUM_BANNERS, dt);
}

void banner_draw(render_stage_t stage) {
    render_static_meshes(stage, &state.poles, 1);
    sg_apply_pipeline(state.pips[stage]);
    render_mesh(stage, &state.mesh, 0, &(sg_bindings){
        .vertex_buffers[1] = state.instances,
        .views[VIEW_cloth_points] = cloth_points(&state.cloth),
        // not needed when the points are in a storage buffer
        #if defined(SMP_data_smp)
        .samplers[SMP_data_smp] = state.data_smp,
        #endif
    }, NUM_BANNERS);
}
