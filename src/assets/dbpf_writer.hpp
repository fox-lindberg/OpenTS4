// src/assets/dbpf_writer.hpp
//
// Clean-room DBPF 2.1 package writer for safe Build/Buy save round-trips
// (Milestone B9). Writes uncompressed entries with a full 96-byte DBPF 2.1
// header and index table, always targeting a new output path so user saves
// are never overwritten in place.

#pragma once

#include "core/hash.hpp"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace opents4::assets {

struct DbpfWriteEntry {
    core::TgiKey key{};
    std::vector<uint8_t> data;
};

class DbpfWriter {
public:
    void add_entry(const core::TgiKey& key, std::span<const uint8_t> data);
    [[nodiscard]] size_t entry_count() const noexcept { return entries_.size(); }

    // Write all queued entries to a valid DBPF 2.1 archive at `output_path`.
    [[nodiscard]] bool write(
        const std::filesystem::path& output_path,
        std::string& error
    ) const;

private:
    std::vector<DbpfWriteEntry> entries_;
};

} // namespace opents4::assets
