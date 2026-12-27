// src/assets/rle.hpp
//
// Clean-room decoder for Sims 4 RLE2 (0x3453CF95) compressed DXT5/BC3 textures
// used for Create-A-Sim diffuse maps (clothing, hair, accessories, skin overlays).

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

constexpr uint32_t kResourceTypeRle2 = 0x3453CF95u;
constexpr uint32_t kResourceTypeRles = 0xBA856C78u;

struct Rle2Header {
    uint16_t width = 0;
    uint16_t height = 0;
    uint16_t mip_count = 0;
};

// Decode mip 0 of an EA RLE2 ("DXT5" + "RLE2") resource into tightly-packed
// RGBA8 pixels (`width * height * 4` bytes).
[[nodiscard]] bool decode_rle2_rgba(
    std::span<const uint8_t> data,
    Rle2Header& header_out,
    std::vector<uint8_t>& rgba_out,
    std::string& error
);

} // namespace opents4::assets
