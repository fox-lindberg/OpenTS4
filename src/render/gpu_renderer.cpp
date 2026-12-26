// src/render/gpu_renderer.cpp
//
// SDL_GPU (Metal) implementation of the OpenTS4 hardware 3D renderer.
// Embeds compact MSL vertex/fragment shaders compiled natively at runtime so
// zero external shader compilation tools are required on macOS.

#include "render/gpu_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace opents4::render {

namespace {

// Uniform blocks uploaded via SDL_PushGPU*UniformData.
struct VsUniforms {
    float mvp[16];
    float model[16];
};

struct FsUniforms {
    float tint[4];
    float light_dir[4]; // xyz = normalized light direction, w = double_sided (1/0)
    float params[4];    // x = alpha_cutout (1/0), y = wireframe (1/0)
};

// Runtime-compiled Metal Shading Language (MSL) shaders.
const char kMslShaderSource[] = R"(
#include <metal_stdlib>
using namespace metal;

struct VsIn {
    float3 pos    [[attribute(0)]];
    float3 normal [[attribute(1)]];
    float2 uv     [[attribute(2)]];
};

struct VsOut {
    float4 position [[position]];
    float3 world_n;
    float2 uv;
};

struct VsUniforms {
    float4x4 mvp;
    float4x4 model;
};

struct FsUniforms {
    float4 tint;
    float4 light_dir;
    float4 params;
};

vertex VsOut vs_main(VsIn in [[stage_in]], constant VsUniforms& u [[buffer(0)]]) {
    VsOut out;
    out.position = u.mvp * float4(in.pos, 1.0);
    float3x3 nmat = float3x3(u.model[0].xyz, u.model[1].xyz, u.model[2].xyz);
    out.world_n = normalize(nmat * in.normal);
    out.uv = in.uv;
    return out;
}

fragment float4 fs_main(
    VsOut in [[stage_in]],
    constant FsUniforms& u [[buffer(0)]],
    texture2d<float> tex [[texture(0)]],
    sampler samp [[sampler(0)]]
) {
    if (u.params.y > 0.5) {
        return u.tint;
    }
    float4 c = tex.sample(samp, in.uv) * u.tint;
    if (u.params.x > 0.5 && c.a < 0.5) {
        discard_fragment();
    }
    float3 n = normalize(in.world_n);
    float3 l = normalize(u.light_dir.xyz);
    float ndl = dot(n, l);
    if (u.light_dir.w > 0.5) {
        ndl = abs(ndl);
    } else {
        ndl = max(ndl, 0.0);
    }
    float lit = clamp(0.36 + 0.64 * ndl, 0.0, 1.0);
    return float4(c.rgb * lit, 1.0);
}

struct UiIn {
    float2 pos   [[attribute(0)]];
    float4 color [[attribute(1)]];
};

struct UiOut {
    float4 position [[position]];
    float4 color;
};

vertex UiOut ui_vs_main(UiIn in [[stage_in]]) {
    UiOut out;
    out.position = float4(in.pos, 0.0, 1.0);
    out.color = in.color;
    return out;
}

fragment float4 ui_fs_main(UiOut in [[stage_in]]) {
    return in.color;
}

struct SpriteIn {
    float2 pos   [[attribute(0)]];
    float2 uv    [[attribute(1)]];
    float4 tint  [[attribute(2)]];
};

struct SpriteOut {
    float4 position [[position]];
    float2 uv;
    float4 tint;
};

vertex SpriteOut sprite_vs_main(SpriteIn in [[stage_in]]) {
    SpriteOut out;
    out.position = float4(in.pos, 0.0, 1.0);
    out.uv = in.uv;
    out.tint = in.tint;
    return out;
}

fragment float4 sprite_fs_main(
    SpriteOut in [[stage_in]],
    texture2d<float> tex [[texture(0)]],
    sampler samp [[sampler(0)]]
) {
    return tex.sample(samp, in.uv) * in.tint;
}
)";

// Column-major 4x4 matrix multiply: out = a * b.
void mat4_mul(const float a[16], const float b[16], float out[16]) noexcept {
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a[k * 4 + row] * b[col * 4 + k];
            }
            out[col * 4 + row] = sum;
        }
    }
}

core::Vec3 vec3_norm(const core::Vec3& v) noexcept {
    const float len = v.length();
    return (len > 1e-6f) ? core::Vec3{v.x / len, v.y / len, v.z / len} : core::Vec3{0.0f, 1.0f, 0.0f};
}

