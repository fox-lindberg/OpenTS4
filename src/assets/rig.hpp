// src/assets/rig.hpp
//
// Clean-room parser for Sims 4 RIG (0x8EAF13DE) v4 skeleton hierarchy resources.
// Decodes bone transforms (position, quaternion rotation, scale), names, FNV-32
// bone hashes, and parent indices for Sim bodies and animated objects (Milestone B6).

#pragma once

#include "core/math.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

constexpr uint32_t kResourceTypeRig = 0x8EAF13DEu;

struct RigBone {
    float pos[3] = {0.0f, 0.0f, 0.0f};
    float rot[4] = {0.0f, 0.0f, 0.0f, 1.0f}; // x, y, z, w
    float scale[3] = {1.0f, 1.0f, 1.0f};
    std::string name;
    int32_t parent_index = -1;
    uint32_t name_hash = 0;
    uint32_t flags = 0;
};

struct DecodedRig {
    uint32_t major_version = 0;
    uint32_t minor_version = 0;
    std::string skeleton_name;
    std::vector<RigBone> bones;
};

// Parse a binary RIG v4 resource into a flat parent-indexed bone hierarchy.
[[nodiscard]] bool decode_rig(
    std::span<const uint8_t> data,
    DecodedRig& out,
    std::string& error
);

} // namespace opents4::assets
