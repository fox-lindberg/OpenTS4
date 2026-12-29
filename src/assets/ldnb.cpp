// src/assets/ldnb.cpp
//
// Implementation of the clean-room Sims 4 LDNB v3 (BNDL) container parser.
// Matches the exact bounds checks and 24-bit BE offset footer layout verified
// in research/ldnb_v3_format_1_130_87.md.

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

inline uint64_t read_u64_le(const uint8_t* p) noexcept {
    return static_cast<uint64_t>(read_u32_le(p))
         | (static_cast<uint64_t>(read_u32_le(p + 4)) << 32);
}

inline uint32_t read_u24_be(const uint8_t* p) noexcept {
    return (static_cast<uint32_t>(p[0]) << 16)
         | (static_cast<uint32_t>(p[1]) << 8)
         | static_cast<uint32_t>(p[2]);
}

} // namespace

const LdnbEntry* LdnbArchive::find_section(uint64_t key) const noexcept {
    for (const auto& e : entries) {
        if (e.key == key) return &e;
    }
    return nullptr;
}

std::span<const uint8_t> LdnbArchive::slice(
    std::span<const uint8_t> data,
    const LdnbEntry& entry
) const noexcept {
    const size_t end = static_cast<size_t>(entry.offset) + static_cast<size_t>(entry.length);
    if (entry.offset > data.size() || end > data.size()) {
        return {};
    }
    return data.subspan(entry.offset, entry.length);
}

bool parse_ldnb(
    std::span<const uint8_t> data,
    LdnbArchive& out,
    std::string& error
) {
    out = {};
    if (data.size() < 0x28 || std::memcmp(data.data(), "LDNB", 4) != 0) {
        error = "Invalid LDNB magic or payload smaller than 40-byte v3 header";
        return false;
    }

    const uint32_t total = static_cast<uint32_t>(data.size());
    out.version = read_u32_le(data.data() + 0x04);
    out.table_count = read_u32_le(data.data() + 0x10);
    out.table_offset = read_u32_le(data.data() + 0x14);
    out.string_table_offset = read_u32_le(data.data() + 0x18); // footer_off
    out.header_size = read_u32_le(data.data() + 0x1C);
    out.table_b_count = read_u32_le(data.data() + 0x20);
    out.table_b_offset = read_u32_le(data.data() + 0x24);

    // Exact bounds checks matching Simulation.dylib LDNB v3 validator.
    const uint32_t n = out.table_count;
    const uint32_t footer_off = out.string_table_offset;
    if (n > total || (out.table_offset & 7u) != 0 || out.table_offset > total) {
        error = "LDNB v3 header alignment or count out of bounds";
        return false;
    }
    if (static_cast<uint64_t>(n) * 8ULL > static_cast<uint64_t>(total - out.table_offset)) {
        error = "LDNB v3 Table A out of bounds";
        return false;
    }
    if (footer_off > total || (total - footer_off) < static_cast<uint64_t>(n) * 3ULL + 3ULL) {
        error = "LDNB v3 offset footer truncated";
        return false;
    }
    if (out.header_size > total) {
        error = "LDNB v3 header_size out of bounds";
        return false;
    }

    // Read (N + 1) packed 24-bit big-endian offsets relative to header_size.
    std::vector<uint32_t> sec_offs(static_cast<size_t>(n) + 1);
    for (uint32_t i = 0; i <= n; ++i) {
        sec_offs[i] = read_u24_be(data.data() + footer_off + static_cast<size_t>(i) * 3);
    }

    // Read Table B sorted (u64 key, u32 section_index) entries when present.
    const uint64_t tb_needed = static_cast<uint64_t>(n) * 12ULL;
    const bool has_table_b = out.table_b_offset <= footer_off &&
                             tb_needed <= static_cast<uint64_t>(footer_off - out.table_b_offset);

    out.entries.reserve(n);
    if (has_table_b) {
        for (uint32_t i = 0; i < n; ++i) {
            const uint8_t* p = data.data() + out.table_b_offset + static_cast<size_t>(i) * 12;
            const uint64_t key = read_u64_le(p);
            const uint32_t idx = read_u32_le(p + 8);
            if (idx >= n) continue;
            const uint32_t rel0 = sec_offs[idx];
            const uint32_t rel1 = sec_offs[idx + 1];
            const uint32_t abs0 = out.header_size + rel0;
            const uint32_t len = (rel1 >= rel0) ? (rel1 - rel0) : 0u;
            if (static_cast<size_t>(abs0) + static_cast<size_t>(len) > data.size()) continue;
            out.entries.push_back({key, idx, abs0, len});
        }
    } else {
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t rel0 = sec_offs[i];
            const uint32_t rel1 = sec_offs[i + 1];
            const uint32_t abs0 = out.header_size + rel0;
            const uint32_t len = (rel1 >= rel0) ? (rel1 - rel0) : 0u;
            if (static_cast<size_t>(abs0) + static_cast<size_t>(len) > data.size()) continue;
            out.entries.push_back({0ULL, i, abs0, len});
        }
    }
    return true;
}

bool parse_ldnb_floor_dims(
    const LdnbArchive& archive,
    std::span<const uint8_t> data,
    LdnbFloorDims& out
) noexcept {
    out = {};
    const LdnbEntry* fm = archive.find_section(kLdnbKeyFloorManager);
    if (!fm) return false;
    const auto s = archive.slice(data, *fm);
    if (s.size() < 7) return false;
    out.version = read_u32_le(s.data());
    out.width = s[4];
    out.depth = s[5];
    out.num_levels = s[6];
    return out.width > 0 && out.depth > 0 && out.num_levels > 0;
}

} // namespace opents4::assets
