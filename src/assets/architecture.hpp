// src/assets/architecture.hpp
//
// Clean-room decoder and geometry builder for Sims 4 lot architecture segments
// (ZoneObjectData.architecture_data: floor slabs, wall segments, level elevations).
// Turns parsed wall/floor records into indexed triangle meshes ready for GpuRenderer
// (Milestone B4).

#pragma once

#include "assets/ldnb.hpp"
#include "core/math.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

struct WallSegment {
    float x0 = 0.0f;
    float z0 = 0.0f;
    float x1 = 0.0f;
    float z1 = 0.0f;
    int32_t level = 0;
    float height = 3.0f; // Standard TS4 short wall height
    float thickness = 0.16f;
};

struct FloorQuad {
    float min_x = 0.0f;
    float min_z = 0.0f;
    float max_x = 1.0f;
    float max_z = 1.0f;
    int32_t level = 0;
};

struct ArchitectureMesh {
    std::vector<core::Vec3> positions;
    std::vector<core::Vec2> uvs;
    std::vector<uint32_t> indices;
};

struct LotArchitecture {
    std::vector<WallSegment> walls;
    std::vector<FloorQuad> floors;
    int32_t min_level = 0;
    int32_t max_level = 0;
};

// Build an indexed triangle mesh for walls & floor slabs up to `max_level`.
void build_architecture_mesh(
    const LotArchitecture& arch,
    int32_t max_level,
    ArchitectureMesh& out_walls,
    ArchitectureMesh& out_floors
);

// Convert decoded LDNB v3 floor pattern cells and WallGraph edges into LotArchitecture.
void build_architecture_from_ldnb(
    const LdnbFloorDims& dims,
    const LdnbFloorPatternLayer* floor_layer,
    const LdnbWallGraph* wall_graph,
    LotArchitecture& out_arch
);

// Extract basic level/size stats from raw ZoneObjectData.architecture_data bytes.
// Full room/roof decoding expands incrementally as real lot segments are mapped.
[[nodiscard]] bool inspect_architecture_blob(
    std::span<const uint8_t> blob,
    size_t& out_byte_size,
    uint32_t& out_header_word,
    std::string& error
);

} // namespace opents4::assets
