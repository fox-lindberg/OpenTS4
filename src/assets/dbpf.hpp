// src/assets/dbpf.hpp
//
// Read-only DBPF 2.1 (.package) archive reader for The Sims 4.
// Supports constant-field index flags, O(1) TGI key lookup, and safe
// bounds-checked reading/decompression of individual resources.

#pragma once

#include "core/hash.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace opents4::assets {

// Decoded fields of the 96-byte DBPF 2.1 header.
struct DbpfHeader {
    uint32_t major_version = 0;
    uint32_t minor_version = 0;
    uint32_t index_entry_count = 0;
    uint32_t index_size = 0;
    uint64_t index_offset = 0;
    uint32_t index_flags = 0;
};

// Single resource record inside a DBPF 2.1 index table.
struct DbpfEntry {
    core::TgiKey key;
    uint32_t file_offset = 0;
    uint32_t file_size = 0;          // Stored (compressed) byte count, high bit masked off.
    uint32_t mem_size = 0;           // Uncompressed byte count.
    uint16_t compression_type = 0;   // 0x0000 raw, 0x5A42 zlib, 0xFFFF RefPack, 0xFFE0 deleted.
    uint16_t committed = 0;
    bool extended_flags = false;
};

class DbpfPackage {
public:
    DbpfPackage() = default;

    // Open and parse the header and full resource index of a .package file.
    // Returns false and sets `error` if the file is missing, truncated, or invalid.
    [[nodiscard]] bool open(const std::filesystem::path& path, std::string& error);

    [[nodiscard]] bool is_open() const noexcept { return is_open_; }
    [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }
    [[nodiscard]] uint64_t file_size() const noexcept { return total_file_size_; }
    [[nodiscard]] const DbpfHeader& header() const noexcept { return header_; }
    [[nodiscard]] const std::vector<DbpfEntry>& entries() const noexcept { return entries_; }

    // Look up an entry index by its 128-bit TGI key.
    [[nodiscard]] std::optional<size_t> find_index(const core::TgiKey& key) const;
    [[nodiscard]] const DbpfEntry* find(const core::TgiKey& key) const;

    // Read the raw (possibly compressed) bytes of an entry.
    [[nodiscard]] bool read_raw(
        const DbpfEntry& entry,
        std::vector<uint8_t>& out,
        std::string& error
    ) const;

    // Read and decompress an entry's payload according to its compression type.
    [[nodiscard]] bool read_entry(
        const DbpfEntry& entry,
        std::vector<uint8_t>& out,
        std::string& error
    ) const;

private:
    bool parse_header(std::istream& stream, std::string& error);
    bool parse_index(std::istream& stream, std::string& error);

    std::filesystem::path path_;
    mutable std::ifstream stream_;
    uint64_t total_file_size_ = 0;
    DbpfHeader header_{};
    std::vector<DbpfEntry> entries_;
    std::unordered_map<core::TgiKey, size_t, core::TgiKeyHash> key_to_index_;
    bool is_open_ = false;
};

} // namespace opents4::assets
