// src/assets/compression.hpp
//
// DBPF payload compression codecs used by The Sims 4 packages:
// uncompressed raw bytes, standard zlib (0x5A42), and EA RefPack/QFS (0xFFFF).

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

// Standard DBPF 2.1 compression type tags stored in each index entry.
enum class CompressionType : uint16_t {
    Uncompressed = 0x0000,
    Zlib         = 0x5A42,
    Deleted      = 0xFFE0,
    RefPack      = 0xFFFF,
};

// Human-readable name for CLI reporting and diagnostics.
[[nodiscard]] const char* compression_type_name(uint16_t raw_type) noexcept;

// Decompress a single DBPF payload into `output`.
// Returns true on success; populates `error` on malformed or unsupported data.
[[nodiscard]] bool decompress_payload(
    uint16_t compression_type,
    std::span<const uint8_t> input,
    uint32_t expected_size,
    std::vector<uint8_t>& output,
    std::string& error
);

// Decode an EA RefPack (QFS) LZ77 stream directly.
[[nodiscard]] bool decompress_refpack(
    std::span<const uint8_t> input,
    uint32_t expected_size,
    std::vector<uint8_t>& output,
    std::string& error
);

} // namespace opents4::assets
