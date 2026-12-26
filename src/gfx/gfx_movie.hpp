// src/gfx/gfx_movie.hpp
//
// Clean-room Scaleform GFx v15 movie parser for The Sims 4 UI.package.
// Extracts stage metadata, background color, AS3 SymbolClass linkage names,
// DoABC2 bytecode blocks, DefineExternalImage2 (.dds atlas refs), and
// DefineSubImage (sprite UV sub-rectangles inside those real DDS atlases).

#pragma once

#include "gfx/swf_stream.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::gfx {

struct GfxSymbol {
    uint16_t character_id = 0;
    std::string class_name;
};

struct GfxExternalImage {
    uint16_t character_id = 0;
    uint16_t bitmap_format = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    std::string export_name;
    std::string filename; // e.g. "siminfoclubpanel_I1.dds"
};

struct GfxSubImage {
    uint16_t character_id = 0;
    uint16_t external_image_id = 0;
    uint16_t x1 = 0;
    uint16_t y1 = 0;
    uint16_t x2 = 0;
    uint16_t y2 = 0;
};

struct GfxAbcBlock {
    uint32_t flags = 0;
    std::string name;
    size_t bytecode_offset = 0;
    size_t bytecode_length = 0;
};

struct GfxMovie {
    std::string magic;
    uint8_t version = 0;
    uint32_t file_length = 0;
    SwfRect stage_rect{};
    float frame_rate = 0.0f;
    uint16_t frame_count = 0;
    uint8_t bg_r = 0, bg_g = 0, bg_b = 0;

    uint32_t shape_count = 0;
    uint32_t sprite_count = 0;
    uint32_t text_count = 0;
    uint32_t place_count = 0;
    uint32_t tag_count = 0;

    std::vector<GfxSymbol> symbols;
    std::vector<GfxExternalImage> external_images;
    std::vector<GfxSubImage> sub_images;
    std::vector<GfxAbcBlock> abc_blocks;
};

// Parse an uncompressed Scaleform GFX / SWF movie payload.
[[nodiscard]] bool parse_gfx_movie(
    std::span<const uint8_t> data,
    GfxMovie& out,
    std::string& error
);

} // namespace opents4::gfx
