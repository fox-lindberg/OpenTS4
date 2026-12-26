// src/assets/stbl.cpp
//
// Implementation of the STBL v5 binary parser.
// Layout (little-endian):
//   0x00: 'S','T','B','L' magic (4 bytes)
//   0x04: version (u16, expected 5)
//   0x06: is_compressed (u8, usually 0 inside DBPF payloads)
//   0x07: num_entries (u64)
//   0x0F: reserved (2 bytes)
//   0x11: total_string_length (u32, sum of string byte lengths + NULs)
//   0x15: repeated num_entries times:
//           key_hash (u32), flags (u8), str_len (u16), utf8_bytes[str_len]

#include "assets/stbl.hpp"

#include <array>
#include <cstring>

namespace opents4::assets {

namespace {

constexpr size_t kStblHeaderSize = 21;
constexpr std::array<uint8_t, 4> kStblMagic = {'S', 'T', 'B', 'L'};

inline uint16_t read_u16_le(const uint8_t* ptr) noexcept {
    return static_cast<uint16_t>(ptr[0]) | (static_cast<uint16_t>(ptr[1]) << 8);
}

inline uint32_t read_u32_le(const uint8_t* ptr) noexcept {
    return static_cast<uint32_t>(ptr[0])
         | (static_cast<uint32_t>(ptr[1]) << 8)
         | (static_cast<uint32_t>(ptr[2]) << 16)
         | (static_cast<uint32_t>(ptr[3]) << 24);
}

inline uint64_t read_u64_le(const uint8_t* ptr) noexcept {
    return static_cast<uint64_t>(read_u32_le(ptr))
         | (static_cast<uint64_t>(read_u32_le(ptr + 4)) << 32);
}

} // namespace

bool StringTable::parse(std::span<const uint8_t> data, std::string& error) {
    strings_.clear();

    if (data.size() < kStblHeaderSize) {
        error = "STBL payload too small for header";
        return false;
    }

    if (std::memcmp(data.data(), kStblMagic.data(), kStblMagic.size()) != 0) {
        error = "Invalid STBL magic (expected 'STBL')";
        return false;
    }

    const uint16_t version = read_u16_le(data.data() + 0x04);
    if (version != 5) {
        error = "Unsupported STBL version " + std::to_string(version) + " (expected 5)";
        return false;
    }

    const uint64_t count = read_u64_le(data.data() + 0x07);
    if (count > 5'000'000ULL) {
        error = "STBL entry count out of sane bounds";
        return false;
    }

    strings_.reserve(static_cast<size_t>(count));
    size_t pos = kStblHeaderSize;

    for (uint64_t i = 0; i < count; ++i) {
        // Each record header is key_hash(4) + flags(1) + str_len(2) = 7 bytes.
        if (pos + 7 > data.size()) {
            error = "STBL truncated at entry " + std::to_string(i);
            return false;
        }
        const uint32_t key_hash = read_u32_le(data.data() + pos);
        pos += 4;
        // Skip flags byte (pos += 1).
        pos += 1;
        const uint16_t len = read_u16_le(data.data() + pos);
        pos += 2;

        if (pos + len > data.size()) {
            error = "STBL string bytes truncated at entry " + std::to_string(i);
            return false;
        }

        strings_[key_hash].assign(reinterpret_cast<const char*>(data.data() + pos), len);
        pos += len;
    }

    return true;
}

const std::string* StringTable::find(uint32_t key) const noexcept {
    const auto it = strings_.find(key);
    if (it == strings_.end()) {
        return nullptr;
    }
    return &it->second;
}

} // namespace opents4::assets
