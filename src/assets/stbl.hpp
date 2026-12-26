// src/assets/stbl.hpp
//
// Read-only STBL (String Table, resource type 0x220557DA) parser for The Sims 4.
// Supports STBL version 5 records (32-bit FNV key hash -> UTF-8 string).

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

namespace opents4::assets {

constexpr uint32_t kResourceTypeStbl = 0x220557DAu;

class StringTable {
public:
    StringTable() = default;

    // Parse an uncompressed STBL v5 payload into the key -> UTF-8 map.
    // Returns false and sets `error` on malformed or unsupported headers.
    [[nodiscard]] bool parse(std::span<const uint8_t> data, std::string& error);

    [[nodiscard]] size_t size() const noexcept { return strings_.size(); }
    [[nodiscard]] bool empty() const noexcept { return strings_.empty(); }

    // Look up a localized string by its 32-bit hash key (returns nullptr if missing).
    [[nodiscard]] const std::string* find(uint32_t key) const noexcept;

    // Direct access to the underlying table for iteration/inspection.
    [[nodiscard]] const std::unordered_map<uint32_t, std::string>& entries() const noexcept {
        return strings_;
    }

private:
    std::unordered_map<uint32_t, std::string> strings_;
};

} // namespace opents4::assets
