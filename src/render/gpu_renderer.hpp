// src/render/gpu_renderer.hpp
//
// Hardware-accelerated 3D renderer built on SDL3's SDL_GPU API (Metal on macOS).
// Supports indexed textured meshes, smooth per-vertex/per-pixel Lambertian lighting,
// hardware D32 depth testing, bilinear seamless UV repeat, per-pixel alpha cutout,
// backface culling toggle, and wireframe overlay at locked Retina refresh rates.

#pragma once

#include "core/math.hpp"
#include "render/camera.hpp"
#include "render/ui_overlay.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::render {

struct GpuVertex {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float nx = 0.0f, ny = 1.0f, nz = 0.0f;
    float u = 0.0f, v = 0.0f;
};

struct GpuMesh {
    SDL_GPUBuffer* vbuf = nullptr;
    SDL_GPUBuffer* ibuf = nullptr;
    uint32_t vertex_count = 0;
    uint32_t index_count = 0;
};

struct GpuTexture {
    SDL_GPUTexture* tex = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    bool has_alpha_cutout = false;
};

struct GpuDrawCall {
    const GpuMesh* mesh = nullptr;
    const GpuTexture* texture = nullptr;          // nullptr falls back to 1x1 white texture
    const GpuTexture* normal_texture = nullptr;   // nullptr falls back to 1x1 flat normal
    const GpuTexture* specular_texture = nullptr; // nullptr falls back to 1x1 default spec
    float model[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f,
    };
    float tint[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    bool alpha_cutout = false;
    bool double_sided = true;
    bool wireframe = false;
};

// Screen-space textured sprite quad for real UI.package DDS atlas rendering.
struct UiSpriteDraw {
    const GpuTexture* texture = nullptr;
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
    float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
    float tint[4] = {1.0f, 1.0f, 1.0f, 1.0f};
};

// Build a column-major 4x4 TRS matrix from translation, quaternion (x,y,z,w), and uniform scale.
void make_trs_matrix(
    float tx, float ty, float tz,
    float qx, float qy, float qz, float qw,
    float scale,
    float out[16]
) noexcept;

// Compute smooth area-weighted vertex normals and pack interleaved GpuVertex data.
void pack_gpu_vertices(
    std::span<const core::Vec3> positions,
    std::span<const core::Vec2> uvs,
    std::span<const uint32_t> indices,
    std::vector<GpuVertex>& out_vertices
);

class GpuRenderer {
public:
    GpuRenderer() = default;
    ~GpuRenderer();

    GpuRenderer(const GpuRenderer&) = delete;
    GpuRenderer& operator=(const GpuRenderer&) = delete;

    [[nodiscard]] bool init(SDL_Window* window, std::string& error);
    void shutdown() noexcept;

    [[nodiscard]] bool ready() const noexcept { return device_ != nullptr && window_ != nullptr; }

    [[nodiscard]] bool upload_mesh(
        std::span<const GpuVertex> vertices,
        std::span<const uint32_t> indices,
        GpuMesh& out,
        std::string& error
    );
    void destroy_mesh(GpuMesh& mesh) noexcept;

    [[nodiscard]] bool upload_rgba_texture(
        uint32_t width,
        uint32_t height,
        const uint8_t* rgba_pixels,
        bool has_alpha_cutout,
        GpuTexture& out,
        std::string& error
    );
    void destroy_texture(GpuTexture& texture) noexcept;

    // Render one frame (3D world + optional real UI.package sprites + optional 2D UI overlay).
    void render_frame(
        const OrbitCamera& cam,
        std::span<const GpuDrawCall> draws,
        const float clear_rgb[3],
        const float light_dir[3],
        float near_plane = 0.05f,
        float far_plane = 500.0f,
        const UiBatch* ui_overlay = nullptr,
        std::span<const UiSpriteDraw> sprites = {}
    );

private:
    bool ensure_depth_texture(uint32_t width, uint32_t height);
    bool ensure_ui_buffer(uint32_t byte_size);
    bool ensure_sprite_buffer(uint32_t byte_size);
    bool create_pipelines(SDL_GPUTextureFormat color_format, std::string& error);

    SDL_Window* window_ = nullptr;
    SDL_GPUDevice* device_ = nullptr;
    SDL_GPUTexture* depth_tex_ = nullptr;
    uint32_t depth_w_ = 0;
    uint32_t depth_h_ = 0;

    SDL_GPUBuffer* ui_vbuf_ = nullptr;
    SDL_GPUTransferBuffer* ui_tbuf_ = nullptr;
    uint32_t ui_cap_bytes_ = 0;

    SDL_GPUBuffer* spr_vbuf_ = nullptr;
    SDL_GPUTransferBuffer* spr_tbuf_ = nullptr;
    uint32_t spr_cap_bytes_ = 0;

    SDL_GPUSampler* sampler_ = nullptr;
    GpuTexture white_tex_{};
    GpuTexture flat_normal_tex_{};
    GpuTexture default_spec_tex_{};

    SDL_GPUGraphicsPipeline* pipe_solid_2s_ = nullptr;
    SDL_GPUGraphicsPipeline* pipe_solid_cull_ = nullptr;
    SDL_GPUGraphicsPipeline* pipe_wire_ = nullptr;
    SDL_GPUGraphicsPipeline* pipe_ui_ = nullptr;
    SDL_GPUGraphicsPipeline* pipe_sprite_ = nullptr;
};

} // namespace opents4::render
