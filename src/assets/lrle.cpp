// src/assets/lrle.cpp
//
// Implementation of the clean-room Sims 4 LRLE (0x2BC04EDF) V002 decoder.

#include "assets/lrle.hpp"

#include <cstring>

namespace opents4::assets {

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

inline bool read_leb128(std::span<const uint8_t> s, size_t& pos, uint64_t& out) noexcept {
    out = 0;
    uint32_t shift = 0;
    while (pos < s.size() && shift < 64) {
        const uint8_t b = s[pos++];
        out |= static_cast<uint64_t>(b & 0x7Fu) << shift;
        if ((b & 0x80u) == 0) return true;
        shift += 7;
    }
    return false;
}

inline void write_bgra_as_rgba(uint32_t bgra, uint8_t* dst) noexcept {
    dst[0] = static_cast<uint8_t>((bgra >> 16) & 0xFFu); // R
    dst[1] = static_cast<uint8_t>((bgra >> 8) & 0xFFu);  // G
    dst[2] = static_cast<uint8_t>(bgra & 0xFFu);         // B
    dst[3] = static_cast<uint8_t>((bgra >> 24) & 0xFFu); // A
}

} // namespace

bool decode_lrle_rgba(
    std::span<const uint8_t> data,
    LrleHeader& header_out,
    std::vector<uint8_t>& rgba_out,
    std::string& error
) {
    header_out = {};
    rgba_out.clear();

    if (data.size() < 20 || std::memcmp(data.data(), "LRLE", 4) != 0) {
        error = "Invalid LRLE magic or payload too small";
        return false;
    }

    const uint32_t version = read_u32_le(data.data() + 4);
    const uint16_t width = read_u16_le(data.data() + 8);
    const uint16_t height = read_u16_le(data.data() + 10);
    const uint32_t mip_count = read_u32_le(data.data() + 12);
    if (width == 0 || height == 0 || mip_count == 0 || mip_count > 32) {
        error = "LRLE invalid dimensions or mip count";
        return false;
    }

    const size_t mip_table_end = 16u + static_cast<size_t>(mip_count) * 4u;
    if (mip_table_end > data.size()) {
        error = "LRLE mip offset table truncated";
        return false;
    }

    // Only V002 ("V002" = 0x32303056) uses the global BGRA palette + 3-opcode stream.
    if (version != 0x32303056u) {
        error = "LRLE version is not V002";
        return false;
    }

    if (mip_table_end + 4u > data.size()) {
        error = "LRLE V002 palette count truncated";
        return false;
    }
    const uint32_t pal_count = read_u32_le(data.data() + mip_table_end);
    const size_t pal_off = mip_table_end + 4u;
    const size_t data_start = pal_off + static_cast<size_t>(pal_count) * 4u;
    if (data_start > data.size() || pal_count == 0) {
        error = "LRLE V002 palette table out of bounds";
        return false;
    }

    // Mip 0 byte slice inside data_start-relative stream.
    const uint32_t mip0_off = read_u32_le(data.data() + 16);
    const size_t mip0_end_rel = (mip_count > 1)
        ? read_u32_le(data.data() + 20)
        : (data.size() - data_start);
    if (mip0_off > mip0_end_rel || data_start + mip0_end_rel > data.size()) {
        error = "LRLE V002 mip 0 slice out of bounds";
        return false;
    }
    const auto stream = data.subspan(data_start + mip0_off, mip0_end_rel - mip0_off);

    const size_t total_px = static_cast<size_t>(width) * static_cast<size_t>(height);
    rgba_out.assign(total_px * 4u, 0);

    size_t pos = 0;
    size_t px_i = 0;
    while (pos < stream.size() && px_i < total_px) {
        uint64_t tok = 0;
        if (!read_leb128(stream, pos, tok)) {
            error = "LRLE V002 truncated token";
            return false;
        }
        const uint64_t op3 = tok & 0x07u;
        if (op3 == 2u) {
            // Solid repeat with 1-byte palette index.
            const uint64_t cnt = tok >> 3;
            if (pos >= stream.size()) {
                error = "LRLE V002 truncated u8 palette index";
                return false;
            }
            const uint32_t idx = stream[pos++];
            if (idx >= pal_count) {
                error = "LRLE V002 u8 palette index out of range";
                return false;
            }
            const uint32_t bgra = read_u32_le(data.data() + pal_off + static_cast<size_t>(idx) * 4u);
            for (uint64_t n = 0; n < cnt && px_i < total_px; ++n, ++px_i) {
                write_bgra_as_rgba(bgra, rgba_out.data() + px_i * 4u);
            }
        } else if (op3 == 4u) {
            // Solid repeat with 2-byte LE palette index.
            const uint64_t cnt = tok >> 3;
            if (pos + 2u > stream.size()) {
                error = "LRLE V002 truncated u16 palette index";
                return false;
            }
            const uint32_t idx = read_u16_le(stream.data() + pos);
            pos += 2;
            if (idx >= pal_count) {
                error = "LRLE V002 u16 palette index out of range";
                return false;
            }
            const uint32_t bgra = read_u32_le(data.data() + pal_off + static_cast<size_t>(idx) * 4u);
            for (uint64_t n = 0; n < cnt && px_i < total_px; ++n, ++px_i) {
                write_bgra_as_rgba(bgra, rgba_out.data() + px_i * 4u);
            }
        } else if ((tok & 0x03u) == 1u) {
            // Literal run of LEB128 palette indices.
            const uint64_t cnt = tok >> 2;
            for (uint64_t n = 0; n < cnt && px_i < total_px; ++n, ++px_i) {
                uint64_t idx = 0;
                if (!read_leb128(stream, pos, idx) || idx >= pal_count) {
                    error = "LRLE V002 literal palette index out of range";
                    return false;
                }
                const uint32_t bgra = read_u32_le(data.data() + pal_off + static_cast<size_t>(idx) * 4u);
                write_bgra_as_rgba(bgra, rgba_out.data() + px_i * 4u);
            }
        } else {
            error = "LRLE V002 unknown opcode";
            return false;
        }
    }

    header_out.version = version;
    header_out.width = width;
    header_out.height = height;
    header_out.mip_count = mip_count;
    header_out.palette_count = pal_count;
    return px_i == total_px;
}

} // namespace opents4::assets
