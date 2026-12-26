// src/render/shaded_mesh.hpp
//
// Pure-C++ depth-sorted smooth-shaded triangle builder (no SDL dependency).
// Projects a 3D triangle mesh through OrbitCamera, computes smooth averaged
// vertex normals for Gouraud lighting, and emits screen-space triangles with
// per-vertex UVs, depths, and lighting ready for SoftwareZBuffer or any backend.

#pragma once

#include "core/math.hpp"
#include "render/camera.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace opents4::render {

struct ShadedTriangle {
    float x0 = 0.0f, y0 = 0.0f;
    float x1 = 0.0f, y1 = 0.0f;
    float x2 = 0.0f, y2 = 0.0f;
    float u0 = 0.0f, v0 = 0.0f;
    float u1 = 0.0f, v1 = 0.0f;
    float u2 = 0.0f, v2 = 0.0f;
    float z0 = 0.0f, z1 = 0.0f, z2 = 0.0f;
    float l0 = 1.0f, l1 = 1.0f, l2 = 1.0f; // Smooth per-vertex lighting scalars
    float depth = 0.0f;
    uint8_t r = 180;
    uint8_t g = 200;
    uint8_t b = 220;
    uint8_t a = 255;
};

struct ShadeOptions {
    core::Vec3 base_color{0.72f, 0.82f, 0.92f};
    core::Vec3 light_dir{0.55f, 0.78f, 0.30f}; // Normalized internally
    bool double_sided = true;
};

inline void build_shaded_triangles(
    const std::vector<core::Vec3>& positions,
    const std::vector<uint32_t>& indices,
    const OrbitCamera& cam,
    float viewport_width,
    float viewport_height,
    const ShadeOptions& opts,
    std::vector<ShadedTriangle>& out,
    const std::vector<core::Vec2>* uvs = nullptr,
    bool sort_back_to_front = false
) {
    out.clear();
    if (positions.empty() || indices.size() < 3) {
        return;
    }

    const float llen = opts.light_dir.length();
    const core::Vec3 ldir = (llen > 1e-6f) ? (opts.light_dir * (1.0f / llen)) : core::Vec3{0.0f, 1.0f, 0.0f};

    // Compute smooth area-weighted vertex normals by averaging adjacent face normals.
    std::vector<core::Vec3> vnormals(positions.size(), core::Vec3{0.0f, 0.0f, 0.0f});
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint32_t i0 = indices[i + 0];
        const uint32_t i1 = indices[i + 1];
        const uint32_t i2 = indices[i + 2];
        const core::Vec3 e1 = positions[i1] - positions[i0];
        const core::Vec3 e2 = positions[i2] - positions[i0];
        const core::Vec3 fn{
            e1.y * e2.z - e1.z * e2.y,
            e1.z * e2.x - e1.x * e2.z,
            e1.x * e2.y - e1.y * e2.x,
        };
        vnormals[i0] = vnormals[i0] + fn;
        vnormals[i1] = vnormals[i1] + fn;
        vnormals[i2] = vnormals[i2] + fn;
    }

    auto vertex_lit = [&](uint32_t vi) noexcept -> float {
        const auto& n = vnormals[vi];
        const float nlen = n.length();
        float ndotl = 0.5f;
        if (nlen > 1e-7f) {
            const float dot = (n.x * ldir.x + n.y * ldir.y + n.z * ldir.z) / nlen;
            ndotl = opts.double_sided ? std::fabs(dot) : std::max(0.0f, dot);
        }
        return std::min(1.0f, 0.34f + 0.66f * ndotl);
    };

    const bool has_uvs = (uvs != nullptr && uvs->size() == positions.size());
    out.reserve(indices.size() / 3);

    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint32_t i0 = indices[i + 0];
        const uint32_t i1 = indices[i + 1];
        const uint32_t i2 = indices[i + 2];

        const auto p0 = cam.project(positions[i0], viewport_width, viewport_height);
        const auto p1 = cam.project(positions[i1], viewport_width, viewport_height);
        const auto p2 = cam.project(positions[i2], viewport_width, viewport_height);
        if (!p0.visible || !p1.visible || !p2.visible) {
            continue;
        }

        const float l0 = vertex_lit(i0);
        const float l1 = vertex_lit(i1);
        const float l2 = vertex_lit(i2);
        const float lavg = (l0 + l1 + l2) * (1.0f / 3.0f);

        ShadedTriangle tri{};
        tri.x0 = p0.x; tri.y0 = p0.y;
        tri.x1 = p1.x; tri.y1 = p1.y;
        tri.x2 = p2.x; tri.y2 = p2.y;
        if (has_uvs) {
            tri.u0 = (*uvs)[i0].x; tri.v0 = (*uvs)[i0].z;
            tri.u1 = (*uvs)[i1].x; tri.v1 = (*uvs)[i1].z;
            tri.u2 = (*uvs)[i2].x; tri.v2 = (*uvs)[i2].z;
        }
        tri.z0 = p0.depth; tri.z1 = p1.depth; tri.z2 = p2.depth;
        tri.l0 = l0; tri.l1 = l1; tri.l2 = l2;
        tri.depth = (p0.depth + p1.depth + p2.depth) * (1.0f / 3.0f);
        tri.r = static_cast<uint8_t>(std::clamp(opts.base_color.x * lavg * 255.0f, 0.0f, 255.0f));
        tri.g = static_cast<uint8_t>(std::clamp(opts.base_color.y * lavg * 255.0f, 0.0f, 255.0f));
        tri.b = static_cast<uint8_t>(std::clamp(opts.base_color.z * lavg * 255.0f, 0.0f, 255.0f));
        tri.a = 255;
        out.push_back(tri);
    }

    if (sort_back_to_front) {
        std::sort(out.begin(), out.end(), [](const ShadedTriangle& a, const ShadedTriangle& b) {
            return a.depth > b.depth;
        });
    }
}

} // namespace opents4::render
