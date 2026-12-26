// src/core/hash.hpp
//
// Core FNV-1 hashing primitives and the 128-bit Type/Group/Instance (TGI)
// resource key shared across OpenTS4, matching the public _hashutil contract.

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string_view>

namespace opents4::core {

// 128-bit resource identifier used by DBPF archives and the resource manager.
struct TgiKey {
    uint32_t type = 0;
    uint32_t group = 0;
    uint64_t instance = 0;

    bool operator==(const TgiKey&) const = default;
};

// Transparent hash functor allowing TgiKey to be used in std::unordered_map.
struct TgiKeyHash {
    size_t operator()(const TgiKey& key) const noexcept {
        // Combine the 3 fields with golden-ratio mixing to minimize collisions.
        uint64_t h = key.instance;
        h ^= static_cast<uint64_t>(key.type) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        h ^= static_cast<uint64_t>(key.group) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        return static_cast<size_t>(h);
    }
};

// EA Sims-family FNV-1 32-bit hash (defaults to ASCII lowercase folding).
[[nodiscard]] uint32_t fnv32(std::string_view text, bool lowercase = true) noexcept;

// EA Sims-family FNV-1 64-bit hash (defaults to ASCII lowercase folding).
[[nodiscard]] uint64_t fnv64(std::string_view text, bool lowercase = true) noexcept;

// 24-bit XOR-folded variant of FNV-1 32-bit used in compact resource identifiers.
[[nodiscard]] uint32_t fnv24(std::string_view text, bool lowercase = true) noexcept;

// FNV-1 32-bit hash with the high bit forced to 1 (common for group/flag IDs).
[[nodiscard]] uint32_t fnv32_highbit(std::string_view text, bool lowercase = true) noexcept;

} // namespace opents4::core
