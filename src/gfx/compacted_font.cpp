// src/gfx/compacted_font.cpp
//
// Implementation of the DefineCompactedFont (tag 1005) parser and system font mapper.

#include "gfx/compacted_font.hpp"

#include <cstring>
#include <filesystem>

namespace opents4::gfx {

namespace {

inline uint16_t read_u16_le(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline uint32_t read_u32_le(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}

std::string first_existing(std::initializer_list<const char*> candidates) {
    std::error_code ec;
    for (const char* path : candidates) {
        if (std::filesystem::is_regular_file(path, ec)) {
            return path;
        }
    }
    return {};
}

} // namespace

std::string resolve_system_font_substitute(const std::string& family_name) {
    // Icon / Simoleon font is wrapped as DefineFont3 rather than substituted.
    if (family_name == "Sims4 Symbols") {
        return {};
    }
    if (family_name.find("Bold") != std::string::npos) {
        return first_existing({
            "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
        });
    }
    if (family_name.find("Korean") != std::string::npos) {
        return first_existing({
            "/System/Library/Fonts/AppleSDGothicNeo.ttc",
            "/System/Library/Fonts/Supplemental/AppleGothic.ttf",
        });
    }
    if (family_name.find("AR Hei") != std::string::npos) {
        return first_existing({
            "/System/Library/Fonts/STHeiti Light.ttc",
            "/System/Library/Fonts/Hiragino Sans GB.ttc",
        });
    }
    if (family_name.find("ゴシック") != std::string::npos) {
        return first_existing({
            "/System/Library/Fonts/Hiragino Sans GB.ttc",
            "/System/Library/Fonts/STHeiti Light.ttc",
        });
    }
    if (family_name.find("Medium") != std::string::npos) {
        return first_existing({
            "/System/Library/Fonts/SFNS.ttf",
            "/System/Library/Fonts/Helvetica.ttc",
            "/System/Library/Fonts/Supplemental/Arial.ttf",
        });
    }
    return first_existing({
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Helvetica.ttc",
        "/System/Library/Fonts/SFNS.ttf",
    });
}

bool parse_compacted_fonts(
    std::span<const uint8_t> gfx_bytes,
    std::vector<CompactedFontEntry>& out,
    std::string& error
) {
    out.clear();
    if (gfx_bytes.size() < 16 ||
        std::memcmp(gfx_bytes.data(), "GFX", 3) != 0) {
        error = "Invalid GFX header for compacted font extraction";
        return false;
    }

    size_t pos = 8;
    const uint8_t nbits = gfx_bytes[pos] >> 3;
    const size_t rect_bytes = (5u + static_cast<size_t>(nbits) * 4u + 7u) / 8u;
    if (pos + rect_bytes + 4u > gfx_bytes.size()) {
        error = "GFX RECT header truncated";
        return false;
    }
    pos += rect_bytes + 4u; // Skip frame_rate (u16) + frame_count (u16)

    while (pos + 2 <= gfx_bytes.size()) {
        const uint16_t th = read_u16_le(gfx_bytes.data() + pos);
        pos += 2;
        const uint16_t tag = th >> 6;
        uint32_t len = th & 0x3Fu;
        if (len == 0x3Fu) {
            if (pos + 4 > gfx_bytes.size()) {
                error = "GFX long tag length truncated";
                return false;
            }
            len = read_u32_le(gfx_bytes.data() + pos);
            pos += 4;
        }
        if (pos + len > gfx_bytes.size()) {
            error = "GFX tag payload out of bounds";
            return false;
        }

        if (tag == kTagDefineCompactedFont && len >= 3) {
            CompactedFontEntry entry{};
            entry.font_id = read_u16_le(gfx_bytes.data() + pos);
            size_t cur = pos + 2;
            const size_t tag_end = pos + len;
            while (cur < tag_end && gfx_bytes[cur] != 0) {
                entry.family_name.push_back(static_cast<char>(gfx_bytes[cur++]));
            }
            if (cur < tag_end && gfx_bytes[cur] == 0) {
                ++cur;
            }
            if (cur < tag_end) {
                entry.outline_payload.assign(
                    gfx_bytes.data() + cur,
                    gfx_bytes.data() + tag_end);
            }
            entry.is_symbol_font = (entry.font_id == 7u || entry.family_name == "Sims4 Symbols");
            if (!entry.is_symbol_font) {
                entry.substitute_ttf_path = resolve_system_font_substitute(entry.family_name);
            }
            out.push_back(std::move(entry));
        }

        if (tag == 0) break; // End tag
        pos += len;
    }

    return true;
}

std::vector<uint8_t> build_define_font3_stub(const CompactedFontEntry& entry) {
    // Minimal SWF DefineFont3 (tag 75) header carrying font_id, flags, UTF-8 name,
    // and num_glyphs=0 placeholder so SWF readers register the font slot cleanly.
    std::vector<uint8_t> body;
    body.push_back(static_cast<uint8_t>(entry.font_id & 0xFFu));
    body.push_back(static_cast<uint8_t>((entry.font_id >> 8) & 0xFFu));
    body.push_back(0x04u); // FontFlagsShiftJIS=0, WideOffsets=0, WideCodes=0, Ansi=0, SmallText=1
    body.push_back(1u);    // LanguageCode = Latin
    const uint8_t nlen = static_cast<uint8_t>(std::min<size_t>(entry.family_name.size(), 255));
    body.push_back(nlen);
    body.insert(body.end(), entry.family_name.begin(), entry.family_name.begin() + nlen);
    body.push_back(0); // NumGlyphs low
    body.push_back(0); // NumGlyphs high
    return body;
}

} // namespace opents4::gfx
