// src/assets/ldnb.hpp
//
// Clean-room parser for Sims 4 LDNB v3 (BNDL) keyed binary bundle container
// stored inside ZoneObjectData.architecture_data (field 2 of save 0x00000006)
// and LotTemplate.architecture (.blueprint tray lots).
//
// Verified layout (research/ldnb_v3_format_1_130_87.md):
//   [0x00..0x28): LdnbHeaderV3 (40 B LE)
//   [header_size..table_a_off): concatenated section payloads
//   [table_a_off..table_b_off): Table A (N * 8 B flags/reserved)
//   [table_b_off..footer_off):  Table B ((N + 1) * 12 B sorted key -> index)
//   [footer_off..EOF):          Offset footer ((N + 1) * 3 B 24-bit BE offsets)

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

// Well-known FNV-1 32-bit lowercase section keys inside LDNB v3 bundles.
constexpr uint64_t kLdnbKeyStairManager        = 0x0b188259ULL;
constexpr uint64_t kLdnbKeyLot                 = 0x2081b4e6ULL;
constexpr uint64_t kLdnbKeyFloorPatternLayer   = 0x251d6fdcULL;
constexpr uint64_t kLdnbKeyTerrainPaintManager = 0x2d173f89ULL;
constexpr uint64_t kLdnbKeyWaterLayer          = 0x3e0a3111ULL;
constexpr uint64_t kLdnbKeyFloorManager        = 0x44e749f6ULL;
constexpr uint64_t kLdnbKeyWallPatternLayer    = 0x69c99784ULL;
constexpr uint64_t kLdnbKeyWallGraph           = 0x7b36e0d3ULL;
constexpr uint64_t kLdnbKeyPondManager         = 0x826c8b59ULL;
constexpr uint64_t kLdnbKeyRugManager          = 0x881171f6ULL;
constexpr uint64_t kLdnbKeyLotBlockLayer       = 0x908c01c8ULL;
constexpr uint64_t kLdnbKeyCeilingPatternLayer = 0x90a9c827ULL;
constexpr uint64_t kLdnbKeyPlexManager         = 0x9118fdffULL;
constexpr uint64_t kLdnbKeyPondLayer           = 0xa276970bULL;
constexpr uint64_t kLdnbKeyRoofManager         = 0xc3d98b48ULL;
constexpr uint64_t kLdnbKeyFloorElevationLayer = 0xe17a612dULL;
constexpr uint64_t kLdnbKeyVenue               = 0xe6bbd7deULL;
constexpr uint64_t kLdnbKeyFloorPatternMap     = 0xf8b7fd69ULL;

struct LdnbEntry {
    uint64_t key = 0;
    uint32_t section_index = 0;
    uint32_t offset = 0; // Absolute byte offset inside original LDNB buffer
    uint32_t length = 0; // Exact payload length in bytes
};

struct LdnbFloorDims {
    uint32_t version = 0;
    uint8_t width = 0;
    uint8_t depth = 0;
    uint8_t num_levels = 0;
};

struct LdnbArchive {
    uint32_t version = 0;
    uint32_t table_count = 0;
    uint32_t table_offset = 0;        // Table A offset (8-byte aligned)
    uint32_t string_table_offset = 0; // Footer offset (kept for legacy callers)
    uint32_t header_size = 0;
    uint32_t table_b_count = 0;
    uint32_t table_b_offset = 0;
    std::vector<LdnbEntry> entries;

    // Look up a section entry by FNV-1 32-bit key (returns nullptr if absent).
    [[nodiscard]] const LdnbEntry* find_section(uint64_t key) const noexcept;

    // Slice raw section bytes safely from the same `data` buffer passed to parse_ldnb.
    [[nodiscard]] std::span<const uint8_t> slice(
        std::span<const uint8_t> data,
        const LdnbEntry& entry
    ) const noexcept;
};

// Parse an LDNB v3 header, Table B key index, and 24-bit BE offset footer.
[[nodiscard]] bool parse_ldnb(
    std::span<const uint8_t> data,
    LdnbArchive& out,
    std::string& error
);

// Decode lot tile dimensions (width, depth, num_levels) from FloorManager section.
[[nodiscard]] bool parse_ldnb_floor_dims(
    const LdnbArchive& archive,
    std::span<const uint8_t> data,
    LdnbFloorDims& out
) noexcept;

} // namespace opents4::assets
