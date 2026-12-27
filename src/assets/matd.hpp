// src/assets/matd.hpp
//
// Clean-room parser for Sims 4 RCOL MATD v259 / MTRL material chunks.
// Extracts material shader hashes, DiffuseMap (0x6CC0FD85) TGI/index references,
// UVScales, and diffuse tint color for textured 3D rendering.

#pragma once

#include "core/hash.hpp"
#include "core/math.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

// Standard FNV32 parameter hashes inside Sims 4 MATD/MTRL blocks.
constexpr uint32_t kMatdDiffuseMapHash = 0x6CC0FD85u;
constexpr uint32_t kMatdNormalMapHash  = 0x6E56548Au;
constexpr uint32_t kMatdSpecularMapHash = 0xAD528A60u;
constexpr uint32_t kMatdUvScalesHash   = 0x2D4F3769u;
constexpr uint32_t kMatdDiffuseHash    = 0x637DAA05u;
constexpr uint32_t kResourceTypeDst    = 0x00B2D882u;

struct MatdField {
    uint32_t name_hash = 0;
    uint32_t data_type = 0; // 1 = float, 2 = int, 4 = resource/tgi
    uint32_t count = 0;
    uint32_t offset = 0;    // Relative to 'MTRL' chunk start
};

struct DecodedMatd {
    uint32_t name_hash = 0;
    uint32_t shader_hash = 0;
    bool has_diffuse_map = false;
    core::TgiKey diffuse_key{};
    uint32_t diffuse_ref_index = 0;
    bool has_normal_map = false;
    core::TgiKey normal_key{};
    bool has_specular_map = false;
    core::TgiKey specular_key{};
    bool has_diffuse_color = false;
    core::Vec3 diffuse_color{1.0f, 1.0f, 1.0f};
    std::vector<MatdField> fields;
};

// Parse a single MATD (v259, embedded MTRL block) chunk from an RCOL payload.
[[nodiscard]] bool decode_matd_chunk(
    std::span<const uint8_t> chunk,
    const std::vector<core::TgiKey>& rcol_external_refs,
    DecodedMatd& out,
    std::string& error
);

} // namespace opents4::assets