core::Vec3 vec3_cross(const core::Vec3& a, const core::Vec3& b) noexcept {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

void build_view_proj(
    const OrbitCamera& cam,
    float width,
    float height,
    float near_p,
    float far_p,
    float out_vp[16]
) noexcept {
    const core::Vec3 eye = cam.eye_position();
    const core::Vec3 forward = vec3_norm(cam.target - eye);
    const core::Vec3 right = vec3_norm(vec3_cross(forward, core::Vec3{0.0f, 1.0f, 0.0f}));
    const core::Vec3 up = vec3_cross(right, forward);

    // View matrix maps world -> right-handed camera space with +Z looking forward.
    const float view[16] = {
        right.x,   up.x,   forward.x, 0.0f,
        right.y,   up.y,   forward.y, 0.0f,
        right.z,   up.z,   forward.z, 0.0f,
        -core::dot(right, eye), -core::dot(up, eye), -core::dot(forward, eye), 1.0f,
    };

    const float f = 1.0f / std::tan(cam.fov_radians * 0.5f);
    const float aspect = width / std::max(1.0f, height);
    const float q = far_p / (far_p - near_p);

    // Metal NDC projection: depth in [0, 1], clip.w = cam_z.
    const float proj[16] = {
        f / aspect, 0.0f, 0.0f,              0.0f,
        0.0f,       f,    0.0f,              0.0f,
        0.0f,       0.0f, q,                 1.0f,
        0.0f,       0.0f, -q * near_p,       0.0f,
    };

    mat4_mul(proj, view, out_vp);
}

} // namespace

void make_trs_matrix(
    float tx, float ty, float tz,
    float qx, float qy, float qz, float qw,
    float scale,
    float out[16]
) noexcept {
    const float n = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
    if (n > 1e-6f) {
        qx /= n; qy /= n; qz /= n; qw /= n;
    } else {
        qx = 0.0f; qy = 0.0f; qz = 0.0f; qw = 1.0f;
    }

    const float xx = qx * qx, yy = qy * qy, zz = qz * qz;
    const float xy = qx * qy, xz = qx * qz, yz = qy * qz;
    const float wx = qw * qx, wy = qw * qy, wz = qw * qz;

    out[0]  = (1.0f - 2.0f * (yy + zz)) * scale;
    out[1]  = (2.0f * (xy + wz)) * scale;
    out[2]  = (2.0f * (xz - wy)) * scale;
    out[3]  = 0.0f;

    out[4]  = (2.0f * (xy - wz)) * scale;
    out[5]  = (1.0f - 2.0f * (xx + zz)) * scale;
    out[6]  = (2.0f * (yz + wx)) * scale;
    out[7]  = 0.0f;

    out[8]  = (2.0f * (xz + wy)) * scale;
    out[9]  = (2.0f * (yz - wx)) * scale;
    out[10] = (1.0f - 2.0f * (xx + yy)) * scale;
    out[11] = 0.0f;

    out[12] = tx;
    out[13] = ty;
    out[14] = tz;
    out[15] = 1.0f;
}

void pack_gpu_vertices(
    std::span<const core::Vec3> positions,
    std::span<const core::Vec2> uvs,
    std::span<const uint32_t> indices,
    std::vector<GpuVertex>& out_vertices
) {
    out_vertices.resize(positions.size());
    std::vector<core::Vec3> norms(positions.size(), core::Vec3{0.0f, 0.0f, 0.0f});

    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint32_t i0 = indices[i + 0];
        const uint32_t i1 = indices[i + 1];
        const uint32_t i2 = indices[i + 2];
        if (i0 >= positions.size() || i1 >= positions.size() || i2 >= positions.size()) continue;
        const core::Vec3 e1 = positions[i1] - positions[i0];
        const core::Vec3 e2 = positions[i2] - positions[i0];
        const core::Vec3 fn = vec3_cross(e1, e2);
        norms[i0] = norms[i0] + fn;
        norms[i1] = norms[i1] + fn;
        norms[i2] = norms[i2] + fn;
    }

    const bool has_uvs = (uvs.size() == positions.size());
    for (size_t i = 0; i < positions.size(); ++i) {
        const core::Vec3 n = vec3_norm(norms[i]);
        out_vertices[i] = GpuVertex{
            positions[i].x, positions[i].y, positions[i].z,
            n.x, n.y, n.z,
            has_uvs ? uvs[i].x : 0.0f,
            has_uvs ? uvs[i].z : 0.0f,
        };
    }
}

GpuRenderer::~GpuRenderer() {
    shutdown();
}

bool GpuRenderer::init(SDL_Window* window, std::string& error) {
    shutdown();
    window_ = window;

    device_ = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
    if (!device_) {
        error = std::string("SDL_CreateGPUDevice failed: ") + SDL_GetError();
        return false;
    }
    if (!SDL_ClaimWindowForGPUDevice(device_, window_)) {
        error = std::string("SDL_ClaimWindowForGPUDevice failed: ") + SDL_GetError();
        shutdown();
        return false;
    }

    SDL_GPUSamplerCreateInfo sci{};
    sci.min_filter = SDL_GPU_FILTER_LINEAR;
    sci.mag_filter = SDL_GPU_FILTER_LINEAR;
    sci.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    sci.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sci.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sci.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sampler_ = SDL_CreateGPUSampler(device_, &sci);
    if (!sampler_) {
        error = std::string("SDL_CreateGPUSampler failed: ") + SDL_GetError();
        shutdown();
        return false;
    }

    const uint8_t white[4] = {255, 255, 255, 255};
    if (!upload_rgba_texture(1, 1, white, false, white_tex_, error)) {
        shutdown();
        return false;
    }

    const SDL_GPUTextureFormat color_fmt = SDL_GetGPUSwapchainTextureFormat(device_, window_);
    if (!create_pipelines(color_fmt, error)) {
        shutdown();
        return false;
    }
    return true;
}

