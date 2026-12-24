// LLM maintained
#pragma once
// Builds the skinned meshes of the zombie in the rest pose, with the current parameters.
#include "zombie/zombie_parts.h"

void zombie_body_build(mesh_t* m);                          // zombie_mesh.c
void zombie_head_build(mesh_t* m, head_t head);             // heads.c
void zombie_weapon_build(mesh_t* m, weapon_t weapon);       // gear.c
void zombie_back_build(mesh_t* m, back_t back);             // gear.c

// A torn piece of clothing around a limb or the body, open at the bottom. See zombie_mesh.c.
typedef struct {
    uint32_t color;
    float x;                            // of the center
    struct { float y, radius; } top, bottom;
    int teeth;                          // number of tears around the hem
    float tear;                         // their depth
    uint8_t bone;
    uint8_t bone2;                      // optional, takes over below 'joint'
    float joint;
} rag_t;
void zombie_rag_build(mesh_t* m, const rag_t* desc);
