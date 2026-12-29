// src/gfx/compacted_font.hpp
//
// Clean-room parser and font-substitute mapper for Scaleform DefineCompactedFont
// (tag 1005) entries inside The Sims 4's shared font movie
// (UI.package, type 0x62ECC59A, instance 0x5c7cb2846f0fca7a).
//
// Maps the 8 text fonts to real system TTF/TTC substitutes and wraps
// "Sims4 Symbols" (font_id=7, 13,866 B) as a runtime DefineFont3 (tag 75)
// record ready for a Ruffle .gfx -> SWF shim.

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::gfx {

constexpr uint32_t kResourceTypeGfxMovie = 0x62ECC59Au;
constexpr uint64_t kSharedFontMovieInstance = 0x5c7cb2846f0fca7aULL;
constexpr uint16_t kTagDefineFont3 = 75u;
constexpr uint16_t kTagDefineCompactedFont = 1005u;

struct CompactedFontEntry {
    uint16_t font_id = 0;
    std::string family_name;
    std::vector<uint8_t> outline_payload; // Raw bytes after null-terminated family name
    std::string substitute_ttf_path;      // Resolved system TTF/TTC path (empty for icon font)
    bool is_symbol_font = false;          // True for font_id=7 ("Sims4 Symbols")
};

// Parse all DefineCompactedFont (tag 1005) entries from a raw GFX movie buffer
// and resolve real macOS system font substitutes for the 8 text fonts.
[[nodiscard]] bool parse_compacted_fonts(
    std::span<const uint8_t> gfx_bytes,
    std::vector<CompactedFontEntry>& out,
    std::string& error
);

// Resolve a real system TTF/TTC substitute path for a TS4 UI font family name.
// Returns empty string for "Sims4 Symbols" or if no matching system font exists.
[[nodiscard]] std::string resolve_system_font_substitute(const std::string& family_name);

// Emit a SWF DefineFont3 (tag 75) payload wrapping a CompactedFontEntry so
// downstream SWF hosts (e.g., Ruffle) can identify font_id, family name, and
// raw outline data without encountering unknown Scaleform tag 1005.
[[nodiscard]] std::vector<uint8_t> build_define_font3_stub(const CompactedFontEntry& entry);

} // namespace opents4::gfx
