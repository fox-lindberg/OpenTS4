// src/assets/matd.cpp
//
// Bounds-checked parser for Sims 4 RCOL MATD v259 / MTRL parameter blocks.

#include "assets/matd.hpp"

#include <cstring>

namespace opents4::assets {

namespace {

inline uint32_t read_u32_le(const uint8_t* ptr) noexcept {
    return static_cast<uint32_t>(ptr[0])
         | (static_cast<uint32_t>(ptr[1]) << 8)
         | (static_cast<uint32_t>(ptr[2]) << 16)
         | (static_cast<uint32_t>(ptr[3]) << 24);
}

inline uint64_t read_u64_le(const uint8_t* ptr) noexcept {
    return static_cast<uint64_t>(read_u32_le(ptr))
         | (static_cast<uint64_t>(read_u32_le(ptr + 4)) << 32);
}

inline float read_f32_le(const uint8_t* ptr) noexcept {
    const uint32_t bits = read_u32_le(ptr);
    float v = 0.0f;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

inline bool resolve_matd_tex_key(
    std::span<const uint8_t> chunk,
    const std::vector<core::TgiKey>& rcol_external_refs,
    const MatdField& f,
    size_t data_pos,
    core::TgiKey& out_key,
    uint32_t* out_ref_idx = nullptr
) noexcept {
    if (f.data_type == 4 && f.count >= 4 && data_pos + 16 <= chunk.size()) {
        // Inline ITG resource key (instance u64, type u32, group u32).
        const uint64_t inst = read_u64_le(chunk.data() + data_pos);
        const uint32_t type = read_u32_le(chunk.data() + data_pos + 8);
        const uint32_t group = read_u32_le(chunk.data() + data_pos + 12);
        if (inst != 0) {
            out_key = {type, group, inst};
            return true;
        }
    } else if (f.count >= 1 && data_pos + 4 <= chunk.size()) {
        const uint32_t idx = read_u32_le(chunk.data() + data_pos);
        if (out_ref_idx) *out_ref_idx = idx;
        if (idx < rcol_external_refs.size() && rcol_external_refs[idx].instance != 0) {
            out_key = rcol_external_refs[idx];
            return true;
        }
    }
    return false;
}

} // namespace

bool decode_matd_chunk(
    std::span<const uint8_t> chunk,
    const std::vector<core::TgiKey>& rcol_external_refs,
    DecodedMatd& out,
    std::string& error
) {
    out = {};
    if (chunk.size() < 44) {
        error = "MATD chunk too small";
        return false;
    }
    if (std::memcmp(chunk.data(), "MATD", 4) != 0) {
        error = "Invalid MATD tag";
        return false;
    }

    out.name_hash = read_u32_le(chunk.data() + 0x08);
    out.shader_hash = read_u32_le(chunk.data() + 0x0C);

    // Find embedded 'MTRL' header (typically at offset 0x1C for MATD v259).
    size_t mtrl_off = 0x1C;
    if (mtrl_off + 16 > chunk.size() || std::memcmp(chunk.data() + mtrl_off, "MTRL", 4) != 0) {
        error = "MATD missing MTRL block at expected offset";
        return false;
    }

    const uint32_t field_count = read_u32_le(chunk.data() + mtrl_off + 12);
    if (field_count > 512) {
        error = "MTRL field count out of bounds";
        return false;
    }
    if (mtrl_off + 16 + static_cast<size_t>(field_count) * 16 > chunk.size()) {
        error = "MTRL field table truncated";
        return false;
    }

    out.fields.reserve(field_count);
    for (uint32_t i = 0; i < field_count; ++i) {
        const uint8_t* fp = chunk.data() + mtrl_off + 16 + i * 16;
        MatdField f{};
        f.name_hash = read_u32_le(fp + 0);
        f.data_type = read_u32_le(fp + 4);
        f.count = read_u32_le(fp + 8);
        f.offset = read_u32_le(fp + 12);
        out.fields.push_back(f);

        const size_t data_pos = mtrl_off + f.offset;
        if (f.name_hash == kMatdDiffuseMapHash) {
            if (resolve_matd_tex_key(chunk, rcol_external_refs, f, data_pos, out.diffuse_key, &out.diffuse_ref_index)) {
                out.has_diffuse_map = true;
            }
        } else if (f.name_hash == kMatdNormalMapHash) {
            if (resolve_matd_tex_key(chunk, rcol_external_refs, f, data_pos, out.normal_key)) {
                out.has_normal_map = true;
            }
        } else if (f.name_hash == kMatdSpecularMapHash) {
            if (resolve_matd_tex_key(chunk, rcol_external_refs, f, data_pos, out.specular_key)) {
                out.has_specular_map = true;
            }
        } else if (f.name_hash == kMatdDiffuseHash && f.data_type == 1 && f.count >= 3 &&
                   data_pos + 12 <= chunk.size()) {
            out.diffuse_color = {
                read_f32_le(chunk.data() + data_pos + 0),
                read_f32_le(chunk.data() + data_pos + 4),
                read_f32_le(chunk.data() + data_pos + 8),
            };
            out.has_diffuse_color = true;
        }
    }

    return true;
}

} // namespace opents4::assets
