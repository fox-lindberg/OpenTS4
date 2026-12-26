// src/assets/dbpf_writer.cpp
//
// Implementation of the clean-room DBPF 2.1 writer (Milestone B9).

#include "assets/dbpf_writer.hpp"

#include <fstream>

namespace opents4::assets {

namespace {

inline void write_u16_le(std::ostream& os, uint16_t v) {
    const char b[2] = {
        static_cast<char>(v & 0xFFu),
        static_cast<char>((v >> 8) & 0xFFu),
    };
    os.write(b, 2);
}

inline void write_u32_le(std::ostream& os, uint32_t v) {
    const char b[4] = {
        static_cast<char>(v & 0xFFu),
        static_cast<char>((v >> 8) & 0xFFu),
        static_cast<char>((v >> 16) & 0xFFu),
        static_cast<char>((v >> 24) & 0xFFu),
    };
    os.write(b, 4);
}

} // namespace

void DbpfWriter::add_entry(const core::TgiKey& key, std::span<const uint8_t> data) {
    DbpfWriteEntry e{};
    e.key = key;
    e.data.assign(data.begin(), data.end());
    entries_.push_back(std::move(e));
}

bool DbpfWriter::write(
    const std::filesystem::path& output_path,
    std::string& error
) const {
    if (output_path.empty()) {
        error = "DBPF output path is empty";
        return false;
    }

    std::ofstream os(output_path, std::ios::binary | std::ios::trunc);
    if (!os.is_open()) {
        error = "Failed opening output DBPF file: " + output_path.string();
        return false;
    }

    // Reserve the 96-byte DBPF 2.1 header.
    const char zeros[96] = {};
    os.write(zeros, sizeof(zeros));

    std::vector<uint32_t> offsets;
    offsets.reserve(entries_.size());
    for (const auto& e : entries_) {
        offsets.push_back(static_cast<uint32_t>(os.tellp()));
        if (!e.data.empty()) {
            os.write(reinterpret_cast<const char*>(e.data.data()),
                     static_cast<std::streamsize>(e.data.size()));
        }
    }

    const uint32_t index_offset = static_cast<uint32_t>(os.tellp());
    // Index flags = 0 (all fields stored per entry: type, group, inst_hi, inst_lo, offset, file_size, mem_size, comp, unk).
    write_u32_le(os, 0u);
    for (size_t i = 0; i < entries_.size(); ++i) {
        const auto& e = entries_[i];
        const uint32_t sz = static_cast<uint32_t>(e.data.size());
        write_u32_le(os, e.key.type);
        write_u32_le(os, e.key.group);
        write_u32_le(os, static_cast<uint32_t>(e.key.instance >> 32));
        write_u32_le(os, static_cast<uint32_t>(e.key.instance & 0xFFFFFFFFULL));
        write_u32_le(os, offsets[i]);
        write_u32_le(os, sz | 0x80000000u); // High bit marks valid DBPF 2.1 file_size entry
        write_u32_le(os, sz);               // Uncompressed mem_size
        write_u16_le(os, 0u);               // Compression type: none
        write_u16_le(os, 1u);               // Committed flag
    }
    const uint32_t index_size = static_cast<uint32_t>(os.tellp()) - index_offset;

    // Seek back and write the DBPF 2.1 header.
    os.seekp(0, std::ios::beg);
    os.write("DBPF", 4);
    write_u32_le(os, 2u); // major = 2
    write_u32_le(os, 1u); // minor = 1
    os.seekp(36, std::ios::beg);
    write_u32_le(os, static_cast<uint32_t>(entries_.size()));
    os.seekp(44, std::ios::beg);
    write_u32_le(os, index_size);
    os.seekp(60, std::ios::beg);
    write_u32_le(os, 3u); // index_version = 3
    write_u32_le(os, index_offset);

    if (!os.good()) {
        error = "I/O error while writing DBPF archive: " + output_path.string();
        return false;
    }
    return true;
}

} // namespace opents4::assets
