// src/sim/distributor.cpp
//
// Implementation of the Distributor -> OmegaBus simulation sync loop.

#include "sim/distributor.hpp"
#include "protocol/proto_wire.hpp"

#include <cmath>
#include <cstring>

namespace opents4::sim {

namespace {

inline uint32_t float_to_bits(float v) noexcept {
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    return bits;
}

inline core::Vec3 cell_to_world(const world::Zone& zone, world::GridCell c) noexcept {
    const float wx = static_cast<float>(c.x) + 0.5f;
    const float wz = static_cast<float>(c.z) + 0.5f;
    return core::Vec3{wx, zone.terrain().sample_height(wx, wz), wz};
}

} // namespace

Distributor::Distributor(world::Zone& zone, protocol::OmegaBus& omega)
    : zone_(zone), omega_(omega) {}

void Distributor::spawn_sim(uint64_t sim_id, world::GridCell start) {
    zone_.add_sim(sim_id);
    SimEntity ent;
    ent.entity_id = sim_id;
    ent.position = cell_to_world(zone_, start);
    entities_[sim_id] = ent;
    emit_transform(entities_[sim_id]);
}

bool Distributor::command_move_to(uint64_t sim_id, world::GridCell goal) {
    const auto it = entities_.find(sim_id);
    if (it == entities_.end()) {
        return false;
    }
    const world::GridCell start{
        static_cast<int32_t>(std::floor(it->second.position.x)),
        static_cast<int32_t>(std::floor(it->second.position.z)),
    };
    auto path = world::find_path(zone_.spatial(), start, goal);
    if (path.empty()) {
        return false;
    }
    it->second.path = std::move(path);
    it->second.path_index = 1; // skip current cell when moving
    return true;
}

void Distributor::tick(float sim_dt) {
    if (sim_dt <= 0.0f) {
        return;
    }

    for (auto& [_, ent] : entities_) {
        if (ent.path.empty() || ent.path_index >= ent.path.size()) {
            continue;
        }

        float remaining = ent.move_speed * sim_dt;
        while (remaining > 0.0f && ent.path_index < ent.path.size()) {
            const core::Vec3 target = cell_to_world(zone_, ent.path[ent.path_index]);
            const float dx = target.x - ent.position.x;
            const float dz = target.z - ent.position.z;
            const float dist = std::sqrt(dx * dx + dz * dz);

            if (dist <= remaining || dist < 1e-4f) {
                ent.position = target;
                remaining -= dist;
                ++ent.path_index;
            } else {
                const float inv = remaining / dist;
                ent.position.x += dx * inv;
                ent.position.z += dz * inv;
                ent.position.y = zone_.terrain().sample_height(ent.position.x, ent.position.z);
                remaining = 0.0f;
            }
        }

        emit_transform(ent);
    }
}

const SimEntity* Distributor::find_sim(uint64_t sim_id) const noexcept {
    const auto it = entities_.find(sim_id);
    if (it == entities_.end()) {
        return nullptr;
    }
    return &it->second;
}

void Distributor::emit_transform(const SimEntity& ent) {
    protocol::ProtoWriter writer;
    writer.write_varint_field(1, ent.entity_id);
    writer.write_fixed32_field(2, float_to_bits(ent.position.x));
    writer.write_fixed32_field(3, float_to_bits(ent.position.y));
    writer.write_fixed32_field(4, float_to_bits(ent.position.z));
    omega_.send(zone_.zone_id(), kMsgEntityTransformUpdate, writer.take_buffer());
}

} // namespace opents4::sim
