// src/render/camera.hpp
//
// Lightweight Y-up orbit camera with software perspective projection helper
// shared by the SDL3 lot/path viewer and future 3D rendering backends.

#pragma once

#include "core/math.hpp"

namespace opents4::render {

struct ProjectedPoint {
    float x = 0.0f;
    float y = 0.0f;
    float depth = 0.0f;
    bool visible = false;
};

class OrbitCamera {
public:
    core::Vec3 target{5.0f, 0.0f, 5.0f};
    float yaw = 0.785398f;      // 45 deg
    float pitch = 0.55f;        // ~31 deg elevation
    float distance = 18.0f;
    float fov_radians = 0.9f;   // ~51 deg vertical FOV

    // Adjust yaw/pitch while clamping pitch to avoid gimbal flip.
    void orbit(float delta_yaw, float delta_pitch) noexcept;

    // Adjust zoom distance within sane bounds.
    void zoom(float delta) noexcept;

    // Compute world-space camera eye position.
    [[nodiscard]] core::Vec3 eye_position() const noexcept;

    // Project a 3D world point to 2D screen pixel coordinates.
    [[nodiscard]] ProjectedPoint project(
        const core::Vec3& world_pos,
        float viewport_width,
        float viewport_height
    ) const noexcept;
};

} // namespace opents4::render
