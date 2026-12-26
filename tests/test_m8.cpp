// tests/test_m8.cpp
//
// Unit tests for Milestone 8 / real UI asset decoders:
//   Scaleform GFX header parser and uncompressed 32-bit BGRA DDS decoder.

#include "assets/dds.hpp"
#include "assets/gfx.hpp"

#include <cstring>
#include <iostream>
#include <string>
#include <vector>

int run_m8_tests() {
    int failures = 0;

    // 1. Synthetic uncompressed 32-bit BGRA DDS (2x1 pixels).
    std::vector<uint8_t> dds(128 + 8, 0);
    std::memcpy(dds.data(), "DDS ", 4);
    dds[4] = 124; // header size
    dds[12] = 1;  // height = 1
    dds[16] = 2;  // width = 2
    dds[80] = 0x41; // DDPF_RGB | DDPF_ALPHAPIXELS
    dds[88] = 32;   // bpp = 32
    dds[94] = 0xFF; // r_mask = 0x00FF0000 (BGRA)
    // Pixel 0: B=10, G=20, R=30, A=255 -> RGBA (30, 20, 10, 255)
    dds[128] = 10; dds[129] = 20; dds[130] = 30; dds[131] = 255;

    opents4::assets::DdsHeader dh;
    std::vector<uint8_t> rgba;
    std::string err;
    if (!opents4::assets::decode_dds_rgba(dds, dh, rgba, err)) {
        std::cerr << "[FAIL] decode_dds_rgba BGRA failed: " << err << '\n';
        return 1;
    }
    if (rgba.size() != 8 || rgba[0] != 30 || rgba[1] != 20 || rgba[2] != 10 || rgba[3] != 255) {
        std::cerr << "[FAIL] decode_dds_rgba pixel mismatch\n";
        ++failures;
    }

    // 2. Synthetic uncompressed Scaleform GFX header with embedded .dds ref.
    std::vector<uint8_t> gfx = {
        'G', 'F', 'X', 15,
        0x40, 0x00, 0x00, 0x00, // file_length = 64
        0x78, 0x00, 0x05, 0x5F, 0x00, 0x00, 0x0F, 0xA0, 0x00, // sample SWF RECT
        0x00, 0x18, // 24.0 fps (8.8 fixed)
        0x01, 0x00, // 1 frame
    };
    const std::string ref = "sample_ui_I1.dds";
    gfx.insert(gfx.end(), ref.begin(), ref.end());

    opents4::assets::GfxHeader gh;
    if (!opents4::assets::parse_gfx_header(gfx, gh, err)) {
        std::cerr << "[FAIL] parse_gfx_header failed: " << err << '\n';
        return 1;
    }
    if (gh.magic != "GFX" || gh.version != 15 || gh.frame_rate != 24.0f || gh.frame_count != 1 ||
        gh.dds_refs.empty() || gh.dds_refs[0] != "sample_ui_I1.dds") {
        std::cerr << "[FAIL] parse_gfx_header fields mismatch\n";
        ++failures;
    }

    return failures;
}
