// LLM maintained
#pragma once
// Generic renderer: toon shading with dark outlines, a shadow map, fog and a sky. It doesn't know what
// is drawn: the content modules create their meshes and pipelines with the functions below.
#include "sokol_gfx.h"
#include "base/common.h"
#include "procgen/mesh.h"

typedef struct {
    vec3_t eye, right, up, fwd;
    float tan_x, tan_y;             // tan(fov/2)
    float dist;                     // distance from eye to center
    mat44_t view_proj;
} render_view_t;

typedef struct {
    render_view_t view;
    vec3_t shadow_focus;            // center of the shadow map
    float fog_offset;               // moves the fog away from the camera
} render_frame_t;

// a mesh is drawn once per stage
typedef enum {
    STAGE_SHADOW,                   // into the shadow map
    STAGE_TOON,
    STAGE_OUTLINE,                  // back faces, moved outwards
    STAGE_GROUND_SHADOW,            // flat shadow on the ground, for meshes outside of the shadow map
    NUM_STAGES,
} render_stage_t;

typedef struct {
    sg_buffer vbuf, ibuf;
    int num_indices, num_shadow_indices;
} render_mesh_t;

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
void render_shutdown(void);

// frees the mesh
render_mesh_t render_make_mesh(mesh_t mesh, const char* vertices_label, const char* indices_label);
// 'desc' only needs a shader, the vertex attributes, a label, and buffer layouts except for the mesh in slot 0
sg_pipeline render_make_pipeline(render_stage_t stage, const sg_pipeline_desc* desc);

void render_begin_frame(const render_frame_t* frame);
void render_begin_shadow_pass(void);
void render_begin_display_pass(void);
bool render_is_visible(const render_view_t* view, vec3_t center, float radius);

// Meshes which don't move, their vertices are in world space (not for STAGE_GROUND_SHADOW).
void render_static_meshes(render_stage_t stage, const render_mesh_t* meshes, int num);
void render_sky(void);

// Building blocks for other pipelines, the shaders must include common.glsl:
// draws with the current pipeline, 'bind' only needs what isn't part of the mesh or common.glsl
void render_mesh(render_stage_t stage, const render_mesh_t* mesh, const sg_bindings* bind, int num_instances);
void render_bind_shadow_map(sg_bindings* bind);
void render_apply_vs_params(void);
void render_apply_fs_params(void);
