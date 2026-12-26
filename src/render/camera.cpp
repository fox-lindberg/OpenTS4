// src/render/camera.cpp
//
// Implementation of the Y-up OrbitCamera projection math.

#include "render/camera.hpp"

#include <algorithm>
#include <cmath>

namespace opents4::render {

namespace {

inline core::Vec3 normalize(const core::Vec3& v) noexcept {
    const float len = v.length();
    if (len < 1e-6f) {
        return {0.0f, 0.0f, 0.0f};
    }
    return {v.x / len, v.y / len, v.z / len};
}

inline core::Vec3 cross(const core::Vec3& a, const core::Vec3& b) noexcept {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

} // namespace

void OrbitCamera::orbit(float delta_yaw, float delta_pitch) noexcept {
    yaw += delta_yaw;
    pitch = std::clamp(pitch + delta_pitch, 0.1f, 1.48f);
}

void OrbitCamera::zoom(float delta) noexcept {
    distance = std::clamp(distance + delta, 0.5f, 80.0f);
}

core::Vec3 OrbitCamera::eye_position() const noexcept {
    const float cp = std::cos(pitch);
    return core::Vec3{
        target.x + distance * cp * std::sin(yaw),
        target.y + distance * std::sin(pitch),
        target.z + distance * cp * std::cos(yaw),
    };
}

ProjectedPoint OrbitCamera::project(
    const core::Vec3& world_pos,
    float viewport_width,
    float viewport_height
) const noexcept {
    const core::Vec3 eye = eye_position();
    const core::Vec3 forward = normalize(target - eye);
    const core::Vec3 world_up{0.0f, 1.0f, 0.0f};
    const core::Vec3 right = normalize(cross(forward, world_up));
    const core::Vec3 up = cross(right, forward);

    const core::Vec3 rel = world_pos - eye;
    const float cam_x = core::dot(rel, right);
    const float cam_y = core::dot(rel, up);
    const float cam_z = core::dot(rel, forward);

    if (cam_z <= 0.1f) {
        return ProjectedPoint{0.0f, 0.0f, cam_z, false};
    }

    const float f = 1.0f / std::tan(fov_radians * 0.5f);
    const float aspect = viewport_width / std::max(1.0f, viewport_height);
    const float ndc_x = (cam_x * f / aspect) / cam_z;
    const float ndc_y = (cam_y * f) / cam_z;

    return ProjectedPoint{
        (ndc_x * 0.5f + 0.5f) * viewport_width,
        (1.0f - (ndc_y * 0.5f + 0.5f)) * viewport_height,
        cam_z,
        true,
    };
}

} // namespace opents4::render
