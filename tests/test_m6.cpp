// tests/test_m6.cpp
//
// Unit tests for Milestone 6: RCOL header/chunk parsing, DDS/DST header
// decoding, and OrbitCamera projection behavior.

#include "assets/dds.hpp"
#include "assets/rcol.hpp"
#include "render/camera.hpp"

#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {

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

int test_rcol() {
    int failures = 0;
    std::vector<uint8_t> data;
    push_u32(data, 3); // version
    push_u32(data, 1); // public count
    push_u32(data, 0); // unused
    push_u32(data, 0); // external ref count
    push_u32(data, 1); // internal chunk count

    // 1 internal TGI (ITG order)
    push_u64(data, 0x0102030405060708ULL);
    push_u32(data, 0x01D10F34u);
    push_u32(data, 0x00000000u);

    // Chunk descriptor placeholder (offset patched below)
    const size_t desc_pos = data.size();
    push_u32(data, 0);
    push_u32(data, 8);

    const uint32_t chunk_offset = static_cast<uint32_t>(data.size());
    data.insert(data.end(), {'M', 'O', 'D', 'L'});
    push_u32(data, 256); // chunk version

    data[desc_pos + 0] = static_cast<uint8_t>(chunk_offset & 0xFF);
    data[desc_pos + 1] = static_cast<uint8_t>((chunk_offset >> 8) & 0xFF);

    opents4::assets::RcolFile rcol;
    std::string err;
    if (!rcol.parse(data, err)) {
        std::cerr << "[FAIL] RcolFile::parse failed: " << err << '\n';
        return 1;
    }
    if (rcol.version() != 3 || rcol.chunks().size() != 1 || rcol.chunks()[0].tag_string() != "MODL") {
        std::cerr << "[FAIL] RcolFile parsed unexpected metadata\n";
        ++failures;
    }
    return failures;
}

int test_dds() {
    int failures = 0;
    std::vector<uint8_t> data(128, 0);
    std::memcpy(data.data(), "DDS ", 4);
    data[4] = 124;     // header size
    data[12] = 0; data[13] = 2; // height = 512
    data[16] = 0; data[17] = 4; // width = 1024
    data[28] = 10;     // mip count
    std::memcpy(data.data() + 84, "DST5", 4);

    opents4::assets::DdsHeader hdr;
    std::string err;
    if (!opents4::assets::parse_dds_header(data, hdr, err)) {
        std::cerr << "[FAIL] parse_dds_header failed: " << err << '\n';
        return 1;
    }
    if (hdr.width != 1024 || hdr.height != 512 || hdr.mip_map_count != 10 || !hdr.is_dst_shuffled()) {
        std::cerr << "[FAIL] DDS/DST header fields mismatch\n";
        ++failures;
    }
    return failures;
}

int test_camera() {
    int failures = 0;
    opents4::render::OrbitCamera cam;
    cam.target = {0.0f, 0.0f, 0.0f};
    const auto center = cam.project({0.0f, 0.0f, 0.0f}, 800.0f, 600.0f);
    if (!center.visible || center.x < 395.0f || center.x > 405.0f || center.y < 295.0f || center.y > 305.0f) {
        std::cerr << "[FAIL] OrbitCamera target did not project to screen center\n";
        ++failures;
    }
    return failures;
}

} // namespace

int run_m6_tests() {
    int failures = 0;
    failures += test_rcol();
    failures += test_dds();
    failures += test_camera();
    return failures;
}
