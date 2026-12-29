// src/assets/lrle.hpp
//
// Clean-room decoder for Sims 4 LRLE (0x2BC04EDF) V002 palette-indexed RLE
// textures (skin tones, overlays, CAS layers).
//
// Verified across 2,893 / 2,893 V002 textures (26,037 / 26,037 mips) in
// research/lrle_v002_opcodes_1_130_87.md. Only 3 LEB128 opcodes exist:
//   (tok & 7) == 2: solid repeat (tok >> 3) with u8 palette index
//   (tok & 7) == 4: solid repeat (tok >> 3) with u16 LE palette index
//   (tok & 3) == 1: literal run  (tok >> 2) of LEB128 palette indices

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

constexpr uint32_t kResourceTypeLrle = 0x2BC04EDFu;

struct LrleHeader {
    uint32_t version = 0; // 0 = v0, 0x32303056 = "V002"
    uint16_t width = 0;
    uint16_t height = 0;
    uint32_t mip_count = 0;
    uint32_t palette_count = 0;
};

// Decode mip 0 of an LRLE V002 resource into tightly-packed RGBA8 pixels
// (`width * height * 4` bytes).
[[nodiscard]] bool decode_lrle_rgba(
    std::span<const uint8_t> data,
    LrleHeader& header_out,
    std::vector<uint8_t>& rgba_out,
    std::string& error
);

} // namespace opents4::assets
