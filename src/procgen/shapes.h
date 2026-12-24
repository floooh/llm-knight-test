// LLM maintained
#pragma once
// Shapes for procedural meshes, described by structs where 0 means 'use the default'.
// All sizes are half extents.
#include "procgen/mesh.h"

// ellipsoid, or a rounded box with higher powers
typedef struct {
    style_t style;
    vec3_t pos;
    vec3_t rot;         // pitch, yaw, roll
    vec3_t size;
    float power_xz;     // seen from above (default: 2, >2 is boxy)
    float power_y;      // seen from the side (default: 2)
    int res;            // number of rows (default: 10)
    uint8_t bone;
} blob_t;

// horizontal ring around the Y axis
typedef struct {
    style_t style;
    vec3_t pos;
    float radius;
    float radius_z;     // default: same as radius
    float width, height;    // of the cross section
    float power;        // of the cross section (default: 2)
    uint8_t bone;
} hoop_t;

// body of revolution around the Y axis
typedef struct { float y, rx, rz, z; } lathe_row_t;     // height, radius, z offset
typedef struct {
    style_t style;
    vec3_t pos;
    const lathe_row_t* rows;
    int num_rows;
    bool straight;      // straight lines between the rows instead of a smooth curve
    int segs;           // default: 32
    float power;        // seen from above (default: 2)
    uint8_t bone;
} lathe_t;

// A round surface around the Y axis (for example a helmet), defined by its radius over the height.
// Angle 0 is the front (+Z), positive angles are towards +X.
typedef struct {
    const knot_t* knots;
    int num;
} profile_t;

// flat patch on a profile, a superellipse in (angle, height) space
typedef struct {
    style_t style;
    const profile_t* profile;
    float angle, y;
    float half_angle, half_height;
    float power;        // default: 2
    float offset;       // distance from the surface
    float dome;         // additional distance in the center
    uint8_t bone;
} patch_t;

// round frame along the border of a patch
typedef struct {
    style_t style;
    const profile_t* profile;
    float angle, y;
    float half_angle, half_height;
    float power;        // default: 2
    float offset;       // distance from the surface
    float radius;       // thickness of the frame
    uint8_t bone;
} patch_frame_t;

// horizontal or vertical strip on a profile, wider at the ends
typedef struct {
    style_t style;
    const profile_t* profile;
    bool vertical;
    float angle;        // only for vertical strips
    float y;            // only for horizontal strips
    float from, to;     // height for vertical strips, angle for horizontal strips
    float width;
    float flare;        // additional width at the ends
    float height;       // above the surface
    uint8_t bone;
} strip_t;

// A thin plate which is bent around the Y axis, for example a part of layered armour. The angles are
// the same as for a profile.
typedef struct {
    style_t style;
    vec3_t pos;
    float from, to;     // angles
    struct { float radius, y; } top, bottom;
    float scale_z;      // for elliptic plates (default: 1)
    float thickness;    // default: 0.008
    int res;            // number of rows (default: 16)
    uint8_t bone;
    uint8_t bone2;      // optional second bone with a weight at the top and bottom
    float weight_top, weight_bottom;
} band_t;

// straight and closed at both ends
typedef struct {
    style_t style;
    vec3_t from, to;
    float radius;
    float radius_to;    // default: same as radius
    uint8_t bone;
} rod_t;

void shape_blob(mesh_t* m, const blob_t* desc);
void shape_hoop(mesh_t* m, const hoop_t* desc);
void shape_lathe(mesh_t* m, const lathe_t* desc);
void shape_patch(mesh_t* m, const patch_t* desc);
void shape_patch_frame(mesh_t* m, const patch_frame_t* desc);
void shape_strip(mesh_t* m, const strip_t* desc);
void shape_band(mesh_t* m, const band_t* desc);
void shape_rod(mesh_t* m, const rod_t* desc);

float profile_radius(const profile_t* p, float y);
vec3_t profile_point(const profile_t* p, float angle, float y, float offset);

// horizontal ring for mesh_tube()
ring_t ring_xz(vec3_t center, float rx, float rz, uint8_t bone);
