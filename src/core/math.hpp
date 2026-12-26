// src/core/math.hpp
//
// Shared 2D/3D math and geometry primitives mirroring _math and _geometry.
// Uses Sims 4's Y-up convention (X/Z horizontal plane, Y vertical height).

#pragma once

#include <cmath>
#include <cstdint>

namespace opents4::core {

struct Vec2 {
    float x = 0.0f;
    float z = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float z_) : x(x_), z(z_) {}

    constexpr Vec2 operator+(const Vec2& o) const noexcept { return {x + o.x, z + o.z}; }
    constexpr Vec2 operator-(const Vec2& o) const noexcept { return {x - o.x, z - o.z}; }
    constexpr Vec2 operator*(float s) const noexcept { return {x * s, z * s}; }

    [[nodiscard]] float length_sq() const noexcept { return x * x + z * z; }
    [[nodiscard]] float length() const noexcept { return std::sqrt(length_sq()); }
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    constexpr Vec3 operator+(const Vec3& o) const noexcept { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const noexcept { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(float s) const noexcept { return {x * s, y * s, z * s}; }

    [[nodiscard]] float length_sq() const noexcept { return x * x + y * y + z * z; }
    [[nodiscard]] float length() const noexcept { return std::sqrt(length_sq()); }
    [[nodiscard]] Vec2 xz() const noexcept { return {x, z}; }
};

struct Quat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;

    [[nodiscard]] static Quat from_yaw(float radians) noexcept;
};

struct Transform {
    Vec3 translation{};
    Quat orientation{};
};

// 2D axis-aligned rectangle on the horizontal X/Z plane.
struct Rect2D {
    float min_x = 0.0f;
    float min_z = 0.0f;
    float max_x = 0.0f;
    float max_z = 0.0f;

    [[nodiscard]] bool contains(const Vec2& p) const noexcept {
        return p.x >= min_x && p.x <= max_x && p.z >= min_z && p.z <= max_z;
    }

    // Strict interior overlap check (touching edges do not collide).
    [[nodiscard]] bool overlaps(const Rect2D& o) const noexcept {
        return min_x < o.max_x && max_x > o.min_x &&
               min_z < o.max_z && max_z > o.min_z;
    }

    [[nodiscard]] float width() const noexcept { return max_x - min_x; }
    [[nodiscard]] float depth() const noexcept { return max_z - min_z; }
};

// Dot product helpers.
[[nodiscard]] constexpr float dot(const Vec2& a, const Vec2& b) noexcept {
    return a.x * b.x + a.z * b.z;
}

[[nodiscard]] constexpr float dot(const Vec3& a, const Vec3& b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] float distance(const Vec2& a, const Vec2& b) noexcept;
[[nodiscard]] float distance(const Vec3& a, const Vec3& b) noexcept;

} // namespace opents4::core
