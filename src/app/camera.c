// LLM maintained
#include "sokol_app.h"
#include "app/camera.h"

#define FOV (36.0f)
#define MIN_DIST (1.8f)

float camera_portrait_factor(void) {
    return fminf(sapp_widthf() / sapp_heightf(), 1.0f);
}

void camera_orbit(camera_t* cam, float dx, float dy) {
    cam->move.active = false;
    cam->yaw -= dx * 0.005f;
    cam->pitch = vm_clamp(cam->pitch + dy * 0.005f, 0.01f, 1.4f);
}

void camera_zoom(camera_t* cam, float scale, float max_dist) {
    cam->move.active = false;
    cam->dist = vm_clamp(cam->dist * scale, MIN_DIST, max_dist);
}

void camera_move_to(camera_t* cam, float pitch, float dist) {
    cam->move.active = true;
    cam->move.pitch = pitch;
    cam->move.dist = dist;
}

void camera_update(camera_t* cam, vec3_t pos, float height, float dt) {
    const vec3_t target = vm_add(pos, vec3(0, height - pos.y * 0.6f, 0));
    // there's less room for trailing behind in portrait mode
    cam->center = vm_lerp(cam->center, target, dampf(5.0f * powf(camera_portrait_factor(), -1.5f), dt));
    cam->shift = vm_lerp(cam->shift, cam->want_shift, dampf(6.0f, dt));
    if (cam->move.active) {
        const float f = dampf(3.0f, dt);
        cam->pitch = vm_lerp(cam->pitch, cam->move.pitch, f);
        cam->dist = vm_lerp(cam->dist, cam->move.dist, f);
        if (fabsf(cam->dist - cam->move.dist) < 0.005f) {
            cam->move.active = false;
        }
    }
}

render_view_t camera_view(const camera_t* cam, float shake, float time) {
    const float aspect = sapp_widthf() / sapp_heightf();
    const float tan_fov = tanf(vm_radians(FOV) * 0.5f);
    const float amp = shake * 0.05f;
    const vec3_t center = vm_add(
        cam->center,
        vec3(amp * sinf(time * 71.0f), amp * sinf(time * 83.0f), amp * sinf(time * 67.0f))
    );
    const vec3_t back = vec3(sinf(cam->yaw) * cosf(cam->pitch), sinf(cam->pitch), cosf(cam->yaw) * cosf(cam->pitch));
    // move the camera back in portrait mode, otherwise the character doesn't fit into the frame
    const float dist = cam->dist * powf(camera_portrait_factor(), -0.7f);
    const vec3_t eye = mad3(center, back, dist);
    const vec3_t right = vm_normalize(vm_cross(vec3(0, 1, 0), back));
    const mat44_t view = mat44_look_at_rh(eye, center, vec3(0, 1, 0));
    const mat44_t proj = mat44_perspective_fov_rh(vm_radians(FOV), aspect, 0.1f, 250.0f);
    const mat44_t shift = mat44_translation(cam->shift.x, cam->shift.y, 0);
    return (render_view_t){
        .eye = eye,
        .right = right,
        .up = vm_cross(back, right),
        .fwd = vm_mul(back, -1.0f),
        .tan_x = tan_fov * aspect,
        .tan_y = tan_fov,
        .shift = cam->shift,
        .dist = dist,
        .view_proj = vm_mul(vm_mul(view, proj), shift),
    };
}
