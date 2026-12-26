// src/world/spatial.hpp
//
// Spatial placement, footprint collision, line-of-sight, and grid A* routing
// mirroring _footprints, _placement, _line_of_sight, and _pathing.

#pragma once

#include "core/math.hpp"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace opents4::world {

// Integer tile coordinate for grid-based routing.
struct GridCell {
    int32_t x = 0;
    int32_t z = 0;

    bool operator==(const GridCell&) const = default;
};

struct Footprint {
    uint64_t object_id = 0;
    core::Rect2D rect{};
    bool blocks_routing = true;
    bool blocks_los = true;
};

class SpatialIndex {
public:
    SpatialIndex() = default;
    SpatialIndex(int32_t width_tiles, int32_t depth_tiles);

    [[nodiscard]] int32_t width() const noexcept { return width_; }
    [[nodiscard]] int32_t depth() const noexcept { return depth_; }

    // Check whether a footprint fits within bounds and does not overlap existing footprints.
    [[nodiscard]] bool can_place(const Footprint& fp, uint64_t ignore_object_id = 0) const noexcept;

    // Insert (or replace) an object's footprint; returns false if blocked by another object.
    bool place(const Footprint& fp);

    // Remove an object's footprint by ID.
    bool remove(uint64_t object_id);

    // Query whether a tile cell is blocked for Sim routing.
    [[nodiscard]] bool is_cell_blocked(int32_t x, int32_t z) const noexcept;

    // Simple ray-march line-of-sight test across blocking footprints.
    [[nodiscard]] bool has_line_of_sight(const core::Vec2& from, const core::Vec2& to) const noexcept;

    [[nodiscard]] size_t footprint_count() const noexcept { return footprints_.size(); }

private:
    int32_t width_ = 0;
    int32_t depth_ = 0;
    std::unordered_map<uint64_t, Footprint> footprints_;
};

// 8-directional A* pathfinder with corner-cutting prevention.
// Returns the ordered cell sequence from `start` to `goal` (empty if unreachable).
[[nodiscard]] std::vector<GridCell> find_path(
    const SpatialIndex& spatial,
    GridCell start,
    GridCell goal
);

} // namespace opents4::world