bool GpuRenderer::create_pipelines(SDL_GPUTextureFormat color_format, std::string& error) {
    SDL_GPUShaderCreateInfo vs_info{};
    vs_info.code = reinterpret_cast<const Uint8*>(kMslShaderSource);
    vs_info.code_size = std::strlen(kMslShaderSource);
    vs_info.entrypoint = "vs_main";
    vs_info.format = SDL_GPU_SHADERFORMAT_MSL;
    vs_info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vs_info.num_uniform_buffers = 1;
    SDL_GPUShader* vs = SDL_CreateGPUShader(device_, &vs_info);
    if (!vs) {
        error = std::string("SDL_CreateGPUShader(vs) failed: ") + SDL_GetError();
        return false;
    }

    SDL_GPUShaderCreateInfo fs_info{};
    fs_info.code = reinterpret_cast<const Uint8*>(kMslShaderSource);
    fs_info.code_size = std::strlen(kMslShaderSource);
    fs_info.entrypoint = "fs_main";
    fs_info.format = SDL_GPU_SHADERFORMAT_MSL;
    fs_info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    fs_info.num_samplers = 1;
    fs_info.num_uniform_buffers = 1;
    SDL_GPUShader* fs = SDL_CreateGPUShader(device_, &fs_info);
    if (!fs) {
        SDL_ReleaseGPUShader(device_, vs);
        error = std::string("SDL_CreateGPUShader(fs) failed: ") + SDL_GetError();
        return false;
    }

    SDL_GPUVertexBufferDescription vbd{};
    vbd.slot = 0;
    vbd.pitch = sizeof(GpuVertex);
    vbd.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

    SDL_GPUVertexAttribute attrs[3]{};
    attrs[0] = {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(GpuVertex, x))};
    attrs[1] = {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, static_cast<Uint32>(offsetof(GpuVertex, nx))};
    attrs[2] = {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(GpuVertex, u))};

    SDL_GPUColorTargetDescription color_desc{};
    color_desc.format = color_format;

    auto make_pipe = [&](SDL_GPUFillMode fill, SDL_GPUCullMode cull) -> SDL_GPUGraphicsPipeline* {
        SDL_GPUGraphicsPipelineCreateInfo pci{};
        pci.vertex_shader = vs;
        pci.fragment_shader = fs;
        pci.vertex_input_state.vertex_buffer_descriptions = &vbd;
        pci.vertex_input_state.num_vertex_buffers = 1;
        pci.vertex_input_state.vertex_attributes = attrs;
        pci.vertex_input_state.num_vertex_attributes = 3;
        pci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pci.rasterizer_state.fill_mode = fill;
        pci.rasterizer_state.cull_mode = cull;
        pci.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        pci.depth_stencil_state.enable_depth_test = true;
        pci.depth_stencil_state.enable_depth_write = true;
        pci.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
        pci.target_info.color_target_descriptions = &color_desc;
        pci.target_info.num_color_targets = 1;
        pci.target_info.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
        pci.target_info.has_depth_stencil_target = true;
        return SDL_CreateGPUGraphicsPipeline(device_, &pci);
    };

    pipe_solid_2s_   = make_pipe(SDL_GPU_FILLMODE_FILL, SDL_GPU_CULLMODE_NONE);
    pipe_solid_cull_ = make_pipe(SDL_GPU_FILLMODE_FILL, SDL_GPU_CULLMODE_BACK);
    pipe_wire_       = make_pipe(SDL_GPU_FILLMODE_LINE, SDL_GPU_CULLMODE_NONE);

    SDL_ReleaseGPUShader(device_, vs);
    SDL_ReleaseGPUShader(device_, fs);

    if (!pipe_solid_2s_ || !pipe_solid_cull_ || !pipe_wire_) {
        error = std::string("SDL_CreateGPUGraphicsPipeline failed: ") + SDL_GetError();
        return false;
    }

    // Create alpha-blended 2D screen-space UI overlay pipeline.
    SDL_GPUShaderCreateInfo uvs_info{};
    uvs_info.code = reinterpret_cast<const Uint8*>(kMslShaderSource);
    uvs_info.code_size = std::strlen(kMslShaderSource);
    uvs_info.entrypoint = "ui_vs_main";
    uvs_info.format = SDL_GPU_SHADERFORMAT_MSL;
    uvs_info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShader* uvs = SDL_CreateGPUShader(device_, &uvs_info);

    SDL_GPUShaderCreateInfo ufs_info{};
    ufs_info.code = reinterpret_cast<const Uint8*>(kMslShaderSource);
    ufs_info.code_size = std::strlen(kMslShaderSource);
    ufs_info.entrypoint = "ui_fs_main";
    ufs_info.format = SDL_GPU_SHADERFORMAT_MSL;
    ufs_info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    SDL_GPUShader* ufs = SDL_CreateGPUShader(device_, &ufs_info);

    if (uvs && ufs) {
        SDL_GPUVertexBufferDescription uvbd{};
        uvbd.slot = 0;
        uvbd.pitch = sizeof(UiVertex);
        uvbd.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        SDL_GPUVertexAttribute uattrs[2]{};
        uattrs[0] = {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(UiVertex, x))};
        uattrs[1] = {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, static_cast<Uint32>(offsetof(UiVertex, r))};

        SDL_GPUColorTargetDescription ucd{};
        ucd.format = color_format;
        ucd.blend_state.enable_blend = true;
        ucd.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        ucd.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        ucd.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        ucd.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        ucd.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        ucd.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;

        SDL_GPUGraphicsPipelineCreateInfo upci{};
        upci.vertex_shader = uvs;
        upci.fragment_shader = ufs;
        upci.vertex_input_state.vertex_buffer_descriptions = &uvbd;
        upci.vertex_input_state.num_vertex_buffers = 1;
        upci.vertex_input_state.vertex_attributes = uattrs;
        upci.vertex_input_state.num_vertex_attributes = 2;
        upci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        upci.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        upci.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        upci.depth_stencil_state.enable_depth_test = false;
        upci.depth_stencil_state.enable_depth_write = false;
        upci.target_info.color_target_descriptions = &ucd;
        upci.target_info.num_color_targets = 1;
        upci.target_info.has_depth_stencil_target = false;
        pipe_ui_ = SDL_CreateGPUGraphicsPipeline(device_, &upci);
    }
    if (uvs) SDL_ReleaseGPUShader(device_, uvs);
    if (ufs) SDL_ReleaseGPUShader(device_, ufs);
    if (!pipe_ui_) return false;

    // Create alpha-blended textured 2D UI sprite pipeline (real UI.package DDS atlases).
    SDL_GPUShaderCreateInfo svs_info{};
    svs_info.code = reinterpret_cast<const Uint8*>(kMslShaderSource);
    svs_info.code_size = std::strlen(kMslShaderSource);
    svs_info.entrypoint = "sprite_vs_main";
    svs_info.format = SDL_GPU_SHADERFORMAT_MSL;
    svs_info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShader* svs = SDL_CreateGPUShader(device_, &svs_info);

    SDL_GPUShaderCreateInfo sfs_info{};
    sfs_info.code = reinterpret_cast<const Uint8*>(kMslShaderSource);
    sfs_info.code_size = std::strlen(kMslShaderSource);
    sfs_info.entrypoint = "sprite_fs_main";
    sfs_info.format = SDL_GPU_SHADERFORMAT_MSL;
    sfs_info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    sfs_info.num_samplers = 1;
    SDL_GPUShader* sfs = SDL_CreateGPUShader(device_, &sfs_info);

    if (svs && sfs) {
        SDL_GPUVertexBufferDescription svbd{};
        svbd.slot = 0;
        svbd.pitch = sizeof(float) * 8; // pos(2) + uv(2) + tint(4)
        svbd.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        SDL_GPUVertexAttribute sattrs[3]{};
        sattrs[0] = {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0};
        sattrs[1] = {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, sizeof(float) * 2};
        sattrs[2] = {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4};

        SDL_GPUColorTargetDescription scd{};
        scd.format = color_format;
        scd.blend_state.enable_blend = true;
        scd.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        scd.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        scd.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        scd.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        scd.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        scd.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;

        SDL_GPUGraphicsPipelineCreateInfo spci{};
        spci.vertex_shader = svs;
        spci.fragment_shader = sfs;
        spci.vertex_input_state.vertex_buffer_descriptions = &svbd;
        spci.vertex_input_state.num_vertex_buffers = 1;
        spci.vertex_input_state.vertex_attributes = sattrs;
        spci.vertex_input_state.num_vertex_attributes = 3;
        spci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        spci.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        spci.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        spci.depth_stencil_state.enable_depth_test = false;
        spci.depth_stencil_state.enable_depth_write = false;
        spci.target_info.color_target_descriptions = &scd;
        spci.target_info.num_color_targets = 1;
        spci.target_info.has_depth_stencil_target = false;
        pipe_sprite_ = SDL_CreateGPUGraphicsPipeline(device_, &spci);
    }
    if (svs) SDL_ReleaseGPUShader(device_, svs);
    if (sfs) SDL_ReleaseGPUShader(device_, sfs);
    return pipe_sprite_ != nullptr;
}

