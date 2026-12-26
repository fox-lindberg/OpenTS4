// src/assets/architecture.cpp
//
// Implementation of the clean-room lot architecture mesh builder (Milestone B4).

#include "assets/architecture.hpp"

#include <algorithm>
#include <cmath>

namespace opents4::assets {

namespace {

constexpr float kFloorHeightMeters = 3.0f;

void append_quad(
    ArchitectureMesh& mesh,
    const core::Vec3& a,
    const core::Vec3& b,
    const core::Vec3& c,
    const core::Vec3& d,
    float u_scale = 1.0f,
    float v_scale = 1.0f
) {
    const uint32_t base = static_cast<uint32_t>(mesh.positions.size());
    mesh.positions.push_back(a);
    mesh.positions.push_back(b);
    mesh.positions.push_back(c);
    mesh.positions.push_back(d);
    mesh.uvs.push_back({0.0f, 0.0f});
    mesh.uvs.push_back({u_scale, 0.0f});
    mesh.uvs.push_back({u_scale, v_scale});
    mesh.uvs.push_back({0.0f, v_scale});
    mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
}

void append_wall_box(ArchitectureMesh& out, const WallSegment& w) {
    const float dx = w.x1 - w.x0;
    const float dz = w.z1 - w.z0;
    const float len = std::sqrt(dx * dx + dz * dz);
    if (len < 1e-4f) return;

    const float nx = (-dz / len) * (w.thickness * 0.5f);
    const float nz = (dx / len) * (w.thickness * 0.5f);
    const float y0 = static_cast<float>(w.level) * kFloorHeightMeters;
    const float y1 = y0 + w.height;

    const core::Vec3 a0{w.x0 + nx, y0, w.z0 + nz};
    const core::Vec3 b0{w.x1 + nx, y0, w.z1 + nz};
    const core::Vec3 c0{w.x1 - nx, y0, w.z1 - nz};
    const core::Vec3 d0{w.x0 - nx, y0, w.z0 - nz};

    const core::Vec3 a1{a0.x, y1, a0.z};
    const core::Vec3 b1{b0.x, y1, b0.z};
    const core::Vec3 c1{c0.x, y1, c0.z};
    const core::Vec3 d1{d0.x, y1, d0.z};

    append_quad(out, a0, b0, b1, a1, len, w.height); // front
    append_quad(out, c0, d0, d1, c1, len, w.height); // back
    append_quad(out, a1, b1, c1, d1, len, w.thickness); // top cap
    append_quad(out, d0, a0, a1, d1, w.thickness, w.height); // left cap
    append_quad(out, b0, c0, c1, b1, w.thickness, w.height); // right cap
}

} // namespace

void build_architecture_mesh(
    const LotArchitecture& arch,
    int32_t max_level,
    ArchitectureMesh& out_walls,
    ArchitectureMesh& out_floors
) {
    out_walls = {};
    out_floors = {};

    for (const auto& w : arch.walls) {
        if (w.level > max_level) continue;
        append_wall_box(out_walls, w);
    }

    for (const auto& f : arch.floors) {
        if (f.level > max_level) continue;
        const float y = static_cast<float>(f.level) * kFloorHeightMeters;
        const float sx = std::max(0.01f, f.max_x - f.min_x);
        const float sz = std::max(0.01f, f.max_z - f.min_z);
        append_quad(
            out_floors,
            {f.min_x, y, f.min_z},
            {f.max_x, y, f.min_z},
            {f.max_x, y, f.max_z},
            {f.min_x, y, f.max_z},
            sx, sz);
    }
}

bool inspect_architecture_blob(
    std::span<const uint8_t> blob,
    size_t& out_byte_size,
    uint32_t& out_header_word,
    std::string& error
) {
    out_byte_size = blob.size();
    out_header_word = 0;
    if (blob.size() < 4) {
        error = "architecture_data blob smaller than 4 bytes";
        return false;
    }
    out_header_word = static_cast<uint32_t>(blob[0])
                    | (static_cast<uint32_t>(blob[1]) << 8)
                    | (static_cast<uint32_t>(blob[2]) << 16)
                    | (static_cast<uint32_t>(blob[3]) << 24);
    return true;
}

} // namespace opents4::assets
