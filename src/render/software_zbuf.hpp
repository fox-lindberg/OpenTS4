// src/render/software_zbuf.hpp
//
// Clean-room per-pixel float32 Z-buffered triangle rasterizer (no external deps).
// Supports perspective-correct UV interpolation, seamless repeat wrapping,
// smooth Gouraud per-vertex lighting, and per-pixel alpha-cutout discard.

#pragma once

#include "render/shaded_mesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace opents4::render {

struct RgbaTextureView {
    const uint8_t* pixels = nullptr; // Tightly packed RGBA8
    int width = 0;
    int height = 0;
    bool alpha_cutout = false;
};

class SoftwareZBuffer {
public:
    void resize(int w, int h) {
        if (w <= 0 || h <= 0) return;
        if (w == width_ && h == height_) return;
        width_ = w;
        height_ = h;
        const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
        color_.assign(n, 0xFF1E1612u);
        depth_.assign(n, std::numeric_limits<float>::infinity());
    }

    void clear(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
        const uint32_t packed = static_cast<uint32_t>(r)
                              | (static_cast<uint32_t>(g) << 8)
                              | (static_cast<uint32_t>(b) << 16)
                              | (static_cast<uint32_t>(a) << 24);
        std::fill(color_.begin(), color_.end(), packed);
        std::fill(depth_.begin(), depth_.end(), std::numeric_limits<float>::infinity());
    }

    [[nodiscard]] const uint32_t* pixels() const noexcept { return color_.data(); }
    [[nodiscard]] int width() const noexcept { return width_; }
    [[nodiscard]] int height() const noexcept { return height_; }
    [[nodiscard]] int pitch_bytes() const noexcept { return width_ * 4; }

    void rasterize_triangle(
        const ShadedTriangle& tri,
        float z0, float z1, float z2,
        const RgbaTextureView* tex = nullptr,
        const core::Vec3& base_color = {1.0f, 1.0f, 1.0f},
        bool cull_backfaces = false
    ) {
        if (width_ <= 0 || height_ <= 0) return;
        if (z0 <= 0.001f || z1 <= 0.001f || z2 <= 0.001f) return;

        const float min_xf = std::floor(std::min({tri.x0, tri.x1, tri.x2}));
        const float max_xf = std::ceil(std::max({tri.x0, tri.x1, tri.x2}));
        const float min_yf = std::floor(std::min({tri.y0, tri.y1, tri.y2}));
        const float max_yf = std::ceil(std::max({tri.y0, tri.y1, tri.y2}));

        const int x0 = std::max(0, static_cast<int>(min_xf));
        const int x1 = std::min(width_ - 1, static_cast<int>(max_xf));
        const int y0 = std::max(0, static_cast<int>(min_yf));
        const int y1 = std::min(height_ - 1, static_cast<int>(max_yf));
        if (x0 > x1 || y0 > y1) return;

        const float denom = (tri.y1 - tri.y2) * (tri.x0 - tri.x2) + (tri.x2 - tri.x1) * (tri.y0 - tri.y2);
        if (cull_backfaces && denom >= 0.0f) return;
        if (std::fabs(denom) < 1e-5f) return;
        const float inv_denom = 1.0f / denom;

        const float iz0 = 1.0f / z0;
        const float iz1 = 1.0f / z1;
        const float iz2 = 1.0f / z2;

        const bool use_tex = (tex != nullptr && tex->pixels != nullptr && tex->width > 0 && tex->height > 0);
        const float u0z = tri.u0 * iz0, v0z = tri.v0 * iz0;
        const float u1z = tri.u1 * iz1, v1z = tri.v1 * iz1;
        const float u2z = tri.u2 * iz2, v2z = tri.v2 * iz2;
        const float tw = use_tex ? static_cast<float>(tex->width) : 0.0f;
        const float th = use_tex ? static_cast<float>(tex->height) : 0.0f;
        const float br = base_color.x * 255.0f;
        const float bg = base_color.y * 255.0f;
        const float bb = base_color.z * 255.0f;

        const float dw0_dx = (tri.y1 - tri.y2) * inv_denom;
        const float dw0_dy = (tri.x2 - tri.x1) * inv_denom;
        const float dw1_dx = (tri.y2 - tri.y0) * inv_denom;
        const float dw1_dy = (tri.x0 - tri.x2) * inv_denom;

        for (int y = y0; y <= y1; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            const float px0 = static_cast<float>(x0) + 0.5f;
            float w0 = ((tri.y1 - tri.y2) * (px0 - tri.x2) + (tri.x2 - tri.x1) * (py - tri.y2)) * inv_denom;
            float w1 = ((tri.y2 - tri.y0) * (px0 - tri.x2) + (tri.x0 - tri.x2) * (py - tri.y2)) * inv_denom;
            const size_t row = static_cast<size_t>(y) * static_cast<size_t>(width_);

            for (int x = x0; x <= x1; ++x, w0 += dw0_dx, w1 += dw1_dx) {
                const float w2 = 1.0f - w0 - w1;
                if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;

                // Perspective-correct reciprocal depth interpolation.
                const float inv_z = w0 * iz0 + w1 * iz1 + w2 * iz2;
                if (inv_z <= 1e-6f) continue;
                const float z = 1.0f / inv_z;
                const size_t idx = row + static_cast<size_t>(x);
                if (z >= depth_[idx]) continue;

                const float lit = w0 * tri.l0 + w1 * tri.l1 + w2 * tri.l2;
                uint8_t out_r = 0;
                uint8_t out_g = 0;
                uint8_t out_b = 0;

                if (use_tex) {
                    float u = (w0 * u0z + w1 * u1z + w2 * u2z) * z;
                    float v = (w0 * v0z + w1 * v1z + w2 * v2z) * z;
                    u -= std::floor(u);
                    v -= std::floor(v);
                    const int tx = std::min(tex->width - 1, std::max(0, static_cast<int>(u * tw)));
                    const int ty = std::min(tex->height - 1, std::max(0, static_cast<int>(v * th)));
                    const uint8_t* sp = tex->pixels + (static_cast<size_t>(ty) * static_cast<size_t>(tex->width) + static_cast<size_t>(tx)) * 4;
                    if (tex->alpha_cutout && sp[3] < 128) continue;
                    out_r = static_cast<uint8_t>(std::min(255.0f, static_cast<float>(sp[0]) * lit));
                    out_g = static_cast<uint8_t>(std::min(255.0f, static_cast<float>(sp[1]) * lit));
                    out_b = static_cast<uint8_t>(std::min(255.0f, static_cast<float>(sp[2]) * lit));
                } else {
                    out_r = static_cast<uint8_t>(std::min(255.0f, br * lit));
                    out_g = static_cast<uint8_t>(std::min(255.0f, bg * lit));
                    out_b = static_cast<uint8_t>(std::min(255.0f, bb * lit));
                }

                depth_[idx] = z;
                color_[idx] = static_cast<uint32_t>(out_r)
                            | (static_cast<uint32_t>(out_g) << 8)
                            | (static_cast<uint32_t>(out_b) << 16)
                            | 0xFF000000u;
            }
            (void)dw0_dy;
            (void)dw1_dy;
        }
    }

private:
    int width_ = 0;
    int height_ = 0;
    std::vector<uint32_t> color_;
    std::vector<float> depth_;
};

} // namespace opents4::render
