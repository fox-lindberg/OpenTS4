// tests/test_hash.cpp
//
// Unit tests for FNV-1 32/64/24 hashing and ASCII case folding.

#include "core/hash.hpp"

#include <cstdint>
#include <iostream>
#include <string_view>

namespace {

int check_eq_u32(uint32_t actual, uint32_t expected, const char* label) {
    if (actual != expected) {
        std::cerr << "[FAIL] " << label << ": got 0x" << std::hex << actual
                  << ", expected 0x" << expected << std::dec << '\n';
        return 1;
    }
    return 0;
}

int check_eq_u64(uint64_t actual, uint64_t expected, const char* label) {
    if (actual != expected) {
        std::cerr << "[FAIL] " << label << ": got 0x" << std::hex << actual
                  << ", expected 0x" << expected << std::dec << '\n';
        return 1;
    }
    return 0;
}

} // namespace

int run_hash_tests() {
    using namespace opents4::core;
    int failures = 0;

    // Empty string returns the FNV-1 offset basis verbatim.
    failures += check_eq_u32(fnv32(""), 0x811c9dc5u, "fnv32 empty");
    failures += check_eq_u64(fnv64(""), 0xcbf29ce484222325ULL, "fnv64 empty");

    // Case folding enabled by default matches Sims resource naming behavior.
    failures += check_eq_u32(fnv32("Sims4"), fnv32("sims4"), "fnv32 lowercase fold");
    failures += check_eq_u64(fnv64("Strings_ENG_US"), fnv64("strings_eng_us"), "fnv64 lowercase fold");

    // Case-sensitive mode produces a distinct hash for uppercase input.
    if (fnv32("Sims4", false) == fnv32("sims4", false)) {
        std::cerr << "[FAIL] fnv32 case-sensitive check\n";
        ++failures;
    }

    // Known FNV-1 32-bit vector for "foobar".
    failures += check_eq_u32(fnv32("foobar"), 0x31f0b262u, "fnv32 foobar");

    // High-bit variant always sets bit 31.
    if ((fnv32_highbit("test") & 0x80000000u) == 0) {
        std::cerr << "[FAIL] fnv32_highbit did not set MSB\n";
        ++failures;
    }

    // 24-bit fold never exceeds 24 bits.
    if (fnv24("hello_sims4") > 0x00ffffffu) {
        std::cerr << "[FAIL] fnv24 exceeded 24-bit mask\n";
        ++failures;
    }

    return failures;
}
