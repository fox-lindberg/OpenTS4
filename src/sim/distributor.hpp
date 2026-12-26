// src/sim/distributor.hpp
//
// Clean-room Distributor bridging simulation entities on a Zone to the client
// over OmegaBus using protobuf wire-format messages.

#pragma once

#include "core/math.hpp"
#include "protocol/omega_bus.hpp"
#include "world/zone.hpp"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace opents4::sim {

// Message ID emitted over OmegaBus whenever a Sim or object moves.
// Field 1: varint entity_id
// Field 2: fixed32 x (IEEE 754 float bits)
// Field 3: fixed32 y (IEEE 754 float bits)
// Field 4: fixed32 z (IEEE 754 float bits)
constexpr uint32_t kMsgEntityTransformUpdate = 1001;

struct SimEntity {
    uint64_t entity_id = 0;
    core::Vec3 position{};
    float move_speed = 2.5f; // tiles per simulated second
    std::vector<world::GridCell> path;
    size_t path_index = 0;
};

class Distributor {
public:
    Distributor(world::Zone& zone, protocol::OmegaBus& omega);

    // Spawn or reset a Sim entity at tile cell `start`.
    void spawn_sim(uint64_t sim_id, world::GridCell start);

    // Compute an A* path across the zone's SpatialIndex and queue movement.
    // Returns true if a valid path was found.
    bool command_move_to(uint64_t sim_id, world::GridCell goal);

    // Advance all active entities by `sim_dt` seconds and emit transform updates on OmegaBus.
    void tick(float sim_dt);

    [[nodiscard]] const SimEntity* find_sim(uint64_t sim_id) const noexcept;
    [[nodiscard]] const std::unordered_map<uint64_t, SimEntity>& entities() const noexcept {
        return entities_;
    }

private:
    void emit_transform(const SimEntity& ent);

    world::Zone& zone_;
    protocol::OmegaBus& omega_;
    std::unordered_map<uint64_t, SimEntity> entities_;
};

} // namespace opents4::sim
