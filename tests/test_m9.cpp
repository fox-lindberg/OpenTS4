// tests/test_m9.cpp
//
// Synthetic round-trip unit test for RCOL VBUF (quantized i16x4) + delta IBUF v2 decoding.

#include "assets/mesh_rcol.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

void push_i16(std::vector<uint8_t>& b, int16_t v) {
    const uint16_t u = static_cast<uint16_t>(v);
    b.push_back(static_cast<uint8_t>(u & 0xFF));
    b.push_back(static_cast<uint8_t>((u >> 8) & 0xFF));
}

void push_u32(std::vector<uint8_t>& b, uint32_t v) {
    b.push_back(static_cast<uint8_t>(v & 0xFF));
    b.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    b.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    b.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

} // namespace

int run_m9_tests() {
    int failures = 0;

    std::vector<uint8_t> vb = {'V', 'B', 'U', 'F'};
    push_u32(vb, 257);
    push_u32(vb, 0);
    push_u32(vb, 0x10000005u);
    // 3 vertices (8 bytes each)
    push_i16(vb, 0);     push_i16(vb, 0);     push_i16(vb, 0);     push_i16(vb, 32767);
    push_i16(vb, 16384); push_i16(vb, 0);     push_i16(vb, 0);     push_i16(vb, 32767);
    push_i16(vb, 0);     push_i16(vb, 16384); push_i16(vb, 0);     push_i16(vb, 32767);

    std::vector<opents4::core::Vec3> verts;
    std::string err;
    if (!opents4::assets::decode_vbuf_positions(vb, verts, err) || verts.size() != 3) {
        std::cerr << "[FAIL] decode_vbuf_positions failed: " << err << '\n';
        return 1;
    }

    std::vector<uint8_t> ib = {'I', 'B', 'U', 'F'};
    push_u32(ib, 2);
    push_u32(ib, 1); // delta-encoded
    push_u32(ib, 0);
    // deltas: 0, +1, +1 -> indices [0, 1, 2]
    push_i16(ib, 0);
    push_i16(ib, 1);
    push_i16(ib, 1);

    std::vector<uint32_t> indices;
    if (!opents4::assets::decode_ibuf_indices(ib, indices, err) ||
        indices.size() != 3 || indices[0] != 0 || indices[1] != 1 || indices[2] != 2) {
        std::cerr << "[FAIL] decode_ibuf_indices delta mismatch: " << err << '\n';
        ++failures;
    }

    return failures;
}
