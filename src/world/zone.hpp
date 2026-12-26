// src/world/zone.hpp
//
// Zone container tying together Lot bounds, TerrainGrid, SpatialIndex, and
// active Sim/Object memberships mirroring _zone.

#pragma once

#include "world/lot.hpp"
#include "world/spatial.hpp"

#include <cstdint>
#include <unordered_set>

namespace opents4::world {

class Zone {
public:
    Zone(uint64_t zone_id, uint64_t lot_id, int32_t width_tiles, int32_t depth_tiles);

    [[nodiscard]] uint64_t zone_id() const noexcept { return zone_id_; }
    [[nodiscard]] Lot& lot() noexcept { return lot_; }
    [[nodiscard]] const Lot& lot() const noexcept { return lot_; }
    [[nodiscard]] TerrainGrid& terrain() noexcept { return terrain_; }
    [[nodiscard]] const TerrainGrid& terrain() const noexcept { return terrain_; }
    [[nodiscard]] SpatialIndex& spatial() noexcept { return spatial_; }
    [[nodiscard]] const SpatialIndex& spatial() const noexcept { return spatial_; }

    void add_sim(uint64_t sim_id);
    bool remove_sim(uint64_t sim_id);
    [[nodiscard]] bool has_sim(uint64_t sim_id) const noexcept;
    [[nodiscard]] size_t sim_count() const noexcept { return sims_.size(); }

    bool place_object(const Footprint& fp);
    bool remove_object(uint64_t object_id);
    [[nodiscard]] size_t object_count() const noexcept { return objects_.size(); }

private:
    uint64_t zone_id_ = 0;
    Lot lot_;
    TerrainGrid terrain_;
    SpatialIndex spatial_;
    std::unordered_set<uint64_t> sims_;
    std::unordered_set<uint64_t> objects_;
};

} // namespace opents4::world
