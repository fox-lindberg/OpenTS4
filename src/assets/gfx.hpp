// src/assets/gfx.hpp
//
// Clean-room Scaleform GFX / SWF header parser for The Sims 4 UI resources
// (type 0x62ECC59A inside UI.package). Decodes magic, Flash version, stage
// bounds (twips -> pixels), frame rate, frame count, and embedded .dds refs.

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

constexpr uint32_t kResourceTypeGfx = 0x62ECC59Au;
constexpr uint32_t kResourceTypeDds = 0x00B2D882u;

struct GfxHeader {
    std::string magic;              // "GFX", "CFX", "FWS", or "CWS"
    uint8_t version = 0;            // Flash / Scaleform version (TS4 uses 15)
    uint32_t file_length = 0;       // Uncompressed length declared in header
    float stage_width = 0.0f;       // Pixels (twips / 20)
    float stage_height = 0.0f;      // Pixels (twips / 20)
    float frame_rate = 0.0f;        // FPS (8.8 fixed-point)
    uint16_t frame_count = 0;
    std::vector<std::string> dds_refs; // Embedded *.dds sprite sheet references
};

// Parse the header and scan for embedded *.dds references in an uncompressed GFX/SWF payload.
[[nodiscard]] bool parse_gfx_header(
    std::span<const uint8_t> data,
    GfxHeader& out,
    std::string& error
);

} // namespace opents4::assets
