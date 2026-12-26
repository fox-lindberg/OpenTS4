// src/assets/mesh_rcol.hpp
//
// Clean-room decoder for Sims 4 RCOL 3D meshes (MODL / MLOD / VRTF v2 / VBUF v257 / IBUF v2).
// Uses VRTF vertex format declarations to extract accurate vertex positions (even for
// interleaved 20/24/32/36-byte strides), UVs, and triangle index lists directly from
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

struct VertexFormat {
    uint32_t stride = 8;
    int pos_offset = 0;
    uint8_t pos_type = 7;     // 7 = Short4N (i16x4), 2 = Float3
    int normal_offset = -1;
    uint8_t normal_type = 0;  // 8 = UByte4N/Byte4N
    int uv_offset = -1;
    uint8_t uv_type = 0;      // 6 = Short2N (i16x2), 1 = Float2
};

struct DecodedMesh {
    std::vector<core::Vec3> positions;
    std::vector<core::Vec3> normals;
    std::vector<core::Vec2> uvs;
    std::vector<uint32_t> indices; // Triangle list (multiple of 3)
    uint32_t stride = 8;
    uint32_t geo_state_hash = 0;   // Geometry state hash from MLOD (0 = default/always visible)
    int matd_chunk_index = -1;     // Nearest MATD chunk index inside the parent RCOL (-1 if none)
    core::Vec3 min_bounds{};
    core::Vec3 max_bounds{};
    core::Vec3 center{};
    float radius = 1.0f;
};

// Decode ALL valid VRTF/VBUF/IBUF submeshes from a MODL/MLOD RCOL payload, each
// paired with its closest MATD chunk index so multi-material objects (plate + food,
// archway stone + wood, cottage brick + roof + ivy) render every part with its own texture.
[[nodiscard]] bool decode_rcol_submeshes(
    std::span<const uint8_t> rcol_data,
    std::vector<DecodedMesh>& out_submeshes,
    std::string& error
);

// Parse a VRTF (vertex format declaration) chunk to get vertex stride, position offset, and UV offset.
[[nodiscard]] bool decode_vrtf(
    std::span<const uint8_t> chunk,
    VertexFormat& out_fmt,
    std::string& error
);

// Parse a VBUF chunk using the given VertexFormat (supports 8-byte quantized and interleaved strides).
[[nodiscard]] bool decode_vbuf_with_format(
    std::span<const uint8_t> chunk,
    const VertexFormat& fmt,
    std::vector<core::Vec3>& out_positions,
    std::vector<core::Vec2>& out_uvs,
    std::string& error
);

// Legacy helper: parse an 8-byte quantized i16x4 VBUF chunk.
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

// Decode the highest-detail valid VRTF/VBUF/IBUF mesh pair from a MODL/MLOD RCOL payload.
[[nodiscard]] bool decode_rcol_mesh(
    std::span<const uint8_t> rcol_data,
    DecodedMesh& out_mesh,
    std::string& error
);

} // namespace opents4::assets
