// src/world/lot.cpp
//
// Implementation of Lot bounds and bilinear TerrainGrid sampling.

#include "world/lot.hpp"

#include <algorithm>
#include <cmath>

namespace opents4::world {

Lot::Lot(uint64_t lot_id, int32_t width_tiles, int32_t depth_tiles, core::Vec3 origin)
    : lot_id_(lot_id),
      width_tiles_(width_tiles),
      depth_tiles_(depth_tiles),
      origin_(origin) {}

core::Rect2D Lot::bounds() const noexcept {
    return core::Rect2D{
        origin_.x,
        origin_.z,
        origin_.x + static_cast<float>(width_tiles_),
        origin_.z + static_cast<float>(depth_tiles_),
    };
}

bool Lot::contains_point(const core::Vec2& p) const noexcept {
    return bounds().contains(p);
}

TerrainGrid::TerrainGrid(int32_t width, int32_t depth, float default_height)
    : width_(width > 0 ? width : 0),
      depth_(depth > 0 ? depth : 0),
      heights_(static_cast<size_t>(width_) * static_cast<size_t>(depth_), default_height) {}

void TerrainGrid::set_height(int32_t x, int32_t z, float y) {
    if (x < 0 || z < 0 || x >= width_ || z >= depth_) {
        return;
    }
    heights_[static_cast<size_t>(z) * static_cast<size_t>(width_) + static_cast<size_t>(x)] = y;
}

float TerrainGrid::get_height(int32_t x, int32_t z) const noexcept {
    if (width_ == 0 || depth_ == 0) {
        return 0.0f;
    }
    const int32_t cx = std::clamp(x, 0, width_ - 1);
    const int32_t cz = std::clamp(z, 0, depth_ - 1);
    return heights_[static_cast<size_t>(cz) * static_cast<size_t>(width_) + static_cast<size_t>(cx)];
}

float TerrainGrid::sample_height(float x, float z) const noexcept {
    if (width_ == 0 || depth_ == 0) {
        return 0.0f;
    }
    const float fx = std::clamp(x, 0.0f, static_cast<float>(width_ - 1));
    const float fz = std::clamp(z, 0.0f, static_cast<float>(depth_ - 1));

    const int32_t x0 = static_cast<int32_t>(std::floor(fx));
    const int32_t z0 = static_cast<int32_t>(std::floor(fz));
    const int32_t x1 = std::min(x0 + 1, width_ - 1);
    const int32_t z1 = std::min(z0 + 1, depth_ - 1);

    const float tx = fx - static_cast<float>(x0);
    const float tz = fz - static_cast<float>(z0);

    const float h00 = get_height(x0, z0);
    const float h10 = get_height(x1, z0);
    const float h01 = get_height(x0, z1);
    const float h11 = get_height(x1, z1);

    const float hx0 = h00 + (h10 - h00) * tx;
    const float hx1 = h01 + (h11 - h01) * tx;
    return hx0 + (hx1 - hx0) * tz;
}

} // namespace opents4::world
