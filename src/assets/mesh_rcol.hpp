// src/assets/mesh_rcol.hpp
//
// Clean-room decoder for Sims 4 RCOL 3D meshes (MODL / MLOD / VBUF v257 / IBUF v2).
// Extracts quantized 3D vertex positions and triangle index lists directly from
// user-owned ClientFullBuild*.package archives.

#pragma once

#include "core/math.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

constexpr uint32_t kResourceTypeModl = 0x01D10F34u;
constexpr uint32_t kResourceTypeMlod = 0x01661233u;

struct DecodedMesh {
    std::vector<core::Vec3> positions;
    std::vector<uint32_t> indices; // Triangle list (multiple of 3)
    core::Vec3 min_bounds{};
    core::Vec3 max_bounds{};
    core::Vec3 center{};
    float radius = 1.0f;
};

// Parse a single VBUF (v257, 8-byte quantized i16x4 positions) chunk.
[[nodiscard]] bool decode_vbuf_positions(
    std::span<const uint8_t> chunk,
    std::vector<core::Vec3>& out_positions,
    std::string& error
);

// Parse a single IBUF (v2, delta-encoded i16 or raw u16 indices) chunk.
[[nodiscard]] bool decode_ibuf_indices(
    std::span<const uint8_t> chunk,
    std::vector<uint32_t>& out_indices,
    std::string& error
);

// Decode the first valid VBUF + IBUF mesh pair from an uncompressed MODL/MLOD RCOL payload.
[[nodiscard]] bool decode_rcol_mesh(
    std::span<const uint8_t> rcol_data,
    DecodedMesh& out_mesh,
    std::string& error
);

} // namespace opents4::assets
