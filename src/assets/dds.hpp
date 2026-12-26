// src/assets/dds.hpp
//
// DDS / EA DST texture header decoder (magic 'DDS ', 128-byte header) and
// pixel decoders for uncompressed 32-bit RGBA/BGRA and BC5/ATI2 textures.

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

struct DdsHeader {
    uint32_t height = 0;
    uint32_t width = 0;
    uint32_t pitch_or_linear_size = 0;
    uint32_t mip_map_count = 0;
    uint32_t pixel_flags = 0;
    std::string fourcc;
    uint32_t rgb_bit_count = 0;
    uint32_t r_mask = 0;
    uint32_t g_mask = 0;
    uint32_t b_mask = 0;
    uint32_t a_mask = 0;
    size_t data_offset = 128;

    [[nodiscard]] bool is_dst_shuffled() const noexcept {
        return fourcc == "DST1" || fourcc == "DST3" || fourcc == "DST5";
    }
};

// Parse a 128-byte DDS/DST header from `data`. Returns false on invalid magic or size.
[[nodiscard]] bool parse_dds_header(
    std::span<const uint8_t> data,
    DdsHeader& out,
    std::string& error
);

// Decode mip 0 of an uncompressed 32-bit BGRA/RGBA or ATI2 (BC5) DDS texture
// into tightly-packed RGBA8 pixels (`width * height * 4` bytes).
[[nodiscard]] bool decode_dds_rgba(
    std::span<const uint8_t> data,
    DdsHeader& header_out,
    std::vector<uint8_t>& rgba_out,
    std::string& error
);

} // namespace opents4::assets
