// LLM maintained
#pragma once
// Generic renderer: toon shading with dark outlines, a shadow map, fog and a sky. It doesn't know what
// is drawn: the content modules create their meshes and pipelines with the functions below.
#include "sokol_gfx.h"
#include "base/common.h"
#include "base/params.h"
#include "procgen/mesh.h"

typedef struct {
    float light_yaw, light_pitch;   // in degrees
    vec3_t light_color, shadow_color;
    float shadow_softness;          // in pixels of the shadow map
    float shading_softness;         // of the edge between the lit and the dark side
    float highlights, reflections, rim_light;
    float outline_width;            // relative to the distance, in 1/1000
    vec3_t outline_color;           // multiplied with the color of the mesh
    float fog_start, fog_end, fog_density;
    vec3_t horizon, zenith;
} render_params_t;

typedef struct {
    vec3_t eye, right, up, fwd;
    float tan_x, tan_y;             // tan(fov/2)
    vec2_t shift;                   // moves the image, 1 is half of its size (already in view_proj)
    float dist;                     // distance from eye to center
    mat44_t view_proj;
} render_view_t;

typedef struct {
    render_view_t view;
    vec3_t shadow_center;           // area which is covered by the shadow map
    float shadow_radius;
    float fog_offset;               // moves the fog away from the camera
} render_frame_t;

// a mesh is drawn once per stage
typedef enum {
    STAGE_SHADOW,                   // into the shadow map
    STAGE_TOON,
    STAGE_OUTLINE,                  // back faces, moved outwards
    NUM_STAGES,
} render_stage_t;

// all levels of detail are in the same buffers
typedef struct {
    sg_buffer vbuf, ibuf;
    struct {
        int vbuf_offset;            // in bytes, the indices of each level start at 0
        int first_index;
        int num_indices, num_shadow_indices;
    } lods[NUM_LODS];
} render_mesh_t;

typedef struct {
    mesh_t lods[NUM_LODS];          // only the first one is needed
    const char* vertices_label;
    const char* indices_label;
} render_mesh_desc_t;

// vertex attributes of vertex_t, each shader only uses some of them
static const sg_vertex_attr_state render_attr_pos = {
    .offset = offsetof(vertex_t, pos),
    .format = SG_VERTEXFORMAT_FLOAT3,
};
static const sg_vertex_attr_state render_attr_normal = {
    .offset = offsetof(vertex_t, normal),
    .format = SG_VERTEXFORMAT_BYTE4N,
};
static const sg_vertex_attr_state render_attr_onormal = {
    .offset = offsetof(vertex_t, outline),
    .format = SG_VERTEXFORMAT_BYTE4N,
};
static const sg_vertex_attr_state render_attr_color = {
    .offset = offsetof(vertex_t, color),
    .format = SG_VERTEXFORMAT_UBYTE4N,
};
static const sg_vertex_attr_state render_attr_skin = {
    .offset = offsetof(vertex_t, skin),
    .format = SG_VERTEXFORMAT_UBYTE4,
};

void render_init(void);

extern const params_desc_t render_params_desc;
const render_params_t* render_params(void);
void render_set_params(const render_params_t* params);

// Frees the meshes in the desc. If all of them are empty, no buffers are created.
render_mesh_t render_make_mesh(const render_mesh_desc_t* desc);
void render_destroy_mesh(render_mesh_t* mesh);
// 'desc' only needs a shader, the vertex attributes, a label, and buffer layouts except for the mesh in slot 0
sg_pipeline render_make_pipeline(render_stage_t stage, const sg_pipeline_desc* desc);

void render_begin_frame(const render_frame_t* frame);
void render_begin_shadow_pass(void);
// 'clear' is needed if the sky isn't drawn
void render_begin_display_pass(bool clear);
bool render_is_visible(const render_view_t* view, vec3_t center, float radius);

// Meshes which don't move, their vertices are in world space.
void render_static_meshes(render_stage_t stage, const render_mesh_t* meshes, int num);
void render_sky(void);

// Building blocks for other pipelines, the shaders must include common.glsl:
// draws with the current pipeline, 'bind' only needs what isn't part of the mesh or common.glsl
void render_mesh(
    render_stage_t stage, const render_mesh_t* mesh, int lod, const sg_bindings* bind, int num_instances
);
// the same with sg_draw_indirect(), 'args' must contain the index range of the level of detail
void render_mesh_indirect(
    render_stage_t stage, const render_mesh_t* mesh, int lod, const sg_bindings* bind, sg_buffer args, int args_offset
);
void render_bind_shadow_map(sg_bindings* bind);
void render_apply_vs_params(void);
void render_apply_fs_params(void);
