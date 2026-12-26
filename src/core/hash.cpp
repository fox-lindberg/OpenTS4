// src/core/hash.cpp
//
// Implementation of EA's FNV-1 hashing variants (32-bit, 64-bit, 24-bit fold,
// and high-bit 32-bit). Note that Sims uses FNV-1 (multiply-then-xor), NOT
// FNV-1a (xor-then-multiply), and lowercases ASCII input by default.

#include "core/hash.hpp"

namespace opents4::core {

namespace {

// Standard FNV-1 constants.
constexpr uint32_t kFnv32OffsetBasis = 0x811c9dc5u;
constexpr uint32_t kFnv32Prime = 0x01000193u;

constexpr uint64_t kFnv64OffsetBasis = 0xcbf29ce484222325ULL;
constexpr uint64_t kFnv64Prime = 0x00000100000001b3ULL;

// ASCII-only lowercase helper avoids locale-dependent std::tolower overhead.
inline uint8_t fold_byte(char ch, bool lowercase) noexcept {
    auto byte = static_cast<uint8_t>(ch);
    if (lowercase && byte >= 'A' && byte <= 'Z') {
        byte = static_cast<uint8_t>(byte + ('a' - 'A'));
    }
    return byte;
}

} // namespace

uint32_t fnv32(std::string_view text, bool lowercase) noexcept {
    uint32_t hash = kFnv32OffsetBasis;
    for (char ch : text) {
        hash *= kFnv32Prime;
        hash ^= fold_byte(ch, lowercase);
    }
    return hash;
}

uint64_t fnv64(std::string_view text, bool lowercase) noexcept {
    uint64_t hash = kFnv64OffsetBasis;
    for (char ch : text) {
        hash *= kFnv64Prime;
        hash ^= fold_byte(ch, lowercase);
    }
    return hash;
}

uint32_t fnv24(std::string_view text, bool lowercase) noexcept {
    const uint32_t h32 = fnv32(text, lowercase);
    // Fold upper 8 bits into lower 24 bits.
    return (h32 >> 24) ^ (h32 & 0x00ffffffu);
}

uint32_t fnv32_highbit(std::string_view text, bool lowercase) noexcept {
    return fnv32(text, lowercase) | 0x80000000u;
}

} // namespace opents4::core
