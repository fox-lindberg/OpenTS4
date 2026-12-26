// src/assets/ldnb.cpp
//
// Implementation of the clean-room Sims 4 LDNB v3 container parser.

#include "assets/ldnb.hpp"

#include <cstring>

namespace opents4::assets {

namespace {

inline uint32_t read_u32_le(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0])
         | (static_cast<uint32_t>(p[1]) << 8)
         | (static_cast<uint32_t>(p[2]) << 16)
         | (static_cast<uint32_t>(p[3]) << 24);
}

} // namespace

bool parse_ldnb(
    std::span<const uint8_t> data,
    LdnbArchive& out,
    std::string& error
) {
    out = {};
    if (data.size() < 0x20 || std::memcmp(data.data(), "LDNB", 4) != 0) {
        error = "Invalid LDNB magic or payload too small";
        return false;
    }

    out.version = read_u32_le(data.data() + 0x04);
    out.table_count = read_u32_le(data.data() + 0x10);
    out.table_offset = read_u32_le(data.data() + 0x14);
    out.string_table_offset = read_u32_le(data.data() + 0x18);

    if (out.table_offset > data.size() || out.string_table_offset > data.size()) {
        error = "LDNB table offsets out of bounds";
        return false;
    }

    // Parse compact section entries when present between string_table_offset and EOF.
    const size_t max_entries = out.table_count < 4096 ? out.table_count : 4096;
    out.entries.reserve(max_entries);
    for (uint32_t i = 0; i < max_entries; ++i) {
        const size_t off = static_cast<size_t>(out.table_offset) + static_cast<size_t>(i) * 8;
        if (off + 8 > data.size()) break;
        const uint32_t val = read_u32_le(data.data() + off);
        const uint32_t len = read_u32_le(data.data() + off + 4);
        out.entries.push_back({val, len});
    }
    return true;
}

} // namespace opents4::assets
