// tests/test_resourceman.cpp
//
// Unit tests for ResourceManager priority layering and TGI overrides.

#include "assets/compression.hpp"
#include "assets/resourceman.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

void append_u16_le(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void append_u32_le(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

std::filesystem::path write_single_entry_pkg(
    const std::string& filename,
    const opents4::core::TgiKey& key,
    const std::string& payload_text
) {
    std::vector<uint8_t> data(96, 0);
    data[0] = 'D'; data[1] = 'B'; data[2] = 'P'; data[3] = 'F';

    const uint32_t payload_offset = static_cast<uint32_t>(data.size());
    data.insert(data.end(), payload_text.begin(), payload_text.end());

    const uint32_t index_offset = static_cast<uint32_t>(data.size());
    append_u32_le(data, 0); // no constant flags
    append_u32_le(data, key.type);
    append_u32_le(data, key.group);
    append_u32_le(data, static_cast<uint32_t>(key.instance >> 32));
    append_u32_le(data, static_cast<uint32_t>(key.instance & 0xFFFFFFFFULL));
    append_u32_le(data, payload_offset);
    append_u32_le(data, static_cast<uint32_t>(payload_text.size()) | 0x80000000u);
    append_u32_le(data, static_cast<uint32_t>(payload_text.size()));
    append_u16_le(data, static_cast<uint16_t>(opents4::assets::CompressionType::Uncompressed));
    append_u16_le(data, 1);

    const uint32_t index_size = static_cast<uint32_t>(data.size() - index_offset);
    auto patch_u32 = [&](size_t off, uint32_t v) {
        data[off + 0] = static_cast<uint8_t>(v & 0xFF);
        data[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
        data[off + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
        data[off + 3] = static_cast<uint8_t>((v >> 24) & 0xFF);
    };
    patch_u32(0x04, 2);
    patch_u32(0x08, 1);
    patch_u32(0x24, 1);
    patch_u32(0x2C, index_size);
    patch_u32(0x40, index_offset);

    const auto path = std::filesystem::temp_directory_path() / filename;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return path;
}

} // namespace

int run_resourceman_tests() {
    int failures = 0;

    const opents4::core::TgiKey key{0x220557DAu, 0x0u, 0x123456789ABCDEF0ULL};
    const auto base_pkg = write_single_entry_pkg("opents4_rm_base.package", key, "base");
    const auto delta_pkg = write_single_entry_pkg("opents4_rm_delta.package", key, "delta");

    opents4::assets::ResourceManager mgr;
    std::string err;

    if (!mgr.mount_package(base_pkg, 100, err) || !mgr.mount_package(delta_pkg, 200, err)) {
        std::cerr << "[FAIL] ResourceManager mount failed: " << err << '\n';
        failures = 1;
    } else {
        if (mgr.package_count() != 2 || mgr.unique_resource_count() != 1 || mgr.override_count() != 1) {
            std::cerr << "[FAIL] ResourceManager counts mismatch\n";
            ++failures;
        }
        std::vector<uint8_t> out;
        if (!mgr.read(key, out, err)) {
            std::cerr << "[FAIL] ResourceManager read failed: " << err << '\n';
            ++failures;
        } else {
            const std::string got(out.begin(), out.end());
            if (got != "delta") {
                std::cerr << "[FAIL] expected 'delta' override, got '" << got << "'\n";
                ++failures;
            }
        }
        // Lower-priority mount must NOT override higher-priority entry.
        if (!mgr.mount_package(base_pkg, 50, err)) {
            std::cerr << "[FAIL] lower-priority remount failed: " << err << '\n';
            ++failures;
        }
        std::vector<uint8_t> out2;
        if (!mgr.read(key, out2, err) || std::string(out2.begin(), out2.end()) != "delta") {
            std::cerr << "[FAIL] lower-priority mount erroneously replaced override\n";
            ++failures;
        }
    }

    std::filesystem::remove(base_pkg);
    std::filesystem::remove(delta_pkg);
    return failures;
}