void GpuRenderer::shutdown() noexcept {
    if (!device_) return;
    SDL_WaitForGPUIdle(device_);
    destroy_texture(white_tex_);
    if (pipe_solid_2s_)   { SDL_ReleaseGPUGraphicsPipeline(device_, pipe_solid_2s_); pipe_solid_2s_ = nullptr; }
    if (pipe_solid_cull_) { SDL_ReleaseGPUGraphicsPipeline(device_, pipe_solid_cull_); pipe_solid_cull_ = nullptr; }
    if (pipe_wire_)       { SDL_ReleaseGPUGraphicsPipeline(device_, pipe_wire_); pipe_wire_ = nullptr; }
    if (pipe_ui_)         { SDL_ReleaseGPUGraphicsPipeline(device_, pipe_ui_); pipe_ui_ = nullptr; }
    if (pipe_sprite_)     { SDL_ReleaseGPUGraphicsPipeline(device_, pipe_sprite_); pipe_sprite_ = nullptr; }
    if (ui_vbuf_)         { SDL_ReleaseGPUBuffer(device_, ui_vbuf_); ui_vbuf_ = nullptr; }
    if (ui_tbuf_)         { SDL_ReleaseGPUTransferBuffer(device_, ui_tbuf_); ui_tbuf_ = nullptr; }
    ui_cap_bytes_ = 0;
    if (spr_vbuf_)        { SDL_ReleaseGPUBuffer(device_, spr_vbuf_); spr_vbuf_ = nullptr; }
    if (spr_tbuf_)        { SDL_ReleaseGPUTransferBuffer(device_, spr_tbuf_); spr_tbuf_ = nullptr; }
    spr_cap_bytes_ = 0;
    if (depth_tex_)       { SDL_ReleaseGPUTexture(device_, depth_tex_); depth_tex_ = nullptr; }
    if (sampler_)         { SDL_ReleaseGPUSampler(device_, sampler_); sampler_ = nullptr; }
    if (window_)          { SDL_ReleaseWindowFromGPUDevice(device_, window_); window_ = nullptr; }
    SDL_DestroyGPUDevice(device_);
    device_ = nullptr;
    depth_w_ = 0;
    depth_h_ = 0;
}

