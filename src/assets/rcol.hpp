// src/assets/rcol.hpp
//
// Read-only parser for Sims 4 RCOL (Resource Collection) containers used by
// MODL, MLOD, MATD, FTPT, and related 3D/geometry resources. Extracts chunk
// boundaries, public/external TGI counts, and 4-byte chunk tags (e.g. 'MODL',
// 'VBUF', 'IBUF', 'MATD').

#pragma once

#include "core/hash.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

struct RcolChunk {
    uint32_t position = 0;          // Byte offset inside the RCOL payload.
    uint32_t length = 0;            // Byte length of this chunk.
    std::array<char, 4> tag{};      // First 4 bytes (ASCII tag when printable).
    uint32_t version = 0;           // Chunk version stored at +4 (when length >= 8).

    [[nodiscard]] std::string tag_string() const;
};

class RcolFile {
public:
    RcolFile() = default;

    // Parse an uncompressed RCOL resource payload.
    [[nodiscard]] bool parse(std::span<const uint8_t> data, std::string& error);

    [[nodiscard]] uint32_t version() const noexcept { return version_; }
    [[nodiscard]] uint32_t public_chunk_count() const noexcept { return public_chunk_count_; }
    [[nodiscard]] uint32_t external_ref_count() const noexcept { return external_ref_count_; }
    [[nodiscard]] const std::vector<core::TgiKey>& chunk_tgis() const noexcept { return chunk_tgis_; }
    [[nodiscard]] const std::vector<core::TgiKey>& external_refs() const noexcept { return external_refs_; }
    [[nodiscard]] const std::vector<RcolChunk>& chunks() const noexcept { return chunks_; }

private:
    uint32_t version_ = 0;
    uint32_t public_chunk_count_ = 0;
    uint32_t external_ref_count_ = 0;
    std::vector<core::TgiKey> chunk_tgis_;
    std::vector<core::TgiKey> external_refs_;
    std::vector<RcolChunk> chunks_;
};

} // namespace opents4::assets
