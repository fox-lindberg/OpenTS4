// tests/test_stbl.cpp
//
// Synthetic unit tests for STBL v5 header/entry decoding and error handling.

#include "assets/stbl.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

void push_u16(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void push_u32(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

void push_u64(std::vector<uint8_t>& buf, uint64_t v) {
    push_u32(buf, static_cast<uint32_t>(v & 0xFFFFFFFFULL));
    push_u32(buf, static_cast<uint32_t>(v >> 32));
}

} // namespace

int run_stbl_tests() {
    int failures = 0;

    const std::string s1 = "Sul Sul!";
    const std::string s2 = "Dag Dag!";

    std::vector<uint8_t> data = {'S', 'T', 'B', 'L'};
    push_u16(data, 5);                                   // version
    data.push_back(0);                                   // is_compressed
    push_u64(data, 2);                                   // entry count
    push_u16(data, 0);                                   // reserved
    push_u32(data, static_cast<uint32_t>(s1.size() + s2.size() + 2));

    push_u32(data, 0x11111111u);
    data.push_back(0);
    push_u16(data, static_cast<uint16_t>(s1.size()));
    data.insert(data.end(), s1.begin(), s1.end());

    push_u32(data, 0x22222222u);
    data.push_back(0);
    push_u16(data, static_cast<uint16_t>(s2.size()));
    data.insert(data.end(), s2.begin(), s2.end());

    opents4::assets::StringTable table;
    std::string err;
    if (!table.parse(data, err)) {
        std::cerr << "[FAIL] StringTable::parse failed: " << err << '\n';
        return 1;
    }

    if (table.size() != 2) {
        std::cerr << "[FAIL] STBL expected 2 entries, got " << table.size() << '\n';
        ++failures;
    }
    const auto* hit1 = table.find(0x11111111u);
    const auto* hit2 = table.find(0x22222222u);
    if (!hit1 || *hit1 != s1) {
        std::cerr << "[FAIL] STBL lookup mismatch for 0x11111111\n";
        ++failures;
    }
    if (!hit2 || *hit2 != s2) {
        std::cerr << "[FAIL] STBL lookup mismatch for 0x22222222\n";
        ++failures;
    }
    if (table.find(0xDEADBEEFu) != nullptr) {
        std::cerr << "[FAIL] STBL unexpectedly matched missing key\n";
        ++failures;
    }

    // Error path: invalid magic must fail cleanly.
    std::vector<uint8_t> bad(32, 0);
    if (table.parse(bad, err)) {
        std::cerr << "[FAIL] STBL should reject invalid magic\n";
        ++failures;
    }

    return failures;
}