bool GpuRenderer::ensure_depth_texture(uint32_t width, uint32_t height) {
    if (depth_tex_ && depth_w_ == width && depth_h_ == height) return true;
    if (depth_tex_) {
        SDL_ReleaseGPUTexture(device_, depth_tex_);
        depth_tex_ = nullptr;
    }
    SDL_GPUTextureCreateInfo dci{};
    dci.type = SDL_GPU_TEXTURETYPE_2D;
    dci.format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    dci.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    dci.width = width;
    dci.height = height;
    dci.layer_count_or_depth = 1;
    dci.num_levels = 1;
    depth_tex_ = SDL_CreateGPUTexture(device_, &dci);
    depth_w_ = width;
    depth_h_ = height;
    return depth_tex_ != nullptr;
}

bool GpuRenderer::upload_mesh(
    std::span<const GpuVertex> vertices,
    std::span<const uint32_t> indices,
    GpuMesh& out,
    std::string& error
) {
    destroy_mesh(out);
    if (!device_ || vertices.empty() || indices.empty()) return false;

    const Uint32 vbytes = static_cast<Uint32>(vertices.size() * sizeof(GpuVertex));
    const Uint32 ibytes = static_cast<Uint32>(indices.size() * sizeof(uint32_t));

    SDL_GPUBufferCreateInfo vbci{SDL_GPU_BUFFERUSAGE_VERTEX, vbytes, 0};
    SDL_GPUBufferCreateInfo ibci{SDL_GPU_BUFFERUSAGE_INDEX, ibytes, 0};
    out.vbuf = SDL_CreateGPUBuffer(device_, &vbci);
    out.ibuf = SDL_CreateGPUBuffer(device_, &ibci);
    if (!out.vbuf || !out.ibuf) {
        error = std::string("SDL_CreateGPUBuffer failed: ") + SDL_GetError();
        destroy_mesh(out);
        return false;
    }

    SDL_GPUTransferBufferCreateInfo tbci{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, vbytes + ibytes, 0};
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(device_, &tbci);
    if (!tb) {
        error = std::string("SDL_CreateGPUTransferBuffer failed: ") + SDL_GetError();
        destroy_mesh(out);
        return false;
    }
    auto* mapped = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(device_, tb, false));
    std::memcpy(mapped, vertices.data(), vbytes);
    std::memcpy(mapped + vbytes, indices.data(), ibytes);
    SDL_UnmapGPUTransferBuffer(device_, tb);

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTransferBufferLocation vsrc{tb, 0};
    SDL_GPUBufferRegion vdst{out.vbuf, 0, vbytes};
    SDL_UploadToGPUBuffer(copy, &vsrc, &vdst, false);
    SDL_GPUTransferBufferLocation isrc{tb, vbytes};
    SDL_GPUBufferRegion idst{out.ibuf, 0, ibytes};
    SDL_UploadToGPUBuffer(copy, &isrc, &idst, false);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device_, tb);

    out.vertex_count = static_cast<uint32_t>(vertices.size());
    out.index_count = static_cast<uint32_t>(indices.size());
    return true;
}

