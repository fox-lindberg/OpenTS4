// src/assets/geom.hpp
//
// Clean-room parser for Sims 4 CAS GEOM (0x015A1849) RCOL body/clothing/hair meshes.
// Extracts vertex positions, normals, UVs, bone indices/weights, and triangle indices
// directly from user-owned ClientFullBuild*.package archives (Milestone B6).

#pragma once

#include "core/hash.hpp"
#include "core/math.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

constexpr uint32_t kResourceTypeGeom = 0x015A1849u;

struct GeomBoneAssignment {
    uint8_t index[4] = {0, 0, 0, 0};
    uint8_t weight[4] = {255, 0, 0, 0};
};

struct DecodedGeom {
    uint32_t version = 0;
    std::vector<core::Vec3> positions;
    std::vector<core::Vec3> normals;
    std::vector<core::Vec2> uvs;
    std::vector<GeomBoneAssignment> bones;
    std::vector<uint32_t> indices;
    std::vector<uint32_t> bone_hashes;
    std::vector<core::TgiKey> tgi_refs;
};

// Parse a GEOM chunk (raw bytes starting at the 'GEOM' tag).
[[nodiscard]] bool decode_geom_chunk(
    std::span<const uint8_t> chunk,
    const std::vector<core::TgiKey>& external_refs,
    DecodedGeom& out,
    std::string& error
);

// Convenience wrapper: parse a full RCOL container and decode its first GEOM chunk.
[[nodiscard]] bool decode_rcol_geom(
    std::span<const uint8_t> rcol_data,
    DecodedGeom& out,
    std::string& error
);

} // namespace opents4::assets
