// src/assets/dbpf.cpp
//
// Implementation of the DBPF 2.1 (.package) parser.
// All fields are decoded little-endian with explicit bounds checks against
// the backing file length so malformed archives cannot cause out-of-bounds reads.

#include "assets/dbpf.hpp"
#include "assets/compression.hpp"

#include <array>
#include <cstring>

namespace opents4::assets {

namespace {

constexpr uint32_t kDbpfHeaderSize = 96;
constexpr std::array<uint8_t, 4> kDbpfMagic = {'D', 'B', 'P', 'F'};

// Index flags bitmask indicating which fields are constant across all entries.
constexpr uint32_t kFlagConstType       = 0x01;
constexpr uint32_t kFlagConstGroup      = 0x02;
constexpr uint32_t kFlagConstInstanceHi = 0x04;

// Little-endian readers decoupled from host alignment/endianness.
inline uint16_t read_u16_le(const uint8_t* ptr) noexcept {
    return static_cast<uint16_t>(ptr[0]) | (static_cast<uint16_t>(ptr[1]) << 8);
}

inline uint32_t read_u32_le(const uint8_t* ptr) noexcept {
    return static_cast<uint32_t>(ptr[0])
         | (static_cast<uint32_t>(ptr[1]) << 8)
         | (static_cast<uint32_t>(ptr[2]) << 16)
         | (static_cast<uint32_t>(ptr[3]) << 24);
}

} // namespace

bool DbpfPackage::open(const std::filesystem::path& path, std::string& error) {
    is_open_ = false;
    entries_.clear();
    key_to_index_.clear();
    header_ = {};
    path_ = path;

    std::error_code ec;
    const auto sz = std::filesystem::file_size(path, ec);
    if (ec) {
        error = "Failed to stat package file '" + path.string() + "': " + ec.message();
        return false;
    }
    total_file_size_ = sz;

    stream_.close();
    stream_.open(path, std::ios::binary);
    if (!stream_.is_open()) {
        error = "Failed to open package file '" + path.string() + "'";
        return false;
    }

    if (!parse_header(stream_, error)) {
        return false;
    }
    if (!parse_index(stream_, error)) {
        return false;
    }

    is_open_ = true;
    return true;
}

bool DbpfPackage::parse_header(std::istream& stream, std::string& error) {
    if (total_file_size_ < kDbpfHeaderSize) {
        error = "File too small to contain a DBPF 2.1 header";
        return false;
    }

    std::array<uint8_t, kDbpfHeaderSize> hdr{};
    stream.seekg(0, std::ios::beg);
    stream.read(reinterpret_cast<char*>(hdr.data()), static_cast<std::streamsize>(hdr.size()));
    if (!stream) {
        error = "Failed to read DBPF header bytes";
        return false;
    }

    if (std::memcmp(hdr.data(), kDbpfMagic.data(), kDbpfMagic.size()) != 0) {
        error = "Invalid DBPF magic (expected 'DBPF')";
        return false;
    }

    header_.major_version = read_u32_le(hdr.data() + 0x04);
    header_.minor_version = read_u32_le(hdr.data() + 0x08);
    if (header_.major_version != 2 || header_.minor_version > 1) {
        error = "Unsupported DBPF version " + std::to_string(header_.major_version)
                + "." + std::to_string(header_.minor_version);
        return false;
    }

    header_.index_entry_count = read_u32_le(hdr.data() + 0x24);
    header_.index_size = read_u32_le(hdr.data() + 0x2C);

    // DBPF 2.1 stores the 64-bit index offset at 0x40 (fallback 0x28 if zero).
    const uint32_t offset_lo = read_u32_le(hdr.data() + 0x40);
    const uint32_t offset_hi = read_u32_le(hdr.data() + 0x44);
    const uint64_t offset64 = static_cast<uint64_t>(offset_lo)
                            | (static_cast<uint64_t>(offset_hi) << 32);
    header_.index_offset = (offset64 != 0) ? offset64 : read_u32_le(hdr.data() + 0x28);

    if (header_.index_offset + header_.index_size > total_file_size_) {
        error = "DBPF index table extends past end of file";
        return false;
    }
    return true;
}

bool DbpfPackage::parse_index(std::istream& stream, std::string& error) {
    if (header_.index_entry_count == 0) {
        return true;
    }
    if (header_.index_size < 4) {
        error = "DBPF index table too small for flags header";
        return false;
    }

    std::vector<uint8_t> buf(header_.index_size);
    stream.seekg(static_cast<std::streamoff>(header_.index_offset), std::ios::beg);
    stream.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    if (!stream) {
        error = "Failed to read DBPF index table";
        return false;
    }

    size_t pos = 0;
    header_.index_flags = read_u32_le(buf.data() + pos);
    pos += 4;

    const bool const_type = (header_.index_flags & kFlagConstType) != 0;
    const bool const_group = (header_.index_flags & kFlagConstGroup) != 0;
    const bool const_inst_hi = (header_.index_flags & kFlagConstInstanceHi) != 0;

    uint32_t shared_type = 0;
    uint32_t shared_group = 0;
    uint32_t shared_inst_hi = 0;

    if (const_type) {
        if (pos + 4 > buf.size()) { error = "Truncated constant type in index"; return false; }
        shared_type = read_u32_le(buf.data() + pos);
        pos += 4;
    }
    if (const_group) {
        if (pos + 4 > buf.size()) { error = "Truncated constant group in index"; return false; }
        shared_group = read_u32_le(buf.data() + pos);
        pos += 4;
    }
    if (const_inst_hi) {
        if (pos + 4 > buf.size()) { error = "Truncated constant instanceHi in index"; return false; }
        shared_inst_hi = read_u32_le(buf.data() + pos);
        pos += 4;
    }

    // Fixed per-entry size depends on which fields were hoisted as constants.
    const size_t entry_stride =
        (const_type ? 0 : 4) +
        (const_group ? 0 : 4) +
        (const_inst_hi ? 0 : 4) +
        20; // inst_lo(4) + offset(4) + file_size(4) + mem_size(4) + comp(2) + committed(2)

    const size_t required = pos + static_cast<size_t>(header_.index_entry_count) * entry_stride;
    if (required > buf.size()) {
        error = "DBPF index table shorter than expected for "
                + std::to_string(header_.index_entry_count) + " entries";
        return false;
    }

    entries_.reserve(header_.index_entry_count);
    key_to_index_.reserve(header_.index_entry_count);

    for (uint32_t i = 0; i < header_.index_entry_count; ++i) {
        DbpfEntry entry{};
        entry.key.type = const_type ? shared_type : read_u32_le(buf.data() + pos);
        if (!const_type) pos += 4;

        entry.key.group = const_group ? shared_group : read_u32_le(buf.data() + pos);
        if (!const_group) pos += 4;

        const uint32_t inst_hi = const_inst_hi ? shared_inst_hi : read_u32_le(buf.data() + pos);
        if (!const_inst_hi) pos += 4;

        const uint32_t inst_lo = read_u32_le(buf.data() + pos);
        pos += 4;
        entry.key.instance = (static_cast<uint64_t>(inst_hi) << 32) | inst_lo;

        entry.file_offset = read_u32_le(buf.data() + pos);
        pos += 4;

        const uint32_t raw_file_size = read_u32_le(buf.data() + pos);
        pos += 4;
        // High bit of file_size signals extended compression metadata in DBPF 2.1.
        entry.extended_flags = (raw_file_size & 0x80000000u) != 0;
        entry.file_size = raw_file_size & 0x7FFFFFFFu;

        entry.mem_size = read_u32_le(buf.data() + pos);
        pos += 4;

        entry.compression_type = read_u16_le(buf.data() + pos);
        pos += 2;
        entry.committed = read_u16_le(buf.data() + pos);
        pos += 2;

        key_to_index_[entry.key] = entries_.size();
        entries_.push_back(entry);
    }

    return true;
}

std::optional<size_t> DbpfPackage::find_index(const core::TgiKey& key) const {
    const auto it = key_to_index_.find(key);
    if (it == key_to_index_.end()) {
        return std::nullopt;
    }
    return it->second;
}

const DbpfEntry* DbpfPackage::find(const core::TgiKey& key) const {
    const auto idx = find_index(key);
    if (!idx.has_value()) {
        return nullptr;
    }
    return &entries_[*idx];
}

bool DbpfPackage::read_raw(
    const DbpfEntry& entry,
    std::vector<uint8_t>& out,
    std::string& error
) const {
    if (!stream_.is_open()) {
        error = "Package is not open";
        return false;
    }
    const uint64_t end = static_cast<uint64_t>(entry.file_offset) + entry.file_size;
    if (end > total_file_size_) {
        error = "Entry payload extends past end of package file";
        return false;
    }

    out.resize(entry.file_size);
    if (entry.file_size == 0) {
        return true;
    }

    stream_.seekg(static_cast<std::streamoff>(entry.file_offset), std::ios::beg);
    stream_.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(entry.file_size));
    if (!stream_) {
        error = "Failed to read raw entry bytes";
        return false;
    }
    return true;
}

bool DbpfPackage::read_entry(
    const DbpfEntry& entry,
    std::vector<uint8_t>& out,
    std::string& error
) const {
    std::vector<uint8_t> raw;
    if (!read_raw(entry, raw, error)) {
        return false;
    }
    return decompress_payload(entry.compression_type, raw, entry.mem_size, out, error);
}

} // namespace opents4::assets
