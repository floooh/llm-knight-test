// LLM maintained
#pragma once
// An orbit camera which follows a character.
#include "base/common.h"
#include "render/render.h"

typedef struct {
    float yaw, pitch, dist;
    vec3_t center;
    vec2_t shift, want_shift;       // where the character is on the screen, (0,0) is the center, (1,1) top right
    struct { bool active; float pitch, dist; } move;    // automatic movement
} camera_t;

// everything the renderer needs to know about the camera
void camera_orbit(camera_t* cam, float dx, float dy);
void camera_zoom(camera_t* cam, float scale, float max_dist);
// start a smooth movement, this is cancelled by camera_orbit() and camera_zoom()
void camera_move_to(camera_t* cam, float pitch, float dist);
// follow a character and update the automatic movement, the camera looks at 'height' above its feet
void camera_update(camera_t* cam, vec3_t pos, float height, float dt);
// 'time' animates the shaking
render_view_t camera_view(const camera_t* cam, float shake, float time);
// 1.0 in landscape mode, and less the narrower the window gets in portrait mode
float camera_portrait_factor(void);
