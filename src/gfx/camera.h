// DISCLAIMER: this file is LLM generated
#pragma once
// An orbit camera which follows a character.
#include "base/common.h"

#define CAMERA_HEIGHT (0.92f)       // the camera looks at this height above the feet of the character

typedef struct {
    float yaw, pitch, dist;
    vec3_t center;
    struct { bool active; float pitch, dist; } move;    // automatic movement
} camera_t;

// everything the renderer needs to know about the camera
typedef struct {
    vec3_t eye, right, up, fwd;
    float tan_x, tan_y;             // tan(fov/2)
    float dist;                     // distance from eye to center
    mat44_t view_proj;
} camera_view_t;

void camera_orbit(camera_t* cam, float dx, float dy);
void camera_zoom(camera_t* cam, float scale, float max_dist);
// start a smooth movement, this is cancelled by camera_orbit() and camera_zoom()
void camera_move_to(camera_t* cam, float pitch, float dist);
// follow a character and update the automatic movement
void camera_update(camera_t* cam, vec3_t pos, float dt);
// 'time' animates the shaking
camera_view_t camera_view(const camera_t* cam, float shake, float time);
// 1.0 in landscape mode, and less the narrower the window gets in portrait mode
float camera_portrait_factor(void);
