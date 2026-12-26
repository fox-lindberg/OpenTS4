// src/render/software_zbuf.hpp
//
// Clean-room per-pixel float32 Z-buffered triangle rasterizer (no external deps).
// Fixes painter's-sort overlap artifacts on complex multi-part meshes, supports
// seamless UV repeat wrapping, directional flat shading, and optional per-pixel
// alpha-cutout discard (for Sims 4 foliage/plants/ivy/ferns).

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
        // ABGR8888 layout (matches SDL_PIXELFORMAT_ABGR8888 on little-endian macOS).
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
        const RgbaTextureView* tex = nullptr
    ) {
        if (width_ <= 0 || height_ <= 0) return;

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
        if (std::fabs(denom) < 1e-5f) return;
        const float inv_denom = 1.0f / denom;

        const bool use_tex = (tex != nullptr && tex->pixels != nullptr && tex->width > 0 && tex->height > 0);
        const float lr = static_cast<float>(tri.r) * (1.0f / 255.0f);
        const float lg = static_cast<float>(tri.g) * (1.0f / 255.0f);
        const float lb = static_cast<float>(tri.b) * (1.0f / 255.0f);

        for (int y = y0; y <= y1; ++y) {
            const float py = static_cast<float>(y) + 0.5f;
            const size_t row = static_cast<size_t>(y) * static_cast<size_t>(width_);
            for (int x = x0; x <= x1; ++x) {
                const float px = static_cast<float>(x) + 0.5f;
                const float w0 = ((tri.y1 - tri.y2) * (px - tri.x2) + (tri.x2 - tri.x1) * (py - tri.y2)) * inv_denom;
                const float w1 = ((tri.y2 - tri.y0) * (px - tri.x2) + (tri.x0 - tri.x2) * (py - tri.y2)) * inv_denom;
                const float w2 = 1.0f - w0 - w1;
                if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;

                const float z = w0 * z0 + w1 * z1 + w2 * z2;
                const size_t idx = row + static_cast<size_t>(x);
                if (z >= depth_[idx]) continue;

                uint8_t out_r = tri.r;
                uint8_t out_g = tri.g;
                uint8_t out_b = tri.b;

                if (use_tex) {
                    float u = w0 * tri.u0 + w1 * tri.u1 + w2 * tri.u2;
                    float v = w0 * tri.v0 + w1 * tri.v1 + w2 * tri.v2;
                    // Seamless repeat wrapping for tiled textures.
                    u -= std::floor(u);
                    v -= std::floor(v);
                    const int tx = std::clamp(static_cast<int>(u * static_cast<float>(tex->width)), 0, tex->width - 1);
                    const int ty = std::clamp(static_cast<int>(v * static_cast<float>(tex->height)), 0, tex->height - 1);
                    const uint8_t* sp = tex->pixels + (static_cast<size_t>(ty) * static_cast<size_t>(tex->width) + static_cast<size_t>(tx)) * 4;
                    if (tex->alpha_cutout && sp[3] < 128) continue;
                    out_r = static_cast<uint8_t>(std::clamp(static_cast<float>(sp[0]) * lr, 0.0f, 255.0f));
                    out_g = static_cast<uint8_t>(std::clamp(static_cast<float>(sp[1]) * lg, 0.0f, 255.0f));
                    out_b = static_cast<uint8_t>(std::clamp(static_cast<float>(sp[2]) * lb, 0.0f, 255.0f));
                }

                depth_[idx] = z;
                color_[idx] = static_cast<uint32_t>(out_r)
                            | (static_cast<uint32_t>(out_g) << 8)
                            | (static_cast<uint32_t>(out_b) << 16)
                            | 0xFF000000u;
            }
        }
    }

private:
    int width_ = 0;
    int height_ = 0;
    std::vector<uint32_t> color_;
    std::vector<float> depth_;
};

} // namespace opents4::render
