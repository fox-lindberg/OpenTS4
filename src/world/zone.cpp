// src/world/zone.cpp
//
// Implementation of the Zone container lifecycle.

#include "world/zone.hpp"

namespace opents4::world {

Zone::Zone(uint64_t zone_id, uint64_t lot_id, int32_t width_tiles, int32_t depth_tiles)
    : zone_id_(zone_id),
      lot_(lot_id, width_tiles, depth_tiles),
      terrain_(width_tiles + 1, depth_tiles + 1, 0.0f),
      spatial_(width_tiles, depth_tiles) {}

void Zone::add_sim(uint64_t sim_id) {
    sims_.insert(sim_id);
}

bool Zone::remove_sim(uint64_t sim_id) {
    return sims_.erase(sim_id) > 0;
}

bool Zone::has_sim(uint64_t sim_id) const noexcept {
    return sims_.count(sim_id) > 0;
}

bool Zone::place_object(const Footprint& fp) {
    if (!spatial_.place(fp)) {
        return false;
    }
    objects_.insert(fp.object_id);
    return true;
}

bool Zone::remove_object(uint64_t object_id) {
    spatial_.remove(object_id);
    return objects_.erase(object_id) > 0;
}

} // namespace opents4::world
