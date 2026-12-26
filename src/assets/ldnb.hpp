// src/assets/ldnb.hpp
//
// Clean-room container parser for Sims 4 LDNB v3 (Lot Data Binary) stored inside
// ZoneObjectData.architecture_data (field 2 of save resource 0x00000006).
// Exposes the header metadata, embedded resource chunk table, and raw slices
// so floor/wall/room/roof decoders can inspect every architectural section.

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

struct LdnbEntry {
    uint32_t offset = 0;
    uint32_t length = 0;
};

struct LdnbArchive {
    uint32_t version = 0;
    uint32_t table_count = 0;
    uint32_t table_offset = 0;
    uint32_t string_table_offset = 0;
    std::vector<LdnbEntry> entries;
};

// Parse an LDNB v3 header and section offset table (bounds-checked).
[[nodiscard]] bool parse_ldnb(
    std::span<const uint8_t> data,
    LdnbArchive& out,
    std::string& error
);

} // namespace opents4::assets
