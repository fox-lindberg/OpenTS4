// src/render/shaded_mesh.hpp
//
// Pure-C++ depth-sorted flat-shading triangle builder (no SDL dependency).
// Projects a 3D triangle mesh through OrbitCamera, applies a directional key
// light + cool hemisphere ambient fill, and returns back-to-front sorted
// screen-space triangles ready for SDL_RenderGeometry or any 2D/3D backend.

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
    const std::vector<core::Vec2>* uvs = nullptr
) {
    out.clear();
    if (positions.empty() || indices.size() < 3) {
        return;
    }

    const float llen = opts.light_dir.length();
    const core::Vec3 ldir = (llen > 1e-6f) ? (opts.light_dir * (1.0f / llen)) : core::Vec3{0.0f, 1.0f, 0.0f};

    out.reserve(indices.size() / 3);
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const auto& v0 = positions[indices[i + 0]];
        const auto& v1 = positions[indices[i + 1]];
        const auto& v2 = positions[indices[i + 2]];

        const auto p0 = cam.project(v0, viewport_width, viewport_height);
        const auto p1 = cam.project(v1, viewport_width, viewport_height);
        const auto p2 = cam.project(v2, viewport_width, viewport_height);
        if (!p0.visible || !p1.visible || !p2.visible) {
            continue;
        }

        // Compute world-space face normal for flat lighting.
        const core::Vec3 e1 = v1 - v0;
        const core::Vec3 e2 = v2 - v0;
        const core::Vec3 n{
            e1.y * e2.z - e1.z * e2.y,
            e1.z * e2.x - e1.x * e2.z,
            e1.x * e2.y - e1.y * e2.x,
        };
        const float nlen = n.length();
        float ndotl = 0.5f;
        if (nlen > 1e-7f) {
            const float inv = 1.0f / nlen;
            const float dot = (n.x * ldir.x + n.y * ldir.y + n.z * ldir.z) * inv;
            ndotl = opts.double_sided ? std::fabs(dot) : std::max(0.0f, dot);
        }

        // Soft key light + subtle hemisphere ambient floor so dark faces stay readable.
        const float lit = std::min(1.0f, 0.28f + 0.72f * ndotl);
        ShadedTriangle tri{};
        tri.x0 = p0.x; tri.y0 = p0.y;
        tri.x1 = p1.x; tri.y1 = p1.y;
        tri.x2 = p2.x; tri.y2 = p2.y;
        if (uvs && uvs->size() == positions.size()) {
            tri.u0 = (*uvs)[indices[i + 0]].x; tri.v0 = (*uvs)[indices[i + 0]].z;
            tri.u1 = (*uvs)[indices[i + 1]].x; tri.v1 = (*uvs)[indices[i + 1]].z;
            tri.u2 = (*uvs)[indices[i + 2]].x; tri.v2 = (*uvs)[indices[i + 2]].z;
        }
        tri.z0 = p0.depth; tri.z1 = p1.depth; tri.z2 = p2.depth;
        tri.depth = (p0.depth + p1.depth + p2.depth) * (1.0f / 3.0f);
        tri.r = static_cast<uint8_t>(std::clamp(opts.base_color.x * lit * 255.0f, 0.0f, 255.0f));
        tri.g = static_cast<uint8_t>(std::clamp(opts.base_color.y * lit * 255.0f, 0.0f, 255.0f));
        tri.b = static_cast<uint8_t>(std::clamp(opts.base_color.z * lit * 255.0f, 0.0f, 255.0f));
        tri.a = 255;
        out.push_back(tri);
    }

    // Painter's sort: farthest depth first.
    std::sort(out.begin(), out.end(), [](const ShadedTriangle& a, const ShadedTriangle& b) {
        return a.depth > b.depth;
    });
}

} // namespace opents4::render