void GpuRenderer::destroy_mesh(GpuMesh& mesh) noexcept {
    if (device_) {
        if (mesh.vbuf) SDL_ReleaseGPUBuffer(device_, mesh.vbuf);
        if (mesh.ibuf) SDL_ReleaseGPUBuffer(device_, mesh.ibuf);
    }
    mesh = {};
}

bool GpuRenderer::upload_rgba_texture(
    uint32_t width,
    uint32_t height,
    const uint8_t* rgba_pixels,
    bool has_alpha_cutout,
    GpuTexture& out,
    std::string& error
) {
    destroy_texture(out);
    if (!device_ || width == 0 || height == 0 || !rgba_pixels) return false;

    SDL_GPUTextureCreateInfo tci{};
    tci.type = SDL_GPU_TEXTURETYPE_2D;
    tci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    tci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    tci.width = width;
    tci.height = height;
    tci.layer_count_or_depth = 1;
    tci.num_levels = 1;
    out.tex = SDL_CreateGPUTexture(device_, &tci);
    if (!out.tex) {
        error = std::string("SDL_CreateGPUTexture failed: ") + SDL_GetError();
        return false;
    }

    const Uint32 bytes = width * height * 4u;
    SDL_GPUTransferBufferCreateInfo tbci{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(device_, &tbci);
    if (!tb) {
        error = std::string("SDL_CreateGPUTransferBuffer(tex) failed: ") + SDL_GetError();
        destroy_texture(out);
        return false;
    }
    void* mapped = SDL_MapGPUTransferBuffer(device_, tb, false);
    std::memcpy(mapped, rgba_pixels, bytes);
    SDL_UnmapGPUTransferBuffer(device_, tb);

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo src{};
    src.transfer_buffer = tb;
    src.pixels_per_row = width;
    src.rows_per_layer = height;
    SDL_GPUTextureRegion dst{};
    dst.texture = out.tex;
    dst.w = width;
    dst.h = height;
    dst.d = 1;
    SDL_UploadToGPUTexture(copy, &src, &dst, false);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(device_, tb);

    out.width = width;
    out.height = height;
    out.has_alpha_cutout = has_alpha_cutout;
    return true;
}

void GpuRenderer::destroy_texture(GpuTexture& texture) noexcept {
    if (device_ && texture.tex) {
        SDL_ReleaseGPUTexture(device_, texture.tex);
    }
    texture = {};
}

bool GpuRenderer::ensure_ui_buffer(uint32_t byte_size) {
    if (ui_vbuf_ && ui_tbuf_ && ui_cap_bytes_ >= byte_size) return true;
    const uint32_t new_cap = std::max(byte_size, std::max(ui_cap_bytes_ * 2u, 256u * 1024u));
    if (ui_vbuf_) { SDL_ReleaseGPUBuffer(device_, ui_vbuf_); ui_vbuf_ = nullptr; }
    if (ui_tbuf_) { SDL_ReleaseGPUTransferBuffer(device_, ui_tbuf_); ui_tbuf_ = nullptr; }
    SDL_GPUBufferCreateInfo vbci{SDL_GPU_BUFFERUSAGE_VERTEX, new_cap, 0};
    SDL_GPUTransferBufferCreateInfo tbci{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, new_cap, 0};
    ui_vbuf_ = SDL_CreateGPUBuffer(device_, &vbci);
    ui_tbuf_ = SDL_CreateGPUTransferBuffer(device_, &tbci);
    ui_cap_bytes_ = (ui_vbuf_ && ui_tbuf_) ? new_cap : 0;
    return ui_cap_bytes_ >= byte_size;
}

bool GpuRenderer::ensure_sprite_buffer(uint32_t byte_size) {
    if (spr_vbuf_ && spr_tbuf_ && spr_cap_bytes_ >= byte_size) return true;
    const uint32_t new_cap = std::max(byte_size, std::max(spr_cap_bytes_ * 2u, 64u * 1024u));
    if (spr_vbuf_) { SDL_ReleaseGPUBuffer(device_, spr_vbuf_); spr_vbuf_ = nullptr; }
    if (spr_tbuf_) { SDL_ReleaseGPUTransferBuffer(device_, spr_tbuf_); spr_tbuf_ = nullptr; }
    SDL_GPUBufferCreateInfo vbci{SDL_GPU_BUFFERUSAGE_VERTEX, new_cap, 0};
    SDL_GPUTransferBufferCreateInfo tbci{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, new_cap, 0};
    spr_vbuf_ = SDL_CreateGPUBuffer(device_, &vbci);
    spr_tbuf_ = SDL_CreateGPUTransferBuffer(device_, &tbci);
    spr_cap_bytes_ = (spr_vbuf_ && spr_tbuf_) ? new_cap : 0;
    return spr_cap_bytes_ >= byte_size;
}

void GpuRenderer::render_frame(
    const OrbitCamera& cam,
    std::span<const GpuDrawCall> draws,
    const float clear_rgb[3],
    const float light_dir[3],
    float near_plane,
    float far_plane,
    const UiBatch* ui_overlay,
    std::span<const UiSpriteDraw> sprites
) {
    if (!ready()) return;

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device_);
    if (!cmd) return;

    SDL_GPUTexture* swap_tex = nullptr;
    Uint32 sw = 0, sh = 0;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window_, &swap_tex, &sw, &sh) || !swap_tex) {
        SDL_SubmitGPUCommandBuffer(cmd);
        return;
    }

    if (!ensure_depth_texture(sw, sh)) {
        SDL_SubmitGPUCommandBuffer(cmd);
        return;
    }

    // Upload 2D UI overlay vertices before starting the render pass.
    uint32_t ui_vert_count = 0;
    if (ui_overlay && pipe_ui_ && !ui_overlay->vertices.empty()) {
        const uint32_t ui_bytes = static_cast<uint32_t>(ui_overlay->vertices.size() * sizeof(UiVertex));
        if (ensure_ui_buffer(ui_bytes)) {
            void* mapped = SDL_MapGPUTransferBuffer(device_, ui_tbuf_, true);
            if (mapped) {
                std::memcpy(mapped, ui_overlay->vertices.data(), ui_bytes);
                SDL_UnmapGPUTransferBuffer(device_, ui_tbuf_);
                SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
                SDL_GPUTransferBufferLocation src{ui_tbuf_, 0};
                SDL_GPUBufferRegion dst{ui_vbuf_, 0, ui_bytes};
                SDL_UploadToGPUBuffer(copy, &src, &dst, true);
                SDL_EndGPUCopyPass(copy);
                ui_vert_count = static_cast<uint32_t>(ui_overlay->vertices.size());
            }
        }
    }

    float vp[16];
    build_view_proj(cam, static_cast<float>(sw), static_cast<float>(sh), near_plane, far_plane, vp);

    SDL_GPUColorTargetInfo color_target{};
    color_target.texture = swap_tex;
    color_target.clear_color = {clear_rgb[0], clear_rgb[1], clear_rgb[2], 1.0f};
    color_target.load_op = SDL_GPU_LOADOP_CLEAR;
    color_target.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo depth_target{};
    depth_target.texture = depth_tex_;
    depth_target.clear_depth = 1.0f;
    depth_target.load_op = SDL_GPU_LOADOP_CLEAR;
    depth_target.store_op = SDL_GPU_STOREOP_DONT_CARE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &color_target, 1, &depth_target);

    for (const auto& dc : draws) {
        if (!dc.mesh || !dc.mesh->vbuf || !dc.mesh->ibuf || dc.mesh->index_count == 0) continue;

        SDL_GPUGraphicsPipeline* pipe = dc.wireframe
            ? pipe_wire_
            : (dc.double_sided ? pipe_solid_2s_ : pipe_solid_cull_);
        SDL_BindGPUGraphicsPipeline(pass, pipe);

        VsUniforms vu{};
        std::memcpy(vu.model, dc.model, sizeof(vu.model));
        mat4_mul(vp, dc.model, vu.mvp);
        SDL_PushGPUVertexUniformData(cmd, 0, &vu, sizeof(vu));

        FsUniforms fu{};
        std::memcpy(fu.tint, dc.tint, sizeof(fu.tint));
        fu.light_dir[0] = light_dir[0];
        fu.light_dir[1] = light_dir[1];
        fu.light_dir[2] = light_dir[2];
        fu.light_dir[3] = dc.double_sided ? 1.0f : 0.0f;
        fu.params[0] = dc.alpha_cutout ? 1.0f : 0.0f;
        fu.params[1] = dc.wireframe ? 1.0f : 0.0f;
        SDL_PushGPUFragmentUniformData(cmd, 0, &fu, sizeof(fu));

        SDL_GPUBufferBinding vbind{dc.mesh->vbuf, 0};
        SDL_GPUBufferBinding ibind{dc.mesh->ibuf, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &vbind, 1);
        SDL_BindGPUIndexBuffer(pass, &ibind, SDL_GPU_INDEXELEMENTSIZE_32BIT);

        const GpuTexture* tex = (dc.texture && dc.texture->tex) ? dc.texture : &white_tex_;
        SDL_GPUTextureSamplerBinding tbind{tex->tex, sampler_};
        SDL_BindGPUFragmentSamplers(pass, 0, &tbind, 1);

        SDL_DrawGPUIndexedPrimitives(pass, dc.mesh->index_count, 1, 0, 0, 0);
    }

    SDL_EndGPURenderPass(pass);

    // Upload 2D UI sprite quads (real UI.package DDS atlas slices) before starting render passes.
    struct SpriteVert { float x, y, u, v, r, g, b, a; };
    std::vector<SpriteVert> spr_verts;
    bool spr_uploaded = false;
    if (!sprites.empty() && pipe_sprite_) {
        int ww = static_cast<int>(sw), wh = static_cast<int>(sh);
        SDL_GetWindowSize(window_, &ww, &wh);
        const float fw = std::max(1.0f, static_cast<float>(ww));
        const float fh = std::max(1.0f, static_cast<float>(wh));
        spr_verts.reserve(sprites.size() * 6);
        for (const auto& s : sprites) {
            const float x0 = (s.x / fw) * 2.0f - 1.0f;
            const float y0 = 1.0f - (s.y / fh) * 2.0f;
            const float x1 = ((s.x + s.w) / fw) * 2.0f - 1.0f;
            const float y1 = 1.0f - ((s.y + s.h) / fh) * 2.0f;
            spr_verts.push_back({x0, y0, s.u0, s.v0, s.tint[0], s.tint[1], s.tint[2], s.tint[3]});
            spr_verts.push_back({x1, y0, s.u1, s.v0, s.tint[0], s.tint[1], s.tint[2], s.tint[3]});
            spr_verts.push_back({x1, y1, s.u1, s.v1, s.tint[0], s.tint[1], s.tint[2], s.tint[3]});
            spr_verts.push_back({x0, y0, s.u0, s.v0, s.tint[0], s.tint[1], s.tint[2], s.tint[3]});
            spr_verts.push_back({x1, y1, s.u1, s.v1, s.tint[0], s.tint[1], s.tint[2], s.tint[3]});
            spr_verts.push_back({x0, y1, s.u0, s.v1, s.tint[0], s.tint[1], s.tint[2], s.tint[3]});
        }
        const uint32_t sbytes = static_cast<uint32_t>(spr_verts.size() * sizeof(SpriteVert));
        if (sbytes > 0 && ensure_sprite_buffer(sbytes)) {
            void* mapped = SDL_MapGPUTransferBuffer(device_, spr_tbuf_, true);
            if (mapped) {
                std::memcpy(mapped, spr_verts.data(), sbytes);
                SDL_UnmapGPUTransferBuffer(device_, spr_tbuf_);
                SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
                SDL_GPUTransferBufferLocation src{spr_tbuf_, 0};
                SDL_GPUBufferRegion dst{spr_vbuf_, 0, sbytes};
                SDL_UploadToGPUBuffer(copy, &src, &dst, true);
                SDL_EndGPUCopyPass(copy);
                spr_uploaded = true;
            }
        }
    }

    // Optional alpha-blended 2D textured sprites pass (real UI.package DDS atlases).
    if (spr_uploaded && pipe_sprite_ && spr_vbuf_) {
        SDL_GPUColorTargetInfo sp_ct{};
        sp_ct.texture = swap_tex;
        sp_ct.load_op = SDL_GPU_LOADOP_LOAD;
        sp_ct.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* spass = SDL_BeginGPURenderPass(cmd, &sp_ct, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(spass, pipe_sprite_);
        SDL_GPUBufferBinding svb{spr_vbuf_, 0};
        SDL_BindGPUVertexBuffers(spass, 0, &svb, 1);
        for (size_t i = 0; i < sprites.size(); ++i) {
            const GpuTexture* tex = (sprites[i].texture && sprites[i].texture->tex) ? sprites[i].texture : &white_tex_;
            SDL_GPUTextureSamplerBinding tb{tex->tex, sampler_};
            SDL_BindGPUFragmentSamplers(spass, 0, &tb, 1);
            SDL_DrawGPUPrimitives(spass, 6, 1, static_cast<Uint32>(i * 6), 0);
        }
        SDL_EndGPURenderPass(spass);
    }

    // Optional alpha-blended 2D screen-space UI overlay pass on top of the 3D scene.
    if (ui_vert_count > 0 && pipe_ui_ && ui_vbuf_) {
        SDL_GPUColorTargetInfo ui_ct{};
        ui_ct.texture = swap_tex;
        ui_ct.load_op = SDL_GPU_LOADOP_LOAD;
        ui_ct.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* upass = SDL_BeginGPURenderPass(cmd, &ui_ct, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(upass, pipe_ui_);
        SDL_GPUBufferBinding uvb{ui_vbuf_, 0};
        SDL_BindGPUVertexBuffers(upass, 0, &uvb, 1);
        SDL_DrawGPUPrimitives(upass, ui_vert_count, 1, 0, 0);
        SDL_EndGPURenderPass(upass);
    }

    SDL_SubmitGPUCommandBuffer(cmd);
}

} // namespace opents4::render
