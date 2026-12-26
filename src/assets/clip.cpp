// src/assets/clip.cpp
//
// Implementation of the clean-room Sims 4 CLIP (0x6B20C4F3) header decoder.

#include "assets/clip.hpp"

#include <cstring>

namespace opents4::assets {

namespace {

inline uint32_t read_u32_le(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}

inline float read_f32_le(const uint8_t* p) noexcept {
    const uint32_t b = read_u32_le(p);
    float v = 0.0f;
    std::memcpy(&v, &b, sizeof(v));
    return v;
}

} // namespace

bool decode_clip_header(
    std::span<const uint8_t> data,
    ClipHeader& out,
    std::string& error
) {
    out = {};
    if (data.size() < 20) {
        error = "CLIP payload too small";
        return false;
    }

    // Standard TS4 CLIP resources begin with a 4-byte tag (e.g. 'CLIP' or '_S3_') and version.
    out.format_tag = read_u32_le(data.data() + 0);
    out.version = read_u32_le(data.data() + 4);

    if (std::memcmp(data.data(), "CLIP", 4) == 0 || std::memcmp(data.data(), "_S3_", 4) == 0) {
        // Parse compact duration / tick / channel fields when present.
        out.duration_seconds = read_f32_le(data.data() + 8);
        out.tick_count = read_u32_le(data.data() + 12);
        out.channel_count = read_u32_le(data.data() + 16);
        if (data.size() >= 24) {
            const uint32_t name_len = read_u32_le(data.data() + 20);
            if (name_len > 0 && name_len < 256 && 24 + static_cast<size_t>(name_len) <= data.size()) {
                out.clip_name.assign(reinterpret_cast<const char*>(data.data() + 24), name_len);
            }
        }
        return true;
    }

    error = "Unrecognized CLIP header tag";
    return false;
}

} // namespace opents4::assets
