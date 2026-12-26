// src/world/lot.hpp
//
// Lot bounds and heightmap terrain grid mirroring _lot and _terrain.
// Coordinates follow Sims 4's Y-up convention with 1.0 unit per build tile.

#pragma once

#include "core/math.hpp"

#include <cstdint>
#include <vector>

namespace opents4::world {

class Lot {
public:
    Lot() = default;
    Lot(uint64_t lot_id, int32_t width_tiles, int32_t depth_tiles, core::Vec3 origin = {});

    [[nodiscard]] uint64_t lot_id() const noexcept { return lot_id_; }
    [[nodiscard]] int32_t width_tiles() const noexcept { return width_tiles_; }
    [[nodiscard]] int32_t depth_tiles() const noexcept { return depth_tiles_; }
    [[nodiscard]] const core::Vec3& origin() const noexcept { return origin_; }
    [[nodiscard]] core::Rect2D bounds() const noexcept;
    [[nodiscard]] bool contains_point(const core::Vec2& p) const noexcept;

private:
    uint64_t lot_id_ = 0;
    int32_t width_tiles_ = 0;
    int32_t depth_tiles_ = 0;
    core::Vec3 origin_{};
};

class TerrainGrid {
public:
    TerrainGrid() = default;
    TerrainGrid(int32_t width, int32_t depth, float default_height = 0.0f);

    [[nodiscard]] int32_t width() const noexcept { return width_; }
    [[nodiscard]] int32_t depth() const noexcept { return depth_; }

    void set_height(int32_t x, int32_t z, float y);
    [[nodiscard]] float get_height(int32_t x, int32_t z) const noexcept;

    // Bilinearly interpolated height sample for smooth placement on slopes.
    [[nodiscard]] float sample_height(float x, float z) const noexcept;

private:
    int32_t width_ = 0;
    int32_t depth_ = 0;
    std::vector<float> heights_;
};

} // namespace opents4::world
