// src/core/math.cpp
//
// Out-of-line helpers for OpenTS4 math primitives.

#include "core/math.hpp"

namespace opents4::core {

Quat Quat::from_yaw(float radians) noexcept {
    const float half = radians * 0.5f;
    return Quat{0.0f, std::sin(half), 0.0f, std::cos(half)};
}

float distance(const Vec2& a, const Vec2& b) noexcept {
    return (b - a).length();
}

float distance(const Vec3& a, const Vec3& b) noexcept {
    return (b - a).length();
}

} // namespace opents4::core
